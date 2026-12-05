/**
 * @file TerrainPipeline.cpp
 * @brief Sketch -> heightmap pipeline (extracted from MainWindow::onGenerateTerrain).
 */

#include "../../include/terrain-generator/TerrainPipeline.h"
#include "../../include/terrain-generator/DistanceTransform.h"
#include "../../include/terrain-generator/PerlinNoise.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace terrain {
namespace {

constexpr double kGradientInfluence = 20.0;
constexpr double kSlopeEffect = 2.0;
constexpr double kFlatNoiseFreq = 0.01;
constexpr double kFlatNoiseAmplitude = 3.0;
constexpr double kMountainNoiseAmplitude = 25.0;
constexpr double kMountainNoiseMinHeight = 0.1;
constexpr double kDecayExponent = 0.7;
constexpr double kSmoothSlopeScale = 30.0;
constexpr double kErosionThreshold = 10.0;
constexpr double kErosionRate = 0.05;
constexpr double kErosionLowMargin = 1.0;

double clampedAt(const Eigen::MatrixXd& m, int y, int x) {
    y = std::clamp(y, 0, static_cast<int>(m.rows()) - 1);
    x = std::clamp(x, 0, static_cast<int>(m.cols()) - 1);
    return m(y, x);
}

Eigen::MatrixXd normalizedMagnitude(const Gradient& g) {
    Eigen::MatrixXd mag = (g.gx.array().square() + g.gy.array().square()).sqrt().matrix();
    const double maxValue = mag.maxCoeff();
    return maxValue > 0.0 ? Eigen::MatrixXd(mag / maxValue) : mag;
}

double smoothDecay(double distance, double falloffEnd) {
    if (distance == 0.0) return 1.0;
    const double t = 1.0 - (falloffEnd > 0.0 ? distance / falloffEnd : 0.0);
    return std::pow(t * t * (3.0 - 2.0 * t), kDecayExponent);
}

/// Mountain body: smooth decay around ink + gradient detail; ink pixels stay high.
Eigen::MatrixXd mountainBase(const Eigen::MatrixXd& darkness, const Eigen::MatrixXd& dist,
                             const Eigen::MatrixXd& gradMag, double falloffEnd,
                             const PipelineParams& p) {
    Eigen::MatrixXd hm(darkness.rows(), darkness.cols());
    for (int y = 0; y < hm.rows(); ++y) {
        for (int x = 0; x < hm.cols(); ++x) {
            const double d = dist(y, x);
            if (d > falloffEnd) {
                hm(y, x) = p.baseTerrainHeight;
                continue;
            }
            double h = p.peakHeight * smoothDecay(d, falloffEnd) +
                       gradMag(y, x) * kGradientInfluence;
            if (darkness(y, x) > p.inkThreshold) {
                const double ink = std::min(1.0, darkness(y, x) * 2.0);
                h = std::max(h, ink * p.inkHeightScale);
            }
            hm(y, x) = h;
        }
    }
    return hm;
}

Eigen::MatrixXd addSlopeBias(Eigen::MatrixXd hm, const Gradient& g) {
    for (int y = 1; y < hm.rows() - 1; ++y)
        for (int x = 1; x < hm.cols() - 1; ++x)
            hm(y, x) += std::sin(std::atan2(g.gy(y, x), g.gx(y, x))) * kSlopeEffect;
    return hm;
}

/// Blends the mountain into noisy flat land beyond the falloff radius.
Eigen::MatrixXd blendIntoPlains(Eigen::MatrixXd hm, const Eigen::MatrixXd& dist,
                                double falloffEnd, double transitionWidth,
                                PerlinNoise& noise, const PipelineParams& p) {
    const double transitionStart = std::max(0.0, falloffEnd - transitionWidth);
    for (int y = 0; y < hm.rows(); ++y) {
        for (int x = 0; x < hm.cols(); ++x) {
            const double d = dist(y, x);
            if (d <= transitionStart) continue;
            const double plain = p.baseTerrainHeight +
                kFlatNoiseAmplitude * noise.octaveNoise(x * kFlatNoiseFreq, y * kFlatNoiseFreq, 1, 0.5);
            if (d > falloffEnd || transitionWidth <= 0.0) {
                hm(y, x) = plain;
            } else {
                const double blend = (d - transitionStart) / transitionWidth;
                hm(y, x) = hm(y, x) * (1.0 - blend) + plain * blend;
            }
        }
    }
    return hm;
}

/// Multi-frequency detail noise scaled by local height.
Eigen::MatrixXd addMountainDetail(Eigen::MatrixXd hm, PerlinNoise& noise, double peakHeight) {
    for (int y = 0; y < hm.rows(); ++y) {
        for (int x = 0; x < hm.cols(); ++x) {
            const double rel = hm(y, x) / peakHeight;
            if (rel <= kMountainNoiseMinHeight) continue;
            const double low = noise.octaveNoise(x * 0.03, y * 0.03, 1, 0.5);
            const double mid = noise.octaveNoise(x * 0.08, y * 0.08, 2, 0.7);
            const double high = noise.octaveNoise(x * 0.2, y * 0.2, 3, 0.8);
            hm(y, x) += (low * 0.2 + mid * 0.5 + high * 0.3) * rel * kMountainNoiseAmplitude;
        }
    }
    return hm;
}

} // namespace

Gradient sobel(const Eigen::MatrixXd& img) {
    Gradient g{Eigen::MatrixXd(img.rows(), img.cols()), Eigen::MatrixXd(img.rows(), img.cols())};
    for (int y = 0; y < img.rows(); ++y) {
        for (int x = 0; x < img.cols(); ++x) {
            auto at = [&](int dy, int dx) { return clampedAt(img, y + dy, x + dx); };
            g.gx(y, x) = (at(-1, 1) + 2 * at(0, 1) + at(1, 1)) - (at(-1, -1) + 2 * at(0, -1) + at(1, -1));
            g.gy(y, x) = (at(1, -1) + 2 * at(1, 0) + at(1, 1)) - (at(-1, -1) + 2 * at(-1, 0) + at(-1, 1));
        }
    }
    return g;
}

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

Eigen::MatrixXd generateHeightmap(const Eigen::MatrixXd& darkness, const PipelineParams& p) {
    if (darkness.rows() < 3 || darkness.cols() < 3)
        throw std::invalid_argument("generateHeightmap: sketch must be at least 3x3");

    const Gradient grad = sobel(darkness);
    const Eigen::MatrixXd gradMag = normalizedMagnitude(grad);

    const MaskGrid ink = (darkness.array() > p.inkThreshold);
    if (!ink.any()) return gradMag * p.peakHeight;

    const Eigen::MatrixXd dist = euclideanDistanceTransform(ink);
    const double maxDistance = dist.maxCoeff();
    const double falloffEnd = maxDistance * p.falloffFraction;
    const double transitionWidth = maxDistance * p.transitionFraction;

    PerlinNoise noise(p.seed);
    Eigen::MatrixXd hm = mountainBase(darkness, dist, gradMag, falloffEnd, p);
    hm = addSlopeBias(std::move(hm), grad);
    hm = blendIntoPlains(std::move(hm), dist, falloffEnd, transitionWidth, noise, p);
    hm = addMountainDetail(std::move(hm), noise, p.peakHeight);
    hm = adaptiveSmooth(hm, p.smoothingIterations);
    return applySoftErosion(hm, p.erosionIterations);
}

} // namespace terrain
