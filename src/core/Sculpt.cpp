/**
 * @file Sculpt.cpp
 * @brief Sculpt brushes, sculpt offset layer and terrain ray picking (see Sculpt.h).
 */

#include "../../include/terrain-generator/Sculpt.h"
#include "../../include/terrain-generator/NoiseFields.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace terrain {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kRaySteps = 512;      ///< Coarse march samples across the map
constexpr int kRefineSteps = 24;    ///< Bisection steps once the surface is bracketed

/// Smooth bell: 1 at the centre, 0 at the rim, flat derivative at both ends.
double falloff(double distance, double radius) {
    if (distance >= radius) return 0.0;
    return 0.5 * (1.0 + std::cos(kPi * distance / radius));
}

double neighbourMean(const Eigen::MatrixXd& h, int row, int col) {
    const int rows = static_cast<int>(h.rows()), cols = static_cast<int>(h.cols());
    double sum = 0.0;
    int count = 0;
    for (int r = std::max(row - 1, 0); r <= std::min(row + 1, rows - 1); ++r)
        for (int c = std::max(col - 1, 0); c <= std::min(col + 1, cols - 1); ++c) {
            sum += h(r, c);
            ++count;
        }
    return sum / count;
}

double dabTarget(const Eigen::MatrixXd& source, const SculptDab& dab, int row, int col) {
    switch (dab.tool) {
    case SculptTool::Raise:   return source(row, col) + dab.strength;
    case SculptTool::Lower:   return source(row, col) - dab.strength;
    case SculptTool::Smooth:  return neighbourMean(source, row, col);
    case SculptTool::Flatten: return dab.target;
    }
    return source(row, col);
}

/// Raise/Lower move by strength * weight; Smooth/Flatten blend by strength * weight.
double blendFor(const SculptDab& dab, double weight) {
    const bool additive = dab.tool == SculptTool::Raise || dab.tool == SculptTool::Lower;
    return additive ? weight : std::clamp(dab.strength, 0.0, 1.0) * weight;
}

/// Parameter range [t0, t1] where the ray is over the map rectangle; false if never.
bool clipToMap(const HeightField& f, const Eigen::Vector3f& o, const Eigen::Vector3f& d, float& t0, float& t1) {
    t0 = 0.0f;
    t1 = 1e6f;
    const float lo[2] = {-f.halfX, -f.halfY}, hi[2] = {f.halfX, f.halfY};
    for (int axis = 0; axis < 2; ++axis) {
        if (std::abs(d[axis]) < 1e-9f) {
            if (o[axis] < lo[axis] || o[axis] > hi[axis]) return false;
            continue;
        }
        float a = (lo[axis] - o[axis]) / d[axis], b = (hi[axis] - o[axis]) / d[axis];
        if (a > b) std::swap(a, b);
        t0 = std::max(t0, a);
        t1 = std::min(t1, b);
    }
    return t0 <= t1;
}

} // namespace

Eigen::MatrixXd applySculptDab(const Eigen::MatrixXd& heights, const SculptDab& dab) {
    if (dab.radius <= 0.0) throw std::invalid_argument("applySculptDab: radius must be positive");
    Eigen::MatrixXd out = heights;
    const int rows = static_cast<int>(heights.rows()), cols = static_cast<int>(heights.cols());
    const int r0 = std::max(0, static_cast<int>(std::floor(dab.row - dab.radius)));
    const int r1 = std::min(rows - 1, static_cast<int>(std::ceil(dab.row + dab.radius)));
    const int c0 = std::max(0, static_cast<int>(std::floor(dab.col - dab.radius)));
    const int c1 = std::min(cols - 1, static_cast<int>(std::ceil(dab.col + dab.radius)));

    for (int r = r0; r <= r1; ++r) {
        for (int c = c0; c <= c1; ++c) {
            const double weight = falloff(std::hypot(r - dab.row, c - dab.col), dab.radius);
            if (weight <= 0.0) continue;
            out(r, c) += (dabTarget(heights, dab, r, c) - heights(r, c)) * blendFor(dab, weight);
        }
    }
    return out;
}

Eigen::MatrixXd withSculpt(const Eigen::MatrixXd& base, const Eigen::MatrixXd& offset) {
    if (offset.size() == 0) return base;
    if (offset.rows() == base.rows() && offset.cols() == base.cols()) return base + offset;
    return base + resampleBilinear(offset, static_cast<int>(base.rows()), static_cast<int>(base.cols()));
}

std::optional<Eigen::Vector3f> raycastHeightField(const HeightField& field, const Eigen::Vector3f& origin,
                                                  const Eigen::Vector3f& direction) {
    if (field.z.empty() || direction.squaredNorm() == 0.0f) return std::nullopt;
    const Eigen::Vector3f d = direction.normalized();
    float tEnter = 0.0f, tExit = 0.0f;
    if (!clipToMap(field, origin, d, tEnter, tExit)) return std::nullopt;

    auto above = [&](float t) {
        const Eigen::Vector3f p = origin + d * t;
        return p.z() - field.at(p.x(), p.y());
    };
    const float step = (tExit - tEnter) / kRaySteps;
    float prevT = tEnter;
    if (above(prevT) <= 0.0f) return origin + d * prevT;  // starts inside the terrain
    for (int i = 1; i <= kRaySteps; ++i) {
        const float t = tEnter + step * i;
        if (above(t) > 0.0f) {
            prevT = t;
            continue;
        }
        float lo = prevT, hi = t;  // bracketed: refine
        for (int k = 0; k < kRefineSteps; ++k) {
            const float mid = 0.5f * (lo + hi);
            (above(mid) > 0.0f ? lo : hi) = mid;
        }
        return origin + d * hi;
    }
    return std::nullopt;
}

Eigen::Vector2d worldToGrid(const HeightField& field, float x, float y) {
    const double col = (x + field.halfX) / (2.0 * field.halfX) * (field.cols - 1);
    const double row = (field.halfY - y) / (2.0 * field.halfY) * (field.rows - 1);
    return {col, row};
}

} // namespace terrain
