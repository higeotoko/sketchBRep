// Lane finishspec1 (docs/lanes/finishspec1.md): the 仕上材の一覧, the 特記仕様書's usual items, the 部位の構成図 and the rule for the beams' holes. A small
// house of the test's own; every product and figure here is made up.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamHoles.h"
#include "sbr/doc/BuildUpPictures.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/FinishMaterials.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SpecInputs.h"
#include "sbr/doc/SpecSheet.h"

using namespace sbr;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct FinishSpec1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, json args) {
    const std::string before = m.document().settings().projectOutline;
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << args.dump();
    EXPECT_EQ(m.document().settings().projectOutline, before);
    return r.dump(-1, ' ', false);
  }
  void room(double x, const char* name, const char* floor, const char* wall, const char* ceiling, const char* skirting) {
    const std::string id = ok("create_room", {{"at", {x, 1800}}, {"name", name}}).value("id", std::string());
    ok("set_room_finish", {{"ids", {id}}, {"floor", floor}, {"wall", wall}, {"ceiling", ceiling}, {"skirting", skirting}});
  }
  void SetUp() override {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"thickness", 120}, {"height", 2700}});
    room(1800, "居間", "オーク複合フローリング 厚 12", "ビニルクロス", "ビニルクロス", "木製 H60");
    room(5400, "寝室", "オーク複合フローリング 厚 12", "ビニルクロス", "ビニルクロス", "木製 H60");
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::string words(const doc::DrawingSet& of, const std::string& name = {}) {
    std::string out;
    for (std::size_t i = 0; i < of.names.size(); ++i)
      if (has(of.names[i], name))
        for (const Item& t : of.sheets[i].items)
          if (t.kind == Item::Kind::Text) out += t.text + "\n";
    return out;
  }
  const doc::FinishRow* row(const std::vector<doc::FinishRow>& rows, const std::string& material, const std::string& part = {}) {
    for (const auto& r : rows)
      if (r.material == material && (part.empty() || has(r.places(), part))) return &r;
    return nullptr;
  }
  std::vector<std::string> spec(const std::string& work, const std::string& item) {
    std::vector<std::string> out;
    for (const auto& r : doc::specSheetTable(m.document(), {}).rows)
      if (r[0] == work && r[1] == item) out.push_back(r[2]);
    return out;
  }
};
using Said = std::vector<std::string>;
}  // namespace

// ---- 1. the finish materials
TEST_F(FinishSpec1, AMaterialIsOneRowWhereverItIsUsedWithTheSheetsSymbols) {
  const auto rows = doc::finishList(m.document()).rows;
  std::set<std::string> names;
  for (const auto& r : rows) EXPECT_TRUE(names.insert(r.material).second) << r.material;
  const auto* cloth = row(rows, "ビニルクロス");
  ASSERT_TRUE(cloth);
  EXPECT_TRUE(cloth->product.empty());
  std::set<std::string> known;
  for (const auto& b : doc::buildUps(m.document()).list) known.insert(b.code);
  for (const auto& r : rows)
    for (const auto& u : r.uses)
      for (const auto& c : u.codes) EXPECT_TRUE(known.count(c)) << c;
  EXPECT_TRUE(has(cloth->codes(), "WF1")) << cloth->codes();
  EXPECT_TRUE(has(cloth->codes(), "C1")) << cloth->codes();
  EXPECT_TRUE(row(rows, "オーク複合フローリング 厚 12"));
  const auto* skirting = row(rows, "木製 H60");
  ASSERT_TRUE(skirting);
  EXPECT_EQ(skirting->codes(), "―");
  EXPECT_TRUE(has(skirting->places(), "居間、寝室")) << skirting->places();
  // Nothing given: every blank says so, and nothing is made up.
  for (const auto& r : doc::finishMaterialTable(m.document()).rows) {
    EXPECT_EQ(r[3], "未入力");
    EXPECT_EQ(r[4], "未入力");
    EXPECT_EQ(r[5], "未入力");
  }
}

TEST_F(FinishSpec1, ManyAreGivenInOneCallAndStayWithTheMaterial) {
  const auto steps = m.history().undoCount();
  ok("set_finish_materials", {{"materials", {{{"symbol", "WF1"}, {"maker", "架空壁紙"}, {"product", "KA-101"}, {"color", "白"}},
                                             {{"material", "オーク複合フローリング 厚 12"}, {"maker", "架空床材"}, {"product", "YK-12"}, {"color", "淡色"}, {"size", "150 × 1818"}, {"coat", "艶消し"}, {"note", "張る向きは長手"}}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  auto rows = doc::finishList(m.document()).rows;
  EXPECT_EQ(row(rows, "ビニルクロス")->product.product, "KA-101");
  // A patch: what is not named stays, "" takes one away.
  ok("set_finish_materials", {{"materials", {{{"material", "ビニルクロス"}, {"color", ""}, {"coat", "織物調"}}}}});
  rows = doc::finishList(m.document()).rows;
  EXPECT_EQ(row(rows, "ビニルクロス")->product.maker, "架空壁紙");
  EXPECT_EQ(row(rows, "ビニルクロス")->product.color, "");
  EXPECT_EQ(row(rows, "ビニルクロス")->product.coat, "織物調");
  // The symbols are numbered again, the product stays with its material.
  ok("create_wall", {{"points", {{0, 3640}, {0, 7280}, {3640, 7280}, {3640, 3640}}}, {"type", "exterior_siding"}, {"height", 2700}});
  EXPECT_EQ(row(doc::finishList(m.document()).rows, "オーク複合フローリング 厚 12")->product.product, "YK-12");
  // The same given again is no step.
  const auto now = m.history().undoCount();
  ok("set_finish_materials", {{"materials", {{{"material", "ビニルクロス"}, {"coat", "織物調"}}}}});
  EXPECT_EQ(m.history().undoCount(), now);
}

TEST_F(FinishSpec1, OneUseMayHaveAProductOfItsOwnAndJoinAgain) {
  ok("set_finish_materials", {{"materials", {{{"material", "ビニルクロス"}, {"maker", "架空壁紙"}, {"product", "KA-101"}, {"color", "白"}}}}});
  json r = ok("set_finish_materials", {{"materials", {{{"material", "ビニルクロス"}, {"only", "C1"}, {"color", "灰"}}}}});
  int seen = 0;
  for (const auto& one : r["materials"])
    if (one["material"] == "ビニルクロス") {
      ++seen;
      EXPECT_EQ(one["maker"], "架空壁紙");
      EXPECT_EQ(one["color"], one["use"] == "" ? "白" : "灰");
    }
  EXPECT_EQ(seen, 2);
  ok("set_finish_materials", {{"materials", {{{"material", "ビニルクロス"}, {"only", "C1"}, {"together", true}}}}});
  EXPECT_EQ(doc::finishEntriesOf(m.document()).size(), 1u);
}

TEST_F(FinishSpec1, AFinishRenamedIsToldAndMoved) {
  ok("set_finish_materials", {{"materials", {{{"material", "木製 H60"}, {"maker", "架空木工"}}}}});
  json ids = json::array();
  for (const auto& r : doc::roomSchedule(m.document()).rows) ids.push_back(r.id);
  ok("set_room_finish", {{"ids", ids}, {"skirting", "木製 H45"}});
  json r = ok("finish_materials");
  ASSERT_EQ(r["unused"].size(), 1u);
  EXPECT_EQ(r["unused"][0]["material"], "木製 H60");
  r = ok("set_finish_materials", {{"materials", {{{"material", "木製 H45"}, {"from", "木製 H60"}}}}});
  EXPECT_TRUE(r["unused"].empty());
  EXPECT_EQ(row(doc::finishList(m.document()).rows, "木製 H45")->product.maker, "架空木工");
}

TEST_F(FinishSpec1, WhatCannotBeIsRefusedWithNothingChanged) {
  const auto one = [](json j) { return json{{"materials", {j}}}; };
  EXPECT_TRUE(has(refused("set_finish_materials", one({{"material", "無い材"}, {"maker", "a"}})), "無い材"));
  refused("set_finish_materials", one({{"symbol", "WF99"}, {"maker", "a"}}));
  refused("set_finish_materials", one({{"material", "ビニルクロス"}, {"price", "100"}}));
  refused("set_finish_materials", one({{"material", "ビニルクロス"}, {"maker", "a\nb"}}));
  refused("set_finish_materials", one({{"maker", "a"}}));
  refused("set_finish_materials", one({{"material", "ビニルクロス"}, {"maker", 5}}));
  refused("set_finish_materials", {{"materials", json::array()}});
}

TEST_F(FinishSpec1, TheTableIsOnTheConstructionSetAlone) {
  ok("set_finish_materials", {{"materials", {{{"symbol", "WF1"}, {"maker", "架空壁紙"}, {"product", "KA-101"}, {"color", "白"}}}}});
  const auto work = set("construction");
  EXPECT_TRUE(has(words(work, "仕上材の一覧"), "KA-101"));
  EXPECT_FALSE(words(work, "部位の構成図").empty());
  const auto submitted = set("submit");
  for (const auto& n : submitted.names) EXPECT_FALSE(has(n, "仕上材の一覧") || has(n, "部位の構成図")) << n;
  EXPECT_FALSE(has(words(submitted), "KA-101"));
  // The sheets' words are 2.5 mm or more.
  for (std::size_t i = 0; i < work.names.size(); ++i)
    if (has(work.names[i], "仕上材の一覧") || has(work.names[i], "部位の構成図"))
      for (const Item& t : work.sheets[i].items)
        if (t.kind == Item::Kind::Text) EXPECT_GE(t.height, 2.5 - 1e-6) << t.text;
}

// ---- 2. the usual items of the 特記仕様書
TEST_F(FinishSpec1, TheUsualItemsAreOpenUntilASentenceIsChosenAndItsBlanksFilled) {
  EXPECT_EQ(spec("木工事", "建方の精度"), Said{"未入力"});
  EXPECT_EQ(spec("一般", "保証"), Said{"未入力"});
  const auto steps = m.history().undoCount();
  ok("set_spec_inputs", {{"clauses", {{"erection_plumb", {{"count", " 4 "}}}, {"erection_record", true}, {"warranty_contract", true}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  const auto said = spec("木工事", "建方の精度");
  ASSERT_EQ(said.size(), 2u);
  EXPECT_TRUE(has(said[0], "4 か所")) << said[0];
  EXPECT_TRUE(has(said[0], "倒れの限度 未入力")) << said[0];  // no usual figure is written for it
  // Still open, and it says where.
  const json r = ok("spec_inputs");
  EXPECT_TRUE(std::any_of(r["missing"].begin(), r["missing"].end(), [](const json& x) { return x["item"] == "建方の精度" && x["command"] == "set_spec_inputs"; }));
  EXPECT_FALSE(std::any_of(r["missing"].begin(), r["missing"].end(), [](const json& x) { return x["item"] == "保証"; }));
  ok("set_spec_inputs", {{"clauses", {{"erection_plumb", {{"tilt", "1/999"}}}, {"erection_record", false}}}});
  ASSERT_EQ(spec("木工事", "建方の精度").size(), 1u);
  EXPECT_TRUE(has(spec("木工事", "建方の精度")[0], "4 か所")) << spec("木工事", "建方の精度")[0];
  EXPECT_TRUE(has(spec("木工事", "建方の精度")[0], "1/999"));
  // The other inputs stay, and the other way round.
  ok("set_spec_inputs", {{"items", {{"cleaning", "あり"}}}});
  EXPECT_EQ(spec("木工事", "建方の精度").size(), 1u);
  refused("set_spec_inputs", {{"clauses", {{"no_such", true}}}});
  refused("set_spec_inputs", {{"clauses", {{"erection_plumb", {{"speed", "1"}}}}}});
  refused("set_spec_inputs", {{"clauses", {{"erection_plumb", 3}}}});
}

TEST_F(FinishSpec1, AnItemMayBeSaidInThePersonsOwnWords) {
  ok("set_spec_inputs", {{"rows", {{{"work", "一般"}, {"item", "保証"}, {"words", "別紙の保証書による"}}}}});
  EXPECT_EQ(spec("一般", "保証"), Said{"別紙の保証書による"});
}

TEST_F(FinishSpec1, NoSentenceHasAFigureOfItsOwnAndEveryBlankIsInIt) {
  std::set<std::string> keys;
  for (const auto& c : doc::specClauses())
    for (const auto& s : c.sentences) {
      EXPECT_TRUE(keys.insert(s.key).second) << s.key;
      std::string rest = s.text;
      for (const auto& b : s.blanks) {
        EXPECT_TRUE(has(s.text, "{" + b.key + "}")) << s.key;
        EXPECT_FALSE(b.example.find_first_of("0123456789") != std::string::npos) << s.key;
      }
      if (const auto unit = rest.find("mm²"); unit != std::string::npos) rest.erase(unit, 4);
      EXPECT_EQ(rest.find_first_of("0123456789"), std::string::npos) << s.text;
      EXPECT_FALSE(has(doc::specSentenceWords(s, {}), "{")) << s.key;
    }
}

// ---- 3. the layers' pictures
TEST_F(FinishSpec1, TheBuildUpsAreDrawnToTheirScale) {
  const auto pictures = doc::buildUpPictures(m.document());
  ASSERT_FALSE(pictures.empty());
  EXPECT_TRUE(pictures.front().scale == 5.0 || pictures.front().scale == 10.0);
  std::string all;
  for (const auto& p : pictures)
    for (const Item& i : p.view.items)
      if (i.kind == Item::Kind::Text) all += i.text + "\n";
  for (const auto& b : doc::buildUps(m.document()).list)
    if (b.part == "外壁") {
      EXPECT_TRUE(has(all, b.code + "　外壁")) << all;
      // The two faces are as far apart as the layers are thick (model mm).
      double sum = 0;
      for (const auto& l : b.cut) sum += l.thickness;
      std::vector<double> faces;
      for (const auto& p : pictures)
        for (const Item& i : p.view.items)
          if (i.kind != Item::Kind::Text && i.points.size() == 2 && std::abs(i.points[0].X() - i.points[1].X()) < 1e-6 && std::abs(i.points[0].Y() - i.points[1].Y()) > 50) faces.push_back(i.points[0].X());
      bool found = false;
      for (const double a : faces)
        for (const double c : faces) found = found || std::abs(c - a - sum) < 1e-3;
      EXPECT_TRUE(found) << sum;
    }
}

TEST(FinishSpec1Words, ALayersWordsHaveTheirThickness) {
  const auto layers = doc::layersInWords("せっこうボード 9.5＋クロス＋合板 厚 12");
  ASSERT_EQ(layers.size(), 3u);
  EXPECT_EQ(layers[0].name, "せっこうボード");
  EXPECT_DOUBLE_EQ(layers[0].thickness, 9.5);
  EXPECT_DOUBLE_EQ(layers[1].thickness, 0.0);
  EXPECT_DOUBLE_EQ(layers[2].thickness, 12.0);
  EXPECT_TRUE(doc::layersInWords("未入力").empty());
}

// ---- 4. the holes in the beams
TEST_F(FinishSpec1, TheBeamsHolesArePersonsOwnWithTheirSource) {
  ok("set_structural_specs", {{"frame_method", "筋かい"}, {"source", "架空の設計図書"}});
  EXPECT_TRUE(has(words(set("construction"), "構造詳細図"), "梁に開けてよい孔"));
  EXPECT_FALSE(has(words(set("submit")), "梁に開けてよい孔"));
  EXPECT_TRUE(has(refused("set_beam_holes", {{"size", "径 77 まで"}}), "出所"));
  const auto steps = m.history().undoCount();
  ok("set_beam_holes", {{"size", "径 77 まで"}, {"source", "架空の指示書"}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  const std::string sheet = words(set("construction"), "構造詳細図");
  EXPECT_TRUE(has(sheet, "径 77 まで"));
  EXPECT_TRUE(has(sheet, "架空の指示書"));
  EXPECT_TRUE(has(sheet, "未入力"));
  ok("set_beam_holes", {{"size", ""}, {"source", ""}});
  EXPECT_TRUE(doc::beamHolesOf(m.document()) == doc::BeamHoles{});
}
