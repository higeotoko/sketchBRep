#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
namespace {
// Interior sills in the timber recipe: under bearing walls inside the house, so a
// foundation plan can follow them. 4×4 bays of 910 (girders on y=1 and y=3).
struct FrameInteriorSills : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const char* command, json args) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json frame(json inputs, json extra = json::object()) {
    json base = {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}};
    base.merge_patch(inputs);
    extra["inputs"] = base; extra["preview"] = false; extra["expected_revision"] = m.history().revision();
    const auto r = call("generate_frame", extra);
    EXPECT_TRUE(r.value("ok", false)) << r.dump();
    return r.value("result", json::object());
  }
  std::string refused(json inputs) {
    json base = {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}};
    base.merge_patch(inputs);
    const auto r = call("generate_frame", {{"inputs", base}});
    EXPECT_FALSE(r.value("ok", true)) << r.dump();
    return r.value("error", std::string());
  }
  // Plan centres (x, y) of the objects of one kind (members and display-only markers).
  std::vector<gp_Pnt> centres(const std::string& kind) {
    std::vector<gp_Pnt> out;
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != kind) continue;
      const auto b = m.document().worldBounds(o);
      if (b.IsVoid()) continue;
      out.push_back(gp_Pnt((b.CornerMin().X() + b.CornerMax().X()) / 2, (b.CornerMin().Y() + b.CornerMax().Y()) / 2, 0));
    }
    return out;
  }
  int countAtY(const std::vector<gp_Pnt>& points, double y) {
    int n = 0; for (const auto& p : points) n += std::abs(p.Y() - y) < 1; return n;
  }
  bool warned(const json& made, const char* text) {
    for (const auto& w : made.value("warnings", json::array())) if (w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
};
}  // namespace

// docs/362: a run within the stock (4 bays = 3,640 < 4,000) is one sill, no longer one per bay.
TEST_F(FrameInteriorSills, ExplicitRunIsOneSillWithinTheStock) {
  const auto plain = frame(json::object());
  const auto sillsBefore = centres("sill").size();
  ASSERT_TRUE(m.undo());
  const auto made = frame({{"interior_sills", {{{"from", {0, 2}}, {"to", {4, 2}}}}}});
  const auto sills = centres("sill");
  EXPECT_EQ(sillsBefore, 4u);  // the perimeter's four sides
  EXPECT_EQ(sills.size(), sillsBefore + 1);
  EXPECT_EQ(countAtY(sills, 1820), 3);  // the run, and the two perimeter sides along Y (centred there too)
  EXPECT_FALSE(warned(made, "筋かい"));
  (void)plain;
}

TEST_F(FrameInteriorSills, GirderOnTheSameLineGivesWayAndLosesItsPostsThere) {
  frame(json::object());
  EXPECT_EQ(countAtY(centres("floor_girder"), 910), 1);
  const int postsBefore = countAtY(centres("floor_post"), 910);
  // docs/lanes/smallfix3.md: the girder's ends rest on the perimeter sills (no post at x = 0, 3640); lane framefix (D-2):
  // a post a module apart, x = 910, 1820, 2730.
  EXPECT_EQ(postsBefore, 3);
  ASSERT_TRUE(m.undo());
  frame({{"interior_sills", {{{"from", {0, 1}}, {"to", {2, 1}}}}}});
  const auto girders = centres("floor_girder");
  ASSERT_EQ(countAtY(girders, 910), 1);  // only the run x 2..4 remains
  // Lane frame238: the run starts at the sill's end face (x = 1820 + 60: the sill reaches past the grid point under the
  // column there), not 60 mm inside the sill's end; it ends on the perimeter sill at x = 3640.
  for (const auto& g : girders) if (std::abs(g.Y() - 910) < 1) EXPECT_NEAR(g.X(), (1880 + 3640) / 2.0, 1);
  // The post at x=1820 touches the sill bays; the run's other end (x=3640) rests on the perimeter sill; x = 2730 keeps its
  // post (lane framefix D-2).
  EXPECT_EQ(countAtY(centres("floor_post"), 910), 1);
  EXPECT_EQ(countAtY(centres("sill"), 910), 1);  // docs/362: the two bays as one piece
}

TEST_F(FrameInteriorSills, BracesOnInteriorLinesWarnOrGetSills) {
  const json braces = {{{"storey", 1}, {"from", {1, 2}}, {"to", {2, 2}}}, {{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}};
  // lane persona1a (K-03): sills_under_braces is on by default; false leaves the interior brace without one (told).
  auto made = frame({{"braces", braces}, {"sills_under_braces", false}});
  EXPECT_TRUE(warned(made, "内部の筋かい壁 1 か所"));
  const auto before = centres("sill").size();
  ASSERT_TRUE(m.undo());
  made = frame({{"braces", braces}});
  EXPECT_FALSE(warned(made, "筋かい壁"));
  EXPECT_EQ(centres("sill").size(), before + 1);  // the perimeter brace already has its sill
}

TEST_F(FrameInteriorSills, PerimeterOrOffGridRunsAreRefused) {
  EXPECT_NE(refused({{"interior_sills", {{{"from", {0, 0}}, {"to", {4, 0}}}}}}).find("perimeter"), std::string::npos);
  refused({{"interior_sills", {{{"from", {0, 1}}, {"to", {2, 2}}}}}});
  refused({{"interior_sills", {{{"from", {0, 2}}, {"to", {9, 2}}}}}});
}

TEST_F(FrameInteriorSills, MatFoundationFollowsInteriorSillsAndTakesAPassage) {
  const auto made = frame({{"interior_sills", {{{"from", {0, 2}}, {"to", {4, 2}}}}}});
  const std::string id = made["frame"];
  auto r = m.generateFoundation(json{{"inputs", {{"type", "mat"}, {"frame", id}, {"edge_depth", 0},
                                                 {"passages", {{{"at", {1365, 1820}}}}}}}}.dump());
  ASSERT_TRUE(r) << r.error();
  const auto plan = json::parse(*r);
  // Perimeter 3640×3640 plus one interior run of 3640, stem 150×400, minus one 600×330 passage.
  const double perimeter = (3.79 * 3.79 - 3.49 * 3.49), inner = 3.49 * .15;
  EXPECT_NEAR(plan["quantities"]["foundation_stem"]["volume_m3"].get<double>(), (perimeter + inner) * .4 - .6 * .15 * .33, 1e-6);
  const auto c = construction::checkFoundation(m.document(), json{{"foundation", plan["foundation"]}}.dump());
  ASSERT_TRUE(c);
  EXPECT_EQ(json::parse(*c)["plans"][0]["status"], "current");
}

// Studs (間柱) turn with their wall: the thin side runs along the wall and the deep side
// across it, on X walls and Y (gable) walls alike.
TEST_F(FrameInteriorSills, StudsFaceAcrossTheirWallOnBothDirections) {
  frame(json::object());
  int x = 0, y = 0;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("frame_key")) continue;
    const auto key = o.attributes.at("frame_key");
    if (key.rfind("stud/", 0) != 0) continue;
    const auto b = m.document().worldBounds(o);
    const double dx = b.CornerMax().X() - b.CornerMin().X(), dy = b.CornerMax().Y() - b.CornerMin().Y();
    const bool alongX = key.find("/x/") != std::string::npos;
    if (alongX) { ++x; EXPECT_LT(dx, dy) << key << " " << dx << "x" << dy; }
    else { ++y; EXPECT_LT(dy, dx) << key << " " << dx << "x" << dy; }
  }
  EXPECT_GT(x, 0); EXPECT_GT(y, 0);
}

// Deleting a frame leaves its levels; making a frame again takes those unused levels over
// (no "Level name already used"), and their heights follow the new inputs.
TEST_F(FrameInteriorSills, FrameCanBeMadeAgainAfterItIsDeleted) {
  const auto first = frame(json::object());
  const std::string id = first["frame"];
  const auto levelCount = m.levels().size();
  std::map<std::string, std::string> before;
  for (const auto& l : m.levels()) before[l.name] = l.id;
  const auto del = call("delete", {{"ids", {id}}});
  ASSERT_TRUE(del.value("ok", false)) << del.dump();
  const auto again = frame({{"storey_height", 3000}});
  EXPECT_EQ(again["frame"].is_string(), true);
  EXPECT_EQ(m.levels().size(), levelCount);  // no duplicated levels
  for (const auto& l : m.levels()) EXPECT_EQ(before[l.name], l.id) << l.name;
  // A second frame next to a live one gets its own name and levels.
  const auto second = frame({{"origin", {20000, 0, 0}}});
  EXPECT_GT(m.levels().size(), levelCount);
  (void)second;
}

// Braces run between horizontal members: 1F from the sill top to the 胴差 bottom, 2F from the
// floor beam top (under the 24 mm board, not on it) to the eave beam bottom.
TEST_F(FrameInteriorSills, BracesRunFromMemberTopToMemberBottom) {
  frame({{"storeys", 2}, {"braces", {{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}},
                                      {{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}}}});
  auto range = [&](const std::string& kind, const std::string& keyPrefix) {
    std::pair<double, double> r{1e9, -1e9};
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != kind) continue;
      if (!keyPrefix.empty() && (!o.attributes.count("frame_key") || o.attributes.at("frame_key").rfind(keyPrefix, 0) != 0)) continue;
      const auto b = m.document().worldBounds(o);
      r.first = std::min(r.first, b.CornerMin().Z()); r.second = std::max(r.second, b.CornerMax().Z());
    }
    return r;
  };
  const auto sill = range("sill", ""), rim = range("rim_beam", ""), board = range("floor_sheathing", "floor/2/"), eave = range("eave_beam", "");
  std::vector<std::pair<double, double>> braces;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "brace") {
      // The brace axis ends (its section is centred on them).
      const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
      ASSERT_NE(ref, nullptr);
      const auto b = m.document().worldBounds(o);
      braces.push_back({b.CornerMin().Z(), b.CornerMax().Z()});
    }
  ASSERT_EQ(braces.size(), 2u);
  std::sort(braces.begin(), braces.end());
  // The brace solid reaches a little past its axis ends (half its section across the slope),
  // so compare the axis heights through the hardware plates placed at the ends.
  std::vector<double> plates;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key") && o.attributes.at("frame_key").find("brace/") == 0 &&
        o.attributes.count("kind") && o.attributes.at("kind") == "brace_plate") {
      const auto b = m.document().worldBounds(o);
      plates.push_back(b.CornerMin().Z());  // the plate marker starts at the brace end
    }
  ASSERT_EQ(plates.size(), 4u);
  std::sort(plates.begin(), plates.end());
  EXPECT_NEAR(plates[0], sill.second, 1);    // 1F foot: sill top
  EXPECT_NEAR(plates[1], rim.first, 1);      // 1F head: 胴差 bottom
  EXPECT_NEAR(plates[2], board.first, 1);    // 2F foot: beam top = under the floor board
  EXPECT_NEAR(plates[3], eave.first, 1);     // 2F head: eave beam bottom
}

// A joist first floor can carry a subfloor board: the joists stay on the girders and sills,
// the board sits on the joists and 1FL moves up by its thickness. 0 (the default) adds none.
TEST_F(FrameInteriorSills, FirstFloorBoardOnJoistsIsSelectable) {
  auto zOf = [&](const std::string& kind, bool top) {
    double z = top ? -1e9 : 1e9;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == kind) {
        const auto b = m.document().worldBounds(o);
        z = top ? std::max(z, b.CornerMax().Z()) : std::min(z, b.CornerMin().Z());
      }
    return z;
  };
  frame({{"floor_buildup", "as_given"}});  // lane ownerans1: the old default (nothing stacked; "standard" is the default now)
  int boards = 0;
  for (const auto& o : m.document().objects()) boards += o.attributes.count("kind") && o.attributes.at("kind") == "floor_sheathing";
  EXPECT_EQ(boards, 0);  // one storey, joist floor, no board by default
  const double joistTop = zOf("joist", true), girderTop = zOf("floor_girder", true);
  ASSERT_TRUE(m.undo());
  frame({{"first_floor_board", 12}, {"floor_buildup", "as_given"}});
  EXPECT_NEAR(zOf("joist", true), joistTop, 1e-6);
  EXPECT_NEAR(zOf("floor_girder", true), girderTop, 1e-6);
  EXPECT_NEAR(zOf("floor_sheathing", false), joistTop, 1e-6);
  EXPECT_NEAR(zOf("floor_sheathing", true), joistTop + 12, 1e-6);
  bool level = false;
  for (const auto& l : m.levels())
    if (l.name.size() >= 3 && l.name.substr(l.name.size() - 3) == "1FL") { level = true; EXPECT_NEAR(l.elevation, joistTop + 12, 1e-6); }
  EXPECT_TRUE(level);
  EXPECT_FALSE(call("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"first_floor_board", 80}}}}).value("ok", true));
}

// docs/362: a perimeter longer than the stock is cut at joints beside (not under) a column, and the anchor bolts
// follow the MLIT manual 本編 p.122 (図3-41): 200 from a joint on its upper piece, 200 from each end column of a
// first-storey brace wall, no more than 2,700 apart, and never under a column. 8 bays of 910 = 7,280 > 4,000.
TEST_F(FrameInteriorSills, LongRunsAreJointedBesideColumnsAndBoltedAsTheManualSets) {
  const json braces = {{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}};
  frame({{"x_bays", 8}, {"braces", braces}});
  struct Span { double lo, hi; };
  std::vector<Span> south;  // the sills along y = 0
  std::vector<double> joints, bolts;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind")) continue;
    const auto& kind = o.attributes.at("kind");
    const auto b = m.document().worldBounds(o);
    if (b.IsVoid()) continue;
    const double cx = (b.CornerMin().X() + b.CornerMax().X()) / 2, cy = (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
    if (std::abs(cy) > 8) continue;  // (the 土台 7.5 in: lane outerdefault1)
    if (kind == "sill" && b.CornerMax().X() - b.CornerMin().X() > 1000) south.push_back({b.CornerMin().X(), b.CornerMax().X()});
    const bool sillKey = o.attributes.count("frame_key") && o.attributes.at("frame_key").rfind("sill/", 0) == 0;
    if (kind == "joint" && sillKey) joints.push_back(cx);  // not the beams' joints above
    if (kind == "anchor_bolt") bolts.push_back(cx);
  }
  ASSERT_EQ(south.size(), 2u);
  for (const auto& s : south) EXPECT_LE(s.hi - s.lo, 4000 + 200);  // the stock, plus the section past the corner
  ASSERT_EQ(joints.size(), 1u);
  EXPECT_NEAR(joints[0], 3640 + 150, 1);  // the last column within the stock, 150 past it
  for (int k = 0; k <= 8; ++k) EXPECT_GT(std::abs(joints[0] - k * 910.0), 100) << "a column on the joint";
  std::sort(bolts.begin(), bolts.end());
  ASSERT_GE(bolts.size(), 4u);
  auto has = [&](double t) { return std::any_of(bolts.begin(), bolts.end(), [&](double b) { return std::abs(b - t) < 1; }); };
  EXPECT_TRUE(has(200));             // the corner end
  EXPECT_TRUE(has(7280 - 200));      // the other end
  EXPECT_TRUE(has(910 - 200));       // the brace wall's other end column
  EXPECT_TRUE(has(joints[0] + 200)); // the joint's upper piece
  for (std::size_t n = 0; n + 1 < bolts.size(); ++n) EXPECT_LE(bolts[n + 1] - bolts[n], 2700 + 1e-6);
  for (const double t : bolts)
    for (int k = 0; k <= 8; ++k) EXPECT_GT(std::abs(t - k * 910.0), 100) << "a bolt under the column at " << k * 910;
  // A shorter stock cuts more often; the offset is checked.
  ASSERT_TRUE(m.undo());
  frame({{"x_bays", 8}, {"stock_length", 3000}});
  int short3000 = 0;
  for (const auto& o : m.document().objects())
    short3000 += o.attributes.count("kind") && o.attributes.at("kind") == "joint" && o.attributes.count("frame_key") &&
                 o.attributes.at("frame_key").rfind("sill/y0/", 0) == 0;
  EXPECT_EQ(short3000, 2);  // 2,880 and 5,610
  EXPECT_NE(refused({{"sill_joint_offset_mm", 700}}).find("sill_joint_offset_mm"), std::string::npos);
}

// docs/362: at the corners (L), at a T and at a free end every column stands wholly on one sill, and the foundation
// bands meet flush (a 2-storey frame, its through columns on the corners; an interior run ending on the perimeter).
TEST_F(FrameInteriorSills, CornerTeeAndFreeEndColumnsStandWhollyOnOneSill) {
  const auto made = frame({{"x_bays", 8}, {"storeys", 2}, {"interior_sills", {{{"from", {0, 2}}, {"to", {6, 2}}}}}});
  const std::string id = made["frame"];
  ASSERT_TRUE(m.generateFoundation(json{{"inputs", {{"frame", id}}}}.dump()));
  const auto r = construction::foundationSupports(m.document());
  ASSERT_TRUE(r) << r.error();
  const json report = json::parse(*r);
  int columns = 0;
  for (const auto& row : report.at("rows")) {
    const std::string role = row.value("role", std::string());
    if (role != "column" && role != "through_column") continue;
    if (row["bottom_z"].is_null() || !row.value("reason", std::string()).empty()) continue;  // upper-floor columns
    ++columns;
    EXPECT_EQ(row["status"], "detected") << row.value("name", std::string());
  }
  EXPECT_GT(columns, 20);
}

// docs/364: the 基礎・土台伏図 marks every anchor bolt (●) and every sill joint (lane structdraw: a tick and ▼ on it), with their legend.
TEST_F(FrameInteriorSills, FoundationPlanMarksTheBoltsAndJoints) {
  frame({{"x_bays", 8}});
  int bolts = 0, joints = 0;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind")) continue;
    bolts += o.attributes.at("kind") == "anchor_bolt";
    joints += o.attributes.at("kind") == "joint" && o.attributes.count("frame_key") &&
              o.attributes.at("frame_key").rfind("sill/", 0) == 0;
  }
  ASSERT_GT(bolts, 8);
  ASSERT_EQ(joints, 2);  // the two long sides
  const auto made = draw::framingView(m.document(), "foundation", "", false, {});
  ASSERT_TRUE(made) << made.error();
  draw::ViewSpec spec = *made;
  spec.paperScale = 50;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  int dots = 0, triangles = 0;
  for (const auto& item : view->items) {
    dots += item.kind == draw::Item::Kind::Polyline && item.closed && item.points.size() == 16;  // lane structdraw: ○ open (S3, 官庁営繕 p.5)
    // lane structdraw (A-4): the joint is a short line across the sill and a small solid ▼ by it
    triangles += item.kind == draw::Item::Kind::Polyline && item.closed && item.points.size() == 3;  // ▽ open
  }
  EXPECT_EQ(dots, bolts);
  EXPECT_EQ(triangles, joints);
  EXPECT_TRUE(view->symbols.count("anchor_bolt"));
  EXPECT_TRUE(view->symbols.count("sill_joint"));
  draw::SheetSpec sheetSpec;
  sheetSpec.scale = 50;
  const auto sheet = draw::layoutSheet(*view, sheetSpec);
  ASSERT_TRUE(sheet) << sheet.error();
  bool legend = false;
  for (const auto& item : sheet->items) legend = legend || item.text.rfind("アンカーボルト M12", 0) == 0;
  EXPECT_TRUE(legend);
}

// docs/365 (U4): a member's mark moved by hand goes where it was put (offset from the member, paper mm), with its
// leader; it is kept with the project (one undo step, saved and read again) and given back to the automatic place.
TEST_F(FrameInteriorSills, MemberMarkMovedByHandStaysWhereItWasPut) {
  frame({{"x_bays", 8}});
  // (lane plainframe1: the 小屋伏図: the 基礎・土台伏図 has no words at its members, their section is in the note)
  const auto made = draw::framingView(m.document(), "roof", "", false, {});
  ASSERT_TRUE(made) << made.error();
  draw::ViewSpec spec = *made;
  spec.paperScale = 50;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  draw::SheetSpec sheetSpec;
  sheetSpec.scale = 50;
  const auto first = draw::layoutSheet(*view, sheetSpec);
  ASSERT_TRUE(first) << first.error();
  const draw::Item* word = nullptr;
  for (const auto& item : first->items)
    if (!item.labelKey.empty() && item.labelKey.find("|member|") != std::string::npos) { word = &item; break; }
  ASSERT_NE(word, nullptr);
  const std::string key = word->labelKey;
  const gp_Pnt2d anchor = word->labelAnchor;

  ASSERT_TRUE(m.setLabelPlacement(key, std::make_pair(-30.0, 25.0)));
  sheetSpec.labelPlacements = doc::labelPlacementsOf(m.document());
  const auto moved = draw::layoutSheet(*view, sheetSpec);
  ASSERT_TRUE(moved);
  bool there = false, leader = false;
  // (lane drawlabels: the member on the moved sheet, which may stand elsewhere on its paper when its notes differ: a
  // sheet told crowded has one line more)
  gp_Pnt2d anchorNow = anchor;
  for (const auto& item : moved->items)
    if (item.labelKey == key) anchorNow = item.labelAnchor;
  const gp_Pnt2d expected = anchorNow.Translated(gp_Vec2d(-30.0 * 50, 25.0 * 50));
  for (const auto& item : moved->items) {
    if (item.labelKey == key) there = item.points.front().Distance(expected) < 1e-6;
    // Lane layout: the bent leader (￣＼): its slant from the member up and to the left to the knee, at the words' middle
    // height (the words left of the member and above it), the straight part on to the words' right end.
    if (item.kind == draw::Item::Kind::Line && item.pen == draw::Pen::Text && item.points.size() == 2 &&
        item.points[0].Distance(anchorNow) < 1e-6)
      leader = leader || (item.points[1].X() < anchorNow.X() && item.points[1].Y() > anchorNow.Y() &&
                          item.points[1].Y() <= expected.Y() + 2.5 * 50 + 1e-6);
  }
  EXPECT_TRUE(there);
  EXPECT_TRUE(leader);

  // Saved and read again.
  doc::Document again;
  ASSERT_TRUE(doc::deserializeDocument(doc::serializeDocument(m.document()), again));
  EXPECT_EQ(doc::labelPlacementsOf(again).count(key), 1u);
  // One undo step; then by the command, and back to the automatic place.
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(doc::labelPlacementsOf(m.document()).empty());
  auto r = call("set_label_position", {{"key", key}, {"offset", {10, 10}}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_EQ(doc::labelPlacementsOf(m.document()).at(key).X(), 10.0);
  r = call("set_label_position", {{"key", key}, {"auto", true}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_TRUE(doc::labelPlacementsOf(m.document()).empty());
  EXPECT_FALSE(call("set_label_position", {{"key", key}, {"offset", {1e6, 0}}}).value("ok", true));
}

// docs/392 (U5): a grid bubble, a level's name, a dimension's value and a table, each moved by hand on the drawing set:
// there (the anchor plus the offset on paper), with the rest of its group (the bubble's circle, the level's height, the
// table's rules), and back where they were made on undo.
TEST_F(FrameInteriorSills, GridLevelDimensionAndTableMovedByHand) {
  frame({{"x_bays", 8}});
  doc::DrawingSetSpec spec;
  spec.cache = doc::newDrawingSetCache();  // lane perf4: as the app: the words moved by hand lay the papers out again, not the views
  const auto made = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(made) << made.error();
  struct Found {
    std::size_t sheet = 0;
    std::string key;
    gp_Pnt2d anchor, at;
  };
  std::map<std::string, Found> found;
  for (std::size_t i = 0; i < made->sheets.size(); ++i)
    for (const auto& item : made->sheets[i].items)
      for (const char* kind : {"grid", "level", "dimension", "table"})
        if (!item.labelKey.empty() && item.labelKey.find(std::string("|") + kind + "|") != std::string::npos &&
            !found.count(kind))
          found[kind] = {i, item.labelKey, item.labelAnchor, item.points.front()};
  for (const char* kind : {"grid", "level", "dimension", "table"}) ASSERT_TRUE(found.count(kind)) << kind;
  // The items of a sheet within `r` (sheet units) of a point.
  const auto near = [](const draw::Sheet& sheet, const gp_Pnt2d& p, double r, draw::Item::Kind kind) {
    int n = 0;
    for (const auto& item : sheet.items) {
      const gp_Pnt2d q = kind == draw::Item::Kind::Arc ? item.centre : item.points.empty() ? gp_Pnt2d(1e300, 0) : item.points.front();
      if (item.kind == kind && q.Distance(p) < r) ++n;
    }
    return n;
  };
  for (const auto& [kind, f] : found) {
    SCOPED_TRACE(kind);
    const double s = made->sheets[f.sheet].scale;
    const gp_Vec2d offset(gp_Vec2d(f.anchor, f.at).X() / s + 12.0, gp_Vec2d(f.anchor, f.at).Y() / s - 9.0);
    ASSERT_TRUE(m.setLabelPlacement(f.key, std::make_pair(offset.X(), offset.Y())));
    const auto moved = doc::drawingSet(m.document(), spec);
    ASSERT_TRUE(moved) << moved.error();
    const draw::Sheet& sheet = moved->sheets[f.sheet];
    const draw::Item* word = nullptr;
    for (const auto& item : sheet.items)
      if (item.labelKey == f.key) word = &item;
    ASSERT_NE(word, nullptr);
    // Where it was put from the point it names (the drawing as a whole may sit elsewhere on the paper now: the moved
    // words change its extent).
    const gp_Pnt2d expected = word->labelAnchor.Translated(offset * s);
    EXPECT_LT(word->points.front().Distance(expected), 1e-6);
    if (std::string(kind) == "grid")  // the circle went with its name
      EXPECT_EQ(near(sheet, expected, 1.0, draw::Item::Kind::Arc), 1);
    if (std::string(kind) == "table")  // the rules went with the title
      EXPECT_GT(near(sheet, expected, 20.0 * s, draw::Item::Kind::Line), 0);
    if (std::string(kind) != "table") {  // a leader to the moved words (grid: the bubble's rim)
      bool leader = false;
      for (const auto& item : sheet.items)
        leader = leader || ((item.pen == draw::Pen::Text || item.pen == draw::Pen::Grid) &&
                            item.kind == draw::Item::Kind::Line && item.points.size() == 2 &&
                            item.points[1].Distance(expected) < 6.0 * s);
      EXPECT_TRUE(leader);
    }
    ASSERT_TRUE(m.undo());
    const auto back = doc::drawingSet(m.document(), spec);
    ASSERT_TRUE(back);
    for (const auto& item : back->sheets[f.sheet].items)
      if (item.labelKey == f.key) {
        EXPECT_LT(item.points.front().Distance(f.at), 1e-6);
        EXPECT_LT(item.labelAnchor.Distance(f.anchor), 1e-6);
      }
  }
}
