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
#include "audio/soundclip.h"
#include "audio/soundclipmanager.h"
#include "audio/soundmanager.h"
#include "fixture.h"
#include "util/base/exception.h"

namespace
{
    FIFE::SoundClipPtr makePcmClip(FIFE::SoundClipManager& manager, std::string const & name)
    {
        std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
        return manager.loadFromMemory(
            name, pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    }
} // namespace

TEST_CASE("SoundClipManager tracks created, loaded and removed clips", "[core][audio][clipmanager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager manager;
    REQUIRE(manager.getTotalResources() == 0U);
    REQUIRE(manager.getTotalResourcesCreated() == 0U);
    REQUIRE(manager.getTotalResourcesLoaded() == 0U);

    auto clip = makePcmClip(manager, "mgr-pcm");
    REQUIRE(clip);
    CHECK(manager.getTotalResources() == 1U);
    CHECK(manager.getTotalResourcesLoaded() == 1U);
    CHECK(manager.exists(std::string("mgr-pcm")));
    CHECK(manager.exists(clip->getHandle()));
    CHECK(manager.getResourceHandle("mgr-pcm") == clip->getHandle());
    CHECK(manager.get("mgr-pcm") == clip);
    CHECK(manager.get(clip->getHandle()) == clip);

    manager.free("mgr-pcm");
    CHECK(manager.getTotalResourcesLoaded() == 0U);
    CHECK(manager.getTotalResourcesCreated() == 1U);

    manager.reload("mgr-pcm");
    CHECK(manager.getTotalResourcesLoaded() == 1U);

    manager.remove("mgr-pcm");
    CHECK(manager.getTotalResources() == 0U);
    CHECK_FALSE(manager.exists(std::string("mgr-pcm")));
    CHECK(manager.getResourceHandle("mgr-pcm") == 0U);
    CHECK(manager.get(static_cast<FIFE::ResourceHandle>(123456)) == nullptr);
}

TEST_CASE("SoundClipManager drops a clip whose load failed", "[core][audio][clipmanager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager manager;
    REQUIRE_THROWS_AS(manager.load("missing-audio-file.ogg"), FIFE::NotFound);

    // A failed load must not leave a half-created resource behind.
    CHECK_FALSE(manager.exists(std::string("missing-audio-file.ogg")));
    CHECK(manager.getTotalResources() == 0U);
}

TEST_CASE("SoundClipManager frees and removes unreferenced clips", "[core][audio][clipmanager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager manager;
    auto clip                         = makePcmClip(manager, "mgr-unreferenced");
    FIFE::ResourceHandle const handle = clip->getHandle();

    manager.freeAll();
    REQUIRE(manager.getTotalResourcesLoaded() == 0U);

    clip.reset(); // only the manager's maps keep the clip alive
    manager.loadUnreferenced();
    CHECK(manager.getTotalResourcesLoaded() == 1U);

    manager.freeUnreferenced();
    CHECK(manager.getTotalResourcesLoaded() == 0U);

    manager.removeUnreferenced();
    CHECK(manager.getTotalResources() == 0U);
    CHECK_FALSE(manager.exists(handle));
}
