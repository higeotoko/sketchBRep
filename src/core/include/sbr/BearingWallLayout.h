#pragma once
// Lane wallsfirst2 (docs/lanes/wallsfirst2.md): layout_bearing_walls: from walls drawn to 耐力壁 that are enough, in one call.
//
// The free bays of the walls drawn (bearingWallChoices: no opening, no brace there, between grid crossings) are filled, per
// storey and direction, until what check_wall_quantity asks is reached: first the 側端部分 of the 四分割法 (告示1100号 第四) on
// both sides, then the storey's 必要壁量 (第三), on the side that keeps the two halves level. Outer walls first, over / under a
// wall of the other storey where there is one. The kinds are tried in the order given: a stronger one only where the bays are not
// enough. Nothing is drawn, no opening moved, no section made bigger; a storey the bays do not suffice for is told with how much
// is missing and the bays that openings take.
//
// The walls found are put in on a copy (add_bearing_walls: the frame made again once, every new fail of check_structure refused)
// and the rows read there are the answer; where a wall is refused, or counts less than the table's ratio (its height), the layout
// is worked out again with that known. The same call with preview:false puts them in as one undo step.
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace sbr::doc { class Modeler; class Document; }

namespace sbr::construction {
// args: outer / inner: the wall kinds to use on outer / inner walls, weakest first: an id of add_bearing_wall's kinds, or
// {kind, kind2?, panel?, panel2?}; kinds: the same for both; storeys?: [1, 2]; margin (default 1: times what is required);
// verified (default true); complete_when_enough; frame; preview (default true), expected_revision, on_modified.
nlohmann::json layoutBearingWalls(doc::Modeler& m, const nlohmann::json& args, const std::function<void(const std::string&)>& step = {});
// set_wall_calculation {from_model: true}: the wall calculation's inputs with the floors (plan, 見付面積), the height and their basis
// read from the model (and, once the parts' loads are chosen, each storey's Wd for the 柱の小径), over what is there, `given` winning. `read`: {read: [...], to_give: [...]}.
// Lane codereview16: whether a floor's wd_source is one wallInputsFromModel wrote; and those Wd as the model gives them now, a floor
// of the wall calculation each (nullopt: the weights do not give it), so that one written before is not used for a heavier house.
bool columnWdIsFromModel(const std::string& source);
std::vector<std::optional<double>> columnWdFromModel(const doc::Document& document);
// Lane blankwalk1 (S24): the same with where it is from, as set_wall_calculation {from_model} writes them: for the wall quantity's window.
std::vector<std::optional<std::pair<double, std::string>>> columnWdWithSource(const doc::Document& document);
// The same of a wall calculation being made (the window's inputs, not saved yet) and what checkWallQuantity says of it; the document is
// for its rooms' uses (doc::columnLives).
std::vector<std::optional<std::pair<double, std::string>>> columnWdOfReport(const doc::Document& document, const std::string& inputs, const std::string& report);
nlohmann::json wallInputsFromModel(const doc::Modeler& m, const nlohmann::json& given, nlohmann::json& read);
}  // namespace sbr::construction
