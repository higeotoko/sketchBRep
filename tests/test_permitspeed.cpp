// Lane permitspeed (docs/lanes/permitspeed.md): results worked out from the document alone are kept with it while it is
// the same (Document::kept): made once, made again after any change of the model or its settings (an undo too), kept over
// a permit workflow's mark for the results that do not read the marks, and a copy of the document starts without them.
// The permit workflow's rows read that way are the same as worked out afresh (a copy keeps nothing).
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct KeptPermitRows : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void house() {
    ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 500}, {"", "2FL", 3300}}));
    ok("create_wall", {{"points", {{0, 0}, {9100, 0}, {9100, 7280}, {0, 7280}, {0, 0}}}, {"thickness", 150}, {"height", 2800}, {"base", 500}});
    ok("create_wall", {{"points", {{4550, 0}, {4550, 7280}}}, {"thickness", 120}, {"height", 2800}, {"base", 500}});
    ok("create_room", {{"at", {2000, 3000}}, {"base", 500}, {"name", "居間"}});
    ok("create_room", {{"at", {7000, 3000}}, {"base", 500}, {"name", "寝室"}});
  }
  void upstairs() {
    ok("create_wall", {{"points", {{0, 0}, {4550, 0}, {4550, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 3300}});
    ok("create_room", {{"at", {2000, 1800}}, {"base", 3300}, {"name", "子供室"}});
  }
};

std::string text(const std::vector<PermitCheck>& rows) {
  std::string out;
  for (const PermitCheck& c : rows) {
    out += c.item + "|" + c.state + "|" + c.details + "|" + (c.attention ? "!" : "-") + "|";
    for (const auto& id : c.targets) out += id + ",";
    out += "\n";
  }
  return out;
}

// Every stage's rows (as made, and in the reader's words) and marks as worked out afresh on a copy.
void expectSameAsAfresh(const Document& document) {
  const Document fresh = document;
  for (int stage = 1; stage <= 12; ++stage) {
    EXPECT_EQ(text(permitStageRows(document, stage)), text(permitStageRows(fresh, stage))) << "stage " << stage;
    EXPECT_EQ(text(permitChecks(document, stage)), text(permitChecks(fresh, stage))) << "stage " << stage;
    EXPECT_EQ(permitConfirmation(document, stage).state, permitConfirmation(fresh, stage).state) << "stage " << stage;
  }
  EXPECT_EQ(areaTable(document).rows.size(), areaTable(fresh).rows.size());
  EXPECT_EQ(openingSchedule(document).rows.size(), openingSchedule(fresh).rows.size());
}

}  // namespace

TEST_F(KeptPermitRows, MadeOnceWhileTheDocumentIsTheSame) {
  house();
  const Document& d = m.document();
  int made = 0, marksMade = 0;
  const auto count = [&] { return d.kept<int>("test_count", [&] { return ++made; }); };
  const auto countMarks = [&] { return d.kept<int>("test_marks", [&] { return ++marksMade; }, true); };
  EXPECT_EQ(count(), 1);
  EXPECT_EQ(count(), 1);
  EXPECT_EQ(countMarks(), 1);
  // A change of the model: made again.
  ok("create_wall", {{"points", {{0, 3640}, {4550, 3640}}}, {"thickness", 120}, {"height", 2800}, {"base", 500}});
  EXPECT_EQ(count(), 2);
  EXPECT_EQ(count(), 2);
  // A mark: kept for what does not read the marks, made again for what does.
  EXPECT_EQ(countMarks(), 2);
  ASSERT_TRUE(m.setPermitConfirmation(3, true));
  EXPECT_EQ(count(), 2);
  EXPECT_EQ(countMarks(), 3);
  // Undo (the mark), then undo (the wall): the wall's undo is a change of the model.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(count(), 2);
  EXPECT_EQ(countMarks(), 4);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(count(), 3);
  // Another setting (the project outline) through the modeler: made again.
  ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  EXPECT_EQ(count(), 4);
  // A copy starts without them, and its settings written directly are a change too.
  Document copy = d;
  int copyMade = 0;
  const auto countCopy = [&] { return copy.kept<int>("test_count", [&] { return ++copyMade; }); };
  EXPECT_EQ(countCopy(), 1);
  EXPECT_EQ(countCopy(), 1);
  copy.settings().projectOutline = R"({"main_use":"長屋"})";
  EXPECT_EQ(countCopy(), 2);
  EXPECT_EQ(count(), 4);  // the original's own are as they were
}

TEST_F(KeptPermitRows, RowsAreTheSameAsWorkedOutAfresh) {
  house();
  expectSameAsAfresh(m.document());
  // The model changes: the rows follow.
  const std::string stage3 = text(permitChecks(m.document(), 3));
  upstairs();
  EXPECT_NE(text(permitChecks(m.document(), 3)), stage3);
  expectSameAsAfresh(m.document());
  // A mark at stage 3: 確認済み; stage 12 counts it; a change of the model makes it 要再確認.
  ASSERT_TRUE(m.setPermitConfirmation(3, true));
  EXPECT_EQ(permitConfirmation(m.document(), 3).state, "確認済み");
  const auto human = [&] {
    for (const PermitCheck& c : permitChecks(m.document(), 12))
      if (c.item == "人の確認") return c.details;
    return std::string();
  };
  EXPECT_NE(human().find("人が確認した印のある工程 1。"), std::string::npos) << human();
  expectSameAsAfresh(m.document());
  ok("create_wall", {{"points", {{2275, 0}, {2275, 3640}}}, {"thickness", 120}, {"height", 2700}, {"base", 3300}});  // 2 regions upstairs
  EXPECT_EQ(permitConfirmation(m.document(), 3).state, "要再確認");
  EXPECT_NE(human().find("要再確認（確認の後にモデルが変わった）：3"), std::string::npos) << human();
  expectSameAsAfresh(m.document());
  // Undo the wall: 確認済み again; undo the mark: 未確認.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(permitConfirmation(m.document(), 3).state, "確認済み");
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(permitConfirmation(m.document(), 3).state, "未確認");
  EXPECT_NE(human().find("人が確認した印のある工程 0。"), std::string::npos) << human();
  expectSameAsAfresh(m.document());
}
