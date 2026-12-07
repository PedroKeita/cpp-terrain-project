/**
 * @file UiConstants.h
 * @brief Tunables shared by the main window's logic and layout code.
 */

#ifndef UICONSTANTS_H
#define UICONSTANTS_H

namespace ui {

constexpr int kTerrainSize = 384;      ///< Preview resolution: ~1 s per generation
constexpr int kErosionSteps = 10;      ///< Slider steps per 1.0 erosion density
constexpr int kErosionMax = 30;        ///< Slider max (3.0 droplets per cell)
constexpr int kErosionDefault = 10;
constexpr int kDefaultBrushSize = 6;
constexpr int kMaxBrushSize = 40;
constexpr int kLiveDelayMs = 300;      ///< Debounce between stroke end and regeneration
constexpr int kDefaultSunAzimuth = 135;
constexpr int kRailIconSize = 22;
constexpr int kBarIconSize = 18;
constexpr int kWindSteps = 10;         ///< Wind slider steps
constexpr float kMaxWind = 8.0f;       ///< Cells per second at full strength
constexpr int kDefaultWindAngle = 90;  ///< Dial degrees

} // namespace ui

#endif // UICONSTANTS_H
