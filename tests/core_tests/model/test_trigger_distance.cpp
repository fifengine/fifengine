// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 FIFE contributors

// Standard C++ library includes
#include <format>
#include <string>

// FIFE includes
#include "controller/engine.h"
#include "model/metamodel/modelcoords.h"
#include "model/model.h"
#include "model/structures/instance.h"
#include "model/structures/layer.h"
#include "model/structures/location.h"
#include "model/structures/map.h"
#include "model/structures/trigger.h"
#include "model/structures/triggercontroller.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha): clang-format groups Catch2 with project headers

namespace
{
    struct DistanceFixture
    {
            FIFE::Engine engine;
            FIFE::Map* map                = nullptr;
            FIFE::Layer* layer            = nullptr;
            FIFE::TriggerManager* manager = nullptr;

            DistanceFixture() : manager(initWorld())
            {
            }

            FIFE::TriggerManager* initWorld()
            {
                engine.getSettings().setRenderBackend("DUMMY_NULL");
                engine.getSettings().setScreenWidth(640);
                engine.getSettings().setScreenHeight(480);
                engine.init();
                map   = engine.getModel()->createMap("distance_manager_map");
                layer = map->createLayer("distance_layer", engine.getModel()->getCellGrid("square"));
                layer->setWalkable(true);
                map->initializeCellCaches();
                return map->getTriggerManager();
            }

            ~DistanceFixture()
            {
                engine.destroy();
            }

            DistanceFixture(DistanceFixture const &)            = delete;
            DistanceFixture& operator=(DistanceFixture const &) = delete;
            DistanceFixture(DistanceFixture&&)                  = delete;
            DistanceFixture& operator=(DistanceFixture&&)       = delete;

            FIFE::Instance* addInstance(std::string const & name, double x) const
            {
                static int objectCounter = 0;
                auto* object             = engine.getModel()->createObject(
                    std::format("distance_object_{}", objectCounter++), "distance_namespace");
                return layer->createInstance(object, FIFE::ExactModelCoordinate(x, 0, 0), name);
            }

            static void moveTo(FIFE::Instance* instance, FIFE::Layer* owner, double x)
            {
                FIFE::Location location(owner);
                location.setExactLayerCoordinates(FIFE::ExactModelCoordinate(x, 0, 0));
                instance->setLocation(location);
            }
    };
} // namespace

TEST_CASE("DISTANCE narrow phase is cached until a watched instance moves", "[triggers][distance][dummy]")
{
    DistanceFixture f;
    auto* player  = f.addInstance("player", 0.0);
    auto* guard   = f.addInstance("guard", 5.0);
    auto* trigger = f.manager->createTrigger("near_guard");
    trigger->addDistanceCondition(player, guard, 2.0);

    f.engine.pump();
    auto const initial = f.manager->getDistanceEvaluationCount();
    REQUIRE(initial >= 1);
    CHECK_FALSE(trigger->isTriggered());

    f.engine.pump();
    f.engine.pump();
    CHECK(f.manager->getDistanceEvaluationCount() == initial);

    DistanceFixture::moveTo(player, f.layer, 4.0);
    f.engine.pump();
    CHECK(f.manager->getDistanceEvaluationCount() == initial + 1);
    CHECK(trigger->isTriggered());
}

TEST_CASE("moving one target only invalidates its own distance watch", "[triggers][distance][dummy]")
{
    DistanceFixture f;
    auto* playerA = f.addInstance("player_a", 0.0);
    auto* guardA  = f.addInstance("guard_a", 5.0);
    auto* playerB = f.addInstance("player_b", 0.0);
    auto* guardB  = f.addInstance("guard_b", 5.0);

    auto* triggerA = f.manager->createTrigger("near_guard_a");
    triggerA->addDistanceCondition(playerA, guardA, 2.0);
    auto* triggerB = f.manager->createTrigger("near_guard_b");
    triggerB->addDistanceCondition(playerB, guardB, 2.0);

    f.engine.pump();
    auto const initial = f.manager->getDistanceEvaluationCount();
    REQUIRE(initial >= 2);

    DistanceFixture::moveTo(guardA, f.layer, 1.0);
    f.engine.pump();
    CHECK(f.manager->getDistanceEvaluationCount() == initial + 1);
    CHECK(triggerA->isTriggered());
    CHECK_FALSE(triggerB->isTriggered());
}

TEST_CASE("distance cache stays correct for direct update() without an engine pump", "[triggers][distance][dummy]")
{
    DistanceFixture f;
    auto* player  = f.addInstance("player", 0.0);
    auto* guard   = f.addInstance("guard", 5.0);
    auto* trigger = f.manager->createTrigger("near_guard");
    trigger->addDistanceCondition(player, guard, 2.0);

    f.manager->update();
    auto const initial = f.manager->getDistanceEvaluationCount();
    REQUIRE(initial >= 1);

    DistanceFixture::moveTo(player, f.layer, 4.0);
    f.manager->update();
    CHECK(f.manager->getDistanceEvaluationCount() == initial + 1);
    CHECK(trigger->isTriggered());
}

TEST_CASE("distance watches survive target deletion and re-creation by name", "[triggers][distance][dummy]")
{
    DistanceFixture f;
    auto* player  = f.addInstance("player", 0.0);
    auto* guard   = f.addInstance("guard", 5.0);
    auto* trigger = f.manager->createTrigger("near_guard");
    trigger->addDistanceCondition(player, guard, 2.0);

    f.engine.pump();
    auto const initial = f.manager->getDistanceEvaluationCount();
    REQUIRE(initial >= 1);

    f.layer->deleteInstance(guard);
    auto const * replacement = f.addInstance("guard", 1.0);
    f.engine.pump();
    CHECK(f.manager->getDistanceEvaluationCount() >= initial + 1);
    CHECK(trigger->isTriggered());
    CHECK(replacement != nullptr);
}

TEST_CASE("point distance conditions are cached and invalidated by subject movement", "[triggers][distance][dummy]")
{
    DistanceFixture f;
    auto* player  = f.addInstance("player", 0.0);
    auto* trigger = f.manager->createTrigger("near_point");
    trigger->setFirePolicy(FIFE::TriggerFirePolicy::REPEAT);
    trigger->addDistanceToPointCondition(player, f.layer, FIFE::ExactModelCoordinate(1.0, 0.0, 0.0), 2.0);

    f.engine.pump();
    auto const initial = f.manager->getDistanceEvaluationCount();
    REQUIRE(initial >= 1);
    CHECK(trigger->isTriggered());

    DistanceFixture::moveTo(player, f.layer, 8.0);
    f.engine.pump();
    CHECK(f.manager->getDistanceEvaluationCount() == initial + 1);
    CHECK(trigger->getFireCount() == 1);
}

TEST_CASE("spatial discovery avoids evaluating distant watches when a subject moves", "[triggers][distance][dummy]")
{
    DistanceFixture f;
    auto* player = f.addInstance("player", 0.0);
    auto* near   = f.addInstance("near_target", 3.0);

    auto* nearTrigger = f.manager->createTrigger("near");
    nearTrigger->addDistanceCondition(player, near, 2.0);

    for (int i = 0; i < 8; ++i) {
        auto* far     = f.addInstance(std::format("far_target_{}", i), 50.0 + i);
        auto* trigger = f.manager->createTrigger(std::format("far_{}", i));
        trigger->addDistanceCondition(player, far, 2.0);
    }

    f.engine.pump();
    auto const initial = f.manager->getDistanceEvaluationCount();
    REQUIRE(initial == 9);

    DistanceFixture::moveTo(player, f.layer, 1.5);
    f.engine.pump();
    // Only the nearby watch is discovered by the spatial query; the eight
    // distant watches keep their cached "outside" result without recomputing.
    CHECK(f.manager->getDistanceEvaluationCount() == initial + 1);
    CHECK(nearTrigger->isTriggered());
}

TEST_CASE("importing runtime state forces a fresh distance evaluation", "[triggers][distance][dummy]")
{
    DistanceFixture f;
    auto* player  = f.addInstance("player", 0.0);
    auto* guard   = f.addInstance("guard", 5.0);
    auto* trigger = f.manager->createTrigger("near_guard");
    trigger->addDistanceCondition(player, guard, 2.0);

    f.engine.pump();
    auto const initial = f.manager->getDistanceEvaluationCount();
    REQUIRE(initial >= 1);

    f.manager->importRuntimeState(f.manager->exportRuntimeState());
    f.engine.pump();
    CHECK(f.manager->getDistanceEvaluationCount() == initial + 1);
}
