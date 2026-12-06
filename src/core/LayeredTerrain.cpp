/**
 * @file LayeredTerrain.cpp
 * @brief Semantic sketch layers -> heightmap (see LayeredTerrain.h).
 */

#include "../../include/terrain-generator/LayeredTerrain.h"
#include "../../include/terrain-generator/DistanceTransform.h"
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
constexpr double kRiverCoverage = 0.35;     ///< Stroke coverage that counts as fully river/lake
constexpr double kBankSoftness = 0.6;       ///< Partial carve of the cells next to a channel
constexpr double kShoreLift = 0.5;          ///< Undrawn land is kept at least this far above the sea
constexpr double kLakeEdgeDepth = 1.0;      ///< Lake depth at the shore (also the solve target)
constexpr double kLakeShelf = 6.0;          ///< Reference cells over which a lake reaches full depth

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
            apply(y, x, l.water(y, x), p.seaLevel - kLakeEdgeDepth);  // shallow: must not drown the shore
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

/// 3x3 neighbourhood: max (dilate = true) or mean of a grid.
Eigen::MatrixXd neighbourhood(const Eigen::MatrixXd& g, bool dilate) {
    const int h = static_cast<int>(g.rows()), w = static_cast<int>(g.cols());
    Eigen::MatrixXd out(h, w);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double acc = 0.0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const double v = g(std::clamp(y + dy, 0, h - 1), std::clamp(x + dx, 0, w - 1));
                    acc = dilate ? std::max(acc, v) : acc + v / 9.0;
                }
            out(y, x) = acc;
        }
    return out;
}

/// Stroke coverage -> channel mask: widened by one cell so even a hairline stroke
/// holds visible water, plus a soft bank. Downsampled thin strokes have partial
/// coverage; anything above kRiverCoverage counts as fully drawn.
Eigen::MatrixXd channelMask(const Eigen::MatrixXd& coverage) {
    const Eigen::MatrixXd solid = neighbourhood((coverage / kRiverCoverage).cwiseMin(1.0), true);
    return solid.cwiseMax(kBankSoftness * neighbourhood(solid, false));
}

/**
 * Carves drawn rivers and lakes after erosion (so they are never silted up) and keeps
 * everything else dry: only what was painted as water may lie below sea level.
 */
/// Lake floor: kLakeEdgeDepth at the shore, sinking smoothly to waterDepth away from it.
Eigen::MatrixXd lakeFloor(const Eigen::MatrixXd& water, const LayeredParams& p, double cellScale) {
    const MaskGrid shore = (water.array() < 0.5);
    const Eigen::MatrixXd distance = euclideanDistanceTransform(shore);
    const double edge = p.seaLevel - kLakeEdgeDepth;
    const double shelf = kLakeShelf * cellScale;
    return distance.unaryExpr([&](double d) { return edge + (p.waterDepth - edge) * (1.0 - std::exp(-d / shelf)); });
}

Eigen::MatrixXd enforceLowFeatures(Eigen::MatrixXd hm, const SketchLayers& l, const LayeredParams& p,
                                   double cellScale) {
    const Eigen::MatrixXd river = channelMask(l.valley);
    const Eigen::MatrixXd lake = channelMask(l.water);
    const Eigen::MatrixXd floor = lakeFloor(l.water, p, cellScale);
    const double shore = p.seaLevel + kShoreLift;
    for (int y = 0; y < hm.rows(); ++y) {
        for (int x = 0; x < hm.cols(); ++x) {
            const double v = river(y, x), w = lake(y, x);
            double& z = hm(y, x);
            if (v > 0.0) z += (std::min(z, p.riverBedHeight) - z) * v;
            if (w > 0.0) z += (std::min(z, floor(y, x)) - z) * w;
            const double dry = 1.0 - std::min(1.0, std::max(v, w));
            if (z < shore) z += (shore - z) * dry;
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

    hm = enforceLowFeatures(std::move(hm), layers, p, cellScale);
    if (progress) progress(1.0);
    return hm;  // below seaLevel is seabed: the renderer and exporters need real depth
}

} // namespace terrain
