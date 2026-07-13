/*
 * SAAR — PackageManager Shim
 *
 * Stubs for android.content.pm.PackageManager.
 * WhatsApp uses it to check installed apps, permissions, versions.
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static saar_jvalue_t native_getPackageInfo(void* env, saar_object_t* thiz,
                                            saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = NULL; /* Stub PackageInfo */
    return r;
}

static saar_jvalue_t native_getApplicationInfo(void* env, saar_object_t* thiz,
                                                saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = NULL;
    return r;
}

static saar_jvalue_t native_checkPermission(void* env, saar_object_t* thiz,
                                             saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.i = 0; /* PERMISSION_GRANTED = 0 (always grant on Windows) */
    return r;
}

static saar_jvalue_t native_hasSystemFeature(void* env, saar_object_t* thiz,
                                              saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    saar_jvalue_t r;
    r.i = 0; /* Default: feature not available */
    
    if (argc >= 1 && args[0].l) {
        const char* feature = saar_string_to_utf8((saar_string_t*)args[0].l);
        /* Report camera/telephony as unavailable, network as available */
        if (feature && strstr(feature, "wifi")) r.i = 1;
        if (feature && strstr(feature, "ethernet")) r.i = 1;
    }
    return r;
}

static saar_jvalue_t native_queryIntentActivities(void* env, saar_object_t* thiz,
                                                    saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = NULL; /* Empty list */
    return r;
}

FW_API int saar_shim_package_manager_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    saar_class_t* klass = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    klass->descriptor = "Landroid/content/pm/PackageManager;";
    klass->status = CLASS_INITIALIZED;
    klass->access_flags = ACC_PUBLIC | ACC_ABSTRACT;
    klass->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    klass->methods = (saar_method_t*)calloc(5, sizeof(saar_method_t));
    klass->method_count = 5;
    klass->methods[0] = (saar_method_t){.name="getPackageInfo", .type=METHOD_NATIVE, .native_impl=native_getPackageInfo, .declaring_class=klass};
    klass->methods[1] = (saar_method_t){.name="getApplicationInfo", .type=METHOD_NATIVE, .native_impl=native_getApplicationInfo, .declaring_class=klass};
    klass->methods[2] = (saar_method_t){.name="checkPermission", .type=METHOD_NATIVE, .native_impl=native_checkPermission, .declaring_class=klass};
    klass->methods[3] = (saar_method_t){.name="hasSystemFeature", .type=METHOD_NATIVE, .native_impl=native_hasSystemFeature, .declaring_class=klass};
    klass->methods[4] = (saar_method_t){.name="queryIntentActivities", .type=METHOD_NATIVE, .native_impl=native_queryIntentActivities, .declaring_class=klass};
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = klass;
    
    /* PackageInfo stub */
    saar_class_t* pi = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    pi->descriptor = "Landroid/content/pm/PackageInfo;";
    pi->status = CLASS_INITIALIZED;
    pi->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = pi;
    
    /* ApplicationInfo stub */
    saar_class_t* ai = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    ai->descriptor = "Landroid/content/pm/ApplicationInfo;";
    ai->status = CLASS_INITIALIZED;
    ai->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = ai;
    
    printf("[SAAR-FW] PackageManager shim registered (all permissions granted).\n");
    return 0;
}
