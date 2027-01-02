// A stair from a walking line in plan, a width and the height it climbs (docs/90 G-09,
// docs/103). Straight flights, right-angled turns as landings or winders (回り段: the corner
// square cut into triangular treads from its inner corner), U-turns as two turns.
#pragma once

#include <array>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "sbr/Types.h"

namespace sbr::geom {

struct StairSpec;
// Lane blankwalk4: the same stair gone up the other way: its walking line from the other end, left and right (handrails, side
// boards) exchanged so that each stays at its wall. A spiral as it is.
StairSpec reversedStair(StairSpec spec);
struct StairSpec {
  // The walking line in plan (z ignored): the middle of the width, from the foot of the first
  // riser to the edge of the upper floor. Its turns are right angles.
  std::vector<gp_Pnt> path;
  double base = 0.0;     // z of the floor it starts from
  double rise = 2800.0;  // floor to floor
  double width = 800.0;
  // Number of risers; 0 = as few as keep each riser within riserLimit (so it changes with the
  // rise).
  int risers = 0;
  double riserLimit = 200.0;
  // Per turn, in order: the treads its corner square is cut into. 1 = a landing (flat), 2 = two
  // triangles (45 degrees each), 3 = 30 degrees each (triangle, kite, triangle), up to 6.
  // Fewer entries than turns: the last one repeats (none: 3).
  std::vector<int> turns;
  std::string style = "block";  // block: one stepped solid | boards: tread boards only
  double thickness = 30.0;      // of a tread board; block: of the solid under each riser line
  // Handrails (docs/116): none | left | right | both, looking up the stair; their top above the
  // nosing of each tread (vertically), round, 60 in from the side.
  std::string handrail = "none";
  double handrailHeight = 850.0;
  // Side boards (ささら桁・側板, docs/128): none | left | right | both, looking up the stair;
  // just outside the width, `stringerThickness` thick (15 to 100). Their top runs 50 over the
  // line of the nosings; they reach down far enough to hold each tread (riser + tread + 100,
  // at least 240), and stop at the floor at the foot. Per tread they follow its side, so they
  // turn with winders and landings; at the inside of a turn they stop and start again higher.
  std::string stringer = "none";
  double stringerThickness = 36.0;
  // docs/135: "side" (側板, as above) or "cut" (ささら桁 切り欠き): just inside the width, under
  // the treads: its top cut in steps (each tread sits on it), its bottom the line of the nosings
  // less the same depth.
  std::string stringerStyle = "side";
  // Riser boards (蹴込み板, docs/135): boards style only; at the front of each tread, from the tread
  // (or floor) below up to its underside, `riserThickness` (5 to 60) back from the front edge.
  bool riserBoards = false;
  double riserThickness = 15.0;
  // Newel posts (親柱, docs/135): with side boards; square, `newelSize` (60 to 240), at the foot of
  // each board and where an inside board stops at a turn, from the floor to 100 over the board.
  bool newels = false;
  double newelSize = 105.0;
  // Lane stairrail1: which side boards ("side", not "cut") stand inside the width instead of outside it (none | left | right |
  // both): between walls as far apart as the width, a board outside it stands in them. The treads end at the board's inner
  // face, and the clear width is measured there. Not for a spiral.
  std::string stringerInside = "none";
  // Lane stairrail1: balusters (手すり子) under the handrail, on the sides without a wall (none | left | right | both; each has a
  // handrail): with them newel posts (`newelSize`) at the foot and the top of the rail and at its turns. On a side board
  // outside the width they stand on the board, in its middle; else on the treads, just inside the side. `balusterTreads`: the
  // treads they stand on, left then right, counted from 1; {0, 0}: all of them. A rail that goes on to a wall has no post there.
  std::string balusters = "none";
  std::array<std::array<int, 2>, 2> balusterTreads{};
  double balusterPitch = 0.0;  // at most this far apart along the stair (60 to 1000); 0: one to a tread
  double balusterSize = 0.0;   // square, 15 to 90; 0: as usually made (30), told by no figure
  // Nosing (段鼻の出, docs/137): 0 to 50, each tread (its board or its step) runs on this far past
  // its front edge. The goings are measured without it (as the treads in plan).
  double nosing = 0.0;
  // A spiral stair (らせん階段, docs/139): "spiral" instead of "line". `path` is then the centre
  // and the foot of the walking line (its radius: the distance between them); it turns `sweep`
  // degrees going up (positive counter-clockwise, 90 to 720). The width is shared about the
  // walking line; the inside (radius less half the width, at least 50) is a round post. The
  // treads are equal wedges; their going is measured 300 from the narrow end (as winders).
  std::string shape = "line";
  double sweep = 270.0;
  // Lane outerface2: so much of the width is cut away where a timber of the frame stands in it (its outer face set to the columns');
  // the clear width is less by it. Set by the program, never typed.
  double notched = 0.0;
};

// The walking line the stair is laid along (docs/139): `path` itself for a straight / turning
// stair; for a spiral its arc as a fine polyline (every 5 degrees).
std::vector<gp_Pnt> walkingLine(const StairSpec& spec);

struct StairTread {
  std::vector<gp_Pnt> outline;  // in plan, at the height of its top
  std::string kind;             // tread | winder | landing
  double going = 0.0;           // tread: along the walking line; winder: 300 from its narrow end (0: not measurable)
};

// One line of the comparison with the sizes for a house's stair (建築基準法施行令 第 23 条・
// 第 24 条; see docs/103 for the basis and its date). state: ok | ng | not_evaluated.
struct StairCheck {
  std::string item;  // riser | going | winder_going | width | landing | handrail
  double value = 0.0, limit = 0.0;
  std::string state;
};

// Lane stairrail1: a post of a handrail as the stair's shape has it: what the details, the checks and the sections ask.
struct StairPost {
  std::string kind;           // foot | top | turn (newels) | baluster
  bool left = true;           // the side, looking up
  gp_Pnt at;                  // the middle of its lower end
  gp_Vec along;               // up the stair there, level, unit
  double size = 0.0, top = 0.0;  // square; the z of its upper end (a baluster: in the rail)
  int tread = 0;              // the tread it stands on (1 = the first); a foot newel: 1, a top newel: the last
  std::string on;             // baluster: tread | board
};

struct StairShape {
  TopoDS_Shape solid;  // block: one solid; boards: a compound of boards; with handrails: a compound
  double handrailLength = 0.0;  // of all rails along their axes
  double stringerDepth = 0.0;   // of the side boards, measured vertically (0: none)
  double stringerVolume = 0.0;
  int riserBoards = 0, newels = 0;  // (newels: those of `posts` too)
  std::vector<StairPost> posts;     // lane stairrail1: balusters and their newels
  // The width between what stands in it (令第23条): the side boards inside it, and a handrail with its posts as far as they come
  // in more than 100 (第3項: 10 cm is taken as not there).
  double clearWidth = 0.0;
  double railInset[2] = {60.0, 60.0};  // the handrail's axis from the side, left and right (less than 0: outside the width)
  double postRadius = 0.0;  // a spiral's round post (0: none)
  int risers = 0;
  double riser = 0.0;
  std::vector<StairTread> treads;  // bottom to top; the upper floor is the last riser's tread
  double goingMin = 0.0, goingMax = 0.0;  // of straight treads (0: none)
  double winderGoing = 0.0;               // smallest of the winders (0: none, or not measurable)
  double walkLength = 0.0;                // of the walking line
  int flights = 0, landings = 0, winders = 0;
  std::vector<StairCheck> checks;
};

// Refused with the reason when a turn is not a right angle, a part of the line is shorter
// than the width allows, or the risers do not fit the line.
Result<StairShape> makeStair(const StairSpec& spec);
// Its treads (and the height of a riser) without making its body: the same as StairShape::treads. Lane guispeed1.
Result<std::vector<StairTread>> stairTreads(const StairSpec& spec, double& riser);

// Lane stairrail1: a stair's side, tread by tread from the foot: the middle of each straight part of the edge on that side.
struct StairSidePlace {
  int tread = 0;        // 1 = the first
  gp_Pnt at;            // on the edge, at the tread's top
  gp_Vec out;           // level, unit, out of the stair
  double length = 0.0;  // of the part
};
std::vector<StairSidePlace> stairSide(const StairSpec& spec, bool left);

// The marks a plan draws on a stair (docs/112), in plan at z 0: the walking line from the
// foot up to where the plan cuts it (or to the top when the cut is above it), an arrow head at
// that end pointing up the stair, and a break line across the width where the cut is.
struct StairPlanMarks {
  std::vector<gp_Pnt> walk;                         // the walking line drawn
  std::vector<std::pair<gp_Pnt, gp_Pnt>> arrow;     // the arrow head (two strokes)
  std::vector<gp_Pnt> breakLine;                    // across the width; empty when the cut is above the stair
  gp_Pnt label;                                     // where "上" is written: just before the foot
  bool cut = false;                                 // the plan cuts the stair
};
// Refused for a stair that cannot be built, or a cut below its foot (nothing of it is seen).
Result<StairPlanMarks> stairPlanMarks(const StairSpec& spec, double cutZ);

// What the stair needs open in a floor whose underside is at `underside` and top at `top`:
// the plan of every tread with less than `headroom` above it, as one solid through the floor.
// Refused when no tread needs it.
Result<TopoDS_Shape> stairOpening(const StairSpec& spec, double underside, double top, double headroom);

}  // namespace sbr::geom
