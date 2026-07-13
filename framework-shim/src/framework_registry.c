/*
 * SAAR — Framework Registry
 *
 * Initializes all framework shim modules in the correct order.
 * Called once when the runtime starts.
 */

#include "saar/framework_shim.h"
#include <stdio.h>

FW_API int saar_framework_init(saar_runtime_t* rt) {
    if (!rt || !rt->class_loader) return -1;
    
    saar_class_loader_t* cl = rt->class_loader;
    int errors = 0;
    
    printf("[SAAR-FW] ┌─────────────────────────────────────────┐\n");
    printf("[SAAR-FW] │  Initializing Android Framework Shim    │\n");
    printf("[SAAR-FW] └─────────────────────────────────────────┘\n");
    
    /* Core — must be first */
    errors += saar_shim_context_register(cl);
    errors += saar_shim_shared_prefs_register(cl);
    errors += saar_shim_build_register(cl);
    errors += saar_shim_log_register(cl);
    
    /* Components */
    errors += saar_shim_activity_register(cl);
    errors += saar_shim_service_register(cl);
    errors += saar_shim_intent_register(cl);
    errors += saar_shim_handler_register(cl);
    
    /* System services */
    errors += saar_shim_notification_register(cl);
    errors += saar_shim_connectivity_register(cl);
    errors += saar_shim_package_manager_register(cl);
    
    printf("[SAAR-FW] Framework initialized: %d classes loaded, %d errors.\n",
           cl->class_count, errors < 0 ? -errors : 0);
    
    return errors;
}

FW_API void saar_framework_shutdown(void) {
    printf("[SAAR-FW] Framework shut down.\n");
}
