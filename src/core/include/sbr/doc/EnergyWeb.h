#pragma once

// docs/lanes/energy4.md (A3-2 段3, docs/406 その 3 の 6): the envelope's values for the national web program
// (住宅・住戸の外皮性能の計算プログラム Ver.3.11.0, 建築研究所・国土技術政策総合研究所), as its XML (外皮の XML 仕様書
// Ver.3.11.0) to write to a file, and the same XML for its API (`POST …/envelope/1/v3110/eval`, API 仕様書 Ver.3.11.0
// §3). The owner's decision (2026-12-03): "省エネのAPIに送るほうが楽でいいね。組み込もう。ただし、書き出し対応も出来る
// ようにしておいて".
//
// This part makes and reads text only: nothing here talks to the network. The app sends (only when a person presses
// the button and confirms what goes where; the AI only with 'confirm': true), the answer is read here and kept in the
// project outline (計画概要) with the time and the program's version, and stage 9 shows it beside the reference
// calculation (energy2b).
//
// Sources: docs/research/energy_web_inputs.md §4 (the XML's elements and attributes), §7 (the API, its terms and the
// credit), §8 (the app's inputs against the XML). What is not sure there (the order of the layers, FrameRef with a
// sash's η, FcMethod "No") is written as read and listed in docs/lanes/energy4.md.

#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {

class Modeler;

// The program's version the XML is written for, and the API's address for that version (the version-fixed one: the
// current one changes in April and October).
inline constexpr const char* kEnergyWebVersion = "3.11.0";
inline constexpr const char* kEnvelopeEvalUrl = "https://api.lowenergy.mlit.go.jp/envelope/1/v3110/eval";
// The credit the API's page asks every user of the API to show where the users can read it (API の頁, 2026-12-03).
const char* energyWebCredit();
// What a person is told before sending (what goes, where, what the terms say and do not say).
const char* energyWebPrivacyNote();

// One part as it goes into the XML.
struct EnergyWebRow {
  std::size_t inputRow = 0;  // its row in envelopeInputs().parts (table 17)
  ObjectId id;               // the part (an opening: its wall; an earth floor: the room)
  std::string element;       // Wall / Window / Door / Foundation
  std::string name;          // the XML's Name: "07 外壁 1FL 東" (no room names)
  std::string part, adjacent, direction;
  double areaM2 = 0.0;
  std::string values;        // what is sent, in short words (the preview)
  bool direct = false;       // U given directly (the reference calculation's U: 外張断熱・基礎壁・その他)
  std::vector<std::string> missing;  // why it is not written (people's words)
  bool written() const { return missing.empty(); }
};

struct EnvelopeXml {
  int region = 0;
  std::vector<EnergyWebRow> rows;
  std::vector<std::string> missing;  // everything to give before sending, "部位（階・方位）：何"
  std::vector<std::string> notes;    // what the XML decides (U given directly, attachments not written...)
  std::string body;   // the XML for the API (no declaration)
  std::string file;   // the same with <?xml version="1.0" encoding="UTF-8"?> (a file)
  std::string hash;   // of body (16 hex): a result is current while the model gives the same XML
  bool complete() const { return missing.empty() && region > 0 && !rows.empty(); }
  int written() const;
};
EnvelopeXml envelopeXml(const Document& document);
EnvelopeXml envelopeXmlOf(const EnvelopePerformance& performance);  // tests: from a hand-made input

// The API's answer read (外皮 eval: 200 and <CalcResult …>; anything else an error in people's words).
struct EnvelopeWebPart {
  std::string name;
  std::optional<double> u, psi;
};
struct EnvelopeWebResult {
  bool ok = false;
  int httpStatus = 0;
  std::string error;  // people's words, with the way to the XML file
  std::optional<double> ua, uaStandard, etaAC, etaACStandard, etaAH, totalArea;
  std::vector<EnvelopeWebPart> parts;
};
// networkError: the transport's words when nothing came back (no network, time out); httpStatus 0 then.
EnvelopeWebResult parseEnvelopeWebResult(int httpStatus, const std::string& body, const std::string& networkError);

// The program's U (Ψ) per part beside the reference calculation's, matched by the XML's Name (the table's row).
struct EnergyWebPartCompare {
  std::string name;
  std::size_t inputRow = 0;
  bool matched = false;  // a row of the XML has this Name
  std::optional<double> webU, webPsi, refU, refPsi;
};
std::vector<EnergyWebPartCompare> compareEnergyWebParts(const Document& document, const EnvelopeWebResult& result);

// The record kept in the project outline (計画概要: key energy_web, the line energy_web_result).
struct EnergyWebRecord {
  std::string sentAt, url, version, hash;
  std::optional<double> ua, uaStandard, etaAC, etaACStandard, etaAH, totalArea;
  std::optional<double> refUa, refEtaAC, refEtaAH, refAEnv;  // the reference calculation when it was sent
  int rows = 0;
};
std::optional<EnergyWebRecord> energyWebRecord(const Document& document);
// The one line for the outline: "外皮 UA 0.54（基準 0.87）・ηAC 2.2（基準 2.8）・ηAH 2.8／Ver.3.11.0／2026-12-03 15:20".
std::string energyWebResultLine(const EnergyWebRecord& record);
// Keeps a result (one undo step); refused when the answer has no UA.
Status recordEnvelopeWebResult(Modeler& modeler, const EnvelopeXml& xml, const EnvelopeWebResult& result,
                               const std::string& sentAt, const std::string& url);

// Stage 9: 「国の Web プログラム（外皮）」 — none on 仕様基準 (the route needs no calculation).
std::vector<PermitCheck> energyWebChecks(const Document& document);
// The AI's read (energy_web_info): the XML, what goes where, what is missing, the credit, the last result beside the
// reference calculation and whether it is still current.
std::string energyWebJson(const Document& document, bool withXml = true);

}  // namespace sbr::doc
