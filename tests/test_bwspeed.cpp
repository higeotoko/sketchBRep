// Lane bwspeed (docs/lanes/bwspeed.md): add_bearing_wall's check of the structure made faster. The examples' copies
// (E, F, G, H, N) are not in the repository: SBR_BWSPEED_DIR names a folder with E.sbr ... N.sbr (copies; never
// saved). Without it the tests on the examples are skipped.
#include <gtest/gtest.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <nlohmann/json.hpp>
#include <map>
#include <regex>
#include <string>
#include <vector>

#include "../src/core/src/CheckMemo.h"
#include "sbr/BearingWall.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
std::string exampleDir() {
  const char* dir = std::getenv("SBR_BWSPEED_DIR");
  return dir ? dir : "";
}
double msSince(std::chrono::steady_clock::time_point t) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}
}  // namespace

// Where the time of check_structure goes, on each example (prints; asserts nothing but that it ran).
TEST(BwSpeedProfile, PartsOfTheCheck) {
  if (exampleDir().empty() || !std::getenv("SBR_BWSPEED_PROFILE")) GTEST_SKIP() << "SBR_BWSPEED_DIR / SBR_BWSPEED_PROFILE";
  for (const char* name : {"E", "F", "G", "H", "N"}) {
    const auto path = std::filesystem::path(exampleDir()) / (std::string(name) + ".sbr");
    if (!std::filesystem::exists(path)) continue;
    doc::Modeler m;
    ASSERT_TRUE(m.load(path.string())) << path;
    auto t = std::chrono::steady_clock::now();
    (void)construction::structuralDiagnostics(m.document(), "{}");
    std::cout << name << " cold structure " << msSince(t) << "\n  ";
    doc::Modeler copy;  // a copy starts with no kept results; the memo is warm
    copy.copyFrom(m);
    const auto& d = copy.document();
    t = std::chrono::steady_clock::now();
    (void)construction::structuralDiagnostics(d, "{}");
    std::cout << " warm structure " << msSince(t);
    copy.copyFrom(m);
    t = std::chrono::steady_clock::now();
    (void)construction::checkWallQuantity(d);
    std::cout << " wall " << msSince(t);
    t = std::chrono::steady_clock::now();
    (void)construction::foundationSupports(d);
    std::cout << " supports " << msSince(t);
    t = std::chrono::steady_clock::now();
    (void)construction::columnNValues(d);
    std::cout << " nvalue " << msSince(t);
    t = std::chrono::steady_clock::now();
    (void)construction::checkFrame(d, "{}");
    std::cout << " frame " << msSince(t) << "\n  rules:";
    for (const char* rule : {"COM-01", "COM-02", "COM-03", "MOD-01", "MOD-02", "TMB-01", "TMB-02", "TMB-03", "TMB-04",
                             "LAT-01", "LAT-02", "LAT-03", "SEC-01", "NOB-*", "BRC-01", "BRC-02", "PNL-*"}) {
      t = std::chrono::steady_clock::now();
      (void)construction::checkFrame(d, json{{"rules", {rule}}}.dump());
      std::cout << " " << rule << "=" << std::llround(msSince(t));
    }
    std::cout << std::endl;
  }
}

namespace {
// The first interval offered on a drawn wall with no opening and no brace (the properties panel's list), as add_bearing_wall's
// arguments; null when there is none.
json freeInterval(const doc::Modeler& m, int skip = 0) {
  for (const auto& o : m.document().objects()) {
    const auto it = o.attributes.find("kind");
    if (it == o.attributes.end() || it->second != "wall") continue;
    const json c = construction::bearingWallChoices(m, {o.id});
    if (std::getenv("SBR_BWSPEED_PROFILE") && c.contains("problem"))
      std::cout << "  wall " << o.name << ": " << c.at("problem").get<std::string>().substr(0, 200) << std::endl;
    for (const auto& row : c.value("intervals", json::array()))
      if (!row.contains("blocked") && row.at("args").contains("from") && skip-- <= 0) return row.at("args");
  }
  return nullptr;
}
// A model whose drawn walls are off the grid lines (example E: the walls' lines are outside the frame's), where the
// properties panel offers no interval: the bays between the grid crossings of each wall's whole run (its problem tells
// it, "区間 X1/Y1〜X1/Y9"), by storey, without the wall; the first `wanted` that add_bearing_wall's preview takes.
std::vector<json> gridBays(doc::Modeler& m, std::size_t wanted, bool tried = true) {
  std::vector<json> out;
  double second = 1e300;
  for (const auto& l : m.document().settings().levels)
    if (l.name.size() >= 3 && l.name.compare(l.name.size() - 3, 3, "2FL") == 0) second = std::min(second, l.elevation);
  static const std::regex run("([XY])([0-9.]+)/([XY])([0-9.]+)〜([XY])([0-9.]+)/([XY])([0-9.]+)");
  for (const auto& o : m.document().objects()) {
    const auto it = o.attributes.find("kind");
    if (it == o.attributes.end() || it->second != "wall") continue;
    const json c = construction::bearingWallChoices(m, {o.id});
    std::smatch g;
    const std::string problem = c.value("problem", std::string());
    if (!std::regex_search(problem, g, run)) continue;
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    const int storey = z0 + 1 >= second - 400 ? 2 : 1;
    // along X (Y fixed) or along Y (X fixed); whole numbers only (the grid's own axes)
    const bool alongX = g[2] == g[6] ? false : true;
    const int lo = std::stoi(alongX ? g[2].str() : g[4].str()), hi = std::stoi(alongX ? g[6].str() : g[8].str());
    for (int k = std::min(lo, hi); k < std::max(lo, hi); ++k) {
      const std::string fixed = alongX ? "Y" + g[4].str() : "X" + g[2].str();
      const std::string a = alongX ? "X" + std::to_string(k) + "/" + fixed : fixed + "/Y" + std::to_string(k);
      const std::string b = alongX ? "X" + std::to_string(k + 1) + "/" + fixed : fixed + "/Y" + std::to_string(k + 1);
      json args = {{"from", a}, {"to", b}, {"storey", storey}, {"kind", "brace_45x90"}, {"verified", true}, {"on_modified", "preserve"}};
      if (!tried) {
        out.push_back(args);
      } else {
        try {
          if (construction::addBearingWall(m, args).value("status", std::string()) == "ok") out.push_back(args);
        } catch (const std::exception&) {
        }
      }
      if (out.size() >= wanted) return out;
    }
  }
  return out;
}
}  // namespace

// The time of add_bearing_wall (preview, apply) three times in a row, as the AI puts bearing walls in one after another,
// then remove_bearing_wall of each, on each example (prints).
TEST(BwSpeedProfile, AddAndRemove) {
  if (exampleDir().empty() || !std::getenv("SBR_BWSPEED_PROFILE")) GTEST_SKIP() << "SBR_BWSPEED_DIR / SBR_BWSPEED_PROFILE";
  for (const char* name : {"E", "F", "G", "H", "N"}) {
    const auto path = std::filesystem::path(exampleDir()) / (std::string(name) + ".sbr");
    if (!std::filesystem::exists(path)) continue;
    doc::Modeler m;
    ASSERT_TRUE(m.load(path.string())) << path;
    std::vector<std::string> added;
    std::vector<json> bays;
    if (freeInterval(m).is_null()) bays = gridBays(m, 40, false);  // example E: walls off the grid lines
    for (int k = 0; added.size() < 3 && k < 12; ++k) {
      json a = bays.empty() ? freeInterval(m) : k < static_cast<int>(bays.size()) ? bays[k] : json();
      if (a.is_null()) break;
      a["kind"] = "brace_45x90";
      a["verified"] = true;
      a["on_modified"] = "preserve";
      const auto c0 = construction::checkmemo::counts();
      auto t = std::chrono::steady_clock::now();
      json p;
      try {
        p = construction::addBearingWall(m, a);
      } catch (const std::exception& e) {
        std::cout << name << " preview threw " << e.what() << std::endl;
        break;
      }
      const auto c1 = construction::checkmemo::counts();
      std::cout << name << " add " << a.value("from", std::string()) << "-" << a.value("to", std::string()) << " preview "
                << std::llround(msSince(t)) << " ms " << p.value("status", std::string()) << " "
                << p.value("effect", json::object()).value("timing", json()).dump() << " memo " << c1.kept - c0.kept << "/"
                << c1.asked - c0.asked << std::endl;
      if (p.value("status", std::string()) != "ok") {
        std::cout << "  " << p.value("refused", json()).dump().substr(0, 300) << std::endl;
        if (bays.empty()) break;
        continue;
      }
      a["preview"] = false;
      a["expected_revision"] = p.at("revision");
      t = std::chrono::steady_clock::now();
      const json done = construction::addBearingWall(m, a);
      added.push_back(done.at("id"));
      std::cout << "  apply " << std::llround(msSince(t)) << " ms" << std::endl;
    }
    for (auto it = added.rbegin(); it != added.rend(); ++it) {
      const auto t = std::chrono::steady_clock::now();
      (void)construction::removeBearingWall(m, {{"id", *it}, {"preview", false}, {"expected_revision", m.history().revision()},
                                               {"on_modified", "preserve"}});
      std::cout << "  remove " << *it << " " << std::llround(msSince(t)) << " ms" << std::endl;
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The owner's condition: the check with the memo is the check worked out in full - every row, its status, count and
// words. Compared as JSON, with only the times taken left out (elapsed_ms, timing) and the change counts of two
// different models (revision, expected_revision, sequence).
namespace {
void strip(json& j) {
  if (j.is_object()) {
    for (const char* k : {"elapsed_ms", "timing", "revision", "expected_revision", "sequence"}) j.erase(k);
    for (auto& [k, v] : j.items()) strip(v);
  } else if (j.is_array()) {
    for (auto& v : j) strip(v);
  }
}
// The first place two JSON values differ, for the failure's message.
std::string firstDifference(const json& a, const json& b, const std::string& at = "") {
  if (a.type() != b.type()) return at + ": " + a.dump().substr(0, 300) + " / " + b.dump().substr(0, 300);
  if (a.is_object()) {
    for (const auto& [k, v] : a.items())
      if (!b.contains(k)) return at + "/" + k + ": only in the first";
      else if (v != b.at(k)) return firstDifference(v, b.at(k), at + "/" + k);
    for (const auto& [k, v] : b.items())
      if (!a.contains(k)) return at + "/" + k + ": only in the second";
  } else if (a.is_array()) {
    if (a.size() != b.size()) return at + ": " + std::to_string(a.size()) + " / " + std::to_string(b.size()) + " items";
    for (std::size_t i = 0; i < a.size(); ++i)
      if (a[i] != b[i]) return firstDifference(a[i], b[i], at + "[" + std::to_string(i) + "]");
  }
  return at + ": " + a.dump().substr(0, 300) + " / " + b.dump().substr(0, 300);
}
// The ids a frame made again gets are new each time (random), with or without the memo: in add_bearing_wall's preview
// (made on a copy of the model it makes again) each id is named by the order it first appears in, so the same id must
// still stand in the same places.
void renameIds(json& j, std::map<std::string, std::string>& names) {
  static const std::regex id("[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}");
  if (j.is_object() || j.is_array()) {
    for (auto& v : j) renameIds(v, names);
  } else if (j.is_string()) {
    std::string text = j.get<std::string>(), out;
    std::sregex_iterator it(text.begin(), text.end(), id), end;
    std::size_t last = 0;
    for (; it != end; ++it) {
      out += text.substr(last, it->position() - last);
      const auto [at, fresh] = names.try_emplace(it->str(), "id" + std::to_string(names.size() + 1));
      out += at->second;
      last = it->position() + it->length();
    }
    if (last > 0) j = out + text.substr(last);
  }
}
json parsed(const Result<std::string>& r) { return r ? json::parse(*r) : json{{"error", r.error()}}; }
// Everything the structure check shows of a document: check_structure (with every pass), check_frame, the supports,
// the wall quantity and the N values.
json checksOf(const doc::Document& d) {
  json out = {{"structure", parsed(construction::structuralDiagnostics(d, R"({"include_pass":true})"))},
              {"structure_default", parsed(construction::structuralDiagnostics(d, "{}"))},
              {"frame", parsed(construction::checkFrame(d, "{}"))},
              {"supports", parsed(construction::foundationSupports(d))},
              {"wall_quantity", parsed(construction::checkWallQuantity(d))},
              {"n_values", parsed(construction::columnNValues(d))}};
  strip(out);
  return out;
}
// The checks of the model as it is (the memo on, warm from what was asked before), and of a copy worked out in full
// (the memo off; a copy keeps no result of the original).
void expectSameAsFull(const doc::Modeler& m, const std::string& where) {
  construction::checkmemo::setEnabled(true);
  const json memo = checksOf(m.document());
  doc::Modeler copy;
  copy.copyFrom(m);
  construction::checkmemo::setEnabled(false);
  const json full = checksOf(copy.document());
  construction::checkmemo::setEnabled(true);
  EXPECT_TRUE(memo == full) << where << ": " << firstDifference(memo, full);
}
// add_bearing_wall's preview with the memo and worked out in full (on a copy).
json previewBoth(doc::Modeler& m, const json& a, const std::string& where) {
  construction::checkmemo::setEnabled(true);
  json memo = construction::addBearingWall(m, a);
  doc::Modeler copy;
  copy.copyFrom(m);
  construction::checkmemo::setEnabled(false);
  json full = construction::addBearingWall(copy, a);
  construction::checkmemo::setEnabled(true);
  json out = memo;
  strip(memo);
  strip(full);
  std::map<std::string, std::string> memoNames, fullNames;
  renameIds(memo, memoNames);
  renameIds(full, fullNames);
  EXPECT_TRUE(memo == full) << where << ": " << firstDifference(memo, full);
  return out;
}
// Bearing walls put in one after another and the last taken out, the checks compared at each step.
void walkAndCompare(doc::Modeler& m, const std::string& name, const std::vector<json>& walls) {
  expectSameAsFull(m, name + " as opened");
  int states = 1, previews = 0, refused = 0;
  std::vector<std::string> added;
  for (std::size_t k = 0; k < walls.size(); ++k) {
    json a = walls[k];
    const std::string where = name + " wall " + std::to_string(k + 1) + " " + a.dump();
    const json p = previewBoth(m, a, where + " preview");
    ++previews;
    if (p.value("status", std::string()) != "ok") {  // refused the same way with and without the memo
      ++refused;
      continue;
    }
    a["preview"] = false;
    a["expected_revision"] = p.at("revision");
    added.push_back(construction::addBearingWall(m, a).at("id"));
    expectSameAsFull(m, where + " applied");
    ++states;
  }
  if (!added.empty()) {
    construction::removeBearingWall(m, {{"id", added.back()}, {"preview", false}, {"expected_revision", m.history().revision()},
                                        {"on_modified", "preserve"}});
    expectSameAsFull(m, name + " " + added.back() + " removed");
    ++states;
  }
  const auto c = construction::checkmemo::counts();
  std::cout << "[ compared ] " << name << ": " << states << " states (the checks), " << previews << " previews (" << refused
            << " refused), " << added.size() << " walls put in; memo so far " << c.kept << " of " << c.asked << " answered"
            << std::endl;
}
}  // namespace

// On each example's copy (E, F, G, H, N; not saved): three bearing walls in a row on free bays and the last taken out;
// at every step check_structure, check_frame, the supports, the wall quantity, the N values and add_bearing_wall's
// preview are the same with the memo as worked out in full.
TEST(BwSpeed, ExamplesSameAsFullCheck) {
  if (exampleDir().empty()) GTEST_SKIP() << "SBR_BWSPEED_DIR (a folder with copies E.sbr ... N.sbr) not given";
  construction::checkmemo::clear();
  int examples = 0;
  for (const char* name : {"E", "F", "G", "H", "N"}) {
    const auto path = std::filesystem::path(exampleDir()) / (std::string(name) + ".sbr");
    if (!std::filesystem::exists(path)) continue;
    ++examples;
    doc::Modeler m;
    ASSERT_TRUE(m.load(path.string())) << path;
    std::vector<json> walls;
    for (int k = 0; k < 6 && walls.size() < 3; ++k) {
      json a = freeInterval(m, k);
      if (a.is_null()) break;
      a["kind"] = walls.size() == 1 ? "brace_cross_45x90" : "brace_45x90";
      a["verified"] = true;
      a["on_modified"] = "preserve";
      walls.push_back(a);
    }
    if (walls.empty()) {
      walls = gridBays(m, 3);
      if (walls.size() > 1) walls[1]["kind"] = "brace_cross_45x90";
    }
    walkAndCompare(m, name, walls);
  }
  EXPECT_GT(examples, 0) << "no example in " << exampleDir();
}

// Without the examples (always run): a small two-storey house (6 x 4 bays, the frame, its 布基礎, walls drawn, a window,
// the wall calculation), bearing walls put in one after another (one refused for the window) and the last taken out;
// the same comparisons at every step.
TEST(BwSpeed, SmallHouseSameAsFullCheck) {
  constexpr double M = 910;
  doc::Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  };
  const auto level = [&](const std::string& suffix) {
    for (const auto& l : m.document().settings().levels)
      if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0)
        return l.elevation;
    return 0.0;
  };
  const auto br = [](int storey, int i, int j, int u, int v) { return json{{"storey", storey}, {"from", {i, j}}, {"to", {u, v}}}; };
  json inputs = {{"x_bays", 6}, {"y_bays", 4},
                 {"braces", json::array({br(1, 0, 0, 1, 0), br(1, 5, 4, 6, 4), br(1, 0, 0, 0, 1), br(1, 6, 3, 6, 4),
                                         br(2, 0, 0, 1, 0), br(2, 5, 4, 6, 4), br(2, 0, 0, 0, 1), br(2, 6, 3, 6, 4)})}};
  const std::string frame =
      ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}}).value("frame", std::string());
  ok("generate_foundation", {{"inputs", {{"frame", frame}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const double fl1 = level("1FL"), fl2 = level("2FL");
  const json outer = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                        {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
  const std::string south = outer.at("ids")[3];
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3.5 * M, 0, fl1 + 800 + 550}},
                        {"width", 600}, {"height", 1100}, {"sill", 800}});
  const std::string interior = ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                                                  {"height", fl2 - fl1}, {"base", fl1}}).at("ids")[0];
  const auto floor = [](std::string id) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 19.87}, {"weight_kn", id == "1" ? 40 : 20}, {"wind_x_m2", 12},
                {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  };
  const auto wall = [](std::string id, std::string floor, std::string direction, json start, json end) {
    return json{{"id", id}, {"floor", floor}, {"direction", direction}, {"spec", "brace_45x90"}, {"start", start},
                {"end", end}, {"height_mm", 2700}, {"verified", true}};
  };
  ok("set_wall_calculation",
     {{"inputs",
       {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
        {"floors", {floor("1"), floor("2")}},
        {"walls", {wall("a", "1", "X", {0, 0}, {M, 0}), wall("b", "1", "X", {5 * M, 4 * M}, {6 * M, 4 * M}),
                   wall("c", "1", "Y", {0, 0}, {0, M}), wall("d", "1", "Y", {6 * M, 3 * M}, {6 * M, 4 * M}),
                   wall("e", "2", "X", {0, 0}, {M, 0}), wall("f", "2", "X", {5 * M, 4 * M}, {6 * M, 4 * M}),
                   wall("g", "2", "Y", {0, 0}, {0, M}), wall("h", "2", "Y", {6 * M, 3 * M}, {6 * M, 4 * M})}}}}});
  construction::checkmemo::clear();
  walkAndCompare(m, "small house",
                 {{{"wall", interior}, {"from", "X4/Y2"}, {"to", "X4/Y3"}, {"kind", "brace_45x90"}, {"verified", true}},
                  {{"wall", south}, {"from", "X4/Y1"}, {"to", "X5/Y1"}, {"kind", "brace_45x90"}, {"verified", true}},  // the window: refused
                  {{"wall", interior}, {"from", "X4/Y3"}, {"to", "X4/Y4"}, {"kind", "brace_cross_45x90"}, {"verified", true}},
                  {{"wall", south}, {"from", "X5/Y1"}, {"to", "X6/Y1"}, {"kind", "plywood_n50_150"}, {"verified", true}}});
  const auto c = construction::checkmemo::counts();
  EXPECT_GT(c.kept, 0) << "the memo answered nothing";
}
