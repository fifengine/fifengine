// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 FIFE contributors

// Standard C++ library includes
#include <format>
#include <string>

// FIFE includes
#include "controller/engine.h"
#include "model/metamodel/modelcoords.h"
#include "model/model.h"
#include "model/structures/cell.h"
#include "model/structures/cellcache.h"
#include "model/structures/instance.h"
#include "model/structures/layer.h"
#include "model/structures/location.h"
#include "model/structures/map.h"
#include "model/structures/trigger.h"
#include "model/structures/triggercontroller.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha): clang-format groups Catch2 with project headers

namespace
{
    struct EventFixture
    {
            FIFE::Engine engine;
            FIFE::Map* map                = nullptr;
            FIFE::Layer* layer            = nullptr;
            FIFE::TriggerManager* manager = nullptr;
            int objectCounter             = 0;

            EventFixture() : manager(initWorld())
            {
            }

            FIFE::TriggerManager* initWorld()
            {
                engine.getSettings().setRenderBackend("DUMMY_NULL");
                engine.getSettings().setScreenWidth(640);
                engine.getSettings().setScreenHeight(480);
                engine.init();
                map   = engine.getModel()->createMap("event_bridge_map");
                layer = map->createLayer("event_layer", engine.getModel()->getCellGrid("square"));
                layer->setWalkable(true);
                map->initializeCellCaches();
                return map->getTriggerManager();
            }

            ~EventFixture()
            {
                engine.destroy();
            }

            EventFixture(EventFixture const &)            = delete;
            EventFixture& operator=(EventFixture const &) = delete;
            EventFixture(EventFixture&&)                  = delete;
            EventFixture& operator=(EventFixture&&)       = delete;

            FIFE::Instance* addInstance(std::string const & name, FIFE::ModelCoordinate const & position)
            {
                auto* object =
                    engine.getModel()->createObject(std::format("event_obj_{}", objectCounter++), "event_namespace");
                return layer->createInstance(object, position, name);
            }

            static void moveTo(FIFE::Instance* instance, FIFE::Layer* owner, FIFE::ModelCoordinate const & position)
            {
                FIFE::Location location(owner);
                location.setLayerCoordinates(position);
                instance->setLocation(location);
            }
    };
} // namespace

TEST_CASE("typed cell_enter events go through the new state machine", "[triggers][events][dummy]")
{
    EventFixture f;
    auto* cache = f.layer->getCellCache();
    cache->createCell(FIFE::ModelCoordinate(0, 0, 0));
    auto* trigger = f.manager->createTriggerOnCell("typed_cell_enter", cache->getCell(FIFE::ModelCoordinate(0, 0, 0)));
    FIFE::TriggerConditionSpec spec;
    spec.type = FIFE::TriggerConditionType::CELL_ENTER;
    trigger->addConditionSpec(spec);

    auto* actor = f.addInstance("actor", FIFE::ModelCoordinate(5, 5, 0));
    f.engine.pump();
    CHECK(trigger->getFireCount() == 0);

    EventFixture::moveTo(actor, f.layer, FIFE::ModelCoordinate(0, 0, 0));
    f.engine.pump();
    CHECK(trigger->getFireCount() == 1);
    CHECK(f.manager->getEventBatchCount() == 1);
}

TEST_CASE("legacy cell_enter conditions keep their direct-latch behavior", "[triggers][events][dummy]")
{
    EventFixture f;
    auto* cache = f.layer->getCellCache();
    cache->createCell(FIFE::ModelCoordinate(0, 0, 0));
    auto* trigger = f.manager->createTriggerOnCell("legacy_cell_enter", cache->getCell(FIFE::ModelCoordinate(0, 0, 0)));
    trigger->enableForAllInstances();
    trigger->addTriggerCondition(FIFE::CELL_TRIGGER_ENTER);

    auto* actor = f.addInstance("legacy_actor", FIFE::ModelCoordinate(5, 5, 0));
    f.engine.pump();
    CHECK_FALSE(trigger->isTriggered());

    EventFixture::moveTo(actor, f.layer, FIFE::ModelCoordinate(0, 0, 0));
    f.engine.pump();
    CHECK(trigger->isTriggered());
    CHECK(trigger->getFireCount() == 0);
}

TEST_CASE("typed instance change and delete events are recorded", "[triggers][events][dummy]")
{
    EventFixture f;
    auto* actor = f.addInstance("watched", FIFE::ModelCoordinate(2, 2, 0));

    auto* changeTrigger = f.manager->createTriggerOnInstance("typed_instance_change", actor);
    FIFE::TriggerConditionSpec changeSpec;
    changeSpec.type       = FIFE::TriggerConditionType::INSTANCE_CHANGE;
    changeSpec.changeMask = FIFE::ICHANGE_LOC;
    changeTrigger->addConditionSpec(changeSpec);

    auto* deleteTrigger = f.manager->createTriggerOnInstance("typed_instance_delete", actor);
    FIFE::TriggerConditionSpec deleteSpec;
    deleteSpec.type = FIFE::TriggerConditionType::INSTANCE_DELETE;
    deleteTrigger->addConditionSpec(deleteSpec);

    f.engine.pump();
    CHECK(changeTrigger->getFireCount() == 0);
    CHECK(deleteTrigger->getFireCount() == 0);

    EventFixture::moveTo(actor, f.layer, FIFE::ModelCoordinate(7, 7, 0));
    f.engine.pump();
    CHECK(changeTrigger->getFireCount() == 1);

    f.layer->deleteInstance(actor);
    f.engine.pump();
    CHECK(deleteTrigger->getFireCount() == 1);
}
