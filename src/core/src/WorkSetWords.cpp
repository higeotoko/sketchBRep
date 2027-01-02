// Lane sitefix3 (docs/lanes/sitefix3.md): the construction set's words. See WorkSetWords.h.
#include "PlainWords.h"
#include "sbr/doc/WorkSetWords.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <iterator>
#include <map>
#include <set>

#include "sbr/doc/AirPlan.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"

#include "WorkSetLabels.h"

namespace sbr::doc {
namespace {
bool has(const std::string& text, const std::string& word) { return text.find(word) != std::string::npos; }
bool startsAt(const std::string& text, std::size_t at, const std::string& word) { return text.compare(at, word.size(), word) == 0; }
bool endsBefore(const std::string& text, std::size_t at, const std::string& word) {
  return at >= word.size() && text.compare(at - word.size(), word.size(), word) == 0;
}
void replaceAll(std::string& text, const std::string& from, const std::string& to) {
  for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) text.replace(at, from.size(), to);
}

// A sheet the construction set may leave out (ConstructionSet.cpp) and what is said for it: the calculation, not a sheet.
// The longer names first (one holds another).
struct Gone {
  const char* sheet;
  const char* plain;
  const char* instead = nullptr;  // a sheet that has the same thing for the work, named when it is there
};
const Gone kGone[] = {
    {"構造詳細図（柱の小径・有効細長比）", "柱の小径と有効細長比の計算"},
    {"外壁・軒裏・開口部の延焼確認の表", "延焼の確かめ"},
    {"外壁・軒裏・開口部の延焼確認", "延焼の確かめ"},
    {"外壁開口部の延焼確認", "延焼の確かめ"},
    {"排水のための配管設備の容量及び傾斜の計算書", "排水管の太さと勾配の計算"},
    {"柱頭柱脚金物算定表", "N値計算", "柱頭柱脚金物算定平面図"},
    {"存在壁量の算定の表", "存在壁量の計算"},
    {"存在壁量の算定", "存在壁量の計算"},
    {"四分割（側端部分）", "四分割の計算"},
    {"四分割の表", "四分割の計算"},
    {"横架材の検討表", "横架材の検討"},
    {"耐力壁の一覧", "壁量の計算"},
    {"人通口の照合表", "人通口の照合"},
    {"採光・換気計算表", "採光と換気の計算"},
    {"換気能力の計算書", "換気能力の計算"},
    {"必要換気量の計算（全体）", "必要換気量の計算"},  // lane housefix2
    {"換気経路の表", "換気経路の確かめ"},
    {"使用建築材料表", "内装材の区分"},
    {"見付面積算定図", "見付面積の計算"},
    {"敷地面積求積図", "敷地面積の求積"},
    {"建築面積求積図", "建築面積の求積"},
    {"床面積求積図", "床面積の求積"},
    {"地盤面算出表", "地盤面の算定"},
    {"壁量計算表", "壁量の計算"},
    {"面積の表", "面積の算定"},
    {"室の表", "室の面積"},
};

// Sentences whose whole point is the sheet left out: said again for the reader who has the set only.
struct Said {
  const char* sheet;  // when this one is not there
  const char* with;   // and this one is ("": in any case)
  const char* from;
  const char* to;
};
const Said kSaid[] = {
    {"柱頭柱脚金物算定表", "使用金物一覧", "番号と値は柱頭柱脚金物算定表による。", "柱の中の番号はN値計算の番号、金物の名前は使用金物一覧にあります。"},
    {"柱頭柱脚金物算定表", "", "番号と値は柱頭柱脚金物算定表による。", "柱の中の番号はN値計算の番号です。"},
    {"柱頭柱脚金物算定表", "使用金物一覧", "（接合方法の名前は柱頭柱脚金物算定表）", "（接合方法の名前は使用金物一覧）"},
    {"柱頭柱脚金物算定表", "", "（接合方法の名前は柱頭柱脚金物算定表）", ""},
    {"人通口の照合表", "", "所ごとの理由は保存用の「人通口の照合表」", ""},
    {"存在壁量の算定", "耐力壁仕様一覧", "（仕様・倍率・長さは耐力壁仕様一覧と存在壁量の算定の表）", "（仕様・倍率は耐力壁仕様一覧）"},
    {"壁量計算表", "", "壁量の結果・入力範囲は別の壁量表を参照。", ""},
    {"室の表", "仕上げ表", "（面積は室の表、天井高は仕上げ表）", "（天井高は仕上げ表）"},
    {"室の表", "", "（面積は室の表、天井高は仕上げ表）", ""},
    {"地盤面算出表", "", "（地盤面は地盤面算出表）", ""},
    {"換気経路の表", "", "、換気経路の表の経路）", "）"},
    {"換気経路の表", "", "換気経路の表の経路）", "換気の経路）"},
    {"延焼確認", "外壁・屋根の構成", "防火の仕様は外壁・軒裏・開口部の延焼確認の表にあります。", "防火の仕様は「外壁・屋根の構成」にあります。"},
    {"延焼確認", "", "照合は、外壁・軒裏・開口部の延焼確認の表。", "照合は、確認申請の図面でします。"},
};
}  // namespace

std::string withinWorkSet(const std::string& text, const std::vector<std::string>& sheets) {
  std::string out = text;
  const auto there = [&](const std::string& name) {
    return std::any_of(sheets.begin(), sheets.end(), [&](const std::string& s) { return has(s, name); });
  };
  for (const Said& s : kSaid)
    if (has(out, s.from) && !there(s.sheet) && (!*s.with || there(s.with))) replaceAll(out, s.from, s.to);
  for (const Gone& gone : kGone) {
    const std::string name = gone.sheet;
    if (!has(out, name) || there(name)) continue;
    const bool other = gone.instead && there(gone.instead);
    const std::string words = other ? gone.instead : gone.plain;
    for (std::size_t at = out.find(name); at != std::string::npos; at = out.find(name, at)) {
      if (name == "室の表" && endsBefore(out, at, "居")) {
        at += name.size();
        continue;
      }
      std::size_t from = at, to = at + name.size();
      if (endsBefore(out, from, "「") && startsAt(out, to, "」")) from -= std::string("「").size(), to += std::string("」").size();
      // Only a pointer: the bracket goes.
      if (endsBefore(out, from, "（")) {
        std::size_t shut = std::string::npos;
        for (const char* tail : {"）", "の理由）", "を参照）", "を見る）", "による）", "の値）"})
          if (startsAt(out, to, tail)) shut = to + std::string(tail).size();
        if (shut != std::string::npos) {
          from -= std::string("（").size();
          out.erase(from, shut - from);
          at = from;
          continue;
        }
      }
      // One of several named: the others do.
      if (const std::string dot = "・"; !other && startsAt(out, to, dot)) {
        out.erase(from, to + dot.size() - from);
        at = from;
        continue;
      }
      if (other && has(out, words)) {  // named already
        if (const std::string dot = "・"; startsAt(out, to, dot)) {
          out.erase(from, to + dot.size() - from);
          at = from;
          continue;
        }
      }
      out.replace(from, to - from, words);
      at = from + words.size();
    }
  }
  return out;
}

void withinWorkSet(draw::Table& table, const std::vector<std::string>& sheets) {
  // 「詳しくは」 has the names of sheets and nothing else: one that is not there goes.
  const std::size_t seen = static_cast<std::size_t>(std::find(table.headers.begin(), table.headers.end(), "詳しくは") - table.headers.begin());
  for (auto& row : table.rows) {
    if (seen >= row.size()) continue;
    std::string& cell = row[seen];
    const bool said = !cell.empty();
    for (const Gone& gone : kGone) {
      const std::string name = gone.sheet, dot = "・";
      const auto there = [&](const std::string& n) { return std::any_of(sheets.begin(), sheets.end(), [&](const std::string& s) { return has(s, n); }); };
      if (there(name) || (gone.instead && there(gone.instead))) continue;
      for (std::size_t at = cell.find(name); at != std::string::npos; at = cell.find(name, at)) {
        std::size_t from = at, to = at + name.size();
        if (startsAt(cell, to, dot)) to += dot.size();
        else if (endsBefore(cell, from, dot)) from -= dot.size();
        cell.erase(from, to - from);
        at = from;
      }
    }
    if (said && cell.empty()) cell = "―";
  }
  for (auto& row : table.rows)
    for (std::string& cell : row) {
      const bool said = !cell.empty();
      cell = withinWorkSet(cell, sheets);
      if (said && cell.empty()) cell = "―";
    }
  for (std::string& note : table.notes) note = withinWorkSet(note, sheets);
}

void withinWorkSet(draw::View& view, const std::vector<std::string>& sheets) {
  for (std::string& n : view.calculationNotes) {
    n = withinWorkSet(n, sheets);
    if (n == kUnverifiedStamp) n += std::string("（一覧は「") + kBeforeWorkTitle + "」）";
  }
  for (std::string& n : view.notes) n = withinWorkSet(n, sheets);
  for (auto* notes : {&view.calculationNotes, &view.notes})  // one that was only a pointer
    notes->erase(std::remove(notes->begin(), notes->end(), std::string()), notes->end());
  for (draw::Item& i : view.items)
    if (i.kind == draw::Item::Kind::Text) i.text = withinWorkSet(i.text, sheets);
  for (auto& m : view.bracingMarks) m.text = withinWorkSet(m.text, sheets);
}

void withinWorkSet(draw::Sheet& sheet, const std::vector<std::string>& sheets) {
  for (draw::Item& i : sheet.items)
    if (i.kind == draw::Item::Kind::Text && i.pen != draw::Pen::TitleBlock) i.text = withinWorkSet(i.text, sheets);
}

void exteriorFinishForWork(const Document& document, draw::Table& table) {
  if (table.headers.size() != 3 || table.headers[2] != "出どころ") return;
  std::map<std::string, std::string> codes;
  for (const BuildUp& b : buildUps(document).list) codes[b.part] += (codes[b.part].empty() ? "" : "・") + b.code;
  table.headers[2] = "下地・構成";
  bool pointed = false;
  for (auto& row : table.rows) {
    if (row.size() != 3 || row[2] == "建具表・開口部仕様表") continue;
    const auto it = codes.find(row[0]);
    row[2] = it == codes.end() ? "―" : "記号 " + it->second;
    pointed |= it != codes.end();
  }
  if (pointed) table.notes.push_back("記号の部位の下地・断熱・厚さは「部位の構成表」。");
}

void roomFinishForWork(const Document& document, draw::Table& table) {
  const std::vector<RoomRow> rooms = roomSchedule(document).rows;
  const auto column = [&](const char* name) {
    return static_cast<std::size_t>(std::find(table.headers.begin(), table.headers.end(), name) - table.headers.begin());
  };
  const std::size_t none = table.headers.size(), name = column("室名"), use = column("用途"), floor = column("床"), base = column("床の下地"),
                    ceiling = column("天井"), height = column("天井高"), level = column("床高"), skirting = column("巾木"), wall = column("壁");
  if (name == none || floor == none || ceiling == none) return;
  // Lane housemerge1: the schedule has the parts' earth floors already (earthFloorFinishRows): made again below with the
  // construction set's words, so there is one row and one note of each.
  for (std::size_t i = 0; i < rooms.size() && i + 1 < table.rows.size(); ++i) {
    const Object* marker = document.find(rooms[i].id);
    const auto shape = marker ? earthFloorOf(document, *marker) : std::nullopt;
    const auto& next = table.rows[i + 1];
    if (shape && !shape->whole && name < next.size() && next[name] == earthFloorRowName(*shape))
      table.rows.erase(table.rows.begin() + static_cast<std::ptrdiff_t>(i) + 1);
  }
  if (table.rows.size() != rooms.size()) return;
  table.notes.erase(std::remove_if(table.notes.begin(), table.notes.end(), [](const std::string& n) { return n.rfind("「（土間）」の行", 0) == 0; }),
                    table.notes.end());
  const BuildUps codes = buildUps(document);
  bool pointed = false, earth = false;
  const auto point = [&](std::string& cell, const std::map<ObjectId, std::string>& of, const ObjectId& room) {
    const auto it = of.find(room);
    if (it == of.end() || cell.empty()) return;
    cell = it->second + " " + cell;
    pointed = true;
  };
  std::vector<std::vector<std::string>> rows;
  for (std::size_t i = 0; i < rooms.size(); ++i) {
    std::vector<std::string> row = table.rows[i];
    row.resize(none);
    point(row[floor], codes.floorOf, rooms[i].id);
    if (wall != none) point(row[wall], codes.wallOf, rooms[i].id);  // lane detailrest2
    point(row[ceiling], codes.ceilingOf, rooms[i].id);
    rows.push_back(row);
    const Object* marker = document.find(rooms[i].id);
    const auto shape = marker ? earthFloorOf(document, *marker) : std::nullopt;
    if (!shape || shape->whole) continue;  // the whole room an earth floor: the room's own row says its finish
    earth = true;
    const long long off = std::llround(shape->floorOffset);
    const std::string fl = off == 0 ? "±0" : std::to_string(off);
    std::vector<std::string> part(none, "同上");
    part[name] = earthFloorRowName(*shape);
    for (std::size_t c = 0; c < none; ++c)
      if (table.headers[c] == "階" || table.headers[c] == "内装制限") part[c] = row[c];
    if (use != none) part[use] = "土間";
    part[floor] = shape->finish.empty() ? "未入力" : shape->finish;
    if (base != none) part[base] = "土間コンクリート 厚 " + std::to_string(std::llround(shape->thickness));
    if (skirting != none) part[skirting] = shape->skirting.empty() ? "未入力" : shape->skirting;
    if (height != none)
      part[height] = rooms[i].ceilingHeight > 0
                         ? std::to_string(std::llround(rooms[i].ceilingHeight - shape->floorOffset + rooms[i].floorOffset.value_or(0.0))) : "未入力";
    if (level != none) part[level] = fl;
    else part[floor] += "（FL" + (off == 0 ? "±0" : fl) + "）";
    rows.push_back(std::move(part));
  }
  table.rows = std::move(rows);
  if (pointed) table.notes.push_back("FF・WF・C の記号は「部位の構成表」の床の仕上げ・壁の仕上げ・天井の記号で、詳細図の印と同じ。");
  if (earth) table.notes.push_back("「（土間）」の行：室の一部の土間。「同上」はその室と同じ。天井高は土間の床から。");
}

void joineryForWork(const Document& document, draw::Table& table) {
  const auto column = [&](const char* name) {
    return static_cast<std::size_t>(std::find(table.headers.begin(), table.headers.end(), name) - table.headers.begin());
  };
  const std::size_t mark = column("符号"), fitting = column("建具");
  if (mark == table.headers.size()) return;
  std::set<std::string> plain;  // the marks whose openings have no fitting, chosen so
  std::map<std::string, std::map<std::string, int>> products;  // by mark; "": not chosen
  for (const OpeningRow& o : openingSchedule(document).rows) {
    if (o.noFitting || o.kind == "opening") plain.insert(o.mark);
    ++products[o.mark][joineryProduct(document, o)];  // lane drawreview5: as the sheet says it
  }
  const auto productWords = [&](const std::string& key) -> std::string {
    const auto it = products.find(key);
    if (it == products.end()) return "未入力";
    if (it->second.size() == 1) return it->second.begin()->first.empty() ? "未入力" : it->second.begin()->first;
    std::string words;
    for (const auto& [product, n] : it->second)
      if (!product.empty()) words += (words.empty() ? "" : "・") + product + "（" + std::to_string(n) + "）";
    if (const auto none = it->second.find(""); none != it->second.end()) words += "・未入力（" + std::to_string(none->second) + "）";
    return words;
  };
  const auto blank = [](const std::string& cell) { return cell.empty() || cell == "―"; };
  const auto total = [&](const std::vector<std::string>& row) { return row.size() > mark && row[mark].rfind("合計", 0) == 0; };
  if (fitting < table.headers.size())
    for (auto& row : table.rows)
      if (!total(row) && fitting < row.size() && blank(row[fitting]) && !plain.count(row[mark])) row[fitting] = "未入力";
  // The 品番 of the openings themselves: a mark worked out (not given by hand) has none of its own.
  std::size_t at = column("品番");
  if (at == table.headers.size()) {
    at = std::min(column("防火設備"), table.headers.size());
    table.headers.insert(table.headers.begin() + static_cast<std::ptrdiff_t>(at), "品番");
    for (auto& row : table.rows) {
      if (row.size() < at) row.resize(at);
      row.insert(row.begin() + static_cast<std::ptrdiff_t>(at), std::string());
    }
  }
  for (auto& row : table.rows)
    if (at < row.size() && row.size() > mark) row[at] = total(row) || plain.count(row[mark]) ? "―" : productWords(row[mark]);
  // Lane refcompare4: where each is and its glass, after the 品番 (the sheet has them drawn).
  const auto words = joineryWords(document);
  const auto joined = [](const std::vector<std::string>& of) {
    std::string w;
    for (const std::string& o : of) w += (w.empty() ? "" : "、") + o;  // a room's own name may have the 「・」
    return w;
  };
  // Lane refcompare5: and what a person gave for the order.
  const auto specs = joinerySpecs(document);
  table.headers.insert(table.headers.begin() + static_cast<std::ptrdiff_t>(at) + 1, {"ガラス", "室", "材質・仕上げ・金物・網戸"});
  for (auto& row : table.rows) {
    if (row.size() <= at) row.resize(at + 1);
    std::string glass = "―", rooms = "―", spec = "―";
    if (const auto it = specs.find(row[mark]); !total(row) && it != specs.end()) spec = it->second.line();
    if (const auto it = words.find(row[mark]); !total(row) && it != words.end()) {
      if (!it->second.rooms.empty()) rooms = joined(it->second.rooms);
      const bool inner = it->second.inner;  // lane codereview4: not by the mark (an outer window may be marked 「W1」 by hand)
      glass = !it->second.glass.empty() ? joined(it->second.glass) : plain.count(row[mark]) || inner ? "―" : "未入力";
    }
    row.insert(row.begin() + static_cast<std::ptrdiff_t>(at) + 1, {glass, rooms, spec});
  }
  table.notes.push_back("室：外の建具はその室、内の建具は両側の室。");
}

namespace {
// What a word on a sheet leaves open: 1 未入力, 2 要確認, 0 neither. A word in 「」 is named, not said.
int leftOpen(const std::string& text) {
  int what = 0;
  for (const auto& [word, bit] : {std::pair<const char*, int>{"未入力", 1}, {"要確認", 2}})
    for (std::size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 1)) {
      int depth = 0;
      for (std::size_t k = 0; k < at; ++k) {
        if (startsAt(text, k, "「")) ++depth;
        if (startsAt(text, k, "」")) --depth;
      }
      if (depth <= 0 && !startsAt(text, at + std::string(word).size(), "のため標準の例")) what |= bit;  // (the anchor bolts': open once, in the hardware list's note)
    }
  return what;
}
std::string oneLine(std::string s) {
  replaceAll(s, "\n", "");
  return s;
}
std::string trimmed(std::string s) {
  const std::string wide = "　";
  while (!s.empty() && (s[0] == ' ' || s.rfind(wide, 0) == 0)) s.erase(0, s[0] == ' ' ? 1 : wide.size());
  while (!s.empty() && s.back() == ' ') s.pop_back();
  return s;
}
// Without its spaces: a note broken into lines on the sheet has lost or got one at a break.
std::string unspaced(std::string s) {
  replaceAll(s, " ", "");
  replaceAll(s, "　", "");
  return s;
}
// Lane drawreview5: `text` is cut at a line's end: what does not fit is said in whole sentences, ending in 「。」.
bool endsIn(const std::string& s, const std::string& end) { return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0; }
bool goesOn(const std::string& text) {
  const std::string stop = "。";
  return has(text, "このままでは納まりません") &&
         (text.size() < stop.size() || text.compare(text.size() - stop.size(), stop.size(), stop) != 0);
}
// A table's notes, those broken into lines for its sheet as one again (例題G 部材符号表: the first line was a row of its own).
std::vector<std::string> tableNotesWhole(const draw::Table& table) {
  std::vector<std::string> out;
  for (const std::string& n : table.notes) {
    if (!out.empty() && goesOn(out.back())) out.back() += trimmed(oneLine(n));
    else out.push_back(oneLine(n));
  }
  return out;
}
}  // namespace

// A note's lines: 「注5　…」 and those set in under it.
std::vector<std::string> notesWhole(const draw::Sheet& sheet) {
  std::vector<std::string> out;
  bool note = false;
  for (const draw::Item& i : draw::wholeWords(sheet)) {
    if (i.kind != draw::Item::Kind::Text || i.pen == draw::Pen::TitleBlock) continue;
    const std::string text = oneLine(i.text), mark = "注";
    std::size_t at = mark.size();
    while (text.rfind(mark, 0) == 0 && at < text.size() && text[at] >= '0' && text[at] <= '9') ++at;
    if (at > mark.size() && text.rfind(mark, 0) == 0) {
      out.push_back(trimmed(text.substr(at)));
      note = true;
    } else if (note && !out.empty() && text.rfind("　", 0) == 0) {
      out.back() += trimmed(text);
    } else if (!note && !out.empty() && goesOn(out.back())) {
      out.back() += trimmed(text);  // lane drawpolish4: a table's own note, its lines not set in (例題H 部材符号表)
    } else if (!note && !out.empty() && text.rfind("・") == std::string::npos && endsIn(out.back(), "・") && has(out.back(), "未入力　")) {
      out.back() += trimmed(text);  // lane drawfix2: 「未入力　…引手の高さ・」 and 「錠」 under it (建具の姿図)
    } else {
      out.push_back(trimmed(text));
      note = false;
    }
  }
  return out;
}

namespace {
std::string sheetWithoutPage(std::string name) {  // 「建具表（1/2）」, 「…（つづき）」
  if (const std::string more = "（つづき）"; endsIn(name, more)) name.erase(name.size() - more.size());
  const std::size_t open = name.rfind("（");
  if (open != std::string::npos && has(name.substr(open), "/")) name.erase(open);
  return name;
}
std::vector<std::string> sentences(const std::string& text) {
  std::vector<std::string> out(1);
  int depth = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (startsAt(text, i, "「") || startsAt(text, i, "（")) ++depth;
    if (startsAt(text, i, "」") || startsAt(text, i, "）")) --depth;
    if (depth <= 0 && startsAt(text, i, "。")) {
      out.emplace_back();
      i += 2;
      continue;
    }
    out.back() += text[i];
  }
  return out;
}
struct Left {
  std::string state, what, table, column;  // table, column: of a table's cells
  std::vector<std::string> where, sheets;
  std::vector<std::string> here;  // lane worklist1: the drawings it is said on, by their names: where nothing else says where
  std::string thing;              // ... a label's own thing (「踏板」)
};
void addOnce(std::vector<std::string>& to, const std::string& s) {
  // Lane drawfix2: a sentence said longer on another sheet is the one.
  constexpr std::size_t kSentence = 36;  // bytes: 12 letters
  for (std::string& t : to) {
    if (s.size() > t.size() && t.size() >= kSentence && s.compare(0, t.size(), t) == 0) {
      t = s;
      return;
    }
    if (t.size() > s.size() && s.size() >= kSentence && t.compare(0, s.size(), s) == 0) return;
  }
  if (!s.empty() && std::find(to.begin(), to.end(), s) == to.end()) to.push_back(s);
}
// A long name (a law's own words for an item) by its beginning: the sheet has it whole.
std::string shortName(const std::string& text) {
  constexpr std::size_t kMost = 20;  // letters
  std::size_t letters = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if ((static_cast<unsigned char>(text[i]) & 0xC0) == 0x80) continue;
    if (letters++ == kMost) return text.substr(0, i) + "…";
  }
  return text;
}
std::string joined(const std::vector<std::string>& all, std::size_t most) {
  if (const auto shorter = namesTogether(all); shorter.size() < all.size()) return joined(shorter, most);  // 「S1〜S5・S8」
  // Lane worklist1: places on the grid have a 「・」 of their own (「X1・Y2」).
  const std::string between = std::any_of(all.begin(), all.end(), [](const std::string& s) { return has(s, "・Y"); }) ? "、" : "・";
  std::string out;
  for (std::size_t i = 0; i < all.size() && i < most; ++i) out += (i ? between : "") + all[i];
  if (all.size() > most) out += " ほか " + std::to_string(all.size() - most);
  return out;
}
}  // namespace

namespace {
std::vector<std::string> partsOf(const std::string& words, const std::string& between = "・") {
  std::vector<std::string> out;
  for (std::size_t at = 0; at <= words.size();) {
    const std::size_t end = std::min(words.find(between, at), words.size());
    if (end > at) out.push_back(trimmed(words.substr(at, end - at)));
    at = end + between.size();
  }
  return out;
}
// Whether every bracket of it is shut (「バルコニーの床 厚 150（防水」 is not).
bool whole(const std::string& s) {
  int depth = 0;
  for (std::size_t i = 0; i < s.size(); ++i) depth += startsAt(s, i, "（") ? 1 : startsAt(s, i, "）") ? -1 : 0;
  return depth == 0;
}
// 「（2 か所）」 at the end, 「 29 か所」: how many is each sheet's own.
std::string withoutCount(std::string words) {
  const std::string places = "か所";
  std::string s = words;
  const bool shut = endsIn(s, places + "）");
  if (!shut && !endsIn(s, places)) return words;
  s.erase(s.size() - places.size() - (shut ? std::string("）").size() : 0));
  s = trimmed(s);
  const std::size_t digits = s.find_last_not_of("0123456789");
  if (digits == std::string::npos || digits + 1 == s.size()) return words;
  s.erase(digits + 1);
  if (shut) {
    if (!endsIn(s, "（")) return words;
    s.erase(s.size() - std::string("（").size());
  }
  s = trimmed(s);
  return s.empty() ? words : s;
}
// What a drawing is of, by its name without the storey and the number (「1FL 換気・空調図」, 「建具の姿図 2」).
std::string sheetSubject(std::string name) {
  name = sheetWithoutPage(name);
  if (const std::size_t at = name.find("FL "); at != std::string::npos && at < 4) name.erase(0, at + 3);
  while (!name.empty() && (std::isdigit(static_cast<unsigned char>(name.back())) || name.back() == ' ')) name.pop_back();
  return name;
}
std::string firstLetters(const std::string& s, int n) {
  std::size_t at = 0;
  while (at < s.size() && n-- > 0) {
    ++at;
    while (at < s.size() && (static_cast<unsigned char>(s[at]) & 0xC0) == 0x80) ++at;
  }
  return s.substr(0, at);
}
// 「未入力　材質・仕上げ」, 「品番　未入力」, 「風量 未入力　100φ」, 「未入力：風量（SV-1）」: what is open; empty for any other words.
std::string openLabel(const std::string& text) {
  const std::string open = "未入力", wide = "　";
  const std::size_t at = text.find(open);
  if (at == std::string::npos || has(text, "、") || text.find(open, at + 1) != std::string::npos) return {};
  std::string before = text.substr(0, at), after = text.substr(at + open.size());
  if (after.rfind("：", 0) == 0 && before.empty()) {
    after.erase(0, std::string("：").size());
    if (const std::size_t bracket = after.find("（"); bracket != std::string::npos) after.erase(bracket);
    return trimmed(after);
  }
  if (before.empty()) return after.rfind(wide, 0) == 0 ? trimmed(after) : std::string();
  if (before.back() != ' ' && !endsIn(before, wide)) return {};
  if (!after.empty() && after[0] != ' ' && after.rfind(wide, 0) != 0) return {};
  return has(before, "（") ? std::string() : trimmed(before);
}
}  // namespace

namespace {
// Lane worklist1: where a drawing is of, for the list: 「部分詳細図（階段）」 is 「階段」, 「1FL 換気・空調図」 「換気・空調図」.
std::string drawingPlace(const std::string& name) {
  const std::string subject = sheetSubject(name), shut = "）";
  const std::size_t open = subject.find("（");
  if (has(subject, "詳細図（") && endsIn(subject, shut)) {
    std::string in = subject.substr(open + 3, subject.size() - open - 3 - shut.size());
    if (const std::string more = "・その"; in.rfind(more) != std::string::npos) in.erase(in.rfind(more));
    return in;
  }
  return subject;
}
bool samePlace(std::string a, std::string b) {
  const std::string round = "まわり";
  for (std::string* s : {&a, &b})
    if (endsIn(*s, round)) s->erase(s->size() - round.size());
  return !a.empty() && !b.empty() && (has(a, b) || has(b, a));
}
// Whether a label's only 「未入力」 is why what it names is drawn as the usual example.
bool standsInFor(const worklist::Label& label) {
  const std::string why = "未入力のため標準の例";
  std::string text;
  for (const std::string& l : label.lines) text += l + " ";
  bool found = false;
  for (std::size_t at = text.find(why); at != std::string::npos; at = text.find(why, at)) text.erase(at, why.size()), found = true;
  return found && !leftOpen(text);
}
// Whether the words of a drawing's label are read as its thing and what is open of it, not as a sentence or a note.
bool asLabel(const worklist::Label& label) {
  std::string text;
  for (const std::string& l : label.lines) text += l + " ";
  if (leftOpen(text) != 1) return false;
  for (const char* head : {"注", "　", "未入力", "※"})
    if (text.rfind(head, 0) == 0) return false;
  for (const char* other : {"CH=", "。", "未入力の", "未入力は", "（未入力", "（要確認", "未入力＝", "空欄は", "書いてない所は", "有るか無いか", "表「"})
    if (has(text, other)) return false;
  return true;
}
}  // namespace

draw::Table beforeWorkTable(const std::vector<WorkPaper>& papers, const std::vector<SiteFit>& fits, std::vector<OpenInput>* open) {
  // Lane drawfix2: the tables' columns with something open: what the drawings' own words say again of them is not a second row.
  std::map<std::string, std::vector<std::string>> openColumns;  // a table's title -> their headers
  std::map<std::string, std::set<std::string>> rowNames;        // ... -> its cells: what a drawing's label begins with (「ダウンライト」)
  std::vector<std::string> clashes;  // the numbers in 「配管と構造の当たり」
  for (const WorkPaper& p : papers)
    for (const draw::Table* t : p.tables) {
      const std::string title = sheetWithoutPage(t->title);
      for (const auto& row : t->rows) {
        if (title == kPipeClashTitle && !row.empty()) addOnce(clashes, oneLine(row[0]));
        for (const std::string& cell : row) rowNames[title].insert(oneLine(cell));
        for (std::size_t c = 0; c < row.size() && c < t->headers.size(); ++c)
          if (leftOpen(oneLine(row[c]))) {
            std::string header = oneLine(t->headers[c]);
            if (const std::size_t bracket = header.find("（"); bracket != std::string::npos && bracket > 0) header.erase(bracket);
            addOnce(openColumns[title], header);
          }
      }
    }
  std::vector<std::array<std::string, 3>> seenToo;  // a table, a column of it, the sheet that says it again
  std::vector<Left> unverified, check, missing;
  const auto rowOf = [](std::vector<Left>& in, const std::string& state, const std::string& what) -> Left& {
    for (Left& l : in)
      if (l.what == what || unspaced(l.what) == unspaced(what)) return l;
    in.push_back({state, what, {}, {}, {}, {}, {}, {}});
    return in.back();
  };
  // Lane drawfix2 (例題H: 22 rows of sleeves, five papers for three): the ones of one kind in one row, by their names.
  const auto rowsOf = [&](const SiteFit& f) { return f.kinds.empty() ? std::vector<std::string>{f.text} : f.kinds; };
  for (const SiteFit& f : fits)
    for (const std::string& what : rowsOf(f)) addOnce(rowOf(check, "要確認", what).where, f.name);
  // Lane worklist1: the labels' things with what is open of each, and where; the dimensions with no value, a drawing's together.
  struct Said {
    worklist::Open open;
    std::vector<std::string> places, sheets;
    bool detail = false;     // of a 部分詳細図: a stair's 手すり is not the balcony's
    std::string words = {};  // a row of its own words
  };
  std::vector<Said> labels, dims, lists;  // lists: a drawing's own 「未入力：定着の長さ・…」
  const auto say = [&](const std::string& sentence, const WorkPaper& p) {
    bool fit = false;
    const std::string close = unspaced(sentence);
    // Lane drawpolish4 (例題H: the 断熱範囲図 and the 種類の表 say the same insulation too thick in other words): by its name.
    const auto sameInsulation = [&](const std::string& text) {
      const std::string kind = "充填断熱「", shut = "」", over = "厚く、";
      const auto at = text.find(kind);
      if (at == std::string::npos || !has(text, over) || !has(sentence, over)) return false;
      const auto end = text.find(shut, at);
      return end != std::string::npos && has(close, unspaced(text.substr(at, end + shut.size() - at)));
    };
    for (const SiteFit& f : fits)
      if (has(close, unspaced(f.text)) || sameInsulation(f.text) ||
          (!f.name.empty() && std::any_of(f.kinds.begin(), f.kinds.end(), [&](const std::string& k) { return has(close, unspaced(k)); }) && has(close, unspaced(f.name)))) {
        for (const std::string& what : rowsOf(f)) addOnce(rowOf(check, "要確認", what).sheets, p.number);
        fit = true;
      }
    if (fit) return;
    // The fits in short on the 断面詳細図 (SiteFit.cpp siteFitNotes): their whole words are rows already. Lane houses3 (家 B-5):
    // what else does not fit as drawn (WorkMarks.cpp: a beam's end on nothing, a 窓台 in the 土台 ...) was dropped with them.
    if (const std::string head = "要確認（このままでは納まりません）："; trimmed(sentence).rfind(head, 0) == 0) {
      const std::string rest = trimmed(sentence).substr(head.size());
      if (rest == "床の厚さ" || rest == "充填断熱の厚さ" || rest == "床の厚さ・充填断熱の厚さ") return;
    }
    // What the words mean, not something left.
    for (const char* meaning : {"未入力のある行", "未入力：値を", "空欄は", "（未入力は", "未入力の物", "未入力の管は", "書いてない所は", "字の物は", "（＋）は", "要確認、", "時は要確認", "要確認）", "未入力＝"})
      if (has(sentence, meaning)) return;
    const int what = leftOpen(sentence);
    if (!what) return;
    std::string words = trimmed(sentence);
    // Lane drawfix2: how a table's own word is to be read, and words that send the reader to a table whose open cells are rows.
    if (has(words, "は大きさが未入力なの")) return;  // lane worklist1: why it is not drawn; each is a row of the 部分詳細図の仕様
    if (words.rfind("要確認は", 0) == 0 || words.rfind("未入力は", 0) == 0) return;
    for (const auto& [title, columns] : openColumns)
      if (has(words, "表「" + title + "」") || has(words, "（" + title + "）")) return;
    const bool bare = words.rfind("未入力：", 0) == 0;
    if (words.rfind("未入力（図に", 0) == 0) return;  // what goes with the words above it
    if (has(words, "CH=")) return;                 // a room's line on a drawing: its finishes are in the 仕上げ表's rows
    for (const char* head : {"要確認（このままでは納まりません）：", "要確認：", "注：", "※", "未入力："})
      if (words.rfind(head, 0) == 0) words.erase(0, std::string(head).size());
    words = withoutCount(words);
    if (endsIn(words, "は 未入力")) words.erase(words.size() - std::string("は 未入力").size());  // the row's own state
    if (words.empty() || words == "未入力" || words == "要確認") return;  // lane houses3 (家 B-14): it does not say of what
    if (!clashes.empty() && words.rfind("配管が構造に当たる所", 0) == 0) {  // each with its number in the table, not each sheet's part of them
      Left& l = rowOf(check, "要確認", "配管が構造に当たる所");
      for (const std::string& c : clashes) addOnce(l.where, c);
      addOnce(l.sheets, p.number);
      for (const WorkPaper& q : papers)
        for (const draw::Table* t : q.tables)
          if (sheetWithoutPage(t->title) == kPipeClashTitle) addOnce(l.sheets, q.number);
      return;
    }
    // 「何が：どれ」 in its two columns.
    std::string where;
    const std::string undecided = "（有るか無いかが決まっていません）", colon = "：";
    if (const std::size_t at = words.find(undecided); at != std::string::npos) {
      words.erase(at, undecided.size());
      if (words.rfind("未入力：", 0) == 0) words.erase(0, std::string("未入力：").size());
      where = words, words = "有るか無いかが決まっていない物";
    } else if (const std::size_t c = words.find(colon); c != std::string::npos && c >= 9 && c <= 90 && whole(words.substr(0, c)) && (!leftOpen(words.substr(0, c)) || endsIn(words.substr(0, c), "の室"))) {
      where = words.substr(c + colon.size()), words.erase(c);
      if (where == "未入力" || where == "要確認") where.clear();
      for (const char* head : {"要確認：", "未入力："})  // lane drawpolish3: the row's own state
        if (where.rfind(head, 0) == 0) where.erase(0, std::string(head).size());
    }
    // Lane worklist1: 「床下地合板：構造用合板 t24　厚 24 mm　くぎ・間隔 未入力（構造の仕様）…」: what is open of it, not all that is said.
    if (const std::vector<std::string> said = partsOf(where, "　"); p.sheet && said.size() > 1) {
      const auto open = std::find_if(said.begin(), said.end(), [](const std::string& s) { return has(s, " 未入力"); });
      if (open != said.end() && open->find(" 未入力") > 0 && open->find(" 未入力") <= 36) words += "の" + open->substr(0, open->find(" 未入力")), where.clear();
    }
    if (where.empty() && bare && endsIn(words, "）")) {  // 「室内機と室外機の組（AC-1・AC-2）」: which, by their marks
      const std::size_t open = words.rfind("（");
      if (const std::size_t first = open + std::string("（").size(); open != std::string::npos && open > 0 && first < words.size() && words[first] >= 'A' && words[first] <= 'Z') {
        const std::string marks = words.substr(first, words.size() - first - std::string("）").size());
        words.erase(open);
        Left& l = rowOf(missing, "未入力", words);
        for (const std::string& mark : partsOf(marks)) addOnce(l.where, mark);
        addOnce(l.sheets, p.number);
        return;
      }
    }
    if (where.empty() && p.sheet && has(words, " 未入力）") && !has(words, "。") && !has(words, "、")) {  // 「レンジフードの排気口 （径 未入力） 1FL+2,340」
      if (const auto open = worklist::openOf({{words}, false, {}}); open.size() == 1 && !open.front().thing.empty() && !open.front().asks.empty()) words = worklist::openWords(open.front());
    }
    if (where.empty() && bare && p.sheet && whole(words) && !has(words, "は")) {  // lane worklist1: a drawing's list, its sheets' together
      const std::string place = drawingPlace(p.name);
      auto it = std::find_if(lists.begin(), lists.end(), [&](const Said& s) { return s.places.front() == place; });
      if (it == lists.end()) it = lists.insert(lists.end(), Said{{}, {place}, {}});
      for (const std::string& part : partsOf(words)) addOnce(it->open.asks, part);
      addOnce(it->sheets, p.number);
      return;
    }
    if (where.empty() && bare && p.sheet) where = sheetSubject(p.name);  // lane drawfix2: 「未入力：厚さ・基礎」: of what
    if (endsIn(words, "の室")) {
      for (const std::string& room : partsOf(where, "・")) addOnce(rowOf(missing, "未入力", words).where, room);
      where.clear();
    }
    Left& l = rowOf(what & 1 ? missing : check, what & 1 ? "未入力" : "要確認", words);
    addOnce(l.where, where);
    addOnce(l.sheets, p.number);
    if (p.sheet) addOnce(l.here, drawingPlace(p.name));
  };
  const auto addSaid = [&](const worklist::Open& open, const std::string& place, const std::string& number, bool detail) {
    auto it = std::find_if(labels.begin(), labels.end(), [&](const Said& s) {
      const bool here = std::any_of(s.places.begin(), s.places.end(), [&](const std::string& p) { return samePlace(p, place); });
      return s.words.empty() && s.open.thing == open.thing && s.detail == detail && (here || (!detail && !open.thing.empty()));
    });
    if (it == labels.end()) it = labels.insert(labels.end(), Said{open, {}, {}, detail});
    std::vector<worklist::Open> one{it->open};
    worklist::addOpen(one, open);
    it->open = one.front();
    const auto inside = std::find_if(it->places.begin(), it->places.end(), [&](const std::string& p) { return has(p, place) || has(place, p); });
    if (inside == it->places.end()) it->places.push_back(place);
    else if (place.size() < inside->size()) *inside = place;  // 「階段」 has 「階段の側板と手すり」
    addOnce(it->sheets, number);
  };
  struct SpecRow {
    std::string place, part, content, number;
  };
  std::vector<SpecRow> specRows;  // 「部分詳細図の仕様」: what its drawings' labels do not say
  // Whether a drawing's label says again what a table of the same things has open (below: openLabel's own way).
  const auto ofTable = [&](const std::string& text, const std::string& subject) {
    const std::string label = openLabel(text);
    if (label.empty()) return false;
    const std::vector<std::string> segments = partsOf(label, "　");
    if (has(subject, "詳細図")) return false;  // (their tables are of other things, or are read below: specRows)
    return std::any_of(openColumns.begin(), openColumns.end(), [&](const auto& t) {
      if (firstLetters(t.first, 2) == firstLetters(subject, 2)) return true;
      return segments.size() > 1 && rowNames[t.first].count(segments.front()) > 0;
    });
  };
  for (const WorkPaper& p : papers) {
    std::set<std::string> cells;  // of its tables: read by their rows, not as words again
    for (const draw::Table* t : p.tables) {
      const std::string title = sheetWithoutPage(t->title);
      const bool ofDetails = title == std::string(kPartialDetailTitle) + "の仕様";
      for (const auto& h : t->headers) cells.insert(oneLine(h));
      for (const auto& note : t->notes) cells.insert(oneLine(note));
      for (const auto& row : t->rows) {
        // The row by the last of its key cells (区分 is not one: the next names it).
        const std::size_t keys = std::max<std::size_t>(!t->headers.empty() && t->headers[0] == "区分" ? 2 : 1, t->keyColumns);
        if (ofDetails && row.size() == 3 && leftOpen(row[2]) == 1) {
          specRows.push_back({oneLine(row[0]), oneLine(row[1]), oneLine(row[2]), p.number});
          for (const std::string& cell : row) cells.insert(oneLine(cell));
          continue;
        }
        std::string label;
        for (std::size_t c = 0; c < row.size() && c < keys; ++c)
          if (const std::string cell = oneLine(row[c]); !cell.empty() && cell != "―" && cell != "—" && !leftOpen(cell)) label = shortName(cell);
        std::string first;  // lane worklist1: no code (「―」): the first cell that says something, for a cell that says only 「構成 未入力」
        for (std::size_t c = 0; c < row.size() && first.empty(); ++c)
          if (const std::string cell = oneLine(row[c]); !cell.empty() && cell != "―" && cell != "—" && cell != "規定外" && !leftOpen(cell)) first = shortName(cell);
        const auto openCells = std::count_if(row.begin(), row.end(), [](const std::string& cell) { return leftOpen(cell) != 0; });
        for (std::size_t c = 0; c < row.size(); ++c) {
          const std::string cell = oneLine(row[c]);
          cells.insert(cell);
          // Lane drawpolish3 (例題H S-07「根入れ … 規定外」): a comparison that came out so is the first thing to settle.
          if (cell == "規定外") {
            Left& l = rowOf(check, "要確認", title + "の「規定外」");
            addOnce(l.where, label);
            addOnce(l.sheets, p.number);
            continue;
          }
          const int what = leftOpen(cell);
          if (!what) continue;
          std::string header = c < t->headers.size() ? oneLine(t->headers[c]) : std::string();
          if ((header == "状態" || header == "照合") && openCells > 1) continue;  // what the row's own open cell comes to
          if (const std::size_t bracket = header.find("（"); bracket != std::string::npos && bracket > 0) header.erase(bracket);
          Left& l = rowOf(what & 1 ? missing : check, what & 1 ? "未入力" : "要確認", title + (header.empty() ? "" : "の「" + header + "」"));
          l.table = title, l.column = header;
          const bool bare = !first.empty() && (cell.rfind("未入力", 0) == 0 || (!header.empty() && cell.rfind(header, 0) == 0));
          addOnce(l.where, !label.empty() ? label : bare ? first : shortName(cell));  // lane drawfix2: the row's own name is what is open
          addOnce(l.sheets, p.number);
        }
      }
      for (const std::string& note : tableNotesWhole(*t))
        for (const std::string& s : sentences(note)) {
          // Lane drawfix2: 「見切り材・敷居の形と品番は…未入力です」, 「未入力：品番 5 台」 under the column that is so.
          std::string words = trimmed(s);
          if (words.rfind("未入力：", 0) == 0) words.erase(0, std::string("未入力：").size());
          const auto open = openColumns.find(title);
          if (leftOpen(s) == 1 && open != openColumns.end() &&
              std::any_of(open->second.begin(), open->second.end(), [&](const std::string& h) { return !h.empty() && words.rfind(h, 0) == 0; }))
            continue;
          say(s, p);
        }
    }
    if (!p.sheet) continue;
    bool stamped = has(p.name, "（検討用）");
    // Lane worklist1: its labels, each as one (their lines are not read again below).
    std::multiset<std::string> read;
    const std::string place = drawingPlace(p.name);
    for (worklist::Label label : worklist::labelsOf(*p.sheet)) {
      // Lane drawfix4: 「六角ナット M12・角座金 W4.5×40（未入力のため標準の例）」 is drawn at a size and says why; what is open is the row of
      // the table that asks for it. Read whole here, or its first line alone became a row (「…（未入力のた」).
      if (standsInFor(label)) {
        for (const auto* lines : {&label.lines, &label.drawn})
          for (const std::string& line : *lines) read.insert(unspaced(line));
        continue;
      }
      if (!asLabel(label) || cells.count(label.lines.front())) continue;
      if (label.lines.size() == 1 && ofTable(label.lines.front(), sheetSubject(p.name))) continue;
      for (const std::string& line : label.lines) label.drawn.push_back(line);
      for (std::string& line : label.lines) line = withoutCount(line);
      const std::vector<worklist::Open> open = worklist::openOf(label);
      if (open.empty()) continue;
      for (const worklist::Open& o : open)
        if (label.dimension || endsIn(o.thing, "まで") || endsIn(o.thing, "内々")) {
          auto it = std::find_if(dims.begin(), dims.end(), [&](const Said& s) { return s.places.front() == place; });
          if (it == dims.end()) it = dims.insert(dims.end(), Said{{}, {place}, {}});
          addOnce(it->open.asks, worklist::openWords(o));
          addOnce(it->sheets, p.number);
        } else {
          addSaid(o, place, p.number, has(p.name, kPartialDetailTitle));
        }
      for (const std::string& line : label.drawn) read.insert(unspaced(line));
    }
    std::vector<std::string> whole = notesWhole(*p.sheet);
    for (const std::string& n : p.sheet->asideNotes) whole.push_back(oneLine(n));  // lane plainelev1: said beside the paper, to settle all the same
    for (const std::string& text : whole) {
      if (has(text, "未照査")) {
        for (const std::string& s : sentences(text))
          if (has(s, "未照査")) {
            std::string what = s;
            if (const std::size_t end = what.find("（一覧は"); end != std::string::npos) what.erase(end);
            addOnce(rowOf(unverified, "未照査", what).sheets, p.number);
          }
        continue;
      }
      if (cells.count(text) || read.count(unspaced(text))) continue;
      // Lane drawfix2: a drawing's label of what a table of the same things has open (建具の姿図 and the 建具表): the table's row,
      // with this sheet; what no table has, by the drawing's name.
      if (const std::string label = openLabel(endsIn(text, "。") ? text.substr(0, text.size() - std::string("。").size()) : text); !label.empty()) {
        const std::string subject = sheetSubject(p.name);
        std::string rest;
        bool known = has(text, "　未入力") && std::any_of(openColumns.begin(), openColumns.end(), [&](const auto& t) { return firstLetters(t.first, 2) == firstLetters(subject, 2); });
        const std::vector<std::string> segments = partsOf(label, "　");  // 「ダウンライト　天井付け　3 台　品番」
        for (const std::string& part : partsOf(segments.empty() ? label : segments.back())) {
          bool of = false;
          for (const auto& [title, columns] : openColumns)
            if (firstLetters(title, 2) == firstLetters(subject, 2) || (segments.size() > 1 && rowNames[title].count(segments.front())))
              for (const std::string& column : columns)
                if (const auto parts = partsOf(column); std::find(parts.begin(), parts.end(), part) != parts.end()) seenToo.push_back({title, column, p.number}), of = true;
          known = known || of;
          if (!of) rest += (rest.empty() ? "" : "・") + part;
        }
        if (known) {
          for (const std::string& part : partsOf(rest)) addOnce(rowOf(missing, "未入力", subject + "に書いてある項目").where, part);
          if (!rest.empty()) addOnce(rowOf(missing, "未入力", subject + "に書いてある項目").sheets, p.number);
          continue;
        }
      }
      for (const std::string& s : sentences(text)) say(s, p);
    }
    // Lanes plainplan1, plainframe1: what the drawings do not print is as open as before. Of a plan's (PlainWords.h) the words its
    // tables say are told from the tables.
    for (const std::string& text : p.sheet->leftOutWords) {
      if (plainSheet(p.name)) {
        const bool ofTables = std::any_of(p.tables.begin(), p.tables.end(), [&](const draw::Table* t) {
          return text.rfind(t->title + "：", 0) == 0 || std::any_of(t->notes.begin(), t->notes.end(), [&](const std::string& n) { return has(n, text); });
        });
        if (ofTables || cells.count(text) || read.count(unspaced(text))) continue;
      }
      for (const std::string& s : sentences(text)) {
        if (has(s, "未照査")) addOnce(rowOf(unverified, "未照査", s).sheets, p.number);
        else say(s, p);
      }
    }
    if (stamped) addOnce(rowOf(unverified, "未照査", sheetWithoutPage(p.name)).sheets, p.number);
  }
  for (const auto& [title, column, number] : seenToo)
    for (Left& l : missing)
      if (l.table == title && l.column == column) addOnce(l.sheets, number);
  for (const SpecRow& r : specRows) {
    std::vector<worklist::Open> left;
    for (const worklist::Open& o : worklist::openOfRow(r.part, r.content))
      for (const worklist::Open& atom : worklist::atoms(o)) {
        bool known = false;
        Said* thing = nullptr;
        for (Said& l : labels) {
          if (!l.detail || !l.words.empty() || std::none_of(l.places.begin(), l.places.end(), [&](const std::string& p) { return samePlace(p, r.place); })) continue;
          if (!thing && worklist::alike(l.open, atom)) thing = &l;
          if (!worklist::saidBy(atom, l.open)) continue;
          addOnce(l.sheets, r.number);
          known = true;
        }
        if (known) continue;
        if (thing) addOnce(thing->open.asks, atom.asks.front()), addOnce(thing->sheets, r.number);
        else worklist::addOpen(left, atom);
      }
    if (left.empty()) continue;
    Said s{left.front(), {r.place}, {r.number}, true};
    if (left.size() > 1) {
      // 「基礎の下（地業）：砕石など・捨てコンクリート・防湿シート」
      const bool things = std::all_of(left.begin(), left.end(), [&](const worklist::Open& o) { return o.itself && o.asks.empty() && !has(r.part, o.thing); });
      std::string words;
      for (const worklist::Open& o : left) words += (words.empty() ? "" : "・") + worklist::openWords(o);
      s.words = things ? r.part + "：" + words : words;
      s.open.thing = r.part;
      if (const auto same = std::find_if(missing.begin(), missing.end(), [&](const Left& l) { return l.what == r.part; }); things && same != missing.end()) {
        addOnce(same->sheets, r.number);  // the foundation's sheets say it
        continue;
      }
    }
    labels.push_back(std::move(s));
  }
  // What a drawing's own list has is not said again by the labels beside it.
  for (Said& l : labels) {
    if (!l.words.empty()) continue;
    worklist::Open kept{l.open.thing, {}, false};
    for (const worklist::Open& atom : worklist::atoms(l.open)) {
      const bool listed = std::any_of(lists.begin(), lists.end(), [&](const Said& list) {
        return std::find(l.places.begin(), l.places.end(), list.places.front()) != l.places.end() &&
               std::any_of(list.open.asks.begin(), list.open.asks.end(), [&](const std::string& item) { return worklist::inList(atom, item); });
      });
      if (listed) continue;
      if (atom.asks.empty()) kept.itself = true;
      else if (atom.thing != kept.thing) kept.itself = true;  // (「側板の留め方」, whole)
      else addOnce(kept.asks, atom.asks.front());
    }
    l.open = kept;
  }
  labels.erase(std::remove_if(labels.begin(), labels.end(), [](const Said& l) { return l.words.empty() && !l.open.itself && l.open.asks.empty(); }), labels.end());
  // 「上がり框の材」 on the drawing of the 上がり框 and on the entrance's: one; 「蹴込み板 溝」 and 「蹴込み板の溝（深さ）」 of one drawing too.
  for (int again = 0; again < 2; ++again)  // (what the first round put together may be another's part)
    for (Said& l : labels)
    for (Said& other : labels) {
      if (&l == &other || !l.detail || !other.detail || !l.words.empty() || !other.words.empty() || l.open.thing.empty()) continue;
      const bool near = std::any_of(l.places.begin(), l.places.end(), [&](const std::string& a) { return std::any_of(other.places.begin(), other.places.end(), [&](const std::string& b) { return samePlace(a, b); }); });
      if (l.open.thing == other.open.thing) {
        const auto its = std::find_if(l.places.begin(), l.places.end(), [&](const std::string& p) { const auto things = partsOf(p, "・"); return std::find(things.begin(), things.end(), l.open.thing) != things.end(); });
        if (its == l.places.end()) continue;
        for (const std::string& a : other.open.asks) addOnce(l.open.asks, a);
        l.open.itself = l.open.itself || other.open.itself;
        for (const std::string& p : other.places) addOnce(l.places, p);
        other.open.asks.clear(), other.open.itself = false;
      } else if (const auto ask = std::find_if(l.open.asks.begin(), l.open.asks.end(), [&](const std::string& a) { return l.open.thing + "の" + a == other.open.thing; }); near && ask != l.open.asks.end()) {
        l.open.asks.erase(ask);
        other.open.itself = true;
      } else {
        continue;
      }
      for (const std::string& s : (l.open.thing == other.open.thing ? other : l).sheets) addOnce((l.open.thing == other.open.thing ? l : other).sheets, s);
    }
  labels.erase(std::remove_if(labels.begin(), labels.end(), [](const Said& l) { return l.words.empty() && !l.open.itself && l.open.asks.empty(); }), labels.end());
  const auto numberAt = [&](const std::string& number) {
    return std::find_if(papers.begin(), papers.end(), [&](const WorkPaper& p) { return p.number == number; }) - papers.begin();
  };
  for (auto* all : {&labels, &dims, &lists})
    for (const Said& s : *all) {
      std::string words = !s.words.empty() ? s.words : worklist::openWords(s.open);
      if (all == &dims) words = s.open.asks.size() == 1 ? words + "の寸法" : "図の寸法：" + words;
      Left l{"未入力", words, {}, {}, {}, s.sheets, s.places, s.open.thing};
      const auto place = std::find_if(missing.begin(), missing.end(), [&](const Left& o) { return !o.sheets.empty() && numberAt(o.sheets.front()) > numberAt(s.sheets.front()); });
      missing.insert(place, std::move(l));
    }
  // 「防湿シート 未入力」 beside a drawing whose note has it among its things (「基礎の下（地業）：砕石など 未入力、…」).
  std::vector<Left> kept;
  std::copy_if(missing.begin(), missing.end(), std::back_inserter(kept), [&](const Left& l) {
    const std::string thing = l.thing.empty() ? l.what.substr(0, l.what.find(' ')) : l.thing;
    if (!l.table.empty() || !l.where.empty() || thing.size() < 9 || (l.thing.empty() && thing.size() == l.what.size())) return true;
    return std::none_of(missing.begin(), missing.end(), [&](const Left& o) {
      return &o != &l && o.table.empty() && std::any_of(o.where.begin(), o.where.end(), [&](const std::string& w) { return has(w, thing + " "); }) &&
             std::all_of(l.sheets.begin(), l.sheets.end(), [&](const std::string& s) { return std::find(o.sheets.begin(), o.sheets.end(), s) != o.sheets.end(); });
    });
  });
  missing = std::move(kept);
  // Lane drawfix2: each of the fits with the sheets it is read on: its table's, else those of its kind (a plan made shorter says
  // it in other words), so no row is without one.
  for (const SiteFit& f : fits)
    for (const std::string& what : rowsOf(f)) {
      Left& l = rowOf(check, "要確認", what);
      for (const WorkPaper& p : papers)
        if (!f.table.empty() && std::any_of(p.tables.begin(), p.tables.end(), [&](const draw::Table* t) { return sheetWithoutPage(t->title).rfind(f.table, 0) == 0; }))
          addOnce(l.sheets, p.number);
      if (!l.sheets.empty()) continue;
      for (const WorkPaper& p : papers)
        if (siteFitBelongs(f, p.name)) addOnce(l.sheets, p.number);
    }
  // Lane drawpolish3: what a drawing's note says of a thing by its name is not said again as one of a table's rows
  // (「小屋組の振れ止め（令第46条第3項）」 by the 小屋伏図 and in the 仕様表): the table's sheets with it.
  for (auto* group : {&check, &missing}) {
    for (Left& said : *group) {
      if (!said.table.empty()) continue;
      for (Left& rows : *group) {
        if (rows.table.empty()) continue;
        const auto same = std::find(rows.where.begin(), rows.where.end(), shortName(said.what));
        if (same == rows.where.end()) continue;
        rows.where.erase(same);
        for (const std::string& s : rows.sheets) addOnce(said.sheets, s);
        if (rows.where.empty()) rows.state.clear();  // nothing else in it
      }
    }
    group->erase(std::remove_if(group->begin(), group->end(), [](const Left& l) { return l.state.empty(); }), group->end());
  }
  // Lane jointdraw1: one decision, one row, however the drawings say it.
  {
    // The form of the joints (the plans', the details').
    Left* form = nullptr;
    std::string said;
    for (Left& l : missing) {
      if (!l.table.empty() || !(has(l.what, "継手") || has(l.what, "仕口")) || !has(l.what, "の形")) continue;
      said += l.what;
      if (!form) form = &l;
      else {
        for (const std::string& s : l.sheets) addOnce(form->sheets, s);
        for (const std::string& s : l.here) addOnce(form->here, s);
        l.state.clear();
      }
    }
    if (form) {
      form->what = "継手・仕口の形（構造の仕様「継手・仕口の構造方法」）", form->where.clear();
      for (const char* also : {"上木と下木の別", "継手の製品", "大入れの寸法", "梁端の金物の高さの位置"})
        if (has(said, also)) addOnce(form->where, also);
    }
    // What lies under the foundation: the section's names of the layers, and its note on them.
    const auto ground = std::find_if(missing.begin(), missing.end(), [](const Left& l) { return l.what == "基礎の下（地業）"; });
    if (ground != missing.end())
      for (Left& l : missing)
        for (const std::string layer : {"捨てコンクリート", "砕石など", "防湿シート"}) {
          if (!l.table.empty() || (l.what != layer && l.what != layer + "の厚さ" && l.what != layer + " 未入力" && l.what != layer + " 厚さ 未入力")) continue;
          if (std::none_of(ground->where.begin(), ground->where.end(), [&](const std::string& w) { return has(w, layer); })) {
            const std::string open = layer + " 未入力";
            if (ground->where.empty()) ground->where.push_back(open);
            else ground->where.back() += "、" + open;
          }
          for (const std::string& s : l.sheets) addOnce(ground->sheets, s);
          l.state.clear();
        }
    missing.erase(std::remove_if(missing.begin(), missing.end(), [](const Left& l) { return l.state.empty(); }), missing.end());
  }
  if (open)  // lane stdspec1
    for (const Left& l : missing) open->push_back({l.what, l.table, l.column, l.where, l.sheets});
  // A table's columns open in the very same rows are one line (仕上げ表の「床の下地・巾木・壁の下地」).
  for (auto* group : {&check, &missing})
    for (std::size_t i = 0; i < group->size(); ++i) {
      Left& l = (*group)[i];
      if (l.table.empty() || l.column.empty()) continue;
      std::string columns = l.column;
      for (std::size_t k = i + 1; k < group->size();) {
        const Left& other = (*group)[k];
        if (other.table == l.table && !other.column.empty() && other.where == l.where && other.sheets == l.sheets) {
          columns += "・" + other.column;
          group->erase(group->begin() + static_cast<std::ptrdiff_t>(k));
        } else {
          ++k;
        }
      }
      l.what = l.table + "の「" + columns + "」";
    }
  const auto at = [&](const std::string& number) {
    return std::find_if(papers.begin(), papers.end(), [&](const WorkPaper& p) { return p.number == number; }) - papers.begin();
  };
  for (auto* group : {&unverified, &check, &missing})  // in the set's order
    for (Left& l : *group) std::stable_sort(l.sheets.begin(), l.sheets.end(), [&](const std::string& a, const std::string& b) { return at(a) < at(b); });
  draw::Table t;
  t.title = kBeforeWorkTitle;
  t.headers = {"状態", "何が", "どれ・どこ", "書いてある図"};
  t.keyColumns = 2;
  for (auto* group : {&unverified, &check, &missing})
    for (Left& l : *group)
      for (std::string& w : l.where) {  // lane worklist1: 「砕石など 未入力、捨てコンクリート 未入力」: the row's own state, not after each
        const std::vector<std::string> parts = partsOf(w, "、");
        const std::string open = " 未入力";
        if (l.state != "未入力" || !std::all_of(parts.begin(), parts.end(), [&](const std::string& p) { return endsIn(p, open) && p.size() > open.size(); })) continue;
        w.clear();
        for (const std::string& p : parts) w += (w.empty() ? "" : "・") + p.substr(0, p.size() - open.size());
      }
  for (const auto* group : {&unverified, &check, &missing})
    for (const Left& l : *group)
      t.rows.push_back({l.state, l.what, !l.where.empty() ? joined(l.where, 10) : l.here.empty() ? "―" : joined(l.here, 4), l.sheets.empty() ? "―" : joined(l.sheets, 8)});
  if (t.rows.empty()) return t;
  t.notes = {"この一式の図に「未照査」「要確認」「未入力」と書いてある事を、ここに集めました。着工（発注・加工）の前に、設計者と決めてから使います。",
             "図に書いてある事だけの一覧です。ここに無い事が、確かめ済みという意味ではありません。構造の安全や法令への適合の判定でもありません。"};
  return t;
}

std::vector<std::string> sheetsNotMade(const Document& document, const std::vector<std::string>& sheets) {
  const auto there = [&](const char* name) {
    return std::any_of(sheets.begin(), sheets.end(), [&](const std::string& s) { return has(s, name); });
  };
  std::vector<std::string> out;
  if (!there("電灯・コンセント図"))
    out.push_back(lightDevicesIn(document).empty() ? "電灯・コンセント図＝照明・スイッチ・コンセントが未入力（「照明・電気」のボタンで置くと作ります。「家の全部の室に案を置く」なら、室の種類からの案で始められます）"
                                                   : "電灯・コンセント図＝階の平面図が無い");
  if (!there("換気・空調図"))  // lane refcompare5
    out.push_back(hasAirDevices(document) ? "換気・空調図＝階の平面図が無い" : "換気・空調図＝給気口・換気扇・レンジフード・エアコンが未入力");
  if (!there("設備図"))
    out.push_back("給排水衛生・電気設備図＝衛生器具・設備の器具が未入力");
  else if (serviceRunsIn(document).empty())
    out.push_back("給排水の配管の経路＝未入力（設備図は器具の位置と排水の行き先だけです）");
  if (!hasExteriorPlan(document)) out.push_back("外構図＝外構（塀・舗装・雨水の行き先など）が未入力");
  return out;
}
}  // namespace sbr::doc
