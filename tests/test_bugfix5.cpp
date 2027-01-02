// Lane bugfix5 (docs/lanes/bugfix5.md): a level is a storey's floor by one reading everywhere (floorLevelStorey): a house
// whose levels are named 「1階」「2階」 (or 「1F」「2F」) has the same storeys, area table and sheets as one named 1FL, 2FL.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
// A two-storey box house with its levels named by `one`, `two` (the roof level RFL, the ground GL).
void house(Modeler& m, const std::string& one, const std::string& two) {
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    ASSERT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
  };
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", one}, {"elevation", 500}},
                                {{"name", two}, {"elevation", 3400}}, {{"name", "RFL"}, {"elevation", 6200}}}}});
  for (double base : {500.0, 3400.0})
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", base}});
}

std::string renamed(std::string s, const std::string& one, const std::string& two) {
  for (const auto& [from, to] : {std::pair<std::string, std::string>{one, "1FL"}, {two, "2FL"}})
    for (auto at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
  return s;
}
}  // namespace

TEST(Bugfix5, AFloorIsReadAsTheStoreysAre) {
  for (const char* name : {"1FL", "2FL", "1F", "1階", "１階", "木造架構 1 2FL", "B1FL", "B1F", "地下1階", "RFL", "ロフトFL"})
    EXPECT_TRUE(isFloorLevelName(name)) << name;
  for (const char* name : {"GL", "基礎天端", "軒高", "床", "R階"}) EXPECT_FALSE(isFloorLevelName(name)) << name;
}

TEST(Bugfix5, StoreysNamedByKaiAreTheStoreysNamedByFl) {
  Modeler fl;
  house(fl, "1FL", "2FL");
  const AreaTable want = areaTable(fl.document());
  const auto wantSet = drawingSet(fl.document(), {});
  ASSERT_TRUE(wantSet);
  for (const auto& [one, two] : {std::pair<std::string, std::string>{"1階", "2階"}, {"1F", "2F"}}) {
    SCOPED_TRACE(one);
    Modeler m;
    house(m, one, two);
    // the area table: the same storeys with the same areas
    const AreaTable got = areaTable(m.document());
    ASSERT_EQ(got.rows.size(), want.rows.size());
    for (std::size_t i = 0; i < got.rows.size(); ++i) {
      EXPECT_EQ(renamed(got.rows[i].level, one, two), want.rows[i].level);
      EXPECT_EQ(got.rows[i].regions, want.rows[i].regions);
      EXPECT_NEAR(got.rows[i].enclosedArea, want.rows[i].enclosedArea, 1.0);
    }
    // the sheets: a plan per storey, the same list
    const auto set = drawingSet(m.document(), {});
    ASSERT_TRUE(set);
    std::vector<std::string> names;
    for (const auto& n : set->names) names.push_back(renamed(n, one, two));
    EXPECT_EQ(names, wantSet->names);
    // the section marks the two floors by their names
    bool marked = false;
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      if (set->names[i].find("断面図") == std::string::npos) continue;
      for (const auto& item : set->sheets[i].items) marked = marked || item.text == two;
    }
    EXPECT_TRUE(marked);
  }
}
