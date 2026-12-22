file(GLOB MOD8_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

add_executable(mod8_tests ${MOD8_TEST_SOURCES})
target_link_libraries(mod8_tests PRIVATE mod8_dsp)

add_test(NAME mod8_tests COMMAND mod8_tests)
