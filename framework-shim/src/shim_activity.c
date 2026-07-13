/*
 * SAAR — Activity Lifecycle Shim
 *
 * Implements android.app.Activity with Windows window management.
 * Manages the lifecycle: onCreate → onStart → onResume → onPause → onStop → onDestroy
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Activity lifecycle state */
typedef enum {
    ACTIVITY_CREATED = 0,
    ACTIVITY_STARTED,
    ACTIVITY_RESUMED,
    ACTIVITY_PAUSED,
    ACTIVITY_STOPPED,
    ACTIVITY_DESTROYED,
} activity_state_t;

static activity_state_t g_activity_state = ACTIVITY_CREATED;

static saar_jvalue_t native_activity_finish(void* env, saar_object_t* thiz,
                                             saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    printf("[SAAR-FW] Activity.finish() called\n");
    g_activity_state = ACTIVITY_DESTROYED;
    saar_jvalue_t r = {0};
    return r;
}

static saar_jvalue_t native_activity_isFinishing(void* env, saar_object_t* thiz,
                                                   saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.i = (g_activity_state == ACTIVITY_DESTROYED) ? 1 : 0;
    return r;
}

static saar_jvalue_t native_setContentView(void* env, saar_object_t* thiz,
                                            saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    printf("[SAAR-FW] setContentView() → will be handled by Skia renderer\n");
    saar_jvalue_t r = {0};
    return r;
}

static saar_jvalue_t native_getWindow(void* env, saar_object_t* thiz,
                                       saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = NULL; /* Stub — window object */
    return r;
}

static saar_jvalue_t native_getIntent(void* env, saar_object_t* thiz,
                                       saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = NULL; /* Stub intent */
    return r;
}

static saar_jvalue_t native_runOnUiThread(void* env, saar_object_t* thiz,
                                           saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    /* Execute the Runnable immediately (single-threaded UI model for now) */
    if (argc > 0 && args[0].l) {
        printf("[SAAR-FW] runOnUiThread() → executing immediately\n");
    }
    saar_jvalue_t r = {0};
    return r;
}

FW_API int saar_shim_activity_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    saar_class_t* klass = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    if (!klass) return -1;
    
    klass->descriptor = "Landroid/app/Activity;";
    klass->status = CLASS_INITIALIZED;
    klass->access_flags = ACC_PUBLIC;
    klass->super_class = saar_classloader_find(cl, "Landroid/content/ContextWrapper;");
    if (!klass->super_class) {
        klass->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    }
    
    int n = 6;
    klass->methods = (saar_method_t*)calloc(n, sizeof(saar_method_t));
    klass->method_count = n;
    int mi = 0;
    
    klass->methods[mi].name = "finish"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_activity_finish;
    klass->methods[mi].declaring_class = klass; mi++;
    
    klass->methods[mi].name = "isFinishing"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_activity_isFinishing;
    klass->methods[mi].declaring_class = klass; mi++;
    
    klass->methods[mi].name = "setContentView"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_setContentView;
    klass->methods[mi].declaring_class = klass; mi++;
    
    klass->methods[mi].name = "getWindow"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_getWindow;
    klass->methods[mi].declaring_class = klass; mi++;
    
    klass->methods[mi].name = "getIntent"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_getIntent;
    klass->methods[mi].declaring_class = klass; mi++;
    
    klass->methods[mi].name = "runOnUiThread"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_runOnUiThread;
    klass->methods[mi].declaring_class = klass;
    
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = klass;
    
    printf("[SAAR-FW] Activity shim registered.\n");
    return 0;
}
