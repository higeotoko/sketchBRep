// Lane stdspec3 (docs/lanes/stdspec3.md): the timber joints as they are cut (継手・仕口): the kind, the sizes and what they are by, for the
// columns' tenons, the sills' and the beams' splices and the beams' ends. One set for the building. The person gives them (or picks a
// standard's row, StandardSpecs.h); nothing is put in by itself: without them the figures stay as they were, with an example that says so.
// Which member takes which splice, and what fastens it, stays in FrameJoints.h; the words of the whole in structural_specs.joints. Those two
// are read for the kind while it is not given here, and told when they say another. Kept in the project outline's JSON, "wood_joints".
#pragma once
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
class Modeler;

struct WoodJointGroup {
  const char *key, *label;
};
const std::vector<WoodJointGroup>& woodJointGroups();  // post, sill_splice, beam_splice, beam_end, through
struct WoodJointField {
  std::string group, key, label, brief;  // brief: before its figure on the drawings (「首 60」)
  bool number = false;                   // mm
  double least = 0, most = 0;
  std::string hint;
  std::vector<std::string> choices = {};  // words often used: others can be written
};
const std::vector<WoodJointField>& woodJointFields();
const WoodJointField* woodJointField(const std::string& key);
const char* woodJointGroupLabel(const std::string& group);

struct WoodJoints {
  std::map<std::string, std::string> values;   // by the field's key, a number as its figures
  std::map<std::string, std::string> sources;  // by the group: what the person's own values are by
  std::string words(const std::string& key) const;
  std::optional<double> number(const std::string& key) const;
  // 「土台の継手：腰掛け鎌継ぎ・首 60・頭 60」, "" nothing given
  std::string line(const std::string& group) const;
  bool operator==(const WoodJoints& o) const { return values == o.values && sources == o.sources; }
};
WoodJoints woodJointsOf(const Document& document);
// The whole set, one undo step. Refused: an unknown field or group, a figure out of its range, more than a line of 60 characters (a source:
// 100), a group with a value of the person's own and no source. `standard`: the fields a standard's row is being put in.
Status setWoodJoints(Modeler& modeler, const WoodJoints& joints, const std::set<std::string>& standard = {});

struct WoodJointKind {
  std::string words;     // "" not known
  std::string from;      // (of one place too, WoodJointPlaces.h: place / member) given / members (set_frame_joints of the whole role) / specs (structural_specs.joints, its words)
  std::string conflict;  // what the others say when it is not the same
};
WoodJointKind woodJointKind(const Document& document, const std::string& group);
bool woodJointBow(const std::string& words);                // 鎌継ぎ
bool woodJointTail(const std::string& words, bool splice);  // 蟻継ぎ; not a splice: 蟻掛け
// Lane jointsize1: whether the two tell of forms that are not the same (no form told of in one of them: no); whether it tells of one.
bool woodJointFormsDiffer(const std::string& a, const std::string& b, bool splice = true);
bool woodJointFormTold(const std::string& words, bool splice = true);
bool woodJointLapped(const std::string& words);  // 追掛け・台持ち
bool woodJointFieldOf(const WoodJointField& field, const std::string& kind);  // a joint of this kind has it
Result<std::string> woodJointValue(const WoodJointField& field, const std::string& given);  // as it is kept; "" none; refused: why
std::size_t woodJointLetters(const std::string& words);
// The fields this kind has and that are empty (a 鎌継ぎ has no 蟻): what is still open once the group is begun.
bool woodJointAsked(const Document& document, const std::string& key);
// Lane structfix1: what the words given for the 継手・仕口 leave open of their forms (「継手の形・仕口の形」); empty: nothing. The one count of
// it: the 構造詳細図's note, the 仕様 tables and the 仕様書 say the same.
std::string openJointForms(const Document& document);
// The 構造方法 as the tables have it: the words given, what they leave open, and 入力済み or 未入力.
struct JointFormWords { std::string content, state; };
JointFormWords jointFormWords(const Document& document);

// Whether a size of a splice of the kind `words` tells is still not given (a kind with none here: no).
bool woodJointSizesOpen(const Document& document, const std::string& group, const std::string& words);
// Of a depth in words (「男木のせいの 2/3 程度」, 「80」), mm for a member this deep.
std::optional<double> woodJointDepth(const std::string& words, double member);

// Onto the 構造詳細図（仕様） (事項・内容・条文・状態): a row for each group something is given of.
void addWoodJointRows(const Document& document, draw::Table& table);
nlohmann::json woodJointsJson(const Document& document);  // {groups: [{key, label, kind, source, fields}]}
}  // namespace sbr::doc
