#pragma once

// Lane light1 (docs/lanes/light1.md, docs/428 P4): the lights, switches, outlets and air conditioners a person places, the
// usual set offered for a room, and the 電灯・コンセント図 of the construction set. No wiring routes.
//
// - Each is a device (docs/334: Modeler::placeDevice, a point object with its kind) of a kind of lightDeviceKinds(), with
//   attributes of its own: device_count (口数・連数), device_earth, device_weatherproof, device_product, device_front (the
//   way it faces, off its wall), device_guide (its height or count is still the usual one, 目安) and, on a light,
//   light_switches (the switches that work it). They are on no plan of the permit set (makeView leaves them out there);
//   only a plan with ViewSpec::electrical draws them.
// - fitLightDevice finds the wall face or the ceiling that suits the kind, clear of doors and windows; the screen's tool
//   and the commands use the same function.
// - proposeRoomDevices gives a room's usual devices by its kind and size. Every count and height in it that is a habit
//   and no rule says 目安 and where it comes from; nothing is placed until the person says so.

#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Vec2d.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;
class Modeler;

struct LightDeviceKind {
  std::string key, label;
  std::string place;   // ceiling / wall / ground / floor (lane fitout1: in the room's floor) / site (lane exterior3: outside, ExteriorDevices.h)
  std::string group;   // light / switch / outlet / air / signal (lane refcompare5: intercoms, the water heater's remote)
  double height = 0;   // the usual height of its middle above the floor (mm, 目安); a ceiling's: 0
  std::string basis;   // where that height comes from
};
const std::vector<LightDeviceKind>& lightDeviceKinds();
const LightDeviceKind* lightDeviceKind(const std::string& kind);
bool isLightDeviceKind(const std::string& kind);
bool isPowerOutlet(const std::string& kind);  // lane fitout1: コンセント, in the wall, the floor or a piece of furniture

// ---- what is placed

struct LightDevice {
  ObjectId id;
  std::string kind;
  gp_Pnt position;             // world: on the wall's face or the ceiling; the outdoor unit's middle on the ground
  std::optional<gp_Dir> front;  // the way it faces (off its wall); none: not on a wall
  int count = 1;               // 口数 (outlets), 連数 (switches)
  bool earth = false, weatherproof = false;
  std::string product, note;
  bool guide = false;          // its height or count is still the usual one (目安), not the person's
  bool proposed = false;       // lane refcompare4: put from the rooms' kinds (案), its place and number not yet a person's
  std::string circuit;         // lane refcompare5: the 分電盤's circuit it is on (Switchboard.h); "": not given
  std::string use;             // lane refcompare5: what it is for (冷蔵庫, エアコン専用); "": general or not given
  std::vector<ObjectId> switches;  // a light's switches that are there (gone ones are left out)
};
std::vector<LightDevice> lightDevicesIn(const Document& document);

// Placing and changing: one undo step each; refused in words (nothing changed). Keys not given stay.
struct LightDeviceInput {
  std::string kind;  // placing only
  std::optional<gp_Pnt> position;
  std::optional<gp_Dir> front;
  std::optional<int> count;
  std::optional<bool> earth, weatherproof, guide;
  std::optional<bool> proposed;  // lane refcompare4: 案; false: a person has looked at it
  std::optional<std::string> product, note;
  std::optional<std::string> circuit, use;  // lane refcompare5
};
// Lane refcompare5: a use whose outlet is usually the only one of its circuit (エアコン・冷蔵庫・洗濯機・調理家電 …).
bool dedicatedOutletUse(const std::string& use);
Result<ObjectId> placeLightDevice(Modeler& modeler, const LightDeviceInput& input);
Status changeLightDevice(Modeler& modeler, const ObjectId& id, const LightDeviceInput& input);
// The switches that work these lights, instead of the ones they had ({}: none).
Status setLightSwitches(Modeler& modeler, const std::vector<ObjectId>& lights, const std::vector<ObjectId>& switches);
// イ, ロ, ハ…: a letter for every different set of switches in the house; by object: a light's letter, a switch's letters.
std::map<ObjectId, std::string> lightCircuitLetters(const Document& document);

// ---- where they go

// The rooms and walls of the model as the placing reads them (made once, used for every move of the cursor).
struct LightRoom {
  ObjectId id;
  std::string name, kind, level;  // kind: a code of roomKinds(), may be empty
  int storey = -1;
  double floorZ = 0;              // its floor (the storey's FL and the room's own offset)
  double ceilingZ = 0;
  bool ceilingGiven = false;      // false: FL + 2,400 taken
  double areaM2 = 0;
  std::vector<gp_Pnt> outline;    // the wall faces (内法) when known, else the walls' centres
  std::vector<gp_Pnt> centre;
  bool inner = false;
};
// Lane exterior3 (ExteriorDevices.h): one face of a 門柱 or a 塀, from its start along its length, seen from above.
struct StandFace {
  std::string name;  // 「門1 門柱」
  gp_Pnt from;
  gp_Dir along{1, 0, 0}, out{0, 1, 0};
  double length = 0, topMm = 0;  // topMm: its top over the ground; 0: not given
};

struct LightModel {
  struct Opening {
    gp_Pnt middle;  // in the middle of the wall
    gp_Dir normal;  // the face it was cut from
    double width = 0, bottom = 0, top = 0, depth = 0;
    bool door = false;      // a way through, its sill on the floor
    int latch = 0;          // the side of the door's handle along Z × normal: +1 / -1; 0: not known
  };
  struct Fixture {
    std::string kind;
    std::vector<gp_Pnt> outline;
    double height = 0;
  };
  std::vector<std::pair<std::string, double>> storeys;  // name, FL; from the lowest
  std::vector<LightRoom> rooms;
  std::vector<Opening> openings;
  std::vector<Fixture> fixtures;
  std::vector<gp_Pnt> vents;  // the other devices there are (vents, fans, hoods, detectors): nothing is put over them
  double groundZ = 0;
  std::vector<StandFace> stands;  // lane exterior3: the 門柱 and 塀: what is on one has its height from the ground

  int storeyAt(double z) const;  // the storey whose floor is at or under z (-1: under the lowest)
  const LightRoom* roomAt(const gp_Pnt& p) const;  // by plan and height
  const LightRoom* roomOf(const LightDevice& device) const;  // a wall's device: the room it faces
  double heightOf(const LightDevice& device) const;  // above the floor of its room, else of its storey; ground: 0
  int storeyOf(const LightDevice& device) const;     // the outdoor unit on the ground: the lowest
};
LightModel lightModel(const Document& document);

struct LightFit {
  gp_Pnt position;
  std::optional<gp_Dir> front;
  ObjectId room;      // empty: outside
  double height = 0;  // above the floor
  std::string said;   // what was done, for the status line
};
// `pick`: the place on the floor plane pointed at (its z the storey's FL). `height`: above the floor (else the usual one).
Result<LightFit> fitLightDevice(const LightModel& model, const std::string& kind, const gp_Pnt& pick,
                                std::optional<double> height = std::nullopt);
// `count` along the line from-to, both ends taken, each fitted (two at one place: one).
Result<std::vector<LightFit>> fitLightRow(const LightModel& model, const std::string& kind, const gp_Pnt& from, const gp_Pnt& to,
                                          int count, std::optional<double> height = std::nullopt);

// ---- from the room

struct RoomDeviceRow {
  std::string key;      // "1", "2" …: names the row when it is edited
  std::string kind, purpose;  // purpose: 「冷蔵庫」「室の出入口の脇」…
  gp_Pnt position;
  std::optional<gp_Dir> front;
  double height = 0;
  int count = 1;
  bool earth = false, weatherproof = false;
  bool on = true;       // offered ticked
  std::string basis;    // 目安：… (where the height, the count or the place comes from)
  std::vector<std::string> switches;  // a light: the rows of the switches that work it
};
struct RoomDeviceProposal {
  ObjectId room;
  std::string name, kind;
  double areaM2 = 0;
  std::vector<RoomDeviceRow> rows;
  std::vector<std::string> notes;
};
// A row's height (from the room's floor) changed: its place goes up or down with it.
void setRowHeight(RoomDeviceRow& row, double height);
Result<RoomDeviceProposal> proposeRoomDevices(const Document& document, const ObjectId& room);
// The rows that are `on`, placed and joined to their switches: one undo step. A height or a count the person changed is
// theirs, no 目安 (`edited`: the rows' keys).
// `proposed` (lane refcompare4): they stay marked 案 until a person confirms them (confirmLightDevices).
Result<std::vector<ObjectId>> applyRoomDevices(Modeler& modeler, const RoomDeviceProposal& proposal,
                                               const std::set<std::string>& edited = {}, bool proposed = false);

// Lane refcompare4 (docs/lanes/refcompare4.md): the whole house at once, for a house without lights and outlets. The rooms
// with something to offer, from the lowest storey; nothing is placed by asking.
std::vector<RoomDeviceProposal> proposeHouseDevices(const Document& document);
// Those rooms' usual devices put, one room after another (each room's offered again with what the rooms before got), every
// one marked 案: one undo step. The devices there already stay, and their kinds are not offered again.
Result<std::vector<ObjectId>> applyHouseDevices(Modeler& modeler, const std::vector<ObjectId>& rooms);
// A person has looked at them: no longer 案 (a height that is still the usual one stays 目安). One undo step; how many were.
Result<int> confirmLightDevices(Modeler& modeler, const std::vector<ObjectId>& ids);
int proposedLightDevices(const Document& document);
// What a sheet says of `count` devices still 案; empty for none.
std::string proposedDevicesNote(int count);
// Lane drawreview5: the devices of a storey (LightModel::storeys) whose height or count is still the usual one, each once, and what
// the 電灯・コンセント図 and the 展開図 both say of them; empty for none.
int guideDevicesOn(const Document& document, const LightModel& model, int storey);
std::string guideDevicesNote(int count);

// ---- the drawing

// "1FL 電灯・コンセント図"
std::string electricalPlanTitle(const std::string& storey);
bool isElectricalSheet(const std::string& name);
extern const char* const kLightTableTitle;
// The devices of the house by kind, make and height: 数・品番・室. No rows: none placed.
// `inFull` (lane refcompare5, the construction set's): the outlets' uses too.
draw::Table lightDeviceTable(const Document& document, bool inFull = false);

// A device's symbol for the legend ("light:<order>.<variant>", draw::lightSample) and what the legend says it is.
std::pair<std::string, std::string> lightLegend(const LightDevice& device);

// The storey's devices as drawn: symbols (black, on the view's plane), where they are, and their words.
struct ElectricalPlan {
  std::vector<draw::Item> items;
  std::vector<gp_Pnt2d> points;
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> blanks;  // the words' boxes, where the plan's lines stop
  std::vector<std::pair<std::string, std::vector<gp_Pnt2d>>> rooms;  // the rooms' names and outlines on the plan
  std::set<std::size_t> proposedRooms;  // lane refcompare4: of those, the ones with devices still 案: 「（案）」 by the name
  std::set<std::string> symbols;  // for the legend: "light:<order>.<variant>|words"
  std::vector<std::string> notes;
  // Lane ceiling2, with ViewSpec::electricalInFull only: the lights' distances from the walls and from one another, the
  // lines from the switches to the lights they work (which switch works which: no wiring route), and what those keep to.
  std::vector<draw::DimensionMark> dimensions;
  std::vector<draw::Item> dimensionItems;  // where the distances' lines and values will be: the words keep off them
  std::vector<draw::Item> links;
};
ElectricalPlan electricalPlan(const Document& document, const draw::ViewSpec& spec);
// The plan under them made light (its lines grey, only the rooms' names of its words), and the words and notes added.
void finishElectricalPlan(const Document& document, const ElectricalPlan& plan, draw::View& view);
// Lane refcompare5: the building's plan under the construction set's services plan made light in the same way, before the
// pipes are drawn. What stays black (the fixtures, the services' points) comes with rgb 0 and goes back to its pen's own.
void paleServicesUnderlay(const Document& document, draw::View& view);

}  // namespace sbr::doc

namespace sbr::draw {
// The symbol of a variant ("outlet.2.E.WP") with its wall's face at `at`, facing `front`; `unit`: mm per paper mm.
std::vector<Item> lightSymbol(const std::string& variant, const gp_Pnt2d& at, const gp_Vec2d& front, double unit);
// The legend's sample of "light:<order>.<variant>", its middle at `at`.
std::vector<Item> lightSample(const std::string& key, const gp_Pnt2d& at, double unit);
}  // namespace sbr::draw
