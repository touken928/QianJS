set(QIANJS_TEST_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/qjs/engine_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/core/embed_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/core/context_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/cli/cli_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/modules/engine_smoke_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/modules/console_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/modules/process_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/modules/timers_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/modules/fs_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/modules/canvas_test.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/modules/kontra_test.cc
)

add_executable(qianjs_tests ${QIANJS_TEST_SOURCES})

target_include_directories(qianjs_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(qianjs_tests PRIVATE
    GTest::gtest_main
    qianjs_lib
)

add_test(NAME qianjs_tests COMMAND qianjs_tests)
