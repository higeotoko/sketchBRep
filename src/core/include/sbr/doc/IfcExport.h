// IFC export (docs/90 G-13, docs/101): the building parts of a model as an IFC4 file other
// BIM software can open - storeys from the levels, walls with their openings, slabs, roofs,
// columns / beams / members with their sections and timber, rooms as spaces with what is around them, the site, the
// services, grids, and other solids as proxies (docs/lanes/exchange1.md).
#pragma once

#include <string>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {

class Modeler;

struct IfcSummary {
  int stairs = 0;
  int storeys = 0, walls = 0, slabs = 0, roofs = 0, columns = 0, beams = 0, members = 0;
  int openings = 0, windows = 0, doors = 0, spaces = 0, grids = 0, proxies = 0;
  int coverings = 0;               // ceiling boards (make_ceilings) as IfcCovering CEILING (docs/127)
  int canopies = 0;                // canopies (make_canopy) as IfcSlab USERDEFINED "CANOPY" (docs/155)
  int balconies = 0, railings = 0;  // balconies (create_balcony): IfcSlab "BALCONY", IfcRailing, posts as IfcColumn (docs/167)
  int layerSets = 0;               // walls / floors / roofs with their layers as IfcMaterialLayerSetUsage (docs/170)
  int piles = 0;                   // a foundation plan's piles (foundation_pile) as IfcPile (docs/lanes/pile1.md)
  // docs/lanes/exchange1.md
  int plates = 0;                  // floor sheathing as IfcPlate
  int footings = 0;                // the foundation's stems, footings and pads as IfcFooting (its slabs are in `slabs`)
  int hardware = 0;                // anchor bolts, joints and plates: IfcMechanicalFastener / IfcDiscreteAccessory
  int others = 0;                  // gutters, downspouts, earth fill: of an IFC kind of their own, not counted above
  int sections = 0;                // columns, beams and members with their section (IfcMaterialProfileSetUsage)
  int types = 0;                   // IfcWallType, IfcColumnType, IfcWindowType ...
  int bearingWalls = 0;            // walls with a bearing wall (耐力壁) of the wall calculation on them
  int boundaries = 0;              // IfcRelSpaceBoundary: what is around the rooms
  int fixtures = 0, devices = 0, pipes = 0;  // the services, by their places and lines (no solids)
  int skipped = 0;                 // visible objects without volume (lines, faces, notes, guides)
  std::vector<std::string> notes;  // what was assumed or left out, for the user
};

// The file's text (ISO 10303-21, schema IFC4). `fileName` goes in its header.
Result<std::string> ifcText(const Modeler& modeler, const std::string& fileName, IfcSummary* summary = nullptr);
// Writes it to `path`.
Result<IfcSummary> exportIfc(const Modeler& modeler, const std::string& path);

}  // namespace sbr::doc
