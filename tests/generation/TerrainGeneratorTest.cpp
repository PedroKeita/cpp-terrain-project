#include "terrain-generator/generation/TerrainGenerator.h"

#include <cmath>
#include <gtest/gtest.h>

// Poisson reconstruction should recover a smooth surface (up to a constant offset)
TEST(TerrainGenerator, ReconstructsSmoothSurfaceUpToConstant) {
    const int n = 32;
    Eigen::MatrixXd z(n, n), dx(n, n), dy(n, n);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const double u = x * 0.2, v = y * 0.2;
            z(y, x) = 10.0 * std::sin(u) * std::cos(v);
            dx(y, x) = 10.0 * 0.2 * std::cos(u) * std::cos(v);
            dy(y, x) = -10.0 * 0.2 * std::sin(u) * std::sin(v);
        }

    const Eigen::MatrixXd r = TerrainGenerator(dx, dy).generate();
    ASSERT_EQ(r.rows(), n);
    ASSERT_EQ(r.cols(), n);

    const Eigen::MatrixXd zc = z.array() - z.mean();
    const Eigen::MatrixXd rc = r.array() - r.mean();
    const double correlation = (zc.array() * rc.array()).sum() / (zc.norm() * rc.norm());
    EXPECT_GT(correlation, 0.95);
}
