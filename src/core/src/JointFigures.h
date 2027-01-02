// Lane jointdraw1 (docs/lanes/jointdraw1.md): the figures of the 構造詳細図 of the timber frame's joints: every way the columns' ends
// are joined, the braces' ends, the sill's joint and anchor bolts, the beams' ends, with the hardware at its real size
// (HardwareShapes.h), laid out several to an A3 at 1:10 (what is small beside it at 1:5).
#pragma once

#include <array>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/WoodJointPlaces.h"
#include "sbr/doc/WoodJoints.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
struct JointFigureInput {
  double sillW = 120, sillD = 120, columnW = 120, beamW = 120, beamD = 240;
  bool sillKnown = false, columnKnown = false, beamKnown = false;
  nlohmann::json foundation;     // the inputs of the first strip or mat plan; null: none
  double packing = 20;
  std::string packingName = "基礎パッキン";
  AnchorSpec anchor;
  // the braces' ends: a figure for each section
  struct Brace {
    double thick = 0, wide = 0;  // 45, 90
    int count = 0;
    double run = 0, rise = 0;    // the most usual one's
    int alike = 0;               // so many of that run and rise
    // Lane structfix1: the column and the member at its foot (0: the frame's usual ones), and the other places' sizes.
    double columnW = 0, lowerW = 0, lowerD = 0;
    bool onSill = true;
    std::vector<std::string> sizes = {};
  };
  std::vector<Brace> braces;
  int bracePlates = 0;
  // the sill's joints and bolts
  int sillJoints = 0, anchorBolts = 0;
  bool boltsSunk = false;  // most of the sills' bolts have their nut in the sill (lane anchorseat1)
  double jointOffset = 150;
  std::string joints;            // 継手・仕口の構造方法, as given
  WoodJoints wood;               // lane stdspec3: the joints as they are cut, as given; what is not: the example that says so
  WoodJointKind sillKind, endKind, throughKind;
  // Lane jointsize1: the splices as they are cut at their places (WoodJointPlaces.h), a figure for each way; what is drawn is the most of its
  // places' own members, the others are told. sillCuts: empty while all the sills' are cut alike (the figure of `wood`).
  struct Splice {
    WoodJointPlace at;                // one of those drawn
    int count = 0;
    nlohmann::json foundation;        // under a sill's
    std::vector<std::string> lines;   // which members, the other sizes, where, by what
  };
  std::vector<Splice> sillCuts, beamCuts;
  std::vector<std::string> sillCutLines;  // of the one sill figure being drawn
  // the beams' ends: on a member (受け材), on a through column
  double girderW = 120, girderD = 240, endW = 120, endD = 240, throughW = 0;
  bool girderKnown = false;
  int endsOnBeams = 0, endsOnThrough = 0;
  // Lane structfix1: what is drawn is what is at the places (JointPlaces.h); the other places' sizes are told under the figure.
  double endThroughW = 0, endThroughD = 0;                     // the beams at the 通し柱 (0: endW, endD)
  double jointColumnW = 0, jointSillW = 0, jointSillD = 0;     // at the sill's joints (0: columnW, sillW, sillD)
  nlohmann::json jointFoundation;                              // (null: foundation)
  std::vector<std::string> endSizes, throughSizes, jointSizes;
  // A hold-down's foot where the foundation ends at the column (a corner): the stem and the sill go on to the right alone.
  bool footEnds = false;
  double footBolt = -200;        // the sill's M12 from the column's middle; 0: none near it
  // the roof's frame (小屋組): a count of 0: none in the model, no figure
  struct Member {
    double w = 0, d = 0;
    int count = 0;
  };
  Member rafter, eave, purlin, ridge, roofPost, roofBeam, cornerBrace;
  double roofSlope = 0;          // rise / run, the most usual rafters'
  int slopeAlike = 0;            // so many of that slope
  double cornerRun = 0;          // from the corner's middle to where the 火打梁's middle line meets the beam's
  // Lane structfix1: the sloping timbers on the level ones, as they are in the house: a figure for each (none: no such joint).
  struct Slope {
    std::string over, under;     // rafter, sloped_beam; eave_beam, purlin, ridge, rafter_hanger
    Member top, bearer;          // count: the places
    double slope = 0, sink = 0;  // rise / run; the bearer's top over the underside at its middle
    bool pair = false;           // another from the other side
    std::string joint, hardware; // 登り梁: as given
    std::vector<std::string> sizes = {};
  };
  std::vector<Slope> slopes;
  Member postUnder, postOver;    // what the 小屋束 stand on and carry (count 0: the usual ones)
  bool postRidge = false;
  std::vector<std::string> postSizes, cornerSizes;
  std::string rafterTie;         // 垂木と軒桁の留め付け, as given
  std::string cornerSpec;        // 床組・小屋ばり組, as given
  bool cornerSteel = false;      // ... a 鋼製 火打 (HB) in it
  int firstNotes = 7;            // the lines of notes over the first sheet: the more, the lower its figures
  // Lane jointsheet1: so much less high than reckoned (mm at 1:10), the first sheet and the others: until each holds on its A3 with its notes.
  double firstLess = 0, restLess = 0;
  double paper = 10;             // the scale: 10, and only where one figure alone is larger than a sheet a smaller one
  int standardNotes = 0;         // lane stdspec3: the lines, on each sheet, of where the joints' standard values are from
};
struct JointUse {
  std::string mark, name, abbreviation;  // 「(ち)」, 「20kN 引き寄せ金物」, 「HD-B20」; mark empty: the metal not decided
  std::string product;                   // as given (set_joint_products), or empty
  std::vector<std::string> feet, heads, upperFeet;  // the columns: on the sill, under a beam, on a beam
};
// Lane structfix1: a figure of the columns' ends, with what is at its own places.
struct ColumnEndPart {
  JointFigureInput in;
  JointUse use;                    // its places alone
  bool sill = false, whole = false;
  std::vector<std::string> sizes;  // the other places' sizes
};
// The hold-downs' feet at the corners, from above: the L of the foundation, the column, the metal and the bolts on both arms.
struct CornerFoot {
  JointFigureInput in;
  JointUse use;
  std::array<double, 2> bolt{};    // the sill's M12 on each arm from the column's middle; 0: none
  std::vector<std::string> sizes;
};
inline constexpr double kJointScale = 10.0, kDetailScale = 5.0;
// What an A3 holds at 1:10 beside its title and notes, mm.
// (the first of the columns' ends has more notes over it)
inline constexpr double kJointSheetWide = 3700, kJointSheetTall = 2050, kJointFirstTall = 1880;
inline double firstTall(const JointFigureInput& in) { return kJointFirstTall - 45.0 * (in.firstNotes > 7 ? in.firstNotes - 7 : 0) - 45.0 * in.standardNotes - in.firstLess; }
inline double sheetTall(const JointFigureInput& in, bool first = false) { return kJointSheetTall - 45.0 * in.standardNotes - (first ? in.firstLess : in.restLess); }
int holdDownBolts(const std::string& mark);  // (へ)…(ぬ): the M12 bolts of one; 0: not a hold-down
bool strapMark(const std::string& mark);     // (に)(ほ)
// `number`: the first figure's; on return the next one's.
std::vector<draw::View> columnEndFigures(const JointFigureInput& in, const std::vector<JointUse>& uses, int& number);
std::vector<draw::View> columnEndFigures(const JointFigureInput& in, const std::vector<ColumnEndPart>& parts, const std::vector<CornerFoot>& corners, int& number);
// The figures' order, and what each of them shows: the hold-down used most at the sills whole, then the feet, then the beams' ends.
std::vector<ColumnEndPart> columnEndParts(const JointFigureInput& in, const std::vector<JointUse>& uses);
std::vector<draw::View> memberEndFigures(const JointFigureInput& in, int& number);
std::vector<draw::View> roofFigures(const JointFigureInput& in, int& number);  // empty: no 小屋組
}  // namespace sbr::doc
