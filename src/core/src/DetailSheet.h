// Lane partdetail2 (docs/lanes/partdetail2.md): what the 部分詳細図 of the stair, the 上がり框 and the decks are drawn with: the
// model cut there (draw::makeView, without the thing drawn part by part), and over it the parts at their real thickness: a
// timber's end with its cross, a board along its grain, concrete, mortar, a waterproofing's layer. Names stand in one column at
// each side, their leaders not crossing (as lane jointdraw1's figures). The materials' marks are MaterialMark.h's (lane marks1), and
// the legend is told of each one drawn.
#pragma once

#include <array>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <gp_Ax3.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "MaterialMark.h"
#include "SectionInk.h"
#include "sbr/OpeningSymbols.h"
#include "sbr/doc/DetailInputs.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/SashSection.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc::detail {
using Points = std::vector<gp_Pnt2d>;
using Window = std::array<double, 4>;  // u0, v0, u1, v1
inline constexpr double kHeavy = 0.5, kSeen = 0.3, kMetal = 0.25, kThin = 0.13, kGrain = 0.09;

struct DetailContext {
  const Document& document;
  const nlohmann::json& parts;  // the frame's members (construction::takeOff)
};

std::string figure(double v);                       // 1,234 / 12.5
std::string given(const std::string& s);            // 未入力 when empty
std::string given(const std::optional<double>& v);
std::string attribute(const Object& o, const char* key);
struct Span {
  double lo = 0, hi = 0;
};
// What a plane cuts of a shape, as closed loops in the plane's coordinates.
std::vector<Points> cutLoops(const TopoDS_Shape& shape, const gp_Ax3& frame);
// Its parts along u = at (`upright`) or v = at, lowest first.
std::vector<Span> alongCut(const std::vector<Points>& loops, bool upright, double at);
Points inWindow(const Points& loop, const Window& w);  // the loop's part in the window
std::array<double, 6> worldBox(const Document& document, const Object& o);  // x0, y0, z0, x1, y1, z1; x0 > x1: none

struct Sheet {
  double k = 10;  // a millimetre on the paper, in the drawing's
  draw::View view;
  struct Name {
    gp_Pnt2d at;
    std::vector<std::string> lines;
  };
  std::vector<Name> pending;

  void line(double u0, double v0, double u1, double v1, double width, int dash = 0, draw::Pen pen = draw::Pen::Visible);
  void path(Points points, bool closed, double width, int dash = 0, draw::Pen pen = draw::Pen::Visible);
  // The path's parts in the window (a member that goes on past the piece is open there).
  void pathIn(const Points& loop, const Window& w, double width, int dash = 0);
  void words(double u, double v, const std::string& s, double height = 2.5, int align = 0);
  void dot(const gp_Pnt2d& p);
  void circle(double u, double v, double r, double width);
  void black(Points loop);  // thin metal cut
  void dim(double u0, double v0, double u1, double v1, double du, double dv, const std::string& text = {});
  void breaks(double u0, double v0, double u1, double v1);
  void clear(const Points& loop, std::size_t from = 0);  // what is behind it taken out
  void clear(double u0, double v0, double u1, double v1, std::size_t from = 0);
  void timberEnd(double u0, double v0, double u1, double v1, bool example = false);  // cut across; `example`: dash-dotted, not decided
  void finishEnd(double u0, double v0, double u1, double v1);                       // 化粧材 cut across: a tread, a 框, a deck's board
  void mark(const Points& loop, draw::MarkOf material);                             // the material's mark alone, in the loop
  void board(double u0, double v0, double u1, double v1, double width = kHeavy);     // cut along: its outline and grain
  void plywood(double u0, double v0, double u1, double v1);                         // its plies
  void slab(const Points& loop, double width = kHeavy);                             // an outline alone, what is behind it out
  void concrete(const Points& loop, draw::MarkOf material = draw::MarkOf::Concrete);
  void mortar(const Points& loop);
  // A woodscrew from (u, v) along (du, dv), `length` long, its head at the start.
  void screw(double u, double v, double du, double dv, double length, double d = 4.5);
  void name(double u, double v, std::vector<std::string> lines);
  // The pending names in one column; `right`: written from it to the right. No line longer than `wide` mm on the paper.
  void column(double at, bool right, double top, double wide = 46.0);
  void title(double u, double v, const std::string& s);
  void height(double u, double v, const std::string& s);  // ▽ and its words, to the right of u
  void move(double du, double dv);
  void enlarge(double by);
  void omit(double a, double b);  // u in a..b left out: what is right of it moved left, broken off at both sides
  void append(Sheet&& other);
  std::array<double, 4> extent() const;
};

// The building's parts (BuildingParts.h) drawn upright (u across, z up) and laid on the sheet, or turned (`level`: a plan).
void laid(Sheet& s, bool level, const std::function<void(draw::SectionInk&)>& draw);

// What is not given is drawn as it is usually built (docs/406 その39・その42): named by its usual name, no 「未入力」 beside each, and
// the sheet says once which parts those are and where to change them. A size nobody gave is left out.
struct Usual {
  std::vector<std::string> parts;
  std::string operator()(const std::string& given, const std::string& usual, const std::string& part);
  std::string size(const std::string& before, const std::optional<double>& given, const std::string& part);  // `before` and the figure, or empty
  std::string note(const std::string& where) const;  // empty: everything is given
  void row(draw::Table& t) const;
};

// The model cut there: `in` along the paper's u, at `at`, seen as the 矩計図 are; objects of `leaveOut` (kinds) not drawn.
struct Piece {
  draw::ViewSpec spec;
  Sheet sheet;
  std::vector<Sheet::Name> floorInsulation;  // lane workset4: its words, in the part of it in the window (named by nameMembers)
};
std::optional<Piece> cutModel(const DetailContext& c, const gp_Pnt& at, const gp_Vec& in, double scale, const Window& window, double depth,
                              const std::set<std::string>& leaveOut);
// The names of what is cut in the window: the frame's members once each, a floor's, a wall's build-up. `skip`: roles not named.
void nameMembers(const DetailContext& c, Piece& p, const gp_Pnt2d& centre, const std::set<std::string>& skip = {});
void nameLayers(const DetailContext& c, Piece& p, const Object& o, const std::string& part, bool upright, double at, double nearTo);
bool nameFloor(const DetailContext& c, Piece& p, double level, const std::vector<double>& us);  // the floor whose top is about there
// The floor's finish between its boards' top and the level `v`, from `u0` to `u1` (`rebate`: how far it goes into what is at u0).
// Without that room (a floor of one slab, no build-up given): the slab as a finish on boards. Its thickness as
// drawn; 0: neither.
double floorFinish(const DetailContext& c, Piece& p, double v, double u0, double u1, double rebate, Usual& usual);
// A wall's layers where they are, from the outside: u across it, + into the room.
struct Band {
  enum class Kind { Cladding, Air, Sheet, Board, Stud, Lining } kind;
  std::string name;
  double u0, u1;
};
struct WallHere {
  std::vector<Band> bands;
  double f0 = 0, f1 = 0;  // its faces
  double back = 0;        // where the nailing fin's back is: the outside of the board on the posts, or of the posts
  double stud0 = 0, stud1 = 0;
  bool usual = false;     // the layers are not given: the usual ones
};
WallHere wallHere(const DetailContext& c, const Object& wall, double f0, double f1);
// The sash of the opening standing in the wall, its lower end at the height of the opening's foot `v` (the rest as far as `window`).
struct SashStands {
  double nose = 0, inner = 0, sole = 0;  // the frame's outer and inner face; its underside
  gp_Pnt2d leaf;                          // where its name points
};
std::optional<SashStands> standingSash(const DetailContext& c, const OpeningRow& row, const Object& wall, const WallHere& here, Sheet& s, double v, const Window& window);
// The wall's face nearest `from` going `way` (+1 / -1 along u) at height v: {its near face, its far face}.
struct WallFace {
  const Object* wall = nullptr;
  double near = 0, far = 0;
};
std::optional<WallFace> wallBeside(const DetailContext& c, const gp_Ax3& frame, double v, double from, int way, double within);
void finish(PartialDetail& d, Sheet&& s);
void joinKeyPlans(draw::View& to, std::vector<draw::Item> more);  // a second cut's marks on the first's key plan

// The sheets, each empty when the house has no such thing.
// Lane sashshape3: a garage's shutter. `line`: the middle of the opening on the wall's line, `in` the way in; `floor`, `level`: the floor
// it is on and its name.
std::optional<PartialDetail> shutterDetail(const DetailContext& c, const OpeningRow& row, const Object& wall, const gp_Pnt& line, const gp_Vec& in, const std::string& fitting, std::optional<double> floor,
                                           const std::string& level);
void refineStair(const DetailContext& c, PartialDetail& drawn, std::vector<PartialDetail>& more);
// The step's own parts in a section across it (u from its middle, v from the floor; `half`, `tall`: its size): the bed and the finish on
// the earth floor `drop` under the floor, the board under the step with what it is fixed to, the step with the floor laid into it.
struct StepDrawn {
  double face = 0, joint = 0, over = 0, finished = 0;  // the board's outer face, a joint of the finish, the finish's top; the floor's finish
  std::optional<gp_Pnt2d> batten;
  bool panel = false;
};
StepDrawn drawStep(const DetailContext& c, Piece& p, const DetailValues& v, double half, double tall, double drop, Usual& usual);
// The outer door's foot in a section across it: its sash, and the mortar under it between the porch and the earth floor.
std::optional<SashStands> drawDoorFoot(const DetailContext& c, Piece& p, const OpeningRow& row, const Object& wall, double v, const DetailValues& values,
                                       const std::string& finish, const std::string& porchFinish);
// Lane workset4: a finish on its bed between u0 and u1, its top at `top`; the joint at the sash's end filled.
void layTiles(Sheet& s, double tile, double bed, double u0, double u1, double top, bool sealAtEnd, const std::string& words);
// The 上がり框・土間 at 1:5: under the door's foot on the 玄関まわり's sheet when there is one.
std::vector<PartialDetail> stepDetails(const DetailContext& c, PartialDetail* entrance);
// A balcony outside an opening, as both its own sheet and the window's have it: its top (the boards' in the model), its fall away
// from the wall (or to it), how high the waterproofing can go up under the opening. All in mm.
struct DeckBeside {
  const Object* object = nullptr;
  double top = 0, thickness = 0, run = 0, fall = 0, boards = 24, rise = 0, up = 0;  // `rise`: to the opening's foot
  bool outward = true;
  std::string waterproof;
  double surface(double out) const { return -fall * (outward ? out / run : 1 - out / run); }  // `out` of the wall, from the top
};
inline constexpr double kWaterproofDrawn = 4.0, kUnderOpening = 120.0;
std::optional<DeckBeside> deckBeside(const DetailContext& c, const OpeningRow& row);
std::vector<PartialDetail> deckDetails(const DetailContext& c, PartialDetail* balcony);
// Lane sashshape1 (WindowDetail.cpp): a window of an outer wall: where it is, and what the sheet says of it.
struct WindowPlace {
  const Object* wall = nullptr;
  const OpeningRow* row = nullptr;
  gp_Pnt a;            // the wall's line from here
  gp_Vec along, in;    // along it, and into the room
  double s = 0;        // the window's middle along it
  std::string room, heights;
  std::optional<double> floor;  // the storey's FL
  std::string floorFinish;      // the room's
  std::vector<const OpeningRow*> same;  // every opening of an outer wall that opens the same way
};
std::optional<SashWay> sashWayHere(const Document& document, const Object& wall, const OpeningRow& row, const std::string& room);  // none: no sash
std::optional<SashAsk> sashAskHere(const Document& document, const Object& wall, const OpeningRow& row, const std::string& room);  // lane sashshape2: with its leaves
std::string sashWayName(const SashAsk& ask, const std::string& room = {});  // `room`: a solid door that is not the entrance's is not named so
std::optional<PartialDetail> windowDetail(const DetailContext& c, const WindowPlace& p);
// Lane sashshape1 (InnerDoorDetail.cpp): the parts round an inner door, drawn in the section at its head or its foot (v from the
// opening's edge) and in the plan at a jamb (u from the opening's edge, the wall to the left or the right).
struct InnerDoor {
  std::vector<draw::FittingSolid> solids;  // the fitting in the model: frame, leaf
  WallHere here;
  bool swings = true, noCasing = false, undercutGiven = false, floorsDiffer = false;
  double side = 0;   // the hinges' side in the plan, or the way a leaf slides: +1 right, -1 left; 0: both, or not told
  double depth = 0;  // the frame's, when given
  std::string material, casing;
};
enum class DoorPart { Head, Foot, JambLeft, JambRight };  // JambRight: the wall on the right
void drawInnerDoor(const DetailContext& c, Piece& p, const InnerDoor& d, DoorPart part, Usual& usual);
void setRow(draw::Table& t, const std::string& part, const std::string& words);  // changed, or added
}  // namespace sbr::doc::detail
