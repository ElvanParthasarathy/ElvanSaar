/*
 * SAAR — epoll Shim (epoll → I/O Completion Ports)
 */

#ifndef SAAR_EPOLL_SHIM_H
#define SAAR_EPOLL_SHIM_H

#include "saar/types.h"

/* epoll events */
#define SAAR_EPOLLIN     0x001
#define SAAR_EPOLLPRI    0x002
#define SAAR_EPOLLOUT    0x004
#define SAAR_EPOLLERR    0x008
#define SAAR_EPOLLHUP    0x010
#define SAAR_EPOLLRDHUP  0x2000
#define SAAR_EPOLLET     (1U << 31)
#define SAAR_EPOLLONESHOT (1 << 30)

/* epoll operations */
#define SAAR_EPOLL_CTL_ADD 1
#define SAAR_EPOLL_CTL_DEL 2
#define SAAR_EPOLL_CTL_MOD 3

/* epoll_create flags */
#define SAAR_EPOLL_CLOEXEC 0x80000

typedef union saar_epoll_data {
    void*    ptr;
    int      fd;
    uint32_t u32;
    uint64_t u64;
} saar_epoll_data_t;

typedef struct saar_epoll_event {
    uint32_t          events;
    saar_epoll_data_t data;
} saar_epoll_event_t;

/* Internal state for an epoll instance */
#define SAAR_EPOLL_MAX_ENTRIES 256

typedef struct saar_epoll_entry {
    int                  fd;
    uint32_t             events;
    saar_epoll_data_t    data;
    int                  active;
} saar_epoll_entry_t;

typedef struct saar_epoll_instance {
    saar_epoll_entry_t   entries[SAAR_EPOLL_MAX_ENTRIES];
    int                  count;
    CRITICAL_SECTION     lock;
    HANDLE               wakeup_event;  /* For epoll_wait signaling */
} saar_epoll_instance_t;

SAAR_API int saar_epoll_create(int size);
SAAR_API int saar_epoll_create1(int flags);
SAAR_API int saar_epoll_ctl(int epfd, int op, int fd,
                             saar_epoll_event_t* event);
SAAR_API int saar_epoll_wait(int epfd, saar_epoll_event_t* events,
                              int maxevents, int timeout);

/* eventfd support (used heavily by ART) */
SAAR_API int saar_eventfd(unsigned int initval, int flags);
SAAR_API int saar_eventfd_read(int fd, uint64_t* value);
SAAR_API int saar_eventfd_write(int fd, uint64_t value);

#endif /* SAAR_EPOLL_SHIM_H */
