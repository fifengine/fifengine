// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <memory>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundclip.h"
#include "audio/soundqueue.h"

namespace
{
    FIFE::SoundClipPtr makeClip()
    {
        return std::make_shared<FIFE::SoundClip>();
    }

    FIFE::QueuedSound popNextChecked(FIFE::SoundQueue& queue)
    {
        auto entry = queue.popNext();
        if (!entry.has_value()) {
            FAIL("SoundQueue::popNext returned no value");
            return {};
        }
        return *entry;
    }
} // namespace

TEST_CASE("SoundQueue pops equal priorities in FIFO order", "[core][audio][queue]")
{
    FIFE::SoundQueue queue;
    auto const first  = queue.push(makeClip(), "speech");
    auto const second = queue.push(makeClip(), "speech");

    REQUIRE(popNextChecked(queue).id == first);
    REQUIRE(popNextChecked(queue).id == second);
    REQUIRE_FALSE(queue.popNext());
}

TEST_CASE("SoundQueue pops the highest priority first", "[core][audio][queue]")
{
    FIFE::SoundQueue queue;
    auto const low  = queue.push(makeClip(), "speech", 0);
    auto const high = queue.push(makeClip(), "speech", 10);
    auto const mid  = queue.push(makeClip(), "speech", 5);

    REQUIRE(popNextChecked(queue).id == high);
    REQUIRE(popNextChecked(queue).id == mid);
    REQUIRE(popNextChecked(queue).id == low);
}

TEST_CASE("SoundQueue cancel removes only the requested id", "[core][audio][queue]")
{
    FIFE::SoundQueue queue;
    auto const first  = queue.push(makeClip(), "speech");
    auto const second = queue.push(makeClip(), "speech");

    REQUIRE(queue.cancel(first));
    REQUIRE_FALSE(queue.cancel(9999));
    REQUIRE(queue.contains(second));
    REQUIRE_FALSE(queue.contains(first));
}

TEST_CASE("SoundQueue honours an explicit id", "[core][audio][queue]")
{
    FIFE::SoundQueue queue;
    auto const id = queue.push(makeClip(), "speech", 0, 42);

    REQUIRE(id == 42U);
    REQUIRE(queue.contains(42U));
}

TEST_CASE("SoundQueue clear removes only the requested group", "[core][audio][queue]")
{
    FIFE::SoundQueue queue;
    queue.push(makeClip(), "speech");
    queue.push(makeClip(), "ui");
    queue.push(makeClip(), "speech");

    REQUIRE(queue.clear("speech") == 2U);
    REQUIRE(queue.size() == 1U);
    REQUIRE(popNextChecked(queue).group == "ui");
}
