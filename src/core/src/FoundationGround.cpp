#include "PlainFraming.h"  // lane plainframe1
#include "sbr/doc/FoundationDeep.h"  // lane refbuild6
#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationOutdoor.h"  // docs/lanes/porch2.md

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "FoundationSectionDraw.h"  // lane rebardraw1
#include "GroundWork.h"
#include "SillPacking.h"  // lane drawfix3
#include "sbr/doc/FoundationInsulation.h"  // lane houses2

#include "sbr/doc/ColumnCheck.h"  // docs/lanes/sheetnotes.md: the packing's kind
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/PileSheets.h"  // docs/lanes/pile2.md
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"  // lane drawreview5: gridPlace

namespace sbr::doc {

namespace {
using nlohmann::json;

std::string mm(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f mm", v);
  return b;
}
std::string number(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", v);
  return b;
}
std::string atLeast(bool ok) { return ok ? "規定内" : "規定外"; }
}  // namespace
// Lane sheetfix1 (A-12): the lowest ground touching the building (the contact perimeter's measured points), in the model's
// heights; nullopt without them or without the datum's height.
std::optional<double> lowestGroundZ(const Document& document) {
  const GroundLevelStudy study = groundLevelStudy(document);
  const auto& boundary = document.settings().siteBoundary;
  if (!study.report || !boundary || !boundary->ground || !boundary->ground->datumZ) return std::nullopt;
  return *boundary->ground->datumZ + study.lowMm;
}
namespace {

// Lane sheeteyes1: the highest one, for the 立上り's height over the ground (告示1347号 第一 第3項三号「立上り部分の高さは地上部分で」).
std::optional<double> highestGroundZ(const Document& document) {
  const GroundLevelStudy study = groundLevelStudy(document);
  const auto& boundary = document.settings().siteBoundary;
  if (!study.report || !boundary || !boundary->ground || !boundary->ground->datumZ) return std::nullopt;
  return *boundary->ground->datumZ + study.highMm;
}

// Lane drawreview5: the stems lowered under the 玄関's doors (the plan's own record): their top, width and place.
struct LoweredStem {
  double top = 0, width = 0;
  std::string place;
};
// Lane permitread2 (例題H: a door from X3.5〜X4 to X4〜X5, told by its middle as 「X4〜X5」): from the grid line before the one end
// to the one after the other.
std::string spanPlace(const Document& document, const gp_Pnt& a, const gp_Pnt& b) {
  const std::string middle = gridPlace(document, gp_Pnt((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, 0));
  const std::string to = "〜";
  std::string line, first, last;
  const double length = a.Distance(b);
  const bool forward = std::abs(b.X() - a.X()) >= std::abs(b.Y() - a.Y()) ? b.X() >= a.X() : b.Y() >= a.Y();
  for (double t = std::min(60.0, length / 2); t <= length - std::min(60.0, length / 2) + 1e-6; t += 50.0) {
    const double f = forward ? t / length : 1.0 - t / length;
    const std::string place = gridPlace(document, gp_Pnt(a.X() + (b.X() - a.X()) * f, a.Y() + (b.Y() - a.Y()) * f, 0));
    const std::size_t gap = place.rfind(' '), wave = place.find(to);
    if (gap == std::string::npos || wave == std::string::npos || wave < gap) continue;  // on a grid line
    if (first.empty()) line = place.substr(0, gap + 1), first = place.substr(gap + 1, wave - gap - 1);
    else if (place.substr(0, gap + 1) != line) return middle;
    last = place.substr(wave + to.size());
  }
  return first.empty() ? middle : line + first + to + last;
}
std::vector<LoweredStem> loweredStems(const Document& document, const json& manifest) {
  std::vector<LoweredStem> out;
  if (!manifest.is_object() || !manifest.contains("entrances") || !manifest.at("entrances").is_array()) return out;
  const double top = manifest.value("top_z", 0.0);
  const auto point = [](const json& p) { return p.is_array() && p.size() >= 2 && p[0].is_number() && p[1].is_number(); };
  for (const json& e : manifest.at("entrances")) {
    if (!e.is_object() || !e.contains("stem_top_z") || !e.at("stem_top_z").is_number() || !e.contains("from") || !e.contains("to")) continue;
    if (!point(e.at("from")) || !point(e.at("to")) || e.at("stem_top_z").get<double>() > top - 0.5) continue;
    const gp_Pnt a(e.at("from")[0].get<double>(), e.at("from")[1].get<double>(), 0), b(e.at("to")[0].get<double>(), e.at("to")[1].get<double>(), 0);
    out.push_back({e.at("stem_top_z").get<double>(), a.Distance(b), spanPlace(document, a, b)});
  }
  return out;
}
// Lane drawreview5: the 防湿コンクリート on a strip's footing, mm (generate_foundation's damp_proof_thickness); 0: none.
double dampProofOf(const json& in) {
  return in.contains("damp_proof_thickness") && in.at("damp_proof_thickness").is_number() ? std::max(0.0, in.at("damp_proof_thickness").get<double>()) : 0.0;
}

// Lane houses6b (C-4): how far over the footings' top (`base`) it lies (damp_proof_top_z); 0: on them.
double dampProofRaise(const json& in, double base) {
  return in.contains("damp_proof_top_z") && in.at("damp_proof_top_z").is_number()
             ? std::max(0.0, in.at("damp_proof_top_z").get<double>() - dampProofOf(in) - base) : 0.0;
}

// Lane pile2: the plan's piles (nullptr: none).
const PilePlan* pilesOf(const std::vector<PilePlan>& plans, const std::string& foundation) {
  for (const PilePlan& p : plans)
    if (p.foundation == foundation) return &p;
  return nullptr;
}
// Lane pile2: the rows of the plan's piles (foundation_piles' checks, lane pile1) under the plan's own rows, the 基礎の
// 種類 left out (said in the plan's own row).
void addPileRows(const PilePlan& plan, const std::string& part, std::vector<FoundationRow>& rows) {
  const json entry = json::parse(plan.json, nullptr, false);
  if (!entry.is_object()) return;
  for (const auto& c : entry.value("checks", json::array())) {
    const std::string item = c.value("item", std::string());
    if (item == "基礎の種類") continue;
    std::string value = c.value("value", std::string()), basis = c.value("basis", std::string());
    const std::string state = c.value("state", std::string());
    // Short on the sheet (a long cell widened the table onto pages side by side): the spec's values are the 杭の仕様表's,
    // the laws by their short names (the notes give them in full).
    if (item == "杭の仕様") value = state == "入力済み" ? "杭の仕様表による" : "未入力の項目あり（杭の仕様表）";
    for (const auto& [from, to] : {std::pair<std::string, std::string>{"平成12年建設省告示第1347号", "告示1347号"},
                                   {"平成13年国土交通省告示第1113号", "告示1113号"},
                                   {"建築基準法施行令", "令"},
                                   {"建築基準法施行規則", "規則"},
                                   {"建築基準法 ", "法"}})
      for (std::size_t at; (at = basis.find(from)) != std::string::npos;) basis.replace(at, from.size(), to);
    // 「−」 (U+2212) is not in Shift_JIS (DXF / JWW wrote 「?」): the full-width 「－」.
    for (std::size_t at; (at = value.find("−")) != std::string::npos;) value.replace(at, 3, "－");
    rows.push_back({part + "（基礎ぐい）", item, value, basis, state});
  }
}
}  // namespace

// ---- Lane ground1 (docs/lanes/ground1.md): the SWS report table, qa, the layers that sank, the improvement. ----
namespace {
using nlohmann::json;
std::string trimmed(std::string s) {
  const auto isSpace = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
  while (!s.empty() && isSpace(static_cast<unsigned char>(s.back()))) s.pop_back();
  std::size_t a = 0;
  while (a < s.size() && isSpace(static_cast<unsigned char>(s[a]))) ++a;
  s = s.substr(a);
  if (s.size() >= 3 && s.compare(0, 3, "\xE3\x80\x80") == 0) s = trimmed(s.substr(3));  // a full-width space
  return s;
}
std::vector<std::string> tokensOf(const std::string& line) {
  std::vector<std::string> out;
  const char sep = line.find('\t') != std::string::npos ? '\t' : line.find(',') != std::string::npos ? ',' : ' ';
  std::string cur;
  const auto flush = [&] {
    if (sep != ' ' || !trimmed(cur).empty()) out.push_back(trimmed(cur));
    cur.clear();
  };
  for (char c : line) {
    if (c == sep) flush();
    else cur += c;
  }
  flush();
  return out;
}
bool numberOf(const std::string& token, double& v) {
  const std::string t = trimmed(token);
  if (t.empty()) return false;
  char* end = nullptr;
  v = std::strtod(t.c_str(), &end);
  return end && *end == 0 && std::isfinite(v);
}
bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }
std::string lowerAscii(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}
constexpr const char* kImprovementTypes[][2] = {{"surface", "表層改良"}, {"column", "柱状改良"}, {"small_steel_pile", "小口径鋼管杭"}, {"replacement", "置換"}};
}  // namespace

namespace {
std::optional<json> parseSwsRows(const std::string& text, std::string& error) {
  std::vector<std::string> lines;
  {
    std::string cur;
    for (char c : text) {
      if (c == '\n') {
        lines.push_back(cur);
        cur.clear();
      } else cur += c;
    }
    lines.push_back(cur);
  }
  int depthCol = 0, wswCol = 1, turnCol = 2, nswCol = -1, sinkCol = -1;
  enum { Unknown, Metre, Millimetre } depthUnit = Unknown;
  bool wswInNewton = false, headerSeen = false;
  std::vector<json> rows;
  std::vector<double> rawDepth;
  for (std::size_t n = 0; n < lines.size(); ++n) {
    if (trimmed(lines[n]).empty()) continue;
    const auto tokens = tokensOf(lines[n]);
    double first = 0;
    if (!headerSeen && rows.empty() && !tokens.empty() && !numberOf(tokens[0], first)) {  // the header
      headerSeen = true;
      depthCol = -1, wswCol = -1, turnCol = -1;
      for (std::size_t k = 0; k < tokens.size(); ++k) {
        const std::string t = lowerAscii(tokens[k]);
        const int col = static_cast<int>(k);
        if (has(t, "深") || has(t, "depth")) {
          depthCol = col;
          depthUnit = has(t, "mm") ? Millimetre : (has(t, "m)") || has(t, "(m") || has(t, "_m") || has(t, "ｍ") || t.back() == 'm') ? Metre : Unknown;
        } else if (has(t, "wsw") || has(t, "荷重")) {
          wswCol = col;
          wswInNewton = !has(t, "kn") && (has(t, "(n)") || has(t, "_n") || has(t, "[n]"));
        } else if (has(t, "nsw")) nswCol = col;
        else if (has(t, "半回転") || has(t, "na") || has(t, "half")) turnCol = col;
        else if (has(t, "自沈") || has(t, "備考") || has(t, "sink")) sinkCol = col;
      }
      if (depthCol < 0) {
        error = std::to_string(n + 1) + " 行目：見出しに深さの列がありません（深さ(m) など）";
        return std::nullopt;
      }
      continue;
    }
    json row = json::object();
    const auto at = [&](int col) -> const std::string* { return col >= 0 && col < static_cast<int>(tokens.size()) ? &tokens[static_cast<std::size_t>(col)] : nullptr; };
    double v = 0;
    const std::string* d = at(depthCol);
    if (!d || !numberOf(*d, v)) {
      error = std::to_string(n + 1) + " 行目：深さの数を読めません（" + trimmed(lines[n]) + "）";
      return std::nullopt;
    }
    rawDepth.push_back(v);
    row["depth_mm"] = v;  // unit settled below
    if (const std::string* w = at(wswCol); w && !trimmed(*w).empty()) {
      if (!numberOf(*w, v)) {
        error = std::to_string(n + 1) + " 行目：Wsw の数を読めません（" + trimmed(lines[n]) + "）";
        return std::nullopt;
      }
      row["wsw_kn"] = wswInNewton ? v / 1000 : v;
    }
    for (const auto& [col, key] : {std::pair<int, const char*>{nswCol, "nsw"}, {turnCol, "half_turns"}})
      if (const std::string* t = at(col); t && !trimmed(*t).empty()) {
        if (!numberOf(*t, v) || v < 0) {
          error = std::to_string(n + 1) + " 行目：半回転数の数を読めません（" + trimmed(lines[n]) + "）";
          return std::nullopt;
        }
        row[key] = v;
      }
    bool sinks = false;
    if (const std::string* s = at(sinkCol)) sinks = has(*s, "自沈") || *s == "○" || lowerAscii(*s) == "true" || lowerAscii(*s) == "yes" || *s == "1";
    row["sinks"] = sinks;
    if (!row.contains("nsw") && !row.contains("half_turns") && !sinks) {
      error = std::to_string(n + 1) + " 行目：半回転数（Nsw か Na）の列が要ります（" + trimmed(lines[n]) + "）";
      return std::nullopt;
    }
    rows.push_back(row);
  }
  if (rows.empty()) {
    error = "SWS の表の行がありません";
    return std::nullopt;
  }
  bool metres = depthUnit == Metre;
  if (depthUnit == Unknown) {
    metres = true;
    for (double d : rawDepth) metres = metres && d <= 30;
  }
  json out = json::array();
  for (auto& r : rows) {
    if (metres) r["depth_mm"] = r["depth_mm"].get<double>() * 1000;
    out.push_back(r);
  }
  std::sort(out.begin(), out.end(), [](const json& a, const json& b) { return a["depth_mm"].get<double>() < b["depth_mm"].get<double>(); });
  for (std::size_t k = 1; k < out.size(); ++k)
    if (out[k]["depth_mm"].get<double>() - out[k - 1]["depth_mm"].get<double>() < 1e-6) {
      error = "同じ深さの行が 2 つあります（" + number(out[k]["depth_mm"].get<double>()) + " mm）";
      return std::nullopt;
    }
  return out;
}
}  // namespace
std::optional<std::string> parseSwsText(const std::string& text, std::string& error) {
  const auto rows = parseSwsRows(text, error);
  if (!rows) return std::nullopt;
  return rows->dump();
}
namespace {
std::string normalizeSwsJson(const json& in, std::string& error) {
  if (in.is_null() || (in.is_object() && in.empty())) return {};
  if (!in.is_object()) {
    error = "sws は {text か rows, base_depth_mm, step_cm} の object です";
    return {};
  }
  json rows = json::array();
  if (in.contains("text") && in.at("text").is_string()) {
    const auto parsed = parseSwsRows(in.at("text").get<std::string>(), error);
    if (!parsed) return {};
    rows = *parsed;
  } else if (in.contains("rows") && in.at("rows").is_array()) {
    for (const auto& r : in.at("rows")) {
      if (!r.is_object() || !r.contains("depth_mm") || !r.at("depth_mm").is_number() || (!r.contains("nsw") && !r.contains("half_turns") && !r.value("sinks", false))) {
        error = "sws.rows の行は {depth_mm, nsw か half_turns (か sinks), wsw_kn} です";
        return {};
      }
      json row = {{"depth_mm", r.at("depth_mm")}, {"sinks", r.value("sinks", false)}};
      for (const char* k : {"wsw_kn", "nsw", "half_turns"})
        if (r.contains(k) && r.at(k).is_number() && r.at(k).get<double>() >= 0) row[k] = r.at(k);
      rows.push_back(row);
    }
    // As the pasted table: from the top, and no depth twice (its layer would be counted twice).
    std::sort(rows.begin(), rows.end(), [](const json& a, const json& b) { return a["depth_mm"].get<double>() < b["depth_mm"].get<double>(); });
    for (std::size_t k = 1; k < rows.size(); ++k)
      if (rows[k]["depth_mm"].get<double>() - rows[k - 1]["depth_mm"].get<double>() < 1e-6) {
        error = "sws.rows に同じ深さの行が 2 つあります（" + number(rows[k]["depth_mm"].get<double>()) + " mm）";
        return {};
      }
  } else {
    error = "sws に text（報告書の表）か rows が要ります";
    return {};
  }
  if (rows.size() > 400) {
    error = "SWS の行は 400 行までです";
    return {};
  }
  json out = {{"rows", rows}};
  if (in.contains("base_depth_mm") && !in.at("base_depth_mm").is_null()) {
    if (!in.at("base_depth_mm").is_number() || in.at("base_depth_mm").get<double>() < 0 || in.at("base_depth_mm").get<double>() > 20000) {
      error = "base_depth_mm は基礎の底の GL からの深さ（0〜20000 mm）です";
      return {};
    }
    if (const double d = in.at("base_depth_mm").get<double>(); d > 0 && d < 10) {
      error = "base_depth_mm は mm です（" + number(d) + " は m の値のようです）";
      return {};
    }
    out["base_depth_mm"] = in.at("base_depth_mm");
  }
  double step = 25;
  if (in.contains("step_cm") && !in.at("step_cm").is_null()) {
    if (!in.at("step_cm").is_number() || in.at("step_cm").get<double>() < 5 || in.at("step_cm").get<double>() > 100) {
      error = "step_cm は 1 回の読みが受け持つ長さ（5〜100 cm、既定 25）です";
      return {};
    }
    step = in.at("step_cm").get<double>();
  }
  out["step_cm"] = step;
  return out.dump();
}
std::string normalizeImprovementDetailJson(const json& in, std::string& error) {
  if (in.is_null() || (in.is_object() && in.empty())) return {};
  if (!in.is_object()) {
    error = "improvement_detail は {type, diameter_mm, length_mm, …, design} の object です";
    return {};
  }
  const std::string type = in.value("type", std::string());
  bool known = false;
  for (const auto& t : kImprovementTypes) known = known || type == t[0];
  if (!known) {
    error = "改良の種類は surface（表層改良）・column（柱状改良）・small_steel_pile（小口径鋼管杭）・replacement（置換）のどれかです";
    return {};
  }
  json out = {{"type", type}};
  for (const char* k : {"diameter_mm", "length_mm", "thickness_mm", "depth_mm", "spacing_mm", "count"})
    if (in.contains(k) && !in.at(k).is_null()) {
      if (!in.at(k).is_number() || in.at(k).get<double>() <= 0 || in.at(k).get<double>() > 100000) {
        error = std::string(k) + " は 0 より大きい数です";
        return {};
      }
      out[k] = in.at(k);
    }
  if (in.contains("design") && in.at("design").is_string() && !in.at("design").get<std::string>().empty()) {
    const std::string d = in.at("design").get<std::string>();
    if (d.size() > 300 || d.find('\n') != std::string::npos) {
      error = "改良設計書の名前は 1 行、100 字までです";
      return {};
    }
    out["design"] = d;
  }
  return out.dump();
}
struct SwsStudyJ {
  std::string status = "none";
  std::optional<double> nswMean, qa;
  std::string formula, text;
  json rowsUsed = json::array(), sinkLayers = json::array();
  std::string settlementStatus = "none", settlementText;
  std::size_t sinkApplies = 0;
  std::string below;  // lane wood2: what the table does not reach of the 5 m
};
// Lane wood2 (docs/lanes/wood2.md): 告示1113号 第2 as read on 2026-12-22 in 国土交通省 関東地方整備局's two copies of its text (最終改正 平成19年告示
// 第1232号), with 令和6年告示第1005号 第八条 (スウェーデン式サウンディング → スクリューウエイト貫入試験).
constexpr const char* kSwsNotice =
    "平成13年国土交通省告示第1113号 第2（本文：国土交通省 関東地方整備局の資料 https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf 28〜30頁・"
    "https://www.ktr.mlit.go.jp/ktr_content/content/000707901.pdf 9〜10頁、試験の名前は令和6年告示第1005号 第八条で改正 "
    "https://www.mlit.go.jp/jutakukentiku/build/content/001754982.pdf 19頁。2026-12-22 確認）";
SwsStudyJ swsStudyCore(const FoundationGround& g) {
  SwsStudyJ s;
  const json j = json::parse(g.sws.empty() ? "{}" : g.sws, nullptr, false);
  if (!j.is_object() || !j.contains("rows")) return s;
  s.status = "undecided";
  json rows = j.at("rows");
  std::sort(rows.begin(), rows.end(), [](const json& a, const json& b) { return a.at("depth_mm").get<double>() < b.at("depth_mm").get<double>(); });
  const double step = j.value("step_cm", 25.0) * 10;  // mm one reading stands for
  // The top of a reading's layer: a step up, or the reading above where that is nearer (a layer that sank, or the rod stopping, is read
  // before the step is full): no depth is counted twice.
  const auto topOf = [&](std::size_t k) {
    const double d = rows[k].at("depth_mm").get<double>();
    return k > 0 ? std::max(d - step, rows[k - 1].at("depth_mm").get<double>()) : d - step;
  };
  s.formula = "qa ＝ 30 ＋ 0.6 × Nsw（kN/m²）。Nsw：基礎の底から下方 2 m 以内の 1 m あたり半回転数の平均（150 を超える読みは 150）";
  // the layers that sank (flagged, or no half turn at all: with no load written it is 自沈した荷重が読めない, not passed over)
  for (const auto& r : rows) {
    const bool noTurn = (r.contains("nsw") && r.at("nsw").get<double>() == 0) || (r.contains("half_turns") && r.at("half_turns").get<double>() == 0);
    if (r.value("sinks", false) || noTurn)
      s.sinkLayers.push_back({{"depth_mm", r.at("depth_mm")}, {"wsw_kn", r.contains("wsw_kn") ? r.at("wsw_kn") : json()}});
  }
  // ただし書: 基礎の底部から下方 2 m 以内に荷重 1 kN 以下で自沈する層、2 m を超え 5 m 以内に 500 N 以下で自沈する層. A layer whose load, or the base's
  // depth, is not known is not passed over.
  for (auto& l : s.sinkLayers) {
    const double d = l.at("depth_mm").get<double>();
    bool applies = true;
    std::string why;
    if (!j.contains("base_depth_mm")) why = "基礎の底の深さが未入力";
    else {
      const double base = j.at("base_depth_mm").get<double>();
      const bool shallow = d > base + 1e-6 && d - step < base + 2000 - 1e-6, deep = d > base + 2000 + 1e-6 && d - step < base + 5000 - 1e-6;
      const bool load = l.at("wsw_kn").is_number();
      const double w = load ? l.at("wsw_kn").get<double>() : 0;
      if (!shallow && !deep) applies = false, why = d <= base + 1e-6 ? "基礎の底より上" : "基礎の底から 5 m を超える";
      else if (!load) why = "自沈した荷重が読めない";
      else if (w > 1.0 + 1e-9) why = "自沈した荷重が 1 kN を超える。この試験の荷重は 1 kN までなので、単位（N と kN）を確かめる";
      else if (shallow) why = "基礎の底から 2 m 以内で 1 kN 以下";
      else if (deep && w <= 0.5 + 1e-9) why = "基礎の底から 2 m を超え 5 m 以内で 500 N 以下";
      else applies = false, why = "2 m を超え 5 m 以内で 500 N を超える";
    }
    l["applies"] = applies;
    l["why"] = why;
    s.sinkApplies += applies;
  }
  if (j.contains("base_depth_mm") && !rows.empty()) {
    double end = 0;
    for (const auto& r : rows) end = std::max(end, r.at("depth_mm").get<double>());
    const double need = j.at("base_depth_mm").get<double>() + 5000;
    if (end < need - 1e-6) s.below = "表は GL−" + number(end / 1000) + " m までで、基礎の底から 5 m（GL−" + number(need / 1000) + " m）までの自沈は読めません（貫入が止まった深さかを報告書で確かめます）";
    else {
      const double base = need - 5000;
      double read = 0;
      for (std::size_t k = 0; k < rows.size(); ++k) read += std::max(0.0, std::min(rows[k].at("depth_mm").get<double>(), need) - std::max(topOf(k), base));
      if (read < 5000 - 1e-6) s.below = "基礎の底から 5 m（GL−" + number(need / 1000) + " m）までに、表に読みの無い所が " + number((5000 - read) / 1000) + " m 分あり、そこの自沈は分かりません";
    }
  }
  if (s.sinkApplies > 0) {
    const json review = json::parse(g.settlementReview.empty() ? "{}" : g.settlementReview, nullptr, false);
    const bool recorded = review.is_object() && !review.value("text", std::string()).empty() && !review.value("source", std::string()).empty();
    s.settlementStatus = recorded ? "recorded" : "needed";
    if (recorded) s.settlementText = review.value("text", std::string()) + "（" + review.value("source", std::string()) + "）";
  }
  if (!j.contains("base_depth_mm")) {
    s.text = "基礎の底の深さ（GL から、mm）が入っていません（sws.base_depth_mm）。qa の範囲「基礎の底から下方 2 m」が決まりません";
    return s;
  }
  const double base = j.at("base_depth_mm").get<double>(), top = base, bottom = base + 2000;
  double covered = 0, sum = 0, tableEnd = 0;
  for (std::size_t k = 0; k < rows.size(); ++k) {
    const json& r = rows[k];
    const double d = r.at("depth_mm").get<double>();
    tableEnd = std::max(tableEnd, d);
    double nsw = 0;
    if (r.contains("nsw")) nsw = r.at("nsw").get<double>();
    else if (r.contains("half_turns")) nsw = r.at("half_turns").get<double>() * 1000.0 / step;
    else if (!r.value("sinks", false)) continue;  // (a layer that only sank turned 0 times)
    const double overlap = std::max(0.0, std::min(d, bottom) - std::max(topOf(k), top));
    if (overlap <= 0) continue;
    const double counted = std::min(nsw, 150.0);
    covered += overlap;
    sum += counted * overlap;
    s.rowsUsed.push_back({{"depth_mm", d}, {"nsw", nsw}, {"counted_nsw", counted}, {"overlap_mm", overlap}});
  }
  if (covered < 2000 - 1e-6) {
    s.text = "基礎の底（GL−" + number(base / 1000) + " m）から下方 2 m（GL−" + number(base / 1000) + "〜" + number(bottom / 1000) + " m）の読みが足りません（読みがあるのは " +
             number(covered / 1000) + " m 分、表は GL−" + number(tableEnd / 1000) + " m まで）";
    s.rowsUsed = json::array();
    return s;
  }
  s.nswMean = sum / covered;
  s.qa = 30 + 0.6 * *s.nswMean;
  s.status = "ok";
  s.text = "qa ＝ 30 ＋ 0.6 × " + number(std::round(*s.nswMean * 100) / 100) + " ＝ " + number(std::round(*s.qa * 100) / 100) + " kN/m²（GL−" +
           number(base / 1000) + "〜" + number(bottom / 1000) + " m の " + std::to_string(s.rowsUsed.size()) + " 行）";
  return s;
}

}  // namespace
std::string normalizeSws(const std::string& inputJson, std::string& error) {
  return normalizeSwsJson(json::parse(inputJson, nullptr, false), error);
}
std::string normalizeImprovementDetail(const std::string& inputJson, std::string& error) {
  return normalizeImprovementDetailJson(json::parse(inputJson, nullptr, false), error);
}
SwsStudy swsStudyOf(const FoundationGround& g) {
  const SwsStudyJ c = swsStudyCore(g);
  SwsStudy s;
  s.status = c.status, s.nswMean = c.nswMean, s.qa = c.qa, s.formula = c.formula, s.text = c.text;
  s.rowsUsed = c.rowsUsed.dump(), s.sinkLayers = c.sinkLayers.dump();
  s.rowsUsedCount = c.rowsUsed.size(), s.sinkCount = c.sinkLayers.size(), s.sinkApplies = c.sinkApplies;
  s.settlementStatus = c.settlementStatus, s.settlementText = c.settlementText;
  return s;
}
std::string swsStudyJson(const FoundationGround& g) {
  const SwsStudyJ s = swsStudyCore(g);
  json out = {{"status", s.status}, {"formula", s.formula}, {"text", s.text}, {"rows_used", s.rowsUsed}, {"sink_layers", s.sinkLayers},
              {"settlement", {{"status", s.settlementStatus}, {"text", s.settlementText}}},
              {"qa_kn_m2", s.qa ? json(*s.qa) : json()}, {"nsw_mean", s.nswMean ? json(*s.nswMean) : json()},
              {"below", s.below.empty() ? json() : json(s.below)},
              {"basis", std::string(kSwsNotice) + "。(3)項の式 qa＝30＋0.6Nsw。ただし書：基礎の底部から下方 2 m 以内に 1 kN 以下で自沈する層、又は 2 m を超え 5 m 以内に "
                        "500 N 以下で自沈する層がある時は、建築物の自重による沈下その他の地盤の変形等を考慮し、有害な損傷・変形・沈下が生じないことを確かめる"}};
  const json j = json::parse(g.sws.empty() ? "{}" : g.sws, nullptr, false);
  if (j.is_object()) {
    if (j.contains("base_depth_mm")) out["base_depth_mm"] = j.at("base_depth_mm");
    out["step_cm"] = j.value("step_cm", 25.0);
  }
  return out.dump();
}

std::string improvementDetailText(const std::string& detail) {
  const json j = json::parse(detail.empty() ? "{}" : detail, nullptr, false);
  if (!j.is_object() || !j.contains("type")) return {};
  std::string name = j.value("type", std::string());
  for (const auto& t : kImprovementTypes)
    if (name == t[0]) name = t[1];
  std::string dims;
  for (const auto& [key, label] : {std::pair<const char*, const char*>{"diameter_mm", "径"}, {"length_mm", "長さ"}, {"thickness_mm", "厚さ"},
                                    {"depth_mm", "深さ"}, {"spacing_mm", "間隔"}, {"count", "本数"}})
    if (j.contains(key)) dims += std::string(dims.empty() ? "" : "・") + label + " " + number(j.at(key).get<double>()) + (std::string(key) == "count" ? "" : " mm");
  std::string out = name + "（" + (dims.empty() ? std::string("寸法 未入力") : dims) + "）";
  if (j.contains("design")) out += "、改良設計書：" + j.at("design").get<std::string>() + "（設計の中身は判定していません）";
  return out;
}

FoundationGround foundationGroundOf(const Document& document) {
  FoundationGround g;
  const json j = json::parse(document.settings().foundationGround, nullptr, false);
  if (!j.is_object()) return g;
  g.surveyMethod = j.value("survey_method", std::string());
  g.surveyDate = j.value("survey_date", std::string());
  g.soil = j.value("soil", std::string());
  if (j.contains("allowable_kn_m2") && j.at("allowable_kn_m2").is_number()) g.allowableKNm2 = j.at("allowable_kn_m2").get<double>();
  g.basis = j.value("basis", std::string());
  g.improvement = j.value("improvement", std::string());
  if (j.contains("frost_depth_mm") && j.at("frost_depth_mm").is_number()) g.frostDepthMm = j.at("frost_depth_mm").get<double>();
  g.source = j.value("source", std::string());
  if (j.contains("sws") && j.at("sws").is_object()) g.sws = j.at("sws").dump();  // lane ground1
  if (j.contains("improvement_detail") && j.at("improvement_detail").is_object()) g.improvementDetail = j.at("improvement_detail").dump();
  if (j.contains("settlement_review") && j.at("settlement_review").is_object()) g.settlementReview = j.at("settlement_review").dump();
  return g;
}

FoundationGroundStudy foundationGroundStudy(const Document& document) {
  FoundationGroundStudy study;
  study.ground = foundationGroundOf(document);
  // Lane ground1・wood2: qa from a SWS table, by 告示1113号 第2 (3) 式 (its own text read: docs/lanes/wood2.md). It stands in only
  // where the person gave none and the ground is not improved, and says where it is from; it is never written into the input.
  const SwsStudyJ sws = swsStudyCore(study.ground);
  std::optional<double> givenQa = study.ground.allowableKNm2;
  const bool improved = !study.ground.improvementDetail.empty() || (!study.ground.improvement.empty() && study.ground.improvement != "なし");
  if (!givenQa && sws.status == "ok" && !improved) {
    study.ground.allowableKNm2 = std::round(*sws.qa * 100) / 100;
    study.ground.basis = "SWS の表から計算：告示1113号 第2(3)項の式" + (study.ground.basis.empty() ? std::string() : "。" + study.ground.basis);
  }
  const FoundationGround& g = study.ground;
  auto& rows = study.rows;
  const auto given = [](const std::string& s) { return s.empty() ? std::string("未入力") : s; };
  rows.push_back({"地盤", "調査の方法", given(g.surveyMethod), "", g.surveyMethod.empty() ? "未入力" : ""});
  rows.push_back({"地盤", "調査日", given(g.surveyDate), "", g.surveyDate.empty() ? "未入力" : ""});
  rows.push_back({"地盤", "土質・地盤の種類", given(g.soil), "", g.soil.empty() ? "未入力" : ""});
  rows.push_back({"地盤", "長期許容応力度",
                  g.allowableKNm2 ? number(*g.allowableKNm2) + " kN/m²" + (g.basis.empty() ? "" : "（" + g.basis + "）")
                                  : std::string("未入力"),
                  "", g.allowableKNm2 ? "" : "未入力"});
  {
    // Lane ground1: the improvement by its type and size (or 寸法 未入力), its design recorded by name, never judged.
    const std::string detail = improvementDetailText(g.improvementDetail);
    std::string value = detail.empty() ? given(g.improvement) : detail + (g.improvement.empty() ? std::string() : "／" + g.improvement);
    rows.push_back({"地盤", "地盤改良", value, detail.empty() ? "" : "改良の設計は名前だけ記録し、判定しません",
                    g.improvement.empty() && detail.empty() ? "未入力" : ""});
  }
  if (sws.status != "none") {
    // Lane ground1・wood2: qa from the table by 平13国交告1113号 第2 (3) 式; the layers that sank by its ただし書.
    std::string result = sws.status == "ok" ? "計算値" : "未判定";
    std::string value = sws.text;
    if (sws.status == "ok" && givenQa && std::abs(*givenQa - *sws.qa) > 0.05) {
      result = "要確認";
      value += "。入力の長期許容応力度 " + number(*givenQa) + " kN/m² と違います";
    }
    if (improved) value += "（改良した地盤では、改良後の値を設計書から入れます）";
    else if (sws.status == "ok" && !givenQa) value += "。入力が無いので長期許容応力度に使っています";
    rows.push_back({"地盤", "SWS 試験からの qa", value, "告示1113号 第2(3)項：qa＝30＋0.6Nsw", result});
    if (!sws.sinkLayers.empty()) {
      std::string list;
      for (const auto& l : sws.sinkLayers)
        list += std::string(list.empty() ? "" : "、") + "GL−" + number(l.at("depth_mm").get<double>() / 1000) + " m" +
                (l.at("wsw_kn").is_number() ? "（" + number(l.at("wsw_kn").get<double>()) + " kN。" : std::string("（")) + l.at("why").get<std::string>() + "）";
      rows.push_back({"地盤", "自沈層", list, "告示1113号 第2 ただし書：底から 2 m 以内 1 kN 以下、2 m 超 5 m 以内 500 N 以下",
                      sws.sinkApplies > 0 ? "要確認" : "該当なし"});
      if (sws.sinkApplies > 0) rows.push_back({"地盤", "沈下の検討", sws.settlementStatus == "recorded" ? "記録：" + sws.settlementText : std::string("記録なし（沈下その他の地盤の変形を考慮した検討を、人が記録します）"),
                      "内容は判定しません", sws.settlementStatus == "recorded" ? "記録済み" : "未判定"});
    }
    if (!sws.below.empty()) rows.push_back({"地盤", "自沈層（表の下）", sws.below, "告示1113号 第2 ただし書：底から 5 m 以内", "要確認"});
  }
  rows.push_back({"地盤", "凍結深度", g.frostDepthMm ? mm(*g.frostDepthMm) : std::string("未入力"), "",
                  g.frostDepthMm ? "" : "未入力"});
  rows.push_back({"地盤", "調査の資料", given(g.source), "", g.source.empty() ? "未入力" : ""});

  // The ground line (GL): the study's, else the level named GL (not the average ground).
  std::optional<double> gl = groundLevelStudy(document).glZ;
  if (!gl)
    for (const FloorLevel& l : document.settings().levels)
      if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) gl = l.elevation;
  // Storeys (for the strip footing's width) and whether the building is timber.
  std::set<long long> storeyHeights;
  {
    std::vector<FloorLevel> levels = buildingStoreys(document);  // lane lawaudit1: one per storey, not RFL nor a loft's floor
    if (levels.empty()) levels = document.settings().levels;
    for (const FloorLevel& l : levels) storeyHeights.insert(std::llround(l.elevation));
  }
  bool timber = false;
  for (const Object& o : document.objects()) {
    const auto c = o.attributes.find("material_class");
    timber |= c != o.attributes.end() && c->second == "timber";
  }

  const std::vector<PilePlan> piled = pilePlans(document);  // lane pile2
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs")) continue;
    const json& in = manifest.at("inputs");
    const std::string type = in.value("type", std::string("strip"));
    const std::string part = root.name.empty() ? std::string("基礎") : root.name;
    const PilePlan* piles = pilesOf(piled, root.id);
    // Lane pile2: a plan with piles is 基礎ぐいを用いた構造 (告示1347号 第1第1項: it may be chosen at any 長期許容応力度;
    // 20 kN/m² 未満 it is the one); the piles' own rows (第1第2項, 令第38条, 規則 表二) follow the plan's rows.
    const std::string withPiles =
        piles ? "＋基礎ぐい（鋼管杭 " + std::to_string(piles->piles.size()) + " 本）" : std::string();
    if (type == "pads") {
      // Lane found2: 接地圧 of an 独立基礎 (審査マニュアル 第5章 Q2-3: 建物本体の基礎から独立した基礎は接地圧の検討等が要る。計算は
      // 小規模建築物基礎設計指針 6.7節 を参考にできる、とだけあって式は無い). Here: (柱の長期軸力 + 基礎の自重) / 底面積 against the
      // ground's 長期許容応力度 qa — a plain statics comparison (the 指針 not read), with the axial force the designer's own.
      {
        const auto f1 = [](double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return std::string(b); };
        const double w = in.value("width", 300.0), dp = in.value("depth", 300.0), h = in.value("height", 150.0), gamma = in.value("pad_unit_weight", 24.0);
        const std::string rule =
            "審査マニュアル 第5章 Q2-3：建物本体から独立した基礎は接地圧の検討等が必要（計算は小規模建築物基礎設計指針 6.7節を参考にできる。式は書かれていない）。"
            "ここは（柱の長期軸力＋基礎の自重 γ " + f1(gamma) + " kN/m³）÷ 底面積 ≦ 地盤の長期許容応力度 qa の力学の参考比べ（指針は未読）";
        std::string value, result;
        if (!g.allowableKNm2) {
          value = "地盤の長期許容応力度 qa が未入力です（地盤の入力 set_foundation_ground）";
          result = "未入力";
        } else if (!in.contains("pad_axial_kn")) {
          value = "柱の長期軸力が未入力です（generate_foundation の inputs.pad_axial_kn と pad_axial_source に、設計者の軸力と出どころを入れます）";
          result = "未入力";
        } else {
          const double n = in.value("pad_axial_kn", 0.0), area = w * dp / 1e6, own = gamma * h / 1000, q = n / area + own, qa = *g.allowableKNm2;
          value = "接地圧 " + f1(q) + " kN/m²（軸力 " + f1(n) + " kN ÷ 底面積 " + f1(area) + " m² ＋ 自重 " + f1(own) +
                  " kN/m²）、qa " + f1(qa) + " kN/m²。軸力の出どころ：" + in.value("pad_axial_source", std::string());
          if (q <= qa + 1e-9) result = "参考（qa 以下）";
          else {
            const double room = qa - own;
            result = "参考（qa 超）";
            value += room > 0 ? "。直し方：底面積を " + f1(n / room) + " m² 以上（正方形なら一辺 " + f1(std::sqrt(n / room) * 1000) + " mm 以上）にします"
                              : "。直し方：qa が自重だけで尽きています。地盤を改良する・基礎ぐいにします";
          }
        }
        rows.push_back({part, "接地圧（独立基礎）", value, rule, result});
      }
      if (!piles) {
        rows.push_back({part, "種類", "束石・独立基礎（床束の下）", "", "対象外"});
        continue;
      }
      study.hasFoundation = true;
      rows.push_back({part, "種類", "束石・独立基礎" + withPiles, "第1：基礎ぐいはどの区分でも可", g.allowableKNm2 ? "規定内" : "未入力"});
      addPileRows(*piles, part, rows);
      continue;
    }
    study.hasFoundation = true;
    const bool mat = type == "mat";
    double bottom = 1e300, inner = 1e300;  // lane codereview4: inner: the ground beams' under the inside, not the edge's 根入れ
    if (manifest.contains("parts") && manifest.at("parts").is_object())
      for (const auto& [id, stamp] : manifest.at("parts").items()) {
        (void)stamp;
        const Object* p = document.find(id);
        if (!p) continue;
        // Lane pile2: the concrete's bottom: the piles (steel, below it) are not the foundation's 底 (根入れ 4,300 mm).
        if (const auto kind = p->attributes.find("kind"); kind != p->attributes.end() && kind->second == "foundation_pile") continue;
        // Lane refbuild6: nor a place dug down (its own row): the usual depth is not read deeper by it.
        if (isDeepPart(*p)) continue;
        // Lane porch2: nor the porches' footings and terraces (their own rows).
        if (const auto kind = p->attributes.find("kind");
            kind != p->attributes.end() && (kind->second == "foundation_post_footing" || kind->second == "foundation_terrace"))
          continue;
        const Bnd_Box b = document.worldBounds(*p);
        if (b.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        const auto role = p->attributes.find("kind");
        (role != p->attributes.end() && role->second == "foundation_ground_beam" ? inner : bottom) =
            std::min(role != p->attributes.end() && role->second == "foundation_ground_beam" ? inner : bottom, z0);
      }
    const double top = manifest.value("top_z", 0.0);
    rows.push_back({part, "種類", (mat ? "べた基礎" : "布基礎") + concreteWords(foundationConcrete(in)) + withPiles,
                    piles ? std::string("第1：基礎ぐいはどの区分でも可")
                          : std::string("第1：30 kN/m² 以上は布基礎も可、20 以上 30 未満は基礎ぐい又はべた基礎、20 未満は基礎ぐい"),
                    !g.allowableKNm2 ? "未入力"
                    : piles          ? std::string("規定内")
                    : mat            ? atLeast(*g.allowableKNm2 >= 20.0)
                                     : atLeast(*g.allowableKNm2 >= 30.0)});
    const double stemWidth = in.value("stem_width", 150.0);
    const std::vector<LoweredStem> lowered = loweredStems(document, manifest);  // lane drawreview5
    rows.push_back({part, "立上りの厚さ", mm(stemWidth), "第3項三号：120 mm 以上", atLeast(stemWidth >= 120.0 - 1e-6)});
    if (gl) {
      const double highest = std::max(*gl, highestGroundZ(document).value_or(*gl));
      std::string words = mm(top - *gl) + "（GL から立上りの天端まで）";
      if (highest > *gl + 1) words += "。地盤の高い所（GL+" + number(std::round(highest - *gl)) + "）では " + mm(std::round(top - highest));
      if (!lowered.empty()) words += "。玄関の戸の下は次の行";
      const bool fromGl = top - *gl >= 300.0 - 1e-6, everywhere = top - highest >= 300.0 - 1e-6;
      // under it only where the ground stands higher than GL: how the ground is finished there is for the person to say
      rows.push_back({part, "立上りの地上部分の高さ", words, "第3項三号：300 mm 以上", fromGl && !everywhere ? "要確認" : atLeast(fromGl)});
    } else
      rows.push_back({part, "立上りの地上部分の高さ", "GL が未入力", "第3項三号：300 mm 以上", "未入力"});
    // Lane drawreview5: the stem lowered under the 玄関's door in a row of its own: the row over it is the usual top's, and read
    // as if it held there too. Under the figure it is 要確認, as where the ground is higher: how it is taken is not decided here.
    for (const LoweredStem& s : lowered) {
      std::string words = "GL が未入力", result = "未入力";
      if (gl) {
        const double highest = std::max(*gl, highestGroundZ(document).value_or(*gl));
        words = mm(s.top - *gl) + "（GL から下げた天端まで）";
        if (highest > *gl + 1) words += "。地盤の高い所（GL+" + number(std::round(highest - *gl)) + "）では " + mm(std::round(s.top - highest));
        result = s.top - highest >= 300.0 - 1e-6 ? atLeast(true) : "要確認";
      }
      words += "。基礎天端より " + number(std::round(top - s.top)) + " mm 低い、幅 " + mm(s.width) + (s.place.empty() ? "" : "、" + s.place);
      rows.push_back({part, "玄関の戸の下で下げた立上りの地上部分の高さ", words, "第3項三号：300 mm 以上", result});
    }
    const double slab = mat ? in.value("slab_thickness", 150.0) : in.value("footing_thickness", 150.0);
    const double minSlab = mat ? 120.0 : 150.0;
    rows.push_back({part, "底盤の厚さ", mm(slab), mat ? "第3項三号：120 mm 以上" : "第4項一号：150 mm 以上",
                    atLeast(slab >= minSlab - 1e-6)});
    if (const double damp = mat ? 0.0 : dampProofOf(in); damp > 0)  // lane drawreview5: the thin slab of the sections, by name
      rows.push_back({part, "防湿コンクリート（土間）の厚さ", mm(damp) + (dampProofRaise(in, top - in.value("stem_height", 600.0)) > 1.0 ? "（埋め戻しの上、外周の立上りの内側）" : "（底盤の上、外周の立上りの内側）"), "", ""});
    const double minDepth = mat ? 120.0 : 240.0;
    const std::string depthRule = std::string(mat ? "第3項四号" : "第4項一号") + "：" + mm(minDepth) +
                                  " 以上（底部が雨水等の影響を受けない密実で良好な地盤に達する場合を除く）";
    if (gl && bottom < 1e299) {
      // Lane sheetfix1 (A-12): where the ground at the building is lower than GL (the contact perimeter's measured points), the
      // depth in the ground is less: read at the lowest one.
      const double lowest = lowestGroundZ(document).value_or(*gl);
      const double depth = std::min(*gl, lowest) - bottom;
      std::string words = mm(*gl - bottom) + "（GL から基礎の底まで）";
      if (lowest < *gl - 1)
        words += depth >= 0 ? "。地盤の低い所（GL−" + number(*gl - lowest) + "）では " + mm(depth)
                            : "。地盤の低い所（GL−" + number(*gl - lowest) + "）では基礎の底が地盤より " + mm(-depth) + " 高い";
      if (inner < bottom - 1) words += "。内部の地中梁の底は GL から " + mm(*gl - inner) + "（外周の根入れには数えない）";
      rows.push_back({part, "根入れの深さ", words, depthRule, atLeast(depth >= minDepth - 1e-6)});
      rows.push_back({part, "凍結深度との比較", mm(depth), "第3項四号：凍結深度よりも深くする（又は凍上を防ぐ措置）",
                      // Lane houses6b (C-2): 「凍結深度よりも深いものとする」: the same depth is not deeper.
                      g.frostDepthMm ? atLeast(depth > *g.frostDepthMm + 1e-6) : "未入力"});
    } else {
      rows.push_back({part, "根入れの深さ", gl ? "基礎の形が読めません" : "GL が未入力", depthRule, "未入力"});
    }
    for (const DeepFoundation& deep : deepFoundations(document))  // lane refbuild6
      if (deep.plan == root.id)
        rows.push_back({part, "掘り下げた所の基礎" + (deep.roomName.empty() ? std::string() : "（" + deep.roomName + "の下）"),
                        "ふだんの底盤より " + mm(deep.depth) + " 低い" + (gl ? "、下端は GL−" + number(std::round(*gl - deep.bottomZ)) : std::string()) +
                            "。段差の壁の土圧・配筋・定着・打ち継ぎ・止水と、斜めの打ち増しの幅は確かめていません",
                        "", "未評価"});
    if (!mat) {
      const double width = in.value("footing_width", 450.0);
      std::string rule = "第4項二号の表（木造等）";
      std::string result = "未入力";
      const std::size_t storeys = storeyHeights.size();
      if (piles) {  // lane lawaudit1: 第4項二号 ただし書「基礎ぐいを用いた構造とする場合にあっては、この限りでない」
        rule = "第4項二号 ただし書：基礎ぐいを用いた構造は、底盤の幅の表によらない";
        result = "対象外";
      } else if (g.allowableKNm2 && timber && (storeys == 1 || storeys == 2)) {
        const double q = *g.allowableKNm2;
        double need = 0;
        if (q >= 70) need = storeys == 1 ? 180 : 240;
        else if (q >= 50) need = storeys == 1 ? 240 : 360;
        else if (q >= 30) need = storeys == 1 ? 300 : 450;
        if (need > 0) {
          rule += "：" + std::string(storeys == 1 ? "平家建て" : "二階建て") + "・" + number(q) + " kN/m² で " + mm(need) + " 以上";
          result = atLeast(width >= need - 1e-6);
        } else {
          rule += "：30 kN/m² 未満は布基礎にできません";
          result = "規定外";
        }
      } else if (g.allowableKNm2) {
        rule += "：木造の平家建て・二階建て以外は未評価";
        result = "未評価";
      }
      rows.push_back({part, "底盤の幅", mm(width), rule, result});
    }
    // Lane rebarloft: the rebar as given against 第3項五号〜八号・第4項三号 (FoundationRebar.cpp), and the 人通口.
    {
      json all = in;  // lane bugfix1 (review 1): with the added 人通口 (the plan's record, not its inputs)
      if (const json passages = foundationPassageRows(manifest); !passages.empty()) all["passages"] = passages;
      if (manifest.contains("passage_checks")) all["passage_checks"] = foundationPassageChecks(document, root);  // lane found2
      addFoundationRebarRows(document, all, part, rows);
    }
    addFoundationOutdoorRows(document, manifest, part, rows);  // lane porch2
    if (piles) addPileRows(*piles, part, rows);  // lane pile2
  }
  if (!study.hasFoundation)
    rows.push_back({"基礎", "種類", "モデルに基礎の計画がありません（generate_foundation）", "", "未入力"});
  return study;
}

draw::Table foundationGroundTable(const FoundationGroundStudy& study) {
  draw::Table t;
  t.title = "基礎・地盤説明書";
  t.headers = {"区分", "項目", "内容", "平成12年建設省告示第1347号", "照合"};
  // Lane sheets3 (製図レビュー3 N-11): a row with no rule of the 告示 (the survey's results: the 告示 has no figure for them)
  // reads 「―」 in the rule and the 照合, not blank (the table's second page had seven rows of nothing but 「地盤」).
  bool dashed = false;
  for (const auto& r : study.rows) {
    const auto cell = [&](const std::string& v) {
      if (!v.empty()) return v;
      dashed = true;
      return std::string("―");
    };
    t.rows.push_back({r.part, r.item, r.value, cell(r.rule), cell(r.result)});
  }
  t.notes = {
      "地盤の欄は入力された調査結果、基礎の欄はモデルの基礎計画の寸法です。",
      "照合は告示の数値との比較だけです。構造計算・地盤の安全を確かめたものではありません。配筋は入力の値です。令第73・74・79条は参考です。",
      std::string("告示の本文：") + kFoundationNoticeSource + "（" + kFoundationNoticeCheckedOn + " 確認。その後の改正の有無は別途確認）",
  };
  if (dashed) t.notes.push_back("―：告示に数値の決まりが無い行（調査の結果・設計の選びの記録）。");
  // Lane pile2: the piles' rows, when there are any.
  if (std::any_of(study.rows.begin(), study.rows.end(), [](const FoundationRow& r) {
        return r.part.find("（基礎ぐい）") != std::string::npos;
      }))
    t.notes.push_back(
        "種類の行の「＋基礎ぐい」は基礎ぐいを用いた構造（告示1347号 第1第1項：地盤の長期許容応力度のどの区分でも選べる。20 kN/m² "
        "未満はこれに限る）。基礎ぐいの行は杭の入力（工法・寸法・本数・支持層など、入力と出典のまま）の照合で、杭の構造は第1第2項の行です。杭の支持力・支持層・杭頭の接合と、"
        "杭の本数×許容支持力と建物の荷重の比べはアプリが確かめていません（未評価）。根拠の欄の令・規則は e-Gov、告示は国土交通省の告示本文による。");
  return t;
}

namespace {
std::string foundationDetailTitleOf(bool mat) { return std::string("構造詳細図（") + (mat ? "べた基礎" : "布基礎") + "の断面）"; }
}  // namespace
std::string foundationDetailTitle(const Document& document) {
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs")) continue;
    const std::string type = manifest.at("inputs").value("type", std::string("strip"));
    if (type != "pads") return foundationDetailTitleOf(type == "mat");  // the plan foundationDetailView draws
  }
  return {};
}

// Lane partshape1: what the outer and the interior stems' figures are made from, for the 構造詳細図 and the 部分詳細図 alike.
std::optional<FoundationFigure> foundationFigure(const Document& document, const ObjectId& only) {
  FoundationFigure out;
  json& manifest = out.manifest;
  const json* chosen = nullptr;
  std::string& chosenId = out.id;  // lane pile2
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end() || (!only.empty() && root.id != only)) continue;
    manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs")) continue;
    if (manifest.at("inputs").value("type", std::string("strip")) == "pads") continue;
    chosen = &manifest;
    chosenId = root.id;
    break;
  }
  if (!chosen) return std::nullopt;
  const json& in = manifest.at("inputs");
  const bool mat = in.value("type", std::string("strip")) == "mat";
  const double top = manifest.value("top_z", 0.0);
  const double sw = in.value("stem_width", 150.0), sh = in.value("stem_height", mat ? 400.0 : 600.0);
  const double base = top - sh;  // the stem's bottom: the slab's top (mat) or the footing's top (strip)
  const double packing = in.value("packing_mm", 20.0);
  // The sill on the stem: its section from the first source sill, else none drawn.
  double sillW = 0, sillD = 0;
  const Object* source = nullptr;
  if (in.contains("sources") && in.at("sources").is_array() && !in.at("sources").empty() && in.at("sources")[0].is_string())
    source = document.find(in.at("sources")[0].get<std::string>());
  // docs/316: a plan made from a frame: a sill of that frame.
  if (!source && in.contains("frame") && in.at("frame").is_string()) {
    const std::string frame = in.at("frame").get<std::string>();
    for (const Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind != o.attributes.end() && kind->second == "sill" && document.isAncestor(frame, o.id)) {
        source = &o;
        break;
      }
    }
  }
  {
    if (const Object* sill = source) {
      const Bnd_Box b = document.worldBounds(*sill);
      if (!b.IsVoid()) {
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        sillW = std::min(x1 - x0, y1 - y0);
        sillD = z1 - z0;
      }
    }
  }
  std::optional<double>& gl = out.parts.ground;
  gl = groundLevelStudy(document).glZ;
  if (!gl)
    for (const FloorLevel& l : document.settings().levels)
      if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) gl = l.elevation;

  // Lane rebardraw1 (docs/lanes/rebardraw1.md): the outer stem and the interior one side by side at 1:10 as they are built: the bars'
  // real shapes where they lie, what stands on the stem and what is laid under it. The scale is worked out here (1:20 when the
  // drawing does not go on A3 at 1:10): the sizes on paper are drawn for it.
  out.rebar = in.value("rebar", json());
  StemPiece& outer = out.outer;
  outer.mat = mat, outer.stem = sw, outer.top = top, outer.base = base;
  outer.thick = mat ? in.value("slab_thickness", 150.0) : in.value("footing_thickness", 150.0);
  outer.ribWidth = mat ? in.value("edge_width", 300.0) : 0.0, outer.ribDepth = mat ? std::max(0.0, in.value("edge_depth", 150.0)) : 0.0;
  outer.footing = in.value("footing_width", 450.0);
  StemPiece& inner = out.inner;
  inner = outer;
  inner.stem = in.value("inner_stem_width", sw);
  inner.top = base + in.value("inner_stem_height", sh);
  inner.ribWidth = mat ? in.value("inner_width", 300.0) : 0.0, inner.ribDepth = mat ? std::max(0.0, in.value("inner_depth", 0.0)) : 0.0;
  // Whether the plan has an interior stem: its own size given, a 人通口 through one, or a sill of the frame's inside it.
  bool& hasInner = out.hasInner;
  hasInner = in.contains("inner_stem_width") || in.contains("inner_stem_height") || !foundationPassageRows(manifest).empty();
  if (!hasInner && in.contains("sources") && in.at("sources").is_array())
    for (const auto& id : in.at("sources"))
      if (const Object* o = id.is_string() ? document.find(id.get<std::string>()) : nullptr)
        if (const auto key = o->attributes.find("frame_key"); key != o->attributes.end() && key->second.rfind("sill/inner", 0) == 0) hasInner = true;
  if (!hasInner && in.contains("frame") && in.at("frame").is_string())
    for (const Object& o : document.objects())
      if (const auto key = o.attributes.find("frame_key"); key != o.attributes.end() && key->second.rfind("sill/inner", 0) == 0 && document.isAncestor(in.at("frame").get<std::string>(), o.id)) hasInner = true;

  StemParts& parts = out.parts;
  parts.sillW = sillW, parts.sillD = sillD, parts.packing = std::max(0.0, packing);
  if (sillW > 0 && sillD > 0) {
    char text[64];
    std::snprintf(text, sizeof text, "土台 %.0f×%.0f", sillW, sillD);
    parts.sillName = text;
  }
  {
    // docs/lanes/sheetnotes.md: its kind as given (構造の仕様 › 床下の換気: 気密パッキン for an insulated foundation).
    parts.packingName = detail::packingKind(document) + " " + mm(packing);
  }
  // docs/lanes/sheetnotes.md (熊本 0-3 基礎断面詳細図): the stems' insulation as given (set_insulation on the foundation's stems).
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    const auto given = o.attributes.find("insulation");
    if (kind == o.attributes.end() || kind->second != "foundation_stem" || given == o.attributes.end()) continue;
    const json j = json::parse(given->second, nullptr, false);
    if (!j.is_object() || j.value("material", std::string()).empty()) continue;
    const double t = std::clamp(j.value("thickness_mm", 50.0), 10.0, 300.0);
    parts.insulation = t, parts.insulationOutside = j.value("placement", std::string()) == "outside";
    std::string words = std::string(foundationInsulationForEarthOnly(document) ? "土間床等のまわりだけ：" : "") + "基礎断熱材 " + j.value("material", std::string()) + " " + mm(t);
    double r = 0;
    if (j.contains("resistance") && j.at("resistance").is_number()) r = j.at("resistance").get<double>();
    else if (j.contains("conductivity") && j.at("conductivity").is_number() && j.at("conductivity").get<double>() > 0)
      r = t / 1000 / j.at("conductivity").get<double>();
    if (r > 0) {
      char text[32];
      std::snprintf(text, sizeof text, "（R=%.2f）", r);
      words += text;
    }
    parts.insulationName = words;
    break;  // one stem's: the section shows one
  }
  if (!mat)
    if (const double damp = std::min(dampProofOf(in), sh); damp > 0)  // lane drawreview5: the 防湿コンクリート on the footing, inside
      parts.damp = damp, parts.dampRaise = dampProofRaise(in, base), parts.dampName = "防湿コンクリート（土間） " + mm(damp);  // (lane houses6b C-4: higher, on a fill)
  parts.bolt = anchorBoltOf(document, top, top + parts.packing + parts.sillD);
  const std::string concrete = concreteWords(foundationConcrete(in));  // (codereview17: not called reinforced before its bars are given)
  parts.stemName = "立上り" + concrete, parts.baseName = (mat ? "耐圧盤" : "底盤") + concrete;
  return out;
}

std::optional<draw::View> foundationDetailView(const Document& document, bool works) {
  auto figure = foundationFigure(document);
  if (!figure) return std::nullopt;
  const json &manifest = figure->manifest, &rebar = figure->rebar;
  const std::string& chosenId = figure->id;
  StemPiece &outer = figure->outer, &inner = figure->inner;
  StemParts& parts = figure->parts;
  const bool hasInner = figure->hasInner, mat = outer.mat;
  const double top = outer.top, sw = outer.stem, base = outer.base, sillD = parts.sillD, bottom = outer.foot();
  const std::optional<double> gl = parts.ground;

  // Lane pile2 (docs/lanes/pile2.md): the pile's head under the section, when the plan has piles.
  struct PileHead {
    double dia = 0, wall = 0, embed = 0;
    bool underStem = true;
    std::string name;
  } pile;
  std::vector<std::string> pileNotes;
  if (const auto plans = pilePlans(document); const PilePlan* piles = pilesOf(plans, chosenId)) {
    const json entry = json::parse(piles->json, nullptr, false);
    const json spec = entry.is_object() ? entry.value("spec", json::object()) : json::object();
    const auto num = [&](const char* key) { return spec.contains(key) && spec.at(key).is_number() ? spec.at(key).get<double>() : 0.0; };
    pile.dia = num("pipe_d"), pile.wall = num("pipe_t"), pile.embed = num("embed_mm");
    pile.underStem = !mat || std::any_of(piles->piles.begin(), piles->piles.end(), [](const PilePoint& p) { return p.onStem; });
    if (pile.dia > 0) pile.name = "鋼管杭 Φ" + number(pile.dia) + (pile.wall > 0 ? "×" + number(pile.wall) : std::string()) + "（杭の仕様表）";
    else pileNotes.push_back("杭がありますが、鋼管の径が未入力のため杭頭を描いていません（杭の仕様表）。");
    const std::string detail = spec.value("head_detail", std::string());
    if (pile.embed <= 0 && detail.empty())
      pileNotes.push_back("杭頭の納まりは工法の仕様によります（別途）。杭は基礎のコンクリートの下面で止めて描いています。");
    else
      pileNotes.push_back("杭頭の納まり：" + (pile.embed > 0 ? "埋込み " + mm(pile.embed) : std::string()) +
                          (detail.empty() ? std::string() : (pile.embed > 0 ? "、" : "") + detail) + "（入力の値）。");
  }

  struct Made {
    draw::View view;
    StemBars bars, innerBars;
    bool inner = false;
    double width = 0, height = 0;
  };
  // One arrangement: none when the interior stem has no room beside the outer one.
  const auto arrange = [&](double scale, bool withInner) -> std::optional<Made> {
    Made made;
    draw::SectionInk ink(scale);
    const auto U = [&](double paper) { return ink.paper(paper); };
    parts.layers = works ? groundLayers(document, scale) : groundLayersGiven(document, scale);
    const double sheet = U(374 - 57);  // less the heights' column on the left
    const double outside = parts.insulation > 0 && parts.insulationOutside ? parts.insulation : 0;
    const double edge = std::max(outer.reach(), sw / 2 + outside);
    const double namesOuter = U(56), namesInner = U(46), left = edge + U(40), innerLeft = U(20), gap = U(8);
    const double pitch = mat && rebar.is_object() && rebar.contains("slab") ? rebar.at("slab").value("pitch", 300.0) : 300.0;
    double right = std::max(outer.reach(), sw / 2 + parts.insulation) + U(14), each = inner.reach() + U(12);
    double spare = sheet - left - right - gap - namesOuter - (withInner ? U(3) + innerLeft + 2 * each + gap + namesInner : 0);
    if (spare < 0) {
      if (withInner) return std::nullopt;
      spare = 0;
    }
    // The bars across the slab are seen at their pitch: two of them right of the outer stem, one each side of the inner one.
    const auto take = [&](double& now, double want, double times) {
      const double more = std::min(std::max(0.0, want - now), spare / times);
      now += more, spare -= more * times;
    };
    const double firstBar = (std::ceil(outer.reach() / pitch - 0.5 - 1e-6) + 0.5) * pitch;  // the first past the part under the slab
    if (mat) take(right, firstBar + pitch + U(6), 1), withInner ? take(each, pitch * 0.5 + U(6), 2) : void();
    if (withInner) take(each, 700.0, 2);
    take(right, 1300.0, 1);
    outer.at = 0, outer.left = 0, outer.right = right;
    std::vector<draw::SectionInk::Name> names, innerNames;
    made.bars = stemBars(outer, rebar, scale < 15);
    const double foot = outer.foot(), under = base - outer.thick, laid = layersDepth(parts.layers) + (parts.layers.empty() ? 0 : U(1));
    double lowest = foot - laid;
    // The pile, in front of the concrete it goes up into.
    if (pile.dia > 0) {
      const double u = pile.underStem ? 0.0 : right * 0.6, r = pile.dia / 2, head = pile.underStem ? foot : under, low = lowest - U(32);
      const draw::Loop pipe{{u - r, low}, {u + r, low}, {u + r, head + pile.embed}, {u - r, head + pile.embed}};
      for (const StemBar& b : made.bars.bars) ink.bar(b.shape);  // (the bars in front of it)
      if (pile.wall > 0 && pile.wall < r)
        for (const double side : {-1.0, 1.0}) ink.line(draw::Pen::Hidden, {u + side * (r - pile.wall), low}, {u + side * (r - pile.wall), head + pile.embed});
      ink.breakLine(pipe[0], pipe[1]);
      ink.body(pipe, draw::SectionInk::Material::None, {0});
      if (pile.embed > 0) made.view.dimensions.push_back({{u + r, head}, {u + r, head + pile.embed}, gp_Vec2d(U(7), 0), number(pile.embed)});
      names.push_back({{u + r * 0.5, low + U(9)}, pile.name});
      lowest = low;
    }
    drawStem(ink, outer, made.bars, parts, rebar, names);
    const double from = -left - U(2);
    drawOutside(ink, outer, parts, from, works);
    const double seat = top + parts.packing + sillD;
    draw::View& view = made.view;
    const auto P = [](double u, double v) { return gp_Pnt2d(u, v); };
    const auto dim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset, std::string text = {}) {
      view.dimensions.push_back({a, b, offset, text.empty() ? number(std::round(a.Distance(b) * 10) / 10) : std::move(text)});
    };
    // The sizes on the left: the covers next to the concrete, the parts' heights, the heights over and under the ground.
    const double tier1 = -edge - U(27), tier2 = -edge - U(36), at = -edge - U(6), face = -sw / 2;
    const auto upright = [&](double u, double a, double b, double line, std::string text = {}) { dim(P(u, a), P(u, b), gp_Vec2d(line - u, 0), std::move(text)); };
    upright(face, base, top, tier1);
    upright(face, under, base, tier1);
    if (mat && outer.ribDepth > 0) upright(-outer.reach(), foot, under, tier1);
    if (gl) {
      // Lane structdraw (C-6): named (S4 熊本県の作成例 p.14 の名前「地上高さ」「根入れ深さ」).
      char above[48], below[48];
      std::snprintf(above, sizeof above, "地上高さ %.0f", top - *gl);
      std::snprintf(below, sizeof below, "根入れ深さ %.0f", *gl - foot);
      upright(face, *gl, top, tier2, above);
      upright(-outer.reach(), foot, *gl, tier2, below);
    }
    if (!made.bars.bars.empty()) {
      const double cs = made.bars.coverStem, cb = made.bars.coverBase;
      const std::string stemCover = coverWords(cs, made.bars.coverStemGiven), baseCover = coverWords(cb, made.bars.coverBaseGiven);
      const auto extend = [&](double u, double v) {
        draw::SectionInk over(scale);
        over.line(draw::Pen::Dimension, {u, v}, {at - U(1), v}, 0.1);
        ink.overlay(over.take());
      };
      extend(face, top), extend(face + cs + 5, top - cs);
      closeDimension(ink, P(at, top - cs), P(at, top), P(at - U(1.6), top - cs / 2), stemCover, 2);
      extend(-outer.reach(), foot), extend(mat ? -outer.reach() + cb : -outer.reach() + cb, foot + cb);
      closeDimension(ink, P(at, foot), P(at, foot + cb), P(at - U(1.6), foot + cb / 2), baseCover, 2);
      // Across: clear of the ground's line and of the top's.
      const double low = gl && *gl > base && *gl < top - U(12) ? *gl : base, v = low + (top - cs - low) * 0.5;
      closeDimension(ink, P(face, v), P(face + cs, v), P(at - U(1.6), v), stemCover, 2);
      extend(face, v);
    }
    // The widths: the stem's over the sill, the base's under it; the slab's bars' pitch.
    dim(P(-sw / 2, top), P(sw / 2, top), gp_Vec2d(0, seat - top + U(12)));
    const double widths = lowest - U(8);
    if (mat && outer.ribDepth > 0) dim(P(-outer.reach(), foot), P(outer.reach(), foot), gp_Vec2d(0, widths - foot));
    if (!mat) dim(P(-outer.reach(), foot), P(outer.reach(), foot), gp_Vec2d(0, widths - foot));
    const auto pitchOf = [&](const StemBars& bars, double least, double line) {
      std::vector<double> places;
      double v = 1e300;
      for (const StemBar& b : bars.bars)
        if (b.role == "slab_across") v = std::min(v, b.shape.centre[0].Y());
      for (const StemBar& b : bars.bars)
        if (b.role == "slab_across" && b.shape.centre[0].Y() < v + 1 && b.shape.centre[0].X() > least) places.push_back(b.shape.centre[0].X());
      std::sort(places.begin(), places.end());
      if (places.size() > 1) dim(P(places[0], under), P(places[1], under), gp_Vec2d(0, line - under), "@" + number(pitch));
    };
    pitchOf(made.bars, outer.reach() - 1, std::min(under - laid - U(8), widths));
    const double head = seat + U(6), foots = widths - U(4);
    const double nameX = right + gap;
    ink.names(names, nameX, namesOuter, head, foots + U(6));
    ink.words(P(-edge, foots - U(6)), "外周の立上り（F1）", 0, 1, 3.5);
    double end = nameX + namesOuter;
    if (withInner) {
      inner.left = inner.right = each;
      inner.at = end + U(3) + innerLeft + each;
      StemParts own = parts;
      own.stemName = "内部の立上り", own.baseName = "", own.dampName = "";
      if (std::abs(inner.top - top) > 0.5) own.sillW = own.sillD = own.packing = 0;  // (what fills the gap is not given)
      own.insulation = 0;  // (the outer stems' alone)
      for (GroundLayer& l : own.layers) l.name.clear();
      made.innerBars = stemBars(inner, rebar, scale < 15);
      drawStem(ink, inner, made.innerBars, own, rebar, innerNames);
      const double c = inner.at, line = c - (mat ? each : std::max(inner.reach(), parts.damp > 0 ? each : 0.0)) - U(9), foot2 = inner.foot();
      upright(c - inner.stem / 2, base, inner.top, line);
      upright(c - (mat ? each : inner.reach()), under, base, line);
      if (mat && inner.ribDepth > 0) {
        upright(c - inner.reach(), foot2, under, line);
        dim(P(c - inner.reach(), foot2), P(c + inner.reach(), foot2), gp_Vec2d(0, widths - foot2));
      } else if (!mat) dim(P(c - inner.reach(), foot2), P(c + inner.reach(), foot2), gp_Vec2d(0, widths - foot2));
      dim(P(c - inner.stem / 2, inner.top), P(c + inner.stem / 2, inner.top), gp_Vec2d(0, seat - inner.top + U(12)));
      pitchOf(made.innerBars, -1e300, std::min(under - laid - U(8), widths));
      ink.names(innerNames, c + each + gap, namesInner, head, foots + U(6));
      ink.words(P(c - each, foots - U(6)), "内部の立上り" + (draw::detail::innerStemMark(document).empty() ? std::string("（F1）") : "（" + draw::detail::innerStemMark(document) + "）"), 0, 1, 3.5);  // lane drawfix2: as the plan marks it
      end = c + each + gap + namesInner;
      made.inner = true;
    }
    view.items = ink.take();
    view.hatchPatterns = ink.patterns();
    // The heights, in the column on the left.
    const double zero = setLevelDatum(document, view);  // the set's one ±0
    const auto level = [&](double z, const std::string& name) {
      const bool same = std::any_of(view.levels.begin(), view.levels.end(), [&](const draw::LevelMark& m) { return m.name == name && std::abs(m.v - z) < 0.5; });
      if (!same) view.levels.push_back({z, name, z - zero});
    };
    for (const FloorLevel& l : document.settings().levels) {
      if (l.elevation > seat + 400 || l.elevation < foot || l.name.find("平均") != std::string::npos) continue;
      // (a frame's level has the frame's name before its own: 「木造架構 1 1FL」)
      const auto space = l.name.rfind(' ');
      level(l.elevation, space == std::string::npos ? l.name : l.name.substr(space + 1));
    }
    if (gl && std::none_of(view.levels.begin(), view.levels.end(), [&](const draw::LevelMark& m) { return std::abs(m.v - *gl) < 0.5 && isGroundLevelName(m.name); })) level(*gl, "GL");
    if (sillD > 0) level(seat, "土台天端");
    level(top, "基礎天端");
    made.width = end - from + U(54), made.height = seat + U(18) - (foots - U(9));
    view.spec.kind = draw::ViewKind::Section;
    view.spec.title = foundationDetailTitleOf(mat);  // 構造詳細図 by name: the intake check sheet (docs/286) looks for it
    view.spec.paperScale = scale;
    return made;
  };
  std::vector<std::string> notes;
  if (gl)
    if (const auto lowest = lowestGroundZ(document); lowest && *lowest < *gl - 1)  // lane sheetfix1 (A-12)
      notes.push_back("根入れ深さは GL からの値です。地盤の低い所（GL−" + number(*gl - *lowest) + "）では " +
                      (*lowest >= bottom ? number(*lowest - bottom) + " mm。" : "基礎の底が地盤より " + number(bottom - *lowest) + " mm 高い。"));
  notes.insert(notes.end(), pileNotes.begin(), pileNotes.end());
  if (hasInner && std::abs(inner.top - top) > 0.5)
    notes.push_back("内部の立上りの天端は外周より " + number(top - inner.top) + " mm 低い（土台の下はパッキン等で調整：照合していません）。");
  std::string unset, unshown, check;
  {
    outer.right = 900, outer.left = 0;
    const StemBars bars = stemBars(outer, rebar, false);
    inner.left = inner.right = 700, inner.at = 0;
    const StemBars more = hasInner ? stemBars(inner, rebar, false) : StemBars{};
    // Lane codereview15: the lengths a bar is bent and anchored by are the work's: on the application's sheet they are said as not
    // shown, not counted as one of what an application has to say (its 「未完」 was one more for every house).
    for (const std::string& w : bars.unset) {
      std::string& to = works || w.find("かぶり") != std::string::npos ? unset : unshown;
      to += (to.empty() ? "" : "・") + w;
    }
    std::vector<std::string> all = bars.check;
    for (const std::string& w : more.check)
      if (std::find(all.begin(), all.end(), w) == all.end()) all.push_back(w);
    for (const std::string& w : all) check += (check.empty() ? "" : "。") + w;
    if (bars.bars.empty()) notes.push_back("基礎計画の寸法から描いた断面です。配筋・かぶり・定着はモデルに無く、別途とします。");
    else notes.push_back("基礎計画の寸法と配筋の入力から描いた断面です。鉄筋は呼び名の数字を径として、かぶり厚さの入力の位置に描いています。");
  }
  if (!unset.empty()) notes.push_back("未入力：" + unset + "。図の形は絵のための物で、長さは示していません。");
  if (!unshown.empty()) notes.push_back(unshown + "は、この図では示していません（図の形は絵のための物です）。");
  if (!check.empty()) notes.push_back("要確認：" + check + "。納まりは設計で決めます。");
  if (works) notes.push_back(groundWorkNote(document) + "幅はコンクリートと同じに描いています。根切りの余掘り・法面は 未入力。");
  std::optional<Made> made;
  for (const auto& [scale, withInner] : {std::pair{10.0, true}, std::pair{10.0, false}, std::pair{20.0, true}, std::pair{20.0, false}}) {
    if (withInner && !hasInner) continue;
    auto one = arrange(scale, withInner);
    if (!one) continue;
    // (six more notes at most come after these)
    std::vector<std::string> all = notes;
    all.insert(all.end(), 4, "");
    const bool fits = fitsA3(one->width, one->height, scale, all);
    made = std::move(one);
    if (fits) break;
  }
  draw::View view = std::move(made->view);
  view.calculationNotes.insert(view.calculationNotes.begin(), notes.begin(), notes.end());  // (before what the drawing itself told)
  view.calculationNotes.push_back("各寸法と平成12年建設省告示第1347号の数値との照合は、基礎・地盤説明書に示します。");
  // Lane structdraw (C-6): the section's mark, as the 基礎・土台伏図 marks where it is cut.
  // Lane submitset (模擬審査 S-4): the interior stems' figure is on this paper when it goes on it (`made->inner`);
  // otherwise they are of this section.
  const bool innerOwn = made->inner;
  if (const std::string ask = groundLayersToAsk(document, works); !ask.empty()) view.leftOutWords.push_back(ask);  // lane plainframe1 (6)
  // Lane sheetfix1 (A-13): a mat's thickened edge is under the outer stem only: the interior ones stand on the slab, over a
  // ground beam of their own size when one is given (inner_depth).
  std::string innerWords = "内部の立上りもこの断面と同じ。";
  if (mat && manifest.is_object() && manifest.contains("inputs")) {
    const json& given = manifest.at("inputs");
    const double ed = given.value("edge_depth", 150.0), ew = given.value("edge_width", 300.0), id = given.value("inner_depth", 0.0), iw = given.value("inner_width", 300.0);
    if (std::abs(ed - id) > 1e-6 || (id > 0 && std::abs(ew - iw) > 1e-6))
      innerWords = id > 0 ? "内部の立上りは幅・高さがこの断面と同じで、耐圧盤の下の張り出しは幅 " + number(iw) + "・深さ " + number(id) + "。"
                          : "内部の立上りは幅・高さがこの断面と同じで、耐圧盤の下の張り出し（幅 " + number(ew) + "・深さ " + number(ed) + "）は外周だけ。";
  }
  view.calculationNotes.push_back(std::string("断面記号 F1：外周の立上り（基礎伏図の F1 の所）。") +
                                  (innerOwn ? std::string("内部の立上りはこの紙の右の図。") : innerWords));
  if (const std::string inner = draw::detail::innerStemMark(document); !innerOwn && !inner.empty()) {  // lane plainframe1: the plan has its mark
    std::string& words = view.calculationNotes.back();
    if (const auto at = words.find(innerWords); at != std::string::npos) words.insert(at, "断面記号 " + inner + "：");
  }
  // Lane drawreview5: F1 is the usual section: where the stem is lowered under the 玄関's door, its top and the place.
  std::string lowered;
  for (const LoweredStem& s : loweredStems(document, manifest))
    lowered += (lowered.empty() ? "" : "、") + (s.place.empty() ? std::string() : s.place + " ") + "幅 " + mm(s.width) + "：天端 " +
               (gl ? std::string("GL") + (s.top < *gl ? "−" : "+") + number(std::round(std::abs(s.top - *gl))) + "、" : std::string()) + "基礎天端より " +
               number(std::round(top - s.top)) + " mm 低い";
  if (!lowered.empty()) view.calculationNotes.push_back("玄関の戸の下は、立上りをこの断面より下げています（" + lowered + "）。照合は基礎・地盤説明書。");
  return view;
}

}  // namespace sbr::doc
