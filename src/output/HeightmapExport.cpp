/**
 * @file HeightmapExport.cpp
 * @brief RAW16 / PGM16 / OBJ writers (see HeightmapExport.h).
 */

#include "terrain-generator/output/HeightmapExport.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace terrain {

std::optional<ExportFormat> exportFormatFromPath(const std::string& path) {
    const std::size_t dot = path.find_last_of('.');
    const std::size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return std::nullopt;
    std::string ext = path.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    if (ext == "png") return ExportFormat::Png16;
    if (ext == "raw") return ExportFormat::Raw16;
    if (ext == "pgm") return ExportFormat::Pgm16;
    if (ext == "obj") return ExportFormat::Obj;
    return std::nullopt;
}

namespace {

constexpr double kMaxU16 = 65535.0;

std::ofstream openOrThrow(const std::string& path, std::ios::openmode mode) {
    std::ofstream out(path, mode);
    if (!out) throw std::runtime_error("Cannot open '" + path + "' for writing");
    return out;
}

void checkWritten(const std::ofstream& out, const std::string& path) {
    if (!out) throw std::runtime_error("Failed while writing '" + path + "'");
}

void requireNonEmpty(const Eigen::MatrixXd& heights) {
    if (heights.size() == 0) throw std::invalid_argument("Cannot export an empty heightmap");
}

} // namespace

std::vector<std::uint16_t> toUint16(const Eigen::MatrixXd& heights) {
    requireNonEmpty(heights);
    const double lo = heights.minCoeff();
    const double range = heights.maxCoeff() - lo;
    std::vector<std::uint16_t> out;
    out.reserve(static_cast<std::size_t>(heights.size()));
    for (int y = 0; y < heights.rows(); ++y)
        for (int x = 0; x < heights.cols(); ++x) {
            const double t = range > 0.0 ? (heights(y, x) - lo) / range : 0.0;
            out.push_back(static_cast<std::uint16_t>(std::lround(t * kMaxU16)));
        }
    return out;
}

void writeRaw16(const std::string& path, const Eigen::MatrixXd& heights) {
    const std::vector<std::uint16_t> samples = toUint16(heights);
    std::ofstream out = openOrThrow(path, std::ios::binary);
    for (std::uint16_t v : samples) {
        const char bytes[2] = {static_cast<char>(v & 0xFF), static_cast<char>(v >> 8)};
        out.write(bytes, 2);
    }
    checkWritten(out, path);
}

void writePgm16(const std::string& path, const Eigen::MatrixXd& heights) {
    const std::vector<std::uint16_t> samples = toUint16(heights);
    std::ofstream out = openOrThrow(path, std::ios::binary);
    out << "P5\n" << heights.cols() << ' ' << heights.rows() << "\n65535\n";
    for (std::uint16_t v : samples) {
        const char bytes[2] = {static_cast<char>(v >> 8), static_cast<char>(v & 0xFF)};
        out.write(bytes, 2);
    }
    checkWritten(out, path);
}

void writeObj(const std::string& path, const TerrainMesh& mesh) {
    if (mesh.vertices.empty() || mesh.indices.empty()) throw std::invalid_argument("Cannot export an empty mesh");
    std::ofstream out = openOrThrow(path, std::ios::out);
    out << "# cpp-terrain-project terrain mesh (Z up)\n";
    for (std::size_t i = 0; i < mesh.vertexCount(); ++i) {
        const float* v = &mesh.vertices[i * TerrainMesh::kFloatsPerVertex];
        out << "v " << v[0] << ' ' << v[1] << ' ' << v[2] << '\n';
    }
    for (std::size_t i = 0; i < mesh.vertexCount(); ++i) {
        const float* v = &mesh.vertices[i * TerrainMesh::kFloatsPerVertex];
        out << "vn " << v[3] << ' ' << v[4] << ' ' << v[5] << '\n';
    }
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        // OBJ indices are 1-based; vertex and normal share the same index
        const auto a = mesh.indices[i] + 1, b = mesh.indices[i + 1] + 1, c = mesh.indices[i + 2] + 1;
        out << "f " << a << "//" << a << ' ' << b << "//" << b << ' ' << c << "//" << c << '\n';
    }
    checkWritten(out, path);
}

} // namespace terrain
