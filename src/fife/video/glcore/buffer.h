// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_GLCORE_BUFFER_H
#define FIFE_GLCORE_BUFFER_H

#include <cstddef>
#include <cstdint>

#include "platform.h"

namespace FIFE
{
    class FIFE_API GLCoreBuffer
    {
        public:
            enum class Kind : uint8_t
            {
                Array,
                Element
            };

            GLCoreBuffer(Kind kind, uint32_t usage);
            ~GLCoreBuffer();

            GLCoreBuffer(GLCoreBuffer const &)            = delete;
            GLCoreBuffer& operator=(GLCoreBuffer const &) = delete;

            void upload(void const * data, size_t byteCount) const;
            void bind() const;
            uint32_t name() const
            {
                return m_name;
            }

        private:
            uint32_t m_name{0};
            uint32_t m_target{0};
            uint32_t m_usage{0};
    };

    FIFE_API uint32_t glcoreQuadIndexBuffer();

    /** Static 6-index quad (0,1,2,0,2,3) used by instanced particle draws. */
    FIFE_API uint32_t glcoreParticleQuadIndexBuffer();

    /** Static four unit corners (0,0),(1,0),(1,1),(0,1) as vec2, shared by
     * every instanced particle draw. Lazily created in the current context.
     */
    FIFE_API uint32_t glcoreParticleCornerBuffer();

    /** Static index buffer covering 16,383 quads: the largest batch that fits
     * in uint16 indices. Plain particle draws reuse it from offset zero for
     * every chunk.
     */
    FIFE_API uint32_t glcoreParticleBatchIndexBuffer();

    /** Forget the names of the static index buffers after a GL context is
     * recreated. No glDeleteBuffers call: reset() also runs before the old
     * context is destroyed, where deleting would be invalid. The old objects
     * die with the old context; the names are regenerated lazily on next use.
     */
    FIFE_API void glcoreResetStaticBuffers();
} // namespace FIFE

#endif
