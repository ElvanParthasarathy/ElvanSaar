#include "saar/services_shim.h"
#include <stdio.h>

/* -------------------------------------------------------------------------
 * TelephonyManager JNI
 * -------------------------------------------------------------------------
 * Mocks the Telephony subsystem. Return valid-looking dummy data.
 */

static saar_jvalue_t jni_telephony_getSimState(void* env, saar_object_t* obj, saar_jvalue_t* args, int arg_count) {
    /* 5 == TelephonyManager.SIM_STATE_READY */
    return (saar_jvalue_t){.i = 5};
}

static saar_jvalue_t jni_telephony_getNetworkCountryIso(void* env, saar_object_t* obj, saar_jvalue_t* args, int arg_count) {
    /* Return US for dummy data, WhatsApp will use this for default country code */
    saar_string_t* str = saar_string_alloc("us");
    return (saar_jvalue_t){.l = (void*)str};
}

static saar_jvalue_t jni_telephony_getNetworkOperator(void* env, saar_object_t* obj, saar_jvalue_t* args, int arg_count) {
    /* MCC/MNC for T-Mobile US dummy */
    saar_string_t* str = saar_string_alloc("310260");
    return (saar_jvalue_t){.l = (void*)str};
}

SVC_API int saar_shim_telephony_register(saar_class_loader_t* cl) {
    saar_class_t* c = saar_classloader_find(cl, "android/telephony/TelephonyManager");
    if (!c) return -1;
    
    saar_class_register_native(c, "getSimState", "()I", jni_telephony_getSimState);
    saar_class_register_native(c, "getNetworkCountryIso", "()Ljava/lang/String;", jni_telephony_getNetworkCountryIso);
    saar_class_register_native(c, "getNetworkOperator", "()Ljava/lang/String;", jni_telephony_getNetworkOperator);
    
    return 0;
}
