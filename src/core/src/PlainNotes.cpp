// Lane plainelev1: PlainNotes.h.
#include "PlainNotes.h"

#include <algorithm>

namespace sbr::doc::detail {
namespace {
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
bool starts(const std::string& s, const char* w) { return s.rfind(w, 0) == 0; }
void replaceAll(std::string& s, const std::string& from, const std::string& to) {
  for (std::size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
}
std::string after(const std::string& s, const char* w) {
  const std::size_t at = s.find(w);
  return at == std::string::npos ? std::string() : s.substr(at + std::string(w).size());
}
std::string upTo(const std::string& s, const char* w) { return s.substr(0, s.find(w)); }
void addOnce(std::vector<std::string>& to, const std::string& words) {
  if (std::find(to.begin(), to.end(), words) == to.end()) to.push_back(words);
}
// The sentences of a note (「。」 outside brackets ends one).
std::vector<std::string> sentences(const std::string& s) {
  static const std::string stop = "。", open = "（", close = "）", openQuote = "「", closeQuote = "」";
  std::vector<std::string> out(1);
  int depth = 0;
  for (std::size_t i = 0; i < s.size();) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    const std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    const std::string letter = s.substr(i, n);
    i += n;
    if (letter == open || letter == openQuote) ++depth;
    if (letter == close || letter == closeQuote) --depth;
    if (letter == stop && depth <= 0) {
      if (!out.back().empty()) out.emplace_back();
      continue;
    }
    out.back() += letter;
  }
  if (out.back().empty()) out.pop_back();
  return out;
}
// 「P1 は +50、P2 は +110」 -> 「P1 +50、P2 +110」
std::string pointHeights(std::string list) {
  replaceAll(list, " は ", " ");
  return list;
}
// Words that speak of the program, or of what is still to be looked at: not for the paper.
bool notForPaper(const std::string& sentence) {
  for (const char* w : {"要確認", "モデル", "未評価", "e-Gov", "http", "描いていない", "描いていません", "入力した", "入力の", "に入力", "画面", "測っていない", "窓で入れる", "プロパティ"})
    if (has(sentence, w)) return true;
  return false;
}
}  // namespace

std::string plainNote(const std::string& note, std::vector<std::string>& aside) {
  const auto drop = [&] {
    addOnce(aside, note);
    return std::string();
  };
  std::string n = note;
  // ---- the heights' limits ----
  if (starts(n, "高さ制限：入力した値") || starts(n, "塀：入力した塀の高さ") || starts(n, "要確認")) return drop();
  if (const std::string low = after(n, "描いた線の一番低い所の高さ "); !low.empty()) return "高さの限度（線の最も低い所）：" + low;
  if (starts(n, "ほかの限度（図の上に出る")) {
    std::string list = after(n, "）：");
    replaceAll(list, "（ほかの制限より低くなる所だけで ", " ");
    replaceAll(list, " から）", " から");
    return "図の範囲より上の限度：" + list;
  }
  if (has(n, "：この断面では、線で示した制限より上か、図の範囲より上なので")) return upTo(n, "：") + "：線で示した限度、または図の範囲より上";
  replaceAll(n, "（線は描いていない）", "");
  replaceAll(n, "（この断面は道路を横切らない）", "");
  if (starts(n, "道路斜線：高さの検討に入力した値（")) n = "道路斜線：" + upTo(after(n, "入力した値（"), "）による");
  replaceAll(n, "、保存した高さの検討）", "）");
  // ---- the ground ----
  if (starts(n, "地盤線：")) {
    std::string points;
    for (const char* w : {"GL と違う所：", "この断面が通らない所の地盤：", "この面から見えない所の地盤："})
      if (std::string list = upTo(after(n, w), "。"); !list.empty()) points += (points.empty() ? "" : "、") + pointHeights(list);
    return points.empty() ? std::string() : "地盤の高さ（地盤面算出表）：" + points;
  }
  if (starts(n, "がけ：")) replaceAll(n, "（入力した値。がけの線は描いていない）", ""), replaceAll(n, "（入力した値）", "");
  if (starts(n, "地盤面（地盤面算出表、または GL")) return addOnce(aside, note), std::string("地盤面：未定");
  // ---- what the drawing is of ----
  if (starts(n, "方位：") && has(n, "真北が図面の上から ")) {
    const std::string turn = upTo(after(n, "真北が図面の上から "), " 振れて"), way = upTo(after(n, "この面は"), "を向いて");
    return "方位：真北は図面の上から " + turn + "、この面は" + way + "向き";
  }
  if (starts(n, "外壁に付く物は")) return has(n, "丸は換気の穴の径") ? "換気口の丸は穴の径" : drop();
  if (starts(n, "開口の高さ：")) return "開口の高さは各階の FL から。ほかの開口は建具表による";
  if (starts(n, "寸法の基準：")) return has(n, "地盤面から") ? "高さは各階の FL から（軒高・最高の高さは地盤面から）、水平は通り芯から" : "高さは各階の FL から、水平は通り芯から";
  if (starts(n, "矩計図は、モデルを")) return "切断位置：" + upTo(after(n, "矩計図は、モデルを"), "の所で切った") + (has(n, "（窓を通る位置）") ? "（窓を通る位置）" : "");
  for (const char* w : {"高さは地盤面（地盤面算出表の平均地盤面", "記載事項は、国土交通省", "矩計図は慣習の縮尺", "サッシは建具の大きさ", "一点鎖線：外壁の通り芯", "波線：", "太線：断熱ライン",
                        "充填の断熱は、", "床の充填断熱は、", "基準の値との比較"})
    if (starts(n, w)) return drop();
  if (has(n, "では紙に入らない面があるため")) return drop();
  if (has(n, "は切断位置の奥に見える物を描いています")) return upTo(n, "は切断位置") + "は奥に見える物";
  if (starts(n, "標準の納まりで描いた所：")) return "標準の納まり：" + upTo(after(n, "描いた所："), "。") + "。製品は施工図による";
  if (starts(n, "道路斜線は、4 面の立面図")) return "道路斜線は「" + upTo(after(n, "この図には描かず「"), "」") + "」";
  if (starts(n, "敷地境界線・道路は配置図に描いて")) return "敷地境界線・道路は配置図による";
  if (starts(n, "外壁の下は省略")) return has(n, "妻側") ? "外壁の下は矩計図による。妻側の断面" : "外壁の下は矩計図による";
  if (has(n, "の記号の中身は「部位の構成表」")) return "記号は「部位の構成表」による";
  // ---- the rest, sentence by sentence ----
  std::string out;
  bool less = false;
  for (const std::string& s : sentences(n)) {
    if (notForPaper(s)) {
      less = true;
      continue;
    }
    out += (out.empty() ? "" : "。") + s;
  }
  if (has(out, "未入力")) replaceAll(out, "未入力", "未定"), less = true;
  if (less) addOnce(aside, note);
  return out;
}

void plainNotes(draw::View& view) {
  // The finishes: those named on the drawing itself are not said again in the note.
  const std::string finishes = "仕上げ：";
  for (std::vector<std::string>* list : {&view.calculationNotes, &view.notes})
    for (std::string& n : *list) {
      if (!starts(n, finishes.c_str())) continue;
      std::string rest = n.substr(finishes.size()), kept;
      const std::string stroke = "／";
      while (!rest.empty()) {
        const std::size_t at = rest.find(stroke);
        const std::string one = rest.substr(0, at);
        rest = at == std::string::npos ? std::string() : rest.substr(at + stroke.size());
        const bool onDrawing = std::any_of(view.bracingMarks.begin(), view.bracingMarks.end(), [&](const auto& m) { return m.text == one; });
        if (onDrawing || one == "雨戸・シャッター なし") continue;
        kept += (kept.empty() ? "" : stroke) + one;
      }
      n = kept.empty() ? std::string() : (starts(kept, "ほか") ? "" : finishes) + kept;
    }
  for (std::vector<std::string>* list : {&view.calculationNotes, &view.notes}) {
    std::vector<std::string> out;
    for (const std::string& n : *list)
      if (std::string words = plainNote(n, view.asideNotes); !words.empty()) addOnce(out, words);
    *list = std::move(out);
  }
  // The words on the drawing: what is not given yet, in a word at its place.
  const auto onIt = [&](std::string& t) {
    if (!has(t, "未入力") && !has(t, "要確認")) return;
    addOnce(view.asideNotes, t);
    replaceAll(t, "未入力", "未定"), replaceAll(t, "要確認", "未定");
  };
  for (auto& i : view.items)
    if (i.kind == draw::Item::Kind::Text) onIt(i.text);
  for (auto& m : view.bracingMarks) onIt(m.text);
  for (auto& m : view.members) onIt(m.text);
}

void plainNotes(draw::Table& table) {
  for (auto& row : table.rows) {
    std::string said;
    for (const std::string& c : row) said += (said.empty() || c.empty() ? "" : " ") + c;
    for (auto& c : row) {
      if (has(c, "要確認") || has(c, "入力なし")) {
        addOnce(table.asideNotes, said);
        c = has(c, "入力なし") ? "未定" : "";
      } else if (has(c, "未入力")) {
        addOnce(table.asideNotes, said);
        replaceAll(c, "未入力", "未定");
      } else if (has(c, "（架構）")) {
        replaceAll(c, "（架構）", "");
      }
    }
  }
  std::vector<std::string> out;
  for (const std::string& n : table.notes)
    if (std::string words = plainNote(n, table.asideNotes); !words.empty()) addOnce(out, words);
  table.notes = std::move(out);
}

bool plainDrawing(const draw::ViewSpec& spec) { return spec.plainWay; }
}  // namespace sbr::doc::detail
