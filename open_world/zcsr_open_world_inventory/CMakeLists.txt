cmake_minimum_required(VERSION 3.16)

add_library(zcsr_open_world_inventory STATIC src/open_world_inventory.c)
target_include_directories(zcsr_open_world_inventory PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

add_executable(test_open_world_inventory tests/test_open_world_inventory.c)
target_link_libraries(test_open_world_inventory PRIVATE zcsr_open_world_inventory)
add_test(NAME open_world_inventory COMMAND test_open_world_inventory)
