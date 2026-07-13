/*
 * SAAR — POSIX Threads (pthreads) → Win32 Threads Shim
 */

#ifndef SAAR_PTHREAD_SHIM_H
#define SAAR_PTHREAD_SHIM_H

#include "saar/types.h"

/* ──────────────────────────────────────────────
 * pthread types mapped to Windows primitives
 * ────────────────────────────────────────────── */

typedef struct {
    HANDLE        handle;
    DWORD         thread_id;
    void*         (*start_routine)(void*);
    void*         arg;
    void*         retval;
    int           detached;
} saar_pthread_t;

typedef struct {
    int           detach_state;   /* 0 = joinable, 1 = detached */
    size_t        stack_size;
    int           priority;
} saar_pthread_attr_t;

typedef struct {
    CRITICAL_SECTION cs;
    int              initialized;
    int              type;       /* normal, recursive, errorcheck */
    DWORD            owner;
    int              count;
} saar_pthread_mutex_t;

typedef struct {
    int type;  /* PTHREAD_MUTEX_NORMAL, _RECURSIVE, _ERRORCHECK */
} saar_pthread_mutexattr_t;

typedef struct {
    CONDITION_VARIABLE cv;
    int                initialized;
} saar_pthread_cond_t;

typedef struct {
    int dummy;
} saar_pthread_condattr_t;

typedef struct {
    SRWLOCK lock;
    int     initialized;
} saar_pthread_rwlock_t;

typedef struct {
    int dummy;
} saar_pthread_rwlockattr_t;

typedef INIT_ONCE saar_pthread_once_t;
#define SAAR_PTHREAD_ONCE_INIT INIT_ONCE_STATIC_INIT

typedef DWORD saar_pthread_key_t;

/* Mutex type constants */
#define SAAR_PTHREAD_MUTEX_NORMAL     0
#define SAAR_PTHREAD_MUTEX_RECURSIVE  1
#define SAAR_PTHREAD_MUTEX_ERRORCHECK 2

/* Detach state constants */
#define SAAR_PTHREAD_CREATE_JOINABLE  0
#define SAAR_PTHREAD_CREATE_DETACHED  1

/* ──────────────────────────────────────────────
 * Thread functions
 * ────────────────────────────────────────────── */

SAAR_API int saar_pthread_create(saar_pthread_t* thread,
                                  const saar_pthread_attr_t* attr,
                                  void* (*start_routine)(void*),
                                  void* arg);
SAAR_API int saar_pthread_join(saar_pthread_t thread, void** retval);
SAAR_API int saar_pthread_detach(saar_pthread_t thread);
SAAR_API saar_pthread_t saar_pthread_self(void);
SAAR_API int saar_pthread_equal(saar_pthread_t t1, saar_pthread_t t2);
SAAR_API void saar_pthread_exit(void* retval);

/* Attributes */
SAAR_API int saar_pthread_attr_init(saar_pthread_attr_t* attr);
SAAR_API int saar_pthread_attr_destroy(saar_pthread_attr_t* attr);
SAAR_API int saar_pthread_attr_setdetachstate(saar_pthread_attr_t* attr, int state);
SAAR_API int saar_pthread_attr_setstacksize(saar_pthread_attr_t* attr, size_t stacksize);

/* Mutex */
SAAR_API int saar_pthread_mutex_init(saar_pthread_mutex_t* mutex,
                                      const saar_pthread_mutexattr_t* attr);
SAAR_API int saar_pthread_mutex_destroy(saar_pthread_mutex_t* mutex);
SAAR_API int saar_pthread_mutex_lock(saar_pthread_mutex_t* mutex);
SAAR_API int saar_pthread_mutex_trylock(saar_pthread_mutex_t* mutex);
SAAR_API int saar_pthread_mutex_unlock(saar_pthread_mutex_t* mutex);

SAAR_API int saar_pthread_mutexattr_init(saar_pthread_mutexattr_t* attr);
SAAR_API int saar_pthread_mutexattr_destroy(saar_pthread_mutexattr_t* attr);
SAAR_API int saar_pthread_mutexattr_settype(saar_pthread_mutexattr_t* attr, int type);

/* Condition variables */
SAAR_API int saar_pthread_cond_init(saar_pthread_cond_t* cond,
                                     const saar_pthread_condattr_t* attr);
SAAR_API int saar_pthread_cond_destroy(saar_pthread_cond_t* cond);
SAAR_API int saar_pthread_cond_wait(saar_pthread_cond_t* cond,
                                     saar_pthread_mutex_t* mutex);
SAAR_API int saar_pthread_cond_timedwait(saar_pthread_cond_t* cond,
                                          saar_pthread_mutex_t* mutex,
                                          const saar_timespec_t* abstime);
SAAR_API int saar_pthread_cond_signal(saar_pthread_cond_t* cond);
SAAR_API int saar_pthread_cond_broadcast(saar_pthread_cond_t* cond);

/* Read-write locks */
SAAR_API int saar_pthread_rwlock_init(saar_pthread_rwlock_t* rwlock,
                                       const saar_pthread_rwlockattr_t* attr);
SAAR_API int saar_pthread_rwlock_destroy(saar_pthread_rwlock_t* rwlock);
SAAR_API int saar_pthread_rwlock_rdlock(saar_pthread_rwlock_t* rwlock);
SAAR_API int saar_pthread_rwlock_wrlock(saar_pthread_rwlock_t* rwlock);
SAAR_API int saar_pthread_rwlock_unlock(saar_pthread_rwlock_t* rwlock);

/* Once */
SAAR_API int saar_pthread_once(saar_pthread_once_t* once, void (*init_fn)(void));

/* Thread-local storage */
SAAR_API int  saar_pthread_key_create(saar_pthread_key_t* key, void (*destructor)(void*));
SAAR_API int  saar_pthread_key_delete(saar_pthread_key_t key);
SAAR_API void* saar_pthread_getspecific(saar_pthread_key_t key);
SAAR_API int  saar_pthread_setspecific(saar_pthread_key_t key, const void* value);

#endif /* SAAR_PTHREAD_SHIM_H */
