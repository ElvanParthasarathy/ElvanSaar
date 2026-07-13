/*
 * SAAR — Socket Shim Implementation
 *
 * Maps Linux socket API to WinSock2.
 * Key differences handled:
 *   - Linux uses int FDs for sockets; Windows uses SOCKET handles
 *   - Linux sockaddr layout differs slightly from Windows
 *   - Error codes differ between Linux and WinSock
 */

#include "saar/socket_shim.h"
#include <stdio.h>
#include <string.h>

static int g_winsock_initialized = 0;

/* ──────────────────────────────────────────────
 * Initialization
 * ────────────────────────────────────────────── */

SAAR_API int saar_socket_init(void) {
    if (g_winsock_initialized) return 0;
    
    WSADATA wsa_data;
    int ret = WSAStartup(MAKEWORD(2, 2), &wsa_data);
    if (ret != 0) {
        fprintf(stderr, "[SAAR] WSAStartup failed: %d\n", ret);
        return -1;
    }
    
    g_winsock_initialized = 1;
    return 0;
}

SAAR_API void saar_socket_shutdown(void) {
    if (g_winsock_initialized) {
        WSACleanup();
        g_winsock_initialized = 0;
    }
}

/* ──────────────────────────────────────────────
 * Address conversion (Linux ↔ Windows)
 * ────────────────────────────────────────────── */

static int linux_af_to_win(int linux_af) {
    switch (linux_af) {
        case SAAR_AF_INET:  return AF_INET;
        case SAAR_AF_INET6: return AF_INET6;
        default:            return linux_af;
    }
}

SAAR_API int saar_sockaddr_to_win(const saar_sockaddr_t* linux_addr, uint32_t addrlen,
                                   struct sockaddr_storage* win_addr, int* win_addrlen) {
    memset(win_addr, 0, sizeof(struct sockaddr_storage));
    
    if (linux_addr->sa_family == SAAR_AF_INET) {
        const saar_sockaddr_in_t* lin = (const saar_sockaddr_in_t*)linux_addr;
        struct sockaddr_in* win = (struct sockaddr_in*)win_addr;
        win->sin_family = AF_INET;
        win->sin_port = lin->sin_port; /* Already in network byte order */
        win->sin_addr.s_addr = lin->sin_addr;
        *win_addrlen = sizeof(struct sockaddr_in);
        return 0;
    }
    else if (linux_addr->sa_family == SAAR_AF_INET6) {
        const saar_sockaddr_in6_t* lin = (const saar_sockaddr_in6_t*)linux_addr;
        struct sockaddr_in6* win = (struct sockaddr_in6*)win_addr;
        win->sin6_family = AF_INET6;
        win->sin6_port = lin->sin6_port;
        win->sin6_flowinfo = lin->sin6_flowinfo;
        memcpy(&win->sin6_addr, lin->sin6_addr, 16);
        win->sin6_scope_id = lin->sin6_scope_id;
        *win_addrlen = sizeof(struct sockaddr_in6);
        return 0;
    }
    
    saar_errno = SAAR_EAFNOSUPPORT;
    return -1;
}

SAAR_API int saar_sockaddr_from_win(const struct sockaddr_storage* win_addr, int win_addrlen,
                                     saar_sockaddr_t* linux_addr, uint32_t* addrlen) {
    (void)win_addrlen;
    memset(linux_addr, 0, sizeof(saar_sockaddr_t));
    
    if (win_addr->ss_family == AF_INET) {
        const struct sockaddr_in* win = (const struct sockaddr_in*)win_addr;
        saar_sockaddr_in_t* lin = (saar_sockaddr_in_t*)linux_addr;
        lin->sin_family = SAAR_AF_INET;
        lin->sin_port = win->sin_port;
        lin->sin_addr = win->sin_addr.s_addr;
        *addrlen = sizeof(saar_sockaddr_in_t);
        return 0;
    }
    else if (win_addr->ss_family == AF_INET6) {
        const struct sockaddr_in6* win = (const struct sockaddr_in6*)win_addr;
        saar_sockaddr_in6_t* lin = (saar_sockaddr_in6_t*)linux_addr;
        lin->sin6_family = SAAR_AF_INET6;
        lin->sin6_port = win->sin6_port;
        lin->sin6_flowinfo = win->sin6_flowinfo;
        memcpy(lin->sin6_addr, &win->sin6_addr, 16);
        lin->sin6_scope_id = win->sin6_scope_id;
        *addrlen = sizeof(saar_sockaddr_in6_t);
        return 0;
    }
    
    return -1;
}

/* ──────────────────────────────────────────────
 * Socket operations
 * ────────────────────────────────────────────── */

SAAR_API int saar_socket(int domain, int type, int protocol) {
    int win_domain = linux_af_to_win(domain);
    int win_type = type & 0xFF; /* Strip SOCK_NONBLOCK / SOCK_CLOEXEC */
    
    SOCKET sock = WSASocketW(win_domain, win_type, protocol, NULL, 0,
                              WSA_FLAG_OVERLAPPED);
    if (sock == INVALID_SOCKET) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    
    /* Handle SOCK_NONBLOCK */
    if (type & SAAR_SOCK_NONBLOCK) {
        u_long mode = 1;
        ioctlsocket(sock, FIONBIO, &mode);
    }
    
    saar_fd_t fd = saar_fd_alloc_socket(sock);
    if (fd < 0) {
        closesocket(sock);
        return -1;
    }
    
    return fd;
}

SAAR_API int saar_connect(int fd, const saar_sockaddr_t* addr, uint32_t addrlen) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    struct sockaddr_storage win_addr;
    int win_addrlen;
    if (saar_sockaddr_to_win(addr, addrlen, &win_addr, &win_addrlen) != 0) {
        return -1;
    }
    
    int ret = connect(entry->socket, (struct sockaddr*)&win_addr, win_addrlen);
    if (ret == SOCKET_ERROR) {
        int err = WSAGetLastError();
        if (err == WSAEWOULDBLOCK) {
            saar_errno = SAAR_EAGAIN;
        } else {
            saar_errno = saar_win_error_to_errno(err);
        }
        return -1;
    }
    return 0;
}

SAAR_API int saar_bind(int fd, const saar_sockaddr_t* addr, uint32_t addrlen) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    struct sockaddr_storage win_addr;
    int win_addrlen;
    if (saar_sockaddr_to_win(addr, addrlen, &win_addr, &win_addrlen) != 0) {
        return -1;
    }
    
    int ret = bind(entry->socket, (struct sockaddr*)&win_addr, win_addrlen);
    if (ret == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    return 0;
}

SAAR_API int saar_listen(int fd, int backlog) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    int ret = listen(entry->socket, backlog);
    if (ret == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    return 0;
}

SAAR_API int saar_accept(int fd, saar_sockaddr_t* addr, uint32_t* addrlen) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    struct sockaddr_storage win_addr;
    int win_addrlen = sizeof(win_addr);
    
    SOCKET client = accept(entry->socket, (struct sockaddr*)&win_addr, &win_addrlen);
    if (client == INVALID_SOCKET) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    
    if (addr && addrlen) {
        saar_sockaddr_from_win(&win_addr, win_addrlen, addr, addrlen);
    }
    
    saar_fd_t client_fd = saar_fd_alloc_socket(client);
    if (client_fd < 0) {
        closesocket(client);
        return -1;
    }
    
    return client_fd;
}

SAAR_API saar_ssize_t saar_send(int fd, const void* buf, size_t len, int flags) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    int ret = send(entry->socket, (const char*)buf, (int)len, flags);
    if (ret == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    return ret;
}

SAAR_API saar_ssize_t saar_recv(int fd, void* buf, size_t len, int flags) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    int ret = recv(entry->socket, (char*)buf, (int)len, flags);
    if (ret == SOCKET_ERROR) {
        int err = WSAGetLastError();
        if (err == WSAEWOULDBLOCK) {
            saar_errno = SAAR_EAGAIN;
        } else {
            saar_errno = saar_win_error_to_errno(err);
        }
        return -1;
    }
    return ret;
}

SAAR_API saar_ssize_t saar_sendto(int fd, const void* buf, size_t len, int flags,
                                    const saar_sockaddr_t* dest, uint32_t addrlen) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    struct sockaddr_storage win_addr;
    int win_addrlen = 0;
    const struct sockaddr* target = NULL;
    
    if (dest) {
        saar_sockaddr_to_win(dest, addrlen, &win_addr, &win_addrlen);
        target = (const struct sockaddr*)&win_addr;
    }
    
    int ret = sendto(entry->socket, (const char*)buf, (int)len, flags,
                     target, win_addrlen);
    if (ret == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    return ret;
}

SAAR_API saar_ssize_t saar_recvfrom(int fd, void* buf, size_t len, int flags,
                                      saar_sockaddr_t* src, uint32_t* addrlen) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    struct sockaddr_storage win_addr;
    int win_addrlen = sizeof(win_addr);
    
    int ret = recvfrom(entry->socket, (char*)buf, (int)len, flags,
                       (struct sockaddr*)&win_addr, &win_addrlen);
    if (ret == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    
    if (src && addrlen) {
        saar_sockaddr_from_win(&win_addr, win_addrlen, src, addrlen);
    }
    
    return ret;
}

SAAR_API int saar_setsockopt(int fd, int level, int optname,
                              const void* optval, uint32_t optlen) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    /* Translate Linux socket option levels/names to Windows */
    int win_level = level;
    int win_optname = optname;
    
    if (level == SAAR_SOL_SOCKET) {
        win_level = SOL_SOCKET;
        switch (optname) {
            case SAAR_SO_REUSEADDR: win_optname = SO_REUSEADDR; break;
            case SAAR_SO_KEEPALIVE: win_optname = SO_KEEPALIVE; break;
            case SAAR_SO_RCVBUF:    win_optname = SO_RCVBUF;    break;
            case SAAR_SO_SNDBUF:    win_optname = SO_SNDBUF;    break;
            case SAAR_SO_RCVTIMEO:  win_optname = SO_RCVTIMEO;  break;
            case SAAR_SO_SNDTIMEO:  win_optname = SO_SNDTIMEO;  break;
            case SAAR_SO_ERROR:     win_optname = SO_ERROR;      break;
            default: break;
        }
    } else if (level == SAAR_IPPROTO_TCP) {
        win_level = IPPROTO_TCP;
        if (optname == SAAR_TCP_NODELAY) win_optname = TCP_NODELAY;
    }
    
    int ret = setsockopt(entry->socket, win_level, win_optname,
                         (const char*)optval, (int)optlen);
    if (ret == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    return 0;
}

SAAR_API int saar_getsockopt(int fd, int level, int optname,
                              void* optval, uint32_t* optlen) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    int win_level = (level == SAAR_SOL_SOCKET) ? SOL_SOCKET : level;
    int win_optlen = (int)*optlen;
    
    int ret = getsockopt(entry->socket, win_level, optname,
                         (char*)optval, &win_optlen);
    if (ret == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    *optlen = (uint32_t)win_optlen;
    return 0;
}

SAAR_API int saar_getsockname(int fd, saar_sockaddr_t* addr, uint32_t* addrlen) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    struct sockaddr_storage win_addr;
    int win_addrlen = sizeof(win_addr);
    
    if (getsockname(entry->socket, (struct sockaddr*)&win_addr, &win_addrlen) == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    
    return saar_sockaddr_from_win(&win_addr, win_addrlen, addr, addrlen);
}

SAAR_API int saar_getpeername(int fd, saar_sockaddr_t* addr, uint32_t* addrlen) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    struct sockaddr_storage win_addr;
    int win_addrlen = sizeof(win_addr);
    
    if (getpeername(entry->socket, (struct sockaddr*)&win_addr, &win_addrlen) == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    
    return saar_sockaddr_from_win(&win_addr, win_addrlen, addr, addrlen);
}

SAAR_API int saar_shutdown_socket(int fd, int how) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_SOCKET) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    int win_how;
    switch (how) {
        case SAAR_SHUT_RD:   win_how = SD_RECEIVE; break;
        case SAAR_SHUT_WR:   win_how = SD_SEND;    break;
        case SAAR_SHUT_RDWR: win_how = SD_BOTH;    break;
        default: saar_errno = SAAR_EINVAL; return -1;
    }
    
    if (shutdown(entry->socket, win_how) == SOCKET_ERROR) {
        saar_errno = saar_win_error_to_errno(WSAGetLastError());
        return -1;
    }
    return 0;
}
