// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_GLCORE_DEPTH_H
#define FIFE_GLCORE_DEPTH_H

#include "video/glcore/glcontext.h"
#include "video/glcore/glcore_bridge.h"

namespace FIFE
{
    inline bool glcorePixelDepthSupported(GLProfile profile, bool hasFragDepthExt)
    {
        if (profile == GLProfile::ES2) {
            return hasFragDepthExt;
        }
        return true;
    }

    struct GLCoreDepthDecision
    {
            bool enabled{false};
            char const * reason{"no depth map"};
    };

    /** Failure-atomic decision for submitting one depth-mapped quad.
     * Any unsupported capability or invalid asset/range/window disables the whole
     * depth path for that submission (never a partial depth-write state).
     */
    inline GLCoreDepthDecision glcoreDepthSubmissionDecision(
        GLProfile profile, bool hasFragDepthExt, bool hasDepthTexture, bool validRange, bool validWindow = true)
    {
        if (!hasDepthTexture) {
            return {false, "no depth map"};
        }
        if (!glcorePixelDepthSupported(profile, hasFragDepthExt)) {
            return {false, "fragment depth unsupported"};
        }
        if (!validRange) {
            return {false, "invalid depth range"};
        }
        if (!validWindow) {
            return {false, "invalid depth window"};
        }
        return {true, "enabled"};
    }

    inline GLCoreDepthParams glcoreDepthParamsAllowed(bool supported, GLCoreDepthParams const & depth)
    {
        return supported ? depth : GLCoreDepthParams{};
    }
} // namespace FIFE

#endif
