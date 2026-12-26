// Lane nobori7 (docs/lanes/nobori7.md, nobori5 §4 B・B'): the supports of the 登り梁 frame read alike everywhere. A 棟木
// carried by 棟持ち柱 spans between them (no "unsupported" crossing between two supports); the raised columns are told
// with their length and section, and their section can be chosen; a raised column left out in an opening is told; a
// 棟木・母屋 run out past its last support (the verge) is a cantilever, not an end without support; the loads (工程 8) count
// the same supports as check_frame NOB-02. Houses that are not examples; a 和小屋 frame reads as before.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Nobori7Test : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json call(const std::string& command, json args, bool ok = true) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_EQ(r.value("ok", false), ok) << command << ": " << r.dump().substr(0, 600);
    return ok ? r.value("result", json::object()) : r;
  }
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  double level(const json& result, const char* key) const {
    const std::string id = result.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    return 0;
  }
  const Object* byKey(const std::string& key) const {
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key) return &o;
    return nullptr;
  }
  // A one-storey 切妻 house 8×6 with its roof, made of 登り梁 (the roof raised as asked).
  json gable(json more = json::object(), json nobori = json::object()) {
    json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}};
    inputs.merge_patch(more);
    const double eave = level(frame(inputs), "eave_top");
    call("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "gable"},
                         {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
    json r = frame({{"roof_framing", "noboribari"}, {"noboribari", nobori}});
    for (const auto& z : r.value("noboribari", json::array()))
      if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) call("change_roof", z.at("roof_adjust").at("change_roof"));
    return frame();
  }
  static json zone(const json& r) {
    for (const auto& z : r.value("noboribari", json::array()))
      if (z.value("status", std::string()) == "made") return z;
    return json::object();
  }
  static bool warns(const json& r, const std::string& text) {
    for (const auto& w : r.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  static int unsupportedPoints(const json& z) {
    int n = 0;
    for (const auto& u : z.at("unsupported")) n += u.contains("at");
    return n;
  }
  json check(json rules) { return call("check_frame", {{"rules", rules}}); }
  static std::vector<json> rows(const json& report, const std::string& rule) {
    std::vector<json> out;
    for (const auto& r : report.at("results"))
      if (r.at("rule") == rule) out.push_back(r);
    return out;
  }
  std::pair<int, double> purlinSupports() const {
    const auto roofs = construction::roofsToFit(m.document(), gp_Trsf());
    EXPECT_EQ(roofs.size(), 1u);
    return roofs.empty() ? std::pair<int, double>{0, 0} : roofPurlinSupports(m.document(), roofs.front());
  }
};
}  // namespace

// B2・B'6: 棟持ち柱 at X2・X4・X6: the 棟木 spans 1,820 between its supports. The frame says no crossing is unsupported
// (X1・X3・X5・X7 are spanned), check_frame NOB-02 passes on the distance between supports (令84条's もや table: 4 m),
// and the loads (工程 8) count the same supports: 1,820.
TEST_F(Nobori7Test, RidgePostsMakeSpansNotUnsupportedPoints) {
  const json r = gable({{"columns", json::array({{2, 3}, {4, 3}, {6, 3}})}});
  const json z = zone(r);
  ASSERT_FALSE(z.empty()) << r.dump().substr(0, 1500);
  EXPECT_EQ(unsupportedPoints(z), 0) << z.at("unsupported").dump();
  ASSERT_EQ(z.at("raised_columns").size(), 3u);
  bool ridge = false;
  for (const auto& s : z.at("ridge_spans"))
    if (s.at("role") == "ridge") {
      ridge = true;
      EXPECT_EQ(s.at("supports"), 5);  // the two gable 束 and the three columns
      EXPECT_NEAR(s.at("max_span").get<double>(), 2 * M, 1);
    }
  EXPECT_TRUE(ridge);
  EXPECT_FALSE(warns(r, "の支点間が"));
  const json c = check({"NOB-02"});
  ASSERT_EQ(rows(c, "NOB-02").size(), 1u);
  EXPECT_EQ(rows(c, "NOB-02")[0].at("status"), "pass") << rows(c, "NOB-02")[0].dump();
  EXPECT_EQ(rows(c, "NOB-02")[0].at("reason_code"), "span_within_load_table");
  EXPECT_EQ(rows(c, "NOB-02")[0].at("measured").at("crossings_between").size(), 4u);  // told, not failed
  const auto [purlins, widest] = purlinSupports();
  EXPECT_EQ(purlins, 1);
  EXPECT_NEAR(widest, 2 * M, 1);  // the 工程 8 loads' 支点間, the same as NOB-02's
}

// Only the gable walls' 束 under the 棟木: 7,280 between them. No crossing is "unsupported" (the 棟木 spans), but the
// span is longer than 令84条's table: the frame warns, NOB-02 is not evaluated, the loads say the same 7,280.
TEST_F(Nobori7Test, ALongRidgeSpanIsToldAsASpan) {
  const json r = gable();
  EXPECT_EQ(unsupportedPoints(zone(r)), 0);
  EXPECT_TRUE(warns(r, "の支点間が 7,280 mm"));
  const json c = check({"NOB-02"});
  ASSERT_EQ(rows(c, "NOB-02").size(), 1u);
  EXPECT_EQ(rows(c, "NOB-02")[0].at("status"), "not_evaluated");
  EXPECT_EQ(rows(c, "NOB-02")[0].at("reason_code"), "span_beyond_load_table");
  EXPECT_NEAR(rows(c, "NOB-02")[0].at("measured").at("max_span").get<double>(), 8 * M, 1);
  EXPECT_EQ(rows(c, "NOB-02")[0].at("measured").at("points").size(), 1u);  // the long span's middle
  EXPECT_NEAR(purlinSupports().second, 8 * M, 1);
}

// B3: the raised columns are told with their length and section; noboribari.ridge_post_section makes them 120 角
// (the others stay 105); one given in member_sections keeps its own; a section that is no column's is refused.
TEST_F(Nobori7Test, RaisedColumnsAreToldAndTheirSectionChosen) {
  json r = gable({{"columns", json::array({{2, 3}, {4, 3}, {6, 3}})}});
  EXPECT_TRUE(warns(r, "棟持ち柱"));
  EXPECT_TRUE(warns(r, "令43条"));
  const json first = zone(r);  // (a range-for over a member of a temporary would read it after it is gone)
  for (const auto& c : first.at("raised_columns")) {
    EXPECT_GT(c.at("length").get<double>(), c.at("top_before").get<double>() - 1000);
    EXPECT_EQ(c.at("section"), "TIMBER-105x105");
  }
  r = frame({{"noboribari", {{"ridge_post_section", "TIMBER-120x120"}}},
             {"member_sections", {{"column/6/3/1", "TIMBER-105x105"}}}});
  int wide = 0;
  const json chosen = zone(r);
  for (const auto& c : chosen.at("raised_columns")) wide += c.at("section") == "TIMBER-120x120";
  EXPECT_EQ(wide, 2) << zone(r).at("raised_columns").dump() << r.at("warnings").dump();  // X2・X4; X6 keeps its own
  const auto* post = byKey("column/4/3/1");
  ASSERT_TRUE(post);
  const auto box = m.document().worldBounds(*post);
  EXPECT_NEAR(box.CornerMax().X() - box.CornerMin().X(), 120, 0.5);
  const auto* other = byKey("column/1/0/1");  // an outer wall's column: its own section
  ASSERT_TRUE(other);
  const auto b2 = m.document().worldBounds(*other);
  EXPECT_NEAR(b2.CornerMax().X() - b2.CornerMin().X(), 105, 0.5);
  const auto before = m.history().revision();
  call("generate_frame", {{"inputs", {{"noboribari", {{"ridge_post_section", "TIMBER-105x240"}}}}}, {"preview", false}, {"replace", frameId}}, false);
  EXPECT_EQ(m.history().revision(), before);
}

// B'4: a door in the wall under the 棟木 at X4: the column there, raised, is left out (omit_columns_in_openings): it is
// no 棟持ち柱 in the result (omitted_in_openings), told, and the 棟木 spans X2〜X6.
TEST_F(Nobori7Test, ARaisedColumnLeftOutInAnOpeningIsTold) {
  json r = gable({{"columns", json::array({{2, 3}, {4, 3}, {6, 3}})}});
  const double fl = level(r, "first_fl");
  const auto walls = m.createWalls({{0, 3 * M, fl}, {8 * M, 3 * M, fl}}, 120, 2400);
  ASSERT_TRUE(walls) << walls.error();
  const auto door = m.placeOpeningAt(walls->front(), gp::DY(), gp_Pnt(4 * M, 3 * M, fl + 1000), 780, 2000, 0);
  ASSERT_TRUE(door) << door.error();
  r = frame({{"opening_hosts", {*door}}, {"omit_columns_in_openings", true}});
  const json z = zone(r);
  ASSERT_EQ(z.at("raised_columns").size(), 2u) << z.dump().substr(0, 1500);
  ASSERT_EQ(z.value("omitted_in_openings", json::array()).size(), 1u);
  EXPECT_EQ(z.at("omitted_in_openings")[0].at("column"), "column/4/3/1");
  EXPECT_TRUE(warns(r, "開口の中にあるので省きました"));
  EXPECT_FALSE(byKey("column/4/3/1"));
  const json c = check({"NOB-02", "NOB-06"});
  ASSERT_EQ(rows(c, "NOB-02").size(), 1u);
  EXPECT_NEAR(rows(c, "NOB-02")[0].at("measured").at("max_span").get<double>(), 4 * M, 1);
  ASSERT_EQ(rows(c, "NOB-06").size(), 1u);
  EXPECT_EQ(rows(c, "NOB-06")[0].at("targets").size(), 2u);  // the same columns as raised_columns
}

// B'5: the 棟木 runs out past the gable walls' 束 to the verge: its ends are cantilevers (pass, with the overhang and
// the span inside told), not ends without support. A beam end that has nothing under it and is no cantilever (one
// support) still fails.
TEST_F(Nobori7Test, VergeEndsAreCantilevers) {
  gable({{"columns", json::array({{4, 3}})}});
  const json c = check({"COM-02", "TMB-02"});
  const auto* ridge = [&]() -> const Object* {
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "ridge") return &o;
    return nullptr;
  }();
  ASSERT_TRUE(ridge);
  const std::string ridgeId = ridge->id;  // lane sameid1: `ridge` points into the objects: another one's after the delete below
  int ends = 0;
  for (const auto& rule : {"COM-02", "TMB-02"})
    for (const auto& row : rows(c, rule))
      if (row.at("targets")[0] == ridgeId) {
        ++ends;
        EXPECT_EQ(row.at("status"), "pass") << row.dump();
        EXPECT_EQ(row.at("reason_code"), "cantilever_end");
        EXPECT_GT(row.at("measured").at("cantilever").get<double>(), 300);
        EXPECT_NEAR(row.at("measured").at("back_span").get<double>(), 4 * M, 1);
      }
  EXPECT_EQ(ends, 4);  // two ends, two rules
  // the gable 束 under one end taken away: that end has one support left inside it, the other side's span is gone
  // (the one under the 棟木 by its place: which comes first in the model is not said; lane sameid1)
  for (const auto& o : std::vector<Object>(m.document().objects()))
    if (o.attributes.count("kind") && o.attributes.at("kind") == "roof_post" && m.document().worldBounds(o).CornerMin().X() < M &&
        std::abs(m.document().worldBounds(o).CornerMin().Y() + m.document().worldBounds(o).CornerMax().Y() - 6 * M) < 2) {
      call("delete", {{"ids", json::array({o.id})}});
      break;
    }
  const json d = check({"COM-02"});
  int cantilevers = 0, reaching = 0;
  for (const auto& row : rows(d, "COM-02"))
    if (row.at("targets")[0] == ridgeId) {
      cantilevers += row.at("reason_code") == "cantilever_end";
      reaching += row.at("reason_code") == "long_cantilever";
    }
  // still two supports (X4's column, the other 束): the far end runs out 450 past its 束, the near one 4,090 past the
  // column, longer than the 3,640 inside: not evaluated (its section decides)
  EXPECT_EQ(cantilevers, 1);
  EXPECT_EQ(reaching, 1);
}
