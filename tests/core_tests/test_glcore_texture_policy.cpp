#include <cstdint>
#include <limits>

#include "video/glcore/glcore_bridge.h"
#include "video/glcore/renderbackendgl.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

TEST_CASE("GLCore bridge maps backend settings into policy", "[glcore][texture][policy]")
{
    FIFE::RenderBackendGL backend({0, 0, 0, 255}, FIFE::makeCore33Config(), "bridge");
    backend.init("");
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_TRILINEAR);
    backend.setMipmappingEnabled(true);

    auto full = FIFE::glcoreTextureParams(64, 64, std::numeric_limits<uint32_t>::max());
    CHECK(full.generateMipmaps);
    CHECK(full.maxLevel == 6);
    CHECK(full.minFilter == FIFE::TextureMinFilter::LinearMipmapLinear);
    CHECK(backend.supportsTextureMaxLevel());

    auto capped = FIFE::glcoreTextureParams(64, 64, 2);
    CHECK(capped.generateMipmaps);
    CHECK(capped.maxLevel == 2);
}
