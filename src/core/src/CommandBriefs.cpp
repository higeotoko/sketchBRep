// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): the short forms of the answers that were 50 KB to 2.5 MB on a whole house and had none.
// What is wrong or not evaluated is kept (counted together when it is the same for many); what is all right is counted.
#include <algorithm>
#include <map>

#include "CommandHints.h"

namespace sbr::api::help {
namespace {
using json = nlohmann::json;

json picked(const json& from, std::initializer_list<const char*> keys) {
  json out = json::object();
  for (const char* key : keys)
    if (const auto it = from.find(key); it != from.end() && !it->is_null() && !(it->is_structured() && it->empty())) out[key] = *it;
  return out;
}

json without(json from, std::initializer_list<const char*> keys, json& left) {
  for (const char* key : keys)
    if (from.contains(key)) {
      from.erase(key);
      left.push_back(key);
    }
  return from;
}

std::string word(const json& row, const char* key) {
  const auto it = row.find(key);
  return it != row.end() && it->is_string() ? it->get<std::string>() : std::string();
}

// Rows that say the same (the values of `same`) as one with a count and the first ids.
json together(const json& rows, std::initializer_list<const char*> same, const char* idKey) {
  json out = json::array();
  std::map<std::string, std::size_t> at;
  for (const json& row : rows) {
    json one = picked(row, same);
    const std::string key = one.dump(-1, ' ', false, json::error_handler_t::replace);
    const auto [it, fresh] = at.emplace(key, out.size());
    if (fresh) {
      one["count"] = 0;
      one["ids"] = json::array();
      out.push_back(std::move(one));
    }
    json& group = out[it->second];
    group["count"] = group["count"].get<int>() + 1;
    if (const auto ids = row.find(idKey); ids != row.end()) {
      const auto add = [&](const json& id) {
        if (group["ids"].size() < 3) group["ids"].push_back(id);
      };
      if (ids->is_array())
        for (const json& id : *ids) add(id);
      else add(*ids);
    }
  }
  return out;
}

json shortLabels(json r, json& left) {
  for (json& sheet : r["sheets"]) {
    json moved = json::array();
    const json labels = sheet.value("labels", json::array());
    for (const json& label : labels)
      if (label.value("by_hand", json(false)) == true) moved.push_back(label);
    sheet["labels"] = labels.size();
    if (!moved.empty()) sheet["moved_by_hand"] = moved;
  }
  left.push_back("each sheet's labels (counted; 'sheet' without brief gives one sheet's)");
  return r;
}

json shortFrameCheck(json r, json& left) {
  json open = json::array();
  for (const json& row : r.value("results", json::array()))
    if (const std::string s = word(row, "status"); s != "pass" && s != "not_applicable") open.push_back(row);
  r["results"] = together(open, {"rule", "status", "reason_code", "message"}, "targets");
  left.push_back("results that pass or do not apply (counts), each row's measured / required (check_frame {rules: [...]})");
  return without(std::move(r), {"frame_settings"}, left);
}

json shortMembers(json r, json& left) {
  json over = json::array(), rest = json::array();
  std::size_t within = 0;
  for (const json& m : r.value("members", json::array())) {
    const std::string s = word(m, "status");
    if (s == "over") over.push_back(picked(m, {"id", "name", "place", "storey", "section", "status", "text"}));
    else if (s == "within") ++within;
    else rest.push_back(m);
  }
  r["members"] = {{"over", over}, {"within", within}, {"others", together(rest, {"group", "kind", "storey", "status", "missing"}, "id")}};
  left.push_back("members[].cases and the members within (member_checks {group, status} narrows)");
  return r;
}

json shortTakeOff(json r, json& left) {
  for (json& row : r["rows"]) row = picked(row, {"mark", "role_name", "section", "length_mm", "count", "unit", "total_length_mm", "net_volume_m3", "status", "stock_length_mm", "stock_equivalent"});
  if (r.contains("excluded") && r["excluded"].is_array()) r["excluded"] = together(r["excluded"], {"reason_code", "role"}, "id");
  left.push_back("rows[].ids / tags / catalog");
  return without(std::move(r), {"parts"}, left);
}

json shortTimber(json r, json& left) {
  json out = picked(r, {"basis", "roles"});
  for (const char* table : {"table", "frame_table", "bearing", "decorative_columns"}) {
    if (!r.contains(table)) continue;
    json ids = json::array();
    for (const json& row : r[table]) ids.push_back(row.value("id", json()));
    out[std::string(table) + "_ids"] = ids;
  }
  left.push_back("the tables' strengths (the ids set_beam_timber takes are kept)");
  return out;
}

json shortBeams(json r, json& left) {
  json open = json::array(), most;
  double highest = -1;
  // Lane wallsfirst3: what many beams lack for one and the same reason (the loads are not entered yet) is said for three of
  // them and then counted: 80 KB said one thing.
  std::map<std::string, json> same;
  for (const json& b : r.value("beams", json::array())) {
    const json one = picked(b, {"id", "name", "storey", "section", "max_span_mm", "span_mm", "status", "text", "reason", "missing"});
    if (word(b, "status") == "not_evaluated" && one.contains("missing") && !one["missing"].empty()) {
      json& row = same.try_emplace(one["missing"].dump(), json{{"missing", one["missing"]}, {"count", 0}}).first->second;
      row["count"] = row["count"].get<int>() + 1;
      if (row["count"].get<int>() > 3) continue;
    }
    if (word(b, "status") != "within") {
      open.push_back(one);
      continue;
    }
    const json worst = b.value("worst_span", json::object());
    for (const char* part : {"bending", "shear"})
      if (worst.is_object() && worst.contains(part) && worst[part].is_object() && worst[part].contains("ratio") && worst[part]["ratio"].is_number() &&
          worst[part]["ratio"].get<double>() > highest)
        highest = worst[part]["ratio"].get<double>(), most = one;
  }
  r["beams"] = open;
  for (const auto& [missing, row] : same)
    if (row["count"].get<int>() > 3) r["not_evaluated_alike"].push_back(row);
  if (!most.is_null()) r["most_used_within"] = most;
  left.push_back("the beams within (counts) and each beam's spans");
  return without(std::move(r), {"assumptions"}, left);
}

json shortSupports(json r, json& left) {
  json open = json::array();
  for (const json& row : r.value("rows", json::array()))
    if (const std::string s = word(row, "status"); s != "detected" && s != "on_beam") open.push_back(picked(row, {"id", "name", "role", "status", "path_status", "reason", "bottom_z"}));
  r["rows"] = open;
  left.push_back("the rows with a support found (counts) and every row's candidates");
  return r;
}

json shortBays(json r, json& left) {
  for (json& bay : r["bays"]) {
    json one = picked(bay, {"id", "host_name", "direction", "start", "end", "length_mm", "frame_geometry", "status"});
    if (bay.contains("supports") && bay["supports"].is_object()) {
      json missing = json::array();
      for (const auto& [side, support] : bay["supports"].items())
        if (support.is_object() && support.value("ids", json::array()).empty()) missing.push_back(side);
      if (!missing.empty()) one["no_member_at"] = missing;
    }
    bay = std::move(one);
  }
  left.push_back("bays[].supports' ids and the signatures");
  return r;
}

json shortNValues(json r, json& left) {
  for (json& c : r["columns"]) c = picked(c, {"column", "at", "floor", "N", "joint", "head", "foot", "status", "installed_status", "reasons"});
  if (r.contains("others") && r["others"].is_array()) r["others"] = r["others"].size();
  left.push_back("columns[].directions / table_way, others (counted)");
  return without(std::move(r), {"notes", "table_basis"}, left);
}

}  // namespace

const std::map<std::string, std::pair<ShortForm, const char*>>& moreShorts() {
  static const std::map<std::string, std::pair<ShortForm, const char*>> table = {
      {"drawing_labels", {shortLabels, "each sheet with how many labels it has and the ones moved by hand"}},
      {"check_frame", {shortFrameCheck, "the rows that fail or are not evaluated, those of one reason as one with a count and 3 ids"}},
      {"member_checks", {shortMembers, "the members over, and the others by what is missing, with counts"}},
      {"take_off", {shortTakeOff, "the rows and totals without each part"}},
      {"beam_timber", {shortTimber, "the roles' timber and the ids of the tables' rows"}},
      {"check_upper_column_beams", {shortBeams, "the beams over or not evaluated, and counts"}},
      {"check_beams", {shortBeams, "the beams over or not evaluated, counts, and the most used one within"}},
      {"check_foundation_supports", {shortSupports, "counts and the rows without a full support"}},
      {"list_wall_bays", {shortBays, "each bay's id, wall, ends, length and the sides without a member"}},
      {"column_n_values", {shortNValues, "each column's N, joint and what is installed"}},
  };
  return table;
}

}  // namespace sbr::api::help
