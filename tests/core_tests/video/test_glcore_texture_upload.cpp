// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "glcore_test_env.h"
#include "util/base/exception.h"
#include "video/glcore/glcoreimage.h"
#include "video/glcore/renderbackendgl.h"
#include "video/window/window.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

namespace
{
    GLint texParam(GLenum name)
    {
        GLint value = 0;
        glGetTexParameteriv(GL_TEXTURE_2D, name, &value);
        return value;
    }
} // namespace

TEST_CASE("GLCore upload applies filtering and mipmapping", "[glcore][texture][upload]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::RenderBackendGL backend({.r = 0, .g = 0, .b = 0, .a = 255}, glcore_test::testContextConfig(), "upload");
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("upload", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }

    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_TRILINEAR);
    backend.setMipmappingEnabled(true);
    std::vector<uint8_t> pixels(static_cast<std::size_t>(64) * 64 * 4, 255);
    FIFE::GLCoreImage image(pixels.data(), 64, 64);
    image.forceLoadInternal();

    glBindTexture(GL_TEXTURE_2D, image.texture());
    CHECK(texParam(GL_TEXTURE_MIN_FILTER) == GL_LINEAR_MIPMAP_LINEAR);
    CHECK(texParam(GL_TEXTURE_MAG_FILTER) == GL_LINEAR);
    CHECK(image.mipmapGenerationCount() == 1);

#ifdef GL_TEXTURE_MAX_LEVEL
    if (backend.supportsTextureMaxLevel()) {
        CHECK(texParam(GL_TEXTURE_MAX_LEVEL) == 6);
    }
#endif
}

TEST_CASE("GLCore upload uses nearest mipmap nearest for pixel art", "[glcore][texture][upload]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::RenderBackendGL backend({.r = 0, .g = 0, .b = 0, .a = 255}, glcore_test::testContextConfig(), "upload");
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("upload", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }

    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_NONE);
    backend.setMipmappingEnabled(true);
    std::vector<uint8_t> pixels(static_cast<std::size_t>(64) * 64 * 4, 255);
    FIFE::GLCoreImage image(pixels.data(), 64, 64);
    image.forceLoadInternal();

    glBindTexture(GL_TEXTURE_2D, image.texture());
    CHECK(texParam(GL_TEXTURE_MIN_FILTER) == GL_NEAREST_MIPMAP_NEAREST);
    CHECK(texParam(GL_TEXTURE_MAG_FILTER) == GL_NEAREST);
}

TEST_CASE("GLCore updateTexture reapplies filtering and regenerates mipmaps", "[glcore][texture][upload]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::RenderBackendGL backend({.r = 0, .g = 0, .b = 0, .a = 255}, glcore_test::testContextConfig(), "upload");
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("upload", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }

    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_NONE);
    backend.setMipmappingEnabled(true);
    std::vector<uint8_t> pixels(static_cast<std::size_t>(8) * 8 * 4, 255);
    FIFE::GLCoreImage image(pixels.data(), 8, 8);
    image.forceLoadInternal();
    uint32_t const generations = image.mipmapGenerationCount();
    CHECK(generations == 1);

    // Same dimensions keep the texture object, so the policy must be
    // reapplied explicitly and the chain regenerated after the upload.
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_TRILINEAR);
    std::vector<uint8_t> updated(static_cast<std::size_t>(8) * 8 * 4, 128);
    image.updateTexture(updated.data(), 8, 8);

    glBindTexture(GL_TEXTURE_2D, image.texture());
    CHECK(texParam(GL_TEXTURE_MIN_FILTER) == GL_LINEAR_MIPMAP_LINEAR);
    CHECK(texParam(GL_TEXTURE_MAG_FILTER) == GL_LINEAR);
    CHECK(image.mipmapGenerationCount() == generations + 1);
}

TEST_CASE("GLCore upload honors an explicit level cap", "[glcore][texture][upload]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::RenderBackendGL backend({.r = 0, .g = 0, .b = 0, .a = 255}, glcore_test::testContextConfig(), "upload");
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("upload", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }

    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_TRILINEAR);
    backend.setMipmappingEnabled(true);
    std::vector<uint8_t> pixels(static_cast<std::size_t>(64) * 64 * 4, 255);
    FIFE::GLCoreImage image(pixels.data(), 64, 64);
    image.setMipmapLevelCap(2);
    image.invalidate(); // the constructor already uploaded with the default cap
    image.forceLoadInternal();

    glBindTexture(GL_TEXTURE_2D, image.texture());
#ifdef GL_TEXTURE_MAX_LEVEL
    if (backend.supportsTextureMaxLevel()) {
        CHECK(texParam(GL_TEXTURE_MAX_LEVEL) == 2);
    }
#endif
}

#if !defined(HAVE_OPENGL_ES2) && !defined(HAVE_OPENGLES_31)
TEST_CASE("GLCore dilation is gated by filtering and mipmapping", "[glcore][texture][dilation]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::RenderBackendGL backend({.r = 0, .g = 0, .b = 0, .a = 255}, glcore_test::testContextConfig(), "upload");
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("upload", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }

    // 2x1 image: red opaque, transparent.
    std::vector<uint8_t> pixels{255, 0, 0, 255, 0, 0, 0, 0};

    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_NONE);
    backend.setMipmappingEnabled(false);
    FIFE::GLCoreImage untouched(pixels.data(), 2, 1);
    untouched.forceLoadInternal();
    glBindTexture(GL_TEXTURE_2D, untouched.texture());
    std::vector<uint8_t> read(8, 0);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, read.data());
    CHECK(read[4] == 0);
    CHECK(read[5] == 0);
    CHECK(read[6] == 0);
    CHECK(read[7] == 0);

    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_BILINEAR);
    FIFE::GLCoreImage dilated(pixels.data(), 2, 1);
    dilated.forceLoadInternal();
    glBindTexture(GL_TEXTURE_2D, dilated.texture());
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, read.data());
    CHECK(read[4] == 255);
    CHECK(read[5] == 0);
    CHECK(read[6] == 0);
    CHECK(read[7] == 0);
}
#endif
