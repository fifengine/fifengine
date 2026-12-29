// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "devicecaps.h"

// Standard C++ library includes
#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>
#include <limits>
#include <span>
#include <string>
#include <vector>

// 3rd party library includes
#include <SDL3/SDL.h>
#include <SDL3/SDL_video.h>

// FIFE includes
#include "renderbackend.h"
#include "util/base/exception.h"

namespace FIFE
{

    DeviceCaps::DeviceCaps() : m_videoDriverName("dummy"), m_renderDriverIndex(-1)
    {
    }

    DeviceCaps::~DeviceCaps() = default;

    ScreenMode::ScreenMode() : m_width(0), m_height(0), m_refreshRate(0.0F), m_format(0), m_depth(0)
    {
    }

    ScreenMode::ScreenMode(uint32_t width, uint32_t height, float refreshRate, uint32_t format, uint32_t depth) :
        m_width(width), m_height(height), m_refreshRate(refreshRate), m_format(format), m_depth(depth)
    {
    }

    void DeviceCaps::reset()
    {
        m_renderDriverName  = "";
        m_renderDriverIndex = -1;

        fillAvailableDrivers();
    }

    void DeviceCaps::fillAvailableDrivers()
    {
        // video driver section (x11, windows, dummy, ...)
        m_availableVideoDrivers.clear();
        int const driverCount = SDL_GetNumVideoDrivers();
        for (int i = 0; i != driverCount; ++i) {
            std::string const driver(SDL_GetVideoDriver(i));
            m_availableVideoDrivers.push_back(driver);
        }
        char const * currentVideoDriver = SDL_GetCurrentVideoDriver();
        m_videoDriverName = currentVideoDriver != nullptr ? std::string(currentVideoDriver) : std::string();

        // render driver section (opengl, direct3d, software, ...)
        m_availableRenderDrivers.clear();
        int const renderDriverCount = SDL_GetNumRenderDrivers();
        for (int i = 0; i < renderDriverCount; ++i) {
            char const * name = SDL_GetRenderDriver(i);
            if (name != nullptr) {
                m_availableRenderDrivers.emplace_back(name);
            }
        }
    }

    void DeviceCaps::fillDeviceCaps()
    {
        fillAvailableDrivers();
    }

    void DeviceCaps::setRenderDriverName(std::string const & driver)
    {
        bool found = false;
        assert(m_availableRenderDrivers.size() <= std::numeric_limits<uint8_t>::max());
        uint8_t const driverCount = static_cast<uint8_t>(m_availableRenderDrivers.size());
        for (uint8_t i = 0; i != driverCount; i++) {
            if (driver == m_availableRenderDrivers.at(i)) {
                m_renderDriverName  = driver;
                m_renderDriverIndex = static_cast<int8_t>(i);
                found               = true;
                break;
            }
        }
        if (!found) {
            if (!driver.empty()) {
                throw NotSupported("Could not find a matching render driver!");
            }
            m_renderDriverName  = "";
            m_renderDriverIndex = -1;
        }
        // refill
        fillDeviceCaps();
    }

    /* static */ uint8_t DeviceCaps::getDisplayCount()
    {
        int displayCount        = 0;
        SDL_DisplayID* displays = SDL_GetDisplays(&displayCount);
        SDL_free(displays);
        assert(displayCount >= 0);
        assert(std::cmp_less_equal(displayCount, std::numeric_limits<uint8_t>::max()));
        return static_cast<uint8_t>(displayCount);
    }

    /* static */ SDL_DisplayID DeviceCaps::getDisplayId(uint8_t display)
    {
        int count               = 0;
        SDL_DisplayID* displays = SDL_GetDisplays(&count);
        if (displays == nullptr || count <= 0 || display >= static_cast<uint8_t>(count)) {
            if (displays != nullptr) {
                SDL_free(static_cast<void*>(displays));
            }
            throw NotSupported("Could not find a matching display!");
        }
        std::span<SDL_DisplayID> const displaysView(displays, static_cast<size_t>(count));
        SDL_DisplayID const displayId = displaysView.subspan(static_cast<size_t>(display), 1).front();
        SDL_free(displays);
        return displayId;
    }

    /* static */ SDL_DisplayMode const * DeviceCaps::getDesktopMode(uint8_t display)
    {
        SDL_DisplayID const displayId = getDisplayId(display);
        SDL_DisplayMode const * mode  = SDL_GetDesktopDisplayMode(displayId);
        if (mode == nullptr) {
            throw SDLException(SDL_GetError());
        }
        return mode;
    }

    /* static */ std::string DeviceCaps::getDisplayName(uint8_t display)
    {
        char const * name = SDL_GetDisplayName(getDisplayId(display));
        return name != nullptr ? std::string(name) : std::string();
    }

    /* static */ uint32_t DeviceCaps::getDesktopFormat(uint8_t display)
    {
        return getDesktopMode(display)->format;
    }

    /* static */ int32_t DeviceCaps::getDesktopRefreshRate(uint8_t display)
    {
        return static_cast<int32_t>(getDesktopMode(display)->refresh_rate);
    }

    /* static */ int32_t DeviceCaps::getDesktopWidth(uint8_t display)
    {
        return getDesktopMode(display)->w;
    }

    /* static */ int32_t DeviceCaps::getDesktopHeight(uint8_t display)
    {
        return getDesktopMode(display)->h;
    }

    /* static */ Rect DeviceCaps::getDisplayBounds(uint8_t display)
    {
        SDL_DisplayID const displayId = getDisplayId(display);

        SDL_Rect srec;
        if (!SDL_GetDisplayBounds(displayId, &srec)) {
            throw SDLException(SDL_GetError());
        }

        // SDL can occasionally report unusable bounds on X11/Xvfb (e.g. height 0).
        // Fall back to desktop mode dimensions to keep window creation valid.
        if (srec.w <= 0 || srec.h <= 0) {
            SDL_DisplayMode const * mode = SDL_GetDesktopDisplayMode(displayId);
            if (mode == nullptr) {
                throw SDLException(SDL_GetError());
            }
            srec.x = 0;
            srec.y = 0;
            srec.w = mode->w;
            srec.h = mode->h;
        }
        Rect rec(srec.x, srec.y, srec.w, srec.h);
        return rec;
    }

    /* static */ std::vector<ScreenMode> DeviceCaps::getSupportedScreenModes(uint8_t display)
    {
        std::vector<ScreenMode> modes;
        SDL_DisplayID const displayId = getDisplayId(display);

        int modeCount              = 0;
        SDL_DisplayMode** sdlModes = SDL_GetFullscreenDisplayModes(displayId, &modeCount);
        if (sdlModes == nullptr || modeCount <= 0) {
            if (sdlModes != nullptr) {
                SDL_free(static_cast<void*>(sdlModes));
            }
            // A display without any reported mode is not an error, the caller
            // simply gets an empty list to fall back on.
            return modes;
        }

        modes.reserve(static_cast<size_t>(modeCount));
        std::span<SDL_DisplayMode*> const sdlModeView(sdlModes, static_cast<size_t>(modeCount));
        for (int i = 0; i < modeCount; ++i) {
            SDL_DisplayMode const * sdlMode = sdlModeView.subspan(static_cast<size_t>(i), 1).front();
            if (sdlMode == nullptr) {
                continue;
            }
            uint32_t depth                         = 0;
            SDL_PixelFormatDetails const * details = SDL_GetPixelFormatDetails(sdlMode->format);
            if (details != nullptr) {
                depth = details->bits_per_pixel;
            }
            modes.emplace_back(
                static_cast<uint32_t>(sdlMode->w),
                static_cast<uint32_t>(sdlMode->h),
                sdlMode->refresh_rate,
                static_cast<uint32_t>(sdlMode->format),
                depth);
        }

        SDL_free(static_cast<void*>(sdlModes));
        return modes;
    }

} // namespace FIFE
