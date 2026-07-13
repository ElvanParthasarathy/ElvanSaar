/*
 * SAAR — POSIX Threads Shim Implementation
 *
 * Maps pthreads API to Windows threading primitives:
 *   pthread_create    → CreateThread
 *   pthread_mutex     → CRITICAL_SECTION
 *   pthread_cond      → CONDITION_VARIABLE
 *   pthread_rwlock    → SRWLOCK
 *   pthread_once      → INIT_ONCE
 *   pthread_key       → TlsAlloc/TlsFree
 */

#include "saar/pthread_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ──────────────────────────────────────────────
 * Thread wrapper (bridges Windows thread callback to pthread signature)
 * ────────────────────────────────────────────── */

typedef struct {
    void* (*start_routine)(void*);
    void* arg;
    saar_pthread_t* thread_storage;
} saar_thread_trampoline_t;

static DWORD WINAPI saar_thread_entry(LPVOID param) {
    saar_thread_trampoline_t* tramp = (saar_thread_trampoline_t*)param;
    void* (*routine)(void*) = tramp->start_routine;
    void* arg = tramp->arg;
    saar_pthread_t* storage = tramp->thread_storage;
    free(tramp);
    
    void* retval = routine(arg);
    
    if (storage) {
        storage->retval = retval;
    }
    return 0;
}

/* ──────────────────────────────────────────────
 * Thread operations
 * ────────────────────────────────────────────── */

SAAR_API int saar_pthread_create(saar_pthread_t* thread,
                                  const saar_pthread_attr_t* attr,
                                  void* (*start_routine)(void*),
                                  void* arg) {
    if (!thread || !start_routine) return SAAR_EINVAL;
    
    saar_thread_trampoline_t* tramp = (saar_thread_trampoline_t*)
        malloc(sizeof(saar_thread_trampoline_t));
    if (!tramp) return SAAR_ENOMEM;
    
    tramp->start_routine = start_routine;
    tramp->arg = arg;
    tramp->thread_storage = thread;
    
    thread->start_routine = start_routine;
    thread->arg = arg;
    thread->retval = NULL;
    thread->detached = (attr && attr->detach_state == SAAR_PTHREAD_CREATE_DETACHED) ? 1 : 0;
    
    SIZE_T stack_size = (attr && attr->stack_size > 0) ? attr->stack_size : 0;
    
    thread->handle = CreateThread(
        NULL,           /* Security attributes */
        stack_size,     /* Stack size (0 = default) */
        saar_thread_entry,
        tramp,
        0,              /* Run immediately */
        &thread->thread_id
    );
    
    if (!thread->handle) {
        free(tramp);
        return SAAR_EAGAIN;
    }
    
    if (thread->detached) {
        CloseHandle(thread->handle);
        thread->handle = NULL;
    }
    
    return 0;
}

SAAR_API int saar_pthread_join(saar_pthread_t thread, void** retval) {
    if (!thread.handle || thread.detached) return SAAR_EINVAL;
    
    DWORD wait_result = WaitForSingleObject(thread.handle, INFINITE);
    if (wait_result != WAIT_OBJECT_0) return SAAR_EINVAL;
    
    if (retval) {
        *retval = thread.retval;
    }
    
    CloseHandle(thread.handle);
    return 0;
}

SAAR_API int saar_pthread_detach(saar_pthread_t thread) {
    if (thread.handle) {
        CloseHandle(thread.handle);
    }
    return 0;
}

SAAR_API saar_pthread_t saar_pthread_self(void) {
    saar_pthread_t self;
    memset(&self, 0, sizeof(self));
    self.handle = GetCurrentThread();
    self.thread_id = GetCurrentThreadId();
    return self;
}

SAAR_API int saar_pthread_equal(saar_pthread_t t1, saar_pthread_t t2) {
    return t1.thread_id == t2.thread_id;
}

SAAR_API void saar_pthread_exit(void* retval) {
    (void)retval;
    ExitThread(0);
}

/* ──────────────────────────────────────────────
 * Attributes
 * ────────────────────────────────────────────── */

SAAR_API int saar_pthread_attr_init(saar_pthread_attr_t* attr) {
    if (!attr) return SAAR_EINVAL;
    attr->detach_state = SAAR_PTHREAD_CREATE_JOINABLE;
    attr->stack_size = 0;
    attr->priority = 0;
    return 0;
}

SAAR_API int saar_pthread_attr_destroy(saar_pthread_attr_t* attr) {
    (void)attr;
    return 0;
}

SAAR_API int saar_pthread_attr_setdetachstate(saar_pthread_attr_t* attr, int state) {
    if (!attr) return SAAR_EINVAL;
    attr->detach_state = state;
    return 0;
}

SAAR_API int saar_pthread_attr_setstacksize(saar_pthread_attr_t* attr, size_t stacksize) {
    if (!attr) return SAAR_EINVAL;
    attr->stack_size = stacksize;
    return 0;
}

/* ──────────────────────────────────────────────
 * Mutex
 * ────────────────────────────────────────────── */

SAAR_API int saar_pthread_mutex_init(saar_pthread_mutex_t* mutex,
                                      const saar_pthread_mutexattr_t* attr) {
    if (!mutex) return SAAR_EINVAL;
    InitializeCriticalSection(&mutex->cs);
    mutex->initialized = 1;
    mutex->type = (attr) ? attr->type : SAAR_PTHREAD_MUTEX_NORMAL;
    mutex->owner = 0;
    mutex->count = 0;
    return 0;
}

SAAR_API int saar_pthread_mutex_destroy(saar_pthread_mutex_t* mutex) {
    if (!mutex || !mutex->initialized) return SAAR_EINVAL;
    DeleteCriticalSection(&mutex->cs);
    mutex->initialized = 0;
    return 0;
}

SAAR_API int saar_pthread_mutex_lock(saar_pthread_mutex_t* mutex) {
    if (!mutex) return SAAR_EINVAL;
    
    /* Lazy initialization (static mutexes) */
    if (!mutex->initialized) {
        saar_pthread_mutex_init(mutex, NULL);
    }
    
    EnterCriticalSection(&mutex->cs);
    mutex->owner = GetCurrentThreadId();
    mutex->count++;
    return 0;
}

SAAR_API int saar_pthread_mutex_trylock(saar_pthread_mutex_t* mutex) {
    if (!mutex) return SAAR_EINVAL;
    if (!mutex->initialized) {
        saar_pthread_mutex_init(mutex, NULL);
    }
    
    if (TryEnterCriticalSection(&mutex->cs)) {
        mutex->owner = GetCurrentThreadId();
        mutex->count++;
        return 0;
    }
    return SAAR_EBUSY;
}

SAAR_API int saar_pthread_mutex_unlock(saar_pthread_mutex_t* mutex) {
    if (!mutex || !mutex->initialized) return SAAR_EINVAL;
    mutex->count--;
    if (mutex->count == 0) {
        mutex->owner = 0;
    }
    LeaveCriticalSection(&mutex->cs);
    return 0;
}

SAAR_API int saar_pthread_mutexattr_init(saar_pthread_mutexattr_t* attr) {
    if (!attr) return SAAR_EINVAL;
    attr->type = SAAR_PTHREAD_MUTEX_NORMAL;
    return 0;
}

SAAR_API int saar_pthread_mutexattr_destroy(saar_pthread_mutexattr_t* attr) {
    (void)attr;
    return 0;
}

SAAR_API int saar_pthread_mutexattr_settype(saar_pthread_mutexattr_t* attr, int type) {
    if (!attr) return SAAR_EINVAL;
    attr->type = type;
    return 0;
}

/* ──────────────────────────────────────────────
 * Condition Variables
 * ────────────────────────────────────────────── */

SAAR_API int saar_pthread_cond_init(saar_pthread_cond_t* cond,
                                     const saar_pthread_condattr_t* attr) {
    (void)attr;
    if (!cond) return SAAR_EINVAL;
    InitializeConditionVariable(&cond->cv);
    cond->initialized = 1;
    return 0;
}

SAAR_API int saar_pthread_cond_destroy(saar_pthread_cond_t* cond) {
    if (!cond) return SAAR_EINVAL;
    cond->initialized = 0;
    return 0; /* Windows CV doesn't need explicit destruction */
}

SAAR_API int saar_pthread_cond_wait(saar_pthread_cond_t* cond,
                                     saar_pthread_mutex_t* mutex) {
    if (!cond || !mutex) return SAAR_EINVAL;
    if (!cond->initialized) saar_pthread_cond_init(cond, NULL);
    
    SleepConditionVariableCS(&cond->cv, &mutex->cs, INFINITE);
    return 0;
}

SAAR_API int saar_pthread_cond_timedwait(saar_pthread_cond_t* cond,
                                          saar_pthread_mutex_t* mutex,
                                          const saar_timespec_t* abstime) {
    if (!cond || !mutex || !abstime) return SAAR_EINVAL;
    if (!cond->initialized) saar_pthread_cond_init(cond, NULL);
    
    /* Convert absolute time to relative milliseconds */
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER now;
    now.LowPart = ft.dwLowDateTime;
    now.HighPart = ft.dwHighDateTime;
    
    int64_t now_ms = (int64_t)(now.QuadPart / 10000) - 11644473600000LL;
    int64_t target_ms = abstime->tv_sec * 1000 + abstime->tv_nsec / 1000000;
    int64_t wait_ms = target_ms - now_ms;
    
    if (wait_ms < 0) wait_ms = 0;
    
    if (!SleepConditionVariableCS(&cond->cv, &mutex->cs, (DWORD)wait_ms)) {
        if (GetLastError() == ERROR_TIMEOUT) return SAAR_ETIMEDOUT;
        return SAAR_EINVAL;
    }
    return 0;
}

SAAR_API int saar_pthread_cond_signal(saar_pthread_cond_t* cond) {
    if (!cond) return SAAR_EINVAL;
    if (!cond->initialized) saar_pthread_cond_init(cond, NULL);
    WakeConditionVariable(&cond->cv);
    return 0;
}

SAAR_API int saar_pthread_cond_broadcast(saar_pthread_cond_t* cond) {
    if (!cond) return SAAR_EINVAL;
    if (!cond->initialized) saar_pthread_cond_init(cond, NULL);
    WakeAllConditionVariable(&cond->cv);
    return 0;
}

/* ──────────────────────────────────────────────
 * Read-Write Locks
 * ────────────────────────────────────────────── */

SAAR_API int saar_pthread_rwlock_init(saar_pthread_rwlock_t* rwlock,
                                       const saar_pthread_rwlockattr_t* attr) {
    (void)attr;
    if (!rwlock) return SAAR_EINVAL;
    InitializeSRWLock(&rwlock->lock);
    rwlock->initialized = 1;
    return 0;
}

SAAR_API int saar_pthread_rwlock_destroy(saar_pthread_rwlock_t* rwlock) {
    if (!rwlock) return SAAR_EINVAL;
    rwlock->initialized = 0;
    return 0; /* SRWLock doesn't require destruction */
}

SAAR_API int saar_pthread_rwlock_rdlock(saar_pthread_rwlock_t* rwlock) {
    if (!rwlock) return SAAR_EINVAL;
    if (!rwlock->initialized) saar_pthread_rwlock_init(rwlock, NULL);
    AcquireSRWLockShared(&rwlock->lock);
    return 0;
}

SAAR_API int saar_pthread_rwlock_wrlock(saar_pthread_rwlock_t* rwlock) {
    if (!rwlock) return SAAR_EINVAL;
    if (!rwlock->initialized) saar_pthread_rwlock_init(rwlock, NULL);
    AcquireSRWLockExclusive(&rwlock->lock);
    return 0;
}

SAAR_API int saar_pthread_rwlock_unlock(saar_pthread_rwlock_t* rwlock) {
    if (!rwlock || !rwlock->initialized) return SAAR_EINVAL;
    /* 
     * Windows SRWLock requires knowing whether we hold shared or exclusive.
     * For simplicity in v1, try releasing exclusive first. 
     * A production shim would track lock type per-thread.
     */
    ReleaseSRWLockExclusive(&rwlock->lock);
    return 0;
}

/* ──────────────────────────────────────────────
 * Once
 * ────────────────────────────────────────────── */

static BOOL CALLBACK saar_once_callback(PINIT_ONCE once, PVOID param, PVOID* ctx) {
    (void)once;
    (void)ctx;
    void (*init_fn)(void) = (void (*)(void))param;
    init_fn();
    return TRUE;
}

SAAR_API int saar_pthread_once(saar_pthread_once_t* once, void (*init_fn)(void)) {
    if (!once || !init_fn) return SAAR_EINVAL;
    InitOnceExecuteOnce(once, saar_once_callback, (PVOID)init_fn, NULL);
    return 0;
}

/* ──────────────────────────────────────────────
 * Thread-Local Storage
 * ────────────────────────────────────────────── */

SAAR_API int saar_pthread_key_create(saar_pthread_key_t* key, void (*destructor)(void*)) {
    (void)destructor; /* Windows TLS doesn't support per-key destructors natively */
    if (!key) return SAAR_EINVAL;
    *key = TlsAlloc();
    if (*key == TLS_OUT_OF_INDEXES) return SAAR_EAGAIN;
    return 0;
}

SAAR_API int saar_pthread_key_delete(saar_pthread_key_t key) {
    return TlsFree(key) ? 0 : SAAR_EINVAL;
}

SAAR_API void* saar_pthread_getspecific(saar_pthread_key_t key) {
    return TlsGetValue(key);
}

SAAR_API int saar_pthread_setspecific(saar_pthread_key_t key, const void* value) {
    return TlsSetValue(key, (LPVOID)value) ? 0 : SAAR_EINVAL;
}
