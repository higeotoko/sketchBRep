// docs/lanes/roofparts1.md: 軒樋・竪樋・雪止め・トップライト・換気棟 on the roofs: put, changed, taken away, following the roof,
// and drawn.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>

#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/RoofPlan.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SpecSheet.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using sbr::geom::RoofSpec;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Parts : testing::Test {
  doc::Modeler m;
  CommandApi api{m};
  json run(const std::string& command, const json& args) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  std::string refused(const std::string& command, const json& args) {
    const std::string before = ok("list_objects").dump();
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command;
    EXPECT_EQ(ok("list_objects").dump(), before);
    return r.dump();
  }
  void house(double x1 = 8000, double y1 = 6000) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
    ok("create_wall", {{"points", {{0, 0}, {x1, 0}, {x1, y1}, {0, y1}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 0}});
  }
  static RoofSpec over(const std::string& kind, double x0 = 0, double y0 = 0, double x1 = 8000, double y1 = 6000, double height = 2700) {
    RoofSpec s;
    s.kind = kind;
    s.outline = {gp_Pnt(x0, y0, 0), gp_Pnt(x1, y0, 0), gp_Pnt(x1, y1, 0), gp_Pnt(x0, y1, 0)};
    s.height = height;
    return s;  // pitch 4, eave 600, gable eave 300, thickness 100
  }
  std::string roof(const RoofSpec& s) {
    const auto id = m.createRoof(s);
    EXPECT_TRUE(id) << id.error();
    return id ? *id : std::string();
  }
  std::vector<doc::PlacedRoofPart> parts(const std::string& kind) const {
    std::vector<doc::PlacedRoofPart> out;
    for (auto& p : doc::roofParts(m.document(), true))
      if (p.spec.kind == kind) out.push_back(std::move(p));
    return out;
  }
  std::array<double, 6> box(const std::string& id) const {
    const Bnd_Box b = m.document().worldBounds(*m.document().find(id));
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    return {x0, y0, z0, x1, y1, z1};
  }
  double volume(const std::string& id) const {
    GProp_GProps g;
    BRepGProp::VolumeProperties(m.document().find(id)->shape, g);
    return g.Mass();
  }
  bool sound(const std::string& id) const { return BRepCheck_Analyzer(m.document().find(id)->shape).IsValid() && volume(id) > 0; }
  draw::View view() const {
    auto spec = doc::roofPlanSpec(m.document());
    spec.paperScale = 100;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    return v ? *v : draw::View{};
  }
  static std::map<std::string, int> legends(const draw::View& v) {
    std::map<std::string, int> out;
    for (const auto& i : v.items) ++out[i.legend];
    return out;
  }
  static bool named(const draw::View& v, const std::string& part) {
    for (const auto& b : v.bracingMarks)
      if (has(b.text, part)) return true;
    return false;
  }
  static std::string note(const draw::View& v, const std::string& part) {
    for (const auto& n : v.calculationNotes)
      if (has(n, part)) return n;
    return {};
  }
};
}  // namespace

TEST_F(Parts, GuttersAlongEveryEaveMeetAtTheCornersAndFollowTheRoof) {
  house();
  const auto r = roof(over("hip"));
  const auto steps = m.history().undoCount();
  EXPECT_EQ(ok("add_roof_part", {{"kind", "roof_gutter"}, {"roof", r}, {"all", true}}).at("parts").size(), 4u);
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  double length = 0;
  std::array<double, 4> seen{1e9, 1e9, -1e9, -1e9};
  for (const auto& p : parts("roof_gutter")) {
    EXPECT_TRUE(p.lost.empty()) << p.lost;
    EXPECT_TRUE(sound(p.id)) << p.name;
    length += p.length;
    const auto b = box(p.id);
    seen = {std::min(seen[0], b[0]), std::min(seen[1], b[1]), std::max(seen[2], b[3]), std::max(seen[3], b[4])};
  }
  EXPECT_NEAR(length, 2 * (9200 + 7200), 1);
  // Round the corners: out by its width all round.
  EXPECT_NEAR(seen[0], -705, 1);
  EXPECT_NEAR(seen[1], -705, 1);
  EXPECT_NEAR(seen[2], 8705, 1);
  EXPECT_NEAR(seen[3], 6705, 1);
  // Two of them never in one another: the mitres.
  EXPECT_TRUE(ok("check_interference", json::object()).is_object());
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "roof_gutter"}, {"roof", r}, {"at", {4000, -600}}}), "もう軒樋がある"));
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "roof_gutter"}, {"roof", r}, {"all", true}}), "軒先はありません"));
  // A deeper eave: they go out with it, in the roof's own undo step.
  auto s = over("hip");
  s.eave = 900;
  ASSERT_TRUE(m.changeRoof(r, s));
  EXPECT_EQ(m.history().undoCount(), steps + 2);
  double x0 = 1e9;
  for (const auto& p : parts("roof_gutter")) x0 = std::min(x0, box(p.id)[0]);
  EXPECT_NEAR(x0, -1005, 1);
  ASSERT_TRUE(m.history().undo());
  x0 = 1e9;
  for (const auto& p : parts("roof_gutter")) x0 = std::min(x0, box(p.id)[0]);
  EXPECT_NEAR(x0, -705, 1);
  // The roof moved and turned: with it. The roof gone: gone, in one step, and back.
  gp_Trsf t;
  t.SetTranslation(gp_Vec(1000, 0, 300));
  ASSERT_TRUE(m.transform({r}, t));
  x0 = 1e9;
  for (const auto& p : parts("roof_gutter")) x0 = std::min(x0, box(p.id)[0]);
  EXPECT_NEAR(x0, 295, 1);
  ASSERT_TRUE(m.remove({r}));
  EXPECT_TRUE(parts("roof_gutter").empty());
  ASSERT_TRUE(m.history().undo());
  EXPECT_EQ(parts("roof_gutter").size(), 4u);
}

TEST_F(Parts, APartWhoseLineIsGoneSaysSoAndIsBackWhenItReturns) {
  house();
  const auto r = roof(over("hip"));
  ok("add_roof_part", {{"kind", "roof_gutter"}, {"roof", r}, {"all", true}});
  ASSERT_TRUE(m.changeRoof(r, over("gable")));  // (its ends are verges now)
  int lost = 0;
  for (const auto& p : parts("roof_gutter")) lost += !p.lost.empty();
  EXPECT_EQ(lost, 2);
  const auto v = view();
  EXPECT_TRUE(has(note(v, "付く所が無くなり"), "軒樋"));
  EXPECT_EQ(legends(v)["軒樋"], 2);
  ASSERT_TRUE(m.changeRoof(r, over("hip")));
  for (const auto& p : parts("roof_gutter")) EXPECT_TRUE(p.lost.empty()) << p.lost;
}

TEST_F(Parts, ADownspoutComesDownTheWallAndIsTheSitesOwn) {
  house();
  const auto r = roof(over("gable"));
  ok("set_site_drainage", {{"points", {{{"kind", "downspout"}, {"at", {150, -110}}, {"name", "D1"}, {"note", "VP60"}},
                                       {{"kind", "downspout"}, {"at", {7900, -110}}},
                                       {{"kind", "rain_basin"}, {"at", {0, -900}}}}},
                           {"source", "設計"}});
  ok("add_roof_part", {{"kind", "roof_gutter"}, {"roof", r}, {"at", {4000, -500}}});
  const json made = ok("add_roof_part", {{"kind", "downspout"}, {"roof", r}, {"at", {150, -600}}}).at("parts").at(0);
  // To the wall's face (y -60) with 30 between, down to GL.
  EXPECT_TRUE(made.at("to_ground").get<bool>());
  EXPECT_NEAR(made.at("foot")[0].get<double>(), 150, 0.5);
  EXPECT_NEAR(made.at("foot")[1].get<double>(), -60 - 30 - 30, 0.5);
  EXPECT_NEAR(made.at("foot")[2].get<double>(), -400, 0.5);
  EXPECT_TRUE(sound(made.at("id")));
  EXPECT_NEAR(box(made.at("id"))[1], -600 - 105.0 / 2 - 30, 1);  // from the gutter's middle
  // The one given there is this one now: its name and note came over, and there are still two.
  EXPECT_EQ(made.at("mark"), "D1");
  EXPECT_EQ(made.at("note"), "VP60");
  const auto spouts = [&] {
    std::vector<doc::DrainagePoint> out;
    for (const auto& p : doc::siteDrainageOf(m.document()).points)
      if (p.kind == "downspout") out.push_back(p);
    return out;
  };
  ASSERT_EQ(spouts().size(), 2u);
  EXPECT_EQ(doc::rainRoute(m.document()).downspouts, 2);
  EXPECT_FALSE(has(m.document().settings().siteDrainage, "D1"));
  EXPECT_EQ(ok("site_info").at("roof_downspouts").size(), 1u);
  // Given again with the one the model has: not twice.
  ok("set_site_drainage", {{"points", {{{"kind", "downspout"}, {"at", {150, -120}}}, {{"kind", "downspout"}, {"at", {7900, -110}}}}}, {"source", "設計"}});
  EXPECT_EQ(spouts().size(), 2u);
  // The rest of them made parts, where the person had them.
  ok("add_roof_part", {{"kind", "downspout"}, {"from_drainage", true}});
  ASSERT_EQ(parts("downspout").size(), 2u);
  EXPECT_NEAR(parts("downspout")[1].foot->Y(), -110, 0.5);
  EXPECT_FALSE(has(m.document().settings().siteDrainage, "downspout"));
  EXPECT_EQ(spouts().size(), 2u);
  // The wall moved out, and the roof's eave with it: both go with them (the second is kept so far in from the eave).
  std::string south;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall" && box(o.id)[4] < 100) south = o.id;
  gp_Trsf t;
  t.SetTranslation(gp_Vec(0, -200, 0));
  ASSERT_TRUE(m.transform({south}, t));
  EXPECT_NEAR(box(r)[1], -800, 1);
  EXPECT_NEAR(parts("downspout")[0].foot->Y(), -320, 0.5);
  EXPECT_NEAR(parts("downspout")[1].foot->Y(), -310, 0.5);
  ASSERT_TRUE(m.history().undo());
  // Taken away: the site has one less.
  ok("remove_roof_part", {{"id", made.at("id")}});
  EXPECT_EQ(spouts().size(), 1u);
}

TEST_F(Parts, ADownspoutOntoALowerRoofIsNotTheSites) {
  house();
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 2900}});
  const auto upper = roof(over("gable", 0, 0, 8000, 6000, 5600));
  auto low = over("shed", 0, -3000, 8000, 0, 2500);
  low.wallSides = {2};
  low.fallY = -1;
  roof(low);
  const json p = ok("add_roof_part", {{"kind", "downspout"}, {"roof", upper}, {"at", {300, -600}}}).at("parts").at(0);
  EXPECT_FALSE(p.at("to_ground").get<bool>());
  EXPECT_GT(p.at("foot")[2].get<double>(), 2500);
  EXPECT_EQ(doc::rainRoute(m.document()).downspouts, 0);
  EXPECT_EQ(legends(view())["竪樋（下の屋根へ）"], 1);
  EXPECT_TRUE(named(view(), "下の屋根へ"));
}

TEST_F(Parts, ASkylightOpensItsRoofAndClosesItWhenTakenAway) {
  house();
  const auto r = roof(over("gable"));
  const double whole = volume(r), slope = m.roofInfo(r)->slopeArea;
  const auto lines = doc::roofLines(m.document()).size();
  const auto envelope = [&] {
    for (const auto& p : doc::envelopeInputs(m.document()).parts)
      if (p.part == "roof") return p.areaM2;
    return 0.0;
  };
  const double roofPart = envelope();
  EXPECT_GT(roofPart, 0);
  const json made = ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {4000, 1200}}, {"width", 800}, {"length", 1000}}).at("parts").at(0);
  const std::string id = made.at("id");
  EXPECT_EQ(envelope(), roofPart);
  EXPECT_TRUE(sound(r));
  EXPECT_NEAR(whole - volume(r), 800.0 * 1000 * 100, 100);  // square through the roof's 100
  EXPECT_NEAR(box(id)[3] - box(id)[0], 800, 1);
  // The roof is the same roof: its sizes, its lines, its walls' tops.
  ASSERT_TRUE(m.roofInfo(r));
  EXPECT_NEAR(m.roofInfo(r)->slopeArea, slope, 1);
  EXPECT_EQ(doc::roofLines(m.document()).size(), lines);
  // Steeper: cut again on the new slope; moved by hand: goes there.
  auto s = over("gable");
  s.pitch = 6;
  ASSERT_TRUE(m.changeRoof(r, s));
  const double steep = sbr::geom::makeRoof(s)->solid.IsNull() ? 0 : [&] { GProp_GProps g; BRepGProp::VolumeProperties(sbr::geom::makeRoof(s)->solid, g); return g.Mass(); }();
  EXPECT_NEAR(steep - volume(r), 800.0 * 1000 * 100, 100);
  gp_Trsf t;
  t.SetTranslation(gp_Vec(-1500, 200, 0));
  ASSERT_TRUE(m.transform({id}, t));
  EXPECT_NEAR(parts("skylight")[0].spec.at[0], 2500, 0.5);
  EXPECT_NEAR(parts("skylight")[0].spec.at[1], 1400, 0.5);
  EXPECT_NEAR(steep - volume(r), 800.0 * 1000 * 100, 100);  // one opening, not two
  // The roof moved: the opening and the skylight with it.
  t.SetTranslation(gp_Vec(500, 0, 0));
  ASSERT_TRUE(m.transform({r}, t));
  EXPECT_NEAR(parts("skylight")[0].spec.at[0], 3000, 0.5);
  EXPECT_NEAR(steep - volume(r), 800.0 * 1000 * 100, 100);
  // Not across the ridge, off the roof, or into another.
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {6000, 3000}}}), "一つの面"));
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {60000, 3000}}}), "屋根の面が無い"));
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {3300, 1400}}}), "重なる"));
  ok("remove_roof_part", {{"id", id}});
  EXPECT_NEAR(volume(r), steep, 1);
  EXPECT_FALSE(m.document().find(r)->attributes.count(doc::kRoofOpenings));
}

TEST_F(Parts, ASkylightInJoinedRoofsSurvivesTheJoinAndItsRelease) {
  house();
  const auto a = roof(over("gable"));
  const auto b = roof(over("gable", 2500, -4000, 5500, 1000));
  ok("add_roof_part", {{"kind", "skylight"}, {"roof", a}, {"at", {1000, 1200}}, {"width", 600}, {"length", 800}});
  const double cut = 600.0 * 800 * 100;
  ASSERT_TRUE(m.joinRoofs({a, b}));
  const double joined = volume(a), slope = m.roofInfo(a)->slopeArea;
  EXPECT_TRUE(sound(a));
  const std::string id = parts("skylight").at(0).id;
  EXPECT_TRUE(parts("skylight")[0].lost.empty());
  ok("remove_roof_part", {{"id", id}});
  EXPECT_NEAR(volume(a) - joined, cut, 200);
  EXPECT_NEAR(m.roofInfo(a)->slopeArea, slope, 1);
  ASSERT_TRUE(m.history().undo());
  EXPECT_NEAR(volume(a), joined, 1);
  // The other roof changed: this one is worked out again, with its opening.
  auto s = over("gable", 2500, -4000, 5500, 1000);
  s.pitch = 5;
  ASSERT_TRUE(m.changeRoof(b, s));
  EXPECT_TRUE(m.document().find(a)->attributes.count(doc::kRoofOpenings));
  const double again = volume(a);
  ok("remove_roof_part", {{"id", id}});
  EXPECT_NEAR(volume(a) - again, cut, 200);
  ASSERT_TRUE(m.history().undo());
  ASSERT_TRUE(m.releaseRoofJoins({a}));
  GProp_GProps g;
  BRepGProp::VolumeProperties(sbr::geom::makeRoof(over("gable"))->solid, g);
  EXPECT_NEAR(g.Mass() - volume(a), cut, 200);
}

TEST_F(Parts, SnowGuardsKeepOffTheSkylightAndAVentSitsOnTheRidge) {
  house();
  const auto r = roof(over("gable"));
  ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {4000, 600}}, {"width", 800}, {"length", 1000}});
  const json guard = ok("add_roof_part", {{"kind", "snow_guard"}, {"roof", r}, {"at", {4000, -600}}, {"up", 1200}, {"start", 300}, {"end", 300}}).at("parts").at(0);
  EXPECT_NEAR(guard.at("length_mm").get<double>(), 8600 - 600 - 800, 1);  // either side of it
  EXPECT_EQ(parts("snow_guard")[0].plan.size(), 2u);
  EXPECT_TRUE(sound(guard.at("id")));
  const json clips = ok("change_roof_part", {{"id", guard.at("id")}, {"shape", "clip"}, {"rows", 2}, {"up", 300}, {"row_pitch", 2500}, {"spacing", 500}});
  EXPECT_EQ(clips.at("clips"), 2 * 16);
  const json vent = ok("add_roof_part", {{"kind", "ridge_vent"}, {"roof", r}, {"at", {4000, 3000}}, {"vent_area_cm2", 120}}).at("parts").at(0);
  EXPECT_NEAR(vent.at("length_mm").get<double>(), 1820, 1);
  EXPECT_TRUE(sound(vent.at("id")));
  const auto b = box(vent.at("id"));
  EXPECT_NEAR(b[1], 2850, 1);
  EXPECT_NEAR(b[4], 3150, 1);
  EXPECT_NEAR(b[5], m.roofInfo(r)->ridgeHeight + 60, 1);
  // A shed's: at its high edge, on its one side.
  auto s = over("shed");
  ASSERT_TRUE(m.changeRoof(r, s));
  EXPECT_FALSE(parts("ridge_vent")[0].lost.empty());
  ok("change_roof_part", {{"id", vent.at("id")}, {"at", {4000, 6600}}});
  EXPECT_TRUE(parts("ridge_vent")[0].lost.empty()) << parts("ridge_vent")[0].lost;
  EXPECT_EQ(parts("ridge_vent")[0].spec.line, "high");
}

TEST_F(Parts, CopiesStandOnTheCopiedRoofOrElseWhereTheyArePut) {
  house();
  const auto r = roof(over("gable"));
  const std::string light = ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {2000, 1200}}}).at("parts")[0].at("id");
  const std::string gutter = ok("add_roof_part", {{"kind", "roof_gutter"}, {"roof", r}, {"at", {4000, -600}}}).at("parts")[0].at("id");
  gp_Trsf t;
  t.SetTranslation(gp_Vec(3000, 0, 0));
  ASSERT_TRUE(m.copy({light}, t));
  ASSERT_EQ(parts("skylight").size(), 2u);
  EXPECT_EQ(parts("skylight")[1].roof, r);
  EXPECT_NEAR(parts("skylight")[1].spec.at[0], 5000, 0.5);
  EXPECT_NEAR(doc::roofOpeningAreas(*m.document().find(r)).first, 2 * 780.0 * 980, 10);
  t.SetTranslation(gp_Vec(20000, 0, 0));
  const auto made = m.copy({r, light, gutter}, t);
  ASSERT_TRUE(made);
  const auto lights = parts("skylight");
  ASSERT_EQ(lights.size(), 3u);
  EXPECT_NE(lights[2].roof, r);
  EXPECT_NEAR(lights[2].spec.at[0], 22000, 0.5);
  EXPECT_NEAR(doc::roofOpeningAreas(*m.document().find(lights[2].roof)).first, 780.0 * 980, 10);
  EXPECT_NEAR(volume(lights[2].roof) - volume(r), 780.0 * 980 * 100, 100);
  // The roof alone: no skylight, no opening.
  t.SetTranslation(gp_Vec(0, 20000, 0));
  const auto bare = m.copy({r}, t);
  ASSERT_TRUE(bare);
  EXPECT_FALSE(m.document().find(bare->front())->attributes.count(doc::kRoofOpenings));
  EXPECT_NEAR(volume(bare->front()) - volume(r), 2 * 780.0 * 980 * 100, 200);
}

TEST_F(Parts, TheDrawingsAndTheSpecificationHaveThem) {
  house();
  const auto r = roof(over("gable"));
  const auto none = view();
  const json areas = ok("area_table");
  EXPECT_EQ(note(none, "モデルに無い"), "モデルに無いので描いていない物：軒樋・雪止め・トップライト・換気棟・竪樋（位置は配置図の排水の入力で入ります）。");
  ok("add_roof_part", {{"kind", "roof_gutter"}, {"roof", r}, {"all", true}, {"product", "硬質塩ビ"}});
  ok("add_roof_part", {{"kind", "downspout"}, {"roof", r}, {"at", {150, -600}}});
  ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {2000, 1200}}});
  ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {6000, 1200}}});
  const auto some = view();
  EXPECT_EQ(note(some, "モデルに無い"), "モデルに無いので描いていない物：雪止め・換気棟。");
  EXPECT_EQ(legends(some)["軒樋"], 2);
  EXPECT_EQ(legends(some)["トップライト"], 6);  // its outline and its cross, two of them
  EXPECT_TRUE(some.symbols.count("mep_mark:downspout"));  // lane marks1
  EXPECT_TRUE(named(some, "トップライト　780×980（2 か所）"));
  EXPECT_TRUE(named(some, "軒樋　半丸 105・硬質塩ビ"));
  EXPECT_EQ(legends(some)["屋根の外形（軒先・けらばなど）"], legends(none)["屋根の外形（軒先・けらばなど）"]);
  ok("add_roof_part", {{"kind", "snow_guard"}, {"roof", r}, {"all", true}});
  ok("add_roof_part", {{"kind", "ridge_vent"}, {"roof", r}, {"at", {4000, 3000}}});
  EXPECT_EQ(note(view(), "モデルに無い"), "");
  // The elevation from the south names what is on that side; the site plan has the 竪樋 alone.
  auto south = draw::elevationView(m.document(), 0);
  south.paperScale = 100;
  const auto e = draw::makeView(m.document(), south);
  ASSERT_TRUE(e) << e.error();
  for (const char* word : {"軒樋", "竪樋", "雪止め", "トップライト", "換気棟"}) EXPECT_TRUE(named(*e, word)) << word;
  auto north = draw::elevationView(m.document(), 2);
  north.paperScale = 100;
  const auto n = draw::makeView(m.document(), north);
  ASSERT_TRUE(n);
  EXPECT_FALSE(named(*n, "トップライト"));
  EXPECT_FALSE(named(*n, "竪樋"));
  EXPECT_EQ(ok("area_table"), areas);  // a skylight takes nothing off the building area, a gutter adds nothing
  // What is on the far side is not named: another roof's vent behind this building.
  const auto low = roof(over("gable", 0, 9000, 8000, 12000, 300));
  ok("add_roof_part", {{"kind", "ridge_vent"}, {"roof", low}, {"at", {4000, 10500}}, {"mark", "R2"}});
  for (const auto& p : parts("ridge_vent"))
    if (p.roof == r) ok("remove_roof_part", {{"id", p.id}});
  const auto behind = draw::makeView(m.document(), south);
  ASSERT_TRUE(behind);
  EXPECT_FALSE(named(*behind, "換気棟"));
  ok("remove_roof_part", {{"id", parts("ridge_vent").at(0).id}});
  ASSERT_TRUE(m.remove({low}));
  const auto t = doc::specSheetTable(m.document(), {});
  std::map<std::string, std::string> rows;
  for (const auto& row : t.rows) rows[row[1]] = row[2];
  EXPECT_EQ(rows["軒樋"], "半丸 105・硬質塩ビ　延べ 17.2 m");
  EXPECT_EQ(rows["トップライト"], "780×980　2 か所");
  EXPECT_EQ(rows["竪樋"], "1 か所　φ60");
  EXPECT_TRUE(has(rows["雪止め"], "アングル 50×50"));
  // The envelope's calculation says that it has not taken them in.
  int told = 0;
  for (const auto& miss : doc::envelopeInputs(m.document()).missing) told += has(miss.what, "トップライト");
  EXPECT_EQ(told, 2);
}

// The side of a skylight's opening that looks up a little is no slope: not in the framing plan's falls, the elevations'
// pitches or the layers of a cut; a wall under it stops where the roof does.
TEST_F(Parts, TheOpeningsSidesAreNoSlopesOfTheRoof) {
  house();
  ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 120}, {"height", 2700}, {"base", 0}});
  const auto r = roof(over("gable"));
  ok("set_roof_type", {{"ids", {r}}, {"type", "slate"}});
  std::string inner;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall" && box(o.id)[0] > 1000 && box(o.id)[3] < 7000) inner = o.id;
  ok("fit_walls_to_roof", {{"ids", {inner}}, {"roof", r}});
  const double top = box(inner)[5];
  const auto pitches = [](const draw::View& v) {
    std::vector<std::string> out;
    for (const auto& b : v.bracingMarks)
      if (has(b.text, "/10")) out.push_back(b.text);
    std::sort(out.begin(), out.end());
    return out;
  };
  const auto elevation = [&](int side) {
    auto s = draw::elevationView(m.document(), side);
    s.paperScale = 100;
    const auto v = draw::makeView(m.document(), s);
    EXPECT_TRUE(v) << v.error();
    return pitches(*v);
  };
  const auto cut = [&] {
    auto s = draw::sectionView(gp_Pnt(2000, 0, 0), gp_Dir(1, 0, 0));
    s.paperScale = 20;
    s.hatchScale = 20;
    const auto v = draw::makeView(m.document(), s);
    EXPECT_TRUE(v) << v.error();
    return v->items.size();
  };
  const auto before = elevation(1);
  const auto items = cut();
  const std::string light = ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {4000, 1200}}}).at("parts")[0].at("id");
  EXPECT_TRUE(parts("skylight")[0].lost.empty());
  EXPECT_EQ(elevation(1), before);
  EXPECT_NEAR(double(cut()), double(items), 0.5);  // clear of the opening: the same section
  EXPECT_NEAR(box(inner)[5], top, 1);
  EXPECT_TRUE(sound(inner));
}

TEST_F(Parts, ASkylightLightsARoomOnlyWithTheRoomAndTheFactorGiven) {
  house();
  const auto r = roof(over("gable"));
  ok("create_room", {{"at", {4000, 3000}}, {"name", "居間"}});
  const auto area = [&] {
    for (const auto& e : doc::roomOpeningInputs(m.document()).rooms)
      if (e.room.name == "居間") return e.daylightArea;
    return -1.0;
  };
  const std::string id = ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {4000, 1200}}, {"width", 1000}, {"length", 1000}, {"room", "居間"}}).at("parts")[0].at("id");
  EXPECT_NEAR(area(), 0, 1);
  EXPECT_TRUE(has(ok("roof_parts").at("parts")[0].at("daylight"), "数えていない"));
  ok("change_roof_part", {{"id", id}, {"daylight_factor", 3.0}});
  EXPECT_NEAR(area(), 3e6, 1);
  EXPECT_TRUE(has(refused("change_roof_part", {{"id", id}, {"daylight_factor", 3.1}}), "3.0"));
  ok("change_roof_part", {{"id", id}, {"daylight_factor", nullptr}});
  EXPECT_NEAR(area(), 0, 1);
}

TEST_F(Parts, TheCommandsReadBackRefuseAndAreKeptInTheFile) {
  house();
  const auto r = roof(over("gable"));
  const json lines = ok("roof_parts").at("roofs")[0].at("lines");
  EXPECT_EQ(lines.size(), 3u);  // two eaves, a ridge
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "gutter"}, {"roof", r}, {"all", true}}), "roof_gutter"));
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "downspout"}, {"roof", r}, {"at", {0, -600}}, {"rows", 2}}), "rows はありません"));
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "roof_gutter"}, {"roof", r}}), "at"));
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "roof_gutter"}, {"roof", "no"}, {"at", {0, 0}}}), "屋根が見つかりません"));
  EXPECT_TRUE(has(refused("add_roof_part", {{"kind", "downspout"}, {"from_drainage", true}}), "竪樋がありません"));
  const json made = ok("add_roof_part", {{"kind", "roof_gutter"}, {"roof", r}, {"at", {4000, -600}}, {"shape", "box"}, {"width", 120}, {"height", 100}}).at("parts")[0];
  ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {4000, 1200}}});
  EXPECT_TRUE(sound(made.at("id")));
  EXPECT_EQ(ok("roof_parts", {{"roof", r}}).at("parts")[0], made);
  // To the other eave.
  const json moved = ok("change_roof_part", {{"id", made.at("id")}, {"at", {4000, 6600}}, {"width", 150}});
  EXPECT_NEAR(moved.at("at")[1].get<double>(), 6600, 0.5);
  EXPECT_NEAR(box(made.at("id"))[4], 6750, 1);
  const auto path = std::filesystem::temp_directory_path() / "sbr_roofparts1.sbr";
  ASSERT_TRUE(m.save(path.u8string()));
  const json before = ok("roof_parts");
  doc::Modeler again;
  ASSERT_TRUE(again.load(path.u8string()));
  CommandApi other{again};
  EXPECT_EQ(json::parse(other.execute(json{{"command", "roof_parts"}, {"args", json::object()}}.dump())).at("result"), before);
  std::filesystem::remove(path);
}
