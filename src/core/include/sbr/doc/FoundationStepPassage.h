#pragma once
// Lane stepcrawl1 (docs/lanes/stepcrawl1.md): the 人通口 through the wall between two underfloors of different depths.
//
// generate_foundation's inputs.passages[] with from: "step" gives one: its place, its size and its lower edge over the higher
// side's concrete, all a person's (no law or guide read gives a size for one). ConstructionFoundation.cpp cuts it and keeps in the
// plan (step_passages) where it is, or why it was not made; this reads that for the plan, the section, the tables, the check of
// the underfloor and the answers, so that all say the same. Nothing here says the wall or the bars are enough: 未評価.

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

inline constexpr char kStepPassageUnjudged[] =
    "段差の壁の人通口は、開けた形と入力した鉄筋だけを示します。土の圧力を受ける壁に穴を開けた時の強さ、補強が足りるか、水や土が入らないかは未評価です（構造の設計で決めます）。";
// The height left where nothing but the concrete's step lies between two underfloors, for a person to go over it: the 床下空間の有効高さ
// of 平成21年国土交通省告示第209号 (長期使用構造等, 木造 ハ), a height a person needs under a floor to inspect it. That guide's own
// asking, not one this house has to meet; used so that a gap of some centimetres is not called a way.
inline constexpr double kCrawlHeightMm = 330.0;

struct StepPassage {
  ObjectId plan;
  int no = 0;  // in the order given
  bool made = false;
  std::string why;  // not made
  double x = 0, y = 0, ax = 1, ay = 0;  // its middle, along the wall
  double width = 0, height = 0, sill = 0;
  double highZ = 0, lowZ = 0, stemTop = 0, z0 = 0, z1 = 0;  // the two floors; the opening's lower and upper edge
  int left = 0, right = 0;  // the places dug down beside it (their number; 0: the usual underfloor)
  std::string places;       // 「ふだんの床下」と「「浴室」の下」
  std::optional<double> boards;  // the underside of the floor let down beside it, when that is under the opening's upper edge
  double clear = 0;         // the height left of the opening
  bool passable = false;    // the whole height it was given is open
  double concreteM3 = 0, wall = 0;  // what it takes away; the wall's thickness (mm)
  nlohmann::json reinforcement = nlohmann::json::object();
  // Shuttering (m2): the wall's two faces less, the opening's sides and top more (its lower edge is cast against nothing).
  double formLessM2() const { return 2 * width * height / 1e6; }
  double formMoreM2() const { return (2 * height + width) * wall / 1e6; }
};
std::vector<StepPassage> stepPassages(const Document& document, const ObjectId& plan);
// 「通れる」…, in one sentence without its 「。」.
std::string stepPassageWords(const StepPassage& p);
// The underside of the boards of a floor let down in the room (world z); nothing without one.
std::optional<double> loweredBoards(const Document& document, const ObjectId& room);
// Do the boards of a floor let down in one of these rooms hang under z1?
bool stepBoardsOver(const Document& document, const std::vector<ObjectId>& rooms, double z1);

nlohmann::json stepPassagesJson(const Document& document, const ObjectId& plan);
// The ways between the places dug down and what lies beside them (UnderfloorReach.h).
nlohmann::json stepWaysJson(const Document& document, const ObjectId& plan);
// Of the plan's record: what went along with its place, what does not fit any more.
std::vector<std::string> stepRowNotes(const nlohmann::json& rows);
// 「構造詳細図（段差の人通口）」, 1:30: the wall from its lower side; the bars given only.
std::optional<draw::View> stepPassageDetailView(const Document& document);
struct BarDetail;  // FoundationSections.h: with the bars it is drawn from
std::optional<BarDetail> stepPassageDetail(const Document& document);
// 「基礎の段差の人通口の表」: size, place, what is left to go through, concrete, shuttering. No rows: none.
draw::Table stepPassageTable(const Document& document);
}  // namespace sbr::doc
