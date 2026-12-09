// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_VIDEO_ATLASBOOK_H
#define FIFE_VIDEO_ATLASBOOK_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "util/structures/rect.h"

namespace FIFE
{

    class FIFE_API AtlasBlock
    {
        public:
            uint32_t page;
            // Padded allocation rect: includes the gutter on every side.
            uint32_t left;
            uint32_t right;
            uint32_t top;
            uint32_t bottom;
            // Content rect: the usable image region inside the allocation.
            uint32_t content_left;
            uint32_t content_top;
            uint32_t content_right;
            uint32_t content_bottom;

            AtlasBlock(Rect const & rect, uint32_t page) :
                page(page),
                left(static_cast<uint32_t>(rect.x)),
                right(static_cast<uint32_t>(rect.right())),
                top(static_cast<uint32_t>(rect.y)),
                bottom(static_cast<uint32_t>(rect.bottom())),
                content_left(left),
                content_top(top),
                content_right(right),
                content_bottom(bottom)
            {
                assert(rect.x >= 0);
                assert(rect.y >= 0);
                assert(rect.right() >= 0);
                assert(rect.bottom() >= 0);
            }

            AtlasBlock(Rect const & content, Rect const & allocation, uint32_t page) :
                page(page),
                left(static_cast<uint32_t>(allocation.x)),
                right(static_cast<uint32_t>(allocation.right())),
                top(static_cast<uint32_t>(allocation.y)),
                bottom(static_cast<uint32_t>(allocation.bottom())),
                content_left(static_cast<uint32_t>(content.x)),
                content_top(static_cast<uint32_t>(content.y)),
                content_right(static_cast<uint32_t>(content.right())),
                content_bottom(static_cast<uint32_t>(content.bottom()))
            {
                assert(allocation.x >= 0);
                assert(allocation.y >= 0);
                assert(allocation.right() >= 0);
                assert(allocation.bottom() >= 0);
                assert(content.x >= 0);
                assert(content.y >= 0);
                assert(content.right() >= 0);
                assert(content.bottom() >= 0);
            }

            AtlasBlock() :
                page(0),
                left(0),
                right(0),
                top(0),
                bottom(0),
                content_left(0),
                content_top(0),
                content_right(0),
                content_bottom(0)
            {
            }

            //	      (0,0) [left]   [right]
            //	         +--------------------
            // 	         |
            //	 [top]   |    +---------+
            //	         |    |         |
            //	         |    |         |
            //	         |    |         |
            //	         |    |         |
            //	[bottom] |    +---------+
            //	         |

            // bottom > top
            // right > left

            void setTrivial()
            {
                left = right = top = bottom = 0;
                content_left = content_right = content_top = content_bottom = 0;
            }
            bool isTrivial() const
            {
                return getWidth() == 0 || getHeight() == 0;
            }

            uint32_t getWidth() const
            {
                return right - left;
            }
            uint32_t getHeight() const
            {
                return bottom - top;
            }

            Rect getContentRect() const
            {
                return Rect(
                    static_cast<int32_t>(content_left),
                    static_cast<int32_t>(content_top),
                    static_cast<int32_t>(getContentWidth()),
                    static_cast<int32_t>(getContentHeight()));
            }
            uint32_t getContentWidth() const
            {
                return content_right - content_left;
            }
            uint32_t getContentHeight() const
            {
                return content_bottom - content_top;
            }

            AtlasBlock intersects(AtlasBlock const & rect) const;
            void merge(AtlasBlock const & rect);
    };

    class FIFE_API AtlasPage
    {
        public:
            AtlasPage(uint32_t width, uint32_t height, uint32_t pixelSize, uint32_t page, uint32_t gutter = 0) :
                width(width),
                height(height),
                pixelSize(pixelSize),
                page(page),
                gutter(gutter),
                freePixels(static_cast<int32_t>(width * height * pixelSize))
            {
                assert((width * height * pixelSize) <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max()));
            }

            AtlasBlock* getBlock(uint32_t blockWidth, uint32_t blockHeight);
            void shrink(bool pot);

            uint32_t getWidth() const
            {
                return width;
            }

            uint32_t getHeight() const
            {
                return height;
            }

        private:
            AtlasBlock const * intersects(AtlasBlock const * block) const;

            uint32_t width;
            uint32_t height;
            uint32_t pixelSize;
            uint32_t page;
            uint32_t gutter;
            int32_t freePixels;

            using Blocks = std::vector<AtlasBlock>;
            Blocks blocks;
    };

    class FIFE_API AtlasBook
    {
        public:
            AtlasBook(uint32_t pageWidth, uint32_t pageHeight, uint32_t pixelSize = 4, uint32_t gutter = 0) :
                pageWidth(pageWidth), pageHeight(pageHeight), pixelSize(pixelSize), gutter(gutter)
            {
            }

            AtlasBlock* getBlock(uint32_t width, uint32_t height);

            // try to shrink every atlas page
            void shrink(bool pot);

            AtlasPage& getPage(size_t index)
            {
                return pages.at(index);
            }

        private:
            // add new atlas to atlas container
            AtlasPage* extendCache(uint32_t minPageWidth, uint32_t minPageHeight);

            // How big the new atlases should be
            uint32_t pageWidth;
            uint32_t pageHeight;
            uint32_t pixelSize;
            uint32_t gutter;

            using Pages = std::vector<AtlasPage>;
            Pages pages;
    };
} // namespace FIFE

#endif
