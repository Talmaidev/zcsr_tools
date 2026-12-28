cmake_minimum_required(VERSION 3.16)

add_library(zcsr_wheel_select STATIC
    src/wheel_select.c)
target_include_directories(zcsr_wheel_select PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

add_executable(wheel_select_tests
    tests/test_wheel_select.c)
target_link_libraries(wheel_select_tests PRIVATE
    zcsr_wheel_select)
add_test(NAME wheel_select COMMAND wheel_select_tests)
