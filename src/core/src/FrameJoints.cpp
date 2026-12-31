#include "sbr/FrameJoints.h"

#include <algorithm>
#include <set>

#include "sbr/ConstructionGuide.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;
std::string attr(const doc::Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? "" : it->second;
}
bool oneLine(const json& v) {
  return v.is_string() && v.get<std::string>().size() <= 300 && v.get<std::string>().find('\n') == std::string::npos;
}
const json* row(const json& specs, const std::string& id) {
  for (const auto& e : specs)
    if (e.value("id", std::string()) == id) return &e;
  return nullptr;
}
bool listed(const json& e, const std::string& role) {
  for (const auto& r : e.value("roles", json::array()))
    if (r == role) return true;
  return false;
}
// What a choice lacks for its row: the row's "needs" (product, source).
std::string lacking(const json& e, const json& given) {
  for (const auto& need : e.value("needs", json::array())) {
    const std::string k = need.get<std::string>();
    if (k == "capacity_kn") {
      if (given.contains(k) && given.at(k).is_number() && given.at(k).get<double>() > 0) continue;
      return e.at("name").get<std::string>() + "には長期の許容耐力（kN。資料にある値）が要ります";
    }
    if (given.value(k, std::string()).empty())
      return e.at("name").get<std::string>() + "には" + (k == "product" ? "製品名" : "資料（カタログ・認定書など）") + "が要ります";
  }
  return "";
}
std::string roleName(const doc::Document& d, const std::string& role) {
  const auto patch = d.settings().constructionOverrides.find("timber");
  const json guide = json::parse(guideData("timber", patch == d.settings().constructionOverrides.end() ? "{}" : patch->second));
  const auto& roles = guide.at("roles").at("entries");
  return roles.contains(role) ? roles.at(role).value("name", role) : role;
}
}  // namespace

std::string timberRoleName(const doc::Document& d, const std::string& role) { return roleName(d, role); }

std::string memberJointKey(const doc::Object& o) {
  const std::string key = attr(o, "frame_key");
  return key.empty() ? "id:" + o.id : key;
}

namespace {
bool isColumn(const doc::Object& o) {
  const std::string kind = attr(o, "kind");
  return kind == "column" || kind == "through_column";
}
int sharing(const doc::Document& d, const doc::Object& column) {
  const std::string key = attr(column, "frame_key");
  if (key.empty()) return 0;
  return static_cast<int>(std::count_if(d.objects().begin(), d.objects().end(),
                                        [&](const doc::Object& o) { return o.id != column.id && isColumn(o) && attr(o, "frame_key") == key; }));
}
std::string keyFor(const doc::Document& d, const json& input, const doc::Object& m) { return isColumn(m) ? columnJointKey(d, input, m) : memberJointKey(m); }
}  // namespace

std::string columnJointKey(const doc::Document& d, const json& input, const doc::Object& column) {
  const std::string own = "id:" + column.id;
  return input.value("members", json::object()).contains(own) || sharing(d, column) > 0 ? own : memberJointKey(column);
}

int columnsSharingSeat(const doc::Document& d, const json& input, const doc::Object& column) {
  const json members = input.value("members", json::object());
  return members.contains("id:" + column.id) || !members.contains(memberJointKey(column)) ? 0 : sharing(d, column);
}

const doc::Object* jointMember(const doc::Document& d, const doc::Object& o) {
  const std::string key = attr(o, "frame_key");
  if (attr(o, "kind") == "joint") {
    const auto at = key.find("/joint/");
    if (at == std::string::npos) return nullptr;
    const std::string base = key.substr(0, at);
    for (const auto& m : d.objects())
      if (attr(m, "frame_key") == base && attr(m, "material_class") == "timber" && attr(m, "display_only") != "true")
        return &m;
    return nullptr;
  }
  if (attr(o, "material_class") != "timber" || attr(o, "display_only") == "true" || o.isContainer() || attr(o, "kind").empty())
    return nullptr;
  return &o;
}

std::string jointUse(const std::string& role) {
  return role == "brace" ? "cross_brace" : role == "column" || role == "through_column" ? "beam_seat" : "splice";
}

json jointSpecs(const doc::Document& d) {
  const auto patch = d.settings().constructionOverrides.find("timber");
  const json guide = json::parse(guideData("timber", patch == d.settings().constructionOverrides.end() ? "{}" : patch->second));
  return guide.at("checks").contains("joint_specs") ? guide.at("checks").at("joint_specs").at("entries") : json::array();
}

json frameJointsInput(const doc::Document& d) {
  json all = json::parse(d.settings().frameJoints, nullptr, false);
  if (!all.is_object()) all = json::object();
  for (const char* k : {"roles", "members"})
    if (!all.contains(k) || !all.at(k).is_object()) all[k] = json::object();
  return all;
}

std::optional<JointChoice> jointChoice(const json& specs, const json& input, const std::string& key, const std::string& role,
                                       const std::string& use) {
  for (const auto& [where, k] : {std::pair<std::string, std::string>{"member", key}, {"role", role}}) {
    const auto& group = input.value(where == "member" ? "members" : "roles", json::object());
    if (!group.contains(k)) continue;
    JointChoice c;
    c.input = group.at(k);
    c.where = where;
    const std::string spec = c.input.value("spec", std::string());
    if (const json* e = row(specs, spec)) {
      c.entry = *e;
      if (e->value("use", std::string()) != use)
        c.problem = e->at("name").get<std::string>() + "は" + (use == "cross_brace" ? "たすき掛けの補強" : use == "beam_seat" ? "柱の頭の受け金物" : "継手") + "の行ではありません";
      else if (!listed(*e, role))
        c.problem = e->at("name").get<std::string>() + "は、この役割（" + role + "）の行ではありません";
      else
        c.problem = lacking(*e, c.input);
    } else {
      c.entry = json::object();
      c.problem = "継手の表（joint_specs）に無い行です: " + spec;
    }
    return c;
  }
  return std::nullopt;
}

Result<std::string> frameJointsText(const doc::Document& d, const json& input) {
  using R = Result<std::string>;
  if (!input.is_object()) return R::failure("継手の入力は {roles, members} の object です");
  const json specs = jointSpecs(d);
  json out = {{"roles", json::object()}, {"members", json::object()}};
  for (const auto& [k, v] : input.items())
    if (k != "roles" && k != "members") return R::failure("継手の入力に分からない項目があります: " + k + "（roles・members）");
  for (const char* group : {"roles", "members"}) {
    if (!input.contains(group)) continue;
    if (!input.at(group).is_object()) return R::failure(std::string(group) + " は object です");
    for (const auto& [key, given] : input.at(group).items()) {
      if (!given.is_object()) return R::failure(key + "：{spec, product?, source?} で入れます");
      const std::string spec = given.value("spec", std::string());
      const json* e = row(specs, spec);
      if (!e) return R::failure(key + "：継手の表（joint_specs）に無い行です: " + spec + "（frame_joints で選べる行が読めます）");
      if (std::string(group) == "roles" && !listed(*e, key))
        return R::failure(key + "：" + e->at("name").get<std::string>() + "は、この役割の行ではありません");
      if (std::string(group) == "roles" && e->value("use", std::string()) == "beam_seat")
        return R::failure(e->at("name").get<std::string>() + "は、柱を選んで 1 か所ずつ入れます（役割の全部には入れられません）");
      json kept = {{"spec", spec}};
      for (const char* text : {"product", "source"}) {
        if (!given.contains(text)) continue;
        if (!oneLine(given.at(text))) return R::failure(key + "：製品名・資料は 1 行、100 字までです");
        if (!given.at(text).get<std::string>().empty()) kept[text] = given.at(text);
      }
      for (const auto& [k, v] : given.items())
        if (k == "capacity_kn") {
          if (!v.is_number() || v.get<double>() < 0 || v.get<double>() > 1000) return R::failure(key + "：許容耐力は 0 より大きく 1,000 までの kN です");
          if (e->value("use", std::string()) == "beam_seat") kept[k] = v;
        } else if (k != "spec" && k != "product" && k != "source") return R::failure(key + "：分からない項目です: " + k);
      if (const std::string lack = lacking(*e, kept); !lack.empty()) return R::failure(key + "：" + lack);
      out[group][key] = kept;
    }
  }
  return out.dump();
}

Result<std::string> frameJointsWith(const doc::Document& d, const std::vector<doc::ObjectId>& ids, const std::string& spec,
                                    const std::string& product, const std::string& source, bool wholeRole, double capacityKn) {
  using R = Result<std::string>;
  if (ids.empty()) return R::failure("部材（か継手の目印）を選びます");
  json input = frameJointsInput(d);
  const json specs = jointSpecs(d);
  const json* e = spec.empty() ? nullptr : row(specs, spec);
  if (!spec.empty() && !e) return R::failure("継手の表（joint_specs）に無い行です: " + spec);
  std::set<std::string> done;
  for (const auto& id : ids) {
    const doc::Object* o = d.find(id);
    const doc::Object* m = o ? jointMember(d, *o) : nullptr;
    if (!m) return R::failure("木の部材でも継手の目印でもありません: " + id);
    const std::string role = attr(*m, "kind");
    if (e && e->value("use", std::string()) != jointUse(role))
      return R::failure(e->at("name").get<std::string>() + "は" + roleName(d, role) + "には選べません" +
                        (role == "brace" ? "（筋かいはたすき掛けの補強の行）" : jointUse(role) == "beam_seat" ? "（柱は受け金物の行）" : e->value("use", std::string()) == "beam_seat" ? "（柱の行です）" : "（筋かいの補強の行です）"));
    if (e && !listed(*e, role)) return R::failure(e->at("name").get<std::string>() + "は" + roleName(d, role) + "の行ではありません");
    auto& group = input[wholeRole ? "roles" : "members"];
    if (!wholeRole && isColumn(*m) && sharing(d, *m) == 0) group.erase("id:" + m->id);  // its number is its own (again): kept by that, which a rebuilt frame keeps
    const std::string key = wholeRole ? role : keyFor(d, input, *m);
    if (!done.insert(key).second) continue;
    if (!wholeRole) group.erase(memberJointKey(*m));  // (one kept by a number columns share is counted for none of them)
    if (spec.empty()) {
      group.erase(key);
      continue;
    }
    json given = {{"spec", spec}};
    if (!product.empty()) given["product"] = product;
    if (!source.empty()) given["source"] = source;
    if (capacityKn > 0) given["capacity_kn"] = capacityKn;
    group[key] = given;
  }
  return frameJointsText(d, input);
}

json frameJointsReport(const doc::Document& d, const std::vector<doc::ObjectId>& ids) {
  const json specs = jointSpecs(d);
  const json input = frameJointsInput(d);
  json selected = json::array();
  for (const auto& id : ids) {
    const doc::Object* o = d.find(id);
    const doc::Object* m = o ? jointMember(d, *o) : nullptr;
    if (!m) continue;
    const std::string role = attr(*m, "kind"), use = jointUse(role);
    json item = {{"id", id}, {"member", m->id}, {"key", keyFor(d, input, *m)}, {"role", role}, {"use", use}};
    json rows = json::array();
    for (const auto& e : specs)
      if (e.value("use", std::string()) == use && listed(e, role)) rows.push_back(e.at("id"));
    item["choices"] = rows;
    if (const auto c = jointChoice(specs, input, keyFor(d, input, *m), role, use)) {
      item["spec"] = c->input.value("spec", std::string());
      item["where"] = c->where;
      if (c->input.contains("product")) item["product"] = c->input.at("product");
      if (c->input.contains("source")) item["source"] = c->input.at("source");
      if (c->input.contains("capacity_kn")) item["capacity_kn"] = c->input.at("capacity_kn");
      if (!c->problem.empty()) item["problem"] = c->problem;
    }
    selected.push_back(item);
  }
  return {{"specs", specs},
          {"input", input},
          {"selected", selected},
          {"note",
           "継手（use: splice）は COM-03、たすき掛けの補強（use: cross_brace）は COM-01、柱の頭の受け金物（use: beam_seat）は梁の検討（check_beams）が読みます。部材の入力が役割の入力より"
           "先。行の status が pass なら表の組として満たす（存在応力・耐力は計算していない）、not_evaluated は根拠を e-Gov の原文で"
           "照らせない行です。"}};
}
}  // namespace sbr::construction
