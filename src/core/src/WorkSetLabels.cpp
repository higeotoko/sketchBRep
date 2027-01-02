// Lane worklist1 (docs/lanes/worklist1.md). See WorkSetLabels.h.
#include "WorkSetLabels.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace sbr::doc::worklist {
namespace {
const std::string kOpen = "未入力", kWide = "　";

bool has(const std::string& s, const std::string& what) { return s.find(what) != std::string::npos; }
bool startsWith(const std::string& s, const std::string& what) { return s.rfind(what, 0) == 0; }
bool endsWith(const std::string& s, const std::string& end) { return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0; }
std::string trimmed(std::string s) {
  while (!s.empty() && (s[0] == ' ' || startsWith(s, kWide))) s.erase(0, s[0] == ' ' ? 1 : kWide.size());
  while (!s.empty() && (s.back() == ' ' || endsWith(s, kWide))) s.erase(s.size() - (s.back() == ' ' ? 1 : kWide.size()));
  return s;
}
std::size_t letters(const std::string& s) {
  return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}
// Cut at each of `marks` that is outside brackets.
std::vector<std::string> cut(const std::string& s, const std::vector<std::string>& marks) {
  std::vector<std::string> out(1);
  int depth = 0;
  for (std::size_t i = 0; i < s.size();) {
    if (s.compare(i, 3, "（") == 0 || s.compare(i, 3, "「") == 0) ++depth;
    if (s.compare(i, 3, "）") == 0 || s.compare(i, 3, "」") == 0) --depth;
    const auto mark = depth > 0 ? marks.end() : std::find_if(marks.begin(), marks.end(), [&](const std::string& m) { return s.compare(i, m.size(), m) == 0; });
    if (mark != marks.end()) {
      out.emplace_back();
      i += mark->size();
    } else {
      out.back() += s[i++];
    }
  }
  std::vector<std::string> kept;
  for (const std::string& p : out)
    if (std::string t = trimmed(p); !t.empty()) kept.push_back(std::move(t));
  return kept;
}
int opens(const std::string& s) {
  int n = 0;
  for (std::size_t at = s.find(kOpen); at != std::string::npos; at = s.find(kOpen, at + 1)) ++n;
  return n;
}
void addOnce(std::vector<std::string>& to, const std::string& s) {
  if (!s.empty() && std::find(to.begin(), to.end(), s) == to.end()) to.push_back(s);
}
// Whether `next` is the rest of `line`: set in, in a bracket still open, or in the middle of 「未入力」.
bool brokenOff(const std::string& line, const std::string& next) {
  int depth = 0;
  for (std::size_t i = 0; i + 3 <= line.size(); ++i) depth += line.compare(i, 3, "（") == 0 ? 1 : line.compare(i, 3, "）") == 0 ? -1 : 0;
  return startsWith(next, kWide) || depth > 0 || (endsWith(line, "未") && startsWith(next, "入力")) || (endsWith(line, "未入") && startsWith(next, "力"));
}
// 「床（上から）」: how its layers are listed is not a part of its name; 「（手前側）」 neither.
std::string thingName(std::string s) {
  for (const char* aside : {"（上から）", "（外から）", "（内から）", "（手前側）"})
    if (endsWith(s, aside)) s.erase(s.size() - std::string(aside).size());
  for (std::size_t at = s.find("  "); at != std::string::npos; at = s.find("  ", at)) s.erase(at, 1);  // (where a bracket was taken out)
  return trimmed(s);
}
std::string core(std::string s) {  // without its bracket at the end
  if (endsWith(s, "）"))
    if (const std::size_t at = s.rfind("（"); at != std::string::npos && at > 0) s.erase(at);
  return trimmed(s);
}
}  // namespace

std::string bareAsk(const std::string& words) {
  static const std::vector<std::pair<std::string, std::string>> kAsks{
      {"厚", "厚さ"}, {"厚さ", "厚さ"}, {"厚さ（計）", "厚さ（計）"}, {"径", "径"}, {"太さ", "太さ"}, {"幅", "幅"}, {"高さ", "高さ"}, {"深さ", "深さ"}, {"長さ", "長さ"}, {"大きさ", "大きさ"},
      {"材", "材"}, {"材料", "材料"}, {"材質", "材質"}, {"材・仕上げ", "材・仕上げ"}, {"材・径・取付け", "材・径・取付け"}, {"仕上げ", "仕上げ"}, {"色", "色"}, {"塗装", "塗装"}, {"留め方", "留め方"}, {"取付け", "取付け"},
      {"間隔", "間隔"}, {"本数", "本数"}, {"配筋", "配筋"}, {"溝", "溝"}, {"差し込み", "差し込み"}, {"重ね", "重ね"}, {"定着", "定着"}, {"余長", "余長"}, {"ずらし", "ずらし"},
      {"勾配", "勾配"}, {"水勾配", "水勾配"}, {"構成", "構成"}, {"下地", "下地"}, {"品番", "品番"}, {"製品", "製品"}, {"上の端", "上の端"}, {"埋込み長さ", "埋込み長さ"}, {"有無", "有無"}, {"位置", "位置"},
      {"見付", "見付"}, {"見込み", "見込み"}, {"補強筋", "補強筋"}, {"受け材", "受け材"}, {"かぶり", "かぶり"}, {"割付", "割付"}, {"形", "形"}};
  for (const auto& [as, ask] : kAsks)
    if (words == as) return ask;
  return {};
}

std::vector<Label> labelsOf(const draw::Sheet& sheet) {
  std::vector<Label> out;
  const draw::Item* last = nullptr;
  for (const draw::Item& i : sheet.items) {
    if (i.kind != draw::Item::Kind::Text || i.points.empty()) continue;
    if (i.pen == draw::Pen::TitleBlock) {
      last = nullptr;
      continue;
    }
    std::string text;
    for (const char c : i.text)
      if (c != '\n') text += c;
    const std::string raw = text;
    const bool goesOn = i.labelLine > 0 && last;
    bool under = false;
    if (last && !goesOn && std::abs(i.angle) < 1e-6 && std::abs(last->angle) < 1e-6 && i.hAlign == last->hAlign && std::abs(i.height - last->height) < 0.05 && i.pen == last->pen) {
      const double unit = i.height * (sheet.scale > 0 ? sheet.scale : 1.0);
      const double down = (last->points[0].Y() - i.points[0].Y()) / unit;
      under = std::abs(i.points[0].X() - last->points[0].X()) < 0.1 * unit && down > 1.0 && down < 1.6;
    }
    if (goesOn && !out.empty()) {
      std::string& line = out.back().lines.back();
      if (startsWith(text, kWide)) text.erase(0, kWide.size());  // (set in under its first line)
      line += text;
    } else if (under && brokenOff(out.back().lines.back(), text)) {  // a line too long for its column, broken with no key (DetailSheet, SectionInk)
      if (startsWith(text, kWide)) text.erase(0, kWide.size());
      out.back().lines.back() += text;
    } else if (under) {
      out.back().lines.push_back(text);
    } else {
      out.push_back({{text}, i.pen == draw::Pen::Dimension});
    }
    out.back().drawn.push_back(raw);
    last = &i;
  }
  return out;
}

void addOpen(std::vector<Open>& to, const Open& open) {
  for (Open& o : to)
    if (o.thing == open.thing) {
      for (const std::string& a : open.asks) addOnce(o.asks, a);
      o.itself = o.itself || open.itself;
      return;
    }
  to.push_back(open);
}

std::vector<Open> openOf(const Label& label) {
  std::vector<Open> out;
  std::string thing;
  const auto ask = [&](const std::string& what) {
    Open o;
    o.thing = thing;
    if (what.empty()) o.itself = true;
    else o.asks = cut(what, {"・"});
    addOpen(out, o);
  };
  for (std::string line : label.lines) {
    line = trimmed(line);
    // 「配電線…［受電点・電力量計・分電盤 未入力］」
    if (const std::size_t in = line.find("［"), end = line.find("］"); in != std::string::npos && end != std::string::npos && end > in && has(line.substr(in, end - in), kOpen))
      line = line.substr(in + 3, end - in - 3);
    if (startsWith(line, "・")) line.erase(0, std::string("・").size());
    if (has(line, "。") || has(line, "描いて") || (has(line, "は" + kOpen) || has(line, "は " + kOpen))) return {};  // a sentence
    // 「もう一方の主筋の端：重ね 未入力」
    const std::vector<std::string> named = cut(line, {"："});
    std::string rest = line;
    if (named.size() == 2) thing = thingName(named[0]), rest = named[1];
    for (std::string part : cut(rest, opens(rest) > 1 ? std::vector<std::string>{kWide, "、", "・"} : std::vector<std::string>{kWide, "、"})) {
      // What a bracket says open: 「（有無も未入力）」, 「踏板の溝（深さ 未入力）」, 「竪樋 φ60（上の端 未入力）」; any other after 「未入力」 is an aside.
      std::vector<std::string> inner;
      for (std::size_t from = 0; from < part.size();) {
        const std::size_t open = part.find("（", from);
        if (open == std::string::npos) break;
        std::size_t shut = part.find("）", open);
        const std::size_t end = shut == std::string::npos ? part.size() : shut + 3;
        std::string in = part.substr(open + 3, (shut == std::string::npos ? part.size() : shut) - open - 3);
        if (const std::size_t at = in.find(kOpen); at != std::string::npos) {
          for (const std::string& p : cut(in, {"、"}))
            if (std::size_t stop = p.find(kOpen); stop != std::string::npos) {
              std::string word = trimmed(p.substr(0, stop));
              if (endsWith(word, "も")) word.erase(word.size() - std::string("も").size());
              inner.push_back(word);
            }
          part.erase(open, end - open);
          from = open;
        } else if (const std::size_t before = part.find(kOpen); before != std::string::npos && before < open) {
          part.erase(open, end - open);
          from = open;
        } else {
          from = end;
        }
      }
      part = trimmed(part);
      const std::size_t at = part.find(kOpen);
      const std::string left = trimmed(part.substr(0, at));
      if (at == std::string::npos) {
        if (!inner.empty() && !left.empty()) thing = thingName(left);
        else if (thing.empty()) thing = thingName(left.substr(0, left.find(' ')));
      } else if (left.empty()) {
        if (inner.empty() || !thing.empty()) ask({});
      } else if (const std::string bare = bareAsk(left); !bare.empty()) {
        for (const std::string& i : inner) ask(i);
        inner.clear();
        ask(bare);
      } else {
        // 「踏板 厚 未入力」, 「手すりの受け 未入力」, 「上がり框 せい 180 未入力」
        const std::size_t space = left.rfind(' ');
        const std::string tail = space == std::string::npos ? std::string() : bareAsk(trimmed(left.substr(space + 1)));
        thing = thingName(tail.empty() ? left : left.substr(0, space));
        for (const std::string& i : inner) ask(i);
        inner.clear();
        ask(tail);
      }
      for (const std::string& i : inner) ask(i);
    }
  }
  for (const Open& o : out)
    if (letters(o.thing) > 30) return {};
  // 「側板の留め方」 with 「側板 厚」: one thing's.
  std::vector<Open> all;
  for (const Open& o : out) addOpen(all, o.itself && o.asks.empty() ? atoms(o).front() : o);
  return all;
}

std::string openWords(const Open& o) {
  std::string asks;
  for (const std::string& a : o.asks) asks += (asks.empty() ? "" : "・") + a;
  if (o.thing.empty()) return asks;
  if (asks.empty()) return o.thing;
  // 「…の中で折り曲げる：定着」 (a clause, not a name); a space after a size (「差し筋 D13@200 の埋込み長さ」).
  const std::string of = endsWith(o.thing, "る") ? "：" : static_cast<unsigned char>(o.thing.back()) < 0x80 ? " の" : "の";
  return o.thing + (o.itself ? "と、その" : of) + asks;
}

std::vector<Open> atoms(const Open& open) {
  std::vector<Open> out;
  if (open.itself) {
    // 「側板の留め方」 is 「側板」 {留め方}
    const std::size_t at = open.thing.rfind("の");
    const bool name = at != std::string::npos && at > 0 && !endsWith(open.thing.substr(0, at), "へ");  // (「側板への差し込み」 is one name)
    const std::string tail = name ? bareAsk(open.thing.substr(at + 3)) : std::string();
    out.push_back(tail.empty() ? Open{open.thing, {}, true} : Open{open.thing.substr(0, at), {tail}, false});
  }
  for (const std::string& a : open.asks) out.push_back({open.thing, {a}, false});
  return out;
}

namespace {
std::string plain(std::string s) {  // one thing written two ways on the details and in their table
  const std::string board = "蹴込板";
  if (const std::size_t at = s.find(board); at != std::string::npos) s.replace(at, board.size(), "蹴込み板");
  return s;
}
bool alikeThings(const std::string& x, const std::string& y) {
  const std::string a = plain(x), b = plain(y);
  if (a.empty() || b.empty()) return false;
  const auto in = [](const std::string& whole, const std::string& part) { return (letters(part) > 2 && has(whole, part)) || endsWith(whole, "の" + part) || endsWith(core(whole), "の" + part); };
  return a == b || core(a) == b || a == core(b) || in(a, b) || in(b, a);
}
}  // namespace

bool alike(const Open& a, const Open& b) { return alikeThings(a.thing, b.thing); }

bool saidBy(const Open& atom, const Open& known) {
  const std::string ask = atom.asks.empty() ? std::string() : atom.asks.front();
  const std::string full = atom.thing + (ask.empty() ? "" : "の" + ask);
  for (const Open& k : atoms(known)) {
    const std::string other = k.asks.empty() ? std::string() : k.asks.front();
    const bool same = alikeThings(k.thing, atom.thing);
    if (ask.empty() && (same || (!other.empty() && alikeThings(k.thing + "の" + other, atom.thing)))) return true;
    if (ask.empty()) continue;
    if (ask == other && (same || has(k.thing, atom.thing) || has(atom.thing, k.thing) || ask == "差し込み")) return true;  // (a tread into its string board: said of either)
    if (other.empty() && has(k.thing, ask) && (letters(ask) > 2 || same || has(atom.thing, k.thing))) return true;  // 「上り始めの下の受け材」 for 受け材
    if (other.empty() && alikeThings(k.thing, full)) return true;
  }
  return false;
}

bool inList(const Open& atom, const std::string& item) {
  const auto tail = [](const std::string& s) {
    const std::size_t at = s.rfind("の");
    return at == std::string::npos ? s : s.substr(at + 3);
  };
  const std::string words = openWords(atom), ask = atom.asks.empty() ? std::string() : atom.asks.front();
  return words == item || tail(words) == tail(item) || (!ask.empty() && startsWith(item, ask));
}

std::vector<Open> openOfRow(const std::string& part, const std::string& content) {
  std::vector<Open> out;
  if (!has(content, kOpen)) return out;
  std::vector<std::string> names = cut(part, {"・"});
  if (names.empty()) names.push_back(part);
  if (const std::string height = "の高さ"; endsWith(names.front(), height)) names.front().erase(names.front().size() - height.size());
  const auto put = [&](const Open& o) {
    for (const Open& a : atoms(o)) addOpen(out, a);
  };
  if (trimmed(content) == kOpen) {
    if (names.size() == 1) put({part, {}, true});
    else out.push_back({part, {}, true});
    return out;
  }
  // 「土間の勾配・配筋」: the second is of the first's thing.
  const std::size_t at = names.front().find("の");
  const std::string head = at == std::string::npos || at == 0 ? names.front() : names.front().substr(0, at);
  // Which of the part's names it is of: 「土間の勾配」 for 勾配, 「上りきりの框」 for 框; else the first.
  const auto nameOf = [&](const std::string& words) -> Open {
    for (const std::string& n : names)
      if (endsWith(n, "の" + words)) return {n, {}, true};
    if (std::find(names.begin() + 1, names.end(), words) != names.end()) return {head + "の" + words, {}, true};
    return {};
  };
  // What a bracket says of several (「埋め戻し（地業：砕石など 未入力、…）」).
  std::string words = content;
  if (const std::size_t in = words.find("（"); in != std::string::npos && in > 0 && endsWith(words, "）") && words.find(kOpen) > in && opens(words.substr(in)) > 1) {
    words = words.substr(in + 3, words.size() - in - 6);
    if (const std::size_t colon = words.find("："); colon != std::string::npos && colon < words.find(kOpen)) words.erase(0, colon + 3);
  }
  for (const std::string& piece : cut(words, {"、", kWide})) {
    if (!has(piece, kOpen)) continue;
    for (const Open& o : openOf({{piece}, false, {}})) {
      if (o.itself || !o.thing.empty()) {
        const Open named = o.itself && !o.thing.empty() ? nameOf(o.thing) : Open{};
        if (!named.thing.empty()) put(named);
        else if (o.thing.empty()) put({names.front(), {}, true});
        else put({o.thing, {}, o.asks.empty()});
        for (const std::string& a : o.asks) put({o.thing.empty() ? names.front() : o.thing, {a}, false});
        continue;
      }
      for (const std::string& a : o.asks) {
        if (const Open named = nameOf(a); !named.thing.empty()) put(named);
        else put({names.front(), {a}, false});
      }
    }
  }
  return out;
}
}  // namespace sbr::doc::worklist
