// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_RENDERBACKENDGL_H
#define FIFE_RENDERBACKENDGL_H

#include <memory>
#include <string>
#include <vector>

#include "platform.h"
#include "video/dummy/renderbackenddummy.h"
#include "video/glcore/glcontext.h"
#include "video/glcore/glcore_bridge.h"
#include "video/glcore/glcore_depth.h"
#include "video/glcore/glcorestate.h"
#include "video/glcore/shaderloader.h"

namespace FIFE
{
    /** Identity of one glcore image batch. Depth-mapped quads cannot share a
     * draw with plain quads even when their colour atlas texture matches.
     */
    struct FIFE_API ImageBatchKey
    {
            uint32_t texture{0};
            uint32_t secondTexture{0};
            uint32_t overlayMode{0};
            uint32_t depthTexture{0};

            bool operator==(ImageBatchKey const &) const = default;
    };

    /** Append the 14-float vertices of one image quad:
     * x,y,z,u,v,r,g,b,a,depthU,depthV,offsetNear,offsetFar,hasDepth.
     */
    FIFE_API std::vector<float> makeGlcoreImageQuad(
        Rect const & rec,
        float const * st,
        uint8_t alpha,
        uint8_t const * rgba,
        float z                         = 0.0F,
        GLCoreDepthParams const & depth = {});

    /** Shared shader-based backend shell. Inherits the safe no-op defaults of
     * RenderBackendDummy for primitives that need no special handling yet.
     */
    class FIFE_API RenderBackendGL : public RenderBackendDummy
    {
        public:
            RenderBackendGL(SDL_Color const & colorkey, GLContextConfig config, std::string name);
            ~RenderBackendGL() override;

            std::string const & getName() const override
            {
                return m_name;
            }

            std::string getRenderDescription() const override;

            void init(std::string const & driver) override;
            void createMainScreen(std::string const & title, std::string const & icon) override;
            void endFrame() override;
            void clearBackBuffer() override;
            void setScalingMode(ScalingMode mode) override;
            void setLightingModel(uint32_t lighting) override;
            uint32_t getLightingModel() const override;
            void setLighting(float red, float green, float blue) override;
            void resetLighting() override;
            void resetStencilBuffer(uint8_t buffer) override;
            void changeBlending(int32_t src, int32_t dst) override;

            std::unique_ptr<Image> createImage(IResourceLoader* loader = nullptr) override;
            std::unique_ptr<Image> createImage(std::string const & name, IResourceLoader* loader = nullptr) override;
            std::unique_ptr<Image> createImage(uint8_t const * data, uint32_t width, uint32_t height) override;
            std::unique_ptr<Image> createImage(
                std::string const & name, uint8_t const * data, uint32_t width, uint32_t height) override;
            std::unique_ptr<Image> createImage(SDL_Surface* surface) override;
            std::unique_ptr<Image> createImage(std::string const & name, SDL_Surface* surface) override;

            void renderVertexArrays() override;
            void addImageToArray(
                Rect const & rect,
                uint32_t id1,
                float const * st1,
                uint32_t id2,
                float const * st2,
                uint8_t alpha,
                uint8_t const * rgba) override;
            void addImageToArray(
                uint32_t id, Rect const & rec, float const * st, uint8_t alpha, uint8_t const * rgba) override;
            void addImageToArray(
                uint32_t id, Rect const & rec, float const * st, uint8_t alpha, uint8_t const * rgba, float z);
            void addImageToArray(
                uint32_t id,
                Rect const & rec,
                float const * st,
                uint8_t alpha,
                uint8_t const * rgba,
                float z,
                GLCoreDepthParams const & depth);
            void addImageToArrayOverlay(
                Rect const & rect,
                uint32_t id1,
                float const * st1,
                uint32_t id2,
                float const * st2,
                uint8_t alpha,
                uint8_t const * rgba,
                float z,
                GLCoreDepthParams const & depth);
            void changeRenderInfos(
                RenderDataType type,
                uint16_t elements,
                int32_t src,
                int32_t dst,
                bool light,
                bool stentest,
                uint8_t stenref,
                GLConstants stenop,
                GLConstants stenfunc,
                OverlayType otype = OVERLAY_TYPE_NONE) override;

            void captureScreen(std::string const & filename) override;
            void captureScreen(std::string const & filename, uint32_t width, uint32_t height) override;

            void enableScissorTest() override;
            void disableScissorTest() override;

            bool putPixel(int32_t x, int32_t y, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) override;
            void drawLine(
                Point const & p1, Point const & p2, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) override;
            void drawThickLine(
                Point const & p1, Point const & p2, uint8_t width, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
                override;
            void drawPolyLine(
                std::vector<Point> const & points, uint8_t width, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
                override;
            void drawBezier(
                std::vector<Point> const & points,
                int32_t steps,
                uint8_t width,
                uint8_t r,
                uint8_t g,
                uint8_t b,
                uint8_t a = 255) override;
            void drawTriangle(
                Point const & p1, Point const & p2, Point const & p3, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
                override;
            void fillTriangle(
                Point const & p1, Point const & p2, Point const & p3, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
                override;
            void drawRectangle(
                Point const & p, uint16_t w, uint16_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) override;
            void fillRectangle(
                Point const & p, uint16_t w, uint16_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) override;
            void drawQuad(
                Point const & p1,
                Point const & p2,
                Point const & p3,
                Point const & p4,
                uint8_t r,
                uint8_t g,
                uint8_t b,
                uint8_t a = 255) override;
            void drawVertex(Point const & p, uint8_t size, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) override;
            void drawCircle(
                Point const & p, uint32_t radius, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) override;
            void drawFillCircle(
                Point const & p, uint32_t radius, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) override;
            void drawCircleSegment(
                Point const & p,
                uint32_t radius,
                int32_t sangle,
                int32_t eangle,
                uint8_t r,
                uint8_t g,
                uint8_t b,
                uint8_t a = 255) override;
            void drawFillCircleSegment(
                Point const & p,
                uint32_t radius,
                int32_t sangle,
                int32_t eangle,
                uint8_t r,
                uint8_t g,
                uint8_t b,
                uint8_t a = 255) override;
            void drawLightPrimitive(
                Point const & p,
                uint8_t intensity,
                float radius,
                int32_t subdivisions,
                float xstretch,
                float ystretch,
                uint8_t red,
                uint8_t green,
                uint8_t blue) override;

            uint32_t debugBlendSrc() const
            {
                return m_stateDebugBlendSrc;
            }
            uint32_t debugBlendDst() const
            {
                return m_stateDebugBlendDst;
            }
            bool debugStencilEnabled() const
            {
                return m_stateDebugStencil;
            }
            OverlayType debugOverlayType() const
            {
                return m_overlayType;
            }

            float const * debugProjection() const
            {
                return m_state.projection();
            }

            size_t bufferedPrimitiveVertices() const
            {
                return m_primitiveVertices.size();
            }

            static void prepareForOverlays();

            /** The batched path is only usable with a live context and a
             * linked Sprite program; otherwise callers keep the Image::render()
             * fallback (Task 6).
             */
            bool supportsParticleBatches() const
            {
                return m_shaders != nullptr && m_context.isLoaded() && m_shaders->get(GLCoreProgram::Sprite).isLinked();
            }

            /** Whether the active profile can clamp the mip chain with
             * GL_TEXTURE_MAX_LEVEL (false on ES2).
             */
            bool supportsTextureMaxLevel() const
            {
                return m_context.hasTextureMaxLevel();
            }

            /** Whether the active profile and loaded extensions permit
             * fragment-depth writes (ES2 requires EXT_frag_depth).
             */
            bool supportsPixelDepth() const
            {
                return glcorePixelDepthSupported(m_context.config().profile, m_fragDepthExt);
            }

            void addParticleQuad(
                uint32_t texture,
                float x,
                float y,
                float size,
                float const * uv,
                uint8_t const * rgba,
                uint32_t blendMode);
            void flushParticleBatches();

            void attachRenderTarget(ImagePtr& img, bool discard) override;
            void detachRenderTarget() override;
            void renderGuiGeometry(
                std::vector<GuiVertex> const & vertices,
                std::vector<int> const & indices,
                DoublePoint const & translation,
                ImagePtr texture) override;

        protected:
            void setClipArea(Rect const & cliparea, bool clear) override;

            std::string m_name;
            SDL_Window* m_window{nullptr};
            GLContext m_context;
            GLCoreState m_state;
            std::unique_ptr<ShaderLoader> m_shaders;
            /** Lazily built ParticleSprite program for the instanced path.
             * Owned by the current GL context and reset with it.
             */
            std::unique_ptr<GLCoreShader> m_particleProgram;
            uint32_t m_lightingModel{0};
            RenderDataType m_renderDataType{RENDER_DATA_WITHOUT_Z};
            OverlayType m_overlayType{OVERLAY_TYPE_NONE};
            bool m_lightEnabled{false};
            bool m_fragDepthExt{false};
            bool m_pixelDepthWarned{false};
            uint32_t m_stateDebugBlendSrc{0};
            uint32_t m_stateDebugBlendDst{0};
            bool m_stateDebugStencil{false};
            uint32_t m_fbo{0};
            uint32_t m_fboTexture{0};
            uint32_t m_fboDepth{0};
            ImagePtr m_renderTarget;

            struct PrimitiveVertex
            {
                    float x;
                    float y;
                    float r;
                    float g;
                    float b;
                    float a;
            };
            struct ImageBatch
            {
                    ImageBatchKey key;
                    std::vector<float> vertices;
            };
            std::vector<ImageBatch> m_imageBatches;
            std::vector<PrimitiveVertex> m_primitiveVertices;

            struct ParticleBatch
            {
                    uint32_t texture{0};
                    uint32_t blendMode{0};
                    std::vector<float> vertices;
            };
            std::vector<ParticleBatch> m_particleBatches;

            ImageBatch& imageBatchForKey(ImageBatchKey const & key);

            void addTriangle(PrimitiveVertex const & a, PrimitiveVertex const & b, PrimitiveVertex const & c);
            void addQuad(
                PrimitiveVertex const & a,
                PrimitiveVertex const & b,
                PrimitiveVertex const & c,
                PrimitiveVertex const & d);
            void addTriangle(
                Point const & p1,
                Point const & p2,
                Point const & p3,
                uint8_t r,
                uint8_t g,
                uint8_t b,
                uint8_t a,
                bool filled);
    };

    class FIFE_API RenderBackendGLCore final : public RenderBackendGL
    {
        public:
            explicit RenderBackendGLCore(SDL_Color const & colorkey);
    };

    class FIFE_API RenderBackendGLES2 final : public RenderBackendGL
    {
        public:
            explicit RenderBackendGLES2(SDL_Color const & colorkey);
    };

    class RenderBackendGL43 final : public RenderBackendGL
    {
        public:
            explicit RenderBackendGL43(SDL_Color const & colorkey);
    };

    class RenderBackendGLES31 final : public RenderBackendGL
    {
        public:
            explicit RenderBackendGLES31(SDL_Color const & colorkey);
    };
} // namespace FIFE

#endif
