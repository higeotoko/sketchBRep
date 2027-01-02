// Lane sheetfix1 (docs/lanes/sheetfix1.md): the contradictions a sheet by sheet review of 例題H found: the 横架材 checked on
// their own supports (A-1), the widest span told (A-2), long spans told by length (A-3), eaves with no 桁 (A-4), bolts and
// 人通口 clear of each other (A-5), the guide's verdicts off the 提出 sheets (A-6), 振れ止め (A-10), the 根入れ at the lowest
// ground (A-12), the interior stems' section (A-13).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const json kRf = {{"bar", "D13"}, {"extend", 550}, {"diagonal", "D10"}, {"anchorage", 400}};
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

struct SheetFix : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth > 0 ? depth : width;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) {
      s.up = gp::DZ();
      s.anchor.up = 1;
    }
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void post(double x, double y, double top = 2760) { member("column", {x, y, 540}, {x, y, top}, 105); }
  void timber(bool modulus = true) {
    json row = {{"row", "ungraded/sugi"}};
    if (modulus) row["e"] = 7000, row["e_source"] = "試験の例";
    ok("set_beam_timber", {{"roles", {{"default", row}}}});
  }
  json beams() { return json::parse(allBeamChecks(m.document())); }
  json of(const json& result, const std::string& id) {
    for (const auto& b : result.at("beams"))
      for (const auto& piece : b.at("beams"))
        if (piece == id) return b;
    return json();
  }
  json replaceable(const std::string& command, json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok(command, args);
  }
  // A house of 6 x 4 bays with interior stems, one storey unless told.
  std::string frame(json extra = json::object()) {
    json inputs = {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                   {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}, {{"from", {0, 2}}, {"to", {3, 2}}}})}};
    inputs.merge_patch(extra);
    return replaceable("generate_frame", {{"inputs", inputs}}).at("frame");
  }
  json foundation(const std::string& frameId, json extra = json::object()) {
    json inputs = {{"frame", frameId}};
    inputs.merge_patch(extra);
    return replaceable("generate_foundation", {{"inputs", inputs}});
  }
  std::vector<gp_Pnt> bolts() {
    std::vector<gp_Pnt> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != "anchor_bolt") continue;
      const Bnd_Box b = m.document().worldBounds(o);
      out.push_back(gp_Pnt((b.CornerMin().X() + b.CornerMax().X()) / 2, (b.CornerMin().Y() + b.CornerMax().Y()) / 2, 0));
    }
    return out;
  }
  int inside(const json& passage) {
    const double x = passage.at("at")[0], y = passage.at("at")[1], ax = passage.at("along")[0], ay = passage.at("along")[1];
    int n = 0;
    for (const auto& b : bolts()) {
      const double dx = b.X() - x, dy = b.Y() - y;
      n += std::abs(-dx * ay + dy * ax) < 60 && std::abs(dx * ax + dy * ay) < passage.at("width").get<double>() / 2;
    }
    return n;
  }
  json finding(const json& set, const std::string& kind) {
    for (const auto& f : set.at("model"))
      if (f.value("kind", std::string()) == kind) return f;
    return json();
  }
  std::string rowText(const draw::Table& t, const std::string& item) {
    std::string out;
    for (const auto& r : t.rows)
      if (std::any_of(r.begin(), r.end(), [&](const std::string& c) { return has(c, item); }))
        for (const auto& c : r) out += c + "|";
    return out;
  }
  // Every word of the sheets of a purpose's set.
  std::vector<std::pair<std::string, std::string>> words(const std::string& purpose) {
    DrawingSetSpec spec;
    spec.paper = "A3";
    spec.purpose = purpose;
    const auto set = drawingSet(m.document(), spec);
    EXPECT_TRUE(set.ok());
    std::vector<std::pair<std::string, std::string>> out;
    if (set.ok())
      for (std::size_t i = 0; i < set->sheets.size(); ++i) {
        std::string all;
        for (const auto& item : set->sheets[i].items) all += item.text;  // (a long cell is wrapped: joined again)
        out.emplace_back(set->names[i], all);
      }
    return out;
  }
};
}  // namespace

// A-1: 小梁 between crossing 大梁 of the same height are beams of 1,820 each on those, not one of 5,460.
TEST_F(SheetFix, ShortBeamsBetweenCrossingBeamsAreJudgedOnTheirOwnSupports) {
  for (double x : {0.0, 1820.0, 3640.0, 5460.0}) {
    member("girder", {x, 0, 3000}, {x, 3640, 3000}, 120, 240);
    for (double y : {0.0, 3640.0}) post(x, y);
  }
  std::vector<ObjectId> small;
  for (int k = 0; k < 3; ++k) small.push_back(member("floor_beam", {k * 1820.0, 1820, 3000}, {(k + 1) * 1820.0, 1820, 3000}, 120, 150));
  timber();
  const json all = beams();
  for (const auto& id : small) {
    const json b = of(all, id);
    ASSERT_TRUE(b.is_object());
    EXPECT_EQ(b.at("beams").size(), 1u) << b.at("text");
    ASSERT_EQ(b.at("spans").size(), 1u) << b.at("text");
    EXPECT_EQ(b.at("spans")[0].at("span_mm"), 1820) << b.at("text");
  }
}

// A-1: a piece of another depth is a row of its own; one section cut only by a 継手 past a column stays one.
TEST_F(SheetFix, PiecesOfAnotherDepthNeverShareARow) {
  for (double x : {0.0, 2730.0, 5460.0}) post(x, 0, x > 5000 ? 2850 : 2760), post(x, 5000);
  const auto a = member("floor_beam", {0, 0, 3000}, {2880, 0, 3000}, 120, 240);
  const auto b = member("floor_beam", {2880, 0, 3000}, {5460, 0, 3000}, 120, 150);
  const auto c = member("floor_beam", {0, 5000, 3000}, {2880, 5000, 3000}, 120, 240);
  const auto d = member("floor_beam", {2880, 5000, 3000}, {5460, 5000, 3000}, 120, 240);
  timber();
  const json all = beams();
  const json ra = of(all, a), rb = of(all, b);
  EXPECT_NE(ra.at("id"), rb.at("id"));
  EXPECT_EQ(ra.at("section").at("depth_mm"), 240);
  EXPECT_EQ(rb.at("section").at("depth_mm"), 150);
  // the lower piece hangs on the other's end by the 継手 150 past the column: held there, worked out
  ASSERT_EQ(rb.at("spans").size(), 1u) << rb.at("text");
  EXPECT_EQ(rb.at("spans")[0].at("span_mm"), 2580);
  EXPECT_NE(rb.at("status"), "not_evaluated") << rb.at("reason");
  EXPECT_EQ(of(all, c).at("id"), of(all, d).at("id"));
}

// A-2, A-3: the widest span is told, also when it could not be worked out, in the check, the table and the drawing check.
TEST_F(SheetFix, TheWidestSpanIsToldEvenWhenItCouldNotBeWorkedOut) {
  ok("create_wall", {{"points", {{1000, 0}, {7000, 0}}}, {"thickness", 120}, {"height", 2400}, {"base", 3000}});
  for (double x : {0.0, 7280.0}) post(x, 0);
  post(-900, 0);
  const auto id = member("floor_beam", {-900, 0, 3000}, {7280, 0, 3000}, 120, 240);
  timber();
  const json b = of(beams(), id);
  ASSERT_EQ(b.at("spans").size(), 2u) << b.at("text");
  ASSERT_EQ(b.at("spans")[1].at("status"), "not_evaluated") << b.dump().substr(0, 900);
  EXPECT_EQ(b.value("max_span_mm", 0.0), 7280);
  EXPECT_TRUE(has(b.at("text"), "7,280 mm")) << b.at("text");
  ASSERT_TRUE(b.contains("long_span")) << b.at("text");
  EXPECT_NE(b.at("status"), "over");
  const draw::Table t = scheduleTable(m.document(), 20);
  ASSERT_EQ(t.rows.size(), 1u);
  EXPECT_TRUE(has(t.rows[0][4], "7280")) << t.rows[0][4];
  EXPECT_TRUE(has(t.rows[0][6], "未計算")) << t.rows[0][6];
  EXPECT_TRUE(has(t.rows[0][10], "7,280")) << t.rows[0][10];
  const json f = finding(ok("check_drawing_set", {{"limit", 1}}), "beam_long_span");
  ASSERT_TRUE(f.is_object());
  EXPECT_FALSE(has(f.at("text"), "NG")) << f.at("text");
}

// A-4: an eave with no 桁 or post under half of it is named with how far in the nearest one is; the framed half is not.
TEST_F(SheetFix, AnEaveWithNoBeamUnderItIsNamed) {
  ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3000},
                     {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}});
  for (double y : {0.0, 4000.0}) member("eave_beam", {0, y, 3000}, {3000, y, 3000}, 120, 240);
  member("purlin", {0, 2000, 3600}, {6000, 2000, 3600}, 105, 105);
  timber();
  const json all = beams();
  ASSERT_TRUE(all.contains("unsupported_roof_edges"));
  ASSERT_EQ(all.at("unsupported_roof_edges").size(), 1u) << all.at("unsupported_roof_edges").dump();
  const json e = all.at("unsupported_roof_edges")[0];
  EXPECT_NEAR(e.at("length_mm").get<double>(), 3000, 260);
  EXPECT_NEAR(e.at("inside_mm").get<double>(), 2000, 100);
  EXPECT_NEAR(e.at("overhang_mm").get<double>(), 400, 20);
  EXPECT_TRUE(finding(ok("check_drawing_set", {{"limit", 1}}), "roof_edge_unsupported").is_object());
  // the 桁 completed: nothing to name
  for (double y : {0.0, 4000.0}) member("eave_beam", {3000, y, 3000}, {6000, y, 3000}, 120, 240);
  EXPECT_TRUE(beams().at("unsupported_roof_edges").empty());
}

// A-5: no bolt stands in a 人通口 the app adds.
TEST_F(SheetFix, AddedPassagesKeepClearOfTheBolts) {
  int looked = 0;
  for (const json& sills : {json::array({{{"from", {3, 0}}, {"to", {3, 4}}}, {{"from", {0, 2}}, {"to", {3, 2}}}}),
                            json::array({{{"from", {2, 0}}, {"to", {2, 6}}}, {{"from", {2, 3}}, {"to", {8, 3}}}})}) {
    m.newDocument();
    const bool wide = sills[0]["from"][0] == 2;
    const auto id = frame({{"interior_sills", sills}, {"x_bays", wide ? 8 : 6}, {"y_bays", wide ? 6 : 4}});
    const json f = foundation(id);
    for (const auto& p : f.at("auto_passages")) {
      ++looked;
      EXPECT_EQ(inside(p), 0) << p.dump();
    }
  }
  EXPECT_GE(looked, 3);
}

// A-5: a given 人通口 over a bolt whose place is not fixed by the sill's ends, joints or a braced wall: a frame made again
// puts that bolt beside it; over one that is, the bolt stays and the drawing check names it.
TEST_F(SheetFix, BoltsAndGivenPassagesSeeEachOther) {
  const auto id = frame({{"y_bays", 6}, {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 6}}}})}});
  // the bolts of the interior run X3 (Y0 to Y6): 200 in from each end and past the joint, others between
  std::vector<double> on;
  for (const auto& b : bolts())
    if (std::abs(b.X() - 3 * M) < 10) on.push_back(b.Y());
  std::sort(on.begin(), on.end());
  ASSERT_GE(on.size(), 3u);
  const double middle = on[1], end = on.front();
  ASSERT_GT(middle - end, 1000);
  const json f = foundation(id, {{"passages", json::array({{{"at", {3 * M, middle}}, {"width", 600}, {"reinforcement", kRf}}})}, {"passages_auto", false}});
  const json p = f.at("inputs").at("passages")[0];
  ASSERT_EQ(inside(p), 1);
  const json told = finding(ok("check_drawing_set", {{"limit", 1}}), "bolt_in_passage");
  ASSERT_TRUE(told.is_object());
  replaceable("generate_frame", {{"replace", id}});
  EXPECT_EQ(inside(p), 0);
  // the end bolt's place comes first
  const json again = replaceable("generate_foundation", {{"replace", f.at("foundation")}, {"inputs", {{"passages", json::array({{{"at", {3 * M, end + 250}}, {"width", 600}, {"reinforcement", kRf}}})}}}});
  const std::string now = replaceable("generate_frame", {{"replace", id}}).at("frame");
  EXPECT_EQ(inside(again.at("inputs").at("passages")[0]), 1);
  EXPECT_TRUE(finding(ok("check_drawing_set", {{"limit", 1}}), "bolt_in_passage").is_object());
}

// A-6: a post on the same stem past a sill joint counts as the post beside the passage.
TEST_F(SheetFix, ThePostPastASillJointIsRead) {
  const auto id = frame({{"y_bays", 8}, {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 8}}}})}});
  const json f = foundation(id, {{"passages", json::array({{{"at", {3 * M, 5 * M}}, {"width", 600}, {"reinforcement", kRf}}})}, {"passages_auto", false}});
  EXPECT_TRUE(f.at("passage_checks")[0].contains("span_mm")) << f.at("passage_checks").dump();
}

// A-6: the 提出 sheets say what the passages are, not the guide's verdicts; the 保存用 set and the drawing check have them.
TEST_F(SheetFix, TheGuidesVerdictsAreKeptOffTheSubmittedSheets) {
  const auto id = frame();
  foundation(id, {{"passages", json::array({{{"at", {3 * M, 2 * M + 1200}}, {"width", 700}, {"reinforcement", kRf}}})}});
  for (const auto& [name, text] : words("submit")) {
    for (const char* word : {"手引きに合わない", "不合", "合わない（", "照合していません（国交省"}) EXPECT_FALSE(has(text, word)) << name << " " << word;
  }
  bool kept = false;
  std::string names;
  for (const auto& [name, text] : words("keep")) {
    names += name + "|";
    if (has(name, "人通口の照合表")) {
      kept = true;
      EXPECT_TRUE(has(text, "合わない")) << text;
    }
  }
  EXPECT_TRUE(kept) << names;
  const json f = finding(ok("check_drawing_set", {{"limit", 1}}), "passage_guide");
  ASSERT_TRUE(f.is_object());
  EXPECT_TRUE(has(f.at("text"), "合わない")) << f.at("text");
}

// A-10: a 小屋組 with 小屋束 and no 振れ止め says so on the 仕様表 and the 小屋伏図; with 小屋貫 they are counted.
TEST_F(SheetFix, ARoofWithNoSwayMembersSaysSo) {
  const auto id = frame({{"roof", "gable"}});
  bool posts = false;
  for (const auto& o : m.document().objects()) posts = posts || (o.attributes.count("kind") && o.attributes.at("kind") == "roof_post");
  ASSERT_TRUE(posts);
  const auto roofNotes = [&] {
    std::string all;
    const auto spec = draw::framingView(m.document(), "roof", "", false, {});
    const auto view = draw::makeView(m.document(), *spec);
    for (const auto& n : view->calculationNotes) all += n + "\n";
    for (const auto& n : view->leftOutWords) all += n + "\n";  // lane plainframe1 (10): told by the check
    return all;
  };
  std::string row = rowText(specificationTable(m.document()), "小屋組の振れ止め");
  EXPECT_TRUE(has(row, "モデルにありません")) << row;
  EXPECT_TRUE(has(roofNotes(), "振れ止め")) << roofNotes();
  replaceable("generate_frame", {{"replace", id}, {"inputs", {{"roof_sway", {{"members", "nuki"}}}}}});
  row = rowText(specificationTable(m.document()), "小屋組の振れ止め");
  EXPECT_FALSE(has(row, "モデルにありません")) << row;
  EXPECT_TRUE(has(row, "小屋貫")) << row;
  EXPECT_FALSE(has(roofNotes(), "小屋貫・桁行筋かいはモデルにありません")) << roofNotes();
}

// A-12: the 根入れ is read where the ground is lowest; A-13: the interior stems' section is not the outer one's when only the
// outer one has the thickened edge.
TEST_F(SheetFix, TheEmbedmentIsReadAtTheLowestGroundAndTheInteriorStemsAreTold) {
  const auto site = m.createRectangle(geom::SketchPlane::ground(), 14000, 12000);
  ASSERT_TRUE(site);
  ASSERT_TRUE(m.setSiteBoundary(SiteBoundary{*site, "Survey"}));
  const auto id = frame();
  double gl = 1e9;
  for (const auto& l : m.levels())
    if (l.name.size() >= 2 && l.name.substr(l.name.size() - 2) == "GL") gl = l.elevation;
  ASSERT_LT(gl, 1e8);
  foundation(id, {{"type", "mat"}, {"stem_height", 450}, {"slab_thickness", 150}, {"edge_width", 300}, {"edge_depth", 150}});
  const auto depthRow = [&] {
    for (const auto& r : foundationGroundStudy(m.document()).rows)
      if (r.item == "根入れの深さ") return r;
    return FoundationRow{};
  };
  EXPECT_EQ(depthRow().result, "規定内") << depthRow().value;
  const auto c = m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(6 * M, 0, 0), gp_Pnt(6 * M, 4 * M, 0), gp_Pnt(0, 4 * M, 0), gp_Pnt(0, 0, 0)});
  ASSERT_TRUE(c);
  ok("set_site_ground", {{"outline", *c}, {"datum", "BM"}, {"source", "Synthetic"}, {"datum_z", gl},
                         {"samples", {{0, 0, 0}, {6 * M, 0, 0}, {6 * M, 4 * M, -400}, {0, 4 * M, 0}}}});
  const auto low = depthRow();
  EXPECT_EQ(low.result, "規定外") << low.value;
  EXPECT_TRUE(has(low.value, "低い所")) << low.value;
  const auto detail = foundationDetailView(m.document());
  ASSERT_TRUE(detail);
  std::string notes;
  for (const auto& n : detail->calculationNotes) notes += n + "\n";
  EXPECT_FALSE(has(notes, "内部の立上りもこの断面と同じ")) << notes;
  EXPECT_TRUE(has(notes, "内部の立上り")) << notes;
}
