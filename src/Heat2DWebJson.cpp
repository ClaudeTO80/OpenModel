/**
 * @file Heat2DWebJson.cpp
 * @brief JSON replies of the two-dimensional heat analysis (see Heat2DWebJson.hpp).
 */
#include <OpenModel/Heat2DWebJson.hpp>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace OpenModel::Heat2D {
namespace {

/** @brief A JSON string literal; control characters are written as \u escapes. */
std::string jsonText(const std::string& s) {
    std::string out = "\"";
    for (const unsigned char c : s) {
        switch (c) {
        case '"':  out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof buf, "\\u%04x", static_cast<unsigned>(c));
                out += buf;
            } else {
                out += static_cast<char>(c);
            }
        }
    }
    return out + "\"";
}

/** @brief A JSON number with enough digits to round-trip; NaN and infinities have no JSON form and become null. */
std::string jsonNum(double v) {
    if (!std::isfinite(v)) return "null";
    std::ostringstream os;
    os << std::setprecision(17) << v;
    return os.str();
}

std::string jsonNumArray(const std::vector<double>& v) {
    std::string out = "[";
    for (std::size_t i = 0; i < v.size(); ++i) out += (i ? "," : "") + jsonNum(v[i]);
    return out + "]";
}

std::string jsonIndexArray(const std::vector<int>& v) {
    std::string out = "[";
    for (std::size_t i = 0; i < v.size(); ++i) out += (i ? "," : "") + std::to_string(v[i]);
    return out + "]";
}

std::string jsonStringArray(const std::vector<std::string>& v) {
    std::string out = "[";
    for (std::size_t i = 0; i < v.size(); ++i) out += (i ? "," : "") + jsonText(v[i]);
    return out + "]";
}

std::string joinLines(const std::vector<std::string>& lines) {
    std::string out;
    for (const auto& line : lines) out += (out.empty() ? "" : "\n") + line;
    return out;
}

} // namespace

std::string heat2dErrorReply(const std::vector<std::string>& errors) {
    return "{\"ok\":false,\"message\":" + jsonText(joinLines(errors)) + ",\"errors\":" + jsonStringArray(errors) + "}";
}

std::string heat2dStructuredReply(const std::string& script) {
    ScriptProblem problem;
    std::vector<std::string> errors;
    if (!parseScript(script, problem, errors)) return heat2dErrorReply(errors);

    const Result result = runScript(problem);
    if (!result.error.empty()) return heat2dErrorReply({result.error});

    // Node id = j * nodesX + i, at (i hx, j hy): the same layout as resultToCsv.
    const double hx = problem.model.lx / problem.model.nx;
    const double hy = problem.model.ly / problem.model.ny;
    std::vector<double> x, y;
    for (int j = 0; j < result.nodesY; ++j) {
        for (int i = 0; i < result.nodesX; ++i) {
            x.push_back(i * hx);
            y.push_back(j * hy);
        }
    }

    // Each cell of the grid is two triangles, drawn only when its four corners are active.
    std::vector<int> triangles;
    for (int j = 0; j + 1 < result.nodesY; ++j) {
        for (int i = 0; i + 1 < result.nodesX; ++i) {
            const int n0 = j * result.nodesX + i;
            const int n1 = n0 + 1;
            const int n2 = n0 + result.nodesX;
            const int n3 = n2 + 1;
            const auto act = [&](int n) { return result.active[static_cast<std::size_t>(n)]; };
            if (!(act(n0) && act(n1) && act(n2) && act(n3))) continue;
            for (const int n : {n0, n1, n3, n0, n3, n2}) triangles.push_back(n);
        }
    }

    const std::string message = std::to_string(result.nodesX) + " x " + std::to_string(result.nodesY) +
                                " grid, " + std::to_string(result.times.size()) + " recorded time(s)" +
                                (result.converged ? "" : ". Picard iteration did not converge");
    std::string temperatures = "[";
    for (std::size_t k = 0; k < result.temperatures.size(); ++k)
        temperatures += (k ? "," : "") + jsonNumArray(result.temperatures[k]);
    temperatures += "]";

    return "{\"ok\":true,\"message\":" + jsonText(message) + ",\"errors\":[]" +
           ",\"converged\":" + (result.converged ? "true" : "false") +
           ",\"maxPicardIterations\":" + std::to_string(result.maxPicardIterations) +
           ",\"x\":" + jsonNumArray(x) + ",\"y\":" + jsonNumArray(y) +
           ",\"triangles\":" + jsonIndexArray(triangles) +
           ",\"times\":" + jsonNumArray(result.times) + ",\"temperatures\":" + temperatures +
           ",\"csv\":" + jsonText(resultToCsv(result, problem)) + "}";
}

std::string heat2dMeshResultReply(const TriangleMesh& mesh, const MeshResult& result, const std::string& csv,
                                  const std::vector<std::string>& warnings) {
    std::vector<double> x, y;
    for (const auto& p : mesh.nodes) {
        x.push_back(p[0]);
        y.push_back(p[1]);
    }
    std::vector<int> triangles;
    for (const auto& t : mesh.triangles)
        for (const int n : t) triangles.push_back(n);

    std::string message = std::to_string(mesh.nodes.size()) + " nodes, " + std::to_string(mesh.triangles.size()) +
                                " triangles, " + std::to_string(result.times.size()) + " recorded time(s)" +
                                (result.converged ? "" : ". Picard iteration did not converge");
    for (const auto& w : warnings) message += "\nWarning: " + w;
    std::string temperatures = "[";
    for (std::size_t k = 0; k < result.temperatures.size(); ++k)
        temperatures += (k ? "," : "") + jsonNumArray(result.temperatures[k]);
    temperatures += "]";

    return "{\"ok\":true,\"message\":" + jsonText(message) + ",\"errors\":[],\"warnings\":" + jsonStringArray(warnings) +
           ",\"converged\":" + (result.converged ? "true" : "false") +
           ",\"maxPicardIterations\":" + std::to_string(result.maxPicardIterations) +
           ",\"x\":" + jsonNumArray(x) + ",\"y\":" + jsonNumArray(y) +
           ",\"triangles\":" + jsonIndexArray(triangles) +
           ",\"times\":" + jsonNumArray(result.times) + ",\"temperatures\":" + temperatures +
           ",\"csv\":" + jsonText(csv) + "}";
}

} // namespace OpenModel::Heat2D
