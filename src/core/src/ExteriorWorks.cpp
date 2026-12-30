// Lane exterior1 (docs/lanes/exterior1.md): the works outside the building as given. See ExteriorWorks.h.
#include "sbr/doc/ExteriorWorks.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3
#include "sbr/doc/Lighting.h"  // lane drawreview5: the way an outdoor unit faces
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFence.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
using Points = std::vector<std::array<double, 2>>;

std::string mm(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.0f", v);
  std::string d = buf;
  const int start = d[0] == '-' ? 1 : 0;
  for (int i = static_cast<int>(d.size()) - 3; i > start; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}

double length(const Points& p) {
  double sum = 0;
  for (std::size_t i = 1; i < p.size(); ++i) sum += std::hypot(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]);
  return sum;
}
double area(const Points& p) {
  double sum = 0;
  for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) sum += p[j][0] * p[i][1] - p[i][0] * p[j][1];
  return std::abs(sum) / 2;
}

std::optional<std::array<double, 2>> pointOf(const json& p) {
  if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number()) return std::nullopt;
  const double x = p[0].get<double>(), y = p[1].get<double>();
  if (!std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
  return std::array<double, 2>{x, y};
}
// The points; the same one twice running is one.
std::optional<Points> pointsOf(const json& j) {
  if (!j.is_array()) return std::nullopt;
  Points out;
  for (const auto& p : j) {
    const auto at = pointOf(p);
    if (!at) return std::nullopt;
    if (!out.empty() && std::hypot(out.back()[0] - (*at)[0], out.back()[1] - (*at)[1]) < 1.0) continue;
    out.push_back(*at);
  }
  return out;
}
bool crosses(const std::array<double, 2>& a, const std::array<double, 2>& b, const std::array<double, 2>& c, const std::array<double, 2>& d) {
  const auto side = [](const auto& p, const auto& q, const auto& r) { return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0]); };
  return side(a, b, c) * side(a, b, d) < 0 && side(c, d, a) * side(c, d, b) < 0;
}
bool crossesItself(const Points& p) {
  for (std::size_t i = 0; i < p.size(); ++i)
    for (std::size_t k = i + 1; k < p.size(); ++k)
      if (crosses(p[i], p[(i + 1) % p.size()], p[k], p[(k + 1) % p.size()])) return true;
  return false;
}

// One line of words, trimmed; nullopt: not that.
std::optional<std::string> lineOf(const json& j, const char* key, std::size_t most) {
  if (!j.contains(key) || j.at(key).is_null()) return std::string();
  if (!j.at(key).is_string()) return std::nullopt;
  std::string s = j.at(key).get<std::string>();
  const auto first = s.find_first_not_of(" \t"), last = s.find_last_not_of(" \t");
  s = first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
  if (s.size() > most || s.find_first_of("\r\n") != std::string::npos) return std::nullopt;
  return s;
}
const char* markOf(const std::string& kind) {
  static const std::map<std::string, const char*> marks{{"gate", "門"},   {"gate_post", "門"}, {"parking", "駐"}, {"approach", "ア"},
                                                        {"paving", "舗"}, {"planting", "植"},  {"tree", "樹"},
                                                        {"apron", "犬"},  {"carport", "車"},   {"shed", "物"},   {"cycle_shed", "輪"}};
  const auto it = marks.find(kind);
  return it == marks.end() ? "外" : it->second;
}
}  // namespace

const std::vector<std::pair<std::string, std::string>>& exteriorKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds{
      {"gate", "門扉"},   {"gate_post", "門柱"},  {"parking", "駐車スペース"}, {"approach", "アプローチ"},
      {"paving", "舗装"}, {"planting", "植栽帯"}, {"tree", "樹木"},
      {"apron", "犬走り"}, {"carport", "カーポート"}, {"shed", "物置"}, {"cycle_shed", "サイクルポート"}};  // lane exterior3
  return kinds;
}
std::string exteriorKindName(const std::string& kind) {
  for (const auto& [code, name] : exteriorKinds())
    if (code == kind) return name;
  return kind;
}
bool exteriorKindIsArea(const std::string& kind) {
  return kind == "planting" || exteriorKindIsPaved(kind) || exteriorKindIsStructure(kind);
}
bool exteriorKindIsPaved(const std::string& kind) { return kind == "parking" || kind == "approach" || kind == "paving" || kind == "apron"; }
bool exteriorKindIsStructure(const std::string& kind) { return kind == "carport" || kind == "shed" || kind == "cycle_shed"; }
bool exteriorKindOnlyWhenPlanned(const std::string& kind) { return kind == "apron" || exteriorKindIsStructure(kind); }

ExteriorWorks exteriorWorksOf(const Document& document) { return exteriorWorksFromJson(document.settings().exteriorWorks); }

ExteriorWorks exteriorWorksFromJson(const std::string& text) {
  ExteriorWorks out;
  const auto kept = normalizeExteriorWorks(text);
  if (!kept) return out;
  const json j = json::parse(*kept);
  for (const auto& w : j.value("works", json::array())) {
    ExteriorWork e;
    e.kind = w.at("kind");
    e.status = w.at("status");
    e.points = *pointsOf(w.at("points"));
    e.finish = w.value("finish", std::string());
    e.heightMm = w.value("height_mm", 0.0);
    e.thicknessMm = w.value("thickness_mm", 0.0);
    e.spreadMm = w.value("spread_mm", 0.0);
    e.footingWidthMm = w.value("footing_width_mm", 0.0);
    e.footingDepthMm = w.value("footing_depth_mm", 0.0);
    e.embedmentMm = w.value("embedment_mm", 0.0);
    e.barDiameterMm = w.value("bar_diameter_mm", 0.0);
    e.barSpacingMm = w.value("bar_spacing_mm", 0.0);
    e.cars = w.value("cars", 0);
    for (const auto& [key, to] : {std::pair{"bed", &e.bed}, std::pair{"base", &e.base}, std::pair{"curb", &e.curb}, std::pair{"joint", &e.joint}}) *to = w.value(key, std::string());
    for (const auto& [key, to] : {std::pair{"bed_mm", &e.bedMm}, std::pair{"base_mm", &e.baseMm}, std::pair{"curb_width_mm", &e.curbWidthMm}, std::pair{"curb_height_mm", &e.curbHeightMm},
                                  std::pair{"joint_width_mm", &e.jointWidthMm}, std::pair{"joint_spacing_mm", &e.jointSpacingMm}})
      *to = w.value(key, 0.0);
    e.slope = w.value("slope", std::string());
    if (w.contains("fall")) {
      const Points f = *pointsOf(w.at("fall"));
      e.fall = std::array<double, 4>{f[0][0], f[0][1], f[1][0], f[1][1]};
    }
    e.name = w.value("name", std::string());
    e.note = w.value("note", std::string());
    out.works.push_back(std::move(e));
  }
  for (const auto& h : j.value("heights", json::array())) {
    ExteriorHeight e;
    e.at = *pointOf(h.at("at"));
    e.heightMm = h.at("height_mm");
    e.existing = h.value("existing", false);
    e.name = h.value("name", std::string());
    out.heights.push_back(std::move(e));
  }
  for (const auto& s : j.value("slopes", json::array())) out.slopes.push_back({s.at("from")[0], s.at("from")[1], s.at("to")[0], s.at("to")[1]});
  for (const auto& k : j.value("none", json::array())) out.none.push_back(k);
  out.source = j.value("source", std::string());
  return out;
}

Result<std::string> normalizeExteriorWorks(const std::string& text) {
  using R = Result<std::string>;
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return R::failure("外構の入力は {works, heights, slopes, none, source} の形で入れます");
  for (const auto& [key, value] : j.items())
    if (key != "works" && key != "heights" && key != "slopes" && key != "none" && key != "source") return R::failure("外構の入力に「" + key + "」はありません");
  json out = json::object();
  std::set<std::string> given;
  if (j.contains("works")) {
    if (!j.at("works").is_array()) return R::failure("works は配列で入れます");
    std::size_t n = 0;
    for (const auto& w : j.at("works")) {
      std::string at = "外構 " + std::to_string(++n) + "：";
      if (!w.is_object()) return R::failure(at + "各行は {kind, points, finish, ...} です");
      static const std::set<std::string> known{"kind", "status", "points", "finish", "height_mm", "thickness_mm", "spread_mm", "cars", "slope", "fall", "name", "note",
                                               "footing_width_mm", "footing_depth_mm", "embedment_mm", "bar_diameter_mm", "bar_spacing_mm",
                                               "bed", "bed_mm", "base", "base_mm", "curb", "curb_width_mm", "curb_height_mm", "joint", "joint_width_mm", "joint_spacing_mm", "width_mm"};
      for (const auto& [key, value] : w.items())
        if (!known.count(key)) return R::failure(at + "「" + key + "」という項目はありません");
      const auto kind = lineOf(w, "kind", 40), status = lineOf(w, "status", 40);
      if (!kind || std::none_of(exteriorKinds().begin(), exteriorKinds().end(), [&](const auto& k) { return k.first == *kind; }))
        return R::failure(at + "種類は gate（門扉）・gate_post（門柱）・parking（駐車スペース）・approach（アプローチ）・paving（舗装）・planting（植栽帯）・"
                               "tree（樹木）・apron（犬走り）・carport（カーポート）・shed（物置）・cycle_shed（サイクルポート）です");
      at = "外構 " + std::to_string(n) + "（" + exteriorKindName(*kind) + "）：";
      if (!status || (!status->empty() && *status != "new" && *status != "existing" && *status != "remove"))
        return R::failure(at + "状態は new（新設）・existing（既存）・remove（撤去）です");
      auto points = pointsOf(w.value("points", json()));
      if (!points) return R::failure(at + "位置は [x, y]（mm）の並びで入れます");
      if (*kind == "apron" && w.contains("width_mm") && !w.at("width_mm").is_null()) {
        // Lane exterior3: a line along the building's walls and how wide it is: the outline, on the right of the line's way (the building
        // on its left: going round it counterclockwise as seen from above).
        if (!w.at("width_mm").is_number() || w.at("width_mm").get<double>() < 50 || w.at("width_mm").get<double>() > 10000)
          return R::failure(at + "width_mm（犬走りの幅）は 50〜10,000 で入れます");
        if (points->size() < 2) return R::failure(at + "位置は建物の壁に沿った線（2 点以上）で入れます");
        const double wide = w.at("width_mm").get<double>();
        Points outer = offsetFenceLine(*points, -wide);
        if (const Points& p = *points; p.size() > 3 && std::hypot(p.front()[0] - p.back()[0], p.front()[1] - p.back()[1]) < 1.0)  // all round it
          outer.front() = outer.back() = offsetFenceLine({p[p.size() - 2], p[0], p[1]}, -wide)[1];
        points->insert(points->end(), outer.rbegin(), outer.rend());
      } else if (w.contains("width_mm") && !w.at("width_mm").is_null()) {
        return R::failure(at + "width_mm は犬走り（apron）の幅です");
      }
      const bool closed = points->size() > 3 && std::hypot(points->front()[0] - points->back()[0], points->front()[1] - points->back()[1]) < 1.0;
      if (closed && exteriorKindIsArea(*kind)) points->pop_back();
      if (exteriorKindIsArea(*kind)) {
        if (points->size() < 3 || area(*points) < 1e4) return R::failure(at + "範囲は 3 点以上の輪郭で入れます");
        if (crossesItself(*points)) return R::failure(at + "輪郭が自分と交わっています。点の順を確かめます");
      } else if (*kind == "tree") {
        if (points->empty()) return R::failure(at + "位置は 1 点以上で入れます（1 点に 1 本）");
      } else if (points->size() < 2 || (*kind == "gate" && points->size() != 2)) {
        return R::failure(at + (*kind == "gate" ? "位置は両端の 2 点で入れます" : "位置は 2 点以上の線か、輪郭で入れます"));
      }
      json row{{"kind", *kind}, {"status", status->empty() ? "new" : *status}, {"points", json::array()}};
      for (const auto& p : *points) row["points"].push_back({p[0], p[1]});
      struct Size {
        const char* key;
        double most;
        bool fits;
      };
      const bool area = exteriorKindIsArea(*kind), post = *kind == "gate_post", paved = exteriorKindIsPaved(*kind), stands = exteriorKindIsStructure(*kind);
      for (const Size& s : {Size{"height_mm", 30000, !area || stands}, Size{"thickness_mm", 2000, *kind != "tree" && *kind != "gate" && !stands},
                            Size{"bed_mm", 2000, paved}, Size{"base_mm", 2000, paved}, Size{"curb_width_mm", 1000, paved}, Size{"curb_height_mm", 1000, paved},
                            Size{"joint_width_mm", 500, paved}, Size{"joint_spacing_mm", 30000, paved},
                            Size{"spread_mm", 30000, *kind == "tree"}, Size{"cars", 100, *kind == "parking" || *kind == "carport"},
                            Size{"footing_width_mm", 5000, post}, Size{"footing_depth_mm", 5000, post}, Size{"embedment_mm", 5000, post},
                            Size{"bar_diameter_mm", 100, post}, Size{"bar_spacing_mm", 5000, post}}) {
        if (!w.contains(s.key) || w.at(s.key).is_null()) continue;
        if (!w.at(s.key).is_number()) return R::failure(at + s.key + " は数で入れます");
        const double v = w.at(s.key).get<double>();
        if (!std::isfinite(v) || v < 0 || v > s.most) return R::failure(at + s.key + " は 0〜" + mm(s.most) + " で入れます");
        if (v == 0) continue;
        if (!s.fits) return R::failure(at + s.key + " は、この種類にはありません");
        if (std::string(s.key) == "cars") {
          if (v != std::floor(v)) return R::failure(at + "cars（台数）は整数で入れます");
          row["cars"] = static_cast<int>(v);
        } else {
          row[s.key] = v;
        }
      }
      for (const auto& [key, most] : std::vector<std::pair<const char*, std::size_t>>{{"finish", 200}, {"slope", 40}, {"name", 60}, {"note", 300}}) {
        const auto words = lineOf(w, key, most);
        if (!words) return R::failure(at + key + " は 1 行の短い字で入れます");
        if (!words->empty()) row[key] = *words;
      }
      for (const char* key : {"bed", "base", "curb", "joint"}) {
        const auto words = lineOf(w, key, 200);
        if (!words) return R::failure(at + key + " は 1 行の短い字で入れます");
        if (words->empty()) continue;
        if (!paved) return R::failure(at + key + " は、この種類にはありません");
        row[key] = *words;
      }
      if (w.contains("fall") && !w.at("fall").is_null()) {
        const auto f = pointsOf(w.at("fall"));
        if (!f || f->size() != 2) return R::failure(at + "fall（水の流れる向き）は [[高い側 x, y], [低い側 x, y]] で入れます");
        row["fall"] = json::array({{(*f)[0][0], (*f)[0][1]}, {(*f)[1][0], (*f)[1][1]}});
      }
      if ((row.contains("fall") || row.contains("slope")) && (!area || stands)) return R::failure(at + "勾配は、駐車スペース・アプローチ・舗装・犬走り・植栽帯に入れます");
      given.insert(*kind);
      out["works"].push_back(std::move(row));
    }
  }
  if (j.contains("heights")) {
    if (!j.at("heights").is_array()) return R::failure("heights は配列で入れます");
    std::size_t n = 0;
    for (const auto& h : j.at("heights")) {
      const std::string at = "高さ " + std::to_string(++n) + "：";
      const auto p = h.is_object() ? pointOf(h.value("at", json())) : std::nullopt;
      if (!p) return R::failure(at + "位置は at: [x, y]（mm）で入れます");
      if (!h.contains("height_mm") || !h.at("height_mm").is_number() || std::abs(h.at("height_mm").get<double>()) > 100000)
        return R::failure(at + "height_mm（図面の ±0 からの高さ mm）を数で入れます");
      json row{{"at", {(*p)[0], (*p)[1]}}, {"height_mm", h.at("height_mm")}};
      if (h.contains("existing")) {
        if (!h.at("existing").is_boolean()) return R::failure(at + "existing（現況）は true / false で入れます");
        if (h.at("existing").get<bool>()) row["existing"] = true;
      }
      const auto name = lineOf(h, "name", 60);
      if (!name) return R::failure(at + "name は 1 行の短い字で入れます");
      if (!name->empty()) row["name"] = *name;
      out["heights"].push_back(std::move(row));
    }
  }
  if (j.contains("slopes")) {  // lane exterior3
    if (!j.at("slopes").is_array()) return R::failure("slopes は配列で入れます");
    std::size_t n = 0;
    for (const auto& s : j.at("slopes")) {
      const std::string at = "勾配 " + std::to_string(++n) + "：";
      const auto from = s.is_object() ? pointOf(s.value("from", json())) : std::nullopt, to = s.is_object() ? pointOf(s.value("to", json())) : std::nullopt;
      if (!from || !to) return R::failure(at + "from と to に、高さを入れた 2 点の位置 [x, y] を入れます");
      const auto known = [&](const std::array<double, 2>& p) {
        for (const auto& h : out.value("heights", json::array()))
          if (std::hypot(h["at"][0].get<double>() - p[0], h["at"][1].get<double>() - p[1]) < 10.0) return true;
        return false;
      };
      if (!known(*from) || !known(*to)) return R::failure(at + "その位置に高さが入っていません（heights の点を 2 つ選びます）");
      if (std::hypot((*from)[0] - (*to)[0], (*from)[1] - (*to)[1]) < 10.0) return R::failure(at + "2 点が同じ所です");
      out["slopes"].push_back({{"from", {(*from)[0], (*from)[1]}}, {"to", {(*to)[0], (*to)[1]}}});
    }
  }
  if (j.contains("none")) {
    if (!j.at("none").is_array()) return R::failure("none は「無い」と確かめた種類の配列で入れます");
    std::set<std::string> none;
    for (const auto& k : j.at("none")) {
      const std::string kind = k.is_string() ? k.get<std::string>() : std::string();
      if (std::none_of(exteriorKinds().begin(), exteriorKinds().end(), [&](const auto& e) { return e.first == kind; }))
        return R::failure("none の種類「" + kind + "」はありません");
      if (given.count(kind)) return R::failure(exteriorKindName(kind) + "：入れた物がある種類は「なし」にしません");
      none.insert(kind);
    }
    for (const auto& [code, name] : exteriorKinds())
      if (none.count(code)) out["none"].push_back(code);
  }
  const auto source = lineOf(j, "source", 300);
  if (!source) return R::failure("確認資料は 1 行で入れます");
  if (!source->empty()) out["source"] = *source;
  return out.dump();
}

std::vector<std::string> exteriorMarks(const ExteriorWorks& works) {
  std::map<std::string, int> count;
  std::vector<std::string> out;
  for (const ExteriorWork& w : works.works) out.push_back(markOf(w.kind) + std::to_string(++count[markOf(w.kind)]));
  return out;
}

std::string exteriorSizeText(const ExteriorWork& w) {
  const Points& p = w.points;
  if (w.kind == "tree") return std::to_string(p.size()) + " 本" + (w.spreadMm > 0 ? "（葉張り " + mm(w.spreadMm) + "）" : "");
  if (w.kind == "gate") return "幅 " + mm(length(p));
  if (w.kind == "gate_post") {
    const bool outline = p.size() > 3 && std::hypot(p.front()[0] - p.back()[0], p.front()[1] - p.back()[1]) < 1.0;
    if (!outline) return "長さ " + mm(length(p));
  }
  Points ring = p;
  if (std::hypot(p.front()[0] - p.back()[0], p.front()[1] - p.back()[1]) < 1.0) ring.pop_back();
  std::string text;
  if (ring.size() == 4) {
    const auto side = [&](int i) { return std::array<double, 2>{ring[(i + 1) % 4][0] - ring[i][0], ring[(i + 1) % 4][1] - ring[i][1]}; };
    bool square = true;
    for (int i = 0; i < 4; ++i) {
      const auto a = side(i), b = side((i + 1) % 4);
      square = square && std::abs(a[0] * b[0] + a[1] * b[1]) < 0.002 * std::hypot(a[0], a[1]) * std::hypot(b[0], b[1]);
    }
    if (square) text = mm(std::hypot(side(0)[0], side(0)[1])) + "×" + mm(std::hypot(side(1)[0], side(1)[1]));
  }
  if (w.kind == "gate_post") return text.empty() ? "輪郭は図による" : text;
  char m2[32];
  std::snprintf(m2, sizeof m2, "%.2f m²", area(ring) / 1e6);
  return m2 + (text.empty() ? std::string() : "（" + text + "）");
}

bool hasExteriorPlan(const Document& document) {
  const auto& site = document.settings().siteBoundary;
  if (!site || !document.siteBoundaryGeometry(site->outline)) return false;
  const SiteDrainage drainage = siteDrainageOf(document);
  const ExteriorWorks works = exteriorWorksOf(document);
  return !works.works.empty() || !works.heights.empty() || !siteFencesOf(document).fences.empty() || !drainage.points.empty() ||
         !drainage.routes.empty() || !drainage.walls.empty();
}

draw::ViewSpec exteriorPlanSpec() {
  draw::ViewSpec spec = draw::sitePlanView();
  spec.title = kExteriorPlanTitle;
  spec.framingPreset = kExteriorPlanPreset;
  spec.forWork = true;  // lane worklist1: what does not fit out there is told on it (it is of the construction set only)
  return spec;
}

namespace {
bool hasBasins(const SiteDrainage& d) {
  return std::any_of(d.points.begin(), d.points.end(), [](const DrainagePoint& p) { return p.kind != "downspout"; });
}
bool hasBasinSizes(const SiteDrainage& d) {
  return std::any_of(d.points.begin(), d.points.end(), [](const DrainagePoint& p) {
    return p.kind != "downspout" && (!p.size.empty() || p.depthMm || p.invertMm || p.topMm || !p.cover.empty());
  });
}
}  // namespace
draw::Table exteriorTable(const Document& document) {
  draw::Table t;
  t.title = "外構表";
  t.headers = {"符号", "種類", "仕上げ・構造", "大きさ", "高さ・厚さ", "備考"};
  t.keyColumns = 2;
  const auto join = [](std::string& to, const std::string& more, const char* by) {
    if (!more.empty()) to += (to.empty() ? "" : by) + more;
  };
  const ExteriorWorks works = exteriorWorksOf(document);
  const auto marks = exteriorMarks(works);
  std::set<std::string> kinds;
  for (std::size_t i = 0; i < works.works.size(); ++i) {
    const ExteriorWork& w = works.works[i];
    kinds.insert(w.kind);
    const bool gone = w.status == "remove", asIs = w.status != "new";  // an existing one's sizes are not asked for
    const std::string open = asIs ? "―" : "未入力";
    std::string sizes;
    if (!exteriorKindIsArea(w.kind) || exteriorKindIsStructure(w.kind)) join(sizes, w.heightMm > 0 ? "H=" + mm(w.heightMm) : open == "―" ? "" : "H 未入力", "　");
    if (w.kind != "tree" && w.kind != "gate" && w.kind != "planting" && !exteriorKindIsStructure(w.kind))
      join(sizes, w.thicknessMm > 0 ? "t=" + mm(w.thicknessMm) : open == "―" ? "" : "t 未入力", "　");
    std::string note = w.name;
    if (w.kind == "parking") join(note, w.cars > 0 ? std::to_string(w.cars) + " 台" : asIs ? "" : "台数 未入力", "　");
    if (exteriorKindIsStructure(w.kind)) join(note, kExteriorBuildingWords, "　");  // lane exterior3
    if (exteriorKindIsPaved(w.kind)) join(note, !w.slope.empty() ? "勾配 " + w.slope : asIs ? "" : "勾配 未入力", "　");
    if (exteriorKindIsPaved(w.kind)) {  // lane exterior3: what is under the face, its edge and joints
      for (const auto& [words, size, name] : {std::tuple{w.bed, w.bedMm, "下地 "}, std::tuple{w.base, w.baseMm, "砕石 "}})
        if (!words.empty() || size > 0) join(note, name + words + (size > 0 ? (words.empty() ? "t=" : " t=") + mm(size) : " t 未入力"), "　");
      if (!w.curb.empty() || w.curbWidthMm > 0 || w.curbHeightMm > 0)
        join(note, "縁石 " + w.curb + (w.curbWidthMm > 0 && w.curbHeightMm > 0 ? " " + mm(w.curbWidthMm) + "×" + mm(w.curbHeightMm) : ""), "　");
      if (!w.joint.empty() || w.jointWidthMm > 0 || w.jointSpacingMm > 0)
        join(note, "目地 " + w.joint + (w.jointWidthMm > 0 ? " 幅 " + mm(w.jointWidthMm) : "") + (w.jointSpacingMm > 0 ? " ＠" + mm(w.jointSpacingMm) : ""), "　");
    }
    if (w.kind == "gate_post") {  // lane detailrest2: what is given of its footing and bars
      for (const auto& [value, name] : {std::pair{w.footingWidthMm, "基礎の幅 "}, std::pair{w.footingDepthMm, "基礎の丈 "}, std::pair{w.embedmentMm, "根入れ "}})
        if (value > 0) join(note, name + mm(value), "　");
      if (w.barDiameterMm > 0 || w.barSpacingMm > 0)
        join(note, "鉄筋 径 " + (w.barDiameterMm > 0 ? mm(w.barDiameterMm) : std::string("未入力")) + "＠" + (w.barSpacingMm > 0 ? mm(w.barSpacingMm) : std::string("未入力")), "　");
    }
    join(note, w.note, "　");
    t.rows.push_back({marks[i], exteriorKindName(w.kind) + (gone ? "（撤去）" : w.status == "existing" ? "（既存）" : ""),
                      w.finish.empty() ? open : w.finish, exteriorSizeText(w), sizes.empty() ? "―" : sizes, note.empty() ? "―" : note});
  }
  const SiteFences fences = siteFencesOf(document);
  for (std::size_t i = 0; i < fences.fences.size(); ++i) {
    const SiteFence& f = fences.fences[i];
    std::string sizes, note = f.name;
    if (f.structure != "fence") join(sizes, f.wallHeightMm > 0 ? (f.structure == "cb_fence" ? "CB H=" : "H=") + mm(f.wallHeightMm) : "H 未入力", "　");
    if (f.structure == "fence" || f.structure == "cb_fence")
      join(sizes, f.fenceHeightMm > 0 ? (f.structure == "cb_fence" ? "フェンス H=" : "H=") + mm(f.fenceHeightMm) : "H 未入力", "　");
    if (f.thicknessMm > 0) join(sizes, "t=" + mm(f.thicknessMm), "　");
    if (f.footingWidthMm > 0) join(note, "基礎の幅 " + mm(f.footingWidthMm), "　");
    if (f.footingDepthMm > 0) join(note, "基礎の丈 " + mm(f.footingDepthMm), "　");
    if (f.embedmentMm > 0) join(note, "根入れ " + mm(f.embedmentMm), "　");
    if (f.buttressHeightMm > 0) join(note, "控壁の高さ " + mm(f.buttressHeightMm), "　");
    join(note, f.note, "　");
    t.rows.push_back({"塀" + std::to_string(i + 1), "塀（" + fenceStatusName(f.status) + "）", fenceStructureName(f.structure),
                      "長さ " + mm(length(f.points)), sizes.empty() ? "―" : sizes, note.empty() ? "―" : note});
  }
  const SiteDrainage drainage = siteDrainageOf(document);
  int walls = 0;  // lane detailrest3: 擁壁1 …, as the plan and the section name them
  for (const RetainingWall& w : drainage.walls)
    t.rows.push_back({"擁壁" + std::to_string(++walls), std::string("擁壁（") + (w.existing ? "既存" : "新設") + "）", w.structure.empty() ? "未入力" : w.structure,
                      "長さ " + mm(length(w.points)), w.heightMm > 0 ? "H=" + mm(w.heightMm) : "H 未入力", w.note.empty() ? "―" : w.note});
  for (const auto& [kind, mark] : std::vector<std::pair<const char*, const char*>>{{"sewage_basin", "汚"}, {"rain_basin", "雨"}, {"public_basin", "公"}, {"manhole", "M"}}) {
    int count = 0;
    std::string note;
    for (const DrainagePoint& p : drainage.points) {
      if (p.kind != kind) continue;
      ++count;
      if (!p.note.empty() && note.find(p.note) == std::string::npos) join(note, (p.name.empty() ? "" : p.name + " ") + p.note, "、");
    }
    if (count) t.rows.push_back({mark, drainagePointName(kind), note.empty() ? "―" : note, std::to_string(count) + " か所", "―", "位置・大きさ・深さは「" + std::string(kExteriorBasinTitle) + "」"});
  }
  std::string none, open;
  for (const auto& [code, name] : exteriorKinds()) {
    if (kinds.count(code)) continue;
    const bool checked = std::count(works.none.begin(), works.none.end(), code) > 0;
    if (checked || !exteriorKindOnlyWhenPlanned(code)) join(checked ? none : open, name, "・");
  }
  if (fences.fences.empty()) join(fences.none ? none : open, "塀", "・");
  if (!none.empty()) t.notes.push_back("なし：" + none + "。");
  if (!open.empty()) t.notes.push_back("未入力（有るか無いかが決まっていません）：" + open + "。");
  t.notes.push_back("面積・長さは図の輪郭から出した参考値です。");
  return t;
}

namespace {
std::string heightText(double v) {
  const long long h = std::llround(v);
  char buf[32];
  std::snprintf(buf, sizeof buf, "%s%.3f", h > 0 ? "+" : h < 0 ? "-" : "±", std::llabs(h) / 1000.0);
  return buf;
}
}  // namespace

// Lane exterior3: what does not go together in one ます by its own figures; empty: nothing to say.
std::string basinProblem(const DrainagePoint& p, const std::optional<DrainageInvert>& invert) {
  if (!p.topMm || !invert) return {};
  if (invert->mm >= *p.topMm) return "要確認：管底が天端より低くない";
  if (p.depthMm && *p.topMm - *p.depthMm > invert->mm + 1.0) return "要確認：管底がますの底より低い";
  return {};
}

// Lane refcompare5: each ます on its own row, and what each pipe falls between two of them.
std::vector<draw::Table> exteriorDrainageTables(const Document& document) {
  std::vector<draw::Table> out;
  const SiteDrainage d = siteDrainageOf(document);
  const auto given = [](const std::string& w) { return w.empty() ? std::string("未入力") : w; };
  draw::Table t;
  t.title = kExteriorBasinTitle;
  t.headers = {"番号", "種類", "位置", "ますの径", "深さ", "天端の高さ", "管底の高さ", "ふた", "確かめ・備考"};
  t.keyColumns = 2;
  const auto inverts = drainageInverts(d);
  bool worked = false;
  for (std::size_t i = 0; i < d.points.size(); ++i) {
    const DrainagePoint& p = d.points[i];
    if (p.kind == "downspout") continue;
    std::string note = basinProblem(p, inverts[i]);
    if (!p.note.empty()) note += (note.empty() ? "" : "　") + p.note;
    worked = worked || (inverts[i] && inverts[i]->calculated);
    t.rows.push_back({drainagePointCode(d, i), drainagePointName(p.kind), outsidePlace(document, p.at[0], p.at[1]), given(p.size), p.depthMm ? mm(*p.depthMm) : "未入力",
                      p.topMm ? heightText(*p.topMm) : "未入力", inverts[i] ? heightText(inverts[i]->mm) + (inverts[i]->calculated ? "（計算）" : "") : "未入力", given(p.cover), note.empty() ? "―" : note});
  }
  if (!t.rows.empty()) {
    t.notes = {"位置はますの中心。深さは天端（地盤面）からますの底まで（mm）。天端と管底の高さは図面の ±0 から（m）。"};
    if (worked) t.notes.push_back("（計算）：入力した管底と、管の勾配・図の線の長さから出した高さ（ますの中の落差は見ていない）。合流する所は低い方。");
    out.push_back(std::move(t));
  }
  draw::Table f;
  f.title = kExteriorPipeFallTitle;
  f.headers = {"管", "から", "まで", "長さ", "管底の差", "管底から出した勾配", "入力した勾配", "確かめ"};
  f.keyColumns = 3;
  for (const DrainageFall& fall : drainageFalls(d)) {
    const DrainageRoute& r = d.routes[fall.route];
    f.rows.push_back({drainageRouteName(r.kind) + (r.pipe.empty() ? "" : " " + r.pipe), drainagePointCode(d, fall.from), drainagePointCode(d, fall.to),
                      mm(fall.lengthMm), mm(fall.dropMm), fall.slope(), given(r.slope),
                      fall.uphill() ? "要確認：下流の管底が低くない" : fall.differs() ? "要確認：入力した勾配と合わない" : fall.calculated ? "管底は計算" : "―"});
  }
  if (!f.rows.empty()) {
    f.notes = {"両端のますの管底の高さが、入力か計算で分かる管だけ。長さは図の線から（mm）。入力した勾配での差と 10 mm を超えて違う時に「要確認」。",
               "勾配・管径がよいかの判定ではありません。"};
    out.push_back(std::move(f));
  }
  return out;
}
namespace {
using draw::Item;
using draw::Pen;
using Loop = std::vector<gp_Pnt2d>;

Item segmentOf(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.pen = pen;
  i.points = {a, b};
  return i;
}
bool insideLoop(const Loop& loop, const gp_Pnt2d& p) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].Y() > p.Y()) != (loop[j].Y() > p.Y()) &&
        p.X() < (loop[j].X() - loop[i].X()) * (p.Y() - loop[i].Y()) / (loop[j].Y() - loop[i].Y()) + loop[i].X())
      in = !in;
  return in;
}
double loopArea(const Loop& p) {
  double sum = 0;
  for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) sum += p[j].X() * p[i].Y() - p[i].X() * p[j].Y();
  return std::abs(sum) / 2;
}
// The parts of the line p + t d inside `loop` and in none of `bare` (a building, a smaller surface laid on this one).
std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> partsInside(const Loop& loop, const std::vector<Loop>& bare, const gp_Pnt2d& p, const gp_Vec2d& d) {
  std::vector<double> ts;
  const auto meet = [&](const Loop& l) {
    for (std::size_t i = 0, j = l.size() - 1; i < l.size(); j = i++) {
      const gp_Vec2d s(l[j], l[i]), w(p, l[j]);
      const double den = d.Crossed(s);
      if (std::abs(den) < 1e-12) continue;
      const double k = w.Crossed(d) / den;
      if (k >= 0 && k <= 1) ts.push_back(w.Crossed(s) / den);
    }
  };
  meet(loop);
  for (const Loop& l : bare) meet(l);
  std::sort(ts.begin(), ts.end());
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out;
  for (std::size_t i = 0; i + 1 < ts.size(); ++i) {
    if (ts[i + 1] - ts[i] < 1e-6) continue;
    const gp_Pnt2d mid = p.Translated(d * ((ts[i] + ts[i + 1]) / 2));
    if (!insideLoop(loop, mid) || std::any_of(bare.begin(), bare.end(), [&](const Loop& l) { return insideLoop(l, mid); })) continue;
    out.push_back({p.Translated(d * ts[i]), p.Translated(d * ts[i + 1])});
  }
  return out;
}
// A point well inside an outline and off `bare`: its words' place, and its leader's end when they are moved.
gp_Pnt2d middleOf(const Loop& loop, const std::vector<Loop>& bare) {
  double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
  for (const gp_Pnt2d& p : loop) u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
  gp_Pnt2d best = loop.front();
  double most = -1;
  for (int i = 1; i < 16; ++i)
    for (const auto& [a, b] : partsInside(loop, bare, gp_Pnt2d(u0 - 1, v0 + (v1 - v0) * i / 16), gp_Vec2d(1, 0))) {
      // the widest way across, the ones in the middle of the height first
      const double wide = a.Distance(b) * (1.0 - 0.5 * std::abs(i - 8) / 8.0);
      if (wide > most) most = wide, best = gp_Pnt2d((a.XY() + b.XY()) / 2);
    }
  return best;
}
}  // namespace

void addSitePlanExterior(const Document& document, const draw::ViewSpec& spec, draw::View& view) {
  if (!document.settings().siteBoundary) return;
  const ExteriorWorks works = exteriorWorksOf(document);
  const gp_Pnt o = spec.frame.Location();
  const gp_Dir xd = spec.frame.XDirection(), yd = spec.frame.YDirection();
  const auto uv = [&](double x, double y) {
    const gp_Vec v(o, gp_Pnt(x, y, o.Z()));
    return gp_Pnt2d(v.Dot(gp_Vec(xd)), v.Dot(gp_Vec(yd)));
  };
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  std::vector<Loop> bare;
  for (const FloorLevel& l : document.settings().levels)
    for (const auto& outline : Modeler::enclosedOutlines(document, l.elevation)) {
      Loop loop;
      for (const gp_Pnt& p : outline) loop.push_back(uv(p.X(), p.Y()));
      if (loop.size() > 2) bare.push_back(std::move(loop));
    }
  std::vector<std::string> kinds;
  const auto put = [&](Item item) {
    item.pen = Pen::Visible;
    item.width = 0.13;
    item.rgb = 0x707070;
    item.legend = "外構（駐車・アプローチ・植栽など）";
    view.items.push_back(std::move(item));
  };
  for (const ExteriorWork& w : works.works) {
    if (w.status == "remove" || w.points.empty() || exteriorKindOnlyWhenPlanned(w.kind)) continue;  // (lane exterior3: those are on the construction set alone)
    Loop loop;
    for (const auto& p : w.points) loop.push_back(uv(p[0], p[1]));
    std::string words = exteriorKindName(w.kind) + (w.status == "existing" ? "（既存）" : "");
    if (std::find(kinds.begin(), kinds.end(), exteriorKindName(w.kind)) == kinds.end()) kinds.push_back(exteriorKindName(w.kind));
    gp_Pnt2d at = loop.front();
    if (w.kind == "tree") {
      const double r = w.spreadMm > 0 ? w.spreadMm / 2 : 1.5 * sp;
      for (const gp_Pnt2d& c : loop) {
        Item circle;
        circle.kind = Item::Kind::Arc;
        circle.centre = c;
        circle.radius = r;
        circle.sweep = 2 * M_PI;
        put(std::move(circle));
      }
      if (loop.size() > 1) words += "（" + std::to_string(loop.size()) + " 本）";
    } else {
      const bool area = exteriorKindIsArea(w.kind);
      Item line;
      line.kind = Item::Kind::Polyline;
      line.closed = area;
      line.points = loop;
      put(std::move(line));
      at = area ? middleOf(loop, bare) : gp_Pnt2d((loop[0].XY() + loop[1].XY()) / 2);
      if (w.kind == "parking" && w.cars > 0) words += "（" + std::to_string(w.cars) + " 台）";
    }
    draw::View::BracingMark m;
    m.at = at, m.text = words, m.height = view.markTextHeight;
    m.target = at;
    view.bracingMarks.push_back(std::move(m));
  }
  if (kinds.empty()) return;
  std::string list;
  for (const std::string& k : kinds) list += (list.empty() ? "" : "・") + k;
  view.calculationNotes.push_back("外構（細い線）：" + list + "。計画の位置で、仕上げと高さは外構の図書による。");
}

void addExteriorPlanMarks(const Document& document, const draw::ViewSpec& spec, draw::View& view) {
  const auto& site = document.settings().siteBoundary;
  if (!site) return;
  const gp_Pnt o = spec.frame.Location();
  const gp_Dir xd = spec.frame.XDirection(), yd = spec.frame.YDirection();
  const auto uv = [&](double x, double y) {
    const gp_Vec v(o, gp_Pnt(x, y, o.Z()));
    return gp_Pnt2d(v.Dot(gp_Vec(xd)), v.Dot(gp_Vec(yd)));
  };
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;  // 1 mm on paper
  const ExteriorWorks works = exteriorWorksOf(document);
  const auto names = exteriorMarks(works);
  const double size = view.markTextHeight;

  // Of the site plan's notes, what this drawing is for (the application's are on the 配置図).
  static const std::vector<std::string> keep{"敷地境界", "排水：", "汚水の処理：", "太線とひげ：擁壁", "擁壁：なし", "雨水の排出経路：",
                                             "塀：", "P番号："};
  auto& notes = view.calculationNotes;
  notes.erase(std::remove_if(notes.begin(), notes.end(),
                             [](const std::string& n) { return std::none_of(keep.begin(), keep.end(), [&](const std::string& k) { return n.rfind(k, 0) == 0; }); }),
              notes.end());
  view.siteGroundTable.reset();
  // Lane detailrest3: the 擁壁 numbered as the 外構表 and the section have them (Drawing.cpp writes them in their order).
  int walls = 0;
  const std::string wallWord = "擁壁（";
  for (draw::View::BracingMark& m : view.bracingMarks)
    if (m.text.rfind(wallWord, 0) == 0) m.text = "擁壁" + std::to_string(++walls) + m.text.substr(wallWord.size() - 3);

  std::vector<Loop> loops(works.works.size()), solid;
  for (const FloorLevel& l : document.settings().levels)
    for (const auto& outline : Modeler::enclosedOutlines(document, l.elevation)) {
      Loop loop;
      for (const gp_Pnt& p : outline) loop.push_back(uv(p.X(), p.Y()));
      if (loop.size() > 2) solid.push_back(std::move(loop));
    }
  for (const PorchInfo& p : porchesIn(document)) {
    if (!document.isVisible(p.id)) continue;
    const auto at = [&](double u, double v) {
      return uv(p.face.X() + p.along.X() * u + p.out.X() * v, p.face.Y() + p.along.Y() * u + p.out.Y() * v);
    };
    solid.push_back({at(p.u0, p.v0), at(p.u1, p.v0), at(p.u1, p.v1), at(p.u0, p.v1)});
  }
  for (std::size_t i = 0; i < works.works.size(); ++i)
    for (const auto& p : works.works[i].points) loops[i].push_back(uv(p[0], p[1]));

  const auto put = [&](Item item, const ExteriorWork& w) {
    if (w.status == "remove") {
      item.pen = Pen::Hidden;
      item.legend = "外構：撤去";
    } else {
      item.pen = Pen::Visible;
      if (w.status == "new") item.width = 0.35;
      item.legend = w.status == "new" ? "外構：新設" : "外構：既存";
    }
    view.items.push_back(std::move(item));
  };
  // The sheet looks for a clear place near the point itself and leads back to it.
  const auto mark = [&](const std::string& text, const gp_Pnt2d& target, bool area = false) {
    draw::View::BracingMark m;
    m.at = target, m.text = text, m.height = size;
    m.target = target;
    m.area = area;
    view.bracingMarks.push_back(std::move(m));
  };
  const auto arrow = [&](const gp_Pnt2d& from, const gp_Pnt2d& to) {
    gp_Vec2d back(to, from);
    if (back.Magnitude() < 1.0) return;
    back.Normalize();
    const gp_Vec2d side(-back.Y(), back.X());
    for (const auto& [a, b] : {std::pair{from, to}, std::pair{to, to.Translated(back * (2.0 * sp) + side * (0.7 * sp))},
                               std::pair{to, to.Translated(back * (2.0 * sp) - side * (0.7 * sp))}}) {
      Item l = segmentOf(Pen::Visible, a, b);
      l.legend = "表面の水の流れる向き（矢の先が低い）";
      view.items.push_back(std::move(l));
    }
  };

  // Lane refcompare5: a dimension beside what it measures, 4 mm of paper off, on the side where its line meets no building and
  // no other surface; none when both are taken or it is too short for its value.
  const auto dimensionBeside = [&](const gp_Pnt2d& a, const gp_Pnt2d& b, const std::vector<gp_Vec2d>& sides, bool surfaces = true) {
    if (a.Distance(b) < 8.0 * sp) return false;
    for (const gp_Vec2d& side : sides) {
      bool clear = true;
      for (double off : {2.0, 4.0, 6.5})
        for (int k = 0; k <= 8 && clear; ++k) {
          const gp_Pnt2d at = gp_Pnt2d(a.XY() + (b.XY() - a.XY()) * (k / 8.0)).Translated(side * (off * sp));
          clear = std::none_of(solid.begin(), solid.end(), [&](const Loop& l) { return insideLoop(l, at); });
          for (std::size_t j = 0; surfaces && j < loops.size() && clear; ++j)
            clear = !(exteriorKindIsArea(works.works[j].kind) && loops[j].size() > 2 && insideLoop(loops[j], at));
        }
      if (!clear) continue;
      draw::DimensionMark d;
      d.a = a, d.b = b, d.offset = side * (4.0 * sp), d.text = mm(a.Distance(b));
      view.dimensions.push_back(std::move(d));
      return true;
    }
    return false;
  };

  for (std::size_t i = 0; i < works.works.size(); ++i) {
    const ExteriorWork& w = works.works[i];
    const Loop& loop = loops[i];
    const std::string words = names[i] + " " + exteriorKindName(w.kind) + (w.status == "existing" ? "（既存）" : w.status == "remove" ? "（撤去）" : "");
    if (w.kind == "tree") {
      // The crown's circle and the trunk's cross; no spread given: a sign of 3 mm on paper.
      for (const gp_Pnt2d& c : loop) {
        const double r = w.spreadMm > 0 ? w.spreadMm / 2 : 1.5 * sp;
        Item circle;
        circle.kind = Item::Kind::Arc;
        circle.centre = c;
        circle.radius = r;
        circle.sweep = 2 * M_PI;
        put(circle, w);
        const double h = 0.7 * sp;
        put(segmentOf(Pen::Visible, c.Translated(gp_Vec2d(-h, 0)), c.Translated(gp_Vec2d(h, 0))), w);
        put(segmentOf(Pen::Visible, c.Translated(gp_Vec2d(0, -h)), c.Translated(gp_Vec2d(0, h))), w);
        mark(words, c.Translated(gp_Vec2d(0.7 * r, 0.7 * r)));
      }
      continue;
    }
    if (w.kind == "gate") {
      // The leaf's line between its two ends (the posts' faces), an end mark at each; which way it opens is not given.
      put(segmentOf(Pen::Visible, loop[0], loop[1]), w);
      const gp_Vec2d along(loop[0], loop[1]);
      if (along.Magnitude() < 1.0) continue;
      const gp_Vec2d side(-along.Y() / along.Magnitude(), along.X() / along.Magnitude());
      for (const gp_Pnt2d& e : loop) put(segmentOf(Pen::Visible, e.Translated(side * (0.8 * sp)), e.Translated(-side * (0.8 * sp))), w);
      const gp_Pnt2d mid((loop[0].XY() + loop[1].XY()) / 2);
      if (w.status == "new") dimensionBeside(loop[0], loop[1], {side, -side}, false);  // over a way's pattern too
      mark(words + " " + exteriorSizeText(w), mid);
      continue;
    }
    if (w.kind == "gate_post") {
      const bool outline = loop.size() > 3 && loop.front().Distance(loop.back()) < 1.0;
      Item line;
      line.kind = Item::Kind::Polyline;
      line.closed = outline;
      line.points = loop;
      if (outline) line.points.pop_back();
      if (!outline && w.thicknessMm > 0) {
        const auto left = offsetFenceLine(w.points, w.thicknessMm / 2), right = offsetFenceLine(w.points, -w.thicknessMm / 2);
        line.points.clear();
        for (const auto& p : left) line.points.push_back(uv(p[0], p[1]));
        for (auto p = right.rbegin(); p != right.rend(); ++p) line.points.push_back(uv((*p)[0], (*p)[1]));
        line.closed = true;
      }
      const gp_Pnt2d mid((loop[0].XY() + loop[1].XY()) / 2);
      put(std::move(line), w);
      mark(words, mid);
      continue;
    }
    // The surfaces.
    Item line;
    line.kind = Item::Kind::Polyline;
    line.closed = true;
    line.points = loop;
    put(std::move(line), w);
    std::vector<Loop> bare = solid;
    for (std::size_t k = 0; k < works.works.size(); ++k)  // a smaller one on this one is drawn as its own
      if (k != i && exteriorKindIsArea(works.works[k].kind) && !exteriorKindIsStructure(works.works[k].kind) && works.works[k].status != "remove" &&
          (loopArea(loops[k]) < loopArea(loop) || (loopArea(loops[k]) == loopArea(loop) && k > i)))
        bare.push_back(loops[k]);
    if (exteriorKindIsStructure(w.kind)) {  // lane exterior3: a roof over the ground: its two diagonals; what lies under it is seen
      for (std::size_t k = 0; loop.size() == 4 && k < 2; ++k) put(segmentOf(Pen::Visible, loop[k], loop[k + 2]), w), view.items.back().width = 0.13;
    } else if (w.status != "remove" && w.kind != "parking") {
      double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
      for (const gp_Pnt2d& p : loop) u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
      const auto pattern = [&](const gp_Pnt2d& from, const gp_Vec2d& d) {
        for (const auto& [a, b] : partsInside(loop, bare, from, d)) {
          Item l = segmentOf(Pen::Visible, a, b);
          l.legend = std::string(draw::kFloorPatternLegend) + exteriorKindName(w.kind);
          l.rgb = 0x9A9A9A;
          l.width = 0.09;
          view.items.push_back(std::move(l));
        }
      };
      if (w.kind == "approach")  // square, 4 mm on paper: a paved way (its finish is in the 外構表, not a tile's joints)
      {
        for (double u = u0 + 4.0 * sp; u < u1; u += 4.0 * sp) pattern(gp_Pnt2d(u, v0 - 1), gp_Vec2d(0, 1));
        for (double v = v0 + 4.0 * sp; v < v1; v += 4.0 * sp) pattern(gp_Pnt2d(u0 - 1, v), gp_Vec2d(1, 0));
      } else {  // 45°: 舗装 one way 3 mm apart, 植栽帯 both ways 2 mm apart
        const bool planting = w.kind == "planting";
        const double gap = (planting ? 2.0 : 3.0) * std::sqrt(2.0) * sp;
        for (double c = u0 - (v1 - v0) + gap / 2; c < u1; c += gap) pattern(gp_Pnt2d(c, v0), gp_Vec2d(1, 1));
        if (planting)
          for (double c = u0 + gap / 2; c < u1 + (v1 - v0); c += gap) pattern(gp_Pnt2d(c, v0), gp_Vec2d(-1, 1));
      }
    }
    const gp_Pnt2d mid = middleOf(loop, bare);
    mark(words + ((w.kind == "parking" || w.kind == "carport") && w.cars > 0 ? "（" + std::to_string(w.cars) + " 台）" : ""), mid, true);
    // Lane exterior3: a カーポート over a 駐車スペース: two sets of sizes one on the other; the 外構表 gives its own.
    const bool over = exteriorKindIsStructure(w.kind) && std::any_of(works.works.begin(), works.works.end(), [&](const ExteriorWork& o) {
      const Loop& l = loops[static_cast<std::size_t>(&o - works.works.data())];
      return exteriorKindIsPaved(o.kind) && l.size() > 2 && insideLoop(l, gp_Pnt2d((loop[0].XY() + loop[loop.size() / 2].XY()) / 2));
    });
    if (over) continue;
    if (w.status == "new" && loop.size() == 4 && exteriorSizeText(w).find("×") != std::string::npos) {
      // A rectangle's two sizes, inside it.
      gp_Pnt2d centre((loop[0].XY() + loop[2].XY()) / 2);
      for (int k = 0; k < 2; ++k) {
        const gp_Pnt2d a = loop[k], b = loop[k + 1], m((a.XY() + b.XY()) / 2);
        gp_Vec2d in(m, centre);
        if (in.Magnitude() < 6.0 * sp) continue;  // too thin for a value inside: the 外構表 gives it
        in.Normalize();
        draw::DimensionMark d;
        d.a = a, d.b = b, d.offset = in * (4.0 * sp), d.text = mm(a.Distance(b));
        view.dimensions.push_back(std::move(d));
      }
    } else if (w.status == "new" && (w.kind == "parking" || w.kind == "approach")) {
      // Lane refcompare5: any other shape's overall sizes, along its longest side and across it.
      gp_Vec2d along(1, 0);
      double longest = 0;
      for (std::size_t k = 0; k < loop.size(); ++k)
        if (const gp_Vec2d e(loop[k], loop[(k + 1) % loop.size()]); e.Magnitude() > longest) longest = e.Magnitude(), along = e;
      if (longest > 1.0) {
        along.Normalize();
        const gp_Vec2d across(-along.Y(), along.X());
        double s0 = 1e300, t0 = 1e300, s1 = -1e300, t1 = -1e300;
        for (const gp_Pnt2d& p : loop) {
          const gp_Vec2d v(p.XY());
          s0 = std::min(s0, v.Dot(along)), s1 = std::max(s1, v.Dot(along)), t0 = std::min(t0, v.Dot(across)), t1 = std::max(t1, v.Dot(across));
        }
        const auto corner = [&](double s, double t) { return gp_Pnt2d((along * s + across * t).XY()); };
        if (!dimensionBeside(corner(s0, t0), corner(s1, t0), {-across})) dimensionBeside(corner(s0, t1), corner(s1, t1), {across});
        if (!dimensionBeside(corner(s1, t0), corner(s1, t1), {along})) dimensionBeside(corner(s0, t0), corner(s0, t1), {-along});
      }
    }
    if (w.fall) {
      const gp_Pnt2d a = uv((*w.fall)[0], (*w.fall)[1]), b = uv((*w.fall)[2], (*w.fall)[3]);
      arrow(a, b);
      gp_Vec2d side(b.Y() - a.Y(), a.X() - b.X());
      if (side.Magnitude() > 1.0) side.Normalize();
      if (!w.slope.empty()) mark(w.slope, gp_Pnt2d((a.XY() + b.XY()) / 2));
    }
  }
  bool existing = false, planned = false;
  for (const ExteriorHeight& h : works.heights) {
    const gp_Pnt2d c = uv(h.at[0], h.at[1]);
    const double r = 0.6 * sp;
    Item dot;
    dot.kind = Item::Kind::Arc;
    dot.pen = Pen::Visible;
    dot.centre = c;
    dot.radius = r;
    dot.sweep = 2 * M_PI;
    view.items.push_back(dot);
    std::string text = heightText(h.heightMm);
    if (h.existing) text = "(" + text + ")";
    if (!h.name.empty()) text = h.name + " " + text;
    (h.existing ? existing : planned) = true;
    mark(text, c);
  }
  // Lane detailrest2: the ground's fall between each height and the one nearest to it (計画高 with 計画高, 現況 with 現況): an arrow
  // to the lower, with the fall their heights give. Not through the building, nor on a surface whose own fall is given.
  bool fallen = false, asked = false;
  {
    std::vector<gp_Pnt2d> taken;  // lane exterior3: the arrow beside a symbol, not through it
    for (const ExteriorDevice& d : exteriorDevices(document)) taken.push_back(uv(d.at.X(), d.at.Y()));
    for (const DrainagePoint& p : siteDrainageOf(document).points) taken.push_back(uv(p.at[0], p.at[1]));
    for (const ExteriorGroundFall& f : exteriorGroundFalls(document)) {
      if (f.level() || f.step()) continue;  // (lane codereview14: a wall or a step between, no slope: 「1/0」)
      const ExteriorHeight &high = works.heights[f.high], &low = works.heights[f.low];
      const gp_Pnt2d a = uv(high.at[0], high.at[1]), b = uv(low.at[0], low.at[1]);
      const double run = f.runMm, drop = f.dropMm;
      gp_Pnt2d middle((a.XY() + b.XY()) / 2);
      const double reach = std::min(0.3 * run, 6.0 * sp) + 2.5 * sp;
      for (const double t : {0.5, 0.35, 0.65, 0.25, 0.75}) {
        const gp_Pnt2d m(a.XY() * (1 - t) + b.XY() * t);
        const gp_Vec2d d(gp_Dir2d(b.X() - a.X(), b.Y() - a.Y()));
        if (std::any_of(taken.begin(), taken.end(), [&](const gp_Pnt2d& p) { return std::abs(gp_Vec2d(m, p).Dot(d)) < reach && std::abs(gp_Vec2d(m, p).Crossed(d)) < 2.5 * sp; })) continue;
        middle = m;
        break;
      }
      bool own = false;  // a surface there with the fall a person drew
      for (std::size_t k = 0; k < works.works.size(); ++k)
        own = own || (works.works[k].fall && loops[k].size() > 2 && insideLoop(loops[k], middle));
      if (own && !f.asked) continue;
      const gp_Vec2d half = gp_Vec2d(a, b) * (std::min(0.3, 6.0 * sp / run));
      if (2 * half.Magnitude() >= 3.0 * sp) arrow(middle.Translated(-half), middle.Translated(half));  // (shorter: its fall in words)
      mark("1/" + std::to_string(std::llround(run / drop)), middle);
      fallen = true, asked = asked || f.asked;
    }
  }

  // Lane refcompare4: the services' things outside the building (the meters, the taps, the heater, the outdoor units), so that
  // they are seen with the parking, the fences and the ways round the house.
  {
    std::vector<std::string> shown;
    // Lane drawreview5 (例題J・K: the 室外機 a quarter turn round, across the wall): each the way it faces, as on the services'
    // plans (LightingDrawing.cpp, Drawing.cpp), with their own way for one that has none.
    std::map<ObjectId, std::optional<gp_Dir>> fronts;
    for (const LightDevice& l : lightDevicesIn(document)) fronts[l.id] = l.front;
    for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
      static const std::vector<std::pair<const char*, const char*>> kinds{
          {"water_meter", "水道メーター"}, {"gas_meter", "ガスメーター"}, {"power_meter", "電力量計"}, {"service_point", "受電点"},
          {"water_heater", "給湯機"}, {"ac_outdoor", "エアコン室外機"}};
      const auto kind = std::find_if(kinds.begin(), kinds.end(), [&](const auto& k) { return d.kind == k.first; });
      if (kind == kinds.end()) continue;
      const gp_Pnt2d at = uv(d.position.X(), d.position.Y());
      if (std::any_of(solid.begin(), solid.end(), [&](const Loop& l) { return insideLoop(l, at); })) continue;
      const auto light = fronts.find(d.id);
      const std::optional<gp_Dir> faces = light != fronts.end() ? light->second : d.airflow;
      gp_Vec2d way = light != fronts.end() ? gp_Vec2d(0, 1) : gp_Vec2d(1, 0);
      if (faces) {
        const gp_Vec2d on(gp_Vec(*faces).Dot(gp_Vec(xd)), gp_Vec(*faces).Dot(gp_Vec(yd)));
        if (on.Magnitude() > 1e-9) way = on;
      }
      std::vector<Item> drawn = draw::deviceSymbol(d.kind, at, way, sp);
      if (drawn.empty()) {  // no symbol of the services' plans: a box of 3 × 1.6 mm, crossed
        const gp_Pnt2d a(at.X() - 1.5 * sp, at.Y() - 0.8 * sp), b(at.X() + 1.5 * sp, at.Y() - 0.8 * sp), c(at.X() + 1.5 * sp, at.Y() + 0.8 * sp), e(at.X() - 1.5 * sp, at.Y() + 0.8 * sp);
        for (const auto& [p, q] : {std::pair{a, b}, std::pair{b, c}, std::pair{c, e}, std::pair{e, a}, std::pair{a, c}}) drawn.push_back(segmentOf(Pen::Visible, p, q));
      }
      for (Item& i : drawn) {
        // Lane drawreview5 (例題K): two units side by side: the word in the second would lie over the first's; each has its mark.
        if (i.kind == Item::Kind::Text && !i.points.empty() && std::any_of(view.items.begin(), view.items.end(), [&](const Item& e) {
              return e.kind == Item::Kind::Text && e.text == i.text && !e.points.empty() && e.points[0].Distance(i.points[0]) < 10.0 * sp;
            }))
          continue;
        view.items.push_back(std::move(i));
      }
      mark(kind->second, at);
      if (std::find(shown.begin(), shown.end(), kind->second) == shown.end()) shown.push_back(kind->second);
    }
    if (addExteriorDevices(document, spec, view)) notes.push_back("設1・設2…：外の設備（門灯・表札・水栓など）。高さ・品番・回路は「" + std::string(kExteriorDeviceTitle) + "」");  // lane exterior3
    if (!shown.empty()) notes.push_back("設備の印（メーター・給湯機・室外機）は置いた位置。大きさは製品図による");
  }

  // What the drawing says in words.
  const std::string datum = site->ground && !site->ground->datum.empty() ? site->ground->datum : std::string("図面の ±0");
  // Lane refcompare5: the point on the ground the heights are from: a person must find it.
  notes.push_back("高さの基準点（±0）：" + (site->ground && !site->ground->datum.empty() ? site->ground->datum : std::string("未入力")));
  if (planned || existing)
    notes.push_back("○と数字：" + std::string(planned ? "計画高" : "") + (existing ? std::string(planned ? "、" : "") + "( ) は現況の高さ" : "") + "（" + datum + "からの高さ m）");
  else
    notes.push_back("計画高：未入力");
  if (fallen) notes.push_back(std::string("地面の矢印と 1/n：近い 2 点の高さの差と距離から出した勾配（矢の先が低い。人が入れた勾配ではない）。") + (asked ? std::string("人が選んだ 2 点の分も。") : std::string()) + "数は「" + kExteriorGroundTitle + "」");
  if (const auto sections = exteriorSectionSheets(document); !sections.empty())
    notes.push_back(sections.front().name == kExteriorSectionTitle ? "塀・門の断面は「" + sections.front().name + "」" : "塀・門・擁壁の断面は「" + sections.front().name + "」");
  if (const auto paved = exteriorPavingSheets(document); !paved.empty()) notes.push_back("舗装の断面は「" + paved.front().name + "」");  // lane exterior3
  if (std::any_of(works.works.begin(), works.works.end(), [](const ExteriorWork& w) { return exteriorKindIsStructure(w.kind); }))
    notes.push_back(std::string("対角線の四角：カーポート・物置など。") + kExteriorBuildingWords + "。申請の図には入れていない");
  std::string none, open;
  const auto join = [](std::string& to, const std::string& more) { to += (to.empty() ? "" : "・") + more; };
  for (const auto& [code, name] : exteriorKinds()) {
    if (std::any_of(works.works.begin(), works.works.end(), [&](const ExteriorWork& w) { return w.kind == code; })) continue;
    const bool checked = std::count(works.none.begin(), works.none.end(), code) > 0;
    if (checked || !exteriorKindOnlyWhenPlanned(code)) join(checked ? none : open, name);
  }
  const SiteFences fences = siteFencesOf(document);
  if (fences.fences.empty()) join(fences.none ? none : open, "塀");
  if (!none.empty()) notes.push_back("なし：" + none);
  if (!open.empty()) notes.push_back("未入力：" + open + "（有るか無いかが決まっていません）");
  const SiteDrainage drainage = siteDrainageOf(document);
  if (hasBasins(drainage))
    notes.push_back((hasBasinSizes(drainage) ? "ますの深さは地盤面から（mm）、管底は ±0 から（m）。位置・大きさ・ふたは「" : "未入力：ますの大きさ・深さ・天端と管底の高さ・ふた。位置は「") + std::string(kExteriorBasinTitle) + "」");
  if (!works.works.empty()) notes.push_back("符号（門1・駐1 など）の仕上げと大きさは外構表");
  if (!works.source.empty()) notes.push_back("外構の根拠：" + works.source);
  notes.push_back("敷地の寸法・建物の位置・道路は配置図");
}
}  // namespace sbr::doc
