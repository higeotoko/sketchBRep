// docs/lanes/fitout1.md: the small things on the walls and the 下地 behind them, the 手すり・柵 at a 吹抜け and a stair, movable
// shelves and drawers, the doors' handles and locks, the new electrical points, the way the floors' boards run.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FinishLaying.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/FurnishingSheets.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetailSheets.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using json = nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// 7280 x 3640, two storeys; a partition at x = 3640: 居間 and 洗面室 below; one hall above with a hole in its floor.
struct Fitout : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string living, wash, hall, partition;
  json call(const std::string& command, const json& args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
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
  void SetUp() override {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3400}}}}});
    const json low = ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 500}})["ids"];
    partition = ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"height", 2700}, {"base", 500}})["ids"][0];
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 3400}});
    std::string south;
    for (const auto& id : low) {
      const Bnd_Box b = m.document().worldBounds(*m.document().find(id.get<std::string>()));
      if (b.CornerMax().Y() < 500) south = id.get<std::string>();
    }
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 1950}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    ok("place_openings", {{"host", partition}, {"face_normal", {-1, 0, 0}}, {"at", {3640, 1820, 1500}}, {"sill", 0}, {"width", 800}, {"height", 2000}});
    ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"top", 500}, {"thickness", 150}});
    living = ok("create_room", {{"at", {1800, 1800}}, {"base", 500}, {"name", "居間"}})["id"];
    wash = ok("create_room", {{"at", {5400, 1800}}, {"base", 500}, {"name", "洗面室"}})["id"];
    hall = ok("create_room", {{"at", {1200, 1800}}, {"base", 3400}, {"name", "2階ホール"}})["id"];
    ok("set_room_finish", {{"id", living}, {"floor", "フローリング t12"}, {"wall", "ビニルクロス"}, {"ceiling", "杉板張り t10"}, {"ceiling_height", 2400}});
    ok("set_room_finish", {{"id", wash}, {"floor", "塩ビシート"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}});
  }
  json place(const std::string& kind, double x, double y, json more = json::object(), double z = 500) {
    more["kind"] = kind;
    more["position"] = {x, y, z};
    return ok("place_furnishing", more);
  }
  json change(const json& f, json what) {
    what["id"] = f["id"];
    return ok("change_furnishing", what);
  }
  doc::DrawingSet set(const char* purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    auto s = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(s.ok()) << s.error();
    return *s;
  }
  // Every text on the sheets whose name has `name`; the sheets are looked at for words over one another too.
  std::string on(const doc::DrawingSet& s, const std::string& name) {
    std::string out;
    for (std::size_t k = 0; k < s.names.size(); ++k) {
      if (!has(s.names[k], name)) continue;
      for (const Item& i : s.sheets[k].items)
        if (i.kind == Item::Kind::Text) {
          out += i.text + "\n";
          EXPECT_TRUE(i.text.empty() || i.height >= 1.79) << i.text;
        }
      for (const auto& f : draw::checkSheet(s.sheets[k])) ADD_FAILURE() << s.names[k] << " " << f.kind << " " << f.text << " / " << f.other;
    }
    EXPECT_FALSE(out.empty()) << name;
    return out;
  }
  std::string cells(const draw::Table& t) {
    std::string w;
    for (const auto& r : t.rows) {
      for (const auto& c : r) w += c + "|";
      w += "\n";
    }
    for (const auto& n : t.notes) w += n + "\n";
    return w;
  }
};
}  // namespace

TEST_F(Fitout, TheSmallThingsGoToTheirWallAtTheirHeight) {
  const json rail = place("curtain_rail", 1820, 300);
  EXPECT_TRUE(rail["problems"].empty()) << rail.dump();  // before a window is its place
  const json low = change(rail, {{"mount", 1700}});
  EXPECT_TRUE(has(low["problems"].dump(), "低い")) << low.dump() << ok("opening_schedule").dump();
  EXPECT_TRUE(place("laundry_bar", 1820, 3300)["problems"].empty());
  const json paper = place("paper_holder", 7000, 1000);
  EXPECT_NEAR(paper["front"][0], -1, 1e-6);
  EXPECT_EQ(paper["bottom"], 700);
  EXPECT_TRUE(has(refused("change_furnishing", {{"id", paper["id"]}, {"board", 9}}), "ありません"));
  const json mirror = place("mirror", 5400, 3400, {{"board", 6}});
  EXPECT_EQ(mirror["depth"], 6);
  EXPECT_TRUE(has(refused("change_furnishing", {{"id", mirror["id"]}, {"depth", 50}}), "厚さ"));
  // A ニッチ goes into its wall, and may not go through it.
  const json niche = place("niche", 300, 1800);
  EXPECT_TRUE(niche["problems"].empty()) << niche.dump();
  const Bnd_Box b = m.document().worldBounds(*m.document().find(niche["id"].get<std::string>()));
  EXPECT_LT(b.CornerMin().X(), niche["position"][0].get<double>() - 70);
  EXPECT_NEAR(b.CornerMax().X(), niche["position"][0].get<double>() + 1, 0.01);
  EXPECT_TRUE(has(change(niche, {{"depth", 400}})["problems"].dump(), "壁より深い"));
}

TEST_F(Fitout, TheBackingIsWhereItIsGivenAndIsOnTheDrawings) {
  const json bar = place("towel_bar", 5400, 3400);
  EXPECT_TRUE(has(bar["missing"].dump(), "backing_range"));
  EXPECT_FALSE(bar.contains("backing_width"));
  EXPECT_TRUE(has(cells(doc::furnishingTable(m.document())), "範囲 未入力"));
  EXPECT_TRUE(has(refused("change_furnishing", {{"id", bar["id"]}, {"backing_bottom", 1300}, {"backing_top", 1000}}), "上端が上"));
  const json given = change(bar, {{"backing", "合板 t12"}, {"backing_width", 900}, {"backing_bottom", 1000}, {"backing_top", 1400}});
  EXPECT_FALSE(has(given["missing"].dump(), "backing"));
  EXPECT_EQ(given["guide"], true);  // its own size is still nobody's
  EXPECT_TRUE(has(cells(doc::furnishingTable(m.document())), "合板 t12（幅 900・床から 1,000〜1,400）"));
  place("curtain_rail", 1820, 300, {{"backing_width", 1900}, {"backing_bottom", 2050}, {"backing_top", 2150}});
  const doc::DrawingSet work = set("construction");
  const std::string plan = on(work, "平面詳細図"), wall = on(work, "展開図"), ceiling = on(work, "天井伏図");
  for (const std::string* sheet : {&plan, &wall}) EXPECT_TRUE(has(*sheet, "造1")) << *sheet;
  EXPECT_TRUE(has(plan, "壁の下地（合板・受け材）の範囲（入力）")) << plan;
  EXPECT_TRUE(has(wall, "壁の下地（合板・受け材）の範囲（入力）"));
  EXPECT_TRUE(has(wall, "下地 合板 t12"));
  EXPECT_TRUE(has(ceiling, "カーテンレール 芯 2,100")) << ceiling;
  EXPECT_FALSE(has(ceiling, "タオル掛け"));  // 1,200 up: not looked up at
  // Taken away again: as before.
  EXPECT_FALSE(change(given, {{"backing_width", nullptr}, {"backing_bottom", nullptr}, {"backing_top", nullptr}}).contains("backing_width"));
}

TEST_F(Fitout, AGuardGoesAlongTheHolesEdge) {
  // A void of the second storey as a hole: a stair's extent when no frame is there.
  ok("create_stair", {{"path", {{6700, 600}, {6700, 3000}}}, {"base", 500}, {"rise", 2900}, {"width", 900}});
  const json f = place("stair_guard", 6000, 1800, json::object(), 3400);
  EXPECT_NEAR(f["front"][0], -1, 1e-6) << f.dump();  // out of the hole, over the floor
  EXPECT_NEAR(f["position"][0], 6250, 30);
  EXPECT_GT(f["width"], 2000);
  EXPECT_NEAR(f["position"][2], 3400, 1e-6);
  EXPECT_FALSE(f["needs_backing"]);
  EXPECT_TRUE(f["problems"].empty()) << f.dump();
  EXPECT_EQ(change(f, {{"width", 900}, {"bars", 7}})["bars"], 7);
  EXPECT_TRUE(has(refused("change_furnishing", {{"id", f["id"]}, {"backing_width", 900}}), "床に立つ"));
  std::string table = cells(doc::furnishingTable(m.document()));
  EXPECT_TRUE(has(table, "縦格子 7 本（芯々 108）")) << table;
  EXPECT_TRUE(has(table, "1,100 以上 造1 1,100")) << table;
  EXPECT_TRUE(has(table, "未評価"));
  change(f, {{"height", 900}});
  EXPECT_TRUE(has(cells(doc::furnishingTable(m.document())), "1,100 未満 造1 900"));
  // Half of the edge walled in: along the other half.
  ok("create_wall", {{"points", {{6250, 600}, {6250, 1800}}}, {"type", "interior_board"}, {"height", 2700}, {"base", 3400}});
  const json half = place("stair_guard", 6000, 2600, json::object(), 3400);
  EXPECT_LT(half["width"], 1500) << half.dump();
  EXPECT_GT(half["position"][1], 1800);
  m.undo(), m.undo();
  // No such hole near: where it is put.
  EXPECT_NEAR(place("guard", 1200, 1200, json::object(), 3400)["position"][0], 1200, 1);
  const doc::DrawingSet work = set("construction");
  EXPECT_TRUE(has(on(work, "平面詳細図"), "H=900"));
  // A section across it and one looking at it.
  const auto drawn = [&](const gp_Pnt& at, const gp_Dir& normal) {
    draw::ViewSpec spec = draw::sectionView(at, normal);
    spec.title = "A-A 断面図";
    const auto s = doc::sectionDetailDrawing(m.document(), spec, "A", "A3");
    int n = 0;
    for (const Item& i : s.view.items) n += has(i.legend, "手すり・柵");
    for (const auto& mark : s.view.members) n += has(mark.text, "手すり・柵（階段の上り口） H=900") ? 100 : 0;
    return n;
  };
  EXPECT_GE(drawn(gp_Pnt(0, 1800, 0), gp_Dir(0, -1, 0)), 101);
  EXPECT_GE(drawn(gp_Pnt(5000, 0, 0), gp_Dir(-1, 0, 0)), 110);  // its posts, its rail, its bars
  EXPECT_EQ(drawn(gp_Pnt(5000, 0, 0), gp_Dir(1, 0, 0)), drawn(gp_Pnt(5000, 0, 0), gp_Dir(1, 0, 0)));
  EXPECT_LT(drawn(gp_Pnt(6800, 0, 0), gp_Dir(-1, 0, 0)), 100);  // behind
}

TEST_F(Fitout, ShelvesAreMovableOrFixedAndDrawersHaveTheirColumn) {
  const json shelf = place("shelf", 5400, 3400);
  EXPECT_TRUE(has(shelf["missing"].dump(), "shelf_type"));
  EXPECT_TRUE(has(cells(doc::furnishingTable(m.document())), "棚板は可動・固定が未入力"));
  change(shelf, {{"shelf_type", "movable"}});
  EXPECT_TRUE(has(cells(doc::furnishingTable(m.document())), "棚板は可動"));
  refused("change_furnishing", {{"id", shelf["id"]}, {"drawers", 2}});
  refused("change_furnishing", {{"id", shelf["id"]}, {"shelf_type", "both"}});
  const json box = place("entrance_storage", 300, 900, {{"width", 1200}, {"doors", 2}, {"drawers", 3}, {"drawer_side", "left"}});
  EXPECT_EQ(box["drawer_side"], "left");
  const auto sheets = doc::furnishingSheets(m.document());
  std::string words;
  int columns = 0;
  for (const auto& s : sheets) {
    for (const Item& i : s.view.items) words += i.text + "\n";
    for (const auto& d : s.view.dimensions) columns += d.text == "400" && std::abs(d.a.Y() - d.b.Y()) < 1e-6;
  }
  EXPECT_TRUE(has(words, "引出し 3 段（左）")) << words;
  EXPECT_GE(columns, 3);  // two doors and the drawers, each a third
  EXPECT_TRUE(has(refused("change_furnishing", {{"id", box["id"]}, {"drawers", 13}}), "引出しは"));
}

TEST_F(Fitout, TheDoorsHaveTheirHandleWidthAndLock) {
  std::string door, window;
  for (const auto& r : doc::openingSchedule(m.document()).rows) (r.inner ? door : window) = r.mark;
  const auto fit = [&] {
    for (const auto& r : doc::openingSchedule(m.document()).rows)
      if (r.mark == door) return r;
    return doc::OpeningRow();
  };
  ok("set_opening_fittings", {{"host", fit().host}, {"openings", {fit().index}}, {"fitting", {{"type", "swing_single"}}}});
  door = [&] { for (const auto& r : doc::openingSchedule(m.document()).rows) if (r.inner) return r.mark; return std::string(); }();
  const auto words = [&](const std::string& mark) { return doc::joinerySpecs(m.document()).at(mark); };
  const auto open = words(door).open;
  EXPECT_TRUE(std::count(open.begin(), open.end(), "引手の高さ"));
  EXPECT_FALSE(std::count(open.begin(), open.end(), "有効幅"));  // not given: not shown
  ok("set_joinery_spec", {{"marks", {door}}, {"handle_height", 950}, {"clear_width", 730}, {"lock", "表示錠"}});
  EXPECT_TRUE(has(words(door).line(), "引手の高さ 床から 950／錠 表示錠／有効幅 730")) << words(door).line();
  EXPECT_TRUE(has(ok("opening_schedule").dump(), "\"clear_width\":\"730\""));
  int handles = 0;
  for (const auto& s : doc::joineryElevationSheets(m.document()))
    for (const auto& d : s.view.dimensions) handles += d.text == "950";
  EXPECT_EQ(handles, 1);
  EXPECT_TRUE(has(refused("set_joinery_spec", {{"marks", {door}}, {"handle_height", "高め"}}), "整数"));
  ok("set_joinery_spec", {{"marks", {door}}, {"clear_width", ""}});
  EXPECT_FALSE(has(words(door).line(), "有効幅"));
  const doc::DrawingSet work = set("construction");
  EXPECT_TRUE(has(on(work, "建具の姿図"), "表示錠"));
}

TEST_F(Fitout, TheNewElectricalPointsHaveTheirSymbols) {
  const json floor = ok("place_device", {{"kind", "floor_outlet"}, {"position", {1800, 1800, 500}}, {"count", 2}, {"earth", true}});
  EXPECT_TRUE(has(floor.dump(), "床"));
  for (const char* k : {"switch_dimmer", "switch_motion", "furniture_outlet", "phone_outlet"}) ok("place_device", {{"kind", k}, {"position", {5400, 3300, 500}}});
  ok("place_device", {{"kind", "security_camera"}, {"position", {1800, -600, 500}}});
  refused("place_device", {{"kind", "floor_outlet"}, {"position", {1800, -3000, 500}}});
  refused("change_device", {{"id", floor["id"]}, {"height", 300}});
  ok("change_device", {{"id", floor["id"]}, {"circuit", "3"}});
  for (const auto& d : doc::lightDevicesIn(m.document()))
    if (d.kind == "floor_outlet") {
      EXPECT_NEAR(d.position.Z(), 500, 1e-6);
      EXPECT_FALSE(d.front);
    }
  const std::string plan = on(set("construction"), "電灯・コンセント図");
  for (const char* w : {"スイッチ（調光）", "スイッチ（人感）", "床のコンセント", "家具内のコンセント", "電話", "防犯カメラ", "RAS", "JIS C 0303"}) EXPECT_TRUE(has(plan, w)) << w << plan;
  // A dimmer's arrow, whatever wall it is on; every symbol draws something.
  for (const doc::LightDeviceKind& k : doc::lightDeviceKinds())
    for (const gp_Vec2d& to : {gp_Vec2d(0, 1), gp_Vec2d(-1, 0)}) EXPECT_GE(draw::lightSymbol(k.key, gp_Pnt2d(0, 0), to, 50).size(), 2u) << k.key;
}

TEST_F(Fitout, TheBoardsRunTheWayTheyAreGiven) {
  doc::DrawingSet work = set("construction");
  EXPECT_TRUE(has(on(work, "平面詳細図"), "床の板を張る方向が未入力の室：居間"));
  EXPECT_TRUE(has(on(work, "天井伏図"), "天井の板を張る方向が未入力の室：居間"));
  const json r = ok("set_room_finish", {{"id", living}, {"floor_direction", 90}, {"floor_start", "bottom_left"}, {"ceiling_direction", "x"}, {"ceiling_start", "center"}});
  EXPECT_EQ(r["floor_direction"], "y");
  refused("set_room_finish", {{"id", living}, {"floor_start", "door"}});
  refused("set_room_finish", {{"id", living}, {"floor_direction", "ななめ"}});
  work = set("construction");
  const std::string plan = on(work, "平面詳細図"), ceiling = on(work, "天井伏図");
  EXPECT_TRUE(has(plan, "床の張り方向\n")) << plan;
  EXPECT_TRUE(has(plan, "起\n"));
  EXPECT_FALSE(has(plan, "未入力の室：居間"));
  EXPECT_TRUE(has(ceiling, "天井の張り方向（芯から）")) << ceiling;
  EXPECT_EQ(doc::layingAngleWord(180), "x");
  EXPECT_EQ(doc::layingAngleWord(-45), "135");
  EXPECT_TRUE(doc::boardedFinish("複合フローリング t12", false));
  EXPECT_FALSE(doc::boardedFinish("クッションフロア", false));
  // Saved with the room and taken away again.
  ok("set_room_finish", {{"id", living}, {"floor_direction", ""}, {"floor_start", ""}});
  EXPECT_TRUE(doc::roomFinishOf(*m.document().find(living)).floorDirection.empty());
}

TEST_F(Fitout, TheApplicationsDrawingsDoNotHaveThem) {
  const auto written = [&](const doc::DrawingSet& s) {
    std::string all;
    for (std::size_t k = 0; k < s.sheets.size(); ++k) {
      all += s.numbers[k] + s.names[k];
      for (const Item& i : s.sheets[k].items) {
        all += i.text;
        for (const auto& p : i.points) all += std::to_string(std::llround(p.X() * 100)) + "," + std::to_string(std::llround(p.Y() * 100)) + ";";
      }
    }
    return all;
  };
  const std::string submit = written(set("submit")), keep = written(set("keep"));
  for (const char* k : {"paper_holder", "towel_bar", "mirror", "laundry_bar", "niche"}) place(k, 5400, 3400);
  place("guard", 1200, 1200, json::object(), 3400);
  ok("set_room_finish", {{"id", living}, {"floor_direction", "x"}, {"floor_start", "center"}, {"ceiling_direction", "y"}});
  ok("place_device", {{"kind", "floor_outlet"}, {"position", {1800, 1800, 500}}});
  for (const auto& r : doc::openingSchedule(m.document()).rows)
    ok("set_joinery_spec", {{"marks", {r.mark}}, {"handle_height", 900}, {"clear_width", 700}, {"lock", "なし"}});
  EXPECT_TRUE(written(set("submit")) == submit);
  EXPECT_TRUE(written(set("keep")) == keep);
}
