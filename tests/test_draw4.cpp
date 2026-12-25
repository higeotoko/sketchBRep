// Lane draw4 (docs/lanes/draw4.md): the third drafting review's (共有ノート draftreview3.md) sections, 矩計図 and area
// sheets, each by one rule of drafting, on small houses of these tests' own (not an example's):
// - N-5・A-6: a detail (1:50 or finer) crosses only the members its cut passes through; the eaves' detail is cut clear of
//   the walls across it;
// - N-6: the elevations write the GL and the floors' FL (docs/406 その 12 の 2 ④), every level when the person chooses;
// - N-7: the 見付面積算定図 draws each storey's parts with their dimensions and areas, the formulas beside;
// - N-10・S-12: every part of an area sheet has its dimensions, and its words inside it when they fit;
// - E-6: a 法42条2項 road's centre line and setback line on the 敷地面積求積図;
// - A-12: the ventilation's arrows keep off a door's swing.
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionAssist.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

struct Draw4 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  json frame(json args = {{"from_walls", true}}) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  std::vector<std::string> outerWalls;
  // A 2-storey house of 6 × 4 bays, a gable roof, an inner wall across at its middle (X 3 bays), the frame and its 布基礎
  // (the frame gives the levels 基礎天端・土台天端).
  void house(double eave = 600) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    const json w1 = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                       {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", eave}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    for (const auto& id : w1.value("ids", json::array())) outerWalls.push_back(id.get<std::string>());
    const json made = frame();
    ok("generate_foundation", {{"inputs", {{"frame", made.value("frame", std::string())}}}, {"preview", false},
                               {"expected_revision", m.history().revision()}});
  }
  void site(const std::string& kind, double widthM) {
    const std::string s = ok("create_polygon", {{"points", {{-2000, -3000, 0}, {6 * M + 2000, -3000, 0}, {6 * M + 2000, 4 * M + 2500, 0},
                                                           {-2000, 4 * M + 2500, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_site_road", {{"start", {-2000, -3000, 0}}, {"end", {6 * M + 2000, -3000, 0}}, {"kind", kind}, {"width_m", widthM},
                         {"frontage_m", (6 * M + 4000) / 1000}, {"source", "確認用"}});
  }
  static std::size_t index(const DrawingSet& set, const std::string& part) {
    for (std::size_t i = 0; i < set.names.size(); ++i)
      if (set.names[i].find(part) != std::string::npos) return i;
    return set.names.size();
  }
  static bool hasText(const draw::Sheet& sheet, const std::string& words, bool exact = false) {
    return std::any_of(sheet.items.begin(), sheet.items.end(), [&](const draw::Item& i) {
      return i.kind == draw::Item::Kind::Text && (exact ? i.text == words : i.text.find(words) != std::string::npos);
    });
  }
};

std::set<std::string> levelNames(const draw::View& v) {
  std::set<std::string> out;
  for (const auto& l : v.levels) out.insert(l.name);
  return out;
}

bool inside(const gp_Pnt2d& p, const std::vector<gp_Pnt2d>& polygon) {
  bool in = false;
  for (std::size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++)
    if ((polygon[i].Y() > p.Y()) != (polygon[j].Y() > p.Y()) &&
        p.X() < (polygon[j].X() - polygon[i].X()) * (p.Y() - polygon[i].Y()) / (polygon[j].Y() - polygon[i].Y()) + polygon[i].X())
      in = !in;
  return in;
}
}  // namespace

// N-6: the frame's levels 基礎天端・土台天端 are on the sections, not on the elevations (GL, 1FL, 2FL there); with the
// drawing choice elevation_levels "all" the elevations write them too.
TEST_F(Draw4, ElevationsWriteTheGroundAndTheFloors) {
  house();
  std::set<std::string> all;
  for (const auto& l : m.document().settings().levels) all.insert(l.name);
  const bool sill = std::any_of(all.begin(), all.end(), [](const std::string& n) { return n.find("土台天端") != std::string::npos; });
  ASSERT_TRUE(sill) << "the frame gives the 土台天端";
  const auto elevation = draw::makeView(m.document(), draw::elevationView(m.document(), 0));
  ASSERT_TRUE(elevation);
  for (const auto& n : levelNames(*elevation)) {
    EXPECT_EQ(n.find("土台天端"), std::string::npos) << n;
    EXPECT_EQ(n.find("基礎天端"), std::string::npos) << n;
  }
  EXPECT_TRUE(levelNames(*elevation).count("1FL"));
  EXPECT_TRUE(levelNames(*elevation).count("2FL"));
  EXPECT_TRUE(levelNames(*elevation).count("GL"));
  const auto section = draw::makeView(m.document(), draw::sectionView(gp_Pnt(1.5 * M, 2 * M, 1000), gp_Dir(1, 0, 0)));
  ASSERT_TRUE(section);
  const auto onSection = levelNames(*section);
  EXPECT_TRUE(std::any_of(onSection.begin(), onSection.end(), [](const std::string& n) { return n.find("土台天端") != std::string::npos; }));
  ok("set_drawing_choices", {{"elevation_levels", "all"}});
  const auto every = draw::makeView(m.document(), draw::elevationView(m.document(), 0));
  ASSERT_TRUE(every);
  const auto names = levelNames(*every);
  EXPECT_TRUE(std::any_of(names.begin(), names.end(), [](const std::string& n) { return n.find("土台天端") != std::string::npos; }));
  EXPECT_FALSE(run("set_drawing_choices", {{"elevation_levels", "some"}}).value("ok", true));
}

// N-5: the eaves' detail is cut where the wall is as it mostly is: not in the plane of the wall across at the house's
// middle (that wall was drawn as one cut face, the room behind the eave all crossed).
TEST_F(Draw4, EavesDetailIsCutClearOfTheWallAcross) {
  house();
  const auto detail = eaveDetail(m.document());
  ASSERT_TRUE(detail);
  const double x = detail->view.spec.frame.Location().X();
  EXPECT_GT(std::abs(x - 3 * M), 105 / 2.0 + 150 - 1) << x;
}

// N-5・A-6: at a detail's scale the wall's 柱・間柱 layer is not crossed as solid timber (pattern 2) where the cut is between
// the members; the members cut are the frame's own (× 5 or one diagonal 4).
TEST_F(Draw4, DetailsCrossOnlyTheMembersCut) {
  house();
  const auto detail = eaveDetail(m.document());
  ASSERT_TRUE(detail);
  EXPECT_FALSE(detail->view.hatchPatterns.count(2)) << "the eaves' detail crosses a whole layer";
  const auto drawings = kanabakariDrawings(m.document());
  ASSERT_FALSE(drawings.empty());
  EXPECT_FALSE(drawings.front().view.hatchPatterns.count(2)) << "the 矩計図 crosses a whole layer";
  // a 1:100 section keeps the wall one 木造壁 (付表2, 縮尺 1/100 程度)
  auto spec = draw::sectionView(gp_Pnt(1.5 * M, 2 * M, 1000), gp_Dir(1, 0, 0));
  spec.hatchScale = 100;
  const auto section = draw::makeView(m.document(), spec);
  ASSERT_TRUE(section);
  EXPECT_TRUE(section->hatchPatterns.count(2));
  // Lane drawreview5: in the construction set, at 1:60 (1:50 does not go on the paper), a wall with no insulation is left
  // blank as at 1:50 and 1:100: the crossed lines in so narrow a band read as the insulation's zigzag.
  spec.workInFull = true;
  for (const double scale : {60.0, 100.0}) {
    spec.hatchScale = scale;
    const auto work = draw::makeView(m.document(), spec);
    ASSERT_TRUE(work);
    EXPECT_FALSE(work->hatchPatterns.count(2)) << "1:" << scale;
    EXPECT_FALSE(work->hatchPatterns.count(3)) << "1:" << scale;
  }
}

// N-10・S-12: an L-shaped floor (a part 2,730 wide, under the 3.4 m the words once needed beside its dimensions) has its
// code and area inside it (on one line, or the code over the area where the part is narrow); an eaves strip of the building area (the eaves 1,200: 200 past the 1 m) has its dimensions.
TEST_F(Draw4, AreaPartsHaveTheirDimensionsAndTheirWordsInside) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {9 * M, 0}, {9 * M, 3 * M}, {3 * M, 3 * M}, {3 * M, 6 * M}, {0, 6 * M}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", FL1}, {"height", 2700}});
  ok("create_roof", {{"outline", json::array({{0, 0}, {9 * M, 0}, {9 * M, 3 * M}, {3 * M, 3 * M}, {3 * M, 6 * M}, {0, 6 * M}})},
                     {"kind", "hip"}, {"height", FL1 + 2700}, {"eave", 1200}});
  DrawingSetSpec spec;
  const auto set = drawingSet(m.document(), spec);
  ASSERT_TRUE(set) << set.error();
  const std::size_t floor = index(*set, "床面積求積図");
  ASSERT_LT(floor, set->sheets.size());
  const draw::Sheet& sheet = set->sheets[floor];
  // the parts' outlines (closed polylines) and the words F1, F2 ... each inside one of them
  std::vector<std::vector<gp_Pnt2d>> parts;
  for (const auto& i : sheet.items)
    if (i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() == 4) parts.push_back(i.points);
  int words = 0;
  for (const auto& i : sheet.items) {
    // the code (F1 …), with its area on its line or under it
    if (i.kind != draw::Item::Kind::Text || i.text.size() < 2 || i.text[0] != 'F' || !std::isdigit(static_cast<unsigned char>(i.text[1]))) continue;
    ++words;
    EXPECT_TRUE(std::any_of(parts.begin(), parts.end(), [&](const auto& p) { return inside(i.points.front(), p); })) << i.text;
  }
  EXPECT_GE(words, 2);
  for (const auto& f : draw::checkSheet(sheet, 50)) EXPECT_NE(f.kind, "text_on_text") << f.text << " / " << f.other;
  // the building area's E parts: each part's width and height as dimension values on the sheet
  const std::size_t building = index(*set, "建築面積求積図");
  ASSERT_LT(building, set->sheets.size());
  const draw::Sheet& b = set->sheets[building];
  int strips = 0;
  for (const auto& i : b.items) {
    if (i.kind != draw::Item::Kind::Text || i.text.find(" × ") == std::string::npos) continue;  // a formula's cell "W × H"
    const auto times = i.text.find(" × ");
    const std::string w = i.text.substr(0, times), h = i.text.substr(times + 4);
    if (h.find('(') != std::string::npos || w.empty()) continue;
    if (std::stod(h) > 1100) continue;  // the parts under 12 mm on paper (1:100)
    ++strips;
    EXPECT_TRUE(hasText(b, w, true)) << "no dimension " << w << " of " << i.text;
    EXPECT_TRUE(hasText(b, h, true)) << "no dimension " << h << " of " << i.text;
  }
  EXPECT_GE(strips, 1) << "the eaves' strips";
}

// E-6: a 法42条2項 road given after its setback (4 m): the centre line 2,000 out from the site's edge, the edge written as
// the setback line; given as it is (3.6 m): the setback line inside the site, the part beyond it with its area, not counted.
TEST_F(Draw4, SecondRoadsSetbackOnTheSiteArea) {
  house();
  site("法42条2項道路（確認用）", 4.0);
  {
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    ASSERT_TRUE(set) << set.error();
    const std::size_t i = index(*set, "敷地面積求積図");
    ASSERT_LT(i, set->sheets.size());
    EXPECT_TRUE(hasText(set->sheets[i], "道路中心線"));
    EXPECT_TRUE(hasText(set->sheets[i], "道路後退線（＝敷地の道路側境界）"));
    EXPECT_TRUE(hasText(set->sheets[i], "2,000", true));
  }
  ok("set_site_road", {{"start", {-2000, -3000, 0}}, {"end", {6 * M + 2000, -3000, 0}}, {"kind", "法42条2項道路（確認用）"}, {"width_m", 3.6},
                       {"frontage_m", (6 * M + 4000) / 1000}, {"source", "確認用"}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const std::size_t i = index(*set, "敷地面積求積図");
  ASSERT_LT(i, set->sheets.size());
  EXPECT_TRUE(hasText(set->sheets[i], "道路後退線"));
  EXPECT_TRUE(hasText(set->sheets[i], "後退部分"));
  EXPECT_TRUE(hasText(set->sheets[i], "道路後退部分（算入しない）"));  // lane draw5: taken off the site's area
  // 200 × (the site's 9,460 along the road) = 1.892 m²
  EXPECT_TRUE(hasText(set->sheets[i], "1.892")) << "the part's area";
}

// N-7: each 見付面積算定図 draws the storeys' parts with dimensions and their areas (the formulas in the table beside), no
// 延焼 lines; the parts' sum is the outline of the model's estimate (its cells and the gaps inside the outline).
TEST_F(Draw4, WindAreaSheetsDrawTheParts) {
  house();
  const json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 21.5}, {"lw_cm_m2", 33}, {"lw_source", "テスト"}, {"wind_x_m2", 20}, {"wind_y_m2", 30}};
  json upper = floor;
  upper["id"] = "2";
  upper["name"] = "2階";
  ASSERT_TRUE(m.setWallCalculation(json{{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                        {"input_basis", "計算テストの仮想入力"}, {"floors", {floor, upper}}, {"walls", json::array()}}
                                       .dump()));
  const auto drawings = windAreaDrawings(m.document());
  ASSERT_EQ(drawings.size(), 2u);
  const json assist = json::parse(*construction::structureAssist(m.document()));
  for (const auto& d : drawings) {
    EXPECT_FALSE(d.view.dimensions.empty()) << d.name;
    for (const auto& i : d.view.items) {
      EXPECT_NE(i.pen, draw::Pen::FireLimit3);
      EXPECT_NE(i.pen, draw::Pen::FireLimit5);
    }
    const bool x = d.name.find("X 方向") != std::string::npos;
    // the parts' codes on the drawing (in its words or placed by the sheet)
    bool first = false, second = false;
    const auto code = [&](const std::string& t) {
      first = first || t.rfind("1-", 0) == 0;
      second = second || t.rfind("2-", 0) == 0;
    };
    for (const auto& i : d.view.items)
      if (i.kind == draw::Item::Kind::Text) code(i.text);
    for (const auto& b : d.view.bracingMarks) code(b.text);
    EXPECT_TRUE(first && second) << d.name;
    // the storey's sum of the parts (lane draw6: the sheet writes the input, the sum kept with the drawing)
    bool summed = false;
    for (const auto& s : d.storeys) {
      if (s.name != "1階") continue;
      summed = true;
      const double sum = s.partsM2;
      const std::string n = d.name;
      const double model = assist["wind"][0].value(x ? "wind_x_m2" : "wind_y_m2", 0.0);
      // the outline holds every cell of the estimate and the space under the eaves and verges (the safe side) and a gable's
      // triangle left open in this house
      EXPECT_GE(sum, model - 0.3) << d.name << " " << n;
      EXPECT_LE(sum, model * 1.3) << d.name << " " << n;
    }
    EXPECT_TRUE(summed) << d.name;
  }
}

// A-12: a ventilation arrow that would run over a door's swing is put aside (or shortened) off it, as off words.
TEST(Draw4Airflow, ArrowsKeepOffADoorsSwing) {
  draw::View view;
  view.spec = draw::planView(1000);
  view.spec.title = "1FL 平面図";
  // a box of walls 6 m × 4 m, a door's swing (radius 800) at the middle of the right wall, opening into the room
  const auto line = [](double x0, double y0, double x1, double y1) {
    draw::Item i;
    i.kind = draw::Item::Kind::Line;
    i.pen = draw::Pen::Cut;
    i.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1)};
    return i;
  };
  view.items = {line(0, 0, 6000, 0), line(6000, 0, 6000, 4000), line(6000, 4000, 0, 4000), line(0, 4000, 0, 0)};
  draw::Item swing;
  swing.kind = draw::Item::Kind::Arc;
  swing.pen = draw::Pen::Visible;
  swing.centre = gp_Pnt2d(6000, 1600);
  swing.radius = 800;
  swing.start = M_PI / 2;
  swing.sweep = M_PI / 2;  // into the room (to -X), from the hinge at Y 1,600 up to 2,400
  view.items.push_back(swing);
  view.items.push_back(line(6000, 1600, 6000 - 800, 1600));  // the leaf
  view.minU = 0;
  view.minV = 0;
  view.maxU = 6000;
  view.maxV = 4000;
  view.airflows.push_back({gp_Pnt2d(3000, 2000), gp_Pnt2d(6000, 2000), "居室"});
  draw::SheetSpec spec;
  spec.scale = 100;
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  // the swing on the sheet
  const draw::Item* arc = nullptr;
  for (const auto& i : sheet->items)
    if (i.kind == draw::Item::Kind::Arc && std::abs(i.radius - 800) < 1) arc = &i;
  ASSERT_NE(arc, nullptr);
  int arrows = 0;
  for (const auto& i : sheet->items) {
    if (i.labelKey.find("airflow") == std::string::npos) continue;
    ++arrows;
    for (std::size_t k = 0; k + 1 < i.points.size(); ++k)
      for (int s = 0; s <= 20; ++s) {
        const gp_Pnt2d p(i.points[k].XY() + (i.points[k + 1].XY() - i.points[k].XY()) * (s / 20.0));
        const gp_Vec2d d(arc->centre, p);
        double t = std::atan2(d.Y(), d.X()) - arc->start;
        while (t < 0) t += 2 * M_PI;
        EXPECT_FALSE(d.Magnitude() < arc->radius && t <= arc->sweep) << "the arrow over the swing at " << p.X() << ", " << p.Y();
      }
  }
  EXPECT_GE(arrows, 1);
}
