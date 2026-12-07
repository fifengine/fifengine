// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

#include "glcore_test_env.h"
#include "util/base/exception.h"
#include "video/atlas_tile.h"
#include "video/dummy/dummyimage.h"
#include "video/glcore/glcoreimage.h"
#include "video/glcore/renderbackendgl.h"
#include "video/window/window.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

TEST_CASE("GLCore copySubimage copies pixels and regenerates once per batch", "[glcore][atlas]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::RenderBackendGL backend({0, 0, 0, 255}, glcore_test::testContextConfig(), "atlas");
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("atlas", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_BILINEAR);
    backend.setMipmappingEnabled(true);

    FIFE::GLCoreImage page(std::vector<uint8_t>(64 * 64 * 4, 0).data(), 64, 64);
    page.setMipmapLevelCap(std::numeric_limits<uint32_t>::max());
    page.invalidate(); // re-upload with the cap applied
    auto const afterUpload = page.mipmapGenerationCount();

    uint8_t red[2 * 2 * 4];
    std::fill(std::begin(red), std::end(red), uint8_t{0});
    for (size_t i = 0; i < 4; ++i) {
        red[i * 4 + 0] = 255;
        red[i * 4 + 3] = 255;
    }

    // DummyImage's copy constructor would share the raw SDL_Surface and
    // double-free it. Construct a fresh image from the pixel buffer per copy.
    page.copySubimage(4, 4, std::make_shared<FIFE::DummyImage>(red, 2, 2));
    page.copySubimage(8, 4, std::make_shared<FIFE::DummyImage>(red, 2, 2));
    page.copySubimage(12, 4, std::make_shared<FIFE::DummyImage>(red, 2, 2));
    CHECK(page.mipmapGenerationCount() == afterUpload);

    page.forceLoadInternal();
    CHECK(page.mipmapGenerationCount() == afterUpload + 1);

    page.copySubimage(16, 4, std::make_shared<FIFE::DummyImage>(red, 2, 2));
    CHECK(page.mipmapGenerationCount() == afterUpload + 1);
    page.forceLoadInternal();
    CHECK(page.mipmapGenerationCount() == afterUpload + 2);

#if !defined(HAVE_OPENGL_ES2) && !defined(HAVE_OPENGLES_31)
    glBindTexture(GL_TEXTURE_2D, page.texture());
    std::vector<uint8_t> read(64 * 64 * 4, 0);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, read.data());
    auto const at = [&](uint32_t x, uint32_t y) {
        return &read[(y * 64 + x) * 4];
    };
    CHECK(at(4, 4)[0] == 255);
    CHECK(at(4, 4)[3] == 255);
#endif
}

TEST_CASE("GLCore copySubimage does not regenerate when mipmapping is off", "[glcore][atlas]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::RenderBackendGL backend({0, 0, 0, 255}, glcore_test::testContextConfig(), "atlas");
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("atlas", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_BILINEAR);
    backend.setMipmappingEnabled(false);

    FIFE::GLCoreImage page(std::vector<uint8_t>(64 * 64 * 4, 0).data(), 64, 64);
    auto const before = page.mipmapGenerationCount();
    uint8_t red[4]{255, 0, 0, 255};
    page.copySubimage(4, 4, std::make_shared<FIFE::DummyImage>(red, 1, 1));
    page.forceLoadInternal();
    CHECK(page.mipmapGenerationCount() == before);
}

TEST_CASE("GLCore shared atlas registration keeps regeneration deferred", "[glcore][atlas]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::RenderBackendGL backend({0, 0, 0, 255}, glcore_test::testContextConfig(), "atlas");
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("atlas", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_BILINEAR);
    backend.setMipmappingEnabled(true);

    auto page = std::make_shared<FIFE::GLCoreImage>(std::vector<uint8_t>(64 * 64 * 4, 0).data(), 64, 64);
    page->setMipmapLevelCap(2);
    page->invalidate();
    page->setState(FIFE::IResource::RES_LOADED); // ImageManager pages are loaded; avoids load() in useSharedImage()
    auto const afterUpload = page->mipmapGenerationCount();

    uint8_t red[4]{255, 0, 0, 255};
    page->copySubimage(4, 4, std::make_shared<FIFE::DummyImage>(red, 1, 1));
    page->copySubimage(8, 4, std::make_shared<FIFE::DummyImage>(red, 1, 1));

    FIFE::GLCoreImage glyph; // no loader, no texture
    glyph.useSharedImage(page, FIFE::Rect(4, 4, 1, 1));
    CHECK(page->mipmapGenerationCount() == afterUpload); // registration must not regenerate

    glyph.forceLoadInternal();
    // Core ES2 cannot clamp a partial chain, so a capped page is not mipmapped
    // and the deferred regeneration never runs there.
    uint32_t const expectedRegenerations = backend.supportsTextureMaxLevel() ? 1U : 0U;
    CHECK(page->mipmapGenerationCount() == afterUpload + expectedRegenerations);
}

TEST_CASE("GLCore atlas page stores padded tiles with a gutter mip cap", "[glcore][atlas]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::RenderBackendGL backend({0, 0, 0, 255}, glcore_test::testContextConfig(), "atlas");
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("atlas", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_BILINEAR);
    backend.setMipmappingEnabled(true);

    FIFE::GLCoreImage page(std::vector<uint8_t>(64 * 64 * 4, 0).data(), 64, 64);
    page.setMipmapLevelCap(2);
    page.invalidate();

    SDL_Surface* source = SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(source != nullptr);
    auto* src = static_cast<uint32_t*>(source->pixels);
    src[0]    = 0xFF0000FFU;
    src[1]    = 0xFF0000FFU;
    src[2]    = 0xFF0000FFU;
    src[3]    = 0xFF0000FFU;

    SDL_Surface* tile = FIFE::buildPaddedAtlasTile(source, 4);
    SDL_DestroySurface(source);
    REQUIRE(tile != nullptr);

    // DummyImage takes ownership of the padded tile surface.
    page.copySubimage(0, 0, std::make_shared<FIFE::DummyImage>(tile));
    page.forceLoadInternal();

#if !defined(HAVE_OPENGL_ES2) && !defined(HAVE_OPENGLES_31)
    glBindTexture(GL_TEXTURE_2D, page.texture());
    std::vector<uint8_t> read(64 * 64 * 4, 0);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, read.data());
    auto const at = [&](uint32_t x, uint32_t y) {
        return &read[(y * 64 + x) * 4];
    };
    CHECK(at(4, 4)[0] == 255); // content origin
    CHECK(at(4, 4)[3] == 255);
    CHECK(at(0, 0)[0] == 255); // gutter
    CHECK(at(0, 0)[3] == 255);
    CHECK(at(63, 63)[3] == 0); // untouched page area
#endif
}
