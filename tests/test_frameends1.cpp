// Lane frameends1 (docs/lanes/frameends1.md): the 桁 that carries a verge is the wall's 桁 run on as one timber, its joints away from the part
// past the wall; the beam over an opening that takes up the floor beams is one timber in their plane. A file made before is not moved until
// the person says so, and nothing of the walls, the floors and the N values changes.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
struct Part {
  std::string key, kind;
  double b[6];
  std::map<std::string, std::string> attributes;
  double at(int axis) const { return (b[axis] + b[axis + 3]) / 2; }
};
struct House {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json make(const std::string& command, json args) {
    args["preview"] = true;
    args["expected_revision"] = ok(command, args).value("revision", -1), args["preview"] = false;
    return ok(command, args);
  }
  json again(const json& inputs) { return make("generate_frame", {{"replace", frame()->id}, {"inputs", inputs}}); }
  const Object* frame() const {
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) return &o;
    return nullptr;
  }
  json inputs() const { return json::parse(std::get<GroupNode>(frame()->recipe.base).constructionFrame).at("inputs"); }
  void forget() {  // the file as one made before this lane
    Object old = *frame();
    auto& group = std::get<GroupNode>(old.recipe.base);
    json manifest = json::parse(group.constructionFrame);
    manifest.at("inputs").erase("verge_beams"), manifest.at("inputs").erase("opening_beams");
    group.constructionFrame = manifest.dump();
    m.document().replace(old);
  }
  std::vector<Part> of(const std::set<std::string>& kinds, const std::string& prefix = "") const {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind"), key = o.attributes.find("frame_key");
      if (k == o.attributes.end() || key == o.attributes.end() || !kinds.count(k->second) || o.isContainer() || key->second.rfind(prefix, 0) != 0) continue;
      Part p{key->second, k->second, {}, o.attributes};
      m.document().worldBounds(o).Get(p.b[0], p.b[1], p.b[2], p.b[3], p.b[4], p.b[5]);
      out.push_back(p);
    }
    return out;
  }
  std::map<std::string, std::string> places() const {
    std::map<std::string, std::string> out;
    for (const auto& o : m.document().objects())
      if (const auto key = o.attributes.find("frame_key"); key != o.attributes.end() && !o.isContainer() && !m.document().worldBounds(o).IsVoid() && key->second.rfind("grid/", 0) != 0) {
        double b[6];
        m.document().worldBounds(o).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
        for (const double v : b) out[key->second] += std::to_string(std::llround(v * 10)) + " ";
      }
    return out;
  }
  std::map<std::string, int> fails() {
    std::map<std::string, int> out;
    const json all = ok("check_frame");
    for (const auto& r : all.at("results"))
      if (r.value("status", std::string()) == "fail") ++out[r.at("rule").get<std::string>()];
    return out;
  }
  // The pieces of 桁 of their own that begin at a corner's column and run out under a verge.
  std::string splitAtVerge() const {
    std::string s;
    for (const Part& p : of({"eave_beam"}))
      if (!p.attributes.count("display_only") && p.key.find("verge_eave") != std::string::npos) s += p.key + "\n";
    return s;
  }
  // The joints of 桁・母屋・棟木 in the bay next to the part past the walls 0..w (along X).
  int jointsNextToVerge(double w) const {
    int n = 0;
    for (const Part& p : of({"eave_beam", "purlin", "ridge"})) {
      if (p.b[3] - p.b[0] < p.b[4] - p.b[1]) continue;
      for (const Part& j : of({"joint"}, p.key + "/joint/")) n += (p.b[0] < -100 && j.at(0) < M - 1) || (p.b[3] > w + 100 && j.at(0) > w - M + 1);
    }
    return n;
  }
};
std::string differ(const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b) {
  std::string s;
  for (const auto& [k, at] : a)
    if (const auto it = b.find(k); it == b.end()) s += k + " gone\n";
    else if (it->second != at) s += k + " " + at + "-> " + it->second + "\n";
  for (const auto& [k, at] : b)
    if (!a.count(k)) s += k + " new " + at + "\n";
  return s;
}
bool warns(const json& r, const std::string& text) {
  for (const auto& w : r.value("warnings", json::array()))
    if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
  return false;
}
// What must not move with the beams.
json figures(House& h) {
  json out;
  for (const char* c : {"area_table", "load_inputs", "check_wall_quantity", "column_n_values"}) {
    out[c] = h.ok(c);
    if (out[c].is_object()) out[c].erase("revision");
  }
  return out;
}
// A 登り梁 roof over a one-storey house.
json sloped(House& h, int nx, int ny, const std::string& kind, double eave, double verge, const json& more = json::object()) {
  json inputs = {{"x_bays", nx}, {"y_bays", ny}, {"storeys", 1}, {"roof", kind == "hip" ? "gable" : kind}, {"ridge_axis", "x"}, {"roof_framing", "noboribari"}};
  inputs.update(more);
  const json made = h.make("generate_frame", {{"inputs", inputs}});
  double top = 0;
  for (const auto& l : h.m.levels())
    if (l.id == made.at("levels").at("eave_top")) top = l.elevation;
  const json roof = h.ok("create_roof", {{"outline", json::array({{0, 0}, {nx * M, 0}, {nx * M, ny * M}, {0, ny * M}})}, {"kind", kind}, {"height", top}, {"pitch", 4}, {"eave", eave}, {"gable_eave", verge}});
  const json preview = h.ok("generate_frame", {{"replace", made.at("frame")}, {"preview", true}});
  if (const json& n = preview.at("noboribari"); !n.empty() && n[0].contains("roof_adjust") && n[0].at("roof_adjust").contains("change_roof"))
    h.ok("change_roof", {{"id", roof.at("id")}, {"height", n[0].at("roof_adjust").at("change_roof").at("height")}});
  return h.again(json::object());
}
// Two storeys of 8 x 8 bays, a floor beam on every line, and a door at X4 in the wall on Y5 (the floor beams' middle).
struct Doored {
  json first, made;
  std::string wall, door;
};
Doored doored(House& h, const json& more = json::object(), double at = 2730, double width = 780) {
  Doored d;
  json inputs = {{"x_bays", 8}, {"y_bays", 8}, {"roof", "gable"}, {"ridge_axis", "x"}, {"floor_beams", "grid"}, {"interior_sills", json::array({json{{"from", {0, 4}}, {"to", {8, 4}}}})}};
  d.first = h.make("generate_frame", {{"inputs", inputs}});
  double fl = 0;
  for (const auto& l : h.m.levels())
    if (l.id == d.first.at("levels").at("first_fl")) fl = l.elevation;
  const auto walls = h.m.createWalls({{0, 3640, fl}, {7280, 3640, fl}}, 120, 2400);
  EXPECT_TRUE(walls);
  d.wall = walls->front();
  const auto door = h.m.placeOpeningAt(d.wall, gp::DY(), gp_Pnt(at, 3640, fl + 1000), width, 2000, 0);
  EXPECT_TRUE(door);
  d.door = *door;
  json now = {{"opening_hosts", {d.door}}, {"omit_columns_in_openings", true}};
  now.update(more);
  d.made = h.again(now);
  return d;
}
const Part* find(const std::vector<Part>& all, const std::string& key) {
  for (const auto& p : all)
    if (p.key == key) return &p;
  return nullptr;
}
}  // namespace

TEST(FrameEnds1, TheVergesEaveBeamIsTheWallsOwn) {
  for (const char* outer : {"column_face", "centre"})
    for (const auto& [eave, verge] : {std::pair{600.0, 450.0}, std::pair{300.0, 900.0}}) {
      SCOPED_TRACE(std::string(outer) + " " + std::to_string(verge));
      House h;
      // (棟持ち柱 under the 棟木, on sills)
      const json r = sloped(h, 8, 4, "gable", eave, verge, {{"outer_beams", outer}, {"columns", {{2, 2}, {4, 2}, {6, 2}}}, {"interior_sills", json::array({json{{"from", {0, 2}}, {"to", {8, 2}}}})}});
      EXPECT_EQ(h.inputs().value("verge_beams", ""), "through");
      EXPECT_EQ(h.splitAtVerge(), "");
      ASSERT_EQ(r.at("verges").size(), 4u);
      for (const auto& v : r.at("verges")) EXPECT_TRUE(v.value("one_timber", false)) << v.dump();
      int whole = 0;
      for (const Part& p : h.of({"eave_beam"})) whole += !p.attributes.count("display_only") && p.b[0] < -verge + 11 && p.b[3] > 8 * M + verge - 11;
      EXPECT_EQ(whole, 2);
      EXPECT_EQ(h.jointsNextToVerge(8 * M), 0);
      const auto fails = h.fails();
      const json was = figures(h);
      h.again({{"verge_beams", "split"}});
      EXPECT_NE(h.splitAtVerge(), "");
      EXPECT_EQ(fails, h.fails());
      EXPECT_EQ(was, figures(h));
    }
}

// 和小屋: the 桁・母屋・棟木 went through already; their joint was one bay in from the verge.
TEST(FrameEnds1, NoJointInTheBayNextToTheVerge) {
  House h;
  h.make("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 8}, {"roof", "gable"}, {"ridge_axis", "x"}, {"gable_projection", 450}, {"verge_beams", "split"}}}});
  const int before = h.jointsNextToVerge(8 * M);
  const json r = h.again({{"verge_beams", "through"}});
  EXPECT_GT(before, 0);
  EXPECT_EQ(h.jointsNextToVerge(8 * M), 0);
  EXPECT_FALSE(warns(r, "持ち出す部分のすぐ内側"));
}

// A member whose end is on a post, or meets a 隅木, has no part past the wall: its joints stay as they were.
TEST(FrameEnds1, WithNoPartPastTheWallNoJointMoves) {
  const auto joints = [](const House& h, bool alongY) {
    std::set<std::string> out;
    for (const Part& p : h.of({"eave_beam", "purlin", "ridge"}))
      if (!alongY || p.b[4] - p.b[1] > p.b[3] - p.b[0])
        for (const Part& j : h.of({"joint"}, p.key + "/joint/")) out.insert(j.key);
    return out;
  };
  {
    House h;  // 寄棟, 和小屋
    sloped(h, 13, 8, "hip", 600, 600, {{"roof_framing", "wagoya"}});
    EXPECT_FALSE(h.of({"purlin"}).empty());
    const auto now = joints(h, false);
    EXPECT_GT(now.size(), 4u);
    h.again({{"verge_beams", "split"}});
    EXPECT_EQ(now, joints(h, false));
  }
  {
    House h;  // 切妻: the walls' 桁 under the gables
    h.make("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 8}, {"roof", "gable"}, {"ridge_axis", "x"}, {"gable_projection", 450}}}});
    const auto now = joints(h, true);
    EXPECT_GT(now.size(), 0u);
    h.again({{"verge_beams", "split"}});
    EXPECT_EQ(now, joints(h, true));
  }
}

// A 棟木 with nothing under it but the gable walls has no place for its joint: said, and never out past the wall.
TEST(FrameEnds1, NoJointOutPastTheWall) {
  House h;
  const json r = sloped(h, 8, 4, "gable", 600, 900);
  for (const Part& j : h.of({"joint"}, "roof/")) EXPECT_TRUE(j.at(0) > -1 && j.at(0) < 8 * M + 1) << j.key << " " << j.at(0);
  EXPECT_TRUE(warns(r, "棟木の継手")) << r.at("warnings").dump();
}

// Every other roof: nothing is cut at a corner's column unsaid, and no check is worse than in the old form.
TEST(FrameEnds1, OtherRoofsAndPlans) {
  for (const auto& [kind, framing] : {std::pair{"hip", "noboribari"}, {"shed", "noboribari"}, {"gable", "rafters"}, {"shed", "rafters"}}) {
    SCOPED_TRACE(std::string(kind) + " " + framing);
    House h;
    if (framing == std::string("noboribari")) {
      const json r = sloped(h, 7, 4, kind, 600, 450);
      for (const auto& v : r.value("verges", json::array())) EXPECT_TRUE(v.value("one_timber", false) || v.value("status", "") != "made") << v.dump();
    } else {
      h.make("generate_frame", {{"inputs", {{"x_bays", 7}, {"y_bays", 6}, {"roof", kind}, {"ridge_axis", "x"}}}});
    }
    EXPECT_EQ(h.splitAtVerge(), "");
    EXPECT_EQ(h.jointsNextToVerge(7 * M), 0);
    const auto fails = h.fails();
    h.again({{"verge_beams", "split"}, {"opening_beams", "under"}});
    EXPECT_EQ(fails, h.fails());
  }
}

// An L with a lower roof, a joint or more in every run.
TEST(FrameEnds1, AnLWithALowerRoof) {
  House h;
  const json l = json::array({{0, 0}, {8, 0}, {8, 3}, {4, 3}, {4, 6}, {0, 6}}), upper = {{"x", {0, 4}}, {"y", {0, 6}}};
  h.make("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"first_floor", {{"outline", l}}}, {"second_floor", upper}}}});
  EXPECT_EQ(h.splitAtVerge(), "");
  const auto fails = h.fails();
  const json was = figures(h);
  h.again({{"verge_beams", "split"}, {"opening_beams", "under"}});
  EXPECT_EQ(fails, h.fails());
  EXPECT_EQ(was, figures(h));
}

// The wall's 桁 edited by hand is not touched: the verge has its own piece, and it is said.
TEST(FrameEnds1, WhereItCannotRunOnItIsSaid) {
  House h;
  sloped(h, 6, 4, "gable", 600, 450, {{"verge_beams", "split"}});
  std::string id;
  for (const auto& o : h.m.document().objects())
    if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second.rfind("roof/main/eaves/0,0-6,0", 0) == 0 && !o.attributes.count("display_only")) id = o.id;
  ASSERT_FALSE(id.empty());
  h.ok("move", {{"ids", {id}}, {"vector", {0, 0, -3}}});
  const json r = h.make("generate_frame", {{"replace", h.frame()->id}, {"on_modified", "preserve"}, {"inputs", {{"verge_beams", "through"}}}});
  EXPECT_TRUE(warns(r, "1 本で通せない")) << r.at("warnings").dump();
  int split = 0, one = 0;
  for (const auto& v : r.at("verges")) split += v.contains("split_why"), one += v.value("one_timber", false);
  EXPECT_EQ(split, 2);
  EXPECT_EQ(one, 2);
}

TEST(FrameEnds1, OneBeamOverADoorTakesUpTheFloorBeams) {
  House h;
  const Doored d = doored(h);
  EXPECT_EQ(h.inputs().value("opening_beams", ""), "one");
  const std::string header = "support/1/2,4-4,4";
  const auto beams = h.of({"floor_beam"});
  const Part* one = find(beams, header);
  ASSERT_TRUE(one) << d.made.at("added_supports").dump();
  const Part* crossing = find(beams, "floor/2/beam/3");
  const Part* rest = find(beams, "floor/2/beam/3/part/1");
  ASSERT_TRUE(crossing && rest);
  EXPECT_NEAR(one->b[5], crossing->b[5], .1);                                       // one plane
  EXPECT_LE(one->b[2], crossing->b[2] + .1);                                        // as deep as what hangs on it
  EXPECT_NEAR(crossing->b[4], 3640, .1);
  EXPECT_NEAR(rest->b[1], 3640, .1);
  EXPECT_EQ(one->attributes.at("opening_beam"), "one");
  EXPECT_EQ(one->attributes.at("holds"), "floor/2/beam/3");
  EXPECT_EQ(rest->attributes.at("hung_on"), header);
  // No other beam in the same place, over it or under it.
  for (const Part& p : beams) {
    if (p.key == header || p.attributes.count("display_only")) continue;
    EXPECT_FALSE(p.b[1] > 3500 && p.b[4] < 3800 && std::min(p.b[3], one->b[3]) - std::max(p.b[0], one->b[0]) > 1) << p.key;
  }
  // The columns at its ends under it, the upper one on it.
  const auto columns = h.of({"column"});
  for (const char* key : {"column/2/4/1", "column/4/4/1"}) {
    const Part* c = find(columns, key);
    ASSERT_TRUE(c) << key;
    EXPECT_NEAR(c->b[5], one->b[2], .1) << key;
  }
  const Part* upper = find(columns, "column/3/4/2");
  ASSERT_TRUE(upper);
  EXPECT_NEAR(upper->b[2], one->b[5], .1);
  EXPECT_FALSE(warns(d.made, "定尺の長さの中に継ぐ所"));
  const auto fails = h.fails();
  const json was = figures(h);
  h.again({{"opening_beams", "under"}});
  EXPECT_LT(h.of({"floor_beam"}, header).front().b[5], crossing->b[2] + 1);
  EXPECT_EQ(fails, h.fails());
  EXPECT_EQ(was, figures(h));
}

// An upper column over the place where the hung 床梁 meet: they end at the beam over the opening and do not run on past it. The column
// stands on that beam, which takes the ends of both, their floor too. (例題H read them as one 床梁 of 7,280 and said 152 % of it; the beam
// over the opening was then told without the floor they bring.)
TEST(FrameEnds1, TheUpperColumnStandsOnTheBeamThatTakesUpTheFloorBeams) {
  House h;
  const Doored d = doored(h);
  for (const auto& l : std::vector<FloorLevel>(h.m.levels()))
    if (l.id == d.made.at("levels").at("eave_top"))
      h.ok("create_roof", {{"outline", json::array({{0, 0}, {7280, 0}, {7280, 7280}, {0, 7280}})}, {"kind", "gable"}, {"height", l.elevation}, {"pitch", 4}, {"eave", 455}, {"gable_eave", 455}});
  const auto set = [&](double floor, bool roofToo = true) {
    const auto value = [](double v) { return json{{"n_m2", v}, {"source", "試験の例"}}; };
    h.ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 7000}, {"e_source", "試験の例"}}}}}});
    json parts = {{"ceiling", value(200)}, {"floor", value(floor)}, {"floor_upper", value(floor)}, {"floor_beam_upper", value(100)}};
    const json inputs = h.ok("load_inputs");
    for (const json& p : inputs.at("parts")) {
      const std::string key = p.at("key");
      if (!roofToo && key.rfind("roof:", 0) == 0) continue;  // (base522: no weight of the roof told)
      if (key.rfind("floor_live", 0) != 0) parts[key] = value(key == "floor" || key == "floor_upper" ? floor : key == "floor_beam_upper" ? 100 : 200);
    }
    h.ok("set_load_inputs", {{"parts", parts}});
  };
  const auto idOf = [&](const std::string& key) {
    for (const auto& o : h.m.document().objects())
      if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second == key) return o.id;
    return ObjectId{};
  };
  const ObjectId header = idOf("support/1/2,4-4,4"), a = idOf("floor/2/beam/3"), b = idOf("floor/2/beam/3/part/1");
  const auto rowOf = [&](const char* command, const ObjectId& id) {
    const json all = h.ok(command);
    for (const auto& r : all.at("beams"))
      if (const json& ids = r.at("beams"); std::find(ids.begin(), ids.end(), json(id)) != ids.end()) return r;
    return json();
  };
  const json way = h.ok("check_foundation_supports");
  bool found = false;
  for (const auto& r : way.at("rows"))
    if (r.value("id", "") == idOf("column/3/4/2")) {
      found = true;
      EXPECT_EQ(r.at("beam_span").at("beams"), json::array({header})) << r.dump();
      EXPECT_LE(r.at("beam_span").at("to_mm").get<double>() - r.at("beam_span").at("from_mm").get<double>(), 1821);
    }
  EXPECT_TRUE(found);
  // Not read: the ends of the 床梁 are no number while the roof over them is none. Never 「以内」 with them left out.
  set(400, false);
  EXPECT_EQ(rowOf("check_upper_column_beams", header).at("status"), "not_evaluated");
  for (const auto& o : std::vector<Object>(h.m.document().objects().begin(), h.m.document().objects().end()))
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "roof") h.ok("set_roof_type", {{"ids", {o.id}}, {"type", "metal_standing_seam"}});
  h.ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 7280}, {0, 7280}}}, {"top", find(h.of({"floor_beam"}), "floor/2/beam/3")->b[5] + 24}, {"thickness", 24}});
  set(400);
  const json own = rowOf("check_upper_column_beams", header);
  ASSERT_EQ(own.at("status"), "within") << own.dump();
  const json& n = own.at("loads");
  const double L = own.at("span_mm").get<double>() / 1000, hung = n.at("from_beams_kn");
  // By hand: half of each 床梁 of 3,640 at 910, (floor 400 + ceiling 200 + 床ばり 100 + 積載 1,800) N/㎡, less the 45° corners at its ends
  // (455 deep: 227.5 each as a length) that the beams across take. The column's own roof is told apart, not counted twice.
  EXPECT_NEAR(hung, 2.5 * 0.91 * (3.64 - 0.455), 0.02);
  const double middle = n.at("columns_kn").get<double>() + hung, spread = n.at("walls_kn").get<double>() + n.at("floor_dead_kn").get<double>() + n.at("live_kn").get<double>();
  EXPECT_NEAR(own.at("bending").at("m_knm").get<double>(), middle * L / 4 + spread * L / 8, 0.03);
  EXPECT_TRUE(rowOf("check_upper_column_beams", a).is_null() && rowOf("check_upper_column_beams", b).is_null());  // (neither carries the column)
  set(6000);
  EXPECT_EQ(rowOf("check_upper_column_beams", header).at("status"), "over") << rowOf("check_upper_column_beams", header).dump();
  EXPECT_EQ(rowOf("check_beams", header).at("status"), "over");
}

// A wide window: two floor beams across one opening; and beams of other depths.
TEST(FrameEnds1, OneBeamOverAWideOpeningAndDeeperBeams) {
  House h;
  const Doored d = doored(h, {{"member_sections", {{"floor/2/beam/3", "TIMBER-105x270"}, {"floor/2/beam/4", "TIMBER-105x300"}}}}, 3185, 1650);
  const auto headers = h.of({"floor_beam"}, "support/1/");
  ASSERT_FALSE(headers.empty()) << d.made.at("added_supports").dump();
  const Part& one = headers.front();
  EXPECT_EQ(one.attributes.at("opening_beam"), "one") << d.made.at("warnings").dump();
  EXPECT_GE(one.b[5] - one.b[2], 300 - .1);
  EXPECT_EQ(one.attributes.at("holds"), "floor/2/beam/3 floor/2/beam/4");
  for (const auto& [rule, n] : h.fails()) EXPECT_TRUE(rule != "COM-01" && rule != "COM-02") << rule << " " << n;
  // The sections chosen for the beams stay with them, cut or whole.
  const auto depths = [&] {
    std::map<std::string, long> out;
    for (const char* key : {"floor/2/beam/3", "floor/2/beam/4"})
      for (const Part& p : h.of({"floor_beam"}, key)) out[p.key] = std::lround(p.b[5] - p.b[2]);
    return out;
  };
  const std::map<std::string, long> cut = {{"floor/2/beam/3", 270}, {"floor/2/beam/3/part/1", 270}, {"floor/2/beam/4", 300}, {"floor/2/beam/4/part/1", 300}};
  EXPECT_EQ(depths(), cut);
  h.make("merge_opening_beams", {{"opening_beams", "under"}});
  EXPECT_EQ(depths(), (std::map<std::string, long>{{"floor/2/beam/3", 270}, {"floor/2/beam/4", 300}}));
  h.make("merge_opening_beams", json::object());
  EXPECT_EQ(depths(), cut);
}

TEST(FrameEnds1, WhereTwoAreNeededItSaysWhichHoldsWhat) {
  House h;
  doored(h, {{"opening_beams", "under"}});
  std::string id;
  for (const auto& o : h.m.document().objects())
    if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second == "floor/2/beam/3") id = o.id;
  ASSERT_FALSE(id.empty());
  h.ok("move", {{"ids", {id}}, {"vector", {2, 0, 0}}});
  const json r = h.make("generate_frame", {{"replace", h.frame()->id}, {"on_modified", "preserve"}, {"inputs", {{"opening_beams", "one"}}}});
  const auto under = h.of({"floor_beam"}, "support/1/2,4-4,4");
  ASSERT_FALSE(under.empty());
  EXPECT_EQ(under.front().attributes.at("opening_beam"), "under");
  EXPECT_EQ(under.front().attributes.at("holds"), "floor/2/beam/3");
  EXPECT_TRUE(warns(r, "手で直してあります")) << r.at("warnings").dump();
}

TEST(FrameEnds1, AFileFromBeforeStaysUntilItIsAskedFor) {
  for (const bool door : {false, true}) {
    SCOPED_TRACE(door);
    House h;
    if (door) doored(h, {{"opening_beams", "under"}, {"verge_beams", "split"}});
    else sloped(h, 8, 4, "gable", 600, 450, {{"verge_beams", "split"}, {"opening_beams", "under"}});
    h.forget();
    const auto was = h.places();
    h.again(json::object());
    EXPECT_EQ(differ(was, h.places()), "");
    EXPECT_EQ(h.inputs().value("verge_beams", ""), "split");
    EXPECT_EQ(h.inputs().value("opening_beams", ""), "under");
    const std::string command = door ? "merge_opening_beams" : "run_beams_to_verge";
    h.make(command, {{"on_modified", "preserve"}});
    const auto now = h.places();
    EXPECT_NE(differ(was, now), "");
    h.make(command, {{"on_modified", "preserve"}});  // as often as one likes
    EXPECT_EQ(differ(now, h.places()), "");
    h.make(command, door ? json{{"opening_beams", "under"}} : json{{"verge_beams", "split"}});
    EXPECT_EQ(differ(was, h.places()), "");
  }
}
