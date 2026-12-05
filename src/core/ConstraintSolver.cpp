/**
 * @file ConstraintSolver.cpp
 * @brief Screened Poisson constraint interpolation (see ConstraintSolver.h).
 */

#include "../../include/terrain-generator/ConstraintSolver.h"

#include "../../include/terrain-generator/NoiseFields.h"

#include <Eigen/IterativeLinearSolvers>
#include <Eigen/SparseCholesky>
#include <algorithm>
#include <stdexcept>
#include <vector>

namespace terrain {

namespace {

constexpr int kDirectSolveLimit = 320;     ///< Max cells per side solved directly in Auto mode
constexpr int kMinCascadeSize = 8;         ///< Below this the cascade bottoms out with LDLT
constexpr double kCgTolerance = 1e-7;
constexpr int kCgMaxIterations = 4000;

using RowMajorMatrix = Eigen::Matrix<double, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>;

struct System {
    Eigen::SparseMatrix<double> A;
    Eigen::VectorXd rhs;
};

/// (-L + W + screening*I) z = W t + screening*base, with z stored row-major (i = y*w + x).
System assemble(const Eigen::MatrixXd& target, const Eigen::MatrixXd& weight,
                double screening, double baseLevel) {
    const int h = static_cast<int>(target.rows());
    const int w = static_cast<int>(target.cols());
    const int n = h * w;
    std::vector<Eigen::Triplet<double>> triplets;
    triplets.reserve(5 * static_cast<size_t>(n));
    System sys{Eigen::SparseMatrix<double>(n, n), Eigen::VectorXd(n)};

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
            sys.rhs(i) = weight(y, x) * target(y, x) + screening * baseLevel;
        }
    }
    sys.A.setFromTriplets(triplets.begin(), triplets.end());
    return sys;
}

Eigen::MatrixXd toGrid(const Eigen::VectorXd& z, int h, int w) {
    return Eigen::Map<const RowMajorMatrix>(z.data(), h, w);
}

Eigen::VectorXd toVector(const Eigen::MatrixXd& grid) {
    const RowMajorMatrix rm = grid;
    return Eigen::Map<const Eigen::VectorXd>(rm.data(), rm.size());
}

Eigen::MatrixXd solveDirect(const System& sys, int h, int w) {
    Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> solver(sys.A);
    if (solver.info() != Eigen::Success)
        throw std::runtime_error("solveConstrainedSurface: factorization failed");
    const Eigen::VectorXd z = solver.solve(sys.rhs);
    if (solver.info() != Eigen::Success)
        throw std::runtime_error("solveConstrainedSurface: solve failed");
    return toGrid(z, h, w);
}

Eigen::MatrixXd solveCascadic(const Eigen::MatrixXd& target, const Eigen::MatrixXd& weight,
                              double screening, double baseLevel, const System& sys) {
    const int h = static_cast<int>(target.rows());
    const int w = static_cast<int>(target.cols());
    const int ch = (h + 1) / 2, cw = (w + 1) / 2;
    const double ratio = static_cast<double>(std::max(h, w) - 1) / (std::max(ch, cw) - 1);

    // Coarse problem: weighted-average targets; weights and screening scale with cell area
    const Eigen::MatrixXd coarseWeight = resampleBilinear(weight, ch, cw);
    const Eigen::MatrixXd weightedTarget = resampleBilinear(weight.cwiseProduct(target), ch, cw);
    const Eigen::MatrixXd coarseTarget =
        (coarseWeight.array() > 0.0).select(weightedTarget.array() / coarseWeight.array(), 0.0).matrix();
    const Eigen::MatrixXd coarse = solveConstrainedSurface(
        coarseTarget, coarseWeight * ratio * ratio, screening * ratio * ratio, baseLevel, SolverMethod::Auto);

    Eigen::ConjugateGradient<Eigen::SparseMatrix<double>, Eigen::Lower | Eigen::Upper> cg;
    cg.setTolerance(kCgTolerance);
    cg.setMaxIterations(kCgMaxIterations);
    cg.compute(sys.A);
    const Eigen::VectorXd z = cg.solveWithGuess(sys.rhs, toVector(resampleBilinear(coarse, h, w)));
    if (cg.info() != Eigen::Success) return solveDirect(sys, h, w);  // safety net
    return toGrid(z, h, w);
}

} // namespace

Eigen::MatrixXd solveConstrainedSurface(const Eigen::MatrixXd& target,
                                        const Eigen::MatrixXd& weight,
                                        double screening,
                                        double baseLevel,
                                        SolverMethod method) {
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
    const int side = std::max(h, w);
    const System sys = assemble(target, weight, screening, baseLevel);

    const bool cascade = side > kMinCascadeSize &&
                         (method == SolverMethod::Cascadic ||
                          (method == SolverMethod::Auto && side > kDirectSolveLimit));
    return cascade ? solveCascadic(target, weight, screening, baseLevel, sys) : solveDirect(sys, h, w);
}

} // namespace terrain
