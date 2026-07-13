/*
 * SAAR — Platform Windows Header
 *
 * This file MUST be included before any other Windows headers.
 * It ensures correct include order: winsock2 before windows.h.
 * Force-included via CMake /FI flag.
 */

#ifndef SAAR_PLATFORM_WIN32_H
#define SAAR_PLATFORM_WIN32_H

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef _WIN32_WINNT
        #define _WIN32_WINNT 0x0A00
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
#endif

#endif /* SAAR_PLATFORM_WIN32_H */
