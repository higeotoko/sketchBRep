// Lane roofparts1 (docs/lanes/roofparts1.md, その 2): the parts of a roof frame round its edges and over it, the same for
// every 小屋組 (和小屋・登り梁, 切妻・片流れ・寄棟): the 野地板 on the 垂木 / 登り梁, the 鼻隠し on their eave ends, and (登り梁) the
// けらばの腕木 over the gable wall's 登り梁. Only for a frame whose inputs.roof_parts names them.
// Their sizes are the person's: 公共建築木造工事標準仕様書 令和7年版 5.7.9・6.7.9 (屋根野地) and 10.4.1 (鼻隠) leave them to the 特記, so
// none is made up here. Geometry only: no strength is judged.
#pragma once

#include <array>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/geom/Section.h"

namespace sbr::construction {

struct RoofPartsChoice {
  struct Sheathing {
    std::optional<double> thickness;  // none: the 野地板 layer of the roof's build-up (屋根の構成)
    std::string material, fixing;
  };
  struct Fascia {
    double thickness = 0, depth = 0;
    std::string material, fixing;
  };
  struct VergeArms {
    std::string section;
    double spacing = 0;          // along the fall, at most
    std::optional<double> back;  // from the gable wall's line into the house, at least; none: to the next 登り梁
    std::string hardware;
  };
  std::optional<Sheathing> sheathing;
  std::optional<Fascia> fascia;
  std::optional<VergeArms> vergeArms;
  bool any() const { return sheathing || fascia || vergeArms; }
};
// inputs.roof_parts read and checked (null, {} or absent: nothing chosen). Throws a message for the person.
RoofPartsChoice roofPartsChoice(const nlohmann::json& inputs);

// A timber of the frame as it is planned, in the frame's plan coordinates (its axis on its top: anchorUp 1).
struct RoofTimber {
  std::string key, role;
  gp_Pnt from, to;
  geom::Section section;
  int anchorUp = 1;
  double roll = 0;
  std::vector<geom::MemberCut> cuts;
  std::map<std::string, std::string> attributes;
  bool changed = false;  // out: its ends, cuts or attributes are to be taken over
};
struct RoofPartsIn {
  RoofPartsChoice choice;
  bool nobori = false;                 // the zone's 小屋組 is 登り梁
  std::string prefix;                  // of the keys: "roof/fit/<roof>"
  double rafterDepth = 0;              // 和小屋: the 垂木's depth; 登り梁: 0 (the roof's underside is on their tops)
  double roofThickness = 0;            // of the roof object
  std::vector<std::pair<std::string, double>> layers;  // its build-up, from the top (none: not given)
  geom::Section armSection;            // vergeArms' section, looked up
  double stock = 4000;                 // the longest piece
  double wallHalf = 0;                 // the upper storey's wall's half-thickness
  std::function<bool(const gp_Pnt&, const gp_Pnt&)> onUpperWall;  // a plan line on that wall
};
struct RoofPartsOut {
  std::vector<RoofTimber> parts;
  nlohmann::json note = nlohmann::json::object();  // per roof, for the result
  std::vector<std::string> warnings;
};
// The chosen parts of one roof. `timbers`: the frame's pieces of the 小屋組; those to be changed (the 垂木's ends cut plumb
// behind a 鼻隠し, the 登り梁 let in for the 腕木) are changed in place and marked.
RoofPartsOut roofPartsOver(const RoofFit& fit, const RoofPartsIn& in, std::vector<RoofTimber>& timbers);

// The parts as they stand in the model (visible ones), read back from the frame's members: the same words on the 小屋伏図, the
// 矩計図 and the 軒先の詳細 (B-05). `zone`: "" every roof, "main" | "lower" (下屋) one zone's.
struct RoofPartLine {
  std::string role, name, words;
};
std::vector<RoofPartLine> roofPartLines(const doc::Document& document, const std::string& zone = {});

// check_frame NOB-08: each けらばの腕木 on the 登り梁 it was made on (over the gable wall) and against the one inside that holds
// its inner end, from the solids; a 登り梁 let in for an arm that is gone. Shape only.
struct VergeArmRow {
  std::string frame;               // the frame group's id
  std::vector<std::string> ids;    // the arm first
  std::string status, reason, message;
  nlohmann::json measured;
};
std::vector<VergeArmRow> vergeArmRows(const doc::Document& document);

// Lane roofux1fix: the 鼻隠し and the 野地板 are no structural timber: their material is the one given with them (roof_parts), never the
// 使用構造材料's (its 「それ以外」 read 「すぎ E70」 on a 鼻隠し).
inline constexpr const char* kEaveFlashingNote = "軒先の水切り・屋根材の出は描いていない（屋根材は屋根の端で止めてある。鼻隠しの上端の納まりは水切りの製品で決める）。";
inline bool materialWithPart(const std::string& role) { return role == "fascia" || role == "roof_sheathing"; }

// Lane roofux1fix (docs/lanes/roofux1fix.md): a frame made to a roof stays as it was when the roof changes (its eave, its kind, a
// トップライト, its build-up): the 小屋組, the 野地板, the 鼻隠し and their quantities are the old roof's. What the frame followed is kept
// with it (its record's "roofs_followed": each roof's underside from the frame's grid, its height over the level it bears at, and with
// 野地板 the thicknesses that place them), and compared with the roofs as they stand.
struct RoofFollowed {
  const RoofFit* fit;
  std::string level;     // the frame's level the roof bears at: eave_top | second_fl
  double elevation = 0;  // of it
  bool nobori = false;
};
nlohmann::json roofsFollowed(const doc::Document& document, const std::vector<RoofFollowed>& roofs, const RoofPartsChoice& choice,
                             const gp_Trsf& gridInRoot);
struct FrameOffRoof {
  std::string frame, name;            // the frame's group
  std::vector<std::string> roofs;     // the changed ones' ids
  std::vector<std::string> changed;   // each in words
  std::string text;                   // for a person
};
// The frames whose roofs changed since they were made. A frame made before this was kept says nothing.
std::vector<FrameOffRoof> framesOffTheirRoofs(const doc::Document& document);

}  // namespace sbr::construction
