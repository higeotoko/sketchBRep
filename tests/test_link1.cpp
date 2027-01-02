// Lane link1 (docs/lanes/structurecalc.md): the chapters of the 許容応力度計算 joined (sbr/doc/StructuralChain.h): a house of our own from the
// weights to the foundation, each number followed from one chapter into the next; the person's value first; a chapter that is 未評価
// leaves the ones after it 未評価 with the reason; the model changed, every answer changes; the overview has the book's numbers.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralReport.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Link1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  test::LinkCall call() {
    return [this](const std::string& c, json a) { return ok(c, std::move(a)); };
  }
  void house() { test::linkHouse(m, call()); }
  void loads() { test::linkLoads(call()); }
  json chapter(const std::string& id) { return json::parse(chainAnswer(m.document(), id)); }
  static json by(const json& list, const char* key, const json& value) {
    for (const auto& e : list)
      if (e.at(key) == value) return e;
    ADD_FAILURE() << "no " << key << " " << value << " in " << list.dump().substr(0, 500);
    return json::object();
  }
  static json link(const json& answer, const std::string& from, const std::string& what) {
    for (const auto& l : answer.at("links"))
      if (l.at("from") == from && l.at("what").get<std::string>().find(what) != std::string::npos) return l;
    ADD_FAILURE() << "no link " << from << " " << what << " in " << answer.at("links").dump();
    return json{{"given", -1}, {"worked", -1}, {"none", -1}, {"why", ""}};
  }
  static bool tells(const json& list, const std::string& text) {
    return std::any_of(list.begin(), list.end(), [&](const auto& s) { return s.template get<std::string>().find(text) != std::string::npos; });
  }
  static double n(const json& j) { return j.is_number() ? j.get<double>() : (ADD_FAILURE() << "no number: " << j.dump(), 1e99); }
  static json wallStorey(const json& walls, int i, int axis) { return walls.at("storeys")[i].at("directions")[axis]; }
};
}  // namespace

TEST_F(Link1, EachChapterTakesTheOneBeforeIt) {
  house();
  loads();
  const json seismic = chapter("seismic"), wind = chapter("wind"), walls = chapter("wall_lines");
  ASSERT_EQ(seismic.at("status"), "ok") << seismic.at("missing").dump();
  ASSERT_EQ(wind.at("status"), "ok") << wind.at("missing").dump();
  ASSERT_EQ(walls.at("storeys").size(), 2u) << walls.at("missing").dump();
  // 地震力・風圧力 -> 鉛直構面
  for (int i : {0, 1})
    for (int axis : {0, 1}) {
      const json d = wallStorey(walls, i, axis);
      EXPECT_NEAR(n(d.at("qe_kn")), n(seismic.at("storeys")[i].at("qi_kn")), 1e-9);
      EXPECT_EQ(d.at("qe_from").get<std::string>().rfind("前の章", 0), 0u);
      double shear = 0;
      for (const auto& r : wind.at("rows"))
        if (r.at("floor") == (i ? "2F" : "1F") && r.at("direction") == (axis ? "Y" : "X")) shear = std::max(shear, n(r.at("shear_kn")));
      EXPECT_GT(shear, 0) << wind.at("rows").dump().substr(0, 400);
      EXPECT_NEAR(n(d.at("qw_kn")), shear, 1e-9);
      EXPECT_NE(d.at("status"), "not_evaluated") << d.at("reasons").dump();
    }
  EXPECT_EQ(link(walls, "seismic", "地震").at("worked"), 2);
  EXPECT_EQ(link(walls, "wind", "風").at("worked"), 4);
  EXPECT_EQ(link(walls, "posts", "重心").at("worked"), 2);
  // the 重心: the columns' own axial forces
  const json posts = chapter("posts");
  for (int i : {0, 1}) {
    double sum = 0, x = 0, y = 0;
    for (const auto& c : posts.at("columns"))
      if (c.at("storey") == i + 1) {
        const double kn = n(c.at("axial").at("gp_kn"));
        sum += kn, x += kn * n(c.at("at")[0]) / 1000, y += kn * n(c.at("at")[1]) / 1000;
      }
    ASSERT_GT(sum, 0);
    EXPECT_NEAR(n(walls.at("storeys")[i].at("center").at("x_m")), x / sum, 1e-9);
    EXPECT_NEAR(n(walls.at("storeys")[i].at("center").at("y_m")), y / sum, 1e-9);
  }
  // 鉛直構面 -> 水平構面: each line's share
  const json floors = chapter("diaphragm");
  const json below = floors.at("storeys")[0].at("directions")[0];
  ASSERT_GE(below.at("lines").size(), 2u) << below.dump();
  const json ground = wallStorey(walls, 0, 0);
  for (const auto& l : ground.at("lines")) {
    const json to = by(below.at("lines"), "at_mm", l.at("at_mm"));
    EXPECT_NEAR(n(to.at("lower").at("k_kn")), n(l.at("qe_kn")), 1e-9);
    EXPECT_NEAR(n(to.at("lower").at("w_kn")), n(l.at("qw_kn")), 1e-9);
  }
  const json second = wallStorey(walls, 1, 0);
  for (const auto& l : second.at("lines")) EXPECT_NEAR(n(by(below.at("lines"), "at_mm", l.at("at_mm")).at("upper").at("k_kn")), n(l.at("qe_kn")), 1e-9);
  EXPECT_EQ(link(floors, "wall_lines", "負担").at("none"), 0);
  // 鉛直構面・柱の軸力 -> 接合部: the corner column of the ground floor by hand
  const json joints = chapter("joints");
  json corner;
  for (const auto& c : joints.at("columns"))
    if (c.at("storey") == 1 && std::hypot(n(c.at("at")[0]), n(c.at("at")[1])) < 1) corner = c;
  ASSERT_TRUE(corner.is_object()) << joints.dump().substr(0, 900);
  const json post = by(posts.at("columns"), "key", "member:" + corner.at("column").get<std::string>() + "@1");
  EXPECT_NEAR(n(corner.at("nw_kn")), n(post.at("axial").at("g_kn")), 1e-9);  // the fixed load only
  const json s1 = by(walls.at("walls"), "id", "S1"), s2 = by(walls.at("walls"), "id", "S2");
  const auto ratio = [&](int i) { return std::max(n(wallStorey(walls, i, 0).at("total").at("earthquake_ratio")), n(wallStorey(walls, i, 0).at("total").at("wind_ratio"))); };
  const double alpha = std::min(1.0, ratio(1) / ratio(0)), own = n(s1.at("pa_kn")[0]) / 1.82 * 2.944 * 0.8, up = n(s2.at("pa_kn")[0]) / 1.82 * 2.74 * 0.8 * alpha;
  EXPECT_LT(alpha, 1);
  double foot = -1e9;
  for (const auto& c : corner.at("cases"))
    if (c.at("direction") == "X") foot = std::max(foot, n(c.at("foot_kn")));
  EXPECT_NEAR(foot, own + up - n(corner.at("nw_kn")), 1e-6);
  EXPECT_TRUE(corner.at("pull_known").get<bool>()) << corner.dump().substr(0, 900);
  EXPECT_EQ(link(joints, "wall_lines", "せん断").at("worked"), 16);
  EXPECT_EQ(link(joints, "posts", "軸力").at("none"), 0);
  // 接合部 -> 土台: the pull; 鉛直構面 -> 土台: the line's strength
  const json sill = chapter("sill");
  const json under = by(sill.at("columns"), "key", corner.at("column"));
  EXPECT_NEAR(n(under.at("pull_kn")), n(corner.at("ends").at("foot").at("pull_kn")), 1e-3);
  const json line = by(sill.at("lines"), "key", "X@0");
  EXPECT_NEAR(n(line.at("q_kn")), n(s1.at("pa_kn")[0]) + n(by(walls.at("walls"), "id", "T1").at("qa_kn")[0]), 1e-3);
  // 接合部 -> 柱: the compression of the other push, before the axial force
  double push = 0;
  for (const auto& c : corner.at("cases")) {
    push = std::max(push, -n(c.at("own_foot_kn")) - n(c.at("upper_press_kn")));  // (structaudit3: of the earthquake's α and the wind's the one that presses more)
  }
  const json force = posts.at("member_forces").at(post.at("key").get<std::string>());
  EXPECT_NEAR(n(force.at("k").at("n_kn")), push, 1e-3);
  EXPECT_EQ(link(posts, "joints", "圧縮").at("none"), 0) << posts.at("missing").dump();
  EXPECT_EQ(link(posts, "wind", "速度圧").at("worked"), 1);
  for (const auto& c : posts.at("columns"))  // the wind on an outer column's face is there
    for (const auto& f : c.at("face")) EXPECT_TRUE(f.at("m_knm").is_number());
  // 柱 -> 断面
  const json members = chapter("members");
  EXPECT_EQ(link(members, "posts", "軸力").at("none"), 0) << members.at("links").dump();
  // 地震力・風圧力 -> 転倒; 接地圧・鉛直構面 -> 基礎梁
  ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"source", test::kLinkSource}});
  ok("set_foundation_pressure", {{"concrete_unit", {{"kn_m3", 23}, {"source", test::kLinkSource}}}, {"qa_short", {{"kn_m2", 100}, {"source", test::kLinkSource}}}});
  const json pressure = chapter("pressure");
  ASSERT_EQ(pressure.at("regions").size(), 3u) << pressure.dump().substr(0, 600);
  const double q1 = n(seismic.at("storeys")[0].at("qi_kn")), q2 = n(seismic.at("storeys")[1].at("qi_kn"));
  EXPECT_NEAR(n(pressure.at("overturning")[0].at("moment_knm")), q1 * n(pressure.at("storeys")[0].at("arm_m")) + q2 * n(pressure.at("storeys")[1].at("arm_m")), 1e-6);
  EXPECT_EQ(link(pressure, "seismic", "地震").at("worked"), 2);
  EXPECT_EQ(link(pressure, "wind", "風").at("worked"), 4);
  // 梁の検定の続き: an upper wall's shear per metre is the 鉛直構面 chapter's, before the reduction of a wall on a beam.
  const json details = chapter("beam_details");
  EXPECT_EQ(link(details, "wall_lines", "梁に載る耐力壁").at("worked"), 8);
  EXPECT_EQ(link(details, "wall_lines", "梁に載る耐力壁").at("none"), 0);
  for (const auto& b : details.at("beams"))
    for (const auto& span : b.at("spans"))
      if (span.at("walls").is_object())
        for (const auto& p : span.at("walls").at("panels")) EXPECT_NEAR(n(p.at("plus_kn_m")), n(by(walls.at("walls"), "id", p.at("id")).at("pa_kn")[0]) / 1.82, 1e-3);
  const json beams = chapter("foundation_beams");
  for (std::size_t i = 0; i < 3; ++i)
    EXPECT_NEAR(n(by(beams.at("regions"), "name", pressure.at("regions")[i].at("name")).at("pressure_kn_m2")), n(pressure.at("regions")[i].at("pressure_kn_m2")), 1e-9);
  const json foundationWall = by(beams.at("walls"), "id", "S2");
  EXPECT_NEAR(n(foundationWall.at("qa_plus_kn")), n(s2.at("pa_kn")[0]), 1e-9);
  EXPECT_NEAR(n(foundationWall.at("factor")), alpha, 1e-9);
}

// Nothing given but the model: every chapter that leans on another says which one stops it, and none is a pass.
TEST_F(Link1, AChapterThatIsNotEvaluatedStopsTheNextOnes) {
  house();
  const json seismic = chapter("seismic"), walls = chapter("wall_lines");
  ASSERT_NE(seismic.at("status"), "ok");
  EXPECT_EQ(walls.at("status"), "not_evaluated");
  EXPECT_TRUE(tells(walls.at("missing"), "前の章「重さと地震力」が未評価")) << walls.at("missing").dump();
  EXPECT_TRUE(tells(walls.at("missing"), "前の章「風圧力」が未評価"));
  EXPECT_EQ(link(walls, "seismic", "地震").at("none"), 2);
  for (const char* id : {"diaphragm", "joints", "sill", "posts", "members", "beam_details", "pressure", "foundation_beams"}) {
    const json one = chapter(id);
    EXPECT_NE(one.value("status", std::string("not_evaluated")), "within") << id;
    EXPECT_TRUE(tells(one.at("missing"), "前の章「")) << id << " " << one.at("missing").dump().substr(0, 900);
    for (const auto& s : one.at("missing")) EXPECT_LT(s.get<std::string>().size(), 600u) << id << s;  // the reasons do not pile up
  }
  const json joints = chapter("joints");
  for (const auto& c : joints.at("columns"))
    for (const char* end : {"head", "foot"}) EXPECT_NE(c.at("ends").at(end).at("status"), "within");
  const json all = ok("structural_checks");
  EXPECT_EQ(all.at("status"), "not_evaluated");
  EXPECT_FALSE(all.at("missing").empty());
}

// The person's value goes first, is told as theirs, and is what the chapters after it take.
TEST_F(Link1, ThePersonsValueGoesFirst) {
  house();
  loads();
  const json before = chapter("wall_lines");
  ok("set_wall_line_inputs", {{"inputs", test::linkWallInputs({{"1", {{"qe_kn", 33}, {"qe_source", test::kLinkSource}}}})}});
  json walls = chapter("wall_lines");
  EXPECT_EQ(wallStorey(walls, 0, 0).at("qe_kn"), 33);
  EXPECT_EQ(wallStorey(walls, 0, 0).at("qe_from").get<std::string>().rfind("入力の値", 0), 0u);
  EXPECT_EQ(wallStorey(walls, 1, 0).at("qe_kn"), wallStorey(before, 1, 0).at("qe_kn"));
  EXPECT_EQ(link(walls, "seismic", "地震").at("given"), 1);
  EXPECT_EQ(link(walls, "seismic", "地震").at("worked"), 1);
  double shares = 0;
  const json floors = chapter("diaphragm");
  for (const auto& l : floors.at("storeys")[0].at("directions")[0].at("lines"))
    if (l.at("lower").is_object()) shares += n(l.at("lower").at("k_kn"));
  EXPECT_NEAR(shares, n(wallStorey(walls, 0, 0).at("total").at("qe_kn")), 1e-9);  // from the 33
  EXPECT_NE(shares, n(wallStorey(before, 0, 0).at("total").at("qe_kn")));
  // the walls' shear per metre, and an axial force by the column's role: both before the chapters' own
  ok("set_column_joint_check", {{"unit_shear", {{"kn_m", 1.0}, {"source", test::kLinkSource}}}, {"axial", {{"role:column", {{"n_kn", 3}, {"source", test::kLinkSource}}}}}});
  const json joints = chapter("joints");
  EXPECT_EQ(link(joints, "wall_lines", "せん断").at("given"), 16);
  int theirs = 0;
  for (const auto& c : joints.at("columns"))
    if (!c.at("through").get<bool>()) {
      EXPECT_EQ(c.at("nw_kn"), 3);
      ++theirs;
    }
  EXPECT_GT(theirs, 0);
  EXPECT_EQ(link(joints, "posts", "軸力").at("given"), theirs);
  // the sill's own pull
  const std::string key = chapter("sill").at("columns")[0].at("key");
  ok("set_sill_check", {{"columns", {{key, {{"pull_kn", 7.5}, {"source", test::kLinkSource}}}}}});
  EXPECT_EQ(chapter("sill").at("columns")[0].at("pull_kn"), 7.5);
  EXPECT_EQ(link(chapter("sill"), "joints", "引抜き").at("given"), 1);
  // the overturning's storey shear
  const std::string first = chapter("pressure").at("storeys")[0].at("name");
  ok("set_foundation_pressure", {{"storeys", {{first, {{"q_earthquake_kn", 44}, {"source", test::kLinkSource}}}}}});
  EXPECT_EQ(link(chapter("pressure"), "seismic", "地震").at("given"), 1);
}

// The model changed: every chapter's answer is another one at once; undone: the first again, letter for letter.
TEST_F(Link1, NoAnswerIsOlderThanTheModel) {
  house();
  loads();
  std::map<std::string, std::string> first;
  const std::vector<std::string> ids = {"seismic", "wall_lines", "diaphragm", "joints", "posts", "sill", "pressure"};
  for (const auto& id : ids) first[id] = chainAnswer(m.document(), id);
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"n_m2", 900}, {"source", test::kLinkSource}}}}}});  // a much heavier ceiling
  for (const auto& id : ids) EXPECT_NE(chainAnswer(m.document(), id), first[id]) << id;
  m.undo();
  for (const auto& id : ids) EXPECT_EQ(chainAnswer(m.document(), id), first[id]) << id;
}

// One page: the greatest ratio of the book's own, and the book's table of what each chapter took.
TEST_F(Link1, TheOverviewHasTheBooksNumbers) {
  house();
  loads();
  const json all = ok("structural_checks");
  const StructuralReport book = structuralReport(m.document());
  double most = -1;
  int within = 0, over = 0, open = 0;
  for (const auto& r : book.ratios) {
    if (r.state == "以内") ++within;
    else if (r.state == "超える") ++over;
    else if (r.state != "対象外") ++open;
    if ((r.state == "以内" || r.state == "超える") && r.ratio) most = std::max(most, *r.ratio);
  }
  ASSERT_GT(most, 0);
  EXPECT_NEAR(n(all.at("worst").at("ratio")), most, 1e-12);
  EXPECT_EQ(all.at("counts").at("以内"), within);
  EXPECT_EQ(all.at("counts").at("超える"), over);
  EXPECT_EQ(all.at("counts").at("未評価"), open);
  EXPECT_EQ(all.at("over").size(), static_cast<std::size_t>(over));
  EXPECT_NE(all.at("status"), "within");  // the 金物, the soil ... are not given
  EXPECT_NE(all.at("notice").get<std::string>().find("参考値"), std::string::npos);
  EXPECT_EQ(all.at("rows").size(), all.at("chapters").size());
  for (const auto& c : all.at("chapters"))
    if (c.at("counts").at("未評価") > 0) EXPECT_GT(c.at("missing").size(), 0u) << c.at("id");  // also when only its rows tell it
  int tables = 0;
  for (const auto& c : book.chapters)
    for (const auto& a : c.answers)
      for (const auto& t : a.tables) tables += t.title.find("前の章から受けた値") != std::string::npos;
  EXPECT_GE(tables, 6);
}
