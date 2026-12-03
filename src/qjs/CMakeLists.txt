add_library(qjs STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/engine.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/context.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/vm.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/error.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/module/installer.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/module/loader.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/module/module_api.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/promise/promise.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/promise/bridge.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/binding/value.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/binding/value_impl.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/binding/call_context.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/binding/object_builder.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/binding/js_conv.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/binding/module_func_bind.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/binding/native_function_class.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/resolver/file_resolver.cc"
)

target_include_directories(qjs PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)

target_link_libraries(qjs PRIVATE quickjs)

add_library(qjs::qjs ALIAS qjs)
