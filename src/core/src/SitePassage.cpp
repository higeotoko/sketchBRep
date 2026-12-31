// Lane refcompare1 (docs/lanes/refcompare1.md): see SitePassage.h.
#include "sbr/doc/SitePassage.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFence.h"
#include "sbr/doc/SmokeWindowless.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
using Point = std::array<double, 2>;

std::string mm(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.0f", v);
  std::string d = buf;
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}
std::optional<Point> pointOf(const json& p) {
  if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number()) return std::nullopt;
  const double x = p[0].get<double>(), y = p[1].get<double>();
  if (!std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
  return Point{x, y};
}
std::optional<std::string> lineOf(const json& j, const char* key, std::size_t most) {
  if (!j.contains(key) || j.at(key).is_null()) return std::string();
  if (!j.at(key).is_string()) return std::nullopt;
  std::string s = j.at(key).get<std::string>();
  const auto first = s.find_first_not_of(" \t"), last = s.find_last_not_of(" \t");
  s = first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
  if (s.size() > most || s.find_first_of("\r\n") != std::string::npos) return std::nullopt;
  return s;
}
double toSegment(const Point& p, const Point& a, const Point& b) {
  const double dx = b[0] - a[0], dy = b[1] - a[1], l2 = dx * dx + dy * dy;
  const double t = l2 > 0 ? std::clamp(((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / l2, 0.0, 1.0) : 0.0;
  return std::hypot(p[0] - a[0] - dx * t, p[1] - a[1] - dy * t);
}
using Edge = std::array<Point, 2>;
struct Sides {
  std::vector<Edge> roads, others;
};
Sides sidesOf(const Document& document) {
  Sides out;
  const auto& site = document.settings().siteBoundary;
  if (!site) return out;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) return out;
  const auto roads = document.siteRoadEdges(*geometry);
  const auto same = [](const gp_Pnt& p, const gp_Pnt& q) { return std::hypot(p.X() - q.X(), p.Y() - q.Y()) < 1.0; };
  const auto& v = geometry->vertices;
  for (std::size_t i = 0; i < v.size(); ++i) {
    const gp_Pnt &a = v[i], &b = v[(i + 1) % v.size()];
    bool road = false;
    for (const auto& r : roads)
      road = road || (r.road && ((same(a, r.edge[0]) && same(b, r.edge[1])) || (same(a, r.edge[1]) && same(b, r.edge[0]))));
    (road ? out.roads : out.others).push_back({Point{a.X(), a.Y()}, Point{b.X(), b.Y()}});
  }
  return out;
}
// The storeys' outlines on the lowest floor level (壁芯), as edges.
std::vector<Edge> groundWalls(const Document& document) {
  std::vector<Edge> out;
  const auto& levels = document.settings().levels;
  for (const FloorLevel& l : levels) {
    const auto loops = Modeler::enclosedOutlines(document, l.elevation);
    for (const auto& loop : loops)
      for (std::size_t i = 0; i < loop.size(); ++i) {
        const gp_Pnt &a = loop[i], &b = loop[(i + 1) % loop.size()];
        out.push_back({Point{a.X(), a.Y()}, Point{b.X(), b.Y()}});
      }
    if (!out.empty()) break;  // the first storey that has rooms: the way is on the ground
  }
  return out;
}
// The fences that will stand (not those taken down).
std::vector<Edge> fenceLines(const Document& document) {
  std::vector<Edge> out;
  for (const SiteFence& f : siteFencesOf(document).fences)
    if (f.status != "remove")
      for (std::size_t i = 1; i < f.points.size(); ++i) out.push_back({f.points[i - 1], f.points[i]});
  return out;
}
double nearest(const Point& p, const std::vector<Edge>& edges) {
  double best = 1e300;
  for (const Edge& e : edges) best = std::min(best, toSegment(p, e[0], e[1]));
  return best;
}
}  // namespace

SitePassages sitePassagesOf(const Document& document) {
  SitePassages out;
  const auto kept = normalizeSitePassages(document.settings().sitePassage);
  if (!kept) return out;
  const json j = json::parse(*kept);
  if (j.contains("entrance")) out.entrance = pointOf(j.at("entrance"));
  for (const auto& p : j.value("passages", json::array())) {
    SitePassage s;
    for (const auto& q : p.at("points")) s.points.push_back(*pointOf(q));
    s.widthMm = p.value("width_mm", 0.0);
    s.to = p.value("to", std::string("road"));
    s.note = p.value("note", std::string());
    out.passages.push_back(std::move(s));
  }
  out.source = j.value("source", std::string());
  return out;
}

Result<std::string> normalizeSitePassages(const std::string& text) {
  using R = Result<std::string>;
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return R::failure("敷地内の通路は {entrance, passages, source} の形で入れます");
  for (const auto& [key, value] : j.items())
    if (key != "entrance" && key != "passages" && key != "source") return R::failure("敷地内の通路に「" + key + "」という項目はありません");
  json out = json::object();
  if (j.contains("entrance") && !j.at("entrance").is_null()) {
    const auto p = pointOf(j.at("entrance"));
    if (!p) return R::failure("主な出入口の位置は [x, y]（mm）で入れます");
    out["entrance"] = {(*p)[0], (*p)[1]};
  }
  if (j.contains("passages")) {
    if (!j.at("passages").is_array()) return R::failure("passages は配列で入れます");
    std::size_t n = 0;
    for (const auto& p : j.at("passages")) {
      const std::string at = "通路 " + std::to_string(++n) + "：";
      if (!p.is_object()) return R::failure(at + "各行は {points, width_mm, to, note} です");
      for (const auto& [key, value] : p.items())
        if (key != "points" && key != "width_mm" && key != "to" && key != "note") return R::failure(at + "「" + key + "」という項目はありません");
      json row{{"points", json::array()}};
      std::optional<Point> last;
      if (!p.contains("points") || !p.at("points").is_array()) return R::failure(at + "出口から道までの線を、2 点以上の [x, y]（mm）で入れます");
      for (const auto& q : p.at("points")) {
        const auto v = pointOf(q);
        if (!v) return R::failure(at + "位置は [x, y]（mm）の並びで入れます");
        if (last && std::hypot((*v)[0] - (*last)[0], (*v)[1] - (*last)[1]) < 1.0) continue;
        row["points"].push_back({(*v)[0], (*v)[1]});
        last = v;
      }
      if (row["points"].size() < 2) return R::failure(at + "出口から道までの線を、2 点以上の [x, y]（mm）で入れます");
      if (p.contains("width_mm") && !p.at("width_mm").is_null()) {
        if (!p.at("width_mm").is_number()) return R::failure(at + "幅員は mm の数で入れます");
        const double w = p.at("width_mm").get<double>();
        if (!std::isfinite(w) || w < 0 || w > 30000) return R::failure(at + "幅員は 0〜30,000 mm で入れます");
        if (w > 0) row["width_mm"] = w;
      }
      const auto to = lineOf(p, "to", 20), note = lineOf(p, "note", 200);
      if (!to || (!to->empty() && *to != "road" && *to != "open_space"))
        return R::failure(at + "行き先は road（道）・open_space（公園、広場その他の空地）です");
      if (*to == "open_space") row["to"] = *to;
      if (!note) return R::failure(at + "備考は 1 行の短い字で入れます");
      if (!note->empty()) row["note"] = *note;
      out["passages"].push_back(std::move(row));
    }
  }
  const auto source = lineOf(j, "source", 300);
  if (!source) return R::failure("確認資料は 1 行で入れます");
  if (!source->empty()) out["source"] = *source;
  return out.dump();
}

std::optional<MainEntrance> mainEntrance(const Document& document) {
  const SitePassages given = sitePassagesOf(document);
  const auto walls = groundWalls(document);
  if (given.entrance) {
    MainEntrance e;
    e.given = true;
    e.at = gp_Pnt((*given.entrance)[0], (*given.entrance)[1], 0);
    // Away from the building: square to the nearest wall line, on the side away from the building's middle.
    e.out = gp_Vec(0, -1, 0);
    double best = 1e300, cx = 0, cy = 0;
    for (const Edge& w : walls) cx += w[0][0] / walls.size(), cy += w[0][1] / walls.size();
    for (const Edge& w : walls) {
      const double d = toSegment(*given.entrance, w[0], w[1]), l = std::hypot(w[1][0] - w[0][0], w[1][1] - w[0][1]);
      if (d >= best || l < 1.0) continue;
      best = d;
      gp_Vec out((w[1][1] - w[0][1]) / l, -(w[1][0] - w[0][0]) / l, 0);
      if (out.Dot(gp_Vec((w[0][0] + w[1][0]) / 2 - cx, (w[0][1] + w[1][1]) / 2 - cy, 0)) < 0) out.Reverse();
      e.out = out;
    }
    return e;
  }
  std::optional<MainEntrance> out;
  double width = 0;
  const RoomOpeningInputs inputs = roomOpeningsAlone(document);
  for (const RoomOpeningInput& r : inputs.rooms) {
    if (r.room.kind != "entrance") continue;
    for (const std::size_t i : r.openingIndices) {
      if (i >= inputs.openings.size()) continue;
      const OpeningRow& o = inputs.openings[i];
      if (o.kind != "door" || o.inner || o.width <= width) continue;
      gp_Vec normal(o.normal.X(), o.normal.Y(), 0);
      if (normal.Magnitude() < 0.5) continue;
      normal.Normalize();
      if (normal.Dot(gp_Vec(r.room.at, gp_Pnt(o.center.X(), o.center.Y(), r.room.at.Z()))) < 0) normal.Reverse();
      width = o.width;
      out = MainEntrance{o.center, normal, o.mark, o.openingId, false};
    }
  }
  if (out) return out;
  // No room of the kind 玄関 (its 土間 a part of another room): the widest outer door with a porch before it (not steps or a
  // slope alone: a back door has those).
  for (const PorchInfo& p : porchesIn(document)) {
    if (p.spec.type == "ground" || p.slope() || !document.isVisible(p.id)) continue;
    for (const OpeningRow& o : inputs.openings) {
      if (o.kind != "door" || o.inner || o.host != p.spec.host || o.width <= width) continue;
      const double dx = o.center.X() - p.face.X(), dy = o.center.Y() - p.face.Y();
      const double along = dx * p.along.X() + dy * p.along.Y(), across = dx * p.out.X() + dy * p.out.Y();
      if (along < p.u0 || along > p.u1 || std::abs(across) > 400.0) continue;
      width = o.width;
      out = MainEntrance{o.center, gp_Vec(p.out.X(), p.out.Y(), 0), o.mark, o.openingId, false};
    }
  }
  return out;
}

SitePassageReview sitePassageReview(const Document& document) {
  SitePassageReview out;
  // 令第127条 → 法第35条.
  const int storeys = static_cast<int>(buildingStoreys(document).size());  // lane codereview2: the one count of every article (not RFL, nor a frame's second 1FL)
  const AreaTable areas = areaTable(document);
  const double total = areas.legalTotal / 1e6;
  const bool areaKnown = legalFloorKnown(areas);  // lane lawsafe1: not a part of the storeys as the whole
  std::vector<std::string> why, open;
  if (storeys >= 3) why.push_back("階数 " + std::to_string(storeys));
  if (total > 1000.0) why.push_back("延べ面積 1,000 m² 超");
  // Lane codereview2: nothing to count is not 「対象外」.
  if (storeys == 0) open.push_back("階数（階のレベル）が未入力");
  if (total <= 0) open.push_back("延べ面積が出ない（壁で閉じた階が無い）");
  else if (!areaKnown) open.push_back("床面積を読めない階がある（壁の囲いを閉じる）");
  {
    const auto outline = projectOutline(document);
    const auto it = outline.find("main_use");
    const std::string use = it == outline.end() ? std::string() : it->second;
    const auto has = [&](std::initializer_list<const char*> words) {
      return std::any_of(words.begin(), words.end(), [&](const char* w) { return use.find(w) != std::string::npos; });
    };
    // Named in 法別表第一（い）欄（一）〜（四） itself; any other use that is not a house is asked (令第115条の3 adds more).
    if (has({"共同住宅", "寄宿舎", "下宿", "ホテル", "旅館", "病院", "学校", "体育館", "劇場", "映画館", "演芸場", "観覧場", "公会堂", "集会場", "百貨店",
             "展示場", "キャバレー", "ナイトクラブ", "ダンスホール", "遊技場"}))
      why.push_back("用途（" + use + "）が法別表第一（い）欄の特殊建築物");
    else if (use.empty()) open.push_back("主要用途が未入力");
    else if (use.find("住宅") == std::string::npos || has({"兼", "併用", "店舗", "事務所"}))
      open.push_back("用途（" + use + "）が法別表第一（い）欄（一）〜（四）項の特殊建築物に当たるか");
  }
  {
    const WindowlessRooms daylight = daylightWindowlessRooms(document);
    if (!daylight.windowless.empty()) why.push_back("採光の無窓の居室（令第116条の2第1項第一号）：" + daylight.windowless);
    if (!daylight.unknown.empty()) open.push_back("採光の無窓か決められない居室：" + daylight.unknown);
    std::string undecided;  // lane lawsafe1: as the row of 令第117条
    for (const RoomRow& r : roomSchedule(document).rows)
      if (r.daylightKind.empty() && !isVoidRoom(r.name, r.use)) undecided += (undecided.empty() ? "" : "、") + r.name;
    if (!undecided.empty()) open.push_back("居室の区分が決まっていない室：" + undecided);
    std::string windowless, unknown;
    for (const SmokeRoom& r : smokeWindowlessReview(document).rooms) {
      if (r.state == "無窓") windowless += (windowless.empty() ? "" : "、") + r.name;
      if (r.state == "未判定") unknown += (unknown.empty() ? "" : "、") + r.name;
    }
    if (!windowless.empty()) why.push_back("排煙の無窓の居室（同項第二号）：" + windowless);
    if (!unknown.empty()) open.push_back("排煙の無窓か決められない居室：" + unknown);
  }
  const auto joined = [](const std::vector<std::string>& v) {
    std::string s;
    for (const auto& w : v) s += (s.empty() ? "" : "、") + w;
    return s;
  };
  out.applies = !why.empty() ? "適用" : !open.empty() ? "未判定" : "対象外";
  out.reason = !why.empty() ? joined(why) : !open.empty() ? joined(open) : "法第35条に掲げる建築物に当たりません（階数・延べ面積・用途・無窓の居室から）";
  const bool small = areaKnown && storeys > 0 && storeys <= 3 && total > 0 && total < 200.0 - 1e-6;  // lane ruleedge1: 200 itself, turned, is not under it
  out.requiredMm = small ? 900.0 : 1500.0;
  out.requiredWhy = small ? "階数 3 以下・延べ面積 200 m² 未満" : "階数 4 以上、又は延べ面積 200 m² 以上（延べ面積が分からない時も）";

  const SitePassages given = sitePassagesOf(document);
  const Sides sides = sidesOf(document);
  const auto walls = groundWalls(document), fences = fenceLines(document);
  bool below = false, missing = false, ask = false;
  for (const SitePassage& p : given.passages) {
    std::string state, words = p.widthMm > 0 ? "幅員 " + mm(p.widthMm) + " mm" : std::string("幅員 未入力");
    if (p.widthMm <= 0) state = "未入力", missing = true;
    else if (p.widthMm + 1e-6 < out.requiredMm) state = "参考値未満", below = true;
    // Where it leads, and what stands within its width (past its start, which is at the building's door).
    std::vector<std::string> doubts;
    if (p.to == "road") {
      if (sides.roads.empty()) doubts.push_back("道路の辺が未入力");
      else if (nearest(p.points.back(), sides.roads) > 100.0) doubts.push_back("道の境界まで届いていない");
    }
    if (p.widthMm > 0) {
      const double half = p.widthMm / 2;
      bool wall = false, edge = false, fence = false;
      double run = 0;
      for (std::size_t i = 1; i < p.points.size(); ++i) {
        const Point &a = p.points[i - 1], &b = p.points[i];
        const double l = std::hypot(b[0] - a[0], b[1] - a[1]);
        const int steps = std::max(1, static_cast<int>(std::ceil(l / 50.0)));
        for (int k = 0; k <= steps; ++k) {
          const double t = static_cast<double>(k) / steps;
          const Point at{a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t};
          if (run + l * t > half + 100.0 && nearest(at, walls) < half - 1.0) wall = true;
          if (nearest(at, sides.others) < half - 1.0) edge = true;
          if (nearest(at, fences) < half - 1.0) fence = true;
        }
        run += l;
      }
      if (wall) doubts.push_back("幅の中に建物の壁（壁芯）がかかる");
      if (fence) doubts.push_back("幅の中に塀がかかる");
      if (edge) doubts.push_back("幅の中に隣地境界線がかかる");
    }
    for (const auto& d : doubts) words += "、" + d;
    if (!doubts.empty()) {
      ask = true;
      if (state.empty()) state = "要確認";
    }
    if (state.empty()) state = "参考値以上";
    out.states.push_back(state);
    out.words.push_back(words);
  }
  if (given.passages.empty()) missing = true;
  out.state = out.applies == "対象外" ? "対象外" : missing ? "未入力" : below ? "参考値未満" : ask || out.applies == "未判定" ? "要確認" : "参考値以上";
  return out;
}

std::vector<std::array<double, 2>> sitePassageCandidate(const Document& document) {
  const auto entrance = mainEntrance(document);
  const Sides sides = sidesOf(document);
  if (!entrance || sides.roads.empty()) return {};
  const Point at{entrance->at.X(), entrance->at.Y()};
  // Straight out, where that meets a road's side before any other side of the site.
  double first = 1e300, firstOther = 1e300;
  const auto meet = [&](const Edge& e) {
    const double sx = e[1][0] - e[0][0], sy = e[1][1] - e[0][1], dx = entrance->out.X(), dy = entrance->out.Y();
    const double den = dx * sy - dy * sx;
    if (std::abs(den) < 1e-9) return 1e300;
    const double wx = e[0][0] - at[0], wy = e[0][1] - at[1];
    const double t = (wx * sy - wy * sx) / den, u = (wx * dy - wy * dx) / den;
    return t > 1.0 && u >= 0 && u <= 1 ? t : 1e300;
  };
  for (const Edge& e : sides.roads) first = std::min(first, meet(e));
  for (const Edge& e : sides.others) firstOther = std::min(firstOther, meet(e));
  const auto rounded = [](double x, double y) { return Point{std::round(x), std::round(y)}; };
  if (first < 1e299 && first <= firstOther) return {rounded(at[0], at[1]), rounded(at[0] + entrance->out.X() * first, at[1] + entrance->out.Y() * first)};
  // Else out (1 m, or half way to the side in front) and to the nearest road.
  const double step = std::min(1000.0, firstOther < 1e299 ? firstOther / 2 : 1000.0);
  const Point turn{at[0] + entrance->out.X() * step, at[1] + entrance->out.Y() * step};
  double best = 1e300;
  Point end = turn;
  for (const Edge& e : sides.roads) {
    const double dx = e[1][0] - e[0][0], dy = e[1][1] - e[0][1], l2 = dx * dx + dy * dy;
    if (l2 <= 0) continue;
    const double t = std::clamp(((turn[0] - e[0][0]) * dx + (turn[1] - e[0][1]) * dy) / l2, 0.0, 1.0);
    const Point p{e[0][0] + dx * t, e[0][1] + dy * t};
    const double d = std::hypot(p[0] - turn[0], p[1] - turn[1]);
    if (d < best) best = d, end = p;
  }
  return {rounded(at[0], at[1]), rounded(turn[0], turn[1]), rounded(end[0], end[1])};
}

PermitCheck sitePassageCheck(const Document& document) {
  const SitePassageReview r = sitePassageReview(document);
  PermitCheck c;
  c.item = "敷地内の通路（令第128条）";
  c.state = r.applies == "適用" ? r.state : r.applies == "対象外" ? "対象外" : "要確認";
  c.attention = c.state != "対象外" && c.state != "参考値以上";
  if (r.applies == "対象外") {
    c.details = "令第127条により、第5章第6節（敷地内の避難上必要な通路等）は当たりません：" + r.reason + "。";
  } else {
    c.details = (r.applies == "適用" ? "令第127条で当たります：" : "令第127条で当たるかを決められません：") + r.reason +
                "。当たる時は、屋外への出口から道又は公園、広場その他の空地まで、幅員 " + mm(r.requiredMm) + " mm 以上の通路が要ります（" + r.requiredWhy + "）。";
    for (std::size_t i = 0; i < r.words.size(); ++i) c.details += "\n通路 " + std::to_string(i + 1) + "：" + r.states[i] + "（" + r.words[i] + "）";
    if (r.words.empty()) c.details += "\n通路：未入力。申請 › 敷地・配置図 › 敷地内の通路・主な出入口を入れる で、出口から道までの線と幅員を入れると配置図に出ます。";
    c.details += "\n幅員は入れた値との比べで、適合の判定ではありません（令第127条・第128条、e-Gov 2026-12-24 確認）。";
  }
  return c;
}

std::string sitePassageJson(const Document& document) {
  json out = json::parse(document.settings().sitePassage, nullptr, false);
  if (!out.is_object()) out = json::object();
  const SitePassageReview r = sitePassageReview(document);
  json rows = json::array();
  for (std::size_t i = 0; i < r.words.size(); ++i) rows.push_back({{"state", r.states[i]}, {"text", r.words[i]}});
  json result{{"given", out},
              {"review", {{"applies", r.applies}, {"reason", r.reason}, {"required_mm", r.requiredMm}, {"required_why", r.requiredWhy}, {"state", r.state}, {"passages", rows}}},
              {"candidate_points", sitePassageCandidate(document)},
              {"basis", "建築基準法施行令 第127条・第128条、規則第1条の3 表二（e-Gov 2026-12-24 確認）。比べであり、適合の判定ではない"}};
  if (const auto e = mainEntrance(document))
    result["main_entrance"] = {{"at", {e->at.X(), e->at.Y()}}, {"out", {e->out.X(), e->out.Y()}}, {"mark", e->mark}, {"given", e->given}};
  return result.dump();
}
}  // namespace sbr::doc
