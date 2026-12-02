#pragma once

#include <OpenModel/Heat2DMesh.hpp>
#include <OpenModel/Heat2DScript.hpp>

#include <string>
#include <vector>

/**
 * @file Heat2DWebJson.hpp
 * @brief JSON replies of the two-dimensional heat analysis for the WebUI.
 *
 * Every reply is one JSON object with the fields:
 * - ok: false when the script or the run failed; then message and errors say why;
 * - message: a one-line summary (on failure, the errors one per line);
 * - errors: the messages of the parser, one per problem, with line numbers;
 * - converged, maxPicardIterations: the solver state;
 * - x, y: coordinates of every node; triangles: flat list of node indices, three per triangle, 0-based;
 * - times: recorded times; temperatures: one row per recorded time, in the order of x and y;
 * - csv: the same long-format CSV the command line writes.
 *
 * Non-finite numbers are written as null. The structured grid is drawn as triangles: a cell is drawn when its four
 * corners are all active, so a hole is drawn at element resolution (a cell cut by the hole is drawn whole).
 */

namespace OpenModel::Heat2D {

/** @brief Reply of a script that failed, with the messages of the parser or of the run. */
std::string heat2dErrorReply(const std::vector<std::string>& errors);

/** @brief Reply of a structured (`analysis heat 2d`) script: parses, runs and describes the result. */
std::string heat2dStructuredReply(const std::string& script);

/** @brief Reply of a solved mesh. The mesh and the result must belong together. */
/**
 * @brief Successful mesh reply. `warnings` (notes that do not stop the run) are listed in the message and in a
 *        "warnings" array.
 */
std::string heat2dMeshResultReply(const TriangleMesh& mesh, const MeshResult& result, const std::string& csv,
                                  const std::vector<std::string>& warnings = {});

} // namespace OpenModel::Heat2D
