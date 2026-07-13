cmake_minimum_required(VERSION 3.20)
project(saar-art-engine C CXX)

set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows-specific definitions
add_definitions(-D_WIN32_WINNT=0x0A00)
add_definitions(-DWIN32_LEAN_AND_MEAN)
add_definitions(-DSAAR_ART_ENGINE)

if(MSVC)
    add_compile_options(/W4 /WX- /wd4996 /wd4100 /wd4201)
    add_compile_options(/FI"saar/platform_win32.h")
endif()

# Include syscall layer
set(SYSCALL_LAYER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../syscall-layer")

# Source files
set(ART_SOURCES
    src/dex_parser.c
    src/dex_class.c
    src/interpreter.c
    src/jni_bridge.c
    src/class_loader.c
    src/object_model.c
    src/art_runtime.c
)

set(ART_HEADERS
    include/saar/dex_format.h
    include/saar/dex_parser.h
    include/saar/interpreter.h
    include/saar/jni_bridge.h
    include/saar/class_loader.h
    include/saar/object_model.h
    include/saar/art_runtime.h
)

# Static library
add_library(saar_art STATIC ${ART_SOURCES} ${ART_HEADERS})

target_include_directories(saar_art PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${SYSCALL_LAYER_DIR}/include
)

target_link_libraries(saar_art PRIVATE
    ws2_32
    kernel32
    synchronization
)

# Test executable
add_executable(art_test tests/test_dex.c)
target_link_libraries(art_test PRIVATE
    saar_art
    ${SYSCALL_LAYER_DIR}/build/Release/saar_syscall_static.lib
    ws2_32
    kernel32
    synchronization
    bcrypt
)
target_include_directories(art_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${SYSCALL_LAYER_DIR}/include
)
