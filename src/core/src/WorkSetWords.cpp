// Lane sitefix3 (docs/lanes/sitefix3.md): the construction set's words. See WorkSetWords.h.
#include "sbr/doc/WorkSetWords.h"

#include <algorithm>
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
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"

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
    ++products[o.mark][joineryProduct(document, o)];  // lane drawreview5: as the 建具の姿図 says it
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
  // Lane refcompare4: where each is and its glass, after the 品番 (the 建具の姿図 has them drawn).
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
  table.notes.push_back("室：外の建具はその室、内の建具は両側の室。姿と開き方は「建具の姿図」。");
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
// A sheet's words, a note's lines (「注5　…」 and those set in under it) as one, without its number.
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
    } else {
      out.push_back(trimmed(text));
      note = false;
    }
  }
  return out;
}
std::string sheetWithoutPage(std::string name) {  // 「建具表（1/2）」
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
};
void addOnce(std::vector<std::string>& to, const std::string& s) {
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
  std::string out;
  for (std::size_t i = 0; i < all.size() && i < most; ++i) out += (i ? "・" : "") + all[i];
  if (all.size() > most) out += " ほか " + std::to_string(all.size() - most);
  return out;
}
}  // namespace

draw::Table beforeWorkTable(const std::vector<WorkPaper>& papers, const std::vector<SiteFit>& fits) {
  std::vector<Left> unverified, check, missing;
  const auto rowOf = [](std::vector<Left>& in, const std::string& state, const std::string& what) -> Left& {
    for (Left& l : in)
      if (l.what == what || unspaced(l.what) == unspaced(what)) return l;
    in.push_back({state, what, {}, {}, {}, {}});
    return in.back();
  };
  for (const SiteFit& f : fits) rowOf(check, "要確認", f.text);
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
      if (has(close, unspaced(f.text)) || sameInsulation(f.text)) addOnce(rowOf(check, "要確認", f.text).sheets, p.number), fit = true;
    if (fit) return;
    // The fits in short on the 断面詳細図 (SiteFit.cpp siteFitNotes): their whole words are rows already. Lane houses3 (家 B-5):
    // what else does not fit as drawn (WorkMarks.cpp: a beam's end on nothing, a 窓台 in the 土台 ...) was dropped with them.
    if (const std::string head = "要確認（このままでは納まりません）："; trimmed(sentence).rfind(head, 0) == 0) {
      const std::string rest = trimmed(sentence).substr(head.size());
      if (rest == "床の厚さ" || rest == "充填断熱の厚さ" || rest == "床の厚さ・充填断熱の厚さ") return;
    }
    // What the words mean, not something left.
    for (const char* meaning : {"未入力のある行", "未入力：値を", "空欄は", "（未入力は", "未入力の物", "要確認、", "時は要確認", "要確認）", "未入力＝"})
      if (has(sentence, meaning)) return;
    const int what = leftOpen(sentence);
    if (!what) return;
    std::string words = trimmed(sentence);
    if (words.rfind("未入力（図に", 0) == 0) return;  // what goes with the words above it
    if (has(words, "CH=")) return;                 // a room's line on a drawing: its finishes are in the 仕上げ表's rows
    for (const char* head : {"要確認（このままでは納まりません）：", "要確認：", "注：", "※", "未入力："})
      if (words.rfind(head, 0) == 0) words.erase(0, std::string(head).size());
    if (words.empty() || words == "未入力" || words == "要確認") return;  // lane houses3 (家 B-14): it does not say of what
    // 「何が：どれ」 in its two columns.
    std::string where;
    const std::string undecided = "（有るか無いかが決まっていません）", colon = "：";
    if (const std::size_t at = words.find(undecided); at != std::string::npos) {
      words.erase(at, undecided.size());
      if (words.rfind("未入力：", 0) == 0) words.erase(0, std::string("未入力：").size());
      where = words, words = "有るか無いかが決まっていない物";
    } else if (const std::size_t c = words.find(colon); c != std::string::npos && c >= 9 && c <= 90 && !leftOpen(words.substr(0, c))) {
      where = words.substr(c + colon.size()), words.erase(c);
      if (where == "未入力" || where == "要確認") where.clear();
      for (const char* head : {"要確認：", "未入力："})  // lane drawpolish3: the row's own state
        if (where.rfind(head, 0) == 0) where.erase(0, std::string(head).size());
    }
    Left& l = rowOf(what & 1 ? missing : check, what & 1 ? "未入力" : "要確認", words);
    addOnce(l.where, where);
    addOnce(l.sheets, p.number);
  };
  for (const WorkPaper& p : papers) {
    std::set<std::string> cells;  // of its tables: read by their rows, not as words again
    for (const draw::Table* t : p.tables) {
      const std::string title = sheetWithoutPage(t->title);
      for (const auto& h : t->headers) cells.insert(oneLine(h));
      for (const auto& note : t->notes) cells.insert(oneLine(note));
      for (const auto& row : t->rows) {
        for (const SiteFit& f : fits)  // lane codereview15
          if (!f.table.empty() && f.table == title && !row.empty() && oneLine(row[0]) == f.row) addOnce(rowOf(check, "要確認", f.text).sheets, p.number);
        // The row by the last of its key cells (区分 is not one: the next names it).
        const std::size_t keys = std::max<std::size_t>(!t->headers.empty() && t->headers[0] == "区分" ? 2 : 1, t->keyColumns);
        std::string label;
        for (std::size_t c = 0; c < row.size() && c < keys; ++c)
          if (const std::string cell = oneLine(row[c]); !cell.empty() && cell != "―" && cell != "—" && !leftOpen(cell)) label = shortName(cell);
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
          addOnce(l.where, label);
          addOnce(l.sheets, p.number);
        }
      }
      for (const std::string& note : tableNotesWhole(*t))
        for (const std::string& s : sentences(note)) say(s, p);
    }
    if (!p.sheet) continue;
    bool stamped = has(p.name, "（検討用）");
    for (const std::string& text : notesWhole(*p.sheet)) {
      if (has(text, "未照査")) {
        for (const std::string& s : sentences(text))
          if (has(s, "未照査")) {
            std::string what = s;
            if (const std::size_t end = what.find("（一覧は"); end != std::string::npos) what.erase(end);
            addOnce(rowOf(unverified, "未照査", what).sheets, p.number);
          }
        continue;
      }
      if (cells.count(text)) continue;
      for (const std::string& s : sentences(text)) say(s, p);
    }
    if (stamped) addOnce(rowOf(unverified, "未照査", sheetWithoutPage(p.name)).sheets, p.number);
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
        if (l.what == "捨てコンクリート 厚さ 未入力" || l.what == "砕石など 厚さ 未入力" || l.what == "防湿シート 未入力") {
          for (const std::string& s : l.sheets) addOnce(ground->sheets, s);
          l.state.clear();
        }
    missing.erase(std::remove_if(missing.begin(), missing.end(), [](const Left& l) { return l.state.empty(); }), missing.end());
  }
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
  draw::Table t;
  t.title = kBeforeWorkTitle;
  t.headers = {"状態", "何が", "どれ・どこ", "書いてある図"};
  t.keyColumns = 2;
  for (const auto* group : {&unverified, &check, &missing})
    for (const Left& l : *group)
      t.rows.push_back({l.state, l.what, l.where.empty() ? "―" : joined(l.where, 10), l.sheets.empty() ? "―" : joined(l.sheets, 8)});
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
