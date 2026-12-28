cmake_minimum_required(VERSION 3.16)

add_library(zcsr_input_map STATIC
    src/input_map.c)
target_include_directories(zcsr_input_map PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

add_executable(input_map_tests
    tests/test_input_map.c)
target_link_libraries(input_map_tests PRIVATE
    zcsr_input_map)
add_test(NAME input_map COMMAND input_map_tests)
