/*
 * SAAR — Android Service Bridges
 *
 * This shim mocks and bridges WhatsApp-specific device requirements:
 * 1. GMS (Google Play Services) / Firebase Cloud Messaging
 * 2. Telephony Subsystem
 * 3. Hardware Camera / Media
 */

#ifndef SAAR_SERVICES_SHIM_H
#define SAAR_SERVICES_SHIM_H

#include <stdint.h>
#include "saar/art_runtime.h"

#ifdef _WIN32
    #define SVC_API
#else
    #define SVC_API
#endif

/* ──────────────────────────────────────────────
 * Google Play Services (GMS) Mock API
 * ──────────────────────────────────────────────
 * WhatsApp checks `GoogleApiAvailability.getInstance().isGooglePlayServicesAvailable()`
 * If true, it uses Firebase (FCM). If false or missing, it falls back to
 * WhatsApp's internal XMPP socket system.
 * We want to return SUCCESS code 0 to satisfy checks but mock the connection,
 * or explicitly return SERVICE_MISSING (1) so WA falls back.
 */

#define GMS_SUCCESS 0
#define GMS_SERVICE_MISSING 1

/* Register GMS / FCM mock classes */
SVC_API int saar_shim_gms_register(saar_class_loader_t* cl);

/* ──────────────────────────────────────────────
 * TelephonyManager Mock API
 * ──────────────────────────────────────────────
 * WhatsApp verifies phone states, sim state, and device IDs during
 * registration. We mock this to report a valid dummy configuration
 * so WhatsApp doesn't crash throwing SecurityException.
 */

SVC_API int saar_shim_telephony_register(saar_class_loader_t* cl);

/* ──────────────────────────────────────────────
 * Camera / Hardware Mock API
 * ──────────────────────────────────────────────
 * If the user opens the camera tab, WA tries to initialize `Camera2`.
 * We stub `CameraManager.getCameraIdList()` to return an empty array,
 * preventing a crash on Windows devices without cameras.
 */

SVC_API int saar_shim_camera_register(saar_class_loader_t* cl);

/* ──────────────────────────────────────────────
 * Media & Audio Mock API
 * ──────────────────────────────────────────────
 * Mocks AudioManager to prevent audio routing crashes.
 */

SVC_API int saar_shim_media_register(saar_class_loader_t* cl);

/* ──────────────────────────────────────────────
 * Global Registration
 * ────────────────────────────────────────────── */

SVC_API int saar_services_init(saar_runtime_t* rt);

#endif /* SAAR_SERVICES_SHIM_H */
