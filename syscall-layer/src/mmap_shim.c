/*
 * SAAR — Memory Mapping Shim Implementation
 *
 * Maps Linux memory management to Windows:
 *   mmap      → VirtualAlloc / CreateFileMapping + MapViewOfFile
 *   munmap    → VirtualFree / UnmapViewOfFile
 *   mprotect  → VirtualProtect  
 */

#include "saar/mmap_shim.h"
#include <stdio.h>

/* ──────────────────────────────────────────────
 * Protection flag conversion
 * ────────────────────────────────────────────── */

DWORD saar_prot_to_win32(int prot) {
    if (prot == SAAR_PROT_NONE) return PAGE_NOACCESS;
    
    int has_read  = prot & SAAR_PROT_READ;
    int has_write = prot & SAAR_PROT_WRITE;
    int has_exec  = prot & SAAR_PROT_EXEC;
    
    if (has_exec && has_write) return PAGE_EXECUTE_READWRITE;
    if (has_exec && has_read)  return PAGE_EXECUTE_READ;
    if (has_exec)              return PAGE_EXECUTE;
    if (has_write)             return PAGE_READWRITE;
    if (has_read)              return PAGE_READONLY;
    
    return PAGE_NOACCESS;
}

/* Track mapped regions for munmap */
#define MAX_MAPPED_REGIONS 8192

typedef struct {
    void*  addr;
    size_t length;
    int    is_file_mapping;
    HANDLE file_mapping_handle;
} saar_mapped_region_t;

static saar_mapped_region_t g_mapped_regions[MAX_MAPPED_REGIONS];
static CRITICAL_SECTION g_mmap_lock;
static int g_mmap_initialized = 0;

static void saar_mmap_init_if_needed(void) {
    if (!g_mmap_initialized) {
        InitializeCriticalSection(&g_mmap_lock);
        memset(g_mapped_regions, 0, sizeof(g_mapped_regions));
        g_mmap_initialized = 1;
    }
}

static void saar_mmap_track(void* addr, size_t length, int is_file, HANDLE fmh) {
    saar_mmap_init_if_needed();
    EnterCriticalSection(&g_mmap_lock);
    for (int i = 0; i < MAX_MAPPED_REGIONS; i++) {
        if (g_mapped_regions[i].addr == NULL) {
            g_mapped_regions[i].addr = addr;
            g_mapped_regions[i].length = length;
            g_mapped_regions[i].is_file_mapping = is_file;
            g_mapped_regions[i].file_mapping_handle = fmh;
            break;
        }
    }
    LeaveCriticalSection(&g_mmap_lock);
}

static saar_mapped_region_t* saar_mmap_find(void* addr) {
    for (int i = 0; i < MAX_MAPPED_REGIONS; i++) {
        if (g_mapped_regions[i].addr == addr) {
            return &g_mapped_regions[i];
        }
    }
    return NULL;
}

/* ──────────────────────────────────────────────
 * mmap implementation
 * ────────────────────────────────────────────── */

SAAR_API void* saar_mmap(void* addr, size_t length, int prot, int flags,
                          int fd, saar_off_t offset) {
    saar_mmap_init_if_needed();
    
    if (length == 0) {
        saar_errno = SAAR_EINVAL;
        return SAAR_MAP_FAILED;
    }
    
    /* Anonymous mapping → VirtualAlloc */
    if (flags & SAAR_MAP_ANONYMOUS) {
        DWORD win_prot = saar_prot_to_win32(prot);
        DWORD alloc_type = MEM_COMMIT | MEM_RESERVE;
        
        void* result = VirtualAlloc(
            (flags & SAAR_MAP_FIXED) ? addr : NULL,
            length,
            alloc_type,
            win_prot
        );
        
        if (!result) {
            saar_errno = saar_win_error_to_errno(GetLastError());
            return SAAR_MAP_FAILED;
        }
        
        saar_mmap_track(result, length, 0, NULL);
        return result;
    }
    
    /* File-backed mapping → CreateFileMapping + MapViewOfFile */
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->handle == INVALID_HANDLE_VALUE) {
        saar_errno = SAAR_EBADF;
        return SAAR_MAP_FAILED;
    }
    
    DWORD protect = 0;
    DWORD access = 0;
    
    if (prot & SAAR_PROT_WRITE) {
        if (flags & SAAR_MAP_PRIVATE) {
            protect = PAGE_WRITECOPY;
            access = FILE_MAP_COPY;
        } else {
            protect = PAGE_READWRITE;
            access = FILE_MAP_WRITE;
        }
    } else if (prot & SAAR_PROT_READ) {
        protect = PAGE_READONLY;
        access = FILE_MAP_READ;
    }
    
    if (prot & SAAR_PROT_EXEC) {
        protect = PAGE_EXECUTE_READ;
        access |= FILE_MAP_EXECUTE;
    }
    
    /* Get file size for mapping */
    LARGE_INTEGER file_size;
    if (!GetFileSizeEx(entry->handle, &file_size)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return SAAR_MAP_FAILED;
    }
    
    HANDLE file_mapping = CreateFileMappingW(
        entry->handle,
        NULL,
        protect,
        0, 0,  /* Map entire file */
        NULL
    );
    
    if (!file_mapping) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return SAAR_MAP_FAILED;
    }
    
    DWORD offset_high = (DWORD)(offset >> 32);
    DWORD offset_low  = (DWORD)(offset & 0xFFFFFFFF);
    
    void* result = MapViewOfFile(
        file_mapping,
        access,
        offset_high,
        offset_low,
        length
    );
    
    if (!result) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        CloseHandle(file_mapping);
        return SAAR_MAP_FAILED;
    }
    
    saar_mmap_track(result, length, 1, file_mapping);
    return result;
}

SAAR_API int saar_munmap(void* addr, size_t length) {
    (void)length;
    if (!addr) {
        saar_errno = SAAR_EINVAL;
        return -1;
    }
    
    saar_mmap_init_if_needed();
    EnterCriticalSection(&g_mmap_lock);
    
    saar_mapped_region_t* region = saar_mmap_find(addr);
    if (region) {
        if (region->is_file_mapping) {
            UnmapViewOfFile(addr);
            if (region->file_mapping_handle) {
                CloseHandle(region->file_mapping_handle);
            }
        } else {
            VirtualFree(addr, 0, MEM_RELEASE);
        }
        memset(region, 0, sizeof(*region));
        LeaveCriticalSection(&g_mmap_lock);
        return 0;
    }
    
    LeaveCriticalSection(&g_mmap_lock);
    
    /* Try both methods as fallback */
    if (!VirtualFree(addr, 0, MEM_RELEASE)) {
        UnmapViewOfFile(addr);
    }
    return 0;
}

SAAR_API int saar_mprotect(void* addr, size_t length, int prot) {
    DWORD win_prot = saar_prot_to_win32(prot);
    DWORD old_prot;
    
    if (!VirtualProtect(addr, length, win_prot, &old_prot)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    return 0;
}

SAAR_API int saar_msync(void* addr, size_t length, int flags) {
    (void)flags;
    if (FlushViewOfFile(addr, length)) {
        return 0;
    }
    saar_errno = saar_win_error_to_errno(GetLastError());
    return -1;
}

SAAR_API int saar_madvise(void* addr, size_t length, int advice) {
    /* madvise is advisory — most hints are no-ops on Windows */
    if (advice == SAAR_MADV_DONTNEED) {
        /* Hint to OS: decommit and recommit to zero pages */
        VirtualAlloc(addr, length, MEM_RESET, PAGE_READWRITE);
    }
    return 0;
}
