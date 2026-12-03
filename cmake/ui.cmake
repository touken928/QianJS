# third_party/sdl3 — SDL3 静态库，供 native `canvas` 模块（窗口与事件；submodule + add_subdirectory）。

if(TARGET qianjs::ui_deps)
    return()
endif()

get_filename_component(_qianjs_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(_root "${_qianjs_root}/third_party/sdl3")
if(NOT EXISTS "${_root}/CMakeLists.txt")
    message(FATAL_ERROR "SDL3 missing at ${_root}.\n  git submodule update --init third_party/sdl3")
endif()

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)

add_subdirectory("${_root}" "${CMAKE_BINARY_DIR}/third_party/sdl3" EXCLUDE_FROM_ALL)

add_library(qianjs_ui_deps INTERFACE)
if(TARGET SDL3::SDL3-static)
    target_link_libraries(qianjs_ui_deps INTERFACE SDL3::SDL3-static)
elseif(TARGET SDL3::SDL3)
    target_link_libraries(qianjs_ui_deps INTERFACE SDL3::SDL3)
else()
    message(FATAL_ERROR "SDL3 did not define SDL3::SDL3 or SDL3::SDL3-static (check third_party/sdl3 checkout)")
endif()
add_library(qianjs::ui_deps ALIAS qianjs_ui_deps)
