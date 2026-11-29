// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_PARTICLERENDERER_H
#define FIFE_PARTICLERENDERER_H

#include <memory>
#include <string>

#include "platform.h"
#include "util/structures/rect.h"
#include "view/rendererbase.h"

namespace FIFE
{
    /** Screen-space culling for one particle quad. Exposed for focused tests. */
    FIFE_API bool particleVisible(Rect const & viewport, int32_t x, int32_t y, int32_t size);

    class FIFE_API ParticleRenderer : public RendererBase
    {
        public:
            ParticleRenderer(RenderBackend* renderbackend, int32_t position);
            ParticleRenderer(ParticleRenderer const & old);
            ParticleRenderer& operator=(ParticleRenderer const &) = delete;
            ~ParticleRenderer() override                          = default;

            std::unique_ptr<RendererBase> clone() override;
            void render(Camera* cam, Layer* layer, RenderList& instances) override;
            std::string getName() override
            {
                return "ParticleRenderer";
            }
            static ParticleRenderer* getInstance(IRendererContainer* cnt);
    };
} // namespace FIFE

#endif
