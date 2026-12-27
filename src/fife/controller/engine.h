// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_ENGINE_H
#define FIFE_ENGINE_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <map>
#include <memory>
#include <string>
#include <vector>
#ifdef USE_COCOA
    #include <dlfcn.h>
    #include <objc/message.h>
    #include <objc/runtime.h>
#endif

// 3rd party library includes
#include <SDL3/SDL.h>

// FIFE includes
#include "enginesettings.h"
#include "video/devicecaps.h"
#include "video/window/windowsettings.h"

namespace FIFE
{

    class SoundManager;
    class RenderBackend;
    class IGUIManager;
    class Window;
    class VFS;
    class VFSSourceFactory;
    class EventManager;
    class TimeManager;
    class ParticleManager;
    class Model;
    class LogManager;
    class Cursor;
    class RendererBase;
    class Image;
    class ImageManager;
    class AnimationManager;
    class SoundClipManager;
    class FontManager;
    class OffRenderer;
    class TargetRenderer;
    class FifechanManager;
    class DiagnosticsManager;
    class RenderDocDebugger;
#ifdef HAVE_MOVIE
    class MoviePlayer;
    class SoundEmitter;
#endif

    class FIFE_API IEngineChangeListener
    {
        public:
            virtual ~IEngineChangeListener() = default;

            /** Screen mode has been changed
             */
            virtual void onWindowModeChanged(WindowSettings const & newmode) = 0;
            /** The pixel/point ratio of the drawable changed (for example
             *  moving between a Retina and a non-Retina display). */
            virtual void onDPIScaleChanged([[maybe_unused]] float scale)
            {
            }
            /** The operating-system UI/content scale changed (for example
             *  moving between Windows monitors at 100% and 150%). This is not
             *  the pixel/point ratio; use it to resize HUD/widget layouts. */
            virtual void onDisplayScaleChanged([[maybe_unused]] float scale)
            {
            }
            virtual void onWindowResized([[maybe_unused]] int width, [[maybe_unused]] int height)
            {
            }
    };

    /** Engine acts as a controller to the whole system
     * Responsibilities of the engine are:
     *  - Construct and initialize engine internals
     *  - Clean-up when the program ends
     *  - Act as an entry point to the engine subsystems
     */
    class FIFE_API Engine
    {
        public:
            /** Constructor
             */
            Engine();
            Engine(Engine const &)            = delete;
            Engine& operator=(Engine const &) = delete;

            /** Destructor
             */
            virtual ~Engine();

            /** Gets settings class for engine
             */
            EngineSettings& getSettings();

            /** Gets device capabilities
             */
            DeviceCaps const & getDeviceCaps() const;

            /** Changes the screen mode.
             * This should be called instead of the renderer's changeWindowMode() function.
             * It applies the settings to the existing window where possible; display
             * (monitor) and OpenGL changes require a restart and are ignored.
             *
             * @param settings The window settings to use.
             */
            void changeWindowMode(WindowSettings const & settings);

            /** @return true if applying @p settings requires a restart.
             *
             * Size, position, mode, title, icon, VSync, resizable and scaling
             * mode are applied live. A different monitor or renderer (OpenGL)
             * cannot be applied to the existing window.
             */
            bool windowSettingsRequireRestart(WindowSettings const & settings) const;

            /** Initializes the engine
             */
            void init();

            /** Explicit destruction of engine
             */
            void destroy();

            /** Initializes the continuous processing of the engine
             * Call this only once in your program
             */
            void initializePumping();

            /** Finalizes the continuous processing of the engine
             * Call this only once in your program, after you have called
             * initializePumping + (pump() * N times)
             */
            void finalizePumping();

            /** Runs one cycle for the engine
             */
            void pump();

            /** Provides access point to the SoundManager
             */
            SoundManager* getSoundManager() const
            {
                return m_soundmanager.get();
            }

            /** Provides access point to the EventManager
             */
            EventManager* getEventManager() const
            {
                return m_eventmanager.get();
            }

            /** Provides access point to the TimeManager
             */
            TimeManager* getTimeManager() const
            {
                return m_timemanager.get();
            }

            /** Provides access point to the ParticleManager
             */
            ParticleManager* getParticleManager() const
            {
                return m_particlemanager.get();
            }

            /** Sets the GUI Manager to use.  Engine takes
             * ownership of the manager so DONT DELETE IT!
             */
            void setGuiManager(std::unique_ptr<IGUIManager> guimanager);

            /** Provides access point to the GUI Manager
             */
            IGUIManager* getGuiManager() const
            {
                return m_guimanager.get();
            }

#ifdef HAVE_MOVIE
            /** Takes over the screen with a movie, played fullscreen.
             *
             * While a movie is playing the world is not rendered. It is drawn
             * after the world and before the GUI, so a GUI can stay on top.
             *
             * @param path VFS path of the movie file
             * @param looping restart when the movie ends
             * @throws CannotOpenFile if the file cannot be read
             * @throws InvalidFormat if it is not a movie this engine understands
             */
            void playMovie(std::string const & path, bool looping = false);

            /** True while a movie is playing. */
            bool isMoviePlaying() const;

            /** Presentation time of the current movie frame, in seconds.
             *
             * Negative when no movie is loaded.
             */
            double getMovieTime() const;

            /** Stops the movie and resumes normal rendering. */
            void stopMovie();
#endif

            /** Provides access point to the ImageManager
             */
            ImageManager* getImageManager() const
            {
                return m_imagemanager.get();
            }

            /** Provides access point to the ImageManager
             */
            AnimationManager* getAnimationManager() const
            {
                return m_animationmanager.get();
            }

            /** Provides access point to the SoundClipManager
             */
            SoundClipManager* getSoundClipManager() const
            {
                return m_soundclipmanager.get();
            }

            /** Provides access point to the RenderBackend
             */
            RenderBackend* getRenderBackend() const
            {
                return m_renderbackend.get();
            }

            /** Provides access to the optional RenderDoc debugger module.
             *  @return the facade (always non-null after init()); all calls are
             *          safe no-ops when RenderDoc is disabled or absent.
             */
            RenderDocDebugger* getRenderDocDebugger() const;

            /** Provides access to the shared diagnostics manager. */
            DiagnosticsManager* getDiagnosticsManager() const
            {
                return m_diagnostics.get();
            }

            /** Provides access point to the Window.
             *
             *  The Window is the source of truth for the live size and mode.
             *  Prefer Window::getWidthInPoints()/getHeightInPoints() over
             *  EngineSettings::getScreenWidth()/getScreenHeight() when sizing
             *  viewports.
             */
            Window* getWindow() const
            {
                return m_window.get();
            }

            /** Provides access point to the Model
             */
            Model* getModel() const
            {
                return m_model.get();
            }

            /** Provides access point to the LogManager
             */
            LogManager* getLogManager() const
            {
                return m_logmanager;
            }

            /** Provides access point to the VFS
             */
            VFS* getVFS() const
            {
                return m_vfs.get();
            }

            /** Provides access point to the FontManager
             */
            FontManager* getFontManager() const
            {
                return m_fontManager.get();
            }

            /** Loads a font manifest XML string into the FontManager.
             *  Useful for Python applications that need to register fonts dynamically.
             */
            void loadFontManifestFromString(std::string const & xml);

            void toggleFullscreen();

            void toggleVSync();

            /** Returns cursor used in the engine
             */
            Cursor* getCursor() const
            {
                return m_cursor.get();
            }

            /** Provides access point to the OffRenderer
             */
            OffRenderer* getOffRenderer() const
            {
                return m_offrenderer.get();
            }

            /** Provides access point to the TargetRenderer
             */
            TargetRenderer* getTargetRenderer() const
            {
                return m_targetrenderer.get();
            }

            /** Adds new change listener
             * @param listener to add
             */
            void addChangeListener(IEngineChangeListener* listener);

            /** Removes associated change listener
             * @param listener to remove
             */
            void removeChangeListener(IEngineChangeListener const * listener);

            /** Removes all registered change listeners.
             *
             * This only clears the engine's listener inventory; it does not
             * delete the listeners. Python-owned directors remain owned by
             * Python.
             */
            void removeAllChangeListeners();

            /** Returns the registered change listeners. */
            std::vector<IEngineChangeListener*> const & getChangeListeners() const;

        private:
#ifdef HAVE_MOVIE
            void renderMovie();
            void startMovieSound();
            void stopMovieSound();
#endif
            /** Configures the FontManager fallback family from EngineSettings. */
            void updateFontFallback();

            /** Applies the configured default font to the GUI manager, if possible. */
            void applyDefaultFont(FifechanManager* fifechan);

            /** Pushes the current display/DPI-derived GUI scale to the GUI manager. */
            void applyGUIScale();

            std::unique_ptr<RenderBackend> m_renderbackend;
            std::unique_ptr<Window> m_window;
            std::unique_ptr<IGUIManager> m_guimanager;
            std::unique_ptr<EventManager> m_eventmanager;
            std::unique_ptr<SoundManager> m_soundmanager;
            std::unique_ptr<TimeManager> m_timemanager;
            std::unique_ptr<ParticleManager> m_particlemanager;
            std::unique_ptr<ImageManager> m_imagemanager;
            std::unique_ptr<AnimationManager> m_animationmanager;
            std::unique_ptr<SoundClipManager> m_soundclipmanager;

            std::unique_ptr<VFS> m_vfs;
            std::unique_ptr<Model> m_model;
            std::unique_ptr<DiagnosticsManager> m_diagnostics;
            LogManager* m_logmanager;

            std::unique_ptr<Cursor> m_cursor;
            bool m_destroyed;
            bool m_headless                 = false;
            bool m_eventsInitialized        = false;
            bool m_lastF11State             = false;
            bool m_lastCtrlVState           = false;
            bool m_lastRenderDocHotkeyState = false;
            bool m_pumping                  = false;

            EngineSettings m_settings;
            std::unique_ptr<FontManager> m_fontManager;
            DeviceCaps m_devcaps;

            std::unique_ptr<OffRenderer> m_offrenderer;
            std::unique_ptr<TargetRenderer> m_targetrenderer;
#ifdef HAVE_MOVIE
            std::unique_ptr<MoviePlayer> m_movieplayer;
            SoundEmitter* m_movieemitter{nullptr};
            double m_moviestart{0.0};
#endif
            std::vector<std::unique_ptr<RendererBase>> m_renderers;

            std::vector<IEngineChangeListener*> m_changelisteners;

            /** Copy the actual window size and mode into EngineSettings.
             *
             * Applications historically size their viewports from
             * EngineSettings::getScreenWidth()/getScreenHeight(). Those values
             * must describe the window that exists, not the requested values
             * (DPI scaling, clamping and fullscreen all change the result).
             */
            void syncSettingsWithWindow();

#ifdef USE_COCOA
            id m_autoreleasePool;
#endif
    };

} // namespace FIFE

#endif
