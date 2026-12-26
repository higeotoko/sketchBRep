// Lane bugfix1 (the coordinator's check of 例題H, 2026-12-17): with the second floor's 大梁 laid by distance (R7), no
// floor beam of the second floor is left with an end held by nothing - on the houses of the examples F・G・H・N as their
// scripts make them (tools/examples/example_*_calls.json, run through the command API; the drawing, permit and export
// steps skipped), so the rule is held on four different houses, not one.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>

#include "ExampleHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
json lookup(const json& saved, const std::string& path) {
  std::stringstream in(path);
  std::string part;
  std::getline(in, part, '.');
  json v = saved.at(part);
  while (std::getline(in, part, '.')) v = v.is_array() ? json(v.at(std::stoul(part))) : json(v.at(part));
  return v;
}
json substitute(const json& v, const json& saved) {
  if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') return lookup(saved, v.get<std::string>().substr(1));
  if (v.is_array()) {
    json out = json::array();
    for (const auto& x : v) out.push_back(substitute(x, saved));
    return out;
  }
  if (v.is_object()) {
    json out = json::object();
    for (const auto& [k, x] : v.items()) out[k] = substitute(x, saved);
    return out;
  }
  return v;
}
bool skipped(const std::string& tool) {
  static const std::set<std::string> names = {"save", "save_copy", "open", "select", "set_view", "preview", "permit_checks",
                                              "check_drawing_set", "check_frame", "check_structure", "check_foundation",
                                              "check_wall_quantity", "column_n_values", "take_off", "area_table"};
  for (const char* p : {"ui_", "export_", "capture_", "render_", "send_"})
    if (tool.rfind(p, 0) == 0) return true;
  return names.count(tool) > 0;
}

class ExampleHouses : public testing::TestWithParam<const char*> {};
}  // namespace

TEST_P(ExampleHouses, NoSecondFloorBeamEndIsHeldByNothing) {
  const std::filesystem::path path = std::filesystem::path(SBR_SOURCE_DIR) / "tools" / "examples" /
                                     (std::string("example_") + GetParam() + "_calls.json");
  std::ifstream file(path, std::ios::binary);
  ASSERT_TRUE(file) << path.string();
  const json calls = json::parse(file);
  doc::Modeler m;
  api::CommandApi api(m);
  json saved = json::object();
  int made = 0;
  for (const auto& c : calls) {
    const std::string tool = c.at("tool");
    if (skipped(tool)) continue;
    json args;
    try {
      args = substitute(c.value("args", json::object()), saved);
    } catch (const std::exception&) {
      continue;  // a step that refers to a skipped one
    }
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
    if (!r.value("ok", false)) continue;  // the scripts let some steps fail (stop_on_error false)
    if (c.contains("save")) saved[c.at("save").get<std::string>()] = r.value("result", json());
    made += tool == "generate_frame" && !args.value("preview", true);
  }
  ASSERT_GT(made, 0) << "no frame made";
  const json checked = json::parse(api.execute(json{{"command", "check_frame"}, {"args", {{"rules", {"COM-02", "TMB-02"}}}}}.dump()));
  ASSERT_TRUE(checked.value("ok", false)) << checked.dump().substr(0, 600);
  int ends = 0;
  std::string bad;
  for (const auto& r : checked.at("result").at("results")) {
    const json& measured = r.at("measured");
    if (!measured.is_object() || !measured.contains("at")) continue;
    bool floorBeam = false;
    for (const auto& t : r.value("targets", json::array()))
      if (const auto* o = m.document().find(t.get<std::string>())) {
        const auto k = o->attributes.find("kind");
        const auto key = o->attributes.find("frame_key");
        floorBeam |= k != o->attributes.end() && k->second == "floor_beam" && key != o->attributes.end();
      }
    if (!floorBeam) continue;
    ++ends;
    // an end with nothing under it: a fail, or a "cantilever" whose back span is nothing (no support at all)
    const bool none = measured.value("supports", json::array()).empty() && measured.value("unclassified", json::array()).empty() &&
                      (r.at("status") == "fail" || measured.value("back_span", 1.0) <= 0.0);
    if (none) bad += r.dump().substr(0, 400) + "\n";
  }
  EXPECT_GT(ends, 0);
  EXPECT_TRUE(bad.empty()) << bad;
  test::keepExampleHouse(m, GetParam());  // lane perf4: for the tests that look at this house
}

INSTANTIATE_TEST_SUITE_P(BugFix1, ExampleHouses, testing::Values("f", "g", "h", "n"));
