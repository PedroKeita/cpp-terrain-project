/**
 * @file DistanceTransform.h
 * @brief Exact Euclidean distance transform (Felzenszwalb & Huttenlocher).
 */

#ifndef DISTANCETRANSFORM_H
#define DISTANCETRANSFORM_H

#include <Eigen/Core>

namespace terrain {

/// Boolean grid: true marks a "feature" (source) cell.
using MaskGrid = Eigen::Array<bool, Eigen::Dynamic, Eigen::Dynamic>;

/**
 * @brief Computes, for every cell, the Euclidean distance to the nearest feature cell.
 *
 * Runs in O(rows * cols) using the separable lower-envelope-of-parabolas algorithm,
 * replacing the previous O(features * pixels) brute force.
 *
 * @param features Grid where true cells are distance sources.
 * @return Matrix of distances (0 on features). If there are no features,
 *         every cell is +infinity.
 */
Eigen::MatrixXd euclideanDistanceTransform(const MaskGrid& features);

} // namespace terrain

#endif // DISTANCETRANSFORM_H
