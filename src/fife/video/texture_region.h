// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_VIDEO_TEXTURE_REGION_H
#define FIFE_VIDEO_TEXTURE_REGION_H

#include "platform.h"
#include "video/image.h"

namespace FIFE
{
    /** A backend-neutral view onto one atlas frame.
     *
     * The pixel rectangle is expressed in the parent atlas' coordinates and the
     * UVs follow the same half-pixel convention as GLCore sprites.
     */
    struct FIFE_API TextureRegion
    {
            ImagePtr image;
            Rect rect;
            float u0{0.0F};
            float v0{0.0F};
            float u1{0.0F};
            float v1{0.0F};
    };

    /** Converts an ImagePtr frame into a TextureRegion.
     *
     * Reads the frame's shared parent and pixel rectangle and derives UVs from
     * the parent's full dimensions. A frame that does not share an atlas is
     * treated as its own one-page atlas.
     */
    FIFE_API TextureRegion makeTextureRegion(ImagePtr const & frame);
} // namespace FIFE

#endif
