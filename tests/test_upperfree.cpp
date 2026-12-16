// Lane upperfree (docs/lanes/upperfree.md): generate_frame {from_walls} and generate_frame with a second storey that is
// not a rectangle inside the first: an L (the 2nd storey's outline with a notch), and an overhang (the 2nd storey
// reaching out past the 1st storey's wall, 跳ね出し), and the rough lean-to (下屋) of a smaller second storey with no roof
// drawn (wallframe.md §10: its beams ran through the 2nd storey's columns and studs, COM-01).
#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

struct UpperFree : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  void debug(const json& j) {
    if (const char* f = std::getenv("SBR_UF_DEBUG")) std::ofstream(f, std::ios::app) << j.dump(1) << "\n";
  }
  void outer(json points, double base, double height) {
    ok("create_wall", {{"points", points}, {"type", "exterior_siding"}, {"base", base}, {"height", height}});
  }
  json make(json args = {{"from_walls", true}}) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  struct Part {
    std::string kind, key, id;
    double x0, y0, z0, x1, y1, z1;
  };
  std::vector<Part> parts(const std::string& kind = "") {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || (!kind.empty() && k->second != kind)) continue;
      const auto key = o.attributes.find("frame_key");
      if (key == o.attributes.end()) continue;
      Part p{k->second, key->second, o.id};
      m.document().worldBounds(o).Get(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1);
      out.push_back(p);
    }
    return out;
  }
  // a column (or through column) standing at the plan point, spanning the height z
  bool columnAt(double px, double py, double z, const char* kind = nullptr) {
    for (const auto& p : parts()) {
      if (p.kind != "column" && p.kind != "through_column") continue;
      if (kind && p.kind != kind) continue;
      if (std::abs((p.x0 + p.x1) / 2 - px) < 5 && std::abs((p.y0 + p.y1) / 2 - py) < 5 && p.z0 < z && p.z1 > z) return true;
    }
    return false;
  }
  // check_frame's fails of the shape rules, by rule, with the failing parts' keys
  std::map<std::string, std::vector<std::string>> fails(const std::vector<std::string>& rules = {"COM-01", "COM-02", "TMB-01", "TMB-02"}) {
    std::map<std::string, std::vector<std::string>> out;
    const json checks = ok("check_frame", {{"system", "timber"}, {"rules", rules}});
    for (const auto& r : checks.value("results", json::array())) {
      if (r.value("status", std::string()) != "fail") continue;
      std::string keys;
      for (const char* field : {"targets", "ids", "objects"})
        for (const auto& t : r.value(field, json::array()))
          if (t.is_string())
            if (const Object* o = m.document().find(t.get<std::string>()))
              keys += (keys.empty() ? "" : " + ") + (o->attributes.count("frame_key") ? o->attributes.at("frame_key") : o->name);
      out[r.value("rule", std::string())].push_back(keys.empty() ? r.dump().substr(0, 300) : keys);
      debug({{"rule", r.value("rule", json())}, {"keys", keys}, {"text", r.value("text", json())}});
    }
    return out;
  }
  static int count(const std::map<std::string, std::vector<std::string>>& f) {
    int n = 0;
    for (const auto& [rule, list] : f) n += static_cast<int>(list.size());
    return n;
  }
};
}  // namespace

// An L-shaped second storey on a rectangular first storey (1F 6 x 4 bays; 2F the L of 4 x 2 bays along the south and
// 2 x 2 bays to the north-west). The frame is made from the walls: the 2nd storey's 胴差 runs round the L, its floor beams
// stop at the L's outline, a column stands at each corner of the L (the 入隅 on the floor beams over the room below), and
// nothing of the frame clashes or ends on nothing.
TEST_F(UpperFree, AnLShapedSecondStorey) {
  outer(json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}}), FL1, FL2 - FL1);
  outer(json::array({{0, 0}, {0, 4 * M}, {2 * M, 4 * M}, {2 * M, 2 * M}, {4 * M, 2 * M}, {4 * M, 0}, {0, 0}}), FL2, PLATE - FL2);
  const json made = make();
  const json& r = made.at("from_walls");
  debug(r);
  ASSERT_TRUE(r.at("second_floor").contains("rectangles")) << r.at("second_floor").dump();
  // the 2nd storey's corners have columns: the 入隅 X3/Y3 (2M, 2M) over a room of the 1st storey stands on the beams
  for (const auto& [px, py] : std::vector<std::pair<double, double>>{{0, 0}, {4 * M, 0}, {4 * M, 2 * M}, {2 * M, 2 * M}, {2 * M, 4 * M}, {0, 4 * M}})
    EXPECT_TRUE(columnAt(px, py, FL2 + 1000)) << px << "," << py;
  EXPECT_FALSE(columnAt(2 * M, 2 * M, FL1 + 1000)) << "no column in the room under the 入隅";
  EXPECT_FALSE(columnAt(4 * M, 2 * M, FL1 + 1000)) << "no column in the room under the corner";
  // no column of the 2nd storey outside the L (the north-east part is a lean-to)
  EXPECT_FALSE(columnAt(4 * M, 4 * M, FL2 + 1000));
  EXPECT_FALSE(columnAt(3 * M, 3 * M, FL2 + 1000));
  // the 胴差 round the L, no 2nd-floor beam over the lean-to
  for (const auto& p : parts()) {
    if ((p.kind != "floor_beam" && p.kind != "rim_beam") || p.z1 < FL2 - 600 || p.z1 > FL2) continue;
    const double cx = (p.x0 + p.x1) / 2, cy = (p.y0 + p.y1) / 2;
    EXPECT_FALSE(cx > 2 * M + 60 && cy > 2 * M + 60) << p.key << " over the lean-to";
  }
  // no clash, no beam end or column foot on nothing
  const auto f = fails();
  EXPECT_EQ(count(f), 0) << json(f).dump();
  // made again, the same frame (the record reads the same)
  const json again = ok("frame_from_walls");
  ASSERT_FALSE(again.at("frames").empty());
  EXPECT_FALSE(again.at("frames")[0].value("stale", true)) << again.at("frames")[0].dump().substr(0, 800);
}

// The same L given to generate_frame by its rectangles (no walls): the frame of the L is made without from_walls too.
TEST_F(UpperFree, AnLGivenAsRectangles) {
  make({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2},
                    {"second_floor", {{"rectangles", json::array({{{"x", {0, 4}}, {"y", {0, 2}}}, {{"x", {0, 2}}, {"y", {2, 4}}}})}}}}}});
  int rims = 0;
  for (const auto& p : parts("rim_beam")) ++rims;
  EXPECT_GE(rims, 6) << "the L's six sides";
  // through columns at the L's corners over the first storey's outline
  EXPECT_FALSE(parts("through_column").empty());
  // no clash; the only ends on nothing are the first storey's columns standing in its room under the L's walls with no
  // sill under them (made from a grid with no interior_sills: as under a rectangle's wall inside the first storey)
  auto f = fails();
  for (const auto& k : f["COM-02"]) EXPECT_TRUE(k.rfind("column/", 0) == 0 && k.size() > 2 && k.substr(k.size() - 2) == "/1") << k;
  f.erase("COM-02");
  EXPECT_EQ(count(f), 0) << json(f).dump();
}

// An overhang to the north (2F 4 x 5 bays on a 1F of 4 x 4): the second floor's beams along Y run on over the first
// storey's north wall to the 胴差 out there (跳ね出し梁, 要確認); the 2nd storey's columns out there stand on them, with
// no first-storey column under them and no through column at the overhang's root.
TEST_F(UpperFree, AnOverhangToTheNorth) {
  outer(json::array({{0, 0}, {0, 4 * M}, {4 * M, 4 * M}, {4 * M, 0}, {0, 0}}), FL1, FL2 - FL1);
  outer(json::array({{0, 0}, {0, 5 * M}, {4 * M, 5 * M}, {4 * M, 0}, {0, 0}}), FL2, PLATE - FL2);
  const json made = make();
  debug(made.value("overhang", json()));
  debug(made.at("from_walls").value("beams", json()));
  EXPECT_EQ(made.at("from_walls").value("overhang_bays", 0), 4);
  // the tips: 2nd storey's columns, nothing under them
  for (const double px : {0.0, 4 * M}) {
    EXPECT_TRUE(columnAt(px, 5 * M, FL2 + 1000)) << px;
    EXPECT_FALSE(columnAt(px, 5 * M, FL1 + 1000)) << px;
    // the root (on the 1F north wall): columns in both storeys, not a through column (the 胴差 runs on over it)
    EXPECT_TRUE(columnAt(px, 4 * M, FL1 + 1000)) << px;
    EXPECT_FALSE(columnAt(px, 4 * M, FL1 + 1000, "through_column")) << px;
  }
  // the cantilevers: told, 要確認, and their beams reach out over the wall from inside
  const json notes = made.value("overhang", json::array());
  int cantilevers = 0;
  for (const auto& n : notes) {
    EXPECT_EQ(n.value("status", std::string()), "要確認") << n.dump();
    if (n.value("kind", std::string()) == "cantilever") {
      ++cantilevers;
      EXPECT_NEAR(n.value("over_mm", 0.0), M, 2) << n.dump();
      EXPECT_GE(n.value("back_mm", 0.0), n.value("over_mm", 0.0)) << n.dump();
    }
  }
  // the 胴差 on X1 and X5, the 大梁 on X2 and X4 (lane floorfound D-17: 大梁 every second line; X3 has none)
  EXPECT_GE(cantilevers, 4) << notes.dump();
  // the beams' sizing leaves them as they are (要確認)
  for (const auto& b : made.at("from_walls").value("beams", json::array()))
    for (const auto& k : b.value("beams", json::array()))
      if (k.get<std::string>().find("cross") == std::string::npos && b.value("status", std::string()) == "chosen")
        for (const auto& n : notes) EXPECT_NE(n.value("key", std::string()), k.get<std::string>()) << b.dump();
  const auto f = fails();
  EXPECT_EQ(count(f), 0) << json(f).dump();
  // check_frame takes the cantilever ends as cantilevers (not as an end on nothing)
  const json checks = ok("check_frame", {{"system", "timber"}, {"rules", {"COM-02"}}});
  int ends = 0;
  for (const auto& r : checks.at("results"))
    ends += r.value("reason_code", std::string()) == "cantilever_end" || r.value("reason_code", std::string()) == "long_cantilever";
  EXPECT_GT(ends, 0);
}

// An overhang to the east (2F 5 x 4 bays on a 1F of 4 x 4): the cross beams along X run on over the first storey's east
// wall (not ending on the floor beam there, which is cut at them), out to the 胴差 at the tip.
TEST_F(UpperFree, AnOverhangToTheEast) {
  outer(json::array({{0, 0}, {0, 4 * M}, {4 * M, 4 * M}, {4 * M, 0}, {0, 0}}), FL1, FL2 - FL1);
  outer(json::array({{0, 0}, {0, 4 * M}, {5 * M, 4 * M}, {5 * M, 0}, {0, 0}}), FL2, PLATE - FL2);
  const json made = make();
  debug(made.value("overhang", json()));
  EXPECT_EQ(made.at("from_walls").value("overhang_bays", 0), 4);
  // a cross beam on each inner row runs over x = 4M
  for (const double py : {1 * M, 2 * M, 3 * M}) {
    int over = 0;
    for (const auto& p : parts("floor_beam"))
      if (p.z1 > FL2 - 600 && p.z1 <= FL2 && std::abs((p.y0 + p.y1) / 2 - py) < 60 && p.x0 < 4 * M - 100 && p.x1 > 4 * M + 100) ++over;
    EXPECT_EQ(over, 1) << py;
  }
  EXPECT_TRUE(columnAt(5 * M, 0, FL2 + 1000));
  EXPECT_FALSE(columnAt(5 * M, 0, FL1 + 1000));
  EXPECT_FALSE(columnAt(4 * M, 2 * M, FL2 + 1000)) << "no 2nd-storey column inside its room over the 1F wall";
  EXPECT_TRUE(columnAt(4 * M, 2 * M, FL1 + 1000)) << "the 1F wall's column under the cantilever";
  const auto f = fails();
  EXPECT_EQ(count(f), 0) << json(f).dump();
}

// A smaller rectangular second storey with no roof drawn: the rough lean-to's beams do not run through the second
// storey's columns, studs or braces (wallframe.md §10, COM-01).
TEST_F(UpperFree, TheRoughLeanToMissesTheUpperWall) {
  outer(json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}}), FL1, FL2 - FL1);
  outer(json::array({{0, 0}, {0, 4 * M}, {4 * M, 4 * M}, {4 * M, 0}, {0, 0}}), FL2, PLATE - FL2);
  make();
  const auto f = fails({"COM-01"});
  EXPECT_EQ(count(f), 0) << json(f).dump();
}
