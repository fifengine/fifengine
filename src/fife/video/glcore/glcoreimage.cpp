// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "glcoreimage.h"

#include <cstring>
#include <span>
#include <string>
#include <vector>

#include "util/log/logger.h"
#include "video/alpha_dilation.h"
#include "video/depthmap.h"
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
        SDL_Surface* source         = m_surface;
        SDL_Surface const * surface = source;
        if (surface == nullptr || surface->pixels == nullptr) {
            return;
        }
        // GL_RGBA/GL_UNSIGNED_BYTE expects R,G,B,A bytes. Image-owned surfaces
        // are RGBA32, but createImage(SDL_Surface*) also receives foreign
        // formats (font text is ARGB8888, outline masks are RGBA8888).
        SDL_Surface* converted = nullptr;
        if (surface->format != SDL_PIXELFORMAT_RGBA32) {
            converted = SDL_ConvertSurface(source, SDL_PIXELFORMAT_RGBA32);
            if (converted != nullptr) {
                surface = converted;
            }
        }
        auto const width           = static_cast<uint32_t>(surface->w);
        auto const height          = static_cast<uint32_t>(surface->h);
        TextureParams const params = glcoreTextureParams(width, height, getMipmapLevelCap());

        glGenTextures(1, &m_texture);
        glBindTexture(GL_TEXTURE_2D, m_texture);
        applyTextureParameters(params);

        if (params.dilateAlpha) {
            std::vector<uint8_t> buffer(static_cast<size_t>(width) * static_cast<size_t>(height) * 4U, 0);
            auto const * pixels  = static_cast<uint8_t const *>(surface->pixels);
            auto const pitch     = static_cast<size_t>(surface->pitch);
            auto bufferSpan      = std::span(buffer);
            auto const pixelSpan = std::span<uint8_t const>(pixels, static_cast<size_t>(surface->h) * pitch);
            for (uint32_t y = 0; y < height; ++y) {
                auto const rowOffset = static_cast<size_t>(y) * static_cast<size_t>(width) * 4U;
                auto const srcOffset = static_cast<size_t>(y) * pitch;
                std::memcpy(
                    bufferSpan.subspan(rowOffset).data(),
                    pixelSpan.subspan(srcOffset).data(),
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
        m_mipmapsDirty = false;
        if (converted != nullptr) {
            SDL_DestroySurface(converted);
        }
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
        m_mipmapsDirty = false;
        upload();
    }

    void GLCoreImage::setSurface(SDL_Surface* surface)
    {
        if (m_texture != 0 && !m_isShared) {
            glDeleteTextures(1, &m_texture);
            m_texture = 0;
        }
        m_mipmapsDirty = false;
        reset(surface);
        upload();
    }

    GLCoreDepthParams GLCoreImage::resolveDepthParams()
    {
        GLCoreDepthParams params;
        if (!hasDepthMap()) {
            return params;
        }
        auto* depth = dynamic_cast<GLCoreImage*>(depthMap().get());
        if (depth == nullptr) {
            static bool warnedNonGlcore = false;
            if (!warnedNonGlcore) {
                static Logger log(LM_VIDEO);
                FL_WARN(log, "Depth-map ignored: depth image is not a GLCoreImage");
                warnedNonGlcore = true;
            }
            return params;
        }
        // Shared atlas sub-images resolve their texture and UVs on load.
        depth->forceLoadInternal();
        if (depth->texture() == 0 || !validateDepthRange(depthOffsetNear(), depthOffsetFar())) {
            static bool warnedInvalid = false;
            if (!warnedInvalid) {
                static Logger log(LM_VIDEO);
                FL_WARN(log, "Depth-map ignored: invalid depth texture or range");
                warnedInvalid = true;
            }
            return params;
        }
        params.texture    = depth->texture();
        params.uv         = depth->texCoords();
        params.offsetNear = depthOffsetNear();
        params.offsetFar  = depthOffsetFar();
        return params;
    }

    void GLCoreImage::render(Rect const & rect, uint8_t alpha, uint8_t const * rgb)
    {
        renderZ(rect, 0.0F, alpha, rgb);
    }

    void GLCoreImage::render(Rect const & rect, ImagePtr const & overlay, uint8_t alpha, uint8_t const * rgb)
    {
        renderZ(rect, 0.0F, overlay, alpha, rgb);
    }

    void GLCoreImage::renderZ(Rect const & rect, float vertexZ, uint8_t alpha, uint8_t const * rgb)
    {
        forceLoadInternal();
        if (m_texture == 0) {
            return;
        }
        glcoreAddImageToArrayDepth(m_texture, rect, m_texCoords.data(), alpha, rgb, vertexZ, resolveDepthParams());
    }

    void GLCoreImage::renderZ(
        Rect const & rect, float vertexZ, ImagePtr const & overlay, uint8_t alpha, uint8_t const * rgb)
    {
        forceLoadInternal();
        if (m_texture == 0 || !overlay) {
            renderZ(rect, vertexZ, alpha, rgb);
            return;
        }
        auto* other = dynamic_cast<GLCoreImage*>(overlay.get());
        if (other == nullptr) {
            renderZ(rect, vertexZ, alpha, rgb);
            return;
        }
        // Deferred mipmaps: a copied-into overlay may not have generated its
        // chain yet, and sampling it without mipmaps would be incomplete.
        other->forceLoadInternal();
        if (other->texture() == 0) {
            renderZ(rect, vertexZ, alpha, rgb);
            return;
        }
        glcoreAddImageToArrayOverlayDepth(
            rect,
            m_texture,
            m_texCoords.data(),
            other->texture(),
            other->m_texCoords.data(),
            alpha,
            rgb,
            vertexZ,
            resolveDepthParams());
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
        m_mipmapsDirty = false;
    }

    void GLCoreImage::copySubimage(uint32_t xoffset, uint32_t yoffset, ImagePtr const & img)
    {
        if (!img) {
            return;
        }
        Image::copySubimage(xoffset, yoffset, img);
        if (m_isShared) {
            return;
        }
        if (m_texture == 0) {
            upload();
            return;
        }
        uint32_t const width        = img->getWidth();
        uint32_t const height       = img->getHeight();
        SDL_Surface const * surface = m_surface;
        if (width == 0 || height == 0 || surface == nullptr || surface->pixels == nullptr) {
            return;
        }
        // SDL clips the blit; reading the rect back would go out of bounds.
        if (static_cast<uint64_t>(xoffset) + width > static_cast<uint64_t>(surface->w) ||
            static_cast<uint64_t>(yoffset) + height > static_cast<uint64_t>(surface->h)) {
            return;
        }

        TextureParams const params = glcoreTextureParams(
            static_cast<uint32_t>(surface->w), static_cast<uint32_t>(surface->h), getMipmapLevelCap());
        glBindTexture(GL_TEXTURE_2D, m_texture);
        applyTextureParameters(params);

        // Image::copySubimage already blitted into m_surface; read the
        // destination rect back row by row because of the surface pitch.
        size_t const rowBytes = static_cast<size_t>(width) * 4U;
        std::vector<uint8_t> buffer(static_cast<size_t>(height) * rowBytes, 0);
        auto const * pixels  = static_cast<uint8_t const *>(surface->pixels);
        auto const pitch     = static_cast<size_t>(surface->pitch);
        auto bufferSpan      = std::span(buffer);
        auto const pixelSpan = std::span<uint8_t const>(pixels, static_cast<size_t>(surface->h) * pitch);
        for (uint32_t y = 0; y < height; ++y) {
            auto const dstOffset = static_cast<size_t>(y) * rowBytes;
            auto const srcOffset = (static_cast<size_t>(yoffset + y) * pitch) + (static_cast<size_t>(xoffset) * 4U);
            std::memcpy(bufferSpan.subspan(dstOffset).data(), pixelSpan.subspan(srcOffset).data(), rowBytes);
        }
        // Drain errors left over from earlier calls: the GL error flag is
        // sticky, so a stale error would make the upload look failed.
        GLenum staleError = glGetError();
        while (staleError != GL_NO_ERROR) {
            staleError = glGetError();
        }
        glTexSubImage2D(
            GL_TEXTURE_2D,
            0,
            static_cast<GLint>(xoffset),
            static_cast<GLint>(yoffset),
            static_cast<GLsizei>(width),
            static_cast<GLsizei>(height),
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            buffer.data());
        if (glGetError() == GL_NO_ERROR) {
            m_mipmapsDirty = params.generateMipmaps;
        }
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
        // GuiImageLoader registers a shared image after every glyph copy; an
        // unconditional force-load would regenerate the page once per glyph
        // and defeat the deferred mipmap rule.
        if (source->texture() == 0) {
            source->forceLoadInternal();
        }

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
        if (m_mipmapsDirty && m_surface != nullptr) {
            TextureParams const params = glcoreTextureParams(
                static_cast<uint32_t>(m_surface->w), static_cast<uint32_t>(m_surface->h), getMipmapLevelCap());
            if (params.generateMipmaps) {
                glBindTexture(GL_TEXTURE_2D, m_texture);
                generateMipmaps(params);
            }
            m_mipmapsDirty = false;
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
        m_mipmapsDirty = false;
        Image::free();
    }
} // namespace FIFE
