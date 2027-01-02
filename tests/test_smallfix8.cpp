// Lane smallfix8 (docs/lanes/smallfix8.md, docs/444 の見た目の小さな直し): the site plan's legend row of the 地区計画's
// wall position limit line; the elevations' 垣・さく note only for the fences the elevation names, by their short name;
// an opening decided to have no fitting (建具なし) out of stage 3's 要確認. On a site of another shape than the examples
// (the road on the east, an L-shaped house).
#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFence.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Smallfix8 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // 13.000 × 16.000, the road (6.0 m) on the east; an L of 9,100 × 9,100 less 4,550 × 3,640.
  void site() {
    const json outline = ok("create_polygon", {{"points", {{-2000, -3000, 0}, {11000, -3000, 0}, {11000, 13000, 0}, {-2000, 13000, 0}}}});
    ok("set_site_boundary", {{"outline", outline.at("id")}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {11000, -3000, 0}}, {"end", {11000, 13000, 0}}, {"width_m", 6.0}, {"kind", "法42条1項1号道路"},
                         {"source", "架空の道路"}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    ok("create_wall", {{"points", json::array({{0, 0}, {9100, 0}, {9100, 5460}, {4550, 5460}, {4550, 9100}, {0, 9100}, {0, 0}})},
                       {"type", "exterior_siding"}, {"height", 2700}, {"base", 500}});
  }
  void fences() {  // 東（道路側）に名前のある新設フェンス、西（隣地側）に名前の無い既存 CB＋フェンス
    ok("set_site_fences", {{"fences", json::array({{{"points", json::array({json::array({11000, -3000}), json::array({11000, 13000})})},
                                                    {"structure", "fence"}, {"status", "new"}, {"fence_height_mm", 1200},
                                                    {"name", "東 フェンス"}},
                                                   {{"points", json::array({json::array({-2000, -3000}), json::array({-2000, 13000})})},
                                                    {"structure", "cb_fence"}, {"status", "existing"}, {"wall_height_mm", 400},
                                                    {"fence_height_mm", 800}}})}});
  }
  static json district(double road, double neighbor) {
    return {{"status", "inside"}, {"name", "架空の地区計画"}, {"subarea", "B地区"},
            {"source", {{"title", "架空の条例 別表"}, {"checked_on", "2026-12-09"}, {"note", "テストのための値"}}},
            {"items",
             {{"wall_position", {{"road_m", road}, {"neighbor_m", neighbor}}},
              {"max_height", "none"}, {"max_coverage_pct", "none"}, {"max_far_pct", "none"},
              {"fence", {{"open_required", true}, {"road_only", true}, {"text", "生け垣、フェンスその他これらに類する開放性のあるもの"}}}}}};
  }
  draw::View view(draw::ViewSpec spec) {
    spec.paperScale = 100;
    auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    return v ? *v : draw::View{};
  }
  draw::View elevation(int side) {
    auto spec = draw::elevationView(m.document(), side);
    spec.heightDims = true;  // as the drawing set
    return view(spec);
  }
  static std::vector<const draw::Item*> legends(const draw::View& v, const std::string& words) {
    std::vector<const draw::Item*> out;
    for (const auto& i : v.items)
      if (i.legend == words) out.push_back(&i);
    return out;
  }
  static std::string districtNote(const draw::View& v) {
    for (const auto& n : v.calculationNotes)
      if (n.rfind("垣又はさくの構造（地区計画", 0) == 0) return n;
    return {};
  }
  static int mentions(const draw::View& v, const std::string& words) {
    int n = 0;
    for (const auto& b : v.bracingMarks) n += b.text.find(words) != std::string::npos;
    for (const auto& c : v.calculationNotes) n += c.find(words) != std::string::npos;
    return n;
  }
};
}  // namespace

// 1. The 地区計画's line has its own dashes and legend row; when it is 法54条's line, that row names both.
TEST_F(Smallfix8, TheDistrictWallLineHasItsLegendRow) {
  site();
  ok("set_district_plan", district(1.0, 0.6));
  const auto alone = view(draw::sitePlanView());
  const auto rows = legends(alone, "壁面の位置の限度の線（地区計画）");
  ASSERT_EQ(rows.size(), 1u);
  EXPECT_EQ(rows[0]->dash, 4);  // lane siteplan1: one thin chain line (the dashes are the fire spread's)
  EXPECT_EQ(rows[0]->pen, draw::Pen::Hidden);
  EXPECT_EQ(draw::itemDashes(*rows[0]), (std::vector<double>{4.0, 1.2, 0.6, 1.2}));
  EXPECT_TRUE(std::any_of(alone.calculationNotes.begin(), alone.calculationNotes.end(),
                          [](const auto& n) { return n.rfind("外壁後退ライン（地区計画）：道路側 1.0 m・隣地側 0.6 m", 0) == 0; }));

  // with 法54条's line of other distances: one line, the stricter on each side, its row names both (lane siteplan1)
  const char* kBoth = "外壁後退ライン（法54条）・壁面の位置の限度の線（地区計画）";
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  ok("set_project_outline", {{"items", {{"wall_setback", "1.0"}}}});
  const auto both = view(draw::sitePlanView());
  EXPECT_TRUE(legends(both, "壁面の位置の限度の線（地区計画）").empty());
  EXPECT_TRUE(legends(both, "外壁後退ライン（法54条）").empty());
  EXPECT_EQ(legends(both, kBoth).size(), 1u);

  // the same distances: one line, its row names both
  ok("set_district_plan", district(1.0, 1.0));
  const auto same = view(draw::sitePlanView());
  EXPECT_TRUE(legends(same, "壁面の位置の限度の線（地区計画）").empty());
  EXPECT_TRUE(legends(same, "外壁後退ライン（法54条）").empty());
  const auto one = legends(same, kBoth);
  ASSERT_EQ(one.size(), 1u);
  EXPECT_EQ(one[0]->dash, 4);
  EXPECT_TRUE(std::any_of(same.calculationNotes.begin(), same.calculationNotes.end(),
                          [](const auto& n) { return n.rfind("外壁後退ライン（法54条・地区計画の厳しい方）：1.0 m", 0) == 0; }));

  // no 地区計画: no row
  ok("set_district_plan", {{"status", "outside"}, {"source", "架空"}});
  const auto outside = view(draw::sitePlanView());
  EXPECT_EQ(legends(outside, "外壁後退ライン（法54条）").size(), 1u);
  for (const auto& i : outside.items) EXPECT_EQ(i.legend.find("地区計画"), std::string::npos) << i.legend;
}

// 2・3. The elevations' 垣・さく note: only the fences that elevation names (standing before the building), by their short
// name (their whole words are at the fence).
TEST_F(Smallfix8, TheFenceNoteOnlyWhereTheFenceIsNamedAndOnce) {
  site();
  fences();
  ok("set_district_plan", district(1.0, 0.6));
  const auto fenceList = doc::siteFencesOf(m.document());
  ASSERT_EQ(fenceList.fences.size(), 2u);
  const std::string eastWords = doc::fenceLabel(fenceList.fences[0]);
  ASSERT_EQ(eastWords.rfind("東 フェンス 塀（", 0), 0u) << eastWords;

  // east (the road side): the fence before the building, named at the fence once; the note says its name only
  const auto east = elevation(1);
  const std::string eastNote = districtNote(east);
  EXPECT_NE(eastNote.find("掛かる塀：東 フェンス"), std::string::npos) << eastNote;
  EXPECT_EQ(mentions(east, eastWords), 1);
  EXPECT_EQ(eastNote.find("塀（"), std::string::npos) << eastNote;

  // west: the east fence is behind the building (drawn past its ends, not named); the west one does not face the road
  const auto west = elevation(3);
  EXPECT_TRUE(districtNote(west).empty()) << districtNote(west);
  EXPECT_EQ(mentions(west, eastWords), 0);

  // without 地区計画: no note anywhere, the fences' words as before
  ok("set_district_plan", {{"status", "outside"}, {"source", "架空"}});
  for (int side = 0; side < 4; ++side) EXPECT_TRUE(districtNote(elevation(side)).empty()) << side;
  EXPECT_EQ(mentions(elevation(1), eastWords), 1);

  // the rule for every fence (not only the road's): the west elevation names its fence by its kind (it has no name)
  json all = district(1.0, 0.6);
  all["items"]["fence"]["road_only"] = false;
  ok("set_district_plan", all);
  const std::string westNote = districtNote(elevation(3));
  EXPECT_NE(westNote.find("掛かる塀：図の"), std::string::npos) << westNote;
  EXPECT_EQ(westNote.find("東 フェンス"), std::string::npos) << westNote;
}

// 4. An opening decided to have no fitting (建具なし): out of stage 3's 要確認; a fitting takes the decision away.
TEST_F(Smallfix8, AnOpeningDecidedWithoutAFittingIsNotAskedAgain) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}}}});
  const std::string wall =
      ok("create_wall", {{"points", {{0, 0}, {6370, 0}}}, {"thickness", 120}, {"height", 2700}})["ids"][0];
  ok("place_openings", {{"host", wall}, {"at", {1500, 0, 0}}, {"face_normal", {0, -1, 0}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  ok("place_openings", {{"host", wall}, {"at", {4500, 0, 0}}, {"face_normal", {0, -1, 0}}, {"width", 1690}, {"height", 1100}, {"sill", 900}});
  const auto openingRow = [&] {
    for (const auto& c : doc::permitPlanChecks(m.document()))
      if (c.item == "開口") return c;
    return doc::PermitCheck{};
  };
  EXPECT_EQ(openingRow().state, "要確認");
  EXPECT_NE(openingRow().details.find("建具（窓・扉）を決めていない開口 2 件"), std::string::npos) << openingRow().details;
  EXPECT_NE(openingRow().details.find("set_opening_no_fitting"), std::string::npos);

  // the passage (1): 建具なし; the window (2) still to decide
  ok("set_opening_no_fitting", {{"host", wall}, {"openings", json::array({1})}, {"no_fitting", true}});
  EXPECT_EQ(openingRow().state, "要確認");
  EXPECT_NE(openingRow().details.find("決めていない開口 1 件"), std::string::npos) << openingRow().details;
  json listed = ok("list_openings", {{"ids", json::array({wall})}})["hosts"][0]["openings"];
  EXPECT_TRUE(listed[0].value("no_fitting", false));
  EXPECT_FALSE(listed[1].contains("no_fitting"));
  const auto rows = doc::openingSchedule(m.document()).rows;
  ASSERT_EQ(rows.size(), 2u);
  EXPECT_EQ(rows[0].kind, "opening");

  // a fitting for the window: every opening decided
  ok("set_opening_fittings", {{"host", wall}, {"openings", json::array({2})}, {"fitting", {{"type", "sliding_double"}}}});
  EXPECT_EQ(openingRow().state, "入力済み");
  EXPECT_NE(openingRow().details.find("うち建具なしと決めた開口 1 件"), std::string::npos) << openingRow().details;

  // an opening with a fitting cannot be marked; a fitting given takes the mark away; undo brings it back
  const json refused = run("set_opening_no_fitting", {{"host", wall}, {"openings", json::array({2})}, {"no_fitting", true}});
  EXPECT_FALSE(refused.value("ok", true)) << refused.dump();
  ok("set_opening_fittings", {{"host", wall}, {"openings", json::array({1})}, {"fitting", {{"type", "swing_single"}}}});
  EXPECT_FALSE(m.document().find(wall)->attributes.count("opening_no_fitting"));
  ok("undo");
  EXPECT_TRUE(m.document().find(wall)->attributes.count("opening_no_fitting"));
  EXPECT_EQ(openingRow().state, "入力済み");

  // taken away (false): asked again
  ok("set_opening_no_fitting", {{"host", wall}, {"openings", json::array({1})}, {"no_fitting", false}});
  EXPECT_EQ(openingRow().state, "要確認");
  EXPECT_FALSE(m.document().find(wall)->attributes.count("opening_no_fitting"));
}
