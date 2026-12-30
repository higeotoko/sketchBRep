#pragma once

// docs/lanes/energy6.md §3: the last results of the 一次エネ (住宅版) as they were sent — when, the program's version, the BEI,
// the energy by use, and with them the equipment fields and the envelope's values of that moment — so that a change can be
// seen as 「前回 0.86 → 今回 0.79」, by use, beside what was changed; and an earlier setting put back (one undo step).
//
// Only answers of the program are here: nothing is estimated, and what was changed after the last send only makes that
// result old (staleHouseResult's words). The drawings, the outline and stage 9 keep to the last result sent
// (houseWebRecord), whatever is compared or put back here.

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/EnergyHouse.h"

namespace sbr::doc {

struct HouseRun {
  std::string sentAt, version, hash;                      // sentAt "" for the setting as it is now (houseRunNow)
  std::map<std::string, std::string> values;              // the answer's (houseResultLines' keys); empty for now
  std::optional<std::map<std::string, std::string>> spec;  // the fields; none for a result an earlier version of the app kept
  std::map<std::string, std::string> conditions;          // houseConditionLines' keys: the envelope, the floor areas, the region
  std::string value(const std::string& key) const;        // of values; ""
};
// The envelope's values, the floor areas and the region the XML uses (key, label, unit), as they are kept with a run.
const std::vector<HouseResultLine>& houseConditionLines();

constexpr std::size_t kHouseRunsKept = 10;
// Newest first; the first is the last result sent (houseWebRecord). A file of an earlier version: its one result.
std::vector<HouseRun> houseRuns(const Document& document);
HouseRun houseRunNow(const Document& document);

struct HouseChange {
  std::string key, label, unit;
  std::string before, after;  // in words ("" : not given)
  std::string change;         // numbers: "-1234", "+0.02", "±0"; "" when one of the two is not known
};
struct HouseComparison {
  std::string line;                    // 「BEI 前回 0.86 → 今回 0.79（0.07 下がった＝良くなった）」
  std::vector<HouseChange> results;    // BEI, the totals, the design energy by use
  std::vector<HouseChange> fields;     // the equipment fields changed (only those one of the two asks for)
  std::vector<HouseChange> conditions;  // the envelope's values, the floor areas, the region changed
  std::vector<std::string> notes;      // what cannot be compared, in words
};
HouseComparison compareHouseRuns(const HouseRun& before, const HouseRun& after);

// What makes the last result old, in words: "" when there is none or it is current.
std::string staleHouseResult(const Document& document);

// The equipment fields of a run (0: the last sent) put back, one undo step. The envelope and the rooms are the model's: they
// stay. Refused when the run has no fields kept, or they are the fields as they are now. `words`: what to know after it.
Status restoreHouseRun(Modeler& modeler, std::size_t run, std::string* words = nullptr);

// With a result (recordHouseWebResult), in its undo step: the run added; the same content sent again takes its own place.
Status addHouseRun(Modeler& modeler, const HouseRun& run);
// Before the fields change (setEnergyHouseSpec): the one current result an earlier version kept gets its fields.
Status keepFieldsOfOldResult(Modeler& modeler);

// The AI's read (energy_house_history).
std::string houseHistoryJson(const Document& document, std::size_t before = 1, std::size_t after = 0);

}  // namespace sbr::doc
