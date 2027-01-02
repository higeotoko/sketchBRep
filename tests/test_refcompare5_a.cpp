// Lane refcompare5, part a (docs/lanes/refcompare5.md): a fixture's tap and drain where the person gave them (kept in the
// fixture's own frame), its product as ordered, the 衛生器具表, and the light plan under the construction set's services plan.
// A small house, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct RefCompare5A : testing::Test {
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
  // One room and, in it, a washing machine pan (640 deep) and a toilet, both facing south.
  std::string pan, toilet;
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {3640}}, {"y_spacings", {3640}}});
    ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_room", {{"at", {1800, 1000}}, {"name", "洗面室"}});
    ok("place_fixture", {{"product", "pf-6464"}, {"position", {1000, 3000, 0}}, {"front", {0, -1}}});
    ok("place_fixture", {{"product", "amage-tank"}, {"position", {2600, 3000, 0}}, {"front", {0, -1}}});
    for (const doc::FixtureInfo& f : doc::fixturesIn(m.document())) (f.kind == "toilet" ? toilet : pan) = f.id;
  }
  doc::FixtureDetails details(const std::string& id) {
    for (const doc::FixtureInfo& f : doc::fixturesIn(m.document()))
      if (f.id == id) return doc::fixtureDetails(m.document(), f);
    ADD_FAILURE() << "no fixture";
    return {};
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::string words(const doc::DrawingSet& of, const std::string& name) {
    std::string out;
    for (std::size_t i = 0; i < of.names.size(); ++i)
      if (has(of.names[i], name))
        for (const Item& t : of.sheets[i].items)
          if (t.kind == Item::Kind::Text) out += t.text + "\n";
    return out;
  }
};
}  // namespace

TEST_F(RefCompare5A, TheTapAndTheDrainGoWithTheFixture) {
  house();
  EXPECT_TRUE(details(pan).tap.empty());
  const int undo = m.history().undoCount();
  ok("set_fixture_plumbing", {{"id", pan}, {"hot", "yes"}, {"tap", {{"side_mm", 100}, {"back_mm", 0}, {"height_mm", 1200}}}, {"drain", {{"side_mm", -200}, {"back_mm", 150}}}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  const doc::FixtureInfo before = [&] {
    for (const doc::FixtureInfo& f : doc::fixturesIn(m.document()))
      if (f.id == pan) return f;
    return doc::FixtureInfo{};
  }();
  // facing north to look at it: right is east; its back is 320 north of its centre
  doc::FixtureDetails d = details(pan);
  ASSERT_TRUE(d.tapAt && d.drainAt);
  EXPECT_NEAR(d.tapAt->X(), before.position.X() + 100, 1e-6);
  EXPECT_NEAR(d.tapAt->Y(), before.position.Y() + 320, 1e-6);
  EXPECT_NEAR(d.tapAt->Z(), before.position.Z() + 1200, 1e-6);
  EXPECT_NEAR(d.drainAt->X(), before.position.X() - 200, 1e-6);
  EXPECT_NEAR(d.drainAt->Y(), before.position.Y() + 170, 1e-6);
  // turned to face west: one looks east, right is south, the back east
  ok("change_fixture", {{"id", pan}, {"front", {-1, 0}}});
  d = details(pan);
  EXPECT_NEAR(d.tapAt->X(), before.position.X() + 320, 1e-6);
  EXPECT_NEAR(d.tapAt->Y(), before.position.Y() - 100, 1e-6);
  // turned over: the tap goes to the other side, and is said to be on the left
  ok("change_fixture", {{"id", pan}, {"mirrored", true}});
  d = details(pan);
  EXPECT_NEAR(*d.tap.side, -100, 1e-9);
  EXPECT_NEAR(d.tapAt->Y(), before.position.Y() + 100, 1e-6);
  // given while turned over: right is right as one sees it
  ok("set_fixture_plumbing", {{"id", pan}, {"tap", {{"side_mm", 50}}}});
  d = details(pan);
  EXPECT_NEAR(*d.tap.side, 50, 1e-9);
  EXPECT_NEAR(*d.tap.height, 1200, 1e-9);  // the rest stays
  EXPECT_NEAR(d.tapAt->Y(), before.position.Y() - 50, 1e-6);
}

TEST_F(RefCompare5A, OnlyWhatIsGivenIsKeptAndReadBack) {
  house();
  ok("set_fixture_plumbing", {{"id", pan}, {"tap", {{"height_mm", 1200}}}, {"position_source", "製品図"}});
  EXPECT_FALSE(details(pan).tapAt);  // a height alone is no place
  json read = ok("plumbing_info");
  for (const json& f : read["fixtures"])
    if (f["id"] == pan) {
      EXPECT_TRUE(f["tap"]["side_mm"].is_null());
      EXPECT_EQ(f["tap"]["height_mm"], 1200);
      EXPECT_TRUE(f["drain"].is_null());
      EXPECT_EQ(f["position_source"], "製品図");
    }
  // a wrong one changes nothing, the other keys of the call neither
  const int undo = m.history().undoCount();
  EXPECT_FALSE(run("set_fixture_plumbing", {{"id", pan}, {"tap", {{"side_mm", 99999}}}}).value("ok", true));
  EXPECT_FALSE(run("set_fixture_plumbing", {{"id", pan}, {"drain", {{"height_mm", 10}}}}).value("ok", true));
  EXPECT_FALSE(run("set_fixture_plumbing", {{"id", pan}, {"hot", "yes"}, {"tap", {{"side_mm", 99999}}}}).value("ok", true));
  EXPECT_EQ(m.history().undoCount(), undo);
  EXPECT_EQ(doc::fixtureOutletText(details(pan).tap, true), "左右 未入力・背から 未入力・高さ 1200");
  const auto of125 = ok("plumbing_info");
  for (const json& f : of125["fixtures"])
    if (f["id"] == pan) EXPECT_FALSE(f["hot_given"].get<bool>());
  ok("set_fixture_plumbing", {{"id", pan}, {"tap", nullptr}, {"position_source", ""}});
  EXPECT_TRUE(details(pan).tap.empty());
}

TEST_F(RefCompare5A, TheFixtureTableIsForOrdering) {
  house();
  ok("change_fixture", {{"id", toilet}, {"part_number", "ABC-1"}, {"accessories", "紙巻器・白"}});
  ok("set_fixture_plumbing", {{"id", toilet}, {"drain", {{"side_mm", 0}, {"back_mm", 200}}}});
  draw::Table t = doc::fixtureTable(m.document());
  ASSERT_EQ(t.rows.size(), 2u);
  EXPECT_EQ(t.rows[0][2], "ABC-1");  // the toilet before the pan, as the screens list them
  EXPECT_EQ(t.rows[0][3], "紙巻器・白");
  EXPECT_EQ(t.rows[0][7], "未入力");
  EXPECT_EQ(t.rows[0][8], "芯・背から 200");
  EXPECT_TRUE(has(t.rows[1][2], "（カタログ）"));
  EXPECT_EQ(t.rows[1][3], "未入力");
  // another product: what was given for the one before is to be looked at again
  std::string other;
  for (const doc::FixtureProduct* p : doc::fixtureProductsOf("toilet"))
    if (p->id != "amage-tank") other = p->id;
  ASSERT_FALSE(other.empty());
  ok("change_fixture", {{"id", toilet}, {"product", other}});
  t = doc::fixtureTable(m.document());
  EXPECT_TRUE(has(t.rows[0][2], "要確認"));
  EXPECT_TRUE(has(t.rows[0][8], "要確認"));
  EXPECT_TRUE(has(words(set("construction"), "衛生器具表"), "ABC-1"));
}

TEST_F(RefCompare5A, TheServicesPlanSaysWhatIsAtItsPlace) {
  house();
  // Lane plainplan1: in the words of a drawing (「器具のまん中あたりに置いた印で、立ち上げの位置ではない」 was the program's own).
  EXPECT_TRUE(has(words(set("construction"), "設備図"), "水栓・排水の位置は器具の製品図・施工図による"));
  const auto texts = [](const doc::DrawingSet& s, bool services) {  // the services plan, or every other sheet
    std::string out;
    for (std::size_t i = 0; i < s.names.size(); ++i) {
      if (has(s.names[i], "設備図") != services) continue;
      out += s.names[i] + "\n";
      for (const Item& t : s.sheets[i].items) {
        out += t.text;
        for (const gp_Pnt2d& p : t.points) out += std::to_string(p.X()) + "," + std::to_string(p.Y()) + " ";
      }
    }
    return out;
  };
  const auto before = set("submit");
  for (const std::string& id : {pan, toilet})
    ok("set_fixture_plumbing", {{"id", id}, {"tap", {{"side_mm", 100}, {"back_mm", 0}}}, {"drain", {{"side_mm", 0}, {"back_mm", 150}}}});
  const auto work = set("construction");
  EXPECT_FALSE(has(words(work, "設備図"), "水栓・排水の位置は器具の製品図・施工図による"));
  EXPECT_TRUE(has(words(work, "設備図"), "その位置に描いた"));
  // Lane detailrest2: the application's services plan has them in the same place; no other sheet of it changes.
  const auto after = set("submit");
  EXPECT_FALSE(texts(before, true).empty());
  EXPECT_NE(texts(after, true), texts(before, true));
  EXPECT_EQ(texts(after, false), texts(before, false));
  // the walls under it are light, the fixtures are not
  bool sheet = false;
  for (std::size_t i = 0; i < work.names.size(); ++i)
    if (has(work.names[i], "設備図")) {
      sheet = true;
      const auto& items = work.sheets[i].items;
      EXPECT_TRUE(std::any_of(items.begin(), items.end(), [](const Item& x) { return x.pen == draw::Pen::Cut && draw::isUnderlay(x) && x.rgb > 0; }));
      EXPECT_TRUE(std::any_of(items.begin(), items.end(), [](const Item& x) { return x.pen == draw::Pen::Visible && x.kind == Item::Kind::Polyline && x.rgb < 0; }));
    }
  EXPECT_TRUE(sheet);
}
