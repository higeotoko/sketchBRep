// Lane wind1 (docs/lanes/wind1.md). Every number of the law here was read in: 令第87条 (e-Gov, 325CO0000000338_20261124);
// 告示1454号 第一 第2項 (Er, 粗度区分) in 令和2年国交告第1437号 (mlit 001381085.pdf, its only amendment); 第一 第3項 (Gf) and
// 第三 (Cf) in the text the 建築研究所 reprints (chapter6e.pdf, pp.165-174) beside the 建設省's draft (n041.pdf).
#include "sbr/doc/WindLoad.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <memory>
#include <tuple>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionAssist.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr const char* kKey = "wind_load";
constexpr double kPi = 3.14159265358979323846;
constexpr double kCell = 25.0;  // mm, as the 見付面積 estimate
constexpr double kWallFrom = 80.0;  // a face this steep or more is a wall
constexpr int kWall = -1;           // a face's class: a wall, or a roof's slope in tenths of a degree

double rounded(double v, int digits) {
  const double k = std::pow(10.0, digits);
  const double r = std::round(v * k) / k;
  return r == 0 ? 0.0 : r;
}
std::string number(double v, int digits) {
  char text[64];
  std::snprintf(text, sizeof text, "%.*f", digits, v);
  return text;
}
double lerp(double x, double x0, double y0, double x1, double y1) { return y0 + (y1 - y0) * (x - x0) / (x1 - x0); }

// The outline seen along an axis: per row of cells (from the lowest), how many cells show each class of face to the low
// side of the axis (the wind blowing to +) and to the high side; and each column's highest filled row.
struct AxisView {
  double z0 = 0.0;
  std::vector<std::map<int, int>> fromLow, fromHigh;
  std::vector<int> top;  // per column, -1: empty
};
struct Views {
  bool any = false, tooLarge = false;
  AxisView axis[2];  // along X, along Y
};

AxisView viewAlong(const construction::WindBodies& b, int along) {
  const int across = 1 - along;
  const double u0 = b.lo[across] - kCell, z0 = b.lo[2] - kCell;
  const int nu = std::max(1, static_cast<int>(std::ceil((b.hi[across] + kCell - u0) / kCell)));
  const int nz = std::max(1, static_cast<int>(std::ceil((b.hi[2] + kCell - z0) / kCell)));
  struct Hit {
    float depth;
    short face;
  };
  const std::size_t cells = static_cast<std::size_t>(nu) * nz;
  std::vector<Hit> low(cells, {std::numeric_limits<float>::max(), 0}), high(cells, {std::numeric_limits<float>::lowest(), 0});
  for (const auto& body : b.bodies)
    for (const auto& t : body.triangles) {
      double u[3], z[3], d[3];
      for (int i = 0; i < 3; ++i) u[i] = t[i].Coord(across + 1), z[i] = t[i].Z(), d[i] = t[i].Coord(along + 1);
      const double area = (u[1] - u[0]) * (z[2] - z[0]) - (z[1] - z[0]) * (u[2] - u[0]);
      if (std::abs(area) < 1e-9) continue;  // seen edge on
      // The plane d = d0 + pu (u - u0) + pz (z - z0). Seen from the low side its normal is (-1, pu, pz) in (d, u, z), from
      // the high side the opposite: whichever way the triangle winds, the face seen is turned to the one who looks.
      const double pu = ((d[1] - d[0]) * (z[2] - z[0]) - (d[2] - d[0]) * (z[1] - z[0])) / area;
      const double pz = ((u[1] - u[0]) * (d[2] - d[0]) - (u[2] - u[0]) * (d[1] - d[0])) / area;
      const double theta = std::acos(std::min(1.0, std::abs(pz) / std::sqrt(1 + pu * pu + pz * pz))) * 180 / kPi;
      const short slope = theta >= kWallFrom ? kWall : static_cast<short>(std::lround(theta * 10));
      const short lowFace = pz > 0 ? slope : kWall, highFace = pz < 0 ? slope : kWall;  // looking down: an underside, a wall
      const int i0 = std::max(0, static_cast<int>(std::floor((std::min({u[0], u[1], u[2]}) - u0) / kCell)));
      const int i1 = std::min(nu - 1, static_cast<int>(std::floor((std::max({u[0], u[1], u[2]}) - u0) / kCell)));
      const int j0 = std::max(0, static_cast<int>(std::floor((std::min({z[0], z[1], z[2]}) - z0) / kCell)));
      const int j1 = std::min(nz - 1, static_cast<int>(std::floor((std::max({z[0], z[1], z[2]}) - z0) / kCell)));
      const double s = area > 0 ? 1 : -1;
      for (int j = j0; j <= j1; ++j) {
        const double q = z0 + (j + .5) * kCell;
        for (int i = i0; i <= i1; ++i) {
          const double p = u0 + (i + .5) * kCell;
          if (s * ((u[1] - u[0]) * (q - z[0]) - (z[1] - z[0]) * (p - u[0])) < -1e-9 ||
              s * ((u[2] - u[1]) * (q - z[1]) - (z[2] - z[1]) * (p - u[1])) < -1e-9 ||
              s * ((u[0] - u[2]) * (q - z[2]) - (z[0] - z[2]) * (p - u[2])) < -1e-9)
            continue;
          const auto depth = static_cast<float>(d[0] + pu * (p - u[0]) + pz * (q - z[0]));
          const std::size_t at = static_cast<std::size_t>(j) * nu + i;
          if (depth < low[at].depth) low[at] = {depth, lowFace};
          if (depth > high[at].depth) high[at] = {depth, highFace};
        }
      }
    }
  {  // lane sheeteyes1: windows in line through the house: the wall's face, as the 見付面積 counts them
    std::vector<std::uint8_t> filled(cells, 0);
    for (std::size_t at = 0; at < cells; ++at) filled[at] = low[at].depth != std::numeric_limits<float>::max();
    for (const std::size_t at : construction::enclosedCells(filled, nu, nz)) low[at] = high[at] = {0.0f, kWall};
  }
  AxisView out;
  out.z0 = z0;
  out.fromLow.resize(nz);
  out.fromHigh.resize(nz);
  out.top.assign(nu, -1);
  for (int j = 0; j < nz; ++j)
    for (int i = 0; i < nu; ++i) {
      const std::size_t at = static_cast<std::size_t>(j) * nu + i;
      if (low[at].depth == std::numeric_limits<float>::max()) continue;
      ++out.fromLow[j][low[at].face];
      ++out.fromHigh[j][high[at].face];
      out.top[i] = j;
    }
  return out;
}

std::shared_ptr<const Views> viewsOf(const Document& document) {
  return document.keptButDevices<std::shared_ptr<const Views>>("wind_faces", [&] {
    auto out = std::make_shared<Views>();
    const construction::WindBodies bodies = construction::windBodies(document, kCell);
    if (bodies.bodies.empty()) return std::shared_ptr<const Views>(out);
    out->any = true;
    const double tall = (bodies.hi[2] - bodies.lo[2]) / kCell + 3;
    if (tall * ((std::max(bodies.hi[0] - bodies.lo[0], bodies.hi[1] - bodies.lo[1])) / kCell + 3) > 4.0e7) {
      out->tooLarge = true;
      return std::shared_ptr<const Views>(out);
    }
    out->axis[0] = viewAlong(bodies, 0);
    out->axis[1] = viewAlong(bodies, 1);
    return std::shared_ptr<const Views>(out);
  });
}

struct Storey {
  std::string id, name;
  double fl = 0.0, cut = 0.0;  // mm, world
};

std::string checked(const WindLoadInputs& in) {
  if (!in.roughness.empty() && !windRoughness(in.roughness)) return "地表面粗度区分は I・II・III・IV のどれかです（空は未入力）";
  if (in.split != "half" && in.split != "fl1350") return "高さの分け方は half（階の高さの半分）か fl1350（床面＋1.35 m）です";
  if (!in.openness.empty() && in.openness != "windward" && in.openness != "leeward" && in.openness != "both")
    return "建物の型は、空（閉鎖型）・windward（風上開放）・leeward（風下開放）・both（開いた面が風上にも風下にもなる）のどれかです";
  if (in.source.size() > 300 || in.source.find('\n') != std::string::npos) return "区分の確認資料は 1 行、100 字までです";
  for (const double v : {in.heightM, in.eaveM})
    if (!std::isfinite(v) || v < 0 || v > 60) return "高さは 0（モデルから）〜60 m で入れます";
  if (in.heightM > 0 && in.eaveM > in.heightM) return "軒の高さが建築物の高さを超えています";
  return {};
}

json sources() {
  const char* read = "2026-12-24";
  return json::array({
      {{"what", "令第87条（q＝0.6EV0²、風力係数）"},
       {"title", "建築基準法施行令 第87条"},
       {"url", "https://laws.e-gov.go.jp/law/325CO0000000338"}, {"read_on", read}},
      {{"what", "Er・地表面粗度区分（第一 第2項、令和4年1月1日施行の今の文）"},
       {"title", "平成12年建設省告示第1454号（令和2年国土交通省告示第1437号の新旧対照表）"},
       {"url", "https://www.mlit.go.jp/common/001381085.pdf"}, {"read_on", read}},
      {{"what", "Gf（第一 第3項）・風力係数（第三）。令和2年の改正で変わっていない所"},
       {"title", "同告示の本文（建築研究所 平成16年度報告書 p.165〜174 に載る全文）"},
       {"url", "https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf"}, {"read_on", read}},
  });
}

// The roof planes' coefficients (表二・表三・表五) for the wind along each way.
void roofUplift(const Document& document, double h, const double width[2], const std::optional<double>& q, const std::string& openness, json& out) {
  const std::vector<double> inside = windCpi(openness);
  const double highest = *std::max_element(inside.begin(), inside.end());
  json rows = json::array();
  std::vector<std::string> read;
  for (const auto& roof : construction::roofsToFit(document, gp_Trsf())) {
    read.push_back(roof.id);
    struct Group {
      double theta, gx, gy, area;
      double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;  // lane structfig1: where they are, mm
    };
    std::vector<Group> groups;
    for (const auto& p : roof.planes) {
      const double slope = p.slope(), theta = std::atan(slope) * 180 / kPi;
      const double gx = slope > 1e-6 ? -p.a / slope : 0, gy = slope > 1e-6 ? -p.b / slope : 0;  // the way it falls
      const double area = p.planArea() * std::sqrt(1 + slope * slope) / 1e6;
      auto same = std::find_if(groups.begin(), groups.end(), [&](const Group& g) {
        return std::abs(g.theta - theta) < 0.05 && std::abs(g.gx - gx) < 1e-3 && std::abs(g.gy - gy) < 1e-3;
      });
      if (same != groups.end()) same->area += area;
      else same = groups.insert(groups.end(), Group{theta, gx, gy, area});
      for (const auto& face : p.faces)
        for (const auto& loop : face)
          for (const auto& c : loop) same->x0 = std::min(same->x0, c.x), same->x1 = std::max(same->x1, c.x), same->y0 = std::min(same->y0, c.y), same->y1 = std::max(same->y1, c.y);
    }
    for (const Group& g : groups) {
      const bool flat = g.theta < 0.5;
      double worst = 0;
      json cases = json::array();
      const auto one = [&](json& to, const std::string& zone, double cpe) {
        json c = {{"zone", zone}, {"cpe", rounded(cpe, 3)}, {"cf", json::array()}, {"w_n_m2", q ? json::array() : json(nullptr)}};  // one for each of the 型's Cpi
        for (const double cpi : inside) {
          c["cf"].push_back(rounded(cpe - cpi, 3));
          if (q) c["w_n_m2"].push_back(rounded(*q * (cpe - cpi), 0));
        }
        worst = std::min(worst, cpe - highest);
        to.push_back(c);
      };
      for (int way = 0; way < 4; ++way) {
        const int axis = way / 2;
        const double sign = way % 2 ? -1 : 1;
        const double fall = (axis == 0 ? g.gx : g.gy) * sign;  // along the wind: > 0 falls away from it (leeward)
        json coefficients = json::array();
        std::string position;
        if (flat || std::abs(fall) < std::sqrt(0.5)) {
          position = flat ? "陸屋根面（表二）" : "けた行方向の風（表二、陸屋根と同じ扱い）";
          const double edge = 0.5 * std::min(width[axis], 2 * h);
          one(coefficients, h > 0 && width[axis] > 0 ? "風上端部より 0.5a＝" + number(edge, 2) + " m の領域" : "風上端部より 0.5a の領域", -1.0);
          one(coefficients, "それ以外の領域", -0.5);
        } else if (fall < 0) {
          position = "風上面（表三）";
          if (const auto v = windRoofCpePositive(g.theta)) one(coefficients, "正の係数", *v);
          if (const auto v = windRoofCpeNegative(g.theta)) one(coefficients, "負の係数", *v);
        } else {
          position = "風下面（表三）";
          one(coefficients, "風下面", -0.5);
        }
        cases.push_back({{"wind", std::string(sign > 0 ? "+" : "-") + (axis ? "Y" : "X")}, {"position", position}, {"coefficients", coefficients}});
      }
      const std::string faces = flat ? "水平" : std::abs(g.gx) >= std::abs(g.gy) ? (g.gx > 0 ? "+X" : "-X") : (g.gy > 0 ? "+Y" : "-Y");
      rows.push_back({{"roof", roof.id}, {"name", roof.name}, {"kind", roof.kind}, {"theta", rounded(g.theta, 1)}, {"faces", faces},
                      {"where", g.x0 > g.x1 ? std::string() : "X " + number(g.x0, 0) + "〜" + number(g.x1, 0) + "・Y " + number(g.y0, 0) + "〜" + number(g.y1, 0)},
                      {"area_m2", rounded(g.area, 2)}, {"cases", cases}, {"uplift_cf", rounded(worst, 3)},
                      {"uplift_n_m2", q ? json(rounded(*q * worst, 0)) : json(nullptr)}});
    }
  }
  json unread = json::array();
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind != o.attributes.end() && kind->second == "roof" && !o.isContainer() && document.isVisible(o.id) &&
        std::find(read.begin(), read.end(), o.id) == read.end())
      unread.push_back(o.name.empty() ? o.id : o.name);
  }
  out["roof"] = rows;
  out["roof_unread"] = unread;
}
}  // namespace

const WindRoughness* windRoughness(const std::string& id) {
  static const WindRoughness table[] = {
      {"I", "Ⅰ", 5, 250, 0.10, 2.0, 1.8, "極めて平坦で障害物がないものとして特定行政庁が規則で定める区域"},
      {"II", "Ⅱ", 5, 350, 0.15, 2.2, 2.0,
       "Ⅰ・Ⅳの区域以外の区域のうち、海岸線若しくは湖岸線（対岸までの距離が1,500m以上のものに限る）までの距離が500m以内の地域（建築物の高さが13m以下である場合"
       "又は当該海岸線若しくは湖岸線からの距離が200mを超え、かつ、建築物の高さが31m以下である場合を除く）又は当該地域以外の地域のうち、極めて平坦で障害物が"
       "散在しているものとして特定行政庁が規則で定める区域"},
      {"III", "Ⅲ", 5, 450, 0.20, 2.5, 2.1, "地表面粗度区分Ⅰ、Ⅱ又はⅣの区域以外の区域"},
      {"IV", "Ⅳ", 10, 550, 0.27, 3.1, 2.3, "都市化が極めて著しいものとして特定行政庁が規則で定める区域"},
  };
  for (const auto& r : table)
    if (id == r.id) return &r;
  return nullptr;
}
double windEr(const WindRoughness& r, double h) { return 1.7 * std::pow(std::max(h, r.zb) / r.zg, r.alpha); }
double windGf(const WindRoughness& r, double h) {
  return h <= 10 ? r.gfLow : h >= 40 ? r.gfHigh : lerp(h, 10, r.gfLow, 40, r.gfHigh);
}
double windKz(const WindRoughness& r, double h, double z) {
  return h <= r.zb ? 1.0 : std::pow(std::max(z, r.zb) / h, 2 * r.alpha);
}
double windPressure(double e, double v0) { return 0.6 * e * v0 * v0; }
std::optional<double> windRoofCpePositive(double t) {
  if (t < 10) return std::nullopt;
  return t <= 30 ? lerp(t, 10, 0, 30, 0.2) : t <= 45 ? lerp(t, 30, 0.2, 45, 0.4) : lerp(std::min(t, 90.0), 45, 0.4, 90, 0.8);
}
std::optional<double> windRoofCpeNegative(double t) {
  if (t > 45) return std::nullopt;
  return t <= 10 ? -1.0 : t <= 30 ? lerp(t, 10, -1.0, 30, -0.3) : lerp(t, 30, -0.3, 45, 0);
}

std::vector<double> windCpi(const std::string& openness) {
  if (openness == "windward") return {0.6};
  if (openness == "leeward") return {-0.4};
  if (openness == "both") return {0.6, -0.4};
  return {0.0, -0.2};
}
std::string windOpennessName(const std::string& openness) {
  return openness == "windward" ? "開放型（風上開放）" : openness == "leeward" ? "開放型（風下開放）" : openness == "both" ? "開放型（風の向きで風上開放にも風下開放にもなる）" : "閉鎖型";
}
double windWallCf(const std::string& openness) {
  if (openness.empty()) return 1.0;  // 0.8 + 0.2
  double most = 0;
  for (const double cpi : windCpi(openness)) most = std::max({most, 0.8 - cpi, 0.7 + cpi, 0.4 + cpi});
  return most;
}
CladdingScope claddingScope(double heightM) {
  const std::string what = "屋外に面する帳壁の風圧の計算（令第82条の4、平成12年建設省告示第1458号 第1項）：";
  if (heightM <= 0) return {"not_evaluated", what + "建築物の高さが分からないので、要るかどうか未評価"};
  const std::string high = "建築物の高さ " + number(heightM, 2) + " m";
  if (heightM <= 13 + 1e-9) return {"not_applicable", what + high + "。告示が求めるのは高さ 13 m を超える建築物の帳壁だけなので、対象外（屋根ふき材は高さによらず対象）"};
  return {"applies", what + high + " は 13 m を超えるので要る（13 m 以下の部分で上の影響を受けない所と、1 階などは除く）。帳壁のピーク風力係数の表は入れていないので未評価"};
}

double windRoofLift(double theta, double fall, double fromEndM, double endM) {
  if (theta < 0.5 || std::abs(fall) < std::sqrt(0.5)) return fromEndM <= endM + 1e-9 ? 1.0 : 0.5;
  return fall > 0 ? 0.5 : -windRoofCpeNegative(theta).value_or(0.0);
}

double windRoofPress(double theta, double fall, double cpi) {
  if (theta < 0.5 || std::abs(fall) < std::sqrt(0.5) || fall > 0) return 0.0;
  const auto positive = windRoofCpePositive(theta);
  return positive ? std::max(0.0, *positive - cpi) : 0.0;
}

RoofWind roofWind(const Document& document) {
  return document.kept<RoofWind>("roof_wind", [&] {
    RoofWind w;
    const json all = json::parse(windLoadReport(document), nullptr, false);
    const auto lacks = [&](const std::string& what) {
      w.why = what;
      return w;
    };
    if (!all.is_object()) return lacks("風圧力の計算");
    if (all.value("status", std::string()) != "ok") {
      const json missing = all.value("missing", json::array());
      return lacks(missing.empty() ? std::string("風圧力の計算") : missing.front().get<std::string>());
    }
    const json height = all.value("height", json::object());
    const WindRoughness* r = windRoughness(all.at("roughness").value("id", std::string()));
    if (!r || !all.at("q_n_m2").is_number() || !height.contains("h_m") || !height.at("h_m").is_number() || !height.contains("eave_m") || !height.at("eave_m").is_number())
      return lacks("風圧力の計算");
    w.qNm2 = all.at("q_n_m2").get<double>(), w.hM = height.at("h_m").get<double>();
    const std::vector<double> inside = windCpi(all.at("inputs").value("openness", std::string()));  // lane structfig1
    w.cpi = *std::max_element(inside.begin(), inside.end());
    w.soffit = 0.8 * windKz(*r, w.hM, height.at("eave_m").get<double>());
    for (const json& side : all.value("sides", json::array())) {
      const std::string way = side.value("wind", std::string());
      if (way.size() == 2) w.endM[way[1] == 'Y'] = 0.5 * std::min(side.value("width_m", 0.0), 2 * w.hM);
    }
    if (w.endM[0] <= 0 || w.endM[1] <= 0) return lacks("風の向きに直交する建物の幅");
    w.known = true;
    return w;
  });
}

WindLoadInputs windLoadInputsOf(const Document& document) {
  WindLoadInputs in;
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  if (!all.is_object() || !all.contains(kKey) || !all.at(kKey).is_object()) return in;
  const json& j = all.at(kKey);
  const auto words = [&](const char* key, std::string& to) {
    if (j.contains(key) && j.at(key).is_string()) to = j.at(key).get<std::string>();
  };
  const auto metres = [&](const char* key, double& to) {
    if (j.contains(key) && j.at(key).is_number()) to = j.at(key).get<double>();
  };
  words("roughness", in.roughness);
  words("source", in.source);
  words("split", in.split);
  metres("height_m", in.heightM);
  metres("eave_height_m", in.eaveM);
  words("openness", in.openness);
  return checked(in).empty() ? in : WindLoadInputs{};
}

Status setWindLoadInputs(Modeler& modeler, const WindLoadInputs& in) {
  if (const std::string error = checked(in); !error.empty()) return Status::failure(error);
  json j = json::object();
  if (!in.roughness.empty()) j["roughness"] = in.roughness;
  if (!in.source.empty()) j["source"] = in.source;
  if (in.split != "half") j["split"] = in.split;
  if (in.heightM > 0) j["height_m"] = in.heightM;
  if (in.eaveM > 0) j["eave_height_m"] = in.eaveM;
  if (!in.openness.empty()) j["openness"] = in.openness;
  const json all = json::parse(modeler.document().settings().projectOutline, nullptr, false);
  const json before = all.is_object() && all.contains(kKey) ? all.at(kKey) : json::object();
  if (before == j) return Status::success();
  return modeler.setProjectOutlineData(kKey, j.dump(), "", "", "Wind Load");
}

std::string windLoadReport(const Document& document, const std::optional<WindLoadInputs>& given) {
  const WindLoadInputs in = given ? *given : windLoadInputsOf(document);
  json out = {{"status", "not_evaluated"}, {"version", "wind-load-1"},
              {"notice", "参考値です。令第87条・平成12年建設省告示第1454号の式による風圧力で、部材・接合・基礎の検定や適合の判定ではありません。"},
              {"inputs", {{"roughness", in.roughness}, {"source", in.source}, {"split", in.split}, {"openness", in.openness},
                          {"height_m", in.heightM > 0 ? json(in.heightM) : json(nullptr)},
                          {"eave_height_m", in.eaveM > 0 ? json(in.eaveM) : json(nullptr)}}},
              {"sources", sources()}};
  json missing = json::array(), notes = json::array();
  const std::string how = "ツール › 木造 › 風圧力（令87条）...（AI は set_wind_load）";
  if (const std::string error = checked(in); !error.empty()) missing.push_back(error);

  // --- the ground, H, V0, the 区分
  const ShadowMeasure measure = shadowMeasure(document);
  const auto views = viewsOf(document);
  const double ground = measure.groundZ;
  const double height = in.heightM > 0 ? in.heightM : measure.heightMm ? *measure.heightMm / 1000 : 0;
  const double eave = in.eaveM > 0 ? in.eaveM : measure.eaveMm ? *measure.eaveMm / 1000 : 0;
  double h = 0;
  if (height <= 0 || eave <= 0)
    missing.push_back(std::string("建築物の高さ・軒の高さ：モデルから読めません（") + (height <= 0 ? "壁・屋根がありません" : "軒桁か、屋根を支える壁がありません") +
                      "）。" + how + "で入れます");
  else if (eave > height + 1e-6)
    missing.push_back("軒の高さ " + number(eave, 2) + " m が建築物の高さ " + number(height, 2) + " m を超えています。" + how + "で直します");
  else
    h = (height + eave) / 2;
  out["height"] = {{"h_m", h > 0 ? json(rounded(h, 3)) : json(nullptr)},
                   {"height_m", height > 0 ? json(rounded(height, 3)) : json(nullptr)}, {"height_from", in.heightM > 0 ? "入力" : "モデル"},
                   {"eave_m", eave > 0 ? json(rounded(eave, 3)) : json(nullptr)}, {"eave_from", in.eaveM > 0 ? "入力" : "モデル"},
                   {"model_height_m", measure.heightMm ? json(rounded(*measure.heightMm / 1000, 3)) : json(nullptr)},
                   {"model_eave_m", measure.eaveMm ? json(rounded(*measure.eaveMm / 1000, 3)) : json(nullptr)},
                   {"ground", measure.groundName}, {"ground_z", rounded(ground, 1)}};
  for (const auto& n : measure.notes) notes.push_back(n);
  for (const auto& [what, given, model] : {std::tuple{"建築物の高さ", in.heightM, measure.heightMm}, std::tuple{"軒の高さ", in.eaveM, measure.eaveMm}})
    if (given > 0 && model && given < *model / 1000 - 0.05)
      notes.push_back(std::string(what) + "は入力の " + number(given, 2) + " m を使いました。モデルの " + number(*model / 1000, 2) + " m より低いので、速度圧が小さく出ます（確かめる）。");
  // Lane structaudit2: eaves typed higher than the model's raised the line the top storey is cut at, and its wind came out smaller.
  const double cutEave = measure.eaveMm && *measure.eaveMm > 0 ? std::min(eave, *measure.eaveMm / 1000) : eave;
  if (cutEave < eave - 0.05)
    notes.push_back("軒の高さの入力 " + number(eave, 2) + " m はモデルの " + number(cutEave, 2) + " m より高いので、速度圧の H には入力を、最上階の高さを分ける線にはモデルの値を使いました（どちらも風が大きく出る側）。");

  const SiteWind wind = siteWind(document);
  out["v0"] = wind.v0 > 0 ? json(wind.v0) : json(nullptr);
  out["v0_basis"] = wind.basis;
  if (!(wind.v0 > 0))
    missing.push_back("基準風速 V0：" + (wind.missing.empty() ? std::string("敷地の値が無く") : wind.missing) +
                      "、決まりません。申請 › 敷地・配置図 › 敷地の条例の条件… の「地域の値の候補」で確定します（AI は set_site_region）");
  const WindRoughness* r = windRoughness(in.roughness);
  if (!r)
    missing.push_back("地表面粗度区分：未入力です。特定行政庁の規則で定める区域（Ⅰ・Ⅱ・Ⅳ）かを確かめて選びます。どれでもない区域はⅢです。" + how);
  // The outline, the height and the areas are of what is seen: with a roof hidden they come out small.
  std::string hidden;
  for (const Object& o : document.objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "roof" && !o.isContainer() && !document.isVisible(o.id))
      hidden += (hidden.empty() ? "「" : "・「") + (o.name.empty() ? o.id : o.name) + "」";
  // Lane structaudit2: a roof made a component is not read as a roof: neither its gables, nor its slopes, nor the building's height.
  bool partial = false;  // no force then, as with a hidden roof
  for (const Object& o : document.objects()) {
    const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
    const ComponentDefinition* definition = instance && !o.attributes.count("kind") ? document.findDefinition(instance->definitionId) : nullptr;
    if (definition && std::any_of(definition->objects.begin(), definition->objects.end(), [](const Object& part) {
          const auto kind = part.attributes.find("kind");
          return kind != part.attributes.end() && kind->second == "roof";
        }))
      partial = true, missing.push_back("風を受ける形：屋根「" + (o.name.empty() ? o.id : o.name) + "」が部品（コンポーネント）になっていて、屋根として読めません（部品をほどくと読めます）");
  }
  // Hidden walls: named where the wind meets less without them.
  const bool wallHidden = std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& o) {
    const auto kind = o.attributes.find("kind");
    return kind != o.attributes.end() && kind->second == "wall" && !document.isVisible(o.id);
  });
  if (wallHidden && views->any && !views->tooLarge) {
    const double lost = document.kept<double>("wind_hidden_walls", [&] {
      const auto cells = [](const AxisView& v) {
        double n = 0;
        for (const auto& r : v.fromLow)
          for (const auto& one : r) n += one.second;
        return n;
      };
      const construction::WindBodies all = construction::windBodies(document, kCell, true);
      const double tall = (all.hi[2] - all.lo[2]) / kCell + 3;
      if (tall * ((std::max(all.hi[0] - all.lo[0], all.hi[1] - all.lo[1])) / kCell + 3) > 4.0e7) return 0.0;
      double most = 0;
      for (int axis = 0; axis < 2; ++axis) most = std::max(most, (cells(viewAlong(all, axis)) - cells(views->axis[axis])) * kCell * kCell / 1e6);
      return most;
    });
    if (lost > 0.5) partial = true, missing.push_back("風を受ける形：隠れている壁があり、風を受ける面が " + number(lost, 1) + " ㎡ 小さく測れます。見せてから計算します（使わない壁なら消します）");
  }
  if (!hidden.empty()) missing.push_back("風を受ける形：隠れている屋根 " + hidden + " があります。見えている物だけで測ると風圧力が小さく出るので、見せてから計算します（使わない屋根なら消します）");
  std::optional<double> q;
  if (r && h > 0) {
    const double er = windEr(*r, h), gf = windGf(*r, h), e = er * er * gf;
    out["er"] = rounded(er, 4);
    out["gf"] = rounded(gf, 3);
    out["e"] = rounded(e, 4);
    if (wind.v0 > 0 && hidden.empty() && !partial) q = windPressure(e, wind.v0);
    out["roughness"] = {{"id", r->id}, {"label", r->label}, {"zb_m", r->zb}, {"zg_m", r->zg}, {"alpha", r->alpha}, {"text", r->text}};
    if (std::string(r->id) == "II" && height <= 13)
      notes.push_back("粗度区分Ⅱ：高さ 13 m 以下の建築物は、海岸線・湖岸線からの距離だけではⅡになりません。特定行政庁が規則で定めた区域かを確かめます。");
    if (std::string(r->id) == "II" && height > 13 && height <= 31)
      notes.push_back("粗度区分Ⅱ：高さ 31 m 以下では、海岸線・湖岸線からの距離が 200 m を超えると、規則で定めた区域でない限りⅡになりません。");
    if (std::string(r->id) == "III" && height > 13)
      notes.push_back("粗度区分Ⅲ：高さ 13 m を超えるので、海岸線・湖岸線に近い敷地（200 m 以内、高さ 31 m 超は 500 m 以内）ならⅡです。距離を確かめます。");
    if (in.source.empty()) notes.push_back("粗度区分の確認資料（特定行政庁の規則など）が未入力です。");
  } else {
    out["er"] = out["gf"] = out["e"] = nullptr;
  }
  out["q_n_m2"] = q ? json(rounded(*q, 1)) : json(nullptr);

  // --- the storeys and the heights they are cut at
  std::vector<Storey> storeys;
  for (int n = 1; n <= 9; ++n)
    for (const FloorLevel& level : document.settings().levels) {
      if (level.basement == "yes" || !levelNameOfFloor(level.name, std::to_string(n))) continue;
      storeys.push_back({std::to_string(n) + "F", std::to_string(n) + "階", level.elevation, 0});
      break;
    }
  std::sort(storeys.begin(), storeys.end(), [](const Storey& a, const Storey& b) { return a.fl < b.fl; });
  // Lane decided1 (codereview1's doubt): a level over the eaves with no wall standing on it is no storey (a one-storey house whose
  // model still has its 2FL): the storey under it was cut half way up to it, and took less wind.
  const auto stoodOn = [&](double fl) {
    for (const Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "wall" || o.isContainer() || o.shape.IsNull()) continue;  // (a hidden one too)
      double x0, y0, z0, x1, y1, z1;
      document.worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      if (z0 > fl - 1000 && z1 > fl + 1000) return true;
    }
    return false;
  };
  while (storeys.size() > 1 && eave > 0 && ground + eave * 1000 < storeys.back().fl + 1000 && !stoodOn(storeys.back().fl)) {
    notes.push_back("レベル「" + storeys.back().name + "」は、立つ壁が無く軒の高さもそこまで届かないので、階に数えませんでした。");
    storeys.pop_back();
  }
  // Lane codereview1: a storey between whose floor is under no such name was left out, its wind given to the next.
  for (int n = 1; !storeys.empty() && n <= std::stoi(storeys.back().id); ++n)
    if (std::none_of(storeys.begin(), storeys.end(), [&](const Storey& s) { return s.id == std::to_string(n) + "F"; }))
      missing.push_back(std::to_string(n) + "階の床の高さ：レベル「" + std::to_string(n) + "FL」がありません（" + storeys.back().name + "のレベルはあります）");
  if (storeys.empty()) missing.push_back("階の床の高さ：レベル「1FL」「2FL」… がありません（ツール › 通り芯・レベル › レベル（GL・FL）を編集）");
  if (!views->any) missing.push_back("風を受ける形：見えている壁・屋根がモデルにありません");
  if (views->tooLarge) missing.push_back("風を受ける形：見えている物の広がりが大きすぎて投影できません（遠くの物を隠します）");
  bool cuts = !storeys.empty();
  for (std::size_t i = 0; i < storeys.size(); ++i) {
    if (in.split == "fl1350") {
      storeys[i].cut = storeys[i].fl + 1350;
      continue;
    }
    double top = i + 1 < storeys.size() ? storeys[i + 1].fl : ground + cutEave * 1000;
    if (i + 1 == storeys.size() && top <= storeys[i].fl + 1) {
      top = ground + height * 1000;
      if (height > 0) notes.push_back(storeys[i].name + "の床が軒の高さより上にあるので、" + storeys[i].name + "の高さの半分は建築物の最高の高さまでで測りました。");
    }
    if (top <= storeys[i].fl + 1) cuts = false;  // no height: said above
    storeys[i].cut = (storeys[i].fl + top) / 2;
  }
  json levels = json::array();
  for (const Storey& s : storeys)
    levels.push_back({{"floor", s.id}, {"name", s.name}, {"fl", rounded(s.fl, 1)}, {"cut_m", cuts ? json(rounded((s.cut - ground) / 1000, 3)) : json(nullptr)}});
  out["storeys"] = levels;

  // --- per way the wind blows: the faces between the cuts, their Cpe, the force
  double width[2] = {0, 0};
  const bool seen = views->any && !views->tooLarge;
  if (seen)
    for (int axis = 0; axis < 2; ++axis) {
      const AxisView& v = views->axis[axis];
      int first = -1, last = -1;
      for (int i = 0; i < static_cast<int>(v.top.size()); ++i)
        if (v.top[i] >= 0 && v.z0 + (v.top[i] + .5) * kCell > ground) last = i, first = first < 0 ? i : first;
      width[axis] = first < 0 ? 0 : (last - first + 1) * kCell / 1000;
    }
  json sides = json::array(), rows = json::array();
  bool flatRoof = false, underRoof = false;
  if (seen && cuts) {
    const double cellM2 = kCell * kCell / 1e6;
    struct Band {
      double area = 0, force = 0, moment = 0;  // kN·m about the ground (lane structfig1)
      json parts = json::array();
    };
    const auto bandOf = [&](const AxisView& v, bool toPlus, double lo, double hi) {
      struct Sum {
        double area = 0, cf = 0;
      };
      std::map<std::pair<int, int>, Sum> sums;  // (0 windward / 1 leeward, the face's class)
      Band b;
      for (std::size_t j = 0; j < v.fromLow.size(); ++j) {
        const double z = v.z0 + (static_cast<double>(j) + .5) * kCell;
        if (z < lo || z >= hi) continue;
        for (int side = 0; side < 2; ++side)
          for (const auto& [face, count] : ((side == 0) == toPlus ? v.fromLow : v.fromHigh)[j]) {
            const double a = count * cellM2;
            if (side == 0) b.area += a;
            double cf = 0;  // along the wind, on the upright projection
            if (side == 1) cf = face == kWall ? 0.4 : 0.5;
            else if (face != kWall) cf = windRoofCpePositive(face / 10.0).value_or(0.0);
            else if (r && h > 0) cf = 0.8 * windKz(*r, h, (z - ground) / 1000);
            auto& s = sums[{side, face}];
            s.area += a;
            s.cf += a * cf;
            if (q) b.moment += *q * a * cf / 1000 * (z - ground) / 1000;
          }
      }
      // Slivers of round things (a pipe, a gutter) are no roof to read: their force is told in the wall's row.
      for (auto it = sums.begin(); it != sums.end();) {
        if (it->first.second == kWall || it->second.area >= 0.05) {
          ++it;
          continue;
        }
        auto& wall = sums[{it->first.first, kWall}];
        wall.area += it->second.area;
        wall.cf += it->second.cf;
        it = sums.erase(it);
      }
      for (const auto& [key, s] : sums) {
        const auto& [side, face] = key;
        const bool known = side == 1 || face != kWall || (r && h > 0);
        const double cf = s.area > 0 ? s.cf / s.area : 0;
        if (side == 0 && face != kWall && face < 100 && s.area > 0.1) flatRoof = true;
        json p = {{"part", std::string(side ? "風下" : "風上") + (face == kWall ? "の壁" : "の屋根")},
                  {"theta", face == kWall ? json(nullptr) : json(face / 10.0)}, {"area_m2", rounded(s.area, 2)},
                  {"cf", known ? json(rounded(cf, 3)) : json(nullptr)}, {"force_kn", q ? json(rounded(*q * s.cf / 1000, 3)) : json(nullptr)}};
        p["basis"] = side ? (face == kWall ? "表一 風下壁面 Cpe＝-0.4" : "表三 風下面 Cpe＝-0.5")
                          : face == kWall ? "表一 風上壁面 Cpe＝0.8kz（kz は高さごと、係数は面積の平均）"
                          : face < 100     ? "表三 θ 10 度未満は正の係数なし（風を押し戻す向きの力は引かず 0）"
                                          : "表三 風上面 正の係数（θ で補間）";
        b.parts.push_back(p);
        if (q) b.force += *q * s.cf / 1000;
      }
      return b;
    };
    for (int axis = 0; axis < 2; ++axis) {
      // Each storey takes the larger of the two ways by itself: a lean-to or a 片流れ roof can make one way the larger for the
      // 1st storey and the other for the 2nd.
      std::vector<double> best(storeys.size(), -1);
      std::vector<json> bestRows(storeys.size());
      for (const bool toPlus : {true, false}) {
        const AxisView& v = views->axis[axis];
        const std::string way = std::string(toPlus ? "+" : "-") + (axis ? "Y" : "X");
        json side = {{"wind", way}, {"width_m", rounded(width[axis], 2)}, {"storeys", json::array()}};
        double shear = 0;
        for (std::size_t i = storeys.size(); i-- > 0;) {
          const Band b = bandOf(v, toPlus, std::max(ground, storeys[i].cut), i + 1 < storeys.size() ? storeys[i + 1].cut : 1e300);
          shear += b.force;
          json row = {{"direction", axis ? "Y" : "X"}, {"wind", way}, {"floor", storeys[i].id}, {"name", storeys[i].name},
                      {"area_m2", rounded(b.area, 2)}, {"q_n_m2", q ? json(rounded(*q, 1)) : json(nullptr)},
                      {"cf", q && b.area > 0 ? json(rounded(b.force * 1000 / *q / b.area, 3)) : json(nullptr)},
                      {"force_kn", q ? json(rounded(b.force, 2)) : json(nullptr)}, {"shear_kn", q ? json(rounded(shear, 2)) : json(nullptr)}};
          if (shear > best[i] + 1e-9) best[i] = shear, bestRows[i] = row;
          row["parts"] = b.parts;
          side["storeys"].push_back(row);
        }
        const Band base = bandOf(v, toPlus, ground, std::max(ground, storeys.front().cut));
        side["to_foundation"] = {{"area_m2", rounded(base.area, 2)}, {"force_kn", q ? json(rounded(base.force, 2)) : json(nullptr)},
                                 {"moment_knm", q ? json(rounded(base.moment, 3)) : json(nullptr)}, {"z_m", q && base.force > 1e-9 ? json(rounded(base.moment / base.force, 3)) : json(nullptr)}, {"parts", base.parts}};
        sides.push_back(side);
      }
      for (std::size_t i = storeys.size(); i-- > 0;) rows.push_back(bestRows[i]);
    }
    for (const Storey& s : storeys)
      if (s.cut <= ground) underRoof = true;
  }
  out["rows"] = rows;
  out["sides"] = sides;
  roofUplift(document, h, width, q, checked(in).empty() ? in.openness : std::string(), out);

  const bool ok = missing.empty() && q && !rows.empty();
  out["status"] = ok ? "ok" : "not_evaluated";
  out["missing"] = missing;
  if (flatRoof) notes.push_back("勾配 10 度未満の屋根の風上面は、正の係数が無く、負の係数（-1.0）は水平には風を押し戻す向きです。小さく見ないよう、引かずに 0 としました。");
  if (underRoof) notes.push_back("地盤面より下で分ける階があります。その階は地盤面から上の面だけを数えました。");
  for (const auto& row : out["roof"])
    if (row.at("kind") == "hip") {
      notes.push_back("寄棟は告示の図に無いので、第三 第1項の「類似の形状のものの数値に準じて」により、面ごとの勾配で切妻（表三）の値を使いました。");
      break;
    }
  if (!out["roof_unread"].empty()) notes.push_back("面を読めない屋根があり、その吹上げの係数は出していません（roof_unread）。");
  if (in.openness.empty())
    notes.push_back("閉鎖型の建築物として見ています（内圧係数 0 と -0.2）。内圧は風上と風下の壁で打ち消し合うので、水平の力には出ません。大きく開いた形は、建物の型（風上開放・風下開放）を選びます。独立上家は別に求めます。");
  else {  // lane structfig1
    std::string list;
    for (const double cpi : windCpi(in.openness)) list += (list.empty() ? "" : " と ") + number(cpi, 1);
    notes.push_back(windOpennessName(in.openness) + "として見ています（内圧係数 " + list + "、告示第1454号 第三 表五）。どれだけ開いていれば開放型かは告示に数字が無いので、人が選んだ型です。"
                    "開いた面が 1 つの建物は、風の向きで風上開放にも風下開放にもなります。屋根の吹上げは風上開放の方が大きくなります。");
    notes.push_back("水平の力は、内圧が風上と風下の壁で打ち消し合うと見た値です。開いた面には壁が無いので、残る壁だけが受ける内圧の分は入っていません（別に確かめます）。");
  }
  const CladdingScope cladding = claddingScope(height);
  out["cladding"] = {{"status", cladding.status}, {"text", cladding.text}};
  notes.push_back(cladding.text + "。");
  notes.push_back("入れていない物：局地的な地形で風が強まる時の割増し（第一 第2項ただし書。がけの上などは考慮が要ります）、近くの建築物・防風林による低減（令第87条第3項）、"
                  "軒・庇など告示に係数の無い所（軒裏・庇・バルコニーは壁として数えました）。");
  out["notes"] = notes;
  out["reading"] =
      std::string("階への分け方：") +
      (in.split == "fl1350" ? "各階の床面＋1.35 m より上に受ける風圧力を、その階の層せん断力としました（壁量計算の見付面積と同じ高さ）。"
                            : "各階の高さの半分より上に受ける風圧力を、その階の層せん断力としました（最上階は床から軒の高さまでの半分）。") +
      "令第87条・告示1454号に分け方の定めは無く、これは読みです。いちばん下の半分は基礎へ直接伝わる分として別に出します。面積は壁量計算の見付面積と同じ立体の投影です"
      "（25 mm のます目。門・塀など見えている物も入ります）。方向ごと・階ごとに、風の 2 つの向きのうち層せん断力の大きい方を表にしました（階で向きが違う事があります）。";
  if (ok) {
    std::string text = "q＝0.6×" + number(out["e"].get<double>(), 3) + "×" + number(wind.v0, 0) + "²＝" + number(*q, 0) + " N/㎡（H＝" + number(h, 2) +
                       " m、粗度区分" + r->label + "、V0＝" + number(wind.v0, 0) + " m/s）";
    for (const auto& row : rows)
      text += "。" + row.at("direction").get<std::string>() + "方向 " + row.at("name").get<std::string>() + " Q＝" + number(row.at("shear_kn").get<double>(), 1) + " kN";
    out["text"] = text + "（参考値）";
  } else {
    out["text"] = "未評価（足りない入力 " + std::to_string(missing.size()) + " 件）";
  }
  return out.dump();
}

}  // namespace sbr::doc
