#pragma once
// Lane smalltools (docs/lanes/smalltools.md): selection helpers shared by the app's menus and the MCP commands.
// - similar objects: the same kind (the attribute kind: wall, slab, column, ...; else the shape's kind), the same type
//   (the component definition, the floor / roof type name, the wall type name, a member's section), the same material
//   (what the object shows as a whole, as query_objects) or the same tag;
// - the selection inverted at the level being edited;
// - selections kept under a name in the model (DocumentSettings::savedSelections), saved with the file.

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {

enum class SimilarBy { Kind, Type, Material, Tag };
// "kind", "type", "material", "tag"; Result failure otherwise.
Result<SimilarBy> similarByName(const std::string& name);
const char* toString(SimilarBy by);

// What the objects are compared by ("" when the object has none, e.g. no type). `label` gets a short name for people.
std::string similarKey(const Document& d, const Object& o, SimilarBy by, std::string* label = nullptr);

struct SimilarResult {
  std::vector<ObjectId> ids;        // the seeds' matches, the seeds included, in the document's order
  std::vector<std::string> labels;  // the values matched (one per distinct key of the seeds)
  int seedsWithout = 0;             // seeds that have no such value (left out)
};
// Objects like the seeds. wholeModel false: among each seed's siblings (the level it is at, as the app selects);
// true: every object of the model, nested ones too. Hidden objects only with includeHidden.
Result<SimilarResult> similarObjects(const Document& d, const std::vector<ObjectId>& seeds, SimilarBy by,
                                     bool wholeModel, bool includeHidden = false);

// The visible objects at `level` (a group id being edited, "" for the top level) that are not selected.
std::vector<ObjectId> invertedSelection(const Document& d, const std::vector<ObjectId>& selected, const ObjectId& level);

struct SavedSelection {
  std::string name;
  std::vector<ObjectId> ids;
};
std::vector<SavedSelection> savedSelections(const Document& d);
// The settings' text with `name` set to `ids` (replaces one of the same name; empty ids: removes it). Fails on an empty
// or too long name, an unknown id, or (removing) an unknown name.
Result<std::string> savedSelectionsWith(const Document& d, const std::string& name, const std::vector<ObjectId>& ids);
// The text checked as savedSelectionsText would keep it (NativeFormat reading a file).
bool savedSelectionsTextValid(const std::string& text);
// saved_selections: [{"name", "ids" (the ones that still exist), "count", "missing"}].
nlohmann::json savedSelectionsJson(const Document& d);

}  // namespace sbr::doc
