// Lane finishspec1: the cut marks of a build-up's layers as the sections draw them (Drawing.cpp's hatching), on a piece of its own.
#pragma once
#include <set>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::draw {
struct LayerBand {
  std::string name, role;
  double thickness = 0.0;
  std::string filled;  // the insulation filled in this one (its words); empty: none
};
// The rectangle (x0, y0)-(x1, y1), its layers from its left to its right (`upright`: a wall) or from its top down: the lines
// between them and each one's mark. `patterns`: the marks drawn, for the legend (View::hatchPatterns).
std::vector<Item> layerMarks(double x0, double y0, double x1, double y1, bool upright, const std::vector<LayerBand>& layers, double scale,
                             std::set<int>& patterns);
}  // namespace sbr::draw
