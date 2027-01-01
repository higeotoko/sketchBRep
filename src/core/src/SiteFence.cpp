#include "sbr/doc/SiteFence.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/LimitText.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/Zoning.h"  // lane twozones1

namespace sbr::doc {
namespace {
using nlohmann::json;

// 令第61条・令第62条の8 (e-Gov 法令検索, lawId 325CO0000000338, 令和8年11月1日施行の版, read 2026-12-05).
constexpr double kCbMaxHeight = 2200;          // 令62条の8 一
constexpr double kCbThinHeight = 2000;         // 令62条の8 二（高さ 2 m 以下の塀は 10 cm）
constexpr double kCbThickness = 150, kCbThinThickness = 100;
constexpr double kCbLowHeight = 1200;          // 令62条の8 柱書（1.2 m 以下は五・七を除く）
constexpr double kCbBarDiameter = 9;           // 令62条の8 三・四・五
constexpr double kCbBarSpacing = 800;          // 令62条の8 四
constexpr double kCbButtressSpacing = 3400;    // 令62条の8 五（突出は高さの 1/5 以上）
constexpr double kCbFootingDepth = 350, kCbEmbedment = 300;  // 令62条の8 七
constexpr double kMasonryMaxHeight = 1200;     // 令61条 一
constexpr double kMasonryButtressSpacing = 4000;  // 令61条 三（突出は壁の厚さの 1.5 倍以上）
constexpr double kMasonryEmbedment = 200;      // 令61条 四
const char* const kLawRead = "e-Gov 令和8年11月1日施行の版、2026-12-05 確認";

const std::set<std::string>& structures() {
  static const std::set<std::string> s{"reinforced_cb", "masonry", "fence", "cb_fence"};
  return s;
}
const std::set<std::string>& statuses() {
  static const std::set<std::string> s{"new", "existing", "remove"};
  return s;
}

bool oneLine(const json& j, const char* key, std::size_t max = 300) {
  if (!j.contains(key)) return true;
  if (!j.at(key).is_string()) return false;
  const auto s = j.at(key).get<std::string>();
  return s.size() <= max && s.find_first_of("\r\n") == std::string::npos;
}

std::optional<std::vector<std::array<double, 2>>> line(const json& j) {
  if (!j.is_array() || j.size() < 2) return std::nullopt;
  std::vector<std::array<double, 2>> out;
  for (const auto& p : j) {
    if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number()) return std::nullopt;
    const double x = p[0].get<double>(), y = p[1].get<double>();
    if (!std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
    if (!out.empty() && std::hypot(out.back()[0] - x, out.back()[1] - y) < 1.0) continue;
    out.push_back({x, y});
  }
  if (out.size() < 2) return std::nullopt;
  return out;
}

std::string mm(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.0f", v);
  std::string d = buf;
  const std::size_t start = d[0] == '-' ? 1 : 0;
  for (int i = static_cast<int>(d.size()) - 3; i > static_cast<int>(start); i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}

bool isBlock(const std::string& structure) { return structure == "reinforced_cb" || structure == "cb_fence"; }
bool hasWall(const std::string& structure) { return structure != "fence"; }

double pointToSegment(const std::array<double, 2>& p, const std::array<double, 2>& a, const std::array<double, 2>& b) {
  const double dx = b[0] - a[0], dy = b[1] - a[1], l2 = dx * dx + dy * dy;
  double t = l2 > 1e-9 ? ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / l2 : 0.0;
  t = std::clamp(t, 0.0, 1.0);
  return std::hypot(p[0] - (a[0] + t * dx), p[1] - (a[1] + t * dy));
}

std::string fenceName(const SiteFence& f, std::size_t i) {
  return "塀 " + (f.name.empty() ? std::to_string(i + 1) : f.name);
}
}  // namespace

std::string fenceStructureName(const std::string& structure) {
  if (structure == "reinforced_cb") return "補強CB造";
  if (structure == "masonry") return "組積造";
  if (structure == "fence") return "フェンス";
  if (structure == "cb_fence") return "補強CB造＋フェンス";
  return structure;
}

std::string fenceStatusName(const std::string& status) {
  if (status == "new") return "新設";
  if (status == "existing") return "既存";
  if (status == "remove") return "撤去";
  return status;
}

double fenceComparedHeight(const SiteFence& f) { return hasWall(f.structure) ? f.wallHeightMm : f.fenceHeightMm; }

double fenceTotalHeight(const SiteFence& f) {
  if (f.structure == "fence") return f.fenceHeightMm;
  if (f.structure == "cb_fence") return f.wallHeightMm + f.fenceHeightMm;
  return f.wallHeightMm;
}

std::string fenceLabel(const SiteFence& f) {
  std::string status = fenceStatusName(f.status);
  if (f.structure == "cb_fence" && f.baseExisting && f.status == "new") status = "既存CB＋新設フェンス";
  std::string text = "塀（" + status + "・";
  if (f.structure == "cb_fence") {
    text += "CB" + (f.wallHeightMm > 0 ? " H=" + mm(f.wallHeightMm) : std::string()) + "＋フェンス" +
            (f.fenceHeightMm > 0 ? " H=" + mm(f.fenceHeightMm) : std::string());
  } else {
    text += fenceStructureName(f.structure);
    const double h = fenceComparedHeight(f);
    if (h > 0) text += " H=" + mm(h);
  }
  if (hasWall(f.structure) && f.thicknessMm > 0) text += " t=" + mm(f.thicknessMm);
  text += "）";
  if (!f.name.empty()) text = f.name + " " + text;
  if (!f.note.empty()) text += f.note;
  return text;
}

std::vector<std::array<double, 2>> offsetFenceLine(const std::vector<std::array<double, 2>>& p, double d) {
  std::vector<std::array<double, 2>> out;
  if (p.size() < 2) return p;
  std::vector<std::array<double, 2>> normals;
  for (std::size_t i = 0; i + 1 < p.size(); ++i) {
    const double dx = p[i + 1][0] - p[i][0], dy = p[i + 1][1] - p[i][1], l = std::hypot(dx, dy);
    normals.push_back(l > 1e-9 ? std::array<double, 2>{-dy / l, dx / l} : std::array<double, 2>{0, 0});
  }
  for (std::size_t i = 0; i < p.size(); ++i) {
    std::array<double, 2> n;
    double scale = d;
    if (i == 0) n = normals.front();
    else if (i + 1 == p.size()) n = normals.back();
    else {
      const auto& a = normals[i - 1];
      const auto& b = normals[i];
      n = {a[0] + b[0], a[1] + b[1]};
      const double l = std::hypot(n[0], n[1]);
      if (l < 1e-9) n = b;
      else {
        n = {n[0] / l, n[1] / l};
        const double c = n[0] * b[0] + n[1] * b[1];
        scale = c > 0.25 ? d / c : d * 4;
      }
    }
    out.push_back({p[i][0] + n[0] * scale, p[i][1] + n[1] * scale});
  }
  return out;
}

SiteFences siteFencesOf(const Document& document) { return siteFencesFromJson(document.settings().siteFences); }

SiteFences siteFencesFromJson(const std::string& text) {
  SiteFences d;
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return d;
  for (const auto& f : j.value("fences", json::array())) {
    if (!f.is_object()) continue;
    const auto l = line(f.value("points", json()));
    if (!l) continue;
    SiteFence s;
    s.points = *l;
    s.structure = f.value("structure", std::string());
    s.status = f.value("status", std::string("new"));
    s.baseExisting = f.value("base_existing", false);
    s.wallHeightMm = f.value("wall_height_mm", 0.0);
    s.fenceHeightMm = f.value("fence_height_mm", 0.0);
    s.thicknessMm = f.value("thickness_mm", 0.0);
    s.noButtress = f.value("no_buttress", false);
    s.buttressSpacingMm = f.value("buttress_spacing_mm", 0.0);
    s.buttressProjectionMm = f.value("buttress_projection_mm", 0.0);
    s.buttressHeightMm = f.value("buttress_height_mm", 0.0);
    s.footingWidthMm = f.value("footing_width_mm", 0.0);
    s.barDiameterMm = f.value("bar_diameter_mm", 0.0);
    s.barSpacingMm = f.value("bar_spacing_mm", 0.0);
    s.edgeBars = f.value("edge_bars", false);
    s.barAnchor = f.value("bar_anchor", std::string());
    s.footingDepthMm = f.value("footing_depth_mm", 0.0);
    s.embedmentMm = f.value("embedment_mm", 0.0);
    s.blockClass = f.value("block_class", std::string());
    s.calculated = f.value("calculated", false);
    s.onRetainingWall = f.value("on_retaining_wall", false);
    s.name = f.value("name", std::string());
    s.note = f.value("note", std::string());
    d.fences.push_back(std::move(s));
  }
  d.none = j.value("none", false);
  d.source = j.value("source", std::string());
  return d;
}

Result<std::string> normalizeSiteFences(const std::string& text) {
  using R = Result<std::string>;
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return R::failure("塀の入力は {fences, none, source} の形で入れます");
  json out = json::object();
  if (j.contains("fences")) {
    if (!j.at("fences").is_array()) return R::failure("fences は配列で入れます");
    std::size_t n = 0;
    for (const auto& f : j.at("fences")) {
      ++n;
      const std::string at = "塀 " + std::to_string(n) + "：";
      if (!f.is_object()) return R::failure(at + "各行は {points, structure, status, wall_height_mm, ...} です");
      const auto l = line(f.value("points", json()));
      if (!l) return R::failure(at + "位置は 2 点以上の [x, y]（mm）で入れます");
      const auto structure = f.value("structure", std::string());
      if (!structures().count(structure))
        return R::failure(at + "構造は reinforced_cb（補強CB造）・masonry（組積造）・fence（フェンス）・cb_fence（補強CB造＋フェンス）です");
      const auto status = f.value("status", std::string("new"));
      if (!statuses().count(status)) return R::failure(at + "状態は new（新設）・existing（既存）・remove（撤去）です");
      json row = {{"points", json::array()}, {"structure", structure}, {"status", status}};
      for (const auto& p : *l) row["points"].push_back({p[0], p[1]});
      // sizes (mm): 0 or left out = not given
      const std::vector<std::pair<const char*, double>> sizes = {
          {"wall_height_mm", 10000}, {"fence_height_mm", 10000}, {"thickness_mm", 2000},
          {"buttress_spacing_mm", 50000}, {"buttress_projection_mm", 5000}, {"bar_diameter_mm", 100},
          {"bar_spacing_mm", 5000}, {"footing_depth_mm", 5000}, {"embedment_mm", 5000},
          {"footing_width_mm", 5000}, {"buttress_height_mm", 10000}};
      for (const auto& [key, max] : sizes) {
        if (!f.contains(key) || f.at(key).is_null()) continue;
        if (!f.at(key).is_number()) return R::failure(at + key + " は数（mm）で入れます");
        const double v = f.at(key).get<double>();
        if (!std::isfinite(v) || v < 0 || v > max) return R::failure(at + key + " は 0〜" + mm(max) + " mm で入れます");
        if (v > 0) row[key] = v;
      }
      if (structure == "fence" && row.contains("wall_height_mm"))
        return R::failure(at + "フェンスだけの塀は fence_height_mm（フェンスの高さ）で入れます");
      if ((structure == "reinforced_cb" || structure == "masonry") && row.contains("fence_height_mm"))
        return R::failure(at + "上にフェンスが付く時は、構造を cb_fence（補強CB造＋フェンス）にします");
      for (const char* key : {"base_existing", "no_buttress", "edge_bars", "calculated", "on_retaining_wall"}) {
        if (!f.contains(key)) continue;
        if (!f.at(key).is_boolean()) return R::failure(at + key + " は true / false で入れます");
        if (f.at(key).get<bool>()) row[key] = true;
      }
      if (row.value("base_existing", false) && structure != "cb_fence")
        return R::failure(at + "base_existing（CB 部分が既存）は cb_fence（補強CB造＋フェンス）だけに入れます");
      if (row.value("calculated", false) && !isBlock(structure))
        return R::failure(at + "構造計算で確かめた（令第62条の8 ただし書）は補強CB造の塀だけに入れます");
      if (row.value("no_buttress", false) && (row.contains("buttress_spacing_mm") || row.contains("buttress_projection_mm") || row.contains("buttress_height_mm")))
        return R::failure(at + "控壁なしの時は、控壁の間隔・突出・高さを入れません");
      if (row.contains("footing_width_mm") && row.contains("thickness_mm") && row["footing_width_mm"].get<double>() < row["thickness_mm"].get<double>())
        return R::failure(at + "基礎の幅が壁の厚さより狭くなっています");
      if (row.contains("buttress_height_mm") && row.contains("wall_height_mm") && row["buttress_height_mm"].get<double>() > row["wall_height_mm"].get<double>())
        return R::failure(at + "控壁の高さが壁の高さより高くなっています");
      const auto anchor = f.value("bar_anchor", std::string());
      if (!anchor.empty() && anchor != "hook" && anchor != "40d")
        return R::failure(at + "鉄筋の末端は hook（かぎ掛け）・40d（縦筋を径の 40 倍以上基礎に定着）です");
      if (!anchor.empty()) row["bar_anchor"] = anchor;
      const auto block = f.value("block_class", std::string());
      if (!block.empty() && block != "A" && block != "B" && block != "C")
        return R::failure(at + "ブロックの種別は A・B・C です");
      if (!block.empty()) row["block_class"] = block;
      if (!oneLine(f, "name", 60) || !oneLine(f, "note")) return R::failure(at + "名前・注記は 1 行で入れます");
      if (!f.value("name", std::string()).empty()) row["name"] = f.at("name");
      if (!f.value("note", std::string()).empty()) row["note"] = f.at("note");
      out["fences"].push_back(row);
    }
  }
  if (j.contains("none") && !j.at("none").is_boolean()) return R::failure("none は true / false で入れます");
  if (j.value("none", false)) {
    if (out.contains("fences")) return R::failure("塀を入れた時は「塀なし」にしません");
    out["none"] = true;
  }
  if (!oneLine(j, "source")) return R::failure("確認資料は 1 行で入れます");
  if (const auto source = j.value("source", std::string()); source.find_first_not_of(" \t") != std::string::npos)
    out["source"] = source;
  return out.dump();
}

FenceCheck fenceCheck(const SiteFence& f) {
  FenceCheck c;
  const bool block = isBlock(f.structure);
  const std::string from = f.onRetainingWall ? "擁壁の天端から" : "低い側の地盤から";
  c.summary = (f.structure == "cb_fence" && f.baseExisting && f.status == "new" ? std::string("既存CB＋新設フェンス")
                                                                              : fenceStatusName(f.status)) +
              "・" + fenceStructureName(f.structure);
  if (hasWall(f.structure))
    c.summary += "　" + std::string(block ? "CB" : "壁") + "の高さ " +
                 (f.wallHeightMm > 0 ? mm(f.wallHeightMm) + " mm（" + from + "）" : std::string("未入力"));
  if (f.structure == "cb_fence" || f.structure == "fence")
    c.summary += "　フェンスの高さ " + (f.fenceHeightMm > 0 ? mm(f.fenceHeightMm) + " mm" : std::string("未入力"));
  if (f.structure == "cb_fence" && f.wallHeightMm > 0 && f.fenceHeightMm > 0)
    c.summary += "（全体 " + mm(fenceTotalHeight(f)) + " mm）";
  if (f.status == "remove") {
    c.state = "撤去";
    c.lines.push_back("撤去する塀：配置図に撤去として描きます。");
    return c;
  }
  if (f.status == "existing") {
    c.state = "既存";
    c.lines.push_back("既存の塀は令の値と照らしていません（既存の塀の扱いは確認検査機関に確かめる）。");
    return c;
  }
  if (f.structure == "fence") {
    c.state = "対象外";
    c.lines.push_back("フェンスだけの塀は、令第61条（組積造）・令第62条の8（補強コンクリートブロック造）の塀ではないので照らしていません。");
    return c;
  }
  if (f.structure == "cb_fence" && f.baseExisting) {
    c.state = "既存";
    c.lines.push_back("CB の部分は既存なので令第62条の8 と照らしていません。上のフェンスは新設です（既存の CB の扱いは確認検査機関に確かめる）。");
    return c;
  }
  if (block && f.calculated) {
    c.state = "構造計算";
    c.attention = true;
    c.lines.push_back("令第62条の8 ただし書：国土交通大臣が定める基準に従った構造計算で確かめた、として各号と照らしていません。計算書を添えます（アプリでは計算を確かめていません）。");
    return c;
  }
  std::vector<std::string> missing;
  bool over = false;
  const double h = f.wallHeightMm, t = f.thicknessMm;
  const auto row = [&](const std::string& no, const std::string& what, bool given, bool ok, const std::string& value,
                       const std::string& need) {
    if (!given) {
      missing.push_back(what);
      c.lines.push_back(no + " " + what + "：未入力（" + need + "）");
      return;
    }
    if (!ok) over = true;
    c.lines.push_back(no + " " + what + " " + value + "（" + need + "）　" + (ok ? "令の値内" : "規定外"));
  };
  if (block) {
    const std::string law = "令第62条の8";
    row("一", "高さ", h > 0, h <= kCbMaxHeight, mm(h) + " mm", mm(kCbMaxHeight) + " mm 以下");
    const double needT = h > 0 && h <= kCbThinHeight ? kCbThinThickness : kCbThickness;
    row("二", "壁の厚さ", t > 0, t >= needT, mm(t) + " mm",
        mm(needT) + " mm 以上" + (h > 0 && h <= kCbThinHeight ? "（高さ 2 m 以下）" : ""));
    row("三", "壁頂・基礎の横筋、端部・隅角部の縦筋", f.edgeBars && f.barDiameterMm > 0, f.barDiameterMm >= kCbBarDiameter,
        "径 " + mm(f.barDiameterMm) + " mm", "径 9 mm 以上");
    row("四", "壁内の鉄筋の径", f.barDiameterMm > 0, f.barDiameterMm >= kCbBarDiameter, mm(f.barDiameterMm) + " mm",
        "9 mm 以上");
    row("四", "壁内の鉄筋の間隔（縦横）", f.barSpacingMm > 0, f.barSpacingMm <= kCbBarSpacing, mm(f.barSpacingMm) + " mm",
        mm(kCbBarSpacing) + " mm 以下");
    const bool low = h > 0 && h <= kCbLowHeight;
    if (low) {
      c.lines.push_back("五 控壁：高さ 1.2 m 以下のため除く（" + law + " 柱書）");
    } else if (f.noButtress) {
      over = true;
      c.lines.push_back("五 控壁：なし（高さ 1.2 m を超える塀は 3.4 m 以下ごとに控壁が要る）　規定外");
    } else {
      row("五", "控壁の間隔", f.buttressSpacingMm > 0, f.buttressSpacingMm <= kCbButtressSpacing,
          mm(f.buttressSpacingMm) + " mm", mm(kCbButtressSpacing) + " mm 以下ごと");
      const double needP = h / 5.0;
      row("五", "控壁の突出（基礎の部分）", f.buttressProjectionMm > 0 && h > 0, f.buttressProjectionMm >= needP - 1e-6,
          mm(f.buttressProjectionMm) + " mm", "高さの 1/5 以上 = " + mm(std::ceil(needP)) + " mm 以上。控壁の鉄筋は径 9 mm 以上");
    }
    row("六", "鉄筋の末端", !f.barAnchor.empty(), true,
        f.barAnchor == "40d" ? std::string("縦筋を径の 40 倍以上基礎に定着") : std::string("かぎ状に折り曲げてかぎ掛け"),
        "かぎ掛けで定着。縦筋は径の 40 倍以上基礎に定着も可");
    if (low) {
      c.lines.push_back("七 基礎の丈・根入れ：高さ 1.2 m 以下のため除く（" + law + " 柱書）");
    } else {
      row("七", "基礎の丈", f.footingDepthMm > 0, f.footingDepthMm >= kCbFootingDepth, mm(f.footingDepthMm) + " mm",
          mm(kCbFootingDepth) + " mm 以上");
      row("七", "基礎の根入れの深さ", f.embedmentMm > 0, f.embedmentMm >= kCbEmbedment, mm(f.embedmentMm) + " mm",
          mm(kCbEmbedment) + " mm 以上");
    }
    c.lines.push_back(law + "（" + kLawRead + "）。高さは塀の足元の" + from + "測りました。");
  } else {  // masonry
    row("一", "高さ", h > 0, h <= kMasonryMaxHeight, mm(h) + " mm", mm(kMasonryMaxHeight) + " mm 以下");
    row("二", "壁の厚さ（足元）", t > 0 && h > 0, t >= h / 10.0 - 1e-6, mm(t) + " mm",
        "壁頂までの垂直距離の 1/10 以上 = " + mm(std::ceil(h / 10.0)) + " mm 以上");
    if (t > 0 && h > 0 && t >= 1.5 * (h / 10.0) - 1e-6) {
      c.lines.push_back("三 控壁：壁の厚さが二号の厚さの 1.5 倍以上のため不要");
    } else if (f.noButtress) {
      if (t > 0 && h > 0) over = true;
      c.lines.push_back("三 控壁：なし（壁の厚さが二号の 1.5 倍未満の時は 4 m 以下ごとに控壁が要る）" +
                        std::string(t > 0 && h > 0 ? "　規定外" : ""));
    } else {
      row("三", "控壁の間隔", f.buttressSpacingMm > 0, f.buttressSpacingMm <= kMasonryButtressSpacing,
          mm(f.buttressSpacingMm) + " mm", mm(kMasonryButtressSpacing) + " mm 以下ごと");
      row("三", "控壁の突出", f.buttressProjectionMm > 0 && t > 0, f.buttressProjectionMm >= 1.5 * t - 1e-6,
          mm(f.buttressProjectionMm) + " mm", "壁の厚さの 1.5 倍以上 = " + mm(std::ceil(1.5 * t)) + " mm 以上。木造の控壁は不可");
    }
    row("四", "基礎の根入れの深さ", f.embedmentMm > 0, f.embedmentMm >= kMasonryEmbedment, mm(f.embedmentMm) + " mm",
        mm(kMasonryEmbedment) + " mm 以上");
    c.lines.push_back("令第61条（" + std::string(kLawRead) + "）。高さは塀の足元の" + from + "測りました。");
  }
  if (over) c.state = "規定外";
  else if (!missing.empty()) c.state = "入力不足";
  else c.state = "令の値内";
  c.attention = c.blocking = over || !missing.empty();
  return c;
}

bool fenceAlongRetainingWall(const Document& document, const SiteFence& fence) {
  const auto drainage = siteDrainageOf(document);
  if (drainage.walls.empty()) return false;
  for (const auto& p : fence.points) {
    double best = 1e300;
    for (const auto& w : drainage.walls)
      for (std::size_t i = 0; i + 1 < w.points.size(); ++i) best = std::min(best, pointToSegment(p, w.points[i], w.points[i + 1]));
    if (best > 300.0) return false;
  }
  return true;
}

std::vector<PermitCheck> siteFenceChecks(const Document& document) {
  const std::string law = "（法第2条第1号・規則第1条の3 表二（一） 配置図）";
  const SiteFences d = siteFencesOf(document);
  if (d.empty())
    return {{"塀", "入力なし",
             "塀を新設・撤去する時や既存の塀がある時は、「塀を描く」で線と構造・高さを入れます。塀が無い時は「塀なし」に印を付けます" +
                 law + "。",
             {}, false}};
  if (d.none) return {{"塀", "なし", "塀なし（確認した）" + law, {}, false}};
  std::vector<PermitCheck> out;
  std::vector<std::string> onWall, alongWall, withFence;
  for (std::size_t i = 0; i < d.fences.size(); ++i) {
    const SiteFence& f = d.fences[i];
    const FenceCheck c = fenceCheck(f);
    std::string details = c.summary;
    for (const auto& l : c.lines) details += "\n" + l;
    if (!d.source.empty()) details += "\n確認資料 " + d.source;
    out.push_back({fenceName(f, i), c.state, details, {}, c.attention});
    if (f.status == "remove") continue;
    if (f.onRetainingWall) onWall.push_back(fenceName(f, i));
    else if (fenceAlongRetainingWall(document, f)) alongWall.push_back(fenceName(f, i));
    if (f.structure == "cb_fence" && f.status == "new" && !f.baseExisting && !f.calculated) withFence.push_back(fenceName(f, i));
  }
  const auto join = [](const std::vector<std::string>& names) {
    std::string s;
    for (const auto& n : names) s += (s.empty() ? "" : "・") + n;
    return s;
  };
  if (!onWall.empty() || !alongWall.empty()) {
    std::string details = "擁壁の上の塀：高さの取り方は確認検査機関に確かめる。";
    if (!onWall.empty())
      details += "\n" + join(onWall) + "：令第62条の8・令第61条とは擁壁の天端から測った高さで照らしました（擁壁は別の工作物として足していません）。";
    if (!alongWall.empty())
      details += "\n" + join(alongWall) + "：擁壁の線に沿っています。擁壁の上なら「擁壁の上」に印を付けます（高さを擁壁の天端から測ります）。";
    out.push_back({"擁壁の上の塀", "要確認", details, {}, true});
  }
  // Lane ruleedge1: 令第136条の2第五号 (法第61条): asked for beside 令第62条の8・第61条, whatever the fence is made of.
  {
    std::vector<std::string> high;
    bool standing = false;  // docs/406 その 46, F: the ones standing already too
    for (std::size_t i = 0; i < d.fences.size(); ++i)
      if (d.fences[i].status != "remove" && fenceTotalHeight(d.fences[i]) > 2000.0 + kLimitAgreementMm) {
        const bool old = d.fences[i].status == "existing";
        high.push_back(fenceName(d.fences[i], i) + (old ? "（既存）" : ""));
        standing = standing || old;
      }
    const auto outline = projectOutline(document);
    const auto value = [&](const char* key) { return outline.count(key) ? outline.at(key) : std::string(); };
    const std::string zone = strictFireZone(document), structure = value("structure");
    const bool open = zone.empty() || (zone == "quasi_fire" && structure.empty());
    const bool applies = zone == "fire" || (zone == "quasi_fire" && structure.find("木") != std::string::npos);
    if (!high.empty() && (open || applies))
      out.push_back({"2 m を超える塀（防火・準防火地域）", open ? "未入力" : "要確認",
                     join(high) + "：高さが 2 m を超えます。防火地域の建築物か、準防火地域の木造建築物等に附属する塀は、延焼防止上支障のない構造に"
                     "します（法第61条・令第136条の2第五号）。" +
                         (open ? "防火地域の別か構造が計画概要に未入力なので、掛かるかを決められません。" : "塀の材料がこれに当たるかは見ていません。申請先に確かめます。") +
                         (standing ? "既存の塀に今の決まりが掛かるか（建てた時期・この計画での扱い）も確かめます。" : ""),
                     {}, true});
  }
  if (!withFence.empty())
    out.push_back({"CB の上のフェンス", "要確認",
                   join(withFence) + "：令第62条の8 の高さは補強CB の部分で照らしました。上のフェンスを含めた高さで見るかは確認検査機関に確かめる。",
                   {}, true});
  return out;
}

PermitCheck siteFenceSetCheck(const Document& document) {
  const std::string item = "塀（配置図・仕様表）";
  const SiteFences d = siteFencesOf(document);
  if (d.empty()) return {item, "入力なし", "塀の入力がありません（工程 1 の「塀」）。", {}, false};
  if (d.none) return {item, "なし", "塀なし（確認した）。配置図・仕様表に塀は出ません。", {}, false};
  int added = 0, existing = 0, removed = 0, specs = 0;
  std::vector<std::string> open;
  for (std::size_t i = 0; i < d.fences.size(); ++i) {
    const SiteFence& f = d.fences[i];
    if (f.status == "new") ++added;
    else if (f.status == "existing") ++existing;
    else ++removed;
    if (f.status != "remove") ++specs;
    const FenceCheck c = fenceCheck(f);
    if (c.blocking) open.push_back(fenceName(f, i) + "（" + c.state + "）");
  }
  std::string details = "配置図：塀 " + std::to_string(d.fences.size()) + "（新設 " + std::to_string(added) + "・既存 " +
                        std::to_string(existing) + "・撤去 " + std::to_string(removed) + "）／仕様表：塀の欄 " +
                        std::to_string(specs) + "。同じ入力から描くので、位置・高さ・構造は食い違いません。\n"
                        "構造詳細図（塀の断面）は描かず、仕様表の欄で示します（熊本県 確認申請図書の作成例 0-3 と同じ形。"
                        "取扱いは確認検査機関に確かめる）。";
  if (!open.empty()) {
    std::string list;
    for (const auto& o : open) list += (list.empty() ? "" : "・") + o;
    return {item, "要確認", details + "\n工程 1 で直す塀：" + list, {}, true};
  }
  return {item, "入力済み", details, {}, false};
}

std::vector<std::vector<std::string>> fenceSpecificationRows(const Document& document) {
  std::vector<std::vector<std::string>> rows;
  const SiteFences d = siteFencesOf(document);
  for (std::size_t i = 0; i < d.fences.size(); ++i) {
    const SiteFence& f = d.fences[i];
    const FenceCheck c = fenceCheck(f);
    const std::string name = f.name.empty() ? (d.fences.size() > 1 ? " " + std::to_string(i + 1) : std::string()) : " " + f.name;
    const std::string sheet = "配置図";
    if (f.status != "new" || f.structure == "fence" || (f.structure == "cb_fence" && f.baseExisting)) {
      const std::string kind = f.status == "remove" ? "撤去" : f.status == "existing" ? "既存" :
                               f.structure == "fence" ? "フェンス" : "既存CB＋新設フェンス";
      rows.push_back({"塀" + name + "（" + kind + "）", "構造・高さ", c.summary, c.state, sheet});
      if (f.status == "new" && f.structure == "fence" && (f.footingWidthMm > 0 || f.footingDepthMm > 0 || f.embedmentMm > 0)) {  // lane detailrest3
        const auto part = [](const char* what, double v) { return what + (v > 0 ? mm(v) : std::string("未入力")); };
        rows.push_back({"塀" + name + "（" + kind + "）", "基礎", part("幅 ", f.footingWidthMm) + "・" + part("丈 ", f.footingDepthMm) + "・" + part("根入れ ", f.embedmentMm), "", ""});
      }
      continue;
    }
    const bool block = isBlock(f.structure);
    const std::string part = "塀" + name + (block ? "（令第62条の8）" : "（令第61条）");
    const double h = f.wallHeightMm;
    const bool low = h > 0 && h <= (block ? kCbLowHeight : kMasonryMaxHeight);
    std::string structure = block ? "補強コンクリートブロック造" : "組積造";
    if (f.structure == "cb_fence")
      structure += "＋フェンス" + (f.fenceHeightMm > 0 ? " H=" + mm(f.fenceHeightMm) : std::string());
    if (block && f.calculated) structure += "（令第62条の8 ただし書：構造計算で確かめた）";
    rows.push_back({part, "構造", structure, c.state, sheet});
    rows.push_back({part, "塀の高さ",
                    h > 0 ? mm(h) + "（" + (f.onRetainingWall ? "擁壁の天端から" : "低い側の地盤から") + "）" : "未入力", "", sheet});
    std::string buttress;
    if (f.noButtress) buttress = "控え壁なし";
    else if (f.buttressSpacingMm > 0 || f.buttressProjectionMm > 0 || f.buttressHeightMm > 0)
      buttress = "間隔 " + (f.buttressSpacingMm > 0 ? mm(f.buttressSpacingMm) : std::string("未入力")) + "・突出 " +
                 (f.buttressProjectionMm > 0 ? mm(f.buttressProjectionMm) : std::string("未入力")) +
                 (f.buttressHeightMm > 0 ? "・高さ " + mm(f.buttressHeightMm) : std::string());
    else buttress = "未入力";
    if (block && low) buttress += "（高さ 1.2 m 以下：第5号を除く）";
    rows.push_back({part, "控壁", buttress, "", ""});
    if (block)
      rows.push_back({part, "材料の種別",
                      f.blockClass.empty() ? "未入力" : "建築用コンクリートブロック " + f.blockClass + " 種", "", ""});
    rows.push_back({part, "壁の厚さ", f.thicknessMm > 0 ? mm(f.thicknessMm) : "未入力", "", ""});
    if (block) {
      const std::string d9 = f.barDiameterMm > 0 ? "径 " + mm(f.barDiameterMm) : std::string("径 未入力");
      rows.push_back({part, "補強筋",
                      "壁内部：縦横に " + (f.barSpacingMm > 0 ? mm(f.barSpacingMm) : std::string("未入力")) + " 間隔に " + d9 +
                          (f.edgeBars ? "／横筋：壁頂・基礎、縦筋：壁端部・隅角部 " + d9 : std::string("／壁頂・基礎・端部・隅角部：未入力")),
                      "", ""});
      rows.push_back({part, "補強筋端部",
                      f.barAnchor == "hook"  ? "端部はかぎ状に折り曲げ、交差する鉄筋にかぎ掛け"
                      : f.barAnchor == "40d" ? "縦筋は径の 40 倍以上基礎に定着、横筋はかぎ状に折り曲げて縦筋にかぎ掛け"
                                             : "未入力",
                      "", ""});
    }
    std::string footing;
    if (block) {
      footing = "丈 " + (f.footingDepthMm > 0 ? mm(f.footingDepthMm) : std::string("未入力")) + "・根入れ " +
                (f.embedmentMm > 0 ? mm(f.embedmentMm) : std::string("未入力"));
      if (low) footing += "（高さ 1.2 m 以下：第7号を除く）";
    } else {
      footing = "根入れ " + (f.embedmentMm > 0 ? mm(f.embedmentMm) : std::string("未入力"));
    }
    if (f.footingWidthMm > 0) footing += "・幅 " + mm(f.footingWidthMm);
    rows.push_back({part, "基礎", footing, "", ""});
  }
  return rows;
}

std::string fenceSpecificationNote(const Document& document) {
  if (siteFencesOf(document).fences.empty()) return {};
  return std::string("塀の欄：令第62条の8（補強コンクリートブロック造の塀）・令第61条（組積造のへい）（") + kLawRead +
         "）の値と照らした結果を「状態」に出します。高さは塀の足元の低い側の地盤から（擁壁の上は擁壁の天端から）測ります。"
         "既存・撤去の塀は照らしていません。構造詳細図（塀の断面）は描かず、この欄で示します（熊本県 確認申請図書の作成例 0-3 と同じ形）。";
}

}  // namespace sbr::doc
