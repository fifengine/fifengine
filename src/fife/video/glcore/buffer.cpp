// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "buffer.h"

#include <array>
#include <cstdint>
#include <vector>

#include "video/glcore/glad/glcore_glad.h"

namespace FIFE
{
    namespace
    {
        // Lazy, context-owned names. glcoreResetStaticBuffers() clears them
        // when the context is replaced; they must never outlive a context.
        uint32_t quadIbo           = 0;
        uint32_t particleQuadIbo   = 0;
        uint32_t particleBatchIbo  = 0;
        uint32_t particleCornerVbo = 0;
    } // namespace

    GLCoreBuffer::GLCoreBuffer(Kind kind, uint32_t usage) :
        m_target(kind == Kind::Array ? GL_ARRAY_BUFFER : GL_ELEMENT_ARRAY_BUFFER), m_usage(usage)
    {
        glGenBuffers(1, &m_name);
    }

    GLCoreBuffer::~GLCoreBuffer()
    {
        if (m_name != 0) {
            glDeleteBuffers(1, &m_name);
        }
    }

    void GLCoreBuffer::upload(void const * data, size_t byteCount) const
    {
        glBindBuffer(m_target, m_name);
        glBufferData(m_target, static_cast<GLsizeiptr>(byteCount), data, static_cast<GLenum>(m_usage));
    }

    void GLCoreBuffer::bind() const
    {
        glBindBuffer(m_target, m_name);
    }

    uint32_t glcoreQuadIndexBuffer()
    {
        if (quadIbo == 0) {
            glGenBuffers(1, &quadIbo);
            std::array<unsigned int, 6> const indices{0U, 1U, 2U, 0U, 2U, 3U};
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadIbo);
            glBufferData(
                GL_ELEMENT_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(indices.size() * sizeof(unsigned int)),
                indices.data(),
                GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        }
        return quadIbo;
    }

    uint32_t glcoreParticleQuadIndexBuffer()
    {
        if (particleQuadIbo == 0) {
            glGenBuffers(1, &particleQuadIbo);
            std::array<uint16_t, 6> const indices{0U, 1U, 2U, 0U, 2U, 3U};
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, particleQuadIbo);
            glBufferData(
                GL_ELEMENT_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(indices.size() * sizeof(uint16_t)),
                indices.data(),
                GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        }
        return particleQuadIbo;
    }

    uint32_t glcoreParticleCornerBuffer()
    {
        if (particleCornerVbo == 0) {
            glGenBuffers(1, &particleCornerVbo);
            std::array<float, 8> const corners{0.0F, 0.0F, 1.0F, 0.0F, 1.0F, 1.0F, 0.0F, 1.0F};
            glBindBuffer(GL_ARRAY_BUFFER, particleCornerVbo);
            glBufferData(
                GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(corners.size() * sizeof(float)),
                corners.data(),
                GL_STATIC_DRAW);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        }
        return particleCornerVbo;
    }

    uint32_t glcoreParticleBatchIndexBuffer()
    {
        if (particleBatchIbo == 0) {
            glGenBuffers(1, &particleBatchIbo);
            std::vector<uint16_t> indices;
            indices.reserve(static_cast<std::size_t>(6U) * 16383U);
            for (uint32_t q = 0U; q < 16383U; ++q) {
                auto const b = static_cast<uint16_t>(q * 4U);
                indices.push_back(b);
                indices.push_back(static_cast<uint16_t>(b + 1U));
                indices.push_back(static_cast<uint16_t>(b + 2U));
                indices.push_back(b);
                indices.push_back(static_cast<uint16_t>(b + 2U));
                indices.push_back(static_cast<uint16_t>(b + 3U));
            }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, particleBatchIbo);
            glBufferData(
                GL_ELEMENT_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(indices.size() * sizeof(uint16_t)),
                indices.data(),
                GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        }
        return particleBatchIbo;
    }

    void glcoreResetStaticBuffers()
    {
        quadIbo           = 0;
        particleQuadIbo   = 0;
        particleBatchIbo  = 0;
        particleCornerVbo = 0;
    }
} // namespace FIFE
