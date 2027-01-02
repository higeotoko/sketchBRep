// The third look at 荷重・地震力・風圧力: houses the second one did not try (a 下屋 with no roof, a 片流れ whose high side is not drawn, parts made
// components, values in another unit, eaves typed too high). Each was 「計算済み」 with a weight or a wind too small. Made-up values only.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SeismicLoad.h"
#include "sbr/doc/WindLoad.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "計算テストの仮の値";

struct StructAudit2Loads : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl1 = 0, fl2 = 0, eave = 0;
  std::string roof;
  json ask(const std::string& command, const json& args) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = ask(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  double level(const json& frame, const char* key) const {
    if (!frame.at("levels").contains(key)) return 0;
    const std::string id = frame.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    return 0;
  }
  static json rect(double x0, double y0, double x1, double y1) { return json::array({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}); }
  static json ring(double x0, double y0, double x1, double y1) { return json::array({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}}); }
  void wall(const json& points, double base, double top) {
    ok("create_wall", {{"points", points}, {"type", "exterior_lath_mortar"}, {"height", top - base}, {"base", base}});
  }
  std::string roofOn(const json& outline, double z, json more) {
    json a = {{"outline", outline}, {"height", z}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}};
    a.update(more);
    const std::string id = ok("create_roof", a).at("id");
    ok("set_roof_type", {{"ids", json::array({id})}, {"type", "metal_standing_seam"}});
    return id;
  }
  // The walls that stand at this height.
  json wallsAt(double base) const {
    json out = json::array();
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall")
        if (std::abs(m.document().worldBounds(o).CornerMin().Z() - base) < 50) out.push_back(o.id);
    return out;
  }
  // 8 x 6 bays; `lean`: four bays more on the 1st storey, east of the 2nd ("roofed": with its roof).
  std::string frame;  // the timber frame's group, as house() left it
  void house(int storeys, const std::string& kind = "gable", const std::string& lean = "") {
    json inputs = {{"x_bays", lean.empty() ? 8 : 12}, {"y_bays", 6}, {"storeys", storeys}};
    if (kind == "shed") inputs["roof"] = "shed";
    if (!lean.empty()) inputs["second_floor"] = {{"x", {0, 8}}, {"y", {0, 6}}};
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    fl1 = level(first, "first_fl"), fl2 = level(first, "second_fl"), eave = level(first, "eave_top");
    roof = roofOn(rect(0, 0, 8 * M, 6 * M), eave, {{"kind", kind}});
    if (lean == "roofed") roofOn(rect(8 * M, 0, 12 * M, 6 * M), fl2, {{"kind", "shed"}, {"fall", {1, 0}}, {"wall_sides", json::array({3})}});
    wall(ring(0, 0, 8 * M, 6 * M), fl1, storeys == 2 ? fl2 : eave);
    if (storeys == 2) wall(ring(0, 0, 8 * M, 6 * M), fl2, eave);
    if (!lean.empty()) wall(json::array({{8 * M, 0}, {12 * M, 0}, {12 * M, 6 * M}, {8 * M, 6 * M}}), fl1, fl2);
    frame = ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("frame");
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_board"}}}, {"purlin", {{"row", "purlin_2m"}}},
                                      {"floor_beam_upper", {{"row", "floor_beam_4m"}}}, {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kFake}}}}}});
    const std::string s = ok("create_polygon", {{"points", {{-9000, -9000, 0}, {20000, -9000, 0}, {20000, 20000, 0}, {-9000, 20000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
    ok("set_site_region", {{"accept", {"seismic_z", "wind_v0"}}});
    ok("set_seismic_inputs", {{"soft_ground", false}, {"height_m", 7.4}, {"heavy_snow", {{"is", false}, {"source", kFake}}},
                              {"others", {{"roof_frame", {{"value", 5000}, {"source", kFake}}}}}});
    ok("set_wind_load", {{"roughness", "III"}, {"source", kFake}});
  }
  std::vector<SeismicStorey> storeys() const { return {{"1", "1FL", fl1, 39.75}, {"2", "2FL", fl2, 39.75}}; }
  double gables() const {
    double a = 0;
    for (const auto& w : wallsUnderRoofs(m.document(), storeys())) a += w.areaM2;
    return a;
  }
  static double shear(const json& r, const std::string& direction, const std::string& floor) {
    for (const auto& x : r.at("rows"))
      if (x.at("direction") == direction && x.at("floor") == floor && x.at("shear_kn").is_number()) return x.at("shear_kn").get<double>();
    return -1;
  }
  void expectNamed(const json& r, const std::string& words) {
    EXPECT_EQ(r.at("status"), "not_evaluated") << words;
    EXPECT_NE(r.at("missing").dump().find(words), std::string::npos) << r.at("missing").dump();
  }
};
}  // namespace

// A 下屋 without its roof: the 2nd storey's roof is there, and the 1st storey's was missing in silence.
TEST_F(StructAudit2Loads, ALeanToWithoutItsRoofIsNamed) {
  house(2, "gable", "bare");
  json r = ok("seismic_load");
  expectNamed(r, "載る屋根がモデルにありません");
  EXPECT_FALSE(seismicForce(m.document()).ok);
  const json base = json::parse(seismicStoreyLoads(m.document(), storeys()));  // the wall quantity's Σwi and the 接地圧 take these
  EXPECT_FALSE(base.at("storeys")[0].at("no_roof").get<std::string>().empty());
  EXPECT_TRUE(base.at("storeys")[1].at("no_roof").get<std::string>().empty());
  EXPECT_EQ(base.at("storeys")[0].at("status"), "not_evaluated");
  // その他の荷重 stands for it as for the top storey's.
  const std::string name = r.at("storeys")[0].at("name");
  r = ok("set_seismic_inputs", {{"storeys", {{name, {{"extra_kn", 9}, {"extra_source", "下屋の屋根の重さ（計算テストの仮の値）"}}}}}});
  EXPECT_EQ(r.at("status"), "ok") << r.at("missing").dump();
}

TEST_F(StructAudit2Loads, ALeanToWithItsRoofIsWorkedOut) {
  house(2, "gable", "roofed");
  const json r = ok("seismic_load");
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  for (const double bare : unroofedAreas(m.document(), storeys())) EXPECT_LT(bare, 0.5);
  EXPECT_NE(r.at("storeys")[0].at("parts").dump().find("\"屋根\""), std::string::npos);  // on the storey it bears on
}

// Walls drawn up to the eaves: the gable's triangles, and a 片流れ's high side, weigh (the wind had them already).
TEST_F(StructAudit2Loads, TheGablesAboveTheEavesAreWeighed) {
  house(2);
  const double y = 5.46;
  EXPECT_NEAR(gables(), 2 * y * (y / 2 * 0.4) / 2, 0.3);
  const json base = json::parse(seismicStoreyLoads(m.document(), storeys()));
  EXPECT_NE(base.at("storeys")[1].at("parts").dump().find("描いていない妻"), std::string::npos);
  EXPECT_EQ(base.at("storeys")[0].at("parts").dump().find("描いていない妻"), std::string::npos);
  // Drawn up to the roof they are the walls' own area: not twice.
  ok("fit_walls_to_roof", {{"roof", roof}, {"walls", wallsAt(fl2)}});
  EXPECT_LT(gables(), 0.3);
}

TEST_F(StructAudit2Loads, TheHighSideOfAShedRoofIsWeighed) {
  house(2, "shed");
  const double x = 7.28, y = 5.46, rise = y * 0.4;
  // Lane structload2: to the walls' outer corners, as the drawn walls are measured (the high wall both, a side wall one), up the slope there.
  const double out = 0.1115, side = y + out;
  EXPECT_NEAR(gables(), (x + 2 * out) * rise + 2 * side * side * 0.4 / 2, 0.1);
  const json r = ok("seismic_load");
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  // The 2nd storey by hand: roof and もや, ceiling, the walls' upper half, what is over the eaves; the 小屋組 is on top.
  const double hand = (x + 0.9) * (y + 1.2) * std::sqrt(1.16) * 0.25 + x * y * 0.15 + 2 * (x + y) * (eave - fl2) / 2000 * 0.89 + (x * rise + y * rise) * 0.89;
  EXPECT_GT(r.at("storeys")[1].at("w_kn").get<double>(), hand);
}

// kN for N: the house weighed a tenth, and was 「計算済み」.
TEST_F(StructAudit2Loads, AValueInAnotherUnitIsRefused) {
  const auto refused = [&](const std::string& command, const json& args) { return ask(command, args).dump(); };
  const json small_ = {{"n_m2", 0.64}, {"source", kFake}};
  EXPECT_NE(refused("set_load_inputs", {{"parts", {{"wall_out:exterior_lath_mortar", small_}}}}).find("小さすぎます"), std::string::npos);
  EXPECT_NE(refused("set_load_inputs", {{"parts", {{"floor_live_seismic", {{"n_m2", 60}, {"source", kFake}}}}}}).find("100 N"), std::string::npos);
  EXPECT_NE(refused("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 5}, {"source", kFake}}}}}}).find("小さすぎます"), std::string::npos);
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"n_m2", 0}, {"source", "天井なし（計算テスト）"}}}}}});
  ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 0}, {"source", "屋根の値に含めた（計算テスト）"}}}}}});
}

// 多雪区域: 0 kN, or a square metre's value, for a storey that holds up a roof.
TEST_F(StructAudit2Loads, TheSnowOfARoofIsNotNothing) {
  house(2);
  const json was = ok("seismic_load");
  const std::string one = was.at("storeys")[0].at("name"), two = was.at("storeys")[1].at("name");
  const auto with = [&](double kn) {
    return ok("set_seismic_inputs", {{"heavy_snow", {{"is", true}, {"source", kFake}}},
                                     {"storeys", {{one, {{"snow_kn", 0}, {"snow_source", "載る屋根なし（計算テスト）"}}}, {two, {{"snow_kn", kn}, {"snow_source", kFake}}}}}});
  };
  expectNamed(with(0), "小さすぎます");
  expectNamed(with(1.05), "小さすぎます");
  const json r = with(55);
  EXPECT_EQ(r.at("status"), "ok") << r.at("missing").dump();  // 0 is right for the storey without a roof
}

TEST_F(StructAudit2Loads, AWallOrARoofMadeAComponentIsNamed) {
  house(2);
  const json before = wallsAt(fl2);
  wall(json::array({{2 * M, 0}, {2 * M, 6 * M}}), fl2, eave);
  json made = json::array();
  for (const auto& id : wallsAt(fl2))
    if (std::find(before.begin(), before.end(), id) == before.end()) made.push_back(id);
  ASSERT_EQ(made.size(), 1u);
  ASSERT_EQ(ok("seismic_load").at("status"), "ok");
  ok("make_component", {{"ids", made}, {"name", "間仕切り"}});
  expectNamed(ok("seismic_load"), "部品（コンポーネント）");
  ASSERT_EQ(ok("wind_load").at("status"), "ok");
  ok("make_component", {{"ids", json::array({roof})}, {"name", "屋根の部品"}});
  const json r = ok("wind_load");
  expectNamed(r, "部品（コンポーネント）");
  EXPECT_LT(shear(r, "X", "2F"), 0);
}

// The eaves typed higher than the model's raise the velocity pressure's H, never the line the top storey is cut at.
TEST_F(StructAudit2Loads, EavesTypedHigherDoNotLessenTheWind) {
  house(2);
  const json model = ok("wind_load");
  const json typed = ok("set_wind_load", {{"roughness", "III"}, {"source", kFake}, {"height_m", 7.4}, {"eave_height_m", 7.3}});
  ASSERT_EQ(typed.at("status"), "ok") << typed.at("missing").dump();
  for (const char* direction : {"X", "Y"})
    for (const char* floor : {"1F", "2F"}) EXPECT_GE(shear(typed, direction, floor), shear(model, direction, floor) - 0.05) << direction << floor;
  EXPECT_NE(typed.at("notes").dump().find("より高い"), std::string::npos);
}

// (lane structbase2: what the seen parts close in counts as the wall's face now (public lane sheeteyes1): with the frame seen the force is
// the same with the walls hidden; with the frame hidden too it is smaller, named, and no force.)
TEST_F(StructAudit2Loads, HiddenWallsGiveNoWindForce) {
  house(2);
  const double shown = shear(ok("wind_load"), "Y", "2F");
  ASSERT_GT(shown, 0);
  const json upper = wallsAt(fl2);
  ASSERT_EQ(upper.size(), 4u);
  ok("hide", {{"ids", upper}});
  EXPECT_NEAR(shear(ok("wind_load"), "Y", "2F"), shown, shown * 0.03);
  ok("hide", {{"ids", json::array({frame})}});
  EXPECT_NEAR(shear(ok("wind_load"), "Y", "2F"), shown, shown * 0.03);  // a hidden frame still meets the wind (doc::counted)
  ok("delete", {{"ids", json::array({frame})}});
  const json r = ok("wind_load");
  expectNamed(r, "隠れている壁");
  EXPECT_LT(shear(r, "Y", "2F"), 0);
  ok("unhide_all");
  EXPECT_EQ(ok("wind_load").at("status"), "ok");
}

// A floor drawn over 3 of 8 bays: the rest was read as a 吹抜け, its floor and live load gone, though the frame has its boards there.
TEST_F(StructAudit2Loads, AFloorOverAPartOfTheStoreyIsNamed) {
  house(2);
  ASSERT_EQ(ok("seismic_load").at("status"), "ok");
  ok("create_slab", {{"outline", rect(0, 0, 3 * M, 6 * M)}, {"thickness", 24}, {"top", fl2}});
  expectNamed(ok("seismic_load"), "架構の床板");
}

// A 吹抜け of 2 bays, with the frame's boards still through it: worked out as before, and the difference is told.
TEST_F(StructAudit2Loads, AVoidOverTheFramesBoardsIsTold) {
  house(2);
  ok("create_slab", {{"outline", rect(0, 0, 6 * M, 6 * M)}, {"thickness", 24}, {"top", fl2}});
  const json r = ok("seismic_load");
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  EXPECT_NE(r.at("storeys")[0].at("parts").dump().find("差は吹抜けと読んで"), std::string::npos);
}

// Two roofs on one storey, one with its 小屋組 in the model: the other's is missing all the same.
TEST_F(StructAudit2Loads, ASecondRoofWithoutItsFrameIsNamed) {
  house(1);
  ASSERT_EQ(ok("seismic_load").at("status"), "ok");
  roofOn(rect(8 * M, 0, 12 * M, 6 * M), eave - 300, {{"kind", "shed"}, {"fall", {1, 0}}, {"wall_sides", json::array({3})}});
  expectNamed(ok("seismic_load"), "はありますが、小屋組");
}
