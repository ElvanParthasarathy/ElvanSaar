/*
 * SAAR — Binder IPC Shim (Android Binder → Windows Named Pipes / RPC)
 */

#ifndef SAAR_BINDER_SHIM_H
#define SAAR_BINDER_SHIM_H

#include "saar/types.h"

/* 
 * Android Binder is the inter-process communication mechanism.
 * Apps use it to talk to system services (PackageManager, NotificationManager, etc.)
 * 
 * In SAAR, we replace Binder with a lightweight message-passing system
 * using Windows Named Pipes, where the services-bridge (Rust) acts as
 * the ServiceManager.
 */

/* Binder transaction codes */
#define SAAR_BINDER_WRITE_READ       _IOWR('b', 1, void*)
#define SAAR_BINDER_SET_MAX_THREADS  _IOW('b', 5, uint32_t)
#define SAAR_BINDER_VERSION          _IOWR('b', 9, void*)

/* Binder operation codes */
#define SAAR_BC_TRANSACTION          0x40000000
#define SAAR_BC_REPLY                0x40000001
#define SAAR_BC_FREE_BUFFER          0x40000002

#define SAAR_BR_TRANSACTION          0x80000000
#define SAAR_BR_REPLY                0x80000001
#define SAAR_BR_NOOP                 0x80000002
#define SAAR_BR_DEAD_BINDER          0x80000003

/* Simplified _IOWR / _IOW macros for our shim */
#ifndef _IOW
#define _IOW(type, nr, size)  (((type) << 8) | (nr))
#define _IOWR(type, nr, size) (((type) << 8) | (nr) | 0x40000000)
#endif

/* ──────────────────────────────────────────────
 * Service registry (replaces Android ServiceManager)
 * ────────────────────────────────────────────── */

#define SAAR_SERVICE_MAX_NAME 128
#define SAAR_MAX_SERVICES     64

/* Known service IDs */
#define SAAR_SVC_ACTIVITY_MANAGER       1
#define SAAR_SVC_PACKAGE_MANAGER        2
#define SAAR_SVC_NOTIFICATION_MANAGER   3
#define SAAR_SVC_CONNECTIVITY_SERVICE   4
#define SAAR_SVC_WINDOW_MANAGER         5
#define SAAR_SVC_AUDIO_SERVICE          6
#define SAAR_SVC_MEDIA_SESSION          7
#define SAAR_SVC_CONTENT_SERVICE        8
#define SAAR_SVC_ALARM_MANAGER          9
#define SAAR_SVC_POWER_MANAGER          10
#define SAAR_SVC_TELEPHONY_SERVICE      11

/* Service registration callback */
typedef int (*saar_service_handler_t)(int service_id, int transaction_code,
                                       const void* data, size_t data_len,
                                       void* reply, size_t* reply_len);

typedef struct saar_service_entry {
    int                     id;
    char                    name[SAAR_SERVICE_MAX_NAME];
    saar_service_handler_t  handler;
    int                     active;
} saar_service_entry_t;

/* ──────────────────────────────────────────────
 * Binder Shim API
 * ────────────────────────────────────────────── */

/* Initialize binder subsystem */
SAAR_API int saar_binder_init(void);
SAAR_API void saar_binder_shutdown(void);

/* Open /dev/binder (returns a binder FD) */
SAAR_API int saar_binder_open(void);

/* Process binder ioctl commands */
SAAR_API int saar_binder_ioctl(int fd, unsigned long request, void* arg);

/* Service registration (called by our service bridge) */
SAAR_API int saar_service_register(int id, const char* name,
                                    saar_service_handler_t handler);
SAAR_API int saar_service_unregister(int id);

/* Make a synchronous service call (used by Android Framework shim) */
SAAR_API int saar_service_call(int service_id, int transaction_code,
                                const void* data, size_t data_len,
                                void* reply, size_t reply_max, size_t* reply_len);

/* Get service by name (like ServiceManager.getService()) */
SAAR_API int saar_service_lookup(const char* name);

#endif /* SAAR_BINDER_SHIM_H */
