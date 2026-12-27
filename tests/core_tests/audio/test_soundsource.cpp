// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <string>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/actionaudio.h"
#include "audio/soundclipmanager.h"
#include "audio/soundsource.h"
#include "controller/engine.h"
#include "model/model.h"
#include "model/structures/instance.h"
#include "model/structures/layer.h"
#include "model/structures/map.h"

namespace
{
    struct SoundSourceFixture
    {
            FIFE::Engine engine;
            FIFE::Map* map     = nullptr;
            FIFE::Layer* layer = nullptr;

            SoundSourceFixture()
            {
                engine.getSettings().setRenderBackend("DUMMY_NULL");
                engine.getSettings().setScreenWidth(640);
                engine.getSettings().setScreenHeight(480);
                engine.init();
                map   = engine.getModel()->createMap("sound_source_map");
                layer = map->createLayer("sound_layer", engine.getModel()->getCellGrid("square"));
                layer->setWalkable(true);
                map->initializeCellCaches();
            }

            ~SoundSourceFixture()
            {
                engine.destroy();
            }

            SoundSourceFixture(SoundSourceFixture const &)            = delete;
            SoundSourceFixture& operator=(SoundSourceFixture const &) = delete;
            SoundSourceFixture(SoundSourceFixture&&)                  = delete;
            SoundSourceFixture& operator=(SoundSourceFixture&&)       = delete;

            FIFE::Instance* addInstance(std::string const & name) const
            {
                auto* object = engine.getModel()->createObject("sound_source_object", "sound_source_namespace");
                return layer->createInstance(object, FIFE::ExactModelCoordinate(1.0, 2.0, 0.0), name);
            }
    };
} // namespace

TEST_CASE("SoundSource forwards ActionAudio to its emitter", "[core][audio][soundsource][dummy]")
{
    SoundSourceFixture const f;
    FIFE::Instance* instance = f.addInstance("speaker");
    REQUIRE(instance != nullptr);

    FIFE::ActionAudio audio;
    audio.setSoundFileName("tests/data/left_right_test.ogg");
    audio.setGroupName("effects");
    audio.setGain(0.5F);
    audio.setMaxGain(0.9F);
    audio.setMinGain(0.1F);
    audio.setReferenceDistance(2.0F);
    audio.setMaxDistance(100.0F);
    audio.setRolloff(0.5F);
    audio.setPitch(1.5F);
    audio.setConeInnerAngle(90.0F);
    audio.setConeOuterAngle(180.0F);
    audio.setConeOuterGain(0.25F);
    audio.setVelocity(FIFE::AudioSpaceCoordinate(1.0, 0.0, 0.0));
    audio.setLooping(true);
    audio.setRelativePositioning(true);
    audio.setDirection(true);

    {
        FIFE::SoundSource source(instance);
        CHECK(source.getActionAudio() == nullptr);

        source.setActionAudio(&audio);
        CHECK(source.getActionAudio() == &audio);

        // Instance changes drive the emitter.
        source.setPosition();
        source.setDirection();

        // Same audio again, non-looping: rewind and play.
        audio.setLooping(false);
        source.setActionAudio(&audio);
        CHECK(source.getActionAudio() == &audio);

        source.setActionAudio(nullptr);
        CHECK(source.getActionAudio() == nullptr);
    }
}
