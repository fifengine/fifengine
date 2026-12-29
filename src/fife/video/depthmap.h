// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_VIDEO_DEPTHMAP_H
#define FIFE_VIDEO_DEPTHMAP_H

#include <algorithm>
#include <cmath>

namespace FIFE
{
    inline float computeDepthFromAnchor(
        float anchorDepth, float t, float offsetNear, float offsetFar, float windowNear, float windowFar)
    {
        float const clampedT = std::clamp(t, 0.0F, 1.0F);
        float const d        = anchorDepth + (offsetNear + ((offsetFar - offsetNear) * clampedT));
        float const denom    = windowFar - windowNear;
        if (denom == 0.0F) {
            return std::clamp(d, 0.0F, 1.0F);
        }
        return std::clamp((d - windowNear) / denom, 0.0F, 1.0F);
    }

    inline bool validateDepthRange(float offsetNear, float offsetFar)
    {
        if (!std::isfinite(offsetNear) || !std::isfinite(offsetFar)) {
            return false;
        }
        if (offsetNear > offsetFar) {
            return false;
        }
        // Extreme magnitudes collapse distinct anchors when clamped; reject atomically.
        constexpr float kMaxAbsOffset = 1000000.0F;
        return std::abs(offsetNear) <= kMaxAbsOffset && std::abs(offsetFar) <= kMaxAbsOffset;
    }

    inline bool validateDepthWindow(float windowNear, float windowFar)
    {
        return std::isfinite(windowNear) && std::isfinite(windowFar) && windowNear < windowFar;
    }
} // namespace FIFE

#endif
