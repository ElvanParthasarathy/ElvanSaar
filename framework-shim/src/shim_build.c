/*
 * SAAR — android.os.Build / Build.VERSION Shim
 *
 * Spoofs device info so WhatsApp thinks it's running on a real device.
 * Reports as Pixel 8 / Android 14 (API 34).
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Spoofed device identity — matches bionic_shim.c */
#define DEVICE_MANUFACTURER  "Google"
#define DEVICE_MODEL         "Pixel 8"
#define DEVICE_PRODUCT       "shiba"
#define DEVICE_BRAND         "google"
#define DEVICE_BOARD         "shiba"
#define DEVICE_HARDWARE      "tensor"
#define DEVICE_DEVICE        "shiba"
#define DEVICE_FINGERPRINT   "google/shiba/shiba:14/UD1A.230803.041/10808477:user/release-keys"
#define DEVICE_DISPLAY       "UD1A.230803.041"
#define DEVICE_BOOTLOADER    "slider-14.1-10808477"
#define DEVICE_HOST          "abfarm-release-rbe-64-00085"

#define VERSION_RELEASE      "14"
#define VERSION_SDK_INT      "34"
#define VERSION_CODENAME     "REL"
#define VERSION_INCREMENTAL  "10808477"
#define VERSION_BASE_OS      ""
#define VERSION_SECURITY     "2024-01-05"

FW_API int saar_shim_build_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    /* android.os.Build — with static string fields */
    saar_class_t* build = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    build->descriptor = "Landroid/os/Build;";
    build->status = CLASS_INITIALIZED;
    build->access_flags = ACC_PUBLIC;
    build->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    
    /* Static fields */
    int nf = 11;
    build->static_fields = (saar_field_t*)calloc(nf, sizeof(saar_field_t));
    build->static_field_count = nf;
    build->static_values = (saar_jvalue_t*)calloc(nf, sizeof(saar_jvalue_t));
    
    const char* field_names[] = {
        "MANUFACTURER", "MODEL", "PRODUCT", "BRAND", "BOARD",
        "HARDWARE", "DEVICE", "FINGERPRINT", "DISPLAY", "BOOTLOADER", "HOST"
    };
    const char* field_values[] = {
        DEVICE_MANUFACTURER, DEVICE_MODEL, DEVICE_PRODUCT, DEVICE_BRAND, DEVICE_BOARD,
        DEVICE_HARDWARE, DEVICE_DEVICE, DEVICE_FINGERPRINT, DEVICE_DISPLAY,
        DEVICE_BOOTLOADER, DEVICE_HOST
    };
    
    for (int i = 0; i < nf; i++) {
        build->static_fields[i].name = field_names[i];
        build->static_fields[i].field_idx = i;
        build->static_fields[i].access_flags = ACC_PUBLIC | ACC_STATIC | ACC_FINAL;
        build->static_fields[i].declaring_class = build;
        build->static_values[i].l = (saar_object_t*)saar_string_alloc(field_values[i]);
    }
    
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = build;
    
    /* android.os.Build$VERSION */
    saar_class_t* version = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    version->descriptor = "Landroid/os/Build$VERSION;";
    version->status = CLASS_INITIALIZED;
    version->access_flags = ACC_PUBLIC | ACC_STATIC;
    version->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    
    int nv = 6;
    version->static_fields = (saar_field_t*)calloc(nv, sizeof(saar_field_t));
    version->static_field_count = nv;
    version->static_values = (saar_jvalue_t*)calloc(nv, sizeof(saar_jvalue_t));
    
    const char* ver_names[] = {
        "RELEASE", "SDK_INT", "CODENAME", "INCREMENTAL", "BASE_OS", "SECURITY_PATCH"
    };
    
    /* String fields */
    version->static_fields[0].name = "RELEASE";
    version->static_fields[0].field_idx = 0;
    version->static_fields[0].access_flags = ACC_PUBLIC | ACC_STATIC | ACC_FINAL;
    version->static_fields[0].declaring_class = version;
    version->static_values[0].l = (saar_object_t*)saar_string_alloc(VERSION_RELEASE);
    
    /* SDK_INT is an integer, not a string */
    version->static_fields[1].name = "SDK_INT";
    version->static_fields[1].field_idx = 1;
    version->static_fields[1].access_flags = ACC_PUBLIC | ACC_STATIC | ACC_FINAL;
    version->static_fields[1].declaring_class = version;
    version->static_values[1].i = 34;
    
    version->static_fields[2].name = "CODENAME";
    version->static_fields[2].field_idx = 2;
    version->static_fields[2].access_flags = ACC_PUBLIC | ACC_STATIC | ACC_FINAL;
    version->static_fields[2].declaring_class = version;
    version->static_values[2].l = (saar_object_t*)saar_string_alloc(VERSION_CODENAME);
    
    version->static_fields[3].name = "INCREMENTAL";
    version->static_fields[3].field_idx = 3;
    version->static_fields[3].access_flags = ACC_PUBLIC | ACC_STATIC | ACC_FINAL;
    version->static_fields[3].declaring_class = version;
    version->static_values[3].l = (saar_object_t*)saar_string_alloc(VERSION_INCREMENTAL);
    
    version->static_fields[4].name = "BASE_OS";
    version->static_fields[4].field_idx = 4;
    version->static_fields[4].access_flags = ACC_PUBLIC | ACC_STATIC | ACC_FINAL;
    version->static_fields[4].declaring_class = version;
    version->static_values[4].l = (saar_object_t*)saar_string_alloc(VERSION_BASE_OS);
    
    version->static_fields[5].name = "SECURITY_PATCH";
    version->static_fields[5].field_idx = 5;
    version->static_fields[5].access_flags = ACC_PUBLIC | ACC_STATIC | ACC_FINAL;
    version->static_fields[5].declaring_class = version;
    version->static_values[5].l = (saar_object_t*)saar_string_alloc(VERSION_SECURITY);
    
    (void)ver_names;  /* Names already used individually */
    
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = version;
    
    printf("[SAAR-FW] Build/VERSION shim: %s %s (API %d)\n",
           DEVICE_MANUFACTURER, DEVICE_MODEL, 34);
    return 0;
}
