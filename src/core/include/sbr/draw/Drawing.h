#pragma once
// 2D drawings from the model (docs/50): plans, sections and elevations,
// laid out on a sheet with a frame and title block, written as PDF (app),
// DXF and JWW (Jw_cad).
//
// A view is made in three parts:
// - cut: the model cut by the view's plane, exactly (lines and arcs stay
//   lines and arcs) - drawn thick, the cut areas optionally filled;
// - seen beyond: what is behind the cut, with hidden lines removed (OCCT's
//   exact hidden line removal) - thin; hidden lines optionally dashed;
// - annotations: grid lines with their bubbles and spans, levels (sections
//   and elevations), dimensions and text lying in the view.
// Coordinates are real size (mm). A sheet holds a view placed on paper at a
// scale: sheet coordinates are real size too, the paper's lower left at
// (0, 0) and its upper right at paper size x scale; text heights are on
// paper (mm), as drawings and Jw_cad count them.

#include <limits>
#include <map>
#include <memory>
#include <array>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <gp_Ax3.hxx>
#include <gp_Dir2d.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Vec2d.hxx>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;
}

namespace sbr::draw {

// What a line is: its weight, line type and layer in every format.
enum class Pen {
  Cut,        // cut by the view's plane (thick)
  Visible,    // seen beyond the cut (thin)
  Hidden,     // hidden behind (dashed, optional)
  Fill,       // the cut areas (grey)
  Grid,       // grid lines (dash-dot)
  GridLabel,  // grid bubbles, names, spans
  Level,      // levels in sections / elevations (dash-dot) and their names
  Dimension,  // dimensions and their values
  Text,       // text notes
  Frame,      // the sheet's frame (thick)
  TitleBlock,  // the title block's lines and text
  HeightLimit,  // section of the governing height envelope
  HeightReview, // unconfirmed height envelope in a section
  FireLimit3,
  FireLimit5,
  FireCompartment,
  Boundary,  // docs/297: the site's boundary (thick dash-dot: heavier than the reference lines, not a wall)
  Ground,    // docs/303: the ground line (GL) in elevations and sections (extra thick, solid)
  Insulation,  // A6-2 (docs/lanes/drawsmall.md): the 断熱ライン, a coloured thick line along the insulation, unbroken
  Hatch       // lane marks1: the materials' marks in the cuts (thin), in a layer of their own
};
constexpr int kPenCount = 20;
const char* penLayerName(Pen pen);  // layer names in DXF ("CUT", ...)

struct Item {
  enum class Kind { Line, Arc, Polyline, Text, Fill, Image };
  Kind kind = Kind::Line;
  Pen pen = Pen::Visible;
  // Line: 2 points. Polyline: the points (closed: back to the first).
  // Fill: the outer loop; holes in `holes`.
  std::vector<gp_Pnt2d> points;
  bool closed = false;
  std::vector<std::vector<gp_Pnt2d>> holes;
  // Arc: centre, radius, start angle and sweep (radians, anticlockwise);
  // a full circle has sweep 2 pi.
  gp_Pnt2d centre;
  double radius = 0.0, start = 0.0, sweep = 0.0;
  // Text at points[0]: its height on paper (mm), angle (radians) and how it
  // sits on that point: 0 left, 1 centre, 2 right; 0 baseline, 1 middle, 2 top.
  std::string text;
  double height = 3.5;
  double angle = 0.0;
  int hAlign = 0, vAlign = 0;
  // docs/233: Image: pixels (RGBA, 4 bytes each, rows from the top) stretched over the rectangle from
  // points[0] (lower left) to points[1] (upper right). Drawn on screen and in PDF; DXF / JWW / LayOut
  // leave it out.
  int imageWidth = 0, imageHeight = 0;
  std::shared_ptr<const std::vector<unsigned char>> rgba;
  // docs/365 (U4): a word the person may move by hand: its key (labelKey) and the point it names (sheet units), so
  // the place it is moved to is kept as an offset from that point.
  std::string labelKey;
  gp_Pnt2d labelAnchor;
  // Lane f6: the line of the words this item is, when the person broke them into lines (0: the first, or unbroken; the
  // lines share the key and are moved as one); whether the words are as the person put them (moved, broken, their
  // leader changed), so the screen can mark them.
  int labelLine = 0;
  bool byHand = false;
  // A6-2 (docs/lanes/drawsmall.md): the pen as the project's drawing style sets it (the 断熱ライン): its colour
  // 0xRRGGBB (-1: the pen's own) and width on paper in mm (0: the pen's own).
  int rgb = -1;
  double width = 0.0;
  // Lane hlast (例題H の 3 回目の比べ 申9): where one pen draws lines of different meaning (the site plan's hidden lines:
  // the roofs seen from above, the wall setback's limit line, the building's ground contact), each its own dashes and
  // its own row in the legend: `dash` 0 the pen's own, 1 dash-dot-dot (二点鎖線), 2 dots (点線), 3 long dashes (長い破線, lane smallfix8), lane marks1: 4 chain (給水),
  // 5 unbroken with strokes (給湯), 6 dashes with V (通気), 7 with G (ガス), 8 chain with M (引込み; pipeLine draws the
  // strokes and letters), 9 short dashes (外壁後退); `legend` the row's words (empty: the pen's own row).
  int dash = 0;
  std::string legend;
  // Lane drawpolish1: the small circle at a leader's tip, which is to be on what the words name (a drawn line or symbol):
  // the sheet check (leader_off_target) looks at it. `text` of the circle: the words led.
  bool leaderTip = false;
  // Lane hlast (例題H の 3 回目の比べ 見13): words laid in the margin's column (layInMargin): when only they keep the drawing
  // off its paper at the scale chosen, they are written as a key (注1) there and in full among the drawing's notes, so
  // the scale is decided by the drawing itself, not by them.
  bool aside = false;
};
// Lane hlast: the dashes an item is drawn with (its own `dash`, else its pen's), mm on paper.
std::vector<double> itemDashes(const Item& item);
// Lane draftfix (the owner 2026-12-16「下の梁が見えてる？」): the pattern over an earth floor on a plan (tile joints, a light
// hatch) is a surface's pattern, not a line words keep off: its lines carry a legend starting so, and the words are
// placed over it (the sheet check does not count it either).
inline constexpr const char* kFloorPatternLegend = "土間の表現：";
// Lane ceiling2: the pattern of a ceiling's finish on the 天井伏図 (CeilingPlan.h: ceilingPattern) is one too.
inline constexpr const char* kCeilingPatternLegend = "天井の仕上の模様：";
// And the plan drawn faintly under the construction set's 電灯・コンセント図: a distance's value stays in its own span and
// the plan's lines stop at it (stepped off the entrance's tile joints or a small room's walls it stood over the next span).
// Not a pattern: the other words keep off these lines, and the sheet check counts them.
inline constexpr const char* kUnderlayLegend = "下図の線：";
inline bool isUnderlay(const Item& item) { return item.legend.rfind(kUnderlayLegend, 0) == 0; }
// Lane marks1: and the materials' marks in the cuts.
inline bool isFloorPattern(const Item& item) {
  return item.pen == Pen::Hatch || item.legend.rfind(kFloorPatternLegend, 0) == 0 || item.legend.rfind(kCeilingPatternLegend, 0) == 0;
}

// docs/365: the key of a movable word: the drawing's title, the kind of word (member, mark, room), the words and the
// point it names (model mm in the view, rounded), so it is the same word when the drawing is made again.
std::string labelKey(const std::string& drawing, const std::string& kind, const std::string& text, const gp_Pnt2d& anchor);

enum class ViewKind { Plan, Section, Elevation, SitePlan };

struct ViewSpec {
  ViewKind kind = ViewKind::Plan;
  // On the cut plane (elevations: before the model); its direction points
  // to the viewer (the side taken away), its X direction to the sheet's
  // right; the sheet's up is direction x X.
  gp_Ax3 frame;
  bool hidden = false;      // hidden lines, dashed
  bool fill = true;         // cut areas filled
  bool grid = true;         // grid lines, bubbles and spans
  bool levels = true;       // levels (sections / elevations)
  bool annotations = true;  // dimensions and text
  std::string title;        // e.g. "1FL 平面図"
  // Plans: where to look down from (the cut) and how far down to see (the
  // level below the next): 0 = everything below.
  double depth = 0.0;
  // Sections: how far behind the cut to see (docs/290: a frame elevation along one grid line); 0 = all.
  double sectionDepth = 0.0;
  // docs/383 (A8-6): only what lies in this window of the view (u0, v0, u1, v1, view mm): lines and outlines cut at its
  // edges, words, marks and dimensions outside it left out. A detail of part of a section (an eave at 1:20).
  std::optional<std::array<double, 4>> window;
  std::vector<std::string> tags;  // empty: all leaf tags
  std::vector<std::string> excludeTags;  // docs/295: tags left out (the drawing set's plans: floor and roof framing)
  // docs/296: elevations and sections: the ground (平均地盤面 from the 地盤面算出表, else GL) and, on the
  // right, the storeys, the eaves and the highest point measured from it.
  bool heightDims = false;
  // docs/298: plans: walls whose top is at or below this height (the storey's floor) belong to the storey
  // below and are left out (with the floor framing left out, they showed through the floor). NaN: none.
  double wallsBelow = std::numeric_limits<double>::quiet_NaN();
  // docs/317: the road slant (道路斜線) of a height study the person made (its figures, never guessed): from the
  // road's far boundary moved out by the building's setback, at the adopted road datum (model Z), rising by
  // `slope` towards the site over `applicationMm`. Drawn on elevations and sections that see the road across.
  struct RoadSlant {
    double datumZ = 0, slope = 0, roadWidthMm = 0, setbackMm = 0, applicationMm = 0;
  };
  std::optional<RoadSlant> roadSlant;
  // docs/319: sections: the lowest of the height study's limits along the cut (road, neighbour, north, district),
  // span by span in the view's U and model Z, with the limit that governs each; drawn in the height-limit pen.
  struct EnvelopeSpan {
    gp_Pnt2d a, b;
    std::string source;  // 道路斜線 / 隣地斜線 / 北側斜線 / 高度地区
    std::string words = {};   // lane plainelev1: what it is made of, beside its name: 「勾配 1.25」「立上り 5 m・勾配 0.6」
    double rise = 0, from = 0;  // the height over `from` (model Z: the ground's, a road's) it starts at on the boundary; 0: none
  };
  std::vector<EnvelopeSpan> heightEnvelope;
  // Lane sheeteyes2: the limits the study has that are nowhere the lowest along this cut (their names): told, not drawn.
  std::string heightEnvelopeAbove;
  std::string heightEnvelopeNote;  // lane blankwalk4: a limit that is not drawn on this section, and why
  std::string within;            // optional ancestor group
  bool includeHidden = false;
  bool memberLabels = false;
  std::string framingPreset;     // named framing plan, empty for ordinary views
  // Lane pile2 (docs/lanes/pile2.md): with framingPreset "foundation", the 杭位置図: only the foundation plans' concrete
  // (thin), the piles' marks with their numbers (P1...) and the off-grid piles' distances from the grid lines; the
  // 基礎・土台伏図's own marks (bolts, joints, vents) left out.
  bool pilePlan = false;
  // docs/208: a plan of the bracing walls of this storey of the wall calculation (its floor id):
  // the walls counted, thick, with their mark, ratio and effective length, and the side parts of
  // the quarter division, dashed, with what they need and have. Empty: none.
  std::string bracingFloor;
  // docs/360: with bracingFloor, the 柱頭柱脚金物算定平面図: the joint (い)-(ぬ) of the N value calculation written by
  // each numbered column (柱頭 / 柱脚 when they differ, a through column's continuous end left out).
  bool columnJoints = false;
  // docs/216: plans: the walls with insulation given drawn with the insulation mark (a zigzag along
  // the middle of the wall), and a legend of the insulations and of the floors' and roofs'.
  bool insulation = false;
  // docs/219: the scale the view is laid out at (1:paperScale); the insulation zigzags are made no
  // finer than a peak every 1.2 mm on paper. 0: not known (the screen): by the band's width only.
  double paperScale = 0.0;
  // Plans (docs/132): where sections are cut, drawn as a cut line across the drawing with arrows
  // the way the section looks and its label and sheet number at both ends.
  struct CutMark {
    gp_Pnt point;            // on the cut
    gp_Dir towardsViewer;    // as sectionView's
    std::string label;       // "A"
    std::string sheet;       // "A-08" (empty: none)
  };
  std::vector<CutMark> cutMarks;
  // docs/173: > 0: the cut layers of walls and floors hatched (structural timber crossed, plywood
  // with single lines), spaced on paper at this scale (1:hatchScale); 0: no hatching (the screen).
  double hatchScale = 0.0;
  // docs/lanes/rooflayers.md: > 0: the lines between the layers of walls, floors and roofs on paper this wide (mm), for
  // a detail drawn large (1:20) where the pen's own width does not tell the layers apart; 0: the pen's own.
  double layerLineWidth = 0.0;
  // Lane nobori3: only the members whose role (attribute kind) is in `roles` (withoutRoles: all but those); objects
  // with no role are kept only when withoutRoles. Empty: no filter (the split 小屋伏図, roofFramingSheets).
  std::vector<std::string> roles;
  bool withoutRoles = false;
  // Lane nobori6 (例題N C9): with `roles`, a member counts as listed only when its frame key (frame_key) starts with one of
  // these too (the 登り梁's roofs "roof/fit/<roof>/": a 和小屋 下屋's 垂木・母屋 stay on the 桁の高さ's sheet). Empty: any.
  std::vector<std::string> rolesInKeys;
  // Lane roofframe (D-21, docs/453 §4.2): a 小屋伏図 of one roof zone: "main" (the roof over the top storey: the 小屋伏図)
  // or "lower" (the 下屋 round the second storey: the 下屋伏図), by the frame's members' roof_zone; frame members of the
  // other zone are left out. Empty: both (as before, when a frame has no 下屋).
  std::string roofZone;
  // Lane submitset (DrawingPlanBeams.cpp): a plan of the application's set of a 特定木造建築物 (its framing plans not
  // attached): the 床梁・小屋梁・登り梁 over the cut and under this height (the next storey's cut), dashed, with their
  // sections. None: not drawn (the plans of a set with the framing plans).
  std::optional<double> beamsAboveTo;
  // Lane mep1 (docs/lanes/mep1.md): a plan of the building services (給排水衛生・電気設備図): the services' points (and
  // the water heater) instead of the other devices, and each fixture's taps, drain and where it drains to (Mep.h).
  bool mep = false;
  // Lane light1 (docs/lanes/light1.md): the storey's 電灯・コンセント図 of the construction set (Lighting.h): the lights,
  // switches, outlets and air conditioners over the plan drawn light, instead of the other devices.
  bool electrical = false;
  // Lane workdraw1 (docs/lanes/workdraw1.md): a section of the building alone (the 断面詳細図): the site's boundaries, roads,
  // fences and cliff stay on the 配置図, so the building is drawn as large as the paper lets it.
  bool withoutSite = false;
  // Lane ceiling2 (docs/lanes/ceiling2.md): with `electrical`, as the construction set (実施図) draws it: the legend with the
  // numbers and the products, the lights' distances, the lines from the switches to their lights. False: as before (全部).
  bool electricalInFull = false;
  // Lane refcompare5: with `electrical`, the light plan alone, as the ground of another drawing: none of its devices.
  bool electricalGroundOnly = false;
  // Lane sitefix1 (docs/lanes/sitefix1.md): a drawing of the construction set (実施図): a roof's filled insulation is drawn
  // only over the walls' inside (not out to the eaves), and what does not fit as built (SiteFit.h) is marked on the
  // foundation plan. False: as before (the application's sheets).
  bool forWork = false;
  // Lane sitefix2 (docs/lanes/sitefix2.md): a framing plan, a 軸組図, a services plan or a 天井伏図 of the construction set
  // (実施図), with the marks the site builds by: the bolts' and the openings in the foundation from the grid lines, the beams'
  // tops, which beam runs on at a crossing, the pipes' sizes along them. False: as before (every other set).
  bool workInFull = false;
  // Lane plainframe1: with framingPreset "foundation", which of its two sheets: "concrete" (基礎伏図: the foundation, its anchor
  // bolts and openings) or "sill" (土台伏図: the 土台, 大引, 床束 and the columns on them). Empty: both on one plan (the screen).
  std::string foundationPart;
  // Lane plainframe1: with bracingFloor, the figure of the 四分割法's side parts (their lines and values); without it the
  // bracing plan has the columns, the bearing walls and their ratios only.
  bool quarterParts = false;
  // Lane refbuild1 (docs/406 その 31): a one-storey house's framing plan whole on one sheet: when it does not fit over the title
  // block's band, its notes, north mark and legend go in a column over the title block and the drawing uses the paper's
  // whole height beside them. Lane workset4: every framing plan's, at any scale.
  bool besideTitle = false;
  // Lane elevparts1 (docs/lanes/elevparts1.md): an elevation of the construction set (実施図): what is on the outer walls (the
  // ventilation's outlets, the water heater, the meters, the 竪樋 …) drawn at its place and named. False: as before (every other set).
  bool outerParts = false;
  // Lane plainelev1 (docs/lanes/plainelev1.md): the elevations, the sections and the 矩計図 drawn the ordinary way: the windows
  // and doors seen from the front by openingFront (OpeningFront.h), the stairs of timber as boards, and on an elevation the
  // roofing's lines and nothing under the ground. False (the 展開図, the framing, the plans): as before.
  bool plainWay = false;
};

// Lane roofframe (D-21): how many 垂木 of each run a 小屋伏図 draws (the rest are told in a note).
constexpr int kRaftersShown = 4;

// The usual views. Plans: cut at `cutZ`, seen from above. Sections: cut on
// the plane through `point` across `towardsViewer` (horizontal), seen from
// that side. Elevations: from 0 south (looking north, +Y), 1 east (looking
// west), 2 north, 3 west, before the model's bounds.
ViewSpec planView(double cutZ);
ViewSpec sitePlanView();
ViewSpec sectionView(const gp_Pnt& point, const gp_Dir& towardsViewer);
ViewSpec elevationView(const doc::Document& document, int side);
Result<ViewSpec> framingView(const doc::Document& document, const std::string& preset,
                             const std::string& within = "", bool includeHidden = false,
                             const std::vector<std::string>& tags = {});

// Annotations whose size is on paper: made into lines when laid out at a
// scale. Grid axes: a point on the line and its direction (plans), or the
// axes running towards the viewer (sections / elevations: vertical).
struct GridMark {
  std::string name;
  int family = 0;  // 0: X axes, 1: Y axes
  gp_Pnt2d point;
  gp_Dir2d direction{0, 1};
  bool inPlan = false;
};
struct LevelMark {
  double v = 0.0;  // height on the view
  std::string name;
  double elevation = 0.0;
  // Lane look2: a height that is not a level of the model (an elevation's 軒高・最高高さ): in the elevation's column of
  // heights, with a short line from the column (no line across the drawing).
  bool height = false;
};
struct DimensionMark {
  gp_Pnt2d a, b;    // measured points
  gp_Vec2d offset;  // to the dimension line
  std::string text;
  // Lane sitedims (docs/406 その 24, the site plan's dimension tiers): where the value may go when it is moved off its
  // line, with View::dimensionZone: +1 inside the zone (the site: a distance to a wall, a face's distance, a road's
  // side), -1 outside it (the tiers out from the site's edge: the sides' lengths, the building's outer sizes), 0 anywhere.
  int keep = 0;
};

// Cells are text as shown; the first row of rows comes under headers.
struct Table {
  std::string title;
  std::vector<std::string> headers;
  std::vector<std::vector<std::string>> rows;
  std::vector<std::string> notes;
  // Lane sectab (例題H の 2 回目の比べ 申5): the leading columns that name a row (a 区分 and its 事項), written again on each
  // page when the columns are split over pages (only the first was: a page of 「150 mm」 under its 区分 did not say what).
  std::size_t keyColumns = 1;
  // Lane oneanswer1: the sentences taken out of the application set's copy (asSubmittedCalculation), for the control sheet.
  std::vector<std::string> leftOutWords = {};
  // Lane plainelev1: what a drawing's notes and cells said that is not for the paper (要確認, how it was worked out): told by
  // check_drawing_set with the sheet's number (PlainNotes.h).
  std::vector<std::string> asideNotes = {};
};

struct View {
  std::vector<Item> items;  // view coordinates (real mm)
  std::vector<GridMark> grids;
  struct CutLine {
    gp_Pnt2d point;
    gp_Dir2d along{1, 0}, look{0, 1};  // the line; the way the section looks
    std::string label, sheet;
    // Lane refcompare4: 0 a line across the drawing; 1 its two ends only (a 平面詳細図, too full for a line through it);
    // 2 the end `along` points at only (a 矩計図, which is of one
    // outer wall); 3 the same, further out than another mark beside it.
    int ends = 0;
  };
  std::vector<CutLine> cuts;  // plans: spec.cutMarks on the view (docs/132)
  std::vector<LevelMark> levels;
  // Lane look2: what the heights' ±0 is, in a few words (「敷地の基準点」「建物の周りの GL」), written once at the head of an
  // elevation's column of heights; empty: not said there.
  std::string levelDatum;
  std::vector<DimensionMark> dimensions;
  // Lane sitedims: the site's outline on the view (a site plan). With it, the dimensions' values are placed after every
  // dimension's lines are drawn (clear of the tiers drawn after them too), each kept on its side of the outline
  // (DimensionMark::keep), and taken out on a leader when no place by its line is clear.
  std::vector<gp_Pnt2d> dimensionZone;
  // And the building's outlines (壁芯, each storey's): a value kept inside the site is not taken into them (it read as one
  // of the building's own sizes: lane hdraw #5).
  std::vector<std::vector<gp_Pnt2d>> dimensionKeepOut;
  // Lane drawmarks (M-8): `body` the member's outline seen in the view (the convex hull of its corners, view mm; empty
  // when not known): its leader may run inside it, and its words may be written on it (no leader) when no place beside
  // it lets the leader keep off the other members' lines.
  struct MemberMark {
    gp_Pnt2d at;
    std::string text;
    std::vector<gp_Pnt2d> body = {};
    // Lane drawlabels (D-19): the member's role (roles.json), its name (土台, 胴差 ...) and material (樹種等, the
    // structural materials given; empty: not given), for the 部材符号表's 名称・樹種 columns.
    std::string role = {}, name = {}, material = {};
    // Lane structdraw (C-2): the mark's lengths (mm, "3640・1820"), its count in the model and the grade given (等級).
    std::string lengths = {};
    int count = 0;
    std::string grade = {};
    // Lane housefix1 (docs/lanes/houses2.md §6 3): a 間柱's or a 大引's distance as they are set out (to the column, 間柱,
    // 大引 or 土台 next to it), where this one stands at it; 0: not told.
    double spacing = 0.0;
    // Lane plainframe1 (docs/lanes/plainframe1.md): `beside`: a beam's section written beside it, along its length (`angle`,
    // radians), with no leader where there is a clear place by it.
    bool beside = false;
    double angle = 0.0;
  };
  std::vector<MemberMark> members;
  // Lane plainframe1: a framing plan's or a 軸組図's members by their marks of the take-off, for the 部材符号表: the drawing
  // itself has the sections only (`members`).
  std::vector<MemberMark> parts;
  // Words placed on the sheet where they are clear (a leader back to `at` when moved). `opening`: an opening's mark
  // (docs/353): a smaller clearance, looked for close by only, and left where it is when nothing near is clear.
  // `room` (docs/354): a room's tag that has no place in its room, written as text (its leader to the marker).
  // `beside` (docs/lanes/smallfix.md, A8-7): the words of a range drawn as a box (`lo`–`hi`, view units): put beside
  // the box (its right side first, then its left, over, under), not searched round `at`, and no leader.
  struct BracingMark {
    gp_Pnt2d at;
    std::string text;
    double height;
    bool opening = false;
    bool room = false;
    bool beside = false;
    gp_Pnt2d lo, hi;
    // Lane sectab (例題H の 2 回目の比べ 申2): kept wholly within the box `lo`–`hi` (a room cut on a section: from its
    // floor to its ceiling, across its plan): looked for clear inside it only, and left at `at` (inside) when nothing in
    // it is clear, never moved onto another storey or over the roof.
    bool within = false;
    // Lane drawfix (handson-pre 17): with `within`, looked for near `at` only (not over the whole box, finely), then the
    // margin's column with its leader as other words with no place: a section's 「CH=」, placed after the rooms' names,
    // from the place SectionRooms.cpp found clear (the fine search over every room took the drawing set hours).
    bool nearOnly = false;
    // Lane look3 (docs/lanes/look3.md): an elevation's material (外壁・屋根・サッシ and the outer wall's fire construction):
    // written off the building (whose box is `lo`-`hi`), by whichever of the places it is seen at (`at` or one of
    // `seenAt`) gives a leader that crosses no other leader and no word, the shortest over the fewest lines.
    bool material = false;
    std::vector<gp_Pnt2d> seenAt;
    // Lane sheeteyes2: the other places beside what the words name, tried in order when `at` is taken, before they are looked
    // for round about (a bearing wall's letter: along its own wall; beside a window it named the window).
    std::vector<gp_Pnt2d> others;
    // Lane drawreview6: other points of what the words name (a bearing wall's own length) its leader may end on.
    std::vector<gp_Pnt2d> alongIt;
    // Lane drawsmall3: the words said instead when they find no place close to their point (with the name of what they are of).
    std::string longer;
    // Lane drawsmall4: areas (view units) the named thing is not in (a site plan's roads): words that come to stand in one
    // say `longer` (a basin of the site named in the road).
    std::vector<std::vector<gp_Pnt2d>> notIn;
    bool offAreas = false;  // lane siteplan1: never written in one of `notIn` (the 配置図's words in the road and over the building)
    // Lane ceiling1: what its leader points at when the words are moved away from `at` (a fitting's centre); `at` when not set.
    std::optional<gp_Pnt2d> target;
    // Lane workfix1: with `room`, a 天井伏図's room too small for its words: led out from one of these points in the room by
    // the way that goes over the least of the other rooms (straight out of its outer wall), the shortest of those.
    std::vector<gp_Pnt2d> outFrom;
    // Lane drawpolish1: the point named is somewhere in an area (a paving, a room), not on a drawn line: the sheet check's
    // leader_off_target looks at the others.
    bool area = false;
    // Lane drawpolish3: a stair's 「上」「下」 on the construction set: on its own treads (`on`: two corners), which stop at the words.
    std::vector<gp_Pnt2d> on;
    // Lane drawpolish1: words first looked for at `at`, beside what they name; a leader, when they are moved, to the thing
    // itself (`on`), never to the place beside it.
    static BracingMark led(const gp_Pnt2d& at, const gp_Pnt2d& on, std::string text, double height) {
      BracingMark m{at, std::move(text), height};
      m.target = on;
      return m;
    }
  };
  std::vector<BracingMark> bracingMarks;
  // Lane hdraw: the words' heights the project chose (doc::textHeights), for the sheet's layout (mm on paper).
  double levelTextHeight = 2.5, levelValueHeight = 2.5, dimensionTextHeight = 2.5, noteTextHeight = 2.5;
  double markTextHeight = 2.5;  // lane draftfix2 (A-7): a mark's words (an opening's 符号, a basin's name)
  int leaderAngle = 45;  // the leaders' slant, degrees (doc::leaderAngle)
  struct RoomTag { std::size_t item; std::vector<gp_Pnt2d> outline; };
  std::vector<RoomTag> roomTags;  // room tags movable within their room on a bracing plan
  // docs/366 (A6-1): the rooms' floors (inner outlines) on a plan, so a room's name written outside its room is not
  // put on another room's floor.
  std::vector<std::vector<gp_Pnt2d>> roomAreas;
  // A2-2 (docs/lanes/drawsmall.md): the air's way on a plan (空気の流れ), a straight arrow across each room of the
  // ventilation path table's ways, from where the air comes in (the supply vent, the undercut) to where it goes out
  // (the next undercut, the exhaust). Drawn and made movable when the sheet is laid out.
  struct Airflow {
    gp_Pnt2d a, b;
    std::string room;
    std::vector<gp_Pnt2d> outline;  // the room's; empty: not known
  };
  std::vector<Airflow> airflows;
  // docs/467 §5: a framing plan's own marks (a column's □ and ×), each its box: no member's words are written over one.
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> markBoxes;
  // docs/467 §5: a section's 基礎断熱 as drawn: a point in each band, for the leader that names it.
  std::vector<gp_Pnt2d> stemInsulationAt;
  double minU = 0, minV = 0, maxU = 0, maxV = 0;  // extent of the model's lines
  // Lane nobori6 (例題N C7): laid out as if its lines reached at least this box (u0, v0, u1, v1; view units): the sheets of
  // one plan read over one another (the split 小屋伏図) are framed alike, their grids where the other's are.
  std::optional<std::array<double, 4>> frameExtent;
  ViewSpec spec;
  int objects = 0;            // objects drawn
  std::vector<std::string> notes;  // what was left out, with the reason
  std::vector<std::string> calculationNotes;  // provenance only; no wall-quantity verdict on a geometry sheet
  std::set<int> hatchPatterns;  // docs/326: the cut layers' hatching drawn (1 single lines: boards, 2 crossed: timber)
  std::set<std::string> symbols;  // docs/327: marks drawn that the legend explains ("through_column")
  // Lane symscale: a mark's size on paper (mm) where it is not one fixed size, for its legend sample to be the same:
  // "through_ring" the 通し柱's large ring's radius (detail::throughRingRadius).
  std::map<std::string, double> symbolSizes;
  // docs/333: boxes (lower left, upper right; model units) kept clear of lines, as a mark drawn on white: the sheet
  // breaks the lines (grids, walls, cut lines) that run into them (a column's numbered square on a bracing plan).
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> blanks;
  std::optional<gp_Dir2d> trueNorth;
  std::optional<Table> siteGroundTable;
  // Lane drawmarks (§12): a key plan (キープラン) for a drawing that is a part of a larger one (a framing plan in 区画):
  // paper mm, its top right corner at (0, 0). The layout puts it in the drawing area's top right corner (left of the north
  // mark) and keeps the drawing out of its width.
  std::vector<Item> keyPlan;
  // Lane draftfix (docs/lanes/draftfix.md, 製図レビュー A-3〜A-5): a floor plan (平面図: not a framing, bracing, insulation
  // or pile plan), laid out with the three tiers of dimensions on each side (openings, grid spans, whole) and its grid
  // lines kept to the building; and the openings in its outer walls (their edges along the wall, view units, and the way
  // out of the wall), for the openings' tier.
  bool floorPlan = false;
  struct WallOpening {
    gp_Pnt2d a, b;
    gp_Vec2d out;
    bool outKnown = false;  // lane persona3a (K-14): `out` read from the storey's own rooms (the layout keeps it)
  };
  std::vector<WallOpening> outerOpenings;
  // Lane sheets3 (製図レビュー3 N-8): a diagram with no scale (系統図・結線図: the connections, not the places): its caption
  // reads 「縮尺なし」 and the title block's 縮尺 「—」 (they read S=1:100 / 1:100). Last, as DrawKeys.h binds the members.
  bool notToScale = false;
  // Lane partshape1: a part of it is drawn larger beside the whole, at this scale (5: 1:5): said with the drawing's own. 0: none.
  double secondScale = 0.0;
  std::vector<std::string> leftOutWords = {};  // lane oneanswer1: as Table's
  std::vector<std::string> asideNotes = {};    // lane plainelev1: as Table's
};

// The view of the visible model. Heavy for large models (hidden lines):
// call once and lay it out again for other scales or papers.
Result<View> makeView(const doc::Document& document, const ViewSpec& spec);
// Lane f6: the views of one run of drawings kept, to be given again when the same drawings are asked for in the same
// order of the same model (the drawing set made again after a word was moved by hand: only the papers are laid out
// again, the hidden lines are not computed again). While a ViewReplay is alive on a thread, makeView on that thread
// gives the n-th view it is asked for as it was made the last time under the same `key` (checked by the view's title,
// kind, scales and framing preset; from the first that differs on, views are made anew), and keeps what it makes.
// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): kept by what they are made of, not by their order: a view is given
// again when its whole spec is the same and the model is (`key` names the model and its settings; `document`: the
// document the views are of, a view of another document is made as ever). When the model changed, the views are made
// again, but of each the heavy parts are given again where what they are made of is the same: the hidden lines (the
// same bodies before the viewer), each body's cut and the part of it kept; and a paper laid out of the same view,
// tables and sheet spec (layoutSheetWithTables, layoutSheet) is the one laid out before. A plan asked for with cut
// marks is the plan made without them with the marks put on it.
struct ViewCache;
std::shared_ptr<ViewCache> newViewCache();
class ViewReplay {
 public:
  ViewReplay(std::shared_ptr<ViewCache> cache, const std::string& key, const doc::Document* document = nullptr);
  ~ViewReplay();
  ViewReplay(const ViewReplay&) = delete;
  ViewReplay& operator=(const ViewReplay&) = delete;

 private:
  std::shared_ptr<void> use_;
};
// How much was made and how much was given again through a cache since it was made (tests, the lanes' records).
struct DrawingsKept {
  int viewsMade = 0, viewsKept = 0;
  int hiddenLinesMade = 0, hiddenLinesKept = 0;
  int cutsMade = 0, cutsKept = 0;
  int papersMade = 0, papersKept = 0;
};
DrawingsKept drawingsKept(const ViewCache& cache);
// Lane perfdrawings3 (docs/lanes/perfdrawings3.md): the views that will be asked for, made now with their hidden lines (the
// heavy part of makeView) worked out at once, and kept: makeView, asked for them after, gives them as kept. Only while a
// ViewReplay of `document` is alive on this thread (where they are kept). The views are made one at a time, in the order
// given, as makeView makes them (each on a thread of its own, while this one waits; never two at once), but each hands its
// hidden lines to a worker process (sbr_cli --hlr-worker) and the next starts meanwhile: several are worked out at once.
// A job's bodies go to the worker as bytes and are read back from the same bytes in either process, so the lines are
// every bit those of the view made alone. Gives how many hidden lines were worked out. Nothing is done (each view is made
// when asked for, one after another, as before) with drawingThreads() 1 or no worker program.
int prepareHiddenLines(const doc::Document& document, const std::vector<ViewSpec>& specs);
// Lane perf7 (docs/lanes/perf7.md): views each of a document of its own (a part of the model: the 展開図's looks), made as
// makeView makes them, in the order given, their hidden lines at once as prepareHiddenLines does (under the same conditions;
// else one after another). The documents must stay as they are while this runs.
std::vector<Result<View>> makeViews(const std::vector<std::pair<const doc::Document*, ViewSpec>>& asked);
// How many at once: set (setDrawingThreads, 0: not set), else the environment's SBR_DRAWING_THREADS, else the cores less
// one (at most 16). 1: one after another (no worker is started). The workers: this less one.
int drawingThreads();
void setDrawingThreads(int threads);
// The program run for the hidden lines in processes of their own (`<it> --hlr-worker`): set here ("" : none), else the
// environment's SBR_HLR_WORKER, else sbr_cli beside the running program. OCCT's hidden line removal cannot be run on two
// threads of one process at once and give the same lines (docs/lanes/perfdrawings3.md §2): processes share nothing.
void setHiddenLineWorker(const std::string& path);
// The worker's side: the job in file `in` worked out, its lines written to `out` (0: written; sbr_cli --hlr-job in out).
int runHiddenLineJob(const std::string& in, const std::string& out);
// The worker kept running (sbr_cli --hlr-worker): jobs read as `in<TAB>out` lines, each answered "SBRHLR <code>".
int runHiddenLineWorkerLoop();
// docs/334: a device's symbol as the MLIT manual's plan legend draws it, centred at `at`, its air going along
// `airflow` (unit; ignored by the kinds without), `unit` the length of 1 mm on paper in the coordinates of `at`.
std::vector<Item> deviceSymbol(const std::string& kind, const gp_Pnt2d& at, const gp_Vec2d& airflow, double unit);
// A2-2 (docs/lanes/drawsmall.md): the 空気の流れ arrow as 豊中市's シックハウス平面図記載例 draws it: a straight thin line
// with a filled head at `to` (2.5 mm long on paper), `unit` the length of 1 mm on paper. The line first, then the head.
std::vector<Item> airflowArrow(const gp_Pnt2d& from, const gp_Pnt2d& to, double unit);
// A6-2 (docs/lanes/drawsmall.md): the 断熱ライン from the insulation marks' pieces (view units), each with the object
// it belongs to: the pieces of one object on one line made one (an opening's gap closed: the line goes on across it),
// then the ends within `reach` of another line taken to where the two lines meet (a corner, the wall's top to the
// roof's) or, when they do not, joined straight; the result as polylines, unbroken where they meet end to end.
struct InsulationPiece {
  gp_Pnt2d a, b;
  std::string owner;
};
std::vector<std::vector<gp_Pnt2d>> insulationLines(const std::vector<InsulationPiece>& pieces, double reach);

struct TitleBlock {
  std::string project;  // 工事名
  std::string drawing;  // 図面名
  std::string number;   // 図番
  std::string author;   // 作成者
  std::string date;     // 日付 (e.g. 2026-11-02)
};

// Lane f6 (docs/lanes/f6.md): what the person changed of a word by hand besides its place: where its lines break
// (`text`: the same words with line feeds, empty: as written), its bent leader's angle (0: the project's), the end of
// the words the leader comes out of (0: the nearer, 1: left, 2: right), whether it has a leader (0: as the drawing
// decides, 1: yes, 2: no), and for a drawing on a shared sheet its place in the row (0: as made).
struct LabelEdit {
  std::string text;
  int angle = 0, side = 0, leader = 0, order = 0;
};

struct SheetSpec {
  double scale = 100.0;       // 1:scale
  std::string paper = "auto";  // "auto", "A4", "A3", "A2", "A1" (landscape)
  bool frame = true;          // frame and title block
  TitleBlock title;
  bool north = true;          // north mark on plans
  bool compactDiagram = false;  // embedded plan: north beside the drawing and a graphic scale
  // Lane submitset (模擬審査 S-6): a sheet of the application set (提出用): the framing plans' 「概略検討用」 stamp left off.
  bool forSubmission = false;
  // docs/365 (U4): words moved by hand: labelKey -> offset from the point they name, in paper mm.
  std::map<std::string, gp_Vec2d> labelPlacements;
  std::map<std::string, LabelEdit> labelEdits;  // lane f6
};

struct Sheet {
  std::vector<Item> items;  // sheet coordinates (real mm, paper's lower left at 0, 0)
  double scale = 100.0;
  std::string paper;        // "A3", ...
  double paperWidth = 420.0, paperHeight = 297.0;  // mm on paper
  std::string title;        // the drawing's name
  std::vector<std::string> notes;  // e.g. "does not fit A1 at 1:50"
  bool overflows = false;          // docs/378: the drawing or tables run off the frame of the paper asked for
  std::set<int> hatchPatterns;     // docs/326: as the view's, for the legend of a sheet the drawing is put on
  std::set<std::string> symbols;   // docs/327: as the view's
  std::map<std::string, double> symbolSizes;  // lane symscale: as the view's
  bool notToScale = false;         // lane sheets3 (N-8): as the view's (the list's 縮尺 「縮尺なし」)
  double secondScale = 0.0;        // lane partshape1: as the view's
  std::vector<std::string> leftOutWords = {};  // lane oneanswer1: as the view's and its tables'
  std::vector<std::string> asideNotes = {};    // lane plainelev1: the same
};

// The table on the smallest paper A4..A1 that holds it (or the paper asked for), in the frame
// with the title block, at the top left of the drawing area. Sheet units are real mm at
// spec.scale like a view's (so the writers treat it the same); text 3 mm on paper.
Result<Sheet> tableSheet(const Table& table, const SheetSpec& spec);
// Lane drawpolish3: small tables one under another on one sheet, each with its own heading; the sheet by their names.
Result<Sheet> tablesSheet(const std::vector<Table>& tables, const SheetSpec& spec);

// docs/378 (A8-9): the table as pages that each fit spec.paper (a fixed paper such as "A3"): its notes wrapped, its
// columns in groups after the first column (repeated on each) when it is too wide, its rows in runs when it is too
// tall; the titles "（1/3）" ... when there is more than one page, the notes on the last. "auto": the table as it is.
// Lane readfix: too wide, its long cells are broken into lines first (its rows whole on one sheet), and only when that
// takes more sheets or leaves columns too narrow to read are the columns split.
std::vector<Table> fitTable(const Table& table, const SheetSpec& spec);
// Lane refbuild1: a long, narrow table (部材符号表) in columns side by side: the columns of each sheet (tablesSheet draws the
// continued columns of one table next to each other), the first titled with the sheet's number, the others 「（つづき）」.
// Empty when two columns do not fit the paper's width, or it takes no fewer sheets than fitTable's `pages`.
std::vector<std::vector<Table>> fitTableColumns(const Table& given, const SheetSpec& spec, std::size_t pages);

// The paper the view fits at that scale ("auto": the smallest A4..A1 that
// holds it with the title block, else A1 with a note).
Result<Sheet> layoutSheet(const View& view, const SheetSpec& spec);

// The view with tables beside it on one sheet (docs/130): the drawing (its caption, grids,
// levels; a plan's north mark at its top right) at the top left of the frame, the tables one
// under another to its right, or under the drawing when that takes a smaller paper. The paper:
// the smallest A4..A1 that holds both ("auto"), else the one asked for (with a note when they
// run off). No tables: as layoutSheet.
Result<Sheet> layoutSheetWithTables(const View& view, const std::vector<Table>& tables, const SheetSpec& spec);

// docs/306: several drawings on one sheet, as submitted sets put the storeys' plans, or the elevations
// and sections, side by side. `drawings`: each laid out on its own without a frame (layoutSheet with
// frame false: its caption, levels and grids), all at spec.scale. They go in rows, left to right, on the
// smallest paper A4..A1 that holds them ("auto"; else the one asked for, with a note when they run off),
// in the frame with the title block and the legend of the lines used.
// spec.north: a north mark (trueNorth, else up) at the top right of the frame.
// Lane look3: `notes`: the drawings' notes, numbered together above them (two elevations on one sheet).
Result<Sheet> combineSheets(const std::vector<Sheet>& drawings, const SheetSpec& spec,
                            const std::optional<gp_Dir2d>& trueNorth = std::nullopt, const std::vector<std::string>& notes = {});

// Lane f6: a sheet made outside these functions (the cover, a sheet drawn item by item): its words given keys (kind
// cell, by their count among the same words of `title`), moved and broken as the person did, and marked by hand. A
// sheet these functions made is left as it is (its words have their keys).
void finishSheetByHand(Sheet& sheet, const std::string& title, const SheetSpec& spec);

// Lane readfix: a sheet's words, those on several lines (labelLine: a table's long cell, words broken by hand) as one
// again, at the point they were put about: what reads a sheet's statements reads them whole, not a line of them.
std::vector<Item> wholeWords(const Sheet& sheet);

// Writers. DXF: R12 (AC1009), real size, layers per pen, Japanese text in
// Shift_JIS ($DWGCODEPAGE ANSI_932) as Jw_cad and AutoCAD read it. JWW:
// Jw_cad's own format (version 6.00 data), real size with the scale on the
// layer group, pens as Jw line colours / types, layers per pen.
Status writeDxf(const Sheet& sheet, const std::string& path);
Status writeJww(const Sheet& sheet, const std::string& path);
// Lane dxffix1: the characters of the sheets' words that neither file can hold (written 「〓」), once each: a rare kanji of
// a name, to tell the person. Empty: every word is written so it can be read.
std::vector<std::string> charactersNotWritten(const std::vector<Sheet>& sheets);
// LayOut (docs/185): the sheets as the pages of one document (named `names`, else the sheets'
// titles), lines, arcs, fills and text on paper with the pens' widths and line types, through
// the LayOut part of the SketchUp SDK (loaded when needed; without it: refused, nothing written).
// One page size for the document: the largest paper of the sheets.
bool layoutAvailable(std::string* why = nullptr);
Status writeLayout(const std::vector<Sheet>& sheets, const std::vector<std::string>& names, const std::string& path);
// The pages of a LayOut file (to check what was written).
Result<int> layoutPageCount(const std::string& path);
// A LayOut file printed to PDF by LayOut itself (to look at what was written).
Status layoutToPdf(const std::string& layout, const std::string& pdf);

// Line weights on paper (mm) and dash patterns (paper mm, on / off, empty:
// solid) per pen, shared by every writer.
double penWidth(Pen pen);
// Lane drawsmall3: the 耐力壁配置図's walls (mm on paper): twice each other, and neither like a grid line (0.13).
constexpr double kGeneralWallWidth = 0.35, kBearingWallWidth = 0.7;
std::vector<double> penDashes(Pen pen);

}  // namespace sbr::draw
