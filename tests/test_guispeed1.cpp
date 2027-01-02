// Lane guispeed1 (docs/lanes/guispeed1.md): what was made faster gives the answers it gave.
#include <gtest/gtest.h>

#include <random>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCone.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <BRepPrimAPI_MakeTorus.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionAssist.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Stair.h"
#include "sbr/snap/Inference.h"

using namespace sbr;
using json = nlohmann::json;

// The points hidden from the eye: each face with a box of its own, against every face of every shape asked.
TEST(GuiSpeed1, ThePointsSeenAreThoseSeenByAskingEveryFace) {
  std::vector<TopoDS_Shape> shapes;
  const TopoDS_Shape wall = BRepPrimAPI_MakeBox(gp_Pnt(0, 0, 0), 4000, 150, 2700).Shape();
  shapes.push_back(BRepAlgoAPI_Cut(wall, BRepPrimAPI_MakeBox(gp_Pnt(1000, -10, 900), 1600, 200, 1200).Shape()).Shape());
  shapes.push_back(BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(2000, 1500, 0), gp_Dir(0, 0.3, 1)), 300, 2500).Shape());
  shapes.push_back(BRepPrimAPI_MakeSphere(gp_Pnt(3500, 2500, 1200), 700).Shape());
  shapes.push_back(BRepPrimAPI_MakeTorus(gp_Ax2(gp_Pnt(500, 3000, 1000), gp_Dir(1, 1, 0.5)), 600, 150).Shape());
  shapes.push_back(BRepPrimAPI_MakeCone(gp_Ax2(gp_Pnt(-1500, 1000, 0), gp::DZ()), 900, 100, 1800).Shape());
  snap::InferenceEngine engine;
  engine.setShapes(shapes);
  std::mt19937 random(7);
  std::uniform_real_distribution<double> at(-3000, 6000), away(-1, 1);
  int hidden = 0, seen = 0;
  for (int i = 0; i < 6000; ++i) {
    const gp_Pnt p(at(random), at(random), at(random) / 2);
    gp_Vec from(away(random), away(random), away(random));
    if (from.Magnitude() < 1e-3) continue;
    if (i % 5 == 0) from = gp_Vec(i % 2, 1 - i % 2, 0);  // along the walls
    const gp_Pnt eye = p.Translated(from.Normalized() * 9000);
    const gp_Lin sight(eye, gp_Dir(gp_Vec(eye, p)));
    bool covered = false;
    for (const TopoDS_Shape& s : shapes) {
      IntCurvesFace_ShapeIntersector every;
      every.Load(s, 1e-6);
      every.PerformNearest(sight, 0.0, eye.Distance(p) - 0.5);
      covered = covered || (every.IsDone() && every.NbPnt() > 0);
    }
    ASSERT_EQ(engine.isVisible(p, snap::Ray{eye, sight.Direction()}), !covered) << i;
    ++(covered ? hidden : seen);
  }
  // A shape taken away, or put in the place of the one that hid the last point: asked as they are now.
  engine.setShape("board", BRepPrimAPI_MakeBox(gp_Pnt(20000, 0, 0), 1000, 1000, 10).Shape());
  const gp_Pnt under(20500, 500, -100);
  const snap::Ray down{gp_Pnt(20500, 500, 5000), gp_Dir(0, 0, -1)};
  EXPECT_FALSE(engine.isVisible(under, down));
  engine.setShape("board", BRepPrimAPI_MakeBox(gp_Pnt(20000, 0, 0), 100, 1000, 10).Shape());
  EXPECT_TRUE(engine.isVisible(under, down));
  engine.setShape("board", BRepPrimAPI_MakeBox(gp_Pnt(20000, 0, 0), 1000, 1000, 10).Shape());
  EXPECT_FALSE(engine.isVisible(under, down));
  engine.removeShape("board");
  EXPECT_TRUE(engine.isVisible(under, down));
  EXPECT_GT(hidden, 300);
  EXPECT_GT(seen, 300);
}

TEST(GuiSpeed1, TheTreadsAreThoseOfTheStairMade) {
  std::vector<geom::StairSpec> stairs;
  geom::StairSpec s;
  s.path = {{0, 0, 0}, {3600, 0, 0}};
  stairs.push_back(s);
  s.path = {{0, 0, 0}, {1800, 0, 0}, {1800, 2400, 0}};
  s.base = 500;
  s.nosing = 20;
  s.style = "boards";
  stairs.push_back(s);
  s.turns = {1};
  stairs.push_back(s);
  s.path = {{0, 0, 0}, {900, 0, 0}};
  s.shape = "spiral";
  s.turns.clear();
  stairs.push_back(s);
  int made = 0;
  for (const auto& spec : stairs) {
    const auto whole = geom::makeStair(spec);
    double riser = 0;
    const auto treads = geom::stairTreads(spec, riser);
    if (!whole) continue;
    ++made;
    ASSERT_TRUE(treads);
    EXPECT_EQ(riser, whole->riser);
    ASSERT_EQ(treads->size(), whole->treads.size());
    for (std::size_t i = 0; i < treads->size(); ++i) {
      ASSERT_EQ(treads.value()[i].outline.size(), whole->treads[i].outline.size());
      EXPECT_EQ(treads.value()[i].kind, whole->treads[i].kind);
      EXPECT_EQ(treads.value()[i].going, whole->treads[i].going);
      for (std::size_t k = 0; k < treads.value()[i].outline.size(); ++k)
        EXPECT_EQ(treads.value()[i].outline[k].Distance(whole->treads[i].outline[k]), 0.0);
    }
  }
  EXPECT_GE(made, 3);
}

// What the wall quantity reads of the model is kept: never of a model that was.
TEST(GuiSpeed1, WhatIsReadOfTheModelIsReadAgainAfterAChange) {
  doc::Modeler m;
  api::CommandApi api{m};
  const auto call = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << r.dump().substr(0, 300);
    return r.value("result", json::object());
  };
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const auto walls = call("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}})["ids"];
  const std::string tall = call("create_box", {{"origin", {9000, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 2000}})["id"];
  const auto now = [&] { return *construction::structureAssist(m.document()); };
  const auto afresh = [&] { return *construction::structureAssist(doc::Document(m.document())); };  // a copy starts with nothing kept
  const std::string first = now();
  EXPECT_EQ(first, afresh());
  EXPECT_EQ(first, now());
  ASSERT_TRUE(m.move({tall}, gp_Vec(2000, 0, 0)));
  const std::string moved = now();
  EXPECT_NE(moved, first);
  EXPECT_EQ(moved, afresh());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(now(), afresh());
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 2900}}));
  EXPECT_EQ(now(), afresh());
  ASSERT_TRUE(m.setAttribute({walls[0].get<std::string>()}, "kind", "note"));
  EXPECT_EQ(now(), afresh());
  EXPECT_EQ(*construction::structureAssist(m.document(), R"({"cell_mm":50})"), *construction::structureAssist(doc::Document(m.document()), R"({"cell_mm":50})"));
  EXPECT_NE(*construction::structureAssist(m.document(), R"({"cell_mm":50})"), now());
}
