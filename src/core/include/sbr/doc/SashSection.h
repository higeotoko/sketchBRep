#pragma once

// Lane sashshape1 (docs/lanes/sashshape1.md): the section of a sash as its real parts: the frame's and the leaves' hollow
// extrusions (head, sill, jambs, stiles, meeting stiles), the beads, the panes with their spacers and gaskets. The one place
// both the detail drawings and the 3D take it from, so the two cannot say different things.
//
// A chosen product has its maker's section, when this PC has it (sashSectionsFolder: outlines taken from the maker's CAD are
// not in the repository nor in the distribution, see the lane's document); else, and without a product, the program's own
// 「標準の半外付サッシ」 (drawn for this program; only the outer sizes are the usual published ones: the frame 103 deep with its
// nailing fin 52 from the room's face, W = w + 40, H = h + 70).
//
// Coordinates (a, d), mm. a: along the opening, from the frame's low end (Upright: the sill, going up; Level: the left end as
// seen from the room, going right), 0 to `span`; what is outside the frame's outline (the fin) is below 0 or over `span`.
// d: from the frame's room-side face to the outside, 0 to `depth`. An extrusion is never stretched: its distance from its own
// end is kept, and only the panes grow with the opening.

#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt2d.hxx>

namespace sbr::doc {

enum class SashWay { Fixed, Sliding, Casement /*縦すべり出し*/, Awning /*横すべり出し*/, Hung /*上げ下げ*/, GlassDoor /*テラスドア・勝手口ドア*/, EntranceDoor };
enum class SashRole { Frame, Leaf, Bead, Glass, Spacer, Gasket, Trim /*額縁*/, Other };
enum class SashSide { Low, High, Middle };
enum class SashMaterial { Aluminium, Resin, Glass, Rubber, Steel, Foam, Timber, Unknown };

struct SashProfile {
  SashRole role = SashRole::Frame;
  SashSide side = SashSide::Low;  // which end's (Middle: a meeting stile or rail; the panes: Middle)
  int leaf = -1;                  // the leaf's number, 0 the outer track's; -1: the frame's, or not known
  SashMaterial material = SashMaterial::Unknown;
  std::vector<gp_Pnt2d> outline;  // (a, d), closed
  std::vector<std::vector<gp_Pnt2d>> holes;
  double wall() const;  // its mean thickness (twice the area over the length round it): a thin wall is drawn filled
};

struct SashSection {
  bool upright = true;  // 縦断面; false: 横断面
  double span = 0;      // H or W, the frame's outline
  double depth = 103, fin = 52;       // 見込み; the fin's back from the room's face
  double insetLow = 40, insetHigh = 30;  // the faces of the 額縁 from the frame's two ends
  std::vector<SashProfile> profiles;
  bool maker = false;   // from the maker's section of the product
  std::string source;   // the maker's drawing's number; empty for the standard one
};

// Lane sashshape2 (docs/lanes/sashshape2.md): the leaves in one frame other than the usual ones of their way.
enum class SashSet {
  Usual,    // one hung leaf; the two of a 引違い
  Pair,     // 両開き・親子: two hung leaves that meet with no post between
  Halves,   // 片引き: half of it fixed, the other half slides behind it (in the room's track)
  Folding,  // 折れ戸: hung leaves folding against each other, guided in the head and the sill
  // Lane sashshape3 (docs/lanes/sashshape3.md)
  Parting,  // 両引き: a fixed one at each jamb in the outer track, the two between them part in the room's and slide behind them
  Triple,   // 3枚引き: three leaves in three tracks, the right one as seen from the room the nearest (`active` Middle: 3枚引違い); to one
            // side: the outermost at that jamb is fixed, the other two slide behind it
  Pocket,   // 引込み戸: one leaf in the room's track, drawn through a slot of the jamb into the wall
};
struct SashAsk {
  SashWay way = SashWay::Sliding;
  double W = 0, H = 0;          // the frame's outline
  bool toFloor = false;         // テラス・ドア: no 額縁 at the foot, the sill's top at the frame's low end
  double sunk = 0;              // at a floor: how much more of the maker's H is the sill let in under it (EW's テラス: 40); not in H
  std::string family, frame, use;  // the catalog's (family id, 「ブリッジ枠」, 「マド」/「テラス」); empty: no product
  std::vector<double> panes{3, 3}, gaps{16};  // the glass, from the outside
  SashSet set = SashSet::Usual;
  bool inward = false;          // hung leaves that open into the room
  double meet = 0;              // Pair: where the two meet, from the left end as seen from the room (0: in the middle)
  SashSide active = SashSide::High;  // Pair: the leaf that opens first, with the grip; Halves, Triple, Pocket: the end the sliding one shuts at;
                                     // Folding: the jamb they gather at (Middle: half of them at each)
  int folds = 2;                // Folding: how many leaves
  double transom = 0;           // 欄間: from the frame's upper end down to the top of the bar (無目) under a fixed light; 0: none
  double rakeLow = 0, rakeHigh = 0;  // lane sashshape3: how far the top falls from H at the left and at the right end as seen from the room (FIX only)
  bool raked() const { return rakeLow > 0 || rakeHigh > 0; }
  double depth = 0;             // lane sashshape3: 枠の見込み as a person gave it, all of the frame; 0: the usual. Not with a product
};

// The section of what is asked; the maker's when there is one, else the standard one. `makers` false: always the standard one.
// base520: `makers` only for the 1:5 detail. The model keeps to the standard shape: with the makers' walls of 1.3 mm example H took 15 s
// instead of 6 to be made, and nothing of it is seen in the model or at 1:50.
SashSection sashSection(const SashAsk& ask, bool upright, bool makers = true);
// Lane sashshape2. The leaf's number of the fixed light over a 無目.
constexpr int kSashLight = 8;
// The level section through that light (the frame's ends and the light); empty when there is none.
SashSection sashLightSection(const SashAsk& ask);
// The bar (無目) in the upright section, from its lower to its upper seen edge.
struct SashBar {
  double low = 0, high = 0;
};
std::optional<SashBar> sashBar(const SashAsk& ask);
// The hung leaves from the left end (as seen from the room): their two edges, the edge the hinge is at, on which face its pins
// are, and the middle of the grip (below 0: none on it). `hingeLow`: of a single leaf.
struct SashLeafPlace {
  int leaf = 0;
  double lo = 0, hi = 0;
  SashSide hinge = SashSide::Low;
  bool pinsAtRoom = false;
  double grip = -1;
};
std::vector<SashLeafPlace> sashLeaves(const SashAsk& ask, bool hingeLow = true);
// Lane sashshape3: the sliding leaves from the left end as seen from the room: their two edges, their track (0: the outermost), whether
// they slide. (Of an ask whose way is Sliding; a product's own section may have them a little elsewhere.)
struct SashSlide {
  int leaf = 0;
  double lo = 0, hi = 0;
  int track = 0;
  bool slides = true;
};
std::vector<SashSlide> sashSlides(const SashAsk& ask);
// The standard section's depth, and how deep in it from the room's face the back of its fin is.
double sashDepth(const SashAsk& ask);
double sashFin(const SashAsk& ask);
// The two faces of the leaf of a 引込み戸, from the frame's room face: the place in the wall it needs.
std::pair<double, double> sashPocket(const SashAsk& ask);
// Where two leaves meet in the level section.
std::vector<double> sashMeets(const SashAsk& ask);
// How many leaves a 折れ戸 so wide has: no leaf wider than 1 m, by twos (`both`: at each jamb). The program's own rule.
int sashFolds(double width, bool both);
// Whether there is room for the leaves and the light asked for.
bool sashFits(const SashAsk& ask);
std::string sashWhyNot(const SashAsk& ask);  // lane sashshape3: why there is none, in a person's words; empty: there is
// The leaves of a fitting of the model (its JSON) in `ask`, whose way, W and H are set. `side`, `head`: the opening's edges inside the
// frame's outline; `fromOutside`: the opening is cut from the outer face (its left and right are said from there). Returns
// whether a single leaf hangs at the left as seen from the room.
bool sashSetOf(SashAsk& ask, const std::string& fitting, double side, double head, bool fromOutside);
// The 額縁 at both ends (no foot board at a floor), from the frame's room face `into` the room, `thick` thick: more profiles.
std::vector<SashProfile> sashTrim(const SashSection& section, bool toFloor, double into, double thick);

// Where the makers' sections are read from on this PC: SBR_SASH_SECTIONS_DIR (「none」: nowhere, the tests), else
// %LOCALAPPDATA%\SketchBRep\sash-sections, put there by tools/sash/install_sash_sections.py. Empty: none.
std::string sashSectionsFolder();

// The way a fitting of the model opens. `type`, `pivot`: the fitting's; `way`: the catalog's words (「上げ下げ」 …).
SashWay sashWayOf(const std::string& type, const std::string& pivot, const std::string& way, bool door, bool glazed);
// A door's grip, its middle from the end of the frame's outline (the 3D and the drawings alike); from the leaf's edge 16 less.
constexpr double sashGripInset(SashWay way) { return way == SashWay::EntranceDoor ? 74.0 : 52.0; }
// 「網6.8+12+3 Low-E …」 → {6.8, 3}, {12}; false when it says none.
bool sashGlassOf(const std::string& words, std::vector<double>& panes, std::vector<double>& gaps);
}  // namespace sbr::doc
