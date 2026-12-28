// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_DEVICECAPS_H
#define FIFE_DEVICECAPS_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <string>
#include <vector>
// 3rd party library includes
#include <SDL3/SDL.h>

// FIFE includes
#include "util/structures/rect.h"

namespace FIFE
{

    /** Describes a single video mode a display can be switched to.
     */
    class FIFE_API ScreenMode
    {
        public:
            /** Default constructor, creates an empty mode.
             */
            ScreenMode();

            /** Constructor.
             * @param width width in pixels
             * @param height height in pixels
             * @param refreshRate refresh rate in Hz
             * @param format the SDL pixel format of the mode
             * @param depth color depth in bits per pixel
             */
            ScreenMode(uint32_t width, uint32_t height, float refreshRate, uint32_t format, uint32_t depth);

            /** Returns the width in pixels.
             */
            uint32_t getWidth() const
            {
                return m_width;
            }

            /** Returns the height in pixels.
             */
            uint32_t getHeight() const
            {
                return m_height;
            }

            /** Returns the refresh rate in Hz.
             */
            float getRefreshRate() const
            {
                return m_refreshRate;
            }

            /** Returns the SDL pixel format of the mode.
             */
            uint32_t getFormat() const
            {
                return m_format;
            }

            /** Returns the color depth in bits per pixel.
             */
            uint32_t getDepth() const
            {
                return m_depth;
            }

        private:
            uint32_t m_width;
            uint32_t m_height;
            float m_refreshRate;
            uint32_t m_format;
            uint32_t m_depth;
    }; // ScreenMode

    class FIFE_API DeviceCaps
    {
        public:
            /** Constructor.
             */
            DeviceCaps();

            /** Destructor.
             */
            ~DeviceCaps();

            /** Should be called AFTER SDL_Init() has been called
             */
            void fillDeviceCaps();

            /** Clears all information gathered for the device
             */
            void reset();

            /** Gets the available video drivers for your operating system
             */
            std::vector<std::string> const & getAvailableVideoDrivers() const
            {
                return m_availableVideoDrivers;
            };

            /** Gets the available render drivers for your operating system
             */
            std::vector<std::string> const & getAvailableRenderDrivers() const
            {
                return m_availableRenderDrivers;
            };

            /** Returns the name of the current video driver.
             */
            std::string const & getVideoDriverName() const
            {
                return m_videoDriverName;
            }

            /** Sets the name of the video driver.
             */
            void setVideoDriverName(std::string const & driver)
            {
                m_videoDriverName = driver;
            }

            /** Returns the name of the current render driver or
             *  an empty string to initialize the first one supporting the requested flags.
             */
            std::string const & getRenderDriverName() const
            {
                return m_renderDriverName;
            }

            /** Sets the name of the render driver.
             */
            void setRenderDriverName(std::string const & driver);

            /** Returns the number of displays.
             */
            static uint8_t getDisplayCount();

            /** Returns the display name for the given display index.
             */
            static std::string getDisplayName(uint8_t display = 0);

            /** Returns the SDL_PixelFormatEnum of the desktop for the given display index.
             */
            static uint32_t getDesktopFormat(uint8_t display = 0);

            /** Returns the refresh rate in Hz of the desktop for the given display index.
             */
            static int32_t getDesktopRefreshRate(uint8_t display = 0);

            /** Returns the width of the desktop resolution for the given display index.
             */
            static int32_t getDesktopWidth(uint8_t display = 0);

            /** Returns the height of the desktop resolution for the given display index.
             */
            static int32_t getDesktopHeight(uint8_t display = 0);

            /** Returns the bounding points for the given display index.
             *
             *  The rectangle uses SDL's screen coordinate space: pixels on
             *  Windows and points on macOS, the same space as window sizes and
             *  positions. Use Display::getUsableBounds() when positioning a
             *  windowed window so it does not overlap a taskbar or dock.
             */
            static Rect getDisplayBounds(uint8_t display = 0);

            /** Returns the video modes the given display supports.
             * Requires that SDL video was initialized, otherwise the
             * result is empty.
             */
            static std::vector<ScreenMode> getSupportedScreenModes(uint8_t display = 0);

        private:
            std::string m_videoDriverName;
            std::vector<std::string> m_availableVideoDrivers;

            std::string m_renderDriverName;
            int8_t m_renderDriverIndex;
            std::vector<std::string> m_availableRenderDrivers;

            static SDL_DisplayID getDisplayId(uint8_t display);
            static SDL_DisplayMode const * getDesktopMode(uint8_t display);

            /** Called in the constructor.  No need for anyone to call this
             */
            void fillAvailableDrivers();
    }; // DeviceCaps
} // namespace FIFE

#endif // FIFE_DEVICECAPS_H
