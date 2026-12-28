// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "enginesettings.h"

// Standard C++ library includes
#include <algorithm>
#include <format>
#include <string>
#include <vector>

// 3rd party library includes
#include <SDL3/SDL.h>

// FIFE includes
#include "platform.h"
#include "util/base/exception.h"
#include "util/log/logger.h"

namespace FIFE
{
    namespace
    {
        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_CONTROLLER);
            return log;
        }
    } // namespace

    constexpr float MAXIMUM_VOLUME = 10.0F;

    EngineSettings::EngineSettings() :
        m_bitsperpixel(0),
        m_fullscreen(false),
        m_refreshRate(60),
        m_displayIndex(0),
        m_windowX(-1),
        m_windowY(-1),
        m_vSync(false),
        m_windowResizable(true),
        m_windowScalingMode(0),
        m_guiScalingEnabled(true),
        m_cursorScale(1.0F),

        m_initialvolume(MAXIMUM_VOLUME / 2.0F),
        m_renderbackend("SDL"),
        m_sdlremovefakealpha(false),
        m_oglcompressimages(false),
        m_ogluseframebuffer(true),
        m_oglusenpot(true),
        m_oglMipmapping(false),
        m_oglMonochrome(false),
        m_oglTextureFilter(TEXTURE_FILTER_NONE),
        m_oglDepthBuffer(false),
        m_alphaTestValue(0.3F),
        m_screenwidth(800),
        m_screenheight(600),
        m_requestedScreenWidth(800),
        m_requestedScreenHeight(600),
        m_windowtitle("FIFE"),

        m_defaultfontid("SystemDefault"),
        m_defaultfontsize(8),
        m_defaultfontglyphs("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,!?-+/():;%&`'*#=[]\\\""),
        m_iscolorkeyenabled(false),
        m_colorkey{.r = 255, .g = 0, .b = 255, .a = 255},
        m_videodriver(
#ifdef FIFE_OS_LINUX
            "x11"
#elifdef FIFE_OS_WINDOWS
            "opengl"
#elifdef FIFE_OS_MACOS
            "x11"
#else
            ""
#endif
            ),
        m_lighting(0),
        m_isframelimit(false),
        m_framelimit(60),
        m_mousesensitivity(0.0F),
        m_mouseacceleration(false),
        m_nativeimagecursor(false),
        m_joystickSupport(false)
    {
    }

    EngineSettings::~EngineSettings() = default;

    void EngineSettings::setBitsPerPixel(uint8_t bitsperpixel)
    {
        std::vector<uint8_t> pv = getPossibleBitsPerPixel();
        auto i                  = std::ranges::find(pv, bitsperpixel);
        if (i != pv.end()) {
            m_bitsperpixel = bitsperpixel;
            return;
        }

        // FL_WARN(
        // _log(),
        // std::format(
        // "EngineSettings::setBitsPerPixel() -  Tried to set screen bpp to an unsupporded value of {}.  "
        // "Setting bpp to use the default value of 0 (the current screen bpp)",
        // bitsperpixel));

        m_bitsperpixel = 0; // default value
    }

    /* static */ std::vector<uint8_t> EngineSettings::getPossibleBitsPerPixel()
    {
        std::vector<uint8_t> tmp;
        tmp.push_back(0);
        tmp.push_back(16);
        tmp.push_back(24);
        tmp.push_back(32);
        return tmp;
    }

    void EngineSettings::setInitialVolume(float volume)
    {
        if (volume > getMaxVolume() || volume < 0) {
            // FL_WARN(
            // _log(),
            // std::format(
            // "EngineSettings::setInitialVolume() -  Tried to set initial volume to an unsupporded value of "
            // "{}.  Setting volume to the default value of 5 (minumum is 0, maximum is 10)",
            // volume));

            m_initialvolume = 5.0F;
            return;
        }

        m_initialvolume = volume;
    }

    /* static */ float EngineSettings::getMaxVolume()
    {
        return MAXIMUM_VOLUME;
    }

    void EngineSettings::setRenderBackend(std::string const & renderbackend)
    {
        std::vector<std::string> const pv = getPossibleRenderBackends();
        auto i                            = std::ranges::find(pv, renderbackend);
        if (i != pv.end()) {
            m_renderbackend = renderbackend;
            return;
        }
        // FL_WARN(
        // _log(),
        // std::format(
        // "EngineSettings::setRenderBackend() - {} is not a valid render backend .  Setting the render "
        // "backend to the default value of \"SDL\".",
        // renderbackend));

        m_renderbackend = "SDL";
    }

    std::vector<std::string> EngineSettings::getPossibleRenderBackends()
    {
        std::vector<std::string> tmp;
        tmp.emplace_back("SDL");
        tmp.emplace_back("OpenGL");
#ifdef HAVE_OPENGL_CORE
        tmp.emplace_back("OpenGL_CORE");
#endif
#ifdef HAVE_OPENGL_ES2
        tmp.emplace_back("GLES2");
#endif
#ifdef HAVE_OPENGL_43
        tmp.emplace_back("OpenGL_43");
#endif
#ifdef HAVE_OPENGLES_31
        tmp.emplace_back("GLES_31");
#endif
        tmp.emplace_back("DUMMY_NULL");
        tmp.emplace_back("DUMMY_SURFACE");
        return tmp;
    }

    void EngineSettings::setSDLRemoveFakeAlpha(bool sdlremovefakealpha)
    {
        m_sdlremovefakealpha = sdlremovefakealpha;
    }

    void EngineSettings::setGLCompressImages(bool oglcompressimages)
    {
        m_oglcompressimages = oglcompressimages;
    }

    void EngineSettings::setGLUseFramebuffer(bool ogluseframebuffer)
    {
        m_ogluseframebuffer = ogluseframebuffer;
    }

    void EngineSettings::setGLUseNPOT(bool oglusenpot)
    {
        m_oglusenpot = oglusenpot;
    }

    void EngineSettings::setGLTextureFiltering(TextureFiltering filter)
    {
        m_oglTextureFilter = filter;
    }

    TextureFiltering EngineSettings::getGLTextureFiltering() const
    {
        return m_oglTextureFilter;
    }

    void EngineSettings::setGLUseMipmapping(bool mipmapping)
    {
        m_oglMipmapping = mipmapping;
    }

    bool EngineSettings::isGLUseMipmapping() const
    {
        return m_oglMipmapping;
    }

    void EngineSettings::setGLUseMonochrome(bool monochrome)
    {
        m_oglMonochrome = monochrome;
    }

    bool EngineSettings::isGLUseMonochrome() const
    {
        return m_oglMonochrome;
    }

    void EngineSettings::setGLUseDepthBuffer(bool buffer)
    {
        m_oglDepthBuffer = buffer;
    }

    bool EngineSettings::isGLUseDepthBuffer() const
    {
        return m_oglDepthBuffer;
    }

    void EngineSettings::setGLAlphaTestValue(float alpha)
    {
        m_alphaTestValue = alpha;
    }

    float EngineSettings::getGLAlphaTestValue() const
    {
        return m_alphaTestValue;
    }

    void EngineSettings::setScreenWidth(uint16_t screenwidth)
    {
        m_screenwidth          = screenwidth;
        m_requestedScreenWidth = screenwidth;
    }

    void EngineSettings::setScreenHeight(uint16_t screenheight)
    {
        m_screenheight          = screenheight;
        m_requestedScreenHeight = screenheight;
    }

    void EngineSettings::setDefaultFontId(std::string const & id)
    {
        m_defaultfontid = id;
    }

    void EngineSettings::setDefaultFontSize(uint16_t defaultfontsize)
    {
        m_defaultfontsize = defaultfontsize;
    }

    void EngineSettings::setDefaultFontGlyphs(std::string const & defaultfontglyphs)
    {
        m_defaultfontglyphs = defaultfontglyphs;
    }

    void EngineSettings::setWindowTitle(std::string const & title)
    {
        m_windowtitle = title;
    }

    void EngineSettings::setWindowIcon(std::string const & icon)
    {
        m_windowicon = icon;
    }

    void EngineSettings::setColorKeyEnabled(bool colorkeyenable)
    {
        m_iscolorkeyenabled = colorkeyenable;
    }

    bool EngineSettings::isColorKeyEnabled() const
    {
        return m_iscolorkeyenabled;
    }

    void EngineSettings::setColorKey(uint8_t r, uint8_t g, uint8_t b)
    {
        m_colorkey.r = r;
        m_colorkey.g = g;
        m_colorkey.b = b;
    }

    SDL_Color const & EngineSettings::getColorKey() const
    {
        return m_colorkey;
    }

    void EngineSettings::setVideoDriver(std::string const & driver)
    {
        // Validate against the video drivers SDL provides.
        // SDL matches names case-insensitively (SDL_VideoInit uses SDL_strncasecmp)
        // and also supports comma-separated fallback lists.
        // We validate the single name form and store the canonical SDL name.
        if (!driver.empty()) {
            std::string canonical;
            for (int i = 0, count = SDL_GetNumVideoDrivers(); i != count; ++i) {
                if (SDL_strcasecmp(SDL_GetVideoDriver(i), driver.c_str()) == 0) {
                    canonical = SDL_GetVideoDriver(i);
                    break;
                }
            }
            if (canonical.empty()) {
                FL_WARN(
                    _log(),
                    std::format(
                        "EngineSettings::setVideoDriver() - {} is not a valid video driver. "
                        "Reverting to the default driver (SDL chooses).",
                        driver));
                m_videodriver = "";
                return;
            }
            m_videodriver = canonical;
            return;
        }
        m_videodriver = driver;
    }

    std::string const & EngineSettings::getVideoDriver() const
    {
        return m_videodriver;
    }
    void EngineSettings::setLightingModel(uint32_t lighting)
    {
        if (lighting <= 2) {
            m_lighting = lighting;
            return;
        }

        // FL_WARN(
        // _log(),
        // std::format(
        // "EngineSettings::setLightingModel() - {} is not a valid lighting model..  Setting the lighting "
        // "model to the default value of 0 (off)",
        // lighting));

        m_lighting = 0;
    }

    void EngineSettings::setFrameLimitEnabled(bool limited)
    {
        m_isframelimit = limited;
    }

    bool EngineSettings::isFrameLimitEnabled() const
    {
        return m_isframelimit;
    }

    void EngineSettings::setFrameLimit(uint16_t framelimit)
    {
        m_framelimit = framelimit;
    }

    uint16_t EngineSettings::getFrameLimit() const
    {
        return m_framelimit;
    }

    void EngineSettings::setMouseSensitivity(float sens)
    {
        m_mousesensitivity = sens;
    }

    float EngineSettings::getMouseSensitivity() const
    {
        return m_mousesensitivity;
    }

    void EngineSettings::setMouseAccelerationEnabled(bool acceleration)
    {
        m_mouseacceleration = acceleration;
    }

    bool EngineSettings::isMouseAccelerationEnabled() const
    {
        return m_mouseacceleration;
    }

    void EngineSettings::setNativeImageCursorEnabled(bool nativeimagecursor)
    {
        m_nativeimagecursor = nativeimagecursor;
    }

    bool EngineSettings::isNativeImageCursorEnabled() const
    {
        return m_nativeimagecursor;
    }

    void EngineSettings::setJoystickSupport(bool support)
    {
        m_joystickSupport = support;
    }

    bool EngineSettings::isJoystickSupport() const
    {
        return m_joystickSupport;
    }
} // namespace FIFE
