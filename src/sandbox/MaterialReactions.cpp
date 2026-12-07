/**
 * @file MaterialReactions.cpp
 * @brief Heat, phase changes, fire, steam explosions and starting vegetation
 *        for MaterialWorld (see MaterialWorld.h).
 */

#include "terrain-generator/sandbox/MaterialWorld.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace terrain {
namespace {

constexpr float kHot = 0.05f;              ///< Lava thicker than this pins the cell at lava temperature
constexpr float kWet = 0.02f;              ///< Water thicker than this stops fires
constexpr float kMeltLatent = 80.0f;       ///< Degrees absorbed per unit of ice melted
constexpr float kBoilLatent = 300.0f;      ///< Degrees absorbed per unit of water boiled
constexpr float kBlastTemperature = 600.0f;
constexpr float kMinFuel = 0.001f;
constexpr float kIgnitionFuel = 0.05f;

/// Deterministic value noise in [0, 1] (no RNG state: the same map always burns the same way).
float hash01(int x, int y) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xFFFFFF) / static_cast<float>(0xFFFFFF);
}

/// Smooth patches about `cell` cells wide.
float patchNoise(int r, int c, int cell) {
    const int r0 = r / cell, c0 = c / cell;
    const float fr = static_cast<float>(r % cell) / cell, fc = static_cast<float>(c % cell) / cell;
    const float sr = fr * fr * (3.0f - 2.0f * fr), sc = fc * fc * (3.0f - 2.0f * fc);
    const float top = hash01(c0, r0) + (hash01(c0 + 1, r0) - hash01(c0, r0)) * sc;
    const float bottom = hash01(c0, r0 + 1) + (hash01(c0 + 1, r0 + 1) - hash01(c0, r0 + 1)) * sc;
    return top + (bottom - top) * sr;
}

} // namespace

void MaterialWorld::seedVegetation() {
    const int R = rows(), C = cols();
    const float low = m_params.seaLevel + m_params.vegetationMinHeight;
    const float high = m_params.seaLevel + m_params.vegetationMaxHeight;
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            const float h = m_rock(r, c);
            float slope = 0.0f;
            if (c > 0) slope = std::max(slope, std::abs(h - m_rock(r, c - 1)));
            if (c < C - 1) slope = std::max(slope, std::abs(h - m_rock(r, c + 1)));
            if (r > 0) slope = std::max(slope, std::abs(h - m_rock(r - 1, c)));
            if (r < R - 1) slope = std::max(slope, std::abs(h - m_rock(r + 1, c)));
            const bool fertile = h > low && h < high && slope <= m_params.vegetationMaxSlope;
            m_vegetation(r, c) = fertile ? 1.0f : 0.0f;
            m_fertile(r, c) = fertile ? 1.0f : 0.0f;
            const float patchy = 0.6f * patchNoise(r, c, 6) + 0.4f * hash01(c, r);
            m_ignitionPoint(r, c) = m_params.igniteTemperature * (1.0f + m_params.flammabilitySpread * (patchy - 0.5f) * 2.0f);
        }
    }
}

void MaterialWorld::diffuse(Grid& field, float rate, float dt) {
    // Explicit 4-neighbour Laplacian with closed edges (nothing leaks off the map)
    const int R = rows(), C = cols();
    const float k = rate * dt;
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            const float v = field(r, c);
            float flow = 0.0f;
            if (c > 0) flow += field(r, c - 1) - v;
            if (c < C - 1) flow += field(r, c + 1) - v;
            if (r > 0) flow += field(r - 1, c) - v;
            if (r < R - 1) flow += field(r + 1, c) - v;
            m_scratch(r, c) = v + k * flow;
        }
    }
    field.swap(m_scratch);
}

void MaterialWorld::updateHeat(float dt) {
    // Sources first: lava and burning cover keep their cells hot
    m_temperature = (m_lava > kHot).select(m_params.lavaTemperature, m_temperature);
    m_temperature = m_temperature.max(m_fire * m_params.fireTemperature);
    diffuse(m_temperature, m_params.heatDiffusion, dt);
    advect(m_temperature, m_params.windHeat, dt);
    const float relax = 1.0f - std::exp(-m_params.heatLoss * dt);
    m_temperature += (m_params.ambientTemperature - m_temperature) * relax;
}

void MaterialWorld::advect(Grid& field, float strength, float dt) {
    // First-order upwind: each cell takes the value blowing in from upwind
    const float wx = m_wind.x() * strength * dt, wy = m_wind.y() * strength * dt;
    if (wx == 0.0f && wy == 0.0f) return;
    const int R = rows(), C = cols();
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            const float v = field(r, c);
            const int uc = wx > 0.0f ? std::max(c - 1, 0) : std::min(c + 1, C - 1);
            const int ur = wy > 0.0f ? std::max(r - 1, 0) : std::min(r + 1, R - 1);
            m_scratch(r, c) = v + std::abs(wx) * (field(r, uc) - v) + std::abs(wy) * (field(ur, c) - v);
        }
    }
    field.swap(m_scratch);
}

void MaterialWorld::updateMoisture(float dt) {
    m_moisture = (m_water > kWet).select(1.0f, m_moisture);
    diffuse(m_moisture, m_params.moistureSpread, dt);
    m_moisture *= std::exp(-m_params.moistureFade * dt);
}

void MaterialWorld::growPlants(float dt) {
    const int R = rows(), C = cols();
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            float& cover = m_vegetation(r, c);
            const bool dry = m_water(r, c) <= kWet && m_lava(r, c) <= 0.0f;
            if (m_fertile(r, c) > 0.0f && dry && m_fire(r, c) <= 0.0f && cover < 1.0f &&
                m_temperature(r, c) < m_params.igniteTemperature * 0.2f) {
                const float ash = std::min(1.0f, m_ash(r, c) / std::max(m_params.ashPerVegetation, 1e-3f));
                const float rate = (m_params.regrowRate + m_params.regrowWetRate * m_moisture(r, c)) *
                                   (1.0f + m_params.ashFertility * ash);
                cover = std::min(1.0f, cover + rate * dt);
            }
            // Roots crack a bare rock wall next to the forest; the grit slides down as sand
            if (m_vegetation(r, c) > 0.5f || m_params.rootWeathering <= 0.0f) continue;
            float rise = 0.0f, roots = 0.0f;
            // The wall is measured against direct neighbours; roots reach two cells in
            for (int k = 1; k <= 2; ++k) {
                const int nbr[4][2] = {{r, c - k}, {r, c + k}, {r - k, c}, {r + k, c}};
                for (const auto& n : nbr) {
                    if (n[0] < 0 || n[0] >= R || n[1] < 0 || n[1] >= C) continue;
                    if (k == 1) rise = std::max(rise, m_rock(r, c) - m_rock(n[0], n[1]));
                    roots = std::max(roots, m_vegetation(n[0], n[1]));
                }
            }
            if (rise > m_params.vegetationMaxSlope && roots > 0.5f && m_sand(r, c) < 0.05f) {
                const float crack = m_params.rootWeathering * roots * dt;
                m_rock(r, c) -= crack;
                m_sand(r, c) += crack;
            }
        }
    }
}

void MaterialWorld::updateSteam(float dt) {
    diffuse(m_steam, m_params.steamDiffusion, dt);
    advect(m_steam, 1.0f, dt);
    m_steam *= std::exp(-m_params.steamDecay * dt);
    m_pressure *= std::exp(-m_params.pressureRelease * dt);
}

void MaterialWorld::react(float dt) {
    for (int r = 0; r < rows(); ++r)
        for (int c = 0; c < cols(); ++c) reactCell(r, c, dt);
}

void MaterialWorld::quenchLava(int r, int c, float dt) {
    const float q = std::min({m_lava(r, c), m_water(r, c), m_params.quenchRate * dt});
    if (q <= 0.0f) return;
    m_lava(r, c) -= q;
    m_water(r, c) -= q;
    m_glass(r, c) += q;  // volcanic glass (hyaloclastite)
    m_steam(r, c) += q;
    m_steamReleased += q;
    m_pressure(r, c) += q;
    if (m_pressure(r, c) > m_params.explosionPressure) explode(r, c);
}

void MaterialWorld::reactCell(int r, int c, float dt) {
    float& T = m_temperature(r, c);
    float& water = m_water(r, c);

    if (m_lava(r, c) > 0.0f) {
        quenchLava(r, c, dt);
        const float crust = std::min(m_lava(r, c), m_params.lavaCooling * dt);
        m_lava(r, c) -= crust;
        m_rock(r, c) += crust;
    }
    if (T > m_params.sandMeltTemperature && m_sand(r, c) > 0.0f) {
        const float melt = std::min(m_sand(r, c), m_params.sandMeltRate * dt);
        m_sand(r, c) -= melt;
        m_glass(r, c) += melt;
    }
    if (T > 0.0f && m_ice(r, c) > 0.0f) {
        const float melt = std::min(m_ice(r, c), m_params.iceMeltRate * T * dt);
        m_ice(r, c) -= melt;
        water += melt;
        T -= melt * kMeltLatent;
    } else if (T < 0.0f && water > 0.0f) {
        const float freeze = std::min(water, m_params.freezeRate * -T * dt);
        water -= freeze;
        m_ice(r, c) += freeze;
    }
    if (T > 100.0f && water > 0.0f) {
        const float boil = std::min(water, m_params.boilRate * (T - 100.0f) * dt);
        water -= boil;
        m_steam(r, c) += boil;
        m_steamReleased += boil;
        T = std::max(100.0f, T - boil * kBoilLatent);
    }

    float& fire = m_fire(r, c);
    float& fuel = m_vegetation(r, c);
    if (water > kWet) {
        fire = 0.0f;  // doused
    } else if (fire > 0.0f) {
        const float burned = std::min(fuel, m_params.burnRate * dt);
        fuel -= burned;
        m_ash(r, c) += burned * m_params.ashPerVegetation;
        if (fuel <= kMinFuel) fire = std::max(0.0f, fire - m_params.fireDecay * dt);
    } else if (fuel > kIgnitionFuel && T > m_ignitionPoint(r, c)) {
        fire = 1.0f;
    }
}

void MaterialWorld::explode(int row, int col) {
    // Blast: dig a crater (lava first, then glass and rock), flash the water to steam,
    // and throw the dug volume out as ash on a ring around it.
    const float radius = m_params.explosionRadius;
    const int reach = static_cast<int>(std::ceil(2.0f * radius));
    float removed = 0.0f;
    int ringCells = 0;
    for (int r = std::max(0, row - reach); r <= std::min(rows() - 1, row + reach); ++r) {
        for (int c = std::max(0, col - reach); c <= std::min(cols() - 1, col + reach); ++c) {
            const float d = std::hypot(static_cast<float>(r - row), static_cast<float>(c - col));
            if (d > 2.0f * radius) continue;
            if (d > radius) {
                ++ringCells;
                continue;
            }
            const float w = 1.0f - d / radius;
            float dig = m_params.explosionDepth * w;
            for (Grid* layer : {&m_lava, &m_glass}) {
                const float take = std::min((*layer)(r, c), dig);
                (*layer)(r, c) -= take;
                dig -= take;
                removed += take;
            }
            m_rock(r, c) -= dig;
            removed += dig;
            const float flashed = m_water(r, c) * w;
            m_water(r, c) -= flashed;
            m_steam(r, c) += flashed;
            m_steamReleased += flashed;
            m_pressure(r, c) = 0.0f;
            m_temperature(r, c) = std::max(m_temperature(r, c), kBlastTemperature);
        }
    }
    if (ringCells > 0) {
        const float share = removed / ringCells;
        for (int r = std::max(0, row - reach); r <= std::min(rows() - 1, row + reach); ++r)
            for (int c = std::max(0, col - reach); c <= std::min(cols() - 1, col + reach); ++c) {
                const float d = std::hypot(static_cast<float>(r - row), static_cast<float>(c - col));
                if (d > radius && d <= 2.0f * radius) m_ash(r, c) += share;
            }
    }
    ++m_explosions;
}

} // namespace terrain
