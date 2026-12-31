// Lane exterior1 (docs/lanes/exterior1.md): the construction set's 部分詳細図.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
constexpr double M = 910.0;
const std::string kEave = "部分詳細図（軒先）", kVerge = "部分詳細図（けらば）", kWindow = "部分詳細図（窓まわり）", kSill = "部分詳細図（土台まわり）", kBath = "部分詳細図（浴室まわり）";
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Partial : testing::Test {
  doc::Modeler m;
  sbr::api::CommandApi api{m};
  double eave_ = 600, gable_ = 450;
  json ok(const std::string& command, json args = json::object()) {
    json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  // One storey, 8 x 6 bays; `turned`: the same with x and y changed over (its eaves then on the east and west walls).
  void house(bool turned, bool frame, const std::string& wallType = "exterior_siding") {
    const auto p = [&](double x, double y) { return turned ? json{y, x} : json{x, y}; };
    const double w = 8 * M, d = 6 * M;
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    json walls = {{"points", {p(0, 0), p(w, 0), p(w, d), p(0, d), p(0, 0)}}, {"base", 0}, {"height", 2700}};
    if (wallType.empty()) walls["thickness"] = 150;
    else walls["type"] = wallType;
    ok("create_wall", walls);
    ok("create_wall", {{"points", {p(2 * M, 0), p(2 * M, d)}}, {"type", "interior_board"}, {"base", 0}, {"height", 2700}});
    const std::string slab = ok("create_slab", {{"outline", {p(0, 0), p(w, 0), p(w, d), p(0, d)}}, {"top", 0}, {"thickness", 39}}).at("id");
    ok("define_type", {{"name", "F1"}, {"part", "floor"}, {"layers", {{{"name", "フローリング"}, {"thickness", 15}}, {{"name", "構造用合板"}, {"thickness", 24}}}}});
    ok("set_type_name", {{"ids", {slab}}, {"name", "F1"}});
    const std::string roof = ok("create_roof", {{"outline", {p(0, 0), p(w, 0), p(w, d), p(0, d)}}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4},
                                                {"eave", eave_}, {"gable_eave", gable_}, {"gable_sides", turned ? json{0, 2} : json{1, 3}}}).at("id");
    ok("set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}});
    ok("create_room", {{"at", p(1 * M, 2 * M)}, {"base", 0}, {"name", "浴室"}});
    ok("create_room", {{"at", p(5 * M, 2 * M)}, {"base", 0}, {"name", "居間"}});
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      const bool there = turned ? x1 < 300 && y1 - y0 > 3000 : y1 < 300 && x1 - x0 > 3000;
      if (!there) continue;
      json at = p(5 * M, 0);
      at.push_back(1450);
      ok("place_openings", {{"host", o.id}, {"face_normal", turned ? json{-1, 0, 0} : json{0, -1, 0}}, {"at", at}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
      ok("set_opening_fittings", {{"host", o.id}, {"fitting", {{"type", "sliding_double"}}}});
      break;
    }
    if (!frame) return;
    const std::string made = ok("generate_frame", {{"from_walls", true}, {"preview", false}, {"expected_revision", m.history().revision()}}).value("frame", std::string());
    ok("generate_foundation", {{"inputs", {{"frame", made}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  static std::vector<std::string> names(const std::vector<doc::PartialDetail>& details) {
    std::vector<std::string> out;
    for (const auto& d : details) out.push_back(d.name);
    return out;
  }
  static std::string words(const doc::PartialDetail& d) {
    std::string out;
    for (const auto& i : d.view.items)
      if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    for (const auto& k : d.view.members) out += k.text + "\n";
    for (const auto& x : d.view.dimensions) out += x.text + "\n";
    for (const auto& row : d.table.rows)
      for (const auto& c : row) out += c + "\n";
    return out;
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
};
}  // namespace

// Lane houses3 (家 A-5): the 軒樋 the eave's detail names is drawn there too (it was taken off with the 断熱範囲図's).
TEST_F(Partial, TheEavesGutterIsDrawnWhereItIsNamed) {
  house(false, true);
  std::string roof;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "roof") roof = o.id;
  ok("add_roof_part", {{"kind", "roof_gutter"}, {"roof", roof}, {"all", true}});
  const auto details = doc::partialDetails(m.document());
  ASSERT_FALSE(details.empty());
  ASSERT_EQ(details[0].name, kEave);
  const auto& view = details[0].view;
  const draw::Item* named = nullptr;  // (lane partshape1: its leader's tip, in the part at 1:5)
  for (const auto& i : view.items)
    if (i.leaderTip && has(i.text, "軒樋")) named = &i;
  ASSERT_TRUE(named) << words(details[0]);
  int near = 0;  // the gutter's own lines round the place its name points to
  for (const auto& i : view.items)
    if (i.kind == draw::Item::Kind::Polyline)
      for (const auto& p : i.points)
        if (p.Distance(named->centre) < 260.0) ++near;
  EXPECT_GE(near, 4);
}

// Each part once, its layers by name and thickness and the members by their sections, whichever way the house stands.
TEST_F(Partial, EachPartIsCutFromTheModelWhicheverWayTheHouseStands) {
  for (const bool turned : {false, true}) {
    m.newDocument();
    house(turned, true);
    const auto details = doc::partialDetails(m.document());
    ASSERT_EQ(names(details), (std::vector<std::string>{kEave, kVerge, kWindow, kSill, kBath})) << turned;
    for (const auto& d : details) {
      const std::string w = words(d);
      EXPECT_TRUE(d.scale == 5.0 || d.scale == 10.0) << d.name;
      EXPECT_TRUE(has(w, "窯業系サイディング")) << d.name << w;
      EXPECT_TRUE(has(w, "石膏ボード")) << d.name << w;
      EXPECT_FALSE(d.table.rows.empty()) << d.name;
    }
    EXPECT_TRUE(has(words(details[0]), "野地板（構造用合板） 12") && has(words(details[0]), "軒先水切り")) << words(details[0]);
    EXPECT_TRUE(has(words(details[0]), "軒の出 600")) << words(details[0]);
    EXPECT_TRUE(has(words(details[0]), "4/10")) << words(details[0]);
    // Lane partshape1: the gable's edge, cut across its slope: no gutter there.
    EXPECT_TRUE(has(words(details[1]), "けらばの出 450") && has(words(details[1]), "けらば水切り") && has(words(details[1]), "破風板")) << words(details[1]);
    EXPECT_FALSE(has(words(details[1]), "軒樋") || has(words(details[1]), "鼻隠し")) << words(details[1]);
    EXPECT_TRUE(has(words(details[2]), "窓の下端 1FL+900")) << words(details[2]);
    EXPECT_TRUE(has(words(details[2]), "幅 1,650×高さ 1,100")) << words(details[2]);
    EXPECT_TRUE(has(words(details[3]), "土台")) << words(details[3]);
    EXPECT_TRUE(has(words(details[3]), "フローリング 15")) << words(details[3]);
    EXPECT_TRUE(has(words(details[3]), "基礎天端")) << words(details[3]);
  }
}

// Lane partshape1: a unit bath stands on the foundation on its feet; the model's floor under it is left out and told so.
TEST_F(Partial, AUnitBathStandsOnTheFoundation) {
  house(false, true);
  ok("place_fixture", {{"product", "lidea-1616"}, {"position", {1 * M, 3 * M, 0}}, {"front", {0, -1}}});
  const auto details = doc::partialDetails(m.document());
  const auto at = std::find_if(details.begin(), details.end(), [](const auto& d) { return d.name == kBath; });
  ASSERT_TRUE(at != details.end());
  const std::string w = words(*at);
  EXPECT_FALSE(has(w, "石膏ボード 12.5（仕上げ")) << w;  // (a board behind the unit has no finish)
  EXPECT_TRUE(has(w, "ユニットバス 1616") && has(w, "土台水切り")) << w;
  EXPECT_FALSE(has(w, "フローリング 15")) << w;
  EXPECT_TRUE(std::any_of(at->view.calculationNotes.begin(), at->view.calculationNotes.end(), [](const auto& n) { return has(n, "ユニットバスの支持脚"); }));
  EXPECT_TRUE(std::any_of(at->table.notes.begin(), at->table.notes.end(), [](const auto& n) { return has(n, "基礎の上に据える"); }));
}

// Lane partshape1: any house. Walls whose columns show inside; tiles; a short eave with nothing under it; no eave at all.
TEST_F(Partial, TheEdgesOfOtherHousesAreDrawnAsTheyAre) {
  ok("define_type", {{"name", "真壁"}, {"part", "wall"}, {"layers", {{{"name", "窯業系サイディング"}, {"thickness", 16}}, {{"name", "通気胴縁（通気層）"}, {"thickness", 18}}, {{"name", "柱・間柱"}, {"thickness", 105}}}}});
  house(false, true, "真壁");
  std::string roof;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "roof") roof = o.id;
  ok("set_roof_type", {{"ids", {roof}}, {"type", "clay_tile"}});
  auto details = doc::partialDetails(m.document());
  ASSERT_EQ(names(details), (std::vector<std::string>{kEave, kVerge, kWindow, kSill, kBath}));
  EXPECT_TRUE(has(words(details[0]), "瓦") && has(words(details[0]), "軒樋")) << words(details[0]);
  for (const std::size_t k : {0u, 1u, 3u}) EXPECT_FALSE(has(words(details[k]), "石膏ボード")) << details[k].name << words(details[k]);
  EXPECT_FALSE(has(words(details[3]), "巾木")) << words(details[3]);

  m.newDocument();
  eave_ = 250, gable_ = 200;
  house(false, true);
  details = doc::partialDetails(m.document());
  ASSERT_GE(details.size(), 2u);
  EXPECT_EQ(details[0].name, kEave);
  EXPECT_TRUE(has(words(details[0]), "軒の出 250")) << words(details[0]);
  EXPECT_EQ(details[1].name, kVerge);
  for (const auto& d : details)
    for (const auto& i : d.view.items)
      for (const auto& p : i.points) ASSERT_TRUE(std::isfinite(p.X()) && std::isfinite(p.Y())) << d.name;

  m.newDocument();
  eave_ = 0, gable_ = 0;
  house(false, true);
  details = doc::partialDetails(m.document());
  EXPECT_EQ(names(details), (std::vector<std::string>{kWindow, kSill, kBath}));
}

// What the model does not have makes no drawing: no foundation, no window, no bath room; no build-up is told so.
TEST_F(Partial, WhatTheModelDoesNotHaveIsNotDrawn) {
  EXPECT_TRUE(doc::partialDetails(m.document()).empty());
  house(false, false);
  EXPECT_EQ(names(doc::partialDetails(m.document())), (std::vector<std::string>{kEave, kVerge, kWindow}));
  m.newDocument();
  house(false, false, "");
  const auto plain = doc::partialDetails(m.document());
  ASSERT_FALSE(plain.empty());
  EXPECT_TRUE(has(words(plain[0]), "外壁：構成 未入力")) << words(plain[0]);
}

// They are the construction set's alone, after the 矩計図, on its paper; the 1:20 eave is drawn there no more, its table stays.
TEST_F(Partial, TheyAreInTheConstructionSetAlone) {
  house(false, true);
  const auto work = set("construction");
  const auto at = [](const doc::DrawingSet& s, const std::string& name) {
    return std::find_if(s.names.begin(), s.names.end(), [&](const std::string& n) { return has(n, name); }) - s.names.begin();
  };
  const auto count = static_cast<std::ptrdiff_t>(work.names.size());
  for (const std::string& name : {kEave, kVerge, kWindow, kSill, kBath}) {
    const auto k = at(work, name);
    ASSERT_LT(k, count) << name;
    EXPECT_FALSE(work.sheets[static_cast<std::size_t>(k)].overflows) << name;
    EXPECT_TRUE(work.numbers[static_cast<std::size_t>(k)].rfind("A-", 0) == 0) << name;
    EXPECT_GT(k, at(work, "矩計図")) << name;
    EXPECT_LE(work.sheets[static_cast<std::size_t>(k)].scale, 10.0) << name;
  }
  EXPECT_LT(at(work, "部分詳細図の仕様"), count) << "their rows on one sheet";
  EXPECT_EQ(at(work, "外壁・軒先の断面"), count);
  EXPECT_LT(at(work, "外壁・屋根の構成"), count);
  for (const char* purpose : {"all", "submit"}) {
    const auto s = set(purpose);
    EXPECT_EQ(at(s, "部分詳細図"), static_cast<std::ptrdiff_t>(s.names.size())) << purpose;
    EXPECT_LT(at(s, "外壁・軒先の断面"), static_cast<std::ptrdiff_t>(s.names.size())) << purpose;
  }
}

// Lane sashshape1 (docs/lanes/sashshape1.md): the window as its real parts, with what is round it, told as the usual way once.
TEST_F(Partial, TheWindowIsDrawnAsItsRealParts) {
  house(false, true);
  const auto details = doc::partialDetails(m.document());
  ASSERT_GE(details.size(), 2u);
  const auto& d = details[1];
  ASSERT_EQ(d.name, kWindow);
  const std::string w = words(d);
  for (const char* what : {"縦断面", "横断面", "まぐさ", "窓台", "柱", "額縁", "防水テープ", "先張りの防水シート", "透湿防水シート", "シーリング", "バックアップ材", "胴縁", "釘打ちフィン", "障子の下框", "召合せの框", "ガラス"})
    EXPECT_TRUE(has(w, what)) << what << "\n" << w;
  EXPECT_FALSE(has(w, "未入力")) << w;
  EXPECT_EQ(d.scale, 5.0);
  // The extrusions are hollow and cut black: many thin fills, none a block.
  int walls = 0;
  for (const auto& i : d.view.items) {
    if (i.kind != draw::Item::Kind::Fill || i.pen != draw::Pen::Visible || i.points.size() != 4) continue;
    ++walls;
    EXPECT_TRUE(i.holes.empty());
  }
  EXPECT_GT(walls, 60);
  int told = 0;
  for (const auto& n : d.view.calculationNotes) told += has(n, "標準の納まりで描いた所");
  EXPECT_EQ(told, 1);
}

// Another way of opening has its own sheet; the same way twice has one.
TEST_F(Partial, EachWayOfOpeningHasItsSheet) {
  house(false, true);
  std::string host;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    if (y0 > 5 * M && x1 - x0 > 3000) host = o.id;
  }
  ASSERT_FALSE(host.empty());
  for (const double x : {4.0, 6.0}) {
    const auto made = ok("place_openings", {{"host", host}, {"face_normal", {0, 1, 0}}, {"at", {x * M, 6 * M, 1450}}, {"width", 600}, {"height", 900}, {"sill", 1100}});
    EXPECT_FALSE(made.is_null());
  }
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "projected"}, {"pivot", "vertical"}}}});
  const auto all = names(doc::partialDetails(m.document()));
  EXPECT_EQ(std::count(all.begin(), all.end(), kWindow), 1);
  EXPECT_EQ(std::count(all.begin(), all.end(), "部分詳細図（窓まわり：縦すべり出し窓）"), 1);
  // A kind the list of fittings has not, by its name.
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "window"}, {"type_name", "上げ下げ窓"}}}});
  const auto hung = names(doc::partialDetails(m.document()));
  EXPECT_EQ(std::count(hung.begin(), hung.end(), "部分詳細図（窓まわり：上げ下げ窓）"), 1);
  EXPECT_EQ(std::count(hung.begin(), hung.end(), "部分詳細図（窓まわり：FIX 窓）"), 0);
}
