/*
 * SAAR — Syscall Layer Test Harness
 *
 * Verifies that all shim modules initialize and basic operations work.
 * Run with: syscall_test.exe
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
#include <string.h>
#include <assert.h>

static int g_tests_passed = 0;
static int g_tests_failed = 0;

#define TEST(name) printf("  TEST: %-40s ", #name);
#define PASS() do { printf("[PASS]\n"); g_tests_passed++; } while(0)
#define FAIL(msg) do { printf("[FAIL] %s\n", msg); g_tests_failed++; } while(0)

/* ──────────────────────────────────────────────
 * Test: Initialization
 * ────────────────────────────────────────────── */

static void test_init(void) {
    printf("\n=== Initialization Tests ===\n");
    
    TEST(syscall_init);
    int ret = saar_syscall_init();
    if (ret == 0) PASS(); else FAIL("saar_syscall_init failed");
}

/* ──────────────────────────────────────────────
 * Test: Threading
 * ────────────────────────────────────────────── */

static void* thread_func(void* arg) {
    int* val = (int*)arg;
    *val = 42;
    return (void*)(intptr_t)99;
}

static void test_threading(void) {
    printf("\n=== Threading Tests ===\n");
    
    TEST(pthread_create_and_join);
    int shared = 0;
    saar_pthread_t thread;
    int ret = saar_pthread_create(&thread, NULL, thread_func, &shared);
    if (ret != 0) { FAIL("create failed"); return; }
    void* retval;
    ret = saar_pthread_join(thread, &retval);
    if (ret == 0 && shared == 42 && (intptr_t)retval == 99) PASS();
    else FAIL("join/retval mismatch");
    
    TEST(pthread_mutex);
    saar_pthread_mutex_t mutex;
    saar_pthread_mutex_init(&mutex, NULL);
    ret = saar_pthread_mutex_lock(&mutex);
    if (ret != 0) { FAIL("lock failed"); return; }
    ret = saar_pthread_mutex_unlock(&mutex);
    if (ret == 0) PASS(); else FAIL("unlock failed");
    saar_pthread_mutex_destroy(&mutex);
    
    TEST(pthread_cond);
    saar_pthread_cond_t cond;
    saar_pthread_cond_init(&cond, NULL);
    saar_pthread_cond_signal(&cond);
    saar_pthread_cond_destroy(&cond);
    PASS();
    
    TEST(pthread_rwlock);
    saar_pthread_rwlock_t rwlock;
    saar_pthread_rwlock_init(&rwlock, NULL);
    saar_pthread_rwlock_rdlock(&rwlock);
    saar_pthread_rwlock_unlock(&rwlock);
    saar_pthread_rwlock_destroy(&rwlock);
    PASS();
    
    TEST(pthread_key_tls);
    saar_pthread_key_t key;
    ret = saar_pthread_key_create(&key, NULL);
    if (ret != 0) { FAIL("key_create failed"); return; }
    saar_pthread_setspecific(key, (void*)(intptr_t)12345);
    void* tls_val = saar_pthread_getspecific(key);
    if ((intptr_t)tls_val == 12345) PASS(); else FAIL("TLS mismatch");
    saar_pthread_key_delete(key);
}

/* ──────────────────────────────────────────────
 * Test: Memory mapping
 * ────────────────────────────────────────────── */

static void test_mmap(void) {
    printf("\n=== Memory Mapping Tests ===\n");
    
    TEST(mmap_anonymous);
    void* ptr = saar_mmap(NULL, 4096, SAAR_PROT_READ | SAAR_PROT_WRITE,
                           SAAR_MAP_PRIVATE | SAAR_MAP_ANONYMOUS, -1, 0);
    if (ptr != SAAR_MAP_FAILED) PASS(); else FAIL("mmap returned MAP_FAILED");
    
    TEST(mmap_rw_access);
    if (ptr != SAAR_MAP_FAILED) {
        memset(ptr, 0xAB, 4096);
        if (((unsigned char*)ptr)[0] == 0xAB) PASS();
        else FAIL("memory not writable");
    } else FAIL("skipped (no mapping)");
    
    TEST(munmap);
    if (ptr != SAAR_MAP_FAILED) {
        int ret = saar_munmap(ptr, 4096);
        if (ret == 0) PASS(); else FAIL("munmap failed");
    } else FAIL("skipped");
    
    TEST(mmap_large_alloc);
    ptr = saar_mmap(NULL, 1024 * 1024, SAAR_PROT_READ | SAAR_PROT_WRITE,
                     SAAR_MAP_PRIVATE | SAAR_MAP_ANONYMOUS, -1, 0);
    if (ptr != SAAR_MAP_FAILED) {
        saar_munmap(ptr, 1024 * 1024);
        PASS();
    } else FAIL("1MB mmap failed");
}

/* ──────────────────────────────────────────────
 * Test: Time functions
 * ────────────────────────────────────────────── */

static void test_time(void) {
    printf("\n=== Time Tests ===\n");
    
    TEST(clock_gettime_realtime);
    saar_timespec_t ts;
    int ret = saar_clock_gettime(SAAR_CLOCK_REALTIME, &ts);
    if (ret == 0 && ts.tv_sec > 1700000000) PASS(); /* After 2023 */
    else FAIL("realtime clock wrong");
    
    TEST(clock_gettime_monotonic);
    ret = saar_clock_gettime(SAAR_CLOCK_MONOTONIC, &ts);
    if (ret == 0 && ts.tv_sec >= 0) PASS();
    else FAIL("monotonic clock wrong");
    
    TEST(gettimeofday);
    saar_timeval_t tv;
    ret = saar_gettimeofday(&tv, NULL);
    if (ret == 0 && tv.tv_sec > 1700000000) PASS();
    else FAIL("gettimeofday wrong");
}

/* ──────────────────────────────────────────────
 * Test: Process info
 * ────────────────────────────────────────────── */

static void test_process(void) {
    printf("\n=== Process Info Tests ===\n");
    
    TEST(getpid);
    saar_pid_t pid = saar_getpid();
    if (pid > 0) PASS(); else FAIL("bad pid");
    
    TEST(gettid);
    saar_pid_t tid = saar_gettid();
    if (tid > 0) PASS(); else FAIL("bad tid");
    
    TEST(getuid);
    saar_uid_t uid = saar_getuid();
    if (uid == 10000) PASS(); else FAIL("uid != 10000");
    
    TEST(sysconf_nprocessors);
    long ncpus = saar_sysconf(SAAR_SC_NPROCESSORS_ONLN);
    if (ncpus > 0) PASS(); else FAIL("bad nprocessors");
    
    TEST(sysconf_pagesize);
    long pagesize = saar_sysconf(SAAR_SC_PAGE_SIZE);
    if (pagesize >= 4096) PASS(); else FAIL("bad pagesize");
}

/* ──────────────────────────────────────────────
 * Test: System properties (device spoofing)
 * ────────────────────────────────────────────── */

static void test_properties(void) {
    printf("\n=== System Properties (Device Spoofing) Tests ===\n");
    
    char value[256];
    
    TEST(property_model);
    saar_property_get("ro.product.model", value, "");
    if (strcmp(value, "Pixel 8") == 0) PASS();
    else FAIL(value);
    
    TEST(property_sdk_version);
    saar_property_get("ro.build.version.sdk", value, "");
    if (strcmp(value, "34") == 0) PASS();
    else FAIL(value);
    
    TEST(property_android_version);
    saar_property_get("ro.build.version.release", value, "");
    if (strcmp(value, "14") == 0) PASS();
    else FAIL(value);
    
    TEST(property_brand);
    saar_property_get("ro.product.brand", value, "");
    if (strcmp(value, "google") == 0) PASS();
    else FAIL(value);
    
    TEST(property_unknown_with_default);
    saar_property_get("nonexistent.key", value, "default_val");
    if (strcmp(value, "default_val") == 0) PASS();
    else FAIL(value);
}

/* ──────────────────────────────────────────────
 * Test: Filesystem path translation
 * ────────────────────────────────────────────── */

static void test_filesystem(void) {
    printf("\n=== Filesystem Tests ===\n");
    
    TEST(path_translate_data);
    wchar_t win_path[MAX_PATH];
    saar_path_translate("/data/data/com.whatsapp/files/test.db", win_path, MAX_PATH);
    if (wcsstr(win_path, L"SAAR") != NULL) PASS();
    else FAIL("translation missing SAAR root");
    
    TEST(path_translate_dev_null);
    saar_path_translate("/dev/null", win_path, MAX_PATH);
    if (wcscmp(win_path, L"NUL") == 0) PASS();
    else FAIL("not NUL");
    
    TEST(path_translate_sdcard);
    saar_path_translate("/sdcard/Download/photo.jpg", win_path, MAX_PATH);
    if (wcsstr(win_path, L"SAAR") != NULL) PASS();
    else FAIL("sdcard translation failed");
    
    TEST(proc_read_cpuinfo);
    char buf[1024];
    int len = saar_proc_read("/proc/cpuinfo", buf, sizeof(buf));
    if (len > 0 && strstr(buf, "processor") != NULL) PASS();
    else FAIL("cpuinfo synthesis failed");
    
    TEST(proc_read_version);
    len = saar_proc_read("/proc/version", buf, sizeof(buf));
    if (len > 0 && strstr(buf, "Linux version") != NULL) PASS();
    else FAIL("version synthesis failed");
    
    TEST(getcwd);
    char cwd[256];
    saar_getcwd(cwd, sizeof(cwd));
    if (strstr(cwd, "com.whatsapp") != NULL) PASS();
    else FAIL(cwd);
}

/* ──────────────────────────────────────────────
 * Test: Random number generation
 * ────────────────────────────────────────────── */

static void test_random(void) {
    printf("\n=== Random Generation Tests ===\n");
    
    TEST(getrandom);
    uint8_t buf[32];
    memset(buf, 0, sizeof(buf));
    saar_ssize_t ret = saar_getrandom(buf, sizeof(buf), 0);
    if (ret == 32) {
        /* Check that it's not all zeros */
        int has_nonzero = 0;
        for (int i = 0; i < 32; i++) {
            if (buf[i] != 0) { has_nonzero = 1; break; }
        }
        if (has_nonzero) PASS(); else FAIL("all zeros");
    } else FAIL("wrong return value");
}

/* ──────────────────────────────────────────────
 * Test: Binder service registry
 * ────────────────────────────────────────────── */

static int mock_notification_handler(int service_id, int txn_code,
                                      const void* data, size_t data_len,
                                      void* reply, size_t* reply_len) {
    (void)service_id; (void)txn_code; (void)data; (void)data_len;
    const char* response = "notification_ok";
    memcpy(reply, response, strlen(response) + 1);
    *reply_len = strlen(response) + 1;
    return 0;
}

static void test_binder(void) {
    printf("\n=== Binder Service Registry Tests ===\n");
    
    TEST(service_register);
    int ret = saar_service_register(SAAR_SVC_NOTIFICATION_MANAGER,
                                     "notification", mock_notification_handler);
    if (ret == 0) PASS(); else FAIL("register failed");
    
    TEST(service_lookup);
    int id = saar_service_lookup("notification");
    if (id == SAAR_SVC_NOTIFICATION_MANAGER) PASS();
    else FAIL("lookup returned wrong id");
    
    TEST(service_call);
    char reply[256];
    size_t reply_len;
    ret = saar_service_call(SAAR_SVC_NOTIFICATION_MANAGER, 1,
                            "test", 5, reply, sizeof(reply), &reply_len);
    if (ret == 0 && strcmp(reply, "notification_ok") == 0) PASS();
    else FAIL("service call failed");
    
    TEST(service_unregistered_call);
    ret = saar_service_call(999, 1, "test", 5, reply, sizeof(reply), &reply_len);
    if (ret == 0) PASS(); /* Should gracefully return empty */
    else FAIL("unregistered service should return 0");
}

/* ──────────────────────────────────────────────
 * Test: epoll / eventfd
 * ────────────────────────────────────────────── */

static void test_epoll(void) {
    printf("\n=== epoll / eventfd Tests ===\n");
    
    TEST(epoll_create);
    int epfd = saar_epoll_create1(0);
    if (epfd >= 0) PASS(); else FAIL("epoll_create1 failed");
    
    TEST(eventfd_create);
    int evfd = saar_eventfd(0, 0);
    if (evfd >= 0) PASS(); else FAIL("eventfd failed");
    
    TEST(eventfd_write_read);
    if (evfd >= 0) {
        saar_eventfd_write(evfd, 5);
        uint64_t val = 0;
        saar_eventfd_read(evfd, &val);
        if (val == 5) PASS(); else FAIL("eventfd value mismatch");
    } else FAIL("skipped");
    
    TEST(epoll_ctl_add);
    if (epfd >= 0 && evfd >= 0) {
        saar_epoll_event_t ev;
        ev.events = SAAR_EPOLLIN;
        ev.data.fd = evfd;
        int ret = saar_epoll_ctl(epfd, SAAR_EPOLL_CTL_ADD, evfd, &ev);
        if (ret == 0) PASS(); else FAIL("epoll_ctl add failed");
    } else FAIL("skipped");
    
    if (epfd >= 0) saar_close(epfd);
    if (evfd >= 0) saar_close(evfd);
}

/* ──────────────────────────────────────────────
 * Main
 * ────────────────────────────────────────────── */

int main(void) {
    printf("╔══════════════════════════════════════════════════╗\n");
    printf("║  SAAR Syscall Layer Test Suite                   ║\n");
    printf("║  Single-App Adaptive Runtime                     ║\n");
    printf("╚══════════════════════════════════════════════════╝\n");
    
    test_init();
    test_threading();
    test_mmap();
    test_time();
    test_process();
    test_properties();
    test_filesystem();
    test_random();
    test_binder();
    test_epoll();
    
    printf("\n══════════════════════════════════════════════════\n");
    printf("Results: %d passed, %d failed, %d total\n",
           g_tests_passed, g_tests_failed, g_tests_passed + g_tests_failed);
    printf("══════════════════════════════════════════════════\n");
    
    saar_syscall_shutdown();
    
    return g_tests_failed > 0 ? 1 : 0;
}
