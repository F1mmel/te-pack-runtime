cmake_minimum_required(VERSION 3.26)
project(te_pack_runtime CXX)

if (NOT DUSKLIGHT_VERSION)
    set(DUSKLIGHT_VERSION "8b70a4477b8a5331d8bda1bfd6b095c65880c856")
endif ()

# local builds next to twilit essentials reuse its checkout
set(_te_dusklight "${CMAKE_CURRENT_SOURCE_DIR}/../dusklight-hp-bars/dusklight")
if (NOT DEFINED DUSKLIGHT_DIR AND EXISTS "${_te_dusklight}/sdk/CMakeLists.txt")
    set(DUSKLIGHT_DIR "${_te_dusklight}" CACHE PATH "Path to the Dusklight source tree")
endif ()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/FetchDusklight.cmake")
add_subdirectory("${DUSKLIGHT_DIR}/sdk" dusklight-sdk EXCLUDE_FROM_ALL)

add_mod(te_pack_runtime
        FEATURES game
        SOURCES
            src/mod.cpp
        MOD_JSON mod.json
        RES_DIR res
)

target_include_directories(te_pack_runtime PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

if (MSVC)
    target_link_options(te_pack_runtime PRIVATE "/OPT:NOREF")
endif ()
