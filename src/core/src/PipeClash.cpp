// Lane detailrest3 (docs/lanes/detailrest3.md): where a pipe's way goes through the foundation's stem, a column, a beam or a bearing
// wall. Found and named; no way is changed and nothing is judged of the structure: whether the member may be cut is its designer's.
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>

#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Lin.hxx>

#include "WorkMarks.h"
#include "sbr/WallSupport.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::doc {
namespace {
constexpr double kInside = 1.0;    // mm in a member: less is a touch
constexpr double kApart = 300.0;   // two places of a run in one member, nearer than this, are one

struct Kind {
  const char* clash;
  const char* word;
};
const std::map<std::string, Kind>& memberKinds() {
  static const std::map<std::string, Kind> all{
      {"foundation_stem", {"stem", "基礎の立上り"}}, {"column", {"column", "柱"}}, {"through_column", {"column", "通し柱"}},
      {"sill", {"beam", "土台"}}, {"floor_girder", {"beam", "大引"}}, {"floor_beam", {"beam", "床梁"}}, {"rim_beam", {"beam", "胴差"}},
      {"beam", {"beam", "梁"}}, {"girder", {"beam", "梁"}}, {"eave_beam", {"beam", "桁"}}, {"roof_beam", {"beam", "小屋梁"}}};
  return all;
}
const char* toDecide(const std::string& kind) {
  if (kind == "stem") return "スリーブの位置・大きさと補強を基礎の図で決める。または道を変える";
  if (kind == "beam") return "穴・欠き取りをしてよいかを構造の設計者が決める。または道を変える";
  if (kind == "column") return "柱を避けて道を変える";
  return "面材・筋かいを傷めない納まりを決める。または道を変える";
}
std::string attrOf(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

struct Hit {
  gp_Pnt at;
  double inside = 0;  // of the centre line; 0: only the pipe's side
};

// A member's solid, with what looks into it: made once for all the pipes' legs (lane codereview15).
struct Body {
  TopoDS_Shape solid;
  Bnd_Box box;
  std::unique_ptr<IntCurvesFace_ShapeIntersector> cut{};
  std::unique_ptr<BRepClass3d_SolidClassifier> in{};
};
std::vector<Body> bodiesOf(const TopoDS_Shape& shape) {
  std::vector<Body> out;
  for (TopExp_Explorer e(shape, TopAbs_SOLID); e.More(); e.Next()) {
    Body b;
    b.solid = e.Current();
    BRepBndLib::Add(b.solid, b.box);
    out.push_back(std::move(b));
  }
  return out;
}

// The parts of a–b inside the solid.
void insideOf(const gp_Pnt& a, const gp_Pnt& b, Body& body, std::vector<Hit>& out) {
  const double length = a.Distance(b);
  const gp_Dir dir(gp_Vec(a, b));
  if (!body.cut) {
    body.cut = std::make_unique<IntCurvesFace_ShapeIntersector>();
    body.cut->Load(body.solid, 1e-6);
    body.in = std::make_unique<BRepClass3d_SolidClassifier>(body.solid);
  }
  IntCurvesFace_ShapeIntersector& cut = *body.cut;
  cut.Perform(gp_Lin(a, dir), 0.0, length);
  std::vector<double> ts{0.0, length};
  if (cut.IsDone())
    for (int i = 1; i <= cut.NbPnt(); ++i) ts.push_back(cut.WParameter(i));
  std::sort(ts.begin(), ts.end());
  BRepClass3d_SolidClassifier& in = *body.in;
  for (std::size_t i = 1; i < ts.size(); ++i) {
    if (ts[i] - ts[i - 1] <= kInside) continue;
    const gp_Pnt middle = a.Translated(gp_Vec(dir) * ((ts[i] + ts[i - 1]) / 2));
    in.Perform(middle, 1e-6);
    if (in.State() == TopAbs_IN) out.push_back({middle, ts[i] - ts[i - 1]});
  }
}

std::vector<Hit> hitsIn(const std::vector<gp_Pnt>& points, double radius, std::vector<Body>& solids) {
  std::vector<Hit> out;
  for (std::size_t i = 1; i < points.size(); ++i) {
    const gp_Pnt &a = points[i - 1], &b = points[i];
    if (a.Distance(b) < 1e-3) continue;
    Bnd_Box leg;
    leg.Add(a), leg.Add(b);
    leg.Enlarge(std::max(radius, 0.1));
    for (Body& body : solids) {
      if (body.box.IsOut(leg)) continue;
      const std::size_t before = out.size();
      insideOf(a, b, body, out);
      if (out.size() > before || radius <= kInside) continue;
      BRepExtrema_DistShapeShape gap(BRepBuilderAPI_MakeEdge(a, b).Edge(), body.solid);
      if (gap.IsDone() && gap.NbSolution() > 0 && gap.Value() < radius - kInside) out.push_back({gap.PointOnShape1(1), 0});
    }
  }
  return out;
}

std::vector<Hit> merged(std::vector<Hit> hits) {
  std::vector<Hit> out;
  for (const Hit& h : hits) {
    const auto same = std::find_if(out.begin(), out.end(), [&](const Hit& k) { return k.at.Distance(h.at) < kApart + (k.inside + h.inside) / 2; });
    if (same == out.end()) out.push_back(h);
    else if (h.inside > 0 && same->inside == 0) *same = h;
    else same->inside += h.inside;
  }
  return out;
}

// The part of a–b in a box.
std::optional<Hit> insideBox(const gp_Pnt& a, const gp_Pnt& b, const gp_Pnt& lo, const gp_Pnt& hi) {
  double t0 = 0, t1 = 1;
  for (int k = 1; k <= 3; ++k) {
    const double p = b.Coord(k) - a.Coord(k), q0 = lo.Coord(k) - a.Coord(k), q1 = hi.Coord(k) - a.Coord(k);
    if (std::abs(p) < 1e-9) {
      if (q0 >= 0 || q1 <= 0) return std::nullopt;
      continue;
    }
    t0 = std::max(t0, std::min(q0 / p, q1 / p)), t1 = std::min(t1, std::max(q0 / p, q1 / p));
  }
  const double inside = (t1 - t0) * a.Distance(b);
  if (t1 <= t0 || inside <= kInside) return std::nullopt;
  return Hit{a.Translated(gp_Vec(a, b) * ((t0 + t1) / 2)), inside};
}

// Lane codereview15: a stem's place and the sleeve through it are one thing, told in one way (the table of the sleeves has the
// diameter and the bars). A line that ends in the stem or runs on along it is no sleeve: it is to come out of the concrete.
void withTheSleeve(PipeClash& c, const PipeSleeves& all) {
  if (c.kind != "stem" || c.inside <= 0) return;  // only its side is in: no way through
  const auto here = [&](const gp_Pnt& at, double length) { return at.Distance(c.at) <= (length + c.inside) / 2 + kSleeveSameMm; };
  const PipeSleeve* of = nullptr;
  for (const PipeSleeve& s : all.sleeves)
    if (std::find(s.runs.begin(), s.runs.end(), c.run) != s.runs.end() && here(s.at, s.length) && (!of || s.at.Distance(c.at) < of->at.Distance(c.at))) of = &s;
  if (!of) {
    if (std::any_of(all.inside.begin(), all.inside.end(), [&](const PipeInConcrete& p) { return p.run == c.run && here(p.at, p.length); }))
      c.decide = "管の線を基礎のコンクリートの外へ動かす";
    return;
  }
  c.sleeve = of->name(), c.sleeveGiven = !of->sleeve.empty() && !of->bars.empty();
  const std::string given = of->sleeve + (c.sleeveGiven ? "・" : "") + of->bars;
  c.decide = "スリーブ " + c.sleeve + (given.empty() ? "" : "（" + given + "）");
  if (c.sleeveGiven) c.decide += " を入力済み。通してよいかは構造の設計者が確かめる";
  // (Not 「未入力」: the row of the sleeves' table has the word, and 「着工前に確かめる事」 would tell it twice.)
  else c.decide += std::string(" の") + (given.empty() ? "径と補強筋" : of->bars.empty() ? "補強筋" : "径") + "を決めて入れる（表「基礎を貫くスリーブ」）。または道を変える";
}

std::vector<PipeClash> found(const Document& document, const ObjectId& only) {
  std::vector<PipeClash> out;
  std::vector<PipeRun> runs;
  for (PipeRun& r : serviceRunsIn(document))
    if (r.system != "power" && r.points.size() > 1 && (only.empty() || r.id == only)) runs.push_back(std::move(r));
  if (runs.empty()) return out;
  // What a run's ends are called.
  std::map<std::string, std::string> names;
  for (const FixturePlumbing& f : fixturePlumbing(document)) names[f.id] = f.label + (f.room.empty() ? "" : "（" + f.room + "）");
  for (const DrainBasin& b : drainBasins(document)) names["basin:" + std::to_string(b.number)] = b.name;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    const auto& kinds = Modeler::deviceKinds();
    const auto k = std::find_if(kinds.begin(), kinds.end(), [&](const auto& x) { return x.first == d.kind; });
    names[d.id] = k == kinds.end() ? d.kind : k->second;
  }
  const auto nameOf = [&](const std::string& id) { return names.count(id) ? names[id] : std::string("つなぎ先 未入力"); };
  struct Way {
    const PipeRun* run;
    double radius;  // 0: no size
    Bnd_Box box;
  };
  std::vector<Way> ways;
  for (const PipeRun& r : runs) {
    Way w{&r, pipeDiameterOf(r.size).value_or(0) / 2, {}};
    for (const gp_Pnt& p : r.points) w.box.Add(p);
    w.box.Enlarge(std::max(w.radius, 0.1));
    ways.push_back(w);
  }
  const auto add = [&](const Way& w, const std::string& kind, const std::string& member, const ObjectId& id, std::vector<Hit> hits) {
    for (const Hit& h : merged(std::move(hits))) {
      PipeClash c;
      c.run = w.run->id, c.member = id, c.kind = kind, c.memberWords = member;
      c.pipe = runSystemLabel(w.run->system) + (w.run->size.empty() ? "" : " " + w.run->size);
      c.way = nameOf(w.run->from) + " → " + nameOf(w.run->to);
      c.place = gridPlace(document, h.at), c.height = heightFromFloor(document, h.at.Z());
      c.at = h.at, c.inside = h.inside, c.sized = w.radius > 0;
      c.decide = toDecide(kind);
      out.push_back(std::move(c));
    }
  };
  for (const Object& o : document.objects()) {
    if (o.isContainer() || attrOf(o, "display_only") == "true") continue;
    const auto kind = memberKinds().find(attrOf(o, "kind"));
    if (kind == memberKinds().end()) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    std::vector<Body> bodies;
    for (const Way& w : ways) {
      if (box.IsOut(w.box)) continue;
      if (bodies.empty()) bodies = bodiesOf(document.worldShape(o));
      if (bodies.empty()) break;
      add(w, kind->second.clash, kind->second.word, o.id, hitsIn(w.run->points, w.radius, bodies));
    }
  }
  // The bearing walls of the wall calculation, between the faces of the wall drawn there; none drawn there: not told here (the
  // calculation's own check says so).
  std::vector<std::pair<gp_Pnt, gp_Pnt>> boxes;
  const auto walls = construction::drawnWalls(document);
  for (const construction::BearingBand& band : construction::bearingBands(document)) {
    if (band.off) continue;
    double lo = band.line - 52.5, hi = band.line + 52.5;
    for (const construction::DrawnWall& w : walls)
      if (w.alongX == band.alongX && w.across0 <= band.line + 1.0 && w.across1 >= band.line - 1.0 && w.a < band.b - 1.0 && w.b > band.a + 1.0 &&
          w.z0 < band.z1 - 1.0 && w.z1 > band.z0 + 1.0) {
        lo = w.across0, hi = w.across1;
        break;
      }
    boxes.push_back(band.alongX ? std::pair{gp_Pnt(band.a, lo, band.z0), gp_Pnt(band.b, hi, band.z1)}
                                : std::pair{gp_Pnt(lo, band.a, band.z0), gp_Pnt(hi, band.b, band.z1)});
  }
  for (const Way& w : ways) {
    std::vector<Hit> hits;
    for (const auto& [lo, hi] : boxes)
      for (std::size_t i = 1; i < w.run->points.size(); ++i)
        if (const auto hit = insideBox(w.run->points[i - 1], w.run->points[i], lo, hi)) hits.push_back(*hit);
    add(w, "bearing_wall", "耐力壁", {}, std::move(hits));
  }
  static const std::vector<std::string> order{"stem", "beam", "column", "bearing_wall"};
  const auto rank = [&](const PipeClash& c) { return std::find(order.begin(), order.end(), c.kind) - order.begin(); };
  std::stable_sort(out.begin(), out.end(), [&](const PipeClash& a, const PipeClash& b) {
    return rank(a) != rank(b) ? rank(a) < rank(b) : a.memberWords != b.memberWords ? a.memberWords < b.memberWords : a.pipe != b.pipe ? a.pipe < b.pipe : a.place < b.place;
  });
  for (std::size_t i = 0; i < out.size(); ++i) out[i].number = static_cast<int>(i) + 1;
  if (std::any_of(out.begin(), out.end(), [](const PipeClash& c) { return c.kind == "stem"; })) {
    const PipeSleeves sleeves = pipeSleeves(document);
    for (PipeClash& c : out) withTheSleeve(c, sleeves);
  }
  return out;
}
}  // namespace

// (Lane codereview15: kept: the set asks for all of them once a storey, the table and the review again.)
std::vector<PipeClash> pipeClashes(const Document& document, const ObjectId& only) {
  if (!only.empty()) return found(document, only);
  return document.kept<std::vector<PipeClash>>("pipe_clashes", [&] { return found(document, {}); });
}

std::string pipeClashWords(const PipeClash& c) {
  return c.memberWords + "（" + c.place + (c.height.empty() ? "" : "、" + c.height) + "）";
}

std::string pipeClashSummary(const std::vector<PipeClash>& clashes, std::size_t most) {
  std::string out;
  for (std::size_t i = 0; i < clashes.size() && i < most; ++i)
    out += (i ? "、" : "") + std::string("当") + std::to_string(clashes[i].number) + " " + clashes[i].pipe + "と" + pipeClashWords(clashes[i]);
  if (clashes.size() > most) out += "、ほか " + std::to_string(clashes.size() - most) + " か所";
  return out;
}

std::string pipeClashGroups(const std::vector<PipeClash>& clashes) {
  std::string out;
  for (std::size_t i = 0; i < clashes.size();) {
    std::size_t to = i + 1;
    while (to < clashes.size() && clashes[to].pipe == clashes[i].pipe && clashes[to].memberWords == clashes[i].memberWords && clashes[to].number == clashes[to - 1].number + 1) ++to;
    out += (i ? "、" : "") + clashes[i].pipe + "と" + clashes[i].memberWords + "（当" + std::to_string(clashes[i].number) +
           (to - i > 1 ? (to - i > 2 ? "〜" : "・") + std::string("当") + std::to_string(clashes[to - 1].number) : "") + "）";
    i = to;
  }
  return out;
}

draw::Table pipeClashTable(const Document& document) {
  draw::Table t;
  t.title = kPipeClashTitle;
  t.headers = {"番号", "管", "どこから → どこへ", "当たる物", "位置", "高さ（管の芯）", "決める事"};
  bool open = false;
  for (const PipeClash& c : pipeClashes(document)) {
    open = open || !c.sized;
    t.rows.push_back({"当" + std::to_string(c.number), c.pipe, c.way, c.memberWords + (c.inside > 0 ? "" : "（管の側面が掛かる）"), c.place,
                      c.height.empty() ? "―" : c.height, c.decide});
  }
  if (t.rows.empty()) return t;
  t.notes.push_back("描いた配管の道筋が、モデルの基礎の立上り・柱・横架材・耐力壁（壁量計算の区間）の中を通る所。番号は設備図の印と同じ。道は自動では変えていない。");
  t.notes.push_back("通してよいか・穴の大きさ・補強は、この表では決めていない（未評価）。保温材・継手の太さは見ていない。電気の配線・ダクト・冷媒管は対象外。");
  if (open) t.notes.push_back("管径が未入力の管は、管の芯の線だけで見た。");
  return t;
}
}  // namespace sbr::doc
