// Lane outerface1 (docs/lanes/outerface1.md): a 面材 lies on the columns, the studs and the 横架材 it is nailed to (昭56建告1100号 第一
// 第一号・第二号), or the answers say it does not (要確認, counted as before); and the outline's 横架材 set to the columns' outer faces.
// On a small house of these tests' own: 105 columns, 120 横架材 (the frame's own sizes).
#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/FrameLine.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionWall.h"
#include "sbr/PanelContact.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct OuterFace : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  ObjectId frame;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  json apply(const std::string& command, json args = json::object()) {
    const json preview = ok(command, args);
    args["preview"] = false, args["expected_revision"] = preview.value("revision", -1);
    return ok(command, args);
  }
  double level(const std::string& suffix) {
    for (const auto& l : m.document().settings().levels)
      if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) return l.elevation;
    ADD_FAILURE() << "no level " << suffix;
    return 0;
  }
  void house(json more = json::object()) {
    json inputs = {{"x_bays", 6}, {"y_bays", 4}, {"outer_beams", "centre"}};  // on the lines, unless `more` says
    inputs.update(more);
    frame = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}}).value("frame", std::string());
    const double fl1 = level("1FL"), fl2 = level("2FL");
    const json ring = json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"height", 2600}, {"base", fl2}});
    const auto floor = [](const char* id) {
      return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 19.87}, {"weight_kn", 30}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                  {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    };
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                            {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", {floor("1"), floor("2")}}, {"walls", json::array()}}}});
  }
  void panel(const char* id, const char* from, const char* to, int storey = 1, const char* side = nullptr) {
    json args = {{"from", from}, {"to", to}, {"storey", storey}, {"kind", "plywood_n50_150"}, {"id", id}, {"verified", true}};
    if (side) args["panel"] = {{"side", side}};
    EXPECT_EQ(apply("add_bearing_wall", args).value("status", std::string()), "ok") << id;
  }
  std::string a(const Object& o, const char* key) const {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  }
  std::vector<const Object*> kinds(const std::string& kind) const {
    std::vector<const Object*> out;
    for (const auto& o : m.document().objects())
      if (a(o, "kind") == kind) out.push_back(&o);
    return out;
  }
  json rule(const std::string& name) {
    json out = json::array();
    const json checked = ok("check_frame", {{"rules", {name}}});
    for (const auto& r : checked.at("results"))
      if (r.at("rule") == name) out.push_back(r);
    return out;
  }
  int fails() {
    int n = 0;
    const json checked = ok("check_frame");
    for (const auto& r : checked.at("results")) n += r.at("status") == "fail";
    return n;
  }
  // The sides of the outline's 横架材 of a kind: how far out of the plan (0..6M x 0..4M) they stand.
  std::map<double, int> out(const std::string& kind) const {
    std::map<double, int> n;
    for (const Object* o : kinds(kind)) {
      if (!std::get_if<ComponentInstance>(&o->recipe.base)) continue;
      const Bnd_Box b = m.document().worldBounds(*o);
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      const auto near1 = [&](double v) { return std::round(v * 10) / 10; };
      if (hi.X() - lo.X() > hi.Y() - lo.Y()) {
        if (lo.Y() < 0) ++n[near1(-lo.Y())];
        if (hi.Y() > 4 * M) ++n[near1(hi.Y() - 4 * M)];
      } else {
        if (lo.X() < 0) ++n[near1(-lo.X())];
        if (hi.X() > 6 * M) ++n[near1(hi.X() - 6 * M)];
      }
    }
    return n;
  }
};
}  // namespace

// 120 横架材 round 105 columns, middles on one line: the sheet on the 横架材 stands 7.5 mm off the columns and the studs. Said by the
// wall quantity, the N values, the frame check, the list of bearing walls and the permit's checks; the wall counts as it did.
TEST_F(OuterFace, ASheetOffTheColumnsIsToldEverywhereAndCountedAsBefore) {
  house();
  panel("p1", "X1/Y1", "X3/Y1");
  const json q = ok("check_wall_quantity");
  ASSERT_EQ(q.at("panel_contact_notices").size(), 1u) << q.at("panel_contact_notices").dump();
  const json notice = q.at("panel_contact_notices")[0];
  EXPECT_EQ(notice.at("status"), "要確認");
  EXPECT_EQ(notice.at("walls"), json::array({"p1"}));
  EXPECT_NEAR(notice.at("max_gap_mm").get<double>(), 7.5, 0.01);
  const std::string text = notice.at("text");
  for (const char* word : {"柱・間柱から 7.5 mm", "告示1100号", "今までどおり数えています", "直し方", "外周の横架材"}) EXPECT_NE(text.find(word), std::string::npos) << word << "\n" << text;
  bool counted = false;
  for (const auto& w : q.at("walls"))
    if (w.at("id") == "p1") counted = w.at("reasons").empty() && std::abs(w.at("effective_m").get<double>() - 2.5 * 1.82) < 1e-6;
  EXPECT_TRUE(counted);
  const json checked = rule("PNL-03");
  ASSERT_EQ(checked.size(), 1u);
  EXPECT_EQ(checked[0].at("status"), "not_evaluated");
  EXPECT_NEAR(checked[0].at("measured").at("max_gap_mm").get<double>(), 7.5, 0.01);
  const json n = ok("column_n_values");
  EXPECT_NE(n.at("notes").dump().find("柱・間柱から 7.5 mm"), std::string::npos);
  EXPECT_NE(ok("check_structure").at("wall_quantity").at("panel_contact_notices").dump().find("7.5 mm"), std::string::npos);
  bool listed = false;
  const json walls = ok("bearing_walls");
  for (const auto& w : walls.at("walls")) listed |= w.at("id") == "p1" && w.contains("panel_contact");
  EXPECT_TRUE(listed);
  EXPECT_NE(ok("permit_checks").dump().find("X 方向の面材の取り付く面"), std::string::npos);
  for (int which : {7, 8, 15}) {  // 壁量計算表・四分割・柱頭柱脚金物算定表
    std::string notes;
    for (const auto& line : scheduleTable(m.document(), which).notes) notes += line + "\n";
    EXPECT_NE(notes.find("柱・間柱から 7.5 mm"), std::string::npos) << which;
  }
}

// The outline set to the columns' faces: 土台・胴差・桁 7.5 in on every side, the sheet on them all, nothing said, no check worse; the
// columns, the grid line of each timber (frameMemberObject) and the wall quantity as they were. Set back: as before.
TEST_F(OuterFace, OneStepSetsTheOutlinesTimbersToTheColumnsFaces) {
  house();
  for (const auto& [id, from, to, storey] : std::vector<std::tuple<const char*, const char*, const char*, int>>{
           {"p1", "X1/Y1", "X3/Y1", 1}, {"p2", "X5/Y5", "X7/Y5", 1}, {"p3", "X1/Y3", "X1/Y5", 1}, {"p4", "X7/Y1", "X7/Y3", 1}, {"p5", "X1/Y1", "X3/Y1", 2}, {"p6", "X7/Y3", "X7/Y5", 2}})
    panel(id, from, to, storey);
  const int failsBefore = fails();
  const json before = ok("check_wall_quantity"), jointsBefore = ok("column_n_values"), beamsBefore = ok("check_beams");
  EXPECT_EQ(before.at("panel_contact_notices").size(), 4u);
  std::map<ObjectId, std::pair<gp_Pnt, gp_Pnt>> lines;
  std::map<ObjectId, Bnd_Box> columns;
  const auto lineOf = [&](const Object& o) {
    const auto made = construction::frameMemberObject(m.document(), o);
    const auto& l = std::get<LinearMember>(made->recipe.base);
    const gp_Trsf at = m.document().parentTransform(o) * made->transform;
    return std::pair{l.start.Transformed(at), l.end.Transformed(at)};
  };
  for (const char* kind : {"sill", "rim_beam", "eave_beam"})
    for (const Object* o : kinds(kind)) lines[o->id] = lineOf(*o);
  for (const Object* o : kinds("column")) columns[o->id] = m.document().worldBounds(*o);
  EXPECT_EQ(out("sill").count(60), 1u);
  const json done = apply("align_outer_beams");
  EXPECT_EQ(done.at("outer_beams").at("offsets_mm"), json::array({7.5})) << done.at("outer_beams").dump();
  for (const char* kind : {"sill", "rim_beam", "eave_beam"}) {
    const auto faces = out(kind);
    EXPECT_EQ(faces.count(52.5), 1u) << kind;
    EXPECT_EQ(faces.count(60), 0u) << kind;
    for (const Object* o : kinds(kind)) {
      ASSERT_EQ(lines.count(o->id), 1u) << kind << ": its id was kept";
      const auto [a0, b0] = lineOf(*o);
      EXPECT_LT(a0.Distance(lines[o->id].first), 0.01);
      EXPECT_LT(b0.Distance(lines[o->id].second), 0.01);
    }
  }
  // the 120 通し柱 at the corners: their faces with the others', both ways; their lines on the grid
  ASSERT_EQ(kinds("through_column").size(), 4u);
  for (const Object* o : kinds("through_column")) {
    const Bnd_Box b = m.document().worldBounds(*o);
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax(), at = lineOf(*o).first;
    EXPECT_NEAR(at.X() < 1 ? -lo.X() : hi.X() - 6 * M, 52.5, 0.01);
    EXPECT_NEAR(at.Y() < 1 ? -lo.Y() : hi.Y() - 4 * M, 52.5, 0.01);
    // where the drawings number it and measure to it: on its lines
    const Bnd_Box line = construction::lineBounds(m.document(), *o);
    EXPECT_NEAR((line.CornerMin().X() + line.CornerMax().X()) / 2, at.X(), 0.01);
    EXPECT_NEAR((line.CornerMin().Y() + line.CornerMax().Y()) / 2, at.Y(), 0.01);
    EXPECT_NEAR(std::remainder(at.X(), M), 0, 0.01);
    EXPECT_NEAR(std::remainder(at.Y(), M), 0, 0.01);
  }
  for (const Object* o : kinds("column")) {
    ASSERT_EQ(columns.count(o->id), 1u);
    EXPECT_LT(m.document().worldBounds(*o).CornerMin().Distance(columns[o->id].CornerMin()), 0.01);
  }
  const json after = ok("check_wall_quantity");
  EXPECT_TRUE(after.at("panel_contact_notices").empty()) << after.at("panel_contact_notices").dump().substr(0, 1500);
  for (std::size_t k = 0; k < before.at("rows").size(); ++k) EXPECT_EQ(after.at("rows")[k].at("existing_m"), before.at("rows")[k].at("existing_m"));
  // the N values and the beams are worked out by the lines of the plan: the same
  const json jointsAfter = ok("column_n_values"), beamsAfter = ok("check_beams");
  EXPECT_GT(jointsBefore.at("columns").size(), 6u);
  EXPECT_EQ(jointsAfter.at("columns"), jointsBefore.at("columns"));
  ASSERT_EQ(beamsAfter.at("beams").size(), beamsBefore.at("beams").size());
  for (std::size_t k = 0; k < beamsAfter.at("beams").size(); ++k)
    EXPECT_EQ(beamsAfter.at("beams")[k].value("spans", json()), beamsBefore.at("beams")[k].value("spans", json())) << k;
  for (const auto& r : rule("PNL-03")) EXPECT_EQ(r.at("status"), "pass") << r.dump();
  for (const auto& r : rule("PNL-02")) EXPECT_EQ(r.at("status"), "pass") << r.dump();
  EXPECT_LE(fails(), failsBefore);
  // Made again with nothing said of it: it stays. Set back: as it was.
  apply("generate_frame", {{"replace", frame}});
  EXPECT_EQ(out("sill").count(52.5), 1u);
  apply("align_outer_beams", {{"outer_beams", "centre"}});
  EXPECT_EQ(out("sill").count(60), 1u);
  EXPECT_EQ(out("sill").count(52.5), 0u);
  EXPECT_FALSE(run("generate_frame", {{"replace", frame}, {"inputs", {{"outer_beams", "left"}}}}).value("ok", true));
}

// Made that way from the start, a 桁 moved by hand stays where it was put when the outline is set (on_modified preserve).
TEST_F(OuterFace, AtTheMakingAndAHandMovedOneStays) {
  house({{"outer_beams", "column_face"}});
  EXPECT_EQ(out("rim_beam").count(60), 0u);
  EXPECT_EQ(out("eave_beam").count(52.5), 1u);
  apply("align_outer_beams", {{"outer_beams", "centre"}});
  const ObjectId moved = kinds("eave_beam").front()->id;
  ok("move", {{"ids", {moved}}, {"vector", {0, 0, 30}}});
  const Bnd_Box was = m.document().worldBounds(*m.document().find(moved));
  apply("align_outer_beams", {{"on_modified", "preserve"}});
  ASSERT_NE(m.document().find(moved), nullptr);
  EXPECT_LT(m.document().worldBounds(*m.document().find(moved)).CornerMin().Distance(was.CornerMin()), 0.01);
  EXPECT_EQ(out("sill").count(52.5), 1u);
}

// 横架材 as wide as the columns: nothing to say, nothing to set.
TEST_F(OuterFace, TimbersOfOneWidthHaveNothingToTell) {
  house({{"sections", {{"through_column", "TIMBER-105x105"}, {"sill", "TIMBER-105x105"}, {"rim_beam", "TIMBER-105x240"}, {"floor_beam", "TIMBER-105x240"}, {"eave_beam", "TIMBER-105x240"}}}});
  panel("p1", "X1/Y1", "X3/Y1");
  EXPECT_TRUE(ok("check_wall_quantity").at("panel_contact_notices").empty());
  EXPECT_EQ(rule("PNL-03").at(0).at("status"), "pass");
  const json done = apply("align_outer_beams");
  EXPECT_TRUE(done.at("outer_beams").at("aligned").empty()) << done.at("outer_beams").dump();
}

// The inner face: the 横架材 stand 15 in from the columns' once the outer faces are set, so a sheet inside is told the more.
TEST_F(OuterFace, ASheetInsideIsToldOfTheWiderStep) {
  house();
  panel("p1", "X1/Y1", "X3/Y1", 1, "inside");
  EXPECT_NEAR(ok("check_wall_quantity").at("panel_contact_notices").at(0).at("max_gap_mm").get<double>(), 7.5, 0.01);
  apply("align_outer_beams");
  const json notices = ok("check_wall_quantity").at("panel_contact_notices");
  ASSERT_EQ(notices.size(), 1u);
  EXPECT_NEAR(notices[0].at("max_gap_mm").get<double>(), 15, 0.01) << notices.dump();
}
