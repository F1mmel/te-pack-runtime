set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(_te_triple aarch64-linux-gnu)
find_program(_te_clang NAMES clang REQUIRED)
find_program(_te_clangxx NAMES clang++ REQUIRED)

find_program(_te_strip NAMES ${_te_triple}-strip REQUIRED)
find_program(_te_ar NAMES ${_te_triple}-ar REQUIRED)
find_program(_te_ranlib NAMES ${_te_triple}-ranlib REQUIRED)
set(CMAKE_STRIP "${_te_strip}" CACHE FILEPATH "" FORCE)
set(CMAKE_AR "${_te_ar}" CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB "${_te_ranlib}" CACHE FILEPATH "" FORCE)

set(CMAKE_C_COMPILER "${_te_clang}")
set(CMAKE_CXX_COMPILER "${_te_clangxx}")
set(CMAKE_C_COMPILER_TARGET "${_te_triple}")
set(CMAKE_CXX_COMPILER_TARGET "${_te_triple}")

set(CMAKE_FIND_ROOT_PATH "/usr/${_te_triple}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)
