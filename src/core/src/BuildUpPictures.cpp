// See BuildUpPictures.h.
#include "sbr/doc/BuildUpPictures.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <set>

#include "GroundWork.h"
#include "LayerMarks.h"
#include "MarkPlacing.h"
#include "ThicknessText.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FinishMaterials.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using draw::placing::wordWidth;

// mm on paper
constexpr double kPaperWidth = 374.0, kPaperHeight = 193.0;  // A3's drawing less the notes and the caption (as ExteriorSections.cpp)
constexpr double kWords = 2.5, kName = 3.0, kLine = 4.2, kCell = 122.0, kBetween = 4.0;
constexpr double kStrip = 34.0;    // how much of a floor or a roof is drawn
constexpr double kInset = 7.0;     // the side a wall's 「外」 stands on
constexpr double kPoint = 0.45;    // the dot on the layer a leader is of
constexpr double kThickest = 60.0; // the build-up on paper: more, and the smaller scale is taken

struct Cell {
  std::vector<Item> items;  // mm on paper, from its upper left corner, y up
  double height = 0.0;
};
Item segment(double x0, double y0, double x1, double y1, double width = 0.0) {
  Item i = draw::placing::segment(Pen::Visible, gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1));
  i.width = width;
  return i;
}
Item word(double x, double y, const std::string& text, double height, int h = 0) {
  Item i = draw::placing::word(Pen::Text, gp_Pnt2d(x, y), text, height);
  i.hAlign = h;
  return i;
}
// By letters (Japanese has no spaces); a number whole; what may not begin a line hangs on the one before.
std::vector<std::string> wrapped(const std::string& text, double width) {
  std::vector<std::string> out;
  std::string line;
  for (std::size_t p = 0; p < text.size();) {
    std::size_t next = p + 1;
    const auto plain = [&](std::size_t i) { return i < text.size() && static_cast<unsigned char>(text[i]) < 0x80 && text[i] != ' '; };
    if (plain(p))
      while (plain(next)) ++next;
    else
      while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
    const std::string piece = text.substr(p, next - p);
    const bool hangs = piece == "・" || piece == "、" || piece == "。" || piece == "）" || piece == "】";
    if (!line.empty() && !hangs && wordWidth(line + piece, kWords) > width) out.push_back(line), line.clear();
    if (!(line.empty() && piece == " ")) line += piece;
    p = next;
  }
  if (!line.empty()) out.push_back(line);
  return out;
}
double known(const BuildUp& b) {
  double sum = 0.0;
  for (const BuildUp::Layer& l : b.cut) sum += l.thickness;
  return sum;
}
// Lane workset3: with a floor's insulation between the timbers under it, which is drawn and is not in the layers' sum.
double drawn(const BuildUp& b) { return known(b) + (known(b) > 0.0 ? b.insulationUnder : 0.0); }
// Lane workset3: a layer that has a thickness (a board, a flooring; not a wallpaper) and whose words do not say it.
bool thicknessOpen(const BuildUp::Layer& l) {
  static const FinishField& size = *std::find_if(finishFields().begin(), finishFields().end(), [](const FinishField& f) { return f.of == &FinishProduct::size; });
  return l.thickness <= 0.0 && finishAsks(l.name, size);
}
Cell cellOf(const BuildUp& b, double scale, std::set<int>& patterns) {
  Cell c;
  const bool wall = b.part == "外壁" || b.part == "内壁";
  double y = -kName;
  std::string places;
  for (const std::string& p : b.places) places += (places.empty() ? "" : "、") + p;  // lane workset3: a room's name has 「・」 in it
  c.items.push_back(word(0, y, (b.code == "―" ? "記号なし" : b.code) + "　" + b.part, kName));
  y -= 1.2;
  std::string said = b.name.empty() ? std::string() : "【" + b.name + "】";
  const bool all = std::all_of(b.cut.begin(), b.cut.end(), [](const BuildUp::Layer& l) { return l.thickness > 0.0; });
  said += all ? "厚さの計 " + thicknessText(known(b)) : std::string();
  if (!b.insulation.empty()) said += (said.empty() ? "" : "　") + std::string("断熱 ") + b.insulation;
  if (const std::size_t at = b.layers.find("、廻り縁 "); b.part == "天井" && at != std::string::npos)  // lane workset3 (例題K: C2 and C3 looked the same)
    said += (said.empty() ? "" : "　") + b.layers.substr(at + std::string("、").size());
  if (!places.empty()) said += (said.empty() ? "" : "　") + places;
  for (const std::string& l : wrapped(said, kCell - 4.0)) y -= kLine, c.items.push_back(word(0, y, l, kWords));
  y -= 5.0;

  // The layers' words, one under the other; the leaders reach them without crossing.
  const double thick = drawn(b) / scale, left = wall ? kInset : 0.0, across = wall ? thick : kStrip;
  const double wordsAt = left + across + (wall ? kInset + 3.0 : 9.0);
  std::vector<std::vector<std::string>> lines;
  double high = 0.0;
  std::vector<BuildUp::Layer> cut = b.cut;
  const bool under = drawn(b) > known(b);
  if (under) cut.push_back({b.insulation + "。床板の下、床組の間（厚さの計に入れない）", {}, b.insulationUnder, false});
  for (const BuildUp::Layer& l : cut) {
    const std::string t = l.thickness > 0.0 ? thicknessText(l.thickness) : std::string();
    std::string w = l.name + (t.empty() || l.name.find(t) != std::string::npos ? std::string() : " " + t);  // 「ボード 9.5mm」 says it
    if (l.insulated) w += "（この層に断熱材を充填）";
    if (thicknessOpen(l)) w += l.name == b.finish ? "（厚さは仕上材の一覧）" : "（厚さ 未入力）";  // (the list says it is open, once)
    lines.push_back(wrapped(w, kCell - wordsAt));
    high += kLine * static_cast<double>(lines.back().size());
  }
  const double top = y, tall = wall ? std::max(high + 5.0, 26.0) : thick;
  const double body = wall ? top : top - std::max(0.0, (high - thick) / 2);  // a thin floor is drawn in the middle of its words
  std::vector<draw::LayerBand> bands;
  for (const BuildUp::Layer& l : cut)
    if (l.thickness > 0.0) bands.push_back({l.name, l.role, l.thickness / scale, l.insulated || (under && &l == &cut.back()) ? b.insulation : std::string()});
  for (Item& i : draw::layerMarks(left, body - tall, left + across, body, wall, bands, 1.0, patterns)) c.items.push_back(std::move(i));
  // The two faces heavy, the two ends (where the part goes on) left open.
  if (wall) {
    c.items.push_back(segment(left, body, left, body - tall, 0.5));
    c.items.push_back(segment(left + across, body, left + across, body - tall, 0.5));
    if (b.part == "外壁") {
      c.items.push_back(word(left - 3.5, body - tall / 2, "外", kWords, 1));
      c.items.push_back(word(left + across + 3.5, body - tall + 1.0, "内", kWords, 1));
    }
  } else {
    c.items.push_back(segment(left, body, left + across, body, 0.5));
    c.items.push_back(segment(left, body - known(b) / scale, left + across, body - known(b) / scale, 0.5));
    if (under) c.items.push_back(segment(left, body - tall, left + across, body - tall));
  }
  double depth = 0.0, wordY = wall ? top - (tall - high) / 2 + 1.0 : body - thick / 2 + high / 2;
  for (std::size_t k = 0; k < cut.size(); ++k) {
    const double t = cut[k].thickness / scale, middle = depth + t / 2, at = wordY - kLine / 2;
    const gp_Pnt2d tip = wall ? gp_Pnt2d(left + middle, at) : gp_Pnt2d(left + across - 3.0, body - middle);
    Item dot;
    dot.kind = Item::Kind::Fill;
    dot.pen = Pen::Text;
    for (int i = 0; i < 12; ++i) dot.points.push_back(gp_Pnt2d(tip.X() + kPoint * std::cos(i * M_PI / 6), tip.Y() + kPoint * std::sin(i * M_PI / 6)));
    c.items.push_back(std::move(dot));
    const double bend = left + across + 1.5;
    if (!wall) c.items.push_back(segment(tip.X(), tip.Y(), bend, tip.Y())), c.items.push_back(segment(bend, tip.Y(), wordsAt - 2.0, at));
    c.items.push_back(segment(wall ? tip.X() : wordsAt - 2.0, at, wordsAt - 0.8, at));
    for (std::size_t i = 0; i < lines[k].size(); ++i) c.items.push_back(word(wordsAt, at - kLine * static_cast<double>(i), lines[k][i], kWords));
    wordY -= kLine * static_cast<double>(lines[k].size());
    depth += t;
  }
  c.height = -std::min(body - tall, wordY) + 7.0;
  return c;
}
}  // namespace

std::vector<BuildUp::Layer> layersInWords(const std::string& words) {
  std::vector<BuildUp::Layer> out;
  const std::string plus = "＋";
  for (std::size_t from = 0; from <= words.size();) {
    const std::size_t to = std::min(words.find(plus, from), words.size());
    std::string name = words.substr(from, to - from);
    from = to + plus.size();
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(0, 1);
    if (name.empty() || name == "なし" || name == "―" || name.find("未入力") == 0) continue;
    double thickness = 0.0;
    std::size_t digits = name.size();
    while (digits > 0 && (std::isdigit(static_cast<unsigned char>(name[digits - 1])) || name[digits - 1] == '.')) --digits;
    if (digits < name.size() && digits > 0 && name[digits - 1] == ' ') {  // 「せっこうボード 9.5」, as the app writes a layer
      const double v = std::strtod(name.c_str() + digits, nullptr);
      if (v > 0.0 && v <= 300.0) thickness = v, name.resize(digits - 1);
    } else if (const auto v = thicknessIn(name); v && *v <= 300.0) {
      thickness = *v;  // 「合板 厚 12」: the words stay whole
    }
    out.push_back({name, {}, thickness, false});
  }
  return out;
}

std::vector<BuildUpPicture> buildUpPictures(const Document& document) {
  std::vector<BuildUpPicture> out;
  const BuildUps all = buildUps(document);
  std::vector<BuildUp> list;
  std::string undrawn, open;
  const auto take = [&](const std::string& part) {
    for (const BuildUp& b : all.list)
      if (b.part == part) {
        if (known(b) > 0.0) list.push_back(b);
        else if (part == "天井" || part == "床の仕上げ") undrawn += (undrawn.empty() ? "" : "・") + b.code;
      }
    if (part == "床の構造")
      for (const BuildUp& b : all.bareFloors)
        if (known(b) > 0.0) list.push_back(b);
        else open = "床の構造";
  };
  for (const char* part : {"屋根", "外壁", "内壁", "床の構造", "床の仕上げ", "天井"}) take(part);
  if (list.empty()) return out;
  double thickest = 0.0;
  bool apart = false, lines = false, thickOpen = false;
  for (const BuildUp& b : list) {
    thickest = std::max(thickest, drawn(b));
    apart = apart || (!b.insulation.empty() && b.insulationUnder <= 0.0 && (b.insulationApart || std::none_of(b.cut.begin(), b.cut.end(), [](const BuildUp::Layer& l) {
      return l.insulated || l.name.find("断熱") != std::string::npos || l.name.find("ウール") != std::string::npos || l.name.find("フォーム") != std::string::npos;
    })));
    lines = lines || std::any_of(b.cut.begin(), b.cut.end(), [](const BuildUp::Layer& l) { return l.thickness <= 0.0; });
    thickOpen = thickOpen || std::any_of(b.cut.begin(), b.cut.end(), thicknessOpen);
  }
  const double scale = thickest / 5.0 <= kThickest ? 5.0 : 10.0;

  // Row by row, each as high as its highest.
  const std::size_t columns = static_cast<std::size_t>((kPaperWidth + kBetween) / (kCell + kBetween));
  double used = 0.0;
  for (std::size_t at = 0; at < list.size(); at += columns) {
    std::vector<Cell> row;
    std::set<int> patterns;
    double high = 0.0;
    for (std::size_t k = at; k < std::min(at + columns, list.size()); ++k) row.push_back(cellOf(list[k], scale, patterns)), high = std::max(high, row.back().height);
    if (out.empty() || (used > 0.0 && used + high > kPaperHeight)) out.push_back({{}, {}, scale}), used = 0.0;
    draw::View& v = out.back().view;
    v.hatchPatterns.insert(patterns.begin(), patterns.end());
    for (std::size_t k = 0; k < row.size(); ++k) {
      const gp_Vec2d by(static_cast<double>(k) * (kCell + kBetween), -used);
      for (Item& i : row[k].items) {
        for (gp_Pnt2d& p : i.points) p = gp_Pnt2d((p.X() + by.X()) * scale, (p.Y() + by.Y()) * scale);
        v.items.push_back(std::move(i));
      }
      ++v.objects;
    }
    used += high;
  }
  for (std::size_t k = 0; k < out.size(); ++k) {
    draw::View& v = out[k].view;
    v.spec = draw::sectionView(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0));
    v.spec.paperScale = v.spec.hatchScale = scale;
    v.spec.annotations = v.spec.grid = v.spec.levels = false;
    v.spec.withoutSite = true;
    v.spec.title = out[k].name = std::string(kBuildUpPictureTitle) + (k ? " " + std::to_string(k + 1) : std::string());
    draw::placing::Box2 box;
    for (const Item& i : v.items)
      for (const gp_Pnt2d& p : i.points) box.add(p);
    v.minU = box.x0, v.minV = box.y0, v.maxU = box.x1, v.maxV = box.y1;
    v.calculationNotes = {"記号・層・厚さ (mm) は部位の構成表と同じ。壁は左が外（内壁は表の順）、屋根・床・天井は上が上。層の厚さだけを縮尺で描いた切り口で、屋根の勾配と、"
                          "柱・根太・垂木の割付は描いていない。"};
    if (lines) v.calculationNotes.push_back("厚さの無い物（仕上げのクロスなど）" + std::string(thickOpen ? "と、厚さがまだ決まっていない物" : "") + "は、線だけで示す。");
    if (apart) v.calculationNotes.push_back("「断熱」の字があって層に無い物は、外張り・内張りか床下などの断熱で、層の絵に入っていない。厚さは断熱の字による。");
    if (!undrawn.empty()) v.calculationNotes.push_back("下地・仕上げの字に厚さが無く、描いていない床・天井：" + undrawn + "。");
    if (!open.empty()) v.calculationNotes.push_back("構成が未入力の床は描いていない（部位の構成表）。");
  }
  return out;
}
}  // namespace sbr::doc
