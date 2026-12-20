// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <type_traits>

#include "model/structures/particleemitter.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

namespace
{
    template <typename T, typename = void>
    struct has_compute_api : std::false_type
    {
    };

    template <typename T>
    struct has_compute_api<T, std::void_t<decltype(&T::setComputeEnabled)>> : std::true_type
    {
    };
} // namespace

TEST_CASE("ParticleEmitter has no compute API", "[particle]")
{
    CHECK_FALSE(has_compute_api<FIFE::ParticleEmitter>::value);
}

TEST_CASE("CPU pool recycles after 10x capacity", "[particle]")
{
    FIFE::ParticleConfig cfg;
    cfg.emissionRate = 200.0F;
    cfg.lifetimeMin  = 0.05F;
    cfg.lifetimeMax  = 0.05F;
    cfg.maxParticles = 64;
    FIFE::ParticleEmitter emitter(cfg);
    emitter.setSeed(1234);
    for (int i = 0; i < 2000; ++i) {
        emitter.update(1.0F / 120.0F);
    }
    CHECK(emitter.getAliveCount() <= emitter.getCapacity());
    CHECK(emitter.getAliveCount() > 0);
}
