// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "particlerenderer.h"

// Standard C++ library includes
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

// FIFE includes
#include "model/structures/particlemanager.h"
#include "video/image.h"
#include "view/camera.h"

#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_ES2) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
    #include "video/glcore/glcoreimage.h"
    #include "video/glcore/renderbackendgl.h"
#endif

namespace FIFE
{
    bool particleVisible(Rect const & viewport, int32_t x, int32_t y, int32_t size)
    {
        Rect const particleRect(x - (size / 2), y - (size / 2), size, size);
        return particleRect.intersects(viewport);
    }

    ParticleRenderer::ParticleRenderer(RenderBackend* renderbackend, int32_t position) :
        RendererBase(renderbackend, position)
    {
        setEnabled(true);
    }

    ParticleRenderer::ParticleRenderer(ParticleRenderer const & old) : RendererBase(old)
    {
        setEnabled(true);
    }

    std::unique_ptr<RendererBase> ParticleRenderer::clone()
    {
        return std::make_unique<ParticleRenderer>(*this);
    }

    void ParticleRenderer::render(Camera* cam, Layer* layer, RenderList& instances)
    {
        static_cast<void>(instances);
        if (!ParticleManager::exists() || cam == nullptr || layer == nullptr) {
            return;
        }

        ParticleManager const * const manager = ParticleManager::instance();
        Rect const viewport                   = cam->getViewPort();
#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_ES2) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
        RenderBackendGL* const glbackend = dynamic_cast<RenderBackendGL*>(m_renderbackend);
        bool const useParticleBatches    = glbackend != nullptr && glbackend->supportsParticleBatches();
#endif
        for (ParticleEmitter const * emitter : manager->getEmitters()) {
            if (emitter == nullptr || !emitter->isDrawnOn(layer)) {
                continue;
            }
            for (size_t slot = 0U; slot < emitter->getCapacity(); ++slot) {
                ParticleSnapshot const particle = emitter->getParticle(slot);
                if (!particle.alive) {
                    continue;
                }
                ImagePtr const frame = emitter->getFrame(particle.frame);
                if (!frame) {
                    continue;
                }
                ExactModelCoordinate const world = emitter->getParticleWorldPosition(slot);
                ScreenPoint const screen         = cam->toScreenCoordinates(world);
                int32_t const size = std::max<int32_t>(1, static_cast<int32_t>(std::lround(particle.size)));
                if (!particleVisible(viewport, screen.x, screen.y, size)) {
                    continue;
                }
#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_ES2) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
                if (useParticleBatches) {
                    TextureRegion const & region = emitter->getRegion(particle.frame);
                    if (!region.image) {
                        continue;
                    }
                    GLCoreImage const * const atlas = dynamic_cast<GLCoreImage*>(region.image.get());
                    if (atlas != nullptr && atlas->texture() != 0U) {
                        float const glSize   = std::max(0.0F, particle.size);
                        float const halfSize = glSize / 2.0F;
                        std::array<float, 4> const uv{region.u0, region.v0, region.u1, region.v1};
                        glbackend->addParticleQuad(
                            atlas->texture(),
                            static_cast<float>(screen.x) - halfSize,
                            static_cast<float>(screen.y) - halfSize,
                            glSize,
                            uv.data(),
                            static_cast<uint8_t const *>(particle.rgba),
                            0U);
                        continue;
                    }
                }
#endif
                Rect const rect(screen.x - (size / 2), screen.y - (size / 2), size, size);
                frame->render(rect, particle.rgba[3], static_cast<uint8_t const *>(particle.rgba));
            }
        }
#if defined(HAVE_OPENGL_CORE) || defined(HAVE_OPENGL_ES2) || defined(HAVE_OPENGL_43) || defined(HAVE_OPENGLES_31)
        if (useParticleBatches) {
            glbackend->flushParticleBatches();
        }
#endif
    }

    ParticleRenderer* ParticleRenderer::getInstance(IRendererContainer* cnt)
    {
        return dynamic_cast<ParticleRenderer*>(cnt->getRenderer("ParticleRenderer"));
    }
} // namespace FIFE
