cmake_minimum_required(VERSION 3.16)

add_library(zcsr_debug_overlay STATIC src/overlay.c)
target_include_directories(zcsr_debug_overlay PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
if(ZCSR_ENGINE_INCLUDE)
  target_include_directories(zcsr_debug_overlay PUBLIC $<BUILD_INTERFACE:${ZCSR_ENGINE_INCLUDE}>)
endif()
# The overlay only needs the public zcsr/platform.h API surface; consume the
# engine target instead of compiling platform_common.c/platform_win32.c into tools.
target_link_libraries(zcsr_debug_overlay PUBLIC zcsr_platform)
if(WIN32)
  target_link_libraries(zcsr_debug_overlay PUBLIC user32 gdi32)
endif()
if(APPLE)
  # macOS overlay backend: Objective-C shim over Cocoa. Enabled only on Apple
  # so Windows and Linux builds stay pure C; Linux has no overlay backend.
  enable_language(OBJC)
  target_sources(zcsr_debug_overlay PRIVATE src/overlay_cocoa.m)
  set_source_files_properties(src/overlay_cocoa.m PROPERTIES
      COMPILE_OPTIONS "-fobjc-arc")
  find_library(ZCSR_OVERLAY_COCOA_FRAMEWORK Cocoa)
  if(NOT ZCSR_OVERLAY_COCOA_FRAMEWORK)
    message(FATAL_ERROR "Cocoa framework not found — required for the macOS overlay backend.")
  endif()
  target_link_libraries(zcsr_debug_overlay PUBLIC ${ZCSR_OVERLAY_COCOA_FRAMEWORK})
endif()

add_executable(test_overlay tests/test_overlay.c)
target_link_libraries(test_overlay PRIVATE zcsr_debug_overlay)
add_test(NAME overlay COMMAND test_overlay)

add_executable(test_overlay_integration tests/test_integration.c)
target_link_libraries(test_overlay_integration PRIVATE
    zcsr_debug_overlay
    zcsr_core
    zcsr_hsm
    zcsr_signal)
add_test(NAME overlay_integration COMMAND test_overlay_integration)
