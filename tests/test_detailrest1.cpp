// Lane detailrest1 (docs/lanes/detailrest1.md): the construction set's details of the entrance, the balcony, the stair and an
// inner door, the table of the heights and of where the floors change: from the model alone, not where the house has none.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/CeilingPlan.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/WorkHeights.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const std::string kEntrance = "部分詳細図（玄関まわり）", kBalcony = "部分詳細図（バルコニーまわり）", kStair = "部分詳細図（階段）",
                  kDoor = "部分詳細図（室内の戸まわり）";

struct DetailRest1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  std::string entrance, hall, outer, inner;
  static bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
  static bool toldOnce(const PartialDetail& d) {
    const auto& n = d.view.calculationNotes;
    return std::count_if(n.begin(), n.end(), [](const std::string& x) { return has(x, "標準の納まりで描いた所"); }) == 1;
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // A 玄関 (4 × 2 bays of the south-east corner) with an outer door and an inner one to the hall, on a frame and a foundation.
  void house(int storeys = 1) {
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", storeys}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    for (const auto& l : m.levels())
      if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
    ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}});
    // The outer walls run down past the earth floor, so a door's foot may stand on it.
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                       {"height", 2900}, {"base", fl - 200}});
    inner = ok("create_wall", {{"points", json::array({{4 * M, 0}, {4 * M, 2 * M}, {6 * M, 2 * M}})}, {"type", "interior_board"},
                               {"height", 2700}, {"base", fl}}).at("ids")[0];
    ok("place_openings", {{"host", inner}, {"face_normal", {-1, 0, 0}}, {"at", {4 * M, M, fl + 1000}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
    ok("set_opening_fittings", {{"host", inner}, {"fitting", {{"type", "swing_single"}}}});
    entrance = ok("create_room", {{"at", {5 * M, M}}, {"base", fl}, {"name", "玄関"}}).at("id");
    hall = ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", fl}, {"name", "ホール"}}).at("id");
    ok("generate_foundation", {{"inputs", {{"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  const PartialDetail* find(const std::vector<PartialDetail>& all, const std::string& name) const {
    const auto it = std::find_if(all.begin(), all.end(), [&](const auto& d) { return d.name == name; });
    return it == all.end() ? nullptr : &*it;
  }
  static std::string words(const PartialDetail& d) {
    std::string out;
    for (const auto& i : d.view.items)
      if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    for (const auto& k : d.view.members) out += k.text + "\n";
    for (const auto& x : d.view.dimensions) out += x.text + "\n";
    return out;
  }
  static std::string cell(const draw::Table& t, const std::string& head, std::size_t column = 1) {
    for (const auto& r : t.rows)
      if (r[0] == head) return column < r.size() ? r[column] : "";
    return "(none)";
  }
};
}  // namespace

// The step between the earth floor and the raised one, and the foot of the door from outside: the model's heights; what is
// not given is 未入力.
TEST_F(DetailRest1, TheEntranceIsCutAtItsDoorAndAtItsStep) {
  house();
  EXPECT_FALSE(find(partialDetails(m.document()), kEntrance)) << "no earth floor yet";
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}});
  auto all = partialDetails(m.document());
  const auto* d = find(all, kEntrance);
  ASSERT_TRUE(d);
  std::string w = words(*d);
  EXPECT_TRUE(has(w, "上がり框 幅 ")) << w;
  EXPECT_TRUE(has(w, "土間コンクリート 厚 150")) << w;
  EXPECT_TRUE(has(w, "FL-180")) << w;
  EXPECT_FALSE(has(w, "a 玄関の戸の下")) << w;
  EXPECT_TRUE(has(cell(d->table, "玄関の戸"), "未入力"));
  EXPECT_EQ(cell(d->table, "土間の仕上げ"), "未入力");

  // With a door from outside and a porch in front of it.
  outer = ok("place_openings", {{"face_normal", {0, -1, 0}}, {"at", {5 * M, 0, fl + 900}}, {"width", 900}, {"height", 2200}, {"sill", 20}})["host"];
  ok("set_opening_fittings", {{"host", outer}, {"fitting", {{"type", "swing_single"}}}});
  ok("make_porch", {{"host", outer}, {"opening", 1}, {"type", "canopy"}, {"width", 1365}, {"depth", 910}, {"top", fl - 200}, {"ground", 0}});
  ok("set_room_finish", {{"id", entrance}, {"floor", "タイル（架空）"}});
  all = partialDetails(m.document());
  d = find(all, kEntrance);
  ASSERT_TRUE(d);
  w = words(*d);
  EXPECT_TRUE(has(w, "a 玄関の戸の下（断面）")) << w;
  EXPECT_TRUE(has(w, "ポーチの仕上げ") && has(w, "ポーチのコンクリート")) << w;
  // The step on the same sheet, twice as large, under the door's foot; each part named once in its picture.
  EXPECT_EQ(d->scale, 10.0);
  EXPECT_EQ(d->view.secondScale, 5.0) << "said with the sheet's own scale";
  EXPECT_TRUE(has(w, "b 上がり框（断面）　縮尺 1:5")) << w;
  EXPECT_FALSE(find(all, "部分詳細図（上がり框・土間）"));
  EXPECT_EQ(cell(d->table, "土間の仕上げ"), "タイル（架空）");
  EXPECT_TRUE(has(cell(d->table, "ポーチの高さ"), "（土間から -20）")) << cell(d->table, "ポーチの高さ");
  EXPECT_TRUE(has(cell(d->table, "戸の下端"), "（土間と同じ高さ）")) << cell(d->table, "戸の下端");
  // base502: the porch stands on the wall's face, the 立上り further in: the space between them is said, not left as if it were filled.
  EXPECT_TRUE(has(cell(d->table, "ポーチと基礎の間"), "目地材を入れる（標準）")) << w;
}

// The balcony's floor against the room's and the window's foot onto it; its waterproofing as given, else 未入力.
TEST_F(DetailRest1, TheBalconyIsCutThroughTheWindowOntoIt) {
  house();
  EXPECT_FALSE(find(partialDetails(m.document()), kBalcony));
  outer = ok("place_openings", {{"face_normal", {0, -1, 0}}, {"at", {2 * M, 0, fl + 1000}}, {"width", 1650}, {"height", 2000}, {"sill", 220}})["host"];
  ok("set_opening_fittings", {{"host", outer}, {"fitting", {{"type", "sliding_double"}}}});
  const std::string id = ok("create_balcony", {{"host", outer}, {"at", {2 * M, -500}}, {"width", 2730}, {"depth", 910}, {"top", fl - 100}, {"rail", "bars"},
                                               {"rail_height", 1100}}).at("id");
  auto all = partialDetails(m.document());
  const auto* d = find(all, kBalcony);
  ASSERT_TRUE(d);
  const std::string w = words(*d);
  EXPECT_TRUE(has(w, "手すりの高さ 1,100")) << w;
  EXPECT_TRUE(has(w, "FL-100")) << w;
  EXPECT_TRUE(has(w, "出 910")) << w;
  EXPECT_EQ(cell(d->table, "床から建具の下端まで"), "120");
  EXPECT_EQ(cell(d->table, "床の防水"), "未入力");
  // Lane drawreview7 (例題E): the 外部仕上げ's word for the balcony is its 防水 when it names one, on every sheet.
  ok("set_project_outline", {{"items", {{"ext_balcony", "タイル（架空）"}}}});
  EXPECT_EQ(balconyWaterproof(m.document(), *m.document().find(id)), "");
  ok("set_project_outline", {{"items", {{"ext_balcony", "FRP防水 外部（架空）"}}}});
  all = partialDetails(m.document());
  d = find(all, kBalcony);
  ASSERT_TRUE(d);
  EXPECT_EQ(cell(d->table, "床の防水"), "FRP防水 外部（架空）");
  ok("set_project_outline", {{"items", {{"ext_balcony", ""}}}});
  EXPECT_EQ(balconyFinishWords(m.document()), "");
  ok("change_balcony", {{"id", id}, {"waterproof", "FRP防水（架空）"}});
  EXPECT_EQ(balconyFinishWords(m.document()), "FRP防水（架空）");
  all = partialDetails(m.document());
  d = find(all, kBalcony);
  ASSERT_TRUE(d);
  EXPECT_EQ(cell(d->table, "床の防水"), "FRP防水（架空）");
}

// Lane drawreview7 (例題K): a wall's light whose front is outdoors is no room's in the 天井の器具表, as in the 照明の表; one that
// faces in is its room's.
TEST_F(DetailRest1, ALightFacingOutIsNoRooms) {
  house();
  const auto roomOf = [&](const std::string& id) {
    for (const auto& f : ceilingFittings(m.document(), draw::planView(fl + 1000.0)))
      if (f.id == id) return f.room;
    return std::string("(none)");
  };
  const std::string out = ok("place_device", {{"kind", "wall_light"}, {"position", {5 * M, -65, fl + 2000}}, {"front", {0, -1}}}).at("id");
  const std::string in = ok("place_device", {{"kind", "wall_light"}, {"position", {4.5 * M, 65, fl + 2000}}, {"front", {0, 1}}}).at("id");
  EXPECT_EQ(roomOf(out), "");
  EXPECT_EQ(roomOf(in), "玄関");
}

// The stair from floor to floor: its risers and treads as they are; one from no floor is not told as the storeys' stair.
TEST_F(DetailRest1, TheStairIsCutAtItsFootAndItsTop) {
  house(2);
  double second = 0;
  for (const auto& l : m.levels())
    if (has(l.name, "2FL")) second = l.elevation;
  ASSERT_GT(second, fl);
  const std::string id = ok("create_stair", {{"path", json::array({{300, 3 * M}, {3600, 3 * M}})}, {"base", fl}, {"rise", second - fl}, {"width", 800}, {"risers", 15},
                                             {"handrail", "both"}, {"handrail_height", 850}}).at("id");
  auto all = partialDetails(m.document());
  const auto* d = find(all, kStair);
  ASSERT_TRUE(d);
  const std::string w = words(*d);
  EXPECT_TRUE(has(w, "蹴上 ")) << w;
  EXPECT_TRUE(has(w, "踏面 ")) << w;
  EXPECT_TRUE(has(w, "手すり 850")) << w;
  EXPECT_TRUE(has(w, "b 上がりきり（断面）")) << w;
  EXPECT_TRUE(has(cell(d->table, "蹴上"), "15段")) << cell(d->table, "蹴上");
  EXPECT_EQ(cell(d->table, "踏板"), "(none)") << "nothing given: told once in the note";
  EXPECT_TRUE(toldOnce(*d) && !has(w, "未入力")) << w;
  // No floor where one steps off: said so; with one, not.
  const auto told = [&](const PartialDetail& x) {
    return std::any_of(x.view.calculationNotes.begin(), x.view.calculationNotes.end(), [](const std::string& n) { return has(n, "床がモデルにありません"); });
  };
  EXPECT_FALSE(told(*d)) << "the frame's floor boards are there";
  std::vector<std::string> floor;
  for (const auto& q : m.document().objects()) {
    if (q.isContainer() || q.id == id) continue;
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(q).Get(x0, y0, z0, x1, y1, z1);
    if (z1 > second - 60 && z1 < second + 10 && z1 - z0 < 110 && x0 < 3950 && x1 > 3650 && y0 < 3 * M + 10 && y1 > 3 * M - 10) floor.push_back(q.id);
  }
  ASSERT_FALSE(floor.empty());
  ok("delete", {{"ids", floor}});
  all = partialDetails(m.document());
  d = find(all, kStair);
  ASSERT_TRUE(d);
  EXPECT_TRUE(told(*d));
  EXPECT_TRUE(has(cell(d->table, "上がりきりの先の床"), "要確認"));
  ok("move", {{"ids", {id}}, {"vector", {0, 0, 137}}});
  EXPECT_FALSE(find(partialDetails(m.document()), kStair));
}

// An inner door: the wall's thickness for its frame; the frame itself is not in the model.
TEST_F(DetailRest1, TheInnerDoorTellsTheWallItsFrameGoesIn) {
  house();
  auto all = partialDetails(m.document());
  const auto* d = find(all, kDoor);
  ASSERT_TRUE(d);
  const std::string w = words(*d);
  EXPECT_TRUE(has(w, "戸の下（断面）")) << w;
  EXPECT_TRUE(has(w, "戸の上端 ")) << w;
  EXPECT_FALSE(has(w, "窓")) << w;
  EXPECT_FALSE(has(w, "外壁")) << w;
  EXPECT_TRUE(has(cell(d->table, "壁の厚さ"), "枠の見込み")) << cell(d->table, "壁の厚さ");
  EXPECT_EQ(cell(d->table, "枠（材・見付・見込み・ちり）"), "標準（図のとおり）");
  EXPECT_TRUE(has(w, "上枠") && has(w, "戸当たり") && has(w, "ケーシング") && toldOnce(*d)) << w;
  EXPECT_EQ(cell(d->table, "同じ符号の数"), "1 か所");
  ok("delete_openings", {{"host", inner}, {"openings", {1}}});
  EXPECT_FALSE(find(partialDetails(m.document()), kDoor));
}

// Every height from the GL and from the FL, the same place in both; from the ±0 too when it is not the GL.
TEST_F(DetailRest1, TheHeightsAreToldFromEachMark) {
  EXPECT_TRUE(heightTable(m.document()).rows.empty());
  house();
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}});
  const draw::Table t = heightTable(m.document());
  ASSERT_EQ(t.headers.size(), 4u) << "the drawings' ±0 is the GL";
  double gl = 1e9;
  for (const auto& l : m.levels())
    if (has(l.name, "GL")) gl = l.elevation;
  EXPECT_EQ(cell(t, "GL", 1), "±0");
  EXPECT_EQ(cell(t, "1FL", 2), "±0");
  EXPECT_EQ(cell(t, "玄関の土間", 2), "-180");
  EXPECT_EQ(cell(t, "玄関の土間", 1), "+" + std::to_string(std::lround(fl - 180 - gl)));
  EXPECT_NE(cell(t, "基礎の下端", 1), "(none)");
}

// Where the finish or the height changes at a door, once; the trim is not made up.
TEST_F(DetailRest1, TheFloorsChangeIsToldWhereItIs) {
  house();
  ok("set_room_finish", {{"id", entrance}, {"floor", "タイル（架空）"}});
  ok("set_room_finish", {{"id", hall}, {"floor", "フローリング"}});
  const draw::Table t = floorChangeTable(m.document());
  ASSERT_EQ(t.rows.size(), 1u);
  EXPECT_TRUE(has(t.rows[0][1], "玄関") && has(t.rows[0][1], "ホール"));
  EXPECT_TRUE(has(t.rows[0][3], "タイル") && has(t.rows[0][3], "フローリング"));
  EXPECT_EQ(t.rows[0][4], "なし");
  EXPECT_EQ(t.rows[0].back(), "未入力");
  ok("set_room_finish", {{"id", entrance}, {"floor", "フローリング"}});
  EXPECT_TRUE(floorChangeTable(m.document()).rows.empty());
}

// The construction set alone has them, each inside its paper; the sections tell the ground under the foundation.
TEST_F(DetailRest1, TheyAreInTheConstructionSetAlone) {
  house();
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}});
  ok("set_room_finish", {{"id", hall}, {"floor", "フローリング"}});
  for (const char* purpose : {"construction", "submit", "all"}) {
    DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto set = drawingSet(m.document(), spec);
    ASSERT_TRUE(set) << set.error();
    const bool work = std::string(purpose) == "construction";
    bool ground = false;
    for (const std::string& name : {kEntrance, kDoor, std::string(kHeightTableTitle), std::string(kFloorChangeTableTitle)}) {
      const auto it = std::find_if(set->names.begin(), set->names.end(), [&](const std::string& n) { return has(n, name); });
      EXPECT_EQ(it != set->names.end(), work) << purpose << " " << name;
      if (it != set->names.end()) EXPECT_FALSE(set->sheets[static_cast<std::size_t>(it - set->names.begin())].overflows) << name;
    }
    for (const auto& sheet : set->sheets)
      for (const auto& i : sheet.items) ground = ground || has(i.text, "基礎の下の地盤：長期許容応力度 未入力");
    EXPECT_EQ(ground, work) << purpose;
  }
}
