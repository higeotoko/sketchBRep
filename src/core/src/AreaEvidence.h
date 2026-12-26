#pragma once

#include <array>
#include <map>
#include <string>

#include "sbr/doc/Schedules.h"

namespace sbr::doc::detail {

struct AreaGeometry {
  struct Floor {
    TopoDS_Shape enclosed, counted;
    double balconyMm2 = 0.0;
    double porchMm2 = 0.0;  // lane porch: porches counted as floor (Porch.h)
    double bayMm2 = 0.0;    // lane baywindow: bay windows counted as floor (BayWindow.h)
    bool assumedFloor = false;
    std::vector<std::string> roomsWithoutFloor;  // lane persona3a (K-02): counted as floor, said on the sheet
  };
  std::map<std::string, Floor> floors;
  TopoDS_Shape building, storeys;
};

// Lane guidefix1 (docs/lanes/guide2.md 不具合 6): each storey's (level name) plan extent the 床面積 is of, x0, x1, y0, y1
// (mm, the wall lines): the wall calculation's 平面の範囲 when its window is opened.
std::map<std::string, std::array<double, 4>> legalFloorExtents(const Document& document);
// Lane houses6a: the storey's legal floor area (mm2) within the plan rectangle {x0, x1, y0, y1}: the 側端部分 of an L or of a floor
// with a 吹抜け (四分割法). Below 0: the storey's floor cannot be read.
double legalFloorWithin(const Document& document, const std::string& level, const std::array<double, 4>& rect);

// Lane refcompare2: the 敷地面積求積図's second table; the one put on a sheet of its own when both do not fit beside the drawing.
inline constexpr const char* kBoundaryTable = "境界の点と辺";

struct AreaEvidencePage {
  draw::View view;
  std::vector<draw::Table> tables;
  std::vector<draw::Table> continuation;
};

// Lane draw4 (製図レビュー 3 N-7): polygons on a drawing (its own u, v: an elevation's 見付面積) cut into parts and marked
// as a 求積図's are (the one rule of areaParts: each part's dimensions and its code with its area, a row of the formulas
// in `formulas`); the parts' area (mm2) returned. Codes `prefix` 1, 2, ...
double areaPiecesOf(draw::View& view, draw::Table& formulas, const std::vector<std::vector<gp_Pnt2d>>& polygons,
                    const std::string& prefix, const std::string& description, double scale);

std::vector<AreaEvidencePage> areaEvidencePages(const Document& document, const AreaTable& areas,
                                                 const AreaGeometry& geometry, double scale);

}  // namespace sbr::doc::detail
