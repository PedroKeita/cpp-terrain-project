/**
 * @file ShowTerrain.cpp
 * @brief Implementation of function to generate and display 3D terrain using libigl.
 *
 * This module constructs a triangular mesh based on a height matrix
 * and displays it in an OpenGL viewer provided by the LibIGL library.
 */

#include "../../include/terrain-generator/ShowTerrain.h"
#include "../../external/libigl/include/igl/opengl/glfw/Viewer.h"
#include <Eigen/Core>
#include <algorithm>
#include <cmath>

/**
 * @brief Displays a 3D mesh based on a heightmap.
 *
 * The function receives a height matrix (heights), converts it to a set of 3D vertices,
 * constructs triangulation to form a mesh, and applies coloring based on altitude.
 * Then uses LibIGL to render the terrain interactively.
 *
 * @param heights Matrix (Eigen::MatrixXd) containing terrain heights.
 *        Each element heights(y, x) represents elevation at point (x, y).
 *
 * @note The terrain is automatically scaled to fit the viewer.
 * @param seaLevel Faces at or below this height are coloured as water.
 *
 * @note Colors are interpolated based on the average height of each triangle.
 */
namespace {

constexpr double kWaterEpsilon = 1e-6;

Eigen::RowVector3d mixColor(const Eigen::RowVector3d& a, const Eigen::RowVector3d& b, double t) {
    return a + (b - a) * std::clamp(t, 0.0, 1.0);
}

/// Colour by absolute height above sea level.
Eigen::RowVector3d heightColor(double h, double seaLevel, double landRange) {
    const Eigen::RowVector3d water(0.10, 0.30, 0.60), sand(0.80, 0.75, 0.50),
        grass(0.20, 0.50, 0.18), forest(0.15, 0.35, 0.12), rock(0.42, 0.37, 0.32),
        snow(0.95, 0.95, 0.97);
    if (h <= seaLevel + kWaterEpsilon) return water;
    const double t = (h - seaLevel) / landRange;
    if (t < 0.03) return sand;
    if (t < 0.08) return mixColor(sand, grass, (t - 0.03) / 0.05);
    if (t < 0.35) return mixColor(grass, forest, (t - 0.08) / 0.27);
    if (t < 0.55) return mixColor(forest, rock, (t - 0.35) / 0.20);
    if (t < 0.75) return rock;
    return mixColor(rock, snow, (t - 0.75) / 0.10);
}

} // namespace

void showTerrain(const Eigen::MatrixXd& heights, double seaLevel)
{
    int h = heights.rows(); ///< Grid height (number of rows)
    int w = heights.cols(); ///< Grid width (number of columns)

    // -------------------------------------------------------------------------
    // Vertex construction
    // -------------------------------------------------------------------------

    Eigen::MatrixXd V(w * h, 3); ///< Mesh vertex matrix
    int k = 0;

    /// Scale to normalize terrain and center it
    double scale = 1.0 / std::max(w, h);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            V.row(k++) << (x - w/2.0) * scale, // X position
                          (y - h/2.0) * scale, // Y position
                          heights(y, x) * scale * 0.5;  // Z height
        }
    }

    // -------------------------------------------------------------------------
    // Face construction (triangles)
    // -------------------------------------------------------------------------

    Eigen::MatrixXi F((w - 1) * (h - 1) * 2, 3); ///< Mesh connectivity
    int t = 0;

    for (int y = 0; y < h - 1; ++y) {
        for (int x = 0; x < w - 1; ++x) {
            int i = y * w + x;
            F.row(t++) << i, i + 1, i + w;  //  1st triangle of cell
            F.row(t++) << i + 1, i + w + 1, i + w; // 2nd triangle
        }
    }

    // -------------------------------------------------------------------------
    // LibIGL viewer initialization
    // -------------------------------------------------------------------------

    igl::opengl::glfw::Viewer viewer;

    viewer.data().set_mesh(V, F);
    viewer.data().set_face_based(true);

    // -------------------------------------------------------------------------
    // Triangle coloring: flat water at sea level, then sand -> grass -> rock -> snow
    // -------------------------------------------------------------------------

    Eigen::MatrixXd C(F.rows(), 3); ///< Colors assigned to each face
    const double maxH = heights.maxCoeff();
    const double landRange = std::max(maxH - seaLevel, 1e-6);

    for (int i = 0; i < F.rows(); ++i) {
        double avgH = 0;
        for (int j = 0; j < 3; ++j) avgH += heights(F(i, j) / w, F(i, j) % w);
        avgH /= 3.0;
        C.row(i) = heightColor(avgH, seaLevel, landRange);
    }
    viewer.data().set_colors(C);

    // Viewer visual settings
    viewer.data().show_lines = false;
    viewer.core().is_animating = false;
    viewer.core().background_color << 0.05f, 0.05f, 0.05f, 1.0f;
    viewer.core().camera_zoom = 1.5f;

    viewer.launch();
}