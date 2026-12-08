# Render backends

This document describes the backend names exposed by `EngineSettings::getPossibleRenderBackends()`:

```cpp
"SDL", "OpenGL", "OpenGL_CORE", "GLES2",
"OpenGL_43", "GLES_31", "DUMMY_NULL", "DUMMY_SURFACE"
```

The eight names fall into three families:

| Family | Backends | Nature |
| --- | --- | --- |
| Legacy | `SDL`, `OpenGL` | The original pre-GLCore backends |
| GLCore (shader-based) | `OpenGL_CORE`, `GLES2`, `OpenGL_43`, `GLES_31` | Four profiles of one shared `RenderBackendGL` shell |
| Headless | `DUMMY_NULL`, `DUMMY_SURFACE` | No window; used by tests and tooling |

The GLCore family is documented in more depth in [glcore-backends.md](glcore-backends.md).

## Are SDL and OpenGL the "old" ones?

Yes, with one nuance.

- `SDL` and `OpenGL` are the two legacy backends that predate the GLCore family;
  `glcore-backends.md` itself calls them "the legacy SDL/OpenGL backends".
- `OpenGL` is the genuinely legacy path: a fixed-function, compatibility-profile
  GL 3.0 context using GLEW. It is what the shader-based backends supersede.
- `SDL` is also old relative to GLCore, but it is not deprecated: it is always
  compiled, always listed, and is the fallback when a backend name does not
  resolve. It is the portable safety net.
- Everything added since (`OpenGL_CORE`, `GLES2`, `OpenGL_43`, `GLES_31`) is the
  modern shader-based implementation, and the two dummy backends (`DUMMY_NULL`,
  `DUMMY_SURFACE`) are headless test/tooling backends rather than display
  backends.

## Backend descriptions

Each backend is described in exactly five sentences.

### SDL

`RenderBackendSDL` is the SDL3 2D-renderer backend: it creates an `SDL_Renderer` on the application's SDL window and performs every draw through SDL's render API. Its images are `SDLImage` objects backed by SDL textures, and it implements the full `RenderBackend` interface with SDL calls for primitives, clipping, blending, render targets and GUI geometry. It is always compiled and always offered in the settings list, and it is the fallback for uncompiled backend names and for settings entries that fail to resolve. Together with the legacy OpenGL backend it predates the shader-based GLCore family, but it is not deprecated, because it is the portable safety net that works wherever SDL can create a window. Its feature ceiling is whatever the chosen SDL renderer exposes, so GL-only capabilities such as depth-buffer or stencil control are best-effort rather than guaranteed.

### OpenGL

`RenderBackendOpenGL` is FIFE's original OpenGL backend, built on GLEW and a compatibility-profile OpenGL 3.0 context created through SDL. It uses the fixed-function pipeline and client-side vertex arrays rather than shaders, and its images are `GLImage` textures. It is compiled when `ENABLE_OPENGL` is on and is always listed in the settings, but it is the legacy path that the GLCore backends supersede. It remains useful as a compatibility baseline for older drivers and as coverage for the legacy texture-upload and GL state code. Because it runs in a compatibility profile, deprecated entry points still work, which is exactly what this backend relies on.

### OpenGL_CORE

`RenderBackendGLCore` is the Tier A desktop shader backend: it runs the shared `RenderBackendGL` shell with `makeCore33Config()`, requesting a 3.3 core-profile desktop context. Its shaders are GLSL 330, loaded through the desktop glad loader, with GLEW confined to the shell translation unit. The profile supports instancing and `GL_TEXTURE_MAX_LEVEL`, but not compute shaders or shader storage buffers. It is enabled by default (`ENABLE_OPENGL_CORE=ON`), is mutually exclusive with GLES2 in one build, and requires `ENABLE_OPENGL`. It creates `GLCoreImage` images and renders through batched indexed triangles, a state cache, FBO render targets and GUI geometry, as detailed in [glcore-backends.md](glcore-backends.md).

### GLES2

`RenderBackendGLES2` is the Tier A OpenGL ES shader backend: it runs the same `RenderBackendGL` shell with `makeES2Config()`, requesting an ES 2.0 context. Its shaders are ESSL 100, loaded through the ES glad loader, and it never uses GLEW for GL calls. ES 2.0 lacks core VAO support, `GL_TEXTURE_MAX_LEVEL` and core instancing (instancing is probed through ANGLE/EXT extensions), so those paths degrade or fall back while filtering and mipmapping still follow the shared texture policy. It is off by default (`ENABLE_OPENGL_ES2=OFF`), requires `ENABLE_OPENGL`, and is mutually exclusive with OpenGL_CORE. It creates `GLCoreImage` images and shares the whole renderer implementation with the desktop shader backends, so only the context, loader, shader dialect and capability floor differ.

### OpenGL_43

`RenderBackendGL43` is a Tier B desktop shader backend that runs the shared shell with `makeCore43Config()`, requesting a 4.3 core-profile context. Its shaders are GLSL 430, loaded through the desktop glad loader. Compared with OpenGL_CORE it exposes compute-shader and shader-storage-buffer capabilities, alongside instancing and `GL_TEXTURE_MAX_LEVEL`. It is off by default, requires `ENABLE_OPENGL` plus a Tier A option (`ENABLE_OPENGL_CORE` on the desktop side), and cannot be combined with GLES2. It creates `GLCoreImage` images and currently shares the same batched drawing pipeline as the other GLCore backends, with the extra capabilities available for future use.

### GLES_31

`RenderBackendGLES31` is a Tier B OpenGL ES shader backend that runs the shared shell with `makeES31Config()`, requesting an ES 3.1 context. Its shaders are ESSL 310, loaded through the ES glad loader. Compared with GLES2 it gains compute-shader and shader-storage-buffer capabilities, core instancing and `GL_TEXTURE_MAX_LEVEL`, while still relying on the shared texture policy for filtering and mipmapping. It is off by default, requires `ENABLE_OPENGL` plus a Tier A option (`ENABLE_OPENGL_ES2` on the ES side), and cannot be combined with OpenGL_CORE. It creates `GLCoreImage` images and shares the `RenderBackendGL` implementation with the other shader backends, making it the modern mobile profile of the family.

### DUMMY_NULL

`RenderBackendNull` (`DUMMY_NULL`) is a pure headless backend that deliberately does not initialize SDL video and creates no window and no screen surface. All draw calls fall back to the no-op implementations in `RenderBackendDummy`, so nothing is rasterized, and `captureScreen()` has no surface to read. It still reports the configured width, height and area, and `createImage()` returns `DummyImage` instances for CPU-side image work. It is always compiled and always listed, and it is the cheapest option for logic, trigger and engine-lifecycle tests that never inspect pixels. Selecting `DUMMY_NULL` marks the engine as headless, which skips display enumeration and window creation.

### DUMMY_SURFACE

`RenderBackendSurface` (`DUMMY_SURFACE`) is the pixel-producing headless backend: it allocates an offscreen RGBA8888 `SDL_Surface` and wraps it in a software `SDL_Renderer` created with `SDL_CreateSoftwareRenderer`, without a window or SDL video initialization. It implements the drawing primitives for real, including pixels, lines, thick lines, polylines, Bezier curves, filled triangles, rectangles, circles, circle segments and alpha/color-modulated image blits. Render targets are supported through a target texture with readback on detach, and `captureScreen()` can read the result back and save it as PNG. `endFrame()` only flushes the software renderer and never presents anything, so output is deterministic and well suited to golden-image tests. It also returns `DummyImage` images and reports the configured geometry, and it is always compiled and listed.

## DUMMY_NULL vs DUMMY_SURFACE: the exact difference

Both derive from `RenderBackendDummy`, both are windowless, both report the configured
geometry, both hand out `DummyImage` instances, and neither initializes the SDL video
subsystem. The difference is whether there is an actual surface to draw into:

| Aspect | `DUMMY_NULL` (`RenderBackendNull`) | `DUMMY_SURFACE` (`RenderBackendSurface`) |
| --- | --- | --- |
| SDL video init | No, deliberately | No (inherited no-op) |
| Window | None | None |
| Screen surface | None | Offscreen RGBA8888 `SDL_Surface` at the configured size |
| Renderer | None | SDL software renderer over that surface |
| Drawing primitives | All no-ops (base class) | Real software rasterization |
| Images | `DummyImage` | `DummyImage` |
| Render targets | No-op | Target texture with readback on detach |
| `captureScreen()` | No-op (no surface) | Reads back and writes PNG (optionally scaled) |
| `endFrame()` | Base implementation only | Flushes the software renderer, then base |
| Intended use | Fastest headless logic/lifecycle tests | Deterministic pixel and golden-image tests |

In short: `DUMMY_NULL` is "headless with no output at all", while `DUMMY_SURFACE` is
"headless with real, inspectable software-rendered output". The surface backend exists
so tests and tools can verify actual pixels without a display, GL context or window.

`DUMMY_NULL` and `DUMMY_SURFACE` are headless backends for development and CI.
They should be filtered out of the list of backends in any user-facing UI (settings dialog),
but they are still _validSettings, they should not be shown to users and they should
not be used in production builds.

## The GLCore family: one shell, four profiles

`OpenGL_CORE`, `GLES2`, `OpenGL_43` and `GLES_31` are all `RenderBackendGL`, differing
only in their `GLContextConfig` (profile, requested version) and the compile-time loader
and shader dialect. `RenderBackendGL` itself inherits from `RenderBackendDummy`, which is
why the shader backends also carry no SDL window or screen surface of their own; the
`Window` object owns the window and the backend attaches to it.

| Backend | Context requested | Shader dialect | Loader family | Instancing | `GL_TEXTURE_MAX_LEVEL` | Compute / SSBO | CMake option (default) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `OpenGL_CORE` | GL 3.3 core | GLSL 330 | desktop glad | Yes | Yes | No | `ENABLE_OPENGL_CORE` (ON) |
| `GLES2` | GLES 2.0 | ESSL 100 | ES glad | Extension-probed | No | No | `ENABLE_OPENGL_ES2` (OFF) |
| `OpenGL_43` | GL 4.3 core | GLSL 430 | desktop glad | Yes | Yes | Yes | `ENABLE_OPENGL_43` (OFF) |
| `GLES_31` | GLES 3.1 | ESSL 310 | ES glad | Yes | Yes | Yes | `ENABLE_OPENGL_ES31` (OFF) |

Notes:

- One glad loader is compiled per build, so the desktop family (`OpenGL_CORE`,
  `OpenGL_43`) and the ES family (`GLES2`, `GLES_31`) cannot be mixed. Tier B
  profiles additionally require a Tier A option of the same family.
- The compute-shader and shader-storage-buffer capabilities are exposed by the
  4.3 / 3.1 profiles but are not yet consumed by the renderer; only the instancing
  capability is currently queried in the drawing code.
- Image creation for all four is `GLCoreImage`; the legacy backends use `SDLImage`
  (SDL) and `GLImage` (OpenGL), and the headless backends use `DummyImage`.

## Selection, fallback and name predicates

- `EngineSettings::getPossibleRenderBackends()` always lists `SDL`, `OpenGL`,
  `DUMMY_NULL` and `DUMMY_SURFACE`; the four GLCore names appear only when their
  build option was compiled in.
- `EngineSettings::setRenderBackend()` silently falls back to `SDL` for an unknown
  name (the warning in that path is commented out).
- `Engine::init()` special-cases the two dummy names first (marking the engine
  headless), then dispatches on the backend name. An uncompiled GLCore name logs a
  warning and falls back to `SDL`; an unknown or empty name goes to `OpenGL` when it
  is compiled and to `SDL` otherwise.
- `resolveCompiledBackendName()` applies the same warn-and-fall-back-to-`SDL` rule.
- The backend-name predicates in `glcore_names.cpp` preserve the historical
  truth table, including the dummy asymmetry: `isGlDepthBackend()` is true only for
  the five GL names, but `usesOpenGLRenderTargetClip()` and
  `usesGLRgba32UploadFormat()` are true for everything except `SDL`, so the dummy
  backends are treated as "OpenGL-like" by those two checks even though they are not
  GL backends. `bindsColorLikeSDL()` is true only for `SDL`.
