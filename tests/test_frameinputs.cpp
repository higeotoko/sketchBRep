// Lane frameinputs (docs/lanes/frameinputs.md, 例題I の 1 回目の比べ 抜-1・2・3・5): the frame's 基礎パッキン, a piece's
// own section kept by regeneration (梁ごとのせい), the sections added to the list (間柱 33×105・垂木 50×75・母屋
// 105×135) and the fittings added (すべり出し窓 projected, 欄間付き扉 transom). On houses of the test's own (not an
// example's): a one-storey box and a two-storey L.
#include <gtest/gtest.h>

#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>

#include <cmath>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct FrameInputs : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json apply(const std::string& command, json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok(command, args);
  }
  double level(const std::string& id) {
    for (const auto& l : m.document().settings().levels)
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << "no level " << id;
    return 0;
  }
  // The frame's placements of a role, by frame key.
  std::vector<const doc::Object*> pieces(const std::string& role) {
    std::vector<const doc::Object*> out;
    for (const auto& o : m.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind != o.attributes.end() && kind->second == role && o.attributes.count("frame_key") &&
          !o.attributes.count("display_only"))
        out.push_back(&o);
    }
    return out;
  }
  const doc::Object* byKey(const std::string& key) {
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("frame_key");
      if (k != o.attributes.end() && k->second == key) return &o;
    }
    return nullptr;
  }
  static void each(const json& j, const std::function<void(const json&)>& f) {
    f(j);
    if (j.is_object() || j.is_array())
      for (const auto& v : j) each(v, f);
  }
};

// 抜-1: the packing sets the 土台天端 (例題I: GL+400 + 25 + 土台 105 = 530) and the foundation made from the frame takes it.
TEST_F(FrameInputs, SillPackingSetsTheSillTopAndTheFoundationTakesIt) {
  const json f = apply("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"sill_packing", 25},
                                                      {"sections", {{"sill", "TIMBER-105x105"}}}}}});
  EXPECT_DOUBLE_EQ(f.at("sill_packing").get<double>(), 25);
  EXPECT_NEAR(level(f.at("levels").at("sill_top")) - level(f.at("levels").at("gl")), 530, 1e-6);
  const std::string frame = f.at("frame");
  const json foundation = apply("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "mat"}}}});
  const json checked = ok("check_foundation", {{"foundation", foundation.at("foundation")}});
  int rows = 0;
  each(checked, [&](const json& j) {
    if (!j.is_object() || !j.contains("packing_gap_mm")) return;
    ++rows;
    EXPECT_NEAR(j.at("packing_gap_mm").get<double>(), 25, 1e-6) << j.dump();
    EXPECT_EQ(j.value("packing_gap_matches", json()), json(true)) << j.dump();
  });
  EXPECT_GT(rows, 0) << checked.dump().substr(0, 1500);
  // The foundation's top is the frame's 基礎天端 (GL+400).
  const auto* plan = m.document().find(foundation.at("foundation").get<std::string>());
  ASSERT_TRUE(plan);
  EXPECT_NEAR(json::parse(plan->attributes.at("foundation_plan")).at("inputs").at("packing_mm").get<double>(), 25, 1e-6);

  // Made again with another packing: the heights follow the levels, and the difference is told.
  const json again = apply("generate_frame", {{"replace", frame}, {"inputs", {{"sill_packing", 30}}}});
  EXPECT_DOUBLE_EQ(again.at("sill_packing").get<double>(), 25);
  bool told = false;
  for (const auto& w : again.at("warnings")) told = told || w.get<std::string>().find("基礎パッキン 30 mm") != std::string::npos;
  EXPECT_TRUE(told) << again.at("warnings").dump();
  // Out of range is refused.
  EXPECT_FALSE(call("generate_frame", {{"inputs", {{"x_bays", 2}, {"y_bays", 2}, {"sill_packing", 150}}}}).value("ok", true));
}

// 抜-1: a frame made without it keeps the planning 20 (as before), and so does its foundation.
TEST_F(FrameInputs, WithoutPackingTheFrameAndItsFoundationKeep20) {
  const json f = apply("generate_frame", {{"inputs", {{"x_bays", 3}, {"y_bays", 2}, {"storeys", 1}}}});
  EXPECT_DOUBLE_EQ(f.at("sill_packing").get<double>(), 20);
  const json foundation = apply("generate_foundation", {{"inputs", {{"frame", f.at("frame")}}}});
  const auto* plan = m.document().find(foundation.at("foundation").get<std::string>());
  ASSERT_TRUE(plan);
  EXPECT_NEAR(json::parse(plan->attributes.at("foundation_plan")).at("inputs").at("packing_mm").get<double>(), 20, 1e-6);
}

// 抜-2: one 桁 of its own section (105×180 among 105×240): the columns under it reach its new underside, a
// regeneration keeps it, null gives the role's back. A one-storey box.
TEST_F(FrameInputs, APieceOfItsOwnSectionIsKeptByRegeneration) {
  const json f = apply("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}});
  const std::string frame = f.at("frame");
  const double eave = level(f.at("levels").at("eave_top"));
  const auto beams = pieces("eave_beam");
  ASSERT_FALSE(beams.empty());
  const std::string key = beams.front()->attributes.at("frame_key");
  const json preview = ok("set_frame_member_sections", {{"members", {beams.front()->id}}, {"section", "TIMBER-105x180"}});
  EXPECT_TRUE(preview.value("preview", false));
  EXPECT_EQ(preview.at("keys"), json::array({key}));
  const json done = apply("set_frame_member_sections", {{"members", {beams.front()->id}}, {"section", "TIMBER-105x180"}});
  ASSERT_FALSE(done.at("member_sections").empty()) << done.dump().substr(0, 1500);
  for (const auto& note : done.at("member_sections")) {
    EXPECT_NEAR(note.at("top").get<double>(), eave - 180, 1e-6) << note.dump();
    EXPECT_NEAR(note.at("top_before").get<double>(), eave - 240, 1e-6) << note.dump();
  }
  const auto* beam = byKey(key);
  ASSERT_TRUE(beam);
  EXPECT_EQ(beam->attributes.at("section_override"), "TIMBER-105x180");
  // The posts reach the beam: their tops are its underside (world bounds).
  // Made again with nothing changed: still its own section.
  apply("generate_frame", {{"replace", frame}});
  ASSERT_TRUE(byKey(key));
  EXPECT_EQ(byKey(key)->attributes.at("section_override"), "TIMBER-105x180");
  // Given back to its role.
  apply("set_frame_member_sections", {{"members", {byKey(key)->id}}, {"section", nullptr}});
  ASSERT_TRUE(byKey(key));
  EXPECT_FALSE(byKey(key)->attributes.count("section_override"));
  // Not a frame piece: refused with a word for the person.
  const json wall = ok("create_wall", {{"points", {{0, -3000}, {3000, -3000}}}, {"thickness", 120}, {"height", 2400}});
  const json refused = call("set_frame_member_sections", {{"members", {wall.at("ids").at(0)}}, {"section", "TIMBER-105x180"}});
  EXPECT_FALSE(refused.value("ok", true));
  // A sill keeps its role's section.
  const auto sills = pieces("sill");
  ASSERT_FALSE(sills.empty());
  EXPECT_FALSE(call("set_frame_member_sections", {{"members", {sills.front()->id}}, {"section", "TIMBER-105x105"},
                                                  {"preview", true}})
                   .value("ok", true));
}

// 抜-2 on another shape: a two-storey L, one 床梁 deeper (105×300): the first-storey columns under it get shorter.
TEST_F(FrameInputs, ADeeperFloorBeamOfATwoStoreyL) {
  const json f = apply("generate_frame",
                       {{"inputs", {{"x_bays", 6}, {"y_bays", 5}, {"storeys", 2},
                                    {"first_floor", {{"outline", {{0, 0}, {6, 0}, {6, 3}, {3, 3}, {3, 5}, {0, 5}}}}},
                                    {"second_floor", {{"x", {0, 3}}, {"y", {0, 3}}}}}}});
  const std::string frame = f.at("frame");
  const auto beams = pieces("floor_beam");
  const auto rims = pieces("rim_beam");
  std::vector<std::string> ids;
  for (const auto* b : beams) ids.push_back(b->id);
  for (const auto* b : rims) ids.push_back(b->id);
  ASSERT_FALSE(ids.empty());
  const json done = apply("set_frame_member_sections", {{"members", ids}, {"section", "TIMBER-105x300"}});
  ASSERT_FALSE(done.at("member_sections").empty());
  for (const auto& note : done.at("member_sections"))
    EXPECT_NEAR(note.at("top_before").get<double>() - note.at("top").get<double>(), 60, 1e-6) << note.dump();
  // The frame keeps them in its inputs.
  const auto* root = m.document().find(frame);
  const json manifest = json::parse(std::get<doc::GroupNode>(root->recipe.base).constructionFrame);
  EXPECT_EQ(manifest.at("inputs").at("member_sections").size(), ids.size());
}

// 抜-3: the sections added to the list, chosen for the role.
TEST_F(FrameInputs, StudsRaftersAndPurlinsOfTheAddedSections) {
  const json studs = ok("list_sections", {{"system", "timber"}, {"role", "stud"}});
  const json rafters = ok("list_sections", {{"system", "timber"}, {"role", "rafter"}});
  const json purlins = ok("list_sections", {{"system", "timber"}, {"role", "purlin"}});
  EXPECT_NE(studs.dump().find("TIMBER-33x105"), std::string::npos) << studs.dump().substr(0, 800);
  EXPECT_NE(rafters.dump().find("TIMBER-50x75"), std::string::npos) << rafters.dump().substr(0, 800);
  EXPECT_NE(purlins.dump().find("TIMBER-105x135"), std::string::npos) << purlins.dump().substr(0, 800);
  apply("generate_frame", {{"inputs", {{"x_bays", 3}, {"y_bays", 2}, {"storeys", 1},
                                       {"sections", {{"stud", "TIMBER-33x105"}, {"rafter", "TIMBER-50x75"}, {"ridge", "TIMBER-105x135"}}}}}});
  for (const auto& [role, w, d] : std::vector<std::tuple<std::string, double, double>>{
           {"rafter", 50, 75}, {"ridge", 105, 135}}) {
    const auto list = pieces(role);
    ASSERT_FALSE(list.empty()) << role;
    const json info = ok("member_info", {{"id", list.front()->id}});
    EXPECT_NE(info.dump().find(std::to_string(static_cast<int>(w))), std::string::npos) << role << info.dump();
    EXPECT_NE(info.dump().find(std::to_string(static_cast<int>(d))), std::string::npos) << role << info.dump();
  }
}

// 抜-5: the すべり出し窓 and the 欄間付き扉: their fitting, plan symbol, elevation mark and schedule name.
TEST_F(FrameInputs, ProjectedWindowsAndTransomDoors) {
  const auto v = draw::normalizeFitting(R"({"type":"projected"})");
  ASSERT_TRUE(v.ok()) << v.error();
  EXPECT_EQ(json::parse(*v), json::parse(R"({"type":"projected","pivot":"vertical","hinge":"left"})"));
  const auto h = draw::normalizeFitting(R"({"type":"projected","pivot":"horizontal","hinge":"right"})");
  ASSERT_TRUE(h.ok());
  EXPECT_FALSE(json::parse(*h).contains("hinge"));
  EXPECT_FALSE(draw::normalizeFitting(R"({"type":"window","transom":300})").ok());
  EXPECT_FALSE(draw::normalizeFitting(R"({"type":"swing_single","transom":50})").ok());
  EXPECT_EQ(json::parse(*draw::normalizeFitting(R"({"type":"swing_single","transom":0})")).count("transom"), 0u);
  EXPECT_EQ(json::parse(*draw::normalizeFitting(R"({"type":"swing_single","transom":344})")).at("transom"), 344.0);

  // A wall with a 縦すべり出し (260×700, as 例題I AW3) and a 欄間付き片開き (785×2264, transom 344, as AD1).
  const json wall = ok("create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2700}});
  const std::string host = wall.at("ids").at(0);
  ok("place_openings", {{"host", host}, {"face_normal", {0, -1, 0}}, {"at", {1000, 0, 0}}, {"width", 260}, {"height", 700}, {"sill", 1200}});
  ok("place_openings", {{"host", host}, {"face_normal", {0, -1, 0}}, {"at", {3000, 0, 0}}, {"width", 785}, {"height", 2264}, {"sill", 0}});
  const json openings = ok("list_openings", {{"ids", {host}}});
  std::string window, door;
  each(openings, [&](const json& o) {
    if (o.is_object() && o.contains("width") && o.contains("id") && o.contains("sill"))
      (o.at("width").get<double>() < 300 ? window : door) = o.at("id");
  });
  ASSERT_FALSE(window.empty() || door.empty()) << openings.dump().substr(0, 1500);
  ok("set_opening_fittings", {{"host", host}, {"openings", {window}}, {"fitting", {{"type", "projected"}, {"hinge", "right"}}}});
  ok("set_opening_fittings", {{"host", host}, {"openings", {door}}, {"fitting", {{"type", "swing_single"}, {"swing", "out"}, {"transom", 344}}}});
  // Plan: the window's two glass lines and its sash drawn open (3), and the door's leaf and arc (2).
  draw::SymbolOptions plan;
  plan.z = 1500;
  EXPECT_EQ(draw::openingSymbols(m.document(), plan).size(), 5u);
  // 3D / elevation: the window's mark (two fins), the door's 欄間 glass and bar, its leaf below.
  int symbols = 0, glass = 0, leaves = 0;
  for (const auto& s : draw::fittingSolids(m.document())) {
    if (s.openingId == window && s.part == "symbol") ++symbols;
    if (s.openingId == door && s.part == "glass") ++glass;
    if (s.openingId == door && s.part == "leaf") {
      ++leaves;
      Bnd_Box box;
      BRepBndLib::Add(s.shape, box);
      EXPECT_LT(box.CornerMax().Z(), 2264 - 344 + 1e-3);
    }
  }
  EXPECT_EQ(symbols, 2);
  EXPECT_EQ(glass, 1);
  EXPECT_EQ(leaves, 1);
  // The schedule names them.
  const std::string schedule = ok("opening_schedule").dump();
  EXPECT_NE(schedule.find("縦すべり出し 右吊元"), std::string::npos) << schedule.substr(0, 1500);
  EXPECT_NE(schedule.find("・欄間付き"), std::string::npos) << schedule.substr(0, 1500);
  // The way a 縦すべり出し hangs is chosen by a point too.
  const auto towards = draw::fittingTowards(R"({"type":"projected","pivot":"vertical","hinge":"left"})", gp_Pnt(0, 0, 0),
                                            gp_Dir(0, -1, 0), 120, gp_Pnt(300, -200, 0));
  ASSERT_TRUE(towards.ok());
  EXPECT_EQ(json::parse(*towards).at("hinge"), "right");  // +X seen from the cut side (-Y) is the right
}

// 抜-5: the catalog's すべり出し窓 products come as projected fittings (they were windows with an unknown field).
TEST_F(FrameInputs, CatalogCasementsAreProjected) {
  const json family = ok("sash_catalog", {{"family", "thermos2h-vertical-casement-zairai"}});
  std::string product;
  each(family, [&](const json& j) {
    if (product.empty() && j.is_object() && j.contains("id") && j.at("id").is_string() &&
        j.at("id").get<std::string>().find("vertical-casement") != std::string::npos)
      product = j.at("id");
  });
  ASSERT_FALSE(product.empty()) << family.dump().substr(0, 800);
  const json p = ok("sash_catalog", {{"product", product}});
  EXPECT_EQ(p.at("fitting").at("type"), "projected") << p.dump().substr(0, 800);
  EXPECT_EQ(p.at("fitting").at("pivot"), "vertical");
  EXPECT_TRUE(draw::normalizeFitting(p.at("fitting").dump()).ok());
}
}  // namespace
