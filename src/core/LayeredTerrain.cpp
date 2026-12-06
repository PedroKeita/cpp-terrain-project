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
constexpr double kReferenceSize = 256.0;     ///< Resolution the length parameters refer to
constexpr double kRidgeProfileFreq = 0.02;   ///< Peaks/saddles frequency along ridges
constexpr double kWarpFrequency = 0.025;
constexpr double kDetailFrequency = 0.045;
constexpr double kPlainsFrequency = 0.012;
constexpr int kDetailOctaves = 5;
constexpr double kPlateauDetailDamping = 0.85;
constexpr double kSolveProgress = 0.2;      ///< Share of progress before erosion starts

struct Constraints {
    Eigen::MatrixXd target;
    Eigen::MatrixXd weight;
};

/// Later layers win where strokes overlap: ridge < plateau < valley < water.
Constraints buildConstraints(const SketchLayers& l, const PerlinNoise& noise, const LayeredParams& p,
                             double cellScale) {
    const int h = l.rows(), w = l.cols();
    Constraints c{Eigen::MatrixXd::Zero(h, w), Eigen::MatrixXd::Zero(h, w)};

    auto apply = [&](int y, int x, double coverage, double height) {
        if (coverage <= 0.0) return;
        c.target(y, x) = height;
        c.weight(y, x) = kConstraintWeight * coverage;
    };

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const double fx = x / cellScale, fy = y / cellScale;  // reference-cell coordinates
            const double profile = 0.5 * (1.0 + fbm(noise, fx * kRidgeProfileFreq, fy * kRidgeProfileFreq, 3));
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

/**
 * Droplet erosion. Its cost grows ~size^4 with resolution (droplets x lifetime x brush),
 * so maps larger than maxErosionSize erode on a resampled grid and only the height
 * *change* is upsampled back, keeping full-resolution detail from earlier stages.
 */
Eigen::MatrixXd erode(const Eigen::MatrixXd& hm, const LayeredParams& p, double cellScale,
                      const ProgressCallback& progress) {
    const int fullSize = static_cast<int>(std::max(hm.rows(), hm.cols()));
    const bool capped = fullSize > p.maxErosionSize;
    const double shrink = capped ? static_cast<double>(p.maxErosionSize) / fullSize : 1.0;
    const int rows = std::max(3, static_cast<int>(std::lround(hm.rows() * shrink)));
    const int cols = std::max(3, static_cast<int>(std::lround(hm.cols() * shrink)));
    const Eigen::MatrixXd grid = capped ? resampleBilinear(hm, rows, cols) : hm;
    const double gridScale = cellScale * shrink;

    HydraulicParams hp;
    hp.droplets = static_cast<int>(p.erosionDensity * static_cast<double>(grid.size()));
    hp.seed = p.seed;
    hp.heightScale = p.peakHeight;
    hp.stopBelow = p.seaLevel;
    hp.erosionRadius = std::max(1, static_cast<int>(std::lround(hp.erosionRadius * gridScale)));
    hp.maxLifetime = std::max(1, static_cast<int>(std::lround(hp.maxLifetime * gridScale)));
    auto scaled = [&](double f) { if (progress) progress(kSolveProgress + (1.0 - kSolveProgress) * f); };

    const Eigen::MatrixXd eroded = hydraulicErosion(grid, hp, scaled);
    if (!capped) return eroded;
    return hm + resampleBilinear(eroded - grid, static_cast<int>(hm.rows()), static_cast<int>(hm.cols()));
}

/// Re-imposes valleys and water after erosion so drawn rivers are never silted up.
Eigen::MatrixXd enforceLowFeatures(Eigen::MatrixXd hm, const SketchLayers& l, const LayeredParams& p) {
    for (int y = 0; y < hm.rows(); ++y) {
        for (int x = 0; x < hm.cols(); ++x) {
            const double v = l.valley(y, x), w = l.water(y, x);
            if (v > 0.0) hm(y, x) = hm(y, x) * (1.0 - v) + std::min(hm(y, x), p.valleyHeight) * v;
            if (w > 0.0) hm(y, x) = hm(y, x) * (1.0 - w) + std::min(hm(y, x), p.waterDepth) * w;
        }
    }
    return hm;
}

Eigen::MatrixXd addDetail(Eigen::MatrixXd hm, const SketchLayers& l, const PerlinNoise& noise,
                          const LayeredParams& p, double cellScale) {
    for (int y = 0; y < hm.rows(); ++y) {
        for (int x = 0; x < hm.cols(); ++x) {
            const double rel = std::clamp((hm(y, x) - p.baseLevel) / (p.peakHeight - p.baseLevel), 0.0, 1.0);
            const double damping = 1.0 - kPlateauDetailDamping * l.plateau(y, x);
            const double fx = x / cellScale, fy = y / cellScale;
            const double ridged = ridgedFbm(noise, fx * kDetailFrequency, fy * kDetailFrequency, kDetailOctaves);
            const double plains = fbm(noise, fx * kPlainsFrequency + 91.7, fy * kPlainsFrequency + 13.3, 4);
            hm(y, x) += (ridged - 0.3) * p.detailAmplitude * rel * damping
                      + plains * p.plainsAmplitude * (1.0 - rel);
        }
    }
    return hm;
}

} // namespace

Eigen::MatrixXd generateLayeredTerrain(const SketchLayers& layers, const LayeredParams& p,
                                       const ProgressCallback& progress) {
    if (!layers.isConsistent())
        throw std::invalid_argument("generateLayeredTerrain: layers must share a non-empty size");
    if (layers.rows() < 3 || layers.cols() < 3)
        throw std::invalid_argument("generateLayeredTerrain: sketch must be at least 3x3");
    if (p.mountainSpread <= 0.0)
        throw std::invalid_argument("generateLayeredTerrain: mountainSpread must be > 0");
    if (p.maxErosionSize < 3)
        throw std::invalid_argument("generateLayeredTerrain: maxErosionSize must be >= 3");
    if (p.erosionDensity < 0.0)
        throw std::invalid_argument("generateLayeredTerrain: erosionDensity must be >= 0");
    if (p.peakSharpness <= 0.0 || p.peakHeight <= p.baseLevel)
        throw std::invalid_argument("generateLayeredTerrain: invalid peak parameters");

    PerlinNoise noise(p.seed);
    // Length parameters are in cells of a kReferenceSize map; scale them to this resolution.
    const double cellScale = std::max(layers.rows(), layers.cols()) / kReferenceSize;
    const Constraints c = buildConstraints(layers, noise, p, cellScale);
    const double spread = p.mountainSpread * cellScale;
    const double screening = 1.0 / (spread * spread);

    Eigen::MatrixXd hm = solveConstrainedSurface(c.target, c.weight, screening, p.baseLevel);
    hm = sharpenPeaks(std::move(hm), layers, p);
    if (p.warpAmplitude > 0.0)
        hm = domainWarp(hm, noise, p.warpAmplitude * cellScale, kWarpFrequency / cellScale);
    hm = addDetail(std::move(hm), layers, noise, p, cellScale);
    if (progress) progress(kSolveProgress);

    if (p.erosionDensity > 0.0) {
        hm = erode(hm, p, cellScale, progress);
    }
    hm = applySoftErosion(hm, p.erosionIterations);

    hm = enforceLowFeatures(std::move(hm), layers, p);
    if (progress) progress(1.0);
    return hm;  // below seaLevel is seabed: the renderer and exporters need real depth
}

} // namespace terrain
