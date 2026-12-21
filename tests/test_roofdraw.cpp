// Lane roofdraw (docs/lanes/roofdraw.md): the roof frame's members lie under the top of the roof drawn over them
// (the rafters in its 垂木 layer, the 隅木 / 谷木 with their tops on the rafters'), so an elevation and the plan from
// above show the roofing, not the rafters; a member that does stand through is told by the drawing check; and the
// rafters' seats on their supports are not counted as timbers in one place.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include <BRep_Tool.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct RoofDraw : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId, roof;
  json call(const std::string& command, json args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  // A one-storey frame 8 x 6 bays with a roof of `kind` over it at the 桁's top, and the frame made again under it.
  void house(const std::string& kind, double pitch, const std::string& type, json inputs = json::object()) {
    json in = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}};
    in.update(inputs);
    const json first = frame(in);
    double eaves = 0;
    for (const auto& l : m.levels())
      if (l.id == first.at("levels").at("eave_top").get<std::string>()) eaves = l.elevation;
    in["roof_pitch"] = pitch / 10;
    roof = call("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", kind}, {"height", eaves},
                                {"pitch", pitch}, {"eave", 600}, {"gable_eave", 450}}).at("id");
    if (!type.empty()) call("set_roof_type", {{"ids", json::array({roof})}, {"type", type}});
    frame();
  }
  std::vector<const Object*> ofKind(const std::string& kind) const {
    std::vector<const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.count("kind") && o.attributes.at("kind") == kind && !o.shape.IsNull()) out.push_back(&o);
    return out;
  }
  // How far the member's highest corner is above / its lowest below the roof's top / underside (mm; <= 0: inside).
  std::pair<double, double> outOfRoof(const Object& o) const {
    const auto fits = construction::roofsToFit(m.document(), gp_Trsf());
    const auto spec = Modeler::roofSpecIn(m.document(), roof);
    double above = -1e300, below = -1e300;
    for (const auto& fit : fits) {
      if (fit.id != roof) continue;
      const TopoDS_Shape shape = m.document().worldShape(o);
      for (TopExp_Explorer e(shape, TopAbs_VERTEX); e.More(); e.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(e.Current()));
        const int k = fit.planeAt(p.X(), p.Y());
        if (k < 0) continue;
        const auto& plane = fit.planes[static_cast<std::size_t>(k)];
        const double under = plane.z(p.X(), p.Y()), top = under + spec->thickness * std::sqrt(1 + plane.slope() * plane.slope());
        above = std::max(above, p.Z() - top);
        below = std::max(below, under - p.Z());
      }
    }
    return {above, below};
  }
  int visibleLines(int side) {
    draw::ViewSpec spec = draw::elevationView(m.document(), side);
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << (view ? "" : view.error());
    int n = 0;
    if (view)
      for (const auto& item : view->items)
        if (item.pen == draw::Pen::Visible && (item.kind == draw::Item::Kind::Line || item.kind == draw::Item::Kind::Polyline)) ++n;
    return n;
  }
};
}  // namespace

// 切妻 with a build-up 73.4 thick (金属板・下葺き・野地板・垂木 60): the rafters (45 x 60) lie in its 垂木 layer: their
// underside on the roof's underside, their top under its top. They stood 9.5 mm through it.
TEST_F(RoofDraw, RaftersLieInTheRoofsRafterLayer) {
  house("gable", 4, "metal_standing_seam");
  const auto rafters = ofKind("rafter");
  ASSERT_GT(rafters.size(), 20u);
  for (const auto* r : rafters) {
    const auto [above, below] = outOfRoof(*r);
    EXPECT_LE(above, 0.01) << r->attributes.at("frame_key");
    EXPECT_LE(below, 0.01) << r->attributes.at("frame_key");
    EXPECT_GT(above, -15);  // 73.4 - 60: just under the 野地板, not somewhere lower
  }
  EXPECT_TRUE(construction::membersThroughRoofs(m.document()).empty());
  // The elevations show the same lines with the rafters as without them: the roofing covers them.
  const int south = visibleLines(0), east = visibleLines(1);
  std::vector<ObjectId> ids;
  for (const auto* r : rafters) ids.push_back(r->id);
  ASSERT_TRUE(m.remove(ids));
  EXPECT_EQ(visibleLines(0), south);
  EXPECT_EQ(visibleLines(1), east);
}

// A steep roof (10 寸) of the plain thickness, and a 寄棟 followed by the frame (隅木 105 deep: their tops with the
// rafters', hanging below): nothing stands through, and the frame's own check finds no timbers in one place: the
// rafters' seats on the 桁 and the purlins are counted as seats.
TEST_F(RoofDraw, SteepRoofsAndHipRaftersStayUnderTheRoofAndSeatsAreNotClashes) {
  house("gable", 10, "");
  for (const auto* r : ofKind("rafter")) EXPECT_LE(outOfRoof(*r).first, 0.01) << r->attributes.at("frame_key");
  EXPECT_TRUE(construction::membersThroughRoofs(m.document()).empty());
  call("change_roof", {{"id", roof}, {"kind", "hip"}, {"pitch", 4}});
  call("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  frame();
  ASSERT_EQ(ofKind("hip_rafter").size(), 4u);
  for (const char* kind : {"rafter", "hip_rafter", "ridge", "purlin"})
    for (const auto* r : ofKind(kind)) EXPECT_LE(outOfRoof(*r).first, 0.01) << r->attributes.at("frame_key");
  EXPECT_TRUE(construction::membersThroughRoofs(m.document()).empty());
  const auto checked = construction::checkFrame(m.document(), R"({"rules":["COM-01"]})");
  ASSERT_TRUE(checked) << checked.error();
  const json report = json::parse(*checked);
  int clashes = 0, seats = -1;
  for (const auto& r : report.at("results")) {
    if (r.value("rule", std::string()) != "COM-01") continue;
    if (r.value("reason", std::string()) == "solid_intersection") ++clashes;
    if (r.contains("measured") && r.at("measured").contains("rafter_seats")) seats = r.at("measured").at("rafter_seats").get<int>();
  }
  EXPECT_EQ(clashes, 0) << report.dump().substr(0, 1500);
  EXPECT_GT(seats, 20) << report.dump().substr(0, 1500);
}

// A rafter deeper than the roof's 垂木 layer (45 x 105 under a build-up with 60): it stands through, and the drawing
// check says so in words, with the members; with a roof thick enough it is gone.
TEST_F(RoofDraw, AMemberThroughTheRoofIsToldByTheDrawingCheck) {
  house("gable", 4, "metal_standing_seam", {{"sections", {{"rafter", "TIMBER-45x105"}}}});
  const auto found = construction::membersThroughRoofs(m.document());
  ASSERT_EQ(found.size(), 1u);
  EXPECT_EQ(found[0].roof, roof);
  EXPECT_EQ(found[0].members.size(), ofKind("rafter").size());
  EXPECT_NEAR(found[0].most, (105 - 73.4) * std::sqrt(1.16), 0.5);
  EXPECT_NE(found[0].text.find("屋根ふき材の下に隠れるはずの部材"), std::string::npos) << found[0].text;
  // The model's findings, not the scope's and the other laws' (lane otherlaw1: every house without those answers has them).
  const auto ofModel = [](const json& check) {
    json out = json::array();
    for (const auto& f : check.at("model"))
      if (const std::string k = f.value("kind", ""); k.rfind("check_scope", 0) != 0 && k != "other_law_unanswered") out.push_back(f);
    return out;
  };
  const json checked = call("check_drawing_set", json::object());
  ASSERT_EQ(ofModel(checked).size(), 1u) << checked.dump().substr(0, 600);
  EXPECT_EQ(ofModel(checked)[0].at("kind"), "frame_through_roof");
  EXPECT_GE(checked.at("total").get<int>(), 1);
  call("set_roof_type", {{"ids", json::array({roof})}, {"type", ""}});
  call("change_roof", {{"id", roof}, {"thickness", 150}});
  EXPECT_TRUE(construction::membersThroughRoofs(m.document()).empty());
  EXPECT_TRUE(ofModel(call("check_drawing_set", json::object())).empty());
}
