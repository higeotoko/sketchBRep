#include "PlainWords.h"

#include <algorithm>
#include <initializer_list>
#include <set>
#include <vector>

namespace sbr::doc {
namespace {
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
bool any(const std::string& s, std::initializer_list<const char*> words) {
  return std::any_of(words.begin(), words.end(), [&](const char* w) { return has(s, w); });
}
std::string replaced(std::string s, const std::string& from, const std::string& to) {
  for (std::size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
  return s;
}
const std::string kShut = "）", kOpenBracket = "（", kStop = "。";

// The sentences, a 「。」 inside brackets not their end.
std::vector<std::string> sentencesOf(const std::string& text) {
  std::vector<std::string> out{""};
  int deep = 0;
  for (std::size_t at = 0; at < text.size();) {
    std::size_t next = at + 1;
    while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
    const std::string c = text.substr(at, next - at);
    out.back() += c;
    if (c == kOpenBracket) ++deep;
    if (c == kShut) deep = std::max(0, deep - 1);
    if (c == kStop && deep == 0) out.emplace_back();
    at = next;
  }
  if (out.back().empty()) out.pop_back();
  return out;
}

bool undecided(const std::string& s) { return any(s, {"未入力", "要確認", "未評価"}); }
// What 施行規則 第1条の3 asks the plans and the services' drawings to say: where it is not decided, the drawing says so.
bool ruleAsks(const std::string& s) {
  return any(s, {"防湿", "換気孔", "ねずみ", "手すり", "火災警報器", "住宅用防災機器", "筋かい", "通し柱", "耐力壁", "防火設備", "放流先", "排水管", "給水管", "分電盤", "配管・配線の経路"});
}
bool ofTheProgram(const std::string& s) {
  return any(s, {"モデル", "e-Gov", "http", "▸", "画面", "クリック", "入力し", "入力で", "入れると", "選びます", "選ぶと", "設定で", "設定の", "プロパティ", "自動で", "登録した", "登録だけ",
                 "計算に使", "計算の値", "この図面の組",
                 // How the drawing was made, or where its words went: not a thing to build or to examine by.
                 "室名だけを書いた室", "書く場所が無い", "高さが読めず", "が構造に当たる所 ", "基準線資料", "作成例にならい", "同じ色で書", "まん中あたりに置いた印", "人が選ばなければ", "人が入れた事だけ",
                 "接続の関係から描いた"});
}
// The brackets that say where a law was read, or what was clicked: off, the sentence stays.
std::string withoutAsides(const std::string& s) {
  std::string out = s;
  for (std::size_t from = 0;;) {
    const std::size_t at = out.find(kOpenBracket, from);
    if (at == std::string::npos) return out;
    std::size_t end = at, deep = 0;
    for (std::size_t k = at; k < out.size(); ++k) {
      if (out.compare(k, kOpenBracket.size(), kOpenBracket) == 0) ++deep;
      if (out.compare(k, kShut.size(), kShut) == 0 && --deep == 0) {
        end = k + kShut.size();
        break;
      }
    }
    if (end == at) return out;
    if (const std::string inner = out.substr(at, end - at); ofTheProgram(inner) || any(inner, {"の版", " 確認）", "目安の値"})) out.erase(at, end - at);
    else from = at + kOpenBracket.size();
  }
}
std::string decidedLater(std::string s) {
  for (const char* w : {"未入力", "要確認", "未評価"}) s = replaced(std::move(s), w, "未定");
  return s;
}

void keep(std::vector<std::string>& left, const std::string& words) {
  if (!words.empty() && std::find(left.begin(), left.end(), words) == left.end()) left.push_back(words);
}
std::string plainNote(const std::string& note, std::vector<std::string>& left) {
  std::string out;
  for (const std::string& s : sentencesOf(note)) {
    std::string said = withoutAsides(s);
    if (ofTheProgram(said) || (undecided(said) && !ruleAsks(said))) {
      keep(left, s);
      continue;
    }
    if (undecided(said)) said = decidedLater(said);
    said = replaced(said, "。親柱・手すり子も手すり等とした）", "）");
    said = replaced(said, "経路・管径・勾配は、この図には描いていない", "経路・管径・勾配は各階の設備図による");
    if (said != s) keep(left, s);
    out += said;
  }
  return out;
}
void plainNotes(std::vector<std::string>& notes, std::vector<std::string>& left) {
  for (std::string& n : notes) n = plainNote(n, left);
  notes.erase(std::remove_if(notes.begin(), notes.end(), [](const std::string& n) { return n.find_first_not_of(" ") == std::string::npos || n == "　"; }), notes.end());
}
void plainLabel(std::string& text, std::vector<std::string>& left) {
  if (!undecided(text)) return;
  keep(left, text);
  text = decidedLater(std::move(text));
}
}  // namespace

bool bareOpening(const OpeningRow& o) {
  return o.kind == "opening" && o.noFitting && !o.ownMark && o.mark.size() > 1 && o.mark[0] == 'O' && o.mark.find_first_not_of("0123456789", 1) == std::string::npos;
}

bool plainSheet(const std::string& name) {
  if (any(name, {"配置図", "地盤面", "基礎", "伏図", "耐力壁", "柱頭", "面積", "求積", "立面", "断面", "矩計", "日影", "軸組", "構造"})) return false;
  return any(name, {"平面図", "建具", "展開図", "給水", "給湯", "排水", "給排水", "電気", "電灯", "コンセント", "設備図", "系統図", "配管", "天井伏"});
}

void plainWords(draw::View& view) {
  plainNotes(view.calculationNotes, view.leftOutWords);
  for (draw::Item& i : view.items) {
    if (i.kind == draw::Item::Kind::Text) plainLabel(i.text, view.leftOutWords);
    if (!i.legend.empty()) i.legend = decidedLater(withoutAsides(i.legend));
  }
  for (auto& m : view.bracingMarks) {
    plainLabel(m.text, view.leftOutWords);
    if (!m.longer.empty()) plainLabel(m.longer, view.leftOutWords);
  }
  std::set<std::string> symbols;  // the legend's rows with words of their own (「light:…|シーリングライト　1 台　品番 未入力」)
  for (std::string s : view.symbols) {
    if (const std::size_t bar = s.find('|'); bar != std::string::npos && undecided(s)) {
      keep(view.leftOutWords, s.substr(bar + 1));
      s = decidedLater(std::move(s));
    }
    symbols.insert(std::move(s));
  }
  view.symbols = std::move(symbols);
}

void plainWords(draw::Table& table) {
  plainNotes(table.notes, table.leftOutWords);
  for (auto& row : table.rows)
    for (std::size_t c = 0; c < row.size(); ++c) {
      if (!undecided(row[c])) continue;
      keep(table.leftOutWords, table.title + "：" + (c > 0 && row.front() != row[c] ? row.front() + " " : std::string()) + (c < table.headers.size() ? table.headers[c] + " " : std::string()) + row[c]);
      row[c] = decidedLater(row[c]);
    }
}
}  // namespace sbr::doc
