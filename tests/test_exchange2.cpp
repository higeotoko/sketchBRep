// Lane exchange2 (docs/lanes/exchange2.md): a sheet's lines, words and fills keep their own colours, widths and dashes in
// the DXF and the JWW, as the PDF draws them.
#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"
#include "sbr/geom/Jww.h"

using namespace sbr;
using draw::Item;

namespace {
draw::Sheet blank() {
  draw::Sheet s;
  s.title = "試し";
  s.scale = 100;
  s.paper = "A3";
  s.paperWidth = 420;
  s.paperHeight = 297;
  return s;
}
Item line(double y, int rgb = -1, double width = 0, int dash = 0, draw::Pen pen = draw::Pen::Visible) {
  Item i;
  i.pen = pen;
  i.points = {gp_Pnt2d(1000, y), gp_Pnt2d(5000, y)};
  i.rgb = rgb, i.width = width, i.dash = dash;
  return i;
}
Item circle(double sweep, int rgb, int dash) {
  Item i;
  i.kind = Item::Kind::Arc;
  i.centre = gp_Pnt2d(9000, 9000);
  i.radius = 500;
  i.sweep = sweep;
  i.rgb = rgb, i.dash = dash;
  return i;
}
Item words(int rgb) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = draw::Pen::Text;
  i.points = {gp_Pnt2d(2000, 8000)};
  i.text = "室名";
  i.rgb = rgb;
  return i;
}
Item fill(int rgb) {
  Item i;
  i.kind = Item::Kind::Fill;
  i.pen = draw::Pen::Fill;
  i.points = {gp_Pnt2d(0, 0), gp_Pnt2d(900, 0), gp_Pnt2d(0, 900)};
  i.rgb = rgb;
  return i;
}
std::string bytesOf(const std::filesystem::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
struct Temp {
  std::filesystem::path at;
  explicit Temp(const char* name) : at(std::filesystem::temp_directory_path() / name) {}
  ~Temp() {
    std::error_code gone;
    std::filesystem::remove(at, gone);
  }
};
struct Entity {
  std::string kind;
  std::map<int, std::string> codes;
};
// The DXF's entities, and its line types' dashes.
std::vector<Entity> entitiesOf(const std::string& text, std::map<std::string, std::vector<double>>& dashes) {
  std::vector<Entity> out;
  std::stringstream in(text);
  std::string code, value, kind, name;
  bool entities = false;
  while (std::getline(in, code) && std::getline(in, value)) {
    const int c = std::stoi(code);
    if (c == 2 && value == "ENTITIES") entities = true;
    if (c == 0) {
      kind = value;
      if (entities && value != "ENDSEC" && value != "EOF") out.push_back({value, {}});
    } else if (entities && !out.empty()) {
      out.back().codes.emplace(c, value);
    } else if (kind == "LTYPE") {
      if (c == 2) dashes[name = value];
      if (c == 49) dashes[name].push_back(std::abs(std::stod(value)));
    }
  }
  return out;
}
}  // namespace

TEST(Exchange2, TheDxfKeepsEachItemsColorAndDashes) {
  draw::Sheet sheet = blank();
  sheet.items = {line(0), line(100, 0x8C8C8C, 0.09), line(200, 0xC8C8C8), line(300, 0x0050B0, 0, 3), circle(2 * M_PI, 0xC00000, 2), circle(1, 0x008000, 1), words(0x8C8C8C), fill(0xE0E0E0)};
  const Temp file("sbr_exchange2_look.dxf");
  ASSERT_TRUE(draw::writeDxf(sheet, file.at.u8string()));
  std::map<std::string, std::vector<double>> dashes;
  const auto e = entitiesOf(bytesOf(file.at), dashes);
  ASSERT_EQ(e.size(), 8u);
  const auto is = [&](std::size_t n, const char* kind, const char* color, const char* type) {
    const auto of = [&](int c) { return e[n].codes.count(c) ? e[n].codes.at(c) : std::string(); };
    EXPECT_EQ(e[n].kind, kind) << n;
    EXPECT_EQ(of(62), color) << n;
    EXPECT_EQ(of(6), type) << n;
  };
  is(0, "SOLID", "9", "");  // the fills first: nothing before one is covered by it
  is(1, "LINE", "", "");
  is(2, "LINE", "8", "");  // a pale line stays pale (it was 7: black on paper)
  is(3, "LINE", "9", "");
  is(4, "LINE", "5", "DASHED");
  is(5, "CIRCLE", "1", "DOT");
  is(6, "ARC", "3", "DIVIDE");
  is(7, "TEXT", "8", "");
}

// A pen's dashes on paper are the PDF's.
TEST(Exchange2, TheDxfHasEachPensDashes) {
  draw::Sheet sheet = blank();
  for (int p = 0; p < draw::kPenCount; ++p) sheet.items.push_back(line(p * 100, -1, 0, 0, static_cast<draw::Pen>(p)));
  const Temp file("sbr_exchange2_dashes.dxf");
  ASSERT_TRUE(draw::writeDxf(sheet, file.at.u8string()));
  const std::string text = bytesOf(file.at);
  std::map<std::string, std::vector<double>> dashes;
  entitiesOf(text, dashes);
  std::map<std::string, std::string> typeOf;
  std::stringstream in(text);
  std::string code, value, kind, name;
  while (std::getline(in, code) && std::getline(in, value)) {
    if (code == "0") kind = value;
    if (kind == "LAYER" && code == "2") name = value;
    if (kind == "LAYER" && code == "6") typeOf[name] = value;
  }
  for (int p = 0; p < draw::kPenCount; ++p) {
    const draw::Pen pen = static_cast<draw::Pen>(p);
    std::vector<double> paper = dashes[typeOf.at(draw::penLayerName(pen))];
    for (double& d : paper) d /= sheet.scale;
    const std::vector<double> want = draw::penDashes(pen);
    ASSERT_EQ(paper.size(), want.size()) << draw::penLayerName(pen);
    for (std::size_t k = 0; k < want.size(); ++k) EXPECT_NEAR(paper[k], want[k], 1e-6) << draw::penLayerName(pen);
  }
}

// Each pen's line prints as wide in the JWW as in the PDF (the 見え掛かり were 0.18 mm there, 0.25 in the PDF).
TEST(Exchange2, TheJwwPrintsEachPenAsWideAsThePdf) {
  const Temp file("sbr_exchange2_widths.jww");
  for (int p = 0; p < draw::kPenCount; ++p) {
    const draw::Pen pen = static_cast<draw::Pen>(p);
    // Fills have no line; the insulation's blue, 1 mm wide, is a colour of its own (100 + 17).
    if (pen == draw::Pen::Fill) continue;
    draw::Sheet sheet = blank();
    sheet.items = {line(0, -1, 0, 0, pen)};
    ASSERT_TRUE(draw::writeJww(sheet, file.at.u8string()));
    const std::string b = bytesOf(file.at);
    std::uint16_t color = 0;
    std::memcpy(&color, b.data() + b.find("CDataSen") + 8 + 5, 2);
    if (pen == draw::Pen::Insulation) {
      EXPECT_EQ(color, 117);
      continue;
    }
    ASSERT_TRUE(color >= 1 && color <= 9) << draw::penLayerName(pen);
    // The colours' table on paper (colour, width in 1/100 mm, point radius; 16 bytes each) stands before the line types.
    const char types[] = "\x99\x99\x99\x99\x04\x00\x00\x00\x01\x00\x00\x00\x05\x00\x00\x00";
    const std::size_t at = b.find(std::string(types, 16));
    ASSERT_NE(at, std::string::npos);
    std::uint32_t width = 0;
    std::memcpy(&width, b.data() + at - 160 + 16 * color + 4, 4);
    EXPECT_NEAR(width / 100.0, draw::penWidth(pen), 0.005) << draw::penLayerName(pen);
  }
}

// Jw_cad's extended line colours (100 + n), each given its colour and printed width in the file's own table.
TEST(Exchange2, TheJwwKeepsEachItemsColorAndWidth) {
  draw::Sheet sheet = blank();
  sheet.items = {line(0), line(100, 0x8C8C8C, 0.09), line(200, 0x8C8C8C, 0.09), line(300, -1, 0.35), circle(2 * M_PI, 0xC00000, 2), words(0x112233), fill(0x102030)};
  const Temp file("sbr_exchange2_look.jww");
  ASSERT_TRUE(draw::writeJww(sheet, file.at.u8string()));
  const std::string b = bytesOf(file.at);
  const auto u16 = [&](std::size_t at) { std::uint16_t v = 0; std::memcpy(&v, b.data() + at, 2); return v; };
  const auto u32 = [&](std::size_t at) { std::uint32_t v = 0; std::memcpy(&v, b.data() + at, 4); return v; };
  // Every element's line type and colour: the first of a class after its name, the others after the class's 2 byte mark.
  const auto first = [&](const char* name) { return b.find(name) + std::strlen(name); };
  const std::size_t base = 4 + 1 + 2 + 2 + 2 + 2 + 2, sen = first("CDataSen");
  const auto color = [&](std::size_t at) { return u16(at + 5); };
  EXPECT_EQ(color(sen), 2);  // the pen's own
  const std::size_t step = base + 32 + 2;
  const std::uint16_t pale = color(sen + step);
  EXPECT_EQ(pale, 117);
  EXPECT_EQ(color(sen + 2 * step), pale);
  EXPECT_EQ(color(sen + 3 * step), 118);
  const std::size_t arc = first("CDataEnko");
  EXPECT_EQ(color(arc), 119);
  EXPECT_EQ(static_cast<unsigned char>(b[arc + 4]), 4);  // its dots
  EXPECT_EQ(color(first("CDataMoji")), 120);
  const std::size_t solid = first("CDataSolid");
  EXPECT_EQ(color(solid), 10);
  EXPECT_EQ(u32(solid + base + 64), 0x00302010u);  // the fill's colour as Windows keeps one
  // The table printed by: name, colour, width in 1/100 mm.
  const auto row = [&](const char* name) { const std::size_t at = b.find(name) + std::strlen(name); return std::make_pair(u32(at), u32(at + 4)); };
  EXPECT_EQ(row("SBR17"), std::make_pair(0x008C8C8Cu, 9u));
  EXPECT_EQ(row("SBR18"), std::make_pair(0u, 35u));
  EXPECT_EQ(row("SBR19").first, 0x000000C0u);
  EXPECT_EQ(row("SBR20").first, 0x00332211u);
  geom::JwwImportReport report;
  EXPECT_TRUE(geom::readJww(file.at.u8string(), {true, false}, &report));
  EXPECT_EQ(report.imported, 5);
}
