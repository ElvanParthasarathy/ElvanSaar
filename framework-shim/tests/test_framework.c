/*
 * SAAR — Framework Shim Test Suite
 *
 * Tests all shimmed Android framework classes:
 *   - Context directory creation
 *   - SharedPreferences read/write
 *   - Bundle key-value storage
 *   - Framework initialization
 *   - Build.VERSION spoofing
 *   - Log output
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <io.h>      /* _access */

static int g_pass = 0, g_fail = 0;

#define TEST(name) printf("  TEST: %-40s ", #name);
#define PASS() do { printf("[PASS]\n"); g_pass++; } while(0)
#define FAIL(msg) do { printf("[FAIL] %s\n", msg); g_fail++; } while(0)
#define ASSERT(cond, msg) if(cond) { PASS(); } else { FAIL(msg); }

/* ──────────────────────────────────────────────
 * Test: Context & Directories
 * ────────────────────────────────────────────── */

static void test_context(void) {
    printf("\n=== Context Tests ===\n");
    
    saar_context_set_package_name("com.saar.test");
    
    TEST(package_name);
    const char* pkg = saar_context_get_package_name();
    ASSERT(pkg && strcmp(pkg, "com.saar.test") == 0, "package name wrong");
    
    TEST(data_dir_exists);
    const char* data = saar_context_get_data_dir();
    ASSERT(data && _access(data, 0) == 0, "data dir not created");
    
    TEST(files_dir_exists);
    const char* files = saar_context_get_files_dir();
    ASSERT(files && _access(files, 0) == 0, "files dir not created");
}

/* ──────────────────────────────────────────────
 * Test: SharedPreferences
 * ────────────────────────────────────────────── */

static void test_shared_prefs(void) {
    printf("\n=== SharedPreferences Tests ===\n");
    
    TEST(prefs_open);
    saar_prefs_t* p = saar_prefs_open("test_prefs");
    ASSERT(p != NULL, "open failed");
    
    if (!p) return;
    
    TEST(prefs_put_string);
    saar_prefs_put_string(p, "username", "SAAR_User");
    const char* val = saar_prefs_get_string(p, "username", "");
    ASSERT(val && strcmp(val, "SAAR_User") == 0, "string get/put failed");
    
    TEST(prefs_put_int);
    saar_prefs_put_int(p, "launch_count", 42);
    ASSERT(saar_prefs_get_int(p, "launch_count", 0) == 42, "int get/put failed");
    
    TEST(prefs_put_bool);
    saar_prefs_put_bool(p, "dark_mode", 1);
    ASSERT(saar_prefs_get_bool(p, "dark_mode", 0) == 1, "bool get/put failed");
    
    TEST(prefs_put_long);
    saar_prefs_put_long(p, "timestamp", 1709123456789LL);
    ASSERT(saar_prefs_get_long(p, "timestamp", 0) == 1709123456789LL, "long get/put failed");
    
    TEST(prefs_default_value);
    ASSERT(saar_prefs_get_int(p, "nonexistent", -1) == -1, "default not returned");
    
    TEST(prefs_commit);
    int ok = saar_prefs_commit(p);
    ASSERT(ok == 1, "commit failed");
    
    saar_prefs_close(p);
    
    /* Re-open and verify persistence */
    TEST(prefs_persistence);
    saar_prefs_t* p2 = saar_prefs_open("test_prefs");
    if (p2) {
        const char* v = saar_prefs_get_string(p2, "username", "");
        ASSERT(v && strcmp(v, "SAAR_User") == 0, "data not persisted");
        saar_prefs_close(p2);
    } else {
        FAIL("reopen failed");
    }
}

/* ──────────────────────────────────────────────
 * Test: Bundle
 * ────────────────────────────────────────────── */

static void test_bundle(void) {
    printf("\n=== Bundle Tests ===\n");
    
    TEST(bundle_create);
    saar_bundle_t* b = saar_bundle_create();
    ASSERT(b != NULL, "create failed");
    
    if (!b) return;
    
    TEST(bundle_put_string);
    saar_bundle_put_string(b, "action", "SEND_MESSAGE");
    const char* act = saar_bundle_get_string(b, "action", "");
    ASSERT(act && strcmp(act, "SEND_MESSAGE") == 0, "string mismatch");
    
    TEST(bundle_put_int);
    saar_bundle_put_int(b, "count", 7);
    ASSERT(saar_bundle_get_int(b, "count", 0) == 7, "int mismatch");
    
    TEST(bundle_default);
    ASSERT(saar_bundle_get_int(b, "missing", -1) == -1, "default failed");
    
    saar_bundle_destroy(b);
}

/* ──────────────────────────────────────────────
 * Test: Full Framework Init
 * ────────────────────────────────────────────── */

static void test_framework_init(void) {
    printf("\n=== Framework Init Tests ===\n");
    
    TEST(runtime_create);
    saar_runtime_t* rt = saar_runtime_create();
    ASSERT(rt != NULL, "runtime creation failed");
    if (!rt) return;
    
    TEST(framework_init);
    int err = saar_framework_init(rt);
    ASSERT(err == 0, "framework init failed");
    
    /* Verify classes were registered */
    saar_class_loader_t* cl = rt->class_loader;
    
    TEST(context_class);
    saar_class_t* ctx = saar_classloader_find(cl, "Landroid/content/Context;");
    ASSERT(ctx != NULL, "Context not registered");
    
    TEST(activity_class);
    saar_class_t* act = saar_classloader_find(cl, "Landroid/app/Activity;");
    ASSERT(act != NULL, "Activity not registered");
    
    TEST(service_class);
    saar_class_t* svc = saar_classloader_find(cl, "Landroid/app/Service;");
    ASSERT(svc != NULL, "Service not registered");
    
    TEST(intent_class);
    saar_class_t* intent = saar_classloader_find(cl, "Landroid/content/Intent;");
    ASSERT(intent != NULL, "Intent not registered");
    
    TEST(log_class);
    saar_class_t* log = saar_classloader_find(cl, "Landroid/util/Log;");
    ASSERT(log != NULL, "Log not registered");
    
    TEST(build_class);
    saar_class_t* build = saar_classloader_find(cl, "Landroid/os/Build;");
    ASSERT(build != NULL, "Build not registered");
    
    TEST(build_version_class);
    saar_class_t* ver = saar_classloader_find(cl, "Landroid/os/Build$VERSION;");
    ASSERT(ver != NULL, "Build$VERSION not registered");
    
    TEST(build_manufacturer);
    if (build && build->static_values) {
        saar_object_t* obj = build->static_values[0].l;
        ASSERT(obj != NULL, "manufacturer missing");
    } else {
        FAIL("build fields missing");
    }
    
    TEST(build_sdk_int);
    if (ver && ver->static_values) {
        ASSERT(ver->static_values[1].i == 34, "SDK_INT != 34");
    } else {
        FAIL("version fields missing");
    }
    
    TEST(handler_class);
    saar_class_t* handler = saar_classloader_find(cl, "Landroid/os/Handler;");
    ASSERT(handler != NULL, "Handler not registered");
    
    TEST(looper_class);
    saar_class_t* looper = saar_classloader_find(cl, "Landroid/os/Looper;");
    ASSERT(looper != NULL, "Looper not registered");
    
    TEST(notification_class);
    saar_class_t* notif = saar_classloader_find(cl, "Landroid/app/NotificationManager;");
    ASSERT(notif != NULL, "NotificationManager not registered");
    
    TEST(connectivity_class);
    saar_class_t* conn = saar_classloader_find(cl, "Landroid/net/ConnectivityManager;");
    ASSERT(conn != NULL, "ConnectivityManager not registered");
    
    TEST(package_manager_class);
    saar_class_t* pm = saar_classloader_find(cl, "Landroid/content/pm/PackageManager;");
    ASSERT(pm != NULL, "PackageManager not registered");
    
    TEST(shared_prefs_class);
    saar_class_t* sp = saar_classloader_find(cl, "Landroid/content/SharedPreferences;");
    ASSERT(sp != NULL, "SharedPreferences not registered");
    
    TEST(total_classes);
    printf("(%d classes) ", cl->class_count);
    ASSERT(cl->class_count >= 30, "expected >= 30 classes");
    
    saar_framework_shutdown();
    saar_runtime_destroy(rt);
}

/* ──────────────────────────────────────────────
 * Main
 * ────────────────────────────────────────────── */

#include <windows.h>

LONG WINAPI CrashHandler(EXCEPTION_POINTERS* ep) {
    printf("\n*** CRASH DETECTED ***\n");
    printf("Exception Code: 0x%08X\n", ep->ExceptionRecord->ExceptionCode);
    printf("Fault Address:  %p\n", ep->ExceptionRecord->ExceptionAddress);
    fflush(stdout);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main(void) {
    SetUnhandledExceptionFilter(CrashHandler);
    AddVectoredExceptionHandler(1, CrashHandler);
    
    printf("\n");
    printf("+==================================================+\n");
    printf("|  SAAR Framework Shim Test Suite                   |\n");
    printf("|  Android Framework → Windows Bridge               |\n");
    printf("+==================================================+\n");
    
    test_context();
    test_shared_prefs();
    test_bundle();
    test_framework_init();
    
    printf("\n==================================================\n");
    printf("Results: %d passed, %d failed, %d total\n", g_pass, g_fail, g_pass + g_fail);
    printf("==================================================\n\n");
    
    return g_fail > 0 ? 1 : 0;
}
