/**
 * Integration tests: the path a user takes through the app, without the GUI.
 * A sketch is generated into a terrain, written to disk in each export format and
 * read back; and a generated terrain is handed to the material sandbox.
 */

#include "terrain-generator/generation/LayeredTerrain.h"
#include "terrain-generator/output/HeightmapExport.h"
#include "terrain-generator/output/TerrainMesh.h"
#include "terrain-generator/sandbox/MaterialWorld.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

using namespace terrain;

namespace {

constexpr int kSize = 64;
constexpr int kRidgeCol = 16; ///< Mountain ridge drawn down this column
constexpr int kLakeCol = 46;  ///< Centre of the lake

/// A mountain ridge on the left and a lake on the right, like a quick user sketch.
SketchLayers ridgeAndLake() {
    SketchLayers l = SketchLayers::empty(kSize, kSize);
    for (int y = 12; y < 52; ++y) l.ridge(y, kRidgeCol) = 1.0;
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x)
            if ((y - 32) * (y - 32) + (x - kLakeCol) * (x - kLakeCol) < 8 * 8) l.water(y, x) = 1.0;
    return l;
}

LayeredParams fastParams() {
    LayeredParams p;
    p.erosionDensity = 0.3; // keep the test quick; erosion has its own tests
    return p;
}

std::string tempPath(const std::string& name) { return ::testing::TempDir() + "terrain_pipeline_" + name; }

std::string readAll(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// Reads a 16-bit binary PGM back into a matrix (rows x cols, big-endian samples).
Eigen::MatrixXd readPgm16(const std::string& path) {
    std::istringstream in(readAll(path));
    std::string magic;
    int cols = 0, rows = 0, maxval = 0;
    in >> magic >> cols >> rows >> maxval;
    in.get(); // the single whitespace after the header
    EXPECT_EQ(magic, "P5");
    EXPECT_EQ(maxval, 65535);
    Eigen::MatrixXd m(rows, cols);
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < cols; ++x) {
            const int hi = in.get(), lo = in.get();
            m(y, x) = (hi << 8) | lo;
        }
    EXPECT_TRUE(in.good()) << "PGM file is shorter than its header says";
    return m;
}

int countLinesStartingWith(const std::string& text, const std::string& prefix) {
    std::istringstream in(text);
    int n = 0;
    for (std::string line; std::getline(in, line);)
        if (line.rfind(prefix, 0) == 0) ++n;
    return n;
}

double meanAround(const Eigen::MatrixXd& m, int row, int col, int radius) {
    return m.block(row - radius, col - radius, 2 * radius + 1, 2 * radius + 1).mean();
}

class SketchToExport : public ::testing::Test {
protected:
    /// Generated once, on first use inside a test (generation is the slow part). A function-local
    /// static, so an exception during generation is reported by the test instead of before main().
    static const Eigen::MatrixXd& terrainMap() {
        static const Eigen::MatrixXd map = generateLayeredTerrain(ridgeAndLake(), fastParams());
        return map;
    }

    void TearDown() override {
        for (const char* name : {"map.pgm", "map.raw", "map.obj", "a.pgm", "b.pgm"})
            std::remove(tempPath(name).c_str());
    }
};

} // namespace

TEST_F(SketchToExport, PgmFileKeepsTheShapeOfTheSketch) {
    const std::string path = tempPath("map.pgm");
    writePgm16(path, terrainMap());

    const Eigen::MatrixXd file = readPgm16(path);
    ASSERT_EQ(file.rows(), kSize);
    ASSERT_EQ(file.cols(), kSize);
    // The drawn ridge is high and the drawn lake is low in the exported file too
    EXPECT_GT(meanAround(file, 32, kRidgeCol, 2), 2.0 * meanAround(file, 32, kLakeCol, 2));
    EXPECT_EQ(file.maxCoeff(), 65535.0);
    EXPECT_EQ(file.minCoeff(), 0.0);
}

TEST_F(SketchToExport, RawFileHasTwoBytesPerCellAndNoHeader) {
    const std::string path = tempPath("map.raw");
    writeRaw16(path, terrainMap());
    EXPECT_EQ(readAll(path).size(), static_cast<std::size_t>(kSize) * kSize * 2);
}

TEST_F(SketchToExport, ObjFileHasOneVertexPerCellAndTwoTrianglesPerQuad) {
    const std::string path = tempPath("map.obj");
    writeObj(path, buildTerrainMesh(terrainMap()));

    const std::string obj = readAll(path);
    EXPECT_EQ(countLinesStartingWith(obj, "v "), kSize * kSize);
    EXPECT_EQ(countLinesStartingWith(obj, "vn "), kSize * kSize);
    EXPECT_EQ(countLinesStartingWith(obj, "f "), 2 * (kSize - 1) * (kSize - 1));
}

TEST_F(SketchToExport, SameSketchAndSeedGiveByteIdenticalFiles) {
    // Users share a sketch + seed to get the same map: the export must be reproducible
    const Eigen::MatrixXd again = generateLayeredTerrain(ridgeAndLake(), fastParams());
    writePgm16(tempPath("a.pgm"), terrainMap());
    writePgm16(tempPath("b.pgm"), again);
    EXPECT_EQ(readAll(tempPath("a.pgm")), readAll(tempPath("b.pgm")));
}

TEST_F(SketchToExport, WaterPouredOnTheGeneratedTerrainRunsIntoTheDrawnLake) {
    // Generation -> sandbox: water poured on the mountain slope ends up in the lake basin
    MaterialWorld world(terrainMap());
    world.add(Material::Water, 32, kRidgeCol + 6, 3.0, 3.0f);
    const float poured = world.totalMass(Material::Water);
    for (int i = 0; i < 300; ++i) world.step(1.0f / 30.0f); // 10 s

    const MaterialWorld::Grid& water = world.layer(Material::Water);
    const float inLake = water.block(24, kLakeCol - 8, 17, 17).sum();
    const float onSlope = water.block(24, kRidgeCol, 17, 12).sum();
    EXPECT_GT(inLake, onSlope);
    EXPECT_GT(world.totalMass(Material::Water), 0.5f * poured); // little lost to soaking
}
