cmake_minimum_required(VERSION 3.20)
project(saar-framework-shim C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Windows-specific
add_definitions(-D_WIN32_WINNT=0x0A00)
add_definitions(-DWIN32_LEAN_AND_MEAN)
add_definitions(-DSAAR_FRAMEWORK_SHIM)
add_definitions(-DSAAR_ART_ENGINE)
add_definitions(-DSAAR_SYSCALL_LAYER)

if(MSVC)
    add_compile_options(/W4 /WX- /wd4996 /wd4100 /wd4201)
    add_compile_options(/FI"saar/platform_win32.h")
endif()

set(SYSCALL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../syscall-layer")
set(ART_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../art-engine")

set(SHIM_SOURCES
    src/shim_context.c
    src/shim_shared_prefs.c
    src/shim_activity.c
    src/shim_service.c
    src/shim_intent.c
    src/shim_notification.c
    src/shim_connectivity.c
    src/shim_package_manager.c
    src/shim_handler.c
    src/shim_log.c
    src/shim_build.c
    src/framework_registry.c
)

add_library(saar_framework STATIC ${SHIM_SOURCES})

target_include_directories(saar_framework PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${ART_DIR}/include
    ${SYSCALL_DIR}/include
)

target_link_libraries(saar_framework PRIVATE
    ws2_32
    kernel32
    advapi32
    user32
    shell32
)

# Test
set(ART_LIB "${ART_DIR}/build/Release/saar_art.lib")
set(SYSCALL_LIB "${SYSCALL_DIR}/build/Release/saar_syscall_static.lib")

add_executable(framework_test tests/test_framework.c)
target_link_libraries(framework_test PRIVATE
    saar_framework
    "${ART_LIB}"
    "${SYSCALL_LIB}"
    ws2_32
    kernel32
    advapi32
    user32
    shell32
    wininet
    synchronization
    bcrypt
)
target_include_directories(framework_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${ART_DIR}/include
    ${SYSCALL_DIR}/include
)
