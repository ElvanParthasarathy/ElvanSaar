/*
 * SAAR — Signal Shim Implementation
 *
 * Maps Linux signals to Windows Structured Exception Handling.
 * Most signals are stored in a handler table but not delivered
 * in the traditional Unix sense. Key mappings:
 *   SIGSEGV → ACCESS_VIOLATION exception
 *   SIGFPE  → arithmetic exception
 *   SIGPIPE → ignored (WinSock returns errors instead)
 */

#include "saar/signal_shim.h"
#include <stdio.h>
#include <string.h>

/* ──────────────────────────────────────────────
 * Signal handler table
 * ────────────────────────────────────────────── */

static saar_sigaction_t g_signal_handlers[SAAR_MAX_SIGNALS];
static saar_sigset_t    g_signal_mask;
static CRITICAL_SECTION g_signal_lock;
static PVOID            g_veh_handle = NULL;

/* ──────────────────────────────────────────────
 * Vectored Exception Handler (catches access violations etc.)
 * ────────────────────────────────────────────── */

static LONG WINAPI saar_exception_handler(EXCEPTION_POINTERS* ep) {
    int signum = 0;
    
    switch (ep->ExceptionRecord->ExceptionCode) {
        case EXCEPTION_ACCESS_VIOLATION:
        case EXCEPTION_STACK_OVERFLOW:
            signum = SAAR_SIGSEGV;
            break;
        case EXCEPTION_INT_DIVIDE_BY_ZERO:
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:
            signum = SAAR_SIGFPE;
            break;
        case EXCEPTION_ILLEGAL_INSTRUCTION:
            signum = SAAR_SIGILL;
            break;
        case EXCEPTION_BREAKPOINT:
        case EXCEPTION_SINGLE_STEP:
            signum = SAAR_SIGTRAP;
            break;
        default:
            return EXCEPTION_CONTINUE_SEARCH;
    }
    
    /* Check if we have a handler registered */
    EnterCriticalSection(&g_signal_lock);
    saar_sigaction_t* sa = &g_signal_handlers[signum];
    
    if (sa->sa_flags & SAAR_SA_SIGINFO) {
        if (sa->sa_sigaction) {
            saar_siginfo_t si;
            memset(&si, 0, sizeof(si));
            si.si_signo = signum;
            si._sifields._sigfault.si_addr = 
                (void*)ep->ExceptionRecord->ExceptionAddress;
            
            LeaveCriticalSection(&g_signal_lock);
            sa->sa_sigaction(signum, &si, ep->ContextRecord);
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    } else {
        void (*handler)(int) = sa->sa_handler;
        if (handler && handler != SAAR_SIG_DFL && handler != SAAR_SIG_IGN) {
            LeaveCriticalSection(&g_signal_lock);
            handler(signum);
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    
    LeaveCriticalSection(&g_signal_lock);
    
    /* SIG_IGN — continue */
    if (sa->sa_handler == SAAR_SIG_IGN) {
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    
    /* SIG_DFL — let Windows handle it */
    return EXCEPTION_CONTINUE_SEARCH;
}

/* ──────────────────────────────────────────────
 * Initialization
 * ────────────────────────────────────────────── */

SAAR_API void saar_signal_init(void) {
    InitializeCriticalSection(&g_signal_lock);
    memset(g_signal_handlers, 0, sizeof(g_signal_handlers));
    saar_sigemptyset(&g_signal_mask);
    
    /* Set default handlers */
    for (int i = 0; i < SAAR_MAX_SIGNALS; i++) {
        g_signal_handlers[i].sa_handler = SAAR_SIG_DFL;
    }
    
    /* SIGPIPE should be ignored by default (WinSock returns errors) */
    g_signal_handlers[SAAR_SIGPIPE].sa_handler = SAAR_SIG_IGN;
    
    /* Install Vectored Exception Handler */
    g_veh_handle = AddVectoredExceptionHandler(1, saar_exception_handler);
}

SAAR_API void saar_signal_shutdown(void) {
    if (g_veh_handle) {
        RemoveVectoredExceptionHandler(g_veh_handle);
        g_veh_handle = NULL;
    }
    DeleteCriticalSection(&g_signal_lock);
}

/* ──────────────────────────────────────────────
 * sigset operations
 * ────────────────────────────────────────────── */

SAAR_API int saar_sigemptyset(saar_sigset_t* set) {
    if (!set) return -1;
    set->bits[0] = 0;
    return 0;
}

SAAR_API int saar_sigfillset(saar_sigset_t* set) {
    if (!set) return -1;
    set->bits[0] = ~(uint64_t)0;
    return 0;
}

SAAR_API int saar_sigaddset(saar_sigset_t* set, int signum) {
    if (!set || signum < 1 || signum >= SAAR_MAX_SIGNALS) return -1;
    set->bits[0] |= (1ULL << signum);
    return 0;
}

SAAR_API int saar_sigdelset(saar_sigset_t* set, int signum) {
    if (!set || signum < 1 || signum >= SAAR_MAX_SIGNALS) return -1;
    set->bits[0] &= ~(1ULL << signum);
    return 0;
}

SAAR_API int saar_sigismember(const saar_sigset_t* set, int signum) {
    if (!set || signum < 1 || signum >= SAAR_MAX_SIGNALS) return -1;
    return (set->bits[0] & (1ULL << signum)) ? 1 : 0;
}

/* ──────────────────────────────────────────────
 * Signal handling
 * ────────────────────────────────────────────── */

SAAR_API int saar_sigaction_set(int signum, const saar_sigaction_t* act,
                                 saar_sigaction_t* oldact) {
    if (signum < 1 || signum >= SAAR_MAX_SIGNALS) {
        saar_errno = SAAR_EINVAL;
        return -1;
    }
    
    /* Can't catch SIGKILL or SIGSTOP */
    if (signum == SAAR_SIGKILL || signum == SAAR_SIGSTOP) {
        saar_errno = SAAR_EINVAL;
        return -1;
    }
    
    EnterCriticalSection(&g_signal_lock);
    
    if (oldact) {
        *oldact = g_signal_handlers[signum];
    }
    
    if (act) {
        g_signal_handlers[signum] = *act;
    }
    
    LeaveCriticalSection(&g_signal_lock);
    return 0;
}

SAAR_API int saar_sigprocmask(int how, const saar_sigset_t* set, saar_sigset_t* oldset) {
    EnterCriticalSection(&g_signal_lock);
    
    if (oldset) {
        *oldset = g_signal_mask;
    }
    
    if (set) {
        switch (how) {
            case SAAR_SIG_BLOCK:
                g_signal_mask.bits[0] |= set->bits[0];
                break;
            case SAAR_SIG_UNBLOCK:
                g_signal_mask.bits[0] &= ~set->bits[0];
                break;
            case SAAR_SIG_SETMASK:
                g_signal_mask = *set;
                break;
        }
    }
    
    LeaveCriticalSection(&g_signal_lock);
    return 0;
}

SAAR_API int saar_kill(saar_pid_t pid, int sig) {
    (void)pid;
    if (sig == 0) return 0; /* Signal 0 = check if process exists */
    
    /* For self-signals, invoke the handler directly */
    if (pid == saar_getpid() || pid == 0) {
        EnterCriticalSection(&g_signal_lock);
        saar_sigaction_t* sa = &g_signal_handlers[sig];
        void (*handler)(int) = sa->sa_handler;
        LeaveCriticalSection(&g_signal_lock);
        
        if (handler && handler != SAAR_SIG_DFL && handler != SAAR_SIG_IGN) {
            handler(sig);
        }
        return 0;
    }
    
    return 0;
}

SAAR_API int saar_tgkill(saar_pid_t tgid, saar_pid_t tid, int sig) {
    (void)tgid; (void)tid;
    return saar_kill(saar_getpid(), sig);
}
