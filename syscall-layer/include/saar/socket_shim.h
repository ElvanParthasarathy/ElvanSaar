/*
 * SAAR — Socket Shim (Linux sockets → WinSock2)
 */

#ifndef SAAR_SOCKET_SHIM_H
#define SAAR_SOCKET_SHIM_H

#include "saar/types.h"

/* Linux socket families */
#define SAAR_AF_UNIX    1
#define SAAR_AF_INET    2
#define SAAR_AF_INET6   10

/* Socket types */
#define SAAR_SOCK_STREAM    1
#define SAAR_SOCK_DGRAM     2
#define SAAR_SOCK_RAW       3
#define SAAR_SOCK_NONBLOCK  0x800
#define SAAR_SOCK_CLOEXEC   0x80000

/* Socket options */
#define SAAR_SOL_SOCKET     1
#define SAAR_SO_REUSEADDR   2
#define SAAR_SO_KEEPALIVE   9
#define SAAR_SO_RCVBUF      8
#define SAAR_SO_SNDBUF      7
#define SAAR_SO_RCVTIMEO    20
#define SAAR_SO_SNDTIMEO    21
#define SAAR_SO_ERROR       4

#define SAAR_IPPROTO_TCP    6
#define SAAR_TCP_NODELAY    1
#define SAAR_TCP_KEEPIDLE   4
#define SAAR_TCP_KEEPINTVL  5
#define SAAR_TCP_KEEPCNT    6

/* Shutdown modes */
#define SAAR_SHUT_RD   0
#define SAAR_SHUT_WR   1
#define SAAR_SHUT_RDWR 2

/* Linux sockaddr structures (matching Linux layout) */
typedef struct saar_sockaddr {
    uint16_t sa_family;
    char     sa_data[14];
} saar_sockaddr_t;

typedef struct saar_sockaddr_in {
    uint16_t sin_family;
    uint16_t sin_port;
    uint32_t sin_addr;
    uint8_t  sin_zero[8];
} saar_sockaddr_in_t;

typedef struct saar_sockaddr_in6 {
    uint16_t sin6_family;
    uint16_t sin6_port;
    uint32_t sin6_flowinfo;
    uint8_t  sin6_addr[16];
    uint32_t sin6_scope_id;
} saar_sockaddr_in6_t;

/* WinSock initialization */
SAAR_API int saar_socket_init(void);
SAAR_API void saar_socket_shutdown(void);

/* Socket operations */
SAAR_API int saar_socket(int domain, int type, int protocol);
SAAR_API int saar_connect(int fd, const saar_sockaddr_t* addr, uint32_t addrlen);
SAAR_API int saar_bind(int fd, const saar_sockaddr_t* addr, uint32_t addrlen);
SAAR_API int saar_listen(int fd, int backlog);
SAAR_API int saar_accept(int fd, saar_sockaddr_t* addr, uint32_t* addrlen);
SAAR_API saar_ssize_t saar_send(int fd, const void* buf, size_t len, int flags);
SAAR_API saar_ssize_t saar_recv(int fd, void* buf, size_t len, int flags);
SAAR_API saar_ssize_t saar_sendto(int fd, const void* buf, size_t len, int flags,
                                    const saar_sockaddr_t* dest, uint32_t addrlen);
SAAR_API saar_ssize_t saar_recvfrom(int fd, void* buf, size_t len, int flags,
                                      saar_sockaddr_t* src, uint32_t* addrlen);
SAAR_API int saar_setsockopt(int fd, int level, int optname,
                              const void* optval, uint32_t optlen);
SAAR_API int saar_getsockopt(int fd, int level, int optname,
                              void* optval, uint32_t* optlen);
SAAR_API int saar_getsockname(int fd, saar_sockaddr_t* addr, uint32_t* addrlen);
SAAR_API int saar_getpeername(int fd, saar_sockaddr_t* addr, uint32_t* addrlen);
SAAR_API int saar_shutdown_socket(int fd, int how);

/* Address conversion helpers */
SAAR_API int saar_sockaddr_to_win(const saar_sockaddr_t* linux_addr, uint32_t addrlen,
                                   struct sockaddr_storage* win_addr, int* win_addrlen);
SAAR_API int saar_sockaddr_from_win(const struct sockaddr_storage* win_addr, int win_addrlen,
                                     saar_sockaddr_t* linux_addr, uint32_t* addrlen);

#endif /* SAAR_SOCKET_SHIM_H */
