/**
 * @file heat2d_axisymmetric_test.cpp
 * @brief Structured Heat 2D solver in the axisymmetric (r-z) model: solution against a closed form, the contrast with the
 *        planar model on the same problem, and the input checks of the script (core test, no backend needed).
 *
 * Solid cylinder of radius R = 1 and length L = 1 with a uniform source q = 1, k = 1, outer surface at 0, the axis
 * r = 0 and the end faces insulated. The solution does not depend on z:
 *   (1/r) d/dr (r dT/dr) = -q/k   =>   T(r) = q (R^2 - r^2) / (4 k),   T(0) = 0.25.
 * The same boundary problem read as a plate (planar model) has T(0) = q R^2 / (2 k) = 0.5, so the test separates the two.
 */
#include <OpenModel/Heat2D.hpp>
#include <OpenModel/Heat2DScript.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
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

/** @brief Largest nodal error against T(r) = (1 - r^2) / 4 over the solid, and the temperature at the axis. */
double maxErrorAndAxis(const Model& model, const Result& r, double& axisT) {
    double worst = 0.0;
    axisT = 0.0;
    for (int j = 0; j < r.nodesY; ++j) {
        for (int i = 0; i < r.nodesX; ++i) {
            const int id = j * r.nodesX + i;
            if (!r.active[static_cast<std::size_t>(id)]) continue;
            const double x = i * (model.lx / (r.nodesX - 1));
            const double exact = (1.0 - x * x) / 4.0;
            worst = std::max(worst, std::abs(r.temperatures[0][static_cast<std::size_t>(id)] - exact));
            if (i == 0) axisT = r.temperatures[0][static_cast<std::size_t>(id)];
        }
    }
    return worst;
}

/** @brief The cylinder as a script; the only difference between the two models is the analysis line. */
std::string cylinderScript(const std::string& analysis) {
    return "analysis heat 2d" + analysis + "\n"
           "plate lx=1 ly=1 nx=40 ny=4" + std::string(analysis.empty() ? " thickness=1" : "") + "\n"
           "material k=1 rhocp=1\n"
           "temperature side=right T=0\n"
           "heat q=1\n"
           "step steady\n";
}

void testClosedForm() {
    ScriptProblem p;
    std::vector<std::string> errors;
    CHECK(parseScript(cylinderScript(" axisymmetric"), p, errors));
    CHECK(errors.empty());
    CHECK(p.model.axisymmetric);

    Result r = runScript(p);
    CHECK(r.error.empty());
    CHECK(r.converged);
    double axisT = 0.0;
    const double err = maxErrorAndAxis(p.model, r, axisT);
    std::cout << "axisymmetric cylinder: T(axis) = " << axisT << " (exact 0.25), max nodal error " << err << " K\n";
    CHECK(std::abs(axisT - 0.25) < 5e-3);
    CHECK(err < 5e-3);
}

void testPlanarContrast() {
    // The same boundary problem with no axisymmetric flag: a slab of width 1 with insulated x = 0, so T(0) = 0.5.
    ScriptProblem p;
    std::vector<std::string> errors;
    CHECK(parseScript(cylinderScript(""), p, errors));
    CHECK(errors.empty());
    CHECK(!p.model.axisymmetric);
    Result r = runScript(p);
    CHECK(r.error.empty());
    const double centre = r.temperatures[0][static_cast<std::size_t>(0 * r.nodesX + 0)];
    std::cout << "planar slab on the same nodes: T(x=0) = " << centre << " (exact 0.5)\n";
    CHECK(std::abs(centre - 0.5) < 5e-3);
}

void testTransientReachesClosedForm() {
    // Same cylinder, transient run from T = 0: the slowest mode decays like exp(-5.8 t) (first zero of J0 squared), so at
    // t = 20 the centre has reached the steady value 0.25 to far better than the discretisation error.
    ScriptProblem p;
    std::vector<std::string> errors;
    std::string script = cylinderScript(" axisymmetric");
    script.replace(script.find("step steady"), std::string("step steady").size(),
                   "step transient dt=0.01 end=20 theta=1 capacity=consistent");
    CHECK(parseScript(script, p, errors));
    CHECK(errors.empty());
    Result r = runScript(p);
    CHECK(r.error.empty());
    CHECK(r.converged);
    const double centre = r.temperatures.back()[0];
    std::cout << "axisymmetric transient at t = 20: T(axis) = " << centre << " (steady 0.25)\n";
    CHECK(std::abs(centre - 0.25) < 5e-3);
}

void testInputChecks() {
    ScriptProblem p;
    std::vector<std::string> errors;

    // thickness does not apply to the axisymmetric model
    errors.clear();
    CHECK(!parseScript("analysis heat 2d axisymmetric\nplate lx=1 ly=1 nx=4 ny=4 thickness=0.1\nmaterial k=1 rhocp=1\n"
                       "temperature side=right T=0\nstep steady\n",
                       p, errors));
    CHECK(!errors.empty());

    // only the word 'axisymmetric' is allowed after analysis heat 2d
    errors.clear();
    CHECK(!parseScript("analysis heat 2d radial\nplate lx=1 ly=1 nx=4 ny=4\nmaterial k=1 rhocp=1\n"
                       "temperature side=right T=0\nstep steady\n",
                       p, errors));
    CHECK(!errors.empty());

    // a condition on the axis is rejected (the axis is insulated); the parser reports it with the other errors
    ScriptProblem bad;
    errors.clear();
    CHECK(!parseScript("analysis heat 2d axisymmetric\nplate lx=1 ly=1 nx=4 ny=4\nmaterial k=1 rhocp=1\n"
                       "temperature side=left T=10\ntemperature side=right T=0\nstep steady\n",
                       bad, errors));
    bool onAxis = false;
    for (const std::string& e : errors)
        if (e.find("axis") != std::string::npos) onAxis = true;
    CHECK(onAxis);

    // the same condition is fine in the planar model
    ScriptProblem ok;
    errors.clear();
    CHECK(parseScript("analysis heat 2d\nplate lx=1 ly=1 nx=4 ny=4 thickness=1\nmaterial k=1 rhocp=1\n"
                      "temperature side=left T=10\ntemperature side=right T=0\nstep steady\n",
                      ok, errors));
    CHECK(validate(ok.model, ok.options).empty());
}

}  // namespace

int main() {
    testClosedForm();
    testPlanarContrast();
    testTransientReachesClosedForm();
    testInputChecks();
    if (g_failures == 0) std::cout << "heat2d_axisymmetric_test: all checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
