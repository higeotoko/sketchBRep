// Lane dxffix1 (docs/lanes/dxffix1.md): the words of the drawings in the DXF and JWW files. Both hold their text in
// Shift_JIS (code page 932): a character without a code there came out as 「?」 (or, on Windows, as a look-alike that says
// something else: bh² -> bh2). Every word of the examples' sheets is written, read back from the files and compared.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/TextEncoding.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
const std::filesystem::path kSource = SBR_SOURCE_DIR;

json lookup(const json& saved, const std::string& path) {
  std::stringstream in(path);
  std::string part;
  std::getline(in, part, '.');
  json v = saved.at(part);
  while (std::getline(in, part, '.')) v = v.is_array() ? json(v.at(std::stoul(part))) : json(v.at(part));
  return v;
}
json substitute(const json& v, const json& saved) {
  if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') return lookup(saved, v.get<std::string>().substr(1));
  json out = v;
  if (v.is_array() || v.is_object())
    for (auto& x : out) x = substitute(x, saved);
  return out;
}
// An example house as its script makes it (as test_forms1.cpp makes it).
void example(doc::Modeler& m, const std::string& name) {
  static const std::set<std::string> skipped = {"save", "save_copy", "open", "select", "set_view", "preview", "permit_checks",
                                                "check_drawing_set", "check_frame", "check_structure", "check_foundation",
                                                "check_wall_quantity", "column_n_values", "take_off", "area_table"};
  std::ifstream file(kSource / "tools" / "examples" / ("example_" + name + "_calls.json"), std::ios::binary);
  ASSERT_TRUE(file) << name;
  const json calls = json::parse(file);
  api::CommandApi api(m);
  json saved = json::object();
  for (const auto& c : calls) {
    const std::string tool = c.at("tool");
    bool skip = skipped.count(tool) > 0;
    for (const char* p : {"ui_", "export_", "capture_", "render_", "send_"}) skip = skip || tool.rfind(p, 0) == 0;
    if (skip) continue;
    json args;
    try {
      args = substitute(c.value("args", json::object()), saved);
    } catch (const std::exception&) {
      continue;
    }
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
    if (r.value("ok", false) && c.contains("save")) saved[c.at("save").get<std::string>()] = r.value("result", json());
  }
}
std::string bytesOf(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
// The words of the TEXT entities of a DXF, as UTF-8. Every line pairs a code with its value: words that broke a line
// would put the pairs out of step.
std::vector<std::string> dxfWords(const std::string& text) {
  std::vector<std::string> out;
  std::stringstream in(text);
  std::string code, value, entity;
  while (std::getline(in, code) && std::getline(in, value)) {
    if (code.empty() || code.find_first_not_of("0123456789") != std::string::npos) {
      ADD_FAILURE() << "not a group code: " << code;
      return out;
    }
    if (code == "0") entity = value;
    if (code != "1" || entity != "TEXT") continue;
    const auto utf8 = fromShiftJis(value);
    EXPECT_TRUE(utf8) << "not Shift_JIS";
    EXPECT_LE(value.size(), 255u) << (utf8 ? *utf8 : value);
    out.push_back(utf8.value_or(""));
  }
  return out;
}
int countOf(const std::string& text, const std::string& what) {
  int n = 0;
  for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size())) ++n;
  return n;
}
int lost(const std::string& utf8) { return countOf(utf8, "?") + countOf(utf8, "〓"); }
std::string jwwString(const std::string& s) {
  std::string out;
  if (s.size() < 0xFF) return std::string(1, static_cast<char>(s.size())) + s;
  out.push_back(static_cast<char>(0xFF));
  out.push_back(static_cast<char>(s.size() & 0xFF));
  out.push_back(static_cast<char>(s.size() >> 8));
  return out + s;
}

void everyWordIsRead(const std::string& name, const std::string& purpose) {
  doc::Modeler m;
  example(m, name);
  doc::DrawingSetSpec spec;
  spec.purpose = purpose;
  spec.paper = "A3";
  const auto set = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(set) << set.error();
  ASSERT_GT(set->sheets.size(), 20u);
  const auto dir = std::filesystem::temp_directory_path() / ("sbr_dxffix1_" + name + purpose);
  std::filesystem::create_directories(dir);
  std::map<std::string, std::string> bad;  // the word -> how it was read back
  std::size_t words = 0;
  for (std::size_t k = 0; k < set->sheets.size(); ++k) {
    const draw::Sheet& sheet = set->sheets[k];
    ASSERT_TRUE(draw::writeDxf(sheet, (dir / "a.dxf").u8string()));
    ASSERT_TRUE(draw::writeJww(sheet, (dir / "a.jww").u8string()));
    const std::vector<std::string> dxf = dxfWords(bytesOf(dir / "a.dxf"));
    const std::string jww = bytesOf(dir / "a.jww");
    std::vector<std::string> given;
    // The fills' pen is Jw_cad's colour 9, which it does not print: for fills only (solids of their own colour), no line.
    for (const draw::Item& i : sheet.items)
      EXPECT_TRUE(i.pen != draw::Pen::Fill || i.kind == draw::Item::Kind::Fill) << set->names[k];
    for (const draw::Item& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text && !i.text.empty()) given.push_back(i.text);
    std::size_t at = 0;  // a picture's note may follow the sheet's own words
    for (std::size_t w = 0; w < given.size(); ++w) {
      ++words;
      const std::string wanted = cadText(given[w]);
      std::string read;  // a long text is in parts, one after the other
      while (at < dxf.size() && (read.empty() || (read.size() < wanted.size() && wanted.compare(0, read.size(), read) == 0))) read += dxf[at++];
      ASSERT_EQ(read, wanted) << set->names[k];
      if (lost(read) != lost(given[w])) bad[given[w]] = read;
      const std::string sjis = toShiftJis(given[w]);
      EXPECT_NE(jww.find(jwwString(sjis)), std::string::npos) << given[w];
    }
  }
  std::filesystem::remove_all(dir);
  EXPECT_GT(words, 1000u);
  std::string list;
  for (const auto& [was, read] : bad) list += "\n  " + was + "  ->  " + read;
  EXPECT_TRUE(bad.empty()) << bad.size() << " words lost a character:" << list.substr(0, 6000);
}
}  // namespace

TEST(DxfFix1, ExampleFConstruction) { everyWordIsRead("f", "construction"); }
TEST(DxfFix1, ExampleGConstruction) { everyWordIsRead("g", "construction"); }
TEST(DxfFix1, ExampleHConstruction) { everyWordIsRead("h", "construction"); }
TEST(DxfFix1, ExampleIConstruction) { everyWordIsRead("i", "construction"); }
TEST(DxfFix1, ExampleNConstruction) { everyWordIsRead("n", "construction"); }
TEST(DxfFix1, ExampleHKeep) { everyWordIsRead("h", "keep"); }

// Every character the drawings' code can say, in any house: the string literals of the core's sources.
TEST(DxfFix1, TheAppsOwnWordsAreAllWritten) {
  std::map<std::string, std::string> bad;
  std::size_t read = 0;
  for (const auto& f : std::filesystem::directory_iterator(kSource / "src" / "core" / "src")) {
    if (f.path().extension() != ".cpp" || f.path().filename() == "TextEncoding.cpp") continue;
    std::stringstream in(bytesOf(f.path()));
    for (std::string line; std::getline(in, line);) {
      for (std::size_t open = line.find('"'); open != std::string::npos;) {
        std::size_t close = open + 1;
        while (close < line.size() && line[close] != '"') close += line[close] == '\\' ? 2 : 1;
        if (close >= line.size()) break;
        const std::string s = line.substr(open + 1, close - open - 1);
        open = line.find('"', close + 1);
        if (std::all_of(s.begin(), s.end(), [](unsigned char c) { return c < 0x80; })) continue;
        ++read;
        const auto back = fromShiftJis(toShiftJis(s));
        ASSERT_TRUE(back) << s;
        if (lost(*back) != lost(s)) bad[s] = *back;
      }
    }
  }
  EXPECT_GT(read, 5000u);
  std::string list;
  for (const auto& [was, now] : bad) list += "\n  " + was + "  ->  " + now;
  EXPECT_TRUE(bad.empty()) << bad.size() << list.substr(0, 6000);
}

// How each kind of character is written, the same on every computer.
TEST(DxfFix1, EachCharacterHasAReadableWay) {
  const std::vector<std::pair<std::string, std::string>> cases = {
      {"床面積 19.87 m²", "床面積 19.87 ㎡"}, {"kN/m²", "kN/㎡"}, {"120 cm²・N/mm²", "120 cm2・N/mm2"}, {"340 m³/h", "340 m3/h"},
      {"9.8 m/s²", "9.8 m/s2"}, {"Z＝bh²/6", "Z＝bh＾2/6"}, {"((l/75.05)² + u²/1.3)", "((l/75.05)＾2 + u＾2/1.3)"},
      {"10⁻³", "10＾-3"}, {"m⁻²", "m＾-2"}, {"10¹²", "10＾12"}, {"⁴√(12l²)", "4乗根(12l＾2)"}, {"㎠・㎥", "cm2・m3"},
      {"GL−100", "GL－100"}, {"P1–P2", "P1－P2"}, {"0〜1820", "0～1820"}, {"― —", "― ―"}, {"1/28 ≤ d ≥ 2", "1/28 ≦ d ≧ 2"},
      {"申請 › 敷地 ▸ 塀", "申請 ＞ 敷地 ＞ 塀"}, {"n·A·h", "n・A・h"}, {"Ø13 ϕ9 ø10", "φ13 φ9 φ10"}, {"Ⓐ ㉑ ㊿ ⓪", "(A) (21) (50) (0)"},
      {"μ µ ¥100", "μ μ ￥100"}, {"Café", "Cafe"}, {"か\xE3\x82\x99 は\xE3\x82\x9A ウ\xE3\x82\x99 ホ\xE3\x82\x9A", "が ぱ ヴ ポ"},
      {"x^2 ^u", "x＾2 ＾u"}, {"上\n下\t右", "上 下 右"}, {"①±0 ㎡ 髙﨑 φ ℃ ㈱ №", "①±0 ㎡ 髙﨑 φ ℃ ㈱ №"}, {"a?b", "a?b"}};
  for (const auto& [given, wanted] : cases) {
    EXPECT_EQ(cadText(given), wanted) << given;
    EXPECT_EQ(fromShiftJis(toShiftJis(given)).value_or("(bad)"), wanted) << given;
  }
  // A kanji neither file has: 〓, and told.
  std::vector<std::string> without;
  EXPECT_EQ(cadText("𠮷田 𠮷子 😀", &without), "〓田 〓子 〓");
  EXPECT_EQ(without, (std::vector<std::string>{"𠮷", "😀"}));
  EXPECT_EQ(cadText("平面図", &(without = {})), "平面図");
  EXPECT_TRUE(without.empty());
}

// A text over the 255 bytes of an R12 string: in parts on one line, each beginning where the one before ends.
TEST(DxfFix1, ALongTextIsWrittenInParts) {
  draw::Sheet sheet;
  sheet.scale = 50;
  sheet.paperWidth = 420;
  sheet.paperHeight = 297;
  draw::Item i;
  i.kind = draw::Item::Kind::Text;
  i.pen = draw::Pen::Text;
  i.height = 2.5;
  i.angle = 0;
  i.points = {gp_Pnt2d(1000, 2000)};
  for (int k = 0; k < 20; ++k) i.text += "壁量の根拠は告示1100号の第三です。";  // 34 bytes each
  sheet.items = {i};
  const auto path = std::filesystem::temp_directory_path() / "sbr_dxffix1_long.dxf";
  ASSERT_TRUE(draw::writeDxf(sheet, path.u8string()));
  std::stringstream in(bytesOf(path));
  std::string code, value, entity, all;
  std::vector<double> x;
  std::vector<std::size_t> bytes;
  while (std::getline(in, code) && std::getline(in, value)) {
    if (code == "0") entity = value;
    if (entity != "TEXT") continue;
    if (code == "10") x.push_back(std::stod(value));
    if (code == "20") EXPECT_NEAR(std::stod(value), 2000, 1e-6);
    if (code == "1") bytes.push_back(value.size()), all += fromShiftJis(value).value_or("");
  }
  EXPECT_EQ(all, i.text);
  ASSERT_EQ(bytes, (std::vector<std::size_t>{238, 238, 204}));  // after a 「。」
  ASSERT_EQ(x.size(), 3u);
  EXPECT_NEAR(x[0], 1000, 1e-6);
  EXPECT_NEAR(x[1] - x[0], 238 * 0.5 * 2.5 * 50, 1e-6);  // half a height to a byte
  EXPECT_NEAR(x[2] - x[1], 238 * 0.5 * 2.5 * 50, 1e-6);
  std::filesystem::remove(path);
}

// The DXF as AutoCAD reads it: a Japanese big font in the text style (without one it has no Japanese characters), the
// names of the layers and line types R12 takes, 「%%」 and a line feed in a word harmless; the JWW's words the same.
TEST(DxfFix1, TheFilesKeepTheirFormatsRules) {
  draw::Sheet sheet;
  sheet.title = "試し";
  sheet.scale = 100;
  sheet.paper = "A3";
  sheet.paperWidth = 420;
  sheet.paperHeight = 297;
  for (const char* t : {"湿度 50%%d", "一行目\n二行目", "𠮷田邸"}) {
    draw::Item i;
    i.kind = draw::Item::Kind::Text;
    i.pen = draw::Pen::Text;
    i.height = 3;
    i.points = {gp_Pnt2d(1000, 1000)};
    i.text = t;
    sheet.items.push_back(i);
  }
  const auto path = std::filesystem::temp_directory_path() / "sbr_dxffix1_rules.dxf";
  ASSERT_TRUE(draw::writeDxf(sheet, path.u8string()));
  const std::string text = bytesOf(path);
  EXPECT_EQ(dxfWords(text), (std::vector<std::string>{"湿度 50％％d", "一行目 二行目", "〓田邸"}));
  EXPECT_NE(text.find("\n3\ntxt\n4\nextfont2.shx\n"), std::string::npos);
  EXPECT_EQ(draw::charactersNotWritten({sheet}), std::vector<std::string>{"𠮷"});
  std::stringstream in(text);
  std::string code, value, entity;
  std::set<std::string> layers, types;
  while (std::getline(in, code) && std::getline(in, value)) {
    if (code == "0") entity = value;
    if (code == "2" && entity == "LAYER") layers.insert(value);
    if (code == "2" && entity == "LTYPE") types.insert(value);
    if (code == "6") EXPECT_TRUE(types.count(value)) << value;
    if (code == "8") EXPECT_TRUE(layers.count(value)) << value;
  }
  EXPECT_EQ(layers.size(), static_cast<std::size_t>(draw::kPenCount));
  for (const auto& names : {layers, types})
    for (const std::string& n : names)
      EXPECT_TRUE(!n.empty() && n.size() <= 31 && n.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789$-_") == std::string::npos) << n;
  std::filesystem::remove(path);
}
