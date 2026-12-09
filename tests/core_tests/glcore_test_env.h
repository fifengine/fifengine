// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_GLCORE_TEST_ENV_H
#define FIFE_GLCORE_TEST_ENV_H

#include <cstdlib>
#include <string>

#include "video/glcore/glcontext.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

namespace glcore_test
{
    /** In a configured GL environment (FIFE_GL_REQUIRE_CONTEXT=1) a missing
     * context is a failure; otherwise the case is skipped so builds without
     * any GL implementation still pass.
     */
    inline void skipOrFail(char const * reason)
    {
#ifdef _MSC_VER
        char* required = nullptr;
        size_t length  = 0;
        std::string flag;
        if (_dupenv_s(&required, &length, "FIFE_GL_REQUIRE_CONTEXT") == 0) {
            flag = required != nullptr ? required : "";
        }
        std::free(required);
#else
        char const * required  = std::getenv("FIFE_GL_REQUIRE_CONTEXT");
        std::string const flag = required != nullptr ? required : "";
#endif
        if (flag == "1" || flag == "true" || flag == "TRUE") {
            FAIL(reason);
        }
        SKIP(reason);
    }

    /** Core-profile-only cases are compiled in the ES2 build too; there they
     * must skip instead of failing even in a configured GL environment.
     */
    inline void skipIfOtherProfile(char const * reason)
    {
#ifdef HAVE_OPENGL_ES2
        SKIP(reason);
#else
        skipOrFail(reason);
#endif
    }

    /** ES2-only cases are compiled in the core build too and must skip there. */
    inline void skipIfES2Only(char const * reason)
    {
#ifdef HAVE_OPENGL_CORE
        SKIP(reason);
#else
        skipOrFail(reason);
#endif
    }

    /** The GL context config matching the profile this binary was built for.
     * Context-dependent tests must use this instead of hardcoding a profile.
     *
     * The profile macros are mutually exclusive per build. ES31 implies ES2,
     * so the ES31 check must stay first; the remaining order is arbitrary.
     */
    inline FIFE::GLContextConfig testContextConfig()
    {
#if defined(HAVE_OPENGLES_31)
        return FIFE::makeES31Config();
#elif defined(HAVE_OPENGL_ES2)
        return FIFE::makeES2Config();
#elif defined(HAVE_OPENGL_43)
        return FIFE::makeCore43Config();
#else
        return FIFE::makeCore33Config();
#endif
    }
} // namespace glcore_test

#endif
