cmake_minimum_required(VERSION 3.15)
project(SaarGraphics C)

# We need C99 for standard C, but MSVC uses its own flags
set(CMAKE_C_STANDARD 99)

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../art-engine/include)

# The graphics library source files
set(SOURCES
    src/shim_surface.c
    src/shim_canvas.c
    src/shim_bitmap.c
    src/graphics_registry.c
)

# SAAR Graphics Shim Static Library
add_library(saar_graphics STATIC ${SOURCES})
target_link_libraries(saar_graphics 
    user32
    gdi32
    msimg32
)

# Test executable for the graphics pipeline
set(ART_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../art-engine")

add_executable(graphics_test tests/test_graphics.c)
target_link_libraries(graphics_test PRIVATE
    saar_graphics
    ${ART_DIR}/build/Release/saar_art.lib
    user32
    gdi32
)
