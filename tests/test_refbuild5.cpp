// Lane refbuild5 (docs/lanes/refbuild5.md): 軒の腕木. noboribari.eave_joint "arms": the 登り梁 stop at the 桁's inner face
// and the eave is carried by shallow members (role eave_arm) beside them, over the 桁, out to the eave and back inside.
#include <gtest/gtest.h>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
struct RefBuild5 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json call(const std::string& command, json args, bool ok = true) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_EQ(r.value("ok", false), ok) << command << ": " << r.dump().substr(0, 600);
    return ok ? r.value("result", json::object()) : r;
  }
  json frame(json inputs = json::object(), bool ok = true) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args, ok);
    if (ok) frameId = r.value("frame", frameId);
    return r;
  }
  double eave(const json& r) {
    const std::string id = r.at("levels").at("eave_top");
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE();
    return 0;
  }
  // A one-storey house, a roof on its 桁, 登り梁 with 腕木; the roof put at the height asked, the frame made again.
  double plate = 0;
  json house(const std::string& kind, json nobori = json::object(), json roofMore = json::object(), json more = json::object()) {
    json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}};
    inputs.merge_patch(more);
    plate = eave(frame(inputs));
    json roof = {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})},
                 {"kind", kind}, {"height", plate}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}};
    roof.merge_patch(roofMore);
    call("create_roof", roof);
    json n = {{"eave_joint", "arms"}};
    n.merge_patch(nobori);
    const json first = frame({{"roof_framing", "noboribari"}, {"noboribari", n}});
    for (const auto& z : first.at("noboribari"))
      if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) call("change_roof", z.at("roof_adjust").at("change_roof"));
    return frame();
  }
  std::vector<const Object*> parts(const std::string& role) const {
    std::vector<const Object*> out;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == role && o.attributes.count("frame_key")) out.push_back(&o);
    return out;
  }
  json rows(const std::string& rule) {
    json out = json::array();
    const json report = call("check_frame", {{"frame", frameId}, {"rules", {rule}}});
    for (const auto& r : report.at("results"))
      if (r.value("rule", std::string()) == rule) out.push_back(r);
    return out;
  }
  int count(const json& list, const std::string& status) {
    int n = 0;
    for (const auto& r : list) n += r.value("status", std::string()) == status;
    return n;
  }
  double common(const Object& a, const Object& b) {
    BRepAlgoAPI_Common op(m.document().worldShape(a), m.document().worldShape(b));
    GProp_GProps g;
    BRepGProp::VolumeProperties(op.Shape(), g);
    return g.Mass();
  }
  static bool warned(const json& r, const std::string& text) {
    for (const auto& w : r.value("warnings", json::array()))
      if (w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
};
}  // namespace

// A 切妻 with overhangs all round: one arm beside every 登り梁, on the 桁, 600 out and 1,200 back; the 登り梁 stop at the
// 桁's inner face; nothing lies in anything else; the drawings, the take-off and the check tell the same.
TEST_F(RefBuild5, AGableRoofsEavesOnArms) {
  const json r = house("gable");
  const auto beams = parts("sloped_beam"), arms = parts("eave_arm"), plates = parts("eave_beam");
  ASSERT_FALSE(beams.empty());
  ASSERT_EQ(arms.size(), beams.size());
  const json& zone = r.at("noboribari").at(0);
  EXPECT_TRUE(zone.at("seat_conflicts").empty()) << zone.dump();
  EXPECT_TRUE(zone.at("roof_adjust").is_null()) << zone.dump();
  EXPECT_EQ(zone.at("eave_arms").at("count"), arms.size());
  EXPECT_EQ(zone.at("eave_arms").at("left_out"), 0);
  EXPECT_TRUE(warned(r, "軒の腕木"));
  EXPECT_FALSE(warned(r, "残りの軒を受ける"));
  for (const Object* a : arms) {
    const TopoDS_Shape shape = m.document().worldShape(*a);
    EXPECT_TRUE(BRepCheck_Analyzer(shape).IsValid());
    EXPECT_NEAR(std::stod(a->attributes.at("overhang_mm")), 600, 1);
    EXPECT_NEAR(std::stod(a->attributes.at("back_mm")), 1200, 1);
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*a).Get(x0, y0, z0, x1, y1, z1);
    EXPECT_NEAR(y1 - y0, 1800, 2);
    EXPECT_TRUE(std::abs(y0 + 600) < 1 || std::abs(y1 - 6 * M - 600) < 1);
    EXPECT_GT(x0, -451);
    EXPECT_LT(x1, 8 * M + 451);
    for (const Object* b : beams) EXPECT_LT(common(*a, *b), 1.0) << a->name << " / " << b->name;
  }
  for (const Object* b : beams) {
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*b).Get(x0, y0, z0, x1, y1, z1);
    EXPECT_GT(y0, 40);  // inside the 桁, not out to the eave
    EXPECT_LT(y1, 6 * M - 40);
  }
  // the check: every arm held, its strength not said; the fastening not given; no new clash
  const json held = rows("NOB-07");
  EXPECT_EQ(held.size(), arms.size());
  EXPECT_EQ(count(held, "pass"), static_cast<int>(arms.size())) << held.dump().substr(0, 900);
  EXPECT_NE(held.at(0).at("message").get<std::string>().find("強さは未評価"), std::string::npos);
  EXPECT_EQ(count(rows("NOB-01"), "pass"), static_cast<int>(beams.size()));
  EXPECT_EQ(count(rows("NOB-04"), "fail"), 0);
  const json clash = rows("COM-01");
  EXPECT_EQ(count(clash, "fail"), 0) << clash.dump().substr(0, 1500);
  bool open = false;
  for (const auto& row : rows("NOB-05"))
    if (row.at("measured").value("joint", std::string()) == "eave_arm") open = row.at("status") == "not_evaluated";
  EXPECT_TRUE(open);
  // the take-off: its own mark
  int counted = 0;
  const json taken = call("take_off", json::object());  // (kept: the loop reads it)
  for (const auto& row : taken.at("rows"))
    if (row.value("role", std::string()) == "eave_arm") {
      counted += row.at("count").get<int>();
      EXPECT_EQ(row.at("mark").get<std::string>().substr(0, 2), "UN");
    }
  EXPECT_EQ(counted, static_cast<int>(arms.size()));
  // the 小屋伏図: their marks, one line of how they are set out, the heights' names
  const auto spec = draw::framingView(m.document(), "roof");
  ASSERT_TRUE(spec);
  const auto plan = draw::makeView(m.document(), *spec);
  ASSERT_TRUE(plan) << plan.error();
  EXPECT_TRUE(std::any_of(plan->members.begin(), plan->members.end(), [](const auto& k) { return k.text.rfind("UN", 0) == 0; }));
  const auto noted = [](const draw::View& v, const std::string& text) {
    return std::any_of(v.calculationNotes.begin(), v.calculationNotes.end(), [&](const std::string& n) { return n.find(text) != std::string::npos; });
  };
  EXPECT_TRUE(noted(*plan, "外へ 600／内へ 1,200（" + std::to_string(arms.size()) + " 本）"));
  EXPECT_TRUE(noted(*plan, "腕木天端（軒先）"));
  EXPECT_FALSE(noted(*plan, "登り梁天端（軒先）"));
  // the 軸組図 across the house: the arm's reach from the 桁芯
  draw::ViewSpec side;
  side.kind = draw::ViewKind::Section;
  side.frame = gp_Ax3(gp_Pnt(2 * M - 200, 0, 0), gp_Dir(-1, 0, 0), gp_Dir(0, -1, 0));
  side.sectionDepth = 1500;
  const auto cut = draw::makeView(m.document(), side);
  ASSERT_TRUE(cut) << cut.error();
  EXPECT_TRUE(std::any_of(cut->dimensions.begin(), cut->dimensions.end(), [](const auto& d) { return d.text == "持ち出し 600"; }));
  // read back
  EXPECT_EQ(call("sloped_beams", json::object()).at("frames").at(0).at("eave_arms").size(), arms.size());
}

// An arm taken away: its 登り梁 has nothing under the eave beside it.
TEST_F(RefBuild5, AMissingArmIsToldAsAFailure) {
  house("gable");
  call("delete", {{"ids", {parts("eave_arm").front()->id}}});
  const json r = rows("NOB-07");
  ASSERT_EQ(count(r, "fail"), 1) << r.dump().substr(0, 900);
}

// The choices: the run back, the fastening, the section; a short run back is told; bad ones are refused.
TEST_F(RefBuild5, TheChoicesOfTheArms) {
  const json r = house("gable", {{"eave_arm_back", 700}, {"eave_arm_hardware", "ひねり金物 A"}}, json::object(), {{"sections", {{"eave_arm", "TIMBER-45x90"}}}});
  EXPECT_TRUE(warned(r, "2 倍（慣行の目安）より短い"));
  EXPECT_EQ(r.at("noboribari").at(0).at("eave_arms").at("section"), "TIMBER-45x90");
  const auto arms = parts("eave_arm");
  ASSERT_FALSE(arms.empty());
  EXPECT_NEAR(std::stod(arms.front()->attributes.at("back_mm")), 700, 1);
  EXPECT_EQ(count(rows("NOB-07"), "not_evaluated"), static_cast<int>(arms.size()));
  bool given = false;
  for (const auto& row : rows("NOB-05"))
    if (row.at("measured").value("joint", std::string()) == "eave_arm") given = row.at("status") == "pass";
  EXPECT_TRUE(given);
  frame({{"noboribari", {{"eave_arm_back", 50}}}}, false);
  frame({{"noboribari", {{"eave_joint", "arm"}}}}, false);
  frame({{"sections", {{"eave_arm", "TIMBER-105x120"}, {"sloped_beam", "TIMBER-105x150"}}}, {"noboribari", {{"eave_arm_back", nullptr}}}}, true);
  // back to a seated 登り梁: no arms left
  frame({{"noboribari", {{"eave_joint", "nosekake"}}}});
  EXPECT_TRUE(parts("eave_arm").empty());
}

// A 片流れ, and a 寄棟 (its 隅木 still run out to the eave, told with what they lose over the 桁).
TEST_F(RefBuild5, AShedRoof) {
  const json r = house("shed");
  const auto arms = parts("eave_arm");
  ASSERT_FALSE(arms.empty());
  EXPECT_EQ(arms.size(), parts("sloped_beam").size());
  EXPECT_EQ(count(rows("NOB-07"), "pass"), static_cast<int>(arms.size()));
  EXPECT_EQ(count(rows("COM-01"), "fail"), 0);
}
TEST_F(RefBuild5, AHipRoof) {
  const json r = house("hip");
  const auto arms = parts("eave_arm");
  ASSERT_FALSE(arms.empty());
  const json& zone = r.at("noboribari").at(0);
  EXPECT_TRUE(zone.at("seat_conflicts").empty()) << zone.at("seat_conflicts").dump();
  EXPECT_GT(zone.at("eave_arms").at("hip_cut_mm").get<double>(), 0);
  EXPECT_TRUE(warned(r, "隅木・谷木は腕木にせず"));
  EXPECT_EQ(count(rows("NOB-07"), "fail"), 0) << rows("NOB-07").dump().substr(0, 900);
  const json clash = rows("COM-01");
  EXPECT_EQ(count(clash, "fail"), 0) << clash.dump().substr(0, 1500);
}
