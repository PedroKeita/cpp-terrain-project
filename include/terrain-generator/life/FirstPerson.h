/**
 * @file FirstPerson.h
 * @brief Walking on a generated terrain: player physics, fleeing animals, flower picking.
 *
 * World frame matches buildTerrainMesh: grid centred on the origin, row 0 at +Y, Z up.
 */

#ifndef FIRSTPERSON_H
#define FIRSTPERSON_H

#include "terrain-generator/life/Decorations.h"

#include <Eigen/Core>
#include <cstdint>
#include <vector>

namespace terrain {

/// World-space heights on a regular grid, queried with bilinear interpolation.
struct HeightField {
    std::vector<float> z;   ///< Row-major, row 0 = +Y edge
    int cols = 0, rows = 0;
    float halfX = 1.0f, halfY = 1.0f;

    bool contains(float x, float y) const { return x >= -halfX && x <= halfX && y >= -halfY && y <= halfY; }
    float at(float x, float y) const;  ///< Clamped to the grid edges
};

struct WalkParams {
    float eyeHeight = 0.03f;
    float walkSpeed = 0.09f;   ///< World units per second
    float runSpeed = 0.24f;
    float gravity = 0.6f;
    float jumpSpeed = 0.17f;
    float swimFactor = 0.5f;   ///< Speed multiplier in water
    float edgeMargin = 0.01f;  ///< Keeps the player inside the map
};

struct WalkInput {
    float forward = 0.0f;  ///< -1 (back) .. 1 (forward)
    float strafe = 0.0f;   ///< -1 (left) .. 1 (right)
    bool run = false;
    bool jump = false;
};

struct Walker {
    Eigen::Vector3f feet = Eigen::Vector3f::Zero();
    float yaw = 0.0f;    ///< Radians, 0 looks along +X
    float pitch = 0.0f;  ///< Radians, positive looks up
    float vz = 0.0f;
    bool grounded = true;
    bool swimming = false;

    Eigen::Vector3f eye(const WalkParams& p) const { return feet + Eigen::Vector3f(0, 0, p.eyeHeight); }
    Eigen::Vector3f lookDirection() const;
};

/// Places the walker on the land cell closest to the map centre (centre if all water).
Walker spawnWalker(const HeightField& field, float waterZ);

/// Advances the walker by dt seconds: movement, gravity, jumping, swimming, map bounds.
void stepWalker(Walker& walker, const WalkInput& input, float dt, const HeightField& field,
                float waterZ, const WalkParams& params = {});

/// Animals within fleeRadius run away from the player, staying on land and on the map.
void stepWildlife(std::vector<DecorInstance>& animals, const Eigen::Vector2f& player, float dt,
                  const HeightField& field, float waterZ, float fleeRadius = 0.15f);

/**
 * @brief Removes flowers within reach in front of the walker.
 * @return Number of flowers picked.
 */
int pickFlowers(std::vector<DecorInstance>& flowers, const Walker& walker, float reach = 0.05f);

} // namespace terrain

#endif // FIRSTPERSON_H
