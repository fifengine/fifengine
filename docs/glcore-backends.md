# GLCore backends (OpenGL 3.3 core / OpenGL ES 2.0)

## Build options

- `ENABLE_OPENGL_CORE` — build the `"OpenGL_CORE"` backend (GL 3.3 core profile).
- `ENABLE_OPENGL_ES2` — build the `"GLES2"` backend (OpenGL ES 2.0).

- OpenGL Core (3.3): Works natively on Wayland with LIBGL_ALWAYS_SOFTWARE=true +
GALLIUM_DRIVER=llvmpipe (Mesa's software renderer supports core profile on Wayland).
- OpenGL ES 2.0: Requires Xvfb (X11 virtual framebuffer) because
the EGL/GLES2 implementation in Mesa needs X11 to create an ES2 context.

The two options are mutually exclusive and both require `ENABLE_OPENGL=ON`.
They default to OFF; when neither is set, the shader backend is not compiled
and the legacy SDL/OpenGL backends behave exactly as before.

## Selection

Set the backend name in `EngineSettings::setRenderBackend()` to `"OpenGL_CORE"`
or `"GLES2"`. `EngineSettings::getPossibleRenderBackends()` only lists names
that were compiled in. A stale config naming a backend that was not compiled
logs a warning and falls back to SDL.

## Loader boundary

GLEW and glad are compiled into the same executable but never into the same
translation unit:

- `renderbackendgl.cpp` includes `renderbackend.h` (and therefore GLEW) and
  uses GLEW entry points only.
- Every other `video/glcore/*.cpp` file includes only the generated glad
  header for the active profile.
- Shared headers (`glcore_bridge.h`, `glcore_names.h`, `glcoreimage.h`, …)
  include neither loader.

Both loaders are initialized against the same current SDL GL context:
`GLContext::create()` calls `glcoreLoadProcs()`, and the backend shell calls
`glewInit()`.

## Backend-name behaviour

The four historical string-branch sites use named predicates from
`glcore_names.h` so the dummy-backend asymmetry is preserved exactly. See the
Tier A design doc for the truth table.

## Implemented features

- `changeRenderInfos()` maps data type, blend, depth, stencil and overlay mode
  onto the state cache and per-batch shader uniforms.
- Overlays use the four `OverlayType` modes through the two-texture batching
  hook and the overlay shader program.
- Stencil lighting goes through `GLCoreState::setStencil()`;
  `drawLightPrimitive()` draws an intensity-scaled fill.
- `renderGuiGeometry()` converts indexed `GuiVertex` data into batched
  triangles; `setScalingMode()` recomputes the projection from point/pixel
  sizes.
- Render targets use core FBO entry points; `captureScreen()` reads back to an
  `SDL_Surface` and writes PNG through `Image::saveAsPng()`.
- Window replacement destroys and recreates the context, shaders, draw
  buffers and FBOs.
- `GLCoreImage` implements single-texture, overlay and Z rendering plus
  `updateTexture()`.
- Filtering and mipmapping are honored through the shared texture policy
  (`makeTextureParams()` in `video/texture_params.h`): the filtering enum and
  mipmapping flag map onto min/mag filters, `glGenerateMipmap()` builds the
  chain, and anisotropic filtering is used only when the extension is present
  and reports a maximum above zero. The legacy OpenGL backend uses the same
  policy.
- On desktop GL and GLES 3.x, `GL_TEXTURE_MAX_LEVEL` clamps atlas mip chains to
  the level the gutter still protects (`floor(log2(gutter))`; a 4-texel gutter
  permits levels 0-2). This is a per-page cap set from the smallest gutter on
  the page, because the parameter belongs to the shared texture object.
- Mutable GUI atlas pages regenerate mipmaps once at first use after a copy:
  `copySubimage()` marks the chain dirty and the next texture use regenerates
  it, so a batch of glyph copies costs one regeneration, not one per glyph.
- When filtering or mipmapping is enabled, standalone texture uploads dilate
  transparent-edge RGB into fully transparent texels, removing dark fringes
  around sprites without changing alpha or the stored `Image` surface. Atlas
  pages rely on their packer-extruded gutters instead.

## Test Commands

### OpenGL Core (Wayland native):

export LIBGL_ALWAYS_SOFTWARE=true
export GALLIUM_DRIVER=llvmpipe
export FIFE_GL_REQUIRE_CONTEXT=1
./out/build/clang22-x64-linux-dbg-cov/tests/core_tests/all_tests

### OpenGL ES 2.0 (requires Xvfb):

build-tools/run_glcore_tests.sh

The script runs `out/build/glcore-es2` and `out/build/glcore-core` under
Xvfb with `LIBGL_ALWAYS_SOFTWARE=true`, `GALLIUM_DRIVER=llvmpipe`,
`EGL_PLATFORM=x11` and `FIFE_GL_REQUIRE_CONTEXT=1`. Configure and build both
directories first (see "Build options"); it also accepts two build-directory
arguments.

## Limitations / follow-ups

- ES2 has no core VAO support; `GLCoreVertexArray` and the draw helper set
  attribute state directly. All GL calls for the new backend are made by the
  glad-only `glcore_draw.cpp`; `renderbackendgl.cpp` makes none.
- A real GLES2 context is exercised locally with Mesa llvmpipe under Xvfb:
  `build-tools/run_glcore_tests.sh` (it runs both the ES2 and core build
  directories under Xvfb). The `[glcore][es2][render]` test creates an ES2
  context through SDL, links the ESSL 100 programs, draws a triangle via the
  glad-only helper and verifies pixel readback. Set `FIFE_GL_REQUIRE_CONTEXT=1`
  to turn any missing-context SKIP into a failure; CI does this in the GLCore
  matrix entries. llvmpipe validates the GLES2 API path but not mobile GPU
  vendor drivers.
- GLES2 limitation: core ES2 has no `GL_TEXTURE_MAX_LEVEL`, so the mip chain
  cannot be clamped. Only power-of-two textures with a complete chain are
  mipmapped; NPOT textures and capped atlas pages (the gutter-derived partial
  chain) get no mipmaps there. Filtering still applies to those textures.
- All primitives are now indexed triangles (`GL_TRIANGLES`). The legacy
  `GL_QUADS` draw in `RenderBackendOpenGL::renderWithZTest()` was converted to
  a locally generated index buffer; no non-generated `GL_QUADS`,
  `GL_TRIANGLE_FAN` or `GL_TRIANGLE_STRIP` usage remains in `src/`.
- GLES2 and GL 3.3 core are the floor; compute shaders, instancing and modern
  profile variants are Tier B.
