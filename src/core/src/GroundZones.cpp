// A4-1 (docs/lanes/ground-zones.md): the ground level per part within 3 m (建築基準法施行令 第2条第2項, read on
// e-Gov 2026-12-01). The parts are the designer's: spans of the measured contact perimeter, each from a point to a
// point in the measured points' order. Each edge's height is a straight line between its points (docs/288), so
// a span's ends get their heights from that line, and a part's level is sum(L x h) / sum(L) over its own spans.
#include "sbr/doc/GroundLevel.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <sstream>

namespace sbr::doc {
namespace {

constexpr double kOnPerimeterMm = 1.0;  // a point the designer gives counts as on the perimeter within 1 mm
constexpr double kJoinMm = 1.0;         // spans meet when their ends are within 1 mm along the perimeter

struct Perimeter {
  std::vector<gp_Pnt> vertices;
  std::vector<double> lengths, starts;  // per edge i (P(i+1) to the next): its length and where it starts
  double total = 0.0;
  explicit Perimeter(const std::vector<gp_Pnt>& v) : vertices(v) {
    const std::size_t n = v.size();
    for (std::size_t i = 0; i < n; ++i) {
      const std::size_t j = (i + 1) % n;
      starts.push_back(total);
      lengths.push_back(std::hypot(v[j].X() - v[i].X(), v[j].Y() - v[i].Y()));
      total += lengths.back();
    }
  }
  // Where (x, y) is along the perimeter (0 at P1), when within kOnPerimeterMm of it.
  std::optional<double> locate(double x, double y) const {
    std::optional<double> best;
    double bestDistance = kOnPerimeterMm;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
      const gp_Pnt& a = vertices[i];
      const gp_Pnt& b = vertices[(i + 1) % vertices.size()];
      const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), l2 = dx * dx + dy * dy;
      if (l2 <= 0) continue;
      const double t = std::clamp(((x - a.X()) * dx + (y - a.Y()) * dy) / l2, 0.0, 1.0);
      const double d = std::hypot(a.X() + t * dx - x, a.Y() + t * dy - y);
      if (d <= bestDistance) {
        bestDistance = d;
        double s = starts[i] + t * lengths[i];
        if (s >= total - 1e-9) s = 0.0;
        best = s;
      }
    }
    return best;
  }
  std::array<double, 2> pointAt(double s) const {
    s = std::fmod(std::fmod(s, total) + total, total);
    const std::size_t i = edgeAt(s);
    const gp_Pnt& a = vertices[i];
    const gp_Pnt& b = vertices[(i + 1) % vertices.size()];
    const double t = lengths[i] > 0 ? (s - starts[i]) / lengths[i] : 0.0;
    return {a.X() + t * (b.X() - a.X()), a.Y() + t * (b.Y() - a.Y())};
  }
  std::size_t edgeAt(double s) const {
    std::size_t i = 0;
    while (i + 1 < starts.size() && starts[i + 1] <= s) ++i;
    return i;
  }
  std::string label(double s) const {
    s = std::fmod(std::fmod(s, total) + total, total);
    if (total - s <= 0.5) s = 0.0;
    std::size_t i = edgeAt(s);
    double offset = s - starts[i];
    if (lengths[i] - offset <= 0.5) {
      i = (i + 1) % vertices.size();
      offset = 0.0;
    }
    std::string out = "P" + std::to_string(i + 1);
    if (offset > 0.5) {
      char buf[48];
      const double rounded = std::round(offset);
      if (std::abs(offset - rounded) < 0.05) std::snprintf(buf, sizeof buf, "+%.0f", rounded);
      else std::snprintf(buf, sizeof buf, "+%.1f", offset);
      out += buf;
    }
    return out;
  }
};

std::string trim(std::string s) {
  const auto space = [](unsigned char c) { return std::isspace(c) != 0; };
  while (!s.empty() && space(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
  while (!s.empty() && space(static_cast<unsigned char>(s.back()))) s.pop_back();
  return s;
}

bool parseNumber(const std::string& text, double& out) {
  const std::string t = trim(text);
  if (t.empty()) return false;
  char* end = nullptr;
  out = std::strtod(t.c_str(), &end);
  return end && *end == '\0' && std::isfinite(out);
}

std::string metres3(double mm) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.3f", mm / 1000.0);
  return buf;
}

std::string signedMetres(double mm) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%+.3f m", mm / 1000.0);
  return buf;
}

// Full-width forms a Japanese keyboard gives: "：" "，" "＞" "；" "（" "）" "＋" "－" and digits.
std::string halfWidth(const std::string& text) {
  static const std::pair<const char*, const char*> pairs[] = {
      {"：", ":"}, {"，", ","}, {"、", ","}, {"＞", ">"}, {"；", ";"}, {"（", "("}, {"）", ")"}, {"＋", "+"},
      {"－", "-"}, {"Ｐ", "P"}, {"０", "0"}, {"１", "1"}, {"２", "2"}, {"３", "3"}, {"４", "4"}, {"５", "5"},
      {"６", "6"}, {"７", "7"}, {"８", "8"}, {"９", "9"}, {"．", "."}, {"→", ">"}};
  std::string out = text;
  for (const auto& [from, to] : pairs)
    for (std::size_t at = out.find(from); at != std::string::npos; at = out.find(from, at + std::strlen(to)))
      out.replace(at, std::strlen(from), to);
  return out;
}

}  // namespace

Result<std::array<double, 2>> groundZonePoint(const std::vector<gp_Pnt>& vertices, const std::string& input) {
  using R = Result<std::array<double, 2>>;
  const std::string text = trim(halfWidth(input));
  if (vertices.size() < 3) return R::failure("接地外周の測点がありません");
  const Perimeter perimeter(vertices);
  if (!text.empty() && (text[0] == 'P' || text[0] == 'p')) {
    const std::size_t plus = text.find('+');
    const std::string index = trim(text.substr(1, plus == std::string::npos ? std::string::npos : plus - 1));
    double number = 0.0, offset = 0.0;
    if (!parseNumber(index, number) || number != std::floor(number) || number < 1 ||
        number > static_cast<double>(vertices.size()))
      return R::failure("区分の点「" + input + "」：P1〜P" + std::to_string(vertices.size()) + " の測点を指定してください");
    const std::size_t i = static_cast<std::size_t>(number) - 1;
    if (plus != std::string::npos && (!parseNumber(text.substr(plus + 1), offset) || offset < 0))
      return R::failure("区分の点「" + input + "」：P の後の + には次の測点へ向かう長さ（mm）を入れてください");
    if (offset > perimeter.lengths[i] + kOnPerimeterMm)
      return R::failure("区分の点「" + input + "」：P" + std::to_string(i + 1) + " から次の測点までの長さ " +
                        std::to_string(static_cast<long long>(std::llround(perimeter.lengths[i]))) + " mm を超えています");
    return perimeter.pointAt(perimeter.starts[i] + std::min(offset, perimeter.lengths[i]));
  }
  std::string inner = text;
  if (!inner.empty() && inner.front() == '(' && inner.back() == ')') inner = inner.substr(1, inner.size() - 2);
  const std::size_t comma = inner.find(',');
  double x = 0.0, y = 0.0;
  if (comma == std::string::npos || !parseNumber(inner.substr(0, comma), x) || !parseNumber(inner.substr(comma + 1), y))
    return R::failure("区分の点「" + input + "」：P3・P2+3000（mm）・(X, Y)（mm）のどれかで入れてください");
  if (!perimeter.locate(x, y)) return R::failure("区分の点「" + input + "」が接地外周の上にありません（1 mm 以内）");
  return std::array<double, 2>{x, y};
}

std::string groundZonePointLabel(const std::vector<gp_Pnt>& vertices, double x, double y) {
  if (vertices.size() < 3) return {};
  const Perimeter perimeter(vertices);
  const auto s = perimeter.locate(x, y);
  return s ? perimeter.label(*s) : std::string();
}

Result<std::vector<GroundZoneResult>> groundZones(const SiteGroundReport& report, const std::vector<SiteGroundZone>& zones) {
  using R = Result<std::vector<GroundZoneResult>>;
  const Perimeter perimeter(report.vertices);
  const std::size_t n = report.vertices.size();
  if (n < 3 || report.heightsMm.size() != n || !(perimeter.total > 0)) return R::failure("接地外周の測点がありません");
  if (zones.size() < 2) return R::failure("区分は 2 つ以上入れてください（1 つなら全体の地盤面と同じです）");
  const auto heightAt = [&](double s) {
    s = std::fmod(std::fmod(s, perimeter.total) + perimeter.total, perimeter.total);
    const std::size_t i = perimeter.edgeAt(s);
    const double t = perimeter.lengths[i] > 0 ? (s - perimeter.starts[i]) / perimeter.lengths[i] : 0.0;
    return report.heightsMm[i] + t * (report.heightsMm[(i + 1) % n] - report.heightsMm[i]);
  };
  std::vector<GroundZoneResult> out;
  std::vector<std::pair<double, double>> covered;  // [from, to) along the perimeter, within [0, total]
  std::set<std::string> names;
  for (const SiteGroundZone& zone : zones) {
    GroundZoneResult r;
    r.name = trim(zone.name);
    if (r.name.empty()) return R::failure("区分の名前を入れてください");
    if (!names.insert(r.name).second) return R::failure("区分の名前「" + r.name + "」が重なっています");
    if (zone.spans.empty()) return R::failure("区分「" + r.name + "」に接地外周の範囲がありません");
    bool first = true;
    for (const auto& span : zone.spans) {
      const auto from = perimeter.locate(span[0], span[1]);
      const auto to = perimeter.locate(span[2], span[3]);
      if (!from || !to) return R::failure("区分「" + r.name + "」の点が接地外周の上にありません（1 mm 以内）");
      double length = *to - *from;
      if (length <= kJoinMm) length += perimeter.total;
      if (length >= perimeter.total - kJoinMm)
        return R::failure("区分「" + r.name + "」の範囲が接地外周の全部です。区分の始めと終わりを別の点にしてください");
      r.spans.push_back(perimeter.label(*from) + "–" + perimeter.label(*to));
      const double end = *from + length;
      if (end <= perimeter.total) covered.push_back({*from, end});
      else {
        covered.push_back({*from, perimeter.total});
        covered.push_back({0.0, end - perimeter.total});
      }
      // The pieces: the span cut at the measured points it passes (edges taken twice round for the wrap).
      for (std::size_t k = 0; k < 2 * n; ++k) {
        const std::size_t i = k % n;
        const double start = perimeter.starts[i] + (k >= n ? perimeter.total : 0.0);
        const double a = std::max(start, *from), b = std::min(start + perimeter.lengths[i], end);
        if (b - a <= 1e-6) continue;
        GroundZoneSegment piece{perimeter.label(a), perimeter.label(b), b - a, heightAt(a), heightAt(b)};
        r.lengthMm += piece.lengthMm;
        r.weightedSumMm2 += piece.lengthMm * (piece.startMm / 2 + piece.endMm / 2);
        for (double h : {piece.startMm, piece.endMm}) {
          if (first || h < r.lowMm) r.lowMm = h;
          if (first || h > r.highMm) r.highMm = h;
          first = false;
        }
        r.segments.push_back(std::move(piece));
      }
    }
    r.state = r.rangeMm() > 3000.0 + 1e-6 ? "区分の高低差が 3 m を超える" : "算出";
    out.push_back(std::move(r));
  }
  std::sort(covered.begin(), covered.end());
  double at = 0.0;
  for (const auto& [from, to] : covered) {
    if (from > at + kJoinMm)
      return R::failure("どの区分にも入らない接地外周があります（" + perimeter.label(at) + "〜" + perimeter.label(from) +
                        "）。区分で接地外周を 1 周、重ならずに覆ってください");
    if (from < at - kJoinMm)
      return R::failure("区分が重なっています（" + perimeter.label(from) + "〜" + perimeter.label(std::min(at, to)) +
                        "）。区分で接地外周を 1 周、重ならずに覆ってください");
    at = std::max(at, to);
  }
  if (at < perimeter.total - kJoinMm)
    return R::failure("どの区分にも入らない接地外周があります（" + perimeter.label(at) + "〜" + perimeter.label(perimeter.total) +
                      "）。区分で接地外周を 1 周、重ならずに覆ってください");
  return out;
}

Result<std::vector<SiteGroundZone>> parseGroundZones(const std::vector<gp_Pnt>& vertices, const std::string& input) {
  using R = Result<std::vector<SiteGroundZone>>;
  std::vector<SiteGroundZone> out;
  std::istringstream lines(halfWidth(input));
  std::string line;
  int number = 0;
  while (std::getline(lines, line)) {
    ++number;
    line = trim(line);
    if (line.empty()) continue;
    const std::string where = std::to_string(number) + " 行目：";
    const std::size_t colon = line.find(':');
    if (colon == std::string::npos) return R::failure(where + "「名前: 始めの点 > 終わりの点」の形で入れてください");
    SiteGroundZone zone{trim(line.substr(0, colon)), {}};
    std::string rest = line.substr(colon + 1);
    std::size_t begin = 0;
    while (begin <= rest.size()) {
      const std::size_t semi = rest.find(';', begin);
      const std::string part = trim(rest.substr(begin, semi == std::string::npos ? std::string::npos : semi - begin));
      begin = semi == std::string::npos ? rest.size() + 1 : semi + 1;
      if (part.empty()) continue;
      const std::size_t arrow = part.find('>');
      if (arrow == std::string::npos) return R::failure(where + "範囲は「始めの点 > 終わりの点」の形で入れてください");
      const auto from = groundZonePoint(vertices, part.substr(0, arrow));
      if (!from) return R::failure(where + from.error());
      const auto to = groundZonePoint(vertices, part.substr(arrow + 1));
      if (!to) return R::failure(where + to.error());
      zone.spans.push_back({(*from)[0], (*from)[1], (*to)[0], (*to)[1]});
    }
    if (zone.spans.empty()) return R::failure(where + "接地外周の範囲を入れてください");
    out.push_back(std::move(zone));
  }
  return out;
}

std::string groundZonesText(const std::vector<gp_Pnt>& vertices, const std::vector<SiteGroundZone>& zones) {
  const auto point = [&](double x, double y) {
    const std::string label = groundZonePointLabel(vertices, x, y);
    if (!label.empty()) return label;
    char buf[96];
    std::snprintf(buf, sizeof buf, "(%.0f, %.0f)", x, y);
    return std::string(buf);
  };
  std::string out;
  for (const SiteGroundZone& zone : zones) {
    if (!out.empty()) out += "\n";
    out += zone.name + ":";
    bool first = true;
    for (const auto& span : zone.spans) {
      out += first ? " " : "; ";
      out += point(span[0], span[1]) + " > " + point(span[2], span[3]);
      first = false;
    }
  }
  return out;
}

// The parts' rows and notes in the 地盤面算出表 (after the edges and their total).
void appendGroundZoneRows(const GroundLevelStudy& study, draw::Table& t) {
  for (const GroundZoneResult& zone : study.zones) {
    for (const GroundZoneSegment& piece : zone.segments) {
      char area[64];
      const double average = (piece.startMm + piece.endMm) / 2.0;
      std::snprintf(area, sizeof area, "%.3f", piece.lengthMm * average / 1e6);
      t.rows.push_back({zone.name + "：" + piece.from + "–" + piece.to, metres3(piece.lengthMm), metres3(piece.startMm),
                        metres3(piece.endMm), metres3(average), area});
    }
    char sum[64];
    std::snprintf(sum, sizeof sum, "%.3f", zone.weightedSumMm2 / 1e6);
    t.rows.push_back({zone.name + " 計", metres3(zone.lengthMm), "", "", "", sum});
  }
  for (const GroundZoneResult& zone : study.zones) {
    std::string spans;
    for (const auto& s : zone.spans) spans += (spans.empty() ? "" : "・") + s;
    const std::string range = "高低差 " + metres3(zone.rangeMm()) + " m";
    if (zone.state == "算出") {
      char formula[256];
      std::snprintf(formula, sizeof formula, "Σ(L×h) ÷ ΣL ＝ %.3f ÷ %.3f ＝ ", zone.weightedSumMm2 / 1e6, zone.lengthMm / 1000.0);
      std::string line = "区分 " + zone.name + "：地盤面 ＝ " + formula + signedMetres(zone.levelMm()) + "（" + spans + "、" +
                         range + "、3 m 以内）";
      if (zone.levelZ) {
        char z[64];
        std::snprintf(z, sizeof z, "。モデルの高さ Z %.0f mm", *zone.levelZ);
        line += z;
      }
      t.notes.push_back(line);
    } else {
      t.notes.push_back("区分 " + zone.name + "：区分の高低差が 3 m を超える（" + spans + "、" + range +
                        "）。この区分の地盤面は算出していません。区分を見直してください");
    }
  }
  t.notes.push_back("区分（建物の部分の分け方）は設計者の入力。P2+3000 は P2 から次の測点へ 3000 mm の点で、高さは両端の測点の間の直線から。"
                    "区分の境（建物の内側の線）は周囲の地面と接する位置として長さに含めていません（含める扱いかは確認検査機関に確認）");
}

}  // namespace sbr::doc
