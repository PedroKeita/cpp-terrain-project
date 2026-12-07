/**
 * @file MaterialWorld.cpp
 * @brief Material layers, powders and fluids (see MaterialWorld.h).
 *        Heat and reactions live in MaterialReactions.cpp.
 */

#include "terrain-generator/sandbox/MaterialWorld.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace terrain {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr float kDiagonal = 1.41421356f;
constexpr float kYieldSlope = 6.0f; ///< How fast the lava yield thickness drops with slope

/// 8 neighbours with their distance (sand uses all of them: rounder piles).
struct Offset {
    int dr, dc;
    float distance;
};
constexpr Offset kNeighbours[] = {{-1, 0, 1.0f},       {1, 0, 1.0f},       {0, -1, 1.0f},      {0, 1, 1.0f},
                                  {-1, -1, kDiagonal}, {-1, 1, kDiagonal}, {1, -1, kDiagonal}, {1, 1, kDiagonal}};

float brushWeight(double distance, double radius) {
    if (distance >= radius) return 0.0f;
    // Flat top for the inner half, smooth fall-off to the rim
    const double t = std::max(0.0, (distance - 0.5 * radius) / (0.5 * radius));
    return static_cast<float>(0.5 * (1.0 + std::cos(kPi * t)));
}

} // namespace

void MaterialWorld::Flux::resize(int rows, int cols) {
    for (Grid* g : {&left, &right, &up, &down}) g->setZero(rows, cols);
}

MaterialWorld::MaterialWorld(const Eigen::MatrixXd& rock, const MaterialParams& params) : m_params(params) {
    if (rock.rows() < 2 || rock.cols() < 2) throw std::invalid_argument("MaterialWorld: map must be at least 2x2");
    m_rock = rock.cast<float>().array();
    const int r = rows(), c = cols();
    for (Grid* g : {&m_glass, &m_ice, &m_sand, &m_ash, &m_lava, &m_water, &m_vegetation, &m_fire, &m_steam, &m_pressure,
                    &m_scratch, &m_ignitionPoint, &m_fertile, &m_moisture})
        g->setZero(r, c);
    m_temperature.setConstant(r, c, m_params.ambientTemperature);
    m_waterFlux.resize(r, c);
    m_lavaFlux.resize(r, c);
    seedVegetation();
}

const MaterialWorld::Grid& MaterialWorld::layer(Material m) const {
    switch (m) {
    case Material::Rock:       return m_rock;
    case Material::Sand:       return m_sand;
    case Material::Water:      return m_water;
    case Material::Lava:       return m_lava;
    case Material::Ice:        return m_ice;
    case Material::Glass:      return m_glass;
    case Material::Ash:        return m_ash;
    case Material::Vegetation: return m_vegetation;
    case Material::Fire:       return m_fire;
    case Material::Steam:      return m_steam;
    }
    return m_rock;
}

MaterialWorld::Grid& MaterialWorld::mutableLayer(Material m) {
    return const_cast<Grid&>(static_cast<const MaterialWorld*>(this)->layer(m));
}

float MaterialWorld::surface(int row, int col) const {
    return m_rock(row, col) + m_glass(row, col) + m_ice(row, col) + m_sand(row, col) + m_ash(row, col) +
           m_lava(row, col) + m_water(row, col);
}

float MaterialWorld::totalMass(Material m) const { return static_cast<float>(layer(m).cast<double>().sum()); }

Eigen::MatrixXd MaterialWorld::surfaceHeights() const {
    return (solids() + m_sand + m_ash + m_lava + m_water).cast<double>().matrix();
}

void MaterialWorld::add(Material m, double row, double col, double radius, float amount) {
    if (radius <= 0.0) return;
    Grid& g = mutableLayer(m);
    const int r0 = std::max(0, static_cast<int>(std::floor(row - radius)));
    const int r1 = std::min(rows() - 1, static_cast<int>(std::ceil(row + radius)));
    const int c0 = std::max(0, static_cast<int>(std::floor(col - radius)));
    const int c1 = std::min(cols() - 1, static_cast<int>(std::ceil(col + radius)));
    for (int r = r0; r <= r1; ++r)
        for (int c = c0; c <= c1; ++c) {
            const float w = brushWeight(std::hypot(r - row, c - col), radius);
            if (w <= 0.0f) continue;
            float v = g(r, c) + amount * w;
            if (m != Material::Rock) v = std::max(0.0f, v);
            if (m == Material::Vegetation || m == Material::Fire) v = std::min(1.0f, v);
            g(r, c) = v;
        }
}

void MaterialWorld::setRock(const Eigen::MatrixXd& rock) {
    if (rock.rows() != rows() || rock.cols() != cols())
        throw std::invalid_argument("MaterialWorld::setRock: size differs from the world");
    m_rock = rock.cast<float>().array();
}

void MaterialWorld::clearMaterials() {
    for (Grid* g : {&m_glass, &m_ice, &m_sand, &m_ash, &m_water, &m_lava, &m_fire, &m_steam, &m_pressure}) g->setZero();
    m_temperature.setConstant(m_params.ambientTemperature);
    m_waterFlux.resize(rows(), cols());
    m_lavaFlux.resize(rows(), cols());
}

void MaterialWorld::step(float dt) {
    if (!(dt > 0.0f)) throw std::invalid_argument("MaterialWorld::step: dt must be positive");
    const int substeps = std::max(1, static_cast<int>(std::ceil(dt / m_params.maxSubstep)));
    for (int i = 0; i < substeps; ++i) substep(dt / substeps);
}

void MaterialWorld::substep(float dt) {
    const Grid ground = solids();
    slidePowder(m_sand, ground, m_params.sandRepose);
    slidePowder(m_ash, ground + m_sand, m_params.ashRepose);
    const Grid bed = ground + m_sand + m_ash;
    flowFluid(m_lava, bed, m_lavaFlux, m_params.lavaFlow, m_params.lavaDamping, dt, m_params.lavaYield);
    flowFluid(m_water, bed + m_lava, m_waterFlux, m_params.waterFlow, m_params.waterDamping, dt);
    updateHeat(dt);
    react(dt);
    updateSteam(dt);
    updateMoisture(dt);
    growPlants(dt);
    if (m_params.filmSoak > 0.0f) {
        const float soak = m_params.filmSoak * dt;
        m_water = (m_water < m_params.filmDepth).select((m_water - soak).max(0.0f), m_water);
    }
}

void MaterialWorld::slidePowder(Grid& powder, const Grid& below, float repose) {
    // Each cell sends powder to lower neighbours whose slope exceeds the repose angle.
    // Transfers are gathered first (order independent), then applied: mass is conserved.
    const int R = rows(), C = cols();
    const Grid top = below + powder;
    m_scratch.setZero();
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            const float amount = powder(r, c);
            if (amount <= 0.0f) continue;
            float excess[8] = {};
            float sum = 0.0f, worst = 0.0f;
            for (int i = 0; i < 8; ++i) {
                const int nr = r + kNeighbours[i].dr, nc = c + kNeighbours[i].dc;
                if (nr < 0 || nr >= R || nc < 0 || nc >= C) continue;
                const float drop = top(r, c) - top(nr, nc) - repose * kNeighbours[i].distance;
                if (drop <= 0.0f) continue;
                excess[i] = drop;
                sum += drop;
                worst = std::max(worst, drop);
            }
            if (sum <= 0.0f) continue;
            const float move = std::min(amount, m_params.sandRate * worst * 0.5f);
            m_scratch(r, c) -= move;
            for (int i = 0; i < 8; ++i)
                if (excess[i] > 0.0f) m_scratch(r + kNeighbours[i].dr, c + kNeighbours[i].dc) += move * excess[i] / sum;
        }
    }
    powder = (powder + m_scratch).max(0.0f);
}

void MaterialWorld::flowFluid(Grid& depth, const Grid& base, Flux& f, float conductance, float damping, float dt,
                              float yield) {
    const int R = rows(), C = cols();
    const Grid level = base + depth;
    const float keep = std::exp(-damping * dt); // damping is per second: same feel at any step size
    const float gain = dt * conductance;

    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            const float h = level(r, c);
            float& fl = f.left(r, c);
            float& fr = f.right(r, c);
            float& fu = f.up(r, c);
            float& fd = f.down(r, c);
            fl = c > 0 ? std::max(0.0f, fl * keep + gain * (h - level(r, c - 1))) : 0.0f;
            fr = c < C - 1 ? std::max(0.0f, fr * keep + gain * (h - level(r, c + 1))) : 0.0f;
            fu = r > 0 ? std::max(0.0f, fu * keep + gain * (h - level(r - 1, c))) : 0.0f;
            fd = r < R - 1 ? std::max(0.0f, fd * keep + gain * (h - level(r + 1, c))) : 0.0f;
            // Never send more than the cell holds above the yield thickness
            const float out = (fl + fr + fu + fd) * dt;
            float movable = depth(r, c);
            if (yield > 0.0f) {
                // Bingham-like: the thickness needed to flow shrinks on steep ground
                float drop = 0.0f;
                if (c > 0) drop = std::max(drop, base(r, c) - base(r, c - 1));
                if (c < C - 1) drop = std::max(drop, base(r, c) - base(r, c + 1));
                if (r > 0) drop = std::max(drop, base(r, c) - base(r - 1, c));
                if (r < R - 1) drop = std::max(drop, base(r, c) - base(r + 1, c));
                movable = std::max(0.0f, movable - yield / (1.0f + kYieldSlope * drop));
            }
            if (out > movable) {
                const float scale = out > 0.0f ? movable / out : 0.0f;
                fl *= scale;
                fr *= scale;
                fu *= scale;
                fd *= scale;
            }
        }
    }
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            float in = 0.0f;
            if (c > 0) in += f.right(r, c - 1);
            if (c < C - 1) in += f.left(r, c + 1);
            if (r > 0) in += f.down(r - 1, c);
            if (r < R - 1) in += f.up(r + 1, c);
            const float out = f.left(r, c) + f.right(r, c) + f.up(r, c) + f.down(r, c);
            depth(r, c) = std::max(0.0f, depth(r, c) + dt * (in - out));
        }
    }
}

} // namespace terrain
