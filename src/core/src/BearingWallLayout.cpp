// Lane wallsfirst2 (see BearingWallLayout.h).
#include "sbr/BearingWallLayout.h"

#include "sbr/ConstructionAssist.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <variant>
#include <vector>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionWall.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/HouseWords.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;

std::string attr(const doc::Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string two(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.2f", v);
  return buf;
}
std::optional<double> numberIn(const json& row, const char* key) {
  if (!row.contains(key) || !row.at(key).is_number()) return std::nullopt;
  return row.at(key).get<double>();
}

struct Kind {
  json args;  // kind, kind2, panel, panel2 as add_bearing_wall takes them
  std::string name;
  double ratio = 0;
  bool leans = false;  // a single brace: its foot is at 'from'
};

struct Bay {
  json args;
  std::string from, to, label;
  int storey = 1;
  bool alongX = true, outer = false;
  double line = 0, a = 0, b = 0;  // across, and from / to along (mm)
  double length() const { return (b - a) / 1000.0; }
  int level = -1;  // the kind chosen (index into outer / inner), -1 none
};

struct Side {
  std::string word;
  double need = 0, have = 0;
  std::array<double, 2> across{};  // the strip's extent across the direction
  bool assumed = false;
};

struct Demand {
  std::string floor, name, direction;
  int storey = 1;
  double need = 0, have = 0, factor = 1;  // factor: what a metre counted on the model after all, of the table's ratio
  std::vector<Side> sides;
  double middle = 0;  // of the plan, across
};

std::vector<Kind> kindsOf(const doc::Document& d, const json& given, const std::string& what) {
  const json list = given.is_array() ? given : json::array({given});
  if (list.empty()) throw std::runtime_error(what + ": 耐力壁の種類（add_bearing_wall の kind）を 1 つ以上渡します");
  std::vector<Kind> out;
  for (const json& one : list) {
    Kind k;
    k.args = one.is_string() ? json{{"kind", one}} : one;
    if (!k.args.is_object() || !k.args.contains("kind") || !k.args.at("kind").is_string())
      throw std::runtime_error(what + ": 種類は \"brace_45x90\" か {kind, kind2?, panel?} の形です");
    for (const char* key : {"kind", "kind2"}) {
      if (!k.args.contains(key)) continue;
      const std::string id = k.args.at(key).get<std::string>();
      const json row = bearingWallKindRow(d, id);
      if (!row.is_object() || !numberIn(row, "ratio")) {
        std::string all;
        const json choices = bearingWallChoices(doc::Modeler(), {}).value("kinds", json::array());
        for (const json& c : choices) all += (all.empty() ? "" : ", ") + c.value("id", std::string());
        throw std::runtime_error(what + ": 種類「" + id + "」は壁量の表にありません。使える種類：" + all);
      }
      k.ratio += *numberIn(row, "ratio");
      k.name += (k.name.empty() ? "" : "＋") + row.value("name", id);
      const json known = bearingWallKinds().value("kinds", json::object());
      if (known.contains(id) && known.at(id).value("pattern", std::string()) == "single") k.leans = true;
    }
    k.ratio = std::min(k.ratio, 7.0);  // 告示1100号 第二第十三号
    out.push_back(k);
  }
  return out;
}

// The grid lines by name, across which the bays stand.
std::map<std::string, double> gridLines(const doc::Document& d) {
  std::map<std::string, double> at;
  for (const auto& o : d.objects()) {
    if (o.kind() != doc::ObjectKind::Guide || o.name.empty() || (o.name[0] != 'X' && o.name[0] != 'Y')) continue;
    const auto* g = std::get_if<doc::GuideLine>(&o.recipe.base);
    if (!g) continue;
    const gp_Pnt p = g->point.Transformed(d.worldTransform(o));
    at.emplace(o.name, o.name[0] == 'X' ? p.X() : p.Y());
  }
  return at;
}

std::vector<Bay> freeBays(doc::Modeler& m, json& taken, json& unread) {
  const doc::Document& d = m.document();
  const auto lines = gridLines(d);
  const auto crossing = [&](const std::string& name) -> std::optional<std::pair<double, double>> {
    const auto slash = name.find('/');
    if (slash == std::string::npos) return std::nullopt;
    const auto x = lines.find(name.substr(0, slash)), y = lines.find(name.substr(slash + 1));
    if (x == lines.end() || y == lines.end()) return std::nullopt;
    return std::make_pair(x->second, y->second);
  };
  std::vector<Bay> out;
  std::set<std::string> seen;
  for (const bool outer : {true, false})  // an interval on an outer and an inner wall's line is the outer one's
    for (const auto& o : d.objects()) {
      if (attr(o, "kind") != "wall") continue;
      const auto type = wallType(attr(o, "wall_type"));
      if ((type && type->exterior) != outer) continue;
      const json choices = bearingWallChoices(m, {o.id}), intervals = choices.value("intervals", json::array());
      // Lane shapes3 (B-2): a wall whose bays cannot be read was left out without a word
      if (choices.contains("problem")) unread.push_back({{"wall", o.id}, {"name", o.name}, {"why", choices.at("problem")}});
      for (const json& iv : intervals) {
        Bay b;
        b.from = iv.value("from", std::string()), b.to = iv.value("to", std::string());
        b.storey = iv.value("storey", 1);
        const auto s = crossing(b.from), e = crossing(b.to);
        if (!s || !e || !seen.insert(std::to_string(b.storey) + b.from + "|" + b.to).second) continue;
        b.label = iv.value("label", b.from + "〜" + b.to);
        if (iv.contains("blocked")) {
          taken.push_back({{"storey", b.storey}, {"direction", s->second == e->second ? "X" : "Y"}, {"from", b.from}, {"to", b.to}, {"line", s->second == e->second ? s->second : s->first}, {"why", iv.at("blocked")}});
          continue;
        }
        b.args = iv.at("args");
        b.outer = outer;
        b.alongX = std::abs(s->second - e->second) < 1;
        b.line = b.alongX ? s->second : s->first;
        b.a = b.alongX ? std::min(s->first, e->first) : std::min(s->second, e->second);
        b.b = b.alongX ? std::max(s->first, e->first) : std::max(s->second, e->second);
        out.push_back(b);
      }
    }
  return out;
}

// What the calculation asks per storey and direction; `why` the rows that cannot be read yet.
std::vector<Demand> demandsOf(const doc::Document& d, const json& quantity, double margin, const std::set<int>& storeys, json& why) {
  std::vector<Demand> out;
  std::vector<std::string> floors;
  const json rows = quantity.value("rows", json::array()), quarter = quantity.value("quarter_balance", json::array());
  for (const json& r : rows) {
    const std::string floor = r.value("floor", std::string());
    if (std::find(floors.begin(), floors.end(), floor) == floors.end()) floors.push_back(floor);
    Demand q;
    q.floor = floor, q.name = r.value("name", floor), q.direction = r.value("direction", std::string("X"));
    q.storey = static_cast<int>(std::find(floors.begin(), floors.end(), floor) - floors.begin()) + 1;  // from the lowest up
    if (!storeys.empty() && !storeys.count(q.storey)) continue;
    const auto need = wallRowNeeded(r);  // lane oneanswer1: with the model's values too
    const auto have = numberIn(r, "existing_m") ? numberIn(r, "existing_m") : numberIn(r, "known_existing_m");
    if (!need) {
      why.push_back({{"floor", q.name}, {"direction", q.direction}, {"reasons", r.value("reasons", json::array())}});
      continue;
    }
    q.need = *need * margin;
    q.have = have.value_or(0.0);
    const auto perArea = numberIn(r, "earthquake_cm_m2");
    double lo = 1e300, hi = -1e300;
    for (const json& b : quarter) {
      if (b.value("floor", std::string()) != floor || b.value("direction", std::string()) != q.direction) continue;
      for (const json& s : b.value("strips", json::array())) {
        const json rect = s.value("rect", json());
        if (!rect.is_array() || rect.size() != 2) continue;
        const int across = q.direction == "X" ? 1 : 0;
        Side side;
        side.across = {std::min(rect[0][across].get<double>(), rect[1][across].get<double>()), std::max(rect[0][across].get<double>(), rect[1][across].get<double>())};
        lo = std::min(lo, side.across[0]), hi = std::max(hi, side.across[1]);
        side.word = stripSideWord(d, q.direction, s.value("side", std::string()));
        side.have = numberIn(s, "existing_m").value_or(0.0);
        auto n = numberIn(s, "required_m");
        for (const json& own : b.value("model_check", json::object()).value("strips", json::array()))  // lane oneanswer1
          if (own.value("side", std::string()) == s.value("side", std::string()))
            if (const auto more = numberIn(own, "required_m"); n && more) n = std::max(*n, *more);
        if (n) side.need = *n * margin;
        else if (perArea && numberIn(s, "area_m2")) side.need = *numberIn(s, "area_m2") * *perArea / 100 * margin, side.assumed = true;  // the storey's own: never less than a 下屋's
        if (!b.contains("exempt") || !b.at("exempt").is_boolean() || !b.at("exempt").get<bool>()) q.sides.push_back(side);
      }
    }
    q.middle = hi > lo ? (lo + hi) / 2 : 0;
    out.push_back(q);
  }
  return out;
}

// The bays of one storey and direction given a kind, until the sides and the sum are reached or nothing is left to do.
void fill(Demand& q, std::vector<Bay>& bays, const std::vector<Kind>& outer, const std::vector<Kind>& inner) {
  constexpr double eps = 1e-9;
  std::vector<Bay*> mine;
  for (Bay& b : bays)
    if (b.storey == q.storey && b.alongX == (q.direction == "X")) mine.push_back(&b);
  const auto kinds = [&](const Bay& b) -> const std::vector<Kind>& { return b.outer ? outer : inner; };
  const auto counts = [&](const Bay& b, int level) { return level < 0 ? 0.0 : kinds(b)[static_cast<std::size_t>(level)].ratio * q.factor * b.length(); };
  const auto within = [](const Bay& b, const Side& s) { return b.line >= s.across[0] - 1 && b.line <= s.across[1] + 1; };
  const auto sum = [&](const Side* side) {
    double v = side ? side->have : q.have;
    for (const Bay* b : mine)
      if (!side || within(*b, *side)) v += counts(*b, b->level);
    return v;
  };
  // Over / under a wall already chosen in the other storey, or on the same line (直下).
  const auto aligned = [&](const Bay& b) {
    return std::any_of(bays.begin(), bays.end(), [&](const Bay& o) {
      return o.level >= 0 && o.storey != b.storey && o.alongX == b.alongX && std::abs(o.line - b.line) < 1 && std::min(o.b, b.b) - std::max(o.a, b.a) > 1;
    });
  };
  const auto moment = [&](const Bay* more) {  // of what is chosen about the plan's middle: 0 when the two halves are level
    double v = 0;
    for (const Bay* b : mine) v += counts(*b, b == more ? b->level + 1 : b->level) * (b->line - q.middle);
    return std::abs(v);
  };
  double half = 1;
  for (const Side& s : q.sides) half = std::max(half, std::max(std::abs(s.across[0] - q.middle), std::abs(s.across[1] - q.middle)));
  // One step: a new bay with the first kind, else (nothing free) a chosen one a kind up.
  const auto next = [&](const Side* side) {
    for (int level = 0; level < static_cast<int>(std::max(outer.size(), inner.size())); ++level) {
      Bay* best = nullptr;
      double bestScore = -1e300;
      for (Bay* b : mine) {
        if (b->level != level - 1 || level >= static_cast<int>(kinds(*b).size()) || (side && !within(*b, *side))) continue;
        if (counts(*b, level) <= counts(*b, b->level) + eps) continue;
        const double score = (b->outer ? 1.0 : 0.0) + (aligned(*b) ? 0.6 : 0.0) + 0.2 * b->length() - (side ? 0.0 : 3.0 * moment(b) / (std::max(q.need, 1.0) * half));
        if (score > bestScore + eps) best = b, bestScore = score;
      }
      if (best) {
        best->level = level;
        return true;
      }
    }
    return false;
  };
  for (const Side& s : q.sides)
    while (sum(&s) < s.need - eps && next(&s)) {
    }
  while (sum(nullptr) < q.need - eps && next(nullptr)) {
  }
}

// The four-part method's row as a yes or no: its own status, else (the walls' input not marked complete yet, which leaves every row
// 未評価 though the layout is all there will be) its side parts' figures. nullopt: they cannot be read.
std::optional<bool> balanced(const json& r) {
  if (wallRowModelShort(r)) return false;  // lane oneanswer1
  const std::string status = r.value("status", std::string());
  if (status == "pass") return true;
  if (status == "fail") return false;
  std::vector<double> ratios;
  for (const json& s : r.value("strips", json::array()))
    if (const auto ratio = numberIn(s, "ratio")) ratios.push_back(*ratio);
  if (ratios.size() != 2) return std::nullopt;
  const double small = std::min(ratios[0], ratios[1]), large = std::max(ratios[0], ratios[1]);
  return small > 1 || (large > 0 && small / large >= 0.5);
}

std::optional<double> existingOf(const json& r) {
  const auto have = numberIn(r, "existing_m");
  return have ? have : numberIn(r, "known_existing_m");
}

json shortOf(const doc::Document& d, const json& quantity, const json& taken, const std::set<int>& storeys) {
  json out = json::array();
  std::vector<std::string> floors;
  const auto add = [&](const json& r, const std::string& text, const std::vector<std::array<double, 2>>& strips) {
    const std::string floor = r.value("floor", std::string()), direction = r.value("direction", std::string());
    const int storey = static_cast<int>(std::find(floors.begin(), floors.end(), floor) - floors.begin()) + 1;
    if (!storeys.empty() && !storeys.count(storey)) return;
    json at = json::array();
    for (const json& t : taken)
      if (t.value("storey", 0) == storey && t.value("direction", std::string()) == direction && at.size() < 8 &&
          (strips.empty() || std::any_of(strips.begin(), strips.end(), [&](const auto& s) { return t.value("line", 0.0) >= s[0] - 1 && t.value("line", 0.0) <= s[1] + 1; })))
        at.push_back(t.value("from", std::string()) + "〜" + t.value("to", std::string()) + "（" + t.value("why", std::string()) + "）");
    out.push_back({{"text", text},
                   {"bays_taken", at},
                   {"fix", "bays_taken の区間が使えていません。開口をずらす（generate_frame の opening_alignment の args を move_opening へ。その後 generate_frame {replace} と layout_bearing_walls）・狭くする、倍率の大きい種類を outer・inner の後ろに足す、壁を描き足す、のどれかです（どれにするかは人が決めます）"}});
  };
  for (const json& r : quantity.value("rows", json::array())) {
    const std::string floor = r.value("floor", std::string());
    if (std::find(floors.begin(), floors.end(), floor) == floors.end()) floors.push_back(floor);
    const auto need = wallRowNeeded(r), have = existingOf(r);
    if (need && have && *have < *need - 1e-9)
      add(r, r.value("name", floor) + " " + r.value("direction", std::string()) + " 方向の壁量：存在 " + two(*have) + " m ＜ 必要 " + two(*need) + " m（あと " + two(*need - *have) + " m）", {});
  }
  for (const json& r : quantity.value("quarter_balance", json::array())) {
    if (balanced(r).value_or(true)) continue;
    std::string sides;
    std::vector<std::array<double, 2>> strips;
    const int across = r.value("direction", std::string()) == "X" ? 1 : 0;
    for (const json& s : r.value("strips", json::array()))
      if (const auto ratio = numberIn(s, "ratio"); ratio && *ratio <= 1) {
        if (const json rect = s.value("rect", json()); rect.is_array() && rect.size() == 2)
          strips.push_back({std::min(rect[0][across].get<double>(), rect[1][across].get<double>()), std::max(rect[0][across].get<double>(), rect[1][across].get<double>())});
        sides += (sides.empty() ? "" : "・") + stripSideWord(d, r.value("direction", std::string()), s.value("side", std::string())) + " " + two(*ratio);
      }
    add(r, r.value("name", r.value("floor", std::string())) + " " + r.value("direction", std::string()) + " 方向の四分割法：側端の壁量充足率 " + sides + "（両側とも 1 を超えるか、壁率比 0.5 以上）", strips);
  }
  return out;
}

json rowsOf(const json& quantity) {
  json out = json::array();
  for (const json& r : quantity.value("rows", json::array())) {
    json row = {{"floor", r.value("name", r.value("floor", std::string()))}, {"direction", r.value("direction", json())}, {"required_m", r.value("required_m", json())},
                {"existing_m", existingOf(r) ? json(*existingOf(r)) : json()}, {"status", r.value("status", json())}};
    if (r.value("status", std::string()) == "not_evaluated") row["reasons"] = r.value("reasons", json::array());
    for (const char* key : {"to_confirm", "state_text", "model_short"})  // lane oneanswer1
      if (r.contains(key)) row[key] = r.at(key);
    for (const json& q : quantity.value("quarter_balance", json::array())) {
      if (q.value("floor", json()) != r.value("floor", json()) || q.value("direction", json()) != r.value("direction", json())) continue;
      json ratios = json::array();
      for (const json& s : q.value("strips", json::array())) ratios.push_back(s.value("ratio", json()));
      row["quarter"] = {{"status", q.value("status", json())}, {"side_ratios", ratios}, {"wall_ratio", q.value("wall_ratio", json())}};
      if (q.value("status", std::string()) == "not_evaluated") row["quarter"]["reasons"] = q.value("reasons", json::array());
    }
    out.push_back(row);
  }
  return out;
}
}  // namespace

json layoutBearingWalls(doc::Modeler& m, const json& a, const std::function<void(const std::string&)>& step) {
  const auto say = [&](const std::string& what) {
    if (step) step(what);
  };
  const bool preview = a.value("preview", true);
  if (a.contains("expected_revision") && a.at("expected_revision") != m.history().revision())
    throw std::runtime_error("モデルが変わりました。もう一度 preview で配置を見ます");
  if (!preview && !a.contains("expected_revision") && m.history().groupDepth() == 0)
    throw std::runtime_error("先に preview で配置を見て、答えの apply（preview: false と expected_revision）を足して呼びます");
  const double margin = a.value("margin", 1.0);
  if (!(margin >= 1.0 && margin <= 3.0)) throw std::runtime_error("margin は 1〜3（必要な量の何倍まで入れるか）");
  std::set<int> storeys;
  if (a.contains("storeys"))
    for (const json& s : a.at("storeys")) storeys.insert(s.get<int>());
  const doc::Document& d = m.document();

  // The kinds: the person's, else the one the project's walls use most, else 筋かい 45×90 and then its たすき掛け.
  const auto readQuantity = [](const doc::Document& of) {
    const auto r = checkWallQuantity(of);
    if (!r) throw std::runtime_error("壁量の計算が読めません：" + r.error());
    return json::parse(*r);
  };
  say("壁量・四分割法を読んでいます");
  const json before = readQuantity(d);
  if (before.value("rows", json::array()).empty())
    throw std::runtime_error("壁量の計算の入力（階）がまだありません。set_wall_calculation {from_model: true, inputs: {co_designated, wind_coefficient_cm_m2}} で、階・見付面積・高さをモデルから入れてから呼びます");
  json fallback = json::array({"brace_45x90", "brace_cross_45x90"});
  const bool given = a.contains("kinds") || a.contains("outer") || a.contains("inner");
  if (!given) {
    std::map<std::string, int> used;
    for (const json& w : before.value("walls", json::array()))
      if (const std::string spec = w.value("spec", std::string()); bearingWallKinds().at("kinds").contains(spec)) ++used[spec];
    int n = 0;
    std::string most;
    for (const auto& [k, c] : used)
      if (c > n) most = k, n = c;
    if (!most.empty() && most != "brace_45x90") fallback = json::array({most});
  }
  const json both = a.value("kinds", fallback);
  const std::vector<Kind> outer = kindsOf(d, a.value("outer", both), "outer"), inner = kindsOf(d, a.value("inner", both), "inner");

  json why = json::array(), taken = json::array(), unread = json::array();
  std::vector<Demand> demands = demandsOf(d, before, margin, storeys, why);
  if (demands.empty())
    return {{"preview", preview}, {"status", "not_evaluated"}, {"walls", json::array()}, {"waiting_for", why},
            {"text", "必要壁量がまだ出ていないので、配置を決められません。waiting_for の足りない入力（重さは set_load_inputs、見付面積・範囲は set_wall_calculation）を先に入れます"},
            {"revision", m.history().revision()}};
  say("耐力壁を入れられる区間を探しています");
  const std::vector<Bay> free = freeBays(m, taken, unread);

  std::set<std::string> refusedBays;
  json refusedBayNames = json::array();
  json refused = json::array(), walls, answer = json::object();
  std::vector<Bay> bays;
  json after;
  constexpr int kTries = 4;
  for (int attempt = 0; attempt < kTries; ++attempt) {
    // Lane codereview16: what the try before said is of other walls than this one's.
    for (const char* key : {"status", "hardware", "foundations_remade", "walls_complete"}) answer.erase(key);
    bays.clear();
    for (const Bay& b : free)
      if (!refusedBays.count(std::to_string(b.storey) + b.from + b.to)) bays.push_back(b);
    // From the top storey down, so that the lower ones stand under the upper ones.
    std::vector<Demand*> order;
    for (Demand& q : demands) order.push_back(&q);
    std::stable_sort(order.begin(), order.end(), [](const Demand* p, const Demand* q) { return p->storey > q->storey; });
    for (Demand* q : order) fill(*q, bays, outer, inner);
    // The single braces of one line lean this way and that (one line with one: against the line before it).
    std::vector<Bay*> chosen;
    for (Bay& b : bays)
      if (b.level >= 0) chosen.push_back(&b);
    std::stable_sort(chosen.begin(), chosen.end(), [](const Bay* p, const Bay* q) {
      if (p->storey != q->storey) return p->storey < q->storey;
      if (p->alongX != q->alongX) return p->alongX;
      if (std::abs(p->line - q->line) > 1) return p->line < q->line;
      return p->a < q->a;
    });
    walls = json::array();
    json shown = json::array();
    bool up = true;
    for (std::size_t i = 0; i < chosen.size(); ++i) {
      const Bay& b = *chosen[i];
      const Kind& k = (b.outer ? outer : inner)[static_cast<std::size_t>(b.level)];
      json w = b.args;
      for (const auto& [key, value] : k.args.items()) w[key] = value;
      w["verified"] = a.value("verified", true);
      if (i > 0 && (chosen[i - 1]->storey != b.storey || chosen[i - 1]->alongX != b.alongX)) up = true;
      if (k.leans) {
        if (!up) std::swap(w["from"], w["to"]);
        up = !up;
      }
      walls.push_back(w);
      shown.push_back({{"storey", b.storey}, {"from", w.at("from")}, {"to", w.at("to")}, {"kind", k.args.at("kind")}, {"outer", b.outer}, {"length_mm", std::llround(b.b - b.a)}});
      if (k.args.contains("kind2")) shown.back()["kind2"] = k.args.at("kind2");
    }
    answer["walls"] = shown;
    if (walls.empty()) {
      after = before;
      break;
    }
    // On a copy: the frame made again once, the rows as they come out.
    say("写しに入れて確かめています（" + std::to_string(attempt + 1) + " 回目）");
    doc::Modeler scratch;
    scratch.copyFrom(m);
    json args = {{"walls", walls}, {"on_modified", a.value("on_modified", std::string("preserve"))}, {"complete_when_enough", a.value("complete_when_enough", false)}};
    if (a.contains("frame")) args["frame"] = a.at("frame");
    std::string refusal;
    scratch.history().beginGroup("layout");
    args["preview"] = false;
    try {
      const json done = addBearingWalls(scratch, args);
      scratch.history().endGroup();
      // The joint each column of the walls needs, once a column and storey (whole: column_n_values).
      std::map<std::string, json> joints;
      for (const json& w : done.value("effect", json::object()).value("hardware", json::array()))
        for (const json& j : w.value("joints", json::array()))
          if (const std::string column = j.value("column", std::string()); !column.empty() && !joints.count(column))
            joints[column] = {{"column", column}, {"N", j.value("N", json())}, {"joint", j.value("joint", json())}, {"status", j.value("status", json())}};
      json byJoint = json::object();
      std::size_t open = 0;
      for (const auto& [column, j] : joints) {
        if (!j.at("joint").is_string()) {
          ++open;
          continue;
        }
        json& of = byJoint[j.at("joint").get<std::string>()];
        if (of.is_null()) of = {{"columns", 0}, {"most_N", nullptr}};
        of["columns"] = of["columns"].get<int>() + 1;
        if (j.at("N").is_number() && (of["most_N"].is_null() || of["most_N"].get<double>() < j.at("N").get<double>())) of["most_N"] = std::round(j.at("N").get<double>() * 100) / 100;
      }
      answer["hardware"] = {{"by_joint", byJoint}, {"not_evaluated", open}, {"whole", "column_n_values（柱ごとの N と接合方法。金物の製品は人が選ぶ）"}};
      answer["foundations_remade"] = done.value("effect", json::object()).value("foundations_remade", json::array());
      if (done.contains("walls_complete")) answer["walls_complete"] = done.at("walls_complete");
    } catch (const std::exception& e) {
      refusal = e.what();
    }
    if (!refusal.empty()) {
      // Which walls: each alone on the model as it is (planned only, no frame made again), else named in the reason.
      bool found = false;
      for (const Bay* b : chosen) {
        const bool named = refusal.find(b->from + "〜" + b->to) != std::string::npos || refusal.find(b->to + "〜" + b->from) != std::string::npos;
        if (!named) continue;
        found = true;
        refusedBays.insert(std::to_string(b->storey) + b->from + b->to);
        refusedBayNames.push_back(std::to_string(b->storey) + " 階 " + b->from + "〜" + b->to);
      }
      refused.push_back({{"reason", refusal}});
      answer["status"] = "refused";
      if (found && attempt + 1 < kTries) continue;
      after = before;
      break;
    }
    after = readQuantity(scratch.document());
    // What a metre counted there, of the table's ratio (高さの低減): worked out again where it was less and is not enough.
    bool again = false;
    for (Demand& q : demands) {
      double plain = 0;
      for (const Bay* b : chosen)
        if (b->storey == q.storey && b->alongX == (q.direction == "X")) plain += (b->outer ? outer : inner)[static_cast<std::size_t>(b->level)].ratio * b->length();
      const json rows = after.value("rows", json::array());
      for (const json& r : rows) {
        if (r.value("floor", std::string()) != q.floor || r.value("direction", std::string()) != q.direction) continue;
        const auto have = numberIn(r, "existing_m");
        if (!have || plain <= 0) continue;
        const double factor = std::max(0.2, (*have - q.have) / plain);
        if (factor < q.factor - 1e-3) again = true, q.factor = factor;
      }
    }
    answer["status"] = "ok";
    if (!again) break;
  }

  const json short_ = shortOf(d, after, taken, storeys);
  if (answer.value("status", std::string()) != "refused") answer["status"] = short_.empty() ? "ok" : "short";
  answer["preview"] = preview;
  answer["rows"] = rowsOf(after);
  if (!short_.empty()) answer["short"] = short_;
  if (!unread.empty()) answer["walls_not_read"] = unread;  // lane shapes3
  // Lane codereview16: enough by the law's rows, and still less than the times of it that were asked for: said.
  json under = json::array();
  if (margin > 1.0)
    for (const Demand& q : demands)
      for (const json& r : after.value("rows", json::array())) {
        if (r.value("floor", std::string()) != q.floor || r.value("direction", std::string()) != q.direction) continue;
        const auto need = wallRowNeeded(r), have = existingOf(r);
        if (need && have && *have < *need * margin - 1e-6)
          under.push_back(q.name + " " + q.direction + " 方向：存在 " + two(*have) + " m は、必要 " + two(*need) + " m の " + two(margin) + " 倍 " + two(*need * margin) + " m に届きません");
      }
  if (!under.empty()) answer["margin_short"] = under;
  if (!refused.empty()) {
    if (answer.value("status", std::string()) == "refused") {
      answer["refused"] = refused;
    } else {  // worked out again without them
      answer["avoided"] = {{"text", "部材に当たるなどで入らない区間を避けて、配置を考え直しました"}, {"bays", refusedBayNames}, {"why", refused}};
    }
  }
  if (!why.empty()) answer["waiting_for"] = why;
  json confirm = json::array();
  std::string names;
  std::set<std::string> told;
  for (const auto* list : {&outer, &inner})
    for (const Kind& k : *list)
      if (told.insert(k.name).second) names += (names.empty() ? "" : "、") + k.name;
  confirm.push_back(std::string("耐力壁の種類（") + names + "）は、" + (given ? "渡された物です" : "渡されなかったので既定です。人に確かめます") +
                    "。断面・留め方・施工が告示の仕様どおりである事は、人が確かめます（verified）");
  answer["to_confirm"] = confirm;
  answer["basis"] = "昭56建告1100号 第三（必要壁量）・第四（四分割法）の計算の行から数え、写しに入れて確かめた値。種類・開口・壁は変えていない";
  answer["revision"] = m.history().revision();
  const bool put = !walls.empty() && answer.value("status", std::string()) != "refused";
  if (preview) {
    if (put) answer["apply"] = {{"preview", false}, {"expected_revision", m.history().revision()}};
    answer["text"] = walls.empty() ? (short_.empty() ? under.empty() ? "もう足りています（足す耐力壁はありません）" : "必要な量は足りています。頼まれた余裕（margin）には届きませんが、足せる区間がありません（margin_short を見ます）" : "入れられる区間がありません（short を見ます）")
                     : !put        ? "この配置は入りません（refused の訳を直してから、もう一度呼びます）"
                                   : std::to_string(walls.size()) + " 枚の配置です。まだ入れていません。apply を足して同じ呼び方をすると入ります" + (short_.empty() ? "" : "。まだ足りない所は short") + (under.empty() ? "" : "。頼まれた余裕（margin）に届かない所は margin_short");
    return answer;
  }
  if (!put) throw std::runtime_error(walls.empty() ? "足す耐力壁がありません（preview の short・waiting_for を見ます）" : "この配置は入りません：" + refused.back().value("reason", std::string()));
  json args = {{"walls", walls}, {"preview", false}, {"on_modified", a.value("on_modified", std::string("preserve"))}, {"complete_when_enough", a.value("complete_when_enough", false)}};
  if (a.contains("expected_revision")) args["expected_revision"] = a.at("expected_revision");
  if (a.contains("frame")) args["frame"] = a.at("frame");
  const json done = addBearingWalls(m, args, step);
  answer["ids"] = done.value("walls", json::array());
  answer["revision"] = m.history().revision();
  answer["text"] = std::to_string(walls.size()) + " 枚の耐力壁を入れました" + (short_.empty() ? "" : "。まだ足りない所は short") + (under.empty() ? "" : "。頼まれた余裕（margin）に届かない所は margin_short");
  // The walls bring anchor bolts beside their columns: a foundation made before them has its 人通口 where a bolt may now be.
  json next = json::array();
  for (const doc::Object& o : m.document().objects())
    if (const auto plan = o.attributes.find("foundation_plan"); plan != o.attributes.end() && !plan->second.empty())
      next.push_back({{"command", "generate_foundation"}, {"args", {{"replace", o.id}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", m.history().revision()}}},
                      {"why", "耐力壁の柱のそばにアンカーボルトが増えたので、基礎を同じ入力で作り直して人通口をボルトから離します"}});
  if (!next.empty()) answer["next"] = next;
  return answer;
}

namespace {
constexpr const char* kWdFromModel = "モデルの重さから";
}

bool columnWdIsFromModel(const std::string& source) { return source.rfind(kWdFromModel, 0) == 0; }

namespace {
// 告示1349号 第一's Wd (N/m2) of a storey from the weights the wall quantity worked out: Σwi, with the live load of the floors a
// column carries made 令第85条第1項の表（一）（ろ） 1,300 N/m2 (柱・基礎の計算) in place of （は） 600 (地震力), over the storey's area.
struct ColumnWd {
  std::optional<double> value;
  std::string source, missing;  // where it is from; why there is none
};
// Lane lawaudit3: （ろ） of the row of the table each upper floor's rooms are in (doc::columnLives); one that is in none: no Wd.
ColumnWd columnWdOf(const json& rows, const json& f, std::size_t i, const std::vector<doc::ColumnLive>& lives) {
  ColumnWd out;
  const json weight = rows[i].value("lw_model", json::object());
  double area = numberIn(f, "area_m2").value_or(0);
  for (const json& line : weight.value("lines", json::array()))
    if (const std::string words = line.get<std::string>(); area <= 0 && words.rfind("Afi = ", 0) == 0) area = std::strtod(words.c_str() + 6, nullptr);
  // Lane blankwalk1: the weights over the storey are there before C0 is given (it is no part of them): a window opened the first time.
  auto sum = numberIn(weight, "sum_kn");
  if (!sum) sum = numberIn(rows[i].value("seismic_weight", json::object()), "sum_kn");
  if (!sum || area <= 0) {
    out.missing = "この階の重さがまだ出ません（先に set_load_inputs。その後 from_model をもう 1 回呼ぶと入ります）";
    return out;
  }
  double live = 0;
  bool dwelling = true;
  std::string words;
  for (std::size_t k = i; k < rows.size(); ++k)
    for (const json& part : rows[k].value("seismic_weight", json::object()).value("own_parts", json::array())) {
      if (part.value("part", std::string()) != "積載") continue;
      const auto unit = numberIn(part, "unit_n_m2"), m2 = numberIn(part, "area_m2");
      if (!unit || !m2) {
        out.missing = "床の積載の単位の重さか面積が読めないので、柱の計算の積載（1,300 N/m²）に直せません（load_inputs の floor_live_seismic を見ます）";
        return out;
      }
      const doc::ColumnLive of = k + 1 < lives.size() ? lives[k + 1] : doc::ColumnLive{};  // the floor above this storey
      if (!of.missing.empty()) {
        out.missing = std::to_string(k + 2) + "階の" + of.missing;
        return out;
      }
      for (const doc::ColumnLiveUse& u : of.uses) dwelling &= u.column == 1300;
      std::string said;
      live += doc::columnLiveMoreKn(of, *unit, *m2, &said);
      words += (words.empty() ? "" : " ＋ ") + said;
    }
  out.value = std::ceil((*sum + live) * 1000 / area);
  out.source = std::string(kWdFromModel) + "：（Σwi " + two(*sum) + " kN ＋ 床の積載の差（" + (dwelling ? "令第85条の表（一）（ろ）1,300 − 地震用" : words) + "）" + two(live) + " kN）÷ " + two(area) + " m²";
  return out;
}
json storeyRows(const json& quantity) {  // one a storey, from the lowest up, as the floors
  json rows = json::array();
  for (const json& r : quantity.value("rows", json::array()))
    if (r.value("direction", std::string()) == "X") rows.push_back(r);
  return rows;
}
std::string wdSourceOf(const json& f) { return f.is_object() && f.contains("wd_source") && f.at("wd_source").is_string() ? f.at("wd_source").get<std::string>() : std::string(); }

void columnLoads(const doc::Document& document, const json& quantity, json& floors, json& told, json& give) {
  const json rows = storeyRows(quantity);
  if (rows.size() != floors.size()) return;
  const auto lives = doc::columnLives(document);
  for (std::size_t i = 0; i < floors.size(); ++i) {
    json& f = floors[i];
    if (numberIn(f, "wd_n_m2") && !columnWdIsFromModel(wdSourceOf(f))) continue;  // the person's own
    f.erase("wd_n_m2"), f.erase("wd_source");
    if (numberIn(f, "weight_kn") && numberIn(f, "area_m2")) continue;  // worked out from them, as before
    const std::string name = f.value("name", std::string());
    const ColumnWd wd = columnWdOf(rows, f, i, lives);
    if (!wd.value) {
      give.push_back({{"key", "wd_n_m2（" + name + "）"}, {"what", "柱の小径の Wd。" + wd.missing}});
      continue;
    }
    f["wd_n_m2"] = *wd.value, f["wd_source"] = wd.source;
    told.push_back(name + "：柱の小径の Wd " + two(*wd.value) + " N/m²（" + wd.source + "）");
  }
}
}  // namespace

std::vector<std::optional<double>> columnWdFromModel(const doc::Document& document) {
  std::vector<std::optional<double>> out;
  for (const auto& wd : columnWdWithSource(document)) out.push_back(wd ? std::optional<double>(wd->first) : std::nullopt);
  return out;
}

std::vector<std::optional<std::pair<double, std::string>>> columnWdWithSource(const doc::Document& document) {
  const auto quantity = checkWallQuantity(document);
  return columnWdOfReport(document, document.settings().wallCalculation, quantity ? *quantity : std::string());
}

std::vector<std::optional<std::pair<double, std::string>>> columnWdOfReport(const doc::Document& document, const std::string& inputs, const std::string& report) {
  const json input = json::parse(inputs, nullptr, false), quantity = json::parse(report, nullptr, false);
  const json floors = input.is_object() ? input.value("floors", json::array()) : json::array();
  std::vector<std::optional<std::pair<double, std::string>>> out(floors.size());
  if (!quantity.is_object()) return out;
  const json rows = storeyRows(quantity);
  if (rows.size() != floors.size()) return out;
  const auto lives = doc::columnLives(document);
  for (std::size_t i = 0; i < floors.size(); ++i)
    if (const ColumnWd wd = columnWdOf(rows, floors[i], i, lives); wd.value) out[i] = std::make_pair(*wd.value, wd.source);
  return out;
}

json wallInputsFromModel(const doc::Modeler& m, const json& given, json& read) {
  const doc::Document& d = m.document();
  if (!given.is_object()) throw std::runtime_error("inputs は object です");
  const auto assist = structureAssist(d, "{}");
  if (!assist) throw std::runtime_error(assist.error());
  const json seen = json::parse(*assist);
  const json suggested = seen.value("suggested_wall_floors", json::array());
  if (suggested.empty()) throw std::runtime_error("階が読めません。レベル 1FL・2FL（set_levels）と、囲まれた壁か床を先に作ります");
  json out = json::parse(d.settings().wallCalculation, nullptr, false);
  if (!out.is_object()) out = json::object();
  const auto round2 = [](double v) { return std::round(v * 100) / 100; };
  json told = json::array();

  // The floors in their order: what the person gave of a floor stays, the shape's figures are read again.
  const json before = out.value("floors", json::array());
  json floors = json::array();
  for (std::size_t i = 0; i < suggested.size(); ++i) {
    const json& s = suggested[i];
    json f = i < before.size() && before.size() == suggested.size() ? before[i] : json{{"id", s.at("id")}, {"name", s.at("name")}, {"walls_complete", false}};
    for (const char* key : {"plan", "wind_x_m2", "wind_y_m2"})
      if (s.contains(key)) f[key] = s.at(key);
    told.push_back(f.value("name", std::string()) + "：平面の範囲、見付面積 X " + s.value("wind_x_m2", json()).dump() + " ㎡・Y " + s.value("wind_y_m2", json()).dump() + " ㎡");
    floors.push_back(f);
  }
  // Lane codereview16: with a storey more or less, a floor's weight is no longer of what is above it: not carried over, and said.
  json lost = json::array();
  if (before.size() != suggested.size())
    for (const json& f : before) {
      std::string keys;
      for (const auto& [key, value] : f.items())
        if (key != "id" && key != "name" && key != "plan" && key != "wind_x_m2" && key != "wind_y_m2" && !value.is_null() && value != json(false)) keys += (keys.empty() ? "" : "・") + key;
      if (!keys.empty())
        lost.push_back({{"key", "floors（" + f.value("name", f.value("id", std::string())) + "）"},
                        {"what", "階の数が " + std::to_string(before.size()) + " から " + std::to_string(suggested.size()) + " に変わったので、前の入力（" + keys + "）は引き継いでいません。要る物を入れ直します"}});
    }
  out["floors"] = floors;
  if (!out.contains("walls")) out["walls"] = json::array();

  // The height: the top of the building above the level named GL.
  std::optional<double> ground;
  for (const auto& level : d.settings().levels)
    if (doc::isGroundLevelName(level.name)) ground = level.elevation;
  if (seen.contains("building_top_z") && seen.at("building_top_z").is_number() && ground) {
    // Lane handcheck1: up, never to a lower building (T and Ai grow with h); a tenth of a mm is the shape's own noise.
    out["height_m"] = std::ceil((seen.at("building_top_z").get<double>() - *ground) / 10 - 0.01) / 100;
    told.push_back("建物の高さ " + out["height_m"].dump() + " m（GL から、いちばん高い所まで）");
  }
  if (out.value("input_basis", std::string()).empty()) out["input_basis"] = "階・平面の範囲・見付面積・高さはモデルの形から";

  // What is given wins; the floors by id, a key at a time.
  json rest = given;
  if (rest.contains("floors")) {
    for (const json& g : rest.at("floors")) {
      bool found = false;
      for (json& f : out["floors"])
        if (g.is_object() && f.value("id", std::string()) == g.value("id", std::string())) f.merge_patch(g), found = true;
      if (!found) throw std::runtime_error("floors の id が、モデルの階にありません：" + g.dump());
    }
    rest.erase("floors");
  }
  out.merge_patch(rest);

  json give = lost;
  if (!out.contains("co_designated") || !out.at("co_designated").is_boolean())
    give.push_back({{"key", "co_designated"}, {"what", "地盤が著しく軟弱な区域（令第88条第2項ただし書）に指定された所か。true / false（特定行政庁の指定を人が確かめる）"}});
  if (!out.contains("wind_coefficient_cm_m2") || !out.at("wind_coefficient_cm_m2").is_number())
    give.push_back({{"key", "wind_coefficient_cm_m2"}, {"what", "見付面積に乗ずる数値（cm/㎡）。特定行政庁が、風の強い区域として指定・規則で定めた所かどうかで変わる（表は get_construction_guide wall_tables の wind）"}});
  // Tried on a copy: the storeys' weights as the calculation reads them with these inputs.
  doc::Modeler scratch;
  scratch.copyFrom(m);
  if (const auto done = scratch.setWallCalculation(out.dump()); !done) throw std::runtime_error(done.message());
  if (const auto quantity = checkWallQuantity(scratch.document())) columnLoads(scratch.document(), json::parse(*quantity), out["floors"], told, give);
  read = {{"read", told}, {"to_give", give}};
  // With the Wd known the columns' sizes are too: said here, before walls are laid out on columns that will change.
  json thin = json::array();
  double most = 0;
  if (const auto done = scratch.setWallCalculation(out.dump()); done)
    for (const doc::ColumnRow& c : doc::columnRows(scratch.document()))
      if (c.requiredMm && std::min(c.widthMm, c.depthMm) + 1e-9 < *c.requiredMm) {
        most = std::max(most, *c.requiredMm);
        thin.push_back({{"storey", c.storey}, {"role", c.role}, {"width", c.widthMm}, {"depth", c.depthMm}, {"required_mm", std::round(*c.requiredMm * 10) / 10}});
      }
  if (!thin.empty())
    read["columns_too_thin"] = {{"rows", thin}, {"basis", "令第43条第1項・平成12年建設省告示第1349号 第一（柱の小径）"},
                                {"fix", "柱を " + std::to_string(static_cast<int>(std::ceil(most))) + " mm 以上の角にして架構を作り直します：generate_frame {replace, from_walls: true, inputs: {sections: {column: 断面の id}}}（断面は人が決めます。list_sections）。耐力壁を配る前にします"}};
  return out;
}
}  // namespace sbr::construction
