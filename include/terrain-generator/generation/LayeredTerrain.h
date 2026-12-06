/**
 * @file LayeredTerrain.h
 * @brief Semantic sketch -> heightmap: constraints, solve, then natural detail.
 */

#ifndef LAYEREDTERRAIN_H
#define LAYEREDTERRAIN_H

#include "terrain-generator/generation/HydraulicErosion.h"
#include "terrain-generator/generation/SketchLayers.h"

#include <Eigen/Core>

namespace terrain {

/**
 * @brief Parameters for layered terrain generation. Heights are in arbitrary units.
 *
 * Lengths (mountainSpread, warpAmplitude) are measured in cells of a 256-cell map and
 * scaled automatically, so the same sketch looks the same at any resolution.
 */
struct LayeredParams {
    unsigned int seed = 12345;     ///< Noise seed (same seed + sketch = same terrain)
    double peakHeight = 100.0;     ///< Nominal ridge height
    double plateauHeight = 45.0;   ///< Height of plateau areas
    double valleyHeight = 1.5;     ///< Valley floor around a river (dry, just above sea level)
    double riverBedHeight = -1.5;  ///< River bed, carved only where the river was drawn
    double waterDepth = -15.0;     ///< Deepest point of lakes and seas (reached away from the shore)
    double baseLevel = 8.0;        ///< Height of open plains far from any stroke
    double seaLevel = 0.0;         ///< Water surface; terrain below it is seabed
    double mountainSpread = 18.0;  ///< Approx. distance (cells) over which ridges fall off
    double peakSharpness = 1.8;    ///< >1 gives concave slopes and sharp peaks (1 = off)
    double ridgeVariation = 0.35;  ///< Fraction of peak height varied along a ridge
    double warpAmplitude = 5.0;    ///< Domain-warp displacement in cells (0 = off)
    double detailAmplitude = 28.0; ///< Ridged-noise detail amplitude at peak height
    double plainsAmplitude = 3.0;  ///< Gentle noise amplitude on low land
    int erosionIterations = 2;     ///< Soft (thermal-like) erosion passes
    int maxErosionSize = 512;      ///< Larger maps erode on a grid this big; the change is upsampled
    double erosionDensity = 1.0;   ///< Erosion droplets per cell, i.e. terrain age (0 = off)
};

/**
 * @brief Generates a heightmap from semantic sketch layers.
 *
 * Pipeline:
 *  1. Layers become weighted height constraints (ridge high, valley/water low,
 *     plateau flat). Ridge targets vary along the stroke for peaks and saddles.
 *  2. A screened Poisson solve interpolates smooth slopes between constraints,
 *     then a power curve sharpens peaks (plateaus are kept flat).
 *  3. Domain warping removes the "drawn with a pen" look.
 *  4. Ridged multifractal detail is added proportionally to height
 *     (suppressed on plateaus), plus gentle plains noise.
 *  5. Hydraulic (droplet) erosion carves gullies and deposits sediment.
 *  6. Soft erosion; drawn valleys/water are re-imposed so sediment cannot
 *     fill them. Terrain below sea level is kept as seabed (lakes and seas have depth).
 *
 * @throws std::invalid_argument if layers are inconsistent or smaller than 3x3.
 */
Eigen::MatrixXd generateLayeredTerrain(const SketchLayers& layers,
                                       const LayeredParams& params = {},
                                       const ProgressCallback& progress = {});

} // namespace terrain

#endif // LAYEREDTERRAIN_H
