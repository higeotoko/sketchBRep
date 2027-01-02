// Lane interior1 (docs/lanes/interior1.md): the construction set's 展開図 (purpose = construction): several rooms on a sheet at
// 1:50, every wall of every room seen from inside it, with what is made there: the walls', the floor's and the ceiling's
// symbols (BuildUps.h), the 巾木 and the 廻り縁, the openings' marks of the 建具表, the outlets and switches with their places
// and heights (Lighting.h), the fixtures and the furniture the model has. The application's 展開図 (SectionDetails.h) are not
// changed. Everything is the model's: what is not given is 「未入力」, what the model does not have is not drawn.
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

struct InteriorDetailSheet {
  std::string name;             // 「1FL 展開図」, 「1FL 展開図 2」
  std::string level;
  std::vector<ObjectId> rooms;  // whose walls are on it (a large room may go on to the next sheet)
  draw::View view;              // made for `scale`
  double scale = 50.0;
  std::string paper;            // "" the set's; else the larger one a wide wall needs
};
// The rooms: those the person named (DetailDrawings::elevationRooms), in that order; none named: every closed room from the
// lowest storey but the unit baths' (the maker's drawings are theirs; said in the notes).
std::vector<InteriorDetailSheet> interiorDetailSheets(const Document& document, const std::string& paper = "A3");

// The rooms these sheets are of (lane refcompare4: the ones the 平面詳細図 marks); nothing is drawn for it.
std::vector<ObjectId> interiorDetailRooms(const Document& document);

// The height written in a 巾木's or a 廻り縁's words (「木製 H60」「h=60」「高さ 60」「60mm」): mm; none when it is not said.
std::optional<double> trimHeight(const std::string& words);

// The ways one room is looked at. One look through the marker meets every wall of a rectangular room; a room of another shape
// (L 形) has walls that look misses: those get a look of their own (a2 …), so that no wall wider than 300 mm is left out.
struct InteriorLook {
  int side = 0;                 // 0 a (the plan's top), 1 b (right), 2 c (bottom), 3 d (left)
  int number = 1;               // 1: a; 2: a2 …
  double depth = 0;             // where the room is cut, from the marker along the look
  double u0 = 0, u1 = 0;        // the part of the room seen, across the look from the marker
  double far = 0;               // the farthest wall face met
  // Lane workset4: an a2 … has only the walls no look before it has; u0, u1 are then inside these, the room's width where it is cut.
  double whole0 = 0, whole1 = 0;
  bool open0() const { return u0 > whole0 + 1.0; }  // broken off there
  bool open1() const { return u1 < whole1 - 1.0; }
};
std::vector<InteriorLook> interiorLooks(const std::vector<gp_Pnt>& outline, const gp_Pnt& marker);
}  // namespace sbr::doc
