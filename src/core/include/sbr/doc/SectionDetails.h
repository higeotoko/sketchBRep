#pragma once

#include <optional>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;

// docs/lanes/kanabakari.md (A6-6): the 矩計図 and 展開図 of the drawing set.
//
// How they are drawn follows 国土交通省大臣官房官庁営繕部「建築工事設計図書作成基準（令和2年改定）」4.2 (the order
// 断面図 → 矩計図 → … → 展開図; 尺度 1/30 又は 1/50) and its 資料 (11) 矩計図 (基準地盤面, 各階基準床面, 建物の高さ, 最高の高さ,
// 腰高, 建具内法高, 天井高, 軒高, 階高, 仕上材, 構造体, 室名, 屋根勾配) and (13) 展開図 (壁面の形状: 開口部・建具, 天井高, 各部の
// 寸法, 仕上げ, 室名, 展開方向 a, b, c, d), with 福井県「確認申請図書の作成例（2階建て木造戸建て住宅）」(最高高さ・軒高・階高・
// 天井高さ on the sections) and 小田原市「提出書類見本」(a 矩計図 with CH=, 腰高・内法 and the build-ups as notes).

// Which of them the person asked for (kept with the project in DocumentSettings::drawingStyle under
// "detail_drawings"; Modeler::setDetailDrawings, one undo step).
struct DetailDrawings {
  // 矩計図: off: none in the set. Walls: one 矩計図 through each (outer) wall named; empty: one, through the wall the
  // program picks (kanabakariCuts).
  bool kanabakari = true;
  std::vector<ObjectId> kanabakariWalls;
  // 展開図: one sheet (its four walls a, b, c, d) for each room named (the rooms' markers); empty: none.
  std::vector<ObjectId> elevationRooms;
  bool operator==(const DetailDrawings& o) const {
    return kanabakari == o.kanabakari && kanabakariWalls == o.kanabakariWalls && elevationRooms == o.elevationRooms;
  }
};
DetailDrawings detailDrawingsOf(const Document& document);
// As kept under "detail_drawings" ("{}" when all is as the program does by itself).
std::string detailDrawingsJson(const DetailDrawings& drawings);
// Why they cannot be kept (a wall that is not a wall of the model), or "".
std::string detailDrawingsProblem(const Document& document, const DetailDrawings& drawings);

// Where a 矩計図 is cut: across a wall, at a point of its line, seen with the outside on the left.
struct KanabakariCut {
  ObjectId wall;
  std::string wallName;
  gp_Pnt point;        // on the wall's drawn line (world, z = 0)
  gp_Dir outward{0, -1, 0};  // the wall's outside (plan)
  bool chosen = false;  // named by the person; false: picked by the program
  bool throughWindow = false;  // the cut runs through a window of the wall (its 腰高・内法高 are dimensioned)
  double base = 0.0;    // the wall's foot (world z)
  double length = 0.0;  // the wall's length along its line
};
// The cuts of the 矩計図 of the set: through the walls the person named (those still walls of the model), else one
// through the outer wall the program picks: the lowest of the most storeys of walls one above another, under a roof's
// eaves rather than at a gable, with a window, on the south; none without a wall. Each is cut through a window of the
// wall when it has one (else its middle), clear of the walls that meet it.
std::vector<KanabakariCut> kanabakariCuts(const Document& document);
// The walls a 矩計図 can be asked through, each with where it would be cut: the outer walls made by the wall tool
// (straight), the one the program picks by itself first.
std::vector<KanabakariCut> kanabakariCandidates(const Document& document);
// Lane drawreview7b: the walls not among them because outside or a room is not told yet (OpenAir.h kUndecidedSide): id, name.
std::vector<std::pair<ObjectId, std::string>> kanabakariUndecided(const Document& document);

struct KanabakariDrawing {
  std::string name;    // 矩計図 (矩計図 1, 矩計図 2 … when there are several)
  KanabakariCut cut;
  draw::View view;     // made for `scale`
  draw::Table table;   // 各部の構成・仕上げ
  // Lane ownerans1 (the owner's answer 2026-12-16: 矩計図の縮尺は「慣習に則って」, 1:20〜1:30; 1:50 is a 断面図's): always 30.
  // When the drawing and its table do not fit `paper` together, the table goes on a sheet of its own (tableApart).
  // When the drawing alone does not fit `paper` at 1:30 either, it is drawn on the next larger paper that holds it (as the
  // framing plans, the owner's answer of docs/lanes/drawmarks.md §11: never made smaller): `paper` ("" = the set's).
  double scale = 30.0;
  bool tableApart = false;
  std::string paper;
};
// The 矩計図 of the set (empty: turned off, or no wall): the model's section across the wall, a strip from past the
// eaves' edge to 1.8 m inside the wall and from under the foundation to the roof, with the heights (the ground, the
// foundation's top, the floor levels, the eaves and the building's highest point), the storeys' ceiling heights and
// the cut window's sill and head, the eaves' overhang, the roof's pitch, the rooms' names and the parts' names; beside
// it the parts' layers (the walls', floors' and roof's types), insulation and the rooms' finishes. Every figure is the
// model's; what the model does not have is 未入力 or left out, never assumed.
// `symbols` (the construction set): the parts are pointed at with the 部位の構成表's symbols (BuildUps.h) in place of a part of
// their layers in words, and there is no table of its own (the 部位の構成表 has it once for the building).
std::vector<KanabakariDrawing> kanabakariDrawings(const Document& document, const std::string& paper = "A3", bool symbols = false);

// 展開図 (InteriorElevations.cpp). The rooms one can be asked for: the rooms with a marker that walls close.
struct InteriorElevationRoom {
  ObjectId id;
  std::string name;
  std::string level;  // the storey's floor level's name ("" when the model has none there)
};
std::vector<InteriorElevationRoom> interiorElevationCandidates(const Document& document);
// Why `rooms` cannot be kept (not such a room, a room twice), or "".
std::string interiorElevationProblem(const Document& document, const std::vector<ObjectId>& rooms);

struct InteriorElevationDrawing {
  std::string name;      // 展開図（居間）; with the level, then a number, when two rooms asked for are named alike
  ObjectId room;
  std::string roomName;
  draw::View view;       // the four views a, b over c, d, made for `scale`
  draw::Table table;     // 仕上げ・開口部
  double scale = 50.0;   // 30 when the drawing with its table fits `paper` at 1:30, else 50
};
// The 展開図 of the set, one for each room asked for (those still rooms of the model), in the order asked: the model
// cut through the room's marker and seen each of the four ways (a: looking at the plan's top, b: its right, c: its
// bottom, d: its left) as far as the room's far wall face, with the room's width, the ceiling height and the sizes and
// sills of the openings in the walls faced; beside it the finishes, the room's size and the openings. Every figure is
// the model's; what the model does not have is 未入力.
std::vector<InteriorElevationDrawing> interiorElevationDrawings(const Document& document, const std::string& paper = "A3");
// The 展開記号 (a circle with a, b, c, d round it) of the rooms asked for on a storey's plan (a view titled
// "… 平面図"; any other view is left as it is).
void markInteriorElevations(const Document& document, draw::View& plan);
// What the 矩計図 and 展開図 put on a storey's plan (a view titled "… 平面図"; any other view is left as it is): the
// 展開記号, and where each 矩計図 across a wall the person named is cut (a thick stub at each end of the strip it
// shows, an arrow the way it looks, its name), on the plans that show a wall of that line. The 矩計図 the program
// picks by itself is not marked (the plans of a model nobody chose anything in stay as they were).
void markDetailDrawings(const Document& document, draw::View& plan);
// Lane refcompare4: the same cuts at the outer side of a 平面詳細図 (View::cuts, labelled by the drawings' names).
void markDetailCuts(const Document& document, draw::View& planDetail);

}  // namespace sbr::doc
