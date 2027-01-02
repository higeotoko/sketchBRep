// Lane refbuild1 (docs/lanes/refbuild1.md): what building one whole house from a set of drawings showed: 面材 on both faces of
// a bearing wall, a floor some steps down in the floor area and on its plans, a narrow table in columns, an elevation of
// the construction set kept at its scale. Every size here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/BearingWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct RefBuild1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  double level(const std::string& suffix) {
    for (const auto& l : m.document().settings().levels)
      if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) return l.elevation;
    ADD_FAILURE() << "no level " << suffix;
    return 0;
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

  // 6 x 4 bays, two storeys, the outline walls of the first and its calculation.
  void frame() {
    const json made = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("generate_foundation", {{"inputs", {{"frame", made.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const double fl1 = level("1FL"), fl2 = level("2FL");
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    const auto floor = [](const char* id) {
      return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12},
                  {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    };
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                            {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", {floor("1"), floor("2")}},
                                            {"walls", json::array()}}}});
  }
  json add(json args) {
    const json preview = ok("add_bearing_wall", args);
    if (preview.value("status", std::string()) != "ok") return preview;
    args["preview"] = false;
    args["expected_revision"] = preview.at("revision");
    return ok("add_bearing_wall", args);
  }
  json quantityWall(const std::string& id) {
    const json all = ok("check_wall_quantity");
    for (const auto& w : all.at("walls"))
      if (w.at("id") == id) return w;
    return json();
  }
  std::vector<const Object*> sheets(const std::string& wall, bool other) {
    std::vector<const Object*> out;
    for (const Object& o : m.document().objects()) {
      const auto of = [&](const char* key) { const auto it = o.attributes.find(key); return it == o.attributes.end() ? std::string() : it->second; };
      if (of("kind") == "wall_panel" && of("bearing_wall") == wall && (of("panel_face") == "2") == other) out.push_back(&o);
    }
    return out;
  }
  static bool drawn(const draw::View& v, const std::string& words) {
    return std::any_of(v.items.begin(), v.items.end(), [&](const draw::Item& i) { return i.text == words; }) ||
           std::any_of(v.bracingMarks.begin(), v.bracingMarks.end(), [&](const draw::View::BracingMark& b) { return b.text == words; });
  }
};
}  // namespace

// 告示1100号 第一第十三号・別表第十一(一): the same 面材 on both faces; the sum of the two ratios, 7 at most.
TEST_F(RefBuild1, TheSameBoardOnBothFaces) {
  frame();
  const json r = add({{"from", "X1/Y2"}, {"to", "X1/Y4"}, {"storey", 1}, {"kind", "plywood_n50_150"}, {"kind2", "plywood_n50_150"}, {"verified", true}});
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
  EXPECT_TRUE(r.at("panel_problems").empty()) << r.at("panel_problems").dump();
  const std::string id = r.at("id");
  const auto outer = sheets(id, false), inner = sheets(id, true);
  ASSERT_EQ(outer.size(), inner.size());
  ASSERT_FALSE(outer.empty());
  for (const auto* o : outer) EXPECT_LT(m.document().worldBounds(*o).CornerMax().X(), 1.0);
  for (const auto* o : inner) EXPECT_GT(m.document().worldBounds(*o).CornerMin().X(), 50.0);
  const json w = quantityWall(id);
  EXPECT_TRUE(w.at("reasons").empty()) << w.dump();
  EXPECT_NEAR(w.at("ratio").get<double>(), 5.0, 1e-9);
  EXPECT_NEAR(w.at("brace_ratio").get<double>(), 0.0, 1e-9);
  EXPECT_NEAR(w.at("other_ratio").get<double>(), 5.0, 1e-9);
  // Read back, with the other face's spec; taken out whole.
  const json listed = ok("bearing_walls").at("walls")[0];
  EXPECT_EQ(listed.at("panel2").at("material"), listed.at("panel").at("material"));
  EXPECT_EQ(listed.at("panel_sheets").size(), outer.size() + inner.size());
  // One of the other face's sheets gone: not counted any more, and why.
  std::vector<ObjectId> gone;
  for (const auto* o : inner) gone.push_back(o->id);
  ok("delete", {{"ids", gone}});
  EXPECT_TRUE(has(quantityWall(id).at("reasons").dump(), "反対の面"));
  ASSERT_TRUE(m.undo());
  ok("remove_bearing_wall", {{"id", id}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_TRUE(sheets(id, false).empty() && sheets(id, true).empty());
}

TEST_F(RefBuild1, TheSumOfTwoFacesIsSevenAtMostAndTwoBracesStayRefused) {
  frame();
  const json r = add({{"from", "X1/Y2"}, {"to", "X1/Y3"}, {"storey", 1}, {"kind", "plywood_cn50_75_9"}, {"kind2", "plywood_cn50_75_9"}, {"verified", true}});
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
  const json w = quantityWall(r.at("id"));
  EXPECT_TRUE(w.at("reasons").empty()) << w.dump();
  EXPECT_LE(w.at("ratio").get<double>(), 7.0);
  EXPECT_GT(w.at("other_ratio").get<double>(), 7.0);  // as it is for the N value
  const json two = ok("add_bearing_wall", {{"from", "X1/Y4"}, {"to", "X1/Y5"}, {"storey", 1}, {"kind", "brace_45x90"}, {"kind2", "brace_30x90"}});
  EXPECT_EQ(two.value("status", std::string()), "refused") << two.dump().substr(0, 800);
}

// A material given by its name is the row's material of that name.
TEST_F(RefBuild1, TheMaterialByItsName) {
  frame();
  const json r = ok("add_bearing_wall", {{"from", "X1/Y2"}, {"to", "X1/Y3"}, {"storey", 1}, {"kind", "plywood_n50_150"}, {"verified", true},
                                         {"panel", {{"material", "構造用合板"}}}});
  EXPECT_EQ(r.at("panel").at("material"), "structural_plywood");
  EXPECT_TRUE(r.at("panel_problems").empty()) << r.at("panel_problems").dump();
}

// 8 x 6 m, the south 8 x 2 m a floor 300 down: all of it floor area, and told; its low window is on the plan.
TEST_F(RefBuild1, AFloorSomeStepsDownIsFloorAreaAndOnThePlan) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}}}});
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"base", 250}, {"height", 3000}})["ids"];
  const auto slab = [&](double y0, double y1, double top) {
    ok("create_slab", {{"outline", {{0, y0}, {8000, y0}, {8000, y1}, {0, y1}}}, {"top", top}, {"thickness", 150}});
  };
  slab(2000, 6000, 550);
  const auto before = areaTable(m.document());
  slab(0, 2000, 250);
  const auto after = areaTable(m.document());
  EXPECT_NEAR(before.legalTotal, 32e6, 1e4);
  EXPECT_NEAR(after.legalTotal, 48e6, 1e4);
  EXPECT_TRUE(std::any_of(after.legalNotes.begin(), after.legalNotes.end(), [](const std::string& n) { return has(n, "段差のある床") && has(n, "-300 mm"); }));
  // Two windows, one over the other, in the south wall: the lower from the floor below 1FL.
  ok("place_openings", {{"at", {4000, 0, 750}}, {"width", 1600}, {"height", 1000}, {"sill", 0}, {"fitting", {{"type", "window"}}}});
  ok("place_openings", {{"at", {4000, 0, 2550}}, {"width", 1600}, {"height", 600}, {"sill", 2000}, {"fitting", {{"type", "window"}}}});
  const auto rows = openingSchedule(m.document()).rows;
  ASSERT_EQ(rows.size(), 2u);
  EXPECT_NE(rows[0].mark, rows[1].mark);
  EXPECT_LT(std::min(rows[0].bottom, rows[1].bottom), 549.0);
  draw::ViewSpec plan = draw::planView(550 + 1100);
  const auto view = draw::makeView(m.document(), plan);
  ASSERT_TRUE(view) << view.error();
  for (const auto& r : rows) EXPECT_TRUE(drawn(*view, r.mark)) << r.mark;
}

// A long, narrow table in columns, every row once and in order; a wide one or a short one as before.
TEST_F(RefBuild1, ANarrowTableInColumns) {
  draw::Table t;
  t.title = "符号の表";
  t.headers = {"符号", "断面", "数"};
  for (int k = 0; k < 170; ++k) t.rows.push_back({"B" + std::to_string(k), "120×240", std::to_string(k)});
  t.notes = {"架空の表"};
  draw::SheetSpec a3;
  a3.paper = "A3";
  const auto pages = draw::fitTable(t, a3);
  const auto sheets = draw::fitTableColumns(t, a3, pages.size());
  ASSERT_FALSE(sheets.empty());
  EXPECT_LT(sheets.size(), pages.size());
  std::vector<std::vector<std::string>> rows;
  std::size_t notes = 0;
  for (const auto& columns : sheets) {
    const auto laid = draw::tablesSheet(columns, a3);
    ASSERT_TRUE(laid) << laid.error();
    EXPECT_FALSE(laid->overflows);
    EXPECT_FALSE(has(laid->title, "つづき"));
    for (const auto& c : columns) rows.insert(rows.end(), c.rows.begin(), c.rows.end()), notes += c.notes.size();
  }
  EXPECT_EQ(rows, t.rows);
  EXPECT_EQ(notes, 1u);
  t.rows.resize(5);
  EXPECT_TRUE(draw::fitTableColumns(t, a3, draw::fitTable(t, a3).size()).empty());
}

TEST_F(RefBuild1, AFramingPlanMayBeChosenAtOneToSixty) {
  ok("set_sheet_scales", {{"scales", {{"framing", 60}}}});
  EXPECT_FALSE(run("set_sheet_scales", {{"scales", {{"framing", 65}}}}).value("ok", true));
}

// A house far from its boundaries: the construction set's elevation keeps 1:100 without them; the application's has them.
// docs/406 その 31 (the owner's answer「1:60 で 1 枚」): a one-storey house's framing plan too large for A3 at 1:50 is whole at
// 1:60, its sheet, title block, list and note at one scale; one that fits stays at 1:50; too large at 1:60 too: in parts at
// 1:50 as before; the person's own scale, and a house of two storeys, as before.
struct OneStoreyPlans : RefBuild1 {
  struct Got {
    std::string name;
    double scale = 0;
    std::vector<std::string> words, left;
    std::vector<double> heights;
    bool crowded = false;
  };
  std::vector<Got> plans(int x, int y, int storeys, const std::string& purpose, double chosen = 0) {
    ok("generate_frame", {{"preview", false}, {"expected_revision", m.history().revision()},
                          {"inputs", {{"x_bays", x}, {"y_bays", y}, {"storeys", storeys}, {"roof", "gable"}, {"ridge_axis", "x"}}}});
    if (chosen > 0) ok("set_sheet_scales", {{"scales", {{"framing", chosen}}}});
    DrawingSetSpec spec;
    spec.paper = "A3";
    spec.purpose = purpose;
    const auto set = drawingSet(m.document(), spec);
    EXPECT_TRUE(set) << set.error();
    std::vector<Got> out;
    if (!set) return out;
    list.clear();
    for (std::size_t k = 0; k < set->sheets.size(); ++k) {
      Got g{set->names[k], set->sheets[k].scale, {}, set->sheets[k].leftOutWords, {}, false};
      for (const auto& i : set->sheets[k].items)
        if (i.kind == draw::Item::Kind::Text) {
          g.words.push_back(i.text);
          g.heights.push_back(i.height);
        }
      if (g.name.find("図面リスト") != std::string::npos) list = g.words;
      if (g.name.find("伏図") == std::string::npos || g.name.find("部材符号表") != std::string::npos || g.name.find("天井") != std::string::npos ||
          g.name.find("屋根伏図") != std::string::npos)
        continue;
      for (const auto& f : draw::checkSheet(set->sheets[k], 500)) g.crowded = g.crowded || f.kind == "text_on_text";
      out.push_back(std::move(g));
    }
    EXPECT_FALSE(out.empty());
    return out;
  }
  static bool says(const std::vector<std::string>& words, const std::string& text) {
    return std::any_of(words.begin(), words.end(), [&](const std::string& w) { return w.find(text) != std::string::npos; });
  }
  std::vector<std::string> list;
};

struct OneStoreyPlansOf : OneStoreyPlans, testing::WithParamInterface<std::string> {};

TEST_P(OneStoreyPlansOf, TooLargeAtOneToFiftyIsWholeAtOneToSixty) {
  {
    const std::string purpose = GetParam();
    int sixty = 0;
    for (const auto& g : plans(12, 13, 1, purpose)) {
      EXPECT_EQ(g.name.find("（1/"), std::string::npos) << purpose << g.name;
      if (g.scale == 60.0) {
        ++sixty;
        EXPECT_TRUE(says(g.words, "S=1:60")) << g.name;
        EXPECT_TRUE(says(g.words, "1:60 (A3)")) << g.name;
        // (lane plainframe1 (10): why it is not at 1:50 is in the check's list, not on the paper)
        EXPECT_FALSE(says(g.words, "入らないため")) << g.name;
        EXPECT_TRUE(says(g.left, "1:50 では A3 に入らないため、1:60 で描いています。")) << g.name;
        EXPECT_FALSE(says(g.words, "S=1:50")) << g.name;
        EXPECT_FALSE(g.crowded) << g.name;
        for (std::size_t k = 0; k < g.words.size(); ++k) EXPECT_GE(g.heights[k], 2.5 - 1e-6) << g.name << ": " << g.words[k];
      }
    }
    EXPECT_GE(sixty, 1) << purpose;
    EXPECT_TRUE(says(list, "1:60")) << purpose;
  }
}
INSTANTIATE_TEST_SUITE_P(RefBuild1, OneStoreyPlansOf, testing::Values(std::string("all"), std::string("submit"), std::string(kConstructionPurpose)));

TEST_F(OneStoreyPlans, OneThatFitsStaysAtOneToFifty) {
  for (const auto& g : plans(6, 5, 1, "all")) {
    EXPECT_DOUBLE_EQ(g.scale, 50.0) << g.name;
    EXPECT_FALSE(says(g.words, "1:60")) << g.name;
  }
}

TEST_F(OneStoreyPlans, TooLargeAtOneToSixtyIsInPartsAtOneToFifty) {
  int parts = 0;
  for (const auto& g : plans(24, 4, 1, "all")) {
    EXPECT_DOUBLE_EQ(g.scale, 50.0) << g.name;
    parts += g.name.find("（1/") != std::string::npos;
  }
  EXPECT_GE(parts, 1);
}

TEST_F(OneStoreyPlans, TheScaleChosenIsKept) {
  for (const auto& g : plans(12, 13, 1, "all", 50)) EXPECT_DOUBLE_EQ(g.scale, 50.0) << g.name;
}

TEST_F(OneStoreyPlans, TwoStoreysAreAsBefore) {
  for (const auto& g : plans(12, 13, 2, "all")) EXPECT_DOUBLE_EQ(g.scale, 50.0) << g.name;
}

TEST_F(RefBuild1, TheConstructionElevationKeepsItsScale) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}}}});
  ok("create_wall", {{"points", {{0, 0}, {10000, 0}, {10000, 8000}, {0, 8000}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 3200}});
  ok("set_site_boundary", {{"points", {{-18000, -18000}, {28000, -18000}, {28000, 26000}, {-18000, 26000}}}, {"source", "架空の測量図"}});
  const auto elevations = [&](const std::string& purpose) {
    DrawingSetSpec spec;
    spec.purpose = purpose;
    std::vector<draw::Sheet> out;
    const auto set = drawingSet(m.document(), spec);
    EXPECT_TRUE(set) << set.error();
    if (set)
      for (const auto& s : set->sheets)
        if (has(s.title, "立面図")) out.push_back(s);
    return out;
  };
  const auto boundary = [](const draw::Sheet& s) {
    return std::any_of(s.items.begin(), s.items.end(), [](const draw::Item& i) { return i.text == "敷地境界線" && i.angle != 0.0; });
  };
  const auto work = elevations(kConstructionPurpose);
  ASSERT_FALSE(work.empty());
  for (const auto& s : work) {
    EXPECT_NEAR(s.scale, 100.0, 1e-9) << s.title;
    EXPECT_FALSE(boundary(s)) << s.title;
  }
  const auto submit = elevations("submit");
  ASSERT_FALSE(submit.empty());
  EXPECT_TRUE(std::any_of(submit.begin(), submit.end(), boundary));
}
