// Lane drawpolish1 (docs/lanes/drawpolish1.md): leaders on what they name; the insulation's pattern and words in its layer;
// the braces cut in a wall named; the ventilation's openings to the outside; the roofs' water off the sewer's diagram.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/VentOutlets.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
constexpr double M = 910.0;
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Polish : testing::Test {
  doc::Modeler m;
  sbr::api::CommandApi api{m};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, std::move(args));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  std::vector<std::string> walls;
  std::string roof;
  void house() {
    ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}})}});
    ok("create_wall", {{"points", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
    roof = ok("create_roof", {{"outline", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}}}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4},
                              {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}}).at("id");
    ok("set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}});
    ok("create_room", {{"at", {3000, 2700}}, {"base", 0}, {"name", "居間"}});
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") walls.push_back(o.id);
  }
  void insulate() {
    ok("set_insulation", {{"ids", walls}, {"material", "グラスウール 16K"}, {"thickness_mm", 100}, {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok("set_insulation", {{"ids", {roof}}, {"material", "グラスウール 16K"}, {"thickness_mm", 180}, {"placement", "fill"}, {"source", "架空のカタログ"}});
  }
  void site() {
    const auto made = m.createPolygon({gp_Pnt(-4000, -4000, -500), gp_Pnt(12000, -4000, -500), gp_Pnt(12000, 9000, -500), gp_Pnt(-4000, 9000, -500)}, "敷地");
    ASSERT_TRUE(made);
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*made, "架空の地積測量図"}));
    ok("set_site_drainage",
       {{"points", {{{"kind", "sewage_basin"}, {"at", {9500, 1000}}, {"name", "No.1"}}, {{"kind", "sewage_basin"}, {"at", {9500, 5000}}, {"name", "No.2"}},
                    {{"kind", "public_basin"}, {"at", {9500, 8500}}, {"name", "公共汚水桝"}}, {{"kind", "rain_basin"}, {"at", {-2500, 1000}}, {"name", "雨水浸透桝1"}},
                    {{"kind", "downspout"}, {"at", {-300, -300}}, {"name", "1"}}}},
        {"routes", {{{"kind", "sewage"}, {"points", {{9500, 1000}, {9500, 5000}, {9500, 8500}}}, {"label", "汚水管 VUφ100"}}}},
        {"rain_outlet", "敷地内浸透"}, {"no_retaining_wall", true}, {"source", "架空の台帳"}});
  }
  doc::DrawingSet set() {
    doc::DrawingSetSpec spec;
    spec.purpose = "construction";
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static const draw::Sheet* sheet(const doc::DrawingSet& s, const std::string& name) {
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (has(s.names[k], name)) return &s.sheets[k];
    return nullptr;
  }
};
}  // namespace

// The check itself: a tip on a line is well, one 3 mm off every line is found.
TEST(LeaderTip, OffEveryLineIsFound) {
  draw::Sheet sheet;
  sheet.scale = 100;
  draw::Item line;
  line.kind = draw::Item::Kind::Line;
  line.pen = draw::Pen::Visible;
  line.points = {gp_Pnt2d(0, 0), gp_Pnt2d(5000, 0)};
  draw::Item tip;
  tip.kind = draw::Item::Kind::Arc;
  tip.pen = draw::Pen::Text;
  tip.radius = 40;
  tip.sweep = 360;
  tip.leaderTip = true;
  tip.text = "汚水管";
  tip.centre = gp_Pnt2d(1000, 0);
  sheet.items = {line, tip};
  const auto off = [&] {
    std::vector<std::string> out;
    for (const auto& f : draw::checkSheet(sheet))
      if (f.kind == "leader_off_target") out.push_back(f.text);
    return out;
  };
  EXPECT_TRUE(off().empty());
  sheet.items[1].centre = gp_Pnt2d(1000, 300);
  EXPECT_EQ(off(), std::vector<std::string>{"汚水管"});
}

TEST_F(Polish, TheLeadersOfTheSitePlansEndOnTheBasinsAndThePipes) {
  house();
  site();
  const auto made = set();
  int tips = 0;
  for (const char* name : {"配置図", "外構図"}) {
    const draw::Sheet* s = sheet(made, name);
    ASSERT_TRUE(s) << name;
    for (const auto& f : draw::checkSheet(*s)) EXPECT_NE(f.kind, "leader_off_target") << name << ": " << f.text;
    for (const auto& i : s->items) {
      if (!i.leaderTip) continue;
      ++tips;
      // A basin's own leader ends in its circle (drawn round the point given), not beside it.
      for (const auto& [words, u, v] : std::vector<std::tuple<std::string, double, double>>{{"汚 No.1", 9500, 1000}, {"汚 No.2", 9500, 5000}})
        if (i.text == words) {
          const bool inside = std::any_of(s->items.begin(), s->items.end(), [&](const draw::Item& c) {
            return c.kind == draw::Item::Kind::Arc && !c.leaderTip && i.centre.Distance(c.centre) < c.radius;
          });
          EXPECT_TRUE(inside) << name << " " << words;
        }
    }
  }
  EXPECT_GT(tips, 0);
}

TEST_F(Polish, TheInsulationIsInTheLayerItIsGivenForAndToldThere) {
  house();
  const auto detail = [&](const std::string& name) {
    for (auto& d : doc::partialDetails(m.document()))
      if (d.name == name) return d;
    ADD_FAILURE() << name;
    return doc::PartialDetail{};
  };
  const auto words = [](const doc::PartialDetail& d) {
    std::string out;
    for (const auto& i : d.view.items)
      if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    return out;
  };
  const auto zigzags = [](const doc::PartialDetail& d) {
    return d.view.hatchPatterns.count(3);
  };
  // None given: no pattern and no words.
  const doc::Object* wall = m.document().find(walls.front());
  ASSERT_TRUE(wall);
  EXPECT_TRUE(doc::insulatedLayers(m.document(), *wall).empty());
  auto eave = detail("部分詳細図（軒先）");
  EXPECT_EQ(zigzags(eave), 0u);
  EXPECT_FALSE(has(words(eave), "グラスウール"));

  insulate();
  const auto in = doc::insulatedLayers(m.document(), *m.document().find(walls.front()));
  ASSERT_EQ(in.size(), 1u);
  EXPECT_TRUE(has(doc::Modeler::layerUsage(m.document(), *m.document().find(walls.front()))->layers[in.front()].name, "柱"));
  eave = detail("部分詳細図（軒先）");
  const std::string told = words(eave);
  EXPECT_TRUE(has(told, "断熱材 グラスウール 16K")) << told;
  std::string notes;
  for (const std::string& n : eave.view.calculationNotes) notes += n + "\n";
  EXPECT_TRUE(has(notes, "要確認：屋根の断熱材 180 mm")) << notes;  // 180 mm do not go in the rafters' 60
  // The insulation stays over the rooms: nothing of it out over the eave.
  double eaveMost = 0;
  for (const auto& i : eave.view.items)
    if (i.pen == draw::Pen::Insulation)
      for (const auto& p : i.points) eaveMost = std::max(eaveMost, std::max(-p.X() - 200.0, 0.0));
  EXPECT_LT(eaveMost, 1.0);
}

TEST_F(Polish, WhatKeepsRainAndInsectsOutOfTheVentilationsOpeningsIsGivenAndShown) {
  house();
  const std::string vent = ok("place_device", {{"kind", "supply_vent"}, {"position", {3000, 60, 2100}}, {"airflow", {0, 1}}}).at("id");
  const std::string alarm = ok("place_device", {{"kind", "smoke_detector"}, {"position", {3000, 2000, 2700}}}).at("id");
  ok("set_equipment", {{"items", {{{"kind", "ventilation"}, {"name", "壁付式第三種換気設備"}, {"count", 1}}}}});
  const auto row = [&] {
    for (const auto& r : doc::equipmentTable(m.document()).rows)
      if (r[0] == "換気の外の口") return r;
    return std::vector<std::string>(7);
  };
  EXPECT_TRUE(has(row()[1], "未入力")) << row()[1];
  EXPECT_TRUE(has(row()[3], "居間")) << row()[3];
  EXPECT_EQ(row()[5], "1");
  const auto steps = m.history().undoCount();
  ok("change_device", {{"id", vent}, {"outside_guard", "深形フード・防虫網（架空）"}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_TRUE(has(row()[1], "深形フード・防虫網（架空）"));
  EXPECT_FALSE(has(row()[1], "未入力"));
  EXPECT_FALSE(call("change_device", {{"id", alarm}, {"outside_guard", "網"}}).value("ok", true));
  EXPECT_FALSE(call("change_device", {{"id", vent}, {"outside_guard", "1行目\n2行目"}}).value("ok", true));
  const json listed = ok("list_devices");
  EXPECT_TRUE(has(listed.dump(), "深形フード"));
  ok("change_device", {{"id", vent}, {"outside_guard", ""}});
  EXPECT_TRUE(has(row()[1], "未入力"));
}

TEST_F(Polish, TheRoofsWaterIsNotHungOnThePublicSewagesBasin) {
  house();
  site();
  for (const auto& b : doc::drainBasins(m.document())) EXPECT_NE(b.kind, "downspout");
  const auto system = doc::plumbingSystem(m.document());
  std::string rain;  // its own way (lane auditfix1)
  for (const auto& n : system.rain) rain += n.label + "\n";
  EXPECT_TRUE(has(rain, "敷地内浸透")) << rain;
  for (const auto& n : system.drain) EXPECT_FALSE(has(n.label, "竪樋")) << n.label;
}
