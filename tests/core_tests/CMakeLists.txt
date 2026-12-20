#------------------------------------------------------------------------------
#                              FIFE C++ Tests
#------------------------------------------------------------------------------

message(STATUS "---------------------------------------------------------------")
message(STATUS "[ 🛠️ ] Building FIFE Tests")
message(STATUS "---------------------------------------------------------------")

find_package(Catch2 CONFIG REQUIRED)

if(NOT TARGET fife_lib)
  message(FATAL_ERROR "The fife tests require target 'fife_lib'. Configure with -DBUILD_LIBRARY=ON when enabling tests.")
endif()

set(
  FIFE_CORE_TEST_SOURCES
  test_particle_cpu_authority.cpp
  test_alpha_dilation.cpp
  test_texture_params.cpp
  test_image_mipmap_cap.cpp
  test_texture_region.cpp
  test_atlas.cpp
  test_atlasbook.cpp
  test_atlas_tile.cpp
  test_asset_resolver.cpp
  test_audio_bus.cpp
  test_audio_memory.cpp
  test_audio_queue.cpp
  test_audio_gain.cpp
  test_audio_sync.cpp
  test_audio_duck.cpp
  test_crossfadeplayer.cpp
  test_duckmixer.cpp
  test_soundqueue.cpp
  test_soundemitter.cpp
  test_soundclip.cpp
  test_soundclipmanager.cpp
  test_soundmanager.cpp
  test_actionaudio.cpp
  test_effects.cpp
  test_dat1.cpp
  test_dat2.cpp
  test_renderbackend_dummy.cpp
  test_enginesettings.cpp
  test_engine_log.cpp
  test_event_touch.cpp
  test_fife_math.cpp
  test_gui.cpp
  test_imagepool.cpp
  test_images.cpp
  test_glimage_texture.cpp
  test_key.cpp
  test_logger.cpp
  test_matrix.cpp
  test_point.cpp
  test_rect.cpp
  test_sharedptr.cpp
  test_trigger_distance.cpp
  test_trigger_events.cpp
  test_text_layout.cpp
  test_utf.cpp
  test_vfs.cpp
  test_zip.cpp
  test_multicell_blocking.cpp
  test_multicell_pathfinding.cpp
  test_route_follow.cpp
  test_pathrenderer.cpp
  test_particle_attachment.cpp
  test_particle_dummy.cpp
  test_particle_emitter.cpp
  test_particle_manager.cpp
  test_particle_renderer.cpp
  test_renderernode.cpp
  test_font_types.cpp
  test_font_face.cpp
  test_font_instance.cpp
  test_font_definition_loader.cpp
  test_font_manager.cpp
  test_text_wrap.cpp
  test_textrenderpool.cpp
  test_window.cpp
  test_speechbubble.cpp
  test_renderdoc_debugger.cpp
  test_diagnostics_manager.cpp
  test_source_primitives.cpp
)

if(ENABLE_OPENGL_CORE OR ENABLE_OPENGL_ES2)
  list(APPEND FIFE_CORE_TEST_SOURCES
    test_glcore_atlas.cpp
    test_glcore_buffers.cpp
    test_glcore_context.cpp
    test_glcore_es2.cpp
    test_glcore_es2_render.cpp
    test_glcore_features.cpp
    test_glcore_gui.cpp
    test_glcore_hooks.cpp
    test_glcore_image.cpp
    test_glcore_primitives.cpp
    test_glcore_selection.cpp
    test_glcore_shaders.cpp
    test_glcore_state.cpp
    test_glcore_texture_policy.cpp
    test_glcore_texture_upload.cpp
    test_glcore_validation.cpp
  )
endif()

if(ENABLE_OPENGL_CORE OR ENABLE_OPENGL_ES2 OR ENABLE_OPENGL_43 OR ENABLE_OPENGL_ES31)
  list(APPEND FIFE_CORE_TEST_SOURCES
    test_modern_gl_backend_names.cpp
    test_modern_gl_capabilities.cpp
    test_modern_gl_shader_dialects.cpp
    test_particle_batches.cpp
  )
endif()

if(ENABLE_MOVIE)
  list(APPEND FIFE_CORE_TEST_SOURCES test_movie.cpp)
endif()

message(STATUS "All tests are linked into a single executable `all_tests`.")

add_executable(all_tests ${FIFE_CORE_TEST_SOURCES})

target_compile_definitions(all_tests PRIVATE FIFE_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

# Windows: make the test executable PerMonitorV2 DPI-aware. This only applies
# to the host .exe; the FIFE library is a DLL and cannot set process DPI
# awareness. No-op on other platforms.
fife_embed_windows_dpi_manifest(all_tests)

# Include directories for FIFE headers
target_include_directories(all_tests
  PRIVATE
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/fife
    ${CMAKE_CURRENT_BINARY_DIR}/src
)

# Link the fife implementation - use object files for coverage on Linux
if(MSVC)
  # on MSVC link the public library target
  target_link_libraries(all_tests PRIVATE fife::fife)
else()
  # Use object files for coverage on Linux
  target_link_libraries(all_tests PRIVATE $<TARGET_OBJECTS:fife_lib>)
endif()

target_link_libraries(
  all_tests
    PRIVATE
      fife_options
      Catch2::Catch2WithMain
      PNG::PNG
      ZLIB::ZLIB
      ${PNG_LIBRARIES}
      Ogg::ogg
      Vorbis::vorbis
      Vorbis::vorbisfile
      Vorbis::vorbisenc
      OpenAL::OpenAL
      tinyxml2::tinyxml2
      $<$<BOOL:${ENABLE_LOGGING}>:spdlog::spdlog>
      utf8cpp::utf8cpp
      $<TARGET_NAME_IF_EXISTS:SDL3::SDL3main>
      $<TARGET_NAME_IF_EXISTS:SDL3::SDL3>
      $<IF:$<TARGET_EXISTS:SDL3_image::SDL3_image>,SDL3_image::SDL3_image,SDL3_image::SDL3_image-static>
      $<IF:$<TARGET_EXISTS:SDL3_ttf::SDL3_ttf>,SDL3_ttf::SDL3_ttf,SDL3_ttf::SDL3_ttf-static>
)

if(ENABLE_OPENGL)
  target_link_libraries(all_tests PRIVATE ${OPENGL_gl_LIBRARY} GLEW::GLEW)
endif()

if(ENABLE_TRACY)
  target_compile_definitions(all_tests PRIVATE FIFE_ENABLE_TRACY=1 TRACY_ENABLE=1)
  target_link_libraries(all_tests PRIVATE ${FIFE_TRACY_TARGET})
endif()

if(ENABLE_FIFEGUI)
  target_link_libraries(all_tests PRIVATE fifechan::fifechan)
  if(TARGET fifechan::fifechan_sdl3)
    target_link_libraries(all_tests PRIVATE fifechan::fifechan_sdl3)
  endif()
  if(TARGET fifechan::fifechan_opengl)
    target_link_libraries(all_tests PRIVATE fifechan::fifechan_opengl)
  endif()
endif()

# Copy test resources to the build directory
set(RESOURCES_SRC_DIR "${CMAKE_SOURCE_DIR}/tests/data")
set(RESOURCES_DST_DIR "${CMAKE_CURRENT_BINARY_DIR}/tests/data")
set(LOGO_SRC_DIR "${CMAKE_SOURCE_DIR}/docs/logo")
set(LOGO_DST_DIR "${CMAKE_CURRENT_BINARY_DIR}/docs/logo")

if(NOT EXISTS "${RESOURCES_DST_DIR}")
  file(MAKE_DIRECTORY "${RESOURCES_DST_DIR}")
endif()

file(GLOB_RECURSE RESOURCE_FILES "${RESOURCES_SRC_DIR}/*")
foreach(file IN LISTS RESOURCE_FILES)
  file(RELATIVE_PATH rel_path "${RESOURCES_SRC_DIR}" "${file}")
  get_filename_component(target_dir "${RESOURCES_DST_DIR}/${rel_path}" DIRECTORY)
  if(NOT EXISTS "${target_dir}")
    file(MAKE_DIRECTORY "${target_dir}")
  endif()
  if(NOT EXISTS "${RESOURCES_DST_DIR}/${rel_path}")
    file(COPY "${file}" DESTINATION "${target_dir}")
  endif()
endforeach()

file(MAKE_DIRECTORY "${LOGO_DST_DIR}")
if(EXISTS "${LOGO_SRC_DIR}/FIFE_small_c3.png" AND NOT EXISTS "${LOGO_DST_DIR}/FIFE_small_c3.png")
  file(COPY "${LOGO_SRC_DIR}/FIFE_small_c3.png" DESTINATION "${LOGO_DST_DIR}")
endif()

# All C++ tests live in one all_tests binary; these entries select subsets of it via Catch2 tags.
# all_tests_dummy runs only tests tagged [dummy], i.e. the headless tests that construct RenderBackendNull/Surface directly.
# It is a tag filter, not a backend switch: SDL/OpenGL tests keep their real backends and are not in this subset.
# CI uses it for the normal Linux jobs so they need no display server, window, or GL context; the GL job still runs all_tests under Xvfb.
# The dummy label also allows running the same subset locally with ctest -L dummy.
add_test(NAME all_tests COMMAND all_tests)
set_tests_properties(all_tests PROPERTIES LABELS core WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

add_test(NAME all_tests_dummy COMMAND all_tests "[dummy]")
set_tests_properties(all_tests_dummy PROPERTIES LABELS dummy WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

# Add runtime DLL directories to PATH for Windows CTest runs. What a shitshow...
if(WIN32)
  set(_FIFE_TEST_RUNTIME_DLL_DIRS
    "${PROJECT_BINARY_DIR}"
    "${PROJECT_SOURCE_DIR}/out/fife-dependencies/${VCPKG_TARGET_TRIPLET}/install/bin"
    "${PROJECT_SOURCE_DIR}/out/fife-dependencies/${VCPKG_TARGET_TRIPLET}/install/lib"
  )
  if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
    list(APPEND _FIFE_TEST_RUNTIME_DLL_DIRS
      "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/$<IF:$<CONFIG:Debug>,debug/bin,bin>"
    )
  endif()

  set(_FIFE_TEST_RUNTIME_ENVIRONMENT_MODIFICATION)
  foreach(_runtime_dll_dir IN LISTS _FIFE_TEST_RUNTIME_DLL_DIRS)
    list(APPEND _FIFE_TEST_RUNTIME_ENVIRONMENT_MODIFICATION
      "PATH=path_list_prepend:${_runtime_dll_dir}"
    )
  endforeach()
  set_tests_properties(all_tests all_tests_dummy PROPERTIES
    ENVIRONMENT_MODIFICATION "${_FIFE_TEST_RUNTIME_ENVIRONMENT_MODIFICATION}"
  )
endif()

set_target_properties(all_tests PROPERTIES
  CXX_STANDARD 20
  CXX_STANDARD_REQUIRED ON
)
