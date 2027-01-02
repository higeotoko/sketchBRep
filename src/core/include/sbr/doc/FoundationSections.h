#pragma once
// Lane rebardraw1 (docs/lanes/rebardraw1.md): the bars of a foundation's stem cut across, each where it lies: the 縦筋 on the outer
// side of the 主筋 and touching it, its hook round the top one, its foot bent in the base; the base's bars crossing and touching,
// their ends turned into the stem. A pure function of the sizes and the rebar given (FoundationRebar.h), so it is measured by
// tests. A length not given (曲げの内法・余長・定着・かぶり) is only drawn: it is in `unset`, and no figure is made of it.

#include <cstddef>
#include <string>
#include <vector>

#include <gp_Pnt2d.hxx>
#include <nlohmann/json_fwd.hpp>

#include "sbr/draw/Drawing.h"
#include "sbr/draw/RebarShapes.h"

namespace sbr::doc {

struct StemPiece {
  bool mat = true;
  double at = 0;                    // the stem's middle on the drawing
  double stem = 150, top = 0, base = -400;  // its width; its top; the slab's (footing's) top
  double thick = 150;               // the slab's (footing's) thickness
  double ribWidth = 0, ribDepth = 0;  // mat: the part under the slab
  double footing = 450;             // strip: its width
  double left = 0, right = 900;     // mat: the slab shown on each side of `at`; left 0: the outer stem, no slab on its left
  bool outer() const { return left <= 0; }
  double foot() const { return base - thick - (mat && ribDepth > 0 ? ribDepth : 0); }
  // How far the concrete goes to the left and the right at its widest, a mat's broken-off slab not counted.
  double reach() const;
};

// The concrete's outline (closed) and its edges where it goes on (broken off), by their first point.
std::vector<gp_Pnt2d> stemConcrete(const StemPiece& piece, std::vector<std::size_t>* open = nullptr);

struct StemBar {
  std::string role;  // top, bottom, web, vertical, slab, slab_across, footing, footing_edge
  draw::BarShape shape;
};
struct StemBars {
  std::vector<StemBar> bars;        // what is in front first
  std::vector<std::string> unset;   // 未入力 (かぶり・定着・曲げの内法・余長), as named on the sheet
  std::vector<std::string> check;   // 要確認: what does not go in as given (not drawn, or drawn short)
  double coverStem = 40, coverBase = 60;  // as drawn
  bool coverStemGiven = false, coverBaseGiven = false;
  const StemBar* find(const std::string& role) const;
};
// None when no rebar is given.
StemBars stemBars(const StemPiece& piece, const nlohmann::json& rebar, bool ribs = true);

// Whether two bars run through each other: two seen from the side lie one behind the other, one cut across is in the way.
bool barsClash(const draw::BarShape& a, const draw::BarShape& b);

// A detail drawn from such bars, with what it was drawn from: the concrete's outline, the edges it goes on over, the bars.
struct BarDetail {
  draw::View view;
  std::vector<gp_Pnt2d> concrete;
  std::vector<std::size_t> open;
  std::vector<StemBar> bars;
  std::vector<gp_Pnt2d> hole;       // an opening in it (人通口); empty: none
};
// The bars that are out of the concrete, in its opening, or cut across and run through by another; empty: none (for the tests).
std::vector<std::string> barFaults(const BarDetail& detail);

}  // namespace sbr::doc
