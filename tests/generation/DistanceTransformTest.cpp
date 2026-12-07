#include "terrain-generator/generation/DistanceTransform.h"

#include <cmath>
#include <gtest/gtest.h>
#include <limits>
#include <random>

using terrain::euclideanDistanceTransform;
using terrain::MaskGrid;

namespace {

Eigen::MatrixXd bruteForce(const MaskGrid& f) {
    Eigen::MatrixXd d = Eigen::MatrixXd::Constant(f.rows(), f.cols(), std::numeric_limits<double>::infinity());
    for (int py = 0; py < f.rows(); ++py)
        for (int px = 0; px < f.cols(); ++px) {
            if (!f(py, px)) continue;
            for (int y = 0; y < f.rows(); ++y)
                for (int x = 0; x < f.cols(); ++x)
                    d(y, x) = std::min(d(y, x), std::hypot(double(x - px), double(y - py)));
        }
    return d;
}

} // namespace

TEST(DistanceTransform, SinglePointGivesEuclideanDistance) {
    MaskGrid f = MaskGrid::Constant(5, 7, false);
    f(2, 3) = true;
    const Eigen::MatrixXd d = euclideanDistanceTransform(f);
    EXPECT_DOUBLE_EQ(d(2, 3), 0.0);
    EXPECT_DOUBLE_EQ(d(0, 0), std::hypot(3.0, 2.0));
    EXPECT_DOUBLE_EQ(d(4, 6), std::hypot(3.0, 2.0));
}

TEST(DistanceTransform, NoFeaturesIsInfinite) {
    const MaskGrid f = MaskGrid::Constant(4, 4, false);
    EXPECT_TRUE(std::isinf(euclideanDistanceTransform(f).maxCoeff()));
}

TEST(DistanceTransform, MatchesBruteForceOnRandomMasks) {
    std::mt19937 rng(42); // NOLINT(bugprone-random-generator-seed): fixed seed keeps the test deterministic
    std::bernoulli_distribution ink(0.03);
    for (int trial = 0; trial < 5; ++trial) {
        MaskGrid f(23 + trial, 31 - trial);
        for (int y = 0; y < f.rows(); ++y)
            for (int x = 0; x < f.cols(); ++x) f(y, x) = ink(rng);
        f(0, 0) = true;
        const Eigen::MatrixXd fast = euclideanDistanceTransform(f);
        const Eigen::MatrixXd slow = bruteForce(f);
        EXPECT_LT((fast - slow).cwiseAbs().maxCoeff(), 1e-9) << "trial " << trial;
    }
}
