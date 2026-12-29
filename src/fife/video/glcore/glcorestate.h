// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_GLCORE_STATE_H
#define FIFE_GLCORE_STATE_H

#include <array>
#include <cstdint>

#include "platform.h"
#include "util/structures/rect.h"

namespace FIFE
{
    class FIFE_API GLCoreState
    {
        public:
            GLCoreState();

            void reset();

            /** Forget cached texture bindings and the active unit. Other draw
             * helpers may bind textures directly, leaving the cache stale.
             */
            void resetTextureCache();

            /** Forget the cached program without issuing a GL call. Needed
             * when another helper bound a program directly via glUseProgram.
             */
            void resetProgramCache();

            void useProgram(uint32_t program);
            void bindTexture(uint32_t unit, uint32_t texture);
            void setBlend(uint32_t src, uint32_t dst);
            void setDepthTest(bool enabled, uint32_t func);
            static void setDepthMask(bool enabled);
            static void setColorMask(bool r, bool g, bool b, bool a);
            static void clearDepth();
            void setScissor(Rect const & area, bool enabled);
            void setStencil(bool enabled, uint8_t ref, uint32_t op, uint32_t func);
            void setScissorEnabled(bool enabled);
            void setViewport(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
            void setProjection(float left, float right, float top, float bottom, float nearZ, float farZ);

            float const * projection() const
            {
                return m_projection.data();
            }

            /** View-space depth window (nearZ, farZ) of the active projection. */
            std::array<float, 2> const & depthWindow() const
            {
                return m_depthWindow;
            }

        private:
            uint32_t m_program{0};
            std::array<uint32_t, 4> m_textures{};
            uint32_t m_activeUnit{0};
            uint32_t m_blendSrc{0};
            uint32_t m_blendDst{0};
            bool m_depthEnabled{false};
            uint32_t m_depthFunc{0};
            bool m_scissorEnabled{false};
            Rect m_scissor{};
            bool m_stencilEnabled{false};
            uint8_t m_stencilRef{0};
            uint32_t m_stencilOp{0};
            uint32_t m_stencilFunc{0};
            std::array<uint32_t, 4> m_viewport{};
            std::array<float, 16> m_projection{};
            std::array<float, 2> m_depthWindow{-100.0F, 100.0F};
    };
} // namespace FIFE

#endif
