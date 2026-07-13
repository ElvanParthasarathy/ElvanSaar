/*
 * SAAR — Binder IPC Shim Implementation
 *
 * Replaces Android's Binder kernel driver with an in-process
 * service registry. When WhatsApp calls a system service
 * (e.g., NotificationManager), the call goes through this shim
 * instead of the Linux Binder driver, and dispatches to our
 * registered service handlers.
 *
 * This is the bridge between the Android world and our
 * Windows-native service implementations.
 */

#include "saar/binder_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ──────────────────────────────────────────────
 * Service registry
 * ────────────────────────────────────────────── */

static saar_service_entry_t g_services[SAAR_MAX_SERVICES];
static int                  g_service_count = 0;
static CRITICAL_SECTION     g_service_lock;
static int                  g_binder_initialized = 0;

/* Binder protocol version (reported to ART) */
#define SAAR_BINDER_PROTOCOL_VERSION 8

/* ──────────────────────────────────────────────
 * Initialization
 * ────────────────────────────────────────────── */

SAAR_API int saar_binder_init(void) {
    if (g_binder_initialized) return 0;
    
    InitializeCriticalSection(&g_service_lock);
    memset(g_services, 0, sizeof(g_services));
    g_service_count = 0;
    g_binder_initialized = 1;
    
    printf("[SAAR] Binder subsystem initialized (service registry mode).\n");
    return 0;
}

SAAR_API void saar_binder_shutdown(void) {
    if (!g_binder_initialized) return;
    
    EnterCriticalSection(&g_service_lock);
    memset(g_services, 0, sizeof(g_services));
    g_service_count = 0;
    LeaveCriticalSection(&g_service_lock);
    
    DeleteCriticalSection(&g_service_lock);
    g_binder_initialized = 0;
    
    printf("[SAAR] Binder subsystem shut down.\n");
}

/* ──────────────────────────────────────────────
 * /dev/binder emulation
 * ────────────────────────────────────────────── */

SAAR_API int saar_binder_open(void) {
    /* Opening /dev/binder — allocate an FD */
    HANDLE dummy = CreateEventW(NULL, TRUE, FALSE, NULL);
    saar_fd_t fd = saar_fd_alloc(SAAR_FD_TYPE_BINDER, dummy);
    if (fd < 0) return -1;
    
    printf("[SAAR] Binder device opened (fd=%d)\n", fd);
    return fd;
}

SAAR_API int saar_binder_ioctl(int fd, unsigned long request, void* arg) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_BINDER) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    /* Handle binder ioctl commands */
    unsigned long base_request = request & 0xFF;
    
    switch (base_request) {
        case 9: /* BINDER_VERSION */
            if (arg) {
                /* Return our binder version */
                int32_t* version = (int32_t*)arg;
                *version = SAAR_BINDER_PROTOCOL_VERSION;
            }
            return 0;
            
        case 5: /* SET_MAX_THREADS */
            /* Accept but ignore */
            return 0;
            
        case 1: /* WRITE_READ — main transaction dispatch */
            /* In a full implementation, this would parse binder
             * transaction data and route to the appropriate service.
             * For now, we handle this by letting the Android Framework
             * shim call saar_service_call() directly instead.
             */
            return 0;
            
        default:
            fprintf(stderr, "[SAAR] Unknown binder ioctl: 0x%lx\n", request);
            return 0;
    }
}

/* ──────────────────────────────────────────────
 * Service registration (called by services-bridge at startup)
 * ────────────────────────────────────────────── */

SAAR_API int saar_service_register(int id, const char* name,
                                    saar_service_handler_t handler) {
    EnterCriticalSection(&g_service_lock);
    
    /* Check for duplicate */
    for (int i = 0; i < g_service_count; i++) {
        if (g_services[i].id == id) {
            g_services[i].handler = handler;
            g_services[i].active = 1;
            strncpy(g_services[i].name, name, SAAR_SERVICE_MAX_NAME - 1);
            LeaveCriticalSection(&g_service_lock);
            printf("[SAAR] Service updated: %s (id=%d)\n", name, id);
            return 0;
        }
    }
    
    /* Add new service */
    if (g_service_count >= SAAR_MAX_SERVICES) {
        LeaveCriticalSection(&g_service_lock);
        fprintf(stderr, "[SAAR] Service registry full!\n");
        return -1;
    }
    
    g_services[g_service_count].id = id;
    g_services[g_service_count].handler = handler;
    g_services[g_service_count].active = 1;
    strncpy(g_services[g_service_count].name, name, SAAR_SERVICE_MAX_NAME - 1);
    g_service_count++;
    
    LeaveCriticalSection(&g_service_lock);
    printf("[SAAR] Service registered: %s (id=%d)\n", name, id);
    return 0;
}

SAAR_API int saar_service_unregister(int id) {
    EnterCriticalSection(&g_service_lock);
    
    for (int i = 0; i < g_service_count; i++) {
        if (g_services[i].id == id) {
            g_services[i].active = 0;
            g_services[i].handler = NULL;
            LeaveCriticalSection(&g_service_lock);
            return 0;
        }
    }
    
    LeaveCriticalSection(&g_service_lock);
    return -1;
}

/* ──────────────────────────────────────────────
 * Service call (used by Android Framework shim classes)
 * ────────────────────────────────────────────── */

SAAR_API int saar_service_call(int service_id, int transaction_code,
                                const void* data, size_t data_len,
                                void* reply, size_t reply_max, size_t* reply_len) {
    EnterCriticalSection(&g_service_lock);
    
    for (int i = 0; i < g_service_count; i++) {
        if (g_services[i].id == service_id && g_services[i].active) {
            saar_service_handler_t handler = g_services[i].handler;
            LeaveCriticalSection(&g_service_lock);
            
            if (handler) {
                return handler(service_id, transaction_code,
                             data, data_len, reply, reply_len);
            }
            return -1;
        }
    }
    
    LeaveCriticalSection(&g_service_lock);
    
    /* Service not found — log warning but don't crash */
    fprintf(stderr, "[SAAR] Service call to unregistered service (id=%d, txn=%d)\n",
            service_id, transaction_code);
    
    /* Provide default response */
    if (reply && reply_len) {
        *reply_len = 0;
    }
    return 0; /* Return success with empty reply (graceful degradation) */
}

SAAR_API int saar_service_lookup(const char* name) {
    EnterCriticalSection(&g_service_lock);
    
    for (int i = 0; i < g_service_count; i++) {
        if (g_services[i].active && strcmp(g_services[i].name, name) == 0) {
            int id = g_services[i].id;
            LeaveCriticalSection(&g_service_lock);
            return id;
        }
    }
    
    LeaveCriticalSection(&g_service_lock);
    return -1;
}
