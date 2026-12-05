/**
 * @file DistanceTransform.cpp
 * @brief Exact Euclidean distance transform in linear time.
 *
 * Reference: P. Felzenszwalb, D. Huttenlocher,
 * "Distance Transforms of Sampled Functions", Theory of Computing, 2012.
 */

#include "../../include/terrain-generator/DistanceTransform.h"

#include <cmath>
#include <limits>
#include <vector>

namespace terrain {
namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

/**
 * @brief 1D squared distance transform of sampled function f.
 * @return d[q] = min_p ((q - p)^2 + f[p])
 */
std::vector<double> squaredDistance1D(const std::vector<double>& f) {
    const int n = static_cast<int>(f.size());
    std::vector<double> d(n, kInf);
    std::vector<int> v(n);           // parabola vertex locations
    std::vector<double> z(n + 1);    // boundaries between parabolas
    int k = -1;

    for (int q = 0; q < n; ++q) {
        if (f[q] == kInf) continue;
        if (k < 0) {
            k = 0;
            v[0] = q;
            z[0] = -kInf;
            z[1] = kInf;
            continue;
        }
        // z[0] == -inf guarantees the loop stops at k == 0.
        double s = 0.0;
        while (true) {
            const int p = v[k];
            s = ((f[q] + q * q) - (f[p] + p * p)) / (2.0 * (q - p));
            if (s > z[k]) break;
            --k;
        }
        ++k;
        v[k] = q;
        z[k] = s;
        z[k + 1] = kInf;
    }

    if (k < 0) return d;  // no finite samples

    int j = 0;
    for (int q = 0; q < n; ++q) {
        while (z[j + 1] < q) ++j;
        const double diff = q - v[j];
        d[q] = diff * diff + f[v[j]];
    }
    return d;
}

} // namespace

Eigen::MatrixXd euclideanDistanceTransform(const MaskGrid& features) {
    const int rows = static_cast<int>(features.rows());
    const int cols = static_cast<int>(features.cols());
    Eigen::MatrixXd sq(rows, cols);

    // Pass 1: along columns (vertical)
    std::vector<double> buffer(rows);
    for (int x = 0; x < cols; ++x) {
        for (int y = 0; y < rows; ++y) buffer[y] = features(y, x) ? 0.0 : kInf;
        const std::vector<double> col = squaredDistance1D(buffer);
        for (int y = 0; y < rows; ++y) sq(y, x) = col[y];
    }

    // Pass 2: along rows (horizontal)
    std::vector<double> rowBuf(cols);
    Eigen::MatrixXd result(rows, cols);
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) rowBuf[x] = sq(y, x);
        const std::vector<double> row = squaredDistance1D(rowBuf);
        for (int x = 0; x < cols; ++x) result(y, x) = std::sqrt(row[x]);
    }
    return result;
}

} // namespace terrain
