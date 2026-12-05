/**
 * @file FirstPerson.cpp
 * @brief Player physics, fleeing animals and flower picking (see FirstPerson.h).
 */

#include "../../include/terrain-generator/FirstPerson.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace terrain {
namespace {

constexpr float kSwimDepth = 0.6f;      ///< Fraction of eye height submerged while swimming
constexpr float kSheepSpeed = 0.12f;
constexpr float kDeerSpeed = 0.22f;
constexpr float kAnimalMargin = 0.02f;  ///< Animals keep this far from the map edge
constexpr float kPi = 3.14159265358979f;

Eigen::Vector2f rotated(const Eigen::Vector2f& v, float angle) {
    const float c = std::cos(angle), s = std::sin(angle);
    return {c * v.x() - s * v.y(), s * v.x() + c * v.y()};
}

} // namespace

float HeightField::at(float x, float y) const {
    if (cols < 2 || rows < 2) return z.empty() ? 0.0f : z.front();
    const float u = std::clamp((x + halfX) / (2.0f * halfX), 0.0f, 1.0f) * (cols - 1);
    const float v = std::clamp((halfY - y) / (2.0f * halfY), 0.0f, 1.0f) * (rows - 1);
    const int c0 = std::min(static_cast<int>(u), cols - 2), r0 = std::min(static_cast<int>(v), rows - 2);
    const float fu = u - c0, fv = v - r0;
    auto h = [&](int r, int c) { return z[static_cast<std::size_t>(r) * cols + c]; };
    const float top = h(r0, c0) + (h(r0, c0 + 1) - h(r0, c0)) * fu;
    const float bottom = h(r0 + 1, c0) + (h(r0 + 1, c0 + 1) - h(r0 + 1, c0)) * fu;
    return top + (bottom - top) * fv;
}

Eigen::Vector3f Walker::lookDirection() const {
    return {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
}

Walker spawnWalker(const HeightField& field, float waterZ) {
    Walker w;
    float best = std::numeric_limits<float>::max();
    for (int r = 0; r < field.rows; ++r) {
        for (int c = 0; c < field.cols; ++c) {
            const float ground = field.z[static_cast<std::size_t>(r) * field.cols + c];
            if (ground <= waterZ) continue;
            const float x = -field.halfX + c * 2.0f * field.halfX / std::max(field.cols - 1, 1);
            const float y = field.halfY - r * 2.0f * field.halfY / std::max(field.rows - 1, 1);
            const float d = x * x + y * y;
            if (d < best) {
                best = d;
                w.feet = {x, y, ground};
            }
        }
    }
    if (best == std::numeric_limits<float>::max()) w.feet = {0.0f, 0.0f, field.at(0.0f, 0.0f)};
    return w;
}

void stepWalker(Walker& w, const WalkInput& in, float dt, const HeightField& field, float waterZ,
                const WalkParams& p) {
    const Eigen::Vector2f forward(std::cos(w.yaw), std::sin(w.yaw));
    const Eigen::Vector2f right(std::sin(w.yaw), -std::cos(w.yaw));
    Eigen::Vector2f move = forward * in.forward + right * in.strafe;
    if (move.norm() > 1.0f) move.normalize();

    float speed = in.run ? p.runSpeed : p.walkSpeed;
    if (w.swimming) speed *= p.swimFactor;
    const Eigen::Vector2f xy = w.feet.head<2>() + move * speed * dt;
    w.feet.x() = std::clamp(xy.x(), -field.halfX + p.edgeMargin, field.halfX - p.edgeMargin);
    w.feet.y() = std::clamp(xy.y(), -field.halfY + p.edgeMargin, field.halfY - p.edgeMargin);

    if (in.jump && (w.grounded || w.swimming)) {
        w.vz = p.jumpSpeed;
        w.grounded = false;
    }
    w.vz -= p.gravity * dt;
    w.feet.z() += w.vz * dt;

    const float ground = field.at(w.feet.x(), w.feet.y());
    const float swimSurface = waterZ - p.eyeHeight * kSwimDepth;
    const bool deepWater = ground < swimSurface;
    const float floor = deepWater ? swimSurface : ground;
    if (w.feet.z() <= floor) {
        w.feet.z() = floor;
        w.vz = 0.0f;
        w.grounded = true;
    } else {
        w.grounded = false;
    }
    w.swimming = deepWater && w.feet.z() <= swimSurface + 1e-4f;
}

void stepWildlife(std::vector<DecorInstance>& animals, const Eigen::Vector2f& player, float dt,
                  const HeightField& field, float waterZ, float fleeRadius) {
    const float turns[] = {0.0f, kPi / 4, -kPi / 4, kPi / 2, -kPi / 2};
    for (DecorInstance& a : animals) {
        const Eigen::Vector2f pos(a.x, a.y);
        Eigen::Vector2f away = pos - player;
        const float dist = away.norm();
        if (dist >= fleeRadius) continue;
        away = dist > 1e-6f ? Eigen::Vector2f(away / dist) : Eigen::Vector2f(std::cos(a.yaw), std::sin(a.yaw));

        const float step = (a.kind == DecorKind::Deer ? kDeerSpeed : kSheepSpeed) * dt;
        for (float turn : turns) {
            const Eigen::Vector2f dir = rotated(away, turn);
            const Eigen::Vector2f next = pos + dir * step;
            if (std::abs(next.x()) > field.halfX - kAnimalMargin ||
                std::abs(next.y()) > field.halfY - kAnimalMargin)
                continue;
            const float ground = field.at(next.x(), next.y());
            if (ground <= waterZ) continue;
            a.x = next.x();
            a.y = next.y();
            a.z = ground;
            a.yaw = std::atan2(dir.y(), dir.x());
            break;
        }
    }
}

int pickFlowers(std::vector<DecorInstance>& flowers, const Walker& walker, float reach) {
    const Eigen::Vector2f feet = walker.feet.head<2>();
    const Eigen::Vector2f forward(std::cos(walker.yaw), std::sin(walker.yaw));
    const auto before = flowers.size();
    flowers.erase(std::remove_if(flowers.begin(), flowers.end(),
                                 [&](const DecorInstance& f) {
                                     const Eigen::Vector2f d = Eigen::Vector2f(f.x, f.y) - feet;
                                     return d.norm() <= reach && d.dot(forward) > 0.0f;
                                 }),
                  flowers.end());
    return static_cast<int>(before - flowers.size());
}

} // namespace terrain
