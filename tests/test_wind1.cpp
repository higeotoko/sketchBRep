// Lane wind1 (docs/lanes/wind1.md): the wind pressure of 令第87条 and 平成12年建設省告示第1454号 on the model: the 告示's
// numbers, the areas (the wall quantity's 見付面積 cut at other heights), the faces' coefficients, the storeys' shears,
// the roof's uplift coefficients, what is not known named and nothing worked out from it, the inputs kept.
#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionAssist.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WindLoad.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Wind1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void site(const std::string& address = "横浜市青葉区架空町8番1") {  // V0 34
    const std::string s = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 10000, 0}, {-3000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", address}}}});
  }
  void levels(json list) { ok("set_levels", {{"levels", list}}); }
  // Walls 100 thick on the lines of w x d (mm), from `base` up `height`: w + 100 by d + 100 outside.
  void box(double w, double d, double base, double height) {
    ok("create_wall", {{"points", json::array({{0, 0}, {w, 0}, {w, d}, {0, d}, {0, 0}})}, {"thickness", 100}, {"height", height}, {"base", base}});
  }
  std::string roof(const char* kind, double w, double d, double z, double pitch, json more = json::object()) {
    json args = {{"outline", json::array({{0, 0}, {w, 0}, {w, d}, {0, d}})}, {"kind", kind}, {"height", z}, {"pitch", pitch}, {"eave", 600}, {"gable_eave", 450}};
    args.update(more);
    return ok("create_roof", args).at("id");
  }
  static json row(const json& r, const std::string& direction, const std::string& floor) {
    for (const auto& x : r.at("rows"))
      if (x.at("direction") == direction && x.at("floor") == floor) return x;
    ADD_FAILURE() << "no row " << direction << " " << floor << ": " << r.dump().substr(0, 900);
    return json::object();
  }
  static json side(const json& r, const std::string& wind) {
    for (const auto& x : r.at("sides"))
      if (x.at("wind") == wind) return x;
    return json::object();
  }
};
}  // namespace

TEST_F(Wind1, TheNoticesNumbers) {
  const auto& r1 = *doc::windRoughness("I");
  const auto& r2 = *doc::windRoughness("II");
  const auto& r3 = *doc::windRoughness("III");
  const auto& r4 = *doc::windRoughness("IV");
  EXPECT_EQ(doc::windRoughness("V"), nullptr);
  // 第一 第2項: Zb, ZG, α, and the lower bound at Zb.
  EXPECT_NEAR(doc::windEr(r1, 3), 1.7 * std::pow(5.0 / 250, 0.10), 1e-12);
  EXPECT_NEAR(doc::windEr(r2, 8), 1.7 * std::pow(8.0 / 350, 0.15), 1e-12);
  EXPECT_NEAR(doc::windEr(r3, 8), 1.7 * std::pow(8.0 / 450, 0.20), 1e-12);
  EXPECT_NEAR(doc::windEr(r4, 8), 1.7 * std::pow(10.0 / 550, 0.27), 1e-12);
  // 第一 第3項: the table's ends, straight between.
  const double low[] = {2.0, 2.2, 2.5, 3.1}, high[] = {1.8, 2.0, 2.1, 2.3};
  int i = 0;
  for (const auto* r : {&r1, &r2, &r3, &r4}) {
    EXPECT_DOUBLE_EQ(doc::windGf(*r, 10), low[i]);
    EXPECT_DOUBLE_EQ(doc::windGf(*r, 40), high[i]);
    EXPECT_NEAR(doc::windGf(*r, 25), (low[i] + high[i]) / 2, 1e-12);
    ++i;
  }
  // 第三 第2項 kz.
  EXPECT_DOUBLE_EQ(doc::windKz(r3, 4.9, 2), 1.0);
  EXPECT_NEAR(doc::windKz(r3, 8, 2), std::pow(5.0 / 8, 0.4), 1e-12);
  EXPECT_NEAR(doc::windKz(r3, 8, 6), std::pow(6.0 / 8, 0.4), 1e-12);
  // 表三.
  EXPECT_FALSE(doc::windRoofCpePositive(9.9));
  EXPECT_NEAR(*doc::windRoofCpePositive(10), 0.0, 1e-12);
  EXPECT_NEAR(*doc::windRoofCpePositive(20), 0.1, 1e-12);
  EXPECT_NEAR(*doc::windRoofCpePositive(45), 0.4, 1e-12);
  EXPECT_NEAR(*doc::windRoofCpePositive(90), 0.8, 1e-12);
  EXPECT_NEAR(*doc::windRoofCpeNegative(5), -1.0, 1e-12);
  EXPECT_NEAR(*doc::windRoofCpeNegative(20), -0.65, 1e-12);
  EXPECT_NEAR(*doc::windRoofCpeNegative(45), 0.0, 1e-12);
  EXPECT_FALSE(doc::windRoofCpeNegative(46));
  EXPECT_NEAR(doc::windPressure(1.0, 34), 693.6, 1e-9);  // 令87条 第2項
}

TEST_F(Wind1, NothingIsWorkedOutFromWhatIsNotKnown) {
  levels({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}});
  box(6000, 4000, 600, 2700);
  json r = ok("wind_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  const std::string missing = r.at("missing").dump();
  EXPECT_NE(missing.find("地表面粗度区分"), std::string::npos) << missing;
  EXPECT_NE(missing.find("基準風速 V0"), std::string::npos) << missing;
  EXPECT_TRUE(r.at("q_n_m2").is_null());
  // The areas do not need them; the forces are not there.
  EXPECT_NEAR(row(r, "X", "1F").at("area_m2").get<double>(), 4.1 * 1.35, 0.15);
  EXPECT_TRUE(row(r, "X", "1F").at("force_kn").is_null());
  EXPECT_TRUE(row(r, "X", "1F").at("shear_kn").is_null());
  // The 区分 alone is not enough: V0 is still named.
  r = ok("set_wind_load", {{"roughness", "III"}});
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_EQ(r.at("missing").size(), 1u) << r.at("missing").dump();
  site();
  r = ok("wind_load");
  EXPECT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  EXPECT_DOUBLE_EQ(r.at("v0").get<double>(), 34);
}

TEST_F(Wind1, AnEmptyModelNamesWhatItNeeds) {
  const json r = ok("wind_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  const std::string missing = r.at("missing").dump();
  for (const char* word : {"高さ", "V0", "粗度区分", "レベル", "風を受ける形"}) EXPECT_NE(missing.find(word), std::string::npos) << word << missing;
  EXPECT_TRUE(r.at("rows").empty());
}

// A box one storey high: H = 3.3 m (under Zb: kz 1), Cf = 0.8 + 0.4 on the whole face, by hand.
TEST_F(Wind1, ABoxByHand) {
  site();
  levels({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}});
  box(6000, 4000, 600, 2700);
  const json r = ok("set_wind_load", {{"roughness", "III"}, {"source", "確認用"}});
  const double er = 1.7 * std::pow(5.0 / 450, 0.2), q = 0.6 * er * er * 2.5 * 34 * 34;
  EXPECT_NEAR(r.at("height").at("h_m").get<double>(), 3.3, 1e-6);
  EXPECT_NEAR(r.at("q_n_m2").get<double>(), q, 0.06);
  const json x = row(r, "X", "1F"), y = row(r, "Y", "1F");
  EXPECT_NEAR(x.at("cf").get<double>(), 1.2, 1e-3);
  // Above half the storey (0.6 + 1.35 = 1.95 m to 3.3 m), a face 4.1 m (X) and 6.1 m (Y) wide.
  EXPECT_NEAR(x.at("shear_kn").get<double>(), q * 1.2 * 4.1 * 1.35 / 1000, 0.1);
  EXPECT_NEAR(y.at("shear_kn").get<double>(), q * 1.2 * 6.1 * 1.35 / 1000, 0.15);
  // The walls' lower half goes to the foundation.
  EXPECT_NEAR(side(r, "+X").at("to_foundation").at("force_kn").get<double>(), q * 1.2 * 4.1 * 1.35 / 1000, 0.1);
  EXPECT_NE(r.at("reading").get<std::string>().find("これは読みです"), std::string::npos);
  EXPECT_NE(r.at("notice").get<std::string>().find("参考値"), std::string::npos);
}

// Two storeys, H over Zb: kz by the height of each part, summed against its integral.
TEST_F(Wind1, TwoStoreysAddUpAndKzFollowsTheHeight) {
  site();
  levels({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3600}}});
  box(6000, 4000, 600, 3000);
  box(6000, 4000, 3600, 3000);
  const json r = ok("set_wind_load", {{"roughness", "III"}});
  const double h = 6.6, er = 1.7 * std::pow(h / 450, 0.2), q = 0.6 * er * er * 2.5 * 34 * 34, w = 4.1;
  const auto force = [&](double z0, double z1) {
    double sum = 0;
    const int n = 2000;
    for (int i = 0; i < n; ++i) {
      const double z = z0 + (z1 - z0) * (i + .5) / n;
      sum += (0.8 * std::pow(std::max(z, 5.0) / h, 0.4) + 0.4) * (z1 - z0) / n;
    }
    return q * sum * w / 1000;
  };
  const json f2 = row(r, "X", "2F"), f1 = row(r, "X", "1F");
  EXPECT_NEAR(f2.at("force_kn").get<double>(), force(5.1, 6.6), 0.12);
  EXPECT_NEAR(f1.at("force_kn").get<double>(), force(2.1, 5.1), 0.2);
  EXPECT_NEAR(f2.at("shear_kn").get<double>(), f2.at("force_kn").get<double>(), 0.011);
  EXPECT_NEAR(f1.at("shear_kn").get<double>(), f1.at("force_kn").get<double>() + f2.at("force_kn").get<double>(), 0.011);
  EXPECT_EQ(r.at("rows")[0].at("floor"), "2F");  // the top storey first
}

// The same bodies as the wall quantity's 見付面積: cut at FL + 1.35 m, the storeys' areas sum to it.
TEST_F(Wind1, TheAreasAreTheWallQuantitys) {
  site();
  levels({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}});
  box(8000, 5000, 600, 2900);
  box(8000, 5000, 3500, 2700);
  roof("gable", 8000, 5000, 6200, 4);
  const json r = ok("set_wind_load", {{"roughness", "III"}, {"split", "fl1350"}});
  const json assist = json::parse(*construction::structureAssist(m.document()));
  for (const auto& w : assist.at("wind"))
    for (const auto& [direction, key] : {std::pair<const char*, const char*>{"X", "wind_x_m2"}, {"Y", "wind_y_m2"}}) {
      double above = 0;
      for (const auto& x : r.at("rows"))
        if (x.at("direction") == direction && x.at("floor").get<std::string>() >= w.at("floor").get<std::string>()) above += x.at("area_m2").get<double>();
      EXPECT_NEAR(above, w.at(key).get<double>(), 0.021) << w.dump() << direction;
    }
}

// A gable: the wind across the ridge meets a roof at its slope, along the ridge the gable wall only.
TEST_F(Wind1, AGableRoofsFacesTakeTheirOwnCoefficients) {
  site();
  levels({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}});
  box(8000, 5000, 600, 2900);
  const std::string id = roof("gable", 8000, 5000, 3500, 5);
  const json r = ok("set_wind_load", {{"roughness", "III"}});
  const double theta = std::atan(0.5) * 180 / 3.14159265358979;
  // Which way the ridge runs: from the planes read.
  ASSERT_EQ(r.at("roof").size(), 2u) << r.at("roof").dump();
  const std::string faces = r.at("roof")[0].at("faces");
  const std::string across = faces.substr(1), along = across == "X" ? "Y" : "X";
  double windward = 0, leeward = 0;
  const json meets = side(r, "+" + across), passes = side(r, "+" + along);  // named: a temporary's member must not be iterated
  for (const auto& p : meets.at("storeys")[0].at("parts")) {
    if (p.at("part") == "風上の屋根" && p.at("area_m2").get<double>() > 1) {
      EXPECT_NEAR(p.at("theta").get<double>(), theta, 0.3);
      EXPECT_NEAR(p.at("cf").get<double>(), 0.2 * (theta - 10) / 20, 0.003);
      windward += p.at("area_m2").get<double>();
    }
    if (p.at("part") == "風下の屋根" && p.at("area_m2").get<double>() > 1) {
      EXPECT_DOUBLE_EQ(p.at("cf").get<double>(), 0.5);
      leeward += p.at("area_m2").get<double>();
    }
  }
  EXPECT_GT(windward, 5);
  EXPECT_NEAR(windward, leeward, 0.3);
  for (const auto& p : passes.at("storeys")[0].at("parts")) {
    if (p.at("theta").is_number()) {
      EXPECT_LT(p.at("area_m2").get<double>(), 0.2) << p.dump();
    }
  }
  // Lane structfig1: 風上開放: Cf = -1.0 - 0.6.
  {
    doc::WindLoadInputs in = doc::windLoadInputsOf(m.document());
    in.openness = "windward";
    const json open = json::parse(doc::windLoadReport(m.document(), in));
    for (const auto& plane : open.at("roof")) EXPECT_DOUBLE_EQ(plane.at("uplift_cf").get<double>(), -1.6);
    in.openness = "both";
    EXPECT_EQ(json::parse(doc::windLoadReport(m.document(), in)).at("roof")[0].at("cases")[0].at("coefficients")[0].at("cf").size(), 2u);
    EXPECT_EQ(open.at("rows")[0].at("force_kn"), r.at("rows")[0].at("force_kn"));  // the two walls' inside pressures cancel
  }
  // The uplift: both signs on the windward face, -0.5 leeward, -1.0 at the windward end along the ridge; Cpi 0 and -0.2.
  for (const auto& plane : r.at("roof")) {
    EXPECT_EQ(plane.at("roof"), id);
    EXPECT_NEAR(plane.at("theta").get<double>(), theta, 0.06);
    EXPECT_DOUBLE_EQ(plane.at("uplift_cf").get<double>(), -1.0);
    EXPECT_NEAR(plane.at("uplift_n_m2").get<double>(), -r.at("q_n_m2").get<double>(), 0.6);
    ASSERT_EQ(plane.at("cases").size(), 4u);
    int up = 0, down = 0, ridge = 0;
    for (const auto& c : plane.at("cases")) {
      const auto& k = c.at("coefficients");
      const std::string position = c.at("position"), wind = c.at("wind");
      if (position.find("風上面") == 0) {
        ++up;
        EXPECT_NE(wind, plane.at("faces").get<std::string>());  // the face that falls towards the wind meets it
        ASSERT_EQ(k.size(), 2u);
        EXPECT_NEAR(k[1].at("cpe").get<double>(), -1.0 + 0.7 * (theta - 10) / 20, 0.002);
        EXPECT_NEAR(k[1].at("cf")[1].get<double>(), k[1].at("cpe").get<double>() + 0.2, 1e-9);
      } else if (position.find("風下面") == 0) {
        ++down;
        EXPECT_DOUBLE_EQ(k[0].at("cpe").get<double>(), -0.5);
      } else {
        ++ridge;
        EXPECT_DOUBLE_EQ(k[0].at("cpe").get<double>(), -1.0);
        EXPECT_DOUBLE_EQ(k[1].at("cpe").get<double>(), -0.5);
      }
    }
    EXPECT_EQ(up, 1);
    EXPECT_EQ(down, 1);
    EXPECT_EQ(ridge, 2);
  }
}

// A lean roof is not the same from its two sides: both are told, the larger goes to the table. A hip says it follows 切妻.
TEST_F(Wind1, TheLargerWayIsTakenAndAHipIsSaidToBeLikeAGable) {
  site();
  levels({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}});
  box(8000, 5000, 600, 2900);
  roof("shed", 8000, 5000, 3500, 5);
  json r = ok("set_wind_load", {{"roughness", "III"}});
  ASSERT_EQ(r.at("roof").size(), 1u);
  const std::string axis = r.at("roof")[0].at("faces").get<std::string>().substr(1);
  const double plus = side(r, "+" + axis).at("storeys")[0].at("shear_kn"), minus = side(r, "-" + axis).at("storeys")[0].at("shear_kn");
  EXPECT_GT(std::abs(plus - minus), 0.5);
  EXPECT_DOUBLE_EQ(row(r, axis, "1F").at("shear_kn").get<double>(), std::max(plus, minus));
  EXPECT_EQ(r.at("notes").dump().find("寄棟"), std::string::npos);
  ok("undo");
  ok("undo");
  roof("hip", 8000, 5000, 3500, 5);
  r = ok("set_wind_load", {{"roughness", "III"}});
  EXPECT_EQ(r.at("roof").size(), 4u);
  EXPECT_NE(r.at("notes").dump().find("寄棟"), std::string::npos);
}

TEST_F(Wind1, TheInputsAreKeptCheckedAndUndone) {
  box(6000, 4000, 0, 2700);
  EXPECT_FALSE(run("set_wind_load", {{"roughness", "V"}}).value("ok", true));
  EXPECT_FALSE(run("set_wind_load", {{"height_m", 5}, {"eave_height_m", 6}}).value("ok", true));
  EXPECT_FALSE(run("set_wind_load", {{"height_m", -1}}).value("ok", true));
  EXPECT_FALSE(run("set_wind_load", {{"split", "third"}}).value("ok", true));
  EXPECT_EQ(m.document().settings().projectOutline, "{}");
  ok("set_wind_load", {{"roughness", "II"}, {"source", "規則 第1条"}, {"height_m", 8}, {"eave_height_m", 6}, {"split", "fl1350"}});
  const json r = ok("wind_load");
  EXPECT_DOUBLE_EQ(r.at("height").at("h_m").get<double>(), 7);
  EXPECT_EQ(r.at("height").at("height_from"), "入力");
  EXPECT_NE(r.at("notes").dump().find("海岸線・湖岸線からの距離だけではⅡになりません"), std::string::npos);
  // One key changed keeps the others; the outline's own fields are not touched and do not take it away.
  ok("set_wind_load", {{"height_m", nullptr}, {"eave_height_m", nullptr}});
  ok("set_project_outline", {{"items", {{"address", "架空市架空町1"}}}});
  doc::WindLoadInputs in = doc::windLoadInputsOf(m.document());
  EXPECT_EQ(in.roughness, "II");
  EXPECT_EQ(in.source, "規則 第1条");
  EXPECT_EQ(in.split, "fl1350");
  EXPECT_DOUBLE_EQ(in.heightM, 0);
  // Saved and opened again.
  const auto path = std::filesystem::temp_directory_path() / "sbr_wind1_inputs.sbr";
  ASSERT_TRUE(m.save(path.string()));
  doc::Modeler other;
  ASSERT_TRUE(other.load(path.string()));
  EXPECT_EQ(doc::windLoadInputsOf(other.document()).roughness, "II");
  ok("undo");
  ok("undo");
  EXPECT_DOUBLE_EQ(doc::windLoadInputsOf(m.document()).heightM, 8);
  ok("undo");
  EXPECT_TRUE(doc::windLoadInputsOf(m.document()).roughness.empty());
}

// A downpipe is round: its slivers of slope are told in the wall's row, not as roofs of 0.00 m², and no force is lost.
TEST_F(Wind1, ARoundPipeMakesNoRowsOfRoof) {
  site();
  levels({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}});
  box(6000, 4000, 500, 3000);
  ok("set_wind_load", {{"roughness", "III"}, {"height_m", 3.5}, {"eave_height_m", 3.5}});
  json ring = json::array();  // eight sides, 60 mm in radius, lying in front of the wall: its upper slopes face the wind at 45°
  for (int i = 0; i < 8; ++i) {
    const double t = (i + .5) * 3.14159265358979 / 4;
    ring.push_back({2000, -200 + 60 * std::cos(t), 3000 + 60 * std::sin(t)});
  }
  const std::string pipe = ok("create_polygon", {{"points", ring}})["id"];
  const double before = row(ok("wind_load"), "Y", "1F").at("force_kn");
  ok("extrude", {{"id", pipe}, {"distance", 800}});
  const json r = ok("wind_load");
  const json storey = side(r, "+Y").at("storeys").at(0);
  double windward = 0;
  for (const auto& p : storey.at("parts")) {
    const std::string part = p.at("part");
    EXPECT_EQ(part.find("屋根"), std::string::npos) << p.dump();
    if (part.find("風上") == 0) windward += p.at("area_m2").get<double>();
  }
  EXPECT_NEAR(windward, storey.at("area_m2").get<double>(), 0.011);
  EXPECT_NEAR(storey.at("force_kn").get<double>(), before, 0.05);
}
