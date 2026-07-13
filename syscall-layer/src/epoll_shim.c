/*
 * SAAR — epoll Shim Implementation
 *
 * Maps Linux epoll to Windows event-based polling.
 * Uses a simplified poll-based approach since IOCP has different semantics.
 *
 *   epoll_create  → allocate epoll instance tracked in FD table
 *   epoll_ctl     → add/modify/remove watched FDs
 *   epoll_wait    → WaitForMultipleObjects or WSAPoll on watched FDs
 *   eventfd       → Windows manual-reset events
 */

#include "saar/epoll_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>

/* ──────────────────────────────────────────────
 * epoll instance management
 * ────────────────────────────────────────────── */

#define MAX_EPOLL_INSTANCES 128
static saar_epoll_instance_t* g_epoll_instances[MAX_EPOLL_INSTANCES];
static CRITICAL_SECTION g_epoll_global_lock;
static int g_epoll_initialized = 0;

static void saar_epoll_init_if_needed(void) {
    if (!g_epoll_initialized) {
        InitializeCriticalSection(&g_epoll_global_lock);
        memset(g_epoll_instances, 0, sizeof(g_epoll_instances));
        g_epoll_initialized = 1;
    }
}

static int saar_epoll_alloc_instance(void) {
    saar_epoll_init_if_needed();
    EnterCriticalSection(&g_epoll_global_lock);
    for (int i = 0; i < MAX_EPOLL_INSTANCES; i++) {
        if (g_epoll_instances[i] == NULL) {
            g_epoll_instances[i] = (saar_epoll_instance_t*)
                calloc(1, sizeof(saar_epoll_instance_t));
            if (!g_epoll_instances[i]) {
                LeaveCriticalSection(&g_epoll_global_lock);
                return -1;
            }
            InitializeCriticalSection(&g_epoll_instances[i]->lock);
            g_epoll_instances[i]->wakeup_event = CreateEventW(NULL, FALSE, FALSE, NULL);
            g_epoll_instances[i]->count = 0;
            LeaveCriticalSection(&g_epoll_global_lock);
            return i;
        }
    }
    LeaveCriticalSection(&g_epoll_global_lock);
    return -1;
}

static saar_epoll_instance_t* saar_epoll_get_instance(int epfd) {
    saar_fd_entry_t* entry = saar_fd_get(epfd);
    if (!entry || entry->type != SAAR_FD_TYPE_EPOLL) return NULL;
    
    int idx = (int)(intptr_t)entry->user_data;
    if (idx < 0 || idx >= MAX_EPOLL_INSTANCES) return NULL;
    return g_epoll_instances[idx];
}

/* ──────────────────────────────────────────────
 * epoll API
 * ────────────────────────────────────────────── */

SAAR_API int saar_epoll_create(int size) {
    (void)size;
    return saar_epoll_create1(0);
}

SAAR_API int saar_epoll_create1(int flags) {
    (void)flags;
    
    int inst_idx = saar_epoll_alloc_instance();
    if (inst_idx < 0) {
        saar_errno = SAAR_ENOMEM;
        return -1;
    }
    
    /* Allocate an FD for this epoll instance */
    saar_fd_t fd = saar_fd_alloc(SAAR_FD_TYPE_EPOLL, INVALID_HANDLE_VALUE);
    if (fd < 0) return -1;
    
    saar_fd_entry_t* entry = saar_fd_get(fd);
    entry->user_data = (void*)(intptr_t)inst_idx;
    
    return fd;
}

SAAR_API int saar_epoll_ctl(int epfd, int op, int fd,
                             saar_epoll_event_t* event) {
    saar_epoll_instance_t* inst = saar_epoll_get_instance(epfd);
    if (!inst) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    EnterCriticalSection(&inst->lock);
    
    switch (op) {
        case SAAR_EPOLL_CTL_ADD: {
            if (inst->count >= SAAR_EPOLL_MAX_ENTRIES) {
                LeaveCriticalSection(&inst->lock);
                saar_errno = SAAR_ENOMEM;
                return -1;
            }
            /* Check for duplicate */
            for (int i = 0; i < SAAR_EPOLL_MAX_ENTRIES; i++) {
                if (inst->entries[i].active && inst->entries[i].fd == fd) {
                    LeaveCriticalSection(&inst->lock);
                    saar_errno = SAAR_EEXIST;
                    return -1;
                }
            }
            /* Find empty slot */
            for (int i = 0; i < SAAR_EPOLL_MAX_ENTRIES; i++) {
                if (!inst->entries[i].active) {
                    inst->entries[i].fd = fd;
                    inst->entries[i].events = event->events;
                    inst->entries[i].data = event->data;
                    inst->entries[i].active = 1;
                    inst->count++;
                    break;
                }
            }
            break;
        }
        case SAAR_EPOLL_CTL_MOD: {
            int found = 0;
            for (int i = 0; i < SAAR_EPOLL_MAX_ENTRIES; i++) {
                if (inst->entries[i].active && inst->entries[i].fd == fd) {
                    inst->entries[i].events = event->events;
                    inst->entries[i].data = event->data;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                LeaveCriticalSection(&inst->lock);
                saar_errno = SAAR_ENOENT;
                return -1;
            }
            break;
        }
        case SAAR_EPOLL_CTL_DEL: {
            int found = 0;
            for (int i = 0; i < SAAR_EPOLL_MAX_ENTRIES; i++) {
                if (inst->entries[i].active && inst->entries[i].fd == fd) {
                    inst->entries[i].active = 0;
                    inst->count--;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                LeaveCriticalSection(&inst->lock);
                saar_errno = SAAR_ENOENT;
                return -1;
            }
            break;
        }
        default:
            LeaveCriticalSection(&inst->lock);
            saar_errno = SAAR_EINVAL;
            return -1;
    }
    
    LeaveCriticalSection(&inst->lock);
    return 0;
}

SAAR_API int saar_epoll_wait(int epfd, saar_epoll_event_t* events,
                              int maxevents, int timeout) {
    saar_epoll_instance_t* inst = saar_epoll_get_instance(epfd);
    if (!inst || !events || maxevents <= 0) {
        saar_errno = SAAR_EINVAL;
        return -1;
    }
    
    /*
     * Polling strategy:
     * - For socket FDs: use WSAPoll
     * - For event FDs: use WaitForMultipleObjects
     * - For mixed: poll in a loop with small sleep
     *
     * This is a simplified implementation. A production version
     * would use IOCP for true async I/O.
     */
    
    DWORD start_tick = GetTickCount();
    DWORD deadline = (timeout < 0) ? INFINITE : (start_tick + (DWORD)timeout);
    int ready_count = 0;
    
    do {
        EnterCriticalSection(&inst->lock);
        
        for (int i = 0; i < SAAR_EPOLL_MAX_ENTRIES && ready_count < maxevents; i++) {
            if (!inst->entries[i].active) continue;
            
            saar_fd_entry_t* fd_entry = saar_fd_get(inst->entries[i].fd);
            if (!fd_entry) continue;
            
            uint32_t revents = 0;
            
            if (fd_entry->type == SAAR_FD_TYPE_SOCKET) {
                /* Poll socket readiness */
                WSAPOLLFD pfd;
                pfd.fd = fd_entry->socket;
                pfd.events = 0;
                if (inst->entries[i].events & SAAR_EPOLLIN)  pfd.events |= POLLIN;
                if (inst->entries[i].events & SAAR_EPOLLOUT) pfd.events |= POLLOUT;
                pfd.revents = 0;
                
                int poll_ret = WSAPoll(&pfd, 1, 0);
                if (poll_ret > 0) {
                    if (pfd.revents & POLLIN)   revents |= SAAR_EPOLLIN;
                    if (pfd.revents & POLLOUT)  revents |= SAAR_EPOLLOUT;
                    if (pfd.revents & POLLERR)  revents |= SAAR_EPOLLERR;
                    if (pfd.revents & POLLHUP)  revents |= SAAR_EPOLLHUP;
                }
            }
            else if (fd_entry->type == SAAR_FD_TYPE_EVENT) {
                /* Check if event is signaled */
                DWORD wait = WaitForSingleObject(fd_entry->handle, 0);
                if (wait == WAIT_OBJECT_0) {
                    revents = SAAR_EPOLLIN;
                }
            }
            else if (fd_entry->type == SAAR_FD_TYPE_PIPE) {
                /* Check pipe for data */
                DWORD available = 0;
                if (PeekNamedPipe(fd_entry->handle, NULL, 0, NULL, &available, NULL)) {
                    if (available > 0 && (inst->entries[i].events & SAAR_EPOLLIN)) {
                        revents = SAAR_EPOLLIN;
                    }
                }
                /* Pipes are always writable (simplification) */
                if (inst->entries[i].events & SAAR_EPOLLOUT) {
                    revents |= SAAR_EPOLLOUT;
                }
            }
            
            if (revents) {
                events[ready_count].events = revents;
                events[ready_count].data = inst->entries[i].data;
                ready_count++;
            }
        }
        
        LeaveCriticalSection(&inst->lock);
        
        if (ready_count > 0 || timeout == 0) break;
        
        /* Wait a bit before polling again */
        DWORD now = GetTickCount();
        if (timeout > 0 && now >= deadline) break;
        
        DWORD sleep_ms = 1; /* 1ms poll interval */
        if (timeout > 0) {
            DWORD remaining = deadline - now;
            if (sleep_ms > remaining) sleep_ms = remaining;
        }
        
        /* Also wait on the wakeup event for early notification */
        WaitForSingleObject(inst->wakeup_event, sleep_ms);
        
    } while (timeout != 0);
    
    return ready_count;
}

/* ──────────────────────────────────────────────
 * eventfd (used by ART's thread synchronization)
 * ────────────────────────────────────────────── */

typedef struct {
    HANDLE   event;
    volatile LONG64 counter;
    CRITICAL_SECTION lock;
} saar_eventfd_data_t;

SAAR_API int saar_eventfd(unsigned int initval, int flags) {
    (void)flags;
    
    saar_eventfd_data_t* efd = (saar_eventfd_data_t*)calloc(1, sizeof(saar_eventfd_data_t));
    if (!efd) {
        saar_errno = SAAR_ENOMEM;
        return -1;
    }
    
    efd->event = CreateEventW(NULL, TRUE, initval > 0, NULL);
    if (!efd->event) {
        free(efd);
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    
    efd->counter = initval;
    InitializeCriticalSection(&efd->lock);
    
    saar_fd_t fd = saar_fd_alloc(SAAR_FD_TYPE_EVENT, efd->event);
    if (fd < 0) {
        CloseHandle(efd->event);
        free(efd);
        return -1;
    }
    
    saar_fd_entry_t* entry = saar_fd_get(fd);
    entry->user_data = efd;
    
    return fd;
}

SAAR_API int saar_eventfd_read(int fd, uint64_t* value) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_EVENT) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    saar_eventfd_data_t* efd = (saar_eventfd_data_t*)entry->user_data;
    
    /* Wait for counter > 0 */
    while (1) {
        EnterCriticalSection(&efd->lock);
        if (efd->counter > 0) {
            *value = (uint64_t)efd->counter;
            efd->counter = 0;
            ResetEvent(efd->event);
            LeaveCriticalSection(&efd->lock);
            return 0;
        }
        LeaveCriticalSection(&efd->lock);
        WaitForSingleObject(efd->event, 100);
    }
}

SAAR_API int saar_eventfd_write(int fd, uint64_t value) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_EVENT) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    saar_eventfd_data_t* efd = (saar_eventfd_data_t*)entry->user_data;
    
    EnterCriticalSection(&efd->lock);
    efd->counter += (LONG64)value;
    SetEvent(efd->event);
    LeaveCriticalSection(&efd->lock);
    
    return 0;
}
