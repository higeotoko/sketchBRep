// Lane visual1 (docs/lanes/visual1.md): the colours laid over the model, from the results the app already has.
#include "sbr/doc/Overlays.h"
#include "sbr/LimitText.h"  // lane wallsafe1
#include "sbr/doc/MeaningRgb.h"  // lane uifix3

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>

#include <Bnd_Box.hxx>
#include <TopLoc_Location.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionWall.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/FireSpread.h"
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

std::vector<OverlayLegendRow> marginLegend(double lowFrom) {
  return {{"ample", "余裕あり（必要÷存在 ≦ " + fixed(lowFrom) + "）", overlayColor("ample")},
          {"low", "少ない（" + fixed(lowFrom) + " ＜ 必要÷存在 ≦ 1.00）", overlayColor("low")},
          {"short", "足りない（必要÷存在 ＞ 1.00）", overlayColor("short")},
          {"unknown", "入力不足・入力を確かめる（出せない：理由は一覧）", overlayColor("unknown")}};
}
std::string marginThresholds(double lowFrom) {
  return "使用率＝必要÷存在。" + fixed(lowFrom) + " 以下：余裕あり、" + fixed(lowFrom) + " を超え 1.00 以下：少ない、1.00 を超える：足りない、"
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

// The storey's drawing height as construction::structuralDiagnostics places it: the lowest level whose name ends with
// the word "<n>FL" ("<frame> 1FL"), Z=0 without one (a display position, not a structural input).
double storeyElevation(const Document& d, const std::string& floor) {
  bool found = false;
  double z = 0;
  for (const auto& level : d.settings().levels) {
    if (!levelNameOfFloor(level.name, floor)) continue;  // lane bugfix5: 「1階」「1F」 too
    if (!found || level.elevation < z) z = level.elevation;
    found = true;
  }
  return z;
}

// Lane perfoverlay: from the wall calculation itself (check_wall_quantity, 0.02 s on 例題H), no longer through the
// whole structural diagnosis, which also runs the frame check and the support paths (13-16 s) that are not shown here.
void wallsOverlay(const Document& d, Overlay& out) {
  bool entered = false;
  if (!d.settings().wallCalculation.empty()) {
    const json stored = json::parse(d.settings().wallCalculation, nullptr, false);
    entered = stored.is_object() && (!stored.value("floors", json::array()).empty() || !stored.value("walls", json::array()).empty());
  }
  if (!entered) {
    out.notes.push_back("壁量の入力がありません（木造の壁量…で階と壁を入れると、壁量と四分割が色で出ます）");
    return;
  }
  const auto report = construction::checkWallQuantity(d);
  if (!report) {
    out.notes.push_back("壁量：" + report.error());
    return;
  }
  const json wq = json::parse(*report, nullptr, false);
  if (!wq.is_object()) {
    out.notes.push_back("壁量：計算の結果を読めません");
    return;
  }
  // 壁量: one item per storey and direction, with its walls as lines.
  std::map<std::pair<std::string, std::string>, std::size_t> rowItem, leftItem;  // (leftItem: lane wallpart1)
  // Lane persona4 (ペルソナ再点検 N4-01): the rows whose inputs differ from the model (the house changed after they were given,
  // input_differs: stage 7 says 要確認) are not graded by the old figures (they showed 余裕あり in green): grey, with why.
  std::map<std::pair<std::string, std::string>, std::string> stale;
  for (const auto& row : wq.value("rows", json::array())) {
    std::string differs;
    for (const auto& d : row.value("input_differs", json::array()))
      if (d.is_string()) differs += (differs.empty() ? "" : "／") + d.get<std::string>();
    // (lane oneanswer1: a row enough with the model's values too is graded, by the larger need)
    if (!differs.empty() && row.value("status", std::string()) != "pass") stale[{row.value("floor", std::string()), row.value("direction", std::string())}] = differs;
  }
  const auto staleText = [](const std::string& differs) {
    return "入力がモデルと違います（形を変えた後、入れ直していない？）：" + differs + "。木造の壁量の窓で入れ直すと色が出ます";
  };
  for (const auto& row : wq.value("rows", json::array())) {
    OverlayItem item;
    item.group = "壁量";
    const std::string floor = row.value("floor", std::string()), direction = row.value("direction", std::string());
    item.label = floor.empty() ? std::string("壁量の入力") : floor + " " + direction + " 方向";  // lane lawsafe1
    const double existing = number(row, "existing_m"), required = construction::wallRowNeeded(row).value_or(number(row, "required_m"));
    const std::string status = row.value("status", std::string("not_evaluated"));
    if (const auto old = stale.find({floor, direction}); old != stale.end()) {
      item.grading.least = "unknown";
      item.detail = staleText(old->second) + (required >= 0 && existing >= 0 ? "（今の入力では 必要 " + fixed(required) + " m ÷ 存在 " +
                                                                                  fixed(existing) + " m）"
                                                                            : std::string());
    } else if (status == "not_evaluated" || required < 0 || existing < 0) {
      item.grading.least = "unknown";
      item.detail = (construction::wallRowToConfirm(row) ? "要確認：" : "未評価：") + joined(row.value("reasons", json::array()));  // lane wallpart1
    } else {
      const double usage = existing > 0 ? required / existing : 1e9;
      item.usage = existing > 0 ? std::optional<double>(usage) : std::nullopt;
      item.grading.by = OverlayGrading::By::usage;
      item.grading.value = usage;
      if (status == "fail") item.grading.least = "short";  // 準耐力壁等の 1/2 の決まり（docs/339）
      const bool beyond = required > existing + 1e-10;  // lane wallsafe1: 1.004 is not 「1.00」
      item.detail = "必要壁量 " + besideLimit(required, existing, 2, beyond) + " m ÷ 存在壁量 " + besideLimit(existing, required, 2, beyond) + " m" +
                    (existing > 0 ? " ＝ " + besideLimit(usage, 1, 2, beyond) : std::string("（存在壁量 0）")) +
                    (row.contains("semi_rule") ? "。" + row.value("semi_rule", std::string()) : std::string()) +
                    (row.contains("uncounted_walls") ? "。" + row.at("uncounted_walls").at("text").get<std::string>() : std::string());
    }
    rowItem[{floor, direction}] = out.items.size();
    out.items.push_back(std::move(item));
    if (row.contains("walls_left_out")) {  // lane wallpart1: grey, not in the colour of the walls that count
      OverlayItem left;
      left.group = "壁量";
      left.label = floor + " " + direction + " 方向の数えていない壁";
      left.grading.least = "unknown";
      for (const auto& w : row.at("walls_left_out")) left.detail += (left.detail.empty() ? "" : "／") + w.value("text", std::string());
      leftItem[{floor, direction}] = out.items.size();
      out.items.push_back(std::move(left));
    }
  }
  for (const auto& w : wq.value("walls", json::array())) {
    const std::string floor = w.value("floor", std::string());
    const auto it = rowItem.find({floor, w.value("direction", std::string())});
    if (it == rowItem.end() || !w.contains("start") || !w.contains("end") || !w["start"].is_array() || !w["end"].is_array())
      continue;
    const auto leftOut = leftItem.find(it->first);
    OverlayItem& item = out.items[leftOut != leftItem.end() && w.value("status", std::string()) != "evaluated" ? leftOut->second : it->second];
    const double z = storeyElevation(d, floor);
    item.lines.push_back({gp_Pnt(w["start"][0].get<double>(), w["start"][1].get<double>(), z),
                          gp_Pnt(w["end"][0].get<double>(), w["end"][1].get<double>(), z)});
    const std::string id = w.value("id", std::string());
    if (!id.empty() && d.find(id)) item.targets.push_back(id);
  }
  // 四分割: each side part as a band at its storey.
  for (const auto& row : wq.value("quarter_balance", json::array())) {
    const std::string floor = row.value("floor", std::string()), direction = row.value("direction", std::string());
    const std::string status = row.value("status", std::string("not_evaluated"));
    const double wallRatio = number(row, "wall_ratio");
    const double z = storeyElevation(d, floor);
    for (const auto& s : row.value("strips", json::array())) {
      OverlayItem item;
      item.group = "四分割";
      const bool low = s.value("side", std::string()) == "low";
      item.label = floor + " " + direction + " 方向の側端（" + (direction == "X" ? "Y" : "X") + " の" + (low ? "小さい" : "大きい") + "側）";
      const double ratio = number(s, "ratio"), required = number(s, "required_m"), existing = number(s, "existing_m");
      if (const auto old = stale.find({floor, direction}); old != stale.end()) {  // lane persona4 (N4-01)
        item.grading.least = "unknown";
        item.detail = staleText(old->second);
      } else if (status == "not_evaluated" || ratio < 0) {
        item.grading.least = "unknown";
        item.detail = (construction::wallRowToConfirm(row) ? "要確認：" : "未評価：") + joined(row.value("reasons", json::array()));
      } else {
        const std::optional<double> usage = ratio > 0 ? std::optional<double>(1.0 / ratio) : std::nullopt;
        item.usage = usage;
        item.grading.by = OverlayGrading::By::usage;
        item.grading.value = usage;
        if (!usage) item.grading.least = "short";
        // A side part short of its own quantity is still within the rule when the 壁率比 is 0.5 or more: 少ない.
        if (status == "pass") item.grading.most = "low";
        item.detail = "側端の必要壁量 " + fixed(required) + " m ÷ 存在壁量 " + fixed(existing) + " m" +
                      (usage ? " ＝ " + besideLimit(*usage, 1, 2, *usage > 1 + 1e-10) : std::string()) + "（充足率 " + besideLimit(ratio, 1, 2, ratio < 1 - 1e-10) + "）。壁率比 " +
                      (wallRatio >= 0 ? besideLimit(wallRatio, 0.5, 2, wallRatio < 0.5 - 1e-10) : std::string("—")) + "：" + (status == "pass" ? "0.5 以上か両側が 1 を超える" : "0.5 未満") +
                      (row.contains("uncounted_walls") ? "。" + row.at("uncounted_walls").at("text").get<std::string>() : std::string());
      }
      if (s.contains("rect") && s.at("rect").is_array() && s.at("rect").size() == 2) {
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
    c.item.grading.by = OverlayGrading::By::usage;
    c.item.targets = {id};
    double x0, y0, z0, x1, y1, z1;
    c.box.Get(x0, y0, z0, x1, y1, z1);
    c.item.label = (o->name.empty() ? std::string("柱") : o->name) + "（X " + grouped((x0 + x1) / 2) + "・Y " + grouped((y0 + y1) / 2) + "）";
    order.push_back(id);
    return &columns.emplace(id, std::move(c)).first->second;
  };
  // A part without a figure (未評価) holds the column down whatever the bound; the worst figure grades the rest.
  const auto worse = [](OverlayItem& item, const std::string& grade, std::optional<double> usage) {
    if (!usage && rank(grade) > rank(item.grading.least)) item.grading.least = grade;
    if (usage && (!item.usage || *usage > *item.usage)) item.usage = item.grading.value = usage;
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
      words = "小径：必要 " + fixed(*row.requiredMm, 1) + " mm ÷ 今 " + grouped(have) + " mm ＝ " + besideLimit(*usage, 1, 2, *usage > 1 + 1e-10) + "（" +
              std::to_string(row.storey) + " 階、横架材間 " + grouped(row.distanceMm) + " mm）";
      anyDiameter = true;
    } else {
      words = "小径：必要な小径を出せません（" + std::string(row.wdNm2 ? "第2項の Ae・Fc が未入力" : !row.wdMissing.empty() ? row.wdMissing : "壁量の計算の階の重さ・面積（Wd）が未入力") + "）";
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
          words = "N値：" + fixed(value) + " ÷ " + row.value("joint", std::string()) + " の上限 " + fixed(holds, 1) + " ＝ " + besideLimit(*usage, 1, 2, *usage > 1 + 1e-10);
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
    if (item.detail.empty()) item.grading.least = "unknown";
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
    const bool paired = !input.pairedName.empty();
    const double floor = room.centreArea + (paired ? input.pairedFloor : 0.0);
    OverlayItem item;
    item.group = "採光・換気";
    item.label = room.name.empty() ? std::string("室") : room.name;
    item.grading.by = OverlayGrading::By::usage;
    const auto take = [&](const std::string& state, double have, double ratio, const std::string& words, const std::string& what) {
      std::string grade = "unknown";  // the grade whatever the bound; a figure within the 参考値 is graded by the bound
      std::optional<double> usage;
      if (state == "参考値内" || state == "参考値を外れる") {
        const double need = floor * ratio;
        usage = have > 0 ? std::optional<double>(need / have) : std::nullopt;
        grade = state == "参考値を外れる" || !usage ? "short" : "ample";
      } else if (state == "換気設備" || state == "対象外") {
        grade = "ample";
      }
      if (rank(grade) > rank(item.grading.least)) item.grading.least = grade;
      if (usage && (!item.usage || *usage > *item.usage)) item.usage = item.grading.value = usage;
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

std::string metresText(double mm) { return fixed(mm / 1000.0, 2) + " m"; }
// (not 「near」「far」: windows.h makes macros of them)
std::vector<OverlayLegendRow> nearLegend(double nearMm, const std::string& over, const std::string& close, const std::string& apart) {
  return {{"ample", apart + "（" + metresText(nearMm) + " を超えて離れる）", overlayColor("ample")},
          {"low", close + "（" + metresText(nearMm) + " 以内）", overlayColor("low")},
          {"short", over, overlayColor("short")},
          {"unknown", "出せない・要確認（理由は一覧）", overlayColor("unknown")}};
}

// 高さ制限: the stored study's combined limits (as 高さ制限の確認 shows them) and the parts against them.
void heightOverlay(const Document& d, Overlay& out) {
  const auto study = savedHeightStudy(d);
  if (!study) {
    out.notes.push_back("高さの検討がありません（高さ制限の確認で道路斜線・北側斜線などの値を入れて保存すると、面と近さを出します）");
    return;
  }
  if (auto preview = heightLimitPreview(d, *study)) {
    // The colours of 高さ制限の確認's surfaces (Viewport::combinedHeightColor).
    static const char* const names[] = {"道路斜線", "隣地斜線", "北側斜線", "高度地区"};
    static const std::array<int, 3> colours[] = {{0x38, 0x7b, 0xc8}, {0x97, 0x54, 0xca}, {0x18, 0x98, 0x73}, {0xc3, 0x55, 0x8b}};
    for (std::size_t i = 0; i < preview->surfaces.size() && i < 4; ++i)
      if (!preview->surfaces[i].IsNull()) out.surfaces.push_back({names[i], preview->surfaces[i], colours[i]});
    if (!preview->unconfirmed.IsNull()) out.surfaces.push_back({"未確認の範囲", preview->unconfirmed, {0xdb, 0x79, 0x25}});
  } else {
    out.notes.push_back("高さの制限面を出せません：" + preview.error());
  }
  std::vector<ObjectId> parts;
  for (const Object& o : d.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || o.shape.IsNull() || !d.isVisible(o.id)) continue;
    if (k->second == "wall" || k->second == "roof" || k->second == "balcony" || k->second == "canopy" || k->second == "baywindow")
      parts.push_back(o.id);
  }
  if (std::string hidden = hiddenHeightNote(d); !hidden.empty()) out.notes.push_back(std::move(hidden));  // docs/lanes/codereview18.md
  if (parts.empty()) return;
  const auto compared = compareCombinedHeight(d, *study, parts);
  if (!compared) {
    out.notes.push_back("部分を照合できません：" + compared.error());
    return;
  }
  static const char* const sources[] = {"道路斜線", "隣地斜線", "北側斜線", "高度地区"};
  for (const auto& row : compared->rows) {
    OverlayItem item;
    item.group = "高さ制限";
    item.label = row.name;
    item.targets = {row.id};
    const std::string by = row.controllingSource ? std::string("（") + sources[static_cast<int>(*row.controllingSource)] + "）" : std::string();
    if (!row.excessMm) {
      item.grading.least = "unknown";
      item.detail = row.state + "：制限面との差を出せません";
    } else {
      const double excess = *row.excessMm;
      // over the surface: more than 0.01 mm above it; 近い: within nearMm under it
      item.grading.by = OverlayGrading::By::gap;
      item.grading.value = -excess;
      item.grading.overUpTo = std::nextafter(-0.01, -1.0);
      item.grading.review = row.needsReview;
      item.detail = row.state + by + "：" + (excess > 0.01 ? "制限面を " + grouped(excess) + " mm 超える" : "制限面まで " + grouped(-excess) + " mm");
    }
    out.items.push_back(std::move(item));
  }
  if (compared->approximate) out.notes.push_back("隣地斜線などの面は近似を含みます（高さ制限の確認と同じ）");
}

// 延焼のおそれのある部分: the bands of each storey and each opening's distance to the lines (延焼の画面と同じ).
void fireOverlay(const Document& d, Overlay& out) {
  const FireSpreadStudy study = fireSpreadStudy(d, true, true);
  if (!study.configured) {
    out.notes.push_back("延焼の基準線がありません（延焼のおそれのある部分の画面で、隣地境界線・道路中心線を決めると出します）" +
                        (study.issue.empty() ? std::string() : "：" + study.issue));
    return;
  }
  for (const auto& floor : study.floors) {
    const TopoDS_Shape& band = floor.metres == 3 ? study.band3 : study.band5;
    if (band.IsNull()) continue;
    gp_Trsf shift;
    shift.SetTranslation(gp_Vec(0, 0, floor.z + 10));
    out.surfaces.push_back({"延焼のおそれのある部分（" + floor.name + " " + std::to_string(floor.metres) + " m）",
                            band.Moved(TopLoc_Location(shift)),
                            floor.metres == 3 ? std::array<int, 3>{0xde, 0x61, 0x1c} : std::array<int, 3>{0xab, 0x66, 0xde}});
  }
  for (const auto& entry : study.openings) {
    OverlayItem item;
    item.group = "延焼";
    item.label = entry.row.hostName + " " + (entry.row.mark.empty() ? std::string("開口") : entry.row.mark);
    if (!entry.marker.IsNull()) item.shapes.push_back(entry.marker);
    // The band of the opening's storey: the highest storey floor at or under its centre.
    int metres = 0;
    double best = -1e300;
    for (const auto& floor : study.floors)
      if (floor.z <= entry.row.center.Z() + 1.0 && floor.z > best) best = floor.z, metres = floor.metres;
    const std::string status = fireSpreadStatus(entry.status);
    if (!entry.distance || metres == 0) {
      item.grading.least = "unknown";
      item.detail = status + "：" + entry.note;
    } else {
      const double limit = metres * 1000.0, distance = *entry.distance;
      // in the band: within 1 mm beyond its line; 近い: within nearMm beyond it
      item.grading.by = OverlayGrading::By::gap;
      item.grading.value = distance - limit;
      item.grading.overUpTo = 1.0;
      item.detail = status + "：" + entry.basis + "まで " + grouped(distance) + " mm（" + std::to_string(metres) + " m の線から " +
                    (distance <= limit + 1.0 ? "内に入る" : grouped(distance - limit) + " mm 外") + "）。" + entry.note;
    }
    out.items.push_back(std::move(item));
  }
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
      item.group = "工程 " + std::to_string(stage);
      item.grading.least = grade;  // the row's state: no bound
      item.label = "工程 " + std::to_string(stage) + " " + c.item + "（" + c.state + "）";
      item.detail = c.details;
      for (const ObjectId& id : c.targets)
        if (d.find(id)) item.targets.push_back(id);
      out.items.push_back(std::move(item));
    }
}

// The grade of an item under the bounds (the one place grades are made, for overlayOf and regradeOverlay alike).
std::string gradeFor(const OverlayGrading& g, double lowFrom, double nearMm) {
  std::string grade = g.least;
  const auto worsen = [&](const std::string& other) {
    if (rank(other) > rank(grade)) grade = other;
  };
  if (g.by == OverlayGrading::By::usage && g.value) worsen(gradeOf(*g.value, lowFrom));
  if (g.by == OverlayGrading::By::gap && g.value) {
    worsen(*g.value <= g.overUpTo ? "short" : *g.value <= nearMm ? "low" : "ample");
    if (g.review && grade != "short") grade = "unknown";
  }
  if (!g.most.empty() && rank(grade) > rank(g.most)) grade = g.most;
  return grade;
}

// The guide, the thresholds in words and the legend of the kind under the overlay's bounds.
void describe(Overlay& out) {
  if (out.kind == "permit") {
    out.guide = "工程の残りの目安（行の状態のまま。基準を満たすという判定ではない）";
    out.thresholds = "申請図の工程（permit_checks）の行の状態：規定外＝赤、要確認（未評価・未確認を含む）と 未入力（未記入を含む）＝橙。それ以外の行は色を付けません";
    out.legend = {{"規定外", "規定外（参考値を外れる・食い違いを含む）", overlayColor("規定外")},
                  {"要確認", "要確認（未評価・未確認を含む）", overlayColor("要確認")},
                  {"未入力", "未入力（未記入を含む）", overlayColor("未入力")}};
    return;
  }
  if (out.kind == "height") {
    out.guide = "近さの目安（基準を満たすという判定ではない）";
    out.thresholds = "保存した高さの検討の制限面（半透明）と、部分のいちばん高い所の差。制限面を超える：赤、" + metresText(out.nearMm) +
                     " 以内で下：橙（近い）、それより下：緑、出せない・要確認：灰。近さの幅は画面で変えられます（計算は変わりません）";
    out.legend = nearLegend(out.nearMm, "制限面を超える", "近い", "離れている");
    for (const auto& s : out.surfaces) out.legend.push_back({"surface", s.name + "の面（半透明）", s.rgb});
    return;
  }
  if (out.kind == "fire") {
    out.guide = "近さの目安（基準を満たすという判定ではない）";
    out.thresholds = "延焼のおそれのある部分（1階 3 m・2階以上（あれば）5 m の帯、半透明）と、開口から基準線までの距離（延焼の画面と同じ）。帯の中：赤、帯の外 " +
                     metresText(out.nearMm) + " 以内：橙（近い）、それより外：緑、出せない：灰";
    out.legend = nearLegend(out.nearMm, "帯の中（延焼のおそれのある部分）", "帯の外で近い", "離れている");
    std::vector<std::string> seen;
    for (const auto& s : out.surfaces)
      if (std::find(seen.begin(), seen.end(), s.name) == seen.end()) {
        seen.push_back(s.name);
        out.legend.push_back({"surface", s.name + "（半透明）", s.rgb});
      }
    return;
  }
  out.guide = kOverlayGuide;
  out.thresholds = marginThresholds(out.lowFrom);
  out.legend = marginLegend(out.lowFrom);
}

std::atomic<long long> runs{0}, computations{0};
}  // namespace

const std::vector<std::pair<std::string, std::string>>& overlayKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds{
      {"walls", "構造の余裕：壁量・四分割"}, {"columns", "構造の余裕：柱（N値・小径）"}, {"rooms", "採光・換気の余裕（室の塗り）"},
      {"permit", "工程の残り（未入力・要確認・規定外）"}, {"height", "高さ制限の面と屋根・壁の近さ"},
      {"fire", "延焼のおそれのある部分と開口の近さ"}};
  return kinds;
}

std::array<int, 3> overlayColor(const std::string& grade) {
  // 余裕あり: a pale green, not white, so it shows against the white model (lane perfoverlay, handson-pre).
  if (grade == "ample") return kMeaningGood.fill;
  if (grade == "low" || grade == "要確認" || grade == "未入力") return kMeaningAttention.fill;
  if (grade == "short" || grade == "規定外") return kMeaningBad.fill;
  return kMeaningUnrated.fill;  // unknown
}

void regradeOverlay(Overlay& overlay, double lowFrom, double nearMm) {
  overlay.lowFrom = std::clamp(lowFrom, 0.5, 1.0);
  overlay.nearMm = std::clamp(nearMm, 100.0, 5000.0);
  if (overlay.title.empty()) return;  // an unknown kind: nothing to grade
  describe(overlay);
  for (OverlayItem& item : overlay.items) item.grade = gradeFor(item.grading, overlay.lowFrom, overlay.nearMm);
}

long long overlayRuns() { return runs.load(); }
long long overlayComputations() { return computations.load(); }

Overlay overlayOf(const Document& document, const std::string& kind, double lowFrom, double nearMm) {
  ++runs;
  Overlay out;
  out.kind = kind;
  out.lowFrom = std::clamp(lowFrom, 0.5, 1.0);
  out.nearMm = std::clamp(nearMm, 100.0, 5000.0);
  for (const auto& [k, name] : overlayKinds())
    if (k == kind) out.title = name;
  if (out.title.empty()) {
    out.notes.push_back("重ねて見せる物の種類が違います（walls / columns / rooms / permit / height / fire）");
    return out;
  }
  // Lane perfprobe (A-2): worked out once per kind while the model is the same, kept with the document; the bounds only
  // grade what was worked out (regradeOverlay, as a fresh overlay with them: test_visual1). 工程の残り reads the marks (its
  // stage 12 does), the others do not.
  const auto made = document.kept<std::shared_ptr<const Overlay>>(
      "overlay:" + kind,
      [&] {
        ++computations;
        Overlay worked = out;
        if (kind == "permit") permitOverlay(document, worked);
        else if (kind == "height") heightOverlay(document, worked);
        else if (kind == "fire") fireOverlay(document, worked);
        else if (kind == "walls") wallsOverlay(document, worked);
        else if (kind == "rooms") roomsOverlay(document, worked);
        else columnsOverlay(document, worked);
        return std::make_shared<const Overlay>(std::move(worked));
      },
      kind == "permit");
  const double lowBound = out.lowFrom, nearBound = out.nearMm;
  out = *made;
  regradeOverlay(out, lowBound, nearBound);
  return out;
}

}  // namespace sbr::doc
