#include "terrain-generator/sandbox/MaterialSimulation.h"

#include <chrono>
#include <gtest/gtest.h>
#include <thread>

using namespace terrain;
using namespace std::chrono_literals;

namespace {

/// Waits until the simulation publishes a frame newer than `after` (or times out).
std::shared_ptr<const MaterialSimulation::Snapshot> waitForFrame(const MaterialSimulation& sim, std::uint64_t after) {
    for (int i = 0; i < 200; ++i) {
        auto snap = sim.latest();
        if (snap && snap->frame > after) return snap;
        std::this_thread::sleep_for(5ms);
    }
    return sim.latest();
}

} // namespace

TEST(MaterialSimulation, PublishesTheInitialTerrain) {
    MaterialSimulation sim(Eigen::MatrixXd::Constant(16, 16, 2.0));
    const auto snap = sim.latest();
    ASSERT_TRUE(snap);
    EXPECT_DOUBLE_EQ(snap->surface(5, 5), 2.0);
}

TEST(MaterialSimulation, AppliesBrushCommandsEvenWhilePaused) {
    MaterialSimulation sim(Eigen::MatrixXd::Zero(16, 16));
    const std::uint64_t before = sim.latest()->frame;
    sim.addMaterial(Material::Sand, 8, 8, 3.0, 2.0f);
    const auto snap = waitForFrame(sim, before);
    EXPECT_GT(snap->surface(8, 8), 1.9);
    EXPECT_GT(snap->sand(8, 8), 1.9f);
    EXPECT_FALSE(sim.isRunning());
}

TEST(MaterialSimulation, OnlyFlowsWhileRunning) {
    MaterialSimulation sim(Eigen::MatrixXd::Zero(32, 32));
    sim.addMaterial(Material::Water, 16, 16, 2.0, 5.0f);
    auto snap = waitForFrame(sim, sim.latest()->frame);
    std::this_thread::sleep_for(100ms);
    EXPECT_FLOAT_EQ(sim.latest()->water(16, 16), snap->water(16, 16)); // paused: frozen

    sim.setRunning(true);
    std::this_thread::sleep_for(200ms);
    EXPECT_LT(sim.latest()->water(16, 16), snap->water(16, 16)); // running: spreads out
}

TEST(MaterialSimulation, SculptDabsChangeTheRock) {
    MaterialSimulation sim(Eigen::MatrixXd::Zero(16, 16));
    SculptDab dab;
    dab.tool = SculptTool::Raise;
    dab.row = dab.col = 8;
    dab.radius = 3;
    dab.strength = 4;
    const std::uint64_t before = sim.latest()->frame;
    sim.sculpt(dab);
    EXPECT_NEAR(waitForFrame(sim, before)->surface(8, 8), 4.0, 1e-4);
}

TEST(MaterialSimulation, NewTerrainKeepsTheMaterials) {
    MaterialSimulation sim(Eigen::MatrixXd::Zero(16, 16));
    sim.addMaterial(Material::Sand, 8, 8, 3.0, 1.0f);
    sim.setRock(Eigen::MatrixXd::Constant(16, 16, 10.0));
    const auto snap = waitForFrame(sim, waitForFrame(sim, 0)->frame);
    EXPECT_NEAR(snap->surface(8, 8), 11.0, 1e-4);
}

TEST(MaterialSimulation, StopsCleanlyWhileRunning) {
    auto sim = std::make_unique<MaterialSimulation>(Eigen::MatrixXd::Zero(64, 64));
    sim->setRunning(true);
    std::this_thread::sleep_for(50ms);
    sim.reset(); // must join the worker without hanging
    SUCCEED();
}

TEST(MaterialSimulation, ReportsAFailedCommandInsteadOfCrashingAndKeepsGoing) {
    MaterialSimulation sim(Eigen::MatrixXd::Zero(16, 16));
    // A rock layer of the wrong size makes the command throw on the simulation thread
    sim.setRock(Eigen::MatrixXd::Zero(8, 8));
    auto snap = waitForFrame(sim, sim.latest()->frame);
    EXPECT_FALSE(snap->error.empty());

    // The simulation is still alive and accepts the next command
    sim.addMaterial(Material::Sand, 8, 8, 3.0, 2.0f);
    snap = waitForFrame(sim, snap->frame);
    EXPECT_GT(snap->sand(8, 8), 1.9f);
}

TEST(MaterialSimulation, ClearMaterialsEmptiesTheMapButKeepsTheRock) {
    MaterialSimulation sim(Eigen::MatrixXd::Constant(16, 16, 3.0));
    sim.addMaterial(Material::Sand, 8, 8, 3.0, 2.0f);
    auto snap = waitForFrame(sim, sim.latest()->frame);
    ASSERT_GT(snap->sand(8, 8), 1.9f);

    sim.clearMaterials();
    snap = waitForFrame(sim, snap->frame);
    EXPECT_FLOAT_EQ(snap->sand.maxCoeff(), 0.0f);
    EXPECT_DOUBLE_EQ(snap->surface(8, 8), 3.0);
}

TEST(MaterialSimulation, WindSetFromTheUiThreadPushesSteamDownwind) {
    MaterialSimulation sim(Eigen::MatrixXd::Zero(32, 32));
    sim.setWind(Eigen::Vector2f(6.0f, 0.0f)); // towards higher columns
    sim.addMaterial(Material::Steam, 16, 8, 3.0, 1.0f);
    const std::uint64_t start = sim.latest()->frame;
    sim.setRunning(true);
    // Wait for ~12 simulated ticks rather than a fixed time: a slow CI runner just takes longer
    auto snap = sim.latest();
    for (int i = 0; i < 1000 && snap->frame < start + 12; ++i) snap = waitForFrame(sim, snap->frame);
    sim.setRunning(false);
    ASSERT_GE(snap->frame, start + 12);
    // More steam ended up downwind (right of the source) than upwind
    EXPECT_GT(snap->steam.block(0, 9, 32, 8).sum(), snap->steam.block(0, 0, 32, 8).sum());
}

TEST(MaterialSimulation, CountsEveryFailureSoARepeatedErrorIsStillReported) {
    MaterialSimulation sim(Eigen::MatrixXd::Zero(16, 16));
    sim.setRock(Eigen::MatrixXd::Zero(8, 8));
    auto snap = waitForFrame(sim, sim.latest()->frame);
    EXPECT_EQ(snap->failures, 1);

    sim.setRock(Eigen::MatrixXd::Zero(8, 8)); // same message again
    snap = waitForFrame(sim, snap->frame);
    EXPECT_EQ(snap->failures, 2);
}
