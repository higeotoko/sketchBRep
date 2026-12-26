// Lane region2, the second of the name (docs/lanes/region2.md 2 本目): the gaps lane region1 left in the national region values.
// 北海道's towns have their Z and V0 (the 郡 read from 北海道庁's list), and the 特定行政庁's 垂直積雪量・多雪区域・凍結深度 are read for
// 1,417 municipalities: one value, a value by area the person picks, or what has to be given first (never a guess).
#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/RegionValues.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Region2b : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  void site() {
    const std::string s = ok("create_polygon", {{"points", {{0, 0, 0}, {12000, 0, 0}, {12000, 10000, 0}, {0, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
  }
  void address(const std::string& a) { ok("set_project_outline", {{"items", {{"address", a}}}}); }
  json item(const std::string& key) {
    for (const auto& c : ok("site_region").value("candidates", json::array()))
      if (c.value("key", std::string()) == key) return c;
    return json();
  }
};
const doc::MunicipalValue* value(const char* code, const char* key) {
  const doc::Municipality* m = doc::municipalityByCode(code);
  if (!m || !m->values.count(key)) return nullptr;
  return &m->values.at(key);
}
}  // namespace

// The table's rows by kind: every town of 北海道 has Z and V0; the six villages of the 北方領土 stay 未確認 for V0. Each row
// names a source of the table that was read.
TEST(Region2bTable, TheCountsAndEverySource) {
  std::map<std::string, int> n;
  for (const doc::Municipality& m : doc::municipalities())
    for (const auto& [key, v] : m.values) {
      ++n[key + (!v.unverified.empty() ? ":unverified" : v.none ? ":none" : !v.needs.empty() ? ":needs" : !v.parts.empty() ? ":split" : ":value")];
      const doc::MunicipalSource s = doc::municipalSource(v.sourceKey);
      EXPECT_FALSE(s.source.title.empty()) << m.name << " " << key;
      EXPECT_EQ(s.source.url.rfind("http", 0), 0u) << m.name << " " << key;
      EXPECT_FALSE(s.source.checkedOn.empty()) << m.name << " " << key;
      EXPECT_FALSE(s.verificationText.empty()) << m.name << " " << key;
      if (key == "snow" && v.value) EXPECT_TRUE(*v.value >= 0.1 && *v.value <= 4.0) << m.name << " " << *v.value;  // metres
    }
  EXPECT_EQ(doc::municipalities().size(), 1747u);
  EXPECT_EQ(n["seismic_z:value"], 1736);
  EXPECT_EQ(n["seismic_z:split"], 5);
  EXPECT_EQ(n["seismic_z:unverified"], 0);
  EXPECT_EQ(n["wind_v0:value"], 1670);  // lane lawaudit1: 八雲町 is one value (山越郡 and 爾志郡, both 36)
  EXPECT_EQ(n["wind_v0:split"], 71);
  EXPECT_EQ(n["wind_v0:unverified"], 6);
  EXPECT_EQ(n["snow:value"], 838);
  EXPECT_EQ(n["snow:split"], 130);
  EXPECT_EQ(n["snow:needs"], 596);
  EXPECT_EQ(n["frost:none"], 153);
  EXPECT_EQ(n["frost:needs"], 74);
}

// Values as the notices and the authorities' pages give them, one of each kind of place.
TEST(Region2bTable, RowsAsTheirPagesGiveThem) {
  const auto is = [](const char* code, const char* key, double want) {
    const doc::MunicipalValue* v = value(code, key);
    ASSERT_TRUE(v && v->value) << code << " " << key;
    EXPECT_NEAR(*v->value, want, 1e-9) << code << " " << key;
  };
  is("01303", "seismic_z", 0.9);  // 当別町: 石狩郡, 告示1793号 (2)
  is("01303", "wind_v0", 32);     // 石狩郡, 告示1454号 (2)
  is("01395", "wind_v0", 34);     // ニセコ町: 虻田郡 (3)
  is("01362", "wind_v0", 36);     // 上ノ国町: 檜山郡 (4)
  is("01511", "seismic_z", 0.8);  // 猿払村: 宗谷郡 (3)
  is("01631", "seismic_z", 1.0);  // 音更町: 河東郡 is in no list, (1)
  is("01395", "snow", 2.30);
  is("13210", "snow", 0.30);  // 小金井市 (東京都細則 第32条)
  is("13207", "snow", 0.35);  // 昭島市
  is("14382", "snow", 0.45);  // 箱根町
  is("21604", "snow", 3.8);   // 白川村
  is("02321", "snow", 1.2);   // 鰺ヶ沢町 (青森県: the table's 2004 town)
  is("40130", "snow", 0.20);  // 福岡市
  is("12204", "snow", 0.30);  // 船橋市 (千葉県の取扱基準集: every 特定行政庁 30 cm)
  is("40231", "snow", 0.22);  // 那珂川市 (那珂川町 in the table)
  is("18206", "snow", 3.0);   // 勝山市
}

// 札幌近くの当別町: the values are candidates now, and 多雪区域 is said with the snow (1.4 m).
TEST_F(Region2b, AHokkaidoTownHasItsValues) {
  site();
  address("北海道石狩郡当別町架空1番");
  EXPECT_DOUBLE_EQ(item("seismic_z").value("value", 0.0), 0.9);
  EXPECT_EQ(item("seismic_z").value("state", std::string()), "候補");
  const json snow = item("snow");
  EXPECT_DOUBLE_EQ(snow.value("value", 0.0), 1.4) << snow.dump();
  EXPECT_EQ(snow.value("heavy_snow", json()), json(true)) << snow.dump();
  EXPECT_NE(snow.value("text", std::string()).find("多雪区域"), std::string::npos) << snow.dump();
  ok("set_site_region", {{"accept", "all"}});
  EXPECT_DOUBLE_EQ(doc::siteWind(m.document()).v0, 32);
  EXPECT_DOUBLE_EQ(doc::siteSnow(m.document()).depthM, 1.4);
}

// By area the person picks (唐津市), by the site's height (熊本市 and 広島県's towns): stopped at what is needed.
TEST_F(Region2b, AreaAndHeightStopAtWhatIsNeeded) {
  site();
  address("佐賀県唐津市架空1番");
  json snow = item("snow");
  EXPECT_EQ(snow.value("state", std::string()), "区域が要る") << snow.dump();
  EXPECT_TRUE(snow["value"].is_null());
  EXPECT_FALSE(run("set_site_region", {{"accept", {"snow"}}}).value("ok", true));
  ok("set_site_region", {{"former", {{"snow", "旧七山村"}}}});
  EXPECT_DOUBLE_EQ(item("snow").value("value", 0.0), 0.30);
  EXPECT_EQ(item("snow").value("text", std::string()).find("旧旧"), std::string::npos);
  for (const char* a : {"熊本県熊本市中央区架空1番", "広島県三次市架空1番", "広島県広島市安佐南区架空1番"}) {
    address(a);
    snow = item("snow");
    EXPECT_EQ(snow.value("state", std::string()), "入力が要る") << a << snow.dump();
    EXPECT_FALSE(snow.value("needs", json::array()).empty()) << a;
    EXPECT_FALSE(run("set_site_region", {{"accept", {"snow"}}}).value("ok", true)) << a;
  }
  address("広島県三次市架空1番");
  EXPECT_EQ(item("snow").value("heavy_snow", json()), json(false));  // 県管内に多雪区域の指定は無い
}

// An area picked for one town is not another town's of the same words (「ほかの区域」).
TEST_F(Region2b, AnAreaPickedStaysWithItsMunicipality) {
  site();
  address("佐賀県唐津市架空1番");
  ok("set_site_region", {{"former", {{"snow", "ほかの区域"}}}});
  EXPECT_DOUBLE_EQ(item("snow").value("value", 0.0), 0.20);
  address("佐賀県小城市架空1番");
  EXPECT_EQ(item("snow").value("state", std::string()), "区域が要る");
}

// 泊村: the one an address names is 後志's (古宇郡), not the 北方領土's of the same name.
TEST(Region2bTable, TomariIsOne) {
  const doc::Municipality* m = doc::municipalityOfAddress("北海道古宇郡泊村大字架空1番");
  ASSERT_TRUE(m);
  EXPECT_EQ(m->code, "01403");
}

// A value confirmed for one municipality is not used once the site is in another.
TEST_F(Region2b, AConfirmedValueStaysWithItsMunicipality) {
  site();
  address("北海道虻田郡ニセコ町架空1番");
  ok("set_site_region", {{"accept", {"snow", "wind_v0"}}});
  EXPECT_DOUBLE_EQ(doc::siteSnow(m.document()).depthM, 2.3);
  address("佐賀県鹿島市架空1番");
  EXPECT_DOUBLE_EQ(doc::siteSnow(m.document()).depthM, 0.0);
  EXPECT_DOUBLE_EQ(doc::siteWind(m.document()).v0, 0.0);
  EXPECT_EQ(item("snow").value("state", std::string()), "候補");
  EXPECT_DOUBLE_EQ(item("snow").value("value", 0.0), 0.20);
  address("北海道虻田郡ニセコ町架空1番");
  EXPECT_DOUBLE_EQ(doc::siteSnow(m.document()).depthM, 2.3);
}
