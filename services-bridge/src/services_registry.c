#include "saar/services_shim.h"
#include <stdio.h>

/* Top-level initialization for the services bridge */
SVC_API int saar_services_init(saar_runtime_t* rt) {
    if (!rt || !rt->class_loader) return -1;
    
    saar_shim_gms_register(rt->class_loader);
    saar_shim_telephony_register(rt->class_loader);
    saar_shim_camera_register(rt->class_loader);
    saar_shim_media_register(rt->class_loader);
    
    printf("[SAAR-SVC] WhatsApp-specific service bridges initialized.\n");
    return 0;
}
