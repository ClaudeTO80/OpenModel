/**
 * @file heat2d_web_test.cpp
 * @brief The WebUI replies of the structured 2D heat analysis: the counts of coordinates, triangles and temperatures,
 *        the error reply with line numbers, and the choice between structured and mesh scripts. The JSON is also written
 *        to a file so that an external parser can read it (checked by hand with Node.js, see docs/HEAT_2D.md).
 */
#include <OpenModel/Heat2DMeshScript.hpp>
#include <OpenModel/Heat2DWebJson.hpp>

#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>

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

/**
 * @brief Number of elements of a flat JSON array (no nested arrays) under the given key; -1 when the key is missing.
 */
long arrayLength(const std::string& json, const std::string& key) {
    const std::string needle = "\"" + key + "\":[";
    const std::size_t start = json.find(needle);
    if (start == std::string::npos) return -1;
    std::size_t i = start + needle.size();
    if (i < json.size() && json[i] == ']') return 0;
    long commas = 0;
    for (; i < json.size() && json[i] != ']'; ++i) {
        if (json[i] == ',') ++commas;
    }
    return commas + 1;
}

bool contains(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

const std::string kPlate2x2 =
    "analysis heat 2d\n"
    "plate lx=1 ly=1 nx=2 ny=2\n"
    "material k=1 rhocp=1\n"
    "heat q=1\n"
    "temperature side=left T=0\n"
    "temperature side=right T=0\n"
    "temperature side=bottom T=0\n"
    "temperature side=top T=0\n"
    "step steady\n";

void testStructuredReply() {
    const std::string reply = heat2dStructuredReply(kPlate2x2);
    std::ofstream("heat2d_web_structured.json") << reply;
    CHECK(contains(reply, "\"ok\":true"));
    CHECK(contains(reply, "\"converged\":true"));
    CHECK(arrayLength(reply, "x") == 9);   // 3 x 3 nodes
    CHECK(arrayLength(reply, "y") == 9);
    CHECK(arrayLength(reply, "triangles") == 4 * 2 * 3);  // 4 cells, two triangles each, three indices each
    CHECK(arrayLength(reply, "times") == 1);
    CHECK(contains(reply, "\"csv\":\"time,x,y,temperature\\n"));
    // The first node is the origin and the last one is (lx, ly).
    CHECK(contains(reply, "\"x\":[0,0.5,1,0,0.5,1,0,0.5,1]"));
    CHECK(contains(reply, "\"y\":[0,0,0,0.5,0.5,0.5,1,1,1]"));
}

void testHoleReply() {
    // A 4 x 4 grid with a hole in the middle: fewer triangles than the full 32, and more than none.
    const std::string text =
        "analysis heat 2d\n"
        "plate lx=1 ly=1 nx=4 ny=4\n"
        "material k=1 rhocp=1\n"
        "hole rect x0=0.3 y0=0.3 x1=0.7 y1=0.7\n"
        "hole temperature T=50\n"
        "step steady\n";
    const std::string reply = heat2dStructuredReply(text);
    CHECK(contains(reply, "\"ok\":true"));
    const long tris = arrayLength(reply, "triangles");
    CHECK(tris > 0);
    CHECK(tris < 4 * 4 * 2 * 3);
    CHECK(tris % 3 == 0);
}

void testErrorReply() {
    const std::string reply = heat2dStructuredReply("analysis heat 2d\nfoo bar\n");
    CHECK(contains(reply, "\"ok\":false"));
    CHECK(contains(reply, "line 2: unknown command 'foo'"));
    CHECK(arrayLength(reply, "x") == -1);
    // A quote and a newline in a message are escaped, so the reply stays valid JSON.
    const std::string quoted = heat2dErrorReply({"say \"hi\"", "second\nline"});
    CHECK(contains(quoted, "say \\\"hi\\\""));
    CHECK(contains(quoted, "second\\nline"));
}

void testScriptChoice() {
    CHECK(isMeshHeat2dScript("# comment\n\nanalysis heat 2d mesh\ngeometry step file=a.step size=0.1\n"));
    CHECK(isMeshHeat2dScript("analysis heat 2d mesh"));
    CHECK(!isMeshHeat2dScript(kPlate2x2));
    CHECK(!isMeshHeat2dScript("analysis heat 2d\n"));
    CHECK(!isMeshHeat2dScript("analysis heat 1d\n"));
    CHECK(!isMeshHeat2dScript(""));
}

} // namespace

int main() {
    testStructuredReply();
    testHoleReply();
    testErrorReply();
    testScriptChoice();
    if (g_failures == 0) {
        std::cout << "heat2d_web_test: all checks passed\n";
        return 0;
    }
    std::cerr << "heat2d_web_test: " << g_failures << " check(s) failed\n";
    return 1;
}
