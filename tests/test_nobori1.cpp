// Lane nobori1 (docs/406 その 22, docs/lanes/nobori1.md): the 登り梁 frame. generate_frame's roof_framing chooses per
// roof zone 和小屋 (the default, unchanged) or 登り梁: no 小屋梁 across and no 小屋束, 登り梁 along each roof plane's fall
// with their tops on the roof's underside, seated on the 桁 (水平切り) and cut plumb at the ends (鉛直切り), the 棟木 on
// 束 at the walls and on the columns under it. Houses of several forms (切妻・寄棟・片流れ, a 下屋), none an example.
#include <gtest/gtest.h>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

double volume(const TopoDS_Shape& s) {
  GProp_GProps props;
  BRepGProp::VolumeProperties(s, props);
  return props.Mass();
}

struct NoboriTest : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json call(const std::string& command, json args, bool ok = true) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_EQ(r.value("ok", false), ok) << command << ": " << r.dump().substr(0, 600);
    return ok ? r.value("result", json::object()) : r;
  }
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  double level(const json& result, const char* key) const {
    const std::string id = result.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << key;
    return 0;
  }
  std::map<std::string, const Object*> byKey() const {
    std::map<std::string, const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key")) out[o.attributes.at("frame_key")] = &o;
    return out;
  }
  // (lane roofframe D-23: the gable walls' 妻小屋束・間柱, told gable_wall, are not the 束 these tests count)
  std::vector<const Object*> ofKind(const std::string& role) const {
    std::vector<const Object*> out;
    for (const auto& [key, o] : byKey())
      if (o->attributes.count("kind") && o->attributes.at("kind") == role && !o->attributes.count("display_only") &&
          !o->attributes.count("gable_wall"))
        out.push_back(o);
    return out;
  }
  std::map<std::string, std::array<double, 6>> places() const {
    std::map<std::string, std::array<double, 6>> out;
    for (const auto& [key, o] : byKey()) {
      if (key.rfind("grid/", 0) == 0 || m.document().worldBounds(*o).IsVoid()) continue;
      std::array<double, 6> a{};
      m.document().worldBounds(*o).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
      out[key] = a;
    }
    return out;
  }
  static bool warns(const json& result, const std::string& text) {
    for (const auto& w : result.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  static json zone(const json& result, const std::string& name) {
    for (const auto& z : result.value("noboribari", json::array()))
      if (z.value("zone", std::string()) == name && z.value("status", std::string()) == "made") return z;
    return json::object();
  }
  // A one-storey house x by y bays, its eave level, and a roof made on it (the 桁's top).
  double house(int xBays, int yBays, json more = json::object()) {
    json inputs = {{"x_bays", xBays}, {"y_bays", yBays}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}};
    inputs.merge_patch(more);
    const json r = frame(inputs);
    return level(r, "eave_top");
  }
  std::string roof(double height, int xBays, int yBays, const std::string& kind, json more = json::object()) {
    json args = {{"outline", json::array({{0, 0}, {xBays * M, 0}, {xBays * M, yBays * M}, {0, yBays * M}})},
                 {"kind", kind}, {"height", height}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}};
    args.merge_patch(more);
    return call("create_roof", args).at("id");
  }
  // The common volume of two parts (mm3).
  double overlap(const Object& a, const Object& b) const {
    BRepAlgoAPI_Common common(m.document().worldShape(a), m.document().worldShape(b));
    return common.IsDone() ? volume(common.Shape()) : -1;
  }
  // Raise the roofs as the result asks, and make the frame again.
  json raiseAndRemake(const json& result) {
    for (const auto& z : result.value("noboribari", json::array()))
      if (z.contains("roof_adjust") && z.at("roof_adjust").is_object())
        call("change_roof", z.at("roof_adjust").at("change_roof"));
    return frame();
  }
};
}  // namespace

// 和小屋 is the default and the same as before: no input and roof_framing: wagoya give the same parts in the same
// places, and no 登り梁.
TEST_F(NoboriTest, WagoyaIsTheDefaultAndUnchanged) {
  const double eave = house(8, 6);
  roof(eave, 8, 6, "hip");
  const json plain = frame();
  const auto before = places();
  EXPECT_TRUE(plain.at("noboribari").empty());
  const json same = frame({{"roof_framing", "wagoya"}});
  EXPECT_EQ(places(), before);
  EXPECT_TRUE(ofKind("sloped_beam").empty());
  EXPECT_FALSE(ofKind("roof_beam").empty());
  EXPECT_FALSE(ofKind("rafter").empty());
}

// A 切妻 one-storey house: 登り梁 @910 on both slopes, no 小屋梁 / 小屋束 / 垂木, the 棟木 on 束 over the gable walls'
// 桁. The roof made on the 桁 is told to be raised (roof_adjust); raised, every 登り梁 sits on the 桁 with a 水平切り
// and its top is on the roof's underside.
TEST_F(NoboriTest, AGableRoofOfSlopedBeams) {
  const double eave = house(8, 6);
  const std::string id = roof(eave, 8, 6, "gable");
  json r = frame({{"roof_framing", "noboribari"}});
  json z = zone(r, "main");
  ASSERT_FALSE(z.empty()) << r.dump().substr(0, 2000);
  EXPECT_EQ(z.at("sloped_beams"), 18 + 4);  // the grid lines X0..X8 on each slope (lane ownerans1: + the 4 on the verges)
  ASSERT_TRUE(z.at("roof_adjust").is_object());
  const double plumb = 240 * std::sqrt(1 + .4 * .4);
  EXPECT_NEAR(z.at("roof_adjust").at("height_needed").get<double>(), std::ceil(eave + plumb - .4 * 105 / 2 - 1e-6), 1e-6);
  EXPECT_TRUE(warns(r, "登り梁が桁に乗せ掛けで載るには"));
  EXPECT_FALSE(z.at("seat_conflicts").empty());  // not raised: they would be cut through over the 桁
  r = raiseAndRemake(r);
  z = zone(r, "main");
  EXPECT_TRUE(z.at("roof_adjust").is_null());
  EXPECT_TRUE(z.at("seat_conflicts").empty()) << z.dump();
  EXPECT_GE(z.at("seats").get<int>(), 18);
  EXPECT_TRUE(ofKind("roof_beam").empty());
  EXPECT_TRUE(ofKind("rafter").empty());
  const auto posts = ofKind("roof_post");
  EXPECT_EQ(posts.size(), 2u);  // under the 棟木 on the gable walls' 桁
  ASSERT_EQ(ofKind("ridge").size(), 1u);
  const auto beams = ofKind("sloped_beam");
  ASSERT_EQ(beams.size(), 18u + 4);  // lane ownerans1: + the 4 けらばの登り梁 (the verges at both gable ends, both slopes)
  const auto roofs = construction::roofsToFit(m.document(), gp_Trsf());
  ASSERT_EQ(roofs.size(), 1u);
  const auto& fit = roofs.front();
  const auto plates = ofKind("eave_beam");
  for (const auto* b : beams) {
    const TopoDS_Shape s = m.document().worldShape(*b);
    EXPECT_TRUE(BRepCheck_Analyzer(s).IsValid()) << b->attributes.at("frame_key");
    // the cut solid is smaller than its plain prism
    EXPECT_LT(volume(s), 105.0 * 240 * 6000);
    // its tops at the two ends on the roof's underside, the lower at the roof's eave (to the roof's edge)
    for (const char* end : {"low_end_top", "high_end_top"}) {
      double x = 0, y = 0, zz = 0;
      ASSERT_EQ(std::sscanf(b->attributes.at(end).c_str(), "%lf,%lf,%lf", &x, &y, &zz), 3);
      const int k = fit.planeAt(x, std::clamp(y, 1.0, 6 * M - 1));
      ASSERT_GE(k, 0);
      EXPECT_NEAR(zz, fit.planes[static_cast<std::size_t>(k)].z(x, y), .5) << end;
    }
    EXPECT_EQ(b->attributes.at("low_end"), "eave");
    EXPECT_EQ(b->attributes.at("high_end"), "ridge");
    EXPECT_EQ(b->color, (Color{0.86, 0.52, 0.22}));  // seen as a 登り梁 in 3D
    for (const auto* p : plates) EXPECT_LT(overlap(*b, *p), 1.0) << b->attributes.at("frame_key");
  }
  // nothing of the frame stands through the roof
  for (const auto& f : construction::membersThroughRoofs(m.document())) ADD_FAILURE() << f.text;
  // the 棟木 sits under the 登り梁 (on_ridge): its top at their underside at the ridge line
  const auto* ridge = ofKind("ridge").front();
  EXPECT_NEAR(m.document().worldBounds(*ridge).CornerMax().Z(), fit.lines.front().from.Z() - plumb, .5);
  EXPECT_LT(overlap(*beams.front(), *ridge), 1.0);
  (void)id;
}

// A 寄棟: the 隅木 and the 棟木 carry the 登り梁 beside the hips (配付け), which end against the 隅木.
TEST_F(NoboriTest, AHipRoofHasHipsAndJackBeams) {
  const double eave = house(8, 6);
  roof(eave, 8, 6, "hip");
  json r = raiseAndRemake(frame({{"roof_framing", "noboribari"}}));
  const json z = zone(r, "main");
  ASSERT_FALSE(z.empty());
  EXPECT_TRUE(z.at("seat_conflicts").empty()) << z.dump();
  EXPECT_EQ(ofKind("hip_rafter").size(), 4u);
  EXPECT_EQ(ofKind("ridge").size(), 1u);
  int againstHip = 0;
  for (const auto* b : ofKind("sloped_beam")) {
    againstHip += b->attributes.at("high_end") == "hip";
    EXPECT_TRUE(BRepCheck_Analyzer(m.document().worldShape(*b)).IsValid());
  }
  EXPECT_GT(againstHip, 8);
  for (const auto* h : ofKind("hip_rafter"))
    for (const auto* b : ofKind("sloped_beam")) EXPECT_LT(overlap(*h, *b), 1.0) << b->attributes.at("frame_key");
  for (const auto& f : construction::membersThroughRoofs(m.document())) ADD_FAILURE() << f.text;
}

// A 片流れ: the 登り梁 run from the low 桁 over the high wall to the roof's edge; the 母屋 over the high wall (on 束 on
// its 桁) is made even with purlins: none.
TEST_F(NoboriTest, AShedRoofHasItsTopPurlinOverTheHighWall) {
  const double eave = house(6, 4, {{"roof", "shed"}});
  roof(eave, 6, 4, "shed", {{"fall", json::array({0, -1})}});
  json r = raiseAndRemake(frame({{"roof_framing", "noboribari"}}));
  const json z = zone(r, "main");
  ASSERT_FALSE(z.empty()) << r.dump().substr(0, 2000);
  EXPECT_TRUE(z.at("seat_conflicts").empty()) << z.dump();
  EXPECT_EQ(z.at("purlin_count"), 1) << z.dump();
  EXPECT_TRUE(ofKind("ridge").empty());
  EXPECT_EQ(ofKind("sloped_beam").size(), 7u);
  EXPECT_EQ(ofKind("roof_post").size(), 7u);  // under the top 母屋, on the high wall's 桁 at each grid line
  for (const auto* b : ofKind("sloped_beam")) {
    EXPECT_EQ(b->attributes.at("low_end"), "eave");
    EXPECT_EQ(b->attributes.at("high_end"), "edge");
  }
  for (const auto& f : construction::membersThroughRoofs(m.document())) ADD_FAILURE() << f.text;
}

// The 仕口 are chosen by form: 大入れ蟻掛け ends at the 桁's inner face (no seat on it, no projection) with its top at
// the 桁's top; 突き付け ends at the 棟木's face; 渡り腮 is notched by its depth; a projection stops short of the eave.
TEST_F(NoboriTest, TheJointsAreChosenByForm) {
  const double eave = house(8, 6);
  roof(eave, 8, 6, "gable");
  json r = raiseAndRemake(frame({{"roof_framing", "noboribari"},
                                 {"noboribari", {{"eave_joint", "ookire"}, {"ridge_joint", "butt"}, {"eave_hardware", "登り梁金物 A"}}}}));
  json z = zone(r, "main");
  ASSERT_FALSE(z.empty());
  EXPECT_TRUE(z.at("seat_conflicts").empty());
  const auto* b = ofKind("sloped_beam").front();
  double x = 0, y = 0, top = 0;
  std::sscanf(b->attributes.at("low_end_top").c_str(), "%lf,%lf,%lf", &x, &y, &top);
  EXPECT_NEAR(std::min(y, 6 * M - y), 105 / 2.0, .5);  // the 桁's inner face
  EXPECT_NEAR(top, eave, .5);                          // flush with the 桁's top
  std::sscanf(b->attributes.at("high_end_top").c_str(), "%lf,%lf,%lf", &x, &y, &top);
  EXPECT_NEAR(std::abs(y - 3 * M), 105 / 2.0, .5);  // the 棟木's face (its section is the 登り梁's, 105 wide)
  EXPECT_EQ(z.at("left_on_walls"), 4);  // none over the gable walls' 桁 (their tops would be in it)
  EXPECT_EQ(b->attributes.at("eave_joint"), "ookire");
  EXPECT_EQ(b->attributes.at("eave_hardware"), "登り梁金物 A");
  for (const auto* p : ofKind("eave_beam")) EXPECT_LT(overlap(*b, *p), 1.0);
  for (const auto* p : ofKind("ridge")) EXPECT_LT(overlap(*b, *p), 1.0);
  // 渡り腮 30 with a projection of 300 from the 桁芯
  r = raiseAndRemake(frame({{"noboribari", {{"eave_joint", "watariago"}, {"ridge_joint", "on_ridge"}, {"eave_projection", 300}}}}));
  z = zone(r, "main");
  EXPECT_EQ(z.at("seat_depth"), 30);
  EXPECT_TRUE(warns(r, "軒の持ち出しが屋根の軒先より短い"));
  b = ofKind("sloped_beam").front();
  std::sscanf(b->attributes.at("low_end_top").c_str(), "%lf,%lf,%lf", &x, &y, &top);
  EXPECT_NEAR(std::min(y, 6 * M - y), -300, .5);
  for (const auto* p : ofKind("eave_beam")) EXPECT_LT(overlap(*b, *p), 1.0);
  // a wrong choice is refused, nothing changes
  const auto before = places();
  call("generate_frame", {{"replace", frameId}, {"inputs", {{"noboribari", {{"eave_joint", "x"}}}}}, {"preview", false},
                          {"expected_revision", m.history().revision()}},
       false);
  call("generate_frame", {{"replace", frameId}, {"inputs", {{"roof_framing", {{"upper", "noboribari"}}}}}, {"preview", false},
                          {"expected_revision", m.history().revision()}},
       false);
  EXPECT_EQ(places(), before);
}

// Columns inside: one under the 棟木 goes up to it (棟持ち柱); one elsewhere keeps the 小屋梁 over it (told).
TEST_F(NoboriTest, ColumnsInsideAreRaisedOrKeepTheirTie) {
  const double eave = house(8, 6, {{"columns", json::array({{4, 3}, {2, 2}})}});
  roof(eave, 8, 6, "gable");
  json r = raiseAndRemake(frame({{"roof_framing", "noboribari"}}));
  const json z = zone(r, "main");
  ASSERT_FALSE(z.empty());
  ASSERT_EQ(z.at("raised_columns").size(), 1u) << z.dump();
  EXPECT_EQ(z.at("raised_columns")[0].at("column"), "column/4/3/1");
  const auto keys = byKey();
  const auto* column = keys.at("column/4/3/1");
  const auto* ridge = ofKind("ridge").front();
  EXPECT_NEAR(m.document().worldBounds(*column).CornerMax().Z(), m.document().worldBounds(*ridge).CornerMin().Z(), .5);
  ASSERT_EQ(z.at("kept_ties").size(), 1u);
  EXPECT_EQ(z.at("kept_ties")[0].at("column"), "column/2/2/1");
  EXPECT_EQ(ofKind("roof_beam").size(), 1u);
  EXPECT_TRUE(warns(r, "その通りの小屋梁を残しました"));
  // the 束 under the 棟木: on the gable walls' 桁 and on the kept 小屋梁 (the raised column carries the middle)
  EXPECT_EQ(ofKind("roof_post").size(), 3u);
}

// A two-storey house with a 下屋: the zones are chosen apart (the 下屋 和小屋, the main roof 登り梁, and the other way);
// a zone asked for 登り梁 with no roof over it is made 和小屋 and told.
TEST_F(NoboriTest, ZonesAreChosenApart) {
  json r = frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                  {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
  const double top = level(r, "eave_top");
  call("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", top}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  r = frame({{"roof_framing", {{"main", "noboribari"}, {"lower", "wagoya"}}}});
  EXPECT_FALSE(zone(r, "main").empty());
  EXPECT_FALSE(ofKind("sloped_beam").empty());
  bool lowerRafters = false;
  for (const auto& [key, o] : byKey())
    lowerRafters |= key.rfind("roof/lower/", 0) == 0 && o->attributes.at("kind") == "rafter";
  EXPECT_TRUE(lowerRafters);  // the 下屋: its own 片流れ, 和小屋
  r = frame({{"roof_framing", {{"main", "wagoya"}, {"lower", "noboribari"}}}});
  EXPECT_TRUE(ofKind("sloped_beam").empty());
  EXPECT_TRUE(warns(r, "下屋は登り梁（roof_framing: noboribari）ですが、上に屋根の物がまだ無いので、和小屋で作りました"));
}

// A 下屋 of its own roof (a lean-to against the upper storey): its 登り梁 end against the upper storey's wall.
TEST_F(NoboriTest, ALeanToEndsAgainstTheUpperWall) {
  json r = frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                  {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
  const double low = level(r, "second_fl");
  call("create_roof", {{"outline", json::array({{0, 4 * M}, {8 * M, 4 * M}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "shed"},
                       {"height", low}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"fall", json::array({0, 1})},
                       {"wall_sides", json::array({0})}});
  r = raiseAndRemake(frame({{"roof_framing", {{"lower", "noboribari"}}}}));
  const json z = zone(r, "lower");
  ASSERT_FALSE(z.empty()) << r.dump().substr(0, 3000);
  int wall = 0;
  for (const auto* b : ofKind("sloped_beam")) wall += b->attributes.at("high_end") == "wall" || b->attributes.at("high_end") == "edge";
  EXPECT_EQ(wall, static_cast<int>(ofKind("sloped_beam").size()));
  EXPECT_GT(wall, 0);
}

// Made again, saved and opened, undone: the 登り梁 stay as they were chosen (inputs kept, one's own section kept).
TEST_F(NoboriTest, RegenerationSaveAndUndoKeepThem) {
  const double eave = house(8, 6);
  roof(eave, 8, 6, "gable");
  raiseAndRemake(frame({{"roof_framing", "noboribari"}, {"noboribari", {{"spacing", 455}}}}));
  const std::size_t count = ofKind("sloped_beam").size();
  EXPECT_EQ(count, 34u + 4);  // @455 over 8 bays, both slopes (lane ownerans1: + the 4 on the verges)
  // one 登り梁's own section (lane frameinputs) stays through a regeneration
  const std::string one = ofKind("sloped_beam").front()->id, oneKey = ofKind("sloped_beam").front()->attributes.at("frame_key");
  call("set_frame_member_sections", {{"members", json::array({one})}, {"section", "TIMBER-105x300"}, {"preview", false},
                                     {"expected_revision", m.history().revision()}});
  frame();
  EXPECT_EQ(ofKind("sloped_beam").size(), count);
  EXPECT_EQ(byKey().at(oneKey)->attributes.at("section_override"), "TIMBER-105x300");
  // save and open: the cut shapes come back the same
  std::map<std::string, double> volumes;
  for (const auto* b : ofKind("sloped_beam")) volumes[b->attributes.at("frame_key")] = volume(m.document().worldShape(*b));
  Document reopened;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), reopened));
  int seen = 0;
  for (const auto& o : reopened.objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "sloped_beam") {
      EXPECT_NEAR(volume(reopened.worldShape(o)), volumes.at(o.attributes.at("frame_key")), 1.0);
      ++seen;
    }
  EXPECT_EQ(seen, static_cast<int>(count));
  // undo goes back to the frame before (和小屋 of the first frame's state is several steps back: one step at a time)
  call("undo", json::object());
  EXPECT_EQ(byKey().at(oneKey)->attributes.at("section_override"), "TIMBER-105x300");  // the last remake undone
  call("redo", json::object());
  EXPECT_EQ(ofKind("sloped_beam").size(), count);
}

// The read-back (sloped_beams) and the marks: G by default, chosen per drawing set.
TEST_F(NoboriTest, ReadBackAndMarks) {
  const double eave = house(6, 4);
  roof(eave, 6, 4, "gable");
  raiseAndRemake(frame({{"roof_framing", "noboribari"}, {"noboribari", {{"ridge_hardware", "棟金物 B"}}}}));
  json read = call("sloped_beams", json::object());
  EXPECT_EQ(read.at("count"), 14 + 4);  // lane ownerans1: + the 4 けらばの登り梁 (the verges at both gable ends, both slopes)
  EXPECT_EQ(read.at("mark_prefix"), "G");
  ASSERT_EQ(read.at("frames").size(), 1u);
  const json& first = read.at("frames")[0].at("sloped_beams")[0];
  EXPECT_EQ(first.at("section"), "TIMBER-105x240");
  EXPECT_NEAR(first.at("pitch_sun").get<double>(), 4, 1e-9);
  EXPECT_EQ(first.at("ridge_hardware"), "棟金物 B");
  EXPECT_TRUE(first.at("low_end_top").is_array());
  EXPECT_EQ(read.at("frames")[0].at("roof_framing"), "noboribari");
  // by one part of the frame
  EXPECT_EQ(call("sloped_beams", {{"frame", first.at("id")}}).at("count"), 14 + 4);
  // take_off: the marks start with G, then with the letters chosen for the drawing set
  const auto marks = [&] {
    std::vector<std::string> out;
    const json report = call("take_off", {{"system", "timber"}});  // kept: not a temporary's member in a range-for
    for (const auto& row : report.at("rows"))
      if (row.value("role", std::string()) == "sloped_beam") out.push_back(row.at("mark"));
    return out;
  };
  auto g = marks();
  ASSERT_FALSE(g.empty());
  EXPECT_EQ(g.front().substr(0, 1), "G");
  call("set_construction_overrides", {{"system", "timber"}, {"overrides", {{"source", {{"name", "図面の符号"}, {"version", "1"}, {"date", "2026-12-09"}, {"url", "-"}}}, {"normative", "user"}, {"roles", {{"entries", {{"sloped_beam", {{"mark_prefix", "T"}}}}}}}}}});
  g = marks();
  ASSERT_FALSE(g.empty());
  EXPECT_EQ(g.front().substr(0, 2), "T0");
  call("set_construction_overrides", {{"system", "timber"}, {"overrides", {{"source", {{"name", "図面の符号"}, {"version", "1"}, {"date", "2026-12-09"}, {"url", "-"}}}, {"normative", "user"}, {"roles", {{"entries", {{"sloped_beam", {{"mark_prefix", "t1"}}}}}}}}}}, false);
}

// Lane structfig1: the 登り梁 the frame makes are worked out, with the depth their 渡り腮 leaves over the 桁 (the cut's box is far larger).
TEST_F(NoboriTest, TheSlopedBeamsOfTheFrameAreWorkedOutWithTheirSeats) {
  const double eave = house(8, 4);
  call("set_roof_type", {{"ids", json::array({roof(eave, 8, 4, "gable")})}, {"type", "metal_standing_seam"}});
  raiseAndRemake(frame({{"roof_framing", "noboribari"}}));
  call("set_load_inputs", {{"parts", {{"purlin", {{"row", "purlin_2m"}}}, {"ceiling", {{"row", "ceiling_board"}}}}}});
  call("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
  // what W and K give them can be told for all of them at once, as for the other beams
  const json none = {{"m_knm", 0}, {"q_kn", 0}};
  call("set_member_check", {{"forces", {{"role:sloped_beam", {{"w", none}, {"k", none}, {"source", "試験"}}}}}});
  const json beams = call("sloped_beams", json::object()).at("frames")[0].at("sloped_beams"), checks = call("beam_detail_checks", json::object());
  int seen = 0;
  for (const auto& s : beams) {
    const json low = s.at("low_end_top"), high = s.at("high_end_top");
    if (low[1].get<double>() > 0) continue;  // (the one on the other side of the 棟 is its mirror)
    for (const auto& b : checks.at("beams")) {
      if (b.at("id") != s.at("id")) continue;
      const double depth = b.at("section").at("depth_mm"), width = b.at("section").at("width_mm");
      const double rise = (high[2].get<double>() - low[2].get<double>()) / (high[1].get<double>() - low[1].get<double>()), upright = std::sqrt(1 + rise * rise);
      // the 桁 on Y 0: its outer edge is where the seat is the deepest
      double wide = 0;
      for (const Object* o : ofKind("eave_beam")) {
        double x0, y0, z0, x1, y1, z1;
        Bnd_Box box = m.document().worldBounds(*o);
        box.SetGap(0);
        box.Get(x0, y0, z0, x1, y1, z1);
        if (x1 - x0 > y1 - y0 && std::abs(y0 + y1) < 20) wide = -y0;
      }
      const double edge = low[2].get<double>() + rise * (-wide - low[1].get<double>()) - depth * upright, left = depth - (eave - edge) / upright;
      ASSERT_TRUE(b.at("spans")[0].at("ends").is_object()) << b.at("missing");
      const json& start = b.at("spans")[0].at("ends").at("start");
      const std::string said = start.at("text").get<std::string>(), word = "せい ";
      ASSERT_NE(said.find(word), std::string::npos) << said;
      EXPECT_NEAR(std::stod(said.substr(said.find(word) + word.size())), left, 0.8) << said;  // (told to the whole mm)
      EXPECT_GT(left, depth / 2);
      EXPECT_GT(width, 0);
      ++seen;
    }
  }
  EXPECT_GT(seen, 4);
}
