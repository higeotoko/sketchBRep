#pragma once
// Shared by the drawing writers (not public).

#include <array>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Vec2d.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>
#include <optional>

#include "sbr/draw/Drawing.h"

class Bnd_Box;
namespace sbr::doc {
class Document;
struct Object;
}

namespace sbr::doc {
struct DaylightFactorEstimate;
struct OpeningRow;  // lane drawreview7
}
namespace sbr::draw::detail {

// Lane drawlabels (docs/454 §3, DrawingColumnTags.cpp): the bracing plans' column numbers (□n, a through column's ringed),
// written on their columns; where two stand too close, the main one's (rank 0 through, 1 column, 2 窓柱・戸の柱) stays and
// the other's goes out on a leader to a place clear of the drawing's lines and words. `sp`: model mm per paper mm.
struct ColumnTag {
  gp_Pnt2d at;
  std::string number;
  bool through = false;
  int rank = 1;
};
void placeColumnTags(View& view, std::vector<ColumnTag> tags, double sp);
// A fill (outer loop and holes) as triangles.
std::vector<std::array<gp_Pnt2d, 3>> triangulate(const Item& fill);
// An arc's point at angle a.
gp_Pnt2d arcPoint(const Item& arc, double a);
// The points a text's base line starts and ends at (left to right, on its
// angle), its width taken from its characters (full width = height).
void textBaseline(const Item& text, double scale, gp_Pnt2d& start, gp_Pnt2d& end);
// A6-4 (docs/lanes/intake.md, DrawingPicture.cpp): a picture (Item::Kind::Image) as a 24-bit BMP file; and the sheet's
// items with, for each picture, its BMP written beside `path` (<stem>_付近見取図.bmp) and a note saying where it goes.
bool writeBmp(const Item& picture, const std::string& path);
std::vector<Item> withPictureNotes(const Sheet& sheet, const std::string& path);
// Lane exchange2 (docs/lanes/exchange2.md): the same for a CAD file, the fills first as the PDF draws them (a fill later in
// the file would cover the lines and words before it).
std::vector<Item> itemsForCad(const Sheet& sheet, const std::string& path);
// Lane sitedraw (SitePlanMarks.cpp, 規則第1条の3): the site plan's sides, distances to the walls, eaves, highest part,
// north slant's checked point, daylight's horizontal distances and wall setback line; the elevations' daylight vertical
// distances and fences (from the ground line `groundZ`; `left`/`right` the building's ends, u0/u1 widened to the fences).
// Returns whether it drew distances to the walls. addElevationSiteMarks returns, per fence of siteFencesOf (same order),
// whether it was named on this elevation (it stands before the building: lane smallfix8, for the 地区計画's note).
bool addSitePlanMarks(const doc::Document& document, const ViewSpec& spec, View& view, Bnd_Box& all);
// Lane sitedims (docs/406 その 24, その 14 の 1): the site plan's dimension tiers (段), by kind, in paper mm (on the sheet
// the same at every scale). Outside the site, out from the edge of a side that is not a road's (keep -1):
//   段 1  the side's length (敷地の辺), its line `sideOut`, its value over it (`valueRoom`);
//   段 2  the building's outer sizes (the chain from the site's edge to the walls, or the 2 overall), its extension lines
//         from past 段 1's value, its line at least `outlineOut` and `tierGap` beyond every line already on that side.
// Inside the site (keep +1), measured from a boundary across to the building:
//   段 i1 a road's side's length, `roadSideIn` in from the edge (the road's own words are outside);
//   段 i2 the distances from each boundary line to the wall lines (壁芯), `distanceBeyond` past the building's footprint;
//   段 i3 the 地区計画's / 法54条's faces (外壁又は柱の面の位置), `faceBeside` beside the face's nearest point.
// 法54条's setback is a line with its words (no dimension). A value stays in its own tier's side of the site's edge; when
// it cannot sit over its line, it is taken out on a leader (DrawingSheet.cpp), never into another tier's lines.
struct SiteDimensionTiers {
  static constexpr double sideOut = 6.0;
  static constexpr double valueRoom = 3.5;  // 1.0 over the line + 2.5 high
  static constexpr double outlineOut = 13.0;
  static constexpr double tierGap = 4.5;
  static constexpr double roadSideIn = 4.0;
  static constexpr double distanceBeyond = 3.0;
  static constexpr double faceBeside = 4.0;
};
void gatherSiteSources(std::vector<std::string>& notes);  // lane refcompare1: the inputs' papers in one note
// docs/lanes/roofparts1.md: an elevation's words for the parts on the roofs (軒樋・竪樋…), each kind once.
void addRoofPartElevationMarks(const doc::Document& document, const ViewSpec& spec, View& view);
// Lane elevparts1 (DrawingElevationParts.cpp; ViewSpec::outerParts): what is on the outer walls, drawn and named. `lo`, `hi`: the building.
std::vector<doc::DaylightFactorEstimate> habitableDaylight(const doc::Document& document);  // SitePlanMarks.cpp
// `onOpening`: whether a place (the view's u, a height of the model) is on an opening.
void addElevationParts(const doc::Document& document, const ViewSpec& spec, View& view, const gp_Pnt2d& lo, const gp_Pnt2d& hi,
                       const std::function<bool(double, double)>& onOpening);
std::vector<bool> addElevationSiteMarks(const doc::Document& document, const ViewSpec& spec, double groundZ, double left, double right,
                                        View& view, double& u0, double& u1);
// Lane sectab (DrawingSeen.cpp, 例題H の 2 回目の比べ 申3): whether `point` is seen from the viewer: no other body of the
// building (wall, roof, slab…; not the object `itself`) on the way towards the viewer within `keepBeyond` mm (a section:
// up to the cut; an elevation: unbounded).
bool seenFromViewer(const doc::Document& document, const gp_Pnt& point, const gp_Dir& towardsViewer, const std::string& itself,
                    double keepBeyond);
// Lane drawreview7: where an opening is seen from the viewer: its middle, or its upper or lower part (a window behind a balcony's
// wall: its middle is hidden, its head seen). Not through the glass of another wing's window in line with it (a 中庭's).
std::optional<gp_Pnt> openingSeenAt(const doc::Document& document, const std::vector<doc::OpeningRow>& rows, const doc::OpeningRow& row,
                                    const gp_Dir& towardsViewer);
// Lane drawspeed1 (its test): the view with every body cut, those off a detail's window too (makeView leaves those out).
Result<View> viewWithAllCut(const doc::Document& document, const ViewSpec& spec);
// Lane siteplan1: the site plan's building: the walls' outline thick over a pale fill (into `outline`), the roofs' lines thin.
inline constexpr int kSiteBuildingFill = 0xE4E4E4;
void addGroundHeights(const std::vector<gp_Pnt2d>& points, const std::vector<double>& heightsMm, View& view);
void finishSitePlan(const doc::Document& document, const ViewSpec& spec, View& view);
// Lane siteplan1: the marks at the site boundary's points (SiteBoundaryMarks.cpp), the same on the 配置図, the 地盤面算出表's
// drawing, the 外構図 and the 敷地面積求積図: ○ 2 mm on paper; where the person gave the marker (set_site_markers) a □ with a +
// for a post, a ○ with a × for a metal plate, a nail or a carved one. `arcs`: the points of a curve given as short sides too.
enum class BoundaryMark { Point, Post, Metal };
struct BoundaryMarkAt {
  gp_Pnt2d at;
  BoundaryMark kind = BoundaryMark::Point;
};
inline constexpr double kBoundaryMarkMm = 1.0;  // its half size on paper
std::vector<BoundaryMarkAt> boundaryMarks(const doc::Document& document, bool arcs);  // world X, Y
std::vector<Item> boundaryMarkItems(const gp_Pnt2d& at, BoundaryMark kind, double paperScale);
const char* boundaryMarkSymbol(BoundaryMark kind);  // View::symbols: its row in the legend
// The lines stop at the marks (white inside, without a white patch that a CAD file would not have).
void cutLinesAtBoundaryMarks(std::vector<Item>& items, const std::vector<BoundaryMarkAt>& marks, double paperScale);
void siteBuildingLines(const doc::Document& document, const ViewSpec& spec, std::vector<Item>& visible, std::vector<Item>& hidden,
                       std::vector<Item>& outline);
// Lane district2 (DistrictPlanSheets.cpp, 細則 別表第1 (60)〜(68)): the 地区計画 on the site plan (壁面の位置の限度の線・外壁又は
// 柱の面の位置・垣又はさくの構造・区域の境界線), on the elevations (垣又はさくの構造) and the sections' note of its height line.
void addDistrictSitePlanMarks(const doc::Document& document, const ViewSpec& spec, View& view);
// Lane smallfix8: the site plan's legend words of 法54条's wall setback line and of the 地区計画's wall position limit line.
inline constexpr const char* kSitePassageLegend = "敷地内の通路（令128条）";  // lane refcompare1
inline constexpr const char* kWallSetbackLegend = "外壁後退ライン（法54条）";
// Lane marks1: the site's lines, each in the legend as drawn (they were told in words among the notes).
inline constexpr const char* kRetainingWallLegend = "擁壁（ひげの側が高い）";
inline constexpr const char* kSewerLegend = "公共下水道";
inline constexpr const char* kDrainRouteLegend = "排水管（矢印は流れる向き）";
inline constexpr const char* kBlockWallLegend = "ブロック等の塀（二重線は壁の厚さ）";
inline constexpr const char* kFenceLegend = "フェンス";
inline constexpr const char* kDistrictWallLimitLegend = "壁面の位置の限度の線（地区計画）";
// `named`: addElevationSiteMarks's answer (lane smallfix8: the note names only the fences named on this elevation, by
// their short name, not their whole words a second time).
void addDistrictElevationMarks(const doc::Document& document, const ViewSpec& spec, View& view, const std::vector<bool>& named);
void addDistrictSectionNotes(const ViewSpec& spec, View& view);
// Lane draftfix2 (DrawingElevationMarks.cpp, 製図レビュー A-13): an elevation's openings' marks (under each opening seen in
// an outside wall), its outside finishes named on leaders, and the openings' heights as a chain of dimensions from the
// building's side at `chainU` (the side other than the height dimensions'), 10 mm out (`outward` ±1).
void addElevationOpeningMarks(const doc::Document& document, const ViewSpec& spec, View& view, double chainU, double outward);
// Lane drawpolish2: those heights (`from` up to `to` of the view's dimensions) off the names standing up beside the site's
// boundaries (敷地境界線・道路境界線): at the distance from the building nearest the 10 mm that is clear of them.
void openingHeightsClearOfNames(View& view, std::size_t from, std::size_t to, double outward, double paper);
// Lane nobori6 (例題N C8): the model height of the levels' ±0 on the sheets (the site plan's datum, or the GL as chosen):
// one ladder of heights for the level marks and the 登り梁's tops.
double levelDatumZ(const doc::Document& document);
// Lane nobori3 (DrawingSlopedBeams.cpp, docs/406 その 22): the 登り梁 the view drew (`drawn`). The 小屋伏図: per roof plane's
// row the fall (an arrow, its head at the eave), its pitch, the tops (天端) at the two ends, the ridge line (棟ライン). A
// section (軸組図・断面図・矩計図) seeing one along its length: the tops at its two ends, its pitch, the overhang from the 桁,
// and the tops of the 桁・棟木・母屋 it cuts across. Nothing for a frame without 登り梁.
void addSlopedBeamMarks(const doc::Document& document, const ViewSpec& spec, const std::set<std::string>& drawn, View& view);
// Lane floorfound (DrawingFloorFraming.cpp, docs/453 D-18・D-24): the framing plans' marks besides their own members: the
// 1階床伏図's sills (outlined) and the columns on them; every 床伏図・小屋伏図's joints (継手) of the horizontal members it drew.
void addFloorFramingMarks(const doc::Document& document, const ViewSpec& spec, const std::set<std::string>& drawn, View& view);
std::set<std::string> floorFramingRolesMarked();
// Lane posts (DrawingPosts.cpp, docs/453 D-5・D-15・D-16): the 2階床伏図's and the 軸組図's 上階柱 and 受け梁 (a second-storey
// column on a beam), a 軸組図's through columns drawn on past the beams framing into them, the 床伏図's 跳ね出し梁・持ち出し材.
void addPostMarks(const doc::Document& document, const ViewSpec& spec, View& view);
// Lane submitset (DrawingPlanBeams.cpp): the beams over a plan's storey (ViewSpec::beamsAboveTo), dashed, with sections.
void addBeamsAbove(const doc::Document& document, const ViewSpec& spec, View& view);
// Lane permitread3 (StraddledSections.cpp): the line between two 用途地域 on a section, from `groundV` up to `topV`, or the words that
// it is not crossed (or not given); where it was drawn (view U).
std::vector<double> addZoneBorderOnSection(const doc::Document& document, const ViewSpec& spec, double groundV, double topV, View& view);
// Lane structdraw (DrawingStructMarks.cpp, the structure drawings' review A-1・A-2・A-4・A-8): the columns whose joints the
// N value calculation gives an 引き寄せ金物 ((へ)〜(ぬ), 告示1460号 表三): at a foot, at a head; `firstStorey` the lowest
// storey's rows. `evaluated`: whether the calculation gave any column a value.
struct HoldDown {
  double x = 0, y = 0;
  std::string floorId, mark;
  bool firstStorey = false, foot = false, head = false;
  bool open = false;  // lane codereview4: its N value is not evaluated (over 5.6 ...): neither foot nor head, the metal not decided
};
std::vector<HoldDown> holdDownColumns(const doc::Document& document, bool* evaluated = nullptr);
// 「N値が 5.6 を超えるか未評価の 1階の柱 2 本（…）」: the first storey's open ones, with their places; empty: none.
std::string openHoldDownWords(const doc::Document& document, const std::vector<HoldDown>& columns);
// The 基礎・土台伏図's columns on the sills and hold-down anchor bolts (◎), the 2階床伏図's columns of the storey below.
void addStructureColumnMarks(const doc::Document& document, const ViewSpec& spec, View& view);
// A member's joint on a framing plan: a short line across the member (half width `halfWidth`, view units) at `c` and a
// small solid ▼ outside it pointing at it. `paper`: view units per paper mm.
void jointTick(View& view, const gp_Pnt2d& c, const gp_Vec2d& along, double halfWidth, double paper);
// The roof plane's members (登り梁・棟木・母屋・隅木・谷木・垂木): the 登り梁's sheet of a split 小屋伏図.
const std::vector<std::string>& roofPlaneRoles();
// The 小屋伏図 as one sheet, or (drawing choice roof_framing_sheets: split, and the frame has 登り梁) two: the 桁の高さ (the
// members other than the roof plane's) and the 登り梁 (the roof plane's), as 西ノ島町 S-17・S-18 draw them.
std::vector<ViewSpec> roofFramingSheets(const doc::Document& document, const ViewSpec& roof);
// The 登り梁の表 (符号・断面・本数・材長・勾配・両端の天端・受け) beside a 小屋伏図 that draws them; no rows: none.
Table slopedBeamTable(const doc::Document& document, const ViewSpec& spec);

// Lane drawfix2 (DrawingStoreys.cpp, docs/453 D-8): the storey a plan cut at `cutZ` draws: from the highest floor level
// (…FL) at or under the cut to the next one over it. Without a floor level under it, `depth` under the cut (1500 when 0);
// without one over it, 3000 over the cut. The lowest storey from 1000 under its level (lane refbuild1: a floor steps down).
std::pair<double, double> storeyOfCut(const doc::Document& document, double cutZ, double depth);
// D-9: the floor of the storey a plan draws (its floor boards and slabs within 400 under `floorZ`; without any, the box of
// the storey's own walls), and what a body of a storey below is on that plan: a roof whose eaves are under the floor is
// seen from above whole (a 下屋, not cut), a wall reaching up past the floor where the storey has no floor over it (fitted
// up to a 下屋) is left out.
struct StoreyFloor {
  double floorZ = 0.0;
  std::vector<TopoDS_Face> faces;
  std::optional<std::array<double, 4>> box;  // x0 y0 x1 y1
  bool covers(double x, double y) const;
};
StoreyFloor storeyFloorOf(const doc::Document& document, double floorZ, double cutZ);
enum class LowerStoreyPart { AsBefore, SeenFromAbove, LeftOut };
LowerStoreyPart lowerStoreyPart(const doc::Document& document, const doc::Object& o, const StoreyFloor& floor);
// Lane houses6a: the walls standing on the storey [bottom, top) that reach up past its top where the next storey has no floor
// (LeftOut of its plan, or no storey over it): an opening of theirs over `top` (a 高窓 in the gable of a 下屋) is on this
// storey's plan, being on no other. bottom, top: storeyOfCut().
std::set<std::string> wallsPastStorey(const doc::Document& document, double bottom, double top);
// Lane tablefix (docs/lanes/tablefix.md 1): the walls of the storeys below that a plan cut at spec's height meets though they
// are not of its storey (LeftOut above: fitted up to a 下屋's roof past this storey's floor): the plans drawn from the walls'
// lines (the bracing plan, the column joints' plan, the insulation ranges) leave them out as the floor plan does. The
// storey's floor: spec.wallsBelow, else the floor level under the cut when there is one below it.
std::set<std::string> lowerStoreyWalls(const doc::Document& document, const ViewSpec& spec);
// Lane tablefix 2 (GroundProfile.cpp): the ground line of a section or an elevation from u0 to u1, as (u, model Z), from the
// contact perimeter's measured heights; the GL's level line where there are none to draw. `labels`: the levels off the GL
// (heights from `datumZ`, the level marks' ±0). `note`: what the line is, or what is missing.
struct GroundProfile {
  std::vector<gp_Pnt2d> line;
  std::vector<std::pair<gp_Pnt2d, std::string>> labels;
  std::string note;
  double at(double u) const;  // the line's Z at u (its ends' beyond them)
};
// Whether the measured ground is off the GL's level somewhere (and can be put on a drawing): the sections and elevations
// then leave out the site's and the contact perimeter's outlines (flat faces at the GL, a second ground line).
bool groundOffLevel(const doc::Document& document);
GroundProfile groundProfile(const doc::Document& document, const ViewSpec& spec, double glZ, double datumZ, double u0, double u1);
// D-9: elevations: the lines where a roof's upper faces run into the walls standing over it (a 下屋 against the storey
// above): two bodies meeting make no edge of either, so the hidden lines had none. Those seen from the viewer, in world.
std::vector<std::pair<gp_Pnt, gp_Pnt>> roofWallMeetLines(const doc::Document& document, const gp_Dir& towardsViewer,
                                                         double deflection);
// D-10: the lines (world) of the edges of `shape` over the plane z = cutZ: a stair's treads and sides past its break line.
// The marks of spec.cutMarks on a plan (docs/132).
void addCutLines(const ViewSpec& spec, View& view);
std::vector<std::pair<gp_Pnt, gp_Pnt>> partOverCutLines(const TopoDS_Shape& shape, double cutZ);
inline constexpr const char* kStairOverCutLegend = "切断位置より上の階段";
// The legend words of the openings of the storey the cut does not pass through (drawn in the hidden pen).
inline constexpr const char* kBeyondCutLegend = "平面の切断位置より上・下の建具（腰高窓・高窓・地窓）";

// Lane symscale: the 通し柱's large ring (a plan's, a framing plan's), its radius in the view's units at 1:paper: one size for
// every ring of the house: 1.5 mm on paper, or round the largest through column's square (1.3 times its half diagonal) when
// that is larger (a 120 column at 1:50). Before, each ring was sized by its own column, and the legend's sample stayed 1.5 mm.
double throughRingRadius(const doc::Document& document, double paper);
// The ring at `centre` (that radius), and its size on paper noted for the legend (View::symbolSizes "through_ring").
void throughRing(View& view, const gp_Pnt2d& centre, double radius, double paper);

// Lane drawpolish2: a plan's grid lines only as far as the storey it cuts, as its 平面図's (天井伏図・建具キープラン・断熱範囲図・
// 耐力壁配置図・柱頭柱脚金物算定平面図 of an upper storey ran on over the empty part beside it, dimensioned with it).
void gridsOfStorey(View& view);

}  // namespace sbr::draw::detail
