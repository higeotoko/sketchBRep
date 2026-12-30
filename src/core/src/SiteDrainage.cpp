#include "sbr/doc/SiteDrainage.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <set>
#include <tuple>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

const std::set<std::string>& pointKinds() {
  static const std::set<std::string> kinds{"sewage_basin", "rain_basin", "public_basin", "manhole", "downspout"};
  return kinds;
}
const std::set<std::string>& routeKinds() {
  static const std::set<std::string> kinds{"sewage", "rain", "combined", "effluent"};
  return kinds;
}

bool oneLine(const json& j, const char* key, std::size_t max = 300) {
  if (!j.contains(key)) return true;
  if (!j.at(key).is_string()) return false;
  const auto s = j.at(key).get<std::string>();
  return s.size() <= max && s.find_first_of("\r\n") == std::string::npos;
}

std::optional<std::array<double, 2>> xy(const json& p) {
  if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number()) return std::nullopt;
  const double x = p[0].get<double>(), y = p[1].get<double>();
  if (!std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
  return std::array<double, 2>{x, y};
}

std::optional<std::vector<std::array<double, 2>>> line(const json& j) {
  if (!j.is_array() || j.size() < 2) return std::nullopt;
  std::vector<std::array<double, 2>> out;
  for (const auto& p : j) {
    const auto q = xy(p);
    if (!q) return std::nullopt;
    if (!out.empty() && std::hypot(out.back()[0] - (*q)[0], out.back()[1] - (*q)[1]) < 1.0) continue;
    out.push_back(*q);
  }
  if (out.size() < 2) return std::nullopt;
  return out;
}

json points(const std::vector<std::array<double, 2>>& line) {
  json out = json::array();
  for (const auto& p : line) out.push_back({p[0], p[1]});
  return out;
}
}  // namespace

std::string drainagePointName(const std::string& kind) {
  if (kind == "sewage_basin") return "汚水ます";
  if (kind == "rain_basin") return "雨水ます";
  if (kind == "public_basin") return "公共ます";
  if (kind == "manhole") return "マンホール";
  if (kind == "downspout") return "竪樋";  // lane rule13b
  return kind;
}

std::string drainageRouteName(const std::string& kind) {
  if (kind == "sewage") return "汚水管";
  if (kind == "rain") return "雨水管";
  if (kind == "combined") return "排水管（合流）";
  if (kind == "effluent") return "放流管";
  return kind;
}

// Lane refcompare5
std::string drainagePointCode(const SiteDrainage& drainage, std::size_t point) {
  const DrainagePoint& p = drainage.points.at(point);
  const std::string mark = p.kind == "sewage_basin" ? "汚" : p.kind == "rain_basin" ? "雨" : p.kind == "public_basin" ? "公" : p.kind == "downspout" ? "竪" : "M";
  if (!p.name.empty()) return mark + " " + p.name;
  int n = 0;
  for (std::size_t i = 0; i <= point; ++i) n += drainage.points[i].kind == p.kind;
  return mark + std::to_string(n);
}

std::optional<double> drainageSlope(const std::string& words) {
  std::string s;
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (words.compare(i, 3, "／") == 0) s += '/', i += 2;
    else if (words.compare(i, 3, "％") == 0) s += '%', i += 2;
    else if (words[i] == ':') s += '/';
    else if (words[i] != ' ') s += words[i];
  }
  if (s.rfind("i=", 0) == 0) s.erase(0, 2);
  const auto figure = [](const std::string& t) -> std::optional<double> {
    if (t.empty() || t.find_first_not_of("0123456789.") != std::string::npos || std::count(t.begin(), t.end(), '.') > 1 || t == ".") return std::nullopt;
    return std::strtod(t.c_str(), nullptr);
  };
  if (const auto bar = s.find('/'); bar != std::string::npos) {
    const auto a = figure(s.substr(0, bar)), b = figure(s.substr(bar + 1));
    if (a && b && *a > 0 && *b > 0) return *a / *b;
  } else if (!s.empty() && s.back() == '%') {
    if (const auto a = figure(s.substr(0, s.size() - 1)); a && *a > 0) return *a / 100.0;
  }
  return std::nullopt;
}

std::string DrainageFall::slope() const {
  if (uphill()) return dropMm > -0.5 ? "水平" : "逆勾配";
  return "1/" + std::to_string(std::llround(lengthMm / dropMm));
}

namespace {
// The points along a route, upstream first: every one `counts` takes that is within 300 mm of a corner of its line.
template <class Counts, class Leg>
void eachLeg(const SiteDrainage& d, Counts counts, Leg leg) {
  for (std::size_t r = 0; r < d.routes.size(); ++r) {
    const DrainageRoute& route = d.routes[r];
    double along = 0, lastAlong = 0;
    std::optional<std::size_t> last;
    for (std::size_t i = 0; i < route.points.size(); ++i) {
      if (i) along += std::hypot(route.points[i][0] - route.points[i - 1][0], route.points[i][1] - route.points[i - 1][1]);
      std::optional<std::size_t> here;
      double best = 300.0;
      for (std::size_t p = 0; p < d.points.size(); ++p) {
        if (!counts(p)) continue;
        const double off = std::hypot(d.points[p].at[0] - route.points[i][0], d.points[p].at[1] - route.points[i][1]);
        if (off <= best) best = off, here = p;
      }
      if (!here || (last && *last == *here)) continue;
      if (last && along - lastAlong > 1.0) leg(r, *last, *here, along - lastAlong);
      last = here, lastAlong = along;
    }
  }
}
}  // namespace

std::vector<std::optional<DrainageInvert>> drainageInverts(const SiteDrainage& d) {
  std::vector<std::optional<DrainageInvert>> out(d.points.size());
  for (std::size_t p = 0; p < d.points.size(); ++p)
    if (d.points[p].invertMm) out[p] = DrainageInvert{*d.points[p].invertMm, false};
  struct Leg {
    std::size_t from, to;
    double drop;
  };
  std::vector<Leg> legs;
  eachLeg(d, [&](std::size_t p) { return d.points[p].kind != "downspout"; },
          [&](std::size_t r, std::size_t from, std::size_t to, double length) {
            if (const auto slope = drainageSlope(d.routes[r].slope)) legs.push_back({from, to, *slope * length});
          });
  // From what is given, first down the pipes and then up them, one ます further at a time: a ます is worked out once, from its
  // nearest, so a ring of pipes ends too.
  for (const bool down : {true, false})
    for (bool more = true; more;) {
      more = false;
      std::vector<std::pair<std::size_t, double>> found;
      for (const Leg& l : legs) {
        const std::size_t known = down ? l.from : l.to, open = down ? l.to : l.from;
        if (!out[known] || out[open]) continue;
        const double value = out[known]->mm + (down ? -l.drop : l.drop);
        const auto same = std::find_if(found.begin(), found.end(), [&](const auto& f) { return f.first == open; });
        if (same == found.end()) found.push_back({open, value});
        else same->second = std::min(same->second, value);
      }
      for (const auto& [point, value] : found) out[point] = DrainageInvert{value, true}, more = true;
    }
  return out;
}

std::vector<DrainageFall> drainageFalls(const SiteDrainage& d) {
  std::vector<DrainageFall> out;
  const auto inverts = drainageInverts(d);
  eachLeg(d, [&](std::size_t p) { return inverts[p].has_value(); },
          [&](std::size_t r, std::size_t from, std::size_t to, double length) {
            DrainageFall f;
            f.route = r, f.from = from, f.to = to;
            f.lengthMm = length;
            f.dropMm = inverts[from]->mm - inverts[to]->mm;
            f.given = drainageSlope(d.routes[r].slope);
            f.endCalculated = inverts[to]->calculated;
            f.calculated = inverts[from]->calculated || f.endCalculated;
            out.push_back(f);
          });
  return out;
}

SiteDrainageCheck siteDrainageCheck(const Document& document) {
  const SiteDrainage d = siteDrainageOf(document);
  const std::string law = "（規則第1条の3 第1項 表一 配置図・第4項 表一（三）法第31条）";
  const RainRoute rain = rainRoute(document);  // lane rule13b
  if (d.empty())
    return {"未入力",
            "配置図に、排水ます・下水管と流れる向き・公共下水道（または浄化槽）の位置" +
                std::string(rain.roofs ? "、雨水の排出経路（竪樋・雨水ます・雨水管・雨水の放流先）" : "") +
                "と、擁壁（無い時は「擁壁なし」）を入れます" + law + "。",
            true};
  const bool septic = d.disposal == "septic";
  int sewage = 0, publicBasin = 0, rainBasin = 0, manholes = 0;  // lane houses3: the 竪樋 are points too, not ます
  for (const auto& p : d.points) {
    if (p.kind == "sewage_basin") ++sewage;
    if (p.kind == "public_basin") ++publicBasin;
    if (p.kind == "rain_basin") ++rainBasin;
    if (p.kind == "manhole") ++manholes;
  }
  std::vector<std::string> missing;
  if (d.points.empty()) missing.push_back("ます");
  if (d.routes.empty()) missing.push_back("排水管の経路");
  // Lane septic: with a septic tank the sewage goes to it (法第31条第2項), not to a public sewer.
  if (septic) {
    if (d.septicTanks.empty()) missing.push_back("浄化槽の位置");
    for (const SepticTank& t : d.septicTanks)
      if (t.discharge.empty()) {
        missing.push_back("浄化槽の放流先又は放流方法");
        break;
      }
  } else if (d.sewers.empty() && publicBasin == 0) {
    missing.push_back("公共下水道（本管または公共ます）" + std::string(d.disposal.empty() ? "、または浄化槽" : ""));
  }
  if (d.walls.empty() && !d.noRetainingWall) missing.push_back("擁壁（無い時は「擁壁なし」）");
  missing.insert(missing.end(), rain.missing.begin(), rain.missing.end());  // lane rule13b: the rain's way
  std::string details = "ます " + std::to_string(sewage + rainBasin + publicBasin) + "（汚水ます " + std::to_string(sewage) +
                        "・雨水ます " + std::to_string(rainBasin) + "・公共ます " + std::to_string(publicBasin) + "）" +
                        (manholes ? "、マンホール " + std::to_string(manholes) : std::string()) + "、排水管 " + std::to_string(d.routes.size()) + "、公共下水道の本管 " +
                        std::to_string(d.sewers.size()) +
                        (septic ? "、浄化槽 " + std::to_string(d.septicTanks.size()) : std::string()) + "、擁壁 " +
                        (d.walls.empty() ? std::string(d.noRetainingWall ? "なし" : "未入力") : std::to_string(d.walls.size())) +
                        (rain.roofs ? "\n" + rain.words() : std::string()) + "\n確認資料 " + (d.source.empty() ? std::string("未入力") : d.source);
  if (!missing.empty()) {
    details += "\n足りない物：";
    for (std::size_t i = 0; i < missing.size(); ++i) details += (i ? "・" : "") + missing[i];
    return {"入力不足", details + law, true};
  }
  return {"入力済み", details + "\n配置図に描きます" + law + "。排水の設計（管径・勾配・放流先の可否）の判定ではありません。", false};
}

std::string RainRoute::words() const {
  std::vector<std::string> parts;
  if (downspouts > 0) parts.push_back("竪樋 " + std::to_string(downspouts));
  if (basins > 0 && !basinsAreOutlet()) parts.push_back("雨水ます " + std::to_string(basins));
  if (pipes > 0) parts.push_back("雨水管 " + std::to_string(pipes));
  if (!outlet.empty()) parts.push_back("放流先 " + outlet);
  std::string out = "雨水の排出経路：";
  for (std::size_t i = 0; i < parts.size(); ++i) out += (i ? " → " : "") + parts[i];
  if (!missing.empty()) {
    out += parts.empty() ? "未入力（" : "（未入力：";
    for (std::size_t i = 0; i < missing.size(); ++i) out += (i ? "・" : "") + missing[i];
    out += "）";
  }
  return out;
}

RainRoute rainRoute(const Document& document) {
  RainRoute r;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k != o.attributes.end() && k->second == "roof" && document.isVisible(o.id)) r.roofs = true;
  }
  const SiteDrainage d = siteDrainageOf(document);
  for (const DrainagePoint& p : d.points) {
    if (p.kind == "downspout") ++r.downspouts;
    if (p.kind == "rain_basin") {
      ++r.basins;
      if (p.name.find("浸透") != std::string::npos || p.note.find("浸透") != std::string::npos) ++r.soaking;
    }
  }
  for (const DrainageRoute& route : d.routes)
    if (route.kind == "rain" || route.kind == "combined") ++r.pipes;
  r.outlet = d.rainOutlet;
  if (!r.roofs) return r;
  if (r.downspouts == 0) r.missing.push_back("竪樋");
  if (r.basins == 0) r.missing.push_back("雨水ます");
  if (r.pipes == 0 && r.outlet.find("浸透") == std::string::npos) r.missing.push_back("雨水管");
  if (r.outlet.empty()) r.missing.push_back("雨水の放流先");
  return r;
}

namespace {
SiteDrainage drainageGiven(const Document& document) {
  SiteDrainage d;
  const json j = json::parse(document.settings().siteDrainage, nullptr, false);
  if (!j.is_object()) return d;
  for (const auto& p : j.value("points", json::array())) {
    const auto at = xy(p.value("at", json()));
    if (!at) continue;
    d.points.push_back({p.value("kind", std::string()), *at, p.value("name", std::string()), p.value("note", std::string())});
    d.points.back().size = p.value("size", std::string());  // lane refcompare5
    d.points.back().cover = p.value("cover", std::string());
    if (p.contains("depth_mm") && p.at("depth_mm").is_number()) d.points.back().depthMm = p.at("depth_mm").get<double>();
    if (p.contains("invert_mm") && p.at("invert_mm").is_number()) d.points.back().invertMm = p.at("invert_mm").get<double>();
    if (p.contains("top_mm") && p.at("top_mm").is_number()) d.points.back().topMm = p.at("top_mm").get<double>();  // lane exterior3
  }
  for (const auto& r : j.value("routes", json::array()))
    if (const auto l = line(r.value("points", json())))
      d.routes.push_back({r.value("kind", std::string()), *l, r.value("pipe", std::string()), r.value("slope", std::string())});
  for (const auto& s : j.value("sewers", json::array()))
    if (const auto l = line(s.value("points", json()))) d.sewers.push_back({*l, s.value("label", std::string())});
  for (const auto& w : j.value("retaining_walls", json::array()))
    if (const auto l = line(w.value("points", json())))
      d.walls.push_back({*l, w.value("height_mm", 0.0), w.value("structure", std::string()), w.value("existing", false),
                         w.value("note", std::string())});
  d.noRetainingWall = j.value("no_retaining_wall", false);
  d.disposal = j.value("disposal", std::string());
  for (const auto& t : j.value("septic_tanks", json::array())) {
    const auto at = xy(t.value("at", json()));
    if (!at) continue;
    SepticTank s;
    s.at = *at;
    s.widthMm = t.value("width_mm", 0.0);
    s.lengthMm = t.value("length_mm", 0.0);
    s.name = t.value("name", std::string());
    const auto number = [&](const char* key) -> std::optional<double> {
      if (t.contains(key) && t.at(key).is_number()) return t.at(key).get<double>();
      return std::nullopt;
    };
    s.people = number("people");
    s.peopleMethod = t.value("people_method", std::string());
    s.model = t.value("model", std::string());
    s.method = t.value("method", std::string());
    s.bodRemoval = number("bod_removal");
    s.bodOut = number("bod_out");
    s.coliform = number("coliform");
    s.zone = t.value("zone", std::string());
    s.volumes = t.value("volumes", std::string());
    s.discharge = t.value("discharge", std::string());
    s.structure = t.value("structure", std::string());
    s.note = t.value("note", std::string());
    d.septicTanks.push_back(std::move(s));
  }
  d.rainOutlet = j.value("rain_outlet", std::string());  // lane rule13b
  d.source = j.value("source", std::string());
  return d;
}
}  // namespace

SiteDrainage siteDrainageOf(const Document& document) {
  SiteDrainage d = drainageGiven(document);
  // docs/lanes/roofparts1.md: held once: a 竪樋 of the model is one of the site's, where it comes down.
  for (const PlacedRoofPart& p : roofParts(document))
    if (p.spec.kind == "downspout" && p.lost.empty() && p.foot && p.ground)
      d.points.push_back({"downspout", {std::round(p.foot->X()), std::round(p.foot->Y())}, p.spec.mark, p.words(), p.id});
  return d;
}

namespace {
// The sizes a pipe's words say: 「φ60」「60φ」 as 「φ60」, 「60角」 as 「60角」, each once.
std::set<std::string> pipeSizes(const std::string& words) {
  std::set<std::string> out;
  const auto digit = [&](std::size_t i) { return i < words.size() && std::isdigit(static_cast<unsigned char>(words[i])) != 0; };
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (!digit(i) || (i > 0 && (digit(i - 1) || words[i - 1] == '.'))) continue;
    std::size_t to = i;
    while (digit(to)) ++to;
    const std::string number = words.substr(i, to - i);
    const auto before = [&](const std::string& w) { return i >= w.size() && words.compare(i - w.size(), w.size(), w) == 0; };
    const auto after = [&](const std::string& w) { return words.compare(to, w.size(), w) == 0; };
    if (number.size() > 3 || number[0] == '0') continue;
    if (before("φ") || before("Φ") || before("φ ") || after("φ") || after("Φ")) out.insert("φ" + number);
    else if (after("角") || after("□") || before("□")) out.insert(number + "角");
  }
  return out;
}
}  // namespace

std::string downspoutSize(const Document& document, const DrainagePoint& point) {
  for (const std::string& own : {point.size, point.note})
    if (const auto sizes = pipeSizes(own); sizes.size() == 1) return *sizes.begin();
  const auto outline = projectOutline(document);
  const auto it = outline.find("ext_gutter");
  if (it == outline.end()) return {};
  const std::string& words = it->second;
  std::set<std::string> sizes;
  for (const std::string name : {"縦樋", "竪樋", "たて樋", "縦どい", "竪どい", "たてどい"})
    for (std::size_t at = words.find(name); at != std::string::npos; at = words.find(name, at + name.size())) {
      std::size_t end = words.size();
      for (const std::string other : {"軒樋", "軒どい", "のきどい", "谷樋", "這樋", "はい樋", "呼び樋", "集水", "（"}) end = std::min(end, words.find(other, at));
      sizes.merge(pipeSizes(words.substr(at, end - at)));
    }
  return sizes.size() == 1 ? *sizes.begin() : std::string();
}

Result<std::string> normalizeSiteDrainage(const std::string& text) {
  using R = Result<std::string>;
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return R::failure("排水・擁壁の入力は {points, routes, sewers, retaining_walls, no_retaining_wall, source} の形で入れます");
  json out = json::object();
  if (j.contains("points")) {
    if (!j.at("points").is_array()) return R::failure("points は配列で入れます");
    for (const auto& p : j.at("points")) {
      if (!p.is_object()) return R::failure("points の各行は {kind, at, name, note, size, depth_mm, invert_mm, top_mm, cover} です");
      const auto kind = p.value("kind", std::string());
      if (!pointKinds().count(kind))
        return R::failure("ますの種類は sewage_basin（汚水ます）・rain_basin（雨水ます）・public_basin（公共ます）・manhole（マンホール）・"
                          "downspout（竪樋）です");
      const auto at = xy(p.value("at", json()));
      if (!at) return R::failure("ますの位置 at は [x, y]（mm）で入れます");
      if (!oneLine(p, "name", 60) || !oneLine(p, "note")) return R::failure("ますの名前・注記は1行で入れます");
      json row = {{"kind", kind}, {"at", {(*at)[0], (*at)[1]}}};
      if (!p.value("name", std::string()).empty()) row["name"] = p.at("name");
      if (!p.value("note", std::string()).empty()) row["note"] = p.at("note");
      // Lane refcompare5: written only when given.
      if (!oneLine(p, "size", 60) || !oneLine(p, "cover", 60)) return R::failure("ますの大きさ・ふたは1行で入れます");
      for (const char* key : {"size", "cover"})
        if (!p.value(key, std::string()).empty()) row[key] = p.at(key);
      for (const auto& [key, low, high, words] : {std::tuple{"depth_mm", 0.0, 10000.0, "ますの深さ（depth_mm）は、地盤面からの深さを 0 より大きく 10,000 mm までで入れます"},
                                                  std::tuple{"invert_mm", -100000.0, 100000.0, "管底の高さ（invert_mm）は、図面の ±0 からの高さ（mm、下は −）で入れます"},
                                                  std::tuple{"top_mm", -100000.0, 100000.0, "天端の高さ（top_mm）は、図面の ±0 からの高さ（mm、下は −）で入れます"}}) {
        if (!p.contains(key) || p.at(key).is_null()) continue;
        const double v = p.at(key).is_number() ? p.at(key).get<double>() : std::nan("");
        if (!std::isfinite(v) || v < low || v > high || (low == 0.0 && v <= 0.0)) return R::failure(words);
        row[key] = v;
      }
      out["points"].push_back(row);
    }
  }
  if (j.contains("routes")) {
    if (!j.at("routes").is_array()) return R::failure("routes は配列で入れます");
    for (const auto& r : j.at("routes")) {
      if (!r.is_object()) return R::failure("routes の各行は {kind, points, pipe, slope} です");
      const auto kind = r.value("kind", std::string());
      if (!routeKinds().count(kind))
        return R::failure("排水管の種類は sewage（汚水）・rain（雨水）・combined（合流）・effluent（浄化槽からの放流管）です");
      const auto l = line(r.value("points", json()));
      if (!l) return R::failure("排水管の経路は、上流から下流へ 2 点以上の [x, y]（mm）で入れます");
      if (!oneLine(r, "pipe", 60) || !oneLine(r, "slope", 30)) return R::failure("管の種類・勾配は1行で入れます");
      json row = {{"kind", kind}, {"points", points(*l)}};
      if (!r.value("pipe", std::string()).empty()) row["pipe"] = r.at("pipe");
      if (!r.value("slope", std::string()).empty()) row["slope"] = r.at("slope");
      out["routes"].push_back(row);
    }
  }
  if (j.contains("sewers")) {
    if (!j.at("sewers").is_array()) return R::failure("sewers は配列で入れます");
    for (const auto& s : j.at("sewers")) {
      if (!s.is_object()) return R::failure("sewers の各行は {points, label} です");
      const auto l = line(s.value("points", json()));
      if (!l) return R::failure("公共下水道の本管は 2 点以上の [x, y]（mm）で入れます");
      if (!oneLine(s, "label", 100)) return R::failure("公共下水道の名前は1行で入れます");
      json row = {{"points", points(*l)}};
      if (!s.value("label", std::string()).empty()) row["label"] = s.at("label");
      out["sewers"].push_back(row);
    }
  }
  if (j.contains("retaining_walls")) {
    if (!j.at("retaining_walls").is_array()) return R::failure("retaining_walls は配列で入れます");
    for (const auto& w : j.at("retaining_walls")) {
      if (!w.is_object()) return R::failure("retaining_walls の各行は {points, height_mm, structure, existing, note} です");
      const auto l = line(w.value("points", json()));
      if (!l) return R::failure("擁壁は 2 点以上の [x, y]（mm）で入れます");
      const double h = w.contains("height_mm") && w.at("height_mm").is_number() ? w.at("height_mm").get<double>() : 0.0;
      if (!std::isfinite(h) || h < 0 || h > 20000) return R::failure("擁壁の高さは 0〜20,000 mm で入れます");
      if (!oneLine(w, "structure", 100) || !oneLine(w, "note")) return R::failure("擁壁の構造・注記は1行で入れます");
      json row = {{"points", points(*l)}, {"existing", w.value("existing", false)}};
      if (h > 0) row["height_mm"] = h;
      if (!w.value("structure", std::string()).empty()) row["structure"] = w.at("structure");
      if (!w.value("note", std::string()).empty()) row["note"] = w.at("note");
      out["retaining_walls"].push_back(row);
    }
  }
  if (j.value("no_retaining_wall", false)) {
    if (out.contains("retaining_walls")) return R::failure("擁壁を入れた時は「擁壁なし」にしません");
    out["no_retaining_wall"] = true;
  }
  // Lane septic: the public sewer or a septic tank, and the tanks as given.
  std::string disposal = j.contains("disposal") && j.at("disposal").is_string() ? j.at("disposal").get<std::string>() : "";
  if (j.contains("disposal") && !j.at("disposal").is_string())
    return R::failure("汚水の処理 disposal は public_sewer（公共下水道）・septic（浄化槽）・\"\"（未選択）です");
  if (!disposal.empty() && disposal != "public_sewer" && disposal != "septic")
    return R::failure("汚水の処理 disposal は public_sewer（公共下水道）・septic（浄化槽）・\"\"（未選択）です");
  if (j.contains("septic_tanks")) {
    if (!j.at("septic_tanks").is_array()) return R::failure("septic_tanks は配列で入れます");
    if (!j.at("septic_tanks").empty() && disposal == "public_sewer")
      return R::failure("公共下水道（disposal: public_sewer）の時は浄化槽を入れません");
    if (!j.at("septic_tanks").empty()) disposal = "septic";
    for (const auto& t : j.at("septic_tanks")) {
      if (!t.is_object())
        return R::failure("septic_tanks の各行は {at, width_mm, length_mm, name, people, people_method, model, method, "
                          "bod_removal, bod_out, coliform, zone, volumes, discharge, structure, note} です");
      const auto at = xy(t.value("at", json()));
      if (!at) return R::failure("浄化槽の位置 at は [x, y]（mm、浄化槽の中心）で入れます");
      json row = {{"at", {(*at)[0], (*at)[1]}}};
      const auto number = [&](const char* key, double lo, double hi, const char* words) -> std::optional<std::string> {
        if (!t.contains(key) || t.at(key).is_null()) return std::nullopt;
        if (!t.at(key).is_number()) return std::string(words) + "は数で入れます";
        const double v = t.at(key).get<double>();
        if (!std::isfinite(v) || v < lo || v > hi) return std::string(words) + "の値が範囲の外です";
        row[key] = v;
        return std::nullopt;
      };
      for (const auto& [key, lo, hi, words] :
           std::vector<std::tuple<const char*, double, double, const char*>>{
               {"width_mm", 0, 30000, "浄化槽の幅（mm）"}, {"length_mm", 0, 30000, "浄化槽の長さ（mm）"},
               {"people", 0.1, 100000, "処理対象人員（人）"}, {"bod_removal", 0, 100, "BOD の除去率（%）"},
               {"bod_out", 0, 10000, "放流水の BOD（mg/L）"}, {"coliform", 0, 1e9, "放流水の大腸菌数（CFU/mL）"}})
        if (const auto error = number(key, lo, hi, words)) return R::failure(*error);
      if (row.contains("width_mm") && row.at("width_mm").get<double>() <= 0) row.erase("width_mm");
      if (row.contains("length_mm") && row.at("length_mm").get<double>() <= 0) row.erase("length_mm");
      const std::string zone = t.value("zone", std::string());
      if (!zone.empty() && zone != "special" && zone != "lenient" && zone != "other")
        return R::failure("区域 zone は special（特定行政庁が衛生上特に支障があると認めて規則で指定する区域）・lenient"
                          "（特に支障がないと認めて指定する区域）・other（その他の区域）です（令第32条第1項の表）");
      if (!zone.empty()) row["zone"] = zone;
      for (const char* key : {"name", "people_method", "model", "method", "volumes", "discharge", "structure", "note"}) {
        if (!oneLine(t, key, 200)) return R::failure(std::string("浄化槽の ") + key + " は 1 行（200 字まで）で入れます");
        if (!t.value(key, std::string()).empty()) row[key] = t.at(key);
      }
      out["septic_tanks"].push_back(row);
    }
  }
  if (!disposal.empty()) out["disposal"] = disposal;
  // Lane rule13b: where the rain goes (道路側溝・公共下水道（雨水管）・敷地内浸透 ...), one line.
  if (j.contains("rain_outlet") && !j.at("rain_outlet").is_string()) return R::failure("雨水の放流先 rain_outlet は字で入れます");
  if (!oneLine(j, "rain_outlet", 100)) return R::failure("雨水の放流先は 1 行（100 字まで）で入れます");
  if (const std::string outlet = j.value("rain_outlet", std::string()); !outlet.empty()) out["rain_outlet"] = outlet;
  if (!oneLine(j, "source")) return R::failure("確認資料は1行で入れます");
  const auto source = j.value("source", std::string());
  if (!out.empty() && source.find_first_not_of(" \t") == std::string::npos)
    return R::failure("確認資料（下水道台帳・現況測量図など）が要ります");
  if (!out.empty()) out["source"] = source;
  return out.dump();
}

}  // namespace sbr::doc
