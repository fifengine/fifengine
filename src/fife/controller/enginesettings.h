// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_ENGINESETTINGS_H
#define FIFE_ENGINESETTINGS_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <string>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "util/base/exception.h"
#include "video/renderbackend.h"

namespace FIFE
{
    class Engine;
    class NotSupported;

    /**
     * This class defines the engine settings on engine init
     */
    class FIFE_API EngineSettings
    {
        public:
            /**
             * Constructor
             */
            EngineSettings();

            /**
             * Destructor
             */
            ~EngineSettings();

            /**
             * Sets bits per pixel
             *
             * @see getPossibleBitsPerPixel
             */
            void setBitsPerPixel(uint8_t bitsperpixel);

            /**
             * Gets currently set bits per pixel value
             */
            uint8_t getBitsPerPixel() const
            {
                return m_bitsperpixel;
            }

            /**
             * Gets all possible bits per pixel values
             */
            static std::vector<uint8_t> getPossibleBitsPerPixel();

            /**
             * Sets fullscreen / windowed mode
             */
            void setFullScreen(bool fullscreen)
            {
                m_fullscreen = fullscreen;
            }

            /**
             * True, if set to fullscreen. False = windowed
             */
            bool isFullScreen() const
            {
                return m_fullscreen;
            }

            /**
             * Sets refresh rate
             */
            void setRefreshRate(uint16_t rate)
            {
                m_refreshRate = rate;
            }

            /**
             * Gets the refresh rate
             */
            uint16_t getRefreshRate() const
            {
                return m_refreshRate;
            }

            /**
             * Sets display index, starts with 0
             */
            void setDisplay(uint8_t display)
            {
                m_displayIndex = display;
            }

            /**
             * Gets the display index, starts with 0
             */
            uint8_t getDisplay() const
            {
                return m_displayIndex;
            }

            /**
             * Sets window X position (-1 = use default/centered)
             */
            void setWindowPositionX(int32_t x)
            {
                m_windowX = x;
            }

            /**
             * Gets the window X position (-1 = use default/centered)
             */
            int32_t getWindowPositionX() const
            {
                return m_windowX;
            }

            /**
             * Sets window Y position (-1 = use default/centered)
             */
            void setWindowPositionY(int32_t y)
            {
                m_windowY = y;
            }

            /**
             * Gets the window Y position (-1 = use default/centered)
             */
            int32_t getWindowPositionY() const
            {
                return m_windowY;
            }

            /**
             * Sets Vsync. Synchronized updates with vertical refresh rate.
             */
            void setVSync(bool vsync)
            {
                m_vSync = vsync;
            }

            /**
             * True, if vsync is enable, otherwise false.
             */
            bool isVSync() const
            {
                return m_vSync;
            }

            /**
             * Sets whether the window should be resizable by the user.
             */
            void setWindowResizable(bool resizable)
            {
                m_windowResizable = resizable;
            }

            /**
             * Returns whether the window is resizable by the user.
             */
            bool isWindowResizable() const
            {
                return m_windowResizable;
            }

            /**
             * Sets the window scaling mode (Linear, Integer, Nearest).
             */
            void setWindowScalingMode(uint8_t mode)
            {
                m_windowScalingMode = mode;
            }

            /**
             * Returns the window scaling mode.
             */
            uint8_t getWindowScalingMode() const
            {
                return m_windowScalingMode;
            }

            /**
             * Enables or disables GUI font/metric scaling for the display's
             * content scale. Enabled by default. Applications that implement
             * their own HUD scaling can turn this off to avoid double scaling.
             *
             * This does not affect the window pixel/point ratio used by the
             * renderer.
             */
            void setGUIScalingEnabled(bool enabled)
            {
                m_guiScalingEnabled = enabled;
            }

            /**
             * Returns whether GUI scaling for display content scale is enabled.
             */
            bool isGUIScalingEnabled() const
            {
                return m_guiScalingEnabled;
            }

            /**
             * Sets the used SDL render driver. Values depends on platform
             * and is useless for the OpenGL backend.
             * If none is set, SDL use the first one that supports the requested flags.
             *
             * @see DeviceCaps::getAvailableRenderDrivers()
             */
            void setSDLDriver(std::string const & driver)
            {
                m_renderDriver = driver;
            }

            /**
             * Gets the used SDL render driver.
             * Default is a empty string, that indicates SDL chooses the driver.
             *
             * @see setSDLDriver()
             */
            std::string const & getSDLDriver() const
            {
                return m_renderDriver;
            }

            /**
             * Sets initial engine sound volume
             *
             *  @see getInitialMaxVolume
             */
            void setInitialVolume(float volume);

            /**
             * Gets initial engine sound volume
             */
            float getInitialVolume() const
            {
                return m_initialvolume;
            }

            /**
             * Gets maximum volume that can be set
             */
            static float getMaxVolume();

            /**
             * Sets name for renderbackend
             *
             * @see getPossibleRenderBackends
             */
            void setRenderBackend(std::string const & renderbackend);

            /**
             * Gets currently set renderbackend name
             */
            std::string const & getRenderBackend() const
            {
                return m_renderbackend;
            }

            /**
             * Gets currently set renderbackend name
             */
            std::string const & getRenderBackend()
            {
                return m_renderbackend;
            }

            /**
             * Gets all possible renderbackend names
             */
            std::vector<std::string> getPossibleRenderBackends();

            /**
             * Sets if fake alpha is removed in SDL renderbackend
             */
            void setSDLRemoveFakeAlpha(bool sdlremovefakealpha);

            /**
             * Tells if fake alpha is removed in SDL renderbackend
             */
            bool isSDLRemoveFakeAlpha() const
            {
                return m_sdlremovefakealpha;
            }

            /**
             * Sets if images are compress by video driver in OpenGL renderbackend
             */
            void setGLCompressImages(bool oglcompressimages);

            /**
             * Tells if images are compress by video driver in OpenGL renderbackend
             */
            bool isGLCompressImages() const
            {
                return m_oglcompressimages;
            }

            /**
             * Sets if OpenGL renderbackend should use FramebufferObject (when available)
             */
            void setGLUseFramebuffer(bool ogluseframebuffer);

            /**
             * Tells if OpenGL renderbackend should use FramebufferObject
             */
            bool isGLUseFramebuffer() const
            {
                return m_ogluseframebuffer;
            }

            /**
             * Sets if OpenGL renderbackend should use NPOT Textures (when available)
             */
            void setGLUseNPOT(bool oglusenpot);

            /**
             * Tells if OpenGL renderbackend should use NPOT Textures
             */
            bool isGLUseNPOT() const
            {
                return m_oglusenpot;
            }

            /**
             * Sets texture filtering method for OpenGL renderbackend.
             */
            void setGLTextureFiltering(TextureFiltering filter);

            /**
             * Gets current texture filter which uses OpenGL.
             */
            TextureFiltering getGLTextureFiltering() const;

            /**
             * Sets if OpenGL renderbackend should use mipmapping.
             */
            void setGLUseMipmapping(bool mipmapping);

            /**
             * Tells if OpenGL renderbackend should use mipmapping.
             */
            bool isGLUseMipmapping() const;

            /**
             * Sets if OpenGL renderbackend should render only monochrome.
             */
            void setGLUseMonochrome(bool monochrome);

            /**
             * Tells if OpenGL renderbackend should render only monochrome.
             */
            bool isGLUseMonochrome() const;

            /**
             * Sets if OpenGL renderbackend should use depth buffer.
             */
            void setGLUseDepthBuffer(bool buffer);

            /**
             * Tells if OpenGL renderbackend should use depth buffer.
             */
            bool isGLUseDepthBuffer() const;

            /**
             * Sets alpha test value for OpenGL renderbackend.
             */
            void setGLAlphaTestValue(float alpha);

            /**
             * Gets current alpha test value which uses OpenGL.
             */
            float getGLAlphaTestValue() const;

            /**
             * Sets the requested screen width in points.
             *
             * Engine::init() uses this as the window size request, clamped to
             * the target display. After init, getScreenWidth() reports the
             * effective window width; getRequestedScreenWidth() keeps the value
             * that was asked for.
             */
            void setScreenWidth(uint16_t screenwidth);

            /**
             * Gets the effective screen (window) width in points.
             *
             * After Engine::init() this is kept in sync with the live window
             * and matches Window::getWidthInPoints(). It is the value legacy
             * applications should use for viewport sizing.
             */
            uint16_t getScreenWidth() const
            {
                return m_screenwidth;
            }

            /**
             * Gets the width that was requested before Engine::init() (or the
             * last value passed to setScreenWidth()).
             *
             * Unlike getScreenWidth(), this value is never overwritten with the
             * actual window size, so settings dialogs can show what the
             * application asked for even when the display clamps it.
             */
            uint16_t getRequestedScreenWidth() const
            {
                return m_requestedScreenWidth;
            }

            /**
             * Sets the requested screen height in points.
             *
             * @see setScreenWidth
             */
            void setScreenHeight(uint16_t screenheight);

            /**
             * Gets the effective screen (window) height in points.
             *
             * @see getScreenWidth
             */
            uint16_t getScreenHeight() const
            {
                return m_screenheight;
            }

            /**
             * Gets the height that was requested before Engine::init() (or the
             * last value passed to setScreenHeight()).
             *
             * @see getRequestedScreenWidth
             */
            uint16_t getRequestedScreenHeight() const
            {
                return m_requestedScreenHeight;
            }

            /**
             * Sets font search paths (list of directories to search for font files)
             */
            void setFontPaths(std::vector<std::string> const & fontpaths)
            {
                m_fontpaths = fontpaths;
            }

            /**
             * Gets font search paths
             */
            std::vector<std::string> const & getFontPaths() const
            {
                return m_fontpaths;
            }

            /**
             * Sets font id for default font
             */
            void setDefaultFontId(std::string const & id);

            /**
             * Gets current font id for default font
             */
            std::string const & getDefaultFontId() const
            {
                return m_defaultfontid;
            }

            /**
             * Gets current font id for default font
             */
            std::string const & getDefaultFontId()
            {
                return m_defaultfontid;
            }

            /**
             * Sets path for default font (deprecated - use setDefaultFontId)
             */
            void setDefaultFontPath(std::string const & defaultfontpath)
            {
                m_defaultfontid = defaultfontpath;
            }

            /**
             * Gets current path for default font (deprecated - use getDefaultFontId)
             */
            std::string const & getDefaultFontPath() const
            {
                return m_defaultfontid;
            }

            /**
             * Sets size for default font
             */
            void setDefaultFontSize(uint16_t defaultfontsize);

            /**
             * Gets size for default font
             */
            uint16_t getDefaultFontSize() const
            {
                return m_defaultfontsize;
            }

            /**
             * Sets glyphs for default font
             */
            void setDefaultFontGlyphs(std::string const & defaultfontglyphs);

            /**
             * Gets current glyphs for default font
             */
            std::string const & getDefaultFontGlyphs() const
            {
                return m_defaultfontglyphs;
            }

            /** Gets current glyphs for default font
             */
            std::string const & getDefaultFontGlyphs()
            {
                return m_defaultfontglyphs;
            }

            /**
             * Sets the title of the window
             */
            void setWindowTitle(std::string const & title);

            /**
             * Gets the current window title
             */
            std::string const & getWindowTitle() const
            {
                return m_windowtitle;
            }

            /**
             * Gets the current window title
             */
            std::string const & getWindowTitle()
            {
                return m_windowtitle;
            }

            /**
             * Sets the icon that appears in the window title bar
             */
            void setWindowIcon(std::string const & icon);

            /**
             * Gets the icon in the window title bar
             */
            std::string const & getWindowIcon() const
            {
                return m_windowicon;
            }

            /**
             * Gets the icon in the window title bar
             */
            std::string const & getWindowIcon()
            {
                return m_windowicon;
            }

            /**
             * Sets whether to use the colorkey feature
             */
            void setColorKeyEnabled(bool colorkeyenable);

            /**
             * Gets whether the colorkey feature is in use
             */
            bool isColorKeyEnabled() const;

            /**
             * Sets the global colorkey to use for images
             */
            void setColorKey(uint8_t r, uint8_t g, uint8_t b);

            /**
             * Gets the global colorkey setting
             */
            SDL_Color const & getColorKey() const;

            /**
             * Sets the video driver. Values depends on platform.
             * If none is set, SDL chooses it.
             * Values are validated against the video drivers SDL provides;
             * unknown values revert to the default (SDL chooses).
             *
             * @see DeviceCaps::getAvailableVideoDrivers()
             */
            void setVideoDriver(std::string const & driver);

            /**
             * Gets the video driver.
             * Default is a empty string.
             *
             * @see setVideoDriver()
             */
            std::string const & getVideoDriver() const;

            /**
             * Sets the light model
             */
            void setLightingModel(uint32_t lighting);

            /**
             * Gets the currently set light model
             */
            uint32_t getLightingModel() const
            {
                return m_lighting;
            }

            /**
             * Sets whether to use the frame limiter
             */
            void setFrameLimitEnabled(bool limited);

            /**
             * Gets whether the frame limiter is in use
             */
            bool isFrameLimitEnabled() const;

            /**
             * Sets the frame limit
             */
            void setFrameLimit(uint16_t framelimit);

            /**
             * Gets the frame limit
             */
            uint16_t getFrameLimit() const;

            /**
             * Sets mouse sensitivity
             */
            void setMouseSensitivity(float sens);

            /**
             * Gets mouse sensitivity
             */
            float getMouseSensitivity() const;

            /**
             * Sets mouse acceleration if mouse acceleration is enabled,
             * then the mouse sensitivity is used as speed max.
             */
            void setMouseAccelerationEnabled(bool acceleration);

            /**
             * Returns if mouse acceleration is enabled or not.
             *
             * @return True if mouse acceleration is enabled, false if not.
             */
            bool isMouseAccelerationEnabled() const;

            /**
             * Enables or disables native image cursor.
             *
             * @see Cursor::setNativeImageCursorEnabled()
             */
            void setNativeImageCursorEnabled(bool nativeimagecursor);

            /**
             * Returns whether cursors set to an image or an animation are drawn natively.
             *
             * @see Cursor::setNativeImageCursorEnabled()
             */
            bool isNativeImageCursorEnabled() const;

            /**
             * Sets the scale applied to the cursor. Default is 1.0.
             *
             * This is independent of GUI/DPI scaling and camera zoom; the
             * cursor keeps its own scale.
             *
             * @see Cursor::setScale()
             */
            void setCursorScale(float scale)
            {
                m_cursorScale = scale;
            }

            /**
             * Returns the scale applied to the cursor. Default is 1.0.
             *
             * @see Cursor::getScale()
             */
            float getCursorScale() const
            {
                return m_cursorScale;
            }

            /**
             * Enables or disables joystick and gamepad support.
             */
            void setJoystickSupport(bool support);

            /**
             * Returns whether joystick and gamepad support is enabled or not.
             */
            bool isJoystickSupport() const;

            /** Enables the optional RenderDoc debugger module. */
            void setRenderDocEnabled(bool enabled)
            {
                m_renderDocEnabled = enabled;
            }
            bool isRenderDocEnabled() const
            {
                return m_renderDocEnabled;
            }

            /** Captures the first frame automatically after Engine::init(). */
            void setRenderDocAutoCapture(bool enabled)
            {
                m_renderDocAutoCapture = enabled;
            }
            bool isRenderDocAutoCapture() const
            {
                return m_renderDocAutoCapture;
            }

            /** Enables/disables the in-engine capture hotkey. */
            void setRenderDocHotkeyCapture(bool enabled)
            {
                m_renderDocHotkeyCapture = enabled;
            }
            bool isRenderDocHotkeyCapture() const
            {
                return m_renderDocHotkeyCapture;
            }

            /** SDL key name used for the capture hotkey (default "F12"). */
            void setRenderDocCaptureHotkey(std::string const & key)
            {
                m_renderDocCaptureHotkey = key;
            }
            std::string const & getRenderDocCaptureHotkey() const
            {
                return m_renderDocCaptureHotkey;
            }

            /** Directory for captures; empty uses RenderDoc's own default. */
            void setRenderDocCaptureDirectory(std::string const & directory)
            {
                m_renderDocCaptureDirectory = directory;
            }
            std::string const & getRenderDocCaptureDirectory() const
            {
                return m_renderDocCaptureDirectory;
            }

            void setRenderDocDebugMarkers(bool enabled)
            {
                m_renderDocDebugMarkers = enabled;
            }
            bool isRenderDocDebugMarkers() const
            {
                return m_renderDocDebugMarkers;
            }

            void setRenderDocResourceNaming(bool enabled)
            {
                m_renderDocResourceNaming = enabled;
            }
            bool isRenderDocResourceNaming() const
            {
                return m_renderDocResourceNaming;
            }

            void setRenderDocLogCaptureEvents(bool enabled)
            {
                m_renderDocLogCaptureEvents = enabled;
            }
            bool isRenderDocLogCaptureEvents() const
            {
                return m_renderDocLogCaptureEvents;
            }

            /** Enables the optional Tracy profiler module. */
            void setTracyEnabled(bool enabled)
            {
                m_tracyEnabled = enabled;
            }
            bool isTracyEnabled() const
            {
                return m_tracyEnabled;
            }

            /** Enables Tracy OpenGL GPU zones (requires a glcore backend). */
            void setTracyGPUProfiling(bool enabled)
            {
                m_tracyGPUProfiling = enabled;
            }
            bool isTracyGPUProfiling() const
            {
                return m_tracyGPUProfiling;
            }

            /** Enables named-pool allocation tracking in resource loading. */
            void setTracyMemoryProfiling(bool enabled)
            {
                m_tracyMemoryProfiling = enabled;
            }
            bool isTracyMemoryProfiling() const
            {
                return m_tracyMemoryProfiling;
            }

        private:
            friend class Engine;

            /** Publishes the effective window size without touching the
             *  application's request. Called from Engine::syncSettingsWithWindow().
             */
            void setEffectiveScreenWidth(uint16_t screenwidth)
            {
                m_screenwidth = screenwidth;
            }
            void setEffectiveScreenHeight(uint16_t screenheight)
            {
                m_screenheight = screenheight;
            }

            uint8_t m_bitsperpixel;
            bool m_fullscreen;
            uint16_t m_refreshRate;
            uint8_t m_displayIndex;
            int32_t m_windowX;
            int32_t m_windowY;
            bool m_vSync;
            bool m_windowResizable;
            uint8_t m_windowScalingMode;
            bool m_guiScalingEnabled;
            float m_cursorScale;
            std::string m_renderDriver;
            float m_initialvolume;
            std::string m_renderbackend;
            bool m_sdlremovefakealpha;
            bool m_oglcompressimages;
            bool m_ogluseframebuffer;
            bool m_oglusenpot;
            bool m_oglMipmapping;
            bool m_oglMonochrome;
            TextureFiltering m_oglTextureFilter;
            bool m_oglDepthBuffer;
            float m_alphaTestValue;
            uint16_t m_screenwidth;
            uint16_t m_screenheight;
            uint16_t m_requestedScreenWidth;
            uint16_t m_requestedScreenHeight;
            std::string m_windowtitle;
            std::string m_windowicon;

            std::vector<std::string> m_fontpaths;
            std::string m_defaultfontid;
            uint16_t m_defaultfontsize;
            std::string m_defaultfontglyphs;
            bool m_iscolorkeyenabled;
            SDL_Color m_colorkey;
            std::string m_videodriver;
            uint32_t m_lighting;
            bool m_isframelimit;
            uint16_t m_framelimit;
            float m_mousesensitivity;
            bool m_mouseacceleration;
            bool m_nativeimagecursor;
            bool m_joystickSupport;
            bool m_renderDocEnabled{false};
            bool m_renderDocAutoCapture{false};
            bool m_renderDocHotkeyCapture{true};
            std::string m_renderDocCaptureHotkey{"F12"};
            std::string m_renderDocCaptureDirectory;
            bool m_renderDocDebugMarkers{true};
            bool m_renderDocResourceNaming{true};
            bool m_renderDocLogCaptureEvents{true};
            bool m_tracyEnabled{false};
            bool m_tracyGPUProfiling{true};
            bool m_tracyMemoryProfiling{true};
    };

} // namespace FIFE

#endif
