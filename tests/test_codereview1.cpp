// Lane codereview1 (docs/lanes/codereview1.md): the review of the 14 lanes merged on 2026-12-24. Each test here failed before its
// fix: a result that said it was whole ("ok", "within") with something left out unsaid, or a file that ended the program.
// Every weight and strength not in a table is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>

#include "../src/core/src/DrawHiddenJobs.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/GroundStress.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/SeismicLoad.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "計算テストの仮の値";

struct CodeReview1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl1 = 0, fl2 = 0, eave = 0;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static std::string kind(const Object& o) { return o.attributes.count("kind") ? o.attributes.at("kind") : std::string(); }
  double level(const json& frame, const char* key) const {
    if (!frame.at("levels").contains(key)) return 0;
    const std::string id = frame.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    return 0;
  }
  void wall(const json& points, double base, double top) {
    ok("create_wall", {{"points", points}, {"type", "exterior_lath_mortar"}, {"height", top - base}, {"base", base}});
  }
  static json ring(double w, double d) { return json::array({{0, 0}, {w, 0}, {w, d}, {0, d}, {0, 0}}); }
  // 8 x 6 bays, a gable roof, outer walls on every storey; `fitted`: the frame is made again after the roof (its 小屋組 fits it).
  void house(int storeys, bool roofed = true, bool fitted = true) {
    const json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", storeys}};
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    fl1 = level(first, "first_fl"), fl2 = level(first, "second_fl"), eave = level(first, "eave_top");
    if (roofed) {
      const json made = ok("create_roof", {{"outline", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}}}, {"height", eave}, {"pitch", 4}, {"eave", 600},
                                           {"gable_eave", 450}, {"kind", "gable"}});
      ok("set_roof_type", {{"ids", json::array({made.at("id")})}, {"type", "metal_standing_seam"}});
    }
    wall(ring(8 * M, 6 * M), fl1, storeys == 2 ? fl2 : eave);
    if (storeys == 2) wall(ring(8 * M, 6 * M), fl2, eave);
    if (fitted) ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  json weigh() {
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                      {"floor_upper", {{"row", "floor_board"}}},
                                      {"purlin", {{"row", "purlin_2m"}}},
                                      {"floor_beam_upper", {{"row", "floor_beam_4m"}}},
                                      {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kFake}}}}}});
    const std::string s = ok("create_polygon", {{"points", {{-9000, -9000, 0}, {20000, -9000, 0}, {20000, 20000, 0}, {-9000, 20000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
    ok("set_site_region", {{"accept", {"seismic_z"}}});
    return ok("set_seismic_inputs", {{"soft_ground", false}, {"height_m", 7}, {"heavy_snow", {{"is", false}, {"source", kFake}}},
                                     {"others", {{"roof_frame", {{"value", 5000}, {"source", kFake}}}}}});
  }
  std::vector<ObjectId> wallsAt(double base) {
    std::vector<ObjectId> out;
    for (const auto& o : m.document().objects())
      if (kind(o) == "wall" && std::abs(m.document().worldBounds(o).CornerMin().Z() - base) < 5) out.push_back(o.id);
    return out;
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b;
    s.section.width = width, s.section.depth = depth > 0 ? depth : width;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  json checked(const std::string& id) {
    const json all = json::parse(memberChecks(m.document()));
    for (const auto& b : all.at("members"))
      for (const auto& piece : b.at("ids"))
        if (piece == id) return b;
    ADD_FAILURE() << "no member " << id;
    return json();
  }
  static json caseOf(const json& member, const char* id) {
    for (const auto& c : member.at("cases"))
      if (c.at("case") == id) return c;
    return json();
  }
  // A 6000 x 4000 room; the roof (3/10) over it.
  std::string shed() {
    const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"kind", "shed"}, {"height", 3000},
                                                {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
    ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", kFake}}}});
    return roof;
  }
};
json force(double n, double mm, double q) { return {{"n_kn", n}, {"m_knm", mm}, {"q_kn", q}}; }
}  // namespace

// The whole house is worked out: what the tests below take something away from.
TEST_F(CodeReview1, SeismicTheWholeHouseIsWorkedOut) {
  house(2);
  const json r = weigh();
  EXPECT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  EXPECT_EQ(r.at("storeys").size(), 2u);
}

// A wall of the 2nd storey left out: the walls do not close, its floor area is not read. The house was worked out as one storey, 「ok」.
TEST_F(CodeReview1, SeismicAStoreyWhoseWallsDoNotCloseIsNamed) {
  house(2);
  weigh();
  ok("delete", {{"ids", {wallsAt(fl2).front()}}});
  const json r = ok("seismic_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("2FL"), std::string::npos) << r.at("missing").dump();
}
TEST_F(CodeReview1, SeismicAHouseWithoutItsRoofIsNotWhole) {
  house(1, false);
  const json r = weigh();
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("屋根"), std::string::npos) << r.at("missing").dump();
}
// The same weights for the wall quantity (seismicStoreyLoads): the top storey says that its roof is not there.
TEST_F(CodeReview1, SeismicTheStoreyLoadsNameTheRoofThatIsNotThere) {
  house(2, false);
  weigh();
  const json r = json::parse(seismicStoreyLoads(m.document(), {{"1", "1FL", fl1, 40}, {"2", "2FL", fl2, 40}}));
  EXPECT_EQ(r.at("storeys").at(0).at("missing").dump().find("屋根"), std::string::npos) << r.at("storeys").at(0).at("missing").dump();
  EXPECT_NE(r.at("storeys").at(1).at("missing").dump().find("屋根"), std::string::npos) << r.at("storeys").at(1).at("missing").dump();
}
// No 桁・小屋梁・母屋 in the model: the weight of the 小屋組 was 0 and nothing said it.
TEST_F(CodeReview1, SeismicARoofWithoutItsFrameIsNamed) {
  house(1);
  weigh();
  json ids = json::array();
  for (const auto& o : m.document().objects())
    if (const std::string k = kind(o); k == "eave_beam" || k == "roof_beam" || k == "roof_post" || k == "purlin" || k == "ridge") ids.push_back(o.id);
  ok("delete", {{"ids", ids}});
  json r = ok("seismic_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("小屋組"), std::string::npos) << r.at("missing").dump();
  // Lane codereview3: 0 for every storey's 小屋組 is no answer for this one (it took a main roof's away with it); the weight given
  // with the storey, its source saying 「小屋組」, is.
  r = ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 0}, {"source", kFake}}}}}});
  EXPECT_EQ(r.at("status"), "not_evaluated");
  const std::string storey = r.at("storeys").at(0).at("name");
  r = ok("set_seismic_inputs", {{"storeys", {{storey, {{"extra_kn", 4.5}, {"extra_source", "計算テストの仮の値"}}}}}});
  EXPECT_EQ(r.at("status"), "not_evaluated") << "the source does not say what it is";
  r = ok("set_seismic_inputs", {{"storeys", {{storey, {{"extra_kn", 4.5}, {"extra_source", "小屋組の自重（計算テストの仮の値）"}}}}}});
  EXPECT_EQ(r.at("status"), "ok") << r.at("missing").dump();
}
// A wall that stands lower than the 1st floor (a 土間, a garage) was in no storey at all.
TEST_F(CodeReview1, SeismicAWallFromBelowTheFirstFloorIsWeighed) {
  house(1);
  const std::vector<SeismicStorey> storeys = {{"1", "1FL", fl1, 40}};
  const auto total = [&] {
    double a = 0;
    for (const auto& w : seismicWallShares(m.document(), storeys)) a += w.areaM2;
    return a;
  };
  const double before = total();
  wall(json::array({{0, 9000}, {4000, 9000}}), fl1 - 400, eave);
  EXPECT_NEAR(total() - before, 4 * (eave - fl1 + 400) / 2 / 1000, 0.02);
  // A wall that ends at the floor (a basement's) is not the 1st storey's.
  const double with = total();
  wall(json::array({{0, 12000}, {4000, 12000}}), fl1 - 2000, fl1);
  EXPECT_NEAR(total(), with, 1e-9);
}

// Levels 1FL and 3FL: the 2nd storey's was not in the answer, and the answer was 「ok」.
TEST_F(CodeReview1, WindAStoreyWithoutItsLevelIsNamed) {
  house(2);
  weigh();
  ok("set_site_region", {{"accept", {"wind_v0"}}});
  EXPECT_EQ(ok("set_wind_load", {{"roughness", "III"}, {"source", kFake}}).at("status"), "ok");
  json levels = json::array();
  for (const auto& l : m.levels()) levels.push_back({{"id", l.id}, {"name", std::abs(l.elevation - fl2) < 1 && l.name.find("2FL") != std::string::npos ? "3FL" : l.name}, {"elevation", l.elevation}});
  ok("set_levels", {{"levels", levels}});
  const json r = ok("wind_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("2階"), std::string::npos) << r.at("missing").dump();
}

// 函館市: 多雪区域 by 1 m or more, 0.7 m the candidate. Not confirmed: not known.
TEST_F(CodeReview1, MemberTheSnowRegionIsNotTakenFromAValueNotConfirmed) {
  ok("set_project_outline", {{"items", {{"address", "北海道函館市架空町1番1"}}}});
  member("column", {0, 0, 0}, {0, 0, 2700}, 105);
  json r = json::parse(memberChecks(m.document()));
  EXPECT_TRUE(r.at("snow").at("region").is_null()) << r.at("snow").dump();
  // the depth typed is 1 m or more: not 「多雪区域でない」 by the 0.7 m
  ok("set_site_region", {{"accept", {"snow"}}});
  r = json::parse(memberChecks(m.document()));
  EXPECT_EQ(r.at("snow").at("region"), "general") << r.at("snow").dump();
  ok("set_member_check", {{"snow", {{"depth_cm", 120}, {"source", kFake}}}});
  r = json::parse(memberChecks(m.document()));
  EXPECT_NE(r.at("snow").at("region"), "general") << r.at("snow").dump();
}

// 対称異等級 E105-F300: Fb 30 in the laminating direction, 21.6 across it (告示1024号 第三). The way the column bends is not known.
TEST_F(CodeReview1, MemberAGlulamColumnsBendingTakesTheLowerWay) {
  const auto id = member("column", {0, 0, 0}, {0, 0, 2700}, 120);
  const double Z = 120.0 * 120 * 120 / 6, f = 25;  // N/mm² at the short term, between 2/3 x 21.6 and ... x 30
  ok("set_member_check", {{"column_timber", {{"row", "glulam/sym/E105-F300"}, {"lamina", "sugi"}}}, {"snow", {{"region", "general"}}},
                          {"forces", {{"role:column", {{"gp", force(0, 0, 0)}, {"s", force(0, 0, 0)}, {"w", force(0, f * 2 / 3 * Z / 1e6, 0)}, {"k", force(0, 0, 0)}, {"source", kFake}}}}}});
  const json wind = caseOf(checked(id), "short_wind");
  EXPECT_EQ(wind.at("status"), "over") << wind.dump();
}

// A roof no 母屋・棟木・桁 is found for: its load is on no beam. The 小屋梁 under it read 「within」 without it.
TEST_F(CodeReview1, MemberABeamUnderARoofThatRestsOnNothingIsNotWithin) {
  shed();
  for (const double x : {0.0, 3000.0, 6000.0}) {
    for (const double y : {0.0, 4000.0}) member("column", {x, y, 540}, {x, y, 2760}, 105);
    member("roof_beam", {x, 0, 3000}, {x, 4000, 3000}, 120, 240);
  }
  const json all = json::parse(memberChecks(m.document()));
  int beams = 0;
  for (const auto& b : all.at("members")) {
    if (b.at("group") != "beam") continue;
    ++beams;
    EXPECT_NE(b.at("long_status"), "within") << b.at("text");
  }
  EXPECT_EQ(beams, 3);
  const json check = ok("check_beams");
  EXPECT_EQ(check.at("counts").at("within"), 0) << check.at("counts").dump();
}

// A 母屋 held in one place only: it is not worked out, and the beam under its 束 did not say its load was missing.
TEST_F(CodeReview1, MemberABeamUnderAMemberWithOneSupportIsNotWithin) {
  shed();
  for (const double y : {0.0, 4000.0}) {
    for (const double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760}, 105);
    member("eave_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
  }
  const auto tie = member("roof_beam", {3000, 0, 3000}, {3000, 4000, 3000}, 120, 240);
  const auto purlin = member("purlin", {0, 2000, 3500}, {6000, 2000, 3500}, 105, 105);
  member("roof_post", {3000, 2000, 3000}, {3000, 2000, 3500 - 105}, 105);
  EXPECT_EQ(checked(purlin).at("long_status"), "not_evaluated");
  EXPECT_EQ(checked(tie).at("long_status"), "not_evaluated") << checked(tie).at("text");
}

// A file whose settings are of other kinds than the app writes: an answer, not the end of the program.
TEST_F(CodeReview1, SettingsOfAnotherShapeInAFileAreAnswered) {
  house(1);
  weigh();
  const json whole = json::parse(serializeDocument(m.document()));
  const auto opened = [&](const char* key, const std::string& value, const std::function<void(const Document&)>& ask) {
    json file = whole;
    file[key] = value;
    Document d;
    if (!deserializeDocument(file.dump(), d)) return;  // refused: an answer too
    EXPECT_NO_THROW(ask(d)) << key << " " << value;
  };
  for (const char* v : {R"({"ground":{"use":"none_such"}})", R"({"ground":{"use":5}})", R"({"ground":5})", R"({"rebar":[1]})", R"({"concrete":{"fc":"x"}})"})
    opened("groundStress", v, [](const Document& d) { groundStressReport(d); });
  for (const char* v : {R"({"soil":{"type":"x"}})", R"({"soil":5})", R"({"storeys":[1]})", R"({"others":{"roof_frame":5}})", R"({"heavy_snow":{"is":3}})"})
    opened("seismicInputs", v, [](const Document& d) { seismicForce(d); });
  for (const char* v : {R"({"snow":5})", R"({"snow":{"no_guards":"x","region":"general","depth_cm":30}})", R"({"forces":[1]})", R"({"forces":{"role:column":5}})",
                        R"({"column_timber":[2]})", R"({"wet":{"a":1}})"})
    opened("memberCheck", v, [](const Document& d) { memberChecks(d); });
}

// A worker program that stops listening between two jobs: the drawing is worked out here. On Linux the write to it was a signal
// that ended the whole program.
#ifndef _WIN32
TEST_F(CodeReview1, DrawingAWorkerThatStopsListeningDoesNotEndTheProgram) {
  const std::string path = testing::TempDir() + "codereview1_worker.sh";
  std::ofstream(path) << "#!/bin/sh\nread -r line\nexec 0<&-\necho 'SBRHLR 1'\nsleep 0.3\n";
  std::filesystem::permissions(path, std::filesystem::perms::owner_all);
  const std::vector<std::string> jobs(6, "no such job, any bytes");
  {
    draw::detail::WorkerPool pool(path, 1);
    ASSERT_TRUE(pool.usable());
    std::vector<draw::detail::WorkerPool::Ticket> tickets;
    for (const auto& j : jobs) tickets.push_back(pool.submit(j));
    std::this_thread::sleep_for(std::chrono::milliseconds(200));  // the worker is given one after another
    for (const auto& t : tickets) EXPECT_EQ(pool.answer(t), "");
  }
  std::filesystem::remove(path);
}
#endif
