// 特記仕様書 of the construction set (docs/lanes/roofspec.md): by kind of work, what the model and its settings say of
// the house. Nothing is kept here: every value is read from where it was given (the temporary works and the like, which no
// other place has: SpecInputs.h), and what is not given is 「未入力」. No
// words of a published specification, and no general promise of workmanship: only what this house's data says.
#pragma once
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

inline constexpr char kSpecSheetTitle[] = "特記仕様書";
inline constexpr char kFinishProductsItem[] = "仕上材の製品・色";  // 内装工事's row that points to the 仕上材の一覧
// The columns: 工事・項目・仕様・詳しくは. `sheets`: the names of the set's sheets and tables; the last column names only
// those that are among them. No rows for a model with no building in it.
draw::Table specSheetTable(const Document& document, const std::vector<std::string>& sheets);
}  // namespace sbr::doc
