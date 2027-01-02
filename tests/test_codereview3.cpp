// Lane codereview3 (docs/lanes/codereview3.md): the two decisions of codereview2, its open ones, and the review of the older big
// files (Schedules.cpp, the permit's). What is missing never reads as within; one thing is counted one way.
// Every weight, area and airflow here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/IfcExport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/Zoning.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct CodeReview3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  void levels(const std::vector<std::pair<std::string, double>>& list) {
    json out = json::array();
    for (const auto& [name, z] : list) out.push_back({{"name", name}, {"elevation", z}});
    ok("set_levels", {{"levels", out}});
  }
  json box(double base, double height, const char* type = "exterior_siding", double x = 7280, double y = 3640) {
    return ok("create_wall", {{"points", {{0, 0}, {x, 0}, {x, y}, {0, y}, {0, 0}}}, {"type", type}, {"base", base}, {"height", height}})["ids"];
  }
  void outline(const std::string& key, const std::string& words) { ok("set_project_outline", {{"items", {{key, words}}}}); }
  static PermitCheck row(const std::vector<PermitCheck>& rows, const std::string& item) {
    for (const auto& r : rows)
      if (r.item == item) return r;
    return {};
  }
  static std::vector<std::string> tableRow(const draw::Table& t, const std::string& first) {
    for (const auto& r : t.rows)
      if (!r.empty() && r[0] == first) return r;
    return std::vector<std::string>(8);
  }
  static std::string notes(const draw::Table& t) {
    std::string out;
    for (const auto& n : t.notes) out += n + "\n";
    return out;
  }
  static std::string all(const draw::Table& t) {
    std::string out = t.title + "\n" + notes(t);
    for (const auto& r : t.rows)
      for (const auto& c : r) out += c + "|";
    return out;
  }
};
}  // namespace

// 法第52条第2項: a road of 12 m touching the site by 1.5 m. The paragraph does not say whether it counts: the smaller limit, 要確認 and
// the other reading, on the row, the 計画概要 and the 第三面 alike (the form had 4 m, the row 「12 m 以上なので掛からない」).
TEST_F(CodeReview3, TheRoadsRatioAndTheFormReadTheSameRoads) {
  levels({{"GL", 0}, {"1FL", 600}});
  box(600, 2900);
  ok("set_site_boundary", {{"points", {{-2000, -2000}, {12000, -2000}, {12000, 10000}, {-2000, 10000}}}, {"source", "架空の測量図"}});
  const auto road = [&](json a, json b, double width, double frontage, bool another) {
    ok("set_site_road", {{"start", a}, {"end", b}, {"width_m", width}, {"frontage_m", frontage}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}, {"another", another}});
  };
  road({-2000, -2000, 0}, {12000, -2000, 0}, 4.0, 14.0, false);
  road({12000, -2000, 0}, {12000, 10000, 0}, 12.0, 1.5, true);
  outline("designated_far", "200");
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  const auto r = roadFloorAreaRatio(m.document());
  EXPECT_TRUE(r.applies);
  EXPECT_DOUBLE_EQ(r.widthM, 4.0);
  EXPECT_DOUBLE_EQ(r.percent, 160.0);
  EXPECT_TRUE(has(r.otherReading, "要確認")) << r.otherReading;
  EXPECT_FALSE(r.otherPercent) << "12 m or more: the paragraph is not applied";
  ASSERT_TRUE(widestSiteRoad(m.document()));
  EXPECT_DOUBLE_EQ(widestSiteRoad(m.document())->widthMm, 4000.0);
  EXPECT_TRUE(has(row(permitElevationChecks(m.document()), "容積率（前面道路の幅員：法第52条第2項）").details, "2 m 未満"));
  std::string form;
  for (const auto& face : permitApplicationFaces(m.document())) form += all(face.table);
  EXPECT_TRUE(has(form, "6 欄・7 欄ハ 要確認")) << form.substr(0, 3000);
  // touching by 2 m: one reading again
  road({12000, -2000, 0}, {12000, 10000, 0}, 12.0, 2.0, true);
  EXPECT_EQ(roadFloorAreaRatio(m.document()).otherReading, "");
  EXPECT_FALSE(roadFloorAreaRatio(m.document()).applies);
}

// 指定容積率 not given: within the road's limit is not yet within the limit.
TEST_F(CodeReview3, WithinTheRoadsLimitAloneIsNotWithin) {
  levels({{"GL", 0}, {"1FL", 600}});
  box(600, 2900);
  ok("set_site_boundary", {{"points", {{-2000, -2000}, {12000, -2000}, {12000, 10000}, {-2000, 10000}}}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {-2000, -2000, 0}}, {"end", {12000, -2000, 0}}, {"width_m", 4.0}, {"frontage_m", 14.0}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}});
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  const std::string item = "容積率（前面道路の幅員：法第52条第2項）";
  const auto open = row(permitElevationChecks(m.document()), item);
  EXPECT_EQ(open.state, "未入力") << open.details;
  EXPECT_TRUE(open.attention);
  outline("designated_far", "200");
  EXPECT_EQ(row(permitElevationChecks(m.document()), item).state, "参考値内");
}

// 令第2条第1項第4号・第8号: a basement is in the 延べ面積 (48 m2 under 36 m2 read 36) and in the outline's list by its own name.
TEST_F(CodeReview3, ABasementIsInTheTotalFloorArea) {
  levels({{"B1FL", -2500}, {"GL", 0}, {"1FL", 500}});
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 3000}, {"base", -2500}});
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 3000}, {"base", 500}});
  const AreaTable areas = areaTable(m.document());
  EXPECT_TRUE(legalFloorKnown(areas));
  EXPECT_NEAR(permitTotalFloorArea(m.document(), areas), 84.0, 1e-6);
  const auto line = tableRow(scheduleTable(m.document(), 10), "延べ面積");
  EXPECT_TRUE(has(line[1], "84.00")) << line[1];
  EXPECT_TRUE(has(line[1] + line[2], "地下1階 48.00")) << line[1] << line[2];
  EXPECT_TRUE(has(line[1] + line[2], "1階 36.00")) << line[1] << line[2];
}

// Nothing drawn, or rooms with no level: the total is 未評価, never 0.00.
TEST_F(CodeReview3, NoStoreyIsNoTotalOfZero) {
  EXPECT_FALSE(legalFloorKnown(areaTable(m.document())));
  EXPECT_FALSE(areaTable(m.document()).ratioKnown);
  EXPECT_EQ(tableRow(scheduleTable(m.document(), 10), "延べ面積")[1], "未評価");
}

// One storey number is one storey: the frame's own 「1FL」 20 mm over the model's.
TEST_F(CodeReview3, TwoLevelsOfOneStoreyAreOneStorey) {
  levels({{"GL", 0}, {"1FL", 600}, {"木造 1FL", 620}, {"2FL", 3500}});
  box(600, 2900);
  box(3500, 2700);
  EXPECT_EQ(buildingStoreys(m.document()).size(), 2u);
  EXPECT_EQ(tableRow(scheduleTable(m.document(), 10), "階数")[1], "地上 2");
}

// 令第117条: no 居室 looked at is not 「対象外」; 換気経路: nor 「どの居室からも排気まで着く」.
TEST_F(CodeReview3, NoHabitableRoomIsNotAllOfThem) {
  const auto law = [&] { return row(permitRoomLawChecks(m.document()), "避難施設の規定（令第5章第2節）"); };
  outline("main_use", "一戸建ての住宅");
  EXPECT_EQ(law().state, "未評価") << law().details;
  levels({{"GL", 0}, {"1FL", 600}});
  box(600, 2900);
  ok("create_room", {{"at", {3000, 1800}}, {"base", 600}, {"name", "室A"}});
  EXPECT_NE(law().state, "対象外") << law().details;
  for (int stage = 1; stage <= 12; ++stage)
    for (const auto& r : permitStageRows(m.document(), stage))
      if (r.item == "換気経路") EXPECT_NE(r.state, "入力済み") << r.details;
}

// 共同住宅 is not a house for 令第117条 either (codereview2 #9, without a test there).
TEST_F(CodeReview3, AnApartmentHouseIsNotAHouse) {
  const auto law = [&] { return row(permitRoomLawChecks(m.document()), "避難施設の規定（令第5章第2節）"); };
  levels({{"GL", 0}, {"1FL", 600}});
  box(600, 2900);
  for (const char* use : {"共同住宅", "店舗併用住宅", "長屋（一部事務所）"}) {
    outline("main_use", use);
    EXPECT_NE(law().state, "対象外") << use << ": " << law().details;
  }
}

// A kitchen with no cooker placed is asked about (it had no row).
TEST_F(CodeReview3, AKitchenWithoutItsCookerIsAsked) {
  levels({{"GL", 0}, {"1FL", 600}});
  box(600, 2900);
  const std::string item = "火を使用する設備器具";
  const auto found = [&] {
    for (int stage = 1; stage <= 12; ++stage)
      if (const auto r = row(permitStageRows(m.document(), stage), item); !r.item.empty()) return r;
    return PermitCheck{};
  };
  EXPECT_EQ(found().item, "");
  const std::string kitchen = ok("create_room", {{"at", {3000, 1800}}, {"base", 600}, {"name", "LDK"}})["id"];
  EXPECT_EQ(found().state, "未入力");
  EXPECT_EQ(found().targets, std::vector<ObjectId>{kitchen});
}

// The envelope's parts with no insulation are on the 断熱の仕様: 「該当部位なし」 and 「適」 were read out of the rest.
TEST_F(CodeReview3, PartsWithoutInsulationAreNamed) {
  levels({{"GL", 0}, {"1FL", 600}});
  const json walls = box(600, 2900);
  ok("create_room", {{"at", {3000, 1800}}, {"base", 600}, {"name", "居間"}});
  EXPECT_EQ(tableRow(insulationSpecificationTable(m.document()), "壁")[3], "未入力");
  ok("set_insulation", {{"ids", {walls[0]}}, {"material", "グラスウール"}, {"thickness_mm", 105}, {"conductivity", 0.038}, {"placement", "fill"}, {"source", "架空の資料"}});
  const auto t = insulationSpecificationTable(m.document());
  int bare = 0;
  for (const auto& r : t.rows) bare += r[0] == "壁" && r[3] == "未入力";
  EXPECT_EQ(bare, 1) << all(t);
  // a partition's glass wool is not the envelope's
  const json inner = ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"base", 600}, {"height", 2400}})["ids"];
  const auto before = t.rows.size();
  ok("set_insulation", {{"ids", inner}, {"material", "吸音材"}, {"thickness_mm", 50}, {"conductivity", 0.045}, {"placement", "fill"}, {"source", "架空の資料"}});
  EXPECT_FALSE(has(all(insulationSpecificationTable(m.document())), "吸音材"));
  EXPECT_EQ(insulationSpecificationTable(m.document()).rows.size(), before);
  // a window with no performance is a window
  std::string south;  // the wall along y = 0, whatever its place in the list
  for (const auto& id : walls)
    if (m.document().worldBounds(*m.document().find(id.get<std::string>())).CornerMax().Y() < 1000) south = id.get<std::string>();
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1800, 0, 2000}}, {"width", 1600}, {"height", 1100}});
  EXPECT_FALSE(openingSpecificationTable(m.document()).rows.empty());
}

// 令第20条の7: a material with no class, or none written, is not in the sum: 未評価, not 「規定内」.
TEST_F(CodeReview3, AMaterialWithoutItsClassIsNotWithin) {
  levels({{"GL", 0}, {"1FL", 600}});
  box(600, 2900);
  const std::string living = ok("create_room", {{"at", {3000, 1800}}, {"base", 600}, {"name", "居間"}})["id"];
  ASSERT_TRUE(m.setRoomDaylight(living, "dwelling", "window"));
  ok("set_room_finish", {{"id", living}, {"ceiling_height", 2400}, {"floor", "合板A"}, {"wall", "クロスB"}, {"ceiling", "クロスB"}});
  ok("set_interior_materials", {{"items", {{{"name", "合板A"}, {"class", "third"}, {"source", "架空"}}}}});
  const auto last = [&] {
    const auto t = interiorAreaTable(m.document());
    return t.rows.empty() ? std::string("(no row)") : t.rows.back().back();
  };
  EXPECT_TRUE(has(last(), "未評価")) << last();
  ok("set_interior_materials", {{"items", {{{"name", "合板A"}, {"class", "third"}, {"source", "架空"}}, {{"name", "クロスB"}, {"class", "exempt"}, {"source", "架空"}}}}});
  EXPECT_EQ(last(), "規定内");
}

// Since the freeze: a slab's hole within the same box, and a wall with no type, which is not 「間仕切壁：軽微」.
TEST_F(CodeReview3, AfterTheFreezeAHoleAndAnUntypedWallAreTold) {
  levels({{"GL", 0}, {"1FL", 600}});
  box(600, 2900);
  const std::string plain = ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"thickness", 120}, {"base", 600}, {"height", 2700}})["ids"][0];
  const std::string slab = ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"thickness", 36}, {"top", 3500}})["id"];
  const std::string stair = ok("create_stair", {{"path", {{1000, 1000}, {5000, 1000}}}, {"base", 600}, {"top", 3500}, {"width", 800}})["id"];
  ok("freeze_permit_set", {{"date", "2026-12-24"}, {"number", "第1号"}});
  EXPECT_TRUE(ok("permit_changes").at("changes").empty()) << ok("permit_changes").dump().substr(0, 900);
  ok("move", {{"ids", {plain}}, {"vector", {455, 0, 0}}});
  bool told = false;
  const json moved = ok("permit_changes");  // (kept: the loop reads it)
  for (const auto& c : moved.at("changes"))
    if (has(c.at("item"), "壁の変更")) {
      told = true;
      EXPECT_EQ(c.at("verdict"), "未判定") << c.dump();
    }
  EXPECT_TRUE(told) << ok("permit_changes").dump().substr(0, 1500);
  EXPECT_FALSE(has(ok("permit_changes").dump(), slab));
  ok("open_floor_for_stair", {{"stair", stair}});
  EXPECT_TRUE(has(ok("permit_changes").dump(), slab)) << ok("permit_changes").dump().substr(0, 1500);
}

// The height confirmed for the form, and the house raised after it.
TEST_F(CodeReview3, AConfirmedHeightIsHeldAgainstTheModel) {
  EXPECT_EQ(confirmedBuildingDiffers(m.document()), "");
  levels({{"GL", 0}, {"1FL", 600}});
  box(600, 2900);
  ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"kind", "gable"}, {"height", 3500}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  outline("form_building_height", "9.900");
  const std::string differs = confirmedBuildingDiffers(m.document());
  EXPECT_TRUE(has(differs, "最高の高さ")) << differs;
  EXPECT_TRUE(has(differs, "9.9")) << differs;
  const auto stage = row(permitSiteChecks(m.document()), "申請書の高さ・階数（確認した値）");
  EXPECT_EQ(stage.state, "要確認");
  EXPECT_TRUE(stage.attention);
  EXPECT_EQ(permitSiteChecks(m.document()).back().item, "計画概要の項目") << "the panel reads the last row";
}

// An inner group that fails takes back its own edits alone: what the outer one made stays, in one undo step.
TEST_F(CodeReview3, AnInnerGroupThatFailsLeavesTheOuterOnes) {
  const auto box3 = [&](double x) { return ok("create_box", {{"origin", {x, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}}); };
  auto& history = m.history();
  const std::string before = m.document().settings().projectOutline;
  history.beginGroup("outer");
  box3(0);
  history.beginGroup("inner");
  box3(500);
  m.document().settings().projectOutline = "{\"client\":\"架空\"}";
  EXPECT_EQ(history.groupDepth(), 2);
  history.abortGroup();
  EXPECT_EQ(history.groupDepth(), 1);
  EXPECT_EQ(m.document().objects().size(), 1u);
  EXPECT_EQ(m.document().settings().projectOutline, before);
  box3(1000);
  history.endGroup();
  EXPECT_EQ(m.document().objects().size(), 2u);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(m.document().objects().empty());
  // abortTo(0): every group
  history.beginGroup("a");
  history.beginGroup("b");
  box3(0);
  history.abortTo(0);
  EXPECT_FALSE(history.inGroup());
  EXPECT_TRUE(m.document().objects().empty());
}

// A line drawn across a locked face: the face is not split, and the line is kept (it was taken back with the split; then a null).
TEST_F(CodeReview3, ALineOverALockedFaceStays) {
  const std::string face = ok("create_rectangle", {{"origin", {0, 0, 0}}, {"width", 1000}, {"height", 1000}})["id"];
  ok("set_locked", {{"ids", {face}}, {"locked", true}});
  const auto steps = m.history().undoCount();
  const json made = run("create_line", {{"points", {{0, 500, 0}, {1000, 500, 0}}}});
  EXPECT_TRUE(made.value("ok", false)) << made.dump();
  EXPECT_FALSE(m.history().inGroup());
  EXPECT_EQ(m.document().objects().size(), 2u);
  EXPECT_EQ(m.history().undoCount(), steps + 1);
}

// A 造作 put to the wall it is at already: no undo step.
TEST_F(CodeReview3, RefittingWhereItIsIsNoStep) {
  levels({{"GL", 0}, {"1FL", 500}});
  box(500, 2800);
  ok("create_room", {{"at", {1800, 1800}}, {"base", 500}, {"name", "居間"}});
  const std::string id = ok("place_furnishing", {{"kind", "counter"}, {"position", {1800, 3300, 500}}})["id"];
  ok("change_furnishing", {{"id", id}, {"refit", true}});
  const auto steps = m.history().undoCount();
  ok("change_furnishing", {{"id", id}, {"refit", true}});
  EXPECT_EQ(m.history().undoCount(), steps);
}

// codereview2 #15, without a test there. IFC: a gable and a shed roof of one build-up are two types, and the timber types keep their
// GlobalIds when something else is added to the model (the key was the number of the material's line in the file).
TEST_F(CodeReview3, TheIfcTypesKeepTheirIds) {
  levels({{"GL", 0}, {"1FL", 600}});
  const auto roof = [&](const char* kind, double x) {
    json args = {{"outline", {{x, 0}, {x + 3640, 0}, {x + 3640, 3640}, {x, 3640}}}, {"kind", kind}, {"height", 3500}, {"pitch", 3}, {"eave", 300}, {"gable_eave", 300}};
    if (std::string(kind) == "shed") args["fall"] = {0, 1};
    const std::string id = ok("create_roof", args)["id"];
    ok("set_roof_type", {{"ids", {id}}, {"type", "metal_standing_seam"}});
  };
  roof("gable", 0);
  roof("shed", 9000);
  Modeler::MemberSpec post;
  post.start = gp_Pnt(0, 0, 600), post.end = gp_Pnt(0, 0, 3500);
  post.section.width = post.section.depth = 105;
  post.role = "column";
  post.materialClass = "timber";
  ASSERT_TRUE(m.createMember(post));
  const auto types = [&](const std::string& entity) {
    const auto text = ifcText(m, "types.ifc", nullptr);
    EXPECT_TRUE(text);
    std::set<std::string> ids;
    for (std::size_t at = text->find(entity + "('"); at != std::string::npos; at = text->find(entity + "('", at + 1))
      ids.insert(text->substr(at + entity.size() + 2, 22));
    return ids;
  };
  EXPECT_EQ(types("IFCROOFTYPE").size(), 2u);
  const auto before = types("IFCCOLUMNTYPE");
  ASSERT_EQ(before.size(), 1u);
  box(600, 2900);  // other materials before the timber's
  EXPECT_EQ(types("IFCCOLUMNTYPE"), before);
}

// codereview2 #21, without a test there: the detail cut through a gable side says けらばの出 on the drawing, as in its table.
TEST_F(CodeReview3, AVergeIsCalledAVergeOnItsDrawing) {
  const auto words = [&](const json& sides) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    box(600, 2900, "exterior_siding", 7280, 5460);
    ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"kind", "gable"}, {"height", 3500}, {"pitch", 5}, {"eave", 600},
                       {"gable_eave", 450}, {"gable_sides", sides}});
    std::string out;
    if (const auto detail = eaveDetail(m.document())) {
      for (const auto& d : detail->view.dimensions) out += d.text + "|";
      for (const auto& n : detail->view.calculationNotes) out += n + "|";
    }
    json ids = json::array();
    for (const Object& o : m.document().objects()) ids.push_back(o.id);
    ok("delete", {{"ids", ids}});
    return out;
  };
  const std::string verge = words({0, 2}), eave = words({1, 3});
  EXPECT_TRUE(has(verge, "けらばの出")) << verge;
  EXPECT_FALSE(has(verge, "軒の出 ")) << verge;
  EXPECT_TRUE(has(eave, "軒の出")) << eave;
  EXPECT_FALSE(has(eave, "けらばの出")) << eave;
}
