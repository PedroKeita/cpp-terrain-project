/**
 * @file HydraulicErosion.cpp
 * @brief Droplet hydraulic erosion (see HydraulicErosion.h).
 */

#include "../../include/terrain-generator/HydraulicErosion.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>
#include <vector>

namespace terrain {
namespace {

constexpr int kProgressSteps = 100;

struct HeightAndGradient {
    double height;
    double gx;
    double gy;
};

/// Bilinear height and gradient at a fractional position inside the map.
HeightAndGradient sample(const Eigen::MatrixXd& m, double px, double py) {
    const int x = static_cast<int>(px), y = static_cast<int>(py);
    const double u = px - x, v = py - y;
    const double nw = m(y, x), ne = m(y, x + 1), sw = m(y + 1, x), se = m(y + 1, x + 1);
    return {nw * (1 - u) * (1 - v) + ne * u * (1 - v) + sw * (1 - u) * v + se * u * v,
            (ne - nw) * (1 - v) + (se - sw) * v,
            (sw - nw) * (1 - u) + (se - ne) * u};
}

struct BrushCell {
    int dx;
    int dy;
    double weight;
};

/// Cone-shaped weights within the radius; renormalised per use at borders.
std::vector<BrushCell> makeBrush(int radius) {
    std::vector<BrushCell> brush;
    for (int dy = -radius; dy <= radius; ++dy)
        for (int dx = -radius; dx <= radius; ++dx) {
            const double w = radius - std::sqrt(double(dx * dx + dy * dy));
            if (w > 0.0) brush.push_back({dx, dy, w});
        }
    return brush;
}

void deposit(Eigen::MatrixXd& m, double px, double py, double amount) {
    const int x = static_cast<int>(px), y = static_cast<int>(py);
    const double u = px - x, v = py - y;
    m(y, x) += amount * (1 - u) * (1 - v);
    m(y, x + 1) += amount * u * (1 - v);
    m(y + 1, x) += amount * (1 - u) * v;
    m(y + 1, x + 1) += amount * u * v;
}

void erode(Eigen::MatrixXd& m, const std::vector<BrushCell>& brush, int cx, int cy, double amount) {
    double total = 0.0;
    for (const BrushCell& b : brush) {
        const int x = cx + b.dx, y = cy + b.dy;
        if (x >= 0 && y >= 0 && x < m.cols() && y < m.rows()) total += b.weight;
    }
    if (total <= 0.0) return;
    for (const BrushCell& b : brush) {
        const int x = cx + b.dx, y = cy + b.dy;
        if (x >= 0 && y >= 0 && x < m.cols() && y < m.rows()) m(y, x) -= amount * b.weight / total;
    }
}

/// Runs one droplet until it evaporates, stops or leaves the map.
void simulateDroplet(Eigen::MatrixXd& m, const std::vector<BrushCell>& brush,
                     const HydraulicParams& p, double startX, double startY) {
    const double maxX = static_cast<double>(m.cols() - 1);
    const double maxY = static_cast<double>(m.rows() - 1);
    double px = startX, py = startY, dirX = 0.0, dirY = 0.0;
    double speed = 1.0, water = 1.0, sediment = 0.0;
    const double stopBelow = p.stopBelow / p.heightScale;

    for (int step = 0; step < p.maxLifetime; ++step) {
        const HeightAndGradient here = sample(m, px, py);

        dirX = dirX * p.inertia - here.gx * (1 - p.inertia);
        dirY = dirY * p.inertia - here.gy * (1 - p.inertia);
        const double len = std::hypot(dirX, dirY);
        if (len < 1e-12) return;  // perfectly flat: droplet stays put
        dirX /= len;
        dirY /= len;

        const double oldX = px, oldY = py;
        px += dirX;
        py += dirY;
        if (px < 0 || py < 0 || px >= maxX || py >= maxY) return;

        const double newHeight = sample(m, px, py).height;
        if (newHeight < stopBelow) return;  // reached the sea
        const double deltaH = newHeight - here.height;
        const double capacity = std::max(-deltaH * speed * water * p.sedimentCapacity, p.minCapacity);

        if (sediment > capacity || deltaH > 0) {
            const double amount = deltaH > 0 ? std::min(deltaH, sediment)
                                             : (sediment - capacity) * p.depositSpeed;
            sediment -= amount;
            deposit(m, oldX, oldY, amount);
        } else {
            const double amount = std::min((capacity - sediment) * p.erodeSpeed, -deltaH);
            erode(m, brush, static_cast<int>(oldX), static_cast<int>(oldY), amount);
            sediment += amount;
        }

        speed = std::sqrt(std::max(0.0, speed * speed - deltaH * p.gravity));
        water *= (1 - p.evaporateSpeed);
    }
}

} // namespace

Eigen::MatrixXd hydraulicErosion(const Eigen::MatrixXd& heightmap, const HydraulicParams& p,
                                 const ProgressCallback& progress) {
    if (heightmap.rows() < 3 || heightmap.cols() < 3)
        throw std::invalid_argument("hydraulicErosion: heightmap must be at least 3x3");
    if (p.heightScale <= 0.0 || p.erosionRadius < 1 || p.maxLifetime < 1)
        throw std::invalid_argument("hydraulicErosion: invalid parameters");

    Eigen::MatrixXd m = heightmap / p.heightScale;
    const std::vector<BrushCell> brush = makeBrush(p.erosionRadius);
    std::mt19937 rng(p.seed);
    std::uniform_real_distribution<double> rx(0.0, m.cols() - 1.0), ry(0.0, m.rows() - 1.0);

    const int reportEvery = std::max(1, p.droplets / kProgressSteps);
    for (int i = 0; i < p.droplets; ++i) {
        simulateDroplet(m, brush, p, rx(rng), ry(rng));
        if (progress && (i + 1) % reportEvery == 0) progress(double(i + 1) / p.droplets);
    }
    if (progress) progress(1.0);
    return m * p.heightScale;
}

} // namespace terrain
