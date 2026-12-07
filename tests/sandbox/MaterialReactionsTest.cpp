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

/// Flat land above the sea: gets vegetation everywhere.
MaterialWorld meadow(int n = 41, const MaterialParams& p = {}) {
    return MaterialWorld(Eigen::MatrixXd::Constant(n, n, 5.0), p);
}

/// Flat bare ground at sea level: no vegetation, nothing to burn.
MaterialWorld bareGround(int n = 41, const MaterialParams& p = {}) {
    return MaterialWorld(Eigen::MatrixXd::Zero(n, n), p);
}

float temperatureAt(const MaterialWorld& w, int r, int c) { return w.temperature()(r, c); }

} // namespace

// --- Heat ------------------------------------------------------------------------

TEST(Heat, StartsAtAmbientTemperature) {
    const MaterialWorld w = bareGround(9);
    EXPECT_FLOAT_EQ(temperatureAt(w, 4, 4), w.params().ambientTemperature);
}

TEST(Heat, LavaHeatsItsSurroundingsButNotTheWholeMap) {
    MaterialWorld w = bareGround();
    w.add(Material::Lava, 20, 20, 3.0, 2.0f);
    run(w, 2.0f);
    const float ambient = w.params().ambientTemperature;
    EXPECT_GT(w.temperature().maxCoeff(), 0.8f * w.params().lavaTemperature); // lava cells stay hot
    EXPECT_GT(temperatureAt(w, 20, 26), ambient + 100.0f);                    // just outside the lava
    EXPECT_LT(temperatureAt(w, 20, 39), ambient + 20.0f);                     // far away
}

TEST(Heat, FadesBackToAmbientOnceTheSourceIsGone) {
    MaterialWorld w = bareGround();
    w.add(Material::Lava, 20, 20, 3.0, 2.0f);
    run(w, 1.0f);
    w.clearMaterials();
    run(w, 30.0f);
    EXPECT_NEAR(temperatureAt(w, 20, 20), w.params().ambientTemperature, 5.0f);
}

// --- Lava ------------------------------------------------------------------------

TEST(Lava, MeltsTheSandUnderItIntoGlass) {
    MaterialWorld w = bareGround();
    w.add(Material::Sand, 20, 20, 4.0, 1.0f);
    w.add(Material::Lava, 20, 20, 4.0, 2.0f);
    run(w, 4.0f);
    EXPECT_GT(w.totalMass(Material::Glass), 0.0f);
    EXPECT_LT(w.layer(Material::Sand)(20, 20), 0.5f);
}

TEST(Lava, QuenchedByWaterBecomesVolcanicGlassNotRock) {
    MaterialWorld w = bareGround();
    const float rockBefore = w.totalMass(Material::Rock);
    w.add(Material::Lava, 20, 20, 3.0, 1.0f);
    w.add(Material::Water, 20, 20, 3.0, 1.0f);
    run(w, 0.5f);
    EXPECT_GT(w.totalMass(Material::Glass), 0.0f);
    EXPECT_GT(w.steamReleased(), 0.0f);
    EXPECT_LT(w.totalMass(Material::Rock) - rockBefore, w.totalMass(Material::Glass));
}

TEST(Lava, FloodedWithWaterExplodes) {
    MaterialWorld w = bareGround();
    w.add(Material::Lava, 20, 20, 5.0, 3.0f);
    w.add(Material::Water, 20, 20, 5.0, 6.0f);
    run(w, 1.0f);

    EXPECT_GT(w.explosions(), 0);
    // Debris thrown out of the blast lands as ash around it
    EXPECT_GT(w.layer(Material::Ash).block(0, 0, 41, 12).sum() + w.layer(Material::Ash).block(0, 29, 41, 12).sum(),
              0.0f);
}

TEST(Lava, DoesNotExplodeWithJustADrizzle) {
    MaterialWorld w = bareGround();
    w.add(Material::Lava, 20, 20, 5.0, 3.0f);
    w.add(Material::Water, 20, 20, 2.0, 0.05f);
    run(w, 1.0f);
    EXPECT_EQ(w.explosions(), 0);
}

// --- Ice and water ----------------------------------------------------------------

TEST(Ice, NextToLavaMeltsIntoWaterWhileFarIceStays) {
    MaterialWorld w = bareGround(61);
    w.add(Material::Ice, 30, 24, 3.0, 2.0f); // touching the lava
    w.add(Material::Ice, 30, 55, 3.0, 2.0f); // far from it
    w.add(Material::Lava, 30, 30, 3.0, 2.0f);
    run(w, 5.0f);
    EXPECT_LT(w.layer(Material::Ice)(30, 24), 1.0f);
    EXPECT_GT(w.layer(Material::Ice)(30, 55), 1.8f);
    EXPECT_GT(w.steamReleased() + w.totalMass(Material::Water), 0.5f);
}

TEST(Ice, WaterFreezesWhenTheWorldIsBelowZero) {
    MaterialParams cold;
    cold.ambientTemperature = -15.0f;
    MaterialWorld w = bareGround(41, cold);
    w.add(Material::Water, 20, 20, 4.0, 1.0f);
    run(w, 10.0f);
    EXPECT_GT(w.totalMass(Material::Ice), w.totalMass(Material::Water));
}

TEST(Steam, RisesAwayAndDisappears) {
    MaterialWorld w = bareGround();
    w.add(Material::Steam, 20, 20, 4.0, 1.0f);
    run(w, 15.0f);
    EXPECT_LT(w.totalMass(Material::Steam), 0.05f);
}

// --- Vegetation and fire ----------------------------------------------------------

TEST(Vegetation, GrowsOnLowGentleLandOnly) {
    Eigen::MatrixXd ground = Eigen::MatrixXd::Constant(30, 30, 5.0);
    ground.block(0, 0, 10, 30).setConstant(-3.0);                                       // under the sea
    for (int c = 0; c < 30; ++c) ground.block(20, c, 10, 1).setConstant(5.0 + 4.0 * c); // cliff-steep ramp
    const MaterialWorld w(ground);
    EXPECT_FLOAT_EQ(w.layer(Material::Vegetation)(5, 15), 0.0f);
    EXPECT_FLOAT_EQ(w.layer(Material::Vegetation)(15, 15), 1.0f);
    EXPECT_FLOAT_EQ(w.layer(Material::Vegetation)(25, 15), 0.0f);
}

TEST(Fire, LavaSetsTheForestOnFireAndItSpreadsBeyondTheHeat) {
    MaterialWorld w = meadow(61);
    w.add(Material::Lava, 30, 5, 3.0, 2.0f);
    run(w, 20.0f);
    EXPECT_GT(w.totalMass(Material::Ash), 0.0f);
    // Burned far past where lava heat alone reaches
    EXPECT_LT(w.layer(Material::Vegetation)(30, 30), 0.5f);
}

TEST(Fire, IsPutOutByWater) {
    MaterialWorld w = meadow();
    w.add(Material::Fire, 20, 20, 3.0, 1.0f);
    w.add(Material::Water, 20, 20, 6.0, 1.0f);
    run(w, 0.5f);
    EXPECT_FLOAT_EQ(w.layer(Material::Fire)(20, 20), 0.0f);
}

TEST(Fire, BurnsOutOnBareGround) {
    MaterialWorld w = bareGround();
    w.add(Material::Fire, 20, 20, 3.0, 1.0f);
    run(w, 5.0f);
    EXPECT_FLOAT_EQ(w.totalMass(Material::Fire), 0.0f);
}

// --- Powders ------------------------------------------------------------------------

TEST(Ash, SlidesLikeAPowderAndKeepsItsMass) {
    MaterialWorld w = bareGround();
    w.add(Material::Ash, 20, 20, 1.5, 10.0f);
    const float before = w.totalMass(Material::Ash);
    run(w, 5.0f);
    EXPECT_NEAR(w.totalMass(Material::Ash), before, before * 1e-3f);
    EXPECT_LT(w.layer(Material::Ash)(20, 20), 10.0f);
}
