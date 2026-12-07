// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "glcoreimage.h"

#include <cstring>
#include <string>
#include <vector>

#include "video/alpha_dilation.h"
#include "video/glcore/glad/glcore_glad.h"
#include "video/glcore/glcore_bridge.h"
#include "video/texture_params.h"

namespace FIFE
{
    namespace
    {
        GLint glMinFilterFor(TextureMinFilter filter)
        {
            switch (filter) {
            case TextureMinFilter::Nearest:
                return GL_NEAREST;
            case TextureMinFilter::Linear:
                return GL_LINEAR;
            case TextureMinFilter::NearestMipmapNearest:
                return GL_NEAREST_MIPMAP_NEAREST;
            case TextureMinFilter::LinearMipmapNearest:
                return GL_LINEAR_MIPMAP_NEAREST;
            case TextureMinFilter::LinearMipmapLinear:
                return GL_LINEAR_MIPMAP_LINEAR;
            }
            return GL_NEAREST;
        }

        GLint glMagFilterFor(TextureMagFilter filter)
        {
            return filter == TextureMagFilter::Linear ? GL_LINEAR : GL_NEAREST;
        }
    } // namespace

    std::array<float, 4> glcoreAtlasTexCoords(Rect const & region, uint32_t width, uint32_t height, bool halfPixel)
    {
        return atlasTexCoords(region, width, height, halfPixel);
    }

    GLCoreImage::GLCoreImage(IResourceLoader* loader) : Image(loader)
    {
    }

    GLCoreImage::GLCoreImage(std::string const & name, IResourceLoader* loader) : Image(name, loader)
    {
    }

    GLCoreImage::GLCoreImage(SDL_Surface* surface) : Image(surface)
    {
        upload();
    }

    GLCoreImage::GLCoreImage(std::string const & name, SDL_Surface* surface) : Image(name, surface)
    {
        upload();
    }

    GLCoreImage::GLCoreImage(uint8_t const * data, uint32_t width, uint32_t height) : Image(data, width, height)
    {
        upload();
    }

    GLCoreImage::GLCoreImage(std::string const & name, uint8_t const * data, uint32_t width, uint32_t height) :
        Image(name, data, width, height)
    {
        upload();
    }

    GLCoreImage::~GLCoreImage()
    {
        if (m_texture != 0 && !m_isShared) {
            glDeleteTextures(1, &m_texture);
        }
    }

    void GLCoreImage::upload()
    {
        if (m_isShared || m_texture != 0) {
            return;
        }
        SDL_Surface const * surface = m_surface;
        if (surface == nullptr || surface->pixels == nullptr) {
            return;
        }
        auto const width           = static_cast<uint32_t>(surface->w);
        auto const height          = static_cast<uint32_t>(surface->h);
        TextureParams const params = glcoreTextureParams(width, height, getMipmapLevelCap());

        glGenTextures(1, &m_texture);
        glBindTexture(GL_TEXTURE_2D, m_texture);
        applyTextureParameters(params);

        if (params.dilateAlpha) {
            std::vector<uint8_t> buffer(static_cast<size_t>(width) * static_cast<size_t>(height) * 4U, 0);
            auto const * source = static_cast<uint8_t const *>(surface->pixels);
            auto const pitch    = static_cast<size_t>(surface->pitch);
            for (uint32_t y = 0; y < height; ++y) {
                std::memcpy(
                    buffer.data() + (static_cast<size_t>(y) * static_cast<size_t>(width) * 4U),
                    source + (static_cast<size_t>(y) * pitch),
                    static_cast<size_t>(width) * 4U);
            }
            dilateAlphaEdges(buffer.data(), width, height, width * 4U);
            glTexImage2D(
                GL_TEXTURE_2D, 0, GL_RGBA, surface->w, surface->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, buffer.data());
        } else {
            glTexImage2D(
                GL_TEXTURE_2D, 0, GL_RGBA, surface->w, surface->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);
        }
        generateMipmaps(params);
    }

    void GLCoreImage::applyTextureParameters(TextureParams const & params)
    {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, glMinFilterFor(params.minFilter));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, glMagFilterFor(params.magFilter));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
#ifdef GL_TEXTURE_MAX_LEVEL
        if (params.generateMipmaps && params.supportsMaxLevel) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, static_cast<GLint>(params.maxLevel));
        }
#endif
        if (params.useAnisotropy) {
            glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, static_cast<GLfloat>(params.maxAnisotropy));
        }
    }

    void GLCoreImage::generateMipmaps(TextureParams const & params)
    {
        if (!params.generateMipmaps) {
            return;
        }
        glGenerateMipmap(GL_TEXTURE_2D);
        ++m_mipmapGenerationCount;
    }

    void GLCoreImage::invalidate()
    {
        if (m_texture != 0 && !m_isShared) {
            glDeleteTextures(1, &m_texture);
            m_texture = 0;
        }
        upload();
    }

    void GLCoreImage::setSurface(SDL_Surface* surface)
    {
        if (m_texture != 0 && !m_isShared) {
            glDeleteTextures(1, &m_texture);
            m_texture = 0;
        }
        reset(surface);
        upload();
    }

    void GLCoreImage::render(Rect const & rect, uint8_t alpha, uint8_t const * rgb)
    {
        forceLoadInternal();
        if (m_texture == 0) {
            return;
        }
        glcoreAddImageToArray(m_texture, rect, m_texCoords.data(), alpha, rgb);
    }

    void GLCoreImage::render(Rect const & rect, ImagePtr const & overlay, uint8_t alpha, uint8_t const * rgb)
    {
        forceLoadInternal();
        if (m_texture == 0 || !overlay) {
            render(rect, alpha, rgb);
            return;
        }
        auto const * other = dynamic_cast<GLCoreImage const *>(overlay.get());
        if (other == nullptr || other->texture() == 0) {
            render(rect, alpha, rgb);
            return;
        }
        glcoreAddImageToArrayOverlay(
            rect, m_texture, m_texCoords.data(), other->texture(), other->m_texCoords.data(), alpha, rgb);
    }

    void GLCoreImage::renderZ(Rect const & rect, float /*vertexZ*/, uint8_t alpha, uint8_t const * rgb)
    {
        // Z is carried by changeRenderInfos' RenderDataType; the batching
        // contract is otherwise identical to the non-Z path.
        render(rect, alpha, rgb);
    }

    void GLCoreImage::updateTexture(uint8_t const * rgba, uint32_t width, uint32_t height)
    {
        if (m_isShared) {
            return;
        }
        if (m_texture == 0) {
            glGenTextures(1, &m_texture);
        }
        glBindTexture(GL_TEXTURE_2D, m_texture);
        TextureParams const params = glcoreTextureParams(width, height, getMipmapLevelCap());
        applyTextureParameters(params);

        if (params.dilateAlpha) {
            std::vector<uint8_t> buffer(static_cast<size_t>(width) * static_cast<size_t>(height) * 4U, 0);
            std::memcpy(buffer.data(), rgba, buffer.size());
            dilateAlphaEdges(buffer.data(), width, height, width * 4U);
            glTexImage2D(
                GL_TEXTURE_2D,
                0,
                GL_RGBA,
                static_cast<GLsizei>(width),
                static_cast<GLsizei>(height),
                0,
                GL_RGBA,
                GL_UNSIGNED_BYTE,
                buffer.data());
        } else {
            glTexImage2D(
                GL_TEXTURE_2D,
                0,
                GL_RGBA,
                static_cast<GLsizei>(width),
                static_cast<GLsizei>(height),
                0,
                GL_RGBA,
                GL_UNSIGNED_BYTE,
                rgba);
        }
        generateMipmaps(params);
    }

    void GLCoreImage::useSharedImage(ImagePtr const & shared, Rect const & region)
    {
        if (!shared) {
            return;
        }
        if (shared->getState() != IResource::RES_LOADED) {
            shared->load();
        }
        auto* source = dynamic_cast<GLCoreImage*>(shared.get());
        if (source == nullptr) {
            return;
        }
        source->forceLoadInternal();

        m_sharedImage = shared;
        m_region      = region;
        m_isShared    = true;
        // Image::m_shared is the flag ImageLoader checks; set it before reset()
        // so the shared atlas surface is not destroyed here.
        Image::m_shared       = true;
        Image::m_subimagerect = region;
        Image::reset(source->getSurface());

        m_texture = source->texture();
        // Divide by the full atlas dimensions, not the sub-image size.
        m_texCoords    = glcoreAtlasTexCoords(region, source->getWidth(), source->getHeight(), true);
        Image::m_state = IResource::RES_LOADED;
    }

    void GLCoreImage::forceLoadInternal()
    {
        if (m_isShared) {
            if (!m_sharedImage) {
                return;
            }
            if (m_sharedImage->getState() != IResource::RES_LOADED) {
                m_sharedImage->load();
            }
            auto* source = dynamic_cast<GLCoreImage*>(m_sharedImage.get());
            if (source == nullptr) {
                return;
            }
            source->forceLoadInternal();
            m_texture   = source->texture();
            m_surface   = source->getSurface();
            m_texCoords = glcoreAtlasTexCoords(m_region, source->getWidth(), source->getHeight(), true);
            return;
        }
        if (m_texture == 0) {
            upload();
        }
    }

    void GLCoreImage::load()
    {
        if (m_isShared) {
            forceLoadInternal();
            Image::m_state = IResource::RES_LOADED;
            return;
        }
        Image::load();
        forceLoadInternal();
    }

    void GLCoreImage::free()
    {
        if (m_texture != 0 && !m_isShared) {
            glDeleteTextures(1, &m_texture);
            m_texture = 0;
        }
        Image::free();
    }
} // namespace FIFE
