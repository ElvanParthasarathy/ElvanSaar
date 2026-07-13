/*
 * SAAR — Syscall Router Implementation
 *
 * Central initialization, FD table management, and syscall dispatch.
 */

#include "saar/syscall_router.h"
#include "saar/pthread_shim.h"
#include "saar/mmap_shim.h"
#include "saar/epoll_shim.h"
#include "saar/socket_shim.h"
#include "saar/bionic_shim.h"
#include "saar/filesystem_shim.h"
#include "saar/signal_shim.h"
#include "saar/binder_shim.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>

/* ──────────────────────────────────────────────
 * Global state
 * ────────────────────────────────────────────── */

static saar_fd_table_t g_fd_table;
static int g_initialized = 0;

/* Thread-local errno */
static __declspec(thread) int tls_errno = 0;

SAAR_API int* saar_errno_location(void) {
    return &tls_errno;
}

/* ──────────────────────────────────────────────
 * FD Table Management
 * ────────────────────────────────────────────── */

SAAR_API saar_fd_table_t* saar_get_fd_table(void) {
    return &g_fd_table;
}

SAAR_API saar_fd_t saar_fd_alloc(saar_fd_type_t type, HANDLE handle) {
    EnterCriticalSection(&g_fd_table.lock);
    
    /* Start from 3 (0=stdin, 1=stdout, 2=stderr are reserved) */
    for (int i = (g_fd_table.next_fd < 3 ? 3 : g_fd_table.next_fd);
         i < SAAR_MAX_FDS; i++) {
        if (g_fd_table.entries[i].type == SAAR_FD_TYPE_NONE) {
            g_fd_table.entries[i].type = type;
            g_fd_table.entries[i].handle = handle;
            g_fd_table.entries[i].socket = INVALID_SOCKET;
            g_fd_table.entries[i].flags = 0;
            g_fd_table.entries[i].user_data = NULL;
            g_fd_table.next_fd = i + 1;
            LeaveCriticalSection(&g_fd_table.lock);
            return i;
        }
    }
    
    /* Wrap around and try from the beginning */
    for (int i = 3; i < g_fd_table.next_fd && i < SAAR_MAX_FDS; i++) {
        if (g_fd_table.entries[i].type == SAAR_FD_TYPE_NONE) {
            g_fd_table.entries[i].type = type;
            g_fd_table.entries[i].handle = handle;
            g_fd_table.entries[i].socket = INVALID_SOCKET;
            g_fd_table.entries[i].flags = 0;
            g_fd_table.entries[i].user_data = NULL;
            g_fd_table.next_fd = i + 1;
            LeaveCriticalSection(&g_fd_table.lock);
            return i;
        }
    }
    
    LeaveCriticalSection(&g_fd_table.lock);
    saar_errno = SAAR_EMFILE;
    return -1;
}

SAAR_API saar_fd_t saar_fd_alloc_socket(SOCKET sock) {
    saar_fd_t fd = saar_fd_alloc(SAAR_FD_TYPE_SOCKET, INVALID_HANDLE_VALUE);
    if (fd >= 0) {
        g_fd_table.entries[fd].socket = sock;
    }
    return fd;
}

SAAR_API int saar_fd_free(saar_fd_t fd) {
    if (fd < 0 || fd >= SAAR_MAX_FDS) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    EnterCriticalSection(&g_fd_table.lock);
    
    if (g_fd_table.entries[fd].type == SAAR_FD_TYPE_NONE) {
        LeaveCriticalSection(&g_fd_table.lock);
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    g_fd_table.entries[fd].type = SAAR_FD_TYPE_NONE;
    g_fd_table.entries[fd].handle = INVALID_HANDLE_VALUE;
    g_fd_table.entries[fd].socket = INVALID_SOCKET;
    g_fd_table.entries[fd].flags = 0;
    g_fd_table.entries[fd].user_data = NULL;
    
    LeaveCriticalSection(&g_fd_table.lock);
    return 0;
}

SAAR_API saar_fd_entry_t* saar_fd_get(saar_fd_t fd) {
    if (fd < 0 || fd >= SAAR_MAX_FDS) {
        return NULL;
    }
    if (g_fd_table.entries[fd].type == SAAR_FD_TYPE_NONE) {
        return NULL;
    }
    return &g_fd_table.entries[fd];
}

/* ──────────────────────────────────────────────
 * Windows error → Linux errno conversion
 * ────────────────────────────────────────────── */

SAAR_API int saar_win_error_to_errno(DWORD win_error) {
    switch (win_error) {
        case ERROR_SUCCESS:             return 0;
        case ERROR_FILE_NOT_FOUND:      return SAAR_ENOENT;
        case ERROR_PATH_NOT_FOUND:      return SAAR_ENOENT;
        case ERROR_ACCESS_DENIED:       return SAAR_EACCES;
        case ERROR_INVALID_HANDLE:      return SAAR_EBADF;
        case ERROR_NOT_ENOUGH_MEMORY:   return SAAR_ENOMEM;
        case ERROR_OUTOFMEMORY:         return SAAR_ENOMEM;
        case ERROR_INVALID_PARAMETER:   return SAAR_EINVAL;
        case ERROR_DISK_FULL:           return SAAR_ENOSPC;
        case ERROR_ALREADY_EXISTS:      return SAAR_EEXIST;
        case ERROR_FILE_EXISTS:         return SAAR_EEXIST;
        case ERROR_BROKEN_PIPE:         return SAAR_EPIPE;
        case ERROR_BUSY:                return SAAR_EBUSY;
        case ERROR_DIR_NOT_EMPTY:       return SAAR_EBUSY;
        case ERROR_DIRECTORY:           return SAAR_ENOTDIR;
        case ERROR_SHARING_VIOLATION:   return SAAR_EACCES;
        case ERROR_LOCK_VIOLATION:      return SAAR_EACCES;
        case ERROR_IO_PENDING:          return SAAR_EAGAIN;
        case WSAEWOULDBLOCK:            return SAAR_EAGAIN;
        case WSAECONNREFUSED:           return SAAR_ECONNREFUSED;
        case WSAETIMEDOUT:              return SAAR_ETIMEDOUT;
        case WSAENOTSOCK:               return SAAR_ENOTSOCK;
        case WSAEAFNOSUPPORT:           return SAAR_EAFNOSUPPORT;
        default:                        return SAAR_EIO;
    }
}

/* ──────────────────────────────────────────────
 * Initialization / Shutdown
 * ────────────────────────────────────────────── */

SAAR_API int saar_init(void) {
    if (g_initialized) return 0;
    
    /* Initialize FD table */
    memset(&g_fd_table, 0, sizeof(g_fd_table));
    InitializeCriticalSection(&g_fd_table.lock);
    g_fd_table.next_fd = 3; /* Reserve 0,1,2 for stdin/out/err */
    
    for (int i = 0; i < SAAR_MAX_FDS; i++) {
        g_fd_table.entries[i].type = SAAR_FD_TYPE_NONE;
        g_fd_table.entries[i].handle = INVALID_HANDLE_VALUE;
        g_fd_table.entries[i].socket = INVALID_SOCKET;
    }
    
    /* Map stdout/stderr to console handles */
    g_fd_table.entries[0].type = SAAR_FD_TYPE_FILE;
    g_fd_table.entries[0].handle = GetStdHandle(STD_INPUT_HANDLE);
    g_fd_table.entries[1].type = SAAR_FD_TYPE_FILE;
    g_fd_table.entries[1].handle = GetStdHandle(STD_OUTPUT_HANDLE);
    g_fd_table.entries[2].type = SAAR_FD_TYPE_FILE;
    g_fd_table.entries[2].handle = GetStdHandle(STD_ERROR_HANDLE);
    
    g_initialized = 1;
    return 0;
}

SAAR_API void saar_shutdown(void) {
    if (!g_initialized) return;
    
    /* Close all open FDs */
    for (int i = 3; i < SAAR_MAX_FDS; i++) {
        if (g_fd_table.entries[i].type != SAAR_FD_TYPE_NONE) {
            if (g_fd_table.entries[i].type == SAAR_FD_TYPE_SOCKET) {
                closesocket(g_fd_table.entries[i].socket);
            } else if (g_fd_table.entries[i].handle != INVALID_HANDLE_VALUE) {
                CloseHandle(g_fd_table.entries[i].handle);
            }
        }
    }
    
    DeleteCriticalSection(&g_fd_table.lock);
    g_initialized = 0;
}

SAAR_API int saar_syscall_init(void) {
    int ret;
    
    printf("[SAAR] Initializing syscall translation layer...\n");
    
    /* Core infrastructure */
    ret = saar_init();
    if (ret != 0) return ret;
    
    /* WinSock */
    ret = saar_socket_init();
    if (ret != 0) return ret;
    
    /* Signal handling */
    saar_signal_init();
    
    /* Android system properties */
    saar_property_init();
    
    /* Binder IPC */
    ret = saar_binder_init();
    if (ret != 0) return ret;
    
    printf("[SAAR] Syscall layer initialized successfully.\n");
    return 0;
}

SAAR_API void saar_syscall_shutdown(void) {
    printf("[SAAR] Shutting down syscall translation layer...\n");
    
    saar_binder_shutdown();
    saar_signal_shutdown();
    saar_socket_shutdown();
    saar_shutdown();
    
    printf("[SAAR] Syscall layer shut down.\n");
}

/* ──────────────────────────────────────────────
 * Syscall Dispatch (used by ART for inline syscalls)
 * ────────────────────────────────────────────── */

SAAR_API long saar_syscall(long number, ...) {
    va_list args;
    va_start(args, number);
    
    long result = -1;
    
    switch (number) {
        case SYS_read: {
            int fd = va_arg(args, int);
            void* buf = va_arg(args, void*);
            size_t count = va_arg(args, size_t);
            result = (long)saar_read(fd, buf, count);
            break;
        }
        case SYS_write: {
            int fd = va_arg(args, int);
            const void* buf = va_arg(args, const void*);
            size_t count = va_arg(args, size_t);
            result = (long)saar_write(fd, buf, count);
            break;
        }
        case SYS_open: {
            const char* path = va_arg(args, const char*);
            int flags = va_arg(args, int);
            saar_mode_t mode = va_arg(args, saar_mode_t);
            result = saar_open(path, flags, mode);
            break;
        }
        case SYS_close: {
            int fd = va_arg(args, int);
            result = saar_close(fd);
            break;
        }
        case SYS_stat: {
            const char* path = va_arg(args, const char*);
            saar_stat_t* buf = va_arg(args, saar_stat_t*);
            result = saar_stat_path(path, buf);
            break;
        }
        case SYS_fstat: {
            int fd = va_arg(args, int);
            saar_stat_t* buf = va_arg(args, saar_stat_t*);
            result = saar_fstat(fd, buf);
            break;
        }
        case SYS_mmap: {
            void* addr = va_arg(args, void*);
            size_t len = va_arg(args, size_t);
            int prot = va_arg(args, int);
            int flags = va_arg(args, int);
            int fd = va_arg(args, int);
            saar_off_t offset = va_arg(args, saar_off_t);
            void* r = saar_mmap(addr, len, prot, flags, fd, offset);
            result = (r == SAAR_MAP_FAILED) ? -1 : (long)r;
            break;
        }
        case SYS_munmap: {
            void* addr = va_arg(args, void*);
            size_t len = va_arg(args, size_t);
            result = saar_munmap(addr, len);
            break;
        }
        case SYS_mprotect: {
            void* addr = va_arg(args, void*);
            size_t len = va_arg(args, size_t);
            int prot = va_arg(args, int);
            result = saar_mprotect(addr, len, prot);
            break;
        }
        case SYS_clock_gettime: {
            saar_clockid_t clk = va_arg(args, saar_clockid_t);
            saar_timespec_t* tp = va_arg(args, saar_timespec_t*);
            result = saar_clock_gettime(clk, tp);
            break;
        }
        case SYS_gettimeofday: {
            saar_timeval_t* tv = va_arg(args, saar_timeval_t*);
            void* tz = va_arg(args, void*);
            result = saar_gettimeofday(tv, tz);
            break;
        }
        case SYS_socket: {
            int dom = va_arg(args, int);
            int type = va_arg(args, int);
            int proto = va_arg(args, int);
            result = saar_socket(dom, type, proto);
            break;
        }
        case SYS_connect: {
            int fd = va_arg(args, int);
            const saar_sockaddr_t* addr = va_arg(args, const saar_sockaddr_t*);
            uint32_t len = va_arg(args, uint32_t);
            result = saar_connect(fd, addr, len);
            break;
        }
        case SYS_epoll_create1: {
            int flags = va_arg(args, int);
            result = saar_epoll_create1(flags);
            break;
        }
        case SYS_epoll_ctl: {
            int epfd = va_arg(args, int);
            int op = va_arg(args, int);
            int fd = va_arg(args, int);
            saar_epoll_event_t* ev = va_arg(args, saar_epoll_event_t*);
            result = saar_epoll_ctl(epfd, op, fd, ev);
            break;
        }
        case SYS_epoll_wait: {
            int epfd = va_arg(args, int);
            saar_epoll_event_t* evs = va_arg(args, saar_epoll_event_t*);
            int max = va_arg(args, int);
            int timeout = va_arg(args, int);
            result = saar_epoll_wait(epfd, evs, max, timeout);
            break;
        }
        case SYS_futex: {
            volatile int* uaddr = va_arg(args, volatile int*);
            int op = va_arg(args, int);
            int val = va_arg(args, int);
            const saar_timespec_t* to = va_arg(args, const saar_timespec_t*);
            result = saar_futex(uaddr, op, val, to, NULL, 0);
            break;
        }
        case SYS_getpid:
            result = saar_getpid();
            break;
        case SYS_gettid:
            result = saar_gettid();
            break;
        case SYS_getuid:
            result = saar_getuid();
            break;
        case SYS_getgid:
            result = saar_getgid();
            break;
        case SYS_getrandom: {
            void* buf = va_arg(args, void*);
            size_t len = va_arg(args, size_t);
            unsigned int flags = va_arg(args, unsigned int);
            result = saar_getrandom(buf, len, flags);
            break;
        }
        case SYS_pipe2: {
            int* pipefd = va_arg(args, int*);
            int flags = va_arg(args, int);
            result = saar_pipe2(pipefd, flags);
            break;
        }
        case SYS_mkdir: {
            const char* path = va_arg(args, const char*);
            saar_mode_t mode = va_arg(args, saar_mode_t);
            result = saar_mkdir(path, mode);
            break;
        }
        case SYS_unlink: {
            const char* path = va_arg(args, const char*);
            result = saar_unlink(path);
            break;
        }
        case SYS_lseek: {
            int fd = va_arg(args, int);
            saar_off_t off = va_arg(args, saar_off_t);
            int whence = va_arg(args, int);
            result = (long)saar_lseek(fd, off, whence);
            break;
        }
        case SYS_rt_sigaction: {
            int sig = va_arg(args, int);
            const saar_sigaction_t* act = va_arg(args, const saar_sigaction_t*);
            saar_sigaction_t* old = va_arg(args, saar_sigaction_t*);
            result = saar_sigaction_set(sig, act, old);
            break;
        }
        case SYS_rt_sigprocmask: {
            int how = va_arg(args, int);
            const saar_sigset_t* set = va_arg(args, const saar_sigset_t*);
            saar_sigset_t* old = va_arg(args, saar_sigset_t*);
            result = saar_sigprocmask(how, set, old);
            break;
        }
        case SYS_exit: {
            int code = va_arg(args, int);
            ExitThread((DWORD)code);
            result = 0;
            break;
        }
        default:
            /* Unimplemented syscall — log and return ENOSYS */
            fprintf(stderr, "[SAAR] WARNING: Unimplemented syscall %ld\n", number);
            saar_errno = SAAR_ENOSYS;
            result = -1;
            break;
    }
    
    va_end(args);
    return result;
}
