// Lane partshape1 (docs/lanes/partshape1.md): the parts of a wall, a floor and a roof as the things they are, each drawn from its own
// sizes on a section's ink (SectionInk.h: what is drawn first is in front): a siding board with its shiplap, its clips and starter, the
// 通気胴縁 behind it, the 透湿防水シート over the bent 土台水切り, a sealant on its backer, boards, a 巾木, a floor's finish with its
// tongue. The one place for the 部分詳細図 of the foot, the eave, the verge and the openings (their lanes ask for the sizes here).
//
// A size with a public source is in `standard` with where it was read (partSources); the rest is a usual shape: it is drawn, and no
// number of it is written on a sheet. No picture of a source is copied. `out` is the way out of the wall along u: -1 (the outside on
// the left) or +1; a part on the wall's outside is given by its inner face and goes out from there.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "SectionInk.h"

namespace sbr::draw::parts {

// Sizes read in public texts (mm). `standard` ones a project has not said otherwise.
namespace standard {
inline constexpr double kFootGap = 12.0;       // 外壁の下端と土台水切りの間 10〜15 (公共建築木造工事標準仕様書 令和7年版 10.8.2 (ｱ)(b)・20.3.2 (3)(ｳ))
inline constexpr double kSheetOverDrip = 15.0;  // 透湿防水シートの下端: 水切り立上りの下端から 15 程度 (11.4.3 (ｶ))
inline constexpr double kSheetLap = 90.0;      // 上下の重ね 90 以上 (国総研資料 第779号・日本窯業外装材協会)
inline constexpr double kBattenDepth = 18.0, kBattenWidth = 45.0;  // 通気胴縁 厚 18・幅 45 以上 (10.8.1 (ｳ)(a))
inline constexpr double kDripOut = 12.0;       // 水切りの先と基礎の面 (国総研資料 第779号 No.26 参考図-5: 12 以上)
inline constexpr double kSidingWidth = 455.0;  // 横張りの働き幅 455 (20.3.2 (3)(ｳ)(b)①)
inline constexpr double kJointWidth = 10.0, kJointDepth = 5.0;  // シーリング 幅 10 程度・深さ 5 以上 (20.3.2 (3)(ｶ))
}  // namespace standard

// Horizontal boards of siding (横張り), clipped to the battens behind: from the lower edge z0 up to z1, a joint every `width`.
struct Siding {
  double inner = 0, thick = 16, z0 = 0, z1 = 1000;  // its inner face
  double out = -1;
  double width = standard::kSidingWidth;
  bool clips = true;   // 金具留め (15 and thicker); false: nailed
  bool starter = true;
};
struct SidingPlaces {
  gp_Pnt2d board, starter, clip;  // where a name points; the clip: only when `joint`
  bool joint = false;
};
SidingPlaces siding(SectionInk& ink, const Siding& s);
// A piece of the board alone, cut square (at an opening's edge, or along its length in a plan): its body's mark and outline.
void sidingPiece(SectionInk& ink, const Loop& loop, const std::vector<std::size_t>& open = {});

// The 土台水切り, one bent sheet: up behind the wall's sheet, out with a fall, down, its edge turned back.
struct SillFlashing {
  double inner = 0;                // the face it is fixed to
  double tip = -30;                // u of its drop's outer face
  double z = 0;                    // its shelf's height at the wall
  double low = -30;                // the lower edge of its drop
  double up = 60;                  // its upstand
  double out = -1;
};
struct FlashingPlaces {
  gp_Pnt2d drop, shelf, upstand;
  double shelfAt(double u) const { return shelf.Y() + (u - shelf.X()) * fall; }  // the shelf's height
  double fall = 0;
};
FlashingPlaces sillFlashing(SectionInk& ink, const SillFlashing& f);

// The wall's sheet on the face `u` from z0 up, lapped at `lap` (the upper one outside).
void wallSheet(SectionInk& ink, double u, double z0, double z1, double out, std::optional<double> lap);
void tape(SectionInk& ink, double u, double z0, double z1, double out);  // 防水テープ between two sheets, thin
void screw(SectionInk& ink, const gp_Pnt2d& head, double way, double length, double d = 3.8);  // level, its head's face at `head`
// A thing behind the cut seen beyond it: thin edges, the grain when a timber.
void beyond(SectionInk& ink, double u0, double z0, double u1, double z1, bool grain);
// A timber cut along its length (a joist, a girder that runs with the cut): its outline and its grain.
void timberAlong(SectionInk& ink, double u0, double z0, double u1, double z1, const std::vector<std::size_t>& open = {}, double width = 0.35);
void board(SectionInk& ink, double u0, double z0, double u1, double z1, const std::vector<std::size_t>& open = {});  // 石膏ボード and the like: its paper faces
// A layer of a wall by what its name says: a board, plywood, mortar, insulation, a cavity.
SectionInk::Material layerMark(const std::string& name);
bool isCavity(const std::string& name);   // 通気胴縁・空気層
bool isSiding(const std::string& name);
void skirting(SectionInk& ink, double face, double z, double height, double thick, double in);  // 巾木 on the inner face, `in` the way into the room
void finishFloor(SectionInk& ink, double u0, double u1, double top, double thick, bool boards, bool broken);
// A sealant between u0 and u1 (or upright: v0..v1 its depth from the face), its backer behind.
void sealant(SectionInk& ink, double u0, double z0, double u1, double z1, double depth, const gp_Vec2d& inward);

// ---- the roof's edge ----
// The upper face of what a roofing lies on: through `tip` (its lowest point), up into the house (+u). `s` along the slope, `n` off it.
struct RoofLine {
  gp_Pnt2d tip;
  double slope = 0.4;  // rise over run
  gp_Pnt2d at(double s, double n) const;
  double z(double u) const { return tip.Y() + (u - tip.X()) * slope; }
};
enum class Roofing { Slate, StandingSeam, Horizontal, Tile, Other };
Roofing roofingOf(const std::string& name);
// The covering from its tip to the plumb line `to`, each piece as it is: the slates two deep with their starter, a standing seam's
// sheet folded round the flashing with its seam behind, tiles hung on their battens. Returns its upper face off the line, and
// where a name points (`at` along it).
struct RoofingPlaces {
  gp_Pnt2d top;
  double thick = 0;
};
RoofingPlaces roofing(SectionInk& ink, const RoofLine& line, Roofing kind, double thick, double to, double named);
// 軒先水切り: on the boards, out over the fascia, down, its edge turned back. `under`: how far its drop goes under the boards' face.
gp_Pnt2d eaveFlashing(SectionInk& ink, const RoofLine& boards, double out, double drop);
// A 軒どい on the fascia's face `face` with its holder; `half`: 半丸, else 角. Its brim's top at `z`.
struct GutterPlaces {
  gp_Pnt2d trough, holder;
  double low = 0, out = 0;
};
GutterPlaces gutter(SectionInk& ink, double face, double z, double width, double height, bool half);
// けらば: a roof cut across its slope from its edge u0 in to `to`, on the boards' face z: the covering, and the bent sheet of the edge.
RoofingPlaces roofingAcross(SectionInk& ink, double u0, double z, Roofing kind, double thick, double to, double named);
gp_Pnt2d vergeFlashing(SectionInk& ink, double u0, double z, double out, double drop);
// A ventilating piece let into a level soffit between u0 and u1, its face at z.
gp_Pnt2d soffitVent(SectionInk& ink, double u0, double u1, double z, double thick);
// A body cut off at the plumb line u = `at` (it goes on there).
void bodyUpTo(SectionInk& ink, const Loop& loop, SectionInk::Material mark, double at, double width);

struct Source {
  std::string part, sizes, assumed, url, read;
};
const std::vector<Source>& partSources();

}  // namespace sbr::draw::parts
