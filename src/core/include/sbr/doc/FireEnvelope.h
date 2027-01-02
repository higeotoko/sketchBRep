#pragma once

// docs/lanes/fire.md (A7-1・A8-7): fire performance on the permit drawings.
//
// 1. The interior finish materials carry a fire class (不燃・準不燃・難燃・なし, Modeler::InteriorMaterial::fire) and a
//    room with fire below the top floor of a house (令128条の4第4項) is compared: its walls and ceiling to be 準不燃材料
//    or better (令128条の5第6項・第1項第2号イ), or the combination of 平成21年国交省告示第225号 (第1項第2号ロ: the こんろ
//    zone in 特定不燃材料, the rest 難燃材料等; since 令和2年告示第1593号 not only a 一戸建ての住宅), chosen per room.
// 2. The outer walls', eaves' and roof's fire construction (告示の仕様 or 大臣認定) chosen from the options below and
//    compared by the fire zone: 法22条 (roof), 法23条 (outer walls in 延焼のおそれのある部分: 準防火構造), 準防火地域
//    (法61条・令136条の2第三号イ: outer walls and eaves there 防火構造; 法62条: roof). Only what the person chose:
//    never guessed from the wall's layers. Read on e-Gov and the MLIT notice database on 2026-12-02 (the record).
//
// Kept in the structural specifications' JSON (PersistentSettings::structuralSpecs, key "fire"), as the
// 構造詳細図 shows the fire construction (規則第1条の3).

#include <map>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Document;

// One choice of fire construction. part: wall / eave / roof / building. level: what it meets —
// "fire" 防火構造 (令108条), "quasi" 準防火構造 (令109条の10), "roof" 屋根 (令136条の2の2・令109条の9),
// "shielded" (an eave shut off from the attic by the wall: 告示1359号 第2 は掛からない);
// lane drawcheck §12 (ペルソナ 2 G-03): part "building", the building's construction by 令第136条の2 (防火地域・準防火地域,
// 法第61条): "fr" its 第一号イ (特定主要構造部 令第107条各号 or 令第108条の4第1項第1号イ・ロ, 外壁開口部設備 令第109条の2),
// "qfr" its 第二号イ (主要構造部 令第107条の2各号 or 令第109条の3第一号・第二号, 外壁開口部設備 as 第一号イ), "time" 各号ロ
// (延焼防止時間). Read on e-Gov (令 2026-12-17 取得の本文) 2026-12-18.
// Lane firezone (docs/lanes/firezone.md): the 準耐火 options carry the times of 令第107条の2 and the notice of the
// construction methods (平成12年建設省告示第1358号), and 令第109条の3 is two options (第一号・第二号); the old "b_109_3"
// (both 号 in one) is kept to read older files (legacy: not offered in the list to choose from).
struct FireSpecOption {
  std::string code, part, level, label, basis;
  bool certified = false;  // 大臣認定: its number is required
  bool legacy = false;     // kept to read older files only; the lists to choose from leave it out
};
const std::vector<FireSpecOption>& fireSpecOptions();
const FireSpecOption* fireSpecOption(const std::string& code);
// Lane drawcheck §12 (ペルソナ 2 G-04): the structure an option is, as the drawings write it: 準耐火構造 for the options that
// are (告示1359号 第1第1号イ・第2第1号: 準耐火構造 as one way of 防火構造), else 防火構造 / 準防火構造 (and the building's
// own words). A wall chosen 準耐火構造 was written 「防火構造」 on the elevation, read as the other construction.
std::string fireSpecStructureName(const FireSpecOption& option);
// The words of an option in a list to choose from: what it is first (「準耐火構造（防火構造の構造方法の一つ：告示…）」).
std::string fireSpecChoiceName(const FireSpecOption& option);
// Lane drawcheck §12: which item (号) of 令第136条の2 the building falls under in a 防火地域 / 準防火地域 by its storeys and
// 延べ面積 (0: no zone of the two, or not decided: the reason in `why`).
struct FireDistrictClause {
  int clause = 0;
  std::string zone, scale, why;
};
FireDistrictClause fireDistrictClause(const Document& document);

// Lane firezone: what a "building" option asks of each part, from the text (令第107条の2・令第109条の3 on e-Gov, the
// construction methods in 平成12年建設省告示第1358号・第1368号 from the MLIT notice database; the record says which
// version and when). `input` names the choice of the fire construction it is compared with ("wall" / "eave" / "roof"),
// "" when there is none (columns, beams, floors, stairs: the 構造詳細図 and the specification show them, the person
// judges). `accepts`: "qfr" a 準耐火構造 option (an eave shut off from the attic also: 令第107条の2第二号 の括弧),
// "fire" a 防火構造 option or better, "roof" any roof option (法第22条第1項の構造), "fr" 耐火構造 (the wall option w_fr,
// lane firezone2: 告示1399号). A 耐火構造 wall against a 準耐火・防火 demand is 要確認 (the notices read do not name it).
// Lane firezone2 also: b_107 (令第107条の表 and 告示1399号 の号) and the 1367号 roof of 令第109条の3第一号.
// Only the input against the requirement: never whether the construction itself is right (that is the person's).
struct FireDemand {
  std::string part, need, method, input, accepts;
};
std::vector<FireDemand> fireBuildingDemands(const std::string& code);

// A room with fire: how its walls and ceiling are finished (令128条の5第6項).
struct KitchenFinish {
  std::string method;     // "" / "standard": 準不燃材料以上 (第1項第2号イ); "notice225": 告示225号の組合せ (ロ);
                          // "notice251_5": 令和2年告示第251号 第五号 (第7項; sprinklers or 消火上有効な措置 + 令126条の3 の
                          // 排煙設備, docs/lanes/rules-fire.md; 第四号 until 令和6年告示第221号 renumbered it,
                          // docs/lanes/smallrules.md: "notice251_4" is read as it): out of the rule, always 要確認, the
                          // source required

  std::string stoveZone;  // notice225: the finish within the こんろ zone (a material name as on the interior list)
};

struct FireEnvelope {
  std::string wall, wallCert, eave, eaveCert, roof, roofCert, source;
  std::string building;  // lane drawcheck §12: a "building" option (令第136条の2), "" not chosen
  std::map<std::string, KitchenFinish> kitchens;  // by room id
  bool empty() const {
    return wall.empty() && wallCert.empty() && eave.empty() && eaveCert.empty() && roof.empty() && roofCert.empty() &&
           source.empty() && kitchens.empty() && building.empty();
  }
};
FireEnvelope fireEnvelopeOf(const Document& document);
// Lane permitread2 (例題J): the 軒裏 given as 「外壁で小屋裏・天井裏と防火上有効に遮る」, for the sections that draw the eaves: the wall drawn
// ends under the rafters, and what closes between them (面戸) is not in the model. Empty with any other construction.
std::string shieldedEavesNote(const Document& document);
// Lane auditfix2: the 軒天 as given for the 外部仕上表 (計画概要の項目 ext_soffit), for the sheets that state the 軒裏's construction
// when no fire construction is chosen; empty when not given.
std::string soffitWords(const Document& document);
// Lane persona4 (ペルソナ再点検 N2-02): the notice's clause an outer wall's or eave's choice is written by. Of a 準耐火建築物
// (令第136条の2第二号イ, 主要構造部が令第107条の2: the building option b_107_2) the 準耐火構造 wall and eave are of 準耐火構造's own
// methods, 平成12年建設省告示第1358号: 第1第3号（耐力壁である外壁）・第4号（非耐力壁である外壁の延焼のおそれのある部分）and 第5第2号
// （軒裏）, as the notice's text reads (国交省 告示データ 平成29年国交告第203号の改正までの版、2026-12-20 に読んだ; the later amendments
// kept the numbers: docs/lanes/firezone2.md). Every other choice (and of other buildings) by its own clause (option.basis):
// 告示1359号 第1第1号イ writes 準耐火構造 as one of 防火構造's ways.
std::string fireSpecBasisWritten(const FireEnvelope& envelope, const FireSpecOption& option);
// docs/lanes/smallrules.md: a kitchen method as stored or given, with the old "notice251_4" (告示251号 第四号 before
// 令和6年告示第221号 renumbered it 第五号) read as "notice251_5"; anything else as it is.
std::string kitchenMethodCode(const std::string& method);
// "" when it may be kept; else why not (Japanese, for the person).
std::string fireEnvelopeProblem(const FireEnvelope& envelope);
std::string fireEnvelopeJson(const FireEnvelope& envelope);  // the "fire" object as text ("{}" when empty)

// The interior materials' fire class as words ("" not given).
std::string interiorFireClassName(const std::string& fire);
bool validInteriorFireClass(const std::string& fire);

// 令128条の4第4項・第128条の5第6項 (the row 内装制限（火を使用する室）of stage 4).
PermitCheck interiorFireCheck(const Document& document);
// Lane permitreview2: the rooms next to `room` over an opening with no door in it (開口だけ).
std::vector<ObjectId> roomsThroughDoorlessOpenings(const Document& document, const ObjectId& room);
// Lane housefix2: the kitchens with electric appliances only, and why they are not among its rooms; "" when none.
std::string electricKitchensNote(const Document& document);

// The outer walls in the 延焼のおそれのある部分 (法2条6号: 1階 3 m・2階以上 5 m from the registered fire lines).
struct FireSpreadWall {
  ObjectId wall;
  std::string level;
  double distance = 0;  // mm, in plan, to the nearest line
  int metres = 0;
};
struct FireSpreadWalls {
  bool configured = false;  // the fire lines are registered and current
  std::vector<FireSpreadWall> walls;
  int unregistered = 0;  // lane lawsafe1: the sides of the site that are no fire line (the walls there are not looked at)
};
FireSpreadWalls fireSpreadWalls(const Document& document);

// Stage 10's rows: 外壁（延焼のおそれのある部分）, 軒裏, 屋根 by the fire zone.
std::vector<PermitCheck> fireEnvelopeChecks(const Document& document);

// docs/lanes/smallfix4.md (A8-7): the drawing set's one table of the 延焼のおそれのある部分: the outer walls in it (one
// row each, with the construction chosen and the state of stage 10's 外壁 row), the eaves (one row) and the openings
// (fireSpreadTable's rows), under the title 「外壁・軒裏・開口部の延焼確認」. Without walls or eaves to compare (no fire
// zone asking for them, no wall in the 延焼のおそれのある部分): the openings' table as it was (「外壁開口部の延焼確認」).
struct FireSpreadStudy;
draw::Table fireSpreadSheetTable(const Document& document, const FireSpreadStudy& study);

// Words to write on an elevation looking from `toViewer` (the side seen): on each outer wall in the 延焼のおそれの
// ある部分 facing it, its construction as chosen; only when a construction is chosen.
struct FireElevationLabel {
  std::string text;
  // Lane drawreview5: where its leader may point: on what it names (`on`: the wall, or the roof whose underside it is) and
  // within the range (fireSpreadAreas), the largest part's middle first; none: nothing of it in the range to point at.
  struct Place {
    gp_Pnt at;
    ObjectId on;
  };
  std::vector<Place> places;
};
// Lane drawreview5: the same words as a note of the drawing, when none of its places is seen: no leader to somewhere else.
std::string fireElevationNote(const std::string& text);
std::vector<FireElevationLabel> fireElevationLabels(const Document& document, const gp_Dir& toViewer);

// docs/lanes/firedraw.md (A8-7): the 延焼のおそれのある部分 on an elevation looking from `toViewer`: on each outer wall
// facing it, the parts of its outer face within 3 m (the 1st storey's band of heights) or 5 m (the 2nd storey and up)
// in plan of a registered fire line (法2条6号 本文; the angle of 令和2年国交省告示第197号 (法2条6号ロ) is not used: the
// plain distances, which 国住指第3958号 第1の3 allows). One shape per wall, storey band and stretch (lane houses3: its top
// follows a 妻 wall's slope); nothing when
// the fire lines are not registered or have changed.
struct FireSpreadArea {
  ObjectId wall;
  std::string level;  // the storey's name (its band of heights)
  int metres = 0;     // 3 or 5
  std::vector<gp_Pnt> corners;  // on the wall's outer face: bottom left, bottom right, then along the top from the right (world)
};
std::vector<FireSpreadArea> fireSpreadAreas(const Document& document, const gp_Dir& toViewer);

// docs/lanes/firedraw.md (A8-6): the outer walls' layers against the chosen fire construction (告示1359号 第1第1号ロ・ホ):
// the outside finish named in the option (窯業系サイディング・モルタル・木片セメント板・土塗壁…) with its least thickness,
// the inside board (せっこうボード) and the fill insulation where the option names them. A layer is compared by its
// name, as written in the wall's type; a difference is 要確認 (the names are the person's words), never 規定外.
struct FireLayerIssue {
  ObjectId wall;
  std::string text;  // what differs (Japanese)
};
struct FireLayerReview {
  std::string state;  // "" no wall option chosen / "対象外" (a 準耐火・認定 option: not by the layers) / "参考値内" / "要確認"
  std::string compared;  // what the option asks of the layers (Japanese)
  std::vector<FireLayerIssue> issues;
  int walls = 0;  // outer walls compared
};
FireLayerReview fireLayerReview(const Document& document);
// The row 外壁の層と防火の仕様 of stage 10 (after the three rows of fireEnvelopeChecks).
PermitCheck fireLayerCheck(const Document& document);

}  // namespace sbr::doc
