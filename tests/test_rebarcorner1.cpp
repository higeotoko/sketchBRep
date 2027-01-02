// Lane rebarcorner1 (docs/lanes/rebarcorner1.md): the bars where stems meet, at the base's corners, round the openings and in the
// 土間, on the construction set.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "../src/core/src/RebarPanels.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RebarDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using nlohmann::json;
using Kind = doc::StemNode::Kind;

namespace {
constexpr double M = 910;
const json kMat = {{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"web", {{"bar", "D10"}, {"count", 1}}},
                   {"vertical", {{"bar", "D10"}, {"pitch", 300}, {"hook", true}}}, {"slab", {{"bar", "D13"}, {"pitch", 300}, {"both_ways", true}, {"layers", 2}}},
                   {"cover_stem", 40}, {"cover_base", 60}};
const json kStrip = {{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"web", {{"bar", "D10"}, {"count", 1}}},
                     {"vertical", {{"bar", "D10"}, {"pitch", 300}, {"hook", true}}}, {"footing", {{"bar", "D10"}, {"pitch", 300}}}, {"footing_edge", {{"bar", "D10"}}},
                     {"cover_stem", 40}, {"cover_base", 60}};
const json kLengths = {{"lap", 40}, {"anchorage", 35}, {"bend", 4}, {"corner", {{"bar", "D10"}, {"count", 1}, {"leg", 400}}}, {"lap_shift", 700}, {"lap_place", "架空の指定"},
                       {"earth_floor", {{"bar", "D10"}, {"pitch", 200}, {"cover", 50}}}, {"earth_dowel", {{"bar", "D10"}, {"pitch", 300}}}, {"porch_floor", {{"bar", "D10"}, {"pitch", 200}, {"cover", 50}}}};
json with(json a, const json& b) {
  a.update(b);
  return a;
}
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

struct RebarCorner1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string plan;
  json run(const std::string& command, const json& args) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // 6 × 4 bays; the inner stems meet in a cross at (4,2) and run into the outer ones in T's.
  void house(json inputs) {
    m.newDocument();
    const json sills = {{{"from", {4, 0}}, {"to", {4, 4}}}, {{"from", {0, 2}}, {"to", {6, 2}}}};
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", sills}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    inputs["frame"] = f.at("frame"), inputs["passages_auto"] = false;
    plan = ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  void again(const json& inputs) {
    ok("generate_foundation", {{"replace", plan}, {"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  double top() { return json::parse(m.document().find(plan)->attributes.at("foundation_plan")).at("top_z").get<double>(); }
  // Every sheet goes on A3, no word under 2.5 mm nor over another, no bar out of the concrete or through another. What is said on them.
  std::string sheets(const std::string& what) {
    if (const char* out = std::getenv("SBR_REBARDRAW")) EXPECT_TRUE(bool(m.save(std::string(out) + "/" + what + ".sbr")));  // to look at
    std::string said;
    for (const auto& s : doc::rebarDetailSheets(m.document())) {
      const std::string which = what + " " + s.view.spec.title;
      draw::SheetSpec spec;
      spec.scale = s.view.spec.paperScale, spec.paper = "A3", spec.frame = true;
      // Lane marks1: where a cut is drawn the legend has the concrete's mark (a sheet of the slab from above alone has no cut).
      if (std::any_of(s.view.items.begin(), s.view.items.end(), [](const auto& i) { return i.text.find("切った形") != std::string::npos; }))
        EXPECT_TRUE(s.view.hatchPatterns.count(7)) << which << ": the concrete's mark in the legend";
      EXPECT_TRUE(std::none_of(s.view.items.begin(), s.view.items.end(), [](const auto& i) { return i.kind == draw::Item::Kind::Fill && i.rgb == 0xFFFFFF; })) << which;
      const auto made = draw::layoutSheet(s.view, spec);
      EXPECT_TRUE(bool(made)) << which << ": " << made.error();
      if (!made) continue;
      EXPECT_EQ(made->paper, "A3") << which;
      EXPECT_DOUBLE_EQ(made->scale, spec.scale) << which;
      for (const auto& f : draw::checkSheet(*made, 50)) ADD_FAILURE() << which << ": " << f.kind << " " << f.text << " " << f.other;
      EXPECT_FALSE(s.parts.empty()) << which;
      for (const auto& p : s.parts) {
        for (const auto& f : doc::barFaults(p)) ADD_FAILURE() << which << ": " << f;
      }
      for (const auto& i : s.view.items) {
        said += i.text + "\n";
        if (i.kind == draw::Item::Kind::Text) EXPECT_GE(i.height, 2.5) << which << ": " << i.text;
      }
      for (const auto& d : s.view.dimensions) said += d.text + "\n";
      for (const auto& n : s.view.calculationNotes) said += n + "\n";
    }
    return said;
  }
  static std::string cells(const draw::Table& t) {
    std::string s;
    for (const auto& r : t.rows)
      for (const auto& c : r) s += c + "|";
    return s;
  }
};
}  // namespace

TEST_F(RebarCorner1, TheJointsAreReadFromTheConcrete) {
  for (const char* type : {"mat", "strip"}) {
    house({{"type", type}, {"rebar", std::string(type) == "mat" ? kMat : kStrip}});
    std::map<Kind, int> count;
    for (const auto& n : doc::stemNodes(m.document(), plan)) {
      ++count[n.kind];
      EXPECT_FALSE(n.place.empty());
      EXPECT_NEAR(n.through, 150, 1);
      EXPECT_NEAR(std::remainder(n.at.X(), M), 0, 1);
      EXPECT_NEAR(std::remainder(n.at.Y(), M), 0, 1);
    }
    EXPECT_EQ(count[Kind::Corner], 4) << type;
    EXPECT_EQ(count[Kind::Tee], 4) << type;
    EXPECT_EQ(count[Kind::Cross], 1) << type;
  }
}

// An opening beside a joint does not take the joint away, and its own ends are no stems.
TEST_F(RebarCorner1, AnOpeningIsNoJoint) {
  house({{"type", "strip"}, {"rebar", kStrip}, {"passages", json::array({{{"at", {2 * M, 2 * M}}, {"width", 600}, {"height", 330}}})}});
  EXPECT_EQ(doc::stemNodes(m.document(), plan).size(), 9u);
}

TEST_F(RebarCorner1, NoLengthIsWrittenThatWasNotGiven) {
  for (const char* type : {"mat", "strip"}) {
    house({{"type", type}, {"rebar", std::string(type) == "mat" ? kMat : kStrip}});
    const std::string said = sheets(std::string(type) + "_unset");
    for (const char* part : {"立上りの隅（L 形）", "立上りの T 字", "立上りの十字", "重ね 未入力", "定着 未入力", "隅の補強筋 未入力"}) EXPECT_TRUE(has(said, part)) << type << " " << part;
    EXPECT_FALSE(has(said, "d＝")) << type << "\n" << said;
    EXPECT_TRUE(has(said, std::string(type) == "mat" ? "耐圧盤の鉄筋の重ね" : "底盤の隅（布基礎）")) << type;
    EXPECT_FALSE(has(said, "スリーブ")) << type;
    EXPECT_FALSE(has(said, "土間の配筋：")) << type;
  }
}

TEST_F(RebarCorner1, TheLengthsGivenAreDrawnAndWritten) {
  for (const char* type : {"mat", "strip"}) {
    house({{"type", type}, {"rebar", with(std::string(type) == "mat" ? kMat : kStrip, kLengths)}});
    const std::string said = sheets(std::string(type) + "_given");
    EXPECT_TRUE(has(said, "重ね 40d＝520")) << said;
    EXPECT_TRUE(has(said, "定着 35d＝455")) << said;
    EXPECT_TRUE(has(said, "隅の補強筋 1-D10（片足 400）")) << said;
    if (std::string(type) == "mat") EXPECT_TRUE(has(said, "ずらし 700") && has(said, "架空の指定")) << said;
    // As long as written: the bend's outer side to the tip.
    bool corner = false;
    for (const auto& s : doc::rebarDetailSheets(m.document()))
      for (const auto& p : s.parts)
        for (const auto& b : p.bars)
          if (b.role == "corner" && !corner) {
            corner = true;
            double lo = 1e300, hi = -1e300;
            for (const auto& q : b.shape.outline) lo = std::min(lo, q.X()), hi = std::max(hi, q.X());
            EXPECT_NEAR(hi - lo, 400, 1);
          }
    EXPECT_TRUE(corner);
  }
}

// Two main bars side by side in a narrow stem: what does not go in is told, what is drawn is sound.
TEST_F(RebarCorner1, WhatDoesNotGoInIsTold) {
  json r = with(kMat, kLengths);
  r["top"]["count"] = 2;
  house({{"type", "mat"}, {"rebar", r}, {"stem_width", 120}});
  const std::string said = sheets("narrow");
  EXPECT_TRUE(has(said, "要確認：幅 120 の立上りには、上端主筋が")) << said;
}

TEST(RebarSleeve, TheWordsOfTheBarsAreRead) {
  std::string rest;
  const auto bars = doc::rebar::sleeveBarsOf("斜め 4-D13・縦筋 2-D13、横2-D10", &rest);
  ASSERT_EQ(bars.size(), 3u);
  EXPECT_EQ(bars[0].way, 'd'); EXPECT_EQ(bars[0].count, 4); EXPECT_EQ(bars[0].bar.dia, 13);
  EXPECT_EQ(bars[1].way, 'v'); EXPECT_EQ(bars[2].way, 'h'); EXPECT_EQ(bars[2].bar.dia, 10);
  EXPECT_TRUE(rest.empty());
  EXPECT_TRUE(doc::rebar::sleeveBarsOf("既製の補強リング", &rest).empty());
  EXPECT_EQ(rest, "既製の補強リング");
}

TEST_F(RebarCorner1, TheSleevesAndThePassageAreCutWithTheirBars) {
  for (const char* type : {"mat", "strip"}) {
    const bool mat = std::string(type) == "mat";
    const json passage = {{"at", {2 * M, 2 * M}}, {"width", 600}, {"height", 330}, {"reinforcement", {{"bar", "D13"}, {"extend", 550}, {"diagonal", "D10"}, {"anchorage", 400}}}};
    house({{"type", type}, {"rebar", with(mat ? kMat : kStrip, kLengths)}, {"stem_height", 600}, {"passages", json::array({passage})}});
    const double z = top() - 300;
    const auto pipe = [&](double x, json more) {
      json a = {{"system", "drain"}, {"points", {{x, -1000, z - 20}, {x, 700, z + 14}}}, {"size", "100φ"}};  // (lane drawfix3: with its fall)
      a.update(more);
      ok("set_pipe_run", a);
    };
    pipe(1300, {{"sleeve", "150φ"}, {"sleeve_bars", "斜め 4-D13・縦 2-D13・横 2-D10"}});
    pipe(2200, json::object());
    pipe(4100, {{"sleeve", "150φ"}, {"sleeve_bars", "既製の補強リング"}});
    ok("set_pipe_run", {{"system", "drain"}, {"points", {{4800, -1000, z + 250}, {4800, 700, z + 284}}}, {"size", "100φ"}});  // out of the stem's top
    const std::string said = sheets(std::string(type) + "_open");
    EXPECT_TRUE(has(said, "スリーブ S4 は、立上りの中に全部は入らない")) << said;
    for (const char* part : {"人通口の縦の断面", "開口の横筋 D13", "斜め 4-D13", "縦 2-D13", "補強筋 未入力", "スリーブの径 未入力", "既製の補強リング", "S1（", "S2（", "S3（"})
      EXPECT_TRUE(has(said, part)) << type << " " << part << "\n" << said;
    const std::string list = cells(doc::rebarListTable(m.document()));
    for (const char* part : {"人通口の斜め筋|D10", "スリーブの補強筋|斜め 4-D13", "スリーブの補強筋|未入力|S2", "隅の補強筋|1-D10"}) EXPECT_TRUE(has(list, part)) << part << "\n" << list;
    // The diagonals keep the cover off the sleeve.
    int diagonals = 0;
    for (const auto& s : doc::rebarDetailSheets(m.document()))
      for (const auto& p : s.parts)
        for (const auto& b : p.bars)
          if (b.role == "sleeve_d") {
            ++diagonals;
            double cx = 0, cy = 0, near = 1e300;
            for (const auto& q : p.hole) cx += q.X() / p.hole.size(), cy += q.Y() / p.hole.size();
            for (std::size_t k = 1; k < b.shape.centre.size(); ++k) {
              const gp_Pnt2d a = b.shape.centre[k - 1], c = b.shape.centre[k];
              const double len = a.Distance(c), t = len > 0 ? std::clamp(((cx - a.X()) * (c.X() - a.X()) + (cy - a.Y()) * (c.Y() - a.Y())) / (len * len), 0.0, 1.0) : 0;
              near = std::min(near, gp_Pnt2d(cx, cy).Distance({a.X() + t * (c.X() - a.X()), a.Y() + t * (c.Y() - a.Y())}));
            }
            EXPECT_NEAR(near, 75 + 40 + 6.5, 0.5);
          }
    EXPECT_EQ(diagonals, 4) << type;
  }
}

TEST_F(RebarCorner1, TheEarthFloorAndThePorchHaveTheirBars) {
  m.newDocument();
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
  ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2900}, {"base", fl - 200}});
  ok("create_wall", {{"points", json::array({{4 * M, 0}, {4 * M, 2 * M}, {6 * M, 2 * M}})}, {"type", "interior_board"}, {"height", 2700}, {"base", fl}});
  const std::string room = ok("create_room", {{"at", {5 * M, M}}, {"base", fl}, {"name", "玄関"}}).at("id");
  ok("generate_foundation", {{"inputs", {{"frame", f.at("frame")}, {"rebar", kStrip}, {"passages_auto", false}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("make_earth_floor", {{"room", room}, {"floor_offset", -180}});
  for (const auto& o : m.document().objects())
    if (o.attributes.count("foundation_plan")) plan = o.id;
  const std::string outer = ok("place_openings", {{"face_normal", {0, -1, 0}}, {"at", {5 * M, 0, fl + 900}}, {"width", 900}, {"height", 2200}, {"sill", 20}})["host"];
  ok("set_opening_fittings", {{"host", outer}, {"fitting", {{"type", "swing_single"}}}});
  ok("make_porch", {{"host", outer}, {"opening", 1}, {"type", "canopy"}, {"width", 1365}, {"depth", 1210}, {"top", fl - 200}, {"ground", 0}});
  std::string said = sheets("floor_unset");
  for (const char* part : {"土間の配筋：玄関", "土間の鉄筋 未入力", "立上りからの差し筋 未入力", "ポーチの土間の鉄筋 未入力"}) EXPECT_TRUE(has(said, part)) << part << "\n" << said;
  again({{"rebar", with(kStrip, kLengths)}});
  said = sheets("floor_given");
  for (const char* part : {"土間の鉄筋 D10@200 縦横", "立上りからの差し筋 D10@300", "ポーチの土間の鉄筋 D10@200 縦横", "かぶり 50"}) EXPECT_TRUE(has(said, part)) << part << "\n" << said;
  EXPECT_TRUE(has(cells(doc::rebarListTable(m.document())), "土間の差し筋|D10@300"));
}

// On the construction set only, with the list beside the first; no bars given: no sheets.
TEST_F(RebarCorner1, OnlyTheConstructionSetHasThem) {
  house({{"type", "mat"}, {"rebar", kMat}});
  const auto titles = [&](const std::string& purpose) {
    std::string all;
    for (const auto& s : ok("check_drawing_set", {{"purpose", purpose}}).value("sheets", json::array())) all += s.dump() + "\n";
    return all;
  };
  const std::string construction = titles("construction");
  EXPECT_TRUE(has(construction, "立上り・底盤の隅の配筋")) << construction;
  EXPECT_FALSE(has(titles("submit"), "立上り・底盤の隅の配筋"));
  again({{"rebar", nullptr}});
  EXPECT_TRUE(doc::rebarDetailSheets(m.document()).empty());
  EXPECT_TRUE(doc::rebarListTable(m.document()).rows.empty());
}

TEST_F(RebarCorner1, TheNewInputsAreChecked) {
  house({{"type", "mat"}, {"rebar", kMat}});
  const auto refused = [&](const json& more) {
    return !run("generate_foundation", {{"replace", plan}, {"inputs", {{"rebar", with(kMat, more)}}}, {"preview", false}, {"expected_revision", m.history().revision()}}).value("ok", true);
  };
  EXPECT_TRUE(refused({{"corner", {{"bar", "13"}}}}));
  EXPECT_TRUE(refused({{"corner", {{"bar", "D10"}, {"leg", 1}}}}));
  EXPECT_TRUE(refused({{"earth_floor", {{"bar", "D10"}}}}));
  EXPECT_TRUE(refused({{"earth_dowel", {{"bar", "D10"}, {"pitch", 200}, {"cover", 30}}}}));
  EXPECT_TRUE(refused({{"lap_shift", 0}}));
  again({{"rebar", with(kMat, kLengths)}});
  const json kept = json::parse(m.document().find(plan)->attributes.at("foundation_plan")).at("inputs").at("rebar");
  for (const auto& [k, v] : kLengths.items()) EXPECT_EQ(kept.at(k), v) << k;
}
