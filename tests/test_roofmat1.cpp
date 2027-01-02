// Lane roofmat1 (docs/lanes/roofmat1.md): the 材料・厚さ・仕上げ・留め方 of the 野地板・鼻隠し・けらばの腕木, roof by roof: one changed, all made
// alike, one undo step; the same words on every sheet, in the take-off and in the IFC; nothing put in that was not given.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionRoofParts.h"
#include "sbr/RoofTypes.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofBoards.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/RoofPlan.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SpecSheet.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
struct RoofMat1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId, upper, lower;
  json call(const std::string& command, json args = json::object(), bool ok = true) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_EQ(r.value("ok", false), ok) << command << ": " << r.dump().substr(0, 700);
    return ok ? r.value("result", json::object()) : r;
  }
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  std::string roofOf(const json& args) {
    std::set<std::string> before;
    for (const auto& o : m.document().objects()) before.insert(o.id);
    call("create_roof", args);
    for (const auto& o : m.document().objects())
      if (!before.count(o.id) && o.attributes.count("kind") && o.attributes.at("kind") == "roof") return o.id;
    return {};
  }
  // Two storeys: a gable over the upper one, a 下屋 at its wall; one frame follows both.
  void twoRoofs(json parts = {{"sheathing", {{"thickness", 12}}}, {"fascia", {{"thickness", 24}, {"depth", 180}}}}) {
    const json first = frame({{"x_bays", 8}, {"y_bays", 8}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"}, {"eave_projection", 0},
                              {"first_floor", {{"outline", json::array({{0, 0}, {8, 0}, {8, 4}, {6, 4}, {6, 8}, {2, 8}, {2, 4}, {0, 4}})}}},
                              {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
    double second = 0, eave = 0;
    for (const auto& l : m.levels()) {
      if (l.id == first.at("levels").at("second_fl").get<std::string>()) second = l.elevation;
      if (l.id == first.at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
    }
    lower = roofOf({{"outline", json::array({{2 * M, 4 * M}, {6 * M, 4 * M}, {6 * M, 8 * M}, {2 * M, 8 * M}})},
                    {"kind", "hip"}, {"wall_sides", {0}}, {"height", second}, {"pitch", 4}, {"eave", 750}});
    upper = roofOf({{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", eave}, {"pitch", 4},
                    {"eave", 600}, {"gable_eave", 455}});
    ASSERT_FALSE(lower.empty());
    ASSERT_FALSE(upper.empty());
    call("rename", {{"id", lower}, {"name", "下屋"}});
    call("rename", {{"id", upper}, {"name", "大屋根"}});
    frame({{"roof_parts", parts}});
  }
  std::set<std::string> said(const std::string& roof, const std::string& role, const char* key) {
    std::set<std::string> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.count("kind") && o.attributes.at("kind") == role && construction::roofOfFramePart(o.attributes.at("frame_key")) == roof)
        out.insert(o.attributes.count(key) ? o.attributes.at(key) : "");
    return out;
  }
  json roofRow(const std::string& roof) {
    const json all = call("roof_members");
    for (const auto& r : all.at("roofs"))
      if (r.at("id") == roof) return r;
    return {};
  }
  static std::string table(const draw::Table& t) {
    std::string all;
    for (const auto& row : t.rows) {
      for (const auto& cell : row) all += cell + "|";
      all += "\n";
    }
    return all;
  }
};
using Set = std::set<std::string>;
}  // namespace

TEST_F(RoofMat1, OneRoofAloneThenAllAlike) {
  twoRoofs();
  json at = call("roof_members");
  ASSERT_EQ(at.at("roofs").size(), 2u);
  // Nothing was given: nothing is said, and the words offered are nowhere in the model.
  for (const auto& r : at.at("roofs")) {
    EXPECT_FALSE(r.at("fascia").contains("material"));
    EXPECT_EQ(r.at("open").size(), 6u) << r.dump();
    EXPECT_GT(r.at("made").at("fascia").get<int>(), 0);
  }
  EXPECT_FALSE(at.at("candidates").at("fascia").at("material").empty());
  EXPECT_EQ(said(upper, "fascia", "part_material"), Set{""});
  // One roof must be chosen when there are two.
  const json refused = call("set_roof_members", {{"fascia", {{"material", "すぎ"}}}}, false);
  EXPECT_NE(refused.dump().find("all: true"), std::string::npos) << refused;

  const std::size_t steps = m.history().undoCount();
  json done = call("set_roof_members", {{"roof", lower}, {"fascia", {{"material", "すぎ（架空）"}, {"finish", "塗装（架空）"}, {"fixing", "N65（架空）"}}}});
  EXPECT_FALSE(done.at("frame_made_again").get<bool>());
  EXPECT_EQ(done.at("changed"), json::array({lower}));
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(said(lower, "fascia", "part_material"), Set{"すぎ（架空）"});
  EXPECT_EQ(said(lower, "fascia", "part_finish"), Set{"塗装（架空）"});
  EXPECT_EQ(said(upper, "fascia", "part_material"), Set{""});
  EXPECT_EQ(roofRow(lower).at("own"), json::array({"fascia"}));
  // Kept by a frame made again, whose parts are none of them taken for edited by hand.
  frame();
  EXPECT_EQ(said(lower, "fascia", "part_fixing"), Set{"N65（架空）"});
  EXPECT_EQ(said(upper, "fascia", "part_fixing"), Set{""});

  // A size for one roof: the frame again, one step; the other roof stays.
  const std::size_t before = m.history().undoCount();
  done = call("set_roof_members", {{"roof", lower}, {"sheathing", {{"thickness", 15}, {"material", "合板（架空）"}}}});
  EXPECT_TRUE(done.at("frame_made_again").get<bool>());
  EXPECT_EQ(m.history().undoCount(), before + 1);
  EXPECT_EQ(said(lower, "roof_sheathing", "thickness_mm"), Set{"15"});
  EXPECT_EQ(said(upper, "roof_sheathing", "thickness_mm"), Set{"12"});
  m.history().undo();
  EXPECT_EQ(said(lower, "roof_sheathing", "thickness_mm"), Set{"12"});
  EXPECT_EQ(said(lower, "roof_sheathing", "part_material"), Set{""});
  EXPECT_EQ(said(lower, "fascia", "part_material"), Set{"すぎ（架空）"});
  m.history().redo();
  EXPECT_EQ(said(lower, "roof_sheathing", "thickness_mm"), Set{"15"});

  // All alike, from the one: nothing of their own left.
  const std::size_t last = m.history().undoCount();
  call("set_roof_members", {{"all", true}, {"like", lower}});
  EXPECT_EQ(m.history().undoCount(), last + 1);
  EXPECT_EQ(said(upper, "roof_sheathing", "thickness_mm"), Set{"15"});
  EXPECT_EQ(said(upper, "fascia", "part_finish"), Set{"塗装（架空）"});
  for (const auto& r : {lower, upper}) EXPECT_TRUE(roofRow(r).at("own").empty());
  // Emptied again: 未入力. The same once more: no step.
  call("set_roof_members", {{"all", true}, {"fascia", {{"material", nullptr}}}});
  EXPECT_EQ(said(upper, "fascia", "part_material"), Set{""});
  const std::size_t same = m.history().undoCount();
  EXPECT_TRUE(call("set_roof_members", {{"all", true}, {"fascia", {{"material", ""}}}}).at("changed").empty());
  EXPECT_EQ(m.history().undoCount(), same);
  // Not made on one roof.
  call("set_roof_members", {{"roof", lower}, {"fascia", nullptr}});
  EXPECT_TRUE(said(lower, "fascia", "part_finish").empty());
  EXPECT_FALSE(said(upper, "fascia", "part_finish").empty());
  EXPECT_TRUE(roofRow(lower).at("fascia").is_null());
}

TEST_F(RoofMat1, WhatCannotBeTakenChangesNothing) {
  twoRoofs({{"sheathing", {{"thickness", 12}}}});
  const auto revision = m.history().revision();
  for (const json& bad : {json{{"roof", "無い屋根"}, {"sheathing", {{"material", "x"}}}}, json{{"all", true}}, json{{"all", true}, {"sheathing", {{"color", "x"}}}},
                          json{{"all", true}, {"fascia", {{"material", "すぎ"}}}},  // its sizes are the person's: none made up
                          json{{"all", true}, {"sheathing", {{"thickness", 500}}}}, json{{"all", true}, {"roof", upper}, {"sheathing", {{"material", "x"}}}},
                          json{{"all", true}, {"sheathing", {{"material", "a\nb"}}}}, json{{"roof", upper}, {"sheathing", {{"thickness", "12"}}}}}) {
    call("set_roof_members", bad, false);
    EXPECT_EQ(m.history().revision(), revision) << bad;
  }
}

// A part changed by hand is asked about, and stays when it is said so.
TEST_F(RoofMat1, HandEditedParts) {
  twoRoofs();
  std::string board;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key") && o.attributes.count("kind") && o.attributes.at("kind") == "fascia" && board.empty()) board = o.id;
  call("move", {{"ids", {board}}, {"vector", {0, 0, 37}}});
  // Words alone move nothing: no question.
  call("set_roof_members", {{"all", true}, {"fascia", {{"material", "すぎ（架空）"}}}});
  EXPECT_EQ(m.document().find(board)->attributes.at("part_material"), "すぎ（架空）");
  const auto revision = m.history().revision();
  const json asked = call("set_roof_members", {{"all", true}, {"fascia", {{"thickness", 30}}}}, false);
  EXPECT_NE(asked.dump().find("requires_decision"), std::string::npos) << asked;
  EXPECT_EQ(m.history().revision(), revision);
  call("set_roof_members", {{"all", true}, {"fascia", {{"thickness", 30}}}, {"on_modified", "preserve"}});
  EXPECT_NE(m.document().find(board), nullptr);
}

// The same words wherever they are said; the take-off and the 使用構造材料 have a row for each 材料.
TEST_F(RoofMat1, TheSameOnEverySheet) {
  twoRoofs();
  call("create_wall", {{"points", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"height", 6000}, {"thickness", 150}});
  call("set_roof_members", {{"roof", lower}, {"sheathing", {{"material", "合板A（架空）"}, {"fixing", "N50（架空）"}}}, {"fascia", {{"material", "すぎ（架空）"}, {"finish", "塗装（架空）"}}}});
  call("set_roof_members", {{"roof", upper}, {"sheathing", {{"material", "合板B（架空）"}}}, {"fascia", {{"material", "ひのき（架空）"}}}});
  const auto lines = construction::roofPartLines(m.document());
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_NE(lines[1].words.find("［下屋］"), std::string::npos) << lines[1].words;
  EXPECT_NE(lines[1].words.find("仕上げ 塗装（架空）"), std::string::npos) << lines[1].words;
  EXPECT_NE(lines[1].words.find("仕上げ 未入力"), std::string::npos) << lines[1].words;
  std::map<std::string, std::string> sheets;
  const draw::View plan = draw::makeView(m.document(), roofPlanSpec(m.document())).value();
  for (const auto& n : plan.calculationNotes) sheets["屋根伏図"] += n + "\n";
  for (const auto& d : kanabakariDrawings(m.document()))
    for (const auto& n : d.view.calculationNotes) sheets["矩計図"] += n + "\n";
  for (const auto& d : partialDetails(m.document()))
    if (d.name.find("軒先") != std::string::npos) sheets["部分詳細図"] += table(d.table);
  sheets["仕様表"] = table(specificationTable(m.document()));
  sheets["特記仕様書"] = table(specSheetTable(m.document(), {}));
  EXPECT_EQ(sheets.size(), 5u);
  for (const auto& [sheet, words] : sheets)
    for (const auto& line : lines) EXPECT_NE(words.find(line.words), std::string::npos) << sheet << ": " << line.words << "\n" << words.substr(0, 2500);
  EXPECT_NE(sheets["特記仕様書"].find("鼻隠し：［下屋］塗装（架空）"), std::string::npos) << sheets["特記仕様書"];

  std::map<std::string, std::set<std::string>> materials;
  const json counted = call("take_off");
  for (const auto& row : counted.at("rows"))
    if (row.contains("part_material")) materials[row.at("role")].insert(row.at("part_material").get<std::string>());
  EXPECT_EQ(materials["fascia"], (Set{"すぎ（架空）", "ひのき（架空）"}));
  EXPECT_EQ(materials["roof_sheathing"], (Set{"合板A（架空）", "合板B（架空）"}));
  EXPECT_NE(construction::takeOffCsv(counted.dump()).find("鼻隠し（材料 すぎ（架空）、仕上げ 塗装（架空））"), std::string::npos);
  const std::string structural = table(structuralMaterialTable(m.document()));
  for (const char* w : {"合板A（架空）", "合板B（架空）"}) EXPECT_NE(structural.find(w), std::string::npos) << structural;

  const auto path = (std::filesystem::temp_directory_path() / "sbr_roofmat1.ifc").string();
  call("export_ifc", {{"replace", true}, {"path", path}});
  std::ifstream in(path, std::ios::binary);
  const std::string ifc((std::istreambuf_iterator<char>(in)), {});
  in.close();  // open, Windows does not remove it
  EXPECT_NE(ifc.find("SketchBRep_RoofPart"), std::string::npos);
  std::filesystem::remove(path);
}

// Lane panelfix2 (codereview12 の 4): the 野地板 is one board: the frame's part and the layer of the roof's build-up. The 特記仕様書, the
// 構成表 and the quantities say the part's; two entries that differ are 要確認.
TEST_F(RoofMat1, OneBoardOneValue) {
  twoRoofs();
  call("create_wall", {{"points", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"height", 6000}, {"thickness", 150}});
  call("set_roof_type", {{"ids", {lower, upper}}, {"type", "metal_standing_seam"}});
  frame();
  const Document& d = m.document();
  const auto quantities = [&] {
    Set out;
    for (const auto& r : layerQuantities(d).rows)
      if (r.name.find("野地板") != std::string::npos) out.insert(r.name + " " + std::to_string(std::lround(r.thickness)));
    return out;
  };
  const auto boardArea = [&] {
    double sum = 0;
    for (const auto& r : layerQuantities(d).rows)
      if (r.name.find("野地板") != std::string::npos) sum += r.area;
    return sum;
  };
  // The same 12 mm in both: nothing is told, and the layer's name stays.
  EXPECT_TRUE(roofBoardIssues(d).empty());
  EXPECT_EQ(quantities(), Set{"野地板（構造用合板） 12"});
  const double area = boardArea();
  // A fuller name of the usual material: the part's words, nothing to tell.
  call("set_roof_members", {{"roof", upper}, {"sheathing", {{"material", "構造用合板 特類（架空）"}}}});
  EXPECT_TRUE(roofBoardIssues(d).empty()) << roofBoardNote(d);
  EXPECT_EQ(quantities(), (Set{"野地板（構造用合板） 12", "野地板（構造用合板 特類（架空）） 12"}));

  // The case of the review: 24 mm of another material on one roof.
  const json done = call("set_roof_members", {{"roof", upper}, {"sheathing", {{"thickness", 24}, {"material", "すぎ 製材の板（架空）"}}}});
  int told = 0;
  for (const auto& w : done.at("warnings"))
    if (w.get<std::string>().find("野地板の厚さ") != std::string::npos || w.get<std::string>().find("同じ板") != std::string::npos) ++told;
  EXPECT_EQ(told, 1) << done.at("warnings").dump();  // once
  const auto issues = roofBoardIssues(d);
  ASSERT_EQ(issues.size(), 1u);
  EXPECT_EQ(issues[0].roof, upper);
  for (const char* w : {"大屋根", "厚 24 mm", "すぎ 製材の板（架空）", "野地板（構造用合板） 12 mm", "屋根の部材", "床・屋根の種類"})
    EXPECT_NE(issues[0].text.find(w), std::string::npos) << w << "\n" << issues[0].text;
  const std::string now = "野地板（すぎ 製材の板（架空）） 24";
  EXPECT_EQ(quantities(), (Set{"野地板（構造用合板） 12", now}));
  EXPECT_NEAR(boardArea(), area, area * 1e-6);  // as many m²: only the board is another
  EXPECT_NE(table(specSheetTable(d, {})).find("厚 24、材料 すぎ 製材の板（架空）"), std::string::npos);
  const std::string buildUp = table(buildUpTable(d));
  EXPECT_NE(buildUp.find(now), std::string::npos) << buildUp;
  std::string notes;
  for (const auto& n : buildUpTable(d).notes) notes += n + "\n";
  EXPECT_NE(notes.find("要確認：野地板の厚さ・材料の違い：屋根「大屋根」"), std::string::npos) << notes;
  bool drawn = false;
  for (const auto& k : kanabakariDrawings(d))
    for (const auto& r : k.table.rows) {
      if (r.size() <= 2 || r[1] != "野地板（すぎ 製材の板（架空））") continue;
      drawn = true;
      EXPECT_EQ(std::stod(r[2]), 24);
    }
  EXPECT_TRUE(drawn);
  // Told where the set is looked over, and in the roofs' stage.
  int found = 0;
  for (const auto& f : sheetAgreementFindings(d)) found += f.kind == "roof_board_differs";
  EXPECT_EQ(found, 1);
  int rows = 0;
  for (const auto& c : permitRoofChecks(d)) {
    if (c.item != kRoofBoardItem) continue;
    ++rows;
    EXPECT_EQ(c.state, "要確認");
    EXPECT_EQ(c.targets, std::vector<ObjectId>{upper});
  }
  EXPECT_EQ(rows, 1);
  // The layer put right (the build-up of both roofs), and the other roof's part with it: nothing left to tell.
  call("define_type", {{"name", construction::roofType("metal_standing_seam")->name}, {"part", "roof"},
                       {"layers", json::array({{{"name", "金属板（立平葺き）"}, {"thickness", 0.4}}, {{"name", "下葺き材（ルーフィング）"}, {"thickness", 1.0}},
                                               {{"name", "野地板（すぎ（架空））"}, {"thickness", 24}}, {{"name", "垂木（小屋組）"}, {"thickness", 60}}})}});
  // Now the 下屋's 12 mm, and the two names: the part's 「すぎ 製材の板（架空）」 beside the layer the person named 「すぎ（架空）」.
  EXPECT_EQ(roofBoardIssues(d).size(), 2u);
  call("set_roof_members", {{"roof", lower}, {"sheathing", {{"thickness", 24}}}});
  ASSERT_EQ(roofBoardIssues(d).size(), 1u);
  EXPECT_EQ(roofBoardIssues(d)[0].roof, upper);
  call("set_roof_members", {{"roof", upper}, {"sheathing", {{"material", "すぎ（架空）"}}}});
  EXPECT_TRUE(roofBoardIssues(d).empty()) << roofBoardNote(d);
  EXPECT_EQ(quantities(), Set{"野地板（すぎ（架空）） 24"});
}

// Lane panelfix2 (codereview12 の 8): the 外部仕上表's 「破風・鼻隠し」 naming another material is no finish of this 鼻隠し.
TEST_F(RoofMat1, TheFasciaOfAnotherMaterialIsToConfirm) {
  twoRoofs();
  call("set_roof_members", {{"all", true}, {"fascia", {{"material", "すぎ（架空）"}}}});
  const auto fascia = [&] {
    for (const auto& l : construction::roofPartLines(m.document()))
      if (l.role == "fascia") return l.words;
    return std::string();
  };
  call("set_project_outline", {{"items", {{"ext_fascia", "窯業系 破風板 厚18mm"}}}});
  EXPECT_NE(fascia().find("仕上げ 要確認（外部仕上表の「破風・鼻隠し」は「窯業系 破風板 厚18mm」で、材料が違う）"), std::string::npos) << fascia();
  for (const char* finish : {"木材保護塗料塗り", "すぎ 木材保護塗料塗り", "ガルバリウム鋼板 包み"}) {
    call("set_project_outline", {{"items", {{"ext_fascia", finish}}}});
    EXPECT_NE(fascia().find(std::string("仕上げ ") + finish + "（外部仕上表）"), std::string::npos) << fascia();
  }
}

// A file of before (no by_roof) and one with it: read back as they were.
TEST_F(RoofMat1, SavedAndRead) {
  twoRoofs();
  const std::string old = m.document().find(frameId) ? std::get<GroupNode>(m.document().find(frameId)->recipe.base).constructionFrame : "";
  EXPECT_EQ(old.find("by_roof"), std::string::npos);
  const auto path = (std::filesystem::temp_directory_path() / "sbr_roofmat1.sbr").string();
  call("save", {{"replace", true}, {"path", path}});
  call("open", {{"path", path}});
  ASSERT_FALSE(roofRow(lower).is_null()) << call("roof_members").dump();
  EXPECT_EQ(roofRow(lower).at("fascia").at("depth"), 180);
  call("set_roof_members", {{"roof", lower}, {"fascia", {{"depth", 150}, {"material", "すぎ（架空）"}}}});
  call("save", {{"replace", true}, {"path", path}});
  call("open", {{"path", path}});
  std::filesystem::remove(path);
  EXPECT_EQ(roofRow(lower).at("fascia").at("depth"), 150);
  EXPECT_EQ(roofRow(upper).at("fascia").at("depth"), 180);
  frame();
  EXPECT_EQ(said(lower, "fascia", "part_material"), Set{"すぎ（架空）"});
  EXPECT_EQ(said(upper, "fascia", "part_material"), Set{""});
}

// 告示1358号 第5第2号ニ: the 野地板 beside the clause; only what the clause says, the rest 要確認.
TEST_F(RoofMat1, TheEavesFireClause) {
  EXPECT_TRUE(construction::eaveBoardsFireLines(m.document()).empty());
  twoRoofs();
  call("set_roof_members", {{"roof", lower}, {"sheathing", {{"thickness", 30}, {"material", "すぎ 製材の板"}}}});
  const auto find = [&](const char* roof) {
    for (const auto& l : construction::eaveBoardsFireLines(m.document()))
      if (l.find(roof) != std::string::npos) return l;
    return std::string();
  };
  EXPECT_NE(find("大屋根").find("足りない"), std::string::npos) << find("大屋根");
  EXPECT_NE(find("下屋").find("条件のとおり"), std::string::npos) << find("下屋");
  EXPECT_NE(find("下屋").find("要確認"), std::string::npos);
  call("set_roof_members", {{"roof", lower}, {"sheathing", {{"material", "構造用合板 特類"}}}});
  EXPECT_NE(find("下屋").find("当たるかは要確認"), std::string::npos) << find("下屋");
  call("set_roof_members", {{"roof", lower}, {"sheathing", {{"material", nullptr}}}});
  EXPECT_NE(find("下屋").find("未入力"), std::string::npos) << find("下屋");
  // On the check: only where a 準耐火構造 軒裏 is chosen, and the state is the same with and without.
  const auto row = [&](const std::string& eave) {
    call("set_fire_envelope", {{"eave", eave}, {"source", "仕様書（架空）"}});
    std::string all;
    for (const auto& c : fireEnvelopeChecks(m.document())) all += c.item + "|" + c.state + "|" + c.details + "\n";
    return all;
  };
  ASSERT_TRUE(m.setProjectOutline({{"fire_zone", "quasi_fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  call("create_wall", {{"points", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"height", 2800}, {"thickness", 150}});
  call("create_slab", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}})}, {"top", 0}, {"thickness", 150}});
  EXPECT_NE(row("e_qfr").find("第5第2号ニ"), std::string::npos) << row("e_qfr");
  EXPECT_EQ(row("e_mortar").find("第5第2号ニ"), std::string::npos);
}
