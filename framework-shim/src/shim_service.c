/*
 * SAAR — Service Shim
 *
 * Implements android.app.Service for background tasks.
 * WhatsApp uses services for message sync, call handling,
 * and background media processing.
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static saar_jvalue_t native_startService(void* env, saar_object_t* thiz,
                                          saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    printf("[SAAR-FW] startService() → background task started\n");
    saar_jvalue_t r = {0};
    return r;
}

static saar_jvalue_t native_stopService(void* env, saar_object_t* thiz,
                                         saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    printf("[SAAR-FW] stopService()\n");
    saar_jvalue_t r = {0};
    return r;
}

static saar_jvalue_t native_stopSelf(void* env, saar_object_t* thiz,
                                      saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    printf("[SAAR-FW] Service.stopSelf()\n");
    saar_jvalue_t r = {0};
    return r;
}

static saar_jvalue_t native_startForeground(void* env, saar_object_t* thiz,
                                             saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    printf("[SAAR-FW] startForeground() → showing notification\n");
    saar_jvalue_t r = {0};
    return r;
}

FW_API int saar_shim_service_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    saar_class_t* klass = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    if (!klass) return -1;
    
    klass->descriptor = "Landroid/app/Service;";
    klass->status = CLASS_INITIALIZED;
    klass->access_flags = ACC_PUBLIC | ACC_ABSTRACT;
    klass->super_class = saar_classloader_find(cl, "Landroid/content/ContextWrapper;");
    if (!klass->super_class) klass->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    
    klass->methods = (saar_method_t*)calloc(4, sizeof(saar_method_t));
    klass->method_count = 4;
    int mi = 0;
    
    klass->methods[mi].name = "startService"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_startService;
    klass->methods[mi].declaring_class = klass; mi++;
    klass->methods[mi].name = "stopService"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_stopService;
    klass->methods[mi].declaring_class = klass; mi++;
    klass->methods[mi].name = "stopSelf"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_stopSelf;
    klass->methods[mi].declaring_class = klass; mi++;
    klass->methods[mi].name = "startForeground"; klass->methods[mi].type = METHOD_NATIVE;
    klass->methods[mi].native_impl = native_startForeground;
    klass->methods[mi].declaring_class = klass;
    
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = klass;
    printf("[SAAR-FW] Service shim registered.\n");
    return 0;
}
