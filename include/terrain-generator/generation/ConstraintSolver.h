/**
 * @file ConstraintSolver.h
 * @brief Screened Poisson interpolation of sparse height constraints.
 */

#ifndef CONSTRAINTSOLVER_H
#define CONSTRAINTSOLVER_H

#include <Eigen/Core>

namespace terrain {

/// How the sparse system is solved.
enum class SolverMethod {
    Auto,      ///< Direct for small grids, Cascadic for large ones
    Direct,    ///< Sparse Cholesky (LDLT): exact, cost grows fast with size
    Cascadic   ///< Solve a half-resolution problem, upsample it as the initial guess for CG
};

/**
 * @brief Finds the smoothest surface that honours weighted height constraints.
 *
 * Minimises
 *   sum |grad z|^2 + sum_i w_i (z_i - t_i)^2 + screening * sum (z_i - baseLevel)^2
 *
 * which leads to the SPD sparse system (-L + W + screening*I) z = W t + screening*base,
 * solved exactly with sparse Cholesky. The screening term makes features decay
 * to @p baseLevel over roughly 1/sqrt(screening) cells.
 *
 * @param target Desired heights (only meaningful where weight > 0).
 * @param weight Non-negative constraint weights, same size as target.
 * @param screening Strength of the pull toward baseLevel (> 0).
 * @param baseLevel Height of unconstrained far-away terrain.
 * @param method Solver strategy; Auto switches to Cascadic above ~320 cells per side.
 * @throws std::invalid_argument on size mismatch, negative weights or screening <= 0.
 * @throws std::runtime_error if the factorisation fails.
 */
Eigen::MatrixXd solveConstrainedSurface(const Eigen::MatrixXd& target,
                                        const Eigen::MatrixXd& weight,
                                        double screening,
                                        double baseLevel,
                                        SolverMethod method = SolverMethod::Auto);

} // namespace terrain

#endif // CONSTRAINTSOLVER_H
