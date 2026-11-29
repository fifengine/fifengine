// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_VIDEO_RENDERBACKENDS_SDL_SDLIMAGE_H
#define FIFE_VIDEO_RENDERBACKENDS_SDL_SDLIMAGE_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <string>

// 3rd party library includes
#include <SDL3/SDL_video.h>

// FIFE includes
#include "video/image.h"

namespace FIFE
{

    /** The SDL implementation of the @c Image base class.
     */
    class FIFE_API SDLImage : public Image
    {
        public:
            explicit SDLImage(IResourceLoader* loader = nullptr);
            explicit SDLImage(std::string const & name, IResourceLoader* loader = nullptr);
            explicit SDLImage(SDL_Surface* surface);
            SDLImage(std::string const & name, SDL_Surface* surface);
            explicit SDLImage(uint8_t const * data, uint32_t width, uint32_t height);
            SDLImage(std::string const & name, uint8_t const * data, uint32_t width, uint32_t height);

            ~SDLImage() override;
            void invalidate() override;
            void setSurface(SDL_Surface* surface) override;
            void render(Rect const & rect, uint8_t alpha = 255, uint8_t const * rgb = nullptr) override;
            size_t getSize() override;
            void useSharedImage(ImagePtr const & shared, Rect const & region) override;
            void forceLoadInternal() override;
            void load() override;
            void free() override;

            SDL_Texture* getTexture();
            void setTexture(SDL_Texture* texture);
            ImagePtr getSharedImage() const override
            {
                return m_atlas_img;
            }

            /** Replaces the texture contents in place, creating it if needed.
             *
             * The pixel data is tightly packed RGBA.
             *
             * @param rgba tightly packed RGBA pixels
             * @param width width of the new contents, in pixels
             * @param height height of the new contents, in pixels
             */
            void updateTexture(uint8_t const * rgba, uint32_t width, uint32_t height) override;

        private:
            void resetSdlimage();
            void validateShared();

            // colorkey for the image
            SDL_Color m_colorkey{};
            // texture of image
            SDL_Texture* m_texture{nullptr};

            // Holds Atlas ImagePtr if this is a shared image
            ImagePtr m_atlas_img;
            // Holds Atlas Name if this is a shared image
            std::string m_atlas_name;
    };

} // namespace FIFE

#endif
