# zcsr_tools layer boundary check.
# common may hold only general capabilities; tower_defense, card, competitive_3d
# and open_world may hold only their own genre-general capabilities, and no
# PVZ-specific noun may leak into the tools layer. Domain packs may not include
# each other or depend on UIM.
# zcsr_tools 分层边界检查。
# common 只能放通用能力；tower_defense / card / competitive_3d / open_world
# 只能放各自领域通用能力，不能把 PVZ 名词泄漏进工具层；领域包不得互相
# include，也不得依赖 UIM。

set(common_directory "${CMAKE_CURRENT_LIST_DIR}/../common")
set(tower_defense_directory "${CMAKE_CURRENT_LIST_DIR}/../tower_defense")
set(card_directory "${CMAKE_CURRENT_LIST_DIR}/../card")
set(competitive_3d_directory "${CMAKE_CURRENT_LIST_DIR}/../competitive_3d")
set(open_world_directory "${CMAKE_CURRENT_LIST_DIR}/../open_world")

file(GLOB_RECURSE common_sources
    "${common_directory}/*.c"
    "${common_directory}/*.h"
    "${common_directory}/*.py")
foreach(source_file IN LISTS common_sources)
    file(READ "${source_file}" source_text)
    string(TOLOWER "${source_text}" source_text_lower)
    foreach(forbidden_term "tower_defense" "pvz" "plant" "zombie" "sun")
        string(FIND "${source_text_lower}" "${forbidden_term}" match_index)
        if(NOT match_index EQUAL -1)
            message(FATAL_ERROR
                "common layer leaks genre term '${forbidden_term}': ${source_file}")
        endif()
    endforeach()
endforeach()

# Per-domain rules: no PVZ terms, no cross-domain includes, no UIM dependency.
set(domain_pairs
    "tower_defense|${tower_defense_directory}"
    "card|${card_directory}"
    "competitive_3d|${competitive_3d_directory}"
    "open_world|${open_world_directory}")
foreach(pair IN LISTS domain_pairs)
    string(REPLACE "|" ";" pair_parts "${pair}")
    list(GET pair_parts 0 domain_name)
    list(GET pair_parts 1 domain_directory)
    file(GLOB_RECURSE domain_sources
        "${domain_directory}/*.c"
        "${domain_directory}/*.h")
    foreach(source_file IN LISTS domain_sources)
        file(READ "${source_file}" source_text)
        string(TOLOWER "${source_text}" source_text_lower)
        foreach(forbidden_term "pvz" "plant" "zombie" "sun")
            string(FIND "${source_text_lower}" "${forbidden_term}" match_index)
            if(NOT match_index EQUAL -1)
                message(FATAL_ERROR
                    "${domain_name} layer leaks PVZ term '${forbidden_term}': ${source_file}")
            endif()
        endforeach()
        string(FIND "${source_text}" "zcsr_uim" uim_index)
        if(NOT uim_index EQUAL -1)
            message(FATAL_ERROR "${domain_name} layer depends on UIM: ${source_file}")
        endif()
        if(NOT domain_name STREQUAL "tower_defense")
            string(FIND "${source_text}" "zcsr_tower_defense" cross_index)
            if(NOT cross_index EQUAL -1)
                message(FATAL_ERROR "${domain_name} includes tower_defense: ${source_file}")
            endif()
        endif()
        if(NOT domain_name STREQUAL "card")
            string(FIND "${source_text}" "zcsr_card" cross_index)
            if(NOT cross_index EQUAL -1)
                message(FATAL_ERROR "${domain_name} includes card: ${source_file}")
            endif()
        endif()
        if(NOT domain_name STREQUAL "competitive_3d")
            string(FIND "${source_text}" "zcsr_competitive_3d" cross_index)
            if(NOT cross_index EQUAL -1)
                message(FATAL_ERROR "${domain_name} includes competitive_3d: ${source_file}")
            endif()
        endif()
        if(NOT domain_name STREQUAL "open_world")
            string(FIND "${source_text}" "zcsr_open_world_" cross_index)
            if(NOT cross_index EQUAL -1)
                message(FATAL_ERROR "${domain_name} includes open_world: ${source_file}")
            endif()
        endif()
    endforeach()
endforeach()

# Cross-repo boundary: tools may consume engine CMake targets, but must not
# compile engine module .c files into tool executables. That bypasses the
# public zcsr API and silently drags Win32-only implementation into Linux.
# Domain CMake files must not depend on UIM either.
file(GLOB_RECURSE tool_cmake_files
    "${CMAKE_CURRENT_LIST_DIR}/../common/*/CMakeLists.txt"
    "${CMAKE_CURRENT_LIST_DIR}/../tower_defense/*/CMakeLists.txt"
    "${CMAKE_CURRENT_LIST_DIR}/../card/*/CMakeLists.txt"
    "${CMAKE_CURRENT_LIST_DIR}/../competitive_3d/*/CMakeLists.txt"
    "${CMAKE_CURRENT_LIST_DIR}/../open_world/*/CMakeLists.txt")
foreach(cmake_file IN LISTS tool_cmake_files)
    file(READ "${cmake_file}" cmake_text)
    string(FIND "${cmake_text}" "ZCSR_ENGINE_DIR}/modules" match_index)
    if(NOT match_index EQUAL -1)
        message(FATAL_ERROR
            "tools compile engine internals instead of linking its target: ${cmake_file}")
    endif()
    string(FIND "${cmake_text}" "zcsr_uim" uim_index)
    if(NOT uim_index EQUAL -1)
        message(FATAL_ERROR "tools module depends on UIM: ${cmake_file}")
    endif()
endforeach()

message(STATUS "zcsr_tools layer boundary: PASS")
