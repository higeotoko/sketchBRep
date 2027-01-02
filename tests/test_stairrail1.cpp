// Lane stairrail1 (docs/lanes/stairrail1.md): side boards inside the stair's width with the clear width read less them, newels and
// balusters where there is no wall, and the details, the check and the notes all of the stair's own one shape.
#include <BRepAdaptor_Surface.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Cylinder.hxx>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <string>

#include <TopExp_Explorer.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/StairWork.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/Stair.h"

using namespace sbr;
using nlohmann::json;
using geom::StairSpec;

namespace {
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
StairSpec straight() {  // 14 treads of 210, up along +x; its left is +y
  StairSpec s;
  s.path = {gp_Pnt(0, 0, 0), gp_Pnt(2940, 0, 0)};
  s.rise = 2900;
  s.risers = 15;
  s.width = 780;
  return s;
}
double check(const geom::StairShape& s, const std::string& item, std::string* state = nullptr) {
  for (const auto& c : s.checks)
    if (c.item == item) {
      if (state) *state = c.state;
      return c.value;
    }
  return -1;
}
// Nothing of the stair is in another part of it.
double shared(const TopoDS_Shape& all) {
  std::vector<TopoDS_Shape> solids;
  for (TopExp_Explorer e(all, TopAbs_SOLID); e.More(); e.Next()) solids.push_back(e.Current());
  double most = 0;
  for (std::size_t i = 0; i < solids.size(); ++i)
    for (std::size_t k = i + 1; k < solids.size(); ++k) {
      if (geom::exactBounds(solids[i]).IsOut(geom::exactBounds(solids[k]))) continue;
      const auto both = geom::booleanCombine(geom::BooleanOp::Intersect, {solids[i], solids[k]});
      if (both) most = std::max(most, geom::volume(both.value()));
    }
  return most;
}

struct StairRail1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // Two storeys, the stair up +y beside a wall on its right (x = 800 to its face); on its left no wall but on the second floor.
  std::string house() {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
    ok("create_wall", {{"points", {{865, -500}, {865, 4000}}}, {"thickness", 130}, {"height", 5400}});
    ok("create_wall", {{"points", {{-65, -500}, {-65, 4000}}}, {"thickness", 130}, {"height", 2500}, {"base", 2900}});
    return ok("create_stair", {{"path", {{400, 0}, {400, 2940}}}, {"width", 780}, {"rise", 2900}, {"risers", 15}, {"handrail", "both"}}).at("id").get<std::string>();
  }
  std::vector<std::string> loose() {
    std::vector<std::string> out;
    for (const auto& f : doc::siteFits(m.document()))
      if (f.kind == "stair_rail_loose") out.push_back(f.text);
    return out;
  }
  std::string words(const std::string& part) {
    std::string all;
    for (const auto& d : doc::partialDetails(m.document())) {
      if (!has(d.name, part)) continue;
      for (const auto& i : d.view.items)
        if (i.kind == draw::Item::Kind::Text) all += i.text + "\n";
      for (const auto& x : d.view.dimensions) all += x.text + "\n";
      for (const auto& r : d.table.rows)
        for (const auto& c : r) all += c + "\n";
    }
    return all;
  }
};
}  // namespace

// The board inside takes nothing outside the width; the treads end at it; the clear width is what is left (令第23条第1項).
TEST(StairRail1Shape, SideBoardsInsideTheWidthAreTakenOffTheClearWidth) {
  StairSpec s = straight();
  for (const char* style : {"block", "boards"}) {
    s.style = style;
    s.stringer = "both", s.stringerThickness = 30, s.stringerInside = "none";
    const auto outside = geom::makeStair(s);
    ASSERT_TRUE(outside) << outside.error();
    EXPECT_NEAR(geom::exactBounds(outside->solid).CornerMax().Y(), 420, 1e-3);
    EXPECT_NEAR(outside->clearWidth, 780, 1e-9);
    s.stringerInside = "left";
    const auto one = geom::makeStair(s);
    ASSERT_TRUE(one) << one.error();
    EXPECT_NEAR(geom::exactBounds(one->solid).CornerMax().Y(), 390, 1e-3);
    EXPECT_NEAR(geom::exactBounds(one->solid).CornerMin().Y(), -420, 1e-3);
    std::string state;
    EXPECT_NEAR(check(*one, "width", &state), 750, 1e-9);
    EXPECT_EQ(state, "ok");
    EXPECT_NEAR(one->stringerVolume, outside->stringerVolume, 1.0);
    EXPECT_LT(shared(one->solid), 1.0) << style;
    s.stringerInside = "both";
    const auto both = geom::makeStair(s);
    ASSERT_TRUE(both) << both.error();
    EXPECT_NEAR(check(*both, "width", &state), 720, 1e-9);
    EXPECT_EQ(state, "ng");
    EXPECT_EQ(both->treads.front().outline.size(), 4u);  // the stair's plan stays as wide as it is
  }
  s.stringer = "none";
  EXPECT_NEAR(geom::makeStair(s)->clearWidth, 780, 1e-9) << "no board, nothing taken";
  s.stringerInside = "middle";
  EXPECT_FALSE(geom::makeStair(s));
}

// Newels at the foot and the top, one baluster to a tread between, up into the rail; nothing in another part.
TEST(StairRail1Shape, NewelsAndBalustersStandUnderTheRail) {
  StairSpec s = straight();
  s.style = "boards";
  s.handrail = "left", s.balusters = "left", s.newelSize = 90;
  for (const std::string board : {"none", "side", "inside", "cut"}) {
    s.stringer = board == "none" ? "none" : "both";
    s.stringerStyle = board == "cut" ? "cut" : "side";
    s.stringerInside = board == "inside" ? "both" : "none";
    s.stringerThickness = 30;
    const auto made = geom::makeStair(s);
    ASSERT_TRUE(made) << board << made.error();
    EXPECT_EQ(made->newels, 2) << board;
    int small = 0;
    for (const auto& p : made->posts) {
      EXPECT_TRUE(p.left);
      EXPECT_NEAR(p.at.Y(), 390 - made->railInset[0], 1e-6) << "in the rail's line";
      const double rail = 850 + 2900.0 / 15 + (2900.0 / 15) / 210 * p.at.X();
      if (p.kind == "foot") { EXPECT_NEAR(p.at.X(), 45, 1e-6) << "within the foot"; EXPECT_NEAR(p.at.Z(), 0, 1e-6); EXPECT_GT(p.top, rail + 17.5); }
      if (p.kind == "top") { EXPECT_NEAR(p.at.X(), 2940 - 45, 1e-6); EXPECT_LT(p.at.Z(), 2900 - 200); EXPECT_GT(p.top, rail + 17.5); }
      if (p.kind != "baluster") continue;
      ++small;
      EXPECT_EQ(p.on, board == "side" ? "board" : "tread");
      EXPECT_NEAR(p.top, rail - 10.5, 0.5) << "in the rail";
      if (p.on == "tread") EXPECT_NEAR(p.at.Z(), 2900.0 / 15 * p.tread, 1e-6);
    }
    EXPECT_GE(small, 12) << board;
    EXPECT_NEAR(made->railInset[0], board == "side" ? -15 : 55, 1e-9);
    EXPECT_NEAR(made->clearWidth, board == "inside" ? 720 : 780, 1e-6) << board << ": the posts are 100 in at the most";
    const auto b = geom::exactBounds(made->solid);
    if (board != "side") EXPECT_NEAR(b.CornerMax().Y(), 390, 1e-3) << board;
    EXPECT_GT(b.CornerMin().X(), -1e-3) << board << ": nothing before the first riser";
  }
  // A wider newel than 10 cm is taken off the width for what is over that.
  s.stringer = "none", s.newelSize = 120;
  EXPECT_NEAR(geom::makeStair(s)->clearWidth, 760, 1e-6);
  // Closer together when asked; only part of the way: the rail goes on to a wall, with no post at its top.
  s.newelSize = 90, s.balusterPitch = 100;
  const auto close = geom::makeStair(s);
  ASSERT_TRUE(close);
  EXPECT_GT(close->posts.size(), 38u);
  s.balusterPitch = 0, s.balusterTreads[0] = {0, 11};
  const auto part = geom::makeStair(s);
  ASSERT_TRUE(part);
  EXPECT_EQ(part->newels, 1);
  EXPECT_EQ(part->posts.back().tread, 11);
  // Refused: no rail there, sizes out of range, a spiral.
  s.handrail = "right";
  EXPECT_FALSE(geom::makeStair(s));
  s.handrail = "both", s.balusterPitch = 20;
  EXPECT_FALSE(geom::makeStair(s));
  s.balusterPitch = 0, s.balusterSize = 5;
  EXPECT_FALSE(geom::makeStair(s));
  s.balusterSize = 0, s.shape = "spiral";
  EXPECT_FALSE(geom::makeStair(s));
}

// Round a turn: a newel at the corner, inside and outside; the shape is valid for landings, winders and half landings.
TEST(StairRail1Shape, TurnsHaveTheirNewels) {
  for (const int turn : {1, 2, 3})
    for (const std::string side : {"left", "right"})
      for (const std::string board : {"none", "side", "inside"}) {
        StairSpec s;
        s.path = {gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 1700, 0)};  // turns left
        s.rise = 2700, s.width = 800, s.turns = {turn}, s.style = "boards", s.newelSize = 90;
        s.handrail = s.balusters = side;
        if (board != "none") s.stringer = "both", s.stringerThickness = 30, s.stringerInside = board == "inside" ? "both" : "none";
        const auto made = geom::makeStair(s);
        ASSERT_TRUE(made) << turn << side << board << made.error();
        EXPECT_EQ(made->newels, 3) << turn << side << board;
        const auto corner = std::find_if(made->posts.begin(), made->posts.end(), [](const auto& p) { return p.kind == "turn"; });
        ASSERT_TRUE(corner != made->posts.end());
        const double in = made->railInset[side == "left" ? 0 : 1];
        const gp_Pnt2d at = side == "left" ? gp_Pnt2d(1600 + in, 400 - in) : gp_Pnt2d(2400 - in, -400 + in);
        EXPECT_NEAR(corner->at.X(), at.X(), 1e-6) << turn << side << board;
        EXPECT_NEAR(corner->at.Y(), at.Y(), 1e-6) << turn << side << board;
        EXPECT_GT(std::count_if(made->posts.begin(), made->posts.end(), [](const auto& p) { return p.kind == "baluster"; }), 5);
      }
}

// The rail on the outside of a turn keeps to the two edges: its bars never cut across the winders.
TEST(StairRail1Shape, TheOutsideRailKeepsToTheEdges) {
  for (const int turn : {1, 2, 3})
    for (const bool posts : {false, true}) {
      StairSpec s;
      s.path = {gp_Pnt(390, 0, 0), gp_Pnt(390, 590, 0), gp_Pnt(2925, 590, 0)};  // one step, then right (example F)
      s.rise = 2900, s.width = 780, s.turns = {turn}, s.handrail = "both", s.newelSize = 90;
      if (posts) s.balusters = "right";
      const auto made = geom::makeStair(s);
      ASSERT_TRUE(made) << turn << posts << made.error();
      const double in = made->railInset[0];
      int bars = 0;
      for (TopExp_Explorer e(made->solid, TopAbs_FACE); e.More(); e.Next()) {
        const BRepAdaptor_Surface face(TopoDS::Face(e.Current()));
        if (face.GetType() != GeomAbs_Cylinder) continue;
        for (const double v : {face.FirstVParameter(), face.LastVParameter()}) {
          const gp_Pnt p = face.Cylinder().Location().Translated(gp_Vec(face.Cylinder().Axis().Direction()) * v);
          const double left = p.X(), back = 980 - p.Y();  // off the outside edges
          const bool inner = left > 780 - in - 60 && back > 780 - in - 60;
          if (inner) continue;
          ++bars;
          const gp_Dir way = face.Cylinder().Axis().Direction();
          const bool alongY = std::abs(way.Y()) > std::abs(way.X());
          EXPECT_NEAR(alongY ? left : back, in, 1.0) << turn << posts << ": " << p.X() << ", " << p.Y();
          EXPECT_LT(std::min(std::abs(way.X()), std::abs(way.Y())), 1e-3) << turn << posts;
        }
      }
      EXPECT_GE(bars, 4) << turn << posts;
    }
}

// Two flights that touch (example K): the inner rail of the upper one is over its own treads (it stood over the lower ones'), one
// newel at the well's end, a baluster on each tread of both.
TEST(StairRail1Shape, FlightsThatTouchHaveTheirOwnRails) {
  for (const int turn : {1, 2, 3}) {
    StairSpec s;
    s.path = {gp_Pnt(1300, 0, 0), gp_Pnt(1300, 2210, 0), gp_Pnt(520, 2210, 0), gp_Pnt(520, 0, 0)};  // up +y, then back on its left
    s.rise = 2900, s.width = 780, s.turns = {turn}, s.newelSize = 90;
    s.handrail = s.balusters = "left";
    const auto made = geom::makeStair(s);
    ASSERT_TRUE(made) << turn << " " << made.error();
    EXPECT_EQ(made->newels, 3) << turn;
    int lower = 0, upper = 0;
    for (const auto& p : made->posts) {
      if (p.kind == "turn") {
        EXPECT_NEAR(p.at.X(), 910, 1e-6) << turn;
        EXPECT_NEAR(p.at.Y(), 1820 + made->railInset[0], 1e-6) << turn;
      }
      if (p.kind != "baluster") continue;
      const bool up = p.at.Z() > 1450;
      (up ? upper : lower)++;
      EXPECT_NEAR(p.at.X(), up ? 910 - made->railInset[0] : 910 + made->railInset[0], 1e-6) << turn << " " << p.tread;
    }
    EXPECT_GT(lower, 3) << turn;
    EXPECT_GT(upper, 3) << turn;
  }
}

// The outside board of a turn goes all round it (with three winders it stopped at the corner).
TEST(StairRail1Shape, TheOutsideBoardGoesAllRoundTheWinders) {
  StairSpec s;
  s.path = {gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 1700, 0)};
  s.rise = 2700, s.width = 800, s.style = "boards";
  for (const int turn : {1, 2, 3, 4, 5, 6}) {
    s.turns = {turn};
    double length = 0;
    for (const auto& p : geom::stairSide(s, false)) length += p.length;
    EXPECT_NEAR(length, 2400 + 2100, 1e-3) << turn;
  }
}

// The sides without a wall are found in the house, tread by tread, and the check says so until something holds the rail.
TEST_F(StairRail1, OnlyWhereThereIsNoWall) {
  const std::string id = house();
  json info = ok("stair_info", {{"id", id}});
  ASSERT_EQ(info.at("sides").size(), 2u);
  EXPECT_EQ(info.at("sides")[0].at("side"), "left");
  const json open = info.at("sides")[0].at("treads_without_wall");
  ASSERT_EQ(open.size(), 1u) << open;
  EXPECT_EQ(open[0][0], 1);
  const int last = open[0][1];
  EXPECT_TRUE(last > 7 && last < 14) << last;
  EXPECT_EQ(info.at("sides")[0].at("rail_not_held"), open);
  EXPECT_TRUE(info.at("sides")[1].at("treads_without_wall").empty()) << info.at("sides")[1];
  ASSERT_EQ(loose().size(), 1u);
  EXPECT_TRUE(has(loose()[0], "上がって左の 1〜" + std::to_string(last) + " 段目")) << loose()[0];
  const auto before = m.history().undoCount();
  info = ok("change_stair", {{"id", id}, {"balusters", "open"}, {"newel_size", 90}});
  EXPECT_EQ(m.history().undoCount(), before + 1);
  info = ok("stair_info", {{"id", id}});
  EXPECT_EQ(info.at("balusters"), "left");
  EXPECT_EQ(info.at("handrail"), "both");
  EXPECT_EQ(info.at("baluster_treads").at("left"), json({0, last}));
  EXPECT_EQ(info.at("newel_count"), 1);
  EXPECT_EQ(info.at("baluster_count"), last - 1);  // the newel stands on the first
  EXPECT_NEAR(info.at("clear_width").get<double>(), 780, 1e-6);
  EXPECT_TRUE(info.at("sides")[0].at("rail_not_held").empty());
  // How 令第23条第3項 was read is said once under the plan.
  const auto notes = doc::planSheetNotes(m.document(), 0);
  EXPECT_EQ(std::count_if(notes.begin(), notes.end(), [](const std::string& n) { return has(n, "有効幅 780 mm") && has(n, "親柱・手すり子も手すり等とした"); }), 1);
  EXPECT_TRUE(loose().empty());
  // Kept in the file; the other hand when mirrored.
  const std::string path = testing::TempDir() + "stairrail1.sbr";
  ASSERT_TRUE(m.save(path));
  doc::Modeler again;
  ASSERT_TRUE(again.load(path));
  std::remove(path.c_str());
  EXPECT_EQ(again.stairInfo(id)->spec.balusters, "left");
  EXPECT_EQ(again.stairInfo(id)->spec.balusterTreads[0][1], last);
  EXPECT_EQ(again.stairInfo(id)->posts.size(), m.stairInfo(id)->posts.size());
  // Balusters given alone bring the rail of their side; without a wall on neither side there is nothing to choose.
  ok("change_stair", {{"id", id}, {"handrail", "none"}, {"balusters", "none"}});
  EXPECT_EQ(ok("change_stair", {{"id", id}, {"balusters", "right"}}).at("handrail"), "right");
  EXPECT_FALSE(call("change_stair", {{"id", id}, {"handrail", "left"}}).value("ok", true));
  ok("create_wall", {{"points", {{-65, -500}, {-65, 4000}}}, {"thickness", 130}, {"height", 2900}});
  EXPECT_TRUE(has(call("change_stair", {{"id", id}, {"handrail", "both"}, {"balusters", "open"}}).dump(), "both sides"));
}

// The details are of the stair's own shape: the posts named with what they are fixed to, the open side no longer 要確認.
TEST_F(StairRail1, TheDetailsShowWhatHoldsTheRail) {
  const std::string id = house();
  EXPECT_TRUE(has(words("階段"), "手すりの支えは要確認"));
  ok("change_stair", {{"id", id}, {"balusters", "open"}, {"newel_size", 90}, {"stringer", "both"}, {"stringer_style", "cut"}, {"stringer_thickness", 30}});
  std::string w = words("階段");
  EXPECT_FALSE(has(w, "手すりの支えは要確認")) << w;
  EXPECT_TRUE(has(w, "上がり始めの親柱 90 角")) << w;
  EXPECT_TRUE(has(w, "手すり子　1 段に 1 本") && has(w, "下は踏板へほぞ差し")) << w;
  EXPECT_FALSE(has(w, "手すり子 30")) << "a size nobody gave";
  EXPECT_FALSE(has(w, "上がりきりの親柱")) << "the rail goes on to the wall there";
  ok("set_detail_inputs", {{"id", id}, {"values", {{"newel_fixing", "架空の留め方"}}}});
  ok("change_stair", {{"id", id}, {"balusters", "left"}, {"baluster_size", 32}, {"stringer_style", "side"}, {"stringer_inside", "left"}});
  w = words("階段");
  EXPECT_TRUE(has(w, "手すり子 32 角") && has(w, "架空の留め方") && has(w, "上がりきりの親柱 90 角")) << w;
  EXPECT_TRUE(has(w, "側板から先の幅 750")) << w;
  const std::string note = doc::stairWorkNote("階段", m.stairInfo(id)->spec);
  EXPECT_TRUE(has(note, "段の幅 780（側板などを引いた有効な幅 750）")) << note;
}

// One step before the turn (example F): only the newel stands on it, and the section across is cut through the newel.
TEST_F(StairRail1, OneStepBeforeTheTurnIsCutThroughItsNewel) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  ok("create_wall", {{"points", {{1045, -500}, {1045, 3000}}}, {"thickness", 130}, {"height", 5400}});
  ok("create_wall", {{"points", {{-900, -455}, {1045, -455}}}, {"thickness", 130}, {"height", 5400}});
  const std::string id = ok("create_stair", {{"path", {{0, 0}, {590, 0}, {590, 2600}}}, {"width", 780}, {"rise", 2900}, {"risers", 15}, {"turns", {3}}, {"handrail", "both"}}).at("id").get<std::string>();
  EXPECT_TRUE(has(words("階段の側板と手すり"), "手すりの支えは要確認"));
  ok("change_stair", {{"id", id}, {"balusters", "open"}, {"newel_size", 90}});
  const auto spec = m.stairInfo(id)->spec;
  const auto made = geom::makeStair(spec);
  ASSERT_TRUE(made) << made.error();
  EXPECT_FALSE(std::any_of(made->posts.begin(), made->posts.end(), [](const auto& p) { return p.kind == "baluster" && p.tread == 1; }));
  const std::string w = words("階段の側板と手すり");
  EXPECT_FALSE(has(w, "手すりの支えは要確認")) << w;
  EXPECT_TRUE(has(w, "上がり始めの親柱 90 角")) << w;
}
