// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_CONTROLLER_ENGINE_I
#define SWIG_FIFE_CONTROLLER_ENGINE_I
%module fife
%{
#include "controller/engine.h"
#include "gui/guimanager.h"
#include "debug/diagnosticsmanager.h"
#include "debug/renderdoc/renderdocdebugger.h"
#include "debug/tracy/tracyprofiler.h"
%}

%template(FontPaths) std::vector<std::string>;

%include "video/window/windowsettings.i"
%include "video/window/window.i"

namespace FIFE {

	class SoundManager;
	class EventManager;
	class TimeManager;
	class ParticleManager;
	class IGUIManager;
	class RenderBackend;
	class Model;
	class LogManager;
	class GuiFont;
	class VFS;
	class Cursor;
	class RendererBase;
	class DeviceCaps;
	class Image;
	class ImageManager;
	class AnimationManager;
	class SoundClipManager;
	class FontManager;
	class OffRenderer;
	class TargetRenderer;
	class Window;

	class EngineSettings {
	public:
		~EngineSettings();
		void setBitsPerPixel(uint8_t bitsperpixel);
		uint8_t getBitsPerPixel() const;
		std::vector<uint8_t> getPossibleBitsPerPixel() const;
		void setFullScreen(bool fullscreen);
		bool isFullScreen() const;
		void setRefreshRate(uint16_t rate);
		uint16_t getRefreshRate() const;
		void setDisplay(uint8_t display);
		uint8_t getDisplay() const;
		void setWindowPositionX(int32_t x);
		int32_t getWindowPositionX() const;
		void setWindowPositionY(int32_t y);
		int32_t getWindowPositionY() const;
		void setVSync(bool vsync);
		bool isVSync() const;
		void setWindowResizable(bool resizable);
		bool isWindowResizable() const;
		void setWindowScalingMode(uint8_t mode);
		uint8_t getWindowScalingMode() const;
		%feature("docstring") setGUIScalingEnabled "Enable/disable GUI font and metric scaling for the display content scale (enabled by default). Turn off if the application scales its own HUD.";
		void setGUIScalingEnabled(bool enabled);
		bool isGUIScalingEnabled() const;
		void setSDLDriver(const std::string& driver);
		const std::string& getSDLDriver() const;
		void setInitialVolume(float volume);
		float getInitialVolume() const;
		float getMaxVolume() const;
		void setRenderBackend(const std::string& renderbackend);
		const std::string& getRenderBackend() const;
		std::vector<std::string> getPossibleRenderBackends();
		void setSDLRemoveFakeAlpha(bool sdlremovefakealpha);
		bool isSDLRemoveFakeAlpha() const;
		void setGLCompressImages(bool oglcompressimages);
		bool isGLCompressImages() const;
		void setGLUseFramebuffer(bool ogluseframebuffer);
		bool isGLUseFramebuffer() const;
		void setGLUseNPOT(bool oglusenpot);
		bool isGLUseNPOT() const;
		void setGLTextureFiltering(FIFE::TextureFiltering filter);
		FIFE::TextureFiltering getGLTextureFiltering() const;
		void setGLUseMipmapping(bool mipmapping);
		bool isGLUseMipmapping() const;
		void setGLUseMonochrome(bool monochrome);
		bool isGLUseMonochrome() const;
		void setGLUseDepthBuffer(bool buffer);
		bool isGLUseDepthBuffer() const;
		void setGLAlphaTestValue(float alpha);
		float getGLAlphaTestValue() const;
		void setScreenWidth(uint16_t screenwidth);
		%feature("docstring") getScreenWidth "Effective window width in points, kept in sync with the live Window after Engine.init(). Prefer Window.getWidthInPoints() for viewport sizing.";
		uint16_t getScreenWidth() const;
		%feature("docstring") getRequestedScreenWidth "Width requested via setScreenWidth(), before display clamping. Unlike getScreenWidth(), this is not overwritten by Engine.init().";
		uint16_t getRequestedScreenWidth() const;
		void setScreenHeight(uint16_t screenheight);
		%feature("docstring") getScreenHeight "Effective window height in points, kept in sync with the live Window after Engine.init(). Prefer Window.getHeightInPoints() for viewport sizing.";
		uint16_t getScreenHeight() const;
		%feature("docstring") getRequestedScreenHeight "Height requested via setScreenHeight(), before display clamping. Unlike getScreenHeight(), this is not overwritten by Engine.init().";
		uint16_t getRequestedScreenHeight() const;
		void setDefaultFontPath(const std::string& defaultfontpath);
		const std::string& getDefaultFontPath() const;
		void setDefaultFontId(const std::string& id);
		const std::string& getDefaultFontId() const;
		void setDefaultFontSize(uint16_t defaultfontsize);
		uint16_t getDefaultFontSize() const;
		void setDefaultFontGlyphs(const std::string& defaultfontglyphs);
		const std::string& getDefaultFontGlyphs() const;
		void setFontPaths(const std::vector<std::string>& fontpaths);
		const std::vector<std::string>& getFontPaths() const;
		void setWindowTitle(const std::string& title);
		const std::string& getWindowTitle() const;
		void setWindowIcon(const std::string& icon);
		const std::string& getWindowIcon() const;
		void setColorKeyEnabled(bool colorkeyenable);
		bool isColorKeyEnabled() const;
		void setColorKey(uint8_t r, uint8_t g, uint8_t b);
		const SDL_Color& getColorKey() const;
		void setVideoDriver(const std::string& driver);
		const std::string& getVideoDriver() const;
		void setLightingModel(uint32_t lighting);
		uint32_t getLightingModel() const;
		void setFrameLimitEnabled(bool limited);
		bool isFrameLimitEnabled() const;
		void setFrameLimit(uint16_t framelimit);
		uint16_t getFrameLimit() const;
		void setMouseSensitivity(float sens);
		float getMouseSensitivity() const;
		void setMouseAccelerationEnabled(bool acceleration);
		bool isMouseAccelerationEnabled() const;
		void setNativeImageCursorEnabled(bool nativeimagecursor);
		bool isNativeImageCursorEnabled() const;
		%feature("docstring") setCursorScale "Set the cursor scale (default 1.0, clamped to [0.5, 4.0] by the cursor). Independent of GUI/DPI scaling and camera zoom.";
		void setCursorScale(float scale);
		float getCursorScale() const;
		void setJoystickSupport(bool support);
		bool isJoystickSupport() const;

		%feature("docstring") setRenderDocEnabled "Enable the optional RenderDoc debugger module (disabled by default). Requires launching through RenderDoc to have any effect.";
		void setRenderDocEnabled(bool enabled);
		bool isRenderDocEnabled() const;
		void setRenderDocAutoCapture(bool enabled);
		bool isRenderDocAutoCapture() const;
		void setRenderDocHotkeyCapture(bool enabled);
		bool isRenderDocHotkeyCapture() const;
		void setRenderDocCaptureHotkey(const std::string& key);
		const std::string& getRenderDocCaptureHotkey() const;
		void setRenderDocCaptureDirectory(const std::string& directory);
		const std::string& getRenderDocCaptureDirectory() const;
		void setRenderDocDebugMarkers(bool enabled);
		bool isRenderDocDebugMarkers() const;
		void setRenderDocResourceNaming(bool enabled);
		bool isRenderDocResourceNaming() const;
		void setRenderDocLogCaptureEvents(bool enabled);
		bool isRenderDocLogCaptureEvents() const;

		%feature("docstring") setTracyEnabled "Enable the optional Tracy profiler (requires an ENABLE_TRACY build).";
		void setTracyEnabled(bool enabled);
		bool isTracyEnabled() const;
		void setTracyGPUProfiling(bool enabled);
		bool isTracyGPUProfiling() const;
		void setTracyMemoryProfiling(bool enabled);
		bool isTracyMemoryProfiling() const;

	private:
		EngineSettings();
	};	

	// Minimal diagnostics surface: settings are above; tool access is read-mostly.
	// These objects are owned by Engine/DiagnosticsManager, never by Python.
	%nodefaultctor TracyProfiler;
	%nodefaultctor RenderDocDebugger;
	%nodefaultctor DiagnosticsManager;
	class TracyProfiler {
	public:
		bool IsEnabled() const;
		bool IsProfilerConnected() const;
	};

	class RenderDocDebugger {
	public:
		bool triggerCapture();
		bool startCapture();
		bool endCapture();
		bool isCaptureInProgress() const;
		void setCapturePath(const std::string& path);
		std::string getLastCapturePath() const;
	};

	class DiagnosticsManager {
	public:
		bool IsProfilingEnabled() const;
		bool IsGraphicsDebuggingEnabled() const;
		RenderDocDebugger* GetGraphicsDebugger() const;
		TracyProfiler* GetProfiler() const;
	};
	
	%feature("director") IEngineChangeListener;
	class IEngineChangeListener {
	public:
		virtual ~IEngineChangeListener() {}
		virtual void onWindowModeChanged(const WindowSettings& newmode) = 0;
		virtual void onDPIScaleChanged(float scale) {}
		virtual void onDisplayScaleChanged(float scale) {}
		virtual void onWindowResized(int width, int height) {}
	};

	class Engine {
	public:
		Engine();
		virtual ~Engine();
		void initializePumping();
		void finalizePumping();
		void pump();

		EngineSettings& getSettings();
		const DeviceCaps& getDeviceCaps() const;
		
		void changeWindowMode(const WindowSettings& settings);

		void init();
		void destroy();

#ifdef HAVE_MOVIE
		/** Takes over the screen with a movie, played fullscreen. */
		void playMovie(const std::string& path, bool looping = false);
		/** True while a movie is playing. */
		bool isMoviePlaying() const;
		/** Presentation time of the current movie frame, in seconds. */
		double getMovieTime() const;
		/** Stops the movie and resumes normal rendering. */
		void stopMovie();
#endif

		SoundManager* getSoundManager();
		EventManager* getEventManager();
		TimeManager* getTimeManager();
		ParticleManager* getParticleManager();
		IGUIManager* getGuiManager();
		ImageManager* getImageManager();
		AnimationManager* getAnimationManager();
		SoundClipManager* getSoundClipManager();
		RenderBackend* getRenderBackend();
		DiagnosticsManager* getDiagnosticsManager();
		Model* getModel();
		LogManager* getLogManager();
		VFS* getVFS();
		Cursor* getCursor();
		OffRenderer* getOffRenderer();
		TargetRenderer* getTargetRenderer();
		FontManager* getFontManager();
		%feature("docstring") getWindow "Returns the live Window. Use Window.getWidthInPoints()/getHeightInPoints() for viewport sizes; EngineSettings.getScreenWidth()/getScreenHeight() are kept in sync but are the legacy API.";
		Window* getWindow();
		void toggleFullscreen();
		void toggleVSync();
		bool windowSettingsRequireRestart(const WindowSettings& settings) const;
		
		void addChangeListener(IEngineChangeListener* listener);
		void removeChangeListener(IEngineChangeListener* listener);
		void removeAllChangeListeners();
		const std::vector<IEngineChangeListener*>& getChangeListeners() const;

		void loadFontManifestFromString(const std::string& xml);
	};
}

%template(EngineChangeListenerVector) std::vector<FIFE::IEngineChangeListener*>;

%extend FIFE::Engine {
  void setGuiManager(FIFE::IGUIManager* guimanager) {
    $self->setGuiManager(std::unique_ptr<FIFE::IGUIManager>(guimanager));
  }
}
#endif /* SWIG_FIFE_CONTROLLER_ENGINE_I */
