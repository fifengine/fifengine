// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_VIDEO_ALPHA_DILATION_H
#define FIFE_VIDEO_ALPHA_DILATION_H

#include <cstdint>

#include "platform.h"

namespace FIFE
{
    /**
     * Copies RGB from opaque pixels into neighbouring transparent pixels.
     *
     * The buffer is tightly packed RGBA8 when pitch == width * 4; otherwise
     * each row starts every pitch bytes and row padding is left untouched.
     * Alpha bytes are never modified, and running the function twice yields
     * the same bytes as running it once.
     *
     * @param rgba   RGBA8 pixel buffer.
     * @param width  Image width in pixels.
     * @param height Image height in pixels.
     * @param pitch  Distance in bytes between the starts of two rows.
     */
    FIFE_API void dilateAlphaEdges(uint8_t* rgba, uint32_t width, uint32_t height, uint32_t pitch);
} // namespace FIFE

#endif // FIFE_VIDEO_ALPHA_DILATION_H
