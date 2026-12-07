// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "renderbackendopengl.h"

// Standard C++ library includes
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

// Platform specific includes

// 3rd party library includes
#include <SDL3/SDL.h>

// FIFE includes
#include <SDL3_image/SDL_image.h>

#include "glimage.h"
#include "util/base/exception.h"
#include "util/log/logger.h"
#include "video/window/window.h"

namespace FIFE
{
    namespace
    {
        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_VIDEO);
            return log;
        }

        [[maybe_unused]] Logger& _guiLog()
        {
            static Logger log(LM_GUI);
            return log;
        }
    } // namespace

    namespace
    {
        int32_t toInt32Dimension(uint32_t value)
        {
            assert(value <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max()));
            return static_cast<int32_t>(value);
        }

        std::size_t toSizeTIndex(int32_t value)
        {
            assert(value >= 0);
            return static_cast<std::size_t>(value);
        }

        GLsizei toGLsizei(uint32_t value)
        {
            assert(value <= static_cast<uint32_t>(std::numeric_limits<GLsizei>::max()));
            return static_cast<GLsizei>(value);
        }

        GLsizei toGLsizei(std::size_t value)
        {
            assert(value <= static_cast<std::size_t>(std::numeric_limits<GLsizei>::max()));
            return static_cast<GLsizei>(value);
        }

        GLint toGLint(uint32_t value)
        {
            assert(value <= static_cast<uint32_t>(std::numeric_limits<GLint>::max()));
            return static_cast<GLint>(value);
        }

        uint16_t toRenderObjectSize(std::size_t value)
        {
            assert(value <= static_cast<std::size_t>(std::numeric_limits<uint16_t>::max()));
            return static_cast<uint16_t>(value);
        }

        uint16_t toRenderObjectSize(int32_t value)
        {
            assert(value >= 0);
            assert(std::cmp_less_equal(value, std::numeric_limits<uint16_t>::max()));
            return static_cast<uint16_t>(value);
        }

        uint16_t toRenderObjectSize(uint32_t value)
        {
            assert(value <= std::numeric_limits<uint16_t>::max());
            return static_cast<uint16_t>(value);
        }

        [[maybe_unused]] int32_t toDisplayWindowPos(uint8_t displayIndex, bool centered)
        {
            return centered ? static_cast<int32_t>(SDL_WINDOWPOS_CENTERED_DISPLAY(displayIndex)) :
                              static_cast<int32_t>(SDL_WINDOWPOS_UNDEFINED_DISPLAY(displayIndex));
        }

        void getDrawableSizeOrFallback(
            SDL_Window* window, uint32_t fallbackW, uint32_t fallbackH, uint32_t& outW, uint32_t& outH)
        {
            outW = fallbackW;
            outH = fallbackH;

            if (window == nullptr) {
                return;
            }

            int drawableW = 0;
            int drawableH = 0;
            if (SDL_GetWindowSizeInPixels(window, &drawableW, &drawableH) && drawableW > 0 && drawableH > 0) {
                outW = static_cast<uint32_t>(drawableW);
                outH = static_cast<uint32_t>(drawableH);
            }
        }
    } // namespace

    class RenderBackendOpenGL::RenderObject
    {
        public:
            RenderObject(GLenum m, uint16_t s, uint32_t t1 = 0, uint32_t t2 = 0) :
                mode(m), texture_id(t1), overlay_id(t2), size(s)
            {
            }

            GLenum mode              = GL_NONE;
            uint32_t texture_id      = 0;
            uint32_t overlay_id      = 0;
            int32_t src              = 4;
            int32_t dst              = 5;
            OverlayType overlay_type = OVERLAY_TYPE_NONE;
            GLenum stencil_op        = 0;
            GLenum stencil_func      = 0;
            uint16_t size            = 0;
            uint8_t stencil_ref      = 0;
            bool light               = true;
            bool stencil_test        = false;
            bool color               = true;
            std::array<uint8_t, 4> rgba{};
    };

    RenderBackendOpenGL::RenderBackendOpenGL(SDL_Color const & colorkey) :
        RenderBackend(colorkey),
        m_maskOverlay(0),
        m_state{},
        m_fbo_id(0),
        m_indicebufferId(0),
        m_target_discard(false),
        m_context(nullptr),
        m_integerScale(0)
    {
        resetStateCache();
    }

    void RenderBackendOpenGL::resetStateCache()
    {
        m_state.tex_enabled.at(0)   = false;
        m_state.tex_enabled.at(1)   = false;
        m_state.tex_enabled.at(2)   = false;
        m_state.tex_enabled.at(3)   = false;
        m_state.texture.at(0)       = 0;
        m_state.texture.at(1)       = 0;
        m_state.texture.at(2)       = 0;
        m_state.texture.at(3)       = 0;
        m_state.active_tex          = 0;
        m_state.alpha_test          = 0.0;
        m_state.vertex_pointer_size = 2;
        m_state.color_pointer       = nullptr;
        m_state.tex_pointer.at(0)   = nullptr;
        m_state.tex_pointer.at(1)   = nullptr;
        m_state.tex_pointer.at(2)   = nullptr;
        m_state.tex_pointer.at(3)   = nullptr;
        m_state.vertex_pointer      = nullptr;

        m_state.sten_enabled = false;
        m_state.sten_ref     = 0;
        m_state.sten_buf     = 0;
        m_state.sten_op      = 0;
        m_state.sten_func    = 0;

        m_state.lightmodel    = 0;
        m_state.light_enabled = false;

        m_state.env_color.at(0) = 0;
        m_state.env_color.at(1) = 0;
        m_state.env_color.at(2) = 0;
        m_state.env_color.at(3) = 0;
        m_state.blend_src       = GL_SRC_ALPHA;
        m_state.blend_dst       = GL_ONE_MINUS_SRC_ALPHA;
        m_state.alpha_enabled   = true;
        m_state.scissor_test    = true;
        m_state.depth_enabled   = true;
        m_state.color_enabled   = true;
        m_integerScale          = 0;
    }

    RenderBackendOpenGL::~RenderBackendOpenGL()
    {
        if (m_context != nullptr) {
            if (SDL_WasInit(SDL_INIT_VIDEO) != 0) {
                glDeleteTextures(1, &m_maskOverlay);
                if (GLEW_EXT_framebuffer_object && m_useframebuffer) {
                    glDeleteFramebuffers(1, &m_fbo_id);
                }
                SDL_GL_DestroyContext(m_context);
            }
            m_context = nullptr;
        }
        if (m_windowObject == nullptr && SDL_WasInit(SDL_INIT_VIDEO) != 0) {
            SDL_DestroyWindow(m_window);
            deinit();
        }
    }

    std::string const & RenderBackendOpenGL::getName() const
    {
        static std::string const backend_name = "OpenGL";
        return backend_name;
    }

    std::string RenderBackendOpenGL::getRenderDescription() const
    {
        auto const str = [](GLenum name) -> std::string {
            GLubyte const * value = glGetString(name);
            // glGetString returns GLubyte*, but the result is a null-terminated char string.
            return value != nullptr ? reinterpret_cast<char const *>(value) :
                                      "unknown"; // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
        };
        return std::format(
            "OpenGL vendor={} renderer={} version={} GLSL={}",
            str(GL_VENDOR),
            str(GL_RENDERER),
            str(GL_VERSION),
            str(GL_SHADING_LANGUAGE_VERSION));
    }

    void RenderBackendOpenGL::init(std::string const & driver)
    {
        // 1. Set hints BEFORE initialization

        if (!driver.empty()) {
            SDL_SetHint(SDL_HINT_VIDEO_DRIVER, driver.c_str());
        }

#ifdef FIFE_OS_LINUX
        // Enable XRandR monitor enumeration on X11.
        // This hint is ignored by non-X11 drivers (e.g. wayland, dummy).
        // Must be set before SDL_InitSubSystem(SDL_INIT_VIDEO).
        // If the user explicitly requested "x11" via the 'driver' argument,
        // or if "x11" is the default on their system, this will take effect.
        SDL_SetHint(SDL_HINT_VIDEO_X11_XRANDR, "1");
#endif

        // 2. Initialize the subsystem
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            throw SDLException(SDL_GetError());
        }

        // 3. Setup OpenGL
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#if !defined(HAVE_OPENGL_ES2) && !defined(HAVE_OPENGLES_31)
        // The SDL GL attributes are process-global. A GLCore context created
        // earlier (e.g. by another test or backend) may have left a core
        // profile mask behind, which would make this legacy 3.0 request fail or
        // produce an unexpected context. Explicitly ask for compatibility.
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
#endif

        // defines buffer sizes
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_BUFFER_SIZE, 32);
        // SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 32);
    }

    void RenderBackendOpenGL::clearBackBuffer()
    {
        disableScissorTest();
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        enableScissorTest();
    }

    void RenderBackendOpenGL::createMainScreen(std::string const & title, std::string const & icon)
    {
        SDL_Window* const window = getAttachedWindow();
        if (window == nullptr) {
            throw SDLException("RenderBackendOpenGL::createMainScreen - no SDL window available");
        }

        if (window != m_window) {
            // The application replaced the SDL window (Window::create()).
            // The old context belongs to the destroyed window: drop every
            // GL object name from it and create a fresh context below.
            FL_LOG(_log(), "OpenGL window changed; recreating the GL context");
            if (m_context != nullptr) {
                SDL_GL_DestroyContext(m_context);
                m_context = nullptr;
            }
            m_maskOverlay = 0;
            m_fbo_id      = 0;
            m_window      = window;
            if (m_screen != nullptr) {
                SDL_DestroySurface(m_screen);
                m_screen = nullptr;
                m_target = nullptr;
            }
        }

        if (!icon.empty()) {
            SDL_Surface* img = IMG_Load(icon.c_str());
            if (img != nullptr) {
                SDL_SetWindowIcon(m_window, img);
                SDL_DestroySurface(img);
            }
        }
        SDL_SetWindowTitle(m_window, title.c_str());

        bool const recreate = m_context != nullptr;
        if (recreate) {
            if (!SDL_GL_MakeCurrent(m_window, m_context)) {
                throw SDLException(SDL_GetError());
            }
        } else {
            if (!SDL_GL_LoadLibrary(nullptr)) {
                throw SDLException(SDL_GetError());
            }
            SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);
            m_context = SDL_GL_CreateContext(m_window);
            if (m_context == nullptr) {
                throw SDLException(SDL_GetError());
            }

            glewExperimental       = GL_TRUE;
            GLenum const glewError = glewInit();
            if (glewError != GLEW_OK) {
                FL_LOG(
                    _log(),
                    std::format(
                        "RenderBackendOpenGLError initializing GLEW!{}",
                        // GLEW returns GLubyte* error text, which is a char string.
                        reinterpret_cast<char const *>(
                            glewGetErrorString(glewError)))); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
            }
            // A new context starts from GL defaults; forget the cached state
            // of the previous context so the next draw calls re-apply it.
            resetStateCache();
        }

        if (GLEW_EXT_texture_filter_anisotropic) {
            GLfloat value = 0;
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &value);
            m_maxAnisotropy = std::max(1, static_cast<int32_t>(value));
        } else {
            m_maxAnisotropy = 0;
        }

        int w = 0;
        int h = 0;
        SDL_GetWindowSize(m_window, &w, &h);
        w = std::max(1, w);
        h = std::max(1, h);

        if (m_screen != nullptr) {
            SDL_DestroySurface(m_screen);
        }
        m_screen = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA8888);
        m_target = m_screen;
        if (m_screen == nullptr) {
            throw SDLException(SDL_GetError());
        }

        m_rgba_format = *SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA32);

        uint32_t viewportW = static_cast<uint32_t>(w);
        uint32_t viewportH = static_cast<uint32_t>(h);
        getDrawableSizeOrFallback(
            (m_windowObject != nullptr) ? m_windowObject->getSDLWindow() : m_window,
            static_cast<uint32_t>(w),
            static_cast<uint32_t>(h),
            viewportW,
            viewportH);

        glViewport(0, 0, toGLsizei(viewportW), toGLsizei(viewportH));
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0.0, static_cast<GLdouble>(w), static_cast<GLdouble>(h), 0.0, -100.0, 100.0);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();

        glEnable(GL_CULL_FACE);
        glFrontFace(GL_CCW);
        glCullFace(GL_BACK);

        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

        if (!recreate) {
            glClearColor(0.0F, 0.0F, 0.0F, 0.0F);
            glClearDepth(1.0);
            glClearStencil(0);
        }

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        setAlphaTest(m_alphaValue);

        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);

        glEnable(GL_SCISSOR_TEST);

        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);

        SDL_GL_SetSwapInterval(static_cast<uint8_t>(m_vSync));
    }

    void RenderBackendOpenGL::endFrame()
    {
        if (m_window != nullptr) {
            SDL_GL_SwapWindow(m_window);
        }
        RenderBackend::endFrame();
    }

    std::unique_ptr<Image> RenderBackendOpenGL::createImage(IResourceLoader* loader)
    {
        return std::make_unique<GLImage>(loader);
    }

    std::unique_ptr<Image> RenderBackendOpenGL::createImage(std::string const & name, IResourceLoader* loader)
    {
        return std::make_unique<GLImage>(name, loader);
    }

    std::unique_ptr<Image> RenderBackendOpenGL::createImage(SDL_Surface* surface)
    {
        // Given an abritary surface, we must convert it to the format GLImage will understand.
        // Let SDL do this for us.

        /*if (surface->w >= 20 && surface->w <= 500 && surface->h >= 8 && surface->h <= 80) {
            FL_WARN(
                _log(),
                std::format(
                    "RB::createImage: surface={}x{} pitch={} fmt={:#x} rgba_fmt={:#x} match={}",
                    surface->w,
                    surface->h,
                    surface->pitch,
                    static_cast<unsigned>(surface->format),
                    static_cast<unsigned>(m_rgba_format.format),
                    surface->format == m_rgba_format.format));
        }*/

        if (surface->format == m_rgba_format.format) {
            return std::make_unique<GLImage>(surface);
        }

        SDL_Surface* conv = SDL_ConvertSurface(surface, m_rgba_format.format);

        /*if (surface->w >= 20 && surface->w <= 500 && surface->h >= 8 && surface->h <= 80) {
            FL_WARN(
                _log,
                std::format(
                    "  RB::createImage conv={}x{} pitch={} fmt={:#x}",
                    conv->w,
                    conv->h,
                    conv->pitch,
                    static_cast<unsigned>(conv->format)));
        }*/

        auto image = std::make_unique<GLImage>(conv);

        SDL_DestroySurface(surface);
        return image;
    }

    std::unique_ptr<Image> RenderBackendOpenGL::createImage(std::string const & name, SDL_Surface* surface)
    {
        // Given an abritary surface, we must convert it to the format GLImage will understand.
        // It's easiest to let SDL do this for us.

        /*if (surface->w >= 20 && surface->w <= 500 && surface->h >= 8 && surface->h <= 80) {
            FL_WARN(
                _log(),
                std::format(
                    "RB::createImage(name): name='{}' surface={}x{} pitch={} fmt={:#x} rgba_fmt={:#x} match={}",
                    name,
                    surface->w,
                    surface->h,
                    surface->pitch,
                    static_cast<unsigned>(surface->format),
                    static_cast<unsigned>(m_rgba_format.format),
                    surface->format == m_rgba_format.format));
        }*/

        if (surface->format == m_rgba_format.format) {
            return std::make_unique<GLImage>(name, surface);
        }

        SDL_Surface* conv = SDL_ConvertSurface(surface, m_rgba_format.format);

        /*if (surface->w >= 20 && surface->w <= 500 && surface->h >= 8 && surface->h <= 80) {
            FL_WARN(
                _log(),
                std::format(
                    "  RB::createImage(name) conv={}x{} pitch={} fmt={:#x}",
                    conv->w,
                    conv->h,
                    conv->pitch,
                    static_cast<unsigned>(conv->format)));
        }*/

        auto image = std::make_unique<GLImage>(name, conv);

        SDL_DestroySurface(surface);
        return image;
    }

    std::unique_ptr<Image> RenderBackendOpenGL::createImage(uint8_t const * data, uint32_t width, uint32_t height)
    {
        return std::make_unique<GLImage>(data, width, height);
    }

    std::unique_ptr<Image> RenderBackendOpenGL::createImage(
        std::string const & name, uint8_t const * data, uint32_t width, uint32_t height)
    {
        return std::make_unique<GLImage>(name, data, width, height);
    }

    void RenderBackendOpenGL::setLightingModel(uint32_t lighting)
    {
        if (m_state.lightmodel != lighting) {
            if (m_state.lightmodel != 0) {
                disableLighting();
                glDisable(GL_COLOR_MATERIAL);
            } else {
                enableLighting();
                glEnable(GL_LIGHT0);
                glColorMaterial(GL_FRONT, GL_DIFFUSE);
                glEnable(GL_COLOR_MATERIAL);
            }
            m_state.lightmodel = lighting;
        }
    }

    uint32_t RenderBackendOpenGL::getLightingModel() const
    {
        return m_state.lightmodel;
    }

    void RenderBackendOpenGL::enableTextures(uint32_t texUnit)
    {
        if (!m_state.tex_enabled.at(texUnit)) {
            if (m_state.active_tex != texUnit) {
                m_state.active_tex = texUnit;
                glActiveTexture(GL_TEXTURE0 + texUnit);
            }
            if (m_state.active_client_tex != texUnit) {
                m_state.active_client_tex = texUnit;
                glClientActiveTexture(GL_TEXTURE0 + texUnit);
            }
            m_state.tex_enabled.at(texUnit) = true;

            glEnable(GL_TEXTURE_2D);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        }
    }

    void RenderBackendOpenGL::disableTextures(uint32_t texUnit)
    {
        if (m_state.tex_enabled.at(texUnit)) {
            if (m_state.active_tex != texUnit) {
                m_state.active_tex = texUnit;
                glActiveTexture(GL_TEXTURE0 + texUnit);
            }
            if (m_state.active_client_tex != texUnit) {
                m_state.active_client_tex = texUnit;
                glClientActiveTexture(GL_TEXTURE0 + texUnit);
            }
            m_state.tex_enabled.at(texUnit) = false;

            glDisable(GL_TEXTURE_2D);
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        }
    }

    void RenderBackendOpenGL::bindTexture(uint32_t texUnit, GLuint texId)
    {
        enableTextures(texUnit);

        if (m_state.active_tex != texUnit) {
            m_state.active_tex = texUnit;
            glActiveTexture(GL_TEXTURE0 + texUnit);
        }
        if (m_state.active_client_tex != texUnit) {
            m_state.active_client_tex = texUnit;
            glClientActiveTexture(GL_TEXTURE0 + texUnit);
        }

        // Some GUI paths bind textures directly, so the cached id can drift from real GL state.
        m_state.texture.at(texUnit) = texId;
        glBindTexture(GL_TEXTURE_2D, texId);
    }

    void RenderBackendOpenGL::bindTexture(GLuint texId)
    {
        m_state.texture.at(m_state.active_tex) = texId;
        glBindTexture(GL_TEXTURE_2D, texId);
    }

    void RenderBackendOpenGL::enableLighting()
    {
        if (m_state.lightmodel != 0 && !m_state.light_enabled) {
            glEnable(GL_LIGHTING);
            m_state.light_enabled = true;
        }
    }

    void RenderBackendOpenGL::disableLighting()
    {
        if (m_state.lightmodel != 0 && m_state.light_enabled) {
            glDisable(GL_LIGHTING);
            m_state.light_enabled = false;
        }
    }

    void RenderBackendOpenGL::setLighting(float red, float green, float blue)
    {
        if (m_state.lightmodel != 0) {
            std::array<GLfloat, 4> const lightDiffuse{red, green, blue, 1.0F};
            glLightfv(GL_LIGHT0, GL_DIFFUSE, lightDiffuse.data());
        }
    }

    void RenderBackendOpenGL::resetLighting()
    {
        if (m_state.lightmodel != 0) {
            setLighting(1.0, 1.0, 1.0);
        }
    }

    void RenderBackendOpenGL::enableStencilTest()
    {
        if (!m_state.sten_enabled) {
            glEnable(GL_STENCIL_TEST);
            m_state.sten_enabled = true;
        }
    }

    void RenderBackendOpenGL::disableStencilTest()
    {
        if (m_state.sten_enabled) {
            glDisable(GL_STENCIL_TEST);
            m_state.sten_enabled = false;
        }
    }

    void RenderBackendOpenGL::setStencilTest(uint8_t stencil_ref, GLenum stencil_op, GLenum stencil_func)
    {
        enableStencilTest();
        if (m_state.sten_op != stencil_op) {
            m_state.sten_op = stencil_op;
            glStencilOp(GL_KEEP, GL_KEEP, m_state.sten_op);
        }

        if (m_state.sten_ref != stencil_ref || m_state.sten_func != stencil_func) {
            m_state.sten_ref  = stencil_ref;
            m_state.sten_func = stencil_func;
            glStencilFunc(m_state.sten_func, stencil_ref, 0xff);
        }
    }

    void RenderBackendOpenGL::resetStencilBuffer(uint8_t buffer)
    {
        if (std::cmp_not_equal(buffer, m_state.sten_buf)) {
            m_state.sten_buf = buffer;
            glClearStencil(buffer);
        }
        disableScissorTest();
        glClear(GL_STENCIL_BUFFER_BIT);
        enableScissorTest();
    }

    uint8_t RenderBackendOpenGL::getStencilRef() const
    {
        return m_state.sten_ref;
    }

    void RenderBackendOpenGL::enableAlphaTest()
    {
        if (!m_state.alpha_enabled) {
            glEnable(GL_ALPHA_TEST);
            m_state.alpha_enabled = true;
        }
    }

    void RenderBackendOpenGL::disableAlphaTest()
    {
        if (m_state.alpha_enabled) {
            glDisable(GL_ALPHA_TEST);
            m_state.alpha_enabled = false;
        }
    }

    void RenderBackendOpenGL::setAlphaTest(float ref_alpha)
    {
        enableAlphaTest();
        if (!Mathf::Equal(m_state.alpha_test, ref_alpha)) {
            m_state.alpha_test = ref_alpha;
            glAlphaFunc(GL_GREATER, ref_alpha);
        }
    }

    void RenderBackendOpenGL::enableDepthTest()
    {
        if (!m_state.depth_enabled) {
            glEnable(GL_DEPTH_TEST);
            m_state.depth_enabled = true;
        }
    }

    void RenderBackendOpenGL::disableDepthTest()
    {
        if (m_state.depth_enabled) {
            glDisable(GL_DEPTH_TEST);
            m_state.depth_enabled = false;
        }
    }

    void RenderBackendOpenGL::enableColorArray()
    {
        if (!m_state.color_enabled) {
            glEnableClientState(GL_COLOR_ARRAY);
            m_state.color_enabled = true;
        }
    }

    void RenderBackendOpenGL::disableColorArray()
    {
        if (m_state.color_enabled) {
            glDisableClientState(GL_COLOR_ARRAY);
            glColor4ub(255, 255, 255, 255);
            m_state.color_enabled = false;
        }
    }

    void RenderBackendOpenGL::setEnvironmentalColor(uint32_t texUnit, uint8_t const * rgba)
    {
        if ((memcmp(m_state.env_color.data(), rgba, sizeof(uint8_t) * 4) != 0) || m_state.active_tex != texUnit) {

            memcpy(m_state.env_color.data(), rgba, sizeof(uint8_t) * 4);
            std::array<GLfloat, 4> const rgbaf = {
                static_cast<float>(m_state.env_color.at(0)) / 255.0F,
                static_cast<float>(m_state.env_color.at(1)) / 255.0F,
                static_cast<float>(m_state.env_color.at(2)) / 255.0F,
                static_cast<float>(m_state.env_color.at(3)) / 255.0F};

            if (m_state.active_tex != texUnit) {
                m_state.active_tex = texUnit;
                glActiveTexture(GL_TEXTURE0 + texUnit);
                m_state.active_client_tex = texUnit;
                glClientActiveTexture(GL_TEXTURE0 + texUnit);
            }

            glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, &rgbaf.at(0));
        }
    }

    void RenderBackendOpenGL::setVertexPointer(GLint size, GLsizei stride, GLvoid const * ptr)
    {
        if (m_state.vertex_pointer != ptr || m_state.vertex_pointer_size != size) {
            m_state.vertex_pointer      = ptr;
            m_state.vertex_pointer_size = size;
            glVertexPointer(size, GL_FLOAT, stride, ptr);
        }
    }

    void RenderBackendOpenGL::setColorPointer(GLsizei stride, GLvoid const * ptr)
    {
        if (m_state.color_pointer != ptr) {
            m_state.color_pointer = ptr;
            glColorPointer(4, GL_UNSIGNED_BYTE, stride, ptr);
        }
    }

    void RenderBackendOpenGL::setTexCoordPointer(uint32_t texUnit, GLsizei stride, GLvoid const * ptr)
    {
        if (m_state.tex_pointer.at(texUnit) != ptr) {
            if (m_state.active_tex != texUnit) {
                m_state.active_tex = texUnit;
                glActiveTexture(GL_TEXTURE0 + texUnit);
            }
            if (m_state.active_client_tex != texUnit) {
                m_state.active_client_tex = texUnit;
                glClientActiveTexture(GL_TEXTURE0 + texUnit);
            }
            m_state.tex_pointer.at(texUnit) = ptr;
            glTexCoordPointer(2, GL_FLOAT, stride, ptr);
        }
    }

    void RenderBackendOpenGL::enableScissorTest()
    {
        if (!m_state.scissor_test) {
            m_state.scissor_test = true;
            glEnable(GL_SCISSOR_TEST);
        }
    }

    void RenderBackendOpenGL::disableScissorTest()
    {
        if (m_state.scissor_test) {
            m_state.scissor_test = false;
            glDisable(GL_SCISSOR_TEST);
        }
    }

    void RenderBackendOpenGL::setScalingMode(ScalingMode mode)
    {
        RenderBackend::setScalingMode(mode);
        if (m_window == nullptr) {
            return;
        }

        int windowW = 0;
        int windowH = 0;
        if (m_windowObject != nullptr) {
            windowW = m_windowObject->getWidthInPoints();
            windowH = m_windowObject->getHeightInPoints();
        } else {
            SDL_GetWindowSize(m_window, &windowW, &windowH);
        }

        GLdouble orthoWidth  = static_cast<GLdouble>(std::max(1, windowW));
        GLdouble orthoHeight = static_cast<GLdouble>(std::max(1, windowH));

        if (mode == ScalingMode::Integer) {
            int scale      = windowW / static_cast<int>(m_baseWidth);
            scale          = std::min(scale, windowH / static_cast<int>(m_baseHeight));
            scale          = std::max(scale, 1);
            m_integerScale = scale;

            int const vpW = static_cast<int>(m_baseWidth) * scale;
            int const vpH = static_cast<int>(m_baseHeight) * scale;
            int vpX       = 0;
            int vpY       = 0;

            if (m_windowObject != nullptr) {
                int const pixelW = m_windowObject->getWidthInPixels();
                int const pixelH = m_windowObject->getHeightInPixels();
                vpX              = (pixelW - vpW) / 2;
                vpY              = (pixelH - vpH) / 2;
            } else {
                vpX = (windowW - vpW) / 2;
                vpY = (windowH - vpH) / 2;
            }

            glViewport(vpX, vpY, vpW, vpH);

            orthoWidth  = static_cast<GLdouble>(m_baseWidth);
            orthoHeight = static_cast<GLdouble>(m_baseHeight);
        } else {
            m_integerScale     = 1;
            uint32_t viewportW = static_cast<uint32_t>(windowW);
            uint32_t viewportH = static_cast<uint32_t>(windowH);
            getDrawableSizeOrFallback(
                (m_windowObject != nullptr) ? m_windowObject->getSDLWindow() : m_window,
                static_cast<uint32_t>(windowW),
                static_cast<uint32_t>(windowH),
                viewportW,
                viewportH);
            glViewport(0, 0, toGLsizei(viewportW), toGLsizei(viewportH));
        }

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0.0, orthoWidth, orthoHeight, 0.0, -100.0, 100.0);
        glMatrixMode(GL_MODELVIEW);
    }

    void RenderBackendOpenGL::changeBlending(int32_t src, int32_t dst)
    {
        GLenum src_fact = GL_ZERO;
        GLenum dst_fact = GL_ZERO;

        switch (src) {
        case 0:
            src_fact = GL_ZERO;
            break;
        case 1:
            src_fact = GL_ONE;
            break;
        case 2:
            src_fact = GL_DST_COLOR;
            break;
        case 3:
            src_fact = GL_ONE_MINUS_DST_COLOR;
            break;
        case 4:
            src_fact = GL_SRC_ALPHA;
            break;
        case 5:
            src_fact = GL_ONE_MINUS_SRC_ALPHA;
            break;
        case 6:
            src_fact = GL_DST_ALPHA;
            break;
        case 7:
            src_fact = GL_ONE_MINUS_DST_ALPHA;
            break;

        default:
            src_fact = GL_DST_COLOR;
            break;
        }

        switch (dst) {
        case 0:
            dst_fact = GL_ZERO;
            break;
        case 1:
            dst_fact = GL_ONE;
            break;
        case 2:
            dst_fact = GL_SRC_COLOR;
            break;
        case 3:
            dst_fact = GL_ONE_MINUS_SRC_COLOR;
            break;
        case 4:
            dst_fact = GL_SRC_ALPHA;
            break;
        case 5:
            dst_fact = GL_ONE_MINUS_SRC_ALPHA;
            break;
        case 6:
            dst_fact = GL_DST_ALPHA;
            break;
        case 7:
            dst_fact = GL_ONE_MINUS_DST_ALPHA;
            break;

        default:
            dst_fact = GL_SRC_ALPHA;
            break;
        }

        if (m_state.blend_src != src_fact || m_state.blend_dst != dst_fact) {
            m_state.blend_src = src_fact;
            m_state.blend_dst = dst_fact;
            glBlendFunc(src_fact, dst_fact);
        }
    }

    void RenderBackendOpenGL::changeRenderInfos(
        RenderDataType type,
        uint16_t elements,
        int32_t src,
        int32_t dst,
        bool light,
        bool stentest,
        uint8_t stenref,
        GLConstants stenop,
        GLConstants stenfunc,
        OverlayType otype)
    {

        uint16_t count = 0;
        switch (type) {
        case RENDER_DATA_WITHOUT_Z: {
            std::size_t const size = m_renderObjects.size();
            while (count != elements) {
                ++count;
                RenderObject& r = m_renderObjects.at(size - count);

                r.src          = src;
                r.dst          = dst;
                r.light        = light;
                r.overlay_type = otype;
                if (stentest) {
                    r.stencil_test = stentest;
                    r.stencil_ref  = stenref;
                    r.stencil_op   = stenop;
                    r.stencil_func = stenfunc;
                }
            }
        } break;
        case RENDER_DATA_TEXTURE_Z:
        case RENDER_DATA_TEXCOLOR_Z: {
            // not needed currently
        } break;
        case RENDER_DATA_MULTITEXTURE_Z: {
            std::size_t const size = m_renderMultitextureObjectsZ.size();
            while (count != elements) {
                ++count;
                RenderObject& r = m_renderMultitextureObjectsZ.at(size - count);
                // only overlay_type is important
                r.src          = src;
                r.dst          = dst;
                r.light        = light;
                r.overlay_type = otype;
                if (stentest) {
                    r.stencil_test = stentest;
                    r.stencil_ref  = stenref;
                    r.stencil_op   = stenop;
                    r.stencil_func = stenfunc;
                }
            }
        } break;
        default: {
            // nothing
        } break;
        }
    }

    void RenderBackendOpenGL::renderWithoutZ()
    {
        // bools to indicate changes
        bool type     = false;
        bool texture  = false;
        bool blending = false;
        bool light    = false;
        bool stencil  = false;
        bool color    = false;
        bool mt       = false;
        bool render   = false;

        // render mode
        GLenum mode = GL_TRIANGLES;
        // texture id
        uint32_t texture_id  = 0;
        uint32_t texture_id2 = 0;
        // src blending mode
        int32_t src = 4;
        // dst blending mode
        int32_t dst = 5;
        // overlay type
        OverlayType overlay_type = OVERLAY_TYPE_NONE;
        // overlay color
        std::array<uint8_t, 4> rgba{};

        // array indices
        int32_t indexP   = 0;
        int32_t indexT   = 0;
        int32_t indexTC  = 0;
        int32_t index2TC = 0;
        // elements to render
        uint32_t elementsP   = 0;
        uint32_t elementsT   = 0;
        uint32_t elementsTC  = 0;
        uint32_t elements2TC = 0;

        int32_t* currentIndex     = nullptr;
        uint32_t* currentElements = nullptr;

        // index buffer pointer
        uint32_t const * indexBuffer = nullptr;

        auto logQueuedTextureQuad = [&](uint32_t textureId, int32_t currentIndexValue, uint32_t elementCount) {
            if (mode != GL_TRIANGLES || indexBuffer != m_tIndices.data() || elementCount != 6 || textureId == 0) {
                return;
            }

            if (currentIndexValue < 0 || static_cast<size_t>(currentIndexValue) >= m_tIndices.size()) {
                return;
            }

            // The index buffer is the vector's backing store and the index was
            // already range-checked, so direct indexing is intentional here.
            uint32_t const firstVertex =
                indexBuffer[currentIndexValue]; // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
            if ((firstVertex + 3) >= m_renderTextureDatas.size()) {
                return;
            }

            auto const & v0 = m_renderTextureDatas.at(firstVertex + 0);
            auto const & v1 = m_renderTextureDatas.at(firstVertex + 1);
            auto const & v2 = m_renderTextureDatas.at(firstVertex + 2);
            auto const & v3 = m_renderTextureDatas.at(firstVertex + 3);

            float const minX = std::min({v0.vertex.at(0), v1.vertex.at(0), v2.vertex.at(0), v3.vertex.at(0)});
            float const maxX = std::max({v0.vertex.at(0), v1.vertex.at(0), v2.vertex.at(0), v3.vertex.at(0)});
            float const minY = std::min({v0.vertex.at(1), v1.vertex.at(1), v2.vertex.at(1), v3.vertex.at(1)});
            float const maxY = std::max({v0.vertex.at(1), v1.vertex.at(1), v2.vertex.at(1), v3.vertex.at(1)});

            if ((maxX - minX) != 33.0F || (maxY - minY) != 16.0F) {
                return;
            }

            std::array<GLint, 4> scissorBox = {0, 0, 0, 0};
            glGetIntegerv(GL_SCISSOR_BOX, scissorBox.data());
            GLboolean const scissorEnabled = glIsEnabled(GL_SCISSOR_TEST);

            FL_LOG(
                _guiLog(),
                std::format(
                    "renderWithoutZ flush: tex={} quad=({:.1f},{:.1f})-({:.1f},{:.1f}) size=({:.1f}x{:.1f}) "
                    "elemCount={} colorEnabled={} scissorEnabled={} scissor=({},{} {}x{}) blend=({}, {})",
                    textureId,
                    minX,
                    minY,
                    maxX,
                    maxY,
                    maxX - minX,
                    maxY - minY,
                    elementCount,
                    m_state.color_enabled,
                    scissorEnabled == GL_TRUE,
                    scissorBox.at(0),
                    scissorBox.at(1),
                    scissorBox.at(2),
                    scissorBox.at(3),
                    src,
                    dst));
        };

        // stride
        uint32_t const strideP   = sizeof(renderDataP);
        uint32_t const strideT   = sizeof(renderDataT);
        uint32_t const strideTC  = sizeof(renderDataTC);
        uint32_t const stride2TC = sizeof(renderData2TC);

        // disable alpha and depth tests
        disableAlphaTest();
        disableDepthTest();

        if (m_renderObjects.at(0).overlay_type == OVERLAY_TYPE_NONE) {
            // texture without color/alpha
            if (!m_renderObjects.at(0).color) {
                // set pointer
                disableColorArray();
                setVertexPointer(2, strideT, &m_renderTextureDatas.at(0).vertex);
                setTexCoordPointer(0, strideT, &m_renderTextureDatas.at(0).texel);
                indexBuffer     = m_tIndices.data();
                currentIndex    = &indexT;
                currentElements = &elementsT;
                // texture with color/alpha
            } else if (m_renderObjects.at(0).texture_id != 0) {
                // set pointer
                enableColorArray();
                setVertexPointer(2, strideTC, &m_renderTextureColorDatas.at(0).vertex);
                setTexCoordPointer(0, strideTC, &m_renderTextureColorDatas.at(0).texel);
                setColorPointer(strideTC, &m_renderTextureColorDatas.at(0).color);
                indexBuffer     = m_tcIndices.data();
                currentIndex    = &indexTC;
                currentElements = &elementsTC;
                // primitive
            } else {
                // set pointer
                enableColorArray();
                setVertexPointer(2, strideP, &m_renderPrimitiveDatas.at(0).vertex);
                setColorPointer(strideP, &m_renderPrimitiveDatas.at(0).color);
                indexBuffer     = m_pIndices.data();
                currentIndex    = &indexP;
                currentElements = &elementsP;
            }
            // multitexture overlay
        } else {
            // set pointer
            setVertexPointer(2, stride2TC, &m_renderMultitextureDatas.at(0).vertex);
            setColorPointer(stride2TC, &m_renderMultitextureDatas.at(0).color);
            setTexCoordPointer(0, stride2TC, &m_renderMultitextureDatas.at(0).texel);
            indexBuffer     = m_tc2Indices.data();
            currentIndex    = &index2TC;
            currentElements = &elements2TC;
        }

        for (auto const & ro : m_renderObjects) {
            // first we look for changes
            if (ro.mode != mode) {
                type   = true;
                render = true;
            } else if (ro.mode == GL_LINE_STRIP || ro.mode == GL_LINE_LOOP) {
                // do not batch line strips, loops or triangle fans to avoid side effects
                render = true;
            }
            if (ro.texture_id != texture_id) {
                texture = true;
                render  = true;
            }
            if (ro.color != m_state.color_enabled) {
                color  = true;
                render = true;
            }
            if (ro.overlay_type != overlay_type ||
                (ro.overlay_type != OVERLAY_TYPE_NONE &&
                 ((memcmp(rgba.data(), ro.rgba.data(), sizeof(uint8_t) * 4) != 0) || ro.overlay_id != texture_id2))) {
                mt     = true;
                render = true;
            }
            if (m_state.lightmodel != 0U) {
                if (ro.src != src || ro.dst != dst) {
                    blending = true;
                    render   = true;
                }
                if (ro.light != m_state.light_enabled) {
                    light  = true;
                    render = true;
                }
                if (ro.stencil_test != m_state.sten_enabled) {
                    stencil = true;
                    render  = true;
                } else if (ro.stencil_test) {
                    if (ro.stencil_ref != m_state.sten_ref || ro.stencil_op != m_state.sten_op ||
                        ro.stencil_func != m_state.sten_func) {
                        stencil = true;
                        render  = true;
                    }
                }
            }

            // if changes then we render all previously elements
            if (render) {
                if (*currentElements > 0) {
                    logQueuedTextureQuad(texture_id, *currentIndex, *currentElements);
                    // render
                    // glDrawElements takes a raw offset pointer into the index buffer;
                    // this pointer arithmetic is required by the OpenGL API.
                    glDrawElements(
                        mode,
                        toGLsizei(*currentElements),
                        GL_UNSIGNED_INT,
                        indexBuffer + *currentIndex); // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
                    *currentIndex += *currentElements;
                }
                // switch mode
                if (type) {
                    mode = ro.mode;
                    type = false;
                }
                // switch coloring
                if (color) {
                    if (ro.color && !m_state.color_enabled) {
                        enableColorArray();
                        if (ro.overlay_type == OVERLAY_TYPE_NONE) {
                            if (ro.texture_id != 0) {
                                setVertexPointer(2, strideTC, &m_renderTextureColorDatas.at(0).vertex);
                                setTexCoordPointer(0, strideTC, &m_renderTextureColorDatas.at(0).texel);
                                setColorPointer(strideTC, &m_renderTextureColorDatas.at(0).color);
                                indexBuffer     = m_tcIndices.data();
                                currentElements = &elementsTC;
                                currentIndex    = &indexTC;
                            } else {
                                setVertexPointer(2, strideP, &m_renderPrimitiveDatas.at(0).vertex);
                                setColorPointer(strideP, &m_renderPrimitiveDatas.at(0).color);
                                indexBuffer     = m_pIndices.data();
                                currentElements = &elementsP;
                                currentIndex    = &indexP;
                            }
                        }
                    } else if (!ro.color && m_state.color_enabled) {
                        disableColorArray();
                        if (ro.overlay_type == OVERLAY_TYPE_NONE) {
                            setVertexPointer(2, strideT, &m_renderTextureDatas.at(0).vertex);
                            setTexCoordPointer(0, strideT, &m_renderTextureDatas.at(0).texel);
                            indexBuffer     = m_tIndices.data();
                            currentElements = &elementsT;
                            currentIndex    = &indexT;
                        }
                    }
                    color = false;
                }
                // multitexturing
                if (mt) {
                    switch (ro.overlay_type) {
                    case OVERLAY_TYPE_NONE:
                        disableTextures(3);
                        disableTextures(2);
                        disableTextures(1);

                        if (ro.texture_id != 0) {
                            enableTextures(0);
                            if (m_state.color_enabled) {
                                setVertexPointer(2, strideTC, &m_renderTextureColorDatas.at(0).vertex);
                                setTexCoordPointer(0, strideTC, &m_renderTextureColorDatas.at(0).texel);
                                setColorPointer(strideTC, &m_renderTextureColorDatas.at(0).color);
                                indexBuffer     = m_tcIndices.data();
                                currentElements = &elementsTC;
                                currentIndex    = &indexTC;
                            } else {
                                setVertexPointer(2, strideT, &m_renderTextureDatas.at(0).vertex);
                                setTexCoordPointer(0, strideT, &m_renderTextureDatas.at(0).texel);
                                indexBuffer     = m_tIndices.data();
                                currentIndex    = &indexT;
                                currentElements = &elementsT;
                            }
                        } else {
                            setVertexPointer(2, strideP, &m_renderPrimitiveDatas.at(0).vertex);
                            setColorPointer(strideP, &m_renderPrimitiveDatas.at(0).color);
                            indexBuffer     = m_pIndices.data();
                            currentElements = &elementsP;
                            currentIndex    = &indexP;
                        }
                        texture_id2 = 0;
                        break;
                    case OVERLAY_TYPE_COLOR:
                        disableTextures(3);
                        disableTextures(2);
                        bindTexture(1, m_maskOverlay);
                        setEnvironmentalColor(1, &ro.rgba.at(0));
                        enableTextures(0);

                        // set pointer
                        setVertexPointer(2, stride2TC, &m_renderMultitextureDatas.at(0).vertex);
                        setColorPointer(stride2TC, &m_renderMultitextureDatas.at(0).color);
                        setTexCoordPointer(1, stride2TC, &m_renderMultitextureDatas.at(0).texel2);
                        setTexCoordPointer(0, stride2TC, &m_renderMultitextureDatas.at(0).texel);
                        indexBuffer = m_tc2Indices.data();

                        texture_id2     = m_maskOverlay;
                        currentElements = &elements2TC;
                        currentIndex    = &index2TC;
                        break;
                    case OVERLAY_TYPE_COLOR_AND_TEXTURE:
                        disableTextures(3);
                        disableTextures(1);
                        bindTexture(2, ro.overlay_id);
                        setEnvironmentalColor(2, &ro.rgba.at(0));
                        enableTextures(0);

                        // set pointer
                        setVertexPointer(2, stride2TC, &m_renderMultitextureDatas.at(0).vertex);
                        setColorPointer(stride2TC, &m_renderMultitextureDatas.at(0).color);
                        setTexCoordPointer(2, stride2TC, &m_renderMultitextureDatas.at(0).texel2);
                        setTexCoordPointer(0, stride2TC, &m_renderMultitextureDatas.at(0).texel);
                        indexBuffer = m_tc2Indices.data();

                        texture_id2     = ro.overlay_id;
                        currentElements = &elements2TC;
                        currentIndex    = &index2TC;
                        break;
                    case OVERLAY_TYPE_TEXTURES_AND_FACTOR:
                        disableTextures(2);
                        disableTextures(1);
                        bindTexture(3, ro.overlay_id);
                        setEnvironmentalColor(3, &ro.rgba.at(0));
                        enableTextures(0);

                        // set pointer
                        setVertexPointer(2, stride2TC, &m_renderMultitextureDatas.at(0).vertex);
                        setColorPointer(stride2TC, &m_renderMultitextureDatas.at(0).color);
                        setTexCoordPointer(3, stride2TC, &m_renderMultitextureDatas.at(0).texel2);
                        setTexCoordPointer(0, stride2TC, &m_renderMultitextureDatas.at(0).texel);
                        indexBuffer = m_tc2Indices.data();

                        texture_id2     = ro.overlay_id;
                        currentElements = &elements2TC;
                        currentIndex    = &index2TC;
                        break;
                    }
                    memcpy(rgba.data(), ro.rgba.data(), sizeof(uint8_t) * 4);
                    overlay_type = ro.overlay_type;
                    mt           = false;
                }
                // switch texturing
                if (texture) {
                    if (ro.texture_id != 0) {
                        bindTexture(0, ro.texture_id);
                        texture_id = ro.texture_id;
                        if (ro.overlay_type == OVERLAY_TYPE_NONE) {
                            if (m_state.color_enabled) {
                                setVertexPointer(2, strideTC, &m_renderTextureColorDatas.at(0).vertex);
                                setTexCoordPointer(0, strideTC, &m_renderTextureColorDatas.at(0).texel);
                                setColorPointer(strideTC, &m_renderTextureColorDatas.at(0).color);
                                indexBuffer     = m_tcIndices.data();
                                currentElements = &elementsTC;
                                currentIndex    = &indexTC;
                            } else {
                                setVertexPointer(2, strideT, &m_renderTextureDatas.at(0).vertex);
                                setTexCoordPointer(0, strideT, &m_renderTextureDatas.at(0).texel);
                                indexBuffer     = m_tIndices.data();
                                currentElements = &elementsT;
                                currentIndex    = &indexT;
                            }
                        }
                    } else {
                        disableTextures(0);
                        texture_id = 0;
                        if (ro.overlay_type == OVERLAY_TYPE_NONE) {
                            setVertexPointer(2, strideP, &m_renderPrimitiveDatas.at(0).vertex);
                            setColorPointer(strideP, &m_renderPrimitiveDatas.at(0).color);
                            indexBuffer     = m_pIndices.data();
                            currentElements = &elementsP;
                            currentIndex    = &indexP;
                        }
                    }
                    texture = false;
                }

                // set element to current size
                *currentElements = ro.size;

                // if lighting is enabled we have to consider a few more values
                if (m_state.lightmodel != 0U) {
                    // change blending
                    if (blending) {
                        src = ro.src;
                        dst = ro.dst;
                        changeBlending(ro.src, ro.dst);
                        blending = false;
                    }
                    // change light
                    if (light) {
                        if (ro.light && !m_state.light_enabled) {
                            enableLighting();
                        } else if (!ro.light && m_state.light_enabled) {
                            disableLighting();
                        }
                        light = false;
                    }
                    // change stencil
                    if (stencil) {
                        if (ro.stencil_test) {
                            setStencilTest(ro.stencil_ref, ro.stencil_op, ro.stencil_func);
                            setAlphaTest(0.0);
                        } else {
                            disableAlphaTest();
                            disableStencilTest();
                        }
                        stencil = false;
                    }
                }

                render = false;
            } else {
                // else add the element
                *currentElements += ro.size;
            }
        }
        // render
        logQueuedTextureQuad(texture_id, *currentIndex, *currentElements);
        // glDrawElements takes a raw offset pointer into the index buffer;
        // this pointer arithmetic is required by the OpenGL API.
        glDrawElements(
            mode,
            toGLsizei(*currentElements),
            GL_UNSIGNED_INT,
            indexBuffer + *currentIndex); // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)

        // reset all states
        if (overlay_type != OVERLAY_TYPE_NONE) {
            disableTextures(3);
            disableTextures(2);
            disableTextures(1);
        }
        disableTextures(0);
        enableColorArray();

        if (m_state.lightmodel != 0) {
            changeBlending(4, 5);
            disableLighting();
            disableStencilTest();
            disableAlphaTest();
        }

        m_renderPrimitiveDatas.clear();
        m_renderTextureDatas.clear();
        m_renderTextureColorDatas.clear();
        m_renderMultitextureDatas.clear();
        m_renderObjects.clear();

        m_pIndices.clear();
        m_tIndices.clear();
        m_tcIndices.clear();
        m_tc2Indices.clear();
    }

    void RenderBackendOpenGL::renderWithZ()
    {
        // stride
        uint32_t const stride = sizeof(renderDataZ);

        // set pointer
        setVertexPointer(3, stride, &m_renderTextureDatasZ.at(0).vertex);
        setTexCoordPointer(0, stride, &m_renderTextureDatasZ.at(0).texel);

        // array index
        int32_t index = 0;
        // elements to render
        uint32_t elements = 0;
        // texture id
        uint32_t texture_id = 0;

        int32_t* currentIndex     = &index;
        uint32_t* currentElements = &elements;

        enableAlphaTest();
        enableDepthTest();
        enableTextures(0);
        enableLighting();
        disableColorArray();

        for (auto const & ro : m_renderTextureObjectsZ) {
            // if changes then we render all previously elements
            if (ro.texture_id != texture_id) {
                if (*currentElements > 0) {
                    // render
                    glDrawElements(
                        GL_TRIANGLES,
                        toGLsizei(*currentElements),
                        GL_UNSIGNED_INT,
                        &m_indices.at(toSizeTIndex(*currentIndex)));
                    *currentIndex += *currentElements;
                }

                if (ro.texture_id != 0) {
                    bindTexture(0, ro.texture_id);
                    texture_id = ro.texture_id;
                } else {
                    disableTextures(0);
                    texture_id = 0;
                }

                // set element to current size
                *currentElements = 6;
            } else {
                // else add the element
                *currentElements += 6;
            }
        }

        // render
        glDrawElements(
            GL_TRIANGLES, toGLsizei(*currentElements), GL_UNSIGNED_INT, &m_indices.at(toSizeTIndex(*currentIndex)));

        // reset all states
        disableLighting();
        disableTextures(0);
        disableAlphaTest();
        disableDepthTest();
        enableColorArray();

        m_renderTextureDatasZ.clear();
        m_renderTextureObjectsZ.clear();
    }

    void RenderBackendOpenGL::renderWithZTest()
    {
        // stride
        uint32_t const stride = sizeof(renderDataZ);

        // set pointer
        setVertexPointer(3, stride, &m_renderZ_datas.at(0).vertex);
        setTexCoordPointer(0, stride, &m_renderZ_datas.at(0).texel);

        enableAlphaTest();
        enableDepthTest();
        enableTextures(0);
        enableLighting();
        disableColorArray();

        // Each batch stores four vertices per quad in the corner order used by
        // addImageToArrayZ(): top-left, bottom-left, bottom-right, top-right.
        // Split that quad into the same two triangles used by the other
        // indexed paths instead of relying on the legacy quad primitive.
        std::vector<uint32_t> indices;
        uint32_t const totalQuads = std::accumulate(
            m_renderZ_objects.begin(), m_renderZ_objects.end(), uint32_t{0U}, [](uint32_t sum, auto const & obj) {
                return sum + obj.elements / 4U;
            });
        indices.reserve(static_cast<std::size_t>(totalQuads) * 6U);
        for (auto const & obj : m_renderZ_objects) {
            for (uint32_t quad = 0; quad < obj.elements / 4U; ++quad) {
                uint32_t const base = obj.index + 4U * quad;
                indices.push_back(base);
                indices.push_back(base + 1U);
                indices.push_back(base + 2U);
                indices.push_back(base);
                indices.push_back(base + 2U);
                indices.push_back(base + 3U);
            }
        }

        auto iter                  = m_renderZ_objects.begin();
        std::ptrdiff_t indexOffset = 0;
        for (; iter != m_renderZ_objects.end(); ++iter) {
            bindTexture(iter->texture_id);
            uint32_t const count = (iter->elements / 4U) * 6U;
            glDrawElements(GL_TRIANGLES, toGLsizei(count), GL_UNSIGNED_INT, indices.data() + indexOffset);
            indexOffset += static_cast<std::ptrdiff_t>(count);
        }
        m_renderZ_objects.clear();

        // reset all states
        disableLighting();
        disableTextures(0);
        disableAlphaTest();
        disableDepthTest();
        enableColorArray();
    }

    void RenderBackendOpenGL::renderWithColorAndZ()
    {
        // stride
        uint32_t const stride = sizeof(renderDataColorZ);

        // set pointer
        setVertexPointer(3, stride, &m_renderTextureColorDatasZ.at(0).vertex);
        setTexCoordPointer(0, stride, &m_renderTextureColorDatasZ.at(0).texel);
        setColorPointer(stride, &m_renderTextureColorDatasZ.at(0).color);

        // array index
        int32_t index = 0;
        // elements to render
        uint32_t elements = 0;
        // texture id
        uint32_t texture_id = 0;

        int32_t* currentIndex     = &index;
        uint32_t* currentElements = &elements;

        enableDepthTest();
        // use own value, other option would be to disable it
        setAlphaTest(0.008F);
        enableTextures(0);
        enableLighting();

        for (auto const & ro : m_renderTextureColorObjectsZ) {
            // if changes then we render all previously elements
            if (ro.texture_id != texture_id) {
                if (*currentElements > 0) {
                    // render
                    glDrawElements(
                        GL_TRIANGLES,
                        toGLsizei(*currentElements),
                        GL_UNSIGNED_INT,
                        &m_indices.at(toSizeTIndex(*currentIndex)));
                    *currentIndex += *currentElements;
                }

                if (ro.texture_id != 0) {
                    bindTexture(0, ro.texture_id);
                    texture_id = ro.texture_id;
                } else {
                    disableTextures(0);
                    texture_id = 0;
                }

                // set element to current size
                *currentElements = 6;
            } else {
                // else add the element
                *currentElements += 6;
            }
        }

        // render
        glDrawElements(
            GL_TRIANGLES, toGLsizei(*currentElements), GL_UNSIGNED_INT, &m_indices.at(toSizeTIndex(*currentIndex)));

        // reset all states
        disableLighting();
        disableTextures(0);
        setAlphaTest(m_alphaValue);
        disableAlphaTest();
        disableDepthTest();

        m_renderTextureColorDatasZ.clear();
        m_renderTextureColorObjectsZ.clear();
    }

    void RenderBackendOpenGL::renderWithMultitextureAndZ()
    {
        // bools to indicate changes
        bool texture = false;
        bool render  = false;
        bool mt      = false;

        // stride
        uint32_t const stride = sizeof(renderData2TCZ);

        // set pointer
        setVertexPointer(3, stride, &m_renderMultitextureDatasZ.at(0).vertex);
        setTexCoordPointer(0, stride, &m_renderMultitextureDatasZ.at(0).texel);
        setTexCoordPointer(1, stride, &m_renderMultitextureDatasZ.at(0).texel2);
        setTexCoordPointer(2, stride, &m_renderMultitextureDatasZ.at(0).texel2);
        setTexCoordPointer(3, stride, &m_renderMultitextureDatasZ.at(0).texel2);
        setColorPointer(stride, &m_renderMultitextureDatasZ.at(0).color);

        // array index
        int32_t index = 0;
        // elements to render
        uint32_t elements = 0;
        // texture id
        uint32_t texture_id  = 0;
        uint32_t texture_id2 = 0;
        // overlay type
        OverlayType overlay_type = OVERLAY_TYPE_NONE;
        // overlay color
        std::array<uint8_t, 4> color{};

        int32_t* currentIndex     = &index;
        uint32_t* currentElements = &elements;

        enableDepthTest();
        enableAlphaTest();
        enableTextures(0);
        enableLighting();

        for (auto const & ro : m_renderMultitextureObjectsZ) {
            // first we look for changes
            if (ro.texture_id != texture_id) {
                texture = true;
                render  = true;
            }
            if (ro.overlay_type != overlay_type ||
                (ro.overlay_type != OVERLAY_TYPE_NONE &&
                 ((memcmp(color.data(), ro.rgba.data(), sizeof(uint8_t) * 4) != 0) || ro.overlay_id != texture_id2))) {
                mt     = true;
                render = true;
            }

            // if changes then we render all previously elements
            if (render) {
                if (*currentElements > 0) {
                    // render
                    glDrawElements(
                        GL_TRIANGLES,
                        toGLsizei(*currentElements),
                        GL_UNSIGNED_INT,
                        &m_indices.at(toSizeTIndex(*currentIndex)));
                    *currentIndex += *currentElements;
                }
                // multitexturing
                if (mt) {
                    switch (ro.overlay_type) {
                    case OVERLAY_TYPE_NONE:
                        disableTextures(3);
                        disableTextures(2);
                        disableTextures(1);
                        enableTextures(0);

                        texture_id2 = 0;
                        break;
                    case OVERLAY_TYPE_COLOR:
                        disableTextures(3);
                        disableTextures(2);
                        bindTexture(1, m_maskOverlay);
                        setEnvironmentalColor(1, &ro.rgba.at(0));
                        enableTextures(0);

                        texture_id2 = m_maskOverlay;
                        break;
                    case OVERLAY_TYPE_COLOR_AND_TEXTURE:
                        disableTextures(3);
                        disableTextures(1);
                        bindTexture(2, ro.overlay_id);
                        setEnvironmentalColor(2, &ro.rgba.at(0));
                        enableTextures(0);

                        texture_id2 = ro.overlay_id;
                        break;
                    case OVERLAY_TYPE_TEXTURES_AND_FACTOR:
                        disableTextures(2);
                        disableTextures(1);
                        bindTexture(3, ro.overlay_id);
                        setEnvironmentalColor(3, &ro.rgba.at(0));
                        enableTextures(0);

                        texture_id2 = ro.overlay_id;
                        break;
                    }
                    memcpy(color.data(), ro.rgba.data(), sizeof(uint8_t) * 4);
                    overlay_type = ro.overlay_type;
                    mt           = false;
                }

                // switch texturing
                if (texture) {
                    if (ro.texture_id != 0) {
                        bindTexture(0, ro.texture_id);
                        texture_id = ro.texture_id;
                    } else {
                        disableTextures(0);
                        texture_id = 0;
                    }
                    texture = false;
                }

                // set element to current size
                *currentElements = ro.size;
                render           = false;
            } else {
                // else add the element
                *currentElements += ro.size;
            }
        }
        // render
        glDrawElements(
            GL_TRIANGLES, toGLsizei(*currentElements), GL_UNSIGNED_INT, &m_indices.at(toSizeTIndex(*currentIndex)));

        // reset all states
        if (overlay_type != OVERLAY_TYPE_NONE) {
            disableTextures(3);
            disableTextures(2);
            disableTextures(1);
        }
        disableTextures(0);
        disableLighting();
        disableAlphaTest();
        disableDepthTest();

        m_renderMultitextureDatasZ.clear();
        m_renderMultitextureObjectsZ.clear();
    }

    void RenderBackendOpenGL::renderVertexArrays()
    {
        // z stuff
        if (!m_renderZ_objects.empty()) {
            renderWithZTest();
        }
        if (!m_renderTextureObjectsZ.empty()) {
            renderWithZ();
        }
        if (!m_renderMultitextureObjectsZ.empty()) {
            renderWithMultitextureAndZ();
        }
        if (!m_renderTextureColorObjectsZ.empty()) {
            renderWithColorAndZ();
        }

        // objects without z
        if (!m_renderObjects.empty()) {
            renderWithoutZ();
        }
    }

    bool RenderBackendOpenGL::putPixel(int32_t x, int32_t y, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        if ((x < 0) || (x >= static_cast<int32_t>(m_target->w)) || (y < 0) ||
            (y >= static_cast<int32_t>(m_target->h))) {
            return false;
        }
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(x) + 0.375F;
        rd.vertex.at(1) = static_cast<float>(y) + 0.375F;
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);

        m_pIndices.push_back(m_pIndices.empty() ? 0 : m_pIndices.back() + 1);

        RenderObject const ro(GL_POINTS, 1);
        m_renderObjects.push_back(ro);

        return true;
    }

    void RenderBackendOpenGL::drawLine(Point const & p1, Point const & p2, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p1.x) + 0.375F;
        rd.vertex.at(1) = static_cast<float>(p1.y) + 0.375F;
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p2.x) + 0.375F;
        rd.vertex.at(1) = static_cast<float>(p2.y) + 0.375F;
        m_renderPrimitiveDatas.push_back(rd);

        m_pIndices.push_back(m_pIndices.empty() ? 0 : m_pIndices.back() + 1);
        m_pIndices.push_back(m_pIndices.back() + 1);

        RenderObject const ro(GL_LINES, 2);
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawThickLine(
        Point const & p1, Point const & p2, uint8_t width, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        float const xDiff = static_cast<float>(p2.x - p1.x);
        float const yDiff = static_cast<float>(p2.y - p1.y);
        float const halfW = static_cast<float>(width) / 2.0F;
        float angle       = (Mathf::ATan2(yDiff, xDiff) * (180.0F / Mathf::pi())) + 90.0F;
        if (angle < 0.0F) {
            angle += 360.0F;
        } else if (angle > 360.0F) {
            angle -= 360.0F;
        }
        angle *= Mathf::pi() / 180.0F;
        float const cornerX = halfW * Mathf::Cos(angle);
        float const cornerY = halfW * Mathf::Sin(angle);

        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p1.x) + cornerX;
        rd.vertex.at(1) = static_cast<float>(p1.y) + cornerY;
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);
        rd.vertex.at(0) = static_cast<float>(p2.x) + cornerX;
        rd.vertex.at(1) = static_cast<float>(p2.y) + cornerY;
        m_renderPrimitiveDatas.push_back(rd);
        rd.vertex.at(0) = static_cast<float>(p2.x) - cornerX;
        rd.vertex.at(1) = static_cast<float>(p2.y) - cornerY;
        m_renderPrimitiveDatas.push_back(rd);
        rd.vertex.at(0) = static_cast<float>(p1.x) - cornerX;
        rd.vertex.at(1) = static_cast<float>(p1.y) - cornerY;
        m_renderPrimitiveDatas.push_back(rd);

        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        std::array<uint32_t, 6> indices{index, index + 1, index + 2, index, index + 2, index + 3};
        m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());

        RenderObject const ro(GL_TRIANGLES, 6);
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawPolyLine(
        std::vector<Point> const & points, uint8_t width, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        if (points.size() < 2) {
            return;
        }
        auto it = points.begin();
        if (width > 1) {
            uint32_t const capRadius = static_cast<uint32_t>(width / 2U);
            Point old                = *it;
            ++it;
            for (; it != points.end(); ++it) {
                drawThickLine(old, *it, width, r, g, b, a);
                drawFillCircle(old, capRadius, r, g, b, a);
                old = *it;
            }
            drawFillCircle(old, capRadius, r, g, b, a);
        } else {
            renderDataP rd{};
            rd.color.at(0) = r;
            rd.color.at(1) = g;
            rd.color.at(2) = b;
            rd.color.at(3) = a;
            for (; it != points.end(); ++it) {
                rd.vertex.at(0) = static_cast<float>((*it).x);
                rd.vertex.at(1) = static_cast<float>((*it).y);
                m_renderPrimitiveDatas.push_back(rd);
                m_pIndices.push_back(m_pIndices.empty() ? 0 : m_pIndices.back() + 1);
            }
            RenderObject const ro(GL_LINE_STRIP, toRenderObjectSize(points.size()));
            m_renderObjects.push_back(ro);
        }
    }

    void RenderBackendOpenGL::drawBezier(
        std::vector<Point> const & points, int32_t steps, uint8_t width, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        if (points.size() < 2) {
            return;
        }
        int32_t const elements = toInt32Dimension(static_cast<uint32_t>(points.size()));
        if (elements < 3 || steps < 2) {
            return;
        }

        bool const thick = width > 1;
        float const step = 1.0F / static_cast<float>(steps - 1);
        float t          = 0.0F;
        Point old        = getBezierPoint(points, elements + 1, t);
        if (thick) {
            uint32_t const capRadius = static_cast<uint32_t>(width / 2U);
            for (int32_t i = 0; i <= (elements * steps); ++i) {
                t += step;
                Point const next = getBezierPoint(points, elements, t);
                drawThickLine(old, next, width, r, g, b, a);
                drawFillCircle(old, capRadius, r, g, b, a);
                old = next;
            }
            drawFillCircle(old, capRadius, r, g, b, a);
        } else {
            renderDataP rd{};
            rd.color.at(0) = r;
            rd.color.at(1) = g;
            rd.color.at(2) = b;
            rd.color.at(3) = a;
            for (int32_t i = 0; i <= (elements * steps); ++i) {
                t += step;
                Point const next = getBezierPoint(points, elements, t);
                rd.vertex.at(0)  = static_cast<float>(old.x);
                rd.vertex.at(1)  = static_cast<float>(old.y);
                m_renderPrimitiveDatas.push_back(rd);
                old = next;
                m_pIndices.push_back(m_pIndices.empty() ? 0 : m_pIndices.back() + 1);
            }
            RenderObject const ro(GL_LINE_STRIP, toRenderObjectSize((elements * steps) + 1));
            m_renderObjects.push_back(ro);
        }
    }

    void RenderBackendOpenGL::drawTriangle(
        Point const & p1, Point const & p2, Point const & p3, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p1.x);
        rd.vertex.at(1) = static_cast<float>(p1.y);
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p2.x);
        rd.vertex.at(1) = static_cast<float>(p2.y);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p3.x);
        rd.vertex.at(1) = static_cast<float>(p3.y);
        m_renderPrimitiveDatas.push_back(rd);

        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        std::array<uint32_t, 3> indices{index, index + 1, index + 2};
        m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());

        RenderObject const ro(GL_TRIANGLES, 3);
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::fillTriangle(
        Point const & p1, Point const & p2, Point const & p3, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        // GL_CULL_FACE is on with GL_CCW front faces, so the winding has to match
        // the other filled primitives or the triangle is culled. Callers should
        // not have to care, so normalise it here.
        Point const & v0    = p1;
        Point v1            = p2;
        Point v2            = p3;
        int64_t const cross = (static_cast<int64_t>(v1.x - v0.x) * static_cast<int64_t>(v2.y - v0.y)) -
                              (static_cast<int64_t>(v1.y - v0.y) * static_cast<int64_t>(v2.x - v0.x));
        if (cross > 0) {
            std::swap(v1, v2);
        }

        renderDataP rd{};
        rd.color.at(0) = r;
        rd.color.at(1) = g;
        rd.color.at(2) = b;
        rd.color.at(3) = a;

        rd.vertex.at(0) = static_cast<float>(v0.x);
        rd.vertex.at(1) = static_cast<float>(v0.y);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(v1.x);
        rd.vertex.at(1) = static_cast<float>(v1.y);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(v2.x);
        rd.vertex.at(1) = static_cast<float>(v2.y);
        m_renderPrimitiveDatas.push_back(rd);

        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        std::array<uint32_t, 3> indices{index, index + 1, index + 2};
        m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());

        RenderObject const ro(GL_TRIANGLES, 3);
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawRectangle(
        Point const & p, uint16_t w, uint16_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p.x);
        rd.vertex.at(1) = static_cast<float>(p.y);
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p.x + w);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(1) = static_cast<float>(p.y + h);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p.x);
        m_renderPrimitiveDatas.push_back(rd);

        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        std::array<uint32_t, 4> indices{index, index + 1, index + 2, index + 3};
        m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());

        RenderObject const ro(GL_LINE_LOOP, 4);
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::fillRectangle(
        Point const & p, uint16_t w, uint16_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p.x);
        rd.vertex.at(1) = static_cast<float>(p.y);
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(1) = static_cast<float>(p.y + h);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p.x + w);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(1) = static_cast<float>(p.y);
        m_renderPrimitiveDatas.push_back(rd);

        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        std::array<uint32_t, 6> indices{index, index + 1, index + 2, index, index + 2, index + 3};
        m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());

        RenderObject const ro(GL_TRIANGLES, 6);
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawQuad(
        Point const & p1,
        Point const & p2,
        Point const & p3,
        Point const & p4,
        uint8_t r,
        uint8_t g,
        uint8_t b,
        uint8_t a)
    {
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p1.x);
        rd.vertex.at(1) = static_cast<float>(p1.y);
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p2.x);
        rd.vertex.at(1) = static_cast<float>(p2.y);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p3.x);
        rd.vertex.at(1) = static_cast<float>(p3.y);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p4.x);
        rd.vertex.at(1) = static_cast<float>(p4.y);
        m_renderPrimitiveDatas.push_back(rd);

        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        std::array<uint32_t, 6> indices{index, index + 1, index + 2, index, index + 2, index + 3};
        m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());

        RenderObject const ro(GL_TRIANGLES, 6);
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawVertex(
        Point const & p, uint8_t const size, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p.x - size);
        rd.vertex.at(1) = static_cast<float>(p.y + size);
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p.x + size);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(1) = static_cast<float>(p.y - size);
        m_renderPrimitiveDatas.push_back(rd);

        rd.vertex.at(0) = static_cast<float>(p.x - size);
        m_renderPrimitiveDatas.push_back(rd);

        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        std::array<uint32_t, 4> indices{index, index + 1, index + 2, index + 3};
        m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());

        RenderObject const ro(GL_LINE_LOOP, 4);
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawCircle(Point const & p, uint32_t radius, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        // set side length to 5 and calculate needed divisions
        int32_t subdivisions = static_cast<int32_t>(roundf(Mathf::pi() / (5.0F / (2.0F * static_cast<float>(radius)))));
        subdivisions         = std::max(subdivisions, 12);
        float const radiusF  = static_cast<float>(radius);
        float const step     = Mathf::twoPi() / static_cast<float>(subdivisions);
        float angle          = 0.0F;

        renderDataP rd{};
        rd.color.at(0) = r;
        rd.color.at(1) = g;
        rd.color.at(2) = b;
        rd.color.at(3) = a;
        for (int32_t i = 0; i < subdivisions - 1; ++i) {
            rd.vertex.at(0) = (radiusF * Mathf::Cos(angle)) + static_cast<float>(p.x);
            rd.vertex.at(1) = (radiusF * Mathf::Sin(angle)) + static_cast<float>(p.y);
            m_renderPrimitiveDatas.push_back(rd);
            angle += step;
            m_pIndices.push_back(m_pIndices.empty() ? 0 : m_pIndices.back() + 1);
        }

        RenderObject const ro(GL_LINE_LOOP, toRenderObjectSize(subdivisions - 1));
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawFillCircle(
        Point const & p, uint32_t radius, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        // set side length to 5 and calculate needed divisions
        int32_t subdivisions = static_cast<int32_t>(roundf(Mathf::pi() / (5.0F / (2.0F * static_cast<float>(radius)))));
        subdivisions         = std::max(subdivisions, 12);
        float const radiusF  = static_cast<float>(radius);
        float const step     = Mathf::twoPi() / static_cast<float>(subdivisions);
        float angle          = Mathf::twoPi();
        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        uint32_t lastIndex   = index;

        // center vertex
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p.x);
        rd.vertex.at(1) = static_cast<float>(p.y);
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);
        // reversed because of culling faces
        for (int32_t i = 0; i <= subdivisions; ++i) {
            rd.vertex.at(0) = (radiusF * Mathf::Cos(angle)) + static_cast<float>(p.x);
            rd.vertex.at(1) = (radiusF * Mathf::Sin(angle)) + static_cast<float>(p.y);
            m_renderPrimitiveDatas.push_back(rd);
            angle -= step;
            // forms triangle with start index, the last and a new one
            std::array<uint32_t, 3> indices{index, lastIndex, ++lastIndex};
            m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());
        }
        RenderObject const ro(GL_TRIANGLES, toRenderObjectSize((subdivisions + 1) * 3));
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawCircleSegment(
        Point const & p, uint32_t radius, int32_t sangle, int32_t eangle, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        float const radiusF = static_cast<float>(radius);
        float const step    = Mathf::twoPi() / 360.0F;
        int32_t elements    = 0;
        int32_t s           = (sangle + 360) % 360;
        int32_t e           = (eangle + 360) % 360;
        if (e == 0) {
            e = 360;
        }
        if (s == e) {
            return;
        }

        renderDataP rd{};
        rd.color.at(0) = r;
        rd.color.at(1) = g;
        rd.color.at(2) = b;
        rd.color.at(3) = a;
        float angle    = static_cast<float>(s) * step;
        for (; s <= e; ++s, angle += step, ++elements) {
            rd.vertex.at(0) = (radiusF * Mathf::Cos(angle)) + static_cast<float>(p.x);
            rd.vertex.at(1) = (radiusF * Mathf::Sin(angle)) + static_cast<float>(p.y);
            m_renderPrimitiveDatas.push_back(rd);
            m_pIndices.push_back(m_pIndices.empty() ? 0 : m_pIndices.back() + 1);
        }

        RenderObject const ro(GL_LINE_STRIP, toRenderObjectSize(elements));
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawFillCircleSegment(
        Point const & p, uint32_t radius, int32_t sangle, int32_t eangle, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        float const radiusF = static_cast<float>(radius);
        float const step    = Mathf::twoPi() / 360.0F;
        int32_t s           = (sangle + 360) % 360;
        int32_t e           = (eangle + 360) % 360;
        if (e == 0) {
            e = 360;
        }
        if (s == e) {
            return;
        }

        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        uint32_t lastIndex   = index;
        // center vertex
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p.x);
        rd.vertex.at(1) = static_cast<float>(p.y);
        rd.color.at(0)  = r;
        rd.color.at(1)  = g;
        rd.color.at(2)  = b;
        rd.color.at(3)  = a;
        m_renderPrimitiveDatas.push_back(rd);
        int32_t elements = 0;
        // reversed because of culling faces
        float angle = static_cast<float>(e) * step;
        for (; s <= e; ++s, angle -= step, ++elements) {
            rd.vertex.at(0) = (radiusF * Mathf::Cos(angle)) + static_cast<float>(p.x);
            rd.vertex.at(1) = (radiusF * Mathf::Sin(angle)) + static_cast<float>(p.y);

            m_renderPrimitiveDatas.push_back(rd);
            // forms triangle with start index, the last and a new one
            std::array<uint32_t, 3> indices{index, lastIndex, ++lastIndex};
            m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());
        }

        RenderObject const ro(GL_TRIANGLES, toRenderObjectSize(elements * 3));
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::drawLightPrimitive(
        Point const & p,
        uint8_t intensity,
        float radius,
        int32_t subdivisions,
        float xstretch,
        float ystretch,
        uint8_t red,
        uint8_t green,
        uint8_t blue)
    {
        float const step     = Mathf::twoPi() / static_cast<float>(subdivisions);
        uint32_t elements    = 0;
        uint32_t const index = m_pIndices.empty() ? 0 : m_pIndices.back() + 1;
        uint32_t lastIndex   = index;
        // center vertex
        renderDataP rd{};
        rd.vertex.at(0) = static_cast<float>(p.x);
        rd.vertex.at(1) = static_cast<float>(p.y);
        rd.color.at(0)  = red;
        rd.color.at(1)  = green;
        rd.color.at(2)  = blue;
        rd.color.at(3)  = intensity;
        m_renderPrimitiveDatas.push_back(rd);
        for (int32_t i = 0; i <= subdivisions; ++i) {
            float const angle = static_cast<float>(i) * step;
            rd.vertex.at(0)   = (radius * Mathf::Cos(angle + step) * xstretch) + static_cast<float>(p.x);
            rd.vertex.at(1)   = (radius * Mathf::Sin(angle + step) * ystretch) + static_cast<float>(p.y);
            rd.color.at(0)    = 0;
            rd.color.at(1)    = 0;
            rd.color.at(2)    = 0;
            rd.color.at(3)    = 255;
            m_renderPrimitiveDatas.push_back(rd);

            rd.vertex.at(0) = (radius * Mathf::Cos(angle) * xstretch) + static_cast<float>(p.x);
            rd.vertex.at(1) = (radius * Mathf::Sin(angle) * ystretch) + static_cast<float>(p.y);
            m_renderPrimitiveDatas.push_back(rd);
            // forms triangle with start index and two new ones
            std::array<uint32_t, 3> indices{index, ++lastIndex, ++lastIndex};
            m_pIndices.insert(m_pIndices.end(), indices.begin(), indices.end());
            elements += 3;
        }
        RenderObject const ro(GL_TRIANGLES, toRenderObjectSize(elements));
        m_renderObjects.push_back(ro);
    }

    void RenderBackendOpenGL::addImageToArray(
        uint32_t id, Rect const & rect, float const * st, uint8_t alpha, uint8_t const * rgba)
    {
        // Texture coordinates and colors arrive as fixed-size C arrays from the
        // renderer interface; indexing them directly is the established contract.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        RenderObject ro(GL_TRIANGLES, 6, id);

        /*
         if ((rect.w == 33 && rect.h == 16) || (rect.w == 39 && rect.h == 16)) {
             FL_LOG(
                 _guiLog,
                 std::format(
                     "RenderBackendOpenGL::addImageToArray tex={} rect=({},{} {}x{}) alpha={} rgba={} "
                     "st=({:.3f},{:.3f},{:.3f},{:.3f}) mode={}",
                     id,
                     rect.x,
                     rect.y,
                     rect.w,
                     rect.h,
                     alpha,
                     rgba != nullptr ? std::format("{},{},{},{}", rgba[0], rgba[1], rgba[2], rgba[3]) :
                                       std::string("null"),
                     st[0],
                     st[1],
                     st[2],
                     st[3],
                     (alpha == 255 && rgba == nullptr) ? "texture-only" : "overlay-color"));
         }*/

        // texture quad without alpha
        if (alpha == 255 && (rgba == nullptr)) {
            renderDataT rd{};
            rd.vertex.at(0) = static_cast<float>(rect.x);
            rd.vertex.at(1) = static_cast<float>(rect.y);
            rd.texel.at(0)  = st[0];
            rd.texel.at(1)  = st[1];
            m_renderTextureDatas.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x);
            rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
            rd.texel.at(1)  = st[3];
            m_renderTextureDatas.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
            rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
            rd.texel.at(0)  = st[2];
            m_renderTextureDatas.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
            rd.vertex.at(1) = static_cast<float>(rect.y);
            rd.texel.at(1)  = st[1];
            m_renderTextureDatas.push_back(rd);

            ro.color = false;

            uint32_t const index = m_tIndices.empty() ? 0 : m_tIndices.back() + 1;
            std::array<uint32_t, 6> indices{index, index + 1, index + 2, index, index + 2, index + 3};
            m_tIndices.insert(m_tIndices.end(), indices.begin(), indices.end());
        } else {
            if (rgba != nullptr) {
                renderData2TC rd{};
                rd.vertex.at(0) = static_cast<float>(rect.x);
                rd.vertex.at(1) = static_cast<float>(rect.y);
                rd.texel.at(0)  = st[0];
                rd.texel.at(1)  = st[1];
                rd.texel2.at(0) = 0.0;
                rd.texel2.at(1) = 0.0;
                rd.color.at(0)  = 255;
                rd.color.at(1)  = 255;
                rd.color.at(2)  = 255;
                rd.color.at(3)  = alpha;
                m_renderMultitextureDatas.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x);
                rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
                rd.texel.at(1)  = st[3];
                rd.texel2.at(1) = 1.0;
                m_renderMultitextureDatas.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
                rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
                rd.texel.at(0)  = st[2];
                rd.texel2.at(0) = 1.0;
                m_renderMultitextureDatas.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
                rd.vertex.at(1) = static_cast<float>(rect.y);
                rd.texel.at(1)  = st[1];
                rd.texel2.at(1) = 0.0;
                m_renderMultitextureDatas.push_back(rd);

                ro.color        = true;
                ro.overlay_type = OVERLAY_TYPE_COLOR;
                ro.rgba.at(0)   = rgba[0];
                ro.rgba.at(1)   = rgba[1];
                ro.rgba.at(2)   = rgba[2];
                ro.rgba.at(3)   = rgba[3];

                uint32_t const index = m_tc2Indices.empty() ? 0 : m_tc2Indices.back() + 1;
                std::array<uint32_t, 6> indices{index, index + 1, index + 2, index, index + 2, index + 3};
                m_tc2Indices.insert(m_tc2Indices.end(), indices.begin(), indices.end());
                // texture quad with alpha
            } else {
                renderDataTC rd{};
                rd.vertex.at(0) = static_cast<float>(rect.x);
                rd.vertex.at(1) = static_cast<float>(rect.y);
                rd.texel.at(0)  = st[0];
                rd.texel.at(1)  = st[1];
                rd.color.at(0)  = 255;
                rd.color.at(1)  = 255;
                rd.color.at(2)  = 255;
                rd.color.at(3)  = alpha;
                m_renderTextureColorDatas.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x);
                rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
                rd.texel.at(1)  = st[3];
                m_renderTextureColorDatas.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
                rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
                rd.texel.at(0)  = st[2];
                m_renderTextureColorDatas.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
                rd.vertex.at(1) = static_cast<float>(rect.y);
                rd.texel.at(1)  = st[1];
                m_renderTextureColorDatas.push_back(rd);

                ro.color = true;

                uint32_t const index = m_tcIndices.empty() ? 0 : m_tcIndices.back() + 1;
                std::array<uint32_t, 6> indices{index, index + 1, index + 2, index, index + 2, index + 3};
                m_tcIndices.insert(m_tcIndices.end(), indices.begin(), indices.end());
            }
        }
        m_renderObjects.push_back(ro);
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    }

    void RenderBackendOpenGL::addImageToArray(
        Rect const & rect,
        uint32_t id1,
        float const * st1,
        uint32_t id2,
        float const * st2,
        uint8_t alpha,
        uint8_t const * rgba)
    {
        // The st1/st2 and rgba arguments are fixed-size C arrays supplied by callers;
        // wrapping each access in a span would add noise without improving safety.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        if (rgba != nullptr) {
            renderData2TC rd{};
            rd.vertex.at(0) = static_cast<float>(rect.x);
            rd.vertex.at(1) = static_cast<float>(rect.y);
            rd.texel.at(0)  = st1[0];
            rd.texel.at(1)  = st1[1];
            rd.texel2.at(0) = st2[0];
            rd.texel2.at(1) = st2[1];
            rd.color.at(0)  = 255;
            rd.color.at(1)  = 255;
            rd.color.at(2)  = 255;
            rd.color.at(3)  = alpha;
            m_renderMultitextureDatas.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x);
            rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
            rd.texel.at(1)  = st1[3];
            rd.texel2.at(1) = st2[3];
            m_renderMultitextureDatas.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
            rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
            rd.texel.at(0)  = st1[2];
            rd.texel2.at(0) = st2[2];
            m_renderMultitextureDatas.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
            rd.vertex.at(1) = static_cast<float>(rect.y);
            rd.texel.at(1)  = st1[1];
            rd.texel2.at(1) = st2[1];
            m_renderMultitextureDatas.push_back(rd);

            uint32_t const index = m_tc2Indices.empty() ? 0 : m_tc2Indices.back() + 1;
            std::array<uint32_t, 6> indices{index, index + 1, index + 2, index, index + 2, index + 3};
            m_tc2Indices.insert(m_tc2Indices.end(), indices.begin(), indices.end());

            RenderObject ro(GL_TRIANGLES, 6, id1, id2);
            ro.overlay_type = OVERLAY_TYPE_TEXTURES_AND_FACTOR;
            ro.rgba.at(0)   = rgba[0];
            ro.rgba.at(1)   = rgba[1];
            ro.rgba.at(2)   = rgba[2];
            ro.rgba.at(3)   = rgba[3];
            m_renderObjects.push_back(ro);
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    }

    RenderBackendOpenGL::RenderZObjectTest* RenderBackendOpenGL::getRenderBufferObject(GLuint texture_id)
    {
        for (auto& m_renderZ_object : m_renderZ_objects) {
            if (m_renderZ_object.texture_id == texture_id) {
                if (m_renderZ_object.elements < m_renderZ_object.max_size - 4) {
                    return &m_renderZ_object;
                }
            }
        }
        int32_t const max_quads_per_texbatch = 1000;
        // nothing was found (or we were forced to make new batch), we need to create new one
        RenderZObjectTest obj{};
        if (!m_renderZ_objects.empty()) {
            obj.index = m_renderZ_objects.back().index + m_renderZ_objects.back().max_size;
        } else {
            obj.index = 0;
        }
        obj.texture_id = texture_id;
        obj.elements   = 0;
        obj.max_size   = static_cast<uint32_t>(max_quads_per_texbatch * 4);

        m_renderZ_objects.push_back(obj);
        return &m_renderZ_objects.back();
    }

    void RenderBackendOpenGL::addImageToArrayZ(
        uint32_t id, Rect const & rect, float vertexZ, float const * st, uint8_t alpha, uint8_t const * rgba)
    {
        // The st and rgba arguments are fixed-size C arrays from the renderer
        // interface; direct indexing preserves that calling contract.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        // texture quad without alpha and coloring
        if (alpha == 255 && (rgba == nullptr)) {
            // ToDo: Consider if this is better.
            /*RenderZObjectTest* renderObj = getRenderBufferObject(id);
            uint32_t offset = renderObj->index + renderObj->elements;
            renderObj->elements += 4;

            renderDataZ* rd = &m_renderZ_datas[offset];
            rd->vertex[0] = static_cast<float>(rect.x);
            rd->vertex[1] = static_cast<float>(rect.y);
            rd->vertex[2] = vertexZ;
            rd->texel[0] = st[0];
            rd->texel[1] = st[1];

            ++rd;
            rd->vertex[0] = static_cast<float>(rect.x);
            rd->vertex[1] = static_cast<float>(rect.y+rect.h);
            rd->vertex[2] = vertexZ;
            rd->texel[0] = st[0];
            rd->texel[1] = st[3];

            ++rd;
            rd->vertex[0] = static_cast<float>(rect.x+rect.w);
            rd->vertex[1] = static_cast<float>(rect.y+rect.h);
            rd->vertex[2] = vertexZ;
            rd->texel[0] = st[2];
            rd->texel[1] = st[3];

            ++rd;
            rd->vertex[0] = static_cast<float>(rect.x+rect.w);
            rd->vertex[1] = static_cast<float>(rect.y);
            rd->vertex[2] = vertexZ;
            rd->texel[0] = st[2];
            rd->texel[1] = st[1];*/

            renderDataZ rd{};
            rd.vertex.at(0) = static_cast<float>(rect.x);
            rd.vertex.at(1) = static_cast<float>(rect.y);
            rd.vertex.at(2) = vertexZ;
            rd.texel.at(0)  = st[0];
            rd.texel.at(1)  = st[1];
            m_renderTextureDatasZ.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x);
            rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
            rd.texel.at(1)  = st[3];
            m_renderTextureDatasZ.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
            rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
            rd.texel.at(0)  = st[2];
            m_renderTextureDatasZ.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
            rd.vertex.at(1) = static_cast<float>(rect.y);
            rd.texel.at(1)  = st[1];
            m_renderTextureDatasZ.push_back(rd);

            RenderZObject ro{};
            ro.texture_id = id;
            m_renderTextureObjectsZ.push_back(ro);
        } else {
            // multitexture with color, second texel is used for m_maskOverlay
            if (rgba != nullptr) {
                renderData2TCZ rd{};
                rd.vertex.at(0) = static_cast<float>(rect.x);
                rd.vertex.at(1) = static_cast<float>(rect.y);
                rd.vertex.at(2) = vertexZ;
                rd.texel.at(0)  = st[0];
                rd.texel.at(1)  = st[1];
                rd.texel2.at(0) = 0.0;
                rd.texel2.at(1) = 0.0;
                rd.color.at(0)  = 255;
                rd.color.at(1)  = 255;
                rd.color.at(2)  = 255;
                rd.color.at(3)  = alpha;
                m_renderMultitextureDatasZ.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x);
                rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
                rd.texel.at(1)  = st[3];
                rd.texel2.at(1) = 1.0;
                m_renderMultitextureDatasZ.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
                rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
                rd.texel.at(0)  = st[2];
                rd.texel2.at(0) = 1.0;
                m_renderMultitextureDatasZ.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
                rd.vertex.at(1) = static_cast<float>(rect.y);
                rd.texel.at(1)  = st[1];
                rd.texel2.at(1) = 0.0;
                m_renderMultitextureDatasZ.push_back(rd);

                RenderObject ro(GL_TRIANGLES, 6, id);
                ro.color        = true;
                ro.overlay_type = OVERLAY_TYPE_COLOR;
                ro.rgba.at(0)   = rgba[0];
                ro.rgba.at(1)   = rgba[1];
                ro.rgba.at(2)   = rgba[2];
                ro.rgba.at(3)   = rgba[3];
                m_renderMultitextureObjectsZ.push_back(ro);
                // texture with alpha
            } else {
                renderDataColorZ rd{};
                rd.vertex.at(0) = static_cast<float>(rect.x);
                rd.vertex.at(1) = static_cast<float>(rect.y);
                rd.vertex.at(2) = vertexZ;
                rd.texel.at(0)  = st[0];
                rd.texel.at(1)  = st[1];
                rd.color.at(0)  = 255;
                rd.color.at(1)  = 255;
                rd.color.at(2)  = 255;
                rd.color.at(3)  = alpha;
                m_renderTextureColorDatasZ.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x);
                rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
                rd.texel.at(1)  = st[3];
                m_renderTextureColorDatasZ.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
                rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
                rd.texel.at(0)  = st[2];
                m_renderTextureColorDatasZ.push_back(rd);

                rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
                rd.vertex.at(1) = static_cast<float>(rect.y);
                rd.texel.at(1)  = st[1];
                m_renderTextureColorDatasZ.push_back(rd);

                RenderZObject ro{};
                ro.texture_id = id;
                m_renderTextureColorObjectsZ.push_back(ro);
            }
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    }

    void RenderBackendOpenGL::addImageToArrayZ(
        Rect const & rect,
        float vertexZ,
        uint32_t id1,
        float const * st1,
        uint32_t id2,
        float const * st2,
        uint8_t alpha,
        uint8_t const * rgba)
    {
        // Texture coordinate and color inputs are fixed-size C arrays; indexing them
        // directly matches the established renderer interface.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        if (rgba != nullptr) {
            renderData2TCZ rd{};
            rd.vertex.at(0) = static_cast<float>(rect.x);
            rd.vertex.at(1) = static_cast<float>(rect.y);
            rd.vertex.at(2) = vertexZ;
            rd.texel.at(0)  = st1[0];
            rd.texel.at(1)  = st1[1];
            rd.texel2.at(0) = st2[0];
            rd.texel2.at(1) = st2[1];
            rd.color.at(0)  = 255;
            rd.color.at(1)  = 255;
            rd.color.at(2)  = 255;
            rd.color.at(3)  = alpha;
            m_renderMultitextureDatasZ.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x);
            rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
            rd.texel.at(1)  = st1[3];
            rd.texel2.at(1) = st2[3];
            m_renderMultitextureDatasZ.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
            rd.vertex.at(1) = static_cast<float>(rect.y + rect.h);
            rd.texel.at(0)  = st1[2];
            rd.texel2.at(0) = st2[2];
            m_renderMultitextureDatasZ.push_back(rd);

            rd.vertex.at(0) = static_cast<float>(rect.x + rect.w);
            rd.vertex.at(1) = static_cast<float>(rect.y);
            rd.texel.at(1)  = st1[1];
            rd.texel2.at(1) = st2[1];
            m_renderMultitextureDatasZ.push_back(rd);

            RenderObject ro(GL_TRIANGLES, 6, id1, id2);
            ro.overlay_type = OVERLAY_TYPE_TEXTURES_AND_FACTOR;
            ro.rgba.at(0)   = rgba[0];
            ro.rgba.at(1)   = rgba[1];
            ro.rgba.at(2)   = rgba[2];
            ro.rgba.at(3)   = rgba[3];
            m_renderMultitextureObjectsZ.push_back(ro);
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    }

    void RenderBackendOpenGL::prepareForOverlays()
    {
        glActiveTexture(GL_TEXTURE1);
        glEnable(GL_TEXTURE_2D);

        if (m_maskOverlay == 0) {
            // Constant texture - can be constant across every tilesets
            glGenTextures(1, &m_maskOverlay);

            std::array<uint8_t, 3> dummydata{127, 127, 127};
            glBindTexture(GL_TEXTURE_2D, m_maskOverlay);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, dummydata.data());
        } else {
            glBindTexture(GL_TEXTURE_2D, m_maskOverlay);
        }

        m_state.texture.at(1) = m_maskOverlay;

        // Texture Unit 1
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_INTERPOLATE);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);

        // Arg0
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_TEXTURE0);
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_TEXTURE0);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);

        // The alpha component is taken only from 0th tex unit which is
        // Arg0 in our case, therefore we doesn't need to set operands
        // and sources for the rest of arguments

        // Arg1
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_RGB, GL_CONSTANT);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);

        // Arg2
        // uses alpha part of environmental color as interpolation factor
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC2_RGB, GL_CONSTANT);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND2_RGB, GL_SRC_ALPHA);

        glDisable(GL_TEXTURE_2D);

        // Texture Unit 2
        glClientActiveTexture(GL_TEXTURE2);
        glActiveTexture(GL_TEXTURE2);
        glEnable(GL_TEXTURE_2D);

        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_INTERPOLATE);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);

        // Arg0
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_TEXTURE0);
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_TEXTURE2);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);

        // The alpha component is taken only from 0th tex unit which is
        // Arg0 in our case, therefore we doesn't need to set operands
        // and sources for the rest of arguments

        // Arg1
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_RGB, GL_CONSTANT);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);

        // Arg2
        // uses alpha part of environmental color as interpolation factor
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC2_RGB, GL_CONSTANT);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND2_RGB, GL_SRC_ALPHA);

        glDisable(GL_TEXTURE_2D);

        // Texture Unit 3
        glClientActiveTexture(GL_TEXTURE3);
        glActiveTexture(GL_TEXTURE3);
        glEnable(GL_TEXTURE_2D);

        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_INTERPOLATE);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);

        // Arg0
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_TEXTURE0);
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_TEXTURE3);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);

        // The alpha component is taken only from 3th tex unit which is
        // Arg0 in our case, therefore we doesn't need to set operands
        // and sources for the rest of arguments

        // Arg1
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_RGB, GL_TEXTURE3);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);

        // Arg2
        // uses alpha part of environmental color as interpolation factor
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC2_RGB, GL_CONSTANT);
        glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND2_RGB, GL_SRC_ALPHA);

        // Return to normal sampling mode
        glDisable(GL_TEXTURE_2D);
        glActiveTexture(GL_TEXTURE0);
        m_state.active_tex = 0;
        glClientActiveTexture(GL_TEXTURE0);
        m_state.active_client_tex = 0;

        // For now it's unneecessary - Only needed if we intend to use the next texture unit in different case
        // glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    }

    void RenderBackendOpenGL::captureScreen(std::string const & filename)
    {
        // Pixel rows are walked as raw byte ranges from glReadPixels and the SDL
        // surface; the offsets are computed from dimensions already validated here.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        uint32_t const swidth  = getWidth();
        uint32_t const sheight = getHeight();

        SDL_Surface* surface =
            SDL_CreateSurface(toInt32Dimension(swidth), toInt32Dimension(sheight), SDL_PIXELFORMAT_RGB24);

        if (surface == nullptr) {
            return;
        }

        SDL_LockSurface(surface);
        std::vector<uint8_t> pixels(static_cast<size_t>(swidth) * static_cast<size_t>(sheight) * 3U);
        glReadPixels(0, 0, toGLsizei(swidth), toGLsizei(sheight), GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        auto* imagepixels = static_cast<uint8_t*>(surface->pixels);
        // Copy the "reversed_image" memory to the "image" memory
        for (int32_t y = toInt32Dimension(sheight) - 1; y >= 0; --y) {
            uint8_t const * rowbegin = pixels.data() + (static_cast<size_t>(y) * static_cast<size_t>(swidth) * 3U);
            uint8_t const * rowend   = rowbegin + (static_cast<size_t>(swidth) * 3U);

            std::copy(rowbegin, rowend, imagepixels);

            // Advance a row in the output surface.
            imagepixels += surface->pitch;
        }

        SDL_UnlockSurface(surface);
        Image::saveAsPng(filename, *surface);

        SDL_DestroySurface(surface);
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    }

    void RenderBackendOpenGL::captureScreen(std::string const & filename, uint32_t width, uint32_t height)
    {
        // Row-wise copying uses raw pointers into the source and destination pixel
        // buffers; the loop bounds are derived from the validated surface dimensions.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        uint32_t const swidth  = getWidth();
        uint32_t const sheight = getHeight();
        bool const same_size   = (width == swidth && height == sheight);

        if (width < 1 || height < 1) {
            return;
        }

        if (same_size) {
            captureScreen(filename);
            return;
        }

        // create source surface
        SDL_Surface* src =
            SDL_CreateSurface(toInt32Dimension(swidth), toInt32Dimension(sheight), SDL_PIXELFORMAT_RGBA8888);

        if (src == nullptr) {
            return;
        }

        if (SDL_MUSTLOCK(src)) {
            SDL_LockSurface(src);
        }
        std::vector<uint8_t> pixels(static_cast<size_t>(swidth) * static_cast<size_t>(sheight) * 4U);
        glReadPixels(0, 0, toGLsizei(swidth), toGLsizei(sheight), GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

        auto* imagepixels = static_cast<uint8_t*>(src->pixels);
        // Copy the "reversed_image" memory to the "image" memory
        for (int32_t y = toInt32Dimension(sheight) - 1; y >= 0; --y) {
            uint8_t const * rowbegin = pixels.data() + (static_cast<size_t>(y) * static_cast<size_t>(swidth) * 4U);
            uint8_t const * rowend   = rowbegin + (static_cast<size_t>(swidth) * 4U);

            std::copy(rowbegin, rowend, imagepixels);

            // Advance a row in the output surface.
            imagepixels += src->pitch;
        }

        // create destination surface
        SDL_Surface* dst =
            SDL_CreateSurface(toInt32Dimension(width), toInt32Dimension(height), SDL_PIXELFORMAT_RGBA8888);

        auto* src_pointer          = static_cast<uint32_t*>(src->pixels);
        uint32_t* src_help_pointer = src_pointer;
        auto* dst_pointer          = static_cast<uint32_t*>(dst->pixels);

        int32_t x      = 0;
        int32_t y      = 0;
        int32_t* sx_ca = nullptr;
        int32_t* sy_ca = nullptr;
        auto sx        = static_cast<int32_t>(0xffff * src->w / dst->w);
        auto sy        = static_cast<int32_t>(0xffff * src->h / dst->h);
        int32_t sx_c   = 0;
        int32_t sy_c   = 0;

        // Allocates memory and calculates row wide&height
        std::vector<int32_t> sx_a(static_cast<std::size_t>(dst->w) + 1U);
        sx_ca = sx_a.data();
        for (x = 0; x <= dst->w; x++) {
            *sx_ca = sx_c;
            sx_ca++;
            sx_c &= 0xffff;
            sx_c += sx;
        }

        std::vector<int32_t> sy_a(static_cast<std::size_t>(dst->h) + 1U);
        sy_ca = sy_a.data();
        for (y = 0; y <= dst->h; y++) {
            *sy_ca = sy_c;
            sy_ca++;
            sy_c &= 0xffff;
            sy_c += sy;
        }
        sy_ca = sy_a.data();

        // Transfers the image data

        if (SDL_MUSTLOCK(dst)) {
            SDL_LockSurface(dst);
        }

        for (y = 0; y < dst->h; y++) {
            src_pointer = src_help_pointer;
            sx_ca       = sx_a.data();
            for (x = 0; x < dst->w; x++) {
                *dst_pointer = *src_pointer;
                sx_ca++;
                src_pointer += (*sx_ca >> 16);
                dst_pointer++;
            }
            sy_ca++;
            // The same locked surface buffer is traversed as bytes and as packed 32-bit rows.
            auto* srcBytes =
                reinterpret_cast<uint8_t*>(src_help_pointer); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
            size_t const srcRowOffset = static_cast<size_t>(*sy_ca >> 16) * static_cast<size_t>(src->pitch);
            src_help_pointer          = reinterpret_cast<uint32_t*>(
                srcBytes + srcRowOffset); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
        }

        if (SDL_MUSTLOCK(dst)) {
            SDL_UnlockSurface(dst);
        }
        if (SDL_MUSTLOCK(src)) {
            SDL_UnlockSurface(src);
        }

        Image::saveAsPng(filename, *dst);

        // Free memory
        SDL_DestroySurface(src);
        SDL_DestroySurface(dst);
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    }

    void RenderBackendOpenGL::setClipArea(Rect const & cliparea, bool clear)
    {
        GLint scissorX   = cliparea.x;
        GLint scissorY   = toGLint(getHeight()) - cliparea.y - cliparea.h;
        GLsizei scissorW = toGLsizei(static_cast<uint32_t>(cliparea.w));
        GLsizei scissorH = toGLsizei(static_cast<uint32_t>(cliparea.h));

        // On HiDPI displays, OpenGL viewport/scissor are in drawable pixels,
        // while FIFE layout coordinates remain in logical units.
        if (m_target == m_screen && m_window != nullptr) {
            uint32_t const drawableW = (m_windowObject != nullptr) ?
                                           static_cast<uint32_t>(m_windowObject->getWidthInPixels()) :
                                           static_cast<uint32_t>(m_screen->w);
            uint32_t const drawableH = (m_windowObject != nullptr) ?
                                           static_cast<uint32_t>(m_windowObject->getHeightInPixels()) :
                                           static_cast<uint32_t>(m_screen->h);

            double const logicalW = static_cast<double>(
                std::max(1, (m_windowObject != nullptr) ? m_windowObject->getWidthInPoints() : m_screen->w));
            double const logicalH = static_cast<double>(
                std::max(1, (m_windowObject != nullptr) ? m_windowObject->getHeightInPoints() : m_screen->h));
            double const scaleX = static_cast<double>(drawableW) / logicalW;
            double const scaleY = static_cast<double>(drawableH) / logicalH;

            scissorX = static_cast<GLint>(std::floor(static_cast<double>(cliparea.x) * scaleX));
            scissorY = static_cast<GLint>(std::floor(
                (static_cast<double>(
                    getHeight() - static_cast<uint32_t>(cliparea.y) - static_cast<uint32_t>(cliparea.h))) *
                scaleY));
            scissorW = static_cast<GLsizei>(std::ceil(static_cast<double>(cliparea.w) * scaleX));
            scissorH = static_cast<GLsizei>(std::ceil(static_cast<double>(cliparea.h) * scaleY));
        }

        glScissor(scissorX, scissorY, scissorW, scissorH);
        if (clear) {
            if (m_isbackgroundcolor) {
                auto red   = static_cast<float>(m_backgroundcolor.r / 255.0);
                auto green = static_cast<float>(m_backgroundcolor.g / 255.0);
                auto blue  = static_cast<float>(m_backgroundcolor.b / 255.0);
                glClearColor(red, green, blue, 0.0);
                m_isbackgroundcolor = false;
            }
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        }
    }

    void RenderBackendOpenGL::attachRenderTarget(ImagePtr& img, bool discard)
    {
        // flush down what we batched for the old target
        renderVertexArrays();

        m_img_target     = img;
        m_target_discard = discard;

        // to render on something, we need to make sure its loaded already in gpu memory
        m_img_target->forceLoadInternal();
        m_target = m_img_target->getSurface();

        auto* glimage = dynamic_cast<GLImage*>(m_img_target.get());

        GLuint const targetid = glimage->getTexId();
        uint32_t const w      = m_img_target->getWidth();
        uint32_t const h      = m_img_target->getHeight();

        // quick & dirty hack for attaching compressed texture
        if (glimage->isCompressed()) {
            bindTexture(targetid);
            std::vector<GLubyte> pixels(static_cast<size_t>(w) * static_cast<size_t>(h) * 4U);
            // here we get decompressed pixels
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            glTexImage2D(
                GL_TEXTURE_2D, 0, GL_RGBA8, toGLsizei(w), toGLsizei(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            glimage->setCompressed(false);
        }

        // can we use fbo?
        if (GLEW_EXT_framebuffer_object && m_useframebuffer) {
            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, m_fbo_id);
            glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, targetid, 0);

            // currenty unused, is needed in case the static layers should be rendered with depth buffer (instead of
            // sorting) see LayerCache
            // glBindRenderbuffer(GL_RENDERBUFFER, m_depthbuffer_id);
            // glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, w, h);
            // glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depthbuffer_id);
        }

        glViewport(0, 0, toGLsizei(w), toGLsizei(h));
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        // invert top with bottom
        glOrtho(0, w, 0, h, -100, 100);
        glMatrixMode(GL_MODELVIEW);
        // because of inversion 2 lines above we need to also invert culling faces
        glCullFace(GL_FRONT);

        if (m_target_discard) {
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        } else if (!GLEW_EXT_framebuffer_object || !m_useframebuffer) {
            // if we wanna just add something to render target, we need to first render previous contents
            addImageToArray(
                targetid,
                m_img_target->getArea(),
                dynamic_cast<GLImage*>(m_img_target.get())->getTexCoords(),
                255,
                nullptr);
        }
    }

    void RenderBackendOpenGL::detachRenderTarget()
    {
        assert(m_target != m_screen);

        // flush down what we batched
        renderVertexArrays();

        if (GLEW_EXT_framebuffer_object && m_useframebuffer) {
            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
        } else {
            bindTexture(0, dynamic_cast<GLImage*>(m_img_target.get())->getTexId());
            glCopyTexImage2D(
                GL_TEXTURE_2D,
                0,
                GL_RGBA8,
                0,
                0,
                toGLsizei(m_img_target->getWidth()),
                toGLsizei(m_img_target->getHeight()),
                0);
        }

        m_target           = m_screen;
        uint32_t viewportW = static_cast<uint32_t>(m_screen->w);
        uint32_t viewportH = static_cast<uint32_t>(m_screen->h);
        getDrawableSizeOrFallback(
            m_window, static_cast<uint32_t>(m_screen->w), static_cast<uint32_t>(m_screen->h), viewportW, viewportH);

        glViewport(0, 0, toGLsizei(viewportW), toGLsizei(viewportH));
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0, m_screen->w, m_screen->h, 0, -100, 100);
        glMatrixMode(GL_MODELVIEW);
        glCullFace(GL_BACK);
    }

    void RenderBackendOpenGL::renderGuiGeometry(
        std::vector<GuiVertex> const & vertices,
        std::vector<int> const & indices,
        DoublePoint const & translation,
        ImagePtr texture)
    {

        glPushMatrix();
        glTranslatef(static_cast<GLfloat>(translation.x), static_cast<GLfloat>(translation.y), 0.0F);

        glVertexPointer(2, GL_DOUBLE, sizeof(GuiVertex), &vertices.at(0).position);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(GuiVertex), &vertices.at(0).color);

        GLuint texId = 0;

        auto* glImage = dynamic_cast<GLImage*>(texture.get());
        if (glImage != nullptr) {
            glImage->forceLoadInternal();
            texId = glImage->getTexId();
        }

        if (texId == 0) {
            glDisable(GL_TEXTURE_2D);
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        } else {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, texId);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexCoordPointer(2, GL_DOUBLE, sizeof(GuiVertex), &vertices.at(0).texCoords);
        }

        glDrawElements(GL_TRIANGLES, toGLsizei(indices.size()), GL_UNSIGNED_INT, indices.data());

        glPopMatrix();
    }
} // namespace FIFE
