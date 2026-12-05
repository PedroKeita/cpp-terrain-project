/**
 * @file TerrainFilters.cpp
 * @brief Heightmap smoothing and soft erosion filters.
 */

#include "../../include/terrain-generator/TerrainFilters.h"

#include <algorithm>
#include <cmath>

namespace terrain {
namespace {

constexpr double kSmoothSlopeScale = 30.0;
constexpr double kErosionThreshold = 10.0;
constexpr double kErosionRate = 0.05;
constexpr double kErosionLowMargin = 1.0;

} // namespace

Eigen::MatrixXd adaptiveSmooth(const Eigen::MatrixXd& heightmap, int iterations) {
    Eigen::MatrixXd current = heightmap;
    for (int iter = 0; iter < iterations; ++iter) {
        Eigen::MatrixXd next = current;
        for (int y = 1; y < current.rows() - 1; ++y) {
            for (int x = 1; x < current.cols() - 1; ++x) {
                const double c = current(y, x);
                const double n[4] = {current(y - 1, x), current(y + 1, x),
                                     current(y, x - 1), current(y, x + 1)};
                const double avg = (n[0] + n[1] + n[2] + n[3]) / 4.0;
                double slope = 0.0;
                for (double v : n) slope += std::abs(c - v);
                const double k = std::min(1.0, (slope / 4.0) / kSmoothSlopeScale);
                next(y, x) = c * (1.0 - k) + avg * k;
            }
        }
        current = next;
    }
    return current;
}

Eigen::MatrixXd applySoftErosion(const Eigen::MatrixXd& heightmap, int iterations) {
    Eigen::MatrixXd current = heightmap;
    for (int iter = 0; iter < iterations; ++iter) {
        Eigen::MatrixXd next = current;
        for (int y = 1; y < current.rows() - 1; ++y) {
            for (int x = 1; x < current.cols() - 1; ++x) {
                const double c = current(y, x);
                double lowest = c;
                int lowCount = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        if (dx == 0 && dy == 0) continue;
                        const double nb = current(y + dy, x + dx);
                        lowest = std::min(lowest, nb);
                        if (nb < c - kErosionLowMargin) ++lowCount;
                    }
                if (c - lowest <= kErosionThreshold) continue;
                const double transfer = (c - lowest) * kErosionRate;
                next(y, x) -= transfer;
                if (lowCount == 0) continue;
                const double share = transfer / lowCount;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        if (dx == 0 && dy == 0) continue;
                        if (current(y + dy, x + dx) < c - kErosionLowMargin) next(y + dy, x + dx) += share;
                    }
            }
        }
        current = next;
    }
    return current;
}

} // namespace terrain
