// Lane importfuzz1 (docs/lanes/importfuzz1.md): right files broken in one place (tools/fuzz/run_each.py), and files too big
// or not files at all. What is opened from outside may not end the program, hold it without end, take all its memory, or come
// in with another shape without a word; the model that is open stays as it was.
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

#ifndef _WIN32
#include <sys/stat.h>
#endif

#include <BRepPrimAPI_MakeBox.hxx>
#include <nlohmann/json.hpp>

#include "TestHelpers.h"
#include "sbr/InputGuard.h"
#include "sbr/ReadWorker.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/Collada.h"
#include "sbr/geom/Dxf.h"
#include "sbr/geom/Jww.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Rhino3dm.h"
#include "sbr/geom/ShapeIO.h"

using namespace sbr;
using namespace sbr::doc;
using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {
std::string readAll(const std::string& path) {
  std::ifstream in(fs::u8path(path), std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
std::string writeTemp(const std::string& name, const std::string& bytes) {
  const std::string path = test::tempPath("importfuzz1_" + name);
  std::ofstream(fs::u8path(path), std::ios::binary | std::ios::trunc) << bytes;
  return path;
}
std::string with(std::string text, const std::string& was, const std::string& now) {
  const auto at = text.find(was);
  EXPECT_NE(at, std::string::npos) << was;
  return at == std::string::npos ? text : text.replace(at, was.size(), now);
}
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// Files read in the worker (sbr_cli) for the length of a test.
struct Apart {
  Apart() {
#ifdef SBR_READ_WORKER_PATH
    setReadWorker(SBR_READ_WORKER_PATH);
#endif
  }
  ~Apart() { setReadWorker(""); }
};

// A model with one box, and a command that is refused in words and changes nothing.
struct Home {
  Modeler m;
  api::CommandApi api{m};
  std::string was;
  Home() {
    const auto id = m.createRectangle(geom::SketchPlane::ground(), 910, 1820, "home");
    EXPECT_TRUE(id.ok() && m.extrude(*id, 2700).ok());
    was = serializeDocument(m.document());
  }
  json run(const std::string& command, json args) { return json::parse(api.execute(json{{"command", command}, {"args", std::move(args)}}.dump())); }
  std::string refusal(const std::string& command, json args) {
    const json answer = run(command, std::move(args));
    EXPECT_FALSE(answer.value("ok", false)) << command << " " << answer.dump();
    EXPECT_EQ(serializeDocument(m.document()), was) << command;
    return answer.value("error", std::string());
  }
};
const std::vector<std::pair<std::string, std::string>> kImports = {
    {"open", "a.sbr"}, {"import_dxf", "a.dxf"}, {"import_jww", "a.jww"}, {"import_dae", "a.dae"},
    {"import_step", "a.step"}, {"import_iges", "a.igs"}, {"import_brep", "a.brep"}, {"add_image_underlay", "a.png"}};
json argsFor(const std::string& command, const std::string& path) {
  json args = {{"path", path}};
  if (command == "open") args["discard"] = true;
  return args;
}

// --- a small DAE: one square of two triangles --------------------------------------------------------------------------
const char* const kDae = R"(<?xml version="1.0"?><COLLADA><asset><unit name="millimeter" meter="0.001"/><up_axis>Z_UP</up_axis></asset>
<library_geometries><geometry id="g"><mesh><source id="p"><float_array id="a" count="12">0 0 0 1000 0 0 1000 500 0 0 500 0</float_array>
<technique_common><accessor source="#a" count="4" stride="3"/></technique_common></source><vertices id="v"><input semantic="POSITION" source="#p"/></vertices>
<triangles count="2"><input semantic="VERTEX" source="#v" offset="0"/><p>0 1 2 0 2 3</p></triangles></mesh></geometry></library_geometries>
<library_visual_scenes><visual_scene id="s"><node name="floor"><instance_geometry url="#g"/></node></visual_scene></library_visual_scenes>
<scene><instance_visual_scene url="#s"/></scene></COLLADA>)";

// --- a small JWW: as test_robust1's ------------------------------------------------------------------------------------
struct Jww {
  std::string bytes = "JwwData.";
  int count = 1;
  template <class T>
  Jww& put(T v) { bytes.append(reinterpret_cast<const char*>(&v), sizeof v); return *this; }
  Jww() {
    put<std::uint32_t>(300);
    bytes.append(1 + 8, '\0');
    for (int g = 0; g < 16; ++g) {
      put<std::uint32_t>(0).put<std::uint32_t>(0).put(1.0).put<std::uint32_t>(0);
      bytes.append(128, '\0');
    }
    bytes.append(21 * 4 + 28 + 44 + 256 + 16 + 28 + 16 + 4 + 48 + 8 * 28 + 24 + 32 + 88 + 80 + 160 + 73 * 4 + 16 * 4 + 72 + 8 + 257 * 8 +
                     257 * 17 + 33 * 16 + 33 * 85 + 280 + 32 + 20 + 48, '\0');
  }
  Jww& object(const std::string& name) {
    put<std::uint16_t>(0xFFFF).put<std::uint16_t>(300).put<std::uint16_t>(static_cast<std::uint16_t>(name.size()));
    bytes += name;
    return put<std::uint32_t>(0).put<std::uint8_t>(1).put<std::uint16_t>(1).put<std::uint16_t>(0).put<std::uint16_t>(0).put<std::uint16_t>(0);
  }
  Jww& line(double a, double b, double c, double d) { return object("CDataSen").put(a).put(b).put(c).put(d); }
  Jww& circle(double r, double flat) { return object("CDataEnko").put(0.0).put(0.0).put(r).put(0.0).put(6.2831853).put(0.0).put(flat).put<std::uint32_t>(1); }
};

std::uint32_t crc(const std::string& bytes) {
  std::uint32_t c = 0xFFFFFFFFu;
  for (const char b : bytes) {
    c ^= static_cast<unsigned char>(b);
    for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
  }
  return c ^ 0xFFFFFFFFu;
}
std::string png(std::uint32_t wide, std::uint32_t high) {
  const auto big = [](std::uint32_t v) { return std::string{static_cast<char>(v >> 24), static_cast<char>(v >> 16), static_cast<char>(v >> 8), static_cast<char>(v)}; };
  const auto part = [&](const std::string& name, const std::string& data) { return big(static_cast<std::uint32_t>(data.size())) + name + data + big(crc(name + data)); };
  // 2 x 2, grey, one bit: two rows of two bytes, stored as they are
  const std::string rows("\x78\x01\x01\x04\x00\xFB\xFF\x00\x40\x00\x80\x01\x44\x00\xC1", 15);
  return std::string("\x89PNG\r\n\x1a\n", 8) + part("IHDR", big(wide) + big(high) + std::string("\x01\x00\x00\x00\x00", 5)) + part("IDAT", rows) + part("IEND", "");
}
}  // namespace

// The door: what is no file of a drawing is refused before anything reads it, whatever its ending, and quickly.
TEST(ImportFuzz1, WhatIsNotAFileIsRefusedAtTheDoor) {
  Home home;
  const std::string folder = test::tempPath("importfuzz1_folder");
  fs::create_directories(fs::u8path(folder));
  const std::string huge = writeTemp("huge.bin", "0");
  fs::resize_file(fs::u8path(huge), kMostFileBytes + 1);  // (a file with a hole: nothing is written)
  const auto from = std::chrono::steady_clock::now();
  for (const auto& [command, name] : kImports) {
    SCOPED_TRACE(command);
    EXPECT_FALSE(home.refusal(command, argsFor(command, folder)).empty());
    EXPECT_TRUE(has(home.refusal(command, argsFor(command, writeTemp("empty_" + name, ""))), "空"));
    EXPECT_TRUE(has(home.refusal(command, argsFor(command, huge)), "512 MB"));
#ifndef _WIN32
    const std::string pipe = test::tempPath("importfuzz1_pipe");
    fs::remove(fs::u8path(pipe));
    ASSERT_EQ(mkfifo(pipe.c_str(), 0600), 0);  // nobody writes: read, it was waited for without end
    EXPECT_TRUE(has(home.refusal(command, argsFor(command, pipe)), "ふつうのファイルではありません"));
    fs::remove(fs::u8path(pipe));
#endif
  }
  EXPECT_LT(std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(), 20.0);
  fs::remove(fs::u8path(huge));
}

// The worker reads what the reader here reads: the shapes to the last bit, the names, layers and colours, the report.
TEST(ImportFuzz1, ReadInTheWorkerAsHere) {
#ifndef SBR_READ_WORKER_PATH
  GTEST_SKIP() << "sbr_cli is not built";
#else
  Apart apart;
  const std::string dxf = writeTemp("same.dxf", "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n9\n$INSUNITS\n70\n4\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nLINE\n8\n通り芯\n10\n0.1\n20\n0\n11\n910.3\n21\n0\n"
                                                "0\nCIRCLE\n8\n柱\n10\n5\n20\n6\n40\n60\n0\nTEXT\n8\n柱\n1\nx\n0\nENDSEC\n0\nEOF\n");
  const std::string dae = test::tempPath("importfuzz1_same.dae");
  ASSERT_TRUE(geom::writeCollada({{BRepPrimAPI_MakeBox(100, 200, 300).Shape(), "箱", {1, 0, 0, 1}, {{1, {0, 1, 0, 1}}}}}, dae).ok());
  const std::string step = test::tempPath("importfuzz1_same.step");
  ASSERT_TRUE(geom::writeStep(BRepPrimAPI_MakeBox(100, 200, 300).Shape(), step).ok());
  const auto read = [&](const std::string& worker) {
    setReadWorker(worker);
    std::string all;
    const auto add = [&](const auto& parts, const std::string& report) {
      if (!parts) return void(all += parts.error());
      for (const auto& p : *parts) all += p.name + "|" + geom::shapeToBRepString(p.shape) + "\n";
      all += report + "\n";
    };
    geom::DxfImportReport lines;
    const auto drawn = geom::readDxf(dxf, {1.0, true, false}, &lines);
    add(drawn, lines.summary() + std::to_string(lines.unitsKnown));
    if (drawn) for (const auto& p : *drawn) all += p.layer + ",";
    geom::ColladaReport report;
    const auto boxes = geom::readCollada(dae, &report);
    add(boxes, report.summary());
    if (boxes) for (const auto& p : *boxes) all += std::to_string(p.color.r) + "," + std::to_string(p.faceColors.size());
    add(geom::readStepParts(step), "");
    return all;
  };
  const std::string here = read(""), there = read(SBR_READ_WORKER_PATH);
  EXPECT_TRUE(has(here, "通り芯") && has(here, "箱"));
  EXPECT_EQ(here, there);
#endif
}

// A reader that ends, goes round without end or takes all the memory does so where no work is open.
TEST(ImportFuzz1, AReaderThatDiesIsARefusal) {
#if !defined(SBR_READ_WORKER_PATH) || defined(_WIN32)
  GTEST_SKIP() << "needs sbr_cli and a shell";
#else
  Apart apart;
  Home home;
  const std::string file = writeTemp("any.brep", "DBRep_DrawableShape\n");
  const auto worker = [&](const std::string& does) {
    const std::string path = writeTemp("worker.sh", "#!/bin/sh\ngrep -q '\"hello\"' \"$2\" && exec '" + std::string(SBR_READ_WORKER_PATH) + "' \"$@\"\n" + does + "\n");  // (well itself: it is the file)
    fs::permissions(fs::u8path(path), fs::perms::owner_all);
    setReadWorker(path);
  };
  worker("kill -SEGV $$");
  EXPECT_TRUE(has(home.refusal("import_brep", {{"path", file}}), "壊れています"));
  worker("exit 0");  // no answer written
  EXPECT_TRUE(has(home.refusal("import_brep", {{"path", file}}), "受け取れません"));
  worker("printf 'SBRREAD1\\377\\377\\377\\377\\377\\377\\377\\177{' > \"$3\"");  // an answer that lies about its length
  EXPECT_TRUE(has(home.refusal("import_brep", {{"path", file}}), "受け取れません"));
  worker("exec sleep 1000");
  const auto from = std::chrono::steady_clock::now();
  EXPECT_TRUE(has(home.refusal("import_brep", {{"path", file}}), "読み終わりません"));
  EXPECT_LT(std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(), 90.0);
  setReadWorker("/no/such/program");  // none: read here, as before
  EXPECT_FALSE(home.refusal("import_brep", {{"path", file}}).empty());
#endif
}

// Lane base522: a worker an antivirus ends (or with a DLL gone) is not the file's fault: a good house was refused as broken. It is
// read here, and that is told; turned off on purpose it is no trouble.
TEST(ImportFuzz1, AWorkerNotLetRunRefusesNoGoodFile) {
  const std::string step = test::tempPath("importfuzz1_good.step");
  ASSERT_TRUE(geom::writeStep(BRepPrimAPI_MakeBox(100, 200, 300).Shape(), step).ok());
#ifdef _WIN32
  const std::string ends = "C:/Windows/System32/whoami.exe";  // starts, and ends with an error at these words
#else
  const std::string ends = "/bin/false";
#endif
  struct Off {
    ~Off() { setReadWorker(""); }
  } off;
  for (const auto& [worker, trouble] : {std::pair{ends, ReadWorkerTrouble::Stopped}, std::pair{std::string("/no/such/program"), ReadWorkerTrouble::NotStarted},
                                        std::pair{std::string(), ReadWorkerTrouble::None}}) {
    setReadWorker(worker);
    const auto read = geom::readStepParts(step);
    ASSERT_TRUE(read.ok()) << worker << ": " << read.error();
    EXPECT_EQ(read->size(), 1u);
    EXPECT_EQ(readWorkerTrouble(), trouble) << worker;
    EXPECT_EQ(has(readWorkerTroubleWords(), "sbr_cli.exe"), trouble != ReadWorkerTrouble::None);
    Home home;  // and an AI that reads it is told too
    const json answer = home.run("import_step", {{"path", step}});
    EXPECT_TRUE(answer.value("ok", false)) << answer.dump();
    EXPECT_EQ(has(answer.dump(), "sbr_cli.exe"), trouble != ReadWorkerTrouble::None) << answer.dump();
  }
#ifdef SBR_READ_WORKER_PATH
  // The worker well: a broken file is the file's fault, and no trouble is told.
  setReadWorker(SBR_READ_WORKER_PATH);
  EXPECT_FALSE(geom::readStepParts(writeTemp("bad.step", "ISO-10303-21;\nnothing\n")).ok());
  EXPECT_EQ(readWorkerTrouble(), ReadWorkerTrouble::None);
#endif
}

// A project file whose bytes changed after the save: a wall elsewhere opened without a word.
TEST(ImportFuzz1, AProjectChangedSinceItsSaveIsSaid) {
  Home home;
  const std::string path = test::tempPath("importfuzz1_kept.sbr");
  ASSERT_TRUE(saveDocument(home.m.document(), path, 0).ok());
  const std::string whole = readAll(path);
  ASSERT_TRUE(json::parse(whole)["app"].contains("sum"));
  const auto warningsOf = [&](const std::string& text, bool* opened = nullptr) {
    Document d;
    std::vector<std::string> warnings;
    const Status s = loadDocument(d, writeTemp("changed.sbr", text), &warnings, true);
    if (opened) *opened = s.ok();
    std::string all;
    for (const auto& w : warnings) all += w + "\n";
    return all;
  };
  EXPECT_EQ(warningsOf(whole), "");
  EXPECT_TRUE(has(warningsOf(with(whole, "910", "911")), "保存した後に中身が変わっています"));
  EXPECT_TRUE(has(warningsOf(whole + "\n"), "保存した後に中身が変わっています"));
  // Lane codereview21: broken, with the version before beside it: the way back is told once (the worker told it, and the reader here again).
  {
    Apart apart;
    const std::string broken = writeTemp("way.sbr", with(whole, "\"objects\"", "\"objectz\""));
    std::ofstream(fs::u8path(broken + ".bak1"), std::ios::binary) << whole;
    Document d;
    std::vector<std::string> warnings;
    const Status s = loadDocument(d, broken, &warnings, false);
    EXPECT_FALSE(s.ok());
    const std::string said = s.message(), words = "前に保存した版が残っています";
    ASSERT_TRUE(has(said, words)) << said;
    EXPECT_EQ(said.find(words), said.rfind(words)) << said;
    fs::remove(fs::u8path(broken + ".bak1"));
  }
  // A file from before the sum says nothing, and the same document saved twice is the same bytes.
  EXPECT_EQ(warningsOf(serializeDocument(home.m.document())), "");
  ASSERT_TRUE(saveDocument(home.m.document(), path, 0).ok());
  EXPECT_EQ(readAll(path), whole);
}

// COLLADA: a number that cannot be read moved every one after it up a place.
TEST(ImportFuzz1, ColladaNumbersAreAllReadOrItIsSaid) {
  const auto read = [](const std::string& text, geom::ColladaReport* report = nullptr) { return geom::readCollada(writeTemp("a.dae", text), report); };
  const auto right = read(kDae);
  ASSERT_TRUE(right.ok()) << right.error();
  for (const auto& [was, now] : std::vector<std::pair<std::string, std::string>>{
           {"1000 500 0", "x 500 0"}, {"1000 500 0", "1,5 500 0"}, {"1000 500 0", "1000 0"}, {"1000 500 0", "1000 500 0 7"},
           {"0 1 2 0 2 3", "0 1 1.5 0 2 3"}, {"meter=\"0.001\"", "meter=\"nan\""}, {"meter=\"0.001\"", "meter=\"-1\""}, {"meter=\"0.001\"", "meter=\"x\""}}) {
    const auto got = read(with(kDae, was, now));
    EXPECT_FALSE(got.ok()) << was << " -> " << now;
  }
  const std::string two = with(kDae, "<node name=\"floor\">", "<node name=\"a\"><instance_geometry url=\"#none\"/></node><node name=\"floor\">");
  for (const std::string& text : {two, with(kDae, "0 2 3</p>", "0 2</p>"), with(kDae, "0 2 3</p>", "0 2 9</p>"),
                                  with(two, "<instance_geometry url=\"#none\"/>", "<instance_node url=\"#none\"/>")}) {
    geom::ColladaReport report;
    const auto got = read(text, &report);
    EXPECT_TRUE(!got.ok() || !report.unsupported.empty()) << text;
  }
}

// Jw_cad: an arc that lost its size went, or became a circle, without a word.
TEST(ImportFuzz1, JwwArcsWithoutASizeAreSaid) {
  for (const auto& [r, flat] : std::vector<std::pair<double, double>>{{0.0, 1.0}, {-5.0, 1.0}, {100.0, 0.0}, {100.0, -0.5}}) {
    Jww f;
    f.put<std::uint16_t>(2).line(0, 0, 910, 0).circle(r, flat).put<std::uint16_t>(0);
    geom::JwwImportReport report;
    const auto read = geom::readJww(writeTemp("arc.jww", f.bytes), {true, false}, &report);
    ASSERT_TRUE(read.ok()) << read.error();
    EXPECT_EQ(read->size(), 1u) << r << " " << flat;
    EXPECT_EQ(report.omitted["arcs without a size"], 1) << r << " " << flat;
  }
}

// Pictures: whole, and no larger than is shown. The head of one says a billion points in 60 bytes.
TEST(ImportFuzz1, PicturesAreLookedAtBeforeTheyAreTaken) {
  const std::string right = png(2, 2);
  const PictureHead head = pictureHead(right);
  EXPECT_EQ(head.width, 2);
  EXPECT_EQ(head.height, 2);
  EXPECT_EQ(head.broken, "");
  Home home;
  const auto refused = [&](const std::string& bytes) { return home.refusal("add_image_underlay", {{"path", writeTemp("p.png", bytes)}}); };
  EXPECT_TRUE(has(refused(png(40000, 40000)), "大きすぎます"));
  EXPECT_TRUE(has(refused(right.substr(0, right.size() - 14)), "切れて"));
  std::string bit = right;
  bit[45] = static_cast<char>(bit[45] ^ 4);
  EXPECT_TRUE(has(refused(bit), "壊れて"));
  EXPECT_EQ(pictureHead(png(9933, 14043)).broken, "") << "an A1 sheet at 300 dpi";
  EXPECT_EQ(pictureHead(png(13244, 9362)).broken, "") << "an A1 sheet's half at 400 dpi";
  EXPECT_TRUE(home.run("add_image_underlay", {{"path", writeTemp("p.png", right)}}).value("ok", false));
}

// A client that never ends its line may not fill the memory: what is past the limit is passed over, and the next is answered.
TEST(ImportFuzz1, ALineHasAnEnd) {
  std::istringstream in(std::string("short\n") + std::string(5000, 'x') + "\nnext\n\nlast");
  std::string line;
  bool tooLong = false;
  ASSERT_TRUE(lineWithin(in, line, 1000, tooLong));
  EXPECT_EQ(line, "short");
  ASSERT_TRUE(lineWithin(in, line, 1000, tooLong));
  EXPECT_TRUE(tooLong && line.empty());
  ASSERT_TRUE(lineWithin(in, line, 1000, tooLong));
  EXPECT_TRUE(!tooLong && line == "next");
  ASSERT_TRUE(lineWithin(in, line, 1000, tooLong));
  EXPECT_EQ(line, "");
  ASSERT_TRUE(lineWithin(in, line, 1000, tooLong));
  EXPECT_EQ(line, "last");
  EXPECT_FALSE(lineWithin(in, line, 1000, tooLong));
  EXPECT_FALSE(wholeJson(writeTemp("deep.json", std::string(100000, '[') + std::string(100000, ']'))).ok());
  EXPECT_TRUE(wholeJson(writeTemp("flat.json", "{\"a\": [1, 2]}")).ok());
}

// An outline of very many corners held the app for minutes.
TEST(ImportFuzz1, AnOutlineHasAnEnd) {
  Home home;
  json many = json::array();
  for (int i = 0; i < 20000; ++i) many.push_back({i % 911, i, 0});
  const auto from = std::chrono::steady_clock::now();
  EXPECT_TRUE(has(home.refusal("create_polygon", {{"points", many}}), "at most 5000"));
  EXPECT_TRUE(has(home.refusal("batch", {{"commands", json::array({{{"command", "create_polygon"}, {"args", {{"points", many}}}}})}}), "at most 5000"));
  EXPECT_LT(std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(), 5.0);
  EXPECT_TRUE(home.run("create_curve", {{"points", json(many.begin(), many.begin() + 6000)}}).value("ok", false));
}

// DXF: the line where an entity begins is broken, and that entity went into the one before it without a word.
TEST(ImportFuzz1, ADxfEntityRunIntoAnotherIsSaid) {
  const std::string head = "0\nSECTION\n2\nHEADER\n9\n$INSUNITS\n70\n4\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n", line = "LINE\n8\nA\n10\n0\n20\n0\n11\n100\n21\n50\n";
  for (const char* second : {"0", "3"}) {
    geom::DxfImportReport report;
    const auto read = geom::readDxf(writeTemp("run.dxf", head + "0\n" + line + second + "\n" + line + "0\nENDSEC\n0\nEOF\n"), {1.0, true, false}, &report);
    ASSERT_TRUE(read.ok()) << read.error();
    EXPECT_EQ(report.incomplete(), read->size() != 2u) << report.summary();
  }
}

// 3DM: one object that cannot be read took all behind it along, and the rest came in as if that were the file. STEP, IGES: a
// face the kernel cannot make out is left out without a word.
TEST(ImportFuzz1, WhatIsLostOnTheWayIsSaid) {
  std::vector<geom::NamedShape> boxes;
  for (int i = 0; i < 3; ++i) boxes.push_back({BRepPrimAPI_MakeBox(gp_Pnt(i * 200.0, 0, 0), 100, 100, 100).Shape(), "b" + std::to_string(i), std::nullopt, {}});
  const std::string step = test::tempPath("importfuzz1_three.step");
  ASSERT_TRUE(geom::writeStepParts(boxes, step).ok());
  std::string missing = "?";
  ASSERT_TRUE(geom::readStepParts(step, &missing).ok());
  EXPECT_EQ(missing, "");
  const std::string text = readAll(step);
  const auto face = text.find("PLANE(");
  ASSERT_NE(face, std::string::npos);
  const auto bad = geom::readStepParts(writeTemp("bad.step", with(text, text.substr(face, 6), "POINT(")), &missing);
  EXPECT_TRUE(!bad.ok() || has(missing, "面 18 のうち")) << missing;
  const std::string iges = test::tempPath("importfuzz1_one.igs");
  ASSERT_TRUE(geom::writeIges(boxes[0].shape, iges).ok());
  missing = "?";
  ASSERT_TRUE(geom::readIges(iges, &missing).ok());
  EXPECT_EQ(missing, "");

  const std::string rhino = test::tempPath("importfuzz1_three.3dm");
  if (!geom::rhino3dmAvailable()) return;
  ASSERT_TRUE(geom::write3dm(boxes, rhino).ok());
  geom::Import3dmReport report;
  const auto whole = geom::read3dm(rhino, &report);
  ASSERT_TRUE(whole.ok()) << whole.error();
  EXPECT_EQ(whole->size(), 3u);
  EXPECT_FALSE(report.incomplete()) << report.summary();
  const std::string bytes = readAll(rhino);
  int silent = 0, lost = 0;
  for (std::size_t at = bytes.size() / 4; at < bytes.size(); at += bytes.size() / 60) {
    std::string broken = bytes;
    broken[at] = static_cast<char>(broken[at] ^ 0x55);
    geom::Import3dmReport said;
    const auto read = geom::read3dm(writeTemp("broken.3dm", broken), &said);
    if (!read || read->size() == 3) continue;
    ++lost;
    silent += said.incomplete() ? 0 : 1;
  }
  EXPECT_GT(lost, 0);
  EXPECT_EQ(silent, 0) << "of " << lost;
}

// A drawing of very many lines: refused at 100000 before; each line an object of its own took gigabytes.
TEST(ImportFuzz1, ADrawingOfManyLinesComesInByLayers) {
  std::string text = "0\nSECTION\n2\nENTITIES\n";
  for (int i = 0; i < 120000; ++i) {
    const std::string x = std::to_string(i % 1000), y = std::to_string(i / 1000);
    text += "0\nLINE\n8\nL" + std::to_string(i % 3) + "\n10\n" + x + "\n20\n" + y + "\n11\n" + x + ".5\n21\n" + y + "\n";
  }
  geom::DxfImportReport report;
  const auto read = geom::readDxf(writeTemp("many.dxf", text + "0\nENDSEC\n0\nEOF\n"), {}, &report);
  ASSERT_TRUE(read.ok()) << read.error();
  EXPECT_EQ(report.imported, 120000);
  EXPECT_EQ(read->size(), 3u);
  EXPECT_TRUE(has(report.summary(), "one object per layer")) << report.summary();
}
