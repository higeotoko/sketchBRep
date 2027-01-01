// docs/lanes/furniture1.md: the 造作 as objects (placed at a wall, changed, copied, mirrored), on the construction set's
// 平面詳細図, 展開図, 造作の図 and 造作表, and never on the application's drawings.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>

#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/FurnishingSheets.h"
#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitChanges.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using json = nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// 7280 x 3640 with a partition at x = 3640: 居間 (west: a window in the south wall, a door in the partition), 押入 (east).
struct Furniture : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string living, closet, partition;
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string refused(const std::string& command, const json& args) {
    const json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << r.dump();
    return r.dump();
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
    partition = ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"height", 2800}, {"base", 500}})["ids"][0];
    ok("place_openings", {{"host", wallAt(walls, 3640, 0)}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 1950}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    ok("place_openings", {{"host", partition}, {"face_normal", {-1, 0, 0}}, {"at", {3640, 1820, 1500}}, {"sill", 0}, {"width", 800}, {"height", 2000}});
    ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"top", 500}, {"thickness", 150}});
    living = ok("create_room", {{"at", {1800, 1800}}, {"base", 500}, {"name", "居間"}})["id"];
    closet = ok("create_room", {{"at", {5400, 1800}}, {"base", 500}, {"name", "押入"}})["id"];
    ok("set_room_finish", {{"id", living}, {"floor", "フローリング t12"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}, {"skirting", "木製 H60"}});
  }
  json place(const std::string& kind, double x, double y, json more = json::object()) {
    more["kind"] = kind;
    more["position"] = {x, y, 500};
    return ok("place_furnishing", more);
  }
  json listed(const std::string& id) {
    const json all = ok("list_furnishings");
    for (const json& f : all["furnishings"])
      if (f["id"] == id) return f;
    return json();
  }
  double volume(const std::string& id) {
    GProp_GProps props;
    BRepGProp::VolumeProperties(m.document().worldShape(*m.document().find(id)), props);
    return props.Mass();
  }
  std::array<double, 6> box(const std::string& id) {
    std::array<double, 6> b;
    m.document().worldBounds(*m.document().find(id)).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    return b;
  }
  static bool said(const std::vector<std::string>& notes, const std::string& text) {
    return std::any_of(notes.begin(), notes.end(), [&](const std::string& n) { return has(n, text); });
  }
  static int containing(const draw::View& v, const std::string& text) {
    return static_cast<int>(std::count_if(v.items.begin(), v.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && has(i.text, text); }));
  }
  static int dimensions(const draw::View& v, const std::string& text) {
    return static_cast<int>(std::count_if(v.dimensions.begin(), v.dimensions.end(), [&](const auto& d) { return d.text == text; }));
  }
  doc::DrawingSet set(const char* purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    auto s = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(s.ok()) << s.error();
    return *s;
  }
};

// Everything on the sheets, as text (to compare two sets).
std::string written(const doc::DrawingSet& s) {
  const std::string file = testing::TempDir() + "furniture1_sheet.dxf";
  std::string out;
  for (std::size_t k = 0; k < s.sheets.size(); ++k) {
    EXPECT_TRUE(draw::writeDxf(s.sheets[k], file).ok());
    std::ifstream in(file, std::ios::binary);
    out += s.numbers[k] + s.names[k] + std::string(std::istreambuf_iterator<char>(in), {});
  }
  std::remove(file.c_str());
  return out;
}
}  // namespace

TEST_F(Furniture, EveryKindIsMadeAtItsUsualSize) {
  std::set<std::string> keys;
  for (const doc::FurnishingKind& k : doc::furnishingKinds()) {
    keys.insert(k.key);
    const auto spec = doc::checkedFurnishing(k.usual);
    ASSERT_TRUE(spec.ok()) << k.key << spec.error();
    const TopoDS_Shape s = doc::furnishingShape(*spec);
    ASSERT_FALSE(s.IsNull()) << k.key;
    GProp_GProps props;
    BRepGProp::VolumeProperties(s, props);
    EXPECT_GT(props.Mass(), 0) << k.key;
  }
  EXPECT_EQ(keys, (std::set<std::string>{"entrance_storage", "counter", "shelf", "closet", "hanger_pipe", "washstand", "kitchen", "handrail",
                                         "paper_holder", "towel_bar", "mirror", "laundry_bar", "curtain_rail", "niche", "guard", "stair_guard",
                                         "entrance_platform"}));  // lane fitout1, partdetail2
  EXPECT_EQ(ok("furnishing_catalog")["kinds"].size(), keys.size());
}

TEST_F(Furniture, AClickPutsItsBackToTheNearestWallInsideTheRoom) {
  const long long before = m.history().revision();
  const json f = place("counter", 300, 3300);  // by the corner: the north or the west wall
  EXPECT_NE(m.history().revision(), before);
  EXPECT_EQ(f["mark"], "造1");
  EXPECT_EQ(f["room_name"], "居間");
  EXPECT_EQ(f["level"], "1FL");
  EXPECT_TRUE(f["problems"].empty()) << f.dump();
  EXPECT_EQ(f["missing"], json({"material", "finish", "hardware", "backing", "backing_range"}));
  EXPECT_TRUE(f["guide"]);
  EXPECT_NEAR(volume(f["id"]), 1800.0 * 450 * 30, 1);
  EXPECT_NEAR(box(f["id"])[5], 500 + 750, 1e-3);  // its top 750 over the floor
  m.undo();
  EXPECT_TRUE(ok("list_furnishings")["furnishings"].empty());
  // Along the north wall; slid back into the room at its end.
  const json n = place("counter", 3300, 3400);
  EXPECT_NEAR(n["front"][1], -1, 1e-6) << n.dump();
  EXPECT_TRUE(n["problems"].empty()) << n.dump();
}

TEST_F(Furniture, AClosetGoesFromWallToWallAndADoorIsNotCovered) {
  const json f = place("closet", 5400, 3000);
  const auto b = box(f["id"]);
  EXPECT_NEAR(b[3] - b[0], 3640, 200);  // the room's inner width
  EXPECT_GT(b[3] - b[0], 3300);
  EXPECT_TRUE(f["problems"].empty()) << f.dump();
  EXPECT_NE(f["front"][0].get<double>(), 1.0);  // not on the partition, where the door is
  // A pipe of the width asked for.
  EXPECT_EQ(place("hanger_pipe", 5400, 3400, {{"width", 900}})["width"], 900);
  EXPECT_EQ(ok("list_furnishings")["rooms_without"], json::array());
}

TEST_F(Furniture, InAClosetItIsAtTheWallBehindTheDoorWhereverClicked) {
  // 910 deep along the partition of the east room, its door in its own front.
  const std::string front = ok("create_wall", {{"points", {{6370, 0}, {6370, 3640}}}, {"type", "interior_board"}, {"height", 2800}, {"base", 500}})["ids"][0];
  ok("place_openings", {{"host", front}, {"face_normal", {-1, 0, 0}}, {"at", {6370, 1820, 1500}}, {"sill", 0}, {"width", 1600}, {"height", 2000}});
  ok("create_room", {{"at", {6800, 1800}}, {"base", 500}, {"name", "物入"}});
  for (const double y : {300.0, 1820.0, 3400.0}) {
    const json f = place("closet", 6800, y);
    EXPECT_NEAR(f["front"][0], -1, 1e-6) << y;  // its back to the outside wall, across from the door
    EXPECT_GT(f["width"], 3300) << y;
    EXPECT_LT(f["depth"], 910);
    EXPECT_TRUE(f["problems"].empty()) << f.dump();
    m.undo();
  }
}

TEST_F(Furniture, WhatDoesNotFitIsTold) {
  const json door = place("entrance_storage", 3500, 1820);  // before the door
  EXPECT_TRUE(has(door["problems"].dump(), "前にかかります")) << door.dump();
  const json tall = place("entrance_storage", 200, 1800, {{"height", 2500}});
  EXPECT_TRUE(has(tall["problems"].dump(), "天井より")) << tall.dump();
  EXPECT_TRUE(has(ok("place_furnishing", {{"kind", "shelf"}, {"position", {1500, 1800, 500}}, {"front", {0, -1}}})["problems"].dump(), "離れています"));
  EXPECT_TRUE(has(ok("place_furnishing", {{"kind", "shelf"}, {"position", {9000, 1800, 500}}})["problems"].dump(), "閉じた室の中にありません"));
}

TEST_F(Furniture, AChangeKeepsTheEndAndItsPlaceAndIsOneStep) {
  const std::string id = place("shelf", 1800, 3300)["id"];
  const auto was = box(id);
  const std::size_t steps = m.history().undoCount();
  ok("change_furnishing", {{"id", id}, {"width", 1200}, {"keep", "left"}, {"material", "シナランバー"}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  const auto now = box(id);
  EXPECT_NEAR(now[0], was[0], 1e-3);  // seen from the room to the north wall its left is the west
  EXPECT_NEAR(now[3], was[3] + 300, 1e-3);
  EXPECT_FALSE(listed(id)["guide"]);
  EXPECT_EQ(listed(id)["material"], "シナランバー");
  ok("change_furnishing", {{"id", id}, {"material", ""}});
  EXPECT_FALSE(listed(id).contains("material"));
  // Refused, in words, with nothing changed.
  const long long at = m.history().revision();
  EXPECT_TRUE(has(refused("change_furnishing", {{"id", id}, {"width", 20}}), "幅は"));
  EXPECT_TRUE(has(refused("change_furnishing", {{"id", id}, {"doors", 2}}), "ありません"));
  EXPECT_TRUE(has(refused("change_furnishing", {{"id", id}, {"colour", "white"}}), "colour"));
  refused("change_furnishing", {{"id", living}, {"width", 900}});
  refused("place_furnishing", {{"kind", "sofa"}, {"position", {0, 0, 0}}});
  EXPECT_EQ(m.history().revision(), at);
  // Moved off its wall by hand, put to it again.
  ok("move", {{"ids", {id}}, {"vector", {0, -400, 0}}});
  EXPECT_TRUE(has(listed(id)["problems"].dump(), "離れています"));
  EXPECT_TRUE(ok("change_furnishing", {{"id", id}, {"refit", true}})["problems"].empty());
}

TEST_F(Furniture, OneInAGroupIsChangedInItsPlaceAndATiltedOneIsTold) {
  const std::string shelf = place("shelf", 1200, 3300)["id"], counter = place("counter", 1200, 3300)["id"];
  const auto was = box(shelf);
  const std::string group = ok("group", {{"ids", {shelf, counter}}})["id"];
  ok("move", {{"ids", {group}}, {"vector", {0, -100, 0}}});
  EXPECT_TRUE(has(listed(shelf)["problems"].dump(), "100 mm 離れています"));
  ok("change_furnishing", {{"id", shelf}, {"width", 1000}, {"refit", true}});
  EXPECT_NEAR(box(shelf)[4], was[4], 1e-3);
  EXPECT_NEAR(box(shelf)[3] - box(shelf)[0], 1000, 1e-3);
  ok("rotate", {{"ids", {shelf}}, {"axis_origin", {1200, 3500, 500}}, {"axis_direction", {1, 0, 0}}, {"angle", 4}});
  EXPECT_TRUE(has(listed(shelf)["problems"].dump(), "傾いています"));
  ok("change_furnishing", {{"id", shelf}, {"refit", true}});
  EXPECT_TRUE(listed(shelf)["problems"].empty()) << listed(shelf).dump();
}

TEST_F(Furniture, ManyAtOnceAreOneStepAndCopiesShareAMark) {
  const std::size_t steps = m.history().undoCount();
  const json r = ok("place_furnishing", {{"furnishings", {{{"kind", "shelf"}, {"position", {900, 3300, 500}}}, {{"kind", "handrail"}, {"position", {200, 900, 500}}}}}});
  EXPECT_EQ(r["furnishings"].size(), 2u);
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(r["furnishings"][1]["mark"], "造2");
  refused("place_furnishing", {{"furnishings", {{{"kind", "shelf"}, {"position", {900, 300, 500}}}, {{"kind", "none"}, {"position", {0, 0, 0}}}}}});
  EXPECT_EQ(ok("list_furnishings")["furnishings"].size(), 2u);
  const std::string shelf = r["furnishings"][0]["id"];
  ok("copy_array", {{"ids", {shelf}}, {"vector", {1200, 0, 0}}});
  std::vector<std::string> shelves;
  const json all = ok("list_furnishings");
  for (const json& f : all["furnishings"])
    if (f["kind"] == "shelf") {
      shelves.push_back(f["id"]);
      EXPECT_EQ(f["mark"], "造1");
    }
  ASSERT_EQ(shelves.size(), 2u);
  EXPECT_EQ(doc::furnishingTable(m.document()).rows[0][11], "2");  // two of it
  ok("change_furnishing", {{"id", shelves[1]}, {"tiers", 4}});
  EXPECT_EQ(listed(shelves[0])["mark"], "造1");
  EXPECT_EQ(listed(shelves[1])["mark"], "造3");
}

TEST_F(Furniture, AMirroredOneIsStillOne) {
  const std::string id = place("entrance_storage", 200, 900)["id"];
  const double was = volume(id);
  ok("mirror", {{"ids", {id}}, {"line", {{1820, 0, 0}, {1820, 3640, 0}}}});
  const json f = listed(id);
  ASSERT_FALSE(f.is_null());
  EXPECT_NEAR(f["front"][0], -1, 1e-6);
  EXPECT_NEAR(volume(id), was, 1);
  ok("change_furnishing", {{"id", id}, {"depth", 300}});
  const auto b = box(id);
  EXPECT_NEAR(b[3] - b[0], 300, 1e-3);
}

TEST_F(Furniture, SavedAndReadAgain) {
  const std::string id = place("kitchen", 1800, 300, {{"finish", "メラミン \"白\""}})["id"];
  const std::string file = testing::TempDir() + "furniture1.sbr";
  ok("save", {{"replace", true}, {"path", file}});
  doc::Modeler other;
  api::CommandApi there{other};
  ASSERT_TRUE(json::parse(there.execute(json{{"command", "open"}, {"args", {{"path", file}}}}.dump())).value("ok", false));
  const auto f = doc::furnishingOf(other.document(), id);
  ASSERT_TRUE(f);
  EXPECT_EQ(f->spec.finish, "メラミン \"白\"");
  EXPECT_EQ(f->spec.kind, "kitchen");
  std::remove(file.c_str());
}

TEST_F(Furniture, TheApplicationsDrawingsAreTheSame) {
  const char* const purposes[] = {"all", "submit", "keep"};
  std::vector<std::string> before;
  for (const char* p : purposes) before.push_back(written(set(p)));
  const std::string permit = doc::permitSnapshot(m.document(), false);
  for (const doc::FurnishingKind& k : doc::furnishingKinds()) place(k.key, 1200, 3300);
  place("entrance_storage", 5400, 3400, {{"height", 2600}});
  place("shelf", 9000, 1800);  // outside the house too
  for (std::size_t k = 0; k < 3; ++k) EXPECT_TRUE(written(set(purposes[k])) == before[k]) << purposes[k];
  EXPECT_EQ(doc::permitSnapshot(m.document(), false), permit);
}

TEST_F(Furniture, ThePlanDetailTheElevationsAndItsOwnSheetHaveIt) {
  const json shelf = place("shelf", 1800, 3300, {{"material", "ナラ集成材"}});
  place("closet", 5400, 3000, {{"backing", "合板 t12"}});
  place("entrance_storage", 200, 900);
  const doc::DrawingSet work = set("construction");
  int plan = 0, walls = 0, own = 0, table = 0;
  bool nara = false;
  for (std::size_t k = 0; k < work.names.size(); ++k) {
    const auto has1 = [&](const std::string& t) {
      return std::any_of(work.sheets[k].items.begin(), work.sheets[k].items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && has(i.text, t); });
    };
    const std::string& name = work.names[k];
    const bool of = has(name, "平面詳細図") || has(name, "展開図") || has(name, "造作");
    if (has(name, "平面詳細図")) {
      ++plan;
      EXPECT_TRUE(has1("造1"));
      EXPECT_TRUE(has1("造2"));
      EXPECT_TRUE(has1("造3"));
    }
    if (has(name, "展開図")) {
      ++walls;
      EXPECT_TRUE(has1("造1"));
      EXPECT_TRUE(has1("下地"));
      EXPECT_TRUE(has1("合板 t12"));
    }
    if (has(name, "造作の図")) {
      ++own;
      nara = nara || has1("ナラ集成材");
      EXPECT_TRUE(has1("未入力"));
    }
    if (has(name, "造作表")) ++table;
    if (!of) continue;
    EXPECT_FALSE(work.sheets[k].overflows) << name;
    for (const auto& f : draw::checkSheet(work.sheets[k])) ADD_FAILURE() << name << " " << f.kind << " " << f.text << " / " << f.other;
  }
  EXPECT_GE(plan, 1);
  EXPECT_GE(walls, 1);
  EXPECT_GE(own, 1);
  EXPECT_TRUE(nara);
  EXPECT_EQ(table, 1);
}

TEST_F(Furniture, ItsSheetHasItsSizesOnceForTheSame) {
  EXPECT_TRUE(doc::furnishingSheets(m.document()).empty());
  EXPECT_TRUE(doc::furnishingTable(m.document()).rows.empty());
  place("shelf", 900, 3300);
  place("shelf", 2700, 3300);
  const auto sheets = doc::furnishingSheets(m.document());
  ASSERT_EQ(sheets.size(), 1u);
  EXPECT_EQ(sheets[0].marks, (std::vector<std::string>{"造1"}));
  EXPECT_EQ(dimensions(sheets[0].view, "900"), 2);   // the width, and the floor to the lowest board
  EXPECT_EQ(dimensions(sheets[0].view, "250"), 1);   // the depth
  EXPECT_EQ(dimensions(sheets[0].view, "350"), 2);   // between the boards
  EXPECT_EQ(containing(sheets[0].view, "2 か所"), 1);
  const draw::Table t = doc::furnishingTable(m.document());
  ASSERT_EQ(t.rows.size(), 1u);
  EXPECT_EQ(t.rows[0][7], "未入力");
  EXPECT_TRUE(said(t.notes, "目安"));
  EXPECT_TRUE(said(t.notes, "押入"));  // a room that usually has some and has none
}

TEST_F(Furniture, TheWallsThatNeedBackingAreMarkedOnTheElevations) {
  const auto marks = [&] {
    int n = 0;
    for (const auto& s : doc::interiorDetailSheets(m.document()))
      for (const Item& i : s.view.items) n += has(i.legend, "下地の補強");
    return n;
  };
  EXPECT_EQ(marks(), 0);
  const std::string rail = place("handrail", 200, 900)["id"];
  EXPECT_EQ(marks(), 1);
  EXPECT_TRUE(said(doc::interiorDetailSheets(m.document())[0].view.calculationNotes, "下地の材料 未入力"));
  ok("change_furnishing", {{"id", rail}, {"needs_backing", false}});
  EXPECT_EQ(marks(), 0);
  place("entrance_storage", 200, 2700);  // stands on the floor
  EXPECT_EQ(marks(), 0);
  ok("place_device", {{"kind", "ac_indoor"}, {"position", {900, 3500, 2650}}});
  EXPECT_EQ(marks(), 1);
}

TEST_F(Furniture, AStairsHandrailIsInTheTableAndOnTheWall) {
  // Beside the west wall, its rail on that side.
  ok("create_stair", {{"path", {{530, 500}, {530, 3300}}}, {"base", 500}, {"rise", 2700}, {"width", 900}, {"handrail", "both"}});
  const draw::Table t = doc::furnishingTable(m.document());
  ASSERT_EQ(t.rows.size(), 1u);
  EXPECT_TRUE(has(t.rows[0][1], "手すり"));
  EXPECT_EQ(t.rows[0][7], "未入力");
  EXPECT_TRUE(doc::furnishingSheets(m.document()).empty());  // the stair's own drawings are the stair's
  int bands = 0;
  for (const auto& s : doc::interiorDetailSheets(m.document()))
    for (const Item& i : s.view.items) bands += has(i.legend, "下地の補強");
  EXPECT_EQ(bands, 1);
}
