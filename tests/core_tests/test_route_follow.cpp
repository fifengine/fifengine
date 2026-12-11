// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "model/metamodel/grids/squaregrid.h"
#include "model/structures/layer.h"
#include "model/structures/location.h"
#include "pathfinder/route.h"
#include "pathfinder/routepather/routepather.h"
#include "util/time/timemanager.h"

using FIFE::ExactModelCoordinate;
using FIFE::Layer;
using FIFE::Location;
using FIFE::ModelCoordinate;
using FIFE::Path;
using FIFE::Route;
using FIFE::RoutePather;
using FIFE::SquareGrid;
using FIFE::TimeManager;

namespace
{
    Location makeLocation(Layer* layer, double x, double y)
    {
        Location loc(layer);
        loc.setExactLayerCoordinates(ExactModelCoordinate(x, y, 0));
        return loc;
    }

    struct FollowFixture
    {
            TimeManager tm;
            SquareGrid grid;
            RoutePather pather;
            Layer layer;

            FollowFixture() : layer("test_layer", nullptr, &grid)
            {
                layer.setWalkable(true);
                layer.createCellCache();
            }
    };
} // namespace

TEST_CASE("followRoute never steers the instance backwards", "[route][follow]")
{
    FollowFixture f;
    Location const n0 = makeLocation(&f.layer, 0, 0);
    Location const n1 = makeLocation(&f.layer, 1, 0);
    Location const n2 = makeLocation(&f.layer, 2, 0);

    Route route(n0, n2);
    route.setPath(Path{n0, n1, n2});

    // The sprite is already past n0 and n1 but the route still points at n0.
    Location current = makeLocation(&f.layer, 1.2, 0);
    Location next    = current;

    bool const canFollow = f.pather.followRoute(current, &route, 0.1, next);

    REQUIRE(canFollow);
    REQUIRE(route.getCurrentNode().getLayerCoordinates() == ModelCoordinate(2, 0, 0));
    REQUIRE(next.getExactLayerCoordinates().x > 1.2);

    int32_t const angle = route.getRotation();
    REQUIRE((angle <= 45 || angle >= 315));
}
