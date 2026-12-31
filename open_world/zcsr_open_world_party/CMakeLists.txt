cmake_minimum_required(VERSION 3.16)

add_library(zcsr_open_world_party STATIC src/open_world_party.c)
target_include_directories(zcsr_open_world_party PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

add_executable(test_open_world_party tests/test_open_world_party.c)
target_link_libraries(test_open_world_party PRIVATE zcsr_open_world_party)
add_test(NAME open_world_party COMMAND test_open_world_party)
