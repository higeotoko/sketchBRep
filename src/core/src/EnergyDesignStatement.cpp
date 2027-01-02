// Lane energydoc (docs/lanes/energydoc.md): the 設計内容説明書 of a house shown to meet the 省エネ基準 by the 仕様基準.
//
// 建築基準法施行規則 第1条の3 第1項 表二（八十五の二）(e-Gov, the text in force from 2026-11-24, read 2026-12-17): a building
// under 建築物省エネ法 第10条第1項 and 同法施行規則 第2条第1項第1号 (no 省エネ適判) adds to its 確認申請 the 設計内容説明書,
// 「…同規則第二条第一項第一号イ又はロに掲げる基準に適合するものであることの説明」. 規則 第2条第1項第1号イ is 基準省令
// 第1条第1項第2号イ(2)・ロ(2) (the 仕様基準: 平成28年国土交通省告示第266号 1・2). The law gives no form; 国土交通省's
// 「仕様基準に基づく仕様表作成ツール【木造戸建て住宅用】」 (Ver.1.7, 2026-05-01, its sheet 「C 仕様表（仕様基準）」 may be used
// as a part of the design documents of the application, its own words) lays the explanation out: 基本情報, 外皮基準：断熱仕様
// (7 parts), 外皮基準：窓, 外皮基準：ドア, 一次エネルギー消費量基準：設備仕様 (暖房・冷房・換気・給湯・照明). The sheet follows
// that order with the values the model has; a value not given is 「未入力」, never guessed.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <tuple>
#include <string>
#include <vector>

#include "sbr/doc/FoundationInsulation.h"  // lane energyfix
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"

namespace sbr::doc {
namespace {

std::string valueOf(const std::map<std::string, std::string>& outline, const char* key) {
  const auto it = outline.find(key);
  return it == outline.end() ? std::string() : it->second;
}

std::string orMissing(const std::string& s) { return s.empty() ? std::string("未入力") : s; }

bool has(const std::string& s, const char* word) { return s.find(word) != std::string::npos; }

// The number written after `label` in `text` ("U=2.33　η=0.49" → 2.33 for "U="); negative when there is none.
double after(const std::string& text, const std::string& label) {
  const std::size_t at = text.find(label);
  if (at == std::string::npos) return -1;
  const char* from = text.c_str() + at + label.size();
  char* end = nullptr;
  const double v = std::strtod(from, &end);
  return end == from ? -1 : v;
}

std::string joined(const std::vector<std::string>& words, const char* sep = "、") {
  std::string out;
  std::vector<std::string> seen;
  for (const std::string& w : words) {
    if (w.empty() || std::find(seen.begin(), seen.end(), w) != seen.end()) continue;
    seen.push_back(w);
    out += (out.empty() ? "" : sep) + w;
  }
  return out;
}

std::string fixed(double v, int digits) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.*f", digits, v);
  return buf;
}

// The checklist's verdict words for the table's own (照合) words: 満たす → 適, 不足 → 不適, 未評価/未入力 → 未入力 ...
std::string verdictOf(const std::vector<std::string>& verdicts) {
  if (verdicts.empty()) return "該当なし";
  bool fails = false, open = false, missing = false;
  for (const std::string& v : verdicts) {
    if (has(v, "不足")) fails = true;
    else if (has(v, "未入力") || has(v, "未評価")) missing = true;
    else if (has(v, "要確認") || has(v, "図で確認")) open = true;
  }
  return fails ? "不適" : missing ? "未入力" : open ? "要確認" : "適";
}

const std::vector<std::string>* checklistRow(const draw::Table& checklist, const char* part) {
  for (const auto& r : checklist.rows)
    if (r.size() >= 5 && r[1] == part) return &r;
  return nullptr;
}

}  // namespace

draw::Table energyDesignStatement(const Document& document, const std::string& date) {
  draw::Table t;
  t.title = "設計内容説明書（省エネ基準・仕様基準）";
  t.headers = {"区分", "項目", "この建物（設計値）", "基準値", "適否(参考)", "記載のある図書"};
  if (envelopeRoute(document) != "spec") return t;  // 性能基準: the 省エネ適判's own 設計内容説明書 (規則第3条), outside the app

  const auto outline = projectOutline(document);
  const int region = energyRegion(document);
  const std::string regionText = region >= 1 && region <= 8 ? std::to_string(region) + " 地域" : std::string("未入力");
  const draw::Table insulation = insulationSpecificationTable(document);
  const draw::Table openings = openingSpecificationTable(document);
  const draw::Table checklist = energySpecChecklist(document);
  std::vector<std::string> all;  // every verdict of the 外皮・設備 rows, for the last row
  const auto row = [&](const std::string& group, const std::string& item, const std::string& value, const std::string& need,
                       const std::string& verdict, const std::string& where) {
    t.rows.push_back({group, item, value, need, verdict, where});
    if (!verdict.empty()) all.push_back(verdict);
  };

  // --- 説明（規則 表二（八十五の二）の明示すべき事項そのもの） ---
  // Short cells: a table's cells do not wrap, and a table too wide is split into column groups on more sheets.
  t.rows.push_back({"説明", "適合させる基準", "建築物省エネ法施行規則 第2条第1項第1号イ", "", "", ""});
  t.rows.push_back({"説明", "", "（基準省令 第1条第1項第2号イ(2)・ロ(2)：仕様基準）", "", "", ""});
  t.rows.push_back({"説明", "確かめ方", "外皮・設備とも仕様基準（平成28年国土交通省告示第266号 1・2）", "", "", ""});
  t.rows.push_back({"説明", "", "下の各部位・設備が基準値を満たすことで適合を説明する", "", "", ""});
  t.rows.push_back({"説明", "省エネ適判", "要しない（確認申請の中で適合を確かめる）", "", "", ""});

  // --- 基本情報（仕様表作成ツール「A 基本情報」の欄） ---
  std::string architect;
  {
    const std::string grade = valueOf(outline, "form_designer_grade");
    architect = grade == "first" ? "一級建築士" : grade == "second" ? "二級建築士" : grade == "wood" ? "木造建築士" : "";
    if (!architect.empty()) {
      if (const auto by = valueOf(outline, "form_designer_authority"); !by.empty()) architect += "（" + by + "登録）";
      if (const auto n = valueOf(outline, "form_designer_number"); !n.empty()) architect += "第" + n + "号";
    }
  }
  std::string office;
  {
    const std::string grade = valueOf(outline, "form_designer_office_grade");
    const std::string number = valueOf(outline, "form_designer_office_number");
    if (!number.empty()) {
      office = (grade == "first" ? "一級建築士事務所" : grade == "second" ? "二級建築士事務所" : grade == "wood" ? "木造建築士事務所" : "建築士事務所") +
               std::string("　") + valueOf(outline, "form_designer_office_prefecture") + "知事登録第" + number + "号";
    }
  }
  t.rows.push_back({"基本情報", "申請する建築士名", orMissing(valueOf(outline, "form_designer_name")), "", "", ""});
  t.rows.push_back({"基本情報", "建築士番号", orMissing(architect), "", "", ""});
  t.rows.push_back({"基本情報", "会社名", orMissing(valueOf(outline, "form_designer_office")), "", "", ""});
  t.rows.push_back({"基本情報", "事務所登録", orMissing(office), "", "", ""});
  t.rows.push_back({"基本情報", "物件名", orMissing(valueOf(outline, "project_name")), "", "", ""});
  t.rows.push_back({"基本情報", "建設地", orMissing(valueOf(outline, "address")), "", "", ""});
  t.rows.push_back({"基本情報", "地域の区分", regionText, "", "", ""});
  t.rows.push_back({"基本情報", "建物の種類・構法", "一戸建ての住宅・木造軸組構法", "", "", ""});
  // Lane energyext: the 記入日 as the drawings' date (the title block's), the date alone in its cell.
  t.rows.push_back({"基本情報", "記入日", date.empty() ? std::string("未入力（図面の日付が入る）") : date, "", "", ""});

  // --- 外皮基準：断熱仕様（告示第266号 1(2)ロ(イ)、断熱材の熱抵抗 R） ---
  const std::string insulationSheets = "断熱仕様表・断熱範囲図";
  for (const char* part : {"屋根", "天井", "壁"}) {
    std::vector<std::string> values, needs, verdicts;
    for (const auto& r : insulation.rows) {
      if (r.size() < 7 || r[0].rfind(part, 0) != 0) continue;
      if (r[3] == "未入力" && r[2] == "—") {  // lane codereview3: parts with no insulation given
        values.push_back("断熱材の入力なし " + r[4] + " か所");
        verdicts.push_back(r[6]);
        continue;
      }
      values.push_back(r[1] + "　厚さ " + r[2] + " mm　" + r[3]);
      needs.push_back(r[5]);
      verdicts.push_back(r[6]);
    }
    if (values.empty())  // lane lawsafe1 E4: no roof and no ceiling in the model, as the checklist reads it
      if (const auto* c = checklistRow(checklist, part); c && (*c)[4] == "未入力") values.push_back((*c)[3]), verdicts.push_back("未入力");
    row("外皮：断熱仕様", part, values.empty() ? "該当部位なし" : joined(values), joined(needs),
        verdictOf(verdicts), insulationSheets);
  }
  // Lane energyext: floors and foundation stems are given as 外気に接する部分 / その他の部分 (set_insulation 'exposure',
  // attribute insulation_exposure); one not given is read as before (a floor その他, a stem 外気に接する) and said to be
  // looked at (要確認). 告示 備考6: 外気に接する床のうち床面積の合計の 5％以下の部分は「その他の部分」とみなせる (the person's call).
  // Lane energyfix: the stems' verdict is the checklist's (one source, FoundationInsulation.h): a stem not given is compared
  // with both values there, and only where the part decides is it 要確認.
  int floorsNotGiven = 0, stemsNotGiven = 0, stemsOpen = 0;
  for (const FoundationStemInsulation& s : foundationStemInsulation(document))
    if (s.exposure.empty()) {
      ++stemsNotGiven;
      stemsOpen += s.verdict != "満たす";
    }
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "slab") continue;
    const auto ins = o.attributes.find("insulation");
    const bool insulated = ins != o.attributes.end() && has(ins->second, "\"material\"");
    const bool given = o.attributes.count("insulation_exposure") > 0;
    if (insulated && !given) ++floorsNotGiven;
  }
  {
    std::vector<std::string> values, needs, verdicts, outsideValues, outsideNeeds, outsideVerdicts;
    for (const auto& r : insulation.rows) {
      if (r.size() < 7 || r[0].rfind("床", 0) != 0) continue;
      if (r[3] == "未入力" && r[2] == "—") {  // lane codereview3
        values.push_back("断熱材の入力なし " + r[4] + " か所");
        verdicts.push_back(r[6]);
        continue;
      }
      const bool outside = r[0] == "床（外気に接する部分）";
      (outside ? outsideValues : values).push_back(r[1] + "　厚さ " + r[2] + " mm　" + r[3]);
      (outside ? outsideNeeds : needs).push_back(r[5]);
      (outside ? outsideVerdicts : verdicts).push_back(r[6]);
    }
    for (const Object& o : document.objects()) {  // given as 外気に接する, without insulation
      const auto kind = o.attributes.find("kind");
      const auto exposure = o.attributes.find("insulation_exposure");
      if (kind == o.attributes.end() || kind->second != "slab" || exposure == o.attributes.end() || exposure->second != "outside_air") continue;
      const auto ins = o.attributes.find("insulation");
      if (ins != o.attributes.end() && has(ins->second, "\"material\"")) continue;
      outsideValues.push_back(o.name + "　断熱材の入力なし");
      outsideVerdicts.push_back("未入力");
    }
    const std::string outsideNeed = region < 1 || region > 8 ? "地域未入力"
                                    : region <= 3            ? "充填 R≧5.2・外張 R≧3.8"
                                    : region <= 7            ? "充填 R≧3.3・外張 R≧2.5"
                                                             : "基準なし";
    if (!outsideValues.empty()) {
      std::string verdict = verdictOf(outsideVerdicts);
      if (floorsNotGiven > 0 && verdict == "適") verdict = "要確認";  // a floor not given may be one too
      row("外皮：断熱仕様", "床（外気に接する部分）",
          joined(outsideValues) + (floorsNotGiven > 0 ? "　ほかに区別の入力の無い床 " + std::to_string(floorsNotGiven) : std::string()),
          outsideNeeds.empty() ? outsideNeed : joined(outsideNeeds), verdict, insulationSheets);
    } else if (floorsNotGiven > 0) {
      t.rows.push_back({"外皮：断熱仕様", "床（外気に接する部分）",
                        "未入力（外気に接するかの入力が無い床 " + std::to_string(floorsNotGiven) + "）", outsideNeed,
                        "要確認", insulationSheets});
      all.push_back("要確認");
    } else {
      row("外皮：断熱仕様", "床（外気に接する部分）", "該当部位なし", outsideNeed, "該当なし", insulationSheets);
    }
    if (values.empty())  // lane lawsafe1 E4
      if (const auto* c = checklistRow(checklist, "床（その他の部分）"); c && (*c)[4] == "未入力") values.push_back((*c)[3]), verdicts.push_back("未入力");
    row("外皮：断熱仕様", "床（その他の部分）", values.empty() ? "該当部位なし" : joined(values), joined(needs),
        verdictOf(verdicts), insulationSheets);
  }
  {
    // 土間床等の外周部分の基礎壁: the checklist's rows (外気に接する部分 3.5 / 1.7; その他の部分 1.2 (1〜3 地域)・0.5 (4〜7)、8 地域
    // なし: 告示第266号 1(2)ロ(イ) 木造軸組構法、国土交通省の告示本文 PDF p.6、2026-12-17 読んだ).
    const auto* r = checklistRow(checklist, "土間床等の外周部分の基礎壁（外気に接する部分）");
    const std::string need = region < 1 || region > 8 ? "地域未入力" : region <= 3 ? "R≧3.5" : region <= 7 ? "R≧1.7" : "基準なし";
    const std::string value = r ? (*r)[3] : std::string("未入力");
    const std::string verdict = r ? (*r)[4] : region < 1 || region > 8 ? "未入力" : "該当なし";
    row("外皮：断熱仕様", "基礎壁（外気に接する部分）", value, need, verdict, insulationSheets);
    const auto* o = checklistRow(checklist, "土間床等の外周部分の基礎壁（その他の部分）");
    const std::string otherNeed = region < 1 || region > 8 ? "地域未入力" : region <= 3 ? "R≧1.2" : region <= 7 ? "R≧0.5" : "基準なし";
    if (o) {
      row("外皮：断熱仕様", "基礎壁（その他の部分）", (*o)[3], otherNeed, (*o)[4], insulationSheets);
    } else if (stemsNotGiven > 0 && stemsOpen == 0) {  // lane energyfix: either part's value is met
      row("外皮：断熱仕様", "基礎壁（その他の部分）",
          "どちらの部分の基準でも満たす（外気に接するかの入力が無い基礎壁 " + std::to_string(stemsNotGiven) + "。値は上の行）",
          otherNeed, "適", insulationSheets);
    } else if (stemsNotGiven > 0) {
      t.rows.push_back({"外皮：断熱仕様", "基礎壁（その他の部分）",
                        "未入力（外気に接するかの入力が無い基礎壁 " + std::to_string(stemsNotGiven) + "）", otherNeed,
                        "要確認", insulationSheets});
      all.push_back("要確認");
    } else if (!r && region >= 1 && region <= 7 && !earthFloorsIn(document).empty()) {
      // (no row of the checklist at all: nothing known of the stems round the model's 土間床等)
      row("外皮：断熱仕様", "基礎壁（その他の部分）", "未入力（土間の周りの基礎の立上りの断熱）", otherNeed, "未入力", insulationSheets);
    } else if (r && (*r)[3].rfind("未入力（土間", 0) == 0) {
      // Lane reviewfix1 (review10 §2 の 6): 土間床等 in the model and no stem's insulation: this part too is not given yet, not
      // 「該当部位なし」 (the part toward the underfloor is その他の部分).
      row("外皮：断熱仕様", "基礎壁（その他の部分）", "未入力（土間の周りの基礎の立上りの断熱。上の行と同じ）", otherNeed, "未入力", insulationSheets);
    } else {
      row("外皮：断熱仕様", "基礎壁（その他の部分）", "該当部位なし", otherNeed, "該当なし", insulationSheets);
    }
  }

  // --- 外皮基準：窓・ドア（告示第266号 1(3)） ---
  const std::string openingSheets = "開口部仕様表・建具表";
  for (const char* part : {"窓", "ドア"}) {
    double worst = -1, need = -1;
    std::string worstMark;
    bool missing = false, any = false;
    bool shortU = false, openU = false;  // lane lawsafe1 E13: from the table's verdict, not from two decimals; E8
    std::vector<std::string> shading;  // 日射遮蔽の照合 (窓, 5〜8 地域)
    for (const auto& r : openings.rows) {
      // Lane lawsafe1 E7, E3: an opening with no fitting and a 天窓 stand with the windows.
      if (r.size() < 8 || (r[0] != part && !(std::string(part) == "窓" && (r[0] == "開口（建具なし）" || r[0] == "天窓")))) continue;
      any = true;
      const double u = after(r[3], "U=");
      if (u < 0) missing = true;
      shortU = shortU || has(r[7], "U 不足");
      openU = openU || has(r[7], "要確認（性能");
      if (u > worst) {
        worst = u;
        worstMark = r[1];
      }
      if (const double n = after(r[6], "U≦"); n > 0) need = n;
      if (std::string(part) == "窓" && has(r[6], "η≦")) {
        // The verdict after the U part: 「U 満たす・η 満たす」 → 「η 満たす」.
        const std::size_t dot = r[7].find("・");
        shading.push_back(dot == std::string::npos ? r[7] : r[7].substr(dot + std::string("・").size()));
      }
    }
    const std::string item = std::string(part) + "：熱貫流率 U が最大の" + part;
    // 告示第266号 1(3)イ: 熱貫流率 U≦2.3 (1〜3 地域)・3.5 (4)・4.7 (5〜7)、8 地域なし (the opening table's own values, docs/230).
    if (need <= 0 && region >= 1 && region <= 7) need = region <= 3 ? 2.3 : region == 4 ? 3.5 : 4.7;
    const std::string needText = region < 1 || region > 8 ? "地域未入力" : need > 0 ? "U≦" + fixed(need, 1) : "基準なし";
    if (!any) {
      // The opening table has rows only once a U is given: no row is no U given, not no opening.
      row("外皮：" + std::string(part), item, "未入力（熱貫流率の入力なし）", needText, region == 8 ? "該当なし" : "未入力", openingSheets);
    } else {
      const std::string value = missing ? "未入力（熱貫流率の無い" + std::string(part) + "がある）"
                                        : "U=" + fixed(worst, 2) + (worstMark.empty() ? "" : "（符号 " + worstMark + "）") +
                                              (shortU && worst <= need + 1e-9 ? "　四捨五入の前は基準超え" : "");
      const std::string verdict = region < 1 || region > 8 ? "未入力" : need <= 0 ? "該当なし" : missing ? "未入力"
                                  : shortU || worst > need + 1e-9 ? "不適" : openU ? "要確認" : "適";
      row("外皮：" + std::string(part), item, value, needText, verdict, openingSheets);
    }
    // 告示第266号 1(3)ロ 日射遮蔽 (5〜8 地域): η≦0.59 (5〜7)・0.53 (8)、ガラス η≦0.73・0.66、付属部材、ひさし・軒等 (docs/396).
    if (std::string(part) == "窓" && region >= 5 && region <= 8)
      row("外皮：窓", "窓：日射遮蔽対策", shading.empty() ? "未入力" : joined(shading),
          region == 8 ? "η≦0.53・ガラスη≦0.66・付属部材・ひさし等" : "η≦0.59・ガラスη≦0.73・付属部材・ひさし等",
          shading.empty() ? "未入力" : verdictOf(shading), "開口部仕様表・断面図");
  }

  // --- 一次エネルギー消費量基準：設備仕様（告示第266号 2） ---
  const auto items = Modeler::equipmentOf(document);
  const auto listed = [&](const char* kind) {
    std::vector<std::string> w;
    for (const auto& e : items)
      if (e.kind == kind) w.push_back(e.name + (e.model.empty() ? "" : "　型番 " + e.model) + (e.value.empty() ? "" : "　" + e.value));
    return w;
  };
  const auto verdictFor = [&](const char* part) {
    const auto* r = checklistRow(checklist, part);
    return r ? (*r)[4] : std::string("未入力");
  };
  // The base: the notice's item (its machines and figures are on the checklist and under the 機器表).
  const auto needFor = [&](const char* item) {
    return region < 1 || region > 8 ? std::string("地域未入力") : std::string("告示第266号 2") + item + " の機器";
  };
  // Lane permitread2 (例題J・K): the air conditioners and the lights are drawn on the 電灯・コンセント図 alone (on no permit sheet),
  // their places written in the 機器表: the plans were named here and had none of them.
  const std::string equipmentSheets = "機器表・各階平面図", listedSheets = "機器表（位置の欄）";
  const auto heating = listed("heating_cooling");
  // 暖房と冷房: the model has one kind (暖冷房設備); the same machines on both rows, as the 仕様表 has two.
  // 告示第266号 2 (本文 PDF p.14〜16, 2026-12-17): (1) 暖房 (8 地域を除く), (2) 冷房, (3) 全般換気, (4) 照明, (5) 給湯.
  row("設備", "暖房設備", heating.empty() ? "未入力" : joined(heating), region == 8 ? std::string("基準なし") : needFor("(1)"),
      region == 8 ? std::string("該当なし") : verdictFor("暖冷房設備"), listedSheets);
  row("設備", "冷房設備", heating.empty() ? "未入力" : joined(heating), needFor("(2)"), verdictFor("暖冷房設備"), listedSheets);
  for (const auto& [kind, part, label, item] : {std::tuple{"ventilation", "換気設備", "換気設備", "(3)"},
                                                std::tuple{"lighting", "照明設備", "照明設備（非居室）", "(4)"},
                                                std::tuple{"hot_water", "給湯設備", "給湯設備", "(5)"}}) {
    const auto given = listed(kind);
    row("設備", label, given.empty() ? "未入力" : joined(given), needFor(item), verdictFor(part),
        std::string(kind) == "lighting" ? listedSheets : equipmentSheets);
  }

  // --- 判定 ---
  bool fails = false, missing = false, open = false;
  for (const std::string& v : all) {
    fails = fails || v == "不適";
    missing = missing || has(v, "未入力");
    open = open || v == "要確認";
  }
  t.rows.push_back({"判定", "すべて「適」又は「該当なし」で省エネ基準に適合", "", "",
                    fails ? "不適あり" : missing ? "未入力あり" : open ? "要確認あり" : "適（参考）", ""});

  t.notes = {"建築基準法施行規則 第1条の3 第1項 表二（八十五の二）の設計内容説明書：建築物が建築物省エネ法施行規則 第2条第1項第1号イの"
             "基準に適合することの説明。法令に様式は無いので、国土交通省の「仕様基準に基づく仕様表作成ツール【木造戸建て住宅用】」"
             "（Ver.1.7）の「C 仕様表（仕様基準）」の欄の並び（基本情報・断熱仕様・窓・ドア・設備仕様）に合わせた。",
             "値は断熱仕様表・開口部仕様表・機器表と同じ入力から。入力の無い欄は「未入力」（推し量って埋めていない）。"
             "複数の仕様がある部位は全部を書き、適否は一番悪い物で付けた（ツールは性能の低い方を書く）。",
             "記入日は図面の日付（表題欄）と同じ。設計者の記名は計画概要の設計者の欄から。設備機器の効率・窓の U・η はカタログ等の根拠資料を添える。",
             "床・基礎壁の「外気に接する部分」「その他の部分」は、入力で選んだ物（選んでいない床はその他、基礎壁は外気に接する部分として"
             "比べ、要確認）。外気に接する床のうち床面積の合計の 5％以下の部分はその他の部分とみなせる（告示第266号 1(2)ロ(イ) 備考）。",
             "参考の照合で、適合の判定（審査）ではありません。申請先と申請時点の告示で確かめます。"};
  return t;
}

}  // namespace sbr::doc
