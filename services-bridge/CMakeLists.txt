cmake_minimum_required(VERSION 3.15)
project(SaarServices C)

set(CMAKE_C_STANDARD 99)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../art-engine/include)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../framework-shim/include)

set(SOURCES
    src/services_registry.c
    src/shim_gms.c
    src/shim_telephony.c
    src/shim_camera.c
    src/shim_media.c
)

add_library(saar_services STATIC ${SOURCES})
target_link_libraries(saar_services 
    user32
)

set(ART_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../art-engine")
set(FW_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../framework-shim")

add_executable(services_test tests/test_services.c)
target_link_libraries(services_test PRIVATE
    saar_services
    ${FW_DIR}/build/Release/saar_framework.lib
    ${ART_DIR}/build/Release/saar_art.lib
    user32
    gdi32
    wininet
)
