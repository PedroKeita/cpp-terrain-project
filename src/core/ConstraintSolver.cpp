/**
 * @file ConstraintSolver.cpp
 * @brief Screened Poisson constraint interpolation (see ConstraintSolver.h).
 */

#include "../../include/terrain-generator/ConstraintSolver.h"

#include <Eigen/SparseCholesky>
#include <stdexcept>
#include <vector>

namespace terrain {

Eigen::MatrixXd solveConstrainedSurface(const Eigen::MatrixXd& target,
                                        const Eigen::MatrixXd& weight,
                                        double screening,
                                        double baseLevel) {
    if (target.rows() != weight.rows() || target.cols() != weight.cols())
        throw std::invalid_argument("solveConstrainedSurface: target/weight size mismatch");
    if (target.size() == 0)
        throw std::invalid_argument("solveConstrainedSurface: empty input");
    if (screening <= 0.0)
        throw std::invalid_argument("solveConstrainedSurface: screening must be > 0");
    if (weight.minCoeff() < 0.0)
        throw std::invalid_argument("solveConstrainedSurface: weights must be >= 0");

    const int h = static_cast<int>(target.rows());
    const int w = static_cast<int>(target.cols());
    const int n = h * w;

    std::vector<Eigen::Triplet<double>> triplets;
    triplets.reserve(5 * static_cast<size_t>(n));
    Eigen::VectorXd rhs(n);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            int degree = 0;
            auto link = [&](int j) {
                triplets.emplace_back(i, j, -1.0);
                ++degree;
            };
            if (x > 0) link(i - 1);
            if (x < w - 1) link(i + 1);
            if (y > 0) link(i - w);
            if (y < h - 1) link(i + w);

            triplets.emplace_back(i, i, degree + weight(y, x) + screening);
            rhs(i) = weight(y, x) * target(y, x) + screening * baseLevel;
        }
    }

    Eigen::SparseMatrix<double> A(n, n);
    A.setFromTriplets(triplets.begin(), triplets.end());

    Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> solver(A);
    if (solver.info() != Eigen::Success)
        throw std::runtime_error("solveConstrainedSurface: factorization failed");
    const Eigen::VectorXd z = solver.solve(rhs);
    if (solver.info() != Eigen::Success)
        throw std::runtime_error("solveConstrainedSurface: solve failed");

    // z is stored row-major (i = y*w + x); map back into a column-major matrix.
    return Eigen::Map<const Eigen::Matrix<double, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>>(
        z.data(), h, w);
}

} // namespace terrain
