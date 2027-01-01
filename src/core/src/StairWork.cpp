// Lane sitefix3 (docs/lanes/sitefix3.md): see StairWork.h.
#include "sbr/doc/StairWork.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <Standard_Failure.hxx>
#include <gp_Lin.hxx>

#include "MarkPlacing.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using draw::placing::thousands;

// To the tenth, without a 「.0」.
}  // namespace
std::string stairTenth(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.1f", v);
  std::string s = text;
  if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) return thousands(v);
  return s;
}
namespace {
std::string tenth(double v) { return stairTenth(v); }
}  // namespace

std::vector<StairFlight> stairFlights(const geom::StairSpec& spec) {
  std::vector<StairFlight> out;
  if (spec.shape != "line" || spec.path.size() < 2) return out;
  const auto shape = geom::makeStair(spec);
  if (!shape) return out;
  std::vector<gp_Pnt2d> path;
  for (const gp_Pnt& p : spec.path)
    if (path.empty() || path.back().Distance(gp_Pnt2d(p.X(), p.Y())) > 1.0) path.push_back({p.X(), p.Y()});
  std::vector<const geom::StairTread*> run;
  const auto close = [&] {
    if (run.empty()) return;
    gp_XY middle(0, 0);
    for (const gp_Pnt& p : run.front()->outline) middle += gp_XY(p.X(), p.Y());
    middle /= static_cast<double>(run.front()->outline.size());
    // The part of the walking line it is on: the nearest along which the tread lies.
    std::size_t part = 0;
    double least = 1e300;
    for (std::size_t k = 0; k + 1 < path.size(); ++k) {
      const gp_Vec2d side(path[k], path[k + 1]);
      const double at = std::clamp(gp_Vec2d(path[k], gp_Pnt2d(middle)).Dot(side) / side.SquareMagnitude(), 0.0, 1.0);
      if (const double d = path[k].Translated(side * at).Distance(gp_Pnt2d(middle)); d < least - 1.0) least = d, part = k;
    }
    StairFlight f;
    f.along = gp_Vec2d(path[part], path[part + 1]).Normalized();
    double lo = 1e300, hi = -1e300, narrow = 1e300, broad = 0;
    for (const geom::StairTread* t : run) {
      for (const gp_Pnt& p : t->outline) {
        const double s = gp_Vec2d(path[part], gp_Pnt2d(p.X(), p.Y())).Dot(f.along);
        lo = std::min(lo, s), hi = std::max(hi, s);
      }
      narrow = std::min(narrow, t->going), broad = std::max(broad, t->going);
    }
    f.from = path[part].Translated(f.along * lo);
    f.length = hi - lo;
    f.treads = static_cast<int>(run.size());
    if (broad - narrow < 0.5) f.going = f.length / f.treads;
    out.push_back(f);
    run.clear();
  };
  for (const geom::StairTread& t : shape->treads) {
    if (t.kind == "tread" && t.outline.size() >= 3) run.push_back(&t);
    else close();
  }
  close();
  return out;
}

std::string flightWords(const StairFlight& f) {
  const std::string count = std::to_string(f.treads) + "段＝" + thousands(f.length);
  return f.going > 0 ? "踏面 " + tenth(f.going) + "×" + count : "踏面が違う " + count;
}

bool outsideStairOf(const Document& document, const geom::StairSpec& stair, double floorZ) {
  std::optional<double> reached;
  for (const FloorLevel& l : document.settings().levels) {
    if (!isFloorLevelName(l.name)) continue;
    if (std::abs(l.elevation - stair.base) < 600.0) return false;  // a storey's own stair (an entrance's earth floor too)
    if (l.elevation >= stair.base + stair.rise - 400.0 && (!reached || l.elevation < *reached)) reached = l.elevation;
  }
  return reached && std::abs(*reached - floorZ) < 1.0;
}

bool openingOfStair(const Document& document, const gp_Pnt& centre, const gp_Dir& normal, double depth, double width, double height,
                    double bottom, double sill) {
  if (sill < 300.0 || width < 1.0 || std::abs(normal.Z()) > 1e-6) return false;
  // Every stair's treads once for all the openings.
  struct Tread {
    std::vector<gp_Pnt> outline;
    double top = 0;
  };
  const auto treads = document.keptButDevices<std::vector<Tread>>("stair_treads_in_world", [&] {
    std::vector<Tread> out;
    for (const Object& o : document.objects()) {
      const auto spec = stairInWorld(document, o);
      if (!spec) continue;
      double riser = 0;
      const auto made = geom::stairTreads(*spec, riser);  // lane guispeed1: not its body as well, on every edit
      if (!made) continue;
      for (std::size_t i = 0; i < made->size(); ++i)
        if (made.value()[i].outline.size() >= 3) out.push_back({made.value()[i].outline, spec->base + riser * static_cast<double>(i + 1)});
    }
    return out;
  });
  const gp_Vec along = gp_Vec(normal).Crossed(gp_Vec(0, 0, 1));
  const gp_Pnt middle = centre.Translated(gp_Vec(normal) * (-depth / 2));
  constexpr int kSteps = 40;
  int through = 0;
  for (int k = 0; k < kSteps; ++k) {
    const gp_Pnt p = middle.Translated(along * (width * ((k + 0.5) / kSteps - 0.5)));
    through += std::any_of(treads.begin(), treads.end(), [&](const Tread& t) {
      if (t.top < bottom - 1.0 || t.top > std::min(bottom + 500.0, bottom + height)) return false;
      bool in = false;
      for (std::size_t i = 0, j = t.outline.size() - 1; i < t.outline.size(); j = i++) {
        const gp_Pnt &a = t.outline[i], &b = t.outline[j];
        if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
      }
      return in;
    });
  }
  return through * 10 >= kSteps * 9;
}

std::vector<StairRailSide> stairRailSides(const Document& document, const geom::StairSpec& stair) {
  std::vector<StairRailSide> out;
  const double height = stair.handrailHeight;
  const auto made = geom::makeStair(stair);
  if (!made) return out;
  for (const bool left : {true, false}) {
    StairRailSide side;
    side.left = left;
    const auto has = [&](const std::string& which) { return which == "both" || which == (left ? "left" : "right"); };
    side.rail = has(stair.handrail);
    const auto places = geom::stairSide(stair, left);
    if (places.empty()) continue;
    const auto& range = stair.balusterTreads[left ? 0 : 1];
    for (const auto& p : places) {
      StairRailSide::Tread t;
      t.tread = p.tread, t.at = p.at, t.length = p.length;
      t.posts = has(stair.balusters) && p.tread >= range[0] && (range[1] == 0 || p.tread <= range[1]);
      side.treads.push_back(t);
    }
    // The wall: from 40 in of the side, 60 before that to 260 out, at the height of a bracket's plate.
    Bnd_Box all;
    for (const auto& p : places) all.Add(p.at), all.Add(p.at.Translated(p.out * 260.0 + gp_Vec(0, 0, height + made->riser)));
    all.Enlarge(5.0);
    for (const Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "wall" || !document.isVisible(o.id)) continue;
      if (const Bnd_Box box = document.worldBounds(o); box.IsVoid() || box.IsOut(all)) continue;
      try {
        IntCurvesFace_ShapeIntersector ray;
        ray.Load(document.worldShape(o), 1e-6);
        for (std::size_t i = 0; i < places.size(); ++i) {
          if (side.treads[i].wall) continue;
          const gp_Pnt from = places[i].at.Translated(places[i].out * -40.0 + gp_Vec(0, 0, height + made->riser / 2 - 45.0));
          ray.Perform(gp_Lin(from, gp_Dir(places[i].out)), -60.0, 260.0);
          side.treads[i].wall = ray.IsDone() && ray.NbPnt() > 0;
        }
      } catch (const Standard_Failure&) {
      }
    }
    out.push_back(std::move(side));
  }
  return out;
}

std::vector<StairOpenRun> stairOpenRuns(const StairRailSide& side, double least, bool notHeld) {
  std::vector<StairOpenRun> out;
  std::size_t begin = 0;
  const auto open = [&](const StairRailSide::Tread& t) { return !t.wall && !(notHeld && t.posts); };
  const auto close = [&](std::size_t end) {
    StairOpenRun r;
    for (std::size_t i = begin; i < end; ++i) r.length += side.treads[i].length;
    if (end > begin && r.length > least) {
      r.from = side.treads[begin].tread, r.to = side.treads[end - 1].tread, r.at = side.treads[(begin + end - 1) / 2].at;
      out.push_back(r);
    }
    begin = end + 1;
  };
  for (std::size_t i = 0; i < side.treads.size(); ++i)
    if (!open(side.treads[i])) close(i);
  close(side.treads.size());
  return out;
}

std::string stairRunWords(bool left, const StairOpenRun& run) {
  return std::string(left ? "上がって左の " : "上がって右の ") + std::to_string(run.from) + (run.to > run.from ? "〜" + std::to_string(run.to) : std::string()) + " 段目";
}

Result<geom::StairSpec> withOpenSidesRailed(const Document& document, geom::StairSpec stair) {
  using R = Result<geom::StairSpec>;
  if (stair.shape != "line") return R::failure("Balusters are not made on a spiral stair");
  if (const auto made = geom::makeStair(stair); !made) return R::failure(made.error());
  bool sides[2] = {false, false};
  const int last = static_cast<int>(geom::makeStair(stair)->treads.size());
  for (const StairRailSide& s : stairRailSides(document, stair)) {
    const auto runs = stairOpenRuns(s, kRailHeldWithin);
    if (runs.empty()) continue;
    // The longest, with those a short piece of wall stands between.
    StairOpenRun all = *std::max_element(runs.begin(), runs.end(), [](const StairOpenRun& a, const StairOpenRun& b) { return a.length < b.length; });
    for (const StairOpenRun& r : runs) {
      double between = 0;
      for (const auto& t : s.treads)
        if ((t.tread > r.to && t.tread < all.from) || (t.tread > all.to && t.tread < r.from)) between += t.length;
      if (between <= kRailHeldWithin) all.from = std::min(all.from, r.from), all.to = std::max(all.to, r.to);
    }
    sides[s.left ? 0 : 1] = true;
    stair.balusterTreads[s.left ? 0 : 1] = {all.from <= 1 ? 0 : all.from, all.to >= last ? 0 : all.to};
  }
  if (!sides[0] && !sides[1]) return R::failure("A wall goes along both sides of the stair");
  const auto word = [](bool l, bool r) { return std::string(l && r ? "both" : l ? "left" : r ? "right" : "none"); };
  stair.balusters = word(sides[0], sides[1]);
  stair.handrail = word(sides[0] || stair.handrail == "both" || stair.handrail == "left", sides[1] || stair.handrail == "both" || stair.handrail == "right");
  return stair;
}

std::string riserWords(const geom::StairSpec& spec) {
  const auto shape = geom::makeStair(spec);
  if (!shape) return {};
  return "蹴上 " + tenth(shape->riser) + "×" + std::to_string(shape->risers) + "段＝" + thousands(spec.rise);
}

std::string stairWorkNote(const std::string& name, const geom::StairSpec& spec) {
  const auto shape = geom::makeStair(spec);
  if (!shape) return {};
  std::string s = (name.empty() ? std::string("階段") : name) + "：" + riserWords(spec);
  if (shape->goingMin > 0)
    s += "、踏面 " + tenth(shape->goingMin) + (shape->goingMax - shape->goingMin > 0.5 ? "〜" + tenth(shape->goingMax) : std::string());
  if (shape->winders > 0)
    s += "、" + std::string(spec.shape == "spiral" ? "らせんの段 " : "回り段 ") + std::to_string(shape->winders) + " 段" +
         (shape->winderGoing > 0 ? "（狭い方の端から 300 の所で踏面 " + tenth(shape->winderGoing) + "）" : "");
  if (shape->landings > 0) s += "、踊り場 " + std::to_string(shape->landings) + " か所";
  s += "、段の幅 " + thousands(spec.width);
  if (shape->clearWidth < spec.width - 0.05) s += "（" + (spec.notched > 0 ? std::string("外の面を柱にそろえた材に当たる所を ") + tenth(spec.notched) + " 欠く。" : std::string("側板などを引いた")) + "有効な幅 " + tenth(shape->clearWidth) + "）";  // lane stairrail1
  if (spec.nosing > 0) s += "、段鼻の出 " + tenth(spec.nosing) + "（踏面に含めない）";
  return s + "。段数は床に上がる最後の 1 段を含む数です。";
}

void addSectionStairs(const Document& document, double scale, draw::View& view) {
  using namespace draw::placing;
  const gp_Ax3& frame = view.spec.frame;
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Vec d(frame.Location(), p);
    return gp_Pnt2d(d.Dot(gp_Vec(frame.XDirection())), d.Dot(gp_Vec(frame.YDirection())));
  };
  std::optional<Ground> ground;
  Box2 all;
  for (const draw::Item& i : view.items)
    if (i.pen == draw::Pen::Cut)
      for (const gp_Pnt2d& p : i.points) all.add(p);
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "stair" || !document.isVisible(o.id)) continue;
    const auto spec = stairInWorld(document, o);
    if (!spec) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1, front = -1e300, back = 1e300, u0 = 1e300, u1 = -1e300;
    box.Get(x0, y0, z0, x1, y1, z1);
    for (const double x : {x0, x1})
      for (const double y : {y0, y1}) {
        const gp_Pnt p(x, y, z0);
        const double d = gp_Vec(frame.Location(), p).Dot(gp_Vec(frame.Direction()));
        front = std::max(front, d), back = std::min(back, d);
        u0 = std::min(u0, uv(p).X()), u1 = std::max(u1, uv(p).X());
      }
    if (front < 0 || back > 0) continue;  // not cut: behind the plane it may be hidden
    const std::string words = riserWords(*spec);
    if (words.empty()) continue;
    if (!ground) ground.emplace(view.items, scale);
    const double v0 = uv(gp_Pnt(x0, y0, spec->base)).Y(), v1 = uv(gp_Pnt(x0, y0, spec->base + spec->rise)).Y();
    const Chain chain{gp_Pnt2d(0, 0), gp_Vec2d(0, 1), gp_Vec2d(-1, 0), {v0, v1}, {words}};
    const auto within = [&](const std::vector<draw::Item>& items) { return all.empty() || insideBox(items, all, scale); };
    auto placed = placeChain(chain, {{-u0, 1.0}, {-u1, -1.0}}, 1.5, 24.0, *ground, scale, textHeights(document).dimension, within, true);
    if (!placed) placed = placeChain(chain, {{-u0, -1.0}, {-u1, 1.0}}, 1.5, (u1 - u0) / scale - 1.5, *ground, scale, textHeights(document).dimension, within, true);
    if (placed)
      for (draw::Item& i : *placed) ground->add(i), view.items.push_back(std::move(i));
    view.calculationNotes.push_back(stairWorkNote(shownName(o.name), *spec));
  }
}
}  // namespace sbr::doc
