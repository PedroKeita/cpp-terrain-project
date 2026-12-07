/**
 * @file TerrainGenerator.cpp
 * @brief Implementation of TerrainGenerator class for reconstructing
 *        surfaces from gradient fields using the Poisson equation.
 *
 * The algorithm integrates a field of partial derivatives m_dx and m_dy
 * reconstructing the original surface Z(x, y) by solving:
 *
 *      ∆Z = div(gradient field)
 *
 * where the right-hand side is calculated through finite differences of the gradient.
 */

#include "terrain-generator/generation/TerrainGenerator.h"
#include <Eigen/SparseCholesky>
#include <stdexcept>

/**
 * @brief Generates a height matrix by solving the Poisson equation for the gradient field.
 *
 * The function reconstructs the height map from the derivative fields m_dx and m_dy.
 * The process works in three stages:
 *
 *  1. Assembly of vector b: edge-based divergence of the gradient field.
 *  2. Construction of the discrete Laplacian matrix using finite differences.
 *  3. Solving the anchored system -L * Z = -b with sparse Cholesky (LDLT).
 *
 * @return Eigen::MatrixXd Matrix (h × w) with reconstructed heights.
 *
 * @note This method solves a large sparse system, therefore it is efficient
 *       for large terrains.
 */
Eigen::MatrixXd TerrainGenerator::generate() {
    int h = m_dx.rows(); ///< Number of rows in the map
    int w = m_dx.cols(); ///< Number of columns in the map
    int n = h * w;       ///< Total number of variables in the system

    // -------------------------------------------------------------------------
    //  Assemble vector 'b' containing the divergence of the gradient field
    // -------------------------------------------------------------------------

    Eigen::VectorXd b(n);
    b.setZero();

    /**
     * Edge-based divergence, consistent with the Laplacian below:
     *
     *   (L z)_i = sum_j (z_j - z_i)  ~=  sum_j g_ij
     *
     * where g_ij is the gradient averaged over the edge i -> j, signed by
     * direction. Only existing neighbours contribute, which is exactly the
     * Neumann boundary condition used by L (no artificial border error).
     */
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double sum = 0.0;
            if (x < w - 1) sum += (m_dx(y, x) + m_dx(y, x + 1)) / 2.0;
            if (x > 0) sum -= (m_dx(y, x) + m_dx(y, x - 1)) / 2.0;
            if (y < h - 1) sum += (m_dy(y, x) + m_dy(y + 1, x)) / 2.0;
            if (y > 0) sum -= (m_dy(y, x) + m_dy(y - 1, x)) / 2.0;
            b(y * w + x) = sum;
        }
    }

    // -------------------------------------------------------------------------
    // Construction of the sparse Laplacian matrix (5-diagonal)
    // -------------------------------------------------------------------------

    typedef Eigen::Triplet<double> T;
    std::vector<T> triplets;
    triplets.reserve(5 * static_cast<std::size_t>(n)); ///< Each cell contributes up to 5 values

    /**
     * For each cell, we connect:
     *
     *  - Left
     *  - Right
     *  - Up
     *  - Down
     *
     * And at the own index we place the negative value of the neighbor count:
     *
     *      L(i,i) = -deg(i)
     */
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            int neighbors = 0;

            if (x > 0) {
                triplets.push_back(T(i, i - 1, 1.0));
                neighbors++;
            }
            if (x < w - 1) {
                triplets.push_back(T(i, i + 1, 1.0));
                neighbors++;
            }
            if (y > 0) {
                triplets.push_back(T(i, i - w, 1.0));
                neighbors++;
            }
            if (y < h - 1) {
                triplets.push_back(T(i, i + w, 1.0));
                neighbors++;
            }

            triplets.push_back(T(i, i, -static_cast<double>(neighbors)));
        }
    }

    Eigen::SparseMatrix<double> L(n, n);
    L.setFromTriplets(triplets.begin(), triplets.end());

    // -------------------------------------------------------------------------
    // Solve (-L) z = -b
    //
    // With Neumann borders L is singular (z is defined only up to a constant)
    // and negative semi-definite. We negate it to get a positive semi-definite
    // system and anchor pixel 0 (z(0) ~ 0) by adding 1 to its diagonal, which
    // makes the matrix SPD so a sparse Cholesky (LDLT) solve is exact.
    // -------------------------------------------------------------------------
    Eigen::SparseMatrix<double> A = -L;
    A.coeffRef(0, 0) += 1.0;

    Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> solver;
    solver.compute(A);
    if (solver.info() != Eigen::Success) throw std::runtime_error("TerrainGenerator::generate: factorization failed");
    Eigen::VectorXd z = solver.solve(-b);
    if (solver.info() != Eigen::Success) throw std::runtime_error("TerrainGenerator::generate: solve failed");

    // -------------------------------------------------------------------------
    // Convert the solution vector to h × w matrix
    // -------------------------------------------------------------------------
    Eigen::MatrixXd result(h, w);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) result(y, x) = z(y * w + x);

    return result;
}