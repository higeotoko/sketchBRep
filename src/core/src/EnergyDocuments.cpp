// docs/lanes/energy3.md (A3-2 段4): the 省エネ適判's documents against the drawing set. See EnergyDocuments.h.
#include "sbr/doc/EnergyDocuments.h"

#include <algorithm>
#include <map>

#include <nlohmann/json.hpp>

#include "sbr/doc/AttachmentExemption.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/VicinityMap.h"

namespace sbr::doc {
namespace {
bool energyReviewExempt(const Document& document) { return attachmentExemption(document).state == "適用"; }

using nlohmann::json;

const char* kSource =
    "建築物のエネルギー消費性能の向上等に関する法律施行規則 第3条第1項の表（い）項・（は）項（e-Gov、令和7年4月1日施行の版、"
    "2026-12-03 に読んだ）。第2項：他の図書に明示した事項は重ねて明示しなくてよい。";

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::string joined(const std::vector<std::string>& items, const char* sep = "・") {
  std::string out;
  for (const std::string& s : items) out += (out.empty() ? "" : sep) + s;
  return out;
}

// The sheets of the set whose names hold one of `any` and none of `exclude` ("A-03 1FL 平面図").
std::vector<std::string> sheetsOf(const DrawingSet* set, const std::vector<std::string>& any,
                                  const std::vector<std::string>& exclude = {}) {
  std::vector<std::string> out;
  if (!set) return out;
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    const std::string& name = set->names[i];
    if (std::none_of(any.begin(), any.end(), [&](const std::string& p) { return contains(name, p); })) continue;
    if (std::any_of(exclude.begin(), exclude.end(), [&](const std::string& p) { return contains(name, p); })) continue;
    out.push_back((i < set->numbers.size() ? set->numbers[i] + " " : std::string()) + name);
  }
  return out;
}

const char* deviceKindsFor(const std::string& kind, std::vector<std::string>& devices) {
  if (kind == "ventilation") {
    devices = {"exhaust_fan", "supply_vent"};
    return "換気扇・給気口";
  }
  if (kind == "hot_water") {
    devices = {"water_heater"};
    return "給湯器";
  }
  devices.clear();
  return "";
}

}  // namespace

std::string equipmentLocationGuess(const Document& document, const std::string& kind) {
  std::vector<std::string> kinds;
  const std::string label = deviceKindsFor(kind, kinds);
  if (kinds.empty()) return "未入力";
  int count = 0;
  std::vector<std::string> levels;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    if (std::find(kinds.begin(), kinds.end(), d.kind) == kinds.end()) continue;
    ++count;
    const FloorLevel* best = nullptr;
    for (const FloorLevel& l : document.settings().levels)
      if (l.elevation <= d.position.Z() + 1.0 && (!best || l.elevation > best->elevation)) best = &l;
    if (best && std::find(levels.begin(), levels.end(), best->name) == levels.end()) levels.push_back(best->name);
  }
  if (count == 0) return "未入力";
  return "平面図の記号（" + label + " " + std::to_string(count) + " か所" + (levels.empty() ? "" : "・" + joined(levels)) + "）";
}

std::string energyDocumentStateLabel(const std::string& s) {
  if (s == "shown") return "明示あり";
  if (s == "missing") return "抜け";
  if (s == "check") return "要確認";
  if (s == "outside") return "アプリ外";
  if (s == "if_used") return "該当時";
  return "図面一式で確認";
}

EnergyDocumentReview energyDocumentReview(const Document& document, const DrawingSet* set) {
  EnergyDocumentReview out;
  out.route = envelopeRoute(document);
  // Lane lawaudit1: 法第11条第1項 takes 「建築基準法第六条の四第一項第三号に掲げる建築物」 (新3号・建築士の設計) out of the 適判.
  out.smallExempt = energyReviewExempt(document);
  out.required = out.route != "spec" && !out.smallExempt;
  out.setKnown = set != nullptr;
  out.source = kSource;
  const auto& settings = document.settings();
  const bool north = settings.siteNorth.has_value();
  const bool site = settings.siteBoundary.has_value();
  const auto equipment = Modeler::equipmentOf(document);
  const EnvelopeInputs envelope = envelopeInputs(document);
  const RoomSchedule rooms = roomSchedule(document);
  const OpeningSchedule openings = openingSchedule(document);

  const auto add = [&](const char* group, const char* documentName, const char* matter) -> EnergyDocumentRow& {
    out.rows.push_back({group, documentName, matter, {}, {}, {}, {}, {}, {}});
    return out.rows.back();
  };
  // A row the sheets answer: shown when the set has one (and `ok`), missing with `fix` when it has none.
  const auto bySheets = [&](EnergyDocumentRow& r, const std::vector<std::string>& any, const std::vector<std::string>& exclude,
                            bool ok, const std::string& notOk, const std::string& noSheet) {
    const std::vector<std::string> sheets = sheetsOf(set, any, exclude);
    if (!ok) {
      r.state = "missing";
      r.fix = notOk;
    } else if (!set) {
      r.state = "set_unknown";
      r.where = joined(any, "・") + " の紙";
    } else if (sheets.empty()) {
      r.state = "missing";
      r.fix = noSheet;
    } else {
      r.state = "shown";
    }
    if (!sheets.empty()) r.where = joined(sheets, "、");
  };

  // --- 機器表 rows of equipment: their 位置 (or the plans' marks) and 制御方法 (規則第3条第2項) ---
  const auto equipmentLocated = [&](const std::vector<std::string>& kinds) {
    bool any = false;
    for (const auto& e : equipment)
      if (std::find(kinds.begin(), kinds.end(), e.kind) != kinds.end()) {
        any = true;
        if (e.location.empty() && equipmentLocationGuess(document, e.kind) == "未入力") return false;
      }
    return any;
  };
  const std::vector<std::string> mainKinds = {"heating_cooling", "ventilation", "hot_water", "lighting",
                                              "solar_hot_water", "solar", "other"};
  const bool located = equipmentLocated(mainKinds);
  std::vector<std::string> unplaced;
  for (const auto& e : equipment)
    if (e.kind != "water_saving" && e.location.empty() && equipmentLocationGuess(document, e.kind) == "未入力")
      unplaced.push_back(e.name);
  const std::string placeFix = equipment.empty() ? "設備の機器を入れる（省エネ › 設備の機器...）"
                                                 : "機器表に位置を入れる（" + joined(unplaced) + "。設備の機器... の「位置」）";

  // --- （い）項 ---
  {
    EnergyDocumentRow& r = add("（い）", "設計内容説明書", "エネルギー消費性能が基準に適合するものであることの説明");
    r.state = "outside";
    r.where = "判定機関の様式で人が作る（工程 9 の行・外皮の参考計算の表が材料）";
  }
  {
    EnergyDocumentRow& r = add("（い）", "付近見取図", "方位、道路及び目標となる地物");
    bySheets(r, {"付近見取図", "附近見取図"}, {}, vicinityMapOf(document).has_value(),
             "付近見取図の位置を入れる（申請 › 敷地・配置図 › 付近見取図の位置）", "付近見取図の紙を図面一式に入れる");
    r.action = "vicinity";
    r.command = "set_vicinity_map";
  }
  {
    EnergyDocumentRow& r = add("（い）", "配置図", "縮尺及び方位");
    bySheets(r, {"配置図"}, {"耐力壁"}, north, "敷地の北を入れる（申請 › 敷地・配置図 › 敷地の真北）", "配置図の紙を図面一式に入れる");
    r.action = "north";
    r.command = "set_site_north";
  }
  {
    EnergyDocumentRow& r = add("（い）", "配置図", "敷地境界線、敷地内における建築物の位置及び申請に係る建築物と他の建築物との別");
    bySheets(r, {"配置図"}, {"耐力壁"}, site, "敷地境界を入れる（申請 › 敷地・配置図 › 選んだ輪郭を敷地境界にする）", "配置図の紙を図面一式に入れる");
    r.action = "site";
    r.command = "set_site_boundary";
  }
  {
    EnergyDocumentRow& r = add("（い）", "配置図", "エネルギー消費性能確保設備の位置");
    r.state = located ? "shown" : "missing";
    r.where = "機器表の「位置」（第2項）";
    if (!located) r.fix = placeFix;
    r.action = "equipment";
    r.command = "set_equipment";
  }
  {
    EnergyDocumentRow& r = add("（い）", "仕様書（仕上げ表を含む。）", "部材の種別及び寸法");
    std::vector<std::string> bare;
    for (const EnvelopePart& p : envelope.parts)
      if ((p.part == "wall" || p.part == "floor" || p.part == "ceiling" || p.part == "roof") && p.material.empty() && !p.fromRoom) {
        bare.push_back(envelopePartLabel(p.part) + " " + p.name);
        if (std::find(r.targets.begin(), r.targets.end(), p.id) == r.targets.end()) r.targets.push_back(p.id);
      }
    bySheets(r, {"仕上げ表", "断熱仕様表", "開口部仕様表"}, {}, bare.empty(),
             "断熱の仕様を入れる（" + joined(std::vector<std::string>(bare.begin(), bare.begin() + std::min<std::size_t>(bare.size(), 4))) +
                 (bare.size() > 4 ? " ほか" : "") + "。プロパティの「断熱」）",
             "仕上げ表・断熱仕様表の紙を図面一式に入れる");
    r.action = "insulation";
    r.command = "set_insulation";
  }
  {
    EnergyDocumentRow& r = add("（い）", "仕様書（仕上げ表を含む。）", "エネルギー消費性能確保設備の種別");
    std::vector<std::string> lacking;
    for (const char* kind : {"heating_cooling", "ventilation", "hot_water", "lighting"})
      if (std::none_of(equipment.begin(), equipment.end(), [&](const auto& e) { return e.kind == kind; }))
        for (const auto& [key, label] : Modeler::equipmentKinds())
          if (key == kind) lacking.push_back(label);
    bySheets(r, {"機器表"}, {}, lacking.empty(), "機器を入れる（" + joined(lacking) + "。設備の機器...）",
             "機器表の紙を図面一式に入れる");
    if (r.state == "missing" && lacking.empty() && sheetsOf(set, {"断熱範囲図"}).size() > 0) {
      r.state = "shown";  // the 機器表 rides on the insulation sheet (docs/224)
      r.where = joined(sheetsOf(set, {"断熱範囲図"}), "、") + "（機器表）";
      r.fix.clear();
    }
    r.action = "equipment";
    r.command = "set_equipment";
  }
  {
    EnergyDocumentRow& r = add("（い）", "各階平面図", "縮尺及び方位");
    bySheets(r, {"平面図"}, {"断熱範囲", "耐力壁", "金物"}, north, "敷地の北を入れる（申請 › 敷地・配置図 › 敷地の真北）", "平面図の紙を図面一式に入れる");
    r.action = "north";
    r.command = "set_site_north";
  }
  {
    EnergyDocumentRow& r = add("（い）", "各階平面図", "間取り、各室の名称、用途及び寸法並びに天井の高さ");
    std::vector<std::string> noHeight;
    for (const RoomRow& room : rooms.rows)
      if (room.counted && room.ceilingHeight <= 0 && !room.noCeiling) {
        noHeight.push_back(room.name);
        r.targets.push_back(room.id);
      }
    bySheets(r, {"平面図"}, {"断熱範囲", "耐力壁", "金物"}, !rooms.rows.empty() && noHeight.empty(),
             rooms.rows.empty() ? std::string("室を入れる（室ツール）")
                                : "天井の高さを入れる（" + joined(std::vector<std::string>(noHeight.begin(), noHeight.begin() + std::min<std::size_t>(noHeight.size(), 4))) +
                                      (noHeight.size() > 4 ? " ほか" : "") + "。室のプロパティの「天井高」）",
             "平面図の紙を図面一式に入れる");
    r.action = "rooms";
    r.command = "set_room_finish";
  }
  {
    EnergyDocumentRow& r = add("（い）", "各階平面図", "壁の位置及び種類");
    bool walls = false;
    for (const Object& o : document.objects())
      if (attr(o, "kind") == "wall") walls = true;
    bySheets(r, {"平面図"}, {"断熱範囲", "耐力壁", "金物"}, walls, "壁を入れる（壁ツール）", "平面図の紙を図面一式に入れる");
  }
  {
    EnergyDocumentRow& r = add("（い）", "各階平面図", "開口部の位置及び構造");
    std::vector<std::string> noFitting;
    for (const OpeningRow& o : openings.rows)
      if (o.fitting.empty() && !o.noFitting) {  // lane smallfix8: not one decided to have none (建具なし)
        noFitting.push_back(o.mark.empty() ? std::string("開口") : o.mark);
        if (std::find(r.targets.begin(), r.targets.end(), o.host) == r.targets.end()) r.targets.push_back(o.host);
      }
    bySheets(r, {"平面図"}, {"断熱範囲", "耐力壁", "金物"}, noFitting.empty(),
             "建具の種類を入れる（" + joined(std::vector<std::string>(noFitting.begin(), noFitting.begin() + std::min<std::size_t>(noFitting.size(), 4))) +
                 (noFitting.size() > 4 ? " ほか" : "") + "）",
             "平面図の紙を図面一式に入れる");
    r.action = "openings";
    r.command = "set_opening_fittings";
  }
  {
    EnergyDocumentRow& r = add("（い）", "各階平面図", "エネルギー消費性能確保設備の位置");
    r.state = located ? "shown" : "missing";
    r.where = "機器表の「位置」・平面図の機器の記号（第2項）";
    if (!located) r.fix = placeFix;
    r.action = "equipment";
    r.command = "set_equipment";
  }
  {
    EnergyDocumentRow& r = add("（い）", "床面積求積図", "床面積の求積に必要な建築物の各部分の寸法及び算式");
    bySheets(r, {"床面積求積図"}, {}, true, {}, "床面積求積図の紙を図面一式に入れる（階レベルと壁の囲い）");
  }
  {
    EnergyDocumentRow& r = add("（い）", "用途別床面積表", "用途別の床面積");
    bySheets(r, {"面積の表", "床面積の区分"}, {}, true, {}, "面積の表を図面一式に入れる");
    r.action = "envelope";
  }
  {
    EnergyDocumentRow& r = add("（い）", "立面図", "縮尺");
    bySheets(r, {"立面図"}, {}, true, {}, "立面図の紙を図面一式に入れる");
  }
  {
    EnergyDocumentRow& r = add("（い）", "立面図", "外壁及び開口部の位置");
    bySheets(r, {"立面図"}, {}, true, {}, "立面図の紙を図面一式に入れる");
  }
  {
    EnergyDocumentRow& r = add("（い）", "立面図", "エネルギー消費性能確保設備の位置");
    r.state = located ? "shown" : "missing";
    r.where = "機器表の「位置」（第2項。屋外機・給湯器は置き場を書く）";
    if (!located) r.fix = placeFix;
    r.action = "equipment";
    r.command = "set_equipment";
  }
  // 断面図又は矩計図
  const DetailDrawings details = detailDrawingsOf(document);
  const bool kanabakari = details.kanabakari && !kanabakariCuts(document).empty();
  const std::vector<std::string> sectionSheets = {"断面図", "矩計図"};
  const std::vector<std::string> sectionExclude = {"断熱範囲", "高さ制限"};
  {
    EnergyDocumentRow& r = add("（い）", "断面図又は矩計図", "縮尺");
    bySheets(r, sectionSheets, sectionExclude, true, {}, "断面図・矩計図の紙を図面一式に入れる");
  }
  {
    EnergyDocumentRow& r = add("（い）", "断面図又は矩計図", "建築物の高さ");
    bySheets(r, sectionSheets, sectionExclude, true, {}, "断面図の紙を図面一式に入れる");
  }
  const auto kanabakariRow = [&](const char* matter, bool ok, const std::string& notOk) {
    EnergyDocumentRow& r = add("（い）", "断面図又は矩計図", matter);
    bySheets(r, {"矩計図"}, {}, kanabakari && ok,
             !kanabakari ? std::string("矩計図を図面一式に入れる（ファイル › 矩計図・展開図...）") : notOk,
             "矩計図を図面一式に入れる（ファイル › 矩計図・展開図...）");
    if (!kanabakari) r.action = "detail_drawings", r.command = "set_detail_drawings";
    return &r;
  };
  bool roofOrCeilingInsulated = false, floorKnown = false;
  for (const EnvelopePart& p : envelope.parts) {
    if ((p.part == "roof" || p.part == "ceiling") && !p.material.empty()) roofOrCeilingInsulated = true;
  }
  const bool wholeFoundation = envelope.foundation.any && envelope.foundation.scope == "whole";
  floorKnown = wholeFoundation ? envelope.foundation.insulated
                               : std::any_of(envelope.parts.begin(), envelope.parts.end(), [](const EnvelopePart& p) {
                                   return p.part == "floor" && !p.fromRoom && !p.material.empty();
                                 });
  kanabakariRow("外壁及び屋根の構造", roofOrCeilingInsulated, "屋根か天井の断熱を入れる（プロパティの「断熱」）");
  {
    EnergyDocumentRow& r = add("（い）", "断面図又は矩計図", "軒の高さ並びに軒及びひさしの出");
    bySheets(r, sectionSheets, sectionExclude, true, {}, "断面図・矩計図の紙を図面一式に入れる");
  }
  kanabakariRow("小屋裏の構造", true, {});
  kanabakariRow("各階の天井の高さ及び構造", true, {});
  {
    EnergyDocumentRow* r =
        kanabakariRow("床の高さ及び構造並びに床下及び基礎の構造", envelope.foundation.any && floorKnown,
                      !envelope.foundation.any ? std::string("基礎を作る（構造 › 基礎）")
                      : wholeFoundation        ? std::string("基礎の立上りの断熱を入れる（外皮の参考計算の基礎壁の行から）")
                                               : std::string("1 階の床を床ツールで作って断熱を入れる"));
    if (kanabakari && !(envelope.foundation.any && floorKnown)) {
      r->action = !envelope.foundation.any ? "foundation" : "envelope";
      r->command = !envelope.foundation.any ? "generate_foundation" : "set_insulation";
    }
  }
  {
    EnergyDocumentRow& r = add("（い）", "各部詳細図", "縮尺");  // lane lawaudit1: the table's first 事項 of it
    bySheets(r, {"断熱範囲図", "矩計図"}, {}, true, {}, "断熱範囲図か矩計図の紙を図面一式に入れる");
  }
  {
    EnergyDocumentRow& r = add("（い）", "各部詳細図", "外壁、開口部、床、屋根その他断熱性を有する部分の材料の種別及び寸法");
    int lacking = 0;
    for (const EnvelopeMissing& m : envelope.missing)
      if (contains(m.what, "断熱") || contains(m.what, "熱貫流率") || contains(m.what, "床ツールの床")) {
        ++lacking;
        if (!m.id.empty() && std::find(r.targets.begin(), r.targets.end(), m.id) == r.targets.end()) r.targets.push_back(m.id);
      }
    bySheets(r, {"断熱仕様表", "断熱範囲図", "開口部仕様表", "矩計図"}, {}, lacking == 0,
             "外皮の入力表の未入力 " + std::to_string(lacking) + " 件（断熱・建具の U など。表… › 外皮の入力）",
             "断熱仕様表・開口部仕様表の紙を図面一式に入れる");
    r.action = "envelope";
    r.command = "set_insulation";
  }
  {
    EnergyDocumentRow& r = add("（い）", "各種計算書", "エネルギー消費性能に係る計算その他の計算を要する場合における当該計算の内容");
    r.state = "outside";
    const EnvelopePerformance p = envelopePerformance(document);
    r.where = "国の Web プログラムの「適判用」計算結果（人が登録システムで取る）。アプリの参考値：" + envelopePerformanceSummary(p);
    r.action = "envelope";
  }

  // --- （は）項 機器表 ---
  const auto equipmentRow = [&](const char* matter, const std::vector<std::string>& kinds, bool required, bool control) {
    EnergyDocumentRow& r = add("（は）", "機器表", matter);
    r.action = "equipment";
    r.command = "set_equipment";
    std::vector<std::string> names, lacking;
    for (const auto& e : equipment) {
      if (std::find(kinds.begin(), kinds.end(), e.kind) == kinds.end()) continue;
      names.push_back(e.name);
      std::vector<std::string> what;
      if (e.kind != "water_saving" && e.value.empty() && e.model.empty()) what.push_back("仕様");
      if (e.location.empty() && equipmentLocationGuess(document, e.kind) == "未入力") what.push_back("位置");
      if (control && e.control.empty()) what.push_back("制御方法");
      if (!what.empty()) lacking.push_back(e.name + "の" + joined(what));
    }
    if (names.empty()) {
      r.state = required ? "missing" : "if_used";
      r.fix = required ? std::string("機器を入れる（設備の機器...）") : std::string("使う時は機器を入れる（設備の機器...）");
      return;
    }
    r.where = "機器表：" + joined(names);
    r.state = lacking.empty() ? "shown" : "missing";
    if (!lacking.empty()) r.fix = "入れる：" + joined(lacking, "、") + "（設備の機器...）";
  };
  equipmentRow("空気調和設備の種別、位置、仕様、数及び制御方法", {"heating_cooling"}, true, true);
  equipmentRow("空気調和設備以外の機械換気設備の種別、位置、仕様、数及び制御方法", {"ventilation"}, true, true);
  equipmentRow("照明設備の種別、位置、仕様、数及び制御方法", {"lighting"}, true, true);
  equipmentRow("給湯器の種別、位置、仕様、数及び制御方法", {"hot_water"}, true, true);
  equipmentRow("太陽熱を給湯に利用するための設備の種別、位置、仕様、数及び制御方法", {"solar_hot_water"}, false, true);
  equipmentRow("節湯器具の種別、位置及び数", {"water_saving"}, false, false);
  equipmentRow("空気調和設備等以外のエネルギー消費性能の確保に資する建築設備の種別、位置、仕様、数及び制御方法",
               {"solar", "other"}, false, true);

  for (const EnergyDocumentRow& r : out.rows) {
    if (r.state == "shown") ++out.shown;
    else if (r.state == "missing") ++out.missing;
    else if (r.state == "check") ++out.toCheck;
  }
  out.notes = {
      std::string(out.required ? "省エネ適判の確保計画に添える図書（性能基準）。"
                  : out.route != "spec"
                      ? "新3号・建築士の設計なので省エネ適判の対象外（建築物省エネ法 第11条第1項。基準に適合させる義務は残る）。参考の照合。"
                      : "適用ルートが仕様基準なので省エネ適判は要らない（規則第2条第1項第1号イ）。参考の照合。") +
          "明示あり " + std::to_string(out.shown) + "・抜け " + std::to_string(out.missing) +
          (out.setKnown ? std::string() : "・図面一式で確認の行は図面一式を作ってから"),
      "図面一式の紙の名前と、モデルの入力で照らした（照らしただけで、判定は判定機関）。住戸は（ろ）項に代えて（は）項の機器表。",
      kSource};
  return out;
}

draw::Table energyDocumentTable(const EnergyDocumentReview& review) {
  draw::Table t;
  t.title = "省エネ適判の図書の照合（規則第3条）";
  t.headers = {"項", "図書", "明示すべき事項", "状態", "どこで（図面一式・表）", "何を入れれば"};
  for (const EnergyDocumentRow& r : review.rows)
    t.rows.push_back({r.group, r.document, r.matter, energyDocumentStateLabel(r.state), r.where, r.fix});
  t.notes = review.notes;
  return t;
}

std::string energyDocumentReviewJson(const EnergyDocumentReview& review) {
  json rows = json::array();
  for (const EnergyDocumentRow& r : review.rows)
    rows.push_back({{"group", r.group}, {"document", r.document}, {"matter", r.matter}, {"state", r.state},
                    {"state_label", energyDocumentStateLabel(r.state)}, {"where", r.where}, {"fix", r.fix},
                    {"screen", r.action}, {"command", r.command}, {"targets", r.targets}});
  return json{{"route", review.route}, {"required", review.required}, {"drawing_set_checked", review.setKnown},
              {"shown", review.shown}, {"missing", review.missing}, {"to_check", review.toCheck}, {"rows", rows},
              {"source", review.source}, {"notes", review.notes}}
      .dump();
}

std::vector<PermitCheck> energyDocumentChecks(const Document& document) {
  std::vector<PermitCheck> out;
  if (envelopeRoute(document) == "spec") return out;  // 仕様基準: no 適判 (規則第2条第1項第1号イ)
  if (energyReviewExempt(document)) {
    out.push_back({"省エネ適判の図書（規則第3条）", "対象外",
                   "新3号（法第6条第1項第3号）・建築士の設計の建築物は、省エネ適判の対象から除かれています（建築物省エネ法 第11条第1項）。"
                   "省エネ基準に適合させる義務は残ります（同法 第10条第1項）。",
                   {}});
    return out;
  }
  const EnergyDocumentReview review = energyDocumentReview(document, nullptr);
  std::string details = "抜け " + std::to_string(review.missing) + "（モデルの入力から）。図面一式の紙は「照合を開く」で照らします。";
  std::vector<ObjectId> targets;
  int n = 0;
  for (const EnergyDocumentRow& r : review.rows) {
    if (r.state != "missing") continue;
    if (++n <= 8) details += "\n抜け：" + r.document + "「" + r.matter + "」：" + r.fix;
    for (const ObjectId& id : r.targets)
      if (std::find(targets.begin(), targets.end(), id) == targets.end()) targets.push_back(id);
  }
  if (n > 8) details += "\nほか " + std::to_string(n - 8) + " 件";
  details += "\n規則第3条第1項の表（い）・（は）。照らすだけで、判定は判定機関です。";
  out.push_back({"省エネ適判の図書（規則第3条）", review.missing > 0 ? "未入力" : "入力済み", details, targets, review.missing > 0});
  return out;
}

}  // namespace sbr::doc
