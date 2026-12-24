// Lane timber2 (docs/lanes/timber2.md): the rows of 告示1452号・1024号 that were missing (Ft, 枠組壁工法, 化粧ばり柱, めりこみ), and the
// rows that could not be read in the primary source, which must hold no value.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Modeler.h"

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

TEST(Timber2, BearingHasOnlyTheRowsThatWereRead) {
  std::set<std::string> ids;
  for (const auto& r : bearingStrengthRows()) {
    ids.insert(r.id);
    EXPECT_GT(r.fcv, 0.0) << r.id;
    expectSource(r.source, r.id);
  }
  // 製材・無等級材 (第三 第一号イ 表一) could not be read: no row stands in for it.
  EXPECT_EQ(ids, (std::set<std::string>{"bearing/glulam/kaba", "bearing/glulam/matsu", "bearing/glulam/hinoki", "bearing/glulam/sugi",
                                        "bearing/frame/js3", "bearing/frame/js_a", "bearing/frame/js_t"}));
  EXPECT_DOUBLE_EQ(bearingStrengthRows()[0].fcv, 10.8);
  EXPECT_DOUBLE_EQ(bearingStrengthRows()[3].fcv, 6.0);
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

TEST(Timber2, WhatCouldNotBeReadIsNamedAndHoldsNoValue) {
  std::string all;
  for (const auto& u : unreadTimberRows()) {
    EXPECT_FALSE(u.where.empty() || u.what.empty() || u.why.empty());
    all += u.where + u.what + "\n";
  }
  for (const char* word : {"製材・無等級材のめりこみ", "せん断の基準強度 Fs", "B種構造用単板積層材", "表九・表十"})
    EXPECT_NE(all.find(word), std::string::npos) << word;
  for (const auto& r : timberStrengthRows())
    if (r.kind == "単板積層材") {
      EXPECT_EQ(r.fs, 0.0) << r.id;
      EXPECT_EQ(r.id.rfind("lvl/a/", 0), 0u) << r.id;  // A種 only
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
  EXPECT_EQ(r.at("bearing").size(), 7u);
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
