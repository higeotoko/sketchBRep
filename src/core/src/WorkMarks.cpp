// Lane sitefix2 (docs/lanes/sitefix2.md): see WorkMarks.h.
#include "WorkMarks.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <optional>
#include <set>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "PlainFraming.h"  // lane plainframe1
#include "DrawingInternal.h"
#include "GroundWork.h"
#include "PrecutTables.h"
#include "sbr/ConstructionWall.h"
#include "sbr/FrameLine.h"  // lane outerface1
#include "sbr/doc/FoundationDeep.h"  // lane refbuild6
#include "sbr/doc/CeilingPlan.h"
#include "sbr/doc/ColumnCheck.h"  // lane jointdraw1
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PipeSleeves.h"  // lane elevparts1
#include "sbr/doc/Porch.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/WoodJointPlaces.h"  // lane jointsize1
#include "sbr/doc/WoodJoints.h"  // lane stdspec3
#include "sbr/FrameJoints.h"

namespace sbr::doc {
namespace {
using namespace draw::placing;
using draw::Item;
using draw::Pen;
using draw::View;
using draw::ViewKind;
using draw::ViewSpec;
using nlohmann::json;

constexpr double kSame = 2.0;   // mm: the same place
constexpr double kPlaced = 5.0;  // mm: on its grid line

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
struct Box3 {
  double x0, y0, z0, x1, y1, z1;
  bool alongX() const { return x1 - x0 >= y1 - y0; }
};
std::optional<Box3> boxOfObject(const Document& document, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = document.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  Box3 r{};
  b.Get(r.x0, r.y0, r.z0, r.x1, r.y1, r.z1);
  return r;
}
// Lane outerdefault1: its box on the line it belongs to (a timber set to the columns' outer faces stands beside it): for the line's name.
std::optional<Box3> boxOnLine(const Document& document, const Object& o) {
  auto b = boxOfObject(document, o);
  if (!b) return b;
  const gp_XYZ by = construction::toLine(document, o).TranslationPart();
  b->x0 += by.X(), b->x1 += by.X(), b->y0 += by.Y(), b->y1 += by.Y();
  return b;
}
bool inScope(const Document& document, const ViewSpec& spec, const Object& o) {
  if (!spec.includeHidden && !document.isVisible(o.id)) return false;
  if (!spec.within.empty() && o.id != spec.within && !document.isAncestor(spec.within, o.id)) return false;
  // Lane precut1: of the roof this 小屋伏図 is of (makeView's own rule: the 下屋 and the 登り梁's sheet apart).
  if (spec.framingPreset == "roof" && !spec.roofZone.empty() && (attr(o, "roof_zone") == "lower") != (spec.roofZone == "lower")) return false;
  if (!spec.roles.empty()) {
    const std::string key = attr(o, "frame_key");
    const bool listed = std::find(spec.roles.begin(), spec.roles.end(), attr(o, "kind")) != spec.roles.end() &&
                        (spec.rolesInKeys.empty() || std::any_of(spec.rolesInKeys.begin(), spec.rolesInKeys.end(), [&](const std::string& k) { return key.rfind(k, 0) == 0; }));
    if (listed == spec.withoutRoles) return false;
  }
  return spec.tags.empty() || std::find(spec.tags.begin(), spec.tags.end(), o.layer) != spec.tags.end();
}
std::string joinedWords(const std::vector<std::string>& words, std::size_t most = 12, const char* between = "・") {
  std::string s;
  for (std::size_t k = 0; k < words.size() && k < most; ++k) s += (s.empty() ? "" : between) + words[k];
  return words.size() > most ? s + " ほか " + std::to_string(words.size() - most) + " か所" : s;
}
// A height in a storey: from the floor level under it.
std::string overFloor(const Document& document, double z) {
  const FloorLevel* under = nullptr;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name) && l.elevation <= z + 1.0 && (!under || l.elevation > under->elevation)) under = &l;
  if (!under) return {};
  std::string name = under->name;
  if (const auto space = name.rfind(' '); space != std::string::npos) name = name.substr(space + 1);
  return name + "+" + thousands(z - under->elevation);
}

// One view's marks being placed: what is drawn, where the marks may go, the grid lines.
class Sheet {
 public:
  Sheet(const Document& document, const ViewSpec& spec, View& view)
      : view_(view), spec_(spec), sp(spec.paperScale > 0 ? spec.paperScale : 100.0), height(textHeights(document).dimension), ground_(view.items, sp) {
    toLocal_.SetTransformation(spec.frame);
    for (const Item& i : view.items)
      if ((i.pen == Pen::Cut || i.pen == Pen::Visible || i.pen == Pen::Fill) && i.kind != Item::Kind::Text) {
        const Box2 b = boxOf(i, sp);
        if (!b.empty()) limit_.add({b.x0, b.y0}), limit_.add({b.x1, b.y1});
      }
    limit_ = limit_.grown(1.0 * sp);  // the tiers stand off the drawing: nothing of these outside it
    if (spec.window)
      limit_ = {std::max(limit_.x0, (*spec.window)[0]), std::max(limit_.y0, (*spec.window)[1]), std::min(limit_.x1, (*spec.window)[2]),
                std::min(limit_.y1, (*spec.window)[3])};
    for (const draw::GridMark& g : view.grids)
      if (g.inPlan && (g.family == 0 || g.family == 1)) grid_[static_cast<std::size_t>(g.family)].push_back({g.family == 0 ? g.point.X() : g.point.Y(), g.name});
    for (auto& a : grid_) std::sort(a.begin(), a.end());
  }
  gp_Pnt2d uv(double x, double y, double z) const {
    const gp_Pnt l = gp_Pnt(x, y, z).Transformed(toLocal_);
    return {l.X(), l.Y()};
  }
  gp_Pnt world(const gp_Pnt2d& p) const { return gp_Pnt(p.X(), p.Y(), 0).Transformed(toLocal_.Inverted()); }  // its x, y in the plan
  bool within(const std::vector<Item>& items) const { return insideBox(items, limit_, sp); }
  bool here(const gp_Pnt2d& p) const { return limit_.has(p); }
  gp_Pnt2d middle() const { return {(limit_.x0 + limit_.x1) / 2, (limit_.y0 + limit_.y1) / 2}; }
  void keep(std::vector<Item>&& items) {
    for (Item& i : items) {
      ground_.add(i);
      view_.items.push_back(std::move(i));
    }
  }
  bool chain(const Chain& c, const std::vector<Side>& sides, double from, double to) {
    auto placed = placeChain(c, sides, from, to, ground_, sp, height, [&](const std::vector<Item>& i) { return within(i); });
    if (placed) keep(std::move(*placed));
    return placed.has_value();
  }
  // Lane drawfix2: what is placed can be taken back to where it was.
  struct State {
    std::size_t items;
    Ground ground;
  };
  State state() const { return {view_.items.size(), ground_}; }
  void back(const State& to) {
    view_.items.erase(view_.items.begin() + static_cast<std::ptrdiff_t>(to.items), view_.items.end());
    ground_ = to.ground;
  }
  bool words(const gp_Pnt2d& at, const std::string& text, double reach, int crossing = 1000) {
    auto placed = placeWordNear(at, text, height, ground_, sp, reach, [&](const std::vector<Item>& i) { return within(i); }, crossing);
    if (placed) keep(std::move(*placed));
    return placed.has_value();
  }
  // Lane drawfix2: words led out by a line with one bend, for a point shut in by words round it: past them first (as short
  // as may be), then to the nearest clear place.
  bool wordsRound(const std::vector<gp_Pnt2d>& from, const std::string& text, double first, double reach) {
    for (double r = 2.0; r <= first; r += 0.5)
      for (const gp_Pnt2d& at : from)
        for (int k = 0; k < 48; ++k) {
          const double a = 2 * M_PI * k / 48;
          const gp_Pnt2d bend = at.Translated(gp_Vec2d(std::cos(a), std::sin(a)) * (r * sp));
          const std::vector<Item> leg{segment(Pen::Text, at, bend)};
          Box2 area;
          area.add(at), area.add(bend);
          if (!within(leg) || !tryPlace(leg, ground_.near(area.grown(2.0 * sp)), sp, 0.3)) continue;
          if (!words(bend, text, reach)) continue;
          keep(std::vector<Item>(leg));
          return true;
        }
    return false;
  }
  // Words on given places (their middles), the first with every line clear; `lines` one under the other.
  bool stacked(const std::vector<gp_Pnt2d>& places, const std::vector<std::string>& lines) {
    const double pitch = height * 1.35 * sp;
    for (const gp_Pnt2d& p : places) {
      std::vector<Item> tag;
      for (std::size_t k = 0; k < lines.size(); ++k)
        tag.push_back(word(Pen::Text, p.Translated(gp_Vec2d(0, pitch * ((static_cast<double>(lines.size()) - 1) / 2 - static_cast<double>(k)))), lines[k], height));
      Box2 area;
      area.add(p);
      if (!within(tag) || !tryPlace(tag, ground_.near(area.grown(30.0 * sp)), sp, 0.4)) continue;
      keep(std::move(tag));
      return true;
    }
    return false;
  }
  std::vector<double> axes(int family) const {
    std::vector<double> out;
    for (const auto& [at, name] : grid_[static_cast<std::size_t>(family)]) out.push_back(at);
    return out;
  }
  bool onAxis(int family, double c) const {
    const auto& a = grid_[static_cast<std::size_t>(family)];
    return std::any_of(a.begin(), a.end(), [&](const auto& g) { return std::abs(g.first - c) < kPlaced; });
  }
  // 「X4」, or 「X4+120」 for a place between two lines.
  std::string nameAt(int family, double c) const {
    const auto& a = grid_[static_cast<std::size_t>(family)];
    if (a.empty()) return thousands(c);
    const auto it = std::min_element(a.begin(), a.end(), [&](const auto& p, const auto& q) { return std::abs(p.first - c) < std::abs(q.first - c); });
    const double d = c - it->first;
    return it->second + (std::abs(d) < kPlaced ? "" : (d > 0 ? "+" : "−") + thousands(std::abs(d)));
  }

  std::string gridNear(int family, double c) const {  // lane drawreview6: the grid line nearest, by its name only
    const auto& a = grid_[static_cast<std::size_t>(family)];
    if (a.empty()) return thousands(c);
    return std::min_element(a.begin(), a.end(), [&](const auto& p, const auto& q) { return std::abs(p.first - c) < std::abs(q.first - c); })->second;
  }

  // Whether these lines touch no word drawn before them, nor lie along a line of it.
  bool clearLines(const std::vector<Item>& lines) const {
    Box2 area;
    for (const Item& i : lines)
      for (const gp_Pnt2d& q : i.points) area.add(q);
    const auto crossed = tryPlace(lines, ground_.near(area.grown(10.0 * sp)), sp, 0.3);
    return crossed && *crossed < 6;
  }

 private:
  View& view_;
  const ViewSpec& spec_;
  gp_Trsf toLocal_;
  Box2 limit_;
  std::array<std::vector<std::pair<double, std::string>>, 2> grid_;

 public:
  const double sp, height;

 private:
  Ground ground_;
};

// A line of the foundation: along x (family 0) or y, at `c` across.
struct SillLine {
  int family = 0;
  double c = 0, lo = 1e300, hi = -1e300;
  std::vector<std::pair<double, double>> spans;  // bolts and openings along it
};

// The ways to stand beside a line on the plan at `c` across, inward first.
std::vector<Side> besides(const Sheet& s, int family, double c, double half, double normal) {
  const double mid = family == 0 ? s.middle().Y() : s.middle().X();
  const double inward = (mid > c ? 1.0 : -1.0) * normal;
  return {{inward * half, inward}, {-inward * half, -inward}};
}
Chain chainAlong(int family, double c, std::vector<double> points) {
  // along x: its side n is +y; along y: its side n is -x
  return family == 0 ? Chain{gp_Pnt2d(0, c), gp_Vec2d(1, 0), gp_Vec2d(0, 1), std::move(points)}
                     : Chain{gp_Pnt2d(c, 0), gp_Vec2d(0, 1), gp_Vec2d(-1, 0), std::move(points)};
}

// Lane precut1: 「X3・X5 通り」 for a member across, 「Y5+150」 along.
std::string signedOffset(double d) { return std::string(d >= 0 ? "+" : "−") + thousands(std::abs(d)); }
double fromAxis(const std::vector<double>& axes, double at) {
  double best = 1e300;
  for (const double a : axes)
    if (std::abs(at - a) < std::abs(best)) best = at - a;
  return best;
}
// Lane precut1: where the ▽ are (they are drawn with no figure): the usual distance from the grid line once, the others by
// name. `kinds`: the members this sheet names.
void addJointPlaces(const Document& document, const ViewSpec& spec, View& view, const Sheet& s, const std::set<std::string>& kinds, bool anyTag) {
  std::map<long long, std::set<std::string>> by;  // the distance from the nearest grid line -> the places
  std::map<long long, int> count;
  std::vector<WoodJointPlace> here;  // lane jointsize1: this plan's splices, as they are cut (WoodJointPlaces.h)
  const std::vector<WoodJointPlace> cuts = woodJointPlaces(document);
  for (const auto& [id, points] : jointMarksInMembers(document)) {
    const Object* o = document.find(id);
    if (!o || !kinds.count(attr(*o, "kind"))) continue;
    if (anyTag ? !document.isVisible(o->id) : !inScope(document, spec, *o)) continue;
    const auto b = boxOnLine(document, *o);
    if (!b) continue;
    const gp_Pnt2d p = s.uv(b->x0, b->y0, b->z1), q = s.uv(b->x1, b->y1, b->z1);
    const int family = std::abs(q.X() - p.X()) >= std::abs(q.Y() - p.Y()) ? 0 : 1;
    const double across = family == 0 ? (p.Y() + q.Y()) / 2 : (p.X() + q.X()) / 2;
    for (const JointMark& mark : points) {
      const gp_Pnt2d c = s.uv(mark.at.X(), mark.at.Y(), mark.at.Z());
      if (!s.here(c) || s.axes(family).empty()) continue;
      const double along = family == 0 ? c.X() : c.Y();
      const long long d = std::llround(fromAxis(s.axes(family), along));
      by[d].insert(s.nameAt(1 - family, across) + " 通りの " + s.nameAt(family, along));
      ++count[d];
      for (const WoodJointPlace& p : cuts)
        if (p.joint == mark.id) here.push_back(p);
    }
  }
  if (by.empty()) return;
  const auto most = std::max_element(count.begin(), count.end(), [](const auto& a, const auto& b) { return a.second < b.second; })->first;
  std::string note = "継手（▽）の位置：近い通り芯から " + signedOffset(static_cast<double>(most)) + "（＋は図の右・上）";
  std::vector<std::string> others;
  for (const auto& [d, places] : by)
    if (d != most) others.insert(others.end(), places.begin(), places.end());
  if (!others.empty()) note += "。ほか：" + joinedWords(others, 24);
  // the sills' bolts are put past the joint on the later piece (ConstructionFrame.cpp): it is the 上木; the beams' is not decided
  // Lane stdspec3, jointsize1: how they are cut, each kind with its count when there are several; the places cut otherwise by name; then what
  // is still open.
  const std::string name = anyTag ? "土台の継手" : "梁の継手", upper = woodJointsOf(document).words("beam_splice_upper");
  struct Kind {
    std::string words, from;
    std::vector<std::size_t> at;
  };
  std::vector<Kind> found;  // the building's first, then as many
  std::vector<std::size_t> own;
  std::set<std::string> conflicts, uppers;
  std::size_t without = 0, short_ = 0, noUpper = 0;
  for (std::size_t k = 0; k < here.size(); ++k) {
    const WoodJointPlace& p = here[k];
    if (!p.own.values.empty()) own.push_back(k);
    if (!p.kind.conflict.empty()) conflicts.insert(p.kind.conflict);
    if (!p.open.empty()) ++short_;
    if (const std::string u = p.joints.words("beam_splice_upper"); u.empty()) ++noUpper;
    else uppers.insert(u);
    if (p.kind.words.empty()) {
      ++without;
      continue;
    }
    const std::string from = p.kind.from == "member" ? "members" : p.kind.from;
    auto it = std::find_if(found.begin(), found.end(), [&](const Kind& f) { return f.words == p.kind.words && f.from == from; });
    if (it == found.end()) found.push_back({p.kind.words, from, {}}), it = found.end() - 1;
    it->at.push_back(k);
  }
  std::stable_sort(found.begin(), found.end(), [](const Kind& a, const Kind& b) { return (a.from == "given") != (b.from == "given") ? a.from == "given" : a.at.size() > b.at.size(); });
  if (!anyTag && uppers.empty() && !upper.empty()) uppers.insert(upper), noUpper = 0;
  std::string how = anyTag ? "。継手から 200 の所に M12 がある側の材が上木。" : "。", open;
  if (!anyTag && uppers.size() == 1 && noUpper == 0) how += "上木は " + *uppers.begin() + "。";
  else if (!anyTag && !uppers.empty()) how += "上木と下木の別は場所で違う（構造詳細図による）。";
  const bool several = found.size() > 1 || without > 0;
  if (found.size() == 1 && found[0].from == "specs" && without == 0) {
    how += name + "は 構造の仕様「継手・仕口の構造方法」による。";
  } else if (!found.empty()) {
    how += name + "は ";
    for (std::size_t k = 0; k < found.size(); ++k) {
      const Kind& f = found[k];
      how += (k > 0 ? "・" : "") + (f.from == "specs" ? std::string("構造の仕様による") : f.words) + (several ? " " + std::to_string(f.at.size()) + " か所" : std::string());
      if (f.from == "members" && (k + 1 == found.size() || found[k + 1].from != "members")) how += "（部材に選んだ継手）";
    }
    how += "。";
    if (without > 0) open = "ほか " + std::to_string(without) + " か所の継手の形";
  } else {
    open = "継手の形";
  }
  if (!own.empty()) how += "場所ごとに変えた継手 " + std::to_string(own.size()) + " か所：" + woodJointPlacesWords(here, own, 6) + "（形と寸法は構造詳細図）。";
  for (const std::string& c : conflicts) how += "要確認：" + name + "の種類が違う。" + c + "。";
  if (short_ > 0) open += (open.empty() ? "" : "・") + (short_ < here.size() ? "うち " + std::to_string(short_) + " か所の " : std::string()) + name + "の寸法";
  if (!anyTag && noUpper > 0) open += (open.empty() ? "" : "・") + std::string("上木と下木の別");
  if (!open.empty()) how += open + "は 未入力。";
  view.calculationNotes.push_back(note + how);
}

// Lane precut1: what a foundation is built by and the plan's marks do not say: the 玄関's lowered stem (its words stood outside a
// plan cut into parts and were lost), a sill that stops with nothing told of the stem, the columns with an M16 and their metal.
void addFoundationWords(const Document& document, const ViewSpec& spec, const json& manifest, const std::vector<Box3>& sills, double top,
                        std::vector<std::string>& notes, const Sheet& s) {
  struct Gap {
    int family;
    double c, lo, hi;
  };
  std::vector<Gap> told;
  std::vector<std::string> lowered;
  double usual = std::nan("");
  for (const FloorLevel& l : document.settings().levels)
    if (const std::string end = "基礎天端"; l.name.size() >= end.size() && l.name.compare(l.name.size() - end.size(), end.size(), end) == 0) usual = l.elevation;
  if (manifest.is_object() && manifest.contains("entrances") && manifest.at("entrances").is_array())
    for (const auto& e : manifest.at("entrances")) {
      if (!e.is_object() || !e.contains("from") || !e.contains("to")) continue;
      const gp_Pnt2d a = s.uv(e.at("from")[0].get<double>(), e.at("from")[1].get<double>(), top), b = s.uv(e.at("to")[0].get<double>(), e.at("to")[1].get<double>(), top);
      const int family = std::abs(b.X() - a.X()) >= std::abs(b.Y() - a.Y()) ? 0 : 1;
      const double c = family == 0 ? (a.Y() + b.Y()) / 2 : (a.X() + b.X()) / 2;
      const auto [lo, hi] = std::minmax({family == 0 ? a.X() : a.Y(), family == 0 ? b.X() : b.Y()});
      told.push_back({family, c, lo, hi});
      std::string height = "未入力";
      if (e.contains("stem_top_z") && e.at("stem_top_z").is_number()) {
        const double z = e.at("stem_top_z").get<double>(), v = z - draw::detail::framingDatumZ(document);
        height = (std::abs(v) < 0.5 ? std::string("±0") : signedOffset(v)) + (std::isnan(usual) ? std::string() : "（基礎天端より " + thousands(usual - z) + " 低い）");
      }
      lowered.push_back(s.nameAt(1 - family, c) + " 通りの " + s.nameAt(family, lo) + "〜" + s.nameAt(family, hi) + " 立上り天端 " + height);
    }
  if (!lowered.empty()) notes.push_back("玄関：土台なし・立上りを下げる：" + joinedWords(lowered) + "。高さは軸組図の高さの印と同じ ±0 から。");
  // the sills of one line, one after the other: the gap between them
  std::vector<Gap> spans;
  for (const Box3& b : sills) {
    const gp_Pnt2d p = s.uv(b.x0, b.y0, top), q = s.uv(b.x1, b.y1, top);
    const double w = std::abs(q.X() - p.X()), h = std::abs(q.Y() - p.Y());
    const int family = w >= h ? 0 : 1;
    const auto [lo, hi] = std::minmax({family == 0 ? p.X() : p.Y(), family == 0 ? q.X() : q.Y()});
    spans.push_back({family, family == 0 ? (p.Y() + q.Y()) / 2 : (p.X() + q.X()) / 2, lo, hi});
  }
  std::sort(spans.begin(), spans.end(), [](const Gap& a, const Gap& b) {
    return a.family != b.family ? a.family < b.family : std::abs(a.c - b.c) > 20.0 ? a.c < b.c : a.lo < b.lo;
  });
  // only over a door's opening: an outer line's gap, not two walls apart on one line
  Box2 all;
  for (const Gap& g : spans) all.add(g.family == 0 ? gp_Pnt2d(g.lo, g.c) : gp_Pnt2d(g.c, g.lo)), all.add(g.family == 0 ? gp_Pnt2d(g.hi, g.c) : gp_Pnt2d(g.c, g.hi));
  std::vector<std::string> open;
  for (std::size_t k = 1; k < spans.size(); ++k) {
    const Gap &a = spans[k - 1], &b = spans[k];
    if (a.family != b.family || std::abs(a.c - b.c) > 20.0 || b.lo - a.hi < 300.0 || b.lo - a.hi > 2000.0) continue;
    const bool outer = a.family == 0 ? a.c < all.y0 + 200 || a.c > all.y1 - 200 : a.c < all.x0 + 200 || a.c > all.x1 - 200;
    if (!outer) continue;
    if (std::any_of(told.begin(), told.end(), [&](const Gap& t) { return t.family == a.family && std::abs(t.c - a.c) < 200.0 && t.lo < b.lo && t.hi > a.hi; })) continue;
    open.push_back(s.nameAt(1 - a.family, a.c) + " 通りの " + s.nameAt(a.family, a.hi) + "〜" + s.nameAt(a.family, b.lo));
  }
  if (!open.empty()) notes.push_back("土台が無い所：" + joinedWords(open) + "。立上りの天端をどこまで下げるかは 未入力（基礎の生成をやり直すと、土間に合わせて下げた高さが入ります）。");
  // △
  std::map<std::string, std::string> names;
  for (const auto& m : construction::jointMethods()) names[m.mark] = m.abbreviation;
  std::map<std::string, std::vector<std::string>> metals;
  for (const auto& h : draw::detail::holdDownColumns(document)) {
    if (!h.firstStorey || !h.foot) continue;
    const gp_Pnt2d p = s.uv(h.x, h.y, top);
    if (spec.window && !s.here(p)) continue;
    metals[h.mark + " " + names[h.mark]].push_back(s.nameAt(0, p.X()) + "・" + s.nameAt(1, p.Y()));
  }
  std::string words;
  for (const auto& [mark, places] : metals) words += (words.empty() ? "" : "／") + mark + "：" + joinedWords(places, 40, "、");
  const std::string size = "M" + std::to_string(static_cast<int>(anchorSpecOf(document).holdDia));
  if (!words.empty()) notes.push_back("△（" + size + "）の柱と柱脚の金物：" + words + (words.find("×2") == std::string::npos ? "" : "（×2 は 1 本の柱に " + size + " を 2 本）") + "。" + anchorSpecOf(document).holdWords() + "。");
  // (The columns whose metal is not decided are told by the plan itself: DrawingStructMarks.cpp, lane codereview4.)
}

// Lane elevparts1: each sleeve's place and number, the distances along its stem from the nearest grid line where there is room; the
// rest (the height, the diameter, the bars, what is near) is its row in the table (pipeSleeveTable).
void addSleeveMarks(const Document& document, View& view, Sheet& s, double half) {
  struct Row {
    int family;
    double c;
    std::vector<std::pair<double, double>> at;
  };
  std::vector<Row> rows;
  struct Hole {
    int no;
    gp_Pnt2d at;
    std::vector<gp_Pnt2d> feet;
  };
  std::vector<Hole> holes;
  int shown = 0, noSize = 0, noBars = 0;
  // Lane worklist1 (例題H: 「6 か所」 and 「20 か所」 on two papers for 24 holes; 例題K: 1 and 18 for 19): the house's number, and this paper's when it has
  // only some of them; what is open is the house's, as the table's.
  const auto sleeves = pipeSleeves(document).sleeves;
  const int whole = static_cast<int>(sleeves.size());
  for (const PipeSleeve& p : sleeves) {
    noSize += p.sleeve.empty(), noBars += p.bars.empty();
    const gp_Pnt2d c = s.uv(p.at.X(), p.at.Y(), p.at.Z());
    if (!s.here(c)) continue;
    ++shown;
    std::vector<gp_Pnt2d> feet;
    if (p.upright()) {
      Item ring;
      ring.kind = Item::Kind::Arc;
      ring.pen = Pen::Visible;
      ring.centre = c, ring.radius = 1.0 * s.sp, ring.sweep = 2 * M_PI;
      s.keep({ring});
      feet = {c.Translated(gp_Vec2d(ring.radius, 0)), c.Translated(gp_Vec2d(-ring.radius, 0))};
    } else {
      const gp_Pnt2d q = s.uv(p.at.X() + p.way.X() * 1000.0, p.at.Y() + p.way.Y() * 1000.0, p.at.Z());
      gp_Vec2d d(c, q);
      d.Normalize();
      const double reach = std::max(half, p.length / 2) + 1.2 * s.sp, side = 0.6 * s.sp;
      const gp_Vec2d n(-d.Y() * side, d.X() * side);
      // the sleeve's two sides across the stem
      s.keep({segment(Pen::Visible, c.Translated(d * -reach + n), c.Translated(d * reach + n)), segment(Pen::Visible, c.Translated(d * -reach - n), c.Translated(d * reach - n))});
      feet = {c.Translated(d * reach), c.Translated(d * -reach)};
      const int family = std::abs(d.X()) > std::abs(d.Y()) ? 1 : 0;  // the stem's, across the pipe
      const double along = family == 0 ? c.X() : c.Y(), across = family == 0 ? c.Y() : c.X();
      auto row = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return r.family == family && std::abs(r.c - across) < 60.0; });
      if (row == rows.end()) rows.push_back({family, across, {}}), row = std::prev(rows.end());
      row->at.push_back({along, along});
    }
    holes.push_back({p.no, c, feet});
  }
  if (shown == 0) return;
  // Lane drawfix2 (例題H: S2・S5・S21 were on the table alone). Holes side by side, closer than a number is wide, have one mark
  // (「S4・S5」); those that found no place go first the next time, the others round them; then led out further, and with their
  // neighbours together. What still has no place is told, and check_drawing_set finds it (sleeve_not_on_plan).
  const auto numbersOf = [](const std::vector<Hole>& of) {
    std::vector<int> n;
    for (const Hole& h : of) n.push_back(h.no);
    return numbersTogether("S", n);
  };
  const auto alongHole = [](const Hole& h) {  // led out from anywhere on the hole: past the words that shut its ends in
    std::vector<gp_Pnt2d> from = h.feet;
    for (const double t : {0.5, 0.0})
      for (const gp_Pnt2d& f : h.feet) from.push_back(h.at.Translated(gp_Vec2d(h.at, f) * t));
    return from;
  };
  const auto placeRound = [&](const std::vector<Hole>& of) {
    return std::any_of(of.begin(), of.end(), [&](const Hole& h) { return s.wordsRound(alongHole(h), numbersOf(of), 14.0, 20.0); });
  };
  const auto place = [&](const std::vector<Hole>& of, double reach, int crossing) {
    return std::any_of(of.begin(), of.end(), [&](const Hole& h) {
      const std::vector<gp_Pnt2d> from = reach > 14.0 ? alongHole(h) : h.feet;
      return std::any_of(from.begin(), from.end(), [&](const gp_Pnt2d& f) { return s.words(f, numbersOf(of), reach, crossing); });
    });
  };
  const auto together = [&](std::vector<std::vector<Hole>> of, double apart) {
    for (std::size_t k = 0; k < of.size(); ++k)
      for (std::size_t j = k + 1; j < of.size();) {
        const bool near = std::any_of(of[k].begin(), of[k].end(), [&](const Hole& p) {
          return std::any_of(of[j].begin(), of[j].end(), [&](const Hole& q) { return p.at.Distance(q.at) < apart * s.sp; });
        });
        if (near) {
          of[k].insert(of[k].end(), of[j].begin(), of[j].end());
          of.erase(of.begin() + static_cast<std::ptrdiff_t>(j)), j = k + 1;
        } else {
          ++j;
        }
      }
    return of;
  };
  std::vector<std::vector<Hole>> marks;
  for (const Hole& h : holes) marks.push_back({h});
  marks = together(std::move(marks), 4.0);
  const Sheet::State before = s.state();
  std::vector<std::vector<Hole>> crowded, least = marks;
  std::vector<std::vector<Hole>> order = marks, best = marks;
  constexpr int kTries = 4;
  for (int k = 0; k <= kTries; ++k) {
    if (k == kTries) order = best;  // the one that left the fewest
    crowded.clear();
    for (const auto& m : order)
      if (!place(m, 5.0, 5) && !place(m, 14.0, 5)) crowded.push_back(m);
    if (crowded.empty() || k == kTries) break;
    if (crowded.size() < least.size()) least = crowded, best = order;
    s.back(before);
    std::vector<std::vector<Hole>> next = crowded;
    for (const auto& m : order)
      if (std::none_of(crowded.begin(), crowded.end(), [&](const auto& c) { return c.front().no == m.front().no; })) next.push_back(m);
    order = std::move(next);
  }
  crowded.erase(std::remove_if(crowded.begin(), crowded.end(), [&](const auto& m) { return place(m, 32.0, 5) || placeRound(m); }), crowded.end());
  std::vector<std::string> unnamed;
  for (const auto& m : together(std::move(crowded), 15.0)) {
    if (!place(m, 50.0, 1000)) {
      for (const Hole& h : m) unnamed.push_back("S" + std::to_string(h.no));
      continue;
    }
    for (std::size_t k = 1; k < m.size(); ++k)
      if (m[k].at.Distance(m[k - 1].at) > 4.0 * s.sp) s.keep({segment(Pen::Text, m[k - 1].at, m[k].at)});
  }
  for (const Row& r : rows)
    for (const std::vector<double>& p : nearestChains(s.axes(r.family), r.at))
      if (p.size() >= 2 && p.back() - p.front() > kPlaced)
        s.chain(chainAlong(r.family, r.c, p), besides(s, r.family, r.c, half, r.family == 0 ? 1.0 : -1.0), 2.5, half / s.sp + 14.0);
  // One line on the paper where it can be: it was one more, and the plan went on three papers for two (例題H).
  const auto count = [&](int n) { return n == 0 ? std::string("入力済み") : "未入力 " + std::to_string(n) + " か所"; };
  view.calculationNotes.push_back("S1〜：配管が基礎を貫く所（全部で " + std::to_string(whole) + " か所" + (shown < whole ? "。この紙に " + std::to_string(shown) + " か所" : "") + "）。位置・高さ・径・補強筋は表「" + pipeSleeveTable(document).title +
                                  "」（径 " + count(noSize) + "・補強筋 " + count(noBars) + "）。" +
                                  (unnamed.empty() ? std::string() : kSleevesNotNamed + joinedWords(namesTogether(unnamed), 20) + "。"));
}

// Lane elevparts1: the tops of what is laid on the ground (耐圧盤・防湿コンクリート), in the middle of the plan and in a note. The
// 土間コンクリート says its own (Drawing.cpp).
void addSurfaceTops(const Document& document, View& view, Sheet& s, const std::vector<SillLine>& lines) {
  const std::vector<SurfaceTop> tops = foundationTops(document);
  if (tops.empty()) return;
  std::optional<double> ground, floor;
  std::string floorName;
  for (const FloorLevel& l : document.settings().levels) {
    if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) ground = l.elevation;
    if (isFloorLevelName(l.name) && (!floor || l.elevation < *floor)) floor = l.elevation, floorName = levelLabel(document, l.name);
  }
  if (!ground && !floor) return;
  const auto from = [&](const std::string& name, double d) { return name + (std::abs(d) < 0.5 ? std::string("±0") : signedOffset(d)); };
  const auto height = [&](double z) {
    std::string w;
    if (ground) w = from("GL", z - *ground);
    if (floor) w += (w.empty() ? "" : "・") + from(floorName, z - *floor);
    return w;
  };
  std::string told;
  for (const SurfaceTop& t : tops) told += (told.empty() ? "" : "／") + t.name + (t.where.empty() ? "" : "（" + t.where + "）") + " " + height(t.z);
  view.calculationNotes.push_back("上端の高さ（仕上げなし）：" + told + "。");
  if (!tops.front().where.empty() || (tops.size() > 1 && tops[1].where.empty())) return;  // more than one usual height: which is where is the note's
  // Between the stems, the place nearest the middle: inside a room of the lowest storey that is no earth floor.
  std::set<std::string> earth;
  for (const EarthFloorShape& e : earthFloorsIn(document)) earth.insert(e.room);
  for (const DeepFoundation& d : deepFoundations(document)) earth.insert(d.room);
  std::vector<gp_Pnt2d> places;
  for (const RoomInfo& r : Modeler::roomsIn(document)) {
    if (!r.closed || earth.count(r.id) || r.inner.size() < 3 || (floor && std::abs(r.at.Z() - *floor) > 600.0)) continue;
    Box2 b;
    for (const gp_Pnt& p : r.inner) b.add(s.uv(p.X(), p.Y(), p.Z()));
    std::vector<gp_Pnt2d> outline;
    for (const gp_Pnt& p : r.inner) outline.push_back(s.uv(p.X(), p.Y(), p.Z()));
    for (const double fx : {0.5, 0.35, 0.65, 0.25, 0.75})
      for (const double fy : {0.5, 0.35, 0.65, 0.2, 0.8})
        if (const gp_Pnt2d p(b.x0 + (b.x1 - b.x0) * fx, b.y0 + (b.y1 - b.y0) * fy); inside(outline, p) && s.here(p) &&
            std::none_of(lines.begin(), lines.end(), [&](const SillLine& l) {
              const double across = std::abs((l.family == 0 ? p.Y() : p.X()) - l.c), along = l.family == 0 ? p.X() : p.Y();
              return across < 6.0 * s.sp && along > l.lo && along < l.hi;
            }))
          places.push_back(p);
  }
  const gp_Pnt2d middle = s.middle();
  std::stable_sort(places.begin(), places.end(), [&](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.Distance(middle) < b.Distance(middle); });
  const std::vector<std::string> words{tops.front().name + "の上端", height(tops.front().z)};
  // Last, where a 人通口's name goes on its leader (straight up, down or across from it, laid out after these).
  const double half = std::max(wordWidth(words[0], s.height), wordWidth(words[1], s.height)) * s.sp / 2 + 2.0 * s.sp;
  std::stable_partition(places.begin(), places.end(), [&](const gp_Pnt2d& p) {
    return std::none_of(view.bracingMarks.begin(), view.bracingMarks.end(), [&](const View::BracingMark& m) {
      const double dx = std::abs(m.at.X() - p.X()), dy = std::abs(m.at.Y() - p.Y());
      return m.text.find("人通口") != std::string::npos && ((dx < half && dy < 45.0 * s.sp) || (dy < 6.0 * s.sp && dx < half + 30.0 * s.sp));
    });
  });
  s.stacked(places, words);
}

void addFoundationMarks(const Document& document, const ViewSpec& spec, View& view, Sheet& s) {
  json inputs, manifest;
  for (const Object& o : document.objects())
    if (const auto f = o.attributes.find("foundation_plan"); f != o.attributes.end()) {
      const json m = json::parse(f->second, nullptr, false);
      if (m.is_object() && m.contains("inputs") && m.at("inputs").is_object()) manifest = m, inputs = m.at("inputs");
    }
  const std::string type = inputs.is_object() ? inputs.value("type", std::string("strip")) : std::string();
  const auto size = [&](const char* key) {
    return inputs.is_object() && inputs.contains(key) && inputs.at(key).is_number() ? inputs.at(key).get<double>() : 0.0;
  };
  const double stem = size("stem_width");

  std::vector<SillLine> lines;
  double top = 0;
  std::vector<gp_Pnt2d> bolts;
  std::vector<Box3> sills;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (kind != "sill" && kind != "anchor_bolt") continue;
    if (o.shape.IsNull() || !document.isVisible(o.id) || (!spec.within.empty() && o.id != spec.within && !document.isAncestor(spec.within, o.id))) continue;
    const auto b = boxOnLine(document, o);  // the foundation under it is on the line
    if (!b) continue;
    if (kind == "sill") {
      if (attr(o, "display_only") == "true") continue;
      sills.push_back(*b), top = std::max(top, b->z1);
    } else {
      bolts.push_back(s.uv((b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2, b->z1));
    }
  }
  const auto lineAt = [&](int family, double c, double tolerance) -> SillLine* {
    SillLine* best = nullptr;
    for (SillLine& l : lines)
      if (l.family == family && std::abs(l.c - c) < tolerance && (!best || std::abs(l.c - c) < std::abs(best->c - c))) best = &l;
    return best;
  };
  double half = stem / 2;
  for (const Box3& b : sills) {
    const gp_Pnt2d p = s.uv(b.x0, b.y0, top), q = s.uv(b.x1, b.y1, top);
    const Box2 r{std::min(p.X(), q.X()), std::min(p.Y(), q.Y()), std::max(p.X(), q.X()), std::max(p.Y(), q.Y())};
    const int family = r.x1 - r.x0 >= r.y1 - r.y0 ? 0 : 1;
    const double c = family == 0 ? (r.y0 + r.y1) / 2 : (r.x0 + r.x1) / 2;
    if (stem <= 0) half = std::max(half, (family == 0 ? r.y1 - r.y0 : r.x1 - r.x0) / 2);
    SillLine* l = lineAt(family, c, 20.0);
    if (!l) lines.push_back({family, c}), l = &lines.back();
    l->lo = std::min(l->lo, family == 0 ? r.x0 : r.y0), l->hi = std::max(l->hi, family == 0 ? r.x1 : r.y1);
  }
  if (lines.empty()) return;
  // Lane plainframe1: the 土台伏図 has the sills, their joints and the bolts; where the bolts, the openings and the pipes are, and
  // the concrete's widths and heights, are on the 基礎伏図.
  if (spec.foundationPart == "sill") {
    if (!bolts.empty()) view.calculationNotes.push_back("アンカーボルトの位置は基礎伏図による。");
    addFoundationWords(document, spec, manifest, sills, top, view.calculationNotes, s);
    addJointPlaces(document, spec, view, s, {"sill"}, true);
    return;
  }
  // Lane plainframe1: a bolt is not dimensioned where it stands at the one distance from a column (or a joint) the others do:
  // the rule is told once. Only the ones that do not are dimensioned.
  std::map<long long, int> offs;  // that distance -> how many
  std::vector<std::pair<gp_Pnt2d, long long>> boltOff;
  {
    std::vector<gp_Pnt2d> marks;
    for (const Object& o : document.objects()) {
      const std::string kind = attr(o, "kind");
      const auto key = o.attributes.find("frame_key");
      const bool column = kind == "column" || kind == "through_column";
      if (!column && !(kind == "joint" && key != o.attributes.end() && key->second.rfind("sill/", 0) == 0)) continue;
      const auto b = column ? boxOnLine(document, o) : boxOfObject(document, o);
      if (!b || (column && std::abs(b->z0 - top) > 300.0)) continue;
      marks.push_back(s.uv((b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2, top));
    }
    for (const gp_Pnt2d& b : bolts) {
      double near = 1e300;
      for (const gp_Pnt2d& m : marks) {
        const double du = std::abs(m.X() - b.X()), dv = std::abs(m.Y() - b.Y());
        if (std::min(du, dv) < 60.0) near = std::min(near, std::max(du, dv));
      }
      const long long off = near < 1e299 ? std::llround(near / 5.0) * 5 : -1;
      boltOff.push_back({b, off});
      if (off >= 0) ++offs[off];
    }
  }
  const long long usualOff = offs.empty() ? -1 : std::max_element(offs.begin(), offs.end(), [](const auto& a, const auto& b) { return a.second < b.second; })->first;
  for (const auto& [b, off] : boltOff) {
    if (off >= 0 && off == usualOff) continue;
    SillLine* best = nullptr;
    double least = 60.0;
    for (SillLine& l : lines) {
      const double along = l.family == 0 ? b.X() : b.Y(), across = std::abs((l.family == 0 ? b.Y() : b.X()) - l.c);
      if (along < l.lo || along > l.hi || across >= least) continue;
      least = across, best = &l;
    }
    if (best && usualOff >= 0) {  // as far from a grid line (a sill that meets this one is on it)
      const double along = best->family == 0 ? b.X() : b.Y();
      const auto axes = s.axes(best->family);
      if (std::any_of(axes.begin(), axes.end(), [&](double a) { return std::abs(std::abs(a - along) - static_cast<double>(usualOff)) < 2.5; })) continue;
    }
    if (best) best->spans.push_back({best->family == 0 ? b.X() : b.Y(), best->family == 0 ? b.X() : b.Y()});
  }
  int passages = 0;
  if (manifest.is_object())
    for (const auto& p : foundationPassageRows(manifest)) {
      if (!p.is_object() || !p.contains("at") || !p.at("at").is_array() || p.at("at").size() != 2 || !p.contains("along")) continue;
      const double w = p.value("width", 600.0), x = p.at("at")[0].get<double>(), y = p.at("at")[1].get<double>();
      const double dx = p.at("along")[0].get<double>(), dy = p.at("along")[1].get<double>();
      const gp_Pnt2d a = s.uv(x - dx * w / 2, y - dy * w / 2, top), b = s.uv(x + dx * w / 2, y + dy * w / 2, top);
      const int family = std::abs(b.X() - a.X()) >= std::abs(b.Y() - a.Y()) ? 0 : 1;
      if (SillLine* l = lineAt(family, family == 0 ? (a.Y() + b.Y()) / 2 : (a.X() + b.X()) / 2, 200.0)) {
        const auto [from, to] = std::minmax({family == 0 ? a.X() : a.Y(), family == 0 ? b.X() : b.Y()});
        l->spans.push_back({from, to}), ++passages;
      }
    }

  // The stem's and the footing's widths, across an outer line and an inner one, first: they have few places.
  const bool strip = type == "strip";
  const double footing = strip ? size("footing_width") : 0.0;
  Box2 all;
  for (const SillLine& l : lines) all.add(l.family == 0 ? gp_Pnt2d(l.lo, l.c) : gp_Pnt2d(l.c, l.lo)), all.add(l.family == 0 ? gp_Pnt2d(l.hi, l.c) : gp_Pnt2d(l.c, l.hi));
  const auto isOuter = [&](const SillLine& l) {
    return l.family == 0 ? l.c < all.y0 + 200 || l.c > all.y1 - 200 : l.c < all.x0 + 200 || l.c > all.x1 - 200;
  };
  std::vector<const SillLine*> inners;  // the longest first
  for (const bool outer : {true, false}) {
    std::vector<const SillLine*> order;
    for (const SillLine& l : lines)
      if (isOuter(l) == outer) order.push_back(&l);
    std::sort(order.begin(), order.end(), [](const SillLine* a, const SillLine* b) { return a->hi - a->lo > b->hi - b->lo; });
    if (!outer) inners = order;
    if (stem <= 0 || (!outer && size("inner_stem_width") > 0)) continue;
    std::vector<double> across{-stem / 2, stem / 2};
    if (footing > stem) across = {-footing / 2, -stem / 2, stem / 2, footing / 2};
    bool done = false;
    for (const SillLine* l : order) {
      for (const double f : {0.38, 0.62, 0.3, 0.7, 0.22, 0.78, 0.45, 0.55, 0.15, 0.85}) {
        const double at = l->lo + (l->hi - l->lo) * f;
        std::vector<double> points;
        for (const double t : across) points.push_back(l->c + t);
        // across the line: a chain the other way, standing on the footing itself
        if (s.chain(chainAlong(1 - l->family, at, points), {{0.0, 1.0}, {0.0, -1.0}}, 0.0, 3.0)) {
          done = true;
          break;
        }
      }
      if (done) break;
    }
  }

  // The bolts and the openings, from the nearest grid line.
  std::vector<std::string> noPlace;
  int placed = 0;
  for (const SillLine& l : lines) {
    if (l.spans.empty()) continue;
    const std::vector<double> starts = s.axes(l.family);
    if (starts.empty()) continue;
    for (std::vector<double> p : nearestChains(starts, l.spans)) {
      for (const double a : starts)  // a grid line between is named by the chain too
        if (a > p.front() + kSame && a < p.back() - kSame &&
            std::none_of(l.spans.begin(), l.spans.end(), [&](const auto& w) { return a > w.first + kSame && a < w.second - kSame; }))
          p.push_back(a);
      std::sort(p.begin(), p.end());
      p.erase(std::unique(p.begin(), p.end(), [](double a, double b) { return std::abs(a - b) < kSame; }), p.end());
      if (p.size() < 2) continue;
      const double mid = (p.front() + p.back()) / 2;
      if (!s.here(l.family == 0 ? gp_Pnt2d(mid, l.c) : gp_Pnt2d(l.c, mid))) continue;
      const double reach = std::max(half, footing / 2);
      std::vector<Side> sides = besides(s, l.family, l.c, half, l.family == 0 ? 1.0 : -1.0);
      if (s.chain(chainAlong(l.family, l.c, p), sides, 2.5, reach / s.sp + 14.0)) {
        ++placed;
        continue;
      }
      std::string where;
      for (const auto& [from, to] : l.spans)
        if (from >= p.front() - kSame && to <= p.back() + kSame)
          where += (where.empty() ? "" : "、") + s.nameAt(l.family, from) + (to - from > kSame ? "〜" + s.nameAt(l.family, to) : std::string());
      noPlace.push_back(s.nameAt(1 - l.family, l.c) + " 通りの " + where);
    }
  }
  auto& notes = view.calculationNotes;
  if (usualOff >= 0)
    notes.push_back("アンカーボルト ○：" + anchorSpecOf(document).sillWords() + "。柱・土台の継手・通り芯から " + std::to_string(usualOff) +
                    (placed > 0 ? " （違う所は図の寸法）" : " ") + "、間隔 2,700 以下。" + (view.symbols.count("hold_down_anchor") ? "△は柱の脇。" : ""));
  else if (placed > 0)
    notes.push_back("アンカーボルト ○：" + anchorSpecOf(document).sillWords() + "。位置は図の寸法。");  // (short: a longer note takes the plan's room and parts it over more sheets; the △ bolts' values are with their columns above)
  if (!noPlace.empty()) notes.push_back("寸法を書く場所が無い所の位置：" + joinedWords(noPlace, 20));
  std::string widths;
  if (stem > 0) widths = "立上り幅 " + thousands(stem);
  if (const double w = size("inner_stem_width"); w > 0) widths += "（内部 " + thousands(w) + "）";
  if (footing > 0) widths += "・底盤幅 " + thousands(footing) + "（立上りの両側へ " + thousands((footing - stem) / 2) + "）厚 " + thousands(size("footing_thickness"));
  if (type == "mat") {
    widths += "・耐圧盤 厚 " + thousands(size("slab_thickness"));
    if (size("edge_width") > 0) widths += "・外周の底の幅 " + thousands(size("edge_width"));
  }
  if (!widths.empty()) notes.push_back("基礎の幅（特記の無い所は全部同じ）：" + widths + (construction::anyOuterTimber(document) ? "。立上りは通り芯が中心。" : "。立上りは土台の芯が中心。"));
  for (std::string& note : deepFoundationNotes(document)) notes.push_back(std::move(note));  // lane refbuild6
  addSurfaceTops(document, view, s, lines);  // lane elevparts1

  addFoundationWords(document, spec, manifest, sills, top, notes, s);  // lane precut1

  // Lane elevparts1: the pipes that go through the stems and the slab (base501 told them in a note), numbered as in their table.
  addSleeveMarks(document, view, s, half);
  if (spec.foundationPart.empty()) addJointPlaces(document, spec, view, s, {"sill"}, true);  // lane plainframe1: else on the 土台伏図

  // F1 on an inner stem too: the same section, or its own figure beside it.
  // Lane refbuild6: F2 on a side of a place dug down (its own section), where F1 is not.
  const std::vector<DeepFoundation> dug = deepFoundations(document);
  const auto dugAt = [&](const gp_Pnt2d& p, bool sloped) {
    const gp_Pnt o = s.world(p);
    return onDeepEdge(dug, o.X(), o.Y(), sloped);
  };
  // Lane digdetail1: a side dug down inside the house with no sill over it has F2 too (after those with one).
  std::vector<SillLine> sides;
  for (const DeepFoundation& d : dug)
    for (std::size_t i = 0; i < d.outline.size(); ++i) {
      const gp_Pnt &p = d.outline[i], &q = d.outline[(i + 1) % d.outline.size()];
      const gp_Pnt2d a = s.uv(p.X(), p.Y(), p.Z()), b = s.uv(q.X(), q.Y(), q.Z());
      const int family = std::abs(a.Y() - b.Y()) < kSame ? 0 : std::abs(a.X() - b.X()) < kSame ? 1 : 2;
      if (family == 2) continue;
      SillLine l;
      l.family = family, l.c = family == 0 ? a.Y() : a.X();
      l.lo = family == 0 ? std::min(a.X(), b.X()) : std::min(a.Y(), b.Y()), l.hi = family == 0 ? std::max(a.X(), b.X()) : std::max(a.Y(), b.Y());
      const bool sill = std::any_of(lines.begin(), lines.end(), [&](const SillLine& o) {
        return o.family == l.family && std::abs(o.c - l.c) < 60.0 && std::min(o.hi, l.hi) - std::max(o.lo, l.lo) > 60.0;
      });
      if (!sill && !isOuter(l)) sides.push_back(std::move(l));
    }
  std::vector<const SillLine*> stepped = inners;
  for (const SillLine& l : sides) stepped.push_back(&l);
  for (const bool step : {false, true})
    for (const SillLine* inner : step ? stepped : inners) {
      if ((type != "strip" && type != "mat") || (step && dug.empty())) break;
      // Lane drawreview6 (例題H S-09・S-10): a べた基礎's F1 has the 根入れ部 under it, which is the outer stems' only.
      const bool own = size("inner_stem_width") > 0 || size("inner_stem_height") > 0 || (type == "mat" && size("edge_depth") > 0);
      const std::string mark = step ? draw::detail::deepStemMark(document) : own ? draw::detail::innerStemMark(document) : std::string("F1");  // lane plainframe1: a mark per section
      bool done = false;
      for (const double f : {0.5, 0.42, 0.58, 0.33, 0.67, 0.25, 0.75}) {
        const double at = inner->lo + (inner->hi - inner->lo) * f;
        if (std::any_of(inner->spans.begin(), inner->spans.end(), [&](const auto& p) { return p.second - p.first > kSame && at > p.first - 60.0 && at < p.second + 60.0; }))
          continue;  // lane drawreview6: not through a 人通口, where there is no stem
        const auto P = [&](double along, double across) {
          return inner->family == 0 ? gp_Pnt2d(along, inner->c + across) : gp_Pnt2d(inner->c + across, along);
        };
        if (!dug.empty() && dugAt(P(at, 0), !step) != step) continue;
        const double edge = std::max(half, footing / 2);
        std::vector<Item> cut{segment(Pen::Cut, P(at, -edge - 2.5 * s.sp), P(at, -edge - 0.5 * s.sp)),
                              segment(Pen::Cut, P(at, edge + 0.5 * s.sp), P(at, edge + 2.5 * s.sp))};
        if (!s.within(cut)) continue;
        if (!s.clearLines(cut)) continue;  // on a dimension's words or line
        const gp_Pnt2d foot = P(at, edge + 2.5 * s.sp);
        if (!s.words(foot, mark, 6.0)) continue;
        s.keep(std::move(cut));
        view.symbols.insert(step ? "foundation_section_mark_2" : "foundation_section_mark");
        done = true;
        break;
      }
      if (done) break;
    }
  if (!earthFloorsIn(document).empty())
    notes.push_back("土間まわり（立上りと土間コンクリートの取り合い）の断面は F1 に含みません：取り合いの納まりは 未入力。土間の厚さ・天端は図の値。");

  // A porch's or an outdoor step's own footing, when none is given.
  if (!inputs.is_object() || !inputs.contains("porch_footings")) {
    std::vector<std::string> names;
    for (const PorchInfo& p : porchesIn(document)) {
      const Object* o = document.find(p.id);
      if (!o || !document.isVisible(o->id)) continue;
      const std::string name = p.name.empty() ? std::string("ポーチ・外の段") : p.name;
      names.push_back(name + "（" + s.nameAt(0, s.uv(p.face.X(), p.face.Y(), top).X()) + "・" + s.nameAt(1, s.uv(p.face.X(), p.face.Y(), top).Y()) + " の外）");
    }
    if (!names.empty()) notes.push_back("ポーチ・勝手口の段の基礎：未入力（描いていません）：" + joinedWords(names));
  }
}

struct Beam {
  std::string id, kind, name;
  Box2 r;         // on the plan
  double z0, z1;
  int family;     // 0 along u
  double line = 0;  // across: the line it belongs to (lane outerdefault1)
  double lo() const { return family == 0 ? r.x0 : r.y0; }
  double hi() const { return family == 0 ? r.x1 : r.y1; }
  double c() const { return family == 0 ? (r.y0 + r.y1) / 2 : (r.x0 + r.x1) / 2; }
  double half() const { return (family == 0 ? r.y1 - r.y0 : r.x1 - r.x0) / 2; }
};
std::vector<Beam> beamsOf(const Document& document, const ViewSpec& spec, const Sheet& s, const std::map<std::string, std::string>& kinds) {
  std::vector<Beam> out;
  for (const Object& o : document.objects()) {
    const auto kind = kinds.find(attr(o, "kind"));
    if (kind == kinds.end() || attr(o, "display_only") == "true" || !inScope(document, spec, o)) continue;
    const auto b = boxOfObject(document, o);
    if (!b) continue;
    const gp_Pnt2d p = s.uv(b->x0, b->y0, b->z1), q = s.uv(b->x1, b->y1, b->z1);
    Beam m{o.id, kind->first, kind->second, {std::min(p.X(), q.X()), std::min(p.Y(), q.Y()), std::max(p.X(), q.X()), std::max(p.Y(), q.Y())}, b->z0, b->z1, 0};
    const double w = m.r.x1 - m.r.x0, h = m.r.y1 - m.r.y0;
    if (std::max(w, h) < 1.5 * std::min(w, h)) continue;  // slanted (its box says nothing), or a block
    m.family = w >= h ? 0 : 1;
    const Box3 on = boxOnLine(document, o).value_or(*b);
    const gp_Pnt2d c = s.uv((on.x0 + on.x1) / 2, (on.y0 + on.y1) / 2, on.z1);
    m.line = m.family == 0 ? c.Y() : c.X();
    out.push_back(std::move(m));
  }
  return out;
}

// B-14: a beam that ends in the width of one running on past it is cut at that one's side: which goes over which is read.
struct Cut {
  Box2 band;  // the part of the losing beam inside the other, its sides included
};
std::vector<Cut> crossingsOf(const std::vector<Beam>& beams, std::vector<std::pair<double, double>>& bothRun) {
  std::vector<Cut> cuts;
  // Whether a beam of `like`'s line reaches the place `at` along it and goes on to the side `way` (none: 0) of it.
  const auto reaches = [&](const Beam& like, double at, double way) {
    return std::any_of(beams.begin(), beams.end(), [&](const Beam& b) {
      return b.family == like.family && std::abs(b.c() - like.c()) < kPlaced && b.z1 > like.z0 + 1 && b.z0 < like.z1 - 1 && b.lo() < at + 1 &&
             b.hi() > at - 1 && (way > 0 ? b.hi() > at + b.half() + 1 : b.lo() < at - b.half() - 1);
    });
  };
  for (const Beam& l : beams)
    for (const Beam& w : beams) {
      if (l.family == w.family || l.z1 <= w.z0 + 1 || l.z0 >= w.z1 - 1) continue;
      if (l.c() < w.lo() - 1 || l.c() > w.hi() + 1) continue;
      const double a = w.c() - w.half(), b = w.c() + w.half();  // the other's sides
      const bool whole = w.lo() < l.c() - l.half() - 1 && w.hi() > l.c() + l.half() + 1;
      const bool startIn = l.lo() > a - 1 && l.lo() < b - 1, endIn = l.hi() > a + 1 && l.hi() < b + 1;
      if (startIn == endIn) {
        if (whole && l.family == 0 && l.lo() < a - 1 && l.hi() > b + 1) bothRun.push_back({w.line, l.line});
        continue;
      }
      // The other runs on in one piece; or in pieces meeting here (a 胴差 jointed on its column) with nothing of this
      // beam's line going on past it. Else (a corner, four ends at a column) the model does not say.
      if (!whole && !(reaches(w, l.c(), 1.0) && reaches(w, l.c(), -1.0) && !reaches(l, w.c(), startIn ? -1.0 : 1.0))) continue;
      const double t = 0.6;
      cuts.push_back({l.family == 0 ? Box2{a + t, l.c() - l.half() - t, b - t, l.c() + l.half() + t}
                                    : Box2{l.c() - l.half() - t, a + t, l.c() + l.half() + t, b - t}});
    }
  return cuts;
}
void cutLines(const std::vector<Cut>& cuts, View& view) {
  if (cuts.empty()) return;
  std::vector<Item> kept;
  kept.reserve(view.items.size());
  for (Item& i : view.items) {
    const bool line = i.kind == Item::Kind::Line && i.points.size() == 2 && (i.pen == Pen::Visible || i.pen == Pen::Hidden);
    if (!line) {
      kept.push_back(std::move(i));
      continue;
    }
    const gp_Pnt2d a = i.points[0], b = i.points[1];
    const bool flat = std::abs(a.Y() - b.Y()) < 0.1, upright = std::abs(a.X() - b.X()) < 0.1;
    if (!flat && !upright) {
      kept.push_back(std::move(i));
      continue;
    }
    std::vector<std::pair<double, double>> gone;
    double from = flat ? std::min(a.X(), b.X()) : std::min(a.Y(), b.Y());
    const double to = flat ? std::max(a.X(), b.X()) : std::max(a.Y(), b.Y()), at = flat ? a.Y() : a.X();
    for (const Cut& c : cuts) {
      const double c0 = flat ? c.band.y0 : c.band.x0, c1 = flat ? c.band.y1 : c.band.x1;
      const double s0 = flat ? c.band.x0 : c.band.y0, s1 = flat ? c.band.x1 : c.band.y1;
      if (at > c0 && at < c1 && s0 < to && s1 > from) gone.push_back({s0, s1});
    }
    if (gone.empty()) {
      kept.push_back(std::move(i));
      continue;
    }
    std::sort(gone.begin(), gone.end());
    const auto put = [&](double p, double q) {
      if (q - p < 2.0) return;
      Item part = i;
      part.points = flat ? std::vector<gp_Pnt2d>{{p, at}, {q, at}} : std::vector<gp_Pnt2d>{{at, p}, {at, q}};
      kept.push_back(std::move(part));
    };
    for (const auto& [p, q] : gone) {
      put(from, p);
      from = std::max(from, q);
    }
    put(from, to);
  }
  view.items = std::move(kept);
}

void addFloorTops(const Document& document, const std::vector<Beam>& beams, View& view, Sheet& s) {
  // the tops, the most common first; the others by themselves
  std::map<std::string, std::map<long long, std::vector<const Beam*>>> tops;  // by the member's name
  for (const Beam& b : beams) tops[b.name][std::llround(b.z1)].push_back(&b);
  std::map<std::string, std::vector<std::string>> usual;  // the height -> the names
  std::vector<std::string> others;
  for (const auto& [name, rows] : tops) {
    const auto most = std::max_element(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second.size() < b.second.size(); });
    const std::string words = heightFromFloor(document, static_cast<double>(most->first));
    if (words.empty()) return;
    usual[words].push_back(name);
    for (const auto& [z, members] : rows) {
      if (z == most->first) continue;
      for (const Beam* b : members) {
        const gp_Pnt2d mid((b->r.x0 + b->r.x1) / 2, (b->r.y0 + b->r.y1) / 2);
        if (!s.here(mid)) continue;
        // Lane precut1: whose it is (several beams meet where it is written: 例題F X4・Y5).
        const std::string own = s.nameAt(b->family == 0 ? 1 : 0, b->line) + " 通りの" + name + " 天端 " + heightFromFloor(document, static_cast<double>(z));
        if (!s.words(mid, own, 12.0))
          others.push_back(own + "（" + s.nameAt(b->family, b->lo()) + "〜" + s.nameAt(b->family, b->hi()) + "）");
      }
    }
  }
  std::string note;
  for (const auto& [height, names] : usual) note += (note.empty() ? "" : "　") + joinedWords(names) + " " + height;
  if (!note.empty()) view.calculationNotes.push_back("天端の高さ（図に書いてある所のほか）：" + note + "。");
  if (!others.empty()) view.calculationNotes.push_back("天端の高さが違う材：" + joinedWords(others));
}

// Lane precut1: two members of one line that meet end to end where neither a column, nor a beam running on through, nor a beam
// under them holds the ends: cut as the marks' table says, they fall. (A joint of the model, ▽, is another matter: 継手.)
void addLooseEnds(const Document& document, const std::vector<Beam>& beams, View& view, const Sheet& s) {
  struct Post { double x, y, half, z0, z1; };
  std::vector<Post> posts;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if ((kind != "column" && kind != "through_column") || attr(o, "display_only") == "true") continue;
    const auto b = boxOfObject(document, o);
    if (!b) continue;
    const gp_Pnt2d c = s.uv((b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2, b->z0);
    posts.push_back({c.X(), c.Y(), std::max(b->x1 - b->x0, b->y1 - b->y0) / 2, b->z0, b->z1});
  }
  std::map<std::string, std::set<std::pair<long long, long long>>> loose;  // the members' name -> (the line, the place along it)
  std::map<std::pair<std::string, std::pair<long long, long long>>, std::string> words;
  for (const Beam& a : beams)
    for (const Beam& b : beams) {
      if (&a == &b || a.family != b.family || a.kind != b.kind || std::abs(a.c() - b.c()) > kPlaced || std::abs(a.z1 - b.z1) > kPlaced) continue;
      if (std::abs(a.hi() - b.lo()) > kPlaced || a.lo() > b.lo()) continue;
      const double at = a.hi(), under = std::min(a.z0, b.z0);
      const gp_Pnt2d p = a.family == 0 ? gp_Pnt2d(at, a.c()) : gp_Pnt2d(a.c(), at);
      if (!s.here(p)) continue;
      // a column up to them (its tenon or a gap of some millimetres aside), or one that runs through
      if (std::any_of(posts.begin(), posts.end(), [&](const Post& c) {
            return std::abs(c.x - p.X()) < c.half + a.half() && std::abs(c.y - p.Y()) < c.half + a.half() && c.z0 < under - 1 && c.z1 > under - 30;
          }))
        continue;
      if (std::any_of(beams.begin(), beams.end(), [&](const Beam& w) {
            const double on = w.family == a.family ? at : a.c();
            if (w.lo() > on - a.half() - 1 || w.hi() < on + a.half() + 1) return false;
            if (w.family == a.family) return std::abs(w.c() - a.c()) < a.half() + w.half() && std::abs(w.z1 - under) < 30;  // the one they lie on
            return std::abs(w.c() - at) < w.half() + a.half() && w.z1 > under - 30 && w.z0 < a.z1 - 1;                         // the one they go into
          }))
        continue;
      const std::pair<long long, long long> place{(a.family == 0 ? 1 : -1) * std::llround(a.c() / 10), std::llround(at / 10)};
      loose[a.name].insert(place);
      words[{a.name, place}] = s.nameAt(1 - a.family, a.line) + " 通りの " + s.nameAt(a.family, at);
    }
  for (const auto& [name, places] : loose) {
    std::vector<std::string> said;
    for (const auto& p : places) said.push_back(words[{name, p}]);
    view.calculationNotes.push_back("要確認（このままでは納まりません）：" + name + "の端どうしが、下に柱も受ける梁も無い所で突き付けになっている（" + joinedWords(said, 16, "、") +
                                    "）。1 本に通すか、柱の近くで継ぐか、決めてください（部材符号表の長さ・本数は切れたままの数）。");
  }
}

// The level members a 伏図 is read by, with their names.
const std::map<std::string, std::string>& levelMembers(const std::string& preset) {
  static const std::map<std::string, std::string> kUpper = {{"rim_beam", "胴差"}, {"floor_beam", "床梁"}};
  static const std::map<std::string, std::string> kFirst = {{"sill", "土台"}, {"floor_girder", "大引"}};
  static const std::map<std::string, std::string> kRoof = {{"eave_beam", "桁"}, {"roof_beam", "小屋梁"}};
  return preset == "second_floor" ? kUpper : preset == "roof" ? kRoof : kFirst;
}

// The columns of the storey over this floor (its beams' or sills' tops at `top`) that stand off the grid lines, along the wall
// line they are on (lane sitefix2: the second storey's; lane precut1: the first's, on the 1階床伏図).
void addColumnPlaces(const Document& document, const ViewSpec& spec, View& view, Sheet& s, double top, bool upper) {
  std::map<std::pair<int, long long>, std::pair<double, std::vector<std::pair<double, double>>>> rows;  // (along, across) -> its columns
  double half = 60.0;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if ((kind != "column" && (upper || kind != "through_column")) || attr(o, "display_only") == "true" || (!spec.within.empty() && o.id != spec.within && !document.isAncestor(spec.within, o.id)) || !document.isVisible(o.id)) continue;
    const auto b = boxOfObject(document, o);
    if (!b || std::abs(b->z0 - top) > 300.0) continue;
    const gp_Pnt at0 = gp_Pnt((b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2, b->z0).Transformed(construction::toLine(document, o));  // lane outerface1: a corner's, set to the others' faces, is on its lines
    const gp_Pnt2d c = s.uv(at0.X(), at0.Y(), at0.Z());
    half = std::max(half, std::max(b->x1 - b->x0, b->y1 - b->y0) / 2);
    for (const int family : {0, 1}) {
      const double at = family == 0 ? c.X() : c.Y(), across = family == 0 ? c.Y() : c.X();
      if (s.onAxis(family, at)) continue;
      auto& row = rows[{family, std::llround(across)}];
      row.first = across;
      row.second.push_back({at, at});
    }
  }
  std::vector<std::string> noPlace;
  bool any = false;
  for (const auto& [key, row] : rows)
    for (const auto& p : nearestChains(s.axes(key.first), row.second)) {
      const double mid = (p.front() + p.back()) / 2;
      if (!s.here(key.first == 0 ? gp_Pnt2d(mid, row.first) : gp_Pnt2d(row.first, mid))) continue;
      any = true;
      if (s.chain(chainAlong(key.first, row.first, p), besides(s, key.first, row.first, half + 0.6 * s.sp, key.first == 0 ? 1.0 : -1.0), 2.0, 14.0)) continue;
      for (const auto& c : row.second)
        if (c.first >= p.front() - kSame && c.first <= p.back() + kSame) noPlace.push_back(s.nameAt(1 - key.first, row.first) + " 通りの " + s.nameAt(key.first, c.first));
    }
  if (any) view.calculationNotes.push_back((upper ? std::string("通り芯から外れた 2 階の柱（二重の□）") : std::string("通り芯から外れた 1 階の柱（□）")) + "は、近い通り芯からの寸法を書いています。" +
                                           (noPlace.empty() ? std::string() : "書く場所が無い柱：" + joinedWords(noPlace, 20)));
}

// Lane precut1: a member's mark written over the sign of its own joint blanks it: put beside it along the member instead, where
// the member still goes on (its words are on its middle; a joint 150 past a grid line is often right there).
void marksOffJoints(View& view, const std::vector<gp_Pnt2d>& joints, double sp, double height) {
  // the sheet's own search for a place on a member keeps off these too, as off the columns' marks (docs/467 §5)
  for (const gp_Pnt2d& j : joints) view.markBoxes.push_back({j.Translated(gp_Vec2d(-0.6 * sp, -0.6 * sp)), j.Translated(gp_Vec2d(0.6 * sp, 0.6 * sp))});
  for (View::MemberMark& m : view.members) {
    if (m.body.empty()) continue;
    Box2 body;
    for (const gp_Pnt2d& p : m.body) body.add(p);
    const bool flat = body.x1 - body.x0 >= body.y1 - body.y0;
    const double lo = flat ? body.x0 : body.y0, hi = flat ? body.x1 : body.y1;
    // the words lie level: long along a level member, their height along an upright one
    const double clear = (flat ? wordWidth(m.text.substr(0, m.text.find(' ')) + " 240", height) / 2 + 1.5 : height + 1.0) * sp;
    std::vector<double> on;
    for (const gp_Pnt2d& j : joints)
      if (body.grown(1.0).has(j)) on.push_back(flat ? j.X() : j.Y());
    const auto free = [&](double t) { return t > lo + clear && t < hi - clear && std::none_of(on.begin(), on.end(), [&](double j) { return std::abs(j - t) < clear - 1e-6; }); };
    const double at = flat ? m.at.X() : m.at.Y();
    if (std::none_of(on.begin(), on.end(), [&](double j) { return std::abs(j - at) < clear - 1e-6; })) continue;
    std::optional<double> best;
    for (const double j : on)
      for (const double t : {j - clear, j + clear})
        if (free(t) && (!best || std::abs(t - at) < std::abs(*best - at))) best = t;
    if (best) flat ? m.at.SetX(*best) : m.at.SetY(*best);
  }
}

// Lane precut1: the ▽ of this 伏図's members, and the joints it has no ▽ for (根太・垂木・隅木・谷木・登り梁).
void addPlanJoints(const Document& document, const ViewSpec& spec, View& view, const Sheet& s) {
  static const std::set<std::string> kSigned{"floor_girder", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "ridge", "purlin"};
  addJointPlaces(document, spec, view, s, kSigned, false);
  std::vector<gp_Pnt2d> signs;
  for (const auto& [id, points] : jointsInMembers(document))
    if (const Object* o = document.find(id); o && kSigned.count(attr(*o, "kind")) && inScope(document, spec, *o))
      for (const gp_Pnt& j : points) signs.push_back(s.uv(j.X(), j.Y(), j.Z()));
  marksOffJoints(view, signs, s.sp, s.height);
  std::map<std::string, std::set<std::string>> slight;  // the role's name -> the lines its joints are over
  for (const auto& [id, points] : jointsInMembers(document)) {
    const Object* o = document.find(id);
    if (!o || !inScope(document, spec, *o)) continue;
    const std::string kind = attr(*o, "kind");
    // Lane codereview2: the 隅木・谷木・登り梁 too: the 接合金物の一覧 sends the reader to this note.
    static const std::map<std::string, std::string> kUnsigned{{"joist", "根太"}, {"rafter", "垂木"}, {"hip_rafter", "隅木"}, {"valley_rafter", "谷木"}, {"sloped_beam", "登り梁"}};
    const auto role = kUnsigned.find(kind);
    if (role == kUnsigned.end()) continue;
    const bool slanted = kind == "hip_rafter" || kind == "valley_rafter";  // along no grid line: its place both ways
    const auto b = boxOfObject(document, *o);
    if (!b) continue;
    const gp_Pnt2d p = s.uv(b->x0, b->y0, b->z1), q = s.uv(b->x1, b->y1, b->z1);
    const int family = std::abs(q.X() - p.X()) >= std::abs(q.Y() - p.Y()) ? 0 : 1;
    for (const gp_Pnt& j : points) {
      const gp_Pnt2d c = s.uv(j.X(), j.Y(), j.Z());
      if (s.here(c)) slight[role->second].insert(slanted ? s.nameAt(0, c.X()) + "・" + s.nameAt(1, c.Y()) : s.nameAt(family, family == 0 ? c.X() : c.Y()));
    }
  }
  for (const auto& [name, places] : slight)
    view.calculationNotes.push_back(name + "の継手（印は描いていない）：" + joinedWords({places.begin(), places.end()}, 16) + " の上。");
}

// Lane precut1: the 火打梁 are slanted: the two ends of its centre line from the grid lines' crossing of its corner.
void addCornerBraces(const Document& document, const ViewSpec& spec, View& view, const Sheet& s) {
  std::map<std::pair<long long, long long>, std::vector<std::string>> by;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "horizontal_brace" || attr(o, "display_only") == "true" || !inScope(document, spec, o)) continue;
    const auto b = boxOfObject(document, o);
    if (!b || s.axes(0).empty() || s.axes(1).empty()) continue;
    const gp_Pnt2d p = s.uv(b->x0, b->y0, b->z1), q = s.uv(b->x1, b->y1, b->z1), c((p.X() + q.X()) / 2, (p.Y() + q.Y()) / 2);
    if (!s.here(c)) continue;
    // its box is its length and its width along both ways (45°): the half of its centre line along an axis
    const double side = std::abs(q.X() - p.X()), other = std::abs(q.Y() - p.Y());
    std::array<double, 2> low{1e300, 1e300}, high{-1e300, -1e300};  // its corners along the two diagonals
    const TopoDS_Shape shape = document.worldShape(o);
    for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) {
      const gp_Pnt w = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
      const gp_Pnt2d f = s.uv(w.X(), w.Y(), w.Z());
      const std::array<double, 2> along{(f.X() + f.Y()) / std::sqrt(2.0), (f.X() - f.Y()) / std::sqrt(2.0)};
      for (std::size_t k = 0; k < 2; ++k) low[k] = std::min(low[k], along[k]), high[k] = std::max(high[k], along[k]);
    }
    const double width = std::min(high[0] - low[0], high[1] - low[1]);
    const double half = (side - width / std::sqrt(2.0)) / 2;
    if (width <= 0 || half <= 0 || std::abs(side - other) > 2.0) continue;
    // the corner: the crossing the brace's two ends are square to
    std::optional<std::pair<double, double>> corner;
    double least = 1e300;
    for (const double x : s.axes(0))
      for (const double y : s.axes(1)) {
        const double off = std::max(std::abs(std::abs(x - c.X()) - half), std::abs(std::abs(y - c.Y()) - half));
        if (off < least) least = off, corner = std::make_pair(x, y);
      }
    if (!corner || least > 200.0) continue;
    const auto reach = [&](double at, double middle) { return std::llround(std::abs(middle - at) + half); };
    by[{reach(corner->first, c.X()), reach(corner->second, c.Y())}].push_back(s.nameAt(0, corner->first) + "・" + s.nameAt(1, corner->second));
  }
  std::vector<std::string> words;
  for (const auto& [d, corners] : by)
    words.push_back("隅から X 方向 " + thousands(static_cast<double>(d.first)) + "・Y 方向 " + thousands(static_cast<double>(d.second)) + "（隅：" + joinedWords(corners, 16, "、") + "）");
  if (!words.empty()) view.calculationNotes.push_back(std::string(spec.framingPreset == "foundation" || spec.framingPreset == "first_floor" ? "火打土台" : "火打梁") + "の芯の両端（通り芯の交点から）：" + joinedWords(words, 6, "、") + "。");
}

// Lane precut1: the 床下点検口 on the 1階床伏図 (the floor framing is cut for it), and what runs under its middle.
void addFloorHatches(const Document& document, View& view, Sheet& s) {
  std::vector<std::string> places;  // (what it cuts: SiteFitPlaces.cpp hatch_over_framing)
  Document::readsDevices();
  for (const Object& o : document.objects()) {
    if (attr(o, "device") != "floor_hatch" || !document.isVisible(o.id)) continue;
    const auto b = boxOfObject(document, o);
    if (!b) continue;
    const double x = (b->x0 + b->x1) / 2, y = (b->y0 + b->y1) / 2;
    if (std::none_of(document.objects().begin(), document.objects().end(), [&](const Object& f) {
          if (attr(f, "kind") != "sill") return false;
          const auto t = boxOfObject(document, f);
          return t && std::abs(t->z1 - b->z0) < 600.0;
        }))
      continue;  // of another floor
    const gp_Pnt2d c = s.uv(x, y, b->z0);
    if (!s.here(c)) continue;
    const double h = 1.5 * s.sp;  // a sign, not its size (none is given): the 平面図's
    s.keep(draw::deviceSymbol("floor_hatch", c, gp_Vec2d(1, 0), s.sp));
    s.words(c.Translated(gp_Vec2d(h, h)), "床下点検口", 14.0);
    const std::string place = s.nameAt(0, c.X()) + "・" + s.nameAt(1, c.Y());
    places.push_back(place);
  }
  if (!places.empty()) view.calculationNotes.push_back("床下点検口（二重の□に×。大きさは記号）の中心：" + joinedWords(places) + "。開口の寸法・まわりの受け材は 未入力。");
}

// Lane workset2 (例題J: the 隅木's height on no sheet): the tops of the timbers that slope, at their two ends.
void addSlopedTops(const Document& document, const ViewSpec& spec, View& view, const std::function<std::string(double)>& height) {
  static const std::map<std::string, std::string> kNames = {{"hip_rafter", "隅木"}, {"valley_rafter", "谷木"}};
  std::map<std::string, std::map<std::pair<long long, long long>, int>> ends;  // its name -> low, high -> how many
  for (const Object& o : document.objects()) {
    const auto name = kNames.find(attr(o, "kind"));
    if (name == kNames.end() || attr(o, "display_only") == "true" || o.shape.IsNull() || !inScope(document, spec, o)) continue;
    // Its line in plan: from the corner that is lowest to the one that is highest; the top is the highest corner at each end.
    std::vector<gp_Pnt> corners;
    for (TopExp_Explorer e(document.worldShape(o), TopAbs_VERTEX); e.More(); e.Next()) corners.push_back(BRep_Tool::Pnt(TopoDS::Vertex(e.Current())));
    if (corners.size() < 4) continue;
    const auto [a, b] = std::minmax_element(corners.begin(), corners.end(), [](const gp_Pnt& p, const gp_Pnt& q) { return p.Z() < q.Z(); });
    gp_Vec along(gp_Pnt(a->X(), a->Y(), 0), gp_Pnt(b->X(), b->Y(), 0));
    const double length = along.Magnitude();
    if (length < 300.0) continue;
    along.Normalize();
    double low = -1e300, high = -1e300, from = 1e300, to = -1e300;
    const auto at = [&](const gp_Pnt& p) { return gp_Vec(gp_Pnt(a->X(), a->Y(), 0), gp_Pnt(p.X(), p.Y(), 0)).Dot(along); };
    for (const gp_Pnt& p : corners) from = std::min(from, at(p)), to = std::max(to, at(p));
    for (const gp_Pnt& p : corners) {
      if (at(p) < from + 100.0) low = std::max(low, p.Z());
      if (at(p) > to - 100.0) high = std::max(high, p.Z());
    }
    ++ends[name->second][{std::llround(low), std::llround(high)}];
  }
  std::string all;
  for (const auto& [name, each] : ends)
    for (const auto& [z, count] : each)
      all += (all.empty() ? "" : "　") + name + (each.size() > 1 || count > 1 ? " " + std::to_string(count) + " 本" : "") + " " + height(static_cast<double>(z.first)) + "（軒先の端）〜" +
             height(static_cast<double>(z.second)) + "（棟側の端）";
  if (!all.empty()) view.calculationNotes.push_back("斜めの材の上端（いちばん高い角、同じ ±0 から）：" + all + "。垂木の当たりの欠きは 未入力。");
}

// Lane workset2 (例題J: two pitches, one 「@」 in the table, and no place for the first): where the rafters of each side of a roof
// begin and how far they are apart, measured from the model.
void addRafterPlaces(const Document& document, const ViewSpec& spec, View& view, const Sheet& s) {
  struct Row {
    std::vector<double> at;  // across them, on the sheet
    int axis = 0;            // what they are measured along: 0 the sheet's across, 1 its up
    double from = 1e300, to = -1e300;  // their own reach, along them
  };
  std::map<std::string, Row> rows;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "rafter" || attr(o, "display_only") == "true" || !inScope(document, spec, o)) continue;
    const auto b = boxOfObject(document, o);
    if (!b) continue;
    // Its side of the roof: the key without the rafter's own number (…/rafter/2/14, …/rafter/14/left).
    std::string key = attr(o, "frame_key");
    const auto rafter = key.find("/rafter/");
    if (rafter == std::string::npos) continue;
    const auto first = rafter + 8, slash = key.find('/', first);
    if (slash == std::string::npos) key.resize(rafter);
    else if (std::isdigit(static_cast<unsigned char>(key[slash + 1]))) key.resize(slash);
    else key = key.substr(0, first) + key.substr(slash + 1);
    const gp_Pnt2d p = s.uv(b->x0, b->y0, b->z0), q = s.uv(b->x1, b->y1, b->z0);
    const bool upright = std::abs(q.X() - p.X()) < std::abs(q.Y() - p.Y());
    Row& r = rows[key + (upright ? "|" : "-")];
    r.axis = upright ? 0 : 1;
    r.from = std::min({r.from, upright ? p.Y() : p.X(), upright ? q.Y() : q.X()}), r.to = std::max({r.to, upright ? p.Y() : p.X(), upright ? q.Y() : q.X()});
    r.at.push_back(upright ? (p.X() + q.X()) / 2 : (p.Y() + q.Y()) / 2);
  }
  std::vector<std::string> each;
  for (auto& [key, r] : rows) {
    std::sort(r.at.begin(), r.at.end());
    r.at.erase(std::unique(r.at.begin(), r.at.end(), [](double a, double b) { return b - a < 60.0; }), r.at.end());  // (pieces on one line)
    if (r.at.size() < 3) continue;
    std::map<long long, int> steps;  // to the tenth of a millimetre
    for (std::size_t k = 0; k + 1 < r.at.size(); ++k) ++steps[std::llround((r.at[k + 1] - r.at[k]) * 10.0)];
    const auto usual = std::max_element(steps.begin(), steps.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    const double pitch = static_cast<double>(usual->first) / 10.0;
    int others = 0;
    for (const auto& [step, n] : steps)
      if (std::abs(static_cast<double>(step) / 10.0 - pitch) > 1.0) others += n;
    std::string words = std::string(r.axis == 0 ? "図の左右に並ぶ垂木（" : "図の上下に並ぶ垂木（") + s.gridNear(1 - r.axis, r.from) + "〜" + s.gridNear(1 - r.axis, r.to) + "）：" + (r.axis == 0 ? "左" : "下") + "の端 " + s.nameAt(r.axis, r.at.front()) + " から @" + tenths(pitch) +
                        (others ? "（間隔の違う所 " + std::to_string(others) + " か所）" : "");
    if (std::find(each.begin(), each.end(), words) == each.end()) each.push_back(std::move(words));
  }
  if (!each.empty()) view.calculationNotes.push_back("垂木の割付（芯の位置）：" + joinedWords(each, 6, "／") + "。");
}

// Lane precut1: the 小屋伏図's heights and overhangs. The 桁's and the 小屋梁's tops (the others' by themselves), the 母屋's and
// the 棟木's by line, from the 軸組図's ±0; how far the rafters and the 母屋 reach past the outer grid lines.
void addRoofPlaces(const Document& document, const ViewSpec& spec, View& view, const Sheet& s) {
  const auto height = [&](double z) {
    const double v = z - draw::detail::framingDatumZ(document);
    return std::abs(v) < 0.5 ? std::string("±0") : signedOffset(v);
  };
  static const std::map<std::string, std::string> kNames = {{"eave_beam", "桁"}, {"roof_beam", "小屋梁"}, {"purlin", "母屋"}, {"ridge", "棟木"}, {"rafter_hanger", "垂木掛け"}};
  std::map<std::string, std::map<long long, std::set<std::string>, std::greater<>>> tops;
  for (const Beam& b : beamsOf(document, spec, s, kNames)) {
    const gp_Pnt2d mid((b.r.x0 + b.r.x1) / 2, (b.r.y0 + b.r.y1) / 2);
    const Box2 seen = b.r;
    if (!s.here(mid) && !s.here({seen.x0, seen.y0}) && !s.here({seen.x1, seen.y1})) continue;
    tops[b.name][std::llround(b.z1)].insert(s.nameAt(b.family == 0 ? 1 : 0, b.line));
  }
  std::vector<std::string> words;
  for (const char* name : {"桁", "小屋梁", "垂木掛け", "棟木", "母屋"}) {  // lane workset2: the 垂木掛け, the high end of a 下屋
    const auto it = tops.find(name);
    if (it == tops.end()) continue;
    std::vector<std::string> each;
    for (const auto& [z, lines] : it->second)
      each.push_back(height(static_cast<double>(z)) + (it->second.size() > 1 || std::string(name) == "棟木" ? "（" + joinedWords({lines.begin(), lines.end()}, 16) + " 通り）" : ""));
    words.push_back(std::string(name) + " " + joinedWords(each, 16));
  }
  if (!words.empty()) {
    std::string all;
    for (const std::string& w : words) all += (all.empty() ? "" : "　") + w;
    view.calculationNotes.push_back("天端の高さ（軸組図の高さの印と同じ ±0 から）：" + all + "。");
  }
  addSlopedTops(document, spec, view, height);  // lane workset2
  addRafterPlaces(document, spec, view, s);
  Box2 reach;
  std::vector<Box2> ends;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if ((kind != "rafter" && kind != "purlin" && kind != "ridge" && kind != "sloped_beam" && kind != "eave_arm" && kind != "verge_arm") || attr(o, "display_only") == "true" || !inScope(document, spec, o)) continue;
    const auto b = boxOfObject(document, o);
    if (!b) continue;
    reach.add(s.uv(b->x0, b->y0, b->z0)), reach.add(s.uv(b->x1, b->y1, b->z0));
    Box2 own;
    own.add(s.uv(b->x0, b->y0, b->z0)), own.add(s.uv(b->x1, b->y1, b->z0));
    ends.push_back(own);
  }
  // Lane drawreview6 (例題G S-15): a side whose ends are not all on one line, by its stretches (「右 X7+9（Y1〜Y7）・X6+600（Y7〜Y11）」), of what
  // this sheet shows.
  const auto side = [&](int axis, bool high) {
    const double from = std::max(axis == 0 ? reach.y0 : reach.x0, spec.window ? (*spec.window)[axis == 0 ? 1 : 0] : -1e300);
    const double to = std::min(axis == 0 ? reach.y1 : reach.x1, spec.window ? (*spec.window)[axis == 0 ? 3 : 2] : 1e300);
    struct Run {
      double end, from, to;
    };
    std::vector<Run> runs;
    for (double at = from + 50.0; at < to; at += 100.0) {
      double end = high ? -1e300 : 1e300;
      for (const Box2& b : ends)
        if (at > (axis == 0 ? b.y0 : b.x0) - 500.0 && at < (axis == 0 ? b.y1 : b.x1) + 500.0)
          end = high ? std::max(end, axis == 0 ? b.x1 : b.y1) : std::min(end, axis == 0 ? b.x0 : b.y0);
      if (std::abs(end) > 1e200) continue;
      if (!runs.empty() && std::abs(runs.back().end - end) < 20.0) runs.back().to = at + 50.0;
      else runs.push_back({end, at - 50.0, at + 50.0});
    }
    const double whole = axis == 0 ? (high ? reach.x1 : reach.x0) : (high ? reach.y1 : reach.y0);
    runs.erase(std::remove_if(runs.begin(), runs.end(), [](const Run& r) { return r.to - r.from < 900.0; }), runs.end());
    if (runs.size() < 2 || runs.size() > 3) return s.nameAt(axis, runs.size() == 1 ? runs.front().end : whole);
    std::string words;
    for (const Run& r : runs)
      words += (words.empty() ? "" : "・") + s.nameAt(axis, r.end) + "（" + s.gridNear(1 - axis, r.from) + "〜" + s.gridNear(1 - axis, r.to) + "）";
    return words;
  };
  if (!reach.empty())
    view.calculationNotes.push_back("屋根の木の先（垂木・母屋・登り梁の端まで、水平に）：図の左 " + side(0, false) + "・右 " + side(0, true) + "・下 " + side(1, false) +
                                    "・上 " + side(1, true) + "。鼻隠し・破風は含まない。");
}

// Lane outerface1: the outline's timbers set to the columns' faces (inputs.outer_beams column_face): how far their middles are from the
// grid lines, once a sheet.
void addOuterFaceNote(const Document& document, const ViewSpec& spec, View& view) {
  const auto& level = levelMembers(spec.framingPreset);
  std::set<std::string> names;
  double most = 0;
  for (const Object& o : document.objects()) {
    const auto side = o.attributes.find("member_anchor_side");
    if (side == o.attributes.end() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    if (!spec.within.empty() && o.id != spec.within && !document.isAncestor(spec.within, o.id)) continue;
    const std::string kind = attr(o, "kind");
    const auto named = level.find(kind);
    if (named == level.end() && kind != "through_column") continue;
    names.insert(named == level.end() ? std::string("通し柱") : named->second);
    const gp_XYZ by = construction::toLine(document, o).TranslationPart();
    most = std::max({most, std::abs(by.X()), std::abs(by.Y())});
  }
  if (names.empty() || most < 0.05) return;
  char mm[32];
  std::snprintf(mm, sizeof mm, "%.1f", most);
  view.calculationNotes.push_back("外周の" + joinedWords({names.begin(), names.end()}, 6) + "は、外の面をほかの柱の外の面にそろえている（芯は通り芯から " + mm + " mm ずれる）。");
}

void addFloorFramingWork(const Document& document, const ViewSpec& spec, View& view) {
  addOuterFaceNote(document, spec, view);
  const bool upper = spec.framingPreset == "second_floor";
  Sheet s(document, spec, view);
  const std::vector<Beam> beams = beamsOf(document, spec, s, levelMembers(spec.framingPreset));
  if (beams.empty() && spec.framingPreset != "roof") return;
  std::vector<std::pair<double, double>> bothRun;
  if (spec.framingPreset != "first_floor" && !crossingsOf(beams, bothRun).empty()) {
    std::string note = "梁の端は、受ける梁の面で切って描いています（通っている線の梁が勝ち" + (woodJointsOf(document).words("beam_end_kind").empty() ? std::string("。仕口の形・継手の製品は 未入力）。") : "）。梁の端の仕口は " + woodJointsOf(document).words("beam_end_kind") + "。継手の製品は 未入力。");
    std::set<std::string> places;
    for (const auto& [x, y] : bothRun) places.insert(s.nameAt(0, x) + s.nameAt(1, y));
    if (!places.empty())
      note += "両方の梁が通っている所は、どちらを通すか 未入力：" + joinedWords({places.begin(), places.end()}, 10) + "。";
    view.calculationNotes.push_back(note);
  }
  if (spec.framingPreset != "first_floor") addLooseEnds(document, beams, view, s);
  if (spec.framingPreset == "roof") {  // lane precut1
    addRoofPlaces(document, spec, view, s);
    addPlanJoints(document, spec, view, s);
    addCornerBraces(document, spec, view, s);
    return;
  }

  if (upper) {
    double top = -1e300;
    for (const Beam& b : beams) top = std::max(top, b.z1);
    addColumnPlaces(document, spec, view, s, top, true);
    // A balcony with nothing under it in the model.
    std::vector<std::string> bare;
    for (const Object& o : document.objects()) {
      if (attr(o, "kind") != "balcony" || !document.isVisible(o.id)) continue;
      const json b = json::parse(attr(o, "balcony"), nullptr, false);
      const auto box = boxOfObject(document, o);
      if (!b.is_object() || !box || box->z0 > top + 800.0 || box->z1 < top - 100.0) continue;  // of another floor
      if (b.value("posts", 0) > 0) continue;
      if (std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& m) { return attr(m, "overhang_of") == o.id; })) continue;
      const auto face = b.value("face", std::vector<double>{});
      const std::string name = o.name.empty() ? std::string("バルコニー") : o.name;
      bare.push_back(name);
      if (face.size() < 2) continue;
      const gp_Pnt2d at = s.uv(face[0], face[1], top);
      // where the drawing ends at that wall: just inside it
      view.bracingMarks.push_back({at, "バルコニーを受ける部材 未入力", textHeights(document).mark});
    }
    if (!bare.empty()) view.calculationNotes.push_back("受ける部材（跳ね出し梁・柱）がモデルに無いバルコニー：" + joinedWords(bare) + "。未入力（図に描いていません）。");
  }
  addFloorTops(document, beams, view, s);
  if (!upper) {  // lane precut1: the first storey's columns are measured here (the 基礎・土台伏図 is full of the bolts')
    double top = -1e300;
    for (const Object& o : document.objects())
      if (attr(o, "kind") == "sill" && attr(o, "display_only") != "true" && document.isVisible(o.id))
        if (const auto b = boxOfObject(document, o)) top = std::max(top, b->z1);
    if (top > -1e299) addColumnPlaces(document, spec, view, s, top, false);
    addFloorHatches(document, view, s);
  }
  addPlanJoints(document, spec, view, s);
  addCornerBraces(document, spec, view, s);
}

// Lane precut1: what cannot be made as this line's members stand: a column with nothing level on its head, and a 窓台 of an opening
// down to the floor that is in the same place as the 土台 or 大引 under it. The 要確認 of the 軸組図.
void addFrameClashes(const Document& document, const ViewSpec& spec, View& view) {
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  static const std::map<std::string, std::string> kOnHead = {{"rim_beam", ""}, {"floor_beam", ""}, {"eave_beam", ""}, {"roof_beam", ""}, {"ridge", ""}, {"purlin", ""}, {"sloped_beam", ""}, {"hip_rafter", ""}};
  static const std::map<std::string, std::string> kUnder = {{"sill", "土台"}, {"floor_girder", "大引"}};
  std::vector<Box3> over;
  std::vector<std::pair<Box3, std::string>> under;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    const auto low = kUnder.find(kind);
    if ((low == kUnder.end() && !kOnHead.count(kind)) || attr(o, "display_only") == "true") continue;
    if (const auto b = boxOfObject(document, o)) low == kUnder.end() ? over.push_back(*b) : under.push_back({*b, low->second});
  }
  if (over.empty()) return;  // columns alone: a frame not made yet
  std::vector<std::string> bare, buried;
  std::set<std::string> what;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    const bool column = kind == "column" || kind == "through_column";
    if ((!column && kind != "window_sill") || attr(o, "display_only") == "true" || !inScope(document, spec, o)) continue;
    const auto b = boxOfObject(document, o);
    if (!b) continue;
    const double x = (b->x0 + b->x1) / 2, y = (b->y0 + b->y1) / 2;
    const gp_Pnt c = gp_Pnt(x, y, (b->z0 + b->z1) / 2).Transformed(toLocal);
    if (c.Z() > 1.0 || (spec.sectionDepth > 0 && c.Z() < -spec.sectionDepth - 1.0)) continue;  // of another line
    if (column) {
      if (std::none_of(over.begin(), over.end(), [&](const Box3& m) {
            return m.x0 < b->x1 - 1 && m.x1 > b->x0 + 1 && m.y0 < b->y1 - 1 && m.y1 > b->y0 + 1 && m.z0 < b->z1 + 30 && m.z1 > b->z1 - 30;
          }))
        bare.push_back(gridPlace(document, x, y));
      continue;
    }
    if (std::abs(gp_Pnt(b->x1, b->y1, 0).Transformed(toLocal).X() - gp_Pnt(b->x0, b->y0, 0).Transformed(toLocal).X()) < 200.0) continue;  // on its end: another line's
    bool in = false;
    for (const auto& [m, name] : under)
      if (std::min(m.x1, b->x1) - std::max(m.x0, b->x0) > 20 && std::min(m.y1, b->y1) - std::max(m.y0, b->y0) > 20 && std::min(m.z1, b->z1) - std::max(m.z0, b->z0) > 5)
        in = true, what.insert(name);
    if (in) buried.push_back(gridPlace(document, x, y));
  }
  if (!bare.empty()) view.calculationNotes.push_back("要確認（このままでは納まりません）：柱の頭に載る梁・桁がモデルに無い：" + joinedWords(bare, 12, "、") + "。");
  if (!buried.empty())
    view.calculationNotes.push_back("要確認（このままでは納まりません）：窓台が" + joinedWords({what.begin(), what.end()}) + "と同じ所にある（床までの開口。まん中の位置：" + joinedWords(buried, 12, "、") +
                                    "）。窓台を入れるかどうか、決めてください（部材符号表の窓台の本数に入っている）。");
}

void addFrameElevationWork(const Document& document, const ViewSpec& spec, View& view) {
  Sheet s(document, spec, view);
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  struct Seen {
    double u0, u1, z0, z1, v0, v1;
    std::string kind;
  };
  std::vector<Seen> beams, heads, columns;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (kind != "rim_beam" && kind != "floor_beam" && kind != "lintel" && kind != "window_sill" && kind != "column" && kind != "through_column") continue;
    if (!inScope(document, spec, o)) continue;
    const auto b = boxOfObject(document, o);
    if (!b) continue;
    Seen m{1e300, -1e300, b->z0, b->z1, 1e300, -1e300, kind};
    for (const double x : {b->x0, b->x1})
      for (const double y : {b->y0, b->y1})
        for (const double z : {b->z0, b->z1}) {
          const gp_Pnt l = gp_Pnt(x, y, z).Transformed(toLocal);
          m.u0 = std::min(m.u0, l.X()), m.u1 = std::max(m.u1, l.X()), m.v0 = std::min(m.v0, l.Y()), m.v1 = std::max(m.v1, l.Y());
        }
    const gp_Pnt c = gp_Pnt((b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2, (b->z0 + b->z1) / 2).Transformed(toLocal);
    if (c.Z() > 1.0 || (spec.sectionDepth > 0 && c.Z() < -spec.sectionDepth - 1.0)) continue;
    if (kind == "column" || kind == "through_column") columns.push_back(m);
    else if (m.u1 - m.u0 < 200.0) continue;  // seen on its end
    else (kind == "lintel" || kind == "window_sill" ? heads : beams).push_back(m);
  }
  // The beams' tops: a level of its own on the drawing's side, the usual one; the others by themselves.
  if (!beams.empty()) {
    std::map<long long, double> lengths;
    std::map<long long, std::set<std::string>> names;
    for (const Seen& b : beams) lengths[std::llround(b.z1)] += b.u1 - b.u0, names[std::llround(b.z1)].insert(b.kind == "rim_beam" ? "胴差" : "床梁");
    const double datum = draw::detail::framingDatumZ(document);
    for (const auto& [z, length] : lengths) {
      std::string name;
      for (const std::string& n : names[z]) name += (name.empty() ? "" : "・") + n;
      const std::string height = heightFromFloor(document, static_cast<double>(z));
      if (height.empty()) break;
      const Seen& one = *std::find_if(beams.begin(), beams.end(), [&, top = z](const Seen& b) { return std::llround(b.z1) == top; });
      if (std::any_of(view.levels.begin(), view.levels.end(), [&](const draw::LevelMark& l) { return std::abs(l.v - one.v1) < 0.5; })) continue;
      draw::LevelMark level;
      level.v = one.v1;
      level.name = name + "天端（" + height + "）";
      level.elevation = static_cast<double>(z) - datum;
      view.levels.push_back(level);
    }
  }
  // Lane precut1: the joints of the 胴差・床梁・桁・小屋梁・母屋 along this line (the sills' pieces are drawn apart already): the 伏図's
  // sign across the beam, so the two read as one.
  static const std::set<std::string> kJointed{"rim_beam", "floor_beam", "eave_beam", "roof_beam", "ridge", "purlin"};
  std::vector<gp_Pnt2d> signs;
  for (const auto& [id, points] : jointsInMembers(document)) {
    const Object* o = document.find(id);
    if (!o || !kJointed.count(attr(*o, "kind")) || !inScope(document, spec, *o)) continue;
    const auto b = boxOfObject(document, *o);
    if (!b) continue;
    const gp_Pnt p = gp_Pnt(b->x0, b->y0, b->z0).Transformed(toLocal), q = gp_Pnt(b->x1, b->y1, b->z1).Transformed(toLocal);
    const double depth = (p.Z() + q.Z()) / 2;
    if (depth > 1.0 || (spec.sectionDepth > 0 && depth < -spec.sectionDepth - 1.0)) continue;
    if (std::abs(q.X() - p.X()) < 2 * std::abs(q.Y() - p.Y()) || std::abs(q.Z() - p.Z()) > std::abs(q.X() - p.X())) continue;  // seen on its end
    for (const gp_Pnt& j : points) {
      draw::detail::jointTick(view, {j.Transformed(toLocal).X(), (p.Y() + q.Y()) / 2}, gp_Vec2d(1, 0), std::abs(q.Y() - p.Y()) / 2, s.sp);
      view.symbols.insert("member_joint");
      signs.emplace_back(j.Transformed(toLocal).X(), (p.Y() + q.Y()) / 2);
    }
  }
  marksOffJoints(view, signs, s.sp, s.height);
  // The openings' heights: under the まぐさ, over the 窓台.
  std::map<std::string, std::vector<std::string>> noPlace;
  for (const Seen& h : heads) {
    const bool head = h.kind == "lintel";
    const double z = head ? h.z0 : h.z1, v = head ? h.v0 : h.v1, way = head ? -1.0 : 1.0;
    const std::string what = head ? "まぐさ下端" : "窓台上端", height = overFloor(document, z);
    if (height.empty()) continue;
    if (!s.here({(h.u0 + h.u1) / 2, v})) continue;
    const auto places = [&](double lines) {
      std::vector<gp_Pnt2d> out;
      for (const double away : {0.0, 1.5, 3.0, 5.0})
        for (const double f : {0.5, 0.35, 0.65, 0.25, 0.75})
          out.push_back({h.u0 + (h.u1 - h.u0) * f, v + way * (0.8 + s.height * (0.5 + 0.675 * (lines - 1)) + away) * s.sp});
      return out;
    };
    const double room = (h.u1 - h.u0) / s.sp - 1.0;
    if (wordWidth(what + " " + height, s.height) < room && s.stacked(places(1), {what + " " + height})) continue;
    if (wordWidth(what, s.height) < room && wordWidth(height, s.height) < room && s.stacked(places(2), {what, height})) continue;
    noPlace[what + " " + height].push_back(s.nameAt(0, h.u0) + "〜" + s.nameAt(0, h.u1));
  }
  addFrameClashes(document, spec, view);  // lane precut1
  if (!heads.empty()) view.calculationNotes.push_back("まぐさの下端・窓台の上端は、その階の FL からの高さ（mm）です。");
  for (const auto& [words, where] : noPlace) {
    // the 軸組図's grid lines are of either family: the places are told by the opening's order only when they have no name
    view.calculationNotes.push_back("図に書く場所が無い高さ：" + words + "（" + std::to_string(where.size()) + " か所）");
  }
}
}  // namespace

namespace {
// From `level`, or the nearest FL when it is none.
std::string heightFromFloor(const Document& document, double z, const FloorLevel* level) {
  const FloorLevel* nearest = level;
  for (const FloorLevel& l : document.settings().levels)
    if (!level && isFloorLevelName(l.name) && (!nearest || std::abs(l.elevation - z) < std::abs(nearest->elevation - z))) nearest = &l;
  if (!nearest) return {};
  const long long d = std::llround(z - nearest->elevation);
  std::string name = nearest->name;  // a frame's own level has the frame's name before it
  if (const auto space = name.rfind(' '); space != std::string::npos) name = name.substr(space + 1);
  return name + (d == 0 ? "±0" : (d > 0 ? "+" : "−") + thousands(std::abs(static_cast<double>(d))));
}
}  // namespace

std::string heightFromFloor(const Document& document, double z) { return heightFromFloor(document, z, nullptr); }

std::string heightInStorey(const Document& document, double z) {
  const FloorLevel *under = nullptr, *ground = nullptr;
  for (const FloorLevel& l : document.settings().levels) {
    if (isFloorLevelName(l.name) && l.elevation <= z + 1.0 && (!under || l.elevation > under->elevation)) under = &l;
    if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos && !ground) ground = &l;
  }
  if (under || !ground) return heightFromFloor(document, z, under);
  const double d = z - ground->elevation;
  return std::abs(d) < 0.5 ? std::string("GL±0") : "GL" + signedOffset(d);
}

void cutBeamsAtCrossings(const Document& document, const ViewSpec& spec, View& view) {
  if (!spec.workInFull || spec.kind != ViewKind::Plan || (spec.framingPreset != "second_floor" && spec.framingPreset != "roof")) return;
  std::vector<std::pair<double, double>> bothRun;
  cutLines(crossingsOf(beamsOf(document, spec, Sheet(document, spec, view), levelMembers(spec.framingPreset)), bothRun), view);
}

void addWorkMarks(const Document& document, const ViewSpec& spec, View& view) {
  if (spec.mep) {  // A-9: the openings' sizes are the plan detail's
    view.outerOpenings.clear();
    return;
  }
  if (spec.kind == ViewKind::Section) {
    if (spec.memberLabels) {
      addFrameElevationWork(document, spec, view);
      keepFrameGrids(view);  // lane refcompare4
      addFrameHeights(document, view);  // lane refcompare3
    }
    return;
  }
  if (spec.kind != ViewKind::Plan || spec.pilePlan) return;
  if (spec.framingPreset == "foundation") {
    addOuterFaceNote(document, spec, view);
    Sheet s(document, spec, view);
    addFoundationMarks(document, spec, view, s);
    if (const std::string under = groundWorkNote(document); !under.empty() && spec.foundationPart != "sill") view.calculationNotes.push_back(under);  // lane refcompare3
  } else if (spec.framingPreset == "first_floor" || spec.framingPreset == "second_floor" || spec.framingPreset == "roof") {
    addFloorFramingWork(document, spec, view);
  }
}

void addFloorTopNote(const Document& document, const ViewSpec& spec, View& view) {
  // docs/lanes/codereview18.md: the timbers off the grid lines are told on every set's 伏図, not only the construction set's.
  if (spec.kind == ViewKind::Plan && !spec.pilePlan && !spec.mep &&
      (spec.framingPreset == "foundation" || spec.framingPreset == "first_floor" || spec.framingPreset == "second_floor" || spec.framingPreset == "roof"))
    addOuterFaceNote(document, spec, view);
  if (spec.kind != ViewKind::Plan || spec.pilePlan || spec.mep || spec.framingPreset != "second_floor") return;
  const Sheet s(document, spec, view);
  std::map<std::string, std::map<long long, std::vector<Beam>>> tops;  // by the member's name
  for (const Beam& b : beamsOf(document, spec, s, levelMembers(spec.framingPreset))) tops[b.name][std::llround(b.z1)].push_back(b);
  std::vector<std::string> others;
  for (const auto& [name, rows] : tops) {
    const auto most = std::max_element(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second.size() < b.second.size(); });
    for (const auto& [z, members] : rows) {
      if (z == most->first) continue;
      const std::string height = heightFromFloor(document, static_cast<double>(z));
      if (height.empty()) continue;
      for (const Beam& b : members)
        if (s.here({(b.r.x0 + b.r.x1) / 2, (b.r.y0 + b.r.y1) / 2}))
          others.push_back(s.nameAt(b.family == 0 ? 1 : 0, b.line) + " 通りの" + name + " 天端 " + height + "（" + s.nameAt(b.family, b.lo()) + "〜" +
                           s.nameAt(b.family, b.hi()) + "）");
    }
  }
  if (!others.empty()) view.calculationNotes.push_back("天端の高さが違う材：" + joinedWords(others));
}

std::set<std::string> addWallFittingPlaces(const Document& document, const ViewSpec& spec, const View& view,
                                           const std::function<bool(const Chain&, const std::vector<Side>&)>& place) {
  std::set<std::string> noPlace;
  std::array<std::vector<double>, 2> axes;
  for (const draw::GridMark& g : view.grids)
    if (g.inPlan && (g.family == 0 || g.family == 1)) axes[static_cast<std::size_t>(g.family)].push_back(g.family == 0 ? g.point.X() : g.point.Y());
  const gp_Pnt o = spec.frame.Location();
  const gp_Vec xd(spec.frame.XDirection()), yd(spec.frame.YDirection());
  const auto away = [&](int family, double c) {
    double least = 1e300;
    for (const double a : axes[static_cast<std::size_t>(family)]) least = std::min(least, std::abs(a - c));
    return least;
  };
  for (const CeilingFitting& f : ceilingFittings(document, spec)) {
    if (f.place != "wall") continue;
    const gp_Vec v(o, f.position);
    const gp_Pnt2d c(v.Dot(xd), v.Dot(yd));
    if (spec.window && (c.X() < (*spec.window)[0] || c.X() > (*spec.window)[2] || c.Y() < (*spec.window)[1] || c.Y() > (*spec.window)[3])) continue;
    // Its wall runs across the way the air goes; with no way given, the grid line it is nearest to is its wall's.
    int family = away(1, c.Y()) <= away(0, c.X()) ? 0 : 1;
    if (f.airflow) {
      const double x = std::abs(gp_Vec(*f.airflow).Dot(xd)), y = std::abs(gp_Vec(*f.airflow).Dot(yd));
      if (std::max(x, y) > 0.99) family = x > y ? 1 : 0;
    }
    const double at = family == 0 ? c.X() : c.Y();
    if (axes[static_cast<std::size_t>(family)].empty() || away(family, at) < kPlaced) continue;  // on a grid line
    const auto chains = nearestChains(axes[static_cast<std::size_t>(family)], {{at, at}});
    if (chains.empty()) continue;
    const Chain chain = chainAlong(family, family == 0 ? c.Y() : c.X(), chains.front());
    // both ways of it: into the room by what is drawn (the walls' own lines are crossed at a cost)
    if (!place(chain, {{0.0, 1.0}, {0.0, -1.0}})) noPlace.insert(f.label.substr(0, f.label.find("（")));
  }
  return noPlace;
}

void placeServiceWords(const std::vector<PipeWords>& pipes, const std::vector<View::BracingMark>& fixtures, double height, double sp, View& view) {
  Ground ground(view.items, sp);
  // The dimensions' tiers begin outside what is drawn: the words stay within it.
  Box2 drawn;
  for (const Item& i : view.items)
    if (i.kind != Item::Kind::Text && i.pen != Pen::Grid && i.pen != Pen::Dimension)
      for (const gp_Pnt2d& p : i.points) drawn.add(p);
  drawn = drawn.grown(1.0 * sp);
  const auto within = [&](const std::vector<Item>& mark) { return insideBox(mark, drawn, sp); };
  const auto keep = [&](std::vector<Item>&& items) {
    for (Item& i : items) {
      ground.add(i);
      view.items.push_back(std::move(i));
    }
  };
  std::map<std::string, int> noPlace;
  // The shortest first: they have the fewest places.
  std::vector<const PipeWords*> order;
  for (const PipeWords& p : pipes) order.push_back(&p);
  const auto longest = [](const PipeWords& p) {
    double most = 0;
    for (const auto& [a, b] : p.segments) most = std::max(most, a.Distance(b));
    return most;
  };
  std::stable_sort(order.begin(), order.end(), [&](const PipeWords* a, const PipeWords* b) { return longest(*a) < longest(*b); });
  for (const PipeWords* p : order) {
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> segments = p->segments;
    std::stable_sort(segments.begin(), segments.end(), [](const auto& a, const auto& b) { return a.first.Distance(a.second) > b.first.Distance(b.second); });
    const double wide = wordWidth(p->words, height) * sp;
    std::optional<std::vector<Item>> best;
    double cost = 1e300;
    for (const auto& [a, b] : segments) {
      const double length = a.Distance(b);
      if (length < 1.0) continue;
      const gp_Vec2d d = gp_Vec2d(a, b) / length;
      const double angle = readAngle(d);
      const gp_Vec2d up(-std::sin(angle), std::cos(angle));
      Box2 area;
      area.add(a), area.add(b);
      const std::vector<Item> around = ground.near(area.grown(10.0 * sp));
      for (const double t : {0.5, 0.4, 0.6, 0.3, 0.7, 0.2, 0.8, 0.1, 0.9})
        for (const double side : {1.0, -1.0})
          for (const double off : {0.6, 1.4}) {
            Item i = word(Pen::Text, a.Translated(d * (length * t)).Translated(up * (side * (off + height / 2) * sp)), p->words, height, 1, angle);
            i.rgb = p->rgb;
            // past the pipe's own ends it reads as another's
            const double over = std::max(0.0, wide / 2 - std::min(t, 1 - t) * length) / sp;
            const double own = over * 0.6 + std::abs(t - 0.5) * 2 + (off - 0.6);
            if (own >= cost || over > height * 1.5 || !within({i}) || !draw::textIsClear(i, around, sp, 0.25)) continue;
            cost = own;
            best = std::vector<Item>{std::move(i)};
          }
      if (best && cost < 1.0) break;
    }
    if (!best)  // by it, on a short leader to its own line
      for (const auto& [a, b] : segments) {
        best = placeWordNear(gp_Pnt2d((a.XY() + b.XY()) / 2), p->words, height, ground, sp, 9.0, within);
        if (!best) continue;
        for (Item& i : *best) i.rgb = p->rgb;
        break;
      }
    if (best) keep(std::move(*best));
    else ++noPlace[p->system + " " + p->words];
  }
  for (const View::BracingMark& f : fixtures) {  // lane drawpolish1: a leader to the drain itself, not to the place beside it
    if (auto placed = placeWordNear(f.target.value_or(f.at), f.text, f.height, ground, sp, 12.0, within)) keep(std::move(*placed));
    else view.bracingMarks.push_back(f);
  }
  if (!pipes.empty()) view.calculationNotes.push_back("管径・勾配は、その管の線に沿って管と同じ色で書いています。");
  if (!noPlace.empty()) {
    std::vector<std::string> told;
    for (const auto& [words, count] : noPlace) told.push_back(words + "（" + std::to_string(count) + " 本）");
    view.calculationNotes.push_back("管径を線のそばに書く場所が無い管：" + joinedWords(told, 20));
  }
}
}  // namespace sbr::doc
