#pragma once
// Serialization of B-rep shapes (native BRep text, STEP).

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>

#include "sbr/Types.h"

namespace sbr::geom {

// OCCT native BRep text without triangulation data (geometry only).
std::string shapeToBRepString(const TopoDS_Shape& shape);
Result<TopoDS_Shape> shapeFromBRepString(const std::string& text);

// STEP AP214 in millimetres.
Status writeStep(const TopoDS_Shape& shape, const std::string& path);
Result<TopoDS_Shape> readStep(const std::string& path);

struct StlExportOptions {
  double linearDeflection = 0.1;   // absolute chord deviation in mm
  double angularDeflection = 0.35; // radians
};
// Binary STL, coordinates in mm (STL stores no unit or material metadata).
// Tessellation is performed on a private copy, never on the canonical B-rep.
Status writeStl(const TopoDS_Shape& shape, const std::string& path,
                const StlExportOptions& options = {});

// A named, optionally coloured part for STEP exchange.
struct NamedShape {
  TopoDS_Shape shape;
  std::string name;
  std::optional<std::array<double, 3>> color;  // RGB 0..1
  std::string layer;                           // tag / Rhino layer (3DM)
  // docs/lanes/exchange1.md: what it is (key, value): written to 3DM as the object's user text; the others leave it out.
  std::vector<std::pair<std::string, std::string>> texts = {};
};

// STEP with names and colours (XCAF). Each part becomes a product.
Status writeStepParts(const std::vector<NamedShape>& parts, const std::string& path);
// Reads assemblies flattened to world-placed solids, keeping product names
// and surface colours where present.
// `missing`: what of the file did not come through, in words (lane importfuzz1: the kernel leaves a face it cannot make out
// without a word); empty: nothing known.
Result<std::vector<NamedShape>> readStepParts(const std::string& path, std::string* missing = nullptr);

// Geometry-only OCCT text BRep (no project history/material metadata).
Status writeBrep(const TopoDS_Shape& shape, const std::string& path);
Result<TopoDS_Shape> readBrep(const std::string& path);
// IGES B-rep mode, millimetres. Imports normalize the file's units to mm.
Status writeIges(const TopoDS_Shape& shape, const std::string& path);
Result<std::vector<NamedShape>> readIges(const std::string& path, std::string* missing = nullptr);

}  // namespace sbr::geom
