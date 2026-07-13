/*
 * SAAR — ART Runtime API
 *
 * Top-level API for initializing the runtime, loading APKs,
 * and executing Android application code.
 */

#ifndef SAAR_ART_RUNTIME_H
#define SAAR_ART_RUNTIME_H

#include "class_loader.h"
#include "interpreter.h"
#include "jni_bridge.h"

#ifdef _WIN32
    #ifdef SAAR_ART_ENGINE
        #define ART_API
    #else
        #define ART_API
    #endif
#else
    #define ART_API
#endif

/* ──────────────────────────────────────────────
 * Runtime State
 * ────────────────────────────────────────────── */

typedef struct saar_runtime {
    saar_class_loader_t*    class_loader;
    saar_thread_t*          main_thread;
    JNIEnv                  main_env;
    
    /* APK info */
    char                    package_name[256];
    char                    apk_path[1024];
    
    int                     initialized;
} saar_runtime_t;

/* ──────────────────────────────────────────────
 * Runtime API
 * ────────────────────────────────────────────── */

/* Create and initialize the runtime */
ART_API saar_runtime_t* saar_runtime_create(void);
ART_API void saar_runtime_destroy(saar_runtime_t* rt);

/* Load an APK (extracts DEX files and native libs) */
ART_API int saar_runtime_load_apk(saar_runtime_t* rt, const char* apk_path);

/* Load a single DEX file */
ART_API int saar_runtime_load_dex(saar_runtime_t* rt, const char* dex_path);

/* Run the main activity */
ART_API int saar_runtime_start(saar_runtime_t* rt, const char* activity_class);

/* Call a static method */
ART_API saar_jvalue_t saar_runtime_call_static(saar_runtime_t* rt,
                                                 const char* class_name,
                                                 const char* method_name,
                                                 saar_jvalue_t* args,
                                                 int arg_count);

#endif /* SAAR_ART_RUNTIME_H */
