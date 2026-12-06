#include "terrain-generator/generation/ConstraintSolver.h"

#include <gtest/gtest.h>
#include <stdexcept>

using terrain::solveConstrainedSurface;

TEST(ConstraintSolver, NoConstraintsGivesBaseLevel) {
    const Eigen::MatrixXd zero = Eigen::MatrixXd::Zero(8, 12);
    const Eigen::MatrixXd z = solveConstrainedSurface(zero, zero, 0.01, 7.0);
    EXPECT_NEAR(z.minCoeff(), 7.0, 1e-9);
    EXPECT_NEAR(z.maxCoeff(), 7.0, 1e-9);
}

TEST(ConstraintSolver, StiffConstraintIsHonouredAndDecaysWithDistance) {
    const int n = 41;
    Eigen::MatrixXd target = Eigen::MatrixXd::Zero(n, n);
    Eigen::MatrixXd weight = Eigen::MatrixXd::Zero(n, n);
    target(20, 20) = 100.0;
    weight(20, 20) = 1e6;

    const Eigen::MatrixXd z = solveConstrainedSurface(target, weight, 0.01, 0.0);
    EXPECT_NEAR(z(20, 20), 100.0, 0.5);
    EXPECT_GT(z(20, 22), z(20, 26));
    EXPECT_GT(z(20, 26), z(20, 35));
    EXPECT_GE(z.minCoeff(), 0.0);
}

TEST(ConstraintSolver, IsSymmetricForSymmetricInput) {
    Eigen::MatrixXd target = Eigen::MatrixXd::Zero(15, 15);
    Eigen::MatrixXd weight = Eigen::MatrixXd::Zero(15, 15);
    target(7, 7) = 50.0;
    weight(7, 7) = 100.0;
    const Eigen::MatrixXd z = solveConstrainedSurface(target, weight, 0.05, 0.0);
    EXPECT_NEAR(z(7, 2), z(7, 12), 1e-9);
    EXPECT_NEAR(z(2, 7), z(7, 2), 1e-9);
}

TEST(ConstraintSolver, NonSquareGridIsMappedCorrectly) {
    Eigen::MatrixXd target = Eigen::MatrixXd::Zero(5, 20);
    Eigen::MatrixXd weight = Eigen::MatrixXd::Zero(5, 20);
    target(1, 17) = 10.0;
    weight(1, 17) = 1e6;
    const Eigen::MatrixXd z = solveConstrainedSurface(target, weight, 0.1, 0.0);
    Eigen::Index r, c;
    z.maxCoeff(&r, &c);
    EXPECT_EQ(r, 1);
    EXPECT_EQ(c, 17);
}

TEST(ConstraintSolver, RejectsInvalidInput) {
    const Eigen::MatrixXd a = Eigen::MatrixXd::Zero(4, 4);
    EXPECT_THROW(solveConstrainedSurface(a, Eigen::MatrixXd::Zero(3, 4), 0.1, 0), std::invalid_argument);
    EXPECT_THROW(solveConstrainedSurface(a, a, 0.0, 0), std::invalid_argument);
    EXPECT_THROW(solveConstrainedSurface(a, Eigen::MatrixXd::Constant(4, 4, -1), 0.1, 0), std::invalid_argument);
}

TEST(ConstraintSolver, CascadicMatchesDirectSolve) {
    const int n = 160;
    Eigen::MatrixXd target = Eigen::MatrixXd::Zero(n, n);
    Eigen::MatrixXd weight = Eigen::MatrixXd::Zero(n, n);
    for (int y = 30; y < 130; ++y) {  // a thin diagonal-ish ridge and a plateau
        target(y, 40 + y / 4) = 100.0;
        weight(y, 40 + y / 4) = 50.0;
    }
    target.block(20, 100, 30, 30).setConstant(45.0);
    weight.block(20, 100, 30, 30).setConstant(50.0);
    const double screening = 1.0 / (11.0 * 11.0);

    using terrain::SolverMethod;
    const Eigen::MatrixXd direct = solveConstrainedSurface(target, weight, screening, 8.0, SolverMethod::Direct);
    const Eigen::MatrixXd cascadic = solveConstrainedSurface(target, weight, screening, 8.0, SolverMethod::Cascadic);
    EXPECT_LT((direct - cascadic).cwiseAbs().maxCoeff(), 0.5);
}
