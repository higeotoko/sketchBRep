#pragma once

// Lane hfinish (docs/406 その 11 の 1, docs/428 F4): the drawing set's scale chosen per kind of sheet (配置図, 平面図,
// 立面図 ...) or per sheet (its name, 「2FL 平面図」), kept with the project (DocumentSettings::sheetScales, one undo step).
// What the person chose wins; else the kind's default: the site plan 1:200 (owner, 2026-12-07), the framing plans and
// frame elevations 1:50, the others the set's own scale (1:100). Words and marks stay the same size on the paper at any
// scale (ViewSpec::paperScale, docs/219). A drawing that does not fit its paper at the scale chosen is put at the next
// smaller one (docs/378) and its sheet says which scale it was and that the scale can be chosen.

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;
class Modeler;

struct SheetScaleKind {
  std::string key;   // "site", "plan", ...
  std::string name;  // 配置図, 平面図, ...
  // The default: a scale (1:n), or 0 for the set's own scale.
  double fallback = 0.0;
  // For a kind whose default is a fixed scale: at most the set's own scale (a set made at 1:20 keeps 1:20).
  bool notCoarserThanSet = false;
};

// The kinds, in the order of the set.
const std::vector<SheetScaleKind>& sheetScaleKinds();
// The scales offered (1:n): 1, 2, 5, 10, 20, 30, 50, 60, 100, 150, 200, 250, 300, 400, 500, 600, 1000.
const std::vector<double>& sheetScaleChoices();

// The person's choices (kind key or sheet name -> n); what does not read is left out.
std::map<std::string, double> sheetScalesOf(const Document& document);
// The scale of a sheet: the choice for its name, else for its kind, else the kind's default (setScale for an unknown
// kind). `given`: whether the person chose it.
double sheetScaleFor(const std::map<std::string, double>& chosen, const std::string& kind, const std::string& name, double setScale,
                     bool* given = nullptr);
// The default of a kind for a set made at setScale.
double sheetScaleDefault(const std::string& kind, double setScale);

// The stored text after a change: {"scales": {key: n | null (back to the default)}, "default": true (all back)}.
// A key is a kind's key or a sheet's name; n one of sheetScaleChoices(). The others stay.
Result<std::string> sheetScalesText(const Document& document, const std::string& input);
Status setSheetScales(Modeler& modeler, const std::string& input);
// What they are now, per kind ({key, name, scale, default, given}) and the sheets chosen by name: JSON text.
std::string sheetScalesJson(const Document& document, double setScale = 100.0);

// The note on a sheet put at a smaller scale than chosen because it did not fit (empty when it was not).
std::string sheetScaleNote(const std::string& kind, double chosen, double used, const std::string& paper);

}  // namespace sbr::doc
