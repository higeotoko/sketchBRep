// Lane opening-columns (A1-11, docs/406 §2 案 A, docs/lanes/opening-columns.md): a column each side of an opening wider
// than one module, chosen in the frame's inputs (opening_side_columns: "none", the default, or "auto"), on the
// half-module just clear of the opening, on a sill (first storey) or on a second-floor beam held up there (second
// storey), told in the result (added_side_columns) and on the part (attribute opening_side). And the proposal to
// move an opening between two grid-line columns (opening_alignment), told only: the opening is not moved. And
// (docs/406 決まった事・その 2 の 5) the second-storey part of a through column left out in a first-storey opening
// kept as a 管柱 (through_column_upper_in_openings: keep, the default / drop).
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <gp.hxx>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct SideColumns : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, const json& args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  // Through the AI command (the same path the MCP tool generate_frame takes).
  json frame(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return run("generate_frame", args);
  }
  std::map<std::string, const Object*> byKey() const {
    std::map<std::string, const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key")) out[o.attributes.at("frame_key")] = &o;
    return out;
  }
  Bnd_Box box(const std::string& key) const { return m.document().worldBounds(*byKey().at(key)); }
  static double mid(const Bnd_Box& b, int axis) {
    return axis == 0 ? (b.CornerMin().X() + b.CornerMax().X()) / 2 : (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
  }
  // The frame's columns (kind column / through_column) on the line y = 0, by their X (rounded) and storey layer.
  std::set<std::pair<long long, std::string>> columnsOnY0() const {
    std::set<std::pair<long long, std::string>> out;
    for (const auto& o : m.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || (kind->second != "column" && kind->second != "through_column")) continue;
      const auto b = m.document().worldBounds(o);
      if (std::abs(mid(b, 1)) > 1) continue;
      out.insert({std::llround(mid(b, 0)), o.layer});
    }
    return out;
  }
  int studsAt(double x0) const {
    int n = 0;
    for (const auto& o : m.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "stud") continue;
      const auto b = m.document().worldBounds(o);
      if (std::abs(mid(b, 1)) < 1 && std::abs(mid(b, 0) - x0) < 1) ++n;
    }
    return n;
  }
  static bool warns(const json& result, const std::string& text) {
    for (const auto& w : result.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  int collisions() const {
    const auto result = construction::checkFrame(m.document(), R"({"rules":["COM-01"]})");
    EXPECT_TRUE(result) << result.error();
    int n = 0;
    const json report = json::parse(*result);  // kept: a range-for over a temporary's member would dangle
    for (const auto& row : report.at("results"))
      n += row.at("targets").empty() ? row.at("measured").at("collisions").get<int>() : 1;
    return n;
  }
  double elevation(const json& result, const std::string& level) const {
    const std::string id = result.at("levels").at(level);
    for (const auto& l : m.document().settings().levels)
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << level;
    return 0;
  }
  // 8 x 4 bays, two storeys; the south walls (Y1) of both storeys with windows of the given width at the given X.
  // Returns the first frame's result; hosts get the walls.
  json southWalls(std::vector<ObjectId>& hosts, const std::vector<std::pair<double, double>>& first,
                  const std::vector<std::pair<double, double>>& second) {
    const auto made = frame({{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"}}}});
    const double fl1 = elevation(made, "first_fl"), fl2 = elevation(made, "second_fl");
    for (const auto& [fl, list] : {std::make_pair(fl1, first), std::make_pair(fl2, second)}) {
      const auto walls = m.createWalls({{0, 0, fl}, {7280, 0, fl}}, 120, 2400);
      EXPECT_TRUE(walls) << walls.error();
      if (!walls) continue;
      hosts.push_back(walls->front());
      for (const auto& [at, width] : list) {
        const auto o = m.placeOpeningAt(walls->front(), gp::DY().Reversed(), gp_Pnt(at, 0, fl + 1450), width, 1100, 900);
        EXPECT_TRUE(o) << o.error();
      }
    }
    return made;
  }
  json regenerate(const json& first, const std::vector<ObjectId>& hosts, const json& more) {
    json inputs = {{"opening_hosts", hosts}, {"omit_columns_in_openings", true}};
    inputs.update(more);
    return frame({{"replace", first.at("frame")}, {"inputs", inputs}});
  }
};
}  // namespace

// A 1,650 window on each storey at X 2,275 (1,450-3,100, as example F's 主寝室 南): the grid columns X3 and X4 in it
// are left out (docs/343); asked for, a column stands on each side on the 455 grid just clear of it (1,365 and 3,185:
// the column's 105 section clear of the edge), the first-storey one from the sill to the rim beam, the second-storey
// one from the rim beam (held by the first-storey one) to the eave beam. The stud at 1,365 gives way.
TEST_F(SideColumns, WideOpeningsGetAColumnEachSide) {
  std::vector<ObjectId> hosts;
  const auto first = southWalls(hosts, {{2275, 1650}}, {{2275, 1650}});
  const auto none = regenerate(first, hosts, json::object());
  EXPECT_TRUE(none.at("added_side_columns").empty());
  const int studs = studsAt(1365), collisionsBefore = collisions();
  EXPECT_EQ(studs, 0);  // lane framefix (D-1): without the side columns, the 窓柱 (1,397.5) stands there
  const auto r = regenerate(first, hosts, {{"opening_side_columns", "auto"}});
  const auto& added = r.at("added_side_columns");
  ASSERT_EQ(added.size(), 4u) << added.dump() << r.at("warnings").dump();
  std::set<std::pair<long long, int>> at;
  const auto all = byKey();
  for (const auto& a : added) {
    const std::string key = a.at("key");
    ASSERT_TRUE(all.count(key)) << key;
    at.insert({std::llround(mid(box(key), 0)), a.at("storey").get<int>()});
    EXPECT_NEAR(mid(box(key), 1), 0, 1);
    EXPECT_EQ(all.at(key)->attributes.at("kind"), "column");
    EXPECT_FALSE(all.at(key)->attributes.at("opening_side").empty());
    // Its head and foot connections, named as the N value reads them (column/i/j/1: .../foot, .../head).
    const std::string stem = key.substr(0, key.rfind('/')) + (a.at("storey") == 2 ? "/2" : "");
    EXPECT_TRUE(all.count(stem + "/foot") && all.count(stem + "/head")) << stem;
  }
  EXPECT_EQ(at, (std::set<std::pair<long long, int>>{{1365, 1}, {3185, 1}, {1365, 2}, {3185, 2}}));
  EXPECT_EQ(added[0].at("at"), "X2+455・Y1");
  // Heights: the first-storey column under the rim beam, the second-storey one on it, under the eave beam.
  for (const auto& a : added) {
    const Bnd_Box b = box(a.at("key"));
    if (a.at("storey") == 1)
      EXPECT_LT(b.CornerMax().Z(), elevation(r, "second_fl"));
    else
      EXPECT_GT(b.CornerMin().Z(), elevation(r, "second_fl") - 400);
  }
  EXPECT_EQ(studsAt(1365), 0);
  // Nothing added collides with anything (COM-01 as without them).
  EXPECT_LE(collisions(), collisionsBefore);
  // Saved with the frame: regenerating without the key keeps them.
  const auto again = frame({{"replace", r.at("frame")}, {"inputs", json::object()}});
  EXPECT_EQ(again.at("added_side_columns").size(), 4u);
}

// The default (and "none"): nothing added, the frame as before.
TEST_F(SideColumns, NoneAddsNothing) {
  std::vector<ObjectId> hosts;
  const auto first = southWalls(hosts, {{2275, 1650}}, {{2275, 1650}});
  regenerate(first, hosts, json::object());
  const auto before = columnsOnY0();
  const auto r = regenerate(first, hosts, {{"opening_side_columns", "none"}});
  EXPECT_TRUE(r.at("added_side_columns").empty());
  EXPECT_EQ(columnsOnY0(), before);
  EXPECT_EQ(studsAt(1365), 0);  // lane framefix (D-1): the 窓柱 beside the window (1,397.5) takes the stud's place
  for (const auto& [key, o] : byKey()) EXPECT_EQ(key.find("/side/"), std::string::npos) << key;
}

// Only a second-storey window: under its sides there is no first-storey column (a stud; the rim beam is held at
// the grid columns only), so no second-storey column is added (the load is not put on a beam's mid-span), and the
// result says why. A window of 780 (not wider than the module) gets none.
TEST_F(SideColumns, SecondStoreyNeedsAColumnUnderAndNarrowOnesGetNone) {
  std::vector<ObjectId> hosts;
  const auto first = southWalls(hosts, {{5005, 780}}, {{2275, 1650}});
  const auto r = regenerate(first, hosts, {{"opening_side_columns", "auto"}});
  EXPECT_TRUE(r.at("added_side_columns").empty()) << r.at("added_side_columns").dump();
  EXPECT_TRUE(warns(r, "開口の脇の柱を足せませんでした")) << r.at("warnings").dump();
  EXPECT_TRUE(warns(r, "下から支えられていません"));
}

// The proposal to align: the window at 2,275 is between no pair of grid-line columns (X3 and X4 stand in it); moved
// by 455 it sits between X2 and X4 (or X3 and X5). Told, not done: the opening stays where it was. A window
// already between two grid columns (2,730: X3-X5) gets none.
TEST_F(SideColumns, AlignmentIsProposedNotMade) {
  std::vector<ObjectId> hosts;
  const auto first = southWalls(hosts, {{2275, 1650}}, {{5460, 1650}});
  const auto r = regenerate(first, hosts, json::object());
  const auto& proposals = r.at("opening_alignment");
  ASSERT_EQ(proposals.size(), 1u) << proposals.dump();
  const auto& p = proposals[0];
  EXPECT_EQ(p.at("storey"), 1);
  EXPECT_EQ(p.at("line"), "Y1");
  EXPECT_EQ(p.at("direction"), "x");
  EXPECT_EQ(std::llabs(p.at("shift_mm").get<long long>()), 455);
  EXPECT_NE(p.at("text").get<std::string>().find("通り芯"), std::string::npos);
  const auto list = m.openings(hosts[0]);
  ASSERT_TRUE(list);
  ASSERT_EQ(list->size(), 1u);
  EXPECT_NEAR(list->front().center.X(), 2275, 1);
}

// Lane shapes3 (家 e, bays of 900・1,000・900・900): a window of 900 fits between the columns of the 1,000 bay alone, and
// that bay is in the next room: no move is proposed past the wall between them (1,400 mm away before: move_opening
// refused it, or the window would have left its room). With no wall there, it is proposed as before.
TEST_F(SideColumns, NoMoveIsProposedIntoTheNextRoom) {
  const auto made = frame({{"inputs", {{"axes", {{"x", {0, 900, 1900, 2800, 3700}}, {"y", {0, 910, 1820, 2730}}}}, {"roof", "gable"}}}});
  const double fl = elevation(made, "first_fl");
  const auto south = m.createWalls({{0, 0, fl}, {3700, 0, fl}}, 120, 2400);
  ASSERT_TRUE(south) << south.error();
  ASSERT_TRUE(m.placeOpeningAt(south->front(), gp::DY().Reversed(), gp_Pnt(2800, 0, fl + 1450), 900, 1100, 900));
  const std::vector<ObjectId> hosts{south->front()};
  const auto open = regenerate(made, hosts, json::object());
  ASSERT_EQ(open.at("opening_alignment").size(), 1u) << open.at("opening_alignment").dump();
  EXPECT_EQ(open.at("opening_alignment")[0].at("shift_mm"), -1400);
  ASSERT_TRUE(m.createWalls({{1900, 0, fl}, {1900, 2730, fl}}, 120, 2400));
  const auto parted = regenerate(open, hosts, json::object());
  EXPECT_TRUE(parted.at("opening_alignment").empty()) << parted.at("opening_alignment").dump();
}

// docs/406 決まった事・その 2 の 5: a through column left out in a first-storey window keeps its second-storey part as
// a 管柱 (column/i/j/2 with its connections). The first-storey column under it is the one left out, so the 胴差 is not
// held there: it stands on the 胴差 over the window all the same (the integrator's 案 B), told: the result
// (kept_upper_columns held:false, the beams), a warning, the attributes beam_over_opening / carries_column, and
// check_frame TMB-01 要確認 (not_evaluated) with the column and the 胴差 as targets. "drop" leaves it out as before.
TEST_F(SideColumns, UpperPartOfAThroughColumnInAWindowStaysOnTheRimBeam) {
  std::vector<ObjectId> hosts;
  const auto first = southWalls(hosts, {{2730, 1650}}, {});  // 1,905-3,555: X4 (2,730, a through column) in it
  const auto r = regenerate(first, hosts, {{"through_columns", "perimeter"}});  // lane posts (D-15): the through columns as before (the default is key now)
  const auto& notes = r.at("kept_upper_columns");
  ASSERT_EQ(notes.size(), 1u) << notes.dump();
  EXPECT_EQ(notes[0].at("at"), "X4Y1");
  EXPECT_EQ(notes[0].at("key"), "column/3/0/2");
  EXPECT_TRUE(notes[0].at("kept").get<bool>());
  EXPECT_FALSE(notes[0].at("held").get<bool>());
  EXPECT_FALSE(notes[0].at("beams").empty());
  EXPECT_TRUE(warns(r, "胴差が開口の上で2階の柱を受けます（梁の大きさは未評価）")) << r.at("warnings").dump();
  const auto all = byKey();
  ASSERT_TRUE(all.count("column/3/0/2"));
  EXPECT_FALSE(all.count("column/3/0/1"));
  EXPECT_TRUE(all.count("column/3/0/2/foot") && all.count("column/3/0/2/head"));
  EXPECT_EQ(all.at("column/3/0/2")->attributes.at("kind"), "column");
  EXPECT_FALSE(all.at("column/3/0/2")->attributes.at("beam_over_opening").empty());
  // On the 胴差: its foot at the 胴差's top.
  const std::string rim = notes[0].at("beams")[0];
  ASSERT_TRUE(all.count(rim));
  EXPECT_EQ(all.at(rim)->attributes.at("carries_column"), "column/3/0/2");
  EXPECT_NEAR(box("column/3/0/2").CornerMin().Z(), box(rim).CornerMax().Z(), 1);
  // check_frame: 要確認, the column and the 胴差 to jump to.
  const auto checked = construction::checkFrame(m.document(), R"({"rules":["TMB-01"]})");
  ASSERT_TRUE(checked) << checked.error();
  bool found = false;
  const json report = json::parse(*checked);
  for (const auto& row : report.at("results"))
    if (row.at("reason_code") == "column_on_beam_over_opening") {
      found = true;
      EXPECT_EQ(row.at("status"), "not_evaluated");
      const auto targets = row.at("targets").get<std::vector<std::string>>();
      EXPECT_EQ(targets.front(), all.at("column/3/0/2")->id);
      EXPECT_NE(std::find(targets.begin(), targets.end(), all.at(rim)->id), targets.end());
    }
  EXPECT_TRUE(found);
  const auto drop = regenerate(first, hosts, {{"through_column_upper_in_openings", "drop"}});
  EXPECT_TRUE(drop.at("kept_upper_columns").empty());
  EXPECT_FALSE(warns(drop, "胴差が開口の上で2階の柱を受けます"));
  EXPECT_FALSE(byKey().count("column/3/0/2"));
}

// Example F (tools/examples/example_f.py, the calls it writes: example_f_calls.json): its frame, walls and openings,
// and the frame made again with the openings and braces as the script does. Lane struct3 left one eave joint
// warning (the south eave beam of the second storey: the columns X3・X4・X6・X7 left out in the windows, the roof
// beams landing between X2・X5・X9, no place within 4,000 out of a loaded bay). With opening_side_columns the
// windows' side columns stand and the warning goes. The script is not changed (whether it uses the setting is the
// integrator's and the owner's call).
TEST_F(SideColumns, ExampleFEaveJointWarningGoes) {
  std::ifstream in(SBR_SOURCE_DIR "/tools/examples/example_f_calls.json");
  ASSERT_TRUE(in) << "example_f_calls.json";
  const json calls = json::parse(in);
  std::map<std::string, json> saved;
  const std::function<json(const json&)> resolve = [&](const json& v) -> json {
    if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') {
      std::stringstream path(v.get<std::string>().substr(1));
      std::string part;
      std::getline(path, part, '.');
      json at = saved.at(part);
      while (std::getline(path, part, '.')) at = at.is_array() ? at.at(std::stoul(part)) : at.at(part);
      return at;
    }
    if (v.is_array() || v.is_object()) {
      json out = v;
      for (auto& [k, item] : out.items()) item = resolve(item);
      return out;
    }
    return v;
  };
  json regen;
  for (const auto& c : calls) {
    const std::string tool = c.at("tool");
    json args = c.value("args", json::object());
    if (tool == "generate_frame") {
      if (args.value("preview", false)) continue;
      args.erase("expected_revision");
      if (args.contains("replace")) {  // the frame made again with the openings: the step under test
        regen = resolve(args);
        break;
      }
    } else if (tool != "create_wall" && tool != "place_openings") {
      continue;
    }
    args = resolve(args);
    args.erase("preview");
    const json result = tool == "generate_frame" ? frame(args) : run(tool, args);
    if (c.contains("save")) saved[c.at("save").get<std::string>()] = result;
  }
  ASSERT_FALSE(regen.is_null());
  ASSERT_EQ(regen.at("inputs").value("opening_side_columns", std::string("none")), "none");
  const auto jointWarnings = [](const json& r) {
    json out = json::array();
    for (const auto& w : r.at("warnings"))
      if (w.get<std::string>().find("の継手 ") != std::string::npos) out.push_back(w);
    return out;
  };
  // As before this lane (the upper parts of the through columns in the first-storey windows dropped): for the record.
  json old = regen;
  old["inputs"]["through_column_upper_in_openings"] = "drop";
  old["inputs"]["through_columns"] = "perimeter";  // lane posts (D-15): the through columns as before (the default is key now) (the example as it was made)
  const auto dropped = frame(old);
  // Lane framefix (D-1): the 窓柱 beside the windows carry the 桁 there, so its joint finds a support with no side column
  // asked for: the warning is gone already.
  ASSERT_EQ(jointWarnings(dropped).size(), 0u) << jointWarnings(dropped).dump();
  const int collisionsDropped = collisions();
  regen["replace"] = dropped.at("frame");
  regen["inputs"]["through_column_upper_in_openings"] = "keep";  // the default (the inputs are kept with the frame)
  // As the script does (the defaults): the one eave joint (lane struct3's remainder) stays.
  const auto before = frame(regen);
  std::cout << "[example F] counts drop+none " << dropped.at("counts").dump() << " COM-01 " << collisionsDropped
            << "\n[example F] kept upper columns:";
  std::set<std::string> kept;
  for (const auto& k : before.at("kept_upper_columns")) {
    std::cout << " " << k.dump();
    if (k.at("kept").get<bool>()) kept.insert(k.at("at").get<std::string>());
  }
  std::cout << std::endl;
  // docs/406 その 2 の 5: the upper parts of the through columns in the first-storey openings stay (on the 胴差).
  EXPECT_EQ(kept, (std::set<std::string>{"X1Y7", "X8Y1", "X9Y3", "X9Y6"}));
  const auto warnBefore = jointWarnings(before);
  ASSERT_EQ(warnBefore.size(), 0u) << warnBefore.dump();  // (lane framefix D-1: the 窓柱, as above)
  EXPECT_TRUE(before.at("added_side_columns").empty());
  const int collisionsBefore = collisions();
  // With the side columns.
  json asked = regen;
  asked["replace"] = before.at("frame");
  asked["inputs"]["opening_side_columns"] = "auto";
  const auto after = frame(asked);
  EXPECT_TRUE(jointWarnings(after).empty()) << jointWarnings(after).dump();
  const auto& added = after.at("added_side_columns");
  EXPECT_FALSE(added.empty());
  std::set<std::string> places;
  for (const auto& a : added) places.insert(std::to_string(a.at("storey").get<int>()) + "F " + a.at("at").get<std::string>());
  // 主寝室 南 (2nd storey, 1,450-3,100) and LDK 南1 under it: both sides on both storeys.
  for (const auto* p : {"1F X2+455・Y1", "1F X4+455・Y1", "2F X2+455・Y1", "2F X4+455・Y1"}) EXPECT_TRUE(places.count(p)) << p;
  // For the record (docs/lanes/opening-columns.md).
  std::cout << "[example F] side columns " << added.size() << ":";
  for (const auto& p : places) std::cout << " " << p;
  std::cout << "\n[example F] counts before " << before.at("counts").dump() << "\n[example F] counts after  "
            << after.at("counts").dump() << "\n[example F] COM-01 before " << collisionsBefore << " after " << collisions()
            << "\n[example F] warnings after:";
  for (const auto& w : after.at("warnings"))
    if (w.get<std::string>().find("開口の脇の柱") != std::string::npos) std::cout << "\n  " << w.get<std::string>();
  std::cout << "\n[example F] alignment:";
  for (const auto& a : after.at("opening_alignment")) std::cout << "\n  " << a.at("text").get<std::string>();
  std::cout << std::endl;
}
