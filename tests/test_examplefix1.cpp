// Lane examplefix1 (docs/lanes/examplefix1.md): the houses of the examples put right by their scripts
// (tools/examples/example_*_base490m_calls.json: sheeteyes2's and examplefix1's in one) on the distributed files, never saved: no beam over what 令・告示 allow
// among those check_beams works out, no failed rule of the frame, no 間柱 short of the timber under it.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
const std::string kRoot = std::string(SBR_SOURCE_DIR) + "/";

json put(const json& v, const json& saved) {
  if (v.is_string() && v.get<std::string>().rfind("$", 0) == 0) {
    std::stringstream in(v.get<std::string>().substr(1));
    std::string part;
    std::getline(in, part, '.');
    json at = saved.at(part);
    while (std::getline(in, part, '.')) at = json(at.at(part));
    return at;
  }
  if (!v.is_structured()) return v;
  json out = v;
  for (auto& x : out) x = put(x, saved);
  return out;
}

struct ExampleFix1 : testing::TestWithParam<const char*> {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static std::string attribute(const doc::Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? "" : it->second;
  }
  // The undersides of the 間柱 whose foot hangs 5 to 150 mm over the 土台・胴差・床梁 in line under it.
  std::vector<std::string> hanging() {
    std::vector<std::pair<std::string, Bnd_Box>> studs, under;
    for (const auto& o : m.document().objects()) {
      const std::string kind = attribute(o, "kind"), key = attribute(o, "frame_key");
      if (key.empty() || o.shape.IsNull()) continue;
      const Bnd_Box b = m.document().worldBounds(o);
      if (kind == "stud" && b.CornerMax().Z() - b.CornerMin().Z() > 150) studs.push_back({key, b});
      if (kind == "sill" || kind == "floor_girder" || kind == "floor_beam" || kind == "rim_beam" || kind == "lintel") under.push_back({key, b});
    }
    std::vector<std::string> out;
    for (const auto& [key, s] : studs) {
      const double x = (s.CornerMin().X() + s.CornerMax().X()) / 2, y = (s.CornerMin().Y() + s.CornerMax().Y()) / 2, z = s.CornerMin().Z();
      double gap = 1e9;
      for (const auto& [name, u] : under)
        if (x > u.CornerMin().X() - 1 && x < u.CornerMax().X() + 1 && y > u.CornerMin().Y() - 1 && y < u.CornerMax().Y() + 1 &&
            u.CornerMin().Z() < z)
          gap = std::min(gap, std::max(0.0, z - u.CornerMax().Z()));
      if (gap >= 5 && gap <= 150) out.push_back(key + " " + std::to_string(gap));
    }
    return out;
  }
};
}  // namespace

// The 桁 under a roof's eave runs out to its verges as the 母屋 do: the outermost 垂木 rest on it, not from the first 母屋 in.
TEST(ExampleFix1Eaves, TheEaveBeamsRunOutToTheVerges) {
  for (const std::string roof : {"gable", "shed"}) {
    doc::Modeler m;
    api::CommandApi api{m};
    const auto call = [&](const char* command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
      return r.value("result", json::object());
    };
    json args = {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", roof}, {"ridge_axis", "x"}, {"gable_projection", 450}, {"stock_length", 12000}}}, {"preview", true}};
    const json preview = call("generate_frame", args);
    ASSERT_FALSE(HasFailure());
    args["preview"] = false;
    args["expected_revision"] = preview.at("apply").at("expected_revision");
    call("generate_frame", args);
    int out = 0, short_ = 0;
    for (const auto& o : m.document().objects()) {
      const auto kind = o.attributes.find("kind"), key = o.attributes.find("frame_key");
      if (kind == o.attributes.end() || key == o.attributes.end() || kind->second != "eave_beam" || o.shape.IsNull()) continue;
      const Bnd_Box b = m.document().worldBounds(o);
      const double dx = b.CornerMax().X() - b.CornerMin().X(), dy = b.CornerMax().Y() - b.CornerMin().Y();
      const double length = std::max(dx, dy);
      if (std::abs(length - (dx > dy ? 7280 : 5460) - 900) < 2) ++out;
      if (std::abs(length - (dx > dy ? 7280 : 5460)) < 2) ++short_;
    }
    EXPECT_EQ(out, roof == "gable" ? 2 : 1) << roof;
    EXPECT_EQ(short_, roof == "gable" ? 2 : 3) << roof;
  }
}

TEST_P(ExampleFix1, TheHouseHasNoBeamOverAndNoStudShort) {
  const std::string h = GetParam();
  ok("open", {{"path", kRoot + "examples/example_" + h + ".sbr"}});
  // The distributed file may have had its script already (the coordinator runs it): the frame then holds its sections.
  std::ifstream file(kRoot + "tools/examples/example_" + h + "_base490m_calls.json", std::ios::binary);
  ASSERT_TRUE(file);
  const json calls = json::parse(file);
  bool made = false;
  for (const auto& o : m.document().objects()) {
    const auto* group = std::get_if<doc::GroupNode>(&o.recipe.base);
    if (!group || group->constructionFrame.empty()) continue;
    const json inputs = json::parse(group->constructionFrame).value("inputs", json::object()), own = inputs.value("member_sections", json::object());
    made = made || inputs.value("stock_length", 0) == 6000 || own.contains("floor/2/beam/4") || own.contains("floor2/cross/5/9");
  }
  json saved = json::object();
  if (!made)
    for (const auto& c : calls) {
      const std::string tool = c.at("tool");
      if (tool.rfind("ui_", 0) == 0 || tool == "open" || tool == "save" || tool.rfind("check_", 0) == 0 || tool == "render_drawing_set" ||
          tool == "permit_checks" || tool == "column_n_values")
        continue;
      const json r = ok(tool, put(c.at("args"), saved));
      ASSERT_FALSE(HasFailure()) << tool;
      if (c.contains("save")) saved[c.at("save").get<std::string>()] = r;
    }
  const json beams = ok("check_beams");
  EXPECT_EQ(beams.at("counts").at("over"), 0) << beams.at("counts");
  EXPECT_GT(beams.at("counts").at("within"), 20);
  std::string failed;
  const json checked = ok("check_frame");  // kept: a temporary's .at() is gone in the loop
  for (const auto& r : checked.at("results"))
    if (r.at("status") == "fail") failed += r.dump().substr(0, 300) + "\n";
  EXPECT_TRUE(failed.empty()) << failed;
  const auto short_ = hanging();
  EXPECT_TRUE(short_.empty()) << short_.size() << " " << (short_.empty() ? "" : short_.front());
}
INSTANTIATE_TEST_SUITE_P(Houses, ExampleFix1, testing::Values("e", "f", "g", "h", "k", "n"));
