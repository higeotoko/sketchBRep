// Lane plainset1. See PlainSet.h.
#include "sbr/doc/PlainSet.h"

#include <algorithm>
#include <cstdio>
#include <set>

namespace sbr::doc {
namespace {

bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
bool endsWith(const std::string& s, const std::string& tail) {
  return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

struct Rule {
  const char* words;  // in the sheet's name
  char discipline;
  int order;
  const char* group;
};

// The first rule whose words are in the name. The order the owner asked for (2027-01): 概要・案内図・配置・求積・仕上表・平面・立面・
// 断面・矩計・建具・省エネ, the services, then the structure: 特記・標準, 基礎, 土台, 耐力壁, 上の伏図, 軸組, リスト, 計算.
const Rule kRules[] = {
    {"確認申請書", 'F', 10, ""},
    {"建築計画概要書", 'F', 20, ""},
    // 設備 (before 平面図 and 仕様)
    {"設備図", 'M', 10, ""},
    {"電灯・コンセント図", 'M', 15, ""},
    {"照明・コンセント・空調 器具表", 'M', 16, "M"},
    {"配管設備の系統図", 'M', 20, ""},
    {"電気設備の構造詳細図", 'M', 21, ""},
    {"機器表", 'M', 30, "M"},
    {"配管設備の使用材料表", 'M', 31, "M"},
    {"配管設備の仕様書", 'M', 32, "M"},
    {"容量及び傾斜の計算書", 'M', 33, "M"},
    {"浄化槽", 'M', 34, "M"},
    {"配管設備", 'M', 35, "M"},
    {"電気設備", 'M', 36, "M"},
    // 構造
    {"構造詳細図（仕様）", 'S', 13, "S"},
    {"仕様表（建築基準法関係）", 'S', 12, "S"},
    {"断熱仕様表", 'A', 221, "E"},
    {"開口部仕様表", 'A', 161, "D"},
    {"耐力壁仕様一覧", 'S', 55, "S"},
    {"杭の仕様表", 'S', 24, "S"},
    {"外構", 'A', 31, ""},
    {"仕様表", 'S', 11, "S"},
    {"使用構造材料", 'S', 14, "S"},
    {"基礎・地盤", 'S', 20, "S"},
    {"基礎の配筋表", 'S', 21, "S"},
    {"人通口の照合表", 'S', 22, "S"},
    {"杭", 'S', 24, ""},
    {"外壁・軒先の断面", 'A', 151, ""},
    {"柱の小径", 'S', 97, "S"},
    {"柱脚・柱頭の仕口", 'S', 81, ""},
    {"筋かい・継手", 'S', 82, ""},
    {"小屋組の仕口", 'S', 83, ""},
    {"鉄筋の一覧", 'S', 29, "S"},
    {"基礎を貫くスリーブ", 'S', 31, "S"},
    {"基礎・土台伏図", 'S', 30, ""},
    {"基礎伏図", 'S', 30, ""},
    {"土台伏図", 'S', 32, ""},
    {"1階床伏図", 'S', 33, ""},
    {"耐力壁配置図", 'S', 50, ""},
    {"四分割図", 'S', 52, ""},  // lane plainframe1's
    {"柱頭柱脚金物算定平面図", 'S', 53, ""},
    {"使用金物一覧", 'S', 56, "S"},
    {"屋根伏図", 'A', 105, ""},
    {"天井伏図", 'A', 104, ""},
    {"床伏図", 'S', 60, ""},
    {"小屋伏図", 'S', 61, ""},
    {"下屋伏図", 'S', 61, ""},
    {"登り梁", 'S', 62, "S"},
    {"軸組図", 'S', 70, ""},
    {"部材符号表", 'S', 72, "S"},
    {"接合金物の一覧", 'S', 57, "S"},
    {"構造詳細図（", 'S', 25, ""},  // the foundation's sections, its 人通口
    {"見付面積", 'S', 90, ""},
    {"壁量計算表", 'S', 91, "S"},
    {"存在壁量", 'S', 92, "S"},
    {"四分割", 'S', 94, "S"},
    {"耐力壁の一覧", 'S', 93, "S"},
    {"柱頭柱脚金物算定表", 'S', 95, "S"},
    {"横架材の検討表", 'S', 98, "S"},
    {"構造詳細図", 'S', 84, ""},
    // 意匠
    {"計画概要", 'A', 10, "A1"},
    {"その他の申請・届出", 'A', 12, "A1"},
    {"地区計画の照合表", 'A', 13, "A1"},
    {"面積の表", 'A', 11, "A1"},
    {"小屋裏物置の扱い", 'A', 14, "A1"},
    {"軽微な変更", 'A', 15, "A1"},
    {"変更の一覧", 'A', 15, "A1"},
    {"付近見取図", 'A', 20, ""},
    {"地盤面算出表", 'A', 35, ""},
    {"接地外周の高さ", 'A', 36, ""},
    {"敷地面積求積図", 'A', 40, ""},
    {"床面積求積図", 'A', 41, ""},
    {"建築面積求積図", 'A', 42, ""},
    {"求積", 'A', 43, ""},
    {"室の表", 'A', 50, "A2"},
    {"仕上げ表", 'A', 51, "A2"},
    {"外部仕上表", 'A', 52, "A2"},
    {"種類の表", 'A', 53, "A2"},
    {"層の数量", 'A', 54, "A2"},
    {"使用建築材料表", 'A', 55, "A2"},
    {"内装の仕上げ", 'A', 56, "A2"},
    {"配置図", 'A', 30, ""},
    {"断熱範囲図", 'A', 220, ""},
    {"平面図", 'A', 100, ""},
    {"立面図", 'A', 110, ""},
    {"高さ制限", 'A', 130, ""},
    {"道路斜線", 'A', 131, ""},
    {"展開図", 'A', 155, ""},
    {"断面図", 'A', 120, ""},
    {"矩計図", 'A', 150, ""},
    {"外壁・屋根の構成", 'A', 152, "D"},
    {"建具表", 'A', 160, "D"},
    {"延焼確認", 'A', 162, "D"},
    {"防火区画", 'A', 163, "D"},
    {"採光・換気", 'A', 170, "V"},
    {"換気経路", 'A', 171, "V"},
    {"必要換気量", 'A', 172, "V"},
    {"換気", 'A', 173, "V"},
    {"ホルムアルデヒド", 'A', 174, "V"},
    {"省エネ仕様の表", 'A', 222, "E"},
    {"省エネ基準", 'A', 223, "E"},
    {"省エネ", 'A', 224, "E"},
    {"外皮", 'A', 225, "E"},
    {"床面積の区分", 'A', 226, "E"},
};

// A digit's storey 「1FL」 at `at`: its length, or 0.
std::size_t storeyAt(const std::string& s, std::size_t at) {
  std::size_t k = at;
  while (k < s.size() && s[k] >= '0' && s[k] <= '9') ++k;
  if (k == at || k - at > 2 || s.compare(k, 2, "FL") != 0) return 0;
  if (at > 0 && (std::isalnum(static_cast<unsigned char>(s[at - 1])) || s[at - 1] == '-' || s[at - 1] == '.')) return 0;
  return k + 2 - at;
}

// The last character before `at` (UTF-8), empty at the start.
std::string before(const std::string& s, std::size_t at) {
  if (at == 0) return {};
  std::size_t k = at - 1;
  while (k > 0 && (static_cast<unsigned char>(s[k]) & 0xC0) == 0x80) --k;
  return s.substr(k, at - k);
}
bool kanji(const std::string& c) {
  return c.size() == 3 && static_cast<unsigned char>(c[0]) >= 0xE4 && static_cast<unsigned char>(c[0]) <= 0xE9;
}

std::vector<std::string> sentencesOf(const std::string& note) {
  std::vector<std::string> out;
  const std::string stop = "。";
  std::string one;
  int depth = 0;  // a 。 inside brackets does not end it
  for (std::size_t i = 0; i < note.size();) {
    if (note.compare(i, 3, "（") == 0) ++depth;
    if (note.compare(i, 3, "）") == 0 && depth > 0) --depth;
    const std::size_t n = (static_cast<unsigned char>(note[i]) >= 0xF0) ? 4 : (static_cast<unsigned char>(note[i]) >= 0xE0) ? 3
                          : (static_cast<unsigned char>(note[i]) >= 0xC0) ? 2 : 1;
    const std::string c = note.substr(i, n);
    i += n;
    one += c;
    if ((c == stop && depth == 0) || c == "\n") {
      out.push_back(one);
      one.clear();
    }
  }
  if (!one.empty()) out.push_back(one);
  return out;
}

// The brackets that hold a source's address or the day it was read, taken out of a sentence.
std::string withoutSources(std::string s) {
  for (std::size_t open = s.find("（"); open != std::string::npos;) {
    int depth = 0;
    std::size_t close = std::string::npos;
    for (std::size_t k = open; k + 3 <= s.size(); ++k) {
      if (s.compare(k, 3, "（") == 0) ++depth;
      if (s.compare(k, 3, "）") == 0 && --depth == 0) {
        close = k;
        break;
      }
    }
    if (close == std::string::npos) break;
    const std::string inside = s.substr(open, close - open);
    if (has(inside, "http") || has(inside, "e-Gov") || has(inside, "取得") || has(inside, "読んだ") || has(inside, "本文で確認")) s.erase(open, close + 3 - open);
    else open += 3;
    open = s.find("（", open);
  }
  return s;
}

std::vector<std::string> figuresIn(const std::string& s) {
  std::vector<std::string> out;
  for (std::size_t i = 0; i < s.size();) {
    if (s[i] < '0' || s[i] > '9') {
      ++i;
      continue;
    }
    std::string one;
    while (i < s.size() && ((s[i] >= '0' && s[i] <= '9') || s[i] == '.' || (s[i] == ',' && i + 1 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '9'))) {
      if (s[i] != ',') one += s[i];
      ++i;
    }
    while (!one.empty() && one.back() == '.') one.pop_back();
    out.push_back(one);
  }
  return out;
}
bool sameFigures(const std::string& cell, const std::string& row) {
  const auto there = figuresIn(row);
  for (const std::string& f : figuresIn(cell))
    if (std::find(there.begin(), there.end(), f) == there.end()) return false;
  return true;
}
std::string joinedRow(const std::vector<std::string>& row) {
  std::string out;
  for (const std::string& c : row) out += c + "\x1f";
  return out;
}
std::string withoutLines(std::string s) {
  s.erase(std::remove(s.begin(), s.end(), '\n'), s.end());
  return s;
}

}  // namespace

PlainSheet plainSheet(const std::string& name) {
  for (const Rule& r : kRules)
    if (has(name, r.words)) {
      const int base = r.discipline == 'F' ? 0 : r.discipline == 'A' ? 1000 : r.discipline == 'M' ? 2000 : 3000;
      return {r.discipline, base + r.order, r.group};
    }
  return {'A', 1000 + 300, ""};
}

std::vector<std::string> plainNumbers(const std::vector<std::string>& names, const std::string& prefix) {
  std::vector<std::string> out;
  int f = 0, a = 1, m = 0, s = 0;  // the 意匠's from 02 (00 the cover, 01 the list)
  for (const std::string& name : names) {
    const char d = plainSheet(name).discipline;
    char text[16];
    std::snprintf(text, sizeof text, "%02d", d == 'F' ? ++f : d == 'M' ? ++m : d == 'S' ? ++s : ++a);
    out.push_back((d == 'F' ? std::string("申-") : d == 'M' ? std::string("M-") : d == 'S' ? std::string("S-") : prefix) + text);
  }
  return out;
}

std::string shownSheetWords(const std::string& text) {
  if (text.size() < 9) return text;
  std::string out = text;
  // The storey's floor level in a drawing's name: 「1FL 平面図」「2FL 床面積求積図」「断熱範囲図（1FL）」.
  if (has(out, "FL")) {
    static const char* const drawings[] = {"平面図", "床面積求積図", "給排水", "電灯", "天井伏図", "平面詳細図", "展開図", "建具キープラン", "設備図", "換気・空調図"};
    static const char* const bracketed[] = {"断熱範囲図（", "天井仕上表（", "天井の器具表（", "建具キープラン（", "部分詳細図（"};
    for (std::size_t i = 0; i < out.size(); ++i) {
      const std::size_t n = storeyAt(out, i);
      if (n == 0) continue;
      const std::string storey = out.substr(i, n - 2) + "階";
      const std::size_t after = i + n;
      bool named = false;
      if (after < out.size() && out[after] == ' ')
        for (const char* d : drawings)
          if (out.compare(after + 1, std::string(d).size(), d) == 0) {
            out.replace(i, n + 1, storey);
            named = true;
            break;
          }
      if (!named)
        for (const char* d : bracketed) {
          const std::string head = d;
          if (i >= head.size() && out.compare(i - head.size(), head.size(), head) == 0) {
            out.replace(i, n, storey);
            break;
          }
        }
    }
  }
  struct Name {
    const char* from;
    const char* to;
  };
  static const Name names[] = {
      {"地盤面算出表（図）", "地盤面算定図"},
      {"接地外周の高さ（参考）", "接地外周の高さ"},
      {"地盤面算出表", "地盤面算定表"},  // 施行規則 第1条の3 表一（ろ）「地盤面算定表」
      {"必要換気量の計算（全体）", "必要換気量計算表"},
      {"構造詳細図（柱の小径・有効細長比）", "柱の小径・有効細長比の計算表"},
      {"構造詳細図（仕様）", "各部の構造方法"},
      {"四分割（側端部分）", "四分割法の計算表"},
      {"外壁・軒裏・開口部の延焼確認", "外壁・軒裏・開口部の防火構造"},
      {"省エネ仕様の表", "省エネ仕様表"},
      {"小屋裏物置の扱い", "小屋裏物置の面積"},
      {"換気経路の表", "換気経路表"},
      {"接合金物の一覧", "接合金物一覧表"},
      {"耐力壁の一覧", "耐力壁一覧表"},
      {"使用金物一覧", "使用金物一覧表"},
      {"耐力壁仕様一覧", "耐力壁仕様一覧表"},
      {"存在壁量の算定", "存在壁量計算表"},
      {"種類の表", "屋根・壁・床の種類"},
      {"面積の表", "面積表"},
      {"室の表", "室面積表"},
      {"仕上げ表", "内部仕上表"},
  };
  for (const Name& n : names) {
    const std::string from = n.from, to = n.to;
    for (std::size_t at = out.find(from); at != std::string::npos; at = out.find(from, at)) {
      // a word of its own: not the end of a longer one (室内仕上げ表: the rules' word)
      const std::string last = before(out, at);
      const bool already = to.size() > from.size() && to.rfind(from, 0) == 0 && out.compare(at, to.size(), to) == 0;
      if (kanji(last) || last == "の" || already) {
        at += from.size();
        continue;
      }
      out.replace(at, from.size(), to);
      at += to.size();
    }
  }
  return out;
}

std::string sharedSheetTitle(const std::vector<std::string>& names) {
  if (names.empty()) return {};
  std::vector<std::string> shown;
  for (const std::string& n : names) shown.push_back(shownSheetWords(n));
  if (shown.size() == 1) return shown.front();
  const auto joined = [](const std::vector<std::string>& list) {
    std::string out;
    for (const std::string& s : list) out += (out.empty() ? "" : "・") + s;
    return out;
  };
  // 「南立面図」…: 「立面図（南・東・北・西）」; 「A-A 断面図」…: 「断面図（A-A・B-B）」
  for (const std::string kind : {"立面図", "断面図", "床面積求積図"}) {
    std::vector<std::string> of;
    for (const std::string& s : shown)
      if (endsWith(s, kind)) {
        std::string one = s.substr(0, s.size() - kind.size());
        while (!one.empty() && one.back() == ' ') one.pop_back();
        if (!one.empty()) of.push_back(one);
      }
    if (of.size() == shown.size()) return kind + "（" + joined(of) + "）";
    if (kind == "床面積求積図" && of.size() >= 2) {  // with the 建築面積求積図
      std::string rest;
      for (const std::string& s : shown)
        if (!endsWith(s, kind)) rest += "・" + s;
      return kind + "（" + joined(of) + "）" + rest;
    }
  }
  // 「耐力壁配置図（1階）」「耐力壁配置図（2階）」: 「耐力壁配置図（1階・2階）」
  const std::string open = "（", close = "）";
  std::vector<std::string> of;
  std::string base;
  for (const std::string& s : shown) {
    const std::size_t at = s.find(open);
    if (at == std::string::npos || at == 0 || !endsWith(s, close) || (!base.empty() && s.substr(0, at) != base)) return joined(shown);
    base = s.substr(0, at);
    of.push_back(s.substr(at + open.size(), s.size() - at - open.size() - close.size()));
  }
  return base + open + joined(of) + close;
}

std::string undecidedWords(const std::string& text) {
  if (!has(text, "未入力") && !has(text, "要確認")) return text;
  // The states alone, or at the head of a cell with why in brackets: 「未入力（屋根の構成）」「要確認：…」.
  std::string out = text;
  for (const std::string word : {"未入力", "要確認"}) {
    for (std::size_t at = out.find(word); at != std::string::npos; at = out.find(word, at)) {
      std::size_t end = at + word.size();
      if (out.compare(end, 3, "（") == 0)  // where to enter it
        if (const std::size_t close = out.find("）", end); close != std::string::npos) end = close + 3;
      out.replace(at, end - at, "未定");
      at += std::string("未定").size();
    }
  }
  return out;
}

void plainNotes(std::vector<std::string>& notes, std::vector<std::string>& leftOutWords) {
  // The program's own words: where it read a thing, what it did not do, what to do on the screen.
  static const char* const own[] = {"http",     "e-Gov",   "取得",     "モデル",     "アプリ",     "このソフト", "未評価",   "未入力",
                                    "要確認",   "入力",    "判定",     "照合",       "確認します", "確かめ",     "丸め",     "画面",
                                    "作成例",   "記入例",  "マニュアル", "書き出",   "描いて",     "描き",       "ここでは", "読み",
                                    "登録",     "出典",    "未照査",   "の表のとおり", "この表は",   "この表に",   "この図は", "参考",
                                    "扱いにし", "室名だけを書いた", "書く場所が無い", "配置図に描く", "ペンの設定", "読んだ",     "取った",     "本文で確認", "選びます", "選ぶ",     "見ていない", "見ていません", "数えた",   "拾い",     "再計算"};
  static const char* const open[] = {"未評価", "未入力", "要確認", "納まりません", "納まらない", "未照査"};
  std::vector<std::string> kept;
  // The full name of a source's edition: once is the 取扱基準's own business, not the drawing's.
  static const std::string edition = "（令和7年4月1日版・同年12月1日一部改訂。横浜市の取扱基準集が案内）";
  for (const std::string& given : notes) {
    std::string note = given, left;
    for (std::size_t at = note.find(edition); at != std::string::npos; at = note.find(edition)) note.erase(at, edition.size());
    for (const std::string& sentence : sentencesOf(note)) {
      const std::string s = withoutSources(sentence);
      // (and a whole sentence said to the reader, です・ます: a drawing's notes are not written so)
      std::string end = s;
      while (!end.empty() && (end.back() == '\n' || end.back() == ' ')) end.pop_back();
      if (endsWith(end, "。")) end.resize(end.size() - 3);
      const bool said = endsWith(end, "です") || endsWith(end, "ます") || endsWith(end, "ません") || endsWith(end, "でした") || endsWith(end, "ました");
      const bool mine = said || std::any_of(std::begin(own), std::end(own), [&](const char* w) { return has(s, w); });
      if (!mine) {
        left += s;
        continue;
      }
      if (std::any_of(std::begin(open), std::end(open), [&](const char* w) { return has(s, w); })) {
        std::string told = s;
        while (!told.empty() && (told.back() == '\n' || told.back() == ' ')) told.pop_back();
        if (std::find(leftOutWords.begin(), leftOutWords.end(), told) == leftOutWords.end()) leftOutWords.push_back(told);
      }
    }
    while (!left.empty() && (left.back() == '\n' || left.back() == ' ')) left.pop_back();
    if (!left.empty() && left != "。") kept.push_back(left);
  }
  notes = std::move(kept);
}

namespace {
// A column left off; what it says is still open goes to the office's paper, with the row's own name.
void withoutColumn(draw::Table& table, std::size_t c) {
  for (auto& row : table.rows) {
    if (c >= row.size()) continue;
    const std::string cell = withoutLines(row[c]);
    if (has(cell, "未入力") || has(cell, "要確認") || has(cell, "未評価"))
      table.leftOutWords.push_back(table.title + "　" + withoutLines(row[0]) + "：" + cell);
    row.erase(row.begin() + static_cast<std::ptrdiff_t>(c));
  }
  table.headers.erase(table.headers.begin() + static_cast<std::ptrdiff_t>(c));
}
std::size_t columnOf(const draw::Table& table, const std::string& head) {
  return static_cast<std::size_t>(std::find(table.headers.begin(), table.headers.end(), head) - table.headers.begin());
}
// The 面積表 of the application: what the forms give, one figure a row; how the floors were measured is on the 求積図.
void areasAlone(draw::Table& table) {
  const std::size_t last = columnOf(table, "法の床面積");
  if (last == table.headers.size() || last == 0) return;
  std::vector<std::vector<std::string>> rows;
  for (const auto& row : table.rows) {
    if (row.size() <= last) return;
    std::string name = row[0];
    if (const std::size_t n = storeyAt(name, 0); n == name.size() && n > 0) name = name.substr(0, n - 2) + "階床面積";
    rows.push_back({name, row[last]});
  }
  table.headers = {"項目", "面積 (m²)・率"};
  table.rows = std::move(rows);
  table.notes = {"面積は小数第3位以下を切り捨て、延べ面積は各階の和（令第2条第1項第1号〜第4号）。算式は求積図。"};
}
}  // namespace

void asPlainTable(draw::Table& table) {
  // What an ordinary set does not print: where the program has each value from; the comparison an (参考) column makes, the
  // チェックリスト has; what was not looked at.
  for (const char* head : {"基準値(参考)", "照合(参考)", "基準値（参考）", "照合（参考）"})
    if (const std::size_t c = columnOf(table, head); c < table.headers.size() && c > 0) withoutColumn(table, c);
  for (auto& row : table.rows)
    for (std::string& cell : row)
      if (has(withoutLines(cell), "見ていない")) {
        std::vector<std::string> one{withoutLines(cell)};
        plainNotes(one, table.leftOutWords);
        cell = one.empty() ? std::string() : one.front();
      }
  if (table.title.rfind("計画概要", 0) == 0)
    if (const std::size_t c = columnOf(table, "根拠・注"); c < table.headers.size()) withoutColumn(table, c);
  if (const std::size_t c = columnOf(table, "出どころ"); c < table.headers.size() && c > 0) withoutColumn(table, c);
  if (table.title == "面積の表") areasAlone(table);
  // How a row's value was come by (入力済み, 計算値, モデルの値): the value alone; a row not decided says so in its value.
  if (const std::size_t c = columnOf(table, "状態"), v = columnOf(table, "内容"); c < table.headers.size() && v < table.headers.size()) {
    for (auto& row : table.rows)
      if (c < row.size() && v < row.size() && (has(row[c], "未入力") || has(row[c], "要確認")) && undecidedWords(row[v]) == row[v] && !has(row[v], "未定"))
        row[v] += (row[v].empty() ? "" : "　") + std::string("（未定）");
    for (auto& row : table.rows)
      if (c < row.size()) row[c].clear();
    withoutColumn(table, c);
  }
  plainNotes(table.notes, table.leftOutWords);
  if (table.rows.size() < 6) return;
  // A column of sources or reasons that says one thing on (almost) every row: once, as a note.
  static const char* const same[] = {"資料", "出典", "根拠", "条件・理由", "理由", "状態", "状況"};
  for (std::size_t c = table.headers.size(); c-- > 1;) {
    const std::string head = table.headers[c];
    if (std::none_of(std::begin(same), std::end(same), [&](const char* w) { return head == w || (head.size() < 30 && has(head, w)); })) continue;
    std::set<std::string> values;
    for (const auto& row : table.rows)
      if (c < row.size() && !row[c].empty() && row[c] != "—" && row[c] != "―" && row[c] != "-") values.insert(withoutLines(row[c]));
    // A few sentences over and over (耐力壁の一覧: what its strength goes by): each once, as a note the rows name.
    if (values.size() > 1 && values.size() <= 4 && table.rows.size() >= 2 * values.size() + 2 &&
        std::all_of(values.begin(), values.end(), [](const std::string& v) { return v.size() >= 60 && !has(v, "未入力") && !has(v, "要確認") && !has(v, "未評価"); })) {
      std::vector<std::string> order;
      for (auto& row : table.rows) {
        if (c >= row.size()) continue;
        const std::string cell = withoutLines(row[c]);
        if (!values.count(cell)) continue;
        auto at = std::find(order.begin(), order.end(), cell);
        if (at == order.end()) at = order.insert(order.end(), cell);
        row[c] = "※" + std::to_string(at - order.begin() + 1);
      }
      for (std::size_t k = 0; k < order.size(); ++k) table.notes.push_back("※" + std::to_string(k + 1) + "：" + order[k]);
      continue;
    }
    if (values.size() != 1) continue;
    const std::string value = *values.begin();
    if (has(value, "未入力") || has(value, "要確認") || has(value, "未評価")) continue;
    for (auto& row : table.rows)
      if (c < row.size()) row.erase(row.begin() + static_cast<std::ptrdiff_t>(c));
    table.headers.erase(table.headers.begin() + static_cast<std::ptrdiff_t>(c));
    if (head != "状態" && head != "状況") table.notes.push_back(head + "：" + value);
  }
}

bool saidBy(const draw::Table& table, const draw::Table& other) {
  if (table.rows.empty()) return false;
  for (const auto& row : table.rows) {
    if (row.size() < 2) return false;
    const std::string item = withoutLines(row[0]), value = withoutLines(row[1]);
    if (std::none_of(other.rows.begin(), other.rows.end(), [&](const auto& r) {
          const std::string all = withoutLines(joinedRow(r));
          return has(all, item) && sameFigures(value, all);
        }))
      return false;
  }
  return true;
}

void withoutRepeatedRows(draw::Table& spec, const std::map<std::string, const draw::Table*>& tables) {
  const auto column = static_cast<std::size_t>(std::find(spec.headers.begin(), spec.headers.end(), "詳しくは") - spec.headers.begin());
  if (column == spec.headers.size() || column < 3) return;
  const auto repeated = [&](const std::vector<std::string>& row) -> std::string {  // the sheet that says it, empty: none
    if (row.size() <= column) return {};
    const std::string item = withoutLines(row[1]), value = withoutLines(row[2]), where = withoutLines(row[column]);
    if (has(joinedRow(row), "未入力") || has(joinedRow(row), "要確認")) return {};
    // The item's own word: what follows the last space (「べた基礎計画　立上りの厚さ」).
    std::string word = item;
    for (const char* space : {"　", " "})
      if (const auto at = word.rfind(space); at != std::string::npos) word = word.substr(at + std::string(space).size());
    for (const auto& [title, t] : tables) {
      if (where.rfind(title, 0) != 0) continue;
      for (const auto& r : t->rows) {
        const std::string all = withoutLines(joinedRow(r));
        if (has(all, word) && sameFigures(value, all)) return title;
      }
    }
    return {};
  };
  std::vector<std::vector<std::string>> out;
  for (std::size_t i = 0; i < spec.rows.size();) {
    const std::string title = repeated(spec.rows[i]);
    std::size_t j = i;
    while (j < spec.rows.size() && !title.empty() && spec.rows[j][0] == spec.rows[i][0] && repeated(spec.rows[j]) == title) ++j;
    if (j < i + 4) {
      if (j == i) j = i + 1;
      out.insert(out.end(), spec.rows.begin() + static_cast<std::ptrdiff_t>(i), spec.rows.begin() + static_cast<std::ptrdiff_t>(j));
      i = j;
      continue;
    }
    std::vector<std::string> row = spec.rows[i];
    row[1] = std::to_string(j - i) + " 項目";
    row[2] = title + "のとおり";
    out.push_back(std::move(row));
    i = j;
  }
  spec.rows = std::move(out);
}

const std::vector<RepeatedSheet>& repeatedSheets() {
  // What each says and where else it is, and that 施行規則 第1条の3 表一・表二 asks for no sheet of that name (第6項: a thing said on
  // another of the sheets need not be said again):
  //   室の表: the rooms' areas are on the 各階平面図 (表一（い）「各室の用途及び床面積」), the ceiling heights on the 仕上表.
  //   種類の表: the build-ups are in the 外壁・屋根の構成 and the 仕上表.
  //   省エネ仕様の表: the 断熱仕様表 and the 開口部仕様表 have its rows.
  //   矩計図の構成表: the 外壁・屋根の構成, the 仕上表 (the floors) and the 基礎・地盤説明書.
  static const std::vector<RepeatedSheet> list = {
      {"室の表", {"平面図", "仕上げ表"}},
      {"種類の表", {"外壁・屋根の構成", "仕上げ表"}},
      {"省エネ仕様の表", {"断熱仕様表", "開口部仕様表"}},
      {"矩計図　各部の構成・仕上げ", {"外壁・屋根の構成", "仕上げ表", "基礎・地盤説明書"}},
  };
  return list;
}

}  // namespace sbr::doc
