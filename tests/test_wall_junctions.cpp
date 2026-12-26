// Three or more walls at one point, crosses, slight bends and T joints that are not square
// (roadmap C2-2, docs/lanes/corners.md): settled as corners and T joints are. Each scene checks
// the walls' solids: together they are exactly the walls' bands laid over each other (nothing
// missing), and no two of them share anything (nothing twice).
#include <cmath>
#include <gtest/gtest.h>
#include <BRepAlgoAPI_Common.hxx>
#include <TopExp_Explorer.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/WallJunctions.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
const double kPi = 3.14159265358979323846;
const double kRoot2 = std::sqrt(2.0);

struct Box {
  double x0, y0, z0, x1, y1, z1;
};

struct Junctions : testing::Test {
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
  // Walls 200 thick, 3000 high, mitred as the wall tool draws them.
  json walls(const json& points, double thickness = 200) {
    return ok("create_wall", {{"points", points}, {"thickness", thickness}, {"height", 3000}, {"mitre", true}})["ids"];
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
  double length(const std::string& id) {
    const json info = ok("member_info", {{"id", id}});
    return info["fields"][0]["value"].get<double>();
  }
  // The walls' solids are `plan` mm2 in plan (x 3000 high) and share nothing.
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
};
}  // namespace

// --- T joints that are not square ---------------------------------------------------------------

TEST_F(Junctions, APartitionAgainstAWallAtAnAngleIsCutAlongItsFace) {
  const json host = walls({{0, 0}, {6000, 0}});
  // From the wall's line (docs/179) up at 60 degrees, 2000 long on its line.
  const double c = std::cos(60 * kPi / 180), s = std::sin(60 * kPi / 180);
  const json partition = walls({{3000, 0}, {3000 + 2000 * c, 2000 * s}});
  const json ids = all({host, partition});
  // The partition from the wall's face: (2000 - 100 / sin 60) long on its line.
  expectTight(ids, 6000.0 * 200 + (2000 - 100 / s) * 200, "as drawn");
  EXPECT_NEAR(box(partition[0]).y0, 100, 1e-6);  // nothing of it inside the wall
  // The wall moved 300 down: the partition follows its face, cut along it still.
  ok("move", {{"ids", host}, {"vector", {0, -300, 0}}});
  expectTight(ids, 6000.0 * 200 + (2000 + (300 - 100) / s) * 200, "wall moved");
  // A square T has nothing added (as before): the partition is its own rectangle.
  const json square = walls({{1000, -300}, {1000, -2000}});
  EXPECT_EQ(modeler.document().find(square[0].get<std::string>())->attributes.count("corner_mitre_made"), 0u);
}

TEST_F(Junctions, APartitionStaysCutAlongAWallThatIsTurned) {
  const json room = walls({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}});
  const json partition = walls({{3000, 0}, {3000, 4000}}, 100);
  const json ids = all({room, partition});
  const double rise = 6000 * std::tan(10 * kPi / 180), slope = 1 / std::cos(10 * kPi / 180);
  ok("rotate", {{"ids", {room[0]}}, {"axis_origin", {0, 0, 0}}, {"angle", 10}});
  // The room's band, and the partition from the south wall's inner face (on its own line) to the north wall's.
  expectTight(ids, (6000 * slope + (4000 - rise) + 6000 + 4000) * 200 + (3900 - (rise / 2 + 100 * slope)) * 100, "south turned");
}

TEST_F(Junctions, ALayeredPartitionAtAnAngleKeepsItsCoreInTheWall) {
  // docs/177: both walls have a build-up: the partition's core runs on to the wall's core, the
  // wall gives its boards up there. At an angle the partition's boards are cut along the wall's
  // face as well; nothing is twice.
  const std::string host = ok("create_wall", {{"points", {{0, 0}, {6000, 0}}}, {"height", 3000}, {"type", "exterior_siding"}, {"mitre", true}})["ids"][0];
  const double hostAlone = volume(host);
  const double c = std::cos(60 * kPi / 180), s = std::sin(60 * kPi / 180);
  // Into the room (the wall's outside is on the left of its line).
  const std::string partition = ok("create_wall", {{"points", {{3000, 0}, {3000 + 2000 * c, -2000 * s}}}, {"height", 3000},
                                                   {"type", "interior_board"}, {"mitre", true}})["ids"][0];
  const json ids{host, partition};
  EXPECT_NEAR(overlap(ids), 0.0, 30.0);
  // Together: the wall as it was, and the partition's band from the wall's inner face on.
  const double inside = -box(host).y0;
  const json info = ok("member_info", {{"id", partition}});
  const double thickness = info["fields"][1]["value"].get<double>();
  EXPECT_NEAR(total(ids), hostAlone + (2000 - inside / s) * thickness * 3000, 30.0);
  EXPECT_LT(volume(host), hostAlone - 1000.0);  // its boards given up over the partition's core
}

// --- three walls at one point ---------------------------------------------------------------------

TEST_F(Junctions, AThirdWallIntoACornerFromInside) {
  const json corner = walls({{0, 0}, {4000, 0}, {4000, 4000}});
  const double before = total(corner);
  EXPECT_NEAR(before, 8000.0 * 200 * 3000, 30.0);
  // From the corner's point, diagonally into the room.
  const json third = walls({{4000, 0}, {2000, 2000}});
  ASSERT_EQ(third.size(), 1u);
  const json ids = all({corner, third});
  EXPECT_NEAR(total(corner), before, 30.0);  // the corner stays the corner it is
  // The third wall up to the corner's two inner faces (they meet on its line, 100 sqrt 2 from the point).
  expectTight(ids, 8000.0 * 200 + (2000 * kRoot2 - 100 * kRoot2) * 200 - 100.0 * 100, "third wall");
  EXPECT_NEAR(box(third[0]).x1, 3900, 1e-6);
  EXPECT_NEAR(box(third[0]).y0, 100, 1e-6);
  // The corner moved: one of its walls out by 455. The third wall follows the face it stands on.
  ok("move", {{"ids", {corner[0]}}, {"vector", {0, -455, 0}}});
  EXPECT_NEAR(overlap(ids), 0.0, 30.0);
  ASSERT_TRUE(modeler.undo());
  // One undo step took the third wall's cut along; drawing it was one step.
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(modeler.document().find(third[0].get<std::string>()), nullptr);
  EXPECT_NEAR(total(corner), before, 30.0);
}

TEST_F(Junctions, AThirdWallToACornerFromOutside) {
  const json corner = walls({{0, 0}, {4000, 0}, {4000, 4000}});
  const json third = walls({{4000, 0}, {6000, -2000}});
  const json ids = all({corner, third});
  // Around the corner's outer point (100 sqrt 2 from the point, on the third wall's line).
  expectTight(ids, 8000.0 * 200 + (2000 * kRoot2 - 100 * kRoot2) * 200 + 100.0 * 100, "from outside");
  // Instead, one that runs on in line with a wall of the corner: a T on the other wall's outer face.
  ok("delete", {{"ids", third}});
  const json on = walls({{4000, 0}, {7000, 0}});
  expectTight(all({corner, on}), 8000.0 * 200 + 2900.0 * 200, "in line");
  EXPECT_NEAR(box(on[0]).x0, 4100, 1e-6);
}

TEST_F(Junctions, ThreeWallsAtOneHundredAndTwentyDegrees) {
  const double c = std::cos(60 * kPi / 180), s = std::sin(60 * kPi / 180);
  const json two = walls({{-3000, 0}, {0, 0}, {3000 * c, 3000 * s}});
  const json third = walls({{0, 0}, {3000 * c, -3000 * s}});
  // Three bands of 3000 x 200 laid over each other at their ends: each has what is nearest its own line.
  expectTight(all({two, third}), 3 * (3000.0 * 200 - 100.0 * 100 / std::sqrt(3.0)), "three ways");
}

TEST_F(Junctions, AWallFromWhereTwoWallsInOneLineMeet) {
  const json first = walls({{0, 0}, {3000, 0}});
  const json second = walls({{3000, 0}, {6000, 0}});
  const double before = total(all({first, second}));
  EXPECT_NEAR(before, 6000.0 * 200 * 3000, 30.0);
  const json up = walls({{3000, 0}, {3000, 3000}});
  json ids = all({first, second, up});
  EXPECT_NEAR(total(all({first, second})), before, 30.0);  // the two stay as they are
  expectTight(ids, 6000.0 * 200 + 2900.0 * 200, "T of three");
  // A fourth from the other side: a cross of four walls.
  const json down = walls({{3000, 0}, {3000, -3000}});
  ids = all({ids, down});
  expectTight(ids, 6000.0 * 200 + 2 * 2900.0 * 200, "cross of four");
  // The first wall 500 longer: the second, end to end with it, goes along; the others stay on the faces.
  const auto steps = modeler.history().undoCount();
  ok("change_member", {{"id", first[0]}, {"length", length(first[0]) + 500}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_NEAR(box(second[0]).x0, 3500, 1e-6);
  EXPECT_NEAR(box(second[0]).x1, 6500, 1e-6);
  expectTight(ids, 6500.0 * 200 + 2 * 2900.0 * 200, "first longer");
}

// --- a cross ----------------------------------------------------------------------------------------

TEST_F(Junctions, AWallDrawnAcrossAWallIsTwoWalls) {
  const json through = walls({{0, 0}, {6000, 0}});
  const double before = total(through);
  const auto steps = modeler.history().undoCount();
  const json across = walls({{3000, -2000}, {3000, 2000}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  ASSERT_EQ(across.size(), 2u);  // one to each face
  EXPECT_NEAR(box(across[0]).y1, -100, 1e-6);
  EXPECT_NEAR(box(across[1]).y0, 100, 1e-6);
  EXPECT_NEAR(total(through), before, 30.0);
  expectTight(all({through, across}), 6000.0 * 200 + 2 * 1900.0 * 200, "cross");
  // At an angle too, and across two walls in one go.
  const json other = walls({{0, 3000}, {6000, 3000}});
  const json slanted = walls({{1000, -1000}, {2000, 4000}});
  ASSERT_EQ(slanted.size(), 3u);
  const double sine = 5000 / std::hypot(1000.0, 5000.0), whole = std::hypot(1000.0, 5000.0);
  expectTight(all({through, other, slanted}), 2 * 6000.0 * 200 + (whole - 2 * 200 / sine) * 200, "slanted across two");
  // The wall crossed moved: both halves follow its faces.
  ok("move", {{"ids", through}, {"vector", {0, 300, 0}}});
  EXPECT_NEAR(box(across[0]).y1, 200, 1e-6);
  EXPECT_NEAR(box(across[1]).y0, 400, 1e-6);
  // Too near the drawn wall's end for a wall to be left there: as before (not divided).
  const json stub = walls({{5000, 250}, {5000, 2000}});
  EXPECT_EQ(stub.size(), 1u);
}

// --- slight bends ---------------------------------------------------------------------------------

TEST_F(Junctions, ASlightBendIsMitredOnItsBisector) {
  // 5.7 degrees: under the 14.5 degrees below which corners were not joined.
  const json run = walls({{0, 0}, {4000, 0}, {8000, 400}});
  ASSERT_EQ(run.size(), 2u);
  const double second = std::hypot(4000.0, 400.0);
  expectTight(run, (4000 + second) * 200, "as drawn");
  // The second wall 200 sideways (square to itself, outwards): the bend goes along the first
  // wall by 200 / sin, the second wall is shorter by 200 / tan.
  const double sine = 400 / second, cosine = 4000 / second;
  const json moved = ok("move", {{"ids", {run[1]}}, {"vector", {200 * sine, -200 * cosine, 0}}});
  EXPECT_EQ(moved["joined_walls"]["followed"], 2) << moved.dump();
  EXPECT_NEAR(length(run[0]), 4000 + 200 / sine, 1e-6);
  EXPECT_NEAR(box(run[0]).x0, 0, 1e-6);
  expectTight(run, (4000 + 200 / sine + second - 200 * cosine / sine) * 200, "second moved");
  ASSERT_TRUE(modeler.undo());
  // Moved straight down instead: the part of the move along the second wall takes the first
  // wall with it (as at any corner, docs/102); the bend is closed still.
  ok("move", {{"ids", {run[1]}}, {"vector", {0, -200, 0}}});
  EXPECT_NEAR(length(run[0]), 6000, 1e-6);
  EXPECT_NEAR(box(run[0]).x0, -200 * sine * cosine, 1e-6);
  EXPECT_NEAR(overlap(run), 0.0, 30.0);
  EXPECT_NEAR(total(run), (length(run[0]) + length(run[1])) * 200 * 3000, 30.0);
  ASSERT_TRUE(modeler.undo());
  // In a closed outline: the room is closed and the band whole.
  ok("delete", {{"ids", run}});
  const json room = walls({{0, 0}, {4000, 0}, {8000, 400}, {8000, 4000}, {0, 4000}, {0, 0}});
  const json at = ok("room_at", {{"at", {4000, 2000}}});
  EXPECT_TRUE(at.value("closed", false));
  EXPECT_NEAR(at["area_centre"].get<double>(), 32.0 - 0.8, 1e-6);
  expectTight(room, (4000 + second + 3600 + 8000 + 4000) * 200, "closed outline");
  // A wall drawn on from a free end at a slight angle: the same.
  const json a = walls({{0, 10000}, {4000, 10000}});
  const json b = walls({{4000, 10000}, {8000, 10400}});
  expectTight(all({a, b}), (4000 + second) * 200, "drawn on");
}

// --- the plan shapes on their own ------------------------------------------------------------------

TEST(WallJunctions, WhereALineLeavesTheWallsItStartsIn) {
  using sbr::geom::WallPlanBand;
  // A corner as the wall tool makes it: the first wall runs on to the second's far face.
  const WallPlanBand first{gp_Pnt(0, 0, 0), gp::DX(), gp::DY(), 4100, 100, 100};
  const WallPlanBand second{gp_Pnt(4000, 100, 0), gp::DY(), gp_Dir(-1, 0, 0), 3900, 100, 100};
  const std::vector<WallPlanBand> corner{first, second};
  const gp_Pnt at(4000, 0, 0);
  EXPECT_NEAR(sbr::geom::wallsExit(corner, at, gp_Dir(-1, 1, 0)), 100 * kRoot2, 1e-9);  // into the room
  EXPECT_NEAR(sbr::geom::wallsExit(corner, at, gp_Dir(1, -1, 0)), 100 * kRoot2, 1e-9);  // out through the corner's point
  EXPECT_NEAR(sbr::geom::wallsExit(corner, at, gp::DX()), 100, 1e-9);
  EXPECT_NEAR(sbr::geom::wallsExit(corner, at, gp_Dir(0, -1, 0)), 100, 1e-9);
  EXPECT_NEAR(sbr::geom::wallsExit(corner, gp_Pnt(9000, 9000, 0), gp::DX()), 0, 1e-9);
  // A square T needs nothing; a slanted one a fill and a trim.
  const WallPlanBand host{gp_Pnt(0, 0, 0), gp::DX(), gp::DY(), 6000, 100, 100};
  const WallPlanBand square{gp_Pnt(3000, 100, 0), gp::DY(), gp_Dir(-1, 0, 0), 2000, 50, 50};
  EXPECT_FALSE(sbr::geom::wallButtEnd(square, 0, host, nullptr));
  const gp_Dir up(1, 1, 0);
  const WallPlanBand slanted{gp_Pnt(3100, 100, 0), up, gp_Dir(-1, 1, 0), 2000, 50, 50};
  const auto pieces = sbr::geom::wallButtEnd(slanted, 0, host, nullptr);
  ASSERT_TRUE(pieces);
  ASSERT_EQ(pieces->fills.size(), 1u);
  EXPECT_EQ(pieces->fills.front().size(), 4u);
  ASSERT_EQ(pieces->trims.size(), 1u);
  // Its core kept (a partition's core that runs on 12 into the wall): cut along the face on
  // both sides of the core, the core itself 12 further in.
  const auto kept = sbr::geom::wallButtEnd(slanted, 0, host, nullptr, std::make_pair(-20.0, 20.0), 12.0);
  ASSERT_TRUE(kept);
  EXPECT_EQ(kept->trims.size(), 3u);
  EXPECT_EQ(kept->fills.size(), 2u);  // the side that falls short of the face, and the core
}
