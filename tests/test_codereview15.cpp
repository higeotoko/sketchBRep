// Lane codereview15 (docs/lanes/codereview15.md): where the twelve branches of base514 meet, each on a small model where the code
// before it gave another answer. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct CodeReview15 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string foundation;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void frame() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    foundation = ok("generate_foundation", {{"inputs", {{"type", "strip"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  double top() {
    for (const Object& o : m.document().objects())
      if (const auto it = o.attributes.find("foundation_plan"); it != o.attributes.end()) return json::parse(it->second).at("top_z").get<double>();
    return 0;
  }
  std::string pipe(const char* system, json points, json more = json::object()) {
    json a{{"system", system}, {"points", points}};
    a.update(more);
    return ok("set_pipe_run", a).value("id", std::string());
  }
  std::vector<PipeClash> stems() {
    std::vector<PipeClash> out;
    for (PipeClash& c : pipeClashes(m.document()))
      if (c.kind == "stem") out.push_back(std::move(c));
    return out;
  }
  std::string review() {
    for (const auto& r : mepReview(m.document()))
      if (has(r.item, "当たり")) return r.state + "|" + r.details;
    return {};
  }
  void walls() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_room", {{"at", {2000, 1800}}, {"name", "居間"}});
  }
};
}  // namespace

// ---- the pipes and the foundation

// Hiding the foundation (to look at the frame) leaves the sleeves in the table: the structure's clashes told them all along.
TEST_F(CodeReview15, TheSleevesAreToldWithTheFoundationHidden) {
  frame();
  const double z = top() - 200;
  pipe("drain", {{1365, -600, z}, {1365, 900, z}}, {{"size", "100φ"}});
  pipe("water", {{910, -600, z}, {910, 700, z}}, {{"size", "20A"}});
  const auto rows = pipeSleeveTable(m.document()).rows;
  ASSERT_EQ(rows.size(), 2u);
  ok("set_visible", {{"ids", {foundation}}, {"visible", false}});
  EXPECT_EQ(stems().size(), 2u);
  EXPECT_EQ(pipeSleeveTable(m.document()).rows, rows);
}
