// Laying a view out on paper (docs/50): annotations sized on paper, the
// paper chosen, the view centred in the frame, the title block filled in.

#include <algorithm>
#include <cctype>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <tuple>
#include <utility>

#include "PlainFraming.h"  // lane plainframe1
#include "DrawingLines.h"  // docs/lanes/drawsmall.md
#include "sbr/draw/Drawing.h"
#include "sbr/draw/OpeningFront.h"  // lane plainelev1

#include "DrawMemo.h"  // lane perfdrawings2
#include "MaterialMark.h"  // lane marks1
#include "DrawingInternal.h"
#include "sbr/draw/SheetCheck.h"
#include "sbr/doc/PlanDetails.h"
#include "sbr/doc/DrawingStyle.h"  // lane hdraw
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PileSheets.h"  // docs/lanes/pile2.md
#include "sbr/doc/CeilingPlan.h"  // lane ceiling1
#include "sbr/doc/ExteriorWorks.h"  // lane exterior1
#include "sbr/doc/RoofPlan.h"
#include "sbr/doc/Mep.h"  // docs/lanes/mep1.md
#include "sbr/doc/Schedules.h"

namespace sbr::draw {
namespace {
// Lane oneanswer1: the sentences left out of the application set's copy, each once.
void addLeftOut(std::vector<std::string>& to, const std::vector<std::string>& more) {
  for (const std::string& w : more)
    if (std::find(to.begin(), to.end(), w) == to.end()) to.push_back(w);
}
}  // namespace
namespace {

struct Paper {
  const char* name;
  double w, h;  // landscape, mm
};
constexpr Paper kPapers[] = {{"A4", 297, 210}, {"A3", 420, 297}, {"A2", 594, 420}, {"A1", 841, 594}};

// Paper-mm constants of the layout.
constexpr double kLeftMargin = 20.0;  // binding side
constexpr double kMargin = 10.0;
constexpr double kTitleW = 130.0, kTitleH = 32.0;
constexpr double kPad = 8.0;  // around the drawing inside the frame

struct Box {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  bool empty() const { return x0 > x1; }
  void add(double x, double y) {
    x0 = std::min(x0, x); y0 = std::min(y0, y);
    x1 = std::max(x1, x); y1 = std::max(y1, y);
  }
  void add(const gp_Pnt2d& p) { add(p.X(), p.Y()); }
};

Item line(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}
Item circle(Pen pen, const gp_Pnt2d& c, double r) {
  Item i;
  i.kind = Item::Kind::Arc;
  i.pen = pen;
  i.centre = c;
  i.radius = r;
  i.start = 0;
  i.sweep = 2 * M_PI;
  return i;
}
// Lane hdraw (例題H の最後の比べ #15): the words on the paper in the reader's words: the app's own record numbers
// (docs/358) left off, and its input keys and tool names (side_areas_m2, set_wall_calculation ...) said as what they are.
// The tables and reports the AI reads keep them (only the sheets are changed here).
std::string paperWords(std::string s) {
  // Lane persona5 (区切りの点検 C-3): the AI's own way of doing it (「（AI は set_x の y と z）」) out of the paper's words as of the
  // 工程's rows (withoutToolHints): a table's note was printed with the tool and its JSON keys (A-36 柱頭柱脚金物算定表).
  if (s.find("AI") != std::string::npos) s = doc::withoutToolHints(std::move(s));
  if (s.find('_') == std::string::npos && s.find("docs/") == std::string::npos) return s;
  static const std::vector<std::pair<std::string, std::string>> words = {
      {"side_areas_m2", "側端部分の床面積"},
      {"lean_to_source", "下屋の必要壁量の出典"},
      {"weight_source", "Σwi の出典"},
      {"set_wall_calculation", "壁量の計算の入力"},
      {"set_site_fences", "塀の入力"},
      {"set_exterior_works", "外構の入力"},
      {"place_device", "平面図に置いた機器"},
      {"generate_foundation", "基礎計画"},
      {"table2_item", "別表第二の項"},
      {"through_column", "通し柱"},
      {"take_off", "拾い出し"},
      {"weight_kn", "重さ"},
      {"area_m2", "面積"},
  };
  static const std::regex inBrackets(R"((（|\()\s*(set_[a-z_]+|docs/[0-9A-Za-z_./-]+)\s*(）|\)))");
  static const std::regex record(R"((、|，|・|\s)*docs/[0-9A-Za-z_./-]*[0-9A-Za-z])");
  s = std::regex_replace(s, inBrackets, "");
  s = std::regex_replace(s, record, "");
  for (const auto& [key, said] : words)
    for (std::size_t at = s.find(key); at != std::string::npos; at = s.find(key, at + said.size())) s.replace(at, key.size(), said);
  return s;
}

Item text(Pen pen, const gp_Pnt2d& at, const std::string& s, double height, int h = 1, int v = 1, double angle = 0) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = pen;
  i.points = {at};
  i.text = paperWords(s);
  i.height = height;
  i.hAlign = h;
  i.vAlign = v;
  i.angle = angle;
  return i;
}

std::string mm(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", std::abs(v) < 0.5 ? 0.0 : v);
  return b;
}

// docs/296: dimension values as Japanese drawings write them: 7,280.
std::string mmGrouped(double v) {
  std::string digits = mm(std::abs(v));
  for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
  return (v < -0.5 ? "-" : "") + digits;
}

void appendNorthMark(std::vector<Item>& items, const gp_Pnt2d& centre, double scale,
                     const std::optional<gp_Dir2d>& trueNorth) {
  const gp_Dir2d north = trueNorth.value_or(gp_Dir2d(0, 1));
  const gp_Vec2d forward(north), right(north.Y(), -north.X());
  auto at = [&](double side, double along) {
    return centre.Translated((right * side + forward * along) * scale);
  };
  items.push_back(circle(Pen::Text, centre, 6 * scale));
  items.push_back(line(Pen::Text, at(0, -6), at(0, 6)));
  Item arrow;
  arrow.kind = Item::Kind::Fill;
  arrow.pen = Pen::Text;
  arrow.points = {at(0, 7), at(-2.5, 1), at(0, 2.5), at(2.5, 1)};
  items.push_back(std::move(arrow));
  items.push_back(text(Pen::Text, at(0, 10.5), "N", 3.5));
  if (!trueNorth) items.push_back(text(Pen::Text, at(0, -9), "仮", 2.5));
}

// Characters, for the width text takes (UTF-8: count lead bytes; wide ones twice).
// Lane f6: words the person broke into lines (line feeds in the text until splitLines makes each line its own item):
// the widest line.
double textWidth(const std::string& s, double height) {
  double n = 0, widest = 0;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c == '\n') {
      widest = std::max(widest, n);
      n = 0;
      continue;
    }
    if ((c & 0xC0) == 0x80) continue;
    n += c >= 0xE0 ? 1.0 : 0.6;
  }
  return std::max(widest, n) * height;
}
int lineCount(const std::string& s) { return 1 + static_cast<int>(std::count(s.begin(), s.end(), '\n')); }
constexpr double kLineStep = 1.4;  // lane f6: from one line of broken words to the next, in heights

}  // namespace

std::string labelKey(const std::string& drawing, const std::string& kind, const std::string& text, const gp_Pnt2d& anchor) {
  return drawing + "|" + kind + "|" + text + "|" + std::to_string(std::llround(anchor.X())) + "," +
         std::to_string(std::llround(anchor.Y()));
}

namespace {

void extentOf(const Item& i, double scale, Box& box) {
  switch (i.kind) {
    case Item::Kind::Arc:
      box.add(i.centre.X() - i.radius, i.centre.Y() - i.radius);
      box.add(i.centre.X() + i.radius, i.centre.Y() + i.radius);
      break;
    case Item::Kind::Text: {
      const double w = textWidth(i.text, i.height) * scale, h = i.height * scale;
      const double x = i.points[0].X() - w * i.hAlign / 2.0, y = i.points[0].Y() - h * i.vAlign / 2.0;
      if (const int lines = lineCount(i.text); lines > 1) {
        // Lane f6: broken words: the first line's top where one line's would be (on the baseline, from the top) or the
        // block about the point (middle).
        const double block = h * (1 + (lines - 1) * kLineStep);
        const double top = i.vAlign == 1 ? i.points[0].Y() + block / 2 : y + h;
        box.add(x, top - block);
        box.add(x + w, top);
        break;
      }
      box.add(x, y);
      box.add(x + w, y + h);
      break;
    }
    default:
      for (const gp_Pnt2d& p : i.points) box.add(p);
  }
}

void translate(Item& i, double dx, double dy) {
  for (gp_Pnt2d& p : i.points) p.SetCoord(p.X() + dx, p.Y() + dy);
  for (auto& hole : i.holes) {
    for (gp_Pnt2d& p : hole) p.SetCoord(p.X() + dx, p.Y() + dy);
  }
  i.centre.SetCoord(i.centre.X() + dx, i.centre.Y() + dy);
  i.labelAnchor.SetCoord(i.labelAnchor.X() + dx, i.labelAnchor.Y() + dy);  // docs/365
}

// docs/392 (U5): words drawn as a group (items[first, last)) that the person may move by hand: items[word] is the one
// they grab, named by `key`; `anchor` the point its place is kept from (sheet units). Moved (in `placed`, paper mm from
// the anchor): the whole group goes so that the word is there; returns how far it went (none: where it was made).
std::optional<gp_Vec2d> movableGroup(std::vector<Item>& items, std::size_t first, std::size_t last, std::size_t word,
                                     const std::string& key, const gp_Pnt2d& anchor,
                                     const std::map<std::string, gp_Vec2d>& placed, double scale) {
  if (word >= items.size() || items[word].points.empty()) return std::nullopt;
  items[word].labelKey = key;
  items[word].labelAnchor = anchor;
  const auto it = placed.find(key);
  if (it == placed.end()) return std::nullopt;
  const gp_Vec2d delta(items[word].points.front(), anchor.Translated(it->second * scale));
  for (std::size_t i = first; i < last && i < items.size(); ++i) {
    translate(items[i], delta.X(), delta.Y());
    items[i].byHand = true;  // lane f6
  }
  items[word].labelAnchor = anchor;
  return delta;
}

// Lane f6 (docs/lanes/f6.md): what the person changed of a word besides its place, if anything.
const LabelEdit* editOf(const std::map<std::string, LabelEdit>& edits, const std::string& key) {
  if (key.empty() || edits.empty()) return nullptr;
  const auto it = edits.find(key);
  return it == edits.end() ? nullptr : &it->second;
}
std::string keyKind(const std::string& key) {
  const auto a = key.find('|'), b = a == std::string::npos ? a : key.find('|', a + 1);
  return b == std::string::npos ? std::string() : key.substr(a + 1, b - a - 1);
}
std::string withoutLineFeeds(std::string s) {
  s.erase(std::remove(s.begin(), s.end(), '\n'), s.end());
  return s;
}
// The words broken where the person broke them (the same words, only with line feeds; anything else is left as written:
// the drawing says what the model says).
void breakWords(Item& word, const std::map<std::string, LabelEdit>& edits) {
  const LabelEdit* e = editOf(edits, word.labelKey);
  if (!e || e->text.empty()) return;
  if (withoutLineFeeds(e->text) == withoutLineFeeds(word.text)) word.text = e->text;
}
// Each line of broken words made an item of its own (the writers and the sheet check know words of one line): the lines
// one under another across the words' own direction, each aligned as the words were; they share the key, and each
// keeps its anchor as far from it as the first, so every line says the same place from the point named.
void splitLines(std::vector<Item>& items, double scale) {
  if (std::none_of(items.begin(), items.end(), [](const Item& i) { return i.kind == Item::Kind::Text && i.text.find('\n') != std::string::npos; }))
    return;
  std::vector<Item> out;
  out.reserve(items.size() + 8);
  for (Item& i : items) {
    if (i.kind != Item::Kind::Text || i.points.empty() || i.text.find('\n') == std::string::npos) {
      out.push_back(std::move(i));
      continue;
    }
    std::vector<std::string> lines(1);
    for (const char c : i.text) {
      if (c == '\n') lines.emplace_back();
      else lines.back() += c;
    }
    const double h = i.height * scale, step = kLineStep * h;
    // Up by half the block for words about their point's height; else the first line where one line would be.
    const double first = i.vAlign == 1 ? (static_cast<double>(lines.size()) - 1) * step / 2 : 0.0;
    const gp_Vec2d up(-std::sin(i.angle), std::cos(i.angle));
    for (std::size_t k = 0; k < lines.size(); ++k) {
      Item line = i;
      line.text = lines[k];
      line.labelLine = static_cast<int>(k);
      const gp_Vec2d shift = up * (first - static_cast<double>(k) * step);
      line.points.front().Translate(shift);
      line.labelAnchor.Translate(shift);
      out.push_back(std::move(line));
    }
  }
  items = std::move(out);
}
// The extent a drawing is laid on its paper by: what the person moved by hand does not count (the point it names does),
// so moving a word moves that word only, never the whole drawing on its paper.
void layoutExtentOf(const Item& i, double scale, Box& box) {
  if (i.byHand) {
    if (!i.labelKey.empty()) box.add(i.labelAnchor);
    return;
  }
  extentOf(i, scale, box);
}

// The point of a word's box nearest to `from` (for a leader to a word moved by hand).
gp_Pnt2d nearestOnWord(const Item& word, const gp_Pnt2d& from, double scale) {
  Box box;
  extentOf(word, scale, box);
  if (box.empty()) return word.points.empty() ? from : word.points.front();
  return gp_Pnt2d(std::clamp(from.X(), box.x0, box.x1), std::clamp(from.Y(), box.y0, box.y1));
}

// A dimension: extension lines, the dimension line with ticks, the value.
void dimension(std::vector<Item>& out, const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Vec2d& offset,
               const std::string& value, double s, double valueHeight = 2.5) {
  const gp_Pnt2d da(a.XY() + offset.XY()), db(b.XY() + offset.XY());
  if (da.Distance(db) < 1e-9) return;
  if (offset.Magnitude() > 1e-9) {
    const gp_Vec2d o = offset.Normalized();
    out.push_back(line(Pen::Dimension, gp_Pnt2d(a.XY() + o.XY() * (1.0 * s)), gp_Pnt2d(da.XY() + o.XY() * (1.5 * s))));
    out.push_back(line(Pen::Dimension, gp_Pnt2d(b.XY() + o.XY() * (1.0 * s)), gp_Pnt2d(db.XY() + o.XY() * (1.5 * s))));
  }
  out.push_back(line(Pen::Dimension, da, db));
  // Ticks: short 45 degree strokes (architectural dimensions).
  const gp_Vec2d d = gp_Vec2d(da, db).Normalized();
  const gp_Vec2d tick = (d + gp_Vec2d(-d.Y(), d.X())).Normalized() * (1.2 * s);
  for (const gp_Pnt2d& p : {da, db}) {
    out.push_back(line(Pen::Dimension, gp_Pnt2d(p.XY() - tick.XY()), gp_Pnt2d(p.XY() + tick.XY())));
  }
  double angle = std::atan2(d.Y(), d.X());
  if (angle > M_PI / 2 + 1e-9) angle -= M_PI;
  if (angle < -M_PI / 2 + 1e-9) angle += M_PI;
  const gp_Vec2d up(-std::sin(angle), std::cos(angle));
  const gp_Pnt2d mid((da.XY() + db.XY()) / 2 + up.XY() * (1.0 * s));
  out.push_back(text(Pen::Dimension, mid, value, valueHeight, 1, 0, angle));
}

constexpr double kLabelGap = 0.8;  // paper mm

// Lane hdraw (例題H の最後の比べ #18): a line broken inside a number or a word ("6.9" / "5m") is broken before it: the run
// of half-width letters and figures at the end of `line` (when `next` goes on with one) is taken off and returned, to
// start the next line. Nothing taken when the run is most of the line (a long key or path is broken as it was).
bool halfWidthWord(unsigned char c) { return std::isalnum(c) || c == '.' || c == ',' || c == '_' || c == '%' || c == '+' || c == '-'; }
std::string carryWord(std::string& line, unsigned char next) {
  if (line.empty() || !halfWidthWord(next) || !halfWidthWord(static_cast<unsigned char>(line.back()))) return {};
  std::size_t start = line.size();
  while (start > 0 && halfWidthWord(static_cast<unsigned char>(line[start - 1]))) --start;
  if (start == 0 || line.size() - start > 16) return {};
  std::string carry = line.substr(start);
  line.erase(start);
  return carry;
}

// Lane drawpolish2 (行頭・行末の禁則, JIS X 4051 行頭禁則文字・行末禁則文字): a mark that closes what is before it does not start a
// line, one that opens what is after it does not end one (the notes beside a drawing began lines with 「。」「）。」「」に」).
std::string characterAt(const std::string& text, std::size_t at) {
  std::size_t end = at + 1;
  while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) ++end;
  return at < text.size() ? text.substr(at, end - at) : std::string();
}
bool closingMark(const std::string& c) {
  static const char* const marks[] = {"。", "、", "）", "」", "』", "】", "〕", "・", "，", "．", "：", "；", ")", ","};
  return std::any_of(std::begin(marks), std::end(marks), [&](const char* m) { return c == m; });
}
bool openingMark(const std::string& c) {
  static const char* const marks[] = {"（", "「", "『", "【", "〔", "("};
  return std::any_of(std::begin(marks), std::end(marks), [&](const char* m) { return c == m; });
}
// What goes on to the next line so that `next` may follow it: the closing marks at the end of the line and the character
// (or the figures and letters) they close, and the opening marks at its end. Nothing within `keep` bytes; nothing when the
// line is all of it.
std::string carryMarks(std::string& line, const std::string& next, std::size_t keep) {
  std::size_t at = line.size();
  const auto before = [&](std::size_t end) {
    std::size_t start = end - 1;
    while (start > keep && (static_cast<unsigned char>(line[start]) & 0xC0) == 0x80) --start;
    return start;
  };
  if (closingMark(next)) {
    while (at > keep && closingMark(characterAt(line, before(at)))) at = before(at);
    if (at <= keep) return {};
    at = before(at);
    if (halfWidthWord(static_cast<unsigned char>(line[at])))
      while (at > keep && halfWidthWord(static_cast<unsigned char>(line[at - 1]))) --at;
  }
  while (at > keep && openingMark(characterAt(line, before(at)))) at = before(at);
  if (at <= keep || at == line.size() || line.size() - at > 24) return {};
  std::string carry = line.substr(at);
  line.erase(at);
  return carry;
}

// Lane look1 (製図の慣行: 注記の行は語の切れ目で折る): a note's line full, the part after its last break within the last 12
// characters (after 、。・／：）, a space) goes on to the next line, so a word is not cut in two (「踏」「面」: a reader, and the
// set's checks of the words a sheet states, read it whole). Nothing within `keep` bytes (a line's own indent) is a break.
std::string carryPhrase(std::string& line, std::size_t keep) {
  static const char* const breaks[] = {"、", "。", "・", "／", "：", "）", ")", " ", "　", "，", ","};
  std::size_t at = line.size();
  for (int chars = 0; at > keep && chars < 12; ++chars) {
    std::size_t start = at - 1;
    while (start > keep && (static_cast<unsigned char>(line[start]) & 0xC0) == 0x80) --start;  // the character's first byte
    const std::string c = line.substr(start, at - start);
    for (const char* b : breaks)
      if (c == b) {
        if (c == "," && at < line.size() && std::isdigit(static_cast<unsigned char>(line[at]))) break;  // lane readfix: 「7,280」
        if (at == line.size() || start <= keep) return {};  // the line ends at a break already, or nothing would be left
        if (closingMark(characterAt(line, at))) break;  // lane drawpolish2: 「（A）」に」 is not broken before its 」
        std::string carry = line.substr(at);
        line.erase(at);
        return carry;
      }
    at = start;
  }
  return {};
}

// Lane look1 (SumiCAD との比べ §3-7「注が文字の壁」, 製図の慣行: 注記は番号を付けて書く): two notes or more are numbered
// 注1, 注2 ... in the order they are given (a margin's word written as a key keeps its 「注n：」, its number after these),
// and the lines a note wraps to stand in from its number (a hanging indent), so each note reads as one and where the next
// begins shows. The number and the indent are outside the line's length: a note wraps as it did, into as many lines,
// so the drawing keeps its room and its scale (an elevation with more lines ran off its paper and lost its road slant
// to a sheet of its own). A single note as before. Only the layout of the words: every note is kept.
std::vector<std::string> numberedNotes(const std::vector<std::string>& sheetNotes, int perLine) {
  std::vector<std::string> lines;
  const bool numbered = sheetNotes.size() >= 2;
  int number = 0;
  for (const auto& given : sheetNotes) {  // lane hlast: with the margin's words written as keys
    std::string note = paperWords(given);  // lane hdraw: wrapped as it is written
    if (given == detail::kUnlessTold) {  // lane plainframe1: over the notes, not one of them
      lines.push_back(note);
      continue;
    }
    int indent = 0;  // characters the lines after the first stand in
    std::size_t numberDigits = 0;  // half-width figures of its number (the indent's width follows them)
    if (numbered) {
      // 「注n：」 of a margin's key: its own number, the indent under its words
      std::size_t digits = 0;
      const std::string mark = "注", colon = "：";
      if (note.rfind(mark, 0) == 0)
        while (mark.size() + digits < note.size() && std::isdigit(static_cast<unsigned char>(note[mark.size() + digits]))) ++digits;
      if (digits > 0 && note.compare(mark.size() + digits, colon.size(), colon) == 0) {
        note = note.substr(0, mark.size() + digits) + "　" + note.substr(mark.size() + digits + colon.size());
        numberDigits = digits;
        indent = 2 + static_cast<int>(digits);
      } else {
        const std::string prefix = "注" + std::to_string(++number);
        note = prefix + "　" + note;
        numberDigits = prefix.size() - mark.size();
        indent = 2 + static_cast<int>(numberDigits);
      }
    }
    // as wide as 「注n　」 in the sheet's font: 注 and the space full width, each figure half
    const std::string pad = indent == 0 ? std::string() : "　" + std::string(numberDigits, ' ') + "　";
    std::string line;
    int count = -indent;  // lane look1: its number is outside the length
    for (std::size_t i = 0; i < note.size(); ++i) {
      const unsigned char c = static_cast<unsigned char>(note[i]);
      if ((c & 0xC0) != 0x80 && count++ == perLine) {
        std::string carry = carryMarks(line, characterAt(note, i), pad.size());  // lane drawpolish2
        if (carry.empty()) carry = carryWord(line, c);  // lane hdraw: not inside a number
        if (carry.empty()) carry = carryPhrase(line, pad.size());  // lane look1: not inside a word
        carry = carryMarks(line, carry.empty() ? characterAt(note, i) : characterAt(carry, 0), pad.size()) + carry;
        lines.push_back(line);
        std::size_t carried = 0;  // its characters
        for (unsigned char b : carry) carried += (b & 0xC0) != 0x80;
        count = 1 + static_cast<int>(carried);
        line = pad + std::move(carry);
      }
      line += static_cast<char>(c);
    }
    if (!line.empty() && line != pad) lines.push_back(line);
  }
  return lines;
}

// Lane plainelev1: two ground levels close together on the two sides of the drawing, where the paper has the room.
struct GroundsApart {
  bool allowed = true, used = false;
};
thread_local GroundsApart groundsApart;

template <typename IsClear>
bool findNearbyPosition(Item& label, double scale, int maxSteps, IsClear isClear) {
  const gp_Pnt2d original = label.points.front();
  constexpr double step = 3.5;  // paper mm
  // Try positions along the axes, diagonals and the spaces between them.
  for (int ring = 1; ring <= maxSteps; ++ring) {
    for (int x = 0; x <= ring; ++x) {
      const int y = ring - x;
      const std::array<gp_Vec2d, 4> offsets{
          gp_Vec2d(x, y), gp_Vec2d(x, -y), gp_Vec2d(-x, y), gp_Vec2d(-x, -y)};
      for (const gp_Vec2d& offset : offsets) {
        label.points.front() = original.Translated(offset.Multiplied(step * scale));
        if (isClear(label)) return true;
      }
    }
  }
  label.points.front() = original;
  return false;
}

void placeRoomTags(std::vector<Item>& items, const std::vector<View::RoomTag>& tags, double scale,
                   std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>& blanks, std::vector<View::BracingMark>& outside,
                   const std::string& drawing, const std::map<std::string, gp_Vec2d>& placed,
                   const std::map<std::string, LabelEdit>& edits = {}) {
  for (const auto& tag : tags) {
    Item& slot = items[tag.item];
    Item label = std::exchange(slot, Item{});
    // docs/365: where the person put it, if they did (the words then go where they were put, as they are).
    label.labelAnchor = label.points.front();
    label.labelKey = labelKey(drawing, "room", label.text, label.labelAnchor);
    if (const auto it = placed.find(label.labelKey); it != placed.end()) {
      label.points.front() = label.labelAnchor.Translated(it->second * scale);
      label.byHand = true;  // lane f6
      breakWords(label, edits);
      slot = std::move(label);
      continue;
    }
    // docs/356: the grid lines are not in the way (they stop at the words afterwards, docs/353), and as far as 16
    // steps (the bracing plans' rooms have the side parts' dashed boxes and the walls across).
    std::vector<Item> notGrid;
    for (const Item& i : items)
      if (i.pen != Pen::Grid) notGrid.push_back(i);
    const auto fits = [&](const Item& candidate) {
      return textFitsInside(candidate, tag.outline, scale, kLabelGap) && textIsClear(candidate, notGrid, scale, kLabelGap);
    };
    if (!fits(label) && !findNearbyPosition(label, scale, 16, fits)) {
      // docs/356: a name too long for its room at its height is tried again smaller (2.5 mm, as the other words);
      // kept where it was when that does not fit either.
      Item smaller = label;
      smaller.height = std::min(label.height, 2.5);
      if (smaller.height < label.height && (fits(smaller) || findNearbyPosition(smaller, scale, 16, fits))) {
        label = smaller;
      } else {
        // Last, over the dashed lines only (the side parts' boxes, the walls left out of the calculation): placed
        // clear of every other line, the dashed ones under it stopping at its box, as if it were written on white.
        std::vector<Item> solid;
        for (const Item& i : notGrid)
          if (i.pen != Pen::Hidden) solid.push_back(i);
        const auto overDashes = [&](const Item& candidate) {
          return textFitsInside(candidate, tag.outline, scale, kLabelGap) && textIsClear(candidate, solid, scale, kLabelGap);
        };
        Item over = smaller;
        if (overDashes(over) || findNearbyPosition(over, scale, 16, overDashes)) {
          label = over;
          const double w = textWidth(label.text, label.height) * scale, h = label.height * scale;
          const gp_Pnt2d c = label.points.front();
          blanks.push_back({gp_Pnt2d(c.X() - w / 2 - 0.5 * scale, c.Y() - h / 2 - 0.5 * scale),
                            gp_Pnt2d(c.X() + w / 2 + 0.5 * scale, c.Y() + h / 2 + 0.5 * scale)});
        } else {
          // docs/357: a room with no place for its name at all (a hall over its stair): written where the sheet is
          // clear, with a leader to the room's marker, as the plans do (docs/354).
          outside.push_back({label.points.front(), label.text, 2.5, false, true});
          label.text.clear();
        }
      }
    }
    slot = std::move(label);
  }
}

// Whether a point is inside a polygon (even-odd).
bool insidePolygon(const gp_Pnt2d& p, const std::vector<gp_Pnt2d>& polygon) {
  bool in = false;
  for (std::size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++) {
    const gp_Pnt2d& a = polygon[i];
    const gp_Pnt2d& b = polygon[j];
    if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

// Lane hdraw (オーナー 2026-12-07): a leader as a bent line of one knee, from the point `a` to the words in `box` (sheet
// units): a straight line at the words' middle height out from their end nearer the point, and a slanted line from the
// point at `angle` (else the next steeper of the angles on offer, else the next shallower) up to where it meets that
// straight line. Each keeps its own angle however far the words are (moved by hand or laid out): the slant only grows
// longer along its angle and the straight line along the horizontal, so leaders put in order stay parallel. Only the
// slanted part stops short of other words; a small circle on the point.
// Lane f6: `side` 1 / 2: out of the words' left / right end whichever side the point is (the person's choice); 0: the
// end nearer the point.
std::vector<Item> bentLeader(const gp_Pnt2d& a, const Box& box, int angle, double scale, const std::vector<const Item*>& words,
                             bool dot = true, int side = 0, bool seekClear = false) {
  std::vector<Item> out;
  const double y = (box.y0 + box.y1) / 2;
  const bool nearerLeft = a.X() < (box.x0 + box.x1) / 2;
  const bool left = side == 1 || (side != 2 && nearerLeft);
  const gp_Pnt2d start(left ? box.x0 - 1.0 * scale : box.x1 + 1.0 * scale, y);  // clear of its own words (the check's 0.8)
  const double dy = std::abs(y - a.Y());
  std::vector<int> order{angle};
  for (const int g : doc::leaderAngles())
    if (g > angle) order.push_back(g);
  for (auto it = doc::leaderAngles().rbegin(); it != doc::leaderAngles().rend(); ++it)
    if (*it < angle) order.push_back(*it);
  gp_Pnt2d knee(a.X(), y);
  if (left != nearerLeft) {
    // Lane f6: out of the end away from the point (the person's choice): the slant runs on past the words to a knee
    // beyond that end, the straight part comes back to the end: still one knee. At the angle chosen when the knee then
    // lies beyond the end (else the next angle that does; else just beyond the end, as steep as that makes it).
    knee.SetX(start.X() + (left ? -1.5 : 1.5) * scale);
    for (const int g : order) {
      const double run = dy / std::tan(g * M_PI / 180.0);
      const double x = a.X() + (left ? -run : run);
      if ((left && x <= start.X() - 1.5 * scale) || (!left && x >= start.X() + 1.5 * scale)) {
        knee.SetX(x);
        break;
      }
    }
  } else {
    // Lane drawpolish1 (`seekClear`): at the first angle whose two lines run through no other words (cut there, what is left
    // of the leader stands away from its words or its point: 外構図の「東の塀」); none such: the first there is room for.
    const auto whole = [&](const gp_Pnt2d& p, const gp_Pnt2d& q) {
      const auto parts = clearOfText(p, q, words, scale, 1.5);
      return p.Distance(q) < 1e-9 || (parts.size() == 1 && parts.front().first.Distance(p) < 1e-6 && parts.front().second.Distance(q) < 1e-6);
    };
    const gp_Pnt2d clearEnd(start.X() + (left ? -0.7 : 0.7) * scale, y);  // short of its own words' 1.5 mm
    bool found = false;
    if (seekClear) order.insert(order.end(), {80, 85});  // straight down past words right beside the point
    for (const int g : order) {
      const double run = dy / std::tan(g * M_PI / 180.0);
      const double x = a.X() + (left ? run : -run);  // from the point towards the words
      if (left ? start.X() - x < 1.5 * scale : x - start.X() < 1.5 * scale) continue;
      if (!found) knee.SetX(x);
      found = true;
      if (!seekClear) break;
      if (const gp_Pnt2d k(x, y); whole(a, k) && whole(k, clearEnd)) {
        knee = k;
        break;
      }
    }
  }
  if (start.Distance(knee) > 1e-9)
    for (const auto& [p, q] : clearOfText(knee, start, words, scale, 1.5)) out.push_back(line(Pen::Text, p, q));
  if (a.Distance(knee) > 0.3 * scale)
    for (const auto& [p, q] : clearOfText(a, knee, words, scale, 1.5)) out.push_back(line(Pen::Text, p, q));
  // The circle only where it is clear of other words (a column's number, a grid's spacing stand on the points marked).
  bool onWords = false;
  for (const Item* w : words) {
    Box wb;
    extentOf(*w, scale, wb);
    const double g = 1.5 * scale;
    if (!wb.empty() && a.X() >= wb.x0 - g && a.X() <= wb.x1 + g && a.Y() >= wb.y0 - g && a.Y() <= wb.y1 + g) onWords = true;
  }
  if (dot && !onWords) out.push_back(circle(Pen::Text, a, 0.35 * scale));
  return out;
}

// Lane sectab (例題H の 2 回目の比べ 申2): a mark kept within its box (BracingMark::within): where it is when clear, else the
// nearest clear place inside the box, else where it was (inside: clamped into the box). Never out of it.
bool placeWithinBox(Item& label, const View::BracingMark& mark, const std::vector<Item>& items, double scale, bool fine = true) {
  const double w = textWidth(label.text, label.height) * scale / 2 + 0.5 * scale, h = label.height * scale / 2 + 0.5 * scale;
  const double bx0 = std::min(mark.lo.X(), mark.hi.X()), bx1 = std::max(mark.lo.X(), mark.hi.X());
  const double by0 = std::min(mark.lo.Y(), mark.hi.Y()), by1 = std::max(mark.lo.Y(), mark.hi.Y());
  // The centre's room (a name wider or taller than the box: its middle, across that way).
  const double x0 = bx0 + w <= bx1 - w ? bx0 + w : (bx0 + bx1) / 2, x1 = bx0 + w <= bx1 - w ? bx1 - w : (bx0 + bx1) / 2;
  const double y0 = by0 + h <= by1 - h ? by0 + h : (by0 + by1) / 2, y1 = by0 + h <= by1 - h ? by1 - h : (by0 + by1) / 2;
  const auto inside = [&](const Item& candidate) {
    const gp_Pnt2d& c = candidate.points.front();
    return c.X() >= x0 - 1e-6 && c.X() <= x1 + 1e-6 && c.Y() >= y0 - 1e-6 && c.Y() <= y1 + 1e-6;
  };
  std::vector<Item> notGrid;  // as a room's name: over the grid and dashed lines (they stop at it)
  for (const Item& i : items)
    if (i.pen != Pen::Grid && i.pen != Pen::Hidden) notGrid.push_back(i);
  const auto isClear = [&](const Item& candidate) { return inside(candidate) && textIsClear(candidate, notGrid, scale, kLabelGap); };
  label.points.front() = gp_Pnt2d(std::clamp(mark.at.X(), x0, x1), std::clamp(mark.at.Y(), y0, y1));
  const gp_Pnt2d start = label.points.front();
  if (isClear(label) || findNearbyPosition(label, scale, 24, isClear)) return true;
  if (!fine) {  // lane drawfix: near its place only
    label.points.front() = start;
    return false;
  }
  // Lane hlast (例題H の 3 回目の比べ 見1): the whole box, finely (1 mm across, 0.5 mm up and down), the nearest clear place to
  // the point: the steps of 3.5 mm went over the narrow bands a room's name fits in (over a door's head, under the ceiling,
  // beside the door), and the name stayed on the door's frame or the stair. Only the lines near the box are looked at.
  std::vector<Item> near;
  for (const Item& i : notGrid) {
    Box b;
    extentOf(i, scale, b);
    if (!b.empty() && b.x1 >= bx0 - 2 * w && b.x0 <= bx1 + 2 * w && b.y1 >= by0 - 2 * h && b.y0 <= by1 + 2 * h) near.push_back(i);
  }
  // At its height, then (as a plan's room name, docs/356) a little smaller, never under 2.5 mm (lane draftfix2, A-7: it
  // was 2.0).
  const double smallest = std::min(label.height, doc::kReadableTextHeight);
  for (const double height : {label.height, smallest}) {
    Item l = label;
    l.height = height;
    const double lw = textWidth(l.text, height) * scale / 2 + 0.5 * scale, lh = height * scale / 2 + 0.5 * scale;
    const double sx0 = bx0 + lw <= bx1 - lw ? bx0 + lw : (bx0 + bx1) / 2, sx1 = bx0 + lw <= bx1 - lw ? bx1 - lw : (bx0 + bx1) / 2;
    const double sy0 = by0 + lh <= by1 - lh ? by0 + lh : (by0 + by1) / 2, sy1 = by0 + lh <= by1 - lh ? by1 - lh : (by0 + by1) / 2;
    std::optional<gp_Pnt2d> best;
    double bestD = 1e300;
    for (double x = sx0; x <= sx1 + 1e-6; x += 1.0 * scale)
      for (double y = sy0; y <= sy1 + 1e-6; y += 0.5 * scale) {
        const double d = std::hypot(x - start.X(), y - start.Y());
        if (d >= bestD) continue;
        l.points.front() = gp_Pnt2d(x, y);
        if (textIsClear(l, near, scale, kLabelGap)) best = l.points.front(), bestD = d;
      }
    if (best) {
      label.height = height;
      label.points.front() = *best;
      return true;
    }
    if (height == smallest) break;
  }
  label.points.front() = start;
  return false;
}

// Lane layout (オーナー 2026-12-07「引出線の引っ張り方を ￣＼ こうして、引っ張ってきれいに並べれば全て解決する」「普通そうする」):
// words that have no place in the drawing (a room's name in a room full of lines, a note with nothing clear near its
// point) are laid in the margin, one under another in a column beside the drawing, in the order of the points they name,
// each led back by the bent line of one knee (bentLeader). How it keeps the leaders from crossing:
// - a word goes to the column on the side of the drawing its point is on (left / right of the middle), and above its
//   point when the point is in the upper half (below it in the lower half): the four groups' leaders keep to their own
//   quarter (left of / right of, above / below their points), so leaders of two groups never meet;
// - in a group all slants are parallel (the one angle), so two slants never cross; the words are stacked in the order
//   of the lines the slants lie on (the line furthest out and down lowest, for a group above its points): then a
//   leader's straight part, running out from its knee to the column, passes only slants lying inside its own line (left
//   of its knee for the right column), never one it would cut;
// - the column stands beyond the drawing and every knee (4 mm), so each straight part is at least 1.5 mm long at the
//   angle chosen and the slant keeps its angle (bentLeader takes the next angle only when that is not so).
// Returns the leaders (point, the words' anchor) for the caller to draw with bentLeader; the words are added to items.
std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> layInMargin(std::vector<Item>& items, std::vector<std::pair<gp_Pnt2d, Item>> words,
                                                       double scale, int angle) {
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> leaders;
  if (words.empty()) return leaders;
  Box drawing;
  for (const Item& i : items) extentOf(i, scale, drawing);
  for (const auto& w : words) drawing.add(w.first);
  if (drawing.empty()) return leaders;
  const double cot = 1.0 / std::tan(angle * M_PI / 180.0);
  const double midX = (drawing.x0 + drawing.x1) / 2, midY = (drawing.y0 + drawing.y1) / 2;
  const double gap = 1.0 * scale;  // between two words of the column (the sheet check looks at 0.8)
  // Lane hlast: the level lines across the drawing a leader's straight part must not lie on (the grid lines, the
  // section cut lines: both drawn with the grid's pen), as their heights.
  std::vector<double> crossLines;
  for (const Item& i : items)
    if (i.pen == Pen::Grid && i.kind == Item::Kind::Line && i.points.size() == 2 &&
        std::abs(i.points[0].Y() - i.points[1].Y()) < 0.1 * scale && std::abs(i.points[0].X() - i.points[1].X()) > 5.0 * scale)
      crossLines.push_back(i.points[0].Y());
  const auto onCrossLine = [&](double y) {
    // 1.5 mm: as far as a leader is drawn short of other words, so the two lines are seen as two.
    return std::any_of(crossLines.begin(), crossLines.end(), [&](double g) { return std::abs(g - y) < 1.5 * scale; });
  };
  // Lane drawpolish1: a row whose straight part would run through words standing there: the leader stops short of them, and
  // what was left of it stood away from its own words (外構図の「東の塀」).
  std::vector<Item> written;
  for (const Item& i : items)
    if (i.kind == Item::Kind::Text) written.push_back(i);
  std::vector<const Item*> writtenPointers;
  for (const Item& i : written) writtenPointers.push_back(&i);
  const auto throughWords = [&](double y, const gp_Pnt2d& point, bool right) {
    const gp_Pnt2d knee(point.X() + (right ? 1.0 : -1.0) * std::abs(y - point.Y()) * cot, y);
    const gp_Pnt2d end(right ? std::max(knee.X(), drawing.x1) : std::min(knee.X(), drawing.x0), y);
    if (knee.Distance(end) < 1e-9) return false;
    const auto parts = clearOfText(knee, end, writtenPointers, scale, 1.6);
    return parts.size() != 1 || parts.front().first.Distance(knee) > 1e-6 || parts.front().second.Distance(end) > 1e-6;
  };
  for (const bool right : {false, true}) {
    std::vector<double> ys(words.size(), 0.0);
    std::vector<std::size_t> side;
    double reach = right ? drawing.x1 + 4.0 * scale : drawing.x0 - 4.0 * scale;  // the column's near edge
    double downTop = -1e300;
    for (const bool up : {false, true}) {
      std::vector<std::size_t> group;
      for (std::size_t k = 0; k < words.size(); ++k)
        if ((words[k].first.X() >= midX) == right && (words[k].first.Y() >= midY) == up) group.push_back(k);
      if (group.empty()) continue;
      const double sx = right ? 1.0 : -1.0, sy = up ? 1.0 : -1.0;
      // The line each slant lies on, measured across the slants: the largest is the one furthest out and down.
      const auto across = [&](std::size_t k) { return sx * words[k].first.X() - sy * words[k].first.Y() * cot; };
      std::stable_sort(group.begin(), group.end(), [&](std::size_t a, std::size_t b) { return across(a) > across(b); });
      double edge = up ? downTop : 1e300;  // the last word's far edge (its top for a group going up)
      for (const std::size_t k : group) {
        const double h = words[k].second.height * scale;
        const double a = words[k].first.Y();
        // Lane hlast (例題H の 3 回目の比べ 見14): never level with its point: a leader with no bend lay along the grid line
        // or the section's cut line through the point (納戸 on Y6, キッチン on A-A's line) and could not be told from it. Half
        // a line off its point at least, so it always bends; then further out while its straight part would lie on a grid
        // or cut line (they are lines the leaders keep off, as the words keep off the drawing's lines). Each word only
        // moves outwards (up for the group going up), so the order the groups are stacked in, and so the uncrossed
        // leaders, hold.
        const double rise = h / 2 + 0.5 * scale;
        double y = up ? std::max(a + rise, edge + gap + h / 2) : std::min(a - rise, edge - gap - h / 2);
        for (int t = 0; t < 40 && onCrossLine(y); ++t) y += sy * 0.5 * scale;
        for (int t = 0; t <= 30; ++t)  // lane drawpolish1: 15 mm at most, else where it was
          if (const double o = y + sy * t * 0.5 * scale; !onCrossLine(o) && !throughWords(o, words[k].first, right)) {
            y = o;
            break;
          }
        ys[k] = y;
        edge = up ? y + h / 2 : y - h / 2;
        if (!up) downTop = std::max(downTop, y + h / 2);
        const double knee = words[k].first.X() + sx * std::abs(y - a) * cot;
        reach = right ? std::max(reach, knee + 4.0 * scale) : std::min(reach, knee - 4.0 * scale);
        side.push_back(k);
      }
    }
    for (const std::size_t k : side) {
      Item label = words[k].second;
      label.hAlign = right ? 0 : 2;
      label.vAlign = 1;
      label.points.front() = gp_Pnt2d(reach, ys[k]);
      label.aside = true;  // lane hlast
      leaders.emplace_back(words[k].first, label.points.front());
      items.push_back(std::move(label));
    }
  }
  return leaders;
}

// Lane hlast (例題H の 3 回目の比べ 申9・見5・見15): the drawn lines a site plan's leader must not cross (the building's outline
// and the seen lines, the dimensions' lines), as segments.
std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> sitePlanLines(const std::vector<Item>& items) {
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out;
  for (const Item& i : items) {
    if (i.pen != Pen::Visible && i.pen != Pen::Cut && i.pen != Pen::Dimension) continue;
    if (i.pen == Pen::Visible && i.width > 0 && i.width < 0.2) continue;  // lane siteplan1: the roofs' thin lines, as when they were dashed
    if (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) continue;
    for (std::size_t k = 0; k + 1 < i.points.size(); ++k) out.push_back({i.points[k], i.points[k + 1]});
    if (i.kind == Item::Kind::Polyline && i.closed && i.points.size() > 2) out.push_back({i.points.back(), i.points.front()});
  }
  return out;
}
// Whether the segment p-q crosses one of `lines`, what is within `skip` of p not counted (the lines through the point it
// names).
bool crossesAny(const gp_Pnt2d& p, const gp_Pnt2d& q, const std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>& lines, double skip) {
  const double length = p.Distance(q);
  if (length <= skip) return false;
  const gp_Pnt2d from(p.XY() + (q.XY() - p.XY()) * (skip / length));
  const auto orient = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c) {
    return (b.X() - a.X()) * (c.Y() - a.Y()) - (b.Y() - a.Y()) * (c.X() - a.X());
  };
  for (const auto& [a, b] : lines)
    if (orient(from, q, a) * orient(from, q, b) < 0 && orient(a, b, from) * orient(a, b, q) < 0) return true;
  return false;
}

// Lane drawmarks (M-8, docs/lanes/drawmarks.md): the members' lines a member mark's leader must not cross (MK-1): the
// seen, cut and hidden lines of the view (not the grid, levels, dimensions or words), each with its box, so a leader is
// tried against the few near it.
struct MemberLines {
  MemberLines() = default;
  explicit MemberLines(const std::vector<Item>& items);
  // Whether p→q crosses one of them: its part inside `body` (its own member) and `root` from p not counted.
  bool crosses(const gp_Pnt2d& p, const gp_Pnt2d& q, const std::vector<gp_Pnt2d>& body, double root) const;
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> segments;
};
MemberLines::MemberLines(const std::vector<Item>& items) {
  for (const Item& i : items) {
    if (i.pen != Pen::Visible && i.pen != Pen::Cut && i.pen != Pen::Hidden) continue;
    if (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) continue;
    const auto add = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) { segments.push_back({a, b}); };
    for (std::size_t k = 0; k + 1 < i.points.size(); ++k) add(i.points[k], i.points[k + 1]);
    if (i.kind == Item::Kind::Polyline && i.closed && i.points.size() > 2) add(i.points.back(), i.points.front());
  }
}
// How far along p→q the segment stays inside the convex outline `body` from p (0 when p is outside it).
bool withinOutline(const gp_Pnt2d& p, const std::vector<gp_Pnt2d>& body, double grow);
double insideFrom(const gp_Pnt2d& p, const gp_Pnt2d& q, const std::vector<gp_Pnt2d>& body) {
  if (body.size() < 3) return 0.0;
  const auto cross = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c) {
    return (b.X() - a.X()) * (c.Y() - a.Y()) - (b.Y() - a.Y()) * (c.X() - a.X());
  };
  // Inside: on one side of every edge (either winding).
  int sign = 0;
  for (std::size_t k = 0; k < body.size(); ++k) {
    const double c = cross(body[k], body[(k + 1) % body.size()], p);
    if (std::abs(c) < 1e-9) continue;
    const int here = c > 0 ? 1 : -1;
    if (sign != 0 && here != sign) return 0.0;
    sign = here;
  }
  // The last crossing of p→q with an edge (the way out).
  double out = 1.0;
  bool any = false;
  const double dx = q.X() - p.X(), dy = q.Y() - p.Y();
  for (std::size_t k = 0; k < body.size(); ++k) {
    const gp_Pnt2d& a = body[k];
    const gp_Pnt2d& b = body[(k + 1) % body.size()];
    const double ex = b.X() - a.X(), ey = b.Y() - a.Y();
    const double d = dx * ey - dy * ex;
    if (std::abs(d) < 1e-12) continue;
    const double t = ((a.X() - p.X()) * ey - (a.Y() - p.Y()) * ex) / d;
    const double u = ((a.X() - p.X()) * dy - (a.Y() - p.Y()) * dx) / d;
    if (t > 1e-9 && u >= -1e-9 && u <= 1 + 1e-9) {
      out = any ? std::max(out, std::min(t, 1.0)) : std::min(t, 1.0);
      any = true;
    }
  }
  // No way out past p: the whole of it inside (q inside too), or it leaves from p itself (p on the outline, as a
  // member's mark at the middle of its top face: a lintel's, a joist's).
  if (!any) return withinOutline(q, body, 0.0) ? p.Distance(q) : 0.0;
  return out * p.Distance(q);
}
bool MemberLines::crosses(const gp_Pnt2d& p, const gp_Pnt2d& q, const std::vector<gp_Pnt2d>& body, double root) const {
  // The part inside its own member, and `root` beyond (its outline where the leader leaves it), are not counted.
  const double skip = std::max(root, insideFrom(p, q, body) + (body.size() >= 3 ? root * 0.5 : 0.0));
  const double length = p.Distance(q);
  if (length <= skip) return false;
  const gp_Pnt2d from(p.XY() + (q.XY() - p.XY()) * (skip / length));
  const double x0 = std::min(from.X(), q.X()), x1 = std::max(from.X(), q.X()), y0 = std::min(from.Y(), q.Y()), y1 = std::max(from.Y(), q.Y());
  const auto orient = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c) {
    return (b.X() - a.X()) * (c.Y() - a.Y()) - (b.Y() - a.Y()) * (c.X() - a.X());
  };
  for (const auto& [a, b] : segments) {
    if (std::max(a.X(), b.X()) < x0 || std::min(a.X(), b.X()) > x1 || std::max(a.Y(), b.Y()) < y0 || std::min(a.Y(), b.Y()) > y1) continue;
    if (orient(from, q, a) * orient(from, q, b) < 0 && orient(a, b, from) * orient(a, b, q) < 0) return true;
  }
  return false;
}
// Whether p is inside the convex outline `body` or within `grow` of it.
bool withinOutline(const gp_Pnt2d& p, const std::vector<gp_Pnt2d>& body, double grow) {
  if (body.size() < 3) return false;
  int sign = 0;
  bool in = true;
  for (std::size_t k = 0; k < body.size() && in; ++k) {
    const gp_Pnt2d& a = body[k];
    const gp_Pnt2d& b = body[(k + 1) % body.size()];
    const double c = (b.X() - a.X()) * (p.Y() - a.Y()) - (b.Y() - a.Y()) * (p.X() - a.X());
    if (std::abs(c) < 1e-9) continue;
    const int here = c > 0 ? 1 : -1;
    if (sign != 0 && here != sign) in = false;
    sign = here;
  }
  if (in) return true;
  for (std::size_t k = 0; k < body.size(); ++k) {
    const gp_Pnt2d& a = body[k];
    const gp_Pnt2d& b = body[(k + 1) % body.size()];
    const gp_Vec2d ab(a, b), ap(a, p);
    const double t = std::clamp(ab.Dot(ap) / std::max(ab.SquareMagnitude(), 1e-12), 0.0, 1.0);
    if (gp_Pnt2d(a.XY() + ab.XY() * t).Distance(p) <= grow) return true;
  }
  return false;
}
// Lane drawmarks (M-8, MK-2): the middles to try for words written on the member itself: its middle first, then along
// its length (the body's longer side) both ways, 2 mm on paper apart, while the words' middle stays on it.
std::vector<gp_Pnt2d> placesOnMember(const View::MemberMark& mark, double width, double height, double s) {
  std::vector<gp_Pnt2d> out;
  if (mark.body.size() < 3) return out;
  // The body's longest side gives the way along; its extent along that way the length.
  gp_Vec2d along(1, 0);
  double longest = 0.0;
  for (std::size_t k = 0; k < mark.body.size(); ++k) {
    const gp_Vec2d side(mark.body[k], mark.body[(k + 1) % mark.body.size()]);
    if (side.Magnitude() > longest) {
      longest = side.Magnitude();
      along = side;
    }
  }
  if (longest < 1e-9) return out;
  along.Normalize();
  if (along.X() < -1e-9 || (std::abs(along.X()) <= 1e-9 && along.Y() < 0)) along.Reverse();
  double lo = 0.0, hi = 0.0;
  for (const gp_Pnt2d& p : mark.body) {
    const double t = gp_Vec2d(mark.at, p).Dot(along);
    lo = std::min(lo, t);
    hi = std::max(hi, t);
  }
  // The words keep within the member's length where they can (a beam), else their middle does (a stud under them).
  const double half = std::abs(along.X()) * width / 2 + std::abs(along.Y()) * height / 2;
  double from = lo + half, to = hi - half;
  if (from > to) from = to = (lo + hi) / 2;
  const double step = 2.0 * s;
  out.push_back(mark.at.Translated(along * std::clamp(0.0, from, to)));
  for (double d = step; d <= std::max(to, -from) + 1e-9; d += step)
    for (const double t : {d, -d})
      if (t >= from - 1e-9 && t <= to + 1e-9) out.push_back(mark.at.Translated(along * t));
  return out;
}

// Lane f6 (docs/428 F6「どの字も動かせる」): every word of the drawing that has no key yet is given one, so the person can
// move it, break it, and (for a word moved away from where it was written) ask for a leader back to there. `byPlace`:
// the key from where the word is written (a drawing's own words, in the drawing's own millimetres: the same word when
// the drawing is made again); else from its count among the same words (the paper's words: notes, tables' cells, the
// title block, which move with the paper's size). Then the words the person broke are broken, and every broken word
// made lines.
void handWords(std::vector<Item>& items, const std::string& title, const char* kind, const SheetSpec& spec, double scale,
               int angle, bool byPlace) {
  std::map<std::string, int> seen;
  std::vector<std::pair<gp_Pnt2d, std::size_t>> led;
  for (std::size_t k = 0; k < items.size(); ++k) {
    Item& i = items[k];
    if (i.kind != Item::Kind::Text || i.points.empty() || i.text.empty()) continue;
    if (i.labelKey.empty()) {
      std::string key = byPlace ? labelKey(title, kind, i.text, i.points.front()) : title + "|" + kind + "|" + withoutLineFeeds(i.text) + "|n";
      const int n = ++seen[key];
      if (!byPlace) key += std::to_string(n);
      else if (n > 1) key += "#" + std::to_string(n);
      i.labelKey = std::move(key);
      i.labelAnchor = i.points.front();
      if (const auto it = spec.labelPlacements.find(i.labelKey); it != spec.labelPlacements.end()) {
        i.points.front() = i.labelAnchor.Translated(it->second * scale);
        i.byHand = true;
        const LabelEdit* e = editOf(spec.labelEdits, i.labelKey);
        if (e && e->leader == 1) led.emplace_back(i.labelAnchor, k);
      }
    }
    breakWords(i, spec.labelEdits);
  }
  if (!led.empty()) {
    std::vector<Item> leaders;
    std::vector<const Item*> words;
    for (const Item& i : items)
      if (i.kind == Item::Kind::Text) words.push_back(&i);
    for (const auto& [from, k] : led) {
      Box box;
      extentOf(items[k], scale, box);
      const LabelEdit* e = editOf(spec.labelEdits, items[k].labelKey);
      for (Item& l : bentLeader(from, box, e && e->angle ? e->angle : angle, scale, words, true, e ? e->side : 0)) {
        l.byHand = true;
        leaders.push_back(std::move(l));
      }
    }
    items.insert(items.end(), std::make_move_iterator(leaders.begin()), std::make_move_iterator(leaders.end()));
  }
  splitLines(items, scale);
}
// The paper's own words (after the drawing's): keys, breaks, and the mark of what is by hand.
void finishWords(std::vector<Item>& items, const std::string& title, const char* kind, const SheetSpec& spec, double scale) {
  handWords(items, title, kind, spec, scale, 45, false);
  if (spec.labelPlacements.empty() && spec.labelEdits.empty()) return;
  for (Item& i : items)
    if (!i.labelKey.empty() && (spec.labelPlacements.count(i.labelKey) || spec.labelEdits.count(i.labelKey))) i.byHand = true;
}
// A drawing moved on its paper by hand (items[first, last): the drawing with its caption, which carries the key of
// kind "view" and is what the person grabs): all of it goes; the caption's anchor stays where the paper put it.
void moveViewByHand(std::vector<Item>& items, std::size_t first, std::size_t last, const SheetSpec& spec, double scale) {
  last = std::min(last, items.size());
  for (std::size_t c = first; c < last; ++c) {
    if (keyKind(items[c].labelKey) != "view") continue;
    const auto it = spec.labelPlacements.find(items[c].labelKey);
    if (it == spec.labelPlacements.end()) return;
    const gp_Pnt2d anchor = items[c].labelAnchor;
    const gp_Vec2d d = it->second * scale;
    for (std::size_t i = first; i < last; ++i) translate(items[i], d.X(), d.Y());
    items[c].labelAnchor = anchor;
    items[c].byHand = true;
    return;
  }
}
std::string viewKey(const std::string& title) { return title + "|view||0,0"; }

// Lane draw3 (製図レビュー その3 A-11・S-16, 製図の慣行「室名は室の中に。字の下の線は切る（白抜き）」): a room's name with no
// clear place in its room nor just outside it is written in its room all the same, over the thin lines there (a fixture,
// a door's swing line, a grid or level line), which stop short of it (the caller breaks them): only the walls' cut, the
// arcs, the other words and the bubbles are kept clear of. Looked for finely over the room's box (1 mm across, 0.5 mm up
// and down), the nearest place to `start` where the words lie wholly in the room (`inside`). False when none (a room
// too small for its name: the margin's column, as before).
// A mark's own symbol (a brace's triangle, a 床下点検口's dashed square): never gone over nor broken by a name on white.
bool isMarkSymbol(const Item& i) {
  return i.kind == Item::Kind::Polyline && i.closed && (i.points.size() == 3 || (i.points.size() == 4 && i.pen == Pen::Hidden));
}
// Lane drawpolish3 (例題I 耐力壁配置図: 「廊下・玄関」 took a side off column 31's box): the small box a column's number stands in.
bool isNumberBox(const Item& i, double scale) {
  if (i.kind != Item::Kind::Polyline || !i.closed || i.points.size() != 4 || i.pen == Pen::Cut) return false;
  Box b;
  for (const gp_Pnt2d& p : i.points) b.add(p);
  return std::max(b.x1 - b.x0, b.y1 - b.y0) <= 4.5 * scale && std::min(b.x1 - b.x0, b.y1 - b.y0) >= 2.0 * scale;
}

template <typename Inside>
bool placeOnWhite(Item& label, const gp_Pnt2d& start, const Box& area, Inside inside, const std::vector<Item>& items, double scale,
                  bool upright = false) {
  // `upright`: the words turned a quarter (reading up, as the plans' upright dimensions), for a room too narrow for them
  // across (a トイレ, a 床の間), as plans write a narrow room's name along it.
  if (upright) label.angle = M_PI / 2;
  const double along = textWidth(label.text, label.height) * scale / 2 + 0.5 * scale, across = label.height * scale / 2 + 0.5 * scale;
  const double w = upright ? across : along, h = upright ? along : across;
  std::vector<Item> kept;  // what the words do not go over
  for (const Item& i : items) {
    const bool keep = (i.kind == Item::Kind::Text && !i.text.empty()) || i.pen == Pen::Cut || i.kind == Item::Kind::Arc ||
                      i.pen == Pen::GridLabel || isMarkSymbol(i) || isNumberBox(i, scale);
    if (!keep) continue;
    Box b;
    extentOf(i, scale, b);
    if (!b.empty() && b.x1 >= area.x0 - 2 * w && b.x0 <= area.x1 + 2 * w && b.y1 >= area.y0 - 2 * h && b.y0 <= area.y1 + 2 * h) kept.push_back(i);
  }
  std::optional<gp_Pnt2d> best;
  double bestD = 1e300;
  Item l = label;
  for (double x = area.x0 + w; x <= area.x1 - w + 1e-6; x += 1.0 * scale)
    for (double y = area.y0 + h; y <= area.y1 - h + 1e-6; y += 0.5 * scale) {
      const double d = std::hypot(x - start.X(), y - start.Y());
      if (d >= bestD) continue;
      l.points.front() = gp_Pnt2d(x, y);
      if (inside(l) && textIsClear(l, kept, scale, kLabelGap)) best = l.points.front(), bestD = d;
    }
  if (!best) {
    if (upright) label.angle = 0.0;
    return false;
  }
  label.points.front() = *best;
  return true;
}

// Lane look3: the leaders on the sheet: the ones drawn (the words' pen's lines) and the ones to come (`leaders`, drawn when
// every word is placed), as they will be drawn; each a millimetre longer at both ends: a leader touching another's tip
// reads as crossing it.
std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> leaderLines(const std::vector<Item>& items, const std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>& leaders,
                                                       double scale, int angle) {
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> led;
  std::vector<const Item*> words;
  for (const Item& i : items) {
    if (i.kind == Item::Kind::Text) words.push_back(&i);
    if (i.pen == Pen::Text && i.kind == Item::Kind::Line && i.points.size() == 2) led.push_back({i.points[0], i.points[1]});
  }
  for (const auto& [point, at] : leaders) {
    const Item* own = nullptr;
    for (const Item* t : words)
      if (t->points.front().IsEqual(at, 1e-9)) own = t;
    Box b;
    if (own) extentOf(*own, scale, b);
    if (b.empty()) {
      led.push_back({point, at});
      continue;
    }
    for (const Item& i : bentLeader(point, b, angle, scale, {}, false))
      if (i.points.size() == 2) led.push_back({i.points[0], i.points[1]});
  }
  for (auto& [a, b] : led)
    if (const double d = a.Distance(b); d > 1e-9) {
      const gp_XY along = (b.XY() - a.XY()) * (1.0 * scale / d);
      a.SetXY(a.XY() - along);
      b.SetXY(b.XY() + along);
    }
  return led;
}

// Lane look3 (docs/lanes/look3.md): the words of a material seen on an elevation, off the building: tried from each place
// it is seen at, to either side, up and down, the leader (its slant at the point, then level to the words, as bentLeader
// draws it) crossing no other leader and no word; of those, the shortest over the fewest drawn lines. Its leader is added
// to `leaders`. False when no place is clear: looked for as other words. `room`: how wide the drawing may get with its words
// (paper mm: the set's paper), so a long word does not put the drawing off its paper.
bool placeMaterial(Item& label, const View::BracingMark& mark, const std::vector<Item>& items,
                   std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>& leaders, double scale, int angle, double room) {
  using Segment = std::pair<gp_Pnt2d, gp_Pnt2d>;
  const double cot = 1.0 / std::tan(angle * M_PI / 180.0);
  const double w = textWidth(label.text, label.height) * scale, h = label.height * scale;
  std::vector<const Item*> words;
  Box drawing;  // what stands already: words that widen it cost more
  for (const Item& i : items) {
    extentOf(i, scale, drawing);
    if (i.kind == Item::Kind::Text) words.push_back(&i);
  }
  const std::vector<Segment> led = leaderLines(items, leaders, scale, angle);
  std::vector<Segment> drawn, measured;
  for (const Item& i : items) {
    if (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) continue;
    std::vector<Segment>* into = i.pen == Pen::Visible || i.pen == Pen::Cut ? &drawn : i.pen == Pen::Dimension || i.pen == Pen::HeightLimit || i.pen == Pen::HeightReview ? &measured : nullptr;
    if (!into) continue;
    for (std::size_t k = 0; k + 1 < i.points.size(); ++k) into->push_back({i.points[k], i.points[k + 1]});
    if (i.kind == Item::Kind::Polyline && i.closed && i.points.size() > 2) into->push_back({i.points.back(), i.points.front()});
  }
  const auto crossings = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const std::vector<Segment>& lines, double skip) {
    const double length = a.Distance(b);
    if (length <= skip) return 0;
    const gp_Pnt2d from(a.XY() + (b.XY() - a.XY()) * (skip / length));
    const auto orient = [](const gp_Pnt2d& p, const gp_Pnt2d& q, const gp_Pnt2d& r) {
      return (q.X() - p.X()) * (r.Y() - p.Y()) - (q.Y() - p.Y()) * (r.X() - p.X());
    };
    int n = 0;
    for (const auto& [p, q] : lines) n += orient(from, b, p) * orient(from, b, q) < 0 && orient(p, q, from) * orient(p, q, b) < 0;
    return n;
  };
  std::vector<gp_Pnt2d> points{mark.at};
  points.insert(points.end(), mark.seenAt.begin(), mark.seenAt.end());
  double best = 1e300;
  gp_Pnt2d bestAt, bestPoint;
  Item tried = label;
  for (const gp_Pnt2d& p : points)
    for (const double side : {-1.0, 1.0})
      for (const double up : {1.0, -1.0})
        for (int k = 0; k < 28; ++k) {
          const double dy = (2.5 + 2.5 * k) * scale, y = p.Y() + up * dy;
          const gp_Pnt2d knee(p.X() + side * dy * cot, y);
          // The words begin past the knee, off the building: beside it, or over its roof.
          const bool over = y - h / 2 > mark.hi.Y() + 1.0 * scale;
          // 3.5 mm from the knee: bentLeader wants 1.5 mm of level line past the 1 mm it keeps from the words, else it takes a
          // steeper slant than the one tried here.
          double x = knee.X() + side * 3.5 * scale;
          if (!over) x = side > 0 ? std::max(x, mark.hi.X() + 2.0 * scale) : std::min(x, mark.lo.X() - 2.0 * scale);
          for (int j = 0; j < 26; ++j, x += side * 5.0 * scale) {
            // A slant longer than about a line's height or two reads as a line of the drawing: dearer than going out level.
            const double slant = dy / std::sin(angle * M_PI / 180.0) / scale;
            const double leaderLength = slant + 2.0 * std::max(0.0, slant - 12.0) + std::abs(x - knee.X()) / scale;
            const double wider = (std::max(0.0, x + (side > 0 ? w : 0.0) - drawing.x1) + std::max(0.0, drawing.x0 - (x - (side > 0 ? 0.0 : w)))) / scale;
            const double taller = (std::max(0.0, y + h / 2 - drawing.y1) + std::max(0.0, drawing.y0 - (y - h / 2))) / scale;
            if (wider > 0.0 && (drawing.x1 - drawing.x0) / scale + wider > room) break;
            double cost = leaderLength + 1.5 * wider + 3.0 * taller;
            for (const auto& other : leaders)
              if (other.first.Distance(p) < 6.0 * scale) cost += 12.0;  // two leaders from one point read as one
            if (cost >= best) break;  // further out only costs more
            const gp_Pnt2d end(x - side * 1.0 * scale, y);
            if (crossings(p, knee, led, 0.0) || crossings(knee, end, led, 0.0)) break;
            const auto whole = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
              const auto parts = clearOfText(a, b, words, scale, 1.5);
              return parts.size() == 1 && parts.front().first.Distance(a) < 1e-6 && parts.front().second.Distance(b) < 1e-6;
            };
            if (!whole(p, knee) || !whole(knee, end)) break;
            tried.points.front() = gp_Pnt2d(x + side * w / 2, y);
            if (!textIsClear(tried, items, scale, kLabelGap)) continue;
            cost += 3.0 * (crossings(p, knee, drawn, 0.8 * scale) + crossings(knee, end, drawn, 0.0)) +
                    8.0 * (crossings(p, knee, measured, 0.0) + crossings(knee, end, measured, 0.0));
            if (cost < best) best = cost, bestAt = tried.points.front(), bestPoint = p;
          }
        }
  if (best > 1e299) return false;
  label.points.front() = bestAt;
  leaders.emplace_back(bestPoint, bestAt);
  return true;
}

// Lane workfix1 (例題H の 1FL 天井伏図: the トイレ's leader ran through the 浴室): the words of a room too small for them,
// led out from one of `mark.outFrom` (BracingMark). Each way out is weighed: its length, what of it lies in the other
// rooms (much dearer), the words and the leaders it meets, a grid line it would lie along. `isClear`: the words' place.
template <typename IsClear>
bool placeOutOfRoom(Item& label, gp_Pnt2d& point, const View::BracingMark& mark, const std::vector<std::vector<gp_Pnt2d>>& rooms,
                    const std::vector<Item>& items, const std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>& leaders, double scale, int angle,
                    IsClear isClear) {
  std::vector<const std::vector<gp_Pnt2d>*> others;
  for (const auto& room : rooms)
    if (room.size() >= 3 && !insidePolygon(mark.at, room)) others.push_back(&room);
  std::vector<const Item*> words;
  std::vector<double> levels;  // the level grid lines
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> measured, walls;  // walls: the level lines of what is cut
  for (const Item& i : items) {
    if (i.kind == Item::Kind::Text) words.push_back(&i);
    if (i.pen == Pen::Cut && (i.kind == Item::Kind::Line || i.kind == Item::Kind::Polyline))
      for (std::size_t k = 0; k + (i.closed ? 0 : 1) < i.points.size(); ++k)
        if (const gp_Pnt2d &a = i.points[k], &b = i.points[(k + 1) % i.points.size()]; std::abs(a.Y() - b.Y()) < 0.1 * scale)
          walls.push_back({a.X() < b.X() ? a : b, a.X() < b.X() ? b : a});
    if (i.kind != Item::Kind::Line || i.points.size() != 2) continue;
    if (i.pen == Pen::Grid && std::abs(i.points[0].Y() - i.points[1].Y()) < 0.1 * scale) levels.push_back(i.points[0].Y());
    if (i.pen == Pen::Dimension) measured.push_back({i.points[0], i.points[1]});
  }
  const auto led = leaderLines(items, leaders, scale, angle);
  const double w = textWidth(label.text, label.height) * scale, cot = 1.0 / std::tan(angle * M_PI / 180.0);
  const auto dear = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {  // what a part of the leader costs over its length
    const double length = a.Distance(b);
    if (length < 1e-9) return 0.0;
    double cost = 0;
    const int n = 1 + static_cast<int>(length / (0.5 * scale));
    for (int k = 0; k <= n; ++k) {
      const gp_Pnt2d p(a.XY() + (b.XY() - a.XY()) * (static_cast<double>(k) / n));
      if (std::any_of(others.begin(), others.end(), [&](const auto* room) { return insidePolygon(p, *room); }) ||
          (std::abs(a.Y() - b.Y()) < 1e-9 && std::any_of(walls.begin(), walls.end(), [&](const auto& l) {  // along a wall, in it
             return std::abs(l.first.Y() - p.Y()) < 1.0 * scale && l.first.X() < p.X() && l.second.X() > p.X();
           })))
        cost += 5.0;
    }
    const auto parts = clearOfText(a, b, words, scale, 1.5);
    if (parts.size() != 1 || parts.front().first.Distance(a) > 1e-6 || parts.front().second.Distance(b) > 1e-6) cost += 40.0;
    if (crossesAny(a, b, led, 0.0)) cost += 40.0;
    if (crossesAny(a, b, measured, 0.0)) cost += 4.0;
    if (std::abs(a.Y() - b.Y()) < 1e-9 && std::any_of(levels.begin(), levels.end(), [&](double y) { return std::abs(y - a.Y()) < 1.2 * scale; }))
      cost += 15.0;
    return cost;
  };
  double best = 1e300;
  gp_Pnt2d bestAt;
  for (const gp_Pnt2d& p : mark.outFrom)
    for (int rise = 0; rise <= 24; ++rise)
      for (const double up : {1.0, -1.0}) {
        if (rise == 0 && up < 0) continue;
        const double dy = rise == 0 ? 0.0 : (1.0 + rise * 1.5) * scale;
        for (const double side : {1.0, -1.0}) {
          const gp_Pnt2d knee(p.X() + side * dy * cot, p.Y() + up * dy);
          const double slant = p.Distance(knee) / scale;
          if (slant >= best) continue;
          const double base = slant + dear(p, knee);
          for (double out = 2.0; out <= 80.0 && base + out < best; out += 2.0) {
            const gp_Pnt2d end(knee.X() + side * out * scale, knee.Y());
            const double cost = base + out + dear(knee, end);
            if (cost >= best) continue;
            Item tried = label;
            tried.points.front() = gp_Pnt2d(end.X() + side * (1.0 * scale + w / 2), knee.Y());
            const std::vector<const Item*> own{&tried};
            const bool underLeader = std::any_of(led.begin(), led.end(), [&](const auto& l) {
              const auto parts = clearOfText(l.first, l.second, own, scale, 0.8);
              return parts.size() != 1 || parts.front().first.Distance(l.first) > 1e-6 || parts.front().second.Distance(l.second) > 1e-6;
            });
            if (underLeader || !isClear(tried)) continue;
            best = cost, bestAt = tried.points.front(), point = p;
          }
        }
      }
  if (best > 1e299) return false;
  label.points.front() = bestAt;
  return true;
}

void placeBracingMarks(std::vector<Item>& items, const std::vector<View::BracingMark>& marks, double scale,
                       const std::string& drawing, const std::map<std::string, gp_Vec2d>& placed,
                       const std::vector<std::vector<gp_Pnt2d>>& roomAreas = {}, int angle = 45, bool sitePlan = false,
                       const std::map<std::string, LabelEdit>& edits = {}, const std::vector<Box>& keepOff = {},
                       std::vector<std::string>* onWhite = nullptr, double room = 1e300, bool nameEnough = false,
                       bool elevation = false) {
  if (marks.empty()) return;
  // Lane draw3 (N-9): the tiers of dimensions (keepOff): no word of a mark in them.
  const auto offTheTiers = [&](const Item& candidate) {
    if (keepOff.empty()) return true;
    Box b;
    extentOf(candidate, scale, b);
    if (b.empty()) return true;
    for (const Box& k : keepOff)
      if (b.x0 < k.x1 && b.x1 > k.x0 && b.y0 < k.y1 && b.y1 > k.y0) return false;
    return true;
  };
  // Lane hlast (例題H の 3 回目の比べ 申9・見5・見15, 熊本の作成例 0-4): on a site plan a point's or a line's words (the heights ★D,
  // the highest part, the wall setback's line) are first looked for just outside what they name, on the side away from the
  // drawing's middle, their bent leader crossing none of the building's or the dimensions' lines; only then near it anyhow,
  // then the margin's column (whose long leaders ran across the building, along its hips, and one to the wrong place).
  Box siteBox;
  if (sitePlan)
    for (const Item& item : items) extentOf(item, scale, siteBox);
  Box occupied;
  for (const Item& item : items) extentOf(item, scale, occupied);
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> leaders;
  std::vector<std::pair<gp_Pnt2d, Item>> margin;  // lane layout: the words laid in the margin's column
  std::vector<std::pair<const View::BracingMark*, Item>> materials;  // lane look3: placed last, clear of every other leader
  std::set<std::string> areaKeys;  // lane drawpolish1: words of an area (a room, a paving): their tip is in it, on no line
  // Lane drawpolish3 (例題K 建具キープラン: 「WD1」 of the bathroom in the 食品庫, the 食品庫's name out of the building): in the
  // construction set a small room's name first, then the openings' marks round it.
  std::vector<const View::BracingMark*> ordered;
  for (const View::BracingMark& mark : marks) ordered.push_back(&mark);
  if (nameEnough)
    std::stable_partition(ordered.begin(), ordered.end(), [&](const View::BracingMark* m) {
      if (!m->room) return false;
      double least = 1e300;
      for (const auto& area : roomAreas) {
        if (area.size() < 3 || !insidePolygon(m->at, area)) continue;
        double twice = 0.0;
        for (std::size_t k = 0; k < area.size(); ++k) {
          const gp_Pnt2d &p = area[k], &q = area[(k + 1) % area.size()];
          twice += p.X() * q.Y() - q.X() * p.Y();
        }
        least = std::min(least, std::abs(twice) / 2);
      }
      return least < 5.0e6;
    });
  for (const View::BracingMark* one : ordered) {
    const View::BracingMark& mark = *one;
    Item label = text(mark.opening || mark.room ? Pen::Text : Pen::Visible, mark.at, mark.text, mark.height, 1, 1);
    // docs/365: where the person put it, if they did (a leader back to the point when it is away from it).
    label.labelAnchor = mark.at;
    label.labelKey = labelKey(drawing, mark.room ? "room" : mark.opening ? "opening" : "mark", mark.text, mark.at);
    breakWords(label, edits);  // lane f6
    if (mark.area || mark.room || mark.material || mark.within || mark.beside) areaKeys.insert(label.labelKey);
    if (const auto it = placed.find(label.labelKey); it != placed.end()) {
      label.points.front() = mark.at.Translated(it->second * scale);
      label.byHand = true;  // lane f6
      const LabelEdit* e = editOf(edits, label.labelKey);
      if (it->second.Magnitude() > 3.0 || (e && e->leader == 1)) leaders.emplace_back(mark.target.value_or(mark.at), label.points.front());
      extentOf(label, scale, occupied);
      items.push_back(std::move(label));
      continue;
    }
    const auto offItsAreas = [&](const Item& candidate) {  // lane siteplan1
      if (!mark.offAreas) return true;
      Box b;
      extentOf(candidate, scale, b);
      if (b.empty()) return true;
      for (const auto& area : mark.notIn)
        for (int i = 0; i <= 8; ++i)
          for (const double y : {b.y0, (b.y0 + b.y1) / 2, b.y1})
            if (insidePolygon({b.x0 + (b.x1 - b.x0) * i / 8, y}, area)) return false;
      return true;
    };
    if (mark.material) {
      materials.emplace_back(&mark, std::move(label));
      continue;
    }
    if (mark.on.size() == 2 && onWhite) {  // lane drawpolish3
      Box own;
      own.add(mark.on[0]);
      own.add(mark.on[1]);
      if (placeOnWhite(label, mark.at, own, [](const Item&) { return true; }, items, scale)) {
        onWhite->push_back(label.labelKey);
        extentOf(label, scale, occupied);
        items.push_back(std::move(label));
        continue;
      }
    }
    if (mark.within) {
      // Lane hlast (見1): no clear place anywhere in the room as cut: laid in the margin's column with a leader to the room
      // (the sheet's one rule for words with no place), not left on the room's lines.
      // Lane plainelev1: with no clear place, over the long uprights there (a post or a corner behind: they stop at it) before
      // over a window, a door or a handrail.
      const auto overPosts = [&] {
        if (!onWhite || !mark.room) return false;
        std::vector<Item> others;
        for (const Item& i : items) {
          bool upright = i.pen == Pen::Visible && i.kind != Item::Kind::Text && i.points.size() == 2;
          if (upright) upright = std::abs(i.points[0].X() - i.points[1].X()) < 1.0 && std::abs(i.points[0].Y() - i.points[1].Y()) > 2150.0;
          if (!upright) others.push_back(i);
        }
        if (!placeWithinBox(label, mark, others, scale)) return false;
        onWhite->push_back(label.labelKey);
        return true;
      };
      if (!placeWithinBox(label, mark, items, scale, !mark.nearOnly) && !overPosts()) {
        // Lane draw3 (S-16): in its box over the thin lines there (they stop at it), before the margin's column.
        Box area;
        area.add(mark.lo);
        area.add(mark.hi);
        const auto inBox = [&](const Item& c) {
          Box b;
          extentOf(c, scale, b);
          return !b.empty() && b.x0 >= area.x0 - 1e-6 && b.x1 <= area.x1 + 1e-6 && b.y0 >= area.y0 - 1e-6 && b.y1 <= area.y1 + 1e-6;
        };
        if (onWhite && placeOnWhite(label, mark.at, area, inBox, items, scale)) {
          onWhite->push_back(label.labelKey);
          extentOf(label, scale, occupied);
          items.push_back(std::move(label));
          continue;
        }
        label.points.front() = mark.at;
        margin.emplace_back(mark.at, std::move(label));
        continue;
      }
      extentOf(label, scale, occupied);
      items.push_back(std::move(label));
      continue;
    }
    if (mark.beside) {
      // docs/lanes/smallfix.md (A8-7): a range's words beside its box: on its right at mid height, stepping up and
      // down along the side; then its left, over it, under it. Where none is clear, on its right all the same (never
      // the line over the drawing, far from the range). No leader: they stand by what they name.
      const double w = textWidth(mark.text, mark.height) * scale, h = mark.height * scale, g = 1.5 * scale;
      const double yc = (mark.lo.Y() + mark.hi.Y()) / 2, xc = (mark.lo.X() + mark.hi.X()) / 2;
      std::vector<gp_Pnt2d> spots;
      for (const double x : {mark.hi.X() + g + w / 2, mark.lo.X() - g - w / 2}) {
        spots.emplace_back(x, yc);
        for (int k = 1; k <= 8; ++k)
          for (const double sign : {1.0, -1.0}) {
            const double y = yc + sign * k * 0.75 * h;
            if (y - h / 2 >= mark.lo.Y() - h / 2 && y + h / 2 <= mark.hi.Y() + h / 2) spots.emplace_back(x, y);
          }
      }
      spots.emplace_back(xc, mark.hi.Y() + g + h / 2);
      spots.emplace_back(xc, mark.lo.Y() - g - h / 2);
      // Lane drawreview5 (例題I 外構図: 「スロープ」 in the porch beside it, 「ポーチ」 in the slope): not in the box of another
      // range so named (one that holds this one's middle has it anyhow).
      const auto onAnother = [&](const Item& candidate) {
        Box b;
        extentOf(candidate, scale, b);
        return !b.empty() && std::any_of(marks.begin(), marks.end(), [&](const View::BracingMark& o) {
          if (!o.beside || &o == &mark || (xc > o.lo.X() && xc < o.hi.X() && yc > o.lo.Y() && yc < o.hi.Y())) return false;
          return b.x0 < o.hi.X() && b.x1 > o.lo.X() && b.y0 < o.hi.Y() && b.y1 > o.lo.Y();
        });
      };
      const auto isClear = [&](const Item& candidate) { return textIsClear(candidate, items, scale, kLabelGap) && !onAnother(candidate) && offItsAreas(candidate); };
      bool placed = false;
      for (const gp_Pnt2d& spot : spots) {
        label.points.front() = spot;
        if ((placed = isClear(label))) break;
      }
      // Lane plainelev1: an elevation's fire range by its own edge, over a grid line (it stops at the words), before away from it with
      // a leader across the grid's names.
      if (!placed && onWhite && mark.text.rfind("延焼のおそれ（", 0) == 0) {
        std::vector<Item> others;
        for (const Item& i : items)
          if (i.pen != Pen::Grid) others.push_back(i);
        for (const gp_Pnt2d& spot : spots) {
          label.points.front() = spot;
          if ((placed = textIsClear(label, others, scale, kLabelGap) && !onAnother(label))) break;
        }
        if (placed) onWhite->push_back(label.labelKey);
      }
      if (!placed) {
        // docs/lanes/smallfix.md (example E・F after the merge): nothing clear beside it: never over other words or
        // lines; searched further out round the range (about 14 cm on paper), then the line over the drawing as the
        // other marks; a leader from the range's edge to the words.
        label.points.front() = spots.front();
        if (!findNearbyPosition(label, scale, 40, isClear)) {
          // Lane layout: in the margin's column, led from the range's middle (before, a line over the drawing).
          margin.emplace_back(gp_Pnt2d(xc, yc), std::move(label));
          continue;
        }
        const gp_Pnt2d c = label.points.front();
        const gp_Pnt2d edge(std::clamp(c.X(), mark.lo.X(), mark.hi.X()), std::clamp(c.Y(), mark.lo.Y(), mark.hi.Y()));
        leaders.emplace_back(edge, c);
      }
      extentOf(label, scale, occupied);
      items.push_back(std::move(label));
      continue;
    }
    const double gap = mark.opening ? 0.2 : kLabelGap;
    // An opening's mark or a room's tag does not step aside for a grid line: the grid lines stop at the words
    // (docs/353, docs/354).
    const bool overGrid = mark.opening || mark.room;
    std::vector<Item> notGrid;
    if (overGrid)
      for (const Item& i : items)  // docs/357: a room's name written outside does not step aside for dashed lines either
        if (i.pen != Pen::Grid && !(mark.room && i.pen == Pen::Hidden)) notGrid.push_back(i);
    // docs/366 (A6-1): a room's name written outside its room: not on another room's floor either (it read as that
    // room's), so the search goes on out of the building (further than for the other marks).
    const auto offTheFloors = [&](const Item& candidate) {
      if (!mark.room || roomAreas.empty()) return true;
      const double w = textWidth(candidate.text, candidate.height) * scale / 2, h = candidate.height * scale / 2;
      const gp_Pnt2d c = candidate.points.front();
      for (const gp_Pnt2d& p : {c, gp_Pnt2d(c.X() - w, c.Y() - h), gp_Pnt2d(c.X() + w, c.Y() - h), gp_Pnt2d(c.X() - w, c.Y() + h),
                                gp_Pnt2d(c.X() + w, c.Y() + h)})
        for (const auto& area : roomAreas)
          if (insidePolygon(p, area)) return false;
      return true;
    };
    const auto isClear = [&](const Item& candidate) {
      return textIsClear(candidate, overGrid ? notGrid : items, scale, gap) && offTheFloors(candidate) && offTheTiers(candidate) && offItsAreas(candidate);
    };
    // Lane layout: on a plan (its rooms' floors known), a room's name that found no place in its room goes to the
    // margin's column (searched for outside the building before, it was put wherever the search ended, its leader any
    // length and way); the other words (a section's room name too) are looked for near their point first, as before.
    const bool toMargin = mark.room && !roomAreas.empty();
    if (gp_Pnt2d point; toMargin && !mark.outFrom.empty() && placeOutOfRoom(label, point, mark, roomAreas, items, leaders, scale, angle, isClear)) {
      leaders.emplace_back(point, label.points.front());
      extentOf(label, scale, occupied);
      items.push_back(std::move(label));
      continue;
    }
    // Lane drawsmall4 (例題E・N 配置図: 「雨 雨水浸透桝1」 of the site written in the road): words that came to stand there say
    // where the thing is (`longer`), where they fit.
    const auto saidInRoad = [&](Item& placedLabel) {
      const gp_Pnt2d c = placedLabel.points.front();
      if (mark.offAreas || mark.longer.empty() || std::none_of(mark.notIn.begin(), mark.notIn.end(), [&](const auto& area) { return insidePolygon(c, area); })) return;
      Item tried = placedLabel;
      tried.text = mark.longer;
      const double half = (textWidth(mark.longer, mark.height) - textWidth(placedLabel.text, mark.height)) * scale / 2;
      const double side = c.X() < mark.target.value_or(mark.at).X() ? -1.0 : 1.0;  // first away from its point
      for (const double by : {side, 0.0, -side}) {
        tried.points.front().SetX(c.X() + by * half);
        if (!isClear(tried)) continue;
        placedLabel = std::move(tried);
        return;
      }
    };
    if (sitePlan && !mark.room && !mark.opening && !siteBox.empty()) {
      const std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> lines = sitePlanLines(items);
      std::vector<const Item*> written;
      for (const Item& i : items)
        if (i.kind == Item::Kind::Text) written.push_back(&i);
      const double cot = 1.0 / std::tan(angle * M_PI / 180.0);
      const double w = textWidth(label.text, label.height) * scale;
      gp_Pnt2d tip = mark.target.value_or(mark.at);  // lane drawpolish1: on what the words name
      double own = (mark.target ? 1.2 : 0.8) * scale;  // its own symbol's lines there
      for (const Item& i : items)  // lane marks1: a ます is a square: out through its side or its corner
        if (i.kind == Item::Kind::Polyline && i.closed && i.points.size() == 4 && i.points[0].Distance(i.points[2]) < 5.0 * scale && insidePolygon(tip, i.points))
          own = std::max(own, i.points[0].Distance(i.points[2]) / 2 + 0.1 * scale);
      bool done = false;
      std::vector<gp_Pnt2d> tips{tip};  // lane drawpolish3: a pipe's, then its other places
      tips.insert(tips.end(), mark.seenAt.begin(), mark.seenAt.end());
      for (std::size_t t = 0; t < tips.size() && !done; ++t) {
      tip = tips[t];
      const bool outRight = tip.X() >= (siteBox.x0 + siteBox.x1) / 2, outUp = tip.Y() >= (siteBox.y0 + siteBox.y1) / 2;
      for (int ring = 0; ring < 8 && !done; ++ring)
        for (int q = 0; q < 4 && !done; ++q) {
          const bool right = q < 2 ? outRight : !outRight, up = q % 2 == 0 ? outUp : !outUp;
          const double dy = (2.5 + ring * 3.0) * scale;
          const double run = dy * cot;
          label.points.front() = gp_Pnt2d(tip.X() + (right ? 1.0 : -1.0) * (run + 2.5 * scale + w / 2), tip.Y() + (up ? dy : -dy));
          if (!isClear(label)) continue;
          const gp_Pnt2d knee(tip.X() + (right ? run : -run), label.points.front().Y());
          const gp_Pnt2d start(label.points.front().X() + (right ? -1.0 : 1.0) * (w / 2 + 1.0 * scale), knee.Y());
          if (crossesAny(tip, knee, lines, own) || crossesAny(knee, start, lines, 0.0)) continue;
          bool wordsClear = true;
          for (const auto& [p, r] : {std::pair{tip, knee}, std::pair{knee, start}}) {
            const auto parts = clearOfText(p, r, written, scale, kLabelGap);
            wordsClear = wordsClear && parts.size() == 1 && parts.front().first.Distance(p) < 1e-6 && parts.front().second.Distance(r) < 1e-6;
          }
          done = wordsClear;
        }
      }
      if (done) {
        saidInRoad(label);
        leaders.emplace_back(tip, label.points.front());
        extentOf(label, scale, occupied);
        items.push_back(std::move(label));
        continue;
      }
      label.points.front() = mark.at;
    }
    // Lane drawsmall2 (OM-1, docs/lanes/drawsmall2.md): an opening's mark with no clear place within four steps of its
    // opening is looked for as far as the other marks (twelve) before it is written on its opening over the lines there
    // (例題H A-08: 「WD2」 over a line when the 上がり框 beside it took its near place). A leader goes back to it.
    // Lane drawlabels (docs/453 D-28「室名の引出線が建物の外へ長い」): a room's name with no place in its room is looked
    // for close by first (six steps, about 2 cm on paper: just outside its wall, off the other rooms' floors), its leader
    // short; only then the margin's column (its leader ran across the drawing, out of the building).
    // Lane draw3 (A-11, 製図の慣行「室名は室の中に」): a plan's room name with no clear place in its room is written in its
    // room all the same over the thin lines there (they stop short of it: 白抜き); only a room too small for it has it just
    // outside on a short leader, then in the margin's column.
    if (toMargin && onWhite) {
      const std::vector<gp_Pnt2d>* room = nullptr;
      // Lane houses2 (例題K 2FL: 「クローゼット」 was written over the stair of the hall beside it): the outlines of two rooms
      // can hold the point (a hall's outline round a small room): the smallest is the room's own.
      double least = 1e300;
      for (const auto& area : roomAreas) {
        if (area.size() < 3 || !insidePolygon(mark.at, area)) continue;
        double twice = 0.0;
        for (std::size_t k = 0; k < area.size(); ++k) {
          const gp_Pnt2d &p = area[k], &q = area[(k + 1) % area.size()];
          twice += p.X() * q.Y() - q.X() * p.Y();
        }
        if (std::abs(twice) < least) least = std::abs(twice), room = &area;
      }
      if (room) {
        Box area;
        for (const gp_Pnt2d& p : *room) area.add(p);
        // Lane drawpolish2: not in a room within this one's wall lines (a store in a hall known by its 壁芯 only).
        std::vector<const std::vector<gp_Pnt2d>*> within;
        for (const auto& other : roomAreas)
          if (&other != room && other.size() >= 3 && !insidePolygon(mark.at, other) && insidePolygon(other.front(), *room)) within.push_back(&other);
        const auto inRoom = [&](const Item& c) {
          return textFitsInside(c, *room, scale, 0.3) &&
                 std::none_of(within.begin(), within.end(), [&](const auto* other) { return insidePolygon(c.points.front(), *other); });
        };
        const auto inTheRoom = [&] {
          return placeOnWhite(label, mark.at, area, inRoom, items, scale) || placeOnWhite(label, mark.at, area, inRoom, items, scale, true);
        };
        bool written = inTheRoom();
        // Lane drawpolish3 (例題Hほか 耐力壁配置図「物入 0.82 m²」「トイレ 1.65 m²」 on leaders across the plan): the name alone in
        // the room before the two outside it, where the area is on another sheet of the set (`nameEnough`).
        if (const auto area2 = label.text.find("  "); !written && nameEnough && area2 != std::string::npos && area2 > 0) {
          const std::string whole = label.text;
          label.text.erase(area2);
          label.angle = 0.0;
          if (!(written = inTheRoom())) label.text = whole;
        }
        // Lane plainplan1 (例題H「洗面脱衣室」 in the sheet's margin): a longer name in two lines before it leaves its room.
        if (!written && label.text.find('\n') == std::string::npos) {
          const std::string whole = label.text;
          std::vector<std::size_t> starts;
          for (std::size_t k = 0; k < whole.size(); ++k)
            if ((static_cast<unsigned char>(whole[k]) & 0xC0) != 0x80) starts.push_back(k);
          if (starts.size() >= 4 && starts.size() <= 12) {
            std::size_t cut = starts[starts.size() / 2];
            if (const auto dot = whole.find("・"); dot != std::string::npos && dot > 0 && dot + 3 < whole.size()) cut = dot + 3;
            label.angle = 0.0;
            label.text = whole.substr(0, cut) + "\n" + whole.substr(cut);
            if (!(written = placeOnWhite(label, mark.at, area, inRoom, items, scale))) label.text = whole;
          }
        }
        if (written) {
          onWhite->push_back(label.labelKey);
          extentOf(label, scale, occupied);
          items.push_back(std::move(label));
          continue;
        }
        label.angle = 0.0;
      }
    }
    if (!mark.others.empty() && !isClear(label)) {  // lane sheeteyes2: beside what it names all the same: no leader
      const auto beside = std::find_if(mark.others.begin(), mark.others.end(), [&](const gp_Pnt2d& p) {
        Item tried = label;
        tried.points.front() = p;
        return isClear(tried);
      });
      if (beside != mark.others.end()) {
        label.points.front() = *beside;
        extentOf(label, scale, occupied);
        items.push_back(std::move(label));
        continue;
      }
    }
    // Lane drawpolish3 (例題E・F・I・J・N 柱頭柱脚金物算定平面図 and 耐力壁配置図, 軸組図「受け梁」): the short words of a mark on a
    // leader (a wall's A, a column's (と)) stand where the leader is seen: far enough to the side for its slant (straight up
    // or along, it lay on the grid line or the wall and was not there to see), and no nearer to another mark's point than
    // to their own (「(と)」 of one column right beside the next).
    const std::size_t letters = static_cast<std::size_t>(std::count_if(mark.text.begin(), mark.text.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }));
    // A column's joint first right by the column (over, under, beside it), over a grid line if need be (it stops at the
    // words): no leader to follow.
    // Lane drawpolish4: the column's number before it (「12：(と)」, lane sheeteyes1) is for a mark away from its column: right
    // by it, its box says the number.
    const std::string colon = "：";
    const std::size_t numbered = mark.text.find(colon);
    const std::string joint = numbered != std::string::npos && numbered > 0 && mark.text.find_first_not_of("0123456789") == numbered
                                  ? mark.text.substr(numbered + colon.size()) : mark.text;
    const auto jointLetters = std::count_if(joint.begin(), joint.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; });
    // (and a wall's A on the 耐力壁配置図, by the middle of its wall: 例題J, the A of one wall over the next one's)
    const bool wallMark = drawing.find("耐力壁配置図") != std::string::npos && !mark.text.empty() && mark.text.size() <= 5 && mark.text.front() >= 'A' && mark.text.front() <= 'Z';
    if (nameEnough && mark.target && !toMargin && !sitePlan && jointLetters <= 6 &&
        (wallMark || joint.rfind("(", 0) == 0 || joint.rfind("柱頭(", 0) == 0 || joint.rfind("柱脚(", 0) == 0)) {
      const gp_Pnt2d tip = *mark.target;
      const std::string whole = label.text;
      if (whole == mark.text) label.text = joint;
      const double w = textWidth(label.text, label.height) * scale / 2, h = label.height * scale / 2;
      std::vector<Item> withoutGrid;
      for (const Item& i : items)
        if (i.pen != Pen::Grid || i.kind == Item::Kind::Text) withoutGrid.push_back(i);
      const auto toBox = [&](const gp_Pnt2d& p, const gp_Pnt2d& c) {
        return std::hypot(std::max(0.0, std::abs(p.X() - c.X()) - w), std::max(0.0, std::abs(p.Y() - c.Y()) - h));
      };
      const gp_Pnt2d first = label.points.front();
      std::vector<Item> kept;  // and over the thin lines, which stop at the words
      for (const Item& i : withoutGrid)
        if (i.kind == Item::Kind::Text || i.kind == Item::Kind::Arc || i.pen == Pen::Cut || i.closed) kept.push_back(i);
      bool by = false, white = false;
      for (const bool over : {false, true})
      for (double gap2 = 1.6; gap2 < 3.6 && !by; gap2 += 0.4)
        for (const auto& [sx, sy] : {std::pair{0.0, 1.0}, std::pair{0.0, -1.0}, std::pair{1.0, 0.0}, std::pair{-1.0, 0.0}, std::pair{1.0, 1.0},
                                     std::pair{-1.0, 1.0}, std::pair{1.0, -1.0}, std::pair{-1.0, -1.0}}) {
          const gp_Pnt2d c(tip.X() + sx * (w + gap2 * scale), tip.Y() + sy * (h + (sx != 0 ? 0.4 : gap2) * scale));
          label.points.front() = c;
          const bool own = std::none_of(marks.begin(), marks.end(), [&](const View::BracingMark& o) {
            return o.target && !o.target->IsEqual(tip, 1.0) && toBox(*o.target, c) < toBox(tip, c) + (over ? 0.3 : 1.0) * scale;
          });
          if (over && !onWhite) break;
          if ((by = own && textIsClear(label, over ? kept : withoutGrid, scale, 0.3) && (over || offTheTiers(label)))) {
            white = over;
            break;
          }
        }
      if (by) {
        label.pen = Pen::Text;
        if (white) onWhite->push_back(label.labelKey);
        extentOf(label, scale, occupied);
        items.push_back(std::move(label));
        continue;
      }
      label.points.front() = first;
      label.text = whole;
    }
    if (nameEnough && mark.target && !toMargin && !mark.opening && !sitePlan && letters <= (joint == mark.text ? 4u : 8u)) {
      gp_Pnt2d tip = *mark.target;
      const double half = textWidth(label.text, label.height) * scale / 2;
      const gp_Pnt2d first = label.points.front();
      const auto reads = [&](const Item& candidate) {
        const gp_Pnt2d c = candidate.points.front();
        const double dx = std::abs(c.X() - tip.X()) - half, dy = std::abs(c.Y() - tip.Y());
        if (dy < 1.2 * scale || dx < dy * std::cos(angle * M_PI / 180.0) / std::sin(angle * M_PI / 180.0) + 1.5 * scale) return false;
        for (const View::BracingMark& other : marks)
          if (other.target && !other.target->IsEqual(*mark.target, 1.0) && other.target->Distance(c) < tip.Distance(c)) return false;
        return isClear(candidate);
      };
      bool placedBeside = false;
      // Lane drawreview6 (例題E A-62: a wall's 「B」 with no such place led along its wall to the 一般壁 beside it): from the rest of its
      // own wall next (`alongIt`).
      std::vector<gp_Pnt2d> tips{tip};
      tips.insert(tips.end(), mark.alongIt.begin(), mark.alongIt.end());
      for (const gp_Pnt2d& from : tips) {
      if (placedBeside) break;
      tip = from;
      for (const double dy : {2.5, 3.5, 4.5, 6.0, 7.5, 9.0}) {
        for (const auto& [sx, sy] : {std::pair{-1.0, 1.0}, std::pair{1.0, 1.0}, std::pair{-1.0, -1.0}, std::pair{1.0, -1.0}}) {
          const double run = dy * std::cos(angle * M_PI / 180.0) / std::sin(angle * M_PI / 180.0) + 2.6;
          label.points.front() = gp_Pnt2d(tip.X() + sx * (run * scale + half), tip.Y() + sy * dy * scale);
          if ((placedBeside = reads(label))) break;
        }
        if (placedBeside) break;
      }
      }
      if (placedBeside) {
        leaders.emplace_back(tip, label.points.front());
        extentOf(label, scale, occupied);
        items.push_back(std::move(label));
        continue;
      }
      label.points.front() = first;
    }
    // Lane drawpolish3 (例題K 基礎・土台伏図「人通口 W600」): in the construction set no words straight up, down or beside their
    // point with their leader along a line of the drawing (a grid line, a stem): it was not there to see.
    const auto leaderSeen = [&](const Item& candidate) {
      if (!isClear(candidate)) return false;
      const gp_Pnt2d tip = mark.target.value_or(mark.at), c = candidate.points.front();
      const double half = textWidth(candidate.text, candidate.height) * scale / 2;
      const double dx = std::abs(c.X() - tip.X()), dy = std::abs(c.Y() - tip.Y());
      const bool up = dx < half && dy > 3.0 * scale, level = dy < 1.5 * scale && dx > half + 2.0 * scale;
      if (!up && !level) return true;
      const auto of = [&](const gp_Pnt2d& p) { return up ? std::pair{p.X() - tip.X(), p.Y()} : std::pair{p.Y() - tip.Y(), p.X()}; };
      const double from = of(tip).second, to = of(c).second;
      for (const Item& i : items) {
        if ((i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) || i.points.size() < 2) continue;
        for (std::size_t k = 0; k + 1 < i.points.size(); ++k) {
          const auto [a, s] = of(i.points[k]);
          const auto [b, e] = of(i.points[k + 1]);
          if (std::abs(a) > 0.7 * scale || std::abs(b) > 0.7 * scale) continue;
          if (std::min(std::max(s, e), std::max(from, to)) - std::max(std::min(s, e), std::min(from, to)) > 1.5 * scale) return false;
        }
      }
      return true;
    };
    // Lane drawsmall3 (例題K M-01・A-74): words with no place close by say what they are of (`longer`): their long leader passes
    // other pipes and stacks, and which of them it was led to could not be told.
    if (!mark.longer.empty() && mark.notIn.empty() && !isClear(label)) {
      Item close = label;
      if (!findNearbyPosition(close, scale, 7, isClear)) label.text = mark.longer;  // about 25 mm on paper
    }
    if (nameEnough && !toMargin && !mark.opening && !mark.room && !isClear(label)) {
      const gp_Pnt2d first = label.points.front();
      if (findNearbyPosition(label, scale, 12, leaderSeen)) {
        leaders.emplace_back(mark.target.value_or(mark.at), label.points.front());
        extentOf(label, scale, occupied);
        items.push_back(std::move(label));
        continue;
      }
      label.points.front() = first;
    }
    // Lane plainelev1: a wide window's or door's mark in it, over its own front's thin lines (an arrow: it stops at the words), before
    // away from it under the ground.
    const auto overFront = [&](Item& l) {
      if (!mark.opening || !onWhite || !elevation) return false;
      std::vector<Item> others;
      for (const Item& i : items)
        if (i.pen != Pen::Grid && (i.pen != Pen::Visible || i.kind == Item::Kind::Text || i.width <= 0 || i.width > draw::kFrontLine + 1e-6)) others.push_back(i);
      const auto free = [&](const Item& c) { return textIsClear(c, others, scale, 0.2); };
      const gp_Pnt2d first = l.points.front();
      // (in small steps, the nearest first: the room between a leaf's edges is a little more than the words)
      std::vector<std::pair<double, gp_Vec2d>> around;
      for (int x = -6; x <= 6; ++x)
        for (int y = -8; y <= 8; ++y) around.emplace_back(std::hypot(x, y), gp_Vec2d(x * 1.1 * scale, y * 1.1 * scale));
      std::stable_sort(around.begin(), around.end(), [](const auto& p, const auto& q) { return p.first < q.first - 1e-9; });
      for (const auto& [distance, by] : around) {
        l.points.front() = first.Translated(by);
        if (!free(l)) continue;
        onWhite->push_back(l.labelKey);
        return true;
      }
      l.points.front() = first;
      return false;
    };
    const bool clear = toMargin ? findNearbyPosition(label, scale, 6, isClear)
                                : (isClear(label) ||
                                   (mark.opening && onWhite && elevation && findNearbyPosition(label, scale, 1, isClear)) ||
                                   overFront(label) || findNearbyPosition(label, scale, mark.opening ? 4 : 12, isClear) ||
                                   (mark.opening && findNearbyPosition(label, scale, 12, isClear)));
    // Lane layout: nothing clear near it: in the margin's column (laid when every word in the drawing is placed); before,
    // a line over the drawing at the point's x. An opening's mark stays by its opening.
    // Lane draw3 (N-9): a mark with no clear place whose own point is in the tiers of dimensions (a porch's 「上」 past its
    // steps): to the margin's column with its leader, as the words with no place, not over the dimensions.
    if (!clear && (!mark.opening || !offTheTiers(label))) {
      label.points.front() = mark.at;
      margin.emplace_back(mark.target.value_or(mark.at), std::move(label));
      continue;
    }
    saidInRoad(label);
    if (!mark.at.IsEqual(label.points.front(), 1e-9)) leaders.emplace_back(mark.target.value_or(mark.at), label.points.front());
    extentOf(label, scale, occupied);
    items.push_back(std::move(label));
  }
  for (const auto& leader : layInMargin(items, std::move(margin), scale, angle)) leaders.push_back(leader);  // lane layout
  // Lane look3: the materials of an elevation (BracingMark::material), once every other word and leader stands.
  // One left without a place goes first in the next try (at most as many tries as there are words); the try that places the
  // most of them is kept, the rest are laid in the margin's column.
  std::vector<std::pair<gp_Pnt2d, Item>> unplaced;
  if (!materials.empty()) {
    const std::size_t itemsBefore = items.size(), leadersBefore = leaders.size();
    std::vector<Item> bestItems;
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> bestLeaders;
    std::vector<std::pair<const View::BracingMark*, Item>> bestLeft;
    bool any = false;
    for (std::size_t attempt = 0; attempt < materials.size(); ++attempt) {
      std::vector<std::pair<const View::BracingMark*, Item>> left, order;
      for (const auto& [mark, given] : materials) {
        Item label = given;
        if (placeMaterial(label, *mark, items, leaders, scale, angle, room)) {
          label.aside = true;  // written as a key (注n) where only the words keep the drawing off its paper, as the margin's
          items.push_back(std::move(label));
        } else {
          left.emplace_back(mark, given);
        }
      }
      const bool better = !any || left.size() < bestLeft.size();
      if (better) {
        any = true;
        bestItems.assign(items.begin() + static_cast<std::ptrdiff_t>(itemsBefore), items.end());
        bestLeaders.assign(leaders.begin() + static_cast<std::ptrdiff_t>(leadersBefore), leaders.end());
        bestLeft = left;
      }
      items.resize(itemsBefore);
      leaders.resize(leadersBefore);
      if (left.empty()) break;
      order = left;
      for (auto& m : materials)
        if (std::none_of(left.begin(), left.end(), [&](const auto& l) { return l.first == m.first; })) order.push_back(std::move(m));
      materials = std::move(order);
    }
    for (Item& i : bestItems) items.push_back(std::move(i));
    leaders.insert(leaders.end(), bestLeaders.begin(), bestLeaders.end());
    for (auto& [mark, label] : bestLeft) {
      label.points.front() = mark->at;
      const auto isClear = [&](const Item& candidate) { return textIsClear(candidate, items, scale, kLabelGap) && offTheTiers(candidate); };
      const auto led = leaderLines(items, leaders, scale, angle);
      const auto uncrossed = [&](const Item& candidate) {  // first a place its leader reaches across no other
        if (!isClear(candidate)) return false;
        Box b;
        extentOf(candidate, scale, b);
        for (const Item& i : bentLeader(mark->at, b, angle, scale, {}, false))
          if (i.points.size() == 2 && crossesAny(i.points[0], i.points[1], led, 0.0)) return false;
        return true;
      };
      const bool close = findNearbyPosition(label, scale, 12, uncrossed);
      if (!close) label.points.front() = mark->at;
      if (close || findNearbyPosition(label, scale, 12, isClear)) {
        leaders.emplace_back(mark->at, label.points.front());
        items.push_back(std::move(label));
        continue;
      }
      label.points.front() = mark->at;
      unplaced.emplace_back(mark->at, std::move(label));
    }
  }
  for (const auto& leader : layInMargin(items, std::move(unplaced), scale, angle)) leaders.push_back(leader);
  std::vector<const Item*> words;
  for (const Item& item : items)
    if (item.kind == Item::Kind::Text) words.push_back(&item);
  // Lane hdraw (オーナー 2026-12-07「直線と角度のついた折れ点の一個ある線で引き出す」、その絵): each leader a bent line of
  // one knee, as a detail drawing's notes are led: from the words' end nearer the point a straight line out at the words'
  // middle height (4 mm), then a slanted line from that knee to the point, a small circle on the point. Only the slanted
  // part stops short of other words.
  std::vector<Item> leaderItems;
  for (const auto& [a, b] : leaders) {
    const Item* word = nullptr;
    for (const Item* w : words)
      if (!w->points.empty() && w->points.front().IsEqual(b, 1e-9)) word = w;
    Box box;
    if (word) extentOf(*word, scale, box);
    if (!word || box.empty()) {
      for (const auto& [p, q] : clearOfText(a, b, words, scale, kLabelGap)) leaderItems.push_back(line(Pen::Text, p, q));
      continue;
    }
    // Lane f6: the leader as the person changed it (its angle, the end it comes out of, none at all).
    const LabelEdit* e = editOf(edits, word->labelKey);
    if (e && e->leader == 2) continue;
    for (Item& i : bentLeader(a, box, e && e->angle ? e->angle : angle, scale, words, true, e ? e->side : 0, !(e && e->angle))) {
      i.byHand = word->byHand;
      if (i.kind == Item::Kind::Arc && !areaKeys.count(word->labelKey)) i.leaderTip = true, i.text = word->text;  // lane drawpolish1
      leaderItems.push_back(std::move(i));
    }
  }
  items.insert(items.end(), leaderItems.begin(), leaderItems.end());
}

}  // namespace

namespace {
// The frame and the title block (bottom right, 4 rows), in sheet units (paper mm x s).
void frameAndTitle(std::vector<Item>& items, const Paper* paper, const SheetSpec& spec, const std::string& title, double s,
                   bool scaled = true, double second = 0.0) {
  auto P = [&](double x, double y) { return gp_Pnt2d(x * s, y * s); };
    Item border;
    border.kind = Item::Kind::Polyline;
    border.pen = Pen::Frame;
    border.closed = true;
    border.points = {P(kLeftMargin, kMargin), P(paper->w - kMargin, kMargin), P(paper->w - kMargin, paper->h - kMargin),
                     P(kLeftMargin, paper->h - kMargin)};
    items.push_back(border);
    // Title block, bottom right: 4 rows.
    const double tx1 = paper->w - kMargin, tx0 = tx1 - kTitleW, ty0 = kMargin, ty1 = kMargin + kTitleH;
    const double row = kTitleH / 4, label = 20.0, half = (kTitleW - 2 * label) / 2;
    Item boxLine;
    boxLine.kind = Item::Kind::Polyline;
    boxLine.pen = Pen::TitleBlock;
    boxLine.closed = true;
    boxLine.points = {P(tx0, ty0), P(tx1, ty0), P(tx1, ty1), P(tx0, ty1)};
    items.push_back(boxLine);
    for (int r = 1; r < 4; ++r) items.push_back(line(Pen::TitleBlock, P(tx0, ty0 + r * row), P(tx1, ty0 + r * row)));
    items.push_back(line(Pen::TitleBlock, P(tx0 + label, ty0), P(tx0 + label, ty1)));
    const double xMidLabel = tx0 + label + half;
    items.push_back(line(Pen::TitleBlock, P(xMidLabel, ty0), P(xMidLabel, ty0 + 2 * row)));
    items.push_back(line(Pen::TitleBlock, P(xMidLabel + label, ty0), P(xMidLabel + label, ty0 + 2 * row)));
    char scaleRow[48];
    std::snprintf(scaleRow, sizeof scaleRow, "1:%g (%s)", s, paper->name);
    if (second > 0) std::snprintf(scaleRow, sizeof scaleRow, "1:%g・1:%g (%s)", s, second, paper->name);  // lane partshape1
    // Lane hdraw (例題H の最後の比べ #16): a sheet of tables (the cover, the outline, the lists) has no scale: its paper only.
    if (!scaled) std::snprintf(scaleRow, sizeof scaleRow, "— (%s)", paper->name);
    struct Cell {
      double x, y;
      const char* label;
      std::string value;
      double width;  // the value's room, paper mm
    };
    const double wide = kTitleW - label - 5, narrow = half - 5;  // 2 mm before the value, 3 after
    const Cell cells[] = {
        {tx0, ty0 + 3 * row, "工事名", spec.title.project, wide}, {tx0, ty0 + 2 * row, "図面名", title, wide},
        {tx0, ty0 + 1 * row, "縮尺", scaleRow, narrow},           {xMidLabel, ty0 + 1 * row, "日付", spec.title.date, narrow},
        {tx0, ty0, "図番", spec.title.number, narrow},            {xMidLabel, ty0, "設計者", spec.title.author, narrow},  // docs/363: 規則1条の3 第1項第1号
    };
    // docs/363: a value fits its cell: 3.5 mm, smaller down to 2.0 mm, then two lines broken where they come out most
    // even (after "）", or at a space), each as large as both fit.
    constexpr double kLargest = 3.5, kSmallest = 2.0;
    for (const Cell& c : cells) {
      items.push_back(text(Pen::TitleBlock, P(c.x + label / 2, c.y + row / 2), c.label, 2.5, 1, 1));
      if (c.value.empty()) continue;
      const double one = textWidth(c.value, 1.0);
      if (one * kSmallest <= c.width) {
        items.push_back(text(Pen::TitleBlock, P(c.x + label + 2, c.y + row / 2), c.value, std::min(kLargest, c.width / one), 0, 1));
        continue;
      }
      std::size_t best = std::string::npos;
      double bestWidth = 1e300;
      for (const char* mark : {"）", "　", " "})
        for (std::size_t at = c.value.find(mark); at != std::string::npos; at = c.value.find(mark, at + 1)) {
          const std::size_t cut = std::string(mark) == "）" ? at + std::string(mark).size() : at;
          const double w = std::max(textWidth(c.value.substr(0, cut), 1.0), textWidth(c.value.substr(cut), 1.0));
          if (cut > 0 && cut < c.value.size() && w < bestWidth) { bestWidth = w; best = cut; }
        }
      if (best == std::string::npos) {
        items.push_back(text(Pen::TitleBlock, P(c.x + label + 2, c.y + row / 2), c.value, kSmallest, 0, 1));
        continue;
      }
      std::string first = c.value.substr(0, best), second = c.value.substr(best);
      for (const char* space : {"　", " "})
        if (second.rfind(space, 0) == 0) second = second.substr(std::string(space).size());
      const double height = std::clamp(c.width / bestWidth, kSmallest, std::min(kLargest, row / 2 - 1.0));  // lane reviewfix1: 0.5 mm clear of the frame (0.25 touched it)
      items.push_back(text(Pen::TitleBlock, P(c.x + label + 2, c.y + row * 3 / 4), first, height, 0, 1));
      items.push_back(text(Pen::TitleBlock, P(c.x + label + 2, c.y + row / 4), second, height, 0, 1));
    }
  }

// docs/303: the legend (凡例) of the lines whose meaning is not written beside them, from the pens the
// sheet uses: a short sample in the pen itself (so it follows the pen table) and its name, in the
// strip left of the title block (it takes no room from the drawing).
// Lane structdraw (A-5): a framing plan's own marks that its legend names (the columns, the 小屋束, the 上階柱, the
// hold-down anchors): the legend is on every framing plan that draws one (some sheets had it, some not).
bool framingMarks(const std::set<std::string>& symbols) {
  for (const char* k : {"joist_thin", "girder_under", "member_cut", "frame_column", "frame_through", "upper_column_box", "column_both", "roof_fall", "foundation_section_mark",
                        "column_cut", "through_column", "lower_column", "upper_column", "roof_post", "hold_down_anchor", "floor_hole",
                        "frame_through_below",
                        "floor_hole_stair"})
    if (symbols.count(k)) return true;
  return false;
}

// Lane draftfix2 (the coordinator 2026-12-17, 例題E 1FL 平面図): a legend of many rows grows up from the title block's
// height into the drawing's margin (docs/344); with more rows (and the words 2.5 mm) it reached the drawing's caption. The
// drawing (items [0, drawingEnd): its lines, words and caption) is moved up clear of it (2 mm), as far as the paper's top
// margin and the words over the drawing (items [drawingEnd, legendFirst) above its middle: the notes) let it; a drawing
// with no room over it stays (the sheet check says so).
// `gap`: paper mm kept between them (lane sitefix2: less on the construction set's larger services plan).
void liftOverLegend(std::vector<Item>& items, std::size_t drawingEnd, std::size_t legendFirst, const Paper* paper, double s, double gap = 2.0) {
  if (legendFirst >= items.size() || drawingEnd == 0 || drawingEnd > legendFirst) return;
  Box drawing, legend;
  for (std::size_t k = 0; k < drawingEnd; ++k) extentOf(items[k], s, drawing);
  for (std::size_t k = legendFirst; k < items.size(); ++k) extentOf(items[k], s, legend);
  if (drawing.empty() || legend.empty()) return;
  if (legend.x1 < drawing.x0 || legend.x0 > drawing.x1) return;  // not under it
  const double need = legend.y1 + gap * s - drawing.y0;
  if (need <= 0) return;
  const double top = (paper->h - kMargin - 1.0) * s;
  double ceiling = top;
  const double middle = (drawing.y0 + drawing.y1) / 2;
  double blockedFrom = drawing.x1 + 1.0 * s;  // the left end of what stops it
  for (std::size_t k = drawingEnd; k < legendFirst; ++k) {
    Box b;
    extentOf(items[k], s, b);
    if (b.empty() || b.y0 <= middle || b.x1 < drawing.x0 || b.x0 > drawing.x1) continue;
    ceiling = std::min(ceiling, b.y0 - 1.0 * s);
    if (b.y0 - 1.0 * s < drawing.y1 + need) blockedFrom = std::min(blockedFrom, b.x0);
  }
  // docs/467 §6 (the 提出用 1FL 設備図 of example H): stopped by the north mark at its right corner only, with room on the
  // left and over it: moved left clear of the mark first, then up as far as it needs.
  if (const double left = drawing.x1 + 1.0 * s - blockedFrom;
      left > 0 && ceiling - drawing.y1 < need && top - drawing.y1 >= need && drawing.x0 - left >= (kLeftMargin + 1.0) * s) {
    for (std::size_t k = 0; k < drawingEnd; ++k) translate(items[k], -left, 0);
    ceiling = top;
  }
  const double by = std::min(need, ceiling - drawing.y1);
  if (by <= 0) return;
  for (std::size_t k = 0; k < drawingEnd; ++k) translate(items[k], 0, by);
}

// Lane sitefix2 (A-9): the construction set's services plan (larger, with a legend row for each kind of pipe) that could not
// be lifted clear: its caption (item `caption`) beside the legend, over the title block, not on the legend's rows.
void captionBesideLegend(std::vector<Item>& items, std::size_t caption, std::size_t legendFirst, const Paper* paper, double s) {
  if (caption >= legendFirst || legendFirst >= items.size()) return;
  Box words, legend;
  extentOf(items[caption], s, words);
  for (std::size_t k = legendFirst; k < items.size(); ++k) extentOf(items[k], s, legend);
  if (legend.y1 <= words.y0 || legend.x1 <= words.x0 || legend.x0 >= words.x1) return;
  const double by = legend.x1 + 3.0 * s - words.x0;
  if (words.x1 + by > (paper->w - kMargin - 1.0) * s || words.y0 < (kMargin + kTitleH + 1.0) * s) return;
  translate(items[caption], by, 0);
}

void appendLegend(std::vector<Item>& items, const Paper* paper, double s, const std::set<int>& hatchPatterns = {},
                  const std::set<std::string>& symbols = {}, bool pens = true, const std::map<std::string, double>& sizes = {},
                  bool overTitle = false) {  // lane refbuild1: in the column over the title block, as wide as it
  // lane symscale: the 通し柱's ring as drawn (View::symbolSizes), else 1.5 mm
  const double throughRingMm = sizes.count("through_ring") ? sizes.at("through_ring") : 1.5;
  auto P = [&](double x, double y) { return gp_Pnt2d(x * s, y * s); };
  static constexpr std::pair<Pen, const char*> kLegend[] = {
      {Pen::Hidden, "隠れ線"},          {Pen::Grid, "通り芯・中心線"},   {Pen::Boundary, "敷地境界線"},
      {Pen::Ground, "地盤線（GL）"},    {Pen::HeightLimit, "高さ制限"}, {Pen::HeightReview, "高さ制限（未確認）"},
      {Pen::FireLimit3, "延焼のおそれのある部分（1階 3m）"}, {Pen::FireLimit5, "延焼のおそれのある部分（2階以上 5m）"},
      {Pen::FireCompartment, "防火区画"}, {Pen::Insulation, "断熱ライン（断熱材の位置）"}};
  bool used[kPenCount] = {};
  std::pair<int, double> penOf[kPenCount];  // A6-2: the legend's sample in the project's pen (its colour and width)
  for (auto& p : penOf) p = {-1, 0.0};
  // Lane hlast (例題H の 3 回目の比べ 申9): a line with its own legend words (Item::legend: the site plan's roofs, wall
  // setback line, ground contact, each its own dashes) has its own row, in its own dashes; its pen's row only for the
  // lines without.
  struct Named {
    Pen pen;
    int dash, rgb;
    double width;
    std::string words;
  };
  std::vector<Named> named;
  for (const Item& i : items)
    if (i.kind == Item::Kind::Line || i.kind == Item::Kind::Polyline || i.kind == Item::Kind::Arc) {
      // (lane draftfix: an earth floor's pattern needs no row: the floor is named 土間 on it)
      if (!i.legend.empty() && !isFloorPattern(i) && !isUnderlay(i)) {
        if (std::none_of(named.begin(), named.end(), [&](const Named& n) { return n.words == i.legend; }))
          named.push_back({i.pen, i.dash, i.rgb, i.width, i.legend});
        continue;
      }
      if (!used[static_cast<int>(i.pen)]) penOf[static_cast<int>(i.pen)] = {i.rgb, i.width};
      used[static_cast<int>(i.pen)] = true;
    }
  std::vector<std::pair<Pen, std::string>> rows;
  std::vector<int> rowDash;
  const bool site = symbols.count("site_plan") > 0;  // lane siteplan1: the road's centre line and the removed things say what they are
  for (const auto& row : kLegend)
    if (pens && used[static_cast<int>(row.first)] && !(site && (row.first == Pen::Hidden || row.first == Pen::Grid))) rows.push_back(row), rowDash.push_back(0);
  // lane nobori3: a line with its own legend words has its row on a framing plan too (the 登り梁's ridge line and arrows;
  // the pens' own rows stay off there)
  for (const Named& n : named)
    if (pens || symbols.count("sloped_beam") || symbols.count("roof_sway")) {  // lane sway1: the 振れ止め's dashed lines
      rows.push_back({n.pen, n.words});
      rowDash.push_back(n.dash);
    }
  // docs/326: the cut layers' hatching drawn on the sheet: a small cut box hatched the same way, after the lines.
  std::vector<std::pair<int, std::string>> hatches;
  constexpr int kMarkCode = 60;  // lane marks1: the materials' marks (MaterialMark.h), kMarkCode + the pattern
  for (const int pattern : markPatterns())
    if (hatchPatterns.count(pattern)) hatches.push_back({kMarkCode + pattern, markName(markOfPattern(pattern))});
  if (symbols.count("through_column")) hatches.push_back({3, "通し柱"});  // docs/327: a ringed column
  if (symbols.count("column_cut")) hatches.push_back({13, "管柱"});         // docs/340: a crossed square
  if (symbols.count("stud_cut")) hatches.push_back({14, "間柱"});           // docs/340: one diagonal
  if (symbols.count("member_cut")) hatches.push_back({13, "切断した構造材"});  // lane drawmarks
  // docs/334: the devices drawn, each kind (and note) a row: the symbol and the manual's words with the note.
  std::vector<std::string> deviceKinds;
  // docs/lanes/smallfix4.md (A2-4): the detectors' rows name the region's fire prevention ordinance (横浜市火災予防条例
  // 第35条の3), when the drawing has it.
  std::string alarmLaw;
  for (const std::string& symbol : symbols)
    if (symbol.rfind("home_fire_alarm_law|", 0) == 0) alarmLaw = symbol.substr(std::string("home_fire_alarm_law|").size());
  for (const auto& [key, label] : doc::Modeler::deviceKinds())
    for (const std::string& symbol : symbols) {
      if (symbol.rfind("device:" + key + "|", 0) != 0) continue;
      const std::string note = symbol.substr(std::string("device:" + key + "|").size());
      deviceKinds.push_back(key);
      // Lane review10: an electric cooker (fuel: electric) is not 火を使用する設備器具 (令第20条の3・第128条の4第4項).
      const bool electric = key == "cooking_appliance" && note.rfind("electric:", 0) == 0;
      const std::string said = electric ? note.substr(9) : note, name = electric ? "電気こんろ（火を使用しない）" : label;
      std::string words = said.empty() ? name : name + "　" + said;
      if (!alarmLaw.empty() && (key == "smoke_detector" || key == "heat_detector")) words += "（" + alarmLaw + "）";
      hatches.push_back({1000 + static_cast<int>(deviceKinds.size()) - 1, words});
    }
  for (const auto& [key, label] : mepMarkKinds())  // lane mep1: the fixtures' taps and drains on a services plan
    if (symbols.count(key)) {
      deviceKinds.push_back(key);
      hatches.push_back({1000 + static_cast<int>(deviceKinds.size()) - 1, label});
    }
  for (const std::string& symbol : symbols)  // lane light1: the 電灯・コンセント図's ("light:<order>.<variant>|words")
    if (const auto bar = symbol.find('|'); symbol.rfind("light:", 0) == 0 && bar != std::string::npos) {
      deviceKinds.push_back(symbol.substr(0, bar));
      hatches.push_back({1000 + static_cast<int>(deviceKinds.size()) - 1, symbol.substr(bar + 1)});
    }
  std::vector<int> ceilingFinishes;  // lane ceiling2: the 天井伏図's finishes, each its pattern and its symbol
  for (const std::string& symbol : symbols)
    if (const auto bar = symbol.find('|'); symbol.rfind(doc::kCeilingFinishSymbol, 0) == 0 && bar != std::string::npos) {
      ceilingFinishes.push_back(std::atoi(symbol.c_str() + std::string(doc::kCeilingFinishSymbol).size()));
      hatches.push_back({500 + static_cast<int>(ceilingFinishes.size()) - 1, symbol.substr(bar + 1)});
    }
  if (symbols.count("airflow")) hatches.push_back({19, "空気の流れ"});  // A2-2
  // docs/335: the 防火設備 drawn, a row per specification.
  for (const std::string& symbol : symbols)
    if (symbol.rfind("fire_equipment|", 0) == 0) hatches.push_back({12, "防火設備　" + symbol.substr(15)});
  // docs/333: the bracing plan's lines and columns, in the manual's legend words.
  if (symbols.count("wall_general")) hatches.push_back({6, "一般壁"});
  if (symbols.count("wall_opening")) hatches.push_back({7, "開口部"});
  if (symbols.count("bearing_wall")) hatches.push_back({8, "耐力壁"});
  if (symbols.count("semi_bearing_wall")) hatches.push_back({17, "準耐力壁等（腰壁・垂れ壁を含む）"});  // docs/397
  if (symbols.count("column_box")) hatches.push_back({9, "柱"});
  if (symbols.count("through_column_box")) hatches.push_back({10, "通し柱"});
  // Lane drawlabels (docs/454 §3): a column standing close to another, its number taken out on a leader.
  // (lane structdraw: its own sample, 28; 22 is the 1階床伏図's sill outline, drawn first for all three that had it)
  if (symbols.count("column_box_leader")) hatches.push_back({28, "柱（近接する柱は小さい□、番号は引出線の先）"});
  // Lane drawlabels (D-22): the floor's holes as the framing plan marks them.
  if (symbols.count("floor_hole_stair")) hatches.push_back({23, "床の開口（階段）"});
  if (symbols.count("floor_hole")) hatches.push_back({23, "床の開口（吹抜）"});
  // docs/364: the 基礎・土台伏図's marks.
  if (symbols.count("anchor_bolt")) hatches.push_back({15, "アンカーボルト M12（土台用）"});
  if (symbols.count("sill_joint")) hatches.push_back({16, "土台の継手"});
  if (symbols.count("member_joint")) hatches.push_back({16, "継手"});  // lane floorfound (D-18)
  if (symbols.count("floor_plan_sill")) hatches.push_back({22, "土台"});  // lane floorfound (D-24)
  if (symbols.count("upper_column")) hatches.push_back({24, "上の階の柱を受ける梁（太線）"});  // lane posts (D-5), structdraw
  // lane structdraw: the framing plans' columns as the S3 example (日本住宅・木材技術センター) draws them
  if (symbols.count("frame_column")) hatches.push_back({33, "管柱"});
  if (symbols.count("lower_column")) hatches.push_back({34, "下の階の柱"});
  if (symbols.count("joist_thin")) hatches.push_back({41, "根太"});  // lane plainframe1
  if (symbols.count("girder_under")) hatches.push_back({42, "大引"});
  if (symbols.count("plan_girder")) hatches.push_back({22, "大引（床束のある材）"});
  if (symbols.count("plan_purlin")) hatches.push_back({22, "棟木・母屋（小屋束のある材）"});
  if (symbols.count("plan_rafter")) hatches.push_back({41, "垂木"});
  if (symbols.count("frame_board")) hatches.push_back({43, "面材の耐力壁"});
  if (symbols.count("upper_column_box")) hatches.push_back({35, "上の階の柱"});
  if (symbols.count("column_both")) hatches.push_back({36, "上の階と下の階の柱"});
  if (symbols.count("frame_through")) hatches.push_back({37, "通し柱"});
  // lane drawfix 2026-12-20 (S3 p.4 凡例「下階柱 ×」「通し柱 大きい○」): on a 小屋伏図 a through column ends under the 桁 as the others:
  // its × in the large ring, no □ (the □ is a column standing on the plan's floor; none stands over the 桁)
  if (symbols.count("frame_through_below")) hatches.push_back({38, "通し柱（下の階）"});
  if (symbols.count("roof_fall")) hatches.push_back({31, "屋根の流れ・勾配"});  // lane structdraw (C-4)
  if (const bool two = symbols.count("foundation_section_mark_2") > 0; two || symbols.count("foundation_section_mark"))
    hatches.push_back({32, two ? "基礎の断面記号" : "基礎の断面記号"});  // lane structdraw (C-6)
  if (symbols.count("hold_down_anchor"))  // lane structdraw (A-1)
    hatches.push_back({26, "アンカーボルト M" + std::to_string(sizes.count("hold_down_dia") ? static_cast<int>(sizes.at("hold_down_dia")) : 16) + "（引き寄せ金物用）"});
  if (symbols.count("through_column_elevation")) hatches.push_back({25, "通し柱"});  // lane posts (D-15)
  if (symbols.count("floor_post")) hatches.push_back({21, "床束"});  // lane framefix (D-2)
  if (symbols.count("roof_post")) hatches.push_back({27, "小屋束"});  // lane roofframe (D-21), structdraw
  if (symbols.count("foundation_pile")) hatches.push_back({20,"杭の中心"});  // lane pile2
  for (const std::string& symbol : symbols)  // docs/lanes/struct2 (A7-2): the 床下の換気孔 (令22条)
    if (symbol.rfind("underfloor_vent|", 0) == 0) hatches.push_back({18, "床下の換気孔　" + symbol.substr(16)});
  constexpr int kMarkRow = 5000;  // lane plainframe1: a mark written on the drawing and what it is (「(に)」, 「A」): "mark_row|order|mark|words"
  std::vector<std::string> markRows;
  for (const std::string& symbol : symbols)
    if (const std::string head = "mark_row|"; symbol.rfind(head, 0) == 0) {
      const std::size_t a = symbol.find('|', head.size()), b = a == std::string::npos ? a : symbol.find('|', a + 1);
      if (b == std::string::npos) continue;
      markRows.push_back(symbol.substr(a + 1, b - a - 1));
      hatches.push_back({kMarkRow + static_cast<int>(markRows.size()) - 1, symbol.substr(b + 1)});
    }
  // docs/331: the MLIT manual's legend words for the brace marks.
  if (symbols.count("brace_double")) hatches.push_back({5, "筋かいダブル"});
  if (symbols.count("brace")) hatches.push_back({4, "筋かいシングル"});
  if (!rows.empty() || !hatches.empty()) {
    constexpr double rowH = 5.0, sample = 14.0;
    const double x0 = overTitle ? paper->w - kMargin - kTitleW + 2 : kLeftMargin + 4;
    const double room = overTitle ? kTitleW - 4 : paper->w - kMargin - kTitleW - 4 - x0;
    // docs/344: each column as wide as its longest words (they ran into the title block at 75 mm each); when the
    // columns do not fit beside the title block, more rows, the legend growing up into the drawing's margin.
    std::vector<std::string> words;
    for (const auto& r : rows) words.push_back(r.second);
    for (const auto& h : hatches) words.push_back(h.second);
    const auto widthOf = [](const std::string& w) {  // paper mm at 2.5 mm high: full-width characters 2.5, others 1.5
      double out = 0;
      for (std::size_t k = 0; k < w.size();) {
        const unsigned char c = static_cast<unsigned char>(w[k]);
        const std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        out += n >= 3 ? 2.5 : 1.5;
        k += n;
      }
      return out;
    };
    // Lane drawcheck (例題H の 1FL 平面図): a long row (a device with its note, 「こんろ等（…）　ガスこんろ 都市ガス13A（…）」)
    // made its whole column as wide, two columns only fitted beside the title block, and the legend grew so tall that the
    // plan went down to 1:150 (its 2FL stayed 1:100). A row wider than kWrap is written on two lines (broken after a space
    // or before a bracket), taking two places in its column.
    constexpr double kWrap = 62.0;
    std::vector<std::pair<std::string, std::string>> broken(words.size());
    for (std::size_t k = 0; k < words.size(); ++k) {
      const std::string& w = words[k];
      if (widthOf(w) <= kWrap) continue;
      std::size_t best = std::string::npos, hard = std::string::npos;
      for (std::size_t i = 0; i < w.size();) {
        const unsigned char c = static_cast<unsigned char>(w[i]);
        const std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (i > 0 && widthOf(w.substr(0, i)) <= kWrap) {
          hard = i;
          if (w.compare(i, 3, "（") == 0 || w[i - 1] == ' ' || (i >= 3 && w.compare(i - 3, 3, "　") == 0) ||
              (i >= 3 && w.compare(i - 3, 3, "・") == 0) || (i >= 3 && w.compare(i - 3, 3, "、") == 0))
            best = i;
        }
        i += n;
      }
      const std::size_t cut = best != std::string::npos && widthOf(w.substr(0, best)) >= kWrap / 3 ? best : hard;
      if (cut == std::string::npos || cut == 0 || cut >= w.size()) continue;
      // the break after a space keeps the space on the first line: the two lines read back as the row's words
      if (const std::string second = w.substr(cut); !second.empty()) broken[k] = {w.substr(0, cut), second};
    }
    const auto lineWidth = [&](std::size_t k) {
      return broken[k].first.empty() ? widthOf(words[k]) : std::max(widthOf(broken[k].first), widthOf(broken[k].second));
    };
    const int basePerColumn = overTitle ? 1 : static_cast<int>((kTitleH - rowH) / rowH);
    int perColumn = basePerColumn;
    std::vector<double> columnX;
    std::vector<std::pair<std::size_t, int>> place(words.size());  // each row's column and its place in it
    for (;; ++perColumn) {
      columnX.clear();
      double x = x0, widest = 0;
      int used = perColumn;  // places used in the column being filled (a full one at first: start a column)
      for (std::size_t k = 0; k < words.size(); ++k) {
        const int need = broken[k].first.empty() ? 1 : 2;
        if (used + need > perColumn) {
          if (!columnX.empty()) x += sample + 2 + widest + 6;
          columnX.push_back(x);
          widest = 0;
          used = 0;
        }
        place[k] = {columnX.size() - 1, used};
        used += need;
        widest = std::max(widest, lineWidth(k));
      }
      x += sample + 2 + widest + 6;
      if (x - 6 <= x0 + room || perColumn >= 40) break;
    }
    const double top = overTitle ? kMargin + kTitleH + 3 + (perColumn + 0.5) * rowH : kMargin + kTitleH - 2 + (perColumn - basePerColumn) * rowH;
    const auto at = [&](std::size_t k) {
      return std::make_pair(columnX[place[k].first], top - (static_cast<double>(place[k].second) + 1.5) * rowH);
    };
    const std::size_t legendStart = items.size();
    items.push_back(text(Pen::Text, P(x0, top - rowH / 2), "凡例", 3.0, 0, 1));
    for (std::size_t k = 0; k < rows.size(); ++k) {
      const auto [x, y] = at(k);
      Item sampleLine = line(rows[k].first, P(x, y), P(x + sample, y));
      std::tie(sampleLine.rgb, sampleLine.width) = penOf[static_cast<int>(rows[k].first)];
      sampleLine.dash = rowDash[k];  // lane hlast
      for (const Named& n : named)
        if (n.words == rows[k].second) sampleLine.rgb = n.rgb, sampleLine.width = n.width;
      // Lane workfix1: a line drawn with a head at its low end (the roofs' fall, a sloped ceiling's): so in its sample.
      if (rows[k].second.find("矢印の先が低い") != std::string::npos) {
        sampleLine.points = {P(x + 1, y), P(x + sample - 1, y)};
        for (const double side : {1.0, -1.0}) {
          Item head = sampleLine;
          head.points = {P(x + sample - 1, y), P(x + sample - 1 - 2.2 * std::cos(0.4), y + side * 2.2 * std::sin(0.4))};
          items.push_back(std::move(head));
        }
      }
      // Lane marks1: a line with strokes, a letter or a second line of its own, as drawn.
      if (sampleLine.dash >= 5 && sampleLine.dash <= 8) {
        for (Item& i : pipeLine(sampleLine, P(x, y), P(x + sample, y), s)) items.push_back(std::move(i));
      } else {
        const std::string& said = rows[k].second;
        const auto stroke = [&](double xa, double ya, double xb, double yb) {
          Item i = sampleLine;
          i.points = {P(xa, ya), P(xb, yb)};
          items.push_back(std::move(i));
        };
        if (said == detail::kRetainingWallLegend)
          for (double t = x + 1.5; t < x + sample; t += 2.0) items.push_back(line(Pen::Visible, P(t, y), P(t - 0.6, y + 1.2)));
        if (said == detail::kFenceLegend)
          for (double t = x + 0.75; t < x + sample; t += 1.5) stroke(t, y - 0.6, t, y + 0.6);
        if (said == detail::kBlockWallLegend) {
          for (const double off : {-0.6, 0.6}) stroke(x, y + off, x + sample, y + off);
          items.push_back(text(Pen::Text, P(x + sample + 2, y), said, 2.5, 0, 1));
          continue;
        }
        if (said == detail::kDrainRouteLegend)
          for (const double side : {0.7, -0.7}) stroke(x + sample, y, x + sample - 2.0, y + side);
        items.push_back(std::move(sampleLine));
      }
      items.push_back(text(Pen::Text, P(x + sample + 2, y), rows[k].second, 2.5, 0, 1));
    }
    for (std::size_t h = 0; h < hatches.size(); ++h) {
      const std::size_t k = rows.size() + h;
      const auto [x, y] = at(k);
      if (hatches[h].first == 20) {  // lane pile2: the pile's mark as drawn (⊕)
        for (Item& i : doc::pileMark(P(x + sample / 2, y), s)) items.push_back(std::move(i));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 22) {  // lane floorfound (D-24): the 1階床伏図's sill outline (a long thin box)
        Item box;
        box.kind = Item::Kind::Polyline;
        box.pen = Pen::Visible;
        box.closed = true;
        box.points = {P(x, y - 0.6), P(x + sample, y - 0.6), P(x + sample, y + 0.6), P(x, y + 0.6)};
        items.push_back(std::move(box));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 24) {  // lane posts (D-5), structdraw: the 受け梁's thick line
        items.push_back(line(Pen::Cut, P(x + 1, y), P(x + sample - 1, y)));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 25) {  // lane posts (D-15): a through column's sides drawn on across a beam's band
        const double cx = x + sample / 2;
        items.push_back(line(Pen::Visible, P(x, y - 0.5), P(x + sample, y - 0.5)));
        items.push_back(line(Pen::Visible, P(x, y + 0.5), P(x + sample, y + 0.5)));
        items.push_back(line(Pen::Visible, P(cx - 0.6, y - 1.4), P(cx - 0.6, y + 1.4)));
        items.push_back(line(Pen::Visible, P(cx + 0.6, y - 1.4), P(cx + 0.6, y + 1.4)));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 21) {  // lane framefix (D-2): the floor post's mark as drawn (a circle with a cross)
        const double cx = x + sample / 2, r = 1.2, d = r * std::sqrt(0.5);
        Item circle;
        circle.kind = Item::Kind::Polyline;
        circle.pen = Pen::Visible;
        circle.closed = true;
        for (int k = 0; k < 24; ++k) circle.points.push_back(P(cx + r * std::cos(k * M_PI / 12), y + r * std::sin(k * M_PI / 12)));
        items.push_back(std::move(circle));
        items.push_back(line(Pen::Visible, P(cx - d, y - d), P(cx + d, y + d)));
        items.push_back(line(Pen::Visible, P(cx - d, y + d), P(cx + d, y - d)));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 27) {  // lane structdraw: the 小屋束's mark as drawn (a small open ring)
        const double cx = x + sample / 2, r = 0.6;
        Item ring;
        ring.kind = Item::Kind::Polyline;
        ring.pen = Pen::Visible;
        ring.closed = true;
        for (int k = 0; k < 24; ++k) ring.points.push_back(P(cx + r * std::cos(k * M_PI / 12), y + r * std::sin(k * M_PI / 12)));
        items.push_back(std::move(ring));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 26) {  // lane structdraw: the M16 anchor bolt (△, open)
        const double cx = x + sample / 2;
        Item tri;
        tri.kind = Item::Kind::Polyline;
        tri.pen = Pen::Visible;
        tri.closed = true;
        tri.points = {P(cx, y + 1.1), P(cx - 0.95, y - 0.55), P(cx + 0.95, y - 0.55)};
        items.push_back(std::move(tri));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 15 || hatches[h].first == 16) {  // docs/364: ● the anchor bolt, ▽ the sill's joint
        const double cx = x + sample / 2;
        Item mark;
        if (hatches[h].first == 15) {
          mark.kind = Item::Kind::Polyline;  // lane structdraw: ○ (open)
          mark.closed = true;
          for (int k = 0; k < 16; ++k) mark.points.push_back(P(cx + 0.8 * std::cos(k * M_PI / 8), y + 0.8 * std::sin(k * M_PI / 8)));
        } else {
          // lane structdraw (A-4): as drawn: a member (two lines), the short line across it and the small ▼ by it
          items.push_back(line(Pen::Visible, P(x, y - 0.6), P(x + sample, y - 0.6)));
          items.push_back(line(Pen::Visible, P(x, y + 0.6), P(x + sample, y + 0.6)));
          items.push_back(line(Pen::Visible, P(cx, y - 1.2), P(cx, y + 1.2)));
          mark.kind = Item::Kind::Polyline;  // ▽ open
          mark.closed = true;
          mark.points = {P(cx, y + 1.2), P(cx - 0.5, y + 2.2), P(cx + 0.5, y + 2.2)};
        }
        mark.pen = Pen::Visible;
        items.push_back(std::move(mark));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 13 || hatches[h].first == 14) {  // docs/340: 管柱 ×, 間柱 ／ in their cut
        const double cx = x + sample / 2;
        const double hw = hatches[h].first == 13 ? 1.4 : 0.7, hh = 1.4;  // larger than the cut at 1:100, to be read
        Item box;
        box.kind = Item::Kind::Polyline;
        box.pen = Pen::Cut;
        box.closed = true;
        box.points = {P(cx - hw, y - hh), P(cx + hw, y - hh), P(cx + hw, y + hh), P(cx - hw, y + hh)};
        items.push_back(box);
        items.push_back(line(Pen::Visible, P(cx - hw, y - hh), P(cx + hw, y + hh)));
        if (hatches[h].first == 13) items.push_back(line(Pen::Visible, P(cx - hw, y + hh), P(cx + hw, y - hh)));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 12) {  // docs/335: 防 in its box
        const double cx = x + sample / 2;
        Item square;
        square.kind = Item::Kind::Polyline;
        square.pen = Pen::Visible;
        square.closed = true;
        square.points = {P(cx - 1.6, y - 1.6), P(cx + 1.6, y - 1.6), P(cx + 1.6, y + 1.6), P(cx - 1.6, y + 1.6)};
        items.push_back(square);
        items.push_back(text(Pen::Text, P(cx, y), "防", 2.4, 1, 1));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 19) {  // A2-2: the 空気の流れ arrow as on the plan
        for (Item& item : airflowArrow(P(x + 1, y), P(x + sample - 1, y), s)) items.push_back(std::move(item));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first >= kMarkRow) {  // lane plainframe1
        items.push_back(text(Pen::Text, P(x + sample / 2, y), markRows[static_cast<std::size_t>(hatches[h].first - kMarkRow)], 2.5, 1, 1));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first >= 1000) {  // docs/334: a device, its symbol as on the plan
        const std::string& kind = deviceKinds[static_cast<std::size_t>(hatches[h].first - 1000)];
        // lane ceiling2: a light's on the 天井伏図 with its middle in the row (a wall light's lay on the row over it)
        for (Item& item : doc::isLightDeviceKind(kind) ? lightSample("light." + kind, P(x + sample / 2, y), s)
                                                       : deviceSymbol(kind, P(x + sample / 2, y), gp_Vec2d(1, 0), s))
          items.push_back(std::move(item));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first >= 500) {  // lane ceiling2: a ceiling finish's pattern, as on the plan
        const int index = ceilingFinishes[static_cast<std::size_t>(hatches[h].first - 500)];
        Item box;
        box.kind = Item::Kind::Polyline;
        box.pen = Pen::Visible;
        box.closed = true;
        box.points = {P(x, y - 1.9), P(x + sample, y - 1.9), P(x + sample, y + 1.9), P(x, y + 1.9)};
        if (index < 9999)
          for (Item& i : doc::ceilingPattern(index, {box.points}, {}, s)) items.push_back(std::move(i));
        items.push_back(std::move(box));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 18) {  // the 床下の換気孔 as the 基礎・土台伏図 draws it: a box with its diagonals
        const double cx = x + sample / 2;
        const gp_Pnt2d a = P(cx - 1.5, y - 0.6), b = P(cx + 1.5, y - 0.6), c = P(cx + 1.5, y + 0.6), d = P(cx - 1.5, y + 0.6);
        Item box;
        box.kind = Item::Kind::Polyline;
        box.pen = Pen::Visible;
        box.closed = true;
        box.points = {a, b, c, d};
        items.push_back(box);
        items.push_back(line(Pen::Visible, a, c));
        items.push_back(line(Pen::Visible, d, b));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 17) {  // docs/397: the 準耐力壁等 as the bracing plan draws it (thick, ticks across)
        items.push_back(line(Pen::Cut, P(x + 2, y), P(x + sample - 2, y)));
        for (double t = x + 3.5; t < x + sample - 2; t += 3.0) items.push_back(line(Pen::Visible, P(t, y - 0.8), P(t, y + 0.8)));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 23) {  // lane drawlabels: the hole crossed
        Item box;
        box.kind = Item::Kind::Polyline;
        box.pen = Pen::Visible;
        box.closed = true;
        box.points = {P(x + 2, y - 1.4), P(x + sample - 2, y - 1.4), P(x + sample - 2, y + 1.4), P(x + 2, y + 1.4)};
        items.push_back(box);
        items.push_back(line(Pen::Visible, P(x + 2, y - 1.4), P(x + sample - 2, y + 1.4)));
        items.push_back(line(Pen::Visible, P(x + 2, y + 1.4), P(x + sample - 2, y - 1.4)));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first >= 33 && hatches[h].first <= 38) {  // lane structdraw: the framing plans' columns (38: lane drawfix 2026-12-20)
        const double cx = x + sample / 2, hw = 1.0;
        const int code = hatches[h].first;
        const gp_Pnt2d a = P(cx - hw, y - hw), b = P(cx + hw, y - hw), c = P(cx + hw, y + hw), d = P(cx - hw, y + hw);
        if (code != 34 && code != 38) {
          Item sq;
          sq.kind = Item::Kind::Polyline;
          sq.pen = Pen::Visible;
          sq.closed = true;
          sq.points = {a, b, c, d};
          items.push_back(sq);
          if (code == 35) {
            sq.points = {P(cx - hw - 0.4, y - hw - 0.4), P(cx + hw + 0.4, y - hw - 0.4), P(cx + hw + 0.4, y + hw + 0.4), P(cx - hw - 0.4, y + hw + 0.4)};
            items.push_back(sq);
          }
        }
        if (code == 34 || code == 36 || code == 38) {
          items.push_back(line(Pen::Visible, a, c));
          items.push_back(line(Pen::Visible, d, b));
        }
        if (code == 37 || code == 38) items.push_back(circle(Pen::Visible, P(cx, y), throughRingMm * s));  // lane symscale: as drawn
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 28) {  // lane drawlabels: the small square on the column, the leader to its number
        const double cx = x + 2.5, nx = x + sample - 2.5;
        Item small;
        small.kind = Item::Kind::Polyline;
        small.pen = Pen::Visible;
        small.closed = true;
        small.points = {P(cx - 0.5, y - 0.5), P(cx + 0.5, y - 0.5), P(cx + 0.5, y + 0.5), P(cx - 0.5, y + 0.5)};
        items.push_back(small);
        items.push_back(line(Pen::Text, P(cx + 0.5, y), P(nx - 1.2, y)));
        Item square = small;
        square.points = {P(nx - 1.2, y - 1.2), P(nx + 1.2, y - 1.2), P(nx + 1.2, y + 1.2), P(nx - 1.2, y + 1.2)};
        items.push_back(square);
        items.push_back(text(Pen::Text, P(nx, y), "n", 1.8, 1, 1));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first >= 6 && hatches[h].first <= 10) {  // docs/333: as the bracing plan draws them
        const int code = hatches[h].first;
        const double cx = x + sample / 2;
        if (code == 6) items.push_back(line(Pen::Visible, P(x + 2, y), P(x + sample - 2, y))), items.back().width = kGeneralWallWidth;
        if (code == 7) {  // lane structdraw (D-3): as drawn, 0.8 each side
          items.push_back(line(Pen::Visible, P(x + 2, y - 0.8), P(x + sample - 2, y - 0.8)));
          items.push_back(line(Pen::Visible, P(x + 2, y + 0.8), P(x + sample - 2, y + 0.8)));
        }
        if (code == 8) items.push_back(line(Pen::Cut, P(x + 2, y), P(x + sample - 2, y))), items.back().width = kBearingWallWidth;
        if (code == 9 || code == 10) {
          Item square;
          square.kind = Item::Kind::Polyline;
          square.pen = Pen::Visible;
          square.closed = true;
          square.points = {P(cx - 1.2, y - 1.2), P(cx + 1.2, y - 1.2), P(cx + 1.2, y + 1.2), P(cx - 1.2, y + 1.2)};
          items.push_back(square);
          items.push_back(text(Pen::Text, P(cx, y), "n", 1.8, 1, 1));
          if (code == 10) items.push_back(circle(Pen::Visible, P(cx, y), 1.2 * std::sqrt(2.0) * 1.1 * s));
        }
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 43) {  // lane plainframe1: a board over its bay
        const double left = x + sample * 0.3, right = x + sample * 0.7;
        for (const double way : {-1.0, 1.0}) {
          items.push_back(line(Pen::Hidden, P(left, y - 1.5 * way), P(right, y + 1.5 * way)));
          items.back().width = detail::kThinMember;
        }
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 41 || hatches[h].first == 42) {  // lane plainframe1: the joist thin and solid, the 大引 under it dashed
        for (const double side : {-0.5, 0.5}) {
          items.push_back(line(hatches[h].first == 41 ? Pen::Visible : Pen::Hidden, P(x, y + side), P(x + sample, y + side)));
          if (hatches[h].first == 41) items.back().width = detail::kThinMember;
        }
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 31) {  // lane structdraw (C-4): the fall's arrow and a dashed line
        items.push_back(line(Pen::Visible, P(x + 1, y + 0.8), P(x + sample - 3, y + 0.8)));
        Item head;
        head.kind = Item::Kind::Polyline;
        head.pen = Pen::Visible;
        head.closed = true;
        head.points = {P(x + sample - 1, y + 0.8), P(x + sample - 3, y + 1.4), P(x + sample - 3, y + 0.2)};
        items.push_back(std::move(head));
        items.push_back(line(Pen::Hidden, P(x + 1, y - 0.9), P(x + sample - 1, y - 0.9)));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 32) {  // lane structdraw (C-6): the section mark across a stem
        items.push_back(line(Pen::Visible, P(x + 2, y - 0.5), P(x + sample - 2, y - 0.5)));
        items.push_back(line(Pen::Visible, P(x + 2, y + 0.5), P(x + sample - 2, y + 0.5)));
        items.push_back(line(Pen::Cut, P(x + sample / 2, y - 1.6), P(x + sample / 2, y + 1.6)));
        items.push_back(text(Pen::Text, P(x + sample / 2 + 1.2, y + 1.6), "F1", 2.5, 0, 1));  // lane drawcheck: 2.5 mm (was 1.8)
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first > kMarkCode && hatches[h].first < 500) {  // lane marks1: as the drawings have it
        for (Item& i : markSample(markOfPattern(hatches[h].first - kMarkCode), (x + (sample - 10) / 2) * s, (y - 1.9) * s, (x + (sample + 10) / 2) * s, (y + 1.9) * s, s))
          items.push_back(std::move(i));
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 4 || hatches[h].first == 5) {  // docs/331: the open triangles, as on the plans
        const double cx = x + sample / 2;
        Item edge;
        edge.kind = Item::Kind::Polyline;
        edge.pen = Pen::Visible;
        edge.closed = true;
        if (hatches[h].first == 5) {
          edge.points = {P(cx - 2.0, y - 0.7), P(cx + 2.0, y - 0.7), P(cx, y + 0.7)};
        } else {
          // The head (柱頭) at the upright side on the left, as the manual's legend draws it, named at each end.
          edge.points = {P(cx - 2.0, y + 0.7), P(cx - 2.0, y - 0.7), P(cx + 2.0, y - 0.7)};
          items.push_back(text(Pen::Text, P(cx - 2.6, y), "柱頭", 1.8, 2, 1));
          items.push_back(text(Pen::Text, P(cx + 2.6, y), "柱脚", 1.8, 0, 1));
        }
        items.push_back(edge);
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
      if (hatches[h].first == 3) {  // docs/327: the column's cut (a small square) in its ring
        Item square;
        square.kind = Item::Kind::Polyline;
        square.pen = Pen::Cut;
        square.closed = true;
        const double cx = x + sample / 2, half = 0.9;
        square.points = {P(cx - half, y - half), P(cx + half, y - half), P(cx + half, y + half), P(cx - half, y + half)};
        items.push_back(square);
        // docs/328: the column's cut crossed (structural timber) and the circle just round it.
        items.push_back(line(Pen::Visible, P(cx - half, y - half), P(cx + half, y + half)));
        items.push_back(line(Pen::Visible, P(cx - half, y + half), P(cx + half, y - half)));
        items.push_back(circle(Pen::Visible, P(cx, y), throughRingMm * s));  // lane submitset, symscale: as the plans' ring as drawn
        items.push_back(text(Pen::Text, P(x + sample + 2, y), hatches[h].second, 2.5, 0, 1));
        continue;
      }
    }
    // the rows written on two lines (above): their words as two lines, the second in the place under the first
    for (std::size_t k = 0; k < words.size(); ++k) {
      if (broken[k].first.empty()) continue;
      const std::size_t count = items.size();
      for (std::size_t i = legendStart; i < count; ++i)
        if (items[i].kind == Item::Kind::Text && items[i].text == words[k]) {
          items[i].text = broken[k].first;
          Item next = items[i];
          next.text = broken[k].second;
          for (gp_Pnt2d& q : next.points) q.SetY(q.Y() - rowH * s);
          items.push_back(std::move(next));
          break;
        }
    }
  }
}

}  // namespace

// Lane sitedims: a word's four corners on the view, turned with it (extentOf keeps words level).
static std::array<gp_Pnt2d, 4> wordCorners(const Item& word, double scale) {
  const double w = textWidth(word.text, word.height) * scale, h = word.height * scale;
  const gp_Vec2d u(std::cos(word.angle), std::sin(word.angle)), up(-std::sin(word.angle), std::cos(word.angle));
  const double x0 = -w * word.hAlign / 2.0, y0 = -h * word.vAlign / 2.0;
  const gp_XY o = word.points.front().XY();
  return {gp_Pnt2d(o + u.XY() * x0 + up.XY() * y0), gp_Pnt2d(o + u.XY() * (x0 + w) + up.XY() * y0),
          gp_Pnt2d(o + u.XY() * (x0 + w) + up.XY() * (y0 + h)), gp_Pnt2d(o + u.XY() * x0 + up.XY() * (y0 + h))};
}

static bool insideOutline(const gp_Pnt2d& p, const std::vector<gp_Pnt2d>& outline) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++)
    if ((outline[i].Y() > p.Y()) != (outline[j].Y() > p.Y()) &&
        p.X() < (outline[j].X() - outline[i].X()) * (p.Y() - outline[i].Y()) / (outline[j].Y() - outline[i].Y()) + outline[i].X())
      in = !in;
  return in;
}

// Lane ceiling2 (docs/lanes/ceiling2.md): the construction set's 電灯・コンセント図, the distances to its lights in small
// rooms side by side. Placed once every distance's lines are drawn, the shortest first (it has the fewest places): over
// its line, slid along its own span, under it, just beyond an end, or on a leader; the place with the least in the way.
// `values`: each value's index and its first line's.
void placeValuesInSpans(std::vector<Item>& items, const View& view, const std::vector<std::pair<std::size_t, std::size_t>>& values,
                        const SheetSpec& spec, double s) {
  std::set<std::size_t> open;  // not placed yet: not in the way
  for (const auto& [value, first] : values) open.insert(value);
  const auto ends = [&](std::size_t value) {
    // The dimension line, the ticks and the value are the last four things drawn.
    return std::make_pair(items[value - 3].points.front(), items[value - 3].points.back());
  };
  std::vector<std::pair<std::size_t, std::size_t>> order;
  for (const auto& v : values)
    if (v.first >= v.second + 3 && items[v.first - 3].points.size() == 2) order.push_back(v);
  const auto length = [&](std::size_t value) { return ends(value).first.Distance(ends(value).second); };
  std::stable_sort(order.begin(), order.end(), [&](const auto& a, const auto& b) { return length(a.first) < length(b.first) - 1e-6; });
  std::vector<Item> leaders;
  for (const auto& [index, first] : order) {
    const auto [a, b] = ends(index);
    const double span = a.Distance(b);
    open.erase(index);
    const gp_Pnt2d mid((a.XY() + b.XY()) / 2);
    if (span < 1e-9 || spec.labelPlacements.count(labelKey(view.spec.title, "dimension", items[index].text, mid))) continue;
    const double reach = span / 2 + 40.0 * s;
    std::vector<Item> hard, lines;  // the words and symbols; every distance's lines
    std::vector<const Item*> words;
    for (std::size_t i = 0; i < items.size(); ++i) {
      const Item& o = items[i];
      if (i == index || open.count(i) || o.points.empty() || isUnderlay(o)) continue;
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const gp_Pnt2d& p : o.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
      if (x0 > mid.X() + reach || x1 < mid.X() - reach || y0 > mid.Y() + reach || y1 < mid.Y() - reach) continue;
      if (o.kind == Item::Kind::Text) hard.push_back(o);
      else if (o.pen == Pen::Dimension) lines.push_back(o);
      else if (o.pen != Pen::Grid && o.pen != Pen::Hidden && o.pen != Pen::Level) hard.push_back(o);
    }
    for (const Item& o : items)
      if (o.kind == Item::Kind::Arc && !isUnderlay(o) && o.points.empty() && o.centre.Distance(mid) < reach + o.radius) hard.push_back(o);
    lines.insert(lines.end(), leaders.begin(), leaders.end());
    for (const Item& o : hard)
      if (o.kind == Item::Kind::Text) words.push_back(&o);
    Item& value = items[index];
    const gp_Pnt2d original = value.points.front();
    const gp_Vec2d along = gp_Vec2d(a, b) / span, up(-std::sin(value.angle), std::cos(value.angle));
    const double half = textWidth(value.text, value.height) * s / 2, under = -(2.0 + value.height + 0.6) * s;
    double least = 1e300;
    gp_Pnt2d best = original;
    std::optional<gp_Pnt2d> leader;
    const auto cost = [&](const gp_Pnt2d& at, double own) {
      value.points.front() = at;
      if (own >= least) return own;
      if (!textIsClear(value, hard, s, 0.3)) own += 100.0;
      if (own < least && !textIsClear(value, lines, s, 0.3)) own += 30.0;
      return own;
    };
    const auto attempt = [&](const gp_Vec2d& by, double own) {
      const gp_Pnt2d at = original.Translated(by);
      if (const double c = cost(at, own); c < least) least = c, best = at;
    };
    for (const double lift : {0.0, under}) {
      const double side = lift == 0.0 ? 0.0 : 1.0;
      attempt(up * lift, side);
      for (double d = 0.5 * s; d <= span / 2 - half + 1e-9; d += 0.5 * s)
        for (const double way : {1.0, -1.0}) attempt(along * (way * d) + up * lift, side + 0.1 * d / s);
      for (const double way : {1.0, -1.0}) attempt(along * (way * (span / 2 + half + 1.5 * s)) + up * lift, side + 3.0);
    }
    for (int ring = 2; ring <= 8 && least >= 30.0; ++ring)
      for (int k = 0; k < 16; ++k) {
        const double t = k * M_PI / 8;
        const gp_Pnt2d at = original.Translated(gp_Vec2d(std::cos(t), std::sin(t)) * (ring * 2.5 * s));
        const double c = cost(at, 5.0 + ring);
        if (c >= 30.0 || c >= least) continue;
        const gp_Pnt2d near = nearestOnWord(value, mid, s);
        const auto parts = clearOfText(mid, near, words, s, 0.3);
        if (parts.size() != 1 || parts.front().first.Distance(mid) > 1e-6 || parts.front().second.Distance(near) > 1e-6) continue;
        least = c, best = at, leader = near;
      }
    value.points.front() = best;
    if (leader) leaders.push_back(line(Pen::Text, mid, *leader));
  }
  items.insert(items.end(), leaders.begin(), leaders.end());
}

// Lane sitedims (docs/406 その 24・その 12 の 5, the site plan's dimension tiers): each value, with every dimension's lines
// already drawn (`values`: the value's index in `items`, its own lines just before it from `firsts`):
//  1. over its line where nothing crosses it (another tier's extension line included);
//  2. else along its line, between its ends (lane refcompare1: a long one, 「隣地境界線 14,800」, went past the line's end), under
//     its line or beyond one of its ends, as docs/369, where clear of every line and word;
//  3. else taken out (引き出し) on a leader from the middle of its line to the nearest clear place;
// in 2 and 3 only on its own tier's side of the site's edge (DimensionMark::keep): a distance's value stays in the site,
// an outer size's outside it. Where nothing is clear it stays over its line (the sheet check then names it, for F6).
static void placeTieredValues(std::vector<Item>& items, const View& view, const std::vector<std::pair<std::size_t, const DimensionMark*>>& values,
                       const std::vector<std::size_t>& firsts, const SheetSpec& spec, double s) {
  const auto stopsAtWords = [](Pen pen) {
    return pen == Pen::Grid || pen == Pen::Level || pen == Pen::Hidden || pen == Pen::Text || pen == Pen::FireLimit3 ||
           pen == Pen::FireLimit5 || pen == Pen::HeightLimit || pen == Pen::HeightReview;
  };
  const std::vector<gp_Pnt2d>& zone = view.dimensionZone;
  // `led`: taken out on a leader, it may go into the building (the leader says whose value it is).
  // Lane draftfix (B-2): `offSite`: a distance's value taken out past the site's edge (on a leader), still not in the
  // building, where the crowded yard had no clear place.
  const auto onItsSide = [&](const Item& value, int keep, bool led = false, bool offSite = false) {
    if (keep == 0) return true;
    const auto c = wordCorners(value, s);
    if (!(offSite && keep > 0))
      for (const gp_Pnt2d& p : c)
        if (insideOutline(p, zone) != (keep > 0)) return false;
    if (keep > 0 && !led) {
      const gp_Pnt2d middle((c[0].XY() + c[2].XY()) / 2);
      // Lane draftfix (B-2): the outlines are the rooms' (壁芯), with the walls between them not in any: a point within
      // 300 mm of one is in the building too (例題H「面 1,745」 was put between two rooms' outlines, on the roof).
      const auto near = [](const gp_Pnt2d& p, const std::vector<gp_Pnt2d>& out) {
        if (insideOutline(p, out)) return true;
        for (std::size_t i = 0, j = out.size() - 1; i < out.size(); j = i++) {
          const gp_Vec2d e(out[j], out[i]), w(out[j], p);
          const double l2 = e.SquareMagnitude();
          const double u = l2 > 1e-12 ? std::clamp(w.Dot(e) / l2, 0.0, 1.0) : 0.0;
          if (p.Distance(gp_Pnt2d(out[j].XY() + e.XY() * u)) < 300.0) return true;
        }
        return false;
      };
      for (const auto& out : view.dimensionKeepOut)
        if (out.size() >= 3 && (near(middle, out) || std::any_of(c.begin(), c.end(), [&](const gp_Pnt2d& p) { return near(p, out); })))
          return false;
    }
    return true;
  };
  for (std::size_t k = 0; k < values.size(); ++k) {
    const std::size_t index = values[k].first, first = firsts[k];
    const DimensionMark& d = *values[k].second;
    Item& value = items[index];
    // Lane draftfix (製図レビュー B-1・B-2): two passes. The first counts in the way the roof's dashed lines and the 延焼ライン
    // too (they stop short of words, but a value on them read as one with them: 例題H「面 1,745」 on the roof's ridge) and
    // the places the points' marks will take, and never takes a value into the building on a leader. Only when nothing
    // is clear so, the second pass, as before (those lines not counted, a leader into the building). In both, a value
    // stays where it is only on its own side (a distance's value not in the building).
    const gp_Pnt2d original = value.points.front();
    const double ownAngle = value.angle;
    bool done = false;
    for (int pass = 0; pass < 2 && !done; ++pass) {
      const bool strict = pass == 0;
      value.points.front() = original;
      value.angle = ownAngle;
      // The lines and words in the way: every word but its own; the lines that do not stop at words; every dimension's
      // lines (its own too: a value wider than its dimension runs through its extension lines).
      std::vector<Item> others, lines;
      for (std::size_t i = 0; i < items.size(); ++i) {
        if (i == index) continue;
        const Item& it = items[i];
        if (it.kind == Item::Kind::Text) others.push_back(it);
        else if (it.pen == Pen::Dimension) {
          // Its own dimension line and ticks stand under its value (1 mm), not in the way where it was put.
          if (i >= first && i < index && i >= first + (d.offset.Magnitude() > 1e-9 ? 2 : 0)) continue;
          lines.push_back(it);
        } else if (!stopsAtWords(it.pen) ||
                   (strict && (it.pen == Pen::Hidden || it.pen == Pen::FireLimit3 || it.pen == Pen::FireLimit5)))
          others.push_back(it);
      }
      // The first pass keeps off where the points' marks will be written (P4 +0.400 by its point: placed after the values,
      // they were put on 例題H's 「面 1,280」).
      if (strict)
        for (const View::MemberMark& mark : view.members) others.push_back(text(Pen::Text, mark.at, mark.text, 2.5, 1, 1));
      // And the points the notes are led to (the leaders are drawn after the values: 例題H's 「4,000」 sat on the dot of the
      // 公共汚水桝's leader): a small box about each, in the first pass.
      if (strict)
        for (const View::BracingMark& mark : view.bracingMarks)
          if (!mark.room) others.push_back(text(Pen::Text, mark.at, "○", 1.5, 1, 1));
      std::vector<Item> all = others;
      all.insert(all.end(), lines.begin(), lines.end());
      // Where it is only when that is on its side (a distance's value not in the building: 例題H「面 1,745」 stayed on the roof).
      if (textIsClear(value, others, s, 0.3) && textIsClear(value, lines, s, 0.0) && onItsSide(value, d.keep)) {
        done = true;
        break;
      }
      for (std::size_t i = first; i < index; ++i) all.push_back(items[i]);  // and its own line, moved off it
      const gp_Pnt2d da(d.a.XY() + d.offset.XY()), db(d.b.XY() + d.offset.XY());
      const double length = da.Distance(db);
      if (length < 1e-9) break;
      const gp_Vec2d along = gp_Vec2d(da, db) / length;
      const gp_Vec2d up(-std::sin(value.angle), std::cos(value.angle));
      const double halfText = textWidth(value.text, value.height) * s / 2;
      const gp_Pnt2d mid((da.XY() + db.XY()) / 2);
      std::vector<gp_Pnt2d> candidates;
      for (double by = 2.5 * s; by <= length / 2 - halfText - 1.5 * s; by += 2.5 * s)
        for (const double side : {1.0, -1.0}) candidates.emplace_back(original.XY() + along.XY() * (side * by));
      candidates.emplace_back(mid.XY() - up.XY() * ((1.0 + value.height + 0.6) * s));  // under the line
      for (const double lift : {0.0, value.height + 0.8})
        for (const double further : {1.5, 4.0, 6.5})
          for (const double side : {1.0, -1.0})
            candidates.emplace_back(original.XY() + along.XY() * (side * (length / 2 + halfText + further * s)) + up.XY() * (lift * s));
      bool placed = false;
      for (const gp_Pnt2d& at : candidates) {
        value.points.front() = at;
        if (onItsSide(value, d.keep) && textIsClear(value, all, s, 0.3)) {
          placed = true;
          break;
        }
      }
      if (placed) {
        done = true;
        break;
      }
      value.points.front() = original;
      // 3. Taken out: rings 2.5 mm apart about the middle of its line (8 ways each), the leader across no word. Not where
      // the person put it by hand (docs/392 draws that one's leader).
      if (spec.labelPlacements.count(labelKey(view.spec.title, "dimension", value.text, mid))) {
        done = true;
        break;
      }
      std::vector<const Item*> words;
      for (const Item& o : others)
        if (o.kind == Item::Kind::Text) words.push_back(&o);
      const double step = 2.5 * s;
      std::optional<gp_Pnt2d> leaderEnd;
      // First in the yard near by (8 rings 2.5 mm apart), then into the building too (12 rings): the leader says whose value it is. Each
      // place on the value's own slant, then level (a value taken out is written level: an upright one did not fit the
      // narrow yard by the road, 例題H's 面 1,280).
      const auto search = [&](int rings, bool intoBuilding, bool offSite = false) {
        for (int ring = 1; ring <= rings && !leaderEnd; ++ring)
          for (int a = 0; a < 32 && !leaderEnd; ++a) {
            const double t = (a / 2) * M_PI / 8;
            value.angle = a % 2 == 0 ? ownAngle : 0.0;
            if (a % 2 == 1 && std::abs(ownAngle) < 1e-9) continue;
            value.points.front() = original.Translated(gp_Vec2d(std::cos(t) * ring * step, std::sin(t) * ring * step));
            if (!onItsSide(value, d.keep, intoBuilding, offSite) || !textIsClear(value, all, s, 0.3)) continue;
            // The leader to the middle of the word's side nearest its line.
            const auto c = wordCorners(value, s);
            const std::array<gp_Pnt2d, 4> sides{gp_Pnt2d((c[0].XY() + c[1].XY()) / 2), gp_Pnt2d((c[1].XY() + c[2].XY()) / 2),
                                                gp_Pnt2d((c[2].XY() + c[3].XY()) / 2), gp_Pnt2d((c[3].XY() + c[0].XY()) / 2)};
            gp_Pnt2d near = sides[0];
            for (const gp_Pnt2d& m : sides)
              if (m.Distance(mid) < near.Distance(mid)) near = m;
            const auto parts = clearOfText(mid, near, words, s, 0.3);
            if (parts.size() != 1 || parts.front().first.Distance(mid) > 1e-6 || parts.front().second.Distance(near) > 1e-6) continue;
            leaderEnd = near;
          }
      };
      // Lane draftfix: the first pass in the yard only, never into the building.
      // The second: then further out of the building (a long leader reads better than a value on the roof: 例題H's
      // 「面 1,745」 and 「1,397」 had no place within 8 rings), and only then into the building.
      if (strict) search(8, false);
      else {
        search(8, false);
        if (!leaderEnd && d.keep > 0) search(20, false);
        if (!leaderEnd && d.keep > 0) search(20, false, true);
        if (!leaderEnd) search(12, true);
      }
      if (!leaderEnd) {
        value.points.front() = original;
        value.angle = ownAngle;
        continue;  // the second pass; after it, it stays over its line (the sheet check names it)
      }
      Item leader = line(Pen::Text, mid, *leaderEnd);
      items.push_back(std::move(leader));
      done = true;
    }
  }
}

static Result<Sheet> layoutViewOnly(const View& view, const SheetSpec& spec) {
  using R = Result<Sheet>;
  const double s = spec.scale;
  if (!(s > 0) || !std::isfinite(s)) return R::failure("The scale must be positive");
  std::vector<Item> items = view.items;
  detail::placeAirflows(items, view, spec.labelPlacements, s);  // A2-2 (docs/lanes/drawsmall.md)
  Box model;
  for (const Item& i : view.items) extentOf(i, s, model);
  for (const GridMark& g : view.grids) model.add(g.point);
  for (const LevelMark& l : view.levels) model.add((model.empty() ? 0.0 : model.x0), l.v);
  if (view.frameExtent) {  // lane nobori6: framed as the other sheets of its plan
    model.add((*view.frameExtent)[0], (*view.frameExtent)[1]);
    model.add((*view.frameExtent)[2], (*view.frameExtent)[3]);
  }
  if (model.empty()) return R::failure("Nothing to lay out");

  // Grids: lines over the model with a margin, bubbles beyond one end.
  // docs/296: bubbles of 6 mm across, drawn thin (JIS A 0150 10.2: a circle in thin line at the end of a
  // reference line); they were 10 mm, larger than the drawings submitted give them.
  const double bubble = 3.0 * s, margin = 6.0 * s;
  std::map<int, std::vector<std::pair<double, std::string>>> spans;  // family -> (coordinate, name)
  // Lane draftfix (docs/lanes/draftfix.md, 製図レビュー A-2・A-3・A-4・A-5): the grid lines and their dimensions are laid
  // out from the building, not from everything on the view (the 延焼ライン, a road's slant line, the site's lines ran the
  // grid lines over the whole paper: a plan's grid twice the house, an elevation's lines 3 m over the roof).
  //  - `building`: what is drawn of the building (its cut, seen and hidden lines and its fills; not the words, nor the
  //    reference, limit and boundary lines); `storey`: on a plan, what the plan cuts (this storey's walls and columns).
  //  - A floor plan (平面図: View::floorPlan): on each side the three tiers the drawings submitted give, from the building
  //    out: the openings (開口: the outer walls' openings facing that side, with the grid lines by them), the spans
  //    between the grid lines and the whole; each only of the grid lines this storey stands on (an upper storey set back
  //    is dimensioned as it is, not as the storey under it), then the bubbles (under and on the left). The grid lines
  //    run from the bubbles to 2 mm past the outermost tier on the other side.
  //  - An elevation or a section: the lines from the bubbles under the ground up to a little over the building's top (棟
  //    の少し上); the spans and then the whole under the drawing, by the ground, over the bubbles.
  //  - Other plans (伏図 and the like) as before.
  Box building, storey;
  for (const Item& i : view.items) {
    if (i.kind == Item::Kind::Text || i.kind == Item::Kind::Image) continue;
    if (i.pen == Pen::Cut) extentOf(i, s, storey);
    // (A floor plan's hidden lines are over the cut, the roof's eaves: the dimensions stand off the walls, not off them.)
    if (i.pen == Pen::Cut || i.pen == Pen::Visible || (i.pen == Pen::Hidden && !view.floorPlan) || i.pen == Pen::Fill)
      extentOf(i, s, building);
  }
  if (building.empty()) building = model;
  if (storey.empty()) storey = building;
  const bool anyInPlan = std::any_of(view.grids.begin(), view.grids.end(), [](const GridMark& g) { return g.inPlan; });
  const bool tiers = view.floorPlan && anyInPlan;  // a floor plan's tiers
  const bool upright = !view.grids.empty() && !anyInPlan;  // an elevation's or a section's grid lines
  // Lane plandetail: on a 平面詳細図 the first tier stands further off: the openings' marks are between the wall and it.
  const bool detailTiers = tiers && doc::planDetail(view.spec);
  const double kFirstTier = detailTiers ? doc::kPlanDetailBand : 4.0;  // paper mm
  constexpr double kTierStep = 6.0, kPastTier = 2.0;
  // A floor plan: the grid lines this storey stands on (within a wall's half of its cut), per family.
  std::array<std::vector<double>, 2> own;
  if (tiers) {
    for (int family = 0; family < 2; ++family) {
      std::vector<double> all;
      for (const GridMark& g : view.grids)
        if (g.inPlan && g.family == family) all.push_back(family == 1 ? g.point.Y() : g.point.X());
      std::sort(all.begin(), all.end());
      all.erase(std::unique(all.begin(), all.end(), [](double a, double b) { return std::abs(a - b) < 1e-6; }), all.end());
      const double lo = family == 1 ? storey.y0 : storey.x0, hi = family == 1 ? storey.y1 : storey.x1;
      for (const double c : all)
        if (c >= lo - 300.0 && c <= hi + 300.0) own[family].push_back(c);
      if (own[family].size() < 2) own[family] = all;  // the storey on one line or none: all of them
    }
  }
  // Each grid line of a floor plan runs over the walls it meets: how far along it this storey's cut reaches (its walls on
  // the line, or crossing it, within 200 mm), per family and grid line. A line that does not reach the building's far side
  // (an L-shaped house: Y8..Y11 of 例題G stop at the wing's wall X7) stops 2 mm past its last wall, not across the empty
  // corner (製図レビュー A-5); the far side's tiers are of the lines that reach it.
  std::array<std::map<double, std::pair<double, double>>, 2> along;
  if (tiers) {
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> segments;
    for (const Item& i : view.items) {
      if (i.pen != Pen::Cut || i.kind == Item::Kind::Text || i.kind == Item::Kind::Image || i.kind == Item::Kind::Arc) continue;
      const auto loop = [&](const std::vector<gp_Pnt2d>& pts, bool closed) {
        for (std::size_t k = 0; k + 1 < pts.size(); ++k) segments.push_back({pts[k], pts[k + 1]});
        if (closed && pts.size() > 2) segments.push_back({pts.back(), pts.front()});
      };
      loop(i.points, i.closed || i.kind == Item::Kind::Fill);
      for (const auto& h : i.holes) loop(h, true);
    }
    for (int family = 0; family < 2; ++family)
      for (const double c : own[family]) {
        double lo = 1e300, hi = -1e300;
        for (const auto& [a, b] : segments) {
          const double pa = family == 0 ? a.X() : a.Y(), pb = family == 0 ? b.X() : b.Y();
          if (std::max(pa, pb) < c - 200.0 || std::min(pa, pb) > c + 200.0) continue;
          const double qa = family == 0 ? a.Y() : a.X(), qb = family == 0 ? b.Y() : b.X();
          lo = std::min({lo, qa, qb});
          hi = std::max({hi, qa, qb});
        }
        if (lo <= hi) along[family][c] = {lo, hi};
      }
  }
  // A line reaches the far side when its walls go as far as the furthest line's, or nearly: what stands out from a face by
  // 1.5 m or less (a porch's posts, a bay window) is of that face; a wing set back further (例題G's X1..X7 wing, 4.5 m
  // longer than the rest) is a face of its own.
  std::array<double, 2> furthest{-1e300, -1e300};
  for (int family = 0; family < 2; ++family)
    for (const auto& [c, range] : along[family]) furthest[family] = std::max(furthest[family], range.second);
  const auto reachesFar = [&](int family, double c) {
    const auto it = along[family].find(c);
    if (it == along[family].end()) return true;
    return it->second.second >= furthest[family] - 1500.0;
  };
  // The chains of each side (0 under, 1 left, 2 over, 3 right), innermost first.
  std::array<std::vector<std::vector<double>>, 4> chains;
  std::array<bool, 4> openingTier{};  // lane plandetail: whether the innermost is the openings'
  if (tiers) {
    for (int side = 0; side < 4; ++side) {
      const int family = side % 2 == 0 ? 0 : 1;
      // Under and on the left every grid line of the storey (they run to their bubbles there); over and on the right the
      // ones that reach that side.
      std::vector<double> axes;
      for (const double c : own[family])
        if (side < 2 || reachesFar(family, c)) axes.push_back(c);
      std::vector<double> edges;
      std::vector<std::pair<double, double>> widths;  // lane plandetail: the openings' own spans on this side
      for (const View::WallOpening& o : view.outerOpenings) {
        // The way out of the wall: the opening's face may be the wall's inner one (its normal into the room). A point
        // 300 mm along it in a room's floor turns it round; with no rooms, it is turned away from the storey's middle.
        gp_Vec2d out = o.out;
        const gp_Pnt2d mid((o.a.XY() + o.b.XY()) / 2);
        const gp_Pnt2d probe = mid.Translated(out * 300.0);
        if (o.outKnown) {
          // lane persona3a (K-14): turned by the storey's own rooms already (the room areas here are every storey's)
        } else if (std::any_of(view.roomAreas.begin(), view.roomAreas.end(), [&](const auto& area) { return insidePolygon(probe, area); }))
          out.Reverse();
        else if (view.roomAreas.empty() &&
                 gp_Vec2d(mid, gp_Pnt2d((storey.x0 + storey.x1) / 2, (storey.y0 + storey.y1) / 2)).Dot(out) > 0)
          out.Reverse();
        const double facing = side == 0 ? -out.Y() : side == 1 ? -out.X() : side == 2 ? out.Y() : out.X();
        if (facing < (detailTiers ? 0.999 : 0.7)) continue;  // lane plandetail: a slanted wall is dimensioned along itself
        // Over and on the right, only within the grid lines that reach that side (a set-back wall's openings are not
        // dimensioned from a side it is not on).
        const double at = family == 0 ? mid.X() : mid.Y();
        if (side >= 2 && (axes.empty() || at < axes.front() - 1.0 || at > axes.back() + 1.0)) continue;
        edges.push_back(family == 0 ? o.a.X() : o.a.Y());
        edges.push_back(family == 0 ? o.b.X() : o.b.Y());
        widths.push_back(std::minmax(edges[edges.size() - 2], edges.back()));
      }
      if (!edges.empty()) {
        std::vector<double> chain = edges;
        for (const double c : axes) {
          // Lane plandetail: an opening's width is one size, not cut by a grid line over it.
          if (detailTiers && std::any_of(widths.begin(), widths.end(), [&](const auto& w) { return c > w.first + 1.0 && c < w.second - 1.0; })) continue;
          const bool near = std::any_of(edges.begin(), edges.end(), [&](double e) { return std::abs(e - c) < 4.0 * s; });
          if (!near || c == axes.front() || c == axes.back()) chain.push_back(c);
        }
        std::sort(chain.begin(), chain.end());
        chain.erase(std::unique(chain.begin(), chain.end(), [](double a, double b) { return std::abs(a - b) < 1.0; }), chain.end());
        if (chain.size() >= 2) chains[side].push_back(chain), openingTier[side] = true;
      }
      // Lane plandetail: the grid lines' spans and the whole once, by their bubbles (under and on the left).
      if (detailTiers && side >= 2) continue;
      if (axes.size() >= 2) chains[side].push_back(axes);
      if (axes.size() >= 3) chains[side].push_back({axes.front(), axes.back()});
    }
  }
  // Lane draw3 (製図レビュー その3 N-9, 製図の慣行「寸法の段には寸法だけ」): each side's tiers of dimensions as a band, from
  // the innermost dimension line to the outermost: no other words are put in it (a porch's 「上」 stood between the values
  // of the openings' tier, 例題H A-08 「448 上 924」: the room between two lines and two values looked clear).
  std::vector<Box> tierBands;
  if (tiers)
    for (int side = 0; side < 4; ++side) {
      if (chains[side].empty()) continue;
      double lo = 1e300, hi = -1e300;
      for (const auto& chain : chains[side])
        if (!chain.empty()) lo = std::min(lo, chain.front()), hi = std::max(hi, chain.back());
      if (lo > hi) continue;
      const double first = (kFirstTier - 0.5) * s, last = (kFirstTier + kTierStep * static_cast<double>(chains[side].size() - 1) + 0.5) * s;
      Box band;
      if (side == 0) band.add(lo, building.y0 - last), band.add(hi, building.y0 - first);
      if (side == 2) band.add(lo, building.y1 + first), band.add(hi, building.y1 + last);
      if (side == 1) band.add(building.x0 - last, lo), band.add(building.x0 - first, hi);
      if (side == 3) band.add(building.x1 + first, lo), band.add(building.x1 + last, hi);
      tierBands.push_back(band);
    }
  // How far out from the building each side's grid lines reach (paper mm times s).
  const auto reach = [&](int side) {
    if (!tiers) return margin;
    const std::size_t n = chains[side].size();
    // On the left and over the plan the values stand on the outer side of their lines (1 mm off, 2.5 mm high): the grid
    // lines end past them, not in the outermost value.
    const double values = side == 1 || side == 2 ? 3.5 : 0.0;
    return n == 0 ? margin : (kFirstTier + kTierStep * static_cast<double>(n - 1) + kPastTier + values) * s;
  };
  // An elevation's tiers under the drawing: the spans, then the whole.
  const double uprightLow = model.y0 - (kFirstTier + kTierStep + kPastTier) * s;
  // Lane gridframe (docs/lanes/gridframe.md, 例題H の抜け 4): grid lines closer than a bubble is wide (a 半間 line, 455 at
  // 1/100 = 4.55 mm, between two 910 lines) had their bubbles on one another: the circles ran through the neighbours'
  // names. Such a bubble steps out to the next row beyond the ones it would touch (a thin line from the grid line's
  // end to its rim), row by row, so any spacing is drawn apart; lines a bubble or more apart stay in the first row,
  // where they were.
  const double rowStep = 2.0 * bubble + 0.5 * s;
  // Lane draw3 (製図レビュー その3 A-5): a floor plan draws the grid lines its storey stands on (`own`: its walls on them or
  // by them), as its tiers dimension them: an upper storey's plan does not run the lines of a storey below that reaches
  // further (例題H A-09: Y10〜Y13 of the ground floor's north half ran over the 下屋's roof and across the room names'
  // leaders): a line off this storey that runs over what the plan shows of the building (a roof of a storey below seen
  // from above) is that storey's and left off. A line off everything drawn (a grid laid out before the walls) stays, as
  // before; other plans, elevations and sections as before.
  const auto drawnGrid = [&](const GridMark& g) {
    if (!tiers || !g.inPlan) return true;
    const double c = g.family == 1 ? g.point.Y() : g.point.X();
    if (std::any_of(own[g.family].begin(), own[g.family].end(), [&](double o) { return std::abs(o - c) < 1e-6; })) return true;
    const double lo = g.family == 1 ? building.y0 : building.x0, hi = g.family == 1 ? building.y1 : building.x1;
    return c < lo || c > hi;
  };
  std::vector<int> bubbleRow(view.grids.size(), 0);
  for (int side = 0; side < 2; ++side) {
    std::vector<std::pair<double, std::size_t>> order;
    for (std::size_t n = 0; n < view.grids.size(); ++n) {
      const GridMark& g = view.grids[n];
      const bool byLeft = g.inPlan && g.family == 1;
      if (byLeft != (side == 1) || !drawnGrid(g)) continue;
      order.push_back({byLeft ? g.point.Y() : g.point.X(), n});
    }
    std::sort(order.begin(), order.end());
    std::vector<double> last;  // per row: the coordinate of its last bubble
    for (const auto& [coordinate, n] : order) {
      std::size_t row = 0;
      while (row < last.size() && coordinate - last[row] < 2.0 * bubble - 1e-6 * s && coordinate - last[row] > 1e-6) ++row;
      if (row == last.size()) last.push_back(coordinate);
      else last[row] = coordinate;
      bubbleRow[n] = static_cast<int>(row);
    }
  }
  Box gridBox;  // what the grids drew (lines, bubbles, dimensions): the section cuts' ends go beyond it
  // Lane submitset (drawcheck §9-1, 例題H): the grid lines and the tiers without the bubbles, and each bubble (centre and
  // the end of its line), so a cut goes past the bubbles in its way only, not past every row of them.
  Box gridLinesBox;
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> bubbleAt;  // (centre, the line's end it hangs from)
  std::size_t gridIndex = 0;
  for (const GridMark& g : view.grids) {
    const int row = bubbleRow[gridIndex++];
    if (!drawnGrid(g)) continue;  // lane draw3 (A-5)
    const gp_Vec2d d(g.direction.X(), g.direction.Y());
    // The box the line runs over (its ends on the box's sides).
    Box over;
    if (tiers) {
      over.add(building.x0 - reach(1), building.y0 - reach(0));
      over.add(building.x1 + reach(3), building.y1 + reach(2));
    } else if (upright) {
      over.add(model.x0, uprightLow);
      over.add(model.x1, building.y1 + kFirstTier * s);
    } else {
      over.add(model.x0 - margin, model.y0 - margin);
      over.add(model.x1 + margin, model.y1 + margin);
    }
    double t0 = 1e300, t1 = -1e300;
    for (const gp_Pnt2d& c : {gp_Pnt2d(over.x0, over.y0), gp_Pnt2d(over.x1, over.y0), gp_Pnt2d(over.x0, over.y1), gp_Pnt2d(over.x1, over.y1)}) {
      const double t = gp_Vec2d(g.point, c).Dot(d);
      t0 = std::min(t0, t);
      t1 = std::max(t1, t);
    }
    // Lines at right angles to the box's sides: its ends on them (the corners' projections are the same two values).
    gp_Pnt2d e0(g.point.XY() + d.XY() * t0), e1(g.point.XY() + d.XY() * t1);
    // The bubble at the bottom (X axes, and every axis in sections) or the left (Y axes).
    const bool byLeft = g.inPlan && g.family == 1;
    const bool swap = byLeft ? e1.X() < e0.X() : e1.Y() < e0.Y();
    if (swap) std::swap(e0, e1);
    if (tiers && g.inPlan) {  // lane draftfix (A-5): stopping by its last wall when it does not reach the far side
      const double c = byLeft ? g.point.Y() : g.point.X();
      const auto it = along[g.family].find(c);
      if (it != along[g.family].end() && !reachesFar(g.family, c)) {
        const double end = it->second.second + kPastTier * s;
        e1 = byLeft ? gp_Pnt2d(end, e1.Y()) : gp_Pnt2d(e1.X(), end);
      }
    }
    const std::size_t lineFirst = items.size();
    items.push_back(line(Pen::Grid, e0, e1));
    extentOf(items.back(), s, gridLinesBox);  // lane submitset
    if (g.name.empty() && detailTiers) {  // lane plandetail: a wall's centre line (no grid in the model): no bubble
      extentOf(items.back(), s, gridBox);
      continue;
    }
    const gp_Vec2d away(e1, e0);
    const gp_Pnt2d c(e0.XY() + away.Normalized().XY() * (bubble + row * rowStep));
    if (row > 0) items.push_back(line(Pen::Grid, e0, gp_Pnt2d(e0.XY() + away.Normalized().XY() * (row * rowStep))));
    const std::size_t bubbleFirst = items.size();
    items.push_back(circle(Pen::GridLabel, c, bubble));
    bubbleAt.push_back({c, e0});  // lane submitset
    // Lane gridframe: a name wider than the bubble (X3.5, Y10.5: 4 letters or more) is written smaller, to fit in it
    // (it stood out of the circle, on the spans' values beside it); never under the smallest height a sheet may carry.
    const double nameWide = textWidth(g.name, 1.0);
    const double nameHeight = nameWide > 1e-9 ? std::clamp((2.0 * bubble / s - 0.6) / nameWide, kSmallestTextMm, 2.5) : 2.5;
    items.push_back(text(Pen::GridLabel, c, g.name, nameHeight, 1, 1));
    // docs/392 (U5): the bubble (its circle and name) moved by hand; a thin line from the grid line's end to its rim.
    if (const auto moved = movableGroup(items, bubbleFirst, items.size(), items.size() - 1,
                                        labelKey(view.spec.title, "grid", g.name, c), c, spec.labelPlacements, s)) {
      const gp_Pnt2d centre = c.Translated(*moved);
      if (centre.Distance(e0) > bubble + 1e-9) {
        const gp_Vec2d toEnd(centre, e0);
        items.push_back(line(Pen::Grid, e0, centre.Translated(toEnd.Normalized() * bubble)));
      }
    }
    for (std::size_t i = lineFirst; i < items.size(); ++i) extentOf(items[i], s, gridBox);
    const double coord = byLeft ? g.point.Y() : g.point.X();
    spans[byLeft ? 1 : 0].push_back({coord, g.name});
  }
  // Lane draftfix2 (A-7): the values too narrow for their span, placed once every span's value is (below).
  struct Narrow {
    std::size_t item;
    int family;
    double a, b, before, after, fit;
  };
  std::vector<Narrow> narrow;
  // Lane drawcheck §11: the other spans' values, each with its span, to be slid along its line out of a narrow one's way.
  struct Wide {
    int family;
    double a, b;
  };
  std::map<std::size_t, Wide> wideValues;
  const auto put = [&](int family, double a, double b, double at, double before = 0.0, double after = 0.0) {
    // Lane gridframe: a span shorter than its value is wide (455 at 1/100) has the value written smaller, to stay
    // between its own ticks and off the bubbles beside it; a span as long as its value or longer is as before.
    // Lane draftfix2 (製図レビュー A-7, 製図の慣行): never under the readable height (2.5 mm): a span too narrow for its value
    // at that height (an opening's end 65 mm from a grid line) has the value written beside the span, past the end that
    // has the longer span next to it (`before` / `after`: the spans' lengths on either side, 0 none), else past the other
    // end, as drafters write a narrow dimension's value outside its ticks; where neither is clear of the other values (two
    // narrow spans side by side), smaller between its ticks as before (placed below, once every value is there).
    const std::string value = mmGrouped(b - a);
    const double wide = textWidth(value, 1.0);
    const double fit = wide > 1e-9 ? ((b - a) / s - 0.6) / wide : 2.5;
    const double height = std::clamp(fit, std::min(doc::kReadableTextHeight, 2.5), 2.5);
    const std::size_t first = items.size();
    if (family == 0) dimension(items, gp_Pnt2d(a, at), gp_Pnt2d(b, at), gp_Vec2d(0, 0), value, s, height);
    else dimension(items, gp_Pnt2d(at, a), gp_Pnt2d(at, b), gp_Vec2d(0, 0), value, s, height);
    if (fit < height - 1e-9 && items.size() > first && items.back().kind == Item::Kind::Text && !items.back().points.empty())
      narrow.push_back({items.size() - 1, family, a, b, before, after, std::max(fit, kSmallestTextMm)});
    else if (items.size() > first && items.back().kind == Item::Kind::Text && !items.back().points.empty())
      wideValues[items.size() - 1] = {family, a, b};
    for (std::size_t i = first; i < items.size(); ++i) extentOf(items[i], s, gridBox), extentOf(items[i], s, gridLinesBox);
  };
  // Lane plandetail: a span of the openings' tier from one grid line to the next is the grid lines' own: not written twice.
  const auto writtenByAxes = [&](int side, std::size_t tier, double a, double b) {
    if (!detailTiers || side >= 2 || tier != 0 || !openingTier[side]) return false;  // lane sitefix2 (B-15): over and on the right there is no tier of the grid lines' own
    const std::vector<double>& axes = own[side % 2 == 0 ? 0 : 1];
    for (std::size_t i = 0; i + 1 < axes.size(); ++i)
      if (std::abs(axes[i] - a) < 1.0 && std::abs(axes[i + 1] - b) < 1.0) return true;
    return axes.size() >= 3 && std::abs(axes.front() - a) < 1.0 && std::abs(axes.back() - b) < 1.0;
  };
  if (tiers) {
    for (int side = 0; side < 4; ++side) {
      const int family = side % 2 == 0 ? 0 : 1;
      for (std::size_t k = 0; k < chains[side].size(); ++k) {
        const double out = (kFirstTier + kTierStep * static_cast<double>(k)) * s;
        const double at = side == 0 ? building.y0 - out : side == 1 ? building.x0 - out : side == 2 ? building.y1 + out : building.x1 + out;
        const std::vector<double>& chain = chains[side][k];
        for (std::size_t i = 0; i + 1 < chain.size(); ++i)
          if (chain[i + 1] - chain[i] > 1e-6 && !writtenByAxes(side, k, chain[i], chain[i + 1]))
            put(family, chain[i], chain[i + 1], at, i > 0 ? chain[i] - chain[i - 1] : 0.0, i + 2 < chain.size() ? chain[i + 2] - chain[i + 1] : 0.0);
      }
    }
  } else {
    for (auto& [family, axes] : spans) {
      std::sort(axes.begin(), axes.end());
      // The spans between the drawing and the bubbles; the whole length on the other side, as the submitted
      // plans give both (docs/296). Neither lengthens the grid lines (the paper size stays).
      // docs/349: under the drawing the values stand over their line, towards the drawing: the line goes 4 mm out
      // (1 mm gap + 2.5 mm value + 0.5 mm), so the values stay clear of what is outermost (an opening's mark, a
      // balcony); half way to the bubbles (3 mm) put "910" on the AD2 and the balcony's edge. On the left the values
      // stand on the line's outer side, so half way stays.
      // Lane draftfix (A-2): an elevation's or a section's whole under its spans (by the ground), not over the roof.
      const double near = family == 0 ? model.y0 - kFirstTier * s : model.x0 - margin / 2;
      const double far = upright ? model.y0 - (kFirstTier + kTierStep) * s : family == 0 ? model.y1 + 3.5 * s : model.x1 + 3.5 * s;
      for (std::size_t k = 0; k + 1 < axes.size(); ++k) {
        const double a = axes[k].first, b = axes[k + 1].first;
        if (b - a < 1e-6) continue;
        put(family, a, b, near, k > 0 ? a - axes[k - 1].first : 0.0, k + 2 < axes.size() ? axes[k + 2].first - b : 0.0);
      }
      if (axes.size() >= 3 && axes.back().first - axes.front().first > 1e-6) put(family, axes.front().first, axes.back().first, far);
    }
  }
  // Lane draftfix2 (A-7): the narrow spans' values, beside their span where clear of every other word.
  // Lane drawcheck (§11, small_text): two narrow spans side by side (455・455 between the grid lines, an opening's end 170
  // by a 448) had no clear place beside, and were written smaller. Still at the readable height: beside its span; then on
  // the other side of its dimension line (as drafters stagger the values of narrow spans), under its middle, then beside
  // its span there. Each place clear of every word (the sheet check's gap, the words read on their slant: an upright
  // value's box was read level, and one was put on its neighbour and a grid bubble, 例題I の耐力壁配置図) and not across
  // any line that does not stop at words (the ticks of its own span and the next one, at the ends they share, come within
  // 0.85 mm of the line: lines are measured as the sheet check measures them, with no gap).
  const auto brokenAtWords = [](Pen pen) {
    return pen == Pen::Grid || pen == Pen::Level || pen == Pen::Hidden || pen == Pen::Text || pen == Pen::FireLimit3 ||
           pen == Pen::FireLimit5 || pen == Pen::HeightLimit || pen == Pen::HeightReview;
  };
  std::vector<Item> lines;
  for (const Item& it : items)
    if (it.kind != Item::Kind::Text && !brokenAtWords(it.pen)) lines.push_back(it);
  std::set<std::size_t> pending;  // the narrow values not placed yet: they move or shrink after, so are not in the way
  for (const Narrow& n : narrow) pending.insert(n.item);
  std::vector<std::vector<gp_Pnt2d>> spotsOf(narrow.size());  // each one's places, for the last pass below
  std::vector<gp_Pnt2d> middles(narrow.size());
  std::vector<bool> moved(narrow.size(), false);
  std::set<std::size_t> led;  // taken out on a leader (§13)
  std::map<std::size_t, Wide> besideValues;  // lane basestd1: the narrow values placed, each to be pushed up to 1.5 mm past its span
  for (std::size_t ni = 0; ni < narrow.size(); ++ni) {
    const Narrow& n = narrow[ni];
    pending.erase(n.item);
    Item& v = items[n.item];
    const gp_Pnt2d middle = v.points.front();
    const double half = textWidth(v.text, v.height) * s / 2 + 1.0 * s;
    std::vector<std::size_t> words;
    for (std::size_t k = 0; k < items.size(); ++k)
      if (k != n.item && !pending.count(k) && items[k].kind == Item::Kind::Text && !items[k].text.empty()) words.push_back(k);
    // Clear of the lines, and of every word but another span's value that can slide along its own line (within its own
    // ticks) to a place clear of this one and of everything else (例題I の B-B 断面図: four 455 side by side, the overall
    // 8,645 under them in the middle of its 86 mm line); those slid when the place is taken.
    const auto clearAt = [&](const gp_Pnt2d& p, bool push = false) {
      Item moved = v;
      moved.points.front() = p;
      if (!textIsClear(moved, lines, s, 0.0)) return false;
      std::vector<std::pair<std::size_t, gp_Pnt2d>> slides;
      for (const std::size_t k : words) {
        if (textIsClear(moved, {items[k]}, s, kLabelGap)) continue;
        auto w = wideValues.find(k);
        if (w == wideValues.end() && (!push || (w = besideValues.find(k)) == besideValues.end())) return false;
        Item other = items[k];
        const gp_Pnt2d from = other.points.front();
        const double halfOther = textWidth(other.text, other.height) * s / 2 + 0.3 * s;
        const double lo = w->second.a + halfOther, hi = w->second.b - halfOther;
        const double at = w->second.family == 0 ? from.X() : from.Y();
        std::optional<gp_Pnt2d> to;
        for (int step = 1; step <= 400 && !to; ++step)
          for (const double sign : {1.0, -1.0}) {
            const double t = at + sign * step * 0.5 * s;
            if (t < lo || t > hi) continue;
            other.points.front() = w->second.family == 0 ? gp_Pnt2d(t, from.Y()) : gp_Pnt2d(from.X(), t);
            if (!textIsClear(other, {moved}, s, kLabelGap) || !textIsClear(other, lines, s, 0.0)) continue;
            bool clear = true;
            for (const std::size_t j : words)
              if (j != k && !textIsClear(other, {items[j]}, s, kLabelGap)) {
                clear = false;
                break;
              }
            if (clear) {
              to = other.points.front();
              break;
            }
          }
        if (!to) return false;
        slides.push_back({k, *to});
      }
      for (const auto& [k, to] : slides) items[k].points.front() = to;
      return true;
    };
    const gp_Vec2d up(-std::sin(v.angle), std::cos(v.angle));
    const gp_Vec2d down = up * (-(2.0 * 1.0 + v.height) * s);  // its baseline 1 mm over the line → 1 mm under it
    // Beside its span; over its middle as it is (wider than its span, but its ticks stop 0.85 mm from the line and the
    // grid lines at words: only its neighbours' values were in the way, and they go under: the values of a run of narrow
    // spans alternate over and under the line); under its middle; beside its span under the line.
    std::vector<gp_Pnt2d> spots;
    for (const bool under : {false, true}) {
      const gp_Vec2d shift = under ? down : gp_Vec2d(0, 0);
      if (under) spots.emplace_back(middle.XY() + shift.XY());
      for (const bool afterEnd : {n.after >= n.before, n.after < n.before}) {
        const double along = afterEnd ? n.b + half : n.a - half;
        spots.push_back(n.family == 0 ? gp_Pnt2d(along, middle.Y() + shift.Y()) : gp_Pnt2d(middle.X() + shift.X(), along));
      }
      if (!under) spots.push_back(middle);
    }
    // Lane basestd1 (例題H の換気・空調図: 455・455 between X3 and X4, words under the line and the bubbles by it): last, over its line and past
    // an end by 1.5 mm at most: the second of two narrow spans side by side makes room for the first's.
    for (double along = 0.25; along <= 1.5 + 1e-9; along += 0.25)
      for (const double sign : {n.after >= n.before ? 1.0 : -1.0, n.after >= n.before ? -1.0 : 1.0})
        spots.push_back(n.family == 0 ? gp_Pnt2d(middle.X() + sign * along * s, middle.Y()) : gp_Pnt2d(middle.X(), middle.Y() + sign * along * s));
    bool placed = false;
    for (const gp_Pnt2d& p : spots)
      if (clearAt(p)) {
        v.points.front() = p;
        placed = true;
        break;
      }
    // Lane basestd1 (例題H の換気・空調図, a mark's words by the line): over its middle, the narrow value beside it pushed along the line.
    if (!placed && clearAt(middle, true)) v.points.front() = middle, placed = true;
    if (placed && std::abs((v.points.front().XY() - middle.XY()) * up.XY()) < 1e-6) besideValues[n.item] = {n.family, n.a - 1.5 * s, n.b + 1.5 * s};
    // Lane drawcheck §13 (例題H の耐力壁配置図・金物算定平面図・断熱範囲図: 455・455 on the side the values face the grid
    // bubbles; one went under the line, the other's places all touched the bubble at its span's end): taken out (引き出し)
    // on a leader from the middle of its dimension line to the nearest clear place, as drafters lead out a value with no
    // room (and as the other dimensions' values, placeTieredValues step 3): rings 2.5 mm apart, 16 ways, on its own slant
    // then level; clear of every word (the narrow values not placed yet counted where they would be written smaller) and
    // of every line that does not stop at words; the leader across no word. Only where that fails, smaller as before.
    std::optional<gp_Pnt2d> leaderFrom, leaderTo;
    if (!placed) {
      std::vector<Item> obstacles;
      for (std::size_t k : words) obstacles.push_back(items[k]);
      for (std::size_t mj = ni + 1; mj < narrow.size(); ++mj) {
        Item later = items[narrow[mj].item];
        later.height = narrow[mj].fit;
        obstacles.push_back(later);
      }
      std::vector<const Item*> wordPointers;
      for (const Item& o : obstacles) wordPointers.push_back(&o);
      const gp_Pnt2d from(middle.XY() - up.XY() * (1.0 * s));  // the middle of its dimension line
      const double ownAngle = v.angle;
      Item tried = v;
      for (int ring = 1; ring <= 6 && !leaderTo; ++ring)
        for (int a = 0; a < 32 && !leaderTo; ++a) {
          tried.angle = a % 2 == 0 ? ownAngle : 0.0;
          if (a % 2 == 1 && std::abs(ownAngle) < 1e-9) continue;
          const double t = (a / 2) * M_PI / 8;
          tried.points.front() = middle.Translated(gp_Vec2d(std::cos(t) * ring * 2.5 * s, std::sin(t) * ring * 2.5 * s));
          if (!textIsClear(tried, obstacles, s, kLabelGap) || !textIsClear(tried, lines, s, 0.0)) continue;
          const auto c = wordCorners(tried, s);
          const std::array<gp_Pnt2d, 4> sides{gp_Pnt2d((c[0].XY() + c[1].XY()) / 2), gp_Pnt2d((c[1].XY() + c[2].XY()) / 2),
                                              gp_Pnt2d((c[2].XY() + c[3].XY()) / 2), gp_Pnt2d((c[3].XY() + c[0].XY()) / 2)};
          gp_Pnt2d near = sides[0];
          for (const gp_Pnt2d& q : sides)
            if (q.Distance(from) < near.Distance(from)) near = q;
          const auto parts = clearOfText(from, near, wordPointers, s, 0.3);
          if (parts.size() != 1 || parts.front().first.Distance(from) > 1e-6 || parts.front().second.Distance(near) > 1e-6) continue;
          leaderFrom = from;
          leaderTo = near;
          v.points.front() = tried.points.front();
          v.angle = tried.angle;
          placed = true;
        }
    }
    spotsOf[ni] = spots;
    middles[ni] = middle;
    moved[ni] = placed;
    if (!placed) v.height = n.fit;  // between its ticks, smaller (as before)
    if (leaderTo) {
      led.insert(ni);  // fixed: the last pass does not move it (no shrunk value can come on it, counted above)
      // A leader under 1 mm says nothing (the value moved a little along its own line, still over its span): none then.
      if (leaderFrom->Distance(*leaderTo) >= 1.0 * s) items.push_back(line(Pen::Text, *leaderFrom, *leaderTo));  // (v not used after)
    }
  }
  // The last pass: a value written smaller where it is (no place found) may lie under one placed before it, which did
  // not count it (it was not placed yet: 例題H の 1FL 平面図 1:150, 「1,100」 over its middle on 「1,127」「740」). That one
  // takes the first of its places clear of every word now; else it too is written smaller over its own middle, which may
  // lie under another one placed before (例題G の 2FL 平面図: 435 back in its middle under the 305 put beside its span), so
  // again until nothing changes.
  bool changed = true;
  for (int round = 0; changed && round < 8; ++round) {
  changed = false;
  for (std::size_t ni = 0; ni < narrow.size(); ++ni) {
    if (moved[ni]) continue;
    const Item& small = items[narrow[ni].item];
    for (std::size_t mi = 0; mi < narrow.size(); ++mi) {
      if (!moved[mi] || led.count(mi) || textIsClear(small, {items[narrow[mi].item]}, s, 0.3)) continue;
      Item& v = items[narrow[mi].item];
      std::vector<Item> words;
      for (std::size_t k = 0; k < items.size(); ++k)
        if (k != narrow[mi].item && items[k].kind == Item::Kind::Text && !items[k].text.empty()) words.push_back(items[k]);
      bool placed = false;
      for (const gp_Pnt2d& p : spotsOf[mi]) {
        Item tried = v;
        tried.points.front() = p;
        if (textIsClear(tried, words, s, kLabelGap) && textIsClear(tried, lines, s, 0.0)) {
          v.points.front() = p;
          placed = true;
          break;
        }
      }
      if (!placed) {
        v.points.front() = middles[mi];
        v.height = narrow[mi].fit;
        moved[mi] = false;
      }
      changed = true;
    }
  }
  }
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> roomBlanks;  // docs/356
  std::vector<View::BracingMark> marks = view.bracingMarks;  // docs/357: and the room names written outside
  placeRoomTags(items, view.roomTags, s, roomBlanks, marks, view.spec.title, spec.labelPlacements, spec.labelEdits);
  // Section cuts (docs/132): a line across the drawing, at each end an arrow the way the section
  // looks, the label and (under it) the sheet it is on.
  for (const View::CutLine& c : view.cuts) {
    const gp_Vec2d d(c.along.X(), c.along.Y()), look(c.look.X(), c.look.Y());
    // Lane draftfix: over the model and what the grids drew (their tiers and bubbles may reach past the model now).
    Box reachBox = model;
    // Lane submitset (drawcheck §9-1): over the grid lines and tiers, and past the bubbles the cut (with its label, 4 mm
    // either side) would run into: a cut between two bubbles stops past the tiers and the bubble row it passes through
    // is not counted (例題H's B-B went on past the second row of X3.5 and X7.5, off the cut, and the plan lost its 1:100).
    if (!gridLinesBox.empty()) reachBox.add(gridLinesBox.x0, gridLinesBox.y0), reachBox.add(gridLinesBox.x1, gridLinesBox.y1);
    {
      const gp_Vec2d across(-d.Y(), d.X());
      for (const auto& [centre, from] : bubbleAt) {
        const double off = std::abs(gp_Vec2d(c.point, centre).Dot(across));
        if (off > bubble + 4.0 * s) continue;  // not in the cut's (and its label's) way
        reachBox.add(centre.X() - bubble, centre.Y() - bubble), reachBox.add(centre.X() + bubble, centre.Y() + bubble);
        reachBox.add(from.X(), from.Y());
      }
    }
    if (gridBox.empty() || gridLinesBox.empty()) {
      reachBox = model;
      if (!gridBox.empty()) reachBox.add(gridBox.x0, gridBox.y0), reachBox.add(gridBox.x1, gridBox.y1);
    }
    double t0 = 1e300, t1 = -1e300;
    for (const gp_Pnt2d& corner : {gp_Pnt2d(reachBox.x0, reachBox.y0), gp_Pnt2d(reachBox.x1, reachBox.y0), gp_Pnt2d(reachBox.x0, reachBox.y1),
                                   gp_Pnt2d(reachBox.x1, reachBox.y1)}) {
      const double t = gp_Vec2d(c.point, corner).Dot(d);
      t0 = std::min(t0, t);
      t1 = std::max(t1, t);
    }
    // docs/255: with grids, the cut's ends go beyond the grid bubbles (a cut on a grid line put its
    // "A" / "B" on the bubble of Y1 / X1: the hands-on run's sheet check).
    // Lane gridframe: and beyond the bubbles' further rows, where there are any.
    // Lane draftfix: 3 mm past the bubbles and tiers (they are in reachBox), as before past the outermost row.
    const double cutMargin = (view.grids.empty() ? margin : 3.0 * s) + (c.ends == 3 ? 16.0 * s : 0.0);
    const gp_Pnt2d e0(c.point.XY() + d.XY() * (t0 - cutMargin)), e1(c.point.XY() + d.XY() * (t1 + cutMargin));
    // docs/250: the label below an end is written up from its baseline 4 mm beyond the end, so it
    // reaches 1 mm back over the end: there the line stops 1.5 mm short (the sheet check found the
    // line through the lower "B"). The labels stay where they were (the paper does not grow).
    const double shortBy = 1.5 * s * std::abs(d.Y());
    const gp_Pnt2d l0(d.Y() > 0 ? gp_Pnt2d(e0.XY() + d.XY() * shortBy) : e0);
    const gp_Pnt2d l1(d.Y() < 0 ? gp_Pnt2d(e1.XY() - d.XY() * shortBy) : e1);
    if (c.ends == 0) {
      // docs/250: the line stops short of the words it would run through (room tags on the cut).
      std::vector<const Item*> words;
      for (const Item& i : items)
        if (i.kind == Item::Kind::Text) words.push_back(&i);
      const auto pieces = clearOfText(l0, l1, words, s, 0.8);
      for (const auto& [p, q] : pieces) items.push_back(line(Pen::Grid, p, q));
    }
    for (const gp_Pnt2d& e : {e0, e1}) {
      if (c.ends >= 2 && e.IsEqual(e0, 1e-9)) continue;  // lane refcompare4
      // A thick stub at the end, then the arrow.
      const gp_Pnt2d stub = e.IsEqual(e0, 1e-9) ? l0 : l1;
      const gp_Pnt2d tip(stub.XY() + look.XY() * (6.0 * s));
      items.push_back(line(Pen::Cut, stub, tip));
      Item arrow;
      arrow.kind = Item::Kind::Fill;
      arrow.pen = Pen::Text;
      const gp_Vec2d side(look.Y(), -look.X());
      arrow.points = {gp_Pnt2d(tip.XY() + look.XY() * (2.5 * s)), gp_Pnt2d(tip.XY() + side.XY() * (1.5 * s)),
                      gp_Pnt2d(tip.XY() - side.XY() * (1.5 * s))};
      items.push_back(arrow);
      const bool first = e.IsEqual(e0, 1e-9);
      const gp_Pnt2d at(e.XY() + d.XY() * ((first ? -4.0 : c.ends >= 2 && std::abs(d.X()) > 0.5 ? 6.5 : 4.0) * s));
      items.push_back(text(Pen::Text, at, c.label, c.ends >= 2 ? 2.5 : 5.0, 1, 0));
      if (!c.sheet.empty()) items.push_back(text(Pen::Text, gp_Pnt2d(at.X(), at.Y() - 1.0 * s), c.sheet, 2.5, 1, 2));
    }
  }
  // Levels: a line across with its name above and its height after the name (lane hdraw); levels
  // at one height share the line ("GL・1FL").
  std::vector<LevelMark> levels;
  for (const LevelMark& l : view.levels) {
    auto same = std::find_if(levels.begin(), levels.end(), [&](const LevelMark& m) { return std::abs(m.v - l.v) < 0.5; });
    if (same == levels.end()) {
      levels.push_back(l);
      continue;
    }
    // Lane sectab (例題H の 2 回目の比べ 見10): a name already on that line is not written twice (the frame's level and
    // the detail's own, both 基礎天端, read 「基礎天端・基礎天端」).
    bool named = false;
    for (std::size_t at = 0; at <= same->name.size();) {
      const std::size_t end = std::min(same->name.find("・", at), same->name.size());
      named |= same->name.compare(at, end - at, l.name) == 0;
      at = end + std::string("・").size();
    }
    if (!named) same->name += "・" + l.name;
  }
  // docs/378: levels closer than their labels' height (GL・基礎天端・土台天端・1FL) keep one column for their names,
  // stacked upwards with a leader each from its triangle; the triangles of levels closer than a triangle step left.
  // (docs/295 stepped each name left past the one before: a section or an elevation became twice as wide as the
  // building and did not fit A3 at 1:100.)
  std::sort(levels.begin(), levels.end(), [](const LevelMark& a, const LevelMark& b) { return a.v < b.v; });
  // docs/355: left of the dimensions too (the height dimensions on the left, when the road is on the right).
  double leftmost = model.x0;
  for (const DimensionMark& d : view.dimensions)
    for (const gp_Pnt2d& p : {d.a, d.b}) leftmost = std::min(leftmost, p.X() + std::min(0.0, d.offset.X()) - 4.0 * s);
  const auto heightText = [](const LevelMark& l) {
    return std::abs(l.elevation) < 0.5 ? std::string("±0") : (l.elevation > 0 ? "+" : "") + mm(l.elevation);
  };
  // docs/300: a level is marked with a triangle on its line (▽, the ground ▼) and its name beside it, as Japanese
  // elevations and sections write heights (▽2FL).
  // Lane hdraw (docs/406 その 12 の 2, the owner's picture): each level's words led by a bent line of one knee: from its
  // triangle up and to the left at one angle (60°) to the knee, a straight line 4 mm out, the words after it at its middle
  // height, the name and its height on one line (1FL +630). The shoulders are stacked from the lowest level up, one line apart (never under the level they name),
  // and the triangles of levels closer than a triangle step to the right: then each leader starts right of and not
  // lower than the one under it, at the same angle, and no leader runs through another's shoulder or words.
  const double mark = 2.5 * s;  // the triangle's width on paper
  const double nameH = view.levelTextHeight, valueH = view.levelValueHeight;
  const double slope = std::tan(view.leaderAngle * M_PI / 180.0);  // the project's angle (DrawingStyle.h)
  const double row = (std::max(nameH, valueH) + 1.6) * s, rise = 2.0 * s;
  // Lane drawfix (handson-pre 17, 例題H の立面・断面): a triangle under the shoulder of the level below it steps right
  // of that one's triangle, not only one closer than a triangle: GL's stepped right, 基礎天端 (4.5 mm over it) came back
  // to the first column, under GL's leader rising to its shoulder, and the leader ran through its triangle. The steps
  // worked out first and the column moved left by the most of them, the triangles staying left of the dimensions and the
  // drawing (before, the steps went right into the dimensions).
  const double stepW = mark + 0.6 * s;
  // Lane look2 (docs/lanes/look2.md): an elevation writes its heights in one column right of the drawing and its
  // dimensions, as drafted elevations do: GL・1FL・2FL・軒高・最高高さ each a ▽ (the ground ▼) and its name and height on
  // one line after it; the ±0 said once at the column's head. A level's line runs across the drawing to its triangle
  // (軒高・最高高さ: a short line only); words that would come too close to the ones under them go up, on a leader.
  // Lane plainelev1: GL and the 平均地盤面 a few centimetres apart: their two ▼ stood over each other. The upper of two ground
  // levels that close is written on the drawing's other side.
  std::optional<LevelMark> apart;
  for (std::size_t i = 1; i < levels.size() && !apart && groundsApart.allowed; ++i) {
    const auto ground = [](const LevelMark& l) { return doc::isGroundLevelName(l.name) || l.name.find("地盤面") != std::string::npos; };
    if (levels[i].v - levels[i - 1].v >= 1.2 * mark || !ground(levels[i]) || !ground(levels[i - 1])) continue;
    apart = levels[i];
    levels.erase(levels.begin() + static_cast<std::ptrdiff_t>(i));
  }
  if (apart) {
    groundsApart.used = true;
    const bool left = view.spec.kind == ViewKind::Elevation;  // the others' column is on the right there
    double edge = left ? leftmost : model.x1;
    if (!left)
      for (const DimensionMark& d : view.dimensions)
        for (const gp_Pnt2d& p : {d.a, d.b}) edge = std::max(edge, p.X() + std::max(0.0, d.offset.X()) + 4.0 * s);
    const double at = left ? edge - 3.0 * s - mark : edge + 3.0 * s, tipY = apart->v, wordY = tipY + 0.45 * mark;
    items.push_back(line(Pen::Level, gp_Pnt2d(left ? at : model.x0 - margin, tipY), gp_Pnt2d(left ? model.x1 + margin : at + mark, tipY)));
    Item triangle;
    triangle.pen = Pen::Level;
    triangle.kind = Item::Kind::Fill;
    triangle.closed = true;
    triangle.points = {gp_Pnt2d(at, tipY + 0.9 * mark), gp_Pnt2d(at + mark, tipY + 0.9 * mark), gp_Pnt2d(at + mark / 2, tipY)};
    items.push_back(std::move(triangle));
    const std::string h = heightText(*apart);
    const double wide = (textWidth(apart->name, nameH) + 1.0 + textWidth(h, valueH)) * s;
    const gp_Pnt2d nameAt(left ? at - 1.5 * s - wide : at + mark + 1.5 * s, wordY);
    const std::size_t wordsFirst = items.size();
    items.push_back(text(Pen::Level, nameAt, apart->name, nameH, 0, 1));
    items.push_back(text(Pen::Level, gp_Pnt2d(nameAt.X() + textWidth(apart->name, nameH) * s + 1.0 * s, wordY), h, valueH, 0, 1));
    (void)movableGroup(items, wordsFirst, items.size(), wordsFirst, labelKey(view.spec.title, "level", apart->name, nameAt), nameAt, spec.labelPlacements, s);
  }
  if (view.spec.kind == ViewKind::Elevation && !levels.empty()) {
    double rightmost = model.x1;
    for (const DimensionMark& d : view.dimensions)
      for (const gp_Pnt2d& p : {d.a, d.b}) rightmost = std::max(rightmost, p.X() + std::max(0.0, d.offset.X()) + 4.0 * s);
    const double colX = rightmost + 3.0 * s;  // the triangles' left
    std::vector<int> stepRight(levels.size(), 0);
    for (std::size_t i = 1; i < levels.size(); ++i)
      if (levels[i].v - levels[i - 1].v < 1.2 * mark) stepRight[i] = stepRight[i - 1] + 1;
    const int most = *std::max_element(stepRight.begin(), stepRight.end());
    // The words' heights first (each a line over the one under it at least), then the column's x: right of every
    // raised one's leader, a slant at the project's angle (docs/406 その 12 の 2) from its triangle up to the words'
    // height and a straight run after it.
    std::vector<double> wordYs(levels.size());
    {
      double below = -1e300;
      for (std::size_t li = 0; li < levels.size(); ++li) below = wordYs[li] = std::max(levels[li].v + 0.45 * mark, below + row);
    }
    double wordsX = colX + (most + 1) * stepW + 1.5 * s;  // every name starts here: one column
    for (std::size_t li = 0; li < levels.size(); ++li) {
      const double up = wordYs[li] - (levels[li].v + 0.9 * mark);
      if (up > 0) wordsX = std::max(wordsX, colX + stepRight[li] * stepW + mark + up / slope + 2.5 * s);
    }
    double previousY = -1e300;
    for (std::size_t li = 0; li < levels.size(); ++li) {
      const LevelMark& l = levels[li];
      const double at = colX + stepRight[li] * stepW;
      const double tipY = l.v;
      items.push_back(line(Pen::Level, gp_Pnt2d(l.height ? at - 3.0 * s : model.x0 - margin, tipY), gp_Pnt2d(at + mark, tipY)));
      Item triangle;
      triangle.pen = Pen::Level;
      triangle.points = {gp_Pnt2d(at, tipY + 0.9 * mark), gp_Pnt2d(at + mark, tipY + 0.9 * mark), gp_Pnt2d(at + mark / 2, tipY)};
      const bool ground = doc::isGroundLevelName(l.name) || l.name.find("地盤面") != std::string::npos;
      triangle.kind = ground ? Item::Kind::Fill : Item::Kind::Polyline;
      triangle.closed = true;
      items.push_back(std::move(triangle));
      // The words' middle a little over the triangle's middle; up where the ones under them are within a line.
      const double wordY = wordYs[li];
      const gp_Pnt2d nameAt(wordsX, wordY);
      const std::string levelKey = labelKey(view.spec.title, "level", l.name, nameAt);
      const bool byHand = spec.labelPlacements.count(levelKey) > 0;
      if (!byHand && wordY > tipY + 0.9 * mark + 0.1 * s) {
        const gp_Pnt2d from(at + mark, tipY + 0.9 * mark);
        const gp_Pnt2d knee(from.X() + (wordY - from.Y()) / slope, wordY);
        items.push_back(line(Pen::Text, from, knee));
        items.push_back(line(Pen::Text, knee, gp_Pnt2d(wordsX - 1.0 * s, wordY)));
      }
      const std::size_t wordsFirst = items.size();
      items.push_back(text(Pen::Level, nameAt, l.name, nameH, 0, 1));
      items.push_back(text(Pen::Level, gp_Pnt2d(wordsX + textWidth(l.name, nameH) * s + 1.0 * s, wordY), heightText(l), valueH, 0, 1));
      if (movableGroup(items, wordsFirst, items.size(), wordsFirst, levelKey, nameAt, spec.labelPlacements, s)) {
        breakWords(items[wordsFirst], spec.labelEdits);  // lane f6
        Box words;
        extentOf(items[wordsFirst], s, words);
        extentOf(items[wordsFirst + 1], s, words);
        std::vector<const Item*> others;
        for (const Item& i : items)
          if (i.kind == Item::Kind::Text) others.push_back(&i);
        const LabelEdit* e = editOf(spec.labelEdits, levelKey);
        if (!e || e->leader != 2)
          for (Item& i : bentLeader(gp_Pnt2d(at + mark, tipY + 0.9 * mark), words, e && e->angle ? e->angle : view.leaderAngle, s, others, false,
                                    e ? e->side : 0)) {
            i.byHand = true;
            items.push_back(std::move(i));
          }
      }
      previousY = wordY;
    }
    // The ±0 once, over the column (the sheet's note says it in full).
    if (!view.levelDatum.empty())
      items.push_back(text(Pen::Text, gp_Pnt2d(colX, previousY + row + 1.0 * s), "±0：" + view.levelDatum, valueH, 0, 1));
    levels.clear();  // drawn: the left column's loop below has nothing to do
  }
  std::vector<int> stepOf(levels.size(), 0);
  {
    double v = -1e300, shoulder = -1e300;
    for (std::size_t i = 0; i < levels.size(); ++i) {
      if (i > 0 && (levels[i].v - v < 1.2 * mark || levels[i].v < shoulder + 0.5 * s)) stepOf[i] = stepOf[i - 1] + 1;
      shoulder = std::max(levels[i].v + 0.9 * mark + rise, shoulder + row);
      v = levels[i].v;
    }
  }
  const int steps = levels.empty() ? 0 : *std::max_element(stepOf.begin(), stepOf.end());
  const double start = leftmost - mark - 2.0 * s - steps * stepW;  // the triangles, left of the dimensions and the drawing
  double previousShoulder = -1e300;
  for (std::size_t li = 0; li < levels.size(); ++li) {
    const LevelMark& l = levels[li];
    const std::string h = heightText(l);
    const double u1 = model.x1 + margin;
    const double at = start + stepOf[li] * stepW;
    items.push_back(line(Pen::Level, gp_Pnt2d(start, l.v), gp_Pnt2d(u1, l.v)));
    {
      Item triangle;
      triangle.pen = Pen::Level;
      triangle.points = {gp_Pnt2d(at, l.v + 0.9 * mark), gp_Pnt2d(at + mark, l.v + 0.9 * mark),
                         gp_Pnt2d(at + mark / 2, l.v)};
      const bool ground = doc::isGroundLevelName(l.name) || l.name.find("地盤面") != std::string::npos;
      triangle.kind = ground ? Item::Kind::Fill : Item::Kind::Polyline;
      triangle.closed = true;
      items.push_back(std::move(triangle));
    }
    const gp_Pnt2d from(at, l.v + 0.9 * mark);  // the triangle's upper left corner
    const double shoulderY = std::max(from.Y() + rise, previousShoulder + row);
    const gp_Pnt2d knee(from.X() - (shoulderY - from.Y()) / slope, shoulderY);
    // The straight part 4 mm out from the knee, the words after it at its middle height (the owner's picture: a
    // detail drawing's notes), the height first from the line's end, the name before it.
    const gp_Pnt2d end(knee.X() - 4.0 * s, shoulderY);
    const double valueW = textWidth(h, valueH) * s;
    // docs/392 (U5): the name and the height move together by hand (then a leader from the triangle to the name).
    const gp_Pnt2d nameAt(end.X() - 1.0 * s - valueW - 1.0 * s, shoulderY);
    const std::string levelKey = labelKey(view.spec.title, "level", l.name, nameAt);
    const bool byHand = spec.labelPlacements.count(levelKey) > 0;
    if (!byHand) {
      items.push_back(line(Pen::Text, from, knee));
      items.push_back(line(Pen::Text, knee, end));
    }
    const std::size_t wordsFirst = items.size();
    items.push_back(text(Pen::Level, nameAt, l.name, nameH, 2, 1));
    items.push_back(text(Pen::Level, gp_Pnt2d(end.X() - 1.0 * s, shoulderY), h, valueH, 2, 1));
    if (movableGroup(items, wordsFirst, items.size(), wordsFirst, levelKey, nameAt, spec.labelPlacements, s)) {
      // Moved by hand: the same bent line, its slant and straight part each kept at its angle, to where the words are.
      breakWords(items[wordsFirst], spec.labelEdits);  // lane f6
      Box words;
      extentOf(items[wordsFirst], s, words);
      extentOf(items[wordsFirst + 1], s, words);
      std::vector<const Item*> others;
      for (const Item& i : items)
        if (i.kind == Item::Kind::Text) others.push_back(&i);
      // Lane f6: its angle and the end it comes out of as the person chose (else the project's, the nearer end).
      const LabelEdit* e = editOf(spec.labelEdits, levelKey);
      if (!e || e->leader != 2)
        for (Item& i : bentLeader(from, words, e && e->angle ? e->angle : view.leaderAngle, s, others, false, e ? e->side : 0)) {
          i.byHand = true;
          items.push_back(std::move(i));
        }
    }
    previousShoulder = shoulderY;
  }
  // docs/369: a dimension's value that runs through a line drawn before it (a short overhang's "450" over the wall of the
  // storey above, example F's lean-to) goes under its line, or beyond one of its ends, where that is clear (of the other
  // dimensions too); otherwise it stays. Not counted as in the way: the lines that stop short of words further on
  // (grid, level, hidden, leader, fire spread and height limit lines) and the dimensions' own lines (a chain's values
  // sit on their neighbours' extension lines).
  const auto stopsAtWords = [](Pen pen) {
    return pen == Pen::Grid || pen == Pen::Level || pen == Pen::Hidden || pen == Pen::Text || pen == Pen::FireLimit3 ||
           pen == Pen::FireLimit5 || pen == Pen::HeightLimit || pen == Pen::HeightReview;
  };
  // Lane basestd1 (例題H の 2 階の展開図: a sill's 120 led out onto the ring of FF4): the ring about a mark's words is of the words' pen, but
  // does not stop at another's.
  const auto aroundWords = [](const Item& i) {
    return i.pen == Pen::Text && (i.kind == Item::Kind::Arc || (i.kind == Item::Kind::Polyline && (i.closed || i.points.size() > 4)));
  };
  // docs/392 (U5): each dimension's value (its index) and the middle of its line, to move by hand after the loop.
  std::vector<std::pair<std::size_t, gp_Pnt2d>> dimensionValues;
  // Lane sitedims (docs/406 その 24): a site plan (its site's outline given) has its dimensions on tiers by kind
  // (SitePlanMarks.cpp). Its values are placed once every dimension's lines are drawn: one at a time, a distance's value
  // stepped off its line's end beyond the site's edge, where the tiers drawn after it (the sides' lengths, the building's
  // outer sizes) then ran their extension lines through it (例題E・F・H・I). See placeTieredValues below.
  const bool tiered = view.dimensionZone.size() >= 3;
  std::vector<std::pair<std::size_t, const DimensionMark*>> tieredValues;  // the value's index (its lines before it)
  std::vector<std::size_t> dimensionFirsts;
  std::vector<std::pair<std::size_t, std::size_t>> spanValues;  // lane ceiling2: placeValuesInSpans
  for (const DimensionMark& d : view.dimensions) {
    const std::size_t first = items.size();
    dimension(items, d.a, d.b, d.offset, d.text, s, view.dimensionTextHeight);  // lane hdraw: the project's size
    if (items.size() == first || items.back().kind != Item::Kind::Text || items.back().points.empty()) continue;
    if (d.text.empty()) {  // lane detailrest2: its value is led out already, one of the view's own words
      items.pop_back();
      continue;
    }
    dimensionValues.push_back({items.size() - 1, gp_Pnt2d((d.a.XY() + d.b.XY()) / 2 + d.offset.XY())});
    if (view.spec.electricalInFull) {
      spanValues.push_back({items.size() - 1, first});
      continue;
    }
    if (tiered) {
      dimensionFirsts.push_back(first);
      tieredValues.push_back({items.size() - 1, &d});
      continue;
    }
    std::vector<Item> others, dimensions;
    for (std::size_t i = 0; i < first; ++i) {
      if (items[i].kind == Item::Kind::Text) others.push_back(items[i]);
      else if (items[i].pen == Pen::Dimension) dimensions.push_back(items[i]);
      else if ((!stopsAtWords(items[i].pen) || aroundWords(items[i])) && !isUnderlay(items[i])) others.push_back(items[i]);
    }
    for (std::size_t i = first; i + 1 < items.size(); ++i) dimensions.push_back(items[i]);  // its own, for the candidates
    // docs/lanes/gfix.md (例題G 4): its own extension lines are in the way too (a value wider than a short dimension,
    // the 450 of a verge at 1:150, ran through them): they are the first two lines when the dimension stands off.
    std::vector<Item> withOwn = others;
    if (d.offset.Magnitude() > 1e-9 && items.size() - first >= 3) withOwn.insert(withOwn.end(), items.begin() + first, items.begin() + first + 2);
    Item& value = items.back();
    if (textIsClear(value, withOwn, s, 0.3)) continue;
    others.insert(others.end(), dimensions.begin(), dimensions.end());
    const gp_Pnt2d da(d.a.XY() + d.offset.XY()), db(d.b.XY() + d.offset.XY());
    const double length = da.Distance(db);
    if (length < 1e-9) continue;
    const gp_Vec2d along = gp_Vec2d(da, db) / length;
    const gp_Vec2d up(-std::sin(value.angle), std::cos(value.angle));
    const gp_Pnt2d original = value.points.front();
    const double halfText = textWidth(value.text, value.height) * s / 2;
    const gp_Pnt2d mid((da.XY() + db.XY()) / 2);
    // docs/lanes/gfix.md (例題G 4): and further beyond the ends, and over them a line higher, where the first places
    // beyond an end have another dimension (the overall one, the next overhang).
    std::vector<gp_Pnt2d> candidates{gp_Pnt2d(mid.XY() - up.XY() * ((1.0 + value.height + 0.6) * s))};  // under the line
    // Lane drawpolish2: on a long line, along it first (over it, under it): a value stays with its line. A door at the end of
    // a wall in the 展開図 (the wall cut on one side of its height, its handle on the other) had it under the floor.
    for (double slide = 2.5; slide * s + halfText + 1.5 * s < length / 2; slide += 2.5)
      for (const double side : {1.0, -1.0})
        for (const gp_Pnt2d& from : {original, candidates.front()}) candidates.emplace_back(from.XY() + along.XY() * (side * slide * s));
    for (const double lift : {0.0, value.height + 0.8})
      for (const double further : {1.5, 4.0, 6.5})
        for (const double side : {1.0, -1.0})
          candidates.emplace_back(original.XY() + along.XY() * (side * (length / 2 + halfText + further * s)) + up.XY() * (lift * s));
    bool placed = false;
    for (const gp_Pnt2d& at : candidates) {
      value.points.front() = at;
      if (textIsClear(value, others, s, 0.3)) {
        placed = true;
        break;
      }
      value.points.front() = original;
    }
    // Lane drawcheck §11 (例題I の杭位置図「170」「70」: a pile 70 mm off its grid line, 1.4 mm on paper at 1:50, its value
    // over its own extension lines and the pile's mark): where none of those is clear, taken out (引き出し) on a leader from
    // the middle of its line to the nearest clear place, as the site plan's tiered values (placeTieredValues, step 3): rings
    // 2.5 mm apart, 16 ways each, on its own slant then level, the leader across no word. Not where the person put it by
    // hand (the leader is drawn below).
    if (!placed && !spec.labelPlacements.count(labelKey(view.spec.title, "dimension", value.text, mid))) {
      std::vector<const Item*> words;
      for (const Item& o : others)
        if (o.kind == Item::Kind::Text) words.push_back(&o);
      const double ownAngle = value.angle;
      std::optional<gp_Pnt2d> leaderEnd;
      for (int ring = 1; ring <= 8 && !leaderEnd; ++ring)
        for (int a = 0; a < 32 && !leaderEnd; ++a) {
          const double t = (a / 2) * M_PI / 8;
          value.angle = a % 2 == 0 ? ownAngle : 0.0;
          if (a % 2 == 1 && std::abs(ownAngle) < 1e-9) continue;
          value.points.front() = original.Translated(gp_Vec2d(std::cos(t) * ring * 2.5 * s, std::sin(t) * ring * 2.5 * s));
          if (!textIsClear(value, others, s, 0.3)) continue;
          const auto c = wordCorners(value, s);
          const std::array<gp_Pnt2d, 4> sides{gp_Pnt2d((c[0].XY() + c[1].XY()) / 2), gp_Pnt2d((c[1].XY() + c[2].XY()) / 2),
                                              gp_Pnt2d((c[2].XY() + c[3].XY()) / 2), gp_Pnt2d((c[3].XY() + c[0].XY()) / 2)};
          gp_Pnt2d near = sides[0];
          for (const gp_Pnt2d& m : sides)
            if (m.Distance(mid) < near.Distance(mid)) near = m;
          const auto parts = clearOfText(mid, near, words, s, 0.3);
          if (parts.size() != 1 || parts.front().first.Distance(mid) > 1e-6 || parts.front().second.Distance(near) > 1e-6) continue;
          leaderEnd = near;
        }
      if (leaderEnd) {
        items.push_back(line(Pen::Text, mid, *leaderEnd));
      } else {
        value.points.front() = original;
        value.angle = ownAngle;
      }
    }
  }
  if (tiered) placeTieredValues(items, view, tieredValues, dimensionFirsts, spec, s);
  if (!spanValues.empty()) placeValuesInSpans(items, view, spanValues, spec, s);
  // docs/392 (U5): a value moved by hand: there, with a leader from the middle of its line when it left the line.
  for (const auto& [index, middle] : dimensionValues) {
    const std::string key = labelKey(view.spec.title, "dimension", items[index].text, middle);
    if (!movableGroup(items, index, index + 1, index, key, middle, spec.labelPlacements, s)) continue;
    const gp_Pnt2d near = nearestOnWord(items[index], middle, s);
    if (near.Distance(middle) > 1.5 * s) items.push_back(line(Pen::Text, middle, near));
  }

  // Keep labels legible in paper units. Try alternate leader positions
  // before accepting a crowded position; never move the model itself.
  std::vector<Box> labels;
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> blanks = view.blanks;
  blanks.insert(blanks.end(), roomBlanks.begin(), roomBlanks.end());
  bool crowded = false;
  // Lane layout: the members' leaders as the other words' (bentLeader, the project's angle).
  const double cotAngle = 1.0 / std::tan(view.leaderAngle * M_PI / 180.0);
  // Lane drawmarks (M-8): the members' lines (seen, cut, hidden) no member's leader may cross (rule MK-1).
  const MemberLines memberLines = view.members.empty() ? MemberLines{} : MemberLines(items);
  // Lane look1: the marks placed with a bent leader (not by hand, not on their member): the point, and the items made for it
  // (its leader's lines, then its words last), for the swap below.
  struct Placed {
    gp_Pnt2d point;
    std::size_t from = 0, to = 0;
  };
  std::vector<Placed> placedMarks;
  for (const auto& mark : view.members) {
    const auto pushBent = [&](Item words) {
      breakWords(words, spec.labelEdits);  // lane f6
      Box wordsBox;
      extentOf(words, s, wordsBox);
      std::vector<const Item*> others;
      for (const Item& i : items)
        if (i.kind == Item::Kind::Text) others.push_back(&i);
      // Lane f6: the leader as the person changed it (its angle, the end it comes out of, none at all).
      const LabelEdit* e = editOf(spec.labelEdits, words.labelKey);
      if (!e || e->leader != 2) {
        std::vector<Item> leader =
            bentLeader(mark.at, wordsBox, e && e->angle ? e->angle : view.leaderAngle, s, others, false, e ? e->side : 0);
        for (Item& i : leader) {
          i.byHand = words.byHand;
          items.push_back(std::move(i));
        }
      }
      items.push_back(std::move(words));
    };
    const double height = 2.5, width = textWidth(mark.text, height) * s;
    gp_Pnt2d at;
    Box box;
    bool right = true, above = true;
    // docs/365: where the person put it, if they did: the words' lower left there, the leader to its nearest corner.
    const std::string key = labelKey(view.spec.title, "member", mark.text, mark.at);
    if (const auto it = spec.labelPlacements.find(key); it != spec.labelPlacements.end()) {
      at = mark.at.Translated(it->second * s);
      right = at.X() >= mark.at.X();
      above = at.Y() >= mark.at.Y();
      box = {at.X() - s, at.Y() - s, at.X() + width + s, at.Y() + height * s + s};
      labels.push_back(box);
      Item words = text(Pen::Text, at, mark.text, height, 0, 0);
      words.labelKey = key;
      words.labelAnchor = mark.at;
      words.byHand = true;  // lane f6
      pushBent(words);  // lane layout: the bent line, its slant at the project's angle, to where the person put it
      continue;
    }
    // Lane plainframe1: a beam's section beside it along its length, with no leader: a place clear of everything first, then
    // over thin lines that can stop at the words (the 根太, the grid lines, what is hidden).
    if (mark.beside && mark.body.size() >= 3) {
      const gp_Vec2d along(std::cos(mark.angle), std::sin(mark.angle)), over(-along.Y(), along.X());
      double half = 0.0, reach = 0.0;
      for (const gp_Pnt2d& p : mark.body) {
        half = std::max(half, std::abs(gp_Vec2d(mark.at, p).Dot(over)));
        reach = std::max(reach, std::abs(gp_Vec2d(mark.at, p).Dot(along)));
      }
      std::vector<Item> firm;
      for (const Item& i : items)
        if (i.pen != Pen::Grid && i.pen != Pen::Hidden && i.width != detail::kThinMember) firm.push_back(i);
      std::optional<Item> beside;
      bool broken = false;
      for (const bool thin : {false, true})
        for (double t = 0.0; t <= std::max(0.0, reach - width / 2) + 1e-6 && !beside; t += 1.0 * s)
          for (const double way : {1.0, -1.0})
            for (const double side : {1.0, -1.0}) {
              if (beside) break;
              Item words = text(Pen::Text, mark.at.Translated(along * (t * way) + over * (side * (half + (0.7 + height / 2) * s))), mark.text, height, 1, 1);
              words.angle = mark.angle;
              if (!textIsClear(words, thin ? firm : items, s, 0.3)) continue;
              beside = std::move(words), broken = thin;
            }
      if (beside) {
        beside->labelKey = key;
        beside->labelAnchor = mark.at;
        const bool upright = std::abs(along.Y()) > 0.5;
        const double w = (upright ? height * s : width) / 2, h = (upright ? width : height * s) / 2;
        const gp_Pnt2d c = beside->points.front();
        labels.push_back({c.X() - w - 0.3 * s, c.Y() - h - 0.3 * s, c.X() + w + 0.3 * s, c.Y() + h + 0.3 * s});
        if (broken) blanks.push_back({gp_Pnt2d(c.X() - w - 0.3 * s, c.Y() - h - 0.3 * s), gp_Pnt2d(c.X() + w + 0.3 * s, c.Y() + h + 0.3 * s)});
        breakWords(*beside, spec.labelEdits);
        items.push_back(std::move(*beside));
        continue;
      }
    }
    // Lane layout: the words stand off the slant's run (at the project's angle, to their middle height) and the straight
    // part (1.5 mm and the 1.0 mm gap), so the bent line of one knee (￣＼) fits as drawn: before, 2 mm beside the point
    // with a straight leader to the words' corner.
    // Lane hlast (例題H の 3 回目の比べ 見5・見15): on a site plan (the ground's points P1…, at the building's corners) the
    // quarter away from the drawing's middle first, just outside the building, as 熊本の作成例 0-4 writes them; elsewhere
    // the order as before (right above, right below, left above, left below).
    const bool sitePlan = view.spec.kind == ViewKind::SitePlan;
    const bool outRight = !sitePlan || mark.at.X() >= (model.x0 + model.x1) / 2, outUp = !sitePlan || mark.at.Y() >= (model.y0 + model.y1) / 2;
    const auto place = [&](int attempt) {
      const int ring = attempt / 4;
      const double dy = (3 + ring * 4) * s;
      right = attempt % 4 < 2 ? outRight : !outRight;
      above = attempt % 2 == 0 ? outUp : !outUp;
      const double out = (dy + height * s / 2) * cotAngle + 2.5 * s;
      at = gp_Pnt2d(mark.at.X() + (right ? out : -width - out),
                    mark.at.Y() + (above ? dy : -dy - height * s));
      box = {at.X() - s, at.Y() - s, at.X() + width + s, at.Y() + height * s + s};
      return std::none_of(labels.begin(), labels.end(), [&](const Box& b) {
        return box.x0 < b.x1 && box.x1 > b.x0 && box.y0 < b.y1 && box.y1 > b.y0;
      });
    };
    // docs/352: first a place near the member (the first three rings) clear of the other labels and of every line
    // and word already drawn: framing plans and 軸組図 put "S02 30×105" over the studs and braces beside it.
    bool found = false, clear = false;
    // docs/364: as far as the eighth ring (the leader grows) before writing over lines: a mark (the ● of a bolt) cannot
    // be cut back for the words as a line can.
    // The leader too: it must not cross other words (a far place drew it through the grid bubbles' names).
    std::vector<const Item*> written;
    for (const Item& i : items)
      if (i.kind == Item::Kind::Text) written.push_back(&i);
    double wordsGap = kLabelGap;
    const auto leaderClear = [&] {  // lane layout: both parts of the bent line
      const double middle = at.Y() + height * s / 2;
      const gp_Pnt2d knee(mark.at.X() + (right ? 1.0 : -1.0) * std::abs(middle - mark.at.Y()) * cotAngle, middle);
      const gp_Pnt2d start(right ? at.X() - 1.0 * s : at.X() + width + 1.0 * s, middle);
      for (const auto& [p, q] : {std::pair{mark.at, knee}, std::pair{knee, start}}) {
        const auto parts = clearOfText(p, q, written, s, wordsGap);
        if (parts.size() != 1 || parts.front().first.Distance(p) > 1e-6 || parts.front().second.Distance(q) > 1e-6) return false;
      }
      return true;
    };
    // Lane look1 (製図の慣行: 引出線どうしは交差させない): the leaders already drawn on the sheet (the words' pen's lines). A
    // place whose bent line crosses none of them is looked for first, in each of the searches below, before the same search
    // as before: a mark that found a place before still finds one, and only its leader's crossing is avoided when it can be.
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> leadersDrawn;
    for (const Item& i : items)
      if (i.pen == Pen::Text && i.kind == Item::Kind::Line && i.points.size() == 2) leadersDrawn.push_back({i.points[0], i.points[1]});
    const auto uncrossed = [&] {
      const double middle = at.Y() + height * s / 2;
      const gp_Pnt2d knee(mark.at.X() + (right ? 1.0 : -1.0) * std::abs(middle - mark.at.Y()) * cotAngle, middle);
      const gp_Pnt2d start(right ? at.X() - 1.0 * s : at.X() + width + 1.0 * s, middle);
      return !crossesAny(mark.at, knee, leadersDrawn, 0.5 * s) && !crossesAny(knee, start, leadersDrawn, 0.0);
    };
    // Lane hlast: and on a site plan, a leader across none of the building's or the dimensions' lines.
    const std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> siteLines = sitePlan ? sitePlanLines(items) : std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>{};
    const auto crossesNone = [&] {
      if (!sitePlan) return true;
      const double middle = at.Y() + height * s / 2;
      const gp_Pnt2d knee(mark.at.X() + (right ? 1.0 : -1.0) * std::abs(middle - mark.at.Y()) * cotAngle, middle);
      const gp_Pnt2d start(right ? at.X() - 1.0 * s : at.X() + width + 1.0 * s, middle);
      return !crossesAny(mark.at, knee, siteLines, 0.8 * s) && !crossesAny(knee, start, siteLines, 0.0);
    };
    // Lane drawmarks (M-8, docs/lanes/drawmarks.md): the leader keeps off the other members' lines (MK-1): it may run
    // inside its own member only (its `body`), and from its root a little (the member's own outline at the point).
    // Only a member's own mark (a take-off's member, with its outline): a 矩計図's callouts point into the layers they name.
    const bool memberRule = !sitePlan && mark.body.size() >= 3;
    // Lane drawreview6 (例題N Y5通り軸組図: 「G06 270」 written inside G07, on a leader to the beam across it): not in another member.
    // (Seen end on over another beam, its leader goes out over that one: no crowding of the sheet.)
    const auto anotherAt = [&](const gp_Pnt2d& p) {
      return view.spec.kind == ViewKind::Section && std::any_of(view.members.begin(), view.members.end(), [&](const View::MemberMark& o) {
        return &o != &mark && o.body.size() >= 3 && o.role != "floor_sheathing" && o.role != "wall_panel" && o.role != "roof_sheathing" &&
               withinOutline(p, o.body, 0.0);
      });
    };
    const bool overAnother = memberRule && anotherAt(mark.at);
    const auto inAnother = [&] { return memberRule && anotherAt({at.X() + width / 2, at.Y() + height * s / 2}); };
    const auto offMembers = [&] {
      if (!memberRule) return true;  // the site plan's own rule (crossesNone); a callout as before
      const double middle = at.Y() + height * s / 2;
      const gp_Pnt2d knee(mark.at.X() + (right ? 1.0 : -1.0) * std::abs(middle - mark.at.Y()) * cotAngle, middle);
      const gp_Pnt2d start(right ? at.X() - 1.0 * s : at.X() + width + 1.0 * s, middle);
      return !memberLines.crosses(mark.at, knee, mark.body, 0.8 * s) && !memberLines.crosses(knee, start, mark.body, 0.0) && !inAnother();
    };
    // Lane sitefix1 (review8 B-3): on the construction set's sections first a place whose leader leaves the part it names
    // and then crosses no other part (「C1 天井」 went through the roof and the beam over it).
    const auto offParts = [&] {
      const double middle = at.Y() + height * s / 2;
      const gp_Pnt2d knee(mark.at.X() + (right ? 1.0 : -1.0) * std::abs(middle - mark.at.Y()) * cotAngle, middle);
      const gp_Pnt2d start(right ? at.X() - 1.0 * s : at.X() + width + 1.0 * s, middle);
      const double root = 3.5 * s, slant = mark.at.Distance(knee);
      return !memberLines.crosses(mark.at, knee, {}, root) && !memberLines.crosses(knee, start, {}, std::max(0.0, root - slant));
    };
    if (view.spec.forWork && view.spec.kind == ViewKind::Section && !memberRule) {
      const auto look = [&](const std::vector<Item>& on, int attempts) {
        for (const bool avoid : {true, false})
          for (int attempt = 0; attempt < attempts && !found; ++attempt)
            found = place(attempt) && offParts() && textIsClear(text(Pen::Text, at, mark.text, height, 0, 0), on, s, kLabelGap) &&
                    leaderClear() && (!avoid || uncrossed());
      };
      look(items, 32);
      clear = found;
      // Else over a grid line (it stops at the words' box) and as near as 0.3 mm to other words, rather than through
      // another part; near only.
      if (!found) {
        std::vector<Item> offGrid;
        std::copy_if(items.begin(), items.end(), std::back_inserter(offGrid), [](const Item& i) { return i.pen != Pen::Grid; });
        wordsGap = 0.3;
        look(offGrid, 16);
        wordsGap = kLabelGap;
      }
    }
    for (const bool avoid : {true, false})  // lane look1: a leader crossing no other first
      for (int attempt = 0; attempt < 32 && !found; ++attempt)
        found = clear = place(attempt) && crossesNone() && offMembers() &&
                        textIsClear(text(Pen::Text, at, mark.text, height, 0, 0), items, s, kLabelGap) && leaderClear() &&
                        (!avoid || uncrossed());
    // docs/lanes/gfix.md (例題G 7): next, clear of every word already written (a dimension's value, another member's
    // words) and of the marks that cannot stop at it (the ● of a column or bolt, a circle), over lines only, which stop
    // at its box: a crowded roof framing plan put "B09 120×240" on a "910".
    // Lane drawmarks (M-8): and of the cut sections (the cut pen): a word's blank over one took its side away (the 「冂」).
    // Lane marks1: and of a section's at a detail's scale (their grey fill stood for them, before their materials had marks).
    const bool cutsKept = memberRule || (view.spec.kind == ViewKind::Section && view.spec.hatchScale > 0.0 && view.spec.hatchScale <= kMarkedScale) ||
                          (view.floorPlan && std::max(view.spec.hatchScale, view.spec.paperScale) > kMarkedScale && !doc::planDetail(view.spec));
    std::vector<Item> wordsAndCuts;
    if (!found)
      for (const Item& i : items)
        if (i.kind == Item::Kind::Text || i.kind == Item::Kind::Fill || i.kind == Item::Kind::Arc || (i.pen == Pen::Cut && cutsKept) ||
            (view.spec.kind == ViewKind::SitePlan && isNumberBox(i, s)) ||  // lane marks1: a ます (its square, as its circle was)
            (memberRule && i.kind == Item::Kind::Polyline && i.closed &&
             (i.points.size() >= 12 || i.points.size() == 3)))  // docs/467 §5: a ring drawn as a polygon; lane drawreview6: a △ (M16)
          wordsAndCuts.push_back(i);
    // docs/467 §5 (例題H A-74: 「G01 240」 over a 1階の柱's ×): the columns' marks cannot stop at the words either.
    if (!found && memberRule)
      for (const auto& [lo, hi] : view.markBoxes) {
        Item mark;
        mark.kind = Item::Kind::Fill;
        mark.points = {lo, gp_Pnt2d(hi.X(), lo.Y()), hi, gp_Pnt2d(lo.X(), hi.Y())};
        wordsAndCuts.push_back(std::move(mark));
      }
    // Lane drawmarks (M-8, MK-2): no place beside the member lets the leader keep off the others' lines: the words are
    // written on the member itself, with no leader (as a 軸組図 writes "B03" on its beam) - lane drawlabels: inside it.
    bool onMember = false;
    const auto writeOnMember = [&](bool within) {
      if (found || !memberRule) return;
      // Its own cut (a joist, a purlin seen end on: the crossed square) is what the words are written on.
      std::vector<Item> others;
      for (const Item& i : wordsAndCuts)
        if (i.pen != Pen::Cut || !std::all_of(i.points.begin(), i.points.end(), [&](const gp_Pnt2d& p) {
              return withinOutline(p, mark.body, 0.3 * s);
            }))
          others.push_back(i);
      for (const gp_Pnt2d& middle : placesOnMember(mark, width, height * s, s)) {
        at = gp_Pnt2d(middle.X() - width / 2, middle.Y() - height * s / 2);
        box = {at.X() - s, at.Y() - s, at.X() + width + s, at.Y() + height * s + s};
        const bool free = std::none_of(labels.begin(), labels.end(), [&](const Box& b) {
          return box.x0 < b.x1 && box.x1 > b.x0 && box.y0 < b.y1 && box.y1 > b.y0;
        });
        // Lane drawlabels (D-27): only within the member's own outline (a beam deep enough for them), so no line of a
        // member is broken for the words (they were written over a column's sides, the lines white under them).
        if (free && (!within || textFitsInside(text(Pen::Text, at, mark.text, height, 0, 0), mark.body, s, 0.2)) &&
            textIsClear(text(Pen::Text, at, mark.text, height, 0, 0), others, s, kLabelGap)) {
          found = onMember = true;
          break;
        }
      }
    };
    writeOnMember(true);
    // Lane drawlabels (docs/453 D-27「文字の白抜きで部材の線が消える」): before the words go on a member with the lines
    // under them broken, a place clear of every line and word further out (to the twelfth ring), its leader allowed to
    // cross the other members' lines: a member's line is never broken for words while such a place is found.
    // Its leader across a member breaks MK-1: told as crowded, so the set writes the marks short and lays them again.
    // Within the drawing's own extent: words led out past it widened the drawing past its paper (例題F's 小屋伏図 was cut
    // in two for its beams' marks out to the side).
    bool acrossMembers = false;
    const auto withinDrawing = [&] { return box.x0 >= model.x0 && box.x1 <= model.x1 && box.y0 >= model.y0 && box.y1 <= model.y1; };
    // Near only (to the sixth ring, about 23 mm): further out the leaders ran long across the 軸組図 (例題F Y1); such a
    // mark is written as before (lane drawlabels, オーナーへの問い).
    for (const bool avoid : {true, false})  // lane look1
      for (int attempt = 0; attempt < 24 && !found && memberRule; ++attempt)
        if ((found = clear = place(attempt) && withinDrawing() && !inAnother() &&
                             textIsClear(text(Pen::Text, at, mark.text, height, 0, 0), items, s, kLabelGap) && leaderClear() &&
                             (!avoid || uncrossed())))
          acrossMembers = !overAnother && !offMembers();
    // Nothing near: on the member as before (MK-2, the lines under the words broken; ask the owner, docs/lanes/drawlabels.md
    // §8-1), rather than over other words (例題E's 火打 HU01 went on a 「910」).
    // Told as crowded too (the set then writes the marks short with the 部材符号表 and lays them again).
    const bool wasFound = found;
    writeOnMember(false);
    acrossMembers = acrossMembers || (!wasFound && found);
    for (const bool avoid : {true, false})  // lane look1
      for (int attempt = 0; attempt < 48 && !found; ++attempt)
        found = place(attempt) && offMembers() && textIsClear(text(Pen::Text, at, mark.text, height, 0, 0), wordsAndCuts, s, kLabelGap) &&
                leaderClear() && (!avoid || uncrossed());
    // Where it is that crowded, as before (clear of the other labels only), and the lines under it stop at its
    // box, as if it were written on white (docs/333's blanks).
    // Lane frame-roof: as far as the sixteenth ring before two labels are written over each other (a 寄棟's roof
    // framing plan: "B26 120×240" on "C03 90×90").
    // Lane drawmarks (M-8): this place breaks MK-1 (its leader may cross a member's line): told as crowded, so the drawing
    // set writes the marks short (the symbol only, with the 部材符号表 beside it) and lays them again.
    const bool beyondRule = !found && memberRule;
    // Lane drawsmall2 (MK-4, docs/lanes/drawsmall2.md): past MK-1 and MK-2, a member's words are still never written over
    // what cannot stop at them: other words and the marks (the ● of a bolt or a column, a circle) and the cut sections.
    // The lines under them stop at them, as before; only the leader may now cross a member's line. Out to the sixteenth
    // ring, before the words go anywhere clear of the other labels only (例題G A-62: 「B27」 on a bolt's ●).
    for (const bool avoid : {true, false})  // lane look1
      for (int attempt = 0; attempt < 64 && !found && memberRule; ++attempt)
        found = place(attempt) && textIsClear(text(Pen::Text, at, mark.text, height, 0, 0), wordsAndCuts, s, kLabelGap) && leaderClear() &&
                (!avoid || uncrossed());
    // Lane houses6b (D-6): never written over other words while a place clear of them is there: its leader stops at the words
    // it meets (「MG04」 went on the 「まぐさ下端 1FL+2,000」 under the same lintel: the height could not be read).
    for (int attempt = 0; attempt < 64 && !found; ++attempt)
      found = place(attempt) && textIsClear(text(Pen::Text, at, mark.text, height, 0, 0), wordsAndCuts, s, kLabelGap);
    for (int attempt = 0; attempt < 64 && !found; ++attempt) found = place(attempt);
    crowded |= beyondRule || acrossMembers;
    labels.push_back(box);
    if (!clear) blanks.push_back({gp_Pnt2d(at.X() - 0.5 * s, at.Y() - 0.5 * s),
                                  gp_Pnt2d(at.X() + width + 0.5 * s, at.Y() + (height + 0.5) * s)});
    // Lane layout: the bent line of one knee (￣＼) from the member to the words' end nearer it, at their middle height
    // (docs/356 drew a straight line to the nearest corner).
    Item words = text(Pen::Text, at, mark.text, height, 0, 0);
    words.labelKey = key;  // docs/365
    words.labelAnchor = mark.at;
    if (onMember) {  // lane drawmarks (MK-2): on the member, no leader
      breakWords(words, spec.labelEdits);
      items.push_back(std::move(words));
      continue;
    }
    const std::size_t placedFrom = items.size();
    pushBent(words);
    if (!editOf(spec.labelEdits, key)) placedMarks.push_back({mark.at, placedFrom, items.size()});  // lane look1
  }
  // Lane look1 (製図の慣行: 引出線どうしを交差させない): two marks whose leaders still cross (each placed in turn, the second
  // found no place clear of the first's line) have their words' places swapped when that uncrosses them: the same two
  // places on the paper, each word written where the other was: when the two are about as wide (within 1 mm) nothing new is
  // covered; else each must be clear there of every other line and word (as a place is first looked for). Kept only when it
  // lowers the leaders' crossings on the sheet; at most three rounds.
  if (placedMarks.size() >= 2) {
    std::vector<bool> gone(items.size(), false);
    const auto isGone = [&](std::size_t k) { return k < gone.size() && gone[k]; };
    using Segments = std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>;
    const auto leaderOf = [&](const Placed& p) {
      Segments out;
      for (std::size_t k = p.from; k + 1 < p.to; ++k)
        if (!isGone(k) && items[k].pen == Pen::Text && items[k].kind == Item::Kind::Line && items[k].points.size() == 2)
          out.push_back({items[k].points[0], items[k].points[1]});
      return out;
    };
    const auto crossings = [](const Segments& a, const Segments& b) {
      int n = 0;
      for (const auto& [p, q] : a) n += crossesAny(p, q, b, 0.0) ? 1 : 0;
      return n;
    };
    const auto allLeaders = [&](std::size_t skipA, std::size_t skipB) {
      Segments out;
      for (std::size_t m = 0; m < placedMarks.size(); ++m)
        if (m != skipA && m != skipB)
          for (const auto& seg : leaderOf(placedMarks[m])) out.push_back(seg);
      return out;
    };
    const auto widthOf = [&](const Item& words) {
      Box b;
      extentOf(words, s, b);
      return b.x1 - b.x0;
    };
    for (int round = 0; round < 3; ++round) {
      bool swapped = false;
      for (std::size_t a = 0; a < placedMarks.size(); ++a)
        for (std::size_t b = a + 1; b < placedMarks.size(); ++b) {
          const Segments la = leaderOf(placedMarks[a]), lb = leaderOf(placedMarks[b]);
          if (crossings(la, lb) == 0) continue;
          const Item& wa = items[placedMarks[a].to - 1];
          const Item& wb = items[placedMarks[b].to - 1];
          if (wa.kind != Item::Kind::Text || wb.kind != Item::Kind::Text || wa.points.empty() || wb.points.empty()) continue;
          Item na = wa, nb = wb;
          na.points.front() = wb.points.front();
          nb.points.front() = wa.points.front();
          if (std::abs(widthOf(wa) - widthOf(wb)) > 1.0 * s) {
            std::vector<Item> rest;
            for (std::size_t k = 0; k < items.size(); ++k) {
              const bool own = (k >= placedMarks[a].from && k < placedMarks[a].to) || (k >= placedMarks[b].from && k < placedMarks[b].to);
              if (!isGone(k) && !own) rest.push_back(items[k]);
            }
            if (!textIsClear(na, rest, s, kLabelGap) || !textIsClear(nb, rest, s, kLabelGap)) continue;
          }
          std::vector<const Item*> others;
          for (std::size_t k = 0; k < items.size(); ++k)
            if (!isGone(k) && items[k].kind == Item::Kind::Text && k != placedMarks[a].to - 1 && k != placedMarks[b].to - 1)
              others.push_back(&items[k]);
          others.push_back(&na);
          others.push_back(&nb);
          Box ba, bb;
          extentOf(na, s, ba);
          extentOf(nb, s, bb);
          const std::vector<Item> leaderA = bentLeader(placedMarks[a].point, ba, view.leaderAngle, s, others, false, 0);
          const std::vector<Item> leaderB = bentLeader(placedMarks[b].point, bb, view.leaderAngle, s, others, false, 0);
          const auto segments = [](const std::vector<Item>& leader) {
            Segments out;
            for (const Item& i : leader)
              if (i.kind == Item::Kind::Line && i.points.size() == 2) out.push_back({i.points[0], i.points[1]});
            return out;
          };
          const Segments na2 = segments(leaderA), nb2 = segments(leaderB);
          const Segments rest = allLeaders(a, b);
          const int before = crossings(la, lb) + crossings(la, rest) + crossings(lb, rest);
          const int after = crossings(na2, nb2) + crossings(na2, rest) + crossings(nb2, rest);
          if (crossings(na2, nb2) > 0 || after >= before) continue;
          // the swap: the old items gone, the new ones after the others
          for (const std::size_t m : {a, b})
            for (std::size_t k = placedMarks[m].from; k < placedMarks[m].to; ++k) gone[k] = true;
          const auto put = [&](std::size_t m, const std::vector<Item>& leader, const Item& words) {
            placedMarks[m].from = items.size();
            for (const Item& i : leader) items.push_back(i);
            items.push_back(words);
            placedMarks[m].to = items.size();
            gone.resize(items.size(), false);
          };
          const Item keepA = na, keepB = nb;  // copies: the vector may move
          put(a, leaderA, keepA);
          put(b, leaderB, keepB);
          swapped = true;
        }
      if (!swapped) break;
    }
    if (std::find(gone.begin(), gone.end(), true) != gone.end()) {
      std::vector<Item> kept;
      kept.reserve(items.size());
      for (std::size_t k = 0; k < items.size(); ++k)
        if (!isGone(k)) kept.push_back(std::move(items[k]));
      items = std::move(kept);
    }
  }
  // docs/333: lines stop at the view's blank boxes (as if the marks there were drawn on white). A polyline is
  // broken into its sides; a side along a box's edge (the mark's own outline) is kept.
  if (!blanks.empty()) {
    const double eps = 1e-6;
    const auto pieces = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
      std::vector<std::pair<double, double>> inside;  // parts of a..b (0..1) inside a box
      for (const auto& [lo, hi] : blanks) {
        double t0 = 0.0, t1 = 1.0;
        bool hit = true;
        const double p[4] = {-(b.X() - a.X()), b.X() - a.X(), -(b.Y() - a.Y()), b.Y() - a.Y()};
        const double q[4] = {a.X() - (lo.X() + eps), (hi.X() - eps) - a.X(), a.Y() - (lo.Y() + eps), (hi.Y() - eps) - a.Y()};
        for (int k = 0; k < 4 && hit; ++k) {
          if (std::abs(p[k]) < 1e-12) {
            hit = q[k] > 0;
          } else {
            const double r = q[k] / p[k];
            if (p[k] < 0) t0 = std::max(t0, r);
            else t1 = std::min(t1, r);
            hit = t0 < t1;
          }
        }
        if (hit) inside.push_back({t0, t1});
      }
      std::sort(inside.begin(), inside.end());
      std::vector<std::pair<double, double>> out;
      double from = 0.0;
      for (const auto& [i0, i1] : inside) {
        if (i0 > from + 1e-9) out.push_back({from, i0});
        from = std::max(from, i1);
      }
      if (from < 1.0 - 1e-9) out.push_back({from, 1.0});
      return std::make_pair(inside.empty(), out);
    };
    const auto at = [](const gp_Pnt2d& a, const gp_Pnt2d& b, double t) {
      return gp_Pnt2d(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t);
    };
    std::vector<Item> kept;
    kept.reserve(items.size());
    for (Item& item : items) {
      const bool isLine = item.kind == Item::Kind::Line && item.points.size() == 2;
      const bool isPolyline = item.kind == Item::Kind::Polyline && item.points.size() >= 2;
      if (!isLine && !isPolyline) {
        kept.push_back(std::move(item));
        continue;
      }
      std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> sides;
      for (std::size_t k = 0; k + 1 < item.points.size(); ++k) sides.push_back({item.points[k], item.points[k + 1]});
      if (isPolyline && item.closed) sides.push_back({item.points.back(), item.points.front()});
      bool clear = true;
      std::vector<std::vector<std::pair<double, double>>> parts;
      for (const auto& [a, b] : sides) {
        auto [untouched, part] = pieces(a, b);
        clear = clear && untouched;
        parts.push_back(std::move(part));
      }
      if (clear) {
        kept.push_back(std::move(item));
        continue;
      }
      for (std::size_t k = 0; k < sides.size(); ++k)
        for (const auto& [t0, t1] : parts[k]) {
          Item piece = item;
          piece.kind = Item::Kind::Line;
          piece.closed = false;
          piece.points = {at(sides[k].first, sides[k].second, t0), at(sides[k].first, sides[k].second, t1)};
          kept.push_back(std::move(piece));
        }
    }
    items = std::move(kept);
  }
  // Lane drawpolish3 (例題H・I・K の立面図「敷地境界線」「道路境界線」 with a dimension through them): a boundary's name along its
  // upright line slides down the line to where no line but the ones stopping at words crosses it.
  for (std::size_t k = 0; k < items.size(); ++k) {
    if (items[k].kind != Item::Kind::Text || items[k].pen != Pen::Text || items[k].byHand || std::abs(items[k].angle - M_PI / 2) > 1e-6 ||
        items[k].text.find("境界線") == std::string::npos)
      continue;
    const gp_Pnt2d start = items[k].points.front();
    std::optional<double> foot;
    std::vector<Item> others;
    for (std::size_t j = 0; j < items.size(); ++j) {
      const Item& o = items[j];
      if (j == k || o.pen == Pen::Grid || o.pen == Pen::Level || o.pen == Pen::Hidden || o.pen == Pen::HeightLimit || o.pen == Pen::HeightReview) continue;
      if (o.pen == Pen::Boundary) {
        if (o.points.size() == 2 && std::abs(o.points[0].X() - o.points[1].X()) < 1.0 && std::abs(o.points[0].X() - start.X()) < 2.0 * s)
          foot = std::min(o.points[0].Y(), o.points[1].Y());
        continue;
      }
      others.push_back(o);
    }
    if (!foot || textIsClear(items[k], others, s, 0.3)) continue;
    const double length = textWidth(items[k].text, items[k].height) * s;
    for (double down = 1.0 * s; start.Y() - down - length > *foot + 1.0 * s; down += 1.0 * s) {
      items[k].points.front().SetY(start.Y() - down);
      if (textIsClear(items[k], others, s, 0.3)) break;
      items[k].points.front() = start;
    }
  }
  std::vector<std::string> onWhite;  // lane draw3: the rooms' names written in their rooms over thin lines (by labelKey)
  {
    // docs/366: the rooms' floors a room's name written outside keeps off (a plan's rooms, a bracing plan's tags).
    std::vector<std::vector<gp_Pnt2d>> floors = view.roomAreas;
    for (const auto& tag : view.roomTags)
      if (tag.outline.size() >= 3) floors.push_back(tag.outline);
    double room = 1e300;  // lane look3: the paper's room for the drawing with its words
    if (spec.frame)
      for (const Paper& p : kPapers)
        if (spec.paper == p.name) room = p.w - kMargin - kLeftMargin - 2 * kPad;
    placeBracingMarks(items, marks, s, view.spec.title, spec.labelPlacements, floors, view.leaderAngle,
                      view.spec.kind == ViewKind::SitePlan, spec.labelEdits, tierBands,
                      // Lane ceiling2: a name of the construction set's 電灯・コンセント図 has been tried all over its room
                      // (nameInRooms): out on its leader, not over the lines of a hall whose outline holds a small room's too.
                      // Lane drawpolish3: the 断熱範囲図 and the 耐力壁配置図 as the floor plans.
                      (view.floorPlan && !view.spec.electricalInFull) || view.spec.kind == ViewKind::Section ||
                              (view.spec.kind == ViewKind::Elevation && view.spec.plainWay) ||  // lane plainelev1
                              (view.spec.kind == ViewKind::Plan && (view.spec.insulation || !view.spec.bracingFloor.empty()))
                          ? &onWhite
                          : nullptr,
                      room, view.spec.workInFull || view.spec.forWork, view.spec.kind == ViewKind::Elevation);  // lane hlast, lane f6, lane draw3
  }
  // Lane draw3 (A-11・S-16): the thin lines under a room's name written in its room over them stop short of it (白抜き):
  // the lines and polylines other than the walls' cut, the frame and the words' own leaders.
  if (!onWhite.empty()) {
    std::vector<Item> whiteWords;
    for (const Item& i : items)
      if (i.kind == Item::Kind::Text && std::find(onWhite.begin(), onWhite.end(), i.labelKey) != onWhite.end()) whiteWords.push_back(i);
    std::vector<const Item*> words;
    for (const Item& i : whiteWords) words.push_back(&i);
    std::vector<Item> kept;
    kept.reserve(items.size());
    for (Item& item : items) {
      const bool thin = item.pen != Pen::Cut && item.pen != Pen::Frame && item.pen != Pen::TitleBlock && item.pen != Pen::Text &&
                        item.points.size() >= 2 && (item.kind == Item::Kind::Line || item.kind == Item::Kind::Polyline) &&
                        !isMarkSymbol(item) && !isNumberBox(item, s);
      if (!thin || words.empty()) {
        kept.push_back(std::move(item));
        continue;
      }
      std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> sides;
      for (std::size_t k = 0; k + 1 < item.points.size(); ++k) sides.push_back({item.points[k], item.points[k + 1]});
      if (item.kind == Item::Kind::Polyline && item.closed) sides.push_back({item.points.back(), item.points.front()});
      bool crossed = false;
      std::vector<std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>> pieces;
      for (const auto& [a, c] : sides) {
        pieces.push_back(clearOfText(a, c, words, s, kLabelGap));
        crossed = crossed || pieces.back().size() != 1 || !pieces.back().front().first.IsEqual(a, 1e-9) ||
                  !pieces.back().front().second.IsEqual(c, 1e-9);
      }
      if (!crossed) {
        kept.push_back(std::move(item));
        continue;
      }
      for (const auto& side : pieces)
        for (const auto& [p, q] : side) {
          Item piece = item;
          piece.kind = Item::Kind::Line;
          piece.closed = false;
          piece.points = {p, q};
          kept.push_back(std::move(piece));
        }
    }
    items = std::move(kept);
  }
  // docs/lanes/gfix.md (例題G 7): the members' words (伏図の部材符号) as if written on white: a line of the drawing still
  // running through them (on a crowded framing plan) stops short of them.
  if (!view.members.empty()) {
    std::vector<Item> memberWords;
    for (const Item& i : items)
      if (i.kind == Item::Kind::Text && i.labelKey.find("|member|") != std::string::npos) memberWords.push_back(i);
    std::vector<const Item*> words;
    for (const Item& i : memberWords) words.push_back(&i);
    if (!words.empty()) {
      std::vector<Item> kept;
      kept.reserve(items.size());
      for (Item& item : items) {
        const bool drawn = (item.pen == Pen::Visible || item.pen == Pen::Cut) && item.points.size() >= 2 &&
                           (item.kind == Item::Kind::Line || item.kind == Item::Kind::Polyline);
        if (!drawn) {
          kept.push_back(std::move(item));
          continue;
        }
        std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> sides;
        for (std::size_t k = 0; k + 1 < item.points.size(); ++k) sides.push_back({item.points[k], item.points[k + 1]});
        if (item.kind == Item::Kind::Polyline && item.closed) sides.push_back({item.points.back(), item.points.front()});
        bool crossed = false;
        std::vector<std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>> pieces;
        for (const auto& [a, c] : sides) {
          pieces.push_back(clearOfText(a, c, words, s, 0.3));
          crossed = crossed || pieces.back().size() != 1 || !pieces.back().front().first.IsEqual(a, 1e-9) ||
                    !pieces.back().front().second.IsEqual(c, 1e-9);
        }
        if (!crossed) {
          kept.push_back(std::move(item));
          continue;
        }
        for (const auto& side : pieces)
          for (const auto& [p, q] : side) {
            Item piece = item;
            piece.kind = Item::Kind::Line;
            piece.closed = false;
            piece.points = {p, q};
            kept.push_back(std::move(piece));
          }
      }
      items = std::move(kept);
    }
  }
  // Lane f6: every other word of the drawing may be moved and broken by hand too (before the lines are stopped at the
  // words, so they stop at the words where the person put them).
  handWords(items, view.spec.title, "text", spec, s, view.leaderAngle, true);
  // docs/352, docs/353: the grid lines stop short of the words on the drawing (as the section cuts do, docs/250): with
  // an even number of bays the middle grid line ran through the whole length's value ("9,100"); on plans they ran
  // through the room names, the opening marks, the 防 of fire doors and the detectors' symbols. The bubbles' own
  // names are inside their circles, clear of their line. After the marks are placed: an opening's mark does not
  // step aside for a grid line, the line stops at it. docs/355: the level lines too (1FL, 基礎天端...), across
  // sections and elevations: they ran through the boundaries' names, the height dimensions' values ("600",
  // "軒の高さ 6,200") and the other levels' names. A level's own name stands 1 mm over its line, clear of it.
  {
    std::vector<Item> values;
    for (const Item& i : items)
      if (i.kind == Item::Kind::Text && i.pen != Pen::GridLabel && !i.text.empty()) values.push_back(i);
    std::vector<const Item*> words;
    for (const Item& i : values) words.push_back(&i);
    // Lane draftfix (A-5): the lines other than the grid lines stop at the bubbles' names too (with the grid kept to the
    // building, the 延焼ライン 3 m out ran through X1's name). The grid lines keep clear of them as before.
    std::vector<Item> names;
    for (const Item& i : items)
      if (i.kind == Item::Kind::Text && i.pen == Pen::GridLabel && !i.text.empty()) names.push_back(i);
    std::vector<const Item*> wordsAndNames = words;
    for (const Item& i : names) wordsAndNames.push_back(&i);
    std::vector<Item> kept;
    kept.reserve(items.size());
    for (Item& item : items) {
      // docs/357: and the dashed lines (hidden lines, the side parts' boxes): their sides stop at the words too.
      if (item.pen == Pen::Hidden && (item.kind == Item::Kind::Line || item.kind == Item::Kind::Polyline) &&
          item.points.size() >= 2 && !words.empty()) {
        std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> sides;
        for (std::size_t k = 0; k + 1 < item.points.size(); ++k) sides.push_back({item.points[k], item.points[k + 1]});
        if (item.kind == Item::Kind::Polyline && item.closed) sides.push_back({item.points.back(), item.points.front()});
        bool crossed = false;
        std::vector<std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>> pieces;
        for (const auto& [a, c] : sides) {
          pieces.push_back(clearOfText(a, c, words, s, 0.8));
          crossed = crossed || pieces.back().size() != 1 || !pieces.back().front().first.IsEqual(a, 1e-9) ||
                    !pieces.back().front().second.IsEqual(c, 1e-9);
        }
        if (!crossed) {
          kept.push_back(std::move(item));
          continue;
        }
        for (const auto& side : pieces)
          for (const auto& [p, q] : side) {
            Item piece = line(Pen::Hidden, p, q);
            piece.dash = item.dash;  // lane hlast: its own dashes and legend row kept
            piece.legend = item.legend;
            piece.rgb = item.rgb;
            piece.width = item.width;
            kept.push_back(std::move(piece));
          }
        continue;
      }
      // docs/356: and the leaders (notes' lines): one ran through another member's label on the framing elevations.
      // docs/369: and the fire spread lines (延焼ライン): one ran through a smoke detector's 煙 on a plan.
      // Lane draftfix: and an earth floor's pattern (tile joints, hatch), cleared round the words written on it.
      // Lane drawpolish4 (立面図の「道路境界線」、天井伏図の器具の寸法): in the construction set a dimension's line, or one seen,
      // that does run through words stops at them too (a tick or a mark's own stroke is left whole).
      // Lane drawfix4: a dimension's line in every drawing of every set (one rule; one seen only in the construction set).
      if ((item.pen == Pen::Dimension || ((view.spec.workInFull || view.spec.forWork) && item.pen == Pen::Visible)) &&
          item.kind == Item::Kind::Line && item.points.size() == 2 && item.points[0].Distance(item.points[1]) > 3.0 * s) {
        const auto through = clearOfText(item.points[0], item.points[1], words, s, -0.2);
        if (through.size() != 1 || !through.front().first.IsEqual(item.points[0], 1e-9) || !through.front().second.IsEqual(item.points[1], 1e-9)) {
          for (const auto& [p, q] : clearOfText(item.points[0], item.points[1], words, s, 0.3)) {
            Item piece = item;
            piece.points = {p, q};
            kept.push_back(std::move(piece));
          }
          continue;
        }
      }
      const bool stopping = item.pen == Pen::Grid || item.pen == Pen::Level || item.pen == Pen::Text ||
                            item.pen == Pen::FireLimit3 || item.pen == Pen::FireLimit5 || isFloorPattern(item) || isUnderlay(item);
      // docs/lanes/gfix.md (例題G 2): an open polyline in those pens (the 本管 of the site's drainage, drawn as the centre
      // lines are) stops short of the words too, piece by piece: one ran through a road's width "4,000".
      // Lane draftfix (A-5): and a closed one of the fire spread lines (the 延焼ライン round the building), and those stop at
      // the bubbles' names as well.
      const bool fire = item.pen == Pen::FireLimit3 || item.pen == Pen::FireLimit5;
      const std::vector<const Item*>& stopAt = item.pen == Pen::Grid ? words : wordsAndNames;
      if (stopping && item.kind == Item::Kind::Polyline && (!item.closed || fire) && item.points.size() >= 2 && !stopAt.empty()) {
        std::vector<std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>> pieces;
        bool crossed = false;
        std::vector<gp_Pnt2d> pts = item.points;
        if (item.closed) pts.push_back(pts.front());
        for (std::size_t k = 0; k + 1 < pts.size(); ++k) {
          pieces.push_back(clearOfText(pts[k], pts[k + 1], stopAt, s, 0.8));
          crossed = crossed || pieces.back().size() != 1 || !pieces.back().front().first.IsEqual(pts[k], 1e-9) ||
                    !pieces.back().front().second.IsEqual(pts[k + 1], 1e-9);
        }
        if (!crossed) {
          kept.push_back(std::move(item));
          continue;
        }
        for (const auto& side : pieces)
          for (const auto& [p, q] : side) {
            Item piece = line(item.pen, p, q);
            piece.dash = item.dash;
            piece.legend = item.legend;
            piece.rgb = item.rgb;
            piece.width = item.width;
            kept.push_back(std::move(piece));
          }
        continue;
      }
      if (item.kind != Item::Kind::Line || !stopping || item.points.size() != 2 || stopAt.empty()) {
        kept.push_back(std::move(item));
        continue;
      }
      const Pen pen = item.pen;
      if (pen == Pen::Text) {
        // A leader keeps its own label: the word it ends at (its anchor at the leader's end) is not stopped at.
        std::vector<const Item*> others;
        for (const Item* w : words)
          if (!w->points.front().IsEqual(item.points[0], 1e-6) && !w->points.front().IsEqual(item.points[1], 1e-6))
            others.push_back(w);
        for (const auto& [p, q] : clearOfText(item.points[0], item.points[1], others, s, 0.8)) {
          Item piece = line(pen, p, q);
          piece.byHand = item.byHand;  // lane f6: a leader to a word put by hand stays marked so
          kept.push_back(std::move(piece));
        }
        continue;
      }
      for (const auto& [p, q] : clearOfText(item.points[0], item.points[1], stopAt, s, 0.8)) {
        Item piece = line(pen, p, q);
        piece.dash = item.dash;  // lane nobori3: its own dashes and legend row kept (the 登り梁's ridge line)
        piece.legend = item.legend;
        piece.rgb = item.rgb;
        piece.width = item.width;
        piece.byHand = item.byHand;  // lane f6
        kept.push_back(std::move(piece));
      }
    }
    items = std::move(kept);
  }
  // docs/341: the height limits' slant lines stop short of the words they would run through (the height dimensions'
  // values, the level names, the limits' own names), as the section cuts do (docs/250): a slant drawn through
  // "最高の高さ 7,764" made the figure hard to read.
  {
    // Copies: the items are moved into `kept` below, which would empty the words the pointers see.
    std::vector<Item> wordItems;
    for (const Item& i : items)
      if (i.kind == Item::Kind::Text && i.pen != Pen::HeightLimit && i.pen != Pen::HeightReview) wordItems.push_back(i);
    std::vector<const Item*> words;
    for (const Item& i : wordItems) words.push_back(&i);
    std::vector<Item> kept;
    kept.reserve(items.size());
    for (Item& item : items) {
      if (item.kind != Item::Kind::Line || item.points.size() != 2 || (item.pen != Pen::HeightLimit && item.pen != Pen::HeightReview)) {
        kept.push_back(std::move(item));
        continue;
      }
      for (const auto& [p, q] : clearOfText(item.points[0], item.points[1], words, s, 0.8)) {
        Item piece = item;
        piece.points = {p, q};
        kept.push_back(std::move(piece));
      }
    }
    items = std::move(kept);
  }
  Box all;
  for (const Item& i : items) layoutExtentOf(i, s, all);  // lane f6: not by what was moved by hand
  if (all.empty())
    for (const Item& i : items) extentOf(i, s, all);
  if (spec.compactDiagram && spec.north && !view.notToScale && (view.spec.kind == ViewKind::Plan || view.spec.kind == ViewKind::SitePlan)) {
    appendNorthMark(items, gp_Pnt2d(all.x1 + 10 * s, all.y1 - 8 * s), s, view.trueNorth);
    // A scale bar remains correct when the diagram is resized in another document.
    const double metres = 0.025 * s;
    const double decade = std::pow(10.0, std::floor(std::log10(metres)));
    const double normalized = metres / decade;
    const double nice = decade * (normalized >= 5.0 ? 5.0 : normalized >= 2.0 ? 2.0 : 1.0);
    const double x = all.x0, y = all.y0 - 6 * s, end = x + nice * 1000.0;
    items.push_back(line(Pen::Visible, gp_Pnt2d(x, y), gp_Pnt2d(end, y)));
    for (double at : {x, (x + end) / 2.0, end})
      items.push_back(line(Pen::Visible, gp_Pnt2d(at, y - s), gp_Pnt2d(at, y + s)));
    char metresText[32];
    std::snprintf(metresText, sizeof metresText, "%g m", nice);
    items.push_back(text(Pen::Text, gp_Pnt2d(end + 2 * s, y), metresText, 2.7, 0, 1));
    for (const Item& i : items) extentOf(i, s, all);
  }
  // Lane hlast (例題H の 3 回目の比べ 見13): the notes of this sheet (the view's, and the margin's words written as keys).
  std::vector<std::string> sheetNotes = view.calculationNotes;
  static const std::vector<int> kSiteNoteColumns{30, 32, 34, 37, 40, 44};  // lane auditfix1: characters a line, a site plan's notes
  // Lane hlast (見13): on a fixed paper, when the drawing does not fit only because of the long words laid in the margin's
  // column (an elevation's 「北 フェンス 塀（既存CB＋新設フェンス…）」 put the east and west elevations at 1:150 while the
  // south and north stayed at 1:100), those words are written there as a key 「注1」 and in full among the notes above the
  // drawing: the scale is the drawing's own, the same on every elevation the building fits at.
  if (spec.paper != "auto" && spec.frame && !spec.compactDiagram) {
    const Paper* fixed = nullptr;
    for (const Paper& p : kPapers)
      if (spec.paper == p.name) fixed = &p;
    const auto fitsOn = [&](const Box& b, std::size_t noteLines) {
      if (!fixed || b.empty()) return true;
      const double w = (b.x1 - b.x0) / s, h = (b.y1 - b.y0) / s + 9.0;
      // Lane look3: a site plan has its notes in the column on its right (below): its room is the paper less that column,
      // under no notes. Measured against the whole width, its long words were kept written out and put it a scale or two
      // smaller (例題F at 1:300, 例題H at 1:200, each half empty).
      if (view.spec.kind == ViewKind::SitePlan && !sheetNotes.empty()) {
        return std::any_of(kSiteNoteColumns.begin(), kSiteNoteColumns.end(), [&](int chars) {
          double column = 0.0;
          const auto lines = numberedNotes(sheetNotes, chars);
          for (const std::string& l : lines) column = std::max(column, textWidth(l, view.noteTextHeight));
          return w <= fixed->w - kMargin - kLeftMargin - 2 * kPad - (column * 1.1 + 4 + 6) &&
                 h <= fixed->h - kMargin - (kMargin + kTitleH + 4) - 2 * kPad &&
                 lines.size() * 4.0 + 3 <= fixed->h - 2 * kMargin - kTitleH - 4;
        });
      }
      return w <= fixed->w - kMargin - kLeftMargin - 2 * kPad &&
             h <= fixed->h - kMargin - (kMargin + kTitleH + 4) - noteLines * 4.0 - 2 * kPad;
    };
    const auto lineCount = [&](const std::vector<std::string>& notes) {
      std::size_t n = 0;  // lane look1: the numbers are outside the lines' length (wrapped below)
      for (const auto& note : notes) n += 1 + static_cast<std::size_t>(textWidth(note, view.noteTextHeight) / (90 * view.noteTextHeight * 0.95));
      return n;
    };
    Box core;
    bool anyAside = false;
    for (const Item& i : items) {
      if (i.aside) anyAside = true;
      else extentOf(i, s, core);
    }
    if (anyAside && !fitsOn(all, lineCount(sheetNotes)) && fitsOn(core, lineCount(sheetNotes) + 2)) {
      // The longest first, one at a time, until it fits (the short ones, ★H 963, stay written out).
      std::vector<std::size_t> longest;
      for (std::size_t k = 0; k < items.size(); ++k)
        if (items[k].aside && items[k].kind == Item::Kind::Text && textWidth(items[k].text, items[k].height) >= 8.0) longest.push_back(k);
      std::stable_sort(longest.begin(), longest.end(), [&](std::size_t a, std::size_t b) {
        return textWidth(items[a].text, items[a].height) > textWidth(items[b].text, items[b].height);
      });
      // Lane look1: after the sheet's own notes, which are numbered 注1, 注2 ... (wrapped below), so the keys go on from them.
      int key = static_cast<int>(sheetNotes.size());
      for (const std::size_t k : longest) {
        const std::string mark = "注" + std::to_string(++key);
        sheetNotes.push_back(mark + "：" + items[k].text);
        items[k].text = mark;
        all = Box{};
        for (const Item& i : items) extentOf(i, s, all);
        if (fitsOn(all, lineCount(sheetNotes))) break;
      }
    }
  }
  // The drawing's caption below it.
  const std::string title = view.spec.title.empty() ? spec.title.drawing : view.spec.title;
  char scaleText[32];
  std::snprintf(scaleText, sizeof scaleText, view.notToScale ? "縮尺なし" : "S=1:%g", s);
  if (view.secondScale > 0) std::snprintf(scaleText, sizeof scaleText, "S=1:%g・1:%g", s, view.secondScale);  // lane partshape1
  const double captionGap = 9.0 * s;
  const std::string caption = spec.compactDiagram ? title
      : title.empty() ? std::string(scaleText) : title + "  " + scaleText;
  const double captionW = textWidth(caption, 5.0) * s;
  const double width = std::max(all.x1 - all.x0, captionW);
  const double height = all.y1 - all.y0 + captionGap;

  // The paper: the smallest that holds it (paper mm = real / scale).
  const bool frame = spec.frame;
  const auto wrapped = [&](int perLine) { return numberedNotes(sheetNotes, perLine); };  // lane look1
  std::vector<std::string> calculationLines = wrapped(90);
  // Lane hfinish (docs/406 その 11 の 1): on a fixed paper, a drawing that does not fit under its notes may have them in a
  // column on the right instead (from the top down to the title block): example H's site plan's 22 lines of notes took a
  // third of an A3's height and put it at 1:300.
  double besideW = 0.0;
  bool overTitle = false;  // lane refbuild1 (ViewSpec::besideTitle): the notes, the north mark and the legend over the title block
  // Lane drawmarks (§12): a key plan's width (and the north mark's beside it) kept clear at the right of the drawing area.
  double keyPlanW = 0.0;
  // Lane workset4: a plan's key plan (and the north mark) under the notes of the column on the right, when the notes are there
  // (paper mm down from the last line; 0: not there). Kept clear beside the column too, a part of a plan had 190 mm of an A3
  // left for it and was cut once more (例題H の基礎・土台伏図: three sheets, each half empty).
  double keyUnderNotes = 0.0, keyPlanH = 0.0;
  // Lane workdraw1: a section's key plan is put in the corner beside the roof when that is free (no width kept for it).
  Box sectionKey;
  if (frame && !spec.compactDiagram && !view.keyPlan.empty()) {
    Box kp;
    for (const Item& i : view.keyPlan) extentOf(i, 1.0, kp);
    if (view.spec.kind == ViewKind::Section) sectionKey = kp;
    else if (!kp.empty()) keyPlanW = kp.x1 - kp.x0 + 30.0, keyPlanH = std::max(24.0, kp.y1 - kp.y0 + 6.0);
  }
  auto areaOf = [&](const Paper& p, double& x0, double& y0, double& x1, double& y1) {
    x0 = frame ? kLeftMargin : kMargin;
    x1 = p.w - kMargin - (besideW > 0 ? besideW + (overTitle ? 2 : 6) : 0.0) - (keyUnderNotes > 0 ? 0.0 : keyPlanW);
    y0 = frame && !overTitle ? kMargin + kTitleH + 4 : kMargin;
    y1 = p.h - kMargin - (besideW > 0 ? 0.0 : calculationLines.size() * 4.0);
  };
  // Lane workdraw1: how far the drawing is moved on the paper so the section's key plan's corner is free: centred, else to the
  // left, down; nullopt: no place.
  const auto besideKeyPlan = [&](const Paper& p) -> std::optional<gp_Vec2d> {
    double x0, y0, x1, y1;
    areaOf(p, x0, y0, x1, y1);
    const Box key{(x1 - 2 + sectionKey.x0 - 3) * s, (y1 - 2 + sectionKey.y0 - 3) * s, (x1 + 2) * s, (y1 + 2) * s};
    const double cx = (x0 + x1) / 2 * s - (all.x0 + all.x1) / 2, cy = (y0 + y1) / 2 * s - (all.y0 - captionGap + all.y1) / 2;
    const double left = std::min(cx, (x0 + kPad) * s - all.x0), down = std::min(cy, (y0 + kPad) * s - (all.y0 - captionGap));
    for (const double fx : {0.0, 0.5, 1.0})
      for (const double fy : {0.0, 0.5, 1.0}) {
        const gp_Vec2d move(cx + (left - cx) * fx, cy + (down - cy) * fy);
        const Box at{key.x0 - move.X(), key.y0 - move.Y(), key.x1 - move.X(), key.y1 - move.Y()};
        const auto crosses = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {  // the segment, any part of it in the corner
          double t0 = 0.0, t1 = 1.0;
          for (const auto& [from, step, lo, hi] : {std::make_tuple(a.X(), b.X() - a.X(), at.x0, at.x1), std::make_tuple(a.Y(), b.Y() - a.Y(), at.y0, at.y1)}) {
            if (std::abs(step) < 1e-9) {
              if (from < lo || from > hi) return false;
              continue;
            }
            t0 = std::max(t0, std::min((lo - from) / step, (hi - from) / step)), t1 = std::min(t1, std::max((lo - from) / step, (hi - from) / step));
          }
          return t0 <= t1;
        };
        const bool taken = std::any_of(items.begin(), items.end(), [&](const Item& i) {
          if (i.kind == Item::Kind::Line || i.kind == Item::Kind::Polyline || i.kind == Item::Kind::Fill) {
            for (std::size_t k = 0; k + 1 < i.points.size(); ++k)
              if (crosses(i.points[k], i.points[k + 1])) return true;
            return i.closed && i.points.size() > 2 && crosses(i.points.back(), i.points.front());
          }
          Box b;
          extentOf(i, s, b);
          return !b.empty() && b.x0 < at.x1 && b.x1 > at.x0 && b.y0 < at.y1 && b.y1 > at.y0;
        });
        if (!taken) return move;
      }
    return std::nullopt;
  };
  const Paper* paper = nullptr;
  Sheet sheet;
  if (crowded) sheet.notes.push_back("部材符号が混み合っています。縮尺・タグ・符号の表示を調整します");
  sheet.scale = s;
  sheet.notToScale = view.notToScale, sheet.secondScale = view.secondScale;  // lane sheets3 (N-8), partshape1
  sheet.leftOutWords = view.leftOutWords, sheet.asideNotes = view.asideNotes;  // lane oneanswer1
  for (const Paper& p : kPapers) {
    if (spec.paper != "auto" && spec.paper != p.name) continue;
    double x0, y0, x1, y1;
    areaOf(p, x0, y0, x1, y1);
    bool fits = width / s <= x1 - x0 - 2 * kPad && height / s <= y1 - y0 - 2 * kPad;
    // docs/439 (lane hdraw): every drawing with notes, not the site plan only (a plan, a bracing plan with its side parts'
    // lines kept its scale only by going smaller).
    // Lane draftfix2 (製図レビュー A-8, 製図の慣行): a site plan's notes always in that column (at the right, from the top down to
    // the title block), on every site plan alike: they were above the drawing on one and beside it on another, and above
    // it they took the height the site needs to be drawn large.
    const bool sideColumn = view.spec.kind == ViewKind::SitePlan;
    if ((!fits || sideColumn) && spec.paper != "auto" && frame && !spec.compactDiagram && !calculationLines.empty()) {
      // Lane draftfix2 (A-8): a site plan's column narrower (30 characters), so the site is drawn a scale larger.
      // Lane submitset (drawcheck §9-1, 例題H の 1FL 平面図): a drawing too wide for the column of 44 characters tries the
      // column of 30 before its scale is made smaller (the plans of one set keep one scale).
      // Lanes auditfix1, drawpolish1: a site plan's notes too long for the narrow column (例題H: 56 lines) take a wider one where the paper has
      // the room, not a smaller site.
      const std::vector<int> widths = sideColumn ? kSiteNoteColumns : std::vector<int>{44, 30};
      bool placed = false;
      const auto place = [&](int chars, bool anyway) {
        std::vector<std::string> lines = wrapped(chars);
        double w = 0.0;
        for (const std::string& l : lines) w = std::max(w, textWidth(l, view.noteTextHeight));  // lane draftfix2
        const double free = p.h - 2 * kMargin - kTitleH - 4 - lines.size() * 4.0 - 3;
        const bool room = free >= 0;
        const double saved = besideW;
        besideW = w * 1.1 + 4;  // the estimate runs short of what the PDF writes (half-width figures)
        keyUnderNotes = keyPlanW > 0 && free >= keyPlanH && besideW >= keyPlanW ? keyPlanH : 0.0;  // lane workset4
        double bx0, by0, bx1, by1;
        areaOf(p, bx0, by0, bx1, by1);
        const bool fitsBeside = width / s <= bx1 - bx0 - 2 * kPad && height / s <= by1 - by0 - 2 * kPad;
        if (room && (fitsBeside || anyway)) {
          calculationLines = std::move(lines);
          fits = fitsBeside;
          return true;
        }
        besideW = saved, keyUnderNotes = 0.0;
        return false;
      };
      for (const int chars : widths) {
        placed = place(chars, false);
        if (placed) break;
      }
      if (!placed && sideColumn)  // a site plan: the column, the scale made smaller when it does not fit
        for (const int chars : widths)
          if (place(chars, true)) break;
    }
    if (!fits && view.spec.besideTitle && spec.paper != "auto" && frame && !spec.compactDiagram && sectionKey.empty()) {
      const std::vector<std::string> lines = wrapped(44);
      const double saved = besideW;
      overTitle = true;
      besideW = kTitleW - 2;
      keyUnderNotes = keyPlanW > 0 ? keyPlanH : 0.0;  // lane workset4
      std::vector<Item> probe = items;
      appendLegend(probe, &p, s, {}, view.symbols, false, view.symbolSizes, true);
      Box legend;
      for (std::size_t k = items.size(); k < probe.size(); ++k) extentOf(probe[k], s, legend);
      const double legendTop = legend.empty() ? kMargin + kTitleH + 3 : legend.y1 / s;
      double bx0, by0, bx1, by1;
      areaOf(p, bx0, by0, bx1, by1);
      constexpr double kBeside = 4.0;  // around the drawing (paper mm): the frame and the column's edge are clear of it
      fits = width / s <= bx1 - bx0 - 2 * kBeside && height / s <= by1 - by0 - 2 * kBeside &&
             p.h - kMargin - lines.size() * 4.0 - 3 - std::max(24.0, keyUnderNotes) >= legendTop + 12.0;  // the north mark, and the plan's word over the legend
      if (fits) calculationLines = lines;
      else besideW = saved, overTitle = false, keyUnderNotes = 0.0;
    }
    if (fits && !sectionKey.empty()) fits = besideKeyPlan(p).has_value();  // lane workdraw1
    if (spec.paper != "auto" || fits) {
      paper = &p;
      if (!fits) {
        sheet.notes.push_back(std::string("The drawing does not fit on ") + p.name + " at this scale");
        sheet.overflows = true;
      }
      break;
    }
  }
  if (!paper) {
    if (spec.paper != "auto") return R::failure("Unknown paper '" + spec.paper + "' (A4, A3, A2, A1 or auto)");
    paper = &kPapers[3];
    sheet.notes.push_back("The drawing does not fit on A1 at this scale: choose a smaller scale");
  }
  sheet.paper = paper->name;
  sheet.paperWidth = paper->w;
  sheet.paperHeight = paper->h;
  sheet.title = title;
  double ax0, ay0, ax1, ay1;
  areaOf(*paper, ax0, ay0, ax1, ay1);
  // Centre the drawing (with its caption) in the area.
  const double cx = (ax0 + ax1) / 2 * s, cy = (ay0 + ay1) / 2 * s;
  double dx = cx - (all.x0 + all.x1) / 2;
  double dy = cy - (all.y0 - captionGap + all.y1) / 2;
  double captionX = (all.x0 + all.x1) / 2;
  // Lane look3 (docs/lanes/look3.md): an elevation and a site plan with the drawing itself in the middle, not the drawing
  // with its words (a long word on one side put the building off to the other), as far as every word stays in the frame;
  // the caption under the drawing.
  if (frame && !spec.compactDiagram && (view.spec.kind == ViewKind::Elevation || view.spec.kind == ViewKind::SitePlan)) {
    Box drawing;
    for (const Item& i : items)
      if (i.kind != Item::Kind::Text && i.pen != Pen::Text && i.pen != Pen::Level && i.pen != Pen::HeightLimit && i.pen != Pen::HeightReview)
        layoutExtentOf(i, s, drawing);
    if (!drawing.empty()) {
      const auto towards = [](double wanted, double lo, double hi, double otherwise) {
        return lo <= hi ? std::clamp(wanted, lo, hi) : otherwise;
      };
      dx = towards(cx - (drawing.x0 + drawing.x1) / 2, (ax0 + kPad) * s - all.x0, (ax1 - kPad) * s - all.x1, dx);
      dy = towards(cy - (drawing.y0 - captionGap + drawing.y1) / 2, (ay0 + kPad) * s - (all.y0 - captionGap), (ay1 - kPad) * s - all.y1, dy);
      captionX = std::clamp((drawing.x0 + drawing.x1) / 2, std::min(cx - dx, (ax0 + kPad) * s + captionW / 2 - dx),
                            std::max(cx - dx, (ax1 - kPad) * s - captionW / 2 - dx));
    }
  }
  if (!sectionKey.empty())  // lane workdraw1
    if (const auto move = besideKeyPlan(*paper)) dx = move->X(), dy = move->Y();
  for (Item& i : items) translate(i, dx, dy);
  (void)width;
  items.push_back(text(Pen::Text, gp_Pnt2d(captionX + dx, all.y0 + dy - captionGap / 2), caption, 5.0, 1, 1));
  // Lane f6: the drawing is moved on its paper by its caption (kind "view"); on a paper of its own, here; put on a
  // paper with tables or other drawings, there (layoutSheetWithTables, combineSheets).
  items.back().labelKey = viewKey(title);
  items.back().labelAnchor = items.back().points.front();
  if (frame) moveViewByHand(items, 0, items.size(), spec, s);
  const std::size_t drawingEnd = items.size();  // lane draftfix2: the drawing and its caption

  auto P = [&](double x, double y) { return gp_Pnt2d(x * s, y * s); };  // paper mm -> sheet
  for (std::size_t i = 0; i < calculationLines.size(); ++i)
    items.push_back(text(Pen::Text,
                         spec.compactDiagram
                             ? gp_Pnt2d(std::min(kLeftMargin * s + 6 * s, all.x0 + dx), all.y1 + dy + (calculationLines.size() - i + 1) * 4.0 * s)
                             : besideW > 0 ? P(paper->w - kMargin - besideW, paper->h - kMargin - 3 - i * 4.0)  // lane hfinish
                                           : P(kLeftMargin + 2, paper->h - kMargin - 3 - i * 4.0),
                         calculationLines[i], spec.compactDiagram ? 2.8 : view.noteTextHeight, 0, 0));  // lane hdraw
  if (!spec.compactDiagram && spec.north && !view.notToScale && (view.spec.kind == ViewKind::Plan || view.spec.kind == ViewKind::SitePlan)) {
    appendNorthMark(items, overTitle || keyUnderNotes > 0 ? P(paper->w - kMargin - 15, paper->h - kMargin - 3 - calculationLines.size() * 4.0 - 14)
                                     : P(ax1 + keyPlanW - 15, ay1 - 16), s, view.trueNorth);
  }
  // Lane drawmarks (§12): the key plan, its top right corner left of the north mark, below the notes. Lane workdraw1: a
  // section's (no north mark) in the corner itself.
  if (keyPlanW > 0 || !sectionKey.empty())
    for (Item i : view.keyPlan) {
      const auto place = [&](gp_Pnt2d& q) {
        q = keyUnderNotes > 0 ? P(paper->w - kMargin - 30 + q.X(), paper->h - kMargin - 3 - calculationLines.size() * 4.0 + q.Y())  // lane workset4
            : sectionKey.empty() ? P(ax1 + keyPlanW - 28 + q.X(), ay1 - 6 + q.Y()) : P(ax1 - 2 + q.X(), ay1 - 2 + q.Y());
      };
      for (gp_Pnt2d& q : i.points) place(q);
      place(i.centre);
      items.push_back(std::move(i));
    }
  sheet.hatchPatterns = view.hatchPatterns;  // docs/326
  sheet.symbols = view.symbols;              // docs/327
  sheet.symbolSizes = view.symbolSizes;      // lane symscale
  const std::size_t legendFirst = items.size();  // lane draftfix2
  const bool detail = doc::planDetail(view.spec);  // lane plandetail: read as a plan too
  // Lane ceiling1: the 天井伏図 is read as a plan (every mark and line of it in the legend), not as a framing plan.
  const bool framing = !view.spec.framingPreset.empty() && view.spec.framingPreset != doc::kCeilingPlanPreset && view.spec.framingPreset != doc::kRoofPlanPreset && !doc::exteriorPlan(view.spec) && !detail;
  if (frame && !spec.compactDiagram && !framing)
    appendLegend(items, paper, s, view.hatchPatterns, view.symbols, true, view.symbolSizes);
  if (view.spec.plainWay)  // lane plainelev1: what is open of the bars is for the designer's list, not for the legend
    for (std::size_t i = legendFirst; i < items.size(); ++i)
      if (const std::size_t at = items[i].text.find("（配筋は未入力）"); at != std::string::npos) {
        addLeftOut(sheet.asideNotes, {items[i].text});
        items[i].text.erase(at, std::string("（配筋は未入力）").size());
      }
  if (detail::detailPaper(view.spec.title))  // lane plainframe1: the paper's word; the input's is the check's
    for (std::size_t k = legendFirst; k < items.size(); ++k)
      if (const auto at = items[k].text.find("配筋は未入力"); at != std::string::npos) items[k].text.replace(at, std::string("配筋は未入力").size(), "配筋は未定");
  // docs/364: a framing plan names only its marks (the bolts and joints of the 基礎・土台伏図), above its notes.
  if (frame && !spec.compactDiagram && framing &&
      (view.symbols.count("anchor_bolt") || view.symbols.count("sill_joint") || view.symbols.count("foundation_pile") || view.symbols.count("floor_post") ||
       view.symbols.count("member_joint") || view.symbols.count("floor_plan_sill") ||  // lane floorfound
       framingMarks(view.symbols) ||  // lane structdraw (A-5)
       view.symbols.count("sloped_beam"))) {  // lane nobori3: the 登り梁's ridge line and fall arrows
    appendLegend(items, paper, s, {}, view.symbols, false, view.symbolSizes, overTitle);
  }
  if (frame && !spec.compactDiagram) liftOverLegend(items, drawingEnd, legendFirst, paper, s, view.spec.mep && view.spec.workInFull ? 0.5 : 2.0);  // lane draftfix2
  if (frame && !spec.compactDiagram && view.spec.mep && view.spec.workInFull) captionBesideLegend(items, drawingEnd - 1, legendFirst, paper, s);  // lane sitefix2
  if (frame) frameAndTitle(items, paper, spec, title, s, !view.notToScale, view.secondScale);
  // Lane plainframe1: the stamp 「概略検討用／断面・接合未照査」 is not on the paper of any set; the control sheet and the check have it.
  if (framing && !view.symbols.count("foundation_pile") && !spec.compactDiagram) addLeftOut(sheet.leftOutWords, {"概略検討用／断面・接合未照査"});
  finishWords(items, title, "note", spec, s);  // lane f6
  sheet.items = std::move(items);
  return sheet;
}

}  // namespace sbr::draw

namespace sbr::draw {

namespace {
constexpr double kTextH = 3.0, kRowH = 7.0, kCellPad = 2.0, kTableTitleH = 10.0, kNoteH = 5.0;

// Lane readfix: a cell of several lines (broken by wrapCells) makes its row as high as they need.
double rowHeight(const std::vector<std::string>& cells) {
  int lines = 1;
  for (const std::string& c : cells) lines = std::max(lines, lineCount(c));
  return kRowH + (lines - 1) * kLineStep * kTextH;
}
// A table's column widths (paper mm) and the room it takes (with its title and notes).
struct TableSize {
  std::vector<double> widths;
  std::vector<double> heights;  // the heading's, then each row's
  double tableW = 0, w = 0, h = 0;
};
TableSize tableSize(const Table& table) {
  TableSize out;
  out.widths.assign(table.headers.size(), 0.0);
  auto widen = [&](const std::vector<std::string>& cells) {
    for (std::size_t c = 0; c < out.widths.size() && c < cells.size(); ++c)
      out.widths[c] = std::max(out.widths[c], textWidth(cells[c], kTextH) + 2 * kCellPad);
  };
  widen(table.headers);
  for (const auto& row : table.rows) widen(row);
  for (double w : out.widths) out.tableW += w;
  double noteW = 0;
  for (const std::string& n : table.notes) noteW = std::max(noteW, textWidth(n, 2.5));
  out.w = std::max(out.tableW, noteW);
  out.heights.push_back(rowHeight(table.headers));
  for (const auto& row : table.rows) out.heights.push_back(rowHeight(row));
  out.h = kTableTitleH + kNoteH * table.notes.size();
  for (double h : out.heights) out.h += h;
  return out;
}

// docs/378: a table's notes wrapped to the wider of its grid and 250 mm on paper, so a long note (a basis, a
// source) does not make the sheet wider than the table needs.
std::vector<std::string> wrapText(const std::string& text, double width, double height) {
  std::vector<std::string> lines;
  std::string line;
  std::size_t i = 0;
  while (i < text.size()) {
    std::size_t n = 1;
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if (c >= 0xF0) n = 4;
    else if (c >= 0xE0) n = 3;
    else if (c >= 0xC0) n = 2;
    const std::string ch = text.substr(i, n);
    if (!line.empty() && textWidth(line + ch, height) > width) {
      std::string carry = carryMarks(line, ch, 0);  // lane drawpolish2
      if (carry.empty()) carry = carryWord(line, static_cast<unsigned char>(ch[0]));  // lane hdraw
      lines.push_back(line);
      line = std::move(carry);
    }
    line += ch;
    i += n;
  }
  if (!line.empty() || lines.empty()) lines.push_back(line);
  return lines;
}
// Lane readfix: a cell's lines: as wrapText, a line ending at a break of the sentence when one is near.
std::vector<std::string> wrapCell(const std::string& text, double width) {
  std::vector<std::string> lines;
  std::string line;
  for (std::size_t i = 0; i < text.size();) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    const std::size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    const std::string ch = text.substr(i, n);
    if (!line.empty() && textWidth(line + ch, kTextH) > width) {
      // No line starts with a mark that closes what is before it (。、）」).
      static const char* const closing[] = {"。", "、", "）", "」", "・", "，"};
      // A short bracket is not cut in two (「（A-131）」).
      const std::string opening = "（";
      if (const auto at = line.rfind(opening); at != std::string::npos && at > 0 && line.find("）", at) == std::string::npos) {
        std::size_t chars = 0;
        for (std::size_t k = at; k < line.size(); ++k) chars += (static_cast<unsigned char>(line[k]) & 0xC0) != 0x80;
        if (chars <= 8 && text.compare(i - (line.size() - at), line.size() - at, line, at) == 0) {
          std::string carry = line.substr(at);
          line.erase(at);
          carry = carryWord(line, 'a') + carry;  // the word it is of (「X6（Y1〜Y9）」)
          lines.push_back(line);
          line = std::move(carry) + ch;
          i += n;
          continue;
        }
      }
      const bool closes = std::any_of(std::begin(closing), std::end(closing), [&](const char* k) { return ch == k; });
      std::string carry = closes ? std::string() : carryWord(line, c);
      if (const std::string sign = "="; !carry.empty() && line.size() > 1 && line.back() == '=') {  // 「U=1.78」
        line.pop_back();
        carry = carryWord(line, 'a') + sign + carry;
      }
      if (closes) {
        // (the character before it goes on with it, and the closing marks before that: 「…）」 + 「）」)
        for (std::size_t at = line.size(); at > 1;) {
          std::size_t start = at - 1;
          while (start > 0 && (static_cast<unsigned char>(line[start]) & 0xC0) == 0x80) --start;
          const std::string last = line.substr(start, at - start);
          if (start == 0) break;
          at = start;
          if (std::any_of(std::begin(closing), std::end(closing), [&](const char* k) { return last == k; })) continue;
          carry = line.substr(at);
          line.erase(at);
          if (halfWidthWord(static_cast<unsigned char>(carry.front()))) carry = carryWord(line, 'a') + carry;  // 「Y3・」
          break;
        }
      } else if (carry.empty()) {
        carry = carryPhrase(line, line.size() / 2);
      }
      lines.push_back(line);
      line = std::move(carry);
    }
    line += ch;
    i += n;
  }
  if (!line.empty() || lines.empty()) lines.push_back(line);
  return lines;
}
// docs/lanes/smallfix.md: `maximum`: never wider than this (a page's room), even when the grid is.
Table withWrappedNotes(const Table& table, double minimum = 250.0, double maximum = 1e300) {
  if (table.notes.empty()) return table;
  Table bare = table;
  bare.notes.clear();
  // Lane drawpolish2: 300 mm at most (120 characters): a line longer than 255 bytes is written in two texts in a DXF, and
  // where the second begins is only as good as the font's widths (例題 E・F・G・H・N の開口部仕様表: the two lay over one another).
  const double width = std::min({std::max(tableSize(bare).tableW, minimum), maximum, 300.0});
  Table out = bare;
  for (const std::string& n : table.notes)
    for (auto& l : wrapText(paperWords(n), width, 2.5)) out.notes.push_back(std::move(l));  // lane hdraw
  return out;
}

// The table drawn with its top left corner at (left, top) on paper (mm), into sheet units.
// docs/392 (U5): `placed`: the person may move the whole table by its title (labelKey kind "table").
void drawTable(const Table& table, const TableSize& size, double left, double top, double s, std::vector<Item>& items,
               const std::map<std::string, gp_Vec2d>& placed = {}) {
  auto P = [&](double x, double y) { return gp_Pnt2d(x * s, y * s); };
  const std::size_t first = items.size();
  const gp_Pnt2d titleAt = P(left, top - kTableTitleH / 2);
  items.push_back(text(Pen::Text, titleAt, table.title, 5.0, 0, 1));
  const double gridTop = top - kTableTitleH;
  const std::size_t lines = table.rows.size() + 1;
  std::vector<double> tops(1, gridTop);  // of the heading, of each row; the last: the grid's bottom
  for (double h : size.heights) tops.push_back(tops.back() - h);
  // Rules: across under the title, under the headings (heavier), under each row; and the columns.
  for (std::size_t r = 0; r <= lines; ++r) {
    const double y = tops[r];
    items.push_back(line(r == 1 ? Pen::Cut : Pen::Visible, P(left, y), P(left + size.tableW, y)));
  }
  double x = left;
  for (std::size_t c = 0; c <= size.widths.size(); ++c) {
    items.push_back(line(Pen::Visible, P(x, gridTop), P(x, tops.back())));
    if (c < size.widths.size()) x += size.widths[c];
  }
  auto row = [&](std::size_t r, const std::vector<std::string>& cells) {
    double cx = left;
    for (std::size_t c = 0; c < size.widths.size(); ++c) {
      if (c < cells.size() && !cells[c].empty())
        items.push_back(text(Pen::Text, P(cx + kCellPad, (tops[r] + tops[r + 1]) / 2), cells[c], kTextH, 0, 1));
      cx += size.widths[c];
    }
  };
  row(0, table.headers);
  for (std::size_t r = 0; r < table.rows.size(); ++r) row(r + 1, table.rows[r]);
  for (std::size_t n = 0; n < table.notes.size(); ++n)
    items.push_back(text(Pen::Text, P(left, tops.back() - kNoteH * (n + 0.8)), table.notes[n], 2.5, 0, 1));
  movableGroup(items, first, items.size(), first, labelKey(table.title, "table", table.title, titleAt), titleAt, placed, s);
}
}  // namespace

// Lane refbuild1: between two columns of one table (paper mm), and what a continued column's title ends in.
constexpr double kColumnGap = 6.0;
static const std::string kContinued = "（つづき）";

Result<Sheet> tableSheet(const Table& given, const SheetSpec& spec) { return tablesSheet({given}, spec); }

Result<Sheet> tablesSheet(const std::vector<Table>& given, const SheetSpec& spec) {
  using R = Result<Sheet>;
  const double s = spec.scale;
  if (!(s > 0) || !std::isfinite(s)) return R::failure("The scale must be positive");
  constexpr double kBetween = 10.0;  // mm between two tables
  std::vector<Table> tables;
  std::vector<TableSize> sizes;
  std::string title;
  double needW = 0.0, needH = 0.0;
  const auto measure = [&](bool wrapNotes) {
    tables.clear(), sizes.clear();
    needW = needH = 0.0;
    for (const Table& t : given) {
      tables.push_back(wrapNotes ? withWrappedNotes(t) : t);
      sizes.push_back(tableSize(tables.back()));
      needW = std::max(needW, sizes.back().w);
      needH += sizes.back().h + (sizes.size() > 1 ? kBetween : 0.0);
    }
  };
  measure(true);
  if (tables.empty()) return R::failure("The table has no columns");
  for (const Table& t : tables) {
    if (t.headers.empty()) return R::failure("The table has no columns");
    title += (title.empty() ? "" : "・") + t.title;
  }
  // Lane refbuild1: the columns of one table (fitTableColumns) next to each other.
  const bool columns = tables.size() > 1 && std::all_of(tables.begin() + 1, tables.end(), [&](const Table& t) {
    return t.headers == tables.front().headers && t.title.size() > kContinued.size() &&
           t.title.compare(t.title.size() - kContinued.size(), kContinued.size(), kContinued) == 0; });
  if (columns) {
    title = tables.front().title;
    needW = kColumnGap * static_cast<double>(tables.size() - 1), needH = 0.0;
    for (const TableSize& size : sizes) needW += size.w, needH = std::max(needH, size.h);
  }
  // The paper: the smallest that holds it inside the frame, above the title block.
  Sheet sheet;
  sheet.scale = s;
  for (const Table& t : given) addLeftOut(sheet.leftOutWords, t.leftOutWords), addLeftOut(sheet.asideNotes, t.asideNotes);  // lane oneanswer1
  const Paper* paper = nullptr;
  auto area = [&](const Paper& p, double& x0, double& y0, double& x1, double& y1) {
    x0 = spec.frame ? kLeftMargin : kMargin;
    x1 = p.w - kMargin;
    y0 = spec.frame ? kMargin + kTitleH + 4 : kMargin;
    y1 = p.h - kMargin;
  };
  for (const Paper& p : kPapers) {
    if (spec.paper != "auto" && spec.paper != p.name) continue;
    double x0, y0, x1, y1;
    area(p, x0, y0, x1, y1);
    // Lane drawfix2 (例題H 高さの一覧・床の見切りの表: a half empty sheet each): several one under the other that stay left of the
    // title block go down beside it.
    const bool besideTitle = spec.frame && tables.size() > 1 && !columns && needW <= x1 - kTitleW - 4 - x0 - kPad;
    const auto fitting = [&] { return needW <= x1 - x0 - 2 * kPad && needH <= y1 - (besideTitle ? kMargin : y0) - 2 * kPad; };
    bool fits = fitting();
    // Lane examplefix4 (例題N, 仕様表（4/4）・耐力壁仕様一覧): the notes were in lines for this paper already (fitTable); the
    // sheets' numbers written since made the table narrower, and the notes in more lines for it ran off the frame.
    if (!fits && spec.paper != "auto" && !columns) {
      measure(false);
      fits = fitting();
      if (!fits) measure(true);
    }
    if (spec.paper != "auto" || fits) {
      paper = &p;
      if (!fits) {
        sheet.notes.push_back(std::string("The table does not fit on ") + p.name + ": it runs off the frame");
        sheet.overflows = true;
      }
      break;
    }
  }
  if (!paper) {
    if (spec.paper != "auto") return R::failure("Unknown paper '" + spec.paper + "' (A4, A3, A2, A1 or auto)");
    paper = &kPapers[3];
    sheet.notes.push_back("The table does not fit on A1: it runs off the frame");
  }
  sheet.paper = paper->name;
  sheet.paperWidth = paper->w;
  sheet.paperHeight = paper->h;
  sheet.title = title;
  double ax0, ay0, ax1, ay1;
  area(*paper, ax0, ay0, ax1, ay1);
  std::vector<Item> items;
  double top = ay1 - kPad, left = ax0 + kPad;
  for (std::size_t k = 0; k < tables.size(); ++k) {
    drawTable(tables[k], sizes[k], left, top, s, items, spec.labelPlacements);
    if (columns) left += sizes[k].w + kColumnGap;
    else top -= sizes[k].h + kBetween;
  }
  if (spec.frame) frameAndTitle(items, paper, spec, title, s, false);  // lane hdraw: no scale on a table's sheet
  finishWords(items, title, "cell", spec, s);  // lane f6
  sheet.items = std::move(items);
  return sheet;
}

std::vector<Item> wholeWords(const Sheet& sheet) {
  std::vector<Item> out;
  int lines = 1;
  for (const Item& i : sheet.items) {
    if (i.kind != Item::Kind::Text || i.points.empty()) continue;
    if (i.labelLine > 0 && !out.empty() && i.labelLine == lines && out.back().labelKey == i.labelKey) {
      Item& whole = out.back();
      whole.text += i.text;
      // about the point the words were put at: the middle of the lines, or the first line's
      if (i.vAlign == 1) {
        gp_XY sum = whole.points.front().XY() * lines;  // the middle of those joined so far
        whole.points.front() = gp_Pnt2d((sum + i.points.front().XY()) / (lines + 1));
      }
      ++lines;
      continue;
    }
    out.push_back(i);
    lines = 1;
  }
  return out;
}

void finishSheetByHand(Sheet& sheet, const std::string& title, const SheetSpec& spec) {  // lane f6
  finishWords(sheet.items, title, "cell", spec, sheet.scale > 0 ? sheet.scale : 1.0);
}

Result<Sheet> layoutSheet(const View& view, const SheetSpec& spec) {
  return layoutSheetWithTables(view, {}, spec);
}

namespace {
// docs/378: one pass of fitTable: the pages of `given` (their titles as its own), each holding what fits by the
// table's own measure; a page may still not fit (the last one with the notes): fitTable looks again.
std::vector<Table> splitTableOnce(const Table& given, double availW, double availH) {
  // docs/lanes/smallfix.md: the notes wrapped no wider than the page (a grid wider than the paper wrapped them wider).
  const Table table = withWrappedNotes(given, std::min(250.0, availW), availW);
  const TableSize size = tableSize(table);
  if (size.w <= availW && size.h <= availH) return {table};
  // Columns: the row's name (its key columns, lane sectab) on every page, the others in groups that fit beside it.
  std::vector<std::vector<std::size_t>> groups;
  const std::size_t keys = std::clamp<std::size_t>(table.keyColumns, 1, std::max<std::size_t>(1, size.widths.size() - 1));
  if (size.tableW <= availW) {
    groups.push_back({});
    for (std::size_t c = 0; c < size.widths.size(); ++c) groups.back().push_back(c);
  } else {
    std::vector<std::size_t> head;
    double headW = 0;
    for (std::size_t c = 0; c < keys; ++c) head.push_back(c), headW += size.widths[c];
    std::vector<std::size_t> current = head;
    double w = headW;
    for (std::size_t c = keys; c < size.widths.size(); ++c) {
      if (current.size() > keys && w + size.widths[c] > availW) {
        groups.push_back(current);
        current = head;
        w = headW;
      }
      current.push_back(c);
      w += size.widths[c];
    }
    groups.push_back(current);
  }
  // Rows: as many as fit under the title and the headings, the notes' room kept on every page.
  const double notesH = kNoteH * table.notes.size();
  const double rowsH = availH - kTableTitleH - size.heights.front() - notesH;
  std::vector<std::pair<std::size_t, std::size_t>> runs;  // the rows of each page: first, one past the last
  for (std::size_t k = 0; k < table.rows.size() || runs.empty();) {
    const std::size_t first = k;
    double used = 0;
    while (k < table.rows.size() && (k == first || used + size.heights[k + 1] <= rowsH + 1e-9)) used += size.heights[++k];
    runs.push_back({first, k});
    if (table.rows.empty()) break;
  }
  // Lane readfix: the notes stand on the last page only: when keeping no room for them on the others takes fewer sheets.
  if (runs.size() > 2 && notesH > 0) {
    std::vector<std::pair<std::size_t, std::size_t>> full;
    for (std::size_t k = 0; k < table.rows.size();) {
      const std::size_t first = k;
      double used = 0;
      while (k < table.rows.size() && (k == first || used + size.heights[k + 1] <= rowsH + notesH + 1e-9)) used += size.heights[++k];
      full.push_back({first, k});
    }
    // the last page's rows leave the notes their room, or the rest of them go on to one more
    double used = 0;
    std::size_t k = full.back().first;
    while (k < full.back().second && used + size.heights[k + 1] <= rowsH + 1e-9) used += size.heights[++k];
    if (k < full.back().second) {
      const std::size_t end = full.back().second;
      full.back().second = std::max(k, full.back().first + 1);
      if (full.back().second < end) full.push_back({full.back().second, end});
    }
    if (full.size() < runs.size()) runs = std::move(full);
  }
  std::vector<Table> pages;
  for (const auto& group : groups)
    for (const auto& [firstRow, endRow] : runs) {
      Table page;
      page.keyColumns = table.keyColumns;
      for (std::size_t c : group) page.headers.push_back(table.headers[c]);
      for (std::size_t k = firstRow; k < endRow; ++k) {
        std::vector<std::string> cells;
        for (std::size_t c : group) cells.push_back(c < table.rows[k].size() ? table.rows[k][c] : std::string());
        page.rows.push_back(std::move(cells));
      }
      pages.push_back(std::move(page));
    }
  for (Table& page : pages) page.title = table.title, page.leftOutWords = given.leftOutWords, page.asideNotes = given.asideNotes;
  // docs/lanes/smallfix.md: the notes on the last page, wrapped for that page's own grid (as fitting it again wraps them).
  pages.back().notes = given.notes;
  pages.back() = withWrappedNotes(pages.back(), std::min(250.0, availW), availW);
  return pages;
}

// Lane readfix (例題H の紙の見直し 1): a table wider than the page with its long cells broken into lines, so that each row
// is read whole on one sheet (split by its columns, the sheets on the right had the reasons and the sources without the
// names of the rows). The columns wider than the rest give way, all to one width, the narrow ones (marks, figures) keep
// theirs. Nothing when even so the long columns would be too narrow to read (many columns): split by its columns then,
// the row's key columns on every page.
std::optional<Table> wrapCells(const Table& given, double availW) {
  constexpr double kNarrowest = 32.0;  // paper mm: ten characters a line
  const TableSize size = tableSize(given);
  if (size.tableW <= availW) return given;
  double left = availW;
  std::vector<double> widths = size.widths;
  std::sort(widths.begin(), widths.end());
  double most = 0;
  for (std::size_t k = 0; k < widths.size(); ++k) {
    most = left / static_cast<double>(widths.size() - k);
    if (widths[k] > most) break;
    left -= widths[k];
  }
  most = std::floor(most * 100.0) / 100.0;  // (never over the page by a rounding)
  if (most < kNarrowest) return std::nullopt;
  Table out = given;
  const auto wrap = [&](std::vector<std::string>& cells) {
    for (std::size_t c = 0; c < cells.size() && c < size.widths.size(); ++c) {
      if (textWidth(cells[c], kTextH) + 2 * kCellPad <= most) continue;
      std::string text;
      for (std::string line : wrapCell(withoutLineFeeds(cells[c]), most - 2 * kCellPad)) text += (text.empty() ? "" : "\n") + line;
      cells[c] = std::move(text);
    }
  };
  wrap(out.headers);
  for (auto& row : out.rows) wrap(row);
  return out;
}

// Whether a table (its notes as they are) fits the page's room.
bool tableFits(const Table& table, double availW, double availH) {
  const TableSize size = tableSize(table);
  return size.w <= availW + 1e-9 && size.h <= availH + 1e-9;
}

// The pages, each split again while it does not fit (a few times at most: a row too tall stays as it is).
void splitTableToFit(const Table& table, double availW, double availH, int depth, std::vector<Table>& out) {
  auto pages = splitTableOnce(table, availW, availH);
  if (pages.size() == 1) {
    out.push_back(std::move(pages.front()));
    return;
  }
  for (Table& page : pages) {
    if (depth < 4 && !tableFits(page, availW, availH)) splitTableToFit(page, availW, availH, depth + 1, out);
    else out.push_back(std::move(page));
  }
}
}  // namespace

std::vector<Table> fitTable(const Table& given, const SheetSpec& spec) {
  const Paper* paper = nullptr;
  for (const Paper& p : kPapers)
    if (spec.paper == p.name) paper = &p;
  if (!paper || given.headers.empty()) return {given};
  const double availW = paper->w - kMargin - (spec.frame ? kLeftMargin : kMargin) - 2 * kPad;
  const double availH = paper->h - kMargin - (spec.frame ? kMargin + kTitleH + 4 : kMargin) - 2 * kPad;
  // docs/lanes/smallfix.md: split until every page fits, then numbered once through the table: （1/4）〜（4/4）, never
  // a page's own pages after its number (example F's 「柱頭柱脚金物算定表（3/3）（1/2）」). The drawing set fits each page
  // again (docs/378), which now finds it fits.
  std::vector<Table> pages;
  splitTableToFit(given, availW, availH, 0, pages);
  // Lane readfix: the rows whole (their long cells in lines) rather than split by the columns, unless that takes more sheets.
  if (pages.size() > 1 && pages.front().headers.size() < given.headers.size())
    if (const auto whole = wrapCells(given, availW)) {
      std::vector<Table> rows;
      splitTableToFit(*whole, availW, availH, 0, rows);
      // Lane houses7 (F-1): or when split by the columns one of them alone is wider than the paper (a long 「条件・理由」 ran
      // off its edge, cut in print).
      const auto fit = [&](const std::vector<Table>& all) {
        return std::all_of(all.begin(), all.end(), [&](const Table& t) { return tableFits(t, availW, availH); });
      };
      if (rows.size() <= pages.size() || (!fit(pages) && fit(rows))) pages = std::move(rows);
    }
  // Lane houses7: too many columns for that: only the pages wider than the paper have their cells broken.
  for (std::size_t k = 0; k < pages.size(); ++k) {
    if (tableSize(pages[k]).tableW <= availW + 1e-9) continue;
    const auto broken = wrapCells(pages[k], availW);
    if (!broken) continue;
    std::vector<Table> again;
    splitTableToFit(*broken, availW, availH, 0, again);
    const std::size_t n = again.size();
    pages.erase(pages.begin() + static_cast<std::ptrdiff_t>(k));
    pages.insert(pages.begin() + static_cast<std::ptrdiff_t>(k), std::make_move_iterator(again.begin()), std::make_move_iterator(again.end()));
    k += n - 1;
  }
  // base498 (例題H の横架材の検討表): notes too many for the room under even one row ran off the paper's foot. They are a table
  // of their own then, on the last sheets, and the rows' last sheet says so.
  static const std::string kNotesApart = "注は、この表の終わりの紙にあります";
  if (!given.notes.empty() && given.notes != std::vector<std::string>{kNotesApart} &&
      std::any_of(pages.begin(), pages.end(), [&](const Table& t) { return !t.notes.empty() && !tableFits(t, availW, availH); })) {
    Table rows = given, notes;
    rows.notes = {kNotesApart};
    notes.title = given.title;
    notes.headers = {"注"};
    for (const std::string& n : given.notes) {
      std::string cell;
      for (const std::string& l : wrapCell(withoutLineFeeds(paperWords(n)), std::min(300.0, availW) - 2 * kCellPad)) cell += (cell.empty() ? "" : "\n") + l;
      if (!cell.empty()) notes.rows.push_back({cell});
    }
    pages = fitTable(rows, spec);
    splitTableToFit(notes, availW, availH, 0, pages);
  }
  if (pages.size() > 1)
    for (std::size_t i = 0; i < pages.size(); ++i)
      pages[i].title = given.title + "（" + std::to_string(i + 1) + "/" + std::to_string(pages.size()) + "）";
  return pages;
}

std::vector<std::vector<Table>> fitTableColumns(const Table& given, const SheetSpec& spec, std::size_t pages) {
  const Paper* paper = nullptr;
  for (const Paper& p : kPapers)
    if (spec.paper == p.name) paper = &p;
  if (!paper || given.headers.empty() || pages < 2) return {};
  const double availW = paper->w - kMargin - (spec.frame ? kLeftMargin : kMargin) - 2 * kPad;
  const double availH = paper->h - kMargin - (spec.frame ? kMargin + kTitleH + 4 : kMargin) - 2 * kPad;
  // The pages as fitTable has them, each next to the one before while there is room (a page is as wide as its own rows).
  std::vector<Table> columns;
  splitTableToFit(given, availW, availH, 0, columns);
  std::vector<std::vector<Table>> out;
  double left = 0.0;  // the room left on the last sheet
  for (Table& c : columns) {
    if (c.headers.size() != given.headers.size()) return {};
    const double room = left - kColumnGap;
    std::optional<Table> beside;
    if (!out.empty() && tableSize(c).tableW <= room) {
      Table narrow = c;
      if (!c.notes.empty()) {  // the notes on the last one, wrapped for the room there is
        narrow.notes = given.notes;
        narrow = withWrappedNotes(narrow, std::min(250.0, room), room);
      }
      if (tableFits(narrow, room, availH)) beside = std::move(narrow);
    }
    if (beside) {
      beside->title = given.title + kContinued;
      left = room - tableSize(*beside).w;
      out.back().push_back(std::move(*beside));
    } else {
      if (!tableFits(c, availW, availH)) return {};
      left = availW - tableSize(c).w;
      out.push_back({std::move(c)});
    }
  }
  if (out.size() >= pages) return {};
  for (std::size_t k = 0; k < out.size(); ++k)
    out[k].front().title = given.title + (out.size() > 1 ? "（" + std::to_string(k + 1) + "/" + std::to_string(out.size()) + "）" : std::string());
  return out;
}

Result<Sheet> combineSheets(const std::vector<Sheet>& given, const SheetSpec& spec, const std::optional<gp_Dir2d>& trueNorth,
                            const std::vector<std::string>& notes) {
  const std::vector<std::string> noteLines = numberedNotes(notes, 90);  // lane look3: above the drawings
  using R = Result<Sheet>;
  const double s = spec.scale;
  if (!(s > 0) || !std::isfinite(s)) return R::failure("The scale must be positive");
  if (given.empty()) return R::failure("No drawing to put on the sheet");
  // Lane f6: the drawings in the order the person gave them (a drawing's place in the row, kept under its caption's
  // key), the others where they were.
  std::vector<Sheet> reordered;
  if (!spec.labelEdits.empty()) {
    std::vector<std::pair<double, std::size_t>> rank;
    bool any = false;
    for (std::size_t k = 0; k < given.size(); ++k) {
      double at = static_cast<double>(k) + 1;
      for (const Item& i : given[k].items)
        if (keyKind(i.labelKey) == "view") {
          if (const LabelEdit* e = editOf(spec.labelEdits, i.labelKey); e && e->order > 0) {
            at = e->order + (e->order > static_cast<int>(k) + 1 ? 0.5 : -0.5);
            any = true;
          }
          break;
        }
      rank.push_back({at, k});
    }
    if (any) {
      std::stable_sort(rank.begin(), rank.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
      for (const auto& [at, k] : rank) reordered.push_back(given[k]);
    }
  }
  const std::vector<Sheet>& drawings = reordered.empty() ? given : reordered;
  // Each drawing's extent (paper mm).
  std::vector<Box> boxes;
  for (const Sheet& d : drawings) {
    Box box;
    for (const Item& i : d.items) layoutExtentOf(i, s, box);  // lane f6: not by what was moved by hand
    if (box.x1 < box.x0) box = Box{0, 0, 0, 0};
    boxes.push_back(box);
  }
  constexpr double gap = 15.0;  // paper mm between drawings
  // Rows within `width` (paper mm): where each drawing goes (its left, its row) and the rows' heights.
  struct Placement {
    std::vector<std::pair<double, int>> at;
    std::vector<double> rowH;
    double w = 0;
  };
  const auto arrange = [&](double width) {
    Placement p;
    double x = 0;
    for (const Box& b : boxes) {
      const double w = (b.x1 - b.x0) / s, h = (b.y1 - b.y0) / s;
      if (p.rowH.empty() || (x > 0 && x + w > width)) {
        p.rowH.push_back(0);
        x = 0;
      }
      p.at.push_back({x, static_cast<int>(p.rowH.size()) - 1});
      p.rowH.back() = std::max(p.rowH.back(), h);
      x += w + gap;
      p.w = std::max(p.w, x - gap);
    }
    return p;
  };
  const auto heightOf = [&](const Placement& p) {
    double h = 0;
    for (double r : p.rowH) h += r;
    return h + gap * (p.rowH.size() - 1);
  };
  auto area = [&](const Paper& p, double& x0, double& y0, double& x1, double& y1) {
    x0 = kLeftMargin;
    x1 = p.w - kMargin;
    y0 = kMargin + kTitleH + 4;
    y1 = p.h - kMargin - noteLines.size() * 4.0;
  };
  Sheet sheet;
  sheet.scale = s;
  for (const Sheet& d : drawings)
    for (const std::string& n : d.notes) sheet.notes.push_back(n);
  for (const Sheet& d : drawings) addLeftOut(sheet.leftOutWords, d.leftOutWords), addLeftOut(sheet.asideNotes, d.asideNotes);  // lane oneanswer1
  const Paper* paper = nullptr;
  Placement placed;
  for (const Paper& p : kPapers) {
    if (spec.paper != "auto" && spec.paper != p.name) continue;
    double x0, y0, x1, y1;
    area(p, x0, y0, x1, y1);
    const double w = x1 - x0 - 2 * kPad, h = y1 - y0 - 2 * kPad;
    placed = arrange(w);
    const bool fits = placed.w <= w && heightOf(placed) <= h;
    if (spec.paper != "auto" || fits) {
      paper = &p;
      if (!fits) {
        sheet.notes.push_back(std::string("The drawings do not fit on ") + p.name + ": they run off the frame");
        sheet.overflows = true;
      }
      break;
    }
  }
  if (!paper) {
    if (spec.paper != "auto") return R::failure("Unknown paper '" + spec.paper + "' (A4, A3, A2, A1 or auto)");
    paper = &kPapers[3];
    double x0, y0, x1, y1;
    area(*paper, x0, y0, x1, y1);
    placed = arrange(x1 - x0 - 2 * kPad);
    sheet.notes.push_back("The drawings do not fit on A1 at this scale: choose a smaller scale");
  }
  sheet.paper = paper->name;
  sheet.paperWidth = paper->w;
  sheet.paperHeight = paper->h;
  sheet.title = spec.title.drawing;
  double ax0, ay0, ax1, ay1;
  area(*paper, ax0, ay0, ax1, ay1);
  // Centred in the area as a whole; each drawing at the top of its row.
  const double totalH = heightOf(placed);
  const double left = (ax0 + ax1) / 2 - placed.w / 2, top = (ay0 + ay1) / 2 + totalH / 2;
  std::vector<double> rowTop{top};
  for (std::size_t r = 1; r < placed.rowH.size(); ++r) rowTop.push_back(rowTop.back() - placed.rowH[r - 1] - gap);
  std::vector<Item> items;
  for (std::size_t k = 0; k < drawings.size(); ++k) {
    const double dx = (left + placed.at[k].first) * s - boxes[k].x0;
    const double dy = rowTop[static_cast<std::size_t>(placed.at[k].second)] * s - boxes[k].y1;
    const std::size_t first = items.size();
    for (Item i : drawings[k].items) {
      translate(i, dx, dy);
      items.push_back(std::move(i));
    }
    moveViewByHand(items, first, items.size(), spec, s);  // lane f6
  }
  for (std::size_t i = 0; i < noteLines.size(); ++i)
    items.push_back(text(Pen::Text, gp_Pnt2d((kLeftMargin + 2) * s, (paper->h - kMargin - 3 - i * 4.0) * s), noteLines[i], 2.5, 0, 0));
  if (spec.north) appendNorthMark(items, gp_Pnt2d((ax1 - 15) * s, (ay1 - 16) * s), s, trueNorth);
  for (const Sheet& d : drawings) {
    sheet.hatchPatterns.insert(d.hatchPatterns.begin(), d.hatchPatterns.end());
    sheet.symbols.insert(d.symbols.begin(), d.symbols.end());
    for (const auto& [k, v] : d.symbolSizes) sheet.symbolSizes[k] = std::max(sheet.symbolSizes[k], v);  // lane symscale
  }
  if (spec.frame) {
    appendLegend(items, paper, s, sheet.hatchPatterns, sheet.symbols, true, sheet.symbolSizes);
    frameAndTitle(items, paper, spec, sheet.title, s);
  }
  finishWords(items, sheet.title, "cell", spec, s);  // lane f6
  sheet.items = std::move(items);
  return sheet;
}

// Lane perfdrawings2 (DrawMemo.h): the paper laid out of the same view, tables and sheet spec (every field of them) is
// the one laid out before: the layout reads nothing else.
static Result<Sheet> layoutSheetWithTablesNow(const View& view, const std::vector<Table>& additionalTables, const SheetSpec& spec);
Result<Sheet> layoutSheetWithTables(const View& view, const std::vector<Table>& additionalTables, const SheetSpec& spec) {
  memo::Store* store = memo::current();
  if (!store) return layoutSheetWithTablesNow(view, additionalTables, spec);
  const keys::Key key = keys::keyOf("paper", view, additionalTables, spec);
  if (const auto* kept = store->papers.find(key, store->run)) {
    ++store->counts.papersKept;
    return **kept;
  }
  auto made = std::make_shared<const Result<Sheet>>(layoutSheetWithTablesNow(view, additionalTables, spec));
  ++store->counts.papersMade;
  return *store->papers.put(key, std::move(made), store->run);
}
static Result<Sheet> layoutSheetWithTablesOnce(const View& view, const std::vector<Table>& additionalTables, const SheetSpec& spec);
// Lane plainelev1: with a ground level on the other side (`groundsApart`) the drawing is that much wider: where it then runs off
// its paper, once more with both on the one side, as before.
static Result<Sheet> layoutSheetWithTablesNow(const View& view, const std::vector<Table>& additionalTables, const SheetSpec& spec) {
  groundsApart = {true, false};
  auto laid = layoutSheetWithTablesOnce(view, additionalTables, spec);
  if (!laid || !laid->overflows || !groundsApart.used) return laid;
  groundsApart = {false, false};
  auto together = layoutSheetWithTablesOnce(view, additionalTables, spec);
  groundsApart = {true, false};
  return together && !together->overflows ? std::move(together) : std::move(laid);
}
static Result<Sheet> layoutSheetWithTablesOnce(const View& view, const std::vector<Table>& additionalTables, const SheetSpec& spec) {
  using R = Result<Sheet>;
  if (!view.siteGroundTable && additionalTables.empty()) return layoutViewOnly(view, spec);
  std::vector<Table> tables;
  if (view.siteGroundTable) tables.push_back(withWrappedNotes(*view.siteGroundTable));
  for (const Table& t : additionalTables) tables.push_back(withWrappedNotes(t));
  const double s = spec.scale;
  if (!(s > 0) || !std::isfinite(s)) return R::failure("The scale must be positive");
  for (const Table& t : tables)
    if (t.headers.empty()) return R::failure("The table has no columns");
  // The drawing on its own (no frame, no north mark: it goes beside the drawing here).
  SheetSpec bare = spec;
  bare.frame = false;
  bare.north = false;
  bare.paper = "auto";
  auto drawn = layoutViewOnly(view, bare);
  if (!drawn) return drawn;
  std::vector<Item> items = drawn->items;
  Box box;
  for (const Item& i : items) layoutExtentOf(i, s, box);  // lane f6: not by what was moved by hand
  if (box.empty())
    for (const Item& i : items) extentOf(i, s, box);
  if (spec.north && !view.notToScale && (view.spec.kind == ViewKind::Plan || view.spec.kind == ViewKind::SitePlan)) {
    const std::size_t first = items.size();
    appendNorthMark(items, gp_Pnt2d(box.x1 + 14 * s, box.y1 - 8 * s), s, view.trueNorth);
    for (std::size_t i = first; i < items.size(); ++i) extentOf(items[i], s, box);
  }
  // Lane drawmarks (§12): the key plan beside the drawing (its top right under the north mark), as layoutSheet puts it in
  // the corner when the drawing is alone on its paper.
  if (!view.keyPlan.empty()) {
    const std::size_t first = items.size();
    Box kp;
    for (const Item& i : view.keyPlan) extentOf(i, 1.0, kp);
    const gp_Pnt2d corner(box.x1 + ((kp.empty() ? 0.0 : kp.x1 - kp.x0) + 6.0) * s, box.y1 - 20 * s);
    for (Item i : view.keyPlan) {
      for (gp_Pnt2d& q : i.points) q = gp_Pnt2d(corner.X() + q.X() * s, corner.Y() + q.Y() * s);
      items.push_back(std::move(i));
    }
    for (std::size_t i = first; i < items.size(); ++i) extentOf(items[i], s, box);
  }
  const double dW = (box.x1 - box.x0) / s, dH = (box.y1 - box.y0) / s;
  constexpr double gap = 10.0;  // paper mm between the drawing and the tables, and between tables
  std::vector<TableSize> sizes;
  double colW = 0, colH = 0;
  const auto measure = [&] {
    sizes.clear();
    colW = colH = 0;
    for (const Table& t : tables) {
      sizes.push_back(tableSize(t));
      colW = std::max(colW, sizes.back().w);
      colH += sizes.back().h + (sizes.size() > 1 ? gap : 0.0);
    }
  };
  measure();
  auto area = [&](const Paper& p, double& x0, double& y0, double& x1, double& y1) {
    x0 = spec.frame ? kLeftMargin : kMargin;
    x1 = p.w - kMargin;
    y0 = spec.frame ? kMargin + kTitleH + 4 : kMargin;
    y1 = p.h - kMargin;
  };
  // Lane refcompare2: a 求積図's formulas are read beside its drawing: where its notes, wrapped at 250 mm, are what does not fit
  // on the paper chosen, they are wrapped to the room left beside the drawing.
  if (spec.paper != "auto" && !additionalTables.empty() && additionalTables.front().title == "求積表")
    for (const Paper& p : kPapers) {
      if (spec.paper != p.name) continue;
      double x0, y0, x1, y1;
      area(p, x0, y0, x1, y1);
      const double room = x1 - x0 - 2 * kPad - dW - gap;
      if (colW <= room || room < 100.0) continue;
      std::vector<Table> narrow;
      for (const Table& t : additionalTables) narrow.push_back(withWrappedNotes(t, std::min(250.0, room), room));
      std::swap(tables, narrow);
      measure();
      if (colW > room || colH > y1 - y0 - 2 * kPad) {  // not the notes alone: as before
        std::swap(tables, narrow);
        measure();
      }
    }
  const double rightW = dW + gap + colW, rightH = std::max(dH, colH);
  const double belowW = std::max(dW, colW), belowH = dH + gap + colH;
  Sheet sheet;
  sheet.scale = s;
  sheet.notToScale = view.notToScale, sheet.secondScale = view.secondScale;  // lane sheets3 (N-8), partshape1
  sheet.leftOutWords = drawn->leftOutWords, sheet.asideNotes = drawn->asideNotes;  // lane oneanswer1
  for (const Table& t : tables) addLeftOut(sheet.leftOutWords, t.leftOutWords), addLeftOut(sheet.asideNotes, t.asideNotes);
  for (const std::string& n : drawn->notes) sheet.notes.push_back(n);
  const Paper* paper = nullptr;
  bool below = false;
  for (const Paper& p : kPapers) {
    if (spec.paper != "auto" && spec.paper != p.name) continue;
    double x0, y0, x1, y1;
    area(p, x0, y0, x1, y1);
    const double w = x1 - x0 - 2 * kPad, h = y1 - y0 - 2 * kPad;
    const bool right = rightW <= w && rightH <= h, under = belowW <= w && belowH <= h;
    if (spec.paper != "auto" || right || under) {
      paper = &p;
      below = !right && under;
      if (!right && !under) {
        sheet.notes.push_back(std::string("The drawing and its tables do not fit on ") + p.name + ": they run off the frame");
        sheet.overflows = true;
      }
      break;
    }
  }
  if (!paper) {
    if (spec.paper != "auto") return R::failure("Unknown paper '" + spec.paper + "' (A4, A3, A2, A1 or auto)");
    paper = &kPapers[3];
    sheet.notes.push_back("The drawing and its tables do not fit on A1: choose a smaller scale");
  }
  sheet.paper = paper->name;
  sheet.paperWidth = paper->w;
  sheet.paperHeight = paper->h;
  // The sheet's name (the drawing's and its tables', when given) in the title block.
  const std::string sheetName = spec.title.drawing.empty() ? drawn->title : spec.title.drawing;
  sheet.title = sheetName;
  double ax0, ay0, ax1, ay1;
  area(*paper, ax0, ay0, ax1, ay1);
  // The drawing at the top left of the frame. Lane look3: an elevation or a site plan with its tables in the middle.
  double left = ax0 + kPad, top = ay1 - kPad;
  if (spec.frame && !sheet.overflows && (view.spec.kind == ViewKind::Elevation || view.spec.kind == ViewKind::SitePlan)) {
    left = std::max(left, (ax0 + ax1) / 2 - (below ? belowW : rightW) / 2);
    top = std::min(top, (ay0 + ay1) / 2 + (below ? belowH : rightH) / 2);
  }
  const double dx = left * s - box.x0, dy = top * s - box.y1;
  for (Item& i : items) translate(i, dx, dy);
  moveViewByHand(items, 0, items.size(), spec, s);  // lane f6
  // The tables to its right, or under it.
  double tx = below ? left : left + dW + gap, ty = below ? top - dH - gap : top;
  for (std::size_t k = 0; k < tables.size(); ++k) {
    drawTable(tables[k], sizes[k], tx, ty, s, items, spec.labelPlacements);
    ty -= sizes[k].h + gap;
  }
  sheet.hatchPatterns = view.hatchPatterns;  // docs/326
  sheet.symbols = view.symbols;              // docs/327
  sheet.symbolSizes = view.symbolSizes;      // lane symscale
  const bool detail = doc::planDetail(view.spec);  // lane plandetail
  const bool framing = !view.spec.framingPreset.empty() && view.spec.framingPreset != doc::kCeilingPlanPreset && view.spec.framingPreset != doc::kRoofPlanPreset && !doc::exteriorPlan(view.spec) && !detail;  // lane ceiling1
  if (spec.frame && !framing) appendLegend(items, paper, s, view.hatchPatterns, view.symbols, true, view.symbolSizes);
  if (spec.frame && framing &&
      (view.symbols.count("anchor_bolt") || view.symbols.count("sill_joint") || view.symbols.count("foundation_pile") || view.symbols.count("floor_post") ||
       view.symbols.count("member_joint") || view.symbols.count("floor_plan_sill") ||  // lane floorfound
       framingMarks(view.symbols) ||  // lane structdraw (A-5)
       view.symbols.count("sloped_beam")))  // lane nobori3
    appendLegend(items, paper, s, {}, view.symbols, false, view.symbolSizes);  // docs/364
  if (spec.frame) frameAndTitle(items, paper, spec, sheetName, s, !view.notToScale, view.secondScale);
  finishWords(items, sheetName, "cell", spec, s);  // lane f6
  sheet.items = std::move(items);
  return sheet;
}

}  // namespace sbr::draw
