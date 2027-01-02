// Lane roofparts1, その 2 (docs/lanes/roofparts1.md): the 野地板, the 鼻隠し and the けらばの腕木 of a roof frame, for every 小屋組, only
// where the frame's inputs name them.
#include <gtest/gtest.h>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/ConstructionRoofParts.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/SpecInputs.h"
#include "sbr/doc/SpecSheet.h"
#include "sbr/draw/Drawing.h"
#include "ExampleHouse.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const json kBoards = {{"thickness", 12}, {"material", "構造用合板 特類"}, {"fixing", "N50 @150"}};
const json kFascia = {{"thickness", 24}, {"depth", 180}};
const json kArms = {{"section", "TIMBER-45x105"}, {"spacing", 455}};
struct RoofParts2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId, roofId;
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
  // A one-storey house with a roof on its 桁, the frame made again under it (a 登り梁 roof put at the height it asks).
  json house(const std::string& kind, bool nobori, json more = json::object(), const std::string& joint = "nosekake", const json& moreInputs = json::object()) {
    json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}};
    inputs.merge_patch(moreInputs);
    const json r = frame(inputs);
    double plate = 0;
    for (const auto& l : m.levels())
      if (l.id == r.at("levels").at("eave_top").get<std::string>()) plate = l.elevation;
    json roof = {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})},
                 {"kind", kind}, {"height", plate}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 455}};
    roof.merge_patch(more);
    const json made = call("create_roof", roof);
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "roof") roofId = o.id;
    if (!nobori) return frame();
    const json first = frame({{"roof_framing", "noboribari"}, {"noboribari", {{"eave_joint", joint}}}});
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
  // The frame as it stands: every part's key, role, words and shared definition.
  json standing() const {
    json out = json::object();
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second.rfind("grid/", 0) != 0) {
        const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
        out[k->second] = {{"attributes", o.attributes}, {"definition", ref ? ref->definitionId : std::string()}};
      }
    return out;
  }
  json rows(const std::string& rule) {
    json out = json::array();
    const json report = call("check_frame", {{"frame", frameId}, {"rules", {rule}}});
    for (const auto& r : report.at("results"))
      if (r.value("rule", std::string()) == rule) out.push_back(r);
    return out;
  }
  static int count(const json& list, const std::string& status) {
    int n = 0;
    for (const auto& r : list) n += r.value("status", std::string()) == status;
    return n;
  }
  double volume(const TopoDS_Shape& s) const {
    GProp_GProps g;
    BRepGProp::VolumeProperties(s, g);
    return g.Mass();
  }
  double common(const Object& a, const Object& b) const {
    if (m.document().worldBounds(a).IsOut(m.document().worldBounds(b))) return 0;
    BRepAlgoAPI_Common op(m.document().worldShape(a), m.document().worldShape(b));
    return volume(op.Shape());
  }
  // No two of the new parts, nor one of them and the 小屋組, in one place.
  void clear() {
    const std::vector<std::string> made = {"roof_sheathing", "fascia", "verge_arm"};
    for (const auto& role : made)
      for (const Object* a : parts(role)) {
        EXPECT_TRUE(BRepCheck_Analyzer(m.document().worldShape(*a)).IsValid()) << a->name;
        for (const char* other : {"roof_sheathing", "fascia", "verge_arm", "rafter", "hip_rafter", "valley_rafter", "sloped_beam", "ridge", "purlin", "eave_beam", "blocking",
                                  "eave_arm", "roof_post", "column", "stud"})
          for (const Object* b : parts(other))
            if (a->id != b->id)
              EXPECT_LT(common(*a, *b), 1.0) << a->name << " / " << b->name;
      }
  }
  double planes() const {  // the roof's underside along its slopes, m2
    double area = 0;
    for (const auto& roof : construction::roofsToFit(m.document(), gp_Trsf()))
      for (const auto& p : roof.planes) area += p.planArea() * std::sqrt(1 + p.slope() * p.slope()) / 1e6;
    return area;
  }
  double boards() const {
    double area = 0;
    for (const Object* o : parts("roof_sheathing")) {
      area += std::stod(o->attributes.at("area_m2"));
      EXPECT_NEAR(volume(m.document().worldShape(*o)) / 12 / 1e6, std::stod(o->attributes.at("area_m2")), .02);
    }
    return area;
  }
  static bool warned(const json& r, const std::string& text) {
    for (const auto& w : r.value("warnings", json::array()))
      if (w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  static bool noted(const draw::View& v, const std::string& text) {
    return std::any_of(v.calculationNotes.begin(), v.calculationNotes.end(), [&](const std::string& n) { return n.find(text) != std::string::npos; });
  }
};
}  // namespace

// 和小屋, 切妻: a board per plane, the 鼻隠し along both eaves jointed on 垂木, the 垂木 cut plumb behind it; no 腕木 (told); chosen, made
// again on another roof, and taken off, the frame is as it was.
TEST_F(RoofParts2, AWagoyaGable) {
  house("gable", false);
  const json before = standing();
  EXPECT_TRUE(parts("roof_sheathing").empty() && parts("fascia").empty() && parts("verge_arm").empty());
  const json r = frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}, {"verge_arms", kArms}}}});
  ASSERT_EQ(r.at("roof_parts").size(), 1u) << r.dump().substr(0, 400);
  const json& note = r.at("roof_parts").at(0);
  EXPECT_EQ(note.at("verge_arms").at("status"), "not_needed");
  EXPECT_TRUE(parts("verge_arm").empty());
  ASSERT_EQ(parts("roof_sheathing").size(), 2u);
  EXPECT_NEAR(boards(), planes(), planes() * .01);
  // 8 × 910 + 2 × 455 = 8,190 mm on each eave, in pieces of 4 m at most
  ASSERT_EQ(note.at("fascia").at("eaves").size(), 2u) << note.dump();
  EXPECT_EQ(note.at("fascia").at("length_mm"), 2 * 8190);
  const auto fascia = parts("fascia");
  EXPECT_EQ(fascia.size(), 6u);
  for (const Object* f : fascia) {
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*f).Get(x0, y0, z0, x1, y1, z1);
    EXPECT_NEAR(z1 - z0, 180, 1);
    EXPECT_NEAR(y1 - y0, 24, 1);
    EXPECT_LE(x1 - x0, 4001);
    EXPECT_TRUE(std::abs(y1 + 600) < 1 || std::abs(y0 - 6 * M - 600) < 1) << y0 << " " << y1;  // outside the eave's line
    if (f->attributes.count("joint_on")) {
      bool onRafter = false;
      for (const Object* b : parts("rafter")) {
        double rx0, ry0, rz0, rx1, ry1, rz1;
        m.document().worldBounds(*b).Get(rx0, ry0, rz0, rx1, ry1, rz1);
        onRafter |= std::abs((rx0 + rx1) / 2 - x0) < 1 || std::abs((rx0 + rx1) / 2 - x1) < 1;
      }
      EXPECT_TRUE(onRafter) << f->name;
    }
  }
  for (const Object* b : parts("rafter")) EXPECT_EQ(b->attributes.count("plumb_end"), 1u);
  clear();
  EXPECT_TRUE(construction::membersThroughRoofs(m.document()).empty());
  EXPECT_EQ(count(rows("COM-01"), "fail"), 0);
  EXPECT_EQ(count(rows("COM-02"), "fail"), 0) << rows("COM-02").dump().substr(0, 900);
  EXPECT_TRUE(warned(r, "釘")) << r.at("warnings").dump();
  // made again with nothing said, on a steeper roof with a deeper eave: the choice and the sizes stay, the shape follows
  call("change_roof", {{"id", roofId}, {"pitch", 5}, {"eave", 750}});
  const json again = frame();
  EXPECT_EQ(again.at("roof_parts").at(0).at("fascia").at("depth"), 180);
  ASSERT_EQ(parts("roof_sheathing").size(), 2u);
  EXPECT_NEAR(boards(), planes(), planes() * .01);
  clear();
  // back, and off
  call("change_roof", {{"id", roofId}, {"pitch", 4}, {"eave", 600}});
  const json off = frame({{"roof_parts", nullptr}});
  EXPECT_TRUE(off.at("roof_parts").empty());
  EXPECT_EQ(standing(), before);
}

// 寄棟 (和小屋): four boards and four eaves, the 鼻隠し meeting at the corners, the 隅木 cut back to them; no けらば.
TEST_F(RoofParts2, AHipRoof) {
  house("hip", false);
  const json r = frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}}}});
  const json& note = r.at("roof_parts").at(0);
  EXPECT_EQ(parts("roof_sheathing").size(), 4u);
  EXPECT_NEAR(boards(), planes(), planes() * .01);
  EXPECT_EQ(note.at("fascia").at("eaves").size(), 4u) << note.dump();
  EXPECT_EQ(note.at("fascia").at("hips_cut"), 4) << note.dump();
  clear();
  EXPECT_EQ(count(rows("COM-01"), "fail"), 0) << rows("COM-01").dump().substr(0, 900);
  EXPECT_EQ(count(rows("COM-02"), "fail"), 0) << rows("COM-02").dump().substr(0, 900);
}

// 登り梁, 切妻: the 腕木 in place of the けらばの登り梁＋出し桁, on the gable's 登り梁 and held by the next one.
TEST_F(RoofParts2, ANoboribariGable) {
  house("gable", true);
  const json before = standing();
  int verge = 0;
  for (const Object* b : parts("eave_beam")) verge += b->attributes.count("eave_to_verge");  // lane frameends1: the two walls' own 桁
  EXPECT_EQ(verge, 2);
  const json r = frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}, {"verge_arms", kArms}}}});
  for (const Object* b : parts("eave_beam")) EXPECT_EQ(b->attributes.count("verge_eave") + b->attributes.count("eave_to_verge"), 0u);
  const json& note = r.at("roof_parts").at(0);
  EXPECT_EQ(note.at("verge_arms").at("verges").size(), 4u) << note.dump();
  const auto arms = parts("verge_arm");
  ASSERT_GT(arms.size(), 20u) << note.dump();
  EXPECT_EQ(note.at("verge_arms").at("arms"), arms.size());
  for (const Object* a : arms) {
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*a).Get(x0, y0, z0, x1, y1, z1);
    EXPECT_TRUE(std::abs(x0 + 455) < 1 || std::abs(x1 - 8 * M - 455) < 1) << x0 << " " << x1;
    EXPECT_EQ(a->attributes.at("overhang_mm"), "455");
    EXPECT_EQ(a->attributes.at("back_mm"), "910");
  }
  clear();
  EXPECT_EQ(parts("roof_sheathing").size(), 2u);
  EXPECT_NEAR(boards(), planes(), planes() * .01);
  EXPECT_EQ(note.at("fascia").at("status"), "made") << note.dump();
  EXPECT_TRUE(construction::membersThroughRoofs(m.document()).empty());
  const json held = rows("NOB-08");
  EXPECT_EQ(count(held, "pass"), static_cast<int>(arms.size())) << held.dump().substr(0, 900);
  EXPECT_NE(held.at(0).at("message").get<std::string>().find("未評価"), std::string::npos);
  EXPECT_EQ(count(rows("COM-01"), "fail"), 0) << rows("COM-01").dump().substr(0, 900);
  EXPECT_EQ(count(rows("COM-02"), "fail"), 0) << rows("COM-02").dump().substr(0, 900);
  // an arm taken away by hand is told
  std::vector<std::string> ids;
  for (const Object* a : arms) ids.push_back(a->id);
  call("delete", {{"ids", ids}});
  EXPECT_EQ(count(rows("NOB-08"), "fail"), 1);
  call("undo", json::object());
  // off again: as before
  frame({{"roof_parts", nullptr}});
  EXPECT_EQ(standing(), before);
}

// 登り梁, 片流れ: nothing carried its verges before (told); now the 腕木 do, on both sides; the 鼻隠し on the low edge alone.
TEST_F(RoofParts2, ANoboribariShed) {
  house("shed", true);
  const json r = frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}, {"verge_arms", kArms}}}});
  const json& note = r.at("roof_parts").at(0);
  EXPECT_EQ(note.at("verge_arms").at("verges").size(), 2u) << note.dump();
  EXPECT_EQ(note.at("verge_arms").at("status"), "made") << note.dump();
  EXPECT_EQ(note.at("fascia").at("eaves").size(), 1u) << note.dump();
  EXPECT_EQ(parts("roof_sheathing").size(), 1u);
  EXPECT_NEAR(boards(), planes(), planes() * .01);
  clear();
  EXPECT_EQ(count(rows("NOB-08"), "fail"), 0);
}
// 片流れ and 寄棟 of the other 小屋組: the same parts.
TEST_F(RoofParts2, AWagoyaShed) {
  house("shed", false);
  const json r = frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}}}});
  EXPECT_EQ(r.at("roof_parts").at(0).at("fascia").at("eaves").size(), 1u);
  EXPECT_EQ(parts("roof_sheathing").size(), 1u);
  EXPECT_FALSE(parts("fascia").empty());
  clear();
}
TEST_F(RoofParts2, ANoboribariHip) {
  house("hip", true);
  const json r = frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}, {"verge_arms", kArms}}}});
  const json& note = r.at("roof_parts").at(0);
  EXPECT_EQ(note.at("verge_arms").at("status"), "no_verge") << note.dump();
  EXPECT_EQ(parts("roof_sheathing").size(), 4u);
  EXPECT_EQ(note.at("fascia").at("eaves").size(), 4u);
  clear();
}

// An L with its 谷 (和小屋): the boards meet at the 谷 and the 棟, the 鼻隠し turn the inner corner too.
TEST_F(RoofParts2, AnLWithAValley) {
  house("gable", false, {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {4 * M, 6 * M}, {4 * M, 10 * M}, {0, 10 * M}})}});
  const json r = frame({{"y_bays", 10}, {"first_floor", {{"outline", json::array({{0, 0}, {8, 0}, {8, 6}, {4, 6}, {4, 10}, {0, 10}})}}}, {"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}}}});
  const json& note = r.at("roof_parts").at(0);
  EXPECT_GE(parts("roof_sheathing").size(), 4u) << note.dump();
  EXPECT_NEAR(boards(), planes(), planes() * .01);
  EXPECT_GE(note.at("fascia").at("eaves").size(), 4u) << note.dump();
  clear();
}

// Lane roofux1fix (docs/lanes/roofux1fix.md): 登り梁 let into the 桁 (大入れ): the roof's underside comes down to the 桁's top at its inner
// face, so boards run on to the eave stood in the 桁. They stop where they come down on it; the eave past it, with nothing to carry
// it, gets none, and it is said why.
TEST_F(RoofParts2, ANoboribariLetIntoTheGirder) {
  for (const char* kind : {"gable", "hip", "shed"}) {
    SCOPED_TRACE(kind);
    m.newDocument();
    frameId.clear();
    house(kind, true, json::object(), "ookire");
    const int before = count(rows("COM-01"), "fail") + count(rows("COM-02"), "fail");
    const json r = frame({{"roof_parts", {{"sheathing", kBoards}}}});
    clear();
    EXPECT_EQ(count(rows("COM-01"), "fail") + count(rows("COM-02"), "fail"), before) << rows("COM-01").dump().substr(0, 900);
    ASSERT_FALSE(parts("roof_sheathing").empty());
    const json& note = r.at("roof_parts").at(0).at("sheathing");
    EXPECT_GT(note.value("eaves_not_made", json::array()).size(), 0u) << note.dump();
    EXPECT_TRUE(warned(r, "軒先まで作っていません")) << r.at("warnings").dump();
    EXPECT_LT(boards(), planes() - 1);
    // its lower edge on the 桁's inner arris: the board reaches the 桁
    double low = 1e300, top = -1e300;
    for (const Object* b : parts("roof_sheathing")) {
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(*b).Get(x0, y0, z0, x1, y1, z1);
      low = std::min(low, z0);
    }
    for (const Object* b : parts("eave_beam")) {
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(*b).Get(x0, y0, z0, x1, y1, z1);
      top = std::max(top, z1);
    }
    EXPECT_NEAR(low, top, 1);
  }
}

// An L of 登り梁, 切妻 and 寄棟: the 谷木's square ends taken off under the boards.
TEST_F(RoofParts2, ANoboribariL) {
  const json l = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {4 * M, 6 * M}, {4 * M, 10 * M}, {0, 10 * M}});
  const json bays = {{"y_bays", 10}, {"first_floor", {{"outline", json::array({{0, 0}, {8, 0}, {8, 6}, {4, 6}, {4, 10}, {0, 10}})}}}};
  for (const char* kind : {"gable", "hip"})
    for (const char* joint : {"nosekake", "ookire", "arms"}) {
      SCOPED_TRACE(std::string(kind) + " " + joint);
      m.newDocument();
      frameId.clear();
      house(kind, true, {{"outline", l}}, joint, bays);
      ASSERT_FALSE(parts("valley_rafter").empty());
      const int before = count(rows("COM-01"), "fail") + count(rows("COM-02"), "fail");
      const json r = frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}}}});
      EXPECT_GE(parts("roof_sheathing").size(), 4u);
      clear();
      EXPECT_EQ(count(rows("COM-01"), "fail") + count(rows("COM-02"), "fail"), before) << rows("COM-01").dump().substr(0, 900);
      if (std::string(joint) != "ookire") EXPECT_NEAR(boards(), planes(), planes() * .01);
    }
}

// Lane roofux1fix: the upper roof's eave made longer over the lower one (example H): the gable's studs under the boards stop at the roof
// over them, not at the other roof's eave.
TEST_F(RoofParts2, AnUpperEaveOverALowerRoof) {
  test::exampleHouse(m, "h");
  frameId = call("check_frame", {{"rules", {"MOD-01"}}}).at("frame_settings").begin().key();
  ASSERT_FALSE(frameId.empty());
  std::vector<std::string> roofs;
  for (const auto& r : construction::roofsToFit(m.document(), gp_Trsf())) roofs.push_back(r.id);
  ASSERT_GE(roofs.size(), 2u);
  for (const auto& id : roofs) {
    SCOPED_TRACE(id);
    call("change_roof", {{"id", id}, {"eave", 900}});
    frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}}}});
    EXPECT_EQ(count(rows("COM-01"), "fail"), 0) << rows("COM-01").dump().substr(0, 900);
    for (const Object* board : parts("roof_sheathing"))
      for (const char* role : {"stud", "roof_post"})
        for (const Object* post : parts(role)) EXPECT_LT(common(*board, *post), 1.0) << board->name << " / " << post->name;
  }
}

// Lane roofux1fix: a roof changed after its frame was made is told by check_frame, the take-off and the material table until the frame is
// made again; a frame that fits, one moved with its house and one made before the roofs were kept say nothing.
TEST_F(RoofParts2, ARoofChangedSinceIsTold) {
  const auto told = [&] {
    const json found = rows("MOD-03"), taken = call("take_off", {{"system", "timber"}, {"include_csv", true}});
    const bool stale = !taken.at("stale_frames").empty();
    EXPECT_EQ(stale, count(found, "fail") == 1) << found.dump();
    EXPECT_EQ(found.size(), stale ? 1u : 0u);  // nothing at all when it fits
    EXPECT_EQ(taken.dump().find("要確認：屋根が変わりました。架構を作り直します") != std::string::npos, stale);
    EXPECT_EQ(construction::framesOffTheirRoofs(m.document()).size(), stale ? 1u : 0u);
    return stale;
  };
  for (const bool nobori : {false, true})
    for (const bool chosen : {false, true}) {
      SCOPED_TRACE(std::string(nobori ? "noboribari" : "wagoya") + (chosen ? " with boards" : ""));
      m.newDocument();
      frameId.clear();
      house("gable", nobori);
      if (chosen) frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}}}});
      EXPECT_FALSE(told());
      for (const json& change : {json{{"eave", 900}}, json{{"pitch", 5}}, json{{"kind", "hip"}}}) {
        json args = change;
        args["id"] = roofId;
        call("change_roof", args);
        EXPECT_TRUE(told()) << change.dump();
        call("undo", json::object());
        EXPECT_FALSE(told()) << change.dump();
      }
      call("add_roof_part", {{"kind", "skylight"}, {"roof", roofId}, {"at", {4 * M, 1.2 * M}}, {"width", 600}, {"length", 800}});
      EXPECT_TRUE(told());
      call("undo", json::object());
      EXPECT_FALSE(told());
      call("move", {{"ids", {roofId}}, {"vector", {0, 0, 200}}});
      EXPECT_TRUE(told());
      call("undo", json::object());
      // the whole house moved
      std::vector<std::string> all;
      for (const auto& o : m.document().objects())
        if (o.parent.empty()) all.push_back(o.id);
      call("move", {{"ids", all}, {"vector", {1234, -567, 0}}});
      EXPECT_FALSE(told());
      call("rotate", {{"ids", all}, {"axis_origin", {0, 0, 0}}, {"axis_direction", {0, 0, 1}}, {"angle", 30}});
      EXPECT_FALSE(told());
      call("undo", json::object());
      call("undo", json::object());
      // changed and made again
      call("change_roof", {{"id", roofId}, {"eave", 900}});
      EXPECT_TRUE(told());
      frame();
      EXPECT_FALSE(told());
      if (chosen) EXPECT_NEAR(boards(), planes(), planes() * .01);
      // the roof taken away
      call("delete", {{"ids", {roofId}}});
      EXPECT_TRUE(told());
    }
}
TEST_F(RoofParts2, AFrameOfAnEarlierVersionSaysNothing) {
  house("gable", false);
  call("change_roof", {{"id", roofId}, {"eave", 900}});
  std::string text = serializeDocument(m.document());
  Document kept, old;
  ASSERT_TRUE(deserializeDocument(text, kept));
  EXPECT_EQ(construction::framesOffTheirRoofs(kept).size(), 1u);  // saved and opened again: still told
  ASSERT_NE(text.find("roofs_followed"), std::string::npos);
  for (auto at = text.find("roofs_followed"); at != std::string::npos; at = text.find("roofs_followed", at)) text.replace(at, 14, "roofs_xxxxxxxx");
  ASSERT_TRUE(deserializeDocument(text, old));
  EXPECT_TRUE(construction::framesOffTheirRoofs(old).empty());
}

// The boards' thickness from the roof's build-up: changed, it is told only where the boards are made. And the same boards stand in the
// layers' table and in the take-off: said there, and only then.
TEST_F(RoofParts2, TheBuildUpAndTheBoardsCountedOnce) {
  house("gable", false);
  call("set_roof_type", {{"ids", {roofId}}, {"type", "metal_standing_seam"}});
  const auto once = [&] { return call("layer_quantities", json::object()).dump().find("両方を足さない") != std::string::npos; };
  EXPECT_FALSE(once());
  frame({{"roof_parts", {{"sheathing", json::object()}}}});
  EXPECT_TRUE(once());
  EXPECT_TRUE(rows("MOD-03").empty());
  frame({{"roof_parts", nullptr}});
  EXPECT_FALSE(once());
}

// The drawings, the tables and the take-off say the same parts, and nothing of them when not chosen.
TEST_F(RoofParts2, TheDrawingsAndTheTables) {
  house("gable", true);
  const auto plan = [&] {
    draw::ViewSpec spec = draw::framingView(m.document(), "roof").value();
    return draw::makeView(m.document(), spec).value();
  };
  for (const char* words : {"野地板：", "鼻隠し：", "けらばの腕木："}) EXPECT_FALSE(noted(plan(), words));
  frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}, {"verge_arms", kArms}}}});
  const draw::View v = plan();
  EXPECT_TRUE(noted(v, "野地板：厚 12、材料 構造用合板 特類、釘 N50 @150"));
  EXPECT_TRUE(noted(v, "鼻隠し：24×180（"));  // lane plainframe1 (10): without what is not given, which the check tells
  EXPECT_FALSE(noted(v, "未入力"));
  EXPECT_TRUE(std::any_of(v.leftOutWords.begin(), v.leftOutWords.end(), [](const std::string& w) { return w.find("鼻隠し：24×180、材料 未入力") != std::string::npos; }));
  EXPECT_TRUE(noted(v, "けらばの腕木：45×105、妻の壁芯から外へ 455／内へ 910"));
  const json taken = call("take_off", {{"system", "timber"}});
  std::map<std::string, json> rowsOf;
  for (const auto& row : taken.at("rows")) rowsOf[row.at("role")] = row;
  ASSERT_TRUE(rowsOf.count("roof_sheathing") && rowsOf.count("fascia") && rowsOf.count("verge_arm"));
  EXPECT_EQ(rowsOf["roof_sheathing"].at("section"), "厚12");
  EXPECT_EQ(rowsOf["roof_sheathing"].at("count"), 2);
  EXPECT_EQ(rowsOf["roof_sheathing"].at("unit"), "面");
  EXPECT_NEAR(rowsOf["roof_sheathing"].at("area_m2").get<double>(), boards(), .02);
  EXPECT_EQ(rowsOf["fascia"].at("section"), "24×180");
  EXPECT_EQ(rowsOf["fascia"].at("role_name"), "鼻隠し");
  EXPECT_EQ(rowsOf["verge_arm"].at("section"), "45×105");
}

// 下屋: its hipped roof ends at the upper storey's wall: the boards and the 鼻隠し stop at that wall's face, and stand in nothing.
TEST_F(RoofParts2, ALeanToAgainstTheUpperWall) {
  const json first = frame({{"x_bays", 8}, {"y_bays", 8}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"}, {"eave_projection", 0},  // (0: the 下屋's
                            // 妻の間柱 take the upper roof's overhanging 垂木 for their own: docs/lanes/roofparts1.md, 残り)
                            {"first_floor", {{"outline", json::array({{0, 0}, {8, 0}, {8, 4}, {6, 4}, {6, 8}, {2, 8}, {2, 4}, {0, 4}})}}},
                            {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
  double second = 0;
  for (const auto& l : m.levels())
    if (l.id == first.at("levels").at("second_fl").get<std::string>()) second = l.elevation;
  ASSERT_GT(second, 2000);
  call("create_roof", {{"outline", json::array({{2 * M, 4 * M}, {6 * M, 4 * M}, {6 * M, 8 * M}, {2 * M, 8 * M}})},
                       {"kind", "hip"}, {"wall_sides", {0}}, {"height", second}, {"pitch", 4}, {"eave", 750}});
  frame();
  const int fails = count(rows("COM-01"), "fail");
  const json r = frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}}}});
  int stopped = 0;
  for (const auto& note : r.at("roof_parts"))
    for (const auto& e : note.at("fascia").at("eaves")) stopped += e.value("stopped_at_wall", false);
  EXPECT_EQ(stopped, 2) << r.at("roof_parts").dump().substr(0, 1500);
  for (const char* role : {"fascia", "roof_sheathing"})
    for (const Object* p : parts(role)) {
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(*p).Get(x0, y0, z0, x1, y1, z1);
      EXPECT_GT(y0, 4 * M + 50) << p->name;
    }
  EXPECT_EQ(fails, 0);
  EXPECT_EQ(count(rows("COM-01"), "fail"), 0) << rows("COM-01").dump().substr(0, 900);
}

// 矩計図 and 部分詳細図（軒先）: the same parts named with their sizes; the note of what is not drawn leaves the 鼻隠し out.
TEST_F(RoofParts2, TheDetailDrawings) {
  house("gable", false);
  call("create_wall", {{"points", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}})}, {"height", 3300}, {"thickness", 150}});
  const auto said = [&] {
    std::string all = absentEavesNote(m.document());
    for (const auto& d : kanabakariDrawings(m.document())) {
      for (const auto& n : d.view.notes) all += n + "\n";
      for (const auto& n : d.view.calculationNotes) all += n + "\n";
    }
    return all;
  };
  const std::string before = said();
  EXPECT_NE(before.find("鼻隠しと破風"), std::string::npos) << before;
  EXPECT_EQ(before.find("野地板（架構の部材）"), std::string::npos);
  frame({{"roof_parts", {{"sheathing", kBoards}, {"fascia", kFascia}}}});
  const std::string after = said();
  EXPECT_NE(after.find("野地板（架構の部材）"), std::string::npos) << after;
  EXPECT_NE(after.find("鼻隠し（架構の部材）"), std::string::npos) << after;
  EXPECT_EQ(after.find("鼻隠しと破風"), std::string::npos) << after;
  bool eave = false;
  for (const auto& d : partialDetails(m.document()))
    for (const auto& row : d.table.rows)
      for (const auto& cell : row) eave |= cell.find("24×180") != std::string::npos;
  EXPECT_TRUE(eave);
}

// Lane roofux1fix: the 鼻隠し and the 野地板 are no structural timber: every sheet says the material given with them, or that it is not
// given, in one sentence; the 使用構造材料's (「それ以外」) is on none of them. The 腕木 carries: it is a structural timber's.
TEST_F(RoofParts2, OneSentenceOfTheMaterialOnEverySheet) {
  house("gable", true);
  call("create_wall", {{"points", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}})}, {"height", 3300}, {"thickness", 150}});
  call("set_structural_materials", {{"items", {{{"role", "default"}, {"material", "すぎ（架空）"}, {"grade", "E70 機械等級区分"}}}}});
  call("set_structural_materials", {{"items", {{{"role", "fascia"}, {"material", "すぎ（架空）"}}}}}, false);  // refused, with where it goes
  for (const bool given : {false, true}) {
    SCOPED_TRACE(given ? "given" : "not given");
    json fascia = kFascia, sheathing = {{"thickness", 12}};
    if (given) fascia["material"] = "ひのき（架空）", sheathing["material"] = "合板（架空）";
    frame({{"roof_parts", {{"sheathing", sheathing}, {"fascia", fascia}, {"verge_arms", kArms}}}});
    std::map<std::string, std::string> sheets;  // sheet -> all its words
    const auto table = [](const draw::Table& t) {
      std::string all;
      for (const auto& row : t.rows) {
        for (const auto& cell : row) all += cell + "|";
        all += "\n";
      }
      return all;
    };
    draw::View plan = draw::makeView(m.document(), draw::framingView(m.document(), "roof").value()).value();
    for (const auto& n : plan.calculationNotes) sheets["小屋伏図"] += n + "\n";
    for (const auto& n : plan.leftOutWords) sheets["小屋伏図"] += n + "\n";  // lane plainframe1 (10): as the check tells it
    for (const auto& d : kanabakariDrawings(m.document()))
      for (const auto& n : d.view.calculationNotes) sheets["矩計図"] += n + "\n";
    std::string eaveNotes;
    for (const auto& d : partialDetails(m.document())) {
      if (d.name.find("軒先") == std::string::npos) continue;
      sheets["部分詳細図"] += table(d.table);
      for (const auto& n : d.view.calculationNotes) eaveNotes += n;
    }
    EXPECT_NE(eaveNotes.find("標準の納まりで描いた所：軒先水切り"), std::string::npos) << eaveNotes;  // lane partshape1: drawn now
    EXPECT_EQ(eaveNotes.find("描いていない"), std::string::npos) << eaveNotes;
    sheets["仕様表"] = table(specificationTable(m.document()));
    sheets["特記仕様書"] = table(specSheetTable(m.document(), {}));
    for (const auto& line : construction::roofPartLines(m.document())) {
      if (line.role == "verge_arm") continue;
      EXPECT_NE(line.words.find(!given ? "材料 未入力" : line.role == "fascia" ? "材料 ひのき（架空）" : "材料 合板（架空）"), std::string::npos) << line.words;
      for (const auto& [sheet, words] : sheets) EXPECT_NE(words.find(line.words), std::string::npos) << sheet << " / " << line.words << "\n" << words.substr(0, 3000);
    }
    // where the person is sent for a value not given takes it (使用構造材料 refuses these two)
    for (const char* name : {"野地板", "鼻隠し"}) EXPECT_EQ(specPlaceOf("木工事", name).command, "set_roof_members") << name;
    EXPECT_EQ(specPlaceOf("木工事", "けらばの腕木").command, "set_structural_materials");
    const std::string structural = table(structuralMaterialTable(m.document()));
    EXPECT_EQ(structural.find("鼻隠し"), std::string::npos) << structural;
    EXPECT_NE(structural.find(given ? "合板（架空）|—" : "野地板|厚12|2|未入力|—"), std::string::npos) << structural;
    EXPECT_NE(structural.find("けらばの腕木|45×105"), std::string::npos) << structural;
    // no line of a 鼻隠し or a 野地板 has the timber's grade
    sheets["使用構造材料一覧表"] = structural;
    for (const auto& [sheet, words] : sheets) {
      std::istringstream lines(words);
      for (std::string one; std::getline(lines, one);)
        for (const char* part : {"鼻隠し", "野地板"}) {
          const auto at = one.find(part);
          if (at == std::string::npos) continue;
          // (lane plainframe1 (3): the 伏図's line of the common sections names every member: the part's own words only)
          const std::string own = sheet == "小屋伏図" ? one.substr(at, one.find("、", at) - at) : one;
          EXPECT_EQ(own.find("E70"), std::string::npos) << sheet << ": " << one;
        }
    }
    int marks = 0;
    for (const auto& mark : plan.parts) {  // lane plainframe1: the 部材符号表's marks
      if (mark.role == "fascia") {
        ++marks;
        EXPECT_EQ(mark.material, given ? "ひのき（架空）" : "");
        EXPECT_EQ(mark.grade, "—");
      }
      if (mark.role == "verge_arm") EXPECT_EQ(mark.material, "すぎ（架空）");
    }
    EXPECT_GT(marks, 0);
  }
  // without a 鼻隠し the detail has the usual one, told so
  frame({{"roof_parts", nullptr}});
  for (const auto& d : partialDetails(m.document()))
    for (const auto& n : d.view.calculationNotes) if (d.name.find("軒先") != std::string::npos && n.find("標準の納まり") != std::string::npos) EXPECT_NE(n.find("鼻隠しと下地"), std::string::npos) << n;
}

// What is not given is asked for, not made up.
TEST_F(RoofParts2, TheSizesAreAsked) {
  house("gable", false);
  const auto refused = [&](json given, const std::string& words) {
    const std::string said = frame({{"roof_parts", given}}, false).dump();
    EXPECT_NE(said.find(words), std::string::npos) << said;
  };
  refused({{"sheathing", json::object()}}, "屋根の構成");
  refused({{"fascia", {{"thickness", 24}}}}, "roof_parts.fascia.depth");
  refused({{"verge_arms", {{"section", "TIMBER-45x105"}}}}, "roof_parts.verge_arms.spacing");
  refused({{"facia", kFascia}}, "not a choice");
  // the build-up's 野地板 layer gives the thickness
  call("set_roof_type", {{"ids", {roofId}}, {"type", "metal_standing_seam"}});
  const json r = frame({{"roof_parts", {{"sheathing", json::object()}}}});
  EXPECT_EQ(r.at("roof_parts").at(0).at("sheathing").at("thickness_from"), "roof_type");
  EXPECT_EQ(parts("roof_sheathing").size(), 2u);
}
