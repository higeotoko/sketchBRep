// Lane refcompare5 (docs/lanes/refcompare5.md): the ます' sizes, depths and 管底 on the 外構図 and what the pipes fall by them; the
// 建具's material, finish, hardware and insect screen from the command to the 姿図 and the 建具表; the 特記仕様書's new items; the
// 仕上げ表's row for the earth floor of a part of a room. A small house, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/WorkSetWords.h"

using namespace sbr;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
std::string cells(const draw::Table& t) {
  std::string out;
  for (const auto& r : t.rows) {
    for (const auto& c : r) out += c + "|";
    out += "\n";
  }
  return out;
}

struct RefCompare5C : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  std::string hall;
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_wall", {{"points", {{4550, 0}, {4550, 3640}}}, {"type", "interior_board"}, {"height", 2700}});
    for (const int x : {900, 2900})
      ok("place_openings", {{"at", {x, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 1200}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
    ok("place_openings", {{"at", {4550, 1820, 1000}}, {"width", 750}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "swing_single"}, {"hinge", "right"}, {"swing", "in"}}}});
    hall = ok("create_room", {{"at", {2000, 1800}}, {"name", "ホール"}})["id"];
    ok("create_room", {{"at", {5500, 1800}}, {"name", "納戸"}});
    ok("set_room_finish", {{"id", hall}, {"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}});
  }
  std::string markOf(bool inner) {
    for (const auto& r : doc::openingSchedule(m.document()).rows)
      if (r.inner == inner) return r.mark;
    return {};
  }
};
}  // namespace

TEST_F(RefCompare5C, ASlopeIsReadOnlyWhenItIsOne) {
  EXPECT_NEAR(doc::drainageSlope("1/100").value_or(0), 0.01, 1e-12);
  EXPECT_NEAR(doc::drainageSlope("i=1／50").value_or(0), 0.02, 1e-12);
  EXPECT_NEAR(doc::drainageSlope("2%").value_or(0), 0.02, 1e-12);
  for (const char* words : {"", "図による", "1/", "1/0", "100"}) EXPECT_FALSE(doc::drainageSlope(words)) << words;
}

// Given ones are kept and give the fall; nothing new is written for a file without them.
TEST_F(RefCompare5C, ThePipesFallByTheTwoInverts) {
  const json old = {{"points", {{{"kind", "sewage_basin"}, {"at", {0, 0}}, {"name", "No.1"}}}}, {"no_retaining_wall", true}, {"source", "架空の台帳"}};
  const auto kept = doc::normalizeSiteDrainage(old.dump());
  ASSERT_TRUE(kept) << kept.error();
  EXPECT_EQ(json::parse(*kept)["points"][0], (json{{"kind", "sewage_basin"}, {"at", {0.0, 0.0}}, {"name", "No.1"}}));

  const auto drainage = [&](double lower, const std::string& slope) {
    return json{{"points", {{{"kind", "sewage_basin"}, {"at", {0, 0}}, {"name", "No.1"}, {"size", "φ150"}, {"depth_mm", 450}, {"invert_mm", -400}, {"cover", "樹脂"}},
                            {{"kind", "public_basin"}, {"at", {6000, 0}}, {"invert_mm", lower}}}},
                {"routes", {{{"kind", "sewage"}, {"points", {{0, 0}, {3000, 0}, {6000, 0}}}, {"pipe", "VUφ100"}, {"slope", slope}}}},
                {"no_retaining_wall", true}, {"source", "架空の台帳"}};
  };
  ok("set_site_drainage", drainage(-460, "1/100"));
  auto falls = doc::drainageFalls(doc::siteDrainageOf(m.document()));
  ASSERT_EQ(falls.size(), 1u);
  EXPECT_EQ(falls[0].slope(), "1/100");
  EXPECT_FALSE(falls[0].differs() || falls[0].uphill());
  auto tables = doc::exteriorDrainageTables(m.document());
  ASSERT_EQ(tables.size(), 2u);
  // (lane exterior3: where it is after its kind, its 天端 before its 管底)
  EXPECT_TRUE(has(cells(tables[0]), "汚 No.1|汚水ます|") && has(cells(tables[0]), "|φ150|450|未入力|-0.400|樹脂|")) << cells(tables[0]);
  EXPECT_TRUE(has(cells(tables[0]), "公1|公共ます|") && has(cells(tables[0]), "|未入力|未入力|未入力|-0.460|未入力|")) << cells(tables[0]);
  EXPECT_FALSE(has(cells(tables[1]), "要確認"));

  ok("set_site_drainage", drainage(-520, "1/100"));  // 120 mm where the slope gives 60
  EXPECT_TRUE(has(cells(doc::exteriorDrainageTables(m.document())[1]), "入力した勾配と合わない"));
  ok("set_site_drainage", drainage(-300, "図による"));
  EXPECT_TRUE(has(cells(doc::exteriorDrainageTables(m.document())[1]), "逆勾配"));
  json wrong = drainage(-460, "1/100");
  wrong["points"][0]["depth_mm"] = 0;
  EXPECT_FALSE(run("set_site_drainage", wrong).value("ok", true));
}

// By mark, all its openings in one undo; what is not given is said; it goes with a copied opening and away with a deleted one.
TEST_F(RefCompare5C, TheJoinerySpecificationIsOfItsOpenings) {
  house();
  const std::string outer = markOf(false), inner = markOf(true);
  ASSERT_FALSE(outer.empty() || inner.empty());
  EXPECT_EQ(doc::joinerySpecs(m.document()).at(outer).line(), "未入力");
  const int undo = m.history().undoCount();
  EXPECT_EQ(ok("set_joinery_spec", {{"marks", {outer}}, {"material", "アルミ樹脂複合"}, {"screen", "yes"}})["openings"], 2);
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  EXPECT_EQ(doc::joinerySpecs(m.document()).at(outer).line(), "材質 アルミ樹脂複合／網戸 あり（未入力：仕上げ・色・金物）");
  const auto innerOpen = doc::joinerySpecs(m.document()).at(inner).open;
  EXPECT_EQ(std::count(innerOpen.begin(), innerOpen.end(), "網戸"), 0);  // none asked of a door inside

  // One of the two differently: both are said.
  std::string host, id;
  for (const auto& r : doc::openingSchedule(m.document()).rows)
    if (r.mark == outer) host = r.host, id = r.openingId;
  ok("set_joinery_spec", {{"openings", {id}}, {"host", host}, {"material", "木製"}});
  EXPECT_TRUE(has(doc::joinerySpecs(m.document()).at(outer).line(), "（1 か所）"));
  int told = 0;
  const json schedule = ok("opening_schedule");
  for (const auto& o : schedule["openings"]) told += o.contains("joinery");
  EXPECT_EQ(told, 2);
  EXPECT_TRUE(has(ok("list_openings").dump(), "\"joinery\""));

  const auto rows = [&] {
    int n = 0;
    for (const auto& r : doc::openingSchedule(m.document()).rows) n += !r.material.empty();
    return n;
  };
  std::size_t index = 0;
  for (const auto& r : doc::openingSchedule(m.document()).rows)
    if (r.openingId == id && r.host == host) index = r.index;
  ASSERT_TRUE(m.removeOpenings(host, {index}));
  EXPECT_EQ(rows(), 1);
  EXPECT_FALSE(has(m.document().find(host)->attributes.at("opening_joinery"), id));
  m.undo();
  EXPECT_EQ(rows(), 2);

  ok("set_joinery_spec", {{"marks", {outer}}, {"material", ""}, {"screen", ""}});
  EXPECT_EQ(m.document().find(host)->attributes.count("opening_joinery"), 0u);
  EXPECT_FALSE(run("set_joinery_spec", {{"marks", {"ZZ9"}}, {"material", "木製"}}).value("ok", true));
  EXPECT_FALSE(run("set_joinery_spec", {{"marks", {outer}}}).value("ok", true));
}

// Lane exterior3: a basin with nothing but its place has its row too: where it is to be set out, the rest 未入力 (before: no table).
TEST_F(RefCompare5C, BasinsWithNothingGivenSayWhereTheyAre) {
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {1000, -1000}}, {"name", "No.1"}}}}, {"no_retaining_wall", true}, {"source", "架空の台帳"}});
  ASSERT_EQ(doc::exteriorDrainageTables(m.document()).size(), 1u);
  EXPECT_TRUE(has(cells(doc::exteriorDrainageTables(m.document())[0]), "|未入力|未入力|未入力|未入力|未入力|"));
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {1000, -1000}}, {"name", "No.1"}, {"size", "300角"}}}}, {"no_retaining_wall", true}, {"source", "架空の台帳"}});
  EXPECT_EQ(doc::exteriorDrainageTables(m.document()).size(), 1u);
}

// On the construction set only.
TEST_F(RefCompare5C, TheConstructionSheetsHaveThem) {
  house();
  const std::string inner = markOf(true);
  ok("set_joinery_spec", {{"marks", {inner}}, {"material", "木製フラッシュ"}, {"hardware", "レバーハンドル"}});
  ok("set_spec_inputs", {{"items", {{"submittals", "工程表と施工図"}, {"tile", "玄関の土間"}}}});
  const auto words = [&](const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    std::string out;
    if (made)
      for (const auto& s : made->sheets)
        for (const auto& i : s.items)
          if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    return out;
  };
  const std::string work = words("construction"), submit = words("submit");
  EXPECT_TRUE(has(work, "レバーハンドル"));  // lane plainplan1: in the 金物 row of the 建具表 (a cell of its own)
  EXPECT_TRUE(has(work, "工程表と施工図"));
  EXPECT_FALSE(has(work, "モデルに入れる所が無い"));
  EXPECT_FALSE(has(submit, "レバーハンドル"));
}

// The earth floor of a part of a room: its own row, its finish changed without making anything again.
TEST_F(RefCompare5C, TheEarthFloorHasItsRowOnTheFinishTable) {
  house();
  ok("make_earth_floor", {{"room", hall}, {"outline", {{100, 100}, {1700, 100}, {1700, 1700}, {100, 1700}}}, {"floor_offset", -180}});
  const auto table = [&] {
    draw::Table t;
    t.headers = {"室名", "階", "用途", "床", "床の下地", "壁", "天井", "天井高"};
    for (const auto& r : doc::roomSchedule(m.document()).rows) t.rows.push_back({r.name, r.level, "―", r.floor, "合板", r.wall, r.ceiling, "2400"});
    doc::roomFinishForWork(m.document(), t);
    return cells(t);
  };
  EXPECT_TRUE(has(table(), "ホール（土間）|1FL|土間|未入力（FL-180）|土間コンクリート 厚 150|同上|同上|2580|")) << table();
  EXPECT_TRUE(has(table(), "FF1 フローリング|")) << table();
  const int undo = m.history().undoCount();
  ok("make_earth_floor", {{"room", hall}, {"finish", "磁器質タイル"}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  EXPECT_TRUE(has(table(), "|磁器質タイル（FL-180）|")) << table();
  const auto shape = doc::earthFloorOf(m.document(), *m.document().find(hall));
  ASSERT_TRUE(shape);
  EXPECT_FALSE(shape->whole);
  EXPECT_FALSE(run("make_earth_floor", {{"room", hall}, {"floor_offset", -180}, {"finish", "磁器質タイル"}}).value("ok", true));  // the whole room's is its 床
}
