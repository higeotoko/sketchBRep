#pragma once
// Lane facepanel (M-7, docs/lanes/facepanel.md): the 面材 of a bearing wall (構造用合板等) as the notice writes it
// (昭56建告1100号 令6国交告447号改正 第一第二号・別表第二 (一)〜(十四), read on MLIT's comparison table PDF 2026-12-15;
// (六)〜(十四) lane wallrates 2026-12-17: 屋外壁等以外に限る (十)〜(十二), the JIS 区分 of (六)(七), (十四)'s メタルラス):
// the materials, the least thickness (and for 屋外壁等 the 特類 grade and 7.5 mm of (四)), the nails and their spacing
// (外周・その他). The data: bearing_walls.json "panels". Used by add_bearing_wall (BearingWall.cpp), the wall quantity
// (ConstructionWall.cpp: a 面材 that does not meet its row is not counted, 未評価 with the reasons) and the frame
// (ConstructionFrame.cpp: generate_frame's panels make the sheets, the studs under the joints and the 受け材).
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace sbr::construction {
// bearing_walls.json "panels": {source, joint_rule, combination_rule, items {"1".."14"}, layout}.
const nlohmann::json& panelData();
// The 別表第二 item ("1".."14") of a wall table row: its table2_item, or the item whose row is `spec`. "" when none.
std::string panelItemOf(const nlohmann::json& entry, const std::string& spec);

// Lane refbuild1: whether the two rows of the wall table are both 面材 of 告示1100号 第一第二号 (別表第二), the pair a wall with
// 面材 on both faces is made of (第一第十三号・別表第十一(一): 第二号〜第六号の壁のうち一 with 第二号〜第六号の壁のうち一).
bool pairedBoards(const nlohmann::json& a, const std::string& specA, const nlohmann::json& b, const std::string& specB);
// The panel spec filled in: what is given ({material, thickness_mm, nail, edge_spacing_mm, field_spacing_mm, exterior,
// grade, side, sheet_width_mm, sheet_height_mm}), else the host wall's 面材 layer (its thickness: `layers` is the wall's
// wall_layers [{name, thickness, role}]), else the row's own (the first material, its least thickness, the first nail,
// the largest spacings: a spec that meets the row, as a design choice; `defaults` lists the keys so filled).
// The keys filled from the wall's layer are in `layer`.
nlohmann::json completePanel(const std::string& item, const nlohmann::json& given, const nlohmann::json& layers,
                             bool exterior);
// What in the spec does not meet the item (Japanese reasons with the notice's row). Empty: it meets it.
std::vector<std::string> panelProblems(const std::string& item, const nlohmann::json& panel);
// The materials and nails the item takes (for the properties panel).
nlohmann::json panelChoices(const std::string& item);
}  // namespace sbr::construction
