/**
 * @file heat2d_gmsh_test.cpp
 * @brief Steady conduction on a Gmsh triangle mesh of an annulus, against the exact radial solution.
 *
 * Outer circle R = 1 at 0, inner circle a = 0.2 at 50, uniform source q = 1, k = 1, thickness 1. The exact solution is
 * u(r) = -r^2/4 + A ln r + B with A = (Th + (a^2 - R^2)/4) / ln(a/R) and B = R^2/4 - A ln R. The boundary is curved, so
 * the mesh is conforming: the error must fall as the element size falls, not stall as it does for a staircase boundary.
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

constexpr double R = 1.0;
constexpr double A_IN = 0.2;
constexpr double TH = 50.0;

/** @brief Exact radial solution at radius r. */
double exactAt(double r) {
    const double A = (TH + (A_IN * A_IN - R * R) / 4.0) / std::log(A_IN / R);
    const double B = R * R / 4.0 - A * std::log(R);
    return -r * r / 4.0 + A * std::log(r) + B;
}

/** @brief Solves on the annulus of element size h and returns the largest nodal error, or a negative value on failure. */
double maxError(double h, std::size_t& nodes) {
    std::string err;
    const TriangleMesh mesh = meshAnnulusGmsh(R, A_IN, h, err);
    if (!err.empty() || mesh.nodes.empty()) {
        std::cerr << "mesh failed: " << err << "\n";
        return -1.0;
    }
    MeshModel model;
    model.conductivity = [](double, double, double) { return 1.0; };
    model.source = [](double, double, double) { return 1.0; };
    OpenModel::Heat1D::Boundary outer;
    outer.kind = BoundaryKind::Temperature;
    outer.value = [](double) { return 0.0; };
    OpenModel::Heat1D::Boundary inner;
    inner.kind = BoundaryKind::Temperature;
    inner.value = [](double) { return TH; };
    model.boundaries[1] = outer;
    model.boundaries[2] = inner;
    Options o;
    o.steady = true;
    const MeshResult r = solveMesh(mesh, model, o);
    if (!r.error.empty() || !r.converged) {
        std::cerr << "solve failed: " << r.error << "\n";
        return -1.0;
    }
    nodes = mesh.nodes.size();
    double worst = 0.0;
    for (std::size_t i = 0; i < mesh.nodes.size(); ++i) {
        const double x = mesh.nodes[i][0];
        const double y = mesh.nodes[i][1];
        const double rr = std::hypot(x, y);
        if (rr < A_IN - 1e-12 || rr > R + 1e-12) continue;
        worst = std::max(worst, std::abs(r.temperatures[0][i] - exactAt(rr)));
    }
    return worst;
}

void testConvergenceOnCurvedBoundary() {
    // Five sizes: the error must fall at each step. The order is only asymptotic on fine meshes: between the two
    // coarsest sizes it is far from 2 (about 0.2 here), between h = 0.05 and 0.025 it is about 1.5, and between
    // h = 0.025 and 0.0125 it is about 2, which is the expected order of linear triangles. The boundary nodes sit on
    // the exact circles, so the error is all in the interior.
    const double sizes[5] = {0.2, 0.1, 0.05, 0.025, 0.0125};
    double errors[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
    for (int k = 0; k < 5; ++k) {
        std::size_t nodes = 0;
        errors[k] = maxError(sizes[k], nodes);
        std::cout << "h = " << sizes[k] << ": " << nodes << " nodes, max error " << errors[k] << " K\n";
        CHECK(errors[k] > 0.0);
    }
    for (int k = 1; k < 5; ++k) CHECK(errors[k] < errors[k - 1]);
    if (errors[3] > 0.0 && errors[4] > 0.0) {
        const double order = std::log(errors[3] / errors[4]) / std::log(2.0);
        std::cout << "observed order between h = 0.025 and 0.0125: " << order << "\n";
        CHECK(order > 1.9);
    }
    CHECK(errors[4] < 0.005);
}

/** @brief Writes a planar model to a STEP file: a rectangle or annulus, built with the OpenCASCADE kernel. */
void writeStep(const std::string& path, bool annulus) {
    gmsh::initialize();
    gmsh::option::setNumber("General.Terminal", 0);
    gmsh::model::add("writer");
    if (annulus) {
        const int outer = gmsh::model::occ::addDisk(0.0, 0.0, 0.0, R, R);
        const int inner = gmsh::model::occ::addDisk(0.0, 0.0, 0.0, A_IN, A_IN);
        std::vector<std::pair<int, int>> cut;
        std::vector<std::vector<std::pair<int, int>>> cutMap;
        gmsh::model::occ::cut({{2, outer}}, {{2, inner}}, cut, cutMap);
    } else {
        const int rect = gmsh::model::occ::addRectangle(0.0, 0.0, 0.0, 2.0, 1.0);
        const int hole = gmsh::model::occ::addDisk(1.0, 0.5, 0.0, 0.3, 0.3);
        std::vector<std::pair<int, int>> cut;
        std::vector<std::vector<std::pair<int, int>>> cutMap;
        gmsh::model::occ::cut({{2, rect}}, {{2, hole}}, cut, cutMap);
    }
    gmsh::model::occ::synchronize();
    gmsh::write(path);
    gmsh::finalize();
}

/** @brief Annulus model of the test: outer tag 1 at 0, hole tag 2 at TH, source 1. */
MeshModel annulusModel() {
    MeshModel model;
    model.conductivity = [](double, double, double) { return 1.0; };
    model.source = [](double, double, double) { return 1.0; };
    OpenModel::Heat1D::Boundary outer;
    outer.kind = BoundaryKind::Temperature;
    outer.value = [](double) { return 0.0; };
    OpenModel::Heat1D::Boundary inner;
    inner.kind = BoundaryKind::Temperature;
    inner.value = [](double) { return TH; };
    model.boundaries[1] = outer;
    model.boundaries[2] = inner;
    return model;
}

/** @brief Largest nodal error of a result on the annulus against the exact solution (independent of node order). */
double annulusError(const TriangleMesh& mesh, const MeshResult& r) {
    double worst = 0.0;
    for (std::size_t i = 0; i < mesh.nodes.size(); ++i) {
        const double rr = std::hypot(mesh.nodes[i][0], mesh.nodes[i][1]);
        if (rr < A_IN - 1e-12 || rr > R + 1e-12) continue;
        worst = std::max(worst, std::abs(r.temperatures[0][i] - exactAt(rr)));
    }
    return worst;
}

void testStepRoundTrip() {
    const std::string path = "heat2d_annulus_roundtrip.step";
    writeStep(path, true);
    std::string e1, e2;
    const TriangleMesh direct = meshAnnulusGmsh(R, A_IN, 0.05, e1);
    const TriangleMesh imported = meshPlanarStepGmsh(path, 0.05, e2);
    CHECK(e1.empty());
    CHECK(e2.empty());
    CHECK(!imported.nodes.empty());
    CHECK(imported.nodes.size() == direct.nodes.size());
    CHECK(imported.triangles.size() == direct.triangles.size());
    Options o;
    o.steady = true;
    const MeshResult r1 = solveMesh(direct, annulusModel(), o);
    const MeshResult r2 = solveMesh(imported, annulusModel(), o);
    CHECK(r1.error.empty() && r2.error.empty());
    const double err1 = annulusError(direct, r1);
    const double err2 = annulusError(imported, r2);
    std::cout << "STEP round trip: " << imported.nodes.size() << " nodes, max error direct " << err1
              << " K, imported " << err2 << " K\n";
    CHECK(std::abs(err1 - err2) < 1e-9);
}

void testPlateWithHoleFromStep() {
    const std::string path = "heat2d_plate_hole.step";
    writeStep(path, false);
    std::string err;
    const TriangleMesh mesh = meshPlanarStepGmsh(path, 0.08, err);
    CHECK(err.empty());
    CHECK(!mesh.nodes.empty() && !mesh.triangles.empty());

    bool hasOuter = false, hasHole = false;
    for (const auto& e : mesh.edges) {
        hasOuter = hasOuter || e.tag == 1;
        hasHole = hasHole || e.tag == 2;
    }
    CHECK(hasOuter && hasHole);

    MeshModel model = annulusModel();
    Options o;
    o.steady = true;
    const MeshResult r = solveMesh(mesh, model, o);
    CHECK(r.error.empty());
    CHECK(r.converged);

    // Boundary values: outer contour at 0, hole at TH.
    double outerWorst = 0.0, holeWorst = 0.0, maxT = -1e300;
    for (const auto& e : mesh.edges) {
        const double t = r.temperatures[0][static_cast<std::size_t>(e.a)];
        if (e.tag == 1) outerWorst = std::max(outerWorst, std::abs(t));
        if (e.tag == 2) holeWorst = std::max(holeWorst, std::abs(t - TH));
    }
    for (double t : r.temperatures[0]) maxT = std::max(maxT, t);
    std::cout << "plate with hole from STEP: " << mesh.nodes.size() << " nodes, outer max |T| " << outerWorst
              << " K, hole max |T-50| " << holeWorst << " K, max T " << maxT << " K\n";
    CHECK(outerWorst < 1e-9);
    CHECK(holeWorst < 1e-9);
    // Minimum principle: -lap T = q > 0 makes T superharmonic, so its minimum is on the boundary (0 here). The maximum
    // sits on the hole, where T = TH: the source lowers T away from the hole, so no interior node exceeds TH.
    double minT = 1e300;
    for (double t : r.temperatures[0]) minT = std::min(minT, t);
    CHECK(minT > -1e-9);
    CHECK(maxT <= TH + 1e-9);
}

/** @brief Writes a rectangle with lower-left corner (x0, y0) and size (w, h) to a STEP file. */
void writeRectStep(const std::string& path, double x0, double y0, double w, double h) {
    gmsh::initialize();
    gmsh::option::setNumber("General.Terminal", 0);
    gmsh::model::add("writer");
    gmsh::model::occ::addRectangle(x0, y0, 0.0, w, h);
    gmsh::model::occ::synchronize();
    gmsh::write(path);
    gmsh::finalize();
}

/**
 * @brief Axisymmetric (r-z) steady conduction on a rectangle r in [0.5, 1], z in [0, 0.4] with no source: the radial
 *        profile is T(r) = T1 + (T2 - T1) ln(r / a) / ln(b / a), independent of z. The z sides are insulated; the two
 *        radial sides carry 0 and 100. The edge tags are set here by position.
 */
void testAxisymmetricLogProfile() {
    const double a = 0.5, b = 1.0, T2 = 100.0;
    const std::string path = "heat2d_axisym_rect.step";
    writeRectStep(path, a, 0.0, b - a, 0.4);
    std::string err;
    TriangleMesh mesh = meshPlanarStepGmsh(path, 0.03, err);
    CHECK(err.empty());
    CHECK(!mesh.nodes.empty());
    for (auto& e : mesh.edges) {
        const double ra = mesh.nodes[static_cast<std::size_t>(e.a)][0];
        const double rb = mesh.nodes[static_cast<std::size_t>(e.b)][0];
        if (std::abs(ra - a) < 1e-9 && std::abs(rb - a) < 1e-9) e.tag = 1;
        else if (std::abs(ra - b) < 1e-9 && std::abs(rb - b) < 1e-9) e.tag = 2;
        else e.tag = 0;  // insulated
    }
    MeshModel model;
    model.axisymmetric = true;
    model.conductivity = [](double, double, double) { return 1.0; };
    OpenModel::Heat1D::Boundary inner;
    inner.kind = BoundaryKind::Temperature;
    inner.value = [](double) { return 0.0; };
    OpenModel::Heat1D::Boundary outer;
    outer.kind = BoundaryKind::Temperature;
    outer.value = [T2](double) { return T2; };
    model.boundaries[1] = inner;
    model.boundaries[2] = outer;
    Options o;
    o.steady = true;
    const MeshResult r = solveMesh(mesh, model, o);
    CHECK(r.error.empty());
    CHECK(r.converged);

    double worst = 0.0;
    for (std::size_t i = 0; i < mesh.nodes.size(); ++i) {
        const double rr = mesh.nodes[i][0];
        const double exact = T2 * std::log(rr / a) / std::log(b / a);
        worst = std::max(worst, std::abs(r.temperatures[0][i] - exact));
    }
    std::cout << "axisymmetric log profile: " << mesh.nodes.size() << " nodes, max error " << worst << " K\n";
    CHECK(worst < 0.5);

    // An axisymmetric model needs r >= 0 at every node.
    TriangleMesh bad = mesh;
    bad.nodes[0][0] = -0.1;
    CHECK(!validateMesh(bad, model).empty());
}

void testMissingFile() {
    std::string err;
    const TriangleMesh m = meshPlanarStepGmsh("this_file_does_not_exist.step", 0.1, err);
    CHECK(m.nodes.empty());
    CHECK(!err.empty());
}

} // namespace

int main() {
    testConvergenceOnCurvedBoundary();
    testStepRoundTrip();
    testPlateWithHoleFromStep();
    testAxisymmetricLogProfile();
    testMissingFile();
    if (g_failures == 0) {
        std::cout << "heat2d_gmsh_test: all checks passed\n";
        return 0;
    }
    std::cerr << "heat2d_gmsh_test: " << g_failures << " check(s) failed\n";
    return 1;
}
