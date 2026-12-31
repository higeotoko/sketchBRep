// docs/lanes/codereview17.md: see ConcreteMark.h.
#include "ConcreteMark.h"

#include <cmath>
#include <set>

#include "sbr/doc/DetailInputs.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {
using nlohmann::json;
using draw::MarkOf;
namespace {
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
bool isBar(const json& rebar, const char* key) {
  if (!rebar.is_object() || !rebar.contains(key)) return false;
  const json& b = rebar.at(key);
  return b.is_object() && b.contains("bar") && b.at("bar").is_string() && !b.at("bar").get<std::string>().empty();
}
json inputsOf(const Object& root) {
  const json manifest = json::parse(attr(root, "foundation_plan"), nullptr, false);
  return manifest.is_object() && manifest.contains("inputs") && manifest.at("inputs").is_object() ? manifest.at("inputs") : json::object();
}
json rebarOf(const json& inputs) { return inputs.is_object() && inputs.contains("rebar") && inputs.at("rebar").is_object() ? inputs.at("rebar") : json::object(); }
// The bars of the first plan that has any, as the bars' details take them (RebarPanels.cpp plansWithBars).
json firstBars(const Document& document) {
  return document.keptButDevices<json>("concrete_first_bars", [&document] {
    for (const Object& root : document.objects()) {
      if (!root.attributes.count("foundation_plan")) continue;
      const json in = inputsOf(root);
      if (json rebar = rebarOf(in); !rebar.empty() && in.value("type", std::string("strip")) != "pads") return rebar;
    }
    return json(json::object());
  });
}
std::string meshWords(const json& rebar, const char* key) {
  if (!isBar(rebar, key)) return {};
  const json& b = rebar.at(key);
  std::string out = b.at("bar").get<std::string>();
  if (b.contains("pitch") && b.at("pitch").is_number()) out += "@" + std::to_string(std::llround(b.at("pitch").get<double>()));
  return out + " 縦横";
}
bool says(const std::string& text, std::initializer_list<const char*> words) {
  for (const char* w : words)
    if (text.find(w) != std::string::npos) return true;
  return false;
}
const Object* planOver(const Document& document, const Object& o) {
  for (const Object& root : document.objects())
    if (root.attributes.count("foundation_plan") && document.isAncestor(root.id, o.id)) return &root;
  return nullptr;
}
}  // namespace

bool foundationBarsGiven(const json& inputs) {
  const json rebar = rebarOf(inputs);
  for (const char* key : {"top", "bottom", "web", "vertical", "slab", "footing"})
    if (isBar(rebar, key)) return true;
  return false;
}
MarkOf concreteMark(bool barsGiven) { return barsGiven ? MarkOf::Concrete : MarkOf::OpenConcrete; }
MarkOf foundationConcrete(const json& inputs) { return concreteMark(foundationBarsGiven(inputs)); }
MarkOf concreteByBars(const std::string& words) {
  if (words.empty() || says(words, {"未入力", "未定"})) return MarkOf::OpenConcrete;
  return says(words, {"なし", "無し", "無筋"}) ? MarkOf::PlainConcrete : MarkOf::Concrete;
}
MarkOf concreteByName(const std::string& name) {
  if (says(name, {"無筋", "捨て", "防湿"})) return MarkOf::PlainConcrete;
  return concreteMark(says(name, {"鉄筋", "配筋", "メッシュ", "金網", "RC", "ＲＣ", "D10", "D13"}));
}
std::string earthFloorBarWords(const Document& document, const std::string& room) {
  if (const Object* marker = room.empty() ? nullptr : document.find(room))
    if (std::string words = detailValuesOf(*marker).words("doma_rebar"); !words.empty()) return words;
  return meshWords(firstBars(document), "earth_floor");
}
MarkOf earthFloorConcrete(const Document& document, const std::string& room) {
  return concreteByBars(earthFloorBarWords(document, room));
}
MarkOf porchConcrete(const Document& document) { return concreteMark(isBar(firstBars(document), "porch_floor")); }
std::string porchBarWords(const Document& document) { return meshWords(firstBars(document), "porch_floor"); }
std::string postBarWords(const json& inputs, const json& post) {
  const auto of = [](const json& j) { return j.is_object() && j.contains("rebar") && j.at("rebar").is_string() ? j.at("rebar").get<std::string>() : std::string(); };
  if (post.is_object() && post.value("from", std::string()) == "post_footings") {  // one given by hand: by its place
    if (inputs.is_object() && inputs.contains("post_footings") && inputs.at("post_footings").is_array() && post.contains("at"))
      for (const json& e : inputs.at("post_footings"))
        if (e.is_object() && e.contains("at") && e.at("at") == post.at("at")) return of(e);
    return {};
  }
  return inputs.is_object() && inputs.contains("porch_footings") && inputs.at("porch_footings").is_object() ? of(inputs.at("porch_footings").value("post", json())) : std::string();
}
MarkOf concreteMarkOf(const Document& document, const Object& o) {
  const std::string kind = attr(o, "kind");
  if (kind == "porch") return porchConcrete(document);
  if (kind.rfind("foundation_", 0) != 0) return MarkOf::None;
  if (kind == "foundation_damp_proof") return MarkOf::PlainConcrete;
  if (kind == "foundation_earth_fill") return MarkOf::Earth;
  if (kind == "foundation_earth_floor") return earthFloorConcrete(document, attr(o, "earth_floor_room"));
  if (kind == "foundation_terrace") return porchConcrete(document);
  static const std::set<std::string> kOfThePlan = {"foundation_stem", "foundation_footing", "foundation_slab", "foundation_edge_footing", "foundation_ground_beam",
                                                   "foundation_pad",  "foundation_step",    "foundation_post_footing"};
  if (!kOfThePlan.count(kind)) return MarkOf::None;
  const Object* root = planOver(document, o);
  if (!root) return MarkOf::OpenConcrete;
  const json in = inputsOf(*root);
  if (kind != "foundation_post_footing") return foundationConcrete(in);
  // The posts' footings are one body: reinforced when every one's bars are given.
  const json manifest = json::parse(attr(*root, "foundation_plan"), nullptr, false);
  bool every = false;
  if (manifest.is_object() && manifest.contains("outdoor") && manifest.at("outdoor").is_array())
    for (const json& row : manifest.at("outdoor")) {
      if (!row.is_object() || row.value("kind", std::string()) != "post") continue;
      if (postBarWords(in, row).empty()) return MarkOf::OpenConcrete;
      every = true;
    }
  return concreteMark(every);
}
std::string concreteWords(MarkOf mark) {
  return mark == MarkOf::Concrete ? "（鉄筋コンクリート造）" : mark == MarkOf::PlainConcrete ? "（無筋コンクリート造）" : "（コンクリート造・配筋は未入力）";
}
}  // namespace sbr::doc
