// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_GLCORE_DEPTH_H
#define FIFE_GLCORE_DEPTH_H

#include "video/glcore/glcontext.h"

namespace FIFE
{
    inline bool glcorePixelDepthSupported(GLProfile profile, bool hasFragDepthExt)
    {
        if (profile == GLProfile::ES2) {
            return hasFragDepthExt;
        }
        return true;
    }
} // namespace FIFE

#endif
