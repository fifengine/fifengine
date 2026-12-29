// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <algorithm>
#include <array>
#include <cstdint>

// Platform specific includes
#include "fixture.h"

// 3rd party library includes
#include <SDL3/SDL.h>

#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "video/opengl/glimage.h"
#include "video/opengl/renderbackendopengl.h"
#include "video/window/window.h"

// The legacy OpenGL backend needs a desktop GL context; ES builds only have an
// ES context, where GL_GENERATE_MIPMAP / GL_TEXTURE_MAX_LEVEL are invalid.
#if !defined(HAVE_OPENGL_ES2) && !defined(HAVE_OPENGLES_31)

namespace
{
    // Test-only backend: m_maxAnisotropy is protected, so expose a knob that
    // simulates a context where the anisotropy extension/max is unavailable.
    class TestOpenGLBackend : public FIFE::RenderBackendOpenGL
    {
        public:
            TestOpenGLBackend() : FIFE::RenderBackendOpenGL(SDL_Color{.r = 0, .g = 0, .b = 0, .a = 255})
            {
            }
            void forceMaxAnisotropy(int32_t value)
            {
                m_maxAnisotropy = value;
            }
    };

    // RenderBackend is a DynamicSingleton: exactly one backend may be alive at a
    // time, so each test owns its window, backend and fixture through this RAII
    // helper. Members are destroyed in reverse order (backend, window, fixture).
    struct OpenGLContext
    {
            TestFixture fixture;
            FIFE::Window window;
            TestOpenGLBackend backend;

            OpenGLContext()
            {
                try {
                    window.create(
                        FIFE::WindowSettings{
                            .width = 320, .height = 240, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
                } catch (FIFE::SDLException const &) {
                    SKIP("OpenGL not available in this environment");
                }
                backend.init("");
                backend.setWindowObject(&window);
                try {
                    backend.createMainScreen("FIFE", "");
                } catch (FIFE::SDLException const &) {
                    SKIP("OpenGL not available in this environment");
                }
            }
    };
} // namespace

TEST_CASE("Legacy GLImage applies the shared filter policy", "[opengl][texture]")
{
    OpenGLContext context;
    FIFE::RenderBackendOpenGL& backend = context.backend;
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_TRILINEAR);
    backend.setMipmappingEnabled(true);

    std::array<uint8_t, 64> pixels{}; // 4x4: full chain is levels 0..2
    std::ranges::fill(pixels, uint8_t{255});
    FIFE::GLImage image(pixels.data(), 4, 4);
    image.setMipmapLevelCap(2);
    image.forceLoadInternal();

    backend.bindTexture(image.getTexId());
    GLint value = 0;
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &value);
    CHECK(value == GL_LINEAR_MIPMAP_LINEAR);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, &value);
    CHECK(value == 2);
}

TEST_CASE("Legacy GLImage updateTexture reapplies the filter policy", "[opengl][texture]")
{
    OpenGLContext context;
    FIFE::RenderBackendOpenGL& backend = context.backend;
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_NONE);
    backend.setMipmappingEnabled(true);

    std::array<uint8_t, 64> pixels{}; // 4x4
    std::ranges::fill(pixels, uint8_t{255});
    FIFE::GLImage image(pixels.data(), 4, 4);
    image.forceLoadInternal();

    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_TRILINEAR);
    std::array<uint8_t, 64> updated{};
    std::ranges::fill(updated, uint8_t{128});
    image.updateTexture(updated.data(), 4, 4);

    backend.bindTexture(image.getTexId());
    GLint value = 0;
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &value);
    CHECK(value == GL_LINEAR_MIPMAP_LINEAR);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, &value);
    CHECK(value == GL_LINEAR);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, &value);
    CHECK(value == 2);
}

TEST_CASE("Legacy GLImage falls back when anisotropy is unavailable", "[opengl][texture]")
{
    OpenGLContext context;
    // Call forceMaxAnisotropy(0) after createMainScreen.
    context.backend.forceMaxAnisotropy(0);
    context.backend.setTextureFiltering(FIFE::TEXTURE_FILTER_ANISOTROPIC);
    context.backend.setMipmappingEnabled(true);

    std::array<uint8_t, 16> pixels{};
    std::ranges::fill(pixels, uint8_t{255});
    glGetError();
    FIFE::GLImage image(pixels.data(), 2, 2);
    image.forceLoadInternal();
    CHECK(glGetError() == GL_NO_ERROR);

    context.backend.bindTexture(image.getTexId());
    GLint value = 0;
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &value);
    CHECK(value == GL_LINEAR_MIPMAP_LINEAR);
}

TEST_CASE("Legacy GLImage dilates only when filtering or mipmapping is on", "[opengl][texture][dilation]")
{
    OpenGLContext context;
    FIFE::RenderBackendOpenGL& backend = context.backend;

    std::array<uint8_t, 8> pixels{255, 0, 0, 255, 0, 0, 0, 0};

    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_NONE);
    backend.setMipmappingEnabled(false);
    {
        FIFE::GLImage untouched(pixels.data(), 2, 1);
        untouched.forceLoadInternal();
        backend.bindTexture(untouched.getTexId());
        std::array<uint8_t, 8> read{};
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, read.data());
        CHECK(read.at(4) == 0);
        CHECK(read.at(7) == 0);
    }

    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_BILINEAR);
    {
        FIFE::GLImage dilated(pixels.data(), 2, 1);
        dilated.forceLoadInternal();
        backend.bindTexture(dilated.getTexId());
        std::array<uint8_t, 8> read{};
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, read.data());
        CHECK(read.at(4) == 255);
        CHECK(read.at(5) == 0);
        CHECK(read.at(6) == 0);
        CHECK(read.at(7) == 0);
    }
}

TEST_CASE("Legacy GLImage applies colorkey before dilation", "[opengl][texture][dilation]")
{
    OpenGLContext context;
    FIFE::RenderBackendOpenGL& backend = context.backend;

    // 3x1: opaque colorkey-black, transparent, opaque red. The middle pixel
    // must inherit red from the only surviving opaque seed, not black.
    std::array<uint8_t, 12> pixels{0, 0, 0, 255, 0, 0, 0, 0, 255, 0, 0, 255};
    backend.setColorKeyEnabled(true);
    backend.setColorKey(SDL_Color{.r = 0, .g = 0, .b = 0, .a = 255});
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_BILINEAR);
    backend.setMipmappingEnabled(false);

    FIFE::GLImage image(pixels.data(), 3, 1);
    image.forceLoadInternal();
    backend.bindTexture(image.getTexId());
    std::array<uint8_t, 16> read{}; // padded chunk may be 4x1
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, read.data());
    CHECK(read.at(4) == 255);
    CHECK(read.at(5) == 0);
    CHECK(read.at(6) == 0);
    CHECK(read.at(7) == 0);
    backend.setColorKeyEnabled(false);
}

#endif // desktop GL only
