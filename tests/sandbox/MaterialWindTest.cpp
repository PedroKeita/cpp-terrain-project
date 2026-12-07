#include "terrain-generator/sandbox/MaterialWorld.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace terrain;

namespace {

constexpr float kDt = 1.0f / 30.0f;

void run(MaterialWorld& w, float seconds) {
    const long steps = std::lround(seconds / kDt); // integer counter: no accumulated rounding error
    for (long i = 0; i < steps; ++i) w.step(kDt);
}

MaterialWorld meadow(int n = 61) { return MaterialWorld(Eigen::MatrixXd::Constant(n, n, 5.0)); }

/// Burned cells (vegetation mostly gone) on each side of a column.
std::pair<int, int> burnedLeftRight(const MaterialWorld& w, int centreCol) {
    int left = 0, right = 0;
    for (int r = 0; r < w.rows(); ++r)
        for (int c = 0; c < w.cols(); ++c)
            if (w.layer(Material::Vegetation)(r, c) < 0.5f) (c < centreCol ? left : right) += c != centreCol;
    return {left, right};
}

double centroidColumn(const MaterialWorld::Grid& g) {
    double mass = 0.0, col = 0.0;
    for (int r = 0; r < g.rows(); ++r)
        for (int c = 0; c < g.cols(); ++c) {
            mass += g(r, c);
            col += g(r, c) * c;
        }
    return mass > 0.0 ? col / mass : 0.0;
}

} // namespace

TEST(Wind, StartsCalm) {
    const MaterialWorld w = meadow(9);
    EXPECT_FLOAT_EQ(w.wind().norm(), 0.0f);
}

TEST(Wind, WithoutItAFireSpreadsAboutEvenly) {
    MaterialWorld w = meadow();
    w.add(Material::Fire, 30, 30, 3.0, 1.0f);
    run(w, 8.0f);
    const auto [left, right] = burnedLeftRight(w, 30);
    EXPECT_GT(left, 0);
    EXPECT_NEAR(static_cast<double>(right) / left, 1.0, 0.35);
}

TEST(Wind, PushesAFireDownwind) {
    MaterialWorld w = meadow();
    w.setWind({6.0f, 0.0f}); // towards +column
    w.add(Material::Fire, 30, 30, 3.0, 1.0f);
    run(w, 8.0f);
    const auto [left, right] = burnedLeftRight(w, 30);
    EXPECT_GT(right, 2 * left);
}

TEST(Wind, CarriesSteamAway) {
    MaterialWorld w(Eigen::MatrixXd::Zero(41, 41));
    w.setWind({-5.0f, 0.0f});
    w.add(Material::Steam, 20, 20, 3.0, 1.0f);
    run(w, 1.5f);
    EXPECT_LT(centroidColumn(w.layer(Material::Steam)), 17.0);
}

TEST(Regrowth, PlantsComeBackAfterAFireFasterNearWater) {
    Eigen::MatrixXd ground = Eigen::MatrixXd::Constant(41, 41, 5.0);
    ground.block(17, 34, 7, 5).setConstant(3.0); // a small pit for a pond
    MaterialWorld w(ground);
    w.add(Material::Vegetation, 20, 10, 6.0, -1.0f); // burned patch, dry
    w.add(Material::Vegetation, 20, 30, 6.0, -1.0f); // burned patch...
    w.add(Material::Water, 20, 36, 2.5, 1.5f);       // ...beside the pond
    run(w, 30.0f);
    const float dry = w.layer(Material::Vegetation)(20, 10);
    const float wet = w.layer(Material::Vegetation)(20, 30);
    EXPECT_GT(wet, 0.3f);
    EXPECT_GT(wet, dry + 0.1f);
}

TEST(Regrowth, NothingGrowsUnderwaterOrWhileBurning) {
    MaterialWorld w = meadow(41);
    w.add(Material::Vegetation, 20, 20, 8.0, -1.0f);
    w.add(Material::Water, 20, 20, 4.0, 3.0f);
    run(w, 20.0f);
    EXPECT_LT(w.layer(Material::Vegetation)(20, 20), 0.05f);
}

TEST(Roots, CrackBareRockAtTheEdgeOfTheForest) {
    // Flat meadow at the foot of a steep rock wall
    Eigen::MatrixXd ground = Eigen::MatrixXd::Constant(30, 30, 5.0);
    for (int r = 0; r < 30; ++r)
        for (int c = 15; c < 30; ++c) ground(r, c) = 5.0 + 3.0 * (c - 14);
    MaterialWorld w(ground);
    const float rockBefore = w.totalMass(Material::Rock);
    run(w, 30.0f);
    EXPECT_GT(w.totalMass(Material::Sand), 0.0f);
    EXPECT_NEAR(w.totalMass(Material::Rock) + w.totalMass(Material::Sand), rockBefore, 1e-2f * rockBefore);
}
