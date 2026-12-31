cmake_minimum_required(VERSION 3.16)

add_library(zcsr_open_world_quest STATIC src/open_world_quest.c)
target_include_directories(zcsr_open_world_quest PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

add_executable(test_open_world_quest tests/test_open_world_quest.c)
target_link_libraries(test_open_world_quest PRIVATE zcsr_open_world_quest)
add_test(NAME open_world_quest COMMAND test_open_world_quest)
