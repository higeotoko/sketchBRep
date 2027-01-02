#include "sbr/ConstructionWall.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/WallSupport.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/ShadowRegulation.h"  // lane houses6b (C-5): the model's 最高の高さ
#include "sbr/doc/SeismicLoad.h"  // lane wallsafe1: the storeys left out of the weight
#include "sbr/doc/AtticStorage.h"  // docs/lanes/rebarloft.md
#include "sbr/doc/ColumnCheck.h"  // lane oneanswer1: the storeys' columns between their beams
#include "sbr/doc/BeamCheck.h"  // lane colsize: 告示1452号 rows for the 柱の小径 Fc
#include "sbr/FrameBraces.h"    // lane framecheck: the frame's braces under the walls
#include "sbr/PanelContact.h"   // lane outerface1: whether the 面材 lie against the timbers
#include "sbr/PanelWalls.h"     // lane facepanel (M-7): the 面材 against the notice's row
#include "sbr/ConstructionAssist.h"  // lane persona3a (K-04): the model's 見付面積
#include "sbr/doc/Schedules.h"       // lane persona3a (K-04): the model's floor areas
#include "sbr/doc/StructuralChain.h"  // lane structaudit2: the app's own 偏心率 against the person's
#include "sbr/doc/WallLineCheck.h"    // lane structaudit2: a wall's height against its columns
#include "sbr/doc/Porch.h"           // lane lw1: the porches (住宅性能表示の床面積, an option)
#include "sbr/BearingWall.h"         // lane lawsafe1: a 筋かい kind's pattern and section
#include "sbr/LimitText.h"           // lane wallpart1
#include "sbr/ConstructionFrame.h"   // lane lawsafe1: the frame's brace as a member
#include "PrecutTables.h"            // lane gable1: a wall's place by the grid
#include "AreaEvidence.h"            // lane lawsafe1: the storeys' plan extents
#include <Bnd_Box.hxx>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <ctime>
#include <iterator>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <stdexcept>

namespace sbr::embedded {
extern const char* const kTimber_wall_tables[];
extern const unsigned kTimber_wall_tables_parts;
}  // namespace sbr::embedded
namespace sbr::construction {
namespace {
using json = nlohmann::json;
constexpr const char* kVersion = "wall-quantity-1";
void require(bool ok, const std::string& message) {
  if (!ok) throw std::runtime_error("壁量: " + message);
}
void keys(const json& value, const std::set<std::string>& allowed) {
  require(value.is_object(), "objectが必要です");
  for (const auto& [key, unused] : value.items()) {
    (void)unused;
    require(allowed.count(key) != 0, "不明な項目: " + key);
  }
}
void text(const json& value, const char* key) {
  require(value.contains(key) && value.at(key).is_string() && !value.at(key).get<std::string>().empty(),
          std::string(key) + "が必要です");
}
bool number(const json& value, const char* key, bool zero = false) {
  if (!value.contains(key) || value.at(key).is_null()) return false;
  const auto& n = value.at(key);
  require(n.is_number() && std::isfinite(n.get<double>()) && n.get<double>() <= 1e12 &&
              (zero ? n.get<double>() >= 0 : n.get<double>() >= 1e-9),
          std::string(key) + "は有限の" + (zero ? "非負" : "正") + "の値が必要です");
  return true;
}
bool leap(int y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); }
long long day(const std::string& s) {
  require(s.size() == 10 && s[4] == '-' && s[7] == '-', "日付はYYYY-MM-DDで指定します");
  for (int i : {0, 1, 2, 3, 5, 6, 8, 9}) require(s[i] >= '0' && s[i] <= '9', "日付が不正です");
  const int y = std::stoi(s.substr(0, 4)), m = std::stoi(s.substr(5, 2)), d = std::stoi(s.substr(8, 2));
  static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  require(y >= 1900 && m >= 1 && m <= 12 && d >= 1 && d <= days[m - 1] + (m == 2 && leap(y)),
          "日付が不正です");
  long long result = 0;
  for (int a = 1900; a < y; ++a) result += leap(a) ? 366 : 365;
  for (int a = 1; a < m; ++a) result += days[a - 1] + (a == 2 && leap(y));
  return result + d;
}
std::string today() {
  const auto now = std::time(nullptr);
  std::tm utc{};
#ifdef _WIN32
  gmtime_s(&utc, &now);
#else
  gmtime_r(&now, &utc);
#endif
  std::ostringstream out;
  out << std::put_time(&utc, "%Y-%m-%d");
  return out.str();
}
void validateTable(const json& t) {
  if (t.is_null()) return;
  require(t.is_object(), "係数表が不正です");
  for (const auto* k : {"version", "method", "basis", "effective_from", "checked_on", "errata", "normative"})
    text(t, k);
  require(t.at("method") == "jp_post_beam_2025", "未対応の計算方法です");
  require(t.at("normative") == "law" || t.at("normative") == "user", "出典の種別が不正です");
  day(t.at("effective_from"));
  day(t.at("checked_on"));
  const auto& source = t.at("source");
  for (const auto* k : {"name", "version", "date", "url"}) text(source, k);
  day(source.at("date"));
  if (t.contains("earthquake") && !t.at("earthquake").is_null())
    for (const auto* k : {"denominator_cm", "period_per_height_m", "co_normal", "co_designated"})
      require(number(t.at("earthquake"), k), "必要壁量の地震係数が不足しています");
  if (t.contains("wind") && !t.at("wind").is_null()) {
    require(number(t.at("wind"), "normal_cm_m2") && number(t.at("wind"), "special_max_cm_m2"),
            "風の係数が不足しています");
    require(t.at("wind").at("special_max_cm_m2") >= t.at("wind").at("normal_cm_m2"),
            "風の係数の範囲が不正です");
  }
  require(t.contains("entries") && t.at("entries").is_object(), "壁倍率の表が必要です");
  for (const auto& [id, entry] : t.at("entries").items()) {
    require(!id.empty(), "壁仕様IDが必要です");
    text(entry, "name");
    text(entry, "conditions");
    require(number(entry, "ratio") && entry.at("ratio").get<double>() <= 7, "壁倍率は0超7以下です");
    require(entry.contains("brace") && entry.at("brace").is_boolean(), "筋かいの種別が必要です");
    // docs/lanes/smallrules.md (A1-5): a wall of 面材 and 筋かい together: its two parts' ratios. The entry's ratio is
    // their sum, 7 at most (告示1100号 第二第十三号); the N value takes the parts as they are (国住指第147号: 実態上の倍率).
    if (entry.contains("combined")) {
      const json& c = entry.at("combined");
      require(c.is_object() && number(c, "brace") && number(c, "other") && c.at("brace").get<double>() > 0 &&
                  c.at("other").get<double>() > 0,
              "併用の壁（combined）は筋かいの倍率 brace と面材等の倍率 other（どちらも 0 超）です");
      require(entry.at("brace").get<bool>(), "併用の壁（combined）は筋かいの壁（brace: true）です");
      require(std::abs(entry.at("ratio").get<double>() - std::min(7.0, c.at("brace").get<double>() + c.at("other").get<double>())) < 1e-6,
              "併用の壁の倍率（ratio）は、筋かいと面材等の倍率の和（7 を超える時は 7）です");
    }
  }
}
void point(const json& j) {
  require(j.is_array() && j.size() == 2, "区間はXY座標2値（mm）で指定します");
  for (const auto& n : j)
    require(n.is_number() && std::isfinite(n.get<double>()) && std::abs(n.get<double>()) <= 1e9,
            "座標が不正です");
}
std::string quote(const std::string& s) {
  std::string r = "\"";
  for (char c : s) {
    if (c == '"') r += '"';
    r += c;
  }
  return r + '"';
}
struct Wall {
  json result;
  std::string floor, direction;
  double a = 0, b = 0, line = 0;
  bool geometric = false;
  bool semi = false;  // docs/339: 準耐力壁等 (昭和56年告示1100号 第一第十二号, 別表第十)
  double frameHeight = 0, frameBay = 0;  // lane decided1: the frame's braces under it: the highest 横架材上端間 and the least bay
};
// Lane wallpart1: a wall left out of the quantity: its id, where it stands, its specification and why.
json leftOutWall(const json& in, const json& result) {
  json out = {{"id", result.at("id")}, {"reasons", result.at("reasons")}};
  std::string place;
  for (const auto& w : in.at("walls"))
    if (w.at("id") == result.at("id") && w.contains("bearing_wall")) {
      const std::string from = w.at("bearing_wall").value("from", std::string()), to = w.at("bearing_wall").value("to", std::string());
      if (!from.empty() && !to.empty()) place = from + "〜" + to;
    }
  if (result.contains("place")) place = result.at("place").get<std::string>();  // lane wallmove1
  if (place.empty() && result.contains("start") && result.contains("end")) {
    const auto at = [](const json& p) {
      return "(" + std::to_string(std::llround(p.at(0).get<double>())) + ", " + std::to_string(std::llround(p.at(1).get<double>())) + ")";
    };
    place = at(result.at("start")) + "〜" + at(result.at("end"));
  }
  if (place.empty()) place = "位置が決まりません";
  out["place"] = place;
  out["spec"] = result.at("spec");
  std::string why;
  for (const auto& r : result.at("reasons")) why += (why.empty() ? "" : "、") + r.get<std::string>();
  out["text"] = result.at("id").get<std::string>() + "（" + place + "）：" + why;
  return out;
}
// 「X1〜X2・Y1」: from one end to the other along the wall, and its line.
std::string placeOf(const doc::Document& d, const Wall& w) {
  std::string part[2][2];
  for (int k = 0; k < 2; ++k) {
    const json& p = w.result.at(k == 0 ? "start" : "end");
    const std::string at = doc::gridPlace(d, p.at(0).get<double>(), p.at(1).get<double>());
    const auto dot = at.find("・");
    if (dot == std::string::npos) return at;
    part[k][0] = at.substr(0, dot), part[k][1] = at.substr(dot + std::string("・").size());
  }
  return w.direction == "X" ? part[0][0] + "〜" + part[1][0] + "・" + part[0][1] : part[0][0] + "・" + part[0][1] + "〜" + part[1][1];
}
// Lane wallmove1: the walls the drawn walls no longer hold (moved, deleted, shorter, an opening put in), for the notices and the
// one step that puts them right (fit_bearing_walls).
json wallsOffOf(const doc::Document& d, const json& in, const std::vector<Wall>& walls) {
  json off = json::array();
  for (const auto& w : walls) {
    const char* kind = w.result.contains("no_drawn_wall") ? "no_wall" : w.result.contains("through_opening") || w.result.contains("panel_opening") ? "opening" : nullptr;
    if (!kind || !w.result.contains("start") || !w.result.contains("end")) continue;
    const std::string place = placeOf(d, w), why = w.result.contains("no_drawn_wall") ? w.result.at("no_drawn_wall").get<std::string>()
                                                   : "耐力壁の区間に開口（" + w.result.at(w.result.contains("through_opening") ? "through_opening" : "panel_opening").get<std::string>() + "）があります";
    std::string name = w.floor;
    for (const auto& f : in.at("floors"))
      if (f.value("id", std::string()) == w.floor) name = f.value("name", w.floor);
    off.push_back({{"id", w.result.at("id")}, {"kind", kind}, {"floor", w.floor}, {"name", name}, {"direction", w.direction}, {"place", place}, {"reason", why},
                   {"text", name + " " + w.direction + " 方向の耐力壁 " + w.result.at("id").get<std::string>() + "（" + place + "）：" + why}});
  }
  return off;
}
// The walls of one storey and direction left out, in their order.
json leftOutOf(const json& in, const std::vector<Wall>& walls, const json& floor, const std::string& direction) {
  json out = json::array();
  for (const auto& w : walls)
    if (w.floor == floor && w.direction == direction && w.result.at("effective_m").is_null()) out.push_back(leftOutWall(in, w.result));
  return out;
}
std::string leftOutList(const json& left) {
  std::string text = "数えていない壁：";
  for (std::size_t i = 0; i < left.size(); ++i) text += (i ? "／" : "") + left[i].at("text").get<std::string>();
  return text;
}
// Lane gable1 (docs/lanes/gable1.md): the single braces (片掛け) that all lean one way in a storey and direction, or on one line of it
// (told by the line only where the storey's others lean the other way). A notice for the designer, 要確認: no row's status changes.
json braceNoticesOf(const doc::Document& d, const json& in, const std::vector<Wall>& walls) {
  struct One {
    const Wall* wall;
    std::string place;
    bool up;  // its upper end is to the larger X / Y
  };
  json out = json::array();
  for (const auto& f : in.value("floors", json::array())) {
    if (!f.is_object() || !f.contains("id")) continue;
    const std::string floor = f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump();
    for (const std::string direction : {"X", "Y"}) {
      std::vector<One> all;
      for (const Wall& w : walls)
        if (w.floor == floor && w.direction == direction && w.result.contains("brace_upper_end") && w.result.contains("start") && w.result.contains("end") && w.result.value("reasons", json::array()).empty())
          all.push_back({&w, placeOf(d, w), w.result.at("brace_upper_end").get<std::string>()[0] == '+'});
      std::stable_sort(all.begin(), all.end(), [](const One& l, const One& r) {
        return std::abs(l.wall->line - r.wall->line) > 60 ? l.wall->line < r.wall->line : l.wall->a < r.wall->a;
      });
      const auto tell = [&](const std::vector<One>& group, bool storey) {
        if (group.size() < 2 || std::any_of(group.begin(), group.end(), [&](const One& o) { return o.up != group.front().up; })) return;
        const auto words = [](const std::vector<std::string>& places) {
          std::string text;
          for (std::size_t i = 0; i < places.size() && i < 8; ++i) text += (i ? "、" : "") + places[i];
          return places.size() > 8 ? text + " ほか " + std::to_string(places.size() - 8) + " 枚" : text;
        };
        json ids = json::array(), turn = json::array();
        std::vector<std::string> places, turnPlaces;
        for (std::size_t i = 0; i < group.size(); ++i) {
          ids.push_back(group[i].wall->result.at("id")), places.push_back(group[i].place);
          if (i % 2) turn.push_back(group[i].wall->result.at("id")), turnPlaces.push_back(group[i].place);  // every other one, along each line
        }
        const std::string name = f.value("name", floor), fix = "案：" + words(turnPlaces) + " の向きを替えると " + std::to_string(group.size() - turn.size()) + " 枚と " +
                                                              std::to_string(turn.size()) + " 枚に分かれます（替えたら柱頭・柱脚の金物を見直す）";
        const std::string head = "要確認：" + name + " " + direction + " 方向の" + (storey ? "片筋かい " : "同じ通りの片筋かい ") + std::to_string(group.size()) + " 枚" +
                                 (storey ? "" : "（" + words(places) + "）") + "が、すべて同じ向きです（上の端が " + direction + " の" + (group.front().up ? "大きい" : "小さい") +
                                 "側）。設計の注意で、条文による判定ではありません。";
        const std::string text = head + "片筋かいは押される向きで効き方が変わります（壁量の合否は変えていません）。" + fix;
        json row = {{"status", "要確認"}, {"scope", storey ? "storey" : "line"}, {"floor", floor}, {"name", name}, {"direction", direction},
                    {"upper_end", std::string(group.front().up ? "+" : "-") + direction}, {"walls", ids}, {"text", text}, {"sheet_text", head},
                    {"basis", "設計の注意（条文・告示を根拠にした判定ではありません）"}, {"proposal", {{"turn_walls", turn}, {"text", fix}}}};
        if (!storey) row["line_mm"] = group.front().wall->line;
        out.push_back(std::move(row));
      };
      if (std::all_of(all.begin(), all.end(), [&](const One& o) { return o.up == all.front().up; })) {
        tell(all, true);
        continue;
      }
      for (std::size_t i = 0; i < all.size();) {
        std::size_t to = i + 1;
        while (to < all.size() && std::abs(all[to].wall->line - all[i].wall->line) <= 60) ++to;
        tell({all.begin() + static_cast<std::ptrdiff_t>(i), all.begin() + static_cast<std::ptrdiff_t>(to)}, false);
        i = to;
      }
    }
  }
  return out;
}
// Lane outerface1 (docs/lanes/outerface1.md): the 面材の耐力壁 whose sheets do not touch some of the timbers they are nailed to (a 105 column
// between 120 横架材: 7.5 mm), a row a storey and direction. 要確認 in words only: how the walls are counted is as it was.
json panelContactNoticesOf(const doc::Document& d, const json& in, const std::vector<Wall>& walls) {
  json out = json::array();
  const std::vector<PanelGap> gaps = panelGaps(d);
  if (gaps.empty()) return out;
  for (const auto& f : in.value("floors", json::array())) {
    if (!f.is_object() || !f.contains("id")) continue;
    const std::string floor = f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump();
    for (const std::string direction : {"X", "Y"}) {
      std::vector<PanelGap> here;
      json ids = json::array(), members = json::array(), rows = json::array();
      std::string places;
      int counted = 0;
      double most = 0;
      for (const Wall& w : walls) {
        if (w.floor != floor || w.direction != direction || !w.result.contains("start") || !w.result.contains("end")) continue;
        const std::string id = w.result.at("id").get<std::string>();
        std::vector<PanelGap> own;
        std::copy_if(gaps.begin(), gaps.end(), std::back_inserter(own), [&](const PanelGap& g) { return g.wall == id; });
        if (own.empty()) continue;
        ids.push_back(id);
        if (ids.size() <= 8) places += (places.empty() ? "" : "、") + placeOf(d, w);
        if (w.result.value("reasons", json::array()).empty()) ++counted;
        double wallMost = 0;
        for (const PanelGap& g : own) wallMost = std::max(wallMost, g.gap);
        rows.push_back({{"wall", id}, {"place", placeOf(d, w)}, {"max_gap_mm", std::round(wallMost * 100) / 100}, {"text", panelGapWords(own)}});
        most = std::max(most, wallMost);
        here.insert(here.end(), own.begin(), own.end());
      }
      if (ids.empty()) continue;
      if (ids.size() > 8) places += " ほか " + std::to_string(ids.size() - 8) + " 枚";
      std::set<std::string> told;
      for (const PanelGap& g : here)
        if (told.insert(g.member).second) members.push_back({{"id", g.member}, {"role", g.role}, {"gap_mm", std::round(g.gap * 100) / 100}});
      const std::string name = f.value("name", floor);
      const std::string head = "要確認：" + name + " " + direction + " 方向の面材の耐力壁 " + std::to_string(ids.size()) + " 枚（" + places + "）で、面材の裏が" +
                               panelGapWords(here) + "離れています。告示1100号 第一の壁は、柱・間柱と横架材の片面に面材を打ち付けた壁です。";
      const std::string how = counted > 0 ? "壁量・四分割・N値には、今までどおり数えています（数えてよいかは未確定。設計者が確認検査機関に確かめます）。"
                                          : "この壁は、ほかの訳で壁量に数えていません。";
      out.push_back({{"status", "要確認"}, {"floor", floor}, {"name", name}, {"direction", direction}, {"walls", ids}, {"per_wall", rows},
                     {"max_gap_mm", std::round(most * 100) / 100}, {"members", members}, {"counted_walls", counted}, {"text", head + how + panelGapRemedy() + "。"},
                     {"sheet_text", head + how}, {"basis", kPanelContactBasis}});
    }
  }
  return out;
}
// 四分割法 (wall balance), after 平成12年建設省告示第1352号 (MLIT consolidated text, rev. 2007),
// moved into 昭和56年建設省告示第1100号 第四 from 2025-04-01. Per storey and direction: the two side
// parts (outer quarters of the plan, measured across the direction), existing = sum of wall length x
// reduced ratio (alpha-h applies, MLIT material), required = side-part floor area x the storey's
// earthquake requirement per floor area (Lw, which replaced 令46条4項 表2). Storeys are counted per
// side part: a part without (or with only part of) the upper floor over it needs a one-storey Lw that
// the inputs do not give, so it is not evaluated. Pass: both 壁量充足率 > 1, or 壁率比 >= 0.5.
// blockers: reasons that leave the whole calculation unevaluated (table not in force on the
// date, another frame, no basis for the inputs). They hold for this comparison as well.
// Lane structaudit2: the app's own 偏心率 (the chapter 鉛直構面 with the forces and the weights of the chapters before it), to hold the person's
// against. That chapter asks this wall calculation for its walls: while it does (ownRatiosAsked) the person's 偏心率 is not looked at again.
thread_local bool ownRatiosAsked = false;
std::map<std::pair<std::string, std::string>, double> ownEccentricity(const doc::Document& d, const json& in) {
  std::map<std::pair<std::string, std::string>, double> out;
  struct Asked {
    Asked() { ownRatiosAsked = true; }
    ~Asked() { ownRatiosAsked = false; }
  } asked;
  json answer;
  if (json::parse(normalizeWallInputs(d.settings().wallCalculation)) == in) answer = json::parse(doc::chainAnswer(d, "wall_lines"), nullptr, false);
  else {  // the screen's inputs, not yet the document's
    doc::Document with = d;
    with.settings().wallCalculation = in.dump();
    answer = json::parse(doc::chainAnswer(with, "wall_lines"), nullptr, false);
  }
  if (!answer.is_object() || !answer.contains("storeys")) return out;
  for (const auto& s : answer.at("storeys"))
    for (const auto& r : s.at("directions"))
      if (r.contains("eccentricity") && r.at("eccentricity").is_number())
        out[{s.at("floor").get<std::string>(), r.at("direction").get<std::string>()}] = r.at("eccentricity").get<double>();
  return out;
}
json quarterBalance(const doc::Document& d, const json& in, const json& rows, const std::vector<Wall>& walls,
                    const std::vector<std::string>& blockers, const std::vector<doc::AtticWallShare>& attics,
                    const std::vector<double>& modelAreas, const std::vector<std::string>& modelLevels) {
  const auto atticInput = doc::atticStoragesOf(d);
  const auto& storages = atticInput.items;
  // 告示1100号 第四 一号の読み（docs/lanes/rebarloft.md）：既定は掛かる分だけ（オーナー 2026-12-05）、whole は字のまま。
  const bool wholeA = atticInput.sideParts == "whole";
  json out = json::array();
  const auto& floors = in.at("floors");
  // Lane wallrates: 告示1100号 第四 ただし書き (令6国交告447号 新旧対照表 p.11, read 2026-12-17): 「令第八十二条の六第二号ロに
  // 定めるところにより構造計算を行い、各階につき、張り間方向及び桁行方向の偏心率が〇・三以下であることを確認した場合においては、
  // この限りでない」. The person's calculation (eccentricity {checked, basis, rows
  // [{floor, direction, ratio}]}); every storey both ways at 0.3 or less, else the side parts as before (told why).
  std::map<std::pair<std::string, std::string>, double> eccentricity;
  std::string eccentricityBasis, eccentricityMissing, eccentricityAgainst, eccentricityAlone;  // lane structaudit2: the last two, the app's own
  bool exempt = false;
  if (in.contains("eccentricity") && in.at("eccentricity").value("checked", false)) {
    const json& e = in.at("eccentricity");
    eccentricityBasis = e.value("basis", std::string());
    for (const auto& r : e.value("rows", json::array()))
      eccentricity[{r.at("floor").get<std::string>(), r.at("direction").get<std::string>()}] = r.at("ratio").get<double>();
    for (const auto& f : floors)
      for (const std::string direction : {"X", "Y"}) {
        const std::string name = f.value("name", f.at("id").get<std::string>()) + " " + direction;
        const auto it = eccentricity.find({f.at("id").get<std::string>(), direction});
        char text[96];
        if (it == eccentricity.end())
          eccentricityMissing += (eccentricityMissing.empty() ? "" : "、") + name + " の偏心率がありません";
        else if (it->second > 0.3 + 1e-10) {
          std::snprintf(text, sizeof text, " の偏心率 %.3g が 0.3 を超えます", it->second);
          eccentricityMissing += (eccentricityMissing.empty() ? "" : "、") + name + text;
        }
      }
    exempt = eccentricityMissing.empty();
    // Lane structaudit2: not on the person's word where the app's own 偏心率 says otherwise: over 0.3, or more than 0.02 over the person's.
    if (exempt && !ownRatiosAsked) {
      const auto own = ownEccentricity(d, in);
      for (const auto& f : floors)
        for (const std::string direction : {"X", "Y"}) {
          const std::string id = f.at("id").get<std::string>(), name = f.value("name", id) + " " + direction;
          const auto it = own.find({id, direction});
          if (it == own.end()) {
            eccentricityAlone += (eccentricityAlone.empty() ? "" : "、") + name;
            continue;
          }
          const double mine = eccentricity.at({id, direction});
          if (it->second <= 0.3 + 1e-9 && mine >= it->second - 0.02 - 1e-9) continue;
          char text[128];
          std::snprintf(text, sizeof text, "（入力 %.3f、アプリの計算 %.3f）", mine, it->second);
          eccentricityAgainst += (eccentricityAgainst.empty() ? "" : "、") + name + text;
        }
      if (!eccentricityAgainst.empty()) exempt = false;
    }
  }
  auto rect = [](const json& f) -> std::optional<std::array<double, 4>> {
    if (!f.contains("plan")) return std::nullopt;
    const auto& p = f.at("plan");
    return std::array<double, 4>{p.at("x")[0].get<double>(), p.at("x")[1].get<double>(), p.at("y")[0].get<double>(),
                                 p.at("y")[1].get<double>()};
  };
  for (std::size_t i = 0; i < floors.size(); ++i) {
    const auto& f = floors[i];
    // Lane wallsfirst2: a storey's floor area: the value given, else the model's 法の床面積, as the storeys' Lw takes it (the guide
    // says to leave area_m2 out; the 下屋 then lacked its area). Rounded to 0.01 m2 as those are.
    const auto areaOf = [&](std::size_t at) -> std::optional<double> {
      if (at >= floors.size()) return std::nullopt;
      const json& of = floors[at];
      if (of.contains("area_m2") && of.at("area_m2").is_number()) return of.at("area_m2").get<double>();
      if (at < modelAreas.size() && modelAreas[at] > 0) return modelAreas[at];
      return std::nullopt;
    };
    for (const std::string direction : {"X", "Y"}) {
      json row = {{"floor", f.at("id")}, {"name", f.value("name", f.at("id"))}, {"direction", direction},
                  {"strips", json::array()}, {"wall_ratio", nullptr}, {"status", "not_evaluated"},
                  {"reasons", json::array()}};
      auto reason = [&](const std::string& s) { row["reasons"].push_back(s); };
      for (const auto& blocker : blockers) reason(blocker);
      const json* q = nullptr;
      for (const auto& r : rows)
        if (r.at("floor") == f.at("id") && r.at("direction") == direction) q = &r;
      const auto plan = rect(f);
      if (!plan) reason("この階の平面の範囲（plan）が未入力です");
      double lw = 0;
      if (!q || !q->contains("earthquake_cm_m2")) reason("この階の床面積あたりの必要壁量（地震）が未評価です");
      else lw = q->at("earthquake_cm_m2").get<double>();
      if (!f.value("walls_complete", false)) reason("耐力壁の入力完了が未確認です");
      // Lane houses6a (the owner, 2026-12-26): with walls not counted, only 「both side parts over 1」 by the walls counted is a pass
      // (more wall in either part keeps it so). The 壁率比 may come out under 0.5 with them: not judged by it.
      constexpr const char* kUncounted = "未評価の耐力壁があります（壁量の内訳参照）";
      json uncounted = json::array();
      for (const auto& w : walls)
        if (w.floor == f.at("id") && w.direction == direction && w.result.at("effective_m").is_null())
          uncounted.push_back(w.result.at("id"));
      if (plan) {
        const auto [x0, x1, y0, y1] = *plan;
        // X-direction walls resist along X: their side parts are the quarters at both Y ends.
        const bool alongX = direction == "X";
        const double lo = alongX ? y0 : x0, hi = alongX ? y1 : x1, quarter = (hi - lo) / 4;
        const json* upper = i + 1 < floors.size() ? &floors[i + 1] : nullptr;
        const auto upperPlan = upper ? rect(*upper) : std::nullopt;
        // docs/lanes/permit-gaps.md: the single-storey value of a 下屋 (審査マニュアル p.99 図3-18) by the same formula as
        // the storeys' (告示1100号 第三第1項第1号 Lw = Ai·Co·Σwi/(0.0196·Afi)), the lean-to taken as a one-storey building:
        // Ai = 1 (昭和55年告示1793号 第三: α = 1), Σw its own load (lean_to_weight_kn, given like weight_kn), Af its floor
        // area (lean_to_area_m2, else this floor's area less the upper floor's). A value given by hand (lean_to_cm_m2) wins.
        std::optional<double> leanLw;
        std::string leanBasis, leanMissing;
        if (f.contains("lean_to_cm_m2") && f.at("lean_to_cm_m2").is_number() && f.at("lean_to_cm_m2").get<double>() > 0) {
          leanLw = f.at("lean_to_cm_m2").get<double>();
          const std::string from = f.contains("lean_to_source") && f.at("lean_to_source").is_string() ? f.at("lean_to_source").get<std::string>() : std::string();
          leanBasis = "下屋（上の階が載らない側端部分）：平屋としての値（入力の値。出典：" + (from.empty() ? std::string("未入力") : from) +
                      "。確認申請・審査マニュアル p.99 図3-18）";
          // docs/lanes/smallfix4.md (A1-9): the sum from the model still shown beside it (stage 7's 下屋の重さ row says
          // the value given is used); only where the upper floor does not cover this one.
          if (upper && upperPlan) {
            const bool covered = (*upperPlan)[0] <= x0 + 1 && (*upperPlan)[1] >= x1 - 1 && (*upperPlan)[2] <= y0 + 1 &&
                                 (*upperPlan)[3] >= y1 - 1;
            double area = 0;
            if (f.contains("lean_to_area_m2") && f.at("lean_to_area_m2").is_number()) area = f.at("lean_to_area_m2").get<double>();
            else if (const auto here = areaOf(i), over = areaOf(i + 1); here && over)
              area = *here - *over;
            if (!covered) row["lean_to_load"] = json::parse(doc::leanToLoad(d, upperPlan, area));
          }
        } else if (upper) {
          const json table = in.value("table_snapshot", json());
          const json eq = table.is_object() ? table.value("earthquake", json()) : json();
          double leanArea = 0;
          std::string areaBasis;
          if (f.contains("lean_to_area_m2") && f.at("lean_to_area_m2").is_number() && f.at("lean_to_area_m2").get<double>() > 0) {
            leanArea = f.at("lean_to_area_m2").get<double>();
            areaBasis = "入力の値（下屋の床面積）";  // lane drawreview7: the field's own name was printed
          } else if (const auto hereArea = areaOf(i), overArea = areaOf(i + 1); hereArea && overArea) {
            leanArea = *hereArea - *overArea;
            char text[160];
            // Lane mockreview3: 79.498, as the 求積図 (79.50 was not the 79.49 of the other sheets).
            const double here = *hereArea, over = *overArea;
            const auto places = [](double v) { return std::abs(v * 100 - std::round(v * 100)) > 1e-4 ? 3 : 2; };
            std::snprintf(text, sizeof text, "この階の床面積 %.*fm² − 上の階の床面積 %.*fm²", places(here), here, places(over), over);
            areaBasis = text;
          }
          const bool weight = f.contains("lean_to_weight_kn") && f.at("lean_to_weight_kn").is_number() &&
                              f.at("lean_to_weight_kn").get<double>() > 0;
          // Lane loads: the weight worked out from the model (令第84条's rows x the roof's, ceiling's and walls' areas,
          // Loads.h). The person's value comes first; both are shown. Not worked out: what is missing is named.
          // Only where the upper floor does not cover this one (a storey with no lean-to has nothing to sum).
          const bool covered = upperPlan && (*upperPlan)[0] <= x0 + 1 && (*upperPlan)[1] >= x1 - 1 && (*upperPlan)[2] <= y0 + 1 &&
                               (*upperPlan)[3] >= y1 - 1;
          const json model = covered ? json{{"status", "not_evaluated"}, {"missing", json::array({"下屋がありません（上の階がこの階の全体に載っています）"})}}
                                     : json::parse(doc::leanToLoad(d, upperPlan, leanArea));
          if (!covered) row["lean_to_load"] = model;
          const bool modelled = model.value("status", std::string()) == "ok";
          std::string modelMissing;
          for (const auto& m : model.value("missing", json::array()))
            modelMissing += (modelMissing.empty() ? "" : "、") + m.get<std::string>();
          const std::string modelText =
              modelled ? "モデルからの積み上げ " + model.value("text", std::string()) + "（" + model.value("not_included", std::string()) + "）"
                       : "モデルからの積み上げは未評価（足りない物：" + modelMissing + "。" + model.value("how", std::string()) + "）";
          double leanWeight = 0;
          std::string weightBasis;
          if (weight) {
            leanWeight = f.at("lean_to_weight_kn").get<double>();
            weightBasis = "Σw は入力の値 lean_to_weight_kn（人が入れた値を先に使う）。" + modelText;
          } else if (modelled) {
            leanWeight = model.at("weight_kn").get<double>();
            weightBasis = "Σw は" + modelText + "。令第84条の表の値 × 面積（内訳は「下屋の重さ」の行）";
          }
          if (leanWeight <= 0)
            leanMissing = "下屋の重さ（平屋として負担する固定荷重と積載荷重の和 kN、lean_to_weight_kn）。" + modelText;
          else if (leanArea <= 0)
            leanMissing = "下屋の床面積（lean_to_area_m2。この階と上の階の床面積から出ない）";
          else if (eq.is_null() || !in.contains("co_designated") || !in.at("co_designated").is_boolean())
            leanMissing = "必要壁量の地震係数表・C0区域指定";
          else {
            const double co = eq.at(in.at("co_designated").get<bool>() ? "co_designated" : "co_normal").get<double>();
            const double w = leanWeight;
            leanLw = co * w / (eq.at("denominator_cm").get<double>() * leanArea);
            char text[400];
            std::snprintf(text, sizeof text,
                          "下屋：平屋として Lw = Ai·Co·Σw/(0.0196·Af) = 1×%.2f×%.1fkN/(%.4f×%.2fm²) = %.1fcm/m²（Ai = 1 は平屋。"
                          "Af は %s。告示1100号 第三・審査マニュアル p.99 図3-18）",
                          co, w, eq.at("denominator_cm").get<double>(), leanArea, *leanLw, areaBasis.c_str());
            leanBasis = std::string(text) + "\n　" + weightBasis;
          }
        }
        std::vector<double> ratios;
        bool evaluable = row["reasons"].empty();
        // Lane houses6a: a floor less than the plan's rectangle (an L, a 吹抜け): the side parts' floor areas from the model's floor
        // (the rectangle's quarter was written on the sheets, twice the need of an L's narrow end). Only where the plan and the
        // floor area of the inputs are the model's; else as before.
        std::array<double, 2> fromModel{-1.0, -1.0};
        const double planM2 = (x1 - x0) * (y1 - y0) / 1e6;
        const double storeyM2 = i < modelAreas.size() ? modelAreas[i] : -1.0;
        if (!f.contains("side_areas_m2") && i < modelLevels.size() && !modelLevels[i].empty() && storeyM2 > 0 &&
            storeyM2 < planM2 - std::max(0.5, planM2 * 0.01) &&
            (!number(f, "area_m2") || std::abs(f.at("area_m2").get<double>() - storeyM2) <= std::max(0.05, storeyM2 * 0.01)) &&
            std::abs(doc::detail::legalFloorWithin(d, modelLevels[i], {x0 - 100, x1 + 100, y0 - 100, y1 + 100}) / 1e6 - storeyM2) < 0.02) {
          for (int side = 0; side < 2; ++side) {
            const double a = side == 0 ? lo : hi - quarter, b = side == 0 ? lo + quarter : hi;
            fromModel[side] = doc::detail::legalFloorWithin(d, modelLevels[i], alongX ? std::array<double, 4>{x0, x1, a, b}
                                                                                      : std::array<double, 4>{a, b, y0, y1}) / 1e6;
          }
        }
        const bool sidesKnown = fromModel[0] > 0 && fromModel[1] > 0;
        for (int side = 0; side < 2; ++side) {
          const double a = side == 0 ? lo : hi - quarter, b = side == 0 ? lo + quarter : hi;
          const std::array<double, 4> strip = alongX ? std::array<double, 4>{x0, x1, a, b}
                                                     : std::array<double, 4>{a, b, y0, y1};
          json s = {{"side", side == 0 ? "low" : "high"},
                    {"rect", {{strip[0], strip[2]}, {strip[1], strip[3]}}},
                    {"area_m2", (strip[1] - strip[0]) * (strip[3] - strip[2]) / 1e6},
                    {"required_m", nullptr}, {"existing_m", nullptr}, {"ratio", nullptr}};
          // docs/lanes/struct2 (A1-9): the side part's floor area with its ground (区画と式) for the side-part plan.
          {
            char basis[400];
            std::snprintf(basis, sizeof basis, "%.3fm×%.3fm=%.2fm²（平面の範囲の%s1/4：X %.0f〜%.0f、Y %.0f〜%.0f mm）",
                          (strip[1] - strip[0]) / 1000, (strip[3] - strip[2]) / 1000,
                          (strip[1] - strip[0]) * (strip[3] - strip[2]) / 1e6,
                          alongX ? (side == 0 ? "Y の小さい側の" : "Y の大きい側の") : (side == 0 ? "X の小さい側の" : "X の大きい側の"),
                          strip[0], strip[1], strip[2], strip[3]);
            s["area_basis"] = basis;
          }
          if (sidesKnown) {
            s["area_m2"] = fromModel[side];
            char basis[400];
            std::snprintf(basis, sizeof basis, "%.2fm²（モデルの床のうち、平面の範囲の%s1/4 に入る分：X %.0f〜%.0f、Y %.0f〜%.0f mm）", fromModel[side],
                          alongX ? (side == 0 ? "Y の小さい側の" : "Y の大きい側の") : (side == 0 ? "X の小さい側の" : "X の大きい側の"),
                          strip[0], strip[1], strip[2], strip[3]);
            s["area_basis"] = basis;
          }
          if (f.contains("side_areas_m2")) {
            s["area_m2"] = f.at("side_areas_m2").at(direction)[side];
            char basis[240];
            std::snprintf(basis, sizeof basis, "%.2fm²（入力の値 side_areas_m2。区画は平面の範囲の端から1/4）", s["area_m2"].get<double>());
            s["area_basis"] = basis;
          }
          // Lane rebarloft (docs/lanes/rebarloft.md): 告示1100号 第四 一号: the side part's floor area with the 小屋裏面積 of
          // the attic storages over it (this storey's or an upper one's), each by the part of its outline in the side part.
          {
            double attic = 0;
            std::string words;
            for (const auto& share : attics) {
              if (share.floor < static_cast<int>(i) || share.a <= 0 || share.item >= storages.size()) continue;
              const double whole = storages[share.item].areaM2();
              const double inside = whole > 0 ? doc::atticAreaIn(storages[share.item], strip[0], strip[1], strip[2], strip[3]) : 0.0;
              if (!wholeA && inside <= 1e-9) continue;
              const double part = wholeA ? share.a : share.a * inside / whole;
              attic += part;
              char text[200];
              if (wholeA)
                std::snprintf(text, sizeof text, "%s の小屋裏面積 %.2fm²（階全体の a：字のままの読み）", storages[share.item].name.c_str(), share.a);
              else
                std::snprintf(text, sizeof text, "%s の小屋裏面積 %.2fm² × 側端部分に掛かる %.2f/%.2fm² = %.2fm²", storages[share.item].name.c_str(),
                              share.a, inside, whole, part);
              words += (words.empty() ? "" : "、") + std::string(text);
            }
            if (attic > 0) {
              s["attic_m2"] = attic;
              s["area_m2"] = s["area_m2"].get<double>() + attic;
              s["area_basis"] = s["area_basis"].get<std::string>() + "＋小屋裏面積（告示1100号 第四 一号）：" + words;
            }
          }
          // Storeys counted per side part: the upper floor must cover this part entirely.
          if (upper) {
            if (!upperPlan) {
              evaluable = false;
              reason("上の階の平面の範囲（plan）が未入力です");
            } else {
              const auto& u = *upperPlan;
              const double cover = std::max(0.0, std::min(u[1], strip[1]) - std::max(u[0], strip[0])) *
                                   std::max(0.0, std::min(u[3], strip[3]) - std::max(u[2], strip[2]));
              const double whole = (strip[1] - strip[0]) * (strip[3] - strip[2]);
              s["upper_floor"] = cover >= whole - 1 ? "full" : cover <= 1 ? "none" : "partial";
              // docs/393 (A1-9): a 下屋 needs the single-storey value given (lean_to_cm_m2).
              if (s["upper_floor"] == "none" && !leanLw) {
                evaluable = false;
                reason("上の階が載っていない側端部分（下屋）は、平屋として必要壁量を計算します（審査マニュアル p.99 図3-18）。足りない物：" +
                       leanMissing + "。壁量の画面の階の表の「下屋の重さ kN」に入れます（平屋としての値 cm/m² を直に入れても良い）");
              }
            }
          }
          double existing = 0;
          const bool semiChecked = in.value("semi_brittle_checked", false);
          for (const auto& w : walls)
            if (w.floor == f.at("id") && w.direction == direction && w.geometric && w.line >= a - 1 &&
                w.line <= b + 1 && !w.result.at("effective_m").is_null() && (!w.semi || semiChecked))
              existing += w.result.at("effective_m").get<double>();
          s["existing_m"] = existing;
          // docs/393 (A1-9): MLIT's review manual (第3版 p.99, 図3-18): a side part with no storey on it (a 下屋, also when
          // the upper storey's outer wall stands on the quarter line) takes the single-storey value; with the upper storey
          // over any of it, this storey's value (the ground storey of a two-storey building).
          double sideLw = lw;
          if (s.contains("upper_floor") && s["upper_floor"] == "none") {
            sideLw = leanLw ? *leanLw : 0.0;
            s["lw_basis"] = leanLw ? leanBasis : "下屋：平屋としての値が出ない（" + leanMissing + "）";
          } else if (s.contains("upper_floor") && s["upper_floor"] == "partial") {
            s["lw_basis"] = "一部に上の階：この階（2階建ての1階）の値（審査マニュアル p.99 図3-18）";
          }
          s["lw_cm_m2"] = sideLw;
          if (sideLw > 0) {
            const double required = s["area_m2"].get<double>() * sideLw / 100;
            s["required_m"] = required;
            char basis[240];
            std::snprintf(basis, sizeof basis, "%.2fm²×%.2fcm/m²÷100=%.2fm", s["area_m2"].get<double>(), sideLw, required);
            s["required_basis"] = basis;
            if (required > 0) {
              s["ratio"] = existing / required;
              ratios.push_back(existing / required);
            }
          }
          row["strips"].push_back(s);
        }
        if (evaluable && ratios.size() == 2) {
          const double small = std::min(ratios[0], ratios[1]), large = std::max(ratios[0], ratios[1]);
          row["wall_ratio"] = large > 0 ? small / large : 0.0;
          // Same comparison tolerance as the wall quantity (1e-10): rounding must not turn an
          // exact 1.0 into "over 1" or an exact 0.5 into "under 0.5".
          constexpr double eps = 1e-10;
          const bool bothOver = ratios[0] > 1 + eps && ratios[1] > 1 + eps;
          // Lane lawsafe1 / structaudit2: the side parts are the quarters of the plan's rectangle. With a floor area less than the
          // rectangle's (an L, a 吹抜け) a side part may be less than its quarter: its 充足率 comes out too small, which can bring the two
          // together (告示1100号 第四 一号: 「側端部分」 is of the 各階の床). 「both over 1」 holds with too large an area; the 壁率比
          // only when it stays 0.5 or more wherever the missing area is.
          const double rectM2 = (x1 - x0) * (y1 - y0) / 1e6;
          const double floorM2 = number(f, "area_m2") ? f.at("area_m2").get<double>() : i < modelAreas.size() ? modelAreas[i] : -1.0;
          const bool notRect = !f.contains("side_areas_m2") && !sidesKnown && floorM2 > 0 && floorM2 < rectM2 - std::max(0.5, rectM2 * 0.01);
          const bool enough = bothOver || row["wall_ratio"].get<double>() >= .5 - eps;
          bool sure = bothOver || !notRect;
          if (!sure && enough) {
            sure = true;
            for (std::size_t k = 0; k < 2; ++k) {
              const double part = row["strips"][k]["area_m2"].get<double>(), lost = rectM2 - floorM2;
              const double most = part - lost > 1e-9 ? ratios[k] * part / (part - lost) : ratios[k] > 0 ? 1e300 : 0.0;
              sure = sure && ratios[1 - k] >= .5 * most - eps;
            }
          }
          if (!uncounted.empty() && !bothOver) {
            row["wall_ratio"] = nullptr;  // the reason below
          } else if (!sure) {
            row["wall_ratio"] = nullptr;
            reason("床面積が平面の範囲の長方形より小さいので（L 字・吹抜けなど）、側端部分の床面積が長方形の 1/4 では決まりません。側端部分の床面積（side_areas_m2）を入れます");
          } else {
            row["status"] = enough ? "pass" : "fail";
            row["comparison_tolerance"] = eps;
            row["basis"] = bothOver ? "両側端の壁量充足率が1を超える" : "壁率比が0.5以上か";
            if (!uncounted.empty())
              row["uncounted_walls"] = {{"ids", uncounted}, {"reasons", json::array({kUncounted})},
                                        {"text", "数えていない耐力壁（未評価）が " + std::to_string(uncounted.size()) +
                                                     " か所あります。それを 0 として、残りの壁だけで両側端の壁量充足率が1を超えます（N値は別に見ます）"}};
          }
        }
      }
      if (!uncounted.empty() && !row.contains("uncounted_walls")) {
        if (row["reasons"].empty()) row["to_confirm"] = true;  // lane wallpart1: 要確認, where only these walls are open
        reason(kUncounted);
      }
      // Lane wallrates: 第四 ただし書き (偏心率 0.3 以下): the side parts stay as information, the rule does not apply.
      if (exempt) {
        const double ratio = eccentricity.at({f.at("id").get<std::string>(), direction});
        char text[64];
        std::snprintf(text, sizeof text, "%.3g", ratio);
        row["exempt"] = {{"by", "eccentricity"}, {"ratio", ratio}, {"basis", eccentricityBasis},
                         {"status_without", row.at("status")}, {"reasons_without", row.at("reasons")}};
        row["status"] = "pass";
        row["reasons"] = json::array();
        row.erase("uncounted_walls");
        row.erase("to_confirm");
        row["basis"] = std::string("偏心率 ") + text + " ≦ 0.3（令第82条の6第2号ロの構造計算：" + eccentricityBasis +
                       "）。告示1100号 第四ただし書きにより四分割法によらない（側端部分の数字は参考）";
        if (!eccentricityAlone.empty())
          row["eccentricity_note"] = "アプリの偏心率（鉛直構面の検討）が未評価なので、入力の値と比べていません：" + eccentricityAlone;
      } else if (!eccentricityAgainst.empty()) {
        if (row["status"] == "pass") row["status"] = "not_evaluated";  // (a side part that is short stays short)
        reason("入力の偏心率が、アプリの計算と合いません：" + eccentricityAgainst + "。告示1100号 第四ただし書き（偏心率 0.3 以下）は使えません（値を確かめるか、偏心率の確認を外します）");
        row["eccentricity_note"] = "告示1100号 第四ただし書き（偏心率 0.3 以下）は使えません：" + eccentricityAgainst;
      } else if (!eccentricityMissing.empty()) {
        row["eccentricity_note"] = "告示1100号 第四ただし書き（偏心率 0.3 以下）は使えません：" + eccentricityMissing +
                                   "（各階の張り間方向・桁行方向とも 0.3 以下を確かめた時だけ）";
      }
      out.push_back(std::move(row));
    }
  }
  return out;
}
}  // namespace

namespace {
std::string combinedSpecKey(const json& wall) {
  return wall.at("spec").get<std::string>() + "+" + wall.at("spec2").get<std::string>();
}

// docs/lanes/smallfix3.md: the report's table carries an entry for each pair of specifications used together on a wall
// (key "spec+spec2", name "筋かい ＋ 面材"), made from the two single entries, so the wall symbols, the 耐力壁仕様一覧 and the
// wall list read a wall of two specifications like any other. Not in the inputs' table: there the entries stay single.
json withCombinedEntries(json table, const json& in) {
  if (table.is_null() || !table.contains("entries")) return table;
  json& entries = table["entries"];
  for (const auto& w : in.value("walls", json::array())) {
    if (!w.contains("spec2")) continue;
    const std::string a = w.at("spec").get<std::string>(), b = w.at("spec2").get<std::string>();
    if (!entries.contains(a) || !entries.contains(b)) continue;
    const json& first = entries.at(a);
    const json& second = entries.at(b);
    // Lane refbuild1: 面材 on both faces (告示1100号 別表第十一(一)).
    if (pairedBoards(first, a, second, b)) {
      const double both = first.at("ratio").get<double>() + second.at("ratio").get<double>();
      const std::string names = a == b ? first.at("name").get<std::string>() + "（両面）"
                                       : first.at("name").get<std::string>() + " ＋ " + second.at("name").get<std::string>() + "（両面）";
      entries[combinedSpecKey(w)] = {{"name", names},
                                     {"conditions", a == b ? first.at("conditions").get<std::string>()
                                                           : first.at("conditions").get<std::string>() + "／" + second.at("conditions").get<std::string>()},
                                     {"ratio", std::min(7.0, both)},
                                     {"brace", false},
                                     {"combined", {{"brace", 0.0}, {"other", both}}},
                                     {"specs", {a, b}}};
      continue;
    }
    if (first.at("brace").get<bool>() == second.at("brace").get<bool>()) continue;
    const json& brace = first.at("brace").get<bool>() ? first : second;
    const json& other = first.at("brace").get<bool>() ? second : first;
    const double sum = brace.at("ratio").get<double>() + other.at("ratio").get<double>();
    json e = {{"name", first.at("name").get<std::string>() + " ＋ " + second.at("name").get<std::string>()},
              {"conditions", first.at("conditions").get<std::string>() + "／" + second.at("conditions").get<std::string>()},
              {"ratio", std::min(7.0, sum)},
              {"brace", true},
              {"combined", {{"brace", brace.at("ratio")}, {"other", other.at("ratio")}}},
              {"specs", {a, b}}};
    entries[combinedSpecKey(w)] = e;
  }
  return table;
}
}  // namespace

namespace {
const json* semiInput(const json& report, const json& wall) {
  // (A reference into the report itself: the element pointed to lives as long as the report.)
  if (!report.is_object() || !wall.contains("id") || !report.contains("inputs") || !report.at("inputs").is_object()) return nullptr;
  const json& inputs = report.at("inputs");
  if (!inputs.contains("walls") || !inputs.at("walls").is_array()) return nullptr;
  for (const auto& w : inputs.at("walls"))
    if (w.is_object() && w.contains("id") && w.at("id") == wall.at("id") && w.contains("semi") && w.at("semi").is_object())
      return &w.at("semi");
  return nullptr;
}
}  // namespace

std::string panelCornerNote(const doc::Document& document) {
  std::map<std::string, std::set<std::string>> byNail;  // the 受け材 and its nails -> where
  for (const auto& o : document.objects()) {
    const auto text = [&](const char* key) {
      const auto it = o.attributes.find(key);
      return it == o.attributes.end() ? std::string() : it->second;
    };
    if (text("panel_support") != "corner" || text("corner_at").empty()) continue;
    byNail["見付 " + text("receiver_thickness_mm") + " mm の受け材（図では間柱）を " + text("receiver_nail") + " @" + text("receiver_nail_spacing_mm") + " 以下で柱に留め"].insert(text("corner_at"));
  }
  std::string out;
  for (const auto& [how, places] : byNail) {
    std::string where;
    for (const auto& p : places) where += (where.empty() ? "" : "・") + p;
    out += where + " は、柱の脇に" + how + "、面材の端を受け材に外周の間隔で打つ。";
  }
  return out.empty() ? out : "耐力壁の面材どうしが当たる入隅：" + out + "この納まりの壁は壁量に数えていない（未評価）。受け材のくぎの長さと金物との取り合いは要確認。";
}

std::string wallSymbolKey(const json& report, const json& wall) {
  const std::string spec = wall.contains("spec") && wall.at("spec").is_string() ? wall.at("spec").get<std::string>() : std::string();
  if (wall.value("kind", std::string()) != "semi") return spec;
  // Lane hdraw (例題H の最後の比べ #1・#2): a 準耐力壁等 is not its 'spec' (the input asks for one, and a person may give the
  // braced bay's): its kind is its boards / laths (告示1100号 別表第十) and the ratio they come to, as 熊本の作成例 0-10's
  // a (0.46) and b (0.48).
  std::string key = "semi:";
  if (const json* s = semiInput(report, wall))
    for (const auto& l : s->value("layers", json::array()))
      key += l.value("material", std::string()) + "/" + l.value("table2_item", std::string()) + "/" +
             std::to_string(l.value("faces", 1)) + "/" + (l.value("material", std::string()) == "board" && l.contains("base_ratio") ? l.at("base_ratio").dump() : std::string()) + ";";
  char ratio[32] = "";
  if (wall.contains("ratio") && wall.at("ratio").is_number()) std::snprintf(ratio, sizeof ratio, "%.2f", wall.at("ratio").get<double>());
  return key + "@" + ratio + "/" + wall.value("semi_part", std::string());
}

std::map<std::string, std::string> wallSymbols(const std::string& report) {
  std::map<std::string, std::string> out;
  const json r = json::parse(report, nullptr, false);
  if (!r.is_object()) return out;
  const json table = r.contains("table_snapshot") && r.at("table_snapshot").is_object() ? r.at("table_snapshot") : json::object();  // null: no table yet
  const json entries = table.value("entries", json::object());
  // docs/339: 耐力壁 first (by ratio), then the 準耐力壁等 (by their worked-out ratio). Lane hdraw: the 耐力壁 in capitals
  // (A, B ...), the 準耐力壁等 in small letters (a, b ...) by their kind (wallSymbolKey), as 熊本の作成例 0-10.
  std::vector<std::pair<std::pair<int, double>, std::string>> used;
  for (const auto& w : r.value("walls", json::array())) {
    if (!w.is_object() || !w.contains("spec") || !w.at("spec").is_string()) continue;
    const std::string key = wallSymbolKey(r, w);
    if (std::any_of(used.begin(), used.end(), [&](const auto& u) { return u.second == key; })) continue;
    const std::string spec = w.at("spec").get<std::string>();
    const bool semi = w.value("kind", std::string()) == "semi";
    const double ratio = semi ? (w.contains("ratio") && w.at("ratio").is_number() ? w.at("ratio").get<double>() : 0.0)
                         : entries.contains(spec) && entries.at(spec).contains("ratio") && entries.at(spec).at("ratio").is_number()
                             ? entries.at(spec).at("ratio").get<double>()
                             : 0.0;
    used.push_back({{semi ? 1 : 0, ratio}, key});
  }
  std::sort(used.begin(), used.end());
  std::size_t capitals = 0, smalls = 0;
  for (const auto& u : used) {
    const bool semi = u.first.first == 1;
    const std::size_t i = semi ? smalls++ : capitals++;
    std::string letter;
    for (std::size_t n = i + 1; n > 0; n = (n - 1) / 26) letter.insert(letter.begin(), static_cast<char>((semi ? 'a' : 'A') + (n - 1) % 26));
    out[u.second] = letter;
  }
  return out;
}

std::string wallTables() {
  static const std::string value = [] {
    std::string out;
    for (unsigned i = 0; i < embedded::kTimber_wall_tables_parts; ++i)
      out += embedded::kTimber_wall_tables[i];
    validateTable(json::parse(out));
    return out;
  }();
  return value;
}

std::string normalizeWallInputs(const std::string& input) {
  json in = json::parse(input);
  keys(in, {"schema_version", "frame", "height_m", "co_designated", "wind_coefficient_cm_m2", "input_basis",
            "floors", "walls", "table_snapshot", "semi_brittle_checked", "semi_brittle_basis", "ratio_rounding", "column_size",
            "eccentricity", "lw_options"});
  // Lane lw1: where the law leaves a choice, the ways a person may tick that are not the law (法ではない（安全側の選び方）).
  if (in.contains("lw_options")) {
    const auto& o = in.at("lw_options");
    require(o.is_object(), "lw_options は {round_up, performance_area, snow}（どれも true / false）です");
    keys(o, {"round_up", "performance_area", "snow"});
    for (const auto* k : {"round_up", "performance_area", "snow"})
      require(!o.contains(k) || o.at(k).is_boolean(), std::string("lw_options.") + k + " は true / false です");
  }
  // Lane wallrates: 告示1100号 第四 ただし書き: the 偏心率 the person's structural calculation (令第82条の6第2号ロ) found.
  if (in.contains("eccentricity")) {
    const auto& e = in.at("eccentricity");
    require(e.is_object(), "eccentricity は偏心率の確認 {checked, basis, rows: [{floor, direction, ratio}]} です");
    keys(e, {"checked", "basis", "rows"});
    require(!e.contains("checked") || e.at("checked").is_boolean(), "eccentricity.checked は真偽値です");
    require(!e.contains("basis") || e.at("basis").is_string(), "eccentricity.basis は文字列です");
    if (e.value("checked", false))
      require(e.contains("basis") && !e.at("basis").get<std::string>().empty(),
              "偏心率を確かめた構造計算（令第82条の6第2号ロ）の根拠（eccentricity.basis：計算書の名前・頁など）が必要です");
    require(!e.contains("rows") || e.at("rows").is_array(), "eccentricity.rows は [{floor, direction, ratio}] です");
    for (const auto& r : e.value("rows", json::array())) {
      require(r.is_object(), "eccentricity.rows の行は {floor, direction, ratio} です");
      keys(r, {"floor", "direction", "ratio"});
      require(r.contains("floor") && r.at("floor").is_string(), "eccentricity.rows の floor は階の id です");
      require(r.contains("direction") && (r.at("direction") == "X" || r.at("direction") == "Y"), "eccentricity.rows の direction は X か Y です");
      require(number(r, "ratio") && r.at("ratio").get<double>() >= 0, "eccentricity.rows の ratio は偏心率（0 以上の数）です");
    }
  }
  // Lane colsize (docs/406 その 19): the 柱の小径's way, 告示1349号 第一第1項 (notice) or 第2項 (actual_load) with Ae and Fc.
  if (in.contains("column_size")) {
    auto& c = in.at("column_size");
    require(c.is_object(), "column_size は柱の小径の道（オブジェクト）です");
    keys(c, {"route", "ae_m2", "ae_source", "fc_row", "fc_n_mm2", "fc_source", "notch_checked", "notch_basis"});
    // Lane wallrates: 令第43条第4項 (所要断面積の 1/3 以上の欠き取りは補強): the person's word, with what it rests on.
    require(!c.contains("notch_checked") || c.at("notch_checked").is_boolean(), "column_size.notch_checked は真偽値です");
    require(!c.contains("notch_basis") || c.at("notch_basis").is_string(), "column_size.notch_basis は文字列です");
    if (c.value("notch_checked", false))
      require(c.contains("notch_basis") && !c.at("notch_basis").get<std::string>().empty(),
              "柱の欠き取り（令第43条第4項）を確かめた根拠（column_size.notch_basis：仕口の寸法・補強の仕様など）が必要です");
    require(!c.contains("route") || (c.at("route").is_string() && (c.at("route") == "notice" || c.at("route") == "actual_load")),
            "柱の小径の道（route）は notice（告示1349号 第一第1項）か actual_load（第2項：荷重の実況に応じた計算）です");
    if (number(c, "ae_m2"))
      require(c.contains("ae_source") && c.at("ae_source").is_string() && !c.at("ae_source").get<std::string>().empty(),
              "荷重負担面積 Ae（ae_m2）には、その出典（ae_source：伏図の負担範囲・表計算ツールの前提など）が必要です");
    if (number(c, "fc_n_mm2")) {
      require(c.contains("fc_source") && c.at("fc_source").is_string() && !c.at("fc_source").get<std::string>().empty(),
              "圧縮基準強度 Fc（fc_n_mm2）を値で入れる時は、その出典（fc_source）が必要です");
      require(!c.contains("fc_row") || (c.at("fc_row").is_string() && c.at("fc_row").get<std::string>().empty()),
              "Fc は告示1452号の行（fc_row）か値（fc_n_mm2）のどちらかで入れます");
    }
    if (c.contains("fc_row") && !(c.at("fc_row").is_string() && c.at("fc_row").get<std::string>().empty()))
      require(c.at("fc_row").is_string() && doc::timberStrengthRow(c.at("fc_row").get<std::string>()) != nullptr,
              "fc_row は告示1452号の行の名前です（beam_timber の table の id。例：ungraded/sugi、visual/hinoki/ko1、machine/sugi/E70）");
    for (const auto* k : {"ae_source", "fc_source"})
      if (c.contains(k)) require(c.at(k).is_string(), std::string(k) + " は文字列です");
  }
  // Lane sectab (例題H の 2 回目の比べ 申1): how the effective ratio is cut to the two decimals the tables write, before it is
  // multiplied (so 壁長 × 倍率 ＝ 存在壁量 on the tables). Neither 令第46条 (e-Gov) nor 告示447号's comparison table gives a rule;
  // the MLIT manual's examples cut it (切り捨て, the safe side, as 熊本の作成例 0-10): the default.
  if (in.contains("ratio_rounding"))
    require(in.at("ratio_rounding").is_string() && (in.at("ratio_rounding") == "floor" || in.at("ratio_rounding") == "round"),
            "有効壁倍率の端数（ratio_rounding）は floor（小数第2位未満を切り捨て）か round（四捨五入）です");
  // docs/339: 準耐力壁等 past half the required quantity need the brittle-failure check (告示1100号 第三第一号).
  if (in.contains("semi_brittle_checked")) {
    require(in.at("semi_brittle_checked").is_boolean(), "準耐力壁等の脆性的な破壊の確認は真偽値です");
    if (in.at("semi_brittle_checked").get<bool>())
      require(in.contains("semi_brittle_basis") && in.at("semi_brittle_basis").is_string() &&
                  !in.at("semi_brittle_basis").get<std::string>().empty(),
              "準耐力壁等の脆性的な破壊を確かめた根拠（semi_brittle_basis）が必要です");
  }
  require(in.value("schema_version", 1) == 1, "未対応の入力版です");
  in["schema_version"] = 1;
  if (in.contains("frame")) require(in.at("frame").is_string(), "frameはグループIDです");
  if (in.contains("input_basis")) require(in.at("input_basis").is_string(), "入力の根拠は文字列です");
  number(in, "height_m");
  if (in.contains("co_designated") && !in.at("co_designated").is_null())
    require(in.at("co_designated").is_boolean(), "C0区域指定はtrue/falseで指定します");
  number(in, "wind_coefficient_cm_m2");
  if (!in.contains("table_snapshot")) in["table_snapshot"] = json::parse(wallTables());
  validateTable(in.at("table_snapshot"));
  std::set<std::string> floors, walls;
  if (!in.contains("floors")) in["floors"] = json::array();
  require(in.at("floors").is_array() && in.at("floors").size() <= 2, "床の指定は1〜2階が対象です");
  for (const auto& f : in.at("floors")) {
    keys(f, {"id", "name", "area_m2", "weight_kn", "weight_source", "wind_x_m2", "wind_y_m2", "walls_complete", "plan", "side_areas_m2",
             "lean_to_cm_m2", "lean_to_source", "lean_to_weight_kn", "lean_to_area_m2", "lw_cm_m2", "lw_source", "wd_n_m2", "wd_source",
             "extra_kn", "extra_source", "snow_kn", "snow_source", "performance_extra_m2", "performance_extra_source"});
    // Lane lw1: what the model's loads do not have (その他の荷重 kN: 横架材・断熱材・設備など; 積雪荷重 kN when the option is
    // ticked; the 品確法 area's overhang m2 when that option is ticked), each with where it is from.
    for (const auto& [value, source] : {std::pair<const char*, const char*>{"extra_kn", "extra_source"}, {"snow_kn", "snow_source"},
                                        {"performance_extra_m2", "performance_extra_source"}}) {
      if (number(f, value, true))
        require(f.contains(source) && f.at(source).is_string() && !f.at(source).get<std::string>().empty(),
                std::string(value) + " を入れる時は、その出典（" + source + "）が必要です");
      else
        require(!f.contains(source) || f.at(source).is_null() || (f.at(source).is_string() && f.at(source).get<std::string>().empty()),
                std::string(source) + " は " + value + " と一緒に入れます");
    }
    // docs/467 §5: where the 下屋's value given is from; not asked for (projects saved before have none): the sheets say 未入力.
    require(!f.contains("lean_to_source") || f.at("lean_to_source").is_null() || f.at("lean_to_source").is_string(),
            "lean_to_source は出典の文字です");
    // Lane mockreview3: where the Σwi given is from, as lean_to_source (not asked for: the sheets say 未入力).
    require(!f.contains("weight_source") || f.at("weight_source").is_null() || f.at("weight_source").is_string(),
            "weight_source は出典の文字です");
    // Lane hfinish (docs/438): the storey's Wd (N/m², 告示1349号 第一 the 柱の小径's 「当該階が負担する単位面積当たりの固定
    // 荷重と積載荷重の和」) given as it is, with where it is from, as Lw is: used instead of weight_kn ÷ area_m2.
    if (number(f, "wd_n_m2")) {
      require(f.contains("wd_source") && f.at("wd_source").is_string() && !f.at("wd_source").get<std::string>().empty(),
              "柱の小径の Wd（wd_n_m2）を直に入れる時は、その出典（wd_source：表計算ツールの出力・荷重の計算書など）が必要です");
    } else {
      require(!f.contains("wd_source") || f.at("wd_source").is_null() ||
                  (f.at("wd_source").is_string() && f.at("wd_source").get<std::string>().empty()),
              "wd_source は wd_n_m2 と一緒に入れます");
    }
    // Lane gridframe (docs/lanes/gridframe.md, 例題H の抜け 6): the storey's 「階の床面積に乗ずる数値」 Lw (cm/m2) given
    // as it is (a value read from the 表計算ツール or a 早見表), with where it is from. It is the person's value: the
    // formula of 告示1100号 第三 (Lw = Ai·Co·Σwi/(0.0196·Afi)) is then not worked out from weight_kn for this storey.
    if (number(f, "lw_cm_m2")) {
      require(f.contains("lw_source") && f.at("lw_source").is_string() && !f.at("lw_source").get<std::string>().empty(),
              "床面積に乗ずる数値（lw_cm_m2）を直に入れる時は、その出典（lw_source：表計算ツールの出力・早見表など）が必要です");
    } else {
      require(!f.contains("lw_source") || f.at("lw_source").is_null() ||
                  (f.at("lw_source").is_string() && f.at("lw_source").get<std::string>().empty()),
              "lw_source は lw_cm_m2 と一緒に入れます");
    }
    // docs/393 (A1-9): the single-storey value (cm/m2) for this storey's side parts with no storey on them (下屋).
    number(f, "lean_to_cm_m2", true);
    // docs/lanes/permit-gaps.md: or the lean-to's own load (kN) and floor area (m2), the value then worked out.
    number(f, "lean_to_weight_kn", true);
    number(f, "lean_to_area_m2", true);
    text(f, "id");
    require(floors.insert(f.at("id")).second, "階IDが重複しています");
    if (f.contains("name")) require(f.at("name").is_string(), "階名は文字列です");
    for (const auto* k : {"area_m2", "weight_kn"}) number(f, k);
    for (const auto* k : {"wind_x_m2", "wind_y_m2"}) number(f, k, true);
    if (f.contains("walls_complete"))
      require(f.at("walls_complete").is_boolean(), "耐力壁の入力完了は真偽値です");
    // Plan extent for 四分割法 (world mm rectangle) and optional side-part areas when the
    // floor is not that rectangle.
    if (f.contains("plan")) {
      const auto& p = f.at("plan");
      require(p.is_object() && p.contains("x") && p.contains("y"), "planは{x:[min,max],y:[min,max]}（mm）です");
      for (const auto* axis : {"x", "y"}) {
        const auto& r = p.at(axis);
        require(r.is_array() && r.size() == 2, "planの範囲は[min,max]です");
        point(json::array({r[0], r[1]}));
        require(r[1].get<double>() - r[0].get<double>() >= 100, "planの範囲が小さすぎるか逆順です");
      }
    }
    if (f.contains("side_areas_m2")) {
      const auto& s = f.at("side_areas_m2");
      require(s.is_object() && s.contains("X") && s.contains("Y"), "side_areas_m2は{X:[低,高],Y:[低,高]}（m2）です");
      for (const auto* axis : {"X", "Y"}) {
        const auto& r = s.at(axis);
        require(r.is_array() && r.size() == 2 && r[0].is_number() && r[1].is_number() && r[0].get<double>() > 0 &&
                    r[1].get<double>() > 0,
                "側端部分の床面積は正の数値です");
      }
    }
  }
  if (!in.contains("walls")) in["walls"] = json::array();
  require(in.at("walls").is_array() && in.at("walls").size() <= 2000, "耐力壁は2000区間以下です");
  for (const auto& w : in.at("walls")) {
    keys(w, {"id", "floor", "direction", "start", "end", "height_mm", "spec", "spec2", "verified", "grid",
             "start_axes", "end_axes", "bay_mm", "semi", "bearing_wall", "panel", "panel2"});
    // Lane facepanel (M-7): the 面材's spec (material, thickness, nail, spacing ...), PanelWalls.h; checked when counted.
    if (w.contains("panel")) require(w.at("panel").is_object(), "panel は面材の仕様（オブジェクト）です");
    if (w.contains("panel2"))  // lane refbuild1: the other face's
      require(w.at("panel2").is_object() && w.contains("panel") && w.contains("spec2"),
              "panel2 は反対の面の面材の仕様（オブジェクト）で、panel と spec2 のある壁に付けます");
    // Lane bearingwall (M-5): a wall put in by add_bearing_wall, with the frame's parts made for it (BearingWall.h).
    if (w.contains("bearing_wall")) {
      const auto& b = w.at("bearing_wall");
      require(b.is_object(), "bearing_wall は耐力壁を入れる命令の記録（オブジェクト）です");
      keys(b, {"frame", "storey", "from", "to", "pattern", "brace_section", "columns_added", "sills_added", "host", "unframed_brace"});
      // lane wallrates3: a brace row the frame does not make (鉄筋の筋かい)
      if (b.contains("unframed_brace")) require(b.at("unframed_brace").is_boolean(), "bearing_wall.unframed_brace は true / false です");
    }
    // docs/339: a 準耐力壁等 (告示1100号 別表第十): its boards / laths on one or both faces, the heights they are put to,
    // the clear height between the horizontal members (横架材間内法寸法) and, for a 腰壁・垂れ壁, whether its two end
    // posts each go on into a wall of the same material on the same side at least 8/10 of that height.
    if (w.contains("semi")) {
      const auto& s = w.at("semi");
      require(s.is_object(), "semiは準耐力壁等の入力（オブジェクト）です");
      keys(s, {"layers", "clear_height_mm", "ends_continue"});
      number(s, "clear_height_mm");
      require(s.contains("clear_height_mm") && s.at("clear_height_mm").is_number() && s.at("clear_height_mm").get<double>() > 0,
              "準耐力壁等には横架材間内法寸法（clear_height_mm）が必要です");
      if (s.contains("ends_continue")) require(s.at("ends_continue").is_boolean(), "ends_continueは真偽値です");
      require(s.contains("layers") && s.at("layers").is_array() && !s.at("layers").empty() && s.at("layers").size() <= 4,
              "準耐力壁等のlayersは1〜4件です");
      for (const auto& l : s.at("layers")) {
        keys(l, {"material", "base_ratio", "base_source", "faces", "heights_mm", "table2_item"});
        require(l.contains("material") && (l.at("material") == "board" || l.at("material") == "lath"),
                "準耐力壁等の材料はboard（面材）かlath（木ずり）です");
        if (l.at("material") == "board") {
          require(l.contains("base_ratio") && l.at("base_ratio").is_number() && l.at("base_ratio").get<double>() > 0 &&
                      l.at("base_ratio").get<double>() <= 7,
                  "面材の準耐力壁等には、その材料の別表第二(は)欄の数値（base_ratio）が必要です");
          text(l, "base_source");
          // docs/393 (A1-8): 別表第十(一) takes the materials of 別表第二 (四), (五) and (十二) only (read on the notice's
          // text, 告示447号 p.28; (十)(十一) 構造用せっこうボード are not among them).
          if (l.contains("table2_item"))
            require(l.at("table2_item").is_string() &&
                        (l.at("table2_item") == "4" || l.at("table2_item") == "5" || l.at("table2_item") == "12"),
                    "準耐力壁等の面材は、別表第二の(四)(五)(十二)項の材料に限ります（table2_item は \"4\"・\"5\"・\"12\"。"
                    "(十)(十一)の構造用せっこうボードは入りません）");
        }
        if (l.contains("faces"))
          require(l.at("faces").is_number_integer() && (l.at("faces") == 1 || l.at("faces") == 2), "facesは1か2です");
        require(l.contains("heights_mm") && l.at("heights_mm").is_array() && !l.at("heights_mm").empty() &&
                    l.at("heights_mm").size() <= 4,
                "heights_mmは打ち付けた高さ（上下に離した壁はそれぞれ）の配列です");
        for (const auto& h : l.at("heights_mm")) require(h.is_number() && h.get<double>() > 0, "高さは正の数値です");
      }
    }
    for (const auto* k : {"id", "floor", "direction", "spec"}) text(w, k);
    // docs/lanes/smallfix3.md (docs/406 その 3 の 5): a wall of 筋かい and 面材等 together carries its two
    // specifications of the table, as the notice writes it (告示1100号 第一第十三号・第二第十三号): 'spec' and 'spec2'.
    if (w.contains("spec2")) {
      text(w, "spec2");
      if (w.at("spec2") == w.at("spec")) {  // lane refbuild1: the same twice is the same 面材 on both faces, nothing else
        const std::string both = w.at("spec2").get<std::string>();
        const json* e = in.contains("table_snapshot") && in.at("table_snapshot").is_object() && in.at("table_snapshot").contains("entries") &&
                                in.at("table_snapshot").at("entries").contains(both)
                            ? &in.at("table_snapshot").at("entries").at(both)
                            : nullptr;
        require(e && pairedBoards(*e, both, *e, both), "併用の 2 つ目の仕様（spec2）は 1 つ目と違う仕様です（同じ仕様を 2 つ選べるのは、面材を両面に張る壁だけです）");
      }
      require(!w.contains("semi"), "準耐力壁等（semi）には併用の 2 つ目の仕様（spec2）を付けません");
    }
    require(walls.insert(w.at("id")).second, "壁IDが重複しています");
    require(floors.count(w.at("floor")) != 0, "壁の階IDが未登録です");
    require(w.at("direction") == "X" || w.at("direction") == "Y", "方向はX/Yです");
    number(w, "height_mm");
    // 筋かいを入れた軸組の柱間隔 (the post spacing of the braced bay), for the tall-storey reduction.
    number(w, "bay_mm");
    if (w.contains("verified")) require(w.at("verified").is_boolean(), "仕様確認は真偽値です");
    if (w.contains("start")) point(w.at("start"));
    if (w.contains("end")) point(w.at("end"));
    if (w.contains("grid")) {
      text(w, "grid");
      for (const auto* key : {"start_axes", "end_axes"}) {
        require(w.contains(key) && w.at(key).is_array() && w.at(key).size() == 2,
                "通り芯の始終点は[X通りID,Y通りID]です");
        for (const auto& a : w.at(key))
          require(a.is_string() && !a.get<std::string>().empty(), "通り芯IDが必要です");
      }
      require(!w.contains("start") && !w.contains("end"), "通り芯参照と手動座標を同時に指定できません");
    } else
      require(!w.contains("start_axes") && !w.contains("end_axes"), "通り芯グループIDが必要です");
  }
  return in.dump();
}

// Lane oneanswer1 (docs/lanes/oneanswer1.md): what the model itself gives for the values given by hand: the inputs with them, and
// each value that differs ({floor ("": every storey), direction ("": both), key, given, model, text}).
struct WallModelValues {
  json inputs;
  json differs = json::array();
};
static Result<std::string> checkWallQuantityMade(const doc::Document& d, const std::string& options, WallModelValues* model = nullptr) {
  try {
    const json opt = json::parse(options);
    keys(opt, {"inputs", "as_of", "frame", "include_csv", "support_only"});
    // Lane wallmove1: only the walls against the drawn walls (bearingWallsOff, asked after each edit): {walls_off}.
    const bool supportOnly = opt.value("support_only", false);
    const json in = json::parse(
        normalizeWallInputs(opt.contains("inputs") ? opt.at("inputs").dump() : d.settings().wallCalculation));
    const json& table = in.at("table_snapshot");
    const std::string date = opt.value("as_of", today());
    const auto nowDay = day(date);
    const bool stale = !table.is_null() && nowDay - day(table.at("checked_on")) > 365;
    const bool future = !table.is_null() &&
                        (day(table.at("checked_on")) > nowDay || day(table.at("effective_from")) > nowDay);
    std::string notice =
        "意匠・概略の検討用。入力した耐力壁と荷重による壁量比較で、建物全体の安全・法適合の判定ではありません"
        "。";
    if (table.is_null())
      notice += "未評価：必要壁量・壁倍率の表がありません。";
    else {
      notice += "壁量の根拠: " + table.at("basis").get<std::string>() + "／施行 " +
                table.at("effective_from").get<std::string>() + "／表の確認日 " +
                table.at("checked_on").get<std::string>() +  // (the table's version name is in the report's table: lane review10)
                "。最新の基準を確認します。";
      if (stale) notice += "表の確認から1年以上たっています。";
      if (future) notice += "表の施行日・確認日が計算日より後です。この日付では未評価です。";
    }
    notice += "四分割法は平成12年告示1352号（2025年4月から告示1100号第四）の考え方で別欄に計算。柱頭・柱脚の接合はN値計算（別の計算）。"
              "準耐力壁等は告示1100号 別表第十の式で倍率を出し、存在壁量に入れる（耐力壁だけで必要壁量の1/2以上の確認つき。四分割法には、脆性的な破壊を確かめた場合だけ入れる）。";
    bool scoped = true;
    const std::string frame = in.value("frame", std::string());
    if (!frame.empty()) scoped = d.find(frame) && d.find(frame)->isContainer();
    if (opt.contains("frame") && opt.at("frame") != frame) scoped = false;
    std::vector<Wall> walls;
    for (const auto& w : in.at("walls")) {
      Wall wall;
      wall.floor = w.at("floor");
      wall.direction = w.at("direction");
      wall.result = {{"id", w.at("id")},       {"floor", wall.floor},       {"direction", wall.direction},
                     {"spec", w.at("spec")},   {"length_mm", nullptr},      {"ratio", nullptr},
                     {"effective_m", nullptr}, {"status", "not_evaluated"}, {"reasons", json::array()}};
      auto reason = [&](const char* s) { wall.result["reasons"].push_back(s); };
      json a = w.value("start", json()), b = w.value("end", json());
      if (w.contains("grid")) {
        const auto* object = d.find(w.at("grid"));
        const auto* group = object ? std::get_if<doc::GroupNode>(&object->recipe.base) : nullptr;
        if (!group || !group->grid)
          reason("通り芯が削除されたか見つかりません");
        else {
          const auto transform = d.worldTransform(*object);
          if (std::abs(transform.Value(3, 1)) > 1e-8 || std::abs(transform.Value(3, 2)) > 1e-8)
            reason("傾斜した通り芯は今回の壁量計算の対象外です");
          auto resolve = [&](const char* key) -> json {
            const auto& pair = w.at(key);
            const auto& grid = *group->grid;
            const auto x =
                std::find_if(grid.x.begin(), grid.x.end(), [&](const auto& v) { return v.id == pair[0]; });
            const auto y =
                std::find_if(grid.y.begin(), grid.y.end(), [&](const auto& v) { return v.id == pair[1]; });
            if (x == grid.x.end() || y == grid.y.end()) return nullptr;
            const auto p = gp_Pnt(x->offset, y->offset, 0).Transformed(d.worldTransform(*object));
            return {p.X(), p.Y()};
          };
          a = resolve("start_axes");
          b = resolve("end_axes");
          if (a.is_null() || b.is_null()) reason("参照する通り芯が削除されました");
        }
      }
      if (a.is_null() || b.is_null())
        reason("壁の区間が未指定です");
      else {
        const bool x = wall.direction == "X";
        const double alongA = a[x ? 0 : 1], alongB = b[x ? 0 : 1];
        wall.a = std::min(alongA, alongB);
        wall.b = std::max(alongA, alongB);
        wall.line = a[x ? 1 : 0];
        if (std::abs(a[x ? 1 : 0].get<double>() - b[x ? 1 : 0].get<double>()) > .001 || wall.b - wall.a < 1)
          reason("壁の区間が指定したX/Y方向に平行でないか短すぎます");
        else {
          wall.geometric = true;
          wall.result["start"] = a;
          wall.result["end"] = b;
          wall.result["length_mm"] = wall.b - wall.a;
        }
      }
      if (!w.value("verified", false)) reason("施工・断面・接合を含む壁仕様が未確認です");
      if (w.contains("semi")) {
        // docs/339: 告示1100号 別表第十: 面材 (一) 0.6 x 別表第二(は)欄の数値 x 壁の高さ / 横架材間内法寸法; 木ずり (二)
        // 0.5 x 壁の高さ / 横架材間内法寸法; both faces (三) twice; boards and laths together (四) the sum. Walls put
        // apart above and below count their heights together. Each wall 36 cm high at least; one under 8/10 of the
        // clear height (a 腰壁・垂れ壁) only between posts 2 m apart at most, its end posts each going on into a wall
        // of the same material on the same side at least 8/10 of the clear height.
        wall.semi = true;
        wall.result["kind"] = "semi";
        const auto& s = w.at("semi");
        const double clear = s.at("clear_height_mm").get<double>();
        double ratio = 0, lowest = 1e300, coverage = 0;
        for (const auto& l : s.at("layers")) {
          double heights = 0;
          for (const auto& h : l.at("heights_mm")) {
            heights += h.get<double>();
            lowest = std::min(lowest, h.get<double>());
          }
          coverage = std::max(coverage, heights);
          const double faces = l.value("faces", 1);
          if (l.at("material") == "board") {  // docs/393 (A1-8)
            if (!l.contains("table2_item"))
              reason("面材の準耐力壁等は、別表第二のどの項の材料か（(四)(五)(十二)）を入れます（告示1100号 別表第十(一)）");
            else if (l.at("table2_item") == "12" && std::abs(l.at("base_ratio").get<double>() - 0.9) > 1e-9)
              reason("別表第二(十二)項（せっこうボード）の(は)欄の数値は 0.9 です");
            else if (l.at("table2_item") != "12" && std::abs(l.at("base_ratio").get<double>() - 2.5) > 1e-9)  // lane lawaudit1, structaudit1
              reason("別表第二(四)項・(五)項の(は)欄の数値は 2.5 です");
          }
          const double one = l.at("material") == "board" ? 0.6 * l.at("base_ratio").get<double>() * heights / clear
                                                         : 0.5 * heights / clear;
          ratio += one * faces;
        }
        if (lowest < 360 - 1e-6) reason("準耐力壁等の高さは36cm以上です（告示1100号 別表第十）");
        if (coverage > clear + 1e-6) reason("準耐力壁等の高さの合計が横架材間内法寸法を超えています");
        const bool partial = coverage < 0.8 * clear - 1e-6;
        wall.result["semi_part"] = partial ? "腰壁・垂れ壁" : "準耐力壁";
        if (partial) {
          if (wall.geometric && wall.b - wall.a > 2000 + 1e-6)
            reason("腰壁・垂れ壁は両端の柱の距離が2m以下です（告示1100号 別表第十）");
          if (!s.value("ends_continue", false))
            reason("腰壁・垂れ壁は、両端の柱に同じ材料の準耐力壁（高さが内法の8/10以上）が連続していることの確認が必要です");
        }
        wall.result["height_factor"] = 1.0;
        wall.result["ratio"] = ratio;
        wall.result["conditions"] = "告示1100号 別表第十。柱及び間柱にくぎ打ち（入り隅は受材）。材料・くぎ・間隔は別表第二の該当項による。";
        // docs/393 (A1-8): 幅 90 cm 以上 is the technical advice's table (国住指第147号), not the notice's text: said, not
        // a reason to leave the wall out.
        if (wall.geometric && wall.b - wall.a < 900 - 1e-6)
          wall.result["advice"] = "幅 90 cm 未満（国住指第147号の表では準耐力壁等は幅 90 cm 以上。告示の本文には無い）";
      } else if (table.is_null() || !table.at("entries").contains(w.at("spec").get<std::string>()))
        reason("壁倍率の仕様表がありません");
      else if (w.contains("spec2") && !table.at("entries").contains(w.at("spec2").get<std::string>()))
        reason("併用の 2 つ目の仕様（spec2）が壁倍率の仕様表にありません");
      else {
        const auto& spec = table.at("entries").at(w.at("spec").get<std::string>());
        // docs/lanes/smallfix3.md: the two specifications of a wall of 筋かい and 面材等 together (one of each).
        const json* second = w.contains("spec2") ? &table.at("entries").at(w.at("spec2").get<std::string>()) : nullptr;
        const bool boardsBoth = second && pairedBoards(spec, w.at("spec").get<std::string>(), *second, w.at("spec2").get<std::string>());
        if (second) {
          const bool oneOfEach = spec.at("brace").get<bool>() != second->at("brace").get<bool>();
          // Lane refbuild1: 別表第十一(一) (447号 新旧対照表 p.29, read 2026-12-25): 第二号〜第六号の壁のうち一 with 第二号〜第六号
          // の壁のうち一: the 面材 on both faces, the same row or two; the sum, 7 at most (第二第十三号).
          if ((!oneOfEach && !boardsBoth) || spec.contains("combined") || second->contains("combined"))
            reason("併用の壁は、筋かいの仕様 1 つと面材等の仕様 1 つか、面材の仕様 2 つ（両面に張る。告示1100号 別表第十一(一)）です（表の併用の項目は 2 つ目に選べません）");
          // Lane lawaudit1: 別表第十一〜第十三 pair the 土塗壁 of 第一第七号 with no 筋かい (only 別表第一(一)'s, by 第十一(四)).
          for (const json* e : {&spec, second})
            if (oneOfEach && e->value("notice_item", std::string()) == "7")
              reason("土塗壁（告示1100号 第一第七号）と筋かいの併用は、告示の併用の組にありません（第一第十三号・別表第十一。別表第一(一)の土塗壁 0.5 なら併用できます）");
          wall.result["spec"] = combinedSpecKey(w);
          wall.result["specs"] = {w.at("spec"), w.at("spec2")};
          wall.result["conditions"] = w.at("spec") == w.at("spec2") ? spec.at("conditions").get<std::string>()
                                          : spec.at("conditions").get<std::string>() + "／" + second->at("conditions").get<std::string>();
        } else
          wall.result["conditions"] = spec.at("conditions");
        // Lane facepanel (M-7): a wall with its 面材's spec given (add_bearing_wall) is counted only when the spec meets
        // the row of 告示1100号 別表第二 (材料・厚さ・屋外壁等の等級・くぎの種類・外周とその他の間隔); else 未評価 with why.
        if (w.contains("panel")) {
          const json* own = !spec.at("brace").get<bool>() ? &spec : second && !second->at("brace").get<bool>() ? second : nullptr;
          const std::string ownId = !own ? std::string() : (own == &spec ? w.at("spec").get<std::string>() : w.at("spec2").get<std::string>());
          const std::string item = !own ? std::string() : panelItemOf(*own, ownId);
          json panel = w.at("panel");
          if (!own)
            wall.result["reasons"].push_back("面材の仕様（panel）がありますが、壁の仕様に面材の行がありません");
          else if (item.empty())
            wall.result["reasons"].push_back("面材の行「" + ownId + "」が告示1100号 別表第二の (一)〜(十四) のどれか分かりません（table2_item）");
          else
            for (const auto& why : panelProblems(item, panel)) wall.result["reasons"].push_back("面材の仕様が告示に合いません：" + why);
          panel.erase("defaults");
          wall.result["panel"] = panel;
          if (boardsBoth) {  // lane refbuild1: the other face's
            if (!w.contains("panel2"))
              wall.result["reasons"].push_back("両面の面材のうち、反対の面の仕様（panel2）がありません");
            else {
              json other = w.at("panel2");
              for (const auto& why : panelProblems(panelItemOf(*second, w.at("spec2").get<std::string>()), other))
                wall.result["reasons"].push_back("反対の面の面材の仕様が告示に合いません：" + why);
              other.erase("defaults");
              wall.result["panel2"] = other;
            }
          }
        }
        const bool anyBrace = spec.at("brace").get<bool>() || (second && second->at("brace").get<bool>());
        double factor = 1;
        if (anyBrace) {
          if (!w.contains("height_mm") || w.at("height_mm").is_null())
            reason("筋かいの横架材上端間の高さが未指定です");
          else if (w.at("height_mm").get<double>() > 3200 && wall.geometric) {
            // The reduction uses the post spacing of the braced bay, not the length of the
            // designated interval: an interval over several bays would otherwise be reduced
            // too little (or not at all). Without the spacing the wall is not evaluated.
            if (!w.contains("bay_mm") || w.at("bay_mm").is_null())
              reason("高さが3200mmを超える筋かいは、筋かいを入れた柱間隔（bay_mm）が必要です");
            else if (w.at("bay_mm").get<double>() > wall.b - wall.a + 1)
              reason("筋かいの柱間隔（bay_mm）が壁の区間より長くなっています");
            else {
              factor = std::min(1.0, 3.5 * w.at("bay_mm").get<double>() / w.at("height_mm").get<double>());
              wall.result["bay_mm"] = w.at("bay_mm");
            }
          }
        }
        wall.result["height_factor"] = factor;
        // Lane wallrates3: 鉄筋の筋かい (告示1100号 別表第一 (二)) is no part of the frame: counted on the person's word
        // (verified), not compared with the frame's braces; said with the wall.
        for (const json* e : {&spec, second})
          if (e && e->value("brace", false) && !e->value("frame_member", true))
            wall.result["frame_note"] = "鉄筋の筋かい（告示1100号 別表第一 (二)）は架構の部材にしないので、架構の筋かいと照らさずに数えています（仕様の確かめは人：verified）。N値の筋かいの補正は架構の筋かいが無いので決められません";
        // docs/lanes/smallrules.md (A1-5): the reduction for height is the 筋かい's (告示1100号 別表第一 の筋かい): on a wall
        // of 面材 and 筋かい together it reduces the 筋かい's part only, and the sum is 7 at most. The parts as they are,
        // for the N value (brace_ratio after the reduction, other_ratio).
        if (boardsBoth) {
          const double sum = spec.at("ratio").get<double>() + second->at("ratio").get<double>();
          wall.result["ratio"] = std::min(7.0, sum);
          wall.result["brace_ratio"] = 0.0;
          wall.result["other_ratio"] = sum;  // as it is for the N value (国住指第147号), like the other pairs
        } else if (second) {
          // The 筋かい's part reduced for height, the 面材等's part as it is, the sum 7 at most (告示1100号 第二第十三号); the parts
          // as they are for the N value (国住指第147号).
          const json& b = spec.at("brace").get<bool>() ? spec : *second;
          const json& o = spec.at("brace").get<bool>() ? *second : spec;
          const double brace = b.at("ratio").get<double>() * factor, other = o.at("ratio").get<double>();
          wall.result["ratio"] = std::min(7.0, brace + other);
          wall.result["brace_ratio"] = brace;
          wall.result["other_ratio"] = other;
        } else if (spec.contains("combined")) {
          const double brace = spec.at("combined").at("brace").get<double>() * factor,
                       other = spec.at("combined").at("other").get<double>();
          wall.result["ratio"] = std::min(7.0, brace + other);
          wall.result["brace_ratio"] = brace;
          wall.result["other_ratio"] = other;
        } else {
          wall.result["ratio"] = spec.at("ratio").get<double>() * factor;
          wall.result["brace_ratio"] = spec.at("brace").get<bool>() ? spec.at("ratio").get<double>() * factor : 0.0;
          wall.result["other_ratio"] = spec.at("brace").get<bool>() ? 0.0 : spec.at("ratio").get<double>();
        }
      }
      walls.push_back(std::move(wall));
    }
    // Lane framecheck (docs/lanes/framerules.md §5.3 W-1・W-2): a 筋かい wall is counted only as the frame has it.
    // When the model has a timber frame (columns or braces; inputs.frame scopes it), each wall whose specification is
    // a brace (or a 筋かい and 面材等 wall) is compared with the frame's braces on its line in its storey:
    // - W-2: the braces must fill the wall's interval; else it is not counted (理由: 架構に、この区間の筋かいがない).
    // - W-1: every such brace has a column at both ends (FrameBraces, check_frame BRC-01; 建築基準法施行令 第45条第3項・
    //   平12建告1460号 第一号, read 2026-12-11); else it is not counted.
    // A wall not counted has a reason, so its storey and direction stay not_evaluated (W-3, as for any wall with a
    // reason) unless the walls counted are enough without it (lane houses6a: rows[].uncounted_walls). A model with no timber frame keeps the person's word (verified) as before: there is nothing to compare.
    // Storeys of the braces: by the levels named "<floor id>FL" (as check_structure draws the walls: the timber recipe
    // names them "<frame> 1FL", "<frame> 2FL"): a brace whose lower end is from 400 mm under that floor's level to
    // 400 mm under the next floor's is in it. Without such levels, the braces' lower ends grouped by height (400 mm
    // apart at least), lowest first, matched to the floors in their order (bottom to top).
    const auto isBrace = [&](const json& w) {
      if (table.is_null() || !table.contains("entries")) return false;
      for (const char* key : {"spec", "spec2"}) {
        if (!w.contains(key) || !w.at(key).is_string()) continue;
        const auto& entries = table.at("entries");
        const std::string spec = w.at(key);
        // lane wallrates3: a brace row the frame does not make (鉄筋の筋かい: frame_member false) is not compared
        if (entries.contains(spec) && entries.at(spec).value("brace", false) && entries.at(spec).value("frame_member", true))
          return true;
      }
      return false;
    };
    // Lane codereview14: for the screen (support_only): a 筋かい's wall is off when one of its own runs through an opening, by the same
    // question and in the same words as below; an opening it only passes under was marked off beside a wall that counts.
    if (supportOnly && hasTimberFrame(d, scoped ? frame : std::string())) {
      std::map<std::string, std::string> through;
      for (const auto& m : doc::membersThroughOpenings(d).members)
        if (m.kind == "brace") through[m.id] = m.hostName + " の " + m.opening;
      const auto braces = through.empty() ? decltype(frameBraces(d, std::string())){} : frameBraces(d, scoped ? frame : std::string());
      std::size_t index = 0;
      for (const auto& w : in.at("walls")) {
        Wall& wall = walls[index++];
        if (through.empty() || !wall.geometric || wall.semi || !isBrace(w)) continue;
        std::optional<double> foot;
        for (const auto& level : d.settings().levels)
          if (doc::levelNameOfFloor(level.name, wall.floor) && (!foot || level.elevation < *foot)) foot = level.elevation;
        const bool alongX = wall.direction == "X";
        std::set<std::string> places;
        for (const auto& b : braces) {
          if (!b.evaluable || b.alongX != alongX || !through.count(b.id) || !foot || b.low.at.Z() < *foot - 400) continue;
          bool upper = false;  // of a storey over this one
          for (const auto& other : in.at("floors"))
            for (const auto& level : d.settings().levels)
              upper = upper || (doc::levelNameOfFloor(level.name, other.value("id", std::string())) && level.elevation > *foot + 1500 && b.low.at.Z() >= level.elevation - 400);
          const double s0 = std::min(alongX ? b.a.X() : b.a.Y(), alongX ? b.b.X() : b.b.Y()), s1 = std::max(alongX ? b.a.X() : b.a.Y(), alongX ? b.b.X() : b.b.Y());
          if (upper || std::abs((alongX ? b.a.Y() : b.a.X()) - wall.line) > 60 || std::abs((alongX ? b.b.Y() : b.b.X()) - wall.line) > 60 ||
              std::min(s1, wall.b) - std::max(s0, wall.a) < 1)
            continue;
          places.insert(through.at(b.id));
        }
        std::string where;
        for (const auto& p : places) where += (where.empty() ? "" : "、") + p;
        if (!where.empty()) wall.result["through_opening"] = where;
      }
    }
    if (!supportOnly && hasTimberFrame(d, scoped ? frame : std::string())) {
      const auto braces = frameBraces(d, scoped ? frame : std::string());
      std::vector<double> storeyFeet;
      {
        std::vector<double> feet;
        for (const auto& b : braces)
          if (b.evaluable) feet.push_back(b.low.at.Z());
        std::sort(feet.begin(), feet.end());
        for (double z : feet)
          if (storeyFeet.empty() || z - storeyFeet.back() > 400) storeyFeet.push_back(z);
      }
      const auto& floorList = in.at("floors");
      const auto levelOf = [&](const std::string& floor) -> std::optional<double> {
        std::optional<double> z;
        for (const auto& level : d.settings().levels) {
          if (!doc::levelNameOfFloor(level.name, floor)) continue;  // lane bugfix5: 「1階」「1F」 too
          if (!z || level.elevation < *z) z = level.elevation;
        }
        return z;
      };
      std::vector<std::optional<double>> floorLevels;
      bool byLevels = !floorList.empty();
      for (const auto& fl : floorList) {
        floorLevels.push_back(levelOf(fl.value("id", std::string())));
        byLevels = byLevels && floorLevels.back().has_value();
      }
      const auto storeyOf = [&](double z) {
        int k = -1;
        if (byLevels) {
          for (std::size_t i = 0; i < floorLevels.size(); ++i)
            if (z >= *floorLevels[i] - 400) k = static_cast<int>(i);
          return k;
        }
        for (std::size_t i = 0; i < storeyFeet.size(); ++i)
          if (z >= storeyFeet[i] - 400) k = static_cast<int>(i);
        return k;
      };
      // Lane facepanel (M-7): a wall whose 面材 the frame was asked to make (add_bearing_wall: its panel and bearing_wall
      // record) is counted only as the frame has it: its sheets (wall_panel, bearing_wall = its id).
      {
        std::map<std::string, int> sheets, onFloor, received;
        std::map<std::string, int> sheets2, onFloor2, received2;  // lane refbuild1: the other face's (panel_face 2)
        for (const auto& o : d.objects())
          if (o.attributes.count("kind") && o.attributes.at("kind") == "wall_panel" && o.attributes.count("bearing_wall")) {
            if (o.attributes.count("panel_face") && o.attributes.at("panel_face") == "2") {
              const std::string& id = o.attributes.at("bearing_wall");
              ++sheets2[id];
              if (o.attributes.count("panel_on_floor") && o.attributes.at("panel_on_floor") == "true") ++onFloor2[id];
              if (o.attributes.count("panel_floor_receiver") && o.attributes.at("panel_floor_receiver") == "true") ++received2[id];
              continue;
            }
            ++sheets[o.attributes.at("bearing_wall")];
            if (o.attributes.count("panel_on_floor") && o.attributes.at("panel_on_floor") == "true") ++onFloor[o.attributes.at("bearing_wall")];
            if (o.attributes.count("panel_floor_receiver") && o.attributes.at("panel_floor_receiver") == "true")
              ++received[o.attributes.at("bearing_wall")];  // lane wallrates2
          }
        const auto ratioOf = [&](const json& spec) {
          const auto& entries = table.at("entries");
          return entries.contains(spec.get<std::string>()) ? entries.at(spec.get<std::string>()).value("ratio", 0.0) : 0.0;
        };
        std::size_t k = 0;
        for (const auto& w : in.at("walls")) {
          Wall& wall = walls[k++];
          if (!w.contains("panel") || !w.contains("bearing_wall") || table.is_null()) continue;
          const std::string id = w.at("id");
          wall.result["frame_panels"] = sheets.count(id) ? sheets.at(id) : 0;
          if (!sheets.count(id))
            wall.result["reasons"].push_back("架構に、この壁の面材の板がありません（壁量は架構の面材と照らして数えます。add_bearing_wall で入れ直します）");
          const bool both = w.contains("panel2");  // lane refbuild1: 両面
          if (both) {
            wall.result["frame_panels_other_face"] = sheets2.count(id) ? sheets2.at(id) : 0;
            if (!sheets2.count(id))
              wall.result["reasons"].push_back("架構に、この壁の反対の面の面材の板がありません（add_bearing_wall で入れ直します）");
          }
          // Lane refbuild2: a sheet cut around the end of another wall's まぐさ・窓台: the notice's nails (外周の間隔) must go on
          // past the cut; else, and for a hole inside a sheet (the notice says nothing of one), not evaluated.
          for (const auto& o : d.objects()) {
            const auto cut = o.attributes.find("panel_notch");
            if (cut == o.attributes.end() || !o.attributes.count("bearing_wall") || o.attributes.at("bearing_wall") != id) continue;
            const bool face2 = o.attributes.count("panel_face") && o.attributes.at("panel_face") == "2";
            const json spec = w.value(face2 ? "panel2" : "panel", json::object());
            const double edge = spec.value("edge_spacing_mm", 0.0);
            const double gap = cut->second == "hole" ? 0 : std::atof(cut->second.c_str());
            if (gap > 0 && edge > 0 && gap <= edge + 0.5) {
              wall.result["panel_notches"] = "直交する壁のまぐさ・窓台や小屋組の材・火打の所を欠き込んだ板があります。くぎは欠き込みの縁から 15 mm の所にも打ち、外周の間隔を守ります";
              continue;
            }
            const std::string why = std::string(face2 ? "反対の面の" : "") + "面材に、直交する壁のまぐさ・窓台や小屋組の材・火打が当たる所の" +
                (cut->second == "hole" ? "穴があります（板の途中。告示1100号に穴の決まりは無い）"
                                       : "欠き込みがあり、くぎが " + cut->second + " mm あいて、外周の間隔 " + std::to_string(std::lround(edge)) +
                                             " mm 以下を守れません（告示1100号 別表第二(ろ)欄）") +
                "。未評価。" +
                (o.attributes.count("panel_notch_brace")
                     ? "火打が当たっています。火打の来ない隣の柱間へ耐力壁を移すか、筋かいの壁にします。面材を反対の面に張ると当たらない事もあります"
                       "（panel の side：inside＝室内側、outside＝屋外側。床の上に立つ面材は受け材が火打に当たる事があり、その時は入れる前に断ります）"
                     : std::string("面材を張る面を変えるか、当たる柱間を別の壁に分けて入れます"));
            auto& reasons = wall.result["reasons"];
            if (std::find(reasons.begin(), reasons.end(), json(why)) == reasons.end()) reasons.push_back(why);
          }
          // Lane refbuild4: a sheet stopped in an inside corner on a 受け材: in none of the notice's items (第一第四号 is a wall
          // with 受け材 all round): not evaluated.
          for (const auto& o : d.objects())
            if (o.attributes.count("panel_corner") && o.attributes.count("bearing_wall") && o.attributes.at("bearing_wall") == id) {
              wall.result["reasons"].push_back("面材の端が、入隅の受け材に留まっています（周の 1 辺だけ受け材）。告示1100号には、周の全部を柱・横架材に留める壁（第一第二号）と"
                                               "周の全部を受け材に留める壁（第一第四号）の決まりだけがあり、混ざった壁の倍率は書かれていません。未評価。どちらかの壁の面材を反対の面に張るか、"
                                               "入隅の柱間だけを別の壁に分けて入れれば、残りの壁は数えられます");
              break;
            }
          // A sheet standing on the floor (床勝ち): lane wallrates2: 告示1100号 第一第六号 (447号 新旧対照表 p.5, 別表第四
          // pp.24-27, read 2026-12-18): counted at 別表第四's ratio when every such sheet stands on the frame's 受け材 and its
          // material is in 別表第四; else not counted, told why.
          if (onFloor.count(id)) {
            const json& fr = panelData().at("floor_receiver");
            const std::string item = w.at("panel").value("item", std::string());
            if (!fr.at("items").contains(item))
              wall.result["reasons"].push_back("面材の足元が床の上です（床勝ち）。この材料は告示1100号 別表第四（床勝ちの面材：第一第六号）に無いので、耐力壁として数えません");
            else if ((received.count(id) ? received.at(id) : 0) < onFloor.at(id))
              wall.result["reasons"].push_back("面材の足元が床の上です（床勝ち）。架構に、足元の受け材の無い板があります（告示1100号 第一第六号：床下地材の上から横架材に N75 で打ち付けた受け材。"
                                               "床の下に土台・胴差・梁が無い柱間には作りません）。未評価。受け材のある柱間だけを別の壁として分けて入れれば、その壁は数えられます");
            else {
              const json& row = fr.at("items").at(item);
              const double r4 = row.at("ratio").get<double>();
              const double brace = wall.result.value("brace_ratio", 0.0);
              // The other face's part (lane refbuild1: both faces) stays with it.
              const double other = both ? std::max(0.0, wall.result.value("other_ratio", 0.0) - ratioOf(w.at("spec"))) : 0.0;
              wall.result["other_ratio"] = r4 + other;
              wall.result["ratio"] = std::min(7.0, brace + r4 + other);
              wall.result["floor_receiver"] = {{"row", "告示1100号 別表第四" + row.at("row").get<std::string>()}, {"ratio", r4},
                                               {"basis", "第一第六号（床勝ち：床下地材の上から横架材に打ち付けた受け材）。447号 新旧対照表 pp.24-27（2026-12-18 確認）"}};
            }
          }
          if (both && onFloor2.count(id)) {  // lane refbuild1: the same for the other face
            const json& fr = panelData().at("floor_receiver");
            const std::string item = w.at("panel2").value("item", std::string());
            if (!fr.at("items").contains(item))
              wall.result["reasons"].push_back("反対の面の面材の足元が床の上です（床勝ち）。この材料は告示1100号 別表第四（床勝ちの面材：第一第六号）に無いので、耐力壁として数えません");
            else if ((received2.count(id) ? received2.at(id) : 0) < onFloor2.at(id))
              wall.result["reasons"].push_back("反対の面の面材の足元が床の上です（床勝ち）。架構に、足元の受け材の無い板があります（告示1100号 第一第六号）。未評価。受け材のある柱間だけを別の壁として分けて入れれば、その壁は数えられます");
            else {
              const json& row = fr.at("items").at(item);
              const double r4 = row.at("ratio").get<double>();
              const double sum = std::max(0.0, wall.result.value("other_ratio", 0.0) - ratioOf(w.at("spec2"))) + r4;
              wall.result["other_ratio"] = sum;
              wall.result["ratio"] = std::min(7.0, wall.result.value("brace_ratio", 0.0) + sum);
              wall.result["floor_receiver_other_face"] = {{"row", "告示1100号 別表第四" + row.at("row").get<std::string>()}, {"ratio", r4}};
            }
          }
        }
      }
      std::size_t index = 0;
      for (const auto& w : in.at("walls")) {
        Wall& wall = walls[index++];
        if (!wall.geometric || wall.semi || !isBrace(w)) continue;
        int floorIndex = -1;
        for (std::size_t i = 0; i < floorList.size(); ++i)
          if (floorList[i].value("id", std::string()) == wall.floor) floorIndex = static_cast<int>(i);
        const bool alongX = wall.direction == "X";
        std::vector<std::pair<double, double>> spans;
        // Lane lawsafe1: what the wall's 筋かい is (告示1100号 別表第一: its section, たすき掛け or not), against the frame's: a cross
        // with one of its braces taken away, or a thinner one, was still counted at the specification's ratio.
        std::vector<std::pair<double, double>> lean[2];  // the braces rising along the axis, and falling
        std::string pattern, thin;
        double needThick = 0, needWide = 0;
        for (const char* key : {"spec", "spec2"}) {
          if (!w.contains(key) || !w.at(key).is_string()) continue;
          const json& kinds = bearingWallKinds().at("kinds");
          const auto kind = kinds.find(w.at(key).get<std::string>());
          if (kind == kinds.end() || !kind->contains("brace_section")) continue;
          pattern = kind->value("pattern", std::string());
          double s = 0, t = 0;
          if (std::sscanf(kind->at("brace_section").get<std::string>().c_str(), "TIMBER-%lfx%lf", &s, &t) == 2)
            needThick = std::min(s, t), needWide = std::max(s, t);
        }
        json found = json::array();
        std::string missingPosts;
        double leastBay = 1e300;  // lane structaudit2: the narrowest braced bay the frame has on this wall
        for (const auto& b : braces) {
          if (!b.evaluable || b.alongX != alongX || storeyOf(b.low.at.Z()) != floorIndex) continue;
          const double acrossA = alongX ? b.a.Y() : b.a.X(), acrossB = alongX ? b.b.Y() : b.b.X();
          if (std::abs(acrossA - wall.line) > 60 || std::abs(acrossB - wall.line) > 60) continue;
          const double s0 = std::min(alongX ? b.a.X() : b.a.Y(), alongX ? b.b.X() : b.b.Y());
          const double s1 = std::max(alongX ? b.a.X() : b.a.Y(), alongX ? b.b.X() : b.b.Y());
          if (std::min(s1, wall.b) - std::max(s0, wall.a) < 1) continue;
          spans.push_back({std::max(s0, wall.a), std::min(s1, wall.b)});
          leastBay = std::min(leastBay, s1 - s0);
          found.push_back(b.id);
          {  // lane decided1: from the top of the 横架材 under its foot to the top of the one over its head (as add_bearing_wall measures it)
            const auto topOf = [&](const BraceEnd& end) {
              std::optional<double> top;
              for (const auto& h : end.horizontals)
                if (const auto* timber = d.find(h)) {
                  double x0, y0, z0, x1, y1, z1;
                  lineBounds(d, *timber).Get(x0, y0, z0, x1, y1, z1);
                  top = std::max(top.value_or(z1), z1);
                }
              return top;
            };
            const auto under = topOf(b.low), over = topOf(b.high);
            if (under && over) wall.frameHeight = std::max(wall.frameHeight, std::round(*over - *under));
            wall.frameBay = wall.frameBay > 0 ? std::min(wall.frameBay, std::round(s1 - s0)) : std::round(s1 - s0);
          }
          lean[(alongX ? b.low.at.X() < b.high.at.X() : b.low.at.Y() < b.high.at.Y()) ? 0 : 1].push_back(spans.back());
          if (const auto* o = d.find(b.id); o && needThick > 0) {
            const auto made = frameMemberObject(d, *o);
            const auto* bar = std::get_if<doc::LinearMember>(&(made ? *made : *o).recipe.base);
            if (bar && (std::min(bar->section.width, bar->section.depth) < needThick - 1e-6 || std::max(bar->section.width, bar->section.depth) < needWide - 1e-6))
              thin += (thin.empty() ? "" : "、") + b.name;
          }
          for (const auto* e : {&b.low, &b.high})
            if (e->posts.empty())
              missingPosts += (missingPosts.empty() ? "" : "、") + b.name + "（" + std::to_string(std::llround(e->at.X())) + ", " +
                              std::to_string(std::llround(e->at.Y())) + "）";
        }
        // Lane auditfix1 (審査 A-4; 令第46条第1項・第4項): a brace drawn through a door or a window cannot be there: its wall is
        // not counted (未評価), with the opening named, until the brace or the opening is moved.
        if (!found.empty()) {
          std::set<std::string> places;
          for (const auto& m : doc::membersThroughOpenings(d).members)
            if (m.kind == "brace" && std::find(found.begin(), found.end(), json(m.id)) != found.end()) places.insert(m.hostName + " の " + m.opening);
          if (!places.empty()) {
            std::string where;
            for (const auto& p : places) where += (where.empty() ? "" : "、") + p;
            wall.result["through_opening"] = where;
            wall.result["reasons"].push_back("筋かいが開口（" + where + "）の中を通っています。耐力壁として数えません（開口か筋かいの位置を動かす）");
          }
        }
        const auto reachOf = [&](std::vector<std::pair<double, double>>& list) {
          std::sort(list.begin(), list.end());
          double to = wall.a;
          for (const auto& [s0, s1] : list)
            if (s0 <= to + 2) to = std::max(to, s1);
          return to;
        };
        const double reach = reachOf(spans);
        wall.result["frame_braces"] = found;
        if (pattern != "cross" && lean[0].empty() != lean[1].empty()) wall.result["brace_upper_end"] = (lean[1].empty() ? "+" : "-") + wall.direction;  // lane gable1
        if (reach < wall.b - 2)
          wall.result["reasons"].push_back(
              "架構に、この区間を埋める筋かいがありません（壁量は架構の筋かいと照らして数えます。generate_frame の braces で入れます）");
        // Lane structaudit2: 3.5 Ld / Ho (告示1100号 別表第一) takes the braced bay's own Ld: a wider bay_mm would lessen it too little.
        if (wall.result.contains("bay_mm") && leastBay < wall.result.at("bay_mm").get<double>() - 10)
          wall.result["reasons"].push_back("筋かいの柱間隔（bay_mm " + std::to_string(std::llround(wall.result.at("bay_mm").get<double>())) + "mm）が、架構の筋かいの柱間隔（" +
                                           std::to_string(std::llround(leastBay)) + "mm）より広くなっています（高さによる低減が足りなくなります）");
        else if (pattern == "cross" && (reachOf(lean[0]) < wall.b - 2 || reachOf(lean[1]) < wall.b - 2))  // lane lawsafe1
          wall.result["reasons"].push_back("壁の仕様はたすき掛けですが、架構の筋かいは片方の向きだけです（もう 1 本を入れるか、壁の仕様を片掛けにします）");
        if (!thin.empty())  // lane lawsafe1
          wall.result["reasons"].push_back("架構の筋かいの断面が、壁の仕様より小さいです（筋かいか壁の仕様を直します）：" + thin);
        if (!missingPosts.empty())
          wall.result["reasons"].push_back("筋かいの端に柱がありません（建築基準法施行令 第45条第3項・平12建告1460号 第一号）：" +
                                           missingPosts);
      }
    }
    // Lane structaudit2: a wall of 面材 etc. (or a 準耐力壁等) whose interval has a door or a window of the model in it is no wall of
    // 倍率 x length: not counted (未評価), the opening named, as a 筋かい through an opening above. A 腰壁・垂れ壁's opening is the one
    // between its boards. A wall of 筋かい alone was looked at with the frame's braces.
    {
      const auto& floorList = in.at("floors");
      const auto levelOf = [&](const std::string& floor) {
        std::optional<double> z;
        for (const auto& level : d.settings().levels)
          if (doc::levelNameOfFloor(level.name, floor) && (!z || level.elevation < *z)) z = level.elevation;
        return z;
      };
      std::vector<doc::OpeningRow> openings;
      if (!walls.empty()) openings = doc::openingSchedule(d).rows;
      std::size_t index = 0;
      for (const auto& w : in.at("walls")) {
        Wall& wall = walls[index++];
        if (openings.empty()) break;
        if (!wall.geometric || wall.result.contains("through_opening")) continue;
        if (!wall.semi && wall.result.value("other_ratio", 0.0) <= 0 && !wall.result.contains("frame_note")) continue;
        const auto low = levelOf(wall.floor);
        double high = 1e300;
        for (const auto& f : floorList)
          if (const auto z = levelOf(f.value("id", std::string())); z && low && *z > *low + 1) high = std::min(high, *z);
        double openHeight = 1e300;  // a 準耐力壁等: the height left between or beside its boards
        if (wall.semi) {
          const auto& s = w.at("semi");
          double cover = 0;
          for (const auto& l : s.at("layers")) {
            double heights = 0;
            for (const auto& h : l.at("heights_mm")) heights += h.get<double>();
            cover = std::max(cover, heights);
          }
          openHeight = s.at("clear_height_mm").get<double>() - cover;
        }
        const bool alongX = wall.direction == "X";
        std::set<std::string> places;
        for (const auto& r : openings) {
          const double across = alongX ? r.normal.Y() : r.normal.X();
          if (std::abs(across) < 0.99 || r.width <= 0 || r.height <= 0) continue;
          if (low ? std::min(high, r.bottom + r.height) - std::max(*low, r.bottom) < 100
                  : floorList.size() > 1 && !doc::levelNameOfFloor(r.level, wall.floor))
            continue;
          const double depth = (wall.line - (alongX ? r.center.Y() : r.center.X())) * across;  // from the face it was cut from, outwards
          if (depth > 50 || depth < -r.depth - 50) continue;
          const double middle = alongX ? r.center.X() : r.center.Y();
          if (std::min(wall.b, middle + r.width / 2) - std::max(wall.a, middle - r.width / 2) <= 60) continue;  // the frame of one beside it
          if (wall.semi && r.height <= openHeight + 60) continue;
          places.insert(r.hostName + " の " + (r.mark.empty() ? "開口" + std::to_string(r.index) : r.mark));
        }
        if (places.empty()) continue;
        std::string where;
        for (const auto& p : places) where += (where.empty() ? "" : "、") + p;
        wall.result["opening_in_wall"] = where;
        wall.result["panel_opening"] = where;  // lane wallmove1's word for the same (the panel's list, the drawings)
        wall.result["reasons"].push_back("壁の区間の中に開口（" + where + "）があります。倍率×長さの耐力壁として数えません（壁の区間を開口の外までにするか、開口の位置を動かす）");
      }
    }
    // Lane structaudit2: the height a 筋かい is reduced by (over 3200 mm), against the columns at the wall's ends: a lower one escaped it.
    {
      const auto& floorList = in.at("floors");
      const auto levelOf = [&](const json& f) {
        std::optional<double> z;
        for (const auto& level : d.settings().levels)
          if (doc::levelNameOfFloor(level.name, f.value("id", std::string())) && (!z || level.elevation < *z)) z = level.elevation;
        return z;
      };
      std::optional<doc::FramePosts> posts;
      std::size_t index = 0;
      for (const auto& w : in.at("walls")) {
        Wall& wall = walls[index++];
        if (!wall.geometric || wall.semi || wall.result.value("brace_ratio", 0.0) <= 0 || !w.contains("height_mm") || !w.at("height_mm").is_number()) continue;
        std::size_t at = 0;
        while (at < floorList.size() && floorList[at].value("id", std::string()) != wall.floor) ++at;
        if (at >= floorList.size()) continue;
        const auto low = levelOf(floorList[at]);
        if (!low) continue;
        const auto next = at + 1 < floorList.size() ? levelOf(floorList[at + 1]) : std::nullopt;
        if (!posts) posts = doc::framePosts(d);
        const double height = w.at("height_mm").get<double>();
        const auto real = doc::wallPostLength(*posts, *low, next, wall.direction == "X", wall.line, wall.a, wall.b);
        const auto beams = doc::wallBeamHeight(*posts, *low, next, wall.direction == "X", wall.line, wall.a, wall.b);
        if (beams && *beams > 3200 && height < *beams - doc::kHeightShort)
          wall.result["reasons"].push_back("壁の高さ（height_mm " + std::to_string(std::llround(height)) + "mm）が、モデルの横架材の上端の間の高さ（" + std::to_string(std::llround(*beams)) +
                                           "mm）より小さくなっています（3200mm を超える筋かいの低減が足りなくなります。壁量の窓の「モデルの高さを入れる」で直せます）");
        else if (real && height < *real * doc::kHeightOfPosts)
          wall.result["reasons"].push_back("壁の高さ（height_mm " + std::to_string(std::llround(height)) + "mm）が、壁の端の柱の長さ（モデル " + std::to_string(std::llround(*real)) +
                                           "mm）より小さくなっています（筋かいの高さによる低減が足りなくなります）");
      }
    }
    json bands = json::array();
    // Lane wallmove1 (docs/lanes/wallmove1.md): every wall of the calculation (筋かい・面材・準耐力壁等) against the walls drawn: one
    // whose wall was moved, deleted, made shorter or lowered stayed counted where it was, told as enough. Compared in a
    // storey where any wall is drawn; one with none (a frame alone, or not drawn yet) keeps the person's word, but for a wall
    // put in on a drawn one (its host). A 準耐力壁 (not a 腰壁・垂れ壁) with an opening in
    // its interval is not counted either: its boards are not whole there.
    {
      const auto drawn = drawnWalls(d);
      const auto& list = in.at("floors");
      std::vector<std::optional<double>> base(list.size());
      std::optional<double> eaves;  // the frame's 桁天端, over the last storey
      for (const auto& l : d.settings().levels)
        if (l.name.find("桁天端") != std::string::npos && (!eaves || l.elevation > *eaves)) eaves = l.elevation;
      for (std::size_t k = 0; k < list.size(); ++k) {
        const std::string id = list[k].value("id", std::string());
        int n = doc::floorLevelStorey(list[k].value("name", id));
        if (n == 0) n = doc::floorLevelStorey(id + "FL");
        for (const auto& l : d.settings().levels)
          if (n != 0 && doc::floorLevelStorey(l.name) == n && (!base[k] || l.elevation < *base[k])) base[k] = l.elevation;
      }
      std::optional<std::vector<doc::OpeningRow>> openings;  // read only when a 準耐力壁 asks
      std::size_t entry = 0;
      for (Wall& wall : walls) {
        const json& given = in.at("walls")[entry++];
        if (!wall.geometric) continue;
        const auto at = std::find_if(list.begin(), list.end(), [&](const json& f) { return f.value("id", std::string()) == wall.floor; });
        if (at == list.end()) continue;
        const auto k = static_cast<std::size_t>(at - list.begin());
        if (!base[k]) continue;
        WallInterval where;
        where.alongX = wall.direction == "X", where.line = wall.line, where.a = wall.a, where.b = wall.b, where.z0 = *base[k];
        if (k + 1 < list.size()) where.z1 = base[k + 1];
        else if (eaves && *eaves > *base[k] + 1500) where.z1 = eaves;
        where.partial = wall.result.value("semi_part", std::string()) == "腰壁・垂れ壁";
        if (supportOnly)
          bands.push_back({{"wall", entry - 1}, {"along_x", where.alongX}, {"line", where.line}, {"a", std::min(where.a, where.b)}, {"b", std::max(where.a, where.b)},
                           {"z0", where.z0}, {"z1", where.z1 ? *where.z1 : where.z0 + 2400}});
        const bool drawnHere = std::any_of(drawn.begin(), drawn.end(), [&](const DrawnWall& w) {
          return w.z1 > where.z0 + 300 && w.z0 < where.z0 + (where.z1 ? *where.z1 - where.z0 : 2400) / 2;
        });
        if (!drawnHere && !(given.contains("bearing_wall") && given.at("bearing_wall").value("host", json()).is_string())) continue;
        if (const std::string why = wallMissing(drawn, where); !why.empty()) {
          wall.result["no_drawn_wall"] = why;
          wall.result["place"] = placeOf(d, wall);
          wall.result["reasons"].push_back(why + "。耐力壁として数えません");
          continue;
        }
        if (where.partial || !wall.semi) continue;  // (a brace's: with the frame's braces, above)
        if (!openings) openings = doc::openingSchedule(d).rows;
        for (const doc::OpeningRow& r : *openings) {
          const bool alongX = where.alongX;
          if (r.width <= 0 || std::abs(alongX ? r.normal.X() : r.normal.Y()) > 1e-3 || std::abs(r.normal.Z()) > 1e-6) continue;
          const double across = alongX ? (wall.line - r.center.Y()) * r.normal.Y() : (wall.line - r.center.X()) * r.normal.X();
          const double middle = alongX ? r.center.X() : r.center.Y();
          if (across < -r.depth - 50 || across > 50 || r.center.Z() < where.z0 - 1 || (where.z1 && r.center.Z() >= *where.z1)) continue;
          if (std::min(middle + r.width / 2, wall.b) - std::max(middle - r.width / 2, wall.a) <= 1) continue;
          const std::string why = "準耐力壁の区間に開口（" + r.hostName + "）があります";
          if (wall.result.contains("panel_opening")) break;
          wall.result["panel_opening"] = r.hostName;
          wall.result["place"] = placeOf(d, wall);
          wall.result["reasons"].push_back(why + "。準耐力壁として数えません（腰壁・垂れ壁なら、高さを入れ直します）");
          break;
        }
      }
    }
    if (supportOnly) {
      for (auto& b : bands) {  // docs/lanes/uiwin2.md
        const json& r = walls[b.at("wall").get<std::size_t>()].result;
        b["off"] = r.contains("no_drawn_wall") || r.contains("through_opening") || r.contains("panel_opening");
        b.erase("wall");
      }
      return json{{"walls_off", wallsOffOf(d, in, walls)}, {"bands", bands}}.dump();
    }
    // Two designations on the same physical interval cannot earn twice the
    // resistance, even with different specifications or reversed endpoints.
    // Lane structaudit2: lines less than 60 mm apart are one wall (a post is wider): 1 mm off was counted twice.
    for (std::size_t i = 0; i < walls.size(); ++i)
      for (std::size_t j = i + 1; j < walls.size(); ++j) {
        auto& a = walls[i];
        auto& b = walls[j];
        if (a.geometric && b.geometric && a.floor == b.floor && a.direction == b.direction &&
            // Lane lawsafe1: a few mm apart it is the same wall entered twice (60 mm, as the frame's braces are matched).
            std::abs(a.line - b.line) <= 60 && std::min(a.b, b.b) - std::max(a.a, b.a) > (std::abs(a.line - b.line) < .001 ? .001 : 1.0)) {
          // Lane gridframe (docs/lanes/gridframe.md): one 耐力壁 and one 準耐力壁等 on the same interval are two walls of
          // one frame (a braced bay with せっこうボード on its inner face: 熊本の作成例 0-10 の「A」と「a」), each counted -
          // 告示1100号 第二: the ratios of 第一各号 (第十二号: 準耐力壁等) used together are summed, 7 at most (as read in
          // docs/research/wood_walls_columns_2025.md §3). Two 耐力壁 or two 準耐力壁等 there still cannot earn twice.
          if (a.semi != b.semi) {
            const bool evaluable = a.result["reasons"].empty() && b.result["reasons"].empty() && a.result.contains("ratio") &&
                                   b.result.contains("ratio") && a.result["ratio"].is_number() && b.result["ratio"].is_number();
            if (!evaluable || a.result["ratio"].get<double>() + b.result["ratio"].get<double>() <= 7 + 1e-9) {
              (a.semi ? a : b).result["with_bearing_wall"] = (a.semi ? b : a).result.value("id", std::string());
              continue;
            }
            a.result["reasons"].push_back("耐力壁と準耐力壁等を併用した倍率の和が 7 を超えています（告示1100号 第二）");
            b.result["reasons"].push_back("耐力壁と準耐力壁等を併用した倍率の和が 7 を超えています（告示1100号 第二）");
            continue;
          }
          a.result["reasons"].push_back("同じ区間に壁指定が重複しています");
          b.result["reasons"].push_back("同じ区間に壁指定が重複しています");
        }
      }
    json parts = json::array();
    const bool roundHalf = in.value("ratio_rounding", std::string("floor")) == "round";
    for (auto& w : walls) {
      if (w.result["reasons"].empty()) {
        w.result["status"] = "evaluated";
        // Lane sectab (申1): the ratio as the tables write it (2 decimals: cut, or rounded when chosen), then multiplied.
        if (w.result.contains("ratio") && w.result["ratio"].is_number()) {
          const double raw = w.result["ratio"].get<double>();
          const double hundredths = roundHalf ? std::floor(raw * 100 + 0.5 + 1e-9) : std::floor(raw * 100 + 1e-9);
          if (std::abs(hundredths / 100 - raw) > 1e-12) w.result["ratio_unrounded"] = raw;
          w.result["ratio"] = hundredths / 100;
        }
        w.result["effective_m"] =
            w.result["length_mm"].get<double>() * w.result["ratio"].get<double>() / 1000;
      }
      parts.push_back(w.result);
    }
    json rows = json::array();
    const auto& floors = in.at("floors");
    const bool inOrder = wallFloorsInOrder(floors);  // lane lawsafe1: Σwi is summed from the last floor down
    constexpr const char* kFloorOrder = "階の順が下から上になっていません（1 階を先に入れます）";
    // Lane rebarloft (docs/lanes/rebarloft.md): 告示1100号 第三 第1項一号・第2項: the attic storages' 小屋裏面積 added to
    // the floor area of their storey and every storey under it (Af of Lw and the area it is multiplied by).
    const auto attics = doc::atticWallShares(d, floors);
    std::vector<double> atticOf(floors.size(), 0.0);
    std::vector<std::string> atticWords(floors.size());
    for (const auto& share : attics)
      for (int k = 0; k <= share.floor && k < static_cast<int>(floors.size()); ++k) {
        if (share.a <= 0) continue;
        atticOf[static_cast<std::size_t>(k)] += share.a;
        atticWords[static_cast<std::size_t>(k)] += (atticWords[static_cast<std::size_t>(k)].empty() ? "" : "／") + share.basis;
      }
    // Lane lw1 (docs/lanes/lw1.md): Σwi of 告示1100号 第三 第1項第一号 (令和7年国交告第215号) from the model's parts
    // (sbr/doc/Loads.h seismicStoreyLoads, the rows of 令第84条 and 令第85条 (は)), each storey's own weight w plus the
    // storeys above it. The person's values win where they are given: lw_cm_m2 (Lw itself), weight_kn (Σwi). The floor
    // area Afi is area_m2 when given, else the model's 法の床面積 of the storey; the 小屋裏面積 is added as before.
    const json lwOptions = in.value("lw_options", json::object());
    const bool roundUp = lwOptions.value("round_up", false), performanceArea = lwOptions.value("performance_area", false),
               snowOption = lwOptions.value("snow", false);
    std::vector<double> modelAreaOf(floors.size(), -1.0), uncutAreaOf(floors.size(), -1.0), voidOf(floors.size(), 0.0);
    std::optional<doc::ShadowMeasure> modelHeight;  // lane houses6b (C-5): the 最高の高さ, measured once
    std::vector<std::string> modelLevelOf(floors.size());
    std::vector<std::optional<double>> ownOf(floors.size()), sumOf(floors.size());  // the model's w and Σw (kN)
    std::vector<json> ownParts(floors.size(), json::array()), ownMissing(floors.size(), json::array());
    json modelLoads;
    // Lane wallsafe1: a storey the area table does not read (walls that do not close), or one the inputs do not list, was left out
    // of Σwi without a word: the 1st storey of two came out with a one-storey house's weight. Named, and no Σwi.
    std::vector<std::string> leftOut;
    {
      const doc::AreaTable areas = doc::areaTable(d);
      std::vector<const doc::AreaRow*> storeys;
      for (const doc::AreaRow& r : areas.rows)
        if (r.enclosedKnown && r.legalKnown && !r.level.empty() && !r.basement) storeys.push_back(&r);
      std::vector<doc::SeismicStorey> seismic;
      std::vector<double> counted;  // lane wallsafe1: the floor levels of the storeys counted
      bool matched = true;
      for (std::size_t i = 0; i < floors.size(); ++i) {
        const json& f = floors[i];
        const std::string id = f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump();
        const std::string name = f.value("name", id);
        const doc::AreaRow* storey = nullptr;
        for (const doc::AreaRow* r : storeys)
          if (r->level == name) storey = r;
        // By order when the names differ: the lowest storeys (a 小屋裏物置 floored with a slab reads as one more level, on top).
        if (!storey && storeys.size() >= floors.size()) storey = storeys[i];
        if (!storey) {
          matched = false;
          continue;
        }
        counted.push_back(storey->elevation);
        modelAreaOf[i] = std::round(storey->legalFloor / 1e4) / 100;
        uncutAreaOf[i] = storey->legalFloor / 1e6;
        modelLevelOf[i] = storey->level;
        voidOf[i] = storey->voidArea / 1e6;
        const double area = number(f, "area_m2") ? f.at("area_m2").get<double>() : modelAreaOf[i];
        seismic.push_back({id, name, storey->elevation, area});
      }
      if (!floors.empty()) leftOut = doc::storeysLeftOut(d, counted);
      if (matched && !floors.empty()) {
        doc::ceilingsByVoid(seismic, voidOf);  // lane seismic1: a 吹抜け's ceiling is the upper storey's
        modelLoads = json::parse(doc::seismicStoreyLoads(d, seismic));
        const auto& list = modelLoads.at("storeys");
        // Lane structaudit1: what the model's Σwi would leave out in silence, on the safe side not worked out: a storey that is
        // not read, and a house whose roof is not in the model (その他の荷重 can stand for it).
        const std::vector<std::string> lost = doc::unreadStoreys(d);
        for (std::size_t i = 0; i < floors.size(); ++i) {
          const json& m = list.at(i);
          ownParts[i] = m.at("parts");
          const json& f = floors[i];
          // (その他の荷重 whose source says 「屋根」 stands for a roof that is not in the model: lane structmerge1)
          const std::string noRoof = m.value("no_roof", std::string());
          const bool roofGiven = !noRoof.empty() && number(f, "extra_kn", true) && f.at("extra_kn").get<double>() > 0 &&
                                 f.value("extra_source", std::string()).find("屋根") != std::string::npos;
          for (const json& words : m.at("missing"))
            if (!roofGiven || words != noRoof) ownMissing[i].push_back(words);
          for (const std::string& words : leftOut) ownMissing[i].push_back(words);
          for (const std::string& words : lost) {  // the same storey told once
            const std::string level = words.substr(0, words.find("："));
            if (std::none_of(leftOut.begin(), leftOut.end(), [&](const std::string& o) { return o.substr(0, o.find("：")) == level; })) ownMissing[i].push_back(words);
          }
          if (number(f, "extra_kn", true))
            ownParts[i].push_back({{"part", "その他"}, {"name", "その他の荷重（入力の値）"}, {"kn", f.at("extra_kn").get<double>()},
                                   {"basis", "入力の値 extra_kn。出典：" + f.at("extra_source").get<std::string>()}});
          if (snowOption) {
            if (number(f, "snow_kn", true))
              ownParts[i].push_back({{"part", "積雪"}, {"name", "積雪荷重（入力の値・法ではない（安全側の選び方））"}, {"kn", f.at("snow_kn").get<double>()},
                                     {"basis", "入力の値 snow_kn。出典：" + f.at("snow_source").get<std::string>()}});
            else
              ownMissing[i].push_back("積雪荷重を足す選び方にしたので、この階の積雪荷重 kN と出典（snow_kn・snow_source）が要ります");
          }
          if (!ownMissing[i].empty()) continue;
          double w = m.at("parts_kn").get<double>();
          if (number(f, "extra_kn", true)) w += f.at("extra_kn").get<double>();
          if (snowOption) w += f.at("snow_kn").get<double>();
          ownOf[i] = w;
        }
        for (std::size_t i = floors.size(); i-- > 0;) {
          if (!ownOf[i] || (i + 1 < floors.size() && !sumOf[i + 1])) continue;
          sumOf[i] = *ownOf[i] + (i + 1 < floors.size() ? *sumOf[i + 1] : 0.0);
        }
      }
    }
    // The Σw each storey uses (the person's weight_kn first) and where it is from.
    std::vector<std::optional<double>> weightOf(floors.size());
    std::vector<std::string> weightFrom(floors.size());
    for (std::size_t i = 0; i < floors.size(); ++i) {
      if (number(floors[i], "weight_kn")) {
        weightOf[i] = floors[i].at("weight_kn").get<double>();
        weightFrom[i] = "given";
      } else if (sumOf[i]) {
        weightOf[i] = *sumOf[i];
        weightFrom[i] = "model";
      }
    }
    const auto kn = [](double v) {
      char t[32];
      std::snprintf(t, sizeof t, "%.1f", v);
      return std::string(t);
    };
    const auto kn2 = [](double v) {
      char t[32];
      std::snprintf(t, sizeof t, "%.2f", v);
      return std::string(t);
    };
    for (std::size_t i = 0; i < floors.size(); ++i) {
      const auto& f = floors[i];
      for (const auto* direction : {"X", "Y"}) {
        json row = {{"floor", f.at("id")},       {"name", f.value("name", f.at("id"))},
                    {"direction", direction},    {"existing_m", nullptr},
                    {"known_existing_m", 0.0},   {"earthquake_m", nullptr},
                    {"wind_m", nullptr},         {"required_m", nullptr},
                    {"status", "not_evaluated"}, {"reasons", json::array()}};
        auto reason = [&](const char* s) { row["reasons"].push_back(s); };
        bool knownWalls = f.value("walls_complete", false);
        if (!knownWalls) reason("耐力壁の入力完了が未確認です");
        double existing = 0, bearing = 0, semi = 0;
        // Lane houses6a (the owner, 2026-12-26): walls not counted (未評価) no longer keep the storey and direction open when the walls
        // that are counted are enough without them (a lower bound: they are taken as nothing). Short without them: as before,
        // neither 「不足」 nor enough. The 四分割法 (quarterBalance) says so only where both its side parts are over 1.
        json uncounted = json::array(), uncountedWhy = json::array();
        std::string throughOpenings;  // a brace through an opening is to be put right all the same: in the words beside 「enough」 too
        for (const auto& w : walls)
          if (w.floor == f.at("id") && w.direction == direction) {
            if (w.result.at("effective_m").is_null()) {
              uncounted.push_back(w.result.at("id"));
              if (w.result.contains("through_opening"))  // lane auditfix1
                uncountedWhy.push_back("筋かいが開口（" + w.result.at("through_opening").get<std::string>() + "）の中を通る耐力壁があり、数えていません"),
                    throughOpenings += "。" + uncountedWhy.back().get<std::string>();
              else if (w.result.contains("no_drawn_wall")) {  // lane wallmove1: where each is, in the list after the words
                const json why = "描いた壁と合わない耐力壁があり、数えていません（耐力壁を今の壁に合わせます）";
                if (std::find(uncountedWhy.begin(), uncountedWhy.end(), why) == uncountedWhy.end()) uncountedWhy.push_back(why);
              } else
                uncountedWhy.push_back("未評価の耐力壁があります（内訳参照）");
            } else {
              existing += w.result.at("effective_m").get<double>();
              (w.semi ? semi : bearing) += w.result.at("effective_m").get<double>();
            }
          }
        const json leftOutWalls = leftOutOf(in, walls, f.at("id"), direction);  // lane wallpart1: by name, place and why
        if (!leftOutWalls.empty()) row["walls_left_out"] = leftOutWalls;
        if (!number(f, "area_m2") && modelAreaOf[i] > 0) row["area_used_m2"] = modelAreaOf[i];  // lane houses3: the model's, for the table
        // Lane mockreview3 (例題E・N): the area used is the model's own, rounded (66.25 of 66.248): the model's before rounding, for
        // the table to write it as the other sheets do (66.24).
        if (const double used = number(f, "area_m2") ? f.at("area_m2").get<double>() : modelAreaOf[i];
            uncutAreaOf[i] > 0 && std::abs(used - uncutAreaOf[i]) > 1e-6 && std::abs(used - uncutAreaOf[i]) < 0.0051)
          row["area_model_m2"] = uncutAreaOf[i];
        row["bearing_m"] = bearing;  // docs/339
        row["semi_m"] = semi;
        row["known_existing_m"] = existing;
        if (knownWalls && uncounted.empty()) row["existing_m"] = existing;
        if (table.is_null())
          reason("必要壁量の表がありません");
        else {
          const auto eq = table.value("earthquake", json());
          const auto wind = table.value("wind", json());
          // Lane lw1: the model's Σwi and Lw (shown even where the person's value is used, to compare).
          const double areaUsed = number(f, "area_m2") ? f.at("area_m2").get<double>() : modelAreaOf[i];
          json modelWeight = {{"own_parts", ownParts[i]}, {"missing", ownMissing[i]},
                              {"own_kn", ownOf[i] ? json(*ownOf[i]) : json(nullptr)}, {"sum_kn", sumOf[i] ? json(*sumOf[i]) : json(nullptr)}};
          json told = json::array();  // lane gable2: what was put in for a wall not drawn, and what could not be
          if (ownParts[i].is_array())
            for (const auto& p : ownParts[i])
              if (const std::string part = p.value("part", std::string()); part == "壁（描いていない妻の壁）" || part == "壁（要確認）")
                told.push_back(p.at("name").get<std::string>() + (part == "壁（要確認）" ? std::string() : "：" + p.at("basis").get<std::string>()));
          if (!told.empty()) modelWeight["undrawn_walls"] = told;
          if (!modelLoads.is_null()) {
            modelWeight["reading"] = modelLoads.at("reading");
            modelWeight["not_included"] = modelLoads.at("not_included");
            modelWeight["how"] = modelLoads.at("how");
          } else {
            modelWeight["missing"].push_back("壁量の階（名前・数）がモデルの階（レベル）と対応しません：モデルの荷重から Σwi を出せません");
            for (const std::string& name : leftOut) modelWeight["missing"].push_back(name);
          }
          for (std::size_t k = i + 1; k < floors.size(); ++k)
            if (!ownOf[k]) modelWeight["missing"].push_back(floors[k].value("name", std::string("上の階")) + " の重さが出ないので、この階の Σwi も出ません");
          row["seismic_weight"] = modelWeight;
          // The formula of 告示1100号 第三 with a Σw (route: given | model) -> {lw, ai, alpha, period, co, lines}.
          const auto formula = [&](const std::vector<std::optional<double>>& weights, std::vector<std::string>& why) -> std::optional<json> {
            if (!number(in, "height_m")) why.push_back("建物の高さ h（height_m。T = h(0.02+0.01α) に使います）が入っていません");
            if (!in.contains("co_designated") || !in.at("co_designated").is_boolean())
              why.push_back("区域の確認（C0：令第88条第2項の区域か。co_designated）が入っていません");
            if (areaUsed <= 0) why.push_back("床面積 Afi（area_m2。モデルの階からも出ません）");
            if (!weights[i]) why.push_back("Σwi（その階から上の重さ）が出ていません");
            else if (!weights[0])
              why.push_back("αi の分母になる " + floors[0].value("name", std::string("1階")) +
                            " の Σw（地上部分の全体の重さ）が出ていません（昭和55年建設省告示第1793号 第三。下の階の足りない物を入れます）");
            for (std::size_t k = 1; k < floors.size(); ++k)
              if (weights[k] && weights[k - 1] && *weights[k - 1] < *weights[k]) why.push_back("荷重の大小関係が不正です（下の階の Σwi が上の階より小さい）");
            if (!why.empty()) return std::nullopt;
            const double alpha = *weights[i] / *weights[0];
            const double h = in.at("height_m").get<double>();
            const double period = eq.at("period_per_height_m").get<double>() * h;
            const double ai = 1 + (1 / std::sqrt(alpha) - alpha) * 2 * period / (1 + 3 * period);
            const double co = eq.at(in.at("co_designated").get<bool>() ? "co_designated" : "co_normal");
            const double af = areaUsed + atticOf[i];
            double lw = ai * co * *weights[i] / (eq.at("denominator_cm").get<double>() * af);
            const double raw = lw;
            if (roundUp) lw = std::ceil(lw - 1e-9);
            char line[512];
            json lines = json::array();
            std::snprintf(line, sizeof line, "αi = Σwi / Σw1 = %.1f / %.1f = %.3f（昭和55年建設省告示第1793号 第三）", *weights[i], *weights[0], alpha);
            lines.push_back(line);
            std::snprintf(line, sizeof line, "T = h(0.02 + 0.01α) = %.3f × 0.03 = %.3f 秒（同告示 第二。α = 1：柱・はりの大部分が木造）", h, period);
            lines.push_back(line);
            // Lane houses6b (C-5): h is typed, the elevations' 最高の高さ is the model's: two figures on one set are told.
            if (i == 0) {
              if (!modelHeight) modelHeight = doc::shadowMeasure(d);
              if (modelHeight->known && modelHeight->heightMm && *modelHeight->heightMm > 0 && std::abs(*modelHeight->heightMm / 1000 - h) > 0.01) {
                std::snprintf(line, sizeof line, "要確認：h は入力の %.3f m です。モデルの最高の高さは %.3f m（%sから）で、違います（height_m を直すか、違う理由を確かめる）", h,
                              *modelHeight->heightMm / 1000, modelHeight->groundName.c_str());
                lines.push_back(line);
              }
            }
            std::snprintf(line, sizeof line, "Ai = 1 + (1/√αi − αi) × 2T/(1 + 3T) = %.3f", ai);
            lines.push_back(line);
            std::snprintf(line, sizeof line, "C0 = %.1f（令第88条第2項%s）", co, in.at("co_designated").get<bool>() ? "ただし書の区域" : "");
            lines.push_back(line);
            const int afPlaces = std::abs(af * 100 - std::round(af * 100)) > 1e-4 ? 3 : 2;  // lane mockreview3: 66.248 as the 求積図, not 66.25
            std::snprintf(line, sizeof line, "Afi = %.*f m²%s", afPlaces, af, atticOf[i] > 0 ? "（床面積＋小屋裏面積、告示1100号 第三 第2項）" : number(f, "area_m2") ? "（入力の値 area_m2）" : "（モデルの法の床面積）");
            lines.push_back(line);
            std::snprintf(line, sizeof line, "Lw = Ai·C0·Σwi / (0.0196·Afi) = %.3f × %.1f × %.1f / (0.0196 × %.*f) = %.2f cm/m²%s", ai, co, *weights[i], afPlaces, af, raw,
                          roundUp ? "（法ではない（安全側の選び方）：1 cm/m² 単位に切り上げ）" : "（端数は丸めない：告示に丸めの決まりは無い）");
            lines.push_back(line);
            return json{{"lw", lw}, {"lw_unrounded", raw}, {"ai", ai}, {"alpha", alpha}, {"period", period}, {"co", co}, {"af", af}, {"lines", lines}};
          };
          // The model's own value (always worked out, for comparison).
          std::vector<std::string> modelWhy;
          std::vector<std::optional<double>> modelWeights(floors.size());
          for (std::size_t k = 0; k < floors.size(); ++k) modelWeights[k] = sumOf[k];
          if (!eq.is_null()) {
            if (const auto m = formula(modelWeights, modelWhy)) {
              row["lw_model"] = {{"status", "ok"}, {"lw_cm_m2", m->at("lw")}, {"sum_kn", *sumOf[i]}, {"ai", m->at("ai")}, {"lines", m->at("lines")}};
            } else {
              json missing = row["seismic_weight"]["missing"];
              for (const auto& w : modelWhy)
                if (w.find("Σwi") == std::string::npos) missing.push_back(w);
              row["lw_model"] = {{"status", "not_evaluated"}, {"lw_cm_m2", nullptr}, {"missing", missing}};
            }
          }
          if (eq.is_null())
            reason("必要壁量の地震係数表がありません");
          else if (number(f, "lw_cm_m2")) {
            // Lane gridframe: Lw as given (the person's value, its source beside it); Ai, Co and Σw are not used.
            if (!number(f, "area_m2"))
              reason("床面積が不足しています");
            else {
              const double lw = f.at("lw_cm_m2").get<double>();
              const double area = f.at("area_m2").get<double>() + atticOf[i];
              row["earthquake_cm_m2"] = lw;
              row["earthquake_m"] = lw * area / 100;
              row["lw_given"] = true;
              row["lw_route"] = "given_lw";
              row["lw_source"] = f.at("lw_source");
              row["lw_basis"] = "階の床面積に乗ずる数値 Lw は入力した人の値（" + json(lw).dump() + " cm/m²。出典：" +
                                f.at("lw_source").get<std::string>() +
                                "）。告示1100号 第三の式 Lw = Ai·Co·Σwi/(0.0196·Afi) を Σw から計算していません（値の確かさは出典による）。";
              if (atticOf[i] > 0) {
                row["attic_m2"] = atticOf[i];
                row["attic_basis"] = "床面積 " + json(f.at("area_m2").get<double>()).dump() + "m² に小屋裏面積を加えた面積（告示1100号 第三 第1項一号・第2項）：" +
                                     atticWords[i];
              }
            }
          } else {
            std::vector<std::string> why;
            if (const auto m = formula(weightOf, why)) {
              const double lw = m->at("lw").get<double>();
              double multiplied = m->at("af").get<double>();
              std::string areaNote;
              // 法ではない（安全側の選び方）: the 品確法 area of the 審査マニュアル 2025 p.86 (参考): the 1st storey with its porches, the
              // overhang and 0.4 of the balconies, an upper storey with its 吹抜け. Lw stays that of the 法の床面積.
              if (performanceArea) {
                double plus = 0;
                std::string what;
                if (i == 0) {
                  const json porches = json::parse(doc::porchesJson(d), nullptr, false);
                  double porch = 0;
                  if (porches.is_object())
                    for (const auto& p : porches.value("porches", json::array()))
                      if (p.value("width", 0.0) > 0 && p.value("depth", 0.0) > 0) porch += p.value("width", 0.0) * p.value("depth", 0.0) / 1e6;
                  double balcony = 0;
                  for (const auto& o : d.objects())
                    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "balcony" && !o.shape.IsNull()) {
                      const Bnd_Box b = construction::lineBounds(d, o);
                      if (b.IsVoid()) continue;
                      double x0, y0, z0, x1, y1, z1;
                      b.Get(x0, y0, z0, x1, y1, z1);
                      balcony += (x1 - x0) * (y1 - y0) / 1e6;
                    }
                  plus += porch + 0.4 * balcony;
                  what = "ポーチ " + kn(porch) + "㎡ ＋ バルコニー " + kn(balcony) + "㎡ × 0.4";
                } else {
                  plus += voidOf[i];
                  what = "吹抜け " + kn(voidOf[i]) + "㎡";
                }
                if (number(f, "performance_extra_m2", true)) {
                  plus += f.at("performance_extra_m2").get<double>();
                  what += " ＋ 入力の面積 " + kn(f.at("performance_extra_m2").get<double>()) + "㎡（出典：" + f.at("performance_extra_source").get<std::string>() + "）";
                } else if (i == 0) {
                  what += "（オーバーハングはモデルから数えていません：入れる時は performance_extra_m2）";
                }
                multiplied += plus;
                areaNote = "法ではない（安全側の選び方）：必要壁量に掛ける面積に、住宅性能表示の床面積の足し分（審査マニュアル 2025 p.86 の参考、法ではない）を足しました：" + what;
              }
              row["ai"] = m->at("ai");
              row["co"] = m->at("co");
              row["earthquake_cm_m2"] = lw;
              row["earthquake_m"] = lw * multiplied / 100;
              row["lw_route"] = weightFrom[i] == "given" ? "given_weight" : "model";
              json lines = json::array();
              if (weightFrom[i] == "given")
                lines.push_back("Σwi = " + kn(*weightOf[i]) + " kN（入力の値 weight_kn、出典：" +
                                (f.contains("weight_source") && f.at("weight_source").is_string() && !f.at("weight_source").get<std::string>().empty()
                                     ? f.at("weight_source").get<std::string>()
                                     : std::string("未入力")) +
                                "。人の値が先。モデルの荷重からは " +
                                (sumOf[i] ? kn(*sumOf[i]) + " kN" : std::string("出ていません")) + "）");
              else {
                std::string sum;
                for (const auto& p : ownParts[i])
                  if (p.value("kn", 0.0) > 0) sum += (sum.empty() ? "" : " ＋ ") + p.value("part", std::string()) + " " + kn(p.value("kn", 0.0));
                lines.push_back("この階の重さ w = " + sum + " ＝ " + kn(*ownOf[i]) + " kN（令第84条・第85条（は）の行 × モデルの面積）");
                // base501 (drawreview7: 「壁」 three times over, of no wall, N/㎡ nor ㎡): each part's own figures, under the sum.
                std::string each;
                for (const auto& p : ownParts[i])
                  if (p.value("kn", 0.0) > 0 && p.value("unit_n_m2", 0.0) > 0 && p.value("area_m2", 0.0) > 0) {
                    const std::string part = p.value("part", std::string()), name = p.value("name", std::string());
                    char unit[32];
                    std::snprintf(unit, sizeof unit, "%.0f", p.value("unit_n_m2", 0.0));
                    each += (each.empty() ? "" : "／") + (name.rfind(part, 0) == 0 || name.empty() ? std::string() : part + " ") + (name.empty() ? part : name) + " " +
                            unit + " N/㎡ × " + kn(p.value("area_m2", 0.0)) + "㎡";
                  }
                if (!each.empty()) lines.push_back("w の内訳：" + each);
                lines.push_back("Σwi = " + kn(*sumOf[i]) + " kN（この階から上の w の和。告示1100号 第三「当該階が地震時に負担する固定荷重と積載荷重の和」）");
              }
              for (const auto& l : m->at("lines")) lines.push_back(l);
              if (!areaNote.empty()) lines.push_back(areaNote);
              row["lw_lines"] = lines;
              std::string text;
              for (const auto& l : lines) text += (text.empty() ? "" : "\n") + l.get<std::string>();
              row["lw_basis"] = text;
              if (atticOf[i] > 0) {
                row["attic_m2"] = atticOf[i];
                row["attic_basis"] = "床面積 " + kn(areaUsed) + "m² に小屋裏面積を加えた面積（告示1100号 第三 第1項一号・第2項）：" + atticWords[i];
              }
            } else {
              row["lw_route"] = "none";
              for (const auto& w : why) row["reasons"].push_back("Lw が出ません：" + w);
              if (!weightOf[i])
                for (const auto& m : row["seismic_weight"]["missing"]) row["reasons"].push_back("モデルの荷重に足りない物：" + m.get<std::string>());
            }
          }
          const char* windKey = direction == std::string("X") ? "wind_x_m2" : "wind_y_m2";
          if (wind.is_null())
            reason("必要壁量の風係数表がありません");
          else if (!number(f, windKey, true) || !number(in, "wind_coefficient_cm_m2"))
            reason("控除後の見付面積・地域の風係数が未指定です");
          else {
            const double c = in.at("wind_coefficient_cm_m2");
            if (c < wind.at("normal_cm_m2").get<double>() || c > wind.at("special_max_cm_m2").get<double>())
              reason("風係数が表の適用範囲外です");
            else
              row["wind_m"] = f.at(windKey).get<double>() * c / 100;
          }
        }
        if (future) reason("表の施行日・確認日が計算日より後です");
        if (!scoped) reason("計算対象の架構が異なるか削除されました");
        if (!inOrder) reason(kFloorOrder);  // lane lawsafe1
        if (in.value("input_basis", std::string()).empty()) reason("荷重・面積・区域の入力根拠が未記入です");
        if (!row["earthquake_m"].is_null() && !row["wind_m"].is_null())
          row["required_m"] = std::max(row["earthquake_m"].get<double>(), row["wind_m"].get<double>());
        if (!uncounted.empty()) {
          const bool enough = knownWalls && row["reasons"].empty() && !row["required_m"].is_null() &&
                              existing + 1e-10 >= row["required_m"].get<double>() &&
                              // 準耐力壁等 (the rule below): half by the 耐力壁 counted
                              (semi <= 0 || in.value("semi_brittle_checked", false) || bearing + 1e-10 >= row["earthquake_m"].get<double>() / 2);
          if (enough) {
            row["existing_m"] = existing;
            row["uncounted_walls"] = {{"ids", uncounted}, {"reasons", uncountedWhy},
                                      {"text", "数えていない耐力壁（未評価）が " + std::to_string(uncounted.size()) +
                                                   " か所あります。それを 0 として、残りの壁だけで必要壁量を満たします（四分割法・N値は別に見ます）" +
                                                   throughOpenings + "。" + leftOutList(leftOutWalls)}};
          } else if (knownWalls && row["reasons"].empty() && !row["required_m"].is_null()) {
            // Lane wallpart1 (docs/406 その 33): nothing but these walls is open, and it is short without them: 要確認 (never 不足),
            // with the numbers and what is still needed (rounded up).
            const double need = row["required_m"].get<double>(), half = row["earthquake_m"].get<double>() / 2;
            const double less = std::max(need - existing, 0.0);
            const double lessHalf = semi > 0 && !in.value("semi_brittle_checked", false) ? std::max(half - bearing, 0.0) : 0.0;
            row["to_confirm"] = true;
            row["shortage_m"] = std::max(less, lessHalf);
            row["state_text"] = "要確認（数えていない壁 " + std::to_string(uncounted.size()) + " 枚を除くと、あと " +
                                kn2(std::ceil(std::max(less, lessHalf) * 100 - 1e-7) / 100) + " m 要る）";
            row["reasons"].push_back(row["state_text"].get<std::string>() + "：存在 " + besideLimit(existing, need, 2, less > 0) + " m、必要 " +
                                     besideLimit(need, existing, 2, less > 0) + " m" +
                                     (lessHalf > less ? "。耐力壁だけで必要壁量（地震）の 1/2 の " + kn2(half) + " m が要ります" : ""));
            row["reasons"].push_back(leftOutList(leftOutWalls));
          } else {
            for (const auto& why : uncountedWhy) row["reasons"].push_back(why);
            row["reasons"].push_back(leftOutList(leftOutWalls));
          }
        }
        if (row["reasons"].empty() && !row["required_m"].is_null() && !row["existing_m"].is_null()) {
          row["status"] = existing + 1e-10 >= row["required_m"].get<double>() ? "pass" : "fail";
          // docs/339: 告示1100号 第三第一号: the 耐力壁 other than 準耐力壁等 give half the required quantity at least,
          // unless the 準耐力壁等 are confirmed not to fail brittle (柱の折損等). Lane bugfix1: that 必要壁量 is the one the
          // 第一号 defines (「以下この号において「必要壁量」という」: 床面積 × 単位面積当たりの必要壁量, the earthquake's),
          // not the larger of it and the wind's (第三第1項第一号; 令6国交告447号 新旧対照表 p.9、read 2026-12-17).
          if (semi > 0 && !in.value("semi_brittle_checked", false)) {
            const bool half = bearing + 1e-10 >= row["earthquake_m"].get<double>() / 2;
            row["semi_rule"] = half ? "耐力壁だけで必要壁量の1/2以上" : "耐力壁だけでは必要壁量の1/2未満";
            if (!half) row["status"] = "fail";
          }
        }
        row["notice"] = notice;
        rows.push_back(std::move(row));
      }
    }
    // Lane persona3a (K-04): the inputs kept as they were when the house is changed (a 下屋 added). The floor area against
    // the area table's 法の床面積 of the storey (exact): said on the storey's rows (input_differs) and as model_differs, to be
    // looked at (要確認), not passed; the person's values are still the ones used. The 見付面積 against the projection
    // structure_assist works out (a rough estimate, cells of 100 mm and every visible thing): said beside them only
    // (input_notes, wind_estimates), as the 見付面積算定図 does.
    json differs = json::array(), windNotes = json::array();
    json windDiffers = json::array();  // lane oneanswer1: every difference, for the judgement with the model's values
    std::map<std::size_t, std::map<std::string, double>> windModel;
    {
      const doc::AreaTable areas = doc::areaTable(d);
      std::vector<const doc::AreaRow*> storeys;
      for (const doc::AreaRow& r : areas.rows)
        if (r.enclosedKnown && r.legalKnown && !r.level.empty() && !r.basement) storeys.push_back(&r);
      std::optional<json> wind;  // the model's 見付面積, worked out only when a storey gives them
      std::optional<std::map<std::string, std::array<double, 4>>> extents;  // lane lawsafe1
      for (std::size_t i = 0; i < floors.size(); ++i) {
        const json& f = floors[i];
        const std::string id = f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump();
        const std::string name = f.value("name", id);
        const doc::AreaRow* storey = nullptr;
        for (const doc::AreaRow* r : storeys)
          if (r->level == name) storey = r;
        if (!storey && storeys.size() == floors.size()) storey = storeys[i];
        // Lane lawsafe1: the plan's extent too (the 四分割's strips are its quarters), over 100 mm apart: with the area left to the
        // model nothing said that the plan was of the house before it was changed.
        if (storey && f.contains("plan")) {
          if (!extents) extents = doc::detail::legalFloorExtents(d);
          if (const auto it = extents->find(storey->level); it != extents->end()) {
            const json& p = f.at("plan");
            const std::array<double, 4> had{p.at("x").at(0).get<double>(), p.at("x").at(1).get<double>(), p.at("y").at(0).get<double>(), p.at("y").at(1).get<double>()};
            double apart = 0;
            for (std::size_t k = 0; k < 4; ++k) apart = std::max(apart, std::abs(it->second[k] - had[k]));
            if (apart > 100)
              differs.push_back({{"floor", id}, {"name", name}, {"key", "plan"}, {"given", had}, {"model", it->second},
                                 {"text", name + " の平面の範囲（plan）が、モデルの床の範囲と " + std::to_string(std::llround(apart)) +
                                              " mm 違います（四分割の側端部分が変わります。入れ直します）"}});
          }
        }
        if (storey && f.contains("area_m2") && f.at("area_m2").is_number()) {
          const double given = f.at("area_m2").get<double>(), model = std::round(storey->legalFloor / 1e4) / 100;
          // the attic storages' 小屋裏面積 are added by the calculation itself, not in area_m2
          if (std::abs(given - model) >= 0.1)
            differs.push_back({{"floor", id}, {"name", name}, {"key", "area_m2"}, {"given", given}, {"model", model},
                               {"text", name + " の床面積 " + json(given).dump() + " m²（入力）／" + json(model).dump() + " m²" +
                                            "（モデルの法の床面積、" + storey->level + "）"}});
        }
        for (const auto* key : {"wind_x_m2", "wind_y_m2"}) {
          if (!f.contains(key) || !f.at(key).is_number()) continue;
          if (!wind) {
            wind = json::array();
            const std::string made = d.keptButDevices<std::string>("wall_quantity_wind", [&] {
              const auto r = structureAssist(d);
              return r ? *r : std::string();
            });
            const json assist = json::parse(made.empty() ? std::string("{}") : made, nullptr, false);
            // (lane oneanswer1: the sums of the 見付面積算定図's parts, as the sheet gives them, not the rough projection beside them)
            if (assist.is_object())
              for (const auto& s : assist.value("suggested_wall_floors", json::array())) wind->push_back({{"name", s.value("name", std::string())}, {"wind", s}});
          }
          const json* model = nullptr;
          for (const auto& w : *wind)
            if (w.value("name", std::string()) == name || (storey && w.value("name", std::string()) == storey->level)) model = &w.at("wind");
          if (!model && wind->size() == floors.size()) model = &(*wind)[i].at("wind");
          if (!model || !model->contains(key) || !model->at(key).is_number()) continue;
          const double given = f.at(key).get<double>(), m = model->at(key).get<double>();
          if (std::llround(given * 100) != std::llround(m * 100)) {
            windDiffers.push_back({{"floor", id}, {"direction", std::string(key) == "wind_x_m2" ? "X" : "Y"}, {"key", key}, {"given", given}, {"model", m},
                                   {"text", name + " の" + (std::string(key) == "wind_x_m2" ? "X" : "Y") + " 方向の見付面積 " + kn2(given) + " m²（入力）／" +
                                                kn2(m) + " m²（モデル：見付面積算定図の区画の和）"}});
            windModel[i][key] = m;
          }
          // more than 1 m² and a tenth apart: said beside the row though it is enough with both (the 見付面積算定図 gives the input
          // once and check_drawing_set compares it with the parts drawn, lane draw6)
          if (std::abs(given - m) > std::max(1.0, 0.1 * given))
            windNotes.push_back({{"floor", id}, {"name", name}, {"key", key}, {"given", given}, {"model", m},
                               {"text", name + " の" + (std::string(key) == "wind_x_m2" ? "X" : "Y") + " 方向の見付面積 " + json(given).dump() +
                                            " m²（入力）／" + json(m).dump() + " m²（モデル：見付面積算定図の区画の和）"}});
        }
      }
      for (auto& row : rows) {
        for (const auto& one : differs)
          if (one.at("floor") == row.at("floor") && one.at("key") != "plan") {  // the plan is the 四分割's, not the 壁量's
            if (!row.contains("input_differs")) row["input_differs"] = json::array();
            row["input_differs"].push_back(one.at("text"));
          }
        for (const auto& one : windNotes)
          if (one.at("floor") == row.at("floor") && (one.at("key") == "wind_x_m2") == (row.at("direction") == "X")) {
            if (!row.contains("input_notes")) row["input_notes"] = json::array();
            row["input_notes"].push_back(one.at("text"));
          }
      }
    }
    // Lane lawsafe1: a storey of the model with no row (its weight or Lw given by hand, nothing asked for it): 令第46条第4項 is for
    // every storey. The same storey at a second height (the model's 1FL beside the frame's) is not one more.
    if (!floors.empty())
      for (const std::string& why : leftOut) {
        const int n = doc::floorLevelStorey(why.substr(0, why.find("：")));
        const bool listed = std::any_of(floors.begin(), floors.end(), [&](const json& f) {
          const std::string id = f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump();
          return n != 0 && (doc::floorLevelStorey(f.value("name", id)) == n || doc::floorLevelStorey(id + "FL") == n);
        });
        if (!listed)
          rows.push_back({{"floor", ""}, {"name", ""}, {"direction", ""}, {"existing_m", nullptr}, {"required_m", nullptr}, {"status", "not_evaluated"},
                          {"reasons", json::array({why})}, {"notice", notice}});
      }
    if (rows.empty())
      rows.push_back({{"floor", ""},
                      {"direction", ""},
                      {"existing_m", nullptr},
                      {"required_m", nullptr},
                      {"status", "not_evaluated"},
                      {"reasons", {"計算する階が未登録です"}},
                      {"notice", notice}});
    bool complete = true;
    for (const auto& row : rows)
      if (row.at("status") == "not_evaluated") complete = false;
    // Lane codereview3: the 四分割 reads the same inputs (the plan, the 下屋): out of date with them.
    const auto withDiffers = [&](json balance) {
      for (auto& row : balance)
        for (const auto& one : differs)
          if (one.at("floor") == row.value("floor", std::string())) row["input_differs"].push_back(one.at("text"));
      return balance;
    };
    std::vector<std::string> blockers;
    if (future) blockers.push_back("表の施行日・確認日が計算日より後です");
    if (!scoped) blockers.push_back("計算対象の架構が異なるか削除されました");
    if (!inOrder) blockers.push_back(kFloorOrder);
    if (in.value("input_basis", std::string()).empty()) blockers.push_back("荷重・面積・区域の入力根拠が未記入です");
    const json balance = withDiffers(quarterBalance(d, in, rows, walls, blockers, attics, modelAreaOf, modelLevelOf));
    if (model) {  // lane oneanswer1
      model->inputs = in;
      auto& to = model->inputs["floors"];
      const auto put = [&](const json& floor, const char* key, const json& given, const json& value, const std::string& text) {
        model->differs.push_back({{"floor", floor}, {"direction", ""}, {"key", key}, {"given", given}, {"model", value}, {"text", text}});
      };
      for (std::size_t i = 0; i < floors.size(); ++i) {
        const json& f = floors[i];
        const std::string id = f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump();
        const std::string name = f.value("name", id);
        for (const auto& one : differs)
          if (one.at("floor") == id) {
            if (one.at("key") == "plan") {
              const json& p = one.at("model");
              to[i]["plan"] = {{"x", {p.at(0), p.at(1)}}, {"y", {p.at(2), p.at(3)}}};
            } else {
              to[i][one.at("key").get<std::string>()] = one.at("model");
            }
            put(id, one.at("key").get<std::string>().c_str(), one.at("given"), one.at("model"), one.at("text"));
          }
        if (const auto it = windModel.find(i); it != windModel.end())
          for (const auto& [key, m2] : it->second) to[i][key] = m2;
        // The weights: Σwi and Lw (the same formula with the model's loads), only when the model gives them.
        const auto row = std::find_if(rows.begin(), rows.end(), [&](const json& r) { return r.at("floor") == f.at("id") && r.contains("lw_model"); });
        const json own = row == rows.end() ? json::object() : row->at("lw_model");
        if (own.value("status", std::string()) == "ok") {
          const double sum = own.at("sum_kn").get<double>(), lw = own.at("lw_cm_m2").get<double>();
          if (number(f, "weight_kn") && std::abs(f.at("weight_kn").get<double>() - sum) > 0.05) {
            to[i].erase("weight_kn"), to[i].erase("weight_source");
            if (!number(f, "lw_cm_m2"))
              put(id, "weight_kn", f.at("weight_kn"), sum, name + " の累積荷重 Σwi " + kn(f.at("weight_kn").get<double>()) + " kN（入力）／" + kn(sum) + " kN（モデルの荷重）");
          }
          if (number(f, "lw_cm_m2") && std::abs(f.at("lw_cm_m2").get<double>() - lw) > 0.005) {
            to[i].erase("lw_cm_m2"), to[i].erase("lw_source"), to[i].erase("weight_kn"), to[i].erase("weight_source");
            put(id, "lw_cm_m2", f.at("lw_cm_m2"), lw, name + " の床面積に乗ずる数値 Lw " + kn2(f.at("lw_cm_m2").get<double>()) + " cm/m²（入力）／" + kn2(lw) + " cm/m²（モデルの荷重から）");
          }
        }
        // A 下屋's weight, or its single-storey value.
        for (const auto& q : balance)
          if (q.value("floor", std::string()) == id && q.contains("lean_to_load") && q.at("lean_to_load").value("status", std::string()) == "ok" &&
              number(q.at("lean_to_load"), "weight_kn")) {
            const double kilo = q.at("lean_to_load").at("weight_kn").get<double>();
            const bool direct = number(f, "lean_to_cm_m2");
            const bool weight = number(f, "lean_to_weight_kn") && std::abs(f.at("lean_to_weight_kn").get<double>() - kilo) > 0.05;
            if (direct || weight) {
              put(id, direct ? "lean_to_cm_m2" : "lean_to_weight_kn", f.at(direct ? "lean_to_cm_m2" : "lean_to_weight_kn"), kilo,
                  name + (direct ? " の下屋の必要壁量 " + kn2(f.at("lean_to_cm_m2").get<double>()) + " cm/m²（入力）／モデルの下屋の重さ "
                                 : " の下屋の重さ " + kn(f.at("lean_to_weight_kn").get<double>()) + " kN（入力）／") + kn(kilo) + " kN（モデルの荷重）" + (direct ? "から計算" : ""));
              for (const char* key : {"lean_to_cm_m2", "lean_to_source", "lean_to_weight_kn"}) to[i].erase(key);
            }
            break;
          }
      }
      for (const auto& one : windDiffers) model->differs.push_back(one);
      // The 準耐力壁等's 横架材間内法寸法 (告示1100号 別表第十), as inputDiffers reads it: the columns' of the storey, the longest where
      // they are several.
      if (to.is_array() && model->inputs.contains("walls") &&
          std::any_of(model->inputs["walls"].begin(), model->inputs["walls"].end(), [](const json& w) { return w.contains("semi") && w.at("semi").is_object(); })) {
        // (not columnRows: a Wd of the model's is read from this very check, and round again)
        const auto columns = doc::columnClearHeights(d);
        for (std::size_t i = 0; i < floors.size(); ++i) {
          const auto at = columns.find(static_cast<int>(i) + 1);
          if (at == columns.end()) continue;
          const std::set<double>& lengths = at->second;
          std::set<double> said;
          for (json& w : model->inputs["walls"]) {
            if (w.at("floor") != floors[i].at("id") || !w.contains("semi") || !w.at("semi").is_object() || !number(w.at("semi"), "clear_height_mm")) continue;
            const double given = w.at("semi").at("clear_height_mm").get<double>(), own = *lengths.rbegin();
            if (std::any_of(lengths.begin(), lengths.end(), [&](double l) { return std::abs(l - given) <= 30.0; })) continue;
            w["semi"]["clear_height_mm"] = own;
            if (said.insert(given).second)
              put(floors[i].at("id").is_string() ? floors[i].at("id") : json(floors[i].at("id").dump()), "clear_height_mm", given, own,
                  floors[i].value("name", std::to_string(i + 1) + "階") + " の準耐力壁等の横架材間内法寸法 " + json(std::llround(given)).dump() + " mm（入力）／" +
                      json(std::llround(own)).dump() + " mm（モデルの柱の横架材間）");
          }
        }
      }
      // Lane decided1 (lawsafe1 W12; 告示1100号: a 筋かい's wall over 3,200 mm by 3.5 x the bay / the height): the height given before the
      // storey became higher, against the frame's braces under the wall.
      if (model->inputs.contains("walls") && model->inputs["walls"].size() == walls.size()) {
        std::set<std::pair<std::string, double>> said;
        for (std::size_t i = 0; i < walls.size(); ++i) {
          json& w = model->inputs["walls"][i];
          const double own = walls[i].frameHeight;
          if (own <= 3200 || walls[i].semi || !number(w, "height_mm") || own <= w.at("height_mm").get<double>() + 30) continue;
          const double given = w.at("height_mm").get<double>();
          w["height_mm"] = own;
          if (!number(w, "bay_mm") || w.at("bay_mm").get<double>() > walls[i].frameBay) w["bay_mm"] = walls[i].frameBay;
          if (!said.insert({walls[i].floor, given}).second) continue;
          put(w.at("floor").is_string() ? w.at("floor") : json(w.at("floor").dump()), "height_mm", given, own,
              "筋かいの壁 " + w.at("id").get<std::string>() + " などの横架材上端間の高さ " + json(std::llround(given)).dump() + " mm（入力）／" +
                  json(std::llround(own)).dump() + " mm（架構の横架材）。3,200 mm を超える高さは倍率を減らします");
        }
      }
      // The height h, where an Lw is worked out with it.
      const bool formula = std::any_of(to.begin(), to.end(), [](const json& f) { return !number(f, "lw_cm_m2"); });
      if (formula && number(in, "height_m")) {
        if (!modelHeight) modelHeight = doc::shadowMeasure(d);
        const double h = in.at("height_m").get<double>();
        if (modelHeight->known && modelHeight->heightMm && *modelHeight->heightMm > 0 && std::abs(*modelHeight->heightMm / 1000 - h) > 0.01) {
          const double own = std::round(*modelHeight->heightMm) / 1000;
          model->inputs["height_m"] = own;
          put("", "height_m", h, own, "建物の高さ h " + json(h).dump() + " m（入力）／" + json(own).dump() + " m（モデルの最高の高さ。" + modelHeight->groundName + "から）");
        }
      }
    }
    const json off = wallsOffOf(d, in, walls);  // lane wallmove1: said only when there are any: a model where nothing moved answers as before
    json out = {{"system", "timber"},
                {"checker_version", kVersion},
                {"as_of", date},
                {"table_snapshot", withCombinedEntries(table, in)},
                {"inputs", in},
                {"rows", rows},
                {"walls", parts},
                {"brace_notices", braceNoticesOf(d, in, walls)},  // lane gable1
                {"panel_contact_notices", panelContactNoticesOf(d, in, walls)},  // lane outerface1
                {"quarter_balance", balance},
                {"quarter_balance_basis",
                 {{"source", "昭和56年建設省告示第1100号 第四（令和6年国土交通省告示第447号で平成12年告示1352号から移行、令和7年4月施行）"},
                  {"url", "https://www.mlit.go.jp/common/001746169.pdf"},
                  {"note", "告示1100号 第四の本文（447号 新旧対照表 p.11）で確認（2026-12-01）：側端部分の存在壁量（準耐力壁等は脆性的な破壊を確かめたものだけ）÷ 側端部分の床面積×単位面積当たりの必要壁量、壁率比 0.5 以上（両側の壁量充足率がいずれも1を超えれば除く）。"
                           "下屋（上の階が載らない側端部分）は平屋としての値、一部でも上の階が載る側端部分はその階（2階建ての1階）の値（国交省 審査マニュアル 第3版 p.99 図3-18：https://www.mlit.go.jp/common/001845811.pdf 、告示の本文には階数の数え方の定めが無い）。αhの低減は四分割法にも適用（447号 p.10）。"},
                  // lane wallrates
                  {"proviso", "告示1100号 第四ただし書き（447号 新旧対照表 p.11、2026-12-17 に読んだ）：令第82条の6第2号ロの構造計算で、各階の張り間方向・桁行方向の偏心率が 0.3 以下を確かめた時は、四分割法によらない。アプリは偏心率を計算しない（入力：set_wall_calculation の eccentricity）。"}}},
                {"notice", notice},
                {"stale_table", stale},
                {"model_differs", differs},  // lane persona3a (K-04)
                {"wind_estimates", windNotes},
                {"complete", complete},
                {"comparison_tolerance_m", 1e-10},
                {"unassessed", {"準耐力壁等の脆性的な破壊の確認（入力の確認のみ）", "下屋の重さ・平屋としての必要壁量（入力の値のまま）", "断面", "基礎"}}};
    if (!off.empty()) out["walls_off"] = off;
    return out.dump();
  } catch (const std::exception& e) {
    return Result<std::string>::failure(e.what());
  }
}

// Lane oneanswer1: the judgement once more with the model's values in place of the ones given that differ from them. Nothing
// given is changed: a row that is enough only by the values given is to be confirmed, with both numbers.
static std::string judgedWithModel(const doc::Document& d, const std::string& options, const std::string& made, const WallModelValues& model) {
  if (model.differs.empty()) return made;
  json report = json::parse(made);
  json again = json::parse(options);
  again["inputs"] = model.inputs;
  const auto second = checkWallQuantityMade(d, again.dump());
  const json other = second ? json::parse(*second) : json::object();
  const auto named = [](const json& row, const char* key) { return row.contains(key) && row.at(key).is_string() ? row.at(key).get<std::string>() : std::string(); };
  // (a storey's own, the whole building's, and the direction's 見付面積; the weights of the other storeys go into Ai: theirs too)
  const auto differsOf = [&](const json& row, bool quarter) {
    json out = json::array();
    for (const json& one : model.differs) {
      const std::string key = one.at("key"), floor = one.at("floor"), direction = one.at("direction");
      const bool weight = key == "weight_kn" || key == "height_m";
      if (!weight && floor != named(row, "floor")) continue;
      if (!direction.empty() && (quarter || direction != named(row, "direction"))) continue;
      if (!quarter && (key == "plan" || key.rfind("lean_to", 0) == 0)) continue;
      out.push_back({{"key", key}, {"given", one.at("given")}, {"model", one.at("model")}, {"text", one.at("text")}});
    }
    return out;
  };
  const auto sameRow = [&](const char* list, const json& row) -> const json* {
    if (!other.contains(list)) return nullptr;
    for (const json& r : other.at(list))
      if (named(r, "floor") == named(row, "floor") && named(r, "direction") == named(row, "direction")) return &r;
    return nullptr;
  };
  const auto value = [](const json& row, const char* key) { return row.contains(key) && row.at(key).is_number() ? std::optional<double>(row.at(key).get<double>()) : std::nullopt; };
  const auto reasonsOf = [&](const json& row, json& to) {
    for (const auto& why : row.value("reasons", json::array())) to.push_back("モデルの値にした時：" + why.get<std::string>());
  };
  const auto kn2 = [](double v) {
    char s[32];
    std::snprintf(s, sizeof s, "%.2f", v);
    return std::string(s);
  };
  bool turned = false;
  for (json& row : report["rows"]) {
    const json* m = sameRow("rows", row);
    const json differs = differsOf(row, false);
    if (!m || differs.empty()) continue;
    const auto need = value(*m, "required_m"), given = value(row, "required_m");
    const auto haveOf = [&](const json& r) { return value(r, "existing_m") ? value(r, "existing_m") : value(r, "known_existing_m"); };
    auto have = haveOf(row);
    // (a 準耐力壁等 by the model's 内法寸法; lane topublic: where a given value itself left walls out — a 筋かい's height lower than the frame's — the
    // model's values alone say how much there is)
    if (const auto own = haveOf(*m); own && have) have = value(row, "existing_m") ? std::min(*own, *have) : *own;
    row["model_check"] = {{"required_m", need ? json(*need) : json()}, {"existing_m", have ? json(*have) : json()}, {"differs", differs}};
    if (row.at("status") != "pass" || m->at("status") == "pass") continue;
    turned = true;
    json& check = row["model_check"];
    const std::size_t left = row.value("walls_left_out", json::array()).size();
    const std::string without = left ? "（数えていない壁 " + std::to_string(left) + " 枚を除く）" : std::string();
    json reasons = json::array();
    std::string state = "要確認（入力の値では足りるが、モデルの値では決められない）";
    if (need && have) {
      // (準耐力壁等: half the earthquake's quantity by the 耐力壁 alone)
      const double less = std::max({*need - *have, 0.0, m->value("semi_rule", std::string()).find("未満") != std::string::npos
                                                            ? value(*m, "earthquake_m").value_or(0.0) / 2 - value(*m, "bearing_m").value_or(0.0) : 0.0});
      if (less > 0) {
        check["shortage_m"] = less;
        row["shortage_m"] = less;
        state = "要確認（入力の値では足りるが、モデルの値にすると、あと " + kn2(std::ceil(less * 100 - 1e-7) / 100) + " m 要る）";
      }
      reasons.push_back(state + "：存在 " + besideLimit(*have, *need, 2, *need > *have) + " m" + without + "、必要はモデルの値で " + besideLimit(*need, *have, 2, *need > *have) +
                        " m、入力の値で " + (given ? kn2(*given) : std::string("—")) + " m");
    } else {
      reasons.push_back(state);
      reasonsOf(*m, reasons);
    }
    for (const auto& one : differs) reasons.push_back(one.at("text"));
    // The 見付面積 alone turning it short (令第46条第4項): in the words of the 見付面積算定図 and the 壁量計算表 (windAreaShortfalls).
    const double coefficient = value(model.inputs, "wind_coefficient_cm_m2").value_or(0.0);
    for (const auto& one : differs) {
      if (one.at("key").get<std::string>().rfind("wind_", 0) != 0 || !have) continue;
      const double parts = one.at("model").get<double>(), used = one.at("given").get<double>();
      const double wind = std::max(value(row, "earthquake_m").value_or(0.0), parts * coefficient / 100);
      if (parts <= used || *have + 1e-10 >= wind) continue;
      char text[640];
      std::snprintf(text, sizeof text,
                    "%s %s 方向：見付面積の入力 %.2f m² が算定図の区画の和 %.2f m² より小さい。区画の和では必要壁量 %.0f cm に対し"
                    "存在壁量 %.0f cm%s（令第46条第4項）",
                    row.value("name", named(row, "floor")).c_str(), named(row, "direction").c_str(), used, parts, std::ceil(wind * 100 - 1e-6),
                    std::floor(*have * 100 + 1e-6), left ? (without + "で、要確認").c_str() : "で不足");
      check["wind"] = {{"used_m2", used}, {"parts_m2", parts}, {"required_m", wind}, {"existing_m", *have}, {"text", text}};
      reasons.push_back(text);
    }
    row["status"] = "not_evaluated";
    row["to_confirm"] = true;
    row["model_short"] = true;
    row["state_text"] = state;
    row.erase("uncounted_walls");  // (its words say 「必要壁量を満たします」)
    if (left) reasons.push_back(leftOutList(row.at("walls_left_out")));
    row["reasons"] = reasons;
    std::string text;
    for (const auto& why : reasons) text += (text.empty() ? "" : "。") + why.get<std::string>();
    check["text"] = text;
  }
  for (json& row : report["quarter_balance"]) {
    const json* m = sameRow("quarter_balance", row);
    const json differs = differsOf(row, true);
    if (!m || differs.empty() || row.value("status", std::string()) != "pass" || m->value("status", std::string()) == "pass") continue;
    turned = true;
    std::string ratios;
    for (const auto& s : m->value("strips", json::array()))
      ratios += (ratios.empty() ? "" : "・") + (value(s, "ratio") ? besideLimit(*value(s, "ratio"), 1, 2, *value(s, "ratio") < 1 - 1e-10) : std::string("未評価"));
    const bool fails = m->value("status", std::string()) == "fail";
    const std::string state = fails ? "要確認（入力の値では満たすが、モデルの値にすると満たさない）" : "要確認（入力の値では満たすが、モデルの値では決められない）";
    json reasons = json::array({state + "：モデルの値での側端の充足率 " + (ratios.empty() ? std::string("未評価") : ratios) +
                                (value(*m, "wall_ratio") ? "、壁率比 " + besideLimit(*value(*m, "wall_ratio"), 0.5, 2, *value(*m, "wall_ratio") < 0.5 - 1e-10) : std::string())});
    for (const auto& one : differs) reasons.push_back(one.at("text"));
    if (!fails) reasonsOf(*m, reasons);
    row["status"] = "not_evaluated";
    row["to_confirm"] = true;
    row["model_short"] = true;
    row["state_text"] = state;
    row["model_check"] = {{"strips", m->value("strips", json::array())}, {"wall_ratio", m->value("wall_ratio", json())}, {"differs", differs}};
    row.erase("uncounted_walls");
    row["reasons"] = reasons;
  }
  if (turned) report["complete"] = false;
  return report.dump();
}

bool wallRowModelShort(const json& row) { return row.is_object() && row.value("model_short", false); }

std::optional<double> wallRowNeeded(const json& row) {
  const auto in = [](const json& j) { return j.is_object() && j.contains("required_m") && j.at("required_m").is_number() ? std::optional<double>(j.at("required_m").get<double>()) : std::nullopt; };
  const auto given = in(row), model = row.is_object() ? in(row.value("model_check", json::object())) : std::nullopt;
  return given && model ? std::max(*given, *model) : given ? given : model;
}

bool wallRowToConfirm(const json& row) { return row.is_object() && row.value("to_confirm", false); }

std::string wallRowState(const json& row, const char* pass, const char* fail, const char* open) {
  const std::string status = row.value("status", std::string());
  return status == "pass" ? pass : status == "fail" ? fail : wallRowToConfirm(row) ? "要確認" : open;
}

void carryLeftOut(const json& from, json& to) {
  for (const char* key : {"uncounted_walls", "to_confirm", "shortage_m", "state_text", "walls_left_out", "model_short", "model_check"})
    if (from.contains(key)) to[key] = from.at(key);
}

std::string leftOutWords(const json& row) {
  if (wallRowModelShort(row)) return row.value("state_text", std::string());  // lane oneanswer1
  if (!row.is_object() || !row.contains("walls_left_out")) return {};
  if (row.contains("uncounted_walls")) return row.at("uncounted_walls").at("text").get<std::string>();
  return row.value("state_text", std::string("未評価")) + "。" + leftOutList(row.at("walls_left_out"));
}

std::string leftOutNote(const json& report, const std::string& floor) {
  std::string text;
  if (!report.is_object()) return text;
  for (const auto& row : report.value("rows", json::array())) {
    if (row.value("floor", std::string()) != floor || (!row.contains("walls_left_out") && !wallRowModelShort(row))) continue;
    text += (text.empty() ? "" : "　") + row.value("direction", std::string()) + " 方向の壁量：" + leftOutWords(row);
  }
  return text;
}

std::string wallsOffNote(const json& report) {
  std::string text;
  if (!report.is_object() || !report.contains("walls_off")) return text;
  for (const auto& w : report.at("walls_off")) text += (text.empty() ? "" : "\n") + ("要確認：" + w.at("text").get<std::string>());
  return text;
}

std::string braceNote(const json& report, const std::string& floor) {
  std::string text;
  if (!report.is_object()) return text;
  for (const auto& row : report.value("brace_notices", json::array()))
    if (floor.empty() || row.value("floor", std::string()) == floor) text += (text.empty() ? "" : "\n") + row.value("text", std::string());
  return text;
}

std::string panelContactNote(const json& report, const std::string& floor, const std::string& direction, bool sheet) {
  std::string text;
  if (!report.is_object()) return text;
  for (const auto& row : report.value("panel_contact_notices", json::array()))
    if ((floor.empty() || row.value("floor", std::string()) == floor) && (direction.empty() || row.value("direction", std::string()) == direction))
      text += (text.empty() ? "" : "\n") + row.value(sheet ? "sheet_text" : "text", std::string());
  return text;
}

bool wallFloorsInOrder(const nlohmann::json& floors) {
  int before = 0;
  for (const auto& f : floors) {
    if (!f.is_object()) continue;
    const auto textOf = [&](const char* key) { return f.contains(key) && f.at(key).is_string() ? f.at(key).get<std::string>() : std::string(); };
    int n = doc::floorLevelStorey(textOf("name"));
    if (n == 0) n = doc::floorLevelStorey(textOf("id"));
    if (n == 0) n = doc::floorLevelStorey(textOf("id") + "FL");
    if (n == 0) continue;
    if (before != 0 && n < before) return false;
    before = n;
  }
  return true;
}

std::string wallQuantityCsv(const std::string& report) {
  const json r = json::parse(report);
  std::ostringstream out;
  out << "\xef\xbb\xbf"
      << "種別,ID,階,方向,区間長mm,補正後壁倍率,存在壁量m,地震必要m,風必要m,必要壁量m,評価,理由,但し書き,"
         "入力,根拠表\r\n";
  auto write = [&](const json& row, bool wall) {
    json values = {wall ? "耐力壁" : "階方向",
                   row.value("id", json()),
                   row.at("floor"),
                   row.at("direction"),
                   row.value("length_mm", json()),
                   row.value("ratio", json()),
                   row.value(wall ? "effective_m" : "existing_m", json()),
                   row.value("earthquake_m", json()),
                   row.value("wind_m", json()),
                   row.value("required_m", json()),
                   row.at("status"),
                   row.contains("uncounted_walls") ? json::array({row.at("uncounted_walls").at("text")}) : row.at("reasons"),
                   r.at("notice"),
                   r.at("inputs"),
                   r.at("table_snapshot")};
    bool first = true;
    for (const auto& v : values) {
      if (!first) out << ',';
      first = false;
      out << quote(v.is_null() ? "" : v.is_string() ? v.get<std::string>() : v.dump());
    }
    out << "\r\n";
  };
  for (const auto& row : r.at("rows")) write(row, false);
  for (const auto& row : r.at("walls")) write(row, true);
  return out.str();
}
// Lane bwspeed: worked out once while the document stays the same (Document::kept: its changes counted, its settings and
// the day the table's age is read on), as check_structure, check_frame's LAT rows, the N values and add_bearing_wall ask
// it again of the same state.
Result<std::string> checkWallQuantity(const doc::Document& d, const std::string& options) {
  // (asked by the app's own 偏心率, for its walls alone: without that comparison and the one with the model's values, kept apart)
  if (ownRatiosAsked) return d.keptButDevices<Result<std::string>>("wall_quantity_own:" + options, [&] { return checkWallQuantityMade(d, options); });
  return d.keptButDevices<Result<std::string>>("wall_quantity:" + options, [&]() -> Result<std::string> {
    WallModelValues model;
    auto made = checkWallQuantityMade(d, options, &model);
    if (!made) return made;
    return judgedWithModel(d, options, *made, model);  // lane oneanswer1
  });
}
}  // namespace sbr::construction
