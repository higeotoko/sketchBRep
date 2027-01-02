#include "Watch.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>

#include "sbr/geom/Measure.h"

namespace sbr::fuzz {
namespace {
bool idAt(const std::string& s, std::size_t at) {  // 8-4-4-4-12
  if (at + 36 > s.size()) return false;
  for (std::size_t i = 0; i < 36; ++i) {
    const bool dash = i == 8 || i == 13 || i == 18 || i == 23;
    if (dash ? s[at + i] != '-' : !std::isxdigit(static_cast<unsigned char>(s[at + i]))) return false;
  }
  return true;
}

bool nothing(const std::string& v) { return v.empty() || v == "null" || v == "[]" || v == "{}" || v == "false" || v == "0" || v == "0.0"; }

// Written by the program itself out of other things, not given by a person.
bool worked(const std::string& path) {
  for (const char* own : {"corner_mitre", "_made", "signature", "stamp", "fingerprint", "/foundation_plan", "first_floor_outline", "sill_cover", "gable", "roof_fit",
                          "opening_line", "/shape", "auto_", "cached"})
    if (path.find(own) != std::string::npos) return true;
  return false;
}
}  // namespace

// The leaves of a value, by path; text that is JSON is gone into.
void flatten(const json& v, const std::string& path, std::map<std::string, std::string>& out) {
  if (v.is_object()) {
    for (const auto& [k, one] : v.items()) flatten(one, path + "/" + k, out);
  } else if (v.is_array()) {
    out[path] = v.dump(-1, ' ', false, json::error_handler_t::replace);  // whole: its entries have no names
  } else if (v.is_string() && !v.get_ref<const std::string&>().empty() && (v.get_ref<const std::string&>()[0] == '{')) {
    const json in = json::parse(v.get_ref<const std::string&>(), nullptr, false);
    if (in.is_object()) flatten(in, path, out);
    else out[path] = v.get<std::string>();
  } else {
    out[path] = v.is_string() ? v.get<std::string>() : v.dump();
  }
}

bool textHasNaN(const std::string& text) {
  const auto letter = [&](std::size_t i) { return i < text.size() && (std::isalnum(static_cast<unsigned char>(text[i])) || text[i] == '_' || (text[i] & 0x80)); };
  for (const char* word : {"nan", "inf"})
    for (std::size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 3))
      if ((at == 0 || !letter(at - 1)) && !letter(at + 3) && !(at > 0 && text[at - 1] == '.')) return true;
  return false;
}

bool hasWildNumber(const json& v) {
  if (v.is_number()) { const double n = std::abs(v.get<double>()); return n > 1e6 || (n > 0 && n < 1e-2); }
  if (v.is_structured()) return std::any_of(v.begin(), v.end(), [](const json& one) { return hasWildNumber(one); });
  return false;
}

std::string oddNumbers(const doc::Modeler& m, const std::string& saved, bool wild, std::set<const void*>& known) {
  if (textHasNaN(saved)) return "a number that is none in the saved file";
  for (const auto& o : m.document().objects()) {
    const std::string who = (o.attributes.count("kind") ? o.attributes.at("kind") : std::string(doc::toString(o.kind()))) + " ";
    for (int row = 1; row <= 3; ++row)
      for (int col = 1; col <= 4; ++col)
        if (!std::isfinite(o.transform.Value(row, col))) return who + "placement is no number";
    if (o.shape.IsNull() || !known.insert(o.shape.TShape().get()).second) continue;
    try {
      const Bnd_Box b = m.document().worldBounds(o);
      if (!b.IsVoid()) {
        const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
        for (const double v : {lo.X(), lo.Y(), lo.Z(), hi.X(), hi.Y(), hi.Z()}) {
          if (!std::isfinite(v)) return who + "bounds are no number";
          if (!wild && std::abs(v) > 1e8) return who + "stands at " + std::to_string(v) + " mm";
        }
      }
      if (o.shape.ShapeType() == TopAbs_SOLID || o.shape.ShapeType() == TopAbs_COMPOUND) {
        const double volume = geom::volume(o.shape);
        if (!std::isfinite(volume) || volume < -1.0) return who + "has the volume " + std::to_string(volume);
      }
    } catch (const Standard_Failure&) {
      return who + "cannot be measured";
    }
  }
  return {};
}

Given givenIn(const std::string& saved) {
  Given out;
  const json doc = json::parse(saved, nullptr, false);
  if (!doc.is_object()) return out;
  for (const auto& [key, v] : doc.items()) {
    if (key == "shapes" || key == "recipes" || key == "definitions" || key == "images") continue;
    if (key == "levels" || key == "materials" || key == "scenes" || key == "sections") {
      for (const json& one : v)
        if (one.is_object() && one.contains("id")) flatten(one, "/" + key + "/" + one["id"].get<std::string>(), out.settings);
      continue;
    }
    if (key != "objects") { flatten(v, "/" + key, out.settings); continue; }
    for (const json& o : v) {
      Given::Thing t;
      const json attributes = o.value("attributes", json::object());
      t.kind = attributes.value("kind", std::string("(shape)"));
      t.key = attributes.value("frame_key", std::string());
      t.name = o.value("name", std::string());
      t.parent = o.value("parent", std::string());
      flatten(attributes, "", t.has);
      for (const char* field : {"material", "layer", "visible", "locked", "color", "ownColor", "faceMaterials", "hiddenEdges", "follow"})
        if (o.contains(field)) t.has[std::string("(") + field + ")"] = o[field].dump(-1, ' ', false, json::error_handler_t::replace);
      out.things[o.value("id", std::string())] = std::move(t);
    }
  }
  return out;
}

namespace {
std::string withoutIds(const std::string& path) {
  std::string out;
  for (std::size_t i = 0; i < path.size();) {
    if (idAt(path, i)) { out += "#"; i += 36; } else out += path[i++];
  }
  return out;
}
}  // namespace

std::vector<std::string> goneBetween(const Given& before, const Given& after) {
  std::map<std::string, int> lines;
  std::map<std::string, const Given::Thing*> byKey;
  for (const auto& [id, t] : after.things)
    if (!t.key.empty()) byKey[t.key] = &t;
  std::map<std::string, int> was, now;
  for (const auto& [id, t] : before.things) ++was[t.kind];
  for (const auto& [id, t] : after.things) ++now[t.kind];
  for (const auto& [id, t] : before.things) {
    const Given::Thing* there = nullptr;
    if (const auto it = after.things.find(id); it != after.things.end()) there = &it->second;
    else if (const auto same = byKey.find(t.key); !t.key.empty() && same != byKey.end()) there = same->second;
    if (!there) {
      if (now[t.kind] < was[t.kind]) ++lines[t.kind + " is gone"];
      continue;
    }
    for (const auto& [path, value] : t.has) {
      if (nothing(value) || worked(path)) continue;
      const auto it = there->has.find(path);
      if (it == there->has.end() || nothing(it->second)) ++lines[t.kind + " has no " + withoutIds(path) + " any more"];
    }
    if (!t.name.empty() && there->name.empty()) ++lines[t.kind + " has no name any more"];
  }
  for (const auto& [path, value] : before.settings) {
    if (nothing(value) || worked(path)) continue;
    const auto it = after.settings.find(path);
    if (it == after.settings.end()) ++lines["setting " + withoutIds(path) + " is gone"];
  }
  std::vector<std::string> out;
  for (const auto& [line, n] : lines) out.push_back(line + " (" + std::to_string(n) + ")");
  return out;
}

namespace {
void idsIn(const json& v, const std::string& path, const std::map<std::string, std::string>& lost, std::map<std::string, int>& out) {
  if (v.is_object()) {
    for (const auto& [k, one] : v.items()) {
      if (path.empty() && (k == "shapes" || k == "recipes")) continue;
      for (std::size_t i = 0; i + 36 <= k.size(); ++i)
        if (idAt(k, i) && lost.count(k.substr(i, 36))) ++out[withoutIds(path) + "/(key): " + lost.at(k.substr(i, 36))];
      idsIn(one, path + "/" + k, lost, out);
    }
  } else if (v.is_array()) {
    for (const json& one : v) idsIn(one, path, lost, out);
  } else if (v.is_string()) {
    const auto& s = v.get_ref<const std::string&>();
    if (s.size() < 36) return;
    if (s[0] == '{' || s[0] == '[')
      if (const json in = json::parse(s, nullptr, false); in.is_structured()) { idsIn(in, path, lost, out); return; }
    for (std::size_t i = 0; i + 36 <= s.size(); ++i)
      if (idAt(s, i)) {
        if (const auto it = lost.find(s.substr(i, 36)); it != lost.end()) ++out[withoutIds(path) + ": " + it->second];
        i += 35;
      }
  }
}
}  // namespace

std::vector<std::string> looseEnds(const std::string& before, const std::string& after) {
  const Given was = givenIn(before), now = givenIn(after);
  std::map<std::string, std::string> lost;
  for (const auto& [id, t] : was.things)
    if (!now.things.count(id)) lost[id] = t.kind;
  if (lost.empty()) return {};
  std::map<std::string, int> had, has;
  idsIn(json::parse(before, nullptr, false), "", lost, had);
  idsIn(json::parse(after, nullptr, false), "", lost, has);
  std::vector<std::string> out;
  for (const auto& [line, n] : has) out.push_back(line + " (" + std::to_string(n) + ")");
  return out;
}
}  // namespace sbr::fuzz
