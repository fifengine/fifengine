// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_GLCORE_BRIDGE_H
#define FIFE_GLCORE_BRIDGE_H

// Loader-neutral: neither GLEW nor glad headers belong here.
#include <array>
#include <cstdint>

#include "platform.h"
#include "util/structures/rect.h"
#include "video/texture_params.h"

namespace FIFE
{
    /** Optional depth/height map associated with a batched image quad.
     *
     * texture == 0 means the quad has no depth map and follows the existing
     * coarse-sort path. uv is {u0, v0, u1, v1} in the companion depth atlas;
     * offsetNear/offsetFar are world-unit depth offsets from the sort anchor.
     */
    struct GLCoreDepthParams
    {
            uint32_t texture{0};
            std::array<float, 4> uv{0.0F, 0.0F, 1.0F, 1.0F};
            float offsetNear{0.0F};
            float offsetFar{0.0F};

            bool active() const
            {
                return texture != 0;
            }
    };

    /** Forward a batched image quad to the active RenderBackend.
     * Implemented in renderbackendgl.cpp so glcoreimage.cpp stays glad-only.
     */
    void glcoreAddImageToArray(uint32_t id, Rect const & rect, float const * st, uint8_t alpha, uint8_t const * rgba);
    void glcoreAddImageToArray(
        uint32_t id, Rect const & rect, float const * st, uint8_t alpha, uint8_t const * rgba, float z);
    void glcoreAddImageToArrayDepth(
        uint32_t id,
        Rect const & rect,
        float const * st,
        uint8_t alpha,
        uint8_t const * rgba,
        float z,
        GLCoreDepthParams const & depth);
    void glcoreAddImageToArrayOverlay(
        Rect const & rect,
        uint32_t id1,
        float const * st1,
        uint32_t id2,
        float const * st2,
        uint8_t alpha,
        uint8_t const * rgba);
    void glcoreAddImageToArrayOverlayDepth(
        Rect const & rect,
        uint32_t id1,
        float const * st1,
        uint32_t id2,
        float const * st2,
        uint8_t alpha,
        uint8_t const * rgba,
        float z,
        GLCoreDepthParams const & depth);

    /** Bridge the active GLCore backend's filtering, mipmapping, level-cap and
     * anisotropy settings into a resolved texture policy. Makes no GL calls;
     * implemented in renderbackendgl.cpp.
     */
    FIFE_API TextureParams glcoreTextureParams(uint32_t width, uint32_t height, uint32_t levelCap);
} // namespace FIFE

#endif
