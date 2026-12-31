#pragma once

#include <Bnd_Box.hxx>

#include "sbr/doc/Document.h"

// Lane outerface1 (docs/lanes/outerface1.md): a timber of the frame whose outer face is set to the columns' (inputs.outer_beams
// column_face) stands some mm beside the grid line it belongs to, told by its member_anchor_side "across,up" in its own axes.
namespace sbr::construction {
// Its box as if it stood on that line: for what is worked out by the lines of the plan (spans, N values, marks, names of places).
// Of anything else, the box as it is.
gp_Trsf toLine(const doc::Document& document, const doc::Object& object);  // the move back to it (none: the identity)
Bnd_Box lineBounds(const doc::Document& document, const doc::Object& object);
}  // namespace sbr::construction
