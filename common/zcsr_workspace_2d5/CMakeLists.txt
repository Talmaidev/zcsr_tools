cmake_minimum_required(VERSION 3.16)
project(zcsr_workspace_2d5 LANGUAGES C)

# Fixed 2.5D light-workspace reference.
#
# Compile-time dependencies actually used by the sources:
#   - engine contract headers (zcsr/gl_render.h, zcsr/input.h, zcsr/light2d*.h,
#     zcsr/sprite.h, zcsr/transform.h, ...) and the engine-bundled glad headers;
#   - runtime shell ABI header zcsr_runtime_shell.h (module callbacks and the
#     mouse-position hook).
#
# Link-time dependencies (engine Light2D/renderer/sprite/input targets and the
# runtime shell) are resolved by the host process that links the module. This
# repository builds no host executable, and the target is intentionally excluded
# from the install package, so no link target is wired here.
add_library(zcsr_workspace_2d5 STATIC
    src/workspace_2d5.c
    src/light_key_contract.c)

target_include_directories(zcsr_workspace_2d5 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_include_directories(zcsr_workspace_2d5 PRIVATE
    ${ZCSR_ENGINE_INCLUDE}
    ${ZCSR_RUNTIME_INCLUDE})

if(ZCSR_ENGINE_INCLUDE)
  get_filename_component(ZCSR_ENGINE_ROOT "${ZCSR_ENGINE_INCLUDE}" DIRECTORY)
  target_include_directories(zcsr_workspace_2d5 PRIVATE
      ${ZCSR_ENGINE_ROOT}/third_party/glad/include)
endif()

# Contract test: link the archive instead of recompiling light_key_contract.c,
# so the contract translation unit is compiled once. The test references only
# the classify/apply entry points, so the demo object file (which carries
# unresolved engine/runtime symbols) is not pulled out of the static archive.
if(ZCSR_ENGINE_INCLUDE)
  add_executable(light_key_contract_test tests/test_light_key_contract.c)
  target_link_libraries(light_key_contract_test PRIVATE zcsr_workspace_2d5)
  target_include_directories(light_key_contract_test PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include
      ${ZCSR_ENGINE_INCLUDE})
  add_test(NAME light_key_contract COMMAND light_key_contract_test)
endif()
