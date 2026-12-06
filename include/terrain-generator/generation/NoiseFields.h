/**
 * @file NoiseFields.h
 * @brief Fractal noise variants and grid resampling used to add natural detail.
 */

#ifndef NOISEFIELDS_H
#define NOISEFIELDS_H

#include <Eigen/Core>

class PerlinNoise;

namespace terrain {

/// Fractional Brownian motion in roughly [-1, 1].
double fbm(const PerlinNoise& noise, double x, double y, int octaves,
           double lacunarity = 2.0, double gain = 0.5);

/**
 * @brief Ridged multifractal noise in [0, 1].
 *
 * Folds the noise (1 - |n|) and squares it, producing sharp crests typical of
 * eroded mountain ranges. Each octave is weighted by the previous one so detail
 * concentrates on ridges rather than in valleys.
 */
double ridgedFbm(const PerlinNoise& noise, double x, double y, int octaves,
                 double lacunarity = 2.0, double gain = 0.5);

/// Bilinear sample with clamped borders at fractional coordinates.
double sampleBilinear(const Eigen::MatrixXd& grid, double x, double y);

/**
 * @brief Resamples a grid to rows x cols with bilinear interpolation (corners aligned).
 * @throws std::invalid_argument for empty input or target sizes < 1.
 */
Eigen::MatrixXd resampleBilinear(const Eigen::MatrixXd& grid, int rows, int cols);

/**
 * @brief Domain-warps a grid: output(y,x) = grid(y + dy, x + dx) with dx, dy from noise.
 * @param amplitude Maximum displacement in cells.
 * @param frequency Noise frequency in cycles per cell.
 */
Eigen::MatrixXd domainWarp(const Eigen::MatrixXd& grid, const PerlinNoise& noise,
                           double amplitude, double frequency);

} // namespace terrain

#endif // NOISEFIELDS_H
