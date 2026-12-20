// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"

namespace
{
    FIFE::SoundClipPtr makePcmClip(FIFE::SoundClipManager& manager, std::string const & name)
    {
        std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0); // 0.1 s mono 16-bit at 44100 Hz
        return manager.loadFromMemory(
            name, pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    }
} // namespace

TEST_CASE("SoundEmitter::release defers destruction to the next update", "[core][audio][emitter][lifetime]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "release-clip");

    auto* emitter = soundmanager.createEmitter();
    REQUIRE(emitter != nullptr);
    emitter->setSoundClip(clip);
    uint32_t const id  = emitter->getId();
    long const before  = clip.use_count();

    emitter->release();
    CHECK(soundmanager.getEmitter(id) == nullptr);
    // The emitter object must outlive the release() call; only the next
    // SoundManager::update() may destroy it.
    CHECK(clip.use_count() == before);

    soundmanager.update();
    CHECK(clip.use_count() == before - 1);
}
