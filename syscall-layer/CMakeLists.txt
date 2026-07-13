cmake_minimum_required(VERSION 3.20)
project(saar-syscall-layer C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Windows-specific definitions
add_definitions(-D_WIN32_WINNT=0x0A00)  # Windows 10+
add_definitions(-DWIN32_LEAN_AND_MEAN)
add_definitions(-DSAAR_SYSCALL_LAYER)

# Compiler warnings
if(MSVC)
    add_compile_options(/W4 /WX- /wd4996)
    # Force-include our platform header to fix winsock2/windows.h include order
    add_compile_options(/FI"saar/platform_win32.h")
else()
    add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

# Source files
set(SYSCALL_SOURCES
    src/syscall_router.c
    src/pthread_shim.c
    src/mmap_shim.c
    src/epoll_shim.c
    src/socket_shim.c
    src/bionic_shim.c
    src/binder_shim.c
    src/filesystem_shim.c
    src/signal_shim.c
)

set(SYSCALL_HEADERS
    include/saar/syscall_router.h
    include/saar/pthread_shim.h
    include/saar/mmap_shim.h
    include/saar/epoll_shim.h
    include/saar/socket_shim.h
    include/saar/bionic_shim.h
    include/saar/binder_shim.h
    include/saar/filesystem_shim.h
    include/saar/signal_shim.h
    include/saar/types.h
)

# Build as shared library (loaded by ART engine)
add_library(saar_syscall SHARED ${SYSCALL_SOURCES} ${SYSCALL_HEADERS})

target_include_directories(saar_syscall PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Link Windows libraries
target_link_libraries(saar_syscall PRIVATE
    ws2_32       # WinSock2
    kernel32     # Core Win32
    ntdll        # NT functions
    synchronization  # WaitOnAddress etc.
)

# Also build as static library for embedding
add_library(saar_syscall_static STATIC ${SYSCALL_SOURCES} ${SYSCALL_HEADERS})
target_include_directories(saar_syscall_static PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(saar_syscall_static PRIVATE
    ws2_32
    kernel32
    ntdll
    synchronization
)

# Test executable
add_executable(syscall_test tests/test_main.c)
target_link_libraries(syscall_test PRIVATE saar_syscall_static ws2_32)
target_include_directories(syscall_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
