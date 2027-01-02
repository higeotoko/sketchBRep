// Lane smallfix6 (docs/lanes/smallfix6.md): the balcony's building area back 1 m from all its ends (令2条1項2号「その端
// から」, 神奈川県取扱基準 図2-8, as the canopies and porches of lane porch), and the frame's columns / braces told before an
// opening is placed in them (place_openings' members_in_opening, OpeningFrame.h).
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BalconyArea.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/OpeningFrame.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Schedules.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Smallfix6 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::string balconyId() const {
    for (const Object& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "balcony") return o.id;
    return {};
  }
};
}  // namespace

// An L-shaped storey: the balcony on the wall y = 0 ends against the wing's wall x = 6000 - that side is not an end, the
// other one is (1 m back), and so is the front.
TEST_F(Smallfix6, ABalconyIsBackOneMetreFromItsEndsButNotFromTheBuilding) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const json walls = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, -3000}, {8000, -3000}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                        {"thickness", 200}, {"height", 3000}})["ids"];
  const std::string south = walls[0];
  const double house = 8000.0 * 6000 + 2000.0 * 3000;
  EXPECT_NEAR(areaTable(m.document()).buildingArea, house, 1.0);
  // 2000 wide from x 3900 to the wing's face (x 5900), 1500 out from the face (y -100).
  ok("create_balcony", {{"host", south}, {"at", {4900, -500}}, {"width", 2000}, {"depth", 1500}});
  const std::string id = balconyId();
  ASSERT_FALSE(id.empty());
  AreaTable t = areaTable(m.document());
  EXPECT_NEAR(t.buildingArea, house + 1000.0 * 600, 2.0);  // x 4900 to 5900, y 0 (the wall's centre line, lane mockreview3) to -600
  const auto c = balconyCounted(m.document(), *m.document().find(id), {});
  ASSERT_TRUE(c);
  EXPECT_EQ(c->ends, 3);  // with no building to probe: every side an end
  EXPECT_NEAR(c->mm2, 0.0, 1.0);  // 2000 wide less two 1 m bands
  // The same rule as the canopies' (eavesCountedCells): in the frame of the wall's centre line (the face 100 out).
  const auto cells = eavesCountedCells(PlanRect{3900, 0, 5900, 1600}, {}, true, false);
  double a = 0;
  for (const auto& r : cells) a += (r.x1 - r.x0) * (r.y1 - r.y0);
  EXPECT_NEAR(a, 1000.0 * 600, 1.0);
  // Narrower than 2 m with both sides free: nothing beyond the faces.
  ok("change_balcony", {{"id", id}, {"width", 1800}});
  EXPECT_NEAR(areaTable(m.document()).buildingArea, house, 2.0);
  // On posts: within the posts' centre lines on every side (half a post in), against the wing too.
  const std::string again = balconyId();
  ok("change_balcony", {{"id", again}, {"top", 3000}, {"posts", 2}, {"width", 2000}, {"depth", 910}});
  t = areaTable(m.document());
  bool said = false;
  for (const auto& n : t.legalNotes) said |= n.find("柱で支えたバルコニー 1 個") != std::string::npos;
  EXPECT_TRUE(said);
  EXPECT_GT(t.buildingArea, house + 1.0);
}

// The note of the building area says the ends.
TEST_F(Smallfix6, TheNoteSaysEveryEnd) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                        {"thickness", 200}, {"height", 3000}})["ids"];
  ok("create_balcony", {{"host", walls[0]}, {"at", {4000, -500}}, {"width", 3000}, {"depth", 1500}});
  const AreaTable t = areaTable(m.document());
  EXPECT_NEAR(t.buildingArea, 48e6 + 1000.0 * 600, 2.0);
  bool said = false;
  for (const auto& n : t.legalNotes) said |= n.find("その端（先と両側）から 1 m") != std::string::npos;
  EXPECT_TRUE(said);
}

// Columns at 0 / 1820 / 3640 / 5460 / 7280 and a brace in the bay 1820-3640 on a wall y = 0 (made as generate_frame's
// members: kind column / brace, frame_key).
TEST_F(Smallfix6, ColumnsAndBracesInAnOpeningAreToldWithTheNearestClearBay) {
  const std::string wall = ok("create_wall", {{"points", {{0, 0}, {7280, 0}}}, {"thickness", 120}, {"height", 2800}, {"mitre", false}})["ids"][0];
  const auto member = [&](json start, json end, double w, double d, const std::string& kind, const std::string& key) {
    const std::string id = ok("create_member", {{"start", start}, {"end", end},
                                                {"section", {{"kind", "rectangle"}, {"width", w}, {"depth", d}}}})["id"];
    ok("set_attribute", {{"ids", {id}}, {"key", "kind"}, {"value", kind}});
    ok("set_attribute", {{"ids", {id}}, {"key", "frame_key"}, {"value", key}});
    return id;
  };
  for (int i = 0; i < 5; ++i)
    member({1820.0 * i, 0, 0}, {1820.0 * i, 0, 2700}, 105, 105, "column", "column/" + std::to_string(i + 1) + "/1/1");
  const std::string brace = member({1872.5, 0, 0}, {3587.5, 0, 2700}, 45, 90, "brace", "brace/2/1/1");
  // In the braced bay: the brace runs through it, told; the opening is placed anyway.
  json r = ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {2700, -60, 900}}, {"width", 1600},
                                 {"height", 1200}, {"sill", 900}});
  ASSERT_TRUE(r.contains("members_in_opening")) << r.dump();
  const json row = r["members_in_opening"][0];
  ASSERT_EQ(row["members_in_opening"].size(), 1u) << row.dump();
  EXPECT_EQ(row["members_in_opening"][0]["id"], brace);
  EXPECT_EQ(row["members_in_opening"][0]["kind"], "brace");
  EXPECT_EQ(row["clear_bay"]["direction"], "x");
  // The nearest bay with no column or brace, 1600 wide: 52.5 to 1767.5, the centre at 967.5 at most: -1732.5 (the
  // next, 3692.5 to 5407.5, is +1792.5 away).
  EXPECT_NEAR(row["clear_bay"]["shift_mm"].get<double>(), -1732.5, 1.0);
  EXPECT_NEAR(row["clear_bay"]["width_mm"].get<double>(), 1715, 1.0);
  EXPECT_NE(row["text"].get<std::string>().find("筋かい 1 本"), std::string::npos);
  EXPECT_NE(row["text"].get<std::string>().find("X 方向に -1,73"), std::string::npos) << row["text"];
  EXPECT_EQ(m.openings(wall)->size(), 1u);
  // Over the grid-line column at 5460, which holds nothing: taken out and said so (lane guide2), back with the one undo.
  r = ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {5460, -60, 900}}, {"width", 800},
                            {"height", 1200}, {"sill", 900}});
  EXPECT_FALSE(r.contains("members_in_opening")) << r.dump();
  ASSERT_TRUE(r.contains("frame_followed")) << r.dump();
  EXPECT_NE(r["frame_followed"]["text"].get<std::string>().find("外しました"), std::string::npos) << r.dump();
  ok("undo");
  // The frame asked to stay: the column told; in a clear bay: nothing said.
  r = ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {5460, -60, 900}}, {"width", 800},
                            {"height", 1200}, {"sill", 900}, {"frame_follows", false}});
  ASSERT_TRUE(r.contains("members_in_opening"));
  EXPECT_EQ(r["members_in_opening"][0]["members_in_opening"][0]["kind"], "column");
  EXPECT_EQ(r["members_in_opening"][0]["opening"], 2);
  ok("undo");
  r = ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {4550, -60, 900}}, {"width", 1600},
                            {"height", 1200}, {"sill", 900}});
  EXPECT_FALSE(r.contains("members_in_opening")) << r.dump();
  // The probe as the opening tool uses it: the other openings are not clear either.
  const OpeningFrameProbe probe(m.document(), wall, gp_Dir(0, -1, 0), 900, 2100);
  EXPECT_EQ(probe.members().size(), 6u);
  const OpeningFrameCheck clear = probe.check(910, 1600);
  EXPECT_TRUE(clear.inOpening.empty());
  EXPECT_NEAR(*clear.shift, 0.0, 1e-6);
  // Under the brace's low end (a low window, 0 to 300): the brace is not in it there.
  const OpeningFrameProbe low(m.document(), wall, gp_Dir(0, -1, 0), 0, 300);
  EXPECT_TRUE(low.check(3000, 600).inOpening.empty());
  // No frame: nothing at all.
  const std::string bare = ok("create_wall", {{"points", {{0, 5000}, {7280, 5000}}}, {"thickness", 120}, {"height", 2800}, {"mitre", false}})["ids"][0];
  EXPECT_FALSE(OpeningFrameProbe(m.document(), bare, gp_Dir(0, 1, 0), 900, 2100).anyMembers());
}

// smallfix5 §5 の 3: a mitred wall lined up (align) or placed (set_position) away from its corner: its corners made again
// where it is now, as after a move (refitWallsToRoofs), not its old mitre cut.
TEST_F(Smallfix6, MitredWallsLinedUpOrPlacedGetTheirCornersMadeAgain) {
  const json walls = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}},
                                        {"thickness", 120}, {"height", 3000}})["ids"];
  const std::string south = walls[0], east = walls[1];
  const auto box = [&](const std::string& id) { return geom::exactBounds(m.document().worldShape(*m.document().find(id))); };
  const auto volume = [&](const std::string& id) { return geom::volume(m.document().worldShape(*m.document().find(id))); };
  const double before = volume(east);
  // The east wall lined up 1000 further east: away from the corners - its ends square (no mitre left to cut), as the
  // move tool leaves a wall pulled away without its joins.
  const double southBefore = volume(south);
  ok("move", {{"ids", {east}}, {"vector", {1000, 0, 0}}, {"keep_joins", false}});
  const double moved = volume(east), southMoved = volume(south);
  const Bnd_Box movedBox = box(south);
  ok("undo");
  EXPECT_NEAR(volume(east), before, 1e-6 * before);
  ok("align", {{"ids", {east}}, {"axis", "x"}, {"edge", "center"}, {"value", 7000}});
  EXPECT_NEAR((box(east).CornerMin().X() + box(east).CornerMax().X()) / 2, 7000, 1e-6);
  EXPECT_NEAR(volume(east), moved, 1e-6 * moved);
  EXPECT_NEAR(volume(south), southMoved, 1e-6 * southMoved);
  EXPECT_NEAR(box(south).CornerMax().X(), movedBox.CornerMax().X(), 1e-6);
  ok("undo");
  EXPECT_NEAR(volume(south), southBefore, 1e-6 * southBefore);
  // set_position (the properties' position): the same.
  const gp_Vec at = m.document().find(east)->transform.TranslationPart();
  ASSERT_TRUE(m.setPosition(east, at + gp_Vec(1000, 0, 0)));
  EXPECT_NEAR(volume(east), moved, 1e-6 * moved);
  EXPECT_NEAR(volume(south), southMoved, 1e-6 * southMoved);
  EXPECT_NEAR(box(south).CornerMax().X(), movedBox.CornerMax().X(), 1e-6);
}
