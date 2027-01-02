#include "sbr/doc/AttachmentExemption.h"

#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/PileSheets.h"  // docs/lanes/pile2.md
#include "sbr/doc/Zoning.h"  // lane twozones1

#include <algorithm>
#include <cmath>
#include <cstdio>

// Lane smallfix7 (docs/lanes/smallfix7.md). The articles as read on e-Gov 法令検索 (2026-12-08):
//   建築基準法 325AC0000000201_20261124_508AC0000000023 第6条第1項・第6条の4第1項
//   建築基準法施行令 325CO0000000338_20261124_508CO0000000355 第10条
//   建築基準法施行規則 325M50004000040_20261101_508M60000800085 第1条の3 第1項 表一・表二、第5項 第2号 表二
//   建築物省エネ法 427AC0000000053_20260731_508AC0000000075 第10条第2項・第11条第1項 (2026-12-24, lane lawaudit1)
// 第5項 第2号 表二: 令第10条第3号（一戸建ての住宅）・第4号（それ以外）の建築物は、（ろ）第1項 表一の図書のうち付近見取図・
// 配置図・各階平面図以外の図書、及び第1項 表二・表五・第4項 表一の図書のうち令第10条第3号（第4号）イ〜ハの規定に係る図書を
// 添えることを要せず、（は）各階平面図に（に）の事項を明示することを要しない。
// 令第10条第3号イ：法第20条（第1項第4号イ）・第21条〜第25条・第27条・第28条・第29条・第31条第1項・第32条・第33条・第35条〜
//   第35条の3・第37条。ロ：令第2章（第1節の3・第32条・第35条を除く）・第3章（第8節を除く）・第4章〜第5章の2・第5章の4（第2節
//   を除く）・第144条の3。ハ：法第39条〜第41条の条例のうち特定行政庁が規則で定める規定。
// 令第10条第4号イ：法第20条（第1項第4号イ）・第21条・第28条第1項及び第2項・第29条・第30条・第31条第1項・第32条・第33条・
//   第37条。ロ：令第2章（第20条の3・第1節の3・第32条・第35条を除く）・第3章（第8節を除く）・第119条・第5章の4（第129条の2の4
//   第1項第6号・第7号、第2節を除く）・第144条の3。ハ：同上。

namespace sbr::doc {
namespace {

constexpr const char* kCitation =
    "建築基準法 第6条第1項第3号・第6条の4第1項第3号、令第10条第3号・第4号、施行規則 第1条の3 第5項第2号 表二"
    "（e-Gov 法令検索、2026-12-08 取得。法 325AC0000000201_20261124_508AC0000000023、令 "
    "325CO0000000338_20261124_508CO0000000355、規則 325M50004000040_20261101_508M60000800085）";

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// One 図書の種類: its state under 令第10条第3号 and 第4号, with the basis of each.
struct Entry {
  const char* kind;
  const char* state3;
  const char* basis3;
  const char* state4;
  const char* basis4;
};

constexpr const char* kNot = "添付不要";
constexpr const char* kPart = "一部添付不要";
constexpr const char* kNeed = "添付が要る";
constexpr const char* kEnergy = "省エネ基準の図書（建築物省エネ法）";
constexpr const char* kRelated = "建築基準関係規定の図書";

const std::vector<Entry>& entries() {
  static const char* kKept = "第5項第2号 表二（ろ）が残す図書（付近見取図・配置図・各階平面図）";
  static const char* kTable1Ha = "第1項 表一（は）の図書。表二（一）の法第20条・令第3章（第8節を除く）も令第10条の規定";
  static const char* kStructure = "第1項 表二（一）：法第20条（第1項第4号イ）・令第3章（第8節を除く）は令第10条の規定";
  static const std::vector<Entry> list = {
      {"附近見取図", kNeed, kKept, kNeed, kKept},
      {"配置図", kNeed, kKept, kNeed, kKept},
      {"各階平面図", kNeed, "添付は要る。明示を要しない事項は表二（に）（筋かいの位置・種類、通し柱の位置、延焼のおそれのある部分の外壁の構造）",
       kNeed, "添付は要る。明示を要しない事項は表二（に）（筋かいの位置・種類、通し柱の位置）"},
      {"床面積求積図", kPart,
       "第1項 表一（い）の図書としては添付不要。法第52条（容積率）の図書（第1項 表二（二十三））としては要る（法第52条は令第10条の規定に無い）",
       kPart,
       "第1項 表一（い）の図書としては添付不要。法第52条（容積率）の図書（第1項 表二（二十三））としては要る（法第52条は令第10条の規定に無い）"},
      {"2面以上の立面図", kPart,
       "第1項 表一（ろ）・表二（一）（九）の図書としては添付不要。法第56条（高さ）など令第10条に無い規定の図書（第1項 表二（二十八）など）としては要る",
       kPart,
       "第1項 表一（ろ）・表二（一）（九）の図書としては添付不要。法第56条（高さ）など令第10条に無い規定の図書（第1項 表二（二十八）など）としては要る"},
      {"2面以上の断面図", kPart,
       "第1項 表一（ろ）・表二（一）（九）の図書としては添付不要。法第55条・第56条（高さ）など令第10条に無い規定の図書（第1項 表二（二十七）（二十八）など）としては要る",
       kPart,
       "第1項 表一（ろ）・表二（一）（九）の図書としては添付不要。法第55条・第56条（高さ）など令第10条に無い規定の図書（第1項 表二（二十七）（二十八）など）としては要る"},
      {"地盤面算出表", kNot, "第1項 表一（ろ）の地盤面算定表", kNot, "第1項 表一（ろ）の地盤面算定表"},
      {"基礎伏図", kNot, kTable1Ha, kNot, kTable1Ha},
      {"各階床伏図", kNot, kTable1Ha, kNot, kTable1Ha},
      {"小屋伏図", kNot, kTable1Ha, kNot, kTable1Ha},
      {"構造詳細図", kNot, kTable1Ha, kNot, kTable1Ha},
      {"法第20条（構造規定）構造図・構造計算書等", kNot, kStructure, kNot, kStructure},
      {"構造計算書（壁量計算等を含む）", kNot, kStructure, kNot, kStructure},
      {"仕様表", kNot, kStructure, kNot, kStructure},
      {"2面以上の軸組図", kNot, kStructure, kNot, kStructure},
      {"使用構造材料一覧表", kNot, kStructure, kNot, kStructure},
      {"基礎・地盤説明書", kNot, kStructure, kNot, kStructure},
      {"施工方法等計画書", kNot, kStructure, kNot, kStructure},
      {"開口部の採光に有効な部分の面積を算定した際の計算書", kNot, "第1項 表二（九）：法第28条第1項は令第10条第3号イの規定", kNot,
       "第1項 表二（九）：法第28条第1項は令第10条第4号イの規定"},
      {"有効換気量又は有効換気換算量を算定した際の計算書", kNeed,
       "第1項 表二（十）：法第28条の2（石綿その他の物質の飛散又は発散に対する衛生上の措置）は令第10条の規定に無い", kNeed,
       "第1項 表二（十）：法第28条の2（石綿その他の物質の飛散又は発散に対する衛生上の措置）は令第10条の規定に無い"},
      {"換気設備関係図書", kPart, "法第28条（居室・火を使う室の換気）の図書は添付不要。法第28条の2 の図書は要る", kPart,
       "法第28条第2項（居室の換気）の図書は添付不要。法第28条第3項（火を使う室の換気）・第28条の2 の図書は要る"},
      {"使用建築材料表", kPart,
       "第1項 表二（四）法第23条・（十七）法第37条の図書としては添付不要。表二（十）法第28条の2 の図書としては要る", kPart,
       "第1項 表二（十七）法第37条の図書としては添付不要。表二（四）法第23条・（十）法第28条の2 の図書としては要る"},
      {"室内仕上げ表", kNot, "内装の制限（法第35条の2・令第5章の2）は令第10条第3号の規定。シックハウス（法第28条の2）の材料は使用建築材料表",
       kNeed, "内装の制限（法第35条の2・令第5章の2）は令第10条第4号の規定に無い"},
      {"耐火構造等の構造詳細図", kNot,
       "第1項 表二（二）〜（八）：法第21条〜第25条・第27条は令第10条第3号イの規定（第3号の一戸建ての住宅は防火・準防火地域の外）", kPart,
       "法第21条の図書としては添付不要。法第22条〜第25条・第27条、防火・準防火地域（法第61条など）の図書としては要る"},
      {"容積率に関する図書（敷地面積求積図など）", kNeed, "法第52条は令第10条の規定に無い", kNeed, "法第52条は令第10条の規定に無い"},
      {"建ぺい率に関する図書（建築面積求積図など）", kNeed, "法第53条は令第10条の規定に無い", kNeed, "法第53条は令第10条の規定に無い"},
      {"天空率に関する図書", kNeed, "法第56条は令第10条の規定に無い", kNeed, "法第56条は令第10条の規定に無い"},
      {"日影に関する図書", kNeed, "法第56条の2は令第10条の規定に無い", kNeed, "法第56条の2は令第10条の規定に無い"},
      // Lane lawaudit1: 建築物省エネ法 第10条第2項 ただし書 (no 建築基準関係規定 for these buildings) and 規則 第1条の3 第1項
      // 表二（八十五の二） (「法第六条の四第一項第三号に掲げる建築物を除く」): the energy documents are not attached.
      {kEnergy, kNot, "建築物省エネ法 第10条第2項 ただし書・第1項 表二（八十五の二）：法第6条の4第1項第3号の建築物は除かれている。省エネ基準に適合させる義務は残る", kNot,
       "建築物省エネ法 第10条第2項 ただし書・第1項 表二（八十五の二）：法第6条の4第1項第3号の建築物は除かれている。省エネ基準に適合させる義務は残る"},
      {kRelated, kPart, "省エネの図書は添付不要（上の行）。ほかの建築基準関係規定（都市計画法・水道法・下水道法など）は法第6条の4 の読み替えの外で、図書は要る", kPart,
       "省エネの図書は添付不要（上の行）。ほかの建築基準関係規定（都市計画法・水道法・下水道法など）は法第6条の4 の読み替えの外で、図書は要る"},
  };
  return list;
}

std::string squareMetres(double m2) {
  char text[32];
  std::snprintf(text, sizeof text, "%.2f㎡", m2);
  return text;
}

BuildingClassReading readClass(const Document& document, const std::map<std::string, std::string>& outline) {
  BuildingClassReading c;
  const auto value = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : it->second;
  };
  c.input = value("building_class");
  const AreaTable area = areaTable(document);
  int storeys = 0;
  for (const AreaRow& f : area.rows)
    if (f.legalKnown && f.legalFloor > 0) ++storeys;
  std::string storeysFrom = "モデルの床のある階";
  // The confirmed storeys of the outline (form_building_above / below) when given.
  const std::string above = value("form_building_above"), below = value("form_building_below");
  if (!above.empty()) {
    try {
      storeys = std::stoi(above) + (below.empty() ? 0 : std::stoi(below));
      storeysFrom = "計画概要の地上・地下階数";
    } catch (...) {
    }
  }
  c.storeys = storeys;
  c.floorKnown = applicationFloorAreaKnown(area);
  c.floorM2 = area.legalTotal / 1e6;
  if (storeys == 0) {
    c.modelBasis = "モデルに床のある階が無い（階数・延べ面積を読めない）";
    return c;
  }
  c.modelBasis = "階数 " + std::to_string(storeys) + "（" + storeysFrom + "）・延べ " +
                 (c.floorKnown ? squareMetres(c.floorM2) + "（モデルの床面積）" : std::string("読めない（壁で閉じない階がある）"));
  if (storeys >= 2 || (c.floorKnown && c.floorM2 > 200.0 + 1e-9))
    c.model = "2";
  else if (c.floorKnown)
    c.model = "3";
  return c;
}

const char* className(const std::string& code) {
  return code == "1" ? "第1号" : code == "2" ? "第2号" : code == "3" ? "第3号" : "未入力";
}

}  // namespace

AttachmentExemption attachmentExemption(const Document& document, const DrawingSet* set) {
  AttachmentExemption out;
  out.citation = kCitation;
  const auto outline = projectOutline(document);
  const auto value = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : it->second;
  };
  out.buildingClass = readClass(document, outline);
  const BuildingClassReading& c = out.buildingClass;
  out.architect = value("architect_designed");
  out.effectiveClass = c.input.empty() ? c.model : c.input;
  const std::string modelText =
      c.model.empty() ? c.modelBasis
                      : c.modelBasis + " → " + (c.model == "3" ? "第3号の規模（平屋かつ延べ 200㎡以下）"
                                                               : "第2号の規模（2 階以上又は延べ 200㎡超。特殊建築物なら第1号の場合も）");
  if (c.input.empty()) {
    out.reasons.push_back("建物の区分（法第6条第1項）が未入力。モデルの値：" + modelText);
  } else if (!c.model.empty() && c.model != c.input && !(c.input == "1" && c.model == "2")) {
    out.reasons.push_back(std::string("建物の区分は") + className(c.input) + "と入力、モデルの値は" + modelText);
  }
  if (out.effectiveClass != "3") {
    out.state = out.effectiveClass.empty() ? "要確認" : "適用しない";
    out.summary = out.effectiveClass.empty()
                      ? "建物の区分が分からない（計画概要の「建物の区分」を入れる）。第3号で建築士の設計なら添付を要しない図書がある"
                      : std::string("建物の区分は") + className(out.effectiveClass) + (c.input.empty() ? "（モデルの値）" : "") +
                            "。添付を要しない図書の特例（法第6条の4第1項第3号）は第3号の建築物だけ";
    return out;
  }

  // 令第10条第3号 (一戸建ての住宅 outside 防火・準防火地域) or 第4号 (the others).
  const std::string use = value("main_use"), zone = strictFireZone(document);
  const bool fireZone = zone == "fire" || zone == "quasi_fire";
  if (use.empty() || zone.empty()) {
    out.rule = "令第10条第4号";
    out.reasons.push_back("主要用途・防火地域が未入力なので、狭い方（令第10条第4号）で示す");
  } else if (contains(use, "一戸建") && !fireZone) {
    out.rule = "令第10条第3号";
    out.reasons.push_back("住宅以外の用途の部分が延べ面積の 1/2 以上か 50㎡ を超える時は令第10条第4号（兼用住宅は確かめる）");
  } else {
    out.rule = "令第10条第4号";
  }
  const bool third = out.rule == "令第10条第3号";
  out.notShown = third ? std::vector<std::string>{"筋かいの位置及び種類", "通し柱の位置", "延焼のおそれのある部分の外壁の構造"}
                       : std::vector<std::string>{"筋かいの位置及び種類", "通し柱の位置"};
  if (value("city_planning") == "outside")
    out.reasons.push_back("都市計画区域・準都市計画区域の外：知事が指定する区域でなければ第3号に当たらない（確認申請の要否を確かめる）");

  for (const Entry& e : entries()) {
    ExemptDocument d{e.kind, third ? e.state3 : e.state4, third ? e.basis3 : e.basis4, {}};
    // The set's sheets of the 関係規定 are the energy ones: they stand on the energy row (lane lawaudit1).
    if (set && d.kind != kRelated) d.sheets = sheetsStandingFor(*set, d.kind);
    out.documents.push_back(std::move(d));
  }
  // Lane pile2: a house with piles: its 杭位置図 shows the piles of 令第38条 (令第3章, 第8節でない), which are 令第10条 ロ's
  // provisions, as the 基礎伏図 (表一（は）) does: not to attach. Only when there are piles (no row for a house without).
  if (hasPiles(document)) {
    ExemptDocument d{"杭位置図", kNot,
                     "規則に名前の無い図書（杭の位置）。示す事項は令第38条（令第3章、第8節を除く）で令第10条の規定。"
                     "基礎伏図（第1項 表一（は））と同じ扱い。令第38条に合わせる義務は残る",
                     {}};
    if (set) d.sheets = sheetsStandingFor(*set, d.kind);
    out.documents.push_back(std::move(d));
  }

  const bool mismatch = !c.input.empty() && !c.model.empty() && c.model != c.input;
  if (out.architect == "no") {
    out.state = "適用しない";
    out.summary = "建築士の設計でない：添付を要しない図書の特例（法第6条の4第1項第3号）は無い。下の表は建築士の設計の時の扱い";
  } else if (out.architect.empty()) {
    out.state = "要確認";
    out.reasons.insert(out.reasons.begin(), "建築士の設計かどうか（計画概要の「建築士の設計」）が未入力");
    out.summary = "第3号の建築物：建築士の設計なら、下の表の図書は添付を要しない（" + out.rule + "）";
  } else if (mismatch || value("city_planning") == "outside") {
    out.state = "要確認";
    out.summary = "第3号・建築士の設計として示す。先に確かめる事がある";
  } else if (c.input.empty()) {
    out.state = "候補";
    out.summary = "モデルの値では第3号・建築士の設計：下の表の図書は添付を要しない（" + out.rule + "。区分を入れると確定）";
  } else {
    out.state = "適用";
    out.summary = "第3号・建築士の設計：下の表の図書は添付を要しない（" + out.rule + "）。審査されないだけで、法の規定には合わせる";
  }
  return out;
}

const ExemptDocument* exemptDocument(const AttachmentExemption& exemption, const std::string& kind) {
  for (const ExemptDocument& d : exemption.documents)
    if (d.kind == kind) return &d;
  return nullptr;
}

std::string attachmentExemptionListNote(const Document& document, const std::vector<std::string>& numbers,
                                        const std::vector<std::string>& names) {
  const AttachmentExemption e = attachmentExemption(document);
  if (e.state != "適用") return {};
  // The sheets that stand only for documents not to attach.
  std::string sheets;
  DrawingSet named;
  named.numbers = numbers;
  named.names = names;
  for (std::size_t i = 0; i < names.size() && i < numbers.size(); ++i) {
    bool any = false, all = true;
    for (const ExemptDocument& d : e.documents) {
      if (d.kind == kRelated) continue;  // its sheets are kEnergy's
      const auto standing = sheetsStandingFor(named, d.kind);
      if (std::find(standing.begin(), standing.end(), numbers[i] + " " + names[i]) == standing.end()) continue;
      any = true;
      if (d.state != std::string(kNot)) all = false;
    }
    if (any && all) sheets += (sheets.empty() ? "" : "・") + numbers[i];
  }
  return "新3号（法第6条第1項第3号）・建築士の設計：" + e.rule + "の規定に係る図書などは添付を要しない（施行規則 第1条の3 第5項第2号）。" +
         (sheets.empty() ? std::string() : "添付を要しない図面：" + sheets + "。");
}

draw::Table attachmentExemptionTable(const AttachmentExemption& exemption) {
  draw::Table t;
  t.title = "添付を要しない図書（新3号・建築士の設計）";
  t.headers = {"図書の種類", "扱い", "図面一式", "根拠"};
  for (const ExemptDocument& d : exemption.documents) {
    std::string sheets;
    for (const auto& s : d.sheets) sheets += (sheets.empty() ? "" : "・") + s;
    t.rows.push_back({d.kind, d.state, sheets, d.basis});
  }
  t.notes.push_back(exemption.summary);
  for (const auto& r : exemption.reasons) t.notes.push_back(r);
  if (!exemption.notShown.empty()) {
    std::string items;
    for (const auto& s : exemption.notShown) items += (items.empty() ? "" : "・") + s;
    t.notes.push_back("各階平面図に明示を要しない事項：" + items);
  }
  t.notes.push_back(exemption.citation);
  return t;
}

}  // namespace sbr::doc
