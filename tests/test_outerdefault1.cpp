// Lane outerdefault1 (docs/lanes/outerdefault1.md): a new frame has its outline's timbers at the columns' outer faces without being
// asked; a file made before that, which says nothing of it, is read as on the lines and is not moved: not opened, not made again.
#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <regex>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
struct House {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void make(json args) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false, args["expected_revision"] = preview.value("revision", -1);
    ok("generate_frame", args);
  }
  const Object* frame() const {
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) return &o;
    return nullptr;
  }
  json inputs() const { return json::parse(std::get<GroupNode>(frame()->recipe.base).constructionFrame).at("inputs"); }
  // How far the outline's timbers and columns stand out of the plan on the south side.
  double out(const std::string& kind) const {
    double low = 0;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == kind && !o.shape.IsNull())
        low = std::min(low, m.document().worldBounds(o).CornerMin().Y());
    return -low;
  }
  // Every part by its key, or its id: where it is (0.01 mm).
  std::map<std::string, std::string> places(bool byKey) const {
    std::map<std::string, std::string> all;
    for (const auto& o : m.document().objects()) {
      if (o.shape.IsNull()) continue;
      const auto key = o.attributes.find("frame_key");
      if (byKey && key == o.attributes.end()) continue;
      const Bnd_Box b = m.document().worldBounds(o);
      if (b.IsVoid()) continue;
      std::string at;
      for (const gp_Pnt& p : {b.CornerMin(), b.CornerMax()})
        for (int k = 1; k <= 3; ++k) at += std::to_string(std::llround(p.Coord(k) * 100)) + " ";
      all[byKey ? key->second : o.id] = at;
    }
    return all;
  }
};
std::string temp(const char* name) { return (std::filesystem::temp_directory_path() / name).string(); }
}  // namespace

TEST(OuterDefault, ANewFrameIsAtTheFacesAndSaysSo) {
  House h;
  h.make({{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}});
  EXPECT_EQ(h.inputs().value("outer_beams", std::string()), "column_face");
  EXPECT_NEAR(h.out("column"), 52.5, 0.01);
  for (const char* kind : {"sill", "rim_beam", "eave_beam", "through_column"}) EXPECT_NEAR(h.out(kind), 52.5, 0.01) << kind;
  // At the corners too: no end of a 土台 stands out past the face of the wall across it.
  for (const auto& o : h.m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "sill" && !o.shape.IsNull()) {
      const Bnd_Box b = h.m.document().worldBounds(o);
      EXPECT_GE(std::min(b.CornerMin().X(), b.CornerMin().Y()), -52.51) << o.attributes.at("frame_key");
      EXPECT_LE(std::max(b.CornerMax().X() - 6 * M, b.CornerMax().Y() - 4 * M), 52.51) << o.attributes.at("frame_key");
    }
  // Saved, opened and made again: the same.
  const auto was = h.places(true);
  const std::string path = temp("sbr_outerdefault_new.sbr");
  h.ok("save", {{"path", path}});
  House again;
  again.ok("open", {{"path", path}});
  again.make({{"replace", again.frame()->id}});
  EXPECT_EQ(again.places(true), was);
  // The lines can still be chosen, and the other way back.
  again.make({{"replace", again.frame()->id}, {"inputs", {{"outer_beams", "centre"}}}});
  EXPECT_NEAR(again.out("sill"), 60, 0.01);
  std::filesystem::remove(path);
}

TEST(OuterDefault, AFileFromBeforeStaysOnTheLines) {
  House h;
  h.make({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"outer_beams", "centre"}}}});
  const double fl1 = [&] {
    for (const auto& l : h.m.document().settings().levels)
      if (l.name.find("1FL") != std::string::npos) return l.elevation;
    return 0.0;
  }();
  h.ok("create_wall", {{"points", {{0, 0}, {6 * M, 0}}}, {"type", "exterior_siding"}, {"height", 2600}, {"base", fl1}});
  // As such a file is: its frame says nothing of the outline's timbers.
  Object old = *h.frame();
  auto& group = std::get<GroupNode>(old.recipe.base);
  json manifest = json::parse(group.constructionFrame);
  manifest.at("inputs").erase("outer_beams");
  group.constructionFrame = manifest.dump();
  h.m.document().replace(old);
  const auto was = h.places(false), wasByKey = h.places(true);
  ASSERT_GT(was.size(), 100u);
  const std::string path = temp("sbr_outerdefault_old.sbr");
  h.ok("save", {{"path", path}});

  House opened;
  opened.ok("open", {{"path", path}});
  EXPECT_EQ(opened.places(false), was);  // timbers, columns and walls
  EXPECT_FALSE(opened.inputs().contains("outer_beams"));
  EXPECT_EQ(std::get<GroupNode>(opened.frame()->recipe.base).constructionFrame, manifest.dump());
  // Made again, as it is or for another matter: on the lines still, and it says so from then on.
  opened.make({{"replace", opened.frame()->id}});
  EXPECT_EQ(opened.places(true), wasByKey);
  EXPECT_EQ(opened.inputs().value("outer_beams", std::string()), "centre");
  // A second frame made in the same file is a new one: at the faces.
  const std::string first = opened.frame()->id;
  const json second = opened.ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 4}}}, {"preview", true}});
  EXPECT_EQ(second.at("outer_beams").value("outer_beams", std::string()), "column_face") << second.dump().substr(0, 600);
  opened.make({{"replace", first}, {"inputs", {{"outer_beams", "column_face"}}}});
  EXPECT_NEAR(opened.out("sill"), 52.5, 0.01);
  std::filesystem::remove(path);
}

// A 土台 on the outline for a part that goes on inside the plan (an L's inner corner): what ends over it there keeps its end, for the
// 大引 that comes to it from the other side.
TEST(OuterDefault, AnEndInsideThePlanIsNotCut) {
  for (const char* outer : {"centre", "column_face"}) {
    House h;
    h.make({{"inputs", {{"x_bays", 10}, {"y_bays", 8}, {"storeys", 1}, {"first_floor_system", "joistless"}, {"outer_beams", outer},
                        {"first_floor", {{"outline", {{0, 0}, {10, 0}, {10, 8}, {6, 8}, {6, 6}, {0, 6}}}}},
                        {"interior_sills", {{{"from", {7, 4}}, {"to", {7, 8}}}, {{"from", {6, 4}}, {"to", {6, 6}}}, {{"from", {6, 4}}, {"to", {7, 4}}}}}}}});
    std::string told;
    const json checked = h.ok("check_frame");
    for (const auto& r : checked.at("results"))
      if (r.at("status") == "fail") told += r.dump() + "\n";
    double girder = 0, sill = 0;  // where they meet
    for (const auto& o : h.m.document().objects())
      if (const auto key = o.attributes.find("frame_key"); key != o.attributes.end() && !o.shape.IsNull()) {
        if (key->second == "floor/1/beam/4/0-6") girder = h.m.document().worldBounds(o).CornerMax().X();
        if (key->second == "sill/inner/y4/6-7/0") sill = h.m.document().worldBounds(o).CornerMin().X();
      }
    EXPECT_GT(girder, 5 * M) << outer;
    EXPECT_NEAR(sill, girder, 0.01) << outer;
    EXPECT_EQ(told, "") << outer;
  }
}

// The plans name the lines by the grid, not by where the timbers' middles are (「X7−8 通り」).
TEST(OuterDefault, ThePlansNameTheLinesOfTheOutline) {
  House h;
  h.make({{"inputs", {{"x_bays", 10}, {"y_bays", 8}, {"roof", "gable"}}}});
  const json base = h.ok("generate_foundation", {{"inputs", {{"frame", h.frame()->id}}}, {"preview", true}});
  h.ok("generate_foundation", {{"inputs", {{"frame", h.frame()->id}}}, {"preview", false}, {"expected_revision", base.value("revision", -1)}});
  for (const std::string preset : {"foundation", "second_floor", "roof"}) {
    auto spec = *draw::framingView(h.m.document(), preset, "", false, {});
    spec.paperScale = 50;
    spec.workInFull = true;
    const auto view = draw::makeView(h.m.document(), spec);
    ASSERT_TRUE(view) << preset;
    std::string notes;
    for (const auto& n : view->calculationNotes) notes += n + "\n";
    if (preset == "foundation") EXPECT_NE(notes.find("立上りは通り芯が中心"), std::string::npos) << notes;  // the stems are not moved
    EXPECT_NE(notes.find("芯は通り芯から 7.5 mm"), std::string::npos) << preset << "\n" << notes;
    EXPECT_FALSE(std::regex_search(notes, std::regex("[XY][0-9]+(\\+|−|－)[78] 通り"))) << preset << "\n" << notes;
    EXPECT_FALSE(std::regex_search(notes, std::regex("（[^（]*[XY][0-9]+(\\+|−|－)[78](・|\\s)"))) << preset << "\n" << notes;
  }
}
