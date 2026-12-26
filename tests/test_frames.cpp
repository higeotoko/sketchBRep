#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <iostream>
#include <nlohmann/json.hpp>
#include <set>

#include "sbr/ConstructionFrame.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
namespace {
struct Frames : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const char* command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const char* command, json args = json::object()) {
    const auto r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << r.dump();
    return r.value("result", json::object());
  }
  json frame(json inputs = json::object(), json extra = json::object()) {
    extra["inputs"] = inputs;
    extra["preview"] = false;
    extra["expected_revision"] = m.history().revision();
    return ok("generate_frame", extra);
  }
  std::vector<ObjectId> role(const std::string& kind) {
    std::vector<ObjectId> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == kind) out.push_back(o.id);
    return out;
  }
  gp_Pnt endpoint(const ObjectId& id, bool end) {
    const auto* o = m.document().find(id);
    EXPECT_NE(o, nullptr);
    if (const auto* member = std::get_if<LinearMember>(&o->recipe.base))
      return (end ? member->end : member->start).Transformed(m.document().worldTransform(*o));
    const auto& ref = std::get<ComponentInstance>(o->recipe.base);
    const auto* stored = m.document().findDefinition(ref.definitionId);
    EXPECT_NE(stored, nullptr);
    const auto own = applyOverrides(*stored, ref.overrides, m.document().regenContext());
    EXPECT_TRUE(own);
    const auto& member = std::get<LinearMember>(own->objects[0].recipe.base);
    return (end ? member.end : member.start)
        .Transformed(m.document().worldTransform(*o) * own->objects[0].transform);
  }
  void moveLevel(const std::string& id, double delta) {
    auto levels = m.levels();
    for (auto& level : levels)
      if (level.id == id) level.elevation += delta;
    ASSERT_TRUE(m.setLevels(levels));
  }
};
}  // namespace

TEST_F(Frames, StandardFramePreviewApplyAndOneUndo) {
  const auto preview = ok("generate_frame");
  EXPECT_TRUE(preview["preview"]);
  EXPECT_GT(preview["parts"].get<int>(), 700);
  EXPECT_TRUE(m.document().objects().empty());
  EXPECT_TRUE(m.document().definitions().empty());
  EXPECT_TRUE(m.levels().empty());
  const auto made = frame();
  EXPECT_EQ(made["counts"]["through_column"], 4);  // lane posts (D-15): the default is the corners and key points (36 before)
  // lane ownerans1: the floor's build-up stacked by default: the 1st floor's joists carry a 12 mm board (one a cell) as well
  // as the 2nd floor's 28 mm sheets, and the levels from the 1FL up are 24 mm higher (12 board + 12 finish)
  EXPECT_EQ(made["counts"]["floor_sheathing"], 160);
  EXPECT_EQ(made["counts"]["rafter"], 46);
  EXPECT_LT(made["new_definitions"].get<int>(), made["parts"].get<int>() / 10);
  ASSERT_EQ(m.levels().size(), 6u);
  EXPECT_EQ(m.history().undoCount(), 1u);
  const auto count = m.document().objects().size(), defs = m.document().definitions().size();
  EXPECT_GT(defs, 0u);
  const auto through = role("through_column");
  ASSERT_EQ(through.size(), 4u);
  EXPECT_NEAR(endpoint(through[0], false).Z(), 540, 1e-6);
  EXPECT_NEAR(endpoint(through[0], true).Z(), 5960 + 24, 1e-6);
  const auto first = std::get<ComponentInstance>(m.document().find(through[0])->recipe.base).definitionId;
  const auto next = std::get<ComponentInstance>(m.document().find(through[1])->recipe.base).definitionId;
  EXPECT_EQ(first, next);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(m.document().objects().empty());
  EXPECT_TRUE(m.document().definitions().empty());
  EXPECT_TRUE(m.levels().empty());
  ASSERT_TRUE(m.redo());
  EXPECT_EQ(m.document().objects().size(), count);
  EXPECT_EQ(m.document().definitions().size(), defs);
  std::cout << "Frame: " << made["parts"] << " parts, " << made["hardware"] << " hardware/markers, " << defs
            << " definitions, " << made["generation_ms"] << " ms\n";
}

TEST_F(Frames, LevelsStretchSharedColumnsAndMoveRoofWithOneUndo) {
  const auto made = frame();
  const auto column = role("through_column").front(), rafter = role("rafter").front(),
             beam = role("floor_beam").front();
  const auto columnFoot = endpoint(column, false), roofBefore = endpoint(rafter, true),
             beamBefore = endpoint(beam, false);
  moveLevel(made["levels"]["eave_top"], 300);
  EXPECT_NEAR(endpoint(column, false).Z(), columnFoot.Z(), 1e-6);
  EXPECT_NEAR(endpoint(column, true).Z(), 6260 + 24, 1e-6);  // lane ownerans1: +24, the floor's build-up
  EXPECT_NEAR(endpoint(rafter, true).Z(), roofBefore.Z() + 300, 1e-6);
  EXPECT_NEAR(endpoint(beam, false).Z(), beamBefore.Z(), 1e-6);
  const auto ref = std::get<ComponentInstance>(m.document().find(column)->recipe.base);
  EXPECT_FALSE(ref.overrides.empty());
  const auto* def = m.document().findDefinition(ref.definitionId);
  EXPECT_NEAR(std::get<LinearMember>(def->objects[0].recipe.base).end.Z(), 5420 + 24, 1e-6);
  ASSERT_TRUE(m.undo());
  EXPECT_NEAR(endpoint(column, true).Z(), 5960 + 24, 1e-6);
  ASSERT_TRUE(m.redo());
  const auto regenerated = m.generateFrame(json{{"replace", made["frame"]}}.dump());
  ASSERT_TRUE(regenerated) << regenerated.error();
  EXPECT_NEAR(endpoint(role("through_column").front(), true).Z(), 6260 + 24, 1e-6);
}

TEST_F(Frames, ReopenedFrameRegeneratesAndSharesDefinitions) {
  auto made = frame({{"x_bays", 4}, {"y_bays", 4}});
  const std::string path = testing::TempDir() + "timber_frame.sbr";
  ASSERT_TRUE(m.save(path));
  Modeler loaded;
  ASSERT_TRUE(loaded.load(path));
  const auto generated = loaded.generateFrame(json{{"replace", made["frame"]}}.dump());
  ASSERT_TRUE(generated) << generated.error();
  EXPECT_EQ(json::parse(*generated)["new_definitions"], 0);
  const auto count = loaded.document().objects().size(), defs = loaded.document().definitions().size();
  ASSERT_TRUE(loaded.undo());
  ASSERT_TRUE(loaded.redo());
  EXPECT_EQ(loaded.document().objects().size(), count);
  EXPECT_EQ(loaded.document().definitions().size(), defs);
}

TEST_F(Frames, HandEditedPartsAreProtectedAndCanBePreserved) {
  auto made = frame({{"x_bays", 4}, {"y_bays", 4}});
  const auto id = role("through_column").front();
  const auto key = m.document().find(id)->attributes.at("frame_key");
  Modeler::MemberChange change;
  change.width = 137;
  ASSERT_TRUE(m.changeMember(id, change));
  EXPECT_TRUE(std::holds_alternative<LinearMember>(m.document().find(id)->recipe.base));
  const auto history = m.history().undoCount(), count = m.document().objects().size();
  const auto failed = m.generateFrame(json{{"replace", made["frame"]}}.dump());
  EXPECT_FALSE(failed);
  EXPECT_NE(failed.error().find("requires_decision"), std::string::npos);
  EXPECT_EQ(m.history().undoCount(), history);
  EXPECT_EQ(m.document().objects().size(), count);
  const auto kept = m.generateFrame(json{{"replace", made["frame"]}, {"on_modified", "preserve"}}.dump());
  ASSERT_TRUE(kept) << kept.error();
  ASSERT_NE(m.document().find(id), nullptr);
  EXPECT_EQ(std::get<LinearMember>(m.document().find(id)->recipe.base).section.width, 137);
  int copies = 0;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key) ++copies;
  EXPECT_EQ(copies, 1);
  EXPECT_FALSE(m.generateFrame(json{{"replace", made["frame"]}}.dump()));
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().objects().size(), count);
}

TEST_F(Frames, DeletedPartsStayDeletedWhenPreservingEdits) {
  auto made = frame({{"x_bays", 3}, {"y_bays", 3}});
  const auto id = role("rafter").front();
  const std::string key = m.document().find(id)->attributes.at("frame_key");
  ASSERT_TRUE(m.remove({id}));
  EXPECT_FALSE(m.generateFrame(json{{"replace", made["frame"]}}.dump()));
  const auto kept = m.generateFrame(json{{"replace", made["frame"]}, {"on_modified", "preserve"}}.dump());
  ASSERT_TRUE(kept) << kept.error();
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key")) EXPECT_NE(o.attributes.at("frame_key"), key);
  const auto repeated = m.generateFrame(json{{"replace", made["frame"]}, {"on_modified", "preserve"}}.dump());
  ASSERT_TRUE(repeated) << repeated.error();
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key")) EXPECT_NE(o.attributes.at("frame_key"), key);
}

TEST_F(Frames, ReusingAnOwnedGridKeepsItAndBeamDepthKeepsTheTop) {
  const auto made = frame({{"x_bays", 3}, {"y_bays", 3}});
  const auto grid = made["grid"].get<std::string>();
  const auto changed = m.generateFrame(json{{"replace", made["frame"]}, {"inputs", {{"grid", grid}}}}.dump());
  ASSERT_TRUE(changed) << changed.error();
  ASSERT_NE(m.document().find(grid), nullptr);
  ASSERT_NE(m.gridSpec(grid), nullptr);
  const auto id = role("floor_beam").front();
  const double before = geom::exactBounds(m.document().worldShape(id)).CornerMax().Z();
  const auto info = m.memberInfo(id);
  ASSERT_TRUE(info);
  EXPECT_EQ(info->anchor.up, 1);
  Modeler::MemberChange deep;
  deep.depth = 300;
  ASSERT_TRUE(m.changeMember(id, deep));
  EXPECT_NEAR(geom::exactBounds(m.document().worldShape(id)).CornerMax().Z(), before, 1e-6);
}

TEST_F(Frames, RoofVariantsPartialSecondFloorAndMixedFloorZones) {
  const auto made = frame(
      {{"x_bays", 6},
       {"y_bays", 4},
       {"roof", "shed"},
       {"ridge_axis", "y"},
       {"second_floor", {{"x", {0, 4}}, {"y", {0, 4}}}},
       {"floor_zones", json::array({{{"storey", 1}, {"x", {0, 2}}, {"y", {0, 4}}, {"system", "joistless"}}})},
       {"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  EXPECT_EQ(made["counts"]["brace"], 1);
  EXPECT_EQ(made["counts"]["brace_plate"], 2);
  EXPECT_TRUE(role("ridge").empty());
  bool lower = false;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key") && o.attributes.at("frame_key").find("roof/lower/") == 0)
      lower = true;
  EXPECT_TRUE(lower);
  EXPECT_GT(made["warnings"].size(), 2u);
  ASSERT_TRUE(m.undo());
  const auto single =
      frame({{"storeys", 1}, {"x_bays", 3}, {"y_bays", 2}, {"roof", "gable"}, {"ridge_axis", "y"}});
  EXPECT_FALSE(single["levels"].contains("second_fl"));
  EXPECT_TRUE(role("through_column").empty());
  EXPECT_FALSE(role("column").empty());
  EXPECT_EQ(single["counts"]["ridge"], 1);
}

TEST_F(Frames, ExistingGridAndOpeningHeadersUseWorldCoordinates) {
  const auto g = m.createGridLines(gp_Pnt(1000, 2000, 0), {910, 910, 910}, {910, 910});
  ASSERT_TRUE(g);
  auto walls = m.createWalls({gp_Pnt(1000, 2000, 600), gp_Pnt(3730, 2000, 600)}, 120, 2400);
  ASSERT_TRUE(walls);
  const auto cut = m.placeOpenings(walls->front(), gp::DY(), 1, 800, 1000, 700);
  ASSERT_TRUE(cut);
  const auto made = frame({{"grid", g->grid}, {"storeys", 1}, {"opening_hosts", {*cut}}});
  EXPECT_EQ(made["grid"], g->grid);
  EXPECT_EQ(made["counts"]["lintel"], 1);
  EXPECT_EQ(made["counts"]["window_sill"], 1);
  const auto lintel = role("lintel").front();
  // Lane framegen (G-1): the 800 window (965-1,765 on the grid) runs to the columns beside it, X2 and X3 (910 apart).
  EXPECT_NEAR(endpoint(lintel, false).Distance(endpoint(lintel, true)), 910, 1e-6);
  EXPECT_GT(endpoint(lintel, false).X(), 1000);
  gp_Trsf delta;
  delta.SetTranslation(gp_Vec(100, 200, 0));
  const auto before = endpoint(role("column").front(), false);
  ASSERT_TRUE(m.transform({g->grid}, delta, "Move Grid"));
  const auto after = endpoint(role("column").front(), false);
  EXPECT_NEAR(after.X() - before.X(), 100, 1e-6);
  EXPECT_NEAR(after.Y() - before.Y(), 200, 1e-6);
}

TEST_F(Frames, OpeningFramingUsesWallReferenceInsteadOfPickedFace) {
  for (int justification : {-1, 0, 1}) {
    for (double side : {-1., 1.}) {
      Modeler model;
      const auto grid = model.createGridLines({1000, 2000, 0}, {910, 910, 910}, {910, 910});
      ASSERT_TRUE(grid);
      const auto walls = model.createWalls({{1000, 2000, 600}, {3730, 2000, 600}}, 120, 2400, justification);
      ASSERT_TRUE(walls);
      const auto cut = model.placeOpenings(walls->front(), gp_Dir(0, side, 0), 1, 800, 1000, 700);
      ASSERT_TRUE(cut);
      const auto made = model.generateFrame(json{{"inputs", {{"grid", grid->grid}, {"storeys", 1},
                                                           {"opening_hosts", {*cut}}}}}.dump());
      ASSERT_TRUE(made) << made.error();
      int headers = 0, studsInside = 0;
      for (const auto& object : model.document().objects()) {
        if (!object.attributes.count("kind")) continue;
        const auto role = object.attributes.at("kind");
        if (role != "lintel" && role != "window_sill" && role != "stud") continue;
        const auto expanded = construction::frameMemberObject(model.document(), object);
        ASSERT_TRUE(expanded);
        const auto& member = std::get<LinearMember>(expanded->recipe.base);
        const auto world = model.document().worldTransform(*expanded);
        const auto a = member.start.Transformed(world), b = member.end.Transformed(world);
        if (role == "lintel" || role == "window_sill") {
          ++headers;
          EXPECT_NEAR(a.Y(), 2000, 1e-6);
          EXPECT_NEAR(b.Y(), 2000, 1e-6);
        } else if (std::abs(a.Y() - 2000) < 1e-6 && a.X() > 1965 && a.X() < 2765 &&
                   std::min(std::max(a.Z(), b.Z()), 2300.) - std::max(std::min(a.Z(), b.Z()), 1300.) > 1e-6)
          ++studsInside;
      }
      EXPECT_EQ(headers, 2);
      EXPECT_EQ(studsInside, 0);
    }
  }
}

TEST_F(Frames, OpeningConflictsWarnAndKeepStructuralColumnsAndBraces) {
  const auto walls = m.createWalls({{0, 0, 600}, {2730, 0, 600}}, 120, 2400);
  ASSERT_TRUE(walls);
  const auto cut = m.placeOpenings(walls->front(), gp::DY(), 1, 1800, 1000, 700);
  ASSERT_TRUE(cut);
  const auto made = frame({{"x_bays", 3}, {"y_bays", 2}, {"storeys", 1}, {"opening_hosts", {*cut}},
                           {"braces", json::array({{{"storey", 1}, {"from", {1, 0}}, {"to", {2, 0}}}})}});
  EXPECT_EQ(made["counts"]["column"], 12);  // lane framefix (D-1): and a 窓柱 each side of the window
  EXPECT_EQ(made["counts"]["brace"], 1);
  int columns = 0, braces = 0;
  for (const auto& object : m.document().objects()) {
    if (!object.attributes.count("opening_conflict")) continue;
    EXPECT_EQ(object.attributes.at("opening_conflict"), "design_axis");
    EXPECT_EQ(object.attributes.at("opening_host"), *cut);
    EXPECT_EQ(object.attributes.at("opening_index"), "1");
    if (object.attributes.at("kind") == "column") ++columns;
    if (object.attributes.at("kind") == "brace") ++braces;
  }
  EXPECT_EQ(columns, 2);
  EXPECT_EQ(braces, 1);
  EXPECT_GE(made["warnings"].size(), 3u);
  Document reopened;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), reopened));
  int saved = 0;
  for (const auto& object : reopened.objects()) saved += object.attributes.count("opening_conflict");
  EXPECT_EQ(saved, 3);
  ObjectId removed;
  for (const auto& object : m.document().objects())
    if (object.attributes.count("frame_key") && object.attributes.at("frame_key") == "column/1/0/1")
      removed = object.id;
  ASSERT_FALSE(removed.empty());
  ASSERT_TRUE(m.remove({removed}));
  const auto regenerated = m.generateFrame(json{{"replace", made["frame"]}, {"on_modified", "preserve"}}.dump());
  ASSERT_TRUE(regenerated) << regenerated.error();
  const auto updated = json::parse(*regenerated);
  for (const auto& warning : updated["warnings"])
    EXPECT_EQ(warning.get<std::string>().find("column/1/0/1 /"), std::string::npos);
}

TEST_F(Frames, RotatedWallReferenceKeepsOpeningFramingOnItsOwnLine) {
  const auto grid = m.createGridLines({0, 0, 0}, {910, 910, 910}, {910, 910});
  ASSERT_TRUE(grid);
  const auto walls = m.createWalls({{0, 0, 600}, {2730, 0, 600}}, 120, 2400);
  ASSERT_TRUE(walls);
  const auto cut = m.placeOpenings(walls->front(), gp::DY(), 1, 800, 1000, 700);
  ASSERT_TRUE(cut);
  gp_Trsf rotate, translate;
  rotate.SetRotation(gp_Ax1({0, 0, 0}, gp::DZ()), .37);
  translate.SetTranslation(gp_Vec(1000, 2000, 0));
  const auto placement = translate * rotate;
  ASSERT_TRUE(m.transform({grid->grid, *cut}, placement, "Move rotated plan"));
  frame({{"grid", grid->grid}, {"storeys", 1}, {"opening_hosts", {*cut}}});
  for (const auto& id : role("lintel")) {
    const auto a = endpoint(id, false).Transformed(placement.Inverted());
    const auto b = endpoint(id, true).Transformed(placement.Inverted());
    EXPECT_NEAR(a.Y(), 0, 1e-6);
    EXPECT_NEAR(b.Y(), 0, 1e-6);
    EXPECT_NEAR(a.Distance(b), 910, 1e-6);  // lane framegen (G-1): column centre to column centre
  }
}

TEST_F(Frames, StalePreviewBadInputsAndBatchAreAtomic) {
  const auto preview = ok("generate_frame", {{"inputs", {{"x_bays", 3}, {"y_bays", 3}}}});
  const auto grid = m.createGridLines(gp::Origin(), {910}, {910});
  ASSERT_TRUE(grid);
  EXPECT_FALSE(
      call("generate_frame", {{"preview", false}, {"expected_revision", preview["revision"]}})["ok"]);
  const auto size = m.document().objects().size(), defs = m.document().definitions().size(),
             history = m.history().undoCount();
  for (const auto& inputs :
       {json{{"roof_pitch", 0}}, json{{"x_bays", 0}}, json{{"storeys", 3}}, json{{"module", -1}}}) {
    EXPECT_FALSE(
        call("generate_frame",
             {{"preview", false}, {"expected_revision", m.history().revision()}, {"inputs", inputs}})["ok"]);
    EXPECT_EQ(m.document().objects().size(), size);
    EXPECT_EQ(m.document().definitions().size(), defs);
    EXPECT_EQ(m.history().undoCount(), history);
  }
  const json step = {{"command", "generate_frame"},
                     {"args", {{"preview", false}, {"inputs", {{"x_bays", 2}, {"y_bays", 2}}}}}};
  const auto trial = ok("preview", {{"commands", json::array({step})}});
  EXPECT_TRUE(trial["would_succeed"]);
  EXPECT_FALSE(call("batch", {{"commands", json::array({step, {{"command", "no_such_command"}}})}})["ok"]);
  EXPECT_EQ(m.document().objects().size(), size);
  EXPECT_EQ(m.document().definitions().size(), defs);
  EXPECT_EQ(m.history().undoCount(), history);
}

TEST_F(Frames, HardwareUsesSharedShapesAndDoesNotFollowAnEditedColumn) {
  auto made = frame();
  const auto bolt = role("anchor_bolt").front(), column = role("through_column").front();
  const auto before = m.document().worldBounds(*m.document().find(bolt)).CornerMin();
  gp_Trsf delta;
  delta.SetTranslation(gp_Vec(200, 0, 0));
  ASSERT_TRUE(m.transform({column}, delta, "Move Column"));
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(bolt)).CornerMin().X(), before.X(), 1e-6);
  const auto started = std::chrono::steady_clock::now();
  m.setTagVisible("金物", false);
  for (const auto& o : m.document().objects())
    if (o.layer == "金物") EXPECT_FALSE(m.document().isVisible(o.id));
  const double elapsed =
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
  std::cout << "Frame tag toggle and visibility checks: " << elapsed << " ms\n";
  EXPECT_GT(made["hardware"].get<int>(), 250);
}

TEST_F(Frames, MovingAnAncestorProtectsTheFramesWorldPlacement) {
  const auto parent = m.createGridLines(gp::Origin(), {910}, {910});
  ASSERT_TRUE(parent);
  ASSERT_TRUE(m.setActiveGroup(parent->grid));
  const auto made = frame({{"x_bays", 2}, {"y_bays", 2}});
  const auto column = role("through_column").front();
  const auto before = endpoint(column, false);
  gp_Trsf shift;
  shift.SetTranslation(gp_Vec(200, 300, 0));
  ASSERT_TRUE(m.transform({parent->grid}, shift, "Move Building"));
  const auto count = m.history().undoCount();
  const auto result = m.generateFrame(json{{"replace", made["frame"]}}.dump());
  EXPECT_FALSE(result);
  EXPECT_NE(result.error().find("requires_decision"), std::string::npos);
  EXPECT_EQ(m.history().undoCount(), count);
  EXPECT_NEAR(endpoint(column, false).X(), before.X() + 200, 1e-6);
  EXPECT_NEAR(endpoint(column, false).Y(), before.Y() + 300, 1e-6);
}

// docs/343: asked to, the frame leaves out the columns standing in an opening (and their connections); the brace stays
// flagged; without asking, nothing changes (OpeningConflictsWarnAndKeepStructuralColumnsAndBraces).
TEST_F(Frames, ColumnsInOpeningsCanBeLeftOut) {
  const auto walls = m.createWalls({{0, 0, 600}, {2730, 0, 600}}, 120, 2400);
  ASSERT_TRUE(walls);
  const auto cut = m.placeOpenings(walls->front(), gp::DY(), 1, 1800, 1000, 700);
  ASSERT_TRUE(cut);
  const auto made = frame({{"x_bays", 3}, {"y_bays", 2}, {"storeys", 1}, {"opening_hosts", {*cut}}, {"omit_columns_in_openings", true},
                           {"braces", json::array({{{"storey", 1}, {"from", {1, 0}}, {"to", {2, 0}}}})}});
  // Lane framegen (G-5): the two columns in the opening are the brace's ends: they stay (told); the brace stays flagged.
  // Lane framefix (D-1): and a 窓柱 each side of the window (2 more, with their 4 connections).
  EXPECT_EQ(made["counts"]["column"], 12);
  int flaggedColumns = 0, flaggedBraces = 0, connections = 0;
  for (const auto& object : m.document().objects()) {
    const auto kind = object.attributes.find("kind");
    if (kind != object.attributes.end() && kind->second == "column_connection") ++connections;
    if (!object.attributes.count("opening_conflict")) continue;
    if (object.attributes.at("kind") == "column") ++flaggedColumns;
    if (object.attributes.at("kind") == "brace") ++flaggedBraces;
  }
  EXPECT_EQ(flaggedColumns, 2);
  EXPECT_EQ(flaggedBraces, 1);
  const auto count = [](const json& r, const std::string& text) {
    int n = 0;
    for (const auto& w : r["warnings"]) n += w.get<std::string>().rfind(text, 0) == 0;
    return n;
  };
  EXPECT_EQ(count(made, "開口の中の柱を省きました"), 0);
  EXPECT_EQ(count(made, "開口と筋かいの競合"), 2);
  EXPECT_EQ(made["counts"]["column_connection"], 24);
  EXPECT_EQ(connections, 24);
  // With no brace there, the two columns in the opening are left out (docs/343), with their connections.
  ASSERT_TRUE(m.undo());
  const auto plain = frame({{"x_bays", 3}, {"y_bays", 2}, {"storeys", 1}, {"opening_hosts", {*cut}}, {"omit_columns_in_openings", true}});
  EXPECT_EQ(plain["counts"]["column"], 10);  // 10 less the 2 in the opening, and the 2 窓柱 (lane framefix D-1)
  EXPECT_EQ(count(plain, "開口の中の柱を省きました"), 2);
  EXPECT_EQ(plain["counts"]["column_connection"], 20);  // 10 columns' feet and heads: the left-out ones' went with them
}
