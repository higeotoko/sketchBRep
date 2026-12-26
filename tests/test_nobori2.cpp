// Lane nobori2 (docs/406 その 22, docs/lanes/nobori2.md): checking the 登り梁 frame. A 登り梁 is one 6 m piece (a joint
// only when longer); a 登り梁 zone gets 火打ち at the 桁's outer corners (令46条3項・平28国交告691号 一) and 転び止め between
// the 登り梁 (振れ止め); check_frame NOB-01..06 read the frame as it is (both ends carried, the 棟木 carried at each grid
// crossing, the corners' 火打ち, the 転び止め, the joints' fastening, the interior columns' notice). Houses of several
// forms (切妻・寄棟・片流れ, a 下屋), none an example; a 和小屋 frame reads as before.
#include <gtest/gtest.h>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Nobori2Test : testing::Test {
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
    ADD_FAILURE() << key;
    return 0;
  }
  // the 火打ち of the 登り梁 zones (a one-storey house's floor has its own)
  std::vector<const Object*> roofBraces() const {
    std::vector<const Object*> out;
    for (const auto* o : ofKind("horizontal_brace"))
      if (o->attributes.at("frame_key").find("/nobori/") != std::string::npos) out.push_back(o);
    return out;
  }
  std::vector<const Object*> ofKind(const std::string& role) const {
    std::vector<const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.count("kind") && o.attributes.at("kind") == role &&
          !o.attributes.count("display_only") && !o.attributes.count("gable_wall"))  // lane roofframe: not the 妻小屋束
        out.push_back(&o);
    return out;
  }
  double house(int xBays, int yBays, json more = json::object()) {
    json inputs = {{"x_bays", xBays}, {"y_bays", yBays}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}};
    inputs.merge_patch(more);
    return level(frame(inputs), "eave_top");
  }
  std::string roof(double height, int xBays, int yBays, const std::string& kind, json more = json::object()) {
    json args = {{"outline", json::array({{0, 0}, {xBays * M, 0}, {xBays * M, yBays * M}, {0, yBays * M}})},
                 {"kind", kind}, {"height", height}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}};
    args.merge_patch(more);
    return call("create_roof", args).at("id");
  }
  json raiseAndRemake(const json& result) {
    for (const auto& z : result.value("noboribari", json::array()))
      if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) call("change_roof", z.at("roof_adjust").at("change_roof"));
    return frame();
  }
  json nobori(json more = json::object()) {
    json inputs = {{"roof_framing", "noboribari"}};
    inputs.merge_patch(more);
    return raiseAndRemake(frame(inputs));
  }
  json check(json rules) { return call("check_frame", {{"rules", rules}}); }
  static std::vector<json> rows(const json& report, const std::string& rule, const std::string& status = "") {
    std::vector<json> out;
    for (const auto& r : report.at("results"))
      if (r.at("rule") == rule && (status.empty() || r.at("status") == status)) out.push_back(r);
    return out;
  }
  static std::vector<json> rowsWith(const json& report, const std::string& rule, const std::string& reason) {
    std::vector<json> out;
    for (const auto& r : report.at("results"))
      if (r.at("rule") == rule && r.at("reason_code") == reason) out.push_back(r);
    return out;
  }
  int collisions() {
    const json r = check({"COM-01"});
    return static_cast<int>(rowsWith(r, "COM-01", "solid_intersection").size());
  }
  std::string say(const json& report) const {
    std::string s;
    for (const auto& r : report.at("results"))
      if (r.at("status") != "pass") {
        s += r.at("rule").get<std::string>() + " " + r.at("reason_code").get<std::string>() + " [";
        for (const auto& id : r.at("targets"))
          if (const auto* o = m.document().find(id.get<std::string>()); o && o->attributes.count("frame_key"))
            s += o->attributes.at("frame_key") + " ";
        s += "] " + r.at("measured").dump().substr(0, 400) + "\n";
      }
    return s;
  }
};
}  // namespace

// A 登り梁 is one 6 m piece: the 切妻 8×6's (about 4.5 m along the slope) are within it, no joint; a 6.4 m run (14 bays
// deep) is longer than 6 m: a joint mark and COM-03 says the joint is needed.
TEST_F(Nobori2Test, ASlopedBeamIsOneSixMetrePiece) {
  roof(house(12, 10), 12, 10, "gable");  // 4,550 + 600 of run at 4 寸: about 5.6 m along the slope
  nobori();
  const json r = check({"COM-03"});
  int sloped = 0;
  for (const auto* b : ofKind("sloped_beam")) {
    for (const auto& row : rows(r, "COM-03"))
      if (row.at("targets")[0] == b->id) {
        ++sloped;
        EXPECT_EQ(row.at("status"), "pass") << row.dump();
        EXPECT_EQ(row.at("required").at("stock_length"), 6000);
        EXPECT_EQ(row.at("required").at("basis"), "role_stock");
        EXPECT_GT(row.at("measured").at("length").get<double>(), 4000);  // longer than the frame's 4 m stock
        EXPECT_LT(row.at("measured").at("length").get<double>(), 6000);
      }
  }
  EXPECT_EQ(sloped, 26 + 4);  // lane ownerans1: + the 4 けらばの登り梁 (the verges at both gable ends, both slopes)
  const json t = call("take_off", json::object());
  bool seen = false;
  for (const auto& row : t.at("rows"))
    if (row.value("role", std::string()) == "sloped_beam") {
      seen = true;
      EXPECT_EQ(row.at("stock_length_mm"), 6000);
      EXPECT_FALSE(row.at("joint_required").get<bool>());
    }
  EXPECT_TRUE(seen);
}

TEST_F(Nobori2Test, ALongerSlopedBeamIsJoined) {
  roof(house(16, 14), 16, 14, "gable");  // 6,370 + 600 of run: about 7.5 m
  nobori();
  const json r = check({"COM-03"});
  int over = 0;
  for (const auto* b : ofKind("sloped_beam"))
    for (const auto& row : rows(r, "COM-03"))
      if (row.at("targets")[0] == b->id && row.at("status") != "pass") {
        ++over;
        // Lane frame238 (A): joint marks that cut it within the 6 m stock make it "not evaluated" until the joint's
        // form and fastening are chosen (never a pass from the marks alone); otherwise a fail as before.
        EXPECT_EQ(row.at("reason_code"), row.at("status") == "fail" ? "joint_required" : "joint_specification_missing");
        EXPECT_GT(row.at("measured").at("length").get<double>(), 6000);
      }
  EXPECT_GT(over, 0);
  int marks = 0;  // the joint marks on them
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key") && o.attributes.at("frame_key").find("/sloped/") != std::string::npos &&
        o.attributes.at("frame_key").find("/joint/") != std::string::npos)
      ++marks;
  EXPECT_GT(marks, 0);
}

// The 切妻 8×6: both ends of every 登り梁 carried (the 桁, the 棟木); the 棟木 on the gable walls' 束 only: the seven
// crossings between are told (nobori7: as a span of 7,280, longer than 令84条's table); 火打ち at the four corners; 転び止め on every 登り梁; the
// joints with no product not evaluated, with one passing; no timbers in one another.
TEST_F(Nobori2Test, AGableHouseIsChecked) {
  roof(house(8, 6), 8, 6, "gable");
  const json made = nobori();
  EXPECT_EQ(roofBraces().size(), 4u);  // the roof's, at the 桁's corners
  EXPECT_EQ(ofKind("blocking").size(), 24u + 6);  // 8 bays × 2 eaves + 8 over the 棟木 (lane ownerans1: + the verges' 3 bays a side)
  const json r = check({"NOB-*"});
  const auto ends = rows(r, "NOB-01");
  EXPECT_EQ(ends.size(), 18u + 4);  // lane ownerans1: and the 4 けらばの登り梁, carried at both ends too
  EXPECT_EQ(rows(r, "NOB-01", "pass").size(), 18u + 4) << say(r);
  const auto ridge = rows(r, "NOB-02");
  ASSERT_EQ(ridge.size(), 1u) << say(r);
  // nobori7: the 棟木 spans 7,280 between the gable 束, longer than 令84条's もや table (4 m): not evaluated; the
  // crossings X1..X7 between are told, not failed
  EXPECT_EQ(ridge[0].at("status"), "not_evaluated");
  EXPECT_EQ(ridge[0].at("reason_code"), "span_beyond_load_table");
  EXPECT_EQ(ridge[0].at("measured").at("crossings_between").size(), 7u);
  EXPECT_EQ(ridge[0].at("measured").at("points").size(), 1u);
  EXPECT_NEAR(ridge[0].at("measured").at("max_span").get<double>(), 8 * M, 1);
  const auto corners = rowsWith(r, "NOB-03", "corner_braces_found");
  ASSERT_EQ(corners.size(), 1u) << say(r);
  EXPECT_EQ(corners[0].at("measured").at("corners").size(), 4u);
  EXPECT_EQ(rowsWith(r, "NOB-03", "reference_housing_performance").size(), 1u);
  EXPECT_EQ(rowsWith(r, "NOB-04", "blocking_found").size(), 1u) << say(r);
  EXPECT_TRUE(rows(r, "NOB-05", "pass").empty());
  EXPECT_FALSE(rowsWith(r, "NOB-05", "fastening_missing").empty());
  EXPECT_TRUE(rows(r, "NOB-06", "not_evaluated").empty()) << say(r);  // no column under the 棟木
  EXPECT_EQ(collisions(), 0);
  // the eave's product given: that end passes (令47条・告示1460号 三号 asks for the fastening, not the form)
  frame({{"noboribari", {{"eave_hardware", "登り梁金物（桁側）"}}}});
  const json g = check({"NOB-05"});
  bool eave = false;
  for (const auto& row : rows(g, "NOB-05", "pass")) eave |= row.at("measured").at("joint").get<std::string>().rfind("eave:", 0) == 0;
  EXPECT_TRUE(eave) << say(g);
}

// Columns under the 棟木 (棟持ち柱): the crossings over them are carried; the columns get the load notice (NOB-06).
TEST_F(Nobori2Test, ColumnsUnderTheRidgeCarryItAndAreNoticed) {
  roof(house(8, 6, {{"columns", json::array({{2, 3}, {4, 3}, {6, 3}})}}), 8, 6, "gable");
  nobori();
  const json r = check({"NOB-02", "NOB-06"});
  const auto ridge = rows(r, "NOB-02");
  ASSERT_EQ(ridge.size(), 1u) << say(r);
  EXPECT_EQ(ridge[0].at("status"), "pass") << say(r);  // nobori7: spans of 1,820 between supports
  EXPECT_EQ(ridge[0].at("measured").at("crossings_between").size(), 4u) << ridge[0].dump();  // X1, X3, X5, X7: told
  EXPECT_NEAR(ridge[0].at("measured").at("max_span").get<double>(), 2 * M, 1);
  const auto notice = rows(r, "NOB-06");
  ASSERT_EQ(notice.size(), 1u);
  EXPECT_EQ(notice[0].at("status"), "not_evaluated");
  EXPECT_EQ(notice[0].at("targets").size(), 3u);
}

// 寄棟 and 片流れ: the 配付け against the 隅木 and the 片流れ's top over its 母屋 are carried at both ends; the corners'
// 火打ち and the 転び止め are there; nothing in one another.
TEST_F(Nobori2Test, HipAndShedHousesAreChecked) {
  {
    roof(house(8, 6), 8, 6, "hip");
    nobori();
    const json r = check({"NOB-01", "NOB-03", "NOB-04"});
    EXPECT_TRUE(rows(r, "NOB-01", "fail").empty()) << say(r);
    EXPECT_EQ(rows(r, "NOB-01").size(), ofKind("sloped_beam").size());
    EXPECT_EQ(rowsWith(r, "NOB-03", "corner_braces_found").size(), 1u) << say(r);
    EXPECT_EQ(rowsWith(r, "NOB-04", "blocking_found").size(), 1u) << say(r);
    EXPECT_EQ(collisions(), 0) << say(check({"COM-01"}));
  }
  {
    Nobori2Test* self = this;
    self->frameId.clear();
    for (const auto& o : std::vector<Object>(m.document().objects()))
      if (o.parent.empty()) call("delete", {{"ids", json::array({o.id})}});
    roof(house(6, 4, {{"roof", "shed"}}), 6, 4, "shed", {{"fall", json::array({0, -1})}});
    nobori();
    const json r = check({"NOB-01", "NOB-03", "NOB-04"});
    EXPECT_FALSE(ofKind("sloped_beam").empty());
    EXPECT_EQ(rows(r, "NOB-01", "pass").size(), ofKind("sloped_beam").size()) << say(r);
    EXPECT_EQ(rowsWith(r, "NOB-03", "corner_braces_found").size(), 1u) << say(r);
    EXPECT_EQ(collisions(), 0);
  }
}

// A 下屋 of 登り梁 against the upper storey's wall: its 登り梁 are carried at both ends, its corners braced (only the
// corners under the 下屋's roof), nothing in one another; the 2-storey main roof stays 和小屋.
TEST_F(Nobori2Test, ALeanToIsChecked) {
  json r = frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                  {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
  const double low = level(r, "second_fl");
  call("create_roof", {{"outline", json::array({{0, 4 * M}, {8 * M, 4 * M}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "shed"},
                       {"height", low}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"fall", json::array({0, 1})},
                       {"wall_sides", json::array({0})}});
  raiseAndRemake(frame({{"roof_framing", {{"lower", "noboribari"}}}}));
  const json c = check({"NOB-01", "NOB-03", "NOB-04"});
  ASSERT_FALSE(ofKind("sloped_beam").empty());
  EXPECT_TRUE(rows(c, "NOB-01", "fail").empty()) << say(c);
  const auto corners = rows(c, "NOB-03");
  bool braced = false;
  for (const auto& row : corners)
    if (row.at("reason_code") == "corner_braces_found") braced = row.at("measured").at("corners").size() >= 2;
  EXPECT_TRUE(braced) << say(c);
  EXPECT_EQ(collisions(), 0);
}

// The choices: the roof's boards instead of 火打ち (no 火打ち made, NOB-03 not evaluated: 告示691号 二's 同等以上 is
// not read); no 転び止め (NOB-04 fails: 令46条3項 asks for a 振れ止め). Edits are read as they are: a 火打ち deleted is a
// corner without one; the 棟木's 束 deleted leaves it carried at one place.
TEST_F(Nobori2Test, ChoicesAndEditsAreRead) {
  roof(house(8, 6), 8, 6, "gable");
  nobori({{"noboribari", {{"diaphragm", "roof_sheathing"}, {"blocking", false}}}});
  EXPECT_TRUE(roofBraces().empty());
  EXPECT_TRUE(ofKind("blocking").empty());
  json r = check({"NOB-03", "NOB-04"});
  EXPECT_EQ(rowsWith(r, "NOB-03", "roof_sheathing_equivalence_not_evaluated").size(), 1u) << say(r);
  ASSERT_EQ(rowsWith(r, "NOB-04", "blocking_missing").size(), 1u);
  EXPECT_EQ(rowsWith(r, "NOB-04", "blocking_missing")[0].at("targets").size(), 18u + 4);  // lane ownerans1: + the 4 けらばの登り梁 (the verges at both gable ends, both slopes)
  // wrong choices are refused, nothing changes
  const auto before = m.history().revision();
  json bad = {{"inputs", {{"noboribari", {{"diaphragm", "plywood"}}}}}, {"preview", false}, {"replace", frameId}};
  call("generate_frame", bad, false);
  bad["inputs"] = {{"noboribari", {{"blocking", "yes"}}}};
  call("generate_frame", bad, false);
  EXPECT_EQ(m.history().revision(), before);
  // back to the defaults, then edits
  frame({{"noboribari", {{"diaphragm", nullptr}, {"blocking", nullptr}}}});
  ASSERT_EQ(roofBraces().size(), 4u);
  call("delete", {{"ids", json::array({roofBraces()[0]->id})}});
  r = check({"NOB-03"});
  const auto lacking = rowsWith(r, "NOB-03", "corner_brace_missing");
  ASSERT_EQ(lacking.size(), 1u) << say(r);
  EXPECT_EQ(lacking[0].at("measured").at("lacking").size(), 1u);
  EXPECT_EQ(lacking[0].at("measured").at("points").size(), 1u);
  const auto posts = ofKind("roof_post");
  ASSERT_EQ(posts.size(), 2u);
  call("delete", {{"ids", json::array({posts[0]->id})}});
  r = check({"NOB-02"});
  ASSERT_EQ(rows(r, "NOB-02").size(), 1u);
  EXPECT_EQ(rows(r, "NOB-02")[0].at("reason_code"), "fewer_than_two_supports") << say(r);
}

// A 和小屋 frame reads as before: no NOB rows unless asked for, no 火打ち or 転び止め in the roof; asked by name, they
// are not applicable.
TEST_F(Nobori2Test, AWagoyaFrameReadsAsBefore) {
  roof(house(8, 6), 8, 6, "gable");
  frame();
  EXPECT_TRUE(ofKind("blocking").empty());
  for (const auto* b : ofKind("horizontal_brace")) EXPECT_EQ(b->attributes.at("frame_key").find("nobori"), std::string::npos);
  const json all = call("check_frame", json::object());
  for (const auto& row : all.at("results")) EXPECT_NE(row.at("rule").get<std::string>().rfind("NOB-", 0), 0u) << row.dump();
  const json asked = check({"NOB-*"});
  for (const auto& row : asked.at("results")) EXPECT_EQ(row.at("status"), "not_applicable") << row.dump();
}
