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
  model/test_particle_cpu_authority.cpp
  video/test_alpha_dilation.cpp
  video/test_texture_params.cpp
  video/test_image_mipmap_cap.cpp
  video/test_texture_region.cpp
  loaders/test_atlas.cpp
  loaders/test_percent_done_callback.cpp
  video/test_atlasbook.cpp
  video/test_atlas_tile.cpp
  video/test_asset_resolver.cpp
  audio/test_audio_bus.cpp
  audio/test_audio_memory.cpp
  audio/test_audio_queue.cpp
  audio/test_audio_gain.cpp
  audio/test_audio_sync.cpp
  audio/test_audio_duck.cpp
  audio/test_crossfadeplayer.cpp
  audio/test_duckmixer.cpp
  audio/test_soundqueue.cpp
  audio/test_soundemitter.cpp
  audio/test_soundclip.cpp
  audio/test_soundclipmanager.cpp
  audio/test_soundmanager.cpp
  audio/test_actionaudio.cpp
  audio/test_effects.cpp
  audio/test_soundsource.cpp
  vfs/test_dat1.cpp
  vfs/test_dat2.cpp
  video/test_renderbackend_dummy.cpp
  controller/test_enginesettings.cpp
  controller/test_engine_log.cpp
  controller/test_engine_nested_pump.cpp
  controller/test_engine_changelisteners.cpp
  controller/test_hotreload_renderloop.cpp
  eventchannel/test_event_touch.cpp
  eventchannel/test_eventmanager.cpp
  eventchannel/test_joystickmanager.cpp
  util/test_fife_math.cpp
  gui/test_gui.cpp
  gui/test_console_hotreload.cpp
  video/test_imagepool.cpp
  video/test_images.cpp
  video/test_glcore_heightmap_depth.cpp
  video/test_glimage_texture.cpp
  eventchannel/test_key.cpp
  util/test_logger.cpp
  util/test_matrix.cpp
  util/test_point.cpp
  util/test_rect.cpp
  util/test_sharedptr.cpp
  util/test_timemanager.cpp
  model/test_trigger_distance.cpp
  model/test_trigger_events.cpp
  video/test_text_layout.cpp
  util/test_utf.cpp
  vfs/test_vfs.cpp
  vfs/test_zip.cpp
  model/test_multicell_blocking.cpp
  model/test_map_layer_changelisteners.cpp
  pathfinder/test_multicell_pathfinding.cpp
  pathfinder/test_route_follow.cpp
  view/test_pathrenderer.cpp
  model/test_particle_attachment.cpp
  model/test_particle_dummy.cpp
  model/test_particle_emitter.cpp
  model/test_particle_manager.cpp
  view/test_particle_renderer.cpp
  model/test_renderernode.cpp
  video/test_font_types.cpp
  video/test_font_face.cpp
  video/test_font_instance.cpp
  video/test_font_definition_loader.cpp
  video/test_font_manager.cpp
  video/test_text_wrap.cpp
  video/test_textrenderpool.cpp
  video/test_window.cpp
  view/test_speechbubble.cpp
  debug/test_renderdoc_debugger.cpp
  debug/test_diagnostics_manager.cpp
  video/test_source_primitives.cpp
)

if(ENABLE_OPENGL_CORE OR ENABLE_OPENGL_ES2)
  list(APPEND FIFE_CORE_TEST_SOURCES
    video/test_glcore_atlas.cpp
    video/test_glcore_buffers.cpp
    video/test_glcore_context.cpp
    video/test_glcore_es2.cpp
    video/test_glcore_es2_render.cpp
    video/test_glcore_features.cpp
    gui/test_glcore_gui.cpp
    video/test_glcore_hooks.cpp
    video/test_glcore_image.cpp
    video/test_glcore_primitives.cpp
    video/test_glcore_selection.cpp
    video/test_glcore_shaders.cpp
    video/test_glcore_state.cpp
    video/test_glcore_texture_policy.cpp
    video/test_glcore_texture_upload.cpp
    video/test_glcore_validation.cpp
  )
endif()

if(ENABLE_OPENGL_CORE OR ENABLE_OPENGL_ES2 OR ENABLE_OPENGL_43 OR ENABLE_OPENGL_ES31)
  list(APPEND FIFE_CORE_TEST_SOURCES
    video/test_modern_gl_backend_names.cpp
    video/test_modern_gl_capabilities.cpp
    video/test_modern_gl_shader_dialects.cpp
    video/test_particle_batches.cpp
  )
endif()

if(ENABLE_MOVIE)
  list(APPEND FIFE_CORE_TEST_SOURCES video/test_movie.cpp)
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
    ${CMAKE_CURRENT_SOURCE_DIR}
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
