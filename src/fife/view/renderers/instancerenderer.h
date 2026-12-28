// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_INSTANCERENDERER_H
#define FIFE_INSTANCERENDERER_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cstdint>
#include <list>
#include <map>
#include <memory>
#include <string>

// 3rd party library includes

// FIFE includes
#include "util/time/timer.h"
#include "video/renderbackend.h"
#include "view/rendererbase.h"

namespace FIFE
{
    class Location;
    class RenderBackend;
    class InstanceDeleteListener;

    class FIFE_API InstanceRenderer : public RendererBase
    {
        public:
            /** constructor.
             * @param renderbackend to use
             * @param position position for this renderer in rendering pipeline
             */
            InstanceRenderer(RenderBackend* renderbackend, int32_t position);

            InstanceRenderer(InstanceRenderer const & old);
            InstanceRenderer& operator=(InstanceRenderer const &) = delete;

            std::unique_ptr<RendererBase> clone() override;

            /** Destructor.
             */
            ~InstanceRenderer() override;
            void render(Camera* cam, Layer* layer, RenderList& instances) override;
            std::string getName() override
            {
                return "InstanceRenderer";
            }

            /** Marks given instance to be outlined with given parameters
             */
            void addOutlined(Instance* instance, int32_t r, int32_t g, int32_t b, int32_t width, int32_t threshold = 1);

            /** Marks given instance to be colored with given parameters
             */
            void addColored(Instance* instance, int32_t r, int32_t g, int32_t b, int32_t a = 128);

            /** Marks given instance to have a transparent area with given parameters
             */
            void addTransparentArea(
                Instance* instance,
                std::list<std::string> const & groups,
                uint32_t w,
                uint32_t h,
                uint8_t trans,
                bool front = true);

            /** Removes instance from outlining list
             */
            void removeOutlined(Instance* instance);

            /** Removes instance from coloring list
             */
            void removeColored(Instance* instance);

            /** Removes instance form area list
             */
            void removeTransparentArea(Instance* instance);

            /** Removes all outlines
             */
            void removeAllOutlines();

            /** Removes all coloring
             */
            void removeAllColored();

            /** Removes all transparent areas
             */
            void removeAllTransparentAreas();

            /** Add groups(Namespaces) into a list. All instances, whose namespace is in the list
             *  will not lighted from the LightRenderer.
             */
            void addIgnoreLight(std::list<std::string> const & groups);

            /** Removes groups(Namespaces) from the list
             */
            void removeIgnoreLight(std::list<std::string> const & groups);

            /** Removes all groups(Namespaces)
             */
            void removeAllIgnoreLight();

            /** Gets instance for interface access
             */
            static InstanceRenderer* getInstance(IRendererContainer* cnt);

            /** Provides access point to the RenderBackend
             */
            RenderBackend* getRenderBackend() const
            {
                return m_renderbackend;
            }

            /** Removes all stuff
             */
            void reset() override;

            /** Sets the interval in seconds (default is 60).
             */
            void setRemoveInterval(uint32_t interval);

            /** Gets the interval in seconds (default is 60).
             */
            uint32_t getRemoveInterval() const;

            /** Add properly old ImagePtr into a check list.
             * If it is still not used after a time(interval) then it is freed.
             */
            void addToCheck(ImagePtr const & image);

            /** Timer callback, tried to remove old effect images
             */
            void check();

            /** Removes instance from all effects.
             * Should only be called by delete listener!
             */
            void removeInstance(Instance* instance);

            /** Returns true if coloring need binding, otherwise false
             */
            bool needColorBinding() const
            {
                return m_need_bind_coloring;
            }

        private:
            bool m_area_layer;
            uint32_t m_interval;
            bool m_timer_enabled;
            std::list<std::string> m_unlit_groups;
            bool m_need_sorting;
            bool m_need_bind_coloring;

            enum InstanceRendererEffect : uint8_t
            {
                NOTHING = 0x00,
                OUTLINE = 0x01,
                COLOR   = 0x02,
                AREA    = 0x04
            };
            using Effect = uint8_t;
            // contains per-instance information for outline drawing
            class FIFE_API OutlineInfo
            {
                public:
                    uint8_t r;
                    uint8_t g;
                    uint8_t b;
                    int32_t width;
                    int32_t threshold;
                    bool dirty;
                    ImagePtr outline;
                    Image* curimg;
                    InstanceRenderer* renderer;
                    explicit OutlineInfo(InstanceRenderer* r);
                    OutlineInfo(OutlineInfo const &)            = default;
                    OutlineInfo& operator=(OutlineInfo const &) = default;
                    ~OutlineInfo();
            };
            // contains per-instance information for overlay drawing
            class FIFE_API ColoringInfo
            {
                public:
                    uint8_t r;
                    uint8_t g;
                    uint8_t b;
                    uint8_t a;
                    bool dirty;
                    ImagePtr overlay;
                    Image* curimg;
                    InstanceRenderer* renderer;
                    explicit ColoringInfo(InstanceRenderer* r);
                    ColoringInfo(ColoringInfo const &)            = default;
                    ColoringInfo& operator=(ColoringInfo const &) = default;
                    ~ColoringInfo();
            };
            class FIFE_API AreaInfo
            {
                public:
                    Instance* instance;
                    std::list<std::string> groups;
                    uint32_t w;
                    uint32_t h;
                    uint8_t trans;
                    bool front;
                    double z;
                    AreaInfo();
                    AreaInfo(AreaInfo const &)            = default;
                    AreaInfo& operator=(AreaInfo const &) = default;
                    ~AreaInfo();
            };
            using InstanceToOutlines_t = std::map<Instance*, OutlineInfo>;
            using InstanceToColoring_t = std::map<Instance*, ColoringInfo>;
            using InstanceToAreas_t    = std::map<Instance*, AreaInfo>;
            InstanceToOutlines_t m_instance_outlines;
            InstanceToColoring_t m_instance_colorings;
            InstanceToAreas_t m_instance_areas;

            // struct to hold the ImagePtr with a timestamp
            struct FIFE_API s_image_entry
            {
                    ImagePtr image;
                    uint64_t timestamp{0};
            };
            using ImagesToCheck_t = std::list<s_image_entry>;
            // old effect images
            ImagesToCheck_t m_check_images;
            // timer
            Timer m_timer;

            // InstanceDeleteListener to automatically remove Instance effect (outline, coloring, ...)
            std::unique_ptr<InstanceDeleteListener> m_delete_listener;
            using InstanceToEffects_t = std::map<Instance*, Effect>;
            InstanceToEffects_t m_assigned_instances;

            void renderOverlay(
                RenderDataType type, RenderItem const * item, uint8_t const * coloringColor, bool recoloring);

            /** Binds new outline (if needed) to the instance's OutlineInfo
             */
            Image* bindOutline(OutlineInfo& info, RenderItem& vc, Camera* cam);
            Image* bindMultiOutline(OutlineInfo& info, RenderItem const & vc, Camera* cam);
            Image* bindColoring(ColoringInfo& info, RenderItem& vc, Camera* cam);

            ImagePtr getMultiColorOverlay(RenderItem const & vc, OverlayColors* colors = nullptr);

            void renderUnsorted(Camera* cam, Layer const * layer, RenderList& instances);
            void renderAlreadySorted(Camera* cam, Layer const * layer, RenderList& instances);

            void removeFromCheck(ImagePtr const & image);
            bool isValidImage(ImagePtr const & image);
    };
} // namespace FIFE

#endif
