#pragma once
// Lane plainelev1 (DrawingFronts.cpp, docs/lanes/plainelev1.md): what an elevation or a section draws flat on a face seen from
// the front (the windows and doors, the roofing's lines), only where nothing stands before it; and the lines under the ground.
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <Bnd_Box.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Ax3.hxx>

#include "sbr/OpeningSymbols.h"
#include "sbr/draw/Drawing.h"

class IntCurvesFace_ShapeIntersector;
namespace sbr::draw::detail {
// The bodies of a view (world), to tell what of a line on a face is seen past them.
class InFront {
 public:
  explicit InFront(const gp_Ax3& frame);
  ~InFront();
  void add(const TopoDS_Shape& shape);
  // The stretches of a-b (0..1 along it; view coordinates, z towards the viewer) with no body more than `off` before them.
  std::vector<std::pair<double, double>> seen(const gp_Pnt& a, const gp_Pnt& b, double off);

 private:
  struct Body;
  std::vector<Body> bodies_;
  gp_Trsf toLocal_, toWorld_;
};
// The openings of the walls `hosts` that face the viewer of `spec` and have fittings in `solids`: drawn by openingFront. Their
// solids are told in `instead` (an index of `solids` to leave out), each with one plain board in its place, which hides what
// is behind it as the fitting did. `pastDepth`: those past what a section sees (host, opening).
struct FacingOpening {
  std::vector<Item> items;  // in the view
  double depth = 0;         // of the plane they are on (towards the viewer)
  TopoDS_Shape board;       // world
};
std::vector<FacingOpening> facingOpenings(const doc::Document& document, const ViewSpec& spec, const std::set<std::string>& hosts,
                                          const std::vector<FittingSolid>& solids, std::set<std::size_t>& instead,
                                          const std::set<std::pair<std::string, std::string>>& pastDepth);
// A stair kept as one stepped solid, made of boards (world); null: of boards already, a spiral, or it cannot be.
TopoDS_Shape stairOfBoards(const doc::Document& document, const doc::Object& stair);
inline constexpr double kGroundWidth = 0.7;  // the ground line on an elevation and a section, mm on paper
// The items of `opening`, cut where a body of `bodies` is before them.
void addSeenOf(const FacingOpening& opening, InFront& bodies, std::vector<Item>& out);
// An elevation's roofs: thin lines as their roofing is laid (立平: down the slope; スレート・横葺: level; 瓦: both). None for a
// roof whose roofing is not given, nor known by its words.
void addRoofingLines(const doc::Document& document, const ViewSpec& spec, const std::set<std::string>& drawn, InFront& bodies, std::vector<Item>& out);
// Of `items` from `from` up to `to`, the lines under `ground` (view u, v; left to right) taken away or cut off at it.
void cutAtGround(std::vector<Item>& items, std::size_t from, std::size_t to, const std::vector<gp_Pnt2d>& ground);
}  // namespace sbr::draw::detail
