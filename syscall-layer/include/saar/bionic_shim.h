/*
 * SAAR — Bionic libc Shim (Android's libc → MSVC CRT)
 */

#ifndef SAAR_BIONIC_SHIM_H
#define SAAR_BIONIC_SHIM_H

#include "saar/types.h"

/* ──────────────────────────────────────────────
 * Clock IDs (Linux clockid_t)
 * ────────────────────────────────────────────── */
#define SAAR_CLOCK_REALTIME           0
#define SAAR_CLOCK_MONOTONIC          1
#define SAAR_CLOCK_PROCESS_CPUTIME_ID 2
#define SAAR_CLOCK_THREAD_CPUTIME_ID  3
#define SAAR_CLOCK_MONOTONIC_RAW      4
#define SAAR_CLOCK_REALTIME_COARSE    5
#define SAAR_CLOCK_MONOTONIC_COARSE   6
#define SAAR_CLOCK_BOOTTIME           7

/* ──────────────────────────────────────────────
 * prctl constants
 * ────────────────────────────────────────────── */
#define SAAR_PR_SET_NAME        15
#define SAAR_PR_GET_NAME        16
#define SAAR_PR_SET_DUMPABLE    4
#define SAAR_PR_GET_DUMPABLE    3

/* ──────────────────────────────────────────────
 * System property keys (Android build.prop spoofing)
 * ────────────────────────────────────────────── */
#define SAAR_PROP_MAX_KEY   256
#define SAAR_PROP_MAX_VALUE 256

typedef struct saar_system_property {
    char key[SAAR_PROP_MAX_KEY];
    char value[SAAR_PROP_MAX_VALUE];
} saar_system_property_t;

/* ──────────────────────────────────────────────
 * Time functions
 * ────────────────────────────────────────────── */
SAAR_API int saar_clock_gettime(saar_clockid_t clock_id, saar_timespec_t* tp);
SAAR_API int saar_clock_getres(saar_clockid_t clock_id, saar_timespec_t* res);
SAAR_API int saar_gettimeofday(saar_timeval_t* tv, void* tz);
SAAR_API int saar_nanosleep(const saar_timespec_t* req, saar_timespec_t* rem);
SAAR_API unsigned int saar_sleep(unsigned int seconds);
SAAR_API int saar_usleep(uint64_t usec);

/* ──────────────────────────────────────────────
 * Process/thread info
 * ────────────────────────────────────────────── */
SAAR_API saar_pid_t saar_getpid(void);
SAAR_API saar_pid_t saar_gettid(void);
SAAR_API saar_uid_t saar_getuid(void);
SAAR_API saar_gid_t saar_getgid(void);
SAAR_API int saar_prctl(int option, unsigned long arg2, unsigned long arg3,
                         unsigned long arg4, unsigned long arg5);

/* ──────────────────────────────────────────────
 * Random number generation (getrandom)
 * ────────────────────────────────────────────── */
SAAR_API saar_ssize_t saar_getrandom(void* buf, size_t buflen, unsigned int flags);

/* ──────────────────────────────────────────────
 * Futex (Fast Userspace Mutex)
 * ────────────────────────────────────────────── */
#define SAAR_FUTEX_WAIT         0
#define SAAR_FUTEX_WAKE         1
#define SAAR_FUTEX_WAIT_PRIVATE 128
#define SAAR_FUTEX_WAKE_PRIVATE 129

SAAR_API int saar_futex(volatile int* uaddr, int op, int val,
                         const saar_timespec_t* timeout, volatile int* uaddr2, int val3);

/* ──────────────────────────────────────────────
 * Android system properties
 * ────────────────────────────────────────────── */
SAAR_API int  saar_property_get(const char* key, char* value, const char* default_value);
SAAR_API int  saar_property_set(const char* key, const char* value);
SAAR_API void saar_property_init(void);

/* ──────────────────────────────────────────────
 * Environment
 * ────────────────────────────────────────────── */
SAAR_API const char* saar_getenv(const char* name);
SAAR_API int saar_setenv(const char* name, const char* value, int overwrite);

/* ──────────────────────────────────────────────
 * sysconf
 * ────────────────────────────────────────────── */
#define SAAR_SC_NPROCESSORS_ONLN 84
#define SAAR_SC_PAGE_SIZE        30
#define SAAR_SC_PHYS_PAGES       85

SAAR_API long saar_sysconf(int name);

#endif /* SAAR_BIONIC_SHIM_H */
