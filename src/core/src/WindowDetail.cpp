// Lane sashshape1 (docs/lanes/sashshape1.md): the 部分詳細図 of a window: the sash as its real parts (SashSection.h) in the wall as
// it is usually built round it: the lintel and the sill, the nailing fin with its screws, the tape, the sheets in the order
// they lap, the siding with its sealing, the furring and the air behind it, the lining boards of the room. What is behind
// what is the model's (the wall's layers, the posts); how they meet at the window is the usual way, told once in a note.
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <string_view>
#include <tuple>

#include "BuildingParts.h"
#include "DetailSheet.h"
#include "ShutterShapes.h"
#include "sbr/FittingExtras.h"
#include "SectionInk.h"
#include "ThicknessText.h"
#include "sbr/OpeningSymbols.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/RoughOpening.h"
#include "sbr/doc/SashCatalog.h"
#include "sbr/doc/SashSection.h"
#include "sbr/doc/SashSolids.h"

namespace sbr::doc::detail {
using draw::Item;
using draw::MarkOf;
using draw::Pen;
namespace {
// 日本サッシ協会「住宅サッシの施工手順について（通気工法・サイディング横張り）」p.3: the clearance 10 or more, the sealing 10 wide and 8
// deep on a backing; the furring all round the frame, on the sheet and the tape; the wall's sheet under the first one at the
// sill, over the tape elsewhere.
constexpr double kJoint = 10.0, kDeep = 8.0;
constexpr double kTrim = 20.0;       // the lining board's thickness as drawn
constexpr double kProud = 10.0;      // how far it stands out of the room's face as drawn
constexpr double kFurring = 45.0;

bool says(const std::string& s, std::initializer_list<const char*> any) {
  return std::any_of(any.begin(), any.end(), [&](const char* w) { return s.find(w) != std::string::npos; });
}
std::string sized(double v) {  // 1,650, as the schedules write a size
  std::string t = figure(v);
  if (const std::size_t whole = std::min(t.find('.'), t.size()); whole > 3 && v >= 1000) t.insert(whole - 3, ",");
  return t;
}
Points box(double u0, double v0, double u1, double v1) {
  if (u0 > u1) std::swap(u0, u1);
  if (v0 > v1) std::swap(v0, v1);
  return {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)};
}

struct Wood {
  double u0, u1, v0, v1;
  std::string section;
};
// The frame's members of `roles` near the window as boxes: u across the wall, v along `axis` from `from`.
std::vector<Wood> woods(const DetailContext& c, const WindowPlace& p, const std::set<std::string>& roles, bool upright, double level) {
  std::vector<Wood> out;
  const gp_Vec right = p.in.Crossed(gp_Vec(0, 0, 1));
  const gp_Pnt centre = p.a.Translated(p.along * p.s);
  for (const auto& part : c.parts) {
    if (!roles.count(part.value("role", std::string()))) continue;
    const Object* o = c.document.find(part.value("id", std::string()));
    if (!o || !c.document.isVisible(o->id)) continue;
    const auto b = worldBox(c.document, *o);
    if (b[0] > b[3]) continue;
    double u0 = 1e300, u1 = -1e300, x0 = 1e300, x1 = -1e300;
    for (const double x : {b[0], b[3]})
      for (const double y : {b[1], b[4]}) {
        const gp_Vec d(centre, gp_Pnt(x, y, 0));
        u0 = std::min(u0, d.Dot(p.in)), u1 = std::max(u1, d.Dot(p.in));
        x0 = std::min(x0, d.Dot(right)), x1 = std::max(x1, d.Dot(right));
      }
    if (u1 - u0 > 400 || u1 < -150 || u0 > 150) continue;
    if (upright ? (x0 > level || x1 < level) : (b[2] > level || b[5] < level || x1 - x0 > 400)) continue;
    out.push_back({u0, u1, upright ? b[2] : x0, upright ? b[5] : x1, part.value("section", std::string())});
  }
  return out;
}

// A metal wall cut, in black: as trapezoids from side to side, so that every reader of the drawing fills it alike (one with
// holes or a notch was filled over by some).
void filled(Sheet& s, const Points& outline, const std::vector<Points>& holes) {
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> edges;  // each going up
  std::vector<double> rows;
  const auto take = [&](const Points& l) {
    for (std::size_t i = 0; i < l.size(); ++i) {
      gp_Pnt2d a = l[i], b = l[(i + 1) % l.size()];
      rows.push_back(a.Y());
      if (std::abs(a.Y() - b.Y()) < 1e-6) continue;
      if (a.Y() > b.Y()) std::swap(a, b);
      edges.push_back({a, b});
    }
  };
  take(outline);
  for (const Points& h : holes) take(h);
  std::sort(rows.begin(), rows.end());
  for (std::size_t i = 0; i + 1 < rows.size(); ++i) {
    const double v0 = rows[i], v1 = rows[i + 1];
    if (v1 - v0 < 1e-3) continue;
    const auto at = [](const std::pair<gp_Pnt2d, gp_Pnt2d>& e, double v) { return e.first.X() + (e.second.X() - e.first.X()) * (v - e.first.Y()) / (e.second.Y() - e.first.Y()); };
    std::vector<std::tuple<double, double, double>> across;  // in the middle, at the foot, at the head
    for (const auto& e : edges)
      if (e.first.Y() < v0 + 1e-6 && e.second.Y() > v1 - 1e-6) across.push_back({at(e, (v0 + v1) / 2), at(e, v0), at(e, v1)});
    std::sort(across.begin(), across.end());
    for (std::size_t n = 0; n + 1 < across.size(); n += 2) {
      const auto& [m0, a0, b0] = across[n];
      const auto& [m1, a1, b1] = across[n + 1];
      if (m1 - m0 < 1e-3) continue;
      Item item;
      item.kind = Item::Kind::Fill;
      item.pen = Pen::Visible;
      item.points = {gp_Pnt2d(a0, v0), gp_Pnt2d(a1, v0), gp_Pnt2d(b1, v1), gp_Pnt2d(b0, v1)};
      s.view.items.push_back(std::move(item));
    }
  }
}
// The sash's parts in the window `w` of the piece; `at`: where a point (a, d) of the section is in the drawing.
template <class At>
void drawSash(Sheet& s, const SashSection& section, const Window& w, At at) {
  const auto put = [&](const Points& l) {
    Points out;
    for (const gp_Pnt2d& q : l) out.push_back(at(q));
    return out;
  };
  for (const SashProfile& p : section.profiles) {
    Points outline = put(p.outline);
    const bool in = std::all_of(outline.begin(), outline.end(), [&](const gp_Pnt2d& q) { return q.X() > w[0] && q.X() < w[2] && q.Y() > w[1] && q.Y() < w[3]; });
    if (!in) {
      if (p.outline.size() != 4) continue;  // the other end's: only the panes and a flush leaf run on
      outline = inWindow(outline, w);
      if (outline.size() < 3) continue;
      if (p.material == SashMaterial::Steel) {
        filled(s, outline, {});
        continue;
      }
      s.pathIn(put(p.outline), w, p.role == SashRole::Glass ? 0.18 : p.material == SashMaterial::Foam ? kThin : kSeen);
      if (p.material == SashMaterial::Foam) s.mark(outline, MarkOf::Board);
      continue;
    }
    std::vector<Points> holes;
    for (const auto& h : p.holes) holes.push_back(put(h));
    if (p.role == SashRole::Glass) {
      s.path(std::move(outline), true, 0.18);
    } else if (p.wall() < 2.4 && p.material != SashMaterial::Resin) {
      filled(s, outline, holes);  // the wall of a metal extrusion: 0.2 to 0.3 mm on the paper
    } else {
      s.path(outline, true, kThin);
      for (Points& h : holes) s.path(std::move(h), true, kThin);
    }
  }
}
// base520: how far into the opening the drawing of a maker's section goes at that end: past its deepest piece (a door's top rail may be
// 150 high), which is drawn whole or not at all. The panes and the flush leaves run on, so they ask for nothing.
double intoFor(const SashSection& section, SashSide side, double usual) {
  if (!section.maker) return usual;
  double deep = 0;
  for (const SashProfile& p : section.profiles) {
    if (p.side != side || p.outline.size() == 4 || p.role == SashRole::Glass || p.role == SashRole::Spacer || p.role == SashRole::Other) continue;
    for (const gp_Pnt2d& q : p.outline) deep = std::max(deep, side == SashSide::Low ? q.X() : section.span - q.X());
  }
  return std::max(usual, std::min(deep + 25.0, 240.0));
}
// How far the frame reaches at the depth `d`, from its end into the opening: where the sealing meets it.
double frameAt(const SashSection& section, SashSide side, double d) {
  double best = 1e300;
  for (const SashProfile& p : section.profiles) {
    if (p.role != SashRole::Frame || p.side != side) continue;
    for (const Span& r : alongCut({p.outline}, false, d)) best = std::min(best, side == SashSide::Low ? r.lo : section.span - r.hi);
  }
  return best > 60 ? 0 : best;
}
// The names in steps over (`up`) or under a piece, each written to the right of its own leader: the leftmost the farthest, so
// that none crosses another.
void rowNames(Sheet& s, double v, bool up) {
  auto list = std::move(s.pending);
  s.pending.clear();
  std::stable_sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.at.X() > b.at.X(); });
  double at = v;
  for (const auto& n : list) {
    for (std::size_t l = 0; l < n.lines.size(); ++l) s.words(n.at.X() + 3.0 * s.k, at + (up ? 1 : -1) * 3.6 * s.k * static_cast<double>(up ? n.lines.size() - 1 - l : l), n.lines[l]);
    s.path({n.at, gp_Pnt2d(n.at.X(), at), gp_Pnt2d(n.at.X() + 2.4 * s.k, at)}, false, kThin, 0, Pen::Text);
    s.dot(n.at);
    at += (up ? 1 : -1) * (3.6 * static_cast<double>(n.lines.size()) + 0.8) * s.k;
  }
}
// What is asked of the opening's sash: the product chosen, or the usual one of its size.
struct Asked {
  SashAsk ask;
  double side = kSashSideMm;  // as the frame's own hole (RoughOpening.h): the frame's outline is that much outside the opening at each side
  bool outer = false;     // the opening is the frame's outline already
  double headIn = kSashHeadMm, footIn = kSashFootMm;
  std::string glass, product;
  bool hingeLow = true;   // a single leaf hangs at the left as seen from the room
};
Asked askedOf(const Document& document, const Object& wall, const OpeningRow& row, const std::string& room) {
  Asked a;
  a.glass = row.glass;
  for (const OpeningSash& s : openingSashes(document, row.host)) {
    if (s.openingId != row.openingId || s.stale) continue;
    const SashFamily* family = nullptr;
    const SashProduct* q = sashProduct(s.choice.product, &family);
    if (!q || !family) continue;
    a.side = (q->W - q->w) / 2, a.headIn = std::min(30.0, q->H - q->h), a.footIn = q->H - q->h - a.headIn;
    a.outer = s.choice.size == "outer";
    a.ask.family = family->id, a.ask.frame = s.choice.frame, a.ask.use = q->use;
    a.product = family->maker + " " + family->series + " " + s.productNo;
    if (a.glass.empty()) a.glass = s.glassText;
  }
  a.ask.toFloor = row.sill < 1.0;
  // docs/lanes/codereview18.md: at a floor the frame's low end is the floor (as RoughOpening.h has it), what a maker counts under it in
  // its H the sill's own: it was let in twice, the frame 40 mm too low and the floor beside it gone.
  if (a.ask.toFloor) a.ask.sunk = a.ask.family.empty() || a.outer ? 0 : std::max(0.0, a.footIn), a.footIn = 0;
  a.ask.way = sashWayHere(document, wall, row, room).value_or(SashWay::Sliding);
  sashGlassOf(a.glass, a.ask.panes, a.ask.gaps);
  a.ask.W = row.width + (a.outer ? 0 : 2 * a.side), a.ask.H = row.height + (a.outer ? 0 : a.headIn + a.footIn);
  // Lane sashshape2: its leaves, as the 3D has them.
  if (const auto all = nlohmann::json::parse(attribute(wall, "opening_fittings"), nullptr, false); all.is_object() && all.contains(row.openingId) && all.at(row.openingId).is_object()) {
    const SashAsk usual = a.ask;
    const auto out = Modeler::exteriorWallNormal(document, wall);
    nlohmann::json f = all.at(row.openingId);
    if (!a.ask.family.empty()) f.erase("frame_depth");
    const bool outside = !out || out->Dot(row.normal) > 0;
    a.hingeLow = sashSetOf(a.ask, f.dump(), a.outer ? 0 : a.side, a.outer ? 0 : a.headIn, outside);
    if (!sashFits(a.ask)) a.ask = usual;
    if (const OpeningShape shape = row.shape(); shape.raked())  // lane sashshape3: the cut through its middle, the head square to its slope
      a.ask.H -= row.height - shape.topAt(row.width / 2), std::tie(a.ask.rakeLow, a.ask.rakeHigh) = outside ? std::pair{shape.dropRight, shape.dropLeft} : std::pair{shape.dropLeft, shape.dropRight};
  }
  return a;
}
}  // namespace
WallHere wallHere(const DetailContext& c, const Object& wall, double f0, double f1) {
  WallHere w;
  w.f0 = f0, w.f1 = f1;
  std::vector<Modeler::TypeLayer> layers;
  if (const auto usage = Modeler::layerUsage(c.document, wall)) layers = usage->layers;
  double sum = 0;
  for (const auto& l : layers) sum += l.thickness;
  const bool posts = std::any_of(layers.begin(), layers.end(), [](const auto& l) { return says(l.name, {"柱"}); });
  if (!posts || sum < 1 || std::abs(sum - (f1 - f0)) > 0.02 * (f1 - f0) + 1) {
    w.usual = true;
    const double rest = f1 - f0 - 16.0 - 18.0 - 12.5;
    if (rest < 60) return w;
    layers = {{"窯業系サイディング", 16.0}, {"通気胴縁", 18.0}, {"柱・間柱", rest}, {"石膏ボード", 12.5}};
    sum = f1 - f0;
  }
  double u = f0;
  bool past = false;
  for (const auto& l : layers) {
    const double next = u + l.thickness * (f1 - f0) / sum;
    Band::Kind kind = past ? Band::Kind::Lining : Band::Kind::Cladding;
    if (!past && says(l.name, {"柱"})) kind = Band::Kind::Stud, past = true, w.stud0 = u, w.stud1 = next;
    else if (!past && says(l.name, {"通気", "胴縁"})) kind = Band::Kind::Air;
    else if (says(l.name, {"シート", "フィルム"})) kind = Band::Kind::Sheet;
    else if (!past && says(l.name, {"合板", "面材", "パーティクル", "MDF", "OSB", "火山性", "けい酸カルシウム", "ダイライト", "ハイベスト", "モイス"})) kind = Band::Kind::Board;
    w.bands.push_back({kind, l.name, u, next});
    u = next;
  }
  w.back = w.stud0;
  for (auto b = w.bands.rbegin(); b != w.bands.rend(); ++b)
    if (b->kind == Band::Kind::Board && std::abs(b->u1 - w.back) < 2.0) w.back = b->u0;
  return w;
}

namespace {
const char* usualWayName(SashWay way, bool toFloor) {
  switch (way) {
    case SashWay::Fixed: return "FIX 窓";
    case SashWay::Sliding: return toFloor ? "引違いの掃き出し窓" : "引違い窓";
    case SashWay::Casement: return "縦すべり出し窓";
    case SashWay::Awning: return "横すべり出し窓";
    case SashWay::Hung: return "上げ下げ窓";
    case SashWay::GlassDoor: return "勝手口のドア";
    case SashWay::EntranceDoor: return "玄関ドア";
  }
  return "";
}
}  // namespace
static bool entrance(const std::string& room) { return says(room, {"玄関", "ホール", "土間", "エントランス", "廊下"}); }
std::string sashWayName(const SashAsk& ask, const std::string& room) {
  const bool door = ask.way == SashWay::GlassDoor || ask.way == SashWay::EntranceDoor, even = !(ask.meet > 0) || std::abs(ask.meet - ask.W / 2) < 1.0;
  std::string name = usualWayName(ask.way, ask.toFloor);
  const bool floor = ask.toFloor;
  if (ask.set == SashSet::Halves) name = floor ? "片引きの掃き出し窓" : "片引き窓";
  else if (ask.set == SashSet::Parting) name = floor ? "両引きの掃き出し窓" : "両引き窓";  // lane sashshape3
  else if (ask.set == SashSet::Triple) name = std::string(ask.active == SashSide::Middle ? "3枚引違い" : "3枚引き") + (floor ? "の掃き出し窓" : "窓");
  else if (ask.set == SashSet::Pocket) name = floor ? "引込みの掃き出し窓" : "引込み窓";
  else if (ask.set == SashSet::Pair) name = std::string(even ? "両開き" : "親子") + (!door ? "の窓" : ask.way == SashWay::GlassDoor ? "のガラスのドア" : "の玄関ドア");
  else if (ask.set == SashSet::Folding) name = door ? "折れ戸" : "折れ戸の窓";
  else if (ask.inward && !door) name = "開き窓";
  constexpr std::string_view kEntrance = "玄関ドア";
  if (const auto at = name.find(kEntrance); at != std::string::npos && !room.empty() && !entrance(room)) name.replace(at, kEntrance.size(), "外部のドア");
  if (ask.inward) name += "（内開き）";
  if (ask.transom > 0) name += "・欄間付き";
  if (ask.raked()) name += "・上の辺が傾く";
  if (ask.depth > 0) name += "・枠の見込み " + figure(ask.depth);
  return name;
}
std::optional<SashAsk> sashAskHere(const Document& document, const Object& wall, const OpeningRow& row, const std::string& room) {
  if (!sashWayHere(document, wall, row, room)) return std::nullopt;
  return askedOf(document, wall, row, room).ask;
}
std::optional<SashWay> sashWayHere(const Document& document, const Object& wall, const OpeningRow& row, const std::string& room) {
  // What the model has there: the drawing is of the same leaf.
  if (row.fittingType == "shutter" || row.fittingType == "hatch") return std::nullopt;  // lane sashshape3: no sash
  const auto stood = draw::openingSash(document, row.host, row.openingId);
  if (!stood.why.empty()) return std::nullopt;  // (the 3D has boxes there: no section of it is drawn)
  if (stood && (stood.ask->sash.way == SashWay::GlassDoor || stood.ask->sash.way == SashWay::EntranceDoor)) return stood.ask->sash.way;
  std::string pivot, opens;
  for (const OpeningSash& s : openingSashes(document, row.host))
    if (s.openingId == row.openingId && !s.stale)
      if (const SashProduct* q = sashProduct(s.choice.product)) opens = q->openingWay;
  if (const auto all = nlohmann::json::parse(attribute(wall, "opening_fittings"), nullptr, false); all.is_object() && all.contains(row.openingId) && all.at(row.openingId).is_object()) {
    const auto& fitting = all.at(row.openingId);
    pivot = fitting.value("pivot", std::string());
    if (opens.empty() && row.fittingType == "window") opens = fitting.value("type_name", std::string());  // a kind made in the model (「上げ下げ窓」)
  }
  if (row.fittingType.empty() && opens.empty() && row.kind == "door") return std::nullopt;
  const bool solid = row.sill < -50.0 || row.glass.find("採光なし") != std::string::npos;  // down to a 土間: the entrance's
  return sashWayOf(row.fittingType, pivot, opens, row.kind == "door", !solid && (row.fittingType.find("glass") != std::string::npos || row.fitting.find("ガラス") != std::string::npos || row.fitting.find("勝手口") != std::string::npos ||
                                                                                     (!room.empty() && !entrance(room))));
}

std::optional<SashStands> standingSash(const DetailContext& c, const OpeningRow& row, const Object& wall, const WallHere& here, Sheet& s, double v, const Window& window) {
  if (here.bands.empty()) return std::nullopt;
  if (!sashWayHere(c.document, wall, row, {})) return std::nullopt;
  const Asked a = askedOf(c.document, wall, row, {});
  if (a.ask.H < 300 || a.ask.W < 300) return std::nullopt;
  const SashSection up = sashSection(a.ask, true);
  const double foot = v - (a.outer ? 0 : a.footIn);
  const auto uOf = [&](double d) { return here.back + up.fin - d; };
  SashStands out;
  out.nose = uOf(up.depth), out.inner = uOf(0), out.sole = foot - (a.ask.toFloor ? 41.5 : 0);
  s.clear(std::min(here.f0, out.nose) - 1, foot, here.f1 + 1, window[3] + 1);
  s.clear(out.nose, out.sole, out.inner, foot + 1);
  drawSash(s, up, {window[0], out.sole - 70, window[2], window[3]}, [&](const gp_Pnt2d& q) { return gp_Pnt2d(uOf(q.Y()), foot + q.X()); });
  double lo = 1e300, hi = -1e300;
  for (const SashProfile& q : up.profiles)
    if (q.role == SashRole::Leaf || q.role == SashRole::Glass)
      for (const gp_Pnt2d& x : q.outline) lo = std::min(lo, x.Y()), hi = std::max(hi, x.Y());
  out.leaf = gp_Pnt2d(lo < hi ? uOf(lo) : out.nose, foot + 90);
  return out;
}

std::optional<PartialDetail> windowDetail(const DetailContext& c, const WindowPlace& p) {
  const OpeningRow& row = *p.row;
  const double k = 5.0;
  // The wall's faces where it is whole over the window, else under it.
  const gp_Pnt at = p.a.Translated(p.along * p.s);
  std::optional<Span> faces;
  for (const double z : {row.bottom + row.shape().topAt(row.width / 2) + 150.0, row.bottom - 150.0}) {
    const gp_Ax3 frame(gp_Pnt(at.X(), at.Y(), z), gp_Dir(p.in.Crossed(gp_Vec(0, 0, 1))), gp_Dir(p.in));
    for (const Span& r : alongCut(cutLoops(c.document.worldShape(*p.wall), frame), false, 0.0))
      if (!faces || r.hi - r.lo > faces->hi - faces->lo) faces = r;
    if (faces) break;
  }
  if (!faces || faces->hi - faces->lo < 80) return std::nullopt;
  const WallHere wall = wallHere(c, *p.wall, faces->lo, faces->hi);
  if (wall.bands.empty()) return std::nullopt;

  // What is asked of the sash.
  const Asked asked = askedOf(c.document, *p.wall, row, p.room);
  const SashAsk& ask = asked.ask;
  const bool outer = asked.outer;
  const double footIn = asked.footIn;
  const std::string &glass = asked.glass, &product = asked.product;
  const double foot = row.bottom - (outer ? 0 : footIn);  // the world height of the frame's lower end
  const SashSection up = sashSection(ask, true), level = sashSection(ask, false);
  if (ask.H < 300 || ask.W < 300) return std::nullopt;
  // Lane sashshape3: the 窓シャッター over it, by the parts the 3D has.
  std::optional<draw::Shutter> cover;
  if (const auto all = nlohmann::json::parse(attribute(*p.wall, "opening_fittings"), nullptr, false); all.is_object() && all.contains(row.openingId) && all.at(row.openingId).is_object() && !ask.raked()) {
    draw::FittingPlace place;
    place.w = row.width, place.h = row.height, place.exterior = true;
    place.frameSide = outer ? 0 : asked.side, place.frameHead = outer ? 0 : asked.headIn, place.frameNose = std::max(0.0, up.depth - up.fin - (wall.back - wall.f0));
    if (const auto of = draw::shutterAskOf(all.at(row.openingId), place); of && of->window) cover = draw::shutterOf(*of);
  }
  const double coverOut = cover ? std::max(0.0, cover->caseDeep) : 0.0;  // off the wall's outer face
  const auto coverPart = [&](Sheet& s, const draw::ShutterPart& q, const std::function<gp_Pnt2d(const gp_Pnt2d&)>& at) {
    const auto put = [&](const Points& l) {
      Points to;
      for (const gp_Pnt2d& x : l) to.push_back(at(x));
      return to;
    };
    std::vector<Points> holes;
    for (const auto& h : q.holes) holes.push_back(put(h));
    if (q.role == draw::ShutterRole::Curtain && !holes.empty()) {  // wound: turn over turn
      double x = 0, y = 0;
      const Points &o = q.outline, &i = q.holes.front();
      for (const gp_Pnt2d& v : o) x += v.X() / o.size(), y += v.Y() / o.size();
      const double r0 = i.front().Distance(gp_Pnt2d(x, y)), r1 = o.front().Distance(gp_Pnt2d(x, y));
      const gp_Pnt2d c0 = at(gp_Pnt2d(x, y));
      for (double r = r1; r > r0 + 3; r -= 9.0) s.circle(c0.X(), c0.Y(), r, kThin);
      return;
    }
    filled(s, put(q.outline), holes);
  };

  const auto uOf = [&](const SashSection& s, double d) { return wall.back + s.fin - d; };
  const double trimTo = wall.f1 + kProud;
  const auto insulation = Modeler::insulationText(*p.wall);
  const MarkOf filling = draw::insulationMarkOf(insulation);
  double clad0 = wall.f0, clad1 = wall.f0, air0 = 0, air1 = 0, lining = wall.stud1;
  std::string cladding, airName, boardName, liningName;
  for (const Band& b : wall.bands) {
    const std::string words = b.name + (wall.usual ? "" : " " + thicknessText(b.u1 - b.u0));
    if (b.kind == Band::Kind::Cladding) clad1 = b.u1, cladding += (cladding.empty() ? "" : "・") + words;
    if (b.kind == Band::Kind::Air) air0 = b.u0, air1 = b.u1, airName = words;
    if (b.kind == Band::Kind::Board) boardName = words;
    if (b.kind == Band::Kind::Lining) liningName += (liningName.empty() ? "" : "・") + words;
  }
  const bool vented = air1 > air0;
  // The vapour barrier on the room's side of an insulation of fibre: 国土交通省「住宅省エネルギー技術講習テキスト 設計・施工編」 図 5.4.2 (防湿フィルム
  // over the lintel, the sill and the posts to the opening's edge); 木造軸組住宅仕様書 7章 4.3 (lapped 30 or more on the wood).
  const bool barrier = filling == MarkOf::Fibre;
  const double filmAt = wall.stud1 + 0.8;
  const double sheetAt = wall.back - 2.0;  // the sheets lie on the board; at the fin they are drawn a little apart

  Sheet out;
  out.k = k;
  const auto deck = ask.toFloor ? deckBeside(c, row) : std::nullopt;
  std::string floorNote, deckNote;
  // A door's leaves, for their hinges, grips and locks (as the 3D has them); of a window none is drawn.
  const bool hasIrons = ask.way == SashWay::EntranceDoor || ask.way == SashWay::GlassDoor;
  const std::vector<SashLeafPlace> places = sashLeaves(ask, asked.hingeLow);
  const auto bar = sashBar(ask);
  double leaf0 = 1e300, leaf1 = -1e300;  // the leaf's faces, d
  for (const SashProfile& q : level.profiles)
    if (q.role == SashRole::Leaf && q.leaf != kSashLight)
      for (const gp_Pnt2d& x : q.outline) leaf0 = std::min(leaf0, x.Y()), leaf1 = std::max(leaf1, x.Y());
  bool moved = false, usualWood = false;
  double lintelBy = 0, sillBy = 0;

  // What is the same up and across: the layers from the frame's end `e` away to `far`, the wood's face at `w0`, the sash's side
  // reached by the sealing at `meets`, the lining's end at `trimBack`.
  const bool siding = draw::parts::isSiding(cladding);
  const double airIn = air1 - 2.5;  // (the sheet lies on what is behind the battens)
  const auto layers = [&](Sheet& s, bool turned, double e, double o, double far, double w0, double meets, double trimBack, bool outside = false, bool foot0 = false) {
    namespace bp = draw::parts;
    const auto lo = [](double a, double b) { return std::min(a, b); };
    const auto hi = [](double a, double b) { return std::max(a, b); };
    const std::vector<std::size_t> open = foot0 ? std::vector<std::size_t>{} : std::vector<std::size_t>{static_cast<std::size_t>(o > 0 ? 2 : 0)};
    laid(s, turned, [&](draw::SectionInk& ink) {
      const double edge = e + o * kJoint, strip = e + o * (kJoint + kFurring);
      bp::sealant(ink, clad0, lo(meets, edge), vented ? airIn : clad1, hi(meets, edge), kDeep, gp_Vec2d(1, 0));
      const Points clad = box(clad0, edge, clad1, far);
      if (siding) bp::sidingPiece(ink, clad, open);
      else ink.body(clad, bp::layerMark(cladding), open, 0.35);
      if (vented) {
        ink.body(box(air0, edge, airIn, strip), MarkOf::TimberMinor, {}, 0.35);
        if (!turned && std::abs(far - strip) > 20) bp::beyond(ink, air0 + 0.3, lo(strip + o * 12, far), airIn, hi(strip + o * 12, far), true);  // the upright ones past the cut
      }
      for (const Band& b : wall.bands)
        if (b.kind == Band::Kind::Board) ink.body(box(b.u0, w0, b.u1, far), MarkOf::Plywood, open, 0.35);
      if (outside) return;
      if (barrier) ink.line(Pen::Visible, {filmAt, lo(w0, far)}, {filmAt, hi(w0, far)}, 0.25);
      bp::board(ink, lining + (barrier ? 1.6 : 0), lo(trimBack, far), wall.f1, hi(trimBack, far), open);
    });
  };

  // ---- The upright section: v counted from the frame's lower end ----
  constexpr double kAside = 205, kInto = 125;
  const bool close = bar && !deck;  // a 無目 is one more piece in the height of the sheet: each piece shorter
  const double reach = close ? 170 : 250, into = close ? 95 : kInto;
  const auto layerAt = [&](double v) { return v * reach / 250; };  // where a name of the wall's layers points, by the length drawn
  const auto headWoods = woods(c, p, {"lintel"}, true, 0.0), footWoods = woods(c, p, {"window_sill"}, true, 0.0);
  const auto piece = [&](bool head) {
    Sheet s;
    s.k = k;
    const double e = head ? ask.H : 0, o = head ? 1 : -1;  // the frame's end, the way out of the opening
    const double inside = intoFor(up, head ? SashSide::High : SashSide::Low, into);
    const Window w{-400, head ? e - inside : -reach, 400, head ? e + reach : inside};
    const double far = e + o * reach;
    // The lintel or the sill: the model's own, where the frame has room; else moved there and told.
    Wood wood{wall.stud0, wall.stud1, 0, wall.stud1 - wall.stud0, ""};
    double tall = 105.0, gap = head ? kFrameGapMm : 0.0;
    std::string name = head ? "まぐさ" : "窓台";
    if (head || !ask.toFloor) {
      const Wood* near = nullptr;
      for (const Wood& q : head ? headWoods : footWoods) {
        const double face = (head ? q.v0 : q.v1) - foot;
        if (std::abs(face - e) < 150 && (!near || std::abs(face - e) < std::abs((head ? near->v0 : near->v1) - foot - e))) near = &q;
      }
      if (near) {
        wood = *near, tall = near->v1 - near->v0, name += " " + near->section;
        const double off = ((head ? near->v0 : near->v1) - foot - e) * o;
        if (off > -0.5 && off < 30) gap = std::max(0.0, off);
        else moved = true, (head ? lintelBy : sillBy) = gap - off;
      } else {
        usualWood = true;
      }
      const double w0 = e + o * gap, w1 = std::clamp(w0 + o * tall, w[1], w[3]);
      if (filling != MarkOf::None) s.mark(box(wall.stud0, w1, wall.stud1, far), filling);
      s.line(wall.stud0, w1, wall.stud0, far, kSeen), s.line(wall.stud1, w1, wall.stud1, far, kSeen);
      s.timberEnd(wood.u0, std::min(w0, w1), wood.u1, std::max(w0, w1));
      s.name((wood.u0 + wood.u1) / 2 + 18, (w0 + w1) / 2 + o * 14, {name});
      for (const Band& b : wall.bands)
        if (b.kind == Band::Kind::Board) s.name((b.u0 + b.u1) / 2, e + o * layerAt(172), {head ? boardName : std::string()});
      // The lining's back is packed out from the wood.
      const double trimBack = head ? e - up.insetHigh + kTrim : up.insetLow - kTrim;
      if ((w0 - trimBack) * o > 2) {
        s.slab(box(wall.stud1 - 50, trimBack, wall.stud1 - 5, w0), kMetal);
        s.mark(box(wall.stud1 - 50, trimBack, wall.stud1 - 5, w0), MarkOf::TimberMinor);
      }
      const double d = up.fin + (wall.back - clad0) - 5.0;
      const double meets = head ? e - frameAt(up, SashSide::High, d) : frameAt(up, SashSide::Low, d);
      layers(s, false, e, o, far, w0, meets, trimBack);
      if (head && !liningName.empty()) s.name(wall.f1 - 4, e + o * layerAt(150), {liningName});
      if (barrier && head) s.name(filmAt, e + o * layerAt(190), {"防湿フィルム（まぐさ・窓台・柱の", "室内側の面まで連続）"});
      if (!insulation.empty() && head) s.name((wall.stud0 + wall.stud1) / 2, (w1 + far) / 2, {insulation});
      // The cladding stops short of the frame; its end is held by a furring strip across.
      if (vented) {
        if (head) s.name((air0 + air1) / 2 - 3, e + o * (kJoint + 14), {"胴縁（枠の四方）"});
        if (head) s.name((air0 + air1) / 2, e + o * layerAt(170), {airName});
      }
      if (head) s.name((clad0 + clad1) / 2, e + o * layerAt(130), {cladding});
      if (head) s.name(clad0 + 4, e + o * kJoint * 0.5, {"シーリング 幅 10・深さ 8", "（奥にバックアップ材）"});
      // The sheets as they lap: at the head and the jambs over the fin and its tape, at the sill the first one under the fin and
      // over the wall's sheet.
      if (head) {
        s.path({gp_Pnt2d(sheetAt + 0.5, e + 62), gp_Pnt2d(sheetAt + 0.5, e + 33), gp_Pnt2d(wall.back - 3.4, e + 29), gp_Pnt2d(wall.back - 3.4, e + 5)}, false, 0.5);
        s.path({gp_Pnt2d(sheetAt, far), gp_Pnt2d(sheetAt, e + 76), gp_Pnt2d(sheetAt - 5, e + 66), gp_Pnt2d(sheetAt - 5, e + 3)}, false, 0.3);
        s.name(wall.back - 3.4, e + 24, {"防水テープ（両面。縦枠も）"});
        s.name(sheetAt, e + layerAt(190), {"透湿防水シート", "（フィンとテープの上に重ねる）"});
      } else {
        s.path({gp_Pnt2d(wall.stud1 - 55, 1.0), gp_Pnt2d(wall.back - 0.6, 1.0), gp_Pnt2d(wall.back - 0.6, -64), gp_Pnt2d(sheetAt - 4, -74), gp_Pnt2d(sheetAt - 4, -118)}, false, 0.3);
        laid(s, false, [&](draw::SectionInk& ink) {
          draw::parts::wallSheet(ink, sheetAt, far, -82, -1, std::nullopt);
          draw::parts::tape(ink, wall.back - 2.6, -58, -5, -1);
        });
        s.name(wall.back - 3.4, -50, {"防水テープ（片面）"});
        s.name(sheetAt - 4, -110, {"先張りの防水シート", "（窓台に掛け、フィンの下）"});
        s.name(sheetAt, -layerAt(190), {"透湿防水シート", "（先張りのシートの下に差し込む）"});
      }
      s.screw(wall.back - 1.3, e + o * 17, 1, 0, 38, 4.0);
      if (head) s.name(wall.back - 1, e + o * 22, {"サッシの釘打ちフィン・ねじ（四方）"});
    }
    if (head && cover) {
      const double lift = row.bottom - foot, mid = row.width / 2;
      const auto at = [&](const gp_Pnt2d& q) { return gp_Pnt2d(wall.f0 - q.X(), q.Y() + lift); };
      for (const draw::ShutterPart& q : cover->parts)
        if (q.across && q.from < mid && q.to > mid) coverPart(s, q, at);
      s.line(wall.f0 - cover->curtain - 16, w[1], wall.f0 - cover->curtain - 16, e, kThin);  // the rail past the cut
      s.name(wall.f0 - cover->caseDeep, e + cover->caseHigh * 0.9, {"窓シャッターの箱（ケース）"});
      if (cover->coil > 0) {
        s.name(wall.f0 - cover->coilD - cover->coil * 0.3, cover->coilZ + lift + cover->coil * 0.3, {"巻き取ったシャッターの幕と軸"});
        s.name(wall.f0 - cover->curtain - 5, e - 8, {"座板（シャッターの下端）"});
      }
      s.name(wall.f0 - cover->curtain - 16, e - 60, {"ガイドレール（両側）"});
    }
    if (!head && ask.toFloor) {
      // Down to a floor: what is under it, as the model has it.
      const gp_Pnt cut = p.a.Translated(p.along * (p.s + row.width * 0.25));
      const Window under{-210, -reach, wall.f1 + 32, 0};
      if (auto made = cutModel(c, gp_Pnt(cut.X(), cut.Y(), foot), p.in, k, under, 60.0, {"room", "furnishing", "entrance_step", "balcony"})) {
        nameMembers(c, *made, gp_Pnt2d(wall.stud0, 0));
        nameFloor(c, *made, foot, {wall.f1 + 24.0, wall.f1 - 20.0});
        Sheet below = std::move(made->sheet);
        // Concrete on both sides (a porch and a 土間): what is left open under the sill is filled with mortar.
        std::vector<Points> stones;
        for (const Object& x : c.document.objects()) {
          const std::string kind = attribute(x, "kind");
          if ((kind.rfind("foundation", 0) != 0 && kind != "porch" && kind != "slab") || kind == "foundation_earth_fill" || !c.document.isVisible(x.id)) continue;
          const auto b = worldBox(c.document, x);
          if (b[0] > b[3] || b[5] < foot - reach || b[2] > foot) continue;
          for (const Points& loop : cutLoops(c.document.worldShape(x), made->spec.frame)) {
            const Points in = inWindow(loop, under);
            if (in.size() < 3) continue;
            stones.push_back(in);
            double u0 = 1e300, u1 = -1e300, v0 = 1e300, v1 = -1e300;
            for (const gp_Pnt2d& q : in) u0 = std::min(u0, q.X()), u1 = std::max(u1, q.X()), v0 = std::min(v0, q.Y()), v1 = std::max(v1, q.Y());
            const char* words = kind == "foundation_earth_floor" ? "土間コンクリート" : kind == "porch" ? "ポーチ" : nullptr;
            if (words && u1 - u0 > 60) below.name(u0 + (u1 - u0) * 0.4, std::max(v0, v1 - 90), {words});
          }
        }
        const double middle = uOf(up, up.depth / 2);
        double left = -1e300, right = 1e300, floor = -reach;
        for (const Span& r : alongCut(stones, false, -60.0)) {
          if (r.hi <= middle) left = std::max(left, r.hi);
          if (r.lo >= middle) right = std::min(right, r.lo);
          if (r.lo < middle && r.hi > middle) left = 1e300;  // no room there
        }
        for (const Span& r : alongCut(stones, true, middle))
          if (r.hi < -60) floor = std::max(floor, r.hi);
        if (left > -1e299 && right < 1e299 && right - left > 20 && right - left < 250) {
          below.mortar(box(left, floor, right, -42.0));
          below.name(middle + 20, (floor - 42) / 2 - 10, {"下枠の下はモルタル詰め"});
        }
        // Lane workset4 (例題F・N: bare concrete here, tiles on the 玄関まわり's sheet): the porch's finish on its bed, as that sheet has it.
        for (const PorchInfo& porch : porchesIn(c.document)) {
          if (porch.slope() || porch.spec.host != row.host || porch.spec.opening != row.openingId) continue;
          double tile = 10, bed = 30, closest = 3000;  // the 玄関's, as given for its earth floor
          for (const EarthFloorShape& e : earthFloorsIn(c.document)) {
            const Object* marker = c.document.find(e.room);
            if (!marker || e.outline.empty()) continue;
            double away = 1e300;
            for (const gp_Pnt& q : e.outline) away = std::min(away, std::hypot(q.X() - cut.X(), q.Y() - cut.Y()));
            if (away > closest) continue;
            closest = away;
            const DetailValues v = detailValuesOf(*marker);
            tile = v.number("doma_finish_thickness").value_or(10), bed = v.number("doma_bed_thickness").value_or(30);
          }
          double top = -1e300, back = -1e300;
          std::vector<Points> loops;
          for (const Object& x : c.document.objects())
            if (attribute(x, "kind") == "porch" && c.document.isVisible(x.id))
              for (Points& loop : cutLoops(c.document.worldShape(x), made->spec.frame)) loops.push_back(std::move(loop));
          for (const Span& r : alongCut(loops, true, under[0] + 30))
            if (r.hi < 5 && r.hi > -reach) top = std::max(top, r.hi);
          if (top < -1e299) break;
          for (const Span& r : alongCut(loops, false, top - 20)) back = std::max(back, r.hi);
          if (top > -41.5) back = std::min(back, uOf(up, up.depth) - 1);
          layTiles(below, tile, bed, under[0], back, top, true, "ポーチの仕上げ " + (porch.spec.finish.empty() ? std::string("タイル（標準）") : porch.spec.finish));
          break;
        }
        // The sill is let into what is there: the wall's layers and the floor stop at it.
        below.clear(uOf(up, up.depth), -41.5, uOf(up, 0), 1.0);
        // The wall goes on under it: its outer layers as over the window, down to where the model's end.
        std::vector<Points> walls;
        for (const Object& x : c.document.objects())
          if (attribute(x, "kind") == "wall" && c.document.isVisible(x.id))
            for (Points& loop : cutLoops(c.document.worldShape(x), made->spec.frame)) walls.push_back(std::move(loop));
        for (const Span& r : alongCut(walls, true, (clad0 + clad1) / 2)) {
          double end = std::max(r.lo, -reach);
          if (r.hi < -60 || end > -110) continue;
          below.clear(clad0 - 1, end - 0.5, wall.stud0 - 0.5, -41.5);
          if (r.lo > -reach + 20) {
            // Its foot: over the 土台水切り, clear of what is in front of it.
            namespace bp = draw::parts;
            double ground = -1e300;
            for (const Span& q : alongCut(stones, true, clad0 - 12))
              if (q.hi < -60) ground = std::max(ground, q.hi);
            below.clear(clad0 - 30, r.lo - 1, clad0 + 0.3, r.lo + 34);
            for (const Points& stone : stones) below.pathIn(stone, {clad0 - 30, r.lo - 1, clad0 + 0.3, r.lo + 34}, kHeavy);
            bp::SillFlashing drip;
            drip.inner = wall.back, drip.tip = clad0 - 12, drip.low = std::max(r.lo - 12, ground + 10), drip.z = drip.low + 26, drip.up = 50;
            laid(below, false, [&](draw::SectionInk& ink) { bp::sillFlashing(ink, drip); });
            below.name(drip.tip, drip.low + 8, {"土台水切り"});
            end = drip.z + bp::standard::kFootGap - 2;
          }
          const double from = deck ? deck->top - deck->thickness - foot : -42.0;
          if (end < from - 30) layers(below, false, from, -1, end, -42.0, from, 0, true, end > r.lo + 1 && r.lo > -reach + 20);
          laid(below, false, [&](draw::SectionInk& ink) { draw::parts::wallSheet(ink, sheetAt, end, -46.0, -1, std::nullopt); });
          if (end <= -reach + 1) below.breaks(wall.f0 - 6, end, wall.f1 + 32, end);
          break;
        }
        // The floor inside, up to the sill: its boards and the finish on them; the wall's lining under it stops at the ceiling.
        const auto acrossOf = [&](const std::array<double, 6>& b) {
          Span u{1e300, -1e300};
          for (const double x : {b[0], b[3]})
            for (const double y : {b[1], b[4]}) {
              const double d = gp_Vec(gp_Pnt(cut.X(), cut.Y(), 0), gp_Pnt(x, y, 0)).Dot(p.in);
              u.lo = std::min(u.lo, d), u.hi = std::max(u.hi, d);
            }
          return u;
        };
        std::optional<Span> boards;
        double boardsFrom = 0;
        std::vector<Window> beams;
        const gp_Vec side = p.in.Crossed(gp_Vec(0, 0, 1));
        for (const auto& part : c.parts) {
          const std::string role = part.value("role", std::string());
          const bool sheathing = role == "floor_sheathing", beam = role.find("beam") != std::string::npos || role.find("girder") != std::string::npos || role == "sill";
          if (!sheathing && !beam) continue;
          const Object* member = c.document.find(part.value("id", std::string()));
          if (!member || !c.document.isVisible(member->id)) continue;
          const auto b = worldBox(c.document, *member);
          if (b[0] > b[3] || b[5] - foot < -90 || b[5] - foot > 30) continue;
          double n0 = 1e300, n1 = -1e300;
          for (const double x : {b[0], b[3]})
            for (const double y : {b[1], b[4]}) n0 = std::min(n0, gp_Vec(gp_Pnt(cut.X(), cut.Y(), 0), gp_Pnt(x, y, 0)).Dot(side)), n1 = std::max(n1, gp_Vec(gp_Pnt(cut.X(), cut.Y(), 0), gp_Pnt(x, y, 0)).Dot(side));
          const Span u = acrossOf(b);
          if (sheathing && u.lo < wall.f1 + 20 && u.hi > wall.f1 + 20 && n0 < 460 && n1 > -460 && (!boards || n0 * n1 < 0)) boards = Span{b[2] - foot, b[5] - foot}, boardsFrom = u.lo;
          if (beam && n0 < 1 && n1 > -1 && u.hi - u.lo < 260 && u.lo < wall.stud1 && u.hi > wall.stud0) beams.push_back({u.lo, std::max(b[2] - foot, -reach - 200), u.hi, b[5] - foot});
        }
        if (boards) {
          const double inner = uOf(up, 0) + 2, edge = wall.f1 + 32, over = (p.floor ? *p.floor - foot : boards->hi) - boards->hi;
          double face = wall.stud1;
          for (const Window& m : beams) {
            below.clear(m[0] + 0.2, std::max(m[1] + 0.2, under[1]), m[2] - 0.2, m[3] - 0.2);
            below.pathIn(box(m[0], m[1], m[2], m[3]), under, kHeavy);
            for (const auto& [a, b] : {std::pair{0, 2}, std::pair{1, 3}}) {
              const Points q = box(m[0], m[1], m[2], m[3]);
              below.pathIn({q[static_cast<std::size_t>(a)], q[static_cast<std::size_t>(b)]}, under, kThin);
            }
            face = std::max(face, m[2]);
          }
          for (const Span& r : alongCut(walls, true, wall.f1 - 4))
            if (r.lo < boards->lo - 60 && r.hi > boards->lo - 30) below.clear(face + 0.4, std::max(r.lo, -reach) - 1, wall.f1 + 1, boards->lo - 0.4);
          below.clear(uOf(up, up.depth), -41.5, uOf(up, 0), 1.0);  // (the beam is let in for the sill)
          for (const Window& m : beams)
            if (m[3] > -41 && m[2] > uOf(up, 0)) below.path({gp_Pnt2d(m[0], -41.5), gp_Pnt2d(uOf(up, 0), -41.5), gp_Pnt2d(uOf(up, 0), m[3])}, false, kHeavy);
          // Lane workset4 (例題F・G: the boards ended in the air over the 土台, which the 土台まわり's sheet has a 際根太 on): what the
          // floor's edge lies on there, unless the model has a member.
          double seat = -1e300;
          for (const Window& m : beams)
            if (m[2] > wall.stud1 - 30) seat = std::max(seat, m[3]);
          if (const double gap = boards->lo - seat; gap > 5 && gap < 130) {
            const bool there = std::any_of(c.parts.begin(), c.parts.end(), [&](const auto& part) {
              const Object* o = c.document.find(part.value("id", std::string()));
              if (!o || !c.document.isVisible(o->id) || part.value("role", std::string()) == "floor_sheathing") return false;
              const auto b = worldBox(c.document, *o);
              if (b[0] > b[3] || std::abs(b[5] - foot - boards->lo) > 5) return false;
              for (const Span& r : alongCut(cutLoops(c.document.worldShape(*o), made->spec.frame), false, boards->lo - gap / 2))
                if (r.lo < wall.stud1 + 5 && r.hi > wall.stud1 - 50) return true;
              return false;
            });
            if (!there) {
              below.clear(wall.stud1 - 45, seat + 0.3, wall.stud1, boards->lo - 0.3);
              below.timberEnd(wall.stud1 - 45, seat, wall.stud1, boards->lo);
              boardsFrom = std::min(boardsFrom, wall.stud1 - 45);  // the boards on to it, as on that sheet
              below.name(wall.stud1 - 14, seat + gap * 0.5, {"際根太 " + figure(gap) + "×45（標準）"});
            }
          }
          below.clear(inner - 2.5, boards->lo + 0.3, edge + 1, 1);
          laid(below, false, [&](draw::SectionInk& ink) {
            if (over > 0.6 && over < 60) draw::parts::finishFloor(ink, inner, edge, boards->hi + over, over, true, true);
            ink.body(box(std::max(inner, boardsFrom), boards->lo, edge, boards->hi), MarkOf::Plywood, {1}, 0.35);
          });
          if (over > 0.6 && over < 60) below.name(edge - 12, boards->hi + over / 2, {p.floorFinish.empty() ? std::string("床の仕上げ（標準）") : "床の仕上げ " + p.floorFinish});
          else floorNote = "要確認：床の下地板の上端が FL と同じで、仕上げの厚さが入る所が無い。仕上げは描いていない（床の構成で、下地を仕上げの厚さだけ下げる）。";
        }
        if (deck) {
          // The balcony's floor to the wall: what is under the sash, and how high the waterproofing goes up there.
          const double t = deck->top - foot, nose = uOf(up, up.depth) - 8, back = wall.back - 0.5, w0 = under[0], low = t - deck->thickness;
          const bool stands = deck->up > 3;  // there is room for an upstand
          const double stop = t > -56 ? nose : back - (stands ? 12 : 0);
          const auto top = [&](double u) { return t + deck->surface(std::max(0.0, wall.f0 - u)); };
          const double soffit = 12, joistTop = top(w0) - kWaterproofDrawn - deck->boards;
          laid(below, false, [&](draw::SectionInk& ink) {
            namespace bp = draw::parts;
            if (stands) {
              const double head = std::min(top(stop) + deck->up, -46.0);
              ink.body({{stop - kWaterproofDrawn - 14, top(stop)}, {stop - kWaterproofDrawn, top(stop)}, {stop - kWaterproofDrawn, top(stop) + 14}}, MarkOf::None, {}, 0.18);
              ink.fill(box(stop - kWaterproofDrawn, top(stop) - kWaterproofDrawn, stop, head), 0x000000);
              ink.body(box(stop, top(stop) - kWaterproofDrawn, back, head), MarkOf::Plywood, {}, 0.35);
            }
            ink.fill({{w0, top(w0) - kWaterproofDrawn}, {stop, top(stop) - kWaterproofDrawn}, {stop, top(stop)}, {w0, top(w0)}}, 0x000000);
            ink.body({{w0, joistTop}, {stop, top(stop) - kWaterproofDrawn - deck->boards}, {stop, top(stop) - kWaterproofDrawn}, {w0, top(w0) - kWaterproofDrawn}}, MarkOf::Plywood, {3}, 0.35);
            const double head = std::min(joistTop, -56.0);
            if (head - low - soffit > 20) bp::timberAlong(ink, w0, low + soffit, back, head, {3}, 0.35);
            bp::board(ink, w0, low, back, low + soffit, {3});
          });
          const std::string proof = deck->waterproof.empty() ? "FRP 防水（標準）" : deck->waterproof;
          below.name(w0 + 40, top(w0 + 40) - kWaterproofDrawn / 2, {"バルコニーの床の防水 " + proof});
          below.name(w0 + 66, top(w0 + 66) - kWaterproofDrawn - deck->boards / 2, {"床の下地板（勾配なり）"});
          below.name(w0 + 80, (low + soffit + joistTop) / 2, {"床の根太"});
          below.name(w0 + 60, low + soffit / 2, {"軒天"});
          if (stands) below.name(stop - kWaterproofDrawn / 2, top(stop) + deck->up * 0.6, {"防水の立上り（サッシの下）"});
          else below.name(stop - 2, top(stop), {"防水の立上りを取る高さがない", "（要確認）"});
          if (deck->rise < kUnderOpening - 0.5)
            deckNote = "要確認：バルコニーの床から下枠まで " + figure(std::round(deck->rise)) + "。防水の立上り（参考の基準 120 以上：住宅瑕疵担保責任保険 設計施工基準 第8条）が取れない。床を下げるか、窓を上げる（バルコニーまわりの詳細図と同じ高さ）。";
        }
        s.append(std::move(below));
      }
    }
    drawSash(s, up, w, [&](const gp_Pnt2d& q) { return gp_Pnt2d(uOf(up, q.Y()), q.X()); });
    for (const SashProfile& t : sashTrim(up, ask.toFloor, trimTo - uOf(up, 0), kTrim)) {
      if ((t.side == SashSide::High) != head) continue;
      const double v0 = t.outline.front().X(), v1 = t.outline[1].X();
      s.finishEnd(uOf(up, 0), v0, trimTo, v1);
      s.name(trimTo - 14, (v0 + v1) / 2, {head ? "額縁" : "額縁（窓台の上）"});
    }
    // What the sash's parts are, once: at the sill.
    const auto nameOf = [&](SashRole role, SashMaterial, const std::string& words, double after, double du, double dv) {
      const SashProfile* found = nullptr;
      double big = 0;
      for (const SashProfile& q : up.profiles) {
        if (q.role != role || (q.side == SashSide::High) != head || q.side == SashSide::Middle) continue;
        if (after >= 0 && q.leaf != static_cast<int>(after)) continue;
        double a0 = 1e300, a1 = -1e300;
        for (const gp_Pnt2d& x : q.outline) a0 = std::min(a0, x.X()), a1 = std::max(a1, x.X());
        if (a1 - a0 > big) big = a1 - a0, found = &q;
      }
      if (!found) return;
      gp_Pnt2d best = found->outline.front();
      for (const gp_Pnt2d& x : found->outline)
        if (x.X() * dv + (up.fin - x.Y()) * du > best.X() * dv + (up.fin - best.Y()) * du) best = x;
      s.name(uOf(up, best.Y()), best.X(), {words});
    };
    if (head) {
      nameOf(SashRole::Frame, SashMaterial::Unknown, "サッシの上枠", -1, -1, 0);
      if (bar) nameOf(SashRole::Leaf, SashMaterial::Unknown, "欄間の FIX の上框", kSashLight, 1, -0.2);
      else nameOf(SashRole::Leaf, SashMaterial::Unknown, ask.way == SashWay::Fixed ? "" : ask.way == SashWay::EntranceDoor ? "扉の小口の枠" : row.kind == "door" && ask.way != SashWay::Sliding ? "扉の上框" : "障子の上框", ask.way == SashWay::Sliding ? 1 : 0, 1, -0.2);
    } else {
      nameOf(SashRole::Frame, SashMaterial::Unknown, up.maker || row.kind == "door" ? "サッシの下枠" : "サッシの下枠（外の面に水抜き穴）", -1, -1, 0);
      if (ask.way == SashWay::EntranceDoor) {
        s.name(uOf(up, leaf1) + 0.5, inside - 20, {"扉の表と裏の鋼板"});
        s.name(uOf(up, (leaf0 + leaf1) / 2), inside - 44, {"扉の芯（断熱材）"});
      }
      nameOf(SashRole::Leaf, SashMaterial::Unknown, ask.way == SashWay::EntranceDoor ? "" : row.kind == "door" && ask.way != SashWay::Sliding ? "扉の下框" : "障子の下框", ask.way == SashWay::Sliding || ask.way == SashWay::Hung ? 1 : 0, 1, 0.2);
      for (const SashProfile& q : up.profiles)
        if (q.role == SashRole::Glass && q.leaf != kSashLight) {
          s.name(uOf(up, q.outline.front().Y()) - 1, inside - 22, {"ガラス" + (glass.empty() ? "（複層）" : " " + glass)});
          break;
        }
    }
    s.pending.erase(std::remove_if(s.pending.begin(), s.pending.end(), [](const auto& n) { return n.lines.front().empty(); }), s.pending.end());
    if (head || !ask.toFloor) s.breaks(wall.f0 - 6, far, wall.f1 + 6, far);
    s.breaks(uOf(up, up.depth) - 4, head ? e - inside : inside, trimTo + 6, head ? e - inside : inside);
    s.line(0, far, 0, head ? e - inside : inside, 0, 0, Pen::Grid);
    return s;
  };
  Sheet head = piece(true), sill = piece(false);
  const double gap = 4 * k;
  const double intoSill = intoFor(up, SashSide::Low, into), intoHead = intoFor(up, SashSide::High, into);
  double down = -(ask.H - intoSill - intoHead) + gap;  // the head brought down to the sill
  if (bar) {  // lane sashshape2: between them the 無目, with the head of the leaves under it and the foot of the light over it
    constexpr double kBeside = 85.0;
    Sheet s;
    s.k = k;
    const Window w{-400, bar->low - kBeside, 400, bar->high + kBeside};
    drawSash(s, up, w, [&](const gp_Pnt2d& q) { return gp_Pnt2d(uOf(up, q.Y()), q.X()); });
    for (const double v : {w[1], w[3]}) s.breaks(uOf(up, up.depth) - 4, v, trimTo + 6, v);
    s.line(0, w[1], 0, w[3], 0, 0, Pen::Grid);
    s.name(uOf(up, 40), (bar->low + bar->high) / 2, {"無目（欄間と" + std::string(ask.way == SashWay::Sliding ? "障子" : "扉") + "の間の横枠）"});
    s.name(uOf(up, 6), bar->low + 12, {"無目の室内側の樹脂"});
    for (const SashProfile& q : up.profiles)
      if (q.role == SashRole::Glass && q.leaf == kSashLight) {
        s.name(uOf(up, q.outline.front().Y()) - 1, w[3] - 14, {"欄間のガラス（FIX）"});
        break;
      }
    s.move(0, intoSill + gap - w[1]);
    down += w[3] - w[1] + gap;
    sill.append(std::move(s));
  }
  head.move(0, down);
  sill.append(std::move(head));
  const double top = ask.H + down;
  // The names: outside on the left, inside on the right.
  {
    std::vector<Sheet::Name> all = std::move(sill.pending), left, right;
    for (auto& n : all) (n.at.X() < wall.back + 3 ? left : right).push_back(std::move(n));
    const double most = top + reach - 2 * k;
    sill.pending = std::move(left);
    sill.column(std::min(uOf(up, up.depth), wall.f0 - coverOut) - 22 * k, false, most, 44);
    sill.pending = std::move(right);
    sill.column(trimTo + 9 * k, true, most, 44);
  }
  const double inner0 = up.insetLow, inner1 = top - up.insetHigh, du = std::min(uOf(up, up.depth), wall.f0 - coverOut);
  sill.dim(du, inner0, du, inner1, -7 * k, 0, sized(ask.H - up.insetLow - up.insetHigh));
  sill.dim(du, -ask.sunk, du, top, -13 * k, 0, sized(ask.H + ask.sunk));
  // (the wall's two sides from its line)
  if (wall.f0 < -1) sill.dim(wall.f0, top + reach, 0, top + reach, 0, 6 * k, figure(-wall.f0));
  if (wall.f1 > 1) sill.dim(0, top + reach, wall.f1, top + reach, 0, 6 * k, figure(wall.f1));
  sill.title((wall.f0 + wall.f1) / 2, -reach - 8 * k, "縦断面（上枠・下枠）");

  // ---- The level section, the outside at the bottom: x to the right, from the window's middle ----
  const auto xOf = [&](double a) { return ask.W / 2 - a; };  // a from the left end as seen from the room
  // The grips on both faces of a leaf and its lock, at the edge `edge` from `from` the way of `o`; into the frame its bolt goes, or
  // into the other leaf. Of a 折れ戸 a pull in the room.
  const auto grips = [&](Sheet& s, const SashLeafPlace& leaf, double from, double o, double edge, bool frame) {
    const double front = uOf(level, leaf1), room = uOf(level, leaf0), x = xOf(leaf.grip), at = from + o * edge, grip = std::abs(x - at);
    if (ask.set == SashSet::Folding) {
      s.slab(box(x - 10, room, x + 10, room + 4), kMetal);
      s.name(x, room + 4, {"引手"});
      return;
    }
    s.slab(box(at + o * 2, front + 7, at + o * (grip + 22), room - 7), kMetal);
    s.black(box(at - o * 13, (front + room) / 2 - 4, at + o * 18, (front + room) / 2 + 4));
    for (const double way : {-1.0, 1.0}) {
      const double face = way < 0 ? front : room;
      s.slab(box(x - 6, face, x + 6, face + way * 26), kMetal);
      s.slab({gp_Pnt2d(x - 13, face + way * 30), gp_Pnt2d(x - 9, face + way * 26), gp_Pnt2d(x + 9, face + way * 26), gp_Pnt2d(x + 13, face + way * 30), gp_Pnt2d(x + 13, face + way * 42), gp_Pnt2d(x + 9, face + way * 46),
              gp_Pnt2d(x - 9, face + way * 46), gp_Pnt2d(x - 13, face + way * 42)}, kSeen);
    }
    // (two that meet have the same: told once)
    const std::string grip0 = "取っ手（内と外）";
    if (std::any_of(s.pending.begin(), s.pending.end(), [&](const auto& n) { return n.lines.front() == grip0; })) return;
    s.name(x, front - 40, {grip0});
    s.name(at + o * 10, (front + room) / 2 - 2, {frame ? "錠（ケースと、枠に入るデッドボルト）" : "錠（ケースと、相手の扉に入るデッドボルト）"});
  };
  const auto posts = woods(c, p, {"column", "through_column", "stud", "jack_stud", "corner_column"}, false, foot + ask.H / 2);
  const auto jamb = [&](double o) {  // o: +1 the page's right
    Sheet s;
    s.k = k;
    const double e = o * ask.W / 2, far = e + o * kAside;
    const Window w{std::min(e - o * kInto, far), -400, std::max(e - o * kInto, far), 400};
    double face = 1e300;
    std::vector<Wood> here;
    for (const Wood& q : posts) {
      const double near = o > 0 ? q.v0 - e : e - q.v1;
      if (near < -6 || near > kAside) continue;
      here.push_back(q), face = std::min(face, near);
    }
    // Lane sashshape3, 引込み: where the leaf goes into the wall: its place behind the board, a thinner post on the room's side of it.
    const bool pocket = ask.set == SashSet::Pocket && (ask.active == SashSide::High) == (o > 0);
    const double room0 = pocket ? uOf(level, sashPocket(ask).first) + 8.0 : 0.0;
    if (pocket) {
      here.clear(), face = 12.5;
      if (wall.stud1 - room0 > 25) here.push_back({room0, wall.stud1, o > 0 ? e + face : e - face - 45.0, o > 0 ? e + face + 45.0 : e - face, "戸袋側の間柱（うすい材。要確認）"});
    }
    if (face > 80) {
      // The model's post is too far for the fin's nails: one beside the frame, as wide as there is room for.
      const double room = here.empty() ? 105.0 : std::clamp(face - 12.5, 30.0, 105.0);
      usualWood = true, face = 12.5;
      here.push_back({wall.stud0, wall.stud1, o > 0 ? e + face : e - face - room, o > 0 ? e + face + room : e - face, room < 104 ? "添え柱" : "柱"});
    }
    face = std::max(face, 0.0);
    if (filling != MarkOf::None) s.mark(box(std::min(e + o * face, far), pocket ? room0 : wall.stud0, std::max(e + o * face, far), wall.stud1), filling);
    s.line(e + o * face, wall.stud0, far, wall.stud0, kSeen), s.line(e + o * face, wall.stud1, far, wall.stud1, kSeen);
    bool named = false;
    std::sort(here.begin(), here.end(), [&](const Wood& a, const Wood& b) { return o * a.v0 < o * b.v0; });
    for (const Wood& q : here) {
      const double x0 = std::max(q.v0, w[0]), x1 = std::min(q.v1, w[2]);
      if (x1 - x0 < 5) continue;
      s.timberEnd(x0, q.u0, x1, q.u1);
      if (!named && o > 0) s.name((x0 + x1) / 2, (q.u0 + q.u1) / 2 + 16, {pocket || q.section == "柱" || q.section == "添え柱" ? q.section : (q.v1 - q.v0 > 60 ? "柱 " : "間柱 ") + q.section});
      named = true;
    }
    if (pocket) {
      if (o < 0 && !here.empty()) s.name(e + o * 35, (room0 + wall.stud1) / 2, {here.front().section});
      const auto [d0, d1] = sashPocket(ask);
      for (const double d : {d0, d1}) s.line(e, uOf(level, d), far, uOf(level, d), kSeen, 1);
      s.line(e + o * 2, room0, far, room0, kThin);
      s.name(e + o * 130, uOf(level, (d0 + d1) / 2), {"戸が入る所（破線）。この範囲に柱・筋かいは置けない"});
    }
    const double trimBack = e - o * (level.insetHigh - kTrim);
    s.slab(box(trimBack, wall.stud1 - 50, e + o * face, wall.stud1 - 5), kMetal);
    s.mark(box(trimBack, wall.stud1 - 50, e + o * face, wall.stud1 - 5), MarkOf::TimberMinor);
    const double d = level.fin + (wall.back - clad0) - 5.0, meets = e - o * frameAt(level, o > 0 ? SashSide::Low : SashSide::High, d);
    layers(s, true, e, o, far, e + o * face, meets, trimBack);
    if (barrier && o > 0) s.name(e + o * 165, filmAt, {"防湿フィルム"});
    s.path({gp_Pnt2d(e + o * 62, sheetAt + 0.5), gp_Pnt2d(e + o * 33, sheetAt + 0.5), gp_Pnt2d(e + o * 29, wall.back - 3.4), gp_Pnt2d(e + o * 5, wall.back - 3.4)}, false, 0.5);
    s.path({gp_Pnt2d(far, sheetAt), gp_Pnt2d(e + o * 76, sheetAt), gp_Pnt2d(e + o * 66, sheetAt - 5), gp_Pnt2d(e + o * 3, sheetAt - 5)}, false, 0.3);
    if (!pocket) s.screw(e + o * 17, wall.back - 1.3, 0, 1, 38, 4.0);
    drawSash(s, level, w, [&](const gp_Pnt2d& q) { return gp_Pnt2d(xOf(q.X()), uOf(level, q.Y())); });
    if (cover) {
      const double edge = ask.W / 2 - (outer ? 0 : asked.side);  // the opening's left end as seen from outside, at the page's left
      for (const draw::ShutterPart& q : cover->parts)
        if (!q.across && (q.outline.front().X() > row.width / 2) == (o > 0)) coverPart(s, q, [&](const gp_Pnt2d& v) { return gp_Pnt2d(v.X() - edge, wall.f0 - v.Y()); });
      if (o > 0) s.name(e + 20, wall.f0 - cover->curtain - 15, {"シャッターのガイドレール"});
    }
    if (hasIrons) {
      // The usual ironmongery: the grips and the lock at the free side, the hinge at the other.
      const SashLeafPlace& leaf = o > 0 ? places.front() : places.back();
      const double edge = o > 0 ? leaf.lo : ask.W - leaf.hi;  // from the frame's end
      if ((leaf.hinge == SashSide::Low) != (o > 0)) {
        if (leaf.grip >= 0) grips(s, leaf, e, -o, edge, true);
      } else {
        const double hung = uOf(level, leaf.pinsAtRoom ? leaf0 : leaf1), way = leaf.pinsAtRoom ? 1 : -1, pin = edge + (leaf.pinsAtRoom ? 7 : -6);
        s.black(box(e - o * (leaf.pinsAtRoom ? edge : edge - 8), hung + way * 3, e - o * (edge + 28), hung));
        s.circle(e - o * pin, hung + way * 8, 6.5, kSeen);
        s.name(e - o * pin, hung + way * 12, {"丁番"});
      }
    }
    s.finishEnd(std::min(trimBack, trimBack - o * kTrim), uOf(level, 0), std::max(trimBack, trimBack - o * kTrim), trimTo);
    if (!ask.toFloor) s.line(trimBack - o * kTrim, trimTo, e - o * kInto, trimTo, kThin);  // the board over the sill, seen below
    if (o > 0) {
      s.name(e - o * 0.6, uOf(level, level.depth - 12), {"サッシの縦枠"});
      s.name(e + o * 84, sheetAt, {"透湿防水シート（テープの上）"});
    }
    s.breaks(far, wall.f0 - 6, far, wall.f1 + 6);
    s.breaks(e - o * kInto, uOf(level, level.depth) - 4, e - o * kInto, trimTo + 6);
    s.line(far, 0, e - o * kInto, 0, 0, 0, Pen::Grid);
    return s;
  };
  Sheet plan;
  plan.k = k;
  Sheet leftJamb = jamb(-1), rightJamb = jamb(1);
  // Where the leaves meet, from the page's left (lane sashshape2: of a 折れ戸 the first fold, and where its two halves meet).
  std::vector<double> joints = sashMeets(ask);
  if (ask.set == SashSet::Folding && !joints.empty()) {
    const std::size_t half = joints.size() / 2;
    joints = ask.active == SashSide::Middle ? std::vector<double>{joints[half], joints[0]} : std::vector<double>{ask.active == SashSide::Low ? joints.front() : joints.back()};
  }
  if (ask.set == SashSet::Parting || ask.set == SashSet::Triple) joints = {joints[1], joints[0]};  // lane sashshape3: the other end's is the same turned over, or its like
  const bool meets = !joints.empty();
  const double each = joints.size() > 1 ? 62.0 : ask.way == SashWay::Sliding ? 80.0 : ask.way == SashWay::Casement ? 90.0 : 115.0, brk = 4 * k;
  const double middle = meets ? joints.size() * each + (joints.size() - 1) * brk / 2 : 0.0;
  // The jambs brought to both sides of the middle.
  const double by = ask.W / 2 - kInto - middle - (meets ? brk : brk / 2);
  leftJamb.move(by, 0), rightJamb.move(-by, 0);
  plan.append(std::move(leftJamb)), plan.append(std::move(rightJamb));
  const double clear = hasIrons ? 7.0 : 0.0;  // the figures clear of the grips
  for (std::size_t n = 0; n < joints.size(); ++n) {
    const double x0 = xOf(joints[n]);  // the joint on the page before it is brought here
    const Window w{x0 - each, -400, x0 + each, 400};
    Sheet s;
    s.k = k;
    drawSash(s, level, w, [&](const gp_Pnt2d& q) { return gp_Pnt2d(xOf(q.X()), uOf(level, q.Y())); });
    if (!ask.toFloor) s.line(w[0], trimTo, w[2], trimTo, kThin);
    for (const double x : {w[0], w[2]}) s.breaks(x, uOf(level, level.depth) - 4, x, trimTo + 6);
    if (ask.set == SashSet::Halves) s.name(x0 - 8, uOf(level, 35), {std::string("召合せの框（室内から見て") + (ask.active == SashSide::Low ? "左" : "右") + "の障子が動き、もう片方は FIX）"});
    else if (ask.set == SashSet::Parting) s.name(x0 - 8, uOf(level, n == 0 ? 25 : 35), {n == 0 ? "突合せの框（中の 2 枚が左右へ動く）" : "召合せの框（両端の FIX の手前を通る）"});
    else if (ask.set == SashSet::Triple) s.name(x0 - 8, uOf(level, 35), {n > 0 ? "中と端の障子の召合せ" : ask.active == SashSide::Middle ? "召合せの框（室内から見て右の障子が一番手前）" : std::string("召合せの框（室内から見て") + (ask.active == SashSide::Low ? "右" : "左") + "の端が FIX、手前の 2 枚が動く）"});
    else if (ask.way == SashWay::Sliding) s.name(x0 - 8, uOf(level, 35), {"召合せの框（室内から見て右の障子が手前）"});
    else {
      bool free = false;
      const bool fold = std::any_of(places.begin(), places.end(), [&](const SashLeafPlace& leaf) { return std::abs((leaf.hinge == SashSide::Low ? leaf.lo : leaf.hi) - joints[n]) < 5.0; });
      for (const SashLeafPlace& leaf : places) {
        const bool atHigh = std::abs(leaf.hi - joints[n]) < 5.0, atLow = std::abs(leaf.lo - joints[n]) < 5.0;
        if (!atHigh && !atLow) continue;
        const double edge = atHigh ? leaf.hi : leaf.lo;
        if ((leaf.hinge == SashSide::Low) == atHigh) {
          free = true;
          if (hasIrons && leaf.grip >= 0) grips(s, leaf, xOf(edge), atHigh ? 1 : -1, 0, false);
        } else if (ask.set == SashSet::Folding) {  // hung on the leaf beside it
          const double face = uOf(level, leaf.pinsAtRoom ? leaf0 : leaf1), way = leaf.pinsAtRoom ? 1 : -1;
          s.black(box(x0 - 30, face + way * 3, x0 + 30, face));
          s.circle(x0, face + way * 8, 6.5, kSeen);
          s.name(x0, face + way * 12, {"扉と扉の丁番"});
        }
      }
      if (free) {
        const double cover = uOf(level, ask.inward ? leaf0 - 2 : leaf1 + 2);
        if (!fold) s.name(x0 + (ask.active == SashSide::Low ? -14 : 14), cover, {"定規縁（先に開く扉に付く）"});
        s.name(x0, uOf(level, (leaf0 + leaf1) / 2 + 7), {fold ? "扉と扉の間の水密材" : "召合せの水密材"});
      }
    }
    // The joints side by side in the middle, the first one at the left.
    s.move(-middle + each + static_cast<double>(n) * (2 * each + brk) - x0, 0);
    plan.append(std::move(s));
  }
  {
    std::vector<Sheet::Name> all = std::move(plan.pending), over, under;
    for (auto& n : all)
      if (!n.lines.front().empty()) (n.at.Y() > wall.back + 3 ? over : under).push_back(std::move(n));
    plan.pending = std::move(over);
    rowNames(plan, trimTo + 7 * k, true);
    plan.pending = std::move(under);
    rowNames(plan, std::min(wall.f0 - (cover ? cover->curtain + 16 : 0.0), uOf(level, level.depth)) - (17 + clear) * k, false);
  }
  const double half = ask.W / 2 - by, low = std::min(uOf(level, level.depth), wall.f0 - (cover ? cover->curtain + 16 : 0.0));
  plan.dim(-half + level.insetHigh, low, half - level.insetLow, low, 0, -(6 + clear) * k, sized(ask.W - level.insetLow - level.insetHigh));
  plan.dim(-half, low, half, low, 0, -(12 + clear) * k, sized(ask.W));
  const auto box0 = plan.extent();
  plan.title(0, box0[1] - 8 * k, "横断面（両側の縦枠" + std::string(meets ? (ask.set == SashSet::Folding ? "と扉の継ぎ目" : "と召合せ") : "") + "。下が外）");

  // Which side is which; clear of the names of a 無目.
  const double halfway = bar ? intoSill + gap / 2 : (inner0 + inner1) / 2;
  const auto side = [&](double u, double v, const char* words, int align) {  // where no other name is
    const auto taken = [&](double y) {
      return std::any_of(sill.view.items.begin(), sill.view.items.end(), [&](const Item& i) {
        return i.kind == Item::Kind::Text && !i.points.empty() && i.hAlign == align && std::abs(i.points[0].X() - u) < 6 * k && std::abs(i.points[0].Y() - y) < 4.4 * k;
      });
    };
    double y = v;
    for (int n = 1; n < 40 && taken(y); ++n) y = v + (n % 2 ? 1 : -1) * ((n + 1) / 2) * 1.5 * k;
    sill.words(u, y, words, 3.0, align);
  };
  side(du - 22 * k, halfway + 2 * k, "室外", 2);
  side(trimTo + 9 * k, halfway, "室内", 0);
  const auto e0 = sill.extent(), e1 = plan.extent();
  // Beside the upright section the level one; under it which window it is, and those that have the same section.
  Sheet which;
  which.k = k;
  constexpr double kFront = 50.0;
  const double small = k / kFront;
  for (Item i : joineryFront(c.document, row, kFront)) {
    for (gp_Pnt2d& q : i.points) q.SetCoord(q.X() * small, q.Y() * small);
    which.view.items.push_back(std::move(i));
  }
  const double fw = row.width * small, fh = row.height * small;
  for (const SashLeafPlace& leaf : hasIrons && ask.set != SashSet::Folding ? places : std::vector<SashLeafPlace>{}) {  // the grip and the lock over it, at the height given or a usual one (no figure written)
    if (leaf.grip < 0) continue;
    const bool fromOutside = gp_Vec(row.normal).Dot(p.in) < 0;
    const double given = std::atof(row.handleHeight.c_str()), z = (given > 0 ? given : 950.0 - std::min(0.0, row.sill)) * small, x = ((fromOutside ? ask.W - leaf.grip : leaf.grip) - (outer ? 0 : asked.side)) * small;
    which.slab(box(x - 13 * small, z - 170 * small, x + 13 * small, z + 170 * small), kMetal);
    which.circle(x, z + 270 * small, 22 * small, kMetal);
  }
  if (ask.way == SashWay::Hung) {  // the front has none: that they go up and down
    for (const double way : {1.0, -1.0}) {
      const double x = fw / 2, z = fh / 2 - way * fh * 0.25, tip = z + way * fh * 0.1, barb = 1.6 * k;
      which.path({gp_Pnt2d(x, z - way * fh * 0.1), gp_Pnt2d(x, tip)}, false, kThin);
      which.path({gp_Pnt2d(x - barb * 0.5, tip - way * barb), gp_Pnt2d(x, tip), gp_Pnt2d(x + barb * 0.5, tip - way * barb)}, false, kThin);
    }
  }
  which.dim(0, 0, fw, 0, 0, -5 * k, sized(row.width));
  which.dim(fw, 0, fw, fh, 5 * k, 0, sized(row.height));
  which.title(fw / 2, -13 * k, std::string("姿図 1:50（") + (gp_Vec(row.normal).Dot(p.in) < 0 ? "室外" : "室内") + "から。寸法は呼び寸法）");
  {
    std::map<std::string, std::pair<std::string, int>> marks;
    for (const OpeningRow* r : p.same) {
      auto& [size, count] = marks[r->mark];
      size = "幅 " + sized(r->width) + "×高さ " + sized(r->height), ++count;
    }
    const double x = std::max(fw, 30.0 * k) + 20 * k;
    double y = std::max(fh, 30.0 * k);
    which.words(x, y, std::string("この断面で作る") + sashWayName(ask, p.room) + (cover ? "・窓シャッター付き" : "") + "（呼び寸法）", 3.0), y -= 2.5 * k;
    which.line(x, y, x + 74 * k, y, kThin, 0, Pen::Text), y -= 3.5 * k;
    const int columns = marks.size() > 9 ? 2 : 1;
    int n = 0;
    const double first = y;
    for (const auto& [mark, m] : marks) {
      if (n == 9 * columns) break;
      const double cx = x + (n / 9) * 62 * k;
      y = first - (n % 9) * 4.2 * k;
      which.words(cx, y, mark + (mark == row.mark ? "（この図）" : ""));
      which.words(cx + 26 * k, y, m.first + (m.second > 1 ? "　" + std::to_string(m.second) + " か所" : ""));
      ++n;
    }
    if (static_cast<int>(marks.size()) > n) which.words(x, first - 9 * 4.2 * k, "ほか " + std::to_string(static_cast<int>(marks.size()) - n) + " 種類（建具表）");
  }
  const auto e2 = which.extent();
  const double beside = e0[2] + 8 * k, room = e0[3] - e0[1], used = (e1[3] - e1[1]) + (e2[3] - e2[1]), between = std::max(8 * k, (room - used) * 0.5);
  const double from = std::min(e0[1] + std::max(0.0, (room - used - between) / 2), e0[1] + 8 * k);
  which.move(beside + std::max(0.0, (e1[2] - e1[0] - (e2[2] - e2[0])) / 2) - e2[0], from - e2[1]);
  plan.move(beside - e1[0], from + (e2[3] - e2[1]) + between - e1[1]);
  out.append(std::move(sill)), out.append(std::move(plan)), out.append(std::move(which));

  PartialDetail made;
  made.name = std::string(kPartialDetailTitle) + "（窓まわり）";
  made.scale = k;
  auto& notes = made.view.calculationNotes;
  notes.push_back("一点鎖線：外壁の通り芯。中ほどは省略（破断線）。断面の寸法は、内側が額縁の内のり、外側がサッシの枠の外形。姿図と一覧は呼び寸法（" + std::string(std::abs(ask.W - row.width) < 0.5 ? "枠の外形 W×H" : "サッシの内のりの基準寸法 w×h") + "。建具表と同じ）。この図の幅：呼び " + sized(row.width) + "、枠の外形 " + sized(ask.W) + "、額縁の内のり " + sized(ask.W - level.insetLow - level.insetHigh) + "。");
  if (!floorNote.empty()) notes.push_back(floorNote);
  if (!deckNote.empty()) notes.push_back(deckNote);
  notes.push_back(std::string("標準の納まりで描いた所：") + (up.maker || level.maker ? "" : "サッシの断面（半外付、複層ガラス）、") +
                  (barrier ? "防湿フィルム、" : "") + "額縁、防水シートとテープの重ね、シーリング、胴縁の割付" + (hasIrons ? ask.set == SashSet::Folding ? "、引手・丁番・上下のレールの位置" : "、取っ手・錠・丁番の位置" : "") + (ask.set == SashSet::Pair ? "、召合せの定規縁と水密材" : "") + (bar ? "、無目" : "") + (ask.way == SashWay::EntranceDoor ? "、扉の中身" : "") + (deck ? "、バルコニーの床の下地と軒天" : "") + "。シートとテープは見えるように離して描いた。変える時は、サッシは開口の「サッシ...」、壁の層は壁の種類で。");
  if (ask.set == SashSet::Pocket) notes.push_back("要確認：引込み戸が入る側の壁は、戸の幅だけ、外側の面材（厚さ 12.5 まで）のすぐ内側を空ける。この範囲の柱・間柱・筋かい・断熱材・電気の配線と、戸を引き出す手掛けは、製品の納まり図と構造の検討で決める。耐力壁には数えない。");
  if (ask.raked()) notes.push_back("上の辺が傾いた窓：縦断面は幅の中央の高さで、上枠は傾きに直角に切った形。上枠と縦枠は、隅で二等分の線で合わせる（標準の形。製品があるかは要確認）。まぐさは水平に描いている。");
  if (ask.depth > 0) notes.push_back("枠の見込みは入れた寸法 " + figure(ask.depth) + " で、室内側へ増減した標準の形。");
  if (cover) notes.push_back("窓シャッターの箱・巻き取り・レール・座板は標準の形。箱の寸法が未入力の時は、巻いた幕が入る大きさで描く（製品の寸法ではない）。");
  if (up.maker) notes.push_back("サッシの断面は、選んだ製品（" + product + "）の図 " + up.source + (level.maker ? "・" + level.source : std::string()) + " の形。");
  if (moved)
    notes.push_back("要確認：" + (lintelBy > 0.5 ? "まぐさはモデルの位置より " + figure(std::round(lintelBy)) + " 上" : std::string()) + (lintelBy > 0.5 && sillBy > 0.5 ? "、" : "") +
                    (sillBy > 0.5 ? "窓台は " + figure(std::round(sillBy)) + " 下" : std::string()) + "に描いた。サッシの枠の外形が入る位置。軸組の材は開口の内のりに付いたままなので、木造架構を作り直すか、窓の大きさ・材の位置を直す。");
  finish(made, std::move(out));
  made.view.spec.kind = draw::ViewKind::Section;  // its key plan in the paper's corner: 1:5 has the width
  draw::Table& t = made.table;
  t.title = "窓まわりの仕様";
  t.headers = {"部位", "内容"};
  t.rows.push_back({"符号", row.mark + (p.room.empty() ? "" : "（" + p.room + "）")});
  t.rows.push_back({"大きさ", "幅 " + sized(row.width) + "×高さ " + sized(row.height)});
  if (!p.heights.empty()) t.rows.push_back({"取付けの高さ", p.heights});
  if (!row.fitting.empty()) t.rows.push_back({"建具", row.fitting});
  if (bar) t.rows.push_back({"欄間", "開口の上端から無目の上端まで " + sized(ask.transom - (outer ? 0 : asked.headIn)) + "、FIX"});
  t.rows.push_back({"サッシ", !product.empty() ? product : !row.product.empty() ? row.product : "標準の半外付サッシ（製品は選んでいない）"});
  if (!glass.empty()) t.rows.push_back({"ガラス", glass});
  if (!row.fireSpec.empty()) t.rows.push_back({"防火設備", row.fireSpec});
  if (!insulation.empty()) t.rows.push_back({"外壁の断熱", insulation});
  t.rows.push_back({"防水の順", "窓台に先張りの防水シート → サッシ → 四方のフィンに防水テープ → 透湿防水シート（窓の下は先張りのシートの下に差し込む） → 胴縁 → 外装材 → シーリング"});
  t.notes.push_back("サッシのまわりの納まりは標準の形です（防水の順とシーリングの寸法は日本サッシ協会「住宅サッシの施工手順について」、防湿フィルムは国土交通省「住宅省エネルギー技術講習テキスト」の開口部まわり）。サッシ・外装材・防水シートの製造者の施工要領が別に定める時は、それによります。");
  if (usualWood) t.notes.push_back("モデルにまぐさ・窓台・柱が無い所は、標準の位置に描いています。");
  return made;
}
}  // namespace sbr::doc::detail
