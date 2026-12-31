// Lane partdetail2 (docs/lanes/partdetail2.md): what the 部分詳細図 of the stair, the 上がり框 and the decks are drawn with: the
// model cut there (draw::makeView, without the thing drawn part by part), and over it the parts at their real thickness: a
// timber's end with its cross, a board along its grain, concrete, mortar, a waterproofing's layer. Names stand in one column at
// each side, their leaders not crossing (as lane jointdraw1's figures). The materials' marks are MaterialMark.h's (lane marks1), and
// the legend is told of each one drawn.
#pragma once

#include <array>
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
  void concrete(const Points& loop);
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

// The model cut there: `in` along the paper's u, at `at`, seen as the 矩計図 are; objects of `leaveOut` (kinds) not drawn.
struct Piece {
  draw::ViewSpec spec;
  Sheet sheet;
};
std::optional<Piece> cutModel(const DetailContext& c, const gp_Pnt& at, const gp_Vec& in, double scale, const Window& window, double depth,
                              const std::set<std::string>& leaveOut);
// The names of what is cut in the window: the frame's members once each, a floor's, a wall's build-up. `skip`: roles not named.
void nameMembers(const DetailContext& c, Piece& p, const gp_Pnt2d& centre, const std::set<std::string>& skip = {});
void nameLayers(const DetailContext& c, Piece& p, const Object& o, const std::string& part, bool upright, double at, double nearTo);
bool nameFloor(const DetailContext& c, Piece& p, double level, const std::vector<double>& us);  // the floor whose top is about there
// The wall's face nearest `from` going `way` (+1 / -1 along u) at height v: {its near face, its far face}.
struct WallFace {
  const Object* wall = nullptr;
  double near = 0, far = 0;
};
std::optional<WallFace> wallBeside(const DetailContext& c, const gp_Ax3& frame, double v, double from, int way, double within);
void finish(PartialDetail& d, Sheet&& s);

// The sheets, each empty when the house has no such thing.
void refineStair(const DetailContext& c, PartialDetail& drawn, std::vector<PartialDetail>& more);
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
const char* sashWayName(SashWay way, bool toFloor);
std::optional<PartialDetail> windowDetail(const DetailContext& c, const WindowPlace& p);
void setRow(draw::Table& t, const std::string& part, const std::string& words);  // changed, or added
}  // namespace sbr::doc::detail
