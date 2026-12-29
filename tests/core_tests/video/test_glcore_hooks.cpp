// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <array>

#include "glcore_test_env.h"
#include "util/base/exception.h"
#include "video/dummy/renderbackendsurface.h"
#include "video/opengl/renderbackendopengl.h"
#include "video/window/window.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

class CountingSurfaceBackend final : public FIFE::RenderBackendSurface
{
    public:
        using FIFE::RenderBackend::addImageToArray;
        using FIFE::RenderBackend::addImageToArrayZ;
        using FIFE::RenderBackendSurface::RenderBackendSurface;
        int calls       = 0;
        uint32_t lastId = 0;
        void addImageToArray(
            uint32_t id,
            FIFE::Rect const & /*rect*/,
            float const * /*st*/,
            uint8_t /*alpha*/,
            uint8_t const * /*rgba*/) override
        {
            ++calls;
            lastId = id;
        }
};

TEST_CASE("Batching hook defaults fall back to the first texture", "[dummy][glcore][hooks]")
{
    CountingSurfaceBackend backend({.r = 0, .g = 0, .b = 0, .a = 255}, 64, 64);
    FIFE::Rect const rect(0, 0, 8, 8);
    std::array<float, 4> st{0, 0, 1, 1};
    std::array<uint8_t, 4> rgba{255, 255, 255, 255};
    backend.addImageToArray(rect, 11U, st.data(), 22U, st.data(), 255, rgba.data());
    CHECK(backend.calls == 1);
    CHECK(backend.lastId == 11U);
    backend.addImageToArrayZ(33U, rect, 0.5F, st.data(), 255, rgba.data());
    CHECK(backend.calls == 2);
    CHECK(backend.lastId == 33U);
    backend.addImageToArrayZ(rect, 0.5F, 44U, st.data(), 55U, st.data(), 255, rgba.data());
    CHECK(backend.calls == 3);
    CHECK(backend.lastId == 44U);
}

TEST_CASE("Legacy OpenGL backend keeps its batching overrides", "[glcore][hooks]")
{
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        SKIP("OpenGL not available in this environment");
    }
    FIFE::RenderBackendOpenGL backend(SDL_Color{.r = 0, .g = 0, .b = 0, .a = 255});
    backend.init("");
    backend.setWindowObject(&window);
    backend.createMainScreen("glcore-hooks", "");

    FIFE::Rect const rect(0, 0, 8, 8);
    std::array<float, 4> st{0, 0, 1, 1};
    std::array<uint8_t, 4> rgba{255, 255, 255, 255};
    CHECK_NOTHROW(backend.addImageToArrayZ(1U, rect, 0.5F, st.data(), 255, rgba.data()));
    CHECK_NOTHROW(backend.addImageToArrayZ(rect, 0.5F, 1U, st.data(), 2U, st.data(), 255, rgba.data()));
}
