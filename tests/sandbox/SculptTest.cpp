#include "terrain-generator/sandbox/Sculpt.h"

#include <gtest/gtest.h>
#include <cmath>

using namespace terrain;

namespace {

SculptDab dabAt(SculptTool tool, double row, double col, double radius = 5.0, double strength = 1.0) {
    SculptDab d;
    d.tool = tool;
    d.row = row;
    d.col = col;
    d.radius = radius;
    d.strength = strength;
    return d;
}

HeightField flatField(float height, int n = 33) {
    HeightField f;
    f.cols = f.rows = n;
    f.z.assign(static_cast<std::size_t>(n) * n, height);
    return f;
}

} // namespace

TEST(Sculpt, RaiseLiftsTheCentreMostAndLeavesFarCellsAlone) {
    const Eigen::MatrixXd flat = Eigen::MatrixXd::Zero(21, 21);
    const Eigen::MatrixXd out = applySculptDab(flat, dabAt(SculptTool::Raise, 10, 10, 5.0, 2.0));

    EXPECT_NEAR(out(10, 10), 2.0, 1e-9);
    EXPECT_GT(out(10, 12), 0.0);
    EXPECT_LT(out(10, 12), out(10, 10));
    EXPECT_DOUBLE_EQ(out(10, 16), 0.0);  // outside the radius
    EXPECT_DOUBLE_EQ(out(0, 0), 0.0);
}

TEST(Sculpt, DoesNotModifyTheInput) {
    const Eigen::MatrixXd flat = Eigen::MatrixXd::Zero(9, 9);
    applySculptDab(flat, dabAt(SculptTool::Raise, 4, 4));
    EXPECT_DOUBLE_EQ(flat.cwiseAbs().maxCoeff(), 0.0);
}

TEST(Sculpt, LowerDigsBelowTheSurface) {
    const Eigen::MatrixXd flat = Eigen::MatrixXd::Constant(21, 21, 5.0);
    const Eigen::MatrixXd out = applySculptDab(flat, dabAt(SculptTool::Lower, 10, 10, 5.0, 3.0));
    EXPECT_NEAR(out(10, 10), 2.0, 1e-9);
    EXPECT_DOUBLE_EQ(out(10, 18), 5.0);
}

TEST(Sculpt, SmoothShrinksASpike) {
    Eigen::MatrixXd spike = Eigen::MatrixXd::Zero(21, 21);
    spike(10, 10) = 9.0;
    const Eigen::MatrixXd out = applySculptDab(spike, dabAt(SculptTool::Smooth, 10, 10));
    EXPECT_LT(out(10, 10), 9.0);
    EXPECT_GT(out(10, 11), 0.0);
}

TEST(Sculpt, FlattenPullsTowardsTheTargetHeight) {
    Eigen::MatrixXd ramp(21, 21);
    for (int c = 0; c < 21; ++c) ramp.col(c).setConstant(c);
    SculptDab d = dabAt(SculptTool::Flatten, 10, 10);
    d.target = 10.0;
    const Eigen::MatrixXd out = applySculptDab(ramp, d);
    EXPECT_NEAR(out(10, 10), 10.0, 1e-9);
    EXPECT_LT(std::abs(out(10, 8) - 10.0), std::abs(ramp(10, 8) - 10.0));
    EXPECT_DOUBLE_EQ(out(10, 20), 20.0);
}

TEST(Sculpt, DabNearTheEdgeStaysInsideTheGrid) {
    const Eigen::MatrixXd flat = Eigen::MatrixXd::Zero(10, 10);
    const Eigen::MatrixXd out = applySculptDab(flat, dabAt(SculptTool::Raise, -2, 0, 4.0));
    EXPECT_GT(out(0, 0), 0.0);
    EXPECT_EQ(out.rows(), 10);
}

TEST(Sculpt, RejectsANonPositiveRadius) {
    const Eigen::MatrixXd flat = Eigen::MatrixXd::Zero(5, 5);
    EXPECT_THROW(applySculptDab(flat, dabAt(SculptTool::Raise, 2, 2, 0.0)), std::invalid_argument);
}

TEST(SculptLayer, SurvivesARegenerationAtAnotherResolution) {
    // The offset is resampled to whatever size the base terrain has
    Eigen::MatrixXd offset = Eigen::MatrixXd::Zero(5, 5);
    offset(2, 2) = 4.0;
    const Eigen::MatrixXd base = Eigen::MatrixXd::Constant(9, 9, 1.0);
    const Eigen::MatrixXd out = withSculpt(base, offset);
    EXPECT_NEAR(out(4, 4), 5.0, 1e-9);
    EXPECT_NEAR(out(0, 0), 1.0, 1e-9);
}

TEST(SculptLayer, EmptyOffsetLeavesTheBaseUnchanged) {
    const Eigen::MatrixXd base = Eigen::MatrixXd::Constant(4, 4, 2.0);
    EXPECT_TRUE(withSculpt(base, Eigen::MatrixXd()).isApprox(base));
}

TEST(Raycast, HitsAFlatGroundStraightBelow) {
    const HeightField f = flatField(0.2f);
    const auto hit = raycastHeightField(f, {0.3f, -0.4f, 2.0f}, {0.0f, 0.0f, -1.0f});
    ASSERT_TRUE(hit.has_value());
    EXPECT_NEAR(hit->x(), 0.3f, 1e-3f);
    EXPECT_NEAR(hit->y(), -0.4f, 1e-3f);
    EXPECT_NEAR(hit->z(), 0.2f, 1e-3f);
}

TEST(Raycast, HitsTheFrontOfAWallNotWhatIsBehindIt) {
    HeightField f = flatField(0.0f);
    for (int r = 0; r < f.rows; ++r)
        for (int c = 20; c < f.cols; ++c) f.z[static_cast<std::size_t>(r) * f.cols + c] = 0.5f;
    // Shallow ray towards +X just above the ground meets the wall's face
    const auto hit = raycastHeightField(f, {-0.9f, 0.0f, 0.1f}, Eigen::Vector3f(1.0f, 0.0f, 0.0f));
    ASSERT_TRUE(hit.has_value());
    EXPECT_LT(hit->x(), 0.3f);
    EXPECT_GT(hit->x(), 0.15f);
}

TEST(Raycast, MissesWhenPointingAway) {
    const HeightField f = flatField(0.0f);
    EXPECT_FALSE(raycastHeightField(f, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}).has_value());
    EXPECT_FALSE(raycastHeightField(f, {5.0f, 5.0f, 1.0f}, {1.0f, 0.0f, -0.1f}).has_value());
}

TEST(Raycast, ConvertsWorldPointsToGridCells) {
    const HeightField f = flatField(0.0f, 11);  // half extents 1 -> cell size 0.2
    const Eigen::Vector2d cell = worldToGrid(f, -1.0f, 1.0f);
    EXPECT_NEAR(cell.x(), 0.0, 1e-6);  // column
    EXPECT_NEAR(cell.y(), 0.0, 1e-6);  // row 0 is +Y
    const Eigen::Vector2d centre = worldToGrid(f, 0.0f, 0.0f);
    EXPECT_NEAR(centre.x(), 5.0, 1e-6);
    EXPECT_NEAR(centre.y(), 5.0, 1e-6);
}
