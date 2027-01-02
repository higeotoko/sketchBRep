// Lane refcompare5 (docs/lanes/refcompare5.md): the construction set's 換気・空調図, a storey each: on the plan drawn light the
// supply vents, fans, range hoods, undercuts and air conditioners with their marks, airflows and heights, the way the air
// goes, the ducts and the refrigerant lines; and the house's 換気・空調 機器表. Nothing is worked out: what is not given is
// 未入力, and which outdoor unit an indoor unit goes with is known only from a refrigerant line drawn between them.
#pragma once
#include <optional>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

extern const char* const kAirTableTitle;  // 換気・空調 機器表
std::string airPlanTitle(const std::string& storey);

struct AirDevice {
  ObjectId id;
  std::string kind, label;
  std::string mark;             // SV-1, EF-1, RH-1 (the same make, airflow, diameter and guard: one mark), AC-1, OU-1 (each its own); undercut: none
  gp_Pnt position;
  std::optional<gp_Dir> way;    // the way its air goes; an air conditioner: the way it faces
  int storey = 0;               // of lightModel(document).storeys
  std::string level, room;      // room: empty when in none
  double height = 0;            // above the floor
  bool onCeiling = false, conditioner = false, proposed = false;
  bool ductGiven = false;  // lane drawsmall3: `duct` is the device's own input, not read from its note
  std::optional<double> flowM3h;
  std::string duct, product, guard, note;
  std::vector<std::string> partners;  // the marks of the units a refrigerant line joins it to
};
std::vector<AirDevice> airDevices(const Document& document);
// Anything for the sheet: a device of airDevices, a duct, a refrigerant line.
bool hasAirDevices(const Document& document);
// 記号・種類・階・室・風量・径・品番・外の口・数・注記. An air conditioner's make is in the 照明・コンセント・空調 器具表.
draw::Table airDeviceTable(const Document& document);

struct AirPlanSheet {
  std::string name;  // 「1FL 換気・空調図」
  draw::View view;   // made for `scale`
  double scale = 50.0;
};
// `floorPlans` and `paper` as joineryKeyPlans'; no larger than 1:`largest`. A storey with nothing of it has none.
std::vector<AirPlanSheet> airPlans(const Document& document, const std::vector<draw::ViewSpec>& floorPlans, const std::string& paper, double largest);
// The 機器表 of the construction set: its rows of the openings to the outside are in the 換気・空調 機器表.
void withoutAirRows(draw::Table& equipment);
}  // namespace sbr::doc
