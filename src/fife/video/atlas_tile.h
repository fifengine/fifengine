// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_VIDEO_ATLAS_TILE_H
#define FIFE_VIDEO_ATLAS_TILE_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cstdint>

// 3rd party library includes
#include <SDL3/SDL.h>

namespace FIFE
{
    /**
     * Builds a padded atlas tile from the given source surface.
     *
     * The returned surface is RGBA32 and is @c source enlarged by @c gutter
     * texels on every side. The source content is blitted at
     * @c (gutter, gutter); edge colours are extruded into the gutter so that
     * filtering and mipmap generation do not bleed transparent or foreign
     * pixels into the tile.
     *
     * @param source Surface to pad. Not modified beyond its blend mode.
     * @param gutter Gutter width in texels.
     * @return A new surface owned by the caller, or @c nullptr on failure.
     */
    FIFE_API SDL_Surface* buildPaddedAtlasTile(SDL_Surface* source, uint32_t gutter);
} // namespace FIFE

#endif // FIFE_VIDEO_ATLAS_TILE_H
