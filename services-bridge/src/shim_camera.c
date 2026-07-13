#include "saar/services_shim.h"
#include <stdio.h>

/* -------------------------------------------------------------------------
 * CameraManager JNI
 * -------------------------------------------------------------------------
 * WhatsApp uses android.hardware.camera2.CameraManager.
 * If we return an empty array for getCameraIdList(), it gracefully assumes
 * the device has no cameras, preventing a crash.
 */

static saar_jvalue_t jni_camera_getCameraIdList(void* env, saar_object_t* obj, saar_jvalue_t* args, int arg_count) {
    /* We need to return an empty String[] array. */
    /* Get the String class */
    saar_class_loader_t* cl = (saar_class_loader_t*)(((saar_runtime_t*)env)->class_loader);
    saar_class_t* string_class = saar_classloader_find(cl, "java/lang/String");
    
    if (!string_class) return (saar_jvalue_t){.l = NULL};
    
    /* Allocate array of length 0 */
    saar_array_t* empty_array = saar_array_alloc(string_class, 0, sizeof(saar_object_t*));
    
    return (saar_jvalue_t){.l = (void*)empty_array};
}

SVC_API int saar_shim_camera_register(saar_class_loader_t* cl) {
    saar_class_t* c = saar_classloader_find(cl, "android/hardware/camera2/CameraManager");
    if (!c) return -1;
    
    saar_class_register_native(c, "getCameraIdList", "()[Ljava/lang/String;", jni_camera_getCameraIdList);
    
    return 0;
}
