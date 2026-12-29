// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "gui_imageloader.h"

// Standard C++ library includes
#include <memory>
#include <string>

// 3rd party library includes

// FIFE includes
#include "video/atlas_tile.h"
#include "video/atlasbook.h"
#include "video/dummy/dummyimage.h"
#include "video/image.h"
#include "video/imagemanager.h"
#include "video/renderbackend.h"
#include "video/texture_params.h"

namespace FIFE
{
    namespace
    {
        uint32_t const ATLAS_SIZE   = 512;
        uint32_t const ATLAS_GUTTER = 4;
    } // namespace
    GuiImageLoader::GuiImageLoader() : m_atlasbook(new AtlasBook(ATLAS_SIZE, ATLAS_SIZE, 4, ATLAS_GUTTER))
    {
    }

    GuiImageLoader::~GuiImageLoader()
    {
        delete m_atlasbook;
    }

    fcn::Image* GuiImageLoader::load(std::string const & filename, [[maybe_unused]] bool convertToDisplayFormat)
    {
        ImageManager* imgManager = ImageManager::instance();

        if (imgManager->exists(filename)) {
            // fifechan's ImageLoader contract hands ownership of the raw pointer to the caller.
            return new GuiImage(imgManager->get(filename)); // NOLINT(cppcoreguidelines-owning-memory)
        }
        // load demanded image
        ImagePtr tmpimg = imgManager->load(filename);
        if (tmpimg->getWidth() + (2 * ATLAS_GUTTER) > ATLAS_SIZE ||
            tmpimg->getHeight() + (2 * ATLAS_GUTTER) > ATLAS_SIZE) {
            return new GuiImage(tmpimg);
        }
        // look for a place for an image of given size
        AtlasBlock const * block = m_atlasbook->getBlock(tmpimg->getWidth(), tmpimg->getHeight());

        // if it can't fit, we need to add new 'page'
        if (block->page >= m_atlases.size()) {
            m_atlases.push_back(imgManager->loadBlank(ATLAS_SIZE, ATLAS_SIZE));
            // the gutter bounds the useful mip levels; apply the cap before the
            // effective upload happens.
            m_atlases.back()->setMipmapLevelCap(static_cast<uint32_t>(mipmapLevelCapForGutter(ATLAS_GUTTER)));
            m_atlases.back()->invalidate();

            // because we gonna update texture on-the fly (via TexSubImage)
            // we cant really use compressed texture
            RenderBackend* rb = RenderBackend::instance();
            bool const prev   = rb->isImageCompressingEnabled();
            rb->setImageCompressingEnabled(false);
            m_atlases.at(block->page)->forceLoadInternal();
            rb->setImageCompressingEnabled(prev);
        }

        // update atlas page with given image, padding the tile so filtering
        // cannot sample neighbouring atlas content
        SDL_Surface* paddedSurface = buildPaddedAtlasTile(tmpimg->getSurface(), ATLAS_GUTTER);
        if (paddedSurface != nullptr) {
            // DummyImage takes ownership of the padded surface for this call.
            ImagePtr const paddedImage = std::make_shared<DummyImage>(paddedSurface);
            m_atlases.at(block->page)->copySubimage(block->left, block->top, paddedImage);
        } else {
            m_atlases.at(block->page)->copySubimage(block->content_left, block->content_top, tmpimg);
        }

        // we dont really need this image anymore
        tmpimg->free();
        imgManager->remove(tmpimg);

        // create shared image and return it
        ImagePtr const img = imgManager->create(filename);
        Rect const region(
            static_cast<int32_t>(block->content_left),
            static_cast<int32_t>(block->content_top),
            static_cast<int32_t>(block->getContentWidth()),
            static_cast<int32_t>(block->getContentHeight()));
        img->useSharedImage(m_atlases.at(block->page), region);

        return new GuiImage(img);
    }
} // namespace FIFE
