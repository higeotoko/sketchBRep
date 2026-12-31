// Lane partdetail2 (docs/lanes/partdetail2.md): the details' inputs (their sizes and materials), the 式台, and the drawings of the
// stair, the step and the decks part by part: what is given is written, what is not is 未入力 and never a figure.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DetailInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const std::string kBalcony = "部分詳細図（バルコニーまわり）", kStair = "部分詳細図（階段）", kSides = "部分詳細図（階段の側板と手すり）",
                  kStep = "部分詳細図（玄関まわり）", kRoof = "部分詳細図（屋上まわり）";

struct PartDetail2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0, second = 0;
  static bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
  json call(const std::string& command, const json& args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, const json& args) {
    const json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command;
    return r.value("error", std::string());
  }
  json f;
  void frame(int storeys) {
    f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", storeys}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    for (const auto& l : m.levels()) {
      if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
      if (has(l.name, "2FL")) second = l.elevation;
    }
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2900}, {"base", fl - 200}});
  }
  std::string stair(const json& more = json::object()) {
    json a{{"path", json::array({{300, 3 * M}, {3600, 3 * M}})}, {"base", fl}, {"rise", second - fl}, {"width", 800}, {"risers", 15}, {"handrail", "both"}, {"handrail_height", 850}};
    a.update(more);
    return ok("create_stair", a).at("id");
  }
  std::string entrance() {
    ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}});
    const std::string inner =
        ok("create_wall", {{"points", json::array({{4 * M, 0}, {4 * M, 2 * M}, {6 * M, 2 * M}})}, {"type", "interior_board"}, {"height", 2700}, {"base", fl}}).at("ids")[0];
    ok("place_openings", {{"host", inner}, {"face_normal", {-1, 0, 0}}, {"at", {4 * M, M, fl + 1000}}, {"width", 1200}, {"height", 2000}, {"sill", 0}});
    const std::string id = ok("create_room", {{"at", {5 * M, M}}, {"base", fl}, {"name", "玄関"}}).at("id");
    ok("generate_foundation", {{"inputs", {{"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("make_earth_floor", {{"room", id}, {"floor_offset", -180}});
    return id;
  }
  std::string balcony(const char* rail) {
    const std::string wall = ok("place_openings", {{"face_normal", {0, -1, 0}}, {"at", {2 * M, 0, fl + 1000}}, {"width", 1650}, {"height", 2000}, {"sill", 220}})["host"];
    ok("set_opening_fittings", {{"host", wall}, {"fitting", {{"type", "sliding_double"}}}});
    return ok("create_balcony", {{"host", wall}, {"at", {2 * M, -500}}, {"width", 2730}, {"depth", 910}, {"top", fl - 100}, {"rail", rail}, {"rail_height", 1100}}).at("id");
  }
  std::vector<PartialDetail> all;
  const PartialDetail* find(const std::string& name) {
    all = partialDetails(m.document());
    const auto it = std::find_if(all.begin(), all.end(), [&](const auto& d) { return d.name == name; });
    return it == all.end() ? nullptr : &*it;
  }
  static std::string words(const PartialDetail& d) {
    std::string out;
    for (const auto& i : d.view.items)
      if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    for (const auto& x : d.view.dimensions) out += x.text + "\n";
    return out;
  }
  // What was not given is drawn as usual, and the notes say so once.
  static bool toldOnce(const PartialDetail& d) {
    const auto& n = d.view.calculationNotes;
    return std::count_if(n.begin(), n.end(), [](const std::string& x) { return has(x, "標準の納まりで描いた所"); }) == 1;
  }
  static std::string cell(const PartialDetail& d, const std::string& head) {
    for (const auto& r : d.table.rows)
      if (r[0] == head) return r[1];
    return "(none)";
  }
  // On A3 at its scale, its words no smaller than 2.5 mm.
  static void fits(const PartialDetail& d) {
    draw::SheetSpec s;
    s.scale = d.scale, s.paper = "A3";
    const auto sheet = draw::layoutSheet(d.view, s);
    ASSERT_TRUE(sheet) << d.name;
    for (const auto& n : sheet->notes) EXPECT_FALSE(has(n, "does not fit")) << d.name;
    for (const auto& i : d.view.items)
      if (i.kind == draw::Item::Kind::Text) EXPECT_GE(i.height, 2.5) << d.name << ": " << i.text;
  }
  json part(const std::string& id) { return ok("detail_inputs", {{"id", id}}).at("parts").at(0); }
};
}  // namespace

// The inputs: read with what they are, set in one step, taken back, refused with the reason; kept in the file.
TEST_F(PartDetail2, TheInputsAreSetReadAndKept) {
  frame(2);
  const std::string id = stair();
  json p = part(id);
  EXPECT_EQ(p.at("part"), "stair");
  EXPECT_EQ(p.at("missing").size(), p.at("fields").size());
  const auto steps = m.history().undoCount();
  ok("set_detail_inputs", {{"id", id}, {"values", {{"tread_thickness", 30}, {"tread_material", "タモ集成材（架空）"}, {"riser_board", "yes"}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  p = part(id);
  EXPECT_EQ(p.at("missing").size() + 3, p.at("fields").size());
  EXPECT_TRUE(has(refused("set_detail_inputs", {{"id", id}, {"values", {{"tread_thickness", 5000}}}}), "踏板の厚さ"));
  EXPECT_TRUE(has(refused("set_detail_inputs", {{"id", id}, {"values", {{"riser_board", "maybe"}}}}), "yes"));
  EXPECT_TRUE(has(refused("set_detail_inputs", {{"id", id}, {"values", {{"coping_width", 100}}}}), "coping_width"));
  EXPECT_EQ(m.history().undoCount(), steps + 1) << "a refusal changes nothing";
  const std::string path = testing::TempDir() + "partdetail2.sbr";
  ASSERT_TRUE(m.save(path));
  Modeler again;
  ASSERT_TRUE(again.load(path));
  std::remove(path.c_str());
  EXPECT_EQ(detailValuesOf(*again.document().find(id)).words("tread_material"), "タモ集成材（架空）");
  EXPECT_EQ(detailValuesOf(*again.document().find(id)).number("tread_thickness"), 30.0);
  ok("set_detail_inputs", {{"id", id}, {"values", {{"tread_thickness", nullptr}, {"tread_material", ""}, {"riser_board", nullptr}}}});
  EXPECT_EQ(part(id).at("missing").size(), p.at("fields").size());
  ok("undo");
  EXPECT_EQ(detailValuesOf(*m.document().find(id)).number("tread_thickness"), 30.0);
  // A wall has none of them.
  std::string wall;
  for (const Object& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") wall = o.id;
  EXPECT_FALSE(refused("set_detail_inputs", {{"id", wall}, {"values", {{"tread_thickness", 30}}}}).empty());
}

// The stair: nothing given, the usual construction with no figure made up, told once; given, they are on the drawings and the table.
TEST_F(PartDetail2, TheStairsPartsAreTheGivenOnes) {
  frame(2);
  const std::string id = stair();
  const auto* d = find(kStair);
  ASSERT_TRUE(d);
  fits(*d);
  std::string w = words(*d);
  EXPECT_TRUE(has(w, "踏板") && has(w, "側板") && has(w, "上り始めの下の受け材") && toldOnce(*d)) << w;
  EXPECT_FALSE(has(w, "未入力") || has(w, "踏板 厚") || has(w, "側板 厚")) << w;
  EXPECT_TRUE(has(w, "床小梁")) << "the beam it lands on: " << w;
  d = find(kSides);
  ASSERT_TRUE(d);
  fits(*d);
  w = words(*d);
  EXPECT_TRUE(has(w, "手すりの受け 金物") || has(w, "手すりの支えは要確認")) << w;
  EXPECT_FALSE(has(w, "未入力") || has(w, "側板の内々")) << w;
  EXPECT_TRUE(has(w, "階段の幅 800")) << w;
  ok("set_detail_inputs", {{"id", id}, {"values", {{"tread_thickness", 33}, {"tread_material", "架空材"}, {"riser_board", "yes"}, {"riser_thickness", 6}, {"stringer_thickness", 38},
                                                   {"tread_housing", 13}, {"handrail_bracket", "架空の受け"}, {"bracket_pitch", 750}, {"foot_support", "架空の受け材"}}}});
  w = words(*find(kStair));
  EXPECT_TRUE(has(w, "踏板 厚 33　材 架空材")) << w;
  EXPECT_TRUE(has(w, "側板への差し込み 13")) << w;
  EXPECT_TRUE(has(w, "架空の受け材")) << w;
  EXPECT_TRUE(has(w, "側板 厚 38")) << w;
  w = words(*find(kSides));
  EXPECT_TRUE(has(w, "側板の内々 724")) << w;  // 800 - 2 x 38
  // The treads on a cut board, no risers.
  ok("set_detail_inputs", {{"id", id}, {"values", {{"stringer_form", "cut"}, {"riser_board", "no"}}}});
  w = words(*find(kSides));
  EXPECT_TRUE(has(w, "ささら桁")) << w;
  EXPECT_FALSE(has(w, "蹴込み板")) << w;
}

// The stair of boards has its thicknesses in the model: those are drawn, and not asked for a second time.
TEST_F(PartDetail2, TheModelsOwnSizesAreNotAskedAgain) {
  frame(2);
  const std::string id = stair({{"style", "boards"}, {"thickness", 36}, {"stringer", "both"}, {"stringer_thickness", 45}});
  const json p = part(id);
  for (const auto& f : p.at("fields")) {
    EXPECT_NE(f.at("key"), "tread_thickness");
    EXPECT_NE(f.at("key"), "stringer_thickness");
  }
  const std::string w = words(*find(kStair));
  EXPECT_TRUE(has(w, "踏板 厚 36")) << w;
  EXPECT_TRUE(has(w, "側板（両側） 厚 45")) << w;
}

// A stair that turns has its side board in both sections.
TEST_F(PartDetail2, AStairThatTurnsHasItsSideBoardToo) {
  frame(2);
  stair({{"path", json::array({{4000, 3200}, {1600, 3200}, {1600, 2280}, {4000, 2280}})}, {"width", 800}, {"risers", 18}});
  const auto* d = find(kStair);
  ASSERT_TRUE(d);
  fits(*d);
  const std::string w = words(*d);
  EXPECT_TRUE(has(w, "側板の上の端")) << w;
  d = find(kSides);  // (the upper flight's board is not taken for this one's: it would run off the paper)
  ASSERT_TRUE(d);
  fits(*d);
}

// The step: the frame's sizes from the model, the layers over the concrete as given; the platform where its back goes.
TEST_F(PartDetail2, TheStepAndItsPlatform) {
  frame(1);
  EXPECT_FALSE(find(kStep));
  const std::string id = entrance();
  const auto* d = find(kStep);
  ASSERT_TRUE(d);
  EXPECT_EQ(d->scale, 5.0) << "no door there: the step alone";
  fits(*d);
  std::string w = words(*d);
  EXPECT_TRUE(has(w, "コンクリートまで 180")) << w;
  EXPECT_FALSE(has(w, "仕上げまで") || has(w, "材 未入力") || has(w, "留め方 未入力")) << w;
  EXPECT_TRUE(has(w, "幕板の受け木") && toldOnce(*d)) << w;
  EXPECT_TRUE(has(w, "土間コンクリート 厚 150")) << w;
  ok("set_detail_inputs", {{"id", id}, {"values", {{"step_material", "架空材"}, {"doma_finish_thickness", 10}, {"doma_bed_thickness", 30}}}});
  w = words(*find(kStep));
  EXPECT_TRUE(has(w, "仕上げまで 140")) << w;
  EXPECT_TRUE(has(w, "架空材")) << w;
  EXPECT_FALSE(has(w, "式台")) << w;
  const json placed = ok("place_furnishing", {{"kind", "entrance_platform"}, {"position", {4.3 * M, M, fl}}});
  const std::string platform = placed.at("id");
  double x0, y0, z0, x1, y1, z1;
  m.document().worldBounds(*m.document().find(platform)).Get(x0, y0, z0, x1, y1, z1);
  EXPECT_NEAR(z0, fl - 180, 2) << "on the earth floor";
  EXPECT_NEAR(z1, fl - 90, 2) << "half the step";
  w = words(*find(kStep));
  EXPECT_TRUE(has(w, "式台")) << w;
  ok("undo");
  EXPECT_FALSE(has(words(*find(kStep)), "式台"));
  // No earth floor near: it stands where it was put, and says why.
  Modeler bare;
  api::CommandApi other{bare};
  const std::string said = other.execute(R"({"command":"place_furnishing","args":{"kind":"entrance_platform","position":[0,0,0]}})");
  EXPECT_TRUE(has(said, "上がり框") && has(said, "その場に置きます")) << said;
}

// The balcony: the fall, the upstands and the coping as given; what the opening's foot leaves no room for is asked about.
TEST_F(PartDetail2, TheBalconysWaterproofingAndRailing) {
  for (const char* rail : {"wall", "bars"}) {
    SCOPED_TRACE(rail);
    ok("new_document", {{"discard", true}});
    frame(1);
    const std::string id = balcony(rail);
    const auto* d = find(kBalcony);
    ASSERT_TRUE(d);
    fits(*d);
    std::string w = words(*d);
    // Lane sashshape1: what is not given is drawn in the usual way, told once in the notes, and is no row of 「未入力」.
    EXPECT_TRUE(has(w, "水勾配 1/50 以上")) << w;
    EXPECT_TRUE(has(w, "防水の立上り（建具の下） 120 以上")) << w;
    EXPECT_TRUE(has(w, std::string(rail) == "wall" ? "笠木 アルミ" : "ボルトで先の桁に")) << w;
    EXPECT_TRUE(toldOnce(*d) && has(w, "竪樋へ")) << w;
    EXPECT_FALSE(has(w, "未入力")) << w;
    EXPECT_EQ(cell(*d, "水勾配"), "(none)");
    ok("set_detail_inputs", {{"id", id}, {"values", {{"slope", 50}, {"slope_to", "out"}, {"upstand_opening", 110}, {"upstand_wall", 250}, {"coping_material", "架空の笠木"}, {"rail_fixing", "架空のボルト"}}}});
    d = find(kBalcony);
    w = words(*d);
    EXPECT_TRUE(has(w, "水勾配 1/50")) << w;
    EXPECT_TRUE(has(w, "架空の笠木") && has(w, "架空のボルト")) << w;
    EXPECT_TRUE(has(cell(*d, "防水の立上り（建具の下）"), "110（要確認：参考の基準は 120 以上）")) << cell(*d, "防水の立上り（建具の下）");
    ok("set_detail_inputs", {{"id", id}, {"values", {{"upstand_opening", 200}, {"slope", 100}}}});
    d = find(kBalcony);
    EXPECT_TRUE(has(cell(*d, "防水の立上り（建具の下）"), "しかない")) << "the window's foot is 120 over the deck";
    EXPECT_TRUE(has(cell(*d, "水勾配"), "要確認")) << "1/100 is flatter than 1/50";
    EXPECT_TRUE(std::any_of(d->table.notes.begin(), d->table.notes.end(), [](const auto& n) { return has(n, "法令の合否ではありません"); }));
  }
}

// A floor between parapets is a roof deck; the floor beside it, or one under a roof, is not.
TEST_F(PartDetail2, TheRoofDeck) {
  ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}})}});
  ok("create_wall", {{"points", json::array({{0, 0}, {5460, 0}, {5460, 7280}, {0, 7280}, {0, 0}})}, {"type", "exterior_siding"}, {"base", 600}, {"height", 2700}});
  ok("create_slab", {{"outline", json::array({{0, 3640}, {5460, 3640}, {5460, 7280}, {0, 7280}})}, {"top", 3500}, {"thickness", 150}});
  const std::string deck = ok("create_slab", {{"outline", json::array({{60, 60}, {5400, 60}, {5400, 3560}, {60, 3560}})}, {"top", 3400}, {"thickness", 150}}).at("id");
  EXPECT_TRUE(roofDeckIds(m.document()).empty());
  EXPECT_FALSE(find(kRoof));
  ok("create_wall", {{"points", json::array({{0, 3560}, {0, 0}, {5460, 0}, {5460, 3560}})}, {"thickness", 150}, {"base", 3300}, {"height", 1200}});
  EXPECT_EQ(roofDeckIds(m.document()), std::vector<ObjectId>{deck});
  const auto* d = find(kRoof);  // no door yet: from parapet to parapet
  ASSERT_TRUE(d);
  fits(*d);
  EXPECT_TRUE(has(cell(*d, "出入りの建具"), "未入力"));
  ok("create_wall", {{"points", json::array({{0, 3640}, {5460, 3640}})}, {"type", "exterior_siding"}, {"base", 3300}, {"height", 2900}, {"outside", "right"}});
  ok("place_openings", {{"at", {2730, 3640, 4000}}, {"width", 1650}, {"height", 2000}, {"sill", 320}, {"fitting", {{"type", "sliding_double"}}}});
  ok("set_detail_inputs", {{"id", deck}, {"values", {{"waterproof", "架空の防水"}, {"slope", 50}, {"drain", "架空のドレン"}}}});
  d = find(kRoof);
  ASSERT_TRUE(d);
  fits(*d);
  const std::string w = words(*d);
  EXPECT_TRUE(has(w, "パラペットの高さ 1,100")) << w;
  EXPECT_TRUE(has(w, "床の防水 架空の防水")) << w;
  EXPECT_TRUE(has(w, "架空のドレン")) << w;
  EXPECT_TRUE(has(w, "水勾配 1/50")) << w;
  EXPECT_TRUE(has(w, "床から 220")) << w;
  EXPECT_TRUE(has(w, "笠木 アルミ")) << w;
  EXPECT_TRUE(has(w, "サッシの下枠")) << w;  // the door's own sash stands there, as on the balcony's sheet
}

// The construction set alone has them.
TEST_F(PartDetail2, OnlyTheConstructionSet) {
  frame(2);
  stair();
  for (const char* purpose : {"construction", "submit", "all"}) {
    DrawingSetSpec spec;
    spec.purpose = purpose;
    int found = 0;
    const auto set = drawingSet(m.document(), spec);
    ASSERT_TRUE(set) << set.error();
    for (std::size_t i = 0; i < set->names.size(); ++i)
      if (has(set->names[i], "階段の側板と手すり")) {
        ++found;
        EXPECT_FALSE(set->sheets[i].overflows);
      }
    EXPECT_EQ(found > 0, std::string(purpose) == "construction") << purpose;
  }
}

// Lane drawfix3: a handrail is told in one way on every sheet, its diameter only when given; no bracket on a wall that is not there.
TEST_F(PartDetail2, AHandrailAndItsWall) {
  frame(2);
  const std::string id = stair();
  std::string w = words(*find(kStair)) + words(*find(kSides));
  EXPECT_FALSE(has(w, "径 35")) << "a size nobody gave: " << w;
  EXPECT_FALSE(has(w, "手すり 径") || has(w, "未入力")) << w;
  EXPECT_FALSE(has(w, "手すりの受け")) << "a bracket in the air: " << w;
  EXPECT_TRUE(has(w, "この側に壁が無い")) << w;
  ok("create_wall", {{"points", json::array({{200, 3 * M + 470}, {3700, 3 * M + 470}})}, {"type", "interior_board"}, {"height", 2 * 2700}, {"base", fl}});
  ok("create_wall", {{"points", json::array({{200, 3 * M - 470}, {3700, 3 * M - 470}})}, {"type", "interior_board"}, {"height", 2 * 2700}, {"base", fl}});
  ok("set_detail_inputs", {{"id", id}, {"values", {{"handrail_diameter", 32}}}});
  const auto* d = find(kStair);
  w = words(*d);
  EXPECT_TRUE(has(w, "手すり 径 32")) << w;
  EXPECT_TRUE(has(w, "手すりの受け 金物")) << w;
  EXPECT_FALSE(has(w, "この側に壁が無い")) << w;
  EXPECT_TRUE(has(cell(*d, "手すり"), "径 32")) << cell(*d, "手すり");
  EXPECT_FALSE(has(cell(*d, "手すり"), "径 未入力")) << cell(*d, "手すり");
}

// Lane drawfix3: an opening's foot nearer the deck than the basis: how much is short is said, nothing passed or failed.
TEST_F(PartDetail2, TheRoomUnderAnOpeningIsToldAsItIs) {
  for (const auto& [top, said] : std::vector<std::pair<double, std::string>>{{-80, "まで 100：参考 120 に 20 足りない"}, {-40, "まで 60：参考 120 に 60 足りない"}, {-200, ""}}) {
    SCOPED_TRACE(top);
    ok("new_document", {{"discard", true}});
    frame(1);
    const std::string wall = ok("place_openings", {{"face_normal", {0, -1, 0}}, {"at", {2 * M, 0, fl + 1000}}, {"width", 1650}, {"height", 2000}, {"sill", 220}})["host"];
    ok("set_opening_fittings", {{"host", wall}, {"fitting", {{"type", "sliding_double"}}}});
    ok("create_balcony", {{"host", wall}, {"at", {2 * M, -500}}, {"width", 2730}, {"depth", 910}, {"top", fl + top}, {"rail", "wall"}, {"rail_height", 1100}});
    const auto* d = find(kBalcony);
    ASSERT_TRUE(d);
    const std::string is = cell(*d, "防水の立上り（建具の下）");
    if (said.empty()) EXPECT_FALSE(has(is, "足りない")) << is;
    else EXPECT_TRUE(has(is, said)) << is;
    EXPECT_EQ(has(words(*d), "（今は "), !said.empty()) << "beside the name of the upstand, what there is";
  }
}

// Lane drawfix3: the gap under a sill is the packing on every section that shows it, by its own height and kind.
TEST_F(PartDetail2, ThePackingUnderTheSill) {
  for (const double gap : {20.0, 35.0}) {
    SCOPED_TRACE(gap);
    ok("new_document", {{"discard", true}});
    f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"sill_packing", gap}, {"interior_sills", {{{"from", {4, 0}}, {"to", {4, 2}}}}}}},
                              {"preview", false}, {"expected_revision", m.history().revision()}});
    for (const auto& l : m.levels())
      if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2900}, {"base", fl - 200}});
    entrance();
    const std::string want = "基礎パッキン " + std::to_string(static_cast<int>(gap));
    EXPECT_TRUE(has(words(*find(kStep)), want)) << words(*find(kStep));
    const auto* d = find("部分詳細図（土台まわり）");
    ASSERT_TRUE(d);
    const auto named = [&](const std::string& what) { return std::any_of(d->view.items.begin(), d->view.items.end(), [&](const auto& x) { return x.kind == draw::Item::Kind::Text && x.text == what; }); };
    EXPECT_TRUE(named(want));
    const auto sections = kanabakariDrawings(m.document());  // the 矩計図
    ASSERT_FALSE(sections.empty());
    for (const auto& k : sections)
      EXPECT_TRUE(std::any_of(k.view.members.begin(), k.view.members.end(), [&](const auto& x) { return x.text == want; })) << k.name;
    ok("set_structural_specs", {{"underfloor_vent", "airtight"}, {"source", "架空の設計図書"}});
    d = find("部分詳細図（土台まわり）");
    EXPECT_TRUE(named("気密パッキン " + std::to_string(static_cast<int>(gap))));
  }
}
