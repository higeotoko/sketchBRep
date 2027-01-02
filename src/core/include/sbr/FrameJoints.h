#pragma once
// Lane frame238 (B, docs/lanes/frame238.md): the joints' form and fastening (継手の形・緊結, 建築基準法施行令 第47条
// 第1項) and the cross braces' reinforcement (たすき掛けの補強, 第45条第4項ただし書) the person chose, each a row of
// checks.json joint_specs (a table with the basis of each row). Kept in DocumentSettings::frameJoints:
//   {"roles": {role: {"spec", "product"?, "source"?}}, "members": {key: {"spec", "product"?, "source"?}}}
// A member's own choice comes before its role's. A member's key is its frame_key (it stays when the frame is made
// again), else "id:<object id>". A joint mark (継手候補) selected stands for the member it is on.
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::construction {
std::string memberJointKey(const doc::Object& o);
std::string timberRoleName(const doc::Document& d, const std::string& role);  // 「胴差」 (roles.json with the project's overrides)
// Lane codereview14: a column's, for its 受け金物: the copy of a column (or of its frame) has the same frame_key, and the hardware given to
// the one held a beam over the other. A key that names one column stays; else each column's own id. One given by its id is read by it
// after the copy is gone too.
std::string columnJointKey(const doc::Document& d, const nlohmann::json& input, const doc::Object& column);
// How many columns besides this one have the 受け金物 kept by the key they share (0: none is kept by it, or it is this one's alone).
int columnsSharingSeat(const doc::Document& d, const nlohmann::json& input, const doc::Object& column);
// The member a selected object stands for: itself, or the member a joint mark is on (nullptr: neither).
const doc::Object* jointMember(const doc::Document& d, const doc::Object& o);
// "cross_brace" for a 筋かい, "beam_seat" for a column (base500: what carries a beam its head does not reach), else "splice".
std::string jointUse(const std::string& role);
// The joint_specs rows (with the project's overrides of the construction tables).
nlohmann::json jointSpecs(const doc::Document& d);
nlohmann::json frameJointsInput(const doc::Document& d);
struct JointChoice {
  nlohmann::json entry;  // the table's row
  nlohmann::json input;  // what was given
  std::string where;     // "member" or "role"
  std::string problem;   // empty when the row fits (its use, its roles, what it needs)
};
std::optional<JointChoice> jointChoice(const nlohmann::json& specs, const nlohmann::json& input, const std::string& key,
                                       const std::string& role, const std::string& use);
// Checks the whole input against the table and gives the text to keep.
Result<std::string> frameJointsText(const doc::Document& d, const nlohmann::json& input);
// The input with these objects' members (wholeRole: their roles) given `spec`; "" takes the choice away.
Result<std::string> frameJointsWith(const doc::Document& d, const std::vector<doc::ObjectId>& ids, const std::string& spec,
                                    const std::string& product, const std::string& source, bool wholeRole, double capacityKn = 0);
// The table, the input and, for these objects, what each takes now (MCP frame_joints and the properties panel).
nlohmann::json frameJointsReport(const doc::Document& d, const std::vector<doc::ObjectId>& ids = {});
}  // namespace sbr::construction
