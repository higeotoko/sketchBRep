// Lane sashshape2 (docs/lanes/sashshape2.md): 両開き・親子・片引き・折れ戸・内開き・欄間付き as their real parts: the one section the 3D,
// the detail drawings and the 建具の姿図 take, at any size, wall and glass.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include <BRepCheck_Analyzer.hxx>
#include <BRepTools.hxx>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/SashSolids.h"
#include "sbr/doc/Schedules.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/StraightMesh.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Kind {
  SashWay way;
  SashSet set;
  bool inward;
};
const std::vector<Kind>& kinds() {
  static const std::vector<Kind> all = [] {
    std::vector<Kind> k{{SashWay::Sliding, SashSet::Usual, false}, {SashWay::Sliding, SashSet::Halves, false}};
    for (const SashWay way : {SashWay::Casement, SashWay::GlassDoor, SashWay::EntranceDoor})
      for (const SashSet set : {SashSet::Usual, SashSet::Pair, SashSet::Folding})
        for (const bool in : {false, true})
          if (way != SashWay::EntranceDoor || set != SashSet::Folding) k.push_back({way, set, in});
    return k;
  }();
  return all;
}
// The asks of one kind: small and large, at a floor and over it, with and without a light over it, thin and thick glass, either hand.
std::vector<SashSolidsAsk> asks(const Kind& k) {
  std::vector<SashSolidsAsk> out;
  int n = 0;
  for (const double W : {740.0, 1235.0, 1690.0, 2600.0})
    for (const double H : {770.0, 1170.0, 2030.0, 2330.0})
      for (const double light : {0.0, 180.0, 450.0}) {
        SashSolidsAsk a;
        a.sash.way = k.way, a.sash.set = k.set, a.sash.inward = k.inward;
        a.sash.W = W, a.sash.H = H, a.sash.transom = light, a.sash.toFloor = H > 1900;
        a.sash.active = static_cast<SashSide>(n % (k.set == SashSet::Folding ? 3 : 2));
        if (k.set == SashSet::Folding) a.sash.folds = sashFolds(W, a.sash.active == SashSide::Middle);
        if (k.set == SashSet::Pair && n % 3) a.sash.meet = a.sash.active == SashSide::Low ? W - 320 : 320;
        if (n % 4 == 1) a.sash.panes = {3, 3, 3}, a.sash.gaps = {7, 7};
        if (n % 4 == 3) a.sash.panes = {6.8, 3}, a.sash.gaps = {12};
        a.trimInto = 60, a.hingeLeft = n % 2;
        ++n;
        if (sashFits(a.sash)) out.push_back(a);
      }
  return out;
}
std::string named(const SashSolidsAsk& a) {
  return "way " + std::to_string(static_cast<int>(a.sash.way)) + " set " + std::to_string(static_cast<int>(a.sash.set)) + (a.sash.inward ? " in " : " out ") + std::to_string(a.sash.W) + " x " +
         std::to_string(a.sash.H) + " light " + std::to_string(a.sash.transom) + " active " + std::to_string(static_cast<int>(a.sash.active));
}
bool inside(const std::vector<gp_Pnt2d>& l, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = l.size() - 1; i < l.size(); j = i++)
    if ((l[i].Y() > y) != (l[j].Y() > y) && x < (l[j].X() - l[i].X()) * (y - l[i].Y()) / (l[j].Y() - l[i].Y()) + l[i].X()) in = !in;
  return in;
}
bool solid(const SashProfile& p, double x, double y) {
  return inside(p.outline, x, y) && std::none_of(p.holes.begin(), p.holes.end(), [&](const auto& h) { return inside(h, x, y); });
}
// The area two parts of a section have in common (their sides are all square to the axes).
double common(const SashProfile& p, const SashProfile& q) {
  std::vector<double> as, ds;
  const auto take = [&](const std::vector<gp_Pnt2d>& l) {
    for (const gp_Pnt2d& v : l) as.push_back(v.X()), ds.push_back(v.Y());
  };
  for (const auto* s : {&p, &q}) {
    take(s->outline);
    for (const auto& h : s->holes) take(h);
  }
  std::sort(as.begin(), as.end()), std::sort(ds.begin(), ds.end());
  double area = 0;
  for (std::size_t i = 0; i + 1 < as.size(); ++i)
    for (std::size_t j = 0; j + 1 < ds.size(); ++j) {
      const double wide = as[i + 1] - as[i], deep = ds[j + 1] - ds[j];
      if (wide < 1e-6 || deep < 1e-6) continue;
      const double a = as[i] + wide / 2, d = ds[j] + deep / 2;
      if (solid(p, a, d) && solid(q, a, d)) area += wide * deep;
    }
  return area;
}
struct Box {
  double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
  void add(const TopoDS_Shape& s) {
    const Bnd_Box b = geom::exactBounds(s);
    x0 = std::min(x0, b.CornerMin().X()), x1 = std::max(x1, b.CornerMax().X());
    y0 = std::min(y0, b.CornerMin().Y()), y1 = std::max(y1, b.CornerMax().Y());
    z0 = std::min(z0, b.CornerMin().Z()), z1 = std::max(z1, b.CornerMax().Z());
  }
};

struct SashShape2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string south;
  std::vector<std::string> walls;
  void clear() { ok("delete", {{"ids", walls}}); }
  void SetUp() override {
#ifdef _WIN32
    _putenv_s("SBR_SASH_SECTIONS_DIR", "none");
#else
    setenv("SBR_SASH_SECTIONS_DIR", "none", 1);
#endif
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // A south wall with one opening; `room`: cut from the room's face.
  void wall(double thick, double width, double height, double sill, bool room) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json w = ok("create_wall", {{"points", json::array({{0, 0}, {0, 5460}, {7280, 5460}, {7280, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"thickness", thick}, {"base", 0}, {"height", 2900}});
    walls = w.at("ids").get<std::vector<std::string>>(), south = walls[3];
    Box b;
    b.add(m.document().worldShape(*m.document().find(south)));
    ok("place_openings", {{"host", south}, {"face_normal", {0, room ? 1 : -1, 0}}, {"at", {3640, room ? b.y1 : b.y0, sill + height / 2}}, {"width", width}, {"height", height}, {"sill", sill}});
  }
  void fit(const json& fitting) { ok("set_opening_fittings", {{"host", south}, {"fitting", fitting}}); }
  OpeningRow row() {
    for (const OpeningRow& r : openingSchedule(m.document()).rows)
      if (r.host == south) return r;
    return {};
  }
};
}  // namespace

// No part of a section stands in another, nor out of the frame's outline: whatever the size, the glass, the hand.
TEST_F(SashShape2, NoPartStandsInAnother) {
  for (const Kind& k : kinds()) {
    const auto all = asks(k);
    EXPECT_GT(all.size(), 10u);
    for (const SashSolidsAsk& a : all) {
      SCOPED_TRACE(named(a));
      std::vector<SashSection> sections{sashSection(a.sash, true), sashSection(a.sash, false)};
      if (a.sash.transom > 0) sections.push_back(sashLightSection(a.sash));
      for (const SashSection& s : sections) {
        EXPECT_FALSE(s.maker);
        for (std::size_t i = 0; i < s.profiles.size(); ++i) {
          const SashProfile& p = s.profiles[i];
          for (const gp_Pnt2d& v : p.outline) {
            EXPECT_GE(v.X(), p.leaf < 0 ? -80.0 : a.sash.toFloor ? -25.0 : -0.01); EXPECT_LE(v.X(), s.span + (p.leaf < 0 ? 40.0 : 0.01));
            EXPECT_GE(v.Y(), -0.01); EXPECT_LE(v.Y(), s.depth + 0.01);
          }
          for (std::size_t j = i + 1; j < s.profiles.size(); ++j)  // (a bead clips over its rail's edge, a seal is pressed by the stop's lip)
            EXPECT_LT(common(p, s.profiles[j]), p.leaf >= 0 && p.leaf == s.profiles[j].leaf && s.profiles[j].role == SashRole::Bead ? 7.0 : 0.6) << (s.upright ? "upright " : "level ") << i << " " << j << " roles " << static_cast<int>(p.role) << " " << static_cast<int>(s.profiles[j].role) << " leaves " << p.leaf
                                                      << " " << s.profiles[j].leaf;
        }
      }
    }
    if (HasFailure()) break;
  }
}

TEST_F(SashShape2, EveryKindIsWholeSolidsInEveryForm) {
  for (const Kind& k : kinds()) {
    const auto all = asks(k);
    for (std::size_t n = &k - kinds().data(); n < all.size(); n += 17) {  // (each kind from another size)
      SashSolidsAsk a = all[n];
      SCOPED_TRACE(named(a));
      for (const SashForm form : {SashForm::Whole, SashForm::Outer, SashForm::Plain, SashForm::Exchange, SashForm::Small, SashForm::Middle}) {
        a.form = form;
        const auto pieces = sashSolids(a);
        ASSERT_FALSE(pieces->empty());
        for (const SashPiece& p : *pieces) {
          EXPECT_TRUE(BRepCheck_Analyzer(p.shape).IsValid());
          EXPECT_GT(geom::volume(p.shape), 0);
          if (form == SashForm::Outer) {
            geom::meshStraight(p.shape, 0.5, 0.5);
            EXPECT_TRUE(BRepTools::Triangulation(p.shape, 0.5)) << "the screen's quick triangles take it";
          }
        }
      }
    }
  }
}

// The front drawn in the 建具表 is the solids' own: the same leaves in the same places.
TEST_F(SashShape2, TheFrontIsTheSolids) {
  for (const Kind& k : kinds())
    for (const SashSolidsAsk& a : asks(k)) {
      SCOPED_TRACE(named(a));
      std::map<int, Box> leaves, panes;
      for (const SashPiece& p : *sashSolids(a)) {
        if (p.fitment != SashFitment::None) continue;
        if (p.role == SashRole::Leaf || p.role == SashRole::Bead) leaves[p.leaf].add(p.shape);
        if (p.role == SashRole::Glass) panes[p.leaf].add(p.shape);
      }
      const SashFront room = sashFront(a, true), out = sashFront(a, false);
      ASSERT_EQ(room.parts.size(), leaves.size());
      ASSERT_EQ(out.parts.size(), leaves.size());
      EXPECT_EQ(room.bar.has_value(), a.sash.transom > 0);
      for (const auto& p : room.parts) {
        ASSERT_TRUE(leaves.count(p.leaf));
        const Box& b = leaves[p.leaf];
        EXPECT_NEAR(p.z0, b.z0, 0.1); EXPECT_NEAR(p.z1, b.z1, 0.1);
        if (a.sash.way != SashWay::Sliding || p.leaf == 1) { EXPECT_NEAR(p.x0, b.x0, 0.1); EXPECT_NEAR(p.x1, b.x1, 0.1); }
        EXPECT_EQ(p.pane(), panes.count(p.leaf) == 1);
        if (p.pane()) { EXPECT_NEAR(p.gx0, panes[p.leaf].x0, 0.1); EXPECT_NEAR(p.gz1, panes[p.leaf].z1, 0.1); }
        for (const auto& q : out.parts)
          if (q.leaf == p.leaf && a.sash.way != SashWay::Sliding) EXPECT_NEAR(q.x0, a.sash.W - p.x1, 0.1);
      }
    }
}

// A leaf that opens into the room passes the 額縁, one that opens out the frame's nose.
TEST_F(SashShape2, TheLeavesCanOpen) {
  for (const Kind& k : kinds()) {
    if (k.way == SashWay::Sliding) continue;
    for (const SashSolidsAsk& a : asks(k)) {
      SCOPED_TRACE(named(a));
      const SashSection level = sashSection(a.sash, false), up = sashSection(a.sash, true);
      const auto leaves = sashLeaves(a.sash);
      const auto bar = sashBar(a.sash);
      for (const SashSection* s : {&level, &up})
        for (const SashProfile& p : s->profiles) {
          if (p.leaf != 0 || p.role != SashRole::Leaf) continue;  // (not a 折れ戸's pins, which run in the frame)
          for (const SashProfile& f : s->profiles) {
            if (f.leaf >= 0 || f.role != SashRole::Frame) continue;
            // Nothing of the frame on the side it opens to, over the leaf's own width.
            double leaf0 = 1e9, leaf1 = -1e9, d0 = 1e9, d1 = -1e9;
            for (const gp_Pnt2d& v : p.outline) leaf0 = std::min(leaf0, v.X()), leaf1 = std::max(leaf1, v.X()), d0 = std::min(d0, v.Y()), d1 = std::max(d1, v.Y());
            for (std::size_t i = 0; i < f.outline.size(); ++i) {
              const gp_Pnt2d &v = f.outline[i], &w = f.outline[(i + 1) % f.outline.size()];
              const double x = (v.X() + w.X()) / 2, d = (v.Y() + w.Y()) / 2;
              if (x > leaf0 + 0.5 && x < leaf1 - 0.5) EXPECT_TRUE(a.sash.inward ? d > d1 - 0.5 : d < d0 + 0.5) << "at " << x << ", " << d;
            }
          }
        }
      if (a.sash.inward) {
        EXPECT_GT(leaves.front().lo, level.insetLow); EXPECT_LT(leaves.back().hi, level.span - level.insetHigh);
        if (bar) EXPECT_LT(bar->low, a.sash.H);
      }
      for (std::size_t n = 1; n < leaves.size(); ++n) EXPECT_GT(leaves[n].lo, leaves[n - 1].hi);
    }
  }
}

// Which side is which, for an opening cut from outside and from the room: as the plan's symbol says it.
TEST_F(SashShape2, TheHandsAreThePlans) {
  for (const bool room : {false, true}) {
    wall(150, 1690, 2000, 0, room);
    for (const char* hinge : {"left", "right"})
      for (const char* swing : {"in", "out"}) {
        SCOPED_TRACE(std::string(hinge) + swing + (room ? " cut from the room" : " cut from outside"));
        fit({{"type", "swing_unequal"}, {"hinge", hinge}, {"swing", swing}, {"child", 400}});
        const auto asked = draw::openingSash(m.document(), south, row().openingId);
        ASSERT_TRUE(asked);
        EXPECT_EQ(asked.ask->sash.inward, (std::string(swing) == "out") == room);
        // In the plan the parent's arc is the larger: it is hung at the end the plan has it.
        double reach = 0, at = 0;
        for (const TopoDS_Edge& e : draw::openingSymbols(m.document(), {1000.0})) {
          Box b;
          b.add(e);
          const double away = std::max(b.y1 - b.y0, 0.0);
          if (b.x1 - b.x0 < 1 && away > reach) reach = away, at = b.x0;  // the leaf drawn open, at its hinge
        }
        ASSERT_GT(reach, 1000);
        const bool plan = at > 3640;                                          // hung at the east jamb
        const bool low = asked.ask->sash.active == SashSide::Low;              // the parent stands at the room's left: the east, looking south
        EXPECT_EQ(plan, low);
      }
    for (const char* slide : {"left", "right"}) {
      fit({{"type", "sliding_single"}, {"slide", slide}});
      Box handles;
      for (const auto& s : draw::fittingSolids(m.document()))
        if (s.host == south && s.part == "handle") handles.add(s.shape);
      Box drawn;
      for (const TopoDS_Edge& e : draw::openingSymbols(m.document(), {1000.0})) drawn.add(e);
      // It goes the way it is said to from the face it was cut from: its pull is at the other end.
      const bool toEast = (std::string(slide) == "right") != room;
      EXPECT_EQ((handles.x0 + handles.x1) / 2 < 3640, toEast) << slide << room;
      EXPECT_LT(drawn.x0, 3640 - 800); EXPECT_GT(drawn.x1, 3640 + 800);
    }
    clear();
  }
}

// In walls of any thickness: the sash is within its opening, its parts are the section's and not the plain boxes.
TEST_F(SashShape2, InAnyWallTheSashStandsInItsOpening) {
  const std::vector<json> fittings = {{{"type", "swing_double"}, {"swing", "out"}}, {{"type", "swing_double"}, {"swing", "in"}, {"transom", 400}}, {{"type", "swing_unequal"}, {"swing", "out"}, {"child", 350}},
                                      {{"type", "folding"}, {"swing", "out"}}, {{"type", "folding"}, {"fold", "both"}, {"swing", "in"}}, {{"type", "sliding_single"}}, {{"type", "sliding_double"}, {"transom", 350}},
                                      {{"type", "swing_single"}, {"swing", "in"}, {"transom", 300}}};
  for (const double thick : {120.0, 165.0, 240.0}) {
    wall(thick, 1640, 2300, 0, false);
    Box w;
    w.add(m.document().worldShape(*m.document().find(south)));
    for (const json& f : fittings) {
      SCOPED_TRACE(f.dump() + " in " + std::to_string(thick));
      fit(f);
      ASSERT_TRUE(draw::openingSash(m.document(), south, row().openingId));
      Box b, trim;
      int panes = 0;
      for (const auto& s : draw::fittingSolids(m.document(), nullptr, draw::FittingUse::Drawing)) {
        if (s.host != south) continue;
        (s.part == "trim" ? trim : b).add(s.shape);
        panes += s.part == "glass";
      }
      EXPECT_GE(b.x0, 3640 - 820 - 0.1); EXPECT_LE(b.x1, 3640 + 820 + 0.1);
      EXPECT_LE(b.z1, 2300.1); EXPECT_GE(b.z0, -60.0);
      EXPECT_LT(b.y1, w.y1) << "clear of the room's face";
      if (f.contains("transom")) EXPECT_GE(panes, 1);
      const auto front = joineryFront(m.document(), row(), 50);
      EXPECT_GT(front.size(), 8u);
      for (const auto& i : front)
        for (const auto& q : i.points) { EXPECT_GE(q.X(), -0.1); EXPECT_LE(q.X(), 1640.1); EXPECT_GE(q.Y(), -0.1); EXPECT_LE(q.Y(), 2300.1); }
    }
    clear();
  }
}

// Each has its own 部分詳細図, which names what it has.
TEST_F(SashShape2, EachHasItsDetail) {
  wall(150, 1690, 2300, 0, false);
  const std::vector<std::tuple<json, std::string, std::vector<std::string>>> all = {
      {{{"type", "swing_double"}, {"swing", "out"}}, "両開きの玄関ドア", {"定規縁（先に開く扉に付く）", "召合せの水密材", "丁番", "錠（ケースと、相手の扉に入るデッドボルト）"}},
      {{{"type", "swing_unequal"}, {"swing", "in"}, {"child", 400}}, "親子の玄関ドア（内開き）", {"定規縁（先に開く扉に付く）", "丁番"}},
      {{{"type", "folding"}, {"swing", "out"}}, "折れ戸", {"扉と扉の丁番", "引手"}},
      {{{"type", "folding"}, {"fold", "both"}, {"swing", "out"}, {"transom", 300}}, "折れ戸・欄間付き", {"扉と扉の丁番", "召合せの水密材", "無目（欄間と扉の間の横枠）"}},
      {{{"type", "sliding_single"}}, "片引きの掃き出し窓", {"の障子が動き、もう片方は FIX）"}},
      {{{"type", "sliding_double"}, {"transom", 400}}, "引違いの掃き出し窓・欄間付き", {"無目（欄間と障子の間の横枠）", "欄間のガラス（FIX）"}}};
  for (const auto& [fitting, name, words] : all) {
    SCOPED_TRACE(name);
    fit(fitting);
    bool found = false;
    for (const PartialDetail& d : partialDetails(m.document())) {
      if (d.name.find("窓まわり") == std::string::npos) continue;
      found = true;
      std::string said = d.name + "\n";
      for (const auto& i : d.view.items)
        if (i.kind == draw::Item::Kind::Text) said += i.text + "\n";
      EXPECT_NE(said.find("この断面で作る" + name + "（呼び寸法）"), std::string::npos) << said;
      for (const std::string& w : words) EXPECT_NE(said.find(w), std::string::npos) << w << "\n" << said;
    }
    EXPECT_TRUE(found);
  }
}

// The drawing is of the leaf the model has, whatever the room is called.
TEST_F(SashShape2, TheDetailIsOfTheModelsDoor) {
  wall(150, 870, 2030, 0, false);
  ok("create_room", {{"at", {3640, 2730}}, {"base", 0}, {"name", "台所"}});
  for (const bool glass : {false, true}) {
    json f = {{"type", "swing_single"}, {"swing", "out"}};
    if (glass) f["type_name"] = "ガラスのドア";
    fit(f);
    const auto stood = draw::openingSash(m.document(), south, row().openingId);
    ASSERT_TRUE(stood);
    EXPECT_EQ(stood.ask->sash.way, glass ? SashWay::GlassDoor : SashWay::EntranceDoor);
    std::string said;
    for (const PartialDetail& d : partialDetails(m.document()))
      if (d.name.find("窓まわり") != std::string::npos)
        for (const auto& i : d.view.items)
          if (i.kind == draw::Item::Kind::Text) said += i.text + "\n";
    EXPECT_NE(said.find(glass ? "この断面で作る勝手口のドア" : "この断面で作る外部のドア"), std::string::npos) << said;
    EXPECT_EQ(said.find("扉の芯（断熱材）") == std::string::npos, glass) << said;
  }
}

// Where there is no room for the leaves asked for the opening keeps its plain fitting.
TEST_F(SashShape2, TooSmallIsLeftAsItWas) {
  wall(150, 400, 700, 900, false);
  fit({{"type", "folding"}, {"fold", "both"}});
  EXPECT_FALSE(draw::openingSash(m.document(), south, row().openingId));
  EXPECT_FALSE(draw::fittingSolids(m.document()).empty());
  EXPECT_FALSE(joineryFront(m.document(), row(), 50).empty());
}
