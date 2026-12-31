// Lane jointsize1 (docs/lanes/jointsize1.md): the splices of the frame's sills and beams one by one: which member each is in, that member's
// own section, the post by it, and how it is cut: the building's values (WoodJoints.h), another kind or size where a person gave one for
// that place alone. The one reading of them for the framing plans, the joints' figures, the 構造詳細図（仕様） and the window, so that their
// names, sizes and counts are the same. Kept beside the building's in "wood_joints", "places", by the joint mark's frame_key.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"
#include "sbr/doc/WoodJoints.h"

namespace sbr::doc {
struct WoodJointOwn {                             // what is another here than the building's
  std::map<std::string, std::string> values;      // by the field's key
  std::string source;                             // what the person's are by
  std::map<std::string, nlohmann::json> marks;    // those of a standard's row: {value, row, source, at, url}
  bool operator==(const WoodJointOwn& o) const { return values == o.values && source == o.source && marks == o.marks; }
};
struct WoodJointPlace {
  std::string joint, key;           // the ▽'s object; the key its own values are kept by
  std::string member, role;         // the member's object; its kind (sill, rim_beam ...)
  std::string roleName, where;      // 「胴差」; 「胴差 2FL X3+150・Y1」
  std::string group;                // sill_splice / beam_splice
  gp_Pnt at;
  bool visible = true;
  double w = 0, d = 0;              // the member's own section
  std::string postName;             // 「柱」, 「小屋束」
  double post = 0, offset = 0;      // the timber post under it by the joint: its width, from its middle to the joint; 0: none within reach
  WoodJointKind kind;               // from: place / member (set_frame_joints of that member) / given / members / specs
  std::string fastening, product;   // the row chosen by set_frame_joints for it, "" none
  WoodJoints joints;                // the values here: the building's (when it is the same kind of splice), its own over them
  WoodJointOwn own;
  std::vector<std::string> open;    // the labels of the sizes this kind has and that are not given
  std::string words() const;        // 「腰掛け鎌継ぎ・首 60・頭 60」; the kind with where it was chosen when that is the members'; "" nothing known
  std::string sizes() const;        // the same without the kind
};
std::vector<WoodJointPlace> woodJointPlaces(const Document& document);  // (worked out once for a document as it is)
// The indexes of the group's places cut alike (kind, sizes, fastening), the most first.
struct WoodJointAlike {
  std::vector<std::size_t> at;
};
std::vector<WoodJointAlike> woodJointsAlike(const std::vector<WoodJointPlace>& places, const std::string& group);
// 「胴差 2FL X3・Y1、桁 … ほか 3 か所」
std::string woodJointPlacesWords(const std::vector<WoodJointPlace>& places, const std::vector<std::size_t>& at, std::size_t most = 4);
// 「梁・桁の継手：首 60（図11-4）＝… 2 か所」: the values of single places that a standard's row gave; "" none. `at`: of these alone.
std::string woodJointPlacesStandards(const std::vector<WoodJointPlace>& places, const std::string& group, const std::vector<std::size_t>& at = {});
std::vector<std::string> woodJointPlacesGone(const Document& document);  // the keys with values whose joint is not in the model now

struct WoodJointPlacesEdit {
  std::vector<std::string> ids;               // joint marks, or members (every splice in them)
  std::map<std::string, std::string> values;  // by the field; "": the building's again
  std::map<std::string, std::string> rows;    // field -> a standard's row (StandardSpecs.h)
  std::optional<std::string> source;
  bool building = false;                      // all of theirs taken away: as the building
  bool dropGone = false;                      // those of joints that are gone taken away
};
// One undo step, all or none.
Status setWoodJointPlaces(Modeler& modeler, const WoodJointPlacesEdit& edit);
nlohmann::json woodJointPlacesJson(const Document& document, const std::vector<std::string>& ids = {});
}  // namespace sbr::doc
