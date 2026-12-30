// Lane lawaudit3 (docs/406 その 41, docs/lanes/lawaudit3.md): the Wd of the 柱の小径 (令第43条第1項、告示1349号 第一) takes the live load
// of the columns' column of 令第85条第1項の表, （ろ）, where the wall quantity's weight has （は） (地震力). A Wd the person gave is theirs, and
// the seismic weight stays as it is.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/BearingWallLayout.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
struct Lawaudit3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // 7,280 x 5,460, two storeys (39.75 m2 each), 120 角 in the corners, a room on each.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3100}}}}});
    for (const double z : {0.0, 3100.0})
      ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2800}, {"base", z}});
    for (const double x : {0.0, 7280.0})
      for (const double y : {0.0, 5460.0})
        for (const auto& [from, to] : {std::pair{0.0, 3000.0}, std::pair{3100.0, 5900.0}}) {
          Modeler::MemberSpec c;
          c.start = {x, y, from}, c.end = {x, y, to};
          c.section.width = c.section.depth = 120;
          c.up = gp::DX();
          c.role = "column", c.materialClass = "timber";
          ASSERT_TRUE(m.createMember(c));
        }
    ok("create_room", {{"at", {2000, 2000}}, {"base", 0}, {"name", "居間"}});
    upper = ok("create_room", {{"at", {2000, 2000}}, {"base", 3100}, {"name", "寝室"}}).at("id");
  }
  void weights(const json& extra = json::object()) {
    json one = {{"id", "1"}, {"name", "1階"}, {"area_m2", 40.0}, {"weight_kn", 160.0}};
    one.update(extra);
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"input_basis", "確認用"}, {"walls", json::array()},
                                            {"floors", {one, {{"id", "2"}, {"name", "2階"}, {"area_m2", 30.0}, {"weight_kn", 60.0}}}}}}});
  }
  std::optional<double> wd(int storey, ColumnRow* row = nullptr) {
    for (const auto& r : columnRows(m.document()))
      if (r.storey == storey) {
        if (row) *row = r;
        return r.wdNm2;
      }
    ADD_FAILURE() << "no column on " << storey;
    return std::nullopt;
  }
  std::string upper;
};
}  // namespace

TEST_F(Lawaudit3, TheWeightGivenIsPutToTheColumnsLiveLoad) {
  house(), weights();
  ColumnRow row;
  // (160 + 0.7 x 30) / 40 = 4,525; the top storey has no floor above it.
  ASSERT_TRUE(wd(1, &row));
  EXPECT_NEAR(*row.wdNm2, 4525.0, 1e-6);
  EXPECT_NEAR(*row.requiredMm, 0.027 * row.distanceMm + 22.5 * 4525.0 / row.distanceMm, 1e-6);
  EXPECT_TRUE(has(row.wdBasis, "（ろ）1300") && has(row.wdBasis, "地震用 600") && has(row.wdBasis, "160.00")) << row.wdBasis;
  EXPECT_NEAR(*wd(2), 2000.0, 1e-6);
  const auto table = columnTable(columnRows(m.document()));
  std::string notes;
  for (const auto& n : table.notes) notes += n + "\n";
  EXPECT_TRUE(has(notes, "1階の Wd の内訳：") && has(notes, "地震用")) << notes;
  // The seismic weight is the one given.
  const json quantity = json::parse(*construction::checkWallQuantity(m.document()));
  EXPECT_TRUE(has(quantity.dump(), "160")) << quantity.dump();
  EXPECT_FALSE(has(quantity.dump(), "181"));  // not the columns' 160 + 21
}

TEST_F(Lawaudit3, ThePersonsWdStays) {
  house(), weights({{"wd_n_m2", 4000}, {"wd_source", "荷重の計算書"}});
  ColumnRow row;
  EXPECT_EQ(*wd(1, &row), 4000.0);
  EXPECT_EQ(row.wdSource, "荷重の計算書");
  ok("set_room_finish", {{"id", upper}, {"use", "工芸の間"}});
  EXPECT_EQ(*wd(1), 4000.0);
}

// The use of the room upstairs picks the row; one the table does not have leaves no Wd, and says which room.
TEST_F(Lawaudit3, TheRoomsUseUpstairsPicksTheRow) {
  house(), weights();
  const auto use = [&](const char* word) { ok("set_room_finish", {{"id", upper}, {"use", word}}); };
  use("事務室");
  EXPECT_NEAR(*wd(1), (160 + 1.2 * 30) * 1000 / 40, 1e-6);  // 1,800 - 600
  use("店舗の売場");
  EXPECT_NEAR(*wd(1), (160 + 1.8 * 30) * 1000 / 40, 1e-6);  // 2,400 - 600
  use("工芸の間");
  ColumnRow row;
  EXPECT_FALSE(wd(1, &row));
  EXPECT_FALSE(row.requiredMm);
  EXPECT_TRUE(has(row.wdMissing, "工芸の間")) << row.wdMissing;
  EXPECT_NEAR(*wd(2), 2000.0, 1e-6);  // nothing over the 2nd storey
  bool said = false;
  for (const auto& r : columnTable(columnRows(m.document())).rows) said |= r[0] == "1階" && r[10] == "未評価";
  EXPECT_TRUE(said);
  for (const auto& c : permitBraceChecks(m.document()))
    if (c.item == "柱の小径（令第43条第1項）") EXPECT_EQ(c.state, "未評価") << c.details;
}

TEST(ColumnLiveLoad, TheTablesRowsAndWhatIsNotInIt) {
  const auto row = [](const char* name, const char* use) { return columnLiveRead(name, use, "").row; };
  for (const char* use : {"居間・食事室・台所", "和室", "洗面所・浴室", "寝室", "子供室", "便所", "納戸", "押入", "床の間", "物入", "収納", "書斎"}) EXPECT_EQ(row("室 1", use), 1) << use;
  for (const char* use : {"廊下", "廊下・階段", "玄関"}) EXPECT_EQ(row("室 1", use), 7) << use;
  EXPECT_EQ(row("室 1", ""), 1);
  EXPECT_EQ(row("寝室", ""), 1);
  EXPECT_EQ(row("寝室", "工芸の間"), -1);  // the use written is what is read
  EXPECT_EQ(row("店舗", "居間"), 4);       // the heavier of the two
  EXPECT_EQ(row("室 1", "吹抜け"), 0);
  EXPECT_EQ(row("室 1", "事務室"), 2);
  EXPECT_EQ(row("ピアノ教室", ""), 3);
  EXPECT_EQ(row("店舗", ""), 4);
  EXPECT_EQ(row("室 1", "集会室"), 5);
  EXPECT_EQ(row("自動車車庫", ""), 6);
  for (const char* use : {"診察室", "飲食店の客席", "倉庫業の倉庫", "工芸の間"}) EXPECT_EQ(row("室 1", use), -1) << use;
}

TEST(ColumnLiveLoad, AFloorOfTwoUsesIsAddedPartByPart) {
  ColumnLive live;
  live.uses = {{"（一）住宅の室", 1300, 20, "寝室"}, {"（二）事務室", 1800, 10, "事務室"}};
  std::string words;
  // 0.7 x 20 + 1.2 x 10, and the 2 m2 in no room by the heavier.
  EXPECT_NEAR(columnLiveMoreKn(live, 600, 32, &words), 14 + 12 + 2.4, 1e-9);
  EXPECT_TRUE(has(words, "室に入らない床")) << words;
  EXPECT_NEAR(columnLiveMoreKn({}, 600, 30), 21.0, 1e-9);
  EXPECT_NEAR(columnLiveMoreKn({}, 1500, 30), 0.0, 1e-9);  // never less than the weight has
}

// 「モデルから入れる」: the same, by the rooms of the model.
TEST_F(Lawaudit3, FromTheModelTheRoomsUsePicksTheRowToo) {
  ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_f.sbr"}});  // read only
  const json was = json::parse(m.document().settings().wallCalculation).at("floors");
  ASSERT_EQ(was.size(), 2u);
  const auto read = [&] {
    json floors = json::array();
    for (const auto& f : was) floors.push_back({{"id", f.at("id")}, {"wd_n_m2", nullptr}, {"wd_source", nullptr}});
    return ok("set_wall_calculation", {{"from_model", true}, {"inputs", {{"floors", floors}}}});
  };
  read();
  const double dwelling = *wd(1);
  const std::string source = json::parse(m.document().settings().wallCalculation).at("floors")[0].at("wd_source");
  EXPECT_TRUE(has(source, "（一）（ろ）1,300")) << source;
  std::string room;
  for (const auto& r : Modeler::roomsIn(m.document()))
    if (r.at.Z() > 2000 && has(roomFinishOf(*m.document().find(r.id)).use, "子供室")) room = r.id;
  ASSERT_FALSE(room.empty());
  // An office upstairs: the Wd stored is of the dwelling, and the one of now is taken; asked for again, it is stored.
  ok("set_room_finish", {{"id", room}, {"use", "事務室"}});
  EXPECT_GT(*wd(1), dwelling + 50);
  read();
  EXPECT_GT(*wd(1), dwelling + 50);
  ok("set_room_finish", {{"id", room}, {"use", "工芸の間"}});
  ColumnRow row;
  EXPECT_FALSE(wd(1, &row));
  EXPECT_TRUE(has(row.wdMissing, "工芸の間")) << row.wdMissing;
  EXPECT_TRUE(has(read().at("from_model").at("to_give").dump(), "工芸の間"));
}
