// Lane smallfix10 (docs/lanes/smallfix10.md): the 基礎パッキン moving the levels with it (frameinputs 聞く事 2), a
// section's own normative (frameinputs 聞く事 3), and the examples' ventilation units given a model (工程 9).
#include <gtest/gtest.h>

#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Smallfix10 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args, bool ok = true) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_EQ(r.value("ok", false), ok) << command << ": " << r.dump().substr(0, 500);
    return r.value("result", json::object());
  }
  double level(const std::string& id) const {
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << id;
    return 0;
  }
  static bool warns(const json& r, const std::string& text) {
    for (const auto& w : r.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
};
json load(const std::string& path) {
  std::ifstream in(SBR_SOURCE_DIR "/" + path);
  return json::parse(in);
}
}  // namespace

// Made again with another packing and move_levels: the 土台天端 and every level of the frame above it move by the
// difference (GL and 基礎天端 stay, the storeys keep their heights), in one undo step; the preview says so too.
TEST_F(Smallfix10, PackingMovesTheLevelsWithIt) {
  const json r = call("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 2}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
  const std::string frame = r.at("frame");
  const json ids = r.at("levels");
  std::map<std::string, double> before;
  for (const auto& [key, id] : ids.items()) before[key] = level(id);
  EXPECT_NEAR(*construction::framePacking(m.document(), frame), 20, 1e-6);
  // without move_levels: as before (told, the levels stay)
  json p = call("generate_frame", {{"replace", frame}, {"inputs", {{"sill_packing", 30}}}, {"preview", true}});
  EXPECT_TRUE(warns(p, "基礎パッキン 30 mm は、今のレベル"));
  // the preview with move_levels says which move, and changes nothing
  p = call("generate_frame", {{"replace", frame}, {"inputs", {{"sill_packing", 30}}}, {"preview", true}, {"move_levels", true}});
  EXPECT_FALSE(warns(p, "基礎パッキン 30 mm は、今のレベル")) << p.dump().substr(0, 800);
  ASSERT_TRUE(p.contains("moved_levels"));
  EXPECT_EQ(p.at("moved_levels").size(), before.size() - 2);  // all but GL and 基礎天端
  EXPECT_NEAR(level(ids.at("sill_top")), before.at("sill_top"), 1e-9);
  const int steps = static_cast<int>(m.history().revision());
  const json done = call("generate_frame", {{"replace", frame}, {"inputs", {{"sill_packing", 30}}}, {"preview", false},
                                            {"move_levels", true}, {"expected_revision", m.history().revision()}});
  for (const auto& [key, id] : ids.items()) {
    const double up = key == "gl" || key == "foundation_top" ? 0 : 10;
    EXPECT_NEAR(level(id), before.at(key) + up, 1e-6) << key;
  }
  EXPECT_NEAR(*construction::framePacking(m.document(), done.value("frame", frame)), 30, 1e-6);
  EXPECT_FALSE(warns(done, "今のレベル"));
  // one undo takes back the levels and the frame
  (void)steps;
  call("undo", json::object());
  for (const auto& [key, id] : ids.items()) EXPECT_NEAR(level(id), before.at(key), 1e-6) << key;
  EXPECT_NEAR(*construction::framePacking(m.document(), frame), 20, 1e-6);
  // move_levels needs a frame made again and a packing
  call("generate_frame", {{"inputs", {{"sill_packing", 30}}}, {"preview", true}, {"move_levels", true}}, false);
}

// A section's own normative: the sizes a drawing specifies (間柱 33×105, 垂木 50×75) are not the market's; the name
// shown when choosing says so; list_sections gives each its own; an override with an unknown one is refused.
TEST_F(Smallfix10, ASectionHasItsOwnNormative) {
  const json guide = json::parse(construction::guideData("timber"));
  const json& sections = guide.at("sections");
  EXPECT_EQ(construction::sectionNormative(sections, "TIMBER-33x105"), "specification");
  EXPECT_EQ(construction::sectionNormative(sections, "TIMBER-50x75"), "specification");
  EXPECT_EQ(construction::sectionNormative(sections, "TIMBER-30x105"), "market_practice");
  EXPECT_NE(construction::sectionLabel(sections, "TIMBER-33x105").find("量販で未確認"), std::string::npos);
  EXPECT_EQ(construction::sectionLabel(sections, "TIMBER-105x105"), "105×105");
  const json listed = call("list_sections", {{"system", "timber"}, {"role", "stud"}});
  int seen = 0;
  for (const char* key : {"exact", "matches", "sections"})
    for (const auto& s : listed.value(key, json::array())) {
      if (s.value("id", std::string()) == "TIMBER-33x105") {
        EXPECT_EQ(s.at("normative"), "specification");
        ++seen;
      }
      if (s.value("id", std::string()) == "TIMBER-30x105") {
        EXPECT_EQ(s.at("normative"), "market_practice");
        ++seen;
      }
    }
  EXPECT_EQ(seen, 2) << listed.dump().substr(0, 600);
  EXPECT_THROW(construction::validateOverrides(
                   "timber", json{{"source", {{"name", "x"}, {"version", "1"}, {"date", "2026-12-10"}, {"url", "-"}}},
                                  {"normative", "user"},
                                  {"sections", {{"entries", {{"TIMBER-33x105", {{"normative", "stock"}}}}}}}}
                                 .dump()),
               std::runtime_error);
}

// 工程 9「換気設備の品番」: the examples' ventilation units have a model, written as an example's made-up one.
TEST_F(Smallfix10, ExamplesGiveTheirVentilationAModel) {
  for (const char* file : {"tools/examples/example_e_fan_calls.json", "tools/examples/example_f_calls.json",
                           "tools/examples/example_g_calls.json"}) {
    int ventilation = 0;
    for (const auto& c : load(file))
      if (c.value("tool", std::string()) == "set_equipment")
        for (const auto& item : c.at("args").at("items"))
          if (item.value("kind", std::string()) == "ventilation") {
            ++ventilation;
            EXPECT_EQ(item.value("model", std::string()), "架空の品番（例題）") << file;
            EXPECT_NE(item.value("source", std::string()).find("架空"), std::string::npos) << file;
          }
    EXPECT_GE(ventilation, 1) << file;
  }
}
