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
# Link-time dependencies: the engine `zcsr_light2d`/renderer/sprite/camera targets are
# linked by the in-repo host test below and by the integrating product host;
# the runtime shell supplies the mouse-position hook. The target is intentionally
# excluded from the install package.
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
# the classify/apply entry points, so the demo object file is not pulled out of
# the static archive.
if(ZCSR_ENGINE_INCLUDE)
  add_executable(light_key_contract_test tests/test_light_key_contract.c)
  target_link_libraries(light_key_contract_test PRIVATE zcsr_workspace_2d5)
  target_include_directories(light_key_contract_test PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include
      ${ZCSR_ENGINE_INCLUDE})
  add_test(NAME light_key_contract COMMAND light_key_contract_test)

  # Host test: references the exported module descriptor and public API surface,
  # so workspace_2d5.o is pulled out of the archive and linked against the real
  # engine targets. The test supplies the shell mouse hook itself and drives the
  # host-independent initializer, public API surface and module wiring. The GL-backed
  # init/frame/shutdown paths remain the integrating host's responsibility.
  add_executable(workspace_2d5_host_test tests/test_workspace_2d5.c)
  target_include_directories(workspace_2d5_host_test PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include
      ${ZCSR_ENGINE_INCLUDE}
      ${ZCSR_RUNTIME_INCLUDE})
  target_link_libraries(workspace_2d5_host_test PRIVATE
      zcsr_workspace_2d5
      zcsr_light2d
      zcsr_glrender
      zcsr_sprite
      zcsr_camera_2_5d)
  add_test(NAME workspace_2d5_host COMMAND workspace_2d5_host_test)
endif()
