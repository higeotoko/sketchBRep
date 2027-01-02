// Lane modeler-c (roadmap C2-2, what docs/lanes/corners.md left): walls without the mitre mark
// (older files, corners kept butted), corners of files from before docs/107, sharp folds, walls
// moved across other walls. As in test_wall_junctions.cpp each scene checks the solids: together
// they are exactly the walls' bands laid over each other, and no two share anything.
#include <cmath>
#include <gtest/gtest.h>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRep_Tool.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Pnt.hxx>
#include <TopExp_Explorer.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"
#include "sbr/geom/Measure.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
const double kPi = 3.14159265358979323846;
const double kRoot2 = std::sqrt(2.0);

struct Box {
  double x0, y0, z0, x1, y1, z1;
};

struct ModelerC : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // Walls 200 thick, 3000 high, without the mitre mark (as older files have them).
  json walls(const json& points, double thickness = 200, bool mitre = false) {
    return ok("create_wall", {{"points", points}, {"thickness", thickness}, {"height", 3000}, {"mitre", mitre}})["ids"];
  }
  Box box(const std::string& id) {
    const auto b = sbr::geom::exactBounds(modeler.document().worldShape(*modeler.document().find(id)));
    return {b.CornerMin().X(), b.CornerMin().Y(), b.CornerMin().Z(), b.CornerMax().X(), b.CornerMax().Y(), b.CornerMax().Z()};
  }
  double volume(const std::string& id) { return sbr::geom::volume(modeler.document().find(id)->shape); }
  double total(const json& ids) {
    double sum = 0.0;
    for (const json& id : ids) sum += volume(id.get<std::string>());
    return sum;
  }
  double overlap(const json& ids) {
    double sum = 0.0;
    for (std::size_t i = 0; i < ids.size(); ++i)
      for (std::size_t j = i + 1; j < ids.size(); ++j) {
        const auto a = modeler.document().worldShape(*modeler.document().find(ids[i].get<std::string>()));
        const auto b = modeler.document().worldShape(*modeler.document().find(ids[j].get<std::string>()));
        BRepAlgoAPI_Common common(a, b);
        if (!common.IsDone() || common.Shape().IsNull()) continue;
        for (TopExp_Explorer e(common.Shape(), TopAbs_SOLID); e.More(); e.Next()) sum += sbr::geom::volume(e.Current());
      }
    return sum;
  }
  void expectTight(const json& ids, double plan, const char* what) {
    EXPECT_NEAR(total(ids), plan * 3000, 30.0) << what;
    EXPECT_NEAR(overlap(ids), 0.0, 30.0) << what;
  }
  json all(std::initializer_list<json> lists) {
    json out = json::array();
    for (const json& list : lists)
      for (const json& id : list) out.push_back(id);
    return out;
  }
  std::size_t openings(const std::string& id) {
    const json hosts = ok("list_openings", {{"ids", {id}}})["hosts"];
    return hosts.empty() ? 0u : hosts[0]["openings"].size();
  }
  bool has(const json& id, const char* attribute) {
    return modeler.document().find(id.get<std::string>())->attributes.count(attribute) > 0;
  }
};
}  // namespace

// --- walls without the mark ---------------------------------------------------------------------

TEST_F(ModelerC, AButtedCornerAtAnAngleIsTight) {
  // 45 degrees: the first wall runs on to the second one's outer face, the second starts at the
  // first one's inner face. Their square ends used to leave a wedge open and one doubled.
  const json two = walls({{0, 0}, {6000, 0}, {8000, 2000}});
  EXPECT_FALSE(has(two[0], "corner_mitre"));
  // Two bands of 200 on lines of 6000 and 2000 sqrt 2 that meet in a point: as much as mitred.
  expectTight(two, (6000 + 2000 * kRoot2) * 200, "as drawn");
  // Butted, not mitred: the first wall has all of the corner (it reaches the outer point).
  // Butted, not mitred: the first wall has all of the corner, up to the second one's outer face
  // (x - y = 6000 + 100 sqrt 2).
  EXPECT_NEAR(box(two[0]).x1, 6000 + 100 * kRoot2 + 100, 1e-6);
  EXPECT_NEAR(total({two[0]}), (6000 + 100 * kRoot2) * 200 * 3000, 30.0);
  // The second wall moved outwards: both follow, the corner stays tight; one undo step.
  const auto steps = modeler.history().undoCount();
  ok("move", {{"ids", {two[1]}}, {"vector", {500, -500, 0}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  expectTight(two, (7000 + 1500 * kRoot2) * 200, "moved");
  // Square corners have nothing added (as before).
  const json square = walls({{0, 5000}, {3000, 5000}, {3000, 8000}});
  EXPECT_FALSE(has(square[0], "corner_mitre_made"));
  EXPECT_FALSE(has(square[1], "corner_mitre_made"));
  expectTight(square, 6000.0 * 200, "square");
}

TEST_F(ModelerC, APartitionAtAnAngleWithoutTheMark) {
  const json host = walls({{0, 0}, {6000, 0}});
  const double c = std::cos(60 * kPi / 180), s = std::sin(60 * kPi / 180);
  const json partition = walls({{3000, 0}, {3000 + 2000 * c, 2000 * s}});
  const json ids = all({host, partition});
  expectTight(ids, 6000.0 * 200 + (2000 - 100 / s) * 200, "as drawn");
  EXPECT_NEAR(box(partition[0]).y0, 100, 1e-6);
  ok("move", {{"ids", host}, {"vector", {0, -300, 0}}});
  expectTight(ids, 6000.0 * 200 + (2000 + (300 - 100) / s) * 200, "wall moved");
}

TEST_F(ModelerC, AThirdWallAtACornerWithoutTheMark) {
  const json corner = walls({{0, 0}, {4000, 0}, {4000, 4000}});
  const double before = total(corner);
  const json inside = walls({{4000, 0}, {2000, 2000}});
  EXPECT_NEAR(total(corner), before, 30.0);  // the corner stays the corner it is
  expectTight(all({corner, inside}), 8000.0 * 200 + (2000 * kRoot2 - 100 * kRoot2) * 200 - 100.0 * 100, "from inside");
  ok("delete", {{"ids", inside}});
  const json outside = walls({{4000, 0}, {6000, -2000}});
  expectTight(all({corner, outside}), 8000.0 * 200 + (2000 * kRoot2 - 100 * kRoot2) * 200 + 100.0 * 100, "from outside");
}

TEST_F(ModelerC, MarkedAndUnmarkedWallsTogether) {
  // A mitred corner (the wall tool) with an unmarked wall of an older file coming to it, and an
  // unmarked corner with a marked wall coming to it.
  const json mitred = walls({{0, 0}, {4000, 0}, {4000, 4000}}, 200, true);
  const json plain = walls({{4000, 0}, {2000, 2000}});
  expectTight(all({mitred, plain}), 8000.0 * 200 + (2000 * kRoot2 - 100 * kRoot2) * 200 - 100.0 * 100, "unmarked third");
  const json butted = walls({{10000, 0}, {14000, 0}, {14000, 4000}});
  const json marked = walls({{14000, 0}, {12000, 2000}}, 200, true);
  expectTight(all({butted, marked}), 8000.0 * 200 + (2000 * kRoot2 - 100 * kRoot2) * 200 - 100.0 * 100, "marked third");
  // A corner of one marked and one unmarked wall at an angle: butted, tight.
  const json first = walls({{0, 10000}, {6000, 10000}}, 200, true);
  const json second = walls({{6000, 10000}, {8000, 12000}});
  expectTight(all({first, second}), (6000 + 2000 * kRoot2) * 200, "mixed corner");
}

TEST_F(ModelerC, TheMarkTakenOffLeavesAnAngledCornerButtedAndTight) {
  const json two = walls({{0, 0}, {6000, 0}, {8000, 2000}}, 200, true);
  const double mitredFirst = total({two[0]});
  ok("mitre_wall_corners", {{"ids", two}, {"on", false}});
  expectTight(two, (6000 + 2000 * kRoot2) * 200, "butted");
  EXPECT_GT(total({two[0]}), mitredFirst + 1000.0);  // the first wall has the corner now
  ok("mitre_wall_corners", {{"ids", two}, {"on", true}});
  expectTight(two, (6000 + 2000 * kRoot2) * 200, "mitred again");
  EXPECT_NEAR(total({two[0]}), mitredFirst, 30.0);
}

// --- corners of files from before docs/107 -------------------------------------------------------

TEST_F(ModelerC, AnAngledCornerLeftAtTheSquareDistancesIsJoined) {
  // As the wall tool made them then: the first wall 100 past the point, the second from 100 after it.
  const json first = walls({{0, 0}, {6100, 0}});
  const json second = walls({{6000 + 100 / kRoot2, 100 / kRoot2}, {8000, 2000}});
  const json two = all({first, second});
  // Any change to the walls settles them (here: another wall drawn far away).
  walls({{0, 20000}, {1000, 20000}});
  expectTight(two, (6000 + 2000 * kRoot2) * 200, "closed");
  // Moved: the ends go to the faces, as at a corner drawn now.
  ok("move", {{"ids", second}, {"vector", {500, -500, 0}}});
  expectTight(two, (7000 + 1500 * kRoot2) * 200, "moved");
  EXPECT_NEAR(box(first[0]).x1, 7000 + 100 * kRoot2 + 100, 1e-6);
}

// --- sharp folds ----------------------------------------------------------------------------------

TEST_F(ModelerC, ASharpFoldIsCutBlunt) {
  // Two walls that double back at 10 degrees. In the fold's own frame (x along the bisector
  // from the point, v across it) one wall is: from the cap line (x = -100) along the bisector
  // to where its inner face crosses it, that face to its far end, and its outer face back.
  const double a = 10 * kPi / 180, half = a / 2, c = std::cos(half), s = std::sin(half);
  const double corners[5][2] = {{-100, 0}, {100 / s, 0}, {4000 * c + 100 * s, 4000 * s - 100 * c}, {4000 * c - 100 * s, 4000 * s + 100 * c},
                                {-100, 100 / c - 100 * s / c}};
  double area = 0.0;
  for (int i = 0; i < 5; ++i) area += (corners[i][0] * corners[(i + 1) % 5][1] - corners[(i + 1) % 5][0] * corners[i][1]) / 2;
  for (const bool mitre : {false, true}) {
    const json two = walls({{4000, 0}, {0, 0}, {4000 * std::cos(a), 4000 * std::sin(a)}}, 200, mitre);
    ASSERT_EQ(two.size(), 2u);
    EXPECT_NEAR(overlap(two), 0.0, 30.0) << mitre;
    for (const json& id : two) {
      EXPECT_NEAR(volume(id.get<std::string>()), area * 3000, 60.0) << mitre;
      // Nothing beyond the cap: 100 behind the point along the bisector.
      const auto shape = modeler.document().worldShape(*modeler.document().find(id.get<std::string>()));
      double back = 1e300;
      for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
        back = std::min(back, p.X() * c + p.Y() * s);
      }
      EXPECT_NEAR(back, -100.0, 1e-6) << mitre;
    }
    ok("delete", {{"ids", two}});
  }
}

TEST_F(ModelerC, ASharpFoldFollowsAMove) {
  const double a = 10 * kPi / 180;
  const json two = walls({{4000, 0}, {0, 0}, {4000 * std::cos(a), 4000 * std::sin(a)}});
  const double before = total(two);
  // The first wall 300 down: the point goes along the second wall's line; both change.
  const auto steps = modeler.history().undoCount();
  ok("move", {{"ids", {two[0]}}, {"vector", {0, -300, 0}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_NEAR(overlap(two), 0.0, 30.0);
  // The point is where the lines meet now: 300 / tan(a) farther out; each wall that much longer
  // (the second on its own line by 300 / sin(a)).
  EXPECT_NEAR(total(two), before + (300 / std::tan(a) + 300 / std::sin(a)) * 200 * 3000, 60.0);
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(total(two), before, 30.0);
}

// --- plans: no seam where a third wall is cut by the corner it comes to ---------------------------

// docs/165 leaves out the line between two walls of one build-up where they touch. The cut end
// of a wall that comes to a corner (a V, or a slanted line) is such a place as well: every cut
// line drawn lies on the outline of exactly one wall, none between two.
TEST_F(ModelerC, NoSeamInAPlanWhereAThirdWallIsCutByACorner) {
  auto typed = [&](const json& points, bool mitre) {
    return ok("create_wall", {{"points", points}, {"type", "interior_board"}, {"height", 3000}, {"mitre", mitre}})["ids"];
  };
  for (const bool mitre : {true, false}) {
    const json corner = typed({{0, 0}, {4000, 0}, {4000, 4000}}, mitre);
    const json inside = typed({{4000, 0}, {2000, 2000}}, mitre);
    const json tee = typed({{1000, 0}, {2000, 1500}}, mitre);  // a T at an angle
    const json ids = all({corner, inside, tee});
    EXPECT_NEAR(overlap(ids), 0.0, 30.0) << mitre;
    const auto view = sbr::draw::makeView(modeler.document(), sbr::draw::planView(1100));
    ASSERT_TRUE(view) << view.error();
    int lines = 0;
    for (const auto& item : view->items) {
      if (item.pen != sbr::draw::Pen::Cut || item.kind != sbr::draw::Item::Kind::Line) continue;
      ++lines;
      const gp_Pnt mid((item.points[0].X() + item.points[1].X()) / 2, (item.points[0].Y() + item.points[1].Y()) / 2, 1100);
      int on = 0, in = 0;
      for (const json& id : ids) {
        BRepClass3d_SolidClassifier where(modeler.document().worldShape(*modeler.document().find(id.get<std::string>())), mid, 1e-3);
        on += where.State() == TopAbs_ON;
        in += where.State() == TopAbs_IN;
      }
      EXPECT_EQ(on, 1) << mitre << ": " << mid.X() << ", " << mid.Y();
      EXPECT_EQ(in, 0) << mitre << ": " << mid.X() << ", " << mid.Y();
    }
    EXPECT_GT(lines, 8) << mitre;
    ok("delete", {{"ids", ids}});
  }
}

// --- walls moved across walls -----------------------------------------------------------------------

TEST_F(ModelerC, AWallMovedAcrossAWallIsParted) {
  const json standing = walls({{3000, -1000}, {3000, 3000}});
  const std::string wall = walls({{0, -3000}, {6000, -3000}})[0];
  ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 900}, {"height", 1200}, {"sill", 900}});
  ASSERT_EQ(openings(wall), 2u);
  const double standingBefore = total(standing);
  const auto steps = modeler.history().undoCount();
  const json moved = ok("move", {{"ids", {wall}}, {"vector", {0, 4000, 0}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  ASSERT_TRUE(moved.contains("joined_walls")) << moved.dump();
  EXPECT_EQ(moved["joined_walls"]["split"]["walls"], 1);
  ASSERT_EQ(moved["joined_walls"]["split"]["new_ids"].size(), 1u);
  const std::string far = moved["joined_walls"]["split"]["new_ids"][0];
  // One to each face of the standing wall, which stays as it is; an opening in each.
  EXPECT_NEAR(box(wall).x0, 0, 1e-6);
  EXPECT_NEAR(box(wall).x1, 2900, 1e-6);
  EXPECT_NEAR(box(far).x0, 3100, 1e-6);
  EXPECT_NEAR(box(far).x1, 6000, 1e-6);
  EXPECT_NEAR(box(far).y0, 900, 1e-6);
  EXPECT_NEAR(total(standing), standingBefore, 30.0);
  EXPECT_NEAR(overlap(all({standing, json{wall, far}})), 0.0, 30.0);
  EXPECT_EQ(openings(wall), 1u);
  EXPECT_EQ(openings(far), 1u);
  EXPECT_NEAR(volume(wall), (2900.0 * 3000 - 900 * 1200) * 200, 30.0);
  EXPECT_NEAR(volume(far), (2900.0 * 3000 - 900 * 1200) * 200, 30.0);
  EXPECT_EQ(modeler.document().find(far)->attributes.at("kind"), "wall");
  // Each part is a wall of its own: the far one made longer.
  const json info = ok("member_info", {{"id", far}});
  EXPECT_NEAR(info["fields"][0]["value"].get<double>(), 2900, 1e-6);
  // One undo: the wall whole again, where it was.
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(modeler.document().find(far), nullptr);
  EXPECT_NEAR(box(wall).x1, 6000, 1e-6);
  EXPECT_NEAR(box(wall).y0, -3100, 1e-6);
  EXPECT_EQ(openings(wall), 2u);
  // Asked not to keep joints: moved as it is, across the other wall.
  const json alone = ok("move", {{"ids", {wall}}, {"vector", {0, 4000, 0}}, {"keep_joins", false}});
  EXPECT_FALSE(alone.contains("joined_walls"));
  EXPECT_NEAR(box(wall).x1, 6000, 1e-6);
}

TEST_F(ModelerC, AWallWithAnOpeningWhereItCrossesStaysWhole) {
  const json standing = walls({{3000, -1000}, {3000, 3000}});
  const std::string wall = walls({{0, -3000}, {6000, -3000}})[0];
  ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 900}, {"height", 1200}, {"sill", 900}});
  const json moved = ok("move", {{"ids", {wall}}, {"vector", {0, 4000, 0}}});
  ASSERT_TRUE(moved.contains("joined_walls")) << moved.dump();
  EXPECT_FALSE(moved["joined_walls"].contains("split"));
  ASSERT_EQ(moved["joined_walls"]["unsplit"].size(), 1u);
  EXPECT_EQ(moved["joined_walls"]["unsplit"][0], modeler.document().find(wall)->name);
  EXPECT_NEAR(box(wall).x1, 6000, 1e-6);
  EXPECT_EQ(openings(wall), 1u);
}

TEST_F(ModelerC, AWallMovedOrTurnedAcrossTwoWallsIsThreeWalls) {
  const json first = walls({{0, 0}, {6000, 0}}), second = walls({{0, 2000}, {6000, 2000}});
  // On x = 8000 from y = -1500 to 3500, moved 5000 to the left: across both.
  const std::string wall = walls({{8000, -1500}, {8000, 3500}}, 100)[0];
  const json moved = ok("move", {{"ids", {wall}}, {"vector", {-5000, 0, 0}}});
  ASSERT_TRUE(moved.contains("joined_walls")) << moved.dump();
  ASSERT_EQ(moved["joined_walls"]["split"]["new_ids"].size(), 2u);
  const std::string middle = moved["joined_walls"]["split"]["new_ids"][0], last = moved["joined_walls"]["split"]["new_ids"][1];
  EXPECT_NEAR(box(wall).y1, -100, 1e-6);
  EXPECT_NEAR(box(middle).y0, 100, 1e-6);
  EXPECT_NEAR(box(middle).y1, 1900, 1e-6);
  EXPECT_NEAR(box(last).y0, 2100, 1e-6);
  EXPECT_NEAR(box(last).y1, 3500, 1e-6);
  EXPECT_NE(modeler.document().find(middle)->name, modeler.document().find(last)->name);
  expectTight(all({first, second, json{wall, middle, last}}), 2 * 6000.0 * 200 + (1400.0 + 1800 + 1400) * 100, "moved across two");
  // The middle part stands between the two walls as a partition drawn there: the first wall
  // moved 300 down, it follows.
  ok("move", {{"ids", first}, {"vector", {0, -300, 0}}});
  EXPECT_NEAR(box(middle).y0, -200, 1e-6);
  ASSERT_TRUE(modeler.undo());
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(modeler.document().find(middle), nullptr);
  // Turned across: a wall beside the first one, a quarter turn about its middle, at an angle of 80 degrees.
  const std::string beside = walls({{500, -3000}, {6500, -3000}}, 100)[0];
  const json turned = ok("rotate", {{"ids", {beside}}, {"axis_origin", {3000, -3000, 0}}, {"angle", 80}});
  ASSERT_TRUE(turned.contains("joined_walls")) << turned.dump();
  ASSERT_EQ(turned["joined_walls"]["split"]["new_ids"].size(), 1u);
  const std::string beyond = turned["joined_walls"]["split"]["new_ids"][0];
  // Cut along the first wall's faces, at an angle (the ends fitted to the faces): nothing twice.
  EXPECT_NEAR(overlap(all({first, json{beside, beyond}})), 0.0, 30.0);
  EXPECT_NEAR(box(beside).y1, -100, 1e-6);
  EXPECT_NEAR(box(beyond).y0, 100, 1e-6);
}

// === stage 2: C2-1 (what docs/lanes/corners.md left) ===============================================

namespace {
struct ModelerC2 : ModelerC {
  // A 6000 x 4000 room of 200 walls (south, east, north, west), butted.
  json room() { return walls({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}); }
  double field(const std::string& id, const std::string& key) {
    const json info = ok("member_info", {{"id", id}});
    for (const json& f : info["fields"])
      if (f["key"] == key) return f["value"].get<double>();
    return -1.0;
  }
};
}  // namespace

// --- a wall with openings made thicker ---------------------------------------------------------------

TEST_F(ModelerC2, AWallWithOpeningsIsMadeThickerByItsSideFace) {
  const json ids = room();
  const std::string south = ids[0];
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 900}, {"height", 1200}, {"sill", 900}});
  const double before = volume(south);
  const double face = before / 200;  // the wall's face less its openings
  // The outer face pulled 100: thickness 300; it stays a wall, the openings go through it.
  const auto steps = modeler.history().undoCount();
  const json pulled = ok("push_pull", {{"id", south}, {"face", {{"normal", {0, -1, 0}}}}, {"distance", 100}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(pulled["parameter"], "wall.thickness");
  EXPECT_FALSE(pulled.contains("walls_edited_directly"));
  EXPECT_NEAR(field(south, "thickness"), 300, 1e-6);
  EXPECT_NEAR(box(south).y0, -200, 1e-6);
  EXPECT_NEAR(box(south).y1, 100, 1e-6);
  // The corner walls run on to the new outer face: the wall's face area grows with them only
  // by nothing (its own length is as it was); every opening is cut right through.
  EXPECT_NEAR(volume(south), face * 300, 30.0);
  EXPECT_EQ(openings(south), 2u);
  EXPECT_NEAR(ok("list_openings", {{"ids", {south}}})["hosts"][0]["openings"][0]["depth"].get<double>(), 300, 1e-6);
  EXPECT_NEAR(overlap(ids), 0.0, 30.0);
  // The inner face pushed 50 into the room (thinner): 250.
  ok("push_pull", {{"id", south}, {"face", {{"normal", {0, 1, 0}}}}, {"distance", -50}});
  EXPECT_NEAR(field(south, "thickness"), 250, 1e-6);
  EXPECT_NEAR(box(south).y1, 50, 1e-6);
  EXPECT_NEAR(volume(south), face * 250, 30.0);
  EXPECT_EQ(openings(south), 2u);
  // The typed thickness too (it used to be refused for a wall with openings).
  ok("change_member", {{"id", south}, {"thickness", 150}, {"keep", "left"}});
  EXPECT_NEAR(box(south).y1, 50, 1e-6);
  EXPECT_NEAR(box(south).y0, -100, 1e-6);
  EXPECT_NEAR(volume(south), face * 150, 30.0);
  ASSERT_TRUE(modeler.undo());
  ASSERT_TRUE(modeler.undo());
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(volume(south), before, 30.0);
}

// --- G-10: said when a wall stops being a wall --------------------------------------------------------

TEST_F(ModelerC2, AnEditThatLeavesAWallNoWallSaysSoOnce) {
  const json ids = room();
  const std::string south = ids[0];
  EXPECT_FALSE(modeler.isEditedWall(south));
  // Its end, side and top faces keep it a wall: nothing said.
  json r = ok("push_pull", {{"id", south}, {"face", {{"normal", {0, 0, 1}}}}, {"distance", 300}});
  EXPECT_FALSE(r.contains("walls_edited_directly"));
  // Its bottom face pushed: no wall any more. Not refused (docs/90 B-08), but said.
  const std::size_t serial = modeler.editedWallsSerial();
  r = ok("push_pull", {{"id", south}, {"face", {{"normal", {0, 0, -1}}}}, {"distance", 200}});
  ASSERT_TRUE(r.contains("walls_edited_directly")) << r.dump();
  EXPECT_EQ(r["walls_edited_directly"]["names"][0], modeler.document().find(south)->name);
  EXPECT_EQ(modeler.editedWallsSerial(), serial + 1);
  EXPECT_TRUE(modeler.isEditedWall(south));
  // Edited again: it was no wall already, nothing more is said.
  r = ok("push_pull", {{"id", south}, {"face", {{"normal", {0, 0, -1}}}}, {"distance", 100}});
  EXPECT_FALSE(r.contains("walls_edited_directly"));
  EXPECT_EQ(modeler.editedWallsSerial(), serial + 1);
  // Undone: a wall again.
  ASSERT_TRUE(modeler.undo());
  ASSERT_TRUE(modeler.undo());
  EXPECT_FALSE(modeler.isEditedWall(south));
  // Moving, turning in plan, openings, a roof's cut: still walls, nothing said.
  r = ok("move", {{"ids", {south}}, {"vector", {0, -300, 0}}});
  EXPECT_FALSE(r.contains("walls_edited_directly"));
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 900}, {"height", 1200}, {"sill", 900}});
  EXPECT_EQ(modeler.editedWallsSerial(), serial + 1);
  // Tipped over: no wall.
  r = ok("rotate", {{"ids", {ids[2]}}, {"axis_origin", {0, 4000, 0}}, {"axis_direction", {1, 0, 0}}, {"angle", 30}});
  EXPECT_TRUE(r.contains("walls_edited_directly")) << r.dump();
}

// --- beams from wall to wall ---------------------------------------------------------------------------

TEST_F(ModelerC2, ABeamFromWallToWallFollowsTheWalls) {
  const json ids = room();
  const std::string south = ids[0], east = ids[1], north = ids[2];
  auto beam = [&](const json& a, const json& b) {
    return ok("create_member", {{"start", a}, {"end", b}, {"role", "beam"}, {"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 240}}}})["id"]
        .get<std::string>();
  };
  // On the walls' lines, on top of the walls; one to the inner faces; one ending on a post in the room.
  const std::string onLines = beam({2000, 0, 3000}, {2000, 4000, 3000});
  const std::string toFaces = beam({4000, 100, 2700}, {4000, 3900, 2700});
  const std::string toPost = beam({1000, 0, 3000}, {1000, 2000, 3000});
  // The south wall 500 outwards: each beam's south end goes with it, the other end stays.
  const auto steps = modeler.history().undoCount();
  json moved = ok("move", {{"ids", {south}}, {"vector", {0, -500, 0}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(moved["joined_walls"]["beams"], 3) << moved.dump();
  EXPECT_NEAR(box(onLines).y0, -500, 1e-6);
  EXPECT_NEAR(box(onLines).y1, 4000, 1e-6);
  EXPECT_NEAR(box(toFaces).y0, -400, 1e-6);
  EXPECT_NEAR(box(toFaces).y1, 3900, 1e-6);
  EXPECT_NEAR(box(toPost).y0, -500, 1e-6);
  EXPECT_NEAR(box(toPost).y1, 2000, 1e-6);
  EXPECT_NEAR(field(onLines, "length"), 4500, 1e-6);
  EXPECT_NEAR(box(onLines).x0, 2000 - 52.5, 1e-6);  // on its own line still
  // The north wall made 100 thicker towards the room: the beam to its face is shorter, the one on its line is as it was.
  moved = ok("push_pull", {{"id", north}, {"face", {{"normal", {0, -1, 0}}}}, {"distance", 100}});
  EXPECT_NEAR(box(toFaces).y1, 3800, 1e-6);
  EXPECT_NEAR(box(onLines).y1, 4000, 1e-6);
  // The east wall moved: the beams run along it, not across: they stay.
  moved = ok("move", {{"ids", {east}}, {"vector", {700, 0, 0}}});
  EXPECT_FALSE(moved["joined_walls"].contains("beams"));
  EXPECT_NEAR(box(toFaces).x0, 4000 - 52.5, 1e-6);
  // The south wall turned 5 degrees about its west end: the beams end on its line where it is now.
  ok("rotate", {{"ids", {south}}, {"axis_origin", {0, -500, 0}}, {"angle", 5}});
  EXPECT_NEAR(box(onLines).y0, -500 + 2000 * std::tan(5 * kPi / 180), 1e-6);
  EXPECT_NEAR(box(onLines).x0, 2000 - 52.5, 1e-6);
  // Asked not to keep joints: the beams stay.
  ASSERT_TRUE(modeler.undo());
  ok("move", {{"ids", {south}}, {"vector", {0, 300, 0}}, {"keep_joins", false}});
  EXPECT_NEAR(box(onLines).y0, -500, 1e-6);
}

// === stage 3: C1-1 (what docs/lanes/roof.md left) ====================================================

namespace {
struct ModelerC3 : ModelerC {
  // A ground floor 12000 x 8000 (walls to 3000) with an upper storey over its west 8000 (walls 3000..6000).
  json upper;
  void storeys() {
    walls({{0, 0}, {12000, 0}, {12000, 8000}, {0, 8000}, {0, 0}});
    upper = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 8000}, {0, 8000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}, {"base", 3000}})["ids"];
  }
  json roofArgs(bool cut) {
    return {{"outline", {{0, 0}, {12000, 0}, {12000, 8000}, {0, 8000}}}, {"kind", "hip"}, {"height", 3000}, {"cut_by_upper_storey", cut}};
  }
  double x0(const json& info) {
    double least = 1e300;
    for (const json& p : info["outline"]) least = std::min(least, p[0].get<double>());
    return least;
  }
};
}  // namespace

TEST_F(ModelerC3, ARoofDrawnOverTheWholeFloorIsCutByTheUpperStoreyAtOnce) {
  storeys();
  const auto steps = modeler.history().undoCount();
  const json made = ok("create_roof", roofArgs(true));
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);  // drawn and cut: one step
  EXPECT_EQ(made["cut"], 1);
  const std::string roof = made["id"];
  // What is left: east of the upper storey's wall line, that side against the wall.
  EXPECT_NEAR(x0(made), 8000, 1e-3);
  EXPECT_EQ(made["wall_sides"].size(), 1u);
  // The same roof as one drawn there by hand and cut by the button.
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(modeler.document().find(roof), nullptr);
  const json plain = ok("create_roof", roofArgs(false));
  EXPECT_FALSE(plain.contains("cut"));
  EXPECT_NEAR(x0(plain), 0, 1e-3);
  const json byHand = ok("cut_roof_by_upper_storey", {{"id", plain["id"]}})["roofs"][0];
  EXPECT_NEAR(byHand["plan_area"].get<double>(), made["plan_area"].get<double>(), 1e-6);
  EXPECT_NEAR(byHand["slope_area"].get<double>(), made["slope_area"].get<double>(), 1e-6);
  // With no storey standing higher, the roof is as drawn (nothing refused).
  sbr::doc::Modeler other;
  CommandApi api2{other};
  const json alone = json::parse(api2.execute(json{{"command", "create_roof"}, {"args", roofArgs(true)}}.dump()));
  ASSERT_TRUE(alone.value("ok", false)) << alone.dump();
  EXPECT_EQ(alone["result"]["cut"], 0);
}

TEST_F(ModelerC3, ACutRoofIsCutAgainWhenTheUpperStoreysWallMoves) {
  storeys();
  const std::string roof = ok("create_roof", roofArgs(true))["id"];
  const double whole = [&] {
    sbr::doc::Modeler other;
    CommandApi api2{other};
    return json::parse(api2.execute(json{{"command", "create_roof"}, {"args", roofArgs(false)}}.dump()))["result"]["plan_area"].get<double>();
  }();
  auto info = [&] { return ok("roof_info", {{"id", roof}}); };
  const double before = info()["plan_area"].get<double>();
  // The upper storey's east wall 1000 further east: the roof ends at it where it stands now. One undo step.
  const auto steps = modeler.history().undoCount();
  json moved = ok("move", {{"ids", {upper[1]}}, {"vector", {1000, 0, 0}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  // (Here the roof's corners stand in the moved wall and went with it already, docs/169:
  // 'joined_walls.roofs'; where they do not, the cut is made again: 'roofs_cut_again', below.)
  EXPECT_TRUE(moved.contains("roofs_cut_again") || moved["joined_walls"]["roofs"] == 1) << moved.dump();
  EXPECT_NEAR(x0(info()), 9000, 1e-3);
  EXPECT_LT(info()["plan_area"].get<double>(), before - 1.0);
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(x0(info()), 8000, 1e-3);
  EXPECT_NEAR(info()["plan_area"].get<double>(), before, 1e-6);
  // Back the other way, 2000 west: more roof.
  moved = ok("move", {{"ids", {upper[1]}}, {"vector", {-2000, 0, 0}}});
  EXPECT_NEAR(x0(info()), 6000, 1e-3);
  // A pitch typed since holds when it is cut again.
  ok("change_roof", {{"id", roof}, {"pitch", 5}});
  ok("move", {{"ids", {upper[1]}}, {"vector", {500, 0, 0}}});
  EXPECT_NEAR(x0(info()), 6500, 1e-3);
  EXPECT_NEAR(info()["pitch"].get<double>(), 5, 1e-9);
  // The upper storey erased: the roof whole again, as it was drawn; and undone, cut again.
  const json erased = ok("delete", {{"ids", upper}});
  EXPECT_TRUE(erased.contains("roofs_cut_again")) << erased.dump();
  EXPECT_NEAR(x0(info()), 0, 1e-3);
  EXPECT_EQ(info()["wall_sides"].size(), 0u);
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(x0(info()), 6500, 1e-3);
  // The upper storey's wall is thicker than the roof's corner reaches: moved from inside the
  // storey (a wall drawn anew 1500 further east, the old one erased), the cut is made again.
  ok("delete", {{"ids", {upper[1]}}});
  const json redrawn = ok("create_wall", {{"points", {{8000, 0}, {8000, 8000}}}, {"thickness", 200}, {"height", 3000}, {"base", 3000}});
  ok("change_member", {{"id", upper[0]}, {"length", 8000 + 100}});
  ok("change_member", {{"id", upper[2]}, {"length", 8000 + 100}, {"fixed_end", "end"}});
  EXPECT_NEAR(x0(info()), 8000, 1e-3);
  (void)redrawn;
  // Its outline changed by hand: it is the roof as given from then on.
  ok("change_roof", {{"id", roof}, {"outline", {{7000, 0}, {12000, 0}, {12000, 8000}, {7000, 8000}}}, {"wall_sides", {3}}});
  moved = ok("move", {{"ids", redrawn["ids"]}, {"vector", {300, 0, 0}}});
  EXPECT_FALSE(moved.contains("roofs_cut_again"));
  EXPECT_NEAR(x0(info()), 7000, 1e-3);
  (void)whole;
}

TEST_F(ModelerC3, TheRoofsSheetMetalIsInTheLayerQuantities) {
  storeys();
  const std::string roof = ok("create_roof", roofArgs(true))["id"];
  EXPECT_FALSE(ok("layer_quantities")["sheet_metal"].is_array());
  const json flashed = ok("flash_roof", {{"id", roof}});
  const json q = ok("layer_quantities", {{"include_csv", true}});
  ASSERT_TRUE(q["sheet_metal"].is_array()) << q.dump();
  ASSERT_EQ(q["sheet_metal"].size(), 1u);
  EXPECT_EQ(q["sheet_metal"][0]["name"], "雨押さえ");
  EXPECT_EQ(q["sheet_metal"][0]["roofs"], 1);
  // As long as the flashing itself says (along the wall, up and down the hips' slopes).
  EXPECT_NEAR(q["sheet_metal"][0]["length_m"].get<double>(), ok("roof_info", {{"id", roof}})["flashing"]["length"].get<double>(), 1e-6);
  EXPECT_GT(q["sheet_metal"][0]["length_m"].get<double>(), 8.0);
  EXPECT_NE(q["csv"].get<std::string>().find("雨押さえ"), std::string::npos);
  EXPECT_NE(q["csv"].get<std::string>().find("屋根板金"), std::string::npos);
  // The upper storey's east wall erased (the roof whole again: no side against a wall, no
  // flashing) and drawn anew: the roof is cut again and has its flashing again.
  ok("delete", {{"ids", {upper[1]}}});
  EXPECT_FALSE(ok("roof_info", {{"id", roof}}).contains("flashing"));
  EXPECT_FALSE(ok("layer_quantities").contains("sheet_metal"));
  ok("create_wall", {{"points", {{8000, 0}, {8000, 8000}}}, {"thickness", 200}, {"height", 3000}, {"base", 3000}});
  const json again = ok("roof_info", {{"id", roof}});
  ASSERT_TRUE(again.contains("flashing")) << again.dump();
  EXPECT_NEAR(again["flashing"]["length"].get<double>(), flashed["length"].get<double>(), 1e-6);
  EXPECT_NEAR(again["flashing"]["rise"].get<double>(), 120, 1e-9);
}
