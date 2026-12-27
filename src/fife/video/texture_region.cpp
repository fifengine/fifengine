// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "video/texture_region.h"

namespace FIFE
{
    TextureRegion makeTextureRegion(ImagePtr const & frame)
    {
        TextureRegion region;
        if (!frame) {
            return region;
        }

        ImagePtr parent = frame->getSharedImage();
        if (!parent) {
            parent = frame;
        }

        Rect const rect  = frame->isSharedImage() ? frame->getSubImageRect() : frame->getArea();
        uint32_t const w = parent->getWidth();
        uint32_t const h = parent->getHeight();
        if (w == 0U || h == 0U) {
            region.image = parent;
            region.rect  = rect;
            return region;
        }

        auto const uv = atlasTexCoords(rect, w, h, true);
        region.image  = parent;
        region.rect   = rect;
        region.u0     = uv.at(0);
        region.v0     = uv.at(1);
        region.u1     = uv.at(2);
        region.v1     = uv.at(3);
        return region;
    }
} // namespace FIFE
