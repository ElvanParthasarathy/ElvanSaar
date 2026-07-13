/*
 * SAAR — ART Runtime Implementation
 *
 * Top-level runtime that ties together the class loader,
 * interpreter, and JNI bridge.
 */

#include "saar/art_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern saar_class_loader_t* g_class_loader;

/* ──────────────────────────────────────────────
 * Runtime Lifecycle
 * ────────────────────────────────────────────── */

ART_API saar_runtime_t* saar_runtime_create(void) {
    saar_runtime_t* rt = (saar_runtime_t*)calloc(1, sizeof(saar_runtime_t));
    if (!rt) return NULL;
    
    printf("[SAAR-ART] Creating runtime...\n");
    
    /* Initialize interpreter */
    saar_interp_init();
    
    /* Create class loader with bootstrap classes */
    rt->class_loader = saar_classloader_create();
    if (!rt->class_loader) {
        free(rt);
        return NULL;
    }
    
    /* Create main thread */
    rt->main_thread = saar_thread_create();
    
    /* Create JNI environment */
    rt->main_env = saar_jni_create_env(rt->class_loader);
    
    rt->initialized = 1;
    printf("[SAAR-ART] Runtime initialized.\n");
    return rt;
}

ART_API void saar_runtime_destroy(saar_runtime_t* rt) {
    if (!rt) return;
    
    printf("[SAAR-ART] Shutting down runtime...\n");
    
    if (rt->main_env) saar_jni_destroy_env(rt->main_env);
    if (rt->main_thread) saar_thread_destroy(rt->main_thread);
    if (rt->class_loader) saar_classloader_destroy(rt->class_loader);
    
    free(rt);
    printf("[SAAR-ART] Runtime shut down.\n");
}

/* ──────────────────────────────────────────────
 * DEX Loading
 * ────────────────────────────────────────────── */

ART_API int saar_runtime_load_dex(saar_runtime_t* rt, const char* dex_path) {
    if (!rt || !dex_path) return -1;
    
    printf("[SAAR-ART] Loading DEX: %s\n", dex_path);
    
    dex_file_t* dex = dex_open_file(dex_path);
    if (!dex) {
        fprintf(stderr, "[SAAR-ART] Failed to load DEX: %s\n", dex_path);
        return -1;
    }
    
    return saar_classloader_add_dex(rt->class_loader, dex);
}

ART_API int saar_runtime_load_apk(saar_runtime_t* rt, const char* apk_path) {
    if (!rt || !apk_path) return -1;
    
    printf("[SAAR-ART] Loading APK: %s\n", apk_path);
    strncpy(rt->apk_path, apk_path, sizeof(rt->apk_path) - 1);
    
    /* An APK is a ZIP file containing classes.dex, classes2.dex, etc.
     * For now, we look for extracted DEX files in the same directory.
     * Full ZIP extraction will be added later. */
    
    char dex_path[1024];
    
    /* Try classes.dex */
    snprintf(dex_path, sizeof(dex_path), "%s.dex", apk_path);
    if (saar_runtime_load_dex(rt, dex_path) == 0) {
        return 0;
    }
    
    /* Try alongside the APK */
    const char* last_sep = strrchr(apk_path, '\\');
    if (!last_sep) last_sep = strrchr(apk_path, '/');
    if (last_sep) {
        size_t dir_len = last_sep - apk_path + 1;
        snprintf(dex_path, sizeof(dex_path), "%.*sclasses.dex", (int)dir_len, apk_path);
        if (saar_runtime_load_dex(rt, dex_path) == 0) {
            return 0;
        }
    }
    
    fprintf(stderr, "[SAAR-ART] No DEX files found for APK: %s\n", apk_path);
    fprintf(stderr, "[SAAR-ART] Extract classes.dex from the APK first.\n");
    return -1;
}

/* ──────────────────────────────────────────────
 * Execution
 * ────────────────────────────────────────────── */

ART_API int saar_runtime_start(saar_runtime_t* rt, const char* activity_class) {
    if (!rt || !activity_class) return -1;
    
    printf("[SAAR-ART] Starting activity: %s\n", activity_class);
    
    /* Convert class name to descriptor */
    char desc[512];
    snprintf(desc, sizeof(desc), "L%s;", activity_class);
    for (char* p = desc; *p; p++) {
        if (*p == '.') *p = '/';
    }
    
    /* Find the activity class */
    saar_class_t* klass = saar_classloader_find(rt->class_loader, desc);
    if (!klass) {
        fprintf(stderr, "[SAAR-ART] Activity class not found: %s\n", desc);
        return -1;
    }
    
    /* Initialize the class */
    saar_classloader_init_class(rt->class_loader, klass);
    
    /* Create an instance */
    saar_object_t* activity = saar_object_alloc(klass);
    if (!activity) return -1;
    
    /* Find and call onCreate */
    for (int i = 0; i < klass->method_count; i++) {
        if (klass->methods[i].name &&
            strcmp(klass->methods[i].name, "onCreate") == 0) {
            printf("[SAAR-ART] Calling %s.onCreate()\n", activity_class);
            saar_jvalue_t args[2];
            args[0].l = activity;      /* this */
            args[1].l = NULL;          /* savedInstanceState */
            saar_interp_execute(rt->main_thread, &klass->methods[i], args, 2);
            break;
        }
    }
    
    return 0;
}

ART_API saar_jvalue_t saar_runtime_call_static(saar_runtime_t* rt,
                                                 const char* class_name,
                                                 const char* method_name,
                                                 saar_jvalue_t* args,
                                                 int arg_count) {
    saar_jvalue_t result;
    memset(&result, 0, sizeof(result));
    
    if (!rt || !class_name || !method_name) return result;
    
    char desc[512];
    snprintf(desc, sizeof(desc), "L%s;", class_name);
    for (char* p = desc; *p; p++) {
        if (*p == '.') *p = '/';
    }
    
    saar_class_t* klass = saar_classloader_find(rt->class_loader, desc);
    if (!klass) return result;
    
    for (int i = 0; i < klass->method_count; i++) {
        if (klass->methods[i].name &&
            strcmp(klass->methods[i].name, method_name) == 0 &&
            (klass->methods[i].access_flags & ACC_STATIC)) {
            result = saar_interp_execute(rt->main_thread, &klass->methods[i],
                                          args, arg_count);
            break;
        }
    }
    
    return result;
}
