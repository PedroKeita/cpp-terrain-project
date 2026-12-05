/**
 * @file TerrainPipeline.h
 * @brief GUI-independent sketch -> heightmap pipeline.
 *
 * Depends only on Eigen so it can be unit tested without Qt/OpenCV.
 */

#ifndef TERRAINPIPELINE_H
#define TERRAINPIPELINE_H

#include <Eigen/Core>

namespace terrain {

/// Tunable parameters of the sketch-to-terrain pipeline.
struct PipelineParams {
    unsigned int seed = 12345;          ///< Perlin noise seed
    double inkThreshold = 0.1;          ///< Darkness above which a pixel counts as ink
    double peakHeight = 80.0;           ///< Height of the mountain ridge base
    double inkHeightScale = 100.0;      ///< Height assigned to fully dark ink
    double baseTerrainHeight = 5.0;     ///< Height of the flat land far from ink
    double falloffFraction = 0.8;       ///< Falloff radius as fraction of max distance
    double transitionFraction = 0.2;    ///< Blend width as fraction of max distance
    int smoothingIterations = 3;
    int erosionIterations = 2;
};

/**
 * @brief Generates a heightmap from a sketch.
 * @param darkness Matrix (rows = y) with ink darkness in [0, 1] (0 = white paper).
 * @param params Pipeline parameters.
 * @return Heightmap with the same size as @p darkness.
 * @throws std::invalid_argument if darkness is smaller than 3x3.
 */
Eigen::MatrixXd generateHeightmap(const Eigen::MatrixXd& darkness,
                                  const PipelineParams& params = {});

/// Gradient pair produced by the Sobel operator.
struct Gradient {
    Eigen::MatrixXd gx;
    Eigen::MatrixXd gy;
};

/// 3x3 Sobel gradient with replicated borders (matches cv::Sobel ksize=3 up to border mode).
Gradient sobel(const Eigen::MatrixXd& image);

/// Edge-aware smoothing: pixels with steep local slope are blended toward neighbours.
Eigen::MatrixXd adaptiveSmooth(const Eigen::MatrixXd& heightmap, int iterations);

/// Soft thermal-like erosion: moves material from steep cells to lower neighbours.
Eigen::MatrixXd applySoftErosion(const Eigen::MatrixXd& heightmap, int iterations);

} // namespace terrain

#endif // TERRAINPIPELINE_H
