// Lane rebarloft (docs/lanes/rebarloft.md): 小屋裏物置. See AtticStorage.h.
#include "sbr/doc/AtticStorage.h"
#include "sbr/doc/PlanDetails.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string fmt(double v, int digits = 2) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}
std::string mmText(double v) {
  // 1,400
  const long long n = std::llround(v);
  std::string s = std::to_string(std::llabs(n));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return (n < 0 ? "-" : "") + s;
}

constexpr const char* kAdvice = "平成12年6月1日 建設省住指発第682号（国交省 通達DB https://www.mlit.go.jp/notice/noticedata/sgml/105/81000288/81000288.html 、"
                                "2026-12-05 確認）：最高の内法高さ 1.4 m 以下、水平投影面積がその存する部分の床面積の 1/2 未満なら、階として取り扱う必要はない";
constexpr const char* kNotice = "昭和56年建設省告示第1100号 第三 第1項一号・第2項（令和6年国土交通省告示第447号による改正、令和7年4月1日施行。"
                                "平成12年告示第1351号は廃止。https://www.mlit.go.jp/common/001746169.pdf 、2026-12-05 確認）";

// The level a storage is used from, and the one above it (the next storey's floor), by the levels named …FL when there are.
const FloorLevel* levelNamed(const Document& d, const std::string& name) {
  for (const FloorLevel& l : d.settings().levels)
    if (l.name == name) return &l;
  return nullptr;
}
std::optional<double> nextStoreyAbove(const Document& d, double z) {
  std::optional<double> best;
  for (const FloorLevel& l : d.settings().levels)
    if (levelIsStorey(d.settings().levels, l) && l.elevation > z + 1.0 && (!best || l.elevation < *best)) best = l.elevation;
  return best;
}
// Lane smallfix9: a level at the floor of a storage that is no storey by its height (atticFloorLevel).
bool atticFloorOf(const AtticStorages& all, const FloorLevel& level) {
  for (const AtticStorage& s : all.items)
    if (s.hMax <= 1400.0 + 1e-6 && std::abs(s.floorZ - level.elevation) <= 50.0) return true;
  return false;
}
// The wall calculation's storey id for a level's name: 「2FL」 → 「2F」 (structure_assist's ids), else the name.
int wallFloorIndex(const AtticStorage& s, const json& floors) {
  std::vector<std::string> want;
  if (!s.wallFloor.empty()) want.push_back(s.wallFloor);
  else {
    std::string n = s.level;
    const auto space = n.rfind(' ');
    if (space != std::string::npos) n = n.substr(space + 1);
    if (const int k = floorLevelStorey(n); k > 0) {  // lane bugfix5: 「2階」「2F」 as 「2FL」
      want.push_back(std::to_string(k) + "F");
      want.push_back(std::to_string(k) + "階");
    } else if (n.size() > 2 && n.compare(n.size() - 2, 2, "FL") == 0) {
      want.push_back(n.substr(0, n.size() - 1));                 // 2F
      want.push_back(n.substr(0, n.size() - 2) + "階");          // 2階
    }
    want.push_back(s.level);
  }
  if (!floors.is_array()) return -1;
  for (const auto& w : want)
    for (std::size_t i = 0; i < floors.size(); ++i)
      if (floors[i].value("id", std::string()) == w || floors[i].value("name", std::string()) == w) return static_cast<int>(i);
  return -1;
}
// The region's handling (横浜市: 神奈川県建築基準法取扱基準 第6章), when its data has it.
json regionHandling(const Document& d, std::string* regionName) {
  const Region* r = regionOf(d);
  if (regionName) *regionName = r ? r->name : std::string();
  if (!r || !r->raw.count("attic_storage")) return json();
  const json j = json::parse(r->raw.at("attic_storage"), nullptr, false);
  return j.is_object() ? j : json();
}
std::string sourceText(const json& handling) {
  const json s = handling.value("source", json::object());
  return s.value("citation", s.value("title", std::string())) + "（" + s.value("url", std::string()) + "、" + s.value("checked_on", std::string()) +
         " 確認）";
}
// The storey's floor area (m²) from the area table (床面積, 令2条1項三号); none when not worked out.
std::map<std::string, double> legalFloors(const Document& d) {
  std::map<std::string, double> out;
  for (const AreaRow& r : areaTable(d).rows)
    if (r.enclosedKnown && r.legalKnown) out[r.level] = permitAreaValue(d, r.legalFloor);  // lane hlast: as the outline writes it
  return out;
}

// Lane hlast (例題H の 3 回目の比べ 見12): half the storey's floor area as the permit's papers write an area (52.99 / 2 =
// 26.495 written 26.49 when the figures are cut, not 26.50).
double halfOf(const Document& d, double floorM2) { return permitAreaValue(d, floorM2 * 1e6 / 2); }

struct Judged {
  AtticStorage s;
  std::optional<double> floorM2;  // the storey's 床面積
  double levelSum = 0;            // the storages of the storey, with their fixed stairs
  bool notStorey = false, known = false;
  std::vector<std::string> lines, open;  // the comparisons; 見る事
  std::string regionState;              // 床面積に入れない（行政の取扱い）: 値の内 / 要確認 / 未評価
};
std::vector<Judged> judge(const Document& d) {
  const AtticStorages all = atticStoragesOf(d);
  std::vector<Judged> out;
  if (all.items.empty()) return out;
  const auto floors = legalFloors(d);
  std::map<std::string, double> sums;
  for (const AtticStorage& s : all.items) sums[s.level] += s.countedM2();
  std::string regionName;
  const json handling = regionHandling(d, &regionName);
  for (const AtticStorage& s : all.items) {
    Judged j;
    j.s = s;
    j.levelSum = sums[s.level];
    if (const auto f = floors.find(s.level); f != floors.end()) j.floorM2 = f->second;
    const bool low = s.hMax <= 1400.0 + 1e-6;
    j.lines.push_back("最高の内法高さ " + mmText(s.hMax) + " mm（1.4 m 以下：" + (low ? "内" : "超える") + "）");
    if (j.floorM2) {
      const bool half = j.levelSum < *j.floorM2 / 2 - 1e-9;
      j.lines.push_back("水平投影面積 " + fmt(j.levelSum) + " m²（" + s.level + " の小屋裏物置の合計" +
                        (s.access == "fixed_stair" ? "、固定階段を含む" : "") + "）＜ " + s.level + " の床面積 " + fmt(*j.floorM2) + " m² × 1/2 = " +
                        fmt(halfOf(d, *j.floorM2)) + " m²：" + (half ? "内" : "超える"));
      j.known = true;
      j.notStorey = low && half;
    } else {
      j.lines.push_back(s.level + " の床面積が出ません（面積表で未評価）：1/2 と比べられません");
      j.open.push_back(s.level + " の床面積（壁・床から出る形にする）");
    }
    // The region's handling: the floor area, the windows, a fixed stair, a storage between storeys.
    if (handling.is_null()) {
      j.regionState = "未評価";
      j.open.push_back("床面積に入れない扱い・窓・固定階段：" + (regionName.empty() ? std::string("敷地の地域") : regionName) +
                       "の取扱い（特定行政庁の基準）が地域のデータにありません。申請先に確かめます");
    } else {
      bool within = j.notStorey;
      const double windowMax = handling.value("window_ratio_max", 0.05) * s.areaM2();
      const bool windows = s.windowAreaM2 <= windowMax + 1e-9;
      within &= windows;
      j.lines.push_back("窓等 " + fmt(s.windowAreaM2) + " m² ≦ 床面積 " + fmt(s.areaM2()) + " m² × 1/20 = " + fmt(windowMax) + " m²：" +
                        (windows ? "内" : "超える"));
      if (s.access == "fixed_stair") {
        const bool allowed = handling.value("fixed_stair_allowed", false);
        within &= allowed;
        j.lines.push_back(std::string("固定階段：") + (allowed ? "可（階段の水平投影面積 " + fmt(s.stairAreaM2) + " m² を小屋裏物置に入れました）" : "この地域の取扱いでは不可"));
        if (allowed) j.open.push_back("固定階段が令第23条・令第25条を満たすか（工程 5 の階段で確かめます）");
      } else {
        j.lines.push_back("はしご等：方法は特定しない");
      }
      // ③: between storeys (a storey's floor above it): the room under it 2.1 m or more.
      if (const auto above = nextStoreyAbove(d, s.floorZ)) {
        const FloorLevel* l = levelNamed(d, s.level);
        const double under = l ? s.floorZ - l->elevation : 0.0;
        const bool tall = under >= handling.value("between_room_ceiling_mm", 2100.0) - 1e-6;
        within &= tall;
        j.lines.push_back("階の中間：床の高さは " + s.level + " から " + mmText(under) + " mm（直下の居室の天井高 2.1 m 以上：" + (tall ? "内" : "足りない") +
                          "。天井の仕上げの厚さは見ていません）");
        (void)above;
      }
      j.open.push_back("用途は収納だけか、区画（床・天井・壁・戸）の要否は図書で確かめます");
      j.regionState = within ? "値の内" : "要確認";
      j.lines.push_back("床面積に入れない扱い：" + sourceText(handling) + "：" + (within ? "階とみなさず、床面積に入れない" : "当たらない所がある（要確認）"));
    }
    out.push_back(std::move(j));
  }
  return out;
}

json point2(const gp_Pnt& p) { return json::array({p.X(), p.Y()}); }
}  // namespace

double AtticStorage::areaM2() const {
  double a = 0;
  for (std::size_t i = 0; i < outline.size(); ++i) {
    const gp_Pnt& p = outline[i];
    const gp_Pnt& q = outline[(i + 1) % outline.size()];
    a += p.X() * q.Y() - q.X() * p.Y();
  }
  return std::abs(a) / 2 / 1e6;
}

AtticStorages atticStoragesOf(const Document& document) {
  AtticStorages out;
  const json j = json::parse(document.settings().atticStorages, nullptr, false);
  if (!j.is_object()) return out;
  out.eighthZero = j.value("eighth_zero", true);
  out.sideParts = j.value("side_parts", std::string("covered"));
  out.source = j.value("source", std::string());
  for (const auto& i : j.value("items", json::array())) {
    if (!i.is_object()) continue;
    AtticStorage s;
    s.name = i.value("name", std::string());
    s.level = i.value("level", std::string());
    for (const auto& p : i.value("outline", json::array()))
      if (p.is_array() && p.size() == 2 && p[0].is_number() && p[1].is_number()) s.outline.emplace_back(p[0].get<double>(), p[1].get<double>(), 0);
    s.floorZ = i.value("floor_z", 0.0);
    s.hMax = i.value("h_max", 0.0);
    s.hAvg = i.value("h_avg", 0.0);
    s.access = i.value("access", std::string("ladder"));
    s.stairAreaM2 = i.value("stair_area_m2", 0.0);
    s.windowAreaM2 = i.value("window_area_m2", 0.0);
    s.wallFloor = i.value("wall_floor", std::string());
    if (s.outline.size() >= 3) out.items.push_back(std::move(s));
  }
  // Lane smallfix9: a storage taken on the loft's own level (its floor, 「ロフトFL」) is used from the storey under it.
  const auto& levels = document.settings().levels;
  for (AtticStorage& s : out.items) {
    const FloorLevel* on = levelNamed(document, s.level);
    if (!on || !atticFloorOf(out, *on)) continue;
    const FloorLevel* under = nullptr;
    for (const FloorLevel& l : levels)
      if (l.elevation < on->elevation - 1.0 && levelIsStorey(levels, l) && !isGroundLevelName(l.name) && !atticFloorOf(out, l) &&
          (!under || l.elevation > under->elevation))
        under = &l;
    if (under) s.level = under->name;
  }
  return out;
}

bool atticFloorLevel(const Document& document, const FloorLevel& level) { return atticFloorOf(atticStoragesOf(document), level); }

Result<std::string> atticStoragesText(const Document& document, const std::string& input) {
  using R = Result<std::string>;
  const json in = json::parse(input, nullptr, false);
  if (!in.is_object()) return R::failure("小屋裏物置は {items: [...]} で指定します");
  for (const auto& [k, v] : in.items()) {
    (void)v;
    if (k != "items" && k != "eighth_zero" && k != "source" && k != "side_parts") return R::failure("小屋裏物置の不明な項目: " + k);
  }
  json out = json::object();
  const json items = in.value("items", json::array());
  if (!items.is_array() || items.size() > 20) return R::failure("items は 20 個までの配列です");
  if (items.empty()) return std::string("{}");
  json list = json::array();
  std::set<std::string> names;
  int n = 0;
  for (const auto& i : items) {
    ++n;
    if (!i.is_object()) return R::failure("小屋裏物置は {…} で指定します");
    static const std::set<std::string> keys{"name", "level", "outline", "floor_z", "h_max", "h_avg", "access", "stair_area_m2",
                                           "window_area_m2", "wall_floor"};
    for (const auto& [k, v] : i.items()) {
      (void)v;
      if (!keys.count(k)) return R::failure("小屋裏物置の不明な項目: " + k);
    }
    json o;
    o["name"] = i.contains("name") && i.at("name").is_string() && !i.at("name").get<std::string>().empty() ? i.at("name").get<std::string>()
                                                                                                          : "小屋裏物置" + std::to_string(n);
    if (!names.insert(o["name"].get<std::string>()).second) return R::failure("小屋裏物置の名前が重なっています: " + o["name"].get<std::string>());
    if (!i.contains("level") || !i.at("level").is_string() || !levelNamed(document, i.at("level").get<std::string>()))
      return R::failure("level は利用する階のレベルの名前です（get_levels の name。例：2FL）");
    o["level"] = i.at("level");
    const FloorLevel* level = levelNamed(document, i.at("level").get<std::string>());
    if (!i.contains("outline") || !i.at("outline").is_array() || i.at("outline").size() < 3 || i.at("outline").size() > 100)
      return R::failure("outline は平面の点 [x, y]（mm）を 3〜100 個です");
    std::vector<gp_Pnt> pts;
    for (const auto& p : i.at("outline")) {
      if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number()) return R::failure("outline は平面の点 [x, y]（mm）です");
      const double x = p[0].get<double>(), y = p[1].get<double>();
      if (!std::isfinite(x) || !std::isfinite(y) || std::abs(x) > 1e9 || std::abs(y) > 1e9) return R::failure("outline の点が範囲外です");
      pts.emplace_back(x, y, 0);
    }
    double area = 0;
    for (std::size_t k = 0; k < pts.size(); ++k) area += pts[k].X() * pts[(k + 1) % pts.size()].Y() - pts[(k + 1) % pts.size()].X() * pts[k].Y();
    if (std::abs(area) / 2 < 1e4) return R::failure("outline が面になっていません（0.01 m² 未満）");
    if (area < 0) std::reverse(pts.begin(), pts.end());
    o["outline"] = json::array();
    for (const gp_Pnt& p : pts) o["outline"].push_back(point2(p));
    const auto number = [&](const char* key, double low, double high, const char* what) -> std::optional<double> {
      if (!i.contains(key) || !i.at(key).is_number()) return std::nullopt;
      const double v = i.at(key).get<double>();
      if (!std::isfinite(v) || v < low || v > high) return std::nullopt;
      (void)what;
      return v;
    };
    const auto fz = number("floor_z", -1e9, 1e9, "");
    if (!fz) return R::failure("floor_z（小屋裏物置の床の高さ、世界の Z mm）を指定します");
    if (*fz < level->elevation) return R::failure("小屋裏物置の床が利用する階の床より下です");
    o["floor_z"] = *fz;
    const auto hMax = number("h_max", 1, 10000, ""), hAvg = number("h_avg", 1, 10000, "");
    if (!hMax) return R::failure("h_max（最高の内法高さ mm）を指定します");
    if (!hAvg) return R::failure("h_avg（内法高さの平均 mm。壁量の小屋裏面積に使います）を指定します");
    if (*hAvg > *hMax + 1e-6) return R::failure("内法高さの平均が最高より大きくなっています");
    o["h_max"] = *hMax;
    o["h_avg"] = *hAvg;
    const std::string access = i.value("access", std::string("ladder"));
    if (access != "ladder" && access != "fixed_stair") return R::failure("access は ladder（はしご等）か fixed_stair（固定階段）です");
    o["access"] = access;
    if (access == "fixed_stair") {
      const auto stair = number("stair_area_m2", 0, 100, "");
      if (!stair) return R::failure("固定階段の時は stair_area_m2（階段の水平投影面積 m²）を指定します");
      o["stair_area_m2"] = *stair;
    } else if (i.contains("stair_area_m2")) {
      return R::failure("stair_area_m2 は固定階段（access: fixed_stair）の時だけです");
    }
    if (i.contains("window_area_m2")) {
      const auto w = number("window_area_m2", 0, 100, "");
      if (!w) return R::failure("window_area_m2 は 0〜100 m² です");
      o["window_area_m2"] = *w;
    } else {
      o["window_area_m2"] = 0.0;
    }
    if (i.contains("wall_floor")) {
      if (!i.at("wall_floor").is_string()) return R::failure("wall_floor は壁量の階の id（例：2F）です");
      if (!i.at("wall_floor").get<std::string>().empty()) o["wall_floor"] = i.at("wall_floor");
    }
    list.push_back(o);
  }
  out["items"] = list;
  if (in.contains("eighth_zero")) {
    if (!in.at("eighth_zero").is_boolean()) return R::failure("eighth_zero は true/false です");
    out["eighth_zero"] = in.at("eighth_zero");
  } else {
    out["eighth_zero"] = true;
  }
  // 告示1100号 第四 一号の読み（docs/lanes/rebarloft.md）：covered（掛かる分だけ、既定：オーナーの決定 2026-12-05）／whole（字のまま）。
  const std::string sides = in.value("side_parts", std::string("covered"));
  if (sides != "covered" && sides != "whole") return R::failure("side_parts は covered（側端部分に掛かる分だけ）か whole（階全体の a）です");
  out["side_parts"] = sides;
  if (in.contains("source")) {
    if (!in.at("source").is_string()) return R::failure("source は文字列です");
    if (!in.at("source").get<std::string>().empty()) out["source"] = in.at("source");
  }
  return out.dump();
}

Status setAtticStorages(Modeler& modeler, const std::string& input) {
  const auto text = atticStoragesText(modeler.document(), input);
  if (!text) return Status::failure(text.error());
  return modeler.setAtticStoragesText(*text);
}

double atticAreaIn(const AtticStorage& storage, double x0, double x1, double y0, double y1) {
  // Sutherland–Hodgman: the outline clipped by the rectangle's four sides.
  std::vector<std::pair<double, double>> poly;
  for (const gp_Pnt& p : storage.outline) poly.emplace_back(p.X(), p.Y());
  const auto clip = [&](auto inside, auto cross) {
    std::vector<std::pair<double, double>> out;
    for (std::size_t i = 0; i < poly.size(); ++i) {
      const auto a = poly[i], b = poly[(i + 1) % poly.size()];
      const bool ia = inside(a), ib = inside(b);
      if (ia && ib) out.push_back(b);
      else if (ia && !ib) out.push_back(cross(a, b));
      else if (!ia && ib) {
        out.push_back(cross(a, b));
        out.push_back(b);
      }
    }
    poly = std::move(out);
  };
  const auto atX = [](double x) {
    return [x](std::pair<double, double> a, std::pair<double, double> b) {
      const double t = (x - a.first) / (b.first - a.first);
      return std::pair{x, a.second + t * (b.second - a.second)};
    };
  };
  const auto atY = [](double y) {
    return [y](std::pair<double, double> a, std::pair<double, double> b) {
      const double t = (y - a.second) / (b.second - a.second);
      return std::pair{a.first + t * (b.first - a.first), y};
    };
  };
  clip([&](auto p) { return p.first >= x0; }, atX(x0));
  if (!poly.empty()) clip([&](auto p) { return p.first <= x1; }, atX(x1));
  if (!poly.empty()) clip([&](auto p) { return p.second >= y0; }, atY(y0));
  if (!poly.empty()) clip([&](auto p) { return p.second <= y1; }, atY(y1));
  double a = 0;
  for (std::size_t i = 0; i < poly.size(); ++i) {
    const auto p = poly[i], q = poly[(i + 1) % poly.size()];
    a += p.first * q.second - q.first * p.second;
  }
  return std::abs(a) / 2 / 1e6;
}

std::vector<AtticWallShare> atticWallShares(const Document& document, const json& floors) {
  std::vector<AtticWallShare> out;
  const AtticStorages all = atticStoragesOf(document);
  if (all.items.empty()) return out;
  std::optional<std::map<std::string, double>> legal;  // only when a storey's area_m2 is not given
  // h: the largest average of the storages of one storey; A: the storey's storages together for the 1/8.
  std::map<int, double> hOf, sumOf;
  std::vector<int> index;
  for (const AtticStorage& s : all.items) {
    const int k = wallFloorIndex(s, floors);
    index.push_back(k);
    hOf[k] = std::max(hOf[k], s.hAvg / 1000.0);
    sumOf[k] += s.countedM2();
  }
  for (std::size_t i = 0; i < all.items.size(); ++i) {
    const AtticStorage& s = all.items[i];
    AtticWallShare w;
    w.item = i;
    w.floor = index[i];
    w.A = s.countedM2();
    w.h = hOf[w.floor];
    std::optional<double> storeyArea;
    if (w.floor >= 0 && floors[w.floor].contains("area_m2") && floors[w.floor].at("area_m2").is_number())
      storeyArea = floors[w.floor].at("area_m2").get<double>();
    if (!storeyArea) {
      if (!legal) legal = legalFloors(document);
      if (const auto f = legal->find(s.level); f != legal->end()) storeyArea = f->second;
    }
    const double sum = sumOf[w.floor];
    const bool eighth = storeyArea && sum <= *storeyArea / 8 + 1e-9;
    w.zeroed = eighth && all.eighthZero;
    w.a = w.zeroed ? 0.0 : w.h / 2.1 * w.A;
    std::string text = s.name + "：A = " + fmt(w.A) + " m²" + (s.access == "fixed_stair" ? "（固定階段を含む）" : "") + "、h = " + fmt(w.h) + " m";
    if (storeyArea)
      text += "。" + s.level + " の物置等の合計 " + fmt(sum) + " m² " + (eighth ? "≦" : "＞") + " 床面積 " + fmt(*storeyArea) + " m² × 1/8 = " +
              fmt(*storeyArea / 8) + " m²";
    else
      text += "。" + s.level + " の床面積が分からず、1/8 と比べられません";
    text += w.zeroed ? "：a = 0（「零とすることができる」）" : "：a = h / 2.1 × A = " + fmt(w.h) + " / 2.1 × " + fmt(w.A) + " = " + fmt(w.a) + " m²";
    if (eighth && !all.eighthZero) text += "（1/8 以下だが、足す設定）";
    if (w.floor < 0) text += "。壁量の階に当てられません（wall_floor で壁量の階の id を指定します）";
    w.basis = text;
    out.push_back(std::move(w));
  }
  return out;
}

std::string atticStoragesJson(const Document& document) {
  const AtticStorages all = atticStoragesOf(document);
  json items = json::array();
  const auto judged = judge(document);
  const json wallFloors = json::parse(document.settings().wallCalculation, nullptr, false).value("floors", json::array());
  const auto shares = atticWallShares(document, wallFloors);
  for (std::size_t i = 0; i < all.items.size(); ++i) {
    const AtticStorage& s = all.items[i];
    json o = {{"name", s.name}, {"level", s.level}, {"area_m2", s.areaM2()}, {"counted_m2", s.countedM2()}, {"h_max", s.hMax},
              {"h_avg", s.hAvg}, {"access", s.access}, {"window_area_m2", s.windowAreaM2}, {"floor_z", s.floorZ}};
    json outline = json::array();
    for (const gp_Pnt& p : s.outline) outline.push_back(point2(p));
    o["outline"] = outline;
    if (i < judged.size()) {
      const Judged& j = judged[i];
      o["storey_floor_m2"] = j.floorM2 ? json(*j.floorM2) : json();
      o["not_a_storey"] = j.known ? json(j.notStorey) : json();
      o["floor_area_handling"] = j.regionState;
      o["lines"] = j.lines;
      o["to_check"] = j.open;
    }
    if (i < shares.size())
      o["wall"] = {{"wall_floor_index", shares[i].floor}, {"A", shares[i].A}, {"h", shares[i].h}, {"a", shares[i].a},
                   {"zeroed", shares[i].zeroed}, {"basis", shares[i].basis}};
    items.push_back(o);
  }
  std::string regionName;
  const json handling = regionHandling(document, &regionName);
  return json{{"items", items},
              {"eighth_zero", all.eighthZero},
              {"side_parts", all.sideParts},
              {"source", all.source},
              {"region", regionName},
              {"region_handling", handling.is_null() ? json("この地域のデータに小屋裏物置の取扱いがありません（見る事）") : json(sourceText(handling))},
              {"basis", {kAdvice, kNotice}}}
      .dump();
}

std::vector<PermitCheck> atticPlanChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const Judged& j : judge(document)) {
    std::string details = kAdvice + std::string("：") + (j.known ? (j.notStorey ? "階として扱わない" : "階として扱う（要確認）") : "未評価");
    for (const auto& l : j.lines) details += "\n" + l;
    for (const auto& o : j.open) details += "\n見る事：" + o;
    const bool attention = !j.known || !j.notStorey || j.regionState != "値の内";
    out.push_back({"小屋裏物置 " + j.s.name + "（" + j.s.level + " から利用、" + fmt(j.s.countedM2()) + " m²）",
                   !j.known ? "未評価" : !j.notStorey || j.regionState == "要確認" ? "要確認" : j.regionState == "未評価" ? "入力済み" : "参考値内",
                   details, {}, attention});
  }
  return out;
}

std::vector<PermitCheck> atticWallChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const AtticStorages all = atticStoragesOf(document);
  if (all.items.empty()) return out;
  const json wall = json::parse(document.settings().wallCalculation, nullptr, false);
  const json floors = wall.is_object() ? wall.value("floors", json::array()) : json::array();
  const auto shares = atticWallShares(document, floors);
  std::string details = std::string(kNotice) + "：当該階又は上の階の物置等は、当該階の床面積に小屋裏面積を加える（下の階にも足します）。";
  bool unmatched = false;
  for (const AtticWallShare& w : shares) {
    details += "\n" + w.basis;
    if (w.floor >= 0 && w.a > 0) {
      std::string to;
      for (int k = 0; k <= w.floor; ++k) to += (to.empty() ? "" : "・") + floors[k].value("name", floors[k].value("id", std::string()));
      details += "\n　→ " + to + " に足します";
    }
    unmatched |= w.floor < 0 && w.a > 0;
  }
  details += std::string("\n階ごとの必要壁量は Lw の Af も「床面積＋小屋裏面積」なので変わりません。四分割法の側端部分には、") +
             (all.sideParts == "whole" ? "階全体の a を各側端部分に足します（告示 第四 一号の字のままの読み、安全側。side_parts: whole）"
                                       : "その側端部分に掛かる物置の分の a を足します（告示 第四 一号の読み：オーナーの決定 2026-12-05「掛かる分だけ」）") +
             "。壁量の階の床面積（area_m2）には小屋裏物置を含めないで入れます。";
  out.push_back({"小屋裏物置の壁量の加算", floors.empty() ? "未評価" : unmatched ? "要確認" : "参考", floors.empty() ? details + "\n壁量の入力がまだありません。" : details,
                 {}, floors.empty() || unmatched});
  return out;
}

draw::Table atticStorageTable(const Document& document) {
  draw::Table t;
  t.title = "小屋裏物置の扱い";
  t.headers = {"名前", "利用する階", "水平投影面積", "最高の内法高さ", "階の床面積 × 1/2", "階として", "床面積", "壁量の小屋裏面積 a"};
  const AtticStorages all = atticStoragesOf(document);
  if (all.items.empty()) return t;
  const auto judged = judge(document);
  const json wall = json::parse(document.settings().wallCalculation, nullptr, false);
  const auto shares = atticWallShares(document, wall.is_object() ? wall.value("floors", json::array()) : json::array());
  for (std::size_t i = 0; i < judged.size(); ++i) {
    const Judged& j = judged[i];
    t.rows.push_back({j.s.name, j.s.level, fmt(j.s.countedM2()) + " m²", mmText(j.s.hMax) + " mm（平均 " + mmText(j.s.hAvg) + "）",
                      j.floorM2 ? fmt(halfOf(document, *j.floorM2)) + " m²" : "未評価",
                      !j.known ? "未評価" : j.notStorey ? "扱わない" : "扱う（要確認）",
                      j.regionState == "値の内" ? "算入しない" : j.regionState == "要確認" ? "要確認" : "未評価（行政庁に確かめる）",
                      i < shares.size() ? (shares[i].zeroed ? "0（1/8 以下）" : fmt(shares[i].a) + " m²") : "—"});
  }
  std::string regionName;
  const json handling = regionHandling(document, &regionName);
  t.notes = {std::string("階として：") + kAdvice + "。",
             handling.is_null() ? "床面積：" + (regionName.empty() ? std::string("敷地の地域") : regionName) + "の取扱いが地域のデータにありません（申請先に確かめます）。"
                                : "床面積：" + sourceText(handling) + "（窓等は床面積の 1/20 以下、固定階段は令第23条・第25条を満たし階段部分を水平投影面積に入れる）。",
             std::string("壁量：") + kNotice + "。a = (h / 2.1) × A、A が存する階の床面積の 1/8 以下なら 0 にできる。"};
  if (!all.source.empty()) t.notes.push_back("小屋裏物置の資料：" + all.source);
  return t;
}

std::vector<draw::Item> atticStorageItems(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                          std::vector<draw::View::BracingMark>& marks) {
  std::vector<draw::Item> out;
  if (spec.insulation || !storeyPlan(spec) || !spec.bracingFloor.empty()) return out;
  const AtticStorages all = atticStoragesOf(document);
  if (all.items.empty()) return out;
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt l = p.Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  const double cutZ = spec.frame.Location().Z();
  for (const AtticStorage& s : all.items) {
    const std::string words = s.name + " " + fmt(s.countedM2()) + "m² CH≦" + mmText(s.hMax);
    if (spec.kind == draw::ViewKind::Plan) {
      const FloorLevel* l = levelNamed(document, s.level);
      if (!l) continue;
      const auto next = nextStoreyAbove(document, l->elevation);
      if (cutZ < l->elevation - 1.0 || (next && cutZ >= *next - 1.0) || cutZ > s.floorZ + s.hMax) continue;
      draw::Item outline;
      outline.kind = draw::Item::Kind::Polyline;
      outline.pen = draw::Pen::Hidden;  // above the cut
      outline.closed = true;
      double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
      for (const gp_Pnt& p : s.outline) {
        outline.points.push_back(uv(gp_Pnt(p.X(), p.Y(), s.floorZ)));
        u0 = std::min(u0, outline.points.back().X());
        v0 = std::min(v0, outline.points.back().Y());
        u1 = std::max(u1, outline.points.back().X());
        v1 = std::max(v1, outline.points.back().Y());
      }
      out.push_back(std::move(outline));
      draw::View::BracingMark m{gp_Pnt2d((u0 + u1) / 2, (v0 + v1) / 2), "上部 " + words, 2.5};
      m.beside = true;
      m.lo = gp_Pnt2d(u0, v0);
      m.hi = gp_Pnt2d(u1, v1);
      marks.push_back(m);
    } else if (spec.kind == draw::ViewKind::Section) {
      // Where the cut plane (local z = 0) crosses the outline: pairs of crossings along the cut.
      std::vector<double> at;
      double vLow = 0, vHigh = 0;
      for (std::size_t i = 0; i < s.outline.size(); ++i) {
        const gp_Pnt a = gp_Pnt(s.outline[i].X(), s.outline[i].Y(), s.floorZ).Transformed(toLocal);
        const gp_Pnt b = gp_Pnt(s.outline[(i + 1) % s.outline.size()].X(), s.outline[(i + 1) % s.outline.size()].Y(), s.floorZ).Transformed(toLocal);
        if ((a.Z() > 0) == (b.Z() > 0)) continue;
        const double t = a.Z() / (a.Z() - b.Z());
        at.push_back(a.X() + t * (b.X() - a.X()));
        vLow = a.Y() + t * (b.Y() - a.Y());
      }
      if (at.size() < 2) continue;
      const gp_Pnt up = gp_Pnt(s.outline[0].X(), s.outline[0].Y(), s.floorZ + s.hMax).Transformed(toLocal);
      const gp_Pnt down = gp_Pnt(s.outline[0].X(), s.outline[0].Y(), s.floorZ).Transformed(toLocal);
      vHigh = vLow + (up.Y() - down.Y());
      std::sort(at.begin(), at.end());
      for (std::size_t k = 0; k + 1 < at.size(); k += 2) {
        draw::Item box;
        box.kind = draw::Item::Kind::Polyline;
        box.pen = draw::Pen::Hidden;
        box.closed = true;
        box.points = {gp_Pnt2d(at[k], vLow), gp_Pnt2d(at[k + 1], vLow), gp_Pnt2d(at[k + 1], vHigh), gp_Pnt2d(at[k], vHigh)};
        out.push_back(std::move(box));
        // Lane sectab (例題H の 2 回目の比べ 申4): its floor cut (a solid line) and its highest inner height measured on it
        // (the 1.4 m of the rule read off the section, as 熊本の作成例 0-7 draws it), a fifth in from its left end. On the
        // sections that write heights (not the framing elevations).
        if (spec.heightDims) {
          const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
          const auto line = [&](draw::Pen pen, double xa, double ya, double xb, double yb) {
            draw::Item l;
            l.kind = draw::Item::Kind::Line;
            l.pen = pen;
            l.points = {gp_Pnt2d(xa, ya), gp_Pnt2d(xb, yb)};
            out.push_back(std::move(l));
          };
          line(draw::Pen::Visible, at[k], vLow, at[k + 1], vLow);
          const double u = at[k] + std::clamp(0.2 * (at[k + 1] - at[k]), 3.0 * sp, 8.0 * sp);
          line(draw::Pen::Dimension, u, vLow, u, vHigh);
          for (const double v : {vLow, vHigh}) line(draw::Pen::Dimension, u - 0.85 * sp, v - 0.85 * sp, u + 0.85 * sp, v + 0.85 * sp);
          // Lane hlast (例題H の 3 回目の比べ 申4): its words led out to a clear place (written up along the line inside, 2 mm
          // high, they lay among the roof framing's posts and purlins and could not be read): the sheet's rule for words,
          // near the line where clear (horizontal), else the margin's column; the line itself stays in the storage.
          marks.push_back({gp_Pnt2d(u, (vLow + vHigh) / 2), "内法 " + mmText(s.hMax), 2.5});
        }
        draw::View::BracingMark m{gp_Pnt2d((at[k] + at[k + 1]) / 2, (vLow + vHigh) / 2), words + "（平均 " + mmText(s.hAvg) + "）", 2.5};
        m.beside = true;
        m.lo = gp_Pnt2d(at[k], vLow);
        m.hi = gp_Pnt2d(at[k + 1], vHigh);
        marks.push_back(m);
      }
    }
  }
  return out;
}

}  // namespace sbr::doc
