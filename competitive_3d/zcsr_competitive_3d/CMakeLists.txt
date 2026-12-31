cmake_minimum_required(VERSION 3.16)

add_library(zcsr_competitive_3d STATIC src/competitive_3d.c)
target_include_directories(zcsr_competitive_3d PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

add_executable(test_competitive_3d tests/test_competitive_3d.c)
target_link_libraries(test_competitive_3d PRIVATE zcsr_competitive_3d)
add_test(NAME competitive_3d COMMAND test_competitive_3d)
