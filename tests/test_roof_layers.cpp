// docs/lanes/rooflayers.md: A8-6 the roof's build-up (屋根の構成) chosen from the roof types, shown with how the roofing
// is fixed (令39条2項・告示109号 第1) in the eave detail's table; A3-4 a ceiling's insulation as a layer of its own on the
// board (天井断熱) or on the 桁 (桁上断熱, 告示266号's 外張断熱) in the sections, the insulation plans and the tables.
#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/RoofTypes.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/RoofLayers.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct RoofLayers : testing::Test {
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
  std::string roof, room;
  json walls;
  // One storey 6000 x 4000 of 窯業系サイディング under a gable roof bearing at 2700; a room with a ceiling at 2400.
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
    walls = ok("create_wall", {{"points", {{0, -3000}, {6000, -3000}, {6000, 1000}, {0, 1000}, {0, -3000}}},
                               {"type", "exterior_siding"}, {"height", 2700}})["ids"];
    roof = ok("create_roof", {{"outline", {{-450, -3450}, {6450, -3450}, {6450, 1450}, {-450, 1450}}}, {"kind", "gable"},
                              {"height", 2700}})["id"];
    room = ok("create_room", {{"at", {3000, -1000}}, {"name", "居間"}})["id"];
  }
  static std::vector<std::vector<std::string>> rowsFrom(const sbr::draw::Table& t, const std::string& part) {
    std::vector<std::vector<std::string>> out;
    bool in = false;
    for (const auto& r : t.rows) {
      if (!r[0].empty()) in = r[0] == part;
      if (in) out.push_back(r);
    }
    return out;
  }
  std::string ceiling() {
    ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
    const json made = ok("make_ceilings", json::object());
    EXPECT_FALSE(made["ids"].empty());
    return made["ids"].empty() ? std::string() : made["ids"][0].get<std::string>();
  }
};
}  // namespace

// A8-6: the build-up registers a roof type with its layers (top down), the roof takes its name and thickness, and the
// eave detail's table gives the layers, the roofing and how it is fixed (告示109号 第1 第1号・第2号). One undo step.
TEST_F(RoofLayers, ABuildUpGivesTheRoofItsLayersAndFixing) {
  const json types = ok("roof_types");
  ASSERT_EQ(types["types"].size(), sbr::construction::roofTypes().size());
  EXPECT_NE(types["basis"].get<std::string>().find("令和2年国土交通省告示第1435号"), std::string::npos);
  const auto steps = modeler.history().undoCount();
  EXPECT_EQ(ok("set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}})["changed"], 1);
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  const sbr::construction::RoofType* metal = sbr::construction::roofType("metal_standing_seam");
  ASSERT_TRUE(metal);
  EXPECT_NEAR(modeler.roofInfo(roof)->spec.thickness, metal->thickness(), 1e-9);
  const sbr::doc::Object* o = modeler.document().find(roof);
  ASSERT_TRUE(o);
  EXPECT_EQ(o->attributes.at("type_name"), metal->name);
  EXPECT_EQ(sbr::doc::roofTypeOf(*o), metal);
  EXPECT_EQ(sbr::doc::Modeler::typeLayerDepths(modeler.document(), *o).size(), metal->layers.size() - 1);

  const auto detail = sbr::doc::eaveDetail(modeler.document());
  ASSERT_TRUE(detail);
  const auto roofRows = rowsFrom(detail->table, "屋根（" + metal->name + "）");
  ASSERT_EQ(roofRows.size(), metal->layers.size());
  EXPECT_EQ(roofRows[0][1], "金属板（立平葺き）");
  EXPECT_EQ(roofRows[3][1], "垂木（小屋組）");
  const auto roofing = rowsFrom(detail->table, "屋根ふき材の種別");
  ASSERT_FALSE(roofing.empty());
  EXPECT_EQ(roofing[0][1], "金属板（立平葺き）（屋根の構成から）");
  const auto fixing = rowsFrom(detail->table, "屋根ふき材の取付け");
  ASSERT_EQ(fixing.size(), metal->fixing.size());
  EXPECT_NE(fixing[0][1].find("告示109号 第1 第1号"), std::string::npos);
  EXPECT_NE(fixing[1][1].find("第2号"), std::string::npos);
  EXPECT_NE(fixing[2][1].find("製造者の施工要領"), std::string::npos);
  EXPECT_NE(std::find_if(detail->table.notes.begin(), detail->table.notes.end(),
                         [](const std::string& n) { return n.find("令第39条第2項") != std::string::npos; }),
            detail->table.notes.end());
  // The section draws the layer lines in the roof: more lines than without the build-up; at 1:20 they are 0.35 wide.
  const std::size_t layered = detail->view.items.size();
  EXPECT_TRUE(std::any_of(detail->view.items.begin(), detail->view.items.end(),
                          [](const sbr::draw::Item& i) { return std::abs(i.width - 0.35) < 1e-9; }));

  // A tiled roof: 第3号 イ〜ニ and the JIS.
  ok("set_roof_type", {{"ids", {roof}}, {"type", "clay_tile"}});
  const auto tiled = sbr::doc::eaveDetail(modeler.document());
  const auto tiles = rowsFrom(tiled->table, "屋根ふき材の取付け");
  bool ridge = false, jis = false, wind = false;
  for (const auto& r : tiles) {
    ridge = ridge || r[1].find("冠瓦をねじで芯材に緊結（同 第3号ハ）") != std::string::npos;
    jis = jis || r[1].find("JIS A 5208") != std::string::npos;
  }
  // The conditions in full are in the notes (wrapped), not the cells (one line each).
  for (const auto& n : tiled->table.notes) wind = wind || n.find("38 m/s 以上の区域") != std::string::npos;
  EXPECT_TRUE(ridge && jis && wind);

  // Taken off: the type name and the fixing go, the sizes stay; the table says where to choose.
  ok("set_roof_type", {{"ids", {roof}}, {"type", ""}});
  o = modeler.document().find(roof);
  EXPECT_EQ(o->attributes.count("type_name"), 0u);
  EXPECT_EQ(o->attributes.count("roof_type"), 0u);
  const auto plain = sbr::doc::eaveDetail(modeler.document());
  EXPECT_NE(rowsFrom(plain->table, "屋根")[0][1].find("屋根の構成"), std::string::npos);
  EXPECT_NE(rowsFrom(plain->table, "屋根ふき材の取付け")[0][1].find("未入力"), std::string::npos);
  EXPECT_LT(plain->view.items.size(), layered);

  // Undone: the build-up back.
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(sbr::doc::roofTypeOf(*modeler.document().find(roof)), sbr::construction::roofType("clay_tile"));
  // Not a roof, or no such build-up: refused, nothing changed.
  EXPECT_FALSE(call("set_roof_type", {{"ids", {walls[0]}}, {"type", "slate"}})["ok"].get<bool>());
  EXPECT_FALSE(call("set_roof_type", {{"ids", {roof}}, {"type", "thatch"}})["ok"].get<bool>());

  // The sheet with the longer table is still clean.
  ok("set_roof_type", {{"ids", {roof}}, {"type", "clay_tile"}});
  const auto set = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(set) << set.error();
  const auto at = std::find(set->names.begin(), set->names.end(), std::string("構造詳細図（外壁・軒先の断面）"));
  ASSERT_NE(at, set->names.end());
  for (const auto& f : sbr::draw::checkSheet(set->sheets[static_cast<std::size_t>(at - set->names.begin())]))
    ADD_FAILURE() << f.kind << " " << f.text << " / " << f.other;
  // The table of the build-ups is not split by its columns (each cell is one line on A3): every page has its 4 columns;
  // a long table only runs on in rows (docs/378).
  sbr::draw::SheetSpec a3;
  a3.paper = "A3";
  const auto pages = sbr::draw::fitTable(sbr::doc::eaveDetail(modeler.document())->table, a3);
  ASSERT_FALSE(pages.empty());
  for (const auto& page : pages) EXPECT_EQ(page.headers.size(), 4u) << page.title;
}

// A3-4: 天井断熱 is a layer on the ceiling board; 桁上断熱 a layer from the top of the 桁 (the roof's bearing height),
// 外張断熱 for 告示266号 (the row 屋根又は天井). The roof over it needs no insulation of its own.
TEST_F(RoofLayers, CeilingInsulationIsALayerOfItsOwn) {
  const std::string c = ceiling();
  ASSERT_FALSE(c.empty());
  const sbr::doc::Object* board = modeler.document().find(c);
  ok("set_insulation", {{"ids", {c}}, {"material", "グラスウール 16K"}, {"thickness_mm", 155}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "架空のカタログ"}});
  auto layer = sbr::doc::ceilingInsulationLayer(modeler.document(), *modeler.document().find(c));
  ASSERT_TRUE(layer);
  EXPECT_EQ(layer->position, "ceiling");
  EXPECT_NEAR(layer->bottom, layer->ceilingTop, 1e-6);
  auto band = sbr::doc::Modeler::insulationBand(modeler.document(), *modeler.document().find(c));
  ASSERT_TRUE(band);
  EXPECT_EQ(band->place, "ceiling");
  EXPECT_NEAR(band->depth, -77.5, 1e-6);
  ASSERT_EQ(band->edges.size(), 2u);
  EXPECT_NEAR(band->edges[1], -155, 1e-6);
  sbr::draw::ViewSpec section = sbr::draw::sectionView(gp_Pnt(3000, -1000, 0), gp_Dir(-1, 0, 0));
  section.insulation = true;
  auto cut = sbr::draw::makeView(modeler.document(), section);
  ASSERT_TRUE(cut);
  auto noted = [&](const std::string& part) {
    return std::any_of(cut->calculationNotes.begin(), cut->calculationNotes.end(),
                       [&](const std::string& n) { return n.find(part) != std::string::npos; });
  };
  EXPECT_TRUE(noted("波線：天井の断熱　グラスウール 16K 155 mm（充填）"));
  EXPECT_TRUE(noted("天井断熱は、天井板の上に別の層"));

  // 桁上断熱: placement left empty becomes 外張り; fill refused; only for ceilings.
  EXPECT_FALSE(call("set_insulation", {{"ids", {c}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 100},
                                       {"conductivity", 0.022}, {"placement", "fill"}, {"position", "beam_top"}, {"source", "架空"}})["ok"]
                   .get<bool>());
  EXPECT_FALSE(call("set_insulation", {{"ids", {walls[0]}}, {"material", "グラスウール 16K"}, {"thickness_mm", 100},
                                       {"position", "beam_top"}, {"source", "架空"}})["ok"]
                   .get<bool>());
  ok("set_insulation", {{"ids", {c}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 100}, {"conductivity", 0.022},
                        {"position", "beam_top"}, {"source", "架空のカタログ"}});
  const json given = json::parse(modeler.document().find(c)->attributes.at("insulation"));
  EXPECT_EQ(given["placement"], "outside");
  EXPECT_EQ(sbr::doc::Modeler::insulationText(*modeler.document().find(c)), "押出法ポリスチレンフォーム 3種 100 mm（桁上断熱・外張り）");
  layer = sbr::doc::ceilingInsulationLayer(modeler.document(), *modeler.document().find(c));
  ASSERT_TRUE(layer);
  EXPECT_EQ(layer->from, "roof");
  EXPECT_NEAR(layer->bottom, 2700, 1e-6);
  band = sbr::doc::Modeler::insulationBand(modeler.document(), *modeler.document().find(c));
  ASSERT_TRUE(band);
  EXPECT_EQ(band->place, "beam_top");
  EXPECT_NEAR(band->depth, -(2700 - layer->ceilingTop) - 50, 1e-6);
  // Kept when the insulation is given again without a position.
  ok("set_insulation", {{"ids", {c}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 100}, {"conductivity", 0.022},
                        {"source", "架空のカタログ"}});
  EXPECT_EQ(sbr::doc::ceilingInsulationPosition(*modeler.document().find(c)), "beam_top");
  cut = sbr::draw::makeView(modeler.document(), section);
  ASSERT_TRUE(cut);
  EXPECT_TRUE(noted("波線：桁上の断熱　押出法ポリスチレンフォーム 3種 100 mm（桁上断熱・外張り）"));
  EXPECT_TRUE(noted("桁上断熱は、桁の上端"));
  // The insulation plan of 1FL: the range as 桁上.
  bool range = false;
  for (const auto& a : sbr::doc::Modeler::insulationAreas(modeler.document(), 1100)) range = range || (a.part == "桁上" && a.id == c);
  EXPECT_TRUE(range);
  sbr::draw::ViewSpec plan = sbr::draw::planView(1100.0);
  plan.depth = 1500.0;
  plan.insulation = true;
  const auto view = sbr::draw::makeView(modeler.document(), plan);
  ASSERT_TRUE(view);
  EXPECT_NE(std::find(view->calculationNotes.begin(), view->calculationNotes.end(),
                      "×印の範囲：この階の桁上の断熱　押出法ポリスチレンフォーム 3種 100 mm（桁上断熱・外張り）（1 個）"),
            view->calculationNotes.end());

  // The eave detail's table: the ceiling's insulation under the roof.
  const auto detail = sbr::doc::eaveDetail(modeler.document());
  ASSERT_TRUE(detail);
  const auto beam = rowsFrom(detail->table, "桁上の断熱");
  ASSERT_EQ(beam.size(), 1u);
  EXPECT_EQ(beam[0][3], "外皮（桁上断熱）");

  // Lane drawreview7 (例題J・K 軒先まわり 「屋根の断熱 未入力」): the partial detail reads that ceiling's too.
  bool eave = false;
  for (const auto& d : sbr::doc::partialDetails(modeler.document()))
    for (const auto& r : d.table.rows) {
      EXPECT_NE(r[0], "屋根の断熱");
      if (r[0] != "桁上の断熱") continue;
      eave = true;
      EXPECT_NE(r[1].find("押出法ポリスチレンフォーム 3種 100 mm"), std::string::npos) << r[1];
    }
  EXPECT_TRUE(eave);

  // The energy documents: the roof counted through the ceiling; the table 天井（桁上） against 屋根又は天井 外張 4.0 (6 地域).
  const std::string site = ok("create_polygon", {{"points", {{-2000, -5000, 0}, {9000, -5000, 0}, {9000, 4000, 0}, {-2000, 4000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
  for (const auto& r : sbr::doc::permitEnergyChecks(modeler.document()))
    if (r.item == "床・屋根の断熱") {
      EXPECT_EQ(r.state, "入力済み") << r.details;
      EXPECT_NE(r.details.find("下の天井の断熱（天井断熱・桁上断熱）を外皮として数えました"), std::string::npos) << r.details;
    }
  const auto set = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(set) << set.error();
  std::vector<std::string> texts;
  std::string all;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i] == "断熱範囲図（1FL）" || set->names[i] == "断熱仕様表")  // (its own sheet when the plan has no room for it)
      for (const auto& item : set->sheets[i].items)
        if (item.kind == sbr::draw::Item::Kind::Text) {
          texts.push_back(item.text);
          all += item.text;
        }
  EXPECT_NE(std::find(texts.begin(), texts.end(), "天井（桁上）"), texts.end());
  EXPECT_NE(std::find(texts.begin(), texts.end(), "R≧4.0"), texts.end());
  EXPECT_NE(std::find(texts.begin(), texts.end(), "満たす"), texts.end());  // 100 / 0.022 = 4.55
  EXPECT_NE(all.find("外張断熱工法の一つ"), std::string::npos);
  (void)board;
}

// 桁上断熱 with no roof over it: the next level up is the top of the 桁; with neither, no layer (not drawn at a guess).
TEST_F(RoofLayers, BeamTopWithoutARoofUsesTheNextLevel) {
  const std::string c = ceiling();
  ASSERT_FALSE(c.empty());
  ok("delete", {{"ids", {roof}}});
  ok("set_insulation", {{"ids", {c}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 100}, {"conductivity", 0.022},
                        {"position", "beam_top"}, {"source", "架空のカタログ"}});
  EXPECT_FALSE(sbr::doc::ceilingInsulationLayer(modeler.document(), *modeler.document().find(c)));
  auto levels = modeler.document().settings().levels;
  levels.push_back({"", "軒高", 2700});
  ASSERT_TRUE(modeler.setLevels(levels));
  const auto layer = sbr::doc::ceilingInsulationLayer(modeler.document(), *modeler.document().find(c));
  ASSERT_TRUE(layer);
  EXPECT_EQ(layer->from, "level");
  EXPECT_NEAR(layer->bottom, 2700, 1e-6);
}

// Lane drawreview5 (例題K): two roofs of one type, the 下屋 with insulation outside: both are in the 外壁・屋根の構成 and told
// apart by where they are; the insulation is said to be none of the layers. One roof: 「屋根」 alone (the tests above).
TEST_F(RoofLayers, TheLowerRoofsOwnInsulationIsInTheTables) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 2700}}));
  const std::string upper = ok("create_roof", {{"outline", {{0, -2000}, {6000, -2000}, {6000, 1000}, {0, 1000}}}, {"kind", "gable"}, {"height", 5400}})["id"];
  ok("set_roof_type", {{"ids", {roof, upper}}, {"type", "metal_standing_seam"}});
  const std::string type = sbr::construction::roofType("metal_standing_seam")->name;
  ASSERT_FALSE(rowsFrom(sbr::doc::eaveDetail(modeler.document())->table, "屋根（" + type + "）").empty());  // alike: once
  ok("set_insulation", {{"ids", {roof}}, {"material", "フェノールフォーム保温板"}, {"thickness_mm", 90}, {"conductivity", 0.02},
                        {"placement", "outside"}, {"source", "試し"}});
  const auto noted = [](const sbr::draw::Table& t, const std::string& words) {
    return std::any_of(t.notes.begin(), t.notes.end(), [&](const std::string& n) { return n.find(words) != std::string::npos; });
  };
  const auto detail = sbr::doc::eaveDetail(modeler.document());
  ASSERT_TRUE(detail);
  const auto low = rowsFrom(detail->table, "屋根・下屋 1FL の上（" + type + "）");
  const auto high = rowsFrom(detail->table, "屋根・2FL の上（" + type + "）");
  ASSERT_FALSE(low.empty());
  ASSERT_FALSE(high.empty());
  EXPECT_EQ(low[0][3], "フェノールフォーム保温板 90 mm（外張り）");
  EXPECT_EQ(high[0][3], "―");
  EXPECT_TRUE(noted(detail->table, "外張り・内張りの断熱は層に入っていません"));
  const auto table = sbr::doc::buildUpTable(modeler.document());
  std::vector<std::vector<std::string>> roofs;
  for (const auto& r : table.rows)
    if (r[1] == "屋根") roofs.push_back(r);
  ASSERT_EQ(roofs.size(), 2u);
  EXPECT_EQ(roofs[0][5], "下屋 1FL の上");
  EXPECT_EQ(roofs[1][5], "2FL の上");
  EXPECT_TRUE(noted(table, roofs[0][0] + " の外張り・内張りの断熱は層に入っていないので"));
}
