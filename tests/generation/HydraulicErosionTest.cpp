#include "terrain-generator/generation/HydraulicErosion.h"

#include <gtest/gtest.h>
#include <cmath>
#include <stdexcept>

using namespace terrain;

namespace {

/// Cone-shaped mountain with its peak in the centre.
Eigen::MatrixXd cone(int n, double peak) {
    Eigen::MatrixXd m(n, n);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            m(y, x) = std::max(0.0, peak - 2.0 * std::hypot(x - n / 2.0, y - n / 2.0));
    return m;
}

/// Sum of absolute second differences: grows when channels/gullies appear.
double roughness(const Eigen::MatrixXd& m) {
    double r = 0.0;
    for (int y = 1; y < m.rows() - 1; ++y)
        for (int x = 1; x < m.cols() - 1; ++x)
            r += std::abs(4 * m(y, x) - m(y - 1, x) - m(y + 1, x) - m(y, x - 1) - m(y, x + 1));
    return r;
}

HydraulicParams fewDroplets(int count) {
    HydraulicParams p;
    p.droplets = count;
    return p;
}

} // namespace

TEST(HydraulicErosion, ZeroDropletsIsIdentity) {
    const Eigen::MatrixXd m = cone(32, 60);
    EXPECT_TRUE(hydraulicErosion(m, fewDroplets(0)).isApprox(m));
}

TEST(HydraulicErosion, FlatTerrainIsUnchanged) {
    const Eigen::MatrixXd flat = Eigen::MatrixXd::Constant(32, 32, 10.0);
    EXPECT_TRUE(hydraulicErosion(flat, fewDroplets(2000)).isApprox(flat));
}

TEST(HydraulicErosion, IsDeterministicPerSeed) {
    const Eigen::MatrixXd m = cone(48, 80);
    HydraulicParams a = fewDroplets(3000), b = a;
    b.seed = 99;
    EXPECT_TRUE(hydraulicErosion(m, a).isApprox(hydraulicErosion(m, a)));
    EXPECT_FALSE(hydraulicErosion(m, a).isApprox(hydraulicErosion(m, b)));
}

TEST(HydraulicErosion, CarvesGulliesWithoutCreatingMass) {
    const Eigen::MatrixXd m = cone(64, 100);
    const Eigen::MatrixXd e = hydraulicErosion(m, fewDroplets(20000));
    EXPECT_TRUE(e.allFinite());
    EXPECT_GT(roughness(e), roughness(m) * 1.05);
    EXPECT_LE(e.sum(), m.sum() + 1e-6);
    EXPECT_LE(e.maxCoeff(), m.maxCoeff() + 1e-6);
}

TEST(HydraulicErosion, ReportsProgressUpToOne) {
    double last = -1.0;
    int calls = 0;
    hydraulicErosion(cone(32, 50), fewDroplets(500), [&](double p) {
        EXPECT_GE(p, last);
        last = p;
        ++calls;
    });
    EXPECT_GT(calls, 1);
    EXPECT_DOUBLE_EQ(last, 1.0);
}

TEST(HydraulicErosion, RejectsInvalidInput) {
    HydraulicParams bad;
    bad.heightScale = 0.0;
    EXPECT_THROW(hydraulicErosion(cone(16, 10), bad), std::invalid_argument);
    EXPECT_THROW(hydraulicErosion(Eigen::MatrixXd::Zero(2, 2)), std::invalid_argument);
}

TEST(HydraulicErosion, DropletsStopAtSeaLevel) {
    // Everything is below the stop height, so no droplet may change the map
    const Eigen::MatrixXd m = cone(32, 40);
    HydraulicParams p = fewDroplets(3000);
    p.stopBelow = 1000.0;
    EXPECT_TRUE(hydraulicErosion(m, p).isApprox(m));
}
