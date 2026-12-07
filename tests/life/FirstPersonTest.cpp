#include "terrain-generator/life/FirstPerson.h"

#include <cmath>
#include <gtest/gtest.h>

using namespace terrain;

namespace {

constexpr float kDt = 1.0f / 60.0f;

HeightField flatField(float height, int n = 33) {
    HeightField f;
    f.cols = f.rows = n;
    f.z.assign(static_cast<std::size_t>(n) * n, height);
    return f;
}

void run(Walker& w, const WalkInput& in, float seconds, const HeightField& f, float water) {
    const long steps = std::lround(seconds / kDt); // integer counter: no accumulated rounding error
    for (long i = 0; i < steps; ++i) stepWalker(w, in, kDt, f, water);
}

} // namespace

TEST(HeightField, InterpolatesAndMapsRowZeroToPositiveY) {
    HeightField f = flatField(0.0f, 3);
    for (int x = 0; x < 3; ++x) f.z[x] = 1.0f; // row 0
    EXPECT_FLOAT_EQ(f.at(0.0f, 1.0f), 1.0f);
    EXPECT_FLOAT_EQ(f.at(0.0f, -1.0f), 0.0f);
    EXPECT_FLOAT_EQ(f.at(0.0f, 0.5f), 0.5f);
}

TEST(Walker, SpawnsOnLandNearestTheCentre) {
    HeightField f = flatField(-1.0f, 5);
    f.z[4 * 5 + 4] = 0.5f; // single island in the bottom-right corner
    const Walker w = spawnWalker(f, 0.0f);
    EXPECT_NEAR(w.feet.x(), 1.0f, 1e-5);
    EXPECT_NEAR(w.feet.y(), -1.0f, 1e-5);
    EXPECT_NEAR(w.feet.z(), 0.5f, 1e-5);
}

TEST(Walker, WalksForwardAndFollowsTheGround) {
    const HeightField f = flatField(0.2f);
    Walker w = spawnWalker(f, 0.0f);
    WalkInput in;
    in.forward = 1.0f;
    run(w, in, 1.0f, f, 0.0f);
    EXPECT_NEAR(w.feet.x(), WalkParams{}.walkSpeed, 0.01f);
    EXPECT_NEAR(w.feet.z(), 0.2f, 1e-5);
    EXPECT_TRUE(w.grounded);
}

TEST(Walker, RunningIsFaster) {
    const HeightField f = flatField(0.2f);
    Walker walk = spawnWalker(f, 0.0f), sprint = walk;
    WalkInput in;
    in.forward = 1.0f;
    run(walk, in, 0.5f, f, 0.0f);
    in.run = true;
    run(sprint, in, 0.5f, f, 0.0f);
    EXPECT_GT(sprint.feet.x(), walk.feet.x() * 2.0f);
}

TEST(Walker, JumpRisesThenLands) {
    const HeightField f = flatField(0.2f);
    Walker w = spawnWalker(f, 0.0f);
    WalkInput jump;
    jump.jump = true;
    stepWalker(w, jump, kDt, f, 0.0f);
    run(w, {}, 0.1f, f, 0.0f);
    EXPECT_GT(w.feet.z(), 0.2f + 0.005f);
    EXPECT_FALSE(w.grounded);
    run(w, {}, 2.0f, f, 0.0f);
    EXPECT_NEAR(w.feet.z(), 0.2f, 1e-5);
    EXPECT_TRUE(w.grounded);
}

TEST(Walker, FloatsOnWaterAndSwimsSlower) {
    const HeightField f = flatField(-0.5f);
    Walker w = spawnWalker(f, 0.0f);
    WalkInput in;
    in.forward = 1.0f;
    run(w, in, 1.0f, f, 0.0f);
    EXPECT_TRUE(w.swimming);
    EXPECT_NEAR(w.feet.z(), 0.0f - WalkParams{}.eyeHeight * 0.6f, 1e-4);
    EXPECT_LT(w.feet.x(), WalkParams{}.walkSpeed * 0.6f);
}

TEST(Walker, StaysInsideTheMap) {
    const HeightField f = flatField(0.2f);
    Walker w = spawnWalker(f, 0.0f);
    WalkInput in;
    in.forward = 1.0f;
    in.run = true;
    run(w, in, 20.0f, f, 0.0f);
    EXPECT_LE(w.feet.x(), 1.0f);
}

TEST(Wildlife, AnimalsFleeFromANearbyPlayer) {
    const HeightField f = flatField(0.2f);
    std::vector<DecorInstance> animals(1);
    animals[0].kind = DecorKind::Sheep;
    animals[0].x = 0.05f;
    for (int i = 0; i < 60; ++i) stepWildlife(animals, {0.0f, 0.0f}, kDt, f, 0.0f);
    EXPECT_GT(animals[0].x, 0.08f);
    EXPECT_NEAR(animals[0].z, 0.2f, 1e-5);
}

TEST(Wildlife, DistantAnimalsStayPut) {
    const HeightField f = flatField(0.2f);
    std::vector<DecorInstance> animals(1);
    animals[0].x = 0.8f;
    stepWildlife(animals, {0.0f, 0.0f}, kDt, f, 0.0f);
    EXPECT_FLOAT_EQ(animals[0].x, 0.8f);
}

TEST(Wildlife, AnimalsDoNotRunIntoWater) {
    HeightField f = flatField(0.2f, 21);
    for (int r = 0; r < 21; ++r)
        for (int c = 12; c < 21; ++c) f.z[r * 21 + c] = -0.5f; // sea on the +X side
    std::vector<DecorInstance> animals(1);
    animals[0].x = 0.05f;
    for (int i = 0; i < 300; ++i) stepWildlife(animals, {0.0f, 0.0f}, kDt, f, 0.0f);
    EXPECT_GT(f.at(animals[0].x, animals[0].y), 0.0f);
}

TEST(Flowers, PickingTakesOnlyFlowersInFront) {
    std::vector<DecorInstance> flowers(2);
    flowers[0].x = 0.03f;  // in front (+X)
    flowers[1].x = -0.03f; // behind
    Walker w;
    EXPECT_EQ(pickFlowers(flowers, w), 1);
    ASSERT_EQ(flowers.size(), 1u);
    EXPECT_FLOAT_EQ(flowers[0].x, -0.03f);
}
