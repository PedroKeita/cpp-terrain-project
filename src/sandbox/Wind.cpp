#include "terrain-generator/sandbox/Wind.h"

#include <algorithm>
#include <cmath>

namespace terrain {

WindVector windFromDial(double degrees, float strength, float maxSpeed) {
    constexpr double kPi = 3.14159265358979323846;
    const double angle = degrees * kPi / 180.0;
    const Eigen::Vector2f world(static_cast<float>(-std::sin(angle)), static_cast<float>(-std::cos(angle)));
    const float speed = std::clamp(strength, 0.0f, 1.0f) * maxSpeed;
    return {world, Eigen::Vector2f(world.x(), -world.y()) * speed};
}

} // namespace terrain
