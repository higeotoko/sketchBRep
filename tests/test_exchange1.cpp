// Lane exchange1 (docs/lanes/exchange1.md): what goes to other software besides IFC (test_ifc_export.cpp). The windows
// and doors shown in the openings go along with the walls, in STEP, 3DM, COLLADA and glTF; STL stays the model's own
// solids; import_step is a command too.
#include <algorithm>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/ShapeIO.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
std::string bytes(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

struct Exchange1 : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string wall;
  static json run(CommandApi& to, const std::string& command, const json& args) {
    const json r = json::parse(to.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  json ok(const std::string& command, json args = json::object()) { return run(api, command, args); }
  // A wall with a window (a frame and its glass), a door (a frame, its leaf and the handles) and an opening left open.
  void SetUp() override {
    wall = ok("create_wall", {{"points", {{0, 0}, {9000, 0}}}, {"thickness", 150}, {"height", 2600}})["ids"][0];
    ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 3}, {"width", 900}, {"height", 2000}, {"sill", 0}});
    const json openings = ok("list_openings", {{"ids", {wall}}})["hosts"][0]["openings"];
    ok("set_opening_fittings", {{"host", wall}, {"openings", {openings[0]["id"]}}, {"fitting", {{"type", "window"}}}});
    ok("set_opening_fittings", {{"host", wall}, {"openings", {openings[1]["id"]}}, {"fitting", {{"type", "swing_single"}}}});
    ok("set_opening_fittings", {{"host", wall}, {"openings", {openings[2]["id"]}}, {"fitting", {{"type", "none"}}}});
  }
  std::string path(const char* name) { return testing::TempDir() + "exchange1_" + name; }
  // The names in a file as the program itself reads it back, in order.
  std::multiset<std::string> names(const char* command, const std::string& file) {
    sbr::doc::Modeler other;
    CommandApi reader(other);
    run(reader, command, {{"path", file}});
    std::multiset<std::string> out;
    for (const auto& o : other.document().objects())
      if (!o.isContainer()) out.insert(o.name);
    return out;
  }
};

TEST_F(Exchange1, WindowsAndDoorsGoWithTheirWall) {
  const std::size_t objects = modeler.document().objects().size();
  const std::uint64_t revision = modeler.history().revision();
  // The wall, a frame and its glass, a frame, its leaf and the handles; the opening left open has none.
  ok("export_step", {{"replace", true}, {"path", path("a.step")}});
  std::multiset<std::string> expected;
  const std::string step = bytes(path("a.step"));
  int products = 0;
  for (std::size_t p = step.find("=PRODUCT("); p != std::string::npos; p = step.find("=PRODUCT(", p + 1)) ++products;
  if (!products)
    for (std::size_t p = step.find("= PRODUCT("); p != std::string::npos; p = step.find("= PRODUCT(", p + 1)) ++products;
  EXPECT_EQ(products, 6);
  ok("export_dae", {{"replace", true}, {"path", path("a.dae")}});
  expected = names("import_dae", path("a.dae"));
  ASSERT_EQ(expected.size(), 6u);
  EXPECT_EQ(expected.count("壁 1"), 1u);  // as the screen names it
  const auto endingWith = [&](const std::string& ending) {
    return std::count_if(expected.begin(), expected.end(), [&](const std::string& n) {
      return n.size() > ending.size() && n.compare(n.size() - ending.size(), ending.size(), ending) == 0;
    });
  };
  EXPECT_EQ(endingWith(" 枠"), 2);
  EXPECT_EQ(endingWith(" ガラス"), 1);
  EXPECT_EQ(endingWith(" 扉"), 1);
  EXPECT_EQ(endingWith(" 取っ手"), 1);
#ifdef SBR_TEST_HAS_3DM
  ok("export_3dm", {{"replace", true}, {"path", path("a.3dm")}});
  EXPECT_EQ(names("import_3dm", path("a.3dm")), expected);
#endif
  ok("export_gltf", {{"replace", true}, {"path", path("a.gltf")}});
  const json g = json::parse(bytes(path("a.gltf")));
  EXPECT_EQ(g.at("meshes").size(), 6u);
  bool clear = false;  // the glass is seen through
  for (const json& m : g.at("materials")) clear |= m.value("alphaMode", std::string()) == "BLEND";
  EXPECT_TRUE(clear);

  // They are no objects of the model, and nothing of it changed.
  EXPECT_EQ(modeler.document().objects().size(), objects);
  EXPECT_EQ(modeler.history().revision(), revision);
  // Another object alone takes no fittings with it; a hidden wall neither.
  const std::string box = ok("create_box", {{"origin", {0, 5000, 0}}, {"width", 500}, {"depth", 500}, {"height", 500}})["id"];
  ok("export_step", {{"replace", true}, {"path", path("box.step")}, {"ids", {box}}});
  EXPECT_EQ(names("import_step", path("box.step")).size(), 1u);
  ok("hide", {{"ids", {wall}}});
  ok("export_step", {{"replace", true}, {"path", path("hidden.step")}});
  EXPECT_EQ(names("import_step", path("hidden.step")).size(), 1u);
}

// STEP by a command: the shape, its place and its name come back; a file that is not there is refused.
TEST_F(Exchange1, StepComesBackByACommand) {
  ok("export_step", {{"replace", true}, {"path", path("b.step")}});
  sbr::doc::Modeler other;
  CommandApi reader(other);
  const json made = run(reader, "import_step", {{"path", path("b.step")}});
  ASSERT_GE(made["ids"].size(), 6u);  // a product of several solids (a frame) comes back as its solids
  const auto* before = modeler.document().find(wall);
  const sbr::doc::Object* after = nullptr;
  for (const auto& o : other.document().objects())
    if (o.name == "壁 1") after = &o;
  ASSERT_NE(after, nullptr);
  const auto a = modeler.document().worldShape(*before), b = other.document().worldShape(*after);
  EXPECT_NEAR(sbr::geom::volume(a), sbr::geom::volume(b), 1.0);
  EXPECT_LT(sbr::geom::exactBounds(a).CornerMin().Distance(sbr::geom::exactBounds(b).CornerMin()), 0.01);
  ASSERT_TRUE(other.undo());  // one step
  EXPECT_TRUE(other.document().objects().empty());
  const json refused = json::parse(reader.execute(R"({"command":"import_step","args":{"path":"/no/such/file.step"}})"));
  EXPECT_FALSE(refused.value("ok", true));
}

// Lines alone (as the marks of joints and hardware are) come back whole and under their own name.
TEST_F(Exchange1, LinesKeepTheirNameAndCount) {
  const std::string line = ok("create_line", {{"points", {{0, 5000, 100}, {2000, 5000, 100}, {2000, 6000, 100}}}, {"auto_face", false}})["id"];
  ok("rename", {{"id", line}, {"name", "金物の印"}});
  const auto check = [&](const char* write, const char* read, const char* file) {
    ok(write, {{"replace", true}, {"path", path(file)}, {"ids", {line, wall}}});
    sbr::doc::Modeler other;
    CommandApi reader(other);
    run(reader, read, {{"path", path(file)}});  // refused when anything is lost
    const sbr::doc::Object* found = nullptr;
    int named = 0;
    for (const auto& o : other.document().objects())
      if (o.name.rfind("金物の印", 0) == 0) found = &o, ++named;
    ASSERT_EQ(named, 1) << file;
    EXPECT_EQ(found->name, "金物の印") << file;
    TopTools_IndexedMapOfShape edges;
    const TopoDS_Shape shape = other.document().worldShape(*found);
    TopExp::MapShapes(shape, TopAbs_EDGE, edges);
    EXPECT_EQ(edges.Extent(), 2) << file;
    const Bnd_Box box = sbr::geom::exactBounds(shape);
    EXPECT_LT(box.CornerMin().Distance(gp_Pnt(0, 5000, 100)), 0.01) << file;
    EXPECT_LT(box.CornerMax().Distance(gp_Pnt(2000, 6000, 100)), 0.01) << file;
  };
  check("export_dae", "import_dae", "lines.dae");
  check("export_step", "import_step", "lines.step");
#ifdef SBR_TEST_HAS_3DM
  check("export_3dm", "import_3dm", "lines.3dm");
#endif
}

#ifdef SBR_TEST_HAS_3DM
// 3DM: what an object is goes along as its user text (as Rhino's Properties and Grasshopper read it).
TEST_F(Exchange1, RhinoObjectsSayWhatTheyAre) {
  ok("export_3dm", {{"replace", true}, {"path", path("c.3dm")}});
  const std::string file = bytes(path("c.3dm"));
  auto wide = [](const std::string& ascii) {
    std::string out;
    for (const char c : ascii) out += c, out += '\0';
    return out;
  };
  EXPECT_NE(file.find(wide("sbr_id")), std::string::npos);
  EXPECT_NE(file.find(wide(wall)), std::string::npos);
  EXPECT_NE(file.find(wide("opening_fitting")), std::string::npos);
}
#endif
}  // namespace
