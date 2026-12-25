// docs/lanes/fire.md (A7-1・A8-7): the interior materials' fire class and the room with fire (令128条の4第4項・
// 第128条の5第6項・告示225号), the outer walls', eaves' and roof's fire construction by the fire zone (法22条・23条・61条/
// 令136条の2・62条) and its words on the elevations.
#include <algorithm>
#include <gtest/gtest.h>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct FireLane : testing::Test {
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
};

constexpr const char* kInterior = "内装制限（火を使用する室）";
constexpr const char* kWall = "外壁の防火（延焼のおそれのある部分）";
constexpr const char* kEave = "軒裏の防火（延焼のおそれのある部分）";
constexpr const char* kRoof = "屋根の構造（法22条・法62条）";
}  // namespace

TEST_F(FireLane, RoomWithFireIsComparedByTheMaterialsFireClassOrNotice225) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
  const std::string kitchen = ok("create_room", {{"at", {3000, 2500}}, {"name", "台所"}})["id"];
  sbr::doc::RoomFinish finish;
  finish.wall = "せっこうボード 12.5 クロス";
  finish.ceiling = "杉板 t12";
  ASSERT_TRUE(modeler.setRoomFinish(kitchen, finish));
  ASSERT_TRUE(modeler.placeDevice("cooking_appliance", gp_Pnt(3000, 2500, 850), std::nullopt, "ガスこんろ 3口"));
  const auto check = [&] { return sbr::doc::interiorFireCheck(modeler.document()); };
  // No fire class: asked for, named.
  auto c = check();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("防火の性能 未入力"), std::string::npos) << c.details;
  ASSERT_EQ(c.targets.size(), 1u);
  EXPECT_EQ(c.targets[0], kitchen);
  // 準不燃 wall, a wooden ceiling that is not 難燃: not within the rule (令128条の5第6項).
  ok("set_interior_materials", {{"items", {{{"name", "せっこうボード 12.5 クロス"}, {"fire", "quasi_noncombustible"}},
                                           {{"name", "杉板 t12"}, {"class", "exempt"}, {"fire", "none"}}}}});
  c = check();
  EXPECT_EQ(c.state, "規定外") << c.details;
  EXPECT_NE(c.details.find("準不燃材料"), std::string::npos);
  // The 使用建築材料表 still asks for the formaldehyde class of a material given only its fire class.
  const auto table = sbr::doc::interiorMaterialTable(modeler.document());
  bool asked = false;
  for (const auto& r : table.rows) asked = asked || (r[3] == "せっこうボード 12.5 クロス" && r[4] == "未入力");
  EXPECT_TRUE(asked);
  // A 不燃 ceiling: within.
  ok("set_interior_materials", {{"items", {{{"name", "せっこうボード 12.5 クロス"}, {"fire", "quasi_noncombustible"}},
                                           {{"name", "杉板 t12"}, {"class", "exempt"}, {"fire", "none"}},
                                           {{"name", "けい酸カルシウム板"}, {"fire", "noncombustible"}},
                                           {{"name", "難燃合板"}, {"fire", "fire_retardant"}}}}});
  finish.ceiling = "けい酸カルシウム板";
  ASSERT_TRUE(modeler.setRoomFinish(kitchen, finish));
  EXPECT_EQ(check().state, "参考値内") << check().details;
  // 告示225号: the rest may be 難燃材料; the こんろ zone 特定不燃材料.
  finish.wall = "難燃合板";
  ASSERT_TRUE(modeler.setRoomFinish(kitchen, finish));
  EXPECT_EQ(check().state, "規定外");
  const auto steps = modeler.history().undoCount();
  ok("set_fire_envelope", {{"kitchens", {{kitchen, {{"method", "notice225"}}}}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  c = check();
  EXPECT_EQ(c.state, "要確認") << c.details;  // the こんろ zone not given
  EXPECT_NE(c.details.find("こんろまわり 未入力"), std::string::npos);
  EXPECT_NE(c.details.find("4.2 kW"), std::string::npos);
  ok("set_fire_envelope", {{"kitchens", {{kitchen, {{"method", "notice225"}, {"stove_zone", "けい酸カルシウム板"}}}}}});
  EXPECT_EQ(check().state, "参考値内") << check().details;
  ok("set_fire_envelope", {{"kitchens", {{kitchen, {{"method", "notice225"}, {"stove_zone", "難燃合板"}}}}}});
  EXPECT_EQ(check().state, "規定外");
  ok("set_fire_envelope", {{"kitchens", {{kitchen, {{"method", "notice225"}, {"stove_zone", "けい酸カルシウム板"}}}}}});
  // Since 令和2年告示第1593号 not only a 一戸建ての住宅 (docs/research/notices_round2.md §2): a 長屋 as it, a 共同住宅
  // 要確認 (whether 令128条の5第1〜5項 makes the room 準不燃, which the model cannot tell).
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "長屋住宅"}}));
  EXPECT_EQ(check().state, "参考値内") << check().details;
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "共同住宅"}}));
  EXPECT_EQ(check().state, "要確認");
  EXPECT_NE(check().details.find("第1〜5項で準不燃が要る室でないか"), std::string::npos);
  EXPECT_NE(check().details.find("令和2年告示第1593号"), std::string::npos);
  EXPECT_EQ(check().details.find("一戸建ての住宅だけ"), std::string::npos);
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  EXPECT_EQ(check().state, "参考値内");
  // Refused, nothing changed.
  EXPECT_FALSE(call("set_fire_envelope", {{"kitchens", {{kitchen, {{"method", "x"}}}}}})["ok"]);
  EXPECT_FALSE(call("set_fire_envelope", {{"kitchens", {{"nothing", {{"method", "notice225"}}}}}})["ok"]);
  EXPECT_FALSE(call("set_fire_envelope", {{"kitchens", {{kitchen, {{"stove_zone", "けい酸カルシウム板"}}}}}})["ok"]);
  EXPECT_FALSE(call("set_interior_materials", {{"items", {{{"name", "杉板 t12"}}}}})["ok"]);
  EXPECT_FALSE(call("set_interior_materials", {{"items", {{{"name", "杉板 t12"}, {"fire", "wood"}}}}})["ok"]);
  EXPECT_EQ(check().state, "参考値内");
  // The structural specifications given later keep the fire construction.
  sbr::doc::StructuralSpecs specs;
  specs.roofing = "ガルバリウム鋼板";
  specs.source = "仕様書";
  ASSERT_TRUE(modeler.setStructuralSpecs(specs));
  EXPECT_EQ(sbr::doc::fireEnvelopeOf(modeler.document()).kitchens.at(kitchen).method, "notice225");
  EXPECT_EQ(sbr::doc::structuralSpecsOf(modeler.document()).roofing, "ガルバリウム鋼板");
  // On the top floor: not concerned.
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
  EXPECT_EQ(check().state, "対象外");
}

TEST_F(FireLane, OuterWallsEavesAndRoofByTheFireZone) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  // Lane bugfix3 (review 27): the 号 is not chosen without the 延べ面積. The walls below are lines, so a closed room of 9 m² (far
  // from the road, out of the 延焼のおそれのある部分) gives the house its floor area.
  ok("create_wall", {{"points", {{6000, 5000}, {9000, 5000}, {9000, 8000}, {6000, 8000}, {6000, 5000}}}, {"thickness", 120}, {"height", 2800},
                     {"type", "exterior_siding"}});
  // Lane lawsafe1: and one on 2F (no outer wall's type: not measured), so that no storey has walls and no floor area.
  ok("create_wall", {{"points", {{6000, 5000}, {9000, 5000}, {9000, 8000}, {6000, 8000}, {6000, 5000}}}, {"thickness", 120}, {"height", 2800},
                     {"base", 3000}});
  const std::string site =
      ok("create_polygon", {{"points", {{-3000, -500, 0}, {11000, -500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ok("set_site_road", {{"start", {-3000, -500, 0}}, {"end", {11000, -500, 0}}, {"source", "道路台帳"}, {"width_m", 4}});
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "quasi_fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  const auto makeWall = [&](double z) {
    return ok("create_wall", {{"points", {{1000, 1800}, {4100, 1800}}}, {"base", z}, {"height", 2800},
                              {"type", "exterior_siding"}, {"outside", "right"}})["ids"][0].get<std::string>();
  };
  const std::string lower = makeWall(0), upper = makeWall(3000);
  const auto rows = [&] { return sbr::doc::fireEnvelopeChecks(modeler.document()); };
  // The fire lines not registered: the walls in the 延焼のおそれのある部分 cannot be told.
  EXPECT_FALSE(sbr::doc::fireSpreadWalls(modeler.document()).configured);
  EXPECT_EQ(row(rows(), kWall).state, "未入力");
  EXPECT_EQ(row(rows(), kRoof).state, "未入力");
  const auto geometry = modeler.document().siteBoundaryGeometry(site);
  ASSERT_TRUE(geometry);
  std::size_t north = 0;
  for (std::size_t i = 0; i < geometry->vertices.size(); ++i)
    if (geometry->vertices[i].Y() == 12000 && geometry->vertices[(i + 1) % geometry->vertices.size()].Y() == 12000) north = i;
  ASSERT_TRUE(modeler.setFireSpreadConditions({{north}, true, "調査票"}));
  // The road's centre 2 m out: the lower wall (1階 3 m) is beyond, the upper one (2階 5 m) in.
  const auto spread = sbr::doc::fireSpreadWalls(modeler.document());
  ASSERT_TRUE(spread.configured);
  ASSERT_EQ(spread.walls.size(), 1u);
  EXPECT_EQ(spread.walls[0].wall, upper);
  EXPECT_EQ(spread.walls[0].metres, 5);
  auto wall = row(rows(), kWall);
  EXPECT_EQ(wall.state, "未入力");
  EXPECT_NE(wall.details.find("令第136条の2第三号イ"), std::string::npos) << wall.details;
  ASSERT_EQ(wall.targets.size(), 1u);
  EXPECT_EQ(wall.targets[0], upper);
  // No words on the elevation until a construction is chosen.
  const auto southWords = [&] {
    const auto view = sbr::draw::makeView(modeler.document(), sbr::draw::elevationView(modeler.document(), 0));
    EXPECT_TRUE(view);
    std::vector<std::string> out;
    for (const auto& m : view->bracingMarks)
      if ((m.text.find("延焼のおそれのある部分") != std::string::npos || m.text.find("軒裏") != std::string::npos) &&
          m.text.find("延焼ラインから") == std::string::npos)  // not the range's words (docs/lanes/firedraw.md)
        out.push_back(m.text);
    // Lane drawreview5: no roof here, so no 軒裏 to point at: its words are a note, with no leader.
    for (const auto& n : view->calculationNotes)
      if (n.find("軒裏") != std::string::npos) out.push_back(n);
    return out;
  };
  // Lane drawcheck (模擬審査 S-5): until then, the wall and the eaves over it written 未入力 (施行規則 表一（ろ）立面図
  // 「延焼のおそれのある部分の外壁及び軒裏の構造」); before, nothing.
  {
    const auto blank = southWords();
    EXPECT_EQ(blank.size(), 2u);
    for (const auto& w : blank) EXPECT_NE(w.find("の構造：未入力"), std::string::npos) << w;
    EXPECT_TRUE(std::any_of(blank.begin(), blank.end(), [](const std::string& w) {
      return w.find("軒裏") != std::string::npos && w.find("引出線なし") != std::string::npos;
    }));
  }
  // Refused: a 大臣認定 without its number, a choice without a source, an unknown code; nothing changed.
  EXPECT_FALSE(call("set_fire_envelope", {{"wall", "w_cert_fire"}, {"source", "認定書"}})["ok"]);
  EXPECT_FALSE(call("set_fire_envelope", {{"wall", "w_ho_siding"}})["ok"]);
  EXPECT_FALSE(call("set_fire_envelope", {{"wall", "e_mortar"}, {"source", "仕様書"}})["ok"]);
  EXPECT_FALSE(call("set_fire_envelope", {{"wall", "w_ho_siding"}, {"wall_cert", "PC030BE-0000"}, {"source", "仕様書"}})["ok"]);
  EXPECT_TRUE(sbr::doc::fireEnvelopeOf(modeler.document()).empty());
  // 準防火構造 is not enough in a 準防火地域 (防火構造 is required).
  ok("set_fire_envelope", {{"wall", "w_1362"}, {"source", "仕様書"}});
  EXPECT_EQ(row(rows(), kWall).state, "規定外");
  ok("set_fire_envelope", {{"wall", "w_ho_siding"}, {"eave", "e_shielded"}, {"roof", "r_noncomb"}, {"source", "仕様書"}});
  EXPECT_EQ(row(rows(), kWall).state, "参考値内");
  EXPECT_EQ(row(rows(), kEave).state, "参考値内");
  EXPECT_NE(row(rows(), kEave).details.find("第2 の除外"), std::string::npos);
  EXPECT_EQ(row(rows(), kRoof).state, "参考値内");
  EXPECT_NE(row(rows(), kRoof).details.find("法62条"), std::string::npos);
  ok("set_fire_envelope", {{"wall", "w_cert_fire"}, {"wall_cert", "PC030BE-0001"}, {"eave", "e_cert"}, {"eave_cert", "PC030RS-0002"},
                           {"roof", "r_noncomb"}, {"source", "認定書"}});
  EXPECT_EQ(row(rows(), kWall).state, "参考値内");
  EXPECT_NE(row(rows(), kWall).details.find("PC030BE-0001"), std::string::npos);
  // On the south elevation, on the upper wall (its outside faces south); not on the north one.
  auto words = southWords();
  ASSERT_EQ(words.size(), 2u);
  EXPECT_TRUE(std::any_of(words.begin(), words.end(), [](const std::string& t) {
    return t.find("延焼のおそれのある部分の外壁：防火構造") != std::string::npos && t.find("PC030BE-0001") != std::string::npos;
  }));
  EXPECT_TRUE(std::any_of(words.begin(), words.end(), [](const std::string& t) { return t.find("軒裏") != std::string::npos; }));
  const auto northView = sbr::draw::makeView(modeler.document(), sbr::draw::elevationView(modeler.document(), 2));
  ASSERT_TRUE(northView);
  EXPECT_TRUE(std::none_of(northView->bracingMarks.begin(), northView->bracingMarks.end(),
                           [](const auto& m) { return m.text.find("延焼のおそれのある部分") != std::string::npos; }));
  // 法22条区域: 法23条 (準防火構造 is enough), no rule for the eaves, the roof by 法22条.
  ok("set_fire_envelope", {{"wall", "w_1362"}, {"roof", "r_noncomb"}, {"source", "仕様書"}});
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "article22"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  EXPECT_EQ(row(rows(), kWall).state, "参考値内");
  EXPECT_NE(row(rows(), kWall).details.find("法第23条"), std::string::npos);
  EXPECT_EQ(row(rows(), kEave).state, "対象外");
  EXPECT_NE(row(rows(), kRoof).details.find("法22条"), std::string::npos);
  // Not timber: 法23条 is not concerned.
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "article22"}, {"structure", "鉄骨造"}, {"main_use", "一戸建ての住宅"}}));
  EXPECT_EQ(row(rows(), kWall).state, "対象外");
  // No zone: none; 防火地域: not evaluated here.
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "none"}, {"structure", "木造"}}));
  for (const char* item : {kWall, kEave, kRoof}) EXPECT_EQ(row(rows(), item).state, "対象外") << item;
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "fire"}, {"structure", "木造"}}));
  EXPECT_EQ(row(rows(), kWall).state, "未評価");
  // In permit_checks stage 10, and read back through the AI.
  bool inStage10 = false;
  const json stage10 = ok("permit_checks", {{"stage", 10}});
  for (const auto& r : stage10["rows"]) inStage10 = inStage10 || r["item"] == kWall;
  EXPECT_TRUE(inStage10);
  const json read = ok("fire_envelope");
  EXPECT_EQ(read["chosen"]["wall"], "w_1362");
  EXPECT_EQ(read["walls"].size(), 1u);
  EXPECT_GT(read["options"].size(), 20u);
  // Undo takes the choice back.
  for (int i = 0; i < 5; ++i) modeler.undo();  // the four zones and the 準防火構造 choice
  EXPECT_EQ(sbr::doc::fireEnvelopeOf(modeler.document()).wallCert, "PC030BE-0001");
  (void)lower;
}

// Lane drawcheck §12 (ペルソナ 2 G-03・G-04): in a 防火地域 the 号 of 令第136条の2 by the storeys (a frame's own 1FL・2FL are
// the same storeys) and the building's construction chosen against it; 準耐火構造 written as itself, not 「防火構造」.
TEST_F(FireLane, FireDistrictTakesTheClauseAndTheBuildingsConstruction) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "木造架構 1 1FL", 124}, {"", "2FL", 3000}, {"", "木造架構 1 2FL", 3124}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  const auto clause = sbr::doc::fireDistrictClause(modeler.document());
  EXPECT_NE(clause.scale.find("地上 2 階"), std::string::npos) << clause.scale;  // not 4: the frame's levels are 1FL and 2FL
  const auto rows = [&] { return sbr::doc::fireEnvelopeChecks(modeler.document()); };
  constexpr const char* kBuilding = "建築物の防火上の構造（令第136条の2）";
  const std::string number = clause.clause == 1 ? "第一号" : "第二号";
  auto b = row(rows(), kBuilding);
  EXPECT_EQ(b.state, "未入力") << b.details;
  EXPECT_NE(b.details.find("令第136条の2" + number), std::string::npos) << b.details;
  EXPECT_NE(row(rows(), kWall).details.find("令第136条の2" + number), std::string::npos);
  // An unknown code, or one of another part, is refused.
  EXPECT_FALSE(call("set_fire_envelope", {{"building", "w_qfr"}, {"source", "仕様書"}})["ok"]);
  EXPECT_FALSE(call("set_fire_envelope", {{"building", "b_107_2"}})["ok"]);  // no source
  const auto stateWith = [&](const char* code) {
    ok("set_fire_envelope", {{"building", code}, {"source", "仕様書"}});
    return row(rows(), kBuilding).state;
  };
  if (clause.clause == 2) {
    EXPECT_EQ(stateWith("b_107_2"), "未入力");  // lane firezone: the outer walls, eaves and roof are not chosen yet
    EXPECT_EQ(stateWith("b_109_3"), "要確認");  // lane firezone: the old choice (第一号・第二号 in one) asks which
    EXPECT_EQ(stateWith("b_107"), "要確認");  // 第二号イ names 令第107条の2・第109条の3 only
  }
  EXPECT_EQ(stateWith("b_time"), "要確認");    // 延焼防止時間 not calculated here
  // A third storey: 第一号 (防火地域 階数 3 以上).
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "3FL", 6000}}));
  EXPECT_EQ(sbr::doc::fireDistrictClause(modeler.document()).clause, 1);
  EXPECT_EQ(stateWith("b_107_2"), "規定外");
  EXPECT_EQ(stateWith("b_107"), "未入力");  // lane firezone2: the outer walls are compared with 令第107条・告示1399号 now
  EXPECT_EQ(sbr::doc::fireEnvelopeOf(modeler.document()).building, "b_107");
  EXPECT_EQ(ok("fire_envelope")["chosen"]["building"], "b_107");
  // G-04: the 準耐火構造 options are named as such (on the elevation, the table, the list to choose from).
  for (const char* code : {"w_qfr", "e_qfr"}) {
    const auto* o = sbr::doc::fireSpecOption(code);
    ASSERT_TRUE(o);
    EXPECT_EQ(sbr::doc::fireSpecStructureName(*o), "準耐火構造");
    EXPECT_EQ(sbr::doc::fireSpecChoiceName(*o).rfind("準耐火構造", 0), 0u) << sbr::doc::fireSpecChoiceName(*o);
  }
  EXPECT_EQ(sbr::doc::fireSpecStructureName(*sbr::doc::fireSpecOption("w_ho_siding")), "防火構造");
}

// docs/lanes/firezone.md: the 準耐火 options carry the times of 令第107条の2 and the notice of the construction methods
// (告示1358号), per part, and stage 10 compares the outer walls', eaves' and roof's choices with them (only what the choice
// is). 令第109条の3 is two options; the old one is read but asks which.
TEST_F(FireLane, QuasiFireproofTakesItsTimesAndNoticeAndComparesTheParts) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  ASSERT_EQ(sbr::doc::fireDistrictClause(modeler.document()).clause, 2);
  constexpr const char* kBuilding = "建築物の防火上の構造（令第136条の2）";
  const auto with = [&](json fire) {
    fire["source"] = "仕様書";
    ok("set_fire_envelope", fire);
    return row(sbr::doc::fireEnvelopeChecks(modeler.document()), kBuilding);
  };
  // The times and the notice, part by part, from the text.
  auto b = with({{"building", "b_107_2"}});
  EXPECT_EQ(b.state, "未入力") << b.details;
  for (const char* words : {"非損傷 45 分（令第107条の2第一号の表）", "告示1358号 第1第3号", "告示1358号 第5第2号",
                            "屋根（軒裏を除く）：非損傷 30 分", "告示1358号 第6", "外壁の防火の仕様が未入力"})
    EXPECT_NE(b.details.find(words), std::string::npos) << words << "\n" << b.details;
  const auto demands = sbr::doc::fireBuildingDemands("b_107_2");
  ASSERT_EQ(demands.size(), 9u);
  EXPECT_EQ(demands.front().input, "wall");
  EXPECT_EQ(demands.back().part, "階段");
  EXPECT_NE(sbr::doc::fireSpecChoiceName(*sbr::doc::fireSpecOption("b_107_2")).find("45 分"), std::string::npos);
  // A 防火構造 wall (not 準耐火構造) is short; 準耐火構造 throughout, with an eave shut off from the attic, is enough.
  b = with({{"building", "b_107_2"}, {"wall", "w_ho_siding"}, {"eave", "e_qfr"}, {"roof", "r_qfr"}});
  EXPECT_EQ(b.state, "規定外") << b.details;
  EXPECT_NE(b.details.find("準耐火構造ではない"), std::string::npos);
  b = with({{"building", "b_107_2"}, {"wall", "w_qfr"}, {"eave", "e_shielded"}, {"roof", "r_qfr"}});
  EXPECT_EQ(b.state, "参考値内") << b.details;
  // A 大臣認定 says what it certifies on its own paper: asked about when it may be enough, short when its class is below the
  // demand (lane bugfix3, review 14: a 防火構造 certification for the 準耐火構造 asked here; BugFix3.ACertifiedWall…).
  b = with({{"building", "b_107_2"}, {"wall", "w_cert_fire"}, {"wall_cert", "PC030BE-0000"}, {"eave", "e_qfr"}, {"roof", "r_qfr"}});
  EXPECT_EQ(b.state, "規定外") << b.details;
  // 令第109条の3第二号: the outer walls 防火構造, the roof 法第22条第1項.
  b = with({{"building", "b_109_3_2"}, {"wall", "w_ho_siding"}, {"roof", "r_noncomb"}});
  EXPECT_EQ(b.state, "参考値内") << b.details;
  EXPECT_NE(b.details.find("告示1368号 第1"), std::string::npos);
  b = with({{"building", "b_109_3_2"}, {"wall", "w_1362"}, {"roof", "r_noncomb"}});
  EXPECT_EQ(b.state, "規定外") << b.details;
  // 第一号: the outer walls 耐火構造 (lane firezone2: the option w_fr; 準耐火構造 is short), the roof's 20 分 by 告示1367号.
  b = with({{"building", "b_109_3_1"}, {"wall", "w_qfr"}, {"roof", "r_noncomb"}});
  EXPECT_EQ(b.state, "規定外") << b.details;
  EXPECT_NE(b.details.find("耐火構造ではない"), std::string::npos) << b.details;
  b = with({{"building", "b_109_3_1"}, {"wall", "w_fr"}, {"roof", "r_noncomb"}});
  EXPECT_EQ(b.state, "参考値内") << b.details;
  EXPECT_NE(b.details.find("告示1367号 第1"), std::string::npos) << b.details;
  // The AI sees the demands; the old option is marked.
  const auto options = ok("fire_envelope")["options"];
  bool sawDemands = false, sawLegacy = false;
  for (const auto& o : options) {
    if (o["code"] == "b_107_2") sawDemands = o.contains("demands") && o["demands"].size() == 9;
    if (o["code"] == "b_109_3") sawLegacy = o["legacy"].get<bool>();
  }
  EXPECT_TRUE(sawDemands);
  EXPECT_TRUE(sawLegacy);
}

// docs/lanes/firezone2.md: 耐火 (令第136条の2第一号イ) carries the times of 令第107条 (its table) and the 号 of 告示1399号
// as renumbered by 令和5年国交告207号; the outer wall may be 耐火構造 (w_fr), which stage 10 compares with b_107's demand.
// A 耐火構造 wall meets a 準耐火・防火 demand: 告示1362号→1359号→1358号→令元195号 each name the next (lane lawaudit1).
TEST_F(FireLane, FireproofTakesItsTimesAndNoticeAndTheFireproofWall) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "3FL", 6000}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  ASSERT_EQ(sbr::doc::fireDistrictClause(modeler.document()).clause, 1);
  constexpr const char* kBuilding = "建築物の防火上の構造（令第136条の2）";
  const auto with = [&](json fire) {
    fire["source"] = "仕様書";
    ok("set_fire_envelope", fire);
    return row(sbr::doc::fireEnvelopeChecks(modeler.document()), kBuilding);
  };
  const auto* b107 = sbr::doc::fireSpecOption("b_107");
  ASSERT_TRUE(b107);
  EXPECT_NE(b107->label.find("1 時間"), std::string::npos);
  EXPECT_NE(b107->basis.find("1399号"), std::string::npos);
  EXPECT_NE(sbr::doc::fireSpecOption("b_108_4")->label.find("耐火性能検証法"), std::string::npos);
  const auto demands = sbr::doc::fireBuildingDemands("b_107");
  ASSERT_EQ(demands.size(), 8u);
  EXPECT_EQ(demands.front().method.rfind("告示1399号 第1第7号", 0), 0u) << demands.front().method;
  EXPECT_EQ(demands.front().accepts, "fr");
  auto b = with({{"building", "b_107"}});
  EXPECT_EQ(b.state, "未入力") << b.details;
  for (const char* words : {"非損傷 1 時間", "告示1399号 第2第4号", "告示1399号 第3第3号", "告示1399号 第4第4号", "告示1399号 第6",
                            "令和5年207号（号の付け直し）"})
    EXPECT_NE(b.details.find(words), std::string::npos) << words << "\n" << b.details;
  b = with({{"building", "b_107"}, {"wall", "w_qfr"}});
  EXPECT_EQ(b.state, "規定外") << b.details;
  b = with({{"building", "b_107"}, {"wall", "w_fr"}});
  EXPECT_EQ(b.state, "参考値内") << b.details;
  // The 耐火構造 wall option: named as itself; against 準耐火 (b_107_2 in a 準防火 case is 第二号) and 防火構造 rows it is enough.
  const auto* fr = sbr::doc::fireSpecOption("w_fr");
  ASSERT_TRUE(fr);
  EXPECT_EQ(sbr::doc::fireSpecStructureName(*fr), "耐火構造");
  EXPECT_EQ(sbr::doc::fireSpecChoiceName(*fr).rfind("耐火構造", 0), 0u);
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_EQ(sbr::doc::fireDistrictClause(modeler.document()).clause, 2);
  b = with({{"building", "b_107_2"}, {"wall", "w_fr"}, {"eave", "e_qfr"}, {"roof", "r_qfr"}});
  EXPECT_EQ(b.state, "参考値内") << b.details;
  EXPECT_EQ(b.details.find("審査機関に確かめる"), std::string::npos) << b.details;
  const auto wallRow = row(sbr::doc::fireEnvelopeChecks(modeler.document()), "外壁の防火（延焼のおそれのある部分）");
  EXPECT_NE(wallRow.state, "規定外") << wallRow.details;
}
