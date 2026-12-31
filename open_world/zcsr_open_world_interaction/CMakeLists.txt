cmake_minimum_required(VERSION 3.16)

add_library(zcsr_open_world_interaction STATIC src/open_world_interaction.c)
target_include_directories(zcsr_open_world_interaction PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

add_executable(test_open_world_interaction tests/test_open_world_interaction.c)
target_link_libraries(test_open_world_interaction PRIVATE zcsr_open_world_interaction)
add_test(NAME open_world_interaction COMMAND test_open_world_interaction)
