/**
 * @file Sculpt.h
 * @brief Direct 3D sculpting: brush dabs on a heightmap, a sculpt offset layer that
 *        survives regeneration, and mouse picking on the terrain.
 */

#ifndef SCULPT_H
#define SCULPT_H

#include "terrain-generator/life/FirstPerson.h"

#include <Eigen/Core>
#include <optional>

namespace terrain {

enum class SculptTool { Raise, Lower, Smooth, Flatten };

/// One application of the sculpt brush, in grid coordinates.
struct SculptDab {
    SculptTool tool = SculptTool::Raise;
    double row = 0.0, col = 0.0;  ///< Brush centre (may be fractional or off the grid)
    double radius = 8.0;          ///< Cells; the effect fades smoothly to zero at the rim
    double strength = 1.0;        ///< Raise/Lower: height units at the centre. Smooth/Flatten: blend 0..1
    double target = 0.0;          ///< Flatten: height the brush pulls towards
};

/// Returns a copy of heights with one dab applied. Throws if radius <= 0.
Eigen::MatrixXd applySculptDab(const Eigen::MatrixXd& heights, const SculptDab& dab);

/**
 * @brief Base terrain plus a sculpt offset layer.
 *
 * The offset is resampled to the base size, so sculpting done on the preview
 * also applies to regenerated or exported terrains. An empty offset is a no-op.
 */
Eigen::MatrixXd withSculpt(const Eigen::MatrixXd& base, const Eigen::MatrixXd& offset);

/// First point where a ray meets the terrain surface, if any (direction need not be unit).
std::optional<Eigen::Vector3f> raycastHeightField(const HeightField& field, const Eigen::Vector3f& origin,
                                                  const Eigen::Vector3f& direction);

/// World XY to fractional grid coordinates: x() = column, y() = row (row 0 = +Y edge).
Eigen::Vector2d worldToGrid(const HeightField& field, float x, float y);

} // namespace terrain

#endif // SCULPT_H
