// Lane sitefix1b (docs/lanes/sitefix1b.md): what does not fit put right on the spot (SiteFitFix.h): the proposal is tried on a copy,
// given only when nothing else is worse, and put in as one undo step; what has no one answer is not offered.
// Small models; every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/SiteFitFix.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

struct SiteFix1b : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  json made(const std::string& command, json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok(command, args);
  }
  int count(const std::string& kind) const {
    const auto fits = siteFits(m.document());
    return static_cast<int>(std::count_if(fits.begin(), fits.end(), [&](const SiteFit& f) { return f.kind == kind; }));
  }
  std::string key(const std::string& kind) const {
    const auto fits = siteFits(m.document());
    const auto keys = siteFitKeys(fits);
    for (std::size_t i = 0; i < fits.size(); ++i)
      if (fits[i].kind == kind) return keys[i];
    return {};
  }
  // The one asked for, as the AI reads it; nothing is changed by the reading.
  json read(const std::string& kind) {
    const auto revision = m.history().revision();
    const json r = ok("site_fit_fixes", {{"fit", key(kind)}});
    EXPECT_EQ(m.history().revision(), revision);
    EXPECT_EQ(r.at("fits").size(), 1u);
    return r.at("fits").empty() ? json::object() : r.at("fits")[0];
  }
  gp_Pnt deviceAt(const std::string& id) const {
    for (const auto& d : Modeler::devicesIn(m.document()))
      if (d.id == id) return d.position;
    return {};
  }
  json passages() const {
    for (const auto& o : m.document().objects())
      if (const auto p = o.attributes.find("foundation_plan"); p != o.attributes.end()) return json::parse(p->second).at("inputs").value("passages", json::array());
    return json::array();
  }
};
}  // namespace

TEST_F(SiteFix1b, AHatchGoesToTheFreePlaceAsOneStepAndComesBack) {
  const std::string level = made("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}}).at("levels").at("first_fl");
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == level) fl = l.elevation;
  ok("create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
  ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", fl}, {"name", "LDK"}});
  const std::string hatch = ok("place_device", {{"kind", "floor_hatch"}, {"position", {3 * M, 2 * M, fl}}, {"note", "600×600"}}).at("id");
  const gp_Pnt was = deviceAt(hatch);
  const json row = read("hatch_over_framing");
  ASSERT_TRUE(row.at("proposal").is_object()) << row.dump();
  EXPECT_TRUE(has(row.at("proposal").at("title"), "ずらす")) << row.dump();
  EXPECT_TRUE(row.at("proposal").at("changes").empty()) << row.dump();
  const std::string fit = row.at("fit");
  const auto revision = m.history().revision();
  EXPECT_TRUE(ok("apply_site_fit_fix", {{"fit", fit}, {"preview", true}}).at("preview"));
  EXPECT_EQ(m.history().revision(), revision);
  ok("apply_site_fit_fix", {{"fit", fit}});
  EXPECT_EQ(count("hatch_over_framing"), 0);
  EXPECT_GT(deviceAt(hatch).Distance(was), 100);
  for (const auto& d : Modeler::devicesIn(m.document()))
    if (d.id == hatch) { EXPECT_EQ(d.note, "600×600"); }
  m.undo();  // once
  EXPECT_LT(deviceAt(hatch).Distance(was), 0.01);
  EXPECT_EQ(count("hatch_over_framing"), 1);
  // one that is no longer there: refused, nothing changed
  ok("apply_site_fit_fix", {{"fit", fit}});
  EXPECT_FALSE(run("apply_site_fit_fix", {{"fit", fit}}).value("ok", true));
}

// A 人通口 a person put, with a bolt by its edge: along its stem, its width and the others kept; the stage's row has a line for it.
TEST_F(SiteFix1b, AGivenPassageSlidesOffTheBolt) {
  const std::string frame = made("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}})}}}}).at("frame");
  std::vector<double> on;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "anchor_bolt") {
      const Bnd_Box b = m.document().worldBounds(o);
      if (std::abs((b.CornerMin().X() + b.CornerMax().X()) / 2 - 3 * M) < 10) on.push_back((b.CornerMin().Y() + b.CornerMax().Y()) / 2);
    }
  ASSERT_FALSE(on.empty());
  const double bolt = *std::min_element(on.begin(), on.end());
  made("generate_foundation", {{"inputs", {{"frame", frame}, {"passages_auto", false}, {"passages", json::array({{{"at", {3 * M, bolt + 320}}, {"width", 600}}})}}}});
  ASSERT_EQ(count("bolt_beside_passage"), 1);
  bool listed = false;
  for (const auto& r : permitPlanChecks(m.document()))
    for (const auto& part : r.parts) listed = listed || (part.fixable && part.key == key("bolt_beside_passage") && has(part.title, "人通口の縁にボルト"));
  EXPECT_TRUE(listed);
  const json row = read("bolt_beside_passage");
  ASSERT_TRUE(row.at("proposal").is_object()) << row.dump();
  EXPECT_TRUE(has(row.at("proposal").at("title"), "→")) << row.dump();
  ok("apply_site_fit_fix", {{"fit", row.at("fit")}});
  EXPECT_EQ(count("bolt_beside_passage") + count("bolt_in_passage") + count("column_in_passage"), 0);
  const json now = passages();
  ASSERT_EQ(now.size(), 1u);
  EXPECT_DOUBLE_EQ(now[0].at("width").get<double>(), 600);
  EXPECT_NEAR(now[0].at("at")[0].get<double>(), 3 * M, 0.5);
  EXPECT_NE(now[0].at("at")[1].get<double>(), bolt + 320);
  m.undo();
  EXPECT_NEAR(passages()[0].at("at")[1].get<double>(), bolt + 320, 0.5);
}

// The program's own 人通口 with the sill's joint in its place: the frame and the foundation made again, in one step.
TEST_F(SiteFix1b, AnAddedPassageGetsItsPlaceFromTheSillsJoint) {
  json braces = json::array();
  for (int i = 0; i < 8; ++i)
    if (i != 4) braces.push_back({{"storey", 1}, {"from", {i, 2}}, {"to", {i + 1, 2}}});
  const std::string frame = made("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"storeys", 1}, {"stock_length", 4000}, {"braces", braces},
                                                               {"interior_sills", json::array({{{"from", {0, 2}}, {"to", {8, 2}}}})}}}}).at("frame");
  made("generate_foundation", {{"inputs", {{"frame", frame}}}});
  ASSERT_GE(count("bolt_in_passage"), 1);
  const json row = read("bolt_in_passage");
  ASSERT_TRUE(row.at("proposal").is_object()) << row.dump();
  EXPECT_TRUE(has(row.at("proposal").at("title"), "架構と基礎を同じ入力で作り直し")) << row.dump();
  ok("apply_site_fit_fix", {{"fit", row.at("fit")}});
  EXPECT_EQ(count("bolt_in_passage"), 0);
  m.undo();
  EXPECT_GE(count("bolt_in_passage"), 1);
}

// A kitchen before a door: no one answer, nothing offered; a hood goes to its wall with its cooker, not off the kitchen.
TEST_F(SiteFix1b, WhatHasNoOneAnswerIsNotOffered) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  std::string south;
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  for (const auto& id : walls.at("ids"))
    if (m.document().worldBounds(*m.document().find(id.get<std::string>())).CornerMax().Y() < 300) south = id.get<std::string>();
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2000, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "swing_single"}}}});
  ok("create_room", {{"at", {3 * M, 3 * M}}, {"base", 600}, {"name", "LDK"}});
  const std::string product = ok("fixture_catalog", {{"kind", "kitchen"}}).at("families")[0].at("products")[0].at("id");
  const std::string kitchen = ok("place_fixture", {{"product", product}, {"position", {2000, 400, 600}}, {"front", {0, 1}}}).at("id");
  json row = read("fixture_before_door");
  EXPECT_TRUE(row.at("proposal").is_null());
  EXPECT_TRUE(has(row.at("why"), "1 つに決まらない")) << row.dump();
  EXPECT_FALSE(run("apply_site_fit_fix", {{"fit", row.at("fit")}}).value("ok", true));
  for (const auto& r : permitPlanChecks(m.document()))
    for (const auto& part : r.parts) { EXPECT_FALSE(has(part.key, "fixture_before_door") && part.fixable); }

  // off the wall with no cooker under it, with one, and with one that stands in a kitchen
  const std::string hood = ok("place_device", {{"kind", "range_hood"}, {"position", {1200, 4000, 2700}}, {"airflow", {-1, 0}}}).at("id");
  row = read("hood_off_wall");
  EXPECT_TRUE(has(row.value("why", std::string()), "こんろがありません")) << row.dump();
  const std::string cooker = ok("place_device", {{"kind", "cooking_appliance"}, {"position", {1200, 4000, 1450}}, {"note", "ガスこんろ 都市ガス 10.78kW（架空）"}}).at("id");
  ok("change_fixture", {{"id", kitchen}, {"position", {1200, 4000, 600}}, {"front", {1, 0}}});
  row = read("hood_off_wall");
  EXPECT_TRUE(has(row.value("why", std::string()), "キッチンから外れます")) << row.dump();
  ok("change_fixture", {{"id", kitchen}, {"position", {5500, 4000, 600}}});
  row = read("hood_off_wall");
  ASSERT_TRUE(row.at("proposal").is_object()) << row.dump();
  ok("apply_site_fit_fix", {{"fit", row.at("fit")}});
  EXPECT_EQ(count("hood_off_wall"), 0);
  EXPECT_LT(deviceAt(hood).X(), 450);
  EXPECT_NEAR(deviceAt(hood).X(), deviceAt(cooker).X(), 1);
  m.undo();
  EXPECT_NEAR(deviceAt(hood).X(), 1200, 0.1);
  EXPECT_NEAR(deviceAt(cooker).X(), 1200, 0.1);
}

// No tool's name on the screen's lines (a person reads them).
TEST_F(SiteFix1b, TheLinesHaveNoToolNames) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  std::string south;
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  for (const auto& id : walls.at("ids"))
    if (m.document().worldBounds(*m.document().find(id.get<std::string>())).CornerMax().Y() < 300) south = id.get<std::string>();
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2000, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  ok("make_porch", {{"host", south}, {"opening", 1}, {"depth", 1200}});
  ok("set_site_drainage", {{"points", json::array()}, {"routes", json::array({{{"kind", "sewage"}, {"points", {{-1500, -700}, {9000, -700}}}}})}, {"source", "架空の現況図"}});
  const json row = read("drain_under_porch");
  EXPECT_TRUE(row.at("proposal").is_null());
  for (const std::string words : {row.at("text").get<std::string>(), row.at("todo").get<std::string>(), row.at("why").get<std::string>()}) EXPECT_FALSE(has(words, "_")) << words;
}

// A post a person put on a 胴差's joint: the frame made again puts its joint in the same place, so nothing is offered, with why.
TEST_F(SiteFix1b, AJointThatStaysIsNotOffered) {
  made("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"storeys", 2}, {"stock_length", 4000}}}});
  double joint = 1e300, z = 0;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "joint" && !o.shape.IsNull()) {
      const Bnd_Box b = m.document().worldBounds(o);
      if (b.CornerMax().Y() < 200 && b.CornerMin().Z() > 2500 && b.CornerMin().Z() < 3800 && b.CornerMin().X() < joint) joint = (b.CornerMin().X() + b.CornerMax().X()) / 2, z = b.CornerMax().Z();
    }
  ASSERT_LT(joint, 1e299);
  Modeler::MemberSpec s;
  s.start = {joint + 20, 0, z}, s.end = {joint + 20, 0, z + 2500};
  s.section.width = s.section.depth = 105;
  s.role = "column", s.materialClass = "timber";
  ASSERT_TRUE(m.createMember(s));
  ASSERT_EQ(count("joint_under_post"), 1);
  const json row = read("joint_under_post");
  EXPECT_TRUE(row.at("proposal").is_null()) << row.dump();
  EXPECT_TRUE(has(row.value("why", std::string()), "同じ所が残りました")) << row.dump();
}

// A second 人通口 stands where the first would slide to: whatever is offered leaves both, off the bolts, and nothing more told.
TEST_F(SiteFix1b, WhatIsOfferedMakesNothingElseWorse) {
  const std::string frame = made("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}})}}}}).at("frame");
  double bolt = 1e300;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "anchor_bolt") {
      const Bnd_Box b = m.document().worldBounds(o);
      if (std::abs((b.CornerMin().X() + b.CornerMax().X()) / 2 - 3 * M) < 10) bolt = std::min(bolt, (b.CornerMin().Y() + b.CornerMax().Y()) / 2);
    }
  made("generate_foundation", {{"inputs", {{"frame", frame}, {"passages_auto", false}, {"passages", json::array({{{"at", {3 * M, bolt + 320}}, {"width", 600}}, {{"at", {3 * M, bolt + 940}}, {"width", 600}}})}}}});
  const std::size_t before = siteFits(m.document()).size();
  ASSERT_GE(count("bolt_beside_passage") + count("bolt_in_passage") + count("column_in_passage"), 1);
  const auto fits = ok("site_fit_fixes").at("fits");
  for (const json& row : fits) {
    if (row.at("proposal").is_null()) {
      EXPECT_FALSE(row.at("why").get<std::string>().empty()) << row.dump();
      continue;
    }
    ok("apply_site_fit_fix", {{"fit", row.at("fit")}});
    EXPECT_LT(siteFits(m.document()).size(), before) << row.dump();
    EXPECT_EQ(passages().size(), 2u);
    m.undo();
    EXPECT_EQ(siteFits(m.document()).size(), before);
  }
}

// Lane sitefix1fix (docs/lanes/sitefix1b.md §8): a frame whose record is another version's: made again, its timbers are cut elsewhere.
// Here only the record's 定尺 is another: what is drawn stays, as in a file saved before.
namespace {
struct SiteFix1c : SiteFix1b {
  std::string frame;
  std::string make(double stock) {
    return frame = made("generate_frame", {{"inputs", {{"x_bays", 12}, {"y_bays", 4}, {"storeys", 2}, {"stock_length", stock}}}}).at("frame");
  }
  void recordStock(double stock) {
    Object root = *m.document().find(frame);
    auto& group = std::get<GroupNode>(root.recipe.base);
    json manifest = json::parse(group.constructionFrame);
    manifest["inputs"]["stock_length"] = stock;
    group.constructionFrame = manifest.dump();
    m.document().replace(root);
  }
  // The joints of the 胴差 on the south (y0) or the north side: where along it, and its top.
  std::vector<gp_Pnt> joints(bool north = false) const {
    std::vector<gp_Pnt> out;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "joint" && !o.shape.IsNull()) {
        const Bnd_Box b = m.document().worldBounds(o);
        const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
        if ((north ? lo.Y() > 4 * M - 200 : hi.Y() < 200) && lo.Z() > 2500 && lo.Z() < 3800) out.push_back({(lo.X() + hi.X()) / 2, north ? 4 * M : 0, hi.Z()});
      }
    std::sort(out.begin(), out.end(), [](const gp_Pnt& a, const gp_Pnt& b) { return a.X() < b.X(); });
    return out;
  }
  void post(const gp_Pnt& on) {
    Modeler::MemberSpec s;
    s.start = {on.X(), on.Y(), on.Z()}, s.end = {on.X(), on.Y(), on.Z() + 2500};
    s.section.width = s.section.depth = 105;
    s.role = "column", s.materialClass = "timber";
    ASSERT_TRUE(m.createMember(s));
  }
  int parts(const std::string& kind) const {
    const auto& all = m.document().objects();
    return static_cast<int>(std::count_if(all.begin(), all.end(), [&](const Object& o) { const auto k = o.attributes.find("kind"); return k != o.attributes.end() && k->second == kind; }));
  }
};
}  // namespace

// Two of a kind in one row (posts on two joints of the 胴差): the frame made again clears the one and leaves the other. Fewer of the
// kind is not 「直る」: what was chosen is still there. (3,000: joints at 2,880 / 5,610 / 8,340; 6,000: at 5,610 only.)
TEST_F(SiteFix1c, FewerOfAKindIsNotTheOneChosenPutRight) {
  make(3000);
  const auto was = joints();
  ASSERT_EQ(was.size(), 3u);
  post(was[0]), post(was[1]);
  recordStock(6000);
  ASSERT_EQ(count("joint_under_post"), 1);
  const json row = read("joint_under_post");
  EXPECT_TRUE(row.at("proposal").is_null()) << row.dump();
  EXPECT_TRUE(has(row.value("why", std::string()), "同じ所が残りました")) << row.dump();
  EXPECT_FALSE(run("apply_site_fit_fix", {{"fit", row.at("fit")}}).value("ok", true));
  EXPECT_EQ(joints().size(), 3u);
}

// Both of them cleared, but a joint now under a third post: the same thing at a new place, though there are fewer than before.
TEST_F(SiteFix1c, TheSameAtANewPlaceIsNotPutRight) {
  make(3000);
  const auto was = joints();
  ASSERT_EQ(was.size(), 3u);
  post(was[0]), post(was[1]), post({3790, 0, was[0].Z()});  // 4,000: joints at 3,790 / 7,430
  recordStock(4000);
  const json row = read("joint_under_post");
  EXPECT_TRUE(row.at("proposal").is_null()) << row.dump();
  EXPECT_TRUE(has(row.value("why", std::string()), "動いた先でまた同じ事")) << row.dump();
}

// Two hatches over the framing, a line each: the one chosen is put right, the other stays as it is.
TEST_F(SiteFix1c, OfTwoHatchesTheOneChosenMoves) {
  const std::string level = made("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"storeys", 1}}}}).at("levels").at("first_fl");
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == level) fl = l.elevation;
  ok("create_wall", {{"points", {{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
  ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", fl}, {"name", "LDK"}});
  const std::string one = ok("place_device", {{"kind", "floor_hatch"}, {"position", {2 * M, 2 * M, fl}}}).at("id");
  const std::string two = ok("place_device", {{"kind", "floor_hatch"}, {"position", {6 * M, 2 * M, fl}}}).at("id");
  ASSERT_EQ(count("hatch_over_framing"), 2);
  const auto fits = siteFits(m.document());
  const auto keys = siteFitKeys(fits);
  std::string second;
  for (std::size_t i = 0; i < fits.size(); ++i)
    if (fits[i].kind == "hatch_over_framing" && fits[i].ids.front() == two) second = keys[i];
  const gp_Pnt first = deviceAt(one), was = deviceAt(two);
  ok("apply_site_fit_fix", {{"fit", second}});
  EXPECT_EQ(count("hatch_over_framing"), 1);
  EXPECT_LT(deviceAt(one).Distance(first), 0.01);
  EXPECT_GT(deviceAt(two).Distance(was), 100);
}

// What the frame made again changes beside the one chosen is said, by kind: how many, and which are elsewhere; and it is so once put in.
TEST_F(SiteFix1c, WhatElseChangesInTheFrameIsSaid) {
  make(3000);
  post(joints().front());
  recordStock(6000);
  const json row = read("joint_under_post");
  ASSERT_TRUE(row.at("proposal").is_object()) << row.dump();
  std::string changes;
  for (const auto& c : row.at("proposal").at("changes")) changes += c.get<std::string>() + "\n";
  const int jointsWere = parts("joint"), rims = parts("rim_beam"), sills = parts("sill"), bolts = parts("anchor_bolt");
  EXPECT_FALSE(has(changes, "_")) << changes;  // no kind's own name before a person
  ok("apply_site_fit_fix", {{"fit", row.at("fit")}});
  EXPECT_EQ(count("joint_under_post"), 0);
  ASSERT_NE(parts("joint"), jointsWere);
  ASSERT_NE(parts("sill"), sills);
  const auto told = [&](const std::string& name, int was, int now, const std::string& unit) {
    const std::string words = name + " " + std::to_string(was) + " → " + std::to_string(now) + unit;
    EXPECT_EQ(has(changes, words), was != now) << words << "\n" << changes;
  };
  told("継手", jointsWere, parts("joint"), " か所");
  told("土台", sills, parts("sill"), " 本");
  told("胴差", rims, parts("rim_beam"), " 本");  // as many: not said
  told("アンカーボルト", bolts, parts("anchor_bolt"), " 本");
  EXPECT_TRUE(has(changes, "位置か大きさが変わります")) << changes;
  m.undo();
  EXPECT_EQ(parts("joint"), jointsWere);
}

// A value a person put on a part of the frame: said when the part moves, and no proposal when the part would be gone.
TEST_F(SiteFix1c, WhatAPersonGaveIsNotLostUnsaid) {
  make(3000);
  post(joints().front());
  recordStock(6000);
  std::map<std::string, std::string> marks;  // the south sill's timbers, by key
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second.rfind("sill/y0/", 0) == 0 && o.attributes.at("kind") == "sill") marks[k->second] = o.id;
  ASSERT_GE(marks.size(), 2u);
  const auto changes = [&] {
    const json row = read("joint_under_post");
    std::string all = row.value("why", std::string());
    if (row.at("proposal").is_object())
      for (const auto& c : row.at("proposal").at("changes")) all += c.get<std::string>() + "\n";
    return std::pair<bool, std::string>(row.at("proposal").is_object(), all);
  };
  EXPECT_FALSE(has(changes().second, "人が入れた"));
  ok("set_frame_joints", {{"ids", {marks.begin()->second}}, {"spec", "koshikake_kama_kasugai"}});  // the first: longer after
  auto now = changes();
  EXPECT_TRUE(now.first) << now.second;
  EXPECT_TRUE(has(now.second, "人が入れた値の付く材が動きます：継手の形・緊結 1 件")) << now.second;
  ok("set_frame_joints", {{"ids", {marks.rbegin()->second}}, {"spec", "koshikake_kama_kasugai"}});  // the last one: not there after
  now = changes();
  EXPECT_FALSE(now.first) << now.second;
  EXPECT_TRUE(has(now.second, "消えます（継手の形・緊結 1 件）")) << now.second;
  m.undo();
  EXPECT_TRUE(changes().first);
  ok("save_selection", {{"name", "南の土台"}, {"ids", {marks.begin()->second}}});  // by its id: the timber made again is the same one (lane fuzz1)
  now = changes();
  EXPECT_TRUE(now.first) << now.second;
  EXPECT_TRUE(has(now.second, "名前を付けた選択 1 件")) << now.second;
}

// The insulation a person put on the foundation, its exposure too: with a proposal it is all there after; else said why there is none.
TEST_F(SiteFix1c, TheFoundationsInsulationIsKeptOrSaid) {
  make(3000);
  made("generate_foundation", {{"inputs", {{"frame", frame}}}});
  post(joints().front());
  recordStock(6000);
  const auto kept = [&](const char* key) {
    int n = 0;
    for (const auto& o : m.document().objects()) n += o.attributes.count("foundation_owner") && o.attributes.count(key);
    return n;
  };
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "foundation_stem") {
      Object stem = o;
      stem.attributes["insulation"] = "[]", stem.attributes["insulation_exposure"] = "outside";
      m.document().replace(stem);
      break;
    }
  const int was = kept("insulation_exposure");
  ASSERT_EQ(was, 1);
  const json row = read("joint_under_post");
  if (row.at("proposal").is_null()) {
    EXPECT_TRUE(has(row.at("why"), "外気に接する部分 1 件")) << row.dump();
  } else {
    ok("apply_site_fit_fix", {{"fit", row.at("fit")}});
    EXPECT_EQ(kept("insulation_exposure"), was);
  }
}
