#include "terrain-generator/output/HeightmapExport.h"

#include <cstdio>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace terrain;

namespace {

std::string tempPath(const std::string& name) { return ::testing::TempDir() + "terrain_export_" + name; }

std::string readAll(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

Eigen::MatrixXd ramp() {
    Eigen::MatrixXd m(2, 3);
    m << 0, 5, 10, 10, 5, 0;
    return m;
}

} // namespace

TEST(HeightmapExport, MapsRangeToFullSixteenBits) {
    const auto v = toUint16(ramp());
    ASSERT_EQ(v.size(), 6u);
    EXPECT_EQ(v[0], 0);
    EXPECT_EQ(v[1], 32768);
    EXPECT_EQ(v[2], 65535);
    EXPECT_EQ(v[3], 65535); // row-major: second row starts at index 3
}

TEST(HeightmapExport, FlatMapIsAllZeros) {
    for (auto s : toUint16(Eigen::MatrixXd::Constant(3, 3, 7.0))) EXPECT_EQ(s, 0);
}

TEST(HeightmapExport, RawIsLittleEndianWithoutHeader) {
    const std::string path = tempPath("a.raw");
    writeRaw16(path, ramp());
    const std::string bytes = readAll(path);
    ASSERT_EQ(bytes.size(), 12u);
    EXPECT_EQ(static_cast<unsigned char>(bytes[2]), 0x00); // 32768 = 0x8000, low byte first
    EXPECT_EQ(static_cast<unsigned char>(bytes[3]), 0x80);
    std::remove(path.c_str());
}

TEST(HeightmapExport, PgmHasHeaderAndBigEndianSamples) {
    const std::string path = tempPath("a.pgm");
    writePgm16(path, ramp());
    const std::string bytes = readAll(path);
    const std::string header = "P5\n3 2\n65535\n";
    ASSERT_EQ(bytes.substr(0, header.size()), header);
    EXPECT_EQ(bytes.size(), header.size() + 12);
    EXPECT_EQ(static_cast<unsigned char>(bytes[header.size() + 2]), 0x80); // high byte first
    std::remove(path.c_str());
}

TEST(HeightmapExport, ObjHasVerticesNormalsAndOneBasedFaces) {
    const TerrainMesh mesh = buildTerrainMesh(Eigen::MatrixXd::Zero(2, 2));
    const std::string path = tempPath("a.obj");
    writeObj(path, mesh);
    std::istringstream in(readAll(path));
    int v = 0, vn = 0, f = 0;
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("v ", 0) == 0) ++v;
        if (line.rfind("vn ", 0) == 0) ++vn;
        if (line.rfind("f ", 0) == 0) {
            ++f;
            EXPECT_EQ(line.find(" 0//"), std::string::npos); // never 0-based
        }
    }
    EXPECT_EQ(v, 4);
    EXPECT_EQ(vn, 4);
    EXPECT_EQ(f, 2);
    std::remove(path.c_str());
}

TEST(HeightmapExport, ReportsUnwritablePathsAndEmptyInput) {
    EXPECT_THROW(writeRaw16("/nonexistent-dir/x/y.raw", ramp()), std::runtime_error);
    EXPECT_THROW(toUint16(Eigen::MatrixXd()), std::invalid_argument);
    EXPECT_THROW(writeObj(tempPath("e.obj"), TerrainMesh{}), std::invalid_argument);
}

TEST(ExportFormatFromPath, PicksTheFormatFromTheExtension) {
    EXPECT_EQ(exportFormatFromPath("terrain.png"), ExportFormat::Png16);
    EXPECT_EQ(exportFormatFromPath("terrain.raw"), ExportFormat::Raw16);
    EXPECT_EQ(exportFormatFromPath("terrain.pgm"), ExportFormat::Pgm16);
    EXPECT_EQ(exportFormatFromPath("terrain.obj"), ExportFormat::Obj);
}

TEST(ExportFormatFromPath, IgnoresCaseAndDirectories) {
    EXPECT_EQ(exportFormatFromPath("C:/Maps/Island.PNG"), ExportFormat::Png16);
    EXPECT_EQ(exportFormatFromPath("/home/me/maps.v2/valley.Obj"), ExportFormat::Obj);
}

TEST(ExportFormatFromPath, RejectsUnknownOrMissingExtensions) {
    EXPECT_FALSE(exportFormatFromPath("terrain.jpg").has_value());
    EXPECT_FALSE(exportFormatFromPath("terrain").has_value());
    EXPECT_FALSE(exportFormatFromPath("maps.v2/terrain").has_value()); // the dot is in a folder name
    EXPECT_FALSE(exportFormatFromPath("").has_value());
}
