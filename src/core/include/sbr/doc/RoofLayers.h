#pragma once
#include <optional>
#include <string>
#include <vector>

#include "sbr/RoofTypes.h"
#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;

// docs/lanes/rooflayers.md (A8-6): the build-up a roof was given from construction::roofTypes() (attribute "roof_type"),
// while its type name is still that build-up's; nullptr otherwise (no build-up chosen, or renamed / its own type).
const construction::RoofType* roofTypeOf(const Object& roof);

// docs/lanes/rooflayers.md (A3-4): a ceiling's insulation as a layer of its own, not inside the ceiling board.
// position "ceiling" (天井断熱): laid on the ceiling board, from its top up; "beam_top" (桁上断熱): on the boards laid on
// the 桁・梁, from the top of the 桁 up: the roof bearing over the ceiling (its 軒の高さ = the top of the walls / 桁, the
// lowest of those over it), or else the next level above the ceiling. The board on the 桁 (構造用合板等) is not given a
// thickness: the layer starts at the top of the 桁. Nothing when the ceiling has no insulation, or the top of the 桁
// cannot be found for 桁上断熱.
struct CeilingInsulationLayer {
  std::string position;     // "ceiling" / "beam_top"
  double ceilingTop = 0.0;  // z of the ceiling board's top
  double bottom = 0.0;      // z of the layer's underside
  double thickness = 0.0;   // the insulation's thickness
  std::string from;         // beam_top: "roof" (a roof's bearing height) / "level" (the next level up)
};
// The position given ("ceiling" when none was: the board top, as before), or "" when it has no insulation.
std::string ceilingInsulationPosition(const Object& ceiling);
std::optional<CeilingInsulationLayer> ceilingInsulationLayer(const Document& document, const Object& ceiling);

// The ceilings with insulation under a roof (in plan within its outline, below it): the envelope there is the ceiling
// (天井断熱・桁上断熱), so the roof itself needs none for the energy documents.
std::vector<ObjectId> insulatedCeilingsUnder(const Document& document, const Object& roof);
}  // namespace sbr::doc
