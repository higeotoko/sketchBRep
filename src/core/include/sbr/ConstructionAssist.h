#pragma once
#include <array>
#include <vector>

#include "sbr/doc/Document.h"

namespace sbr::construction {
// Read-only structural figures taken from the model's shape (docs/87), for the
// designer to check and then enter into the wall calculation:
//  - wind projected areas per storey and direction (the part up to FL + 1.35 m left out),
//  - floor-slab areas and plan extents per storey,
//  - column alignment (the share of upper posts with a post directly below) and the
//    posts standing on beams, with what they stand on,
//  - beam spans between the supports found under / at the ends of each beam, with
//    span / depth (judged only against a limit the caller gives with its basis).
// Geometry only: no loads, joints, sections or code compliance are assessed.
Result<std::string> structureAssist(const doc::Document& document, const std::string& options = "{}");

// Lane draw4 (製図レビュー 3 N-7): the outline of the shape the wind meets, as the 見付面積 estimate projects it (the same
// visible bodies and cells), between the heights lo and hi (model Z; hi infinite: to the top): the polygons (h, z) of each
// run of filled columns, h the model's Y for the wind along X (the YZ plane), its X for the wind along Y. A column is
// taken from lo to its highest filled cell in the band (an opening in a wall and the space under an eave counted with it:
// the outline of the elevation above the line, the safe side); its profile's corners kept within 1.5 cells (Douglas–Peucker), so the parts
// are the outline's straight runs. Empty when nothing is filled there.
std::vector<std::vector<std::array<double, 2>>> windOutlines(const doc::Document& document, bool windAlongX, double lo,
                                                             double hi, double cellMm = 25.0);
}  // namespace sbr::construction
