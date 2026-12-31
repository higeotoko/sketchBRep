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

struct SashAsk {
  SashWay way = SashWay::Sliding;
  double W = 0, H = 0;          // the frame's outline
  bool toFloor = false;         // テラス・ドア: no 額縁 at the foot, the sill's top at the frame's low end
  double sunk = 0;              // at a floor: how much more of the maker's H is the sill let in under it (EW's テラス: 40); not in H
  std::string family, frame, use;  // the catalog's (family id, 「ブリッジ枠」, 「マド」/「テラス」); empty: no product
  std::vector<double> panes{3, 3}, gaps{16};  // the glass, from the outside
};

// The section of what is asked; the maker's when there is one, else the standard one. `makers` false: always the standard one.
SashSection sashSection(const SashAsk& ask, bool upright, bool makers = true);
// The 額縁 at both ends (no foot board at a floor), from the frame's room face `into` the room, `thick` thick: more profiles.
std::vector<SashProfile> sashTrim(const SashSection& section, bool toFloor, double into, double thick);

// Where the makers' sections are read from on this PC: SBR_SASH_SECTIONS_DIR (「none」: nowhere, the tests), else
// %LOCALAPPDATA%\SketchBRep\sash-sections, put there by tools/sash/install_sash_sections.py. Empty: none.
std::string sashSectionsFolder();

// The way a fitting of the model opens. `type`, `pivot`: the fitting's; `way`: the catalog's words (「上げ下げ」 …).
SashWay sashWayOf(const std::string& type, const std::string& pivot, const std::string& way, bool door, bool glazed);
// A door's grip, its middle from the end of the frame's outline (the 3D and the drawings alike).
constexpr double sashGripInset(SashWay way) { return way == SashWay::EntranceDoor ? 74.0 : 52.0; }
// 「網6.8+12+3 Low-E …」 → {6.8, 3}, {12}; false when it says none.
bool sashGlassOf(const std::string& words, std::vector<double>& panes, std::vector<double>& gaps);
}  // namespace sbr::doc
