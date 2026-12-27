// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "glcore_test_env.h"
#include "util/base/exception.h"
#include "video/glcore/buffer.h"
#include "video/glcore/glad/glcore_glad.h"
#include "video/glcore/glcontext.h"
#include "video/glcore/glcore_draw.h"
#include "video/glcore/glcorestate.h"
#include "video/glcore/shaderloader.h"
#include "video/window/window.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

namespace
{
    /** One real Core33 context shared by all three cases. Creating a fresh
     * context per case would invalidate the static index buffers in buffer.cpp.
     */
    struct BatchContext
    {
            FIFE::Window window;
            std::unique_ptr<FIFE::GLContext> ctx;
            std::unique_ptr<FIFE::ShaderLoader> loader;
            std::unique_ptr<FIFE::GLCoreShader> particleProgram;
            FIFE::GLCoreState state;
            uint32_t textureA{0};
            uint32_t textureB{0};

            BatchContext()
            {
#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43)
                if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
                    glcore_test::skipOrFail("SDL video unavailable");
                }
                try {
                    window.create(
                        {.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
                } catch (FIFE::SDLException const &) {
                    glcore_test::skipOrFail("OpenGL not available in this environment");
                }
                ctx = std::make_unique<FIFE::GLContext>(FIFE::makeCore33Config());
                ctx->applyAttributes();
                if (!ctx->create(window.getSDLWindow())) {
                    glcore_test::skipOrFail("OpenGL not available in this environment");
                }
                loader = std::make_unique<FIFE::ShaderLoader>(FIFE::GLProfile::Core33);
                std::string error;
                particleProgram = FIFE::createBuiltin(
                    FIFE::dialectFor(FIFE::GLProfile::Core33), FIFE::BuiltinProgram::ParticleSprite, error);

                // Core profiles reject binding an unused texture name, so
                // create two complete 1x1 textures as batch targets.
                std::array<uint8_t, 4> const white{255, 255, 255, 255};
                for (uint32_t* texture : {&textureA, &textureB}) {
                    glGenTextures(1, texture);
                    glBindTexture(GL_TEXTURE_2D, *texture);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white.data());
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                }
#else
                // ES2/ES31 builds have no desktop GL context in this test.
                SKIP("ES builds have no desktop GL context in this test");
#endif
            }

            uint32_t spriteProgram() const
            {
                return loader->get(FIFE::GLCoreProgram::Sprite).program();
            }
    };

    BatchContext& batchContext()
    {
        // Intentionally leaked: at process exit other cases may have
        // uncurrented the context, and deleting GL objects then crashes Mesa.
        static BatchContext* instance = std::make_unique<BatchContext>().release();
        return *instance;
    }

    /** Four 8-float vertices per quad in x,y,u,v,r,g,b,a order. */
    std::vector<float> makeQuads(size_t count)
    {
        std::vector<float> data;
        data.reserve(count * 32U);
        for (size_t q = 0U; q < count; ++q) {
            float const x = static_cast<float>(q);
            for (size_t corner = 0U; corner < 4U; ++corner) {
                data.push_back(x + static_cast<float>(corner));
                data.push_back(0.0F);
                data.push_back(static_cast<float>(corner) * 0.25F);
                data.push_back(0.0F);
                data.push_back(1.0F);
                data.push_back(1.0F);
                data.push_back(1.0F);
                data.push_back(1.0F);
            }
        }
        return data;
    }

    void drawAndCheck(
        BatchContext& context,
        std::vector<FIFE::glcore_draw::ParticleBatchView> const & batches,
        uint32_t expectedCalls,
        bool instancing           = false,
        uint32_t instancedProgram = 0U)
    {
        // Other cases may have made a different context current.
        context.ctx->makeCurrent(context.window.getSDLWindow());
        FIFE::glcore_draw::reset();
        while (FIFE::glcore_draw::lastGlError() != 0) {
        }
        FIFE::glcore_draw::drawParticleBatches(
            batches, context.spriteProgram(), instancedProgram, context.state.projection(), instancing, context.state);
        bool const useInstancing              = instancing && instancedProgram != 0U;
        uint32_t const expectedPlainCalls     = useInstancing ? 0U : expectedCalls;
        uint32_t const expectedInstancedCalls = useInstancing ? expectedCalls : 0U;
        CHECK(FIFE::glcore_draw::glcoreParticleDrawCalls() == expectedPlainCalls);
        CHECK(FIFE::glcore_draw::glcoreParticleInstancedDrawCalls() == expectedInstancedCalls);
        CHECK(FIFE::glcore_draw::lastGlError() == 0);
    }
} // namespace

TEST_CASE("One particle batch issues one draw call", "[modern-gl][particle][opengl]")
{
    BatchContext& context         = batchContext();
    std::vector<float> const data = makeQuads(2U);
    std::vector<FIFE::glcore_draw::ParticleBatchView> const batches{
        {.texture = context.textureA, .blendMode = 0U, .data = data.data(), .quads = 2U}};
    drawAndCheck(context, batches, 1U);
}

TEST_CASE("Two particle batches issue two draw calls", "[modern-gl][particle][opengl]")
{
    BatchContext& context           = batchContext();
    std::vector<float> const first  = makeQuads(2U);
    std::vector<float> const second = makeQuads(3U);
    std::vector<FIFE::glcore_draw::ParticleBatchView> const batches{
        {.texture = context.textureA, .blendMode = 0U, .data = first.data(), .quads = 2U},
        {.texture = context.textureB, .blendMode = 0U, .data = second.data(), .quads = 3U}};
    drawAndCheck(context, batches, 2U);
}

TEST_CASE("Particle instance records map four vertices to twelve floats", "[modern-gl][particle][opengl]")
{
    // Pure CPU mapping: no GL context is needed for this case.
    std::array<float, 32> const quad{
        // top-left
        10.0F,
        20.0F,
        0.1F,
        0.2F,
        0.3F,
        0.4F,
        0.5F,
        0.6F,
        // top-right
        30.0F,
        20.0F,
        0.7F,
        0.2F,
        0.9F,
        1.0F,
        1.1F,
        1.2F,
        // bottom-right
        30.0F,
        50.0F,
        0.7F,
        0.8F,
        1.3F,
        1.4F,
        1.5F,
        1.6F,
        // bottom-left
        10.0F,
        50.0F,
        0.1F,
        0.8F,
        1.7F,
        1.8F,
        1.9F,
        2.0F,
    };

    std::vector<float> instances;
    FIFE::glcore_draw::glcoreBuildParticleInstances(quad.data(), 1U, instances);

    std::vector<float> const expected{
        10.0F,
        20.0F,
        20.0F,
        30.0F, // x, y, w, h
        0.1F,
        0.2F,
        0.7F,
        0.8F, // u0, v0, u1, v1
        0.3F,
        0.4F,
        0.5F,
        0.6F}; // r, g, b, a
    CHECK(instances == expected);
}

TEST_CASE("Instanced particle batches issue one instanced draw", "[modern-gl][particle][opengl]")
{
    BatchContext& context = batchContext();
    REQUIRE(context.particleProgram != nullptr);
    REQUIRE(context.particleProgram->isLinked());
    std::vector<float> const data = makeQuads(2U);
    std::vector<FIFE::glcore_draw::ParticleBatchView> const batches{
        {.texture = context.textureA, .blendMode = 0U, .data = data.data(), .quads = 2U}};

    // A live ParticleSprite program drives the instanced branch.
    drawAndCheck(context, batches, 1U, true, context.particleProgram->program());

    // Asking for instancing without a program must stay on the fallback path.
    drawAndCheck(context, batches, 1U, true, 0U);
}

TEST_CASE("Particle batches split at 16383 quads", "[modern-gl][particle][opengl]")
{
    BatchContext& context         = batchContext();
    std::vector<float> const data = makeQuads(16384U);
    std::vector<FIFE::glcore_draw::ParticleBatchView> const batches{
        {.texture = context.textureA, .blendMode = 0U, .data = data.data(), .quads = 16384U}};
    drawAndCheck(context, batches, 2U);
}

TEST_CASE("Particle batches survive a recreated GL context", "[modern-gl][particle][opengl]")
{
    BatchContext& context = batchContext();
    context.ctx->makeCurrent(context.window.getSDLWindow());

    // Prime the static IBOs in the original context so a stale name exists
    // when the context is replaced below.
    {
        std::vector<float> const prime = makeQuads(2U);
        std::vector<FIFE::glcore_draw::ParticleBatchView> const primeBatches{
            {.texture = context.textureA, .blendMode = 0U, .data = prime.data(), .quads = 2U}};
        FIFE::glcore_draw::reset();
        FIFE::glcore_draw::drawParticleBatches(
            primeBatches, context.spriteProgram(), 0U, context.state.projection(), false, context.state);
        CHECK(FIFE::glcore_draw::lastGlError() == 0);
    }

    // Mirror RenderBackendGL::createMainScreen() when the SDL window is
    // replaced: a fresh context owns none of the cached GL object names.
    {
        FIFE::Window replacement;
        try {
            replacement.create({.width = 64, .height = 64, .opengl = true, .windowMode = FIFE::WindowMode::Windowed});
        } catch (FIFE::SDLException const &) {
            glcore_test::skipOrFail("Replacement OpenGL window unavailable in this environment");
        }
        FIFE::GLContext recreated(FIFE::makeCore33Config());
        recreated.applyAttributes();
        REQUIRE(recreated.create(replacement.getSDLWindow()));
        recreated.makeCurrent(replacement.getSDLWindow());
        FIFE::ShaderLoader const loader(FIFE::GLProfile::Core33);

        uint32_t texture = 0;
        std::array<uint8_t, 4> const white{255, 255, 255, 255};
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

        FIFE::GLCoreState recreatedState;
        recreatedState.bindTexture(0, texture);
        glBindTexture(GL_TEXTURE_2D, 0); // raw bind elsewhere leaves the cache stale

        std::vector<float> const data = makeQuads(2U);
        std::vector<FIFE::glcore_draw::ParticleBatchView> const batches{
            {.texture = texture, .blendMode = 0U, .data = data.data(), .quads = 2U}};

        FIFE::glcore_draw::reset();
        while (FIFE::glcore_draw::lastGlError() != 0) {
        }
        FIFE::glcore_draw::drawParticleBatches(
            batches,
            loader.get(FIFE::GLCoreProgram::Sprite).program(),
            0U,
            recreatedState.projection(),
            false,
            recreatedState);
        CHECK(FIFE::glcore_draw::glcoreParticleDrawCalls() == 1U);
        CHECK(FIFE::glcore_draw::lastGlError() == 0);

        // The lazily rebuilt index buffer must belong to the *new* context.
        // A stale name from the old context is silently accepted by GL but
        // is not an actual buffer object there.
        uint32_t const ibo = FIFE::glcoreParticleBatchIndexBuffer();
        CHECK(ibo != 0U);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
        GLint iboBytes = 0;
        glGetBufferParameteriv(GL_ELEMENT_ARRAY_BUFFER, GL_BUFFER_SIZE, &iboBytes);
        CHECK(std::cmp_equal(iboBytes, static_cast<std::size_t>(6U) * 16383U * sizeof(uint16_t)));
    }

    // The shared fixture context is still alive; leave it current for others.
    context.ctx->makeCurrent(context.window.getSDLWindow());
}
