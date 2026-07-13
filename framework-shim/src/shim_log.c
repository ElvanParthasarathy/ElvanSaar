/*
 * SAAR — android.util.Log Shim
 *
 * Bridges Android's logging system to Windows console/debug output.
 * Log.d/e/i/w/v all work as expected.
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char* log_level_str[] = {"VERBOSE", "DEBUG", "INFO", "WARN", "ERROR", "ASSERT"};

static saar_jvalue_t log_print(int level, saar_jvalue_t* args, int argc) {
    saar_jvalue_t r;
    r.i = 0;
    
    const char* tag = "";
    const char* msg = "";
    
    if (argc >= 1 && args[0].l) tag = saar_string_to_utf8((saar_string_t*)args[0].l);
    if (argc >= 2 && args[1].l) msg = saar_string_to_utf8((saar_string_t*)args[1].l);
    
    const char* lvl = (level >= 0 && level < 6) ? log_level_str[level] : "?";
    fprintf(level >= 4 ? stderr : stdout, "[%s] %s: %s\n", lvl, tag, msg);
    
    /* Also send to OutputDebugString for debugger */
    char buf[2048];
    snprintf(buf, sizeof(buf), "[%s] %s: %s\n", lvl, tag, msg);
    OutputDebugStringA(buf);
    
    return r;
}

static saar_jvalue_t native_log_v(void* env, saar_object_t* thiz, saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; return log_print(0, args, argc);
}
static saar_jvalue_t native_log_d(void* env, saar_object_t* thiz, saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; return log_print(1, args, argc);
}
static saar_jvalue_t native_log_i(void* env, saar_object_t* thiz, saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; return log_print(2, args, argc);
}
static saar_jvalue_t native_log_w(void* env, saar_object_t* thiz, saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; return log_print(3, args, argc);
}
static saar_jvalue_t native_log_e(void* env, saar_object_t* thiz, saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; return log_print(4, args, argc);
}
static saar_jvalue_t native_log_wtf(void* env, saar_object_t* thiz, saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; return log_print(5, args, argc);
}

static saar_jvalue_t native_log_isLoggable(void* env, saar_object_t* thiz,
                                            saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.i = 1; /* Always loggable */
    return r;
}

FW_API int saar_shim_log_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    saar_class_t* klass = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    klass->descriptor = "Landroid/util/Log;";
    klass->status = CLASS_INITIALIZED;
    klass->access_flags = ACC_PUBLIC | ACC_FINAL;
    klass->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    klass->methods = (saar_method_t*)calloc(7, sizeof(saar_method_t));
    klass->method_count = 7;
    klass->methods[0] = (saar_method_t){.name="v", .type=METHOD_NATIVE, .native_impl=native_log_v, .declaring_class=klass, .access_flags=ACC_PUBLIC|ACC_STATIC};
    klass->methods[1] = (saar_method_t){.name="d", .type=METHOD_NATIVE, .native_impl=native_log_d, .declaring_class=klass, .access_flags=ACC_PUBLIC|ACC_STATIC};
    klass->methods[2] = (saar_method_t){.name="i", .type=METHOD_NATIVE, .native_impl=native_log_i, .declaring_class=klass, .access_flags=ACC_PUBLIC|ACC_STATIC};
    klass->methods[3] = (saar_method_t){.name="w", .type=METHOD_NATIVE, .native_impl=native_log_w, .declaring_class=klass, .access_flags=ACC_PUBLIC|ACC_STATIC};
    klass->methods[4] = (saar_method_t){.name="e", .type=METHOD_NATIVE, .native_impl=native_log_e, .declaring_class=klass, .access_flags=ACC_PUBLIC|ACC_STATIC};
    klass->methods[5] = (saar_method_t){.name="wtf", .type=METHOD_NATIVE, .native_impl=native_log_wtf, .declaring_class=klass, .access_flags=ACC_PUBLIC|ACC_STATIC};
    klass->methods[6] = (saar_method_t){.name="isLoggable", .type=METHOD_NATIVE, .native_impl=native_log_isLoggable, .declaring_class=klass, .access_flags=ACC_PUBLIC|ACC_STATIC};
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = klass;
    
    printf("[SAAR-FW] android.util.Log shim registered (→ console + DebugOutput).\n");
    return 0;
}
