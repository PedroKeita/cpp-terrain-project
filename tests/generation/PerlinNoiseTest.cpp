#include "terrain-generator/generation/PerlinNoise.h"

#include <cmath>
#include <gtest/gtest.h>

TEST(PerlinNoise, SameSeedIsDeterministic) {
    PerlinNoise a(7), b(7);
    for (int i = 0; i < 50; ++i) EXPECT_DOUBLE_EQ(a.noise(i * 0.37, i * 0.11), b.noise(i * 0.37, i * 0.11));
}

TEST(PerlinNoise, DifferentSeedsDiffer) {
    PerlinNoise a(1), b(2);
    int differences = 0;
    for (int i = 0; i < 50; ++i)
        if (std::abs(a.noise(i * 0.37, i * 0.11) - b.noise(i * 0.37, i * 0.11)) > 1e-9) ++differences;
    EXPECT_GT(differences, 25);
}

TEST(PerlinNoise, OctaveNoiseStaysBounded) {
    PerlinNoise n(3);
    for (int i = 0; i < 200; ++i) {
        const double v = n.octaveNoise(i * 0.13, i * 0.07, 4, 0.5);
        EXPECT_GE(v, -1.5);
        EXPECT_LE(v, 1.5);
    }
}

TEST(PerlinNoise, CopiesProduceIdenticalNoise) {
    const PerlinNoise original(11);
    // The copy is what is tested here
    const PerlinNoise copy = original; // NOLINT(performance-unnecessary-copy-initialization)
    EXPECT_DOUBLE_EQ(original.noise(1.3, 2.7), copy.noise(1.3, 2.7));
}
