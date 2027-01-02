// Lane workdraw1 (docs/lanes/workdraw1.md): the construction set's 断面詳細図 and 建具キープラン.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <map>
#include <set>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetailSheets.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
constexpr double M = 910.0;
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct WorkDraw : testing::Test {
  doc::Modeler m;
  CommandApi api{m};
  std::shared_ptr<doc::DrawingSetCache> cache = doc::newDrawingSetCache();
  json ok(const std::string& command, json args = json::object()) {
    json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  static json box(double w, double d, bool closed = false) {
    json p = json::array({{0, 0}, {w, 0}, {w, d}, {0, d}});
    if (closed) p.push_back({0, 0});
    return p;
  }
  void walls(double w, double d, double base, double height) {
    ok("create_wall", {{"points", box(w, d, true)}, {"type", "exterior_siding"}, {"base", base}, {"height", height}});
  }
  // An opening in the wall whose face stands at `at`, facing `normal`, with its fitting ("": none).
  void opening(std::array<double, 3> at, double side, double width, double height, double sill, const std::string& fitting) {
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      if (at[0] < x0 || at[0] > x1 || at[1] < y0 - 1 || at[1] > y1 + 1 || at[2] < z0 || at[2] > z1 || y1 - y0 > 400) continue;
      ok("place_openings", {{"host", o.id}, {"face_normal", {0, side, 0}}, {"at", at}, {"width", width}, {"height", height}, {"sill", sill}});
      if (!fitting.empty()) ok("set_opening_fittings", {{"host", o.id}, {"fitting", {{"type", fitting}}}});
      return;
    }
    ADD_FAILURE() << "no wall there";
  }
  std::string room(double x, double y, double base, const std::string& name, const std::string& ceiling, bool sloped = false) {
    const std::string id = ok("create_room", {{"at", {x, y}}, {"base", base}, {"name", name}}).at("id");
    doc::RoomFinish f;
    f.floor = "フローリング 12";
    f.ceiling = ceiling;
    f.ceilingBase = "石こうボード 9.5";
    f.ceilingHeight = sloped ? 0 : 2400;
    f.slopedCeiling = sloped;
    EXPECT_TRUE(m.setRoomFinish(id, f));
    return id;
  }
  void roof(json args) {
    const std::string id = ok("create_roof", args).at("id");
    ok("set_roof_type", {{"ids", {id}}, {"type", "metal_standing_seam"}});
  }
  void levels(bool two) {
    json l = json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}});
    if (two) l.push_back({{"name", "2FL"}, {"elevation", 2900}});
    ok("set_levels", {{"levels", l}});
  }
  // Two storeys, `w` by `d`, a gable roof; the second storey over the west `up` of it with a one-storey roof beside it.
  void twoStoreys(double w, double d, double up) {
    levels(true);
    walls(w, d, 0, 2900);
    walls(up, d, 2900, 2700);
    ok("create_wall", {{"points", {{3 * M, 0}, {3 * M, d}}}, {"type", "interior_board"}, {"base", 0}, {"height", 2900}});
    const std::string slab = ok("create_slab", {{"outline", box(up, d)}, {"top", 2900}, {"thickness", 144}}).at("id");
    ok("define_type", {{"name", "F1"}, {"part", "floor"}, {"layers", {{{"name", "フローリング"}, {"thickness", 15}}, {{"name", "構造用合板"}, {"thickness", 24}}, {{"name", "根太"}, {"thickness", 105}}}}});
    ok("set_type_name", {{"ids", {slab}}, {"name", "F1"}});
    room(1.5 * M, d / 2, 0, "台所", "ビニルクロス");
    room(4.5 * M, d / 2, 0, "居間", "木羽目板");
    room(2 * M, d / 2, 2900, "寝室", "ビニルクロス");
    roof({{"outline", box(up, d)}, {"kind", "gable"}, {"height", 5600}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    if (up < w)
      roof({{"outline", {{up, 0}, {w, 0}, {w, d}, {up, d}}}, {"kind", "shed"}, {"height", 2900}, {"pitch", 3}, {"eave", 600}, {"gable_eave", 450},
            {"fall", {1, 0}}, {"wall_sides", {3}}});
    opening({1.5 * M, 0, 1450}, -1, 1200, 1100, 900, "sliding_double");
    opening({4 * M, d, 1000}, 1, 800, 2000, 0, "");
    opening({1.5 * M, 0, 4350}, -1, 1200, 1100, 900, "sliding_double");
  }
  // One storey under a shed roof, its one room's ceiling along the roof.
  void oneStorey() {
    levels(false);
    walls(8 * M, 4 * M, 0, 2700);
    roof({{"outline", box(8 * M, 4 * M)}, {"kind", "shed"}, {"height", 2700}, {"pitch", 2}, {"eave", 600}, {"gable_eave", 450}, {"fall", {0, -1}}});
    room(4 * M, 2 * M, 0, "居間", "木羽目板", true);
  }
  doc::DrawingSet set(const std::string& purpose, bool fresh = false) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.cache = fresh ? doc::newDrawingSetCache() : cache;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::vector<std::string> words(const draw::Sheet& sheet) {
    std::vector<std::string> out;
    for (const auto& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text) out.push_back(i.text);
    return out;
  }
  static int count(const draw::Sheet& sheet, const std::string& word) {
    const auto w = words(sheet);
    return static_cast<int>(std::count(w.begin(), w.end(), word));
  }
  static const draw::Sheet* sheet(const doc::DrawingSet& s, const std::string& name) {
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (s.names[k] == name) return &s.sheets[k];
    return nullptr;
  }
  static std::string whole(const doc::DrawingSet& s) {
    std::string out;
    for (std::size_t k = 0; k < s.names.size(); ++k) {
      out += s.numbers[k] + s.names[k] + std::to_string(s.sheets[k].scale) + "\n";
      for (const std::string& w : words(s.sheets[k])) out += w + "\n";
    }
    return out;
  }
  // Each symbol the leaders have, and that it is the table's; each leader at a part of the model.
  std::map<std::string, int> symbols(const draw::Sheet& sheet) {
    std::map<std::string, int> out;
    for (const doc::BuildUp& b : doc::buildUps(m.document()).list)
      if (const int n = count(sheet, b.code)) out[b.code] = n;
    return out;
  }
};
}  // namespace

// The sections of the construction set: the building's whole width at 1:50 (1:60), the parts by the table's symbols, never by
// their layers; the plans' cut marks give their sheets; the other sets keep their 断面図, whichever is asked for first.
TEST_F(WorkDraw, TheSectionsAreDetailsWithTheTablesSymbols) {
  twoStoreys(8 * M, 6 * M, 5 * M);
  const std::string before = whole(set("all", true)), submitted = whole(set("submit", true)), kept = whole(set("keep", true));
  const auto work = set("construction");
  EXPECT_FALSE(sheet(work, "A-A 断面図"));
  std::map<std::string, int> all;
  for (const std::string name : {"A-A 断面詳細図", "B-B 断面詳細図"}) {
    const draw::Sheet* s = sheet(work, name);
    ASSERT_TRUE(s) << name;
    EXPECT_TRUE(s->scale == 50.0 || s->scale == 60.0) << s->scale;
    EXPECT_FALSE(s->overflows) << name;
    EXPECT_EQ(count(*s, "キープラン（1FL）"), 1);
    EXPECT_EQ(count(*s, name.substr(0, 1)), 2) << "the cut's letter at both ends on the key plan";
    for (const auto& [code, n] : symbols(*s)) all[code] += n;
    for (const std::string& w : words(*s))
      for (const doc::BuildUp& b : doc::buildUps(m.document()).list) EXPECT_FALSE(has(w, b.layers)) << w;
    const auto w = words(*s);
    EXPECT_TRUE(std::any_of(w.begin(), w.end(), [](const std::string& t) { return has(t, "CH="); })) << name;
    EXPECT_TRUE(std::any_of(w.begin(), w.end(), [](const std::string& t) { return has(t, "軒の高さ"); })) << name;
    // What the model does not have is neither drawn nor written.
    for (const char* none : {"棟換気", "鼻隠し", "水切り", "雨樋"})
      EXPECT_TRUE(std::none_of(w.begin(), w.end(), [&](const std::string& t) { return has(t, none); })) << none;
  }
  for (const char* code : {"R1", "W1", "W2", "FS1", "FF1", "C1", "C2"}) EXPECT_GE(all[code], 1) << code;
  // The plans mark the cuts with the details' sheets.
  const draw::Sheet* plan = sheet(work, "1FL 平面図");
  ASSERT_TRUE(plan);
  for (std::size_t k = 0; k < work.names.size(); ++k)
    if (has(work.names[k], "断面詳細図")) {
      const auto w = words(*plan);
      EXPECT_TRUE(std::any_of(w.begin(), w.end(), [&](const std::string& t) { return has(t, work.numbers[k]); })) << work.numbers[k];
    }
  // With the same cache, after the construction set: the others as made alone; and the construction set again after them.
  EXPECT_EQ(whole(set("all")), before);
  EXPECT_EQ(whole(set("submit")), submitted);
  EXPECT_EQ(whole(set("keep")), kept);
  EXPECT_EQ(whole(set("construction")), whole(work));
}

TEST_F(WorkDraw, AOneStoreyHouseWithASlopedCeiling) {
  oneStorey();
  const auto work = set("construction");
  int ceilings = 0, roofs = 0;
  for (const char* name : {"A-A 断面詳細図", "B-B 断面詳細図"}) {
    const draw::Sheet* s = sheet(work, name);
    ASSERT_TRUE(s) << name;
    EXPECT_EQ(s->scale, 50.0);
    EXPECT_FALSE(s->overflows);
    ceilings += count(*s, "C1"), roofs += count(*s, "R1");
  }
  EXPECT_EQ(ceilings, 2);
  EXPECT_EQ(roofs, 2);
}

// A leader's point is on the part it names: within the wall, on the ceiling's height.
TEST_F(WorkDraw, TheLeadersPointAtTheirParts) {
  twoStoreys(8 * M, 6 * M, 5 * M);
  auto spec = draw::sectionView(gp_Pnt(4 * M, 2 * M, 0), gp_Dir(0, -1, 0));
  spec.title = "A-A 断面図";
  spec.heightDims = true;
  spec.paperScale = 50;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view);
  const auto marks = doc::sectionDetailMarks(m.document(), *view);
  const auto codes = doc::buildUps(m.document());
  std::map<std::string, std::string> part;
  for (const auto& b : codes.list) part[b.code] = b.part;
  int walls = 0, ceilings = 0;
  for (const auto& mark : marks) {
    const double x = mark.at.X() + 4 * M, z = mark.at.Y();
    if (part[mark.text] == "外壁") {
      ++walls;
      EXPECT_TRUE(std::abs(x) < 250 || std::abs(x - 5 * M) < 250 || std::abs(x - 8 * M) < 250) << mark.text << " " << x << " " << z;
    }
    if (part[mark.text] == "天井") {
      ++ceilings;
      EXPECT_TRUE(std::abs(z - 2400) < 1 || std::abs(z - 5300) < 1) << mark.text << " " << z;
    }
  }
  EXPECT_EQ(walls, 4);     // two storeys, both sides of each
  EXPECT_EQ(ceilings, 3);  // each room's
}

// The key plans have the 建具表's own marks, each opening once, on its own storey's plan; a storey's plan per 平面図.
TEST_F(WorkDraw, TheJoineryKeyPlansHaveTheSchedulesMarks) {
  twoStoreys(8 * M, 6 * M, 5 * M);
  opening({7 * M, 0, 1450}, -1, 700, 900, 1000, "projected");
  const auto rows = doc::openingSchedule(m.document()).rows;
  ASSERT_EQ(rows.size(), 4u);
  const auto work = set("construction");
  const draw::Sheet *first = sheet(work, "1FL 建具キープラン"), *second = sheet(work, "2FL 建具キープラン");
  ASSERT_TRUE(first);
  ASSERT_TRUE(second);
  std::map<std::string, int> below, above;
  for (const auto& r : rows) {
    EXPECT_FALSE(r.mark.empty());
    ++(r.center.Z() < 2900 ? below : above)[r.mark];
  }
  for (const auto& r : rows) {
    EXPECT_EQ(count(*first, r.mark), below[r.mark]) << r.mark;
    EXPECT_EQ(count(*second, r.mark), above[r.mark]) << r.mark;
  }
  EXPECT_FALSE(first->overflows);
  EXPECT_EQ(first->scale, second->scale);
  EXPECT_EQ(count(*first, "台所"), 1);
  // A 防火設備 says so in the 建具表: its 「防」 box is not left empty here.
  ok("set_opening_fire_equipment", {{"host", rows[0].host}, {"openings", {rows[0].openingId}}, {"spec", "防火設備"}, {"source", "架空の資料"}});
  const auto fire = set("construction");
  for (const char* name : {"1FL 建具キープラン", "2FL 建具キープラン"}) {
    const draw::Sheet* s = sheet(fire, name);
    ASSERT_TRUE(s);
    for (const auto& i : s->items)
      if (i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() == 4)
        EXPECT_FALSE(std::abs(std::abs(i.points[2].X() - i.points[0].X()) - 3.2 * s->scale) < 1 &&
                     std::abs(std::abs(i.points[2].Y() - i.points[0].Y()) - 3.2 * s->scale) < 1) << name;
  }
  // Before the 建具表; a mark given by hand comes through as it is.
  const auto at = [&](const doc::DrawingSet& s, const std::string& part) {
    return std::find_if(s.names.begin(), s.names.end(), [&](const std::string& n) { return has(n, part); }) - s.names.begin();
  };
  EXPECT_LT(at(work, "建具キープラン"), at(work, "建具表"));
  ok("set_opening_mark", {{"host", rows[0].host}, {"openings", {rows[0].openingId}}, {"mark", "特1"}});
  const auto again = set("construction");
  EXPECT_EQ(count(*sheet(again, "1FL 建具キープラン"), "特1") + count(*sheet(again, "2FL 建具キープラン"), "特1"), 1);
  // Not in the others, whichever is made first.
  for (const char* purpose : {"all", "submit", "keep"})
    for (const std::string& n : set(purpose).names) EXPECT_FALSE(has(n, "建具キープラン") || has(n, "断面詳細図")) << purpose << " " << n;
}

// Lane workfix1 (例題H の「納戸」): four doors round a passage at 1:100, where no place is 1.5 mm from everything: the marks
// still keep off the rooms' names and each other.
TEST_F(WorkDraw, TheKeyPlansMarksKeepOffTheRoomsNames) {
  levels(false);
  walls(8 * M, 18 * M, 0, 2700);
  const auto wall = [&](json points) { ok("create_wall", {{"points", points}, {"type", "interior_board"}, {"base", 0}, {"height", 2700}}); };
  wall({{4 * M, 0}, {4 * M, 9 * M}});
  wall({{0, 4 * M}, {4 * M, 4 * M}});
  wall({{0, 6 * M}, {3 * M, 6 * M}});
  wall({{0, 7 * M}, {3 * M, 7 * M}});
  wall({{3 * M, 4 * M}, {3 * M, 7 * M}});
  wall({{4 * M, 4 * M}, {7 * M, 4 * M}, {7 * M, 6 * M}, {4 * M, 6 * M}});
  const char* names[] = {"納戸", "物入", "洗面脱衣室"};
  room(1.5 * M, 5 * M, 0, names[0], "ビニルクロス");
  room(1.5 * M, 6.5 * M, 0, names[1], "ビニルクロス");
  room(5.5 * M, 4.5 * M, 0, names[2], "ビニルクロス");
  for (const auto& [x, y] : {std::pair{4 * M, 4.5 * M}, std::pair{3 * M, 6.5 * M}, std::pair{3 * M, 4.5 * M}, std::pair{3.5 * M, 4 * M}})
    ok("place_openings", {{"at", {x, y, 1000}}, {"width", 700}, {"height", 2000}, {"sill", 0}});
  for (const auto& r : doc::openingSchedule(m.document()).rows) ok("set_opening_fittings", {{"host", r.host}, {"fitting", {{"type", "swing_single"}}}});
  const auto work = set("construction");
  const draw::Sheet* s = sheet(work, "建具キープラン");
  if (!s) s = sheet(work, "1FL 建具キープラン");
  ASSERT_TRUE(s);
  int rings = 0;
  for (const auto& ring : s->items) {
    if (ring.kind != draw::Item::Kind::Polyline || !ring.closed || ring.points.size() != 34) continue;
    ++rings;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const auto& p : ring.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    for (const auto& word : s->items)
      for (const char* name : names)
        if (word.kind == draw::Item::Kind::Text && word.text == name) {
          const double w = std::string(name).size() / 3 * word.height * s->scale / 2, h = word.height * s->scale / 2, g = 0.9 * s->scale;
          const gp_Pnt2d c = word.points[0];
          EXPECT_FALSE(x0 < c.X() + w + g && x1 > c.X() - w - g && y0 < c.Y() + h + g && y1 > c.Y() - h - g) << name;
        }
  }
  EXPECT_EQ(rings, 4);
  EXPECT_EQ(s->scale, 100);
  for (const char* name : names) EXPECT_EQ(count(*s, name), 1) << name;
}

// The site stays on the 配置図: a road beside the house takes no room on the details, and stays on the other sets' 断面図.
TEST_F(WorkDraw, TheSiteIsNotOnTheDetails) {
  twoStoreys(8 * M, 6 * M, 5 * M);
  const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {10500, -3000, 0}, {10500, 9000, 0}, {-3000, 9000, 0}}}}).at("id");
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  const auto all = set("all"), work = set("construction");
  const draw::Sheet *was = sheet(all, "A-A 断面図"), *now = sheet(work, "A-A 断面詳細図");
  ASSERT_TRUE(was);
  ASSERT_TRUE(now);
  EXPECT_GE(count(*was, "敷地境界線"), 1);
  EXPECT_EQ(count(*now, "敷地境界線"), 0);
}

// A long building: 1:60 on the set's paper, or a larger paper; never past the frame, never smaller than 1:60.
TEST_F(WorkDraw, ALongBuildingStaysOnItsPaper) {
  twoStoreys(17 * M, 6 * M, 17 * M);
  const auto work = set("construction");
  const draw::Sheet* s = sheet(work, "A-A 断面詳細図");
  ASSERT_TRUE(s);
  EXPECT_TRUE(s->scale == 60.0 || s->paper != "A3") << s->scale << " " << s->paper;
  EXPECT_FALSE(s->overflows);
}
