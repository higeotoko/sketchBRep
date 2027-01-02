#pragma once
// Lane partdetail2 (docs/lanes/partdetail2.md): what the carpenter needs of a stair, an entrance's step, a balcony and a roof
// deck beyond their shape: materials, thicknesses, how deep one board goes into another, the upstands of the waterproofing.
//
// One table of fields for the screen, the AI and the drawings: a field added here is on all three. A value is kept only when a
// person gave it (attribute "detail_inputs" of the object, JSON); one not given stays 「未入力」 on the drawings. What the model
// itself has (a stair of boards has its boards' thickness) is no field: detailModelValues tells it.

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;
class Modeler;

struct DetailField {
  std::string key, label;
  enum class Kind { Millimetres, Ratio, Words, Choice } kind = Kind::Words;  // Ratio: the n of 1/n
  double least = 0, most = 0;                                    // of a figure
  std::string hint;                                              // an example, or what it measures from
  std::vector<std::pair<std::string, std::string>> choices = {};  // value, label
  std::string group = {};                                        // the heading it is under
};

enum class DetailPart { None, Stair, Entrance, Balcony, RoofDeck };
// What the object is for these inputs. Entrance: a room's marker with an earth floor; RoofDeck: a floor with parapets round it and
// nothing over it (roofDeckIds).
DetailPart detailPartOf(const Document& document, const Object& object);
std::string detailPartLabel(DetailPart part);
std::string detailPartName(DetailPart part);  // stair / entrance / balcony / roof_deck, as detail_inputs' "part"
// Every field an object of the part can have (detailFields: those this one has). Lane stdspec2.
std::vector<DetailField> allDetailFields(DetailPart part);
std::vector<DetailField> detailFields(const Document& document, const Object& object);
// What the model has already, in words: {label, value}.
std::vector<std::pair<std::string, std::string>> detailModelValues(const Document& document, const Object& object);

struct DetailValues {
  std::string json = "{}";
  std::optional<double> number(const std::string& key) const;
  std::string words(const std::string& key) const;  // "" when not given
};
DetailValues detailValuesOf(const Object& object);

// `valuesJson`: {key: number | text | null}; null or "" takes one away, a key not named stays. Refused as a whole when one is
// wrong. One undo step.
Status setDetailInputs(Modeler& modeler, const ObjectId& id, const std::string& valuesJson);
// {parts: [{id, name, part, label, fields: [{key, label, kind, unit, least, most, hint, choices, group, value, given,
// standards (of one not given: the rows of standard_specs that fit)}], model, missing}]}; `id` empty: all.
std::string detailInputsJson(const Document& document, const ObjectId& id = {});

// The floors that are roof decks: a slab over the first storey with two parapets (walls under 1,500 high) or more on its
// edges and no roof over it.
std::vector<ObjectId> roofDeckIds(const Document& document);
bool isParapetOf(const Document& document, const Object& wall, const Object& slab);
}  // namespace sbr::doc
