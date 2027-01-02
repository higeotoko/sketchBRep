// Lane wallasd1 (docs/lanes/structurecalc.md): see WallLineCheck.h.
#include "sbr/doc/WallLineCheck.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <Bnd_Box.hxx>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>

#include "sbr/ConstructionWall.h"
#include "sbr/FrameBraces.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
constexpr double kBasePerMetre = 1.96;    // kN/m for 倍率 1 (国住指第1335号 別表1: 1960 N/m)
constexpr double kTorsionLimit = 0.15;    // 告示1899号 第三号
constexpr double kEccentricLimit = 0.3;   // 告示1899号 第三号 ロ・告示1100号 第四 ただし書き
constexpr double kOnPost = 60.0;          // mm: a wall's end this near a support stands on it
constexpr double kBeamLine = 100.0;       // mm: a beam this near the wall's line is under it
// Lane structaudit1: 倍率 x length holds only for a wall wide enough for its height: 木造計画・設計基準の資料（国土交通省 大臣官房官庁営繕部、
// 令和7年改定）4.6.4(1) p.79 https://www.mlit.go.jp/common/001884796.pdf (read 2026-12-24). A 筋かい's height / width is left to the
// reduction of 告示1100号 別表第一 (over 3.2 m: 3.5 Ld / Ho), which the wall calculation has taken.
constexpr double kBraceWidth = 900.0;     // mm
constexpr double kBoardWidth = 600.0;     // mm
constexpr double kBoardSlender = 5.0;     // height / width
constexpr double kPostAt = 120.0;         // mm: a column this near a wall's end is its column (lane structaudit2)
constexpr double kLeastHeight = 1000.0;   // mm: less is a height in another unit, not a storey's
constexpr double kMostE = 210000.0;       // N/mm2: more than steel's is a value in another unit

void need(bool ok, const std::string& message) {
  if (!ok) throw std::runtime_error("鉛直構面の入力：" + message);
}
void onlyKeys(const json& j, const std::string& where, const std::set<std::string>& allowed) {
  need(j.is_object(), where + " は object です");
  for (const auto& [key, unused] : j.items()) {
    (void)unused;
    need(allowed.count(key) > 0, where + "：知らない項目 " + key);
  }
}
bool given(const json& j, const char* key) { return j.is_object() && j.contains(key) && !j.at(key).is_null(); }
double positive(const json& j, const char* key, const std::string& where, bool zero = false) {
  need(given(j, key) && j.at(key).is_number(), where + "：" + key + " は数です");
  const double v = j.at(key).get<double>();
  need(std::isfinite(v) && (zero ? v >= 0 : v > 0) && v < 1e15, where + "：" + key + (zero ? " は 0 以上の数です" : " は正の数です"));
  return v;
}
void anyNumber(const json& j, const char* key, const std::string& where) {
  need(given(j, key) && j.at(key).is_number() && std::isfinite(j.at(key).get<double>()), where + "：" + key + " は数です");
}
void sourced(const json& j, const char* key, const std::string& where) {
  need(given(j, key) && j.at(key).is_string() && !j.at(key).get<std::string>().empty(), where + "：出典（" + key + "）が要ります");
}
void checkBeamSection(const json& j, const std::string& where) {
  for (const char* k : {"width_mm", "depth_mm", "e_n_mm2"}) positive(j, k, where);
  need(j.at("e_n_mm2").get<double>() <= kMostE, where + "：e_n_mm2 はヤング係数（N/mm²）です。値が大きすぎます（単位を確かめます）");
}
void checkInputs(const json& in) {
  onlyKeys(in, "全体", {"drift", "braces", "brace_length", "beam_section", "storeys", "walls", "beams", "upper_on_posts", "wind_torsion"});
  if (given(in, "drift")) {
    const json& d = in.at("drift");
    onlyKeys(d, "drift", {"board_brace", "lath_mud", "source"});
    need(given(d, "board_brace") || given(d, "lath_mud"), "drift には board_brace か lath_mud（変形角 1/n の n）を入れます");
    for (const char* k : {"board_brace", "lath_mud"})
      if (given(d, k)) need(positive(d, k, "drift") >= 30, std::string("drift.") + k + " は変形角 1/n の n です（30 以上）");
    sourced(d, "source", "drift");
  }
  if (given(in, "braces")) {
    need(in.at("braces").is_object(), "braces は {壁の仕様: {compression, tension, source}} です");
    for (const auto& [spec, b] : in.at("braces").items()) {
      onlyKeys(b, "braces." + spec, {"compression", "tension", "source"});
      positive(b, "compression", "braces." + spec);
      positive(b, "tension", "braces." + spec);
      need(b.at("compression").get<double>() <= 7 && b.at("tension").get<double>() <= 7, "braces." + spec + "：倍率は 7 以下です（告示1100号 第二）");
      sourced(b, "source", "braces." + spec);
    }
  }
  if (given(in, "brace_length")) {
    const json& b = in.at("brace_length");
    onlyKeys(b, "brace_length", {"standard_mm", "compression_exponent", "tension_exponent", "source"});
    positive(b, "standard_mm", "brace_length");
    positive(b, "compression_exponent", "brace_length", true);
    positive(b, "tension_exponent", "brace_length", true);
    sourced(b, "source", "brace_length");
  }
  if (given(in, "beam_section")) {
    const json& b = in.at("beam_section");
    onlyKeys(b, "beam_section", {"factor", "source"});
    need(positive(b, "factor", "beam_section") <= 1, "beam_section.factor は 1 以下です（欠き込みの後に残る断面二次モーメントの割合）");
    sourced(b, "source", "beam_section");
  }
  if (given(in, "storeys")) {
    need(in.at("storeys").is_object(), "storeys は {階の記号: {...}} です");
    for (const auto& [floor, s] : in.at("storeys").items()) {
      const std::string where = "storeys." + floor;
      onlyKeys(s, where, {"height_mm", "center", "qe_kn", "qe_source", "qwx_kn", "qwy_kn", "qw_source"});
      if (given(s, "height_mm")) positive(s, "height_mm", where);
      if (given(s, "qe_kn")) positive(s, "qe_kn", where, true), sourced(s, "qe_source", where);
      for (const char* k : {"qwx_kn", "qwy_kn"})
        if (given(s, k)) positive(s, k, where, true), sourced(s, "qw_source", where);
      if (given(s, "center")) {
        const json& c = s.at("center");
        onlyKeys(c, where + ".center", {"x_mm", "y_mm", "columns", "plan", "source"});
        const int ways = (given(c, "x_mm") || given(c, "y_mm") ? 1 : 0) + (given(c, "columns") ? 1 : 0) + (c.value("plan", false) ? 1 : 0);
        need(ways == 1, where + ".center は x_mm・y_mm、columns、plan:true のどれか 1 つです");
        if (given(c, "columns")) {
          need(c.at("columns").is_array() && !c.at("columns").empty(), where + ".center.columns は [{x_mm, y_mm, kn}] です");
          double sum = 0;
          for (const auto& p : c.at("columns")) {
            onlyKeys(p, where + ".center.columns", {"x_mm", "y_mm", "kn"});
            anyNumber(p, "x_mm", where), anyNumber(p, "y_mm", where);
            sum += positive(p, "kn", where, true);
          }
          need(sum > 0, where + ".center.columns：軸力の合計が 0 です");
          sourced(c, "source", where + ".center");
        } else if (!c.value("plan", false)) {
          anyNumber(c, "x_mm", where), anyNumber(c, "y_mm", where);
          sourced(c, "source", where + ".center");
        }
      }
    }
  }
  if (given(in, "walls")) {
    need(in.at("walls").is_object(), "walls は {壁の id: {lean, drift_class}} です");
    for (const auto& [id, w] : in.at("walls").items()) {
      onlyKeys(w, "walls." + id, {"lean", "drift_class"});
      if (given(w, "lean")) need(w.at("lean") == "plus" || w.at("lean") == "minus", "walls." + id + ".lean は plus（＋の向きへ上がる筋かい）か minus です");
      if (given(w, "drift_class")) need(w.at("drift_class") == "board_brace" || w.at("drift_class") == "lath_mud", "walls." + id + ".drift_class は board_brace か lath_mud です");
    }
  }
  if (given(in, "beams")) {
    need(in.at("beams").is_array() && in.at("beams").size() <= 500, "beams は 500 本までの配列です");
    for (const auto& b : in.at("beams")) {
      onlyKeys(b, "beams", {"floor", "direction", "line_mm", "from_mm", "to_mm", "width_mm", "depth_mm", "e_n_mm2", "source", "start", "end"});
      need(given(b, "floor") && b.at("floor").is_string(), "beams の floor は、壁のある階の記号です");
      need(given(b, "direction") && (b.at("direction") == "X" || b.at("direction") == "Y"), "beams の direction は X か Y です");
      for (const char* k : {"line_mm", "from_mm", "to_mm"}) anyNumber(b, k, "beams");
      need(b.at("to_mm").get<double>() - b.at("from_mm").get<double>() > 1, "beams の to_mm は from_mm より大きい数です");
      checkBeamSection(b, "beams");
      sourced(b, "source", "beams");
      for (const char* side : {"start", "end"})
        if (given(b, side)) {
          const json& e = b.at(side);
          onlyKeys(e, std::string("beams.") + side, {"a_mm", "b_mm", "cantilever", "width_mm", "depth_mm", "e_n_mm2"});
          positive(e, "a_mm", "beams"), positive(e, "b_mm", "beams");
          if (given(e, "cantilever")) need(e.at("cantilever").is_boolean(), "beams の cantilever は true / false です");
          checkBeamSection(e, std::string("beams.") + side);
        }
    }
  }
  if (given(in, "upper_on_posts")) {
    const json& u = in.at("upper_on_posts");
    onlyKeys(u, "upper_on_posts", {"checked", "basis"});
    need(given(u, "checked") && u.at("checked").is_boolean(), "upper_on_posts.checked は true / false です");
    if (u.at("checked").get<bool>()) sourced(u, "basis", "upper_on_posts");
  }
  if (given(in, "wind_torsion")) need(in.at("wind_torsion").is_boolean(), "wind_torsion は true / false です");
}
}  // namespace

Result<std::string> wallLineInputsText(const std::string& text) {
  using R = Result<std::string>;
  const json in = json::parse(text, nullptr, false);
  if (!in.is_object()) return R::failure("鉛直構面の入力：object が要ります");
  try {
    checkInputs(in);
  } catch (const std::exception& e) {
    return R::failure(e.what());
  }
  return in.dump();
}

// ---- the mechanics ------------------------------------------------------------------------------------------------------

double endGive(const BeamEndHold& h) {
  if (!h.onBeam) return 0.0;
  if (h.ei <= 0 || h.a <= 0 || h.b <= 0) return h.rest;
  return h.rest + (h.cantilever ? h.a * h.a * (h.a + h.b) / (3 * h.ei) : h.a * h.a * h.b * h.b / (3 * h.ei * (h.a + h.b)));
}
double restOf(const BeamEndHold& h, double giveNear, double giveFar) {
  if (h.b <= 0) return giveNear;
  // the reactions of the load of 1, and the place goes by each support's part of its own sinking: the same share again
  const double all = h.cantilever ? h.b : h.a + h.b;
  const double atNear = h.cantilever ? (h.a + h.b) / all : h.b / all, atFar = h.cantilever ? -h.a / all : h.a / all;
  return atNear * atNear * giveNear + atFar * atFar * giveFar;
}
std::vector<double> beamIncreases(const BeamUnderWalls& beam, const std::vector<WallOnBeam>& walls) {
  const double l = beam.to - beam.from;
  std::vector<double> out(walls.size(), 0.0);
  if (l <= 0 || beam.ei <= 0) return out;
  struct Part {
    double a, b, pair;  // the wall's part on the span (from the start), and the force at each of its ends (N per mm of drift)
  };
  std::vector<Part> parts;
  double moment = 0;  // Σ pair x its arm: what the two supports take as a pair of reactions
  for (const auto& w : walls) {
    Part p{std::clamp(w.from - beam.from, 0.0, l), std::clamp(w.to - beam.from, 0.0, l), 0.0};
    if (w.to - w.from > 0 && p.b - p.a > 1) p.pair = w.k * w.height / (w.to - w.from);
    moment += p.pair * (p.b - p.a);
    parts.push_back(p);
  }
  // Downward deflection at x of a simple beam by a load of 1 at s.
  const auto bend = [&](double x, double s) {
    if (x > s) std::swap(x, s);
    const double b = l - s;
    return b * x * (l * l - b * b - x * x) / (6 * l * beam.ei);
  };
  // A push to + goes down at a wall's + end and up at its other end.
  const auto down = [&](double x) {
    double y = 0;
    for (const auto& p : parts) y += p.pair * (bend(x, p.b) - bend(x, p.a));
    return y;
  };
  const double reaction = moment / l;  // down at the + end, up at the other
  const double settle = reaction * (endGive(beam.start) + endGive(beam.end)) / l;
  for (std::size_t i = 0; i < walls.size(); ++i) {
    const Part& p = parts[i];
    if (p.b - p.a <= 1) continue;
    const double turn = (down(p.b) - down(p.a)) / (p.b - p.a) + settle;
    out[i] = std::max(0.0, turn * walls[i].height);
  }
  return out;
}

std::vector<WallEndSinks> beamEndSinks(const BeamUnderWalls& beam, const std::vector<WallOnBeam>& walls) {
  const double l = beam.to - beam.from;
  std::vector<WallEndSinks> out(walls.size());
  if (l <= 0 || beam.ei <= 0) return out;
  const auto on = [&](double x) { return x > beam.from - 1 && x < beam.to + 1; };
  std::vector<std::pair<double, double>> loads;  // the place from the span's start, the force down
  double atStart = 0, atEnd = 0;                 // the supports' reactions
  for (const auto& w : walls) {
    if (w.to - w.from <= 1) continue;
    const double pair = w.k * w.height / (w.to - w.from);
    for (const auto& [x, force] : {std::pair{w.from, -pair}, {w.to, pair}})
      if (on(x)) {
        const double s = std::clamp(x - beam.from, 0.0, l);
        loads.emplace_back(s, force), atStart += force * (1 - s / l), atEnd += force * s / l;
      }
  }
  const double giveStart = atStart * endGive(beam.start), giveEnd = atEnd * endGive(beam.end);
  const auto down = [&](double at) {
    const double x = std::clamp(at - beam.from, 0.0, l);
    double y = giveStart * (1 - x / l) + giveEnd * x / l;
    for (const auto& [s, force] : loads) {
      const double near = std::min(x, s), b = l - std::max(x, s);
      y += force * b * near * (l * l - b * b - near * near) / (6 * l * beam.ei);
    }
    return y;
  };
  for (std::size_t i = 0; i < walls.size(); ++i) {
    if (on(walls[i].from)) out[i].from = down(walls[i].from);
    if (on(walls[i].to)) out[i].to = down(walls[i].to);
  }
  return out;
}

Torsion torsionOf(const std::vector<LineStiffness>& xLines, const std::vector<LineStiffness>& yLines, double gravityX, double gravityY) {
  Torsion t;
  double momentX = 0, momentY = 0;
  for (const auto& l : xLines) t.sumX += l.d, momentX += l.d * l.at;
  for (const auto& l : yLines) t.sumY += l.d, momentY += l.d * l.at;
  if (t.sumX <= 0 || t.sumY <= 0) return t;
  t.rigidY = momentX / t.sumX;
  t.rigidX = momentY / t.sumY;
  for (const auto& l : xLines) t.kt += l.d * (l.at - t.rigidY) * (l.at - t.rigidY);
  for (const auto& l : yLines) t.kt += l.d * (l.at - t.rigidX) * (l.at - t.rigidX);
  t.ex = std::abs(gravityX - t.rigidX);
  t.ey = std::abs(gravityY - t.rigidY);
  if (t.kt <= 1e-9) return t;  // one line each way: nothing holds the twist
  t.known = true;
  t.radiusX = std::sqrt(t.kt / t.sumX);
  t.radiusY = std::sqrt(t.kt / t.sumY);
  t.ratioX = t.ey / t.radiusX;
  t.ratioY = t.ex / t.radiusY;
  // The distance is + on the 重心's side of the 剛心.
  for (const auto& l : xLines) t.alphaX.push_back(1 + t.sumX * (gravityY - t.rigidY) * (l.at - t.rigidY) / t.kt);
  for (const auto& l : yLines) t.alphaY.push_back(1 + t.sumY * (gravityX - t.rigidX) * (l.at - t.rigidX) / t.kt);
  return t;
}

// ---- the document -------------------------------------------------------------------------------------------------------

namespace {
struct Missing {
  std::vector<std::string> list;
  void add(const std::string& text) {
    if (std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
  }
};
// One wall of the wall calculation: its strength and stiffness when pushed to + [0] and to - [1].
struct CheckedWall {
  std::string id, floor, direction, spec;
  bool semi = false, known = false, directional = false;
  double line = 0, from = 0, to = 0;  // mm
  double height = 0;                  // mm
  double braceMm = 0, lengthFactor[2] = {1, 1};
  double ratio[2] = {0, 0};           // the 倍率 used
  double pa[2] = {0, 0}, k[2] = {0, 0};  // kN, kN/m, before Ck
  double kFull[2] = {0, 0};              // kN/m: k without the cap of 7 on the 倍率 (実態上の倍率), for the 偏心率
  double brace[2] = {0, 0};              // kN: the 筋かい's part of pa
  double paFull[2] = {0, 0}, braceFull[2] = {0, 0};  // kN: the two without the cap, for what the wall puts on its joints
  double ck = 1;
  bool ckKnown = true;
  std::vector<std::string> reasons;
  double qa(int s) const { return pa[s] * ck; }
  double d(int s) const { return k[s] * ck; }
  double dFull(int s) const { return kFull[s] * ck; }
};
struct Line {
  double at = 0;  // mm
  std::vector<const CheckedWall*> walls;
  double qa[2] = {0, 0}, d[2] = {0, 0}, dFull[2] = {0, 0};
  double dStiff[2] = {0, 0};  // without Ck
};
bool softSpec(const std::string& id, const json& entry) {  // 木ずり・土塗壁・落とし込み板・格子壁
  const std::string name = entry.value("name", std::string()) + id;
  for (const char* word : {"木ずり", "土塗", "土壁", "落とし込み", "落し込み", "格子", "mud_wall"})
    if (name.find(word) != std::string::npos) return true;
  return false;
}
double momentOfInertia(double b, double d) { return b * d * d * d / 12; }
}  // namespace

FramePosts framePosts(const Document& document) {
  FramePosts out;
  for (const auto& o : document.objects()) {
    const auto kind = o.attributes.find("kind"), material = o.attributes.find("material_class");
    if (kind == o.attributes.end() || material == o.attributes.end() || material->second != "timber" || o.isContainer() || o.shape.IsNull()) continue;
    const bool post = kind->second == "column" || kind->second == "through_column";
    const bool beam = kind->second.find("beam") != std::string::npos || kind->second == "girder", sill = kind->second == "sill";
    if (!post && !beam && !sill) continue;
    const Bnd_Box box = construction::lineBounds(document, o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    if (post) out.posts.push_back({(x0 + x1) / 2, (y0 + y1) / 2, z0, z1});
    else if (z1 - z0 < 600) {  // (a sloped one's box is taller)
      const bool alongX = x1 - x0 > y1 - y0;
      (sill ? out.sills : out.beams).push_back({alongX, alongX ? (y0 + y1) / 2 : (x0 + x1) / 2, alongX ? x0 : y0, alongX ? x1 : y1, z0, z1});
    }
  }
  return out;
}

std::optional<double> wallPostLength(const FramePosts& frame, double low, std::optional<double> next, bool alongX, double line, double from, double to) {
  std::optional<double> least;
  for (const double end : {from, to}) {
    double own = 0;
    bool through = false;
    for (const auto& p : frame.posts) {
      if (std::abs((alongX ? p.x : p.y) - end) > kPostAt || std::abs((alongX ? p.y : p.x) - line) > kPostAt) continue;
      if (p.low > low + 1000 || p.high < low + 500) continue;  // another storey's
      if (p.low < low - 1000 || (next && p.high > *next + 300)) {
        through = true;
        continue;
      }
      double head = p.high;
      for (const auto& b : frame.beams)
        if (b.alongX == alongX && std::abs(b.line - line) <= kPostAt && b.from <= from + 200 && b.to >= to - 200 && b.bottom > (p.low + p.high) / 2) head = std::min(head, b.bottom);
      own = std::max(own, head - p.low);
    }
    if (own > 0) least = std::min(least.value_or(own), own);
    else if (!through) return std::nullopt;
  }
  return least;
}

std::optional<double> wallBeamHeight(const FramePosts& frame, double low, std::optional<double> next, bool alongX, double line, double from, double to) {
  std::optional<double> most;
  for (const double end : {from, to}) {
    std::optional<double> foot, head, headFoot;
    // the beam along the wall; where the line has none, the one across it on the end's column
    const auto here = [&](const FramePosts::Beam& b, bool across) {
      const double off = across ? end : line, on = across ? line : end;
      return (b.alongX == alongX) != across && std::abs(b.line - off) <= kPostAt && on >= b.from - kPostAt && on <= b.to + kPostAt;
    };
    for (const bool across : {false, true})
      if (!foot)
        for (const auto* list : {&frame.sills, &frame.beams})
          for (const auto& b : *list)
            if (here(b, across) && b.top > low - 600 && b.top < low + 300 && (!foot || b.top > *foot)) foot = b.top;
    for (const bool across : {false, true}) {
      if (head) break;
      for (const auto& b : frame.beams)
        if (here(b, across) && b.bottom > low + 1500 && (!next || b.top < *next + 300) && (!headFoot || b.bottom < *headFoot)) headFoot = b.bottom, head = b.top;
    }
    if (!foot || !head) return std::nullopt;
    most = std::max(most.value_or(0), *head - *foot);
  }
  return std::round(*most);
}

std::vector<WallHeight> wallHeightsOf(const Document& document, const std::string& inputs) {
  std::vector<WallHeight> out;
  const auto made = construction::checkWallQuantity(document, inputs.empty() ? "{}" : json{{"inputs", json::parse(inputs)}}.dump());
  if (!made) return out;
  const json calc = json::parse(construction::normalizeWallInputs(inputs.empty() ? document.settings().wallCalculation : inputs)), report = json::parse(*made);
  const json& floors = calc.at("floors");
  std::map<std::string, json> given;
  for (const auto& w : calc.at("walls")) given[w.at("id").get<std::string>()] = w.value("height_mm", json());
  const auto levelOf = [&](std::size_t i) {
    std::optional<double> z;
    if (i < floors.size())
      for (const auto& l : document.settings().levels)
        if (levelNameOfFloor(l.name, floors[i].at("id").get<std::string>()) && (!z || l.elevation < *z)) z = l.elevation;
    return z;
  };
  const FramePosts frame = framePosts(document);
  for (const auto& r : report.at("walls")) {
    if (!r.contains("start") || !r.contains("end")) continue;
    std::size_t i = 0;
    while (i < floors.size() && floors[i].at("id") != r.at("floor")) ++i;
    const auto low = levelOf(i);
    if (!low) continue;
    const bool alongX = r.at("direction") == "X";
    const int along = alongX ? 0 : 1;
    const double a = r.at("start")[along], b = r.at("end")[along];
    const auto model = wallBeamHeight(frame, *low, levelOf(i + 1), alongX, r.at("start")[1 - along], std::min(a, b), std::max(a, b));
    if (!model) continue;
    WallHeight w{r.at("id"), r.at("floor"), std::nullopt, *model};
    if (const json& v = given[w.id]; v.is_number() && v.get<double>() > 0) w.given = v.get<double>();
    out.push_back(std::move(w));
  }
  return out;
}

std::string wallLineChecks(const Document& document, const std::vector<StoreyForce>& worked) {
  json out = {{"status", "not_evaluated"}, {"storeys", json::array()}, {"walls", json::array()}, {"beams", json::array()}};
  Missing missing;
  json in = json::parse(document.settings().wallLineInputs, nullptr, false);
  if (!in.is_object()) in = json::object();
  out["inputs"] = in;
  json assumptions = json::array({
      "壁は壁量計算の指定（耐力壁・準耐力壁等）から拾い、倍率は壁量計算と同じ値（告示1100号、有効数字の端数も同じ）を使いました",
      "許容せん断耐力 Pa ＝ 倍率 × 1.96 kN/m × 長さ、剛性 K ＝ Pa × n ÷ 横架材の上端の間の高さ（1/n は入力の変形角）",
      "同じ線の上の壁を 1 つの通りとして足しました（10 mm 以上ずれた線は別の通り）。通りの力は剛性の割合で分けています（床が十分に硬い時の分け方。床・屋根の硬さは見ていません）",
      "梁の上の壁の低減 Ck は、梁を両端で支えた単純梁と見て、壁の両端が梁を押し引きする力の曲げで傾く分（材料力学）。剛性と耐力の両方に掛けました（耐力にも掛けるのは安全側の選び方）",
      "ねじれ補正係数 α は 1 より小さい時は 1 とし、偏心率 0.15 以下でも掛けています（安全側の選び方。告示1899号 第三号が求めるのは 0.15 を超える時）",
      in.value("wind_torsion", false) ? "風圧力にも、地震力と同じ α を掛けました（入力の選択）"
                                      : "風圧力には α を掛けていません（建物の形が片寄る時は、掛ける事を選べます）",
      "柱頭・柱脚の接合、床・屋根の水平構面、基礎、壁の周りの柱・梁の応力は見ていません",
      "層間変形角（令第82条の2。告示1899号 第二号では、標準せん断力係数 0.3 以上の地震力で許容応力度の計算をした時は不要）は見ていません。検定比が 1 以下でも、層間変形角が合うとは限りません",
  });
  out["basis"] = json::array({
      "壁の許容せん断耐力（1960 N/m）・ねじれ補正係数の式：国住指第1335号（平成19年6月20日、改正 国住指第1856号 平成19年8月10日）別表1 木造 "
      "https://www.mlit.go.jp/jutakukentiku/build/kensetu.files/18kaisei/jogen08.pdf（2026-12-24 に読んだ）",
      "偏心率 Re＝e／re：建築基準法施行令 第82条の6 第二号ロ https://laws.e-gov.go.jp/law/325CO0000000338（2026-12-24 に読んだ）",
      "偏心率の扱い（0.15 以下。0.3 以下ならねじれを見込んだ計算で可）：昭和62年建設省告示第1899号 第三号 "
      "https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006636.pdf（2026-12-24 に読んだ）",
      "壁倍率：昭和56年建設省告示第1100号（壁量計算の表の版のとおり）",
  });
  out["notice"] = "参考値です（構造計算書ではありません。建築基準法への適合・建物の安全の判定ではありません）。鉛直構面（壁の通り）だけの検討です。"
                  "法令の値は上の根拠を読んだ日の物で、最新の基準を確かめて使います。";
  const auto finish = [&] {
    out["missing"] = missing.list;
    out["assumptions"] = assumptions;
    return out.dump();
  };

  const auto made = construction::checkWallQuantity(document, "{}");
  if (!made) {
    missing.add("壁量計算が読めません：" + made.error());
    return finish();
  }
  const json report = json::parse(*made);
  json calc = json::parse(construction::normalizeWallInputs(document.settings().wallCalculation));
  const json& floors = calc.at("floors");
  if (floors.empty() || calc.at("walls").empty()) {
    missing.add("壁量計算に階と耐力壁の指定がありません（建築 › 木造の壁量 で入れます。AI では set_wall_calculation）");
    return finish();
  }
  std::map<std::string, json> wallInput;
  for (const auto& w : calc.at("walls")) wallInput[w.at("id").get<std::string>()] = w;
  const json table = calc.value("table_snapshot", json());
  const json entries = table.is_object() ? table.value("entries", json::object()) : json::object();
  const json storeysIn = in.value("storeys", json::object());
  const auto storeyIn = [&](const std::string& floor) { return storeysIn.is_object() && storeysIn.contains(floor) ? storeysIn.at(floor) : json::object(); };
  const auto floorName = [&](const std::string& id) {
    for (const auto& f : floors)
      if (f.at("id") == id) return f.value("name", id);
    return id;
  };

  // Lane structaudit2: the model's columns, against the walls a person has put in: a wall where the frame has no column at either end, and an
  // upper wall said to have a post under every end where the storey under it has none, are not taken on the word alone.
  using Standing = FramePosts::Post;
  const FramePosts posts = framePosts(document);
  const std::vector<Standing>& columns = posts.posts;
  std::vector<std::optional<double>> levelsOf;  // each storey's floor level, bottom to top
  for (const auto& f : floors) {
    std::optional<double> z;
    for (const auto& l : document.settings().levels)
      if (levelNameOfFloor(l.name, f.at("id").get<std::string>()) && (!z || l.elevation < *z)) z = l.elevation;
    levelsOf.push_back(z);
  }
  const auto placeOf = [&](const std::string& floor) {
    std::size_t i = 0;
    while (i < floors.size() && floors[i].at("id") != floor) ++i;
    return i;
  };
  const auto stands = [](const Standing& c, double low, double high) { return std::min(c.high, high) - std::max(c.low, low) > (high - low) / 2; };
  // Of a wall's two ends, how many have no column from `low` up to `high`; none when the storey has no column in the model (nothing to look at).
  const auto bareEnds = [&](const CheckedWall& w, double low, double high) {
    if (high - low < 1 || std::none_of(columns.begin(), columns.end(), [&](const Standing& c) { return stands(c, low, high); })) return 0;
    int bare = 0;
    for (const double end : {w.from, w.to})
      if (std::none_of(columns.begin(), columns.end(), [&](const Standing& c) {
            return stands(c, low, high) && std::abs((w.direction == "X" ? c.x : c.y) - end) <= kPostAt && std::abs((w.direction == "X" ? c.y : c.x) - w.line) <= kPostAt;
          }))
        ++bare;
    return bare;
  };
  std::string oneBare, heightAlone;
  struct ShortHeights {  // of a storey: how many walls, some names, the one with the largest difference
    int walls = 0;
    std::string names;
    double given = 0, model = 0;
  };
  std::map<std::string, ShortHeights> shortHeights;

  // ---- 1. each wall's strength and stiffness
  std::map<std::string, construction::FrameBrace> frame;
  for (auto& b : construction::frameBraces(document, calc.value("frame", std::string()))) frame[b.id] = b;
  std::vector<CheckedWall> walls;
  // The width of the 面材 walls that go on side by side with this one on its line (a run of sheets is one wall).
  const auto boardRun = [&](const CheckedWall& w) {
    std::vector<std::pair<double, double>> others;
    for (const auto& r : report.at("walls")) {
      if (r.at("status") != "evaluated" || r.value("kind", std::string()) == "semi" || r.value("brace_ratio", 0.0) > 0) continue;
      if (r.at("floor") != w.floor || r.at("direction") != w.direction || !r.contains("start") || !r.contains("end")) continue;
      const json& input = wallInput.at(r.at("id").get<std::string>());
      const std::string spec = input.at("spec");
      if (!entries.contains(spec) || softSpec(spec, entries.at(spec))) continue;
      const int along = w.direction == "X" ? 0 : 1;
      if (std::abs(r.at("start")[1 - along].get<double>() - w.line) >= 10) continue;
      const double a = r.at("start")[along], b = r.at("end")[along];
      others.push_back({std::min(a, b), std::max(a, b)});
    }
    double from = w.from, to = w.to;
    for (bool more = true; more;) {
      more = false;
      for (const auto& [a, b] : others)
        if (a <= to + 1 && b >= from - 1 && (a < from - 1e-6 || b > to + 1e-6)) from = std::min(from, a), to = std::max(to, b), more = true;
    }
    return to - from;
  };
  const std::string kWidthBasis = "国土交通省 官庁営繕部「木造計画・設計基準の資料」令和7年改定 4.6.4(1)";
  std::string narrowSemi;
  const json drift = in.value("drift", json::object()), braceValues = in.value("braces", json::object()), braceLength = in.value("brace_length", json::object());
  for (const auto& r : report.at("walls")) {
    CheckedWall w;
    w.id = r.at("id"), w.floor = r.at("floor"), w.direction = r.at("direction"), w.spec = r.value("spec", std::string());
    w.semi = r.value("kind", std::string()) == "semi";
    const json& input = wallInput.at(w.id);
    const json own = given(in, "walls") && in.at("walls").contains(w.id) ? in.at("walls").at(w.id) : json::object();
    const auto lacks = [&](const std::string& reason, const std::string& ask) {
      w.reasons.push_back(reason);
      missing.add(ask);
    };
    if (r.contains("start") && r.contains("end")) {
      const int along = w.direction == "X" ? 0 : 1;
      const double a = r.at("start")[along], b = r.at("end")[along];
      w.from = std::min(a, b), w.to = std::max(a, b), w.line = r.at("start")[1 - along];
    }
    if (r.at("status") != "evaluated") {
      std::string why;
      for (const auto& s : r.value("reasons", json::array())) why += (why.empty() ? "" : "／") + s.get<std::string>();
      lacks("壁量計算で未評価の壁", floorName(w.floor) + " の壁 " + w.id + "：壁量計算で未評価です（" + why + "）");
      walls.push_back(std::move(w));
      continue;
    }
    const json storey = storeyIn(w.floor);
    if (given(input, "height_mm")) w.height = input.at("height_mm");
    else if (given(storey, "height_mm")) w.height = storey.at("height_mm");
    else lacks("横架材の上端の間の高さが無い", floorName(w.floor) + "：横架材の上端の間の高さ（storeys の height_mm、または壁量計算の壁の高さ）");
    if (w.height > 0 && w.height < kLeastHeight)
      lacks("横架材の上端の間の高さが小さすぎる", floorName(w.floor) + " の壁 " + w.id + "：横架材の上端の間の高さが小さすぎます（mm で入れます）");

    // The 筋かい's part and the rest: which specification is which.
    const double length = w.to - w.from;
    const bool semi = w.semi;
    std::string braceSpec, otherSpec;
    double braceBay = length;  // mm: the posts' spacing about the 筋かい (the narrowest, where the frame has more than one bay)
    for (const char* key : {"spec", "spec2"}) {
      if (semi || !input.contains(key)) continue;
      const std::string s = input.at(key);
      if (!entries.contains(s)) continue;
      if (entries.at(s).value("brace", false)) braceSpec = s;
      else otherSpec = s;
      if (entries.at(s).contains("combined")) otherSpec = s;
    }
    const double total = r.at("ratio");  // cut to the tables' two decimals, 7 at most
    double braceRatio = semi ? 0.0 : r.value("brace_ratio", 0.0), otherRatio = semi ? total : r.value("other_ratio", 0.0);
    if (!braceSpec.empty() && otherRatio <= 0) braceRatio = total;
    else if (braceSpec.empty()) braceRatio = 0, otherRatio = total;
    double part[2] = {braceRatio, braceRatio};
    const bool cross = braceSpec.find("cross") != std::string::npos ||
                       (!braceSpec.empty() && entries.at(braceSpec).value("name", std::string()).find("たすき") != std::string::npos);
    if (!braceSpec.empty()) {
      const json values = braceValues.contains(braceSpec) ? braceValues.at(braceSpec) : json();
      // the bay the brace is in, for its length
      double bay = given(input, "bay_mm") ? input.at("bay_mm").get<double>() : 0;
      double narrowest = length;
      double plus = 0, minus = 0;  // mm of the wall whose brace rises to + / to -
      for (const auto& id : r.value("frame_braces", json::array())) {
        const auto it = frame.find(id.get<std::string>());
        if (it == frame.end() || !it->second.evaluable) continue;
        const int along = w.direction == "X" ? 1 : 2;
        const double low = it->second.low.at.Coord(along), high = it->second.high.at.Coord(along);
        const double span = std::min(std::max(low, high), w.to) - std::max(std::min(low, high), w.from);
        if (span <= 1) continue;
        (high > low ? plus : minus) += span;
        narrowest = std::min(narrowest, std::abs(high - low));
        if (!given(input, "bay_mm")) bay = std::max(bay, std::abs(high - low));
      }
      if (bay <= 0) bay = length;
      braceBay = std::min({bay, length, narrowest});
      if (!cross) {
        w.directional = true;
        if (given(own, "lean")) {
          // Lane structaudit2: the frame's own 筋かい all rise the other way: which of the two is right is not known.
          const bool toPlus = own.at("lean") == "plus";
          if (toPlus ? plus <= 0 && minus > 0 : minus <= 0 && plus > 0)
            lacks("筋かいの向きの入力が架構と違う", floorName(w.floor) + " の壁 " + w.id + "：片掛けの筋かいの向き（walls の lean）が、架構の筋かいの向きと逆です（どちらかを直します）");
          plus = toPlus ? 1 : 0, minus = 1 - plus;
        }
        if (plus + minus <= 0)
          lacks("片掛けの筋かいの向きが無い", floorName(w.floor) + " の壁 " + w.id + "：片掛けの筋かいがどちらへ上がるか（walls の lean。架構に筋かいがあればそれを読みます）");
        if (!values.is_object())
          lacks("片掛けの筋かいの圧縮・引張の値が無い",
                "片掛けの筋かい「" + entries.at(braceSpec).value("name", braceSpec) + "」の圧縮側・引張側の倍率（braces の " + braceSpec +
                    "。告示1100号の倍率は両方向をならした 1 つの値で、向きごとの値は設計で使う資料や試験の値を人が入れます）");
        if (plus + minus > 0 && values.is_object()) {
          const double c = values.at("compression"), t = values.at("tension"), all = plus + minus, height = r.value("height_factor", 1.0);
          // The notice's 倍率 is the two pushes' mean: a pair whose mean is more than it is stronger than the law's Pa.
          const json& entry = entries.at(braceSpec);
          const double both = entry.contains("combined") ? entry.at("combined").at("brace").get<double>() : entry.at("ratio").get<double>();
          if ((c + t) / 2 > both + 1e-6)
            lacks("片掛けの筋かいの圧縮・引張の値が告示の倍率より大きい",
                  "片掛けの筋かい「" + entry.value("name", braceSpec) + "」の圧縮側・引張側の倍率（braces の " + braceSpec +
                      "）：2 つの平均が告示1100号の倍率を超えています。値と単位を確かめます");
          // Pushed to +, a brace rising to + is pulled.
          part[0] = (plus * t + minus * c) / all * height;
          part[1] = (plus * c + minus * t) / all * height;
        }
      }
      // a long brace
      if (w.height > 0) {
        w.braceMm = std::hypot(bay, w.height);
        if (!given(braceLength, "standard_mm"))
          lacks("長い筋かいの低減の値が無い", "筋かいの長さによる低減（brace_length：標準の長さ、圧縮・引張の指数。法令に無い値。設計で使う資料の値を、出典と人が入れます）");
        else if (w.braceMm > braceLength.at("standard_mm").get<double>()) {
          const double share = braceLength.at("standard_mm").get<double>() / w.braceMm;
          const double c = std::pow(share, braceLength.at("compression_exponent").get<double>()), t = std::pow(share, braceLength.at("tension_exponent").get<double>());
          if (cross && !values.is_object())
            lacks("たすき掛けの圧縮・引張の割合が無い", "たすき掛けの筋かい「" + entries.at(braceSpec).value("name", braceSpec) + "」の圧縮側・引張側の倍率（braces の " + braceSpec +
                                                             "。標準より長い筋かいの低減に使います）");
          else if (cross) {
            const double vc = values.at("compression"), vt = values.at("tension");
            w.lengthFactor[0] = w.lengthFactor[1] = (vc * c + vt * t) / (vc + vt);
            for (double& p : part) p *= w.lengthFactor[0];
          } else if (values.is_object() && plus + minus > 0) {
            const double vc = values.at("compression"), vt = values.at("tension"), all = plus + minus, height = r.value("height_factor", 1.0);
            const double before[2] = {part[0], part[1]};
            part[0] = (plus * vt * t + minus * vc * c) / all * height;
            part[1] = (plus * vc * c + minus * vt * t) / all * height;
            for (int s : {0, 1}) w.lengthFactor[s] = before[s] > 0 ? part[s] / before[s] : 1;
          }
        }
      }
    }
    // the drift: a 筋かい and a 面材, or a softer wall
    std::string otherClass = "board_brace";
    if (semi) {
      bool board = false, lath = false;
      for (const auto& l : input.at("semi").at("layers")) (l.at("material") == "lath" ? lath : board) = true;
      if (board && lath && !given(own, "drift_class"))
        lacks("面材と木ずりが混ざった準耐力壁等", floorName(w.floor) + " の壁 " + w.id + "：面材と木ずりを合わせた準耐力壁等の変形角の種類（walls の drift_class）");
      if (lath) otherClass = "lath_mud";
    } else if (!otherSpec.empty() && softSpec(otherSpec, entries.at(otherSpec)))
      otherClass = "lath_mud";
    if (given(own, "drift_class")) otherClass = own.at("drift_class");
    const auto driftOf = [&](const std::string& kind) {
      if (given(drift, kind.c_str())) return drift.at(kind).get<double>();
      lacks("剛性の変形角が無い", kind == "lath_mud" ? "木ずり・土塗壁・板・格子の壁の剛性を決める変形角 1/n（drift の lath_mud。法令に無い値。設計で使う資料の値を、出典と人が入れます）"
                                                      : "筋かい・面材の壁の剛性を決める変形角 1/n（drift の board_brace。法令に無い値。設計で使う資料の値を、出典と人が入れます）");
      return 0.0;
    };
    const double nBrace = braceSpec.empty() ? 0 : driftOf("board_brace"), nOther = otherRatio > 0 ? driftOf(otherClass) : 0;
    for (int s : {0, 1}) {
      const double sum = part[s] + otherRatio, cap = sum > 7 ? 7 / sum : 1;  // 告示1100号 第二: 7 at most
      if (sum <= 0) lacks("倍率が 0", floorName(w.floor) + " の壁 " + w.id + "：倍率が 0 です（壁量計算の仕様・高さを確かめます）");
      w.ratio[s] = sum * cap;
      w.pa[s] = w.ratio[s] * kBasePerMetre * length / 1000;
      w.brace[s] = part[s] * cap * kBasePerMetre * length / 1000;
      w.paFull[s] = sum * kBasePerMetre * length / 1000, w.braceFull[s] = part[s] * kBasePerMetre * length / 1000;
      if (w.height > 0) w.kFull[s] = kBasePerMetre * length * (part[s] * nBrace + otherRatio * nOther) / w.height, w.k[s] = w.kFull[s] * cap;
    }
    // too narrow a wall for 倍率 x length
    if (!braceSpec.empty()) {
      if (braceBay < kBraceWidth - 1)
        lacks("筋かいの柱間隔が 90 cm 未満", floorName(w.floor) + " の壁 " + w.id + "：筋かいの柱間隔が 90 cm 未満です。倍率×長さで耐力を出せる範囲の外です（" + kWidthBasis + "）。数えない壁は壁量計算から外します");
    } else if (!semi && !softSpec(otherSpec, entries.contains(otherSpec) ? entries.at(otherSpec) : json::object())) {
      const double run = boardRun(w);
      if (run < kBoardWidth - 1 || (w.height > 0 && w.height / run > kBoardSlender + 1e-9))
        lacks("面材の壁の幅が足りない", floorName(w.floor) + " の壁 " + w.id + "：面材の壁の幅が 60 cm 未満か、高さが幅の 5 倍を超えています。倍率×長さで耐力を出せる範囲の外です（" + kWidthBasis + "）。数えない壁は壁量計算から外します");
    }
    if (!semi) {
      const std::size_t at = placeOf(w.floor);
      if (at < levelsOf.size() && levelsOf[at]) {
        const double low = *levelsOf[at];
        double high = low + (w.height > 0 ? w.height : 2500.0);
        if (at + 1 < levelsOf.size() && levelsOf[at + 1] && *levelsOf[at + 1] > low + 1) high = *levelsOf[at + 1];
        const int bare = bareEnds(w, low, high);
        if (bare == 2)
          lacks("壁の両端に柱が無い", floorName(w.floor) + " の壁 " + w.id + "：モデルの架構に、壁の両端の柱がありません（壁の場所を確かめるか、架構に柱を入れます）");
        else if (bare == 1) oneBare += (oneBare.empty() ? "" : "、") + w.id;
      }
    }
    // Lane structaudit2: the height against the columns at the wall's ends (a 下屋's are as low as its walls).
    if (w.height > 0) {
      const std::size_t at = placeOf(w.floor);
      const auto low = at < levelsOf.size() ? levelsOf[at] : std::nullopt;
      const auto next = at + 1 < levelsOf.size() ? levelsOf[at + 1] : std::nullopt;
      const auto beams = low ? wallBeamHeight(posts, *low, next, w.direction == "X", w.line, w.from, w.to) : std::nullopt;
      const auto real = low ? wallPostLength(posts, *low, next, w.direction == "X", w.line, w.from, w.to) : std::nullopt;
      if (beams && w.height < *beams - kHeightShort) {
        w.reasons.push_back("高さの入力がモデルより小さい");
        ShortHeights& s = shortHeights[w.floor];
        if (++s.walls <= 4) s.names += (s.names.empty() ? "" : "、") + w.id;
        if (*beams - w.height > s.model - s.given) s.given = w.height, s.model = *beams;
      } else if (beams) {
      } else if (!real) heightAlone += (heightAlone.empty() ? "" : "、") + w.id;
      else if (w.height < *real * kHeightOfPosts)
        lacks("高さが柱の長さより小さい", floorName(w.floor) + " の壁 " + w.id + "：横架材の上端の間の高さ（入力 " + std::to_string(std::llround(w.height)) + "mm）が、壁の端の柱の長さ（モデル " +
                                              std::to_string(std::llround(*real)) + "mm）より小さくなっています（どちらかを直します）");
    }
    if (semi && length < kBraceWidth - 1) narrowSemi += (narrowSemi.empty() ? "" : "、") + w.id;
    w.known = w.reasons.empty();
    walls.push_back(std::move(w));
  }
  for (const auto& [floor, s] : shortHeights)
    missing.add(floorName(floor) + " の壁 " + std::to_string(s.walls) + " 枚（" + s.names + (s.walls > 4 ? " ほか" : "") + "）：高さの入力（" + std::to_string(std::llround(s.given)) + "mm）が、モデルの横架材の上端の間の高さ（" +
                std::to_string(std::llround(s.model)) + "mm。下の土台・梁の上端から、上の梁の上端まで）より小さくなっています。引抜きと、壁が柱を押す力が小さく出るので、計算しません（壁量の窓の「モデルの高さを入れる」、AI では fit_wall_heights で直せます）");
  if (!narrowSemi.empty())
    assumptions.push_back("幅 90 cm 未満の準耐力壁等も数えています（" + narrowSemi + "）。国住指第147号の表は幅 90 cm 以上です（告示1100号の本文には無い）");
  // Lane structaudit2: a 筋かい the frame has and no wall of the wall calculation counts: it stiffens its line all the same.
  {
    std::set<std::string> counted;
    for (const auto& r : report.at("walls"))
      for (const auto& id : r.value("frame_braces", json::array())) counted.insert(id.get<std::string>());
    std::string names;
    int left = 0;
    for (const auto& [id, b] : frame) {
      if (counted.count(id)) continue;
      if (++left <= 4) names += (names.empty() ? "" : "、") + b.name;
    }
    if (left > 0)
      assumptions.push_back("架構の筋かい " + std::to_string(left) + " 本（" + names + (left > 4 ? " ほか" : "") +
                            "）は、数えている耐力壁に入っていません。固さが片寄る分は、偏心率とねじれに入っていません。壁量計算の壁に入れるか、筋かいを外します");
  }
  if (!heightAlone.empty())
    assumptions.push_back(columns.empty() ? "壁の高さは入力の値のままです（モデルに柱が無いので、柱の長さと比べていません）"
                                          : "壁の高さをモデルと比べていない壁があります（" + heightAlone + "）。壁の線の上下の横架材も、壁の端の柱も、その階の物として読めません");
  if (!oneBare.empty()) assumptions.push_back("片方の端にモデルの柱が無い壁も数えています（" + oneBare + "）。壁の端の位置と架構の柱を確かめます");
  // A 耐力壁 and a 準耐力壁等 on the same interval: 7 at most together (告示1100号 第二). The wall calculation has seen it with the
  // notice's 倍率; a single 筋かい's own value for one push can still pass 7: the 準耐力壁等 gives way for that push.
  for (auto& s : walls)
    for (const auto& b : walls) {
      if (!s.known || !b.known || !s.semi || b.semi || s.floor != b.floor || s.direction != b.direction || std::abs(s.line - b.line) >= 60) continue;
      const double over = std::min(s.to, b.to) - std::max(s.from, b.from);
      if (over <= 1) continue;
      for (int push : {0, 1}) {
        const double more = b.ratio[push] + s.ratio[push] - 7;
        if (more <= 1e-9 || s.pa[push] <= 0) continue;
        const double keep = std::max(0.0, 1 - std::min(1.0, more / s.ratio[push]) * over / (s.to - s.from));
        s.pa[push] *= keep, s.k[push] *= keep;
      }
    }

  // ---- 2. the walls on beams
  const json byHand = in.value("beams", json::array());
  const bool onPosts = given(in, "upper_on_posts") && in.at("upper_on_posts").value("checked", false);
  bool anyUpper = false;
  for (const auto& w : walls) anyUpper = anyUpper || (floors.size() > 1 && w.floor != floors[0].at("id"));
  json modelBeams = json::array();
  std::map<std::string, double> modelE;
  if (anyUpper && !onPosts) {
    modelBeams = json::parse(allBeamChecks(document)).at("beams");
    const json timber = json::parse(beamTimberReport(document));
    for (const auto& r : timber.at("roles"))
      if (r.at("e").is_number()) modelE[r.at("role")] = r.at("e");
  }
  const json section = in.value("beam_section", json::object());
  const double left = given(section, "factor") ? section.at("factor").get<double>() : 1.0;
  if (onPosts) assumptions.push_back("上の階の壁の端の下には、どれも柱があると見ました（入力の確認：" + in.at("upper_on_posts").at("basis").get<std::string>() + "）");
  if (onPosts)
    for (auto& w : walls) {
      const std::size_t at = placeOf(w.floor);
      if (at == 0 || at >= levelsOf.size() || !levelsOf[at] || !levelsOf[at - 1] || w.to - w.from <= 1) continue;
      if (bareEnds(w, *levelsOf[at - 1], *levelsOf[at]) == 0) continue;
      w.ckKnown = false;
      w.reasons.push_back("壁の端の下に柱が無い");
      missing.add(floorName(w.floor) + " の壁 " + w.id + "：壁の端の下に柱があるという入力（upper_on_posts）ですが、モデルの下の階に、その柱がありません（入力を外すと、下の梁から低減を計算します）");
    }
  struct Span {
    std::string name, floor, direction;
    double line = 0;
    BeamUnderWalls beam;
    std::string unknown;  // what stops it from being worked out (asked for only when a wall leans on it)
    int order = 1;        // how many beams stand one on another down to the posts
  };
  std::vector<Span> spans;
  std::map<std::size_t, std::string> hanging;  // walls on a beam's free end
  for (const auto& b : byHand) {
    Span s;
    s.name = "入力の梁", s.floor = b.at("floor"), s.direction = b.at("direction"), s.line = b.at("line_mm");
    const auto ei = [&](const json& j) { return j.at("e_n_mm2").get<double>() * momentOfInertia(j.at("width_mm"), j.at("depth_mm")) * left; };
    s.beam.from = b.at("from_mm"), s.beam.to = b.at("to_mm"), s.beam.ei = ei(b);
    for (const bool atEnd : {false, true}) {
      const char* side = atEnd ? "end" : "start";
      if (given(b, side)) {
        const json& e = b.at(side);
        (atEnd ? s.beam.end : s.beam.start) = BeamEndHold{true, e.value("cantilever", false), e.at("a_mm"), e.at("b_mm"), ei(e)};
      }
    }
    if (!given(section, "factor")) s.unknown = "梁の継手・仕口で欠けた後に残る断面二次モーメントの割合（beam_section。欠けが無ければ 1。人が出典つきで入れます）";
    spans.push_back(std::move(s));
  }
  for (std::size_t f = 1; f < floors.size() && !onPosts; ++f) {
    const std::string floor = floors[f].at("id");
    const bool here = std::any_of(walls.begin(), walls.end(), [&](const CheckedWall& w) { return w.floor == floor; });
    if (!here) continue;
    std::optional<double> level;
    for (const auto& l : document.settings().levels)
      if (levelNameOfFloor(l.name, floor) && (!level || l.elevation < *level)) level = l.elevation;
    const auto under = [&](const CheckedWall& w, const json& b) {
      return level && (b.at("axis") == "x") == (w.direction == "X") && std::abs(b.at("line_mm").get<double>() - w.line) <= kBeamLine &&
             std::abs(b.at("top_mm").get<double>() - *level) <= 400;
    };
    const auto find = [&](const json& id) -> const json* {
      for (const auto& b : modelBeams)
        if (b.at("id") == id) return &b;
      return nullptr;
    };
    const auto eiOf = [&](const json& b, std::string& unknown) {
      const std::string kind = b.at("kind");
      const auto e = modelE.count(kind) ? modelE.find(kind) : modelE.find("default");
      if (e == modelE.end()) {
        unknown = "梁の材のヤング係数（「" + b.value("name", kind) + "」。構造・材料の入力 › 梁の材。AI では set_beam_timber の e・e_source）";
        return 0.0;
      }
      if (!given(section, "factor")) unknown = "梁の継手・仕口で欠けた後に残る断面二次モーメントの割合（beam_section。欠けが無ければ 1。人が出典つきで入れます）";
      return e->second * momentOfInertia(b.at("section").at("width_mm"), b.at("section").at("depth_mm")) * left;
    };
    // What holds a beam's support `at` that stands on another beam: that beam's bending there and, where its own ends stand on beams too, those
    // beams' (lane structcalc1: the third and on), by the same statics.
    const std::function<BeamEndHold(const json&, Span&, int)> holdOn = [&](const json& at, Span& s, int order) {
      BeamEndHold hold{true, false, 0, 0, 0, 0};
      const json* second = find(at.at("on"));
      const double place = at.at("on_at_mm");
      if (!second || second->at("supports").size() < 2) {
        s.unknown = "梁を受ける梁の支え（モデルで読めません。beams で入れます）";
        return hold;
      }
      s.order = std::max(s.order, order + 1);
      if (order > 5) {  // beams that stand on one another in a ring, or a model read wrongly
        s.unknown = "梁が 6 本より多く順に載っています（架構を確かめます）";
        return hold;
      }
      const json& ss = second->at("supports");
      const double first = ss.front().at("at_mm"), last = ss.back().at("at_mm");
      const json *one = nullptr, *two = nullptr;  // the support `a` is from, the other
      if (place < first - kOnPost) one = &ss[0], two = &ss[1], hold.cantilever = true, hold.a = first - place;
      else if (place > last + kOnPost) one = &ss.back(), two = &ss[ss.size() - 2], hold.cantilever = true, hold.a = place - last;
      else
        for (std::size_t q = 0; q + 1 < ss.size(); ++q)
          if (place <= ss[q + 1].at("at_mm").get<double>() + kOnPost || q + 2 == ss.size()) {
            one = &ss[q], two = &ss[q + 1];
            break;
          }
      const double p = one->at("at_mm"), q = two->at("at_mm");
      const auto give = [&](const json& support) { return support.at("on").is_null() ? 0.0 : endGive(holdOn(support, s, order + 1)); };
      if (hold.cantilever) hold.b = std::abs(q - p);
      else hold.a = place - p, hold.b = q - place;
      if (!hold.cantilever && (hold.a <= kOnPost || hold.b <= kOnPost)) {  // it lies over the second beam's own support: held there
        const json& over = hold.a <= kOnPost ? *one : *two;
        hold.a = hold.b = 0;
        if (over.at("on").is_null()) hold.onBeam = false;
        else hold.rest = give(over);
        return hold;
      }
      hold.ei = eiOf(*second, s.unknown);
      hold.rest = restOf(hold, give(*one), give(*two));
      return hold;
    };
    for (const auto& b : modelBeams) {
      const json& sup = b.at("supports");
      if (sup.size() < 2 || std::none_of(walls.begin(), walls.end(), [&](const CheckedWall& w) { return w.floor == floor && under(w, b); })) continue;
      for (std::size_t j = 0; j + 1 < sup.size(); ++j) {
        Span s;
        s.name = b.value("name", std::string("梁")), s.floor = floor, s.direction = b.at("axis") == "x" ? "X" : "Y", s.line = b.at("line_mm");
        s.beam.from = sup[j].at("at_mm"), s.beam.to = sup[j + 1].at("at_mm");
        const bool replaced = std::any_of(spans.begin(), spans.end(), [&](const Span& o) {
          return o.name == "入力の梁" && o.floor == floor && o.direction == s.direction && std::abs(o.line - s.line) <= kBeamLine &&
                 std::min(o.beam.to, s.beam.to) - std::max(o.beam.from, s.beam.from) > 1;
        });
        if (replaced) continue;
        s.beam.ei = eiOf(b, s.unknown);
        for (const bool atEnd : {false, true}) {
          const json& at = sup[j + (atEnd ? 1 : 0)];
          if (at.at("on").is_null()) continue;
          (atEnd ? s.beam.end : s.beam.start) = holdOn(at, s, 1);
        }
        spans.push_back(std::move(s));
      }
    }
    // every wall of the storey must stand over spans that were read
    for (std::size_t i = 0; i < walls.size(); ++i) {
      CheckedWall& w = walls[i];
      if (w.floor != floor || w.to - w.from <= 1) continue;
      std::vector<std::pair<double, double>> covered;
      for (const auto& s : spans)
        if (s.floor == floor && s.direction == w.direction && std::abs(s.line - w.line) <= kBeamLine) covered.push_back({s.beam.from, s.beam.to});
      std::sort(covered.begin(), covered.end());
      double reach = w.from;
      for (const auto& [a, b] : covered)
        if (a <= reach + 120) reach = std::max(reach, b);
      if (reach >= w.to - 120) continue;
      w.ckKnown = false;
      if (!level && modelBeams.size() && byHand.empty())
        missing.add(floorName(floor) + " の床の高さ（レベル「" + floor + "FL」など）：上の階の壁を受ける梁を探すのに使います");
      const bool free = std::any_of(modelBeams.begin(), modelBeams.end(), [&](const json& b) {
        return under(w, b) && b.at("start_mm").get<double>() <= w.from + 120 && b.at("end_mm").get<double>() >= w.to - 120;
      });
      w.reasons.push_back(free ? "梁の持ち出しの上の壁" : "壁の下の柱・梁が読めない");
      missing.add(floorName(floor) + " の壁 " + w.id + (free ? "：梁が最後の支えの外へ持ち出した所に載っています。この形は計算していません"
                                                                : "：下の柱・梁がモデルで読めません（架構を作る、beams で梁を入れる、または全部の壁の端に柱があると確かめて upper_on_posts を入れます）"));
    }
  }
  std::map<std::size_t, std::array<std::array<double, 2>, 2>> sinks;  // [wall][push]{at its start, at its end}: up at the start, down at the end
  std::vector<std::pair<std::size_t, std::vector<std::size_t>>> leaning;  // a row of out["beams"], its walls
  for (const auto& s : spans) {
    std::vector<std::size_t> on;
    for (std::size_t i = 0; i < walls.size(); ++i) {
      const CheckedWall& w = walls[i];
      if (w.floor == s.floor && w.direction == s.direction && std::abs(w.line - s.line) <= kBeamLine && std::min(w.to, s.beam.to) - std::max(w.from, s.beam.from) > kOnPost) on.push_back(i);
    }
    if (on.empty()) continue;
    const auto inside = [&](double x) { return x > s.beam.from + kOnPost && x < s.beam.to - kOnPost; };
    const bool leans = s.beam.start.onBeam || s.beam.end.onBeam ||
                       std::any_of(on.begin(), on.end(), [&](std::size_t i) { return inside(walls[i].from) || inside(walls[i].to); });
    if (!leans) continue;  // a post under every end
    if (s.order > 2)
      assumptions.push_back(floorName(s.floor) + " の " + s.name + "：梁が " + std::to_string(s.order) + " 本順に載る形です。受ける梁のたわみを、いちばん下の柱まで同じ釣り合いで足しています。載る梁が多い形は、柱を足すのがよいか図書で確かめます");
    json row = {{"floor", s.floor}, {"direction", s.direction}, {"name", s.name}, {"line_mm", s.line}, {"from_mm", s.beam.from}, {"to_mm", s.beam.to},
                {"second_beams", (s.beam.start.onBeam ? 1 : 0) + (s.beam.end.onBeam ? 1 : 0)}, {"beams_deep", s.order}, {"walls", json::array()}, {"status", "evaluated"}};
    const bool wallsKnown = std::all_of(on.begin(), on.end(), [&](std::size_t i) { return walls[i].known; });
    if (!s.unknown.empty() || !wallsKnown) {
      if (!s.unknown.empty()) missing.add(s.unknown);
      row["status"] = "not_evaluated";
      row["reason"] = !s.unknown.empty() ? s.unknown : "梁の上の壁に未評価の壁があります";
      for (const std::size_t i : on) {
        walls[i].ckKnown = false;
        walls[i].reasons.push_back("梁の上の壁の低減が未評価");
        row["walls"].push_back({{"id", walls[i].id}, {"ck", nullptr}});
      }
      out["beams"].push_back(row);
      continue;
    }
    for (int sense : {0, 1}) {  // the smaller of the two pushes
      std::vector<WallOnBeam> loads;
      for (const std::size_t i : on) loads.push_back({walls[i].from, walls[i].to, walls[i].k[sense], walls[i].height});
      const auto ends = beamEndSinks(s.beam, loads);
      for (std::size_t j = 0; j < on.size(); ++j) {
        auto& at = sinks[on[j]][static_cast<std::size_t>(sense)];
        if (ends[j].from) at[0] = std::min(at[0], *ends[j].from);  // two beams side by side: the worse
        if (ends[j].to) at[1] = std::max(at[1], *ends[j].to);
      }
    }
    leaning.emplace_back(out["beams"].size(), on);
    out["beams"].push_back(row);
  }
  // Lane structfig1: a wall leans by the difference between its two ends, over one span or several.
  for (const auto& [i, push] : sinks)
    for (const auto& at : push) walls[i].ck = std::min(walls[i].ck, 1 / (1 + std::max(0.0, (at[1] - at[0]) / (walls[i].to - walls[i].from) * walls[i].height)));
  for (const auto& [row, on] : leaning)
    for (const std::size_t i : on) out["beams"][row]["walls"].push_back({{"id", walls[i].id}, {"ck", walls[i].ckKnown ? json(walls[i].ck) : json(nullptr)}});

  // ---- 3. and 4. storey by storey
  bool anyOver = false, anyOpen = false;
  for (const auto& f : floors) {
    const std::string floor = f.at("id"), name = floorName(floor);
    const json storey = storeyIn(floor);
    json row = {{"floor", floor}, {"name", name}, {"center", nullptr}, {"rigid", nullptr}, {"directions", json::array()}};
    row["height_mm"] = given(storey, "height_mm") ? storey.at("height_mm") : json(nullptr);
    // the 重心
    const StoreyForce* other = nullptr;
    for (const auto& s : worked)
      if (s.floor == floor) other = &s;
    const auto because = [](const std::string& why) { return why.empty() ? std::string() : "。" + why; };
    std::optional<std::pair<double, double>> gravity;  // m
    std::string gravityFrom;
    if (given(storey, "center")) {
      const json& c = storey.at("center");
      if (given(c, "columns")) {
        double n = 0, nx = 0, ny = 0;
        for (const auto& p : c.at("columns")) {
          const double kn = p.at("kn");
          n += kn, nx += kn * p.at("x_mm").get<double>(), ny += kn * p.at("y_mm").get<double>();
        }
        gravity = {nx / n / 1000, ny / n / 1000};
        gravityFrom = "柱の軸力から（Σ軸力×座標÷Σ軸力。" + c.at("source").get<std::string>() + "）";
      } else if (c.value("plan", false)) {
        if (given(f, "plan")) {
          const json& p = f.at("plan");
          // Lane structaudit2: the middle of the rectangle about the plan is the middle of the weights only where this storey and those over it
          // fill their rectangles and stand one on another's middle.
          std::string why;
          const auto middle = [](const json& plan, const char* axis) { return (plan.at(axis)[0].get<double>() + plan.at(axis)[1].get<double>()) / 2; };
          for (std::size_t i = placeOf(floor); i < floors.size(); ++i) {
            const json& g = floors[i];
            if (!given(g, "plan")) continue;
            const json& q = g.at("plan");
            const double whole = (q.at("x")[1].get<double>() - q.at("x")[0].get<double>()) * (q.at("y")[1].get<double>() - q.at("y")[0].get<double>()) / 1e6;
            const std::string its = floorName(g.at("id"));
            if (given(g, "area_m2") && g.at("area_m2").get<double>() < whole * 0.98) why = its + "の床面積が平面の範囲の長方形より小さい（L 形・吹抜けなど）";
            else if (std::abs(middle(p, "x") - middle(q, "x")) > 100 || std::abs(middle(p, "y") - middle(q, "y")) > 100) why = its + "の平面の中心がずれている";
            if (!why.empty()) break;
          }
          if (!why.empty()) missing.add(name + "：重心を平面の中心と見る事はできません（" + why + "）。重心の座標か、柱の軸力の一覧を入れます");
          else gravity = {(p.at("x")[0].get<double>() + p.at("x")[1].get<double>()) / 2000, (p.at("y")[0].get<double>() + p.at("y")[1].get<double>()) / 2000};
          if (gravity) gravityFrom = "階の平面の範囲の中心（重さが均等と見た近似。入力の選択）";
        } else
          missing.add(name + "：重心を平面の中心にするには、壁量計算の平面の範囲（plan）が要ります");
      } else {
        gravity = {c.at("x_mm").get<double>() / 1000, c.at("y_mm").get<double>() / 1000};
        gravityFrom = "入力の値（" + c.at("source").get<std::string>() + "）";
      }
    } else if (other && !other->weights.empty()) {
      double n = 0, nx = 0, ny = 0;
      for (const auto& p : other->weights) n += p.kn, nx += p.kn * p.xMm, ny += p.kn * p.yMm;
      if (n > 0) gravity = {nx / n / 1000, ny / n / 1000}, gravityFrom = "柱の軸力から（Σ軸力×座標÷Σ軸力。" + other->weightsSource + "）";
    }
    if (!gravity && !given(storey, "center"))
      missing.add(name + "：重心（storeys の center。令第82条の6第二号ロ：その階の構造耐力上主要な部分が支える固定荷重・積載荷重の重心。座標、柱の軸力の一覧、または平面の中心と見る選択）" +
                  because(other ? other->weightsWhy : std::string()));
    if (gravity) row["center"] = {{"x_m", gravity->first}, {"y_m", gravity->second}, {"from", gravityFrom}};
    // the forces: the person's first
    std::optional<double> qe, qw[2];
    std::string qeFrom, qwFrom[2];
    if (given(storey, "qe_kn")) qe = storey.at("qe_kn").get<double>(), qeFrom = "入力の値（" + storey.at("qe_source").get<std::string>() + "）";
    else if (other && other->qeKn) qe = other->qeKn, qeFrom = other->source;
    else missing.add(name + "：地震力（その階の地震層せん断力 qe_kn。令第88条）" + because(other ? other->qeWhy : std::string()));
    for (int k : {0, 1}) {
      const char* key = k == 0 ? "qwx_kn" : "qwy_kn";
      const auto& theirs = k == 0 ? (other ? other->qwxKn : std::optional<double>()) : (other ? other->qwyKn : std::optional<double>());
      if (given(storey, key)) qw[k] = storey.at(key).get<double>(), qwFrom[k] = "入力の値（" + storey.at("qw_source").get<std::string>() + "）";
      else if (theirs) qw[k] = theirs, qwFrom[k] = other->source;
      else missing.add(name + "：" + (k == 0 ? "X" : "Y") + " 方向の壁が受ける風圧力（" + key + "。令第87条）" + because(other ? other->qwWhy : std::string()));
    }
    // A storey always has an earthquake's and a wind's force: 0 (or less) is a value not worked out, not a force that passes.
    const auto drop = [&](std::optional<double>& v, const std::string& what) {
      if (v && !(std::isfinite(*v) && *v > 0)) v.reset(), missing.add(name + "：" + what + "が 0 です（値を確かめます）");
    };
    drop(qe, "地震力（qe_kn）");
    for (int k : {0, 1}) drop(qw[k], std::string(k == 0 ? "X" : "Y") + " 方向の壁が受ける風圧力");
    // Lane structaudit2: a storey takes the forces of all the storeys over it: less than the next storey's is no 層せん断力 (a storey's own Pi, or a
    // value in another unit).
    if (const std::size_t next = placeOf(floor) + 1; next < floors.size()) {
      const std::string above = floors[next].at("id");
      const auto forceAbove = [&](const char* key) -> std::optional<double> {
        const json upper = storeyIn(above);
        if (given(upper, key)) return upper.at(key).get<double>();
        for (const auto& s : worked)
          if (s.floor == above) return std::string(key) == "qe_kn" ? s.qeKn : std::string(key) == "qwx_kn" ? s.qwxKn : s.qwyKn;
        return std::nullopt;
      };
      const auto under = [&](std::optional<double>& v, const char* key, const std::string& what) {
        const auto upper = forceAbove(key);
        if (!v || !upper || *v >= *upper * (1 - 1e-9)) return;
        v.reset(), missing.add(name + "：" + what + "が、" + floorName(above) + "の値より小さくなっています（下の階の値は、上の階の分も足した層せん断力です。値と単位を確かめます）");
      };
      under(qe, "qe_kn", "地震力（qe_kn）");
      under(qw[0], "qwx_kn", "X 方向の壁が受ける風圧力（qwx_kn）"), under(qw[1], "qwy_kn", "Y 方向の壁が受ける風圧力（qwy_kn）");
    }
    // the person's value well under the one worked out: taken, but told
    const auto lower = [&](const char* key, const std::optional<double>& mine, const std::optional<double>& theirs, const std::string& what) {
      if (!given(storey, key) || !mine || !theirs || *mine >= *theirs * 0.95) return;
      char text[96];
      std::snprintf(text, sizeof text, "（入力 %.2f kN、計算 %.2f kN）", *mine, *theirs);
      assumptions.push_back(name + "：" + what + "の入力の値が、前の章の計算の値より小さくなっています" + text + "。入力の値を使いました。わけと単位を確かめます");
    };
    if (other) {
      lower("qe_kn", qe, other->qeKn, "地震力");
      lower("qwx_kn", qw[0], other->qwxKn, "X 方向の壁が受ける風圧力"), lower("qwy_kn", qw[1], other->qwyKn, "Y 方向の壁が受ける風圧力");
    }
    // the lines
    std::vector<Line> lines[2];
    bool known[2] = {true, true}, directional[2] = {false, false};
    std::vector<std::string> reasons[2];
    const auto stops = [&](int k, const std::string& text) {
      if (std::find(reasons[k].begin(), reasons[k].end(), text) == reasons[k].end()) reasons[k].push_back(text);
    };
    for (int k : {0, 1}) {
      std::vector<const CheckedWall*> list;
      for (const auto& w : walls)
        if (w.floor == floor && w.direction == (k == 0 ? "X" : "Y")) {
          list.push_back(&w);
          if (!w.known || !w.ckKnown) {
            known[k] = false;
            for (const auto& r : w.reasons) stops(k, "壁 " + w.id + "：" + r);
          }
          directional[k] = directional[k] || w.directional;
        }
      if (list.empty()) known[k] = false, stops(k, "この方向の壁がありません"), missing.add(name + "：" + (k == 0 ? "X" : "Y") + " 方向の耐力壁");
      std::sort(list.begin(), list.end(), [](const CheckedWall* a, const CheckedWall* b) { return a->line < b->line || (a->line == b->line && a->from < b->from); });
      for (const auto* w : list) {
        if (lines[k].empty() || w->line - lines[k].back().at >= 10) lines[k].push_back({w->line, {}, {0, 0}, {0, 0}, {0, 0}});
        Line& l = lines[k].back();
        l.walls.push_back(w);
        for (int s : {0, 1}) l.qa[s] += w->qa(s), l.d[s] += w->d(s), l.dFull[s] += w->dFull(s), l.dStiff[s] += w->k[s];
      }
    }
    if (!f.value("walls_complete", false)) {
      missing.add(name + "：耐力壁の入力が全部済んだことの確認（壁量計算の「壁入力完了」）");
      for (int k : {0, 1}) known[k] = false, stops(k, "耐力壁の入力完了が未確認");
    }
    // the twist, for every pair of pushes (a single 筋かい's stiffness is another one each way): the worst of each
    bool twist = known[0] && known[1] && gravity.has_value();
    double re[2][2] = {{0, 0}, {0, 0}};
    std::vector<double> alpha[2][2], alphaStiff[2][2];
    // Lane structfig1 (structverify2, Ck): the reduction of a wall on a beam takes load off its line. The beam may give less than worked out, so a line
    // takes the larger of its part with the reduced stiffnesses and with the ones that are not.
    bool soft = false;
    for (int k : {0, 1})
      for (const auto& l : lines[k])
        for (int s : {0, 1}) soft = soft || l.dStiff[s] > l.d[s] * (1 + 1e-9);
    if (twist && soft)
      for (int sx : {0, 1})
        for (int sy : {0, 1}) {
          std::vector<LineStiffness> x, y;
          for (const auto& l : lines[0]) x.push_back({l.at / 1000, l.dStiff[sx]});
          for (const auto& l : lines[1]) y.push_back({l.at / 1000, l.dStiff[sy]});
          const Torsion t = torsionOf(x, y, gravity->first, gravity->second);
          if (!t.known) continue;
          const auto worst = [](std::vector<double>& to, const std::vector<double>& from) {
            if (to.empty()) to = from;
            for (std::size_t i = 0; i < from.size(); ++i) to[i] = std::max(to[i], from[i]);
          };
          worst(alphaStiff[0][sx], t.alphaX), worst(alphaStiff[1][sy], t.alphaY);
        }
    if (soft)
      assumptions.push_back(name + "：梁の上の壁（低減係数 Ck）がある通りの負担は、低減した剛性で分けた値と、低減しない剛性で分けた値の、大きい方を使いました（通りの負担の合計は、階の力より大きくなる事があります）");
    if (twist) {
      // A wall whose specifications together pass 7: the 偏心率 both with 7 and with the 倍率 as it is (国住指第147号 第４ ２（２）).
      bool beyond = false;
      for (int k : {0, 1})
        for (const auto& l : lines[k])
          for (int s : {0, 1}) beyond = beyond || l.dFull[s] > l.d[s] * (1 + 1e-9);
      const auto of = [&](int k, int s, bool full) {
        std::vector<LineStiffness> v;
        for (const auto& l : lines[k]) v.push_back({l.at / 1000, full ? l.dFull[s] : l.d[s]});
        return v;
      };
      if (beyond)
        assumptions.push_back(name + "：倍率の和が 7 を超える壁があるので、偏心率とねじれ補正係数は、7 倍とした時と実態上の倍率の時の両方で計算し、大きい方を使いました（国住指第147号 第４ ２（２））");
      for (int pass = 0; pass < (beyond ? 8 : 4); ++pass) {
          const int sx = pass / 2 % 2, sy = pass % 2;
          const Torsion t = torsionOf(of(0, sx, pass >= 4), of(1, sy, pass >= 4), gravity->first, gravity->second);
          if (!t.known) {
            twist = false;
            continue;
          }
          if (pass == 0)
            row["rigid"] = {{"x_m", t.rigidX}, {"y_m", t.rigidY}, {"ex_m", t.ex}, {"ey_m", t.ey}, {"kt_kn_m", t.kt}, {"radius_x_m", t.radiusX}, {"radius_y_m", t.radiusY},
                            {"sense", directional[0] || directional[1] ? "+" : "both"}};
          const auto worst = [](std::vector<double>& to, const std::vector<double>& from) {
            if (to.empty()) to = from;
            for (std::size_t i = 0; i < from.size(); ++i) to[i] = std::max(to[i], from[i]);
          };
          re[0][sx] = std::max(re[0][sx], t.ratioX), worst(alpha[0][sx], t.alphaX);
          re[1][sy] = std::max(re[1][sy], t.ratioY), worst(alpha[1][sy], t.alphaY);
        }
      if (!twist) missing.add(name + "：ねじれに抵抗する通りが足りません（剛心のまわりのねじり剛性が 0）");
    }
    for (int k : {0, 1}) {
      json dir = {{"direction", k == 0 ? "X" : "Y"}, {"status", "not_evaluated"}, {"lines", json::array()}, {"total", nullptr}, {"eccentricity", nullptr},
                  {"eccentricity_status", "not_evaluated"}, {"qe_kn", qe ? json(*qe) : json(nullptr)}, {"qe_from", qeFrom},
                  {"qw_kn", qw[k] ? json(*qw[k]) : json(nullptr)}, {"qw_from", qwFrom[k]}};
      if (!qe) stops(k, "地震力が未入力");
      if (!qw[k]) stops(k, "風圧力が未入力");
      if (!gravity) stops(k, "重心が未入力");
      else if (!twist && known[k]) stops(k, "もう一方の方向の壁が未評価で、偏心率が出ません");
      double sumD[2] = {0, 0}, sumQa[2] = {0, 0}, sumStiff[2] = {0, 0};
      for (const auto& l : lines[k])
        for (int s : {0, 1}) sumD[s] += l.d[s], sumQa[s] += l.qa[s], sumStiff[s] += l.dStiff[s];
      const bool strengths = known[k] && sumD[0] > 0 && sumD[1] > 0;
      bool over = false;
      if (strengths) dir["sum_d_kn_m"] = std::min(sumD[0], sumD[1]), dir["sum_qa_kn"] = std::min(sumQa[0], sumQa[1]);
      if (twist) {
        const double worst = std::max(re[k][0], re[k][1]);
        dir["eccentricity"] = worst;
        dir["eccentricity_status"] = worst <= kTorsionLimit + 1e-9 ? "within" : worst <= kEccentricLimit + 1e-9 ? "within_with_torsion" : "over";
        over = worst > kEccentricLimit + 1e-9;
      }
      double share[2][2] = {{0, 0}, {0, 0}};  // Σ of the lines' forces [earthquake, wind][sense]
      for (std::size_t i = 0; i < lines[k].size(); ++i) {
        const Line& l = lines[k][i];
        json line = {{"name", placeOnGrid(document, k == 1, l.at)}, {"at_mm", l.at}, {"walls", json::array()}, {"qa_kn", nullptr}, {"d_kn_m", nullptr}, {"alpha", nullptr},
                     {"ce", nullptr}, {"qe_kn", nullptr}, {"qw_kn", nullptr}, {"earthquake_ratio", nullptr}, {"wind_ratio", nullptr}, {"status", "not_evaluated"},
                     {"sense", directional[k] ? "+" : "both"}};
        for (const auto* w : l.walls) line["walls"].push_back(w->id);
        if (strengths) {
          double worstRatio = -1;
          for (int s : {0, 1}) {
            const double a = twist ? alpha[k][s][i] : 1, ce = std::max(1.0, a), windCe = in.value("wind_torsion", false) ? ce : 1.0;
            // the line's part of the storey's force, with Ck and without it: the larger
            const double ceStiff = soft && twist && !alphaStiff[k][s].empty() ? std::max(1.0, alphaStiff[k][s][i]) : ce, windStiff = in.value("wind_torsion", false) ? ceStiff : 1.0;
            const double partE = std::max(l.d[s] / sumD[s] * ce, l.dStiff[s] / sumStiff[s] * ceStiff), partW = std::max(l.d[s] / sumD[s] * windCe, l.dStiff[s] / sumStiff[s] * windStiff);
            const std::optional<double> e = qe && twist ? std::optional<double>(partE * *qe) : std::nullopt;
            const std::optional<double> wd = qw[k] && (twist || !in.value("wind_torsion", false)) ? std::optional<double>(partW * *qw[k]) : std::nullopt;
            // both pushes' (the 水平構面 needs the lines of one push together, not each line's worse)
            line["qe_by_push_kn"][static_cast<std::size_t>(s)] = e ? json(*e) : json(nullptr), line["qw_by_push_kn"][static_cast<std::size_t>(s)] = wd ? json(*wd) : json(nullptr);
            if (e) share[0][s] += *e;
            if (wd) share[1][s] += *wd;
            const double er = e ? *e / l.qa[s] : 0, wr = wd ? *wd / l.qa[s] : 0;
            // the push that governs is the row; each force's own worst ratio is kept
            if (std::max(er, wr) > worstRatio + 1e-12) {
              worstRatio = std::max(er, wr);
              line["qa_kn"] = l.qa[s], line["d_kn_m"] = l.d[s];
              if (twist) line["alpha"] = a, line["ce"] = ce;
              if (soft) line["without_ck"] = l.dStiff[s] / sumStiff[s] * ceStiff > l.d[s] / sumD[s] * ce * (1 + 1e-9);
              if (directional[k]) line["sense"] = s == 0 ? "+" : "-";
              line["qe_kn"] = e ? json(*e) : json(nullptr), line["qw_kn"] = wd ? json(*wd) : json(nullptr);
            }
            if (e) line["earthquake_ratio"] = std::max(er, line["earthquake_ratio"].is_number() ? line["earthquake_ratio"].get<double>() : 0.0);
            if (wd) line["wind_ratio"] = std::max(wr, line["wind_ratio"].is_number() ? line["wind_ratio"].get<double>() : 0.0);
          }
          const bool lineOver = worstRatio > 1 + 1e-9;
          over = over || lineOver;
          if (lineOver) line["status"] = "over";
          else if (line["earthquake_ratio"].is_number() && line["wind_ratio"].is_number()) line["status"] = "within";
        }
        dir["lines"].push_back(line);
      }
      if (strengths) {
        json total = {{"earthquake_ratio", nullptr}, {"wind_ratio", nullptr}, {"qe_kn", nullptr}, {"qw_kn", nullptr}};
        for (int which : {0, 1})
          if (which == 0 ? qe && twist : qw[k] && (twist || !in.value("wind_torsion", false))) {
            const int s = share[which][0] / sumQa[0] >= share[which][1] / sumQa[1] ? 0 : 1;
            total[which == 0 ? "qe_kn" : "qw_kn"] = share[which][s];
            total[which == 0 ? "earthquake_ratio" : "wind_ratio"] = share[which][s] / sumQa[s];
          }
        dir["total"] = total;
      }
      dir["reasons"] = reasons[k];
      const bool complete = strengths && twist && qe && qw[k];
      dir["status"] = over ? "over" : complete ? "within" : "not_evaluated";
      anyOver = anyOver || over;
      anyOpen = anyOpen || !complete;
      row["directions"].push_back(dir);
    }
    out["storeys"].push_back(row);
  }
  for (const auto& w : walls) {
    const bool ok = w.known && w.ckKnown;
    out["walls"].push_back({{"id", w.id}, {"floor", w.floor}, {"direction", w.direction}, {"line_mm", w.line}, {"from_mm", w.from}, {"to_mm", w.to}, {"spec", w.spec},
                            {"semi", w.semi}, {"height_mm", w.height > 0 ? json(w.height) : json(nullptr)}, {"directional", w.directional},
                            {"brace_length_mm", w.braceMm > 0 ? json(w.braceMm) : json(nullptr)}, {"length_factor", {w.lengthFactor[0], w.lengthFactor[1]}},
                            {"ratio", w.known ? json({w.ratio[0], w.ratio[1]}) : json(nullptr)}, {"pa_kn", w.known ? json({w.pa[0], w.pa[1]}) : json(nullptr)},
                            {"k_kn_m", w.known ? json({w.k[0], w.k[1]}) : json(nullptr)}, {"ck", ok ? json(w.ck) : json(nullptr)},
                            {"qa_kn", ok ? json({w.qa(0), w.qa(1)}) : json(nullptr)}, {"brace_kn", w.known ? json({w.brace[0], w.brace[1]}) : json(nullptr)},
                            {"pa_full_kn", w.known ? json({w.paFull[0], w.paFull[1]}) : json(nullptr)}, {"brace_full_kn", w.known ? json({w.braceFull[0], w.braceFull[1]}) : json(nullptr)}, {"d_kn_m", ok ? json({w.d(0), w.d(1)}) : json(nullptr)},
                            {"status", ok ? "evaluated" : "not_evaluated"}, {"reasons", w.reasons}});
  }
  // A line over 1.0 is over whatever else is missing; "within" only when all is worked out.
  out["status"] = anyOver ? "over" : anyOpen ? "not_evaluated" : "within";
  return finish();
}
}  // namespace sbr::doc
