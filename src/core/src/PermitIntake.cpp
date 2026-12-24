#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/PileSheets.h"  // docs/lanes/pile2.md
#include "sbr/doc/SubmissionSet.h"  // lane submitset

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace sbr::doc {
namespace {

// docs/391: which of the drawing set's sheets stand for a kind of document (the 図書の種類 of 規則1条の3, as the
// region's intake forms name them): a sheet name containing one of `any` and none of `exclude`, at least `atLeast`
// sheets. The rows themselves (form, group, need, note) are the region's data (assets/regions); a kind not here is
// outside the app (or 該当時).
struct SheetMatch {
  std::vector<std::string> any, exclude;
  int atLeast = 1;
};

const std::map<std::string, SheetMatch>& sheetMatches() {
  static const std::map<std::string, SheetMatch> matches = {
      {"図面リスト", {{"図面リスト"}, {}, 1}},
      {"附近見取図", {{"付近見取図", "附近見取図"}, {}, 1}},
      {"配置図", {{"配置図"}, {"耐力壁"}, 1}},
      {"各階平面図", {{"平面図"}, {"断熱範囲", "耐力壁", "金物", "求積"}, 1}},  // lane codereview3: as DrawingSetCheck's isFloorPlan
      {"床面積求積図", {{"床面積求積図"}, {}, 1}},
      {"2面以上の立面図", {{"立面図"}, {}, 2}},
      {"2面以上の断面図", {{"断面図"}, {"断熱範囲", "高さ制限"}, 2}},
      {"地盤面算出表", {{"地盤面算出"}, {}, 1}},
      {"基礎伏図", {{"基礎伏図", "基礎・土台伏図"}, {}, 1}},
      {"杭位置図", {{"杭位置図"}, {}, 1}},  // lane pile2
      {"各階床伏図", {{"床伏図"}, {}, 1}},
      {"小屋伏図", {{"小屋伏図"}, {}, 1}},
      {"構造詳細図", {{"構造詳細図"}, {}, 1}},
      {"法第20条（構造規定）構造図・構造計算書等", {{"耐力壁配置図", "壁量計算表"}, {}, 1}},
      {"耐火構造等の構造詳細図", {{"耐火構造", "防火構造"}, {}, 1}},
      {"使用建築材料表", {{"使用建築材料"}, {}, 1}},
      {"室内仕上げ表", {{"仕上げ表"}, {}, 1}},
      {"開口部の採光に有効な部分の面積を算定した際の計算書", {{"採光"}, {}, 1}},
      {"有効換気量又は有効換気換算量を算定した際の計算書", {{"換気"}, {}, 1}},
      {"容積率に関する図書（敷地面積求積図など）", {{"敷地面積求積図", "床面積求積図", "面積の表"}, {}, 1}},
      {"建ぺい率に関する図書（建築面積求積図など）", {{"建築面積求積図"}, {}, 1}},
      {"天空率に関する図書", {{"天空率"}, {}, 1}},
      {"日影に関する図書", {{"日影"}, {}, 1}},
      {"換気設備関係図書", {{"機器表", "換気"}, {}, 1}},
      {"省エネ基準の図書（建築物省エネ法）", {{"省エネ", "断熱仕様表", "断熱範囲図", "開口部仕様表"}, {}, 1}},  // lane lawaudit1
      {"建築基準関係規定の図書", {{"省エネ", "断熱仕様表", "断熱範囲図", "開口部仕様表"}, {}, 1}},
      {"仕様表", {{"仕様表"}, {"開口部仕様表", "断熱仕様表"}, 1}},
      {"2面以上の軸組図", {{"軸組図"}, {}, 2}},
      {"使用構造材料一覧表", {{"構造材料"}, {}, 1}},
      {"基礎・地盤説明書", {{"地盤説明"}, {}, 1}},
      {"施工方法等計画書", {{"施工方法"}, {}, 1}},
      // Lane submitset (ペルソナ点検 F-24): every sheet of the wall quantity, the N value and the joints (表二（一）法第20条・
      // 令第42条〜第47条の確認に必要な図書), not only the two the forms name: a 新3号 building's application set left them in.
      {"構造計算書（壁量計算等を含む）",
       {{"壁量", "耐力壁", "見付面積", "四分割", "柱頭柱脚金物", "使用金物一覧", "接合金物の一覧", "基礎の配筋", "登り梁の表", "部材符号表"},
        {},
        1}},
  };
  return matches;
}

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

}  // namespace

std::vector<std::string> sheetsStandingFor(const DrawingSet& set, const std::string& kind) {
  std::vector<std::string> out;
  const auto it = sheetMatches().find(kind);
  if (it == sheetMatches().end()) return out;
  for (std::size_t i = 0; i < set.names.size() && i < set.numbers.size(); ++i) {
    const std::string& name = set.names[i];
    const bool hit = std::any_of(it->second.any.begin(), it->second.any.end(), [&](const std::string& p) { return contains(name, p); });
    const bool skip =
        std::any_of(it->second.exclude.begin(), it->second.exclude.end(), [&](const std::string& p) { return contains(name, p); });
    if (hit && !skip) out.push_back(set.numbers[i] + " " + name);
  }
  return out;
}

draw::Table intakeDrawingList(const IntakeReview& review) {
  draw::Table t;
  t.title = "図面リスト（図書の種類）";
  t.headers = {"図面番号", "図面名", "規則第1条の3による「図書の種類」", "設計者"};
  for (const auto& d : review.drawingList) {
    std::string kinds;
    for (const auto& k : d.kinds) kinds += (kinds.empty() ? "" : "・") + k;
    t.rows.push_back({d.number, d.name, kinds, review.designer});  // docs/363
  }
  return t;
}

bool applicationFloorAreaKnown(const AreaTable& area) {
  return area.legalTotal > 0 && std::all_of(area.rows.begin(), area.rows.end(), [](const AreaRow& floor) {
           return floor.legalKnown && floor.unreadableWalls == 0;
         });
}

IntakeReview intakeReview(const Document& document, const DrawingSet* set, const std::string& setError,
                          bool wholeFloorForFee) {
  IntakeReview out;
  out.designer = designerOnDrawings(document);  // docs/363
  if (!set) out.drawingError = setError.empty() ? "図面一式を作れません" : setError;
  // docs/391: the rows are the site's region's intake forms (assets/regions); none: 未確認.
  const Region* region = regionOf(document);
  const bool forms = region && !region->intakeRows.empty();
  out.region = region ? region->name : std::string();
  out.source = forms ? (region->intakeFormsSource.citation.empty() ? region->intakeFormsSource.title
                                                                   : region->intakeFormsSource.citation)
                     : std::string("地域の受付書式のデータ無し（未確認）");
  std::vector<std::vector<std::string>> kindsOf(set ? set->names.size() : 0);

  // The checks of the forms' boxes that the project outline answers (様式1-2 sections 1, 2, 5 and 6 for 横浜市),
  // named by the region's rows ('check').
  const auto outlineValues = projectOutline(document);
  const auto value = [&](const char* key) {
    const auto it = outlineValues.find(key);
    return it == outlineValues.end() ? std::string() : it->second;
  };
  const auto runCheck = [&](const RegionIntakeRow& r) {
    const auto add = [&](std::string need, std::string state, std::string note) {
      out.rows.push_back({r.form, r.group, r.kind, std::move(need), std::move(state), {}, std::move(note)});
    };
    if (r.check == "outline_summary") {
      add("必要", "アプリで出力", "確認申請のWord様式の第三号様式");
    } else if (r.check == "fire_consent") {
      const std::string use = value("main_use"), zone = value("fire_zone");
      const bool house = contains(use, "一戸建") || contains(use, "長屋");
      if (use.empty() || zone.empty())
        add("該当時", "要確認",
            "一戸建住宅（防火・準防火地域内にあるもの）、長屋の場合。主要用途・防火地域を計画概要に入れると候補を出す");
      else if (house && (zone == "fire" || zone == "quasi_fire" || contains(use, "長屋")))
        add("必要（候補）", "アプリ外",
            "主要用途「" + use + "」・" + (zone == "fire" ? "防火地域" : zone == "quasi_fire" ? "準防火地域" : "長屋"));
      else
        add("該当しない（候補）", "該当時に確認",
            "主要用途「" + use + "」と防火地域の指定から。様式の条件は一戸建住宅（防火・準防火地域内）・長屋");
    } else if (r.check == "agreement_form") {
      add("必要", "アプリで出力（第一面）", "第二面の手続の要否・状況は資料に基づいて記入");
    } else if (r.check == "power_of_attorney") {
      const std::string agent = value("form_agent_name").empty() ? value("agent") : value("form_agent_name");  // lane codereview3: as the form
      if (agent.empty()) add("該当時", "該当しない（候補）", "計画概要に代理者がない");
      else add("必要（候補）", "アプリ外", "代理者「" + agent + "」。委任状と申請書第２面の記載の整合を確認");
    } else if (r.check == "supervisor") {
      const std::string supervisor = value("form_supervisor_name").empty() ? value("supervisor") : value("form_supervisor_name");  // lane codereview3
      add("必要", supervisor.empty() ? "要確認" : "記載あり",
          supervisor.empty() ? "計画概要に工事監理者がない（未定の場合は未定と記載）" : "工事監理者「" + supervisor + "」");
    } else if (r.check == "structural_review") {
      const std::string review = value("structural_review");
      const char* text = review == "submitted" ? "申請済" : review == "not_yet" ? "未申請" : review == "not_required" ? "申請不要" : "";
      add("案件による", *text ? "記載あり" : "要確認",
          *text ? std::string("計画概要：") + text + "。特定木造建築物（仕様規定ルート）・ルート2・特定天井・土砂災害特別警戒区域は設計者が記入"
                : std::string("計画概要に構造計算適合性判定の申請の区分がない"));
    } else if (r.check == "energy_review") {
      const std::string energy = value("energy_plan");
      add("案件による", energy == "submitted" || energy == "not_required" ? "記載あり" : "要確認",
          energy == "submitted" ? "計画概要：提出済。適合性判定通知書等の添付を確認"
          : energy == "not_required" ? "計画概要：提出不要。様式の「省エネ適判無（仕様基準に適合、住宅のみ）」か他制度の活用かを確認"
          : energy == "not_yet" ? "計画概要：未提出"
                                : "計画概要に省エネ計画の提出の区分がない");
    } else {
      add(r.need, "アプリ外", r.note.empty() ? "このアプリでは照合しない項目" : r.note);
    }
  };

  for (const RegionIntakeRow& r : forms ? region->intakeRows : std::vector<RegionIntakeRow>{}) {
    if (!r.check.empty()) {
      runCheck(r);
      continue;
    }
    static const SheetMatch none;
    const auto matchIt = sheetMatches().find(r.kind);
    const SheetMatch& match = matchIt == sheetMatches().end() ? none : matchIt->second;
    const bool whenApplicable = r.need == "該当時";
    IntakeRow row;
    row.form = r.form;
    row.group = r.group;
    row.kind = r.kind;
    row.need = r.need;
    row.note = r.note;
    if (set) {
      for (std::size_t i = 0; i < set->names.size(); ++i) {
        const std::string& name = set->names[i];
        const bool hit = std::any_of(match.any.begin(), match.any.end(), [&](const std::string& p) { return contains(name, p); });
        const bool skip =
            std::any_of(match.exclude.begin(), match.exclude.end(), [&](const std::string& p) { return contains(name, p); });
        if (hit && !skip) {
          row.sheets.push_back(set->numbers[i] + " " + name);
          if (r.form == region->drawingListForm) kindsOf[i].push_back(r.kind);
        }
      }
    }
    const int found = static_cast<int>(row.sheets.size());
    if (!set) {
      row.state = match.any.empty() ? (whenApplicable ? "該当時に確認" : "アプリ外") : "図面一式を確認できない";
    } else if (match.any.empty()) {
      row.state = whenApplicable ? "該当時に確認" : "アプリ外";
    } else if (found == 0) {
      row.state = whenApplicable ? "該当時に確認" : "図面一式にない";
    } else if (found < match.atLeast) {
      row.state = "要確認";
      row.note = (row.note.empty() ? "" : row.note + "。") + std::to_string(match.atLeast) + " 枚以上が要るが " +
                 std::to_string(found) + " 枚";
    } else {
      row.state = "図面あり";
    }
    // Names the set gives for study use: say so on the row (the sheet is there, its name is not a submission name).
    if (found > 0 && std::any_of(row.sheets.begin(), row.sheets.end(), [](const std::string& s) { return contains(s, "検討用"); })) {
      row.state = "要確認";
      row.note = (row.note.empty() ? "" : row.note + "。") + "図面名が「検討用」。提出用の図面名と明示事項を確認";
    }
    // Plans: one per storey with a floor.
    if (r.kind == "各階平面図" && set && found > 0) {
      int storeys = 0;
      for (const AreaRow& f : areaTable(document).rows)
        if (f.legalKnown && f.legalFloor > 0) ++storeys;
      if (storeys > found) {
        row.state = "要確認";
        row.note = (row.note.empty() ? "" : row.note + "。") + "床のある階 " + std::to_string(storeys) + " に対して平面図 " +
                   std::to_string(found) + " 枚";
      }
    }
    out.rows.push_back(std::move(row));
  }

  // Lane smallfix7: 新3号・建築士の設計 → the rows of the documents not to attach say so (the need stays the form's).
  out.exemption = attachmentExemption(document, set);
  // Lane pile2 (docs/lanes/pile2.md): a house with piles: the 杭位置図. 規則第1条の3 has no document of that name (the
  // piles' matters are in the 仕様表・基礎・地盤説明書・施工方法等計画書 of 表二); the agency may ask for it. A row of its
  // own when the region's forms have none, said by the building's class (lane smallfix7's).
  if (hasPiles(document) &&
      std::none_of(out.rows.begin(), out.rows.end(), [](const IntakeRow& r) { return r.kind == "杭位置図"; })) {
    IntakeRow row;
    row.form = "（杭のある建物）";
    row.group = "基礎ぐい";
    row.kind = "杭位置図";
    row.need = "該当時（申請先の求め）";
    if (set) row.sheets = sheetsStandingFor(*set, row.kind);
    row.state = !set ? "図面一式を確認できない" : row.sheets.empty() ? "図面一式にない" : "図面あり";
    const std::string cls = out.exemption.effectiveClass;
    // 第3号: the exemption's note (added below) says it when it applies.
    const bool exempt = out.exemption.state == "適用" || out.exemption.state == "候補";
    row.note = cls == "3" ? (exempt ? std::string() : "第3号の建築物：杭の位置を示す図。建築士の設計なら添付を要しない")
               : cls.empty()
                   ? "建物の区分が未入力。第2号（新2号）の仕様規定の木造なら、杭の事項は仕様表・基礎・地盤説明書（基礎ぐいの先端の位置）・"
                     "施工方法等計画書（打撃・圧力・振動で設ける基礎ぐい）に書く（規則第1条の3 表二）"
                   : "第" + cls + "号：規則に杭位置図の名前は無い。杭の事項は仕様表・基礎・地盤説明書（基礎ぐいの先端の位置）・"
                                  "施工方法等計画書（打撃・圧力・振動で設ける基礎ぐい）に書く（規則第1条の3 表二）。杭位置図は申請先が求める時";
    out.rows.push_back(std::move(row));
  }
  if (out.exemption.state == "適用" || out.exemption.state == "候補")
    for (IntakeRow& row : out.rows)
      if (const ExemptDocument* d = exemptDocument(out.exemption, row.kind); d && d->state != "添付が要る")
        row.note = std::string(out.exemption.state == "候補" ? "【新3号の候補】" : "【新3号・建築士の設計】") + d->state + "（" +
                   d->basis + "）" + (row.note.empty() ? "" : "。" + row.note);

  // Lane submitset: a 特定木造建築物 (施行規則 第1条の3 第1項第1号イ(2)・表二（一）) attaches no framing plans nor 軸組図: not
  // missing from the application's set (提出用), and said so in the other sets too.
  if (const SpecificTimberReading timber = specificTimberReading(document); timber.applies())
    for (IntakeRow& row : out.rows)
      if (row.kind == "基礎伏図" || row.kind == "各階床伏図" || row.kind == "小屋伏図" || row.kind == "2面以上の軸組図") {
        if (row.state == "図面一式にない") row.state = "添付不要";
        row.note = "【特定木造建築物】添付不要（施行規則 第1条の3 第1項第1号イ(2)・表二（一）。事項は仕様表に）" +
                   (row.note.empty() ? std::string() : "。" + row.note);
      }

  // The drawing list (横浜市: 様式1-2 別紙「図面リストの記載例」): each sheet with the kinds of documents it stands for.
  if (set)
    for (std::size_t i = 0; i < set->names.size(); ++i)
      out.drawingList.push_back({set->numbers[i], set->names[i], kindsOf[i]});

  // The fee (横浜市: 様式3) for a single new building whose whole floor area is the application part.
  IntakeFee& fee = out.fee;
  fee.note = region ? region->feeNote : std::string();  // docs/390: the site's region's fees
  if (!wholeFloorForFee) {
    fee.state = "未選択";
  } else if (!region || region->confirmationFees.empty()) {
    fee.state = "地域データ無し（未確認）";
  } else if (value("work_kind") != "new") {
    fee.state = "工事種別を確認";
  } else {
    const AreaTable area = areaTable(document);
    if (!applicationFloorAreaKnown(area)) {
      fee.state = "床面積を確認";
    } else {
      const double raw = area.legalTotal / 1e6;
      fee.area = permitTotalFloorArea(document, area);  // lane codereview3: the 延べ面積 as the form writes it (第三面 11 欄)
      fee.known = true;
      fee.fee = regionConfirmationFee(*region, fee.area, &fee.bracket);
      std::string rawBracket;
      regionConfirmationFee(*region, raw, &rawBracket);
      fee.state = rawBracket == fee.bracket ? "候補" : "区分の境界を確認";
      // docs/394 (A5-4): the inspections after it, from the region's ordinance.
      const bool interim = !value("specific_process").empty();
      if (!region->interimFees.empty()) {
        IntakeFee::Line line{"中間検査", "", region->interimNote, 0, interim};
        line.fee = interim ? bracketFee(region->interimFees, fee.area, &line.bracket) : 0;
        if (!interim) line.basis = "計画概要の特定工程が空（中間検査の対象でない時）";
        fee.inspections.push_back(line);
      }
      if (!region->completionFees.empty()) {
        IntakeFee::Line line{interim ? "完了検査（中間検査を受けた建築物）" : "完了検査", "", region->completionNote, 0, true};
        line.fee = bracketFee(interim && !region->completionFeesAfterInterim.empty() ? region->completionFeesAfterInterim
                                                                                     : region->completionFees,
                              fee.area, &line.bracket);
        fee.inspections.push_back(line);
      }
      if (region->completionEnergyDetachedAdd > 0 || !region->completionEnergyDetachedBrackets.empty()) {
        const bool detached = contains(value("main_use"), "一戸建");
        const bool reviewed = value("energy_plan") == "submitted";
        IntakeFee::Line line{"完了検査の加算（省エネ適合判定を受けた一戸建ての住宅）", "", region->completionEnergyNote,
                             0, detached && reviewed};
        // docs/lanes/kanto2.md: by the area's bracket where the ordinance gives one (さいたま市), else the one sum.
        if (line.applies)
          line.fee = region->completionEnergyDetachedBrackets.empty()
                         ? region->completionEnergyDetachedAdd
                         : bracketFee(region->completionEnergyDetachedBrackets, fee.area, &line.bracket);
        if (!line.applies)
          line.basis = value("main_use").empty() ? "未入力：計画概要の主要用途が空（一戸建ての住宅なら加算があるかもしれない）"
                       : !detached ? "主要用途が一戸建ての住宅でない"
                       : value("energy_plan").empty() ? "未入力：計画概要の省エネ計画の提出が空"
                                                      : "計画概要の省エネ計画の提出が「提出済」でない（省エネ適判を受けない）";
        fee.inspections.push_back(line);
      }
      // docs/400 (A5-4): the energy review's own fee (第139号の23) for a detached house, by the evaluation method the
      // route gives: 仕様基準 → ウ (both 仕様基準); 性能基準 → ア (both worked out; one of them by 仕様基準 would be イ:
      // not told apart here, said so).
      if (!region->energyReviewDetached.empty()) {
        const bool detached = contains(value("main_use"), "一戸建");
        const bool reviewed = value("energy_plan") == "submitted";
        std::string route;
        if (const auto& site = document.settings().siteBoundary)
          if (const Object* outline = document.find(site->outline))
            if (const auto it = outline->attributes.find("energy_route"); it != outline->attributes.end()) route = it->second;
        IntakeFee::Line line{"省エネ適合判定の判定手数料", "", region->energyReviewNote, 0, false};
        const std::string method = route == "spec" ? "u" : route == "performance" ? "a" : "";
        if (value("main_use").empty()) {  // lane codereview3: not given is not 「not one」
          line.basis = "未入力：計画概要の主要用途が空";
        } else if (!detached) {
          line.basis = "主要用途が一戸建ての住宅でない（一戸建て以外は住宅部分・非住宅部分の面積の区分）";
        } else if (!reviewed) {
          line.basis = value("energy_plan").empty() ? "未入力：計画概要の省エネ計画の提出が空" : "計画概要の省エネ計画の提出が「提出済」でない";
        } else if (method.empty() || !region->energyReviewDetached.count(method)) {
          line.basis = "省エネの適用ルート（仕様基準・性能基準）が未入力（省エネ › 省エネの適用ルート・地域）";
        } else {
          const auto [under, over] = region->energyReviewDetached.at(method);
          const bool large = fee.area >= region->energyReviewEdgeM2 - 1e-9;
          line.applies = true;
          line.fee = large ? over : under;
          line.bracket = std::string(method == "u" ? "ウ（外皮・一次エネとも仕様基準）" : "ア（外皮・一次エネとも計算）") +
                         "・" + std::to_string(std::lround(region->energyReviewEdgeM2)) + (large ? "㎡以上" : "㎡未満");
          if (method == "a")
            line.basis = "外皮か一次エネルギーの片方を仕様基準で確かめる時はイ（25,000円・200㎡以上 28,000円）。ここでは見分けていません";
        }
        fee.inspections.push_back(line);
      }
    }
  }
  return out;
}

std::optional<IntakeFee::Line> changeOfPlanFee(const Document& document, double changedM2, double addedM2) {
  const Region* region = regionOf(document);
  if (!region || region->confirmationFees.empty() || !(region->changeFactor > 0)) return std::nullopt;
  if (!(changedM2 >= 0) || !(addedM2 >= 0) || changedM2 + addedM2 <= 0) return std::nullopt;
  const double area = std::round((changedM2 * region->changeFactor + addedM2) * 100.0) / 100.0;
  IntakeFee::Line line{"計画の変更の確認申請", "", region->changeNote, 0, true};
  line.fee = regionConfirmationFee(*region, area, &line.bracket);
  char text[96];
  std::snprintf(text, sizeof text, "%.2f㎡（変更 %.2f㎡×%g＋増加 %.2f㎡）・", area, changedM2, region->changeFactor, addedM2);
  line.bracket = text + line.bracket;
  return line;
}

}  // namespace sbr::doc
