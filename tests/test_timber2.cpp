// Lane timber2 (docs/lanes/timber2.md): the rows of 告示1452号・1024号 that were missing (Ft, 枠組壁工法, 化粧ばり柱, めりこみ), and the
// rows that could not be read in the primary source, which must hold no value.
#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SillCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
const TimberStrengthRow* find(const std::vector<TimberStrengthRow>& rows, const std::string& id) {
  for (const auto& r : rows)
    if (r.id == id) return &r;
  return nullptr;
}
void expectSource(const std::string& source, const std::string& id) {
  EXPECT_NE(source.find("告示第"), std::string::npos) << id;
  EXPECT_NE(source.find("号"), std::string::npos) << id;
  EXPECT_NE(source.find("https://www.mlit.go.jp/"), std::string::npos) << id;
  EXPECT_NE(source.find("2026-12-"), std::string::npos) << id;
}
}  // namespace

TEST(Timber2, EveryRowOf1452HasItsFtAndWhereItWasRead) {
  int n = 0;
  for (const auto& r : timberStrengthRows()) {
    if (!r.source.empty() || r.kind == "集成材") continue;
    ++n;
    EXPECT_GT(r.ft, 0.0) << r.id;
    EXPECT_LT(r.ft, r.fb) << r.id;
    expectSource(timberStrengthSource(r), r.id);
  }
  EXPECT_EQ(n, 54 + 49 + 6);  // 第一号, 第二号, 第五号
  EXPECT_DOUBLE_EQ(timberStrengthRow("visual/sugi/ko1")->ft, 16.2);
  EXPECT_DOUBLE_EQ(timberStrengthRow("visual/ezomatsu_todomatsu/otsu3")->ft, 5.4);
  EXPECT_DOUBLE_EQ(timberStrengthRow("machine/beimatsu/E110")->ft, 18.6);
  EXPECT_DOUBLE_EQ(timberStrengthRow("machine/hinoki/E50")->ft, 8.4);
  EXPECT_DOUBLE_EQ(timberStrengthRow("machine/sugi/E70")->ft, 17.4);
  EXPECT_DOUBLE_EQ(timberStrengthRow("ungraded/hinoki")->ft, 16.2);
  EXPECT_DOUBLE_EQ(timberStrengthRow("ungraded/kashi")->ft, 24.0);
}

TEST(Timber2, FrameRowsFollowTheTableAsAmendedIn2026) {
  const auto& rows = frameTimberRows();
  EXPECT_EQ(rows.size(), 11u * 8u + 17u);
  std::set<std::string> ids;
  for (const auto& r : rows) {
    EXPECT_TRUE(ids.insert(r.id).second) << r.id;
    EXPECT_GT(r.fc, 0.0) << r.id;
    EXPECT_GT(r.ft, 0.0) << r.id;
    EXPECT_GT(r.fb, 0.0) << r.id;
    expectSource(r.source, r.id);
    EXPECT_EQ(timberStrengthRow(r.id), nullptr) << r.id;  // not to be chosen for a beam: the check knows no 寸法型式 factor
  }
  const auto* spf = find(rows, "frame/spf/ko2");
  ASSERT_TRUE(spf);
  EXPECT_DOUBLE_EQ(spf->fc, 17.4);
  EXPECT_DOUBLE_EQ(spf->ft, 11.4);
  EXPECT_DOUBLE_EQ(spf->fb, 21.6);
  EXPECT_DOUBLE_EQ(spf->fs, 1.8);
  const auto* jsA = find(rows, "frame/js_a/ko_select");  // added by 令和8年告示第336号
  ASSERT_TRUE(jsA);
  EXPECT_DOUBLE_EQ(jsA->ft, 11.6);
  EXPECT_NE(jsA->source.find("第336号"), std::string::npos);
  const auto* msr = find(rows, "frame/msr/2100Fb");
  ASSERT_TRUE(msr);
  EXPECT_DOUBLE_EQ(msr->fb, 30.6);
  EXPECT_DOUBLE_EQ(msr->fs, 0.0);  // by the species group, not by the grade
  ASSERT_EQ(frameSizeFactors().size(), 4u);
  EXPECT_DOUBLE_EQ(frameSizeFactors()[2].fb, 0.68);  // 210
  for (const auto& f : frameSizeFactors()) expectSource(f.source, f.sizes);
}

TEST(Timber2, GlulamHasItsNegativeBendingAndTheDecorativeColumns) {
  for (const auto& r : timberStrengthRows()) {
    const bool asymmetric = r.id.rfind("glulam/asym/", 0) == 0;
    EXPECT_EQ(r.fbNegative > 0, asymmetric) << r.id;
    if (asymmetric) EXPECT_LT(r.fbNegative, r.fb) << r.id;
  }
  EXPECT_DOUBLE_EQ(timberStrengthRow("glulam/asym/E110-F315")->fbNegative, 24.0);
  EXPECT_DOUBLE_EQ(timberStrengthRow("glulam/asym/E60-F205")->fbNegative, 16.0);
  const auto& columns = decorativeColumnRows();
  ASSERT_EQ(columns.size(), 6u);
  for (const auto& r : columns) {
    expectSource(r.source, r.id);
    EXPECT_NE(r.source.find("表五"), std::string::npos);
    EXPECT_EQ(timberStrengthRow(r.id), nullptr) << r.id;
  }
  const auto* hinoki = find(columns, "glulam/column/hinoki");
  ASSERT_TRUE(hinoki);
  EXPECT_DOUBLE_EQ(hinoki->fc, 29.4);
  EXPECT_DOUBLE_EQ(hinoki->ft, 25.8);
  EXPECT_DOUBLE_EQ(hinoki->fb, 37.2);
}

TEST(Timber2, BearingHasEveryRowOfTheFourTables) {
  std::set<std::string> ids;
  for (const auto& r : bearingStrengthRows()) {
    ids.insert(r.id);
    EXPECT_GT(r.fcv, 0.0) << r.id;
    expectSource(r.source, r.id);
  }
  // Lane structfig1: 第一号イ 表一 (製材), 第一号ロ 表二 (枠組), 第二号ロ 表一 (集成材等)・表二 (A種 LVL).
  const std::map<std::string, double> want = {
      {"sawn/matsu", 9.0},   {"sawn/hinoki", 7.8},  {"sawn/sugi", 6.0},     {"sawn/kashi", 12.0},  {"sawn/kuri", 10.8},   {"glulam/kaba", 10.8},
      {"glulam/matsu", 9.0}, {"glulam/hinoki", 7.8}, {"glulam/sugi", 6.0},   {"frame/dfir_l", 9.0}, {"frame/hem_tam", 7.8}, {"frame/hem_fir", 6.0},
      {"frame/spf", 6.0},    {"frame/w_cedar", 6.0}, {"frame/syp", 9.0},     {"frame/js1", 7.8},    {"frame/js2", 6.0},    {"frame/js3", 7.8},
      {"frame/js_a", 9.0},   {"frame/js_t", 6.0},    {"lvl/180B", 18.0},     {"lvl/160B", 16.0},    {"lvl/135B", 13.5},    {"lvl/90B", 9.0}};
  EXPECT_EQ(ids.size(), want.size());
  for (const auto& r : bearingStrengthRows()) {
    const auto it = want.find(r.id.substr(std::string("bearing/").size()));
    ASSERT_NE(it, want.end()) << r.id;
    EXPECT_DOUBLE_EQ(r.fcv, it->second) << r.id;
  }
  // The check of the 土台 takes the same values, by each species' own name.
  EXPECT_EQ(bearingStrengthFcv(*timberStrengthRow("ungraded/matsu")), 9.0);
  EXPECT_EQ(bearingStrengthFcv(*timberStrengthRow("ungraded/hinoki")), 7.8);
  EXPECT_EQ(bearingStrengthFcv(*timberStrengthRow("ungraded/sugi")), 6.0);
  EXPECT_EQ(bearingStrengthFcv(*timberStrengthRow("ungraded/kashi")), 12.0);
  EXPECT_EQ(bearingStrengthFcv(*timberStrengthRow("ungraded/kuri")), 10.8);
  ASSERT_EQ(bearingAllowables().size(), 2u);
  const auto& sill = bearingAllowables()[0];
  const auto& other = bearingAllowables()[1];
  EXPECT_DOUBLE_EQ(sill.longSnow, 1.5);
  EXPECT_DOUBLE_EQ(sill.longOther, 1.5);
  EXPECT_DOUBLE_EQ(sill.shortSnow, 2.0);
  EXPECT_DOUBLE_EQ(sill.shortOther, 2.0);
  EXPECT_DOUBLE_EQ(other.longSnow, 1.43);
  EXPECT_DOUBLE_EQ(other.longOther, 1.1);
  EXPECT_DOUBLE_EQ(other.shortSnow, 1.6);
  EXPECT_DOUBLE_EQ(other.shortOther, 2.0);
  for (const auto& r : bearingAllowables()) expectSource(r.source, r.id);
}

// Lane structfig1: ウエスタンラーチ, added after 平成20年: 表五 (31.8), 表八 (3.6 / 3.0), ロ 表一 (9.0).
// Lane structfig1: 表七, by its corners and by what must hold of every row.
TEST(Timber2, TheBKindOfLvlHasBothAxes) {
  int n = 0;
  for (const auto& r : timberStrengthRows()) {
    if (r.id.rfind("lvl/b/", 0) != 0) continue;
    ++n;
    EXPECT_NE(r.source.find("表七"), std::string::npos) << r.id;
    EXPECT_NE(r.source.find("国のサイトの写しではなく"), std::string::npos) << r.id;
    EXPECT_EQ(r.eLow, 0.0) << r.id;  // not read: the person's
    if (const auto at = r.id.find("/weak"); at != std::string::npos) {
      const auto* strong = timberStrengthRow(r.id.substr(0, at) + "/strong");
      ASSERT_TRUE(strong) << r.id;
      EXPECT_LT(r.fc, strong->fc / 4) << r.id;
      EXPECT_LT(r.ft, strong->ft / 4) << r.id;
      EXPECT_LT(r.fb, strong->fb / 4) << r.id;
    }
  }
  EXPECT_EQ(n, 22);
  const auto is = [](const char* id, double fc, double ft, double fb) {
    const auto* r = timberStrengthRow(id);
    ASSERT_TRUE(r) << id;
    EXPECT_DOUBLE_EQ(r->fc, fc) << id;
    EXPECT_DOUBLE_EQ(r->ft, ft) << id;
    EXPECT_DOUBLE_EQ(r->fb, fb) << id;
  };
  is("lvl/b/140E/strong", 21.9, 18.3, 32.2);
  is("lvl/b/120E/strong", 18.7, 15.6, 27.5);
  is("lvl/b/120E/weak", 3.7, 2.5, 4.9);
  is("lvl/b/90E/strong", 14.0, 11.7, 20.6);
  is("lvl/b/30E/weak", 0.9, 0.6, 1.2);
}

TEST(Timber2, WesternLarchIsInItsThreeTables) {
  const std::string larch = "ウエスタンラーチ";
  int n = 0;
  for (const auto& l : laminaSpecies())
    if (l.species.find(larch) != std::string::npos) {
      ++n;
      EXPECT_DOUBLE_EQ(l.fs, 3.6);
      EXPECT_DOUBLE_EQ(l.fsWidth, 3.0);
    }
  for (const auto& r : decorativeColumnRows())
    if (r.species.find(larch) != std::string::npos) {
      ++n;
      EXPECT_DOUBLE_EQ(r.fc, 31.8);
      EXPECT_NE(r.source.find("国のサイトの写しではなく"), std::string::npos);
    }
  for (const auto& r : bearingStrengthRows())
    if (r.species.find(larch) != std::string::npos) {
      ++n;
      EXPECT_DOUBLE_EQ(r.fcv, 9.0);
      EXPECT_NE(r.source.find("国のサイトの写しではなく"), std::string::npos);
    }
  EXPECT_EQ(n, 3);
}

// Lane structfig1: 第一 第一号ロ of the full text: λ ≦ 30, ≦ 100, over; a 105 square of 2,700 with Fc 23.4: 1.1/3 × 23.4 × 0.409 = 3.51.
TEST(Timber2, TheBucklingTableIsTheNotices) {
  EXPECT_DOUBLE_EQ(bucklingFactor(30), 1.0);
  EXPECT_NEAR(bucklingFactor(31), 0.99, 1e-9);
  EXPECT_NEAR(bucklingFactor(100), 0.3, 1e-9);
  EXPECT_NEAR(bucklingFactor(120), 3000.0 / (120 * 120), 1e-9);
  EXPECT_NEAR(1.1 / 3 * 23.4 * bucklingFactor(2700 / (105 / std::sqrt(12.0))), 3.51, 0.005);
  // 135B on a 土台, 長期: 1.5 × 13.5 / 3 = 6.75; 50 kN on 105 × 105: 0.672
  const double fcv = bearingAllowables()[0].longOther * *bearingStrengthFcv(*timberStrengthRow("lvl/a/120E-450FHV"), {}, "135B") / 3;
  EXPECT_NEAR(50000.0 / (105 * 105) / fcv, 0.672, 0.001);
  EXPECT_TRUE(unreadTimberRows().empty());
  // LVL, 105 × 300, 長期: A種 60V-51H with Q 12 kN: 0.433; B種 120E 強軸 with M 6 kN·m: 0.378.
  EXPECT_NEAR(1.5 * 12000 / (105 * 300) / (1.1 * *lvlShearStrength(*timberStrengthRow("lvl/a/120E-450FHV"), "60V-51H") / 3), 0.433, 0.0005);
  EXPECT_NEAR(6e6 / (105 * 300.0 * 300 / 6) / (1.1 * timberStrengthRow("lvl/b/120E/strong")->fb / 3), 0.378, 0.0005);
}

TEST(Timber2, AnLvlRowHoldsNoShearOfItsOwn) {  // it is by the 水平せん断区分
  for (const auto& r : timberStrengthRows())
    if (r.kind == "単板積層材") {
      EXPECT_EQ(r.fs, 0.0) << r.id;
    }
}

TEST(Timber2, TheCommandShowsTheNewTablesAndRefusesThemForABeam) {
  Modeler m;
  api::CommandApi api{m};
  const auto run = [&](const json& call) { return json::parse(api.execute(call.dump())); };
  const json reply = run({{"command", "beam_timber"}, {"args", json::object()}});
  ASSERT_TRUE(reply.value("ok", false));
  const json& r = reply.at("result");
  EXPECT_EQ(r.at("frame_table").size(), 105u);
  EXPECT_EQ(r.at("frame_size_factors").size(), 4u);
  EXPECT_EQ(r.at("decorative_columns").size(), 6u);
  EXPECT_EQ(r.at("bearing").size(), 24u);
  EXPECT_EQ(r.at("bearing_allowable").size(), 2u);
  EXPECT_EQ(r.at("unread").size(), unreadTimberRows().size());
  for (const auto& row : r.at("table")) {
    if (row.at("id") == "visual/sugi/ko1") {
      EXPECT_EQ(row.at("ft"), 16.2);
      EXPECT_NE(row.at("source").get<std::string>().find("第一号"), std::string::npos);
    }
    if (row.at("id") == "glulam/asym/E110-F315") EXPECT_EQ(row.at("fb_negative"), 24.0);
    if (row.at("id") == "glulam/sym/E120-F330") EXPECT_FALSE(row.contains("fb_negative"));
  }
  for (const char* id : {"frame/spf/ko2", "glulam/column/hinoki"})
    EXPECT_FALSE(run({{"command", "set_beam_timber"}, {"args", {{"roles", {{"default", {{"row", id}}}}}}}}).value("ok", true)) << id;
}
