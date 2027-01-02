// Lane housefix2 (docs/lanes/housefix2.md): the joints of the columns with no bearing wall at them. The N value is asked of the
// columns of a bearing wall alone (平成12年建設省告示第1460号 第二号); the others' heads and feet are joined under 令第47条第1項,
// and no sheet said how. What is put at each end (set_column_joints), else the structure's specification
// (StructuralSpecs::otherColumnJoint), else 「未入力」.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace sbr::doc {
class Document;

struct OtherColumnJoints {
  struct Column {
    std::string floor, floorId;
    int number = 0;  // on the storey's bracing plan and the 柱頭柱脚金物算定平面図
    double x = 0, y = 0;
    std::vector<std::string> open;  // 「柱頭」「柱脚」 with nothing put at it
  };
  std::vector<Column> columns;       // storey by storey, as the N value calculation goes through them
  std::map<std::string, int> heads, feet;  // the marks put at the ends -> how many
  std::string given;                 // the specification's words
  int openHeads = 0, openFeet = 0;   // ends with nothing put
  bool known() const { return !given.empty() || openHeads + openFeet == 0; }
};
OtherColumnJoints otherColumnJoints(const Document& document);
// 「耐力壁の付かない柱（N値計算の対象外）…」: one sentence for the notes; empty when there is no such column. `floorId`: that
// storey's columns alone, by their numbers.
std::string otherColumnNote(const Document& document, const std::string& floorId = {});
// The rows of the 接合金物の一覧 (部位, 接合・金物, 数, 仕様・製品, 根拠・備考).
std::vector<std::vector<std::string>> otherColumnRows(const Document& document);
// The 接合金物の一覧's rows of the hold-downs' anchor bolts (M16): at the first storey's feet with (へ)〜(ぬ).
std::vector<std::vector<std::string>> holdDownBoltRows(const Document& document);
}  // namespace sbr::doc
