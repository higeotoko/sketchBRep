// Lane mcpaudit1 (docs/lanes/mcpaudit1.md): what only the screen could do, by the commands: saved sections, an image to draw
// over, taking a component apart, a definition's name, copy and paste from one file to the next, a curve's points.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Mcpaudit1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1000);
    return r.value("result", json::object());
  }
  void refused(const std::string& command, json args = json::object()) {
    const long long before = m.history().revision();
    EXPECT_FALSE(run(command, args).value("ok", true)) << command << " " << args.dump();
    EXPECT_EQ(m.history().revision(), before) << command << " changed the model though refused";
  }
  std::string box(double x = 0) {
    return ok("create_box", {{"origin", {x, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}}).value("id", std::string());
  }
  double lowestX(const std::string& id) {
    const Bnd_Box b = m.document().worldBounds(*m.document().find(id));
    return b.CornerMin().X();
  }
  std::string temp(const std::string& name) {
    return (std::filesystem::temp_directory_path() / std::filesystem::u8path(name)).u8string();
  }
};
}  // namespace

TEST_F(Mcpaudit1, SavedSectionsAreChangedAndRemoved) {
  ok("set_section", {{"origin", {0, 0, 1000}}, {"normal", {0, 0, 1}}, {"name", "A"}});
  ok("set_section", {{"origin", {0, 500, 0}}, {"normal", {0, 1, 0}}, {"name", "B"}});
  const json changed = ok("change_section", {{"name", "A"}, {"new_name", " 平面 "}, {"distance", 200}, {"flip", true}, {"active", true}});
  EXPECT_EQ(changed["section"]["name"], "平面");
  json s = ok("get_section");
  ASSERT_EQ(s["sections"].size(), 2u);
  EXPECT_DOUBLE_EQ(s["sections"][0]["origin"][2].get<double>(), 1200);
  EXPECT_DOUBLE_EQ(s["sections"][0]["normal"][2].get<double>(), -1);
  EXPECT_TRUE(s["sections"][0]["active"].get<bool>());
  EXPECT_FALSE(s["sections"][1]["active"].get<bool>());
  // All of it one undo step.
  ok("undo");
  s = ok("get_section");
  EXPECT_EQ(s["sections"][0]["name"], "A");
  EXPECT_DOUBLE_EQ(s["sections"][0]["origin"][2].get<double>(), 1000);
  EXPECT_TRUE(s["sections"][1]["active"].get<bool>());

  ok("change_section", {{"index", 1}, {"visible", false}, {"active", false}});
  s = ok("get_section");
  EXPECT_TRUE(s["section"].is_null());
  EXPECT_FALSE(s["sections"][1]["visible"].get<bool>());
  refused("change_section", {{"index", 2}, {"flip", true}});
  refused("change_section", {{"index", -1}, {"flip", true}});
  refused("change_section", {{"index", 0}});
  refused("change_section", {{"index", 0}, {"new_name", "  "}});
  refused("remove_section");
  refused("remove_section", {{"name", "none"}});

  EXPECT_EQ(ok("remove_section", {{"index", 0}})["left"], 1);
  EXPECT_EQ(ok("get_section")["sections"][0]["name"], "B");
  EXPECT_EQ(ok("remove_section", {{"all", true}})["removed"], 1);
  ok("undo");
  EXPECT_EQ(ok("get_section")["sections"].size(), 1u);
}

TEST_F(Mcpaudit1, ASectionNameTwiceIsToldApartByItsNumber) {
  for (int z : {1000, 2000}) ok("set_section", {{"origin", {0, 0, z}}, {"normal", {0, 0, 1}}, {"name", "A"}});
  refused("change_section", {{"name", "A"}, {"flip", true}});
  ok("change_section", {{"index", 1}, {"flip", true}});
}

TEST_F(Mcpaudit1, SectionDisplayIsOneUndoStep) {
  ok("set_section", {{"origin", {0, 0, 1000}}, {"normal", {0, 0, 1}}});
  ok("set_section_display", {{"planes", false}, {"cuts", false}, {"fill", false}});
  json s = ok("get_section");
  const json off = {{"planes", false}, {"cuts", false}, {"fill", false}};
  EXPECT_EQ(s["display"], off);
  EXPECT_TRUE(s["section"].is_null());
  EXPECT_EQ(s["sections"].size(), 1u);
  ok("undo");
  s = ok("get_section");
  EXPECT_TRUE(s["display"]["cuts"].get<bool>());
  EXPECT_TRUE(s["section"].is_object());
  refused("set_section_display");
}

TEST_F(Mcpaudit1, AnImageIsLaidToDrawOver) {
  // A PNG of 20 x 10 pixels, whole (lane importfuzz1: one cut off is refused): the size is read from it, the picture itself is
  // the screen's to show.
  const unsigned char whole[] = {0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x0a,
                                 0x01, 0x00, 0x00, 0x00, 0x00, 0x9c, 0x2e, 0x43, 0x4b, 0x00, 0x00, 0x00, 0x0f, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xf8, 0xff, 0xff, 0x3f,
                                 0x03, 0x11, 0x18, 0x00, 0x55, 0xee, 0x1d, 0xe3, 0x43, 0x5b, 0x75, 0x2b, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
  const std::string png(reinterpret_cast<const char*>(whole), sizeof whole);
  const std::string path = temp("sbr_mcpaudit1_下敷き.png");
  {
    std::ofstream file(std::filesystem::u8path(path), std::ios::binary);
    file << png;
  }
  const json made = ok("add_image_underlay", {{"path", path}, {"origin", {100, 0, 0}}, {"width", 8000}});
  EXPECT_DOUBLE_EQ(made.value("height", 0.0), 4000);
  const std::string id = made.value("id", std::string());
  const doc::Object* o = m.document().find(id);
  ASSERT_NE(o, nullptr);
  EXPECT_NEAR(lowestX(id), 100, 1e-3);
  EXPECT_EQ(m.document().images().size(), 1u);
  ok("undo");
  EXPECT_EQ(m.document().find(id), nullptr);

  const std::string words = temp("sbr_mcpaudit1.txt");
  {
    std::ofstream file(std::filesystem::u8path(words), std::ios::binary);
    file << "not a picture, only words in a file";
  }
  refused("add_image_underlay", {{"path", words}});
  refused("add_image_underlay", {{"path", temp("sbr_mcpaudit1_none.png")}});
  std::filesystem::remove(std::filesystem::u8path(path));
  std::filesystem::remove(std::filesystem::u8path(words));
  // A file command: off where the app keeps files to the person.
  api::CommandApi closed{m, api::CommandApi::Options{false}};
  for (const char* name : {"add_image_underlay", "new_document"})
    EXPECT_FALSE(json::parse(closed.execute(json{{"command", name}}.dump())).value("ok", true)) << name;
}

TEST_F(Mcpaudit1, AComponentIsRenamedAndTakenApart) {
  const std::string placed = ok("make_component", {{"ids", {box()}}, {"name", "Post"}}).value("id", std::string());
  const json renamed = ok("rename_definition", {{"id", placed}, {"name", "柱"}});
  EXPECT_EQ(ok("placement_parameters", {{"id", placed}})["definition_name"], "柱");
  ok("rename_definition", {{"definition", renamed["definition"]}, {"name", "通し柱"}});
  ok("undo");
  EXPECT_EQ(ok("placement_parameters", {{"id", placed}})["definition_name"], "柱");
  refused("rename_definition", {{"id", placed}, {"name", ""}});
  refused("rename_definition", {{"name", "x"}});

  const json parts = ok("explode", {{"id", placed}})["ids"];
  ASSERT_EQ(parts.size(), 1u);
  EXPECT_EQ(m.document().find(placed), nullptr);
  EXPECT_EQ(m.document().find(parts[0].get<std::string>())->kind(), doc::ObjectKind::Solid);
  refused("explode", {{"id", parts[0]}});
  ok("undo");
  EXPECT_NE(m.document().find(placed), nullptr);

  const std::string a = box(1000), b = box(2000);
  const std::string group = ok("group", {{"ids", {a, b}}}).value("id", std::string());
  EXPECT_EQ(ok("explode", {{"id", group}})["ids"].size(), 2u);
  EXPECT_EQ(m.document().find(group), nullptr);
}

TEST_F(Mcpaudit1, ACopyIsPastedIntoAnotherFile) {
  refused("paste");
  const std::string id = box();
  ok("paint", {{"ids", {id}}, {"color", {1, 0, 0}}});
  const long long before = m.history().revision();
  EXPECT_EQ(ok("copy_to_clipboard", {{"ids", {id}}})["copied"], 1);
  EXPECT_EQ(m.history().revision(), before);
  // In the same file, moved.
  const json moved = ok("paste", {{"delta", {500, 0, 0}}});
  EXPECT_NEAR(lowestX(moved["ids"][0].get<std::string>()), 500, 1e-3);
  EXPECT_FALSE(moved.contains("materials_not_in_this_file"));
  refused("paste", {{"at", {0, 0, 0}}, {"delta", {1, 0, 0}}});

  // Not over changes that are not saved.
  refused("new_document");
  const std::string path = temp("sbr_mcpaudit1.sbr");
  ok("save", {{"replace", true}, {"path", path}});
  ok("new_document");
  EXPECT_TRUE(m.document().objects().empty());
  EXPECT_TRUE(m.loadedPath().empty());
  const json pasted = ok("paste", {{"at", {3000, 0, 0}}});
  ASSERT_EQ(pasted["ids"].size(), 1u);
  EXPECT_NEAR(lowestX(pasted["ids"][0].get<std::string>()), 3000, 1e-3);
  EXPECT_EQ(pasted["materials_not_in_this_file"].size(), 1u);  // said, not passed over
  ok("undo");
  EXPECT_TRUE(m.document().objects().empty());
  box();
  ok("new_document", {{"discard", true}});
  EXPECT_TRUE(m.document().objects().empty());
  std::filesystem::remove(std::filesystem::u8path(path));
}

TEST_F(Mcpaudit1, APreviewOfAPasteLeavesTheModel) {
  ok("copy_to_clipboard", {{"ids", {box()}}});
  json step = json::object();
  step["command"] = "paste";
  step["args"] = {{"delta", {0, 700, 0}}};
  const json tried = ok("preview", {{"commands", json::array({step})}});
  EXPECT_TRUE(tried.value("would_succeed", false)) << tried.dump();
  EXPECT_EQ(m.document().objects().size(), 1u);
  const std::string request = json{{"command", "copy_to_clipboard"}}.dump();
  EXPECT_EQ(api.effectOf(request), api::CommandApi::Effect::ViewWrite);
}

TEST_F(Mcpaudit1, ACurvesPointsAreMoved) {
  const std::string id = ok("create_curve", {{"points", {{0, 0, 0}, {500, 200, 0}, {1000, 0, 0}}}}).value("id", std::string());
  ok("set_curve_points", {{"id", id}, {"index", 1}, {"point", {500, 400, 0}}});
  json through = ok("get_object", {{"id", id}})["curve_points"];
  ASSERT_EQ(through.size(), 3u);
  EXPECT_NEAR(through[1][1].get<double>(), 400, 1e-9);
  // World points, also after the curve was moved.
  ok("move", {{"ids", {id}}, {"vector", {0, 0, 300}}});
  ok("set_curve_points", {{"id", id}, {"points", {{0, 0, 300}, {500, 100, 300}, {900, 0, 300}, {1200, 50, 300}}}});
  through = ok("get_object", {{"id", id}})["curve_points"];
  ASSERT_EQ(through.size(), 4u);
  EXPECT_NEAR(through[3][2].get<double>(), 300, 1e-9);
  refused("set_curve_points", {{"id", id}, {"index", 4}, {"point", {0, 0, 0}}});
  refused("set_curve_points", {{"id", id}});
  refused("set_curve_points", {{"id", box()}, {"index", 0}, {"point", {0, 0, 0}}});
}

TEST_F(Mcpaudit1, OneObjectIsShownAgainAndAFaceIsDividedAlongAnArc) {
  const std::string a = box(), b = box(1000);
  ok("hide", {{"ids", {a, b}}});
  ok("set_visible", {{"ids", {a}}, {"visible", true}});
  EXPECT_TRUE(m.document().find(a)->visible);
  EXPECT_FALSE(m.document().find(b)->visible);
  refused("set_visible", {{"ids", {b, "none"}}, {"visible", true}});
  EXPECT_FALSE(m.document().find(b)->visible);

  ok("create_rectangle", {{"origin", {0, 5000, 0}}, {"width", 1000}, {"height", 1000}});
  const json arc = {{"start", {0, 5500, 0}}, {"end", {1000, 5500, 0}}, {"bulge", 100}};
  EXPECT_TRUE(ok("split_face", {{"curve", ok("create_arc", arc)["id"]}}).value("divided", false));
  const json away = {{"start", {0, 9000, 0}}, {"end", {1000, 9000, 0}}, {"bulge", 100}};
  refused("split_face", {{"curve", ok("create_arc", away)["id"]}});
  refused("split_face");
}
