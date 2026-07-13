/*
 * SAAR Syscall Layer — Main Router
 *
 * Central dispatch for translated Linux syscalls.
 * Initializes all subsystems and manages the FD table.
 */

#ifndef SAAR_SYSCALL_ROUTER_H
#define SAAR_SYSCALL_ROUTER_H

#include "saar/types.h"

/* ──────────────────────────────────────────────
 * Syscall Router — Central dispatch
 * ────────────────────────────────────────────── */

/* Initialize the entire syscall translation layer */
SAAR_API int saar_syscall_init(void);

/* Shutdown and cleanup */
SAAR_API void saar_syscall_shutdown(void);

/* Direct syscall dispatch (used by ART's inline syscalls) */
SAAR_API long saar_syscall(long number, ...);

/* ──────────────────────────────────────────────
 * Linux syscall numbers (x86-64)
 * ────────────────────────────────────────────── */

#define SYS_read            0
#define SYS_write           1
#define SYS_open            2
#define SYS_close           3
#define SYS_stat            4
#define SYS_fstat           5
#define SYS_lstat           6
#define SYS_poll            7
#define SYS_lseek           8
#define SYS_mmap            9
#define SYS_mprotect        10
#define SYS_munmap          11
#define SYS_brk             12
#define SYS_ioctl           16
#define SYS_access          21
#define SYS_pipe            22
#define SYS_dup             32
#define SYS_dup2            33
#define SYS_socket          41
#define SYS_connect         42
#define SYS_accept          43
#define SYS_sendto          44
#define SYS_recvfrom        45
#define SYS_bind            49
#define SYS_listen          50
#define SYS_getsockname     51
#define SYS_getpeername     52
#define SYS_setsockopt      54
#define SYS_getsockopt      55
#define SYS_clone           56
#define SYS_exit            60
#define SYS_fcntl           72
#define SYS_flock           73
#define SYS_fsync           74
#define SYS_getcwd          79
#define SYS_mkdir           83
#define SYS_rmdir           84
#define SYS_unlink          87
#define SYS_chmod           90
#define SYS_chown           92
#define SYS_getuid          102
#define SYS_getgid          104
#define SYS_gettimeofday    96
#define SYS_clock_gettime   228
#define SYS_clock_getres    229
#define SYS_epoll_create    213
#define SYS_epoll_ctl       233
#define SYS_epoll_wait      232
#define SYS_eventfd2        290
#define SYS_futex           202
#define SYS_getpid          39
#define SYS_gettid          186
#define SYS_kill            62
#define SYS_tgkill          234
#define SYS_rt_sigaction    13
#define SYS_rt_sigprocmask  14
#define SYS_pipe2           293
#define SYS_epoll_create1   291
#define SYS_getrandom       318
#define SYS_memfd_create    319

#endif /* SAAR_SYSCALL_ROUTER_H */
