# third_party/asio — standalone Asio header-only library, aliased as `qianjs::asio`.

if(TARGET qianjs::asio)
    return()
endif()

get_filename_component(_qianjs_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(_root "${_qianjs_root}/third_party/asio")
if(NOT EXISTS "${_root}/asio/include/asio.hpp")
    message(FATAL_ERROR "asio missing at ${_root}.\n  git submodule update --init third_party/asio")
endif()

add_library(qianjs_asio INTERFACE)
target_include_directories(qianjs_asio INTERFACE "${_root}/asio/include")
target_compile_definitions(qianjs_asio INTERFACE ASIO_STANDALONE)

if(WIN32)
    target_compile_definitions(qianjs_asio INTERFACE _WIN32_WINNT=0x0601)
    target_link_libraries(qianjs_asio INTERFACE ws2_32 mswsock)
endif()

add_library(qianjs::asio ALIAS qianjs_asio)
