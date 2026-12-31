cmake_minimum_required(VERSION 3.16)

add_library(zcsr_card STATIC src/card.c)
target_include_directories(zcsr_card PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(zcsr_card PUBLIC zcsr_rng)

add_executable(test_card tests/test_card.c)
target_link_libraries(test_card PRIVATE zcsr_card)
add_test(NAME card COMMAND test_card)
