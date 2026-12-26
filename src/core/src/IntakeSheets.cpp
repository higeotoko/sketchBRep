#include "sbr/doc/IntakeSheets.h"

#include "sbr/doc/Region.h"

#include <cmath>
#include <cstdio>
#include <map>

namespace sbr::doc {
namespace {

std::string yen(long long v) {
  std::string digits = std::to_string(v < 0 ? -v : v), out;
  for (std::size_t i = 0; i < digits.size(); ++i) {
    if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
    out += digits[i];
  }
  return (v < 0 ? "-" : "") + out + " 円";
}

std::string squareMetres(double m2) {
  char text[48];
  std::snprintf(text, sizeof text, "%.2f ㎡", m2);
  return text;
}

bool contains(const std::string& s, const std::string& part) { return !part.empty() && s.find(part) != std::string::npos; }

// Every word written on a sheet (its views and tables, its title block).
std::string sheetWords(const draw::Sheet& sheet) {
  std::string out;
  for (const draw::Item& i : sheet.items)
    if (!i.text.empty()) out += i.text + '\n';
  return out;
}

IntakeFix outlineFix(const std::string& key, const std::string& label) {
  return {"outline", key, "set_project_outline", "計画概要の「" + label + "」"};
}

}  // namespace

IntakeSheets intakeSheets(const Document& document, const DrawingSet* set, const std::string& setError,
                          bool wholeFloorForFee) {
  IntakeSheets out;
  const Region* region = regionOf(document);
  out.region = region ? region->name : std::string();
  out.forms = region && !region->intakeFields.empty();
  out.source = out.forms ? (region->intakeFormsSource.citation.empty() ? region->intakeFormsSource.title
                                                                       : region->intakeFormsSource.citation)
                         : std::string("地域の受付書式の欄のデータ無し（未確認）");
  const IntakeReview review = intakeReview(document, set, setError, wholeFloorForFee);
  const IntakeFee& fee = review.fee;
  const auto outline = projectOutline(document);
  const auto value = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : it->second;
  };
  const AreaTable area = areaTable(document);
  const bool areaKnown = applicationFloorAreaKnown(area);
  const double total = areaKnown ? permitTotalFloorArea(document, area) : 0.0;  // lane codereview3: as the form writes it
  const std::string workKind = value("work_kind");
  const IntakeFix workFix = outlineFix("work_kind", "工事種別");
  const IntakeFix areaFix{"area", "", "area_table", "面積の根拠図（各階の床面積）"};
  const IntakeFix scopeFix{"fee_scope", "", "intake_sheets whole_floor_for_fee", "「手数料確認用に、単一棟の新築の申請部分に全床面積を含める」"};
  const IntakeFix routeFix = outlineFix("review_exception", "審査の特例の適用");
  const IntakeFix designerFix = outlineFix("form_designer_name", "代表設計者の氏名");

  // The floor area sheets (「<階> 床面積求積図」, AreaEvidence.cpp: each storey's 床面積 合計 in ㎡ to 3 places) of the
  // drawing set, and whether each writes its storey's floor area as the area table has it (the form's total is their
  // sum).
  std::string areaSheet, areaOff;
  int areaSheets = 0;
  if (set && areaKnown)
    for (const AreaRow& row : area.rows) {
      if (!row.legalKnown || row.legalFloor <= 0) continue;
      char number[48];
      std::snprintf(number, sizeof number, "%.3f", row.legalFloor / 1e6);
      bool found = false, written = false;
      for (std::size_t i = 0; i < set->names.size() && !found; ++i)
        if (set->names[i] == levelLabel(document, row.level) + " 床面積求積図") {  // lane persona1a (U-16)
          found = true;
          written = contains(sheetWords(set->sheets[i]), number);
          areaSheet += (areaSheet.empty() ? "" : "・") + set->numbers[i] + " " + row.level + " " + number + "㎡";
        }
      if (found) ++areaSheets;
      if (!written) areaOff += (areaOff.empty() ? "" : "・") + row.level + (found ? "（求積図に " + std::string(number) + "㎡ が無い）" : "（求積図が無い）");
    }

  // The value of the application area (第三面 11 欄イ) and why it may not be given.
  struct Area {
    bool known = false;
    std::string why;
    IntakeFix fix;
  } app;
  if (workKind.empty()) app = {false, "計画概要の工事種別が未入力", workFix};
  else if (workKind != "new") app = {false, "新築でない時の申請部分の床面積（増築等の取り分）はアプリでは出しません。様式に記入", workFix};
  else if (!wholeFloorForFee) app = {false, "単一棟の新築で全床面積を申請部分にする時に選びます", scopeFix};
  else if (!areaKnown) app = {false, "床面積が読めない階がある（面積の根拠図）", areaFix};
  else app.known = true;

  int route2Fee = -1;  // -1: not known
  const auto add = [&](IntakeEntry e) {
    if (e.state == "食い違い") ++out.mismatches;
    else if (e.state == "未記入") ++out.missing;
    else if (e.state == "要確認") ++out.toCheck;
    out.entries.push_back(std::move(e));
  };
  const auto fill = [&](const RegionIntakeField& f) {
    IntakeEntry e{f.form, f.field, f.line, "", "", "", "", "", {}};
    e.note = f.note;
    const auto applicationArea = [&](const char* against) {
      if (!app.known) {
        e.state = app.fix.screen == "fee_scope" || workKind != "new" ? "要確認" : "未記入";
        e.note = app.why;
        e.fix = app.fix;
        return false;
      }
      e.value = squareMetres(fee.known ? fee.area : total);
      e.from = "面積の根拠図の延べ面積（各階の床面積の合計）";
      e.against = against;
      e.fix = areaFix;
      return true;
    };
    if (f.check == "work_kind") {
      e.fix = workFix;
      if (workKind.empty()) {
        e.state = "未記入";
        e.note = "計画概要の工事種別を選ぶと、様式のどちらの欄にレを付けるかが決まります";
      } else {
        const bool first = workKind == "new" || workKind == "extension" || workKind == "rebuild";
        e.value = std::string(first ? "□新築、増築、改築" : "□用途変更、移転、大規模修繕、大規模模様替") + " にレ（" +
                  projectOutlineText("work_kind", workKind) + "）";
        e.from = "計画概要の工事種別";
        e.against = "申請書 第三面 9 工事種別：" + projectOutlineText("work_kind", workKind) + "（Word 様式に同じ値を転記）";
        e.state = "一致";
      }
    } else if (f.check == "application_area") {
      if (applicationArea("申請書 第三面 延べ面積（Word 様式の転記と同じ計算）")) {
        e.state = "一致";
        if (set && areaSheets > 0) {
          e.against += "・各階の床面積求積図（" + areaSheet + "）";
          if (!areaOff.empty()) {
            e.state = "食い違い";
            e.note = "各階の床面積と求積図が合わない階：" + areaOff + "。面積の根拠図と図面一式を見比べます";
          }
        } else if (set) {
          e.state = "要確認";
          e.note = "図面一式に各階の床面積求積図がありません";
        }
      }
    } else if (f.check == "fee_base_area" || f.check == "fee_base_total") {
      if (applicationArea("申請部分の床面積（新築は ×1 で同じ値）")) e.state = "一致";
    } else if (f.check == "fee_bracket" || f.check == "fee_1") {
      if (!app.known) {
        applicationArea("");
      } else if (!fee.known) {
        e.state = "要確認";
        e.note = "敷地の地域に手数料のデータがありません";
        e.fix = {"region", "region", "set_site_region", "計画概要の「地域のデータ」"};
      } else {
        e.value = f.check == "fee_bracket" ? "□" + fee.bracket + " にレ" : yen(fee.fee);
        e.from = "地域の手数料表（" + (region->feeSource.title.empty() ? region->name : region->feeSource.title) + "）";
        e.against = "手数料算定基準床面積 " + squareMetres(fee.area) + "・区分 " + fee.bracket;
        e.state = fee.state == "候補" ? "一致" : "要確認";
        if (fee.state != "候補") e.note = "丸める前の面積と丸めた面積で区分が変わります。区分の境界を確認";
        e.fix = areaFix;
      }
    } else if (f.check == "fee_2" || f.check == "route2") {
      const std::string given = value("review_exception");
      e.fix = routeFix;
      if (given.empty()) {
        e.state = "未記入";
        e.note = "計画概要の「審査の特例の適用（第四面 11 イ）」を有・無から選びます（構造計算適合性判定の申請：" +
                 (value("structural_review").empty() ? std::string("未入力") : projectOutlineText("structural_review", value("structural_review"))) + "）";
      } else if (f.check == "route2") {
        e.value = given == "yes" ? "有（加算額を確認）" : "無";
        e.from = "計画概要の審査の特例の適用";
        e.against = "申請書 第四面 11 イ（様式の旧番号の「９．確認の特例」）";
        e.state = "一致";
      } else if (given == "no") {
        e.value = yen(0);
        e.from = "計画概要の審査の特例の適用：無";
        e.against = "申請書 第四面 11 イ：無";
        e.state = "一致";
        route2Fee = 0;
      } else if (!app.known) {
        applicationArea("");
      } else {
        std::string bracket;
        const int one = bracketFee(f.brackets, fee.known ? fee.area : total, &bracket);
        if (one <= 0) {
          e.state = "要確認";
          e.note = "様式の加算額の表のデータがありません";
        } else {
          e.value = yen(one) + "（" + bracket + "・構造上の棟数 1）";
          e.from = "様式の加算額の表（申請部分の床面積から）";
          e.against = "申請書 第四面 11 イ：有";
          e.state = "要確認";
          e.note = "構造上の棟数が 1 の時の額。棟数は設計者が確認";
          route2Fee = one;
        }
      }
    } else if (f.check == "fee_total") {
      if (!fee.known || !app.known || route2Fee < 0) {
        e.state = !app.known ? (app.fix.screen == "fee_scope" || workKind != "new" ? "要確認" : "未記入") : "未記入";
        e.note = "① と ② が決まると出ます";
        e.fix = !app.known ? app.fix : route2Fee < 0 ? routeFix : areaFix;
      } else {
        e.value = yen(static_cast<long long>(fee.fee) + route2Fee);
        e.from = "① " + yen(fee.fee) + "＋② " + yen(route2Fee);
        e.against = "①・② の欄";
        e.state = route2Fee > 0 ? "要確認" : "一致";
        e.fix = routeFix;
      }
    } else if (f.check == "signer") {
      const std::string agent = value("form_agent_name"), designer = value("form_designer_name");
      const bool byAgent = !agent.empty() && !value("agent").empty();
      const std::string name = byAgent ? agent : designer;
      e.fix = byAgent ? outlineFix("form_agent_name", "代理者の氏名") : designerFix;
      if (name.empty()) {
        e.state = "未記入";
        e.note = "計画概要の代表設計者（代理者がいれば代理者）の氏名を入れると記入できます";
      } else {
        e.value = name;
        e.from = byAgent ? "計画概要の代理者の氏名" : "計画概要の代表設計者の氏名";
        e.against = byAgent ? "申請書 第二面 2 代理者" : "図面の表題欄の設計者（" + designerOnDrawings(document) + "）";
        e.state = byAgent ? (contains(value("agent"), agent) ? "一致" : "要確認") : "一致";
        if (byAgent && e.state != "一致") e.note = "計画概要の「代理者」の欄に氏名「" + agent + "」が見当たりません";
      }
    } else if (f.check == "total_vs_fee") {
      e.fix = areaFix;
      if (!areaKnown) {
        e.state = "未記入";
        e.note = "床面積が読めない階がある（面積の根拠図）";
      } else if (!app.known) {
        e.value = squareMetres(total);
        e.from = "延べ面積（面積の根拠図）";
        e.state = "要確認";
        e.note = "様式３の申請部分の床面積が未記入：" + app.why;
        e.fix = app.fix;
      } else {
        e.value = squareMetres(total) + " ＝ " + squareMetres(fee.known ? fee.area : total);
        e.from = "延べ面積（面積の根拠図）と様式３の申請部分";
        e.against = "様式３ 申請部分の床面積";
        e.state = std::abs(total - (fee.known ? fee.area : total)) < 0.005 ? "一致" : "食い違い";
      }
    } else if (f.check == "kinds") {
      e.fix = {"intake_rows", "", "permit_intake_review", "「受付チェックシートの図書の種類」の表"};
      if (!set) {
        e.state = "要確認";
        e.note = "図面一式を確認できません" + (setError.empty() ? std::string() : "：" + setError);
      } else {
        int none = 0, check = 0, have = 0;
        for (const IntakeRow& r : review.rows) {
          if (r.form != f.form) continue;
          if (r.state == "図面一式にない") ++none;
          else if (r.state == "要確認" || r.state == "図面一式を確認できない") ++check;
          else if (r.state == "図面あり") ++have;
        }
        e.value = "図面あり " + std::to_string(have) + "・要確認 " + std::to_string(check) + "・図面一式にない " +
                  std::to_string(none);
        e.from = "図面一式の図面名（" + std::to_string(set->names.size()) + " 枚）";
        e.against = f.form + "の図書の種類の行";
        e.state = none == 0 && check == 0 ? "一致" : "要確認";
        if (e.state != "一致") e.note = "アプリ外の図書（構造計算書など）と合わせて設計者がそろえる";
      }
    } else if (f.check == "designer_on_drawings") {
      const std::string name = value("form_designer_name");
      e.fix = designerFix;
      if (name.empty()) {
        e.state = "未記入";
        e.note = "計画概要の代表設計者の氏名を入れると、図面一式の表題欄に入ります";
      } else if (!set) {
        e.value = designerOnDrawings(document);
        e.from = "計画概要の代表設計者";
        e.state = "記入";
        e.note = "図面一式を確認できません";
      } else {
        std::vector<std::string> without;
        for (std::size_t i = 0; i < set->sheets.size(); ++i)
          if (!contains(sheetWords(set->sheets[i]), name)) without.push_back(set->numbers[i]);
        e.value = designerOnDrawings(document);
        e.from = "計画概要の代表設計者";
        e.against = "図面一式の表題欄（" + std::to_string(set->sheets.size()) + " 枚）";
        e.state = without.empty() ? "一致" : "食い違い";
        if (!without.empty()) {
          std::string list;
          for (std::size_t i = 0; i < without.size() && i < 8; ++i) list += (i ? "・" : "") + without[i];
          e.note = "設計者の氏名が無い図面 " + std::to_string(without.size()) + " 枚：" + list +
                   (without.size() > 8 ? " ほか" : "");
          e.fix = {"drawings", "", "export_drawing_set", "図面一式（表題欄）"};
        }
      }
    } else {
      e.state = "要確認";
      e.note = "アプリでは記入しない欄";
    }
    add(std::move(e));
  };

  if (out.forms) {
    for (const RegionIntakeField& f : region->intakeFields) fill(f);
    return out;
  }
  // No forms in the data: say so, and fill what any fee worksheet asks for from the region's fee table (if any).
  IntakeEntry head{"受付書式", region ? region->name + "の受付票・手数料算定表の様式" : "敷地の地域", "", "", "", "", "要確認",
                   region ? "地域のデータに受付書式の欄がありません（未確認）。様式は申請先で確かめる"
                          : "敷地の地域が決まっていません（地名地番を入れるか、地域のデータで選ぶ）",
                   {"region", "region", "set_site_region", "計画概要の「地域のデータ」"}};
  add(std::move(head));
  if (!region || region->confirmationFees.empty()) return out;
  for (const char* check : {"work_kind", "application_area", "fee_bracket", "fee_1"}) {
    RegionIntakeField f{"（様式未確認）", "", check, "", "", {}};
    f.field = std::string(check) == "work_kind" ? "工事種別" : std::string(check) == "application_area" ? "申請部分の床面積"
              : std::string(check) == "fee_bracket" ? "手数料の面積の区分" : "確認申請の手数料";
    fill(f);
  }
  return out;
}

}  // namespace sbr::doc
