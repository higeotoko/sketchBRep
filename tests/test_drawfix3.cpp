// Lane drawfix3 (docs/lanes/drawfix3.md): the drawings say of a thing what it is where it is: the stem a sleeve goes through, the
// corner a mat ends at, a drain's height, a handrail and its wall, the packing under a sill. Houses of its own, no example's.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "../src/core/src/DrainHeights.h"
#include "../src/core/src/FoundationStems.h"
#include "../src/core/src/RebarPanels.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/RebarDetails.h"
#include "sbr/doc/SiteFit.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double M = 910;
const json kBars = {{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"web", {{"bar", "D10"}, {"count", 1}}},
                    {"vertical", {{"bar", "D10"}, {"pitch", 300}, {"hook", true}}}, {"slab", {{"bar", "D13"}, {"pitch", 300}, {"both_ways", true}, {"layers", 2}}},
                    {"footing", {{"bar", "D10"}, {"pitch", 300}}}, {"cover_stem", 40}, {"cover_base", 60}};
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

struct DrawFix3 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string plan;
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // 6 × 4 bays, two interior sills meeting in an L at (4, 2): `cross`: running through instead.
  void house(json inputs, bool cross = false) {
    m.newDocument();
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json sills = cross ? json{{{"from", {4, 0}}, {"to", {4, 4}}}, {{"from", {0, 2}}, {"to", {6, 2}}}} : json{{{"from", {4, 0}}, {"to", {4, 2}}}, {{"from", {0, 2}}, {"to", {4, 2}}}};
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", sills}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    inputs["frame"] = f.at("frame"), inputs["passages_auto"] = false;
    if (!inputs.contains("rebar")) {
      inputs["rebar"] = kBars;
      inputs["rebar"].erase(inputs.at("type") == "mat" ? "footing" : "slab");
    }
    plan = ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  double top() { return json::parse(m.document().find(plan)->attributes.at("foundation_plan")).at("top_z").get<double>(); }
  std::string pipe(const char* system, json points, json more = json::object()) {
    json a = {{"system", system}, {"points", std::move(points)}, {"size", "75φ"}};
    a.update(more);
    return ok("set_pipe_run", a).value("id", std::string());
  }
  // Across the front stem at x, and across the interior one along y = 2.
  std::string front(double x, double z, json more = json::object(), const char* system = "water") { return pipe(system, {{x, -800, z}, {x, 700, z}}, std::move(more)); }
  std::string inner(double x, double z, json more = json::object(), const char* system = "water") { return pipe(system, {{x, 2 * M - 700, z}, {x, 2 * M + 700, z}}, std::move(more)); }
  struct Drawn {
    std::string said;
    double high = 0;  // of the concrete
    std::vector<std::string> roles;
  };
  // The drawings of the sleeves, by the first number each is for.
  std::map<std::string, Drawn> sleeves(std::string* notes = nullptr) {
    std::map<std::string, Drawn> out;
    for (const auto& s : doc::rebarDetailSheets(m.document())) {
      if (notes)
        for (const auto& n : s.view.calculationNotes) *notes += n + "\n";
      std::string places;
      for (const auto& i : s.view.items) places += i.text + "\n";
      for (const auto& p : s.parts) {
        if (p.hole.empty()) continue;
        double lo = 1e300, hi = -1e300, cx = 0;
        for (const auto& q : p.concrete) lo = std::min(lo, q.Y()), hi = std::max(hi, q.Y());
        for (const auto& q : p.hole) cx += q.Y() / static_cast<double>(p.hole.size());
        Drawn d;
        d.said = places, d.high = hi - lo;
        for (const auto& b : p.bars) d.roles.push_back(b.role);
        out[std::to_string(std::lround(hi - lo)) + "/" + std::to_string(std::lround(hi - cx))] = d;
      }
    }
    return out;
  }
  const doc::PipeSleeve* sleeve(const doc::PipeSleeves& all, double x, double y) {
    for (const auto& s : all.sleeves)
      if (std::abs(s.at.X() - x) < 100 && std::abs(s.at.Y() - y) < 100) return &s;
    ADD_FAILURE() << "no sleeve at " << x << ", " << y;
    return nullptr;
  }
};
}  // namespace

// 1: as wide as each other, an outer stem is as high as it is, an interior one as it is; and whether it is one is where it stands.
TEST_F(DrawFix3, AStemIsAskedOfTheConcrete) {
  for (const char* type : {"mat", "strip"})
    for (const auto& [outer, inside] : {std::pair{150.0, 150.0}, std::pair{180.0, 150.0}, std::pair{120.0, 150.0}}) {
      house({{"type", type}, {"stem_width", outer}, {"inner_stem_width", inside}, {"stem_height", 700}, {"inner_stem_height", 550}});
      const doc::FoundationStems stems(m.document(), plan);
      const double base = top() - 700;
      const auto a = stems.at(gp_Pnt(1500, 0, base + 200), gp_Dir(0, 1, 0)), b = stems.at(gp_Pnt(1500, 2 * M, base + 200), gp_Dir(0, 1, 0));
      ASSERT_TRUE(a && b) << type;
      EXPECT_NEAR(a->top - a->low, 700, 1) << type;
      EXPECT_NEAR(b->top - b->low, 550, 1) << type;
      EXPECT_NEAR(a->width, outer, 0.5);
      EXPECT_NEAR(b->width, inside, 0.5);
      ASSERT_TRUE(a->outer && b->outer);
      EXPECT_TRUE(*a->outer) << type << " " << outer;
      EXPECT_FALSE(*b->outer) << type << " " << outer;
      // crossed at a slant it is no wider
      const auto slant = stems.at(gp_Pnt(1500, 2 * M, base + 200), gp_Dir(0.5, 0.866, 0));
      ASSERT_TRUE(slant);
      EXPECT_NEAR(slant->width, inside, 0.5);
      EXPECT_FALSE(stems.at(gp_Pnt(1500, M, base + 200), gp_Dir(0, 1, 0)));  // between them there is none
    }
}

// The sleeve's drawing has the height of the stem it goes through, and is told which: 850 and 700 with the 150 thick mat under them.
TEST_F(DrawFix3, ASleeveIsDrawnInItsOwnStem) {
  for (const double wide : {150.0, 180.0}) {
    house({{"type", "mat"}, {"stem_width", wide}, {"inner_stem_width", 150}, {"stem_height", 700}, {"inner_stem_height", 550}, {"slab_thickness", 150}, {"edge_depth", 0}});
    const double z = top() - 700 + 300;
    front(1500, z), inner(1500, z);
    const auto drawn = sleeves();
    ASSERT_EQ(drawn.size(), 2u) << wide;
    EXPECT_TRUE(drawn.count("850/400")) << drawn.begin()->first;
    EXPECT_TRUE(drawn.count("700/250")) << drawn.begin()->first;
    EXPECT_TRUE(has(drawn.begin()->second.said, "外周の立上り") && has(drawn.begin()->second.said, "内部の立上り")) << drawn.begin()->second.said;
  }
}

// What a hole meets is by its own stem too: at one height it is clear in the high stem and takes the top bar of the low one.
TEST_F(DrawFix3, TheBarsMetAreItsOwnStems) {
  house({{"type", "mat"}, {"stem_width", 150}, {"stem_height", 700}, {"inner_stem_height", 550}});
  const double z = top() - 700 + 480;
  front(1500, z), inner(1500, z);
  std::string notes;
  const auto drawn = sleeves(&notes);
  ASSERT_EQ(drawn.size(), 2u);
  int tops = 0;
  for (const auto& [key, d] : drawn) tops += static_cast<int>(std::count(d.roles.begin(), d.roles.end(), "top")) == 2;  // cut in two
  EXPECT_EQ(tops, 1);
  EXPECT_TRUE(has(notes, "上端主筋が当たる所")) << notes;
}

// Holes of one shape are one drawing, whatever goes through them.
TEST_F(DrawFix3, OneShapeIsDrawnOnce) {
  house({{"type", "mat"}, {"stem_height", 600}});
  const double z = top() - 300;
  front(1300, z, {{"size", "20A"}}), front(3000, z, {{"size", "20A"}}, "hot_water");
  EXPECT_EQ(sleeves().size(), 1u);
  int parts = 0;
  for (const auto& s : doc::rebarDetailSheets(m.document()))
    for (const auto& p : s.parts) parts += !p.hole.empty();
  EXPECT_EQ(parts, 1);
}

// 2: within a 人通口's width: no hole is drawn in a stem that is not there; it is said.
TEST_F(DrawFix3, WithinAPassageIsSaidNotDrawn) {
  for (const char* type : {"mat", "strip"}) {
    const bool mat = std::string(type) == "mat";
    house({{"type", type}, {"stem_height", 700}, {"passages", json::array({{{"at", {2 * M, 2 * M}}, {"width", 600}, {"height", 330}}})}});
    const double z = top() - 700 + (mat ? 480 : 200);  // in what is left over (under) the opening
    inner(2 * M + 100, z), inner(3200, z);
    const auto all = doc::pipeSleeves(m.document());
    ASSERT_EQ(all.sleeves.size(), 2u) << type;
    EXPECT_TRUE(sleeve(all, 2 * M + 100, 2 * M)->inPassage);
    EXPECT_FALSE(sleeve(all, 3200, 2 * M)->inPassage);
    std::string notes;
    EXPECT_EQ(sleeves(&notes).size(), 1u) << type;
    EXPECT_TRUE(has(notes, "は、人通口の幅の中にあります")) << notes;
  }
}

// 3: the mat's corners are where it ends: the four of the house, not where two interior stems meet.
TEST_F(DrawFix3, AMatsCornersAreWhereItEnds) {
  house({{"type", "mat"}});
  int corners = 0;
  for (const auto& n : doc::stemNodes(m.document(), plan)) corners += n.kind == doc::StemNode::Kind::Corner;
  EXPECT_EQ(corners, 5);  // the stems' own: the L inside too
  std::vector<doc::rebar::Make> made;
  const auto plans = doc::rebar::plansWithBars(m.document());
  ASSERT_EQ(plans.size(), 1u);
  doc::rebar::basePanels(m.document(), plans[0], made);
  std::vector<std::string> below;
  for (const auto& make : made)
    if (const auto p = make(20); p && has(p->below.at(0), "所：")) below = p->below;
  ASSERT_FALSE(below.empty());
  EXPECT_EQ(std::count(below[0].begin(), below[0].end(), 'X'), 4) << below[0];
}

// 5: a drain drawn level has no height till its slope and the 管底 it comes to are given; then it is worked out up the pipe.
TEST_F(DrawFix3, ADrainsHeightIsItsSlopes) {
  house({{"type", "mat"}, {"stem_height", 600}});
  const double z = top() - 200;  // over the ground, as a line is drawn under the floor
  const auto basin = [&](json more) {
    json p = {{"kind", "sewage_basin"}, {"at", {1500, -1000}}};
    p.update(more);
    ok("set_site_drainage", {{"points", {p}}, {"no_retaining_wall", true}, {"source", "架空の台帳"}});
  };
  basin(json::object());
  const std::string run = pipe("drain", {{1500, 1500, 300}, {1500, 1500, z}, {1500, -1000, z}}, {{"to", "basin:1"}});
  const auto look = [&] { return doc::pipeSleeves(m.document()); };
  auto all = look();
  ASSERT_EQ(all.sleeves.size(), 1u);
  EXPECT_EQ(all.sleeves[0].open, "勾配・ますの管底");
  auto row = doc::pipeSleeveTable(m.document()).rows.at(0);
  EXPECT_EQ(row[4], "未入力（勾配・ますの管底）");
  EXPECT_EQ(row[5], "未入力");
  EXPECT_FALSE(has(row[8], "地面")) << row[8];  // not judged by the line's own height
  std::string notes;
  EXPECT_TRUE(sleeves(&notes).empty());
  EXPECT_TRUE(has(notes, "高さが未入力の排水管")) << notes;
  ok("set_pipe_run", {{"id", run}, {"slope", "1/50"}});
  EXPECT_EQ(look().sleeves.at(0).open, "ますの管底");
  // The ます's 管底 at world −500: the middle of a 75φ at 1,000 mm up a 1/50 is −500 + 37.5 + 20.
  basin({{"invert_mm", -500}});
  all = look();
  ASSERT_EQ(all.sleeves.size(), 1u);
  EXPECT_TRUE(all.sleeves[0].open.empty());
  EXPECT_TRUE(all.sleeves[0].worked);
  EXPECT_NEAR(all.sleeves[0].at.Z(), -500 + 37.5 + 1000 / 50.0, 0.5);
  row = doc::pipeSleeveTable(m.document()).rows.at(0);
  EXPECT_TRUE(has(row[4], "（計算）")) << row[4];
  // The ground is at −600: out of the house over it.
  EXPECT_TRUE(has(row[8], "排水管が外の地面より上に出る")) << row[8];
  bool told = false;
  for (const auto& f : doc::siteFits(m.document())) told = told || (f.kind == "sleeve_near" && has(f.text, "地面より上"));
  EXPECT_TRUE(told);
  EXPECT_EQ(sleeves().size(), 1u);
}

// Drawn with its fall it is as it is drawn; an interior stem is not the outside; a water pipe needs no fall.
TEST_F(DrawFix3, ALineDrawnWithItsFallIsTaken) {
  house({{"type", "mat"}, {"stem_height", 600}});
  const double z = top() - 200;
  pipe("drain", {{1500, 700, z + 14}, {1500, -800, z - 16}});
  pipe("drain", {{1500, 2 * M + 700, z + 14}, {1500, 2 * M - 700, z - 14}});
  front(3000, z);
  const auto all = doc::pipeSleeves(m.document());
  ASSERT_EQ(all.sleeves.size(), 3u);
  for (const auto& s : all.sleeves) EXPECT_TRUE(s.open.empty()) << s.name();
  const auto over = [&](double x, double y) {
    const auto* s = sleeve(all, x, y);
    return s && std::any_of(s->close.begin(), s->close.end(), [](const std::string& w) { return has(w, "地面より上"); });
  };
  EXPECT_TRUE(over(1500, 0));
  EXPECT_FALSE(over(1500, 2 * M));
  EXPECT_FALSE(over(3000, 0));
}
