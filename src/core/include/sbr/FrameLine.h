#pragma once

#include <string>
#include <utility>
#include <vector>

#include <Bnd_Box.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Document.h"

// Lane outerface1 (docs/lanes/outerface1.md): a timber of the frame whose outer face is set to the columns' (inputs.outer_beams
// column_face) stands some mm beside the grid line it belongs to, told by its member_anchor_side "across,up" in its own axes.
namespace sbr::construction {
// Its box as if it stood on that line: for what is worked out by the lines of the plan (spans, N values, marks, names of places).
// Of anything else, the box as it is.
gp_Trsf toLine(const doc::Document& document, const doc::Object& object);  // the move back to it (none: the identity)
Bnd_Box lineBounds(const doc::Document& document, const doc::Object& object);

// Lane outerface2: a timber set to the columns' outer faces stands so much further into the house. Those that `body` (in the world)
// was clear of on their lines and is in the way of now: where they are, and how deep they are in it (mm, the less of the two ways in
// plan). One it was in the way of already is not here: that is another matter, told as it was.
struct TimberIn {
  std::string id, kind;
  TopoDS_Shape shape;
  double deep = 0;
  std::vector<std::pair<gp_Pnt, double>> parts;  // lane codereview19: each place it is in the body: its middle, how deep there
};
bool anyOuterTimber(const doc::Document& document);
std::vector<TimberIn> outerTimbersIn(const doc::Document& document, const TopoDS_Shape& body);
TopoDS_Shape withoutTimbers(const TopoDS_Shape& body, const std::vector<TimberIn>& timbers);  // cut at their faces; null: it could not be
std::string timbersText(const std::vector<TimberIn>& timbers);                                // to tell whether they are the same as before
}  // namespace sbr::construction
