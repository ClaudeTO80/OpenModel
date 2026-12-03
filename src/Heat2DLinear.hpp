#pragma once

/**
 * @file Heat2DLinear.hpp
 * @brief Internal linear algebra shared by the Heat2D solvers: a row-wise sparse matrix, its products, and the
 *        conjugate-gradient solve with Dirichlet rows. Not part of the public API.
 */

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace OpenModel::Heat2D::detail {

/** @brief Sparse symmetric-in-structure matrix stored by rows. */
struct Sparse {
    std::vector<std::map<int, double>> rows;

    Sparse() = default;
    explicit Sparse(std::size_t n) : rows(n) {}

    void add(int i, int j, double v) { rows[static_cast<std::size_t>(i)][j] += v; }
};

/** @brief a * A + b * B. */
inline Sparse combine(const Sparse& A, double a, const Sparse& B, double b) {
    Sparse C(A.rows.size());
    for (std::size_t i = 0; i < A.rows.size(); ++i) {
        for (const auto& [j, v] : A.rows[i]) C.rows[i][j] += a * v;
        for (const auto& [j, v] : B.rows[i]) C.rows[i][j] += b * v;
    }
    return C;
}

/** @brief y = A x. */
inline std::vector<double> multiply(const Sparse& A, const std::vector<double>& x) {
    std::vector<double> y(A.rows.size(), 0.0);
    for (std::size_t i = 0; i < A.rows.size(); ++i) {
        double s = 0.0;
        for (const auto& [j, v] : A.rows[i]) s += v * x[static_cast<std::size_t>(j)];
        y[i] = s;
    }
    return y;
}

/**
 * @brief Solves A x = b for the symmetric positive-definite matrix, after the fixed nodes are imposed.
 *
 * The fixed nodes are eliminated: their rows are dropped and their columns move to the right-hand side, so the system
 * stays symmetric. The free rows are flattened once into arrays, which makes each product of the conjugate-gradient
 * loop a sweep over contiguous data. A is read, not copied or modified. The preconditioner is Jacobi.
 */
inline bool solveFixed(const Sparse& A, std::vector<double> b, const std::vector<char>& fixed,
                       const std::vector<double>& fixedValue, std::vector<double>& x, std::string& err) {
    const std::size_t n = A.rows.size();

    std::vector<std::size_t> start(n + 1, 0);
    std::vector<std::size_t> col;
    std::vector<double> val;
    std::vector<double> diag(n, 1.0);
    for (std::size_t i = 0; i < n; ++i) {
        start[i] = col.size();
        if (fixed[i]) {
            b[i] = fixedValue[i];
            continue;
        }
        bool hasDiagonal = false;
        for (const auto& [jj, v] : A.rows[i]) {
            const std::size_t j = static_cast<std::size_t>(jj);
            if (fixed[j]) {
                b[i] -= v * fixedValue[j];
            } else {
                col.push_back(j);
                val.push_back(v);
                if (j == i) {
                    hasDiagonal = true;
                    diag[i] = v;
                }
            }
        }
        if (!hasDiagonal || !(diag[i] > 0.0)) {
            err = "the linear system is singular: the temperature level is not fixed";
            return false;
        }
    }
    start[n] = col.size();

    // Unknowns are the free nodes; fixed nodes are zero in the working vectors and are restored at the end.
    x.resize(n, 0.0);
    std::vector<double> u(n, 0.0), r(n, 0.0), z(n, 0.0), p(n, 0.0), Ap(n, 0.0);
    const auto apply = [&](const std::vector<double>& v, std::vector<double>& y) {
        for (std::size_t i = 0; i < n; ++i) {
            double s = 0.0;
            for (std::size_t k = start[i]; k < start[i + 1]; ++k) s += val[k] * v[col[k]];
            y[i] = s;
        }
    };
    for (std::size_t i = 0; i < n; ++i) {
        if (!fixed[i]) u[i] = x[i];
    }
    apply(u, Ap);
    double bnorm = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        bnorm += b[i] * b[i];
        if (!fixed[i]) r[i] = b[i] - Ap[i];
    }
    bnorm = std::sqrt(bnorm);
    if (bnorm == 0.0) bnorm = 1.0;

    for (std::size_t i = 0; i < n; ++i) z[i] = r[i] / diag[i];
    p = z;
    double rz = 0.0;
    for (std::size_t i = 0; i < n; ++i) rz += r[i] * z[i];

    const auto finish = [&]() {
        for (std::size_t i = 0; i < n; ++i) x[i] = fixed[i] ? fixedValue[i] : u[i];
    };
    const int maxIterations = static_cast<int>(20 * n + 1000);
    for (int it = 0; it < maxIterations; ++it) {
        double rnorm = 0.0;
        for (std::size_t i = 0; i < n; ++i) rnorm += r[i] * r[i];
        if (std::sqrt(rnorm) <= 1e-13 * bnorm) {
            finish();
            return true;
        }

        apply(p, Ap);
        double pAp = 0.0;
        for (std::size_t i = 0; i < n; ++i) pAp += p[i] * Ap[i];
        if (!(pAp > 0.0)) {
            err = "the linear system is not positive definite";
            return false;
        }
        const double alpha = rz / pAp;
        for (std::size_t i = 0; i < n; ++i) {
            u[i] += alpha * p[i];
            r[i] -= alpha * Ap[i];
        }
        for (std::size_t i = 0; i < n; ++i) z[i] = r[i] / diag[i];
        double rzNew = 0.0;
        for (std::size_t i = 0; i < n; ++i) rzNew += r[i] * z[i];
        const double beta = rzNew / rz;
        rz = rzNew;
        for (std::size_t i = 0; i < n; ++i) p[i] = z[i] + beta * p[i];
    }
    err = "the linear solver did not converge";
    return false;
}

} // namespace OpenModel::Heat2D::detail
