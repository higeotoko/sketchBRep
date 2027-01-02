// Lane worksafe1 (docs/lanes/worksafe1.md): a person's work does not go without a word: opening over changes not saved,
// saving elsewhere, writing over a file that is there, a file of a newer version, a broken .3dm.
#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"

using nlohmann::json;
namespace fs = std::filesystem;
using namespace sbr;

namespace {
class WorkSafe1 : public ::testing::Test {
 protected:
  doc::Modeler m;
  api::CommandApi api{m};
  fs::path dir;

  void SetUp() override {
    dir = fs::u8path(::testing::TempDir()) / fs::u8path(u8"仕事を守る") / ::testing::UnitTest::GetInstance()->current_test_info()->name();
    fs::remove_all(dir);
    fs::create_directories(dir);
  }
  void TearDown() override {
    std::error_code ec;
    fs::remove_all(dir, ec);
  }
  std::string at(const std::string& name) const { return (dir / fs::u8path(name)).u8string(); }
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << " " << r.dump();
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << " " << r.dump();
    return r.value("error", std::string());
  }
  void box() {
    static int n = 0;
    ok("create_box", {{"origin", {2000.0 * ++n, 0, 0}}, {"width", 1000}, {"depth", 800}, {"height", 600}});
  }
  std::string bytes(const std::string& path) const {
    std::ifstream in(fs::u8path(path), std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
  }
  void put(const std::string& path, const std::string& text) const { std::ofstream(fs::u8path(path), std::ios::binary) << text; }
  std::size_t count() const { return m.document().objects().size(); }
};
}  // namespace

// 1. open over changes not saved.
TEST_F(WorkSafe1, OpenIsRefusedOverChangesNotSaved) {
  box();
  ok("save", {{"path", at("a.sbr")}});
  ok("open", {{"path", at("a.sbr")}});  // nothing would go
  box();
  EXPECT_NE(refused("open", {{"path", at("a.sbr")}}).find("保存していない変更"), std::string::npos);
  EXPECT_EQ(count(), 2u);
  EXPECT_TRUE(ok("undo")["undone"].get<bool>());  // the steps are there too
  ok("redo");
  ok("open", {{"path", at("a.sbr")}, {"discard", true}});
  EXPECT_EQ(count(), 1u);
  EXPECT_TRUE(m.history().isClean());
}

TEST_F(WorkSafe1, OpenInABatchLooksAtTheBatchToo) {
  box();
  ok("save", {{"path", at("a.sbr")}});
  const json open = {{"command", "open"}, {"args", {{"path", at("a.sbr")}}}};
  const json make = {{"command", "create_box"}, {"args", {{"origin", {0, 5000, 0}}, {"width", 10}, {"depth", 10}, {"height", 10}}}};
  const json r = ok("batch", {{"atomic", false}, {"commands", {make, open}}});
  EXPECT_FALSE(r["results"][1].value("ok", true)) << r.dump();
  EXPECT_EQ(count(), 2u);
  // A preview never opens; with the changes saved first, a batch may.
  EXPECT_FALSE(call("preview", {{"commands", {open}}}).value("ok", true));
  const json saved = ok("batch", {{"atomic", false}, {"commands", {json{{"command", "save"}, {"args", {{"path", at("a.sbr")}}}}, open}}});
  EXPECT_TRUE(saved["results"][1].value("ok", false)) << saved.dump();
  EXPECT_EQ(count(), 2u);
}

// 2. a save elsewhere is a copy: the file the work belongs to is still not saved.
TEST_F(WorkSafe1, SavingElsewhereDoesNotMarkTheFileSaved) {
  box();
  ok("save", {{"path", at("mine.sbr")}});  // a new model's first save: its file from now on
  EXPECT_TRUE(m.history().isClean());
  box();
  const std::string before = bytes(at("mine.sbr"));
  const json r = ok("save", {{"path", at("other.sbr")}});
  EXPECT_FALSE(m.history().isClean());
  EXPECT_EQ(bytes(at("mine.sbr")), before);
  EXPECT_EQ(fs::u8path(m.loadedPath()), fs::u8path(at("mine.sbr")));
  EXPECT_TRUE(r.value("copy", false)) << r.dump();
  EXPECT_NE(r.dump().find("mine.sbr"), std::string::npos) << r.dump();
  doc::Modeler other;
  ASSERT_TRUE(other.load(at("other.sbr")));
  EXPECT_EQ(other.document().objects().size(), 2u);
  const json again = ok("save", {{"path", at("mine.sbr")}});
  EXPECT_FALSE(again.contains("copy"));
  EXPECT_TRUE(m.history().isClean());
  // Nothing changed since: a save elsewhere leaves it saved.
  ok("save", {{"path", at("third.sbr")}});
  EXPECT_TRUE(m.history().isClean());
}

// 3. a file that is there.
TEST_F(WorkSafe1, AFileThatIsThereIsNotWrittenOver) {
  box();
  const std::vector<std::pair<std::string, std::string>> writers = {
      {"export_step", "a.step"}, {"export_iges", "a.igs"}, {"export_brep", "a.brep"}, {"export_stl", "a.stl"}, {"export_dae", "a.dae"},
      {"export_gltf", "a.glb"},  {"export_gltf", "a.gltf"}, {"export_ifc", "a.ifc"}, {"export_drawing", "a.dxf"}, {"export_drawing", "a.jww"},
      {"save", "a.sbr"}};
  for (const auto& [command, name] : writers) {
    SCOPED_TRACE(name);
    json args = {{"path", at(name)}};
    if (command == "export_drawing") args["kind"] = "elevation", args["side"] = 0;
    put(at(name), "another's work");
    EXPECT_NE(refused(command, args).find("replace"), std::string::npos);
    EXPECT_EQ(bytes(at(name)), "another's work");
    args["replace"] = true;
    const json r = ok(command, args);
    EXPECT_NE(bytes(at(name)), "another's work");
    EXPECT_EQ(r.value("kept", std::string()), doc::backupPath(at(name), 1)) << r.dump();
    EXPECT_EQ(bytes(doc::backupPath(at(name), 1)), "another's work");
    // Written again: what this session wrote itself is not kept, so the other's stays.
    ok(command, args);
    EXPECT_EQ(bytes(doc::backupPath(at(name), 1)), "another's work");
  }
  // glTF's second file.
  put(at("b.bin"), "another's work");
  refused("export_gltf", {{"path", at("b.gltf")}});
  EXPECT_EQ(bytes(at("b.bin")), "another's work");
  EXPECT_FALSE(fs::exists(fs::u8path(at("b.gltf"))));
}

TEST_F(WorkSafe1, AnotherExtensionIsRefused) {
  box();
  for (const char* command : {"export_step", "export_iges", "export_brep", "export_stl", "export_dae", "export_gltf", "export_ifc", "export_3dm", "export_skp", "save", "save_copy"}) {
    SCOPED_TRACE(command);
    const std::string why = refused(command, {{"path", at("letter.docx")}, {"replace", true}});
    EXPECT_NE(why.find("."), std::string::npos);
    EXPECT_FALSE(fs::exists(fs::u8path(at("letter.docx"))));
  }
}

TEST_F(WorkSafe1, AFailedExportLeavesTheFileAsItWas) {
  put(at("a.step"), "another's work");
  refused("export_step", {{"path", at("a.step")}, {"replace", true}});  // an empty model: nothing to write
  EXPECT_EQ(bytes(at("a.step")), "another's work");
  EXPECT_EQ(std::distance(fs::directory_iterator(dir), fs::directory_iterator()), 1);
}

TEST_F(WorkSafe1, ACopyReplacesOnlyWhenTold) {
  box();
  ok("save_copy", {{"path", at("c.sbr")}});
  const std::string first = bytes(at("c.sbr"));
  box();
  refused("save_copy", {{"path", at("c.sbr")}});
  EXPECT_EQ(bytes(at("c.sbr")), first);
  ok("save_copy", {{"path", at("c.sbr")}, {"replace", true}});
  EXPECT_NE(bytes(at("c.sbr")), first);
  EXPECT_FALSE(m.history().isClean());
}

// 4. a file of a newer version.
TEST_F(WorkSafe1, AFileOfANewerVersionIsSaidAndAskedAbout) {
  box();
  ok("save", {{"path", at("a.sbr")}});
  json file = json::parse(bytes(at("a.sbr")));
  ASSERT_TRUE(file.contains("app")) << "the version that wrote it";
  file["app"]["contents"] = file["app"]["contents"].get<int>() + 1;
  file["app"]["version"] = "9.9.9";
  put(at("new.sbr"), file.dump());
  const std::string before = bytes(at("new.sbr"));
  const json opened = ok("open", {{"path", at("new.sbr")}});
  EXPECT_NE(opened.value("warnings", json::array()).dump().find("9.9.9"), std::string::npos) << opened.dump();
  box();
  EXPECT_NE(refused("save", {{"path", at("new.sbr")}}).find("新しい版"), std::string::npos);
  EXPECT_EQ(bytes(at("new.sbr")), before);
  ok("save", {{"path", at("new.sbr")}, {"replace", true}});
  EXPECT_EQ(bytes(doc::backupPath(at("new.sbr"), 1)), before);
  ok("save", {{"path", at("new.sbr")}});  // asked once: it is this version's file now
  // An older file says nothing and is saved as ever.
  file.erase("app");
  put(at("old.sbr"), file.dump());
  const json old = ok("open", {{"path", at("old.sbr")}});
  EXPECT_FALSE(old.contains("warnings")) << old.dump();
  ok("save", {{"path", at("old.sbr")}});
}

TEST_F(WorkSafe1, WhatThisVersionDoesNotKnowIsSaidAtEveryLevel) {
  box();
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  ok("set_site_boundary", {{"points", {{0, 9000}, {12000, 9000}, {12000, 18000}, {0, 18000}}}, {"source", "test"}});
  ok("save", {{"path", at("a.sbr")}});
  const json opened = ok("open", {{"path", at("a.sbr")}});
  EXPECT_FALSE(opened.contains("warnings")) << opened.dump();
  json file = json::parse(bytes(at("a.sbr")));
  file["objects"][0]["futureInObject"] = 1;
  file["levels"][0]["futureInLevel"] = 1;
  file["siteBoundary"]["futureInSite"] = 1;
  file["futureTop"] = 1;
  put(at("b.sbr"), file.dump());
  const std::string said = ok("open", {{"path", at("b.sbr")}}).value("warnings", json::array()).dump();
  for (const char* key : {"futureInObject", "futureInLevel", "futureInSite", "futureTop"}) EXPECT_NE(said.find(key), std::string::npos) << key << " " << said;
}

// How a file of a newer version is told: one more item a version writes goes with one more in kNativeFormatContents.
TEST(WorkSafe1Format, TheItemsAndTheirCountGoTogether) {
  std::uint64_t hash = 1469598103934665603ull;
  for (const unsigned char c : doc::nativeFormatItems()) hash = (hash ^ c) * 1099511628211ull;
  EXPECT_EQ(doc::kNativeFormatContents, 3);  // (1: without the sill check and the wall lines' inputs; 2: with them, before the two lines of the app were joined)
  EXPECT_EQ(hash, 9524196494012824734ull) << "another set of items is saved: raise kNativeFormatContents by one, and put both here";
}

// The files of the two lines of the app before: contents 1 has neither `sillCheck` nor `wallLineInputs` (and no "app" at all in older ones), 2 may
// have them. They open without a word, what is not there is 「未入力」 (empty), and nothing is taken over from the model open before.
TEST_F(WorkSafe1, TheFilesOfContents1And2Open) {
  box();
  ok("save", {{"path", at("now.sbr")}});
  const json now = json::parse(bytes(at("now.sbr")));
  EXPECT_EQ(now.at("app").at("contents"), 3);
  const auto older = [&](int contents, const json& lines, const json& sill) {
    json file = now;
    file["app"].erase("sum");
    if (contents == 0) file.erase("app");
    else file["app"]["contents"] = contents;
    file.erase("wallLineInputs"), file.erase("sillCheck");
    if (!lines.is_null()) file["wallLineInputs"] = lines.dump();
    if (!sill.is_null()) file["sillCheck"] = sill.dump();
    put(at("old.sbr"), file.dump(1));
    return ok("open", {{"path", at("old.sbr")}});
  };
  const json lines = {{"s_source", "架空の資料"}};
  const json with = older(2, lines, json{{"note", "x"}});
  EXPECT_FALSE(with.contains("warnings")) << with.dump();
  EXPECT_EQ(m.document().settings().wallLineInputs, lines.dump());
  EXPECT_EQ(m.document().settings().sillCheck, R"({"note":"x"})");
  for (const int contents : {1, 0, 2}) {  // (opened over the one that has them)
    const json plain = older(contents, nullptr, nullptr);
    EXPECT_FALSE(plain.contains("warnings")) << contents << plain.dump();
    EXPECT_EQ(count(), 1u);
    EXPECT_EQ(m.document().settings().wallLineInputs, "{}") << contents;
    EXPECT_EQ(m.document().settings().sillCheck, "{}") << contents;
    ok("save", {{"path", at("again" + std::to_string(contents) + ".sbr")}});
    EXPECT_EQ(json::parse(bytes(at("again" + std::to_string(contents) + ".sbr"))).at("app").at("contents"), 3);
    older(2, lines, nullptr);
  }
  // A newer one's is said.
  EXPECT_TRUE(older(4, nullptr, nullptr).contains("warnings"));
}

// 5. A broken file is refused in words, in a short time, and the model stays.
TEST_F(WorkSafe1, ABrokenRhinoFileIsRefused) {
  box();
  if (!call("export_3dm", {{"path", at("a.3dm")}}).value("ok", false)) GTEST_SKIP() << "built without openNURBS";
  const std::string whole = bytes(at("a.3dm"));
  const auto little = [](std::uint64_t v, int n) {
    std::string s;
    for (int i = 0; i < n; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff);
    return s;
  };
  const auto refusedSoon = [&](const std::string& text) {
    put(at("b.3dm"), text);
    const auto from = std::chrono::steady_clock::now();
    EXPECT_FALSE(refused("import_3dm", {{"path", at("b.3dm")}}).empty());
    EXPECT_LT(std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(), 10.0);
    EXPECT_EQ(count(), 1u);
  };
  // The list of views (0x20008037): its count.
  const auto views = whole.find(little(0x20008037u, 4));
  ASSERT_NE(views, std::string::npos);
  for (const std::uint64_t many : {0x7fffffffull, 0x0000ffffull, 0xffffffffull}) {
    std::string v = whole;
    refusedSoon(v.replace(views + 12, 4, little(many, 4)));
  }
  // The length of the first table: far past the end of the file.
  const auto table = whole.find(little(0x10000014u, 4));
  ASSERT_NE(table, std::string::npos);
  std::string v = whole;
  refusedSoon(v.replace(table + 4, 8, little(0x7000000000000000ull, 8)));
  refusedSoon(whole.substr(0, whole.size() / 4));
  ok("import_3dm", {{"path", at("a.3dm")}});
  EXPECT_EQ(count(), 2u);
}

TEST_F(WorkSafe1, ABrokenIgesFileIsRefused) {
  box();
  ok("export_iges", {{"path", at("a.igs")}});
  const std::string whole = bytes(at("a.igs"));
  // A field longer than its columns moves the ones after it.
  std::string v = whole;
  const auto line = v.find("     110 ");
  ASSERT_NE(line, std::string::npos);
  v.insert(line + 9, "99999999999");
  put(at("b.igs"), v);
  refused("import_iges", {{"path", at("b.igs")}});
  // A loop that names no edge list (508,n,0,<list>,...).
  v = whole;
  const auto loop = v.find("508,4,0,");
  ASSERT_NE(loop, std::string::npos);
  const auto end = v.find(',', loop + 8);
  v.replace(loop + 8, end - loop - 8, std::string(end - loop - 9, ' ') + "0");
  put(at("c.igs"), v);
  refused("import_iges", {{"path", at("c.igs")}});
  EXPECT_EQ(count(), 1u);
  ok("import_iges", {{"path", at("a.igs")}});
}
