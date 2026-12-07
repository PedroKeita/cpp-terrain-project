#include "terrain-generator/sandbox/Wind.h"

#include <gtest/gtest.h>

using namespace terrain;

namespace {

constexpr float kMax = 8.0f;
constexpr float kTol = 1e-5f;

} // namespace

TEST(WindFromDial, ZeroDegreesBlowsTowardsTheViewer) {
    // The dial pointer starts at the bottom: wind towards world -Y
    const WindVector w = windFromDial(0.0, 1.0f, kMax);
    EXPECT_NEAR(w.world.x(), 0.0f, kTol);
    EXPECT_NEAR(w.world.y(), -1.0f, kTol);
}

TEST(WindFromDial, TurnsClockwiseSeenFromAbove) {
    const WindVector w = windFromDial(90.0, 1.0f, kMax);
    EXPECT_NEAR(w.world.x(), -1.0f, kTol);
    EXPECT_NEAR(w.world.y(), 0.0f, kTol);
}

TEST(WindFromDial, GridRowsGrowTowardsMinusY) {
    // World -Y is +rows on the grid; columns follow world X
    const WindVector w = windFromDial(0.0, 1.0f, kMax);
    EXPECT_NEAR(w.grid.x(), 0.0f, kTol);
    EXPECT_NEAR(w.grid.y(), kMax, kTol);
}

TEST(WindFromDial, StrengthScalesTheSpeedButNotTheDirection) {
    const WindVector w = windFromDial(45.0, 0.5f, kMax);
    EXPECT_NEAR(w.grid.norm(), 0.5f * kMax, kTol);
    EXPECT_NEAR(w.world.norm(), 1.0f, kTol);
}

TEST(WindFromDial, CalmWindHasNoSpeed) { EXPECT_FLOAT_EQ(windFromDial(200.0, 0.0f, kMax).grid.norm(), 0.0f); }

TEST(WindFromDial, ClampsStrengthOutsideZeroToOne) {
    EXPECT_NEAR(windFromDial(10.0, 3.0f, kMax).grid.norm(), kMax, kTol);
    EXPECT_FLOAT_EQ(windFromDial(10.0, -1.0f, kMax).grid.norm(), 0.0f);
}
