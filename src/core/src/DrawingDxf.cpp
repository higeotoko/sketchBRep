// DXF of a sheet (docs/50): R12 (AC1009), the version every CAD reads,
// Jw_cad included. Real size (mm); a layer per pen with its colour and
// line type; Japanese text in Shift_JIS ($DWGCODEPAGE ANSI_932).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <vector>

#include "DrawingInternal.h"
#include "sbr/FileWrite.h"
#include "sbr/TextEncoding.h"
#include "sbr/draw/Drawing.h"

namespace sbr::draw {
namespace {

// AutoCAD colour numbers per pen (plotted by colour in most offices).
int penColor(Pen pen) {
  switch (pen) {
    case Pen::Cut: return 1;         // red
    case Pen::Visible: return 7;     // white / black
    case Pen::Hidden: return 8;      // grey
    case Pen::Fill: return 9;        // light grey
    case Pen::Grid: return 6;        // magenta
    case Pen::GridLabel: return 6;
    case Pen::Level: return 5;       // blue
    case Pen::Dimension: return 3;   // green
    case Pen::Text: return 7;
    case Pen::Frame: return 7;
    case Pen::TitleBlock: return 7;
    case Pen::HeightLimit: return 5;
    case Pen::HeightReview: return 30;
    case Pen::FireLimit3: return 30;
    case Pen::FireLimit5: return 200;
    case Pen::FireCompartment: return 134;
    case Pen::Boundary: return 7;
    case Pen::Ground: return 7;
    case Pen::Hatch: return 8;  // lane marks1
    case Pen::Insulation: return 5;  // A6-2: blue (the line's own colour on each entity)
  }
  return 7;
}

// A6-2 (docs/lanes/drawsmall.md): the AutoCAD colour index (1-9) nearest a colour 0xRRGGBB (R12 has no true colour);
// black and white are both 7.
int nearestAci(int rgb) {
  static constexpr int kAci[][4] = {{1, 255, 0, 0}, {2, 255, 255, 0}, {3, 0, 255, 0}, {4, 0, 255, 255}, {5, 0, 0, 255}, {6, 255, 0, 255}};
  const int r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
  // Lane exchange2: a grey stays a grey (8, 9): the plan drawn pale under the services was black, as heavy as they are.
  if (const int most = std::max({r, g, b}), least = std::min({r, g, b}); most - least < 32) {
    const int grey = (r + g + b) / 3;
    return grey < 64 || grey > 235 ? 7 : grey < 160 ? 8 : 9;
  }
  int best = 7, bestD = 1 << 30;
  for (const auto& c : kAci) {
    const int d = (r - c[1]) * (r - c[1]) + (g - c[2]) * (g - c[2]) + (b - c[3]) * (b - c[3]);
    if (d < bestD) bestD = d, best = c[0];
  }
  return best;
}

const char* lineType(Pen pen) {
  switch (pen) {
    case Pen::Hidden: return "HIDDEN";
    case Pen::HeightReview: return "HEIGHT_REVIEW";  // lane exchange2: each pen its own dashes, as in the PDF
    case Pen::FireLimit3: return "FIRE_LIMIT_3M";
    case Pen::FireLimit5: return "FIRE_LIMIT_5M";
    case Pen::FireCompartment: return "DIVIDE";
    case Pen::Grid:
    case Pen::Level: return "DASHDOT";
    case Pen::Boundary: return "BOUNDARY";
    default: return "CONTINUOUS";
  }
}

class Out {
 public:
  void code(int c, const std::string& v) { s_ << c << "\n" << v << "\n"; }
  void code(int c, int v) { s_ << c << "\n" << v << "\n"; }
  void real(int c, double v) {
    char b[40];
    std::snprintf(b, sizeof b, "%.6f", v);
    s_ << c << "\n" << b << "\n";
  }
  void point(int c, const gp_Pnt2d& p) {
    real(c, p.X());
    real(c + 10, p.Y());
    real(c + 20, 0.0);
  }
  std::string str() const { return s_.str(); }

 private:
  std::ostringstream s_;
};

// A text's value. Lane dxffix1: 「%%」 begins a control code in AutoCAD (%%d: the degree sign).
// Still UTF-8.
std::string dxfText(const std::string& utf8) {
  std::string text = cadText(utf8);
  for (std::size_t at = text.find("%%"); at != std::string::npos; at = text.find("%%", at)) text.replace(at, 2, "％％");
  return text;
}
// Lane dxffix1: a string of a DXF before AutoCAD 2000 holds 255 bytes (「the 255-character limit has been increased to 2049」
// with 2000): a longer text in parts that each fit, broken after a mark where there is one near the end.
std::vector<std::string> dxfParts(const std::string& text) {
  constexpr std::size_t kMost = 255;
  if (toShiftJis(text).size() <= kMost) return {text};
  std::vector<std::string> parts;
  std::size_t from = 0, mark = 0, bytes = 0, bytesAtMark = 0;
  for (std::size_t i = 0; i < text.size();) {
    std::size_t next = i + 1;
    while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
    const std::string one = text.substr(i, next - i);
    const std::size_t size = toShiftJis(one).size();
    if (bytes + size > kMost) {
      const bool near = mark > from && bytesAtMark * 2 > kMost;
      const std::size_t to = near ? mark : i;
      parts.push_back(text.substr(from, to - from));
      from = to;
      bytes = near ? bytes - bytesAtMark : 0;
    }
    bytes += size;
    i = next;
    if (one == "。" || one == "、" || one == "）" || one == "・" || one == "　" || one == " ") mark = i, bytesAtMark = bytes;
  }
  parts.push_back(text.substr(from));
  return parts;
}

}  // namespace

std::vector<std::string> charactersNotWritten(const std::vector<Sheet>& sheets) {
  std::vector<std::string> out;
  for (const Sheet& sheet : sheets)
    for (const Item& i : sheet.items)
      if (i.kind == Item::Kind::Text) cadText(i.text, &out);
  return out;
}

Status writeDxf(const Sheet& sheet, const std::string& path) {
  const double s = sheet.scale;
  Out o;
  o.code(0, "SECTION");
  o.code(2, "HEADER");
  o.code(9, "$ACADVER");
  o.code(1, "AC1009");
  o.code(9, "$DWGCODEPAGE");
  o.code(3, "ANSI_932");
  o.code(9, "$INSBASE");
  o.point(10, gp_Pnt2d(0, 0));
  o.code(9, "$EXTMIN");
  o.point(10, gp_Pnt2d(0, 0));
  o.code(9, "$EXTMAX");
  o.point(10, gp_Pnt2d(sheet.paperWidth * s, sheet.paperHeight * s));
  o.code(9, "$LIMMIN");
  o.real(10, 0);
  o.real(20, 0);
  o.code(9, "$LIMMAX");
  o.real(10, sheet.paperWidth * s);
  o.real(20, sheet.paperHeight * s);
  o.code(9, "$LTSCALE");
  o.real(40, 1.0);
  o.code(0, "ENDSEC");

  o.code(0, "SECTION");
  o.code(2, "TABLES");
  // Line types: dashes on paper, at the drawing's scale.
  o.code(0, "TABLE");
  o.code(2, "LTYPE");
  o.code(70, 12);
  struct LT {
    const char* name;
    const char* text;
    std::vector<double> dashes;
  };
  const auto dashed = [](int dash) {  // lane siteplan1: as the sheet draws them (Item::dash)
    Item i;
    i.dash = dash;
    return itemDashes(i);
  };
  const LT types[] = {{"CONTINUOUS", "Solid line", {}},
                      {"HIDDEN", "Hidden __ __ __", penDashes(Pen::Hidden)},
                      {"DASHDOT", "Dash dot __ . __ .", penDashes(Pen::Grid)},
                      {"DIVIDE", "Dash dot dot __ . . __ . .", penDashes(Pen::FireCompartment)},
                      {"DOT", "Dot . . . .", dashed(2)},  // lane hlast
                      {"DASHED", "Dashed ____ ____", dashed(3)},  // lane smallfix8
                      {"CHAIN", "Dash dot ___ . ___ .", dashed(4)},  // lane marks1
                      {"DASHED2", "Dashed __ __ __", dashed(9)},
                      {"HEIGHT_REVIEW", "Dashed __ __", penDashes(Pen::HeightReview)},
                      {"FIRE_LIMIT_3M", "Dashed ____ ____", penDashes(Pen::FireLimit3)},
                      {"FIRE_LIMIT_5M", "Dash dot dot ____ . . ____ . .", penDashes(Pen::FireLimit5)},
                      {"BOUNDARY", "Long dash dot ______ . ______ .", penDashes(Pen::Boundary)}};
  for (const LT& t : types) {
    o.code(0, "LTYPE");
    o.code(2, t.name);
    o.code(70, 0);
    o.code(3, t.text);
    o.code(72, 65);
    o.code(73, static_cast<int>(t.dashes.size()));
    double total = 0;
    for (double d : t.dashes) total += d * s;
    o.real(40, total);
    for (std::size_t k = 0; k < t.dashes.size(); ++k) o.real(49, (k % 2 == 0 ? 1 : -1) * t.dashes[k] * s);
  }
  o.code(0, "ENDTAB");
  o.code(0, "TABLE");
  o.code(2, "LAYER");
  o.code(70, kPenCount);
  for (int p = 0; p < kPenCount; ++p) {
    const Pen pen = static_cast<Pen>(p);
    o.code(0, "LAYER");
    o.code(2, penLayerName(pen));
    o.code(70, 0);
    o.code(62, penColor(pen));
    o.code(6, lineType(pen));
  }
  o.code(0, "ENDTAB");
  o.code(0, "TABLE");
  o.code(2, "STYLE");
  o.code(70, 1);
  o.code(0, "STYLE");
  o.code(2, "STANDARD");
  o.code(70, 0);
  o.real(40, 0.0);
  o.real(41, 1.0);
  o.real(50, 0.0);
  o.code(71, 0);
  o.real(42, 2.5);
  o.code(3, "txt");
  // Lane dxffix1: the big font (STYLE group 4: 「Bigfont file name; blank if none」): without one AutoCAD has no Japanese
  // characters to draw. extfont2.shx (the product's 「Japanese extended font, level 2」) has every character the sheets use;
  // bigfont.shx, which Jw_cad names, has no ㎡, ①, √, 框, 鏝.
  o.code(4, "extfont2.shx");
  o.code(0, "ENDTAB");
  o.code(0, "ENDSEC");

  o.code(0, "SECTION");
  o.code(2, "ENTITIES");
  for (const Item& i : detail::itemsForCad(sheet, path)) {  // A6-4: the map as a BMP beside it
    const std::string layer = penLayerName(i.pen);
    // The item's own colour (A6-2: the project's pen) and dashes (lane hlast), of every kind (lane exchange2: circles, arcs,
    // words and fills too).
    const auto look = [&](bool line) {
      if (i.rgb >= 0) o.code(62, nearestAci(i.rgb));
      if (line && i.dash != 0) {
        static constexpr const char* kTypes[] = {"", "DIVIDE", "DOT", "DASHED", "CHAIN", "CONTINUOUS", "DASHED", "DASHED", "CHAIN", "DASHED2"};  // (Item::dash)
        o.code(6, i.dash > 0 && i.dash <= 9 ? kTypes[i.dash] : "DOT");
      }
    };
    switch (i.kind) {
      case Item::Kind::Line:
        o.code(0, "LINE");
        o.code(8, layer);
        look(true);
        o.point(10, i.points[0]);
        o.point(11, i.points[1]);
        break;
      case Item::Kind::Arc:
        if (i.sweep >= 2 * M_PI - 1e-9) {
          o.code(0, "CIRCLE");
          o.code(8, layer);
          look(true);
          o.point(10, i.centre);
          o.real(40, i.radius);
        } else {
          o.code(0, "ARC");
          o.code(8, layer);
          look(true);
          o.point(10, i.centre);
          o.real(40, i.radius);
          o.real(50, i.start * 180 / M_PI);
          o.real(51, (i.start + i.sweep) * 180 / M_PI);
        }
        break;
      case Item::Kind::Polyline:
        o.code(0, "POLYLINE");
        o.code(8, layer);
        look(true);
        o.code(66, 1);
        o.point(10, gp_Pnt2d(0, 0));
        o.code(70, i.closed ? 1 : 0);
        for (const gp_Pnt2d& p : i.points) {
          o.code(0, "VERTEX");
          o.code(8, layer);
          o.point(10, p);
        }
        o.code(0, "SEQEND");
        o.code(8, layer);
        break;
      case Item::Kind::Text: {
        if (i.text.empty()) break;  // lane dxffix1: a text with nothing in it is only something unseen to trip over in the CAD
        const std::string written = dxfText(i.text);
        if (const auto parts = dxfParts(written); parts.size() > 1) {
          // One after the other on the same base line, each where the words before it end.
          Item part = i;
          part.text = written;
          gp_Pnt2d start, end;
          detail::textBaseline(part, s, start, end);
          part.points = {start};
          part.hAlign = part.vAlign = 0;
          for (const std::string& text : parts) {
            part.text = text;
            detail::textBaseline(part, s, start, end);
            o.code(0, "TEXT");
            o.code(8, layer);
            look(false);
            o.point(10, start);
            o.real(40, i.height * s);
            o.code(1, toShiftJis(text));
            o.real(50, i.angle * 180 / M_PI);
            part.points = {end};
          }
          break;
        }
        o.code(0, "TEXT");
        o.code(8, layer);
        look(false);
        o.point(10, i.points[0]);
        o.real(40, i.height * s);
        o.code(1, toShiftJis(written));
        o.real(50, i.angle * 180 / M_PI);
        const int v = i.vAlign == 1 ? 2 : i.vAlign == 2 ? 3 : 0;
        if (i.hAlign != 0 || v != 0) {
          o.code(72, i.hAlign);
          o.code(73, v);
          o.point(11, i.points[0]);
        }
        break;
      }
      case Item::Kind::Image: break;  // docs/233: pictures are not written to DXF
      case Item::Kind::Fill:
        for (const auto& t : detail::triangulate(i)) {
          o.code(0, "SOLID");
          o.code(8, layer);
          look(false);
          o.point(10, t[0]);
          o.point(11, t[1]);
          o.point(12, t[2]);
          o.point(13, t[2]);
        }
        break;
    }
  }
  o.code(0, "ENDSEC");
  o.code(0, "EOF");
  // UTF-8 path (a Japanese file or folder name; docs/125: a narrow path could not open them on Windows).
  return writeWholeFile(path, o.str());
}

}  // namespace sbr::draw
