#include "terrain-generator/generation/TerrainFilters.h"

#include <gtest/gtest.h>

using namespace terrain;

TEST(Erosion, FlatTerrainStaysFlat) {
    const Eigen::MatrixXd flat = Eigen::MatrixXd::Constant(10, 10, 5.0);
    EXPECT_TRUE(applySoftErosion(flat, 3).isApprox(flat));
    EXPECT_TRUE(adaptiveSmooth(flat, 3).isApprox(flat));
}

TEST(Erosion, LowersIsolatedSpikeAndConservesMass) {
    Eigen::MatrixXd hm = Eigen::MatrixXd::Zero(9, 9);
    hm(4, 4) = 100.0;
    const Eigen::MatrixXd eroded = applySoftErosion(hm, 1);
    EXPECT_LT(eroded(4, 4), 100.0);
    EXPECT_NEAR(eroded.sum(), hm.sum(), 1e-9);
}
