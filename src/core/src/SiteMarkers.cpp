// Lane refcompare2 (docs/lanes/refcompare2.md): see SiteMarkers.h.
#include "sbr/doc/SiteMarkers.h"

#include <cmath>
#include <cstdio>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr double kSamePoint = 10.0;  // mm: a survey's rounding

std::vector<gp_Pnt> outlinePoints(const Document& document) {
  const auto& site = document.settings().siteBoundary;
  if (!site) return {};
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  return geometry ? geometry->vertices : std::vector<gp_Pnt>{};
}
double apart(const gp_Pnt& p, double x, double y) { return std::hypot(p.X() - x, p.Y() - y); }
int pointAt(const std::vector<gp_Pnt>& points, double x, double y) {
  int best = -1;
  for (std::size_t i = 0; i < points.size(); ++i)
    if (apart(points[i], x, y) <= kSamePoint && (best < 0 || apart(points[i], x, y) < apart(points[best], x, y))) best = static_cast<int>(i);
  return best;
}
std::string trimmed(const std::string& s) {
  const auto first = s.find_first_not_of(" \t"), last = s.find_last_not_of(" \t");
  return first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
}
}  // namespace

const std::vector<std::pair<std::string, std::string>>& siteMarkerKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds = {
      {"concrete", "コンクリート杭"}, {"stone", "石杭"},  {"plastic", "プラスチック杭"}, {"metal", "金属標（プレート）"},
      {"nail", "金属鋲"},             {"carved", "刻印"}, {"none", "境界標なし"},         {"other", "その他"}};
  return kinds;
}
std::string siteMarkerLabel(const std::string& kind) {
  for (const auto& [key, label] : siteMarkerKinds())
    if (key == kind) return label;
  return {};
}

std::string SiteBoundaryRow::beyond() const {
  if (!road) return "隣地";
  std::string width = "未入力";
  if (roadWidthMm > 0) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f m", roadWidthMm / 1000.0);
    width = buf;
  }
  return (roadKind.empty() ? std::string("道路") : roadKind) + "　幅員 " + width;
}
std::string SiteBoundaryRow::markerWords() const {
  if (marker.empty()) return "未入力";
  if (marker == "other") return note;
  return siteMarkerLabel(marker) + (note.empty() ? "" : "（" + note + "）");
}

SiteBoundaryRows siteBoundaryRows(const Document& document) {
  SiteBoundaryRows out;
  const auto points = outlinePoints(document);
  if (points.size() < 3) return out;
  const auto geometry = document.siteBoundaryGeometry(document.settings().siteBoundary->outline);
  const auto roads = document.siteRoadEdges(*geometry);
  for (std::size_t i = 0; i < points.size(); ++i) {
    SiteBoundaryRow r;
    r.name = "K" + std::to_string(i + 1);
    r.at = points[i];
    r.next = points[(i + 1) % points.size()];
    r.lengthMm = apart(r.at, r.next.X(), r.next.Y());
    for (const auto& on : roads) {
      const auto same = [](const gp_Pnt& p, const gp_Pnt& q) { return apart(p, q.X(), q.Y()) < 1.0; };
      if (!on.road || !((same(r.at, on.edge[0]) && same(r.next, on.edge[1])) || (same(r.at, on.edge[1]) && same(r.next, on.edge[0])))) continue;
      r.road = true;
      r.roadKind = on.road->kind;
      r.roadWidthMm = on.road->widthMm;
    }
    out.rows.push_back(std::move(r));
  }
  const json kept = json::parse(document.settings().siteMarkers, nullptr, false);
  if (!kept.is_object()) return out;
  if (kept.contains("source") && kept.at("source").is_string()) out.source = kept.at("source").get<std::string>();
  for (const auto& p : kept.contains("points") && kept.at("points").is_array() ? kept.at("points") : json::array()) {
    if (!p.is_object() || !p.contains("at") || !p.at("at").is_array() || p.at("at").size() < 2 || !p.at("at")[0].is_number() ||
        !p.at("at")[1].is_number() || !p.contains("marker") || !p.at("marker").is_string() ||
        siteMarkerLabel(p.at("marker").get<std::string>()).empty() || (p.contains("note") && !p.at("note").is_string())) {
      ++out.unmatched;
      continue;
    }
    const int i = pointAt(points, p.at("at").at(0).get<double>(), p.at("at").at(1).get<double>());
    if (i < 0) {
      ++out.unmatched;
      continue;
    }
    out.rows[i].marker = p.at("marker").get<std::string>();
    out.rows[i].note = p.value("note", std::string());
  }
  return out;
}

Result<std::string> normalizeSiteMarkers(const Document& document, const std::string& text) {
  using R = Result<std::string>;
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return R::failure("境界標は {points, source} の形で入れます");
  for (const auto& [key, value] : j.items())
    if (key != "points" && key != "source") return R::failure("境界標に「" + key + "」という項目はありません");
  json out = json::object();
  if (j.contains("points") && !j.at("points").is_array()) return R::failure("points は配列で入れます");
  const json given = j.value("points", json::array());
  const auto points = outlinePoints(document);
  if (!given.empty() && points.size() < 3) return R::failure("先に敷地境界を登録します（境界標は、その輪郭の点に付けます）");
  std::set<int> seen;
  std::size_t n = 0;
  for (const auto& p : given) {
    const std::string at = "境界の点 " + std::to_string(++n) + "：";
    if (!p.is_object()) return R::failure(at + "各行は {point か at, marker, note} です");
    for (const auto& [key, value] : p.items())
      if (key != "point" && key != "at" && key != "marker" && key != "note") return R::failure(at + "「" + key + "」という項目はありません");
    int i = -1;
    if (p.contains("point")) {
      if (p.contains("at")) return R::failure(at + "点は point か at のどちらか 1 つで選びます");
      if (!p.at("point").is_number_integer() || p.at("point").get<long long>() < 1 ||
          p.at("point").get<long long>() > static_cast<long long>(points.size()))
        return R::failure(at + "point は 1〜" + std::to_string(points.size()) + "（K1〜K" + std::to_string(points.size()) + "）です");
      i = p.at("point").get<int>() - 1;
    } else {
      const json q = p.value("at", json());
      if (!q.is_array() || q.size() < 2 || !q[0].is_number() || !q[1].is_number()) return R::failure(at + "点は point（番号）か at [x, y]（mm）で選びます");
      i = pointAt(points, q[0].get<double>(), q[1].get<double>());
      if (i < 0) return R::failure(at + "その位置は、登録した敷地境界の点ではありません");
    }
    if (!seen.insert(i).second) return R::failure(at + "K" + std::to_string(i + 1) + " が 2 回あります");
    if (!p.contains("marker") || !p.at("marker").is_string() || siteMarkerLabel(p.at("marker").get<std::string>()).empty())
      return R::failure(at + "marker は concrete・stone・plastic・metal・nail・carved・none・other のどれかです");
    if (p.contains("note") && !p.at("note").is_string()) return R::failure(at + "備考は字で入れます");
    const std::string marker = p.at("marker").get<std::string>(), note = trimmed(p.value("note", std::string()));
    if (note.size() > 120 || note.find_first_of("\r\n") != std::string::npos) return R::failure(at + "備考は 1 行、40 字までです");
    if (marker == "other" && note.empty()) return R::failure(at + "「その他」は、何の標かを備考に入れます");
    json row{{"at", {points[i].X(), points[i].Y()}}, {"marker", marker}};
    if (!note.empty()) row["note"] = note;
    out["points"].push_back(std::move(row));
  }
  if (j.contains("source") && !j.at("source").is_null()) {
    if (!j.at("source").is_string()) return R::failure("確認資料は字で入れます");
    const std::string source = trimmed(j.at("source").get<std::string>());
    if (source.size() > 300 || source.find_first_of("\r\n") != std::string::npos) return R::failure("確認資料は 1 行で入れます");
    if (!source.empty()) out["source"] = source;
  }
  return out.dump();
}

std::string siteMarkersJson(const Document& document) {
  const SiteBoundaryRows b = siteBoundaryRows(document);
  json rows = json::array();
  int i = 0;
  for (const auto& r : b.rows) {
    json row{{"point", ++i}, {"name", r.name}, {"at", {r.at.X(), r.at.Y()}}, {"marker", r.marker}, {"marker_text", r.markerWords()},
             {"side_to_next", r.sideName()}, {"length_mm", r.lengthMm}, {"beyond", r.beyond()}};
    if (!r.note.empty()) row["note"] = r.note;
    rows.push_back(std::move(row));
  }
  return json{{"points", rows}, {"source", b.source}, {"unmatched", b.unmatched}}.dump();
}

}  // namespace sbr::doc
