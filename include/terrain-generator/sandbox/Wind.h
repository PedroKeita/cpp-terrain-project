/**
 * @file Wind.h
 * @brief Turns the wind dial of the UI into a wind vector for the simulation.
 */

#ifndef WIND_H
#define WIND_H

#include <Eigen/Core>

namespace terrain {

struct WindVector {
    Eigen::Vector2f world; ///< Unit direction on the ground plane (world X, Y)
    Eigen::Vector2f grid;  ///< Cells per second: x along columns, y along rows (rows grow towards world -Y)
};

/**
 * @brief Wind from a dial angle and a strength.
 * @param degrees  Dial angle; 0 points at the viewer (world -Y) and it turns clockwise seen from above.
 * @param strength 0 (calm) to 1 (maxSpeed); values outside are clamped.
 */
WindVector windFromDial(double degrees, float strength, float maxSpeed);

} // namespace terrain

#endif // WIND_H
