// Lane elevparts1: see PipeSleeves.h.
#include "sbr/doc/PipeSleeves.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <utility>

#include <BRepClass3d_SolidClassifier.hxx>
#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Lin.hxx>
#include <nlohmann/json.hpp>

#include "DrainHeights.h"
#include "FoundationStems.h"
#include "MarkPlacing.h"
#include "PrecutTables.h"
#include "sbr/doc/Counted.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using draw::placing::thousands;
using nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
// The concrete a sleeve is cast in. Not the 防湿コンクリート nor a 土間: those are laid round the pipes afterwards.
std::string partName(const std::string& kind) {
  static const std::map<std::string, std::string> names = {
      {"foundation_stem", "立上り"},          {"foundation_slab", "耐圧盤"},        {"foundation_footing", "底盤"},
      {"foundation_edge_footing", "根入れ部"}, {"foundation_ground_beam", "地中梁"}, {"foundation_step", "段差の所"},
      {"foundation_pad", "独立基礎"}};
  const auto it = names.find(kind);
  return it == names.end() ? std::string() : it->second;
}
struct Ready {  // lane codereview15: made once for a body, not for every leg of every pipe (例題 H: 0.8 s)
  IntCurvesFace_ShapeIntersector cut;
  std::vector<std::unique_ptr<BRepClass3d_SolidClassifier>> solids;
};
struct Concrete {
  std::string name;
  TopoDS_Shape shape;
  Bnd_Box box;
  mutable std::shared_ptr<Ready> ready{};
};
std::vector<Concrete> concreteOf(const Document& document) {
  std::vector<Concrete> out;
  for (const Object& o : document.objects()) {
    const std::string name = partName(attr(o, "kind"));
    if (name.empty() || o.shape.IsNull() || !counted(document, o)) continue;  // (lane codereview15: hidden, it is cast all the same)
    Concrete c{name, document.worldShape(o), document.worldBounds(o)};
    if (!c.box.IsVoid()) out.push_back(std::move(c));
  }
  return out;
}

struct Span {
  double from, to;  // along the whole line
  std::set<std::string> parts;
};
// The lengths of `points` in the concrete, those that touch one another made one.
std::vector<Span> spansIn(const std::vector<gp_Pnt>& points, const std::vector<Concrete>& all) {
  std::vector<Span> spans;
  double done = 0;
  const auto ready = [](const Concrete& c) -> Ready& {
    if (!c.ready) {
      c.ready = std::make_shared<Ready>();
      c.ready->cut.Load(c.shape, 1e-4);
      for (TopExp_Explorer solid(c.shape, TopAbs_SOLID); solid.More(); solid.Next())
        c.ready->solids.push_back(std::make_unique<BRepClass3d_SolidClassifier>(solid.Current()));
    }
    return *c.ready;
  };
  for (std::size_t i = 0; i + 1 < points.size(); ++i) {
    const gp_Pnt &a = points[i], &b = points[i + 1];
    const double length = a.Distance(b);
    if (length < 1e-6) continue;
    const gp_Dir d(gp_Vec(a, b));
    Bnd_Box line;
    line.Add(a), line.Add(b);
    line.Enlarge(1.0);
    for (const Concrete& c : all) {
      if (c.box.IsOut(line)) continue;
      IntCurvesFace_ShapeIntersector& cut = ready(c).cut;
      cut.Perform(gp_Lin(a, d), 0.0, length);
      std::vector<double> at{0.0, length};
      if (cut.IsDone())
        for (int k = 1; k <= cut.NbPnt(); ++k) at.push_back(std::clamp(cut.WParameter(k), 0.0, length));
      std::sort(at.begin(), at.end());
      for (std::size_t k = 1; k < at.size(); ++k) {
        if (at[k] - at[k - 1] < 0.5) continue;
        const gp_Pnt middle = a.Translated(gp_Vec(d) * ((at[k] + at[k - 1]) / 2));
        for (const auto& in : ready(c).solids) {
          in->Perform(middle, 1e-3);
          if (in->State() != TopAbs_IN) continue;
          spans.push_back({done + at[k - 1], done + at[k], {c.name}});
          break;
        }
      }
    }
    done += length;
  }
  std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.from < b.from; });
  std::vector<Span> out;
  for (Span& s : spans) {
    if (!out.empty() && s.from <= out.back().to + 1.0) {
      out.back().to = std::max(out.back().to, s.to);
      out.back().parts.insert(s.parts.begin(), s.parts.end());
    } else {
      out.push_back(std::move(s));
    }
  }
  return out;
}
std::pair<gp_Pnt, gp_Dir> placeAt(const std::vector<gp_Pnt>& points, double along) {
  std::pair<gp_Pnt, gp_Dir> last{points.front(), gp_Dir(1, 0, 0)};
  for (std::size_t i = 0; i + 1 < points.size(); ++i) {
    const double length = points[i].Distance(points[i + 1]);
    if (length < 1e-6) continue;
    const gp_Dir d(gp_Vec(points[i], points[i + 1]));
    if (along <= length) return {points[i].Translated(gp_Vec(d) * along), d};
    last = {points[i + 1], d};
    along -= length;
  }
  return last;
}
// The first figure of 「100φ」「φ100」「VU100」「20A」: a size to measure from, near enough; 0 with none.
double figureIn(const std::string& words) {
  for (std::size_t i = 0; i < words.size(); ++i)
    if (std::isdigit(static_cast<unsigned char>(words[i]))) {
      double v = 0;
      for (; i < words.size() && std::isdigit(static_cast<unsigned char>(words[i])) && v < 1e5; ++i) v = v * 10 + (words[i] - '0');
      return v < 2000.0 ? v : 0.0;
    }
  return 0.0;
}
std::string joined(const std::vector<std::string>& words, const std::string& between) {
  std::string s;
  for (const std::string& w : words) s += (s.empty() ? "" : between) + w;
  return s;
}
void addOnce(std::vector<std::string>& list, const std::string& word) {
  if (!word.empty() && std::find(list.begin(), list.end(), word) == list.end()) list.push_back(word);
}
std::string pipeWords(const PipeRun& r) { return runSystemLabel(r.system) + (r.size.empty() ? "（径 未入力）" : " " + r.size); }

struct Upright {
  double x0, y0, z0, x1, y1, z1;
  bool bolt;
};
struct Passage {
  double x, y, ax, ay, width;
};
struct Plan {
  double top = 0, stem = 150;
  std::vector<Passage> passages;
  std::shared_ptr<FoundationStems> stems;  // lane drawfix3
};

// What stands or opens near a sleeve, by name. For one through a stem: along the stem; through a slab: the columns only.
void tellNear(PipeSleeve& s, double half, const std::vector<Upright>& uprights, const std::vector<Plan>& plans) {
  double top = plans.empty() ? s.at.Z() : plans.front().top, width = plans.empty() ? 150.0 : plans.front().stem;
  for (const Plan& p : plans)
    if (std::abs(p.top - s.at.Z()) < std::abs(top - s.at.Z())) top = p.top, width = p.stem;
  // from the middle of the stem, a bolt or a column off its line is another stem's
  const double line = std::max(width, 120.0) / 2 + 60.0;
  if (!s.upright())
    for (const Plan& p : plans)
      for (const Passage& w : p.passages) {
        const double dx = s.at.X() - w.x, dy = s.at.Y() - w.y, along = dx * w.ax + dy * w.ay, across = -dx * w.ay + dy * w.ax;
        const double off = std::abs(along) - w.width / 2 - half;
        if (std::abs(across) <= line && std::abs(s.way.X() * w.ax + s.way.Y() * w.ay) < 0.9 && off < kSleevePassageMm)
          s.inPassage = s.inPassage || off < 0.5, addOnce(s.close, off < 0.5 ? std::string("人通口の幅の中") : "人通口の端から " + thousands(off) + " mm");
      }
  double column = 1e300, bolt = 1e300;
  for (const Upright& u : uprights) {
    const double dx = std::max({u.x0 - s.at.X(), s.at.X() - u.x1, 0.0}), dy = std::max({u.y0 - s.at.Y(), s.at.Y() - u.y1, 0.0});
    if (u.bolt) {
      if (s.upright() || !s.open.empty()) continue;  // (lane drawfix3: no height, no distance from a bolt)
      const double down = std::max({u.z0 - s.at.Z(), s.at.Z() - u.z1, 0.0}), plan = std::hypot(dx, dy);
      const bool onLine = std::abs((u.x0 + u.x1) / 2 - s.at.X()) <= line || std::abs((u.y0 + u.y1) / 2 - s.at.Y()) <= line;
      if (onLine) bolt = std::min(bolt, std::hypot(plan, down) - half);
    } else if (std::abs(u.z0 - top) <= 600.0) {
      column = std::min(column, std::hypot(dx, dy) - half);
    }
  }
  if (column < kSleeveColumnMm) addOnce(s.close, column < 0.5 ? std::string("柱の真下") : "柱の脇から " + thousands(column) + " mm");
  if (bolt < kSleeveBoltMm) addOnce(s.close, bolt < 0.5 ? std::string("アンカーボルトに当たる") : "アンカーボルトから " + thousands(bolt) + " mm");
}

constexpr const char* kSleeveOverGround = "排水管が外の地面より上に出る";  // lane drawfix3

std::optional<double> groundOf(const Document& document) {
  std::optional<double> ground = groundLevelStudy(document).glZ;
  if (!ground)
    for (const FloorLevel& l : document.settings().levels)
      if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) ground = l.elevation;
  return ground;
}

PipeSleeves made(const Document& document) {
  PipeSleeves out;
  std::vector<PipeRun> runs;
  std::map<ObjectId, DrainHeights> heights;  // lane drawfix3: a drain is where its slope takes it, not where its line is drawn
  for (PipeRun& r : serviceRunsIn(document))
    if (r.system != "power" && r.points.size() >= 2) {
      DrainHeights h = drainHeights(document, r);
      r.points = h.points;
      heights.emplace(r.id, std::move(h));
      runs.push_back(std::move(r));
    }
  if (runs.empty()) return out;
  const std::vector<Concrete> concrete = concreteOf(document);
  if (concrete.empty()) return out;

  struct Found {
    PipeSleeve s;
    std::set<std::string> parts, systems;
    std::vector<std::string> sleeves, bars;
    double pipe = 0, sleeve = 0;
  };
  std::vector<Found> found;
  for (const PipeRun& r : runs) {
    double length = 0;
    for (std::size_t i = 0; i + 1 < r.points.size(); ++i) length += r.points[i].Distance(r.points[i + 1]);
    for (const Span& span : spansIn(r.points, concrete)) {
      const auto [at, way] = placeAt(r.points, (span.from + span.to) / 2);
      const bool ends = span.from < 1.0 || span.to > length - 1.0;
      if (ends || span.to - span.from > kPipeAlongMm) {
        out.inside.push_back({r.id, pipeWords(r), joined({span.parts.begin(), span.parts.end()}, "・"), at, span.to - span.from, ends});
        continue;
      }
      auto same = std::find_if(found.begin(), found.end(), [&, p = at, w = way](const Found& f) {
        return f.s.at.Distance(p) <= kSleeveSameMm && std::abs(f.s.way.Dot(w)) > 0.9;
      });
      if (same == found.end()) {
        found.push_back({});
        same = std::prev(found.end());
        same->s.at = at, same->s.way = way;
      }
      same->s.length = std::max(same->s.length, span.to - span.from);
      if (std::find(same->s.runs.begin(), same->s.runs.end(), r.id) == same->s.runs.end()) same->s.runs.push_back(r.id);
      same->parts.insert(span.parts.begin(), span.parts.end());
      same->systems.insert(r.system);
      const DrainHeights& h = heights.at(r.id);
      if (!same->s.upright()) {
        if (same->s.open.empty()) same->s.open = h.open;
        same->s.worked = same->s.worked || h.worked;
      }
      addOnce(same->s.pipes, pipeWords(r));
      addOnce(same->sleeves, r.sleeve);
      addOnce(same->bars, r.sleeveBars);
      same->pipe = std::max(same->pipe, figureIn(r.size));
      same->sleeve = std::max(same->sleeve, figureIn(r.sleeve));
    }
  }

  std::vector<Upright> uprights;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if ((kind != "anchor_bolt" && kind != "column" && kind != "through_column") || !counted(document, o)) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    uprights.push_back({lo.X(), lo.Y(), lo.Z(), hi.X(), hi.Y(), hi.Z(), kind == "anchor_bolt"});
  }
  std::vector<Plan> plans;
  for (const Object& root : document.objects()) {
    const json plan = json::parse(attr(root, "foundation_plan"), nullptr, false);
    if (!plan.is_object() || !plan.contains("inputs") || !plan.at("inputs").is_object()) continue;
    Plan p;
    p.stems = std::make_shared<FoundationStems>(document, root.id);
    p.top = plan.value("top_z", 0.0), p.stem = plan.at("inputs").value("stem_width", 150.0);
    const json rows = foundationPassageRows(plan);
    for (const json& w : rows)
      if (w.is_object() && w.contains("at") && w.at("at").is_array() && w.at("at").size() == 2 && w.contains("along") && w.at("along").is_array())
        p.passages.push_back({w.at("at")[0].get<double>(), w.at("at")[1].get<double>(), w.at("along")[0].get<double>(), w.at("along")[1].get<double>(), w.value("width", 600.0)});
    plans.push_back(std::move(p));
  }

  // From the plan's top left, row by row, so that a number is found again.
  std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b) {
    const long long ra = std::llround(a.s.at.Y() / 50.0), rb = std::llround(b.s.at.Y() / 50.0);
    return ra != rb ? ra > rb : std::abs(a.s.at.X() - b.s.at.X()) > 1.0 ? a.s.at.X() < b.s.at.X() : a.s.at.Z() > b.s.at.Z() + 0.5;
  });
  const std::optional<double> ground = groundOf(document);
  for (Found& f : found) {
    f.s.no = static_cast<int>(out.sleeves.size()) + 1;
    f.s.part = joined({f.parts.begin(), f.parts.end()}, "・");
    f.s.sleeve = joined(f.sleeves, "／"), f.s.bars = joined(f.bars, "／");
    tellNear(f.s, std::max(f.pipe, f.sleeve) / 2, uprights, plans);
    // Lane drawfix3: a drain out of the house over the ground: through a stem on its outside.
    if (ground && f.systems.count("drain") && !f.s.upright() && f.s.open.empty())
      if (const double over = f.s.at.Z() + f.pipe / 2 - *ground; over > 0.5)
        for (const Plan& p : plans)
          if (const auto stem = p.stems->at(f.s.at, f.s.way); stem && stem->outer.value_or(false)) {
            addOnce(f.s.close, kSleeveOverGround + std::string("（管の上端が GL＋") + thousands(over) + " mm）");
            break;
          }
    if (f.systems.size() > 1) f.s.close.push_back("違う管が同じ所");
    if (f.sleeve > 0 && f.pipe > 0 && f.sleeve <= f.pipe) f.s.close.push_back("スリーブが管の径以下");
    out.sleeves.push_back(std::move(f.s));
  }
  return out;
}

std::string signedWhole(double v) { return std::abs(v) < 0.5 ? std::string("±0") : (v > 0 ? "+" : "−") + thousands(std::abs(v)); }
std::optional<double> topOver(const Document& document, double z) {
  std::optional<double> top;
  for (const Object& root : document.objects()) {
    const json plan = json::parse(attr(root, "foundation_plan"), nullptr, false);
    if (!plan.is_object() || !plan.contains("top_z") || !plan.at("top_z").is_number()) continue;
    const double t = plan.at("top_z").get<double>();
    if (!top || std::abs(t - z) < std::abs(*top - z)) top = t;
  }
  return top;
}
}  // namespace

std::string numbersTogether(const std::string& letter, std::vector<int> numbers) {
  std::sort(numbers.begin(), numbers.end());
  numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());
  std::string out;
  for (std::size_t i = 0; i < numbers.size();) {
    std::size_t to = i + 1;
    while (to < numbers.size() && numbers[to] == numbers[to - 1] + 1) ++to;
    if (to - i < 3) to = i + 1;  // two are named each
    out += (out.empty() ? "" : "・") + letter + std::to_string(numbers[i]) + (to - i > 1 ? "〜" + letter + std::to_string(numbers[to - 1]) : std::string());
    i = to;
  }
  return out;
}

namespace {
// 「S12」 -> its letter and its number; nothing else is one (「C05」 is a timber's mark).
std::optional<std::pair<std::string, int>> numbered(const std::string& name) {
  for (const std::string letter : {"S", "当"}) {
    if (name.rfind(letter, 0) != 0 || name.size() == letter.size() || name.size() > letter.size() + 4 || name[letter.size()] == '0') continue;
    if (std::all_of(name.begin() + static_cast<std::ptrdiff_t>(letter.size()), name.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
      return std::pair{letter, std::stoi(name.substr(letter.size()))};
  }
  return std::nullopt;
}
}  // namespace

std::vector<std::string> namesTogether(const std::vector<std::string>& names) {
  std::map<std::string, std::vector<int>> of;
  for (const std::string& n : names)
    if (const auto one = numbered(n)) of[one->first].push_back(one->second);
  std::vector<std::string> out;
  std::set<std::string> told;
  for (const std::string& n : names) {
    const auto one = numbered(n);
    if (!one) out.push_back(n);
    else if (told.insert(one->first).second) out.push_back(numbersTogether(one->first, of[one->first]));
  }
  return out;
}

std::vector<int> sleevesNamed(const std::string& words) {
  std::vector<int> out;
  const std::string to = "〜", dot = "・";
  for (std::size_t at = 0; at < words.size();) {
    const std::size_t end = std::min(words.find(dot, at), words.size());
    const std::string part = words.substr(at, end - at);
    at = end + dot.size();
    const std::size_t range = part.find(to);
    const auto a = numbered(part.substr(0, range));
    if (!a || a->first != "S") continue;
    int last = a->second;
    if (range != std::string::npos) {
      const auto b = numbered(part.substr(range + to.size()));
      if (!b || b->first != "S") continue;
      last = b->second;
    }
    for (int k = a->second; k <= last; ++k) out.push_back(k);
  }
  return out;
}

PipeSleeves pipeSleeves(const Document& document) {
  return document.kept<PipeSleeves>("pipe_sleeves", [&] { return made(document); });
}

draw::Table pipeSleeveTable(const Document& document) {
  draw::Table out;
  out.title = kSleeveTableTitle;
  const PipeSleeves all = pipeSleeves(document);
  if (all.sleeves.empty()) return out;
  out.headers = {"番号", "管", "貫く所", "位置（通り芯から）", "芯の高さ（GL から）", "基礎天端から", "スリーブの径", "補強筋", "要確認"};
  const std::optional<double> ground = groundOf(document);
  const auto orNot = [](const std::string& s) { return s.empty() ? std::string("未入力") : s; };
  bool near = false, open = false, worked = false;
  for (const PipeSleeve& s : all.sleeves) {
    const std::optional<double> top = topOver(document, s.at.Z());
    open = open || !s.open.empty(), worked = worked || s.worked;
    out.rows.push_back({s.name(), joined(s.pipes, "・"), s.part, gridPlace(document, s.at.X(), s.at.Y()),
                        s.upright() ? std::string("縦に貫く") : !s.open.empty() ? "未入力（" + s.open + "）" : ground ? signedWhole(s.at.Z() - *ground) + (s.worked ? "（計算）" : "") : std::string("未入力"),
                        s.upright() ? std::string("―") : top && s.open.empty() ? signedWhole(s.at.Z() - *top) : std::string("未入力"), orNot(s.sleeve), orNot(s.bars),
                        s.close.empty() ? std::string("―") : joined(s.close, "・")});
    near = near || !s.close.empty();
  }
  out.notes.push_back("描いた配管の線と基礎のコンクリートが交わる所です。高さは管の芯です。");
  // Lane drawfix3
  if (worked) out.notes.push_back("（計算）の高さは、ますの管底から、管の勾配と長さで出した値です（管の半径は、呼びの径の半分）。");
  if (open)
    out.notes.push_back("高さが未入力の排水管は、線を水平に描いてあるだけです。勾配と、つなぐますの管底を入れる（または、線を勾配のとおりに描く）と、高さが出ます。それまでは、地面・鉄筋・アンカーボルトとの上下の関係は未評価です。");
  out.notes.push_back("防湿コンクリート・土間の貫通は、この表に入れていません。");
  if (near)
    out.notes.push_back("要確認は、スリーブ（無ければ管）の縁から、人通口の端 " + thousands(kSleevePassageMm) + "・柱 " + thousands(kSleeveColumnMm) + "・アンカーボルト " +
                        thousands(kSleeveBoltMm) + " mm より近い物です。この図で見直す所を拾う目安で、法令の値でも強さの判定でもありません。");
  return out;
}

std::string pipeSleeveWords(const Document& document, const ObjectId& run) {
  const PipeSleeves all = pipeSleeves(document);
  std::vector<std::string> through, inside;
  for (const PipeSleeve& s : all.sleeves)
    if (std::find(s.runs.begin(), s.runs.end(), run) != s.runs.end())
      through.push_back(s.name() + "（" + gridPlace(document, s.at.X(), s.at.Y()) + " " + s.part + (s.close.empty() ? "" : "。要確認：" + joined(s.close, "・")) + "）");
  for (const PipeInConcrete& p : all.inside)
    if (p.run == run) inside.push_back(gridPlace(document, p.at.X(), p.at.Y()) + " " + p.part + (p.ends ? "で終わる" : "の中を通る"));
  std::string words;
  if (!through.empty()) words = "基礎を貫く所：" + joined(through, "、");
  if (!inside.empty()) words += (words.empty() ? "" : "\n") + std::string("要確認（基礎のコンクリートの中）：") + joined(inside, "、");
  return words;
}

std::string pipeSleevesJson(const Document& document) {
  const PipeSleeves all = pipeSleeves(document);
  json sleeves = json::array(), inside = json::array();
  const std::optional<double> ground = groundOf(document);
  for (const PipeSleeve& s : all.sleeves) {
    const std::optional<double> top = topOver(document, s.at.Z());
    json row = {{"no", s.name()}, {"part", s.part}, {"at", json::array({s.at.X(), s.at.Y(), s.at.Z()})}, {"place", gridPlace(document, s.at.X(), s.at.Y())},
                {"upright", s.upright()}, {"length", s.length}, {"runs", s.runs}, {"pipes", s.pipes}, {"sleeve", s.sleeve}, {"sleeve_bars", s.bars}, {"near", s.close}};
    const bool known = s.open.empty();  // lane drawfix3
    row["from_ground"] = ground && known ? json(s.at.Z() - *ground) : json(nullptr);
    row["from_top"] = top && known ? json(s.at.Z() - *top) : json(nullptr);
    row["height"] = s.upright() ? "upright" : !known ? "open" : s.worked ? "worked_out" : "drawn";
    if (!known) row["height_open"] = s.open;
    row["in_passage"] = s.inPassage;
    sleeves.push_back(std::move(row));
  }
  for (const PipeInConcrete& p : all.inside)
    inside.push_back({{"run", p.run}, {"pipe", p.pipe}, {"part", p.part}, {"place", gridPlace(document, p.at.X(), p.at.Y())}, {"length", p.length}, {"ends", p.ends}});
  return json{{"sleeves", sleeves}, {"in_concrete", inside}}.dump();
}

namespace {
// What is near a sleeve, without how near (the table has it): the rows of 「着工前に確かめる事」.
std::string closeKind(const std::string& words) {
  const auto begins = [&](const char* w) { return words.rfind(w, 0) == 0; };
  if (begins("人通口の端から")) return "人通口の端に近い（目安 " + thousands(kSleevePassageMm) + " mm）";
  if (begins("柱の脇から")) return "柱の脇に近い（目安 " + thousands(kSleeveColumnMm) + " mm）";
  if (begins("アンカーボルトから")) return "アンカーボルトに近い（目安 " + thousands(kSleeveBoltMm) + " mm）";
  if (begins(kSleeveOverGround)) return kSleeveOverGround;
  return words;
}
}  // namespace

void siteFitsOfTheSleeves(const Document& document, std::vector<SiteFit>& out) {
  const PipeSleeves all = pipeSleeves(document);
  for (const PipeSleeve& s : all.sleeves) {
    if (s.close.empty()) continue;
    SiteFit f;
    f.kind = "sleeve_near";
    f.at = s.at;
    f.ids = s.runs;
    f.text = "基礎を貫く配管 " + s.name() + "（" + gridPlace(document, s.at.X(), s.at.Y()) + "、" + joined(s.pipes, "・") + "）：" + joined(s.close, "・");
    f.todo = "配管の線を動かすか、スリーブの径と補強筋を決めて入れます（近さはこの図の目安で、法令の値ではありません）";
    f.workOnly = true;
    f.name = s.name(), f.table = kSleeveTableTitle;
    for (const std::string& c : s.close) addOnce(f.kinds, std::string(kSleeveTableTitle) + "：" + closeKind(c));
    out.push_back(std::move(f));
  }
  for (const PipeInConcrete& p : all.inside) {
    SiteFit f;
    f.kind = "pipe_in_foundation";
    f.at = p.at;
    f.ids = {p.run};
    f.text = p.pipe + "（" + gridPlace(document, p.at.X(), p.at.Y()) + "）の線が、基礎の" + p.part + "の中" +
             (p.ends ? std::string("で終わっている") : "を " + thousands(p.length) + " mm 通っている");
    f.todo = "配管の線を基礎のコンクリートの外へ動かします";
    f.workOnly = true;
    f.kinds = {"配管の線が、基礎の" + p.part + (p.ends ? "の中で終わっている" : "の中を通っている")};
    f.name = p.pipe + "（" + gridPlace(document, p.at.X(), p.at.Y()) + "）";
    out.push_back(std::move(f));
  }
}
}  // namespace sbr::doc
