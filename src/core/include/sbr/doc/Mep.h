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
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;
struct Command;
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

// Lane mep1 段 2: the basis the person takes for the drain's sizes and slopes (none in 令第129条の2の4 nor 昭50建告第1597号).
struct DrainSlopeRule {
  double maxDiameter = 0;  // mm: the rule holds for sizes up to this
  std::string minSlope;    // "1/50"
};
struct DrainBasis {
  std::string name, source;
  std::vector<DrainSlopeRule> slopes;
  bool empty() const { return name.empty() && source.empty() && slopes.empty(); }
};

// Lane refcompare5 (Switchboard.h): the 分電盤's circuits, as a person gives them; which devices are on one is kept on them.
struct SwitchboardCircuit {
  std::string name;  // "1", "A1"
  std::string use, voltage, breaker, note;  // "": not given
  bool proposed = false;  // put from the uses and storeys (案), not yet a person's
};
struct Switchboard {
  std::string main, spare;  // 主幹 ("60A"), 予備回路 ("3")
  std::vector<SwitchboardCircuit> circuits;
  bool empty() const { return main.empty() && spare.empty() && circuits.empty(); }
};

struct PlumbingData {
  std::vector<PipeMaterial> materials;
  std::map<std::string, std::string> spec;  // key of plumbingSpecItems() -> as given
  ElectricalService electrical;
  DrainBasis drainBasis;  // lane mep1 段 2
  Switchboard board;  // lane refcompare5
  bool empty() const { return materials.empty() && spec.empty() && electrical.empty() && drainBasis.empty() && board.empty(); }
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
  gp_Pnt at;                    // lane sheeteyes2: where its taps and drain are (a kitchen: the sink), on the floor
  std::vector<gp_Pnt> outline;  // its plan outline
  bool hot = false, hotGiven = false;
  bool reheat = false;  // a unit bath with a water heater: 追焚き
  DrainTarget drain;
  FixtureDetails details;  // lane refcompare5: where its tap and drain come up, its product as ordered
  // Lane detailrest2: where a pipe to its tap and one from its drain end: the place given, else as before (`at`).
  gp_Pnt tapEnd() const { return details.tapAt.value_or(at); }
  gp_Pnt drainEnd() const { return details.drainAt.value_or(at); }
  gp_Pnt reheatEnd() const { return details.reheatAt.value_or(at); }  // lane detailrest3
};
// The drainage points that take a fixture's drain (汚水ます・公共ます・マンホール; not 雨水ます), with their names.
struct DrainBasin {
  int number = 0;  // its place in the site's drainage points (from 1)
  std::string kind, name;
  std::array<double, 2> at{};
};
std::vector<DrainBasin> drainBasins(const Document& document);
// Lane auditfix2: the basin each one runs to (by number), down the 汚水管・合流管 of the site's drainage it stands on; a basin on
// no pipe, or the last on its pipe, is not in it.
std::map<int, int> drainBasinsDownstream(const Document& document);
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
  std::vector<SystemNode> rain;        // lane auditfix1: 雨水の放流先 ← 雨水ます ← 竪樋, apart from the sewage (its missing ones 未入力)
  std::vector<SystemNode> electrical;  // 受電点 → 電力量計 → 分電盤
  std::vector<std::string> notes;      // what is missing, in words
  std::string end;                     // 配管設備の末端の連結先 (公共下水道 …); empty: not given
};
PlumbingSystem plumbingSystem(const Document& document);
// base504: the 給湯器 placed that burn gas, as the words given for the hot water say (its own note, the 給湯の方法, the 機器表): a gas
// pipe goes to them too. Words that name an electric one with the gas (エコキュート) are not taken for gas.
std::vector<ObjectId> gasHeaters(const Document& document);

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
// The height a services plan cut at cutZ looks down to (docs/467 §5): on the lowest storey to the ground and under it, where the
// water and gas meters, the stop valve and an outdoor water heater stand; else the depth the plan sees.
double mepPlanLowest(const Document& document, double cutZ, double depth);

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
// Lane refcompare5: the construction set's 衛生器具表 (to order and to bring the pipes up by): a row per kind, product, part
// number and accessories; no rows without a fixture. Not one of the permit's sheets (isMepSheet).
extern const char* const kFixtureTableTitle;
draw::Table fixtureTable(const Document& document);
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
// "mep_mark:drain", "mep_mark:reheat"), `unit` 1 mm on paper; empty for other kinds. Lane marks1: the site's drainage too
// ("mep_mark:" + a drainage point's kind, "mep_mark:septic_tank"): one sign on the site plan, the services plans, the 系統図, the
// roof plan and in the legend.
std::vector<Item> mepSymbol(const std::string& kind, const gp_Pnt2d& at, double unit);
// The fixtures' marks' legend rows (key, words).
const std::vector<std::pair<std::string, std::string>>& mepMarkKinds();
// Lane marks1: a pipe's or a cable's line by what it carries (runSystems): its dashes (Item::dash), width and colour, and the
// line itself from a to b with the strokes or the letter that belong to it, the line open round the letter: the plans', the
// 系統図's and the legend's.
Item pipeStyle(const std::string& system);
std::vector<Item> pipeLine(const Item& style, const gp_Pnt2d& a, const gp_Pnt2d& b, double unit, bool lettered = true);
// The half sizes (paper mm) of the box a symbol with words in it keeps clear of the plan's lines; {0, 0}: none.
std::pair<double, double> mepSymbolClear(const std::string& kind);
}  // namespace sbr::draw

// ---- Lane mep1 段 2 (docs/lanes/mep1.md §10): the runs of the pipes and the cables (MepRun.cpp)
namespace sbr::doc {

// A run is a polyline (world mm) with kind=pipe_run and its system, size, place, slope and the two things it joins
// (from: upstream / the supply's side; to: downstream / the fixture's side for a supply). Drawn only on the services
// plans; not part of any area, wall or frame.
struct PipeRun {
  ObjectId id;
  std::string system;            // runSystems()
  std::string size, place, slope, note;
  std::string from, to;          // a fixture's / device's id, "basin:N", or "" (not joined)
  std::vector<gp_Pnt> points;    // world
  bool proposed = false;         // made by proposePipeRoutes and not changed since
  double length = 0;             // mm along the line
  double run = 0, drop = 0;      // horizontal length and the fall from the first point to the last (mm)
  std::string sleeve, sleeveBars;  // lane elevparts1: the sleeve where it goes through the foundation (「150φ」) and the bars round it, as given
};
// pipeSystems(), power (電気配線) and, lane refcompare5, duct (ダクト) and refrigerant (冷媒管); lane detailrest3, reheat
// (追焚き管: the pair from the heater to a bath's 循環口, one run for the two).
const std::vector<std::pair<std::string, std::string>>& runSystems();
// Lane refcompare5: a duct or a refrigerant line: on the 換気・空調図 (AirPlan.h) only, never on the services plans.
bool isAirRun(const std::string& system);
std::string runSystemLabel(const std::string& system);
std::vector<PipeRun> pipeRunsIn(const Document& document);
std::vector<PipeRun> serviceRunsIn(const Document& document);  // lane refcompare5: those of the services plans (isAirRun left out)
bool isPipeRun(const Object& object);
std::optional<double> pipeDiameterOf(const std::string& size);  // 「75φ」「VP100」「20A」: its number (mm)

// Lane detailrest3 (PipeClash.cpp): a place where a pipe's way (not the cables, ducts and refrigerant lines) goes through the
// foundation's stem, a column, a beam or a bearing wall. Named only: no way is changed, nothing of the structure is judged.
struct PipeClash {
  int number = 0;              // 当1 …: on the services plans and in the table; 0: a sleeve's (below)
  // Lane drawfix2: a hole through the foundation's stem is the sleeve of the foundation's table, by its number there (S1 …), one
  // for all the pipes in it. Told here only while its diameter or its bars are not given.
  int sleeve = 0;
  ObjectId run, member;        // member: empty for a bearing wall (an interval of the wall calculation)
  std::vector<ObjectId> runs;  // all of them (one but for a sleeve with several pipes)
  std::string kind;            // stem / column / beam / bearing_wall
  std::string pipe, way;       // 「排水管 75φ」, 「洗面台（洗面室） → 汚1」
  std::string memberWords, place, height, decide;  // 「土台」, on the grid, 「1FL−100」 (the centre line), what is to be decided
  gp_Pnt at;
  double inside = 0;           // mm of the centre line in it; 0: only the pipe's side is
  bool sized = false;          // the pipe's size is given (else its centre line alone was looked at)
  std::string name() const { return sleeve > 0 ? "S" + std::to_string(sleeve) : "当" + std::to_string(number); }
};
std::vector<PipeClash> pipeClashes(const Document& document, const ObjectId& only = {});  // only: one run's
std::string pipeClashWords(const PipeClash& clash);  // 「土台（X3・Y2、1FL−100）」
std::string pipeClashSummary(const std::vector<PipeClash>& clashes, std::size_t most);  // each named with its place
std::string pipeClashGroups(const std::vector<PipeClash>& clashes);  // 「排水管 75φと基礎の立上り（当1〜当7）、…」: a sheet's note
inline constexpr const char* kPipeClashTitle = "配管と構造の当たり";
draw::Table pipeClashTable(const Document& document);  // the construction set's; no rows: none

struct PipeRunInput {
  std::string system;
  std::vector<gp_Pnt> points;
  std::string size, place, slope, note, from, to;
  bool proposed = false;
  std::string sleeve = {}, sleeveBars = {};  // lane elevparts1
};
// Lane detailrest2: the end of a run (the first point when `start`) moved in plan to `to`, its riser there with it and the legs
// before kept square. A riser's top takes the height of `to` when `height`. A run with no length in plan stays.
// False: it cannot be done (no length in plan, or none left), the points as they were.
bool moveRunEnd(std::vector<gp_Pnt>& points, bool start, const gp_Pnt& to, bool height);
// The runs joined to a fixture (or a device: a heater, a meter) that `step` moved, turned, mirrored or gave other places: an end
// that was at its tap (drain), its middle or its sink goes to where that is now; an end put elsewhere by a person stays. Joined to
// one the step deleted: the end stays where it is, joined to nothing. As they shall be, not yet rebuilt; nothing locked.
std::vector<Object> runsFollowing(const Document& document, const Command& step);
// How many runs `step` left joined to nothing at an end, and that in words ("" for none), for the screen and the AI's notes.
int runsCutLoose(const Command& step);
std::string runsCutLooseText(int count);
// Lane codereview14: the runs a step took off a thing it moved, because they could not go along.
int runsLeftBehind(const Command& step);
std::string runsLeftBehindText(int count);
// A copied run: its ends join the copies of what they joined (`copyOf`), or what is there now, or nothing. Whether it changed.
bool rejoinCopiedRun(const Document& document, Object& run, const std::map<ObjectId, ObjectId>& copyOf);
// A run drawn (or proposed); an end joined to a fixture whose tap (drain) has a place given goes there. Its ends joined to what is within 400 mm of them in plan when from / to are not given.
// One undo step. Refused in words.
Result<ObjectId> addPipeRun(Modeler& modeler, const PipeRunInput& run);
struct PipeRunChange {
  std::optional<std::string> system, size, place, slope, note, from, to;
  std::optional<std::vector<gp_Pnt>> points;
  std::optional<std::string> sleeve, sleeveBars;  // lane elevparts1
};
// One undo step; the run is no longer a proposal (the person's).
Status changePipeRun(Modeler& modeler, const ObjectId& id, const PipeRunChange& change);

// The routes the app proposes from the connections (plumbingSystem): each fixture's drain to its stack or basin, a
// stack down and out to its basin, the water from the stop valve (else the meter) and the hot water from the heater
// to each fixture, the gas from the meter to each gas cock, the electricity from the service point to the meter and
// the board. Square to the axes (x first, then y), under the floor (FL−300 on the lowest storey, FL−150 above) for the
// pipes, at FL+2,400 for the cables. Level (no fall): the slope is the person's (set it, or draw the fall).
// `systems`: the ones wanted (empty: all). Nothing is written.
struct RouteProposal {
  std::vector<PipeRunInput> runs;
  std::vector<std::string> systems;  // the ones asked for (empty: all)
  std::vector<std::string> notes;
};
RouteProposal proposePipeRoutes(const Document& document, const std::vector<std::string>& systems = {});
// The proposal written (one undo step): the runs proposed before and not changed since are taken away first, of the
// systems asked for only (the water proposed before stays when only the drain is proposed again).
Result<std::vector<ObjectId>> applyPipeRoutes(Modeler& modeler, const RouteProposal& proposal);

// The drain's calculation sheet (表一（十）「排水のための配管設備の容量及び傾斜並びにそれらの算出方法」). Neither 令第
// 129条の2の4 第3項 第一号 (「排出すべき雨水又は汚水の量及び水質に応じ有効な容量、傾斜及び材質を有すること」) nor 昭50建告
// 第1597号 第2 gives a size or a slope; so each drain run is set against the basis the person gives (its name, source
// and minimum slopes by size, e.g. a city's 排水設備の指針), else 未評価.
DrainBasis drainBasisOf(const Document& document);
Status setDrainBasis(Modeler& modeler, const DrainBasis& basis);
struct DrainCalcRow {
  ObjectId run;
  std::string section, level, size, slope;  // as given
  std::optional<double> diameter;           // read from size (mm)
  std::optional<double> slopeGiven;         // read from slope (fall / run)
  std::optional<double> slopeDrawn;         // the line's own fall / run when it falls
  int fixtures = 0;                         // the fixtures that drain through it
  std::string fixtureNames;
  std::string required;                     // the basis's minimum slope for its size
  std::string state, details;               // 入力した基準の値内 / 入力した基準より緩い / 未入力 / 未評価
};
std::vector<DrainCalcRow> drainCalculation(const Document& document);
draw::Table drainCalculationTable(const Document& document);
// Lane tablefix (docs/lanes/tablefix.md 8, PipeMaterialMatch.cpp): the pipes' materials of the 構造の仕様 (仕様表) against the
// rows of the 使用材料表, by kind (給水・給湯管: 引込み管・給水管・給湯管, 排水管). No row where one of the two is not given.
struct PipeMaterialMatch {
  std::string what;                   // 給水・給湯管 / 排水管
  std::string state;                  // 一致 / 食い違い / 未評価 (words not read as a kind)
  std::string onlySpecs, onlyTable;   // the kinds only one of the two names
  std::string text;                   // for a person; empty when they agree
};
std::vector<PipeMaterialMatch> pipeMaterialMatches(const Document& document);
extern const char* const kDrainCalcTitle;  // 排水のための配管設備の容量及び傾斜の計算書
std::string pipeRunsJson(const Document& document);
std::string routeProposalJson(const RouteProposal& proposal);

}  // namespace sbr::doc
