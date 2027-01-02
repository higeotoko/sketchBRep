// docs/lanes/kanabakari.md (A6-6): the 矩計図 of the drawing set, from the model: where it is cut, its heights, the
// parts' layers and finishes; chosen by the person (set_detail_drawings) and kept with the project.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using sbr::draw::Item;

namespace {

// A two-storey house 7280 x 5460: GL 0, 1FL 500, 2FL 3300, the walls' tops (the eaves) at 5900; outer walls of 窯業系
// サイディング, a gable roof (4 寸, eaves 600) with its ridge east-west, a window in the south wall of each storey, a
// partition on the first floor at x = 3640, rooms 居間 (1F, west) and 寝室 (2F) with finishes and ceilings.
struct Kanabakari : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string south1, east1, north1, west1, south2, living, bedroom, roof;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // The wall of `ids` whose middle in plan is nearest (x, y): a typed wall's ids are not in the order it was drawn.
  std::string wallAt(const json& ids, double x, double y) {
    std::string best;
    double nearest = 1e300;
    for (const auto& id : ids) {
      const auto* o = modeler.document().find(id.get<std::string>());
      if (!o) continue;
      double x0, y0, z0, x1, y1, z1;
      modeler.document().worldBounds(*o).Get(x0, y0, z0, x1, y1, z1);
      const double d = std::hypot((x0 + x1) / 2 - x, (y0 + y1) / 2 - y);
      if (d < nearest) {
        nearest = d;
        best = id.get<std::string>();
      }
    }
    return best;
  }
  void SetUp() override {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3300}}}}});
    const json outline = {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}};
    const json w1 = ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"height", 2800}, {"base", 500}})["ids"];
    south1 = wallAt(w1, 3640, 0);
    east1 = wallAt(w1, 7280, 2730);
    north1 = wallAt(w1, 3640, 5460);
    west1 = wallAt(w1, 0, 2730);
    const json w2 = ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"height", 2600}, {"base", 3300}})["ids"];
    south2 = wallAt(w2, 3640, 0);
    ok("create_wall", {{"points", {{3640, 0}, {3640, 5460}}}, {"type", "interior_board"}, {"height", 2800}, {"base", 500}});
    ok("place_openings", {{"host", south1}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 1950}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    ok("place_openings", {{"host", south2}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 4750}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    const json plan = {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}};
    const std::string floor1 = ok("create_slab", {{"outline", plan}, {"top", 500}, {"thickness", 150}})["id"];
    const std::string floor2 = ok("create_slab", {{"outline", plan}, {"top", 3300}, {"thickness", 250}})["id"];
    ok("define_type", {{"name", "F2"}, {"part", "floor"},
                       {"layers", {{{"name", "フローリング"}, {"thickness", 12}}, {{"name", "構造用合板"}, {"thickness", 24}},
                                   {{"name", "床梁・ふところ"}, {"thickness", 214}}}}});
    ok("set_type_name", {{"ids", {floor2}}, {"name", "F2"}});
    roof = ok("create_roof", {{"outline", plan}, {"kind", "gable"}, {"height", 5900}, {"pitch", 4}, {"eave", 600}})["id"];
    living = ok("create_room", {{"at", {1800, 2700}}, {"base", 500}, {"name", "居間"}})["id"];
    bedroom = ok("create_room", {{"at", {1800, 2700}}, {"base", 3300}, {"name", "寝室"}})["id"];
    ok("set_room_finish", {{"id", living}, {"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}});
    ok("set_room_finish", {{"id", bedroom}, {"ceiling_height", 2350}});
    ok("make_ceilings", {{"rooms", {living, bedroom}}});
    (void)floor1;
  }
  static bool hasDimension(const sbr::draw::View& view, const std::string& text) {
    return std::any_of(view.dimensions.begin(), view.dimensions.end(), [&](const auto& d) { return d.text == text; });
  }
  static bool hasWords(const sbr::draw::View& view, const std::string& text) {
    return std::any_of(view.items.begin(), view.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && i.text == text; });
  }
  static const std::vector<std::string>* row(const sbr::draw::Table& t, const std::string& first) {
    for (const auto& r : t.rows)
      if (!r.empty() && r[0] == first) return &r;
    return nullptr;
  }
  // For looking at a sheet while working on the drawing: SBR_KANABAKARI_DUMP=<folder> writes it as JSON.
  static void dump(const sbr::draw::Sheet& sheet, const std::string& name) {
    const char* folder = std::getenv("SBR_KANABAKARI_DUMP");
    if (!folder || !*folder) return;
    json items = json::array();
    for (const Item& i : sheet.items) {
      json points = json::array();
      for (const auto& p : i.points) points.push_back({p.X(), p.Y()});
      items.push_back({{"kind", static_cast<int>(i.kind)}, {"pen", static_cast<int>(i.pen)}, {"points", points}, {"closed", i.closed},
                       {"text", i.text}, {"height", i.height}, {"angle", i.angle}, {"h", i.hAlign}, {"v", i.vAlign},
                       {"centre", {i.centre.X(), i.centre.Y()}}, {"radius", i.radius}, {"start", i.start}, {"sweep", i.sweep}});
    }
    std::ofstream(std::filesystem::u8path(std::string(folder)) / (name + ".json"), std::ios::binary)
        << json{{"scale", sheet.scale}, {"width", sheet.paperWidth}, {"height", sheet.paperHeight}, {"items", items}}.dump();
  }
};

// Lane houses2: over an insulated ceiling: its words and its band are on the 矩計図, and the roof is not said to want insulation.
// The upper storey's floor is none of the envelope's: 「床・屋根の断熱」 does not ask for it.
TEST_F(Kanabakari, CeilingInsulationIsDrawn) {
  json ids = json::array();
  for (const auto& o : modeler.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "ceiling" && o.attributes.at("room") == bedroom) ids.push_back(o.id);
  ASSERT_EQ(ids.size(), 1u);
  ok("set_insulation", {{"ids", ids}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 155}, {"conductivity", 0.038}, {"position", "ceiling"}, {"placement", "fill"}, {"source", "試し"}});
  const auto set = sbr::doc::drawingSet(modeler.document(), sbr::doc::DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  bool ceiling = false, roofSaid = false, wanted = false, band = false;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i].rfind("矩計図", 0) == 0)
      for (const Item& item : set->sheets[i].items) {
        ceiling = ceiling || item.text.find("高性能グラスウール 16K 155") != std::string::npos;  // lane plainelev1: in the ceiling's list
        roofSaid = roofSaid || item.text.find("断熱は天井") != std::string::npos;
        wanted = wanted || (item.text.rfind("屋根：", 0) == 0 && item.text.find("未入力") != std::string::npos);
        if (item.kind == Item::Kind::Polyline && item.closed && item.points.size() == 4)
          band = band || std::abs(std::abs(item.points[0].Y() - item.points[2].Y()) - 155.0) < 0.5;
      }
  EXPECT_TRUE(ceiling);
  EXPECT_TRUE(roofSaid);
  EXPECT_FALSE(wanted);
  EXPECT_TRUE(band);
}

// codereview2 #22 (tested by codereview3): the finish written for the ceiling of a room under a void is the void's.
TEST_F(Kanabakari, UnderAVoidTheCeilingsFinishIsTheVoids) {
  ok("rename", {{"id", bedroom}, {"name", "吹抜け"}});
  ok("set_room_finish", {{"id", bedroom}, {"ceiling", "杉羽目板 架空"}});
  const auto set = sbr::doc::drawingSet(modeler.document(), sbr::doc::DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  bool said = false;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i].rfind("矩計図", 0) == 0)
      for (const Item& item : set->sheets[i].items) said = said || item.text.find("天井：杉羽目板 架空") != std::string::npos;
  EXPECT_TRUE(said);
}

// Lane houses2: under a void the 1st storey has no ceiling and the 2nd no floor on the 矩計図: the room goes up to the void's ceiling.
TEST_F(Kanabakari, UnderAVoidTheRoomGoesUpToItsCeiling) {
  ok("rename", {{"id", bedroom}, {"name", "吹抜け"}});
  const auto set = sbr::doc::drawingSet(modeler.document(), sbr::doc::DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  bool named = false, floorSaid = false;
  bool voids = false, rooms = false;  // lane reviewfix1 (review10 §2 の 8): the void's height is not called the room's 天井高
  int sheets = 0;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i].rfind("矩計図", 0) == 0) {
      ++sheets;
      for (const Item& item : set->sheets[i].items) {
        named = named || item.text.find("居間（上は吹抜け）") != std::string::npos;
        floorSaid = floorSaid || item.text.find("床（2FL）") != std::string::npos;
        voids = voids || item.text.rfind("吹抜けの天井まで ", 0) == 0;
        rooms = rooms || item.text.find("仕上げ表の天井高 2,400") != std::string::npos;
      }
    }
  EXPECT_GE(sheets, 1);
  EXPECT_TRUE(named);
  EXPECT_TRUE(voids);
  EXPECT_TRUE(rooms);
  EXPECT_FALSE(floorSaid);
  // 仕上げ表: no floor there, so nothing asked for under it
  const auto finishes = sbr::doc::scheduleTable(modeler.document(), 3);
  bool row = false;
  for (const auto& r : finishes.rows)
    if (!r.empty() && r[0] == "吹抜け")
      for (std::size_t c = 0; c < finishes.headers.size() && c < r.size(); ++c)
        if (finishes.headers[c] == "床" || finishes.headers[c] == "床の下地" || finishes.headers[c] == "巾木") {
          row = true;
          EXPECT_EQ(r[c].rfind("―", 0), 0u) << finishes.headers[c] << " " << r[c];
        }
  EXPECT_TRUE(row);
}

TEST_F(Kanabakari, AnUpperFloorIsNotAskedForInsulation) {
  for (const auto& row : sbr::doc::permitEnergyChecks(modeler.document()))
    if (row.item == "床・屋根の断熱") {
      EXPECT_NE(row.details.find("床・屋根 2 のうち"), std::string::npos) << row.details;  // the ground floor and the roof
      EXPECT_NE(row.details.find("外皮でない床・屋根 1"), std::string::npos) << row.details;
      return;
    }
  ADD_FAILURE() << "no row";
}


// With nothing asked, one 矩計図 through the south wall of the first floor (two storeys, under the eaves, a window, the
// south), cut through its window; the heights, the ceiling heights, the window's sill and head, the eaves and the pitch
// are the model's.
TEST_F(Kanabakari, DrawnFromTheModelThroughTheWallTheProgramPicks) {
  const auto cuts = sbr::doc::kanabakariCuts(modeler.document());
  ASSERT_EQ(cuts.size(), 1u);
  EXPECT_EQ(cuts[0].wall, south1);
  EXPECT_FALSE(cuts[0].chosen);
  EXPECT_TRUE(cuts[0].throughWindow);
  EXPECT_NEAR(cuts[0].point.X(), 1820, 1.0);
  EXPECT_NEAR(cuts[0].outward.Y(), -1.0, 1e-9);

  const auto drawings = sbr::doc::kanabakariDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 1u);
  const auto& d = drawings[0];
  EXPECT_EQ(d.name, "矩計図");
  EXPECT_TRUE(d.view.notes.empty());
  ASSERT_TRUE(d.view.spec.window);
  EXPECT_EQ(d.scale, 30.0);  // lane ownerans1: a 矩計図 is 1:30 (its table on a sheet of its own when they do not fit)
  // The chain from the ground: GL to 1FL 500, the storey 2800, 2FL to the eaves 2600; the eaves 5900 over the ground.
  EXPECT_TRUE(hasDimension(d.view, "500"));
  EXPECT_TRUE(hasDimension(d.view, "2,800"));
  EXPECT_TRUE(hasDimension(d.view, "2,600"));
  EXPECT_TRUE(hasDimension(d.view, "軒高 5,900"));
  const auto info = modeler.roofInfo(roof);
  ASSERT_TRUE(info);
  char highest[64];
  std::snprintf(highest, sizeof highest, "%.0f", info->ridgeHeight);
  std::string grouped = highest;
  grouped.insert(grouped.size() - 3, ",");
  EXPECT_TRUE(hasDimension(d.view, "最高の高さ " + grouped)) << grouped;
  // Inside: the rooms' names, their ceiling heights, the window's sill and head of each storey.
  EXPECT_TRUE(hasWords(d.view, "居間"));
  EXPECT_TRUE(hasWords(d.view, "寝室"));
  EXPECT_TRUE(hasDimension(d.view, "CH=2,400"));
  EXPECT_TRUE(hasDimension(d.view, "CH=2,350"));
  EXPECT_EQ(std::count_if(d.view.dimensions.begin(), d.view.dimensions.end(), [](const auto& m) { return m.text == "腰高 900"; }), 2);
  // lane drawlabels (docs/453 D-20): the window's own height is its 窓高; 内法高 is floor to head (900 + 1,100)
  EXPECT_EQ(std::count_if(d.view.dimensions.begin(), d.view.dimensions.end(), [](const auto& m) { return m.text == "窓高 1,100"; }), 2);
  EXPECT_EQ(std::count_if(d.view.dimensions.begin(), d.view.dimensions.end(), [](const auto& m) { return m.text == "内法高 2,000"; }), 2);
  EXPECT_TRUE(hasWords(d.view, "屋根勾配 4/10"));
  // The eaves: 600 from the outline (the walls' line). Lane drawfix2 (docs/453 D-11): taken from that line, as the
  // elevations give it (it was from the wall's outer face, less the wall's half outside it).
  // (the one level dimension of the drawing; its figure alone, its name is in the table)
  const auto overhang = std::find_if(d.view.dimensions.begin(), d.view.dimensions.end(),
                                     [](const auto& m) { return std::abs(m.a.Y() - m.b.Y()) < 1e-6 && std::abs(m.a.X() - m.b.X()) > 1.0; });
  ASSERT_NE(overhang, d.view.dimensions.end());
  EXPECT_NEAR(std::abs(overhang->a.X() - overhang->b.X()), std::stod(overhang->text), 0.6);
  ASSERT_NE(row(d.table, "軒の出"), nullptr);
  EXPECT_EQ((*row(d.table, "軒の出"))[1], overhang->text);
  EXPECT_NEAR(std::abs(overhang->a.X() - overhang->b.X()), 600.0, 0.5);
  // The level marks: the model's levels and the eaves.
  const auto level = [&](const std::string& name) {
    return std::any_of(d.view.levels.begin(), d.view.levels.end(), [&](const auto& l) { return l.name.find(name) != std::string::npos; });
  };
  EXPECT_TRUE(level("GL"));
  EXPECT_TRUE(level("1FL"));
  EXPECT_TRUE(level("2FL"));
  EXPECT_TRUE(level("軒高"));
  // Everything drawn lies in the strip: from past the eaves' edge to 1.8 m inside the wall.
  const auto& w = *d.view.spec.window;
  // (Lane plainelev1: the lists of the layers and their leaders are beside it.)
  for (const Item& i : d.view.items)
    for (const auto& p : i.points) {
      if (i.pen == sbr::draw::Pen::Text) continue;
      EXPECT_GE(p.X(), w[0] - 1e-6);
      EXPECT_LE(p.X(), w[2] + 1e-6);
    }
  EXPECT_GT(w[2] - w[0], 1800.0 + 600.0);
  EXPECT_LT(w[2] - w[0], 1800.0 + 2500.0);

  // The table: the roof, the walls of both storeys (alike: said once), the floors with their layers, the finishes.
  const auto& t = d.table;
  EXPECT_NE(row(t, "屋根"), nullptr);
  ASSERT_NE(row(t, "屋根勾配"), nullptr);
  EXPECT_EQ((*row(t, "屋根勾配"))[1], "4/10");
  ASSERT_NE(row(t, "外壁（2FL）"), nullptr);
  EXPECT_EQ((*row(t, "外壁（2FL）"))[1], "種類：外壁 窯業系サイディング（通気）");
  ASSERT_NE(row(t, "外壁（1FL）"), nullptr);
  EXPECT_EQ((*row(t, "外壁（1FL）"))[1], "上の階の外壁と同じ");
  ASSERT_NE(row(t, "床（2FL）"), nullptr);
  EXPECT_EQ((*row(t, "床（2FL）"))[1], "種類：F2");
  EXPECT_TRUE(std::any_of(t.rows.begin(), t.rows.end(), [](const auto& r) { return r[1] == "フローリング" && r[2] == "12"; }));
  ASSERT_NE(row(t, "床（1FL）"), nullptr);
  EXPECT_NE((*row(t, "床（1FL）"))[1].find("構成 未入力（厚さ 150）"), std::string::npos);  // lane drawlabels (D-20), structdraw (C-5)
  ASSERT_NE(row(t, "仕上げ（居間・1FL）"), nullptr);
  const auto living = static_cast<std::size_t>(row(t, "仕上げ（居間・1FL）") - t.rows.data());
  ASSERT_LT(living + 2, t.rows.size());
  EXPECT_EQ(t.rows[living][1], "床：フローリング");
  EXPECT_EQ(t.rows[living][3], "天井高 2,400");
  EXPECT_EQ(t.rows[living + 1][1], "壁：ビニルクロス");
  EXPECT_EQ(t.rows[living + 2][1], "天井：ビニルクロス");
  ASSERT_NE(row(t, "仕上げ（寝室・2FL）"), nullptr);
  EXPECT_EQ((*row(t, "仕上げ（寝室・2FL）"))[1], "床：未入力");
  EXPECT_EQ((*row(t, "仕上げ（寝室・2FL）"))[3], "天井高 2,350");
  EXPECT_EQ(row(t, "基礎"), nullptr);  // no foundation in the model: not written
}

// base502 (例題K): the view sees 300 mm behind its cut; a window past that, with a sill of its own, stood in the air in the window cut.
TEST_F(Kanabakari, AWindowPastTheDepthSeenIsNotDrawn) {
  ok("place_openings", {{"host", south2}, {"face_normal", {0, -1, 0}}, {"at", {500, 0, 4950}}, {"sill", 1300}, {"width", 600}, {"height", 700}});
  ok("set_opening_fittings", {{"host", south2}, {"fitting", {{"type", "sliding_double"}}}});
  const auto drawings = sbr::doc::kanabakariDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 1u);
  const auto& view = drawings[0].view;
  EXPECT_NEAR(drawings[0].cut.point.X(), 1820, 1.0);
  const double sill = 4600.0 - view.spec.frame.Location().Z();
  int cutLines = 0;
  for (const Item& i : view.items) {
    if (i.points.size() != 2) continue;
    const double y = i.points[0].Y();
    if (i.pen == sbr::draw::Pen::Cut) ++cutLines;
    // Its sill (4600), level: no line of the building is there.
    if (i.pen == sbr::draw::Pen::Visible && std::abs(i.points[1].Y() - y) < 0.5) EXPECT_GT(std::abs(y - sill), 1.0);
  }
  EXPECT_GT(cutLines, 10);
}

// In the drawing set: after the elevations, on A3 at its own scale, with nothing on the sheet in the way of anything.
TEST_F(Kanabakari, InTheDrawingSetAfterTheElevations) {
  const auto set = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(set) << set.error();
  const auto at = std::find(set->names.begin(), set->names.end(), std::string("矩計図"));
  ASSERT_NE(at, set->names.end());
  const std::size_t i = static_cast<std::size_t>(at - set->names.begin());
  ASSERT_GT(i, 0u);
  EXPECT_NE(set->names[i - 1].find("西立面図"), std::string::npos) << set->names[i - 1];  // lane look3: or with the north one
  const auto& sheet = set->sheets[i];
  dump(sheet, "kanabakari");
  // lane ownerans1 (the owner: 「慣習に則って」): always 1:30; its table on the next sheet when they do not fit together,
  // and a drawing that does not fit the set's A3 by itself on the next larger paper (never made smaller)
  EXPECT_TRUE(sheet.paper == "A3" || sheet.paper == "A2") << sheet.paper;
  EXPECT_FALSE(sheet.overflows);
  EXPECT_EQ(sheet.scale, 30.0) << sheet.scale;
  if (sheet.paper != "A3") {
    bool told = false;
    for (const auto& aside : sheet.asideNotes) told |= aside.find("1:30 のまま") != std::string::npos;  // lane plainelev1: by check_drawing_set
    EXPECT_TRUE(told) << "the larger paper is told";
  }
  ASSERT_LT(i + 1, set->names.size());
  EXPECT_NE(set->names[i + 1].find("各部の構成・仕上げ"), std::string::npos) << set->names[i + 1];
  for (const auto& f : sbr::draw::checkSheet(sheet)) ADD_FAILURE() << f.kind << " " << f.text << " / " << f.other;
  // The 矩計図 the program picks is not marked on the plans (they stay as they were).
  for (std::size_t k = 0; k < set->names.size(); ++k)
    if (set->names[k].find("平面図") != std::string::npos)
      for (const Item& item : set->sheets[k].items) EXPECT_FALSE(item.kind == Item::Kind::Text && item.text == "矩計図") << set->names[k];
  // The list names it with its scale.
  bool listed = false;
  for (const Item& item : set->sheets[1].items) listed = listed || (item.kind == Item::Kind::Text && item.text == "矩計図");
  EXPECT_TRUE(listed);
}

// The person names the walls: one 矩計図 each, in that order; off: none; kept with the project and undone in one step.
TEST_F(Kanabakari, TheWallsAskedForAreKeptWithTheProject) {
  const json report = ok("detail_drawings");
  EXPECT_TRUE(report["kanabakari"]["enabled"].get<bool>());
  EXPECT_TRUE(report["kanabakari"]["walls"].empty());
  ASSERT_FALSE(report["kanabakari"]["candidates"].empty());
  EXPECT_EQ(report["kanabakari"]["candidates"][0]["id"], south1);
  // Only outer walls are offered: the four of each storey, not the partition.
  EXPECT_EQ(report["kanabakari"]["candidates"].size(), 8u);

  const json set = ok("set_detail_drawings", {{"kanabakari_walls", {east1, north1}}});
  ASSERT_EQ(set["kanabakari"]["cuts"].size(), 2u);
  EXPECT_EQ(set["kanabakari"]["cuts"][0]["wall"], east1);
  EXPECT_TRUE(set["kanabakari"]["cuts"][0]["chosen"].get<bool>());
  // The east wall: a gable wall without a window, nothing in its way: cut at the middle of its own line (which stops at the corners).
  EXPECT_NEAR(set["kanabakari"]["cuts"][0]["point"][1].get<double>(), 2730, 120.0);
  EXPECT_NEAR(set["kanabakari"]["cuts"][0]["outward"][0].get<double>(), 1.0, 1e-9);
  auto drawings = sbr::doc::kanabakariDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 2u);
  EXPECT_EQ(drawings[0].name, "矩計図 1");
  EXPECT_EQ(drawings[1].name, "矩計図 2");
  // At the gable the roof does not slope along the cut: no pitch on the drawing, said in the table.
  EXPECT_FALSE(hasWords(drawings[0].view, "屋根勾配 4/10"));
  ASSERT_NE(row(drawings[0].table, "屋根勾配"), nullptr);
  EXPECT_NE((*row(drawings[0].table, "屋根勾配"))[3].find("妻側"), std::string::npos);
  // The north wall has no window: cut clear of the partition at x = 3640 (not at its middle).
  EXPECT_GT(std::abs(set["kanabakari"]["cuts"][1]["point"][0].get<double>() - 3640.0), 300.0);

  // Where they are cut is on the plans of the storeys they go through: the name of each once, nothing in its way.
  {
    const auto sheets = sbr::doc::drawingSet(modeler.document(), {});
    ASSERT_TRUE(sheets) << sheets.error();
    for (const char* plan : {"1FL 平面図", "2FL 平面図"}) {
      const auto p = std::find(sheets->names.begin(), sheets->names.end(), std::string(plan));
      ASSERT_NE(p, sheets->names.end()) << plan;
      const auto& sheet = sheets->sheets[static_cast<std::size_t>(p - sheets->names.begin())];
      dump(sheet, std::string("kanabakari_plan_") + plan[0]);
      for (const char* name : {"矩計図 1", "矩計図 2"})
        EXPECT_EQ(std::count_if(sheet.items.begin(), sheet.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && i.text == name; }), 1)
            << plan << " " << name;
      for (const auto& f : sbr::draw::checkSheet(sheet)) ADD_FAILURE() << plan << ": " << f.kind << " " << f.text << " / " << f.other;
    }
  }

  // Saved and read again.
  const std::string file = (std::filesystem::path(::testing::TempDir()) / "kanabakari_walls.sbr").u8string();
  ASSERT_TRUE(modeler.save(file));
  sbr::doc::Modeler again;
  ASSERT_TRUE(again.load(file));
  EXPECT_EQ(sbr::doc::detailDrawingsOf(again.document()).kanabakariWalls, (std::vector<std::string>{east1, north1}));

  // Off: none in the set; the walls asked for stay for when it is on again.
  ok("set_detail_drawings", {{"kanabakari", false}});
  EXPECT_TRUE(sbr::doc::kanabakariDrawings(modeler.document()).empty());
  const auto without = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(without);
  EXPECT_EQ(std::count_if(without->names.begin(), without->names.end(), [](const std::string& n) { return n.rfind("矩計図", 0) == 0; }), 0);
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(sbr::doc::kanabakariDrawings(modeler.document()).size(), 2u);
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(sbr::doc::kanabakariDrawings(modeler.document()).size(), 1u);
  EXPECT_TRUE(sbr::doc::detailDrawingsOf(modeler.document()).kanabakariWalls.empty());

  // Refused, nothing changed: not a wall, a wall twice.
  EXPECT_FALSE(call("set_detail_drawings", {{"kanabakari_walls", {roof}}})["ok"].get<bool>());
  EXPECT_FALSE(call("set_detail_drawings", {{"kanabakari_walls", {east1, east1}}})["ok"].get<bool>());
  EXPECT_FALSE(call("set_detail_drawings", {{"kanabakari_walls", {"none"}}})["ok"].get<bool>());
  EXPECT_TRUE(sbr::doc::detailDrawingsOf(modeler.document()).kanabakariWalls.empty());

  // A wall asked for and then deleted: its 矩計図 is gone, the others stay.
  ok("set_detail_drawings", {{"kanabakari_walls", {east1, north1}}});
  ok("delete", {{"ids", {east1}}});
  drawings = sbr::doc::kanabakariDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 1u);
  EXPECT_EQ(drawings[0].cut.wall, north1);
}

// What the model does not have is not drawn or is 未入力: no ground level, no roof, no rooms, walls without layers.
TEST(KanabakariBare, WithoutGroundRoofOrRooms) {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  };
  EXPECT_TRUE(sbr::doc::kanabakariDrawings(modeler.document()).empty());  // an empty model: none
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 150}, {"height", 2700}});
  const auto drawings = sbr::doc::kanabakariDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 1u);
  const auto& d = drawings[0];
  for (const auto& m : d.view.dimensions) {
    EXPECT_EQ(m.text.find("軒高"), std::string::npos) << m.text;
    EXPECT_EQ(m.text.find("最高の高さ"), std::string::npos) << m.text;
    EXPECT_EQ(m.text.find("CH="), std::string::npos) << m.text;
  }
  bool noRoof = false, noLayers = false;
  for (const auto& r : d.table.rows) {
    noRoof = noRoof || (r[0] == "屋根" && r[1] == "この断面に屋根がありません");
    noLayers = noLayers || (r[0] == "外壁" && r[1].find("構成 未入力") != std::string::npos);  // lane drawlabels (D-20), structdraw (C-5)
  }
  EXPECT_TRUE(noRoof);
  EXPECT_TRUE(noLayers);
  bool said = false;
  for (const auto& n : d.table.notes) said = said || n.find("地盤面からの高さ（軒高・最高の高さ）は書いていません") != std::string::npos;
  EXPECT_TRUE(said);
}

}  // namespace

// smallfix5: two windows in a row as near the wall's middle as each other: the cut goes through the same one whether
// the walls are butted or mitred (create_wall mitres by default now; the golden's house turned from 居間 to 洋室 when
// the tie was broken by how the ends were joined).
TEST(KanabakariTie, TheSameWindowWhetherTheCornersAreButtedOrMitred) {
  std::vector<double> xs;  // the cut, from the window's centre (the windows sit apart in the two: set out along the wall)
  for (const bool mitre : {false, true}) {
    sbr::doc::Modeler modeler;
    CommandApi api{modeler};
    const auto ok = [&](const std::string& command, json args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
      return r.value("result", json());
    };
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
    const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200},
                                          {"height", 3000}, {"mitre", mitre}})["ids"];
    ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}, {"mitre", mitre}});
    ok("place_openings", {{"host", walls[0]}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
    const auto cuts = sbr::doc::kanabakariCuts(modeler.document());
    ASSERT_EQ(cuts.size(), 1u) << mitre;
    EXPECT_TRUE(cuts[0].throughWindow) << mitre;
    xs.push_back(cuts[0].point.X());
  }
  ASSERT_EQ(xs.size(), 2u);
  EXPECT_LT(xs[0], 4000.0);  // the west window (居間 in the golden's house), as the set was recorded
  EXPECT_LT(xs[1], 4000.0);  // mitred: the same window
}

