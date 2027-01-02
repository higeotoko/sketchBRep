// docs/lanes/smallfix.md: three small fixes. A8-7: the elevation's 延焼のおそれのある部分 written once per range, beside its
// box, movable by hand. A2-6: the operating point's reason in the fan's result (the dialog and the AI). A2-4: a detector's
// mount (天井付け・壁付け) and its place looked at by it (総務省令第138号 第7条第2号, 横浜市火災予防条例 第35条の3第2項).
#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VentilationCalc.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
struct SmallFix : testing::Test {
  doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
};

constexpr const char* kFive = "延焼のおそれのある部分（2階以上 5 m、延焼ラインから）";
}  // namespace

// A8-7: two 2nd-storey walls side by side facing east, both in the 5 m of the road's centre: one range, its words once,
// on the right of its box (example F's east elevation wrote the same words twice, over the drawing far from the range).
TEST_F(SmallFix, FireRangeWordsOnceBesideTheRangeAndMovableByHand) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  // The road on the south (4 m wide, its centre y = -2500): 5 m reaches y = 2500.
  const std::string site =
      ok("create_polygon", {{"points", {{-3000, -500, 0}, {11000, -500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ok("set_site_road", {{"start", {-3000, -500, 0}}, {"end", {11000, -500, 0}}, {"source", "道路台帳"}, {"width_m", 4}});
  const auto geometry = modeler.document().siteBoundaryGeometry(site);
  ASSERT_TRUE(geometry);
  std::size_t north = 0;  // the neighbour's side (y = 12000), far from these walls
  for (std::size_t i = 0; i < geometry->vertices.size(); ++i)
    if (geometry->vertices[i].Y() == 12000 && geometry->vertices[(i + 1) % geometry->vertices.size()].Y() == 12000) north = i;
  ASSERT_TRUE(modeler.setFireSpreadConditions({{north}, true, "調査票"}));
  for (const auto& [y0, y1] : {std::pair{0.0, 1500.0}, std::pair{1500.0, 6000.0}})
    ok("create_wall", {{"points", {{6000, y0}, {6000, y1}}}, {"base", 3000}, {"height", 2800}, {"type", "exterior_siding"},
                       {"outside", "right"}});
  ASSERT_EQ(doc::fireSpreadAreas(modeler.document(), gp_Dir(1, 0, 0)).size(), 2u);
  const auto view = draw::makeView(modeler.document(), draw::elevationView(modeler.document(), 1));
  ASSERT_TRUE(view);
  const auto words = std::count_if(view->bracingMarks.begin(), view->bracingMarks.end(), [](const auto& m) { return m.text == kFive; });
  EXPECT_EQ(words, 1);

  const auto sheetWith = [&](const std::map<std::string, gp_Vec2d>& placed) {
    draw::SheetSpec spec;
    spec.labelPlacements = placed;
    return draw::layoutSheet(*view, spec);
  };
  auto sheet = sheetWith({});
  ASSERT_TRUE(sheet) << sheet.error();
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  // The range's box: its upright sides (the legend's sample of the pen is one level stroke under the drawing).
  for (const auto& i : sheet->items)
    if (i.pen == draw::Pen::FireLimit5 && i.points.size() == 2 && std::abs(i.points[0].X() - i.points[1].X()) < 1e-3)
      for (const auto& p : i.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
  ASSERT_LT(x0, x1);
  const draw::Item* label = nullptr;
  int count = 0;
  for (const auto& i : sheet->items)
    if (i.kind == draw::Item::Kind::Text && i.text == kFive) label = &i, ++count;
  ASSERT_EQ(count, 1);
  ASSERT_TRUE(label);
  // Beside the box (centred words, 2.0 mm high), at the box's height: here on its left, as the wall goes on to the right
  // of the range (the right side is tried first).
  const double s = sheet->scale > 0 ? sheet->scale : 1.0;
  const double cx = label->points.front().X();
  const bool right = cx > x1, left = cx < x0;
  EXPECT_TRUE(right || left) << "the words are beside the range, not in it: " << cx << " in " << x0 << ".." << x1 << ", "
                             << label->points.front().Y() << " in " << y0 << ".." << y1;
  EXPECT_TRUE(left) << "the right side is over the wall's own lines here";
  EXPECT_LT(right ? cx - x1 : x0 - cx, 60.0 * s) << "close to the range";
  EXPECT_GE(label->points.front().Y(), y0 - 2.0 * s);
  EXPECT_LE(label->points.front().Y(), y1 + 2.0 * s);
  // Movable by hand (docs/392): a key, and placed at the anchor + the offset (paper mm) when moved; by the AI too.
  ASSERT_FALSE(label->labelKey.empty());
  const std::string key = label->labelKey;
  ok("set_label_position", {{"key", key}, {"offset", {12, 8}}});
  sheet = sheetWith(doc::labelPlacementsOf(modeler.document()));
  ASSERT_TRUE(sheet);
  const draw::Item* moved = nullptr;
  for (const auto& i : sheet->items)
    if (i.kind == draw::Item::Kind::Text && i.labelKey == key) moved = &i;
  ASSERT_TRUE(moved);
  EXPECT_NEAR(moved->points.front().X() - moved->labelAnchor.X(), 12 * s, 1e-6 * s);
  EXPECT_NEAR(moved->points.front().Y() - moved->labelAnchor.Y(), 8 * s, 1e-6 * s);
  modeler.history().undo();
  EXPECT_TRUE(doc::labelPlacementsOf(modeler.document()).empty());
}

// After the merge (examples E・F): with nothing clear beside the range (lines all round it, as an elevation's walls,
// dimensions and the site's boundary), the words go further out where they are clear, never over lines or words, with
// a leader from the range's edge (example E had 9 findings of the sheet check on them, example F 3).
TEST_F(SmallFix, FireRangeWordsFindAClearPlaceWhenTheSidesAreTaken) {
  draw::View view;
  view.spec.title = "東立面図";
  view.spec.kind = draw::ViewKind::Elevation;
  const auto add = [&](draw::Pen pen, double x0, double y0, double x1, double y1) {
    draw::Item i;
    i.kind = draw::Item::Kind::Polyline;
    i.pen = pen;
    i.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1)};
    view.items.push_back(i);
  };
  // The range (model mm), and level lines every 250 mm from 6 m left of it to 8 m right, 1 m under it to 1.2 m over.
  add(draw::Pen::FireLimit5, 0, 0, 2000, 0);
  add(draw::Pen::FireLimit5, 2000, 0, 2000, 2800);
  add(draw::Pen::FireLimit5, 2000, 2800, 0, 2800);
  add(draw::Pen::FireLimit5, 0, 2800, 0, 0);
  for (double y = -1000; y <= 4000; y += 250) add(draw::Pen::Visible, -6000, y, 10000, y);
  draw::View::BracingMark mark{gp_Pnt2d(2000, 1400), kFive, 2.0};
  mark.beside = true;
  mark.lo = gp_Pnt2d(0, 0);
  mark.hi = gp_Pnt2d(2000, 2800);
  view.bracingMarks.push_back(mark);
  draw::SheetSpec spec;
  spec.frame = false;
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  const draw::Item* label = nullptr;
  for (const auto& i : sheet->items)
    if (i.kind == draw::Item::Kind::Text && i.text == kFive) label = &i;
  ASSERT_TRUE(label);
  for (const auto& f : draw::checkSheet(*sheet))
    EXPECT_TRUE(f.text != kFive && f.other != kFive) << f.kind << " " << f.text << " / " << f.other;
  // A leader (Text pen) from the range's edge towards the words.
  const bool leader = std::any_of(sheet->items.begin(), sheet->items.end(), [&](const draw::Item& i) {
    return i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Text && i.points.size() == 2;
  });
  EXPECT_TRUE(leader);
}

// base498: notes taller than the room a sheet has beside one row: on sheets of their own at the end, nothing off the paper.
TEST_F(SmallFix, NotesTooManyForTheTablesSheetHaveTheirOwn) {
  draw::Table t;
  t.title = "横架材の検討表";
  t.headers = {"位置", "判定"};
  for (int r = 0; r < 60; ++r) t.rows.push_back({"X" + std::to_string(r), "内"});
  std::string longNote;
  for (int k = 0; k < 40; ++k) longNote += "注記の文。荷重の出典と含む物を長く書く。";
  for (int k = 0; k < 12; ++k) t.notes.push_back(std::to_string(k) + " " + longNote);
  draw::SheetSpec spec;
  spec.paper = "A3";
  const auto pages = draw::fitTable(t, spec);
  std::size_t rows = 0, notes = 0;
  for (std::size_t i = 0; i < pages.size(); ++i) {
    EXPECT_EQ(pages[i].title, t.title + "（" + std::to_string(i + 1) + "/" + std::to_string(pages.size()) + "）");
    (pages[i].headers == t.headers ? rows : notes) += pages[i].rows.size();
    const auto sheet = draw::tableSheet(pages[i], spec);
    ASSERT_TRUE(sheet);
    EXPECT_FALSE(sheet->overflows) << pages[i].title;
    EXPECT_EQ(draw::fitTable(pages[i], spec).size(), 1u);
  }
  EXPECT_EQ(rows, 60u);
  EXPECT_EQ(notes, 12u);
  EXPECT_LE(pages.size(), 8u);  // (a row a sheet before)
}

// (4) A table wider than the paper with many rows and long notes (as example F's 柱頭柱脚金物算定表): its pages are
// numbered once through it (（1/N）〜（N/N）), and each page fitted again (as the drawing set does) stays one page, its
// title as it was (example F had 「（3/3）（1/2）」「（3/3）（2/2）」).
TEST_F(SmallFix, TablePagesNumberedOnceThroughTheTable) {
  draw::Table t;
  t.title = "柱頭柱脚金物算定表";
  for (int c = 0; c < 14; ++c) t.headers.push_back("見出しの列 " + std::to_string(c) + " 長めの見出し");
  for (int r = 0; r < 70; ++r) {
    std::vector<std::string> row;
    for (int c = 0; c < 14; ++c) row.push_back("値 " + std::to_string(r) + "-" + std::to_string(c) + " ああああああ");
    t.rows.push_back(row);
  }
  std::string longNote;
  for (int k = 0; k < 40; ++k) longNote += "注記の文。告示1460号 表三による接合方法の注記を長く書く。";
  t.notes = {longNote, longNote, "短い注記"};
  draw::SheetSpec spec;
  spec.paper = "A3";
  const auto pages = draw::fitTable(t, spec);
  ASSERT_GT(pages.size(), 2u);
  const std::string n = std::to_string(pages.size());
  for (std::size_t i = 0; i < pages.size(); ++i) {
    EXPECT_EQ(pages[i].title, t.title + "（" + std::to_string(i + 1) + "/" + n + "）");
    const auto again = draw::fitTable(pages[i], spec);
    ASSERT_EQ(again.size(), 1u) << pages[i].title;
    EXPECT_EQ(again[0].title, pages[i].title);
    // Laid out, it fits the A3 frame.
    const auto sheet = draw::tableSheet(again[0], spec);
    ASSERT_TRUE(sheet);
    EXPECT_FALSE(sheet->overflows) << pages[i].title;
  }
  // Every row is on a page once (per column group), the notes on the last page.
  std::size_t rows = 0;
  for (const auto& p : pages) rows += p.rows.size();
  EXPECT_EQ(rows % t.rows.size(), 0u);
  EXPECT_FALSE(pages.back().notes.empty());
  // A table that fits: one page, its title as it is.
  draw::Table small = t;
  small.rows.resize(3);
  small.headers.resize(3);
  for (auto& row : small.rows) row.resize(3);
  small.notes = {"短い注記"};
  const auto one = draw::fitTable(small, spec);
  ASSERT_EQ(one.size(), 1u);
  EXPECT_EQ(one[0].title, t.title);
}

// A2-6: with n on every part and no crossing within the P-Q points, the result says why (as the calculation sheet);
// with n on some parts only, nothing about the point (the dialog's column says 空なら運転点なし).
TEST_F(SmallFix, OperatingPointReasonInTheFansResult) {
  doc::VentFan f;
  f.name = "浴室 排気";
  f.role = "exhaust";
  f.flowM3h = 60;
  f.pq = {{0, 150}, {60, 110}};
  f.pqSource = "換気扇 型番 A の資料";
  f.losses = {{"straight", "φ100 直管", 6, 2.5, "ダクトの資料", 2.0}, {"terminal", "屋外フード", 1, 20, "フードの資料", 2.0}};
  const auto past = doc::ventFanResult(f);
  ASSERT_FALSE(past.operating.flowM3h);
  EXPECT_NE(past.text.find("運転点（参考）：未評価"), std::string::npos) << past.text;
  EXPECT_NE(past.text.find(past.operating.why), std::string::npos) << past.text;
  EXPECT_NE(past.text.find("点の外"), std::string::npos) << past.text;
  EXPECT_EQ(past.state, "足りる");  // the comparison at the design airflow stays
  // One point only: why too.
  doc::VentFan one = f;
  one.pq = {{60, 110}};
  EXPECT_NE(doc::ventFanResult(one).text.find("P-Q の点が 2 つ以上要ります"), std::string::npos);
  // n on one part only: nothing about the point.
  doc::VentFan some = f;
  some.losses[1].exponent.reset();
  EXPECT_EQ(doc::ventFanResult(some).text.find("運転点"), std::string::npos) << doc::ventFanResult(some).text;
  // Met within the points: the point, no 未評価.
  doc::VentFan met = f;
  met.pq = {{0, 150}, {60, 110}, {120, 40}, {150, 0}};
  const auto r = doc::ventFanResult(met);
  ASSERT_TRUE(r.operating.flowM3h);
  EXPECT_EQ(r.text.find("未評価"), std::string::npos) << r.text;
}

// A2-4: a detector's mount, from the AI (place_device / change_device) as from the properties (Modeler::setDeviceMount),
// and stage 3's row by it: on a ceiling 0.6 m from the walls and from a beam coming down under the ceiling; on a wall
// 0.15-0.5 m below the room's ceiling (its 天井高さ); not given: 要確認 as before, the detector to select.
TEST_F(SmallFix, DetectorsMountDecidesHowItsPlaceIsLookedAt) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"region", "jp-14100"}}));
  for (double base : {0.0, 3000.0})
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800},
                       {"base", base}});
  ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}});
  const std::string bedroom = ok("create_room", {{"at", {3000, 3000}}, {"base", 3000}, {"name", "寝室"}})["id"];
  ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}});
  ASSERT_TRUE(modeler.placeDevice("cooking_appliance", gp_Pnt(2000, 1000, 850), std::nullopt, "ガスこんろ"));
  ok("place_device", {{"kind", "heat_detector"}, {"position", {4000, 3000, 2700}}});
  // docs/lanes/gfix.md: on the bedroom's ceiling (2400 → 5400), 50 under it; at 5700 it was over the ceiling.
  const std::string stairTop = ok("place_device", {{"kind", "smoke_detector"}, {"position", {7000, 4600, 5350}}})["id"];
  const auto check = [&] { return doc::homeFireAlarmCheck(modeler.document()); };
  const auto mountOf = [&](const std::string& id) {
    for (const auto& d : doc::Modeler::devicesIn(modeler.document()))
      if (d.id == id) return d.mount;
    return std::string("?");
  };

  // Near the bedroom's west wall (its inner face x = 100), the mount not given: 要確認 as before, the detector the target,
  // and where to give the mount.
  const std::string id = ok("place_device", {{"kind", "smoke_detector"}, {"position", {400, 3000, 5700}}})["id"];
  EXPECT_EQ(mountOf(id), "");
  auto c = check();
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_NE(c.details.find("付け方が未入力"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("プロパティの「付け方」"), std::string::npos) << c.details;
  ASSERT_EQ(c.targets.size(), 1u);
  EXPECT_EQ(c.targets[0], id);
  EXPECT_EQ(doc::homeFireAlarms(modeler.document()).misplaced, std::vector<doc::ObjectId>{id});

  // On a wall: no 天井高さ yet → asked; 2400 → the ceiling at 5400, the detector 0.3 m above it → asked; at 5100 (0.3 m
  // under it) → fine. One undo step each.
  auto steps = modeler.history().undoCount();
  ok("change_device", {{"id", id}, {"mount", "wall"}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(mountOf(id), "wall");
  c = check();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("天井高さが未入力"), std::string::npos) << c.details;
  ok("set_room_finish", {{"id", bedroom}, {"ceiling_height", 2400}});
  c = check();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("壁付けで天井から下へ -0.30 m（0.15〜0.50 m）"), std::string::npos) << c.details;
  ok("change_device", {{"id", id}, {"position", {400, 3000, 5100}}});
  c = check();
  EXPECT_EQ(c.state, "参考値内") << c.details;
  EXPECT_EQ(mountOf(id), "wall");  // kept when moved
  ok("change_device", {{"id", id}, {"position", {400, 3000, 4850}}});  // 0.55 m under it
  EXPECT_NE(check().details.find("壁付けで天井から下へ 0.55 m"), std::string::npos);

  // On the ceiling: 0.6 m from the wall.
  ok("change_device", {{"id", id}, {"mount", "ceiling"}, {"position", {400, 3000, 5400}}});
  c = check();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("天井付けで壁から 0.30 m（0.60 m 以上）"), std::string::npos) << c.details;
  ok("change_device", {{"id", id}, {"position", {1000, 3000, 5400}}});
  EXPECT_EQ(check().state, "参考値内") << check().details;
  // A beam coming down under the ceiling (its underside 5180 < 5400) 0.45 m away: asked; one over the ceiling: not.
  const json rect = {{"kind", "rectangle"}, {"width", 100}, {"depth", 240}};
  const std::string beam =
      ok("create_member", {{"section", rect}, {"role", "floor_beam"}, {"start", {1500, 100, 5300}}, {"end", {1500, 5900, 5300}}})["id"];
  c = check();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("天井から下に出たはりから 0.45 m"), std::string::npos) << c.details;
  ok("delete", {{"ids", {beam}}});
  ok("create_member", {{"section", rect}, {"role", "floor_beam"}, {"start", {1500, 100, 5700}}, {"end", {1500, 5900, 5700}}});
  EXPECT_EQ(check().state, "参考値内") << check().details;

  // docs/lanes/gfix.md (例題G 1): on the ceiling but over it (in the space above, the next floor − 100): asked, and the
  // plan of its storey does not draw it; hanging further down than a wall one may be: asked too.
  ok("change_device", {{"id", stairTop}, {"mount", "ceiling"}, {"position", {7000, 4600, 5900}}});
  c = check();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("天井付けですが、天井（2FL 寝室 の天井高さ）より 0.50 m 上（天井裏）"), std::string::npos) << c.details;
  ok("change_device", {{"id", stairTop}, {"position", {7000, 4600, 4800}}});
  EXPECT_NE(check().details.find("天井付けですが、天井から下へ 0.60 m 離れています"), std::string::npos) << check().details;
  ok("change_device", {{"id", stairTop}, {"position", {7000, 4600, 5350}}});
  EXPECT_EQ(check().state, "参考値内") << check().details;

  // Taken away: as before.
  steps = modeler.history().undoCount();
  ASSERT_TRUE(modeler.setDeviceMount(id, ""));
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(mountOf(id), "");
  modeler.history().undo();
  EXPECT_EQ(mountOf(id), "ceiling");

  // Placed with its mount; refused on what is not a detector and for a word not known.
  const std::string onWall = ok("place_device", {{"kind", "smoke_detector"}, {"position", {3000, 3000, 5100}}, {"mount", "wall"}})["id"];
  EXPECT_EQ(mountOf(onWall), "wall");
  EXPECT_FALSE(call("place_device", {{"kind", "supply_vent"}, {"position", {3000, 3000, 5100}}, {"airflow", {1, 0}}, {"mount", "wall"}})["ok"]);
  steps = modeler.history().undoCount();
  EXPECT_FALSE(call("change_device", {{"id", onWall}, {"mount", "floor"}})["ok"]);
  EXPECT_FALSE(modeler.setDeviceMount(onWall, "floor"));
  EXPECT_EQ(modeler.history().undoCount(), steps);
  EXPECT_EQ(mountOf(onWall), "wall");
}

// Lane drawreview5 (例題I 外構図): a porch and the slope beside it, lines on the porch's other side: neither's words stand in the
// other's box (「スロープ」 stood in the porch and 「ポーチ GL+315」 in the slope).
TEST_F(SmallFix, WordsBesideOneRangeAreNotInTheNext) {
  draw::View view;
  view.spec.title = "外構図";
  view.spec.kind = draw::ViewKind::SitePlan;
  const auto add = [&](double x0, double y0, double x1, double y1) {
    draw::Item i;
    i.kind = draw::Item::Kind::Polyline;
    i.pen = draw::Pen::Visible;
    i.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1)};
    view.items.push_back(i);
  };
  for (double x = 6000; x <= 9000; x += 250) add(x, -200, x, 1600);
  const auto range = [&](const std::string& text, double x0, double x1) {
    draw::View::BracingMark mark{gp_Pnt2d((x0 + x1) / 2, 700), text, 2.5};
    mark.beside = true;
    mark.lo = gp_Pnt2d(x0, 0);
    mark.hi = gp_Pnt2d(x1, 1400);
    view.bracingMarks.push_back(mark);
  };
  range("ポーチ GL+315", 3000, 6000);
  range("スロープ", 0, 3000);
  draw::SheetSpec spec;
  spec.frame = false;
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  int found = 0;
  for (const auto& i : sheet->items) {
    const bool porch = i.text == "ポーチ GL+315", slope = i.text == "スロープ";
    if (i.kind != draw::Item::Kind::Text || (!porch && !slope)) continue;
    ++found;
    // From its own range's middle: the other's is 3,000 to the one side.
    const double du = i.points.front().X() - i.labelAnchor.X() - (porch ? -3000 : 3000), dv = i.points.front().Y() - i.labelAnchor.Y();
    EXPECT_FALSE(std::abs(du) < 1500 && std::abs(dv) < 700) << i.text << " in the other's box";
  }
  EXPECT_EQ(found, 2);
}
