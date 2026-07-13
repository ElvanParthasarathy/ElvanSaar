/*
 * SAAR — Filesystem Shim Implementation
 *
 * Translates Android/Linux file paths and operations to Windows NTFS:
 *   /data/data/<pkg>/  → %LOCALAPPDATA%/SAAR/Profiles/<account>/data/
 *   /sdcard/           → %LOCALAPPDATA%/SAAR/sdcard/
 *   /system/           → <install_dir>/android-system/
 *   /proc/self/*       → Synthesized responses
 *   /dev/null          → NUL
 *   /dev/urandom       → BCryptGenRandom
 */

#include "saar/filesystem_shim.h"
#include "saar/bionic_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ──────────────────────────────────────────────
 * Path roots (configured at startup)
 * ────────────────────────────────────────────── */

static char g_data_root[MAX_PATH]   = {0};  /* Maps /data */
static char g_sdcard_root[MAX_PATH] = {0};  /* Maps /sdcard */
static char g_system_root[MAX_PATH] = {0};  /* Maps /system */

static wchar_t g_data_root_w[MAX_PATH]   = {0};
static wchar_t g_sdcard_root_w[MAX_PATH] = {0};
static wchar_t g_system_root_w[MAX_PATH] = {0};

static void ensure_default_roots(void) {
    if (g_data_root[0] == '\0') {
        char* localappdata = getenv("LOCALAPPDATA");
        if (localappdata) {
            snprintf(g_data_root, MAX_PATH, "%s\\SAAR\\data", localappdata);
            snprintf(g_sdcard_root, MAX_PATH, "%s\\SAAR\\sdcard", localappdata);
            snprintf(g_system_root, MAX_PATH, "%s\\SAAR\\system", localappdata);
        }
        MultiByteToWideChar(CP_UTF8, 0, g_data_root, -1, g_data_root_w, MAX_PATH);
        MultiByteToWideChar(CP_UTF8, 0, g_sdcard_root, -1, g_sdcard_root_w, MAX_PATH);
        MultiByteToWideChar(CP_UTF8, 0, g_system_root, -1, g_system_root_w, MAX_PATH);
    }
}

SAAR_API void saar_fs_set_data_root(const char* path) {
    strncpy(g_data_root, path, MAX_PATH - 1);
    MultiByteToWideChar(CP_UTF8, 0, g_data_root, -1, g_data_root_w, MAX_PATH);
}

SAAR_API void saar_fs_set_sdcard_root(const char* path) {
    strncpy(g_sdcard_root, path, MAX_PATH - 1);
    MultiByteToWideChar(CP_UTF8, 0, g_sdcard_root, -1, g_sdcard_root_w, MAX_PATH);
}

SAAR_API void saar_fs_set_system_root(const char* path) {
    strncpy(g_system_root, path, MAX_PATH - 1);
    MultiByteToWideChar(CP_UTF8, 0, g_system_root, -1, g_system_root_w, MAX_PATH);
}

/* ──────────────────────────────────────────────
 * Path translation: Linux → Windows
 * ────────────────────────────────────────────── */

SAAR_API int saar_path_translate(const char* linux_path, wchar_t* win_path, size_t win_path_len) {
    ensure_default_roots();
    
    if (!linux_path || !win_path || win_path_len == 0) return -1;
    
    char translated[MAX_PATH * 2] = {0};
    
    /* Special device files */
    if (strcmp(linux_path, "/dev/null") == 0) {
        wcscpy_s(win_path, win_path_len, L"NUL");
        return 0;
    }
    if (strcmp(linux_path, "/dev/urandom") == 0 ||
        strcmp(linux_path, "/dev/random") == 0) {
        /* Handle in read() by generating random data */
        wcscpy_s(win_path, win_path_len, L"\\\\.\\SAAR_URANDOM");
        return 0;
    }
    if (strncmp(linux_path, "/dev/", 5) == 0) {
        /* Other /dev/ paths → NUL (stub) */
        wcscpy_s(win_path, win_path_len, L"NUL");
        return 0;
    }
    
    /* /proc filesystem → synthesized */
    if (strncmp(linux_path, "/proc/", 6) == 0) {
        wcscpy_s(win_path, win_path_len, L"\\\\.\\SAAR_PROC");
        return 1; /* Return 1 to indicate /proc path */
    }
    
    /* /data → data root */
    if (strncmp(linux_path, "/data/", 6) == 0) {
        snprintf(translated, sizeof(translated), "%s\\%s", g_data_root, linux_path + 6);
    }
    /* /sdcard or /storage/emulated/0 → sdcard root */
    else if (strncmp(linux_path, "/sdcard/", 8) == 0) {
        snprintf(translated, sizeof(translated), "%s\\%s", g_sdcard_root, linux_path + 8);
    }
    else if (strncmp(linux_path, "/storage/emulated/0/", 20) == 0) {
        snprintf(translated, sizeof(translated), "%s\\%s", g_sdcard_root, linux_path + 20);
    }
    /* /system → system root */
    else if (strncmp(linux_path, "/system/", 8) == 0) {
        snprintf(translated, sizeof(translated), "%s\\%s", g_system_root, linux_path + 8);
    }
    /* /tmp */
    else if (strncmp(linux_path, "/tmp/", 5) == 0) {
        char* temp = getenv("TEMP");
        snprintf(translated, sizeof(translated), "%s\\saar_%s",
                 temp ? temp : "C:\\Temp", linux_path + 5);
    }
    /* Absolute paths without known prefix → under data root */
    else if (linux_path[0] == '/') {
        snprintf(translated, sizeof(translated), "%s%s", g_data_root, linux_path);
    }
    /* Relative paths → keep as-is but convert separators */
    else {
        strncpy(translated, linux_path, sizeof(translated) - 1);
    }
    
    /* Convert forward slashes to backslashes */
    for (char* p = translated; *p; p++) {
        if (*p == '/') *p = '\\';
    }
    
    /* Remove double backslashes */
    char cleaned[MAX_PATH * 2];
    int j = 0;
    for (int i = 0; translated[i]; i++) {
        if (translated[i] == '\\' && translated[i+1] == '\\' && i > 0) continue;
        cleaned[j++] = translated[i];
    }
    cleaned[j] = '\0';
    
    MultiByteToWideChar(CP_UTF8, 0, cleaned, -1, win_path, (int)win_path_len);
    return 0;
}

/* ──────────────────────────────────────────────
 * /proc filesystem synthesis
 * ────────────────────────────────────────────── */

SAAR_API int saar_proc_read(const char* proc_path, char* buf, size_t buflen) {
    if (!proc_path || !buf || buflen == 0) return -1;
    
    /* /proc/self/cmdline */
    if (strcmp(proc_path, "/proc/self/cmdline") == 0) {
        strncpy(buf, "com.whatsapp\0", buflen);
        return (int)strlen("com.whatsapp") + 1;
    }
    /* /proc/self/status */
    if (strcmp(proc_path, "/proc/self/status") == 0) {
        int len = snprintf(buf, buflen,
            "Name:\tcom.whatsapp\n"
            "State:\tS (sleeping)\n"
            "Tgid:\t%d\n"
            "Pid:\t%d\n"
            "Uid:\t10000\t10000\t10000\t10000\n"
            "Gid:\t10000\t10000\t10000\t10000\n"
            "VmSize:\t  512000 kB\n"
            "VmRSS:\t   256000 kB\n"
            "Threads:\t32\n",
            (int)GetCurrentProcessId(), (int)GetCurrentProcessId());
        return len;
    }
    /* /proc/self/maps */
    if (strcmp(proc_path, "/proc/self/maps") == 0) {
        /* Return minimal map — ART uses this for stack unwinding */
        int len = snprintf(buf, buflen,
            "00400000-00500000 r-xp 00000000 00:00 0  [heap]\n"
            "7f000000-7f100000 rw-p 00000000 00:00 0  [stack]\n");
        return len;
    }
    /* /proc/cpuinfo */
    if (strcmp(proc_path, "/proc/cpuinfo") == 0) {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        int len = snprintf(buf, buflen,
            "processor\t: 0\n"
            "model name\t: SAAR Virtual CPU\n"
            "cpu cores\t: %d\n"
            "Features\t: aes neon sha1 sha2 crc32\n",
            (int)si.dwNumberOfProcessors);
        return len;
    }
    /* /proc/meminfo */
    if (strcmp(proc_path, "/proc/meminfo") == 0) {
        MEMORYSTATUSEX mem;
        mem.dwLength = sizeof(mem);
        GlobalMemoryStatusEx(&mem);
        int len = snprintf(buf, buflen,
            "MemTotal:    %llu kB\n"
            "MemFree:     %llu kB\n"
            "MemAvailable:%llu kB\n",
            mem.ullTotalPhys / 1024,
            mem.ullAvailPhys / 1024,
            mem.ullAvailPhys / 1024);
        return len;
    }
    /* /proc/version */
    if (strcmp(proc_path, "/proc/version") == 0) {
        int len = snprintf(buf, buflen,
            "Linux version 6.1.0-saar (saar@saar) (gcc 13.2.0) #1 SMP PREEMPT_DYNAMIC\n");
        return len;
    }
    
    /* Unknown /proc path */
    buf[0] = '\0';
    return 0;
}

/* ──────────────────────────────────────────────
 * Recursive directory creation helper
 * ────────────────────────────────────────────── */

static int ensure_directory_exists(const wchar_t* path) {
    wchar_t tmp[MAX_PATH];
    wcscpy_s(tmp, MAX_PATH, path);
    
    for (wchar_t* p = tmp + 3; *p; p++) { /* Skip drive letter (C:\) */
        if (*p == L'\\') {
            *p = L'\0';
            CreateDirectoryW(tmp, NULL);
            *p = L'\\';
        }
    }
    CreateDirectoryW(tmp, NULL);
    return 0;
}

/* ──────────────────────────────────────────────
 * File operations
 * ────────────────────────────────────────────── */

SAAR_API int saar_open(const char* pathname, int flags, saar_mode_t mode) {
    (void)mode;
    
    wchar_t win_path[MAX_PATH];
    int translate_result = saar_path_translate(pathname, win_path, MAX_PATH);
    
    /* Handle /proc paths */
    if (translate_result == 1) {
        /* Create a synthetic FD for /proc reads */
        HANDLE dummy = CreateEventW(NULL, TRUE, FALSE, NULL);
        saar_fd_t fd = saar_fd_alloc(SAAR_FD_TYPE_FILE, dummy);
        if (fd >= 0) {
            saar_fd_entry_t* entry = saar_fd_get(fd);
            /* Store the proc path for read() to use */
            entry->user_data = _strdup(pathname);
        }
        return fd;
    }
    
    /* Handle /dev/urandom */
    if (wcscmp(win_path, L"\\\\.\\SAAR_URANDOM") == 0) {
        HANDLE dummy = CreateEventW(NULL, TRUE, TRUE, NULL);
        saar_fd_t fd = saar_fd_alloc(SAAR_FD_TYPE_FILE, dummy);
        if (fd >= 0) {
            saar_fd_entry_t* entry = saar_fd_get(fd);
            entry->user_data = _strdup("/dev/urandom");
        }
        return fd;
    }
    
    /* Translate Linux open flags to Windows */
    DWORD access_mode = 0;
    DWORD share_mode = FILE_SHARE_READ | FILE_SHARE_WRITE;
    DWORD creation = 0;
    DWORD attrs = FILE_ATTRIBUTE_NORMAL;
    
    if ((flags & SAAR_O_RDWR) == SAAR_O_RDWR) {
        access_mode = GENERIC_READ | GENERIC_WRITE;
    } else if (flags & SAAR_O_WRONLY) {
        access_mode = GENERIC_WRITE;
    } else {
        access_mode = GENERIC_READ;
    }
    
    if (flags & SAAR_O_CREAT) {
        if (flags & SAAR_O_EXCL) {
            creation = CREATE_NEW;
        } else if (flags & SAAR_O_TRUNC) {
            creation = CREATE_ALWAYS;
        } else {
            creation = OPEN_ALWAYS;
        }
    } else if (flags & SAAR_O_TRUNC) {
        creation = TRUNCATE_EXISTING;
    } else {
        creation = OPEN_EXISTING;
    }
    
    if (flags & SAAR_O_DIRECTORY) {
        attrs |= FILE_FLAG_BACKUP_SEMANTICS;
    }
    
    /* Ensure parent directory exists for create */
    if (flags & SAAR_O_CREAT) {
        wchar_t dir[MAX_PATH];
        wcscpy_s(dir, MAX_PATH, win_path);
        /* Find last backslash */
        wchar_t* last_sep = wcsrchr(dir, L'\\');
        if (last_sep) {
            *last_sep = L'\0';
            ensure_directory_exists(dir);
        }
    }
    
    HANDLE handle = CreateFileW(
        win_path,
        access_mode,
        share_mode,
        NULL,
        creation,
        attrs,
        NULL
    );
    
    if (handle == INVALID_HANDLE_VALUE) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    
    /* Handle O_APPEND */
    if (flags & SAAR_O_APPEND) {
        SetFilePointer(handle, 0, NULL, FILE_END);
    }
    
    return saar_fd_alloc(SAAR_FD_TYPE_FILE, handle);
}

SAAR_API int saar_close(int fd) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    if (entry->type == SAAR_FD_TYPE_SOCKET) {
        closesocket(entry->socket);
    } else if (entry->handle != INVALID_HANDLE_VALUE) {
        CloseHandle(entry->handle);
    }
    
    if (entry->user_data) {
        free(entry->user_data);
    }
    
    return saar_fd_free(fd);
}

SAAR_API saar_ssize_t saar_read(int fd, void* buf, size_t count) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    /* Handle special FDs */
    if (entry->user_data) {
        const char* special = (const char*)entry->user_data;
        
        /* /dev/urandom → generate random bytes */
        if (strcmp(special, "/dev/urandom") == 0) {
            return saar_getrandom(buf, count, 0);
        }
        
        /* /proc/* → synthesize content */
        if (strncmp(special, "/proc/", 6) == 0) {
            return saar_proc_read(special, (char*)buf, count);
        }
    }
    
    if (entry->type == SAAR_FD_TYPE_SOCKET) {
        return saar_recv(fd, buf, count, 0);
    }
    
    DWORD bytes_read;
    if (!ReadFile(entry->handle, buf, (DWORD)count, &bytes_read, NULL)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    return (saar_ssize_t)bytes_read;
}

SAAR_API saar_ssize_t saar_write(int fd, const void* buf, size_t count) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    if (entry->type == SAAR_FD_TYPE_SOCKET) {
        return saar_send(fd, buf, count, 0);
    }
    
    DWORD bytes_written;
    if (!WriteFile(entry->handle, buf, (DWORD)count, &bytes_written, NULL)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    return (saar_ssize_t)bytes_written;
}

SAAR_API saar_off_t saar_lseek(int fd, saar_off_t offset, int whence) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_FILE) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    DWORD method;
    switch (whence) {
        case SAAR_SEEK_SET: method = FILE_BEGIN;   break;
        case SAAR_SEEK_CUR: method = FILE_CURRENT; break;
        case SAAR_SEEK_END: method = FILE_END;     break;
        default: saar_errno = SAAR_EINVAL; return -1;
    }
    
    LARGE_INTEGER dist, new_pos;
    dist.QuadPart = offset;
    if (!SetFilePointerEx(entry->handle, dist, &new_pos, method)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    return (saar_off_t)new_pos.QuadPart;
}

static void filetime_to_timespec(const FILETIME* ft, saar_timespec_t* ts) {
    ULARGE_INTEGER uli;
    uli.LowPart = ft->dwLowDateTime;
    uli.HighPart = ft->dwHighDateTime;
    uint64_t unix_100ns = uli.QuadPart - 116444736000000000ULL;
    ts->tv_sec = (int64_t)(unix_100ns / 10000000ULL);
    ts->tv_nsec = (int64_t)((unix_100ns % 10000000ULL) * 100);
}

SAAR_API int saar_fstat(int fd, saar_stat_t* statbuf) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_FILE) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    memset(statbuf, 0, sizeof(saar_stat_t));
    
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(entry->handle, &info)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    
    statbuf->st_ino = ((uint64_t)info.nFileIndexHigh << 32) | info.nFileIndexLow;
    statbuf->st_size = ((int64_t)info.nFileSizeHigh << 32) | info.nFileSizeLow;
    statbuf->st_nlink = info.nNumberOfLinks;
    statbuf->st_uid = 10000;
    statbuf->st_gid = 10000;
    statbuf->st_blksize = 4096;
    statbuf->st_blocks = (statbuf->st_size + 511) / 512;
    
    if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        statbuf->st_mode = SAAR_S_IFDIR | 0755;
    } else {
        statbuf->st_mode = SAAR_S_IFREG | 0644;
    }
    
    filetime_to_timespec(&info.ftLastAccessTime, &statbuf->st_atim);
    filetime_to_timespec(&info.ftLastWriteTime,  &statbuf->st_mtim);
    filetime_to_timespec(&info.ftCreationTime,   &statbuf->st_ctim);
    
    return 0;
}

SAAR_API int saar_stat_path(const char* pathname, saar_stat_t* statbuf) {
    int fd = saar_open(pathname, SAAR_O_RDONLY, 0);
    if (fd < 0) return -1;
    int ret = saar_fstat(fd, statbuf);
    saar_close(fd);
    return ret;
}

SAAR_API int saar_lstat(const char* pathname, saar_stat_t* statbuf) {
    return saar_stat_path(pathname, statbuf); /* No symlink distinction on Windows */
}

SAAR_API int saar_access(const char* pathname, int mode) {
    wchar_t win_path[MAX_PATH];
    saar_path_translate(pathname, win_path, MAX_PATH);
    
    DWORD attr = GetFileAttributesW(win_path);
    if (attr == INVALID_FILE_ATTRIBUTES) {
        saar_errno = SAAR_ENOENT;
        return -1;
    }
    
    if ((mode & SAAR_W_OK) && (attr & FILE_ATTRIBUTE_READONLY)) {
        saar_errno = SAAR_EACCES;
        return -1;
    }
    
    return 0;
}

SAAR_API int saar_unlink(const char* pathname) {
    wchar_t win_path[MAX_PATH];
    saar_path_translate(pathname, win_path, MAX_PATH);
    
    if (!DeleteFileW(win_path)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    return 0;
}

SAAR_API int saar_rename(const char* oldpath, const char* newpath) {
    wchar_t win_old[MAX_PATH], win_new[MAX_PATH];
    saar_path_translate(oldpath, win_old, MAX_PATH);
    saar_path_translate(newpath, win_new, MAX_PATH);
    
    if (!MoveFileExW(win_old, win_new, MOVEFILE_REPLACE_EXISTING)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    return 0;
}

SAAR_API int saar_mkdir(const char* pathname, saar_mode_t mode) {
    (void)mode;
    wchar_t win_path[MAX_PATH];
    saar_path_translate(pathname, win_path, MAX_PATH);
    
    if (!CreateDirectoryW(win_path, NULL)) {
        DWORD err = GetLastError();
        if (err == ERROR_ALREADY_EXISTS) return 0;
        saar_errno = saar_win_error_to_errno(err);
        return -1;
    }
    return 0;
}

SAAR_API int saar_rmdir(const char* pathname) {
    wchar_t win_path[MAX_PATH];
    saar_path_translate(pathname, win_path, MAX_PATH);
    
    if (!RemoveDirectoryW(win_path)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    return 0;
}

SAAR_API int saar_chmod(const char* pathname, saar_mode_t mode) {
    (void)pathname; (void)mode;
    return 0; /* No-op on Windows (no Unix permissions) */
}

SAAR_API int saar_ftruncate(int fd, saar_off_t length) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_FILE) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    LARGE_INTEGER dist;
    dist.QuadPart = length;
    SetFilePointerEx(entry->handle, dist, NULL, FILE_BEGIN);
    SetEndOfFile(entry->handle);
    return 0;
}

SAAR_API int saar_fsync(int fd) {
    saar_fd_entry_t* entry = saar_fd_get(fd);
    if (!entry || entry->type != SAAR_FD_TYPE_FILE) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    FlushFileBuffers(entry->handle);
    return 0;
}

SAAR_API int saar_fcntl(int fd, int cmd, ...) {
    (void)fd; (void)cmd;
    /* Minimal fcntl — most operations are no-ops for our use case */
    return 0;
}

SAAR_API int saar_dup(int oldfd) {
    saar_fd_entry_t* entry = saar_fd_get(oldfd);
    if (!entry) {
        saar_errno = SAAR_EBADF;
        return -1;
    }
    
    HANDLE new_handle;
    if (!DuplicateHandle(GetCurrentProcess(), entry->handle,
                         GetCurrentProcess(), &new_handle,
                         0, FALSE, DUPLICATE_SAME_ACCESS)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    
    return saar_fd_alloc(entry->type, new_handle);
}

SAAR_API int saar_dup2(int oldfd, int newfd) {
    (void)newfd;
    return saar_dup(oldfd); /* Simplified — doesn't force specific FD number */
}

SAAR_API int saar_pipe(int pipefd[2]) {
    return saar_pipe2(pipefd, 0);
}

SAAR_API int saar_pipe2(int pipefd[2], int flags) {
    (void)flags;
    
    HANDLE read_handle, write_handle;
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = FALSE;
    sa.lpSecurityDescriptor = NULL;
    
    if (!CreatePipe(&read_handle, &write_handle, &sa, 0)) {
        saar_errno = saar_win_error_to_errno(GetLastError());
        return -1;
    }
    
    pipefd[0] = saar_fd_alloc(SAAR_FD_TYPE_PIPE, read_handle);
    pipefd[1] = saar_fd_alloc(SAAR_FD_TYPE_PIPE, write_handle);
    
    if (pipefd[0] < 0 || pipefd[1] < 0) {
        CloseHandle(read_handle);
        CloseHandle(write_handle);
        return -1;
    }
    
    return 0;
}

SAAR_API char* saar_getcwd(char* buf, size_t size) {
    /* Return the Android working directory */
    if (buf && size > 0) {
        strncpy(buf, "/data/data/com.whatsapp", size - 1);
        buf[size - 1] = '\0';
        return buf;
    }
    saar_errno = SAAR_EINVAL;
    return NULL;
}

SAAR_API saar_ssize_t saar_readlink(const char* pathname, char* buf, size_t bufsiz) {
    /* /proc/self/exe → app path */
    if (strcmp(pathname, "/proc/self/exe") == 0) {
        const char* exe = "/data/app/com.whatsapp/base.apk";
        size_t len = strlen(exe);
        if (len > bufsiz) len = bufsiz;
        memcpy(buf, exe, len);
        return (saar_ssize_t)len;
    }
    saar_errno = SAAR_EINVAL;
    return -1;
}

/* ──────────────────────────────────────────────
 * Directory operations
 * ────────────────────────────────────────────── */

SAAR_API saar_dir_t* saar_opendir(const char* name) {
    wchar_t win_path[MAX_PATH];
    saar_path_translate(name, win_path, MAX_PATH);
    
    /* Append \* for FindFirstFile */
    size_t len = wcslen(win_path);
    if (len > 0 && win_path[len-1] != L'\\') {
        wcscat_s(win_path, MAX_PATH, L"\\*");
    } else {
        wcscat_s(win_path, MAX_PATH, L"*");
    }
    
    saar_dir_t* dir = (saar_dir_t*)calloc(1, sizeof(saar_dir_t));
    if (!dir) return NULL;
    
    wcscpy_s(dir->path, MAX_PATH, win_path);
    dir->find_handle = INVALID_HANDLE_VALUE;
    dir->first_read = 1;
    
    return dir;
}

SAAR_API saar_dirent_t* saar_readdir(saar_dir_t* dirp) {
    static __declspec(thread) saar_dirent_t entry;
    
    if (!dirp) return NULL;
    
    if (dirp->first_read) {
        dirp->find_handle = FindFirstFileW(dirp->path, &dirp->find_data);
        if (dirp->find_handle == INVALID_HANDLE_VALUE) return NULL;
        dirp->first_read = 0;
    } else {
        if (!FindNextFileW(dirp->find_handle, &dirp->find_data)) return NULL;
    }
    
    WideCharToMultiByte(CP_UTF8, 0, dirp->find_data.cFileName, -1,
                        entry.d_name, sizeof(entry.d_name), NULL, NULL);
    entry.d_ino = 0;
    entry.d_off = 0;
    entry.d_reclen = sizeof(saar_dirent_t);
    
    if (dirp->find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        entry.d_type = SAAR_DT_DIR;
    } else {
        entry.d_type = SAAR_DT_REG;
    }
    
    return &entry;
}

SAAR_API int saar_closedir(saar_dir_t* dirp) {
    if (!dirp) return -1;
    if (dirp->find_handle != INVALID_HANDLE_VALUE) {
        FindClose(dirp->find_handle);
    }
    free(dirp);
    return 0;
}
