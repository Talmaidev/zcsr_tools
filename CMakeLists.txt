cmake_minimum_required(VERSION 3.16)

# --- Hard guard: the build tree must live OUTSIDE the source tree ------------
# Same layout guard as zero-coupling-signal-router. CMake 3.16 compatible
# (file(TO_CMAKE_PATH), no cmake_path): in-source / in-repo build directories
# are refused at configure time so the source tree stays free of build output.
# Agreed layout: <build-root>/<repo>/<preset>. The default build root derived
# from the checkout is <checkout-parent>/build/zcsr, so the default tree is
# build/zcsr/zcsr_tools/<preset>.
if(CMAKE_BINARY_DIR)
  file(TO_CMAKE_PATH "${CMAKE_SOURCE_DIR}" _zcsr_guard_src)
  file(TO_CMAKE_PATH "${CMAKE_BINARY_DIR}" _zcsr_guard_bin)
  if(WIN32)
    string(TOLOWER "${_zcsr_guard_src}" _zcsr_guard_src_cmp)
    string(TOLOWER "${_zcsr_guard_bin}" _zcsr_guard_bin_cmp)
  else()
    set(_zcsr_guard_src_cmp "${_zcsr_guard_src}")
    set(_zcsr_guard_bin_cmp "${_zcsr_guard_bin}")
  endif()
  string(LENGTH "${_zcsr_guard_src_cmp}" _zcsr_guard_src_len)
  string(SUBSTRING "${_zcsr_guard_bin_cmp}" 0 ${_zcsr_guard_src_len}
         _zcsr_guard_bin_head)
  set(_zcsr_guard_in_repo FALSE)
  if(_zcsr_guard_bin_cmp STREQUAL _zcsr_guard_src_cmp)
    set(_zcsr_guard_in_repo TRUE)
  elseif(_zcsr_guard_bin_head STREQUAL _zcsr_guard_src_cmp)
    string(SUBSTRING "${_zcsr_guard_bin_cmp}" ${_zcsr_guard_src_len} 1
           _zcsr_guard_sep)
    if(_zcsr_guard_sep STREQUAL "/" OR _zcsr_guard_sep STREQUAL "\\")
      set(_zcsr_guard_in_repo TRUE)
    endif()
  endif()
  if(_zcsr_guard_in_repo)
    get_filename_component(_zcsr_repo_name "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
    get_filename_component(_zcsr_default_build_root
      "${CMAKE_CURRENT_SOURCE_DIR}/../../build/zcsr" ABSOLUTE)
    message(FATAL_ERROR
      "In-repo build directory refused by ZCSR build-layout guard.\n"
      "  CMAKE_SOURCE_DIR = ${CMAKE_SOURCE_DIR}\n"
      "  CMAKE_BINARY_DIR = ${CMAKE_BINARY_DIR}\n"
      "\n"
      "Build trees must live outside the source tree; the checkout must stay clean.\n"
      "The agreed layout is <build-root>/<repo>/<preset>. The default build root\n"
      "derived from the checkout is <checkout-parent>/build/zcsr, so the default is:\n"
      "  ${_zcsr_default_build_root}/${_zcsr_repo_name}/<preset>\n"
      "\n"
      "Example:\n"
      "  cmake -S . -B \"${_zcsr_default_build_root}/${_zcsr_repo_name}/main\"\n"
      "\n"
      "Pass -B explicitly (or set ZCSR_BUILD_ROOT in your own wrapper) to use\n"
      "another out-of-tree root.\n")
  endif()
  unset(_zcsr_repo_name)
  unset(_zcsr_default_build_root)
  unset(_zcsr_guard_src)
  unset(_zcsr_guard_bin)
  unset(_zcsr_guard_src_cmp)
  unset(_zcsr_guard_bin_cmp)
  unset(_zcsr_guard_src_len)
  unset(_zcsr_guard_bin_head)
  unset(_zcsr_guard_sep)
  unset(_zcsr_guard_in_repo)
endif()

project(zcsr_tools VERSION 1.0.0 LANGUAGES C)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(MSVC)
  add_compile_options(/utf-8)
endif()

enable_testing()

# Tools are a separate repo; point these at the real repos.
# Defaults use the engine repo root and the sibling runtime repo.
set(ZCSR_ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../zero-coupling-signal-router" CACHE PATH "zcsr engine repo")
set(ZCSR_RUNTIME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../zcsr_runtime" CACHE PATH "zcsr runtime repo")
set(ZCSR_ENGINE_INCLUDE "${ZCSR_ENGINE_DIR}/include" CACHE PATH "Path to zero-coupling-signal-router/include")
set(ZCSR_RUNTIME_INCLUDE "${ZCSR_RUNTIME_DIR}/zcsr_runtime_shell/include" CACHE PATH "Path to zcsr_runtime/zcsr_runtime_shell/include")

# Tools are a separate repo. They consume the engine through its CMake
# targets, never by compiling engine module .c files into tool executables.
# When the engine is already provided by a parent build, reuse that target.
if(NOT TARGET zcsr_platform)
  add_subdirectory(${ZCSR_ENGINE_DIR} "${CMAKE_CURRENT_BINARY_DIR}/zcsr_engine")
endif()

# Two-layer boundary:
# common/          general reusable functionality that any 2D/non-2D game can reuse directly.
# tower_defense/   tower-defense-specific layer: only tower-defense semantics, no PVZ balance numbers or art.
add_subdirectory(common)
add_subdirectory(tower_defense)
add_subdirectory(card)
add_subdirectory(competitive_3d)
add_subdirectory(open_world)

# --- Install / export package -------------------------------------------------
set(ZCSR_TOOL_TARGETS
  zcsr_bench
  zcsr_debug_draw
  zcsr_debug_overlay
  zcsr_game_two_dimensional
  zcsr_pathfinding
  zcsr_rng
  zcsr_flow_field
  zcsr_spatial_grid
  zcsr_profiler
  zcsr_input_map
  zcsr_wheel_select
  zcsr_tower_defense
  zcsr_card
  zcsr_competitive_3d
  zcsr_open_world_quest
  zcsr_open_world_dialogue
  zcsr_open_world_inventory
  zcsr_open_world_party
  zcsr_open_world_interaction)
# zcsr_workspace_2d5 is a fixed 2.5D reference/demo that consumes the runtime
# shell ABI and engine targets. The workspace_2d5_host CTest links the demo
# object against the engine targets and supplies the shell mouse hook; the
# target is excluded from the install/export package, and linking the archive
# without those targets leaves unresolved symbols for downstream consumers.
install(TARGETS ${ZCSR_TOOL_TARGETS}
  EXPORT zcsr_toolsTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
file(GLOB ZCSR_TOOL_INCLUDE_DIRS
  ${CMAKE_CURRENT_SOURCE_DIR}/common/*/include
  ${CMAKE_CURRENT_SOURCE_DIR}/tower_defense/*/include
  ${CMAKE_CURRENT_SOURCE_DIR}/card/*/include
  ${CMAKE_CURRENT_SOURCE_DIR}/competitive_3d/*/include
  ${CMAKE_CURRENT_SOURCE_DIR}/open_world/*/include)
list(FILTER ZCSR_TOOL_INCLUDE_DIRS EXCLUDE REGEX "zcsr_workspace_2d5")
foreach(dir ${ZCSR_TOOL_INCLUDE_DIRS})
  install(DIRECTORY "${dir}/" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
endforeach()
install(EXPORT zcsr_toolsTargets
  FILE zcsr_toolsTargets.cmake
  NAMESPACE zcsr::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/zcsr_tools)
configure_package_config_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/zcsr_toolsConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/zcsr_toolsConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/zcsr_tools)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/zcsr_toolsConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion)
install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/zcsr_toolsConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/zcsr_toolsConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/zcsr_tools)

add_test(NAME layer_boundary
    COMMAND ${CMAKE_COMMAND} -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_layer_boundary.cmake")

# Optional Python contract tests for the offline asset pipeline. Python3 is an
# optional dependency: when the interpreter is absent the CTest entry is an
# explicit SKIP (echo + SKIP_RETURN_CODE 0), never counted as a pass.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME asset_pipeline_python
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s "${CMAKE_CURRENT_SOURCE_DIR}/common/zcsr_asset_pipeline/tests"
      -t "${CMAKE_CURRENT_SOURCE_DIR}/common"
      -v)
  set_tests_properties(asset_pipeline_python PROPERTIES
    LABELS "python;asset_pipeline;fast"
    ENVIRONMENT "PYTHONPATH=${CMAKE_CURRENT_SOURCE_DIR}/common")
else()
  add_test(NAME asset_pipeline_python
    COMMAND ${CMAKE_COMMAND} -E echo
      "SKIPPED [python]: Python3 Interpreter not found; asset pipeline Python tests skipped")
  set_tests_properties(asset_pipeline_python PROPERTIES
    SKIP_RETURN_CODE 0
    TIMEOUT 3
    LABELS "skip;python;asset_pipeline")
  message(STATUS "CTest asset_pipeline_python registered as SKIPPED: Python3 Interpreter not found")
endif()
