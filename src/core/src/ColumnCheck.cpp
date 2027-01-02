#include "sbr/doc/ColumnCheck.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <tuple>

#include <nlohmann/json.hpp>

#include "sbr/BearingWallLayout.h"  // lane codereview16
#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionWall.h"  // lane lawsafe1: the order of the floors
#include "sbr/doc/Roofing.h"  // docs/lanes/owner-small.md
#include "sbr/doc/BeamCheck.h"  // lane colsize: 告示1452号 (Fc)
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"  // lane lawaudit3: the rooms' uses
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StandardSpecs.h"  // lane stdspec3
#include "sbr/draw/HardwareShapes.h"  // lane jointdraw1
#include "JointFigures.h"  // lane structfix1
#include "JointPlaces.h"
#include "sbr/doc/WoodJoints.h"

namespace sbr::doc {

namespace {
// Each column part: role, sides, from and to (Z, mm); a through column split at the floor levels.
struct ColumnPart {
  std::string role;
  double width, depth, from, to;
  double x = 0, y = 0;  // docs/329: where it stands
  std::string id;       // lane visual1: the member (take_off's part id)
};
std::vector<ColumnPart> columnParts(const Document& document) {
  std::vector<ColumnPart> out;
  const auto made = construction::takeOff(document);
  if (!made) return out;
  const auto report = nlohmann::json::parse(*made, nullptr, false);
  if (!report.is_object() || !report.contains("parts")) return out;
  std::vector<double> floors;  // lane lawsafe1: one level per storey (a second 2FL cut the column twice), no 地階
  for (const FloorLevel& l : storeysAboveGround(document)) floors.push_back(l.elevation);
  // Lane auditfix2 (審査の目 B-3): the 横架材 (胴差・床梁) a through column meets at a storey: the clear distance ends at their
  // underside and starts at their top (令第43条第1項 「横架材の相互間の垂直距離」), not at the floor. The shallowest of them: the
  // longest distance of the two directions.
  std::vector<Bnd_Box> beams;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || (kind->second != "rim_beam" && kind->second != "floor_beam") || o.shape.IsNull()) continue;
    if (const Bnd_Box b = construction::lineBounds(document, o); !b.IsVoid()) beams.push_back(b);
  }
  const auto met = [&](double x, double y, double half, double floor) -> std::optional<std::pair<double, double>> {
    std::optional<std::pair<double, double>> out;  // the highest underside, the lowest top
    for (const Bnd_Box& b : beams) {
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      if (x < lo.X() - half - 1 || x > hi.X() + half + 1 || y < lo.Y() - half - 1 || y > hi.Y() + half + 1) continue;
      if (hi.Z() > floor + 30 || hi.Z() < floor - 200) continue;
      out = {out ? std::max(out->first, lo.Z()) : lo.Z(), out ? std::min(out->second, hi.Z()) : hi.Z()};
    }
    return out;
  };
  for (const auto& part : report.at("parts")) {
    const std::string role = part.value("role", std::string());
    if (role != "column" && role != "through_column") continue;
    if (!part.at("length_mm").is_number() || !part.at("width_mm").is_number() || !part.at("depth_mm").is_number()) continue;
    if (!part.contains("position") || !part.at("position").is_array()) continue;
    const double length = part.at("length_mm").get<double>();
    const double width = part.at("width_mm").get<double>(), depth = part.at("depth_mm").get<double>();
    if (!(length > 0 && width > 0 && depth > 0)) continue;
    const double mid = part.at("position")[2].get<double>();
    const double px = part.at("position")[0].get<double>(), py = part.at("position")[1].get<double>();
    std::vector<std::pair<double, double>> stops{{mid - length / 2, mid - length / 2}};  // (a piece ends, the next starts)
    // Lane sectab (例題H の 2 回目の比べ 申6): split at the upper storeys' floors (the 胴差 there), not at the lowest
    // storey's: its floor is on the 大引, no 横架材 of the column, and a column from the sill split there left a 40 mm
    // piece counted as a column of its own (横架材間 40 mm).
    if (role == "through_column")
      for (std::size_t k = 1; k < floors.size(); ++k)
        if (floors[k] > mid - length / 2 + 1 && floors[k] < mid + length / 2 - 1)
          stops.push_back(met(px, py, std::min(width, depth) / 2, floors[k]).value_or(std::pair{floors[k], floors[k]}));
    stops.push_back({mid + length / 2, mid + length / 2});
    for (std::size_t i = 0; i + 1 < stops.size(); ++i)
      out.push_back({role, width, depth, stops[i].second, stops[i + 1].first, px, py, part.value("id", std::string())});
  }
  return out;
}
}  // namespace

std::string cornerColumnWords(const CornerColumns& corners) {
  return "2 階の外側の隅 " + std::to_string(corners.corners) + " か所のうち通し柱 " + std::to_string(corners.through) + " か所" +
         (corners.oneStorey > 0 ? "。ほかに上に 2 階の無い隅（下屋）" + std::to_string(corners.oneStorey) + " か所" : std::string());
}

CornerColumns cornerColumns(const Document& document) {
  CornerColumns out;
  const auto storeys = buildingStoreys(document);  // 令第43条第5項 「階数が二以上の建築物」 (lane lawaudit1: not RFL)
  const auto parts = columnParts(document);
  if (storeys.size() < 2 || parts.empty()) return out;
  out.applies = true;
  using At = std::pair<long long, long long>;
  // The distinct plan positions (to 1 mm) and whether a through column stands at each; and which have a column over them in the
  // second storey.
  std::vector<double> over;  // lane lawaudit1: the storeys, low to high; lane codereview4: not a basement's
  for (const FloorLevel& l : storeys)
    if (!levelIsBasement(document, l)) over.push_back(l.elevation);
  std::map<At, bool> at, upper;
  for (const ColumnPart& p : parts) {
    const At xy{std::llround(p.x), std::llround(p.y)};
    at[xy] = at[xy] || p.role == "through_column";
    if (over.size() >= 2 && std::max(p.from, p.to) > over[1] + 1000.0) upper[xy] = true;
  }
  // Andrew's monotone chain: the hull's corners (collinear points left out).
  const auto cross = [](const auto& o, const auto& a, const auto& b) {
    return static_cast<double>(a.first - o.first) * static_cast<double>(b.second - o.second) -
           static_cast<double>(a.second - o.second) * static_cast<double>(b.first - o.first);
  };
  const auto hullOf = [&](const std::map<At, bool>& of) {
    std::vector<At> points, hull;
    for (const auto& [xy, unused] : of) points.push_back(xy);  // (a map: sorted)
    if (points.size() < 3) return points;
    for (int pass = 0; pass < 2; ++pass) {
      const std::size_t start = hull.size();
      for (const auto& p : points) {
        while (hull.size() >= start + 2 && cross(hull[hull.size() - 2], hull.back(), p) <= 0) hull.pop_back();
        hull.push_back(p);
      }
      hull.pop_back();
      std::reverse(points.begin(), points.end());
    }
    return hull;
  };
  // Lane review10: the corners are the two-storey part's (the second storey's columns' outer corners): a one-storey part (下屋)
  // beside it made its own corners the building's and hid the second storey's behind them. The corners of the 下屋 are told apart.
  for (const At& corner : hullOf(upper.empty() ? at : upper)) {
    ++out.corners;
    out.through += at[corner] ? 1 : 0;
  }
  if (!upper.empty())
    for (const At& corner : hullOf(at)) out.oneStorey += upper.count(corner) == 0;
  return out;
}

std::optional<double> clearDistanceIn(const Document& document, double z0, double z1) {
  std::optional<double> out;
  for (const ColumnPart& p : columnParts(document)) {
    const double mid = (p.from + p.to) / 2;
    if (mid < z0 || mid >= z1) continue;
    out = std::max(out.value_or(0.0), p.to - p.from);
  }
  return out;
}

std::string columnPairWords(const Document& document, double z0, double z1) {
  double least = 0, leastLongest = 0, longest = 0, longestSize = 0;
  const auto parts = columnParts(document);
  const auto each = [&](const auto& take) {
    for (const ColumnPart& p : parts) {
      const double mid = (p.from + p.to) / 2;
      if (mid >= z0 && mid < z1) take(std::min(p.width, p.depth), p.to - p.from);
    }
  };
  each([&](double size, double) { least = least > 0 ? std::min(least, size) : size; });
  each([&](double size, double length) {
    if (std::abs(size - least) < 0.5) leastLongest = std::max(leastLongest, length);
    // (of columns as long as the longest, the smallest)
    if (length > longest + 0.5 || (length > longest - 0.5 && size < longestSize)) longestSize = size;
    longest = std::max(longest, length);
  });
  if (least <= 0 || longestSize <= least + 0.5) return {};
  char text[240];
  std::snprintf(text, sizeof text, "小径が一番小さい柱（%.0f mm）の横架材間は最大 %.3f m、横架材間が一番長い柱（%.3f m）の小径は %.0f mm（別の柱）", least,
                leastLongest / 1000.0, longest / 1000.0, longestSize);
  return text;
}

namespace {
std::string withoutSpaces(std::string text) {
  for (const char* space : {" ", "\u3000"})
    for (std::size_t at; (at = text.find(space)) != std::string::npos;) text.erase(at, std::string(space).size());
  return text;
}
// The species a row of 告示1452号 names ("あかまつ、くろまつ及びべいまつ" → each one).
std::vector<std::string> speciesOf(const std::string& names) {
  std::vector<std::string> out;
  std::string rest = names;
  for (const char* sep : {"及び"})
    for (std::size_t at; (at = rest.find(sep)) != std::string::npos;) rest.replace(at, std::string(sep).size(), "、");
  for (std::size_t from = 0;;) {
    const std::size_t at = rest.find("、", from);
    out.push_back(withoutSpaces(rest.substr(from, at == std::string::npos ? std::string::npos : at - from)));
    if (at == std::string::npos) break;
    from = at + std::string("、").size();
  }
  return out;
}
}  // namespace

std::string timberRowFromMaterial(const std::string& material, const std::string& grade) {
  const std::string species = withoutSpaces(material), g = withoutSpaces(grade);
  if (species.empty() || g.empty()) return {};
  std::vector<std::string> found;
  for (const TimberStrengthRow& r : timberStrengthRows()) {
    const auto names = speciesOf(r.species);
    if (std::find(names.begin(), names.end(), species) == names.end()) continue;
    bool same = false;
    if (r.kind == "無等級材") same = g == "無等級" || g == "無等級材";
    else if (r.kind == "機械等級区分") same = g == r.grade || g == "機械等級区分" + r.grade;
    else {
      const std::string rowGrade = withoutSpaces(r.grade);  // 甲種構造材一級
      std::string shortGrade = rowGrade;                    // 甲種一級
      if (const auto at = shortGrade.find("構造材"); at != std::string::npos) shortGrade.erase(at, std::string("構造材").size());
      same = g == rowGrade || g == shortGrade || g == "目視等級区分" + rowGrade;
    }
    if (same) found.push_back(r.id);
  }
  return found.size() == 1 ? found.front() : std::string();
}

double bucklingDiameterMm(double l, double wd, double ae, double fc, int* range) {
  // 国住指第147号 別紙 p.2〜3: P = Wd·Ae (N) over the long-term allowable compressive stress 1.1Fc/3 (N/mm²) is the area a
  // column not buckling needs; u its square's side. de/l ≥ 1/8.66 (λ ≤ 30): de = u. 1/28.87 ≤ de/l < 1/8.66: de = l/75.05 +
  // √((l/75.05)² + u²/1.3). de/l < 1/28.87 (λ > 100): de = ⁴√(12 l²/3000 · u²). The ranges are read on de; as functions of u
  // they are u ≥ l/8.66 and u < l/52.70 (the 表計算ツール's own test, the same boundary: (12 l²/3000·u²)^¼ = l/28.87 there).
  const double u2 = wd * ae / (1.1 / 3.0 * fc), u = std::sqrt(u2);
  int which = 2;
  double de = l / 75.05 + std::sqrt((l / 75.05) * (l / 75.05) + u2 / 1.3);
  if (u >= l / 8.66) which = 1, de = u;
  else if (u < l / 52.70) which = 3, de = std::pow(12.0 * l * l / 3000.0 * u2, 0.25);
  if (range) *range = which;
  return de;
}

std::optional<std::string> columnMaterialRow(const Document& document, const std::string& role) {
  const auto materials = nlohmann::json::parse(document.settings().structuralMaterials, nullptr, false);
  if (!materials.is_array()) return std::nullopt;
  for (const std::string& want : {role, std::string("default")})
    for (const auto& m : materials)
      if (m.is_object() && m.value("role", std::string()) == want) return timberRowFromMaterial(m.value("material", std::string()), m.value("grade", std::string()));
  return std::nullopt;
}

ColumnSizeRoute columnSizeRouteOf(const Document& document) {
  ColumnSizeRoute out;
  const auto wall = nlohmann::json::parse(document.settings().wallCalculation, nullptr, false);
  if (!wall.is_object() || !wall.contains("column_size") || !wall.at("column_size").is_object()) return out;
  const auto& c = wall.at("column_size");
  out.route = c.value("route", std::string("notice")) == "actual_load" ? "actual_load" : "notice";
  if (c.contains("ae_m2") && c.at("ae_m2").is_number() && c.at("ae_m2").get<double>() > 0) {
    out.aeM2 = c.at("ae_m2").get<double>();
    out.aeSource = c.value("ae_source", std::string());
  }
  char text[64];
  if (c.contains("fc_n_mm2") && c.at("fc_n_mm2").is_number() && c.at("fc_n_mm2").get<double>() > 0) {
    out.fcNmm2 = c.at("fc_n_mm2").get<double>();
    out.fcSource = c.value("fc_source", std::string());
  } else if (const auto* row = timberStrengthRow(c.value("fc_row", std::string())); row && row->fc > 0 && row->source.empty()) {  // lane wood2: 告示1452号's rows only
    out.fcRow = row->id;
    out.fcNmm2 = row->fc;
    std::snprintf(text, sizeof text, "%.1f", row->fc);
    out.fcSource = "平成12年建設省告示第1452号 " + row->kind + " " + row->species + (row->grade.empty() ? "" : " " + row->grade) + "（Fc " + text + "）";
  } else {
    // The 構造材料 the person gave: the columns' own row (柱・通し柱), else 全般 (default).
    const auto materials = nlohmann::json::parse(document.settings().structuralMaterials, nullptr, false);
    if (materials.is_array())
      for (const char* role : {"column", "through_column", "default"}) {
        for (const auto& m : materials) {
          if (!m.is_object() || m.value("role", std::string()) != role) continue;
          const std::string id = timberRowFromMaterial(m.value("material", std::string()), m.value("grade", std::string()));
          if (const auto* row = timberStrengthRow(id)) {
            out.fcRow = row->id;
            out.fcNmm2 = row->fc;
            out.fcFromMaterials = true;
            std::snprintf(text, sizeof text, "%.1f", row->fc);
            out.fcSource = "構造材料の入力（" + std::string(std::string(role) == "default" ? "全般" : std::string(role) == "column" ? "柱" : "通し柱") +
                           "：" + m.value("material", std::string()) + " " + m.value("grade", std::string()) + "）→ 平成12年建設省告示第1452号 " +
                           row->kind + " " + row->species + (row->grade.empty() ? "" : " " + row->grade) + "（Fc " + text + "）";
          }
        }
        if (out.fcNmm2) {
          // structaudit1: one Fc for the whole table: with a 通し柱 of a weaker 構造材料 than the 柱, that one
          if (const auto through = std::string(role) == "column" ? columnMaterialRow(document, "through_column") : std::nullopt)
            if (const auto* weaker = timberStrengthRow(*through); weaker && weaker->fc < *out.fcNmm2) {
              out.fcRow = weaker->id;
              out.fcNmm2 = weaker->fc;
              std::snprintf(text, sizeof text, "%.1f", weaker->fc);
              out.fcSource = "構造材料の入力（柱と通し柱の低い方：通し柱）→ 平成12年建設省告示第1452号 " + weaker->kind + " " + weaker->species +
                             (weaker->grade.empty() ? "" : " " + weaker->grade) + "（Fc " + text + "）";
            }
          break;
        }
      }
  }
  return out;
}

// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): the drawing set asks for the columns' rows three times (whether
// there are any, the 構造詳細図's specifications, the 柱の小径's table; 0.6 s each on 例題H): kept with the document while
// it is the same (Document::kept).
static std::vector<ColumnRow> columnRowsMade(const Document& document);

// ---- Lane lawaudit3: the floors' live load for the columns (令第85条第1項の表, read on 2026-12-31 from
// https://laws.e-gov.go.jp/api/2/law_data/325CO0000000338?elm=MainProvision-Article_85, revision 325CO0000000338_20261124_508CO0000000355).
namespace {
constexpr double kSeismicLive = 600;  // （一）（は）: what the app's own Σwi has, and what a Σwi given is taken to have
struct LiveRow {
  const char* name;
  double column;  // （ろ）
};
LiveRow liveRow(const ColumnLiveRead& read, bool crowd, bool shop) {
  switch (read.row) {
    case 2: return {"（二）事務室", 1800};
    case 3: return {"（三）教室", 2100};
    case 4: return {"（四）店舗の売場", 2400};
    case 5: return read.fixedSeats ? LiveRow{"（五）客席・集会室（固定席）", 2600} : LiveRow{"（五）客席・集会室（その他）", 3200};
    case 6: return {"（六）自動車車庫", 3900};
    case 7: return crowd ? LiveRow{"（七）廊下・玄関・階段", 3200} : LiveRow{"（一）住宅の室", 1300};
    case 8: return shop ? LiveRow{"（八）バルコニー（学校・店舗）", 2400} : LiveRow{"（一）住宅の室", 1300};
    default: return {"（一）住宅の室", 1300};
  }
}
std::string plain(double v, const char* format) {
  char text[48];
  std::snprintf(text, sizeof text, format, v);
  return text;
}
}  // namespace

ColumnLiveRead columnLiveRead(const std::string& name, const std::string& use, const std::string& kind) {
  const std::string all = name + "　" + use;
  const auto has = [&](std::initializer_list<const char*> words) {
    return std::any_of(words.begin(), words.end(), [&](const char* w) { return all.find(w) != std::string::npos; });
  };
  if (has({"吹抜", "吹き抜"})) return {0, false};
  // Not in the table (第1項: 実況に応じて計算する; 第3項: 倉庫業): asked for before the words below, which some of them hold.
  if (has({"飲食店", "喫茶", "レストラン", "美容", "理容", "診療", "診察", "処置室", "待合", "工場", "作業場", "倉庫業", "書庫", "機械室", "体育", "道場"})) return {-1, false};
  // Two of them in one name: the heavier.
  if (has({"車庫", "ガレージ", "カーポート", "駐車"})) return {6, false};
  if (has({"劇場", "映画館", "演芸場", "観覧場", "公会堂", "集会", "客席"})) return {5, has({"固定席"})};
  if (has({"売場", "売り場", "店舗", "百貨店"})) return {4, false};
  if (has({"教室"})) return {3, false};
  if (has({"事務", "オフィス"})) return {2, false};
  if (has({"バルコニー", "ベランダ", "屋上"})) return {8, false};
  // A dwelling's room by its use when one is written (a name kept from before does not make up for a use that cannot be read), else by its name.
  const std::string& own = use.empty() ? name : use;
  const std::string read = kind.empty() ? guessRoomKind(own, "") : kind;
  if (read == "hall" || read == "entrance") return {7, false};
  if (!read.empty() && read != "other") return {1, false};
  // The rest of a dwelling's rooms; the table has no row of its own for them.
  const auto says = [&](std::initializer_list<const char*> words) {
    return std::any_of(words.begin(), words.end(), [&](const char* w) { return own.find(w) != std::string::npos; });
  };
  if (says({"床の間", "押し入れ", "物置", "客間", "居室", "食事", "家事", "家族", "食品庫", "パントリー", "土間", "シューズ", "下足", "ロフト", "小屋裏", "仏間", "茶の間", "縁側", "広縁",
           "サンルーム", "趣味", "勉強", "学習", "予備室", "前室", "洗濯", "ランドリー", "ユーティリティ", "脱衣", "子供", "子ども", "病室", "主室", "室内干", "物干", "スタディ", "ワークスペース", "ファミリー",
           "フリースペース", "ヌック", "畳", "住宅", "住戸", "ポーチ", "配管", "パイプ", "PS"}))
    return {1, false};
  // No use written at all: the app's house. A use written that is none of these is not guessed at.
  return {use.empty() ? 1 : -1, false};
}

std::vector<ColumnLive> columnLives(const Document& document) {
  std::vector<double> at;
  for (const FloorLevel& l : storeysAboveGround(document)) at.push_back(l.elevation);
  std::vector<ColumnLive> out(at.size());
  if (at.empty()) return out;
  struct Room {
    std::size_t storey;
    std::string name;
    double m2;
    ColumnLiveRead read;
  };
  std::vector<Room> rooms;
  bool crowd = false, shop = false;  // （三）〜（五） in the building; （三）・（四）
  for (const RoomInfo& r : Modeler::roomsIn(document)) {
    const Object* marker = document.find(r.id);
    const RoomFinish finish = marker ? roomFinishOf(*marker) : RoomFinish{};
    const std::string use = finish.use.empty() ? finish.useName : finish.useName.empty() ? finish.use : finish.use + "　" + finish.useName;
    const ColumnLiveRead read = columnLiveRead(r.name, use, finish.kind);
    crowd |= read.row >= 3 && read.row <= 5, shop |= read.row == 3 || read.row == 4;
    std::size_t storey = at.size();
    for (std::size_t i = 0; i < at.size(); ++i)
      if (at[i] <= r.at.Z() + 500) storey = i;
    if (storey < at.size() && read.row != 0) rooms.push_back({storey, use.empty() ? r.name : r.name + "（" + use + "）", r.closed ? r.centreArea / 1e6 : 0.0, read});
  }
  for (const Room& r : rooms) {
    ColumnLive& live = out[r.storey];
    if (r.read.row < 0) {
      live.missing += (live.missing.empty() ? "" : "・") + r.name;
      continue;
    }
    const LiveRow row = liveRow(r.read, crowd, shop);
    auto found = std::find_if(live.uses.begin(), live.uses.end(), [&](const ColumnLiveUse& u) { return u.row == row.name; });
    if (found == live.uses.end()) found = live.uses.insert(live.uses.end(), ColumnLiveUse{row.name, row.column, 0, ""});
    found->m2 += r.m2;
    found->rooms += (found->rooms.empty() ? "" : "・") + r.name;
  }
  for (ColumnLive& live : out)
    if (!live.missing.empty()) live.missing = "室「" + live.missing + "」の用途が令第85条の表に読めないので、柱の計算の積載荷重が決まりません（室の用途を直すか、柱の小径の Wd を出典つきで直に入れます）";
  return out;
}

double columnLiveMoreKn(const ColumnLive& live, double seismicNm2, double floorM2, std::string* words) {
  const std::string seismic = plain(seismicNm2, "%.0f");
  double heaviest = live.uses.empty() ? 1300 : 0;
  std::string row = "（一）住宅の室";
  for (const ColumnLiveUse& u : live.uses)
    if (u.column > heaviest) heaviest = u.column, row = u.row;
  const auto more = [&](double column) { return std::max(0.0, column - seismicNm2); };
  const auto part = [&](const std::string& name, double column, double m2) {
    return "令第85条の表" + name + "（ろ）" + plain(column, "%.0f") + " − 地震用 " + seismic + " ＝ " + plain(more(column), "%.0f") + " N/m² × " + plain(m2, "%.2f") + " m²";
  };
  if (live.uses.size() <= 1) {
    if (words) *words = part(row, heaviest, floorM2);
    return more(heaviest) * floorM2 / 1000;
  }
  double kn = 0, seen = 0;
  std::string said;
  for (const ColumnLiveUse& u : live.uses) {
    if (u.m2 <= 0) continue;
    kn += more(u.column) * u.m2 / 1000, seen += u.m2;
    said += (said.empty() ? "" : " ＋ ") + part(u.row, u.column, u.m2);
  }
  if (const double rest = floorM2 - seen; rest > 0.005) {
    kn += more(heaviest) * rest / 1000;
    said += (said.empty() ? "" : " ＋ ") + part(row, heaviest, rest) + "（室に入らない床。重い方で）";
  }
  if (words) *words = said;
  return kn;
}
// The floor levels, one each, from the lowest.
static std::vector<double> floorLevelsOf(const Document& document) {
  std::vector<double> floors;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) floors.push_back(l.elevation);
  std::sort(floors.begin(), floors.end());
  floors.erase(std::unique(floors.begin(), floors.end(), [](double a, double b) { return std::abs(a - b) < 1.0; }), floors.end());
  return floors;
}

// The storey a column is in by the middle of it (1: the lowest; 0: no floor level given).
static int columnStoreyAt(const std::vector<double>& floors, double mid) {
  if (floors.empty()) return 0;
  return std::max(1, static_cast<int>(std::count_if(floors.begin(), floors.end(), [&](double f) { return f <= mid; })));
}

std::map<int, std::set<double>> columnClearHeights(const Document& document) {
  std::map<int, std::set<double>> out;
  const auto floors = floorLevelsOf(document);
  for (const ColumnPart& p : columnParts(document))
    if (p.to > p.from) out[columnStoreyAt(floors, (p.from + p.to) / 2)].insert(p.to - p.from);
  return out;
}

std::vector<ColumnRow> columnRows(const Document& document) {
  return document.keptButDevices<std::vector<ColumnRow>>("column_rows", [&] { return columnRowsMade(document); });
}
static std::vector<ColumnRow> columnRowsMade(const Document& document) {
  std::vector<ColumnRow> out;
  const std::vector<double> floors = floorLevelsOf(document);
  // Lane lawsafe1: the Wd's place is the storey's among those above ground, one level each, as the wall calculation's floors are:
  // counted over every level (ColumnRow::storey), a 1FL given twice or a 地階 gave the 1st storey's columns the 2nd's Wd.
  std::vector<double> above;
  for (const FloorLevel& l : storeysAboveGround(document)) above.push_back(l.elevation);
  // docs/323: each storey's Wd (N/m²) from the wall calculation: its cumulative weight over its area.
  std::vector<std::optional<double>> wd;
  std::vector<bool> weighed;  // lane lawaudit3: worked out from weight_kn
  std::vector<std::string> wdSource;  // lane hfinish: where a Wd given as it is is from (empty: worked out)
  std::vector<std::string> wdBasis, wdMissing;  // lane lawaudit3
  const auto wall = nlohmann::json::parse(document.settings().wallCalculation, nullptr, false);
  if (wall.is_object() && wall.contains("floors") && wall.at("floors").is_array() && construction::wallFloorsInOrder(wall.at("floors")))
    for (const auto& f : wall.at("floors")) {
      std::optional<double> value;
      std::string source;
      if (f.contains("weight_kn") && f.at("weight_kn").is_number() && f.contains("area_m2") && f.at("area_m2").is_number() &&
          f.at("area_m2").get<double>() > 0)
        value = f.at("weight_kn").get<double>() * 1000.0 / f.at("area_m2").get<double>();
      weighed.push_back(value.has_value());
      // Lane hfinish (docs/438): Wd given as it is (with its source) wins.
      if (f.contains("wd_n_m2") && f.at("wd_n_m2").is_number() && f.at("wd_n_m2").get<double>() > 0) {
        value = f.at("wd_n_m2").get<double>();
        source = f.value("wd_source", std::string());
        weighed.back() = false;
      }
      wd.push_back(value);
      wdSource.push_back(source);
    }
  // Lane lawaudit3 (docs/406 その 41): weight_kn is the seismic one (床の積載は 令第85条の表の（は）). A column's Wd has （ろ） in its
  // place: the difference over every floor above, as from_model does. The person's own Wd is not touched, nor the Σwi of Lw.
  wdBasis.resize(wd.size()), wdMissing.resize(wd.size());
  const bool ofModel = std::any_of(wdSource.begin(), wdSource.end(), construction::columnWdIsFromModel);
  if (ofModel || std::any_of(weighed.begin(), weighed.end(), [](bool w) { return w; })) {
    const auto& given = wall.at("floors");
    const std::vector<ColumnLive> lives = wd.size() > 1 ? columnLives(document) : std::vector<ColumnLive>();
    std::optional<AreaTable> areas;
    const auto numberOf = [](const nlohmann::json& f, const char* key) {
      return f.contains(key) && f.at(key).is_number() ? std::optional<double>(f.at(key).get<double>()) : std::nullopt;
    };
    const auto nameOf = [&](std::size_t k) {
      return given[k].contains("name") && given[k].at("name").is_string() ? given[k].at("name").get<std::string>() : std::to_string(k + 1) + "階";
    };
    for (std::size_t i = 0; i < wd.size(); ++i) {
      if (!weighed[i] && !construction::columnWdIsFromModel(wdSource[i])) continue;
      double more = 0;
      std::string words;
      for (std::size_t k = i + 1; k < wd.size(); ++k) {
        const ColumnLive live = k < lives.size() ? lives[k] : ColumnLive{};
        if (!live.missing.empty()) wdMissing[i] += (wdMissing[i].empty() ? "" : "。") + nameOf(k) + "の" + live.missing;
        if (!weighed[i]) continue;
        std::optional<double> m2 = numberOf(given[k], "area_m2");
        if (!m2 && k < above.size()) {
          if (!areas) areas = areaTable(document);
          for (const AreaRow& r : areas->rows)
            if (r.legalKnown && r.enclosedKnown && std::abs(r.elevation - above[k]) < 1.0) m2 = std::round(r.legalFloor / 1e4) / 100;
        }
        if (!m2 || *m2 <= 0) {
          wdMissing[i] += (wdMissing[i].empty() ? "" : "。") + nameOf(k) + "の床面積が無いので、柱の計算の積載荷重に直せません（算定用床面積を入れます）";
          continue;
        }
        std::string part;
        more += columnLiveMoreKn(live, kSeismicLive, *m2, &part);
        words += " ＋ " + nameOf(k) + "の床の積載の差（" + part + "）";
      }
      if (!wdMissing[i].empty()) {
        if (weighed[i]) wd[i].reset();
        continue;
      }
      if (!weighed[i]) continue;
      const double weight = *numberOf(given[i], "weight_kn"), area = *numberOf(given[i], "area_m2");
      wd[i] = (weight + more) * 1000.0 / area;
      wdBasis[i] = "（累積荷重 " + plain(weight, "%.2f") + " kN（壁量計算＝地震用）" + (words.empty() ? "。上に床が無いので積載の差は無し" : words) + "）÷ 床面積 " + plain(area, "%.2f") + " m² ＝ " + plain(*wd[i], "%.0f") + " N/m²";
    }
  }
  // Lane codereview16: a Wd set_wall_calculation {from_model} wrote is of the model of that day. A heavier one now is taken in its
  // place (the columns looked enough by the old), and with no weight to hold it to there is none; the person's own stays.
  if (ofModel) {
    const auto now = construction::columnWdFromModel(document);
    for (std::size_t i = 0; i < wd.size(); ++i) {
      if (!construction::columnWdIsFromModel(wdSource[i])) continue;
      if (i >= now.size() || !now[i]) {
        wd[i].reset(), wdSource[i].clear();
      } else if (*now[i] > *wd[i] + 0.5) {
        char words[400];
        std::snprintf(words, sizeof words, "今のモデルの重さから（入力した時の %.0f N/m² より重くなったので、今の %.0f で計算。壁量の計算の入力も入れ直す）", *wd[i], *now[i]);
        wd[i] = now[i], wdSource[i] = words;
      }
    }
  }
  const ColumnSizeRoute route = columnSizeRouteOf(document);  // lane colsize
  std::map<std::tuple<int, std::string, long long, long long, long long>, ColumnRow> groups;
  for (const ColumnPart& p : columnParts(document)) {
    const double distance = p.to - p.from, mid = (p.from + p.to) / 2;
    const int storey = columnStoreyAt(floors, mid);
    std::size_t place = 0;  // 1: the first storey above ground; 0: none (a 地階's column)
    for (double f : above)
      if (f <= mid) ++place;
    if (place == 0 && !above.empty() && above.front() - floors.front() < 1.0) place = 1;  // under the lowest floor, no 地階
    const auto key = std::make_tuple(storey, p.role, std::llround(p.width), std::llround(p.depth), std::llround(distance));
    ColumnRow& row = groups[key];
    row.storey = storey;
    row.role = p.role == "through_column" ? "通し柱" : "柱";
    row.widthMm = p.width;
    row.depthMm = p.depth;
    row.distanceMm = distance;
    row.slenderness = distance / (std::min(p.width, p.depth) / std::sqrt(12.0));
    row.route = route.route;
    if (place >= 1 && place <= wd.size()) row.wdBasis = wdBasis[place - 1], row.wdMissing = wdMissing[place - 1];  // lane lawaudit3
    if (place >= 1 && place <= wd.size() && wd[place - 1]) {
      row.wdNm2 = wd[place - 1];
      row.wdSource = wdSource[place - 1];
      if (route.route == "notice") row.requiredMm = 0.027 * distance + 22.5 * *row.wdNm2 / distance;
      else if (route.aeM2 && route.fcNmm2)  // lane colsize: 第2項 (Ae and Fc the person's; 未入力 without them)
        row.requiredMm = bucklingDiameterMm(distance, *row.wdNm2, *route.aeM2, *route.fcNmm2, &row.bucklingRange);
    }
    ++row.count;
    if (!p.id.empty()) row.ids.push_back(p.id);  // lane visual1
  }
  for (auto& [key, row] : groups) out.push_back(row);
  std::sort(out.begin(), out.end(), [](const ColumnRow& a, const ColumnRow& b) { return a.slenderness > b.slenderness; });
  return out;
}

draw::Table columnTable(const std::vector<ColumnRow>& rows) { return columnTable(rows, ColumnSizeRoute{}); }

draw::Table columnTable(const std::vector<ColumnRow>& rows, const ColumnSizeRoute& route) {
  const bool second = route.route == "actual_load";
  draw::Table t;
  t.title = "構造詳細図（柱の小径・有効細長比）";
  t.headers = {"階", "部位", "断面 (mm)", "本数", "横架材間の垂直距離 (mm)", "小径／距離", "有効細長比", "令43条6項（150以下）",
               "Wd (N/m²)", second ? "必要な小径 (mm)（第2項 座屈式）" : "必要な小径 (mm)", "令43条1項"};
  for (const ColumnRow& r : rows) {
    char section[32], distance[32], ratio[32], lambda[32], wd[32] = "", need[32] = "";
    std::snprintf(section, sizeof section, "%.0f×%.0f", r.widthMm, r.depthMm);
    std::snprintf(distance, sizeof distance, "%.0f", r.distanceMm);
    std::snprintf(ratio, sizeof ratio, "1/%.1f", r.distanceMm / std::min(r.widthMm, r.depthMm));
    std::snprintf(lambda, sizeof lambda, "%.1f", r.slenderness);
    if (r.wdNm2) std::snprintf(wd, sizeof wd, "%.0f%s", *r.wdNm2, r.wdSource.empty() ? "" : "（入力）");
    if (r.requiredMm) std::snprintf(need, sizeof need, "%.1f", *r.requiredMm);
    const std::string first = !r.wdNm2 && !r.wdMissing.empty() ? "未評価" : !r.requiredMm ? "未入力" : std::min(r.widthMm, r.depthMm) + 1e-9 >= *r.requiredMm ? "規定内" : "規定外";
    t.rows.push_back({r.storey > 0 ? std::to_string(r.storey) + "階" : "", r.role, section, std::to_string(r.count), distance, ratio,
                      lambda, r.slenderness <= 150.0 + 1e-9 ? "規定内" : "規定外", wd, need, first});
  }
  t.notes = {
      "木造架構の柱（管柱・通し柱。通し柱は上の階の床の所で階ごとに分けた）を、断面と横架材間の垂直距離ごとにまとめました。",
      "横架材間の垂直距離は柱の長さ（通し柱は上の階の床の所で分けた各部分。1 階の床は大引の上で柱の横架材ではない）とし、座屈長さに同じとしました。",
      "有効細長比は 座屈長さ ÷（小さい辺 ÷ √12）。令第43条第6項は 150 以下。",
      second ? std::string("令第43条第1項：平成12年建設省告示第1349号 第一第2項（柱が負担する荷重の実況に応じて構造耐力上の安全性を"
                           "適切に評価して計算する場合）による。告示の本文（447号 新旧対照表 p.36）で確認（2026-12-08）。")
             : std::string("令第43条第1項：平成12年建設省告示第1349号 第一（令和6年国土交通省告示第447号で新設、令和7年4月施行）の "
                           "de/l = 0.027 + 22.5·Wd/l²。告示の本文（447号 新旧対照表 p.36）で確認（2026-12-01）。積雪荷重を含まないことは国住指第147号による。"),
      "Wd は壁量計算の入力から：（その階が負担する重さ ＋ 上の階の床の積載の差）÷ その階の床面積。壁量計算の重さは地震用で、床の積載は"
      "令第85条の表の（は）（住宅の居室 600 N/m²）。柱の小径用は同じ表の（ろ）（大ばり・柱・基礎。住宅の居室 1,300 N/m²）に直します。Wd を直に入れた階（壁量計算の階の"
      "「柱の小径の Wd」、出典つき）はその値で、「（入力）」と書きました。入力が無い階は未入力。",
      "告示1349号 第一のただし書きで、壁が柱に取り付く場合のその壁の方向の小径は除かれるが、その壁の条件は示されていない"
      "（国住指第147号：今後解説等で示す予定）ため、ここでは除かずに小さい辺で照合しています。",
      std::string("告示447号：") + kColumnNotice447Source + "　国住指第147号：" + kColumnNoticeSource,
      std::string("令第43条の本文：") + kColumnArticleSource + "（" + kColumnArticleCheckedOn + " 確認）",
  };
  // Lane colsize: the second way (第2項): the formula, Ae, Fc and their sources, and whose judgement the 実況 is.
  if (second) {
    char ae[48] = "未入力", fc[48] = "未入力";
    if (route.aeM2) std::snprintf(ae, sizeof ae, "%g m²", *route.aeM2);
    if (route.fcNmm2) std::snprintf(fc, sizeof fc, "%.1f N/mm²", *route.fcNmm2);
    const std::vector<std::string> added = {
        std::string("計算の式：") + kColumnRouteNotice147Page + "。u = √(Wd·Ae ÷ (1.1/3·Fc)) として、de/l ≥ 1/8.66 は de = u、"
        "1/28.87 ≤ de/l < 1/8.66 は de = l/75.05 + √((l/75.05)² + u²/1.3)、de/l < 1/28.87 は de = ⁴√(12l²/3000 · u²)"
        "（通知の 3 つめの式の「1/28.77」は 2 つめの式の 1/28.87 と同じ境と読みました：u = l/52.70 の所で式がつながる）。",
        std::string("荷重負担面積 Ae：") + ae + (route.aeM2 ? "（出典：" + (route.aeSource.empty() ? std::string("未入力") : route.aeSource) + "）" : std::string()) +
            "。圧縮基準強度 Fc：" + fc +
            (!route.fcNmm2 ? std::string() : route.aeM2 && route.fcSource == route.aeSource ? std::string("（出典：Ae と同じ）") : "（出典：" + route.fcSource + "）") + "。",
        "第2項（荷重の実況に応じた計算）に当たるか、Wd・Ae・Fc がその柱の実況か、の判断は入力した人がします。この表は、入れた値で式を計算したものです。",
        std::string("木材の基準強度：平成12年建設省告示第1452号（国土交通省 告示・通達データベースの本文、平成27年8月4日改正までの版、2026-12-08 確認）") +
            kTimberStrengthSource,
    };
    t.notes.insert(t.notes.begin() + 4, added.begin(), added.end());
    if (!route.aeM2 || !route.fcNmm2)
      t.notes.push_back(std::string("第2項で計算するには ") + (!route.aeM2 ? "Ae" : "") + (!route.aeM2 && !route.fcNmm2 ? " と " : "") +
                        (!route.fcNmm2 ? "Fc" : "") + " が要ります（壁量の計算の窓 › 柱の小径。AI は set_wall_calculation の column_size）。");
  }
  // Lane hfinish: where the Wd given as it is are from.
  std::map<int, std::string> given;
  for (const ColumnRow& r : rows)
    if (!r.wdSource.empty()) given[r.storey] = r.wdSource;
  for (const auto& [storey, source] : given) t.notes.push_back(std::to_string(storey) + "階の Wd（入力）の出典：" + source);
  // Lane lawaudit3: how the Wd worked out were made, and why a storey has none.
  std::map<int, std::string> made, missing;
  for (const ColumnRow& r : rows) {
    if (r.wdNm2 && r.wdSource.empty() && !r.wdBasis.empty()) made[r.storey] = r.wdBasis;
    if (!r.wdNm2 && !r.wdMissing.empty()) missing[r.storey] = r.wdMissing;
  }
  for (const auto& [storey, basis] : made) t.notes.push_back(std::to_string(storey) + "階の Wd の内訳：" + basis);
  for (const auto& [storey, why] : missing) t.notes.push_back(std::to_string(storey) + "階の Wd は未評価：" + why);
  return t;
}

StructuralSpecs structuralSpecsOf(const Document& document) {
  StructuralSpecs s;
  const auto j = nlohmann::json::parse(document.settings().structuralSpecs, nullptr, false);
  if (!j.is_object()) return s;
  s.roofing = j.value("roofing", std::string());
  s.frameMethod = j.value("frame_method", std::string());
  s.joints = j.value("joints", std::string());
  s.wallBase = j.value("wall_base", std::string());
  s.decay = j.value("decay", std::string());
  s.source = j.value("source", std::string());
  // docs/397
  s.underfloorVent = j.value("underfloor_vent", std::string());
  s.ventSpacingMm = j.value("vent_spacing_mm", 0.0);
  s.ventAreaCm2 = j.value("vent_area_cm2", 0.0);
  s.packingCm2PerM = j.value("packing_cm2_per_m", 0.0);
  s.rodentGuard = j.value("rodent_guard", false);
  s.rafterTie = j.value("rafter_tie", std::string());  // lane sheetnotes
  s.waterHeater = j.value("water_heater", std::string());
  s.supplyPipe = j.value("supply_pipe", std::string());
  s.drainPipe = j.value("drain_pipe", std::string());
  s.floorNailing = j.value("floor_nailing", std::string());  // lane structdraw
  s.beamNotch = j.value("beam_notch", std::string());  // lane submitset
  s.braceNotch = j.value("brace_notch", std::string());
  s.floorBracing = j.value("floor_bracing", std::string());
  s.columnNotch = j.value("column_notch", std::string());
  s.otherColumnJoint = j.value("other_column_joint", std::string());  // lane housefix2
  s.atticVent = j.value("attic_vent", std::string());
  s.anchorEmbedMm = j.value("anchor_embed_mm", 0.0);  // lane jointdraw1
  s.anchorWasher = j.value("anchor_washer", std::string());
  s.holdDownDiaMm = j.value("hold_down_dia_mm", 0.0);
  s.holdDownEmbedMm = j.value("hold_down_embed_mm", 0.0);
  s.holdDownOffsetMm = j.value("hold_down_offset_mm", 0.0);
  return s;
}

bool anchorWasherSize(const std::string& text, double* thick, double* wide) {
  std::string t = text;
  for (const char* times : {"×", "\xE2\x9C\x95", "X"})
    for (std::size_t at; (at = t.find(times)) != std::string::npos;) t.replace(at, std::string(times).size(), "x");
  const auto from = t.find_first_of("0123456789");
  const auto by = t.find('x', from == std::string::npos ? 0 : from);
  if (from == std::string::npos || by == std::string::npos) return false;
  const double a = std::atof(t.c_str() + from), b = std::atof(t.c_str() + by + 1);
  if (!(a >= 1 && a <= 30 && b >= 20 && b <= 200)) return false;
  *thick = a, *wide = b;
  return true;
}

namespace {
std::string sizeWords(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%g", std::round(v * 10) / 10);
  return text;
}
// 「a・b（未入力のため標準の例）」, or what is given apart from what is not.
std::string byOrigin(const std::vector<std::pair<std::string, int>>& parts) {  // 0 the example, 1 given, 2 neither
  std::string out;
  for (std::size_t i = 0; i < parts.size();) {
    std::size_t k = i;
    for (; k < parts.size() && parts[k].second == parts[i].second; ++k) out += (out.empty() ? "" : "・") + parts[k].first;
    out += parts[i].second == 0 ? "（未入力のため標準の例）" : parts[i].second == 1 ? "（入力）" : "";
    i = k;
  }
  return out;
}
}  // namespace

std::string AnchorSpec::sillEmbedWords() const { return byOrigin({{"埋込み " + sizeWords(sillEmbed), sillEmbedGiven ? 1 : 0}}); }
std::string AnchorSpec::washerWords() const { return byOrigin({{"角座金 " + washer, washerGiven ? 1 : 0}}); }
std::string AnchorSpec::sillWords() const {
  return byOrigin({{"埋込み " + sizeWords(sillEmbed), sillEmbedGiven ? 1 : 0}, {"角座金 " + washer, washerGiven ? 1 : 0}});
}
std::string AnchorSpec::holdWords() const {
  std::string others;
  for (const auto& [width, offset] : otherOffsets) others += (others.empty() ? "" : "、") + std::string("柱 ") + sizeWords(width) + " の所は " + sizeWords(offset);
  if (!others.empty()) others = "（" + others + "）";
  return byOrigin({{"M" + sizeWords(holdDia), holdDiaGiven ? 1 : 0},
                   {holdEmbed > 0 ? "埋込み " + sizeWords(holdEmbed) : "埋込み 未入力", holdEmbedGiven ? 1 : holdEmbed > 0 ? 0 : 2},
                   {holdOffset > 0 ? "柱の芯から " + sizeWords(holdOffset) + others : "柱の芯からの離れ 未入力", holdOffsetGiven ? 1 : holdOffset > 0 ? 0 : 2}});
}

AnchorSpec anchorSpecOf(const StructuralSpecs& s, double columnWidth) {
  namespace hw = draw::hardware;
  AnchorSpec a;
  a.sillEmbedGiven = s.anchorEmbedMm > 0;
  a.sillEmbed = a.sillEmbedGiven ? s.anchorEmbedMm : hw::anchorEmbedment(12);
  a.washerGiven = anchorWasherSize(s.anchorWasher, &a.washerThick, &a.washerWide);
  a.washer = a.washerGiven ? s.anchorWasher : "W4.5×40";
  if (!a.washerGiven) a.washerThick = 4.5, a.washerWide = 40;
  a.holdDiaGiven = s.holdDownDiaMm > 0;
  a.holdDia = a.holdDiaGiven ? s.holdDownDiaMm : 16;
  a.holdEmbedGiven = s.holdDownEmbedMm > 0;
  a.holdEmbed = a.holdEmbedGiven ? s.holdDownEmbedMm : a.holdDia == 16 ? hw::anchorEmbedment(16) : 0;  // the example is the M16's alone
  a.holdOffsetGiven = s.holdDownOffsetMm > 0;
  a.holdOffset = a.holdOffsetGiven ? s.holdDownOffsetMm : columnWidth > 0 ? columnWidth / 2 + hw::kHoldDownAnchor : 0;
  return a;
}

double sillAnchorRecess(const AnchorSpec& spec, double dia) { return spec.washerThick + draw::hardware::nutHeight(dia) + 8; }

AnchorRod sillAnchorRod(const AnchorSpec& spec, double seat, double dia, bool sunk) {
  namespace hw = draw::hardware;
  AnchorRod r;
  r.embed = spec.sillEmbed;
  const double needed = r.embed + seat + (sunk ? 0 : spec.washerThick + hw::nutHeight(dia) + 3), sold = hw::anchorLength(dia, needed);
  r.sold = sold > 0;
  r.length = r.sold ? sold : std::ceil((needed + (sunk ? 0 : 5)) / 10) * 10;
  if (sunk) r.embed = r.length - seat;
  r.over = r.length - r.embed - seat;
  return r;
}

AnchorSpec anchorSpecOf(const Document& document) {
  // Lane structfix1: the columns the hold-downs are at, by the widths they have there (a 通し柱 120 among 105 ones: another offset).
  std::map<double, int> held;
  for (const ColumnEndPlace& e : jointPlaces(document).columnEnds)
    if (e.at == ColumnEndPlace::At::Sill && holdDownBolts(e.mark) > 0 && e.column.known()) ++held[e.column.w];
  if (!held.empty()) {
    const auto usual = std::max_element(held.begin(), held.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    const StructuralSpecs specs = structuralSpecsOf(document);
    AnchorSpec a = anchorSpecOf(specs, usual->first);
    if (!a.holdOffsetGiven)
      for (const auto& [w, n] : held)
        if (w != usual->first) a.otherOffsets.push_back({w, anchorSpecOf(specs, w).holdOffset});
    return a;
  }
  std::map<int, int> widths;
  double lowest = 1e300;
  for (const Object& o : document.objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "column" && !o.shape.IsNull()) {
      double x0, y0, z0, x1, y1, z1;
      const Bnd_Box box = construction::lineBounds(document, o);
      if (box.IsVoid()) continue;
      box.Get(x0, y0, z0, x1, y1, z1);
      const double gap = box.GetGap();
      if (z0 < lowest - 500) widths.clear(), lowest = z0;
      if (z0 < lowest + 500) ++widths[static_cast<int>(std::lround(std::min(x1 - x0, y1 - y0) - 2 * gap))];
    }
  int width = 0, most = 0;
  for (const auto& [w, n] : widths)
    if (n > most) width = w, most = n;
  return anchorSpecOf(structuralSpecsOf(document), width);
}

std::string underfloorVentText(const StructuralSpecs& s) {
  const auto n = [](double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%g", v);
    return std::string(b);
  };
  std::string out;
  if (s.underfloorVent == "vents")
    out = "換気孔 " + (s.ventSpacingMm > 0 ? n(s.ventSpacingMm) + " mm ごと" : std::string("間隔未入力")) + "・" +
          (s.ventAreaCm2 > 0 ? n(s.ventAreaCm2) + " cm²" : std::string("面積未入力"));
  else if (s.underfloorVent == "packing")
    out = "基礎パッキン 有効換気面積 " + (s.packingCm2PerM > 0 ? n(s.packingCm2PerM) + " cm²/m" : std::string("未入力"));
  else if (s.underfloorVent == "airtight")  // lane sheetnotes: 基礎断熱 (no vents)
    return "気密パッキン（基礎断熱・床下の換気孔なし）";
  else
    return {};
  return out + (s.rodentGuard ? "・ねずみの侵入を防ぐ設備あり" : "・ねずみよけ未入力");
}

draw::Table structuralSpecTable(const Document& document) {
  const StructuralSpecs s = structuralSpecsOf(document);
  draw::Table t;
  t.title = "構造詳細図（仕様）";
  t.headers = {"事項（規則第1条の3 表2）", "内容", "条文", "状態"};
  const auto given = [&](const char* item, const std::string& value, const char* article) {
    t.rows.push_back({item, value.empty() ? "未入力" : value, article, value.empty() ? "未入力" : "入力済み"});
  };
  {
    // docs/lanes/owner-small.md: the specifications or the roofs' build-ups (屋根の構成), 要確認 when they disagree.
    const RoofingText roofing = roofingText(document, {});
    t.rows.push_back({"屋根ふき材の種別", roofing.text + (roofing.note.empty() ? "" : "。" + roofing.note), "令第39条",
                      roofing.state});
  }
  const auto columns = columnRows(document);
  if (columns.empty()) {
    t.rows.push_back({"柱の有効細長比", "モデルに木造の柱がありません", "令第43条第6項", "未入力"});
  } else {
    double worst = 0;
    for (const auto& c : columns) worst = std::max(worst, c.slenderness);
    char text[96];
    std::snprintf(text, sizeof text, "最大 %.1f（構造詳細図（柱の小径・有効細長比）による）", worst);
    t.rows.push_back({"柱の有効細長比", text, "令第43条第6項（150以下）", worst <= 150.0 + 1e-9 ? "規定内" : "規定外"});
  }
  // docs/329: the corner columns of a building of two storeys or more.
  if (const auto corners = cornerColumns(document); corners.applies) {
    t.rows.push_back({"隅柱の通し柱", cornerColumnWords(corners) + "（入隅などの「これに準ずる柱」は別途）", "令第43条第5項（接合部を通し柱と同等以上に補強した場合を除く）",
                      corners.through == corners.corners ? "規定内" : "要確認"});
  }
  given("構造耐力上主要な部分である軸組等の構造方法", s.frameMethod, "令第46条");
  {
    const JointFormWords joints = jointFormWords(document);  // lane structfix1: as the 構造詳細図 says it
    t.rows.push_back({"構造耐力上主要な部分である継手又は仕口の構造方法", joints.content, "令第47条", joints.state});
  }
  given("外壁のうち、軸組が腐りやすい構造である部分の下地", s.wallBase, "令第49条第1項");
  given("地面から1m以内の部分の防腐又は防蟻措置", s.decay, "令第49条第2項");
  // docs/397: the underfloor ventilation when given (the 構造詳細図 of the foundation shows it).
  if (const std::string vent = underfloorVentText(s); !vent.empty())
    t.rows.push_back({"外壁の床下部分の換気孔", vent, "令第22条（5 m 以下ごとに 300 cm² 以上、ねずみよけ）", "入力済み"});
  t.notes = {
      "規則第1条の3 表2（令第3章第3節が適用される建築物）が構造詳細図に求める事項です。モデルに無い事項は入力された内容です。",
      std::string("資料：") + (s.source.empty() ? "未入力" : s.source + standardPaperNote(document)),
      std::string("条文：") + kColumnArticleSource + "（" + kColumnArticleCheckedOn + " 確認）",
  };
  return t;
}

}  // namespace sbr::doc

namespace sbr::doc {
// Lane wallrates (docs/lanes/wallrates.md): 令第43条第2項・第4項 (e-Gov 325CO0000000338, 版 _20261124_508CO0000000355,
// read 2026-12-17):
// 2 「地階を除く階数が二を超える建築物の一階の構造耐力上主要な部分である柱の張り間方向及び桁行方向の小径は、十三・五センチ
//   メートルを下回つてはならない。ただし、当該柱と土台又は基礎及び当該柱とはり、桁その他の横架材とをそれぞれボルト締その他
//   これに類する構造方法により緊結し、かつ、国土交通大臣が定める基準に従つた構造計算によつて構造耐力上安全であることが確か
//   められた場合においては、この限りでない。」
// 4 「前三項の規定による柱の小径に基づいて算定した柱の所要断面積の三分の一以上を欠き取る場合においては、その部分を補強しな
//   ければならない。」
ColumnArticle43 columnArticle43(const Document& document) {
  ColumnArticle43 out;
  // Lane wallrates3 (code review 2026-12-20, 4): the storeys above ground are the numbers their levels' names say
  // (floorLevelStorey: 1FL, 2FL, 「木造架構 1 1FL」; not GL, RFL, B1FL nor a level said to be a basement), each once:
  // before, every name ending in FL at its own height was a storey (the model's 1FL beside the frame's 「… 1FL」 at
  // another height, and RFL: 4 storeys or more, and a two-storey house's ground columns all under 13.5 cm 規定外).
  std::vector<double> floors;
  std::map<int, std::vector<double>> above;
  // Lane bugfix4: the storeys by the one reading (「1F」「1階」 too) whatever the name's ending; the heights ColumnRow::storey
  // counts (isFloorLevelName) as before.
  for (const FloorLevel& l : document.settings().levels) {
    if (const int n = floorLevelStorey(l.name); n > 0 && l.basement != "yes") above[n].push_back(l.elevation);
    if (isFloorLevelName(l.name)) floors.push_back(l.elevation);
  }
  std::sort(floors.begin(), floors.end());
  floors.erase(std::unique(floors.begin(), floors.end(), [](double a, double b) { return std::abs(a - b) < 1.0; }), floors.end());
  out.storeys = static_cast<int>(above.size());
  std::optional<double> lowest;
  for (auto& [n, heights] : above) {
    std::sort(heights.begin(), heights.end());
    lowest = std::min(lowest.value_or(heights.front()), heights.front());
    if (heights.back() - heights.front() < 1.0) continue;
    out.levelsOverlap = true;
    std::string list;
    for (double z : heights) {
      char b[32];
      std::snprintf(b, sizeof b, "%+.0f", z);
      list += (list.empty() ? "" : "・") + std::string(b);
    }
    out.overlap += (out.overlap.empty() ? "" : "、") + std::to_string(n) + "FL（" + list + "）";
  }
  // The first storey above ground: its place among all the floor levels (ColumnRow::storey counts them all).
  if (lowest)
    for (std::size_t i = 0; i < floors.size(); ++i)
      if (std::abs(floors[i] - *lowest) < 1.0) {
        out.groundStorey = static_cast<int>(i) + 1;
        break;
      }
  out.secondApplies = out.storeys > 2;
  const auto wall = nlohmann::json::parse(document.settings().wallCalculation, nullptr, false);
  if (wall.is_object() && wall.contains("column_size") && wall.at("column_size").is_object()) {
    out.notchChecked = wall.at("column_size").value("notch_checked", false);
    out.notchBasis = wall.at("column_size").value("notch_basis", std::string());
  }
  char text[160];
  for (const ColumnRow& r : columnRows(document)) {
    std::snprintf(text, sizeof text, "%.0f×%.0f", r.widthMm, r.depthMm);
    const std::string section = text;
    const bool ground = r.storey == out.groundStorey;
    if (out.secondApplies && ground) {
      ++out.groundRows;
      if (std::min(r.widthMm, r.depthMm) < 135.0 - 1e-9) {
        out.under135 += r.count;
        out.under.push_back(std::to_string(r.storey) + "階 " + r.role + " " + section + "（" + std::to_string(r.count) + " 本）");
      }
    }
    if (r.role == "通し柱" && ground) out.through += r.count;  // each through column once (its ground storey part)
    // 第4項: the 小径 by 第1項〜第3項 (第3項: a 条例's, not in the app): 第1項's required value, 13.5 cm on the ground
    // storey when 第2項 applies; the 所要断面積 its square (the 張り間・桁行 小径 alike).
    ColumnArticle43::NotchRow n;
    n.storey = r.storey;
    n.count = r.count;
    n.role = r.role;
    n.section = section;
    std::optional<double> need = r.requiredMm;
    if (out.secondApplies && ground) need = std::max(need.value_or(0.0), 135.0);
    if (need) {
      n.requiredMm = *need;
      n.areaMm2 = *need * *need;
      n.thirdMm2 = *n.areaMm2 / 3.0;
    }
    out.notchRows.push_back(n);
  }
  return out;
}

void addPermitColumnArticle43Checks(const Document& document, std::vector<PermitCheck>& out) {
  const ColumnArticle43 a = columnArticle43(document);
  if (a.notchRows.empty()) return;  // no timber column
  const std::string article = std::string("令第43条の本文：") + kColumnArticleSource + "（2026-12-17 確認）";
  if (a.secondApplies) {
    std::string details = "地階を除く階数 " + std::to_string(a.storeys) + "（レベルの名前の「数字＋FL」の階の数。地階と言った物を除く）。" +
                          std::to_string(a.groundStorey) + " 階の柱の張り間方向・桁行方向の小径は 13.5 cm 以上。";
    // lane wallrates3 (review 4): one storey at two heights: which columns are the first storey's is not known
    if (a.levelsOverlap)
      details += "\n同じ階のレベルが 2 つ以上の高さにあります：" + a.overlap +
                 "。どの柱が 1 階の柱か決まらないので要確認です（レベル編集で 1 つにします。架構の 1FL なら、架構をモデルの 1FL に合わせて作り直します）。";
    if (a.under135 > 0) {
      details += "\n13.5 cm 未満の柱 " + std::to_string(a.under135) + " 本：";
      for (std::size_t i = 0; i < a.under.size(); ++i) details += (i ? "、" : "") + a.under[i];
    } else {
      details += "\n" + std::to_string(a.groundStorey) + " 階の柱は全部 13.5 cm 以上です。";
    }
    details += "\nただし書き（柱と土台又は基礎・横架材をボルト締等で緊結し、国土交通大臣が定める基準の構造計算で確かめた場合）は"
               "評価していません。壁量の計算・四分割法は 2 階建てまでです（3 階建ては範囲外）。\n" + article;
    out.push_back({"柱の小径 13.5 cm（令第43条第2項）", a.levelsOverlap ? "要確認" : a.under135 > 0 ? "規定外" : "規定内", details, {},
                   a.levelsOverlap || a.under135 > 0});
  }
  std::string details =
      "前三項の柱の小径に基づく所要断面積（必要な小径の 2 乗）の 1/3 以上を欠き取る所は、その部分を補強します。"
      "欠き込み（仕口・差し口・ボルト穴など）の形はモデルに無いので、照合していません。";
  char line[200];
  for (const auto& n : a.notchRows) {
    if (n.thirdMm2)
      std::snprintf(line, sizeof line, "\n%d階 %s %s（%d 本）：必要な小径 %.1f mm → 所要断面積 %.0f mm²、その 1/3 = %.0f mm²", n.storey,
                    n.role.c_str(), n.section.c_str(), n.count, *n.requiredMm, *n.areaMm2, *n.thirdMm2);
    else
      std::snprintf(line, sizeof line, "\n%d階 %s %s（%d 本）：必要な小径が未入力（Wd が無い）なので 1/3 も出せません", n.storey,
                    n.role.c_str(), n.section.c_str(), n.count);
    details += line;
  }
  if (a.through > 0)
    details += "\n通し柱 " + std::to_string(a.through) + " 本（上の階の床の高さで胴差・床梁が差さる所）は欠き込みが大きくなりやすいので、特に確かめます。";
  if (a.notchChecked)
    details += "\n確かめた事（入力）：" + a.notchBasis;
  else
    details += "\nすること：仕口の寸法で欠き取りが 1/3 未満か、1/3 以上なら補強を確かめて、壁量の計算の「柱の小径」に書きます"
               "（AI は set_wall_calculation の column_size.notch_checked・notch_basis）。";
  details += "\n" + article;
  out.push_back({"柱の欠き取り（令第43条第4項）", a.notchChecked ? "入力済み" : "未評価", details, {}, false});
}
}  // namespace sbr::doc
