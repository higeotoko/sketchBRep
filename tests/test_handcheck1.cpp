// Lane handcheck1 (docs/lanes/handcheck1.md): four fictitious houses, made with the commands, against a calculation written
// apart from the application (docs/lanes/handcheck1/hand.py, n.py: the law's text and the houses' dimensions only). The
// dimensions and the values by hand are in tests/data/handcheck1.json (make_data.py). Every load is 「架空」.
// A: an L with a lean-to. B: the upper storey stands out. C: a shed roof beside a gable. D: a sloping corner site.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SheetNotes.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "架空（handcheck1）";

const json& data() {
  static const json all = [] {
    std::ifstream in(std::string(SBR_TEST_DATA_DIR) + "/handcheck1.json", std::ios::binary);
    return json::parse(in);
  }();
  return all;
}

struct HandCheck1 : testing::TestWithParam<const char*> {
  Modeler m;
  api::CommandApi api{m};
  json h, hand;

  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static std::string floorName(int storey) { return std::to_string(storey) + "FL"; }
  static json scaled(const json& points) {
    json out = json::array();
    for (const auto& p : points) out.push_back({p.at(0).get<double>() * M, p.at(1).get<double>() * M});
    return out;
  }
  bool dwelling() const { return h.at("day") == "residential"; }

  // The site, the storeys, the roofs, the stair and the frame.
  void build(const std::string& key) {
    const json& one = data().at(key);
    h = one.at("spec"), hand = one.at("hand");
    const json& site = h.at("site");
    ok("set_site_boundary", {{"points", site}, {"source", kFake}});
    ok("set_site_north", {{"angle", h.at("north")}, {"source", kFake}, {"checked_on", "2026-12-31"}});
    bool first = true;
    for (const auto& r : h.at("roads")) {
      const std::size_t e = r.at("edge");
      const json a = site.at(e), b = site.at((e + 1) % site.size());
      json road = {{"start", a}, {"end", b}, {"kind", "法42条1項1号"}, {"width_m", r.at("w")}, {"surface_z", r.at("z")}, {"source", kFake},
                   {"frontage_m", std::hypot(a[0].get<double>() - b[0].get<double>(), a[1].get<double>() - b[1].get<double>()) / 1000}};
      if (!first) road["another"] = true;
      first = false;
      ok("set_site_road", road);
    }
    ok("set_site_zone", {{"zone", h.at("day")}, {"source", kFake}});
    int nx = 0, ny = 0;
    for (const auto& p : h.at("f1")) nx = std::max(nx, p[0].get<int>()), ny = std::max(ny, p[1].get<int>());
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", std::vector<double>(nx, M)}, {"y_spacings", std::vector<double>(ny, M)}});
    const json& l = h.at("lv");
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", l[0]}}, {{"name", "2FL"}, {"elevation", l[1]}}, {{"name", "軒高"}, {"elevation", l[2]}}}}});
    for (int storey = 1; storey <= 2; ++storey) {
      json rooms = json::array();
      for (const auto& r : h.at("rooms")) {
        if (r[0] != storey) continue;
        const std::string name = r[1];
        const bool living = r[3];
        json openings = json::array();
        for (const auto& o : h.at("op"))
          if (o.at("st") == storey && o.at("room") == name)
            openings.push_back({{"side", o.at("side")}, {"kind", o.at("kind")}, {"at", o.at("at")}, {"width", o.at("w")}, {"height", o.at("h")}, {"sill", o.at("sill")},
                                {"fitting", {{"type", o.at("kind") == "window" ? "sliding_double" : "swing_single"}}}});
        if (living)
          openings.push_back({{"to", key == "A" && name == "和室" ? "LDK" : storey == 1 ? "ホール" : "ホール2"}, {"kind", "door"}, {"width", 780}, {"height", 2000}, {"fitting", {{"type", "swing_single"}}}});
        json rect = json::array();
        for (const auto& v : r[2]) rect.push_back(v.get<double>() * M);
        json room = {{"name", name}, {"rect", rect}, {"use", name == "LDK" ? "居間" : living ? "寝室" : "玄関・廊下・階段"}, {"openings", openings},
                     {"finish", {{"ceiling_height", 2400}, {"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}}},
                     {"daylight", {{"kind", living ? "dwelling" : "none"}, {"ventilation", living ? "window" : ""}}}};
        if (living) room["ventilation"] = {{"fan_unit", std::to_string(storey) + "階"}, {"fan_m3h", storey == 1 ? 120 : 60}, {"method", "type3"}};
        rooms.push_back(room);
      }
      ok("layout_storey", {{"level", floorName(storey)}, {"height", l[storey].get<double>() - l[storey - 1].get<double>()}, {"exterior_type", "exterior_siding"}, {"interior_type", "interior_board"}, {"rooms", rooms}});
    }
    json roofs = json::array();
    for (const auto& r : h.at("roofs")) {
      const double x0 = r["r"][0].get<double>() * M, y0 = r["r"][1].get<double>() * M, x1 = r["r"][2].get<double>() * M, y1 = r["r"][3].get<double>() * M;
      json a = {{"outline", {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}}, {"kind", r["kind"]}, {"height", r["h"]}, {"pitch", r["p"]}, {"eave", r["e"]}, {"thickness", 100}};
      if (r["kind"] != "hip") a["gable_eave"] = r["v"];
      if (r["kind"] == "gable") a["gable_sides"] = r["axis"] == "y" ? json{0, 2} : json{1, 3};
      if (r["kind"] == "shed") a["fall"] = r["fall"];
      if (r.contains("wall")) a["wall_sides"] = {3};
      roofs.push_back(ok("create_roof", a).at("id"));
    }
    for (const auto& id : roofs) ok("fit_walls_to_roof", {{"roof", id}});
    ok("set_roof_type", {{"ids", roofs}, {"type", "slate"}});
    const json& s = h.at("stair");
    ok("create_stair", {{"path", s["path"]}, {"width", s["w"]}, {"base", l[0]}, {"rise", l[1].get<double>() - l[0].get<double>()}, {"risers", s["n"]}, {"turns", 3}, {"handrail", "left"}});
    const json preview = ok("generate_frame", {{"system", "timber"}, {"recipe", "post_beam_2storey"}, {"from_walls", true}});
    const json frame = ok("generate_frame", {{"system", "timber"}, {"recipe", "post_beam_2storey"}, {"from_walls", true}, {"preview", false}, {"expected_revision", preview.at("revision")}});

    ok("set_site_height_conditions", {{"zone", h.at("zone")}, {"district", "none"}, {"source", kFake}});
    ok("set_project_outline", {{"items", {{"designated_coverage", std::to_string(h.at("bcr").get<int>())}, {"designated_far", std::to_string(h.at("far").get<int>())}, {"fire_zone", "article22"}, {"main_use", "一戸建ての住宅"}, {"structure", "木造"}, {"source", kFake}}}});
    json samples = json::array();
    if (h.at("g").is_object())
      for (const auto& p : h.at("g").at("pts")) samples.push_back({p[0].get<double>() * M, p[1].get<double>() * M, p[2]});
    else
      for (const auto& p : h.at("f1")) samples.push_back({p[0].get<double>() * M, p[1].get<double>() * M, 0});
    ok("set_site_ground", {{"samples", samples}, {"datum", "敷地の基準点"}, {"datum_z", h.at("g").is_object() ? h.at("g").at("datum_z") : json(0)}, {"source", kFake}, {"building", frame.at("frame")}, {"confirm_building_placement", true}});
    ok("set_fire_spread_conditions", {{"boundaries", boundaries(false)}, {"parallel_road_confirmed", true}, {"source", kFake}});
    ok("make_ceilings");
    ok("create_slab", {{"outline", scaled(h.at("f1"))}, {"top", l[0]}, {"thickness", 40}});
    ok("create_slab", {{"outline", scaled(h.at("f2"))}, {"top", l[1]}, {"thickness", 40}});
  }

  // The sides of the site that are no road.
  json boundaries(bool pairs) const {
    std::set<std::size_t> roads;
    for (const auto& r : h.at("roads")) roads.insert(r.at("edge").get<std::size_t>());
    const json& site = h.at("site");
    json out = json::array();
    for (std::size_t i = 0; i < site.size(); ++i) {
      if (roads.count(i)) continue;
      const json &p = site[i], &q = site[(i + 1) % site.size()];
      const json a = {p[0], p[1], 0}, b = {q[0], q[1], 0};
      out.push_back(pairs ? json{a, b} : json{{"start", a}, {"end", b}});
    }
    return out;
  }

  void structure() {
    const auto own = [](double v) { return json{{"n_m2", v}, {"source", kFake}}; };
    ok("set_load_inputs", {{"parts", {{"roof:slate", own(340)}, {"wall_out:exterior_siding", own(150)}, {"wall_in:exterior_siding", own(100)}, {"wall_out:interior_board", own(100)},
                                      {"wall_in:interior_board", own(100)}, {"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}}, {"floor_upper", {{"row", "floor_board"}}}}}});
    ok("set_wall_calculation", {{"from_model", true}, {"inputs", {{"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake}, {"walls", json::array()},
                                                                      {"floors", {{{"id", "1F"}, {"name", "1F階"}, {"walls_complete", true}}, {{"id", "2F"}, {"name", "2F階"}, {"walls_complete", true}}}}}}});
    json walls = json::array();
    for (const auto& w : data().at(std::string(GetParam())).at("walls")) {
      const bool x = w[1] == "X";
      const auto at = [&](int t) {
        const int c = w[2].get<int>() + 1;
        return x ? "X" + std::to_string(t + 1) + "/Y" + std::to_string(c) : "X" + std::to_string(c) + "/Y" + std::to_string(t + 1);
      };
      walls.push_back({{"storey", w[0]}, {"from", at(w[3])}, {"to", at(w[4])}, {"kind", h.at("rate").at(0)}, {"verified", true}});
    }
    const json preview = ok("add_bearing_walls", {{"walls", walls}});
    ok("add_bearing_walls", {{"walls", walls}, {"preview", false}, {"expected_revision", preview.at("revision")}});
  }

  void envelope() {
    ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", kFake}});
    const json parts = ok("envelope_inputs").at("parts");
    const double second = h.at("lv")[1];
    json items = json::array();
    std::map<std::string, std::set<std::string>> ids;
    std::set<std::string> over, hosts;
    for (const auto& p : parts) {
      const std::string part = p.at("part"), name = p.at("name");
      if (part == "window" || part == "door") hosts.insert(p.at("id").get<std::string>());
      else if (part == "floor" && name.find("外気") != std::string::npos) over.insert(p.at("id").get<std::string>());
      else ids[part].insert(p.at("id").get<std::string>());
    }
    for (const std::string& id : over) ids["floor"].erase(id);
    const auto insulate = [&](const std::set<std::string>& which, const char* material, double t, double lambda, const char* exposure) {
      if (which.empty()) return;
      json a = {{"ids", which}, {"material", material}, {"thickness_mm", t}, {"conductivity", lambda}, {"placement", "fill"}, {"source", kFake}};
      if (*exposure) a["exposure"] = exposure;
      ok("set_insulation", a);
    };
    insulate(ids["wall"], "高性能グラスウール 16K", 105, 0.038, "");
    insulate(ids["floor"], "押出法ポリスチレンフォーム 3種", 65, 0.028, "other");
    insulate(over, "押出法ポリスチレンフォーム 3種", 65, 0.028, "outside_air");
    for (const auto& id : ids["wall"]) items.push_back({{"id", id}, {"adjacent", "outside"}, {"method", "pillar"}});
    for (const auto& id : ids["floor"]) items.push_back({{"id", id}, {"adjacent", "close"}, {"method", "sleeper_between"}});
    for (const auto& id : over) items.push_back({{"id", id}, {"adjacent", "outside"}, {"method", "rigid"}});  // (said of the part over the outside)
    std::set<std::string> ceilings;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "ceiling") {
        const Bnd_Box b = m.document().worldBounds(o);
        if (b.CornerMin().Z() > second || b.CornerMin().X() > 6 * M) ceilings.insert(o.id);
      }
    if (std::string(GetParam()) == "B") {
      insulate(ids["roof"], "高性能グラスウール 16K", 185, 0.038, "");
      for (const auto& id : ids["roof"]) items.push_back({{"id", id}, {"adjacent", "outside"}, {"method", "rafter"}});
    } else {
      insulate(ceilings, "高性能グラスウール 16K", 155, 0.038, "");
      for (const auto& id : ceilings) items.push_back({{"id", id}, {"adjacent", "open"}, {"method", "beam"}});
    }
    for (const auto& r : m.rooms())
      if (r.name.rfind("ホール", 0) == 0) items.push_back({{"id", r.id}, {"earth_floor", "no"}});
    ok("set_envelope_inputs", {{"items", items}});
    for (const auto& id : hosts) ok("set_opening_performance", {{"host", id}, {"u_value", 2.33}, {"solar_gain", 0.46}, {"source", kFake}});
  }
};

TEST_P(HandCheck1, TheSiteTheRoomsAndTheHeights) {
  build(GetParam());
  if (HasFatalFailure()) return;
  const double ground = hand.at("地盤面Z");
  {
    const json t = ok("area_table");
    EXPECT_NEAR(ok("site_info").at("boundary").at("area_m2").get<double>(), hand.at("敷地面積").get<double>(), 0.001);
    EXPECT_NEAR(t.at("building_area").get<double>(), hand.at("建築面積").get<double>(), 0.001);
    EXPECT_NEAR(t.at("total_legal_floor").get<double>(), hand.at("延べ").get<double>(), 0.001);
    EXPECT_NEAR(t.at("ground").get<double>(), ground, 0.5);
  }
  // openings: daylight (令20条) and 延焼 (法2条6号), each by its storey, size and where it stands
  const json factors = ok("daylight_factor_estimates").at("openings");
  ok("apply_daylight_factors", {{"ventilation", true}});
  const json rooms = ok("room_opening_inputs").at("rooms");
  int seen = 0;
  for (const auto& q : rooms) {
    const std::string key = (q.at("level") == "1FL" ? "1-" : "2-") + q.at("name").get<std::string>();
    if (!hand.at("居室").contains(key)) continue;
    const json& r = hand.at("居室").at(key);
    ++seen;
    const std::string day = q.at("daylight_comparison").at("text"), air = q.at("ventilation_comparison").at("text");
    const auto figure = [](double v, double unit) {
      char s[32];
      std::snprintf(s, sizeof s, "%.2f", v * unit);
      return std::string(s);
    };
    EXPECT_NE(day.find("採光に有効な面積 " + figure(r.at("採光有効"), 1)), std::string::npos) << key << day;
    EXPECT_NE(day.find("1/7 = " + figure(r.at("採光必要"), 1)), std::string::npos) << key << day;
    EXPECT_NE(air.find("1/20 = " + figure(r.at("換気必要"), 1)), std::string::npos) << key << air;
  }
  EXPECT_EQ(seen, static_cast<int>(hand.at("居室").size()));
  std::vector<std::pair<double, bool>> byHand, byApp;
  for (const auto& o : h.at("op")) byHand.emplace_back(o.at("factor"), o.at("within"));
  std::map<std::string, bool> within;
  const json spread = ok("fire_spread_review").at("openings");
  for (const auto& f : spread) within[f.at("opening_id")] = f.at("status") == "延焼範囲内";
  for (const auto& d : factors)
    if (d.contains("factor") && d.at("factor").is_number()) byApp.emplace_back(d.at("factor"), within[d.at("opening")]);
  std::sort(byHand.begin(), byHand.end()), std::sort(byApp.begin(), byApp.end());
  ASSERT_EQ(byHand.size(), byApp.size());
  for (std::size_t i = 0; i < byHand.size(); ++i) {
    EXPECT_NEAR(byHand[i].first, byApp[i].first, 0.002) << i;
    EXPECT_EQ(byHand[i].second, byApp[i].second) << i;
  }
  // 斜線 (法56条1項): what is left under each plane
  json roofs = json::array();
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "roof") roofs.push_back(o.id);
  const json& road = h.at("roads").at(0);
  const double slope = dwelling() ? 1.25 : 1.5;
  const json datum = ok("road_height_datum", {{"road_center_z_mm", road.at("z")}, {"road_width_mm", road.at("w").get<double>() * 1000}, {"site_ground_z_mm", ground}, {"slope", slope}});
  EXPECT_NEAR(datum.at("adopted_road_z_mm").get<double>(), hand.at("道路1 路面の採用Z").get<double>(), 0.5);
  const json back = ok("measure_road_building_setback", {{"ids", roofs}});
  EXPECT_NEAR(back.at("distance_mm").get<double>(), hand.at("道路1 後退").get<double>(), 0.5);
  const auto least = [](const json& rows, const char* key) {
    double worst = -1e18;
    for (const auto& r : rows) worst = std::max(worst, r.at(key).get<double>());
    return -worst;
  };
  EXPECT_NEAR(least(ok("compare_road_height_plane", {{"ids", roofs}, {"edge_height_mm", datum.at("edge_height_mm")}, {"slope", slope}, {"road_width_mm", road.at("w").get<double>() * 1000},
                                                     {"application_distance_mm", 20000}, {"building_setback_mm", back.at("distance_mm")}}).at("rows"), "excess_mm"),
              hand.at("道路1 斜線の余裕").get<double>(), 1.0);
  EXPECT_NEAR(least(ok("compare_neighbor_height", {{"ids", roofs}, {"base_height_mm", dwelling() ? 20000 : 31000}, {"slope", dwelling() ? 1.25 : 2.5}, {"ground_z_mm", ground}, {"boundaries", boundaries(false)}}).at("rows"), "upper_excess_mm"),
              hand.at("隣地斜線の余裕").get<double>(), 1.0);
  if (hand.contains("北側斜線の余裕")) {
    EXPECT_NEAR(least(ok("compare_north_height", {{"ids", roofs}, {"base_height_mm", h.at("zone") == "low_1" ? 5000 : 10000}, {"ground_z_mm", ground}, {"boundaries", boundaries(false)}}).at("rows"), "excess_mm"),
                hand.at("北側斜線の余裕").get<double>(), 1.0);
  }
}

TEST_P(HandCheck1, TheWallsTheColumnsAndTheEnvelope) {
  build(GetParam());
  structure();
  envelope();
  if (HasFatalFailure()) return;
  const json check = ok("check_wall_quantity");
  // h for T and Ai: never under the building's height
  EXPECT_GE(check.at("inputs").at("height_m").get<double>() * 1000, hand.at("最高の高さ").get<double>() - 1.0);
  EXPECT_LT(check.at("inputs").at("height_m").get<double>() * 1000, hand.at("最高の高さ").get<double>() + 11.0);
  ASSERT_EQ(check.at("rows").size(), 4u);
  for (const auto& r : check.at("rows")) {
    const std::string key = r.at("floor").get<std::string>() + " " + r.at("direction").get<std::string>();
    const double have = hand.at("存在壁量").at(key).get<double>() / 100, wind = hand.at("見付").at(key).get<double>() * 0.5;
    EXPECT_NEAR(r.at("existing_m").get<double>(), have, 1e-6) << key;
    // the 見付面積 takes the space under the eaves with it (the safe side): never under the exact projection, and a fifth over at most
    EXPECT_GE(r.at("wind_m").get<double>(), wind - 0.01) << key;
    EXPECT_LE(r.at("wind_m").get<double>(), wind * 1.2 + 0.01) << key;
    EXPECT_NEAR(r.at("required_m").get<double>(), std::max(r.at("earthquake_m").get<double>(), r.at("wind_m").get<double>()), 1e-9) << key;
    EXPECT_EQ(r.at("status").get<std::string>(), have + 1e-9 >= r.at("required_m").get<double>() ? "pass" : "fail") << key;
  }
  for (const auto& q : check.at("quarter_balance")) {
    const std::string key = q.at("floor").get<std::string>() + " " + q.at("direction").get<std::string>();
    const json& sides = hand.at("四分割").at(key);
    std::vector<double> full;
    for (std::size_t i = 0; i < 2; ++i) {
      const json& s = q.at("strips").at(i);
      EXPECT_NEAR(s.at("area_m2").get<double>(), sides[i][0].get<double>(), 0.002) << key << i;
      EXPECT_NEAR(s.at("existing_m").get<double>(), sides[i][1].get<double>() / 100, 1e-6) << key << i;
      full.push_back(sides[i][1].get<double>() / (sides[i][0].get<double>() * s.at("lw_cm_m2").get<double>()));
      EXPECT_NEAR(s.at("ratio").get<double>(), full.back(), 0.002) << key << i;
    }
    const double ratio = std::min(full[0], full[1]) / std::max(full[0], full[1]);
    EXPECT_EQ(q.at("status").get<std::string>(), ratio >= 0.5 - 1e-9 || std::min(full[0], full[1]) > 1 ? "pass" : "fail") << key;
  }
  // N値 (平12建告1460号 ただし書き): every end of a bearing wall
  std::map<std::tuple<int, int, int>, double> n;
  const json columns = ok("column_n_values").at("columns");
  for (const auto& c : columns)
  {
    double most = -1e300;  // (at the tip of an overhang and at its root the column is 未評価, lane within1: each direction's N is there all the same)
    for (const auto& [dir, one] : c.at("directions").items())
      if (one.contains("N")) most = std::max(most, one.at("N").get<double>());
    if (c.contains("N")) EXPECT_DOUBLE_EQ(c.at("N").get<double>(), most);
    else EXPECT_NE(c.at("reasons").dump().find("跳ね出しの先"), std::string::npos) << c.dump();
    n[{c.at("storey").get<int>(), static_cast<int>(std::lround(c.at("at")[0].get<double>() / M)), static_cast<int>(std::lround(c.at("at")[1].get<double>() / M))}] = most;
  }
  for (const auto& p : data().at(std::string(GetParam())).at("n")) {
    const std::tuple<int, int, int> at{p[0], p[1], p[2]};
    ASSERT_TRUE(n.count(at)) << p.dump();
    EXPECT_GE(n[at], p[3].get<double>() - 0.011) << p.dump();
    EXPECT_LE(n[at], p[3].get<double>() + 0.61) << p.dump();  // (an 出隅 of the lower storey only: L 1.0, the safe side)
  }

  // 外皮 (建研 第三章第二節 付録A・C): the walls by direction, the whole, UA, ηAC, ηAH
  const json e = ok("envelope_performance");
  std::map<std::pair<std::string, std::string>, double> hands, apps;
  for (const auto& f : hand.at("外皮の面")) hands[{f[0], floorName(f[1])}] += f[2].get<double>();
  const json parts = ok("envelope_inputs").at("parts");
  for (const auto& p : parts)
    if (p.at("part") == "wall" || p.at("part") == "window" || p.at("part") == "door") apps[{p.at("direction"), p.at("level")}] += p.at("area_m2").get<double>();
  EXPECT_EQ(hands.size(), apps.size());
  for (const auto& [key, area] : hands) EXPECT_NEAR(apps[key], area, 0.04) << key.first << " " << key.second;
  EXPECT_NEAR(e.at("a_env_m2").get<double>(), hand.at("外皮面積").get<double>(), 0.03);
  EXPECT_NEAR(e.at("ua").at("raw").get<double>(), hand.at("UA")[0].get<double>(), 0.0001);
  EXPECT_NEAR(e.at("eta_ac").at("raw").get<double>(), hand.at("ηAC")[0].get<double>(), 0.001);
  EXPECT_NEAR(e.at("eta_ah").at("raw").get<double>(), hand.at("ηAH")[0].get<double>(), 0.001);
  EXPECT_NEAR(e.at("ua").at("value").get<double>(), std::ceil(e.at("ua").at("raw").get<double>() * 100 - 1e-9) / 100, 1e-9);
  EXPECT_NEAR(e.at("eta_ac").at("value").get<double>(), std::ceil(e.at("eta_ac").at("raw").get<double>() * 10 - 1e-9) / 10, 1e-9);
  EXPECT_NEAR(e.at("eta_ah").at("value").get<double>(), std::floor(e.at("eta_ah").at("raw").get<double>() * 10 + 1e-9) / 10, 1e-9);
}

// A window in the upper storey's wall over a lean-to's gable (the lean-to's roof and walls stand on both sides of the wall's
// foot) lights its room: it was said to be 「内壁の開口」, and the wall had no direction (ηAC, ηAH not given).
using HandCheck1Window = HandCheck1;
TEST_P(HandCheck1Window, AWindowOverTheLeanToFacesOutside) {
  build(GetParam());
  ok("place_openings", {{"at", {6 * M, 2 * M, h.at("lv").at(1).get<double>() + 1500}}, {"width", 1690}, {"height", 900}, {"sill", 1400}, {"fitting", {{"type", "sliding_double"}}}});
  if (HasFailure()) return;
  const json openings = ok("daylight_factor_estimates").at("openings");
  int lit = 0;
  for (const auto& o : openings) lit += o.contains("factor") && o.at("factor").is_number();
  EXPECT_EQ(lit, static_cast<int>(h.at("op").size()) + 1) << openings.dump(1);
  const json parts = ok("envelope_inputs").at("parts");
  for (const auto& p : parts)
    if (p.at("part") == "wall") EXPECT_NE(p.at("direction"), "") << p.dump();
}
INSTANTIATE_TEST_SUITE_P(LeanTos, HandCheck1Window, testing::Values("A", "C"), [](const auto& info) { return std::string(info.param); });

// Lane handcheck2: the main house's wall over a 下屋's insulated ceiling faces the 下屋's 小屋裏 (外気に通じる空間): a row of its
// own, once; none where the 下屋's roof is insulated, nor where the partition under it has a row of its whole height.
using HandCheck2LeanTo = HandCheck1;
TEST_P(HandCheck2LeanTo, TheWallOverTheLeanToCeiling) {
  build(GetParam());
  envelope();
  if (HasFatalFailure()) return;
  const auto rows = [&](const json& parts) {
    json found = json::array();
    for (const auto& p : parts)
      if (p.at("name").get<std::string>().find("下屋の小屋裏側") != std::string::npos) found.push_back(p);
    return found;
  };
  const json before = ok("envelope_inputs").at("parts");
  const json over = rows(before);
  ASSERT_EQ(over.size(), 1u) << over.dump(1);
  const json& row = over[0];
  EXPECT_NEAR(row.at("area_m2").get<double>(), hand.at("主屋の壁（下屋の天井より上）").get<double>(), 0.0051);
  EXPECT_EQ(row.at("adjacent"), "open");
  EXPECT_EQ(row.at("level"), "1FL");
  EXPECT_TRUE(row.at("missing").empty()) << row.dump();
  double q = 0.0;
  const json worked = ok("envelope_performance").at("rows");
  for (const auto& r : worked)
    if (r.at("name").get<std::string>().find("下屋の小屋裏側") != std::string::npos) {
      EXPECT_DOUBLE_EQ(r.at("h").get<double>(), 1.0) << r.dump();
      EXPECT_DOUBLE_EQ(r.at("nu_c").get<double>(), 0.0);
      EXPECT_DOUBLE_EQ(r.at("nu_h").get<double>(), 0.0);
      q = r.at("q_w_per_k").get<double>();
    }
  EXPECT_GT(q, 0.9);
  // The partition under it given by the person (外気に通じる空間, its whole height): that row, and not this one beside it.
  std::string partition;
  for (const auto& o : m.document().objects()) {
    const auto k = o.attributes.find("kind"), t = o.attributes.find("wall_type");
    if (k == o.attributes.end() || k->second != "wall" || t == o.attributes.end() || t->second != "interior_board") continue;
    const Bnd_Box b = m.document().worldBounds(o);
    if (b.CornerMin().Z() < 1000 && std::abs((b.CornerMin().X() + b.CornerMax().X()) / 2 - 6 * M) < 100 && b.CornerMax().X() - b.CornerMin().X() < 300) partition = o.id;
  }
  ASSERT_FALSE(partition.empty());
  ok("set_envelope_inputs", {{"items", {{{"id", partition}, {"adjacent", "open"}}}}});
  EXPECT_TRUE(rows(ok("envelope_inputs").at("parts")).empty());
  ok("set_envelope_inputs", {{"items", {{{"id", partition}, {"adjacent", ""}}}}});
  EXPECT_EQ(rows(ok("envelope_inputs").at("parts")).size(), 1u);
  // 屋根断熱 (the ceilings without insulation): the 小屋裏 is inside, no such wall
  json ceilings = json::array();
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "ceiling" && o.attributes.count("insulation")) ceilings.push_back(o.id);
  ok("set_insulation", {{"ids", ceilings}, {"material", ""}});
  EXPECT_TRUE(rows(ok("envelope_inputs").at("parts")).empty());
}
INSTANTIATE_TEST_SUITE_P(LeanTos, HandCheck2LeanTo, testing::Values("A", "C"), [](const auto& info) { return std::string(info.param); });

// The 見付面積 read from the shape: rounded up to the 0.01 m², never under the 見付面積算定図's parts.
TEST_P(HandCheck2LeanTo, TheWindAreaIsRoundedUp) {
  build(GetParam());
  structure();
  if (HasFatalFailure()) return;
  const auto drawn = windAreaDrawings(m.document(), 100.0);
  ASSERT_EQ(drawn.size(), 2u);
  for (const auto& d : drawn)
    for (const auto& s : d.storeys) {
      ASSERT_TRUE(s.usedM2) << s.name;
      EXPECT_GE(*s.usedM2, s.partsM2 - 1e-6) << s.name;
      EXPECT_LT(*s.usedM2, s.partsM2 + 0.01) << s.name;
    }
}

INSTANTIATE_TEST_SUITE_P(Houses, HandCheck1, testing::Values("A", "B", "C", "D"), [](const auto& info) { return std::string(info.param); });
}  // namespace
