/**
 * @file TerrainFilters.h
 * @brief Heightmap post-processing filters (smoothing and soft erosion).
 */

#ifndef TERRAINFILTERS_H
#define TERRAINFILTERS_H

#include <Eigen/Core>

namespace terrain {

/// Edge-aware smoothing: pixels with steep local slope are blended toward neighbours.
Eigen::MatrixXd adaptiveSmooth(const Eigen::MatrixXd& heightmap, int iterations);

/// Soft thermal-like erosion: moves material from steep cells to lower neighbours (mass-conserving).
Eigen::MatrixXd applySoftErosion(const Eigen::MatrixXd& heightmap, int iterations);

} // namespace terrain

#endif // TERRAINFILTERS_H
