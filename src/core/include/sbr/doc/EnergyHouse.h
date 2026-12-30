#pragma once

// docs/lanes/energy5.md (A3-2 段3 の続き): the 一次エネルギー消費量 (住宅版) for the national web program — the equipment
// kept as the program's own choices (fields such as "heating.ldk.kind", values the XML's words), its XML (エネルギー消費
// 性能計算プログラム（住宅版）XML フォーマット仕様書 Ver.3.11.0), the API (`POST …/house/1/v3110/eval`, API 仕様書 Ver.3.11.0
// §3.1) and its answer (BEI, 達成 / 非達成, the design and standard energy by use), kept in the project outline.
//
// The free-text equipment list (機器表, docs/224) stays as it is (the drawings); these fields are what the program asks.
// Sending is the app's (a person's button after the preview; the AI with 'confirm': true), as energy4's envelope.
// docs/lanes/energy6.md §2: the hot water heating, the central air conditioner, the solar water heater, the cogeneration
// and the air based solar system too; the fields come and go with what is chosen (houseFieldApplies).
// What the specification does not settle is refused in words ("未確認") rather than guessed.

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {

class Modeler;

inline constexpr const char* kHouseEvalUrl = "https://api.lowenergy.mlit.go.jp/house/1/v3110/eval";

// One input of the 一次エネ equipment. kind: choice (one of `choices`), multi (several, comma-separated), number, text.
struct HouseField {
  std::string key, section, label, kind;
  std::vector<std::pair<std::string, std::string>> choices;  // code (the XML's word, or yes / no / none), label
  std::string unit, hint;
  double min = 0, max = 0;  // number: the range (max 0: none)
};
const std::vector<HouseField>& houseFields();
const HouseField* houseField(const std::string& key);
// A value in the words the window shows (a choice's label, several joined with ・, a number with its unit); "" : 未入力.
std::string houseValueText(const HouseField& field, const std::string& value);

// docs/lanes/energy6.md §2: whether what is chosen (`spec`: key -> value, kept or still in the window) asks for this field.
// A field that is not asked for keeps its value and is not written to the XML.
bool houseFieldApplies(const std::string& key, const std::map<std::string, std::string>& spec);

// The fields as given (key -> value; only fields of houseFields()).
std::map<std::string, std::string> energyHouseSpec(const Document& document);
// Sets fields ("" takes one away); refused as a whole (nothing changes) when one is not a field or not one of its
// values. One undo step.
Status setEnergyHouseSpec(Modeler& modeler, const std::map<std::string, std::string>& items);

struct HouseMissing {
  std::string field;  // the field to give ("" : elsewhere, e.g. the rooms' kinds or the envelope's result)
  std::string words;
};
struct HouseXml {
  std::string house;  // <House …>…</House> (the file's root, the API's model)
  std::string file;   // with the XML declaration
  std::string body;   // <request><model>…</model></request> (the API)
  std::string hash;   // of `house`
  std::vector<HouseMissing> missing;
  std::vector<std::string> notes;
  bool complete() const { return missing.empty(); }
};
HouseXml energyHouseXml(const Document& document);

// The answer of …/house/1/eval (<response> with elements; 400: <error><Message>).
struct HouseWebResult {
  bool ok = false;
  int httpStatus = 0;
  std::string error;  // people's words, with the way to the XML file
  std::map<std::string, std::string> values;  // element -> text (E_T_gn_du, BEI_gn_du, STATUS_gn_p, ProgramVersion...)
  std::optional<double> number(const std::string& key) const;
  std::string text(const std::string& key) const;
};
HouseWebResult parseHouseWebResult(int httpStatus, const std::string& body, const std::string& networkError);

// The answer's values shown, with their meaning (API 仕様書 §3.1 の応答パラメータ), in order.
struct HouseResultLine {
  std::string key, label, unit;
};
const std::vector<HouseResultLine>& houseResultLines();

struct HouseWebRecord {
  std::string sentAt, url, version, outputDate, hash;
  std::map<std::string, std::string> values;
};
std::optional<HouseWebRecord> houseWebRecord(const Document& document);
std::string houseWebResultLine(const HouseWebRecord& record);
Status recordHouseWebResult(Modeler& modeler, const HouseXml& xml, const HouseWebResult& result, const std::string& sentAt,
                            const std::string& url);

// Stage 9 「国の Web プログラム（一次エネ）」: none on 仕様基準.
std::vector<PermitCheck> energyHouseChecks(const Document& document);
// The AI's read (energy_house_info): the fields with their values and choices, what is missing (field, words), the
// floor areas and the envelope's values used, the XML, the last result.
std::string energyHouseJson(const Document& document, bool withXml = true, bool allFields = false);

}  // namespace sbr::doc
