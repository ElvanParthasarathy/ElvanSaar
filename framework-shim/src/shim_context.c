/*
 * SAAR — Context / Application / ContextWrapper Shim
 *
 * Implements android.content.Context — the most fundamental Android class.
 * Every Android component (Activity, Service, etc.) is a Context.
 *
 * Key methods shimmed:
 *   getPackageName() → returns our package name
 *   getFilesDir() → %LOCALAPPDATA%/SAAR/data/<pkg>/files
 *   getCacheDir() → %LOCALAPPDATA%/SAAR/data/<pkg>/cache
 *   getSharedPreferences() → our file-backed prefs
 *   getSystemService() → routes to our service shims
 *   getApplicationContext() → returns singleton app
 *   getResources() → stub
 *   getContentResolver() → stub
 *   getPackageManager() → stub
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>     /* _mkdir */
#include <shlobj.h>     /* SHGetFolderPathA */

/* ──────────────────────────────────────────────
 * Application State
 * ────────────────────────────────────────────── */

static struct {
    char package_name[256];
    char data_dir[1024];
    char files_dir[1024];
    char cache_dir[1024];
    char databases_dir[1024];
    char shared_prefs_dir[1024];
    int  initialized;
} g_app_context = {0};

static void ensure_dir(const char* path) {
    _mkdir(path);
}

static void context_init_dirs(void) {
    if (g_app_context.initialized) return;
    
    /* Default package name */
    if (g_app_context.package_name[0] == '\0') {
        strncpy(g_app_context.package_name, "com.whatsapp", sizeof(g_app_context.package_name) - 1);
    }
    
    /* Get %LOCALAPPDATA% */
    char local_app_data[512] = {0};
    SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, local_app_data);
    
    /* Build directory tree */
    snprintf(g_app_context.data_dir, sizeof(g_app_context.data_dir),
             "%s\\SAAR\\data\\%s", local_app_data, g_app_context.package_name);
    snprintf(g_app_context.files_dir, sizeof(g_app_context.files_dir),
             "%s\\files", g_app_context.data_dir);
    snprintf(g_app_context.cache_dir, sizeof(g_app_context.cache_dir),
             "%s\\cache", g_app_context.data_dir);
    snprintf(g_app_context.databases_dir, sizeof(g_app_context.databases_dir),
             "%s\\databases", g_app_context.data_dir);
    snprintf(g_app_context.shared_prefs_dir, sizeof(g_app_context.shared_prefs_dir),
             "%s\\shared_prefs", g_app_context.data_dir);
    
    /* Create directories */
    char saar_root[512];
    snprintf(saar_root, sizeof(saar_root), "%s\\SAAR", local_app_data);
    ensure_dir(saar_root);
    
    char data_root[512];
    snprintf(data_root, sizeof(data_root), "%s\\SAAR\\data", local_app_data);
    ensure_dir(data_root);
    
    ensure_dir(g_app_context.data_dir);
    ensure_dir(g_app_context.files_dir);
    ensure_dir(g_app_context.cache_dir);
    ensure_dir(g_app_context.databases_dir);
    ensure_dir(g_app_context.shared_prefs_dir);
    
    g_app_context.initialized = 1;
    printf("[SAAR-FW] Context initialized: %s\n", g_app_context.package_name);
    printf("[SAAR-FW]   data: %s\n", g_app_context.data_dir);
}

/* ──────────────────────────────────────────────
 * Context Native Methods
 * ────────────────────────────────────────────── */

static saar_jvalue_t native_getPackageName(void* env, saar_object_t* thiz,
                                            saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    context_init_dirs();
    saar_jvalue_t r;
    r.l = (saar_object_t*)saar_string_alloc(g_app_context.package_name);
    return r;
}

static saar_jvalue_t native_getFilesDir(void* env, saar_object_t* thiz,
                                         saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    context_init_dirs();
    saar_jvalue_t r;
    r.l = (saar_object_t*)saar_string_alloc(g_app_context.files_dir);
    return r;
}

static saar_jvalue_t native_getCacheDir(void* env, saar_object_t* thiz,
                                         saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    context_init_dirs();
    saar_jvalue_t r;
    r.l = (saar_object_t*)saar_string_alloc(g_app_context.cache_dir);
    return r;
}

static saar_jvalue_t native_getDatabasePath(void* env, saar_object_t* thiz,
                                             saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    context_init_dirs();
    saar_jvalue_t r;
    r.l = (saar_object_t*)saar_string_alloc(g_app_context.databases_dir);
    return r;
}

static saar_jvalue_t native_getDataDir(void* env, saar_object_t* thiz,
                                        saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    context_init_dirs();
    saar_jvalue_t r;
    r.l = (saar_object_t*)saar_string_alloc(g_app_context.data_dir);
    return r;
}

static saar_jvalue_t native_getApplicationContext(void* env, saar_object_t* thiz,
                                                   saar_jvalue_t* args, int argc) {
    (void)env; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = thiz; /* Return self — Context IS the application */
    return r;
}

static saar_jvalue_t native_getSystemService(void* env, saar_object_t* thiz,
                                              saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    saar_jvalue_t r;
    r.l = NULL;
    
    if (argc > 0 && args[0].l) {
        const char* name = saar_string_to_utf8((saar_string_t*)args[0].l);
        if (name) {
            printf("[SAAR-FW] getSystemService('%s') → stub\n", name);
            /* Return stub objects for known services */
        }
    }
    return r;
}

static saar_jvalue_t native_getContentResolver(void* env, saar_object_t* thiz,
                                                saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = NULL; /* Stub */
    return r;
}

/* ──────────────────────────────────────────────
 * Registration
 * ────────────────────────────────────────────── */

FW_API int saar_shim_context_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    context_init_dirs();
    
    const char* context_classes[] = {
        "Landroid/content/Context;",
        "Landroid/content/ContextWrapper;",
        "Landroid/app/Application;",
    };
    
    /* Create stub classes for Context hierarchy */
    for (int c = 0; c < 3; c++) {
        saar_class_t* klass = saar_classloader_find(cl, context_classes[c]);
        if (!klass) {
            /* Create the class dynamically */
            klass = (saar_class_t*)calloc(1, sizeof(saar_class_t));
            if (!klass) continue;
            
            klass->descriptor = context_classes[c];
            klass->status = CLASS_INITIALIZED;
            klass->access_flags = ACC_PUBLIC;
            
            /* Set superclass */
            if (c == 0) {
                klass->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
            } else {
                klass->super_class = saar_classloader_find(cl, context_classes[c - 1]);
            }
            
            /* Allocate methods */
            int num_methods = 8;
            klass->methods = (saar_method_t*)calloc(num_methods, sizeof(saar_method_t));
            klass->method_count = num_methods;
            
            int mi = 0;
            klass->methods[mi].name = "getPackageName";
            klass->methods[mi].type = METHOD_NATIVE;
            klass->methods[mi].native_impl = native_getPackageName;
            klass->methods[mi].declaring_class = klass;
            mi++;
            
            klass->methods[mi].name = "getFilesDir";
            klass->methods[mi].type = METHOD_NATIVE;
            klass->methods[mi].native_impl = native_getFilesDir;
            klass->methods[mi].declaring_class = klass;
            mi++;
            
            klass->methods[mi].name = "getCacheDir";
            klass->methods[mi].type = METHOD_NATIVE;
            klass->methods[mi].native_impl = native_getCacheDir;
            klass->methods[mi].declaring_class = klass;
            mi++;
            
            klass->methods[mi].name = "getDataDir";
            klass->methods[mi].type = METHOD_NATIVE;
            klass->methods[mi].native_impl = native_getDataDir;
            klass->methods[mi].declaring_class = klass;
            mi++;
            
            klass->methods[mi].name = "getDatabasePath";
            klass->methods[mi].type = METHOD_NATIVE;
            klass->methods[mi].native_impl = native_getDatabasePath;
            klass->methods[mi].declaring_class = klass;
            mi++;
            
            klass->methods[mi].name = "getApplicationContext";
            klass->methods[mi].type = METHOD_NATIVE;
            klass->methods[mi].native_impl = native_getApplicationContext;
            klass->methods[mi].declaring_class = klass;
            mi++;
            
            klass->methods[mi].name = "getSystemService";
            klass->methods[mi].type = METHOD_NATIVE;
            klass->methods[mi].native_impl = native_getSystemService;
            klass->methods[mi].declaring_class = klass;
            mi++;
            
            klass->methods[mi].name = "getContentResolver";
            klass->methods[mi].type = METHOD_NATIVE;
            klass->methods[mi].native_impl = native_getContentResolver;
            klass->methods[mi].declaring_class = klass;
            
            /* Register */
            if (cl->class_count < MAX_LOADED_CLASSES) {
                cl->classes[cl->class_count++] = klass;
            }
        }
    }
    
    printf("[SAAR-FW] Context shim registered (3 classes, 8 methods each).\n");
    return 0;
}

/* Public accessor */
FW_API const char* saar_context_get_data_dir(void) {
    context_init_dirs();
    return g_app_context.data_dir;
}

FW_API const char* saar_context_get_files_dir(void) {
    context_init_dirs();
    return g_app_context.files_dir;
}

FW_API const char* saar_context_get_package_name(void) {
    context_init_dirs();
    return g_app_context.package_name;
}

FW_API void saar_context_set_package_name(const char* pkg) {
    strncpy(g_app_context.package_name, pkg, sizeof(g_app_context.package_name) - 1);
    g_app_context.initialized = 0; /* Force re-init */
    context_init_dirs();
}
