/*
 * SAAR — Signal Shim (Linux signals → Windows exceptions/events)
 */

#ifndef SAAR_SIGNAL_SHIM_H
#define SAAR_SIGNAL_SHIM_H

#include "saar/types.h"

/* Signal numbers (Linux) */
#define SAAR_SIGHUP     1
#define SAAR_SIGINT     2
#define SAAR_SIGQUIT    3
#define SAAR_SIGILL     4
#define SAAR_SIGTRAP    5
#define SAAR_SIGABRT    6
#define SAAR_SIGBUS     7
#define SAAR_SIGFPE     8
#define SAAR_SIGKILL    9
#define SAAR_SIGUSR1    10
#define SAAR_SIGSEGV    11
#define SAAR_SIGUSR2    12
#define SAAR_SIGPIPE    13
#define SAAR_SIGALRM    14
#define SAAR_SIGTERM    15
#define SAAR_SIGCHLD    17
#define SAAR_SIGCONT    18
#define SAAR_SIGSTOP    19
#define SAAR_SIGTSTP    20
#define SAAR_SIGRTMIN   32
#define SAAR_MAX_SIGNALS 64

/* Signal action flags */
#define SAAR_SA_NOCLDSTOP  0x00000001
#define SAAR_SA_NOCLDWAIT  0x00000002
#define SAAR_SA_SIGINFO    0x00000004
#define SAAR_SA_RESTART    0x10000000
#define SAAR_SA_NODEFER    0x40000000
#define SAAR_SA_RESETHAND  0x80000000

/* Signal handler types */
#define SAAR_SIG_DFL ((void(*)(int))0)
#define SAAR_SIG_IGN ((void(*)(int))1)
#define SAAR_SIG_ERR ((void(*)(int))-1)

/* sigset_t */
typedef struct {
    uint64_t bits[1];
} saar_sigset_t;

/* siginfo_t (simplified) */
typedef struct {
    int si_signo;
    int si_errno;
    int si_code;
    union {
        int si_pid;
        struct {
            void* si_addr;
        } _sigfault;
    } _sifields;
} saar_siginfo_t;

/* sigaction structure */
typedef struct {
    union {
        void (*sa_handler)(int);
        void (*sa_sigaction)(int, saar_siginfo_t*, void*);
    };
    saar_sigset_t sa_mask;
    int           sa_flags;
    void          (*sa_restorer)(void);
} saar_sigaction_t;

/* Signal mask operations */
#define SAAR_SIG_BLOCK   0
#define SAAR_SIG_UNBLOCK 1
#define SAAR_SIG_SETMASK 2

SAAR_API int saar_sigemptyset(saar_sigset_t* set);
SAAR_API int saar_sigfillset(saar_sigset_t* set);
SAAR_API int saar_sigaddset(saar_sigset_t* set, int signum);
SAAR_API int saar_sigdelset(saar_sigset_t* set, int signum);
SAAR_API int saar_sigismember(const saar_sigset_t* set, int signum);

/* Signal handling */
SAAR_API int saar_sigaction_set(int signum, const saar_sigaction_t* act,
                                 saar_sigaction_t* oldact);
SAAR_API int saar_sigprocmask(int how, const saar_sigset_t* set, saar_sigset_t* oldset);
SAAR_API int saar_kill(saar_pid_t pid, int sig);
SAAR_API int saar_tgkill(saar_pid_t tgid, saar_pid_t tid, int sig);

/* Initialize Windows structured exception handler for signal emulation */
SAAR_API void saar_signal_init(void);
SAAR_API void saar_signal_shutdown(void);

#endif /* SAAR_SIGNAL_SHIM_H */
