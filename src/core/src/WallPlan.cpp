// Lane structfig1 (docs/lanes/structurecalc.md その 19): see WallPlan.h.
#include "sbr/WallPlan.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

#include <gp_Pnt.hxx>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionWall.h"
#include "sbr/FrameLine.h"
#include "sbr/MemberFixes.h"
#include "sbr/PanelWalls.h"
#include "sbr/Probe.h"
#include "sbr/doc/MemberResults.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralSteps.h"
#include "sbr/doc/WallLineCheck.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;
constexpr double kPerMetre = 1.96;  // kN/m for 倍率 1 (WallLineCheck.h)
constexpr double kEnough = 0.985;   // the ratio a choice aims at first: what the whole calculation says of it differs a little
constexpr double kMostRate = 7;     // 倍率 of the walls of one place together, at most (令第46条第4項・昭56建告第1100号: read by ConstructionWall.cpp too)

std::string two(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.2f", v);
  return text;
}
std::string textIn(const json& o, const char* key) { return o.contains(key) && o.at(key).is_string() ? o.at(key).get<std::string>() : std::string(); }
std::optional<double> numberIn(const json& o, const char* key) { return o.contains(key) && o.at(key).is_number() ? std::optional<double>(o.at(key).get<double>()) : std::nullopt; }
std::array<double, 2> pairIn(const json& o, const char* key) {
  if (o.contains(key) && o.at(key).is_array() && o.at(key).size() == 2 && o.at(key)[0].is_number() && o.at(key)[1].is_number()) return {o.at(key)[0].get<double>(), o.at(key)[1].get<double>()};
  const double one = numberIn(o, key).value_or(0);
  return {one, one};
}
json jsonOf(const std::string& text) {
  json v = json::parse(text, nullptr, false);
  return v.is_discarded() ? json() : v;
}

// A line of walls, for the push to + and to −: its allowable force and its stiffness.
struct Line {
  std::string name;
  double at = 0;  // mm
  std::array<double, 2> qa{0, 0}, d{0, 0};
  std::optional<double> before;  // 検定比 now
  double fix = 1;                // what the whole calculation says over what is worked out here
};
struct Direction {
  bool alongX = true;
  double qe = 0, qw = 0;
  bool over = false, known = true;
  std::vector<Line> lines;
};
struct Storey {
  std::string floor, name;
  int number = 1;
  double gx = 0, gy = 0;  // m, the 重心
  double stiff = 0;       // kN/m of stiffness for 1 kN of allowable force
  Direction x, y;
};
// One thing that can be done: a wall put in a bay, or one that is there made better.
struct Act {
  bool raise = false;
  int storey = 1;
  bool alongX = true;
  std::string line, from, to, id, kind, kind2, was, side;
  double at = 0, length = 0;
  json args;
  std::array<double, 2> qa{0, 0};
  std::optional<std::array<double, 2>> d;  // its stiffness, where the calculation has told it (else as the walls there)
  std::string place() const { return from + "〜" + to; }
  std::string spot() const { return raise ? "r/" + id + "/" + side : "a/" + std::to_string(storey) + "/" + place(); }  // whatever its kind
  std::string key() const { return (raise ? "r/" + id : "a/" + std::to_string(storey) + "/" + place()) + "/" + kind + "/" + kind2; }
};
struct Worked {  // what a set of acts does to one storey
  std::map<std::string, double> ratios;  // by the line's name
  double most = 0, eccentricity = 0;     // of one direction
};

std::array<double, 2> times(double v) { return {v, v}; }

Worked workOut(const Storey& s, bool alongX, const std::vector<const Act*>& acts) {
  const auto with = [&](const Direction& d) {
    std::vector<Line> lines = d.lines;
    for (const Act* a : acts) {
      if (a->storey != s.number || a->alongX != d.alongX) continue;
      auto it = std::find_if(lines.begin(), lines.end(), [&](const Line& l) { return std::abs(l.at - a->at) < 60; });
      if (it == lines.end()) {
        Line fresh;
        fresh.name = a->line, fresh.at = a->at;
        it = lines.insert(lines.end(), fresh);
      }
      for (const int k : {0, 1}) it->qa[static_cast<std::size_t>(k)] += a->qa[static_cast<std::size_t>(k)], it->d[static_cast<std::size_t>(k)] += a->d ? (*a->d)[static_cast<std::size_t>(k)] : a->qa[static_cast<std::size_t>(k)] * s.stiff;
    }
    return lines;
  };
  const std::vector<Line> xs = with(s.x), ys = with(s.y), &mine = alongX ? xs : ys;
  const auto stiffness = [](const std::vector<Line>& lines, std::optional<std::size_t> sense) {
    std::vector<doc::LineStiffness> out;
    for (const Line& l : lines) out.push_back({l.at / 1000, sense ? l.d[*sense] : (l.d[0] + l.d[1]) / 2});
    return out;
  };
  const Direction& dir = alongX ? s.x : s.y;
  Worked out;
  for (const std::size_t sense : {std::size_t{0}, std::size_t{1}}) {
    const doc::Torsion t = doc::torsionOf(stiffness(xs, alongX ? std::optional<std::size_t>(sense) : std::nullopt), stiffness(ys, alongX ? std::nullopt : std::optional<std::size_t>(sense)), s.gx, s.gy);
    if (t.known) out.eccentricity = std::max(out.eccentricity, alongX ? t.ratioX : t.ratioY);
    double sum = 0;
    for (const Line& l : mine) sum += l.d[sense];
    for (std::size_t k = 0; k < mine.size(); ++k) {
      const Line& l = mine[k];
      if (sum <= 0 || l.qa[sense] <= 0) continue;
      const double alpha = t.known ? std::max(1.0, (alongX ? t.alphaX : t.alphaY)[k]) : 1, share = l.d[sense] / sum;
      double& r = out.ratios[l.name];
      r = std::max(r, l.fix * std::max(dir.qe * share * alpha, dir.qw * share) / l.qa[sense]);
    }
  }
  for (const auto& [name, r] : out.ratios) out.most = std::max(out.most, r);
  return out;
}

struct House {
  std::vector<Storey> storeys;
  std::map<std::string, std::pair<double, double>> nowMost;  // by "1/X": the ratio and the 偏心率 now
};

// The lines of a wall_lines answer.
House read(const json& walls, const std::vector<std::string>& floors) {
  House out;
  std::map<std::string, std::pair<std::array<double, 2>, std::array<double, 2>>> byId;
  for (const json& w : walls.is_object() ? walls.value("walls", json::array()) : json::array()) byId[textIn(w, "id")] = {pairIn(w, "qa_kn"), pairIn(w, "d_kn_m")};
  for (const json& s : walls.is_object() ? walls.value("storeys", json::array()) : json::array()) {
    Storey one;
    one.floor = textIn(s, "floor"), one.name = textIn(s, "name");
    const auto at = std::find(floors.begin(), floors.end(), one.floor);
    if (at == floors.end()) continue;
    one.number = static_cast<int>(at - floors.begin()) + 1;
    const json center = s.value("center", json::object());
    const auto gx = center.is_object() ? numberIn(center, "x_m") : std::nullopt, gy = center.is_object() ? numberIn(center, "y_m") : std::nullopt;
    one.gx = gx.value_or(0), one.gy = gy.value_or(0);
    double qa = 0, stiff = 0;
    for (const json& d : s.value("directions", json::array())) {
      Direction dir;
      dir.alongX = textIn(d, "direction") == "X";
      dir.qe = numberIn(d, "qe_kn").value_or(0), dir.qw = numberIn(d, "qw_kn").value_or(0);
      dir.over = textIn(d, "status") == "over";
      dir.known = gx && gy && numberIn(d, "qe_kn") && numberIn(d, "qw_kn");
      for (const json& l : d.value("lines", json::array())) {
        Line line;
        line.name = textIn(l, "name"), line.at = numberIn(l, "at_mm").value_or(0);
        const auto e = numberIn(l, "earthquake_ratio"), w = numberIn(l, "wind_ratio");
        if (e || w) line.before = std::max(e.value_or(0), w.value_or(0));
        else dir.known = false;
        dir.over = dir.over || line.before.value_or(0) > 1;
        for (const json& id : l.value("walls", json::array()))
          if (const auto w = id.is_string() ? byId.find(id.get<std::string>()) : byId.end(); w != byId.end()) {
              const auto& [q, k] = w->second;
              for (const std::size_t n : {std::size_t{0}, std::size_t{1}}) line.qa[n] += q[n], line.d[n] += k[n], qa += q[n], stiff += k[n];
            }
        dir.lines.push_back(line);
      }
      (dir.alongX ? one.x : one.y) = dir;
      double most = 0;
      for (const Line& l : dir.lines) most = std::max(most, l.before.value_or(0));
      out.nowMost[std::to_string(one.number) + (dir.alongX ? "/X" : "/Y")] = {most, numberIn(d, "eccentricity").value_or(0)};
    }
    one.y.alongX = false;
    one.stiff = qa > 0 ? stiff / qa : 0;
    for (Direction* d : {&one.x, &one.y}) {  // what is worked out here, held against what the calculation says
      const Worked w = workOut(one, d->alongX, {});
      for (Line& l : d->lines)
        if (const auto it = w.ratios.find(l.name); it != w.ratios.end() && it->second > 0 && l.before) l.fix = *l.before / it->second;
    }
    out.storeys.push_back(one);
  }
  return out;
}

// The fewest of `list` (the best first) that bring every line of the direction to kEnough, with `others` of the storey there too. `enough`: whether they do.
std::vector<const Act*> choose(const Storey& s, bool alongX, const std::vector<const Act*>& list, const std::vector<const Act*>& others, double eccentricityNow, const std::function<bool(const Act&, const std::vector<const Act*>&)>& apart, double aim, bool& enough) {
  std::vector<const Act*> in = others, chosen, left = list;
  const double allowed = std::max(0.15, std::min(eccentricityNow, 0.3));
  const auto cost = [&](const Worked& w) {
    double p = 0;
    for (const auto& [name, r] : w.ratios) p += std::pow(r, 12);
    return std::pow(p, 1.0 / 12) + 0.5 * std::max(0.0, w.eccentricity - allowed) + 5 * std::max(0.0, w.eccentricity - 0.3);
  };
  const auto good = [&](const Worked& w) { return w.most <= aim && w.eccentricity <= std::max(0.3, eccentricityNow) + 1e-9; };
  Worked now = workOut(s, alongX, in);
  while (!good(now) && !left.empty()) {
    std::size_t best = left.size();
    double least = cost(now) - 1e-6;
    for (std::size_t k = 0; k < left.size(); ++k) {
      if (apart(*left[k], chosen)) continue;
      in.push_back(left[k]);
      const double c = cost(workOut(s, alongX, in));
      in.pop_back();
      if (c < least - 1e-9) least = c, best = k;
    }
    if (best == left.size()) break;
    in.push_back(left[best]), chosen.push_back(left[best]);
    left.erase(left.begin() + static_cast<std::ptrdiff_t>(best));
    now = workOut(s, alongX, in);
  }
  enough = good(now);
  if (enough)  // what the later ones made needless
    for (std::size_t k = 0; k < chosen.size();) {
      std::vector<const Act*> without = others;
      for (const Act* a : chosen)
        if (a != chosen[k]) without.push_back(a);
      if (good(workOut(s, alongX, without))) chosen.erase(chosen.begin() + static_cast<std::ptrdiff_t>(k));
      else ++k;
    }
  return chosen;
}

struct Totals {
  int over = 0;
  std::optional<double> most;
  void add(const std::string& status, const std::optional<double>& ratio) {
    over += status == "over";
    if (ratio && (!most || *ratio > *most)) most = ratio;
  }
};
}  // namespace

std::vector<FreeWallBay> freeWallBays(const doc::Modeler& m, const json& quantity) {
  const doc::Document& d = m.document();
  std::vector<FreeWallBay> out;
  std::vector<doc::ObjectId> drawn;
  std::map<std::string, double> lineAt;
  for (const auto& o : d.objects()) {
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall") drawn.push_back(o.id);
    if (const auto* g = o.kind() == doc::ObjectKind::Guide && !o.name.empty() ? std::get_if<doc::GuideLine>(&o.recipe.base) : nullptr) {
      const gp_Pnt p = g->point.Transformed(d.worldTransform(o));
      if (o.name[0] == 'X') lineAt.emplace(o.name, p.X());
      if (o.name[0] == 'Y') lineAt.emplace(o.name, p.Y());
    }
  }
  if (drawn.empty()) return out;
  std::set<std::string> semi;  // counted with a wall put in the same place
  const json saved = jsonOf(d.settings().wallCalculation);
  std::vector<std::string> floors;
  if (saved.is_object()) {
    for (const json& w : saved.value("walls", json::array()))
      if (w.contains("semi")) semi.insert(textIn(w, "id"));
    for (const json& f : saved.value("floors", json::array())) floors.push_back(textIn(f, "id"));
  }
  const auto along = [](const std::string& at, bool x) {  // "X3/Y1": the name of the line it stands on
    const auto slash = at.find('/');
    return slash == std::string::npos ? std::string() : x ? at.substr(slash + 1) : at.substr(0, slash);
  };
  const json choices = bearingWallChoices(m, drawn), rows = choices.value("intervals", json::array()), walls = quantity.is_object() ? quantity.value("walls", json::array()) : json::array();
  for (const json& iv : rows) {
    if (iv.contains("blocked")) continue;
    FreeWallBay b;
    b.storey = iv.value("storey", 0), b.from = textIn(iv, "from"), b.to = textIn(iv, "to"), b.length = iv.value("length_mm", 0.0), b.args = iv.at("args");
    if (along(b.from, true).empty()) continue;
    if (along(b.from, true) == along(b.to, true)) b.alongX = true;
    else if (along(b.from, false) == along(b.to, false)) b.alongX = false;
    else continue;
    b.line = along(b.from, b.alongX);
    const auto across = lineAt.find(b.line), from = lineAt.find(along(b.from, !b.alongX)), to = lineAt.find(along(b.to, !b.alongX));
    b.placed = across != lineAt.end() && from != lineAt.end() && to != lineAt.end();
    if (b.placed) {
      b.at = across->second, b.low = std::min(from->second, to->second), b.high = std::max(from->second, to->second);
      const std::string floor = b.storey >= 1 && b.storey <= static_cast<int>(floors.size()) ? floors[static_cast<std::size_t>(b.storey) - 1] : std::to_string(b.storey);
      // Not over a wall that is counted already (it would be refused).
      if (std::any_of(walls.begin(), walls.end(), [&](const json& w) {
            if (semi.count(textIn(w, "id")) || w.value("floor", json()) != floor || w.value("direction", json()) != (b.alongX ? "X" : "Y") || !w.contains("start") || !w.contains("end")) return false;
            const json s = w.at("start"), e = w.at("end");
            if (!s.is_array() || !e.is_array() || s.size() < 2 || e.size() < 2) return false;
            const std::size_t run = b.alongX ? 0 : 1, off = 1 - run;
            const double l = std::min(s[run].get<double>(), e[run].get<double>()), h = std::max(s[run].get<double>(), e[run].get<double>());
            return std::abs(s[off].get<double>() - b.at) < 100 && std::min(h, b.high) - std::max(l, b.low) > 10;
          }))
        continue;
    }
    out.push_back(b);
  }
  return out;
}

json wallPlan(const doc::Modeler& m, const json& args, const std::function<void(int, const std::string&)>& progress) {
  SBR_PROBE("wall plan");
  const auto step = [&](int percent, const std::string& what) {
    if (progress) progress(percent, what);
  };
  json out = {{"plan", "walls"}, {"status", "none"}, {"proposals", json::array()}, {"not_proposed", json::array()}};
  const auto told = [&](const std::string& why, const std::string& chapter = "wall_lines") {
    json n = {{"why", why}};
    if (!chapter.empty()) n["chapter"] = chapter;
    if (std::find(out["not_proposed"].begin(), out["not_proposed"].end(), n) == out["not_proposed"].end()) out["not_proposed"].push_back(std::move(n));
  };
  step(3, "今の検定比を計算しています");
  const doc::Document& d = m.document();
  doc::StructuralChain chain(d);
  const json linesNow = jsonOf(chain.answer("wall_lines"));
  const json saved = jsonOf(d.settings().wallCalculation);
  std::vector<std::string> floors;
  for (const json& f : saved.is_object() ? saved.value("floors", json::array()) : json::array()) floors.push_back(textIn(f, "id"));
  House house = read(linesNow, floors);
  struct Part {
    std::size_t storey;
    bool alongX;
  };
  std::vector<Part> parts;
  const auto nameOf = [&](const Storey& s, bool alongX) { return std::to_string(s.number) + "階 " + (alongX ? "X" : "Y") + " 方向"; };
  for (std::size_t k = 0; k < house.storeys.size(); ++k)
    for (const bool alongX : {true, false}) {
      const Direction& dir = alongX ? house.storeys[k].x : house.storeys[k].y;
      if (!dir.over) continue;
      if (dir.known) parts.push_back({k, alongX});
      else told(nameOf(house.storeys[k], alongX) + "：まだ「未評価」の通りがあるので、何枚要るか決められません。先に足りない入力を入れます");
    }
  if (parts.empty()) {
    if (out["not_proposed"].empty()) told("超えている通りはありません");
    return out;
  }

  // ---- what can be done
  step(10, "壁を足せる所を探しています");
  const auto counted = checkWallQuantity(d);
  const json quantity = counted ? jsonOf(*counted) : json::object();
  const json table = quantity.is_object() && quantity.contains("table_snapshot") ? quantity.at("table_snapshot") : jsonOf(wallTables()), current = jsonOf(wallTables());
  const auto rowOf = [&](const std::string& kind) {
    for (const json* t : {&table, &current})
      if (t->is_object() && t->contains("entries") && t->at("entries").contains(kind)) return t->at("entries").at(kind);
    return json();
  };
  const auto nameOfKind = [&](const std::string& kind) {
    const json row = rowOf(kind);
    return row.is_object() ? row.value("name", kind) : kind;
  };
  const auto rateOf = [&](const std::string& kind) {
    const json row = rowOf(kind);
    return row.is_object() ? numberIn(row, "ratio").value_or(0) : 0.0;
  };
  const auto isBrace = [&](const std::string& kind) {
    const json row = rowOf(kind);
    return row.is_object() && row.value("brace", false);
  };
  const auto isBoard = [&](const std::string& kind) {
    const json row = rowOf(kind);
    return row.is_object() && !row.value("brace", false) && !panelItemOf(row, kind).empty();
  };
  std::set<std::string> semi;
  std::map<std::string, std::string> second;  // the 面材 counted with a 筋かい
  for (const json& w : saved.value("walls", json::array())) {
    if (w.contains("semi")) semi.insert(textIn(w, "id"));
    second[textIn(w, "id")] = textIn(w, "spec2");
  }
  std::map<std::string, int> used;
  const json countedWalls = quantity.is_object() ? quantity.value("walls", json::array()) : json::array();
  for (const json& w : countedWalls)
    if (!semi.count(textIn(w, "id")) && textIn(w, "status") == "evaluated") ++used[textIn(w, "spec")];
  std::string own;
  for (const auto& [spec, n] : used)
    if ((isBrace(spec) ? bearingWallKinds().at("kinds").contains(spec) : isBoard(spec)) && (own.empty() || n > used.at(own))) own = spec;
  if (args.contains("kinds") && args.at("kinds").is_array() && !args.at("kinds").empty() && args.at("kinds")[0].is_string()) own = args.at("kinds")[0].get<std::string>();
  if (own.empty() || rateOf(own) <= 0) {
    told("同じ種類の壁を、壁倍率の表から読めません。ツール › 木造 › 耐力壁を入れる... で足します");
    return out;
  }
  const std::vector<std::string> boards = {"plywood_n50_150", "plywood_cn50_75_9"};
  const std::vector<FreeWallBay> bays = freeWallBays(m, quantity);
  // A wall downstairs over a 土台 there is stands on the foundation as it is; another needs a 土台 and a 立上り of its own: looked at after the others.
  std::vector<std::array<double, 4>> sills;
  for (const auto& o : d.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || k->second != "sill" || o.attributes.count("display_only")) continue;
    const Bnd_Box box = lineBounds(d, o);
    if (box.IsVoid()) continue;
    const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
    sills.push_back({lo.X(), lo.Y(), hi.X(), hi.Y()});
  }
  const auto seated = [&](const FreeWallBay& b) {
    if (b.storey != 1) return true;
    const double s = (b.low + b.high) / 2, x = b.alongX ? s : b.at, y = b.alongX ? b.at : s;
    return std::any_of(sills.begin(), sills.end(), [&](const auto& r) {
      return x > r[0] - 1 && x < r[2] + 1 && y > r[1] - 1 && y < r[3] + 1 && (b.alongX ? r[2] - r[0] > r[3] - r[1] : r[3] - r[1] > r[2] - r[0]);
    });
  };
  // What a wall of a kind takes for a metre, as the calculation has it for those of the storey; else 倍率 × 1.96.
  const auto perMetre = [&](int storey, const std::string& kind, const std::string& kind2) {
    std::array<double, 2> sum{0, 0};
    double length = 0;
    for (const json& w : linesNow.value("walls", json::array())) {
      if (textIn(w, "floor") != floors[static_cast<std::size_t>(storey) - 1] || textIn(w, "spec") != kind || !second[textIn(w, "id")].empty() || semi.count(textIn(w, "id"))) continue;
      const auto q = pairIn(w, "qa_kn");
      const double l = std::abs(numberIn(w, "to_mm").value_or(0) - numberIn(w, "from_mm").value_or(0));
      if (q[0] <= 0 || l <= 0) continue;
      sum[0] += q[0], sum[1] += q[1], length += l / 1000;
    }
    // (a single 筋かい leans one way or the other: they are put in by turns, so the two ways are taken alike)
    const double one = length > 0 ? (sum[0] + sum[1]) / 2 / length : rateOf(kind) * kPerMetre;
    return times(std::min(one + (kind2.empty() ? 0 : rateOf(kind2) * kPerMetre), kMostRate * kPerMetre));
  };
  std::set<std::string> banned;                                         // keys, and spots
  std::set<std::pair<std::string, std::string>> clash;                  // spots that cannot both be
  std::map<std::string, std::pair<std::array<double, 2>, std::array<double, 2>>> learned;  // what the calculation said of one tried: force, stiffness
  const auto known = [&](Act& a) {
    if (const auto it = learned.find(a.key() + a.side); it != learned.end()) a.qa = it->second.first, a.d = it->second.second;
  };
  bool faces = false;                                                   // the other face is looked at too
  const auto additions = [&](const Storey& s, bool alongX, const std::string& kind, const std::string& kind2, bool anywhere) {
    std::vector<Act> list;
    const double least = isBrace(kind) ? 900 : 600;  // 告示1100号: a wall shorter than that is not counted
    for (const FreeWallBay& b : bays) {
      if (b.storey != s.number || b.alongX != alongX || !b.placed || b.length < least - 1 || (!anywhere && !seated(b))) continue;
      Act a;
      a.storey = b.storey, a.alongX = alongX, a.line = b.line, a.from = b.from, a.to = b.to, a.at = b.at, a.length = b.length, a.kind = kind, a.kind2 = kind2, a.args = b.args;
      const auto per = perMetre(s.number, kind, kind2);
      a.qa = {per[0] * b.length / 1000, per[1] * b.length / 1000};
      for (const Line& l : (alongX ? s.x : s.y).lines)
        if (std::abs(l.at - a.at) < 60) a.line = l.name;
      known(a);
      list.push_back(a);
    }
    return list;
  };
  const auto raises = [&](const Storey& s, bool alongX, const std::string& board) {
    std::vector<Act> list;
    for (const json& w : linesNow.value("walls", json::array())) {
      const std::string id = textIn(w, "id"), spec = textIn(w, "spec");
      if (semi.count(id) || textIn(w, "floor") != s.floor || textIn(w, "direction") != (alongX ? "X" : "Y")) continue;
      const std::string spec2 = second[id], had = isBrace(spec) ? spec2 : spec;
      if (!isBrace(spec) && (!isBoard(spec) || !spec2.empty())) continue;  // (both faces boarded, or another kind of wall)
      if (isBrace(spec) && !spec2.empty() && !isBoard(spec2)) continue;
      if (rateOf(board) <= (had.empty() ? 0 : rateOf(had)) + 1e-9) continue;
      Act a;
      a.raise = true, a.id = id, a.storey = s.number, a.alongX = alongX, a.kind = board, a.was = nameOfKind(spec) + (spec2.empty() ? std::string() : "＋" + nameOfKind(spec2));
      for (const Line& l : (alongX ? s.x : s.y).lines)
        if (std::abs(l.at - numberIn(w, "line_mm").value_or(1e9)) < 60) a.line = l.name, a.at = l.at;
      if (a.line.empty()) continue;
      const double from = numberIn(w, "from_mm").value_or(0), to = numberIn(w, "to_mm").value_or(0);
      a.length = std::abs(to - from);
      const auto pa = pairIn(w, "pa_kn"), qa = pairIn(w, "qa_kn"), rate = pairIn(w, "ratio");
      if (faces && had.empty() && banned.count(a.spot())) a.side = "inside";
      const double more = rateOf(board) - (had.empty() ? 0 : rateOf(had));
      for (const std::size_t n : {std::size_t{0}, std::size_t{1}})
        a.qa[n] = std::max(0.0, std::min(more, kMostRate - rate[n])) * kPerMetre * a.length / 1000 * (pa[n] > 0 ? qa[n] / pa[n] : 1);
      if (a.qa[0] + a.qa[1] <= 0) continue;
      known(a);
      list.push_back(a);
    }
    return list;
  };

  // ---- the choice, and what the whole calculation says of it
  std::map<std::string, std::string> whyBanned;
  std::map<std::string, std::set<std::string>> covered;  // places a 面材 cannot go to for what is there: on which faces
  std::vector<Act> chosen;
  std::set<std::string> shortOf;  // the directions no choice is enough for
  double aim = kEnough;  // (lower after each that is not enough yet)
  const auto apart = [&](const Act& a, const std::vector<const Act*>& with) {
    return std::any_of(with.begin(), with.end(), [&](const Act* b) { return clash.count({a.spot(), b->spot()}) || clash.count({b->spot(), a.spot()}); });
  };
  const auto decide = [&] {
    chosen.clear(), shortOf.clear();
    for (const Part& p : parts) {
      const Storey& s = house.storeys[p.storey];
      const auto now = house.nowMost.at(std::to_string(s.number) + (p.alongX ? "/X" : "/Y"));
      std::vector<std::vector<Act>> tries;
      const auto both = [](std::vector<Act> a, const std::vector<Act>& b) {
        a.insert(a.end(), b.begin(), b.end());
        return a;
      };
      const bool apartFrom = s.number == 1 && std::any_of(bays.begin(), bays.end(), [&](const FreeWallBay& b) { return b.storey == 1 && b.placed && b.alongX == p.alongX && !seated(b); });
      for (const bool anywhere : {false, true}) {
      if (anywhere && !apartFrom) break;
      const auto added = additions(s, p.alongX, own, {}, anywhere);
      tries.push_back(added);
      for (const std::string& board : boards) {
        const auto better = raises(s, p.alongX, board);
        if (better.empty()) continue;
        tries.push_back(better);
        tries.push_back(both(better, added));
      }
      const std::string strongest = boards.back();
      if (isBrace(own)) tries.push_back(both(raises(s, p.alongX, strongest), additions(s, p.alongX, own, strongest, anywhere)));
      else if (rateOf(strongest) > rateOf(own)) tries.push_back(both(raises(s, p.alongX, strongest), additions(s, p.alongX, strongest, {}, anywhere)));
      }
      std::vector<const Act*> others, elsewhere;
      for (const Act& a : chosen) {
        elsewhere.push_back(&a);
        if (a.storey == s.number) others.push_back(&a);
      }
      std::vector<Act> best;
      double least = 1e300;
      bool enough = false;
      for (const auto& list : tries) {
        std::vector<const Act*> free;
        for (const Act& a : list)
          if (!banned.count(a.key()) && !banned.count(a.spot()) && !apart(a, elsewhere)) free.push_back(&a);
        if (free.empty()) continue;
        bool is = false;
        const auto got = choose(s, p.alongX, free, others, now.second, apart, aim, is);
        std::vector<const Act*> all = others;
        all.insert(all.end(), got.begin(), got.end());
        const double most = workOut(s, p.alongX, all).most;
        if (!is && most >= least - 1e-6) continue;
        best.clear();
        for (const Act* a : got) best.push_back(*a);
        least = most;
        if ((enough = is)) break;
      }
      if (!enough) shortOf.insert(nameOf(s, p.alongX));
      for (const Act& a : best) chosen.push_back(a);
    }
  };
  std::set<std::string> ids;
  for (const json& w : saved.value("walls", json::array())) ids.insert(textIn(w, "id"));
  const auto commandsOf = [&](const std::vector<Act>& acts, std::vector<std::string>& names) {
    json walls = json::array(), better = json::array();
    std::map<std::string, int> onLine;
    int next = 1;
    names.clear();
    for (const Act& a : acts) {
      if (a.raise) {
        better.push_back({{"id", a.id}, {"kind", a.kind}});
        if (!a.side.empty()) better.back()["panel"] = {{"side", a.side}};
        names.push_back(a.id);
        continue;
      }
      json w = a.args;
      while (ids.count("bw" + std::to_string(next))) ++next;
      names.push_back("bw" + std::to_string(next++));
      w["id"] = names.back(), w["kind"] = a.kind, w["verified"] = true;
      if (!a.kind2.empty()) w["kind2"] = a.kind2;
      if (isBrace(a.kind) && onLine[std::to_string(a.storey) + a.line]++ % 2) std::swap(w["from"], w["to"]);  // by turns
      walls.push_back(w);
    }
    json c = {{"walls", walls}, {"raise_joints", true}};
    if (!better.empty()) c["raise"] = better;
    return json::array({{{"command", "add_bearing_walls"}, {"args", c}}});
  };
  // The best tried: what it puts in, the copy it is on, and what the calculation says there. (The chain reads the copy: it goes first.)
  struct Tried {
    std::vector<Act> acts;
    json commands, lines;
    std::unique_ptr<doc::Modeler> copy;
    std::unique_ptr<doc::StructuralChain> chain;
    double score = 1e300;
  };
  Tried best;
  std::string failed;
  std::vector<std::string> names;
  // What a refusal says of each of them: one that is in the way of what is there is left alone; of two in each other's way one is enough.
  const auto blame = [&](const std::vector<Act>& acts, const std::string& entry) {
    const auto says = [&](const std::string& text) { return entry.find(text) != std::string::npos; };
    std::vector<std::size_t> named;
    for (std::size_t k = 0; k < acts.size(); ++k) {
      const Act& a = acts[k];
      const std::string& n = names[k];
      if (says("「" + n + "」") || says("panel/" + n + "/") || says("耐力壁 " + n + " と ") || says(" と " + n + " の面材") || says("、" + n + "）") ||
          (!a.raise && (says(std::to_string(a.storey) + " 階 " + a.place()) || says(std::to_string(a.storey) + " 階 " + a.to + "〜" + a.from) || says("（" + a.place() + "）"))))
        named.push_back(k);
    }
    if (named.size() == 2) {
      clash.insert({acts[named[0]].spot(), acts[named[1]].spot()});
      return true;
    }
    for (const std::size_t k : named) {
      const Act& a = acts[k];
      const std::string where = std::to_string(a.storey) + "階 " + (a.raise ? a.line + " " + a.id : a.place());
      banned.insert(a.raise ? a.spot() : a.key());
      if (a.raise && entry.rfind("COM-01", 0) == 0) covered[where].insert(a.side);
      else whyBanned[where] = entry;
    }
    return !named.empty();
  };
  // The 面材 on every wall at once, on a copy: which of them meet something, known in one go.
  const auto probe = [&](const std::string& side) {
    std::vector<Act> all;
    for (const Part& p : parts)
      for (const Act& a : raises(house.storeys[p.storey], p.alongX, boards.front()))
        if (a.side == side && !banned.count(a.spot())) all.push_back(a);
    if (all.empty()) return;
    json c = commandsOf(all, names).front().at("args");
    c["preview"] = true, c["on_modified"] = "preserve";
    doc::Modeler scratch;
    scratch.copyFrom(m);
    const json answer = addBearingWalls(scratch, c);
    for (const json& r : answer.value("refused", json::array())) blame(all, textIn(r, "rule") + "］" + textIn(r, "reason"));
  };
  const House first = house;
  const auto storeyAt = [&](int number) {
    std::size_t k = 0;
    while (k + 1 < first.storeys.size() && first.storeys[k].number != number) ++k;
    return k;
  };
  const int kRounds = 8;
  bool probed = false;
  for (int round = 0, worked = 0; round < kRounds && worked < 5; ++round) {
    const int percent = 15 + 6 * round;
    step(percent, round ? "計算の答えに合わせて、選び直しています" : "どこに何枚足すかを決めています");
    decide();
    const auto raised = [&] { return std::any_of(chosen.begin(), chosen.end(), [](const Act& a) { return a.raise; }); };
    if (!probed && raised()) {
      probed = true;
      step(percent + 1, "面材を張れる耐力壁を確かめています");
      probe({});
      decide();
      if (!shortOf.empty()) {
        faces = true;
        probe("inside");
        decide();
      }
    }
    if (chosen.empty()) break;
    const auto sameAs = [&](const std::vector<Act>& l, const std::vector<Act>& r) {
      std::set<std::string> a, b;
      for (const Act& x : l) a.insert(x.key() + x.side);
      for (const Act& x : r) b.insert(x.key() + x.side);
      return a == b;
    };
    if (best.chain && sameAs(best.acts, chosen)) break;  // nothing better is known
    step(percent + 3, "写しにまとめて入れて、全部を計算しています");
    Tried one;
    one.acts = chosen, one.commands = commandsOf(chosen, names), one.copy = std::make_unique<doc::Modeler>();
    one.copy->copyFrom(m);
    try {
      for (const json& c : one.commands) runMemberFix(*one.copy, c);
      failed.clear();
    } catch (const std::exception& e) {  // the place it names is left alone
      failed = e.what();
      bool named = false;
      for (std::size_t at = failed.find("［"); at != std::string::npos;) {
        at += std::string("［").size();
        const std::size_t next = failed.find("　［", at);
        named = blame(chosen, failed.substr(at, next == std::string::npos ? next : next - at)) || named;
        at = next == std::string::npos ? next : next + std::string("　").size();
      }
      if (!named) break;
      continue;
    }
    ++worked;
    one.chain = std::make_unique<doc::StructuralChain>(one.copy->document());
    one.lines = jsonOf(one.chain->answer("wall_lines"));
    // One that is not counted after all (a 面材 stopped at another's corner …) is left alone too.
    std::set<std::string> there;
    for (const json& s : one.lines.value("storeys", json::array()))
      for (const json& dir : s.value("directions", json::array()))
        for (const json& l : dir.value("lines", json::array()))
          for (const json& id : l.value("walls", json::array())) there.insert(id.get<std::string>());
    bool lost = false;
    // A line that had no wall and is over with what was put on it takes more than it can hold (a wall by itself on a beam …): none is put there.
    for (const json& s : one.lines.value("storeys", json::array()))
      for (const json& dir : s.value("directions", json::array()))
        for (const json& l : dir.value("lines", json::array())) {
          if (std::max(numberIn(l, "earthquake_ratio").value_or(0), numberIn(l, "wind_ratio").value_or(0)) <= 1) continue;
          for (std::size_t k = 0; k < chosen.size(); ++k) {
            const Act& a = chosen[k];
            if (a.raise || s.value("floor", std::string()) != floors[static_cast<std::size_t>(a.storey) - 1] || (textIn(dir, "direction") == "X") != a.alongX || std::abs(numberIn(l, "at_mm").value_or(1e9) - a.at) >= 60) continue;
            const Direction& old = a.alongX ? first.storeys.at(storeyAt(a.storey)).x : first.storeys.at(storeyAt(a.storey)).y;
            if (std::any_of(old.lines.begin(), old.lines.end(), [&](const Line& x) { return std::abs(x.at - a.at) < 60; })) continue;
            banned.insert(a.spot());
            whyBanned[std::to_string(a.storey) + "階 " + a.place()] = "今は耐力壁の無い通りで、足しても、その壁が受け持つ力に足りません";
          }
        }
    for (std::size_t k = 0; k < chosen.size(); ++k)
      if (!there.count(names[k])) lost = true, banned.insert(chosen[k].key()), whyBanned[std::to_string(chosen[k].storey) + "階 " + (chosen[k].raise ? chosen[k].line + " の耐力壁 " + chosen[k].id : chosen[k].place())] = "入れても壁量に数えられません";
    const auto wallsOf = [](const json& lines) {
      std::map<std::string, std::pair<std::array<double, 2>, std::array<double, 2>>> all;
      for (const json& w : lines.value("walls", json::array())) all[textIn(w, "id")] = {pairIn(w, "qa_kn"), pairIn(w, "d_kn_m")};
      return all;
    };
    const auto wallsWas = wallsOf(linesNow), wallsAre = wallsOf(one.lines);
    for (std::size_t k = 0; k < chosen.size(); ++k) {
      const auto is = wallsAre.find(names[k]), was = wallsWas.find(names[k]);
      if (is == wallsAre.end()) continue;
      auto [q, stiff] = is->second;
      for (const std::size_t n : {std::size_t{0}, std::size_t{1}})
        if (was != wallsWas.end()) q[n] = std::max(0.0, q[n] - was->second.first[n]), stiff[n] = std::max(0.0, stiff[n] - was->second.second[n]);
      learned[chosen[k].key() + chosen[k].side] = {q, stiff};
      known(chosen[k]);
    }
    const House now = read(one.lines, floors);
    double most = 0;
    for (std::size_t k = 0; k < now.storeys.size(); ++k)  // one that was within and is over now is looked after too
      for (const bool alongX : {true, false}) {
        const Direction& dir = alongX ? now.storeys[k].x : now.storeys[k].y;
        for (const Line& l : dir.lines) most = std::max(most, l.before.value_or(0));
        if (dir.over && dir.known && k < house.storeys.size() && std::none_of(parts.begin(), parts.end(), [&](const Part& p) { return p.storey == k && p.alongX == alongX; })) parts.push_back({k, alongX});
      }
    for (const Part& p : parts) {
      Storey& s = house.storeys[p.storey];
      const Storey* t = nullptr;
      for (const Storey& x : now.storeys)
        if (x.floor == s.floor) t = &x;
      std::vector<const Act*> acts;
      for (const Act& a : chosen)
        if (a.storey == s.number) acts.push_back(&a);
      const Worked w = workOut(s, p.alongX, acts);
      for (const Line& l : t ? (p.alongX ? t->x : t->y).lines : std::vector<Line>()) {
        if (!l.before) continue;
        auto& lines = (p.alongX ? s.x : s.y).lines;
        const auto it = std::find_if(lines.begin(), lines.end(), [&](const Line& x) { return std::abs(x.at - l.at) < 60; });
        if (const auto r = w.ratios.find(it == lines.end() ? l.name : it->name); it != lines.end() && r != w.ratios.end() && r->second > 0) it->fix *= *l.before / r->second;
      }
    }
    one.score = (lost ? 100 : 0) + (most > 1 ? 10 + most : 0) + 0.001 * static_cast<double>(chosen.size());  // of two that are enough, the fewer
    if (one.score <= best.score) {
      best.chain.reset();
      best = std::move(one);
    }
    if (best.score >= 1) {
      aim -= 0.02;
      continue;
    }
    decide();  // with what is known now, would fewer do?
    if (!shortOf.empty() || chosen.size() >= best.acts.size()) break;
  }
  chosen = best.acts;
  json commands = best.commands;
  const json linesAfter = best.lines;
  const std::unique_ptr<doc::Modeler> copy = std::move(best.copy);
  std::unique_ptr<doc::StructuralChain> after = std::move(best.chain);
  if (int count = 0; !covered.empty()) {
    std::string list;
    for (const auto& [place, sides] : covered)
      if (!faces || sides.size() > 1) list += (list.empty() ? "" : "、") + place, ++count;
    if (count) told("面材を足さない耐力壁 " + std::to_string(count) + " か所：面材か受け材が、そこに入っている筋かい・胴差などに当たります（" + list + "）");
  }
  for (auto& [place, why] : whyBanned)
    if (const std::size_t at = why.find("］"); at != std::string::npos && at < 20) why = why.substr(at + std::string("］").size());
  for (const auto& [place, why] : whyBanned) told(place + "：" + (why.size() > 400 ? why.substr(0, why.find("。") == std::string::npos ? std::string::npos : why.find("。") + std::string("。").size()) : why));
  if (chosen.empty() || !after) {
    if (!failed.empty()) told("まとめて入れられません：" + failed);
    else if (chosen.empty()) told("間取りを変えずに足せる所も、倍率を上げられる耐力壁もありません。開口を動かすか、壁を描き足してから、もう一度案を出します");
    return out;
  }

  // ---- the 金物 of the ends the new walls pull over
  step(72, "引抜きと金物を確かめています");
  json joints = json::array();
  {
    struct End {
      std::string status, mark, needed, column;
    };
    const auto ends = [](doc::StructuralChain& c) {
      std::map<std::string, End> all;
      const json answer = jsonOf(c.answer("joints"));
      for (const json& column : answer.is_object() && answer.contains("columns") && answer.at("columns").is_array() ? answer.at("columns") : json::array()) {
        if (!column.contains("ends") || !column.at("ends").is_object()) continue;
        for (const char* end : {"head", "foot"}) {
          const json e = column.at("ends").value(end, json::object());
          if (!e.is_object() || textIn(e, "key").empty()) continue;
          all[textIn(e, "key")] = {textIn(e, "status"), textIn(e, "mark"), textIn(e, "needed_mark"), textIn(column, "name")};
        }
      }
      return all;
    };
    const auto before = ends(chain), now = ends(*after);
    std::map<std::string, std::string> columnNames;
    if (const auto n = columnNValues(copy->document())) {
      const json report = jsonOf(*n);
      for (const json& c : report.is_object() ? report.value("columns", json::array()) : json::array())
        for (const char* end : {"head_key", "foot_key"})
          if (const std::string key = textIn(c, end); !key.empty()) columnNames[key] = textIn(c, "floor") + " 柱 " + std::to_string(c.value("number", 0));
    }
    const json marksWas = jsonOf(d.settings().columnJoints), marksNow = jsonOf(copy->document().settings().columnJoints);
    for (const auto& [key, mark] : marksNow.items())
      if (const std::string old = marksWas.is_object() ? textIn(marksWas, key.c_str()) : std::string(); mark.is_string() && mark.get<std::string>() != old) {
        const auto e = now.find(key);
        joints.push_back({{"key", key}, {"was", old}, {"mark", mark}, {"column", e == now.end() || e->second.column.empty() ? columnNames[key] : e->second.column}});
      }
    const json unraised = joints;
    json items = json::array();
    for (const auto& [key, e] : now) {
      if (e.status != "over" || e.needed.empty() || e.needed == e.mark) continue;
      if (const auto it = before.find(key); it != before.end() && it->second.status == "over") continue;  // (over already: it has its own proposal)
      items.push_back({{"key", key}, {"mark", e.needed}});
      const auto put = std::find_if(joints.begin(), joints.end(), [&](const json& j) { return j.at("key") == key; });
      if (put != joints.end()) (*put)["mark"] = e.needed;
      else joints.push_back({{"key", key}, {"was", e.mark}, {"mark", e.needed}, {"column", e.column.empty() ? columnNames[key] : e.column}});
    }
    if (!items.empty()) {
      const json c = {{"command", "set_column_joints"}, {"args", {{"items", items}}}};
      try {
        runMemberFix(*copy, c);
        commands.push_back(c);
        after = std::make_unique<doc::StructuralChain>(copy->document());
      } catch (const std::exception& e) {
        joints = unraised;
        told(std::string("柱頭・柱脚の金物：") + e.what(), "joints");
      }
    }
  }

  // ---- before and after, of the whole house
  step(80, "前と後の全部の部材を比べています");
  json plan = {{"lines", json::array()}, {"eccentricity", json::array()}, {"walls", json::array()}, {"joints", joints}, {"checks", json::array()}, {"newly_over", json::array()}};
  const House was = read(linesNow, floors), is = read(linesAfter, floors);
  double ratioBefore = 0, ratioAfter = 0;
  bool still = false, open = false;
  for (const Storey& s : is.storeys)
    for (const bool alongX : {true, false}) {
      const Storey* old = nullptr;
      for (const Storey& x : was.storeys)
        if (x.floor == s.floor) old = &x;
      const Direction& dir = alongX ? s.x : s.y;
      const Direction empty;
      const Direction& oldDir = !old ? empty : alongX ? old->x : old->y;
      for (const Line& l : dir.lines) {
        std::optional<double> before;
        for (const Line& x : oldDir.lines)
          if (std::abs(x.at - l.at) < 60) before = x.before;
        plan["lines"].push_back({{"storey", s.number}, {"direction", alongX ? "X" : "Y"}, {"line", l.name}, {"ratio_before", before ? json(*before) : json(nullptr)}, {"ratio_after", l.before ? json(*l.before) : json(nullptr)},
                                 {"status_after", !l.before ? "not_evaluated" : *l.before > 1 ? "over" : "within"}});
        ratioBefore = std::max(ratioBefore, before.value_or(0)), ratioAfter = std::max(ratioAfter, l.before.value_or(0));
        still = still || l.before.value_or(0) > 1, open = open || !l.before;
      }
      const std::string key = std::to_string(s.number) + (alongX ? "/X" : "/Y");
      std::string status;
      for (const json& st : linesAfter.at("storeys"))
        if (textIn(st, "floor") == s.floor)
          for (const json& di : st.at("directions"))
            if (textIn(di, "direction") == (alongX ? "X" : "Y")) status = textIn(di, "eccentricity_status");
      plan["eccentricity"].push_back({{"storey", s.number}, {"direction", alongX ? "X" : "Y"}, {"before", was.nowMost.count(key) ? json(was.nowMost.at(key).second) : json(nullptr)}, {"after", is.nowMost.at(key).second}, {"status_after", status}});
    }
  // by line and kind
  for (const Act& a : chosen) {
    const std::string kindName = nameOfKind(a.kind) + (a.kind2.empty() ? std::string() : "＋" + nameOfKind(a.kind2));
    json* row = nullptr;
    for (json& r : plan["walls"])
      if (r.at("act") == (a.raise ? "raise" : "add") && r.at("storey") == a.storey && r.at("line") == a.line && r.at("kind_name") == kindName && r.value("was", std::string()) == a.was) row = &r;
    if (!row) {
      plan["walls"].push_back({{"act", a.raise ? "raise" : "add"}, {"storey", a.storey}, {"direction", a.alongX ? "X" : "Y"}, {"line", a.line}, {"count", 0}, {"kind", a.kind}, {"kind_name", kindName}, {"places", json::array()}});
      row = &plan["walls"].back();
      if (!a.was.empty()) (*row)["was"] = a.was;
      if (!a.kind2.empty()) (*row)["kind2"] = a.kind2;
    }
    (*row)["count"] = row->at("count").get<int>() + 1;
    (*row)["places"].push_back(a.raise ? a.id + (a.side.empty() ? "" : "（反対の面）") : a.place());
  }
  std::stable_sort(plan["walls"].begin(), plan["walls"].end(), [](const json& l, const json& r) { return std::make_tuple(l.at("storey").get<int>(), textIn(l, "direction"), textIn(l, "act")) < std::make_tuple(r.at("storey").get<int>(), textIn(r, "direction"), textIn(r, "act")); });

  const auto keyOf = [](const doc::Document& of, const doc::MemberResult& r) {
    if (r.group == "wall" || r.group == "foundation") return r.storey + "/" + r.name + "/" + r.place;
    const doc::Object* o = of.find(r.id);
    const auto k = o ? o->attributes.find("frame_key") : std::map<std::string, std::string>::const_iterator();
    return o && k != o->attributes.end() ? k->second : r.id;
  };
  static const std::array<std::pair<const char*, std::vector<std::string>>, 3> kChecks = {{{"引抜き（柱頭・柱脚の金物）", {"joints"}}, {"基礎梁と底盤", {"foundation_beams"}}, {"接地圧と転倒", {"pressure"}}}};
  std::array<std::pair<Totals, Totals>, 3> totals;
  json asks = json::array();
  std::vector<doc::MemberState> statesBefore, statesAfter;
  int overBefore = 0, overAfter = 0, fresh = 0;
  int percent = 80;
  for (const auto& g : doc::memberResultGroups()) {
    step(percent += 4, "前と後の全部の部材を比べています");
    const doc::MemberResults before = doc::memberResults(chain, g.id), now = doc::memberResults(*after, g.id);
    std::set<std::string> overNow;
    for (const auto& r : before.members) {
      if (r.status == "over") overNow.insert(keyOf(d, r));
      for (const auto& f : r.findings)
        for (std::size_t k = 0; k < kChecks.size(); ++k)
          if (g.id != "wall" && std::find(kChecks[k].second.begin(), kChecks[k].second.end(), f.chapter) != kChecks[k].second.end()) totals[k].first.add(f.status, f.ratio);
    }
    for (const auto& r : now.members) {
      for (const auto& f : r.findings)
        for (std::size_t k = 0; k < kChecks.size(); ++k)
          if (g.id != "wall" && std::find(kChecks[k].second.begin(), kChecks[k].second.end(), f.chapter) != kChecks[k].second.end()) totals[k].second.add(f.status, f.ratio);
      if (r.status != "over" || overNow.count(keyOf(copy->document(), r))) continue;
      if (g.id == "wall" && !r.findings.empty() && r.findings.front().chapter == "wall_lines") continue;  // (a wall just put on a line that is still over: that line's, told there)
      ++fresh;
      if (plan["newly_over"].size() < 8) plan["newly_over"].push_back((r.storey.empty() ? "" : r.storey + " ") + r.name + " " + r.place + "：" + r.says);
    }
    if (g.id == "wall") {
      overBefore = before.over, overAfter = now.over;
      for (const auto& r : now.members) open = open || r.status == "not_evaluated";  // (its 金物 to be given …: no line is over, but it is not 「以内」)
    }
    for (const auto& n : now.needs)
      if (std::none_of(before.needs.begin(), before.needs.end(), [&](const auto& b) { return b.text == n.text; }) && std::find(asks.begin(), asks.end(), json(n.text)) == asks.end()) asks.push_back(n.text);
    for (auto& s : doc::memberStates(d, before)) statesBefore.push_back(std::move(s));
    for (auto& s : doc::memberStates(copy->document(), now)) statesAfter.push_back(std::move(s));
  }
  for (std::size_t k = 0; k < kChecks.size(); ++k)
    plan["checks"].push_back({{"what", kChecks[k].first}, {"over_before", totals[k].first.over}, {"over_after", totals[k].second.over}, {"ratio_before", totals[k].first.most ? json(*totals[k].first.most) : json(nullptr)},
                              {"ratio_after", totals[k].second.most ? json(*totals[k].second.most) : json(nullptr)}});
  plan["newly_over_count"] = fresh;
  std::string worse;
  for (std::size_t k = 0; k < kChecks.size(); ++k) {
    const auto& [b, n] = totals[k];
    if (n.over <= b.over && (!n.over || n.most.value_or(0) <= b.most.value_or(0) * 1.05)) continue;
    worse += (worse.empty() ? "" : "・") + std::string(kChecks[k].first) + "（超える所 " + std::to_string(b.over) + " → " + std::to_string(n.over) + "、最大 " + (b.most ? two(*b.most) : "－") + " → " + (n.most ? two(*n.most) : "－") + "）";
  }
  int puts = 0, betters = 0;
  for (const Act& a : chosen) ++(a.raise ? betters : puts);
  std::string title = "耐力壁をまとめて";
  if (puts) title += "足す（" + std::to_string(puts) + " 枚）";
  if (betters) title += std::string(puts ? "・" : "") + "倍率を上げる（" + std::to_string(betters) + " 枚）";
  if (!joints.empty()) title += "・金物を上げる（" + std::to_string(joints.size()) + " か所）";
  std::string why, left;
  for (const json& l : plan["lines"])
    if (l.at("status_after") == "over") left += (left.empty() ? "" : "・") + std::to_string(l.at("storey").get<int>()) + "階 " + textIn(l, "line") + "（" + two(l.at("ratio_after").get<double>()) + "）";
  if (still) why = "間取りを変えずに足せる所だけでは、まだ足りません：" + left + "。開口を動かすか、壁を描き足すと、さらに足せます";
  if (fresh) why += std::string(why.empty() ? "" : "。") + "壁は" + (still ? "近づきますが" : "足りますが") + "、ほかの部材が新しく超えます（" + std::to_string(fresh) + "）。入れた後に、それぞれの直し案を出します";
  if (!worse.empty()) why += std::string(why.empty() ? "" : "。") + "今より悪くなる所があります：" + worse;
  const bool boarded = std::any_of(chosen.begin(), chosen.end(), [&](const Act& a) { return isBoard(a.kind) || (!a.kind2.empty() && isBoard(a.kind2)); });
  json effect = {{"ratio_before", ratioBefore}, {"ratio_after", ratioAfter}, {"status_before", "over"}, {"status_after", still ? "over" : open ? "not_evaluated" : "within"},
                 {"says_after", still ? "まだ足りない通りがあります" : "全部の通りが足ります（ほかの入力を待つ部材は「未評価」のままです）"}, {"over_before", overBefore}, {"over_after", overAfter}, {"asks_after", asks},
                 {"mends", why.empty() && !open}, {"changes", jsonOf(doc::memberChangesJson(doc::memberChanges(statesBefore, statesAfter), 12))}};
  if (!why.empty()) effect["why_not"] = why;
  json p = {{"kind", "wall_plan"}, {"title", title}, {"member", ""}, {"commands", commands}, {"effect", effect}, {"plan", plan}};
  if (boarded) p["note"] = "面材は、くぎの種類と間隔まで壁の種類のとおりに打つ事が前提です。仕様を確かめてから入れます";
  if (still) p["partial"] = true;
  out["status"] = still ? "short" : "enough";
  out["proposals"].push_back(std::move(p));
  step(100, "終わりました");
  return out;
}
}  // namespace sbr::construction
