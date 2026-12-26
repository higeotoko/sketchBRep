// Lane smalltools (docs/lanes/smalltools.md): see sbr/doc/SelectionTools.h.
#include "sbr/doc/SelectionTools.h"

#include <algorithm>
#include <map>
#include <set>

#include "sbr/doc/Recipe.h"
#include "sbr/geom/Section.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;

std::string attr(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

// The kinds people see most, in their words (others stay as they are).
std::string kindLabel(const std::string& kind) {
  static const std::map<std::string, std::string> names = {
      {"wall", "壁"},          {"slab", "床"},          {"roof", "屋根"},        {"stair", "階段"},
      {"room", "室"},          {"column", "柱"},        {"through_column", "通し柱"}, {"stud", "間柱"},
      {"brace", "筋かい"},     {"sill", "土台"},        {"beam", "梁"},          {"floor_beam", "床梁"},
      {"rim_beam", "胴差"},    {"eave_beam", "軒桁"},   {"joist", "根太"},       {"rafter", "垂木"},
      {"purlin", "母屋"},      {"ridge", "棟木"},       {"roof_post", "小屋束"}, {"lintel", "まぐさ"},
      {"window_sill", "窓台"}, {"device", "機器"},      {"fixture", "衛生器具"}, {"furnishing", "造作"}, {"balcony", "バルコニー"},
      {"roof_gutter", "軒樋"}, {"downspout", "竪樋"},   {"snow_guard", "雪止め"}, {"skylight", "トップライト"}, {"ridge_vent", "換気棟"},  // docs/lanes/roofparts1.md
      {"porch", "ポーチ"},     {"canopy", "庇"},        {"baywindow", "出窓"},   {"anchor_bolt", "アンカーボルト"},
      // docs/lanes/uxreview1.md: the rest of a timber frame, as its preview counts them
      {"girder", "大梁"},      {"roof_beam", "小屋梁"}, {"sloped_beam", "登り梁"}, {"eave_arm", "軒の腕木"}, {"verge_arm", "けらばの腕木"}, {"fascia", "鼻隠し"}, {"roof_sheathing", "野地板"}, {"hip_rafter", "隅木"},
      {"valley_rafter", "谷木"}, {"blocking", "転び止め"}, {"horizontal_brace", "火打梁"}, {"roof_nuki", "小屋貫"},
      {"roof_sway_brace", "桁行筋かい"}, {"floor_post", "床束"}, {"floor_girder", "大引"}, {"floor_sheathing", "床合板"},
      {"joint", "継手"},       {"column_connection", "柱頭・柱脚の金物"}, {"beam_end_plate", "梁端の金物"},
      {"entrance_step", "上がり框"}, {"foundation_plan", "基礎"},
      {"Solid", "ソリッド"},   {"Face", "面"},          {"Curve", "線"},         {"Shell", "シェル"},
      {"Group", "グループ"},   {"Instance", "コンポーネント"}, {"Annotation", "注記"}, {"Guide", "ガイド"},
      {"Image", "画像"}};
  const auto it = names.find(kind);
  return it == names.end() ? kind : it->second;
}

json parsed(const Document& d) {
  json j = json::parse(d.settings().savedSelections, nullptr, false);
  if (!j.is_object() || !j.contains("selections") || !j.at("selections").is_array()) return json{{"selections", json::array()}};
  return j;
}

bool oneLineName(const std::string& name) {
  if (name.empty() || name.size() > 180) return false;  // 60 Japanese characters in UTF-8
  return name.find_first_of("\r\n\t") == std::string::npos && name.find_first_not_of(' ') != std::string::npos;
}

}  // namespace

Result<SimilarBy> similarByName(const std::string& name) {
  if (name == "kind") return SimilarBy::Kind;
  if (name == "type") return SimilarBy::Type;
  if (name == "material") return SimilarBy::Material;
  if (name == "tag") return SimilarBy::Tag;
  return Result<SimilarBy>::failure("'by' must be kind, type, material or tag");
}

const char* toString(SimilarBy by) {
  switch (by) {
    case SimilarBy::Kind: return "kind";
    case SimilarBy::Type: return "type";
    case SimilarBy::Material: return "material";
    case SimilarBy::Tag: return "tag";
  }
  return "";
}

std::string similarKey(const Document& d, const Object& o, SimilarBy by, std::string* label) {
  std::string key, name;
  switch (by) {
    case SimilarBy::Kind: {
      const std::string kind = attr(o, "kind");
      key = kind.empty() ? std::string("shape:") + toString(o.kind()) : "kind:" + kind;
      name = kindLabel(kind.empty() ? std::string(toString(o.kind())) : kind);
      break;
    }
    case SimilarBy::Type: {
      if (const auto* c = std::get_if<ComponentInstance>(&o.recipe.base)) {
        key = "definition:" + c->definitionId;
        const ComponentDefinition* def = d.findDefinition(c->definitionId);
        name = def ? def->name : c->definitionId;
      } else if (const std::string t = attr(o, "type_name"); !t.empty()) {
        key = "type_name:" + t;
        name = t;
      } else if (const std::string w = attr(o, "wall_type_name"); !w.empty()) {
        key = "wall_type_name:" + w;
        name = w;
      } else if (const auto* m = std::get_if<LinearMember>(&o.recipe.base)) {
        name = geom::sectionName(m->section);
        key = "section:" + attr(o, "kind") + ":" + name;
        if (!attr(o, "kind").empty()) name = kindLabel(attr(o, "kind")) + " " + name;
      }
      break;
    }
    case SimilarBy::Material: {
      key = d.inheritedMaterial(o);
      if (!key.empty()) {
        const Material* mat = d.findMaterial(key);
        name = mat ? mat->name : key;
        key = "material:" + key;
      }
      break;
    }
    case SimilarBy::Tag:
      key = "tag:" + o.layer;
      name = o.layer;
      break;
  }
  if (label) *label = name;
  return key;
}

Result<SimilarResult> similarObjects(const Document& d, const std::vector<ObjectId>& seeds, SimilarBy by,
                                     bool wholeModel, bool includeHidden) {
  if (seeds.empty()) return Result<SimilarResult>::failure("元にする物を選びます");
  SimilarResult out;
  std::set<std::string> keys;
  std::set<ObjectId> levels;
  for (const ObjectId& id : seeds) {
    const Object* o = d.find(id);
    if (!o) return Result<SimilarResult>::failure("no object with id '" + id + "'");
    std::string label;
    const std::string key = similarKey(d, *o, by, &label);
    if (key.empty()) {
      ++out.seedsWithout;
      continue;
    }
    if (keys.insert(key).second) out.labels.push_back(label);
    levels.insert(o->parent);
  }
  if (keys.empty()) {
    static const std::map<SimilarBy, std::string> what = {{SimilarBy::Type, "型（コンポーネント・床や屋根の型・壁の型・部材の断面）"},
                                                         {SimilarBy::Material, "マテリアル"}};
    return Result<SimilarResult>::failure("選んだ物に" + what.at(by) + "がありません");
  }
  const std::set<ObjectId> seedSet(seeds.begin(), seeds.end());
  for (const Object& o : d.objects()) {
    if (!wholeModel && !levels.count(o.parent)) continue;
    if (!seedSet.count(o.id) && !includeHidden && !d.isVisible(o.id)) continue;
    if (keys.count(similarKey(d, o, by))) out.ids.push_back(o.id);
  }
  return out;
}

std::vector<ObjectId> invertedSelection(const Document& d, const std::vector<ObjectId>& selected, const ObjectId& level) {
  const std::set<ObjectId> chosen(selected.begin(), selected.end());
  std::vector<ObjectId> out;
  for (const Object& o : d.objects())
    if (o.parent == level && !chosen.count(o.id) && d.isVisible(o.id)) out.push_back(o.id);
  return out;
}

std::vector<SavedSelection> savedSelections(const Document& d) {
  std::vector<SavedSelection> out;
  const json all = parsed(d);  // kept: a temporary's member must not be looped over
  for (const json& s : all.at("selections")) {
    if (!s.is_object() || !s.contains("name") || !s.at("name").is_string()) continue;
    SavedSelection one{s.at("name").get<std::string>(), {}};
    if (s.contains("ids") && s.at("ids").is_array())
      for (const json& id : s.at("ids"))
        if (id.is_string()) one.ids.push_back(id.get<std::string>());
    out.push_back(std::move(one));
  }
  return out;
}

Result<std::string> savedSelectionsWith(const Document& d, const std::string& name, const std::vector<ObjectId>& ids) {
  if (!oneLineName(name)) return Result<std::string>::failure("選択の名前は 1 行、60 字までで付けます");
  std::vector<ObjectId> kept;
  for (const ObjectId& id : ids) {
    if (!d.find(id)) return Result<std::string>::failure("no object with id '" + id + "'");
    if (std::find(kept.begin(), kept.end(), id) == kept.end()) kept.push_back(id);
  }
  auto all = savedSelections(d);
  const auto it = std::find_if(all.begin(), all.end(), [&](const SavedSelection& s) { return s.name == name; });
  if (kept.empty()) {
    if (it == all.end()) return Result<std::string>::failure("「" + name + "」という選択はありません");
    all.erase(it);
  } else if (it != all.end()) {
    it->ids = kept;
  } else {
    all.push_back({name, kept});
  }
  if (all.empty()) return std::string("{}");
  json list = json::array();
  for (const auto& s : all) list.push_back({{"name", s.name}, {"ids", s.ids}});
  return json{{"selections", list}}.dump();
}

bool savedSelectionsTextValid(const std::string& text) {
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return false;
  if (j.empty()) return true;
  if (!j.contains("selections") || !j.at("selections").is_array()) return false;
  for (const json& s : j.at("selections"))
    if (!s.is_object() || !s.contains("name") || !s.at("name").is_string() || !s.contains("ids") || !s.at("ids").is_array())
      return false;
  return true;
}

json savedSelectionsJson(const Document& d) {
  json out = json::array();
  for (const auto& s : savedSelections(d)) {
    json ids = json::array();
    int missing = 0;
    for (const ObjectId& id : s.ids) {
      if (d.find(id)) ids.push_back(id);
      else ++missing;
    }
    out.push_back({{"name", s.name}, {"ids", ids}, {"count", ids.size()}, {"missing", missing}});
  }
  return out;
}

}  // namespace sbr::doc
