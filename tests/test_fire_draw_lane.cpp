// docs/lanes/firedraw.md (A8-6・A8-7): the chosen fire construction in the 構造詳細図's table, the outer walls' layers
// against it (要確認), and the 延焼のおそれのある部分 drawn as a range on the elevations (1階 3 m・2階以上 5 m from the
// registered fire lines; the angle of 告示197号 not used).
#include <algorithm>
#include <map>
#include <gtest/gtest.h>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct FireDrawLane : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  static sbr::doc::PermitCheck row(const std::vector<sbr::doc::PermitCheck>& rows, const std::string& item) {
    for (const auto& r : rows)
      if (r.item == item) return r;
    return {};
  }
  // A site whose south side is a road 4 m wide (its centre 2 m further south, y = -2500) and whose north side
  // (y = 12000) is the neighbour's: both registered as the fire lines.
  std::string site;
  void siteWithFireLines() {
    site = ok("create_polygon", {{"points", {{-3000, -500, 0}, {11000, -500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
    ok("set_site_road", {{"start", {-3000, -500, 0}}, {"end", {11000, -500, 0}}, {"source", "道路台帳"}, {"width_m", 4}});
    const auto geometry = modeler.document().siteBoundaryGeometry(site);
    ASSERT_TRUE(geometry);
    std::size_t north = 0;
    for (std::size_t i = 0; i < geometry->vertices.size(); ++i)
      if (geometry->vertices[i].Y() == 12000 && geometry->vertices[(i + 1) % geometry->vertices.size()].Y() == 12000) north = i;
    ASSERT_TRUE(modeler.setFireSpreadConditions({{north}, true, "調査票"}));
  }
};

constexpr const char* kLayers = "外壁の層と防火の仕様";
}  // namespace

// A8-7: the range on the elevations: per wall facing the viewer, per storey's band of heights, the stretch of its outer
// face within 3 m / 5 m of a fire line.
TEST_F(FireDrawLane, ElevationsShowTheRangeFromTheFireLines) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  // An east wall running north from the road side: its outside to the east (+X, on the right going +Y).
  const auto eastWall = [&](double base, double height) {
    return ok("create_wall", {{"points", {{6000, 0}, {6000, 6000}}}, {"base", base}, {"height", height},
                              {"type", "exterior_siding"}, {"outside", "right"}})["ids"][0].get<std::string>();
  };
  const std::string lower = eastWall(0, 2800), upper = eastWall(3000, 2800);
  // Not registered: nothing.
  EXPECT_TRUE(sbr::doc::fireSpreadAreas(modeler.document(), gp_Dir(1, 0, 0)).empty());
  siteWithFireLines();
  auto areas = sbr::doc::fireSpreadAreas(modeler.document(), gp_Dir(1, 0, 0));
  ASSERT_EQ(areas.size(), 2u);
  std::sort(areas.begin(), areas.end(), [](const auto& a, const auto& b) { return a.corners[0].Z() < b.corners[0].Z(); });
  // The lower wall: within 3 m of the road's centre (y = -2500) up to y = 500; the upper one: 5 m, up to y = 2500.
  EXPECT_EQ(areas[0].wall, lower);
  EXPECT_EQ(areas[0].metres, 3);
  const auto span = [](const sbr::doc::FireSpreadArea& a) {
    double lo = 1e300, hi = -1e300;
    for (const auto& p : a.corners) lo = std::min(lo, p.Y()), hi = std::max(hi, p.Y());
    return std::pair{lo, hi};
  };
  EXPECT_NEAR(span(areas[0]).first, 0, 1.0);
  EXPECT_NEAR(span(areas[0]).second, 500, 1.0);
  EXPECT_NEAR(areas[0].corners[0].Z(), 0, 1.0);
  EXPECT_NEAR(areas[0].corners[2].Z(), 2800, 1.0);
  EXPECT_EQ(areas[1].wall, upper);
  EXPECT_EQ(areas[1].metres, 5);
  EXPECT_NEAR(span(areas[1]).second, 2500, 1.0);
  EXPECT_NEAR(areas[1].corners[0].Z(), 3000, 1.0);
  // On the outer face (x = 6000 + the layers outside the line).
  EXPECT_GT(areas[0].corners[0].X(), 6000);
  // Not on the elevation from the west (the walls face east).
  EXPECT_TRUE(sbr::doc::fireSpreadAreas(modeler.document(), gp_Dir(-1, 0, 0)).empty());

  // A wall standing through both storeys: two bands, 3 m below the 2nd floor and 5 m above it.
  ok("delete", {{"ids", {lower, upper}}});
  const std::string tall = eastWall(0, 5800);
  areas = sbr::doc::fireSpreadAreas(modeler.document(), gp_Dir(1, 0, 0));
  ASSERT_EQ(areas.size(), 2u);
  std::sort(areas.begin(), areas.end(), [](const auto& a, const auto& b) { return a.corners[0].Z() < b.corners[0].Z(); });
  EXPECT_EQ(areas[0].metres, 3);
  EXPECT_NEAR(areas[0].corners[2].Z(), 3000, 1.0);
  EXPECT_NEAR(span(areas[0]).second, 500, 1.0);
  EXPECT_EQ(areas[1].metres, 5);
  EXPECT_NEAR(areas[1].corners[0].Z(), 3000, 1.0);
  EXPECT_NEAR(areas[1].corners[2].Z(), 5800, 1.0);
  EXPECT_NEAR(span(areas[1]).second, 2500, 1.0);

  // The east elevation: the outlines in the fire-limit pens (4 lines each) and the words saying where they come from.
  const auto view = sbr::draw::makeView(modeler.document(), sbr::draw::elevationView(modeler.document(), 1));
  ASSERT_TRUE(view);
  int three = 0, five = 0;
  for (const auto& i : view->items) {
    three += i.pen == sbr::draw::Pen::FireLimit3 ? 1 : 0;
    five += i.pen == sbr::draw::Pen::FireLimit5 ? 1 : 0;
  }
  EXPECT_EQ(three, 4);
  EXPECT_EQ(five, 4);
  int words = 0;
  for (const auto& m : view->bracingMarks)
    if (m.text == "延焼のおそれ（1階 3 m）" || m.text == "延焼のおそれ（2階以上 5 m）")
      ++words;
  EXPECT_EQ(words, 2);
  // Nothing on the west elevation.
  const auto west = sbr::draw::makeView(modeler.document(), sbr::draw::elevationView(modeler.document(), 3));
  ASSERT_TRUE(west);
  EXPECT_TRUE(std::none_of(west->items.begin(), west->items.end(), [](const auto& i) {
    return i.pen == sbr::draw::Pen::FireLimit3 || i.pen == sbr::draw::Pen::FireLimit5;
  }));
  (void)tall;
}

// A8-6: the outer walls' layers against the chosen construction (要確認, with the walls to select), and the choice written
// in the 構造詳細図's table.
TEST_F(FireDrawLane, LayersAgainstTheChosenConstructionAndTheDetailTable) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "quasi_fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  const json walls = ok("create_wall", {{"points", {{0, 1000}, {6000, 1000}, {6000, 5000}, {0, 5000}, {0, 1000}}},
                                        {"type", "exterior_siding"}, {"height", 2700}})["ids"];
  ok("create_roof", {{"outline", {{-450, 550}, {6450, 550}, {6450, 5450}, {-450, 5450}}}, {"kind", "gable"}, {"height", 2700}});
  const auto rows = [&] { return sbr::doc::fireEnvelopeChecks(modeler.document()); };
  const auto table = [&] {
    const auto detail = sbr::doc::eaveDetail(modeler.document());
    EXPECT_TRUE(detail);
    std::map<std::string, std::string> out;
    if (detail)
      for (const auto& r : detail->table.rows) out[r[0]] = r[1];
    return out;
  };
  // Nothing chosen: the row is 対象外 and the table says 未入力 with where to give it.
  EXPECT_EQ(row(rows(), kLayers).state, "対象外");
  EXPECT_NE(table()["外壁の防火の仕様"].find("未入力（構造・材料の入力 › 防火の仕様）"), std::string::npos);
  EXPECT_EQ(table().count("外壁の層と仕様"), 0u);

  // 窯業系サイディング 15 以上 over a 16 mm siding and a 12.5 mm board: 参考値内 (no fire lines: every outer wall).
  ok("set_fire_envelope", {{"wall", "w_ho_siding"}, {"eave", "e_gb_metal"}, {"roof", "r_noncomb"}, {"source", "仕様書"}});
  auto r = row(rows(), kLayers);
  EXPECT_EQ(r.state, "参考値内") << r.details;
  EXPECT_NE(r.details.find("照らした外壁 4 枚"), std::string::npos) << r.details;
  auto t = table();
  EXPECT_NE(t["外壁の防火の仕様"].find("告示1359号 第1第1号ホ(3)(i)(ロ)・(ii)(ト)"), std::string::npos) << t["外壁の防火の仕様"];
  EXPECT_NE(t["軒裏の防火の仕様"].find("せっこうボード12以上＋金属板"), std::string::npos);
  EXPECT_NE(t["屋根の防火の仕様"].find("告示1365号 第1第1号"), std::string::npos);
  EXPECT_EQ(t["外壁の層と仕様"].rfind("参考値内", 0), 0u) << t["外壁の層と仕様"];

  // One wall's siding made 14 mm (the batten 20, the sum kept): 要確認 for that wall, named, to select.
  {
    const sbr::doc::Object* o = modeler.document().find(walls[0].get<std::string>());
    ASSERT_TRUE(o);
    json layers = json::parse(o->attributes.at("wall_layers"));
    ASSERT_EQ(layers[0]["name"], "窯業系サイディング");
    layers[0]["thickness"] = 14.0;
    layers[1]["thickness"] = layers[1]["thickness"].get<double>() + 2.0;
    ASSERT_TRUE(modeler.setAttribute({walls[0].get<std::string>()}, "wall_layers", layers.dump()));
  }
  r = row(rows(), kLayers);
  EXPECT_EQ(r.state, "要確認");
  EXPECT_TRUE(r.attention);
  ASSERT_EQ(r.targets.size(), 1u);
  EXPECT_EQ(r.targets[0], walls[0].get<std::string>());
  EXPECT_NE(r.details.find("屋外側 窯業系サイディング 14 mm（15 以上）"), std::string::npos) << r.details;
  // The table: its own words when the detail cuts that wall, else how many others differ and where to see them.
  t = table();
  const std::string own = t["外壁の層と仕様"];
  EXPECT_TRUE(own.rfind("要確認：屋外側 窯業系サイディング 14 mm", 0) == 0 ||
              own.find("ほかの外壁 1 枚が要確認（外壁の層と防火の仕様）") != std::string::npos)
      << json(own).dump(-1, ' ', true);
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(row(rows(), kLayers).state, "参考値内");

  // モルタル 20 asked of a siding wall: every wall 要確認 (no such layer outside).
  ok("set_fire_envelope", {{"wall", "w_ho_mortar"}, {"source", "仕様書"}});
  r = row(rows(), kLayers);
  EXPECT_EQ(r.state, "要確認");
  EXPECT_EQ(r.targets.size(), 4u);
  EXPECT_NE(r.details.find("屋外側に「鉄網モルタル・木ずりしっくい」の層が無い（今は 窯業系サイディング 16 mm）"), std::string::npos) << r.details;
  // Every wall differs: the detail's wall has its own words in the table.
  EXPECT_EQ(table()["外壁の層と仕様"].rfind("要確認：屋外側に「鉄網モルタル・木ずりしっくい」の層が無い", 0), 0u);

  // ロ(2): the fill insulation is asked for too: missing, then too thin, then enough.
  ok("set_fire_envelope", {{"wall", "w_ro2"}, {"source", "仕様書"}});
  r = row(rows(), kLayers);
  EXPECT_EQ(r.state, "要確認");
  EXPECT_NE(r.details.find("充填の断熱材の入力なし"), std::string::npos) << r.details;
  ok("set_insulation", {{"ids", walls}, {"material", "グラスウール 16K"}, {"thickness_mm", 45}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "仕様書"}});
  EXPECT_NE(row(rows(), kLayers).details.find("グラスウール 16K 45 mm（50 以上）"), std::string::npos);
  ok("set_insulation", {{"ids", walls}, {"material", "グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "仕様書"}});
  EXPECT_EQ(row(rows(), kLayers).state, "参考値内") << row(rows(), kLayers).details;

  // A 大臣認定 / 準防火構造: not told by the layers.
  ok("set_fire_envelope", {{"wall", "w_cert_fire"}, {"wall_cert", "PC030BE-0001"}, {"source", "認定書"}});
  r = row(rows(), kLayers);
  EXPECT_EQ(r.state, "対象外");
  EXPECT_NE(r.details.find("層の名前では照らしません"), std::string::npos);
  EXPECT_NE(table()["外壁の防火の仕様"].find("認定 PC030BE-0001"), std::string::npos);

  // With the fire lines: only the walls in the 延焼のおそれのある部分 are compared. The south wall's outer face stands
  // about 3.4 m from the road's centre (y = -2500), beyond 3 m; the north one 7 m from the neighbour: none.
  // Lane lawsafe1: the east and west sides are no fire line, and the walls there are not looked at: 要確認 (it was 対象外, as if there were none).
  ok("set_fire_envelope", {{"wall", "w_ho_mortar"}, {"source", "仕様書"}});
  siteWithFireLines();
  r = row(rows(), kLayers);
  EXPECT_EQ(sbr::doc::fireSpreadWalls(modeler.document()).walls.size(), 0u);
  EXPECT_EQ(r.state, "要確認") << r.details;
  EXPECT_NE(r.details.find("登録していない敷地の辺が 2 辺"), std::string::npos) << r.details;

  // In stage 10 of permit_checks.
  bool inStage10 = false;
  const json stage10 = ok("permit_checks", {{"stage", 10}});
  for (const auto& p : stage10["rows"]) inStage10 = inStage10 || p["item"] == kLayers;
  EXPECT_TRUE(inStage10) << stage10.dump();
}

// Lane drawreview5: the leaders of 「延焼のおそれのある部分の外壁／軒裏」 end in the range drawn (a wall of 6 m with 0.5 m of it in the
// range had them at its middle); the 軒裏 with no roof over the wall is a note with no leader.
TEST_F(FireDrawLane, LeadersEndInTheRange) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2800}});
  const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 2800},
                                              {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}})["id"];
  siteWithFireLines();
  const auto east = [&] { return sbr::draw::makeView(modeler.document(), sbr::draw::elevationView(modeler.document(), 1)); };
  auto view = east();
  ASSERT_TRUE(view);
  double u0 = 1e300, u1 = -1e300, v0 = 1e300, v1 = -1e300;
  for (const auto& i : view->items)
    if (i.pen == sbr::draw::Pen::FireLimit3)
      for (const auto& p : i.points) u0 = std::min(u0, p.X()), u1 = std::max(u1, p.X()), v0 = std::min(v0, p.Y()), v1 = std::max(v1, p.Y());
  ASSERT_LT(u0, u1);
  EXPECT_LT(u1 - u0, 1000) << "only the south end of the east wall";
  int walls = 0, eaves = 0;
  for (const auto& m : view->bracingMarks) {
    const bool wall = m.text.rfind("延焼のおそれのある部分の外壁", 0) == 0, eave = m.text.rfind("延焼のおそれのある部分の軒裏", 0) == 0;
    if (!wall && !eave) continue;
    (wall ? walls : eaves) += 1;
    std::vector<gp_Pnt2d> places = m.seenAt;
    places.push_back(m.at);
    for (const auto& p : places) {
      // (lane plainelev1: the range is drawn 0.6 mm on paper in from its own edge, off the building's outline)
      EXPECT_GE(p.X(), u0 - 65.0) << m.text;
      EXPECT_LE(p.X(), u1 + 65.0) << m.text;
      if (wall) EXPECT_TRUE(p.Y() > v0 && p.Y() < v1) << m.text << " " << p.Y();
    }
  }
  EXPECT_EQ(walls, 1);
  EXPECT_EQ(eaves, 1);
  ok("delete", {{"ids", {roof}}});
  view = east();
  ASSERT_TRUE(view);
  EXPECT_TRUE(std::none_of(view->bracingMarks.begin(), view->bracingMarks.end(),
                           [](const auto& m) { return m.text.find("軒裏") != std::string::npos; }));
  EXPECT_TRUE(std::any_of(view->calculationNotes.begin(), view->calculationNotes.end(), [](const auto& n) {
    return n.rfind("延焼のおそれのある部分の軒裏", 0) == 0 && n.find("引出線なし") != std::string::npos;
  }));
}
