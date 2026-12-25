#pragma once

// Lane refcompare5 (docs/lanes/refcompare5.md): the circuits of the 分電盤. Which circuit a light or an outlet is on is kept
// on the device (LightDevice::circuit); what a circuit is (its use, voltage, breaker, as a person gives them) is kept with
// the building services' inputs (PlumbingData::board, Mep.h). No wiring route, no load worked out, nothing judged.

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"

namespace sbr::doc {

extern const char* const kSwitchboardTitle;  // 分電盤の回路表

// A light, a power outlet or an intercom's main unit: what is on a circuit of its own or with others. (A switch is on its
// lights', an air conditioner on its outlet's.)
bool takesCircuit(const LightDevice& device);

struct CircuitRow {
  SwitchboardCircuit circuit;    // the name alone when nothing more is given
  std::vector<LightDevice> devices;
  std::vector<std::string> rooms;  // "1FL 居間"
  std::string what;              // 照明 3・コンセント 2
};
struct SwitchboardInfo {
  Switchboard given;
  std::vector<CircuitRow> rows;  // 1, 2 … 10, then the names that are no number
  std::vector<LightDevice> without;
};
SwitchboardInfo switchboardOf(const Document& document);

// The circuits' own words changed (a circuit not there yet is added; one with `remove` goes, its devices without one), the
// main breaker's and the spares'; the devices put on their circuit. One undo step; refused in words.
struct CircuitChange {
  std::string name;
  std::optional<std::string> use, voltage, breaker, note;
  std::optional<bool> proposed;
  std::vector<ObjectId> add;
  bool remove = false;
};
Status changeSwitchboard(Modeler& modeler, const std::vector<CircuitChange>& changes, const std::optional<std::string>& main = std::nullopt,
                         const std::optional<std::string>& spare = std::nullopt, const std::vector<ObjectId>& off = {});

// The devices without a circuit put on some, as a start: one each for what is named as a dedicated use, a storey's lights
// together, the other outlets of a storey some at a time. Habits, no rule's: marked 案, voltage and breaker left 未入力.
std::vector<CircuitChange> proposeCircuits(const Document& document);
extern const char* const kCircuitProposalBasis;
// A person has looked at these circuits ({}: all).
Result<int> confirmCircuits(Modeler& modeler, const std::vector<std::string>& names = {});

draw::Table switchboardTable(const Document& document);
// ① … ⑳, else （21）, （A）.
std::string circuitMark(const std::string& name);

}  // namespace sbr::doc
