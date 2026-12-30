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

#include "DrainHeights.h"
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
  gp_Vec way{0, 0, 0};  // of the leg, for a side alone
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
      if (gap.IsDone() && gap.NbSolution() > 0 && gap.Value() < radius - kInside) out.push_back({gap.PointOnShape1(1), 0, gp_Vec(a, b).Normalized()});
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

std::vector<PipeClash> allClashes(const Document& document) {
  std::vector<PipeClash> out;
  std::vector<PipeRun> runs;
  for (PipeRun& r : serviceRunsIn(document))
    if (r.system != "power" && r.points.size() > 1) r.points = drainHeights(document, r).points, runs.push_back(std::move(r));  // lane drawfix3: as the sleeves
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
  const PipeSleeves all = pipeSleeves(document);
  const std::vector<PipeSleeve>& sleeves = all.sleeves;
  std::map<int, ObjectId> stemOf;  // a sleeve's number -> the stem it goes through
  const auto add = [&](const Way& w, const std::string& kind, const std::string& member, const ObjectId& id, std::vector<Hit> hits) {
    // Lane codereview16: a leg that turns along the stem after its hole, its side in the concrete, is not the hole's: a place of its own.
    std::vector<Hit> beside;
    if (kind == "stem")
      for (auto h = hits.begin(); h != hits.end();) {
        const bool own = h->inside == 0 && std::any_of(sleeves.begin(), sleeves.end(), [&](const PipeSleeve& s) {
          return std::find(s.runs.begin(), s.runs.end(), w.run->id) != s.runs.end() && s.at.Distance(h->at) <= s.length / 2 + kApart && std::abs(gp_Vec(s.way).Dot(h->way)) < 0.9;
        });
        if (own) beside.push_back(*h), h = hits.erase(h);
        else ++h;
      }
    std::vector<Hit> places = merged(std::move(hits));
    const std::size_t holes = places.size();
    for (const Hit& h : merged(std::move(beside))) places.push_back(h);
    for (std::size_t n = 0; n < places.size(); ++n) {
      const Hit& h = places[n];
      if (kind == "stem" && n < holes) {  // lane drawfix2: a hole the foundation's table has a number for is told below, once
        const auto hole = std::find_if(sleeves.begin(), sleeves.end(), [&](const PipeSleeve& s) {
          return std::find(s.runs.begin(), s.runs.end(), w.run->id) != s.runs.end() && s.at.Distance(h.at) <= (s.length + h.inside) / 2 + kSleeveSameMm;
        });
        if (hole != sleeves.end()) {
          stemOf.emplace(hole->no, id);
          continue;
        }
      }
      PipeClash c;
      c.run = w.run->id, c.runs = {w.run->id}, c.member = id, c.kind = kind, c.memberWords = member;
      c.pipe = runSystemLabel(w.run->system) + (w.run->size.empty() ? "" : " " + w.run->size);
      c.way = nameOf(w.run->from) + " → " + nameOf(w.run->to);
      c.place = gridPlace(document, h.at), c.height = heightFromFloor(document, h.at.Z());
      c.at = h.at, c.inside = h.inside, c.sized = w.radius > 0;
      c.decide = toDecide(kind);
      // Lane codereview15: a line that ends in the stem or runs on along it is no sleeve: it is to come out of the concrete.
      if (kind == "stem" && std::any_of(all.inside.begin(), all.inside.end(), [&](const PipeInConcrete& p) {
            return p.run == w.run->id && p.at.Distance(h.at) <= (p.length + h.inside) / 2 + kSleeveSameMm;
          }))
        c.decide = "管の線を基礎のコンクリートの外へ動かす";
      if (n >= holes) c.decide = "管の線を基礎のコンクリートの外へ動かす";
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
  for (const PipeSleeve& s : sleeves) {
    const auto stem = stemOf.find(s.no);
    if (stem == stemOf.end() || s.decided()) continue;
    PipeClash c;
    c.sleeve = s.no, c.member = stem->second, c.kind = "stem", c.memberWords = "基礎の立上り";
    c.runs = s.runs, c.run = s.runs.front(), c.sized = true;
    std::vector<std::string> pipes, routes;
    for (const Way& w : ways) {
      if (std::find(s.runs.begin(), s.runs.end(), w.run->id) == s.runs.end()) continue;
      const std::string pipe = runSystemLabel(w.run->system) + (w.run->size.empty() ? "" : " " + w.run->size), way = nameOf(w.run->from) + " → " + nameOf(w.run->to);
      if (std::find(pipes.begin(), pipes.end(), pipe) == pipes.end()) pipes.push_back(pipe);
      if (std::find(routes.begin(), routes.end(), way) == routes.end()) routes.push_back(way);
      c.sized = c.sized && w.radius > 0;
    }
    for (const std::string& p : pipes) c.pipe += (c.pipe.empty() ? "" : "・") + p;
    for (const std::string& w : routes) c.way += (c.way.empty() ? "" : "／") + w;
    c.place = gridPlace(document, s.at), c.height = s.open.empty() ? heightInStorey(document, s.at.Z()) : "未入力（" + s.open + "）";  // from the GL, as the sleeves' table
    c.at = s.at, c.inside = s.length;
    c.decide = std::string(s.sleeve.empty() && s.bars.empty() ? "スリーブの径と補強筋" : s.sleeve.empty() ? "スリーブの径" : "補強筋") + "を基礎の図で決める。または道を変える";
    out.push_back(std::move(c));
  }
  static const std::vector<std::string> order{"stem", "beam", "column", "bearing_wall"};
  const auto rank = [&](const PipeClash& c) { return std::find(order.begin(), order.end(), c.kind) - order.begin(); };
  std::stable_sort(out.begin(), out.end(), [&](const PipeClash& a, const PipeClash& b) {
    if (a.sleeve != b.sleeve) return a.sleeve > 0 && (b.sleeve == 0 || a.sleeve < b.sleeve);
    return rank(a) != rank(b) ? rank(a) < rank(b) : a.memberWords != b.memberWords ? a.memberWords < b.memberWords : a.pipe != b.pipe ? a.pipe < b.pipe : a.place < b.place;
  });
  int number = 0;
  for (PipeClash& c : out)
    if (c.sleeve == 0) c.number = ++number;
  return out;
}
}  // namespace

// Lane drawfix2: one run's have the numbers the sheets have (they were counted from 当1 again).
std::vector<PipeClash> pipeClashes(const Document& document, const ObjectId& only) {
  std::vector<PipeClash> all = document.kept<std::vector<PipeClash>>("pipe_clashes", [&] { return allClashes(document); });
  if (!only.empty())
    all.erase(std::remove_if(all.begin(), all.end(), [&](const PipeClash& c) { return std::find(c.runs.begin(), c.runs.end(), only) == c.runs.end(); }), all.end());
  return all;
}

std::string pipeClashWords(const PipeClash& c) {
  return c.memberWords + "（" + c.place + (c.height.empty() ? "" : "、" + c.height) + "）";
}

std::string pipeClashSummary(const std::vector<PipeClash>& clashes, std::size_t most) {
  std::string out;
  for (std::size_t i = 0; i < clashes.size() && i < most; ++i)
    out += (i ? "、" : "") + clashes[i].name() + " " + clashes[i].pipe + "と" + pipeClashWords(clashes[i]);
  if (clashes.size() > most) out += "、ほか " + std::to_string(clashes.size() - most) + " か所";
  return out;
}

std::string pipeClashGroups(const std::vector<PipeClash>& clashes) {
  // Lane drawfix2: a pipe and what it meets once, with all its numbers (the sleeves are numbered by their places).
  std::vector<std::pair<std::string, std::vector<std::string>>> groups;
  for (const PipeClash& c : clashes) {
    const std::string words = c.pipe + "と" + c.memberWords;
    auto it = std::find_if(groups.begin(), groups.end(), [&](const auto& g) { return g.first == words; });
    if (it == groups.end()) it = groups.insert(groups.end(), {words, {}});
    it->second.push_back(c.name());
  }
  std::string out;
  for (const auto& [words, names] : groups) {
    std::string numbers;
    for (const std::string& n : namesTogether(names)) numbers += (numbers.empty() ? "" : "・") + n;
    out += (out.empty() ? "" : "、") + words + "（" + numbers + "）";
  }
  return out;
}

draw::Table pipeClashTable(const Document& document) {
  draw::Table t;
  t.title = kPipeClashTitle;
  t.headers = {"番号", "管", "どこから → どこへ", "当たる物", "位置", "高さ（管の芯）", "決める事"};
  bool open = false, sleeves = false;
  for (const PipeClash& c : pipeClashes(document)) {
    open = open || !c.sized;
    sleeves = sleeves || c.sleeve > 0;
    t.rows.push_back({c.name(), c.pipe, c.way, c.memberWords + (c.inside > 0 ? "" : "（管の側面が掛かる）"), c.place,
                      c.height.empty() ? "―" : c.height, c.decide});
  }
  if (t.rows.empty()) return t;
  t.notes.push_back("描いた配管の道筋が、モデルの基礎の立上り・柱・横架材・耐力壁（壁量計算の区間）の中を通る所。番号は設備図の印と同じ。道は自動では変えていない。");
  t.notes.push_back("通してよいか・穴の大きさ・補強は、この表では決めていない（未評価）。保温材・継手の太さは見ていない。電気の配線・ダクト・冷媒管は対象外。");
  if (sleeves)
    t.notes.push_back(std::string("S の番号は、基礎・土台伏図と表「") + kSleeveTableTitle + "」の番号と同じ穴。径と補強筋の両方が決まった穴は、この表に載せない。");
  if (open) t.notes.push_back("管径が未入力の管は、管の芯の線だけで見た。");
  return t;
}
}  // namespace sbr::doc
