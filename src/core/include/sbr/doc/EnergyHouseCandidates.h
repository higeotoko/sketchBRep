#pragma once

// docs/lanes/energy6.md §1: what the 一次エネ's fields (EnergyHouse.h) can take from what the model already has — the
// equipment list (機器表), the devices and lights placed, the taps (節湯器具) and the hot water pipes (使用材料表).
//
// A candidate is only what those words settle, by the rules of the program's input guide (入力の手引き); what they do not
// settle comes back as an open point with what would settle it. Nothing goes in by itself: a person (or the AI, on its
// person's word) takes them. When the list is changed later, a field that no longer agrees is said (stage 9, the window).
// The other way (a field given, the equipment list without it) only says what the list lacks: it is never written to.

#include <map>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {

class Modeler;

struct HouseCandidate {
  std::string field, value;  // of houseFields()
  std::string label, text;   // the field's words (its section and label), the value's words
  std::string source;        // where it was read (機器表 2 行目「…」の性能値 …)
  std::string why;           // the rule, when it is more than the words themselves; may be empty
  std::string now;           // the field's value as given; "" none
  bool asked = true;         // the field is one that what is chosen asks for (houseFieldApplies); if not, its value is not used
  bool differs() const { return asked && !now.empty() && now != value; }
  bool isNew() const { return now.empty(); }
};
struct HouseOpenPoint {
  std::string field, label;
  std::string words;   // what would settle it
  std::string source;  // what was read; may be empty
};
struct HouseListLack {
  std::string kind;  // the equipment list's kind (Modeler::equipmentKinds)
  std::string words;
};
struct HouseCandidates {
  std::vector<HouseCandidate> candidates;  // in houseFields()' order, one for a field
  std::vector<HouseOpenPoint> open;
  std::vector<HouseListLack> lacks;
  const HouseCandidate* of(const std::string& field) const;
  int differing() const;
  int fresh() const;
};
HouseCandidates houseCandidates(const Document& document);

// Takes candidates into the fields, one undo step. `fields` empty: every candidate whose field has no value yet (one that
// has another value stays: it is named to be changed). Refused when a named field has no candidate, or nothing would change.
// `taken` (when given): the fields set.
Status takeHouseCandidates(Modeler& modeler, const std::vector<std::string>& fields, std::vector<std::string>* taken = nullptr);

// The AI's read (energy_house_candidates).
std::string houseCandidatesJson(const Document& document);

}  // namespace sbr::doc
