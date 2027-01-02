// Lane effects1 (docs/lanes/effects1.md): what check_drawing_set finds of the model alone ('model' in its answer), taken out
// of the command so that the effects of an edit (EditEffects.h) read the very same list, in the app and for the AI.
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionAssist.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/EditEffects.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PlanPlaces.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string findingsMade(const Document& document) {
  json model = json::array();
    for (const auto& f : construction::membersThroughRoofs(document)) {
      model.push_back({{"kind", "frame_through_roof"}, {"severity", doc::drawingFindingSeverity("frame_through_roof")}, {"text", f.text},
                       {"roof", f.roof}, {"members", f.members}, {"most_mm", std::round(f.most * 10) / 10}});
    }
  // Lane sillwall: outer walls over a sill that do not come down past it: the sill shows in elevations.
  {
    std::vector<doc::ObjectId> open;
    for (const auto& f : doc::Modeler::wallSillFits(document))
      if (f.status == "open") open.push_back(f.wall);
    if (!open.empty()) {
      model.push_back({{"kind", "wall_above_sill"},
                       {"text", "外壁 " + std::to_string(open.size()) + " 枚が、下の土台まで下りていません。立面図・断面図で、基礎の上の土台がむき出しに見えます。"
                                "ツール › 基礎 › 「外壁を土台まで下ろす（水切り）」で下ろします"},
                       {"walls", open}, {"severity", doc::drawingFindingSeverity("wall_above_sill")}});
    }
  }
  // Lane doma: an earth floor (a room's floor under the FL) that is no shape yet, or out of date.
  {
    const auto issues = doc::earthFloorIssues(document);
    if (!issues.empty()) {
      std::string joined;
      for (const std::string& t : issues) joined += (joined.empty() ? "" : "\n") + t;
      model.push_back({{"kind", "earth_floor_not_shaped"}, {"severity", doc::drawingFindingSeverity("earth_floor_not_shaped")},
                       {"text", joined}, {"count", issues.size()}});
    }
  }
  // Lane refbuild3: a lowered floor out of date, or a part of it not evaluated.
  {
    const auto issues = doc::loweredFloorIssues(document);
    if (!issues.empty()) {
      std::string joined;
      for (const std::string& t : issues) joined += (joined.empty() ? "" : "\n") + t;
      model.push_back({{"kind", "lowered_floor"}, {"severity", doc::drawingFindingSeverity("lowered_floor")},
                       {"text", joined}, {"count", issues.size()}});
    }
  }
  // docs/467 §6: an opening wider than the clear width between its columns (the frame kept them at its edges and said
  // so when it was made; the sheets show the door over the columns).
  {
    std::map<std::string, int> columnsIn;  // "host index" -> how many columns it runs into
    for (const doc::Object& o : document.objects())
      if (const auto it = o.attributes.find("opening_edge_in_column"); it != o.attributes.end()) ++columnsIn[it->second];
    if (!columnsIn.empty())
      for (const doc::OpeningRow& r : doc::openingSchedule(document).rows) {
        const auto it = columnsIn.find(r.host + " " + std::to_string(r.index));
        if (it == columnsIn.end()) continue;
        model.push_back({{"kind", "opening_over_column"}, {"severity", "warning"}, {"ids", {r.host}}, {"opening", r.openingId},
                         {"columns", it->second},
                         {"text", "開口 " + (r.mark.empty() ? r.hostName : r.mark) + "（幅 " + std::to_string(std::lround(r.width)) +
                                      "）の縁が、脇の柱 " + std::to_string(it->second) +
                                      " 本に掛かります。柱の内法に収まる幅にするか、開口か柱の位置を動かします"}});
      }
  }
  // Lane auditfix1 (審査 A-4): columns and braces running through a door or a window: the sheets show both, and a brace
  // there cannot be a 耐力壁's. (The studs are the stage 3 row's.)
  {
    std::map<std::string, std::vector<const doc::OpeningMember*>> byOpening;
    const doc::OpeningMembers through = doc::membersThroughOpenings(document);
    for (const auto& one : through.members)
      if (!one.edge && one.kind != "stud") byOpening[one.hostName + " の " + one.opening].push_back(&one);
    for (const auto& [where, members] : byOpening) {
      json ids = json::array();
      std::string columns, braces;
      for (const auto* one : members) {
        ids.push_back(one->id);
        std::string& list = one->kind == "brace" ? braces : columns;
        list += (list.empty() ? "" : "・") + one->name;
      }
      std::string text = "開口（" + where + "）の中を";
      if (!columns.empty()) text += "柱（" + columns + "）";
      if (!braces.empty()) text += std::string(columns.empty() ? "" : "と") + "筋かい（" + braces + "）";
      text += "が通っています。" + std::string(braces.empty() ? "" : "この筋かいの壁は耐力壁に数えていません（壁量計算表・耐力壁の一覧は未評価）。") +
              "開口か、柱・筋かいの位置を動かします";
      model.push_back({{"kind", "member_in_opening"}, {"severity", doc::drawingFindingSeverity("member_in_opening")}, {"ids", ids},
                       {"text", text}, {"basis", "建築基準法施行令 第46条第1項・第4項（釣合い良く配置した軸組）、第47条第1項"}});
    }
  }
  // Lane drawcheck §12 (ペルソナ 2 G-02): a roof, a canopy, a balcony past the site's boundary (法第44条 on a road's side).
    for (const doc::SiteOverhang& o : doc::siteOverhangs(document)) {
      const std::string severity = o.road ? "error" : "warning";
      model.push_back({{"kind", "over_site_boundary"}, {"severity", severity}, {"text", doc::siteOverhangText(o)},
                       {"part", o.part}, {"edge", o.edge + 1}, {"road", o.road}, {"over_mm", std::round(o.overMm)},
                       {"basis", o.road ? "建築基準法 第44条第1項（道路内の建築制限）" : "建築基準法施行令 第1条第一号（敷地）"}});
    }
  // Lane frame5 (N1-01・G-09): a 基礎天端 under GL+300 (告示1347号 第一 第3項三号); a stair whose floor above is closed.
  {
    for (const auto& issue : construction::foundationRiseIssues(document)) {
      model.push_back({{"kind", "foundation_rise_short"}, {"severity", "warning"}, {"text", construction::foundationRiseText(issue)},
                       {"frame", issue.frameId}, {"rise_mm", std::round(issue.rise)}, {"shortfall_mm", std::round(issue.shortfall)},
                       {"basis", "平成12年建設省告示第1347号 第一 第3項三号（布基礎は第4項一号）"}});
    }
    // Lane sheetfix1 (A-5, A-6): bolts standing in a 人通口; the 人通口 that do not fit the guide's example.
    for (const auto& c : doc::passageBoltClashes(document)) {
      model.push_back({{"kind", "bolt_in_passage"}, {"severity", "warning"},
                       {"text", c.plan + " の" + (c.added ? "足した" : "") + "人通口（" + std::to_string(std::llround(c.x)) + ", " + std::to_string(std::llround(c.y)) +
                                    "）の中に、アンカーボルトが " + std::to_string(c.bolts.size()) + " 本立ちます。" +
                                    (c.jointInTheWay ? "土台の継手が、置ける所（" + std::to_string(std::llround(c.freeX)) + ", " + std::to_string(std::llround(c.freeY)) +
                                                      "）をふさいでいます。架構を作り直すと継手がそこをよけ、続けて基礎を作り直すと人通口がそこへ移ります。"
                                     : c.unavoidable ? "この立上りには、決まった位置のボルト（土台の端・継手・耐力壁の柱のそば）を避けて置ける所がありません。土台の継手か耐力壁の位置を変えるか、"
                                                  "この区画に床下点検口を設けて人通口を外します。"
                                     : c.added ? "基礎を作り直すとボルトを避けた所に置き直します。"
                                             : "人通口を立上りに沿って " + std::to_string(std::llround(c.moveMm)) + " mm ずらします（土台の端・継手・耐力壁の柱のそばのボルトは位置の決まりが先です。"
                                               "それ以外のボルトは、架構を作り直すと人通口を避けます）。")},
                       {"at", {std::round(c.x), std::round(c.y)}}, {"bolts", c.bolts}, {"auto", c.added}, {"move_mm", c.moveMm}});
    }
    if (const auto guide = doc::passageGuideReport(document); guide.ng + guide.undecided > 0) {
      model.push_back({{"kind", "passage_guide"}, {"severity", "warning"}, {"text", guide.text}, {"passages", guide.passages},
                       {"basis", doc::kPassageBasis}});
    }
    // Lane frame5b (N3-02): a wall no frame member is near (a wall drawn after the frame, or left out of its plan).
    for (const auto& w : construction::wallsWithoutFrame(document)) {
      model.push_back({{"kind", "wall_without_frame"}, {"severity", "warning"},
                       {"text", "壁「" + w.name + "」の所に、木造架構「" + w.frame + "」の柱・土台・間柱がありません（壁が架構の範囲から約 " +
                                    std::to_string(static_cast<long long>(std::llround(w.beyond))) +
                                    " mm 外にあります）。伏図・金物の図にも出ません。「壁から架構を作る」で作り直して範囲を壁の全部に合わせます。"},
                       {"wall", w.wall}, {"frame", w.frameId}, {"beyond_mm", std::round(w.beyond)}});
    }
    // Lane beams2: a 横架材 over its long-term allowable stress (参考値) is named: the beam, what it carries, the way out.
    {
      const json all = json::parse(doc::allBeamChecks(document), nullptr, false);
      // Lane sheetfix1: the long spans not worked out (A-3, one warning) and the eaves with nothing under them (A-4).
      if (all.is_object()) {
        json longOnes = json::array();
        double most = 0;
        for (const auto& b : all.value("beams", json::array()))
          if (b.contains("long_span")) {
            const double mm = b.at("long_span").value("span_mm", 0.0);
            longOnes.push_back({{"beam", b.value("id", std::string())}, {"storey", b.value("storey", std::string())}, {"name", b.value("name", std::string())},
                                {"axis", b.value("axis", std::string())}, {"line_mm", b.value("line_mm", 0.0)}, {"span_mm", mm}, {"supports_found", b.at("long_span").value("supports_found", true)}});
            most = std::max(most, mm);
          }
        if (!longOnes.empty()) {
          model.push_back({{"kind", "beam_long_span"}, {"severity", "warning"},
                           {"text", "支えの間が 4 m を超える横架材 " + std::to_string(longOnes.size()) + " 本を計算できていません（いちばん長い所 " +
                                        std::to_string(std::llround(most)) + " mm）。長さだけを知らせています（4 m は目安で、法令の限度ではありません）。"
                                        "途中に柱を足すか、荷重と梁の材を入れて計算します（構造・材料の入力）。"},
                           {"beams", longOnes}});
        }
        for (const auto& e : all.value("unsupported_roof_edges", json::array())) {
          json f = e;
          f["kind"] = "roof_edge_unsupported";
          f["severity"] = "warning";
          model.push_back(f);
        }
      }
      if (all.is_object())
        for (const auto& b : all.value("beams", json::array()))
          if (b.value("status", std::string()) == "over") {
            model.push_back({{"kind", "beam_over"}, {"severity", "warning"}, {"text", "横架材「" + b.value("name", std::string()) + "」（" + b.value("storey", std::string()) + "）が参考の照合で許容を超えます：" + b.value("text", std::string())},
                             {"beam", b.value("id", std::string())}, {"basis", "令第82条・第89条（長期の許容応力度）・告示第1452号・第1459号の参考の照合（構造計算書ではありません）"}});
          }
    }
    for (const auto& issue : doc::Modeler::stairFloorIssues(document)) {
      model.push_back({{"kind", "stair_floor_closed"}, {"severity", "warning"},
                       {"text", "階段「" + issue.name + "」が着く階の床を床の部材 " + std::to_string(issue.closing) +
                                    " 枚が塞いでいます（開口が無く、2 階平面図に階段が描かれません）。架構を作り直すと階段の範囲を床の開口にします"
                                    "（スラブは open_floor_for_stair）。"},
                       {"stair", issue.stair}, {"closing", issue.closing}, {"closers", issue.closers}});
    }
  }
  // Lane drawcheck §12 (ペルソナ 2 G-05): in a 防火地域 / 準防火地域, the openings in the 延焼のおそれのある部分 with no
  // 防火設備 given (法第61条), and those whose storey could not be read (not compared at all).
  {
    const auto fire = doc::fireSpreadStudy(document, false, true);
    json missing = json::array(), unread = json::array();
    for (const auto& r : fire.openings) {
      if (r.status == doc::FireSpreadStudy::Status::EquipmentMissing) missing.push_back(r.row.mark.empty() ? r.row.host : r.row.mark);
      if (r.status == doc::FireSpreadStudy::Status::Unchecked && r.note == "開口の所属階を確認")
        unread.push_back(r.row.mark.empty() ? r.row.host : r.row.mark);
    }
    if (!missing.empty()) {
      model.push_back({{"kind", "fire_equipment_missing"}, {"severity", "warning"},
                       {"text", "延焼のおそれのある部分の外壁の開口 " + std::to_string(missing.size()) +
                                    " か所に防火設備が未入力です（防火地域・準防火地域：建築基準法 第61条）。開口を選んで防火設備を入れます。"
                                    "表「外壁・軒裏・開口部の延焼確認」に「防火設備が未入力」と出ています。"},
                       {"openings", missing}, {"basis", "建築基準法 第61条"}});
    }
    // Lane bugfix2 (コードレビュー 15): the storeys not read from the levels' names: nothing compared, said so.
    if (fire.configured && fire.floors.empty() && !document.settings().levels.empty()) {
      model.push_back({{"kind", "fire_levels_unread"}, {"severity", "warning"},
                       {"text", "延焼のおそれのある部分の照合で、階（1 階の床・2 階の床）をレベルの名前から読めませんでした（「1FL」「1階」などの名前に"
                                "します。同じ高さに 2 つ、1 階が無い時も読めません）。開口と外壁の照合をしていません。"}});
    }
    if (!unread.empty()) {
      model.push_back({{"kind", "fire_opening_unread"}, {"severity", "warning"},
                       {"text", "開口 " + std::to_string(unread.size()) + " か所の階を読めず、延焼のおそれのある部分の照合をしていません"
                                "（開口が載る壁の階と、開口の高さを確かめます）。"},
                       {"openings", unread}});
    }
  }
  // Lane persona3a: what the sheets say differently of the same house after it was changed. K-02: rooms without
  // a floor (counted as floor, the 求積図・計画概要 and stage 3 say it); K-04: the wall quantity's inputs no longer
  // the model's; K-09: one mark over openings of different product numbers.
  {
    for (const doc::AreaRow& r : doc::areaTable(document).rows) {
      if (r.roomsWithoutFloor.empty()) continue;
      std::string names;
      for (const auto& n : r.roomsWithoutFloor) names += (names.empty() ? "" : "・") + n;
      model.push_back({{"kind", "room_without_floor"}, {"severity", doc::drawingFindingSeverity("room_without_floor")}, {"level", r.level}, {"rooms", r.roomsWithoutFloor},
                       {"area_m2", std::round(r.roomsWithoutFloorArea / 1e4) / 100},
                       {"text", r.level + "：床（スラブ）の無い室 " + names + "。面積の表・求積図・計画概要では床として数えています。"
                                "床ならスラブツールで床を描き、吹抜けなら室を外します"}});
    }
    for (const doc::InputDiffer& d : doc::inputDiffers(document)) {
      model.push_back({{"kind", d.kind}, {"severity", "warning"}, {"text", d.text}});
    }
    if (document.settings().wallCalculation != "{}")
      if (const auto made = construction::checkWallQuantity(document)) {
        const json report = json::parse(*made, nullptr, false);
        if (report.is_object() && !report.value("model_differs", json::array()).empty()) {
          std::string text;
          for (const auto& d : report.at("model_differs")) text += (text.empty() ? "" : "\n") + d.value("text", std::string());
          model.push_back({{"kind", "wall_inputs_differ"}, {"severity", doc::drawingFindingSeverity("wall_inputs_differ")}, {"differs", report.at("model_differs")},
                           {"text", "壁量の計算の入力がモデルと違います（壁量計算表・見付面積算定図）：\n" + text}});
        }
      }
    for (const doc::OpeningTypeRow& t : doc::openingSchedule(document).types) {
      if (t.products.empty()) continue;
      std::string list;
      for (const auto& p : t.products) list += (list.empty() ? "" : "・") + p;
      model.push_back({{"kind", "mark_over_products"}, {"severity", doc::drawingFindingSeverity("mark_over_products")}, {"mark", t.mark}, {"products", t.products},
                       {"text", t.mark + "：同じ符号に品番の違う開口 " + list + "（建具表には 1 つしか出ません）"}});
    }
  }
  // lane energyfix: inputs that contradict one another on the sheets, or are missing there
    for (const doc::SheetAgreementFinding& f : doc::sheetAgreementFindings(document)) {
      model.push_back({{"kind", f.kind}, {"severity", doc::drawingFindingSeverity(f.kind)}, {"text", f.text}, {"ids", f.ids}});
    }
  // lane sitefix1: what does not fit when the house is built as drawn
    for (const doc::SiteFit& f : doc::siteFits(document)) {
      if (f.elsewhere) continue;
      model.push_back({{"kind", f.kind}, {"severity", "warning"}, {"text", f.text + "。" + f.todo + "。"}, {"ids", f.ids},
                       {"at", {std::round(f.at.X()), std::round(f.at.Y())}}});
      if (f.workOnly) model.back()["construction_only"] = true;  // lane drawfix2: on the construction set's sheets only
    }
  return model.dump(-1, ' ', false, json::error_handler_t::replace);
}
}  // namespace

std::string drawingSetModelFindings(const Document& document) {
  return document.kept<std::string>("drawing_set_model_findings", [&] { return findingsMade(document); });
}
}  // namespace sbr::doc
