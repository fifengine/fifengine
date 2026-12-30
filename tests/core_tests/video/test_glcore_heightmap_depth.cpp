// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <string>

#include "glcore_test_env.h"
#include "util/base/exception.h"
#include "video/depthmap.h"
#include "video/dummy/dummyimage.h"
#include "video/glcore/glcontext.h"
#include "video/glcore/glcore_bridge.h"
#include "video/glcore/glcore_depth.h"
#include "video/glcore/glcore_draw.h"
#include "video/glcore/glcoreimage.h"
#include "video/glcore/renderbackendgl.h"
#include "video/glcore/shaderloader.h"
#include "video/image.h"
#include "video/window/window.h"
#include <catch2/catch_approx.hpp>      // NOLINT(build/include_alpha)
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

TEST_CASE("Image depth map metadata defaults and assignment", "[video][glcore][depthmap]")
{
    FIFE::ImagePtr image = std::make_shared<FIFE::DummyImage>();

    CHECK_FALSE(image->hasDepthMap());
    CHECK((image->depthOffsetNear() == 0.0F));
    CHECK((image->depthOffsetFar() == 0.0F));

    FIFE::ImagePtr depth = std::make_shared<FIFE::DummyImage>();
    image->setDepthMap(depth, -1.0F, 2.0F);

    CHECK(image->hasDepthMap());
    CHECK((image->depthMap() == depth));
    CHECK((image->depthOffsetNear() == -1.0F));
    CHECK((image->depthOffsetFar() == 2.0F));

    image->setDepthMap(nullptr, 0.0F, 0.0F);
    CHECK_FALSE(image->hasDepthMap());
}

TEST_CASE("computeDepthFromAnchor maps anchor+offset into window", "[video][depthmap]")
{
    CHECK((FIFE::computeDepthFromAnchor(10.0F, 0.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.09F)));
    CHECK((FIFE::computeDepthFromAnchor(10.0F, 1.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.11F)));
}

TEST_CASE("computeDepthFromAnchor clamps and handles bad window", "[video][depthmap]")
{
    CHECK((FIFE::computeDepthFromAnchor(10.0F, -5.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.09F)));
    CHECK((FIFE::computeDepthFromAnchor(10.0F, 5.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.11F)));
    CHECK((FIFE::computeDepthFromAnchor(-10.0F, 0.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.0F)));
    CHECK((FIFE::computeDepthFromAnchor(200.0F, 1.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(1.0F)));

    float const sameWindow = FIFE::computeDepthFromAnchor(10.0F, 0.5F, -1.0F, 1.0F, 5.0F, 5.0F);
    CHECK((sameWindow >= 0.0F));
    CHECK((sameWindow <= 1.0F));

    float const low  = FIFE::computeDepthFromAnchor(10.0F, 0.0F, -1.0F, 1.0F, 0.0F, 100.0F);
    float const high = FIFE::computeDepthFromAnchor(10.0F, 1.0F, -1.0F, 1.0F, 0.0F, 100.0F);
    CHECK((low < high));
}

TEST_CASE("glcore image vertex packing includes z", "[video][glcore][depthmap]")
{
    FIFE::Rect const rec(10, 20, 30, 40);
    float const st[4]     = {0.1F, 0.2F, 0.3F, 0.4F};
    uint8_t const rgba[4] = {255, 128, 64, 255};
    auto const verts      = FIFE::makeGlcoreImageQuad(rec, st, 200, rgba, 7.5F);

    REQUIRE((verts.size() == 56U));
    CHECK((verts[0] == Catch::Approx(10.0F)));
    CHECK((verts[1] == Catch::Approx(20.0F)));
    CHECK((verts[2] == Catch::Approx(-7.5F)));
    CHECK((verts[3] == Catch::Approx(0.1F)));
    CHECK((verts[4] == Catch::Approx(0.2F)));
    CHECK((verts[14] == Catch::Approx(40.0F)));
    CHECK((verts[15] == Catch::Approx(20.0F)));
    CHECK((verts[16] == Catch::Approx(-7.5F)));
}

TEST_CASE("depth batch key separates depth-mapped quads", "[video][glcore][depthmap]")
{
    FIFE::ImageBatchKey const plain{7U, 0U, 0U, 0U};
    FIFE::ImageBatchKey const samePlain{7U, 0U, 0U, 0U};
    FIFE::ImageBatchKey const depthA{7U, 0U, 0U, 3U};
    FIFE::ImageBatchKey const sameDepthA{7U, 0U, 0U, 3U};
    FIFE::ImageBatchKey const depthB{7U, 0U, 0U, 4U};
    FIFE::ImageBatchKey const overlay{7U, 8U, 2U, 3U};

    CHECK((plain == samePlain));
    CHECK((plain != depthA));
    CHECK((depthA == sameDepthA));
    CHECK((depthA != depthB));
    CHECK((depthA != overlay));
}

namespace
{
    class BatchKeyProbe final : public FIFE::RenderBackendGL
    {
        public:
            BatchKeyProbe() :
                FIFE::RenderBackendGL({.r = 0, .g = 0, .b = 0, .a = 255}, glcore_test::testContextConfig(), "PROBE")
            {
            }
            using FIFE::RenderBackendGL::addImageToArray;

            size_t batchCount() const
            {
                return m_imageBatches.size();
            }
            FIFE::ImageBatchKey keyAt(size_t index) const
            {
                return m_imageBatches.at(index).key;
            }
            size_t floatsAt(size_t index) const
            {
                return m_imageBatches.at(index).vertices.size();
            }
    };
} // namespace

TEST_CASE("GLCore backend splits batches by depth texture", "[video][glcore][depthmap]")
{
    BatchKeyProbe backend;
    FIFE::Rect const rec(0, 0, 8, 8);
    float const st[4]     = {0.0F, 0.0F, 1.0F, 1.0F};
    uint8_t const rgba[4] = {255, 255, 255, 255};
    FIFE::GLCoreDepthParams depthA;
    depthA.texture = 3U;
    FIFE::GLCoreDepthParams depthB;
    depthB.texture = 4U;

    backend.addImageToArray(7U, rec, st, 255, rgba);
    backend.addImageToArray(7U, rec, st, 255, rgba);
    backend.addImageToArray(7U, rec, st, 255, rgba, 0.0F, depthA);
    backend.addImageToArray(7U, rec, st, 255, rgba, 0.0F, depthA);
    backend.addImageToArray(7U, rec, st, 255, rgba, 0.0F, depthB);

    REQUIRE((backend.batchCount() == 3U));
    CHECK((backend.keyAt(0) == FIFE::ImageBatchKey{7U, 0U, 0U, 0U}));
    CHECK((backend.keyAt(1) == FIFE::ImageBatchKey{7U, 0U, 0U, 3U}));
    CHECK((backend.keyAt(2) == FIFE::ImageBatchKey{7U, 0U, 0U, 4U}));
    CHECK((backend.floatsAt(0) == 112U));
    CHECK((backend.floatsAt(1) == 112U));
    CHECK((backend.floatsAt(2) == 56U));
}

TEST_CASE("makeGlcoreImageQuad carries depth-map params", "[video][glcore][depthmap]")
{
    FIFE::Rect const rec(10, 20, 30, 40);
    float const st[4]     = {0.1F, 0.2F, 0.3F, 0.4F};
    uint8_t const rgba[4] = {255, 128, 64, 255};
    FIFE::GLCoreDepthParams depth;
    depth.texture    = 5U;
    depth.uv         = {0.5F, 0.6F, 0.7F, 0.8F};
    depth.offsetNear = -1.0F;
    depth.offsetFar  = 2.0F;

    auto const verts = FIFE::makeGlcoreImageQuad(rec, st, 200, rgba, 7.5F, depth);
    REQUIRE((verts.size() == 56U));
    CHECK((verts[9] == Catch::Approx(0.5F)));
    CHECK((verts[10] == Catch::Approx(0.6F)));
    CHECK((verts[11] == Catch::Approx(-1.0F)));
    CHECK((verts[12] == Catch::Approx(2.0F)));
    CHECK((verts[13] == Catch::Approx(1.0F)));
    CHECK((verts[23] == Catch::Approx(0.7F)));
    CHECK((verts[24] == Catch::Approx(0.6F)));
    CHECK((verts[25] == Catch::Approx(-1.0F)));
    CHECK((verts[26] == Catch::Approx(2.0F)));
    CHECK((verts[27] == Catch::Approx(1.0F)));
    CHECK((verts[37] == Catch::Approx(0.7F)));
    CHECK((verts[38] == Catch::Approx(0.8F)));

    auto const plain = FIFE::makeGlcoreImageQuad(rec, st, 200, rgba, 7.5F);
    REQUIRE((plain.size() == 56U));
    CHECK((plain[9] == Catch::Approx(0.1F)));
    CHECK((plain[10] == Catch::Approx(0.2F)));
    CHECK((plain[11] == Catch::Approx(0.0F)));
    CHECK((plain[12] == Catch::Approx(0.0F)));
    CHECK((plain[13] == Catch::Approx(0.0F)));
}

TEST_CASE("glcore pixel-depth capability requires frag-depth on ES2", "[video][glcore][depthmap]")
{
    CHECK(FIFE::glcorePixelDepthSupported(FIFE::GLProfile::Core43, true));
    CHECK_FALSE(FIFE::glcorePixelDepthSupported(FIFE::GLProfile::ES2, false));
    CHECK(FIFE::glcorePixelDepthSupported(FIFE::GLProfile::ES2, true));
    CHECK(FIFE::glcorePixelDepthSupported(FIFE::GLProfile::Core33, true));
    CHECK(FIFE::glcorePixelDepthSupported(FIFE::GLProfile::ES31, true));
}

TEST_CASE("glcore depth submission falls back atomically", "[video][glcore][depthmap]")
{
    auto const unsupported = FIFE::glcoreDepthSubmissionDecision(FIFE::GLProfile::ES2, false, true, true);
    CHECK_FALSE(unsupported.enabled);
    CHECK(std::string(unsupported.reason) == "fragment depth unsupported");

    CHECK(FIFE::glcoreDepthSubmissionDecision(FIFE::GLProfile::Core43, true, true, true).enabled);
    CHECK_FALSE(FIFE::glcoreDepthSubmissionDecision(FIFE::GLProfile::Core43, true, false, true).enabled);
    auto const badRange = FIFE::glcoreDepthSubmissionDecision(FIFE::GLProfile::Core43, true, true, false);
    CHECK_FALSE(badRange.enabled);
    CHECK(std::string(badRange.reason) == "invalid depth range");
    CHECK(FIFE::validateDepthRange(-1.0F, 2.0F));
    CHECK_FALSE(FIFE::validateDepthRange(2.0F, -1.0F));

    FIFE::GLCoreDepthParams depth;
    depth.texture = 7U;
    CHECK_FALSE(FIFE::glcoreDepthParamsAllowed(false, depth).active());
    CHECK(FIFE::glcoreDepthParamsAllowed(true, depth).active());
}

TEST_CASE("glcore frag depth preamble guards ES2 extension", "[video][glcore][depthmap]")
{
    auto const core = FIFE::preambleFor(FIFE::ShaderDialect::GLSL_330, false);
    CHECK(core.find("#define FIFE_HAS_FRAG_DEPTH") != std::string::npos);
    CHECK(core.find("#define GLCORE_FRAGDEPTH gl_FragDepth") != std::string::npos);

    auto const es2NoExt = FIFE::preambleFor(FIFE::ShaderDialect::ESSL_100, false);
    CHECK(es2NoExt.find("FIFE_HAS_FRAG_DEPTH") == std::string::npos);
    CHECK(es2NoExt.find("gl_FragDepthEXT") == std::string::npos);

    auto const es2Ext = FIFE::preambleFor(FIFE::ShaderDialect::ESSL_100, true);
    CHECK(es2Ext.find("#extension GL_EXT_frag_depth : enable") != std::string::npos);
    CHECK(es2Ext.find("#define GLCORE_FRAGDEPTH gl_FragDepthEXT") != std::string::npos);
    CHECK(es2Ext.find("#extension GL_EXT_frag_depth") < es2Ext.find("precision mediump float"));
}

TEST_CASE("glcore sprite and overlay programs expose depth uniforms", "[video][glcore][depthmap]")
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        SKIP("SDL video unavailable");
    }
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    FIFE::GLContext ctx(glcore_test::testContextConfig());
    ctx.applyAttributes();
    if (!ctx.create(window.getSDLWindow())) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }
    FIFE::ShaderLoader const loader(ctx.config().profile, ctx.hasFragDepthExt());
    for (auto program : {FIFE::GLCoreProgram::Sprite, FIFE::GLCoreProgram::Overlay}) {
        CHECK(loader.get(program).isLinked());
        CHECK(loader.uniform(program, "uDepthAtlas") >= 0);
        CHECK(loader.uniform(program, "uHasDepthMap") >= 0);
        CHECK(loader.uniform(program, "uDepthWindow") >= 0);
        CHECK(loader.uniform(program, "uDepthMode") >= 0);
        CHECK(loader.uniform(program, "uDepthAlphaCutoff") >= 0);
        CHECK(loader.uniform(program, "uDepthPass") >= 0);
    }
}

namespace
{
    class DepthProbeBackend final : public FIFE::RenderBackendGL
    {
        public:
            DepthProbeBackend() :
                FIFE::RenderBackendGL({.r = 0, .g = 0, .b = 0, .a = 255}, glcore_test::testContextConfig(), "DEPTH")
            {
            }
            using FIFE::RenderBackendGL::setClipArea;
    };

    std::array<uint8_t, 8U * 8U * 4U> makeDepthRamp()
    {
        std::array<uint8_t, 8U * 8U * 4U> data{};
        for (uint32_t y = 0U; y < 8U; ++y) {
            for (uint32_t x = 0U; x < 8U; ++x) {
                size_t const i = ((y * 8U) + x) * 4U;
                data.at(i)     = x < 4U ? 0U : 255U;
                data.at(i + 3) = 255U;
            }
        }
        return data;
    }

    std::array<uint8_t, 64U * 64U * 4U> readTarget(FIFE::ImagePtr const & target)
    {
        std::array<uint8_t, 64U * 64U * 4U> pixels{};
        SDL_Surface const * surface = target->getSurface();
        auto const * src            = static_cast<uint8_t const *>(surface->pixels);
        for (size_t row = 0U; row < 64U; ++row) {
            std::copy_n(src + (row * static_cast<size_t>(surface->pitch)), 64U * 4U, pixels.data() + (row * 64U * 4U));
        }
        return pixels;
    }

    std::array<uint8_t, 4U> pixelAt(std::array<uint8_t, 64U * 64U * 4U> const & pixels, int x, int y)
    {
        size_t const i = ((static_cast<size_t>(y) * 64U) + static_cast<size_t>(x)) * 4U;
        return {pixels.at(i), pixels.at(i + 1), pixels.at(i + 2), pixels.at(i + 3)};
    }
} // namespace

TEST_CASE("glcore two-pass depth rendering interleaves flagged and unflagged sprites", "[video][glcore][depthmap]")
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        SKIP("SDL video unavailable");
    }
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    DepthProbeBackend backend;
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("depth-pass", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }
    if (!backend.supportsPixelDepth()) {
        SKIP("fragment depth unsupported in this context");
    }

    std::array<uint8_t, 64U * 64U * 4U> targetPixels{};
    FIFE::ImagePtr target = std::make_shared<FIFE::GLCoreImage>(targetPixels.data(), 64, 64);
    backend.attachRenderTarget(target, true);
    backend.setClipArea(FIFE::Rect(0, 0, 64, 64), true);

    std::array<uint8_t, 8U * 8U * 4U> red{};
    std::array<uint8_t, 8U * 8U * 4U> blue{};
    for (size_t i = 0U; i < red.size(); i += 4U) {
        red.at(i)      = 255U;
        red.at(i + 3)  = 255U;
        blue.at(i + 2) = 255U;
        blue.at(i + 3) = 255U;
    }
    auto const ramp = makeDepthRamp();
    auto colorA     = std::make_shared<FIFE::GLCoreImage>(red.data(), 8, 8);
    auto depthA     = std::make_shared<FIFE::GLCoreImage>(ramp.data(), 8, 8);
    colorA->setDepthMap(depthA, -10.0F, 10.0F);
    auto colorB = std::make_shared<FIFE::GLCoreImage>(blue.data(), 8, 8);

    FIFE::Rect const overlap(8, 8, 32, 32);
    colorB->renderZ(overlap, 0.0F);
    colorA->renderZ(overlap, 0.0F);
    backend.renderVertexArrays();
    backend.detachRenderTarget();

    auto const pixels = readTarget(target);
    auto const left   = pixelAt(pixels, 12, 24);
    auto const right  = pixelAt(pixels, 36, 24);
    CHECK((left.at(0) > 200U));
    CHECK((left.at(2) < 50U));
    CHECK((right.at(2) > 200U));
    CHECK((right.at(0) < 50U));
}

TEST_CASE("glcore depth pass does not punch holes for semi-transparent fringe", "[video][glcore][depthmap]")
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        SKIP("SDL video unavailable");
    }
    FIFE::Window window;
    try {
        window.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL not available in this environment");
    }
    DepthProbeBackend backend;
    backend.init("");
    backend.setWindowObject(&window);
    try {
        backend.createMainScreen("depth-fringe", "");
    } catch (FIFE::SDLException const &) {
        glcore_test::skipOrFail("OpenGL context not available in this environment");
    }
    if (!backend.supportsPixelDepth()) {
        SKIP("fragment depth unsupported in this context");
    }

    std::array<uint8_t, 64U * 64U * 4U> targetPixels{};
    FIFE::ImagePtr target = std::make_shared<FIFE::GLCoreImage>(targetPixels.data(), 64, 64);
    backend.attachRenderTarget(target, true);
    backend.setClipArea(FIFE::Rect(0, 0, 64, 64), true);

    std::array<uint8_t, 8U * 8U * 4U> fringe{};
    std::array<uint8_t, 8U * 8U * 4U> blue{};
    for (uint32_t y = 0U; y < 8U; ++y) {
        for (uint32_t x = 0U; x < 8U; ++x) {
            size_t const i   = ((y * 8U) + x) * 4U;
            fringe.at(i)     = 255U;
            fringe.at(i + 3) = x < 4U ? 76U : 255U;
            blue.at(i + 2)   = 255U;
            blue.at(i + 3)   = 255U;
        }
    }
    auto const ramp = makeDepthRamp();
    auto colorA     = std::make_shared<FIFE::GLCoreImage>(fringe.data(), 8, 8);
    auto depthA     = std::make_shared<FIFE::GLCoreImage>(ramp.data(), 8, 8);
    colorA->setDepthMap(depthA, -10.0F, 10.0F);
    auto colorB = std::make_shared<FIFE::GLCoreImage>(blue.data(), 8, 8);

    FIFE::Rect const overlap(8, 8, 32, 32);
    colorB->renderZ(overlap, 0.0F);
    colorA->renderZ(overlap, 0.0F);
    backend.renderVertexArrays();
    backend.detachRenderTarget();

    auto const pixels      = readTarget(target);
    auto const fringePixel = pixelAt(pixels, 12, 24);
    // Semi-transparent fringe is discarded in Pass A; blue behind stays visible
    // and red blends over it in Pass B.
    CHECK((fringePixel.at(0) > 20U));
    CHECK((fringePixel.at(2) > 100U));
    auto const opaquePixel = pixelAt(pixels, 36, 24);
    CHECK((opaquePixel.at(2) > 200U));
    CHECK((opaquePixel.at(0) < 50U));
}

TEST_CASE("glcore depth rejects non-finite and extreme offsets", "[glcore][depthmap]")
{
    CHECK_FALSE(FIFE::validateDepthRange(std::numeric_limits<float>::infinity(), 1.0F));
    CHECK_FALSE(FIFE::validateDepthRange(0.0F, std::numeric_limits<float>::quiet_NaN()));
    CHECK_FALSE(FIFE::validateDepthRange(-1e9F, 1e9F));
    CHECK(FIFE::validateDepthWindow(-100.0F, 100.0F));
    CHECK_FALSE(FIFE::validateDepthWindow(100.0F, -100.0F));
    CHECK_FALSE(FIFE::validateDepthWindow(0.0F, 0.0F));

    auto const badWindow = FIFE::glcoreDepthSubmissionDecision(FIFE::GLProfile::Core43, true, true, true, false);
    CHECK_FALSE(badWindow.enabled);
    CHECK((std::string(badWindow.reason) == "invalid depth window"));
}
