// Lane change1 (docs/lanes/change1.md): changes after the 確認済証. The permitted set is frozen (the date and the 確認済証's
// number the person gives, a snapshot of the model and of the drawing set's values kept in the file; one undo step to freeze
// or unfreeze); every change since is listed against 建築基準法施行規則 第3条の2 第1項 (e-Gov): 軽微な変更の見込み with its 号
// (開口部の位置及び大きさ 第十五号, 間仕切壁の位置 第十一号, a smaller height 第三号 …), 計画変更が要る見込み (法第6条第1項後段:
// a greater height or area), or 未判定 (stairs, roofs, structural members, anything the 号 do not plainly cover); the words
// always say the examining body decides. The 軽微な変更説明書 (変更の項目 / 該当号 / 変更された設計図書 / 変更の概要 / 備考)
// is a sheet of the drawing set while frozen.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

struct Change1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string south, partition, roof;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  // A 2-storey house of 6 × 4 bays, a window in the south wall, an inside partition, a gable roof.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    south = ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}})}, {"type", "exterior_siding"}, {"base", FL1},
                               {"height", FL2 - FL1}})["ids"][0].get<std::string>();
    ok("create_wall", {{"points", json::array({{6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                       {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                       {"base", FL2}, {"height", PLATE - FL2}});
    partition = ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1},
                                   {"height", FL2 - FL1}})["ids"][0].get<std::string>();
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1.5 * M, 0, FL1 + 800 + 550}}, {"width", 1690}, {"height", 1100}});
    roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                              {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}})
               .at("id")
               .get<std::string>();
  }
  std::vector<std::string> roofs() { return {roof}; }
  static json row(const json& changes, const std::string& words) {
    for (const auto& c : changes.value("changes", json::array()))
      if (c.value("item", std::string()).find(words) != std::string::npos) return c;
    return json();
  }
};
}  // namespace

// Freezing keeps the date, the number and a snapshot; one Ctrl+Z each way.
TEST_F(Change1, FreezingIsOneUndoStepEachWay) {
  house();
  const json frozen = ok("freeze_permit_set", {{"date", "2026-12-21"}, {"number", "第R08確認建築横浜000123号"}});
  EXPECT_TRUE(frozen.value("frozen", false)) << frozen.dump().substr(0, 600);
  json c = ok("permit_changes");
  EXPECT_EQ(c.value("date", std::string()), "2026-12-21");
  EXPECT_EQ(c.value("number", std::string()), "第R08確認建築横浜000123号");
  EXPECT_TRUE(c.value("changes", json::array()).empty()) << c.dump().substr(0, 800);
  ok("undo");
  EXPECT_FALSE(ok("permit_changes").value("frozen", true));
  ok("redo");
  EXPECT_TRUE(ok("permit_changes").value("frozen", false));
  ok("unfreeze_permit_set");
  EXPECT_FALSE(ok("permit_changes").value("frozen", true));
  ok("undo");
  EXPECT_TRUE(ok("permit_changes").value("frozen", false));
  EXPECT_FALSE(run("freeze_permit_set", {{"date", "2026-12-21"}}).value("ok", true));  // the number is needed
}

// A window moved, a partition moved and the building made taller: each change with its 見込み and 号, the examining body
// always named; the 軽微な変更説明書 lists the 軽微 ones with the five columns.
TEST_F(Change1, ChangesAreListedAgainstTheArticle) {
  house();
  ok("freeze_permit_set", {{"date", "2026-12-21"}, {"number", "第R08確認建築横浜000123号"}});
  const json openings = ok("list_openings", {{"ids", {south}}});
  const std::string window = openings["hosts"][0]["openings"][0].value("id", std::string());
  ok("move_opening", {{"host", south}, {"opening", window}, {"by", {455, 0, 0}}});
  ok("move", {{"ids", {partition}}, {"vector", {455, 0, 0}}});
  ASSERT_FALSE(roofs().empty());
  ok("move", {{"ids", roofs()}, {"vector", {0, 0, 600}}});

  const json c = ok("permit_changes");
  const json win = row(c, "開口部");
  EXPECT_EQ(win.value("verdict", std::string()), "軽微な変更の見込み") << c.dump().substr(0, 2000);
  EXPECT_NE(win.value("article", std::string()).find("第十五号"), std::string::npos) << win.dump();
  const json wall = row(c, "間仕切壁");
  EXPECT_EQ(wall.value("verdict", std::string()), "軽微な変更の見込み") << c.dump().substr(0, 2000);
  EXPECT_NE(wall.value("article", std::string()).find("第十一号"), std::string::npos) << wall.dump();
  const json height = row(c, "建築物の高さ");
  EXPECT_EQ(height.value("verdict", std::string()), "計画変更が要る見込み") << c.dump().substr(0, 2000);
  const json roof = row(c, "屋根");
  EXPECT_EQ(roof.value("verdict", std::string()), "未判定") << c.dump().substr(0, 2000);
  for (const auto& x : c.value("changes", json::array()))
    EXPECT_NE(x.value("note", std::string()).find("確認検査機関"), std::string::npos) << x.dump();

  const json sheet = c.value("sheet", json());
  ASSERT_TRUE(sheet.is_object());
  EXPECT_EQ(sheet.value("title", std::string()), "軽微な変更説明書");
  EXPECT_EQ(sheet.value("headers", json::array()), json({"変更の項目", "該当号", "変更された設計図書", "変更の概要", "備考"}));
  int fifteen = 0, eleven = 0;
  for (const auto& r : sheet.value("rows", json::array())) {
    fifteen += r[1].get<std::string>().find("第十五号") != std::string::npos;
    eleven += r[1].get<std::string>().find("第十一号") != std::string::npos;
    EXPECT_NE(r[1].get<std::string>(), "");  // a 号 for every row of the 説明書
  }
  EXPECT_EQ(fifteen, 1);
  EXPECT_EQ(eleven, 1);
}

// A smaller height is 第三号 (軽微の見込み); the drawing set has the 説明書 only while frozen.
TEST_F(Change1, ASmallerHeightAndTheSheetInTheSet) {
  house();
  doc::DrawingSetSpec spec;
  auto before = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(static_cast<bool>(before));
  EXPECT_TRUE(std::none_of(before->names.begin(), before->names.end(), [](const std::string& n) { return n.find("軽微な変更説明書") != std::string::npos; }));
  ok("freeze_permit_set", {{"date", "2026-12-21"}, {"number", "第1号"}});
  ASSERT_FALSE(roofs().empty());
  ok("move", {{"ids", roofs()}, {"vector", {0, 0, -300}}});
  const json height = row(ok("permit_changes"), "建築物の高さ");
  EXPECT_EQ(height.value("verdict", std::string()), "軽微な変更の見込み") << height.dump();
  EXPECT_NE(height.value("article", std::string()).find("第三号"), std::string::npos);
  auto after = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(static_cast<bool>(after));
  EXPECT_TRUE(std::any_of(after->names.begin(), after->names.end(), [](const std::string& n) { return n.find("軽微な変更説明書") != std::string::npos; }));
}
