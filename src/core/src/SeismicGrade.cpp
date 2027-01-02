// Lane grade1 (docs/lanes/grade1.md). Every value in the tables below was read in the notice's own text (国土交通省
// https://www.mlit.go.jp/jutakukentiku/house/content/001993699.pdf, pages 12-20 and 32-36, read 2027-01-01, the tables looked at as
// pictures too).
#include "sbr/SeismicGrade.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/ConstructionWall.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/OtherLaws.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/RegionValues.h"
#include "sbr/doc/Schedules.h"

using nlohmann::json;

namespace sbr::construction {
namespace {

constexpr double kEps = 1e-9;
constexpr const char* kNotice =
    "参考の確かめです。住宅性能表示の等級の認定・評価・適合の判定ではありません。評価方法基準の「壁量等による方法」の、本文で確かめた項目だけを計算しています。"
    "許容応力度計算などの別の方法は見ていません。等級は登録住宅性能評価機関が決めます";
constexpr const char* kBasis =
    "評価方法基準（平成13年国土交通省告示第1347号、最終改正 令和8年国土交通省告示第436号）第5 の 1-1(3)ホ・1-4(3)ホ。"
    "https://www.mlit.go.jp/jutakukentiku/house/content/001993699.pdf（2027-01-01 に読んだ）";

std::string fixed(double v, int places) {
  char t[48];
  std::snprintf(t, sizeof t, "%.*f", places, v);
  return t;
}
void need(bool good, const std::string& words) {
  if (!good) throw std::invalid_argument(words);
}
void onlyKeys(const json& o, const std::set<std::string>& names, const std::string& where) {
  need(o.is_object(), where + " は { } の形で入れます");
  for (const auto& [key, value] : o.items()) need(names.count(key) > 0, where + " に無い欄です：" + key);
}
std::string textOf(const json& o, const char* key) {
  return o.contains(key) && o.at(key).is_string() ? o.at(key).get<std::string>() : std::string();
}
std::optional<double> numberOf(const json& o, const char* key) {
  if (!o.is_object() || !o.contains(key) || !o.at(key).is_number()) return std::nullopt;
  return o.at(key).get<double>();
}
void addOnce(json& list, const std::string& words) {
  if (std::find(list.begin(), list.end(), json(words)) == list.end()) list.push_back(words);
}

struct Rect {
  double x0 = 0, x1 = 0, y0 = 0, y1 = 0;
  double lo(bool x) const { return x ? x0 : y0; }
  double hi(bool x) const { return x ? x1 : y1; }
};
std::array<double, 2> rangeOf(const json& o, const char* key, const std::string& where) {
  need(o.contains(key) && o.at(key).is_array() && o.at(key).size() == 2 && o.at(key)[0].is_number() && o.at(key)[1].is_number(),
       where + "." + key + " は [始, 終]（mm）です");
  const double a = o.at(key)[0].get<double>(), b = o.at(key)[1].get<double>();
  need(std::isfinite(a) && std::isfinite(b) && b - a > 1, where + "." + key + " は 始 < 終 です");
  return {a, b};
}
Rect rectOf(const json& o, const std::string& where) {
  const auto x = rangeOf(o, "x", where), y = rangeOf(o, "y", where);
  return {x[0], x[1], y[0], y[1]};
}
double overlap(const Rect& a, const Rect& b) {
  return std::max(0.0, std::min(a.x1, b.x1) - std::max(a.x0, b.x0)) * std::max(0.0, std::min(a.y1, b.y1) - std::max(a.y0, b.y0));
}

struct Region {
  Rect at;
  double value = 0;
  bool hole = false;
};
struct WallLine {
  double at = 0, a = 0, b = 0, effective = 0;
  bool semi = false;
};
struct Storey {
  std::string id, name;
  bool complete = false;
  std::optional<double> area;
  std::optional<Rect> box;
  std::vector<Rect> rects;  // the plan, known
  std::vector<Region> regions;
  bool regionsGiven = false;
  json regionMissing = json::array();
  std::vector<WallLine> walls[2];  // along X, along Y
  bool uncounted[2] = {false, false}, braced[2] = {false, false};
  json rows[2];
};

// One way to read the text, a bit per question. 0: the recommended reading of each.
enum ReadingBit : unsigned {
  kSemi = 1, kRecess = 2, kAlpha = 4, kSingle = 8, kLength = 16, kDuctile = 32, kModel = 64, kMixed = 128, kWindLength = 256, kReadings = 512
};
struct ReadingWords {
  unsigned bit;
  const char *key, *question, *recommended, *other;
};
const std::vector<ReadingWords>& readingWords() {
  static const std::vector<ReadingWords> words = {
      {kSemi, "semi_walls", "耐力壁線の有効壁長に、準耐力壁等（告示1100号 第一第12号）を入れるか",
       "入れない（安全側。字のままなら「告示第1各号に掲げるもの」に入る）", "入れる"},
      {kRecess, "outer_lines", "L 形などの平面で、引っ込んだ所の外壁の線も「外壁線の最外周」と見るか", "見ない（いちばん外の線だけ）", "見る"},
      {kAlpha, "alpha_overlap", "α の 2.0（外壁線が②b に当たらない）と 0.5（中間に 2 階の耐力壁線が無い）の両方に当たる時", "2.0（安全側）", "0.5"},
      {kSingle, "alpha_single_storey", "平屋の α を、2 階の耐力壁線が無いので 0.5 と見るか", "1.0（安全側。耐風等級の CW は平屋と 2 階で同じ 0.014）", "0.5"},
      {kLength, "floor_length", "②b の「床の長さ」を、どこで測るか", "その線の所の床の長さ", "階の端から端まで（長い方）"},
      {kDuctile, "ductile_scope", "12 m まで広げられる「各方向で筋かいを含まない壁のみを用いる場合」を、どの範囲で見るか", "全部の階のその方向", "その階のその方向"},
      {kModel, "given_or_model", "壁量の入力の値と、モデルから出る値が違う（読みの違いではなく、入力の食い違い）", "入力の値", "モデルの値"},
      {kMixed, "mixed_floor", "耐力壁線の方向と直交する方向の両方に、違う床組が混ざる時の順番", "先に直交方向の低い方、次に式 2 の平均（安全側）", "先に式 2 の平均、次に低い方"},
      {kWindLength, "wind_floor_length", "耐風等級の式の L を、長さの変わる床組でどこで測るか", "いちばん短い所（安全側）", "いちばん長い所"},
  };
  return words;
}

// The plan's length along the line's direction just beside `at` (the longer of the two sides), m.
double sectionLength(const Storey& s, bool alongX, double at) {
  double best = 0;
  for (const double side : {at - 1.5, at + 1.5}) {
    double sum = 0;
    for (const Rect& r : s.rects)
      if (r.lo(!alongX) <= side && side <= r.hi(!alongX)) sum += r.hi(alongX) - r.lo(alongX);
    best = std::max(best, sum);
  }
  return best / 1000;
}

struct Line {
  double at = 0, effective = 0, needed = 0;
  bool outer = false, strong = false;  // ②a, ②b
};
// ②: the 耐力壁線 of a storey in a direction. A wall within 1 m goes to one line only (the outer lines first, then the strongest).
// `loose`: every wall position may be a line and a wall may help several: no arrangement gives more (used before saying 超える).
std::vector<Line> wallLines(const Storey& s, bool alongX, unsigned reading, bool loose = false) {
  const double lo = s.box->lo(!alongX), hi = s.box->hi(!alongX);
  std::vector<double> outers = {lo, hi};
  if (reading & kRecess) {
    std::set<double> edges;
    for (const Rect& r : s.rects) edges.insert(r.lo(!alongX)), edges.insert(r.hi(!alongX));
    for (const double e : edges) {
      if (e <= lo + 1 || e >= hi - 1) continue;
      const auto covered = [&](double along, double across) {
        return std::any_of(s.rects.begin(), s.rects.end(), [&](const Rect& r) {
          return r.lo(alongX) < along && along < r.hi(alongX) && r.lo(!alongX) < across && across < r.hi(!alongX);
        });
      };
      std::set<double> cuts;
      for (const Rect& r : s.rects) cuts.insert(r.lo(alongX)), cuts.insert(r.hi(alongX));
      for (auto it = cuts.begin(); it != cuts.end() && std::next(it) != cuts.end(); ++it)
        if (const double middle = (*it + *std::next(it)) / 2; covered(middle, e - 1) != covered(middle, e + 1)) {
          outers.push_back(e);
          break;
        }
    }
  }
  std::vector<WallLine> free;
  for (const WallLine& w : s.walls[alongX ? 0 : 1])
    if (!w.semi || (reading & kSemi)) free.push_back(w);
  const auto neededAt = [&](double at) {
    const double length = (reading & kLength) ? (s.box->hi(alongX) - s.box->lo(alongX)) / 1000 : s.rects.empty() ? 0.0 : sectionLength(s, alongX, at);
    return std::max(4.0, 0.6 * length);
  };
  const auto near = [](const WallLine& w, double at) { return std::abs(w.at - at) <= 1000 + 0.5; };
  const auto sumNear = [&](double at) {
    double sum = 0;
    for (const WallLine& w : free)
      if (near(w, at)) sum += w.effective;
    return sum;
  };
  std::vector<Line> lines;
  for (const double at : outers) {
    Line line;
    line.at = at, line.outer = true, line.needed = neededAt(at);
    lines.push_back(line);
  }
  if (loose) {
    for (Line& line : lines) line.effective = sumNear(line.at), line.strong = line.effective + kEps >= line.needed;
    std::set<double> positions;
    for (const WallLine& w : free) positions.insert(w.at);
    for (const double at : positions)
      if (sumNear(at) + kEps >= neededAt(at) &&
          std::none_of(lines.begin(), lines.end(), [&](const Line& l) { return std::abs(l.at - at) <= 1; }))  // not the outer line again
        lines.push_back({at, sumNear(at), neededAt(at), false, true});
  } else {
    std::vector<WallLine> left;
    for (const WallLine& w : free) {
      Line* to = nullptr;
      for (Line& line : lines)
        if (near(w, line.at) && (!to || std::abs(w.at - line.at) < std::abs(w.at - to->at))) to = &line;
      if (to) to->effective += w.effective;
      else left.push_back(w);
    }
    for (Line& line : lines) line.strong = line.effective + kEps >= line.needed;
    free = left;
    while (!free.empty()) {
      double best = -1, at = 0;
      for (const WallLine& w : free)
        if (const double sum = sumNear(w.at); sum + kEps >= neededAt(w.at) && sum > best + kEps) best = sum, at = w.at;
      if (best < 0) break;
      lines.push_back({at, best, neededAt(at), false, true});
      free.erase(std::remove_if(free.begin(), free.end(), [&](const WallLine& w) { return near(w, at); }), free.end());
    }
  }
  std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.at < b.at; });
  return lines;
}

struct Zone {
  double from = 0, to = 0, span = 0, alpha = 0;
  double shortest = 0, longest = 0;  // the floor's length along the lines, m
  std::optional<double> have;        // ΔQE
};
// ③: what lies between two lines next to each other: α, l, the floor's length and ΔQE (式2, with the lowest part across).
std::vector<Zone> zonesOf(const Storey& s, const Storey* upper, bool alongX, unsigned reading, bool single) {
  const std::vector<Line> lines = wallLines(s, alongX, reading);
  const std::vector<Line> over = upper && upper->box ? wallLines(*upper, alongX, reading) : std::vector<Line>();
  std::vector<Zone> zones;
  for (std::size_t i = 0; i + 1 < lines.size(); ++i) {
    Zone z;
    z.from = lines[i].at, z.to = lines[i + 1].at, z.span = (z.to - z.from) / 1000;
    const bool weak = (lines[i].outer && !lines[i].strong) || (lines[i + 1].outer && !lines[i + 1].strong);
    bool half = false;
    if (upper) half = std::none_of(over.begin(), over.end(), [&](const Line& l) { return l.at > z.from + 1 && l.at < z.to - 1; });
    else if (single) half = (reading & kSingle) != 0;
    z.alpha = weak && half ? ((reading & kAlpha) ? 0.5 : 2.0) : weak ? 2.0 : half ? 0.5 : 1.0;
    if (!s.rects.empty()) {
      std::set<double> along, across = {z.from, z.to};
      const auto cut = [&](const Rect& r) {
        along.insert(r.lo(alongX)), along.insert(r.hi(alongX));
        for (const double c : {r.lo(!alongX), r.hi(!alongX)})
          if (c > z.from && c < z.to) across.insert(c);
      };
      for (const Rect& r : s.rects) cut(r);
      for (const Region& r : s.regions) cut(r.at);
      const std::vector<double> u(along.begin(), along.end()), v(across.begin(), across.end());
      std::vector<double> lowest(u.size(), -1);
      double slice = -1;
      bool whole = true;
      for (std::size_t j = 0; j + 1 < v.size(); ++j) {
        if (v[j + 1] - v[j] < 0.5) continue;
        double length = 0, sum = 0;
        for (std::size_t k = 0; k + 1 < u.size(); ++k) {
          const double a = (u[k] + u[k + 1]) / 2, c = (v[j] + v[j + 1]) / 2;
          const auto inside = [&](const Rect& r) { return r.lo(alongX) < a && a < r.hi(alongX) && r.lo(!alongX) < c && c < r.hi(!alongX); };
          if (std::none_of(s.rects.begin(), s.rects.end(), inside)) continue;
          length += u[k + 1] - u[k];
          const auto region = std::find_if(s.regions.begin(), s.regions.end(), [&](const Region& r) { return inside(r.at); });
          if (region == s.regions.end()) {
            whole = whole && u[k + 1] - u[k] < 0.5;
            continue;
          }
          sum += region->value * (u[k + 1] - u[k]);
          lowest[k] = lowest[k] < 0 ? region->value : std::min(lowest[k], region->value);
        }
        if (length <= 0) continue;
        slice = slice < 0 ? sum / length : std::min(slice, sum / length);
        z.shortest = z.shortest <= 0 ? length / 1000 : std::min(z.shortest, length / 1000);
        z.longest = std::max(z.longest, length / 1000);
      }
      if (whole && slice >= 0) {
        double length = 0, sum = 0;
        for (std::size_t k = 0; k + 1 < u.size(); ++k)
          if (lowest[k] >= 0) length += u[k + 1] - u[k], sum += lowest[k] * (u[k + 1] - u[k]);
        z.have = (reading & kMixed) ? slice : sum / length;
      }
    }
    zones.push_back(z);
  }
  return zones;
}

// The answer by every reading: 範囲内 / 超える only when they all say so.
struct Judged {
  std::optional<bool> fits;
  json readings = json::array();
};
Judged byEveryReading(const std::function<std::optional<bool>(unsigned)>& fits) {
  Judged out;
  const auto own = fits(0);
  bool same = own.has_value();
  for (unsigned r = 1; same && r < kReadings; ++r) same = fits(r) == own;
  if (same) {
    out.fits = own;
    return out;
  }
  if (!own) return out;
  const auto word = [](const std::optional<bool>& f) { return !f ? "未評価" : *f ? "範囲内" : "超える"; };
  for (const ReadingWords& w : readingWords()) {
    const auto other = fits(w.bit);
    if (other == own) continue;
    out.readings.push_back({{"key", w.key}, {"question", w.question}, {"recommended", w.recommended}, {"recommended_answer", word(own)},
                            {"other", w.other}, {"other_answer", word(other)}});
  }
  if (out.readings.empty())
    out.readings.push_back({{"key", "together"}, {"question", "読み方の選び方をいくつか合わせると、答えが変わります"}, {"recommended_answer", word(own)}});
  return out;
}

const char* answerWord(const std::string& status) { return status == "within" ? "範囲内" : status == "over" ? "超える" : "未評価"; }

struct Target {
  const char *key, *name;
  int grade;  // 0: the wind
};
constexpr Target kTargets[] = {{"quake2", "耐震等級（構造躯体の倒壊等防止）2", 2}, {"quake3", "耐震等級（構造躯体の倒壊等防止）3", 3}, {"wind2", "耐風等級 2", 0}};

}  // namespace

std::optional<double> seismicGradeFactor(int grade) {
  if (grade == 1) return 1.00;
  if (grade == 2) return 1.25;
  if (grade == 3) return 1.50;
  return std::nullopt;
}

std::optional<double> windGrade2Coefficient(double v0) {
  static const std::map<int, double> table = {{30, 53}, {32, 60}, {34, 67}, {36, 76}, {38, 84}, {40, 93}, {42, 103}, {44, 113}, {46, 123}};
  for (const auto& [speed, value] : table)
    if (std::abs(v0 - speed) < kEps) return value;
  return std::nullopt;
}

double floorMultiplier(const json& construction) {
  need(construction.is_array() && !construction.empty(), "construction は [{\"row\": \"5\"}] のように、③の表の行を並べます");
  static const std::map<int, double> own = {{1, 1}, {2, 0.7}, {5, 3}, {6, 1.2}, {7, 0.3}, {8, 0.2}, {11, 0.5}, {12, 0.7}, {13, 0.1}, {14, 0.2}, {15, 0.15}, {16, 0.3}, {17, 0.5}};
  struct Times {
    double by;
    std::set<int> of;
  };
  static const std::map<int, Times> times = {{3, {1.6, {1, 2}}},   {4, {2, {1, 2}}},          {9, {1.2, {7, 8}}},
                                             {10, {1.3, {7, 8}}}, {18, {1.2, {15, 16, 17}}}, {19, {1.6, {15, 16, 17}}}};
  const auto rowOf = [](const json& o, const char* key) {
    const std::string text = textOf(o, key);
    need(!text.empty() && text.size() <= 2 && text.find_first_not_of("0123456789") == std::string::npos, std::string(key) + " は ③の表の行の番号（\"1\"〜\"19\"）です");
    return std::stoi(text);
  };
  double sum = 0;
  std::set<int> groups;
  for (const json& one : construction) {
    onlyKeys(one, {"row", "of"}, "construction");
    const int row = rowOf(one, "row");
    const int group = row <= 10 ? 0 : row <= 14 ? 1 : 2;
    need(groups.insert(group).second, "③の表の（1）〜（10）、（11）〜（14）、（15）〜（19）から、それぞれ 1 つまでです（表の（20））");
    if (const auto value = own.find(row); value != own.end()) {
      need(!one.contains("of"), "行 " + std::to_string(row) + " に of はありません");
      sum += value->second;
    } else if (const auto by = times.find(row); by != times.end()) {
      need(one.contains("of"), "行 " + std::to_string(row) + " は、どの行に乗じるか（of）が要ります");
      const int of = rowOf(one, "of");
      need(by->second.of.count(of) > 0, "行 " + std::to_string(row) + " は、行 " + std::to_string(of) + " には乗じません");
      sum += by->second.by * own.at(of);
    } else
      need(false, "③の表に無い行です：" + std::to_string(row));
  }
  return sum;
}

std::optional<double> jointMultiplier(const std::string& row) {
  static const std::map<std::string, double> table = {{"1", 0.7}, {"2", 1.0}, {"3", 1.4}, {"4", 1.6}, {"5", 1.9}, {"6", 3.0}, {"7", 1.8}, {"8", 2.8}, {"9", 3.7}, {"10", 4.7}, {"11", 5.6}};
  const auto it = table.find(row);
  return it == table.end() ? std::nullopt : std::optional<double>(it->second);
}

double neededJointMultiplier(double floorMultiplier, double spanM) { return std::max(0.7, 0.185 * floorMultiplier * spanM); }

static std::string reportMade(const doc::Document& d, const json& opt) {
  onlyKeys(opt, {"targets", "inputs", "as_of"}, "seismic_grade");
  const json in = opt.value("inputs", json::object());
  onlyKeys(in, {"z", "v0", "floors", "joints", "joints_complete", "girt_joints"}, "inputs");
  std::vector<Target> targets;
  if (opt.contains("targets")) {
    need(opt.at("targets").is_array() && !opt.at("targets").empty(), "targets は [\"quake2\", \"quake3\", \"wind2\"] の中から選びます");
    for (const Target& t : kTargets)
      if (std::find(opt.at("targets").begin(), opt.at("targets").end(), json(t.key)) != opt.at("targets").end()) targets.push_back(t);
    std::set<std::string> asked;
    for (const json& t : opt.at("targets")) need(t.is_string() && asked.insert(t.get<std::string>()).second, "targets に同じ物か、字でない物があります");
    need(asked.size() == targets.size(), "targets は quake2・quake3・wind2 だけです");
  } else
    targets.assign(std::begin(kTargets), std::end(kTargets));

  // ---- the wall quantity's own report: the storeys, the walls counted, Lw ----
  json wallOptions = json::object();
  if (opt.contains("as_of")) wallOptions["as_of"] = opt.at("as_of");
  const auto checked = checkWallQuantity(d, wallOptions.dump());
  json walls = json::object(), general = json::array();
  if (checked) walls = json::parse(*checked);
  else general.push_back("壁量の入力（set_wall_calculation）が読めません：" + checked.error());
  const json given = walls.value("inputs", json::object());
  const json table = walls.value("table_snapshot", json());

  std::vector<Storey> storeys;
  std::vector<std::string> noted;
  for (const json& f : given.value("floors", json::array())) {
    Storey s;
    s.id = textOf(f, "id"), s.name = textOf(f, "name").empty() ? s.id : textOf(f, "name");
    s.complete = f.contains("walls_complete") && f.at("walls_complete").is_boolean() && f.at("walls_complete").get<bool>();
    s.area = numberOf(f, "area_m2");
    if (f.contains("plan") && f.at("plan").is_object()) s.box = rectOf(f.at("plan"), "plan");
    for (const json& r : walls.value("rows", json::array()))
      if (r.at("floor") == s.id) {
        s.rows[r.at("direction") == "X" ? 0 : 1] = r;
        if (!s.area) s.area = numberOf(r, "area_used_m2");
      }
    for (const json& w : walls.value("walls", json::array())) {
      if (textOf(w, "floor") != s.id) continue;
      const int k = textOf(w, "direction") == "X" ? 0 : 1;
      const auto effective = numberOf(w, "effective_m");
      if (!effective || !w.contains("start") || !w.at("start").is_array()) {
        s.uncounted[k] = true;
        continue;
      }
      WallLine line;
      line.at = w.at("start").at(k == 0 ? 1 : 0).get<double>();
      line.effective = *effective;
      line.semi = textOf(w, "kind") == "semi";
      if (!line.semi)
        for (const json& put : given.value("walls", json::array())) {
          if (put.value("id", json()) != w.at("id")) continue;
          for (const char* key : {"spec", "spec2"}) {
            const std::string spec = textOf(put, key);
            if (spec.empty() || !table.is_object() || !table.at("entries").contains(spec)) continue;
            const json& e = table.at("entries").at(spec);
            if (e.value("brace", false) || e.contains("combined")) s.braced[k] = true;
          }
        }
      s.walls[k].push_back(line);
    }
    storeys.push_back(std::move(s));
  }
  if (storeys.empty() && general.empty()) general.push_back("壁量の入力（階・耐力壁・荷重。set_wall_calculation）がありません");
  if (storeys.size() > 2) general.push_back("階数が 3 以上です。壁量等による方法（ホ）は階数が 2 以下の木造だけの方法です");
  if (!wallFloorsInOrder(given.value("floors", json::array()))) general.push_back("壁量の階が、下の階からの順に並んでいません");
  if (walls.contains("rows") && textOf(given, "input_basis").empty()) general.push_back("壁量の入力の根拠（input_basis）が未記入です");
  for (const Storey& s : storeys)
    for (const json& row : s.rows)
      if (row.is_object())
        for (const json& why : row.value("reasons", json::array()))  // what stops every row of the wall quantity stops this too
          if (const std::string text = why.get<std::string>(); text.rfind("計算対象の架構が", 0) == 0 || text.rfind("表の施行日", 0) == 0) addOnce(general, text);
  const doc::StructureRouteState route = doc::structureRoute(d);
  double total = 0;
  for (const Storey& s : storeys) total += s.area.value_or(0);
  if (route.needsCalculation)
    general.push_back("建築基準法第20条第1項" + route.clause + "の建物です（" + route.reasons + "）。壁量等による方法（ホ）は、その建物を除いています");
  else if (total > 300 + kEps || numberOf(given, "height_m").value_or(0) > 16 + kEps)
    general.push_back("延べ面積が 300 m² か、高さが 16 m を超えています。壁量等による方法（ホ）は、建築基準法第20条第1項第二号・第三号の建物を除いています");

  // ---- what is given beside the model ----
  const auto siteValue = [&](const char* key, const std::string& label, std::optional<double> own, const std::string& basis, const std::string& where,
                             json& missing) -> std::optional<double> {
    if (!in.contains(key)) {
      if (!own) missing.push_back(label + "（敷地の値が確定していません。set_site_region の accept で確定するか、inputs." + where + " {value, source}）");
      else noted.push_back(label + " = " + json(*own).dump() + "：" + basis);
      return own;
    }
    onlyKeys(in.at(key), {"value", "source"}, std::string("inputs.") + key);
    const auto value = numberOf(in.at(key), "value");
    need(value && *value > 0 && !textOf(in.at(key), "source").empty(), std::string("inputs.") + key + " には value と source（出典）が要ります");
    if (own && std::abs(*own - *value) > kEps) {
      missing.push_back(label + "（入力 " + json(*value).dump() + " と、敷地で確定した値 " + json(*own).dump() + " が違います。どちらかにそろえます）");
      return std::nullopt;
    }
    noted.push_back(label + " = " + json(*value).dump() + "：入力の値（出典：" + textOf(in.at(key), "source") + "）");
    return value;
  };
  json zMissing = json::array(), v0Missing = json::array();
  std::string zBasis;
  const auto siteZ = doc::confirmedRegionValue(d, "seismic_z", &zBasis);
  const auto z = siteValue("z", "地震地域係数 Z", siteZ, zBasis, "z", zMissing);
  if (z) need(*z <= 1 + kEps, "地震地域係数 Z は 1.0 までです（昭和55年建設省告示第1793号 第一の表）");
  const doc::SiteWind wind = doc::siteWind(d);
  const auto v0 = siteValue("v0", "基準風速 V0", wind.v0 > 0 ? std::optional<double>(wind.v0) : std::nullopt, wind.basis, "v0", v0Missing);
  const auto windValue = v0 ? windGrade2Coefficient(*v0) : std::nullopt;
  if (v0 && !windValue) v0Missing.push_back("基準風速 V0 = " + json(*v0).dump() + " m/s は、1-4(3)ホ①の表（30〜46 の偶数）にありません");

  const auto storeyById = [&](const std::string& id) -> Storey* {
    for (Storey& s : storeys)
      if (s.id == id) return &s;
    return nullptr;
  };
  if (in.contains("floors")) {
    need(in.at("floors").is_array(), "inputs.floors は [{id, plan_rects, diaphragms}] です");
    std::set<std::string> seen;
    for (const json& f : in.at("floors")) {
      onlyKeys(f, {"id", "plan_rects", "diaphragms"}, "inputs.floors");
      Storey* s = storeyById(textOf(f, "id"));
      need(s != nullptr, "inputs.floors の id「" + textOf(f, "id") + "」は、壁量の入力の階にありません");
      need(seen.insert(s->id).second, "inputs.floors に同じ階が 2 つあります：" + s->id);
      if (f.contains("plan_rects")) {
        need(f.at("plan_rects").is_array() && !f.at("plan_rects").empty(), "plan_rects は [{x: [始, 終], y: [始, 終]}]（mm）です");
        for (const json& r : f.at("plan_rects")) {
          onlyKeys(r, {"x", "y"}, "plan_rects");
          const Rect rect = rectOf(r, "plan_rects");
          for (const Rect& other : s->rects) need(overlap(rect, other) < 1, "plan_rects の四角が重なっています（重ねずに並べます）");
          s->rects.push_back(rect);
        }
        Rect box = s->rects.front();
        for (const Rect& r : s->rects) box = {std::min(box.x0, r.x0), std::max(box.x1, r.x1), std::min(box.y0, r.y0), std::max(box.y1, r.y1)};
        if (s->box)
          need(std::max({std::abs(box.x0 - s->box->x0), std::abs(box.x1 - s->box->x1), std::abs(box.y0 - s->box->y0), std::abs(box.y1 - s->box->y1)}) <= 1,
               s->name + "：plan_rects の端が、壁量の入力の平面の範囲（plan）と合いません");
        s->box = box;
      }
      if (f.contains("diaphragms")) {
        need(f.at("diaphragms").is_array(), "diaphragms は [{x, y, construction | void | value}] です");
        s->regionsGiven = true;
        for (const json& r : f.at("diaphragms")) {
          onlyKeys(r, {"x", "y", "construction", "void", "value", "source"}, "diaphragms");
          Region region;
          region.at = rectOf(r, "diaphragms");
          for (const Region& other : s->regions) need(overlap(region.at, other.at) < 1, "diaphragms の四角が重なっています（重ねずに並べます）");
          need(r.contains("construction") + r.contains("void") + r.contains("value") == 1, "diaphragms の 1 つには construction・void・value のどれか 1 つを入れます");
          if (r.contains("construction")) region.value = floorMultiplier(r.at("construction"));
          else if (r.contains("void")) {
            need(textOf(r, "void") == "吹抜け" || textOf(r, "void") == "階段室", "void は「吹抜け」か「階段室」です（存在床倍率 0）");
            region.hole = true;
          } else {
            const auto value = numberOf(r, "value");
            need(value && *value >= 0 && !textOf(r, "source").empty(), "diaphragms の value（計算で定めた存在床倍率。③ただし書き）には source が要ります");
            region.value = *value;
          }
          s->regions.push_back(region);
        }
      }
    }
  }
  for (Storey& s : storeys)
    if (s.rects.empty() && s.box && s.area && std::abs((s.box->x1 - s.box->x0) * (s.box->y1 - s.box->y0) / 1e6 - *s.area) < 0.011) s.rects.push_back(*s.box);

  // ---- what the model has of the floors: told, and holes not given ----
  json model = json::array();
  {
    const auto levelOf = [&](const Storey& s) -> std::optional<double> {
      int n = doc::floorLevelStorey(s.name);
      if (n == 0) n = doc::floorLevelStorey(s.id + "FL");
      std::optional<double> z0;
      for (const auto& l : d.settings().levels)
        if (n != 0 && doc::floorLevelStorey(l.name) == n && (!z0 || l.elevation < *z0)) z0 = l.elevation;
      return z0;
    };
    for (std::size_t i = 0; i < storeys.size(); ++i) {
      const auto z0 = levelOf(storeys[i]), z1 = i + 1 < storeys.size() ? levelOf(storeys[i + 1]) : std::nullopt;
      if (!z0) continue;
      int sheets = 0, corners = 0;
      for (const auto& o : d.objects()) {
        const auto kind = o.attributes.find("kind");
        if (kind == o.attributes.end() || (kind->second != "floor_sheathing" && kind->second != "horizontal_brace" && kind->second != "stair")) continue;
        const Bnd_Box b = d.worldBounds(o);
        if (b.IsVoid()) continue;
        double x0, y0, low, x1, y1, high;
        b.Get(x0, y0, low, x1, y1, high);
        if (kind->second == "stair") {
          if (!z1 || low > *z0 + 600 || high < *z1 - 600 || !storeys[i].regionsGiven) continue;
          const Rect stair{x0, x1, y0, y1};
          double open = 0;
          for (const Region& r : storeys[i].regions)
            if (r.hole) open += overlap(stair, r.at);
          if (open < 0.5 * (x1 - x0) * (y1 - y0))
            addOnce(storeys[i].regionMissing, storeys[i].name + "：モデルに階段があるのに、その上の床に階段室（void）が入っていません");
        } else if (low > *z0 + 600 && (!z1 || high < *z1 + 600))
          ++(kind->second == "floor_sheathing" ? sheets : corners);
      }
      if (sheets + corners > 0)
        model.push_back(storeys[i].name + "の上：床の合板 " + std::to_string(sheets) + " 枚・火打 " + std::to_string(corners) +
                        " 本。くぎの種類と間隔、四周の受け材、根太との高さの差はモデルに無いので、床倍率の行は決めません");
    }
    if (storeys.size() == 2 && storeys[0].regionsGiven) {
      double hole = 0, open = 0;
      for (const auto& r : doc::areaTable(d).rows)
        if (doc::floorLevelStorey(r.level) == 2) open = r.voidArea / 1e6;
      for (const Region& r : storeys[0].regions)
        if (r.hole) hole += (r.at.x1 - r.at.x0) * (r.at.y1 - r.at.y0) / 1e6;
      if (open > hole + 0.1)
        storeys[0].regionMissing.push_back(storeys[0].name + "：モデルの 2 階の吹抜け " + fixed(open, 2) + " m² より、入れた吹抜け・階段室 " + fixed(hole, 2) + " m² が小さいです");
    }
  }

  // ---- the items ----
  json items = json::array();
  const auto put = [&](json item, const std::string& status, const json& missing, const json& readings, const std::string& text) {
    const std::string now = general.empty() ? status : "not_evaluated";
    item["status"] = now, item["answer"] = answerWord(now), item["missing"] = json::array(), item["text"] = text;
    for (const json& m : general) item["missing"].push_back(m);
    for (const json& m : missing) addOnce(item["missing"], m.get<std::string>());
    if (general.empty() && !readings.empty()) {
      item["readings"] = readings;
      for (const json& r : readings) addOnce(item["missing"], "読み方の決め：" + r.at("question").get<std::string>());
    }
    items.push_back(std::move(item));
  };
  const auto lwOf = [&](const Storey& s, int k, unsigned reading) -> std::optional<double> {
    if (!s.rows[k].is_object()) return std::nullopt;
    const auto own = numberOf(s.rows[k], "earthquake_cm_m2");
    if (own && (reading & kModel) && s.rows[k].contains("lw_model"))
      if (const auto other = numberOf(s.rows[k].at("lw_model"), "lw_cm_m2")) return other;
    return own;
  };
  const auto modelValue = [&](const Storey& s, int k, const char* key) -> std::optional<double> {
    if (!s.rows[k].is_object() || !s.rows[k].contains("model_check")) return std::nullopt;
    for (const json& one : s.rows[k].at("model_check").value("differs", json::array()))
      if (textOf(one, "key") == key) return numberOf(one, "model");
    return std::nullopt;
  };
  const auto lwMissing = [&](const Storey& s, int k) {
    json out = json::array();
    out.push_back(s.name + " の Lw（荷重 Σwi・高さ・区域 C0・床面積）");
    if (s.rows[k].is_object())
      for (const json& why : s.rows[k].value("reasons", json::array()))
        if (const std::string text = why.get<std::string>(); text.rfind("Lw が", 0) == 0 || text.rfind("モデルの荷重に", 0) == 0) out.push_back(text);
    return out;
  };
  const char* windKeys[] = {"wind_x_m2", "wind_y_m2"};
  const auto windArea = [&](std::size_t i) { return given.at("floors").at(i); };

  for (const Target& t : targets) {
    const double factor = t.grade ? *seismicGradeFactor(t.grade) : 0;
    for (std::size_t i = 0; i < storeys.size(); ++i)
      for (int k = 0; k < 2; ++k) {
        const Storey& s = storeys[i];
        const std::string direction = k == 0 ? "X" : "Y", place = s.name + " " + direction + " 方向";
        // ① 必要壁量
        json missing = json::array();
        if (!s.complete) missing.push_back(s.name + " の耐力壁の入力完了の確かめ（walls_complete）");
        const json& row = s.rows[k];
        const double attic = row.is_object() ? numberOf(row, "attic_m2").value_or(0) : 0;
        const auto neededBy = [&](unsigned reading) -> std::optional<double> {
          if (t.grade) {
            const auto lw = lwOf(s, k, reading);
            if (!lw || !z || !s.area) return std::nullopt;
            double area = *s.area;
            if (reading & kModel) area = modelValue(s, k, "area_m2").value_or(area);
            return *lw * *z * factor * (area + attic) / 100;
          }
          auto area = numberOf(windArea(i), windKeys[k]);
          if (area && (reading & kModel)) area = modelValue(s, k, windKeys[k]).value_or(*area);
          if (!area || !windValue) return std::nullopt;
          return *area * *windValue / 100;
        };
        double existing = row.is_object() ? numberOf(row, "known_existing_m").value_or(0) : 0;
        const auto haveBy = [&](unsigned reading) {
          if ((reading & kModel) && row.is_object() && row.contains("model_check")) return std::min(existing, numberOf(row.at("model_check"), "existing_m").value_or(existing));
          return existing;
        };
        if (t.grade) {
          for (const json& m : zMissing) missing.push_back(m);
          if (!lwOf(s, k, 0)) for (const json& m : lwMissing(s, k)) missing.push_back(m);
          if (!s.area) missing.push_back(s.name + " の床面積（area_m2）");
        } else {
          for (const json& m : v0Missing) missing.push_back(m);
          if (!numberOf(windArea(i), windKeys[k])) missing.push_back(place + "の見付面積（" + std::string(windKeys[k]) + "。床から 1.35 m 以下を除く）");
        }
        {
          json item = {{"key", "wall_quantity"}, {"name", "必要壁量"}, {"target", t.key}, {"floor", s.id}, {"direction", direction}, {"unit", "m"},
                       {"basis", t.grade ? "1-1(3)ホ①（告示1100号 第三 第1項第一号の読み替え）" : "1-4(3)ホ①（告示1100号 第三 第1項第二号の読み替え）"}};
          const auto needed = neededBy(0);
          if (needed) item["needed"] = *needed, item["existing"] = existing;
          std::string status = "not_evaluated", text = place + "：必要壁量が出ません";
          json readings = json::array();
          if (needed) {
            text = t.grade ? place + "：Lw " + fixed(*lwOf(s, k, 0), 3) + " cm/m² × Z " + json(*z).dump() + " × 等級の倍率 " + fixed(factor, 2) + " × 床面積 " +
                                 fixed(*s.area + attic, 3) + " m² ÷ 100 ＝ 必要 " + fixed(*needed, 3) + " m、存在 " + fixed(existing, 3) + " m"
                           : place + "：見付面積 " + fixed(*numberOf(windArea(i), windKeys[k]), 3) + " m² × " + json(*windValue).dump() + " cm/m² ÷ 100 ＝ 必要 " +
                                 fixed(*needed, 3) + " m、存在 " + fixed(existing, 3) + " m";
            const Judged judged = byEveryReading([&](unsigned r) -> std::optional<bool> {
              const auto n = neededBy(r);
              return n ? std::optional<bool>(haveBy(r) + 1e-10 >= *n) : std::nullopt;
            });
            readings = judged.readings;
            if (judged.fits) status = *judged.fits ? "within" : "over";
            if (s.uncounted[k]) {
              if (status == "over") status = "not_evaluated", missing.push_back(place + "に、数えていない耐力壁があります（check_wall_quantity の walls の reasons）");
              else text += "（数えていない耐力壁は 0 とした）";
            }
          }
          if (!missing.empty()) status = "not_evaluated";
          put(item, status, missing, readings, text);
        }
        // 準耐力壁等: the 耐力壁 alone give half (the first item of 告示1100号 第三 only: the earthquake's)
        const double semi = row.is_object() ? numberOf(row, "semi_m").value_or(0) : 0, bearing = row.is_object() ? numberOf(row, "bearing_m").value_or(0) : 0;
        if (t.grade && semi > 0) {
          json item = {{"key", "semi_walls"}, {"name", "準耐力壁等"}, {"target", t.key}, {"floor", s.id}, {"direction", direction}, {"unit", "m"},
                       {"basis", "1-1(3)ホ①（告示1100号 第三 第1項第一号の後段。必要壁量は等級の倍率を乗じた数値）"}};
          std::string status = "not_evaluated", text = place + "：必要壁量が出ません";
          json readings = json::array();
          if (const auto needed = neededBy(0)) {
            item["needed"] = *needed / 2, item["existing"] = bearing;
            text = place + "：準耐力壁等を除いた耐力壁 " + fixed(bearing, 3) + " m、必要壁量の 1/2 ＝ " + fixed(*needed / 2, 3) + " m";
            if (given.value("semi_brittle_checked", false)) {
              status = "within";
              text += "。準耐力壁等に脆性的な破壊が生じない事を、人が確かめたと入力しています（1/2 の決まりの例外）";
            } else {
              const Judged judged = byEveryReading([&](unsigned r) -> std::optional<bool> {
                const auto n = neededBy(r);
                return n ? std::optional<bool>(bearing + 1e-10 >= *n / 2) : std::nullopt;
              });
              readings = judged.readings;
              if (judged.fits) status = *judged.fits ? "within" : "over";
              if (status == "over" && s.uncounted[k]) status = "not_evaluated", missing.push_back(place + "に、数えていない耐力壁があります");
            }
          }
          if (!missing.empty()) status = "not_evaluated";
          put(item, status, missing, readings, text);
        }
      }
  }

  // ② 耐力壁線の間隔: the same for every target
  const auto shapeMissing = [](const Storey& s) {
    return s.name + " の平面の形（inputs.floors の plan_rects。端から端の箱 × 床面積が合わないので、長方形と言えません）";
  };
  const auto lineMissing = [&](const Storey& s) {
    json missing = json::array();
    if (!s.complete) missing.push_back(s.name + " の耐力壁の入力完了の確かめ（walls_complete）");
    if (!s.box) missing.push_back(s.name + " の平面の範囲（壁量の入力の plan）");
    return missing;
  };
  const auto limitOf = [&](const Storey& s, int k, unsigned reading) {
    bool braced = s.braced[k];
    if (!(reading & kDuctile))
      for (const Storey& other : storeys) braced = braced || other.braced[k];
    return braced ? 8.0 : 12.0;
  };
  for (const Storey& s : storeys)
    for (int k = 0; k < 2; ++k) {
      const bool alongX = k == 0;
      const std::string direction = alongX ? "X" : "Y", place = s.name + " " + direction + " 方向";
      json item = {{"key", "wall_lines"}, {"name", "壁の配置（耐力壁線の間隔）"}, {"floor", s.id}, {"direction", direction}, {"unit", "m"}, {"basis", "1-1(3)ホ②（耐風等級 2 も 1-4(3)ホ②で同じ）"}};
      json missing = lineMissing(s), readings = json::array();
      std::string status = "not_evaluated", text = place + "：耐力壁線が決まりません";
      if (s.box) {
        const auto widest = [](const std::vector<Line>& lines) {
          double most = 0;
          for (std::size_t j = 0; j + 1 < lines.size(); ++j) most = std::max(most, (lines[j + 1].at - lines[j].at) / 1000);
          return most;
        };
        const auto lines = wallLines(s, alongX, 0);
        const double most = widest(lines);
        item["needed"] = limitOf(s, k, 0), item["existing"] = most, item["lines"] = json::array();
        for (const Line& l : lines)
          item["lines"].push_back({{"at_mm", l.at}, {"outer", l.outer}, {"effective_m", l.effective}, {"needed_m", l.needed}, {"enough", l.strong}});
        text = place + "：耐力壁線の間隔は最大 " + fixed(most, 3) + " m、限度 " + fixed(limitOf(s, k, 0), 0) + " m（線 " + std::to_string(lines.size()) + " 本）";
        const Judged judged = byEveryReading([&](unsigned r) -> std::optional<bool> { return widest(wallLines(s, alongX, r)) <= limitOf(s, k, r) + kEps; });
        readings = judged.readings;
        if (judged.fits) status = *judged.fits ? "within" : "over";
        if (status == "over") {
          if (s.uncounted[k]) missing.push_back(place + "に、数えていない耐力壁があります（数えれば線になるかもしれません）");
          if (s.rects.empty()) missing.push_back(shapeMissing(s));
          if (widest(wallLines(s, alongX, kSemi | kRecess, true)) <= limitOf(s, k, kDuctile) + kEps)
            missing.push_back("1 m 以内の耐力壁の寄せ方（寄せ方を変えると間隔が収まるかもしれません）");
        }
        if (!missing.empty()) status = "not_evaluated";
      }
      put(item, status, missing, readings, text);
    }

  // ③ 床倍率
  std::map<std::string, std::map<std::string, json>> jointNeeds;
  for (const Target& t : targets) {
    const double factor = t.grade ? *seismicGradeFactor(t.grade) : 0;
    for (std::size_t i = 0; i < storeys.size(); ++i)
      for (int k = 0; k < 2; ++k) {
        const Storey& s = storeys[i];
        const Storey* upper = i + 1 < storeys.size() ? &storeys[i + 1] : nullptr;
        const bool alongX = k == 0, single = storeys.size() == 1;
        const std::string direction = alongX ? "X" : "Y", place = s.name + " " + direction + " 方向";
        json item = {{"key", "floor_multiplier"}, {"name", "床倍率"}, {"target", t.key}, {"floor", s.id}, {"direction", direction},
                     {"basis", t.grade ? "1-1(3)ホ③（式1・式2・表）" : "1-4(3)ホ②（式1の読み替え）・1-1(3)ホ③（式2・表）"}};
        json missing = lineMissing(s), readings = json::array();
        if (upper) for (const json& m : lineMissing(*upper)) missing.push_back(m);
        if (t.grade) {
          for (const json& m : zMissing) missing.push_back(m);
          if (!lwOf(s, k, 0)) for (const json& m : lwMissing(s, k)) missing.push_back(m);
        } else
          for (const json& m : v0Missing) missing.push_back(m);
        if (!s.regionsGiven) missing.push_back(place + "の床組・屋根面の仕様（inputs.floors の diaphragms：③の表の行、吹抜け・階段室）");
        if (s.rects.empty() && s.box) missing.push_back(shapeMissing(s));
        for (const json& m : s.regionMissing) missing.push_back(m);
        std::string status = "not_evaluated", text = place + "：必要床倍率が出ません";
        if (s.box && (!upper || upper->box)) {
          const auto neededOf = [&](const Zone& zone, unsigned r) -> std::optional<double> {
            if (t.grade) {
              const auto lw = lwOf(s, k, r);
              if (!lw || !z) return std::nullopt;
              return zone.alpha * (*lw * *z * factor / 200) * zone.span;
            }
            const double length = (r & kWindLength) ? zone.longest : zone.shortest;
            if (!windValue || length <= 0) return std::nullopt;
            return zone.alpha * (*windValue * (storeys.size() == 2 && i == 0 ? 0.028 : 0.014)) * zone.span / length;
          };
          const auto zones = zonesOf(s, upper, alongX, 0, single);
          item["zones"] = json::array();
          int bad = 0, known = 0;
          for (const Zone& zone : zones) {
            const auto needed = neededOf(zone, 0);
            json one = {{"from_mm", zone.from}, {"to_mm", zone.to}, {"span_m", zone.span}, {"alpha", zone.alpha},
                        {"needed", needed ? json(*needed) : json()}, {"existing", zone.have ? json(*zone.have) : json()}};
            if (needed && zone.have) ++known, bad += *zone.have + kEps < *needed;
            if (zone.have && zone.span > 4) one["joint_needed"] = neededJointMultiplier(*zone.have, zone.span);
            item["zones"].push_back(one);
          }
          if (s.regionsGiven && !s.rects.empty() && std::any_of(zones.begin(), zones.end(), [](const Zone& zone) { return !zone.have; }))
            missing.push_back(place + "：diaphragms が、平面の全部を埋めていません");
          text = place + "：床組等 " + std::to_string(zones.size()) + " 区画" + (known ? "、必要床倍率に足りない所 " + std::to_string(bad) : "（比べられる所がありません）");
          if (missing.empty()) {
            const Judged judged = byEveryReading([&](unsigned r) -> std::optional<bool> {
              for (const Zone& zone : zonesOf(s, upper, alongX, r, single)) {
                const auto needed = neededOf(zone, r);
                if (!needed || !zone.have) return std::nullopt;
                if (*zone.have + kEps < *needed) return false;
              }
              return true;
            });
            readings = judged.readings;
            if (judged.fits) status = *judged.fits ? "within" : "over";
            if (status == "over") {
              const bool open = s.uncounted[k] || (upper && upper->uncounted[k]);
              if (open) missing.push_back(place + "に、数えていない耐力壁があります（数えれば線と α が変わるかもしれません）");
              if (wallLines(s, alongX, kSemi | kRecess, true).size() > wallLines(s, alongX, kSemi | kRecess).size())
                missing.push_back("1 m 以内の耐力壁の寄せ方（寄せ方を変えると区画が狭くなるかもしれません）");
              if (!missing.empty()) status = "not_evaluated";
            }
          }
        }
        put(item, status, missing, readings, text);
      }
  }

  // ④ 接合部
  {
    json item = {{"key", "girt_joints"}, {"name", "接合部（胴差の仕口）"}, {"basis", "1-1(3)ホ④a"}};
    json missing = json::array();
    if (storeys.size() == 2) {
      std::string status = "not_evaluated", text = "胴差と通し柱・胴差どうしの仕口の方法は、モデルに④a の区分では入っていません";
      if (in.contains("girt_joints")) {
        onlyKeys(in.at("girt_joints"), {"checked", "basis"}, "inputs.girt_joints");
        need(in.at("girt_joints").contains("checked") && in.at("girt_joints").at("checked").is_boolean() && !textOf(in.at("girt_joints"), "basis").empty(),
             "girt_joints は {checked: true | false, basis: 何で確かめたか} です");
        if (in.at("girt_joints").at("checked").get<bool>())
          status = "within", text = "入力した人の確かめ：" + textOf(in.at("girt_joints"), "basis") + "（アプリは仕口を照らしていません）";
      }
      if (status != "within") missing.push_back("胴差の仕口が④a(i)〜(iii) か同等の引張耐力である事の確かめ（inputs.girt_joints）");
      put(item, status, missing, json::array(), text);
    }
  }
  {
    json item = {{"key", "edge_joints"}, {"name", "接合部（外周の継手・仕口）"}, {"basis", "1-1(3)ホ④b（T ＝ 0.185·ΔQE·l、0.7 を下回れば 0.7）"}, {"joints", json::array()}};
    json missing = json::array();
    int over = 0, open = 0;
    json readings = json::array();
    const json joints = in.value("joints", json::array());
    need(joints.is_array(), "inputs.joints は [{name, floor, direction, at_mm, place, row}] です");
    for (const json& j : joints) {
      onlyKeys(j, {"name", "floor", "direction", "at_mm", "place", "row"}, "inputs.joints");
      const std::string name = textOf(j, "name"), where = textOf(j, "place"), direction = textOf(j, "direction");
      need(!name.empty(), "inputs.joints には name（場所の名前）が要ります");
      const auto have = jointMultiplier(textOf(j, "row"));
      need(have.has_value(), name + "：row は④b の表の行（\"1\"〜\"11\"）です");
      need(where == "i" || where == "ii" || where == "iii" || where == "other", name + "：place は i（2 階の外壁と接する 1 階の屋根の両端）・ii（入り隅）・iii（中間の胴差・軒桁）・other です");
      json one = {{"name", name}, {"place", where}, {"existing", *have}};
      std::string status;
      if (where == "other") {
        one["needed"] = 0.7;
        status = *have + kEps >= 0.7 ? "within" : "over";
      } else {
        const Storey* s = storeyById(textOf(j, "floor"));
        need(s != nullptr && (direction == "X" || direction == "Y") && numberOf(j, "at_mm"), name + "：floor・direction・at_mm（接する床組等の中の位置。耐力壁線に直交する方向の mm）が要ります");
        const bool alongX = direction == "X";
        const double at = *numberOf(j, "at_mm");
        const std::size_t i = static_cast<std::size_t>(s - storeys.data());
        const Storey* upper = i + 1 < storeys.size() ? &storeys[i + 1] : nullptr;
        const auto neededBy = [&](unsigned r) -> std::optional<double> {
          if (!s->box || (upper && !upper->box)) return std::nullopt;
          for (const Zone& zone : zonesOf(*s, upper, alongX, r, storeys.size() == 1)) {
            if (at < zone.from - 0.5 || at > zone.to + 0.5) continue;
            if (where == "iii" && zone.span <= 4 + kEps) return 0.7;
            if (!zone.have) return std::nullopt;
            return neededJointMultiplier(*zone.have, zone.span);
          }
          return std::nullopt;
        };
        if (const auto needed = neededBy(0)) one["needed"] = *needed;
        const json lines = lineMissing(*s);
        const Judged judged = byEveryReading([&](unsigned r) -> std::optional<bool> {
          const auto needed = neededBy(r);
          return needed ? std::optional<bool>(*have + kEps >= *needed) : std::nullopt;
        });
        status = !judged.fits || !lines.empty() || !s->regionMissing.empty() ? "not_evaluated" : *judged.fits ? "within" : "over";
        if (status == "over" && s->uncounted[alongX ? 0 : 1]) status = "not_evaluated";
        for (const json& m : lines) missing.push_back(m);
        for (const json& m : s->regionMissing) missing.push_back(m);
        for (const json& r : judged.readings)
          if (std::none_of(readings.begin(), readings.end(), [&](const json& had) { return had.at("key") == r.at("key"); })) readings.push_back(r);
        if (status == "not_evaluated" && !one.contains("needed")) missing.push_back(name + "：接する床組等の存在床倍率（inputs.floors の diaphragms）");
      }
      over += status == "over", open += status == "not_evaluated";
      one["status"] = status, one["answer"] = answerWord(status);
      item["joints"].push_back(one);
    }
    if (!in.value("joints_complete", false)) missing.push_back("外周の継手・仕口を全部入れた事の確かめ（inputs.joints と joints_complete）");
    else if (joints.empty()) missing.push_back("外周の継手・仕口（inputs.joints）");
    const std::string status = over ? "over" : open || !missing.empty() ? "not_evaluated" : "within";
    put(item, status, missing, readings,
        "入れた継手・仕口 " + std::to_string(joints.size()) + " か所：超える " + std::to_string(over) + "・未評価 " + std::to_string(open) + "。0.7 以上は、外周の全部の継手・仕口に要ります");
  }

  // ⑤ ⑥: the text gives no figure to hold these against
  put({{"key", "foundation"}, {"name", "基礎"}, {"basis", "1-1(3)ホ⑤"}}, "not_evaluated",
      json::array({"地震・風で上部構造から来る引張力に対する基礎の耐力の確かめ（本文に計算の方法と値がありません。スパン表か構造計算の結果が要ります）"}), json::array(),
      "本文は「基礎の耐力が十分であるように部材の種別、寸法、量及び間隔が設定されていること」だけです。今の基礎の確かめ（check_foundation・ground_stress）は等級の確かめではありません");
  put({{"key", "horizontal_members"}, {"name", "横架材・小屋組・床組"}, {"basis", "1-1(3)ホ⑤"}}, "not_evaluated",
      json::array({"常時・積雪時の力が伝わる事の、等級の申請としての確かめ（本文に計算の方法と値がありません。スパン表か構造計算の結果が要ります）"}), json::array(),
      "今の横架材の照合（check_beams）は等級の確かめではありません。答えを写していません");
  put({{"key", "building_code"}, {"name", "令第3章第1節〜第3節（令第39条を除く）"}, {"basis", "1-1(3)ホ⑥"}}, "not_evaluated",
      json::array({"四分割法・柱の小径・柱頭柱脚・筋かいなどの建築基準法の照合（check_wall_quantity・column_n_values・column_table・permit_checks で見ます）"}), json::array(),
      "等級の倍率を掛けない、建築基準法の照合です。ここでは重ねて計算しません");

  // ---- the whole ----
  json summary = json::array();
  for (const Target& t : targets) {
    json over = json::array(), missing = json::array();
    int within = 0, open = 0;
    for (const json& item : items) {
      if (item.contains("target") && item.at("target") != t.key) continue;
      const std::string status = item.at("status");
      within += status == "within", open += status == "not_evaluated";
      if (status == "over") over.push_back(item.at("name").get<std::string>() + "：" + item.at("text").get<std::string>());
      if (status == "not_evaluated") for (const json& m : item.at("missing")) addOnce(missing, m.get<std::string>());
    }
    const std::string status = !over.empty() ? "over" : open ? "not_evaluated" : "within";
    summary.push_back({{"key", t.key}, {"name", t.name}, {"status", status}, {"answer", answerWord(status)}, {"over", over}, {"missing", missing},
                       {"counts", {{"within", within}, {"over", over.size()}, {"not_evaluated", open}}}});
  }
  json readings = json::array();
  for (const ReadingWords& w : readingWords()) readings.push_back({{"key", w.key}, {"question", w.question}, {"recommended", w.recommended}, {"other", w.other}});
  return json{{"title", "耐震等級・耐風等級の参考の確かめ（壁量等による方法）"},
              {"notice", kNotice},
              {"basis", kBasis},
              {"targets", summary},
              {"items", items},
              {"inputs_used", noted},
              {"model_has", model},
              {"reading_rule", "読み方が分かれる所は決めていません。どの読み方でも収まる時だけ「範囲内」、どの読み方でも収まらない時だけ「超える」、割れたら「未評価」です"},
              {"reading_questions", readings},
              {"screen", "画面の入口はまだありません（命令だけ）"}}
      .dump();
}

Result<std::string> seismicGradeReport(const doc::Document& document, const std::string& options) {
  try {
    return reportMade(document, json::parse(options));
  } catch (const std::exception& e) {
    return Result<std::string>::failure(e.what());
  }
}

}  // namespace sbr::construction
