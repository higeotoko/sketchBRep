// Lane fittings1 (docs/lanes/fittings1.md): シャッター・引込み戸・3枚引き戸・壁の点検口・両側へたたむ折れ戸・上吊り, and 雨戸・窓シャッター on a window.
// Every figure here is 「計算テストの仮の値」, no product's.
#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include <BRepBndLib.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp.hxx>
#include <TopoDS_Vertex.hxx>

#include "sbr/FittingExtras.h"
#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/IfcExport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double M = 910.0;
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

struct Fittings1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // A wall of 8 m, 200 thick (y 0..200), one opening cut from its y = 0 face, its middle at x = 4000.
  std::string wall(double w, double h, double sill, const json& fitting) {
    const std::string made = ok("create_wall", {{"points", {{0, 100}, {8000, 100}}}, {"thickness", 200}, {"height", 3000}}).at("ids")[0];
    EXPECT_TRUE(m.placeOpenings(made, gp_Dir(0, -1, 0), 1, w, h, sill, std::nullopt));
    const std::string host = made;
    if (!fitting.is_null()) ok("set_opening_fittings", {{"host", host}, {"fitting", fitting}});
    return host;
  }
  json fitting(const std::string& host) {
    const auto& at = m.document().find(host)->attributes;
    return at.count("opening_fittings") ? json::parse(at.at("opening_fittings")).begin().value() : json();
  }
  doc::OpeningRow row() { return doc::openingSchedule(m.document()).rows.at(0); }
  Bnd_Box bounds(const std::string& part) {
    Bnd_Box b;
    for (const auto& s : draw::fittingSolids(m.document()))
      if (s.part == part) BRepBndLib::AddOptimal(s.shape, b, Standard_False, Standard_False);
    return b;
  }
  int solids(const std::string& part) {
    const auto all = draw::fittingSolids(m.document());
    return static_cast<int>(std::count_if(all.begin(), all.end(), [&](const auto& s) { return s.part == part; }));
  }
  // x0, y0, x1, y1 of the plan's symbols.
  std::array<double, 4> plan(double z = 1100) {
    draw::SymbolOptions o;
    o.z = z;
    std::array<double, 4> b{1e9, 1e9, -1e9, -1e9};
    for (const TopoDS_Edge& e : draw::openingSymbols(m.document(), o))
      for (const gp_Pnt& p : {BRep_Tool::Pnt(TopExp::FirstVertex(e)), BRep_Tool::Pnt(TopExp::LastVertex(e))})
        b = {std::min(b[0], p.X()), std::min(b[1], p.Y()), std::max(b[2], p.X()), std::max(b[3], p.Y())};
    return b;
  }
  draw::View view(draw::ViewKind kind, const gp_Ax3& frame) {
    draw::ViewSpec spec;
    spec.kind = kind;
    spec.paperScale = 50;
    spec.frame = frame;
    auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    return v ? *v : draw::View();
  }
  std::string ifc() {
    const auto text = doc::ifcText(m, "f.ifc");
    EXPECT_TRUE(text) << text.error();
    return text ? *text : "";
  }
};
const json kShutter = {{"type", "shutter"}};
}  // namespace

// What a person may give, and what is refused with a reason.
TEST_F(Fittings1, WhatIsTakenAndRefused) {
  const auto given = [](const json& f) { return draw::normalizeFitting(f.dump()); };
  const auto full = [&](const json& f) {
    const auto r = given(f);
    EXPECT_TRUE(r) << f.dump() << r.error();
    return r ? json::parse(*r) : json();
  };
  EXPECT_EQ(full({{"type", "shutter"}}), (json{{"type", "shutter"}, {"form", "roll"}}));
  EXPECT_EQ(full({{"type", "sliding_pocket"}}), (json{{"type", "sliding_pocket"}, {"slide", "left"}}));
  EXPECT_EQ(full({{"type", "sliding_triple"}, {"slide", "both"}}).at("slide"), "both");
  EXPECT_EQ(full({{"type", "folding"}, {"fold", "both"}}).at("fold"), "both");
  EXPECT_EQ(full({{"type", "sliding_single"}, {"hung", "top"}}).at("hung"), "top");
  EXPECT_EQ(full({{"type", "window"}, {"cover", "amado"}}).at("cover_side"), "right");
  EXPECT_FALSE(full({{"type", "window"}, {"cover", "none"}, {"case_width", 800}}).contains("case_width"));
  for (const json& bad : {json{{"type", "shutter"}, {"form", "up"}}, json{{"type", "shutter"}, {"cover", "amado"}}, json{{"type", "sliding_pocket"}, {"slide", "both"}},
                          json{{"type", "swing_single"}, {"hung", "top"}}, json{{"type", "window"}, {"cover", "curtain"}}, json{{"type", "window"}, {"cover", "shutter"}, {"case_width", 800}},
                          json{{"type", "window"}, {"cover", "shutter"}, {"case_height", 5}}, json{{"type", "sliding_single"}, {"slide", "both"}}, json{{"type", "window"}, {"cover", 3}}})
    EXPECT_FALSE(given(bad)) << bad.dump();
  // Every choice the screen offers is one the commands take, and list_fitting_types tells them.
  const json choices = ok("list_fitting_types").at("choices");
  EXPECT_EQ(choices.size(), draw::fittingChoices().size());
  for (const auto& c : choices) EXPECT_TRUE(given(c.at("fitting"))) << c.dump();
}

// A garage's shutter: a door in the schedule, down to the floor, on the elevation, not counted for light nor called fire equipment.
TEST_F(Fittings1, AShutterIsADoorEverywhere) {
  const std::string host = wall(2700, 2200, 0, kShutter);
  const doc::OpeningRow r = row();
  EXPECT_EQ(r.kind, "door");
  EXPECT_EQ(r.fitting, "シャッター 巻き上げ");
  EXPECT_TRUE(has(r.noDaylight, "シャッター")) << r.noDaylight;
  EXPECT_TRUE(r.fireSpec.empty());
  double x0, y0, z0, x1, y1, z1;
  bounds("leaf").Get(x0, y0, z0, x1, y1, z1);
  EXPECT_NEAR(z0, 0, 1e-3);
  EXPECT_GT(solids("leaf"), 5);
  EXPECT_EQ(solids("glass"), 0);
  EXPECT_GT(y0, 100);  // by the room's face
  // The plan: a line of dashes from jamb to jamb, on the room's face (JIS A 0150:1999 付表1).
  const auto p = plan();
  EXPECT_NEAR(p[0], 2650, 1);
  EXPECT_NEAR(p[2], 5350, 1);
  EXPECT_NEAR(p[1], 200, 1e-6);
  EXPECT_NEAR(p[3], 200, 1e-6);
  // Its elevation: level lines across it.
  const auto front = view(draw::ViewKind::Elevation, gp_Ax3(gp_Pnt(0, -5000, 0), gp_Dir(0, -1, 0), gp_Dir(1, 0, 0)));
  std::set<long> levels;
  for (const auto& i : front.items)
    for (std::size_t k = 1; k < i.points.size(); ++k)
      if (std::abs(i.points[k].Y() - i.points[k - 1].Y()) < 0.1 && std::abs(i.points[k].X() - i.points[k - 1].X()) > 2500) levels.insert(std::lround(i.points[k].Y()));
  EXPECT_GT(levels.size(), 8u);
  // Overhead: what it takes of the room when open, as deep as it is high.
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "shutter"}, {"form", "overhead"}}}});
  EXPECT_NEAR(plan()[3], 200 + 2200, 1);
  EXPECT_EQ(row().fitting, "オーバーヘッドドア");
  EXPECT_EQ(solids("frame"), 1);
  // Its case only as a person gave it, in the room.
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "shutter"}, {"case_height", 350}, {"case_depth", 320}}}});
  EXPECT_EQ(solids("frame"), 2);
  bounds("frame").Get(x0, y0, z0, x1, y1, z1);
  EXPECT_NEAR(z1, 2550, 1);
  EXPECT_NEAR(y1, 520, 1);
  EXPECT_TRUE(has(row().fitting, "（ケース 高さ 350・出 320）")) << row().fitting;
  // A shutter over a low wall is one all the same.
  m.undo();
  const std::string high = wall(1600, 1000, 800, kShutter);
  for (const auto& o : doc::openingSchedule(m.document()).rows) EXPECT_EQ(o.kind, "door");
}

// It goes down to the 土間 with its room's earth floor, as an entrance's door.
TEST_F(Fittings1, AShutterGoesDownToTheEarthFloor) {
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == f.at("levels").at("first_fl")) fl = l.elevation;
  const json walls = ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
  ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}});
  ok("generate_foundation", {{"inputs", {{"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"height", 2400}, {"base", fl}});
  const std::string garage = ok("create_room", {{"at", {4.5 * M, 2 * M}}, {"base", fl}, {"name", "車庫"}}).at("id");
  ok("fit_walls_to_sill");
  std::string east;
  for (const auto& id : walls.at("ids")) {
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*m.document().find(id.get<std::string>())).Get(x0, y0, z0, x1, y1, z1);
    if (x0 > 5 * M && y1 - y0 > 3 * M) east = id;
  }
  ASSERT_FALSE(east.empty());
  ok("place_openings", {{"host", east}, {"face_normal", {1, 0, 0}}, {"at", {6 * M, 2 * M, fl + 1000}}, {"width", 2300}, {"height", 2200}, {"sill", 0}, {"fitting", kShutter}});
  const json made = ok("make_earth_floor", {{"room", garage}, {"floor_offset", -300}});
  EXPECT_EQ(made.at("doors_lowered"), 1) << made.dump();
  EXPECT_NEAR(m.openings(east)->at(0).bottom, fl - 300, 1e-6);
  double x0, y0, z0, x1, y1, z1;
  bounds("leaf").Get(x0, y0, z0, x1, y1, z1);
  EXPECT_NEAR(z0, fl - 300, 1);
  // The plan of an outer wall of a build-up: the shutter's line on the room's face.
  EXPECT_LT(plan(fl + 1100)[2], 6 * M);
}

// 雨戸・窓シャッター: outside the wall, with the window when it is moved, resized, copied, given another sash; one undo each.
TEST_F(Fittings1, ACoverGoesWithItsWindow) {
  const json window = {{"type", "sliding_double"}, {"cover", "amado"}, {"cover_side", "left"}};
  const std::string host = wall(1600, 1100, 900, window);
  const auto box = [&] {
    std::array<double, 6> b{};
    bounds("cover").Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    return b;
  };
  auto b = box();
  EXPECT_LT(b[1], -50);
  EXPECT_NEAR(b[4], 0, 1);       // out of the outer face
  EXPECT_NEAR(b[0], 3200 - 800, 1);
  EXPECT_NEAR(b[3], 4800, 1);  // half the window wide, on the left seen from outside
  EXPECT_EQ(row().kind, "window");
  EXPECT_EQ(row().fitting, "引違い・雨戸付き");
  EXPECT_EQ(row().cover, "amado");
  EXPECT_TRUE(row().noDaylight.empty());
  const auto same = [&](const std::string& what, double left, double right, const std::function<void()>& change) {
    const auto before = box();
    const auto steps = m.history().undoCount();
    change();
    EXPECT_EQ(m.history().undoCount(), steps + 1) << what;
    EXPECT_EQ(fitting(host).value("cover", std::string()), "amado") << what;
    EXPECT_NEAR(box()[0], left, 1) << what;
    EXPECT_NEAR(box()[3], right, 1) << what;
    EXPECT_TRUE(m.undo());
    EXPECT_EQ(box(), before) << what;
  };
  same("moved", 2900, 5300, [&] { ASSERT_TRUE(m.moveOpening(host, 1, gp_Vec(500, 0, 0))); });
  same("wider", 2000, 5000, [&] { ok("set_opening_size", {{"host", host}, {"width", 2000}}); });
  same("another sash", 1600, 4800, [&] { ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "window"}}}}); });
  // Taken away only when said; a shutter has none.
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_double"}, {"cover", "none"}}}});
  EXPECT_EQ(fitting(host), (json{{"type", "sliding_double"}}));
  m.undo();
  // A copy has it too, a mirrored one on the other side.
  ASSERT_TRUE(m.moveOpening(host, 1, gp_Vec(-1500, 0, 0)));
  const auto id = m.openings(host)->at(0).id;
  ok("copy_opening", {{"host", host}, {"opening", id}, {"by", {3500, 0, 0}}});
  EXPECT_EQ(solids("cover"), 6);
  ok("set_opening_fittings", {{"host", host}, {"fitting", kShutter}});
  EXPECT_EQ(solids("cover"), 0);
}

// Counted as the window it is, the open question said; the elevation says what is a sign; a type defined again keeps it.
TEST_F(Fittings1, WhatIsSaidOfACover) {
  const std::string host = wall(1600, 1100, 900, {{"type", "sliding_double"}, {"cover", "shutter"}});
  const gp_Ax3 south(gp_Pnt(0, -5000, 0), gp_Dir(0, -1, 0), gp_Dir(1, 0, 0)), north(gp_Pnt(0, 5000, 0), gp_Dir(0, 1, 0), gp_Dir(-1, 0, 0));
  const auto said = [&](const gp_Ax3& at) {
    const auto notes = view(draw::ViewKind::Elevation, at).calculationNotes;
    return std::any_of(notes.begin(), notes.end(), [](const std::string& n) { return has(n, "未入力") && has(n, "窓シャッター"); });
  };
  EXPECT_TRUE(said(south));
  EXPECT_FALSE(said(north));  // not seen from there
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_double"}, {"cover", "shutter"}, {"case_height", 250}, {"case_depth", 200}}}});
  EXPECT_FALSE(said(south));
  EXPECT_NEAR(bounds("cover").CornerMax().Z(), 2250, 1);
  // A fitting type without a word of it, given and defined again: the cover stays.
  ok("define_fitting_type", {{"name", "W-1"}, {"fitting", {{"type", "sliding_double"}, {"frame", 40}}}});
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type_name", "W-1"}}}});
  EXPECT_EQ(fitting(host).value("cover", std::string()), "shutter");
  ok("define_fitting_type", {{"name", "W-1"}, {"fitting", {{"type", "sliding_double"}, {"frame", 45}}}});
  EXPECT_EQ(fitting(host).value("cover", std::string()), "shutter");
  EXPECT_NEAR(fitting(host).value("frame", 0.0), 45, 1e-9);
  // 3枚引違い is a kind: a type of it stays one.
  ok("define_fitting_type", {{"name", "D-3"}, {"fitting", {{"type", "sliding_triple"}, {"slide", "both"}}}});
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type_name", "D-3"}, {"slide", "left"}}}});
  EXPECT_EQ(fitting(host).at("slide"), "both");
}

// 引込み戸: the place its leaf goes to is drawn, and what stands there said.
TEST_F(Fittings1, APocketAndWhatIsInItsWay) {
  const std::string host = wall(900, 2000, 0, {{"type", "sliding_pocket"}, {"slide", "right"}});
  auto p = plan();
  EXPECT_NEAR(p[0], 3550, 1);
  EXPECT_NEAR(p[2], 4000 + 1350, 1);
  EXPECT_TRUE(draw::fittingProblems(m.document(), host, m.openings(host)->at(0).id).empty());
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_pocket"}, {"slide", "left"}, {"hung", "top"}}}});
  EXPECT_NEAR(plan()[0], 4000 - 1350, 1);
  EXPECT_EQ(row().fitting, "引込み戸 左へ引く・上吊り");
  // Left or right: one kind in the 建具表, as a 片引き.
  const std::string mark = row().mark;
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_pocket"}, {"slide", "right"}, {"hung", "top"}}}});
  const std::string other = wall(900, 2000, 0, {{"type", "sliding_pocket"}, {"slide", "left"}, {"hung", "top"}});
  std::set<std::string> marks;
  for (const auto& o : doc::openingSchedule(m.document()).rows) marks.insert(o.mark);
  EXPECT_EQ(marks, std::set<std::string>{mark});
  // To the wall's end: 250 mm out of it.
  ASSERT_TRUE(m.moveOpening(host, 1, gp_Vec(-2900, 0, 0)));
  const json r = ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_pocket"}, {"slide", "left"}}}});
  ASSERT_TRUE(r.contains("notes")) << r.dump();
  EXPECT_TRUE(has(r.at("notes").dump(), "壁の端から 250 mm")) << r.dump();
}

// The others: how many leaves, the lid's cross, the name in the schedule.
TEST_F(Fittings1, TripleHatchAndClosetDoors) {
  const std::string host = wall(1800, 2000, 0, {{"type", "sliding_triple"}, {"slide", "both"}});
  EXPECT_EQ(solids("leaf"), 3);
  EXPECT_EQ(row().fitting, "3枚引違い");
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "folding"}, {"fold", "both"}, {"swing", "out"}}}});
  EXPECT_TRUE(has(row().fitting, "折れ戸 両側へたたむ")) << row().fitting;
  EXPECT_GT(plan()[2] - plan()[0], 1790);
  const std::string lid = wall(450, 450, 600, {{"type", "hatch"}});
  bool found = false;
  for (const auto& o : doc::openingSchedule(m.document()).rows)
    if (o.fittingType == "hatch") found = o.kind == "door" && has(o.noDaylight, "点検口");
  EXPECT_TRUE(found);
  EXPECT_EQ(solids("symbol"), 2);
}

// What opens for smoke is a person's: none of these is counted by itself.
TEST_F(Fittings1, SmokeIsNotJudgedForTheNewKinds) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  const json walls = ok("create_wall", {{"points", {{0, 0}, {5000, 0}, {5000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 150}, {"height", 2400}});
  const std::string host = walls.at("ids")[0];
  ok("place_openings", {{"host", host}, {"face_normal", {0, -1, 0}}, {"at", {2500, 0, 1000}}, {"width", 1800}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "sliding_triple"}}}});
  const std::string room = ok("create_room", {{"at", {2500, 2000}}, {"name", "居間"}}).at("id");
  ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}});
  for (const std::string type : {"sliding_triple", "shutter", "hatch", "sliding_pocket"}) {
    ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", type}}}});
    const std::string smoke = ok("smoke_windowless_rooms").dump();
    EXPECT_TRUE(has(smoke, "未判定")) << type << smoke.substr(0, 1500);
    EXPECT_TRUE(has(smoke, "開く部分の割合")) << type << smoke.substr(0, 1500);
  }
}

// Light: nothing through a shutter unless its glass is given; a window with one is counted as the window, the open question said.
TEST_F(Fittings1, LightThroughThem) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  const json walls = ok("create_wall", {{"points", {{0, 0}, {5000, 0}, {5000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 150}, {"height", 2400}});
  const std::string host = walls.at("ids")[0];
  ok("place_openings", {{"host", host}, {"face_normal", {0, -1, 0}}, {"at", {2500, 0, 1000}}, {"width", 1800}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "sliding_double"}}}});
  const std::string room = ok("create_room", {{"at", {2500, 2000}}, {"name", "居間"}}).at("id");
  ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}});
  ok("set_opening_daylight", {{"host", host}, {"factor", 1.0}, {"basis", "計算テストの仮の値"}});
  const auto light = [&] {
    std::string all;
    for (const auto& r : doc::scheduleTable(m.document(), 6).rows)
      for (const auto& c : r) all += c + "|";
    return all;
  };
  const std::string window = light();
  EXPECT_FALSE(has(window, "シャッター")) << window;
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_double"}, {"cover", "shutter"}}}});
  EXPECT_TRUE(has(light(), "窓シャッター付き：開けた時の面積")) << light();
  EXPECT_TRUE(has(light(), "要確認"));
  ok("set_opening_fittings", {{"host", host}, {"fitting", kShutter}});
  EXPECT_TRUE(has(light(), "シャッター：光を通す部分の面積が未入力")) << light();
}

// 延焼のおそれのある部分: a shutter or a 雨戸 alone is no 防火設備; one a person gave is.
TEST_F(Fittings1, FireEquipmentIsOnlyAPersons) {
  ok("set_site_boundary", {{"points", {{0, -2000}, {12000, -2000}, {12000, 14000}, {0, 14000}}}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {0, 14000}}, {"end", {12000, 14000}}, {"width_m", 6}, {"frontage_m", 12}, {"kind", "42-1-1"}, {"source", "架空"}});
  ok("set_fire_spread_conditions", {{"boundaries", {{{"start", {0, -2000}}, {"end", {12000, -2000}}}}}, {"source", "架空"}});
  ok("set_project_outline", {{"items", {{"fire_zone", "quasi_fire"}}}});
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  const std::string host = ok("create_wall", {{"points", {{1000, 0}, {7000, 0}}}, {"height", 2800}, {"type", "exterior_siding"}, {"outside", "right"}}).at("ids")[0];
  ASSERT_TRUE(m.placeOpenings(host, gp_Dir(0, -1, 0), 1, 2700, 2200, 0, std::nullopt));
  ok("set_opening_fittings", {{"host", host}, {"fitting", kShutter}});
  const auto opening = [&] { return ok("fire_spread_review").at("openings").at(0); };
  EXPECT_TRUE(has(opening().at("note"), "未入力")) << opening().dump();
  EXPECT_TRUE(has(opening().at("note"), "付くだけでは防火設備としない")) << opening().dump();
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_double"}, {"cover", "amado"}}}});
  EXPECT_TRUE(has(opening().at("note"), "付くだけでは防火設備としない")) << opening().dump();
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_double"}, {"cover", "none"}}}});
  EXPECT_FALSE(has(opening().at("note"), "付くだけでは")) << opening().dump();
  EXPECT_TRUE(row().fireSpec.empty());
}

// IFC: the way each opens, and a cover as an element of its own.
TEST_F(Fittings1, Ifc) {
  const std::string host = wall(2700, 2200, 0, kShutter);
  EXPECT_TRUE(has(ifc(), ".DOOR.,.ROLLINGUP.,$)"));
  const std::pair<json, std::string> list[] = {
      {{{"type", "shutter"}, {"form", "overhead"}}, ".DOOR.,.USERDEFINED.,'"}, {{{"type", "sliding_pocket"}, {"slide", "right"}}, ".DOOR.,.SLIDING_TO_RIGHT.,$)"},
      {{{"type", "sliding_triple"}, {"slide", "left"}}, ".DOOR.,.SLIDING_TO_LEFT.,$)"}, {{{"type", "sliding_triple"}, {"slide", "both"}}, ".DOOR.,.USERDEFINED.,'"},
      {{{"type", "folding"}, {"fold", "both"}}, ".DOOR.,.DOUBLE_DOOR_FOLDING.,$)"}, {{{"type", "hatch"}}, ".DOOR.,.USERDEFINED.,'"}};
  for (const auto& [fitting, words] : list) {
    ok("set_opening_fittings", {{"host", host}, {"fitting", fitting}});
    const std::string text = ifc();
    EXPECT_TRUE(has(text, words)) << fitting.dump();
    EXPECT_FALSE(has(text, "IFCSHADINGDEVICE"));
  }
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "sliding_double"}, {"cover", "shutter"}}}});
  const std::string text = ifc();
  EXPECT_TRUE(has(text, "IFCSHADINGDEVICE("));
  EXPECT_TRUE(has(text, ",.SHUTTER.)"));
}
