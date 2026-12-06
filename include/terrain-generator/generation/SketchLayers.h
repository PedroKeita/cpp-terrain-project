/**
 * @file SketchLayers.h
 * @brief Semantic sketch layers: each brush type paints its own mask.
 */

#ifndef SKETCHLAYERS_H
#define SKETCHLAYERS_H

#include <Eigen/Core>

namespace terrain {

/// Kind of terrain feature a brush stroke represents.
enum class BrushType { Ridge, Valley, Plateau, Water, Eraser, Flowers, Sheep, Deer };

/**
 * @brief Per-feature coverage masks, all the same size, values in [0, 1].
 *
 * - ridge:   mountain crest lines (become high constraints)
 * - valley:  rivers / valleys (carved low)
 * - plateau: filled areas held at a flat mid height
 * - water:   sea / lakes (forced below sea level)
 */
struct SketchLayers {
    Eigen::MatrixXd ridge;
    Eigen::MatrixXd valley;
    Eigen::MatrixXd plateau;
    Eigen::MatrixXd water;

    /// Creates empty layers of the given size.
    static SketchLayers empty(int rows, int cols) {
        const Eigen::MatrixXd zero = Eigen::MatrixXd::Zero(rows, cols);
        return {zero, zero, zero, zero};
    }

    int rows() const { return static_cast<int>(ridge.rows()); }
    int cols() const { return static_cast<int>(ridge.cols()); }

    /// True when every layer has the same, non-empty size.
    bool isConsistent() const {
        auto same = [&](const Eigen::MatrixXd& m) {
            return m.rows() == ridge.rows() && m.cols() == ridge.cols();
        };
        return ridge.size() > 0 && same(valley) && same(plateau) && same(water);
    }
};

} // namespace terrain

#endif // SKETCHLAYERS_H
