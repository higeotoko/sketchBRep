// Lane snow2 (docs/lanes/snow2.md): the 垂直積雪量 of 147 municipalities lane region2 left without one, each from the text of its
// own 細則 or 告示 (read 2026-12-24). A place whose rule is by height or by 区域 keeps the rule, not one rounded value.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionValues.h"

using namespace sbr;
using nlohmann::json;

namespace {
const doc::MunicipalValue* snow(const std::string& code) {
  const doc::Municipality* m = doc::municipalityByCode(code);
  if (!m || !m->values.count("snow")) return nullptr;
  return &m->values.at("snow");
}
struct Snow2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json at(const std::string& address) {
    run("set_project_outline", {{"items", {{"address", address}}}});
    for (const auto& c : run("site_region").value("result", json::object()).value("candidates", json::array()))
      if (c.value("key", std::string()) == "snow") return c;
    return json();
  }
  void SetUp() override {
    const json s = run("create_polygon", {{"points", {{0, 0, 0}, {12000, 0, 0}, {12000, 10000, 0}, {0, 10000, 0}}}});
    run("set_site_boundary", {{"outline", s.at("result").at("id")}, {"source", "確認用"}});
  }
};
}  // namespace

TEST(Snow2Table, OneValueAsTheRuleGivesIt) {
  const std::pair<const char*, double> want[] = {
      {"04203", 0.40}, {"09202", 0.30}, {"09203", 0.30}, {"09205", 0.40}, {"21213", 0.30}, {"23206", 0.30}, {"25207", 0.30},
      {"27206", 0.29}, {"27232", 0.29}, {"27211", 0.29}, {"27205", 0.29}, {"27207", 0.29}, {"28205", 0.30}, {"28229", 0.30},
      {"28217", 0.30}, {"28219", 0.40}, {"28216", 0.30},
      {"04202", 0.40}, {"02202", 1.30}, {"11203", 0.30}, {"11215", 0.32}, {"13101", 0.30}, {"13123", 0.30}, {"14401", 0.40},
      {"27209", 0.21}, {"27212", 0.29}, {"34202", 0.25}, {"40202", 0.19}};
  for (const auto& [code, v] : want) {
    const doc::MunicipalValue* s = snow(code);
    ASSERT_TRUE(s && s->value) << code;
    EXPECT_NEAR(*s->value, v, 1e-9) << code;
  }
}

// What the sources of this lane say of themselves: read this day, and recorded in this lane's file.
TEST(Snow2Table, EveryRowHasItsArticleAndDay) {
  int rows = 0;
  for (const doc::Municipality& m : doc::municipalities()) {
    const auto it = m.values.find("snow");
    if (it == m.values.end()) continue;
    const doc::MunicipalSource s = doc::municipalSource(it->second.sourceKey);
    if (s.source.checkedOn != "2026-12-24") continue;
    ++rows;
    const bool named = s.source.title.find("条") != std::string::npos || s.source.title.find("告示") != std::string::npos ||
                       s.source.title.find("細則") != std::string::npos;
    EXPECT_TRUE(named) << m.name << " " << s.source.title;
    if (!it->second.needs.empty()) EXPECT_FALSE(it->second.note.empty()) << m.name;
  }
  EXPECT_EQ(rows, 147);
}

// Every row keeps the source it was read from: 大田区's name for its source is not 太田市's.
TEST(Snow2Table, TheSourceIsOfTheSameTown) {
  const std::pair<const char*, const char*> want[] = {{"13111", "大田区"}, {"10205", "太田市"}, {"34202", "呉市"}, {"41201", "佐賀市"}};
  for (const auto& [code, town] : want) {
    const doc::MunicipalValue* s = snow(code);
    ASSERT_TRUE(s) << town;
    EXPECT_NE(doc::municipalSource(s->sourceKey).source.title.find(town), std::string::npos) << town;
  }
}

// Read, but not a value the table can hold, or not read in the rule's own text: no row (docs/lanes/snow2.md).
TEST(Snow2Table, WhatWasNotReadHasNoRow) {
  for (const char* code : {"11227", "13212", "23201", "27203", "28206", "46222", "47201", "39201", "10203"})
    EXPECT_EQ(snow(code), nullptr) << code;
}

TEST_F(Snow2, ByHeightAndSeaItSaysTheRuleAndGivesNoValue) {
  const std::pair<const char*, const char*> want[] = {
      {"岩手県盛岡市架空1番", "0.0015×標高＋0.58"},         {"島根県松江市架空1番", "(標高－22)×0.0036＋0.74"},
      {"大分県臼杵市架空1番", "0.0003×標高－0.05×海率＋0.10"}, {"滋賀県長浜市架空1番", "0.0052×標高＋0.99"},
      {"岡山県津山市架空1番", "(標高－424)×0.0036＋2.11"},  {"滋賀県東近江市架空1番", "別図"},
      {"埼玉県熊谷市架空1番", "30 cm を超える時は、その値"}, {"愛媛県松山市架空1番", "(標高－23)×0.0014＋0.3"},
      {"奈良県奈良市架空1番", "660 m を超える区域 0.8 m"}, {"新潟県柏崎市架空1番", "谷根"}};
  for (const auto& [address, rule] : want) {
    const json s = at(address);
    EXPECT_EQ(s.value("state", std::string()), "入力が要る") << address << s.dump();
    EXPECT_TRUE(s["value"].is_null()) << address;
    EXPECT_NE(s.value("text", std::string()).find(rule), std::string::npos) << s.dump();
    EXPECT_FALSE(run("set_site_region", {{"accept", {"snow"}}}).value("ok", true)) << address;
  }
}

TEST_F(Snow2, ByAreaThePersonPicks) {
  json s = at("三重県松阪市架空1番");
  EXPECT_EQ(s.value("state", std::string()), "区域が要る") << s.dump();
  EXPECT_TRUE(run("set_site_region", {{"former", {{"snow", "飯南地域"}}}}).value("ok", false));
  EXPECT_DOUBLE_EQ(at("三重県松阪市架空1番").value("value", 0.0), 0.35);
  at("新潟県長岡市架空1番");
  EXPECT_TRUE(run("set_site_region", {{"former", {{"snow", "山古志地域"}}}}).value("ok", false));
  s = at("新潟県長岡市架空1番");
  EXPECT_DOUBLE_EQ(s.value("value", 0.0), 4.0) << s.dump();
  EXPECT_EQ(s.value("heavy_snow", json()), json(true)) << s.dump();
}
