// Lane robust1 (docs/lanes/robust1.md): files cut off or broken and arguments no person types. Nothing may end the
// program, go on without end, or lose the work without a word. Each test is a find of tools/fuzz or of reading the code.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <random>
#include <set>

#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include <BRepTools_WireExplorer.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Wire.hxx>
#include <gp.hxx>
#include <nlohmann/json.hpp>

#include "TestHelpers.h"
#include "sbr/InputGuard.h"
#include "sbr/api/CommandApi.h"
#include "sbr/api/McpServer.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/Collada.h"
#include "sbr/geom/Dxf.h"
#include "sbr/geom/Jww.h"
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
  const std::string path = test::tempPath("robust1_" + name);
  std::ofstream(fs::u8path(path), std::ios::binary | std::ios::trunc) << bytes;
  return path;
}
double secondsOf(const std::function<void()>& work) {
  const auto start = std::chrono::steady_clock::now();
  work();
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// Two boxes in a group and a joined pair: groups, recipes and shared shapes in one small file.
void smallModel(Modeler& m) {
  std::vector<ObjectId> ids;
  for (int i = 0; i < 4; ++i) {
    auto id = m.createRectangle(geom::SketchPlane::fromNormal(gp_Pnt(i * 700.0, 0, 0), gp::DZ()), 1000, 1000, "Box " + std::to_string(i));
    ASSERT_TRUE(id.ok());
    ASSERT_TRUE(m.extrude(*id, 1000).ok());
    ids.push_back(*id);
  }
  ASSERT_TRUE(m.boolean(BooleanKind::Union, {ids[0], ids[1]}).ok());
  ASSERT_TRUE(m.group({ids[2], ids[3]}).ok());
}
json smallFile() {
  Modeler m;
  smallModel(m);
  return json::parse(serializeDocument(m.document()));
}
std::string whyNot(const json& file) {
  Document d;
  const Status s = deserializeDocument(file.dump(), d);
  return s.ok() ? std::string() : s.message();
}
}  // namespace

// --- project files ----------------------------------------------------------------------

TEST(Robust1, ACutOffProjectFileIsRefusedAndTheOpenModelStays) {
  const std::string text = smallFile().dump(1);
  Modeler m;
  smallModel(m);
  const std::size_t before = m.document().objects().size();
  for (std::size_t part = 0; part < 60; ++part) {
    const std::string path = writeTemp("cut.sbr", text.substr(0, text.size() * part / 60));
    ASSERT_FALSE(m.load(path).ok()) << part;
    ASSERT_EQ(m.document().objects().size(), before);
  }
}

TEST(Robust1, GroupsInThemselvesAreRefused) {
  json file = smallFile();
  json* child = nullptr;
  for (json& o : file["objects"]) if (o.contains("parent")) child = &o;
  ASSERT_TRUE(child);
  const std::string parent = (*child)["parent"];
  for (json& o : file["objects"]) if (o["id"] == parent) o["parent"] = (*child)["id"];  // each in the other
  EXPECT_NE(whyNot(file).find("is in a group that is in it"), std::string::npos) << whyNot(file);
  json self = smallFile();
  self["objects"][0]["parent"] = self["objects"][0]["id"];
  EXPECT_NE(whyNot(self).find("is in a group that is in it"), std::string::npos) << whyNot(self);
}

TEST(Robust1, TwoObjectsOfOneIdAreRefusedNotHidden) {
  json file = smallFile();
  file["objects"][1]["id"] = file["objects"][0]["id"];
  for (json& o : file["objects"]) o.erase("parent");
  EXPECT_NE(whyNot(file).find("no id of its own"), std::string::npos) << whyNot(file);
}

TEST(Robust1, RecipesMadeFromThemselvesAreRefused) {
  const json placement = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
  const auto from = [&](int i) {
    return json{{"base", {{"type", "boolean"}, {"kind", "Union"}, {"operands", {{{"name", ""}, {"placement", placement}, {"ref", i}}}}}},
                {"modifiers", json::array()}};
  };
  json file = smallFile();
  file["version"] = 4;
  file["recipes"] = {from(1), from(0)};
  file["objects"][0]["recipe"] = from(0);
  EXPECT_NE(whyNot(file).find("made from itself"), std::string::npos) << whyNot(file);
}

TEST(Robust1, ComponentsPlacedInThemselvesAreRefused) {
  Modeler m;
  auto id = m.createRectangle(geom::SketchPlane::ground(), 500, 500);
  ASSERT_TRUE(m.extrude(*id, 500).ok());
  ASSERT_TRUE(m.makeComponent({*id}, "Part").ok());
  json file = json::parse(serializeDocument(m.document()));
  ASSERT_EQ(whyNot(file), "");
  json inside = file["objects"][0];
  inside["id"] = "inside";
  file["definitions"][0]["objects"].push_back(inside);
  EXPECT_NE(whyNot(file).find("placed in itself"), std::string::npos) << whyNot(file);
}

TEST(Robust1, TheKernelsRefusalsAreAnswersNotCrashes) {
  // A direction of no length: the kernel's failure is not a std::exception (OCCT 7) and went through every catch.
  json file = smallFile();
  for (json& o : file["objects"])
    if (o["recipe"]["base"]["type"] == "rectangle") o["recipe"]["base"]["plane"]["normal"] = {0, 0, 0};
  std::string why = "no answer";
  EXPECT_NO_THROW(why = whyNot(file));
  EXPECT_NE(why.find("Corrupt project file"), std::string::npos) << why;
  json flat = smallFile();
  flat["objects"][0]["transform"] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  EXPECT_NO_THROW(why = whyNot(flat));
  EXPECT_NE(why, "");
}

TEST(Robust1, WholeNumbersOutOfRangeAreNotCutToOthers) {
  Modeler m;
  ASSERT_TRUE(m.createRegularPolygon(geom::SketchPlane::ground(), 500, 6).ok());
  for (const json& sides : {json(1e300), json(4294967302LL), json(-1e19)}) {  // 2^32 + 6 was read as 6
    json file = json::parse(serializeDocument(m.document()));
    file["objects"][0]["recipe"]["base"]["sides"] = sides;
    EXPECT_NE(whyNot(file).find("out of range"), std::string::npos) << sides << ": " << whyNot(file);
  }
}

TEST(Robust1, DeepNestingIsRefusedBeforeItIsRead) {
  const std::string quoted = R"({"a": "[[[[", "b": "\"[[["})";  // outside the macro: MSVC misreads it there
  EXPECT_TRUE(jsonNestingWithin(quoted, 1));
  EXPECT_FALSE(jsonNestingWithin("[[1]]", 1));
  Document d;
  EXPECT_FALSE(deserializeDocument(std::string(3000000, '['), d).ok());
  EXPECT_FALSE(deserializeDocument(R"({"format":"SketchBRep","version":4,"objects":)" + std::string(1000000, '[') + std::string(1000000, ']') + "}", d).ok());
  // Flat as text, deep to read: each shared recipe made from the next one, 20000 of them.
  json file = smallFile();
  const auto made = [](int from) {
    return json{{"base", {{"type", "boolean"}, {"kind", "Union"}, {"operands", {{{"name", ""}, {"ref", from}, {"placement", {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}}}}}}},
                {"modifiers", json::array()}};
  };
  file["recipes"] = json::array();
  for (int i = 0; i < 20000; ++i) file["recipes"].push_back(made(i + 1));
  file["objects"][0]["recipe"] = made(0);
  EXPECT_NE(whyNot(file).find("nested too deep"), std::string::npos) << whyNot(file);
}

TEST(Robust1, BrokenValuesNeverEndTheProgram) {
  // A small, always the same part of what tools/fuzz does: one value of the file made another.
  const json seed = smallFile();
  std::mt19937 random(1224);
  const auto pick = [&](std::size_t n) { return std::uniform_int_distribution<std::size_t>(0, n - 1)(random); };
  const std::vector<json> strange = {nullptr, "", -1, 0, 1e300, -1e300, 1e9, 4294967296LL, json::array(), json::object(), true, "[[["};
  for (int n = 0; n < 300; ++n) {
    json file = seed;
    json* at = &file;
    while (at->is_structured() && !at->empty() && (at == &file || pick(6) != 0)) {
      auto it = at->begin();
      std::advance(it, static_cast<std::ptrdiff_t>(pick(at->size())));
      at = &*it;
    }
    if (at->is_string() && at->get_ref<const std::string&>().size() > 1000) continue;  // the kernel's own text: see robust1.md
    *at = strange[pick(strange.size())];
    Modeler m;
    const std::string path = writeTemp("value.sbr", file.dump());
    std::vector<std::string> warnings;
    if (!m.load(path, &warnings, n % 2 == 0).ok()) continue;
    for (const Object& o : m.document().objects()) (void)m.document().subtree(o.id), (void)m.document().displayColor(o);
    const Status saved = m.save(test::tempPath("robust1_value_again.sbr"));
    ASSERT_TRUE(saved.ok()) << n << ": " << saved.message();
  }
}

// --- saving ---------------------------------------------------------------------------------

TEST(Robust1, OneOddShapeDoesNotStopTheSaveOfAllTheOthers) {
  // An edge's range on a face made -1e12: the file opens, but the kernel cannot tell the volume of that shape.
  json file = smallFile();
  int odd = 0;
  for (json& shape : file["shapes"]) {
    std::string text = shape["brep"];
    const auto at = text.find(" 0 0 1000\n", text.find("\nTShapes "));
    if (at == std::string::npos) continue;
    text.replace(at, 9, " 0 0 -1000000000000");
    shape["brep"] = text;
    ++odd;
  }
  ASSERT_GT(odd, 0);
  for (const bool regenerate : {false, true}) {
    Modeler m;
    if (!m.load(writeTemp("odd.sbr", file.dump()), nullptr, regenerate).ok()) continue;  // refused: said, nothing lost
    const std::string path = test::tempPath("robust1_odd_again.sbr");
    const Status saved = m.save(path);
    ASSERT_TRUE(saved.ok()) << saved.message();
    Document back;
    ASSERT_TRUE(loadDocument(back, path, nullptr, false).ok());
    EXPECT_EQ(back.objects().size(), m.document().objects().size());
  }
}

TEST(Robust1, NamesWithBrokenLettersAreSavedAndRead) {
  Modeler m;
  auto id = m.createRectangle(geom::SketchPlane::ground(), 500, 500);
  Object o = *m.document().find(*id);
  o.name = "\x8A\xAA wall";  // Shift_JIS from another program
  o.layer = "\xE5\xA3";      // cut in the middle of a letter
  m.document().replace(o);
  const std::string path = test::tempPath("robust1_letters.sbr");
  ASSERT_NO_THROW(ASSERT_TRUE(m.save(path).ok()));
  Modeler back;
  ASSERT_TRUE(back.load(path).ok());
  EXPECT_EQ(back.document().objects().front().name, "\xEF\xBF\xBD\xEF\xBF\xBD wall");
}

TEST(Robust1, WhatCannotBeSaidInTheFileIsNamedAndTheOldFileStays) {
  Modeler m;
  auto id = m.createRectangle(geom::SketchPlane::ground(), 500, 500, "Slab");
  const std::string path = test::tempPath("robust1_nan.sbr");
  ASSERT_TRUE(m.save(path).ok());
  const std::string before = readAll(path);
  Object o = *m.document().find(*id);
  o.transform.SetTranslationPart(gp_Vec(std::numeric_limits<double>::quiet_NaN(), 0, 0));
  m.document().replace(o);
  const Status s = m.save(path);
  ASSERT_FALSE(s.ok());
  EXPECT_NE(s.message().find("'Slab'"), std::string::npos) << s.message();
  EXPECT_EQ(readAll(path), before);
  EXPECT_TRUE(test::halfWritten(path).empty());
}

TEST(Robust1, SavesThatFailDoNotPushTheOlderVersionsOut) {
  Modeler m;
  auto id = m.createRectangle(geom::SketchPlane::ground(), 500, 500, "One");
  const std::string path = test::tempPath("robust1_backups.sbr");
  for (int k = 1; k <= 3; ++k) fs::remove(backupPath(path, k));
  fs::remove(path);
  ASSERT_TRUE(m.save(path, 3).ok());
  ASSERT_TRUE(m.rename(*id, "Two").ok());
  ASSERT_TRUE(m.save(path, 3).ok());
  const std::string one = readAll(backupPath(path, 1)), two = readAll(path);
  ASSERT_NE(one.find("\"One\""), std::string::npos);
  Object o = *m.document().find(*id);
  o.transform.SetTranslationPart(gp_Vec(std::numeric_limits<double>::infinity(), 0, 0));
  m.document().replace(o);
  for (int k = 0; k < 4; ++k) ASSERT_FALSE(m.save(path, 3).ok());
  EXPECT_EQ(readAll(backupPath(path, 1)), one);
  EXPECT_EQ(readAll(path), two);
  EXPECT_FALSE(fs::exists(backupPath(path, 2)));
}

TEST(Robust1, AFileThatDoesNotOpenSaysWhereTheVersionBeforeIs) {
  const std::string path = writeTemp("lost.sbr", "{\"format\": \"Sketch");
  writeTemp("lost.sbr.bak1", "{}");
  Modeler m;
  const Status s = m.load(path);
  ASSERT_FALSE(s.ok());
  EXPECT_NE(s.message().find("lost.sbr.bak1"), std::string::npos) << s.message();
}

TEST(Robust1, APlaceThatCannotBeWrittenLeavesNothingHalfDone) {
  Modeler m;
  smallModel(m);
  const std::string folder = test::tempPath("robust1_folder.sbr");
  fs::create_directories(folder + "/in");  // a folder in the file's place: the last step fails
  EXPECT_FALSE(m.save(folder).ok());
  EXPECT_TRUE(test::halfWritten(folder).empty());
  EXPECT_FALSE(m.history().isClean());
  fs::remove_all(folder);
}

#ifndef _WIN32
TEST(Robust1, AProgramKilledWhileSavingLeavesAWholeFile) {
  Modeler small, large;
  smallModel(small);
  smallModel(large);
  for (int i = 0; i < 60; ++i) ASSERT_TRUE(large.createRectangle(geom::SketchPlane::ground(), 10.0 + i, 20).ok());
  const std::string path = test::tempPath("robust1_killed.sbr");
  ASSERT_TRUE(small.save(path).ok());
  const std::string a = readAll(path);
  ASSERT_TRUE(large.save(path).ok());
  const std::string b = readAll(path);
  // Each writes over what the other saved: said yes to, or the save asks first (docs/lanes/exchange2.md).
  EXPECT_FALSE(small.save(path).ok());
  const auto over = [&](Modeler& m) { return m.save(path, 0, nullptr, true).ok(); };
  int cut = 0;
  for (int n = 0; n < 25; ++n) {
    for (const fs::path& p : test::halfWritten(path)) fs::remove(p);
    const pid_t child = fork();
    ASSERT_GE(child, 0);
    if (child == 0) {
      for (;;) {
        over(small);
        over(large);
      }
    }
    // Stopped once a save is seen under way, a little later each time (a time alone, on a busy machine, may fall before
    // the first save writes anything).
    for (int w = 0; w < 200000 && test::halfWritten(path).empty(); ++w) usleep(100);
    usleep(static_cast<useconds_t>(n * 300));
    kill(child, SIGKILL);
    int status = 0;
    waitpid(child, &status, 0);
    const std::string now = readAll(path);
    ASSERT_TRUE(now == a || now == b) << n << ": " << now.size() << " bytes";
    cut += test::halfWritten(path).empty() ? 0 : 1;
  }
  EXPECT_GT(cut, 0);  // some were really stopped in the middle
  EXPECT_TRUE(over(small));  // and what they left is not in the way
  // A young one may be another window's save under way: it stays. An old one goes with the next save.
  for (const fs::path& p : test::halfWritten(path)) fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::hours(2));
  EXPECT_TRUE(over(small));
  EXPECT_TRUE(test::halfWritten(path).empty());
}

TEST(Robust1, AFullDiskLeavesTheOldFile) {
  Modeler m;
  smallModel(m);
  const std::string path = test::tempPath("robust1_full.sbr");
  ASSERT_TRUE(m.save(path).ok());
  const std::string before = readAll(path);
  const pid_t child = fork();
  ASSERT_GE(child, 0);
  if (child == 0) {
    std::signal(SIGXFSZ, SIG_IGN);  // past the limit a write fails, as on a full disk
    const rlimit limit{4096, 4096};
    setrlimit(RLIMIT_FSIZE, &limit);
    _exit(m.save(path).ok() ? 1 : !test::halfWritten(path).empty() ? 2 : 0);
  }
  int status = 0;
  waitpid(child, &status, 0);
  EXPECT_TRUE(WIFEXITED(status) && WEXITSTATUS(status) == 0) << status;
  EXPECT_EQ(readAll(path), before);
}

TEST(Robust1, ASaveThroughALinkWritesTheFileItNames) {
  Modeler m;
  smallModel(m);
  const std::string real = test::tempPath("robust1_real.sbr"), link = test::tempPath("robust1_link.sbr");
  fs::remove(real);
  fs::remove(link);
  ASSERT_TRUE(m.save(real).ok());
  fs::create_symlink(real, link);
  ASSERT_TRUE(m.createRectangle(geom::SketchPlane::ground(), 10, 20, "Added").ok());
  ASSERT_TRUE(m.save(link).ok());
  EXPECT_TRUE(fs::is_symlink(link));
  EXPECT_NE(readAll(real).find("\"Added\""), std::string::npos);
}
#endif

// --- shapes in files of others --------------------------------------------------------------
TEST(Robust1, ShapeTextCutOffAnywhereIsRefusedInTime) {
  Modeler m;
  smallModel(m);
  const std::string path = test::tempPath("robust1_shape.brep");
  ASSERT_TRUE(m.exportBrep(path).ok());
  const std::string whole = readAll(path);
  ASSERT_TRUE(geom::shapeFromBRepString(whole).ok());
  ASSERT_TRUE(geom::readBrep(path).ok());
  // The kernel's reader waited for ever for the numbers after the cut.
  const double seconds = secondsOf([&] {
    for (std::size_t i = 1; i < 60; ++i) {
      const std::string part = whole.substr(0, whole.size() * i / 60);
      EXPECT_FALSE(geom::shapeFromBRepString(part).ok()) << i;
      EXPECT_FALSE(geom::readBrep(writeTemp("cut.brep", part)).ok()) << i;
    }
  });
  EXPECT_LT(seconds, 60.0);
}

TEST(Robust1, ShapeTextNamingWhatItDoesNotHaveIsNotFatal) {
  Modeler m;
  smallModel(m);
  const std::string path = test::tempPath("robust1_names.brep");
  ASSERT_TRUE(m.exportBrep(path).ok());
  const std::string whole = readAll(path);
  // Every face's surface, then every edge's curve in space, made number 9999: neither is in the file.
  const auto broken = [&](const std::string& record, const std::string& before) {
    std::string text = whole;
    for (std::size_t at = text.find(record); at != std::string::npos; at = text.find(record, at + 1)) {
      const auto a = text.find(before, at + record.size());
      const auto from = a + before.size(), end = text.find(' ', from);
      if (a == std::string::npos || a > at + 40) continue;
      text.replace(from, end - from, "9999");
    }
    EXPECT_NE(text, whole) << record;
    return text;
  };
  const std::string noSurface = broken("\nFa\n", "1e-07 "), noCurve = broken("\nEd\n", "\n1  ");
  EXPECT_FALSE(geom::shapeFromBRepString(noSurface).ok());
  EXPECT_FALSE(geom::readBrep(writeTemp("nosurface.brep", noSurface)).ok());
  (void)geom::readBrep(writeTemp("nocurve.brep", noCurve));  // read or refused: an answer, not a crash
}

TEST(Robust1, StepAndIgesWithRecordsMissingAreRefusedNotFatal) {
  Modeler m;
  smallModel(m);
  const std::string step = test::tempPath("robust1_shape.step"), iges = test::tempPath("robust1_shape.igs");
  ASSERT_TRUE(m.exportStep(step).ok());
  ASSERT_TRUE(m.exportIges(iges).ok());
  ASSERT_TRUE(geom::readStepParts(step).ok());
  ASSERT_TRUE(geom::readIges(iges).ok());
  // The first point loses its coordinates: a null pointer in the kernel before.
  std::string text = readAll(step);
  for (int i = 0; i < 6; ++i) {
    const auto at = text.find("CARTESIAN_POINT('',(");
    ASSERT_NE(at, std::string::npos);
    text.replace(at, 20, "CARTESIAN_POINT('',$");
    const auto end = text.find(')', at + 20);
    text.erase(at + 20, end - at - 20 + 1);
  }
  auto parts = geom::readStepParts(writeTemp("broken.step", text));
  ASSERT_FALSE(parts.ok());
  EXPECT_NE(parts.error().find("STEP"), std::string::npos) << parts.error();
  std::string number = readAll(step);
  const auto line = number.find("= LINE(");
  ASSERT_NE(line, std::string::npos);
  number.replace(number.rfind('#', line), 2, "#1000000000000");
  EXPECT_FALSE(geom::readStepParts(writeTemp("number.step", number)).ok());
  const std::size_t before = m.document().objects().size();
  EXPECT_FALSE(m.importStep(test::tempPath("robust1_broken.step")).ok());
  EXPECT_EQ(before, m.document().objects().size());
}

// --- DXF ------------------------------------------------------------------------------------

namespace {
std::string dxf(const std::string& entities, const std::string& version = "AC1027", const std::string& codepage = "UTF-8") {
  return "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n" + version + "\n9\n$DWGCODEPAGE\n3\n" + codepage +
         "\n9\n$INSUNITS\n70\n4\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n" + entities + "0\nENDSEC\n0\nEOF\n";
}
std::string dxfLine(const std::string& layer, const std::string& x) {
  return "0\nLINE\n8\n" + layer + "\n10\n0\n20\n0\n11\n" + x + "\n21\n0\n";
}
}  // namespace

TEST(Robust1, DxfALongPolylineIsReadInTime) {
  std::string e = "0\nLWPOLYLINE\n8\n0\n90\n40000\n70\n0\n";
  for (int i = 0; i < 40000; ++i) e += "10\n" + std::to_string(i) + "\n20\n" + std::to_string(i % 2) + "\n";
  const std::string path = writeTemp("long.dxf", dxf(e));
  geom::DxfImportReport report;
  EXPECT_LT(secondsOf([&] { EXPECT_TRUE(geom::readDxf(path, {}, &report).ok()) << report.summary(); }), 30.0);
}

TEST(Robust1, DxfLongAndShortPolylinesAreJoinedTheSame) {
  // The long way of joining (over 1000 parts) and the short one, on a closed outline with arcs either way round.
  const auto read = [](int n, bool closed) {
    std::string e = "0\nLWPOLYLINE\n8\n0\n90\n" + std::to_string(n) + "\n70\n" + (closed ? "1" : "0") + "\n";
    for (int i = 0; i < n; ++i) {
      const double a = 2 * M_PI * i / n;
      e += "10\n" + std::to_string(100000 * std::cos(a)) + "\n20\n" + std::to_string(100000 * std::sin(a)) + "\n";
      if (i % 3) e += std::string("42\n") + (i % 3 == 1 ? "0.3" : "-0.3") + "\n";
    }
    auto parts = geom::readDxf(writeTemp("joined.dxf", dxf(e)), {}, nullptr);
    EXPECT_TRUE(parts.ok()) << parts.error();
    return parts.ok() ? parts->front().shape : TopoDS_Shape();
  };
  for (const bool closed : {false, true})
    for (const int n : {999, 1200}) {
      const TopoDS_Shape wire = read(n, closed);
      ASSERT_FALSE(wire.IsNull());
      EXPECT_EQ(wire.ShapeType(), TopAbs_WIRE);
      EXPECT_EQ(static_cast<bool>(wire.Closed()), closed) << n;
      TopTools_IndexedMapOfShape corners, edges;
      TopExp::MapShapes(wire, TopAbs_VERTEX, corners);
      TopExp::MapShapes(wire, TopAbs_EDGE, edges);
      EXPECT_EQ(corners.Extent(), n);
      EXPECT_EQ(edges.Extent(), closed ? n : n - 1);
      int walked = 0;  // from edge to edge without a gap, in the order drawn
      for (BRepTools_WireExplorer at(TopoDS::Wire(wire)); at.More(); at.Next()) ++walked;
      EXPECT_EQ(walked, edges.Extent()) << n << closed;
    }
}

TEST(Robust1, DxfTagsWithBrokenLettersCanBeSaved) {
  // Says UTF-8 (AutoCAD 2007 and later), written in Shift_JIS by another program: 壁.
  for (const char* codepage : {"UTF-8", "ANSI_932"}) {
    const std::string path = writeTemp("letters.dxf", dxf(dxfLine("\x95\xC7", "100") + dxfLine("\xE5\xBA\x8A", "200"), "AC1027", codepage));
    Modeler m;
    geom::DxfImportReport report;
    const auto ids = m.importDxf(path, {}, &report);
    ASSERT_TRUE(ids.ok()) << ids.error();
    std::set<std::string> tags;
    for (const Object& o : m.document().objects()) tags.insert(o.layer);
    EXPECT_TRUE(tags.count("\xE5\xBA\x8A")) << "a sound tag is left as it is";
    for (const std::string& t : tags) EXPECT_TRUE(validUtf8(t));
    if (std::string(codepage) == "ANSI_932") EXPECT_TRUE(tags.count("\xE5\xA3\x81"));
    EXPECT_FALSE(report.convertedFrom.empty());
    EXPECT_TRUE(m.save(test::tempPath("robust1_letters_dxf.sbr")).ok());
  }
}

TEST(Robust1, DxfCoordinatesOutOfRangeAreCountedNotDrawn) {
  const std::string path = writeTemp("huge.dxf", dxf(dxfLine("0", "1e300") + dxfLine("0", "100")));
  geom::DxfImportReport report;
  const auto parts = geom::readDxf(path, {}, &report);
  ASSERT_TRUE(parts.ok());
  EXPECT_EQ(parts->size(), 1u);
  EXPECT_EQ(report.omitted["LINE (coordinates out of range)"], 1);
  Modeler m;
  EXPECT_FALSE(m.importDxf(path, {}).ok());  // not whole: nothing in without saying so
  EXPECT_TRUE(m.document().objects().empty());
}

// --- JWW ------------------------------------------------------------------------------------

namespace {
// A Jw_cad file of version 3.00 (the oldest read: the shortest records), its header all zeros.
struct Jww {
  std::string bytes;
  std::map<std::string, int> classes;
  int count = 1;
  template <class T>
  Jww& put(T v) { bytes.append(reinterpret_cast<const char*>(&v), sizeof v); return *this; }
  Jww() {
    bytes = "JwwData.";
    put<std::uint32_t>(300);
    const std::size_t head = 1 + 8 + 16 * (8 + 8 + 4 + 128) + 21 * 4 + 28 + 44 + 256 + 16 + 28 + 16 + 4 + 48 + 8 * 28 + 24 + 32 + 88 + 80 +
                             160 + 73 * 4 + 16 * 4 + 72 + 8 + 257 * 8 + 257 * 17 + 33 * 16 + 33 * 85 + 280 + 32 + 20 + 48;
    bytes.append(head, '\0');
  }
  Jww& base() { return put<std::uint32_t>(0).put<std::uint8_t>(1).put<std::uint16_t>(1).put<std::uint16_t>(0).put<std::uint16_t>(0).put<std::uint16_t>(0); }
  Jww& object(const std::string& name) {
    const auto it = classes.find(name);
    if (it != classes.end()) {
      put<std::uint16_t>(static_cast<std::uint16_t>(0x8000 | it->second));
    } else {
      put<std::uint16_t>(0xFFFF).put<std::uint16_t>(300).put<std::uint16_t>(static_cast<std::uint16_t>(name.size()));
      bytes += name;
      classes[name] = count++;
    }
    ++count;
    return base();
  }
  Jww& line(double x0, double y0, double x1, double y1) { return object("CDataSen").put(x0).put(y0).put(x1).put(y1); }
  Jww& block(std::uint32_t number) { return object("CDataBlock").put(0.0).put(0.0).put(1.0).put(1.0).put(0.0).put(number); }
  Jww& define(std::uint32_t number, std::uint16_t inside) {
    return object("CDataList").put(number).put<std::uint32_t>(0).put<std::uint32_t>(0).put<std::uint8_t>(0).put(inside);
  }
};
}  // namespace

TEST(Robust1, JwwCutOffAnywhereIsRefused) {
  Jww f;
  f.put<std::uint16_t>(2).line(0, 0, 100, 0);
  f.object("CDataMoji");
  for (int k = 0; k < 4; ++k) f.put(0.0);
  f.put<std::uint32_t>(0);
  for (int k = 0; k < 4; ++k) f.put(0.0);
  f.put<std::uint8_t>(0).put<std::uint8_t>(0);  // two empty texts, the last byte of the cut file (read one past its end)
  const std::string cut = f.bytes;
  f.put<std::uint16_t>(0);
  const auto whole = geom::readJww(writeTemp("whole.jww", f.bytes), {true, false});
  ASSERT_TRUE(whole.ok()) << whole.error();
  EXPECT_EQ(whole->size(), 1u);
  EXPECT_FALSE(geom::readJww(writeTemp("cut.jww", cut), {true, false}).ok());
  for (std::size_t n = 0; n < cut.size(); n += cut.size() / 97) EXPECT_FALSE(geom::readJww(writeTemp("cut.jww", cut.substr(0, n)), {true, false}).ok());
}

TEST(Robust1, JwwDefinitionsInDefinitionsWithoutEndAreRefused) {
  Jww f;
  f.put<std::uint16_t>(0).put<std::uint16_t>(1);
  for (std::uint32_t k = 0; k < 200000; ++k) f.define(k, 1);
  EXPECT_FALSE(geom::readJww(writeTemp("nested.jww", f.bytes), {true, false}).ok());
}

TEST(Robust1, JwwBlocksOfBlocksHaveAnEnd) {
  Jww f;
  f.put<std::uint16_t>(1).block(1).put<std::uint16_t>(14);
  for (std::uint32_t k = 1; k <= 14; ++k) {
    f.define(k, 12);
    for (int i = 0; i < 12; ++i) k < 14 ? f.block(k + 1) : f.line(0, 0, 0, 0);  // 12^14 of nothing
  }
  std::string why;
  EXPECT_LT(secondsOf([&] { why = geom::readJww(writeTemp("many.jww", f.bytes), {true, false}).error(); }), 30.0);
  EXPECT_NE(why.find("import limit"), std::string::npos) << why;
}

TEST(Robust1, JwwWhatIsLeftOutIsCounted) {
  Jww f;
  f.put<std::uint16_t>(4).line(0, 0, 100, 0).line(std::numeric_limits<double>::quiet_NaN(), 0, 1, 1).line(0, 0, 1e300, 0).block(1);
  f.put<std::uint16_t>(1).define(1, 1).block(1);  // a block in itself
  geom::JwwImportReport report;
  const std::string path = writeTemp("left.jww", f.bytes);
  const auto parts = geom::readJww(path, {true, false}, &report);
  ASSERT_TRUE(parts.ok()) << parts.error();
  EXPECT_EQ(parts->size(), 1u);
  EXPECT_EQ(report.omitted["broken coordinates"], 2);
  EXPECT_EQ(report.omitted["blocks in themselves or nested too deep"], 1);
  EXPECT_FALSE(geom::readJww(path).ok());  // not whole: refused unless asked
}

// --- COLLADA --------------------------------------------------------------------------------

namespace {
std::string dae(const std::string& nodes, const std::string& mesh, const std::string& array = "0 0 0 1000 0 0 0 1000 0") {
  return "<COLLADA><asset><unit name=\"mm\" meter=\"0.001\"/><up_axis>Z_UP</up_axis></asset><library_geometries><geometry id=\"g\"><mesh>"
         "<source id=\"p\"><float_array>" + array + "</float_array></source><vertices id=\"v\"><input semantic=\"POSITION\" source=\"#p\"/></vertices>" +
         mesh + "</mesh></geometry></library_geometries><library_visual_scenes><visual_scene id=\"s\">" + nodes +
         "</visual_scene></library_visual_scenes><scene><instance_visual_scene url=\"#s\"/></scene></COLLADA>";
}
const std::string kPlaced = "<node id=\"a\"><instance_geometry url=\"#g\"/></node>";
std::string triangle(const std::string& offset = "0") {
  return "<triangles><input semantic=\"VERTEX\" source=\"#v\" offset=\"" + offset + "\"/><p>0 1 2</p></triangles>";
}
std::string daeError(const std::string& text) {
  std::string why;
  EXPECT_LT(secondsOf([&] { const auto r = geom::readCollada(writeTemp("broken.dae", text)); why = r.ok() ? "" : r.error(); }), 30.0);
  return why;
}
}  // namespace

TEST(Robust1, ColladaBrokenPartsHaveAnAnswerInTime) {
  EXPECT_EQ(daeError(dae(kPlaced, triangle())), "");
  EXPECT_NE(daeError(dae(kPlaced, triangle("2147483647"))), "");
  EXPECT_NE(daeError(dae(kPlaced, triangle(), "0 0 0 nan 0 0 0 1000 0")), "");
  EXPECT_NE(daeError(dae(kPlaced, triangle(), "0 0 0 1e300 0 0 0 1000 0")), "");
  std::string deep;
  for (int i = 0; i < 300000; ++i) deep += "<a>";
  EXPECT_NE(daeError(deep), "");
  EXPECT_NE(daeError("<COLLADA>" + std::string(3000000, '&') + "</COLLADA>"), "");
  // Forty nodes, each placing the next twice: 2^40.
  std::string many;
  for (int i = 0; i < 40; ++i) {
    const std::string next = "<instance_node url=\"#n" + std::to_string(i + 1) + "\"/>";
    many += "<node id=\"n" + std::to_string(i) + "\">" + next + next + "</node>";
  }
  EXPECT_NE(daeError(dae(many + "<node id=\"n40\"/>", "")), "");
}

TEST(Robust1, ColladaFacesWithMissingCornersAreCounted) {
  const std::string mesh = "<polylist><input semantic=\"VERTEX\" source=\"#v\" offset=\"0\"/><vcount>3 2147483647 2147483647</vcount><p>0 1 2</p></polylist>";
  geom::ColladaReport report;
  const auto parts = geom::readCollada(writeTemp("corners.dae", dae(kPlaced, mesh)), &report);
  ASSERT_TRUE(parts.ok()) << parts.error();
  EXPECT_EQ(report.unsupported["faces with missing corners"], 1);
}

// --- commands -------------------------------------------------------------------------------

TEST(Robust1, EveryMcpMessageIsAnswered) {
  Modeler m;
  api::CommandApi api(m);
  api::McpServer server([&](const std::string& q) { (void)api.effectOf(q); return api.execute(q); });
  const auto isError = [&](const std::string& message) {
    std::optional<std::string> answer;
    EXPECT_NO_THROW(answer = server.handle(message)) << message.substr(0, 200);
    if (!answer) return false;
    const json a = json::parse(*answer, nullptr, false);
    return a.is_object() && (a.contains("error") || (a.contains("result") && a["result"].value("isError", false)));
  };
  EXPECT_TRUE(isError(R"({"id":1,"method":5})"));
  EXPECT_TRUE(isError(R"({"id":1,"method":"tools/call","params":[1,2]})"));
  EXPECT_TRUE(isError(R"({"id":1,"method":"tools/call","params":{"name":7}})"));
  EXPECT_TRUE(isError(R"({"id":1,"method":"tools/call","params":{"name":"create_box","arguments":"x"}})"));
  EXPECT_TRUE(isError(R"({"id":1,"method":"initialize","params":{"protocolVersion":3}})"));
  EXPECT_TRUE(isError(R"({"id":1,"method":"tools/call","params":{"name":"batch","arguments":{"commands":[{"command":3},{"command":null},4]}}})"));
  EXPECT_TRUE(isError(R"({"id":1,"method":"tools/call","params":{"name":"layout_storey","arguments":{"preview":"yes"}}})"));
  EXPECT_TRUE(isError(R"({"id":1,"method":"tools/call","params":{"name":"batch","arguments":)" + std::string(500000, '[') + std::string(500000, ']') + "}}"));
  EXPECT_TRUE(isError("{\"id\":1,\"method\":\"\xFF\xFE\"}"));
  EXPECT_NO_THROW(EXPECT_FALSE(json::parse(api.execute(R"({"command":5})")).value("ok", true)));
}

TEST(Robust1, NumbersNoBuildingHasAreRefusedByEveryCommand) {
  Modeler m;
  api::CommandApi api(m);
  const auto run = [&](const json& command) { return json::parse(api.execute(command.dump())); };
  const json huge = run({{"command", "create_box"}, {"args", {{"origin", {0, 0, 0}}, {"width", 1e300}, {"depth", 100}, {"height", 100}}}});
  EXPECT_FALSE(huge.value("ok", true));
  EXPECT_NE(huge["error"].get<std::string>().find("'width'"), std::string::npos) << huge;
  EXPECT_TRUE(m.document().objects().empty());
  EXPECT_TRUE(run({{"command", "create_box"}, {"args", {{"origin", {0, 0, 0}}, {"width", 1e6}, {"depth", 100}, {"height", 100}}}}).value("ok", false));
}

TEST(Robust1, OpenTellsWhatCouldNotBeRead) {
  json file = smallFile();
  file["images"]["0000"] = {{"name", "plan.png"}, {"data", "AAAA"}};  // not the picture its name says
  Modeler m;
  api::CommandApi api(m);
  const json r = json::parse(api.execute(json{{"command", "open"}, {"args", {{"path", writeTemp("image.sbr", file.dump())}}}}.dump()));
  ASSERT_TRUE(r.value("ok", false)) << r;
  ASSERT_TRUE(r["result"].contains("warnings")) << r;
  EXPECT_NE(r["result"]["warnings"][0].get<std::string>().find("plan.png"), std::string::npos);
}
