// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <string>
#include <vector>

// 3rd party library includes
#include <SDL3_ttf/SDL_ttf.h>

#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "controller/engine.h"
#include "model/metamodel/modelcoords.h"
#include "model/model.h"
#include "model/structures/instance.h"
#include "model/structures/layer.h"
#include "model/structures/map.h"

namespace
{
    class RecordingMapChangeListener : public FIFE::MapChangeListener
    {
        public:
            void onMapChanged(FIFE::Map* /*map*/, std::vector<FIFE::Layer*>& /*changedLayers*/) override
            {
            }
            void onLayerCreate(FIFE::Map* /*map*/, FIFE::Layer* /*layer*/) override
            {
                ++layerCreates;
            }
            void onLayerDelete(FIFE::Map* /*map*/, FIFE::Layer* /*layer*/) override
            {
                ++layerDeletes;
            }

            int layerCreates = 0;
            int layerDeletes = 0;
    };

    class RecordingLayerChangeListener : public FIFE::LayerChangeListener
    {
        public:
            void onLayerChanged(FIFE::Layer* /*layer*/, std::vector<FIFE::Instance*>& /*changedInstances*/) override
            {
                ++layerChanges;
            }
            void onInstanceCreate(FIFE::Layer* /*layer*/, FIFE::Instance* /*instance*/) override
            {
                ++instanceCreates;
            }
            void onInstanceDelete(FIFE::Layer* /*layer*/, FIFE::Instance* /*instance*/) override
            {
                ++instanceDeletes;
            }

            int layerChanges    = 0;
            int instanceCreates = 0;
            int instanceDeletes = 0;
    };

    struct MapFixture
    {
            FIFE::Engine engine;
            FIFE::Map* map = nullptr;

            MapFixture()
            {
                engine.getSettings().setRenderBackend("DUMMY_NULL");
                engine.getSettings().setScreenWidth(640);
                engine.getSettings().setScreenHeight(480);
                engine.init();
                map = engine.getModel()->createMap("listener_map");
            }

            ~MapFixture()
            {
                engine.destroy();
                // Engine::destroy() calls TTF_Quit(); restore global TTF state so
                // subsequent tests in the same binary can still load fonts.
                TTF_Init();
            }

            MapFixture(MapFixture const &)            = delete;
            MapFixture& operator=(MapFixture const &) = delete;
            MapFixture(MapFixture&&)                  = delete;
            MapFixture& operator=(MapFixture&&)       = delete;
    };
} // namespace

TEST_CASE("Map notifies listeners on layer delete", "[model][map][layer]")
{
    MapFixture f;
    RecordingMapChangeListener listener;
    f.map->addChangeListener(&listener);

    FIFE::Layer* layer = f.map->createLayer("ground", f.engine.getModel()->getCellGrid("square"));
    REQUIRE((layer) != (nullptr));
    CHECK((listener.layerCreates) == (1));

    f.map->deleteLayer(layer);

    CHECK((listener.layerDeletes) == (1));
    CHECK((f.map->getLayer("ground")) == (static_cast<FIFE::Layer*>(nullptr)));
}

TEST_CASE("Layer notifies listeners on addInstance and removeInstance", "[model][map][layer]")
{
    MapFixture f;
    FIFE::Layer* source = f.map->createLayer("source", f.engine.getModel()->getCellGrid("square"));
    FIFE::Layer* target = f.map->createLayer("target", f.engine.getModel()->getCellGrid("square"));
    REQUIRE((source) != (nullptr));
    REQUIRE((target) != (nullptr));

    RecordingLayerChangeListener sourceListener;
    RecordingLayerChangeListener targetListener;
    source->addChangeListener(&sourceListener);
    target->addChangeListener(&targetListener);

    FIFE::Object* object     = f.engine.getModel()->createObject("obj", "ns");
    FIFE::Instance* instance = source->createInstance(object, FIFE::ModelCoordinate(1, 2, 0), "inst");
    REQUIRE((instance) != (nullptr));
    CHECK((sourceListener.instanceCreates) == (1));

    // Move ownership: remove from source (no delete) then add to target.
    source->removeInstance(instance);
    CHECK((sourceListener.instanceDeletes) == (1));

    bool const added = target->addInstance(instance, FIFE::ExactModelCoordinate(3.0, 4.0, 0.0));
    CHECK((added));
    CHECK((targetListener.instanceCreates) == (1));

    // Cleanup the moved instance explicitly (it is owned by target now).
    target->deleteInstance(instance);
    CHECK((targetListener.instanceDeletes) == (1));
}
