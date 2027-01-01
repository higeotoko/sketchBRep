#pragma once
// Lane energyfix (docs/lanes/energyfix.md, 3 and 4): inputs that contradict one another once they are on the sheets.
//  - the 機器表 (set_equipment) against the devices placed on the plans (place_device): how many, and in which rooms;
//  - 充填断熱 (set_insulation, placement fill) against the thickness of the layer it goes in (垂木, 柱・間柱 ...).
// Neither side is taken as right: the person puts one right. Told by stage 9, by check_drawing_set (warnings), on the
// sheet's own table, and (the insulation) at once when it is given.

#include <string>
#include <vector>

#include "sbr/doc/Object.h"

namespace sbr::doc {

class Document;
struct PermitCheck;

struct EquipmentMismatch {
  std::string kind;               // the equipment's kind (ventilation / hot_water)
  std::string text;               // what differs, one line
  std::vector<ObjectId> devices;  // the devices on the plans it is about
};
std::vector<EquipmentMismatch> equipmentMismatches(const Document& document);
// Lane drawreview5: an equipment item's 数. The one 照明 item left at 1 while the plans have more lights stands for them all:
// 「一式（14 台）」, the lights placed. `unit`: with 「台」 after a bare number.
std::string equipmentCountWords(const Document& document, const std::string& kind, int count, bool unit = false);

// Lane housefix2: the range hoods the plans have placed, for the 機器表 to agree with.
struct PlacedEquipment {
  int hoods = 0;
  std::string hoodPlaces;        // the rooms of the hoods
  std::vector<double> hoodM3h;   // as given
};
PlacedEquipment placedEquipment(const Document& document);

struct InsulationDepthIssue {
  std::vector<ObjectId> ids;     // the parts of one build-up and insulation
  std::string part;              // 屋根 / 壁 / 床
  std::string insulation;        // Modeler::insulationText
  std::string layer;             // the layer(s) the insulation goes in; empty: the build-up does not tell (not compared)
  double thickness = 0.0, room = 0.0;  // mm: the insulation's, the layer's
  std::string text;              // one line
};
// Lane drawpolish1: the layers (their places in Modeler::layerUsage) the part's insulation as given is in: the one named as
// insulation, else for 充填 the members' (柱・間柱, 垂木, 根太・大引; never a 通気 one). Empty: none given, or the build-up has
// no layer for it (外張り). Where the drawings put the insulation's pattern, and the tables its words.
std::vector<std::size_t> insulatedLayers(const Document& document, const Object& object);
// `only`: these parts alone (empty: all). Parts whose layer is not known are given with an empty `layer`.
// Lane blankwalk5: the thickness of the layer 充填 insulation would go in (a wall's studs, a roof's rafters, a floor's joists); -1: not told.
double insulationLayerDepth(const Document& document, const Object& object);
std::vector<InsulationDepthIssue> insulationDepthIssues(const Document& document, const std::vector<ObjectId>& only = {});
// The lines of those thicker than their layer (not the unknown ones), joined with "\n"; empty: none.
std::string insulationDepthWarning(const Document& document, const std::vector<ObjectId>& only = {});

// Lane sheeteyes1: the hole a 換気扇 (排気)・給気口・レンジフード takes through its wall, against what stands in the wall there: the
// frame's columns, beams, lintels and window sills (`post`: not a window), and the windows. The hole's diameter is the one its
// note gives (「100φ」), else 100 mm. Marks not at a wall (on a ceiling) are not looked at. Lane sheeteyes2: and 筋かい, and
// 間柱 (`stud`: the site can shift one, so it is told but is no fault of the drawings).
struct DeviceHoleIssue {
  ObjectId device, other;  // `other`: the member, or the window's wall
  bool window = false;
  std::string text;        // one line
  bool stud = false;
};
std::vector<DeviceHoleIssue> deviceHoleIssues(const Document& document);
// Lane drawsmall3: how far a duct given (VentOutlets.h: `duct`) passes from the nearest 筋かい of its wall; under 0: into it.
struct DuctBraceGap {
  ObjectId device;
  double gap = 0;  // mm
};
std::vector<DuctBraceGap> ductBraceGaps(const Document& document);

// What check_drawing_set tells of the model (warnings): equipment_differs, insulation_over_layer and
// smoke_handling_missing (a 無窓 room whose 排煙設備 or exemption is not given: SmokeWindowless.h).
struct SheetAgreementFinding {
  std::string kind, text;
  std::vector<ObjectId> ids;
};
std::vector<SheetAgreementFinding> sheetAgreementFindings(const Document& document);

// The rows of stage 9.
std::vector<PermitCheck> sheetAgreementChecks(const Document& document);

}  // namespace sbr::doc
