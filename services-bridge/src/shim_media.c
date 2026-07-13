#include "saar/services_shim.h"
#include <stdio.h>

/* -------------------------------------------------------------------------
 * AudioManager JNI
 * -------------------------------------------------------------------------
 * WhatsApp uses AudioManager to route voice notes and calls.
 * We mock this to avoid native AudioTrack crashes.
 */

static saar_jvalue_t jni_audio_getMode(void* env, saar_object_t* obj, saar_jvalue_t* args, int arg_count) {
    /* 0 == MODE_NORMAL */
    return (saar_jvalue_t){.i = 0};
}

static saar_jvalue_t jni_audio_isMicrophoneMute(void* env, saar_object_t* obj, saar_jvalue_t* args, int arg_count) {
    return (saar_jvalue_t){.i = 0}; /* false */
}

SVC_API int saar_shim_media_register(saar_class_loader_t* cl) {
    saar_class_t* c = saar_classloader_find(cl, "android/media/AudioManager");
    if (!c) return -1;
    
    saar_class_register_native(c, "getMode", "()I", jni_audio_getMode);
    saar_class_register_native(c, "isMicrophoneMute", "()Z", jni_audio_isMicrophoneMute);
    
    return 0;
}
