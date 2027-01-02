#pragma once
// Lane plainelev1 (docs/lanes/plainelev1.md): what a 矩計図 is read by: the layers of each part one under another beside it, from the
// outside in, on one leader; the eave's own parts (鼻隠し・軒樋・軒天) in the shapes of the usual detail (BuildingParts.h); and what is laid
// under the foundation. Sizes the model does not have are drawn and not written.
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Document.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc::detail {
// The lists down one side of the drawing: each is put at the height asked for, or under the one above it.
class LayerLists {
 public:
  LayerLists(draw::View& view, double x, double paper) : view_(view), x_(x), sp_(paper) {}
  void add(const gp_Pnt2d& at, std::string title, std::vector<std::string> lines);
  void draw();

 private:
  struct List {
    gp_Pnt2d at;
    std::string title;
    std::vector<std::string> lines;
  };
  std::vector<List> lists_;
  draw::View& view_;
  double x_, sp_;
};

// The layers of a body by their names and thicknesses, from the outside (from the top), its insulation in the layer it is in.
std::vector<std::string> layerLines(const Document& document, const Object& body);

// The eave's edge in a section whose outside is on the left (u grows into the house). `low`, `high`: the roof's two faces at its edge.
struct EaveEdge {
  double edge = 0, low = 0, high = 0, slope = 0;
  double wallFace = 0;                   // the outer wall's outer face
  std::optional<double> fasciaLow;       // the model has one: its foot
  double fasciaIn = 0;
  bool gutterDrawn = false;              // the model has one
};
// Gives the names of what it drew.
std::vector<std::string> drawEaveEdge(const Document& document, const EaveEdge& eave, draw::View& view, double scale);

// What is laid under the concrete `bottom` (left to right, its steps), from the top down; their names.
std::vector<std::string> drawLaidLayers(const Document& document, const std::vector<gp_Pnt2d>& bottom, draw::View& view, double scale);
}  // namespace sbr::doc::detail
