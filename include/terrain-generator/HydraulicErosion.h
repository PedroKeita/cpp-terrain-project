/**
 * @file HydraulicErosion.h
 * @brief Particle-based (droplet) hydraulic erosion.
 *
 * Based on H. T. Beyer, "Implementation of a method for hydraulic erosion" (2015).
 */

#ifndef HYDRAULICEROSION_H
#define HYDRAULICEROSION_H

#include <Eigen/Core>
#include <functional>

namespace terrain {

/// Parameters for droplet erosion. Defaults assume heights normalised by heightScale.
struct HydraulicParams {
    int droplets = 60000;          ///< Number of simulated raindrops ("terrain age")
    unsigned int seed = 1;         ///< RNG seed for droplet spawn positions
    double heightScale = 100.0;    ///< Heights are divided by this during simulation
    int erosionRadius = 3;         ///< Radius (cells) of the erosion brush
    double inertia = 0.05;         ///< 0 = follows slope exactly, 1 = never turns
    double sedimentCapacity = 4.0; ///< Multiplier for how much sediment water can carry
    double minCapacity = 0.01;     ///< Capacity floor so flat areas still erode a little
    double depositSpeed = 0.3;     ///< Fraction of surplus sediment dropped per step
    double erodeSpeed = 0.3;       ///< Fraction of free capacity eroded per step
    double evaporateSpeed = 0.01;  ///< Water lost per step
    double gravity = 4.0;
    int maxLifetime = 30;          ///< Max steps per droplet
    double stopBelow = -1e300;     ///< Droplets vanish (sediment lost) below this height, e.g. sea level
};

/// Called with progress in [0, 1]. Must be cheap; invoked a few hundred times at most.
using ProgressCallback = std::function<void(double)>;

/**
 * @brief Simulates rain droplets eroding and depositing sediment on a heightmap.
 * @return Eroded copy of @p heightmap (input is not modified).
 * @throws std::invalid_argument for non-positive heightScale/radius/lifetime or tiny maps.
 */
Eigen::MatrixXd hydraulicErosion(const Eigen::MatrixXd& heightmap,
                                 const HydraulicParams& params = {},
                                 const ProgressCallback& progress = {});

} // namespace terrain

#endif // HYDRAULICEROSION_H
