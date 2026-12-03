#include "sbr/doc/VicinityMap.h"

#include <algorithm>
#include <cmath>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"

namespace sbr::doc {

namespace {
constexpr double kPi = 3.14159265358979323846;
}  // namespace

const std::vector<VicinityLayer>& vicinityLayers() {
  // docs/233: as listed on 国土地理院「地理院タイル一覧」 (read 2026-11-21).
  static const std::vector<VicinityLayer> layers = {
      {"std", "標準地図", "png"}, {"pale", "淡色地図", "png"}, {"seamlessphoto", "写真", "jpg"}};
  return layers;
}

std::optional<VicinityMap> vicinityMapOf(const Document& document) {
  const nlohmann::json j = nlohmann::json::parse(document.settings().vicinityMap, nullptr, false);
  if (!j.is_object() || !j.contains("lat") || !j.contains("lon")) return std::nullopt;
  VicinityMap map;
  map.lat = j.value("lat", 0.0);
  map.lon = j.value("lon", 0.0);
  map.zoom = j.value("zoom", 16);
  map.layer = j.value("layer", std::string("std"));
  if (j.contains("marks") && j.at("marks").is_array())  // docs/235
    for (const auto& m : j.at("marks"))
      if (m.is_object()) {
        VicinityMark mark{m.value("name", std::string()), m.value("lat", 0.0), m.value("lon", 0.0)};
        if (m.contains("lat2") && m.contains("lon2")) {  // A6-4: a road
          mark.road = true;
          mark.lat2 = m.value("lat2", 0.0);
          mark.lon2 = m.value("lon2", 0.0);
        }
        map.marks.push_back(std::move(mark));
      }
  if (!checkVicinityMap(map)) return std::nullopt;
  return map;
}

Status checkVicinityMap(const VicinityMap& map) {
  if (!std::isfinite(map.lat) || !std::isfinite(map.lon) || map.lat < 20 || map.lat > 46 || map.lon < 122 || map.lon > 154)
    return Status::failure("付近見取図の位置は、日本の緯度 20〜46 度・経度 122〜154 度の中で入れます");
  if (map.zoom < 14 || map.zoom > 18) return Status::failure("地図の拡大率（ズーム）は 14〜18 です");
  if (map.marks.size() > 20) return Status::failure("目標物は 20 個までです");
  for (const VicinityMark& m : map.marks) {
    if (m.name.empty() || m.name.size() > 120 || m.name.find_first_of("\r\n") != std::string::npos)
      return Status::failure("目標物の名前は 1 行・40 字までです");
    if (!std::isfinite(m.lat) || !std::isfinite(m.lon) || m.lat < 20 || m.lat > 46 || m.lon < 122 || m.lon > 154)
      return Status::failure("目標物「" + m.name + "」の位置は、日本の緯度 20〜46 度・経度 122〜154 度の中で入れます");
    if (m.road && (!std::isfinite(m.lat2) || !std::isfinite(m.lon2) || m.lat2 < 20 || m.lat2 > 46 || m.lon2 < 122 ||
                   m.lon2 > 154 || (m.lat2 == m.lat && m.lon2 == m.lon)))
      return Status::failure("道路「" + m.name + "」の 2 点目は、1 点目と違う日本の中の位置で入れます");
  }
  for (const VicinityLayer& l : vicinityLayers())
    if (l.key == map.layer) return Status::success();
  return Status::failure("地図の種類は std（標準地図）・pale（淡色地図）・seamlessphoto（写真）のどれかです");
}

VicinityTiles vicinityTiles(const VicinityMap& map, int cols, int rows) {
  VicinityTiles out;
  out.cols = cols;
  out.rows = rows;
  const double n = std::pow(2.0, map.zoom);
  const double lat = map.lat * kPi / 180.0;
  // Web Mercator, as the tiles are cut: tile coordinates of the site (fractions within a tile).
  const double tx = (map.lon + 180.0) / 360.0 * n;
  const double ty = (1.0 - std::asinh(std::tan(lat)) / kPi) / 2.0 * n;
  const int cx = static_cast<int>(std::floor(tx)), cy = static_cast<int>(std::floor(ty));
  const int x0 = cx - cols / 2, y0 = cy - rows / 2;
  std::string extension = "png";
  for (const VicinityLayer& l : vicinityLayers())
    if (l.key == map.layer) extension = l.extension;
  for (int r = 0; r < rows; ++r)
    for (int c = 0; c < cols; ++c) {
      VicinityTile t{map.zoom, x0 + c, y0 + r, {}};
      t.url = "https://cyberjapandata.gsi.go.jp/xyz/" + map.layer + "/" + std::to_string(t.z) + "/" + std::to_string(t.x) +
              "/" + std::to_string(t.y) + "." + extension;
      out.tiles.push_back(std::move(t));
    }
  out.siteX = (tx - x0) * 256.0;
  out.siteY = (ty - y0) * 256.0;
  out.metresPerPixel = 2 * kPi * 6378137.0 * std::cos(lat) / (256.0 * n);
  return out;
}

std::pair<double, double> vicinityOffset(const VicinityMap& map, double lat, double lon) {
  const double n = std::pow(2.0, map.zoom);
  const auto tile = [&](double la, double lo) {
    const double r = la * kPi / 180.0;
    return std::make_pair((lo + 180.0) / 360.0 * n, (1.0 - std::asinh(std::tan(r)) / kPi) / 2.0 * n);
  };
  const auto [sx, sy] = tile(map.lat, map.lon);
  const auto [px, py] = tile(lat, lon);
  const double mpp = 2 * kPi * 6378137.0 * std::cos(map.lat * kPi / 180.0) / (256.0 * n);
  return {(px - sx) * 256.0 * mpp * 1000.0, -(py - sy) * 256.0 * mpp * 1000.0};
}

VicinityMap vicinityMoved(const VicinityMap& map, double eastM, double northM) {
  // Web Mercator at the map's zoom, as vicinityOffset: metres to tile pixels, then back to degrees.
  const double n = std::pow(2.0, map.zoom);
  const double mpp = 2 * kPi * 6378137.0 * std::cos(map.lat * kPi / 180.0) / (256.0 * n);
  const double tx = (map.lon + 180.0) / 360.0 * n + eastM / mpp / 256.0;
  const double ty = (1.0 - std::asinh(std::tan(map.lat * kPi / 180.0)) / kPi) / 2.0 * n - northM / mpp / 256.0;
  VicinityMap out = map;
  out.lon = tx / n * 360.0 - 180.0;
  out.lat = std::atan(std::sinh(kPi * (1.0 - 2.0 * ty / n))) * 180.0 / kPi;
  return out;
}

std::vector<std::pair<double, double>> vicinitySiteOutline(const Document& document) {
  std::vector<std::pair<double, double>> out;
  const auto& settings = document.settings();
  if (!settings.siteBoundary || !settings.siteNorth) return out;
  const auto g = document.siteBoundaryGeometry(settings.siteBoundary->outline);
  if (!g || g->vertices.size() < 3) return out;
  const double a = std::remainder(settings.siteNorth->angle, 360.0) * kPi / 180.0;
  const double nx = std::sin(a), ny = std::cos(a), ex = std::cos(a), ey = -std::sin(a);
  double cx = 0.0, cy = 0.0;
  for (const gp_Pnt& v : g->vertices) {
    cx += v.X();
    cy += v.Y();
  }
  cx /= g->vertices.size();
  cy /= g->vertices.size();
  for (const gp_Pnt& v : g->vertices) {
    const double dx = v.X() - cx, dy = v.Y() - cy;
    out.push_back({dx * ex + dy * ey, dx * nx + dy * ny});
  }
  return out;
}

namespace {
// Characters, for the width a name takes on paper (as DrawingSheet: wide ones a height, others 0.6 of it).
double nameWidth(const std::string& s, double height) {
  double n = 0;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if ((c & 0xC0) == 0x80) continue;
    n += c >= 0xE0 ? 1.0 : 0.6;
  }
  return n * height;
}
bool overlaps(const VicinityBox& a, const VicinityBox& b) {
  return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
}
}  // namespace

VicinityMarksDrawn drawVicinityMarks(std::vector<draw::Item>& items, const VicinityMap& map, double x0, double x1,
                                     double y0, double y1, double scale, std::vector<VicinityBox> taken) {
  VicinityMarksDrawn out;
  constexpr double kHeight = 2.5;  // paper mm
  const double h = kHeight * scale, gap = 0.6 * scale;
  const auto inside = [&](const VicinityBox& b) { return b.x0 >= x0 && b.x1 <= x1 && b.y0 >= y0 && b.y1 <= y1; };
  const auto isFree = [&](const VicinityBox& b) {
    if (!inside(b)) return false;
    for (const VicinityBox& t : taken)
      if (overlaps(b, t)) return false;
    return true;
  };
  // Where each point mark is, first: every ring is taken before any name is put (a name never sits on a ring).
  struct Point {
    const VicinityMark* mark;
    double e, n;
  };
  std::vector<Point> points;
  std::vector<const VicinityMark*> roads;
  for (const VicinityMark& m : map.marks) {
    if (m.road) {
      roads.push_back(&m);
      continue;
    }
    const auto [e, n] = vicinityOffset(map, m.lat, m.lon);
    if (e < x0 || e > x1 || n < y0 || n > y1) {
      ++out.offMap;
      continue;
    }
    points.push_back({&m, e, n});
    const double r = 1.2 * scale;
    taken.push_back({e - r, n - r, e + r, n + r});
    draw::Item dot;
    dot.kind = draw::Item::Kind::Arc;
    dot.pen = draw::Pen::Visible;
    dot.centre = gp_Pnt2d(e, n);
    dot.radius = r;
    dot.sweep = 2 * kPi;
    items.push_back(dot);
  }
  for (const Point& p : points) {
    const double w = nameWidth(p.mark->name, kHeight) * scale;
    const double d = 2.5 * scale;  // from the ring's centre to the name
    struct Place {
      double x, y;
      int hAlign;
    };
    std::vector<Place> places;
    for (const double k : {1.0, 2.2, 3.6}) {
      const double s = d * k, v = (h / 2 + gap) * k + (k > 1 ? h / 2 : 0);
      places.push_back({p.e + s, p.n, 0});      // right
      places.push_back({p.e - s, p.n, 2});      // left
      places.push_back({p.e, p.n + v + h / 2, 1});  // above
      places.push_back({p.e, p.n - v - h / 2, 1});  // below
      places.push_back({p.e + s, p.n + v + h / 2, 0});
      places.push_back({p.e + s, p.n - v - h / 2, 0});
      places.push_back({p.e - s, p.n + v + h / 2, 2});
      places.push_back({p.e - s, p.n - v - h / 2, 2});
    }
    const auto boxOf = [&](const Place& at) {
      const double left = at.hAlign == 0 ? at.x : at.hAlign == 1 ? at.x - w / 2 : at.x - w;
      return VicinityBox{left - gap / 2, at.y - h / 2 - gap / 2, left + w + gap / 2, at.y + h / 2 + gap / 2};
    };
    std::size_t chosen = 0;
    while (chosen < places.size() && !isFree(boxOf(places[chosen]))) ++chosen;
    if (chosen == places.size()) {
      chosen = 0;
      ++out.crowded;
    } else if (chosen > 0) {
      ++out.moved;
    }
    taken.push_back(boxOf(places[chosen]));
    draw::Item name;
    name.kind = draw::Item::Kind::Text;
    name.pen = draw::Pen::Text;
    name.points = {gp_Pnt2d(places[chosen].x, places[chosen].y)};
    name.text = p.mark->name;
    name.height = kHeight;
    name.hAlign = places[chosen].hAlign;
    name.vAlign = 1;
    items.push_back(std::move(name));
  }
  // Roads: the name along the line between the two points, on the part of it inside the frame.
  for (const VicinityMark* m : roads) {
    auto [ea, na] = vicinityOffset(map, m->lat, m->lon);
    auto [eb, nb] = vicinityOffset(map, m->lat2, m->lon2);
    // Clip the segment to the frame (Liang-Barsky).
    double t0 = 0, t1 = 1;
    const double dx = eb - ea, dy = nb - na;
    bool off = false;
    for (const auto& [p, q] : {std::pair{-dx, ea - x0}, {dx, x1 - ea}, {-dy, na - y0}, {dy, y1 - na}}) {
      if (std::abs(p) < 1e-12) {
        if (q < 0) off = true;
        continue;
      }
      const double r = q / p;
      if (p < 0) t0 = std::max(t0, r);
      else t1 = std::min(t1, r);
    }
    if (off || t0 >= t1) {
      ++out.offMap;
      continue;
    }
    double angle = std::atan2(dy, dx);
    if (angle > kPi / 2 + 1e-9) angle -= kPi;  // read from the bottom or the right
    if (angle < -kPi / 2 + 1e-9) angle += kPi;
    const double w = nameWidth(m->name, kHeight) * scale;
    const double c = std::cos(angle), s = std::sin(angle);
    const auto boxAt = [&](double t) {
      const double px = ea + dx * t, py = na + dy * t;
      const double hw = std::abs(c) * w / 2 + std::abs(s) * h / 2 + gap / 2, hh = std::abs(s) * w / 2 + std::abs(c) * h / 2 + gap / 2;
      return VicinityBox{px - hw, py - hh, px + hw, py + hh};
    };
    const double mid = (t0 + t1) / 2, span = t1 - t0;
    std::vector<double> along{mid};
    for (const double f : {0.15, 0.3, 0.42})
      for (const double sign : {-1.0, 1.0}) along.push_back(mid + sign * f * span);
    std::size_t chosen = 0;
    while (chosen < along.size() && !isFree(boxAt(along[chosen]))) ++chosen;
    if (chosen == along.size()) {
      chosen = 0;
      ++out.crowded;
    } else if (chosen > 0) {
      ++out.moved;
    }
    taken.push_back(boxAt(along[chosen]));
    ++out.roads;
    draw::Item name;
    name.kind = draw::Item::Kind::Text;
    name.pen = draw::Pen::Text;
    name.points = {gp_Pnt2d(ea + dx * along[chosen], na + dy * along[chosen])};
    name.text = m->name;
    name.height = kHeight;
    name.angle = angle;
    name.hAlign = 1;
    name.vAlign = 1;
    items.push_back(std::move(name));
  }
  return out;
}

std::vector<std::string> vicinityAttribution(const std::string& layer) {
  std::string name = layer;
  for (const VicinityLayer& l : vicinityLayers())
    if (l.key == layer) name = l.name;
  std::vector<std::string> out = {"出典：国土地理院「地理院タイル」（" + name + "）https://maps.gsi.go.jp/development/ichiran.html",
                                  "地理院タイルに敷地の位置・方位を追記して掲載（国土地理院が作成したものではありません）"};
  if (layer == "std" || layer == "pale")
    out.push_back("この地理院タイルは基本測量成果（名称：電子地形図（タイル））です。図面として使う時の申請の要否は、"
                  "国土地理院「地図の利用手続」で確かめてください");
  return out;
}

}  // namespace sbr::doc
