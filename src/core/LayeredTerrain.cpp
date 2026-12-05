/**
 * @file LayeredTerrain.cpp
 * @brief Semantic sketch layers -> heightmap (see LayeredTerrain.h).
 */

#include "../../include/terrain-generator/LayeredTerrain.h"
#include "../../include/terrain-generator/ConstraintSolver.h"
#include "../../include/terrain-generator/NoiseFields.h"
#include "../../include/terrain-generator/PerlinNoise.h"
#include "../../include/terrain-generator/TerrainFilters.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace terrain {
namespace {

constexpr double kConstraintWeight = 50.0;   ///< Stiffness of painted constraints
constexpr double kRidgeProfileFreq = 0.02;   ///< Peaks/saddles frequency along ridges
constexpr double kWarpFrequency = 0.025;
constexpr double kDetailFrequency = 0.045;
constexpr double kPlainsFrequency = 0.012;
constexpr int kDetailOctaves = 5;
constexpr double kPlateauDetailDamping = 0.85;

struct Constraints {
    Eigen::MatrixXd target;
    Eigen::MatrixXd weight;
};

/// Later layers win where strokes overlap: ridge < plateau < valley < water.
Constraints buildConstraints(const SketchLayers& l, PerlinNoise& noise, const LayeredParams& p) {
    const int h = l.rows(), w = l.cols();
    Constraints c{Eigen::MatrixXd::Zero(h, w), Eigen::MatrixXd::Zero(h, w)};

    auto apply = [&](int y, int x, double coverage, double height) {
        if (coverage <= 0.0) return;
        c.target(y, x) = height;
        c.weight(y, x) = kConstraintWeight * coverage;
    };

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const double profile = 0.5 * (1.0 + fbm(noise, x * kRidgeProfileFreq, y * kRidgeProfileFreq, 3));
            const double ridgeHeight = p.peakHeight * (1.0 - p.ridgeVariation + p.ridgeVariation * profile);
            apply(y, x, l.ridge(y, x), ridgeHeight);
            apply(y, x, l.plateau(y, x), p.plateauHeight);
            apply(y, x, l.valley(y, x), p.valleyHeight);
            apply(y, x, l.water(y, x), p.waterDepth);
        }
    }
    return c;
}

/// Concave mountain profile: rel^k above the base level, blended out on plateaus.
Eigen::MatrixXd sharpenPeaks(Eigen::MatrixXd hm, const SketchLayers& l, const LayeredParams& p) {
    const double range = p.peakHeight - p.baseLevel;
    for (int y = 0; y < hm.rows(); ++y) {
        for (int x = 0; x < hm.cols(); ++x) {
            const double rel = (hm(y, x) - p.baseLevel) / range;
            if (rel <= 0.0) continue;
            const double shaped = p.baseLevel + range * std::pow(rel, p.peakSharpness);
            const double keep = l.plateau(y, x);
            hm(y, x) = shaped * (1.0 - keep) + hm(y, x) * keep;
        }
    }
    return hm;
}

Eigen::MatrixXd addDetail(Eigen::MatrixXd hm, const SketchLayers& l, PerlinNoise& noise,
                          const LayeredParams& p) {
    for (int y = 0; y < hm.rows(); ++y) {
        for (int x = 0; x < hm.cols(); ++x) {
            const double rel = std::clamp((hm(y, x) - p.baseLevel) / (p.peakHeight - p.baseLevel), 0.0, 1.0);
            const double damping = 1.0 - kPlateauDetailDamping * l.plateau(y, x);
            const double ridged = ridgedFbm(noise, x * kDetailFrequency, y * kDetailFrequency, kDetailOctaves);
            const double plains = fbm(noise, x * kPlainsFrequency + 91.7, y * kPlainsFrequency + 13.3, 4);
            hm(y, x) += (ridged - 0.3) * p.detailAmplitude * rel * damping
                      + plains * p.plainsAmplitude * (1.0 - rel);
        }
    }
    return hm;
}

} // namespace

Eigen::MatrixXd generateLayeredTerrain(const SketchLayers& layers, const LayeredParams& p) {
    if (!layers.isConsistent())
        throw std::invalid_argument("generateLayeredTerrain: layers must share a non-empty size");
    if (layers.rows() < 3 || layers.cols() < 3)
        throw std::invalid_argument("generateLayeredTerrain: sketch must be at least 3x3");
    if (p.mountainSpread <= 0.0)
        throw std::invalid_argument("generateLayeredTerrain: mountainSpread must be > 0");
    if (p.peakSharpness <= 0.0 || p.peakHeight <= p.baseLevel)
        throw std::invalid_argument("generateLayeredTerrain: invalid peak parameters");

    PerlinNoise noise(p.seed);
    const Constraints c = buildConstraints(layers, noise, p);
    const double screening = 1.0 / (p.mountainSpread * p.mountainSpread);

    Eigen::MatrixXd hm = solveConstrainedSurface(c.target, c.weight, screening, p.baseLevel);
    hm = sharpenPeaks(std::move(hm), layers, p);
    if (p.warpAmplitude > 0.0) hm = domainWarp(hm, noise, p.warpAmplitude, kWarpFrequency);
    hm = addDetail(std::move(hm), layers, noise, p);
    hm = applySoftErosion(hm, p.erosionIterations);
    return hm.cwiseMax(p.seaLevel);
}

} // namespace terrain
