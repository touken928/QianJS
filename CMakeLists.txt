cmake_minimum_required(VERSION 3.16)

project(qianjs LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BUILD_SHARED_LIBS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

if(WIN32 AND MSVC)
    message(FATAL_ERROR "MSVC is not supported. Please use MinGW-w64 or Clang on Windows.")
endif()

include(FetchContent)

# --- QuickJS C engine ---
set(QJS_QUICKJS_REV "d7ae12ae71dfd6ab2997527d295014a8996fa0f9"
    CACHE STRING "Git revision for bellard/quickjs")
FetchContent_Declare(quickjs_fc
    GIT_REPOSITORY https://github.com/bellard/quickjs.git
    GIT_TAG        ${QJS_QUICKJS_REV})
FetchContent_MakeAvailable(quickjs_fc)

set(QJS_QUICKJS_DIR "${quickjs_fc_SOURCE_DIR}")
if(EXISTS "${QJS_QUICKJS_DIR}/VERSION")
    file(READ "${QJS_QUICKJS_DIR}/VERSION" _v)
    string(STRIP "${_v}" QJS_CONFIG_VERSION)
else()
    set(QJS_CONFIG_VERSION "unknown")
endif()

set(QJS_QUICKJS_PUBLIC_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/qjs_quickjs_include")
file(MAKE_DIRECTORY "${QJS_QUICKJS_PUBLIC_INCLUDE_DIR}")
file(COPY "${QJS_QUICKJS_DIR}/quickjs.h" "${QJS_QUICKJS_DIR}/quickjs-libc.h"
    DESTINATION "${QJS_QUICKJS_PUBLIC_INCLUDE_DIR}")

add_library(quickjs STATIC
    "${QJS_QUICKJS_DIR}/quickjs.c"
    "${QJS_QUICKJS_DIR}/quickjs-libc.c"
    "${QJS_QUICKJS_DIR}/libregexp.c"
    "${QJS_QUICKJS_DIR}/libunicode.c"
    "${QJS_QUICKJS_DIR}/cutils.c"
    "${QJS_QUICKJS_DIR}/dtoa.c")
target_include_directories(quickjs PRIVATE "${QJS_QUICKJS_DIR}")
target_include_directories(quickjs PUBLIC "$<BUILD_INTERFACE:${QJS_QUICKJS_PUBLIC_INCLUDE_DIR}>")
target_compile_definitions(quickjs PRIVATE CONFIG_VERSION="${QJS_CONFIG_VERSION}")
target_compile_options(quickjs PRIVATE -w)
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_definitions(quickjs PRIVATE NDEBUG)
    target_compile_options(quickjs PRIVATE -O3 -ffunction-sections -fdata-sections)
endif()
if(WIN32)
    target_compile_definitions(quickjs PRIVATE _CRT_SECURE_NO_WARNINGS)
elseif(UNIX)
    target_compile_definitions(quickjs PRIVATE _GNU_SOURCE)
    target_link_libraries(quickjs PRIVATE m dl)
    if(NOT APPLE)
        target_link_libraries(quickjs PRIVATE pthread)
    endif()
endif()
add_library(qjs::quickjs ALIAS quickjs)

# --- qjs C++ wrapper ---
add_subdirectory(src/qjs)

# --- Standalone Asio ---
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/asio/asio/include/asio.hpp")
    message(FATAL_ERROR "asio missing at third_party/asio. Run: git submodule update --init third_party/asio")
endif()
add_library(qianjs_asio INTERFACE)
target_include_directories(qianjs_asio INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/asio/asio/include")
target_compile_definitions(qianjs_asio INTERFACE ASIO_STANDALONE)
if(WIN32)
    target_compile_definitions(qianjs_asio INTERFACE _WIN32_WINNT=0x0601)
    target_link_libraries(qianjs_asio INTERFACE ws2_32 mswsock)
endif()

# --- SDL3 ---
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sdl3/CMakeLists.txt")
    message(FATAL_ERROR "SDL3 missing at third_party/sdl3. Run: git submodule update --init third_party/sdl3")
endif()
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/sdl3" "${CMAKE_BINARY_DIR}/third_party/sdl3" EXCLUDE_FROM_ALL)
if(TARGET SDL3::SDL3-static)
    set(QIANJS_SDL_TARGET SDL3::SDL3-static)
else()
    set(QIANJS_SDL_TARGET SDL3::SDL3)
endif()

# --- NanoVG + OpenGL ---
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nanovg/src/nanovg.c")
    message(FATAL_ERROR "NanoVG missing at third_party/nanovg/src.")
endif()
add_library(qianjs_nanovg STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nanovg/src/nanovg.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/gfx/nanovg_gl.cc"
)
target_include_directories(qianjs_nanovg PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nanovg/src")
target_include_directories(qianjs_nanovg PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nanovg/example/Roboto-Regular.ttf" _font_path)
target_compile_definitions(qianjs_nanovg PUBLIC "QIANJS_DEFAULT_FONT=\"${_font_path}\"")
if(APPLE)
    find_library(QIANJS_OPENGL_FRAMEWORK OpenGL REQUIRED)
    target_link_libraries(qianjs_nanovg PUBLIC "${QIANJS_OPENGL_FRAMEWORK}")
elseif(WIN32)
    target_link_libraries(qianjs_nanovg PRIVATE ${QIANJS_SDL_TARGET})
    target_link_libraries(qianjs_nanovg PUBLIC opengl32)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(qianjs_nanovg PUBLIC OpenGL::GL)
endif()

# --- Embedded Kontra.js ---
set(_kontra_js "${CMAKE_CURRENT_SOURCE_DIR}/third_party/kontra/kontra.mjs")
set(_kontra_cc "${CMAKE_CURRENT_BINARY_DIR}/generated/kontra_embed.cc")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_kontra_js}")
file(READ "${_kontra_js}" _kontra_src)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(WRITE "${_kontra_cc}" "const char* qianjs_kontra_source() {\n    return R\"QIANJS_KONTRA(${_kontra_src})QIANJS_KONTRA\";\n}\n")

# --- QianJS Runtime + Built-in Modules + CLI ---
find_package(Threads REQUIRED)

add_library(qianjs_lib STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/instance.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/promise.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/scheduler.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gfx/draw_list.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gfx/events.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gfx/image.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gfx/window.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modules/builtins.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modules/canvas.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modules/canvas_color.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modules/console.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modules/fs.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modules/fs_stat.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modules/process.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modules/timers.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modules/web.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cli/app.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cli/cli.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cli/commands.cc
    ${_kontra_cc}
)

target_include_directories(qianjs_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(qianjs_lib PUBLIC
    qjs::qjs
    qianjs_asio
    ${QIANJS_SDL_TARGET}
    qianjs_nanovg
    Threads::Threads
)

if(WIN32)
    target_compile_definitions(qianjs_lib PUBLIC _CRT_SECURE_NO_WARNINGS)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(qianjs_lib PRIVATE -O3 -DNDEBUG -ffunction-sections -fdata-sections)
endif()

add_executable(qianjs ${CMAKE_CURRENT_SOURCE_DIR}/src/cli/main.cc)
target_link_libraries(qianjs PRIVATE qianjs_lib)

if(NOT APPLE)
    target_link_options(qianjs PRIVATE -static-libgcc -static-libstdc++)
    if(WIN32)
        target_link_options(qianjs PRIVATE -static)
    endif()
endif()
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    if(APPLE)
        target_link_options(qianjs PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(qianjs PRIVATE -Wl,--gc-sections -s)
    endif()
endif()

# --- Tests ---
option(QIANJS_BUILD_TESTS "Build QianJS unit tests" ON)
if(QIANJS_BUILD_TESTS)
    enable_testing()
    set(gtest_force_shared_crt OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(googletest)
    add_subdirectory(tests)
endif()
