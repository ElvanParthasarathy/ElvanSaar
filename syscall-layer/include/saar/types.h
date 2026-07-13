/*
 * SAAR Syscall Layer — Core Type Definitions
 * 
 * Defines Linux-compatible types used throughout the syscall translation layer.
 * These types allow Android/Linux code to compile against our Windows shims.
 */

#ifndef SAAR_TYPES_H
#define SAAR_TYPES_H

#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
    
    #ifdef SAAR_SYSCALL_LAYER
        #define SAAR_API __declspec(dllexport)
    #else
        #define SAAR_API __declspec(dllimport)
    #endif
#else
    #define SAAR_API
#endif

/* ──────────────────────────────────────────────
 * Linux-compatible type aliases
 * ────────────────────────────────────────────── */

typedef int64_t  saar_ssize_t;
typedef uint64_t saar_size_t;
typedef int64_t  saar_off_t;
typedef int32_t  saar_pid_t;
typedef uint32_t saar_uid_t;
typedef uint32_t saar_gid_t;
typedef uint32_t saar_mode_t;
typedef int32_t  saar_clockid_t;

/* Linux file descriptor — maps to a handle slot */
typedef int saar_fd_t;

/* ──────────────────────────────────────────────
 * Linux time structures
 * ────────────────────────────────────────────── */

typedef struct saar_timespec {
    int64_t tv_sec;
    int64_t tv_nsec;
} saar_timespec_t;

typedef struct saar_timeval {
    int64_t tv_sec;
    int64_t tv_usec;
} saar_timeval_t;

/* ──────────────────────────────────────────────
 * File descriptor table (Linux fd → Windows HANDLE)
 * ────────────────────────────────────────────── */

#define SAAR_MAX_FDS 4096

typedef enum {
    SAAR_FD_TYPE_NONE = 0,
    SAAR_FD_TYPE_FILE,
    SAAR_FD_TYPE_SOCKET,
    SAAR_FD_TYPE_PIPE,
    SAAR_FD_TYPE_EPOLL,
    SAAR_FD_TYPE_EVENT,
    SAAR_FD_TYPE_BINDER,
} saar_fd_type_t;

typedef struct saar_fd_entry {
    saar_fd_type_t type;
    HANDLE         handle;
    SOCKET         socket;      /* Only for SAAR_FD_TYPE_SOCKET */
    int            flags;
    void*          user_data;   /* Type-specific data */
} saar_fd_entry_t;

/* Global FD table — initialized once at startup */
typedef struct saar_fd_table {
    saar_fd_entry_t entries[SAAR_MAX_FDS];
    CRITICAL_SECTION lock;
    int next_fd;
} saar_fd_table_t;

/* ──────────────────────────────────────────────
 * Error codes (Linux errno → Windows mapping)
 * ────────────────────────────────────────────── */

#define SAAR_EPERM       1
#define SAAR_ENOENT      2
#define SAAR_ESRCH       3
#define SAAR_EINTR       4
#define SAAR_EIO         5
#define SAAR_ENXIO       6
#define SAAR_EBADF       9
#define SAAR_EAGAIN      11
#define SAAR_ENOMEM      12
#define SAAR_EACCES      13
#define SAAR_EFAULT      14
#define SAAR_EBUSY       16
#define SAAR_EEXIST      17
#define SAAR_ENODEV      19
#define SAAR_ENOTDIR     20
#define SAAR_EISDIR      21
#define SAAR_EINVAL      22
#define SAAR_EMFILE      24
#define SAAR_ENOSPC      28
#define SAAR_EPIPE       32
#define SAAR_ECONNREFUSED 111
#define SAAR_ETIMEDOUT    110
#define SAAR_EWOULDBLOCK  SAAR_EAGAIN
#define SAAR_ENOSYS       38
#define SAAR_ENOTSOCK     88
#define SAAR_EAFNOSUPPORT 97

/* Thread-local errno for the shim layer */
SAAR_API int* saar_errno_location(void);
#define saar_errno (*saar_errno_location())

/* ──────────────────────────────────────────────
 * Initialization / shutdown
 * ────────────────────────────────────────────── */

SAAR_API int  saar_init(void);
SAAR_API void saar_shutdown(void);

/* Get the global FD table */
SAAR_API saar_fd_table_t* saar_get_fd_table(void);

/* Allocate / free a file descriptor slot */
SAAR_API saar_fd_t saar_fd_alloc(saar_fd_type_t type, HANDLE handle);
SAAR_API saar_fd_t saar_fd_alloc_socket(SOCKET sock);
SAAR_API int       saar_fd_free(saar_fd_t fd);
SAAR_API saar_fd_entry_t* saar_fd_get(saar_fd_t fd);

/* Convert Windows error to Linux errno */
SAAR_API int saar_win_error_to_errno(DWORD win_error);

#endif /* SAAR_TYPES_H */
