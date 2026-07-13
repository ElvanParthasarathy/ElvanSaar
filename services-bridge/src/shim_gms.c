#include "saar/services_shim.h"
#include <stdio.h>

/* -------------------------------------------------------------------------
 * GoogleApiAvailability JNI
 * -------------------------------------------------------------------------
 * WhatsApp uses isGooglePlayServicesAvailable(Context) to decide whether
 * to use FCM (Firebase) or its own fallback WebSockets.
 * We return 1 (SERVICE_MISSING) to force the fallback mode. 
 */

static saar_jvalue_t jni_gms_isAvailable(void* env, saar_object_t* clazz, saar_jvalue_t* args, int arg_count) {
    /* 1 == ConnectionResult.SERVICE_MISSING */
    return (saar_jvalue_t){.i = GMS_SERVICE_MISSING};
}

static saar_jvalue_t jni_gms_getInstance(void* env, saar_object_t* clazz, saar_jvalue_t* args, int arg_count) {
    /* Return a singleton mock object */
    static saar_object_t* s_instance = NULL;
    if (!s_instance) {
        /* Allocate a dummy object of type GoogleApiAvailability */
        saar_class_t* klass = saar_classloader_find((saar_class_loader_t*)(((saar_runtime_t*)env)->class_loader), "com/google/android/gms/common/GoogleApiAvailability");
        if (klass) s_instance = saar_object_alloc(klass);
    }
    return (saar_jvalue_t){.l = s_instance};
}

SVC_API int saar_shim_gms_register(saar_class_loader_t* cl) {
    saar_class_t* c = saar_classloader_find(cl, "com/google/android/gms/common/GoogleApiAvailability");
    if (!c) {
        /* Optionally, we could create a stub class dynamically, but usually WhatsApp bundles it */
        return -1;
    }
    saar_class_register_native(c, "getInstance", "()Lcom/google/android/gms/common/GoogleApiAvailability;", jni_gms_getInstance);
    saar_class_register_native(c, "isGooglePlayServicesAvailable", "(Landroid/content/Context;)I", jni_gms_isAvailable);
    return 0;
}
