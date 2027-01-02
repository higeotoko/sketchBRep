// Lane sitefix2 (docs/lanes/sitefix2.md): what the construction set's (実施図) drawings give the site to build by, on a small
// house of these tests' own (not an example's), and that the other sets have none of it.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "../src/core/src/MarkPlacing.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/CeilingPlan.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using nlohmann::json;
namespace api = sbr::api;
namespace doc = sbr::doc;
namespace draw = sbr::draw;
using draw::Item;
using draw::Pen;

namespace {
constexpr double M = 910, FL1 = 600, FL2 = 3500, PLATE = 6200;
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// The house, once for every test of the file (its drawing sets take the time).
struct House {
  doc::Modeler m;
  api::CommandApi api{m};
  std::map<std::string, doc::DrawingSet> made;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  House() {
    const json outline = json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M, M, M}}, {"y_spacings", {M, M, M, M}}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    const json upper = ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    // a door and a window downstairs; upstairs a window whose sides stand off the grid lines, and one over the balcony
    ok("place_openings", {{"at", {1.5 * M, 0, FL1 + 1000}}, {"width", 900}, {"height", 2000}, {"sill", 0}});
    ok("place_openings", {{"at", {4.5 * M, 4 * M, FL1 + 1000}}, {"width", 1200}, {"height", 1100}, {"sill", 900}});
    ok("place_openings", {{"at", {1.5 * M, 0, FL2 + 1000}}, {"width", 1200}, {"height", 1100}, {"sill", 900}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", PLATE},
                       {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    for (const double z : {FL1, FL2})
      ok("create_room", {{"at", {4.5 * M, 2 * M}}, {"base", z}, {"name", "居間"}});
    ok("create_room", {{"at", {1.5 * M, 2 * M}}, {"base", FL1}, {"name", "台所"}});
    json args = {{"from_walls", true}};
    args["expected_revision"] = ok("generate_frame", args).value("revision", -1);
    args["preview"] = false;
    const json frame = ok("generate_frame", args);
    ok("generate_foundation", {{"inputs", {{"frame", frame.value("frame", std::string())},
                                           {"passages", json::array({{{"at", {3 * M, 1.5 * M}}, {"along", {0, 1}}, {"width", 600}}})}}},
                               {"preview", false}, {"expected_revision", m.history().revision()}});
    // after the frame: nothing in it carries the balcony; a column by itself in a room, on X6 and Y3
    ok("create_balcony", {{"host", upper.at("ids").at(2)}, {"at", {6 * M + 500, 2 * M}}, {"top", FL2 - 30}, {"width", 2 * M}, {"depth", 910}});
    ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 120}, {"depth", 120}}}, {"start", {5 * M, 2 * M, FL1}}, {"length", 2700}, {"role", "column"}});
    ok("make_porch", {{"at", {1.5 * M, 0}}, {"type", "canopy"}, {"width", 1365}, {"depth", 910}, {"steps", 1}, {"canopy", {{"depth", 700}}}});
    ok("place_device", {{"devices", {{{"kind", "supply_vent"}, {"position", {6 * M - 100, 3 * M + 250, FL1 + 2100}}, {"airflow", {-1, 0}}}}}});
    ok("place_fixture", {{"fixtures", {{{"product", "satis-s"}, {"position", {M, 3.3 * M, FL1}}}}}});
    ok("set_pipe_run", {{"system", "drain"}, {"points", {{M, 3 * M, FL1 - 200}, {2.5 * M, 3 * M, FL1 - 200}}}, {"size", "75φ"}, {"slope", "1/50"}});
    ok("set_pipe_run", {{"system", "water"}, {"points", {{M, 2.5 * M, FL1 - 200}, {2.5 * M, 2.5 * M, FL1 - 200}}}, {"size", "13A"}});
  }
  // Each set made when a test first reads it (ctest runs each test in a process of its own).
  const doc::DrawingSet& set(const std::string& purpose) {
    if (const auto it = made.find(purpose); it != made.end()) return it->second;
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.paper = "A3";
    const auto drawn = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(drawn) << drawn.error();
    return made[purpose] = drawn ? *drawn : doc::DrawingSet{};
  }
};

struct Sitefix2 : testing::Test {
  static inline std::unique_ptr<House> house;
  static void SetUpTestSuite() { house = std::make_unique<House>(); }
  static void TearDownTestSuite() { house.reset(); }
  static const draw::Sheet& sheet(const doc::DrawingSet& set, const std::string& name) {
    static const draw::Sheet none;
    for (std::size_t k = 0; k < set.names.size(); ++k)
      if (has(set.names[k], name)) return set.sheets[k];
    std::string names;
    for (const auto& n : set.names) names += n + " ";
    ADD_FAILURE() << "no " << name << " in: " << names;
    return none;
  }
  static const draw::Sheet& work(const std::string& name) { return sheet(house->set(doc::kConstructionPurpose), name); }
  static const draw::Sheet& usual(const std::string& name) { return sheet(house->set("all"), name); }
  static std::string words(const draw::Sheet& s) {
    std::string out;
    for (const Item& i : s.items)
      if (i.kind == Item::Kind::Text) out += i.text + "\n";
    for (const std::string& n : s.notes) out += n + "\n";
    return out;
  }
  static bool says(const draw::Sheet& s, const std::string& part) { return has(words(s), part); }
  static int count(const draw::Sheet& s, const std::string& text) {
    return static_cast<int>(std::count_if(s.items.begin(), s.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && i.text == text; }));
  }
  draw::View framing(const std::string& preset, bool inFull) {
    auto spec = *draw::framingView(house->m.document(), preset, "", false, {});
    spec.paperScale = 50;
    spec.workInFull = inFull;
    const auto view = draw::makeView(house->m.document(), spec);
    EXPECT_TRUE(view) << view.error();
    return view ? *view : draw::View{};
  }
};
}  // namespace

// A-5: the opening in the foundation and the bolts from the grid lines, the widths, what is not given.
TEST_F(Sitefix2, FoundationPlanHasTheBoltsThePassageAndTheWidths) {
  const draw::Sheet& s = work("基礎伏図");
  // the passage on X4: from Y2 (910) 155 to its near end at 1,065, 600 wide
  EXPECT_GE(count(s, "155"), 1) << words(s);
  EXPECT_GE(count(s, "600"), 1);
  EXPECT_TRUE(says(s, "（違う所は図の寸法）")) << words(s);  // lane plainframe1 (6): the rule once, the bolts off it dimensioned
  EXPECT_TRUE(says(s, "立上り幅 "));
  EXPECT_TRUE(says(s, "底盤幅 "));
  EXPECT_TRUE(says(s, "埋込み 250・角座金 W4.5×40")) << words(s);
  // (10): what is not given is in the check's list, not on the paper
  const auto open = [&](const std::string& part) {
    return std::any_of(s.leftOutWords.begin(), s.leftOutWords.end(), [&](const std::string& w) { return has(w, part); });
  };
  EXPECT_TRUE(open("未入力のため標準の例"));
  EXPECT_TRUE(open("ポーチ・勝手口の段の基礎：未入力"));
  EXPECT_GE(count(s, "F1"), 2) << "an inner stem's section too";
  EXPECT_FALSE(says(usual("基礎伏図"), "近い通り芯からの寸法")) << "the other sets are as before";

  // every bolt is told: by a dimension's end at it, by the one distance of the note (lane plainframe1 (6): before, each one by a
  // dimension), or in the note of those without room
  const draw::View v = framing("foundation", true);
  int bolts = 0, told = 0;
  std::string note;
  double rule = -1;
  for (const auto* words : {&v.calculationNotes, &v.leftOutWords})
    for (const std::string& n : *words) {
      if (has(n, "寸法を書く場所が無い所")) note = n;
      const std::string from = "柱・土台の継手・通り芯から ";
      if (const auto at = n.find(from); at != std::string::npos) rule = std::stod(n.substr(at + from.size()));
    }
  ASSERT_GT(rule, 0);
  const auto ruled = [&](const gp_Pnt2d& c) {
    for (const doc::Object& o : house->m.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || (kind->second != "column" && kind->second != "through_column" && kind->second != "joint")) continue;
      double x0, y0, z0, x1, y1, z1;
      house->m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      const double dx = std::abs((x0 + x1) / 2 - c.X()), dy = std::abs((y0 + y1) / 2 - c.Y());
      if (std::min(dx, dy) < 60 && std::abs(std::max(dx, dy) - rule) < 6) return true;
    }
    return std::any_of(v.grids.begin(), v.grids.end(), [&](const auto& g) {
      return std::abs(std::abs(gp_Vec2d(g.point, c).Crossed(gp_Vec2d(g.direction))) - rule) < 6;
    });
  };
  int byRule = 0;
  for (const doc::Object& o : house->m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "anchor_bolt") continue;
    double x0, y0, z0, x1, y1, z1;
    house->m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    const gp_Pnt2d c((x0 + x1) / 2, (y0 + y1) / 2);
    ++bolts;
    const bool dimensioned = std::any_of(v.items.begin(), v.items.end(), [&](const Item& i) {  // an extension line across at the bolt
      if (i.pen != Pen::Dimension || i.kind != Item::Kind::Line) return false;
      const gp_Pnt2d &a = i.points[0], &b = i.points[1];
      return (std::abs(a.X() - b.X()) < 0.1 && std::abs(a.X() - c.X()) < 1 && std::min(std::abs(a.Y() - c.Y()), std::abs(b.Y() - c.Y())) < 300) ||
             (std::abs(a.Y() - b.Y()) < 0.1 && std::abs(a.Y() - c.Y()) < 1 && std::min(std::abs(a.X() - c.X()), std::abs(b.X() - c.X())) < 300);
    });
    told += dimensioned;
    byRule += !dimensioned && ruled(c);
  }
  ASSERT_GT(bolts, 8);
  EXPECT_TRUE(told + byRule == bolts || !note.empty()) << told << " + " << byRule << " of " << bolts;
  EXPECT_GT(told + byRule, bolts / 2) << told << " + " << byRule << " of " << bolts << " " << note;
  EXPECT_LT(told, bolts / 2) << "not a dimension at every bolt";
}

// A-6: the beams' tops on the 床伏図, the 軸組図 and the 矩計図; the まぐさ and the 窓台 in the openings.
TEST_F(Sitefix2, TopsOfTheBeamsAndHeightsOfTheLintels) {
  double top = 0;
  for (const doc::Object& o : house->m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "rim_beam") top = house->m.document().worldBounds(o).CornerMax().Z();
  ASSERT_GT(top, 0);
  const long long under = std::llround(top - FL2);
  const std::string height = "2FL" + (under == 0 ? std::string("±0") : (under > 0 ? "+" : "−") + std::to_string(std::llabs(under)));
  EXPECT_TRUE(says(work("2階床伏図"), "天端の高さ")) << words(work("2階床伏図"));
  EXPECT_TRUE(says(work("2階床伏図"), height));
  EXPECT_TRUE(says(work("1階床伏図"), "大引 1FL")) << words(work("1階床伏図"));
  EXPECT_TRUE(says(work("Y1通り軸組図"), "まぐさ下端")) << words(work("Y1通り軸組図"));
  EXPECT_TRUE(says(work("Y1通り軸組図"), "窓台上端"));
  EXPECT_TRUE(under == 0 || says(work("Y1通り軸組図"), "天端（" + height + "）"));
  EXPECT_TRUE(says(work("矩計図"), "天端 " + height)) << words(work("矩計図"));
  for (const char* name : {"2階床伏図", "Y1通り軸組図", "矩計図"}) {
    EXPECT_FALSE(says(usual(name), "まぐさ下端")) << name;
    EXPECT_FALSE(says(usual(name), "天端 2FL")) << name;
  }
}

// A-7: a balcony's depth and width, and on the 2階床伏図 that nothing carries it.
TEST_F(Sitefix2, BalconyHasItsSizesAndSaysNothingCarriesIt) {
  const draw::Sheet& plan = work("2FL 平面詳細図");
  EXPECT_GE(count(plan, "1,820"), 1) << words(plan);
  EXPECT_TRUE(says(plan, "バルコニー"));
  int depth = 0;  // 910 inside the balcony: over the storey's own tiers' (4 + 6 below and on the left, the right's and the top's)
  depth = count(plan, "910");
  EXPECT_GE(depth, 11);
  // lane plainframe1 (10): in the check's list, not on the paper
  const auto& left = work("2階床伏図").leftOutWords;
  EXPECT_TRUE(std::any_of(left.begin(), left.end(), [](const std::string& w) { return has(w, "受ける部材（跳ね出し梁・柱）がモデルに無いバルコニー"); }));
  EXPECT_FALSE(says(work("2階床伏図"), "受ける部材 未入力"));
  EXPECT_FALSE(says(usual("2階床伏図"), "受ける部材 未入力"));
}

// A-9: the services plan: the pipes' sizes along them in their colour; no fire lines, cut marks nor openings' sizes.
TEST_F(Sitefix2, ServicesPlanHasThePipesSizesByThem) {
  const draw::Sheet& s = work("1FL 給排水衛生・電気設備図");
  EXPECT_LE(s.scale, 75.0) << "as large as the 電灯・コンセント図";
  for (const std::string& size : {std::string("75φ i=1/50"), std::string("13A")}) {
    const auto it = std::find_if(s.items.begin(), s.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && i.text == size; });
    ASSERT_NE(it, s.items.end()) << size << "\n" << words(s);
    // a line of the plan runs by it, along it, within 5 mm
    EXPECT_TRUE(std::any_of(s.items.begin(), s.items.end(), [&](const Item& i) {
      return i.kind == Item::Kind::Line && std::abs(i.points[0].Y() - i.points[1].Y()) < 0.01 && std::abs(i.points[0].Y() - it->points[0].Y()) < 5.0 * s.scale &&
             i.rgb == it->rgb && std::abs(i.points[1].X() - i.points[0].X()) > s.scale;
    })) << size;
  }
  EXPECT_FALSE(says(s, "延焼"));
  draw::ViewSpec spec = draw::planView(FL1 + 1100);
  spec.depth = 1500;
  spec.mep = true;
  spec.paperScale = 50;
  const auto before = draw::makeView(house->m.document(), spec);
  spec.workInFull = true;
  const auto after = draw::makeView(house->m.document(), spec);
  ASSERT_TRUE(before && after);
  EXPECT_FALSE(before->outerOpenings.empty());
  EXPECT_TRUE(after->outerOpenings.empty());
  const auto led = [](const draw::View& v) {
    return std::count_if(v.bracingMarks.begin(), v.bracingMarks.end(), [](const auto& b) { return has(b.text, "75φ") || has(b.text, "13A"); });
  };
  EXPECT_EQ(led(*before), 2);
  EXPECT_EQ(led(*after), 0);
}

// B-6: the inner walls of the 天井伏図 and the services plan have no zigzag of framing: as the 平面詳細図, at any scale.
TEST_F(Sitefix2, InnerWallsHaveNoPatternOfInsulation) {
  draw::ViewSpec plan = draw::planView(FL1 + 1100);
  plan.depth = 1500;
  plan.excludeTags = doc::planExcludedTags();
  draw::ViewSpec spec = doc::ceilingPlanSpec(house->m.document(), plan, "1FL 天井伏図");
  spec.paperScale = spec.hatchScale = 75;
  const auto lines = [&](const draw::ViewSpec& s) {  // slanted lines within the inner wall on X4
    const auto v = draw::makeView(house->m.document(), s);
    EXPECT_TRUE(v) << v.error();
    int n = 0;
    if (v)
      for (const Item& i : v->items) {
        if (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) continue;
        for (std::size_t k = 1; k < i.points.size(); ++k) {
          const gp_Pnt2d &a = i.points[k - 1], &b = i.points[k];
          if (std::abs(a.X() - 3 * M) < 80 && std::abs(b.X() - 3 * M) < 80 && std::abs(a.X() - b.X()) > 5 && std::abs(a.Y() - b.Y()) > 5 &&
              a.Y() > 1100 && a.Y() < 2500)
            ++n;
        }
      }
    return n;
  };
  const int before = lines(spec);
  spec.workInFull = true;
  // Lane marks1: at 1:75 neither set's wall has a pattern; only the × of the cut members (two at most) is left.
  EXPECT_LE(before, 4);
  EXPECT_EQ(lines(spec), before);
}

// B-8: a fitting on a wall from the nearest grid line (Y4 + 250), on the 平面詳細図 and the 天井伏図.
TEST_F(Sitefix2, WallFittingsHaveTheirPlaceFromTheGridLines) {
  EXPECT_GE(count(work("1FL 平面詳細図"), "250"), 1) << words(work("1FL 平面詳細図"));
  EXPECT_GE(count(work("1FL 天井伏図"), "250"), 1) << words(work("1FL 天井伏図"));
}

// B-14: a beam that ends at another is cut at its side; the columns off the grid lines are measured; each beam has its mark.
TEST_F(Sitefix2, FloorFramingShowsWhichBeamRunsOn) {
  const auto inside = [&](const draw::View& v) {  // lines of a floor beam within a rim beam's width, off its middle
    int n = 0;
    for (const Item& i : v.items) {
      if (i.kind != Item::Kind::Line || i.pen == Pen::Dimension || i.pen == Pen::Grid || i.points.size() != 2) continue;
      const gp_Pnt2d &a = i.points[0], &b = i.points[1];
      if (std::abs(a.X() - b.X()) > 0.1) continue;
      const double lo = std::min(a.Y(), b.Y()), hi = std::max(a.Y(), b.Y());
      const double off = std::abs(std::remainder(a.X(), M));
      if (off > 30 && off < 70 && a.X() > 200 && a.X() < 6 * M - 200 && hi - lo > 300 && (lo < 30 || hi > 4 * M - 30)) ++n;
    }
    return n;
  };
  const int before = inside(framing("second_floor", false)), after = inside(framing("second_floor", true));
  EXPECT_GT(before, 0) << "the beams were drawn to the rim's middle";
  EXPECT_EQ(after, 0) << "and stop at its side now";
  const draw::Sheet& s = work("2階床伏図");
  EXPECT_FALSE(says(s, "梁の端は、受ける梁の面で切って描いています")) << "lane plainframe1 (10): how it is drawn is not told on the paper";
  EXPECT_TRUE(std::any_of(s.leftOutWords.begin(), s.leftOutWords.end(), [](const std::string& w) { return has(w, "梁の端は、受ける梁の面で切って描いています"); }));
  EXPECT_TRUE(says(s, "通り芯から外れた 2 階の柱")) << words(s);
  EXPECT_FALSE(says(usual("2階床伏図"), "受ける梁の面で切って"));
}

// B-15: the tier over a plan detail goes on over the grid lines' own spans; a column by itself is named; the canopy's sizes.
TEST_F(Sitefix2, OpeningsTierIsWholeAndTheColumnAndTheCanopyAreMeasured) {
  const draw::Sheet& s = work("1FL 平面詳細図");
  EXPECT_TRUE(says(s, "独立柱 120×120")) << words(s);
  EXPECT_TRUE(says(s, "X6")) << "its grid lines";
  // over the drawing: the values of the topmost line of dimensions add up to the whole
  double top = -1e300;
  for (const Item& i : s.items)
    if (i.kind == Item::Kind::Text && i.pen == Pen::Dimension && std::abs(i.angle) < 0.01) top = std::max(top, i.points[0].Y());
  double sum = 0;
  for (const Item& i : s.items) {
    if (i.kind != Item::Kind::Text || i.pen != Pen::Dimension || std::abs(i.angle) > 0.01 || i.points[0].Y() < top - 5.0 * s.scale) continue;
    std::string digits;
    for (const char c : i.text)
      if (c != ',') digits += c;
    sum += std::atof(digits.c_str());
  }
  EXPECT_NEAR(sum, 6 * M, 3.0);
  const draw::Sheet& roof = work("屋根伏図");
  EXPECT_TRUE(count(roof, "700") >= 1 || says(roof, "庇：出 700 幅 ")) << words(roof);  // by it, or in the notes under a deep eave
  EXPECT_TRUE(says(roof, "庇の出は、外壁の外面から先まで"));
}

// The chains: from the nearest grid line, those that run over one another as one.
TEST(Sitefix2Chains, FromTheNearestLine) {
  using draw::placing::nearestChains;
  const auto one = nearestChains({0, 910, 1820}, {{200, 200}, {1700, 1700}});
  ASSERT_EQ(one.size(), 2u);
  EXPECT_EQ(one[0], (std::vector<double>{0, 200}));
  EXPECT_EQ(one[1], (std::vector<double>{1700, 1820}));
  const auto over = nearestChains({0, 910}, {{200, 400}, {150, 150}});
  ASSERT_EQ(over.size(), 1u);
  EXPECT_TRUE(nearestChains({}, {{1, 1}}).empty());
}
