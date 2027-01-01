// Lane handcheck3 (docs/lanes/handcheck3.md): the quantities of three fictitious houses, made with the commands, against a
// calculation written apart from the application (docs/lanes/handcheck3/hand.py, hand_layers.py: the houses' dimensions and
// 公共建築数量積算基準 only). The dimensions and the values by hand are in tests/data/handcheck3.json (make_data.py).
// P: an L with a lean-to. Q: the upper storey stands out, a 根太 floor upstairs. R: one shed roof, a void.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

const json& data() {
  static const json all = [] {
    std::ifstream in(std::string(SBR_TEST_DATA_DIR) + "/handcheck3.json", std::ios::binary);
    return json::parse(in);
  }();
  return all;
}

bool says(const std::vector<std::string>& notes, const std::string& words) {
  return std::any_of(notes.begin(), notes.end(), [&](const std::string& n) { return n.find(words) != std::string::npos; });
}

struct HandCheck3 : testing::TestWithParam<const char*> {
  Modeler m;
  api::CommandApi api{m};
  json h, hand, foundation;

  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json scaled(const json& points) {
    json out = json::array();
    for (const auto& p : points) out.push_back({p.at(0).get<double>() * M, p.at(1).get<double>() * M});
    return out;
  }

  void SetUp() override {
    const json& one = data().at(GetParam());
    h = one.at("spec"), hand = one.at("hand");
    const json& l = h.at("lv");
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", std::vector<double>(std::string(GetParam()) == "P" ? 12 : 8, M)}, {"y_spacings", std::vector<double>(std::string(GetParam()) == "R" ? 6 : 8, M)}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", l[0]}}, {{"name", "2FL"}, {"elevation", l[1]}}, {{"name", "軒高"}, {"elevation", l[2]}}}}});
    for (int storey : {1, 2}) {
      json rooms = json::array();
      for (const auto& r : h.at("rooms")) {
        if (r[0] != storey) continue;
        const std::string name = r[1];
        json openings = json::array();
        for (const auto& o : h.at("op")) {
          if (o.at("st") != storey || o.at("room") != name) continue;
          json q = {{"kind", o.at("kind")}, {"width", o.at("w")}, {"height", o.at("h")}, {"fitting", {{"type", o.at("kind") == "window" ? "sliding_double" : "swing_single"}}}};
          if (o.contains("side")) q["side"] = o.at("side"), q["at"] = o.at("at"), q["sill"] = o.at("sill");
          else q["to"] = o.at("to");
          openings.push_back(q);
        }
        json rect = json::array();
        for (const auto& v : r[2]) rect.push_back(v.get<double>() * M);
        const bool rest = name == "寝室" || name == "洋室" || name == "和室";
        rooms.push_back({{"name", name}, {"rect", rect}, {"use", name == "吹抜け" ? "吹抜け" : name == "LDK" ? "居間" : rest ? "寝室" : "玄関・廊下・階段"}, {"openings", openings},
                         {"finish", {{"ceiling_height", 2400}, {"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}}}});
      }
      json a = {{"level", std::to_string(storey) + "FL"}, {"height", l[storey].get<double>() - l[storey - 1].get<double>()}, {"exterior_type", "exterior_siding"}, {"interior_type", "interior_board"}, {"rooms", rooms}};
      if (storey == 1 && !h.at("split").empty()) a["split_at"] = scaled(h.at("split"));
      ok("layout_storey", a);
    }
    json roofs = json::array();
    for (const auto& r : h.at("roofs")) {
      const double x0 = r["r"][0].get<double>() * M, y0 = r["r"][1].get<double>() * M, x1 = r["r"][2].get<double>() * M, y1 = r["r"][3].get<double>() * M;
      json a = {{"outline", {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}}, {"kind", r["kind"]}, {"height", r["h"]}, {"pitch", r["p"]}, {"eave", r["e"]}, {"thickness", 100}};
      if (r["kind"] != "hip") a["gable_eave"] = r["v"];
      if (r["kind"] == "gable") a["gable_sides"] = {1, 3};
      if (r["kind"] == "shed") a["fall"] = r["fall"];
      if (r.contains("wall")) a["wall_sides"] = {3};
      roofs.push_back(ok("create_roof", a).at("id"));
    }
    for (const auto& id : roofs) ok("fit_walls_to_roof", {{"roof", id}});
    ok("set_roof_type", {{"ids", roofs}, {"type", "slate"}});
  }

  void frame() {
    const json& l = h.at("lv");
    ok("create_stair", {{"path", h.at("stair")}, {"width", 780}, {"base", l[0]}, {"rise", l[1].get<double>() - l[0].get<double>()}, {"risers", 14}, {"turns", 3}, {"handrail", "left"}});
    json a = {{"system", "timber"}, {"recipe", "post_beam_2storey"}, {"from_walls", true},
              {"inputs", {{"first_floor_system", h.at("floor")[0]}, {"second_floor_system", h.at("floor")[1]}, {"roof_parts", {{"sheathing", {{"thickness", 12}, {"material", "構造用合板"}}}}}}}};
    a["expected_revision"] = ok("generate_frame", a).at("revision"), a["preview"] = false;
    const json made = ok("generate_frame", a);
    json inputs = h.at("base");
    inputs["frame"] = made.at("frame");
    const json preview = ok("generate_foundation", {{"inputs", inputs}});
    foundation = ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", preview.at("revision")}});
  }

  // The sum of a take-off's figure by role.
  static std::map<std::string, double> byRole(const json& takeOff, const char* figure) {
    std::map<std::string, double> out;
    for (const auto& r : takeOff.at("rows"))
      if (r.contains(figure) && r.at(figure).is_number()) out[r.at("role")] += r.at(figure).get<double>();
    return out;
  }
};

// Each layer of the outer walls in its own middle plane (it was one area for all of them: the siding 1.4〜2.4 % too little).
TEST_P(HandCheck3, WallLayersByTheirOwnPlane) {
  const LayerQuantities q = layerQuantities(m.document());
  const std::map<std::string, std::string> names{{"窯業系サイディング", "サイディング"}, {"通気胴縁（通気層）", "通気胴縁"}, {"構造用合板", "構造用面材"}};
  int seen = 0;
  double roof = 0;
  for (const LayerQuantityRow& r : q.rows) {
    if (r.part == "屋根" && r.name == "化粧スレート") roof = r.area / 1e6;
    const auto it = names.find(r.name);
    if (r.part != "壁" || it == names.end()) continue;
    ++seen;
    const double by = hand.at("layers").at(it->second);
    EXPECT_NEAR(r.area / 1e6, by, by * 0.002) << r.name;  // the openings' and corners' rounding of the hand
    EXPECT_NEAR(r.volume, r.area * r.thickness, 1.0);
  }
  EXPECT_EQ(seen, 3);
  EXPECT_NEAR(roof, hand.at("roof").get<double>(), 0.01);
  EXPECT_TRUE(says(q.notes, "その層の厚さの中央の面"));
  EXPECT_TRUE(says(q.notes, "0.5 ㎡ 以下")) << "how the openings are counted";
  EXPECT_TRUE(says(q.notes, "天井の裏")) << "how high the walls are counted";
  EXPECT_FALSE(says(q.notes, "見ていない"));
}

// The opening schedule and the rooms, as by hand.
TEST_P(HandCheck3, OpeningsAndRooms) {
  std::map<std::string, int> counted, wanted;
  const json table = ok("opening_schedule");
  for (const auto& t : table.at("types")) {
    const std::string mark = t.at("mark");
    counted[(mark[0] == 'A' ? "外 " : "内 ") + std::to_string(std::lround(t.at("width").get<double>())) + "x" + std::to_string(std::lround(t.at("height").get<double>()))] += t.at("count").get<int>();
  }
  for (const auto& o : h.at("op"))
    ++wanted[(o.contains("side") ? "外 " : "内 ") + std::to_string(o.at("w").get<int>()) + "x" + std::to_string(o.at("h").get<int>())];
  EXPECT_EQ(counted, wanted);
  const json rooms = ok("room_schedule").at("rooms");
  ASSERT_EQ(rooms.size(), hand.at("rooms").size());
  for (const auto& r : rooms) {
    const json& by = hand.at("rooms").at(r.at("name").get<std::string>());
    EXPECT_NEAR(r.at("area_centre").get<double>(), by.at("centre").get<double>(), 0.001) << r.at("name");
    EXPECT_NEAR(r.at("area_inner").get<double>(), by.at("inner").get<double>(), 0.001) << r.at("name");
    EXPECT_NEAR(r.at("inner_perimeter").get<double>() / 1000, by.at("around").get<double>(), 0.001) << r.at("name");
  }
}

// The frame's numbers, the concrete, and what the 使用構造材料一覧表 tells of the boards.
TEST_P(HandCheck3, FrameFoundationAndBoards) {
  frame();
  const json takeOff = ok("take_off");
  auto count = byRole(takeOff, "count");
  EXPECT_EQ(count["lintel"], hand.at("lintels").get<double>());
  EXPECT_EQ(count["window_sill"], hand.at("sills").get<double>());
  EXPECT_EQ(count["floor_girder"], hand.at("girders").get<double>());
  if (hand.contains("rafters")) {
    double rafters = 0;
    for (const auto& n : hand.at("rafters")) rafters += n.get<double>();
    EXPECT_EQ(count["rafter"], rafters);
  }
  int posts = 0;
  for (const Object& o : m.document().objects())
    if (const auto it = o.attributes.find("kind"); it != o.attributes.end() && it->second == "floor_post") ++posts;
  EXPECT_EQ(posts, hand.at("posts").get<int>());

  // The stems less the passages made by themselves under the floor (600 × 330 each: as built, not in the hand's sum).
  const json& volumes = foundation.at("quantities");
  const double passages = foundation.at("auto_passages").size() * 0.6 * 0.33 * 0.15;
  EXPECT_NEAR(volumes.at("foundation_stem").at("volume_m3").get<double>() + passages, hand.at("stem").get<double>(), 0.001);
  EXPECT_NEAR(volumes.at(volumes.contains("foundation_slab") ? "foundation_slab" : "foundation_footing").at("volume_m3").get<double>(), hand.at("slab").get<double>(), 0.001);

  const draw::Table table = structuralMaterialTable(m.document());
  EXPECT_TRUE(says(table.notes, "野地板の数は、屋根の面の数")) << "3 of a 野地板 are 3 faces of the roof, not 3 boards";
  const auto areaOf = [&](const std::string& board) {
    for (const std::string& n : table.notes)
      if (const auto at = n.find(board + "："); at != std::string::npos) return std::atof(n.c_str() + at + board.size() + std::string("：").size());
    return -1.0;
  };
  EXPECT_NEAR(areaOf("野地板 厚 12"), hand.at("roof").get<double>(), hand.at("roof").get<double>() * 0.006);  // the ridge's and hips' mitres
  // The boards without 根太 reach the grid lines: the whole floor (the first storey of Q); on 根太 they stop at the 土台.
  const double first = areaOf(h.at("floor")[0] == "joist" ? "床下地合板 厚 12" : "床下地合板 厚 28"), plan = hand.at("area1");
  if (h.at("floor")[0] == "joist") EXPECT_TRUE(first > plan * 0.9 && first < plan) << first << " of " << plan;
  else EXPECT_NEAR(first, plan, 0.01);
  // A floor on 根太 upstairs: the frame has no boards on it, and the table says so.
  EXPECT_EQ(says(table.notes, "2 階の根太の上の床下地の板は、架構に入っていません"), h.at("floor")[1] == "joist");
  EXPECT_FALSE(says(table.notes, "1 階の根太の上の床下地の板"));
}

INSTANTIATE_TEST_SUITE_P(Houses, HandCheck3, testing::Values("P", "Q", "R"), [](const auto& i) { return std::string(i.param); });
}  // namespace
