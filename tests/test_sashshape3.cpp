// Lane sashshape3 (docs/lanes/sashshape3.md): 両引き・3枚引き・引込み, the shutters, a window under a sloped edge and a frame of a given depth as
// their real parts: the one section the 3D, the plan, the detail drawings and the 建具の姿図 take.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>
#include <nlohmann/json.hpp>

#include "../src/core/src/ShutterShapes.h"
#include "sbr/FittingExtras.h"
#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/SashSolids.h"
#include "sbr/doc/Schedules.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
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

struct SashShape3 : testing::Test {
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

// The asks of a set: small and large, at a floor and over it, under a light, thin and thick glass, a frame deeper than the usual, either hand.
std::vector<SashSolidsAsk> asks(SashSet set) {
  std::vector<SashSolidsAsk> out;
  int n = 0;
  for (const double W : {900.0, 1690.0, 2600.0, 3510.0})
    for (const double H : {770.0, 1170.0, 2030.0, 2330.0})
      for (const double light : {0.0, 180.0, 450.0}) {
        SashSolidsAsk a;
        a.sash.way = SashWay::Sliding, a.sash.set = set;
        a.sash.W = W, a.sash.H = H, a.sash.transom = light, a.sash.toFloor = H > 1900;
        a.sash.active = static_cast<SashSide>(n % (set == SashSet::Triple ? 3 : 2));
        if (n % 4 == 1) a.sash.panes = {3, 3, 3}, a.sash.gaps = {7, 7};
        if (n % 4 == 3) a.sash.panes = {6.8, 3}, a.sash.gaps = {12};
        if (n % 5 == 2) a.sash.depth = set == SashSet::Triple ? 170 : 130;
        a.trimInto = 60;
        ++n;
        if (sashFits(a.sash)) out.push_back(a);
      }
  return out;
}
const std::vector<SashSet> kSets{SashSet::Parting, SashSet::Triple, SashSet::Pocket};
std::string named(const SashSolidsAsk& a) {
  return "set " + std::to_string(static_cast<int>(a.sash.set)) + " " + std::to_string(a.sash.W) + " x " + std::to_string(a.sash.H) + " light " + std::to_string(a.sash.transom) + " active " +
         std::to_string(static_cast<int>(a.sash.active)) + " depth " + std::to_string(a.sash.depth);
}
std::vector<gp_Pnt> verticesOf(const TopoDS_Shape& s) {
  std::vector<gp_Pnt> out;
  for (TopExp_Explorer e(s, TopAbs_VERTEX); e.More(); e.Next()) out.push_back(BRep_Tool::Pnt(TopoDS::Vertex(e.Current())));
  return out;
}
std::size_t solidsIn(const TopoDS_Shape& s) {
  std::size_t n = 0;
  for (TopExp_Explorer e(s, TopAbs_SOLID); e.More(); e.Next()) ++n;
  return n;
}
double volumeOfBoth(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  BRepAlgoAPI_Common both(a, b);
  return both.IsDone() ? std::abs(geom::volume(both.Shape())) : 0.0;
}
std::string wordsOf(const PartialDetail& d) {
  std::string said = d.name + "\n";
  for (const auto& i : d.view.items)
    if (i.kind == draw::Item::Kind::Text) said += i.text + "\n";
  for (const auto& n : d.view.calculationNotes) said += n + "\n";
  for (const auto& r : d.table.rows)
    for (const auto& c : r) said += c + "\n";
  return said;
}
}  // namespace

TEST_F(SashShape3, NoPartOfASectionStandsInAnother) {
  for (const SashSet set : kSets) {
    const auto all = asks(set);
    EXPECT_GT(all.size(), 20u);
    for (const SashSolidsAsk& a : all) {
      SCOPED_TRACE(named(a));
      std::vector<SashSection> sections{sashSection(a.sash, true), sashSection(a.sash, false)};
      if (a.sash.transom > 0) sections.push_back(sashLightSection(a.sash));
      for (const SashSection& s : sections) {
        if (a.sash.depth > 0) EXPECT_NEAR(s.depth - 2.0, a.sash.depth, 1e-6);
        for (std::size_t i = 0; i < s.profiles.size(); ++i) {
          const SashProfile& p = s.profiles[i];
          for (const gp_Pnt2d& v : p.outline) {
            EXPECT_GE(v.X(), p.leaf < 0 ? -80.0 : a.sash.toFloor ? -25.0 : -0.01); EXPECT_LE(v.X(), s.span + (p.leaf < 0 ? 40.0 : 0.01));
            EXPECT_GE(v.Y(), -0.01); EXPECT_LE(v.Y(), s.depth + 0.01);
          }
          for (std::size_t j = i + 1; j < s.profiles.size(); ++j)
            EXPECT_LT(common(p, s.profiles[j]), p.leaf >= 0 && p.leaf == s.profiles[j].leaf && s.profiles[j].role == SashRole::Bead ? 7.0 : 0.6)
                << (s.upright ? "upright " : "level ") << i << " " << j << " roles " << static_cast<int>(p.role) << " " << static_cast<int>(s.profiles[j].role) << " leaves " << p.leaf << " " << s.profiles[j].leaf;
        }
      }
    }
    if (HasFailure()) break;
  }
}

// How many leaves, which of them slide, which is the nearer: in the section, in the solids and in the front alike; the other hand is the
// same turned over.
TEST_F(SashShape3, LeavesTracksAndHandsAgree) {
  for (const SashSet set : kSets)
    for (const SashSolidsAsk& a : asks(set)) {
      SCOPED_TRACE(named(a));
      const auto slides = sashSlides(a.sash);
      ASSERT_EQ(slides.size(), set == SashSet::Parting ? 4u : set == SashSet::Triple ? 3u : 1u);
      std::map<int, Box> leaves;
      std::set<int> pulls;
      for (const SashPiece& p : *sashSolids(a)) {
        if (p.fitment == SashFitment::Pull) pulls.insert(p.leaf);
        if (p.leaf >= 0 && p.leaf != kSashLight && p.fitment == SashFitment::None && p.role == SashRole::Leaf) leaves[p.leaf].add(p.shape);
      }
      ASSERT_EQ(leaves.size(), slides.size());
      for (const SashSlide& l : slides) {
        EXPECT_NEAR(leaves[l.leaf].x0, l.lo, 0.1); EXPECT_NEAR(leaves[l.leaf].x1, l.hi, 0.1);
        EXPECT_EQ(pulls.count(l.leaf) == 1, l.slides) << "leaf " << l.leaf;
        for (const SashSlide& o : slides)  // a higher track is nearer to the room (y grows to the outside), and clear of the lower one
          if (o.track > l.track) EXPECT_LT(leaves[o.leaf].y1, leaves[l.leaf].y0 + 0.01);
      }
      const SashFront room = sashFront(a, true), out = sashFront(a, false);
      std::size_t n = 0;
      for (const auto& p : room.parts) n += p.leaf != kSashLight;
      EXPECT_EQ(n, slides.size());
      for (std::size_t k = 0; k < n; ++k) {
        EXPECT_EQ(room.parts[k].leaf, slides[k].leaf);
        EXPECT_EQ(out.parts[n - 1 - k].leaf, slides[k].leaf);
        const auto whole = [&](const SashFront::Part& p) { return p.x1 - p.x0 > slides[k].hi - slides[k].lo - 0.1; };
        int nearest = 0, farthest = 9;
        for (const SashSlide& l : slides) nearest = std::max(nearest, l.track), farthest = std::min(farthest, l.track);
        if (slides[k].track == nearest) EXPECT_TRUE(whole(room.parts[k]));
        if (slides[k].track == farthest) EXPECT_TRUE(whole(out.parts[n - 1 - k]));
        if (nearest != farthest && slides[k].track == farthest) EXPECT_FALSE(whole(room.parts[k]));
      }
      if (set == SashSet::Parting || a.sash.active == SashSide::Middle) continue;
      SashAsk turned = a.sash;
      turned.active = a.sash.active == SashSide::Low ? SashSide::High : SashSide::Low;
      const auto other = sashSlides(turned);
      for (std::size_t k = 0; k < slides.size(); ++k) {
        EXPECT_EQ(other[slides.size() - 1 - k].leaf, slides[k].leaf);
        EXPECT_NEAR(other[slides.size() - 1 - k].lo, a.sash.W - slides[k].hi, 1e-6);
      }
    }
}

TEST_F(SashShape3, EveryFormIsWholeSolids) {
  for (const SashSet set : kSets) {
    const auto all = asks(set);
    for (std::size_t n = 0; n < all.size(); n += 7) {
      SashSolidsAsk a = all[n];
      SCOPED_TRACE(named(a));
      for (const SashForm form : {SashForm::Whole, SashForm::Outer, SashForm::Plain, SashForm::Exchange, SashForm::Small, SashForm::Middle}) {
        a.form = form;
        const auto pieces = sashSolids(a);
        ASSERT_FALSE(pieces->empty());
        for (const SashPiece& p : *pieces) { EXPECT_TRUE(BRepCheck_Analyzer(p.shape).IsValid()); EXPECT_GT(geom::volume(p.shape), 0); }
      }
    }
  }
}

// Cut from outside or from the room, to the left or to the right: the plan's symbol, the 3D and the section say the same.
TEST_F(SashShape3, ThePlanIsThe3D) {
  for (const bool room : {false, true}) {
    wall(200, 2600, 2000, 0, room);
    Box w;
    w.add(m.document().worldShape(*m.document().find(south)));
    for (const char* slide : {"left", "right"}) {
      SCOPED_TRACE(std::string(slide) + (room ? " cut from the room" : " cut from outside"));
      const bool toEast = (std::string(slide) == "right") != room;  // the wall looks south: from outside the right is the east
      fit({{"type", "sliding_triple"}, {"slide", slide}});
      const auto triple = draw::openingSash(m.document(), south, row().openingId);
      ASSERT_TRUE(triple);
      // Looking south from the room, the east is at the left.
      EXPECT_EQ(triple.ask->sash.active, toEast ? SashSide::High : SashSide::Low);
      // The fixed one is where the others go, the farthest from the room; the plan's leaves are so too.
      std::map<int, Box> plan;
      for (const TopoDS_Edge& e : draw::openingSymbols(m.document(), {1000.0})) {
        Box b;
        b.add(e);
        if (b.x1 - b.x0 > 800) plan[static_cast<int>(std::floor(((b.x0 + b.x1) / 2 - 2340) / 867))].add(e);
      }
      ASSERT_EQ(plan.size(), 3u);
      const Box &east = plan[2], &west = plan[0];
      EXPECT_EQ(east.y0 < west.y0, toEast) << "the farther out is the fixed one";
      fit({{"type", "sliding_pocket"}, {"slide", slide}});
      const auto pocket = draw::openingSash(m.document(), south, row().openingId);
      ASSERT_TRUE(pocket);
      EXPECT_EQ(pocket.ask->sash.active, toEast ? SashSide::High : SashSide::Low);
      Box drawn, leaf, pull;
      for (const TopoDS_Edge& e : draw::openingSymbols(m.document(), {1000.0})) drawn.add(e);
      for (const auto& s : draw::fittingSolids(m.document()))
        if (s.part == "sash") leaf.add(s.shape);
        else if (s.part == "handle") pull.add(s.shape);
      EXPECT_EQ(drawn.x1 > 3640 + 1300 + 2000, toEast); EXPECT_EQ(drawn.x0 < 3640 - 1300 - 2000, !toEast);
      EXPECT_EQ((pull.x0 + pull.x1) / 2 < 3640, toEast) << "drawn by the end it shuts at";
      EXPECT_GT(leaf.y0, w.y0); EXPECT_LT(leaf.y1, w.y1);
    }
    fit({{"type", "sliding_bi"}});
    const auto both = draw::openingSash(m.document(), south, row().openingId);
    ASSERT_TRUE(both);
    EXPECT_EQ(both.ask->sash.set, SashSet::Parting);
    Box handles;
    for (const auto& s : draw::fittingSolids(m.document()))
      if (s.part == "handle") handles.add(s.shape);
    EXPECT_NEAR((handles.x0 + handles.x1) / 2, 3640, 1.0);
    fit({{"type", "sliding_triple"}, {"slide", "both"}});
    EXPECT_EQ(draw::openingSash(m.document(), south, row().openingId).ask->sash.active, SashSide::Middle);
    clear();
  }
}

// The leaf of a 引込み戸 goes into the wall: within it, and what stands in its way is told.
TEST_F(SashShape3, ThePocketIsInTheWall) {
  for (const double thick : {150.0, 200.0}) {
    wall(thick, 1690, 2000, 0, false);
    for (const char* slide : {"left", "right"}) {
      fit({{"type", "sliding_pocket"}, {"slide", slide}});
      const auto asked = draw::openingSash(m.document(), south, row().openingId);
      ASSERT_TRUE(asked);
      const auto [d0, d1] = sashPocket(asked.ask->sash);
      const SashSection level = sashSection(asked.ask->sash, false);
      const double end = asked.ask->sash.active == SashSide::High ? 0.0 : level.span;
      // Nothing of the frame in the leaf's way through its jamb (the seals are pressed aside).
      for (const SashProfile& p : level.profiles)
        if (p.leaf < 0 && p.role == SashRole::Frame)
          for (const gp_Pnt2d& v : p.outline)
            if (std::abs(v.X() - end) < 60) EXPECT_TRUE(v.Y() < d0 || v.Y() > d1) << v.X() << ", " << v.Y();
      // From the wall's outer face: behind what the fin stands on, before the lining.
      EXPECT_LE(d1, sashFin(asked.ask->sash) - 12.5) << "behind the board the fin is on";
      EXPECT_GT(asked.ask->wallFace - d1, 0.0); EXPECT_LT(asked.ask->wallFace - d0, thick - 12.5);
      EXPECT_TRUE(draw::fittingProblems(m.document(), south, row().openingId).empty());
    }
    clear();
  }
  // Wider than the wall beside it: it would come out of the wall's end.
  wall(150, 3600, 2000, 0, false);
  fit({{"type", "sliding_pocket"}, {"slide", "right"}});
  const auto said = draw::fittingProblems(m.document(), south, row().openingId);
  ASSERT_FALSE(said.empty());
  EXPECT_NE(said.front().find("壁の端から"), std::string::npos) << said.front();
}

// ---- The shutters ----
TEST_F(SashShape3, AShutterIsItsParts) {
  for (const bool window : {true, false})
    for (const bool overhead : {false, true}) {
      if (window && overhead) continue;
      for (const double w : {780.0, 1690.0, 2730.0, 5000.0})
        for (const double h : {600.0, 1170.0, 2030.0, 2500.0})
          for (const double given : {0.0, 250.0}) {
            draw::ShutterAsk a;
            a.window = window, a.overhead = overhead, a.w = w, a.h = h, a.side = window ? 20 : 0, a.head = window ? 30 : 0, a.nose = window ? 17 : 0, a.caseHigh = a.caseDeep = given;
            SCOPED_TRACE((window ? "window " : overhead ? "overhead " : "garage ") + std::to_string(w) + " x " + std::to_string(h) + " case " + std::to_string(given));
            const draw::Shutter s = draw::shutterOf(a);
            std::map<draw::ShutterRole, int> count;
            for (const auto& p : s.parts) ++count[p.role];
            EXPECT_EQ(count[draw::ShutterRole::Rail], 2);
            EXPECT_GE(count[draw::ShutterRole::Shaft], 1);
            if (overhead) EXPECT_EQ(count[draw::ShutterRole::Panel], 4);
            else { EXPECT_GE(count[draw::ShutterRole::Case], 3); EXPECT_GE(count[draw::ShutterRole::Curtain], 2); EXPECT_GE(count[draw::ShutterRole::Bottom], 1); }
            if (given > 0 && !overhead) { EXPECT_EQ(s.caseHigh, given); EXPECT_EQ(s.caseDeep, given); }
            const auto solids = draw::shutterSolids(a);
            ASSERT_EQ(solids->size(), s.parts.size());
            EXPECT_EQ(solids, draw::shutterSolids(a)) << "the same one again";
            if (w > 2000 || h < 700 || (given > 0 && w > 800)) continue;
            Box all;
            for (std::size_t i = 0; i < solids->size(); ++i) {
              const TopoDS_Shape& shape = (*solids)[i].second;
              EXPECT_TRUE(BRepCheck_Analyzer(shape).IsValid()); EXPECT_GT(geom::volume(shape), 0);
              all.add(shape);
              Box b;
              b.add(shape);
              for (std::size_t j = i + 1; j < solids->size(); ++j) {
                Box c;
                c.add((*solids)[j].second);
                if (b.x0 > c.x1 - 0.01 || c.x0 > b.x1 - 0.01 || b.y0 > c.y1 - 0.01 || c.y0 > b.y1 - 0.01 || b.z0 > c.z1 - 0.01 || c.z0 > b.z1 - 0.01) continue;
                EXPECT_LT(volumeOfBoth(shape, (*solids)[j].second), 1.0) << "parts " << i << " (" << static_cast<int>((*solids)[i].first) << ") and " << j << " (" << static_cast<int>((*solids)[j].first) << ")";
              }
            }
            EXPECT_NEAR(all.x0 + all.x1, w, 0.1) << "both ends alike";
            EXPECT_GE(all.y0, -0.01) << "off the wall";
            if (window) for (const auto& p : s.parts) if (p.role == draw::ShutterRole::Curtain && p.across) for (const auto& q : p.outline) EXPECT_GT(q.X(), a.nose);
          }
    }
}

TEST_F(SashShape3, TheShuttersStandOnTheirSideOfTheWall) {
  for (const bool room : {false, true}) {
    wall(150, 2600, 2300, 0, room);
    Box w;
    w.add(m.document().worldShape(*m.document().find(south)));
    for (const char* form : {"roll", "overhead"}) {
      SCOPED_TRACE(form);
      fit({{"type", "shutter"}, {"form", form}});
      Box leaf;
      int slats = 0;
      for (const auto& s : draw::fittingSolids(m.document()))
        if (s.part == "leaf") leaf.add(s.shape), ++slats;
      EXPECT_GE(leaf.y0, w.y1 - 0.01) << "inside";
      EXPECT_GE(slats, 4);
      EXPECT_NEAR(leaf.z0, 0, 0.01);
      bool found = false;
      for (const PartialDetail& d : partialDetails(m.document())) {
        const std::string said = wordsOf(d);
        EXPECT_EQ(d.name.find("窓まわり"), std::string::npos) << "no window's section of a shutter";
        if (d.name.find(std::string(form) == "roll" ? "シャッターまわり" : "オーバーヘッドドアまわり") == std::string::npos) continue;
        found = true;
        for (const char* words : std::string(form) == "roll" ? std::vector<const char*>{"座板（下端の横材）", "シャッターの箱（ケース）", "ガイドレール", "寸法は未入力"} : std::vector<const char*>{"戸のパネル（4 枚）", "軸とばね"})
          EXPECT_NE(said.find(words), std::string::npos) << words << said;
      }
      EXPECT_TRUE(found);
    }
    clear();
    wall(150, 1650, 1100, 900, room);
    fit({{"type", "sliding_double"}, {"cover", "shutter"}});
    Box cover, sash;
    for (const auto& s : draw::fittingSolids(m.document()))
      if (s.part == "cover") cover.add(s.shape);
      else if (s.part == "sash" || s.part == "glass") sash.add(s.shape);
    EXPECT_LE(cover.y1, w.y0 + 0.01) << "outside"; EXPECT_LT(cover.y0, sash.y0);
    EXPECT_GT(cover.z1, 2150);
    bool found = false;
    for (const PartialDetail& d : partialDetails(m.document())) {
      if (d.name.find("窓まわり") == std::string::npos) continue;
      found = true;
      const std::string said = wordsOf(d);
      for (const char* words : {"窓シャッターの箱（ケース）", "巻き取ったシャッターの幕と軸", "座板（シャッターの下端）", "シャッターのガイドレール", "引違い窓・窓シャッター付き"}) EXPECT_NE(said.find(words), std::string::npos) << words;
    }
    EXPECT_TRUE(found);
    clear();
  }
}

// ---- A window under a sloped edge ----
TEST_F(SashShape3, ARakedFixIsMitred) {
  for (const double W : {600.0, 1690.0, 2600.0})
    for (const auto& [low, high] : std::vector<std::pair<double, double>>{{400, 0}, {0, 700}, {900, 0}})
      for (const double depth : {0.0, 130.0}) {
        SashSolidsAsk a;
        a.sash.way = SashWay::Fixed, a.sash.W = W, a.sash.H = 1500, a.sash.rakeLow = low, a.sash.rakeHigh = high, a.sash.depth = depth, a.trimInto = 50;
        ASSERT_TRUE(sashFits(a.sash)) << sashWhyNot(a.sash);
        SashSolidsAsk flat = a;
        flat.sash.rakeLow = flat.sash.rakeHigh = 0;
        for (const SashForm form : {SashForm::Whole, SashForm::Outer, SashForm::Plain, SashForm::Exchange, SashForm::Small, SashForm::Middle}) {
          a.form = flat.form = form;
          SCOPED_TRACE("form " + std::to_string(static_cast<int>(form)) + " W " + std::to_string(W) + " low " + std::to_string(low) + " high " + std::to_string(high));
          const auto pieces = sashSolids(a);
          ASSERT_FALSE(pieces->empty());
          if (form == SashForm::Whole) EXPECT_EQ(pieces->size() + 4, sashSolids(flat)->size()) << "every part of a level one, but for the packing round the lining";
          Box all;
          for (std::size_t i = 0; i < pieces->size(); ++i) {
            const TopoDS_Shape& s = (*pieces)[i].shape;
            EXPECT_TRUE(BRepCheck_Analyzer(s).IsValid()); EXPECT_GT(geom::volume(s), 0);
            if ((*pieces)[i].role != SashRole::Trim) all.add(s);
            // Under the slope, but for the fin.
            if ((*pieces)[i].role == SashRole::Glass)
              for (const gp_Pnt& v : verticesOf(s)) EXPECT_LE(v.Z(), 1500 - low + (low - high) * v.X() / W + 0.01);
          }
          if (form == SashForm::Outer && W < 1000)
            for (std::size_t i = 0; i < pieces->size(); ++i)
              for (std::size_t j = i + 1; j < pieces->size(); ++j)
                if ((*pieces)[i].role == SashRole::Frame && (*pieces)[j].role == SashRole::Glass) EXPECT_LT(volumeOfBoth((*pieces)[i].shape, (*pieces)[j].shape), 1.0);
        }
      }
  SashAsk no;
  no.way = SashWay::Fixed, no.W = 1000, no.H = 900, no.rakeLow = 900;
  EXPECT_NE(sashWhyNot(no).find("低い側の辺が短く"), std::string::npos);
  no.rakeLow = 300, no.way = SashWay::Sliding;
  EXPECT_NE(sashWhyNot(no).find("製品で決まる"), std::string::npos);
}

TEST_F(SashShape3, ARakedWindowInItsWall) {
  for (const bool room : {false, true}) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json w = ok("create_wall", {{"points", json::array({{0, 0}, {0, 5460}, {7280, 5460}, {7280, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"thickness", 150}, {"base", 0}, {"height", 2900}});
    walls = w.at("ids").get<std::vector<std::string>>(), south = walls[3];
    Box b;
    b.add(m.document().worldShape(*m.document().find(south)));
    ok("place_openings", {{"host", south}, {"face_normal", {0, room ? 1 : -1, 0}}, {"at", {3640, room ? b.y1 : b.y0, 1500}}, {"width", 1600}, {"height", 1300}, {"sill", 900}, {"top_left", 700}});
    fit({{"type", "window"}});
    const auto asked = draw::openingSash(m.document(), south, row().openingId);
    ASSERT_TRUE(asked) << asked.why;
    // From outside the left is the west, from the room the east.
    for (const auto use : {draw::FittingUse::Screen, draw::FittingUse::Drawing, draw::FittingUse::MiddleDrawing}) {
      double west = 0, east = 0;
      for (const auto& s : draw::fittingSolids(m.document(), nullptr, use))
        if (s.part == "glass")
          for (const gp_Pnt& v : verticesOf(s.shape)) (v.X() < 3640 ? west : east) = std::max(v.X() < 3640 ? west : east, v.Z());
      EXPECT_EQ(west < east, !room);
      EXPECT_LT(std::min(west, east), 1610);
      EXPECT_GT(std::max(west, east), 2050);
    }
    bool found = false;
    for (const PartialDetail& d : partialDetails(m.document()))
      if (const std::string said = wordsOf(d); d.name.find("窓まわり") != std::string::npos) {
        found = true;
        EXPECT_NE(said.find("FIX 窓・上の辺が傾く"), std::string::npos);
      }
    EXPECT_TRUE(found);
    // One that opens stays as it was, and says so.
    fit({{"type", "sliding_double"}});
    EXPECT_FALSE(draw::openingSash(m.document(), south, row().openingId));
    const auto said = draw::fittingProblems(m.document(), south, row().openingId);
    ASSERT_EQ(said.size(), 1u);
    EXPECT_NE(said[0].find("箱の形"), std::string::npos);
    clear();
  }
}

// ---- The frame's depth given ----
TEST_F(SashShape3, AGivenDepthIsTheFrames) {
  const std::vector<json> fittings = {{{"type", "window"}}, {{"type", "sliding_double"}}, {{"type", "projected"}}, {{"type", "swing_double"}, {"swing", "out"}}, {{"type", "sliding_pocket"}}, {{"type", "sliding_bi"}}};
  for (const bool room : {false, true}) {
    wall(200, 1690, 2000, 0, room);
    for (json f : fittings)
      for (const double depth : {100.0, 120.0, 140.0}) {
        if (f.at("type") == "sliding_pocket" && depth < 110) continue;  // (its leaf runs farther in)
        f["frame_depth"] = depth;
        SCOPED_TRACE(f.dump());
        fit(f);
        const auto asked = draw::openingSash(m.document(), south, row().openingId);
        ASSERT_TRUE(asked) << asked.why;
        for (const auto use : {draw::FittingUse::Screen, draw::FittingUse::Drawing}) {
          Box b;
          for (const auto& s : draw::fittingSolids(m.document(), nullptr, use))
            if (s.part == "frame") b.add(s.shape);
          EXPECT_NEAR(b.y1 - b.y0, depth, 0.5);
        }
      }
    // Too shallow, too deep: boxes, and why in a line.
    for (const auto& [depth, words] : std::vector<std::pair<double, std::string>>{{60, "浅く"}, {190, "壁の厚さに納まらない"}}) {
      fit({{"type", "sliding_double"}, {"frame_depth", depth}});
      EXPECT_FALSE(draw::openingSash(m.document(), south, row().openingId));
      const auto said = draw::fittingProblems(m.document(), south, row().openingId);
      ASSERT_EQ(said.size(), 1u);
      EXPECT_NE(said[0].find(words), std::string::npos) << said[0];
      for (const PartialDetail& d : partialDetails(m.document())) EXPECT_EQ(d.name.find("窓まわり"), std::string::npos) << "no section that is not the model's";
    }
    clear();
  }
}

// Each has its own 部分詳細図 and front.
TEST_F(SashShape3, EachHasItsDetail) {
  wall(200, 2600, 2000, 0, false);
  const std::vector<std::tuple<json, std::string, std::vector<std::string>>> all = {
      {{{"type", "sliding_bi"}}, "両引きの掃き出し窓", {"突合せの框（中の 2 枚が左右へ動く）", "召合せの框（両端の FIX の手前を通る）"}},
      {{{"type", "sliding_triple"}, {"slide", "both"}}, "3枚引違いの掃き出し窓", {"室内から見て右の障子が一番手前"}},
      {{{"type", "sliding_triple"}, {"slide", "left"}}, "3枚引きの掃き出し窓", {"の端が FIX、手前の 2 枚が動く）"}},
      {{{"type", "sliding_pocket"}, {"slide", "left"}}, "引込みの掃き出し窓", {"戸が入る所（破線）。この範囲に柱・筋かいは置けない"}},
      {{{"type", "sliding_pocket"}, {"slide", "right"}}, "引込みの掃き出し窓", {"戸が入る所（破線）。この範囲に柱・筋かいは置けない"}},
      {{{"type", "sliding_double"}, {"frame_depth", 130}}, "引違いの掃き出し窓・枠の見込み 130", {"枠の見込みは入れた寸法 130"}}};
  for (const auto& [fitting, name, words] : all) {
    SCOPED_TRACE(name);
    fit(fitting);
    bool found = false;
    for (const PartialDetail& d : partialDetails(m.document())) {
      if (d.name.find("窓まわり") == std::string::npos) continue;
      found = true;
      const std::string said = wordsOf(d);
      EXPECT_NE(said.find("この断面で作る" + name + "（呼び寸法）"), std::string::npos) << said;
      for (const std::string& w : words) EXPECT_NE(said.find(w), std::string::npos) << w << "\n" << said;
    }
    EXPECT_TRUE(found);
    int fix = 0;
    for (const auto& i : joineryFront(m.document(), row(), 50)) fix += i.kind == draw::Item::Kind::Text && i.text == "FIX";
    EXPECT_EQ(fix, name.rfind("両引き", 0) == 0 ? 2 : name.rfind("3枚引きの", 0) == 0 ? 1 : 0);
  }
}

// Too small, or the wall too thin for three tracks: as before, and why.
TEST_F(SashShape3, WhatDoesNotFitSaysSo) {
  wall(120, 600, 1100, 900, false);
  for (const char* type : {"sliding_bi", "sliding_triple"}) {
    fit({{"type", type}});
    EXPECT_FALSE(draw::openingSash(m.document(), south, row().openingId));
    EXPECT_FALSE(draw::fittingSolids(m.document()).empty());
    const auto said = draw::fittingProblems(m.document(), south, row().openingId);
    ASSERT_EQ(said.size(), 1u) << type;
    EXPECT_NE(said[0].find("箱の形で描いています"), std::string::npos);
  }
}

// A skylight on a roof by its parts, in the outline it had; a low one as it was.
TEST_F(SashShape3, ASkylightIsItsParts) {
  geom::RoofSpec spec;
  spec.kind = "gable", spec.outline = {gp_Pnt(0, 0, 0), gp_Pnt(8000, 0, 0), gp_Pnt(8000, 6000, 0), gp_Pnt(0, 6000, 0)}, spec.height = 2700;
  const auto made = m.createRoof(spec);
  ASSERT_TRUE(made) << made.error();
  const std::string roof = *made;
  std::vector<std::size_t> solids;
  for (const double height : {80.0, 40.0}) {
    const std::string id = ok("add_roof_part", {{"kind", "skylight"}, {"roof", roof}, {"at", {height > 50 ? 2000 : 6000, 1200}}, {"width", 800}, {"length", 1000}, {"height", height}}).at("parts")[0].at("id");
    const TopoDS_Shape shape = m.document().worldShape(*m.document().find(id));
    EXPECT_TRUE(BRepCheck_Analyzer(shape).IsValid());
    solids.push_back(solidsIn(shape));
    Box b;
    b.add(shape);
    EXPECT_NEAR(b.x1 - b.x0, 800, 0.1);
  }
  EXPECT_EQ(solids[0], 18u); EXPECT_EQ(solids[1], 5u);
}
