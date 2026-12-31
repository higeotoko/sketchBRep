// Lane calcspeed1 (docs/lanes/calcspeed1.md): the calculations after an edit made faster: the same answers, to the last bit.
#include <gtest/gtest.h>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRep_Builder.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS_Compound.hxx>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "../src/core/src/CheckMemo.h"
#include "../src/core/src/FlatSolid.h"
#include "ExampleHouse.h"
#include "sbr/ConstructionAssist.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;

namespace {
bool byOcct(const TopoDS_Shape& shape, const gp_Pnt& p, double tol) {
  for (TopExp_Explorer ex(shape, TopAbs_SOLID); ex.More(); ex.Next()) {
    BRepClass3d_SolidClassifier c(ex.Current(), p, tol);
    if (c.State() == TopAbs_IN || c.State() == TopAbs_ON) return true;
    BRepExtrema_DistShapeShape apart(BRepBuilderAPI_MakeVertex(p).Vertex(), ex.Current());
    if (apart.IsDone() && apart.Value() <= tol) return true;
  }
  return false;
}
TopoDS_Shape box(double x, double y, double z, double X, double Y, double Z) {
  return BRepPrimAPI_MakeBox(gp_Pnt(x, y, z), gp_Pnt(X, Y, Z)).Shape();
}
std::vector<TopoDS_Shape> flatShapes() {
  std::vector<TopoDS_Shape> out{box(0, 0, 0, 300, 120, 200)};
  // notched at a corner and with a hole through it
  const TopoDS_Shape notched = BRepAlgoAPI_Cut(out[0], box(-1, -1, 150, 90, 121, 201)).Shape();
  out.push_back(BRepAlgoAPI_Cut(notched, box(150, 40, -1, 210, 80, 201)).Shape());
  // an L-shaped board with slanted sides
  BRepBuilderAPI_MakePolygon line;
  for (const auto& p : {gp_Pnt(0, 0, 0), gp_Pnt(300, 20, 0), gp_Pnt(280, 90, 0), gp_Pnt(110, 80, 0), gp_Pnt(90, 200, 0), gp_Pnt(10, 180, 0)})
    line.Add(p);
  line.Close();
  out.push_back(BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(line.Wire()).Face(), gp_Vec(30, 10, 150)).Shape());
  // turned and moved; mirrored; two apart as one compound
  gp_Trsf turn, move, mirror;
  turn.SetRotation(gp_Ax1(gp_Pnt(10, 20, 30), gp_Dir(1, 2, 3)), 0.7);
  move.SetTranslation(gp_Vec(400, 30, 20));
  mirror.SetMirror(gp_Ax2(gp_Pnt(100, 0, 0), gp_Dir(1, 0.2, 0)));
  out.push_back(out[1].Moved(TopLoc_Location(turn)));
  out.push_back(BRepBuilderAPI_Transform(out[2], mirror, true).Shape());
  TopoDS_Compound two;
  BRep_Builder().MakeCompound(two);
  BRep_Builder().Add(two, out[1]);
  BRep_Builder().Add(two, out[2].Moved(TopLoc_Location(move)));
  out.push_back(two);
  return out;
}
bool same(const construction::WindBodies& a, const construction::WindBodies& b) {
  if (a.bodies.size() != b.bodies.size() || a.skipped != b.skipped || a.lo != b.lo || a.hi != b.hi) return false;
  for (std::size_t i = 0; i < a.bodies.size(); ++i) {
    const auto &p = a.bodies[i].triangles, &q = b.bodies[i].triangles;
    if (p.size() != q.size()) return false;
    for (std::size_t t = 0; t < p.size(); ++t)
      for (int k = 0; k < 3; ++k)
        for (int c = 1; c <= 3; ++c)
          if (p[t][k].Coord(c) != q[t][k].Coord(c)) return false;
  }
  return true;
}
}  // namespace

TEST(CalcSpeed1, FlatSolidsSayWhatOcctSays) {
  std::mt19937 dice(7);
  int sure = 0, asked = 0, in = 0;
  int number = 0;
  for (const TopoDS_Shape& shape : flatShapes()) {
    const auto flat = construction::FlatSolids::of(shape);
    ASSERT_TRUE(flat) << number;
    for (int k = 0; k < 300; ++k) {
      // whole steps of 10 mm too: points in the faces' planes, on edges
      std::uniform_int_distribution<int> step(-10, 75);
      const gp_Pnt p(step(dice) * 10.0, step(dice) * 5.0 - 50, step(dice) * 5.0 - 50);
      for (const double tol : {0.5, 1.0, 30.0}) {
        ++asked;
        const auto said = flat->within(p, tol);
        if (!said) continue;
        ++sure;
        const bool really = byOcct(shape, p, tol);
        in += really;
        EXPECT_EQ(*said, really) << "shape " << number << " at " << p.X() << "," << p.Y() << "," << p.Z() << " tol " << tol;
      }
    }
    ++number;
  }
  EXPECT_GT(sure, asked * 9 / 10);  // (none is given only at the very limit)
  EXPECT_GT(in, 200);
}
TEST(CalcSpeed1, FlatSolidsLeaveTheRestToOcct) {
  EXPECT_FALSE(construction::FlatSolids::of(TopoDS_Shape()));
  EXPECT_FALSE(construction::FlatSolids::of(BRepPrimAPI_MakeCylinder(50, 100).Shape()));
  EXPECT_FALSE(construction::FlatSolids::of(TopExp_Explorer(box(0, 0, 0, 1, 1, 1), TopAbs_FACE).Current()));
  EXPECT_FALSE(construction::FlatSolids::of(box(0, 0, 0, 10, 10, 10).Reversed()));  // inside out
  // At the very limit of the tolerance: not said.
  EXPECT_FALSE(construction::FlatSolids::of(box(0, 0, 0, 10, 10, 10))->within(gp_Pnt(11, 5, 5), 1.0));
}
TEST(CalcSpeed1, FlatSolidsClearOfEachOther) {
  std::mt19937 dice(11);
  const auto shapes = flatShapes();
  int clear = 0;
  for (std::size_t a = 0; a < shapes.size(); ++a)
    for (int k = 0; k < 40; ++k) {
      std::uniform_real_distribution<double> by(-400, 400);
      gp_Trsf move;
      move.SetTranslation(gp_Vec(by(dice), by(dice), by(dice)));
      const TopoDS_Shape other = shapes[k % shapes.size()].Moved(TopLoc_Location(move));
      if (!construction::FlatSolids::of(shapes[a])->clearOf(*construction::FlatSolids::of(other), 30)) continue;
      ++clear;
      EXPECT_GT(BRepExtrema_DistShapeShape(shapes[a], other).Value(), 30) << a << " " << k;
    }
  EXPECT_GT(clear, 40);
}
// What is kept (CheckMemo.h) and what is worked out in full, on a house as opened and after a wall is moved.
TEST(CalcSpeed1, TheSameAnswersAfterAMovedWall) {
  doc::Modeler m;
  test::exampleHouse(m, "h");
  std::string wall;
  for (const auto& o : m.document().objects())
    if (wall.empty() && o.attributes.count("kind") && o.attributes.at("kind") == "wall") wall = o.id;
  ASSERT_FALSE(wall.empty());
  const auto ask = [](const doc::Modeler& from, bool memo) {
    construction::checkmemo::setEnabled(memo);
    auto fresh = std::make_unique<doc::Modeler>();  // a copy has no kept results of its own
    fresh->copyFrom(from);
    const auto& d = fresh->document();
    struct { construction::WindBodies wind; std::string supports, taken; } out;
    out.wind = construction::windBodies(d);
    out.supports = construction::foundationSupports(d).value();
    out.taken = construction::takeOff(d, "{}").value();
    construction::checkmemo::setEnabled(true);
    return out;
  };
  for (int round = 0; round < 2; ++round) {
    const auto full = ask(m, false), first = ask(m, true), again = ask(m, true);
    EXPECT_FALSE(full.wind.bodies.empty());
    EXPECT_TRUE(same(full.wind, first.wind)) << round;
    EXPECT_TRUE(same(full.wind, again.wind)) << round;
    EXPECT_EQ(full.supports, first.supports) << round;
    EXPECT_EQ(full.supports, again.supports) << round;
    EXPECT_EQ(full.taken, first.taken) << round;
    EXPECT_EQ(full.taken, again.taken) << round;
    if (round == 0) ASSERT_TRUE(m.move({wall}, gp_Vec(0, 30, 0)));
  }
}
