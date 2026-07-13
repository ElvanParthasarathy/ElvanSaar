/*
 * SAAR — Android Framework Shim API
 *
 * Provides native implementations of Android framework classes.
 * Each shim module registers itself with the class loader,
 * providing native method implementations that bridge to Windows APIs.
 *
 * Core Classes Shimmed:
 *   - android.content.Context / ContextWrapper / Application
 *   - android.content.SharedPreferences
 *   - android.app.Activity
 *   - android.app.Service
 *   - android.content.Intent / Bundle
 *   - android.app.NotificationManager → Windows Toast
 *   - android.net.ConnectivityManager
 *   - android.content.pm.PackageManager
 *   - android.os.Handler / Looper
 *   - android.util.Log
 *   - android.os.Build / Build.VERSION
 */

#ifndef SAAR_FRAMEWORK_SHIM_H
#define SAAR_FRAMEWORK_SHIM_H

#include "saar/art_runtime.h"

#ifdef _WIN32
    #ifdef SAAR_FRAMEWORK_SHIM
        #define FW_API __declspec(dllexport)
    #else
        #define FW_API __declspec(dllimport)
    #endif
#else
    #define FW_API
#endif

/* ──────────────────────────────────────────────
 * Framework Initialization
 * ────────────────────────────────────────────── */

/* Register all framework shim classes with the runtime */
FW_API int saar_framework_init(saar_runtime_t* rt);

/* Shutdown framework */
FW_API void saar_framework_shutdown(void);

/* ──────────────────────────────────────────────
 * Individual Shim Modules
 * ────────────────────────────────────────────── */

/* Context & Application */
FW_API int saar_shim_context_register(saar_class_loader_t* cl);

/* Context public accessors */
FW_API const char* saar_context_get_data_dir(void);
FW_API const char* saar_context_get_files_dir(void);
FW_API const char* saar_context_get_package_name(void);
FW_API void saar_context_set_package_name(const char* pkg);

/* SharedPreferences → Windows file-backed key-value store */
FW_API int saar_shim_shared_prefs_register(saar_class_loader_t* cl);

/* Activity lifecycle */
FW_API int saar_shim_activity_register(saar_class_loader_t* cl);

/* Service */
FW_API int saar_shim_service_register(saar_class_loader_t* cl);

/* Intent & Bundle */
FW_API int saar_shim_intent_register(saar_class_loader_t* cl);

/* NotificationManager → Windows Toast Notifications */
FW_API int saar_shim_notification_register(saar_class_loader_t* cl);

/* ConnectivityManager */
FW_API int saar_shim_connectivity_register(saar_class_loader_t* cl);

/* PackageManager */
FW_API int saar_shim_package_manager_register(saar_class_loader_t* cl);

/* Handler / Looper */
FW_API int saar_shim_handler_register(saar_class_loader_t* cl);

/* android.util.Log */
FW_API int saar_shim_log_register(saar_class_loader_t* cl);

/* android.os.Build */
FW_API int saar_shim_build_register(saar_class_loader_t* cl);

/* ──────────────────────────────────────────────
 * SharedPreferences API (used by WhatsApp extensively)
 * ────────────────────────────────────────────── */

#define SAAR_PREFS_MAX_KEYS   1024
#define SAAR_PREFS_MAX_KEY    256
#define SAAR_PREFS_MAX_VALUE  4096

typedef struct saar_prefs_entry {
    char    key[SAAR_PREFS_MAX_KEY];
    char    value[SAAR_PREFS_MAX_VALUE];
    int     type;   /* 0=string, 1=int, 2=long, 3=float, 4=bool, 5=set */
} saar_prefs_entry_t;

typedef struct saar_prefs {
    char                name[256];
    char                file_path[1024];
    saar_prefs_entry_t  entries[SAAR_PREFS_MAX_KEYS];
    int                 count;
    int                 dirty;
} saar_prefs_t;

/* SharedPreferences file operations */
FW_API saar_prefs_t* saar_prefs_open(const char* name);
FW_API void saar_prefs_close(saar_prefs_t* prefs);
FW_API const char* saar_prefs_get_string(saar_prefs_t* prefs, const char* key, const char* default_val);
FW_API int saar_prefs_get_int(saar_prefs_t* prefs, const char* key, int default_val);
FW_API int64_t saar_prefs_get_long(saar_prefs_t* prefs, const char* key, int64_t default_val);
FW_API int saar_prefs_get_bool(saar_prefs_t* prefs, const char* key, int default_val);
FW_API void saar_prefs_put_string(saar_prefs_t* prefs, const char* key, const char* value);
FW_API void saar_prefs_put_int(saar_prefs_t* prefs, const char* key, int value);
FW_API void saar_prefs_put_long(saar_prefs_t* prefs, const char* key, int64_t value);
FW_API void saar_prefs_put_bool(saar_prefs_t* prefs, const char* key, int value);
FW_API int saar_prefs_commit(saar_prefs_t* prefs);
FW_API void saar_prefs_apply(saar_prefs_t* prefs);

/* ──────────────────────────────────────────────
 * Notification API → Windows Toast
 * ────────────────────────────────────────────── */

typedef struct saar_notification {
    char    title[256];
    char    text[1024];
    char    channel_id[128];
    int     priority;
    int     id;
} saar_notification_t;

FW_API int saar_notify_show(const saar_notification_t* notif);
FW_API int saar_notify_cancel(int id);

/* ──────────────────────────────────────────────
 * Intent/Bundle storage
 * ────────────────────────────────────────────── */

#define SAAR_BUNDLE_MAX_ENTRIES 64

typedef struct saar_bundle_entry {
    char                key[128];
    saar_jvalue_t       value;
    char                str_value[512];
    int                 type;   /* 0=int, 1=long, 2=string, 3=bool, 4=object */
} saar_bundle_entry_t;

typedef struct saar_bundle {
    saar_bundle_entry_t entries[SAAR_BUNDLE_MAX_ENTRIES];
    int                 count;
} saar_bundle_t;

FW_API saar_bundle_t* saar_bundle_create(void);
FW_API void saar_bundle_destroy(saar_bundle_t* b);
FW_API void saar_bundle_put_string(saar_bundle_t* b, const char* key, const char* val);
FW_API void saar_bundle_put_int(saar_bundle_t* b, const char* key, int val);
FW_API const char* saar_bundle_get_string(saar_bundle_t* b, const char* key, const char* def);
FW_API int saar_bundle_get_int(saar_bundle_t* b, const char* key, int def);

#endif /* SAAR_FRAMEWORK_SHIM_H */
