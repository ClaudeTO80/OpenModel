/**
 * @file heat2d_kt_test.cpp
 * @brief Solution-level check of temperature-dependent conductivity k(T) = k (1 + kT T) on a Gmsh annulus (integration
 *        test, needs the Gmsh backend).
 *
 * Without a source, the Kirchhoff transform theta(T) = T + kT T^2 / 2 (with k = 1) is harmonic: in polar coordinates
 * theta(r) = theta_in + (theta_out - theta_in) ln(r / r_in) / ln(R / r_in). The exact T follows from the quadratic
 * T = (-1 + sqrt(1 + 2 kT theta)) / kT. The test compares every node of the mesh with this solution, and checks that
 * kT changes the answer by an amount well above the discretisation error, so that a solver ignoring kT would fail.
 */
#include <OpenModel/Heat2DGmsh.hpp>
#include <OpenModel/Heat2DMesh.hpp>

#include <gmsh.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

using namespace OpenModel::Heat2D;

namespace {

int g_failures = 0;

#define CHECK(cond)                                                                        \
    do {                                                                                   \
        if (!(cond)) {                                                                     \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " << #cond << "\n"; \
            ++g_failures;                                                                  \
        }                                                                                  \
    } while (0)

constexpr double R = 1.0;      // outer radius
constexpr double A_IN = 0.2;   // inner radius
constexpr double T_OUT = 0.0;  // outer temperature
constexpr double T_IN = 50.0;  // inner temperature
constexpr double KT = 0.01;    // k(T) = 1 + KT T

double theta(double T) { return T + 0.5 * KT * T * T; }

/** @brief Exact temperature at radius r of the annulus with k(T) = 1 + KT T and no source. */
double exactAt(double r) {
    const double thIn = theta(T_IN);
    const double thOut = theta(T_OUT);
    const double th = thIn + (thOut - thIn) * std::log(r / A_IN) / std::log(R / A_IN);
    return (-1.0 + std::sqrt(1.0 + 2.0 * KT * th)) / KT;
}

/** @brief Writes the annulus to a STEP file (OpenCASCADE kernel), as the other Gmsh tests do. */
void writeAnnulusStep(const std::string& path) {
    gmsh::initialize();
    gmsh::option::setNumber("General.Terminal", 0);
    gmsh::model::add("writer");
    const int outer = gmsh::model::occ::addDisk(0.0, 0.0, 0.0, R, R);
    const int inner = gmsh::model::occ::addDisk(0.0, 0.0, 0.0, A_IN, A_IN);
    std::vector<std::pair<int, int>> cut;
    std::vector<std::vector<std::pair<int, int>>> cutMap;
    gmsh::model::occ::cut({{2, outer}}, {{2, inner}}, cut, cutMap);
    gmsh::model::occ::synchronize();
    gmsh::write(path);
    gmsh::finalize();
}

/** @brief Solves the annulus with the given conductivity law; returns the mesh and the steady result. */
MeshResult solveAnnulus(const std::string& path, double size, bool withKt, TriangleMesh& mesh) {
    std::string err;
    mesh = meshPlanarStepGmsh(path, size, err);
    if (!err.empty()) {
        std::cerr << "meshing failed: " << err << "\n";
        ++g_failures;
        return {};
    }
    MeshModel model;
    if (withKt) model.conductivity = [](double, double, double T) { return 1.0 + KT * T; };
    else model.conductivity = [](double, double, double) { return 1.0; };
    OpenModel::Heat1D::Boundary outer;
    outer.kind = BoundaryKind::Temperature;
    outer.value = [](double) { return T_OUT; };
    OpenModel::Heat1D::Boundary inner;
    inner.kind = BoundaryKind::Temperature;
    inner.value = [](double) { return T_IN; };
    model.boundaries[1] = outer;
    model.boundaries[2] = inner;
    Options o;
    o.steady = true;
    return solveMesh(mesh, model, o);
}

/** @brief Largest nodal error against the exact solution, over the nodes inside the annulus. */
double maxError(const TriangleMesh& mesh, const MeshResult& r) {
    double worst = 0.0;
    for (std::size_t i = 0; i < mesh.nodes.size(); ++i) {
        const double rr = std::hypot(mesh.nodes[i][0], mesh.nodes[i][1]);
        if (rr < A_IN - 1e-12 || rr > R + 1e-12) continue;
        worst = std::max(worst, std::abs(r.temperatures[0][i] - exactAt(rr)));
    }
    return worst;
}

void testKtAnnulus() {
    const std::string path = "heat2d_kt_annulus.step";
    writeAnnulusStep(path);
    const double size = 0.025;

    TriangleMesh meshKt;
    const MeshResult withKt = solveAnnulus(path, size, true, meshKt);
    CHECK(withKt.error.empty());
    CHECK(withKt.converged);
    const double errKt = maxError(meshKt, withKt);

    TriangleMesh meshConst;
    const MeshResult constant = solveAnnulus(path, size, false, meshConst);
    CHECK(constant.converged);

    // Largest difference between the k(T) and the constant-k answers on the same nodes: must be far above the error.
    double effect = 0.0;
    for (std::size_t i = 0; i < meshKt.nodes.size() && i < constant.temperatures[0].size(); ++i)
        effect = std::max(effect, std::abs(withKt.temperatures[0][i] - constant.temperatures[0][i]));

    std::cout << "kT annulus: " << meshKt.nodes.size() << " nodes, max error " << errKt << " K, effect of kT " << effect
              << " K\n";
    CHECK(errKt < 0.05);
    CHECK(effect > 1.0);
}

}  // namespace

int main() {
    testKtAnnulus();
    if (g_failures == 0) std::cout << "heat2d_kt_test: all checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
