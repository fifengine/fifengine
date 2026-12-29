// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <SDL3/SDL.h>

#include <string>

#include "glcore_test_env.h"
#include "util/base/exception.h"
#include "video/depthmap.h"
#include "video/dummy/dummyimage.h"
#include "video/glcore/glcontext.h"
#include "video/glcore/glcore_bridge.h"
#include "video/glcore/glcore_depth.h"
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
    CHECK((verts[2] == Catch::Approx(7.5F)));
    CHECK((verts[3] == Catch::Approx(0.1F)));
    CHECK((verts[4] == Catch::Approx(0.2F)));
    CHECK((verts[14] == Catch::Approx(40.0F)));
    CHECK((verts[15] == Catch::Approx(20.0F)));
    CHECK((verts[16] == Catch::Approx(7.5F)));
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
