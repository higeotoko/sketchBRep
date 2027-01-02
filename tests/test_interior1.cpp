// docs/lanes/interior1.md: the construction set's 展開図 (every wall of every room, several rooms to a sheet, with the
// parts' symbols, the openings' marks, the skirting and cornice, the wall devices at their heights, the fixtures and the
// furniture) and the 特記仕様書's own inputs.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SpecInputs.h"
#include "sbr/doc/SpecSheet.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using json = nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

std::vector<gp_Pnt> outlineOf(const std::vector<std::pair<double, double>>& of) {
  std::vector<gp_Pnt> out;
  for (const auto& [x, y] : of) out.push_back(gp_Pnt(x, y, 0));
  return out;
}

// 7280 x 3640 with a partition at x = 3640: 居間 (west: a window in the south wall, a door in the partition), 台所 (east).
struct Interior : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string living, kitchen;
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string wallAt(const json& ids, double x, double y) {
    std::string best;
    double nearest = 1e300;
    for (const auto& id : ids) {
      const auto* o = m.document().find(id.get<std::string>());
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(*o).Get(x0, y0, z0, x1, y1, z1);
      const double d = std::hypot((x0 + x1) / 2 - x, (y0 + y1) / 2 - y);
      if (d < nearest) nearest = d, best = id.get<std::string>();
    }
    return best;
  }
  void SetUp() override {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    const json walls = ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2800}, {"base", 500}})["ids"];
    const json partition = ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"height", 2800}, {"base", 500}})["ids"][0];
    ok("place_openings", {{"host", wallAt(walls, 3640, 0)}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 1950}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    ok("place_openings", {{"host", partition}, {"face_normal", {-1, 0, 0}}, {"at", {3640, 1820, 1500}}, {"sill", 0}, {"width", 800}, {"height", 2000}});
    ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"top", 500}, {"thickness", 150}});
    living = ok("create_room", {{"at", {1800, 1800}}, {"base", 500}, {"name", "居間"}})["id"];
    kitchen = ok("create_room", {{"at", {5400, 1800}}, {"base", 500}, {"name", "台所"}})["id"];
    ok("set_room_finish", {{"id", living}, {"floor", "フローリング t12"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400},
                           {"skirting", "木製 H60"}, {"cornice", "木製"}});
    ok("make_ceilings", {{"rooms", {living}}});
  }
  std::vector<doc::InteriorDetailSheet> sheets() const { return doc::interiorDetailSheets(m.document()); }
  static int words(const draw::View& v, const std::string& text) {
    return static_cast<int>(std::count_if(v.items.begin(), v.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && i.text == text; }));
  }
  static int containing(const draw::View& v, const std::string& text) {
    return static_cast<int>(std::count_if(v.items.begin(), v.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && has(i.text, text); }));
  }
  static int dimensions(const draw::View& v, const std::string& text) {
    return static_cast<int>(std::count_if(v.dimensions.begin(), v.dimensions.end(), [&](const auto& d) { return d.text == text; }));
  }
  static double legendLength(const draw::View& v, const std::string& legend) {
    double length = 0;
    for (const Item& i : v.items)
      if (has(i.legend, legend)) length += i.points[0].Distance(i.points[1]);
    return length;
  }
  static bool noted(const draw::View& v, const std::string& text) {
    return std::any_of(v.calculationNotes.begin(), v.calculationNotes.end(), [&](const std::string& n) { return has(n, text); });
  }
  draw::Table table() const { return doc::specSheetTable(m.document(), {}); }
  static std::string cell(const draw::Table& t, const std::string& work, const std::string& item) {
    for (const auto& r : t.rows)
      if (r[0] == work && r[1] == item) return r[2];
    return "";
  }
};
}  // namespace

TEST(InteriorTrim, TheHeightIsReadOnlyWhenTheWordsGiveIt) {
  EXPECT_EQ(doc::trimHeight("木製 H60"), 60.0);
  EXPECT_EQ(doc::trimHeight("木製 H=75"), 75.0);
  EXPECT_EQ(doc::trimHeight("ソフト巾木 Ｈ６０"), 60.0);
  EXPECT_EQ(doc::trimHeight("MDF 高さ 45"), 45.0);
  EXPECT_EQ(doc::trimHeight("塩ビ h100 t7"), 100.0);
  EXPECT_FALSE(doc::trimHeight("木製"));
  EXPECT_FALSE(doc::trimHeight("t9 木製"));
  EXPECT_FALSE(doc::trimHeight("なし"));
  EXPECT_FALSE(doc::trimHeight("OH60"));  // a product's letters
  EXPECT_FALSE(doc::trimHeight("H2400"));
}

TEST(InteriorLooks, AnOblongRoomHasFourAndAnLShapedOneMeetsEveryWall) {
  const auto four = doc::interiorLooks(outlineOf({{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}}), gp_Pnt(1000, 1000, 0));
  ASSERT_EQ(four.size(), 4u);
  for (int k = 0; k < 4; ++k) {
    EXPECT_EQ(four[k].side, k);
    EXPECT_EQ(four[k].number, 1);
    EXPECT_NEAR(four[k].u1 - four[k].u0, k % 2 ? 3000 : 4000, 1e-6);
  }
  EXPECT_NEAR(four[0].far, 2000, 1e-6);  // the wall at the plan's top, from the marker
  // An L: the marker in the foot; the arm at the upper left is out of its line to the right and to the left.
  const auto shape = outlineOf({{0, 0}, {6000, 0}, {6000, 2000}, {2500, 2000}, {2500, 5000}, {0, 5000}});
  const gp_Pnt marker(4500, 1000, 0);
  const auto looks = doc::interiorLooks(shape, marker);
  const double way[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
  for (std::size_t i = 0; i < shape.size(); ++i) {
    const gp_Pnt &a = shape[i], &b = shape[(i + 1) % shape.size()];
    const gp_Vec along(a, b), out(along.Y() / along.Magnitude(), -along.X() / along.Magnitude(), 0);
    double seen = 0;
    for (const auto& l : looks) {
      const double lx = way[l.side][0], ly = way[l.side][1];
      if (out.X() * lx + out.Y() * ly < 0.9) continue;
      const auto u = [&](const gp_Pnt& p) { return (p.X() - marker.X()) * ly - (p.Y() - marker.Y()) * lx; };
      const double d = (a.X() - marker.X()) * lx + (a.Y() - marker.Y()) * ly;
      if (d < l.depth || d > l.far + 1) continue;
      seen += std::max(0.0, std::min(l.u1, std::max(u(a), u(b))) - std::max(l.u0, std::min(u(a), u(b))));
    }
    EXPECT_GE(seen, along.Magnitude() - 301) << i;  // all but less than a post's width of each wall
  }
  EXPECT_GT(looks.size(), 4u);
  EXPECT_LE(looks.size(), 8u);
}

TEST_F(Interior, EveryRoomIsDrawnWithItsSymbolsMarksAndTrim) {
  const auto all = sheets();
  ASSERT_EQ(all.size(), 1u);  // both rooms on one sheet
  const auto& s = all[0];
  EXPECT_EQ(s.name, "1FL 展開図");
  EXPECT_EQ(s.scale, 50.0);
  EXPECT_EQ(s.rooms, (std::vector<doc::ObjectId>{living, kitchen}));
  for (const char* letter : {"a", "b", "c", "d"}) {
    EXPECT_EQ(words(s.view, std::string("居間　") + letter), 1);
    EXPECT_EQ(words(s.view, std::string("台所　") + letter), 1);
  }
  // The sizes: the ceiling on every look of the room it is given for; the window's sill and height; the door's height.
  EXPECT_EQ(dimensions(s.view, "CH=2,400"), 4);
  EXPECT_EQ(dimensions(s.view, "900"), 1);
  EXPECT_EQ(dimensions(s.view, "1,100"), 1);
  EXPECT_EQ(dimensions(s.view, "2,000"), 2);  // the door, from both rooms
  EXPECT_EQ(dimensions(s.view, "1,650"), 1);
  // The marks are the schedule's: the window's once, the door's from both rooms.
  for (const auto& o : doc::openingSchedule(m.document()).rows) {
    ASSERT_FALSE(o.mark.empty());
    EXPECT_EQ(words(s.view, o.mark), o.inner ? 2 : 1) << o.mark;
  }
  // The parts' symbols are the 部位の構成表's.
  const auto ups = doc::buildUps(m.document());
  // Lane plainplan1: in the room's heading, once, and none on the faces (a ○ on every look was not how an 展開図 is read).
  EXPECT_EQ(containing(s.view, "天井 " + ups.ceilingOf.at(living)), 1);
  EXPECT_EQ(containing(s.view, "床 " + ups.floorOf.at(living)), 1);
  EXPECT_EQ(containing(s.view, "壁 W"), 2);
  for (const auto& b : ups.list) EXPECT_EQ(words(s.view, b.code), 0) << b.code;
  // The skirting: a line at 60, off the door; the cornice without a height: words alone and a note.
  const double around = 2 * (3640 + 3640) - 800;  // at the walls' lines: the inner faces are a little less
  EXPECT_LT(legendLength(s.view, "巾木"), around);
  EXPECT_GT(legendLength(s.view, "巾木"), around - 1200);
  EXPECT_EQ(legendLength(s.view, "廻り縁"), 0);
  EXPECT_TRUE(noted(s.view, "居間の廻り縁"));
  EXPECT_EQ(containing(s.view, "巾木 木製 H60"), 1);
  EXPECT_GE(containing(s.view, "未入力"), 1);  // the 台所's finishes
  ok("set_room_finish", {{"id", living}, {"cornice", "木製 H30"}});
  EXPECT_GT(legendLength(sheets()[0].view, "廻り縁"), 2 * (3640 + 3640) - 1200);
}

TEST_F(Interior, TheWallDevicesAreAtTheirPlacesAndHeights) {
  const auto place = [&](const char* kind, double x, double y, double height) {
    return ok("place_device", {{"kind", kind}, {"position", {x, y, 500}}, {"height", height}});
  };
  place("outlet", 300, 3500, 250);  // the plan's top wall: the look a
  place("switch", 3500, 1500, 1200);  // the partition: the look b of the 居間
  const auto s = sheets()[0];
  EXPECT_EQ(words(s.view, "H250"), 1);
  EXPECT_EQ(words(s.view, "H1,200"), 1);
  EXPECT_EQ(s.view.symbols.size(), 2u);
  for (const std::string& l : s.view.symbols) EXPECT_EQ(l.rfind("light:", 0), 0u) << l;
  // Along the wall: a tier with the outlet's distance from the corner.
  const auto devices = ok("list_devices");
  double x = -1;
  for (const auto& d : devices["devices"])
    if (d.value("kind", "") == "outlet") x = d["position"][0];
  ASSERT_GT(x, 0);
  bool found = false;
  for (const auto& d : s.view.dimensions) found = found || (std::abs(std::abs(d.a.X() - d.b.X()) - (x - 0)) < 120 && std::abs(d.a.Y() - d.b.Y()) < 1e-6);
  EXPECT_TRUE(found);
}

TEST_F(Interior, TheFixturesAndTheFurnitureOfTheModelAreDrawnAndNamed) {
  ok("create_box", {{"origin", {200, 3100, 500}}, {"width", 1200}, {"depth", 400}, {"height", 900}, {"name", "本棚"}});
  auto v = sheets()[0].view;
  EXPECT_GE(words(v, "本棚"), 2);  // from the front and from the sides that see it
  EXPECT_GE(words(v, "W1,200 H900"), 1);
  // A part of the building is not furniture, nor is what is outside the rooms.
  ok("create_box", {{"origin", {9000, 0, 500}}, {"width", 500}, {"depth", 500}, {"height", 900}, {"name", "外の箱"}});
  EXPECT_EQ(words(sheets()[0].view, "外の箱"), 0);
  // A fixture as its product's width and height.
  const std::string product = "piara-750";
  const double width = ok("fixture_catalog", {{"product", product}})["product"]["width"];
  ok("place_fixture", {{"product", product}, {"position", {5400, 3400, 500}}});
  v = sheets()[0].view;
  EXPECT_GE(words(v, "洗面化粧台"), 1);
  bool top = false;
  for (const Item& i : v.items)
    if (i.kind == Item::Kind::Line && i.points.size() == 2 && std::abs(i.points[0].Y() - i.points[1].Y()) < 1e-6 && std::abs(i.points[0].Distance(i.points[1]) - width) < 1) top = true;
  EXPECT_TRUE(top) << width;
}

TEST_F(Interior, TheRoomsAskedForAloneAndTheUnitBathIsLeftOut) {
  ok("set_detail_drawings", {{"elevation_rooms", {kitchen}}});
  EXPECT_EQ(sheets()[0].rooms, (std::vector<doc::ObjectId>{kitchen}));
  ok("set_detail_drawings", {{"elevation_rooms", json::array()}});
  // The unit's own room is left out and said; the room beside it is drawn.
  ok("create_wall", {{"points", {{5460, 3640}, {5460, 1820}, {7280, 1820}}}, {"type", "interior_board"}, {"height", 2800}, {"base", 500}});
  const doc::ObjectId bath = ok("create_room", {{"at", {6370, 2730}}, {"base", 500}, {"name", "浴室"}})["id"];
  ok("place_fixture", {{"product", "lidea-1616"}, {"position", {6370, 2730, 500}}});
  const auto drawn = [&] {
    std::set<doc::ObjectId> rooms;
    for (const auto& s : sheets()) rooms.insert(s.rooms.begin(), s.rooms.end());
    return rooms;
  };
  EXPECT_EQ(drawn(), (std::set<doc::ObjectId>{living, kitchen}));
  EXPECT_TRUE(noted(sheets().back().view, "浴室") || noted(sheets()[0].view, "浴室"));
  // Lane workset2: a room with a unit in it and much more beside it has walls of its own to finish: drawn.
  ok("place_fixture", {{"product", "lidea-1616"}, {"position", {1800, 1800, 500}}});
  EXPECT_EQ(drawn(), (std::set<doc::ObjectId>{living, kitchen}));
}

TEST_F(Interior, TheSheetsAreOfTheConstructionSetAloneAndReadClean) {
  ok("create_box", {{"origin", {200, 3100, 500}}, {"width", 1200}, {"depth", 400}, {"height", 900}, {"name", "本棚"}});
  ok("apply_room_devices", {{"rooms", json::array({{{"room", living}}, {{"room", kitchen}}})}});
  doc::DrawingSetSpec spec;
  spec.purpose = "construction";
  auto work = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(work.ok()) << work.error();
  int found = 0;
  for (std::size_t k = 0; k < work->names.size(); ++k) {
    if (!has(work->names[k], "展開図")) continue;
    ++found;
    EXPECT_FALSE(work->sheets[k].overflows);
    EXPECT_EQ(work->sheets[k].paperWidth, 420);
    for (const auto& f : draw::checkSheet(work->sheets[k])) ADD_FAILURE() << f.kind << " " << f.text << " / " << f.other;
  }
  EXPECT_GE(found, 1);
  for (const char* purpose : {"all", "submit", "keep"}) {
    spec.purpose = purpose;
    auto set = doc::drawingSet(m.document(), spec);
    ASSERT_TRUE(set.ok());
    for (const auto& n : set->names) EXPECT_FALSE(has(n, "展開図")) << purpose << n;
  }
}

// ---- the 特記仕様書's own inputs

TEST_F(Interior, TheSpecInputsAreOnTheSheetAndKeptInOnePlace) {
  for (const char* item : {"足場", "養生", "仮設の電気", "仮設の水"}) EXPECT_EQ(cell(table(), "仮設工事", item), "未入力");
  EXPECT_EQ(cell(table(), "仮設工事", "仮設トイレ"), "");  // only when given
  const auto steps = m.history().undoCount();
  const json r = ok("set_spec_inputs", {{"items", {{"temp_scaffold", " くさび緊結式 "}, {"temp_toilet", "1 か所"}, {"exterior", "別途工事"}}},
                                        {"rows", {{{"work", "木工事"}, {"item", "棚板"}, {"words", "集成材 t24"}}, {{"work", "解体工事"}, {"item", "既存の物置"}, {"words", "撤去"}}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(r["rows"].size(), 2u);
  const auto t = table();
  EXPECT_EQ(cell(t, "仮設工事", "足場"), "くさび緊結式");
  EXPECT_EQ(cell(t, "仮設工事", "養生"), "未入力");
  EXPECT_EQ(cell(t, "仮設工事", "仮設トイレ"), "1 か所");
  EXPECT_EQ(cell(t, "木工事", "棚板"), "集成材 t24");
  EXPECT_EQ(cell(t, "解体工事", "既存の物置"), "撤去");
  // Each work's rows stay together.
  std::vector<std::string> works;
  for (const auto& row : t.rows)
    if (works.empty() || works.back() != row[0]) works.push_back(row[0]);
  EXPECT_EQ(std::set<std::string>(works.begin(), works.end()).size(), works.size());
  // What is not given stays; "" takes one away.
  ok("set_spec_inputs", {{"items", {{"temp_toilet", ""}}}});
  EXPECT_EQ(cell(table(), "仮設工事", "足場"), "くさび緊結式");
  EXPECT_EQ(cell(table(), "仮設工事", "仮設トイレ"), "");
  EXPECT_EQ(cell(table(), "木工事", "棚板"), "集成材 t24");
  // The outline's own items are not touched, nor these by them.
  ok("set_project_outline", {{"items", {{"ext_gutter", "角"}}}});
  EXPECT_EQ(cell(table(), "仮設工事", "足場"), "くさび緊結式");
  // Saved with the project and undone.
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(cell(table(), "仮設工事", "仮設トイレ"), "1 か所");
}

TEST_F(Interior, WhatHasAPlaceElsewhereIsRefusedWithThePlace) {
  const auto refused = [&](const json& args) {
    const json r = call("set_spec_inputs", args);
    EXPECT_FALSE(r.value("ok", true)) << args.dump();
    return r.dump(-1, ' ', false);
  };
  const auto row = [](const char* work, const char* item, const std::string& words) { return json{{"rows", {{{"work", work}, {"item", item}, {"words", words}}}}}; };
  const auto before = m.document().settings().projectOutline;
  EXPECT_TRUE(has(refused(row("設備工事", "給湯設備", "ガス")), "set_equipment"));
  EXPECT_TRUE(has(refused(row("仮設工事", "足場", "枠組")), "set_spec_inputs"));
  EXPECT_TRUE(has(refused({{"items", {{"scaffold", "x"}}}}), "scaffold"));
  refused(row("木工事", "棚板", ""));
  refused(row("木工事", "棚板", "a\nb"));
  std::string longer;
  for (int i = 0; i < 101; ++i) longer += "あ";
  refused(row("木工事", "棚板", longer));
  refused({{"rows", {{{"work", "木工事"}, {"item", "棚"}, {"words", "a"}}, {{"work", "木工事"}, {"item", "棚"}, {"words", "b"}}}}});
  EXPECT_EQ(m.document().settings().projectOutline, before);
  // The same rows given again are not taken for ones of elsewhere.
  ok("set_spec_inputs", row("木工事", "棚板", "a"));
  ok("set_spec_inputs", {{"rows", {{{"work", "木工事"}, {"item", "棚板"}, {"words", "b"}}}}});
  EXPECT_EQ(cell(table(), "木工事", "棚板"), "b");
}

TEST_F(Interior, EveryRowStillOpenSaysWhereItIsGiven) {
  const json r = ok("spec_inputs");
  ASSERT_FALSE(r["missing"].empty());
  std::set<std::string> commands;
  for (const auto& c : json::parse(api.schemaJson())) commands.insert(c.value("name", ""));
  for (const auto& row : r["missing"]) {
    EXPECT_FALSE(row.value("window", "").empty()) << row.dump();
    EXPECT_TRUE(commands.count(row.value("command", ""))) << row.dump();
  }
}
