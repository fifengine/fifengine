// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// glad-only translation unit: no renderbackend.h / GLEW header here.
#include "glcore_draw.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>
#include <vector>

#include "video/glcore/buffer.h"
#include "video/glcore/glad/glcore_glad.h"
#include "video/glcore/glcorestate.h"
#include "video/glcore/vertexarray.h"

namespace FIFE::glcore_draw
{
    namespace
    {
#ifdef HAVE_OPENGL_CORE
        uint32_t primitiveVao = 0;
        uint32_t imageVao     = 0;
#endif
        // Core43 and ES31 are core profiles too: the particle path needs a VAO
        // there. The unrelated primitive/image paths keep their own guard.
#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
        uint32_t particleVao = 0;
#endif
        uint32_t primitiveVbo               = 0;
        uint32_t imageVbo                   = 0;
        uint32_t imageIbo                   = 0;
        uint32_t particleVbo                = 0;
        uint32_t particleInstanceVbo        = 0;
        size_t particleVboCapacity          = 0;
        size_t particleInstanceVboCapacity  = 0;
        uint32_t particleDrawCalls          = 0;
        uint32_t particleInstancedDrawCalls = 0;

        // 16,383 quads is the largest chunk whose 4 corners still fit in a
        // uint16 index. Each quad contributes four 8-float vertices on the
        // plain path or one 12-float instance record on the instanced path.
        constexpr size_t ParticleMaxChunkQuads         = 16383U;
        constexpr size_t ParticleFloatsPerQuad         = 32U;
        constexpr size_t ParticleInstanceFloatsPerQuad = 12U;

        bool particleInstancingUsable()
        {
#ifdef HAVE_OPENGL_ES2
            // ES2 needs an extension for both the divisor and the draw itself.
            // GLContext::hasInstancing() only knows about the divisor flag.
            return GLAD_GL_ANGLE_instanced_arrays != 0 ||
                   (GLAD_GL_EXT_draw_instanced != 0 && GLAD_GL_EXT_instanced_arrays != 0);
#elif defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
            return true;
#else
            return false;
#endif
        }

        /** Allocate once, then stream only the live region with
         * glBufferSubData(). If a future batch needs more room, orphan the
         * old store with a nullptr glBufferData() instead of growing in place.
         */
        void ensureBufferCapacity(uint32_t vbo, size_t& capacity, size_t requiredFloats)
        {
            if (requiredFloats <= capacity) {
                return;
            }
            size_t next = capacity != 0U ? capacity : requiredFloats;
            while (next < requiredFloats) {
                next *= 2U;
            }
            glBindBuffer(GL_ARRAY_BUFFER, vbo);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(next * sizeof(float)), nullptr, GL_STREAM_DRAW);
            capacity = next;
        }

        void ensurePrimitiveBuffers()
        {
            if (primitiveVbo == 0) {
#ifdef HAVE_OPENGL_CORE
                glGenVertexArrays(1, &primitiveVao);
                glBindVertexArray(primitiveVao);
#endif
                glGenBuffers(1, &primitiveVbo);
            }
        }

        void ensureImageBuffers()
        {
            if (imageVbo == 0) {
#ifdef HAVE_OPENGL_CORE
                glGenVertexArrays(1, &imageVao);
                glBindVertexArray(imageVao);
#endif
                glGenBuffers(1, &imageVbo);
                glGenBuffers(1, &imageIbo);
            }
        }

        void ensureParticleBuffers()
        {
            if (particleVbo == 0) {
#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
                glGenVertexArrays(1, &particleVao);
                glBindVertexArray(particleVao);
#endif
                glGenBuffers(1, &particleVbo);
                glGenBuffers(1, &particleInstanceVbo);
                ensureBufferCapacity(particleVbo, particleVboCapacity, ParticleMaxChunkQuads * ParticleFloatsPerQuad);
                ensureBufferCapacity(
                    particleInstanceVbo,
                    particleInstanceVboCapacity,
                    ParticleMaxChunkQuads * ParticleInstanceFloatsPerQuad);
            }
        }

        void quadIndices(size_t quadCount, std::vector<uint16_t>& out)
        {
            out.clear();
            out.reserve(quadCount * 6);
            for (uint16_t q = 0; q < static_cast<uint16_t>(quadCount); ++q) {
                uint16_t const b = static_cast<uint16_t>(q * 4);
                out.push_back(b);
                out.push_back(static_cast<uint16_t>(b + 1));
                out.push_back(static_cast<uint16_t>(b + 2));
                out.push_back(b);
                out.push_back(static_cast<uint16_t>(b + 2));
                out.push_back(static_cast<uint16_t>(b + 3));
            }
        }
    } // namespace

    std::string renderDescription()
    {
        auto const str = [](GLenum name) -> std::string {
            GLubyte const * value = glGetString(name);
            // glGetString returns GLubyte*, but the result is a null-terminated char string.
            if (value == nullptr) {
                return "unknown";
            }
            return reinterpret_cast<char const *>(value); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
        };
        return "OpenGL vendor=" + str(GL_VENDOR) + " renderer=" + str(GL_RENDERER) + " version=" + str(GL_VERSION) +
               " GLSL=" + str(GL_SHADING_LANGUAGE_VERSION);
    }

    void reset()
    {
#ifdef HAVE_OPENGL_CORE
        primitiveVao = 0;
        imageVao     = 0;
#endif
#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
        particleVao = 0;
#endif
        primitiveVbo                = 0;
        imageVbo                    = 0;
        imageIbo                    = 0;
        particleVbo                 = 0;
        particleInstanceVbo         = 0;
        particleVboCapacity         = 0;
        particleInstanceVboCapacity = 0;
        particleDrawCalls           = 0;
        particleInstancedDrawCalls  = 0;

        // Static IBOs are owned by the old context. Do not delete them here:
        // reset() also runs before that context is destroyed. Regenerate
        // lazily in the new context on the next draw.
        glcoreResetStaticBuffers();
    }

    int lastGlError()
    {
        return static_cast<int>(glGetError());
    }

    int32_t queryMaxAnisotropy()
    {
#if defined(HAVE_OPENGL_ES2) || defined(HAVE_OPENGLES_31)
        if (GLAD_GL_EXT_texture_filter_anisotropic == 0) {
            return 0;
        }
#else
        if (GLAD_GL_EXT_texture_filter_anisotropic == 0 && GLAD_GL_ARB_texture_filter_anisotropic == 0) {
            return 0;
        }
#endif
        GLfloat value = 0.0F;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &value);
        return std::max(1, static_cast<int32_t>(value));
    }

    void clear()
    {
        // Mirror the legacy backend: a clip area left over from the previous
        // frame must not restrict the colour/depth/stencil clear.
        GLboolean const scissor = glIsEnabled(GL_SCISSOR_TEST);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0F, 0.0F, 0.0F, 0.0F);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        if (scissor != 0) {
            glEnable(GL_SCISSOR_TEST);
        }
    }

    void setClearColor(float r, float g, float b, float a)
    {
        glClearColor(r, g, b, a);
    }

    void clearScissored()
    {
        // Clears only the current scissor box, matching the legacy backend's
        // setClipArea(..., clear=true) behaviour.
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void setScissor(int32_t x, int32_t y, int32_t w, int32_t h)
    {
        glScissor(x, y, w, h);
    }

    void setViewport(int32_t x, int32_t y, int32_t w, int32_t h)
    {
        glViewport(x, y, w, h);
    }

    void enableBlend()
    {
        glEnable(GL_BLEND);
    }

    void clearStencil()
    {
        glClearStencil(0);
        glClear(GL_STENCIL_BUFFER_BIT);
    }

    void clearDepth()
    {
        glClear(GL_DEPTH_BUFFER_BIT);
    }

    void setDepthMask(bool enabled)
    {
        glDepthMask(enabled ? GL_TRUE : GL_FALSE);
    }

    void setColorMask(bool r, bool g, bool b, bool a)
    {
        glColorMask(
            (r ? GL_TRUE : GL_FALSE), (g ? GL_TRUE : GL_FALSE), (b ? GL_TRUE : GL_FALSE), (a ? GL_TRUE : GL_FALSE));
    }

    uint32_t createFramebuffer(int32_t w, int32_t h, uint32_t& outTexture)
    {
        glGenTextures(1, &outTexture);
        glBindTexture(GL_TEXTURE_2D, outTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        uint32_t fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, outTexture, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return fbo;
    }

    void bindFramebuffer(uint32_t fbo, int32_t w, int32_t h)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, w, h);
    }

    void deleteFramebuffer(uint32_t fbo, uint32_t texture)
    {
        if (fbo != 0) {
            glDeleteFramebuffers(1, &fbo);
        }
        if (texture != 0) {
            glDeleteTextures(1, &texture);
        }
    }

    void readRGBA(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t* out)
    {
        glReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, out);
    }

    void drawBatches(
        float const * primitiveData,
        size_t primitiveFloats,
        std::vector<ImageBatchView> const & images,
        uint32_t primitiveProgram,
        uint32_t spriteProgram,
        uint32_t overlayProgram,
        float const * projection,
        DepthDrawParams const & depth)
    {
        if (primitiveFloats != 0) {
            ensurePrimitiveBuffers();
            glUseProgram(primitiveProgram);
            glUniformMatrix4fv(glGetUniformLocation(primitiveProgram, "uProjection"), 1, GL_FALSE, projection);
            std::array<float, 4> const white{1.0F, 1.0F, 1.0F, 1.0F};
            glUniform4fv(glGetUniformLocation(primitiveProgram, "uColor"), 1, white.data());
#ifdef HAVE_OPENGL_CORE
            glBindVertexArray(primitiveVao);
#endif
            glBindBuffer(GL_ARRAY_BUFFER, primitiveVbo);
            glBufferData(
                GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(primitiveFloats * sizeof(float)),
                primitiveData,
                GL_STREAM_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(
                1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), std::bit_cast<void const *>(uintptr_t{2 * sizeof(float)}));
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(primitiveFloats / 6));
#ifdef HAVE_OPENGL_CORE
            glBindVertexArray(0);
#endif
        }

        if (!images.empty()) {
            ensureImageBuffers();
            glUseProgram(spriteProgram);
            glUniformMatrix4fv(glGetUniformLocation(spriteProgram, "uProjection"), 1, GL_FALSE, projection);
            glUniform1i(glGetUniformLocation(spriteProgram, "uTexture0"), 0);
            std::array<float, 4> const white{1.0F, 1.0F, 1.0F, 1.0F};
            glUniform4fv(glGetUniformLocation(spriteProgram, "uColor"), 1, white.data());
            glUniform1f(glGetUniformLocation(spriteProgram, "uAlphaTest"), 0.0F);
            auto const setDepthUniforms = [&](uint32_t program) {
                glUniform1f(glGetUniformLocation(program, "uDepthMode"), depth.enabled ? 1.0F : 0.0F);
                glUniform2f(glGetUniformLocation(program, "uDepthWindow"), depth.window.at(0), depth.window.at(1));
                glUniform1f(glGetUniformLocation(program, "uDepthAlphaCutoff"), depth.alphaCutoff);
                glUniform1f(glGetUniformLocation(program, "uDepthPass"), depth.depthOnlyPass ? 1.0F : 0.0F);
            };
            setDepthUniforms(spriteProgram);
            setDepthUniforms(overlayProgram);

#ifdef HAVE_OPENGL_CORE
            glBindVertexArray(imageVao);
#endif
            for (ImageBatchView const & batch : images) {
                if (batch.floats == 0) {
                    continue;
                }
                bool const useOverlay = batch.secondTexture != 0;
                glUseProgram(useOverlay ? overlayProgram : spriteProgram);
                glUniformMatrix4fv(
                    glGetUniformLocation(useOverlay ? overlayProgram : spriteProgram, "uProjection"),
                    1,
                    GL_FALSE,
                    projection);
                glUniform1i(glGetUniformLocation(useOverlay ? overlayProgram : spriteProgram, "uTexture0"), 0);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, batch.texture);
                if (useOverlay) {
                    glActiveTexture(GL_TEXTURE1);
                    glBindTexture(GL_TEXTURE_2D, batch.secondTexture);
                    glUniform1i(glGetUniformLocation(overlayProgram, "uTexture1"), 1);
                    glUniform1i(
                        glGetUniformLocation(overlayProgram, "uOverlayMode"), static_cast<GLint>(batch.overlayMode));
                    std::array<float, 4> const factor{1.0F, 1.0F, 1.0F, 1.0F};
                    glUniform4fv(glGetUniformLocation(overlayProgram, "uFactor"), 1, factor.data());
                }
                // Unit 2 is reserved for the companion depth atlas. Unbind it
                // for plain batches so no stale depth texture leaks across draws.
                bool const hasDepth = batch.depthTexture != 0;
                glActiveTexture(GL_TEXTURE2);
                glBindTexture(GL_TEXTURE_2D, hasDepth ? batch.depthTexture : 0);
                uint32_t const program = useOverlay ? overlayProgram : spriteProgram;
                glUniform1i(glGetUniformLocation(program, "uDepthAtlas"), 2);
                glUniform1i(glGetUniformLocation(program, "uHasDepthMap"), hasDepth ? 1 : 0);
                glActiveTexture(GL_TEXTURE0);

                glBindBuffer(GL_ARRAY_BUFFER, imageVbo);
                glBufferData(
                    GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(batch.floats * sizeof(float)), batch.data, GL_STREAM_DRAW);
                uint32_t const stride = static_cast<uint32_t>(14U * sizeof(float));
                glEnableVertexAttribArray(0);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
                glEnableVertexAttribArray(1);
                glVertexAttribPointer(
                    1, 4, GL_FLOAT, GL_FALSE, stride, std::bit_cast<void const *>(uintptr_t{5 * sizeof(float)}));
                glEnableVertexAttribArray(2);
                glVertexAttribPointer(
                    2, 2, GL_FLOAT, GL_FALSE, stride, std::bit_cast<void const *>(uintptr_t{3 * sizeof(float)}));
                glEnableVertexAttribArray(3);
                glVertexAttribPointer(
                    3, 2, GL_FLOAT, GL_FALSE, stride, std::bit_cast<void const *>(uintptr_t{9 * sizeof(float)}));
                glEnableVertexAttribArray(4);
                glVertexAttribPointer(
                    4, 3, GL_FLOAT, GL_FALSE, stride, std::bit_cast<void const *>(uintptr_t{11 * sizeof(float)}));

                std::vector<uint16_t> indices;
                quadIndices(batch.floats / 56U, indices);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, imageIbo);
                glBufferData(
                    GL_ELEMENT_ARRAY_BUFFER,
                    static_cast<GLsizeiptr>(indices.size() * sizeof(uint16_t)),
                    indices.data(),
                    GL_STREAM_DRAW);
                glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_SHORT, nullptr);
            }
#ifdef HAVE_OPENGL_CORE
            glBindVertexArray(0);
#endif
        }
    }

    uint32_t glcoreParticleDrawCalls()
    {
        return particleDrawCalls;
    }

    uint32_t glcoreParticleInstancedDrawCalls()
    {
        return particleInstancedDrawCalls;
    }

    bool glcoreParticleInstancingUsable()
    {
        return particleInstancingUsable();
    }

    void glcoreBuildParticleInstances(float const * vertices, size_t quads, std::vector<float>& out)
    {
        if (vertices == nullptr || quads == 0U) {
            return;
        }
        size_t const base = out.size();
        out.resize(base + (quads * ParticleInstanceFloatsPerQuad));
        auto const src = std::span<float const>(vertices, quads * ParticleFloatsPerQuad);
        auto dst       = std::span<float>(out);
        for (size_t q = 0U; q < quads; ++q) {
            auto const vertex = src.subspan(q * ParticleFloatsPerQuad, ParticleFloatsPerQuad);
            auto record       = dst.subspan(base + (q * ParticleInstanceFloatsPerQuad), ParticleInstanceFloatsPerQuad);
            record[0]         = vertex[0];              // x
            record[1]         = vertex[1];              // y
            record[2]         = vertex[16] - vertex[0]; // w
            record[3]         = vertex[17] - vertex[1]; // h
            record[4]         = vertex[2];              // u0
            record[5]         = vertex[3];              // v0
            record[6]         = vertex[18];             // u1
            record[7]         = vertex[19];             // v1
            record[8]         = vertex[4];              // r
            record[9]         = vertex[5];              // g
            record[10]        = vertex[6];              // b
            record[11]        = vertex[7];              // a
        }
    }

    void drawParticleBatches(
        std::vector<ParticleBatchView> const & batches,
        uint32_t fallbackProgram,
        uint32_t instancedProgram,
        float const * projection,
        bool instancing,
        GLCoreState& state)
    {
        if (batches.empty() || fallbackProgram == 0) {
            return;
        }

        // drawBatches() binds programs and textures with raw GL calls, so the
        // GLCoreState cache can disagree with the driver here. Drop the cached
        // texture/unit state and set unit 0 explicitly before bindTexture().
        // An overlay batch may have been the last raw glUseProgram() while the
        // cache still says Sprite, so clear that too before useProgram(); the
        // program bind then always happens and the cache is authoritative.
        state.resetTextureCache();
        state.resetProgramCache();
        glActiveTexture(GL_TEXTURE0);

        ensureParticleBuffers();

        // One authoritative predicate: the backend builds 12-float records
        // only when this is true, so the data layout always matches the draw.
        bool const canInstancedDraw = glcoreParticleInstancingUsable();

#ifdef HAVE_OPENGL_ES2
        auto const setDivisor = [](uint32_t index, uint32_t divisor) {
            if (GLAD_GL_ANGLE_instanced_arrays != 0) {
                glVertexAttribDivisorANGLE(index, divisor);
            } else if (GLAD_GL_EXT_instanced_arrays != 0) {
                glVertexAttribDivisorEXT(index, divisor);
            }
        };
        auto const drawInstanced = [](GLsizei count, GLsizei instances) {
            if (GLAD_GL_ANGLE_instanced_arrays != 0) {
                glDrawElementsInstancedANGLE(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, nullptr, instances);
            } else if (GLAD_GL_EXT_draw_instanced != 0) {
                glDrawElementsInstancedEXT(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, nullptr, instances);
            }
        };
#elif defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
        auto const setDivisor = [](uint32_t index, uint32_t divisor) {
            glVertexAttribDivisor(index, divisor);
        };
        auto const drawInstanced = [](GLsizei count, GLsizei instances) {
            glDrawElementsInstanced(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, nullptr, instances);
        };
#else
        auto const setDivisor    = [](uint32_t, uint32_t) { };
        auto const drawInstanced = [](GLsizei, GLsizei) { };
#endif

        // cppcheck-suppress knownConditionTrueFalse
        if (instancing && instancedProgram != 0 && canInstancedDraw) {
            state.useProgram(instancedProgram);
            glUniformMatrix4fv(glGetUniformLocation(instancedProgram, "uProjection"), 1, GL_FALSE, projection);
            glUniform1i(glGetUniformLocation(instancedProgram, "uTexture0"), 0);
            glUniform1f(glGetUniformLocation(instancedProgram, "uAlphaTest"), 0.0F);

#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
            glBindVertexArray(particleVao);
#endif
            // Attribute 0 is the same unit corner for every instance; 1-4
            // advance once per instance through the 12-float record.
            glBindBuffer(GL_ARRAY_BUFFER, glcoreParticleCornerBuffer());
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
            setDivisor(0, 0U);

            struct InstanceAttribute
            {
                    uint32_t index{0};
                    GLint size{0};
                    size_t offsetFloats{0};
            };
            std::array<InstanceAttribute, 4> const attributes{{
                {.index = 1U, .size = 2, .offsetFloats = 0U}, // aInstancePos
                {.index = 2U, .size = 2, .offsetFloats = 2U}, // aInstanceSize
                {.index = 3U, .size = 4, .offsetFloats = 4U}, // aInstanceUv
                {.index = 4U, .size = 4, .offsetFloats = 8U}, // aInstanceColor
            }};
            glBindBuffer(GL_ARRAY_BUFFER, particleInstanceVbo);
            for (InstanceAttribute const & attribute : attributes) {
                glEnableVertexAttribArray(attribute.index);
                glVertexAttribPointer(
                    attribute.index,
                    attribute.size,
                    GL_FLOAT,
                    GL_FALSE,
                    static_cast<GLsizei>(ParticleInstanceFloatsPerQuad * sizeof(float)),
                    std::bit_cast<void const *>(uintptr_t{attribute.offsetFloats * sizeof(float)}));
                setDivisor(attribute.index, 1U);
            }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, glcoreParticleQuadIndexBuffer());

            for (ParticleBatchView const & batch : batches) {
                if (batch.quads == 0U || batch.data == nullptr) {
                    continue;
                }
                state.bindTexture(0, batch.texture);

                size_t done = 0U;
                while (done < batch.quads) {
                    size_t const chunk  = std::min(batch.quads - done, ParticleMaxChunkQuads);
                    size_t const floats = chunk * ParticleInstanceFloatsPerQuad;
                    ensureBufferCapacity(particleInstanceVbo, particleInstanceVboCapacity, floats);
                    glBindBuffer(GL_ARRAY_BUFFER, particleInstanceVbo);
                    glBufferSubData(
                        GL_ARRAY_BUFFER,
                        0,
                        static_cast<GLsizeiptr>(floats * sizeof(float)),
                        std::next(batch.data, static_cast<std::ptrdiff_t>(done * ParticleInstanceFloatsPerQuad)));
                    drawInstanced(static_cast<GLsizei>(chunk * 6U), static_cast<GLsizei>(chunk));
                    ++particleInstancedDrawCalls;
                    done += chunk;
                }
            }

            // Leave the shared VAO usable by the plain path and by sprites:
            // divisors back to zero, and the two instance-only arrays off.
            for (InstanceAttribute const & attribute : attributes) {
                setDivisor(attribute.index, 0U);
            }
            glDisableVertexAttribArray(3);
            glDisableVertexAttribArray(4);
#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
            glBindVertexArray(0);
#endif
            return;
        }

        state.useProgram(fallbackProgram);
        glUniformMatrix4fv(glGetUniformLocation(fallbackProgram, "uProjection"), 1, GL_FALSE, projection);
        glUniform1i(glGetUniformLocation(fallbackProgram, "uTexture0"), 0);
        std::array<float, 4> const white{1.0F, 1.0F, 1.0F, 1.0F};
        glUniform4fv(glGetUniformLocation(fallbackProgram, "uColor"), 1, white.data());
        glUniform1f(glGetUniformLocation(fallbackProgram, "uAlphaTest"), 0.0F);

#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
        glBindVertexArray(particleVao);
#endif
        // Never rely on arrays left enabled by the instanced path: the plain
        // draw needs exactly 0-2, all with divisor zero.
        glDisableVertexAttribArray(3);
        glDisableVertexAttribArray(4);
        // One VBO for every batch: each chunk overwrites the live region with
        // glBufferSubData() and reuses the same index range from zero.
        glBindBuffer(GL_ARRAY_BUFFER, particleVbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, glcoreParticleBatchIndexBuffer());
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(8U * sizeof(float)), nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(
            1,
            4,
            GL_FLOAT,
            GL_FALSE,
            static_cast<GLsizei>(8U * sizeof(float)),
            std::bit_cast<void const *>(uintptr_t{4U * sizeof(float)}));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(
            2,
            2,
            GL_FLOAT,
            GL_FALSE,
            static_cast<GLsizei>(8U * sizeof(float)),
            std::bit_cast<void const *>(uintptr_t{2U * sizeof(float)}));

        for (ParticleBatchView const & batch : batches) {
            if (batch.quads == 0U || batch.data == nullptr) {
                continue;
            }
            // Task 9 selects the blend mode per batch; alpha is the default
            // for now.
            state.bindTexture(0, batch.texture);

            size_t done = 0U;
            while (done < batch.quads) {
                size_t const chunk  = std::min(batch.quads - done, ParticleMaxChunkQuads);
                size_t const floats = chunk * ParticleFloatsPerQuad;
                glBufferSubData(
                    GL_ARRAY_BUFFER,
                    0,
                    static_cast<GLsizeiptr>(floats * sizeof(float)),
                    std::next(batch.data, static_cast<std::ptrdiff_t>(done * ParticleFloatsPerQuad)));
                glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(chunk * 6U), GL_UNSIGNED_SHORT, nullptr);
                ++particleDrawCalls;
                done += chunk;
            }
        }
#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
        glBindVertexArray(0);
#endif
    }
} // namespace FIFE::glcore_draw
