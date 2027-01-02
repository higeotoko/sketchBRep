// Lane digdetail1 (docs/lanes/digdetail1.md): the rebar and the earth of the places a foundation is dug down, against sums made
// by hand and against the ground read point by point (a height for every square of a fine net: not how the code does it).
// Every size here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationDeepWork.h"
#include "sbr/doc/FoundationSections.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct DigDetail1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  std::string frame, plan;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  // 6 x 4 bays, one storey; `inner`: sills inside, in bays.
  void house(json foundation, std::vector<std::array<int, 4>> inner = {}) {
    json sills = json::array();
    for (const auto& s : inner) sills.push_back({{"from", {s[0], s[1]}}, {"to", {s[2], s[3]}}});
    json in = {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}};
    if (!sills.empty()) in["interior_sills"] = sills;
    const json f = ok("generate_frame", {{"inputs", in}, {"preview", false}, {"expected_revision", m.history().revision()}});
    frame = f.at("frame");
    const std::string id = f.at("levels").at("first_fl");
    for (const auto& l : m.levels())
      if (l.id == id) fl = l.elevation;
    foundation["frame"] = frame;
    foundation["passages_auto"] = false;
    plan = ok("generate_foundation", {{"inputs", foundation}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  json again(json inputs) {
    return run("generate_foundation", {{"replace", plan}, {"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  void dig(json inputs) {
    const json r = again(inputs);
    ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 1500);
  }
  static json zone(double x0, double y0, double x1, double y1, double depth, double slope) {
    return {{"outline", json::array({{x0 * M, y0 * M}, {x1 * M, y0 * M}, {x1 * M, y1 * M}, {x0 * M, y1 * M}})}, {"depth", depth}, {"slope", slope}};
  }
  json work() { return ok("check_foundation").at("plans").at(0).at("deep_work"); }
  static json bar(const json& work, const std::string& part, int zone = 1) {
    for (const auto& b : work.at("bars"))
      if (b.at("part") == part && b.at("zone") == zone) return b;
    return json{{"count", -1}, {"bar", "no row"}, {"how", ""}};
  }
  double ground() const {
    for (const auto& l : m.levels())
      if (isGroundLevelName(l.name)) return l.elevation;
    return 1e300;
  }

  // The ground read point by point, for upright rectangles: x0, y0, x1, y1 (mm, on the lines), depth, slope; the sides on the
  // house's own outline are its outside.
  struct Box {
    double x0, y0, x1, y1, depth, slope;
  };
  double net(const std::vector<Box>& boxes, bool mat, double room, double bank, double laid) const {
    const auto z = deepFoundations(m.document());
    const double base = z.at(0).baseZ + z.at(0).depth, thick = 150, under = base - thick, gl = ground() + laid;
    const double W = 6 * M, D = 4 * M, wide = mat ? 150 : 225, edge = mat ? 150 : 0;
    const auto rise = [&](double off, double r, double n) { return off <= r ? 0.0 : n > 0 ? (off - r) / n : 1e9; };
    const double step = 8, reach = 1500;
    double sum = 0;
    for (double x = -reach + step / 2; x < W + reach; x += step)
      for (double y = -reach + step / 2; y < D + reach; y += step) {
        const double out = std::max({-x, x - W, -y, y - D});  // how far outside the outer walls' line
        const bool in = out <= wide;
        const double inside = mat ? under : base;
        double before, after;
        if (in) {
          before = out >= -wide ? under - edge : inside;  // the band under the outer walls
          after = before;
          for (const Box& b : boxes) {
            const auto off = [&](bool outer, double o) { return outer ? -1e9 : o - wide; };
            // (no 地中梁: an inner side's half width is the stem's in a mat)
            const double innerWide = mat ? 75 : wide;
            const std::array<double, 4> o{off(b.x0 < 1, b.x0 - x), off(b.x1 > W - 1, x - b.x1), off(b.y0 < 1, b.y0 - y), off(b.y1 > D - 1, y - b.y1)};
            const double beyond = *std::max_element(o.begin(), o.end()) + wide - innerWide;
            const double foot = under - b.depth;
            if (beyond <= 0) {
              const double from = std::max({b.x0 - x, x - b.x1, b.y0 - y, y - b.y1});  // the band under its own walls
              if (mat) after = std::min(after, out >= -wide ? foot - edge : foot);
              else {
                after = std::min(after, from >= -wide ? foot : base - b.depth);
                if (from >= -wide) before = std::min(before, under);
              }
            } else {
              if (b.slope > 0 && beyond < b.slope) {  // the sloped concrete: under the slab, or under a footing that comes up to it
                const double up = beyond * b.depth / b.slope;
                if (mat) after = std::min(after, (out >= -wide ? foot - edge : foot) + up);
                else if (out >= -wide) after = std::min(after, foot + up);
              }
              if (!mat || b.slope <= 0) {
                after = std::min(after, std::max(foot + rise(beyond, room, bank), -1e8));
                if (!mat && under + rise(beyond, room, bank) < base) before = std::min(before, under + rise(beyond, room, bank));
              }
            }
          }
          before = std::min(before, inside), after = std::min(after, before);
        } else {
          const double usual = under - edge;
          const double offX = std::max(-x, x - W) - wide, offY = std::max(-y, y - D) - wide;
          before = std::min(gl, usual + std::max(rise(offX, room, bank), rise(offY, room, bank)));
          after = before;
          for (const Box& b : boxes) {
            const double foot = under - b.depth - edge;
            double up = 0;
            const auto side = [&](bool outer, double o) {
              if (outer) up = std::max(up, rise(o - wide, room, bank));
              else if (const double past = o - (mat ? 75 : wide); b.slope > 0) up = std::max(up, rise(past, 0, b.slope / b.depth));
              else up = std::max(up, rise(past, room, bank));
            };
            side(b.x0 < 1, b.x0 - x), side(b.x1 > W - 1, x - b.x1), side(b.y0 < 1, b.y0 - y), side(b.y1 > D - 1, y - b.y1);
            after = std::min(after, std::min(gl, foot + up));
          }
        }
        sum += std::max(0.0, before - after) * step * step;
      }
    return sum / 1e9;
  }
};
}  // namespace

// Without a value nobody gave there is no number: the digging as the concrete's own shape, the bars 未入力.
TEST_F(DigDetail1, NothingIsMadeUp) {
  house({{"type", "mat"}});
  EXPECT_FALSE(ok("check_foundation").at("plans").at(0).contains("deep_work"));
  EXPECT_TRUE(deepWorkTables(m.document(), true).empty());
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}});
  ok("set_spec_inputs", {{"items", {{"ground_base", "なし"}, {"ground_blinding", "なし"}}}});  // lane basestd1: the pit to the concrete alone
  const json w = work();
  for (const auto& b : w.at("bars")) {
    EXPECT_TRUE(b.at("count").is_null()) << b.dump();
    EXPECT_TRUE(has(b.at("how"), "未入力")) << b.dump();
  }
  EXPECT_EQ(w.at("bars").size(), 5u) << w.dump();
  const json e = w.at("earth");
  EXPECT_EQ(e.at("status"), "未入力");
  EXPECT_TRUE(e.at("excavation_m3").is_null());
  EXPECT_TRUE(e.at("backfill_m3").is_null());
  const double shape = deepFoundations(m.document()).at(0).excavationM3;
  EXPECT_NEAR(e.at("shape_m3").get<double>(), shape, 1e-6);
  EXPECT_NEAR(e.at("surplus_m3").get<double>(), shape, 1e-6);
  EXPECT_TRUE(has(e.at("notes").dump(), "余掘りを含みません")) << e.dump();
  EXPECT_TRUE(has(deepQuantityWords(m.document(), deepFoundations(m.document()).at(0)), "埋戻し 未入力"));
}

// The bars of a place of 2 x 4 bays, by hand.
TEST_F(DigDetail1, TheBarsOfAMatByHand) {
  house({{"type", "mat"}, {"rebar", {{"slab", {{"bar", "D13"}, {"pitch", 200}, {"both_ways", true}}}, {"bottom", {{"bar", "D13"}, {"count", 2}}},
                                     {"vertical", {{"bar", "D10"}, {"pitch", 250}}}, {"cover_base", 70}}}});
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 800)})},
       {"deep_work", {{"wall", {{"vertical", {{"bar", "D13"}, {"pitch", 200}}}, {"horizontal", {{"bar", "D10"}, {"pitch", 200}}}, {"layers", 2}}},
                      {"haunch", {{"bar", "D13"}, {"pitch", 200}}}, {"anchorage", 40}}}});
  const json w = work();
  // The slab: 1820+150 by 3640+150, 70 in from each face: 1830 by 3650. The long bars over 1830: ceil(9.15)+1 = 11; the short: ceil(18.25)+1 = 20.
  json b = bar(w, "掘り下げた耐圧盤・長い向き");
  EXPECT_EQ(b.at("count"), 11) << w.dump();
  EXPECT_EQ(b.at("each_mm"), 3650);
  EXPECT_NEAR(b.at("total_m").get<double>(), 40.2, 0.051);  // 40.15
  const draw::Table table = deepBarTable(m.document());  // each row of the table is the answer's
  ASSERT_EQ(table.rows.size(), w.at("bars").size());
  for (std::size_t i = 0; i < table.rows.size(); ++i) {
    const json& one = w.at("bars").at(i);
    char total[32];
    std::snprintf(total, sizeof total, "%.1f", one.at("total_m").get<double>());
    EXPECT_EQ(table.rows[i][1], one.at("part"));
    EXPECT_EQ(table.rows[i][3], std::to_string(one.at("count").get<int>()));
    EXPECT_EQ(table.rows[i][5], total);
  }
  b = bar(w, "掘り下げた耐圧盤・短い向き");
  EXPECT_EQ(b.at("count"), 20);
  EXPECT_NEAR(b.at("total_m").get<double>(), 36.6, 1e-6);
  // Round it 2 x (1820 + 3640) = 10.92 m: 4 corners, between them 10 spaces (9 bars) and 19 spaces (18 bars) twice: 58, two rows.
  b = bar(w, "段差の壁の縦筋");
  EXPECT_EQ(b.at("count"), 116);
  EXPECT_EQ(b.at("each_mm"), 600 + 2 * 40 * 13);
  EXPECT_NEAR(b.at("total_m").get<double>(), 116 * 1.64, 0.051);
  b = bar(w, "段差の壁の横筋");  // 600 / 200 + 1 = 4 rows, both faces
  EXPECT_EQ(b.at("count"), 8);
  EXPECT_NEAR(b.at("total_m").get<double>(), 8 * 10.92, 0.051);
  b = bar(w, "段差の壁の下の主筋");
  EXPECT_NEAR(b.at("total_m").get<double>(), 2 * 10.92, 0.051);
  b = bar(w, "斜めの打ち増しの斜め筋");  // one side inside the house: 19 + 1, 600 down over 800: 1000 long
  EXPECT_EQ(b.at("count"), 20);
  EXPECT_EQ(b.at("each_mm"), 1000 + 2 * 40 * 13);
  // As the stems: their own bars; an anchorage nobody gave is not in the length.
  dig({{"deep_work", {{"wall", {{"vertical", "stem"}, {"layers", 1}}}, {"anchorage", nullptr}}}});
  b = bar(work(), "段差の壁の縦筋");
  EXPECT_EQ(b.at("bar"), "D10@250");
  EXPECT_EQ(b.at("count"), 4 + 2 * 7 + 2 * 14);  // 1820/250 -> 8 spaces, 3640/250 -> 15
  EXPECT_EQ(b.at("each_mm"), 600);
  EXPECT_TRUE(has(b.at("how"), "定着は未入力"));
}

// A strip, a stem across the place: the crossing's two ends are corners too.
TEST_F(DigDetail1, TheBarsOfAStripWithAStemAcross) {
  house({{"type", "strip"}, {"rebar", {{"footing", {{"bar", "D10"}, {"pitch", 300}}}, {"footing_edge", {{"bar", "D10"}}}, {"cover_base", 60}}}},
        {{2, 0, 2, 4}, {4, 0, 4, 4}});
  dig({{"deep_zones", json::array({zone(0, 0, 4, 4, 500, 500)})}, {"deep_work", {{"wall", {{"vertical", {{"bar", "D13"}, {"pitch", 300}}}, {"horizontal", {{"bar", "D13"}, {"count", 2}}}, {"layers", 1}}}}}});
  const json w = work();
  // Six corners; 1820 (7 spaces) four times, 3640 (13 spaces) three times.
  const int n = 6 + 4 * 6 + 3 * 12;
  const double round = 4 * 1.82 + 3 * 3.64;
  EXPECT_EQ(bar(w, "段差の壁の縦筋").at("count"), n) << w.dump();
  EXPECT_NEAR(bar(w, "段差の壁の横筋").at("total_m").get<double>(), 2 * round, 0.051);
  EXPECT_EQ(bar(w, "掘り下げた底盤").at("count"), n);
  EXPECT_EQ(bar(w, "掘り下げた底盤").at("each_mm"), 450 - 120);
  EXPECT_NEAR(bar(w, "掘り下げた底盤の両端の筋").at("total_m").get<double>(), 2 * round, 0.051);
  EXPECT_TRUE(bar(w, "段差の壁の下の主筋").at("count").is_null());
  EXPECT_TRUE(bar(w, "斜めの打ち増しの筋").at("count").is_null());
  EXPECT_FALSE(again({{"deep_work", {{"haunch", {{"bar", "D13"}, {"pitch", 200}}}}}}).value("ok", true));
}

// Two places side by side: the wall between them is the deeper one's, counted once; its slope only as far as the other's bottom.
TEST_F(DigDetail1, TwoPlacesSideBySideShareAWall) {
  house({{"type", "mat"}, {"rebar", {{"slab", {{"bar", "D13"}, {"pitch", 200}}}, {"cover_base", 60}}}});
  dig({{"deep_zones", json::array({zone(0, 0, 2, 4, 300, 300), zone(2, 0, 4, 4, 500, 500)})},
       {"deep_work", {{"wall", {{"vertical", {{"bar", "D13"}, {"pitch", 200}}}, {"horizontal", {{"bar", "D10"}, {"count", 1}}}, {"layers", 1}}}, {"haunch", {{"bar", "D13"}, {"pitch", 200}}}}}});
  const json w = work();
  EXPECT_EQ(bar(w, "段差の壁の縦筋", 2).at("count"), 58) << w.dump();
  EXPECT_EQ(bar(w, "段差の壁の縦筋", 1).at("count"), 2 + 9 + 18 + 9);  // three sides, the two corners that are its own
  EXPECT_NEAR(bar(w, "段差の壁の横筋", 1).at("total_m").get<double>(), 2 * 1.82 + 3.64, 0.051);
  EXPECT_EQ(bar(w, "斜めの打ち増しの斜め筋", 1).at("count"), -1);  // nothing of the usual slab beside it
  const json h = bar(w, "斜めの打ち増しの斜め筋", 2);
  EXPECT_EQ(h.at("count"), 40);
  EXPECT_NEAR(h.at("total_m").get<double>(), 20 * (std::hypot(500, 500) + std::hypot(200, 200)) / 1000, 0.051);
  // Its earth, against the net.
  ok("set_spec_inputs", {{"items", {{"ground_base", "なし"}, {"ground_blinding", "なし"}}}});  // lane basestd1: the pit to the concrete alone
  dig({{"deep_work", {{"work_space_mm", 300}, {"bank", 0.5}}}});
  const json e = work().at("earth");
  ASSERT_EQ(e.at("status"), "計算") << e.dump();
  EXPECT_NEAR(e.at("excavation_m3").get<double>(), net({{0, 0, 2 * M, 4 * M, 300, 300}, {2 * M, 0, 4 * M, 4 * M, 500, 500}}, true, 300, 0.5, 0), 0.12);
}

// The whole house dug down: the pit is one frustum; the sum by hand.
TEST_F(DigDetail1, TheEarthOfTheWholeHouseByHand) {
  house({{"type", "mat"}});
  const double d = 400, r = 300, n = 0.5;
  dig({{"deep_zones", json::array({zone(0, 0, 6, 4, d, d)})}, {"deep_work", {{"work_space_mm", r}, {"bank", n}}}});
  ok("set_spec_inputs", {{"items", {{"ground_base", "なし"}, {"ground_blinding", "なし"}}}});  // lane basestd1: the pit to the concrete alone
  const auto z = deepFoundations(m.document()).at(0);
  const double W = 6 * M + 300, D = 4 * M + 300;  // to the 根入れ部's outer faces
  const double usual = ground() - (z.baseZ + d - 150 - 150), deep = usual + d;
  // Outside the concrete's upright faces: the integral of (W + 2a)(D + 2a) - W D over the height, a = r + n h.
  const auto pit = [&](double h) {
    const auto sum = [&](double a) { return (W + D) * a * a + 4.0 / 3 * a * a * a; };  // the integral of 2(W+D)a + 4a^2 over a
    return (sum(r + n * h) - sum(r)) / n;
  };
  const double shape = (6 * M + 150) * (4 * M + 150) * d, toe = (W * D - (6 * M + 150) * (4 * M + 150)) * d;
  const json e = work().at("earth");
  EXPECT_NEAR(e.at("shape_m3").get<double>(), shape / 1e9, 0.002) << e.dump();
  EXPECT_NEAR(e.at("excavation_m3").get<double>(), (shape + toe + pit(deep) - pit(usual)) / 1e9, 0.003) << e.dump();
  EXPECT_NEAR(e.at("backfill_m3").get<double>(), (toe + pit(deep) - pit(usual)) / 1e9, 0.004);
  EXPECT_NEAR(e.at("surplus_m3").get<double>(), shape / 1e9, 0.002);
  EXPECT_NEAR(e.at("reach_mm").get<double>(), r + n * deep, 1);
}

// Against the net: a mat and a strip, at the outside and in the middle, sloped and upright.
TEST_F(DigDetail1, TheEarthAgainstTheNet) {
  struct Case {
    bool mat;
    double x0, y0, x1, y1, depth, slope, room, bank;
  };
  for (const Case& c : {Case{true, 4, 0, 6, 4, 600, 600, 300, 0.5}, Case{true, 2, 1, 4, 3, 300, 0, 200, 0.3}, Case{true, 0, 0, 2, 2, 400, 0, 300, 0},
                        Case{false, 4, 0, 6, 4, 500, 500, 250, 0.5}, Case{false, 4, 0, 6, 4, 400, 0, 0, 0.6}}) {
    m.newDocument();
    house({{"type", c.mat ? "mat" : "strip"}}, c.mat ? std::vector<std::array<int, 4>>{} : std::vector<std::array<int, 4>>{{4, 0, 4, 4}});
    dig({{"deep_zones", json::array({zone(c.x0, c.y0, c.x1, c.y1, c.depth, c.slope)})}, {"deep_work", {{"work_space_mm", c.room}, {"bank", c.bank}}}});
    ok("set_spec_inputs", {{"items", {{"ground_base", "なし"}, {"ground_blinding", "なし"}}}});  // lane basestd1: the pit to the concrete alone
    const json e = work().at("earth");
    ASSERT_EQ(e.at("status"), "計算") << e.dump();
    const double read = net({{c.x0 * M, c.y0 * M, c.x1 * M, c.y1 * M, c.depth, c.slope}}, c.mat, c.room, c.bank, 0);
    EXPECT_NEAR(e.at("excavation_m3").get<double>(), read, 0.01 * read + 0.02) << e.dump();
    EXPECT_NEAR(e.at("excavation_m3").get<double>(), e.at("backfill_m3").get<double>() + e.at("surplus_m3").get<double>(), 0.002);
  }
}

// What is laid under the concrete makes the pits deeper; 「なし」 is none, not a thickness that cannot be read.
TEST_F(DigDetail1, TheLayersUnderIt) {
  house({{"type", "mat"}});
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}, {"deep_work", {{"work_space_mm", 300}, {"bank", 0.5}}}});
  ok("set_spec_inputs", {{"items", {{"ground_base", "なし"}, {"ground_blinding", "なし"}}}});  // lane basestd1: the pit to the concrete alone
  const double bare = work().at("earth").at("excavation_m3");
  ok("set_spec_inputs", {{"items", {{"ground_base", "砕石 厚 100"}, {"ground_blinding", "なし"}, {"ground_damp", "ポリエチレンフィルム"}}}});
  const json e = work().at("earth");
  const auto z = deepFoundations(m.document()).at(0);
  EXPECT_NEAR(e.at("bedding_on_slopes_m3").get<double>(), z.slopeAreaM2 * 0.1, 0.001);
  EXPECT_NEAR(e.at("excavation_m3").get<double>() - e.at("bedding_on_slopes_m3").get<double>(), net({{4 * M, 0, 6 * M, 4 * M, 600, 600}}, true, 300, 0.5, 100), 0.12);
  EXPECT_GT(e.at("excavation_m3").get<double>(), bare);
  const draw::Table t = deepEarthTable(m.document());
  const auto cell = [&](const std::string& item) {
    for (const auto& r : t.rows)
      if (r[0] == item) return r[1];
    return std::string("no row");
  };
  EXPECT_EQ(cell("捨てコンクリート"), "0.00 m³");
  char text[32];
  std::snprintf(text, sizeof text, "%.2f m³", (z.areaM2 + z.slopeAreaM2) * 0.1);
  EXPECT_EQ(cell("砕石など"), text);
  std::snprintf(text, sizeof text, "%.2f m²", z.areaM2 + z.slopeAreaM2);
  EXPECT_EQ(cell("防湿シート"), text);
  // Lane panelfix2 (codereview12 の 6): the title and each row say which is an addition and which is the whole of the place.
  EXPECT_EQ(t.title.find("増える分"), std::string::npos) << t.title;
  int added = 0, whole = 0;
  for (const auto& r : t.rows) {
    added += r[2].find("ふだんより増える分") != std::string::npos;
    whole += r[2].find("掘り下げた所の全部") != std::string::npos;
  }
  EXPECT_EQ(added, 1);
  EXPECT_EQ(whole, 2);  // 砕石・防湿シート (the 捨てコンクリート is none)
}

// A place that is not a rectangle, against the net of its two halves.
TEST_F(DigDetail1, TheEarthOfAnLShapedPlace) {
  for (const bool mat : {true, false}) {
    m.newDocument();
    house({{"type", mat ? "mat" : "strip"}}, mat ? std::vector<std::array<int, 4>>{} : std::vector<std::array<int, 4>>{{4, 2, 4, 4}, {2, 0, 2, 2}, {2, 2, 4, 2}});
    json place = zone(4, 0, 6, 4, 500, 500);
    place["outline"] = json::array({{2 * M, 0}, {6 * M, 0}, {6 * M, 4 * M}, {4 * M, 4 * M}, {4 * M, 2 * M}, {2 * M, 2 * M}});
    dig({{"deep_zones", json::array({place})}, {"deep_work", {{"work_space_mm", 300}, {"bank", 0.5}}}});
    ok("set_spec_inputs", {{"items", {{"ground_base", "なし"}, {"ground_blinding", "なし"}}}});  // lane basestd1
    const json e = work().at("earth");
    ASSERT_EQ(e.at("status"), "計算") << e.dump();
    const double read = net({{4 * M, 0, 6 * M, 4 * M, 500, 500}, {2 * M, 0, 4 * M, 2 * M, 500, 500}}, mat, 300, 0.5, 0);
    if (mat) EXPECT_NEAR(e.at("excavation_m3").get<double>(), read, 0.01 * read + 0.02) << e.dump();
    else EXPECT_GT(e.at("excavation_m3").get<double>(), e.at("shape_m3").get<double>());  // (the net has no footing between the halves left out)
  }
}

// By the floor let down (lower_floor's dig): the values stay with the foundation however the floor is changed; restore_floor
// takes the numbers away.
TEST_F(DigDetail1, WithTheFloorLetDown) {
  house({{"type", "mat"}});
  ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", fl}});
  ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}});
  const std::string living = ok("create_room", {{"at", {M, M}}, {"base", fl}, {"name", "LIVING"}}).at("id");
  const std::string sunk = ok("divide_room", {{"points", json::array({{4 * M, 0}, {4 * M, 4 * M}})}, {"base", fl}, {"name", "PIT"}, {"at", {5 * M, 2 * M}}}).at("room");
  for (const auto& id : {living, sunk}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
  const json given = {{"work_space_mm", 300}, {"bank", 0.5}, {"wall", {{"horizontal", {{"bar", "D10"}, {"count", 3}}}, {"layers", 1}}}};
  ok("lower_floor", {{"room", sunk}, {"drop", 600}, {"dig", true}});
  dig({{"deep_work", given}});
  const json w = work();
  EXPECT_EQ(w.at("earth").at("status"), "計算") << w.dump();
  EXPECT_EQ(ok("lowered_floors").at("deep_work").at(0), w);
  ok("lower_floor", {{"room", sunk}, {"drop", 300}});
  EXPECT_LT(work().at("earth").at("excavation_m3").get<double>(), w.at("earth").at("excavation_m3").get<double>());
  EXPECT_EQ(bar(work(), "段差の壁の横筋").at("count"), 3);
  ok("lower_floor", {{"room", sunk}, {"drop", 600}});
  EXPECT_EQ(work(), w);
  // The frame made again with the same inputs.
  ok("generate_frame", {{"replace", frame}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_EQ(work().at("earth"), w.at("earth"));
  ok("restore_floor", {{"room", sunk}});
  EXPECT_FALSE(ok("check_foundation").at("plans").at(0).contains("deep_work"));
  EXPECT_FALSE(ok("lowered_floors").contains("deep_work"));
  ok("undo");
  EXPECT_EQ(work(), w);
}

// A part changed by hand: no number quietly wrong, and the plan's numbers said to be the plan's; a name changes nothing.
TEST_F(DigDetail1, APartChangedByHandIsSaid) {
  house({{"type", "mat"}});
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}, {"deep_work", {{"work_space_mm", 300}, {"bank", 0.5}}}});
  const json w = work();
  ObjectId step;
  for (const Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == kFoundationStep) step = o.id;
  ASSERT_FALSE(step.empty());
  ok("rename", {{"id", step}, {"name", "段差"}});
  EXPECT_EQ(work().at("earth"), w.at("earth"));
  for (const auto& [command, args] : {std::pair<std::string, json>{"delete", {{"ids", {step}}}}, {"move", {{"ids", {step}}, {"vector", {0, 0, -100}}}}}) {
    ok(command, args);
    const json e = work().at("earth");
    EXPECT_EQ(e.at("status"), "未評価") << command << e.dump();
    EXPECT_TRUE(e.at("excavation_m3").is_null());
    EXPECT_TRUE(has(e.at("why"), "手で直されています"));
    EXPECT_TRUE(has(deepBarTable(m.document()).notes.back(), "直す前の計画")) << command;
    ok("undo");
    EXPECT_EQ(work().at("earth"), w.at("earth"));
  }
}

// The section's bars lie in the concrete; F2 is on the plan with no sill over the step; the sheets are the structure's, and the
// 提出用 set has no earth.
TEST_F(DigDetail1, OnTheSheets) {
  for (const bool mat : {true, false}) {
    m.newDocument();
    house({{"type", mat ? "mat" : "strip"}, {"rebar", {{"bottom", {{"bar", "D13"}, {"count", 1}}}, {"cover_base", 70}, {"cover_stem", 40}}}});
    dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})},
         {"deep_work", {{"work_space_mm", 300}, {"anchorage", 40}, {"wall", {{"vertical", {{"bar", "D13"}, {"pitch", 200}}}, {"horizontal", {{"bar", "D10"}, {"pitch", 200}}}, {"layers", 2}}}}}});
    const auto step = foundationStepDetailView(m.document(), true);
    ASSERT_TRUE(step.has_value());
    const double low = deepFoundations(m.document()).at(0).baseZ;
    int legs = 0, dots = 0;
    // Lane rebardraw1: the bars' real shapes: none out of the concrete or through another.
    const auto made = foundationStepDetail(m.document(), true);
    ASSERT_TRUE(made.has_value());
    EXPECT_DOUBLE_EQ(step->spec.paperScale, 10.0);
    for (const auto& f : barFaults(*made)) ADD_FAILURE() << (mat ? "mat: " : "strip: ") << f;
    for (const auto& b : made->bars) {
      dots += b.role == "across" && b.shape.cut;
      if (b.role != "vertical") continue;
      ++legs;
      const auto& foot = b.shape.centre.front();
      EXPECT_LT(foot.Y(), low);
      EXPECT_GT(foot.X(), mat ? -75.0 : -225.0);
      if (!mat) EXPECT_LT(foot.X(), 225.0);
    }
    EXPECT_EQ(legs, 2);
    if (const char* out = std::getenv("SBR_STEP_SBR")) (void)m.save(std::string(out) + (mat ? "_mat.sbr" : "_strip.sbr"));  // to look at it
    EXPECT_GE(dots, 8);  // 4 rows on 2 faces
    int said = 0;
    for (const auto& n : step->calculationNotes) said += has(n, "真っすぐには入りません");
    EXPECT_LE(said, 1);

    draw::ViewSpec spec;
    spec.kind = draw::ViewKind::Plan;
    spec.framingPreset = "foundation";
    spec.paperScale = 50;
    spec.workInFull = true;
    spec.frame = gp_Ax3(gp_Pnt(0, 0, fl - 100), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
    const auto plan = draw::makeView(m.document(), spec);
    ASSERT_TRUE(bool(plan));
    std::string text;
    for (const auto& i : plan->items) text += i.text + "\n";
    // (lane plainframe1 (6): a mark per section: a べた基礎's inner stems are F2, the deep ones F3)
    EXPECT_TRUE(has(text, mat ? "F3" : "F2")) << text;

    for (const std::string purpose : {std::string("submit"), std::string(kConstructionPurpose)}) {
      DrawingSetSpec set;
      set.purpose = purpose;
      const auto made = drawingSet(m.document(), set);
      ASSERT_TRUE(bool(made));
      bool bars = false, earth = false;
      for (std::size_t k = 0; k < made->names.size(); ++k) {
        const bool b = has(made->names[k], "基礎の段差の配筋表"), e = has(made->names[k], "基礎の段差の土と地業の量");
        bars = bars || b, earth = earth || e;
        if ((b || e) && purpose == kConstructionPurpose) EXPECT_EQ(made->numbers[k].rfind("S-", 0), 0u) << made->numbers[k];
      }
      EXPECT_EQ(earth, purpose == kConstructionPurpose);
      EXPECT_TRUE(bars) << purpose;
    }
  }
}

// The table, the words and the AI's answer have one number; the inputs stay when made again; taken away, nothing of it is left.
TEST_F(DigDetail1, OneNumberEverywhereAndItGoesBack) {
  house({{"type", "mat"}, {"rebar", {{"slab", {{"bar", "D13"}, {"pitch", 200}}}, {"cover_base", 60}}}});
  const json before = ok("check_foundation").at("plans").at(0).at("quantities");
  const json given = {{"work_space_mm", 300}, {"bank", 0.5}, {"wall", {{"vertical", {{"bar", "D13"}, {"pitch", 200}}}, {"layers", 1}}}, {"source", "架空の構造図 S-01"}};
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}, {"deep_work", given}});
  const json w = work();
  EXPECT_EQ(ok("lowered_floors").at("deep_work").at(0), w);
  char text[64];
  std::snprintf(text, sizeof text, "%.2f m³", w.at("earth").at("excavation_m3").get<double>());
  const auto z = deepFoundations(m.document()).at(0);
  EXPECT_TRUE(has(deepQuantityWords(m.document(), z), std::string("根切りの計 ") + text)) << deepQuantityWords(m.document(), z) << text;
  std::string table;
  for (const auto& t : deepWorkTables(m.document(), true))
    for (const auto& r : t.rows)
      for (const auto& c : r) table += c + "|";
  EXPECT_TRUE(has(table, text)) << table;
  EXPECT_TRUE(has(table, "段差の壁の縦筋|D13@200|58|")) << table;
  EXPECT_EQ(deepWorkTables(m.document(), false).size(), 1u);  // the 提出用 set's: nothing of the works
  const auto step = foundationStepDetailView(m.document(), true);
  ASSERT_TRUE(step.has_value());
  std::string drawn;
  for (const auto& b : step->items) drawn += b.text + "\n";
  for (const auto& n : step->calculationNotes) drawn += n + "\n";
  EXPECT_TRUE(has(drawn, "段差の壁の縦筋 D13@200")) << drawn;
  EXPECT_TRUE(has(drawn, "未入力（描いていません）")) << drawn;
  EXPECT_TRUE(has(drawn, "未評価")) << drawn;
  EXPECT_FALSE(has(drawn, "足りる"));
  // Made again: the same. Without the place: the usual quantities, the values kept for the next time; then taken away.
  dig(json::object());
  EXPECT_EQ(work(), w);
  dig({{"deep_zones", nullptr}});
  const json back = ok("check_foundation").at("plans").at(0);
  EXPECT_FALSE(back.contains("deep_work"));
  EXPECT_EQ(back.at("inputs").at("deep_work"), given);
  for (const auto& [kind, q] : before.items()) EXPECT_NEAR(back.at("quantities").at(kind).at("volume_m3").get<double>(), q.at("volume_m3").get<double>(), 1e-9);
  EXPECT_TRUE(deepWorkTables(m.document(), true).empty());
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}});
  EXPECT_EQ(work().at("earth"), w.at("earth"));
  dig({{"deep_work", nullptr}});
  EXPECT_EQ(work().at("earth").at("status"), "未入力");
  // Refused in words.
  for (const json& bad : {json{{"work_space_mm", -1}}, json{{"bank", "1:0.5"}}, json{{"wall", {{"vertical", {{"bar", "13"}, {"pitch", 200}}}}}},
                          json{{"wall", {{"horizontal", {{"bar", "D10"}, {"pitch", 200}, {"count", 2}}}}}}, json{{"margin", 1}}})
    EXPECT_FALSE(again({{"deep_work", bad}}).value("ok", true)) << bad.dump();
}
