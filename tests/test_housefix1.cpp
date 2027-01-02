// Lane housefix1 (docs/lanes/housefix1.md): docs/lanes/houses2.md §6 1・2・3・5・11・12, on houses of these tests' own.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <gp_Ax3.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "../src/core/src/PrecutTables.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawnOnce.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/draw/Drawing.h"
#include "sbr/geom/Measure.h"

using nlohmann::json;
namespace doc = sbr::doc;
namespace draw = sbr::draw;
using draw::Item;

namespace {
constexpr double M = 910;
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Housefix1 : testing::Test {
  doc::Modeler m;
  sbr::api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json applied(const std::string& command, json args) {
    args["expected_revision"] = ok(command, args).value("revision", -1);
    args["preview"] = false;
    return ok(command, args);
  }
  static std::string attr(const doc::Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  }
  std::vector<const doc::Object*> ofKind(const std::string& kind) const {
    std::vector<const doc::Object*> out;
    for (const doc::Object& o : m.document().objects())
      if (attr(o, "kind") == kind && !o.shape.IsNull()) out.push_back(&o);
    return out;
  }
  std::array<double, 6> box(const doc::Object& o) const {
    const Bnd_Box b = sbr::geom::exactBounds(m.document().worldShape(o));
    return {b.CornerMin().X(), b.CornerMin().Y(), b.CornerMin().Z(), b.CornerMax().X(), b.CornerMax().Y(), b.CornerMax().Z()};
  }
  double level(const std::string& name) const {
    for (const auto& l : m.document().settings().levels)
      if (l.name.size() >= name.size() && l.name.compare(l.name.size() - name.size(), name.size(), name) == 0) return l.elevation;
    return -1e9;
  }
  draw::View sectionX(double x, bool insulation) {  // looking along -X, u: world y
    draw::ViewSpec spec;
    spec.kind = draw::ViewKind::Section;
    spec.frame = gp_Ax3(gp_Pnt(x, 0, 0), gp_Dir(1, 0, 0), gp_Dir(0, 1, 0));
    spec.insulation = insulation;
    spec.paperScale = 50;
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << view.error();
    return view ? *view : draw::View{};
  }
  // The cut's level lines at height z that are over u.
  static int levelLines(const draw::View& v, double u, double z) {
    int n = 0;
    for (const Item& i : v.items)
      if (i.pen == draw::Pen::Cut && i.kind == Item::Kind::Line && i.points.size() == 2 && std::abs(i.points[0].Y() - z) < 0.6 &&
          std::abs(i.points[1].Y() - z) < 0.6 && std::min(i.points[0].X(), i.points[1].X()) < u && std::max(i.points[0].X(), i.points[1].X()) > u)
        ++n;
    return n;
  }
  static std::string notes(const draw::View& v) {
    std::string out;
    for (const std::string& n : v.calculationNotes) out += n + "\n";
    return out;
  }
};

// 6 by 4 bays, two storeys: a joisted floor (12 boards on 根太) or a joistless one (24), its drawn floor over it.
struct FloorHouse : Housefix1 {
  double fl1 = 0, fl2 = 0;
  std::string slab;
  void house(bool bath, const std::string& type = "") {
    json inputs = {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"finish_thickness", 12}};
    if (!type.empty()) inputs["first_floor_system"] = "joistless", inputs["sections"] = {{"floor_sheathing", "PLYWOOD-24"}};
    applied("generate_frame", {{"inputs", inputs}});
    fl1 = level("1FL"), fl2 = level("2FL");
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    if (bath) {
      ok("create_wall", {{"points", json::array({{2 * M, 0}, {2 * M, 2 * M}, {0, 2 * M}})}, {"type", "interior_board"}, {"height", fl2 - fl1}, {"base", fl1}});
      ok("create_room", {{"at", {1 * M, 1 * M}}, {"base", fl1}, {"name", "浴室"}});
      ok("create_room", {{"at", {4 * M, 3 * M}}, {"base", fl1}, {"name", "居間"}});
      ok("place_fixture", {{"product", "lidea-1616"}, {"position", {1 * M, 1 * M, fl1}}});
      json again = {{"replace", ""}, {"inputs", inputs}};
      for (const doc::Object& o : m.document().objects())
        if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) again["replace"] = o.id;
      applied("generate_frame", again);
    }
    const double thickness = 24;
    slab = ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl1}, {"thickness", type.empty() ? thickness : 36.0}})["id"];
    ok("set_insulation", {{"ids", {slab}}, {"material", "押出法ポリスチレンフォーム"}, {"thickness_mm", 65}, {"conductivity", 0.028}, {"placement", "fill"}, {"source", "試験の値"}});
  }
  std::array<double, 2> boards() {  // of the first storey: their heights
    std::array<double, 2> z{1e9, -1e9};
    for (const auto* o : ofKind("floor_sheathing"))
      if (const auto b = box(*o); b[5] < fl1 + 1) z = {std::min(z[0], b[2]), std::max(z[1], b[5])};
    return z;
  }
};
}  // namespace

// §6 1: the frame's boards in the floor's own thickness are drawn once, and its insulation is under them, between the 大引.
TEST_F(FloorHouse, AFloorAndItsBoardsAreOneAndTheInsulationIsBetweenTheMembers) {
  house(false);
  const auto z = boards();
  ASSERT_LT(z[0], z[1]);
  ASSERT_LT(z[1], fl1 - 2);        // there is a finish over the boards
  const double top = box(*m.document().find(slab))[5], bottom = box(*m.document().find(slab))[2];
  ASSERT_NEAR(top, fl1, 0.01);
  ASSERT_GT(z[1], bottom + 1) << "the test's floor and boards must overlap";
  const doc::DrawnOnce once = doc::drawnOnce(m.document());
  ASSERT_TRUE(once.floors.count(slab));
  const doc::DrawnFloor& floor = once.floors.at(slab);
  EXPECT_TRUE(floor.onMembers);
  EXPECT_NEAR(floor.underside, std::min(z[0], bottom), 0.01);
  double girders = -1e9;
  for (const auto* o : ofKind("floor_girder")) girders = std::max(girders, box(*o)[5]);
  EXPECT_NEAR(floor.membersTop, girders, 0.01);  // under the 根太: 65 mm does not go between them
  EXPECT_NEAR(floor.insulationTop(65), girders, 0.01);
  EXPECT_NEAR(floor.insulationTop(30), floor.underside, 0.01);
  EXPECT_NEAR(sbr::geom::exactBounds(floor.drawn).CornerMin().Z(), z[1], 0.01);  // the finish only
  EXPECT_NEAR(sbr::geom::exactBounds(floor.open).CornerMin().Z(), bottom, 0.01);

  const draw::View v = sectionX(1.4 * M, true);
  const double u = 1.3 * M;
  EXPECT_EQ(levelLines(v, u, bottom), z[0] < bottom + 0.6 && z[0] > bottom - 0.6 ? 1 : 0) << "the floor's own underside is inside the boards";
  EXPECT_GE(levelLines(v, u, fl1), 1);
  EXPECT_TRUE(has(notes(v), "大引・根太などの間に")) << notes(v);
  // the marks: under the boards, none across a 大引 or a 土台
  const auto members = doc::membersInBand(m.document(), [] {
    gp_Trsf t;
    t.SetTransformation(gp_Ax3(gp_Pnt(1.4 * M, 0, 0), gp_Dir(1, 0, 0), gp_Dir(0, 1, 0)));
    return t;
  }(), floor.membersTop - 65, floor.membersTop);
  EXPECT_GE(members.size(), 2u);
  int marks = 0;
  for (const Item& i : v.items) {
    if (i.pen != draw::Pen::Hatch) continue;  // lane marks1: the boards' grid
    double u0 = 1e9, u1 = -1e9, v0 = 1e9, v1 = -1e9;
    for (const auto& p : i.points) u0 = std::min(u0, p.X()), u1 = std::max(u1, p.X()), v0 = std::min(v0, p.Y()), v1 = std::max(v1, p.Y());
    if (v1 > fl1 || v0 < fl1 - 200) continue;
    ++marks;
    EXPECT_LE(v1, floor.membersTop + 0.01);
    EXPECT_GE(v0, floor.membersTop - 65.01);
    for (const auto& w : members) EXPECT_FALSE(u0 < w[1] - 1 && u1 > w[0] + 1) << u0 << "-" << u1 << " over a member at " << w[0];
  }
  EXPECT_GE(marks, 2);
}

// A floor of a type that has the board as its layer: the layer is drawn, not the frame's board over it.
TEST_F(FloorHouse, ATypesBoardLayerIsTheFramesBoard) {
  house(false, "layers");
  const auto z = boards();
  ok("define_type", {{"name", "床"}, {"part", "floor"}, {"layers", {{{"name", "フローリング"}, {"thickness", 12}}, {{"name", "構造用合板"}, {"thickness", 24}}}}});
  ok("set_type_name", {{"ids", {slab}}, {"name", "床"}});
  const doc::DrawnOnce once = doc::drawnOnce(m.document());
  ASSERT_NEAR(z[1] - z[0], 24, 0.01);
  int doubled = 0;
  for (const auto* o : ofKind("floor_sheathing"))
    if (box(*o)[5] < fl1 + 1) {
      EXPECT_TRUE(once.boards.count(o->id));
      ++doubled;
    }
  EXPECT_GT(doubled, 0);
  EXPECT_NEAR(sbr::geom::exactBounds(once.floors.at(slab).drawn).CornerMin().Z(), fl1 - 36, 0.01);  // the floor as it is
}

// §6 2: under the unit bath neither the floor nor its insulation; the rest of the floor as it was.
TEST_F(FloorHouse, NoFloorAndNoInsulationUnderAUnitBath) {
  house(true);
  const doc::DrawnFloor floor = doc::drawnOnce(m.document()).floors.at(slab);
  ASSERT_EQ(floor.baths, std::vector<std::string>{"浴室"});
  const auto in = [&](const TopoDS_Shape& shape, double x, double y) {
    BRepClass3d_SolidClassifier at(shape, gp_Pnt(x, y, fl1 - 1), 1e-3);
    return at.State() == TopAbs_IN;
  };
  EXPECT_FALSE(in(floor.open, 1 * M, 1 * M));
  EXPECT_FALSE(in(floor.drawn, 1 * M, 1 * M));
  EXPECT_TRUE(in(floor.open, 3 * M, 1 * M));
  EXPECT_TRUE(in(floor.open, 1 * M, 3 * M));
  const draw::View v = sectionX(1.1 * M, true);
  EXPECT_EQ(levelLines(v, 1 * M, fl1), 0);
  EXPECT_GE(levelLines(v, 3 * M, fl1), 1);
  EXPECT_TRUE(has(notes(v), "「浴室」の下は、床組が無いので")) << notes(v);
  EXPECT_FALSE(has(notes(sectionX(4.4 * M, true)), "床組が無い"));  // not cut there
  // the plan's range of the insulation too
  for (const auto& area : doc::Modeler::insulationAreas(m.document(), fl1 + 1000)) {
    if (area.id != slab || area.region.IsNull()) continue;
    GProp_GProps props;
    BRepGProp::SurfaceProperties(area.region, props);
    EXPECT_NEAR(std::abs(props.Mass()), (6 * 4 - 2 * 2) * M * M, 1e4);
  }
}

// A bathroom built with a floor (在来の浴室: no unit bath, bath_floors false) keeps it; under a unit bath the floor goes even
// where a frame made before still has its members, and the drawing says so.
TEST_F(FloorHouse, ABathroomBuiltWithAFloorKeepsIt) {
  house(true);
  json again = {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"finish_thickness", 12}, {"bath_floors", false}}}};
  for (const doc::Object& o : m.document().objects())
    if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) again["replace"] = o.id;
  applied("generate_frame", again);
  const doc::DrawnFloor unit = doc::drawnOnce(m.document()).floors.at(slab);
  EXPECT_EQ(unit.bathFramed, std::vector<bool>{true});
  EXPECT_TRUE(has(notes(sectionX(1.1 * M, true)), "要確認：架構に大引・根太などが残っています"));
  ok("delete", {{"ids", {ofKind("fixture").front()->id}}});
  EXPECT_TRUE(doc::drawnOnce(m.document()).floors.at(slab).baths.empty());
}

// §6 1: the 耐力壁's sheet that is the wall type's own 合板 is drawn once, where the wall is shown.
TEST_F(Housefix1, AWallsSheetIsItsTypesLayer) {
  applied("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}}}});
  const double fl1 = level("1FL"), fl2 = level("2FL");
  for (const auto& [z, h] : {std::make_pair(fl1, fl2 - fl1), std::make_pair(fl2, 2600.0)})
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"height", h}, {"base", z}});
  const auto* wall = ofKind("wall").front();
  // A sheet where the layer is, 5 mm off it, and one 60 mm off (another board).
  const auto usage = doc::Modeler::layerUsage(m.document(), *wall);
  ASSERT_TRUE(usage && usage->wall);
  double board = 0, at = 0, e = usage->offset;
  for (const auto& l : usage->layers) {
    const double next = e + (usage->towardsLeft ? l.thickness : -l.thickness);
    if (has(l.name, "合板")) board = l.thickness, at = (e + next) / 2;
    e = next;
  }
  ASSERT_GT(board, 0) << "the type has a 合板 layer";
  const auto line = doc::Modeler::wallReferenceLine(m.document(), *wall);
  ASSERT_TRUE(line);
  const gp_Vec along = gp_Vec(line->first, line->second).Normalized(), left(-along.Y(), along.X(), 0);
  const double foot = box(*wall)[2];  // of the wall as drawn (its siding may go down over the 土台)
  const auto sheet = [&](double off, const char* key) {
    doc::Object o;
    const gp_Pnt mid = line->first.Translated(along * (1.5 * M) + left * (at + off));
    const double t = board / 2, w = 455;
    std::vector<gp_Pnt> outline;
    for (const auto& [u, v] : {std::make_pair(-w, -t), std::make_pair(w, -t), std::make_pair(w, t), std::make_pair(-w, t)})
      outline.push_back(mid.Translated(along * u + left * v));
    const auto id = m.createSlab(outline, fl1 + 2000, fl1 + 2000 - foot + 100);
    EXPECT_TRUE(id) << id.error();
    EXPECT_TRUE(m.setAttribute({*id}, "kind", "wall_panel"));
    EXPECT_TRUE(m.setAttribute({*id}, "frame_key", key));
    return *id;
  };
  const auto same = sheet(5, "panel/t/1"), other = sheet(60, "panel/t/2");
  const doc::DrawnOnce once = doc::drawnOnce(m.document());
  ASSERT_TRUE(once.boards.count(same));
  EXPECT_FALSE(once.boards.count(other));
  const auto& rest = once.boards.at(same);
  ASSERT_FALSE(rest.rest.IsNull()) << "its strip under the wall, on the 土台, is still drawn";
  EXPECT_NEAR(sbr::geom::exactBounds(rest.rest).CornerMax().Z(), foot, 0.1);
  EXPECT_NEAR(sbr::geom::exactBounds(rest.rest).CornerMin().Z(), foot - 100, 0.1);
  EXPECT_TRUE(std::find(rest.hosts.begin(), rest.hosts.end(), wall->id) != rest.hosts.end());
}

// §6 3: the pitch of the 間柱 and the 大引 is to what stands next to them, not to the next of the same length; every set's
// 部材符号表 has the pieces between the joints.
TEST_F(Housefix1, ThePitchIsTheOneTheyAreSetOutAt) {
  applied("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 5}, {"storeys", 2}}}});
  int studs = 0, girders = 0;
  const auto look = [&](draw::ViewSpec spec) {
    spec.memberLabels = true;
    spec.paperScale = 50;
    const auto view = draw::makeView(m.document(), spec);
    ASSERT_TRUE(view) << view.error();
    for (const auto& mark : view->parts) {  // lane plainframe1: the 部材符号表's marks (the drawing writes the sections only)
      const auto at = mark.text.find('@');
      if (mark.role != "stud" && mark.role != "floor_girder") {
        EXPECT_EQ(mark.spacing, 0.0) << mark.text;
        continue;
      }
      const double every = mark.role == "stud" ? 455 : 910;
      if (mark.spacing > 0) EXPECT_NEAR(mark.spacing, every, 1) << mark.text;
      if (at == std::string::npos) continue;
      EXPECT_NEAR(std::atof(mark.text.c_str() + at + 1), every, 1) << mark.text;
      ++(mark.role == "stud" ? studs : girders);
    }
  };
  for (const char* preset : {"foundation", "first_floor"}) look(*draw::framingView(m.document(), preset, "", false, {}));
  draw::ViewSpec elevation;
  elevation.kind = draw::ViewKind::Section;
  elevation.frame = gp_Ax3(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0), gp_Dir(1, 0, 0));
  elevation.sectionDepth = 150;
  look(elevation);
  EXPECT_GT(studs, 0);
  EXPECT_GT(girders, 0);
}

TEST_F(Housefix1, ADrawingsTableHasThePiecesAndEveryRafter) {
  applied("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 5}, {"storeys", 2}}}});
  const json parts = json::parse(*sbr::construction::takeOff(m.document(), json{{"visible_only", true}}.dump())).at("parts");
  std::map<std::string, std::map<std::string, int>> count;
  std::map<std::string, std::string> section;
  for (const json& p : parts) ++count[p.at("role_name")][p.at("mark")], section[p.at("mark")] = p.at("section");
  ASSERT_FALSE(count["垂木"].empty());
  ASSERT_FALSE(count["間柱"].empty());
  draw::Table t;
  t.headers = {"符号", "名称", "断面 (mm)", "長さ (mm)", "本数", "樹種等", "等級", "間隔"};
  const std::string rafter = count["垂木"].begin()->first, stud = count["間柱"].begin()->first;
  t.rows = {{rafter + "ほか", "垂木", section[rafter], "1", "1", "", "", "@455"}, {stud, "間柱", section[stud], "1", "1", "", "", ""}};
  doc::completeMemberMarks(m.document(), t, false);  // a drawing's own
  std::map<std::string, int> rafters, studs;
  for (const auto& row : t.rows) {
    if (row[1] == "垂木" && !row[4].empty()) rafters[row[0]] = std::stoi(row[4]);
    if (row[1] == "間柱") studs[row[0]] = std::stoi(row[4]);
  }
  EXPECT_EQ(rafters, count["垂木"]);
  EXPECT_EQ(studs.size(), 1u);  // the other studs' marks are not on this drawing
  const auto notes = t.notes.size();
  doc::completeMemberMarks(m.document(), t);  // joined into the set's: nothing said twice
  std::set<std::string> once(t.notes.begin(), t.notes.end());
  EXPECT_EQ(once.size(), t.notes.size());
  EXPECT_GE(t.notes.size(), notes);
}

// §6 5: roofs of one type name with their own pitch and insulation are rows of their own.
TEST_F(Housefix1, ATypesTableHasARowForEachSize) {
  std::vector<std::string> roofs;
  for (const auto& [x, pitch] : {std::make_pair(0.0, 4.0), std::make_pair(10 * M, 1.5), std::make_pair(20 * M, 4.0)})
    roofs.push_back(ok("create_roof", {{"outline", json::array({{x, 0}, {x + 4 * M, 0}, {x + 4 * M, 4 * M}, {x, 4 * M}})}, {"kind", "gable"}, {"height", 3000},
                                       {"pitch", pitch}, {"eave", 600}, {"gable_eave", 450}}).at("id"));
  ok("set_type_name", {{"ids", roofs}, {"name", "屋根 金属板"}});
  const auto rows = [&] {
    return doc::scheduleTable(m.document(), 4).rows;
  };
  auto now = rows();
  ASSERT_EQ(now.size(), 2u);
  std::map<std::string, std::string> byPitch;
  for (const auto& r : now) byPitch[r[4]] = r[2];
  EXPECT_EQ(byPitch["4.0 寸"], "2");
  EXPECT_EQ(byPitch["1.5 寸"], "1");
  ok("set_insulation", {{"ids", {roofs[2]}}, {"material", "フェノールフォーム"}, {"thickness_mm", 90}, {"conductivity", 0.02}, {"placement", "outside"}, {"source", "試験の値"}});
  now = rows();
  ASSERT_EQ(now.size(), 3u);
  EXPECT_TRUE(std::any_of(now.begin(), now.end(), [](const auto& r) { return r[2] == "1" && r[4] == "4.0 寸" && has(r[7], "フェノールフォーム 90 mm（外張り）"); }));
  for (const auto& r : now) EXPECT_FALSE(has(r[7], "混ざって"));
}

// §6 11: a stair that turns: no hole in the ceiling at the corner it does not go through.
TEST_F(Housefix1, TheCeilingStaysAtTheCornerAStairDoesNotGoThrough) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  // up along Y, a turn, then along X: the corner inside the turn (large x, small y) is free
  ok("create_stair", {{"path", {{455, 0}, {455, 2275}, {2730, 2275}}}, {"rise", 2900}, {"width", 800}});
  const auto holes = doc::floorHoles(m.document(), "second_floor");
  ASSERT_EQ(holes.size(), 1u);
  EXPECT_TRUE(holes[0].stair);
  EXPECT_FALSE(holes[0].given);
  const auto open = [&](const doc::FloorHole& hole, double x, double y) {
    for (const auto& r : doc::holeWithoutCeiling(m.document(), hole, 2400))
      if (x > r[0] && x < r[2] && y > r[1] && y < r[3]) return true;
    return false;
  };
  EXPECT_TRUE(open(holes[0], 455, 2275));    // the turn
  EXPECT_TRUE(open(holes[0], 2000, 2275));   // the upper flight
  EXPECT_FALSE(open(holes[0], 2000, 700));   // the corner without the stair
  // a hole given to the frame: open where the floor over it is open, closed where the storey above has a floor
  doc::FloorHole given{{0, 0, 2730, 2730}, true, true};
  EXPECT_TRUE(open(given, 2000, 700));
  ok("create_slab", {{"outline", json::array({{1000, 0}, {2730, 0}, {2730, 1700}, {1000, 1700}})}, {"top", 2900}, {"thickness", 24}});
  EXPECT_FALSE(open(given, 2000, 700));
  EXPECT_TRUE(open(given, 2000, 2275));
  // a 吹抜 is open whole
  given.stair = false;
  EXPECT_EQ(doc::holeWithoutCeiling(m.document(), given, 2400), (std::vector<std::array<double, 4>>{given.at}));
}

// Lane housemerge1: the ceiling being made is not the floor over the hole: its board, a slab until it is named a ceiling, came
// within 400 mm of where the stair arrives (2,900 from floor to floor, a ceiling at 2,500) and closed the free corner. The hole
// is away from the walls: at a wall the board stops short of the hole's edge, and the strip left open there hid it.
TEST_F(Housefix1, ACeilingBeingMadeIsNotTheFloorOverTheHole) {
  applied("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"storey_height", 2900},
                                         {"floor_openings", json::array({json{{"storey", 2}, {"x", {2, 5}}, {"y", {1, 4}}}})}}}});
  double floor1 = -1;
  for (const auto& l : m.document().settings().levels)
    if (doc::floorLevelStorey(l.name) == 1) floor1 = l.elevation;
  ASSERT_GE(floor1, 0);
  ok("create_stair", {{"path", {{2 * M + 455, M}, {2 * M + 455, M + 2275}, {5 * M, M + 2275}}}, {"base", floor1}, {"rise", 2900}, {"width", 800}});
  const json room{{"name", "LDK"}, {"points", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}}}, {"finish", {{"ceiling_height", 2500}}}};
  ok("layout_storey", {{"base", floor1}, {"height", 2700}, {"rooms", json::array({room})}});
  const json made = ok("make_ceilings");
  ASSERT_EQ(made.at("ids").size(), 1u) << made.dump();
  const auto boarded = [&](double x, double y) {
    for (const auto* o : ofKind("ceiling"))
      if (BRepClass3d_SolidClassifier(m.document().worldShape(*o), gp_Pnt(x, y, floor1 + 2505), 1e-3).State() == TopAbs_IN) return true;
    return false;
  };
  EXPECT_TRUE(boarded(6 * M, 2 * M));
  EXPECT_FALSE(boarded(2 * M + 2000, M + 2275));  // the upper flight
  EXPECT_FALSE(boarded(2 * M + 2000, M + 700));   // the free corner: the frame has no floor over it
  // and it is as it would be made again: a wall elsewhere changed makes no new ceiling
  const std::string before = ofKind("ceiling").at(0)->id;
  ok("create_wall", {{"points", {{20000, 0}, {23000, 0}}}, {"thickness", 120}, {"base", floor1}, {"height", 2700}});
  ASSERT_EQ(ofKind("ceiling").size(), 1u);
  EXPECT_EQ(ofKind("ceiling").at(0)->id, before);
}

// §6 12: the joints leave no short piece where the length lets them, and none longer than the stock.
TEST_F(Housefix1, JoinedMembersHaveNoShortPieces) {
  for (const auto& [x, y] : {std::make_pair(5, 4), std::make_pair(9, 5), std::make_pair(10, 9), std::make_pair(13, 7)}) {
    m.newDocument();
    applied("generate_frame", {{"inputs", {{"x_bays", x}, {"y_bays", y}, {"storeys", 2}}}});
    const auto joints = doc::jointsInMembers(m.document());
    ASSERT_FALSE(joints.empty()) << ofKind("joint").size();
    int joined = 0;
    const json taken = json::parse(*sbr::construction::takeOff(m.document(), json{{"visible_only", true}}.dump()));
    for (const json& p : taken.at("parts")) {
      const auto it = joints.find(p.at("id").get<std::string>());
      if (it == joints.end() || !p.contains("axis_start")) continue;
      const auto at = [&](const char* key) { return gp_Pnt(p.at(key)[0].get<double>(), p.at(key)[1].get<double>(), p.at(key)[2].get<double>()); };
      const gp_Pnt a = at("axis_start");
      const gp_Vec along(a, at("axis_end"));
      const double length = along.Magnitude();
      std::vector<double> cuts{0.0, length};
      for (const gp_Pnt& j : it->second)
        if (const double t = gp_Vec(a, j).Dot(along) / length; t > 5 && t < length - 5) cuts.push_back(t);
      std::sort(cuts.begin(), cuts.end());
      if (cuts.size() < 3) continue;
      ++joined;
      for (std::size_t k = 1; k < cuts.size(); ++k) {
        EXPECT_GE(cuts[k] - cuts[k - 1], 600 - 1) << x << "x" << y << " " << p.at("role") << " " << length;
        EXPECT_LE(cuts[k] - cuts[k - 1], 4000 + 160) << x << "x" << y << " " << p.at("role") << " " << length;
      }
    }
    EXPECT_GT(joined, 4) << x << "x" << y;
  }
}
