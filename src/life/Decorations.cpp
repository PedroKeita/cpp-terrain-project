/**
 * @file Decorations.cpp
 * @brief Flower scattering, animal placement and low-poly decor models.
 */

#include "terrain-generator/life/Decorations.h"
#include "terrain-generator/generation/NoiseFields.h"

#include <Eigen/Geometry>
#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>

namespace terrain {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kShoreMargin = 0.3; ///< Height units above sea level kept bare (beach)
constexpr float kAnimalScale = 1.7f;

using Rgb = std::array<float, 3>;
const Rgb kFlowerColors[] = {{0.80f, 0.06f, 0.06f}, {0.92f, 0.72f, 0.04f}, {0.92f, 0.92f, 0.90f},
                             {0.42f, 0.12f, 0.72f}, {0.92f, 0.32f, 0.52f}, {0.95f, 0.42f, 0.05f}};
const Rgb kSheepWool{0.86f, 0.85f, 0.80f};
const Rgb kDeerCoat{0.42f, 0.24f, 0.11f};

/// Maps grid coordinates to world space exactly like buildTerrainMesh.
struct GridFrame {
    int rows, cols;
    double cell, zScale;

    float worldX(double col) const { return static_cast<float>((col - (cols - 1) / 2.0) * cell); }
    float worldY(double row) const { return static_cast<float>(((rows - 1) / 2.0 - row) * cell); }
};

double maxNeighbourStep(const Eigen::MatrixXd& h, int row, int col) {
    const int r0 = std::max(row - 1, 0), r1 = std::min(row + 1, static_cast<int>(h.rows()) - 1);
    const int c0 = std::max(col - 1, 0), c1 = std::min(col + 1, static_cast<int>(h.cols()) - 1);
    return std::max(std::abs(h(r1, col) - h(r0, col)) / std::max(r1 - r0, 1),
                    std::abs(h(row, c1) - h(row, c0)) / std::max(c1 - c0, 1));
}

double densityAt(const Eigen::MatrixXd& density, double u, double v) {
    if (density.size() == 0) return 0.0;
    return sampleBilinear(density, u * (density.cols() - 1), v * (density.rows() - 1));
}

void scatterFlowers(const Eigen::MatrixXd& heights, double seaLevel, const DecorRequest& request,
                    const DecorWorld& world, const GridFrame& frame, std::mt19937& rng,
                    std::vector<DecorInstance>& out) {
    if (request.flowerDensity.size() == 0) return;
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    std::size_t placed = 0;

    for (int row = 0; row < frame.rows; ++row) {
        for (int col = 0; col < frame.cols; ++col) {
            const double u = col / static_cast<double>(frame.cols - 1);
            const double v = row / static_cast<double>(frame.rows - 1);
            const double expected = densityAt(request.flowerDensity, u, v) * world.flowersPerCell;
            if (expected <= 0.0 || maxNeighbourStep(heights, row, col) > world.maxFlowerSlope) continue;

            int count = static_cast<int>(expected);
            if (unit(rng) < expected - count) ++count;
            for (int i = 0; i < count; ++i) {
                if (placed >= world.maxFlowers) return;
                const double fc = std::clamp(col + unit(rng) - 0.5, 0.0, frame.cols - 1.0);
                const double fr = std::clamp(row + unit(rng) - 0.5, 0.0, frame.rows - 1.0);
                const double h = sampleBilinear(heights, fc, fr);
                if (h <= seaLevel + kShoreMargin) continue;

                DecorInstance f;
                f.kind = DecorKind::Flower;
                f.x = frame.worldX(fc);
                f.y = frame.worldY(fr);
                f.z = static_cast<float>(h * frame.zScale);
                f.yaw = static_cast<float>(unit(rng) * 2.0 * kPi);
                f.scale = static_cast<float>(0.5 + 0.35 * unit(rng));
                f.color = kFlowerColors[static_cast<std::size_t>(unit(rng) * std::size(kFlowerColors)) %
                                        std::size(kFlowerColors)];
                out.push_back(f);
                ++placed;
            }
        }
    }
}

void dropAnimals(const Eigen::MatrixXd& heights, double seaLevel, const DecorRequest& request, const GridFrame& frame,
                 std::mt19937& rng, std::vector<DecorInstance>& out) {
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    for (const AnimalStamp& stamp : request.animals) {
        const double fc = std::clamp(stamp.u, 0.0, 1.0) * (frame.cols - 1);
        const double fr = std::clamp(stamp.v, 0.0, 1.0) * (frame.rows - 1);
        const double h = sampleBilinear(heights, fc, fr);
        const double yaw = unit(rng) * 2.0 * kPi; // drawn even if skipped: keeps others stable
        if (h <= seaLevel) continue;

        DecorInstance a;
        a.kind = stamp.kind == DecorKind::Deer ? DecorKind::Deer : DecorKind::Sheep;
        a.x = frame.worldX(fc);
        a.y = frame.worldY(fr);
        a.z = static_cast<float>(h * frame.zScale);
        a.yaw = static_cast<float>(yaw);
        a.scale = kAnimalScale;
        a.color = a.kind == DecorKind::Deer ? kDeerCoat : kSheepWool;
        out.push_back(a);
    }
}

// --- Low-poly models ---------------------------------------------------------

struct ShapeBuilder {
    DecorShape shape;

    void vertex(float x, float y, float z, float nx, float ny, float nz, const Rgb& c, float tint) {
        shape.vertices.insert(shape.vertices.end(), {x, y, z, nx, ny, nz, c[0], c[1], c[2], tint});
    }

    void triangle(const Eigen::Vector3f& a, const Eigen::Vector3f& b, const Eigen::Vector3f& c, const Rgb& color,
                  float tint) {
        const Eigen::Vector3f n = (b - a).cross(c - a).normalized();
        for (const Eigen::Vector3f* p : {&a, &b, &c}) vertex(p->x(), p->y(), p->z(), n.x(), n.y(), n.z(), color, tint);
    }

    /// Axis-aligned box from (centre, half extents).
    void box(const Eigen::Vector3f& c, const Eigen::Vector3f& h, const Rgb& color, float tint = 0.0f) {
        Eigen::Vector3f p[8];
        for (int i = 0; i < 8; ++i)
            p[i] = c + Eigen::Vector3f((i & 1) ? h.x() : -h.x(), (i & 2) ? h.y() : -h.y(), (i & 4) ? h.z() : -h.z());
        const int faces[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
        for (const auto& f : faces) {
            triangle(p[f[0]], p[f[1]], p[f[2]], color, tint);
            triangle(p[f[0]], p[f[2]], p[f[3]], color, tint);
        }
    }

    /// Octahedron (a faceted blossom).
    void octahedron(const Eigen::Vector3f& c, float r, float squash, const Rgb& color, float tint) {
        const Eigen::Vector3f top = c + Eigen::Vector3f(0, 0, r * squash),
                              bottom = c - Eigen::Vector3f(0, 0, r * squash);
        const Eigen::Vector3f ring[4] = {c + Eigen::Vector3f(r, 0, 0), c + Eigen::Vector3f(0, r, 0),
                                         c + Eigen::Vector3f(-r, 0, 0), c + Eigen::Vector3f(0, -r, 0)};
        for (int i = 0; i < 4; ++i) {
            const Eigen::Vector3f& a = ring[i];
            const Eigen::Vector3f& b = ring[(i + 1) % 4];
            triangle(a, b, top, color, tint);
            triangle(b, a, bottom, color, tint);
        }
    }
};

const Rgb kStem{0.12f, 0.35f, 0.08f};
const Rgb kDark{0.10f, 0.09f, 0.08f};
const Rgb kAntler{0.55f, 0.47f, 0.36f};

void buildFlower(ShapeBuilder& b) {
    b.box({0, 0, 0.0040f}, {0.0003f, 0.0003f, 0.0040f}, kStem);
    b.box({0.0012f, 0, 0.0025f}, {0.0012f, 0.0006f, 0.0002f}, kStem); // leaf
    b.octahedron({0, 0, 0.0088f}, 0.0024f, 0.45f, kStem, 1.0f);
    b.box({0, 0, 0.0094f}, {0.0007f, 0.0007f, 0.0004f}, {0.95f, 0.80f, 0.15f}); // pollen centre
}

void buildSheep(ShapeBuilder& b) {
    b.box({0, 0, 0.0110f}, {0.0090f, 0.0058f, 0.0048f}, kSheepWool, 1.0f);
    b.box({0.0105f, 0, 0.0140f}, {0.0030f, 0.0024f, 0.0026f}, kDark);
    for (float x : {-0.0058f, 0.0058f})
        for (float y : {-0.0034f, 0.0034f}) b.box({x, y, 0.0035f}, {0.0011f, 0.0011f, 0.0035f}, kDark);
}

void buildDeer(ShapeBuilder& b) {
    b.box({0, 0, 0.0165f}, {0.0095f, 0.0036f, 0.0038f}, kDeerCoat, 1.0f);
    for (float x : {-0.0068f, 0.0068f})
        for (float y : {-0.0022f, 0.0022f}) b.box({x, y, 0.0064f}, {0.0009f, 0.0009f, 0.0064f}, kDark);
    b.box({0.0085f, 0, 0.0225f}, {0.0018f, 0.0018f, 0.0050f}, kDeerCoat, 1.0f);        // neck
    b.box({0.0112f, 0, 0.0275f}, {0.0032f, 0.0018f, 0.0019f}, kDeerCoat, 1.0f);        // head
    b.box({-0.0098f, 0, 0.0190f}, {0.0010f, 0.0012f, 0.0016f}, {0.92f, 0.90f, 0.86f}); // tail
    for (float y : {-0.0016f, 0.0016f}) {
        b.box({0.0095f, y, 0.0330f}, {0.0004f, 0.0004f, 0.0038f}, kAntler);
        b.box({0.0103f, y, 0.0350f}, {0.0010f, 0.0004f, 0.0004f}, kAntler);
    }
}

} // namespace

std::vector<DecorInstance> placeDecorations(const Eigen::MatrixXd& heights, double seaLevel,
                                            const DecorRequest& request, unsigned int seed, const DecorWorld& world) {
    if (heights.rows() < 2 || heights.cols() < 2)
        throw std::invalid_argument("placeDecorations: heightmap must be at least 2x2");

    const int rows = static_cast<int>(heights.rows()), cols = static_cast<int>(heights.cols());
    const double cell = world.worldSize / std::max(rows - 1, cols - 1);
    const GridFrame frame{rows, cols, cell, cell * world.verticalExaggeration};

    std::mt19937 rng(seed ^ 0x9E3779B9u);
    std::vector<DecorInstance> out;
    dropAnimals(heights, seaLevel, request, frame, rng, out);
    scatterFlowers(heights, seaLevel, request, world, frame, rng, out);
    return out;
}

DecorShape buildDecorShape(DecorKind kind) {
    ShapeBuilder b;
    switch (kind) {
    case DecorKind::Flower: buildFlower(b); break;
    case DecorKind::Sheep:  buildSheep(b); break;
    case DecorKind::Deer:   buildDeer(b); break;
    }
    return b.shape;
}

} // namespace terrain
