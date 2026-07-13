/*
 * SAAR — Bionic libc Shim Implementation
 *
 * Implements Android's C runtime functions on Windows:
 *   clock_gettime  → QueryPerformanceCounter / GetSystemTimeAsFileTime
 *   futex          → WaitOnAddress / WakeByAddressSingle
 *   getrandom      → BCryptGenRandom
 *   sysconf        → GetSystemInfo
 *   properties     → in-memory property store (spoofed Android device info)
 */

#include "saar/bionic_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

/* ──────────────────────────────────────────────
 * High-resolution timing (for CLOCK_MONOTONIC)
 * ────────────────────────────────────────────── */

static LARGE_INTEGER g_perf_freq;
static LARGE_INTEGER g_perf_start;
static int g_timing_initialized = 0;

static void saar_timing_init(void) {
    if (!g_timing_initialized) {
        QueryPerformanceFrequency(&g_perf_freq);
        QueryPerformanceCounter(&g_perf_start);
        g_timing_initialized = 1;
    }
}

SAAR_API int saar_clock_gettime(saar_clockid_t clock_id, saar_timespec_t* tp) {
    if (!tp) {
        saar_errno = SAAR_EINVAL;
        return -1;
    }
    
    saar_timing_init();
    
    switch (clock_id) {
        case SAAR_CLOCK_REALTIME:
        case SAAR_CLOCK_REALTIME_COARSE: {
            /* Wall clock time */
            FILETIME ft;
            GetSystemTimePreciseAsFileTime(&ft);
            ULARGE_INTEGER uli;
            uli.LowPart = ft.dwLowDateTime;
            uli.HighPart = ft.dwHighDateTime;
            /* Convert from Windows epoch (1601) to Unix epoch (1970) */
            /* Difference: 11644473600 seconds */
            uint64_t unix_100ns = uli.QuadPart - 116444736000000000ULL;
            tp->tv_sec = (int64_t)(unix_100ns / 10000000ULL);
            tp->tv_nsec = (int64_t)((unix_100ns % 10000000ULL) * 100);
            return 0;
        }
        
        case SAAR_CLOCK_MONOTONIC:
        case SAAR_CLOCK_MONOTONIC_RAW:
        case SAAR_CLOCK_MONOTONIC_COARSE:
        case SAAR_CLOCK_BOOTTIME: {
            /* Monotonic: uses QPC for high precision */
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            int64_t elapsed = now.QuadPart - g_perf_start.QuadPart;
            tp->tv_sec = elapsed / g_perf_freq.QuadPart;
            tp->tv_nsec = ((elapsed % g_perf_freq.QuadPart) * 1000000000LL) / g_perf_freq.QuadPart;
            return 0;
        }
        
        case SAAR_CLOCK_PROCESS_CPUTIME_ID:
        case SAAR_CLOCK_THREAD_CPUTIME_ID: {
            /* CPU time tracking */
            FILETIME create, exit, kernel, user;
            if (clock_id == SAAR_CLOCK_THREAD_CPUTIME_ID) {
                GetThreadTimes(GetCurrentThread(), &create, &exit, &kernel, &user);
            } else {
                GetProcessTimes(GetCurrentProcess(), &create, &exit, &kernel, &user);
            }
            ULARGE_INTEGER k, u;
            k.LowPart = kernel.dwLowDateTime; k.HighPart = kernel.dwHighDateTime;
            u.LowPart = user.dwLowDateTime;   u.HighPart = user.dwHighDateTime;
            uint64_t total_100ns = k.QuadPart + u.QuadPart;
            tp->tv_sec = (int64_t)(total_100ns / 10000000ULL);
            tp->tv_nsec = (int64_t)((total_100ns % 10000000ULL) * 100);
            return 0;
        }
        
        default:
            saar_errno = SAAR_EINVAL;
            return -1;
    }
}

SAAR_API int saar_clock_getres(saar_clockid_t clock_id, saar_timespec_t* res) {
    if (!res) return 0;
    saar_timing_init();
    
    switch (clock_id) {
        case SAAR_CLOCK_MONOTONIC:
        case SAAR_CLOCK_MONOTONIC_RAW:
            /* QPC resolution */
            res->tv_sec = 0;
            res->tv_nsec = (int64_t)(1000000000LL / g_perf_freq.QuadPart);
            if (res->tv_nsec == 0) res->tv_nsec = 1;
            return 0;
        default:
            /* 100ns for system time */
            res->tv_sec = 0;
            res->tv_nsec = 100;
            return 0;
    }
}

SAAR_API int saar_gettimeofday(saar_timeval_t* tv, void* tz) {
    (void)tz;
    if (!tv) return 0;
    
    saar_timespec_t ts;
    saar_clock_gettime(SAAR_CLOCK_REALTIME, &ts);
    tv->tv_sec = ts.tv_sec;
    tv->tv_usec = ts.tv_nsec / 1000;
    return 0;
}

SAAR_API int saar_nanosleep(const saar_timespec_t* req, saar_timespec_t* rem) {
    if (!req) {
        saar_errno = SAAR_EINVAL;
        return -1;
    }
    DWORD ms = (DWORD)(req->tv_sec * 1000 + req->tv_nsec / 1000000);
    if (ms == 0 && req->tv_nsec > 0) ms = 1;
    Sleep(ms);
    if (rem) { rem->tv_sec = 0; rem->tv_nsec = 0; }
    return 0;
}

SAAR_API unsigned int saar_sleep(unsigned int seconds) {
    Sleep(seconds * 1000);
    return 0;
}

SAAR_API int saar_usleep(uint64_t usec) {
    DWORD ms = (DWORD)(usec / 1000);
    if (ms == 0 && usec > 0) ms = 1;
    Sleep(ms);
    return 0;
}

/* ──────────────────────────────────────────────
 * Process / thread info
 * ────────────────────────────────────────────── */

SAAR_API saar_pid_t saar_getpid(void) {
    return (saar_pid_t)GetCurrentProcessId();
}

SAAR_API saar_pid_t saar_gettid(void) {
    return (saar_pid_t)GetCurrentThreadId();
}

SAAR_API saar_uid_t saar_getuid(void) {
    return 10000; /* Android app UID — typical app UID range */
}

SAAR_API saar_gid_t saar_getgid(void) {
    return 10000;
}

SAAR_API int saar_prctl(int option, unsigned long arg2, unsigned long arg3,
                         unsigned long arg4, unsigned long arg5) {
    (void)arg3; (void)arg4; (void)arg5;
    
    switch (option) {
        case SAAR_PR_SET_NAME: {
            /* Set thread name (for debugging) */
            /* Could use SetThreadDescription on Win10+ */
            (void)arg2;
            return 0;
        }
        case SAAR_PR_GET_NAME: {
            snprintf((char*)(uintptr_t)arg2, 16, "saar-thread");
            return 0;
        }
        case SAAR_PR_SET_DUMPABLE:
        case SAAR_PR_GET_DUMPABLE:
            return 0;
        default:
            return 0;
    }
}

/* ──────────────────────────────────────────────
 * Random number generation
 * ────────────────────────────────────────────── */

SAAR_API saar_ssize_t saar_getrandom(void* buf, size_t buflen, unsigned int flags) {
    (void)flags;
    
    NTSTATUS status = BCryptGenRandom(
        NULL,
        (PUCHAR)buf,
        (ULONG)buflen,
        BCRYPT_USE_SYSTEM_PREFERRED_RNG
    );
    
    if (status != 0) {
        saar_errno = SAAR_EIO;
        return -1;
    }
    return (saar_ssize_t)buflen;
}

/* ──────────────────────────────────────────────
 * Futex (Fast Userspace Mutex)
 *
 * Uses Windows WaitOnAddress / WakeByAddress (Win8+)
 * ────────────────────────────────────────────── */

SAAR_API int saar_futex(volatile int* uaddr, int op, int val,
                         const saar_timespec_t* timeout, volatile int* uaddr2, int val3) {
    (void)uaddr2; (void)val3;
    
    int base_op = op & 0x7F; /* Strip FUTEX_PRIVATE flag */
    
    switch (base_op) {
        case SAAR_FUTEX_WAIT: {
            /* Wait if *uaddr == val */
            if (*uaddr != val) {
                saar_errno = SAAR_EAGAIN;
                return -1;
            }
            
            DWORD timeout_ms = INFINITE;
            if (timeout) {
                timeout_ms = (DWORD)(timeout->tv_sec * 1000 + timeout->tv_nsec / 1000000);
            }
            
            BOOL ok = WaitOnAddress((volatile void*)uaddr, &val, sizeof(int), timeout_ms);
            if (!ok) {
                DWORD err = GetLastError();
                if (err == ERROR_TIMEOUT) {
                    saar_errno = SAAR_ETIMEDOUT;
                    return -1;
                }
            }
            return 0;
        }
        
        case SAAR_FUTEX_WAKE: {
            /* Wake up to val waiters */
            if (val == 1) {
                WakeByAddressSingle((void*)uaddr);
            } else {
                WakeByAddressAll((void*)uaddr);
            }
            return val; /* Return number woken (approximate) */
        }
        
        default:
            saar_errno = SAAR_ENOSYS;
            return -1;
    }
}

/* ──────────────────────────────────────────────
 * Android System Properties (Spoofed Device Info)
 *
 * WhatsApp checks these to identify the device.
 * We spoof them to look like a real Android device.
 * ────────────────────────────────────────────── */

#define MAX_PROPERTIES 256
static saar_system_property_t g_properties[MAX_PROPERTIES];
static int g_property_count = 0;
static CRITICAL_SECTION g_property_lock;
static int g_properties_initialized = 0;

SAAR_API void saar_property_init(void) {
    if (g_properties_initialized) return;
    
    InitializeCriticalSection(&g_property_lock);
    g_property_count = 0;
    
    /* Spoof as Google Pixel 8 running Android 14 */
    saar_property_set("ro.product.model",           "Pixel 8");
    saar_property_set("ro.product.brand",           "google");
    saar_property_set("ro.product.manufacturer",    "Google");
    saar_property_set("ro.product.device",          "shiba");
    saar_property_set("ro.product.name",            "shiba");
    saar_property_set("ro.build.display.id",        "AP2A.240805.005");
    saar_property_set("ro.build.version.release",   "14");
    saar_property_set("ro.build.version.sdk",       "34");
    saar_property_set("ro.build.version.codename",  "REL");
    saar_property_set("ro.build.type",              "user");
    saar_property_set("ro.build.fingerprint",
        "google/shiba/shiba:14/AP2A.240805.005/12025142:user/release-keys");
    saar_property_set("ro.hardware",                "shiba");
    saar_property_set("ro.arch",                    "x86_64");
    saar_property_set("ro.board.platform",          "gs201");
    saar_property_set("persist.sys.timezone",       "UTC");
    saar_property_set("persist.sys.language",       "en");
    saar_property_set("persist.sys.country",        "US");
    saar_property_set("ro.com.google.gmsversion",   "14_202401");
    saar_property_set("gsm.version.baseband",       "1.0");
    saar_property_set("ro.telephony.default_network", "13");
    saar_property_set("net.dns1",                   "8.8.8.8");
    saar_property_set("net.dns2",                   "8.8.4.4");
    saar_property_set("wifi.interface",             "wlan0");
    saar_property_set("ro.secure",                  "1");
    saar_property_set("ro.debuggable",              "0");
    saar_property_set("ro.adb.secure",              "1");
    saar_property_set("dalvik.vm.heapsize",         "512m");
    saar_property_set("dalvik.vm.heapgrowthlimit",  "256m");
    
    g_properties_initialized = 1;
    printf("[SAAR] System properties initialized (%d properties).\n", g_property_count);
}

SAAR_API int saar_property_get(const char* key, char* value, const char* default_value) {
    if (!key || !value) return 0;
    
    EnterCriticalSection(&g_property_lock);
    for (int i = 0; i < g_property_count; i++) {
        if (strcmp(g_properties[i].key, key) == 0) {
            strncpy(value, g_properties[i].value, SAAR_PROP_MAX_VALUE - 1);
            value[SAAR_PROP_MAX_VALUE - 1] = '\0';
            int len = (int)strlen(value);
            LeaveCriticalSection(&g_property_lock);
            return len;
        }
    }
    LeaveCriticalSection(&g_property_lock);
    
    if (default_value) {
        strncpy(value, default_value, SAAR_PROP_MAX_VALUE - 1);
        value[SAAR_PROP_MAX_VALUE - 1] = '\0';
        return (int)strlen(value);
    }
    
    value[0] = '\0';
    return 0;
}

SAAR_API int saar_property_set(const char* key, const char* value) {
    if (!key || !value) return -1;
    
    if (!g_properties_initialized && g_property_count == 0) {
        InitializeCriticalSection(&g_property_lock);
    }
    
    EnterCriticalSection(&g_property_lock);
    
    /* Check for existing key — update in place */
    for (int i = 0; i < g_property_count; i++) {
        if (strcmp(g_properties[i].key, key) == 0) {
            strncpy(g_properties[i].value, value, SAAR_PROP_MAX_VALUE - 1);
            g_properties[i].value[SAAR_PROP_MAX_VALUE - 1] = '\0';
            LeaveCriticalSection(&g_property_lock);
            return 0;
        }
    }
    
    /* Add new property */
    if (g_property_count >= MAX_PROPERTIES) {
        LeaveCriticalSection(&g_property_lock);
        return -1;
    }
    
    strncpy(g_properties[g_property_count].key, key, SAAR_PROP_MAX_KEY - 1);
    g_properties[g_property_count].key[SAAR_PROP_MAX_KEY - 1] = '\0';
    strncpy(g_properties[g_property_count].value, value, SAAR_PROP_MAX_VALUE - 1);
    g_properties[g_property_count].value[SAAR_PROP_MAX_VALUE - 1] = '\0';
    g_property_count++;
    
    LeaveCriticalSection(&g_property_lock);
    return 0;
}

/* ──────────────────────────────────────────────
 * Environment
 * ────────────────────────────────────────────── */

SAAR_API const char* saar_getenv(const char* name) {
    /* Map Android-specific env vars */
    if (strcmp(name, "ANDROID_DATA") == 0) return "/data";
    if (strcmp(name, "ANDROID_ROOT") == 0) return "/system";
    if (strcmp(name, "EXTERNAL_STORAGE") == 0) return "/sdcard";
    if (strcmp(name, "TMPDIR") == 0) return "/data/local/tmp";
    
    return getenv(name);
}

SAAR_API int saar_setenv(const char* name, const char* value, int overwrite) {
    (void)overwrite;
    char buf[1024];
    snprintf(buf, sizeof(buf), "%s=%s", name, value);
    return _putenv(buf);
}

/* ──────────────────────────────────────────────
 * sysconf
 * ────────────────────────────────────────────── */

SAAR_API long saar_sysconf(int name) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    
    switch (name) {
        case SAAR_SC_NPROCESSORS_ONLN:
            return (long)si.dwNumberOfProcessors;
        case SAAR_SC_PAGE_SIZE:
            return (long)si.dwPageSize;
        case SAAR_SC_PHYS_PAGES: {
            MEMORYSTATUSEX mem;
            mem.dwLength = sizeof(mem);
            GlobalMemoryStatusEx(&mem);
            return (long)(mem.ullTotalPhys / si.dwPageSize);
        }
        default:
            return -1;
    }
}
