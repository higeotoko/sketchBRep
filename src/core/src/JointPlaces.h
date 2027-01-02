// Lane structfix1 (docs/lanes/structfix1.md): where the timber frame's joints are, and what meets there: the one place that says which
// column, beam, sill, foundation and rafter a figure of the 構造詳細図 is drawn with. Read from the model's own members at each
// joint, never by a role's most usual size.
#pragma once

#include <array>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace sbr::doc {
class Document;

struct TimberSize {
  double w = 0, d = 0;
  bool known() const { return w > 0 && d > 0; }
  bool operator==(const TimberSize& o) const { return w == o.w && d == o.d; }
  bool operator<(const TimberSize& o) const { return w != o.w ? w < o.w : d < o.d; }
  std::string words() const;  // 「120×240」
};

// A column's end: on the sill, under a beam, on a beam.
inline constexpr char kOtherColumn[] = "耐力壁の付かない柱";  // ColumnEndPlace::where of a column the N value is not asked of
struct ColumnEndPlace {
  enum class At { Sill, Under, Over };
  At at = At::Sill;
  std::string mark;   // the N value's 「(ち)」; empty: every column's end when no N value is known
  std::string where;  // 「1階 X1・Y1」
  double x = 0, y = 0;
  TimberSize column, member;  // member: the sill or the beam; not known: none is there
  bool through = false;       // a 通し柱
  int foundation = -1;        // JointPlaces::foundations
  // The foundation's stem from the column's middle: +X, +Y, -X, -Y; the nearest M12 of the sill along each (0: none within 600).
  std::array<bool, 4> stem{};
  std::array<double, 4> bolt{};
  bool corner() const { return foundation >= 0 && stem[0] != stem[2] && stem[1] != stem[3]; }
  bool ends() const { return foundation >= 0 && !(stem[0] && stem[2]) && !(stem[1] && stem[3]) && (stem[0] || stem[1] || stem[2] || stem[3]); }  // no straight run
};
// A 梁端金物: the beam it is at the end of, and what carries that.
struct BeamEndPlace {
  TimberSize beam, carrier;
  bool onThrough = false, cornerBrace = false, roofBrace = false;  // cornerBrace: a 火打梁's; roofBrace: one of the 小屋組
};
struct BraceFootPlace {
  TimberSize brace;  // the thickness first
  TimberSize column, member;
  bool onSill = false;
};
struct SillJointPlace {
  std::string joint;  // the mark (lane jointsize1)
  TimberSize sill, column;
  int foundation = -1;
};
// A 小屋束: what it stands on and what it carries.
struct RoofPostPlace {
  TimberSize post, under, over;
  bool ridge = false;  // it carries the 棟木
};
// A sloping timber on, or against, a level one.
struct SlopePlace {
  std::string over, under;  // kinds: rafter, sloped_beam; eave_beam, purlin, ridge, rafter_hanger, …
  TimberSize top, bearer;
  double slope = 0;  // rise / run
  double sink = 0;   // the bearer's top over the sloping one's underside, at the bearer's middle
  bool pair = false;        // another comes from the other side
  std::string joint, hardware;  // 登り梁: as given (eave_joint, ridge_joint)
};
struct JointPlaces {
  std::vector<ColumnEndPlace> columnEnds;
  std::vector<BeamEndPlace> beamEnds;
  std::vector<BraceFootPlace> braceFeet;
  std::vector<SillJointPlace> sillJoints;
  std::vector<SlopePlace> slopes;
  std::vector<RoofPostPlace> roofPosts;
  std::vector<std::pair<std::string, nlohmann::json>> foundations;  // the strips and mats: name, inputs
  int openColumns = 0;  // those with no N value
};
JointPlaces jointPlaces(const Document& document);  // kept by the document
}  // namespace sbr::doc
