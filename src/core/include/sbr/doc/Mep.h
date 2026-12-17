#pragma once

// Lane mep1 (docs/lanes/mep1.md): the building services drawings of a 新 2 号 house's permit (規則第1条の3 第4項 表一
// (三)(五)(十); e-Gov 2026-12-17), stage 1: the points, the tables and the system diagrams, without the pipes' routes
// (stage 2).
//
// - The points are devices (docs/334: Modeler::placeDevice, a point object with its kind), of more kinds: the
//   electricity's 受電点・電力量計・分電盤 (表一（五）「常用の電源…の種類及び位置」), the water's 水道メーター・止水弁
//   (表一（十）系統図「給水管の止水弁の位置」), the drain's 通気管・排水トラップ・掃除口・排水立て管 (同「排水トラップ、
//   通気管等の位置」) and the gas's ガスメーター・ガス栓 (同 各階平面図「ガス栓…の位置」).
// - Each sanitary fixture (Fixtures.h) drains to a basin of the site's drainage (SiteDrainage.h) or a drain stack: the
//   nearest one unless the person chose (its attribute mep_drain_to); a fixture on an upper storey drains to the nearest
//   drain stack when there is one. Whether it has hot water is by its kind (a toilet and a washing machine pan cold
//   only), unless the person said (mep_hot).
// - The 配管設備の使用材料表 (材料の種別) and the 配管設備の仕様書 (the nine things 表一 names), the 常用の電源の種類 and
//   the way the electricity comes in, as given: kept as JSON in the document's settings (DocumentSettings::plumbing),
//   one undo step per change. Nothing is filled in by guess: what is not given is 未入力.
// - The drawing set's sheets: 給排水衛生・電気設備図 per storey (the MLIT manual's 作成例 (11) draws both on one plan;
//   確認申請・審査マニュアル 本編 p.58-59), 配管設備の系統図, 電気設備の構造詳細図（受電設備の配線）, 配管設備の使用材料表
//   and 配管設備の仕様書. None of it is a judgement of the design: mepReview says what is given (未入力 / 入力済み /
//   要確認), never that it passes.

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Vec2d.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;
class Modeler;

// ---- the points (device kinds; Modeler::deviceKinds lists them after the docs/334 ones)

struct MepDeviceKind {
  std::string key, label;
  std::string system;  // electrical / plumbing / gas
};
const std::vector<MepDeviceKind>& mepDeviceKinds();
bool isMepDeviceKind(const std::string& kind);
// electrical / plumbing / gas for the kinds above; "plumbing" for the water heater (給湯); "" for the others.
std::string mepSystemOf(const std::string& kind);
// The system's words (電気 / 給排水 / ガス).
std::string mepSystemLabel(const std::string& system);
// Where the screen puts one above the floor it is put on (mm): a distribution board 1,800, a meter 1,500 ...; 0 on the
// floor or the ground. Not a rule: the person moves it (change_device).
double mepDeviceHeight(const std::string& kind);

// ---- what the person gives (settings)

struct PipeMaterial {
  std::string system;    // pipeSystems(): service / water / hot_water / drain / vent / gas
  std::string place;     // where it runs, as given (屋外埋設・床下・壁内 …); may be empty
  std::string material;  // 材料の種別 (required)
  std::string diameter;  // as given ("20φ", "75・100"); may be empty
  std::string measure;   // 保温・防露・防食などの措置, as given; may be empty
  std::string source;    // where the person read it (仕様書・メーカー資料); may be empty
};
// key, label (引込み管 / 給水管 / 給湯管 / 排水管 / 通気管 / ガス管)
const std::vector<std::pair<std::string, std::string>>& pipeSystems();
std::string pipeSystemLabel(const std::string& system);

// The 配管設備の仕様書's items, in 表一（十）'s order and words (規則第1条の3 第4項 表一（十）「配管設備の仕様書」).
struct PlumbingSpecItem {
  std::string key, words;
  std::string example;  // the manual's 作成例 wording where it has one (shown as an example, never filled in)
};
const std::vector<PlumbingSpecItem>& plumbingSpecItems();

struct ElectricalService {
  std::string supply;   // 常用の電源の種類 (e.g. 単相3線式 100V/200V), as given
  std::string service;  // how it comes in (架空引込み・地中引込み …), as given
  std::string note, source;
  bool empty() const { return supply.empty() && service.empty() && note.empty() && source.empty(); }
};

struct PlumbingData {
  std::vector<PipeMaterial> materials;
  std::map<std::string, std::string> spec;  // key of plumbingSpecItems() -> as given
  ElectricalService electrical;
  bool empty() const { return materials.empty() && spec.empty() && electrical.empty(); }
};
PlumbingData plumbingOf(const Document& document);
PlumbingData plumbingFromJson(const std::string& json);
// The JSON as kept, checked (systems, one line each, at most 100 characters, a material in every row, the spec's keys
// known). "{}" for nothing.
Result<std::string> normalizePlumbing(const std::string& json);
std::string plumbingToJson(const PlumbingData& data);

// One undo step each; refused in words (nothing changed).
Status setPipeMaterials(Modeler& modeler, const std::vector<PipeMaterial>& rows);
// The keys given change ("" takes one away), the rest stay.
Status setPlumbingSpec(Modeler& modeler, const std::map<std::string, std::string>& items);
Status setElectricalService(Modeler& modeler, const ElectricalService& service);

// ---- the fixtures' connections

// Where a fixture's drain goes. `key`: "basin:N" (the N-th point of the site's drainage, from 1) or a drain stack's
// object id; empty: nowhere (nothing to drain to).
struct DrainTarget {
  std::string key, name;  // name: 汚水ます No.2 / 排水立て管（PS1）
  bool stack = false;
  bool given = false;    // chosen by the person (else the nearest)
  bool missing = false;  // chosen, but it is no longer there (nothing then)
};
struct FixturePlumbing {
  ObjectId id;
  std::string kind, label;  // the fixture's kind and its words (便器 …)
  std::string room, level;  // its room's name and storey (empty: not known)
  gp_Pnt position;
  bool hot = false, hotGiven = false;
  bool reheat = false;  // a unit bath with a water heater: 追焚き
  DrainTarget drain;
};
// The drainage points that take a fixture's drain (汚水ます・公共ます・マンホール; not 雨水ます), with their names.
struct DrainBasin {
  int number = 0;  // its place in the site's drainage points (from 1)
  std::string kind, name;
  std::array<double, 2> at{};
};
std::vector<DrainBasin> drainBasins(const Document& document);
std::vector<FixturePlumbing> fixturePlumbing(const Document& document);
// drainTo: "auto" (the nearest), "basin:N" or a drain stack's id; hot: "auto" / "yes" / "no". One undo step.
Status setFixturePlumbing(Modeler& modeler, const ObjectId& fixture, const std::optional<std::string>& drainTo,
                          const std::optional<std::string>& hot);

// The way the water goes, from the connections only (no routes): the supply (水道 → メーター → 止水弁 → 給湯器 →
// 器具) and the drain (器具 → 立て管 → ます → 公共下水道).
struct SystemNode {
  std::string id;      // unique in the diagram
  std::string parent;  // the node it comes from (supply) / goes to (drain); empty: the root
  std::string kind;    // main / meter / stop_valve / heater / fixture / stack / basin / sewer / service / board
  std::string label;
  std::string note;    // e.g. 「未入力：…」
  bool hot = false;    // a supply node on the hot water side
};
struct PlumbingSystem {
  std::vector<SystemNode> supply, drain;
  std::vector<SystemNode> electrical;  // 受電点 → 電力量計 → 分電盤
  std::vector<std::string> notes;      // what is missing, in words
  std::string end;                     // 配管設備の末端の連結先 (公共下水道 …); empty: not given
};
PlumbingSystem plumbingSystem(const Document& document);

// ---- what is given against 表一 and the manual's checklist 11-1..11-5

struct MepReviewRow {
  std::string number;   // the manual's checklist number (11-1 …) or ""
  std::string item;     // 明示すべき事項 (表一's words)
  std::string drawing;  // the sheet it is on
  std::string state;    // 未入力 / 入力不足 / 入力済み / 要確認 / 未評価 / 対象外
  std::string details;
};
std::vector<MepReviewRow> mepReview(const Document& document);

// Whether the model has anything of the services drawings (a fixture, a services point, anything given).
bool hasMepInput(const Document& document);

// For the AI: everything above as JSON.
std::string plumbingInfoJson(const Document& document);
std::string mepReviewJson(const Document& document);

// ---- the drawing set

// The sheets' names (the plan's name with the storey: "1FL 給排水衛生・電気設備図").
std::string mepPlanTitle(const std::string& storey);
extern const char* const kPlumbingSystemTitle;    // 配管設備の系統図
extern const char* const kElectricalDetailTitle;  // 電気設備の構造詳細図（受電設備の配線）
extern const char* const kPipeMaterialTitle;      // 配管設備の使用材料表
extern const char* const kPlumbingSpecTitle;      // 配管設備の仕様書
// Whether a sheet of the set is one of these (lane submitset: they are of the 提出用 set: the permit asks for them).
bool isMepSheet(const std::string& name);
// "submission" for the sheets above, else "" (not said here).
std::string mepSheetPurpose(const std::string& name);

draw::Table pipeMaterialTable(const Document& document);
draw::Table plumbingSpecTable(const Document& document);
// The diagrams (no scale: laid out as they are, in mm on paper times `scale`).
draw::View plumbingSystemView(const Document& document, double scale);
draw::View electricalDetailView(const Document& document, double scale);
// On a services plan (ViewSpec::mep): each fixture's taps and drain marks (as the manual's legend: 混合水栓・水栓・
// 排水・追焚き) and where it drains to, the legend's rows (view.symbols) and the sheet's notes.
void addMepPlanMarks(const Document& document, const draw::ViewSpec& spec, draw::View& view);

}  // namespace sbr::doc

namespace sbr::draw {
// The services points' symbols (mepDeviceKinds) and the fixtures' marks ("mep_mark:mixed_tap", "mep_mark:tap",
// "mep_mark:drain", "mep_mark:reheat"), `unit` 1 mm on paper; empty for other kinds.
std::vector<Item> mepSymbol(const std::string& kind, const gp_Pnt2d& at, double unit);
// The fixtures' marks' legend rows (key, words).
const std::vector<std::pair<std::string, std::string>>& mepMarkKinds();
// The half sizes (paper mm) of the box a symbol with words in it keeps clear of the plan's lines; {0, 0}: none.
std::pair<double, double> mepSymbolClear(const std::string& kind);
}  // namespace sbr::draw
