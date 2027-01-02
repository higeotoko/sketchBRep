#include "CommandHelp.h"
#include "CommandHints.h"  // lane mcpaudit2

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <sstream>

namespace sbr::api::help {
namespace {

// ---- small helpers ---------------------------------------------------------------------------------------------------

json only(const json& from, std::initializer_list<const char*> keys) {
  json out = json::object();
  if (!from.is_object()) return out;
  for (const char* key : keys)
    if (const auto it = from.find(key); it != from.end() && !it->is_null()) out[key] = *it;
  return out;
}

json onlyEach(const json& list, std::initializer_list<const char*> keys) {
  json out = json::array();
  if (list.is_array())
    for (const json& one : list) out.push_back(only(one, keys));
  return out;
}

// Takes `key` out of `from` and says so.
void leave(json& from, const char* key, json& left) {
  if (!from.is_object() || !from.contains(key)) return;
  from.erase(key);
  left.push_back(key);
}

// The coefficient table a wall quantity answer carries (42 KB, and twice): its name only.
void shortTable(json& from, json& left) {
  if (!from.is_object() || !from.contains("table_snapshot") || !from["table_snapshot"].is_object()) return;
  from["table_snapshot"] = only(from["table_snapshot"], {"version", "effective_from", "checked_on"});
  if (std::find(left.begin(), left.end(), "table_snapshot.entries") == left.end()) left.push_back("table_snapshot.entries");
}

void shortWallQuantity(json& r, json& left) {
  shortTable(r, left);
  if (r.contains("inputs")) shortTable(r["inputs"], left);
  if (r.contains("rows"))
    r["rows"] = onlyEach(r["rows"], {"floor", "name", "direction", "status", "existing_m", "semi_m", "required_m", "earthquake_m",
                                     "wind_m", "earthquake_cm_m2", "lw_route", "reasons", "missing", "uncounted_walls",
                                     "to_confirm", "shortage_m", "state_text", "walls_left_out", "model_short", "model_check"});  // lane wallpart1
  for (const char* key : {"quarter_balance", "quarter"})
    if (r.contains(key)) r[key] = onlyEach(r[key], {"floor", "name", "direction", "status", "wall_ratio", "basis", "reasons", "uncounted_walls", "to_confirm", "state_text", "model_short"});
  left.push_back("rows[].lw_basis / seismic_weight");
  left.push_back("quarter_balance[].strips");
}

using Short = json (*)(json, json&);

json shortObjects(json r, json& left) {
  // The objects not inside a group, and how many of each kind there are: 1,360 objects of a house are 923 KB whole.
  json top = json::array(), kinds = json::object();
  std::map<std::string, std::string> parents;
  std::map<std::string, int> inside;  // of a top group: all in it, in the groups inside it too
  for (const json& o : r.value("objects", json::array())) {
    const json attributes = o.value("attributes", json::object());
    const std::string kind = attributes.is_object() && attributes.contains("kind") && attributes["kind"].is_string()
                                 ? attributes["kind"].get<std::string>()
                                 : o.value("kind", std::string());
    kinds[kind] = kinds.value(kind, 0) + 1;
    if (o.contains("parent") && o["parent"].is_string() && !o["parent"].get<std::string>().empty()) {
      parents[o.value("id", std::string())] = o["parent"].get<std::string>();
      continue;
    }
    json one = only(o, {"id", "name", "tag"});
    one["kind"] = kind;
    top.push_back(std::move(one));
  }
  for (const auto& [id, parent] : parents) {
    std::string root = parent;
    for (auto up = parents.find(root); up != parents.end(); up = parents.find(root)) root = up->second;
    ++inside[root];
  }
  for (json& o : top)
    if (const auto it = inside.find(o.value("id", std::string())); it != inside.end()) o["inside"] = it->second;
  left = {"the objects inside groups (query_objects {attributes: {kind: ...}, fields: [...]} finds them)", "bounds / attributes / parameters (get_object)"};
  return {{"count", r.value("objects", json::array()).size()}, {"kinds", kinds}, {"objects", top}};
}

json shortOpenings(json r, json& left) {
  for (json& host : r["hosts"])
    for (json& o : host["openings"]) {
      json one = only(o, {"id", "index", "width", "height", "center", "offset", "sill_height", "mark", "product", "no_fitting"});
      if (o.contains("fitting") && o["fitting"].is_object()) one["fitting"] = o["fitting"].value("type", std::string());
      o = std::move(one);
    }
  left = {"daylight / performance / fire_equipment / normal / depth"};
  return r;
}

json shortFrame(json r, json& left) {
  json out = only(r, {"frame", "name", "status", "counts", "levels", "moved_levels", "preserved", "foundations", "preview", "revision",
                      "apply", "opening_alignment", "defaults_changed", "generation_ms", "ignored_inputs"});
  if (r.contains("warnings") && r["warnings"].is_array()) {
    // The standing notes of every frame are the guide's; the ones with something to look at are kept.
    // Lane wallsfirst2: the columns left out in openings were a line each (17 of them in one house): one line for them all.
    const std::string left = "開口の中の柱を省きました: ";
    json rows = json::array();
    std::size_t count = 0, place = 0;
    std::string which;
    for (const json& w : r["warnings"]) {
      const std::string text = w.is_string() ? w.get<std::string>() : std::string();
      if (text.rfind(left, 0) != 0) {
        rows.push_back(w);
        continue;
      }
      if (count++ == 0) {
        place = rows.size();
        rows.push_back(w);
      }
      const std::string key = text.substr(left.size(), text.find(" / ") == std::string::npos ? std::string::npos : text.find(" / ") - left.size());
      which += (which.empty() ? "" : "、") + key;
    }
    if (count > 1)
      rows[place] = left + std::to_string(count) + " 本（" + which + "）。開口の両側の柱・まぐさの支え方は設計で確かめます。";
    out["warnings"] = rows;
  }
  if (r.contains("from_walls") && r["from_walls"].is_object()) {
    const json& w = r["from_walls"];
    out["from_walls"] = only(w, {"skipped", "grid", "upper_columns_on_beams", "upper_walls_over_rooms"});
    out["from_walls"]["walls_read"] = w.value("walls", json::array()).size();
  }
  for (const auto& [key, value] : r.items())
    if (!out.contains(key) && !value.empty()) left.push_back(key);
  return out;
}

json shortFoundation(json r, json& left) {
  leave(r, "inputs", left);
  leave(r, "auto_passages", left);
  if (r.contains("underfloor_passages") && r["underfloor_passages"].is_object())
    r["underfloor_passages"] = only(r["underfloor_passages"], {"text", "compartments"});
  if (r.contains("passage_checks") && r["passage_checks"].is_array()) {
    json rows = json::array();
    std::size_t good = 0;
    for (const json& c : r["passage_checks"])
      if (c.value("status", std::string()) == "ok") ++good;
      else rows.push_back(c);
    r["passage_checks"] = rows;
    r["passage_checks_ok"] = good;
    left.push_back("passage_checks[] with status ok");
  }
  return r;
}

json shortStructure(json r, json& left) {
  leave(r, "markers", left);
  leave(r, "walls", left);
  json rows = json::array(), passed = json::array();
  for (const json& c : r.value("checks", json::array())) {
    if (c.value("status", std::string()) == "pass") {
      passed.push_back(c.value("rule", std::string()) + " " + c.value("item", std::string()));
      continue;
    }
    json one = c;
    if (one.contains("targets") && one["targets"].is_array() && one["targets"].size() > 3) {
      one["targets_more"] = one["targets"].size() - 3;
      one["targets"].erase(one["targets"].begin() + 3, one["targets"].end());
    }
    rows.push_back(std::move(one));
  }
  r["checks"] = rows;
  r["checks_passed"] = passed;
  if (r.contains("wall_quantity") && r["wall_quantity"].is_object()) shortWallQuantity(r["wall_quantity"], left);
  return r;
}

json shortAssist(json r, json& left) {
  if (r.contains("beams") && r["beams"].is_array()) {
    json longest = json(), over = json::array();
    for (const json& b : r["beams"]) {
      const json one = only(b, {"id", "name", "role", "depth", "max_span", "span_to_depth", "status"});
      if (b.contains("span_to_depth") && b["span_to_depth"].is_number() &&
          (longest.is_null() || b["span_to_depth"].get<double>() > longest.value("span_to_depth", 0.0)))
        longest = one;
      if (const std::string s = b.value("status", std::string()); s != "measured" && s != "ok" && s != "pass" && s != "within_limit") over.push_back(one);
    }
    r["beams"] = {{"count", r["beams"].size()}, {"most_span_to_depth", longest}, {"to_look_at", over}};
    left.push_back("beams[] (each beam's supports)");
  }
  if (r.contains("column_alignment")) {
    r["column_alignment"] = onlyEach(r["column_alignment"], {"floor", "posts", "with_post_below", "ratio"});
    left.push_back("column_alignment[].floating");
  }
  return r;
}

json shortBearing(json r, json& left) {
  if (!r.contains("effect") || !r["effect"].is_object()) return r;
  json& effect = r["effect"];
  if (effect.contains("hardware") && effect["hardware"].is_array()) {
    for (json& w : effect["hardware"]) {
      json one = only(w, {"id", "from", "to"});
      one["joints"] = onlyEach(w.value("joints", json::array()), {"column", "N", "joint", "status"});
      w = std::move(one);
    }
    left.push_back("effect.hardware[].joints[].method / table_way (column_n_values)");
  }
  if (effect.contains("fails_fixed")) effect["fails_fixed"] = onlyEach(effect["fails_fixed"], {"rule", "item", "count", "status"});
  return r;
}

// Lane wallsfirst2: the candidates alone (the choices of region and the ordinances' data are 9 KB, the same each time).
json shortRegion(json r, json& left) {
  for (const char* key : {"choices", "items", "layers"}) leave(r, key, left);
  if (r.contains("candidates") && r["candidates"].is_array()) {
    for (json& c : r["candidates"])
      for (const char* key : {"source", "region_data", "verification", "url"}) c.erase(key);
    left.push_back("candidates[].source");
  }
  return r;
}

json shortRooms(json r, json& left) {
  if (r.contains("rooms") && r["rooms"].is_array() && !r["rooms"].empty()) {
    r["rooms"] = onlyEach(r["rooms"], {"id", "name", "level", "at", "closed", "problem", "area_centre", "area_inner"});
    left.push_back("rooms[] outlines and finishes");
  }
  return r;
}

json shortLoads(json r, json& left) {
  leave(r, "table", left);
  if (r.contains("parts") && r["parts"].is_array()) r["parts"] = onlyEach(r["parts"], {"key", "label", "from", "choice", "n_m2", "rows", "candidates"});
  return r;
}

json shortQuantity(json r, json& left) {
  shortWallQuantity(r, left);
  leave(r, "inputs", left);
  return r;
}

json shortRoofs(json r, json& left) {
  r["types"] = onlyEach(r["types"], {"id", "name", "roofing", "thickness"});
  left = {"types[].layers / fixing / fixing_notes"};
  return r;
}

// A row's words up to about 300 bytes (the first lines say what is wrong), its objects' ids up to 5.
json shortRow(json row) {
  if (row.contains("details") && row["details"].is_string()) {
    const std::string whole = row["details"].get<std::string>();
    if (whole.size() > 360) {
      std::size_t most = 300;
      while (most > 0 && (static_cast<unsigned char>(whole[most]) & 0xC0) == 0x80) --most;
      row["details"] = whole.substr(0, most) + "…";
    }
  }
  if (row.contains("targets") && row["targets"].is_array() && row["targets"].size() > 5) {
    row["targets_count"] = row["targets"].size();
    row["targets"] = json(std::vector<json>(row["targets"].begin(), row["targets"].begin() + 5));
  }
  return row;
}

json shortStage(const json& stage) {
  json out = only(stage, {"stage", "title", "confirmation"});
  json rows = json::array();
  std::size_t settled = 0;
  // Lane codereview2: a row with nothing to press on the screen (attention false) but not filled in yet (「開口 未入力」) is not settled:
  // after the others, so that it is not told as done.
  json waiting = json::array();
  const json all = stage.value("rows", json::array());
  for (const json& row : all) {
    const std::string state = row.value("state", std::string());
    if (row.value("attention", false)) rows.push_back(shortRow(row));
    else if (state == "未入力" || state == "未評価" || state == "階待ち" || state == "通り芯待ち") waiting.push_back(row);
    else ++settled;
  }
  for (const json& row : waiting) rows.push_back(shortRow(row));
  out["rows"] = rows;
  out["rows_settled"] = settled;
  return out;
}

json shortPermit(json r, json& left) {
  left = {"the rows with nothing left to do (rows_settled counts them)",
          "the end of long details (…) and targets past 5 (targets_count): permit_checks {stage: n} gives them whole"};
  if (!r.contains("stages")) return shortStage(r);
  for (json& s : r["stages"]) s = shortStage(s);
  return r;
}

json shortSheets(json r, json& left) {
  // check_drawing_set: the sheets with something found; render / export: the paths are the folder's files in order.
  json kept = json::array();
  const std::size_t count = r.value("sheets", json::array()).size();
  for (const json& s : r.value("sheets", json::array()))
    if (!s.value("findings", json::array()).empty()) kept.push_back(s);
  r["sheet_count"] = count;
  if (kept.empty()) r.erase("sheets");
  else r["sheets"] = kept;
  left.push_back("the sheets with nothing found");
  leave(r, "tiles", left);
  if (r.contains("form_fields_missing") && r["form_fields_missing"].is_array()) {
    r["form_fields_missing"] = r["form_fields_missing"].size();
    left.push_back("form_fields_missing (the count is kept)");
  }
  return r;
}

const std::map<std::string, std::pair<Short, const char*>>& shorts() {
  static const std::map<std::string, std::pair<Short, const char*>> table = [] {
    std::map<std::string, std::pair<Short, const char*>> own = {
      {"list_objects", {shortObjects, "the objects not inside a group with id, name, kind and how many are inside, and a count per kind"}},
      {"list_openings", {shortOpenings, "id, index, sizes, places, mark, product and the fitting's type"}},
      {"generate_frame", {shortFrame, "frame, status, counts, warnings, opening_alignment, apply"}},
      {"generate_foundation", {shortFoundation, "foundation, status, warnings, quantities, the passages to look at, apply"}},
      {"check_structure", {shortStructure, "the verdict, the rows that did not pass and the wall quantity's totals"}},
      {"structure_assist", {shortAssist, "without each beam's supports"}},
      {"layout_bearing_walls", {shortBearing, "each wall's joints by mark only"}},
      {"add_bearing_walls", {shortBearing, "each wall's joints by mark only"}},
      {"check_wall_quantity", {shortQuantity, "the rows' totals without the coefficient table and the inputs"}},
      {"list_rooms", {shortRooms, "id, name, level, closed, problem and the areas"}},
      {"load_inputs", {shortLoads, "the parts without the table; the rows by id"}},
      {"site_region", {shortRegion, "the values' candidates without the region's ordinances"}},
      {"set_site_region", {shortRegion, "the accepted values and what is still to choose"}},
      {"set_wall_calculation", {shortQuantity, "the rows' totals without the coefficient table and the inputs"}},
      {"roof_types", {shortRoofs, "id, name, roofing and thickness"}},
      {"permit_checks", {shortPermit, "only the rows left to do (attention)"}},
      {"check_drawing_set", {shortSheets, "only the sheets with something found"}},
      {"render_drawing_set", {shortSheets, "the notes and the PDF without each sheet's path"}},
      {"export_drawing_set", {shortSheets, "the notes without each sheet's path"}},
    };
    own.insert(moreShorts().begin(), moreShorts().end());  // lane mcpaudit2
    return own;
  }();
  return table;
}

std::string lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

bool wordIn(const std::string& text, const std::string& word) {
  const auto part = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
  for (std::size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 1))
    if ((at == 0 || !part(text[at - 1])) && (at + word.size() >= text.size() || !part(text[at + word.size()]))) return true;
  return false;
}

std::string typeName(const json& property) {
  if (property.contains("enum")) {
    std::string all;
    for (const json& v : property["enum"])
      if (!v.is_null()) all += (all.empty() ? "" : "|") + (v.is_string() ? v.get<std::string>() : v.dump());
    return all;
  }
  const json type = property.value("type", json());
  if (type.is_string()) return type.get<std::string>();
  if (type.is_array()) {
    std::string all;
    for (const json& v : type) all += (all.empty() ? "" : "|") + v.get<std::string>();
    return all;
  }
  return {};
}

// The first sentence of a description, no longer than `most` bytes (cut at a character's start).
// Lane wallsfirst3 (F7): "docs/185 §3: ", "Lane refbuild2: " tell who wrote the code where a thing is recorded, not what it does.
std::string withoutRecordNames(const std::string& text) {
  const std::string low = lower(text.substr(0, 90));
  if (low.rfind("docs/", 0) != 0 && low.rfind("lane ", 0) != 0) return text;
  const std::size_t colon = low.find(": ");
  return colon == std::string::npos || low.substr(0, colon).find(". ") != std::string::npos ? text : text.substr(colon + 2);
}
std::string firstSentence(const std::string& given, std::size_t most) {
  const std::string text = withoutRecordNames(given);
  std::size_t end = std::min(text.find(". "), text.find("。"));
  if (end == std::string::npos) end = text.size();
  if (end < 40) {  // "Lane x." alone says nothing: the next one too
    const std::size_t next = std::min(text.find(". ", end + 1), text.find("。", end + 3));
    end = next == std::string::npos ? text.size() : next;
  }
  if (end <= most) return text.substr(0, end);
  while (most > 0 && (static_cast<unsigned char>(text[most]) & 0xC0) == 0x80) --most;
  return text.substr(0, most) + "…";
}

}  // namespace

// ---- short answers ---------------------------------------------------------------------------------------------------

bool hasBrief(const std::string& command) { return shorts().count(command) > 0; }

void addBrief(json& entry) {
  const auto it = shorts().find(entry.value("name", std::string()));
  if (it == shorts().end()) return;
  entry["input_schema"]["properties"]["brief"] = {{"type", "boolean"}};
  entry["description"] = entry["description"].get<std::string>() + " 'brief': true answers short: " + it->second.second +
                         " ('left_out' names the rest; leave 'brief' out for all of it).";
}

json brief(const std::string& command, json result) {
  const auto it = shorts().find(command);
  if (it == shorts().end() || !result.is_object()) return result;
  json left = json::array();
  json out = it->second.first(std::move(result), left);
  out["left_out"] = left;
  return out;
}

json briefStep(const std::string& command, json result) {
  if (!result.is_object()) return result;
  if (hasBrief(command) && !result.contains("left_out")) result = brief(command, std::move(result));
  // What a person or an AI has to act on is never cut.
  static const std::set<std::string> kept = {"warnings", "warning", "missing", "notes", "notice", "notices", "unassessed", "unresolved", "error", "status", "reason"};
  constexpr std::size_t kMost = 240;
  json out = json::object(), left = json::array();
  if (const auto before = result.find("left_out"); before != result.end() && before->is_array()) left = *before;  // lane codereview14: brief's own
  result.erase("left_out");
  for (const auto& [key, value] : result.items()) {
    if (kept.count(key) || !(value.is_array() || value.is_object() || value.is_string()) || value.dump().size() <= kMost) {
      out[key] = value;
      continue;
    }
    left.push_back(value.is_string() ? key : key + " (" + std::to_string(value.size()) + ")");
  }
  if (!left.empty()) out["left_out"] = left;
  return out;
}

// ---- refusals and arguments ------------------------------------------------------------------------------------------

std::string argumentLine(const std::string& command, const json& schema) {
  const json properties = schema.value("properties", json::object());
  if (properties.empty()) return command + " takes no arguments";
  std::set<std::string> required;
  for (const json& r : schema.value("required", json::array())) required.insert(r.get<std::string>());
  std::string line;
  const auto add = [&](const std::string& key, const json& property) {
    std::string type = typeName(property);
    if (const std::string unit = unitOf(command, "", key); !unit.empty() && type.find("number") != std::string::npos) type += ", " + unit;  // lane mcpaudit2
    line += (line.empty() ? "" : ", ") + key;
    if (!type.empty() || required.count(key))
      line += " (" + type + (required.count(key) ? (type.empty() ? "required" : ", required") : "") + ")";
  };
  for (const auto& [key, property] : properties.items())
    if (required.count(key)) add(key, property);
  for (const auto& [key, property] : properties.items())
    if (!required.count(key)) add(key, property);
  return command + " takes: " + line;
}

// Lane houses4: the keys inside a list's items or an object, where the schema names them (rooms[].openings[] of layout_storey).
namespace {
void unknownInside(const json& value, const json& schema, const std::string& description, const std::string& path, std::vector<std::string>& out) {
  if (!schema.is_object()) return;
  if (value.is_array() && schema.contains("items")) {
    for (const json& one : value) unknownInside(one, schema.at("items"), description, path + "[]", out);
    return;
  }
  if (!value.is_object() || !schema.contains("properties") || !schema.at("properties").is_object()) return;
  const json& properties = schema.at("properties");
  for (const auto& [key, inside] : value.items()) {
    const std::string where = path + "." + key;
    if (properties.contains(key)) unknownInside(inside, properties.at(key), description, where, out);
    else if (!wordIn(description, key) && std::find(out.begin(), out.end(), where) == out.end()) out.push_back(where);
  }
}
}  // namespace

std::vector<std::string> unknownArguments(const json& args, const json& schema, const std::string& description) {
  std::vector<std::string> out;
  if (!args.is_object()) return out;
  const json properties = schema.value("properties", json::object());
  for (const auto& [key, value] : args.items())
    if (!properties.contains(key)) out.push_back(key);
    else if (key != "inputs") unknownInside(value, properties.at(key), description, key, out);
  // 'inputs' is a free object: its keys are only in the description.
  if (properties.contains("inputs") && args.contains("inputs") && args.at("inputs").is_object())
    for (const auto& [key, value] : args.at("inputs").items())
      if (key != "schema_version" && !wordIn(description, key)) out.push_back("inputs." + key);  // kept in what was read back
  return out;
}

std::string refusal(const std::string& command, const std::string& why, const json& schema) {
  // Lane houses4: the refusal of a 防火設備 with more than one glass says what is asked, not where it is given.
  if (why.find("ガラスの種類（認定）を選びます") != std::string::npos && why.find("'grade'") == std::string::npos)
    return why + "。引数 'grade' に入れます（place_openings・layout_storey では sash の中、set_opening_sash ではそのまま）";
  if (why.find("missing argument") == std::string::npos) return why;
  return why + " — " + argumentLine(command, schema) + ". find_commands {names: [\"" + command + "\"]} gives the whole description.";
}

std::string plainJsonError(const std::string& what) {
  const std::string head = "[json.exception.";
  if (what.rfind(head, 0) != 0) return "invalid argument: " + what;
  const std::size_t end = what.find("] ");
  const std::string rest = end == std::string::npos ? what : what.substr(end + 2);
  if (rest.rfind("key '", 0) == 0) {
    const std::size_t quote = rest.find('\'', 5);
    if (quote != std::string::npos) return "missing argument '" + rest.substr(5, quote - 5) + "' (or the same key in one of the rows given)";
  }
  return "invalid argument: " + rest;
}

std::string nothingChanged(const std::string& command) {
  return "モデルは変わっていません（" + command + "）：渡した値が今と同じか、当てはまる物が無いか、先に決める事が答えの中にあります（choices・status・confirm など）。元に戻す 1 回も増えていません。";
}

namespace {
struct Inputs {
  const char* reading;
  const char* by;
};
constexpr Inputs kInputsOf[] = {
    {"column_table", "set_wall_calculation（その階の重さ・床面積か、柱の小径の Wd と出典）、set_structural_specs の column_notch（柱の欠き取り）"},
    {"member_checks", "set_member_check（積雪・柱の力・柱の材・湿りの多い所）、set_load_inputs（荷重）、set_beam_timber（梁の材）"},
    {"check_beams", "set_load_inputs（屋根・床・壁などの荷重と出典）、set_beam_timber（梁の樹種・等級）、generate_frame（梁）"},
    {"check_upper_column_beams", "set_load_inputs（屋根・床・壁などの荷重と出典）、set_beam_timber（梁の樹種・等級）"},
    {"ground_stress", "set_ground_stress（地盤・鉄筋・コンクリート・荷重の節）、generate_foundation（基礎の形と配筋）"},
    {"floor_post_loads", "set_floor_post_products（製品の長期の許容耐力と出典）、set_load_inputs（床の荷重）"},
    {"frame_joints", "set_frame_joints（部材か役割に、表の行・製品・資料）"},
    {"column_n_values", "generate_frame（柱）、set_wall_calculation（階ごとの入力）、add_bearing_walls（耐力壁と倍率）、付けた金物は set_column_joints"},
    {"check_structure", "generate_frame、generate_foundation、add_bearing_walls、set_wall_calculation、set_load_inputs。行ごとの不足は checks[].message"},
    {"check_frame", "generate_frame（架構）、set_wall_calculation（壁量の入力）。行ごとの不足は results[].message"},
    {"fire_envelope", "set_project_outline（防火の指定）、set_fire_envelope（外壁・軒裏・屋根の仕様か認定番号）、set_interior_materials（内装）"},
    {"site_passage", "set_site_passage（通路と出入口）、set_levels（階）、set_project_outline（主要用途）"},
    {"foundation_piles", "set_foundation_piles（杭の種類・寸法・支持力と出典）"},
    {"beam_timber", "set_beam_timber（役割ごとに、告示の行か、基準強度と出典）"},
    {"load_inputs", "set_load_inputs（部位ごとに、表の行か、値 N/㎡ と出典）"},
    {"other_laws", "other_laws に答えを渡します（apps の key ごと）"},
    {"area_table", "set_site_boundary（敷地）、set_site_ground（接地外周）、set_project_outline（主要用途）、set_room_finish（室の容積率の区分）"},
    {"get_site_ground_status", "set_site_ground（外周と高さ）"},
    {"permit_intake_review", "set_project_outline（計画概要の項目）。書式ごとの空欄は intake_sheets"},
};

bool unevaluated(const json& value) {
  if (value.is_string()) {
    const std::string& said = value.get_ref<const std::string&>();
    return said == "not_evaluated" || said.rfind("未評価", 0) == 0 || said.rfind("未入力", 0) == 0;
  }
  if (value.is_array())
    return std::any_of(value.begin(), value.end(), [](const json& one) { return !one.is_string() && unevaluated(one); });
  if (value.is_object())
    return std::any_of(value.begin(), value.end(), [](const json& one) { return unevaluated(one); });
  return false;
}
}  // namespace

std::string howToEvaluate(const std::string& command, const json& result) {
  for (const Inputs& one : kInputsOf)
    if (command == one.reading) return unevaluated(result) ? "未評価・未入力の行があります（合格ではありません）。入れる所：" + std::string(one.by) : std::string();
  return {};
}

std::string withoutInsideNames(std::string said) {
  for (std::size_t at = said.find("[json.exception."); at != std::string::npos; at = said.find("[json.exception.", at)) {
    const std::size_t end = said.find("] ", at);
    if (end == std::string::npos) break;
    said.erase(at, end + 2 - at);
  }
  return said;
}

// ---- finding a command -----------------------------------------------------------------------------------------------

// The names are English, many descriptions too: a Japanese word looks for the piece of a name as well.
std::string namePiece(const std::string& word) {
  static const std::map<std::string, std::string> pieces = {
      {"敷地", "site"},       {"道路", "road"},          {"壁", "wall"},        {"耐力壁", "bearing_wall"}, {"壁量", "wall_quantity"},
      {"床", "slab"},         {"屋根", "roof"},          {"階段", "stair"},     {"天井", "ceiling"},        {"室", "room"},
      {"部屋", "room"},       {"開口", "opening"},       {"窓", "opening"},     {"建具", "fitting"},        {"サッシ", "sash"},
      {"柱", "column"},       {"梁", "beam"},            {"架構", "frame"},     {"基礎", "foundation"},     {"通り芯", "grid"},
      {"階高", "level"},      {"レベル", "level"},       {"断熱", "insulation"}, {"採光", "daylight"},      {"設備", "equipment"},
      {"配管", "pipe"},       {"図面", "drawing"},       {"申請", "permit"},    {"特記", "spec"},           {"保存", "save"}};
  const auto it = pieces.find(word);
  return it == pieces.end() ? std::string() : it->second;
}

// A Japanese sentence has no spaces: 「階段の上の床を開ける」 looks for 階段 and 床 when it is found nowhere as it is.
std::vector<std::string> wordsInside(const std::string& sentence) {
  static const std::vector<std::string> known = {"敷地", "道路", "耐力壁", "壁量", "壁", "床", "屋根", "階段", "天井", "部屋", "室", "開口", "窓", "建具",
                                                 "サッシ", "柱", "梁", "架構", "基礎", "通り芯", "階高", "レベル", "断熱", "採光", "設備", "配管", "図面", "申請", "特記", "保存"};
  std::vector<std::string> out;
  std::string rest = sentence;
  for (const std::string& w : known)
    if (const std::size_t at = rest.find(w); at != std::string::npos) {
      out.push_back(w);
      rest.replace(at, w.size(), " ");
    }
  return out;
}

// Lane wallsfirst3 (F7): what a person who makes houses calls a thing, where no command's name or words say it so: the
// commands that do it. Looked for inside the query too (「2階のオーバーハングを受ける」).
const std::vector<std::pair<std::string, std::vector<std::string>>>& spokenOf() {
  static const std::vector<std::pair<std::string, std::vector<std::string>>> spoken = {
      {"筋かい", {"layout_bearing_walls", "add_bearing_walls"}},
      {"筋交", {"layout_bearing_walls", "add_bearing_walls"}},
      {"耐力壁", {"layout_bearing_walls", "add_bearing_walls"}},
      {"直下率", {"column_stacking"}},
      {"上下の柱", {"column_stacking"}},
      {"柱の上下", {"column_stacking"}},
      {"囲まれた", {"list_rooms", "create_room", "room_at"}},
      {"室の無い", {"list_rooms"}},
      {"間仕切", {"layout_storey", "create_wall", "divide_room"}},
      {"土間", {"make_earth_floor", "set_earth_floor_finish"}},
      {"跳ね出", {"generate_frame", "check_beams"}},
      {"はね出", {"generate_frame", "check_beams"}},
      {"片持", {"generate_frame", "check_beams"}},
      {"オーバーハング", {"generate_frame", "check_beams"}},
      {"下屋", {"create_roof", "fit_walls_to_roof", "split_wall"}},
      {"壁を分け", {"split_wall"}},
      {"梁を足", {"generate_frame", "frame_from_walls"}},
      {"梁せい", {"generate_frame", "check_beams"}},
      {"小屋組", {"set_seismic_inputs", "generate_frame"}},
      {"母屋", {"set_seismic_inputs", "generate_frame"}},
      {"単位体積重量", {"set_seismic_inputs", "set_load_inputs"}},
      {"屋根の重さ", {"set_load_inputs", "set_seismic_inputs"}}};
  return spoken;
}

json findCommands(const json& list, const json& args) {
  if (args.contains("names")) {
    json out = json::array(), missing = json::array();
    for (const json& name : args.at("names")) {
      const auto it = std::find_if(list.begin(), list.end(), [&](const json& c) { return c["name"] == name; });
      if (it == list.end()) missing.push_back(name);
      else out.push_back(*it);
    }
    json answer = {{"commands", out}};
    if (!missing.empty()) answer["unknown"] = missing;
    return answer;
  }
  std::vector<std::string> words;
  // Spaces, commas and the full-width space part the words.
  std::string query = args.value("query", std::string());
  for (std::size_t at = 0; (at = query.find("　", at)) != std::string::npos;) query.replace(at, 3, " ");
  for (char& c : query)
    if (c == ',' || c == '/') c = ' ';
  const std::string asked = lower(query);
  std::map<std::string, int> spoken;  // command -> by how much (lane wallsfirst3)
  bool said = false;
  for (const auto& [words1, commands] : spokenOf())
    if (asked.find(words1) != std::string::npos) {
      said = true;
      for (std::size_t k = 0; k < commands.size(); ++k) spoken[commands[k]] = std::max(spoken[commands[k]], 60 - 5 * static_cast<int>(k));
    }
  std::istringstream in(asked);
  for (std::string w; in >> w;) {
    const bool found = !namePiece(w).empty() || std::any_of(list.begin(), list.end(), [&](const json& c) {
      return c["name"].get<std::string>().find(w) != std::string::npos ||
             lower(c["description"].get<std::string>()).find(w) != std::string::npos;
    });
    const std::vector<std::string> inside = found ? std::vector<std::string>() : wordsInside(w);
    if (inside.empty()) words.push_back(w);
    else words.insert(words.end(), inside.begin(), inside.end());
  }
  if (words.empty() && !said) throw std::runtime_error("give 'query' (words, Japanese or English) or 'names' (whole descriptions)");
  std::set<std::string> everyHouse;  // the commands of the order of work come first among equals
  for (const json& step : workOrder())
    for (const json& name : step.at("commands")) everyHouse.insert(name.get<std::string>());
  std::vector<std::pair<int, const json*>> found;
  for (const json& c : list) {
    const std::string name = c["name"].get<std::string>(), text = lower(c["description"].get<std::string>());
    int score = 0;
    std::size_t hit = 0;
    for (const std::string& w : words) {
      const std::size_t at = text.find(w);
      const std::string piece = namePiece(w);
      const bool named = name.find(w) != std::string::npos || (!piece.empty() && name.find(piece) != std::string::npos);
      if (!named && at == std::string::npos) continue;
      ++hit;
      // the name, then early in the description (what it is for), then anywhere
      score += named ? 12 : at < 160 ? 8 : at < 600 ? 4 : 1;
      // a word said again and again is what the command is about
      int times = 0;
      for (std::size_t next = at; next != std::string::npos && times < 4; next = text.find(w, next + w.size())) ++times;
      score += times;
    }
    const auto by = spoken.find(name);
    if (by != spoken.end()) score += by->second;
    else if (hit == 0) continue;
    if (everyHouse.count(name)) score += 8;
    found.push_back({score + static_cast<int>(hit) * 20, &c});
  }
  std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  const std::size_t limit = std::clamp<std::size_t>(args.value("limit", 10), 1, 50);
  json out = json::array();
  for (std::size_t i = 0; i < found.size() && i < limit; ++i) {
    const json& c = *found[i].second;
    out.push_back({{"name", c["name"]},
                   {"what", firstSentence(c["description"].get<std::string>(), 260)},
                   {"takes", argumentLine(c["name"], c["input_schema"])},
                   {"effect", c.value("effect", std::string())}});
  }
  if (found.empty())
    return {{"commands", out}, {"matched", 0},
            {"next", "この言葉は、どの命令の説明にもありません。短い言葉 1 つ（壁・柱・屋根・荷重 など）か英語の言葉でさがし直すか、"
                     "get_construction_guide {system: \"timber\", section: \"work_order\"} で順番から選びます"}};
  return {{"commands", out}, {"matched", found.size()},
          {"next", "find_commands {names: [...]} gives the whole description of the ones to use"}};
}

// ---- the order of work -----------------------------------------------------------------------------------------------

const json& workOrder() {
  static const json steps = json::parse(R"JSON([
{"title": "はじめに", "commands": ["find_commands", "permit_checks", "project_outline"],
 "how": ["長さは mm、角度は度、上が +Z。命令は find_commands {query} でさがし、{names} で説明を全部読む。",
         "permit_checks {} が「残っている事」の表。工程 1〜12 の、人が見る事・足りない物だけが、入れる命令の名前つきで返る。節目ごとに呼ぶ。",
         "答えの長い命令は brief: true で短くなる。list_objects は brief: true か query_objects を使う（架構を作った後の全部は約 1 MB）。",
         "preview が既定の命令（generate_frame・generate_foundation・add_bearing_walls など）は、1 回目は見るだけ。答えの apply を足してもう 1 回呼ぶと入る。",
         "分からない値は作らない。未入力・未評価のまま残す。人の判断が要る値は人に聞く。"]},
{"title": "計画概要と敷地", "commands": ["set_project_outline", "set_site_boundary", "set_site_region", "set_site_road", "set_site_north", "set_site_zone", "set_site_height_conditions", "set_site_ordinance", "set_district_plan", "set_building_agreement", "set_vicinity_map"],
 "how": ["set_site_boundary は points（外周の点）をそのまま受ける。道路は敷地境界の辺の上の start・end。",
         "地域の値（地震地域係数・基準風速・省エネの地域・積雪・凍結深度）は、敷地境界の後に site_region {} で候補を読み、set_site_region {accept} で確定する（敷地境界の前は断られる）。",
         "高低差のある敷地：set_site_boundary の後、set_site_ground の samples（接地外周の測点）→ 平均地盤面を読む → set_levels の GL と 1FL を決める → 基礎の立上り（foundation_top）を、いちばん低い地盤でも根入れが足り、いちばん高い地盤でも 1 階の床下が埋まらない高さにする → ポーチ make_porch の ground に、その場所の地盤の高さを書く。",
         "用途地域・防火の地域・建ぺい率・容積率は set_project_outline の items。値の候補は project_outline で読める。"]},
{"title": "階の高さ", "commands": ["set_levels"],
 "how": ["GL・1FL・2FL・桁天端 の 4 つを一度に入れる。名前はこのとおりにする（架構・壁量・図面が名前で読む）。"]},
{"title": "間取り（壁・建具・室）", "commands": ["sash_catalog", "layout_storey", "list_rooms", "create_room", "divide_room", "mitre_wall_corners"],
 "how": ["1 つの階を layout_storey 1 回で作る：室の四角・仕上げ・採光の区分・換気、開口（建具の品番も）、外壁・内壁の種類。",
         "建具を付けない開口は fitting: {\"type\": \"none\"}。",
         "階段の所も室にする（階段室・2 階の階段）。忘れると床面積に入らない。",
         "下屋（2 階の載らない所）がある時は split_at に、1 階の外壁が下屋の下に入る所の点を書く。妻の壁を 2 枚に分けておかないと、fit_walls_to_roof で下屋の屋根まで立ち上げられない。立っている壁は split: true。",
         "壁が先なら、list_rooms の without_room（室の無い所）を {name, at} で室に。",
         "開口は柱の間に納まる位置にする（通り芯 910 の間）。後の generate_frame の opening_alignment が、ずらす寸法を教える。"]},
{"title": "階段・屋根・床", "commands": ["create_stair", "create_roof", "roof_types", "set_roof_type", "define_type", "create_slab", "set_type_name", "open_floor_for_stair", "fit_walls_to_roof", "make_ceilings", "set_opening_top"],
 "how": ["屋根の height は桁天端のレベルと同じ。軒の出は eave、けらばの出は gable_eave。",
         "下屋の屋根は、2 階の壁に当たる所の上端が 2 階の窓の下（水切りの分も）に納まるように、height を 2FL より下に決める：下屋の height ＋ 奥行×勾配 ＋ 屋根の厚さ ≦ 2 階の窓の下端。1 階の桁の高さより下にはしない。generate_frame の warnings が、低い・高い mm を教える。",
         "create_stair の答えの why_not_ok が空か見る（踏面・蹴上・幅の足りない所と直し方）。",
         "床は階ごとに create_slab（top がその階の FL）。吹抜けは外す。玄関（土間）の所は、後の make_earth_floor が床を開ける。",
         "2 階の床は open_floor_for_stair で階段の上を開ける。最後に fit_walls_to_roof で外壁と妻の壁を屋根の下まで立ち上げる。",
         "屋根なり・勾配天井なりに上の辺が傾いた窓は、壁を立ち上げた後に set_opening_top {host, openings, under: \"roof\" | \"ceiling\"}（左右の高さなら left・right）。架構はその後に作り直すと、まぐさも傾く。"]},
{"title": "木造の架構と基礎", "commands": ["generate_frame", "frame_from_walls", "pin_to_grid", "generate_foundation", "make_earth_floor", "set_earth_floor_finish", "lower_floor", "restore_floor", "fit_walls_to_sill", "set_floor_post_products"],
 "how": ["generate_frame {from_walls: true, inputs: {roof, roof_pitch, ridge_axis, …}, preview: true} で、描いた壁から通り芯ごと作る。from_walls は inputs の外（中に書いても同じに読む）。",
         "壁だけから成り立つ架構までの最短の順は get_construction_guide {system: \"timber\", section: \"walls_to_frame\"}。",
         "from_walls が通り芯を作るので、先に create_grid を呼ばない（2 つになる）。",
         "開口を動かしたら、架構を replace で作り直してから耐力壁を入れる。",
         "基礎は generate_foundation {inputs: {frame, type: \"mat\", rebar…}}。frame は generate_frame の答えの frame（架構の id）。",
         "人通口（passages）は書かなければ、要る所にアプリが補強の筋つきで足す。手で置く時は reinforcement も書く（アプリが足す時の既定は {bar: \"D13\", extend: 550, diagonal: \"D10\", anchorage: 400}：慣行の目安で、設計者が決める値）。",
         "玄関の土間 make_earth_floor は、架構と基礎の後（架構・基礎・床をまとめて直す）。架構を replace で作り直した時はもう 1 回。",
         "床が下がる室（木の床のまま）は lower_floor {room, drop}。室の一部なら先に divide_room で分ける。架構を replace で作り直しても残る。",
         "基礎の底も掘り下げた時（lower_floor の dig）の段差の壁の配筋と余掘りは、人の値だけを generate_foundation {replace, inputs: {deep_work: {work_space_mm, bank, wall: {vertical, horizontal, layers}, haunch, anchorage, source}}} に入れる。無い値は聞くか「未入力」のままにし、推測で入れない。拾いと土の量は check_foundation か lowered_floors の deep_work、図は構造詳細図（基礎の段差の断面）。土圧・強さ・止水は未評価。",
         "掘り下げた所と隣の床下の間を人が通る口は、generate_foundation {replace, inputs: {passages: [今ある行…, {at: [x, y], from: \"step\", width, height, sill, reinforcement}]}}。幅・高さ・位置は人に聞く（法令に決まった値は見つかっていない）。passages は配列ごと入れ替わるので、今ある行も一緒に書く。入らない時は断り、入る寸法を言う。通れるかは check_foundation の step_passages（passable・clear_mm）と deep_work.ways。補強の本数は入れた分だけ数える。",
         "外壁の下の土台は fit_walls_to_sill {} で隠れる（架構の後）。"]},
{"title": "荷重・風・壁量・耐力壁", "commands": ["set_load_inputs", "load_inputs", "structure_assist", "set_wall_calculation", "layout_bearing_walls", "add_bearing_walls", "fit_bearing_walls", "fit_wall_heights", "check_wall_quantity", "column_table", "check_structure"],
 "how": ["set_wall_calculation {from_model: true, inputs: {co_designated, wind_coefficient_cm_m2}} が、階・平面の範囲・見付面積・高さをモデルから入れる。人に聞く値は答えの to_give。",
         "重さは set_load_inputs {suggested: true, parts: {floor, floor_upper}}：壁・天井の層に合う候補を入れ、選んだ行を filled で返す（人に見せる）。床の行は人が選ぶ。入れると、階の床面積に乗ずる数値 Lw がモデルから出る。",
         "柱の小径の Wd は、set_load_inputs の後の set_wall_calculation {from_model: true} が入れる（床の積載は令85条の表（ろ）1,300 N/m² に直した重さ ÷ 床面積。式は wd_source。weight_kn を直に入れた時も同じに直す。weight_kn は地震用（（は）600）のまま入れる。店舗・事務室・車庫などの室はその行の値、読めない用途は未評価）。自分の値がある時は floors の wd_n_m2 と wd_source。",
         "見付面積は呼んだ時の形の値。後で庇・ポーチ・バルコニー・屋根を変えたら、set_wall_calculation {from_model: true} をもう 1 回（入れた値と壁は残る）。",
         "耐力壁は layout_bearing_walls {} が、空いている壁の区間から、壁量と四分割法が足りる配置をまとめて考える（まず見るだけ。apply を足すと入る）。耐力壁の種類（筋かい・面材）は人が決めるので、outer・inner で渡すか、答えの to_confirm を人に見せる。",
         "1 か所ずつ決める時は add_bearing_walls 1 回でまとめて。通りの名前は X1/Y3 の形。どちらも基礎は作り直される。",
         "一部だけ直す時は set_wall_calculation {inputs, merge: true}。"]},
{"title": "設備・機器・器具", "commands": ["fixture_catalog", "place_fixture", "place_furnishing", "set_detail_inputs", "place_device", "fit_devices", "set_room_ventilation", "set_equipment", "set_electrical_service", "set_pipe_materials", "set_site_drainage", "apply_pipe_routes"],
 "how": ["place_device の devices と place_fixture の fixtures は、まとめて 1 回で置ける。",
         "造作（玄関収納・カウンター・棚・押入の中段・ハンガーパイプ・手すり・紙巻器・タオル掛け・鏡・物干し金物・カーテンレール・ニッチ・吹抜けと階段の柵・式台など）は place_furnishing。position は室の中の点で、近い壁（式台は上がり框）に背が付く。寸法・材料は change_furnishing。",
         "階段・上がり框と土間・バルコニー・屋上の床の納まり（板の厚さ・材・留め方・防水の立上り）は、detail_inputs {} で項目を見て、決まった物だけ set_detail_inputs で入れる。空は実施図の部分詳細図に「未入力」と出る。各項目の standards は標準の仕様の候補で、人が選んだ行だけ apply_standard_specs {items: [{row, id}]} で出所つきで入れる。",
         "換気の道：給気口 → 居室 → アンダーカット（place_device の undercut、戸ごと）→ 換気扇。居室の戸にアンダーカットが無いと経路がつながらない。",
         "置いた後に fit_devices：給気口・換気扇の穴を柱・間柱・筋かいの無い所へずらし、感知器の近すぎる所と足りない所（寝室・階段の上端・条例の台所）を納める案を出す。段・ます・竪樋に重なる外の機器、壁・柱・梁に近いダウンライトも。座標は計算しなくてよい。",
         "ガスこんろ・フードは fuel・heat・hood・flow_m3h・flow_source まで入れる。"]},
{"title": "材料・仕様・省エネ", "commands": ["spec_inputs", "set_spec_inputs", "standard_specs", "apply_standard_specs", "finish_materials", "set_finish_materials", "set_interior_materials", "set_structural_materials", "set_beam_timber", "set_structural_specs", "set_wood_joints", "wood_joint_places", "set_wood_joint_places", "set_beam_holes", "set_foundation_ground", "set_insulation", "set_energy_route", "energy_document_review", "energy_house_info", "energy_house_candidates", "take_energy_house_candidates", "set_energy_house", "energy_house_history", "restore_energy_house"],
 "how": ["spec_inputs {} の missing[] に、足りない項目と入れる命令（command）がある。上から入れる。",
         "標準の値で埋めたいと人が言った時：standard_specs {} で候補と出所を見せ、選んだ行を apply_standard_specs {items: [{row}]}。候補が 1 つの物を全部なら {all: true}。confirm の付いた行（フックの角度・根太の間隔など、モデルから分からない条件）は all では入らないので、人に確かめて選ぶ。基礎の配筋・人通口の補強・掘り下げた所の余掘り・部位の納まりも同じ道具で入る。",
         "継手・仕口の形と寸法（ほぞ・鎌・蟻・大入れ）は wood_joints {} で項目と標準の候補を見て、決まった物だけ set_wood_joints {values, sources} で根拠と一緒に入れる。人が言っていない寸法は書かない。部材ごとの継手の選びと緊結は set_frame_joints。",
         "違う所だけ継手の形・寸法を変える時は wood_joint_places {} で継手 1 か所ずつの今の値と場所を見て、set_wood_joint_places {ids, values か standards, source}。戻す時は building: true。",
         "仕上材のメーカー・品番・色は set_finish_materials の materials に全部並べて 1 回で。同じ材は 1 度だけ（全部の図に出る）。人が言っていない製品名・数値は書かず、未入力のままにする。",
         "断熱は壁・天井（または屋根）・床の 3 か所。",
         "一次エネ（BEI）の設備：set_equipment の後で energy_house_candidates を呼び、候補と出どころを人に見せてから take_energy_house_candidates。undecided は人に聞いて set_energy_house。値は推し量らない。",
         "一次エネを直した時の差：送った後に energy_house_history の comparison（前回 → 今回、用途ごと、変えた欄）を見せる。送る前の BEI は言わない（stale の言葉をそのまま伝える）。前の設定に戻すのは restore_energy_house。"]},
{"title": "高さ・防火・採光", "commands": ["set_site_ground", "set_height_study", "height_study", "fire_envelope", "set_fire_envelope", "set_fire_spread_conditions", "apply_daylight_factors"],
 "how": ["set_site_ground は samples（接地外周の [X, Y, 高さ]）だけで外周も作る。building に架構の id を渡し、測点を見た上で confirm_building_placement: true。",
         "set_height_study の road.edge_z は路面の高さではなく、敷地側の道路境界での斜線の高さ：路面の基準の高さ＋幅員×勾配（幅員 6 m・勾配 1.25 なら 7,500 mm 上）。",
         "採光の補正係数は、敷地・道路・屋根の後に apply_daylight_factors {} 1 回。"]},
{"title": "点検", "commands": ["permit_checks", "check_structure", "check_frame", "check_drawing_set"],
 "how": ["permit_checks {} の残りを、command の命令で埋める。",
         "check_drawing_set {purpose: \"submit\"} と {purpose: \"construction\"}。errors 0 を確かめ、warnings の text を読む。1 回 1 分ほどかかる。"]},
)JSON"  // (a literal of 16 KB at most)
      R"JSON({"title": "申請図と実施図を出す", "commands": ["render_drawing_set", "export_drawing_set", "drawing_choices", "set_drawing_choices", "save"],
 "how": ["render_drawing_set {purpose} が全部の紙の PNG と 1 冊の PDF。次に呼ぶと同じ場所に上書きされる。申請図 submit と実施図 construction は 1 つずつ出して取っておく。",
         "export_drawing_set {folder, purpose} が 1 枚ずつの DXF。folder は先に作っておく（無いフォルダは断られる）。",
         "申請図 submit には、出さない控え「アプリが照らしていない物の一覧」が別のファイルで付く（答えの control_sheet）。人に渡し、確かめた印を付けてもらう。",
         "申請書の未記入（form_fields_missing）が残る間、申請図には「未完」の印が付く。人が書く欄なので、値を作らない。"]}
])JSON");
  return steps;
}

std::string workOrderMarkdown() {
  std::ostringstream out;
  out << "## 家を 1 棟作る順（木造 2 階建て、敷地から図面まで）\n\n";
  int n = 0;
  for (const json& step : workOrder()) {
    out << "### " << n++ << ". " << step["title"].get<std::string>() << "\n\n";
    std::string commands;
    for (const json& c : step["commands"]) commands += (commands.empty() ? "" : "・") + ("`" + c.get<std::string>() + "`");
    out << "命令：" << commands << "\n\n";
    for (const json& line : step["how"]) out << "- " << line.get<std::string>() << "\n";
    out << "\n";
  }
  return out.str();
}

std::string wallsToFrameMarkdown() {
  return R"MD(## 壁だけから、成り立つ架構まで（木造 2 階建て以下）

人が描いた壁・開口・室だけがある所から、柱・梁・基礎・耐力壁を入れて、壁量と四分割法が足りる所までの最短の順。
preview が既定の命令は、1 回目の答えの `apply` を足して同じ引数でもう 1 回呼ぶと入る。答えの長い命令は `brief: true`。

0. **前に要る物**：`set_levels`（GL・1FL・2FL・桁天端）、閉じた壁、室（階段の所も。まだなら `list_rooms` の `without_room` に囲まれた所が並ぶ）、屋根、2 階の床と階段の穴、`fit_walls_to_roof`（下屋は `split: true` で、途中から下屋の下に入る壁を分けて合わせる。答えの `left` は合わせずに残した壁）。バルコニー・下屋・庇・ポーチの屋根も先に作る（重さと見付面積に効く）。
1. **架構**：`generate_frame {from_walls: true, inputs: {roof, roof_pitch, ridge_axis, stock_length}}`。屋根の形は描いた屋根と同じ物。`stock_length` は梁に使える材の長さで、売られている長さを人に聞く（短いと、継ぐための柱が室の中に立つことがある。`warnings` が言う）。
   - 答えの `opening_alignment` は、開口をずらすと柱に納まる寸法。先に直すと耐力壁の区間が増える（狭い家で効く）。ずらすのは意匠なので、人に見せてから、その行の `args` を `move_opening` へ（`batch` でまとめて）、その後 `replace` で作り直す。
   - バルコニーが跳ね出しで長い材が要る・開口の上で受けられないと出たら、受け柱（`change_balcony {id, posts: 2〜}`）か開口の位置を人に聞いて決め、作り直す。
2. **基礎**：`generate_foundation {inputs: {frame, type, rebar}}`。その後、玄関は `make_earth_floor`、外壁の下は `fit_walls_to_sill {}`。
3. **重さ**：`set_load_inputs {suggested: true, parts: {floor: {row}, floor_upper: {row}}}`。壁・天井・屋根は層に合う行の候補が入り、答えの `filled` を人に見せる。床の行（`left` に選べる行が出る）は人が選ぶ。
4. **壁量の入力**：`set_wall_calculation {from_model: true, inputs: {co_designated, wind_coefficient_cm_m2}, brief: true}`。階・平面の範囲・見付面積・高さはモデルから入る。2 つの区域の値は特定行政庁の指定なので人に聞く（`to_give`）。答えに `columns_too_thin`（柱の小径）が出たら、柱の断面を人に聞いて架構を作り直してから次へ。
5. **耐力壁**：`layout_bearing_walls {outer: [...], inner: [...], complete_when_enough: true}`。
   - 種類（筋かい・面材）は人が決める。書かない時は筋かい 45×90 で考え、`to_confirm` でそう言う。
   - `status: "short"` は、空いている壁が足りない階と方向。`short` に、あと何 m と、開口が取っている区間が出る。強い種類を足す・開口を狭める・壁を足すのは、人に聞く。
   - `waiting_for` が出たら、その命令を先に。
   - 入れた答えの `next` は、基礎を同じ入力で作り直す命令（耐力壁のボルトから人通口を離す）。そのまま呼ぶ。
6. **確かめ**：`check_structure {brief: true}` の fail が 0。残る行の `fix` に、次の命令が書いてある。壁の足し引きの後に架構が変わったら `fit_bearing_walls`。
7. 残り：接合（`column_n_values`・`set_column_joints`）、床束（`set_floor_post_products`）、梁の材（`set_beam_timber` → `check_beams`）、継手（`set_frame_joints`）。柱の上下のそろい（直下率）は `column_stacking`（参考の値。法令の決まりは無い）。2 階の跳ね出しの梁と、長い居間の上の梁は `check_beams` の `fix` を人に見せて、せい・支えを決める。

形が合い、壁量が足りることは、構造の安全の合格ではない。未入力・未評価の行はそのまま人に伝える。
)MD";
}

// ---- the permit rows -------------------------------------------------------------------------------------------------

std::string permitStageTitle(int stage) {
  static const char* const titles[] = {"敷地",        "通り芯・階",   "平面",         "居室・採光・換気", "階段",         "屋根・庇・バルコニー",
                                       "耐力壁",      "基礎・横架材", "省エネ・設備", "立面・断面",       "一式の突合せ", "申請用出力"};
  return stage >= 1 && stage <= 12 ? titles[stage - 1] : "";
}

std::string permitRowCommand(int stage, const std::string& item) {
  struct Row {
    int stage;
    const char* begins;  // the row's item begins with (or, with a leading '*', holds) this
    const char* command;
  };
  static const Row rows[] = {
      {1, "敷地境界", "set_site_boundary"}, {1, "道路・接道", "set_site_road"}, {1, "真北", "set_site_north"},
      {1, "用途地域の区分", "set_site_zone"}, {1, "接地外周・高さ", "set_site_ground"}, {1, "計画概要の項目", "set_project_outline"},
      {1, "がけと擁壁", "set_site_ordinance"}, {1, "路地状敷地の幅員", "set_site_ordinance"}, {1, "角敷地の隅切り", "set_site_ordinance"},
      {1, "地区計画の区域", "set_district_plan"}, {1, "建築協定", "set_building_agreement"}, {1, "配置図の排水・擁壁", "set_site_drainage"},
      {1, "市の中の区域", "set_site_ordinance"}, {1, "付近見取図", "set_vicinity_map"}, {3, "納まらない所", "site_fit_fixes"},  // lane wallsfirst2
      {10, "容積率（前面道路", "set_project_outline"},
      {1, "塀", "set_site_fences"}, {1, "ポーチ・外の段", "make_porch"},
      {2, "階（レベル）", "set_levels"}, {2, "通り芯", "create_grid"}, {2, "壁と通り芯", "pin_to_grid"},
      {2, "柱・梁と通り芯", "pin_to_grid"}, {2, "壁と階", "assign_levels"},
      {3, "室の中に立つ柱", "generate_frame"}, {3, "建物から離れた機器", "change_device"},  // lane houses5
      {3, "平面", "layout_storey"}, {3, "*の平面", "create_room"}, {3, "*の床", "create_slab"}, {4, "居室", "create_room"}, {3, "建築面積", "layout_storey"}, {3, "住宅用防災機器", "fit_devices"}, {3, "換気経路", "place_device"},
      {3, "給気口・排気機の位置", "place_device"}, {3, "給気・排気能力の確かめ方", "set_room_ventilation"}, {3, "給気・排気能力の計算書", "set_ventilation_calc"},
      {3, "機械換気の方式", "set_room_ventilation"}, {3, "居室の空気圧", "set_room_ventilation"},
      {3, "火を使用する設備器具", "change_device"}, {3, "衛生器具", "place_fixture"}, {3, "開口を通る", "move_opening"},
      {3, "開口", "set_opening_fittings"}, {3, "建具の型・寸法と製品", "change_opening_type"},
      {4, "内装制限", "set_interior_materials"}, {4, "室に入らない開口", "create_room"}, {4, "居室の天井の高さ", "set_room_finish"},
      {4, "排煙上の無窓居室", "set_room_smoke"}, {4, "便所の採光・換気", "set_room_ventilation"}, {4, "*（", "set_room_daylight"},
      {5, "階段の上の床の開口", "open_floor_for_stair"}, {5, "階段", "create_stair"}, {5, "*階段", "change_stair"},
      {6, "屋根の無い所", "create_roof"}, {6, "壁と屋根のすき間", "fit_walls_to_roof"}, {6, "屋根の構成", "set_roof_type"}, {6, "屋根", "change_roof"}, {6, "*庇", "change_canopy"}, {6, "*バルコニー", "change_balcony"},
      {7, "壁量の入力", "set_wall_calculation"}, {7, "描いた壁と合わない耐力壁", "fit_bearing_walls"}, {7, "壁の高さの入力", "fit_wall_heights"}, {7, "*の壁量", "layout_bearing_walls"}, {7, "*の四分割", "layout_bearing_walls"},
      {7, "柱の小径", "set_wall_calculation"}, {7, "柱の欠き取り", "set_wall_calculation"}, {7, "柱頭・柱脚の接合", "set_joint_products"},
      {8, "*配筋", "generate_foundation"}, {8, "*人通口", "generate_foundation"}, {8, "基礎", "generate_foundation"},
      {8, "*基礎計画", "generate_foundation"}, {8, "鋼製束", "set_floor_post_products"}, {8, "横架材の検討", "set_beam_timber"},
      {8, "上の階の柱を受ける梁", "set_beam_timber"}, {8, "土台・柱の支え", "generate_foundation"},
      {9, "適用ルート・地域", "set_energy_route"}, {9, "床・屋根の断熱", "set_insulation"}, {9, "充填断熱", "set_insulation"},
      {9, "壁の仕様", "set_insulation"}, {9, "設備", "set_equipment"}, {9, "換気の穴", "fit_devices"}, {9, "機器表と平面図の機器", "set_equipment"}, {9, "仕様基準の照合", "energy_document_review"},  // lane wallsfirst2
      {9, "換気設備の品番", "set_equipment"},
      {9, "建具の性能", "set_opening_sash"}, {9, "建具の材料", "set_interior_materials"}, {9, "外皮の", "set_envelope_inputs"},
      {9, "省エネ適判", "set_project_outline"},
      {10, "高さ制限の条件", "set_site_height_conditions"}, {10, "高さ制限との照合", "set_height_study"},
      {10, "道路斜線の高さの入力", "set_height_study"}, {10, "延焼ライン", "set_fire_spread_conditions"},
      {10, "外壁の防火", "set_fire_envelope"}, {10, "屋根の構造", "set_fire_envelope"}, {10, "軒裏の防火", "set_fire_envelope"},
      {10, "外壁の後退距離", "set_project_outline"}, {10, "建蔽率（法第53条）", "set_project_outline"}, {10, "高さの限度（法第55条）", "set_project_outline"},
      {10, "地盤（GL）", "set_levels"}, {10, "断面の切る位置", "set_section"},
      {10, "日影規制", "set_shadow_conditions"},
      {11, "塀", "set_site_fences"}, {11, "建具の符号", "fix_opening_marks"},
      {12, "設計・工事監理ができる建築士", "set_project_outline"}, {12, "人の確認", "confirm_permit_stage"},
  };
  for (const Row& row : rows) {
    if (row.stage != stage) continue;
    const std::string begins = row.begins;
    if (begins[0] == '*' ? item.find(begins.substr(1)) != std::string::npos : item.rfind(begins, 0) == 0) return row.command;
  }
  // 11 "3 平面": the stage it counts.
  if (stage == 11 && !item.empty() && std::isdigit(static_cast<unsigned char>(item[0]))) return "permit_checks";
  return {};
}

}  // namespace sbr::api::help
