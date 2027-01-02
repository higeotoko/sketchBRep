#pragma once

// A5-3 (docs/lanes/intake.md): the intake forms filled in from the case and held up against what goes with them.
// The fields are the site's region's (assets/regions: intake_forms.fields, as the forms' text names them; 横浜市:
// 受付チェックシート 様式1-2・様式2 and 手数料算定表 様式3). Each field gets the value the case gives (the project
// outline, the region's fee table, the floor areas), what it was compared with (the application form's value as the
// Word forms write it, the drawing set's sheets) and where to put it right (the screen and the AI's command). A
// region without the forms in its data says so (要確認); nothing here is a legal judgement or the city's check.

#include "sbr/doc/PermitIntake.h"

#include <string>
#include <vector>

namespace sbr::doc {

// Where a field's value comes from, to put it right: `screen` outline (the project outline, `key` its item), region
// (the outline's 地域のデータ), fee_scope (the choice that a single new building's whole floor area is the application
// part), area (面積の根拠図: the storeys' floor areas), intake_rows (the 図書の種類 rows), drawings (the drawing set);
// `command` the AI's (set_project_outline ...); `label` in words.
struct IntakeFix {
  std::string screen, key, command, label;
};

struct IntakeEntry {
  std::string form, field, line;  // as the form names it; `line` where in the form's text (region data)
  std::string value;              // what goes in the field (empty: nothing yet)
  std::string from;               // where the value came from
  std::string against;            // what it was compared with (the application form, a sheet ...)
  // 一致 (filled and the same as what it was compared with) / 記入 (filled, nothing to compare with) / 食い違い /
  // 未記入 (the case does not give it yet) / 要確認 (the person decides: a choice, a boundary, no form in the data).
  std::string state;
  std::string note;
  IntakeFix fix;
};

struct IntakeSheets {
  std::string region, source;  // the site's region and its forms as read ("" / 未確認 when none)
  bool forms = false;          // the region's data has the forms' fields
  std::vector<IntakeEntry> entries;
  int mismatches = 0, missing = 0, toCheck = 0;  // 食い違い / 未記入 / 要確認
};

// `set` / `setError` and `wholeFloorForFee` as intakeReview (the same fee, the same rows).
IntakeSheets intakeSheets(const Document& document, const DrawingSet* set, const std::string& setError,
                          bool wholeFloorForFee);

}  // namespace sbr::doc
