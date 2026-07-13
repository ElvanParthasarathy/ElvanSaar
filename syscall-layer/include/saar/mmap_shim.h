/*
 * SAAR — Memory Mapping Shim (mmap/munmap/mprotect → VirtualAlloc/Free/Protect)
 */

#ifndef SAAR_MMAP_SHIM_H
#define SAAR_MMAP_SHIM_H

#include "saar/types.h"

/* mmap protection flags */
#define SAAR_PROT_NONE   0x0
#define SAAR_PROT_READ   0x1
#define SAAR_PROT_WRITE  0x2
#define SAAR_PROT_EXEC   0x4

/* mmap flags */
#define SAAR_MAP_SHARED    0x01
#define SAAR_MAP_PRIVATE   0x02
#define SAAR_MAP_FIXED     0x10
#define SAAR_MAP_ANONYMOUS 0x20
#define SAAR_MAP_ANON      SAAR_MAP_ANONYMOUS
#define SAAR_MAP_NORESERVE 0x4000

#define SAAR_MAP_FAILED ((void*)-1)

/* msync flags */
#define SAAR_MS_ASYNC      0x1
#define SAAR_MS_SYNC       0x4
#define SAAR_MS_INVALIDATE 0x2

/* madvise advice values */
#define SAAR_MADV_NORMAL     0
#define SAAR_MADV_RANDOM     1
#define SAAR_MADV_SEQUENTIAL 2
#define SAAR_MADV_WILLNEED   3
#define SAAR_MADV_DONTNEED   4
#define SAAR_MADV_FREE       8

SAAR_API void* saar_mmap(void* addr, size_t length, int prot, int flags,
                          int fd, saar_off_t offset);
SAAR_API int   saar_munmap(void* addr, size_t length);
SAAR_API int   saar_mprotect(void* addr, size_t length, int prot);
SAAR_API int   saar_msync(void* addr, size_t length, int flags);
SAAR_API int   saar_madvise(void* addr, size_t length, int advice);

/* Internal: Convert Linux protection flags to Windows constants */
DWORD saar_prot_to_win32(int prot);

#endif /* SAAR_MMAP_SHIM_H */
