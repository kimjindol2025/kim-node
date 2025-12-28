cmake_minimum_required(VERSION 3.10)
project(kim-node C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Compiler flags
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")
set(CMAKE_C_FLAGS_RELEASE "-O2")
set(CMAKE_CXX_FLAGS_RELEASE "-O2")
set(CMAKE_C_FLAGS_DEBUG "-g -O0")
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")

# QuickJS configuration
add_definitions(
    -DCONFIG_VERSION="2024-12-28"
    -DCONFIG_BIGNUM
    -D_GNU_SOURCE
)

# QuickJS library (static)
set(QUICKJS_DIR ${CMAKE_SOURCE_DIR}/deps/quickjs)
add_library(quickjs STATIC
    ${QUICKJS_DIR}/quickjs.c
    ${QUICKJS_DIR}/libregexp.c
    ${QUICKJS_DIR}/libunicode.c
    ${QUICKJS_DIR}/cutils.c
    ${QUICKJS_DIR}/dtoa.c
    ${QUICKJS_DIR}/quickjs-libc.c
)
target_include_directories(quickjs PUBLIC ${QUICKJS_DIR})
target_compile_options(quickjs PRIVATE -Wno-unused-parameter -Wno-sign-compare)

# kim-node executable
add_executable(kim-node
    src/main.cpp
    src/runtime/runtime.cpp
    src/event/loop.cpp
    src/repl/repl.cpp
    src/modules/module_console.cpp
    src/modules/module_fs.cpp
    src/modules/module_path.cpp
    src/modules/module_timers.cpp
    src/modules/module_process.cpp
    src/modules/module_net.cpp
    src/modules/module_http.cpp
    src/modules/module_events.cpp
    src/modules/module_buffer.cpp
    src/modules/module_stream.cpp
    src/modules/module_child_process.cpp
    src/modules/module_os.cpp
    src/modules/module_crypto.cpp
    src/modules/module_url.cpp
    src/modules/module_querystring.cpp
    src/modules/module_util.cpp
    src/modules/module_assert.cpp
    src/modules/module_worker_threads.cpp
    src/modules/module_sqlite.cpp
    src/modules/module_cluster.cpp
    src/modules/module_zlib.cpp
    src/modules/module_vm.cpp
    src/modules/module_dns.cpp
)

# Find SQLite3 and zlib
find_package(PkgConfig REQUIRED)
pkg_check_modules(SQLITE3 REQUIRED sqlite3)
pkg_check_modules(ZLIB REQUIRED zlib)

target_include_directories(kim-node PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${QUICKJS_DIR}
    ${SQLITE3_INCLUDE_DIRS}
    ${ZLIB_INCLUDE_DIRS}
)

target_link_libraries(kim-node
    quickjs
    m
    pthread
    dl
    ${SQLITE3_LIBRARIES}
    ${ZLIB_LIBRARIES}
)

# Install
install(TARGETS kim-node DESTINATION bin)

# Print build info
message(STATUS "")
message(STATUS "=== kim-node Build Configuration ===")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C Compiler: ${CMAKE_C_COMPILER}")
message(STATUS "C++ Compiler: ${CMAKE_CXX_COMPILER}")
message(STATUS "=====================================")
message(STATUS "")
