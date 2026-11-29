// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_VIDEO_RENDERBACKENDS_OPENGL_GLIMAGE_H
#define FIFE_VIDEO_RENDERBACKENDS_OPENGL_GLIMAGE_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <array>
#include <string>
#include <vector>

#include "util/base/fife_stdint.h"

// 3rd party library includes
#include <SDL3/SDL_video.h>

// FIFE includes
#include "fife_opengl.h"
#include "video/image.h"

namespace FIFE
{

    /** Implements an Image using OpenGL.
     *
     * This class contains a texture handle bound to the data given to the constructor;
     * it draws a textured Quad to the screen.
     *
     * @see Image
     * @note Width and height are not limited to powers of two;
     *       non-power of two images will be converted internally,
     *       if they are not supported by the hardware (ARB_texture_non_power_of_two).
     * @todo Check the correctness of the generateTexture function on big endian systems (ppc)
     */
    class FIFE_API GLImage : public Image
    {
        public:
            explicit GLImage(IResourceLoader* loader = nullptr);
            explicit GLImage(std::string const & name, IResourceLoader* loader = nullptr);
            explicit GLImage(SDL_Surface* surface);
            GLImage(std::string const & name, SDL_Surface* surface);
            explicit GLImage(uint8_t const * data, uint32_t width, uint32_t height);
            GLImage(std::string const & name, uint8_t const * data, uint32_t width, uint32_t height);

            ~GLImage() override;
            void invalidate() override;
            void setSurface(SDL_Surface* surface) override;
            void render(Rect const & rect, uint8_t alpha = 255, uint8_t const * rgb = nullptr) override;
            void render(Rect const & rect, ImagePtr const & overlay, uint8_t alpha = 255, uint8_t const * rgb = nullptr)
                override;

            void renderZ(Rect const & rect, float vertexZ, uint8_t alpha = 255, uint8_t const * rgb = nullptr) override;
            void renderZ(
                Rect const & rect,
                float vertexZ,
                ImagePtr const & overlay,
                uint8_t alpha       = 255,
                uint8_t const * rgb = nullptr) override;

            void useSharedImage(ImagePtr const & shared, Rect const & region) override;
            void forceLoadInternal() override;
            void copySubimage(uint32_t xoffset, uint32_t yoffset, ImagePtr const & img) override;
            void load() override;
            void free() override;

            GLuint getTexId() const;
            GLfloat const * getTexCoords() const;
            ImagePtr getSharedImage() const override
            {
                return m_atlas_img;
            }

            /** Replaces the texture contents in place, creating it if needed.
             *
             * The pixel data is tightly packed RGBA, matching the GL_RGBA /
             * GL_UNSIGNED_BYTE uploads used elsewhere. Cheaper than setSurface,
             * which destroys and recreates the texture.
             *
             * @param rgba tightly packed RGBA pixels
             * @param width width of the new contents, in pixels
             * @param height height of the new contents, in pixels
             */
            void updateTexture(uint8_t const * rgba, uint32_t width, uint32_t height) override;
            bool isCompressed() const
            {
                return m_compressed;
            }
            void setCompressed(bool compressed)
            {
                m_compressed = compressed;
            }

        private:
            // Holds Atlas Name if this is a shared image
            std::string m_atlas_name;
            // Holds Atlas ImagePtr if this is a shared image
            ImagePtr m_atlas_img;

            // texture coords to use
            std::array<GLfloat, 4> m_tex_coords;

            //     [0]    [2]    ->(x)
            // [1]  +------+
            //      |      |
            //      |      |
            // [3]  +------+
            //
            //      |
            //      v
            //     (y)
            // To map these indices with previous one:
            // [0]:=[1]:=0.0f, [2]:=m_col_tex_coords, [3]:=m_row_tex_coords

            /** Frees allocated memory and calls resetGlImage
             */
            void cleanup();

            /** Resets GLImage variables
             */
            void resetGlimage();

            /** Generates the GL Texture for use when rendering.
             */
            void generateGLTexture();
            void generateGLSharedTexture(GLImage const * shared, Rect const & region);
            void validateShared();

            GLImage* m_shared_img;

            /** Holds texture ids that are used to access textures in GL rendering context
             */
            GLuint m_texId;

            uint32_t m_chunk_size_w;
            uint32_t m_chunk_size_h;

            SDL_Color m_colorkey;

            // Was this image compressed by OpenGL driver during loading ?
            bool m_compressed;
    };

} // namespace FIFE

#endif
