// Lane outerface2 (docs/lanes/outerface2.md): with the outline's timbers set to the columns' outer faces, what they came into inside
// the house is made clear of them (a stair, a ceiling), and set back it is whole again. A house on the lines has nothing of it.
#include <gtest/gtest.h>

#include <BRepAlgoAPI_Common.hxx>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct OuterFace2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json last;
  json run(const std::string& command, const json& args = json::object()) {
    return last = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void outer(const char* how) {
    json args = {{"outer_beams", how}};
    const json preview = ok("align_outer_beams", args);
    args["preview"] = false, args["expected_revision"] = preview.value("revision", -1);
    ok("align_outer_beams", args);
  }
  double level(const std::string& suffix) {
    for (const auto& l : m.document().settings().levels)
      if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) return l.elevation;
    ADD_FAILURE() << "no level " << suffix;
    return 0;
  }
  ObjectId south;  // of the first storey
  void house() {
    ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"outer_beams", "centre"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const double fl1 = level("1FL"), fl2 = level("2FL");
    const json ring = json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    for (const auto& o : m.document().objects())
      if (attr(o, "kind") == "wall" && m.document().worldBounds(o).CornerMax().Y() < 300) south = o.id;
  }
  static std::string attr(const Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  }
  const Object* only(const std::string& kind) const {
    for (const auto& o : m.document().objects())
      if (attr(o, "kind") == kind) return &o;
    return nullptr;
  }
  double vol(const std::string& kind) const { return only(kind) ? geom::volume(m.document().worldShape(*only(kind))) : -1; }
  // mm3 of the timbers of the outline inside the thing
  double into(const std::string& kind) const {
    double v = 0;
    const Object* thing = only(kind);
    if (!thing) return -1;
    const TopoDS_Shape a = m.document().worldShape(*thing);
    for (const auto& o : m.document().objects()) {
      const std::string k = attr(o, "kind");
      if ((k != "rim_beam" && k != "eave_beam" && k != "through_column" && k != "sill") || o.shape.IsNull()) continue;
      BRepAlgoAPI_Common c(a, m.document().worldShape(o));
      if (c.IsDone() && !c.Shape().IsNull()) v += std::abs(geom::volume(c.Shape()));
    }
    return v;
  }
  // Beside the south wall: its edge `off` from the grid line, along it up to the second floor.
  ObjectId stair(double width, double off = 62) {
    const double fl1 = level("1FL"), fl2 = level("2FL"), y = off + width / 2;
    return ok("create_stair", {{"path", {{1000, y}, {4600, y}}}, {"base", fl1}, {"rise", fl2 - fl1}, {"width", width}}).at("id");
  }
};
}  // namespace

TEST_F(OuterFace2, AStairIsCutAtTheTimbersFaceAndItsWidthIsTold) {
  house();
  const ObjectId id = stair(780);
  const double whole = vol("stair");
  EXPECT_LT(into("stair"), 1);
  EXPECT_NEAR(ok("stair_info", {{"id", id}}).at("clear_width").get<double>(), 780, 0.01);
  const auto steps = m.history().revision();
  outer("column_face");
  EXPECT_NE(last.dump().find("5.5 mm 欠きました（有効な幅 774.5 mm）"), std::string::npos) << last.dump().substr(0, 3000);
  EXPECT_LT(into("stair"), 1);
  EXPECT_LT(vol("stair"), whole - 1000);
  // Lane outerdefault1: the plan's note has the same figure as the table and the details (it said 775).
  std::string plan;
  for (const std::string& n : planSheetNotes(m.document(), level("1FL"))) plan += n + "\n";
  EXPECT_NE(plan.find("有効幅 774.5 mm"), std::string::npos) << plan;
  const json info = ok("stair_info", {{"id", id}});
  EXPECT_NEAR(info.at("width").get<double>(), 780, 1e-6);  // the drawn width is not changed
  EXPECT_NEAR(info.at("clear_width").get<double>(), 774.5, 0.01);
  EXPECT_NEAR(info.at("notched_mm").get<double>(), 5.5, 0.01);
  EXPECT_GT(m.history().revision(), steps);
  // Changed, it is cut again; one step undone takes both back.
  ok("change_stair", {{"id", id}, {"width", 776}});  // about its middle: 64 from the line
  EXPECT_NEAR(ok("stair_info", {{"id", id}}).at("clear_width").get<double>(), 772.5, 0.01);
  EXPECT_LT(into("stair"), 1);
  ok("undo");
  EXPECT_NEAR(ok("stair_info", {{"id", id}}).at("clear_width").get<double>(), 774.5, 0.01);
  // Moved off the wall: whole. Moved back: cut.
  ok("move", {{"ids", {id}}, {"vector", {0, 100, 0}}});
  EXPECT_NEAR(vol("stair"), whole, 1);
  ok("move", {{"ids", {id}}, {"vector", {0, -100, 0}}});
  EXPECT_LT(into("stair"), 1);
  outer("centre");
  EXPECT_NEAR(vol("stair"), whole, 1);
  EXPECT_EQ(only("stair")->attributes.count("stair_notch"), 0u);
  EXPECT_EQ(attr(*only("stair"), "stair_spec").find("notched"), std::string::npos);
}

TEST_F(OuterFace2, AStairLeftUnderTheLawsWidthIsToldWithTheMm) {
  house();
  const ObjectId id = stair(752);
  outer("column_face");
  const std::string said = last.dump();
  EXPECT_NE(said.find("要確認：住宅の階段の幅 750 mm に 3.5 mm 足りません"), std::string::npos) << said.substr(0, 3000);
  bool ng = false;
  const json info = ok("stair_info", {{"id", id}});
  for (const auto& c : info.at("checks"))
    if (c.at("item") == "width") ng = c.at("state") == "ng";
  EXPECT_TRUE(ng);
}

// One drawn into the timber already is not what this is for: it stays, and is told as before.
TEST_F(OuterFace2, AStairInTheTimberFromTheStartIsNotTouched) {
  house();
  stair(780, 50);
  const double whole = vol("stair"), before = into("stair");
  EXPECT_GT(before, 1000);
  outer("column_face");
  EXPECT_NEAR(vol("stair"), whole, 1);
}

TEST_F(OuterFace2, ACeilingEndsAtTheTimbersFace) {
  house();
  const double fl1 = level("1FL"), fl2 = level("2FL");
  const std::string room = ok("create_room", {{"at", {3 * M, 2 * M}}, {"base", fl1}, {"name", "居間"}}).at("id");
  ok("set_room_finish", {{"id", room}, {"ceiling_height", fl2 - fl1 - 150}});  // at the 胴差's height
  ok("make_ceilings");
  ASSERT_TRUE(only("ceiling"));
  const double whole = vol("ceiling"), before = into("ceiling");
  outer("column_face");
  EXPECT_LE(into("ceiling"), before + 1);
  if (before < 1) EXPECT_LT(vol("ceiling"), whole - 1000);
  outer("centre");
  EXPECT_NEAR(vol("ceiling"), whole, 1);
  EXPECT_EQ(only("ceiling")->attributes.count("ceiling_beside"), 0u);
}

// A window close by the corner: the corner's column comes 7.5 mm nearer. The window is not moved and nothing is hushed: the frame's
// answer reads the room by the column where it stands, and the column the opening's edge lies in now is listed.
TEST_F(OuterFace2, AWindowBesideTheCornerIsReadByTheColumnWhereItStands) {
  house();
  const double fl1 = level("1FL");
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {62 + 390, 0, fl1 + 1450}}, {"width", 780}, {"height", 1100}, {"sill", 900}});
  const auto edges = [&] {
    int n = 0;
    for (const auto& x : membersThroughOpenings(m.document()).members) n += x.edge;
    return n;
  };
  ObjectId frame;
  for (const auto& o : m.document().objects())
    if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
  const auto between = [&](const char* how) {
    const json r = ok("generate_frame", {{"replace", frame}, {"inputs", {{"outer_beams", how}, {"opening_hosts", {south}}}}, {"preview", true}});
    const json fits = r.value("opening_fits", json::array());
    return fits.empty() ? -1.0 : fits[0].value("between_columns", -1.0);
  };
  const double onLine = between("centre");
  ASSERT_GT(onLine, 0);
  EXPECT_NEAR(between("column_face"), onLine - 7.5, 0.01);
  const int before = edges();
  outer("column_face");
  EXPECT_EQ(edges(), before + 1);
}

TEST_F(OuterFace2, AHouseOnTheLinesHasNothingOfIt) {
  house();
  stair(780);
  outer("centre");
  for (const auto& o : m.document().objects()) {
    EXPECT_EQ(o.attributes.count("stair_notch") + o.attributes.count("ceiling_beside") + o.attributes.count("member_anchor_side"), 0u) << o.name;
  }
}
