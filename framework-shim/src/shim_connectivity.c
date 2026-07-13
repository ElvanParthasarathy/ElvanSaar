/*
 * SAAR — ConnectivityManager Shim
 *
 * Reports network connectivity using WinSock/WinHTTP.
 * WhatsApp checks connectivity frequently for message sync.
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wininet.h>

#pragma comment(lib, "wininet.lib")

static saar_jvalue_t native_isConnected(void* env, saar_object_t* thiz,
                                         saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    DWORD flags;
    r.i = InternetGetConnectedState(&flags, 0) ? 1 : 0;
    return r;
}

static saar_jvalue_t native_getActiveNetworkInfo(void* env, saar_object_t* thiz,
                                                   saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = NULL; /* Stub NetworkInfo object */
    return r;
}

static saar_jvalue_t native_getNetworkType(void* env, saar_object_t* thiz,
                                            saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    DWORD flags;
    if (InternetGetConnectedState(&flags, 0)) {
        r.i = (flags & INTERNET_CONNECTION_LAN) ? 1 : 0; /* 1=WiFi, 0=Mobile */
    } else {
        r.i = -1;
    }
    return r;
}

FW_API int saar_shim_connectivity_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    saar_class_t* klass = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    klass->descriptor = "Landroid/net/ConnectivityManager;";
    klass->status = CLASS_INITIALIZED;
    klass->access_flags = ACC_PUBLIC;
    klass->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    klass->methods = (saar_method_t*)calloc(3, sizeof(saar_method_t));
    klass->method_count = 3;
    klass->methods[0] = (saar_method_t){.name="isConnected", .type=METHOD_NATIVE, .native_impl=native_isConnected, .declaring_class=klass};
    klass->methods[1] = (saar_method_t){.name="getActiveNetworkInfo", .type=METHOD_NATIVE, .native_impl=native_getActiveNetworkInfo, .declaring_class=klass};
    klass->methods[2] = (saar_method_t){.name="getNetworkType", .type=METHOD_NATIVE, .native_impl=native_getNetworkType, .declaring_class=klass};
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = klass;
    
    /* NetworkInfo stub */
    saar_class_t* ni = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    ni->descriptor = "Landroid/net/NetworkInfo;";
    ni->status = CLASS_INITIALIZED;
    ni->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = ni;
    
    printf("[SAAR-FW] ConnectivityManager shim registered (using WinINet).\n");
    return 0;
}
