// Lane visual1 (docs/lanes/visual1.md): the colours laid over the model, from the results the app already has.
#include "sbr/doc/Overlays.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;

std::string fixed(double v, int digits = 2) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}
std::string grouped(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", v);
  std::string d = b;
  const std::size_t start = d[0] == '-' ? 1 : 0;
  for (int i = static_cast<int>(d.size()) - 3; i > static_cast<int>(start); i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}
std::string gradeOf(double usage, double lowFrom) {
  if (usage > 1.0 + 1e-9) return "short";
  if (usage > lowFrom + 1e-9) return "low";
  return "ample";
}
int rank(const std::string& grade) {
  return grade == "short" ? 3 : grade == "low" ? 2 : grade == "unknown" ? 1 : 0;
}
std::string joined(const json& reasons) {
  std::string out;
  if (reasons.is_array())
    for (const auto& r : reasons)
      if (r.is_string()) out += (out.empty() ? "" : "／") + r.get<std::string>();
  return out;
}
double number(const json& j, const char* key, double fallback = -1.0) {
  return j.contains(key) && j.at(key).is_number() ? j.at(key).get<double>() : fallback;
}
gp_Pnt pointOf(const json& p) {
  return gp_Pnt(p.at(0).get<double>(), p.at(1).get<double>(), p.size() > 2 ? p.at(2).get<double>() : 0.0);
}

std::vector<OverlayLegendRow> marginLegend(double lowFrom) {
  return {{"ample", "余裕あり（必要÷今 ≦ " + fixed(lowFrom) + "）", overlayColor("ample")},
          {"low", "少ない（" + fixed(lowFrom) + " ＜ 必要÷今 ≦ 1.00）", overlayColor("low")},
          {"short", "足りない（必要÷今 ＞ 1.00）", overlayColor("short")},
          {"unknown", "入力不足（出せない：理由は一覧）", overlayColor("unknown")}};
}
std::string marginThresholds(double lowFrom) {
  return "使用率＝必要÷今。" + fixed(lowFrom) + " 以下：余裕あり、" + fixed(lowFrom) + " を超え 1.00 以下：少ない、1.00 を超える：足りない、"
         "出せない：入力不足。しきい値 " + fixed(lowFrom) + " は画面で変えられます（計算は変わりません）";
}

// The FL levels' elevations, low to high (the storeys as the wall calculation numbers them: 1F, 2F ...).
std::vector<double> storeyFloors(const Document& d) {
  std::vector<double> floors;
  for (const FloorLevel& l : d.settings().levels)
    if (isFloorLevelName(l.name)) floors.push_back(l.elevation);
  std::sort(floors.begin(), floors.end());
  floors.erase(std::unique(floors.begin(), floors.end(), [](double a, double b) { return std::abs(a - b) < 1.0; }), floors.end());
  return floors;
}
int storeyNumber(const std::string& id) {  // 「1F」「2階」 → 1, 2; 0 when there is no number
  int n = 0;
  for (char c : id) {
    if (c < '0' || c > '9') break;
    n = n * 10 + (c - '0');
  }
  return n;
}

void wallsOverlay(const Document& d, Overlay& out) {
  const auto made = construction::structuralDiagnostics(d);
  if (!made) {
    out.notes.push_back("構造の診断を読めません：" + made.error());
    return;
  }
  const json r = json::parse(*made, nullptr, false);
  const json wq = r.value("wall_quantity", json::object());
  if (!wq.value("entered", false)) {
    out.notes.push_back("壁量の入力がありません（木造の壁量…で階と壁を入れると、壁量と四分割が色で出ます）");
    return;
  }
  if (wq.contains("error")) out.notes.push_back("壁量：" + wq.value("error", std::string()));
  // 壁量: one item per storey and direction, with its walls as lines.
  std::map<std::pair<std::string, std::string>, std::size_t> rowItem;
  for (const auto& row : wq.value("rows", json::array())) {
    OverlayItem item;
    item.group = "壁量";
    const std::string floor = row.value("floor", std::string()), direction = row.value("direction", std::string());
    item.label = floor + " " + direction + " 方向";
    const double existing = number(row, "existing_m"), required = number(row, "required_m");
    const std::string status = row.value("status", std::string("not_evaluated"));
    if (status == "not_evaluated" || required < 0 || existing < 0) {
      item.grade = "unknown";
      item.detail = "未評価：" + joined(row.value("reasons", json::array()));
    } else {
      const double usage = existing > 0 ? required / existing : 1e9;
      item.usage = existing > 0 ? std::optional<double>(usage) : std::nullopt;
      item.grade = gradeOf(usage, out.lowFrom);
      if (status == "fail") item.grade = "short";  // 準耐力壁等の 1/2 の決まり（docs/339）
      item.detail = "必要壁量 " + fixed(required) + " m ÷ 存在壁量 " + fixed(existing) + " m" +
                    (existing > 0 ? " ＝ " + fixed(usage) : std::string("（存在壁量 0）")) +
                    (row.contains("semi_rule") ? "。" + row.value("semi_rule", std::string()) : std::string());
    }
    rowItem[{floor, direction}] = out.items.size();
    out.items.push_back(std::move(item));
  }
  for (const auto& w : r.value("walls", json::array())) {
    const auto it = rowItem.find({w.value("floor", std::string()), w.value("direction", std::string())});
    if (it == rowItem.end() || !w.contains("start") || !w.contains("end")) continue;
    OverlayItem& item = out.items[it->second];
    item.lines.push_back({pointOf(w.at("start")), pointOf(w.at("end"))});
    const std::string id = w.value("id", std::string());
    if (!id.empty() && d.find(id)) item.targets.push_back(id);
  }
  // 四分割: each side part as a band at its storey.
  for (const auto& row : wq.value("quarter", json::array())) {
    const std::string floor = row.value("floor", std::string()), direction = row.value("direction", std::string());
    const std::string status = row.value("status", std::string("not_evaluated"));
    const double wallRatio = number(row, "wall_ratio");
    for (const auto& s : row.value("strips", json::array())) {
      OverlayItem item;
      item.group = "四分割";
      const bool low = s.value("side", std::string()) == "low";
      item.label = floor + " " + direction + " 方向の側端（" + (direction == "X" ? "Y" : "X") + " の" + (low ? "小さい" : "大きい") + "側）";
      const double ratio = number(s, "ratio"), required = number(s, "required_m"), existing = number(s, "existing_m");
      if (status == "not_evaluated" || ratio < 0) {
        item.grade = "unknown";
        item.detail = "未評価：" + joined(row.value("reasons", json::array()));
      } else {
        const std::optional<double> usage = ratio > 0 ? std::optional<double>(1.0 / ratio) : std::nullopt;
        item.usage = usage;
        item.grade = usage ? gradeOf(*usage, out.lowFrom) : "short";
        // A side part short of its own quantity is still within the rule when the 壁率比 is 0.5 or more: 少ない.
        if (item.grade == "short" && status == "pass") item.grade = "low";
        item.detail = "側端の必要壁量 " + fixed(required) + " m ÷ 存在壁量 " + fixed(existing) + " m" +
                      (usage ? " ＝ " + fixed(*usage) : std::string()) + "（充足率 " + fixed(ratio) + "）。壁率比 " +
                      (wallRatio >= 0 ? fixed(wallRatio) : std::string("—")) + "：" + (status == "pass" ? "0.5 以上か両側が 1 を超える" : "0.5 未満");
      }
      if (s.contains("rect") && s.at("rect").is_array() && s.at("rect").size() == 2) {
        const double z = number(s, "z", 0.0);
        const double x0 = s["rect"][0][0].get<double>(), y0 = s["rect"][0][1].get<double>();
        const double x1 = s["rect"][1][0].get<double>(), y1 = s["rect"][1][1].get<double>();
        item.areas.push_back({gp_Pnt(x0, y0, z), gp_Pnt(x1, y0, z), gp_Pnt(x1, y1, z), gp_Pnt(x0, y1, z)});
      }
      out.items.push_back(std::move(item));
    }
  }
}

void columnsOverlay(const Document& d, Overlay& out) {
  // Per column object: the worse of its N value and its 小径.
  struct Column {
    OverlayItem item;
    Bnd_Box box;
  };
  std::map<ObjectId, Column> columns;
  std::vector<ObjectId> order;
  const auto column = [&](const ObjectId& id) -> Column* {
    if (auto it = columns.find(id); it != columns.end()) return &it->second;
    const Object* o = d.find(id);
    if (!o) return nullptr;
    Column c;
    c.box = d.worldBounds(*o);
    if (c.box.IsVoid()) return nullptr;
    c.item.group = "柱";
    c.item.grade = "ample";
    c.item.targets = {id};
    double x0, y0, z0, x1, y1, z1;
    c.box.Get(x0, y0, z0, x1, y1, z1);
    c.item.label = (o->name.empty() ? std::string("柱") : o->name) + "（X " + grouped((x0 + x1) / 2) + "・Y " + grouped((y0 + y1) / 2) + "）";
    order.push_back(id);
    return &columns.emplace(id, std::move(c)).first->second;
  };
  const auto worse = [](OverlayItem& item, const std::string& grade, std::optional<double> usage) {
    if (rank(grade) > rank(item.grade)) item.grade = grade;
    if (usage && (!item.usage || *usage > *item.usage)) item.usage = usage;
  };
  // 柱の小径 (令43条1項): 必要な小径 ÷ 今の小径 of the column's row.
  bool anyDiameter = false;
  for (const ColumnRow& row : columnRows(d)) {
    const double have = std::min(row.widthMm, row.depthMm);
    std::optional<double> usage;
    std::string grade = "unknown", words;
    if (row.requiredMm && have > 0) {
      usage = *row.requiredMm / have;
      grade = gradeOf(*usage, out.lowFrom);
      words = "小径：必要 " + fixed(*row.requiredMm, 1) + " mm ÷ 今 " + grouped(have) + " mm ＝ " + fixed(*usage) + "（" +
              std::to_string(row.storey) + " 階、横架材間 " + grouped(row.distanceMm) + " mm）";
      anyDiameter = true;
    } else {
      words = "小径：必要な小径を出せません（" + std::string(row.wdNm2 ? "第2項の Ae・Fc が未入力" : "壁量の計算の階の重さ・面積（Wd）が未入力") + "）";
    }
    for (const std::string& id : row.ids)
      if (Column* c = column(id)) {
        worse(c->item, grade, usage);
        c->item.detail += (c->item.detail.empty() ? "" : "\n") + words;
      }
  }
  if (!anyDiameter && !columns.empty()) out.notes.push_back("柱の小径：必要な小径を出せる階がありません（壁量の計算の階の重さ・面積を入れると出ます）");
  // N 値 (告示1460号): N ÷ the N up to which the joint of 表三 holds.
  const auto nValues = construction::columnNValues(d);
  const json n = nValues ? json::parse(*nValues, nullptr, false) : json();
  const std::vector<double> floors = storeyFloors(d);
  int matched = 0, rows = 0;
  if (n.is_object())
    for (const auto& row : n.value("columns", json::array())) {
      if (!row.contains("at") || !row.at("at").is_array()) continue;
      ++rows;
      const double x = row["at"][0].get<double>(), y = row["at"][1].get<double>();
      const int storey = storeyNumber(row.value("floor_id", std::string()));
      std::optional<double> usage;
      std::string grade = "unknown", words;
      if (row.value("status", std::string()) == "evaluated" && row.contains("N") && row.at("N").is_number()) {
        const double value = row.at("N").get<double>();
        double holds = -1;
        for (const auto& j : construction::jointMethods())
          if (j.mark == row.value("joint", std::string())) holds = j.upTo;
        if (holds > 0) {
          usage = std::max(0.0, value) / holds;
          grade = gradeOf(*usage, out.lowFrom);
          words = "N値：" + fixed(value) + " ÷ " + row.value("joint", std::string()) + " の上限 " + fixed(holds, 1) + " ＝ " + fixed(*usage);
        } else {
          words = "N値：" + fixed(value) + "（表三の接合が決まりません）";
        }
      } else {
        words = "N値：未評価（" + joined(row.value("reasons", json::array())) + "）";
      }
      // The column object at the point that stands on this storey (a through column on both).
      for (const ObjectId& id : order) {
        Column& c = columns.at(id);
        double x0, y0, z0, x1, y1, z1;
        c.box.Get(x0, y0, z0, x1, y1, z1);
        if (std::abs((x0 + x1) / 2 - x) > 60.0 || std::abs((y0 + y1) / 2 - y) > 60.0) continue;
        if (storey >= 1 && static_cast<std::size_t>(storey) <= floors.size()) {
          const double at = floors[storey - 1] + 100.0;
          const double top = static_cast<std::size_t>(storey) < floors.size() ? floors[storey] - 100.0 : 1e300;
          if (z1 < at || z0 > top) continue;
        }
        worse(c.item, grade, usage);
        c.item.detail += (c.item.detail.empty() ? "" : "\n") + words;
        ++matched;
      }
    }
  if (!nValues) out.notes.push_back("N値：" + nValues.error());
  else if (rows == 0) out.notes.push_back("N値：耐力壁の端の柱がありません（壁量の計算の壁と架構の柱から出ます）");
  for (const ObjectId& id : order) {
    OverlayItem& item = columns.at(id).item;
    if (item.detail.empty()) item.grade = "unknown";
    out.items.push_back(std::move(item));
  }
  if (columns.empty()) out.notes.push_back("柱がありません（架構の柱・通し柱を色で出します）");
  (void)matched;
}

// 採光・換気 (法28条): each 居室's comparison as roomDaylightCheck makes it (1/7 of the floor for a dwelling's room, 1/20
// for the ventilation), as a usage: 必要 ÷ 有効. The room's region (壁芯) is filled at its marker's height.
void roomsOverlay(const Document& d, Overlay& out) {
  const RoomOpeningInputs inputs = roomOpeningInputs(d);
  for (const RoomOpeningInput& input : inputs.rooms) {
    const RoomRow& room = input.room;
    if (room.daylightKind == "none") continue;  // not a 居室: no colour
    const RoomDaylightCheck check = roomDaylightCheck(input);
    const bool paired = !room.joinedWith.empty() && !input.pairedName.empty();
    const double floor = room.centreArea + (paired ? input.pairedFloor : 0.0);
    OverlayItem item;
    item.group = "採光・換気";
    item.label = room.name.empty() ? std::string("室") : room.name;
    item.grade = "ample";
    const auto take = [&](const std::string& state, double have, double ratio, const std::string& words, const std::string& what) {
      std::string grade = "unknown";
      std::optional<double> usage;
      if (state == "参考値内" || state == "参考値を外れる") {
        const double need = floor * ratio;
        usage = have > 0 ? std::optional<double>(need / have) : std::nullopt;
        grade = state == "参考値を外れる" ? "short" : usage ? gradeOf(*usage, out.lowFrom) : "short";
      } else if (state == "換気設備" || state == "対象外") {
        grade = "ample";
      }
      if (rank(grade) > rank(item.grade)) item.grade = grade;
      if (usage && (!item.usage || *usage > *item.usage)) item.usage = usage;
      item.detail += (item.detail.empty() ? "" : "\n") + what + "（" + state + (usage ? "、必要÷有効 " + fixed(*usage) : std::string()) + "）：" + words;
    };
    take(check.daylightState, input.daylightArea + (paired ? input.pairedDaylight : 0.0), 1.0 / 7.0, check.daylightText, "採光");
    take(check.ventilationState, input.ventilationArea + (paired ? input.pairedVentilation : 0.0), 1.0 / 20.0, check.ventilationText,
         "換気");
    if (check.ventilationState == "換気設備" && !check.mechanicalState.empty())
      take(check.mechanicalState == "参考値を外れる" ? "参考値を外れる" : check.mechanicalState == "参考値内" ? "換気設備" : check.mechanicalState,
           0.0, 0.0, check.mechanicalText, "換気設備");
    if (!room.id.empty() && d.find(room.id)) item.targets.push_back(room.id);
    const RoomInfo region = roomRegionAt(d, room.at);
    if (region.closed && region.centre.size() >= 3) {
      std::vector<gp_Pnt> area;
      for (const gp_Pnt& p : region.centre) area.emplace_back(p.X(), p.Y(), room.at.Z());
      item.areas.push_back(std::move(area));
    }
    out.items.push_back(std::move(item));
  }
  if (out.items.empty()) out.notes.push_back("居室がありません（室を置いて居室の区分を入れると、室ごとに塗ります）");
}

void permitOverlay(const Document& d, Overlay& out) {
  for (int stage = 1; stage <= 12; ++stage)
    for (const PermitCheck& c : permitChecks(d, stage)) {
      std::string grade;
      if (c.state == "規定外" || c.state == "超過" || c.state == "参考値を外れる" || c.state == "食い違い") grade = "規定外";
      else if (c.state == "要確認" || c.state == "未評価" || c.state == "未確認") grade = "要確認";
      else if (c.state == "未入力" || c.state == "未記入" || c.state == "入力不足") grade = "未入力";
      if (grade.empty()) continue;
      OverlayItem item;
      item.group = "段階" + std::to_string(stage);
      item.grade = grade;
      item.label = "段階" + std::to_string(stage) + " " + c.item + "（" + c.state + "）";
      item.detail = c.details;
      for (const ObjectId& id : c.targets)
        if (d.find(id)) item.targets.push_back(id);
      out.items.push_back(std::move(item));
    }
}
}  // namespace

const std::vector<std::pair<std::string, std::string>>& overlayKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds{
      {"walls", "構造の余裕：壁量・四分割"}, {"columns", "構造の余裕：柱（N値・小径）"}, {"rooms", "採光・換気の余裕（室の塗り）"},
      {"permit", "段階の残り（未入力・要確認・規定外）"}};
  return kinds;
}

std::array<int, 3> overlayColor(const std::string& grade) {
  if (grade == "ample") return {250, 250, 250};
  if (grade == "low" || grade == "要確認") return {245, 200, 40};
  if (grade == "short" || grade == "規定外") return {225, 45, 35};
  return {150, 150, 150};  // unknown / 未入力
}

Overlay overlayOf(const Document& document, const std::string& kind, double lowFrom) {
  Overlay out;
  out.kind = kind;
  out.lowFrom = std::clamp(lowFrom, 0.5, 1.0);
  for (const auto& [k, name] : overlayKinds())
    if (k == kind) out.title = name;
  if (out.title.empty()) {
    out.notes.push_back("重ねて見せる物の種類が違います（walls / columns / rooms / permit）");
    return out;
  }
  if (kind == "permit") {
    out.guide = "段階の残りの目安（行の状態のまま。合格とは言わない）";
    out.thresholds = "申請の段階（permit_checks）の行の状態：規定外＝赤、要確認（未評価・未確認を含む）＝黄、未入力（未記入を含む）＝灰。それ以外の行は色を付けません";
    out.legend = {{"規定外", "規定外（参考値を外れる・食い違いを含む）", overlayColor("規定外")},
                  {"要確認", "要確認（未評価・未確認を含む）", overlayColor("要確認")},
                  {"未入力", "未入力（未記入を含む）", overlayColor("未入力")}};
    permitOverlay(document, out);
    return out;
  }
  out.thresholds = marginThresholds(out.lowFrom);
  out.legend = marginLegend(out.lowFrom);
  if (kind == "walls") wallsOverlay(document, out);
  else if (kind == "rooms") roomsOverlay(document, out);
  else columnsOverlay(document, out);
  return out;
}

}  // namespace sbr::doc
