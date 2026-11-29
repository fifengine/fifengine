// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <fstream>
#include <iterator>
#include <regex>
#include <string>

#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

#ifndef FIFE_SOURCE_DIR
    #define FIFE_SOURCE_DIR "."
#endif

TEST_CASE("Legacy source uses no non-generated quad or fan primitives", "[glcore][source]")
{
    std::string const path = std::string(FIFE_SOURCE_DIR) + "/src/fife/video/opengl/renderbackendopengl.cpp";
    std::ifstream stream(path);
    REQUIRE(stream.is_open());

    std::string const source((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    std::regex const legacyPrimitives("GL_QUADS|GL_TRIANGLE_FAN|GL_TRIANGLE_STRIP");
    CHECK_FALSE(std::regex_search(source, legacyPrimitives));
}
