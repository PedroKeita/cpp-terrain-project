/**
 * @file HeightmapExport.h
 * @brief Writes heightmaps/meshes in formats game engines and DCC tools import.
 */

#ifndef HEIGHTMAPEXPORT_H
#define HEIGHTMAPEXPORT_H

#include "terrain-generator/output/TerrainMesh.h"

#include <Eigen/Core>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace terrain {

/// File formats the app can export.
enum class ExportFormat { Png16, Raw16, Pgm16, Obj };

/// Format from the file extension (case-insensitive); empty when it is not one we write.
std::optional<ExportFormat> exportFormatFromPath(const std::string& path);

/**
 * @brief Linearly maps heights to the full 16-bit range (min -> 0, max -> 65535).
 * @return Row-major samples (index = y * cols + x). A flat map yields all zeros.
 */
std::vector<std::uint16_t> toUint16(const Eigen::MatrixXd& heights);

/// Raw 16-bit little-endian, row-major, no header (Unity "Import Raw", Windows byte order).
void writeRaw16(const std::string& path, const Eigen::MatrixXd& heights);

/// Binary 16-bit PGM (P5, maxval 65535, big-endian as the format requires).
void writePgm16(const std::string& path, const Eigen::MatrixXd& heights);

/// Wavefront OBJ with vertex normals (Blender, most DCC tools).
void writeObj(const std::string& path, const TerrainMesh& mesh);

} // namespace terrain

#endif // HEIGHTMAPEXPORT_H
