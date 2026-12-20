#pragma once
// Lane layout1 (docs/lanes/layout1.md): a storey's walls worked out from its rooms' outlines (間取りから壁).
//
// The rooms are right-angled outlines in plan (a rectangle, an L, ...), side by side, not overlapping. Laid over one
// another they cut the plan into cells, each a room's or nobody's. Between two cells:
// - a room's and nobody's: an outer wall (外壁), drawn with the room on its right so its outside is on the left (the
//   wall tool's rule), the sides of one outline joined into one closed run;
// - two rooms': one inner wall (内壁) on that line, however many rooms are along it (never two walls on one line);
// - the same room's: nothing.
// Pure plan geometry (mm); no model is read or changed here.
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace sbr::layout {

using P2 = std::array<double, 2>;

struct Region {
  std::string name;
  std::vector<P2> outline;  // right-angled, either way round, last point not repeated
};

struct PlannedWall {
  std::vector<P2> points;  // a closed run repeats its first point at the end
  bool exterior = false;
  double length = 0.0;
};

// A stretch of one room's boundary along one line with one neighbour (-1: nobody, outside).
struct Run {
  P2 a, b;  // a -> b, along +x or +y
  int other = -1;
  std::string side;  // the room's side it is on: south / north / west / east
  double length() const;
};

class StoreyLayout {
 public:
  explicit StoreyLayout(std::vector<Region> regions);
  // Empty when the outlines can be laid; else why not (in Japanese, naming the rooms).
  const std::string& error() const { return error_; }
  const std::vector<Region>& regions() const { return regions_; }

  // The walls: outer runs first (each outline once round, from its lowest-left corner, clockwise), then the inner
  // runs, longest first. `skip(a, b)` true leaves out that stretch (a wall already standing there). `splits`: points
  // where a run is two walls end to end (a point on a straight run; e.g. where the part going up to a lower roof starts).
  std::vector<PlannedWall> walls(const std::function<bool(const P2&, const P2&)>& skip = {}, const std::vector<P2>& splits = {}) const;
  // The pieces of walls between cells (unit stretches), with their two owners, for comparing with walls there.
  struct Unit {
    P2 a, b;
    int left = -1, right = -1;  // west / south cell's room and east / north cell's room (-1 nobody)
  };
  const std::vector<Unit>& units() const { return units_; }

  // Room `r`'s boundary runs: on `side` ("" any) with `other` (-2 any, -1 outside, else that room).
  std::vector<Run> runs(int r, const std::string& side, int other) const;
  // A point well inside room `r` (its outline's centroid when in it, else the middle of its largest cell).
  P2 inside(int r) const;
  // Plan area of room `r`, mm2.
  double area(int r) const;

 private:
  int owner(std::size_t i, std::size_t j) const;  // cell (xs[i]..xs[i+1], ys[j]..ys[j+1])
  std::vector<Region> regions_;
  std::vector<double> xs_, ys_;
  std::vector<int> cells_;
  std::vector<Unit> units_;
  std::string error_;
};

}  // namespace sbr::layout
