// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_GLCORE_DRAW_H
#define FIFE_GLCORE_DRAW_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "platform.h"

namespace FIFE
{
    class GLCoreState;

    namespace glcore_draw
    {
        struct ImageBatchView
        {
                uint32_t texture{0};
                uint32_t secondTexture{0};
                uint32_t overlayMode{0};
                uint32_t depthTexture{0};
                float const * data{nullptr};
                size_t floats{0};
        };

        /** One atlas-page/blend-mode batch of particle quads. Each quad is four
         * 8-float vertices laid out as x,y,u,v,r,g,b,a.
         */
        struct ParticleBatchView
        {
                uint32_t texture{0};
                uint32_t blendMode{0};
                float const * data{nullptr};
                size_t quads{0};
        };

        /** GL_VENDOR / GL_RENDERER / GL_VERSION / GLSL version as one string.
         * Implemented here so no GL call leaks into the shell TU.
         */
        FIFE_API std::string renderDescription();

        /** Forget cached GL object names after a context is recreated. */
        FIFE_API void reset();

        FIFE_API int lastGlError();

        /** Maximum supported anisotropy, queried from the current context.
         * Returns 0 when the profile's anisotropy extension is unsupported
         * (making no GL calls in that case), otherwise at least 1.
         */
        FIFE_API int32_t queryMaxAnisotropy();

        FIFE_API void clear();
        FIFE_API void setClearColor(float r, float g, float b, float a);
        /** Clear colour+depth within the current scissor box (legacy
         * setClipArea clear semantics). */
        FIFE_API void clearScissored();
        FIFE_API void setScissor(int32_t x, int32_t y, int32_t w, int32_t h);
        FIFE_API void setViewport(int32_t x, int32_t y, int32_t w, int32_t h);
        FIFE_API void enableBlend();
        FIFE_API void clearStencil();
        FIFE_API void clearDepth();
        FIFE_API void setDepthMask(bool enabled);
        FIFE_API void setColorMask(bool r, bool g, bool b, bool a);

        FIFE_API uint32_t createFramebuffer(int32_t w, int32_t h, uint32_t& outTexture, uint32_t& outDepth);
        FIFE_API void bindFramebuffer(uint32_t fbo, int32_t w, int32_t h);
        FIFE_API void deleteFramebuffer(uint32_t fbo, uint32_t texture, uint32_t depth);
        FIFE_API void readRGBA(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t* out);

        /** Controls for the opt-in per-pixel depth path. Disabled by default,
         * which keeps the existing colour-only draw path unchanged.
         */
        struct DepthDrawParams
        {
                bool enabled{false};
                std::array<float, 2> window{-100.0F, 100.0F};
                float alphaCutoff{0.0F};
                bool depthOnlyPass{false};
        };

        /** Flushes primitive and textured-quad batches. All GL entry points
         * used here come from the glad loader chosen for the active profile.
         */
        FIFE_API void drawBatches(
            float const * primitiveData,
            size_t primitiveFloats,
            std::vector<ImageBatchView> const & images,
            uint32_t primitiveProgram,
            uint32_t spriteProgram,
            uint32_t overlayProgram,
            float const * projection,
            DepthDrawParams const & depth = {});

        /** Number of glDrawElements calls issued by drawParticleBatches()
         * since the last reset(). Exposed so tests can verify batch splitting.
         */
        FIFE_API uint32_t glcoreParticleDrawCalls();

        /** Number of glDrawElementsInstanced* calls issued by
         * drawParticleBatches() since the last reset(). Zero on the plain
         * indexed-triangle path, including when instancing was requested but
         * no program was supplied.
         */
        FIFE_API uint32_t glcoreParticleInstancedDrawCalls();

        /** Authoritative check for the instanced particle path. True for
         * Core33/Core43/ES31; on ES2 only when the draw-instanced entry point
         * required by drawParticleBatches() is actually loaded. Both the
         * backend's data preparation and the draw call use this predicate.
         */
        FIFE_API bool glcoreParticleInstancingUsable();

        /** Append one 12-float record per quad to \a out. Each quad is four
         * 8-float vertices (x,y,u,v,r,g,b,a) laid out top-left, top-right,
         * bottom-right, bottom-left. Records are x,y,w,h,u0,v0,u1,v1,r,g,b,a.
         * Pure CPU helper: no GL context required.
         */
        FIFE_API void glcoreBuildParticleInstances(float const * vertices, size_t quads, std::vector<float>& out);

        /** Draws particle batches with plain indexed triangles, or with the
         * ParticleSprite program when instancing is available. Instance data
         * is 12 floats per quad (x,y,w,h,u0,v0,u1,v1,r,g,b,a); the plain path
         * keeps the 8-float-per-vertex layout.
         */
        FIFE_API void drawParticleBatches(
            std::vector<ParticleBatchView> const & batches,
            uint32_t fallbackProgram,
            uint32_t instancedProgram,
            float const * projection,
            bool instancing,
            GLCoreState& state);
    } // namespace glcore_draw
} // namespace FIFE

#endif
