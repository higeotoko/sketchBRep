// Lane finishspec1 (docs/lanes/finishspec1.md): the rule for holes through the beams (pipes, ducts, wires): on the construction set's
// 構造詳細図（仕様）, as the person gives it with where it is from. The app has no figure of its own and checks nothing against it:
// what is not given is 未入力. Kept in the project outline's JSON under "beam_holes".
#pragma once
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
class Modeler;

struct BeamHoles {
  std::string size, height, ends, spacing, forbidden, strengthening, source;  // one line each
  bool operator==(const BeamHoles& o) const {
    return size == o.size && height == o.height && ends == o.ends && spacing == o.spacing && forbidden == o.forbidden &&
           strengthening == o.strengthening && source == o.source;
  }
};
struct BeamHoleField {
  const char* key;
  const char* words;
  const char* asks;  // what to write, with no figure in it
  std::string BeamHoles::*of;
};
const std::vector<BeamHoleField>& beamHoleFields();  // the source last
BeamHoles beamHolesOf(const Document& document);
// One undo step; one line, 100 characters each; refused without a source when anything else is given.
Status setBeamHoles(Modeler& modeler, const BeamHoles& holes);
// Onto the construction set's 構造詳細図（仕様） (事項・内容・条文・状態), after its own rows.
void addBeamHoleRows(const Document& document, draw::Table& table);
}  // namespace sbr::doc
