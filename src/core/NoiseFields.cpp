/**
 * @file NoiseFields.cpp
 * @brief Fractal noise variants and domain warping.
 */

#include "../../include/terrain-generator/NoiseFields.h"
#include "../../include/terrain-generator/PerlinNoise.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace terrain {
namespace {

/// Offsets that decorrelate the two warp channels.
constexpr double kWarpOffsetX = 17.31;
constexpr double kWarpOffsetY = 53.79;

} // namespace

double fbm(const PerlinNoise& noise, double x, double y, int octaves, double lacunarity, double gain) {
    double sum = 0.0, amp = 1.0, freq = 1.0, norm = 0.0;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * noise.noise(x * freq, y * freq);
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.0 ? sum / norm : 0.0;
}

double ridgedFbm(const PerlinNoise& noise, double x, double y, int octaves, double lacunarity, double gain) {
    double sum = 0.0, amp = 1.0, freq = 1.0, norm = 0.0, weight = 1.0;
    for (int i = 0; i < octaves; ++i) {
        double r = 1.0 - std::abs(noise.noise(x * freq, y * freq));
        r *= r * weight;
        weight = std::clamp(r * 2.0, 0.0, 1.0);
        sum += r * amp;
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.0 ? std::clamp(sum / norm, 0.0, 1.0) : 0.0;
}

double sampleBilinear(const Eigen::MatrixXd& g, double x, double y) {
    const double maxX = static_cast<double>(g.cols() - 1);
    const double maxY = static_cast<double>(g.rows() - 1);
    x = std::clamp(x, 0.0, maxX);
    y = std::clamp(y, 0.0, maxY);
    const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
    const int x1 = std::min(x0 + 1, static_cast<int>(maxX));
    const int y1 = std::min(y0 + 1, static_cast<int>(maxY));
    const double fx = x - x0, fy = y - y0;
    const double top = g(y0, x0) * (1 - fx) + g(y0, x1) * fx;
    const double bottom = g(y1, x0) * (1 - fx) + g(y1, x1) * fx;
    return top * (1 - fy) + bottom * fy;
}

Eigen::MatrixXd resampleBilinear(const Eigen::MatrixXd& grid, int rows, int cols) {
    if (grid.size() == 0 || rows < 1 || cols < 1)
        throw std::invalid_argument("resampleBilinear: invalid sizes");
    const double sy = rows > 1 ? (grid.rows() - 1.0) / (rows - 1.0) : 0.0;
    const double sx = cols > 1 ? (grid.cols() - 1.0) / (cols - 1.0) : 0.0;
    Eigen::MatrixXd out(rows, cols);
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < cols; ++x) out(y, x) = sampleBilinear(grid, x * sx, y * sy);
    return out;
}

Eigen::MatrixXd domainWarp(const Eigen::MatrixXd& grid, const PerlinNoise& noise,
                           double amplitude, double frequency) {
    Eigen::MatrixXd out(grid.rows(), grid.cols());
    for (int y = 0; y < grid.rows(); ++y) {
        for (int x = 0; x < grid.cols(); ++x) {
            const double dx = fbm(noise, x * frequency, y * frequency, 3);
            const double dy = fbm(noise, x * frequency + kWarpOffsetX, y * frequency + kWarpOffsetY, 3);
            out(y, x) = sampleBilinear(grid, x + dx * amplitude, y + dy * amplitude);
        }
    }
    return out;
}

} // namespace terrain
