// What the About dialog shows (US-34.2; srs.fr.34.5), without a window.
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "editor/about.hpp"
#include "engine/core/version.hpp"
#include "engine/physics_box2d/box2d_info.hpp"

TEST(AboutTest, Lines_NameTheVersions) {
    const std::vector<std::string> lines =
        editor::aboutLines(engine::Version{0, 1, 0}, engine::Version{6, 2, 0},
                           engine::physics_box2d::linkedBox2dVersion());
    ASSERT_GE(lines.size(), 5U);
    EXPECT_EQ(lines[0].substr(0, 11), "Aegis 0.1.0");
    EXPECT_EQ(lines[1], "raylib 6.2");
    EXPECT_EQ(lines[2], "Box2D 3.1.1");
    EXPECT_EQ(lines[3].substr(0, 9), "Compiler ");
    EXPECT_EQ(lines[4].substr(0, 3), "OS ");
}
