// Lane stdspec1 (docs/lanes/stdspec1.md): see StandardSpecsApi.h.
#include "StandardSpecsApi.h"

#include <algorithm>
#include <set>
#include <stdexcept>

#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StandardSpecs.h"

namespace sbr::api::standardspecs {
namespace {
using json = nlohmann::json;

json rowJson(const doc::StandardRow& r) {
  json j = {{"row", r.id}, {"value", r.value}, {"source", r.origin()}, {"url", r.url}, {"read", r.read}, {"standing", r.standing},
            {"standing_label", doc::standardStandingWords(r.standing)}};
  if (!r.unit.empty()) j["unit"] = r.unit;
  if (!r.when.empty()) j["when"] = json::parse(r.when);
  if (!r.confirm.empty()) j["confirm"] = r.confirm;
  if (!r.note.empty()) j["note"] = r.note;
  return j;
}
json openJson(const doc::StandardOpen& o) {
  json rows = json::array(), others = json::array();
  for (const doc::StandardChoice& c : o.choices) {
    json r = rowJson(c.row);
    if (c.problem.empty()) {
      rows.push_back(std::move(r));
    } else {
      r["problem"] = c.problem;
      others.push_back(std::move(r));
    }
  }
  json j = {{"drawing", o.drawing}, {"what", o.what}, {"sheets", o.sheets}, {"state", o.state}, {"choices", std::move(rows)}};
  if (!o.where.empty()) j["where"] = o.where;
  if (!o.field.empty()) j["field"] = o.field;
  if (!o.window.empty()) j["window"] = o.window;
  if (!o.command.empty()) j["command"] = o.command;
  if (!o.why.empty()) j["why"] = o.why;
  if (!o.now.empty()) j["now"] = o.now;
  if (!others.empty()) j["not_usable"] = std::move(others);
  return j;
}
json listJson(const std::vector<doc::StandardOpen>& all) {
  json out = json::array();
  for (const doc::StandardOpen& o : all) out.push_back(openJson(o));
  return out;
}
json marksJson(const doc::Document& document) {
  json out = json::array();
  const auto problems = doc::standardMarkProblems(document);
  for (const doc::StandardMark& m : doc::standardMarks(document)) {
    out.push_back({{"field", m.field}, {"value", m.value}, {"row", m.row}, {"source", m.source + " " + m.at}, {"url", m.url}, {"standing", m.standing}});
    if (const auto p = problems.find(m.field); p != problems.end()) out.back()["problem"] = p->second;
  }
  return out;
}
doc::DrawingSet setOf(const doc::Document& document, const json& args) {
  doc::DrawingSetSpec spec;
  spec.purpose = args.value("purpose", std::string(doc::kConstructionPurpose));
  if (spec.purpose != doc::kConstructionPurpose && spec.purpose != "submit") throw std::runtime_error("'purpose': construction or submit");
  spec.cache = doc::sharedDrawingSetCache();
  auto made = doc::drawingSet(document, spec);
  if (!made) throw std::runtime_error(made.error());
  return std::move(*made);
}
json counts(const std::vector<doc::StandardOpen>& open) {
  int one = 0, several = 0, person = 0;
  for (const doc::StandardOpen& o : open) ++(o.state == "standard" ? one : o.state == "choose" ? several : person);
  return {{"standard", one}, {"choose", several}, {"person", person}};
}
}  // namespace

json list(const doc::Document& document, const json& args) {
  const auto set = setOf(document, args);
  const auto open = doc::standardOpenInputs(document, set);
  json shapes = json::array();
  for (const doc::StandardShape& s : doc::standardShapes())
    shapes.push_back({{"drawing", s.sheets}, {"part", s.part}, {"sizes", s.sizes}, {"usual_shape_only", s.assumed}, {"url", s.url}, {"read", s.read}});
  return {{"drawn_as_standard", std::move(shapes)}, {"open", listJson(open)}, {"counts", counts(open)}, {"extras", listJson(doc::standardExtras(document, open))}, {"again", listJson(doc::standardAgain(document))}, {"standards_in", marksJson(document)}};
}

json apply(doc::Modeler& m, const json& args) {
  const bool all = args.value("all", false);
  std::vector<doc::StandardPick> picks;
  if (args.contains("items")) {
    if (all) throw std::runtime_error("'items' か 'all' のどちらかです");
    if (!args.at("items").is_array()) throw std::runtime_error("'items': [{row, field}]");
    for (const json& i : args.at("items")) {
      if (!i.is_object() || !i.contains("row") || !i.at("row").is_string()) throw std::runtime_error("items の各行に row（standard_specs の choices の row）が要ります");
      doc::StandardPick p{i.value("field", std::string()), i.at("row").get<std::string>(), i.value("replace", false)};
      if (p.field.empty())
        for (const doc::StandardRow& r : doc::standardSpecs().rows)
          if (r.id == p.row) p.field = r.into;
      if (p.field.empty()) throw std::runtime_error("標準の仕様の表に行がありません：" + p.row);
      if (i.contains("id") && p.field.find('#') == std::string::npos) p.field += "#" + i.at("id").get<std::string>();  // one object of several
      picks.push_back(std::move(p));
    }
  } else if (!all) {
    throw std::runtime_error("'items' [{row}]（選んだ行）か 'all': true（候補が 1 つの物を全部）が要ります");
  }
  // The set as it is before: what is left is told of it, with the inputs just given out of it (not made a second time).
  const bool look = all || args.value("left", true);
  const doc::DrawingSet set = look ? setOf(m.document(), args) : doc::DrawingSet{};
  if (all)
    for (const doc::StandardOpen& o : doc::standardOpenInputs(m.document(), set))
      if (o.state == "standard") picks.push_back({o.field, o.choices.front().row.id});
  std::set<std::string> given, before;
  for (const doc::StandardMark& mark : doc::standardMarks(m.document())) before.insert(mark.field);
  if (!picks.empty())
    if (const auto done = doc::applyStandards(m, picks); !done) throw std::runtime_error(done.message());
  json applied = json::array();
  for (const doc::StandardMark& mark : doc::standardMarks(m.document()))
    for (const doc::StandardPick& p : picks)
      if ((p.field == mark.field || p.field == mark.field.substr(0, mark.field.find('#'))) && (!before.count(mark.field) || (p.again && mark.row == p.row)) && given.insert(mark.field).second) {
        applied.push_back({{"field", mark.field}, {"label", doc::standardFieldLabel(m.document(), mark.field)}, {"value", mark.value}, {"row", mark.row},
                           {"source", mark.source + " " + mark.at}, {"url", mark.url}, {"standing", mark.standing}});
      }
  json out = {{"applied", std::move(applied)}};
  if (look) {
    auto left = doc::standardOpenInputs(m.document(), set);
    left.erase(std::remove_if(left.begin(), left.end(), [&](const doc::StandardOpen& o) { return given.count(o.field) > 0; }), left.end());
    out["left"] = listJson(left);
    out["left_counts"] = counts(left);
  }
  return out;
}
}  // namespace sbr::api::standardspecs
