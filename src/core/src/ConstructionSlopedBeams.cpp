// Lane nobori1 (docs/406 その 22, docs/lanes/nobori1.md): reading back the 登り梁 of the generated frames.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionGuide.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;
std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
json point(const std::string& text) {
  double x = 0, y = 0, z = 0;
  if (std::sscanf(text.c_str(), "%lf,%lf,%lf", &x, &y, &z) != 3) return nullptr;
  return {x, y, z};
}
json number(const std::string& text) {
  if (text.empty()) return nullptr;
  try {
    return std::stod(text);
  } catch (const std::exception&) {
    return nullptr;
  }
}
const char* endName(const std::string& end) {
  return end == "eave"     ? "軒（桁）"
         : end == "ridge"  ? "棟木"
         : end == "hip"    ? "隅木"
         : end == "valley" ? "谷木"
         : end == "wall"   ? "上の階の壁"
                           : "屋根の端";
}
}  // namespace

std::string slopedBeams(const doc::Document& document, const std::string& frame) {
  const doc::Object* only = nullptr;
  if (!frame.empty()) {
    only = document.find(frame);
    if (!only) throw std::runtime_error("frame: no such object: " + frame);
    // a part of a frame stands for its frame
    for (const doc::Object* p = only; p; p = p->parent.empty() ? nullptr : document.find(p->parent)) {
      const auto* g = std::get_if<doc::GroupNode>(&p->recipe.base);
      if (g && !g->constructionFrame.empty()) {
        only = p;
        break;
      }
    }
    const auto* g = std::get_if<doc::GroupNode>(&only->recipe.base);
    if (!g || g->constructionFrame.empty()) throw std::runtime_error("frame: " + frame + " is not in a generated frame (generate_frame)");
  }
  const auto patch = document.settings().constructionOverrides.find("timber");
  const json data =
      json::parse(guideData("timber", patch == document.settings().constructionOverrides.end() ? "{}" : patch->second));
  const json& role = data.at("roles").at("entries").at("sloped_beam");
  json frames = json::array();
  int total = 0;
  for (const auto& o : document.objects()) {
    const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base);
    if (!g || g->constructionFrame.empty() || (only && only->id != o.id)) continue;
    const json manifest = json::parse(g->constructionFrame, nullptr, false);
    const json inputs = manifest.is_object() ? manifest.value("inputs", json::object()) : json::object();
    const json framing = inputs.value("roof_framing", json("wagoya"));
    json members = json::array(), arms = json::array();
    for (const auto& id : document.subtree(o.id)) {
      const doc::Object* part = document.find(id);
      if (part && attribute(*part, "kind") == "eave_arm")  // lane refbuild5
        arms.push_back({{"id", part->id},
                        {"key", attribute(*part, "frame_key")},
                        {"beside", attribute(*part, "arm_of")},
                        {"overhang_mm", number(attribute(*part, "overhang_mm"))},
                        {"back_mm", number(attribute(*part, "back_mm"))},
                        {"low_end_top", point(attribute(*part, "low_end_top"))},
                        {"hardware", attribute(*part, "arm_hardware")}});
      if (!part || attribute(*part, "kind") != "sloped_beam") continue;
      const std::string low = attribute(*part, "low_end"), high = attribute(*part, "high_end");
      std::string section;
      if (const auto* instance = std::get_if<doc::ComponentInstance>(&part->recipe.base))
        if (const auto* d = document.findDefinition(instance->definitionId))
          for (const auto& inner : d->objects)
            if (const auto* m = std::get_if<doc::LinearMember>(&inner.recipe.base)) section = m->section.catalog;
      members.push_back({{"id", part->id},
                         {"key", attribute(*part, "frame_key")},
                         {"section", section},
                         {"section_override", attribute(*part, "section_override")},
                         {"pitch_sun", number(attribute(*part, "pitch_sun"))},
                         {"run_mm", number(attribute(*part, "run_mm"))},
                         {"low_end", low},
                         {"low_end_name", endName(low)},
                         {"low_end_top", point(attribute(*part, "low_end_top"))},
                         {"high_end", high},
                         {"high_end_name", endName(high)},
                         {"high_end_top", point(attribute(*part, "high_end_top"))},
                         {"eave_joint", attribute(*part, "eave_joint")},
                         {"ridge_joint", attribute(*part, "ridge_joint")},
                         {"eave_hardware", attribute(*part, "eave_hardware")},
                         {"ridge_hardware", attribute(*part, "ridge_hardware")}});
    }
    std::sort(members.begin(), members.end(), [](const json& a, const json& b) { return a.at("key") < b.at("key"); });
    total += static_cast<int>(members.size());
    frames.push_back({{"frame", o.id},
                      {"name", o.name},
                      {"roof_framing", framing},
                      {"noboribari", inputs.value("noboribari", json::object())},
                      {"count", members.size()},
                      {"eave_arms", arms},
                      {"sloped_beams", members}});
  }
  return json{{"frames", frames},
              {"count", total},
              {"mark_prefix", role.value("mark_prefix", std::string("G"))},
              {"role", {{"name", role.at("name")}, {"default_section", role.at("default_section")}, {"sections", role.at("sections")}}},
              {"note", "登り梁の天端は、両端の切った所（鉛直切り）での上端の高さ（屋根の下面）。符号の頭文字は "
                       "set_construction_overrides の roles.entries.sloped_beam.mark_prefix で図面ごとに選べます。"
                       "支え・水平構面・振れ止め・仕口の照合は check_frame NOB-01〜07。"}}
      .dump();
}
}  // namespace sbr::construction
