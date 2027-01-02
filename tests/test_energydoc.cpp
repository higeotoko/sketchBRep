// Lane energydoc (docs/lanes/energydoc.md): the 設計内容説明書 of a house shown by the 仕様基準 (建築基準法施行規則 第1条の3
// 表二（八十五の二）), laid out as 国土交通省's 仕様表作成ツール 「C 仕様表（仕様基準）」; 「未入力」 where nothing is given; in the
// drawing set after the 省エネ基準適否チェックリスト; and the 機器表's 位置・制御方法 for the 仕様基準 too.
#include <algorithm>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct EnergyDoc : testing::Test {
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
  // A two-storey box 8 x 6 m with one room on the ground floor, on a site.
  void house() {
    EXPECT_TRUE(modeler.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    EXPECT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"structure", "木造"}}));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
    ok("create_room", {{"at", {4000, 3000}}, {"name", "台所"}});
    const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
  }
  static const std::vector<std::string>* row(const sbr::draw::Table& t, const std::string& item) {
    for (const auto& r : t.rows)
      if (r.size() > 1 && r[1] == item) return &r;
    return nullptr;
  }
};
}  // namespace

TEST_F(EnergyDoc, OnlyWithTheSpecificationRoute) {
  house();
  EXPECT_TRUE(sbr::doc::energyDesignStatement(modeler.document()).rows.empty());  // no route
  ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "確認用"}});
  EXPECT_TRUE(sbr::doc::energyDesignStatement(modeler.document()).rows.empty());  // 省エネ適判: 規則第3条's own
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "確認用"}});
  const auto t = sbr::doc::energyDesignStatement(modeler.document());
  ASSERT_FALSE(t.rows.empty());
  EXPECT_EQ(t.title, "設計内容説明書（省エネ基準・仕様基準）");
  ASSERT_EQ(t.headers.size(), 6u);
  // The explanation the 規則 asks for.
  ASSERT_NE(row(t, "適合させる基準"), nullptr);
  EXPECT_NE((*row(t, "適合させる基準"))[2].find("第2条第1項第1号イ"), std::string::npos);
  // The 仕様表's parts, in its order: 屋根・天井・壁・床 2・基礎壁 2, 窓, ドア, 暖房・冷房・換気・給湯・照明.
  for (const char* item : {"屋根", "天井", "壁", "床（外気に接する部分）", "床（その他の部分）",
                           "基礎壁（外気に接する部分）", "基礎壁（その他の部分）",
                           "窓：熱貫流率 U が最大の窓", "窓：日射遮蔽対策",
                           "ドア：熱貫流率 U が最大のドア", "暖房設備", "冷房設備", "換気設備",
                           "照明設備（非居室）", "給湯設備"})
    EXPECT_NE(row(t, item), nullptr) << item;
  // Nothing given: 「未入力」, never a guess.
  EXPECT_EQ((*row(t, "申請する建築士名"))[2], "未入力");
  EXPECT_EQ((*row(t, "物件名"))[2], "未入力");
  EXPECT_EQ((*row(t, "地域の区分"))[2], "6 地域");
  EXPECT_EQ((*row(t, "給湯設備"))[2], "未入力");
  EXPECT_EQ((*row(t, "給湯設備"))[4], "未入力");
  EXPECT_EQ((*row(t, "窓：熱貫流率 U が最大の窓"))[4], "未入力");
  EXPECT_EQ(t.rows.back()[4], "未入力あり");
  // Through the API (sheet_note_tables).
  EXPECT_EQ(ok("sheet_note_tables")["energy_design_statement"]["title"], "設計内容説明書（省エネ基準・仕様基準）");
}

TEST_F(EnergyDoc, ValuesFromTheSpecTablesAndTheOutline) {
  house();
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "確認用"}});
  ok("set_project_outline", {{"items", {{"project_name", "確認用の家"}, {"form_designer_name", "確認 太郎"},
                                        {"form_designer_grade", "second"}, {"form_designer_authority", "神奈川県知事"},
                                        {"form_designer_number", "12345"}}}});
  std::vector<std::string> walls;
  for (const auto& o : modeler.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") walls.push_back(o.id);
  ok("set_insulation", {{"ids", walls}, {"material", "グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "確認用"}});
  ASSERT_TRUE(modeler.setEquipment({{"hot_water", "エコキュート", "", "", "確認用", 1, "", ""},
                                    {"lighting", "LED 照明", "", "", "確認用", 1, "", ""}}));
  const auto t = sbr::doc::energyDesignStatement(modeler.document());
  EXPECT_EQ((*row(t, "申請する建築士名"))[2], "確認 太郎");
  EXPECT_EQ((*row(t, "建築士番号"))[2], "二級建築士（神奈川県知事登録）第12345号");
  EXPECT_EQ((*row(t, "物件名"))[2], "確認用の家");
  const auto* wall = row(t, "壁");
  ASSERT_NE(wall, nullptr);
  EXPECT_NE((*wall)[2].find("グラスウール 16K"), std::string::npos) << (*wall)[2];
  EXPECT_NE((*wall)[2].find("105 mm"), std::string::npos) << (*wall)[2];
  EXPECT_EQ((*wall)[3], "R≧2.2");
  EXPECT_EQ((*wall)[4], "適");  // 0.105 / 0.038 = 2.76
  EXPECT_EQ((*row(t, "屋根"))[4], "該当なし");
  // 告示第266号 1(2)ロ(イ) 木造軸組構法 基礎壁 その他の部分 4〜7 地域 0.5 (本文 PDF p.6).
  EXPECT_EQ((*row(t, "基礎壁（その他の部分）"))[3], "R≧0.5");
  EXPECT_EQ((*row(t, "給湯設備"))[2], "エコキュート");
  EXPECT_EQ((*row(t, "給湯設備"))[4], "適");
  EXPECT_EQ((*row(t, "照明設備（非居室）"))[4], "適");
  EXPECT_EQ((*row(t, "暖房設備"))[4], "未入力");
  // 1〜3 地域: the floor's and the foundation wall's values change.
  ok("set_energy_route", {{"route", "spec"}, {"region", 3}, {"source", "確認用"}});
  const auto cold = sbr::doc::energyDesignStatement(modeler.document());
  EXPECT_EQ((*row(cold, "基礎壁（その他の部分）"))[3], "R≧1.2");
  EXPECT_EQ((*row(cold, "基礎壁（外気に接する部分）"))[3], "R≧3.5");
  EXPECT_EQ(row(cold, "窓：日射遮蔽対策"), nullptr);  // 1〜4 地域: no shading rule
}

TEST_F(EnergyDoc, InTheDrawingSetAfterTheChecklistAndTheEquipmentColumns) {
  house();
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "確認用"}});
  ASSERT_TRUE(modeler.setEquipment({{"heating_cooling", "ルームエアコン", "", "", "確認用", 2, "", ""}}));
  // 機器表: 種別、位置、仕様、数及び制御方法 (表二（八十五の二）) also with the 仕様基準; 「未入力」 when not given.
  const auto equipment = sbr::doc::equipmentTable(modeler.document());
  ASSERT_EQ(equipment.headers.size(), 7u);
  EXPECT_EQ(equipment.headers[4], "制御方法");
  EXPECT_EQ(equipment.rows.at(0).at(4), "未入力");
  const auto set = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(set);
  const auto at = [&](const std::string& name) {
    return std::find_if(set->names.begin(), set->names.end(), [&](const std::string& n) { return n.rfind(name, 0) == 0; });
  };
  const auto statement = at("設計内容説明書（省エネ基準・仕様基準）");
  ASSERT_NE(statement, set->names.end());
  const auto checklist = at("省エネ基準適否チェックリスト（仕様基準）");
  ASSERT_NE(checklist, set->names.end());
  EXPECT_LT(checklist - set->names.begin(), statement - set->names.begin());
}
