#pragma once
// Lane f6 (docs/lanes/f6.md, docs/428 §3 F6): the paper's layout finished by hand. What the person changed of a word
// (or of a drawing on its paper) is kept with the project in PersistentSettings::labelPlacements (docs/365), per key
// (draw::labelKey): its place alone as [dx, dy] (as before), or an object when more is kept:
//   "o": [dx, dy]  the place, paper mm from the point it names (none: the automatic place)
//   "t": the words with the line feeds the person put in (the same words, only broken)
//   "a": the bent leader's angle (one of DrawingStyle.h's leaderAngles)
//   "s": "left" / "right": the end of the words the leader comes out of
//   "l": "on" / "off": a leader drawn where the drawing draws none / none where it draws one
//   "r": a drawing's place in the row of a shared sheet (1, 2, ...)
// Every change is one undo step; saved with the project; used whenever the drawings are made again.

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;
class Modeler;

// What is kept besides the places (labelPlacementsOf gives those), for draw::SheetSpec::labelEdits.
std::map<std::string, draw::LabelEdit> labelEditsOf(const Document& document);
// The keys of everything changed by hand (moved, broken, its leader or order changed).
std::vector<std::string> labelsByHand(const Document& document);

// A change to one key: the parts given are set, the others stay as they are.
struct LabelEditPatch {
  bool automatic = false;  // everything of this key back to what the drawing does by itself
  std::optional<std::optional<std::pair<double, double>>> offset;  // inner none: the automatic place
  std::optional<std::string> text;  // the words with line feeds; empty: unbroken
  std::optional<int> angle;         // 0: the project's angle
  std::optional<std::string> side;  // "left", "right", "": the nearer end
  std::optional<std::string> leader;  // "on", "off", "": as the drawing decides
  std::optional<int> order;         // 0: as made
};
// The words a key names (its third part), and its kind (its second part: member, mark, room, opening, grid, level,
// dimension, table, airflow, text, note, cell, view).
std::string labelKeyWords(const std::string& key);
std::string labelKeyKind(const std::string& key);
// One undo step. Refused (nothing changed): words that differ from the key's by more than line feeds, an angle not on
// offer, a place beyond ±2000 mm.
Status setLabelEdit(Modeler& modeler, const std::string& key, const LabelEditPatch& patch);
// Those keys back to automatic, in one undo step.
Status clearLabelEdits(Modeler& modeler, const std::vector<std::string>& keys);

}  // namespace sbr::doc
