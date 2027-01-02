// Lane sitefix1 (docs/lanes/sitefix1.md): what does not fit when the house is built as it is drawn, told by the check and on
// the construction set's sheets: posts and bolts at the 人通口 (A-2), the insulation in the roof (A-3), a floor thicker than
// its height (A-4), the 玄関's door, sill and kitchen (A-8), the 矩計図's leaders, sash and eaves (B-3, B-4), the 防水紙 (B-5),
// the posts of the storey below in an opening (B-7). The application's sheets stay as they were.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PlanDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

struct SiteFix : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  json replaceable(const std::string& command, json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok(command, args);
  }
  ObjectId post(double x, double y, double z0, double z1) {
    Modeler::MemberSpec s;
    s.start = {x, y, z0}, s.end = {x, y, z1};
    s.section.width = s.section.depth = 105;
    s.role = "column";
    s.materialClass = "timber";
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  // A one-storey frame of 6 x 4 bays with a stem on x = 3 bays, and walls round it.
  std::string frame() {
    const json f = replaceable("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                                                             {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}})}}}});
    const std::string id = f.at("levels").at("first_fl");
    for (const auto& l : m.levels())
      if (l.id == id) fl = l.elevation;
    return f.at("frame");
  }
  std::vector<SiteFit> of(const std::string& kind) {
    std::vector<SiteFit> out;
    for (SiteFit& f : siteFits(m.document()))
      if (f.kind == kind) out.push_back(std::move(f));
    return out;
  }
  bool checked(const std::string& kind) {
    const json all = ok("check_drawing_set", {{"limit", 1}});
    for (const auto& f : all.at("model"))
      if (f.value("kind", std::string()) == kind) return f.at("severity") == "warning" && !f.at("text").get<std::string>().empty();
    return false;
  }
  // The words of the sheets of a purpose's set whose name has `name` (all of them: "").
  std::string left;  // of the last words()
  std::string words(const std::string& purpose, const std::string& name) {
    DrawingSetSpec spec;
    spec.paper = "A3";
    spec.purpose = purpose;
    const auto set = drawingSet(m.document(), spec);
    EXPECT_TRUE(set) << (set ? "" : set.error());
    std::string all;
    if (set)
      for (std::size_t i = 0; i < set->sheets.size(); ++i)
        if (has(set->names[i], name))
          for (const auto& item : set->sheets[i].items) all += item.text;
    // Lane plainframe1 (10): what does not fit is not printed any more; check_drawing_set (not_on_paper) has it.
    left.clear();
    if (set)
      for (std::size_t i = 0; i < set->sheets.size(); ++i)
        if (has(set->names[i], name))
          for (const auto& w : set->sheets[i].leftOutWords) left += w;
    return all;
  }
};

// Two storeys of 7280 x 5460 (1FL 500, 2FL 3300, eaves 5900), a gable roof over the south wall, a window over a 掃き出し窓
// there, a room on each storey.
struct SiteFixSection : SiteFix {
  std::string roof, south1, south2;
  std::string southOf(const json& ids) {
    for (const auto& id : ids) {
      const Bnd_Box b = m.document().worldBounds(*m.document().find(id.get<std::string>()));
      if (b.CornerMax().Y() < 300) return id;
    }
    return {};
  }
  void SetUp() override {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3300}}}}});
    const json ring = {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}, plan = {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}};
    south1 = southOf(ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"height", 2800}, {"base", 500}}).at("ids"));
    south2 = southOf(ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"height", 2600}, {"base", 3300}}).at("ids"));
    // the 掃き出し窓 700 off the window over it: the cut through the window's middle is not at its middle
    ok("place_openings", {{"host", south1}, {"face_normal", {0, -1, 0}}, {"at", {2520, 0, 1500}}, {"sill", 0}, {"width", 1650}, {"height", 2000}});
    ok("place_openings", {{"host", south2}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 4750}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    for (const std::string& host : {south1, south2})
        ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_double"}}}});
    roof = ok("create_roof", {{"outline", plan}, {"kind", "gable"}, {"height", 5900}, {"pitch", 4}, {"eave", 600}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    ok("create_slab", {{"outline", plan}, {"top", 500}, {"thickness", 24}});
    ok("create_slab", {{"outline", plan}, {"top", 3300}, {"thickness", 24}});
    for (const double z : {500.0, 3300.0}) {
      const std::string id = ok("create_room", {{"at", {3600, 2700}}, {"base", z}, {"name", z < 1000 ? "居間" : "寝室"}}).at("id");
      ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
    }
  }
  draw::View section(bool work) {
    const auto made = kanabakariDrawings(m.document(), "A3", work);
    EXPECT_EQ(made.size(), 1u);
    return made.empty() ? draw::View{} : made[0].view;
  }
};
}  // namespace

TEST(SiteFixWords, AFinishesThicknessIsReadFromItsWords) {
  bool whole = false;
  EXPECT_DOUBLE_EQ(givenThickness("スタイロ畳 55", &whole), 55);
  EXPECT_TRUE(whole);
  EXPECT_DOUBLE_EQ(givenThickness("構造用合板 24mm"), 24);
  EXPECT_DOUBLE_EQ(givenThickness("合板12＋フローリング12"), 24);
  EXPECT_DOUBLE_EQ(givenThickness("フローリング t12"), 12);
  EXPECT_DOUBLE_EQ(givenThickness("グラスウール 16K"), 0);
  EXPECT_DOUBLE_EQ(givenThickness("根太 45×45@303"), 0);
  EXPECT_DOUBLE_EQ(givenThickness("フローリング", &whole), 0);
  EXPECT_FALSE(whole);
}

// A-2: a post over a 人通口 is found, told by the check and every set's sheets, and marked on the construction set's foundation plan.
TEST_F(SiteFix, APostOverAPassageIsToldOnEverySetAndMarkedOnTheConstructionSet) {
  const std::string id = frame();
  const json f = replaceable("generate_foundation", {{"inputs", {{"frame", id}, {"passages_auto", false}, {"passages", json::array({{{"at", {3 * M, 2.5 * M}}, {"width", 600}}})}}}});
  ASSERT_TRUE(of("column_in_passage").empty());
  double top = 0;
  for (const auto& o : m.document().objects())
    if (const auto p = o.attributes.find("foundation_plan"); p != o.attributes.end()) top = json::parse(p->second).value("top_z", 0.0);
  post(3 * M, 2.5 * M, top + 120, top + 2500);
  const auto told = of("column_in_passage");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_EQ(told[0].ids.size(), 1u);
  EXPECT_TRUE(checked("column_in_passage"));
  const std::string plan = words("construction", "基礎伏図");
  EXPECT_TRUE(has(plan, "人通口（立上りを切った所）：W600")) << plan;
  EXPECT_FALSE(has(plan, "要確認")) << plan;
  EXPECT_TRUE(has(left, "このままでは納まりません")) << left;
  const std::string submitted = words("submit", "");
  EXPECT_FALSE(has(submitted, "人通口 W600（要確認）"));
  EXPECT_TRUE(has(left, "このままでは納まりません"));  // docs/406 その 30: the words on every set, the mark on this one
}

// A-2: a bolt within 50 mm of a 人通口's edge.
TEST_F(SiteFix, ABoltAtAPassagesEdgeIsTold) {
  const std::string id = frame();
  std::vector<double> on;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "anchor_bolt") {
      const Bnd_Box b = m.document().worldBounds(o);
      if (std::abs((b.CornerMin().X() + b.CornerMax().X()) / 2 - 3 * M) < 10) on.push_back((b.CornerMin().Y() + b.CornerMax().Y()) / 2);
    }
  ASSERT_FALSE(on.empty());
  const double bolt = *std::min_element(on.begin(), on.end());
  const auto with = [&](double from) {
    json args = {{"inputs", {{"frame", id}, {"passages_auto", false}, {"passages", json::array({{{"at", {3 * M, bolt + 300 + from}}, {"width", 600}}})}}}};
    for (const auto& o : m.document().objects())
      if (o.attributes.count("foundation_plan")) args["replace"] = o.id;
    replaceable("generate_foundation", args);
  };
  with(20);
  ASSERT_EQ(of("bolt_beside_passage").size(), 1u);
  EXPECT_TRUE(has(of("bolt_beside_passage")[0].text, "20 mm"));
  EXPECT_TRUE(has(of("bolt_beside_passage")[0].todo, "mm")) << of("bolt_beside_passage")[0].todo;
  EXPECT_FALSE(has(of("bolt_beside_passage")[0].todo, "人通口をボルトから離します")) << of("bolt_beside_passage")[0].todo;  // lane houses4: how far, or which width
  EXPECT_TRUE(checked("bolt_beside_passage"));
  with(60);
  EXPECT_TRUE(of("bolt_beside_passage").empty());
}

// A-4: a floor thicker than what is between the FL and the member under it; one that goes in is not told.
TEST_F(SiteFix, AFloorThickerThanItsHeightIsTold) {
  frame();
  ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
  const std::string room = ok("create_room", {{"at", {1000, 1000}}, {"base", fl}, {"name", "和室"}}).at("id");
  ok("set_room_finish", {{"id", room}, {"floor", "畳 150"}, {"floor_base", "構造用合板 24mm"}});
  const auto told = of("floor_over_level");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_TRUE(has(told[0].text, "「和室」")) << told[0].text;
  EXPECT_TRUE(has(told[0].text, "174 mm")) << told[0].text;
  EXPECT_TRUE(checked("floor_over_level"));
  const auto rows = permitPlanChecks(m.document());  // the screen's 段階 3
  EXPECT_TRUE(std::any_of(rows.begin(), rows.end(), [](const auto& r) { return has(r.item, "納まらない所") && r.state == "要確認" && has(r.details, "「和室」"); }));
  EXPECT_TRUE(has(words("construction", "部位の構成表"), "「和室」の床"));
  EXPECT_TRUE(has(words("submit", ""), "「和室」の床（"));  // docs/406 その 30
  // A 断面詳細図 in one line (the whole words made one smaller), the 1F's note not on the 2F's plan.
  const auto notes = siteFitNotes(siteFits(m.document()), "A-A 断面詳細図");
  ASSERT_EQ(notes.size(), 1u);
  EXPECT_TRUE(has(notes[0], "床の厚さ。中身は「部位の構成表」")) << notes[0];
  EXPECT_EQ(siteFitNotes(siteFits(m.document()), "1階床伏図（1/2：X1～X7）").size(), 1u);
  EXPECT_TRUE(siteFitNotes(siteFits(m.document()), "2階床伏図").empty());
  ok("set_room_finish", {{"id", room}, {"floor", "フローリング 12"}, {"floor_base", ""}});
  EXPECT_TRUE(of("floor_over_level").empty());
}

// A-8: the outer door on the earth floor: its foot, the sill under it, the kitchen on it.
TEST_F(SiteFix, TheEntrancesDoorSillAndKitchenAreComparedWithTheEarthFloor) {
  frame();
  const std::string south = [&] {
    const json w = ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
    for (const auto& id : w.at("ids"))
      if (m.document().worldBounds(*m.document().find(id.get<std::string>())).CornerMax().Y() < 300) return id.get<std::string>();
    return std::string();
  }();
  const std::string room = ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", fl}, {"name", "LDK"}}).at("id");
  const json rect = json::array({{4 * M, 0}, {6 * M, 0}, {6 * M, 2 * M}, {4 * M, 2 * M}});
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {5 * M, 0, fl + 1000}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  EXPECT_TRUE(of("door_off_earth_floor").empty());  // no earth floor
  ok("make_earth_floor", {{"room", room}, {"outline", rect}, {"floor_offset", -180}, {"doors", false}});
  const auto door = of("door_off_earth_floor");
  ASSERT_EQ(door.size(), 1u);
  EXPECT_TRUE(has(door[0].text, "180 mm")) << door[0].text;
  EXPECT_TRUE(checked("door_off_earth_floor"));
  EXPECT_TRUE(has(words("construction", "平面詳細図"), "の土間"));
  EXPECT_TRUE(of("kitchen_on_earth_floor").empty());
  const json catalog = ok("fixture_catalog", {{"kind", "kitchen"}});
  const std::string kitchen = catalog.at("families")[0].at("products")[0].at("id");
  ok("place_fixture", {{"product", kitchen}, {"position", {5 * M, M, fl}}, {"front", {0, 1}}});
  EXPECT_EQ(of("kitchen_on_earth_floor").size(), 1u);
}

// B-3, B-4: the 矩計図 of the construction set: the wall's leader ends in the wall, the sash's on the sash, the 掃き出し窓 has
// its sash though the cut is not at its middle; what the eaves lack is named. The application's drawing as it was.
TEST_F(SiteFixSection, TheSectionsLeadersEndInWhatTheyName) {
  const draw::View v = section(true), old = section(false);
  const auto z = [&](double world) { return world - v.spec.frame.Location().Z(); };
  const auto cutLines = [&](const draw::View& view, double at) {  // the upright cut lines within the south wall at a height
    int n = 0;
    for (const draw::Item& i : view.items)
      if (i.pen == draw::Pen::Cut && i.points.size() == 2 && std::abs(i.points[0].X() - i.points[1].X()) < 0.5 &&
          std::min(i.points[0].Y(), i.points[1].Y()) < at && std::max(i.points[0].Y(), i.points[1].Y()) > at)
        ++n;
    return n;
  };
  EXPECT_GE(cutLines(v, z(1500)), 2) << "the 1F sash cut";
  EXPECT_GE(cutLines(old, z(1500)), 2) << "the application's drawing: its sash too (lane sheeteyes2)";
  int walls = 0, sashes = 0;
  for (const auto& i : v.items) walls += i.kind == draw::Item::Kind::Text && has(i.text, "外壁（");
  // Lane plainelev1: the walls and the ceilings are named in the lists beside the drawing, each from a dot on it.
  for (const auto& i : v.items) {
    if (i.kind != draw::Item::Kind::Fill || i.pen != draw::Pen::Text || i.points.size() != 8) continue;
    double at = 0;
    for (const auto& p : i.points) at += p.Y() / 8;
    double face = 1e300;  // the outermost dots are the walls'
    for (const auto& j : v.items)
      if (j.kind == draw::Item::Kind::Fill && j.pen == draw::Pen::Text && j.points.size() == 8) face = std::min(face, j.points.front().X());
    if (std::abs(i.points.front().X() - face) < 1.0) {
      EXPECT_FALSE(at > z(500) && at < z(2500)) << " in the 掃き出し窓";
      EXPECT_FALSE(at > z(4200) && at < z(5300)) << " in the window";
    }
  }
  for (const auto& k : v.members) {
    if (has(k.text, "サッシ")) {
      ++sashes;
      bool on = false;
      for (const draw::Item& i : v.items)
        if (i.points.size() == 2 && std::abs(i.points[0].X() - k.at.X()) < 1 && std::abs(i.points[1].X() - k.at.X()) < 1 &&
            std::min(i.points[0].Y(), i.points[1].Y()) <= k.at.Y() && std::max(i.points[0].Y(), i.points[1].Y()) >= k.at.Y())
          on = true;
      EXPECT_TRUE(on) << k.text;
    }
  }
  std::string listedWords;
  for (const auto& i : v.items) listedWords += i.text + "|";
  EXPECT_EQ(walls, 2) << listedWords;
  EXPECT_EQ(sashes, 2);
  std::string notes;
  for (const auto& n : v.calculationNotes) notes += n;
  for (const char* w : {"軒天（材料は未入力）", "鼻隠しと破風", "軒樋", "水切り"}) EXPECT_TRUE(has(notes, w)) << w;
}

// docs/406 その 30: what no sheet of a set is the place of is still said (on its 仕様表).
TEST(SiteFixWords, WhatNoSheetSaysIsLeftForTheSpecification) {
  SiteFit door, floor;
  door.kind = "kitchen_on_earth_floor", door.text = "台所が土間の上";
  floor.kind = "floor_over_level", floor.text = "和室の床", floor.storey = 1;
  const std::vector<SiteFit> fits{door, floor};
  EXPECT_EQ(siteFitNotesLeft(fits, {"1FL 平面詳細図", "矩計図"}).size(), 0u);
  const auto left = siteFitNotesLeft(fits, {"1FL 平面図", "2階床伏図", "A-A 断面詳細図"});  // (the last one only names the 部位の構成表)
  ASSERT_EQ(left.size(), 2u);
  EXPECT_TRUE(has(left[0] + left[1], "和室の床") && has(left[0] + left[1], "台所が土間の上"));
  EXPECT_TRUE(siteFitSheet("1階床伏図"));
  EXPECT_FALSE(siteFitSheet("南立面図"));
}

// B-3: 「C1 天井」 under its ceiling, over a grid line if it must, and not through the beam over it.
TEST(SiteFixWords, ACeilingsLeaderDoesNotGoThroughTheBeamOverIt) {
  const auto below = [](bool forWork) {
    draw::View v;
    v.spec.kind = draw::ViewKind::Section;
    v.spec.forWork = forWork;
    const auto line = [&](draw::Pen pen, double x0, double y0, double x1, double y1) {
      draw::Item i;
      i.pen = pen;
      i.kind = draw::Item::Kind::Line;
      i.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1)};
      v.items.push_back(i);
    };
    line(draw::Pen::Cut, -3000, 0, 3000, 0);  // the ceiling
    for (const double y : {60.0, 140.0, 220.0, 300.0}) line(draw::Pen::Visible, -3000, y, 3000, y);  // the beam over it
    for (int k = -14; k <= 14; ++k) line(draw::Pen::Grid, k * 200.0 + 100, -1500, k * 200.0 + 100, 1500);
    v.members.push_back({gp_Pnt2d(0, 0), "C1 天井"});
    draw::SheetSpec sheet;
    sheet.scale = 30;
    sheet.paper = "A2";
    const auto laid = draw::layoutSheetWithTables(v, {}, sheet);
    EXPECT_TRUE(laid);
    double ceiling = 0, words = 0;
    for (const draw::Item& i : laid->items) {
      if (i.pen == draw::Pen::Cut && i.points.size() == 2) ceiling = i.points[0].Y();
      if (i.text == "C1 天井") words = i.points[0].Y();
    }
    return words < ceiling;
  };
  EXPECT_TRUE(below(true));
  EXPECT_FALSE(below(false)) << "the application's drawing as before";
}

// A-3: the roof's insulation is drawn as far as the outer wall, not to the eaves' edge, and said not to go in.
TEST_F(SiteFixSection, TheRoofsInsulationStopsAtTheOuterWall) {
  ok("set_insulation", {{"ids", json::array({roof})}, {"material", "高性能グラスウール 14K"}, {"thickness_mm", 180}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "確認用"}});
  const auto outside = [&](const draw::View& v) {  // lines over the eaves (the outside is on the left), well past the wall
    double wall = 1e300;
    for (const auto& k : v.members)
      if (has(k.text, "外壁")) wall = std::min(wall, k.at.X());
    int n = 0;
    for (const draw::Item& i : v.items)
      if (i.points.size() >= 2 && std::all_of(i.points.begin(), i.points.end(), [&](const gp_Pnt2d& p) {
            return p.X() < wall - 150 && p.Y() > 5400 - v.spec.frame.Location().Z();
          }))
        ++n;
    return n;
  };
  const draw::View v = section(true), old = section(false);
  EXPECT_LT(outside(v), outside(old));
  std::string notes;
  for (const auto& n : v.calculationNotes) notes += n;
  EXPECT_TRUE(has(notes, "充填断熱")) << notes;
}

// B-5: an outer wall with a 通気層 and no 防水紙 layer says where it is given, or that it is not.
TEST_F(SiteFixSection, TheBuildUpTableSaysWhereTheWaterproofSheetIs) {
  EXPECT_TRUE(has(waterproofSheetNote(m.document()), "防水紙：未入力"));
  ok("set_structural_specs", {{"wall_base", "透湿防水シート・通気胴縁 18"}, {"source", "確認用"}});
  EXPECT_TRUE(has(waterproofSheetNote(m.document()), "「透湿防水シート・通気胴縁 18」"));
  EXPECT_TRUE(has(words("construction", "部位の構成表"), "透湿防水シート・通気胴縁 18"));
}

// B-7: the posts of the storey below are not seen standing in an opening of the storey above; one that stands in it is.
TEST_F(SiteFixSection, ThePostsOfTheStoreyBelowAreNotInAnOpening) {
  const auto count = [&] {
    draw::ViewSpec plan = draw::planView(3300 + 1100);
    plan.depth = 1500;
    plan.wallsBelow = 3300;
    plan.excludeTags = planExcludedTags();
    std::size_t n = 0;
    for (const PlanDetailSheet& s : planDetailSheets(m.document(), plan, "2FL 平面詳細図", 50, "A3")) n += s.view.items.size();
    return n;
  };
  const std::size_t before = count();
  post(1820, 0, 500, 3290);
  EXPECT_EQ(count(), before);
  post(1820, 0, 3300, 5800);
  EXPECT_GT(count(), before);
}

// Lane drawreview5: a floor slab with no build-up is in the 部位の構成表 by its thickness and places, without a symbol.
TEST_F(SiteFixSection, AFloorWithoutABuildUpIsInTheTableByItsThickness) {
  const auto table = buildUpTable(m.document());
  int rows = 0;
  for (const auto& r : table.rows) {
    if (r[1] != "床の構造") continue;
    ++rows;
    EXPECT_EQ(r[0], "―");
    EXPECT_TRUE(has(r[2], "構成 未入力") && has(r[2], "厚さ 24")) << r[2];
    EXPECT_EQ(r[3], "24");
    EXPECT_TRUE(has(r[5], "1FL") && has(r[5], "2FL")) << r[5];
  }
  EXPECT_EQ(rows, 1);
}

// Lane drawreview5: the 耐力壁仕様一覧 says whether the outer walls' 構造用合板 is counted.
TEST_F(SiteFixSection, TheBearingWallListSaysWhetherTheOuterPlywoodIsCounted) {
  const auto notes = [&](const char* spec) {
    const json wall = {{"id", "a"}, {"floor", "1"}, {"direction", "X"}, {"spec", spec}, {"start", {0, 0}}, {"end", {1820, 0}},
                       {"height_mm", 2700}, {"verified", true}};
    const json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 40}, {"weight_kn", 60}, {"wind_x_m2", 20}, {"wind_y_m2", 20}, {"walls_complete", true}};
    const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                               {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", json::array({floor})}, {"walls", json::array({wall})}}.dump());
    EXPECT_TRUE(set) << (set.message());
    std::string out;
    for (const auto& n : scheduleTable(m.document(), 12).notes) out += n + "\n";
    return out;
  };
  EXPECT_TRUE(has(notes("brace_45x90"), "外壁の構成にある 構造用合板 9 mm は、耐力壁・準耐力壁等に数えていません")) << notes("brace_45x90");
  EXPECT_TRUE(has(notes("plywood_n50_150"), "合板を数えたのは壁記号 A の壁だけです")) << notes("plywood_n50_150");
}
