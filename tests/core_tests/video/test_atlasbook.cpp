// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "util/structures/rect.h"
#include "video/atlasbook.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

TEST_CASE("AtlasBlock keeps allocation and content separate", "[atlas][geometry]")
{
    FIFE::AtlasBook book(64, 64, 4, 4);
    auto* block = book.getBlock(8, 8);
    REQUIRE(block != nullptr);
    CHECK(block->left == 0);
    CHECK(block->top == 0);
    CHECK(block->right == 16);
    CHECK(block->bottom == 16);
    CHECK(block->getContentRect() == FIFE::Rect(4, 4, 8, 8));
    CHECK(block->getContentWidth() == 8);
    CHECK(block->getContentHeight() == 8);
}

TEST_CASE("Gutter zero preserves the old packing and field meaning", "[atlas][geometry]")
{
    FIFE::AtlasBook book(64, 64);
    auto* block = book.getBlock(8, 8);
    REQUIRE(block != nullptr);
    CHECK(block->left == 0);
    CHECK(block->top == 0);
    CHECK(block->right == 8);
    CHECK(block->bottom == 8);
    CHECK(block->getContentRect() == FIFE::Rect(0, 0, 8, 8));
}
