// Lane exchange2, second round (docs/lanes/exchange2.md): a file saved or written out is whole or the one before stays, one
// file open in two windows is not written over without a word, and what went wrong is said in words.
#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "sbr/FileWrite.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/IfcExport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/draw/Drawing.h"

namespace exchange2_files {
using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
namespace fs = std::filesystem;

fs::path folder(const std::string& name) {
  const fs::path p = fs::temp_directory_path() / fs::u8path("sbr_exchange2_" + name);
  fs::remove_all(p);
  fs::create_directories(p);
  return p;
}
std::string bytesOf(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
std::size_t filesIn(const fs::path& p) { return static_cast<std::size_t>(std::distance(fs::directory_iterator(p), fs::directory_iterator())); }
void slab(Modeler& m, const std::string& name) {
  api::CommandApi api(m);
  const json r = json::parse(api.execute(
      json{{"command", "create_box"}, {"args", {{"origin", {0, 0, 0}}, {"width", 500}, {"depth", 400}, {"height", 100}, {"name", name}}}}.dump()));
  ASSERT_TRUE(r.at("ok").get<bool>()) << r.dump();
}
draw::Sheet sheet() {
  draw::Sheet s;
  s.scale = 100;
  draw::Item line;
  line.kind = draw::Item::Kind::Line;
  line.points = {gp_Pnt2d(0, 0), gp_Pnt2d(1000, 1000)};
  s.items.assign(400, line);
  return s;
}
// Everything the core writes for others.
struct Writer {
  const char* name;
  std::function<Status(const Modeler&, const std::string&)> write;
};
std::vector<Writer> writers() {
  std::vector<Writer> out = {
      {"a.dxf", [](const Modeler&, const std::string& p) { return draw::writeDxf(sheet(), p); }},
      {"a.jww", [](const Modeler&, const std::string& p) { return draw::writeJww(sheet(), p); }},
      {"a.ifc", [](const Modeler& m, const std::string& p) {
         const auto r = exportIfc(m, p);
         return r ? Status::success() : Status::failure(r.error());
       }},
      {"a.step", [](const Modeler& m, const std::string& p) { return m.exportStep(p); }},
      {"a.glb", [](const Modeler& m, const std::string& p) { return m.exportGltf(p); }},
      {"a.gltf", [](const Modeler& m, const std::string& p) { return m.exportGltf(p); }},
      {"a.stl", [](const Modeler& m, const std::string& p) { return m.exportStl(p); }},
      {"a.brep", [](const Modeler& m, const std::string& p) { return m.exportBrep(p); }},
      {"a.iges", [](const Modeler& m, const std::string& p) { return m.exportIges(p); }},
      {"a.dae", [](const Modeler& m, const std::string& p) { return m.exportCollada(p); }},
  };
  if (geom::rhino3dmAvailable()) out.push_back({"a.3dm", [](const Modeler& m, const std::string& p) { return m.export3dm(p); }});
  return out;
}

// --- one file, two windows ---------------------------------------------------------------------
TEST(Exchange2Files, WhatAnotherWindowSavedIsNotWrittenOver) {
  const std::string path = (folder("two") / fs::u8path("家.sbr")).u8string();
  Modeler first, second;
  slab(first, "First");
  ASSERT_TRUE(first.save(path).ok());
  ASSERT_TRUE(second.load(path).ok());
  slab(second, "Second");
  ASSERT_TRUE(second.save(path).ok());
  const std::string theirs = bytesOf(fs::u8path(path));
  slab(first, "Third");
  EXPECT_TRUE(first.changedOnDisk(path));
  const Status s = first.save(path);
  ASSERT_FALSE(s.ok());
  EXPECT_NE(s.message().find("書き替えています"), std::string::npos) << s.message();
  EXPECT_FALSE(first.history().isClean());
  EXPECT_EQ(bytesOf(fs::u8path(path)), theirs);
  // Under another name; and over it, the other's version beside it.
  EXPECT_TRUE(first.save(path + "2").ok());
  EXPECT_TRUE(first.save(path, 1, nullptr, true).ok());
  EXPECT_EQ(bytesOf(fs::u8path(backupPath(path, 1))), theirs);
  EXPECT_TRUE(first.save(path).ok());  // its own file again
  EXPECT_TRUE(second.changedOnDisk(path));
}

TEST(Exchange2Files, AFileOnlyTouchedOrGoneIsNoChange) {
  const std::string path = (folder("touched") / "a.sbr").u8string();
  Modeler m;
  slab(m, "A");
  ASSERT_TRUE(m.save(path).ok());
  fs::last_write_time(fs::u8path(path), fs::file_time_type::clock::now() + std::chrono::hours(2));  // a copy service
  EXPECT_FALSE(m.changedOnDisk(path));
  EXPECT_TRUE(m.save(path).ok());
  fs::remove(fs::u8path(path));
  EXPECT_FALSE(m.changedOnDisk(path));
  EXPECT_TRUE(m.save(path).ok());
}

TEST(Exchange2Files, TheCommandSaysAndKeepsWhatItReplaces) {
  const std::string path = (folder("command") / "a.sbr").u8string();
  Modeler theirs, mine;
  slab(theirs, "Theirs");
  ASSERT_TRUE(theirs.save(path).ok());
  const std::string before = bytesOf(fs::u8path(path));
  slab(mine, "Mine");
  api::CommandApi api(mine);
  const auto save = [&](json args) { return json::parse(api.execute(json{{"command", "save"}, {"args", args}}.dump())); };
  json r = save({{"path", path}});  // a file never opened here: asked first (docs/lanes/worksafe1.md)
  EXPECT_FALSE(r.at("ok").get<bool>()) << r.dump();
  EXPECT_EQ(bytesOf(fs::u8path(path)), before);
  r = save({{"path", path}, {"replace", true}});
  ASSERT_TRUE(r.at("ok").get<bool>()) << r.dump();
  EXPECT_EQ(r.at("result").at("kept"), backupPath(path, 1));
  EXPECT_EQ(bytesOf(fs::u8path(backupPath(path, 1))), before);
  r = save({{"path", path}});  // its own: nothing more beside it
  EXPECT_FALSE(r.at("result").contains("kept")) << r.dump();
  ASSERT_TRUE(theirs.save(path, 0, nullptr, true).ok());
  r = save({{"path", path}});
  EXPECT_FALSE(r.at("ok").get<bool>()) << r.dump();
  r = save({{"path", path}, {"overwrite", true}});
  EXPECT_TRUE(r.at("ok").get<bool>()) << r.dump();
  EXPECT_EQ(bytesOf(fs::u8path(backupPath(path, 1))), before);
}

// --- what stops a save -----------------------------------------------------------------------------
TEST(Exchange2Files, AReadOnlyFileStaysAndSaysSo) {
  const fs::path dir = folder("readonly");
  const std::string path = (dir / "a.sbr").u8string();
  Modeler m;
  slab(m, "A");
  ASSERT_TRUE(m.save(path).ok());
  const std::string before = bytesOf(fs::u8path(path));
  fs::permissions(fs::u8path(path), fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, fs::perm_options::remove);
  slab(m, "B");
  const Status s = m.save(path, 3);
  fs::permissions(fs::u8path(path), fs::perms::owner_write, fs::perm_options::add);
  ASSERT_FALSE(s.ok());
  EXPECT_NE(s.message().find("読み取り専用"), std::string::npos) << s.message();
  EXPECT_EQ(bytesOf(fs::u8path(path)), before);
  EXPECT_EQ(filesIn(dir), 1u);
}

TEST(Exchange2Files, NoFolderIsSaid) {
  Modeler m;
  slab(m, "A");
  const std::string path = (folder("gone") / "usb" / "a.sbr").u8string();
  const Status saved = m.save(path);
  ASSERT_FALSE(saved.ok());
  EXPECT_NE(saved.message().find("フォルダがありません"), std::string::npos) << saved.message();
  const Status opened = Modeler().load(path);
  ASSERT_FALSE(opened.ok());
  EXPECT_NE(opened.message().find("がありません"), std::string::npos) << opened.message();
  for (const Writer& w : writers()) {
    const Status s = w.write(m, path + w.name);
    ASSERT_FALSE(s.ok()) << w.name;
    EXPECT_NE(s.message().find("フォルダがありません"), std::string::npos) << w.name << ": " << s.message();
  }
}

TEST(Exchange2Files, WhatACrashLeftIsClearedLaterAndNotAYoungOne) {
  const fs::path dir = folder("left");
  const std::string path = (dir / "a.sbr").u8string();
  const fs::path old = dir / "a.sbr.0011aabb-1.tmp", young = dir / "a.sbr.0011aabb-2.tmp", other = dir / "b.sbr.0011aabb-1.tmp";
  for (const fs::path& p : {old, young, other}) std::ofstream(p) << "half";
  for (const fs::path& p : {old, other}) fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::hours(5));
  Modeler m;
  slab(m, "A");
  ASSERT_TRUE(m.save(path).ok());
  EXPECT_FALSE(fs::exists(old));
  EXPECT_TRUE(fs::exists(young));
  EXPECT_TRUE(fs::exists(other));
}

// --- files for others --------------------------------------------------------------------------------
TEST(Exchange2Files, WrittenOverAnOlderOneUnderAJapaneseName) {
  Modeler m;
  slab(m, "A");
  const fs::path dir = folder("図面 一式");
  for (const Writer& w : writers()) {
    const fs::path p = dir / fs::u8path(std::string("実施図_") + w.name);
    std::ofstream(p) << "old";
    const Status s = w.write(m, p.u8string());
    ASSERT_TRUE(s.ok()) << w.name << ": " << s.message();
    EXPECT_GT(fs::file_size(p), 100u) << w.name;
  }
  EXPECT_EQ(filesIn(dir), writers().size() + 1);  // the .gltf's .bin, nothing half-written
  const json gltf = json::parse(bytesOf(dir / fs::u8path("実施図_a.gltf")));
  EXPECT_TRUE(fs::exists(dir / fs::u8path("実施図_a.bin")));
  EXPECT_EQ(gltf.at("buffers").at(0).at("byteLength").get<std::uintmax_t>(), fs::file_size(dir / fs::u8path("実施図_a.bin")));
}

// Names in a STEP file: nothing outside ASCII in it (ISO 10303-21, level 2;1), and the same names read back.
TEST(Exchange2Files, AStepFileHoldsJapaneseNamesAsTheStandardSays) {
  const std::vector<std::string> names = {"壁 1", "柱A・105□", "𠮷田's ㎡"};
  Modeler m;
  for (const std::string& n : names) slab(m, n);
  const std::string path = (folder("step") / "a.step").u8string();
  ASSERT_TRUE(m.exportStep(path).ok());
  const std::string text = bytesOf(fs::u8path(path));
  EXPECT_TRUE(std::all_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0x80; }));
  EXPECT_NE(text.find("\\X2\\58C1\\X0\\ 1"), std::string::npos);
  const auto parts = geom::readStepParts(path);
  ASSERT_TRUE(parts.ok()) << parts.error();
  std::vector<std::string> back;
  for (const auto& p : *parts) back.push_back(p.name);
  EXPECT_EQ(back, names);
}

#ifndef _WIN32
// A full disk: every writer says so, and the file handed in before is still there.
TEST(Exchange2Files, AFullDiskLeavesEveryFileThatWasThere) {
  Modeler m;
  slab(m, "A");
  const fs::path dir = folder("full");
  for (const Writer& w : writers()) {
    const fs::path p = dir / w.name;
    std::ofstream(p) << "the one before";
    const pid_t child = fork();
    ASSERT_GE(child, 0);
    if (child == 0) {
      std::signal(SIGXFSZ, SIG_IGN);  // past the limit a write fails, as on a full disk
      const rlimit limit{64, 64};
      setrlimit(RLIMIT_FSIZE, &limit);
      const Status s = w.write(m, p.u8string());
      _exit(s.ok() ? 1 : s.message().find("ディスク") == std::string::npos ? 2 : 0);
    }
    int status = 0;
    waitpid(child, &status, 0);
    EXPECT_TRUE(WIFEXITED(status) && WEXITSTATUS(status) == 0) << w.name << ": " << status;
    EXPECT_EQ(bytesOf(p), "the one before") << w.name;
  }
  EXPECT_EQ(filesIn(dir), writers().size());
}
#endif

}  // namespace exchange2_files
