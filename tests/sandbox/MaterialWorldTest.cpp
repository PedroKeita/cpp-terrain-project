#include "terrain-generator/sandbox/MaterialWorld.h"

#include <chrono>
#include <cmath>
#include <gtest/gtest.h>

using namespace terrain;

namespace {

constexpr float kDt = 1.0f / 30.0f;

void run(MaterialWorld& w, float seconds) {
    const long steps = std::lround(seconds / kDt); // integer counter: no accumulated rounding error
    for (long i = 0; i < steps; ++i) w.step(kDt);
}

MaterialWorld flatWorld(int n = 41, double height = 0.0, const MaterialParams& p = {}) {
    return MaterialWorld(Eigen::MatrixXd::Constant(n, n, height), p);
}

MaterialParams noSoak() {
    MaterialParams p;
    p.filmSoak = 0.0f;
    return p;
}

/// Water surface spread (max - min) over cells that hold water.
float waterSurfaceRange(const MaterialWorld& w) {
    float lo = 1e9f, hi = -1e9f;
    for (int r = 0; r < w.rows(); ++r)
        for (int c = 0; c < w.cols(); ++c) {
            if (w.layer(Material::Water)(r, c) < 0.01f) continue;
            const float s = w.surface(r, c);
            lo = std::min(lo, s);
            hi = std::max(hi, s);
        }
    return hi - lo;
}

/// Farthest distance (cells) from the centre where a layer is thicker than eps.
float reach(const MaterialWorld& w, Material m, float eps = 0.01f) {
    const float cr = (w.rows() - 1) / 2.0f, cc = (w.cols() - 1) / 2.0f;
    float best = 0.0f;
    for (int r = 0; r < w.rows(); ++r)
        for (int c = 0; c < w.cols(); ++c)
            if (w.layer(m)(r, c) > eps) best = std::max(best, std::hypot(r - cr, c - cc));
    return best;
}

} // namespace

TEST(MaterialWorld, StartsWithOnlyRock) {
    const MaterialWorld w = flatWorld(9, 3.0);
    EXPECT_FLOAT_EQ(w.surface(4, 4), 3.0f);
    EXPECT_FLOAT_EQ(w.totalMass(Material::Water), 0.0f);
    EXPECT_FLOAT_EQ(w.totalMass(Material::Sand), 0.0f);
}

TEST(MaterialWorld, AddDepositsMaterialOnlyInsideTheBrush) {
    MaterialWorld w = flatWorld();
    w.add(Material::Sand, 20, 20, 4.0, 2.0f);
    EXPECT_NEAR(w.layer(Material::Sand)(20, 20), 2.0f, 1e-5f);
    EXPECT_FLOAT_EQ(w.layer(Material::Sand)(20, 26), 0.0f);
    EXPECT_GT(w.totalMass(Material::Sand), 0.0f);
}

TEST(MaterialWorld, RemoveNeverGoesNegative) {
    MaterialWorld w = flatWorld();
    w.add(Material::Water, 20, 20, 3.0, 1.0f);
    w.add(Material::Water, 20, 20, 3.0, -5.0f);
    EXPECT_GE(w.layer(Material::Water).minCoeff(), 0.0f);
}

TEST(MaterialWorld, RejectsANonPositiveTimeStep) {
    MaterialWorld w = flatWorld(5);
    EXPECT_THROW(w.step(0.0f), std::invalid_argument);
}

TEST(Sand, KeepsItsMassWhileSliding) {
    MaterialWorld w = flatWorld();
    w.add(Material::Sand, 20, 20, 2.0, 12.0f);
    const float before = w.totalMass(Material::Sand);
    run(w, 4.0f);
    EXPECT_NEAR(w.totalMass(Material::Sand), before, before * 1e-4f);
}

TEST(Sand, SettlesIntoAPileNoSteeperThanItsReposeAngle) {
    MaterialWorld w = flatWorld();
    w.add(Material::Sand, 20, 20, 1.5, 15.0f);
    run(w, 8.0f);

    const float limit = w.params().sandRepose * 1.15f; // small tolerance: still creeping
    for (int r = 1; r < w.rows() - 1; ++r)
        for (int c = 1; c < w.cols() - 1; ++c) {
            if (w.layer(Material::Sand)(r, c) < 0.01f) continue;
            EXPECT_LE(w.surface(r, c) - w.surface(r, c + 1), limit) << r << "," << c;
            EXPECT_LE(w.surface(r, c) - w.surface(r + 1, c), limit) << r << "," << c;
        }
    // Still a pile: the middle stays highest, it did not flatten out
    EXPECT_GT(w.surface(20, 20), w.surface(20, 26) + 1.0f);
}

TEST(Water, KeepsItsMassOnAClosedMap) {
    MaterialWorld w = flatWorld(41, 0.0, noSoak());
    w.add(Material::Water, 20, 20, 3.0, 5.0f);
    const float before = w.totalMass(Material::Water);
    run(w, 5.0f);
    EXPECT_NEAR(w.totalMass(Material::Water), before, before * 1e-3f);
}

TEST(Water, ThinFilmsSoakAway) {
    MaterialWorld w = flatWorld();
    w.add(Material::Water, 20, 20, 3.0, 0.005f);
    run(w, 2.0f);
    EXPECT_FLOAT_EQ(w.totalMass(Material::Water), 0.0f);
}

TEST(Water, LevelsOutInABasin) {
    // Bowl: rock rises towards the edges
    Eigen::MatrixXd bowl(41, 41);
    for (int r = 0; r < 41; ++r)
        for (int c = 0; c < 41; ++c) bowl(r, c) = 0.02 * ((r - 20) * (r - 20) + (c - 20) * (c - 20));
    MaterialWorld w(bowl);
    w.add(Material::Water, 15, 25, 3.0, 6.0f);
    run(w, 10.0f);
    EXPECT_LT(waterSurfaceRange(w), 0.05f);
}

TEST(Water, RunsDownhillAndFillsAHole) {
    // Ground slopes gently towards a 5x5 pit in the middle
    Eigen::MatrixXd ground(41, 41);
    for (int r = 0; r < 41; ++r)
        for (int c = 0; c < 41; ++c) ground(r, c) = 5.0 + 0.1 * std::hypot(r - 20.0, c - 20.0);
    ground.block(18, 18, 5, 5).setZero(); // holds far more than we pour
    MaterialWorld w(ground);
    w.add(Material::Water, 20, 8, 2.0, 2.0f); // poured on the slope, beside the pit
    const float total = w.totalMass(Material::Water);
    run(w, 10.0f);

    const float inPit = w.layer(Material::Water).block(18, 18, 5, 5).sum();
    EXPECT_GT(inPit, 0.8f * total);
    MaterialWorld::Grid outside = w.layer(Material::Water);
    outside.block(18, 18, 5, 5).setZero();
    EXPECT_LT(outside.maxCoeff(), 0.02f); // no puddles left on the slope
}

TEST(Lava, FlowsSlowerThanWater) {
    MaterialWorld water = flatWorld(), lava = flatWorld();
    water.add(Material::Water, 20, 20, 2.0, 6.0f);
    lava.add(Material::Lava, 20, 20, 2.0, 6.0f);
    run(water, 1.0f);
    run(lava, 1.0f);
    EXPECT_LT(reach(lava, Material::Lava), reach(water, Material::Water));
}

TEST(Lava, CoolsIntoRockKeepingTheVolume) {
    MaterialWorld w = flatWorld();
    w.add(Material::Lava, 20, 20, 3.0, 3.0f);
    const float lava = w.totalMass(Material::Lava);
    const float rockBefore = w.totalMass(Material::Rock);
    run(w, 60.0f);
    EXPECT_LT(w.totalMass(Material::Lava), 0.05f * lava);
    EXPECT_NEAR(w.totalMass(Material::Rock) + w.totalMass(Material::Lava), rockBefore + lava, lava * 1e-3f);
}

TEST(Lava, MeetingWaterTurnsIntoStoneAndSteam) {
    MaterialWorld alone = flatWorld(), quenched = flatWorld();
    alone.add(Material::Lava, 20, 20, 3.0, 2.0f);
    quenched.add(Material::Lava, 20, 20, 3.0, 2.0f);
    quenched.add(Material::Water, 20, 20, 3.0, 2.0f);
    run(alone, 1.0f);
    run(quenched, 1.0f);

    EXPECT_LT(quenched.totalMass(Material::Lava), 0.5f * alone.totalMass(Material::Lava));
    EXPECT_GT(quenched.steamReleased(), 0.0f);
    EXPECT_GT(quenched.totalMass(Material::Glass), 0.0f); // quenched lava is glass, not rock
}

TEST(MaterialWorld, StepsA384MapFastEnoughForRealTime) {
    MaterialWorld w(Eigen::MatrixXd::Zero(384, 384));
    w.add(Material::Water, 100, 100, 20.0, 5.0f);
    w.add(Material::Sand, 250, 250, 20.0, 10.0f);
    w.add(Material::Lava, 100, 250, 20.0, 5.0f);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 10; ++i) w.step(kDt);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 10;
    RecordProperty("ms_per_step", std::to_string(ms));
#ifdef NDEBUG
    EXPECT_LT(ms, 33.0); // one 30 Hz frame
#endif
}

TEST(MaterialWorld, SetRockKeepsTheOtherLayers) {
    MaterialWorld w = flatWorld(9);
    w.add(Material::Sand, 4, 4, 2.0, 1.0f);
    const float sand = w.totalMass(Material::Sand);
    w.setRock(Eigen::MatrixXd::Constant(9, 9, 3.0));
    EXPECT_FLOAT_EQ(w.layer(Material::Rock)(0, 0), 3.0f);
    EXPECT_FLOAT_EQ(w.totalMass(Material::Sand), sand);
    EXPECT_THROW(w.setRock(Eigen::MatrixXd::Zero(5, 5)), std::invalid_argument);
}

TEST(MaterialWorld, ClearMaterialsLeavesOnlyRock) {
    MaterialWorld w = flatWorld(9);
    w.add(Material::Water, 4, 4, 2.0, 1.0f);
    w.add(Material::Lava, 4, 4, 2.0, 1.0f);
    w.clearMaterials();
    EXPECT_FLOAT_EQ(w.totalMass(Material::Water) + w.totalMass(Material::Lava), 0.0f);
}

TEST(Lava, RunsDownASlope) {
    // Ramp falling 1 unit per cell towards +column, like a mountain flank
    Eigen::MatrixXd ramp(41, 61);
    for (int r = 0; r < 41; ++r)
        for (int c = 0; c < 61; ++c) ramp(r, c) = 60.0 - c;
    MaterialWorld w(ramp);
    w.add(Material::Lava, 20, 10, 4.0, 3.0f);
    run(w, 3.0f);

    // Centre of mass of the lava, liquid or already crusted into new rock, moved down the slope
    double mass = 0.0, column = 0.0;
    for (int r = 0; r < w.rows(); ++r)
        for (int c = 0; c < w.cols(); ++c) {
            const double m = w.layer(Material::Lava)(r, c) + (w.layer(Material::Rock)(r, c) - ramp(r, c));
            mass += m;
            column += m * c;
        }
    ASSERT_GT(mass, 0.0);
    EXPECT_GT(column / mass, 18.0);
}
