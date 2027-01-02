#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <set>
#include "sbr/ConstructionFrame.h"
#include "sbr/api/CommandApi.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/OtherColumns.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
namespace {
struct TimberWorkflow : testing::Test {
  Modeler m;
  json make(json inputs) {
    const auto made = m.generateFrame(json{{"inputs", inputs}}.dump());
    EXPECT_TRUE(made) << made.error();
    return made ? json::parse(*made) : json::object();
  }
  std::pair<gp_Pnt, gp_Pnt> axis(const Object& o) {
    const auto expanded = construction::frameMemberObject(m.document(), o);
    const Object& part = expanded ? *expanded : o;
    const auto& member = std::get<LinearMember>(part.recipe.base);
    return {member.start.Transformed(m.document().worldTransform(part)),
            member.end.Transformed(m.document().worldTransform(part))};
  }
  json quantity() {
    const auto r = construction::takeOff(m.document());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r) : json::object();
  }
};
json aperture(int floor = 2) { return {{"storey", floor}, {"x", {2, 4}}, {"y", {1, 3}}}; }
}  // namespace
TEST_F(TimberWorkflow, StairwellRemovesSheetsAndCrossingMembersAndKeepsRecipesEditable) {
  make({{"x_bays", 6}, {"y_bays", 4}, {"floor_openings", json::array({aperture()})}});
  int sheets = 0, trimmers = 0;
  for (const auto& o : m.document().objects()) {
    if (o.layer != "2階床組" || !o.attributes.count("kind")) continue;
    const auto role = o.attributes.at("kind");
    if (role == "floor_sheathing") ++sheets;
    if (role != "floor_sheathing" && role != "floor_beam" && role != "rim_beam") continue;
    const auto [a, b] = axis(o);
    const auto mid = gp_Pnt((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, (a.Z() + b.Z()) / 2);
    EXPECT_FALSE(mid.X() > 1820 + 1e-6 && mid.X() < 3640 - 1e-6 && mid.Y() > 910 + 1e-6 &&
                 mid.Y() < 2730 - 1e-6);
    if (o.attributes.at("frame_key").find("floor/opening/") == 0) ++trimmers;
    EXPECT_TRUE(m.memberInfo(o.id));
  }
  EXPECT_EQ(sheets, 20);
  // The grid beams already bound this aperture, so adding another ring would
  // double both geometry and material quantities. (Lane floorfound D-17: the sides of a second-floor opening are 大梁.)
  EXPECT_EQ(trimmers, 0);
  EXPECT_TRUE(quantity()["complete"]);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(m.document().objects().empty());
  ASSERT_TRUE(m.redo());
  EXPECT_TRUE(quantity()["complete"]);
}
TEST_F(TimberWorkflow, FirstFloorJoistsSplitAroundApertureAndReceiveBoundaryBeams) {
  make({{"x_bays", 6}, {"y_bays", 4}, {"floor_openings", json::array({aperture(1)})}});
  int split = 0, edges = 0;
  for (const auto& o : m.document().objects()) {
    if (o.layer != "1階床組" || !o.attributes.count("kind")) continue;
    const auto key = o.attributes.at("frame_key");
    if (o.attributes.at("kind") == "joist" && key.find("/opening/") != std::string::npos) {
      ++split;
      const auto [a, b] = axis(o);
      EXPECT_TRUE(std::max(a.Y(), b.Y()) <= 910 + 1e-6 || std::min(a.Y(), b.Y()) >= 2730 - 1e-6);
    }
    if (o.attributes.at("kind") == "floor_girder" && key.find("floor/opening/") == 0) ++edges;
  }
  EXPECT_GT(split, 0);
  EXPECT_GT(edges, 0);
  EXPECT_TRUE(quantity()["complete"]);
}
TEST_F(TimberWorkflow, SecondFloorPerimeterDoesNotDoubleCountRimAndFloorBeams) {
  make({{"x_bays", 4}, {"y_bays", 3}});
  std::vector<std::pair<gp_Pnt, gp_Pnt>> beams;
  for (const auto& o : m.document().objects())
    if (o.layer == "2階床組" && o.attributes.count("kind") &&
        (o.attributes.at("kind") == "floor_beam" || o.attributes.at("kind") == "rim_beam"))
      beams.push_back(axis(o));
  for (std::size_t i = 0; i < beams.size(); ++i)
    for (std::size_t j = i + 1; j < beams.size(); ++j) {
      const auto [a, b] = beams[i];
      const auto [c, d] = beams[j];
      if (std::abs(a.X() - b.X()) < 1e-6 && std::abs(c.X() - d.X()) < 1e-6 && std::abs(a.X() - c.X()) < 1e-6)
        EXPECT_LE(std::min(std::max(a.Y(), b.Y()), std::max(c.Y(), d.Y())) -
                      std::max(std::min(a.Y(), b.Y()), std::min(c.Y(), d.Y())),
                  1e-6);
      if (std::abs(a.Y() - b.Y()) < 1e-6 && std::abs(c.Y() - d.Y()) < 1e-6 && std::abs(a.Y() - c.Y()) < 1e-6)
        EXPECT_LE(std::min(std::max(a.X(), b.X()), std::max(c.X(), d.X())) -
                      std::max(std::min(a.X(), b.X()), std::min(c.X(), d.X())),
                  1e-6);
    }
}
TEST_F(TimberWorkflow, InvalidAperturesDoNotChangeDocumentOrHistory) {
  for (const auto& holes :
       {json::array({aperture(), aperture()}), json::array({{{"storey", 2}, {"x", {2, 7}}, {"y", {1, 3}}}}),
        json::array({{{"storey", 3}, {"x", {2, 4}}, {"y", {1, 3}}}})}) {
    EXPECT_FALSE(
        m.generateFrame(json{{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"floor_openings", holes}}}}.dump()));
    EXPECT_TRUE(m.document().objects().empty());
    EXPECT_EQ(m.history().undoCount(), 0u);
  }
}
TEST_F(TimberWorkflow, KeepingAnEditedBeamDoesNotOverlayGeneratedApertureSegments) {
  const auto made = make({{"x_bays", 6}, {"y_bays", 4}});
  std::string edited;
  const std::string key = "floor/2/beam/3";
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key) edited = o.id;
  ASSERT_FALSE(edited.empty());
  Modeler::MemberChange change;
  change.depth = 300;
  ASSERT_TRUE(m.changeMember(edited, change));
  const auto result = m.generateFrame(json{{"replace", made["frame"]},
                                           {"on_modified", "preserve"},
                                           {"inputs", {{"floor_openings", json::array({aperture()})}}}}
                                          .dump());
  ASSERT_TRUE(result) << result.error();
  ASSERT_NE(m.document().find(edited), nullptr);
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key")) EXPECT_NE(o.attributes.at("frame_key").find(key + "/opening/"), 0u);
}
TEST_F(TimberWorkflow, HouseWithLowerRoofWindowStairwellAndRemovedColumnSurvivesTheWholeWorkflow) {
  const auto walls = m.createWalls({{0, 0, 600}, {7280, 0, 600}}, 120, 2400);
  ASSERT_TRUE(walls);
  const auto opening = m.placeOpeningAt(walls->front(), gp::DY(), {1820, 0, 1800}, 1200, 1000, 700);
  ASSERT_TRUE(opening);
  const auto made = make({{"x_bays", 8},
                          {"y_bays", 6},
                          {"columns", {{2, 2}}},
                          {"second_floor", {{"x", {0, 6}}, {"y", {0, 4}}}},
                          {"opening_hosts", {*opening}},
                          {"floor_openings", json::array({aperture()})},
                          {"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  ASSERT_TRUE(made.contains("frame"));
  std::string column;
  bool lowerRoof = false;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key")) {
      if (o.attributes.at("frame_key") == "column/2/2/2") column = o.id;
      if (o.attributes.at("frame_key").find("roof/lower/") == 0) lowerRoof = true;
    }
  ASSERT_FALSE(column.empty());
  EXPECT_TRUE(lowerRoof);
  const auto before = quantity();
  ASSERT_TRUE(m.remove({column}));
  EXPECT_EQ(quantity()["totals"]["count"].get<int>(), before["totals"]["count"].get<int>() - 1);
  ASSERT_TRUE(m.setOpeningSize(*opening, {}, 1800, std::nullopt));
  const auto regenerated =
      m.generateFrame(json{{"replace", made["frame"]}, {"on_modified", "preserve"}}.dump());
  ASSERT_TRUE(regenerated) << regenerated.error();
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key")) {
      EXPECT_NE(o.attributes.at("frame_key"), "column/2/2/2");
      if (o.attributes.count("kind") && o.attributes.at("kind") == "lintel") {
        const auto [a, b] = axis(o);
        // Lane framegen (G-1): the 1,800 opening's lintel runs on to the uprights beside it (a column, or a まぐさ受け
        // whose face is on the opening's edge): longer than the opening by at most a column's width.
        EXPECT_GE(a.Distance(b), 1800 - 1e-6);
        EXPECT_LE(a.Distance(b), 1800 + 105 + 1e-6);
      }
    }
  const auto q = quantity();
  EXPECT_TRUE(q["complete"]);
  const auto checked = construction::checkFrame(m.document());
  ASSERT_TRUE(checked);
  EXPECT_GT(json::parse(*checked)["counts"]["not_evaluated"].get<int>(), 0);
  const auto bytes = serializeDocument(m.document());
  Document reopened;
  ASSERT_TRUE(deserializeDocument(bytes, reopened));
  const auto q2 = construction::takeOff(reopened);
  ASSERT_TRUE(q2);
  EXPECT_EQ(json::parse(*q2)["totals"], q["totals"]);
  for (const auto* preset : {"foundation", "first_floor", "second_floor", "roof"}) {
    const auto spec = draw::framingView(reopened, preset);
    ASSERT_TRUE(spec);
    const auto view = draw::makeView(reopened, *spec);
    ASSERT_TRUE(view);
    const auto sheet = draw::layoutSheet(*view, {});
    ASSERT_TRUE(sheet);
    EXPECT_FALSE(sheet->items.empty());
  }
  EXPECT_EQ(serializeDocument(m.document()), bytes);
}

// docs/351: the plan of the floor a stair comes up to shows it only where the stairwell is open (the floor's boards
// hide the rest), with neither "下" (lane marks1) nor "上".
TEST_F(TimberWorkflow, UpperPlanShowsTheStairThroughTheStairwellOnly) {
  make({{"x_bays", 6}, {"y_bays", 4}, {"floor_openings", json::array({aperture()})}});  // x 1820-3640, y 910-2730
  double floor = -1;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "floor_sheathing") continue;
    const Bnd_Box b = m.document().worldBounds(o);
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    if (o.layer == "2階床組") floor = std::max(floor, z1);
  }
  ASSERT_GT(floor, 2900);
  const double first = floor - 2900;  // the stair from 2.9 m below
  geom::StairSpec spec;
  spec.path = {gp_Pnt(2275, -400, 0), gp_Pnt(2275, 2730, 0)};
  spec.base = first;
  spec.rise = floor - first;
  spec.width = 780;
  const auto stair = m.createStair(spec);
  ASSERT_TRUE(stair) << stair.error();
  draw::ViewSpec view = draw::planView(floor + 1100);
  view.depth = 4000;  // down to the floor below, as the drawing set's plans see a stairwell
  const auto plan = draw::makeView(m.document(), view);
  ASSERT_TRUE(plan) << plan.error();
  int underFloor = 0, inWell = 0;
  bool down = false, up = false;
  for (const auto& mark : plan->bracingMarks) {  // docs/369: placed where clear on the sheet
    down = down || mark.text == "下";
    up = up || mark.text == "上";
  }
  for (const auto& i : plan->items) {
    down = down || (i.kind == draw::Item::Kind::Text && i.text == "下");
    up = up || (i.kind == draw::Item::Kind::Text && i.text == "上");
    if (i.kind != draw::Item::Kind::Line || i.points.size() != 2) continue;
    const auto inside = [&](double y0, double y1) {
      for (const auto& p : i.points)
        if (!(p.X() > 1850 && p.X() < 2700 && p.Y() > y0 && p.Y() < y1)) return false;  // the stair 1885-2665
      return true;
    };
    underFloor += inside(100, 850);  // under the boards between the outer wall's studs and the stairwell
    inWell += inside(1000, 2650);
  }
  EXPECT_EQ(underFloor, 0);
  EXPECT_GT(inWell, 0);
  EXPECT_FALSE(down);  // lane marks1: the arrow runs up on every floor, so no "下"
  EXPECT_FALSE(up);
}

// docs/358: the N value of the columns at a second-floor single brace (45x90), by hand from the MLIT manual's
// formulas (正誤表 2024-11-27) and 表3-14: the corner column carrying the brace's foot: A = 2.0 - 0.5 = 1.5,
// N = 1.5 x 0.8 - 0.4 = 0.8 -> (は); the next column carrying its head: A = 2.0 + 0.5 = 2.5, N = 2.5 x 0.5 - 0.6 = 0.65
// -> (ろ); the first-floor corner column under it (no wall of its own): N = 0 + 1.5 x 0.8 - 1.0 = 0.2 -> (ろ).
#include "sbr/ConstructionWall.h"
TEST_F(TimberWorkflow, ColumnNValuesFollowTheManualsFormula) {
  make({{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  // Before a wall calculation: not evaluated, with the reason.
  json none = json::parse(*construction::columnNValues(m.document()));
  EXPECT_EQ(none["status"], "not_evaluated");
  const auto floor = [](std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 13.25}, {"weight_kn", weight}, {"wind_x_m2", 10},
                {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
  };
  const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                {"floors", {floor("1", 60), floor("2", 30)}},
                {"walls", {{{"id", "w"}, {"floor", "2"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}},
                            {"end", {910, 0}}, {"height_mm", 2700}, {"verified", true}}}}};
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  const auto made = construction::columnNValues(m.document());
  ASSERT_TRUE(made) << made.error();
  const json r = json::parse(*made);
  const auto column = [&](const std::string& floorName, double x, double y) {
    for (const auto& c : r["columns"])
      if (c["floor"] == floorName && std::abs(c["at"][0].get<double>() - x) < 1 && std::abs(c["at"][1].get<double>() - y) < 1)
        return c;
    ADD_FAILURE() << floorName << " " << x << "," << y << " " << r.dump();
    return json();
  };
  const json corner = column("2階", 0, 0);
  EXPECT_EQ(corner["status"], "evaluated") << corner.dump();
  EXPECT_NEAR(corner["directions"]["X"]["correction"].get<double>(), -0.5, 1e-9);
  EXPECT_NEAR(corner["N"].get<double>(), 0.8, 1e-9);
  EXPECT_EQ(corner["joint"], "(は)");
  const json next = column("2階", 910, 0);
  EXPECT_NEAR(next["directions"]["X"]["A1"].get<double>(), 2.5, 1e-9);
  EXPECT_NEAR(next["N"].get<double>(), 0.65, 1e-9);
  EXPECT_EQ(next["joint"], "(ろ)");
  const json under = column("1階", 0, 0);
  EXPECT_EQ(under["second_floor_above"], true);
  EXPECT_NEAR(under["N"].get<double>(), 0.2, 1e-9) << under.dump();
  EXPECT_EQ(under["joint"], "(ろ)");
  // A brace wall in the calculation with no frame brace: the wall quantity leaves it out (lane framecheck, W-2) and
  // the N value says a wall is missing (partial).
  json more = in;
  more["walls"].push_back({{"id", "v"}, {"floor", "2"}, {"direction", "Y"}, {"spec", "brace_45x90"}, {"start", {3640, 0}},
                           {"end", {3640, 910}}, {"height_mm", 2700}, {"verified", true}});
  ASSERT_TRUE(m.setWallCalculation(more.dump()));
  const json r2 = json::parse(*construction::columnNValues(m.document()));
  bool missing = false;
  for (const auto& c : r2["columns"])
    if (c["status"] == "not_evaluated")
      for (const auto& why : c["reasons"]) missing = missing || why.get<std::string>().find("架構の筋かいが見つかりません") != std::string::npos;
  for (const auto& why : r2["reasons"]) missing = missing || why.get<std::string>().find("未評価の壁が 1 枚") != std::string::npos;
  EXPECT_TRUE(missing) << r2.dump();
  EXPECT_EQ(r2["status"], "partial");
  // Stage 7 of the permit checks reads it in a row of its own.
  sbr::api::CommandApi api(m);
  const json stage = json::parse(api.execute(json{{"command", "permit_checks"}, {"args", {{"stage", 7}}}}.dump()));
  ASSERT_TRUE(stage.value("ok", false)) << stage.dump();
  bool row = false;
  for (const auto& r : stage["result"]["rows"])
    if (r["item"] == "柱頭・柱脚の接合（N値計算）") {
      row = true;
      EXPECT_EQ(r["state"], "要確認");
      EXPECT_NE(r["details"].get<std::string>().find("(は)"), std::string::npos) << r.dump();
    }
  EXPECT_TRUE(row);
  // docs/359: the columns carry the numbers the storey's bracing plan gives them.
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  {
    double zMid = 0;
    for (const auto& o : m.document().objects())
      if (o.layer == "2階軸組" && o.attributes.count("kind") && o.attributes.at("kind") == "brace") {  // the 2nd storey's height (its columns here are through columns)
        const Bnd_Box b = m.document().worldBounds(o);
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        zMid = (z0 + z1) / 2;
        break;
      }
    ASSERT_GT(zMid, 0);
    draw::ViewSpec bracing = draw::planView(zMid);
    bracing.bracingFloor = "2";
    const auto plan = draw::makeView(m.document(), bracing);
    ASSERT_TRUE(plan) << plan.error();
    const json numbered = json::parse(*construction::columnNValues(m.document()));
    int compared = 0;
    for (const auto& c : numbered["columns"]) {
      if (c["floor"] != "2階") continue;
      for (const auto& i : plan->items)
        if (i.kind == draw::Item::Kind::Text && i.height < 2.0 && std::abs(i.points.front().X() - c["at"][0].get<double>()) < 1 &&
            std::abs(i.points.front().Y() - c["at"][1].get<double>()) < 1) {
          EXPECT_EQ(i.text, std::to_string(c["number"].get<int>()));
          ++compared;
        }
    }
    EXPECT_EQ(compared, 2);  // the two columns at the brace
    // docs/360: each column's joints are the frame's column_connection parts at it.
    int linked = 0;
    for (const auto& col : numbered["columns"])
      for (const char* end : {"head_hardware", "foot_hardware"}) {
        if (!col.contains(end)) continue;
        const auto* part = m.document().find(col[end].get<std::string>());
        ASSERT_NE(part, nullptr);
        EXPECT_EQ(part->attributes.at("kind"), "column_connection");
        ++linked;
      }
    EXPECT_GE(linked, 2);
    // docs/360: the 柱頭柱脚金物算定平面図 writes the corner column's joint by it.
    bracing.columnJoints = true;
    const auto joints = draw::makeView(m.document(), bracing);
    ASSERT_TRUE(joints) << joints.error();
    bool written = false;
    for (const auto& mark : joints->bracingMarks) written = written || mark.text.find("(は)") != std::string::npos;
    EXPECT_TRUE(written);
  }
  // The 柱頭柱脚金物算定表: a row per column and direction, in the drawing set after 存在壁量の算定.
  const draw::Table table = doc::scheduleTable(m.document(), 15);
  EXPECT_EQ(table.title, "柱頭柱脚金物算定表");
  bool cornerRow = false;
  for (const auto& r : table.rows) cornerRow = cornerRow || (r[0] == "2階" && r[2] == "0, 0" && r[17] == "(は)" && !r[1].empty() && r[1][0] != '?');
  EXPECT_TRUE(cornerRow);
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  EXPECT_NE(std::find(set->names.begin(), set->names.end(), std::string("柱頭柱脚金物算定表")), set->names.end());
  EXPECT_NE(std::find(set->names.begin(), set->names.end(), std::string("柱頭柱脚金物算定平面図（2階）")), set->names.end());  // docs/360
}

// docs/368 (A1-4): 出隅 from the walls, not only the plan's rectangle: an L-shaped first floor (the north-east quarter
// cut away) makes the column at (3640, 910) an 出隅 (on the rectangle's side before). (Only the columns of the
// calculation's walls are given their corner.)
TEST_F(TimberWorkflow, NValueCornersFollowTheWalls) {
  make({{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 1}, {"from", {4, 0}}, {"to", {4, 1}}}})}});
  const auto floor = [](std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 6.6}, {"weight_kn", weight}, {"wind_x_m2", 10},
                {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
  };
  const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                {"floors", {floor("1", 60), floor("2", 30)}},
                {"walls", {{{"id", "w"}, {"floor", "1"}, {"direction", "Y"}, {"spec", "brace_45x90"}, {"start", {3640, 0}},
                            {"end", {3640, 910}}, {"height_mm", 2700}, {"verified", true}}}}};
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  const auto cornerAt = [&](double x, double y) {
    const json r = json::parse(*construction::columnNValues(m.document()));
    for (const auto& c : r["columns"])
      if (c["floor"] == "1階" && std::abs(c["at"][0].get<double>() - x) < 1 && std::abs(c["at"][1].get<double>() - y) < 1)
        return c["corner"];
    return json();
  };
  EXPECT_EQ(cornerAt(3640, 910), json(false));  // the rectangle's side
  double fl = 0;
  for (const auto& l : m.document().settings().levels)
    if (l.name == "1FL") fl = l.elevation;
  const auto walls = m.createWalls({gp_Pnt(0, 0, fl), gp_Pnt(3640, 0, fl), gp_Pnt(3640, 910, fl), gp_Pnt(1820, 910, fl),
                                    gp_Pnt(1820, 1820, fl), gp_Pnt(0, 1820, fl), gp_Pnt(0, 0, fl)},
                                   120, 2700, fl);
  ASSERT_TRUE(walls) << walls.error();
  EXPECT_EQ(cornerAt(3640, 910), json(true));   // the L's 出隅
}

// docs/382 (A1-2): 使用金物一覧 as the MLIT manual's sample (10-11): every mark of 告示1460号 表三 with its method written
// 「又はこれらと同等以上」 and the manual's abbreviation; the products are optional (a mark, a product, a source), kept with the
// model, and shown in the list and in 接合金物の一覧.
TEST_F(TimberWorkflow, UsedHardwareListAsTheManualWithOptionalProducts) {
  make({{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  EXPECT_TRUE(doc::usedHardwareTable(m.document()).rows.empty());  // no N-value calculation yet
  const auto floor = [](std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 13.25}, {"weight_kn", weight}, {"wind_x_m2", 10},
                {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
  };
  const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                {"floors", {floor("1", 60), floor("2", 30)}},
                {"walls", {{{"id", "w"}, {"floor", "2"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}},
                            {"end", {910, 0}}, {"height_mm", 2700}, {"verified", true}}}}};
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  auto table = doc::usedHardwareTable(m.document());
  ASSERT_EQ(table.rows.size(), 11u);  // (い)〜(ぬ) and 5.6 超
  EXPECT_EQ(table.title, "使用金物一覧");
  EXPECT_EQ(table.rows[0][0], "0");
  EXPECT_EQ(table.rows[1][0], "～0.65");
  EXPECT_EQ(table.rows[3][0], "～1.4");
  EXPECT_EQ(table.rows[6][1], "(と)");
  EXPECT_EQ(table.rows[6][2], "15kN 引き寄せ金物、又はこれらと同等以上の接合方法としたもの");
  EXPECT_EQ(table.rows[6][3], "HD-B15");
  EXPECT_EQ(table.rows[10][3], "N>5.6");
  // Lanes housefix2 and drawreview5: the columns no bearing wall is at, told once: in the notes.
  EXPECT_EQ(std::count_if(table.notes.begin(), table.notes.end(), [](const auto& n) { return n.rfind("耐力壁の付かない柱 ", 0) == 0 && n.find("未入力") != std::string::npos; }), 1);
  const auto row = [&](const std::string& mark) {
    for (const auto& r : table.rows)
      if (r[1] == mark) return r;
    return std::vector<std::string>();
  };
  EXPECT_FALSE(row("(は)")[4].empty() && row("(は)")[5].empty());  // the corner column of docs/358 takes (は)
  EXPECT_TRUE(row("(は)")[6].empty());

  sbr::api::CommandApi api(m);
  const auto call = [&](const char* command, json args) {
    return json::parse(api.execute(json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  EXPECT_FALSE(call("set_joint_products", {{"items", {{{"mark", "(x)"}, {"product", "a"}, {"source", "b"}}}}})["ok"]);
  EXPECT_FALSE(call("set_joint_products", {{"items", {{{"mark", "(は)"}, {"product", "a"}, {"source", ""}}}}})["ok"]);
  ASSERT_TRUE(call("set_joint_products", {{"items", {{{"mark", "(は)"}, {"product", "架空の山形プレート P1"}, {"source", "架空のカタログ"}}}}})["ok"]);
  table = doc::usedHardwareTable(m.document());
  EXPECT_EQ(row("(は)")[6], "架空の山形プレート P1");
  bool sourced = false;
  for (const auto& n : table.notes) sourced = sourced || n.find("架空のカタログ") != std::string::npos;
  EXPECT_TRUE(sourced);
  bool inList = false;
  for (const auto& r : doc::jointHardwareTable(m.document()).rows) inList = inList || r[3] == "架空の山形プレート P1";
  EXPECT_TRUE(inList);
  // Kept with the model; one undo step.
  const std::string path = (std::filesystem::temp_directory_path() / "sbr_joint_products.sbr").string();
  ASSERT_TRUE(doc::saveDocument(m.document(), path));
  Modeler reopened;
  ASSERT_TRUE(doc::loadDocument(reopened.document(), path));
  ASSERT_EQ(Modeler::jointProductsOf(reopened.document()).size(), 1u);
  EXPECT_EQ(Modeler::jointProductsOf(reopened.document())[0].product, "架空の山形プレート P1");
  std::filesystem::remove(path);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(Modeler::jointProductsOf(m.document()).empty());
  // In the drawing set right after the 柱頭柱脚金物算定表.
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  const auto at = std::find(set->names.begin(), set->names.end(), std::string("使用金物一覧"));
  ASSERT_NE(at, set->names.end());
  EXPECT_EQ(*(at - 1), "柱頭柱脚金物算定表");
}

// Lane drawreview5: the columns no bearing wall is at are not in the N値計算: how many have no joint entered is on the three
// lists; an end entered by hand is not counted any more.
TEST_F(TimberWorkflow, ColumnsWithoutABearingWallAreListedAsNotEntered) {
  make({{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  const auto floor = [](std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 13.25}, {"weight_kn", weight}, {"wind_x_m2", 10},
                {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
  };
  const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                {"floors", {floor("1", 60), floor("2", 30)}},
                {"walls", {{{"id", "w"}, {"floor", "2"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}},
                            {"end", {910, 0}}, {"height_mm", 2700}, {"verified", true}}}}};
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  const auto before = doc::otherColumnJoints(m.document());  // one count for all (lanes housefix2, base490m)
  ASSERT_GT(before.columns.size(), 0u);
  ASSERT_GT(before.openHeads, 0);
  ASSERT_GT(before.openFeet, 0);
  const std::string count = std::to_string(before.columns.size()) + " 本";
  const auto used = doc::usedHardwareTable(m.document()).notes;
  EXPECT_EQ(std::count_if(used.begin(), used.end(), [&](const auto& n) { return n.find("耐力壁の付かない柱 " + count) != std::string::npos && n.find("未入力") != std::string::npos; }), 1);
  int heads = 0, feet = 0, spec = 0;
  for (const auto& r : doc::jointHardwareTable(m.document()).rows) {
    heads += r[0] == "柱頭（耐力壁の付かない柱）" && r[1] == "留め方 未入力" && r[2] == std::to_string(before.openHeads);
    feet += r[0] == "柱脚（耐力壁の付かない柱）" && r[1] == "留め方 未入力" && r[2] == std::to_string(before.openFeet);
  }
  for (const auto& r : doc::specificationTable(m.document()).rows) spec += r[1].rfind("耐力壁の付かない柱", 0) == 0 && r[3] == "未入力";
  EXPECT_EQ(heads, 1);
  EXPECT_EQ(feet, 1);
  EXPECT_EQ(spec, 1);
  // the far corner's column, both its ends
  ASSERT_TRUE(m.setColumnJoints({{"column/4/2/foot", "(い)"}, {"column/4/2/head", "(い)"}}));
  const auto after = doc::otherColumnJoints(m.document());
  EXPECT_EQ(after.openHeads, before.openHeads - 1);
  EXPECT_EQ(after.openFeet, before.openFeet - 1);
}
