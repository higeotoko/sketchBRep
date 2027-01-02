// Lane beamend1: a 受け梁 that ends under a beam, right over its own column, holds that beam: by its height and the column's head. And
// (codereview13) no support is read where the floors on both sides of a beam are let down: by the members themselves, and by the columns' heads.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
const char* kTest = "計算テストの仮の値";

struct BeamEnd1 : testing::Test {
  static constexpr double kQ = 400 + 100 + 200 + 1800;  // N/m2 with the 積載荷重
  static constexpr double kZ300 = 120.0 * 300 * 300 / 6;
  Modeler m;
  api::CommandApi api{m};
  ObjectId girder;
  json ok(const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1000);
    return r.value("result", json::object());
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::hypot(a.X() - b.X(), a.Y() - b.Y()) > 1) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void post(double x, double y, double head) { member("column", {x, y, 540}, {x, y, head}, 120, 120); }
  // Two girders 3,640 long (foot at 2,700), 1,820 apart. Under the middle of the first a 受け梁 of 240 that comes from y -1,820 and ends at
  // `end`, its top `into` over the girder's foot; a column at that end, its head `below` under the 受け梁's foot (none: no column).
  void house(double into, double end, double below, bool column = true, bool frames = true) {
    m.newDocument();
    for (const double y : {0.0, 1820.0}) {
      for (const double x : {0.0, 3640.0}) post(x, y, 2700);
      const auto made = member("girder", {0, y, 3000}, {3640, y, 3000}, 120, 300);
      if (y == 0) girder = made;
    }
    const double top = 2700 + into;
    const auto under = member("beam", {1820, -1820, top}, {1820, end, top}, 120, 240);
    if (frames) ok("set_attribute", {{"ids", {under}}, {"key", "beam_support"}, {"value", "girder"}});  // (as the frame marks its 受け梁)
    for (const double y : {-1820.0, -910.0}) post(1820, y, top - 240);
    if (column) post(1820, end, top - 240 - below);
    ok("create_slab", {{"outline", {{0, 0}, {3640, 0}, {3640, 1820}, {0, 1820}}}, {"top", 3000}, {"thickness", 24}});
    inputs();
  }
  void inputs() {
    const auto value = [](double v) { return json{{"n_m2", v}, {"source", kTest}}; };
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 7000}, {"e_source", kTest}}}}}});
    ok("set_load_inputs", {{"parts", {{"ceiling", value(200)}, {"floor", value(400)}, {"floor_upper", value(400)}, {"floor_beam_upper", value(100)}}}});
  }
  json made() const { return json::parse(allBeamChecks(m.document())); }
  json one() {
    const json all = made();
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(girder)) != b.at("beams").end()) return b;
    ADD_FAILURE() << "no girder";
    return json::object();
  }
  static double stress(const json& b) { return b.at("worst_span").is_object() ? b.at("worst_span").at("bending").at("stress").get<double>() : -1; }
  // The girder's bending over that span, by hand: its own half of the floor.
  void spans(double mm) {
    const json b = one();
    ASSERT_EQ(b.at("status"), "within") << b.dump();
    const double hand = kQ * 0.91 * mm * mm / 1e6 / 8 * 1000 / kZ300;
    EXPECT_NEAR(b.at("max_span_mm").get<double>(), mm, 1);
    EXPECT_NEAR(stress(b), hand, hand * 0.01);
  }
  void open(const char* words) {
    const json b = one();
    EXPECT_EQ(b.at("status"), "not_evaluated") << b.dump();
    EXPECT_NE(b.at("missing").dump().find(words), std::string::npos) << b.at("missing").dump();
  }
  bool toldApart() const { return made().at("assumptions").dump().find("受け梁が上の梁に触れていない") != std::string::npos; }
};
}  // namespace

TEST_F(BeamEnd1, ItHoldsWhereItEndsOverItsColumn) {
  for (const double into : {0.0, 30.0, 80.0}) {
    SCOPED_TRACE(into);
    house(into, 0, 0);
    spans(1820);
    EXPECT_FALSE(toldApart());
  }
}

TEST_F(BeamEnd1, NotWithoutTheColumnOrWhereItsHeadIsShort) {
  house(30, 0, 0, false);
  spans(3640);
  house(30, 0, 50);
  spans(3640);
}

// One drawn by hand up into the girder: a beam of a lowered floor looks the same, so it is not taken for a 受け梁 and the column is told.
TEST_F(BeamEnd1, NotWhereItIsNoBeamOfTheFrameMadeToReceive) {
  house(30, 0, 0, true, false);
  open("柱の頭がこの梁の下端まで届いていません");
  house(0, 0, 0, true, false);  // (it does lie on this one)
  spans(1820);
}

// It stops at the girder's side (a lowered floor's beam), its column with it.
TEST_F(BeamEnd1, NotWhereItStopsAtTheSide) {
  for (const double into : {30.0, 200.0}) {
    SCOPED_TRACE(into);
    house(into, -60, 0);
    open("柱の頭がこの梁の下端まで届いていません");
  }
  house(0, -60, 0);  // its top at the girder's foot, and not under it
  spans(3640);
}

TEST_F(BeamEnd1, AGapIsNoSupportAndIsTold) {
  house(-30, 0, 0);
  spans(3640);
  EXPECT_TRUE(toldApart());
  EXPECT_NE(made().at("assumptions").dump().find("X 1,820・Y 0（30 mm）"), std::string::npos);
}

// A column counts when its head is at the beam's foot (10 mm), or at the foot of a deeper beam of the same height beside it (the frame lets a
// column down to the lowest beam over it; told).
TEST_F(BeamEnd1, AColumnHoldsOnlyWhatItReaches) {
  for (const double below : {0.0, 10.0, 11.0, 30.0, 60.0}) {
    SCOPED_TRACE(below);
    house(-600, -910, 0, false);
    post(1820, 0, 2700 - below);
    if (below <= 10)
      spans(1820);
    else
      open("柱の頭がこの梁の下端まで届いていません");
  }
  house(-600, -910, 0, false);
  member("beam", {1820, 60, 3000}, {1820, 1760, 3000}, 120, 330);
  post(1820, 0, 2670);
  const json b = one();
  EXPECT_EQ(b.at("max_span_mm"), 1820) << b.dump();
  EXPECT_FALSE(b.at("missing").dump().find("柱の頭がこの梁") != std::string::npos) << b.dump();
  EXPECT_NE(made().at("assumptions").dump().find("成の大きい梁の下端"), std::string::npos);
}

// base500: a 受け金物 the person gives to that column (its product, its document and what it carries) makes it a support, and the force on it
// is compared: the middle support of two equal spans, each worked out as simple, takes half of all the floor on the girder.
TEST_F(BeamEnd1, ASeatGivenToTheColumnHoldsTheBeamAsFarAsItCarries) {
  house(-600, -910, 0, false);
  member("column", {1820, 0, 540}, {1820, 0, 2500}, 120, 120);  // 200 mm short: too far to be read as under it
  ObjectId column;
  for (const auto& o : m.document().objects())
    if (const auto b = m.document().worldBounds(o); !b.IsVoid() && o.attributes.count("kind") && o.attributes.at("kind") == "column" && std::abs(b.CornerMax().Z() - 2500) < 1) column = o.id;
  ASSERT_FALSE(column.empty());
  EXPECT_NEAR(columnHeadShort(m.document(), column), 200, 0.1);
  spans(3640);
  json seat = {{"ids", {column}}, {"spec", "beam_seat_hardware"}, {"product", "架空の受け金物 U"}, {"source", kTest}};
  const auto refused = [&](const json& args) {
    const json r = json::parse(api.execute(json{{"command", "set_frame_joints"}, {"args", args}}.dump()));
    EXPECT_FALSE(r.value("ok", true)) << r.dump();
    return r.value("error", std::string());
  };
  EXPECT_NE(refused(seat).find("許容耐力"), std::string::npos) << "never held up by a product whose strength is not known";
  const double force = kQ * 0.91 * 1.82 / 1000;  // kN
  seat["capacity_kn"] = force * 1.02;
  json all = seat;
  all["whole_role"] = true;
  EXPECT_NE(refused(all).find("1 か所ずつ"), std::string::npos);
  ok("set_frame_joints", seat);
  spans(1820);
  json b = one();
  ASSERT_EQ(b.at("seats").size(), 1u) << b.dump();
  EXPECT_NEAR(b.at("seats")[0].at("force_kn").get<double>(), force, force * 0.01);
  EXPECT_EQ(b.at("seats")[0].at("status"), "within");
  EXPECT_NE(made().at("assumptions").dump().find("架空の受け金物 U"), std::string::npos);
  seat["capacity_kn"] = force * 0.98;
  ok("set_frame_joints", seat);
  b = one();
  EXPECT_EQ(b.at("status"), "over") << b.dump();
  EXPECT_NE(b.at("fix").get<std::string>().find("受け金物"), std::string::npos);
  ok("set_frame_joints", {{"ids", {column}}, {"spec", ""}});
  spans(3640);
}

// codereview13: a beam 120 x 240, 7,280 long, on two columns, the beams on both its sides let down by the same. Never less stress than
// when they are not let down, or a reason told; and never a support in the middle.
TEST_F(BeamEnd1, BothSidesLetDownGiveNoSupport) {
  const auto bothSides = [&](double drop, double stop, bool columns) {
    m.newDocument();
    const double foot = 3000 - 240;
    for (const double x : {0.0, 7280.0}) post(x, 0, foot);
    girder = member("floor_beam", {0, 0, 3000}, {7280, 0, 3000}, 120, 240);
    for (const double x : {1820.0, 3640.0, 5460.0})
      for (const double side : {-1.0, 1.0}) {
        member("floor_beam", {x, side * stop, 3000 - drop}, {x, side * 1820, 3000 - drop}, 120, 240);
        post(x, side * 1820, 3000 - drop - 240);
        if (columns) post(x, side * (stop > 0 ? stop + 60 : 910), 3000 - drop - 240);
      }
    if (columns && stop == 0)
      for (const double x : {1820.0, 3640.0, 5460.0}) post(x, 0, 3000 - drop - 240);
    ok("create_slab", {{"outline", {{0, -1820}, {7280, -1820}, {7280, 1820}, {0, 1820}}}, {"top", 3000}, {"thickness", 24}});
    inputs();
  };
  bothSides(0, 60, false);
  const json before = one();
  for (const double drop : {60.0, 100.0, 160.0, 170.0, 200.0, 230.0, 240.0, 250.0, 300.0}) {
    SCOPED_TRACE(drop);
    for (const double stop : {0.0, 60.0}) {
      bothSides(drop, stop, false);
      const json b = one();
      EXPECT_TRUE(b.at("status") == "not_evaluated" || b.at("max_span_mm") == 7280) << b.dump();
      EXPECT_TRUE(b.at("status") == "not_evaluated" || stress(b) >= stress(before) * 0.999) << b.dump();
    }
  }
  for (const double drop : {200.0, 240.0}) {  // stopping at the side, on columns of their own
    SCOPED_TRACE(drop);
    bothSides(drop, 60, true);
    const json b = one();
    EXPECT_TRUE(b.at("status") == "not_evaluated" || b.at("max_span_mm") == 7280) << b.dump();
  }
  bothSides(200, 0, true);  // columns under the line, at the lowered beams' foot (200 below this one's)
  open("柱の頭がこの梁の下端まで届いていません");
  bothSides(240, 0, true);  // the beam lies on them, and they on the columns
  EXPECT_EQ(one().at("max_span_mm"), 1820) << one().dump();
}

// The examples, two rooms side by side let down: no beam has less stress than before without a reason (a column that was put in, or not evaluated).
TEST_F(BeamEnd1, TwoRoomsOfTheExamplesLetDown) {
  struct Way {
    const char* example;
    const char* axis;
    double line, drop;
  };
  for (const Way& way : {Way{"g", "y", 9100, 200}, Way{"g", "y", 9100, 150}, Way{"f", "y", 3640, 100}, Way{"f", "y", 3640, 150}, Way{"f", "y", 3640, 200}, Way{"f", "y", 3640, 300}}) {
    SCOPED_TRACE(std::string(way.example) + " " + std::to_string(way.drop));
    m.newDocument();
    ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_" + way.example + ".sbr"}});
    const auto beam = [&] {
      const json all = made();
      for (const auto& b : all.at("beams"))
        if (b.at("axis") == way.axis && std::abs(b.at("line_mm").get<double>() - way.line) < 1 && b.at("kind") == "floor_beam" && b.at("length_mm").get<double>() > 3000) return b;
      ADD_FAILURE() << "no beam";
      return json::object();
    };
    const json before = beam();
    std::vector<std::string> two;
    const json rooms = ok("list_rooms", json::object());
    for (const auto& r : rooms.is_array() ? rooms : rooms.at("rooms"))
      if (const auto name = r.value("name", std::string()); name.rfind("主寝室", 0) == 0 || (name.rfind("子供室", 0) == 0 && two.size() < 2)) two.push_back(r.at("id"));
    ASSERT_EQ(two.size(), 2u) << rooms.dump().substr(0, 800);
    for (const auto& room : two) ok("lower_floor", {{"room", room}, {"drop", way.drop}, {"method", "beams"}});
    const json after = beam();
    EXPECT_EQ(before.at("status"), "within") << before.dump().substr(0, 600);
    if (way.drop == 300)  // the beam lies on the lowered ones, and they on columns put in there
      EXPECT_LT(after.at("max_span_mm").get<double>(), before.at("max_span_mm").get<double>());
    else
      EXPECT_TRUE(after.at("status") == "not_evaluated" || stress(after) >= stress(before) * 0.97) << before.at("text") << "\n" << after.at("text");
    if (way.drop == 200) EXPECT_NE(after.at("missing").dump().find("柱の頭がこの梁の下端まで届いていません"), std::string::npos) << after.dump().substr(0, 1500);
  }
}
