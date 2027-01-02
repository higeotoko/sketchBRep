// Lane supports2 (docs/lanes/supports2.md): an upper storey's column in the 土台・柱の支え check: what its foot stands on
// is traced down to the foundation. A column right under it (under the beam it stands on) carries straight on:
// "detected". No column there: the beam carries it between supports that reach the foundation (columns, or beams
// crossing it that are held themselves): "on_beam", the beam's size not looked at. Otherwise what is missing is said.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
namespace {
struct UpperColumnSupports : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = s.section.depth = width;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) {  // a lying member: its line is its top
      s.up = gp::DZ();
      s.anchor.up = 1;
    }
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  json row(const std::string& id) {
    auto r = construction::foundationSupports(m.document(), json{{"ids", {id}}}.dump());
    EXPECT_TRUE(r) << r.error();
    const json report = r ? json::parse(*r) : json::object();
    EXPECT_EQ(report["rows"].size(), 1u);
    return report["rows"][0];
  }
  // Two lines of a small two-storey frame, 3 m apart: on each a sill on its foundation, two ground columns (x 1000 and
  // 5000) and a 胴差 (top 3000, 120 deep) over them from x 0 to 6000; a 床梁 across from one 胴差 to the other at x 3000.
  ObjectId rim[2], ground[2][2], cross;
  void frame() {
    for (int line = 0; line < 2; ++line) {
      const double y = line * 3000.0;
      const auto sill = member("sill", {0, y, 540}, {6000, y, 540});
      auto f = m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump());
      ASSERT_TRUE(f) << f.error();
      ground[line][0] = member("column", {1000, y, 540}, {1000, y, 2880}, 105);
      ground[line][1] = member("column", {5000, y, 540}, {5000, y, 2880}, 105);
      rim[line] = member("rim_beam", {0, y, 3000}, {6000, y, 3000});
    }
    cross = member("floor_beam", {3000, 0, 3000}, {3000, 3000, 3000});
  }
};
}  // namespace

// Right over a ground column (the 胴差 between them): the way goes straight down: detected.
TEST_F(UpperColumnSupports, OverAGroundColumnItReachesTheFoundation) {
  frame();
  EXPECT_EQ(row(ground[0][0])["status"], "detected");
  const auto upper = member("column", {1000, 0, 3000}, {1000, 0, 5600}, 105);
  const json r = row(upper);
  EXPECT_EQ(r["status"], "detected") << r.dump();
  EXPECT_EQ(r["path_status"], "geometry_detected");
  const std::string path = r["path"];
  EXPECT_NE(path.find("胴差"), std::string::npos) << path;
  EXPECT_NE(path.find("1階の柱"), std::string::npos) << path;
  EXPECT_NE(path.find("土台・基礎の上"), std::string::npos) << path;
  EXPECT_TRUE(r["carried_by"].empty());
  // The ground column under it not on its sill any more (lifted): the way is broken, and it is said where.
  gp_Trsf lift;
  lift.SetTranslation(gp_Vec(0, 0, 30));
  ASSERT_TRUE(m.transform({ground[0][0]}, lift, "Move"));
  const json broken = row(upper);
  EXPECT_EQ(broken["status"], "missing") << broken.dump();
  EXPECT_NE(broken["reason"].get<std::string>().find("基礎まで届いていません"), std::string::npos) << broken.dump();
}

// Between two ground columns: the beam carries it; both supports reach the foundation: on_beam, with the span and the
// beam named. With a support on one side only, or nothing under its foot: missing, with what is missing.
TEST_F(UpperColumnSupports, BetweenColumnsTheBeamCarriesIt) {
  frame();
  const auto between = member("column", {2000, 0, 3000}, {2000, 0, 5600}, 105);
  json r = row(between);
  EXPECT_EQ(r["status"], "on_beam") << r.dump();
  EXPECT_EQ(r["path_status"], "geometry_detected");
  const std::string path = r["path"];
  EXPECT_NE(path.find("胴差"), std::string::npos) << path;
  EXPECT_NE(path.find("支えの間 4000 mm"), std::string::npos) << path;
  EXPECT_NE(path.find("両側の支え"), std::string::npos) << path;
  ASSERT_EQ(r["carried_by"].size(), 1u);
  EXPECT_EQ(r["carried_by"][0], rim[0]);
  // Past the last column (a cantilever): one side only.
  const auto beyond = member("column", {5800, 0, 3000}, {5800, 0, 5600}, 105);
  r = row(beyond);
  EXPECT_EQ(r["status"], "missing") << r.dump();
  EXPECT_NE(r["reason"].get<std::string>().find("片側にしか"), std::string::npos) << r.dump();
  // Standing on nothing (its foot 50 above the beam).
  const auto floating = member("column", {4000, 0, 3050}, {4000, 0, 5600}, 105);
  r = row(floating);
  EXPECT_EQ(r["status"], "missing");
  EXPECT_NE(r["reason"].get<std::string>().find("接する梁・柱が見つかりません"), std::string::npos) << r.dump();
  // The nearer support does not reach the foundation (its sill's foundation is fine, but the column is lifted off the
  // sill): the next one that does is taken, and the span says so.
  const auto extra = member("column", {1500, 0, 570}, {1500, 0, 2880}, 105);  // 30 above the sill: reaches nothing
  r = row(between);
  EXPECT_EQ(r["status"], "on_beam") << r.dump();
  EXPECT_NE(r["path"].get<std::string>().find("支えの間 4000 mm"), std::string::npos) << r.dump();
  (void)extra;
}

// Lane blankwalk6: a deeper beam framing in over a ground column lowers that column's head to its own foot: the 胴差 of the same top beside
// it is still held there, as check_beams reads it. Read as held nowhere there, a beam made deeper as advised made the next one "over".
TEST_F(UpperColumnSupports, AColumnUnderADeeperBeamStillHoldsTheOneBesideIt) {
  frame();
  member("column", {3000, 0, 540}, {3000, 0, 2820}, 105);
  const auto upper = member("column", {2000, 0, 3000}, {2000, 0, 5600}, 105);
  // Its head 60 below the 胴差 with nothing between: no support.
  EXPECT_NE(row(upper)["path"].get<std::string>().find("支えの間 4000 mm"), std::string::npos) << row(upper).dump();
  ASSERT_TRUE(m.remove({cross}));
  member("floor_beam", {3000, 0, 3000}, {3000, 3000, 3000}, 180);
  const json r = row(upper);
  EXPECT_EQ(r["status"], "on_beam") << r.dump();
  EXPECT_NE(r["path"].get<std::string>().find("支えの間 2000 mm"), std::string::npos) << r.dump();
  EXPECT_NE(r["path"].get<std::string>().find("仕口は要確認"), std::string::npos) << r.dump();
  const auto right = member("column", {3000, 0, 3000}, {3000, 0, 5600}, 105);  // right over it: straight down
  EXPECT_EQ(row(right)["status"], "detected") << row(right).dump();
}

// Over the joint of two beams on one line (a run cut there, as where a through column is left out in an opening):
// the pieces are followed as one line, so both sides have their supports, and the joint is told.
TEST_F(UpperColumnSupports, OverTheJointOfTwoBeamsOnOneLineBothSidesAreFollowed) {
  const auto sill = member("sill", {0, 0, 540}, {6000, 0, 540});
  ASSERT_TRUE(m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump()));
  member("column", {1000, 0, 540}, {1000, 0, 2880}, 105);
  member("column", {5000, 0, 540}, {5000, 0, 2880}, 105);
  const auto a = member("rim_beam", {0, 0, 3000}, {3000, 0, 3000});
  const auto b = member("rim_beam", {3000, 0, 3000}, {6000, 0, 3000});
  const auto upper = member("column", {3000, 0, 3000}, {3000, 0, 5600}, 105);
  const json r = row(upper);
  EXPECT_EQ(r["status"], "on_beam") << r.dump();
  const std::string path = r["path"];
  EXPECT_NE(path.find("継ぎ目の上"), std::string::npos) << path;
  EXPECT_NE(path.find("支えの間 4000 mm"), std::string::npos) << path;
  ASSERT_EQ(r["carried_by"].size(), 2u);
  EXPECT_TRUE((r["carried_by"][0] == a && r["carried_by"][1] == b) || (r["carried_by"][0] == b && r["carried_by"][1] == a));
  // A beam beside it on another line (500 away) is not one of its pieces.
  member("rim_beam", {0, 500, 3000}, {6000, 500, 3000});
  EXPECT_EQ(row(upper)["carried_by"].size(), 2u);
}

// On a beam that is itself carried by beams (a 床梁 from one 胴差 to the other): each end is followed on to the
// columns that hold those: on_beam, every beam on the way named.
TEST_F(UpperColumnSupports, ABeamCarriedByBeamsIsFollowed) {
  frame();
  const auto upper = member("column", {3000, 1500, 3000}, {3000, 1500, 5600}, 105);
  const json r = row(upper);
  EXPECT_EQ(r["status"], "on_beam") << r.dump();
  const std::string path = r["path"];
  EXPECT_NE(path.find("床梁"), std::string::npos) << path;
  EXPECT_NE(path.find("胴差"), std::string::npos) << path;
  EXPECT_NE(path.find("支えの間 3000 mm"), std::string::npos) << path;
  EXPECT_EQ(r["carried_by"].size(), 3u) << r.dump();  // the 床梁 and the two 胴差
  // One of the 胴差 without its columns: the 床梁 is held on one side only.
  ASSERT_TRUE(m.remove({ground[1][0], ground[1][1]}));
  const json one = row(upper);
  EXPECT_EQ(one["status"], "missing") << one.dump();
  EXPECT_NE(one["reason"].get<std::string>().find("片側にしか"), std::string::npos) << one.dump();
}

// Stage 8's row counts the columns carried by beams as held by the shapes, says that the beams' sizes are not looked
// at, and lists the ones whose way down is broken as the ones to look at. Nothing in the model changes.
TEST_F(UpperColumnSupports, TheFoundationStageTellsTheWayDown) {
  frame();
  const auto direct = member("column", {1000, 0, 3000}, {1000, 0, 5600}, 105);
  const auto between = member("column", {2000, 0, 3000}, {2000, 0, 5600}, 105);
  const auto before = serializeDocument(m.document());
  const auto find = [&] {
    for (const auto& c : permitFoundationChecks(m.document()))
      if (c.item == "土台・柱の支え") return c;
    return PermitCheck{};
  };
  PermitCheck c = find();
  EXPECT_EQ(serializeDocument(m.document()), before);
  EXPECT_EQ(c.state, "形の上で支えあり") << c.details;
  EXPECT_NE(c.details.find("梁で受ける（上の階の柱） 1"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("梁の大きさ（曲げ・せん断・たわみ）は、"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("支えの間 4000 mm"), std::string::npos) << c.details;
  EXPECT_TRUE(c.targets.empty());
  bool told = false;
  for (const auto& other : permitFoundationChecks(m.document()))
    told = told || (other.item == "まだ確かめていない事" && other.details.find("上の階の柱を受ける梁の大きさ") != std::string::npos);
  EXPECT_TRUE(told);
  const auto beyond = member("column", {5800, 0, 3000}, {5800, 0, 5600}, 105);
  c = find();
  EXPECT_EQ(c.state, "要確認");
  ASSERT_EQ(c.targets.size(), 1u);
  EXPECT_EQ(c.targets[0], beyond);
  EXPECT_NE(c.details.find("片側にしか"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("上の階の柱"), std::string::npos) << c.details;
  (void)direct;
  (void)between;
}
