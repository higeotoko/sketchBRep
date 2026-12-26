#pragma once

#include "sbr/doc/Schedules.h"

namespace sbr::doc {

inline constexpr const char* kFireSpreadLaw = "https://laws.e-gov.go.jp/document?lawid=325AC0000000201";
// docs/389・docs/lanes/region-layers.md: the site's region's own handling (region data); empty when it has none.
std::string fireSpreadHandling(const Document& document);

struct FireSpreadConditions {
  std::vector<std::size_t> neighbors;  // perimeter edges in the order of the confirmed outline
  bool parallelRoad = false;
  std::string source;
};

struct FireSpreadStudy {
  struct Basis {
    std::array<gp_Pnt, 2> line;
    bool road = false;
    std::array<gp_Pnt, 2> visibleLine;
  };
  struct Floor {
    std::string id, name;
    double z = 0;
    int metres = 0;
  };
  // Lane drawcheck §12 (ペルソナ 2 G-05): EquipmentMissing — in a 防火地域 / 準防火地域, an opening in the 延焼のおそれのある
  // 部分 with no 防火設備 given (法第61条); EquipmentReview — one given, to be compared with the product's papers. Both read
  // 「防火設備を照合」 before.
  enum class Status { EquipmentMissing, EquipmentReview, InRange, BeyondStudiedLines, Unchecked };
  struct Opening {
    OpeningRow row;
    Status status = Status::Unchecked;
    std::optional<double> distance;
    std::string basis, note;
    TopoDS_Shape marker;
  };
  bool configured = false;
  bool changed = false;
  std::string issue;
  FireSpreadConditions conditions;
  std::vector<Basis> bases;
  int unregistered = 0;  // lane lawsafe1: the sides of the site that are no fire line (a corner cut between two roads is none)
  std::vector<Floor> floors;
  std::vector<Opening> openings;
  TopoDS_Shape limits3, limits5;  // contours at Z=0, clipped to the registered site
  TopoDS_Shape band3, band5;
};

FireSpreadStudy fireSpreadStudy(const Document& document, bool contours = true, bool openings = true);
std::string fireSpreadStatus(FireSpreadStudy::Status status);
draw::Table fireSpreadTable(const FireSpreadStudy& study);

}  // namespace sbr::doc
