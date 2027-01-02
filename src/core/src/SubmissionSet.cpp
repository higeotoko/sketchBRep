#include "sbr/doc/SubmissionSet.h"
#include "sbr/doc/StructuralReport.h"  // lane report1
#include "sbr/doc/ConstructionSet.h"

#include "sbr/doc/AttachmentExemption.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/SheetNotes.h"

#include <algorithm>
#include <cstdio>
#include <map>

// Lane submitset (docs/lanes/submitset.md). Read on e-Gov 法令検索 on 2026-12-17:
//   建築基準法施行規則 325M50004000040_20261124_508M60000800088 第1条の3 第1項第1号イ(2)、表一（は）、表二（一）
//     イ(2): 特定木造建築物（木造の建築物で、構造計算によつて安全性を確かめたものを除く）は、表一（は）の図書のうち
//     基礎伏図、各階床伏図及び小屋伏図を除く。
//     表二（一）令第3章第2節・第3節：「特定木造建築物に限る」行は各階平面図・二面以上の立面図・二面以上の断面図・仕様表・
//     構造詳細図・使用構造材料一覧表 ほか。「特定木造建築物を除く」行に基礎伏図・各階床伏図・小屋伏図・二面以上の軸組図。
//   建築基準法施行令 325CO0000000338_20261124_508CO0000000355 第44条、第45条第3項・第4項、第46条第3項・第4項、第47条
//   建築士法 325AC1000000202_20260731_508AC1000000074 第24条の4第2項、
//   建築士法施行規則 325M50004000038_20250601_507M60000800060 第21条第4項第1号・第5項（15年間の保存）
// 国土交通省「確認申請・審査マニュアル」本編（https://www.mlit.go.jp/common/001845811.pdf、2026-12-17 取得）PDF p.32
// 「必要事項を仕様表に記載することで、基礎伏図、各階床伏図、小屋伏図及び軸組図の添付を省略する」、PDF p.35 仕様表
// チェックリスト 1-8（令第44条から第47条、[基礎伏図、各階床伏図、小屋伏図、2面以上の軸組図から転記]）。

namespace sbr::doc {
namespace {

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// The framing plans and the 軸組図 of the set (DrawingFloorFraming, the 軸組図 sheets): not the 屋根伏図 (the roof's shape,
// a drawing of the architecture), not the 杭位置図 (the piles' places, which the 基礎・地盤説明書 asks for).
bool framingSheetOf(const std::string& name) {
  static const char* const kinds[] = {"基礎伏図", "土台伏図", "床伏図", "小屋伏図", "下屋伏図", "軸組図"};
  return std::any_of(std::begin(kinds), std::end(kinds), [&](const char* k) { return contains(name, k); });
}

constexpr const char* kTimberBasis =
    "特定木造建築物：伏図・軸組図は添付しない（施行規則 第1条の3 第1項第1号イ(2)・表二（一））。必要な事項は仕様表に";

}  // namespace

const char* const kSubmissionCitation =
    "建築基準法施行規則 第1条の3 第1項第1号イ(2)・表二（一）（e-Gov 法令検索、2026-12-17 取得、"
    "325M50004000040_20261124_508M60000800088）、建築士法 第24条の4第2項・同法施行規則 第21条第4項・第5項（同、"
    "325AC1000000202_20260731_508AC1000000074、325M50004000038_20250601_507M60000800060）";

bool framingSheetName(const std::string& name) { return framingSheetOf(name); }

bool validDrawingSetPurpose(const std::string& purpose) { return purpose == "all" || purpose == "submit" || purpose == "keep" || purpose == kConstructionPurpose || structureBookPurpose(purpose); }

SpecificTimberReading specificTimberReading(const Document& document) {
  SpecificTimberReading r;
  const auto outline = projectOutline(document);
  const auto value = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : it->second;
  };
  const std::string method = value("structural_method"), structure = value("structure");
  if (method.empty()) {
    r.state = "未入力";
    r.reason = "構造の確かめ方（計画概要の「構造の確かめ方」：仕様規定か構造計算か）が未入力";
    return r;
  }
  if (method == "calculation") {
    r.state = "該当しない";
    r.reason = "構造計算で安全性を確かめた建築物（特定木造建築物でない）：伏図・軸組図も添付する（表二（一）「特定木造建築物を除く」）";
    return r;
  }
  // 仕様規定: 特定木造建築物 when it is timber.
  static const char* const others[] = {"鉄骨", "鉄筋コンクリート", "コンクリートブロック", "組積", "ＲＣ", "RC", "Ｓ造"};
  const bool otherStructure = std::any_of(std::begin(others), std::end(others), [&](const char* k) { return contains(structure, k); });
  bool timberFrame = false;
  if (structure.empty()) timberFrame = !structuralMaterialTable(document).rows.empty();
  if (contains(structure, "木造") && !otherStructure) {
    r.state = "該当";
    r.reason = "木造で構造計算をしない（仕様規定）：特定木造建築物（施行規則 第1条の3 第1項第1号イ(2)）";
  } else if (contains(structure, "木造")) {
    r.state = "要確認";
    r.reason = "構造が「" + structure + "」：木造でない部分の伏図・軸組図は要る。どの図を外すかは設計者が決める";
  } else if (structure.empty() && timberFrame) {
    r.state = "該当";
    r.reason = "構造は未入力、モデルは木造の架構だけ・仕様規定：特定木造建築物（施行規則 第1条の3 第1項第1号イ(2)）";
  } else if (structure.empty()) {
    r.state = "要確認";
    r.reason = "構造（計画概要）が未入力で、モデルに木造の架構が無い";
  } else {
    r.state = "該当しない";
    r.reason = "構造が「" + structure + "」：木造でないので特定木造建築物でない";
  }
  return r;
}

RoofSwayReading roofSwayReading(const Document& document) {
  RoofSwayReading r;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end()) continue;
    r.posts += kind->second == "roof_post";
    r.nuki += kind->second == "roof_nuki";
    r.braces += kind->second == "roof_sway_brace";
  }
  const std::string given = structuralSpecsOf(document).floorBracing;
  for (const char* word : {"振れ止", "振止", "小屋貫", "小屋筋かい", "桁行筋かい"}) r.given = r.given || contains(given, word);
  return r;
}

SubmissionRules::SubmissionRules(const Document& document) : timber_(specificTimberReading(document)) {
  const AttachmentExemption e = attachmentExemption(document);
  if (e.state == "適用")
    for (const ExemptDocument& d : e.documents)
      if (d.kind != "建築基準関係規定の図書") exemptDocs_.push_back({d.kind, d.state});  // its sheets are the energy row's (lane lawaudit1)
}

SheetUse SubmissionRules::use(const std::string& sheetName) const {
  if (timber_.applies() && framingSheetName(sheetName)) return {true, kTimberBasis};
  // Lane beams3: the 横架材の検討表 is a reference check (参考値: not a 構造計算書), kept with the drawings, not attached.
  // Lane sheetfix1 (A-6): the 人通口の照合表 (the guide's example, no law) likewise.
  if (sheetName.rfind("人通口の照合表", 0) == 0) return {true, "審査の手引きの例との照合（法令の規定ではありません）：確認申請には添付しない保存用の図書"};
  if (sheetName.rfind("横架材の検討表", 0) == 0) return {true, "参考の照合（構造計算書ではありません）：確認申請には添付しない保存用の図書"};
  // 新3号・建築士の設計: a sheet that stands only for documents not to attach (as attachmentExemptionListNote does).
  DrawingSet one;
  one.names = {sheetName};
  one.numbers = {""};
  bool any = false, all = true;
  for (const auto& [kind, state] : exemptDocs_) {
    if (sheetsStandingFor(one, kind).empty()) continue;
    any = true;
    if (state != "添付不要") all = false;
  }
  if (any && all) return {true, "新3号・建築士の設計：添付を要しない（施行規則 第1条の3 第5項第2号）"};
  return {};
}

std::vector<std::string> SubmissionRules::listNotes(const std::string& purpose, const std::vector<std::string>& leftOut,
                                                    const std::vector<std::string>& framingSheets) const {
  std::vector<std::string> notes;
  // Lane drawreview5: only the framing sheets that are in the application set are said to be in it (a 新3号 building's go
  // out by the exemption, whatever 「構造の確かめ方」 says).
  const auto framingWords = [&](const std::string& where) {
    std::string in, basis;
    for (const std::string& s : framingSheets)
      if (const SheetUse u = use(s); u.keepOnly) basis = u.basis;
      else in += (in.empty() ? "" : "・") + s;
    if (basis.empty()) return timber_.reason + "。伏図・軸組図も" + where + "に入れています。";
    const std::string why = timber_.state == "未入力" ? timber_.reason + "。" : std::string();
    if (in.empty()) return why + "伏図・軸組図は" + where + "に入れていません（" + basis + "）。";
    return why + "伏図・軸組図のうち" + where + "に入れているのは " + in + " です（ほかは、" + basis + "）。";
  };
  if (purpose == "all") {
    if (!leftOut.empty())
      notes.push_back("「区分」が保存のみの紙は、確認申請に添付しない図面です（図面一式の「出す範囲」で提出用を選ぶと外れます）。");
    return notes;
  }
  if (purpose == "submit") {
    std::string sheets;
    for (const std::string& s : leftOut) sheets += (sheets.empty() ? "" : "・") + s;
    if (!leftOut.empty())
      notes.push_back("提出用：確認申請に添付しない図面を外しました（" + std::to_string(leftOut.size()) + " 枚：" + sheets +
                      "）。外した図面は保存用の図面一式にあります。");
    // Lane drawreview5: not when the 仕様表 itself is left out (新3号): nothing stands for the plans then, the exemption does.
    if (timber_.applies() && !framingSheets.empty() && !use("仕様表").keepOnly)
      notes.push_back(timber_.reason + "。基礎伏図・各階床伏図・小屋伏図・軸組図に代えて、仕様表に部材（接合部を含む）の寸法・構造方法・"
                      "材料の種別と開口部の形状・寸法を書いています（表二（一））。");
    else if (!timber_.applies() && !framingSheets.empty())
      notes.push_back(framingWords("提出用"));
    notes.push_back(std::string("根拠：") + kSubmissionCitation + "。審査で求められる図書は確認検査機関・特定行政庁が決めます。");
    return notes;
  }
  // keep
  notes.push_back("保存用：作った図面の全部です。「区分」が保存のみの紙は確認申請に添付しない図面です。建築士事務所は、作った設計図書の"
                  "うち配置図・各階平面図・立面図・断面図・基礎伏図・各階床伏図・小屋伏図・構造詳細図と、令第46条第4項・第47条第1項に"
                  "適合することを確かめた図書（壁量・N値計算など）を、作った日から15年間保存します（建築士法 第24条の4第2項、同法施行規則 "
                  "第21条第4項・第5項）。");
  if (!framingSheets.empty() && !timber_.applies()) notes.push_back(framingWords("提出"));
  return notes;
}

std::string SubmissionRules::withKeptSheets(const std::string& text) const {
  // The sheets the rules may leave out, as the notes name them (a longer name before one it holds). Not the tables that stay
  // when their drawing goes (断熱仕様表・基礎の配筋表).
  static const char* const names[] = {"地盤面算出表", "仕上げ表", "壁量計算表", "見付面積算定図", "耐力壁仕様一覧", "存在壁量の算定",
                                      "柱頭柱脚金物算定表", "柱頭柱脚金物算定平面図", "使用金物一覧", "耐力壁の一覧", "耐力壁配置図", "四分割図",
                                      "使用構造材料一覧表", "基礎・地盤説明書", "構造詳細図", "接合金物の一覧", "仕様表", "基礎・土台伏図",
                                      "基礎伏図", "各階床伏図", "1階床伏図", "2階床伏図", "3階床伏図", "小屋伏図", "下屋伏図", "杭位置図", "軸組図"};
  std::vector<std::string> gone;
  for (const char* n : names)
    if (contains(text, n) && use(n).keepOnly) gone.push_back(n);
  if (gone.empty()) return text;
  const auto endsWith = [](const std::string& s, const std::string& tail) {
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
  };
  const auto nameAt = [&](std::size_t at) -> std::size_t {
    for (const std::string& n : gone)
      if (text.compare(at, n.size(), n) == 0) return n.size();
    return 0;
  };
  // A word of its own: not the end of a longer name (外部仕上げ表, 杭の仕様表, X1通り軸組図).
  const auto ownWord = [&](const std::string& before) {
    if (before.empty()) return true;
    std::size_t k = before.size() - 1;
    while (k > 0 && (static_cast<unsigned char>(before[k]) & 0xC0) == 0x80) --k;
    const std::string last = before.substr(k);
    const unsigned char lead = static_cast<unsigned char>(last[0]);
    if (lead >= 0xE4 && lead <= 0xE9) return false;                          // a kanji
    if (last.size() == 3 && last >= "ァ" && last <= "ー" && last != "・") return false;  // a katakana
    return last != "の" && last != "り";
  };
  const std::string kept = "保存用の", open = "「", dot = "・";
  std::string out;
  for (std::size_t i = 0; i < text.size();) {
    std::size_t n = nameAt(i);
    if (n == 0) {
      out += text[i++];
      continue;
    }
    // Said already; the regulation's own list of documents (「表二（基礎・地盤説明書）」); another set's drawing by its number
    // (「S-4 基礎伏図」).
    const bool quoted = endsWith(out, open);
    const std::string before = quoted ? out.substr(0, out.size() - open.size()) : out;
    const bool numbered = before.size() >= 2 && before.back() == ' ' && before[before.size() - 2] >= '0' && before[before.size() - 2] <= '9';
    if (!endsWith(before, kept) && !endsWith(before, "表一（") && !endsWith(before, "表二（") && !numbered && ownWord(before))
      out = before + kept + (quoted ? open : std::string());
    // Names in a row (「小屋伏図・軸組図」) are said so once.
    for (;;) {
      out += text.substr(i, n);
      i += n;
      if (text.compare(i, dot.size(), dot) != 0 || (n = nameAt(i + dot.size())) == 0) break;
      out += dot;
      i += dot.size();
    }
  }
  return out;
}

std::string withoutFramingSheets(const std::string& text) {
  // Whole sentences as the sheets write them (SectionDetails.cpp, FoundationGround.cpp, JointDetails.cpp, Schedules.cpp
  // jointHardwareTable, DrawingSlopedBeams.cpp), each said without the plan.
  static const std::pair<const char*, const char*> sentences[] = {
      {"寸法・配筋は基礎伏図と基礎の断面詳細図による", "寸法・配筋は基礎の断面詳細図と仕様表（基礎の構造方法・寸法）による"},
      {"寸法・配筋は基礎伏図", "寸法・配筋は仕様表"},  // lane readfix: 「…と構造詳細図（べた基礎の断面）による」
      {"断面記号 F1：外周の立上り（基礎伏図の F1 の所）。", "断面記号 F1：外周の立上り（建物の外周）。"},
      {"家の内側の立上り（基礎伏図の F2 の所）", "家の内側の立上り"},  // lane refbuild6
      {"家の内側の立上り（基礎伏図の F3 の所）", "家の内側の立上り"},  // lane plainframe1
      {"数と位置は、接合金物の一覧・基礎伏図・柱頭柱脚金物算定平面図と同じモデルによります。",
       "数と位置は、接合金物の一覧・柱頭柱脚金物算定平面図と同じモデルによります。"},
      {"位置は基礎伏図の印（凡例のアンカーボルト）", "位置はこの配置による（土台の継手の上木側・耐力壁の両端の柱の近く、間隔の上限の中）"},
      {"定尺を超える所。位置は伏図の継手の印", "横架材の定尺を超える所に設ける（方法は仕様表の継手・仕口の構造方法）"},
      // Lane drawreview5: the same rows as hardwareForWork (PrecutTables.cpp) writes them.
      {"位置は基礎伏図の○（凡例のアンカーボルト M12）", "位置はこの配置による（土台の継手の上木側・耐力壁の両端の柱の近く、間隔の上限の中）"},
      {"定尺を超える所。伏図に印は描いていない（位置は実施図の伏図の注）", "定尺を超える所に設ける（方法は仕様表の継手・仕口の構造方法）"},
      {"定尺を超える所。伏図に印は描いていない", "定尺を超える所に設ける（方法は仕様表の継手・仕口の構造方法）"},  // lane sheeteyes2
      {"基礎伏図の△の柱（", "柱脚に引き寄せ金物の要る1階の柱（"},
      {"符号は伏図の符号・拾い出しと同じ。", "符号は拾い出しの符号と同じ。"},
      {"小屋伏図・軸組図", "使用構造材料一覧表"},  // lane drawreview5: framingSpecificationRows' 振れ止め (its 小屋貫 are listed there)
  };
  std::string out = text;
  for (const auto& [from, to] : sentences)
    for (std::size_t at = out.find(from); at != std::string::npos; at = out.find(from, at + std::string(to).size()))
      out.replace(at, std::string(from).size(), to);
  return out;
}

std::string withoutLeftOutSheets(const std::string& cell, const SubmissionRules& rules) {
  const std::string dot = "・";
  std::vector<std::string> names;
  for (std::size_t at = 0; at <= cell.size();) {
    const std::size_t end = std::min(cell.find(dot, at), cell.size());
    names.push_back(cell.substr(at, end - at));
    at = end + dot.size();
  }
  // A name with 「・」 in it (基礎・土台伏図, 構造詳細図（筋かい・継手・梁端）) is tried joined, the longest first.
  std::string out;
  bool any = false;
  for (std::size_t i = 0; i < names.size();) {
    std::string name = names[i];
    std::size_t used = 1;
    bool leftOut = false;
    for (std::size_t n = std::min<std::size_t>(names.size() - i, 4); n >= 1 && !leftOut; --n) {
      std::string joined;
      for (std::size_t k = 0; k < n; ++k) joined += (k ? dot : std::string()) + names[i + k];
      // several sheets are not one name: 「使用構造材料一覧表・小屋伏図」 is two
      const auto aSheet = [](const std::string& s) {
        for (const std::string end : {"図", "表", "一覧", "説明書", "）"})
          if (s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0) return true;
        return false;
      };
      bool one = true;
      for (std::size_t k = 0; k + 1 < n; ++k) one = one && !aSheet(names[i + k]);
      if (one && rules.use(joined).keepOnly) leftOut = true, used = n;
    }
    if (leftOut) any = true;
    else out += (out.empty() ? "" : dot) + name;
    i += used;
  }
  return !any ? cell : out.empty() ? std::string("―") : out;
}

const char* const kDetailNotAttached = "構造詳細図（添付を要しない図書）";

std::string withoutLeftOutDetails(const std::string& text, const SubmissionRules& rules) {
  const std::string open = "構造詳細図（", close = "）", kept = kDetailNotAttached;
  std::string out = text;
  for (std::size_t at = out.find(open); at != std::string::npos; at = out.find(open, at + open.size())) {
    // (not 「電気設備の構造詳細図（…）」, a drawing of another name)
    if (at >= 3 && out.compare(at - 3, 3, "の") == 0) continue;
    const std::size_t end = out.find(close, at);
    if (end == std::string::npos) break;
    const std::string name = out.substr(at, end + close.size() - at);
    if (name != kept && rules.use(name).keepOnly) out.replace(at, name.size(), kept);
  }
  return out;
}

const char* lawNotJudgedAside() { return "法規の適合は未評価。"; }

namespace {
std::string withoutProgramPlaces(std::string text) {
  // Lane readfix (例題H の紙の見直し 3): where in the program a value is put in (「（室のプロパティの「建具」）」, 「（申請 › 構造・材料
  // の入力 …）」) is of the screen and the kept set: taken out with its brackets (no brackets within).
  for (std::size_t open = text.find("（"); open != std::string::npos;) {
    const std::string left = "（", right = "）";
    const std::size_t close = text.find(right, open), next = text.find(left, open + left.size());
    if (close == std::string::npos) break;
    if (next != std::string::npos && next < close) {
      open = next;
      continue;
    }
    const std::string inside = text.substr(open, close - open);
    // Lane housefix2: the menus' other mark (「（設備 ▸ 配管を引く）」), and 「（構造の仕様の「…」で入れる）」.
    if (contains(inside, "プロパティ") || contains(inside, " › ") || contains(inside, " ▸ ") ||
        (contains(inside, "構造の仕様") && contains(inside, "で入れる"))) {
      text.erase(open, close + right.size() - open);
      open = text.find(left, open);
    } else {
      open = next;
    }
  }
  return text;
}
std::string withoutAsides(const std::string& input, std::vector<std::string>* leftOut = nullptr);
}  // namespace

std::string asSubmittedCalculation(const std::string& input) {
  if (input.rfind("併用の壁の入れ方：", 0) == 0) return {};  // lane readfix: a hint of how to put the walls in
  return withoutProgramPlaces(withoutAsides(input));
}

std::string asSubmittedCalculation(const std::string& input, std::vector<std::string>& leftOut) {  // lane oneanswer1
  if (input.rfind("併用の壁の入れ方：", 0) == 0) return {};
  return withoutProgramPlaces(withoutAsides(input, &leftOut));
}

namespace {
std::string withoutAsides(const std::string& input, std::vector<std::string>* leftOut) {
  const auto told = [&](const std::string& words) {  // lane oneanswer1: once each
    if (leftOut && !words.empty() && std::find(leftOut->begin(), leftOut->end(), words) == leftOut->end()) leftOut->push_back(words);
  };
  // Lane sheets3 (製図レビュー3 S-6): the app's own asides inside a sentence, taken out where the sentence stays (the
  // 計画概要's 階数 and 建蔽率 rows), and the state 「参考値内」 said as what it is (範囲内: the value within the limit). The
  // stage rows on the screen keep their words; 「接道は未評価」 stays (docs/406 その 9).
  static const std::pair<const char*, const char*> asides[] = {
      {"（法の階数の数え方ではありません）", ""},
      {"（参考。緩和は見ていない）", ""},
      {"参考値内", "範囲内"},  // the state word, wherever it is written (the cover's legend says what it means)
  };
  std::string text = input;
  for (const auto& [from, to] : asides)
    for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + std::string(to).size())) {
      if (std::string(to).empty()) told(from);
      text.replace(at, std::string(from).size(), to);
    }
  static const char* const disclaimers[] = {"判定ではありません", "最新の基準を確認します", "意匠・概略の検討用", "概略検討用",
                                            "照査は行っていません", "判定・保証しません", "ツール ›", "適合の判断ではありません",
                                            // lane persona5 (区切りの点検 C-6): the drawings' (lawNotJudgedAside), the height tables'
                                            // 「法規適合は未評価」, the 省エネ tables' and the foundation's asides
                                            "法規の適合は未評価", "法規適合は未評価", "適合の判定（審査）ではありません",
                                            "安全を確かめたものではありません"};
  if (std::none_of(std::begin(disclaimers), std::end(disclaimers), [&](const char* d) { return contains(text, d); })) return text;
  // Sentence by sentence (。 and line feeds end one); the stamp 「概略検討用／断面・接合未照査」 is one sentence.
  std::string out, sentence;
  const auto flush = [&](const std::string& end) {
    const bool drop = std::any_of(std::begin(disclaimers), std::end(disclaimers), [&](const char* d) { return contains(sentence, d); });
    // (a menu of the app's is no check left out)
    if (drop && std::any_of(std::begin(disclaimers), std::end(disclaimers), [&](const char* d) { return std::string(d) != "ツール ›" && contains(sentence, d); }))
      told(sentence);
    if (!drop) out += sentence + end;
    else if (end == "\n" && !out.empty() && out.back() != '\n') out += end;
    sentence.clear();
  };
  const std::string stop = "。";
  for (std::size_t i = 0; i < text.size();) {
    if (text.compare(i, stop.size(), stop) == 0) {
      flush(stop);
      i += stop.size();
    } else if (text[i] == '\n') {
      flush("\n");
      ++i;
    } else {
      sentence += text[i++];
    }
  }
  if (!sentence.empty()) flush("");
  while (!out.empty() && (out.back() == '\n' || out.back() == ' ')) out.pop_back();
  while (!out.empty() && (out.front() == '\n' || out.front() == ' ')) out.erase(out.begin());
  return out;
}
}  // namespace

bool pointsAtFramingSheet(const std::string& text) {
  static const char* const words[] = {"基礎伏図", "土台伏図", "床伏図", "小屋伏図", "下屋伏図", "軸組図", "伏図の"};
  return std::any_of(std::begin(words), std::end(words), [&](const char* w) { return contains(text, w); });
}

namespace {
// The rows of the paper (baselines within 0.6 mm) with a mark: 1 未入力, 2 要確認, 4 規定外.
// Lane drawreview5: whether a sentence (words with 「。」) sets the word at `at` as the state of what it speaks of
// (「接合方法は 未入力（…）。」「電源周波数：未入力」「要確認：開口の上に…」) or only says what the word means (「入力が無い階は未入力。」
// 「一部だけ覆う時は要確認、…」「未入力：値をまだ入れていない。」): by what stands right before and after it.
bool setInSentence(const std::string& text, std::size_t at, const std::string& word) {
  const std::string before = text.substr(0, at), after = text.substr(at + word.size());
  const auto starts = [&](const char* w) { return after.rfind(w, 0) == 0; };
  const auto ends = [&](const std::string& w) { return before.size() >= w.size() && before.compare(before.size() - w.size(), w.size(), w) == 0; };
  const bool head = before.empty() || ends("。") || ends("（") || ends("　") || ends("\n");
  if (starts("：")) return head && !starts("：値をまだ入れていない");  // the legend of the tables (DraftTables.cpp)
  if (!(after.empty() || starts("。") || starts("（") || starts("）") || starts("　") || starts(" ") || starts("\n") || starts("です"))) return false;
  if (contains(after.substr(0, after.find("）")), "上の行に含む")) return false;  // counted on the row above it
  if (head || ends("：") || ends(" ")) return true;
  if (!ends("は") && !ends("が") && !ends("も")) return false;
  // Its subject: a case (「…が無い階」「空欄」「…の時」「…の物」) is a rule of how the sheet is written, not one thing left.
  std::size_t from = 0;
  for (const std::string stop : {"。", "、", "：", "（", "）", "　"})
    if (const std::size_t k = before.rfind(stop); k != std::string::npos) from = std::max(from, k + stop.size());
  const std::string subject = before.substr(from);
  for (const char* general : {"無い", "ない", "空欄", "の時", "場合", "の物"})
    if (contains(subject, general)) return false;
  return true;
}

// The rows of the paper with a mark: the baseline, what it holds (1: 未入力, 2: 要確認, 4: 規定外).
// `said` (lane twozones1): the words that name a thing left, on the sheets before this one: a row that says only them again is not
// one more thing (the same missing map on the 付近見取図 and on the 建築計画概要書's page). The bare 「未入力」 of a cell names nothing.
std::vector<std::pair<double, int>> markedRows(const draw::Sheet& sheet, std::set<std::string>* said = nullptr) {
  // Lane bugfix2 (コードレビュー 1): the marks of what is still to decide, not every word 「未入力」「要確認」 on the paper. A
  // sentence (with 「。」) that only says what the words mean (「入力の無い欄は「未入力」」「…比べ、要確認）。」: setInSentence), and
  // a word in 「」 (named, not set) do not count. A row of a table counts once (its 内容 「未入力（…）」 and its 状態 「未入力」 are one thing
  // left): the marks on one line of the paper (baselines within 0.6 mm) are one row.
  const auto marked = [](const std::string& text, const std::string& word) {
    const bool sentence = text.find("。") != std::string::npos;
    const std::string example = "のため標準の例";  // lane jointdraw1: the anchor bolts' value, once open in the hardware list's note
    const std::string legend = "：値をまだ入れていない";  // the tables' own 「未入力：値をまだ入れていない」 is what the word means
    for (std::size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + word.size())) {
      const std::string before = text.substr(0, at);
      std::size_t open = 0, close = 0;
      for (std::size_t k = before.find("「"); k != std::string::npos; k = before.find("「", k + 1)) ++open;
      for (std::size_t k = before.find("」"); k != std::string::npos; k = before.find("」", k + 1)) ++close;
      if (open <= close && text.compare(at + word.size(), legend.size(), legend) != 0 && text.compare(at + word.size(), example.size(), example) != 0 && (!sentence || setInSentence(text, at, word))) return true;  // not inside 「…」
    }
    return false;
  };
  const double s = sheet.scale > 0 ? sheet.scale : 1.0;
  std::vector<std::pair<double, int>> rows;
  // Lane drawreview5: a drawing's note broken into lines (「注2　…」, the others set in under it: numberedNotes) read as one.
  std::vector<draw::Item> words;
  bool note = false;
  for (draw::Item& i : draw::wholeWords(sheet)) {  // lane readfix: a cell of several lines is one thing left
    const std::string mark = "注", indent = "　 ";
    if (note && i.text.rfind(indent, 0) == 0) {
      const std::size_t pad = i.text.find("　", indent.size());  // 「注2　」 as wide: a space, one for each figure, a space
      words.back().text += pad == std::string::npos ? i.text : i.text.substr(pad + std::string("　").size());
      continue;
    }
    note = i.text.size() > mark.size() && i.text.rfind(mark, 0) == 0 && i.text[mark.size()] >= '0' && i.text[mark.size()] <= '9';
    words.push_back(std::move(i));
  }
  std::set<std::string> here;
  std::map<double, bool> again;  // by row: every naming mark of it was said before
  const auto naming = [](const std::string& text) {  // without 「注2　」; "" when it only says the state
    std::string t = text;
    if (const std::string mark = "注", space = "　"; t.rfind(mark, 0) == 0) {
      std::size_t k = mark.size();
      while (k < t.size() && t[k] >= '0' && t[k] <= '9') ++k;
      if (k > mark.size() && t.compare(k, space.size(), space) == 0) t = t.substr(k + space.size());
    }
    const auto letters = std::count_if(t.begin(), t.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; });
    return letters >= 16 ? t : std::string();
  };
  for (const draw::Item& i : words) {
    // 規定外: a cell that is the state itself (「規定外」「規定外（…）」), not a legend's word.
    const bool outside = i.text == "規定外" || i.text.rfind("規定外（", 0) == 0;
    const int what = (marked(i.text, "未入力") ? 1 : 0) | (marked(i.text, "要確認") ? 2 : 0) | (outside ? 4 : 0);
    if (!what) continue;
    const double y = i.points.front().Y();
    auto row = std::find_if(rows.begin(), rows.end(), [&](const auto& r) { return std::abs(r.first - y) < 0.6 * s; });
    if (row == rows.end()) row = rows.insert(rows.end(), {y, what});
    else row->second |= what;
    if (!said || (what & 4)) continue;
    if (const std::string words = naming(i.text); !words.empty()) {
      const bool before = said->count(words) != 0;
      const auto seen = again.find(row->first);
      if (seen == again.end()) again[row->first] = before;
      else seen->second = seen->second && before;
      here.insert(words);
    }
  }
  if (said) {
    rows.erase(std::remove_if(rows.begin(), rows.end(), [&](const auto& r) { return !(r.second & 4) && again.count(r.first) && again.at(r.first); }), rows.end());
    said->insert(here.begin(), here.end());
  }
  return rows;
}
}  // namespace

std::pair<int, int> unfinishedWords(const draw::Sheet& sheet, std::set<std::string>* said) {
  std::pair<int, int> n{0, 0};
  for (const auto& [y, what] : markedRows(sheet, said)) {
    if (what & 1) ++n.first;
    else if (what & 2) ++n.second;  // a row left 未入力 is that, whatever else it says
  }
  // Lanes plainplan1, plainframe1: what the sheet does not write any more is as open as before.
  {
    std::set<std::string> here;
    for (const std::string& w : sheet.leftOutWords) {
      const auto says = [&](const std::string& word) {  // (a word in 「」 is named, not set)
        const std::size_t at = w.find(word), quote = std::string("「").size();
        return at != std::string::npos && (at < quote || w.compare(at - quote, quote, "「") != 0);
      };
      const bool missing = says("未入力"), check = says("要確認");
      if ((!missing && !check) || (said && !said->insert(w).second) || !here.insert(w).second) continue;
      ++(missing ? n.first : n.second);
    }
  }
  // Lane plainelev1: what the drawing says shortly, or not at all, is left to decide all the same.
  for (const std::string& note : sheet.asideNotes) {
    const bool missing = contains(note, "未入力");
    if ((!missing && !contains(note, "要確認")) || (said && !said->insert(note).second)) continue;
    ++(missing ? n.first : n.second);
  }
  return n;
}

std::vector<std::string> wordsNotPrinted(const draw::Sheet& sheet) {
  std::vector<std::string> out = sheet.leftOutWords;
  for (const std::string& words : sheet.asideNotes)
    if (std::find(out.begin(), out.end(), words) == out.end()) out.push_back(words);
  return out;
}

int outsideRows(const draw::Sheet& sheet) {
  const auto rows = markedRows(sheet);
  return static_cast<int>(std::count_if(rows.begin(), rows.end(), [](const auto& r) { return r.second == 4; }));
}

std::string unfinishedKinds(bool outside) { return outside ? "「未入力」「要確認」「規定外」" : "「未入力」「要確認」"; }

std::string unfinishedCoverWords(int count, bool outside) {
  return std::string("図面一式（確認申請の提出用・未完：未入力・要確認") + (outside ? "・規定外 " : " ") + std::to_string(count) + " か所）";
}

std::string unfinishedListNote(int count, const std::vector<std::string>& sheets, bool outside) {
  std::string list;
  for (const std::string& s : sheets) list += (list.empty() ? "" : "・") + s;
  return "未完：" + unfinishedKinds(outside) + "が " + std::to_string(count) + " か所（" + std::to_string(sheets.size()) +
         " 枚）残っています。申請図書に明示すべき事項（施行規則 第1条の3 第1項 表一・表二）なので、確定してから申請に使います：" +
         list + "。";
}

std::string drawingListTitle(const std::string& purpose) {
  return purpose == "submit" ? "図面リスト（提出用）" : purpose == "keep" ? "図面リスト（保存用）" : purpose == kConstructionPurpose ? "図面リスト（実施図）" : "図面リスト";
}

std::string coverPurposeWords(const std::string& purpose) {
  return purpose == "submit" ? "図面一式（確認申請の提出用）" : purpose == "keep" ? "図面一式（保存用）" : purpose == kConstructionPurpose ? "実施図" : purpose == kStructurePurpose ? "構造計算書" : structureBookPurpose(purpose) ? "構造計算の図" : "図面一式";
}

std::vector<std::vector<std::string>> framingSpecificationRows(const Document& document) {
  std::vector<std::vector<std::string>> out;
  const draw::Table materials = structuralMaterialTable(document);
  if (materials.rows.empty()) return out;
  const StructuralSpecs specs = structuralSpecsOf(document);
  const auto givenIn = [&](const std::string& group, const std::string& item, const std::string& text, const std::string& where,
                           const std::string& key) {
    out.push_back({group, item, text.empty() ? "未入力（構造の仕様の「" + key + "」）" : text, text.empty() ? "未入力" : "入力済み", where});
  };
  // 令第42条・第43条 (審査マニュアル 1-5・1-6: 仕様表の記入例にもある。構造詳細図と同じ値).
  {
    const std::string sill = "土台・柱（令第42条・第43条）";
    std::string sills;
    for (const auto& r : materials.rows)
      if (r.size() >= 4 && contains(r[0], "土台")) sills += (sills.empty() ? "" : "、") + r[0] + " " + r[1] + " mm " + r[3];
    out.push_back({sill, "土台の設置（令第42条第1項）", sills.empty() ? std::string("モデルに土台がありません") : sills,
                   sills.empty() ? "要確認" : "モデルの値", "使用構造材料一覧表"});
    std::string bolts;
    for (const auto& r : jointHardwareTable(document).rows)
      if (r.size() >= 4 && bolts.empty() && contains(r[1], "アンカーボルト") && !contains(r[1], "引き寄せ金物用"))  // lane housefix2: the sill's, not the hold-downs'
        bolts = r[1] + " " + r[2] + " 本（" + r[3] + "）";
    out.push_back({sill, "土台と基礎の緊結（令第42条第2項）",
                   bolts.empty() ? std::string("モデルにアンカーボルトがありません") : bolts + "。配置の決まりは接合金物の一覧",
                   bolts.empty() ? "要確認" : "モデルの値", "接合金物の一覧・構造詳細図"});
    // One row per storey, the longest distance of each role and section (rows of every column ran off an A3 paper).
    struct Worst {
      double distance = 0, required = -1;
      bool open = false;
    };
    std::map<int, std::map<std::string, Worst>> worst;  // storey -> "柱 105×105" -> the longest distance
    double slender = 0;
    for (const ColumnRow& c : columnRows(document)) {
      slender = std::max(slender, c.slenderness);
      char name[96];
      std::snprintf(name, sizeof name, "%s %.0f×%.0f", c.role.c_str(), c.widthMm, c.depthMm);
      Worst& w = worst[c.storey][name];
      const double de = std::min(c.widthMm, c.depthMm);
      if (!c.requiredMm || de + 1e-6 < *c.requiredMm) w.open = true;
      if (c.distanceMm > w.distance) w.distance = c.distanceMm, w.required = c.requiredMm ? *c.requiredMm : -1;
    }
    std::map<int, std::string> perStorey;
    std::map<int, bool> openOf;
    for (const auto& [storey, roles] : worst)
      for (const auto& [name, w] : roles) {
        char line[160];
        if (w.required >= 0) std::snprintf(line, sizeof line, "%s（横架材間 %.0f・必要 %.1f）", name.c_str(), w.distance, w.required);
        else std::snprintf(line, sizeof line, "%s（横架材間 %.0f）", name.c_str(), w.distance);
        perStorey[storey] += (perStorey[storey].empty() ? "" : "、") + std::string(line);
        openOf[storey] = openOf[storey] || w.open;
      }
    if (perStorey.empty())
      out.push_back({sill, "柱の小径（令第43条第1項）", "モデルに柱がありません", "要確認", "構造詳細図（柱の小径・有効細長比）"});
    for (const auto& [storey, t] : perStorey)
      out.push_back({sill, "柱の小径（令第43条第1項）" + (storey > 0 ? std::to_string(storey) + "階" : std::string()), t,
                     openOf[storey] ? "要確認" : "計算値", "構造詳細図（柱の小径・有効細長比）"});
    givenIn(sill, "柱の欠き取り（令第43条第4項）", specs.columnNotch, "", "柱の欠き取り");
    const CornerColumns corners = cornerColumns(document);
    if (corners.applies)
      // Lane sheeteyes1: the corners of a 下屋 told apart, as the 構造詳細図（仕様） does (they read as corners to be strengthened).
      out.push_back({sill, "隅柱（令第43条第5項）",
                     cornerColumnWords(corners) +
                         (corners.through < corners.corners ? "。通し柱でない隅は接合部を通し柱と同等以上に（N値計算）" : ""),
                     corners.through < corners.corners ? "要確認" : "モデルの値", "構造詳細図・柱頭柱脚金物算定表"});
    if (slender > 0) {
      char text[96];
      std::snprintf(text, sizeof text, "最大 %.1f（150 以下）", slender);
      out.push_back({sill, "柱の有効細長比（令第43条第6項）", text, slender <= 150.0 ? "計算値" : "要確認", "構造詳細図（柱の小径・有効細長比）"});
    }
  }
  const std::string part = "部材の構造方法（令第44条〜第47条）";
  const auto given = [&](const std::string& item, const std::string& text, const std::string& where, const std::string& key) {
    givenIn(part, item, text, where, key);
  };
  // 令第44条: no notch harmful to strength near the middle of a 横架材's underside.
  given("横架材の欠き込み（令第44条）", specs.beamNotch, "", "横架材の欠き込み");
  // 令第45条: the braces' sections (from the model), their notches (第4項) and their ends (第3項).
  std::string sections;
  for (const auto& r : materials.rows)
    if (r.size() >= 4 && contains(r[0], "筋かい")) sections += (sections.empty() ? "" : "、") + r[0] + " " + r[1] + " mm " + r[3];
  out.push_back({part, "筋かいの断面（令第45条第1項・第2項）", sections.empty() ? std::string("モデルに筋かいがありません") : sections,
                 sections.empty() ? "" : "モデルの値", "使用構造材料一覧表"});
  given("筋かいの欠き込み（令第45条第4項）", specs.braceNotch, "", "筋かいの欠き込み");
  std::string ends;
  const draw::Table hardware = jointHardwareTable(document);
  for (const auto& r : hardware.rows)
    if (r.size() >= 3 && (contains(r[0], "筋かい") || contains(r[1], "筋かい"))) ends += (ends.empty() ? "" : "、") + r[1] + " " + r[2];
  if (!sections.empty())
    out.push_back({part, "筋かいの端部の緊結（令第45条第3項）", ends.empty() ? std::string("モデルに筋かいの端部の金物がありません") : ends,
                   ends.empty() ? "未入力" : "モデルの値", "接合金物の一覧"});
  // 令第46条第3項: 床組・小屋ばり組 (木板その他これに類するもの), 小屋組の振れ止め; the model's 火打 members told beside.
  std::string braces = specs.floorBracing;
  std::string modelBraces;
  for (const auto& r : materials.rows)
    if (r.size() >= 3 && contains(r[0], "火打")) modelBraces += (modelBraces.empty() ? "" : "、") + r[0] + " " + r[1] + " mm " + r[2] + " 本";
  // Lane review10: where they are, the 0 of a place said too (「火打梁 9 本」 read as the floors' and the roof's, all were the roof's).
  if (!modelBraces.empty()) {
    std::map<std::string, int> places;
    const std::size_t storeys = buildingStoreys(document).size();
    for (std::size_t k = 2; k <= storeys; ++k) places[std::to_string(k) + "階の床組"] = 0;
    int roofs = 0;
    for (const Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "horizontal_brace") continue;
      const std::size_t floor = o.layer.find("床組");
      if (floor == std::string::npos) ++roofs;
      else ++places[o.layer.substr(0, floor) + "の床組"];
    }
    std::string where;
    for (const auto& [place, n] : places) where += place + " " + std::to_string(n) + " 本・";
    modelBraces += "（" + where + "小屋ばり組 " + std::to_string(roofs) + " 本）";
  }
  if (!specs.floorNailing.empty()) braces += (braces.empty() ? "" : "。") + std::string("床下地合板のくぎ：") + specs.floorNailing;
  // Lane drawpolish3: the 振れ止め have their own row below when there is a 小屋組 (it was named in both).
  const RoofSwayReading sway = roofSwayReading(document);
  out.push_back({part, sway.posts > 0 ? "床組・小屋ばり組（令第46条第3項）" : "床組・小屋ばり組・小屋組の振れ止め（令第46条第3項）",
                 braces.empty() ? (modelBraces.empty() ? std::string("未入力（構造の仕様の「床組・小屋ばり組」）")
                                                       : "モデルの" + modelBraces + "。床組・小屋ばり組の仕様は未入力")
                                : braces + (modelBraces.empty() ? std::string() : "（モデルの" + modelBraces + "）"),
                 specs.floorBracing.empty() ? (modelBraces.empty() ? "未入力" : "要確認") : "入力済み", ""});
  // Lane sheetfix1 (A-10): the 小屋組's 振れ止め by itself: 火打 are not one.
  if (sway.posts > 0) {
    const std::string model = "小屋貫 " + std::to_string(sway.nuki) + " 本・桁行筋かい " + std::to_string(sway.braces) + " 本";
    out.push_back({part, "小屋組の振れ止め（令第46条第3項）",
                   sway.missing() ? (sway.given ? "モデルにありません（" + model + "）。仕様の入力に記載あり（上の行）" : "モデルにありません（" + model + "）。仕様も未入力") : "モデルの" + model,
                   !sway.missing() ? "モデルの値" : sway.given ? "要確認" : "未入力", ""});
  }
  // 令第46条第4項: the walls' quantity, on the sheets that show it.
  out.push_back({part, "軸組の量と配置（令第46条第4項）", "壁量計算表・存在壁量の算定・耐力壁配置図のとおり", "", "壁量計算表・耐力壁配置図"});
  // 令第47条: the joints (the row above), the roof's.
  // Lane sheeteyes1: with no words given, the model's ties as the 接合金物の一覧 counts them (it read 未入力 beside that row).
  if (const auto ties = rafterTieRows(document); specs.rafterTie.empty() && !ties.empty())
    out.push_back({part, "小屋組の接合（令第47条）", ties[0][0] + " " + ties[0][1] + " " + ties[0][2] + "（" + ties[0][3] + "）", "要確認", "接合金物の一覧"});
  else
    given("小屋組の接合（令第47条）", specs.rafterTie, "接合金物の一覧", "垂木と軒桁の留め付け");
  return out;
}

}  // namespace sbr::doc
