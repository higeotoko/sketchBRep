#include <gtest/gtest.h>

#include <BRepPrimAPI_MakeBox.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Compound.hxx>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>

#include "../src/core/src/JointFigures.h"  // lane jointdraw1
#include "sbr/draw/HardwareShapes.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/JointDetails.h"
#include <algorithm>
#include <set>
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"
#include "sbr/geom/Dxf.h"
#include "sbr/geom/Jww.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
namespace {
struct Quantities : testing::Test {
  Modeler m;
  ObjectId member(double length = 3000, double width = 100, double depth = 200) {
    Modeler::MemberSpec spec;
    spec.start = gp::Origin();
    spec.end = gp_Pnt(length, 0, 0);
    spec.section.width = width;
    spec.section.depth = depth;
    spec.role = "floor_beam";
    spec.materialClass = "timber";
    const auto id = m.createMember(spec);
    EXPECT_TRUE(id) << id.error();
    return id ? *id : "";
  }
  json report(json options = json::object()) {
    const auto result = construction::takeOff(m.document(), options.dump());
    EXPECT_TRUE(result) << result.error();
    return result ? json::parse(*result) : json::object();
  }
  json frame() {
    const auto result = m.generateFrame(R"({"inputs":{"x_bays":2,"y_bays":2}})");
    EXPECT_TRUE(result) << result.error();
    return result ? json::parse(*result) : json::object();
  }
};
}  // namespace
TEST_F(Quantities, CountsAndVolumeMatchHandCalculation) {
  member();
  member();
  const auto r = report();
  ASSERT_EQ(r["rows"].size(), 1u);
  EXPECT_TRUE(r["complete"]);
  EXPECT_EQ(r["totals"]["count"], 2);
  const auto& row = r["rows"][0];
  EXPECT_EQ(row["count"], 2);
  EXPECT_DOUBLE_EQ(row["total_length_mm"].get<double>(), 6000);
  EXPECT_NEAR(row["design_volume_m3"].get<double>(), 2 * .1 * .2 * 3, 1e-12);
  EXPECT_NEAR(row["net_volume_m3"].get<double>(), .12, 1e-10);
  EXPECT_DOUBLE_EQ(row["stock_equivalent"].get<double>(), 1.5);
  EXPECT_EQ(row["stock_lower_bound"], 2);
}
TEST_F(Quantities, SharedPlacementsAndSheetsAreNotDefinitionCounts) {
  const auto made = frame();
  const auto r = report();
  EXPECT_EQ(r["totals"]["count"].get<int>(), made["parts"].get<int>() - made["hardware"].get<int>());
  EXPECT_GT(r["totals"]["count"].get<int>(), static_cast<int>(m.document().definitions().size()));
  // lane ownerans1: the 2nd floor's 28 mm sheets (one per cell); the 1st floor's joists carry the 12 mm board of the
  // floor's build-up stacked by default (cut at the sills' faces, so of several sizes)
  int sheets = 0, boards = 0;
  for (const auto& row : r["rows"])
    if (row["role"] == "floor_sheathing") {
      EXPECT_TRUE(row["stock_equivalent"].is_null());
      EXPECT_EQ(row["unit"], "枚");
      if (std::abs(row["depth_mm"].get<double>() - 28) < 1e-9) {
        sheets += row["count"].get<int>();
        EXPECT_NEAR(row["design_volume_m3"].get<double>(), .910 * .910 * .028 * row["count"].get<int>(), 1e-12);
      } else {
        EXPECT_NEAR(row["depth_mm"].get<double>(), 12, 1e-9);
        boards += row["count"].get<int>();
      }
    }
  EXPECT_EQ(sheets, 4);
  EXPECT_EQ(boards, 4);
  EXPECT_TRUE(r["complete"]);
}
TEST_F(Quantities, UniformScaleAndMirroredSharedMembersKeepTheirOwnSizes) {
  const auto id = member();
  gp_Trsf tr;
  tr.SetScale(gp::Origin(), 2);
  ASSERT_TRUE(m.transform({id}, tr, "Scale"));
  const auto scaled = report();
  EXPECT_NEAR(scaled["rows"][0]["design_volume_m3"].get<double>(), .06 * 8, 1e-12);
  EXPECT_NEAR(scaled["rows"][0]["net_volume_m3"].get<double>(), .06 * 8, 1e-10);
  frame();
  ObjectId shared;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "rafter") {
      shared = o.id;
      break;
    }
  const auto before = report();
  ASSERT_TRUE(m.mirrorPlacement(shared, 0));
  const auto after = report();
  EXPECT_EQ(after["totals"]["count"], before["totals"]["count"]);
  EXPECT_NEAR(after["totals"]["known_design_volume_m3"].get<double>(),
              before["totals"]["known_design_volume_m3"].get<double>(), 1e-10);
}
TEST_F(Quantities, EditedAndUnknownSizesAreNotSilentZeros) {
  const auto id = member();
  auto edited = *m.document().find(id);
  edited.recipe.modifiers.push_back(ScaleOp{gp::Origin(), 2});
  ASSERT_TRUE(rebuild(edited));
  m.document().replace(edited);
  const auto r = report();
  EXPECT_FALSE(r["complete"]);
  EXPECT_EQ(r["totals"]["not_evaluated_count"], 1);
  EXPECT_TRUE(r["rows"][0]["design_volume_m3"].is_null());
  EXPECT_NEAR(r["rows"][0]["net_volume_m3"].get<double>(), .48, 1e-10);
}
TEST_F(Quantities, TwoSolidShapesInOneLogicalObjectCountOnce) {
  BRep_Builder builder;
  TopoDS_Compound compound;
  builder.MakeCompound(compound);
  builder.Add(compound, BRepPrimAPI_MakeBox(100, 100, 100).Shape());
  builder.Add(compound, BRepPrimAPI_MakeBox(gp_Pnt(200, 0, 0), 100, 100, 100).Shape().Reversed());
  Object object;
  object.id = generateObjectId();
  object.name = "one split member";
  object.recipe.base = ImportedShape{compound, "test"};
  object.shape = compound;
  object.attributes = {{"kind", "floor_beam"}, {"material_class", "timber"}};
  m.document().insert(object);
  const auto r = report();
  EXPECT_EQ(r["totals"]["count"], 1);
  EXPECT_NEAR(r["rows"][0]["net_volume_m3"].get<double>(), .002, 1e-12);
  EXPECT_TRUE(r["rows"][0]["length_mm"].is_null());
}
TEST_F(Quantities, StockConversionIsALengthRatioNotACuttingPlan) {
  for (int i = 0; i < 5; ++i) member(500);
  const auto r = report({{"stock_length", 1000}});
  const auto& row = r["rows"][0];
  EXPECT_DOUBLE_EQ(row["stock_equivalent"].get<double>(), 2.5);
  EXPECT_EQ(row["stock_lower_bound"], 3);
  EXPECT_FALSE(row["joint_required"]);
  member(1500);
  bool joint = false;
  const auto longer = report({{"stock_length", 1000}});
  for (const auto& line : longer["rows"])
    if (line["length_mm"] == 1500) joint = line["joint_required"].get<bool>();
  EXPECT_TRUE(joint);
}
TEST_F(Quantities, ScopeTagsAndVisibilityDoNotChangeTheModel) {
  const auto made = frame();
  const auto outside = member();
  ASSERT_TRUE(m.setLayer(outside, "outside"));
  const auto bytes = serializeDocument(m.document());
  const auto filtered = report({{"within", made["frame"]}, {"tags", {"2階床組"}}});
  for (const auto& p : filtered["parts"]) EXPECT_EQ(p["tag"], "2階床組");
  EXPECT_EQ(serializeDocument(m.document()), bytes);
  m.setTagVisible("2階床組", false);
  EXPECT_EQ(
      report({{"within", made["frame"]}, {"tags", {"2階床組"}}, {"visible_only", true}})["totals"]["count"],
      0);
  EXPECT_EQ(report({{"within", made["frame"]}, {"tags", {"2階床組"}}})["totals"]["count"],
            filtered["totals"]["count"]);
}
TEST_F(Quantities, ReadOnlyApiCsvAndSaveReopenAgree) {
  EXPECT_FALSE(construction::takeOff(m.document(), R"({"stock_length":0})"));
  member();
  api::CommandApi api(m);
  const auto rev = m.history().revision();
  const std::string command = R"({"command":"take_off","args":{"include_csv":true}})";
  EXPECT_EQ(api.effectOf(command), api::CommandApi::Effect::Read);
  const auto result = json::parse(api.execute(command));
  ASSERT_TRUE(result["ok"]);
  EXPECT_EQ(result["result"]["revision"], rev);
  EXPECT_EQ(m.history().revision(), rev);
  const std::string csv = result["result"]["csv"];
  EXPECT_EQ(csv.substr(0, 3), "\xef\xbb\xbf");
  EXPECT_NE(csv.find("G01"), std::string::npos);  // lane ownerans1: a 梁 is G
  Document restored;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), restored));
  const auto reopened = construction::takeOff(restored);
  ASSERT_TRUE(reopened);
  EXPECT_EQ(json::parse(*reopened)["rows"], report()["rows"]);
  EXPECT_FALSE(construction::takeOff(m.document(), R"({"within":"missing"})"));
  EXPECT_FALSE(construction::takeOff(m.document(), R"({"stock_length":0})"));
}
TEST_F(Quantities, FramingPresetsFilterBodiesAndKeepMatchingMarksAndGrid) {
  const auto made = frame();
  const auto bytes = serializeDocument(m.document());
  for (const auto* preset : {"foundation", "first_floor", "second_floor", "roof"}) {
    const auto spec = draw::framingView(m.document(), preset, made["frame"]);
    ASSERT_TRUE(spec) << spec.error();
    const auto view = draw::makeView(m.document(), *spec);
    ASSERT_TRUE(view) << view.error();
    const auto quantities = report({{"within", made["frame"]}, {"tags", spec->tags}, {"visible_only", true}});
    // docs/307: a row at an even pitch is marked once ("... @455"): no more marks than parts.
    EXPECT_GE(view->parts.size(), 1u);  // lane plainframe1: the 部材符号表's marks
    EXPECT_LE(view->parts.size(), quantities["parts"].size());
    if (std::string(preset) == "first_floor" || std::string(preset) == "roof") {
      const bool pitched = std::any_of(view->parts.begin(), view->parts.end(), [](const auto& mark) { return mark.text.find(" @") != std::string::npos; });
      EXPECT_TRUE(pitched) << preset;  // the joists / rafters as one mark with their pitch
    }
    EXPECT_EQ(view->grids.size(), 6u);
    for (const auto& mark : view->parts) {
      bool found = false;
      for (const auto& row : quantities["rows"])
        if (mark.text.rfind(row["mark"].get<std::string>() + " ", 0) == 0) found = true;
      EXPECT_TRUE(found) << mark.text;
    }
    draw::SheetSpec page;
    page.scale = 30;
    const auto sheet = draw::layoutSheet(*view, page);
    ASSERT_TRUE(sheet);
    bool notice = false;
    for (const auto& item : sheet->items)
      if (item.text.find("断面・接合未照査") != std::string::npos) notice = true;
    EXPECT_FALSE(notice) << "lane plainframe1 (10): the check's list says it, not the paper";
    EXPECT_TRUE(std::any_of(sheet->leftOutWords.begin(), sheet->leftOutWords.end(), [](const std::string& w) { return w.find("断面・接合未照査") != std::string::npos; }));
  }
  EXPECT_EQ(serializeDocument(m.document()), bytes);
}
TEST_F(Quantities, FramingDxfAndJwwRoundTripTheirGeometryAndWriteMarks) {
  frame();
  const auto spec = draw::framingView(m.document(), "second_floor");
  ASSERT_TRUE(spec);
  const auto view = draw::makeView(m.document(), *spec);
  ASSERT_TRUE(view);
  const auto sheet = draw::layoutSheet(*view, {});
  ASSERT_TRUE(sheet);
  const auto base = (std::filesystem::temp_directory_path() / generateObjectId()).string();
  const auto dxf = base + ".dxf", jww = base + ".jww";
  ASSERT_TRUE(draw::writeDxf(*sheet, dxf));
  ASSERT_TRUE(draw::writeJww(*sheet, jww));
  geom::DxfImportOptions dx;
  dx.allowPartial = true;
  const auto dxRead = geom::readDxf(dxf, dx);
  ASSERT_TRUE(dxRead);
  EXPECT_GT(dxRead->size(), 0u);
  geom::JwwImportOptions jw;
  jw.allowPartial = true;
  geom::JwwImportReport jwReport;
  const auto jwRead = geom::readJww(jww, jw, &jwReport);
  ASSERT_TRUE(jwRead);
  EXPECT_GT(jwReport.imported, 0);
  EXPECT_GT(jwReport.omitted["text"], 0);
  std::ifstream input(dxf, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(input)), {});
  // lane plainframe1 (3): the 2階床伏図 has the beams' sections beside them (before: their marks, DS01)
  ASSERT_FALSE(view->members.empty());
  const std::string width = view->members.front().text.substr(0, view->members.front().text.find("×"));
  ASSERT_FALSE(width.empty());
  // (the 「×」 in the DXF's own code, Shift_JIS, or in UTF-8)
  EXPECT_TRUE(content.find(width + "\x81\x7E") != std::string::npos || content.find(width + "×") != std::string::npos || content.find(width + "\\U+00D7") != std::string::npos) << width;
  EXPECT_EQ(content.find("DS0"), std::string::npos);
  input.close();
  std::filesystem::remove(dxf);
  std::filesystem::remove(jww);
}
TEST_F(Quantities, HiddenFramingTagsRequireExplicitInclusion) {
  frame();
  m.setTagVisible("小屋組", false);
  EXPECT_FALSE(draw::framingView(m.document(), "roof"));
  const auto spec = draw::framingView(m.document(), "roof", "", true);
  ASSERT_TRUE(spec);
  const auto view = draw::makeView(m.document(), *spec);
  ASSERT_TRUE(view);
  EXPECT_GT(view->objects, 0);
  EXPECT_FALSE(draw::framingView(m.document(), "unknown"));
}

TEST_F(Quantities, ManuallyCreatedComponentsKeepMaterialMeaningAndDoNotHideUnknownAssemblies) {
  const auto a = member();
  const auto single = m.makeComponent({a}, "one member");
  ASSERT_TRUE(single);
  auto r = report();
  EXPECT_EQ(r["totals"]["count"], 1);
  EXPECT_TRUE(r["complete"]);
  EXPECT_NEAR(r["totals"]["known_design_volume_m3"].get<double>(), .06, 1e-12);
  const auto b = member(500), c = member(600);
  ASSERT_TRUE(m.makeComponent({b, c}, "two members"));
  r = report();
  EXPECT_EQ(r["totals"]["count"], 2);
  EXPECT_FALSE(r["complete"]);
  EXPECT_EQ(r["totals"]["not_evaluated_count"], 1);
  bool assembly = false;
  for (const auto& row : r["rows"])
    if (row["role"] == "unclassified") {
      assembly = true;
      EXPECT_EQ(row["unit"], "個");
      EXPECT_TRUE(row["design_volume_m3"].is_null());
      EXPECT_TRUE(row["net_volume_m3"].is_null());
    }
  EXPECT_TRUE(assembly);
}

// docs/289: the drawing set carries the framing plans of a generated frame.
TEST_F(Quantities, DrawingSetCarriesTheFramingPlans) {
  const auto made = frame();
  // (lane plainframe1 (6): the 基礎伏図 is a sheet of its own, so the house has to have a foundation; without one only the
  // 土台伏図 is made)
  const auto base = m.generateFoundation(json{{"inputs", {{"frame", made["frame"]}}}}.dump());
  ASSERT_TRUE(base) << base.error();
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  for (const char* name : {"基礎伏図", "土台伏図", "1階床伏図", "2階床伏図", "小屋伏図"})
    EXPECT_NE(std::find(set->names.begin(), set->names.end(), std::string(name)), set->names.end()) << name;
  ASSERT_TRUE(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));  // docs/391: the region's forms
  sbr::api::CommandApi api(m);
  const auto r = json::parse(api.execute(R"({"command":"permit_intake_review","args":{}})"));
  ASSERT_TRUE(r["ok"]);
  ASSERT_FALSE(r["result"]["rows"].empty());
  for (const auto& row : r["result"]["rows"])
    if (row["form"] == "様式1-2" && (row["kind"] == "基礎伏図" || row["kind"] == "各階床伏図" || row["kind"] == "小屋伏図"))
      EXPECT_EQ(row["state"], "図面あり") << row.dump();
  // docs/290: frame elevations along the outer grid lines, each with member marks of its line only.
  std::vector<std::size_t> elevations;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i].find("通り軸組図") != std::string::npos) elevations.push_back(i);
  EXPECT_EQ(elevations.size(), 4u);
  for (const auto& row : r["result"]["rows"])
    if (row["form"] == "様式2" && row["kind"] == "2面以上の軸組図") EXPECT_EQ(row["state"], "図面あり") << row.dump();
  for (std::size_t i : elevations) {
    std::size_t texts = 0;
    for (const auto& item : set->sheets[i].items)
      if (item.kind == draw::Item::Kind::Text) ++texts;
    EXPECT_GT(texts, 12u) << set->names[i];
  }
}

// docs/291: the structural materials per role, given by the person, in the 使用構造材料一覧表.
TEST_F(Quantities, StructuralMaterialTableTakesTheGivenMaterials) {
  frame();
  sbr::api::CommandApi api(m);
  const auto call = [&](const std::string& command, const json& args) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  };
  auto table = call("structural_material_table", json::object());
  ASSERT_TRUE(table["ok"]) << table.dump();
  ASSERT_FALSE(table["result"]["rows"].empty());
  for (const auto& row : table["result"]["rows"]) EXPECT_EQ(row[3], "未入力");
  EXPECT_FALSE(call("set_structural_materials", {{"items", {{{"role", "nonsense"}, {"material", "すぎ"}}}}})["ok"]);
  EXPECT_FALSE(call("set_structural_materials", {{"items", {{{"role", "column"}, {"material", ""}}}}})["ok"]);
  const auto set = call("set_structural_materials", {{"items", {
      {{"role", "through_column"}, {"material", "ひのき"}, {"grade", "E95 機械等級区分 JAS"}, {"source", "架空の仕様書"}},
      {{"role", "default"}, {"material", "すぎ"}, {"grade", "E70"}}}}});
  ASSERT_TRUE(set["ok"]) << set.dump();
  table = call("structural_material_table", json::object());
  bool column = false, other = false;
  for (const auto& row : table["result"]["rows"]) {
    if (row[0] == "通し柱") column = row[3] == "ひのき" && row[4] == "E95 機械等級区分 JAS";
    else other |= row[3] == "すぎ";
  }
  EXPECT_TRUE(column) << table.dump();
  EXPECT_TRUE(other);
  EXPECT_EQ(table["result"]["given"].size(), 2u);
  EXPECT_EQ(table["result"]["rows"][0][0], "土台");  // in the order of the roles
  // Kept through save and reopen; one undo step.
  Document restored;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), restored));
  EXPECT_EQ(doc::Modeler::structuralMaterialsOf(restored).size(), 2u);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(doc::Modeler::structuralMaterialsOf(m.document()).empty());
  ASSERT_TRUE(m.redo());
  // In the drawing set, found by the intake review.
  const auto drawings = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(drawings) << drawings.error();
  EXPECT_NE(std::find(drawings->names.begin(), drawings->names.end(), std::string("使用構造材料一覧表")), drawings->names.end());
  ASSERT_TRUE(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));  // docs/391: the region's forms
  const auto r = call("permit_intake_review", json::object());
  ASSERT_FALSE(r["result"]["rows"].empty());
  for (const auto& row : r["result"]["rows"])
    if (row["kind"] == "使用構造材料一覧表") EXPECT_EQ(row["state"], "図面あり") << row.dump();
}

// docs/295: the drawing set's plans leave out the frame's floor and roof framing (the columns stay).
TEST_F(Quantities, SetPlansLeaveOutFloorFraming) {
  frame();
  draw::ViewSpec all = draw::planView(600 + 1100);
  all.depth = 1500;
  draw::ViewSpec plan = all;
  plan.excludeTags = doc::planExcludedTags();
  const auto withFraming = draw::makeView(m.document(), all);
  const auto without = draw::makeView(m.document(), plan);
  ASSERT_TRUE(withFraming && without);
  EXPECT_LT(without->items.size(), withFraming->items.size());
  EXPECT_FALSE(without->items.empty());  // the 1st storey's columns, cut
  // docs/353: the joints and hardware are left out too (seen from above they put dots on the grid crossings).
  draw::ViewSpec withHardware = plan;
  withHardware.excludeTags.erase(std::remove_if(withHardware.excludeTags.begin(), withHardware.excludeTags.end(), [](const std::string& t) { return t == "継手" || t == "金物"; }), withHardware.excludeTags.end());
  const auto dotted = draw::makeView(m.document(), withHardware);
  ASSERT_TRUE(dotted);
  EXPECT_LT(without->objects, dotted->objects);
}

// docs/310: the frame's columns by section and distance, with slenderness against 令43条6項; the ratio of
// 令43条1項 is left to the notice (未評価).
TEST_F(Quantities, ColumnTableGivesSlendernessOfTheFrameColumns) {
  frame();
  const auto rows = doc::columnRows(m.document());
  ASSERT_FALSE(rows.empty());
  int counted = 0;
  for (const auto& r : rows) {
    EXPECT_GT(r.distanceMm, 0);
    EXPECT_NEAR(r.slenderness, r.distanceMm * std::sqrt(12.0) / std::min(r.widthMm, r.depthMm), 1e-9);
    counted += r.count;
  }
  EXPECT_GT(counted, 0);
  const auto table = doc::columnTable(rows);
  EXPECT_EQ(table.title, "構造詳細図（柱の小径・有効細長比）");
  for (const auto& row : table.rows) {
    EXPECT_TRUE(row[7] == "規定内" || row[7] == "規定外");
    EXPECT_EQ(row[10], "未入力");  // docs/323: no wall calculation: no Wd
  }
  sbr::api::CommandApi api(m);
  const auto read = json::parse(api.execute(R"({"command":"column_table"})"));
  ASSERT_TRUE(read["ok"]) << read.dump();
  EXPECT_EQ(read["result"]["rows"].size(), table.rows.size());
  // Hand check: a 105 column 2700 between members has λ = 2700 √12 / 105 = 89.1.
  doc::ColumnRow one;
  one.widthMm = one.depthMm = 105;
  one.distanceMm = 2700;
  one.slenderness = 2700 / (105 / std::sqrt(12.0));
  one.count = 1;
  one.role = "柱";
  EXPECT_EQ(doc::columnTable({one}).rows[0][6], "89.1");
}

// docs/311: the 構造詳細図's specifications: given items, the columns' slenderness, the source required.
TEST_F(Quantities, StructuralSpecTableTakesTheGivenSpecifications) {
  frame();
  auto table = doc::structuralSpecTable(m.document());
  ASSERT_EQ(table.rows.size(), 7u);  // docs/329: and the corner columns of a two-storey frame
  EXPECT_EQ(table.rows[0][3], "未入力");
  EXPECT_EQ(table.rows[1][0], "柱の有効細長比");
  EXPECT_TRUE(table.rows[1][3] == "規定内" || table.rows[1][3] == "規定外");
  EXPECT_EQ(table.rows[2][0], "隅柱の通し柱");
  EXPECT_EQ(table.rows[2][3], "規定内") << table.rows[2][1];  // the generated frame's corners are through columns
  doc::StructuralSpecs s;
  s.roofing = "ガルバリウム鋼板 立平葺き";
  s.joints = "平成12年建設省告示第1460号による";
  EXPECT_FALSE(m.setStructuralSpecs(s));  // the source is required
  s.source = "架空の仕様書";
  ASSERT_TRUE(m.setStructuralSpecs(s));
  table = doc::structuralSpecTable(m.document());
  EXPECT_EQ(table.rows[0][1], "ガルバリウム鋼板 立平葺き");
  EXPECT_EQ(table.rows[0][3], "入力済み");
  EXPECT_EQ(table.rows[4][3], "未入力");  // (lane structfix1: the notice names the metals; 継手の形・仕口の形 stay open, as the 構造詳細図 says)
  EXPECT_EQ(table.rows[5][3], "未入力");
  Document restored;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), restored));
  EXPECT_EQ(doc::structuralSpecsOf(restored).roofing, "ガルバリウム鋼板 立平葺き");
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(doc::structuralSpecsOf(m.document()).empty());
  sbr::api::CommandApi api(m);
  const auto set = json::parse(api.execute(R"({"command":"set_structural_specs","args":{"decay":"土台ひのき、柱・筋かいは防腐防蟻剤塗布","source":"架空の仕様書"}})"));
  ASSERT_TRUE(set["ok"]) << set.dump();
  const auto read = json::parse(api.execute(R"({"command":"structural_spec_table"})"));
  ASSERT_TRUE(read["ok"]) << read.dump();
  EXPECT_EQ(read["result"]["rows"][6][3], "入力済み");
}

// docs/315: the columns' longest clear distance in a height range (第五面 ニ).
TEST_F(Quantities, ClearDistanceOfTheColumnsInAStorey) {
  frame();
  const auto rows = doc::columnRows(m.document());
  ASSERT_FALSE(rows.empty());
  double longest = 0;
  for (const auto& r : rows) longest = std::max(longest, r.distanceMm);
  const auto all = doc::clearDistanceIn(m.document(), -1e9, 1e9);
  ASSERT_TRUE(all);
  EXPECT_DOUBLE_EQ(*all, longest);
  EXPECT_FALSE(doc::clearDistanceIn(m.document(), 1e8, 1e9));  // no column up there
}

// docs/316: a foundation made from a frame draws that frame's sill in its section detail.
TEST_F(Quantities, FoundationDetailFindsTheFrameSill) {
  const auto made = frame();
  const auto r = m.generateFoundation(json{{"inputs", {{"type", "mat"}, {"frame", made["frame"]}}}}.dump());
  ASSERT_TRUE(r) << r.error();
  const auto view = doc::foundationDetailView(m.document());
  ASSERT_TRUE(view);
  bool sill = false;
  for (const auto& item : view->items) sill |= item.kind == draw::Item::Kind::Text && item.text.rfind("土台 ", 0) == 0;
  EXPECT_TRUE(sill);
}

// docs/323: 令43条1項 by de = 0.027 l + 22.5 Wd / l, Wd from the wall calculation's weight over area; lane lawaudit3 (docs/406 その 41): with the
// upper floor's live load as the columns' (1,300) in place of the seismic 600: (160 + 0.7 x 40) / 40.
TEST_F(Quantities, ColumnTableComparesTheRequiredDiameter) {
  frame();
  sbr::api::CommandApi api(m);
  const auto set = json::parse(api.execute(json{{"command", "set_wall_calculation"}, {"args", {{"inputs", {{"height_m", 6.0},
      {"floors", {{{"id", "f1"}, {"name", "1F"}, {"area_m2", 40.0}, {"weight_kn", 160.0}},
                  {{"id", "f2"}, {"name", "2F"}, {"area_m2", 40.0}, {"weight_kn", 80.0}}}}}}}}}.dump()));
  ASSERT_TRUE(set["ok"]) << set.dump();
  const auto rows = doc::columnRows(m.document());
  ASSERT_FALSE(rows.empty());
  bool compared = false;
  for (const auto& r : rows) {
    if (!r.wdNm2) continue;
    compared = true;
    EXPECT_DOUBLE_EQ(*r.wdNm2, r.storey == 1 ? 4700.0 : 2000.0);
    EXPECT_NEAR(*r.requiredMm, 0.027 * r.distanceMm + 22.5 * *r.wdNm2 / r.distanceMm, 1e-9);
  }
  EXPECT_TRUE(compared);
  // Hand check: l 2,900, Wd 4,000: 78.3 + 31.0 = 109.3 mm, so a 105 column is short and a 120 one is not.
  doc::ColumnRow one;
  one.storey = 1;
  one.role = "柱";
  one.distanceMm = 2900;
  one.count = 1;
  one.wdNm2 = 4000;
  one.requiredMm = 0.027 * 2900 + 22.5 * 4000 / 2900.0;
  one.widthMm = one.depthMm = 105;
  one.slenderness = 2900 / (105 / std::sqrt(12.0));
  EXPECT_EQ(doc::columnTable({one}).rows[0][9], "109.3");
  EXPECT_EQ(doc::columnTable({one}).rows[0][10], "規定外");
  one.widthMm = one.depthMm = 120;
  EXPECT_EQ(doc::columnTable({one}).rows[0][10], "規定内");
}

// docs/327: a plan circles the through columns its cut passes, and says so for the legend.
TEST_F(Quantities, PlansCircleTheThroughColumns) {
  frame();
  int through = 0;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "through_column") ++through;
  ASSERT_GT(through, 0);
  draw::ViewSpec spec = draw::planView(1000.0);
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  int rings = 0;
  for (const auto& item : view->items)
    rings += item.kind == draw::Item::Kind::Arc && item.pen == draw::Pen::Visible && item.radius > 30.0 && item.radius < 200.0 &&  // docs/362: not the anchor bolts (M12) beside the columns
               // lane submitset (模擬審査 S-2): the structure drawings' ring, 1.5 mm on paper (150 at 1:100), not the 0.9 mm of docs/328
             item.radius >= 150.0 - 1e-6 && std::abs(item.sweep - 2 * M_PI) < 1e-9;
  EXPECT_EQ(rings, through);
  EXPECT_TRUE(view->symbols.count("through_column"));
  // A framing plan (the members drawn as they are) does not ring them by its cut; lane floorfound (D-24): the 1階床伏図
  // marks the columns standing on the sills (the through columns in their ring); lane structdraw (A-2): the 2階床伏図 the
  // columns of the storey below and the through columns passing its floor (they carry its beams).
  spec.framingPreset = "first_floor";
  const auto framing = draw::makeView(m.document(), spec);
  ASSERT_TRUE(framing);
  EXPECT_TRUE(framing->symbols.count("frame_through"));  // lane structdraw: the framing plans' own symbols
  spec.framingPreset = "second_floor";
  const auto upper = draw::makeView(m.document(), spec);
  ASSERT_TRUE(upper);
  EXPECT_TRUE(upper->symbols.count("frame_through"));
}

// docs/329: the corners of the columns' plan positions; a corner without a through column is to be checked.
TEST_F(Quantities, CornerColumnsAreThroughColumns) {
  frame();
  auto corners = doc::cornerColumns(m.document());
  ASSERT_TRUE(corners.applies);
  EXPECT_EQ(corners.corners, 4);
  EXPECT_EQ(corners.through, 4);
  // One corner's through column changed into a plain column: 3 of 4.
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "through_column") {
      const Bnd_Box b = m.document().worldBounds(o);
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      if (x0 > 100 || y0 > 100) continue;  // the corner at the origin
      ASSERT_TRUE(m.setAttribute({o.id}, "kind", "column"));
      break;
    }
  corners = doc::cornerColumns(m.document());
  EXPECT_EQ(corners.corners, 4);
  EXPECT_EQ(corners.through, 3);
}

// docs/330, docs/331: a plan marks each single brace with an open right triangle and a crossed pair with one open
// isosceles triangle (the MLIT manual's legend); the legend names them; framing plans do not.
TEST_F(Quantities, PlansMarkTheBraces) {
  const auto made = m.generateFrame(
      R"({"inputs":{"x_bays":2,"y_bays":2,"braces":[{"storey":1,"from":[0,0],"to":[1,0]},{"storey":1,"from":[2,1],"to":[2,2]},)"
      R"({"storey":1,"from":[0,1],"to":[0,2]},{"storey":1,"from":[0,2],"to":[0,1]}]}})");
  ASSERT_TRUE(made) << made.error();
  int braces = 0;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "brace") ++braces;
  ASSERT_EQ(braces, 4);
  draw::ViewSpec spec = draw::planView(1000.0);
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  int right = 0, isosceles = 0, filled = 0;
  for (const auto& item : view->items) {
    if (item.kind == draw::Item::Kind::Fill && item.points.size() == 3) ++filled;
    if (item.kind != draw::Item::Kind::Polyline || item.pen != draw::Pen::Visible || !item.closed || item.points.size() != 3) continue;
    const auto& p = item.points;
    const double ab = p[0].Distance(p[1]), bc = p[1].Distance(p[2]), ca = p[2].Distance(p[0]);
    if (std::abs(bc - ca) < 1e-6) ++isosceles;
    else ++right;
    // Beside the wall, not on it: the base is off the wall line by the gap.
    EXPECT_NEAR(ab, 260.0, 1e-6);  // 2.6 mm at 1:100 (lane plainplan1: was 4; the bracing plans keep 4)
  }
  EXPECT_EQ(right, 2);      // the two single braces
  EXPECT_EQ(isosceles, 1);  // the crossed pair
  EXPECT_EQ(filled, 0);     // open triangles
  EXPECT_TRUE(view->symbols.count("brace"));
  EXPECT_TRUE(view->symbols.count("brace_double"));
  spec.framingPreset = "first_floor";
  const auto framing = draw::makeView(m.document(), spec);
  ASSERT_TRUE(framing);
  EXPECT_FALSE(framing->symbols.count("brace"));
}

// docs/333: the bracing plan numbers the columns in squares (top row first, left to right) and rings the through ones.
TEST_F(Quantities, BracingPlansNumberTheColumns) {
  frame();
  int columns = 0, through = 0;
  for (const auto& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end()) continue;
    // lane posts (D-15): the columns the plan's cut (z 1000) passes; a 管柱 pair's second-storey part is not on it
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    if (z0 > 1000 || z1 < 1000) continue;
    if (k->second == "column" || k->second == "through_column") ++columns;
    if (k->second == "through_column") ++through;
  }
  ASSERT_GT(columns, 0);
  draw::ViewSpec spec = draw::planView(1000.0);
  spec.paperScale = 100;
  spec.bracingFloor = "1";
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  int squares = 0, rings = 0;
  std::vector<std::pair<std::string, gp_Pnt2d>> numbers;
  for (const auto& i : view->items) {
    if (i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() == 4 && i.pen == draw::Pen::Visible) ++squares;
    if (i.kind == draw::Item::Kind::Arc && std::abs(i.sweep - 2 * M_PI) < 1e-9) ++rings;
    if (i.kind == draw::Item::Kind::Text && !i.text.empty() && std::all_of(i.text.begin(), i.text.end(), ::isdigit))
      numbers.push_back({i.text, i.points.front()});
  }
  EXPECT_EQ(squares, columns);
  EXPECT_EQ(rings, through);
  ASSERT_GE(numbers.size(), 2u);
  // "1" is at the top left: no column above it, none left of it in its row.
  const auto one = std::find_if(numbers.begin(), numbers.end(), [](const auto& n) { return n.first == "1"; });
  ASSERT_NE(one, numbers.end());
  for (const auto& n : numbers) {
    EXPECT_LE(n.second.Y(), one->second.Y() + 1e-6);
    if (std::abs(n.second.Y() - one->second.Y()) < 1.0) EXPECT_GE(n.second.X(), one->second.X() - 1e-6);
  }
  EXPECT_TRUE(view->symbols.count("through_column_box"));
  // The squares are kept clear: on the sheet no line runs through a column's number (the columns stand on grid
  // crossings, so without the blanks the grid lines and the walls run right through them).
  ASSERT_EQ(view->blanks.size(), static_cast<std::size_t>(columns));
  const auto crossings = [](const draw::Sheet& sheet) {
    std::vector<gp_Pnt2d> numbers;
    for (const auto& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text && !i.text.empty() && std::all_of(i.text.begin(), i.text.end(), ::isdigit) && i.height < 2.0)
        numbers.push_back(i.points.front());
    int n = 0;
    for (const auto& i : sheet.items) {  // lines and the sides of polylines (the side parts' dashed boxes)
      if ((i.kind != draw::Item::Kind::Line && i.kind != draw::Item::Kind::Polyline) || i.points.size() < 2) continue;
      for (std::size_t k = 0; k + 1 < i.points.size() + (i.closed ? 1 : 0); ++k) {
        const gp_Pnt2d& a = i.points[k];
        const gp_Pnt2d& b = i.points[(k + 1) % i.points.size()];
        const gp_Vec2d ab(a, b);
        const double len = ab.Magnitude();
        if (len < 1e-9) continue;
        for (const gp_Pnt2d& c : numbers) {
          const gp_Vec2d ac(a, c);
          const double t = ac.Dot(ab) / (len * len);
          if (t > 0 && t < 1 && std::abs(ab.Crossed(ac)) / len < 1e-3) ++n;
        }
      }
    }
    return n;
  };
  draw::SheetSpec sheetSpec;
  const auto sheet = draw::layoutSheet(*view, sheetSpec);
  ASSERT_TRUE(sheet) << sheet.error();
  EXPECT_EQ(crossings(*sheet), 0);
  // The check itself sees a line through a number. (docs/353: the grid lines now stop short of every word, so leaving
  // the blanks out no longer puts them through the numbers; a line drawn through one stands in for them.)
  draw::Sheet crossed = *sheet;
  for (const auto& i : sheet->items)
    if (i.kind == draw::Item::Kind::Text && !i.text.empty() && std::all_of(i.text.begin(), i.text.end(), ::isdigit) && i.height < 2.0) {
      const gp_Pnt2d c = i.points.front();
      draw::Item through;
      through.kind = draw::Item::Kind::Line;
      through.points = {gp_Pnt2d(c.X() - 1000, c.Y()), gp_Pnt2d(c.X() + 1000, c.Y())};
      crossed.items.push_back(through);
      break;
    }
  EXPECT_GT(crossings(crossed), 0);
}

// docs/340: on a plan, each column the cut passes is a crossed square (管柱; 通し柱 also ringed) and each stud one
// diagonal (間柱), as the owner's sheet of symbols draws them; the legend names them.
TEST_F(Quantities, PlansMarkColumnAndStudCuts) {
  frame();
  draw::ViewSpec spec = draw::planView(1000.0);
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  const auto has = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
    for (const auto& i : view->items)
      if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Visible && i.points.size() == 2 &&
          ((i.points[0].Distance(a) < 1e-6 && i.points[1].Distance(b) < 1e-6) ||
           (i.points[0].Distance(b) < 1e-6 && i.points[1].Distance(a) < 1e-6)))
        return true;
    return false;
  };
  int columns = 0, studs = 0;
  for (const auto& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || (k->second != "column" && k->second != "through_column" && k->second != "stud")) continue;
    const Bnd_Box b = m.document().worldBounds(o);
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    if (1000.0 < z0 || 1000.0 > z1) continue;
    const gp_Pnt2d a(x0, y0), c(x1, y1), d(x0, y1), e(x1, y0);
    EXPECT_TRUE(has(a, c)) << k->second;
    if (k->second == "stud") {
      EXPECT_FALSE(has(d, e)) << "a stud has one diagonal";
      ++studs;
    } else {
      EXPECT_TRUE(has(d, e)) << k->second;
      ++columns;
    }
  }
  EXPECT_GT(columns, 0);
  EXPECT_GT(studs, 0);
  EXPECT_TRUE(view->symbols.count("stud_cut"));
  const auto sheet = draw::layoutSheet(*view, draw::SheetSpec{});
  ASSERT_TRUE(sheet);
  bool stud = false;
  for (const auto& i : sheet->items) stud = stud || (i.kind == draw::Item::Kind::Text && i.text == "間柱");
  EXPECT_TRUE(stud);
}

// docs/356: the strip foundation's section detail writes its parts' names past the dimensions on the right, with
// leaders: written beside the concrete they sat on the footing's thickness and the stem's height.
TEST_F(Quantities, FoundationDetailNamesKeepOffTheDimensions) {
  const auto made = frame();
  const auto r = m.generateFoundation(json{{"inputs", {{"frame", made["frame"]}}}}.dump());
  ASSERT_TRUE(r) << r.error();
  const auto view = doc::foundationDetailView(m.document());
  ASSERT_TRUE(view);
  for (const double scale : {10.0, 20.0}) {
    draw::SheetSpec spec;
    spec.scale = scale;
    const auto sheet = draw::layoutSheet(*view, spec);
    ASSERT_TRUE(sheet) << sheet.error();
    std::vector<draw::Item> values;
    for (const auto& i : sheet->items)
      if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::Dimension) values.push_back(i);
    int names = 0;
    for (const auto& i : sheet->items) {
      if (i.kind != draw::Item::Kind::Text || i.text.find("（コンクリート造・配筋は未入力）") == std::string::npos) continue;  // codereview17: no bars given
      ++names;
      EXPECT_TRUE(draw::textIsClear(i, values, scale, 0.0)) << i.text << " 1:" << scale;
    }
    EXPECT_EQ(names, 2);  // 底盤 and 立上り
  }
}

// docs/372 (A8-5): the 仕様表 (規則第1条の3 表二（一）) gathers the foundation, the members (joints included) and the
// openings from the model and what was given; it is a sheet of the drawing set, which the intake review finds.
TEST_F(Quantities, SpecificationTableGathersFoundationMembersAndOpenings) {
  frame();
  sbr::api::CommandApi api(m);
  const auto call = [&](const std::string& command, const json& args) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  };
  auto table = call("specification_table", json::object());
  ASSERT_TRUE(table["ok"]) << table.dump();
  std::set<std::string> groups;
  for (const auto& row : table["result"]["rows"]) groups.insert(row[0].get<std::string>());
  for (const char* g : {"基礎の構造方法・寸法・材料", "部材の寸法・構造方法・材料", "接合部の構造方法", "開口部の形状・寸法"})
    EXPECT_TRUE(groups.count(g)) << g << " " << table.dump();
  const auto column = [&] {
    for (const auto& row : table["result"]["rows"])
      if (row[0] == "部材の寸法・構造方法・材料" && row[1] == "通し柱") return row;
    return json();
  };
  ASSERT_FALSE(column().is_null()) << table.dump();
  EXPECT_EQ(column()[3], "未入力");
  ASSERT_TRUE(call("set_structural_materials", {{"items", {{{"role", "default"}, {"material", "すぎ"}, {"grade", "E70"}}}}})["ok"]);
  table = call("specification_table", json::object());
  EXPECT_EQ(column()[3], "入力済み");
  EXPECT_NE(column()[2].get<std::string>().find("すぎ　E70"), std::string::npos) << column().dump();
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  // Lane submitset: with the framing's rows (令第44条〜第47条) it may run over pages (仕様表（1/2）).
  EXPECT_TRUE(std::any_of(set->names.begin(), set->names.end(), [](const std::string& n) {
    return n == "仕様表" || (n.rfind("仕様表（", 0) == 0 && n.find('/') != std::string::npos);
  }));
  ASSERT_TRUE(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));  // docs/391: the region's forms
  const auto r = call("permit_intake_review", json::object());
  ASSERT_TRUE(r["ok"]);
  bool found = false;
  for (const auto& row : r["result"]["rows"])
    if (row["form"] == "様式2" && row["kind"] == "仕様表") {
      found = true;
      EXPECT_EQ(row["state"], "図面あり") << row.dump();
    }
  EXPECT_TRUE(found);
}

// docs/373 (A1-6): the moisture content and the decay / termite treatment given per role are in the 使用構造材料一覧表;
// the frame's joints and hardware are counted in 接合金物の一覧, a sheet of the drawing set.
TEST_F(Quantities, JointHardwareAndMaterialTreatment) {
  frame();
  sbr::api::CommandApi api(m);
  const auto call = [&](const std::string& command, const json& args) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  };
  ASSERT_TRUE(call("set_structural_materials", {{"items", {
      {{"role", "sill"}, {"material", "ひのき"}, {"moisture", "D20"}, {"treatment", "加圧注入 K3"}},
      {{"role", "default"}, {"material", "すぎ"}}}}})["ok"]);
  const auto materials = call("structural_material_table", json::object());
  ASSERT_TRUE(materials["ok"]) << materials.dump();
  EXPECT_EQ(materials["result"]["headers"][5], "含水率");
  bool sill = false;
  for (const auto& row : materials["result"]["rows"])
    if (row[0] == "土台") sill = row[5] == "D20" && row[6] == "加圧注入 K3";
    else EXPECT_EQ(row[5], "") << row.dump();
  EXPECT_TRUE(sill) << materials.dump();
  EXPECT_EQ(materials["result"]["given"][0]["treatment"], "加圧注入 K3");
  EXPECT_FALSE(call("set_structural_materials", {{"items", {{{"role", "sill"}, {"material", "ひのき"}, {"moisture", "a\nb"}}}}})["ok"]);

  const auto hardware = call("joint_hardware_table", json::object());
  ASSERT_TRUE(hardware["ok"]) << hardware.dump();
  ASSERT_FALSE(hardware["result"]["rows"].empty());
  std::set<std::string> kinds;
  for (const auto& row : hardware["result"]["rows"]) {
    kinds.insert(row[1].get<std::string>());
    EXPECT_GT(std::stoi(row[2].get<std::string>()), 0) << row.dump();
  }
  EXPECT_TRUE(kinds.count("梁端金物")) << hardware.dump();
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  EXPECT_NE(std::find(set->names.begin(), set->names.end(), std::string("接合金物の一覧")), set->names.end());
}

// Lane jointdraw1: the hardware's shapes hide what is behind them, and only that; the lengths are those sold.
TEST(HardwareShapes, HideWhatIsBehindAndKeepTheRest) {
  namespace hw = draw::hardware;
  draw::View view;
  draw::Item line;
  line.points = {gp_Pnt2d(-100, 0), gp_Pnt2d(100, 0)};
  view.items.push_back(line);
  hw::hide(view, {gp_Pnt2d(-20, -20), gp_Pnt2d(20, -20), gp_Pnt2d(20, 20), gp_Pnt2d(-20, 20)});
  ASSERT_EQ(view.items.size(), 2u);
  EXPECT_NEAR(view.items[0].points.back().X(), -20, 1e-6);
  EXPECT_NEAR(view.items[1].points.front().X(), 20, 1e-6);
  hw::put(view, hw::nutSide(16), {gp_Pnt2d(50, 0), 90});  // its left and right edges on the line
  for (const auto& i : view.items)
    for (const auto& p : i.points) EXPECT_TRUE(std::isfinite(p.X()) && std::isfinite(p.Y()));
  EXPECT_DOUBLE_EQ(hw::strapLength(393), 400);
  EXPECT_DOUBLE_EQ(hw::strapLength(431), 0);  // none is long enough
  EXPECT_DOUBLE_EQ(hw::anchorLength(16, 560), 600);
  EXPECT_EQ(hw::holdDownHoles(4), (std::vector<double>{90, 180, 270, 360}));
  for (const auto& s : hw::hardwareSources()) EXPECT_TRUE(s.url.rfind("https://", 0) == 0 && !s.read.empty()) << s.part;
}

// The figures fit an A3 at 1:10, whatever the house: strip and mat, shallow and deep, no foundation, every way of joining, a column of
// 105 and 120, a beam too deep for any strap bolt, braces of each size, no N value at all, the anchor bolts as given.
TEST(JointFigures, FitTheirSheetInAnyHouse) {
  const auto extent = [](const draw::View& v) {
    double u0 = 1e9, v0 = 1e9, u1 = -1e9, v1 = -1e9;
    for (const auto& i : v.items)
      for (const auto& p : i.points) u0 = std::min(u0, p.X()), u1 = std::max(u1, p.X()), v0 = std::min(v0, p.Y()), v1 = std::max(v1, p.Y());
    return std::pair{u1 - u0, v1 - v0};
  };
  const auto says = [](const std::vector<draw::View>& all, const std::string& s) {
    int n = 0;
    for (const auto& v : all)
      for (const auto& i : v.items) n += i.text.find(s) != std::string::npos;
    return n;
  };
  const nlohmann::json rebar{{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"web", {{"bar", "D10"}, {"count", 1}}},
                             {"vertical", {{"bar", "D10"}, {"pitch", 300}, {"hook", true}}}};
  std::vector<doc::JointUse> uses;
  for (const auto& m : construction::jointMethods())
    uses.push_back({m.mark, m.name, m.abbreviation, "", {"1階 X1・Y1", "1階 X4・Y1"}, {"1階 X1・Y1"}, {"2階 X1・Y1", "2階 X2+455・Y3"}});
  for (const double column : {105.0, 120.0})
    for (const double deep : {105.0, 240.0, 390.0})
      for (const nlohmann::json& f : {nlohmann::json(), nlohmann::json{{"type", "strip"}, {"stem_height", 450}},
                                      nlohmann::json{{"type", "strip"}, {"stem_height", 900}, {"rebar", rebar}},
                                      nlohmann::json{{"type", "mat"}, {"stem_height", 600}, {"edge_depth", 200}, {"rebar", rebar}}}) {
        doc::JointFigureInput in;
        in.columnW = column, in.beamD = in.endD = in.girderD = deep, in.throughW = 120, in.endsOnBeams = 12, in.endsOnThrough = 3;
        in.sillKnown = in.columnKnown = in.beamKnown = in.girderKnown = true;
        in.foundation = f;
        in.anchor = doc::anchorSpecOf(doc::StructuralSpecs{}, column);
        in.braces = {{45, 90, 20, 910, 2700, 12}, {30, 90, 6, 1820, 2500, 6}, {90, 90, 2, 910, 2700, 2}, {15, 90, 1, 0, 0, 0}};
        const std::string what = f.dump() + " column " + std::to_string(column) + " beam " + std::to_string(deep);
        int number = 1;
        const auto columns = doc::columnEndFigures(in, uses, number);
        const auto members = doc::memberEndFigures(in, number);
        EXPECT_EQ(number, 1 + 20 + 7) << what;  // ten feet, ten heads; four braces, the sill, two beams' ends
        for (const auto* all : {&columns, &members})
          for (const auto& v : *all) {
            EXPECT_LE(extent(v).first, doc::kJointSheetWide + 10) << what;
            EXPECT_LE(extent(v).second, doc::kJointSheetTall + 40) << what;
          }
        for (const auto& m : construction::jointMethods()) EXPECT_GE(says(columns, m.mark), 2) << m.mark << what;
        EXPECT_EQ(says(columns, "（幅・高さ 未入力）") > 0, f.is_null()) << what;
        EXPECT_EQ(says(columns, "配筋：未定") > 0, !f.is_object() || !f.contains("rebar")) << what;  // lane plainframe1 (10)
        EXPECT_EQ(says(columns, "に届かない") > 0, deep > 280) << what;
        EXPECT_EQ(says(columns, "凡例"), static_cast<int>(columns.size()));
      }
  // No N value: both ends, with nothing decided.
  doc::JointFigureInput in;
  in.anchor = doc::anchorSpecOf(doc::StructuralSpecs{}, 105);
  int number = 1;
  const auto open = doc::columnEndFigures(in, {doc::JointUse{}}, number);
  ASSERT_EQ(open.size(), 1u);
  EXPECT_EQ(number, 3);
  EXPECT_EQ(says(open, "未決定"), 4) << "each title and line";
  // What is given is drawn and written, before the example.
  doc::StructuralSpecs specs;
  specs.holdDownDiaMm = 20, specs.holdDownEmbedMm = 450, specs.holdDownOffsetMm = 100, specs.anchorEmbedMm = 300, specs.anchorWasher = "W6.0×60";
  in.anchor = doc::anchorSpecOf(specs, 105);
  in.columnW = 105;
  const auto given = doc::columnEndFigures(in, {uses[7]}, number);
  for (const char* s : {"アンカーボルト M20", "埋込み 450", "角座金 W6.0×60", "埋込み 300"}) EXPECT_GE(says(given, s), 1) << s;
  // Lane plainframe1 (10): that two parts do not fit, and where a value is from, are told by the check and not on the paper.
  const auto told = [&](const std::string& s) {
    int n = 0;
    for (const auto& v : given)
      for (const auto& w : v.leftOutWords) n += w.find(s) != std::string::npos;
    return n;
  };
  for (const char* s : {"（入力）", "合わない"}) EXPECT_GE(told(s), 1) << s;
  EXPECT_EQ(says(given, "標準の例"), 1) << "the tenon's, which has no input";
}

// The anchor bolts' words: the example said to be one, what is given before it.
TEST(JointFigures, AnchorSpecSaysWhereEachValueIsFrom) {
  doc::StructuralSpecs s;
  EXPECT_TRUE(s.empty());
  EXPECT_EQ(doc::anchorSpecOf(s, 105).holdWords(), "M16・埋込み 360・柱の芯から 92.5（未入力のため標準の例）");
  EXPECT_EQ(doc::anchorSpecOf(s, 105).sillWords(), "埋込み 250・角座金 W4.5×40（未入力のため標準の例）");
  s.holdDownEmbedMm = 400;
  EXPECT_FALSE(s.empty());
  EXPECT_EQ(doc::anchorSpecOf(s, 120).holdWords(), "M16（未入力のため標準の例）・埋込み 400（入力）・柱の芯から 100（未入力のため標準の例）");
  s = {};
  s.holdDownDiaMm = 20;  // the example's embedment is the M16's alone
  EXPECT_NE(doc::anchorSpecOf(s, 105).holdWords().find("埋込み 未入力"), std::string::npos);
  double t = 0, w = 0;
  EXPECT_TRUE(doc::anchorWasherSize("角座金 W9.0×80", &t, &w));
  EXPECT_DOUBLE_EQ(t, 9);
  EXPECT_DOUBLE_EQ(w, 80);
  EXPECT_FALSE(doc::anchorWasherSize("丸座金", &t, &w));
}

// The brace's plates have the notice's nails, whatever its slope.
TEST(HardwareShapes, BracePlatesNails) {
  for (double angle = 45; angle <= 78; angle += 3)
    for (const bool two : {true, false}) {
      const auto p = draw::hardware::bracePlate(two, angle, 90);
      EXPECT_EQ(p.column.size(), two ? 5u : 3u);
      EXPECT_EQ(p.sill.size(), two ? 5u : 4u);
      EXPECT_EQ(p.brace.size(), two ? 7u : 3u) << angle;
    }
}

// Lane jointdraw1: the rafters' ties: what was given is drawn and said; what does not go with the rafters is told.
TEST_F(Quantities, TheRaftersTieIsTheOneGiven) {
  frame();
  std::string left;
  const auto sheet = [&] {
    std::string all;
    left.clear();
    for (const auto& view : doc::jointDetailViews(m.document())) {
      if (view.spec.title.find("小屋組") == std::string::npos) continue;
      for (const auto& i : view.items) all += i.text;
      for (const auto& w : view.leftOutWords) left += w;
    }
    return all;
  };
  const auto has = [](const std::string& s, const char* part) { return s.find(part) != std::string::npos; };
  EXPECT_FALSE(has(sheet(), "未入力")) << "lane plainframe1 (10): not on the paper, in the check's list";
  EXPECT_TRUE(has(left, "（未入力のため標準の例")) << left;
  doc::StructuralSpecs s = doc::structuralSpecsOf(m.document());
  const auto give = [&](const char* tie) {
    s.rafterTie = tie, s.source = "架空の仕様書";
    ASSERT_TRUE(m.setStructuralSpecs(s));
  };
  give("ひねり金物 ST-9（垂木ごと）");
  EXPECT_TRUE(has(sheet(), "ひねり金物 ST-9（垂木ごと）"));
  EXPECT_FALSE(has(sheet(), "くら金物"));
  give("くら金物 SS");
  EXPECT_TRUE(has(sheet(), "くら金物 SS"));
  give("架空の留め付け X-1");  // not one this draws: said, its shape not made up
  EXPECT_TRUE(has(sheet(), "架空の留め付け X-1"));
  EXPECT_FALSE(has(sheet(), "太めくぎ ZN40"));
}

// Each roof part stays within what it is fixed to.
TEST(HardwareShapes, TheRoofsPartsFitTheirTimbers) {
  namespace hw = draw::hardware;
  EXPECT_DOUBLE_EQ(hw::twistLength(65), 120);
  EXPECT_DOUBLE_EQ(hw::twistLength(110), 150);
  EXPECT_DOUBLE_EQ(hw::twistLength(40), 0);
  EXPECT_TRUE(hw::saddleFits(45, 65));
  EXPECT_FALSE(hw::saddleFits(60, 65));
  EXPECT_FALSE(hw::saddleFits(45, 113));
  for (const double plumb : {50.0, 65.0, 98.0})
    for (const double room : {84.0, 100.0, 216.0})
      for (const auto& shape : {hw::saddleFront(plumb, room), hw::saddleSide(plumb, 0.4, room)})
        for (const auto& i : shape.items)
          for (const gp_Pnt2d& p : i.points) EXPECT_GT(p.Y(), -room) << plumb;
}

// docs/375 (A1-6 第2段): the connections' figures (構造詳細図（継手・仕口・金物）) are drawn from the model's sections and
// hardware, at 1:10 in the drawing set, with no words on lines or on other words.
TEST_F(Quantities, JointDetailFiguresFromTheFrame) {
  EXPECT_TRUE(doc::jointDetailViews(m.document()).empty());  // nothing without a frame
  frame();
  const auto views = doc::jointDetailViews(m.document());
  ASSERT_EQ(views.size(), 3u);  // the third: the roof's frame
  std::set<std::string> titles;
  for (const auto& view : views)
    for (const auto& i : view.items)
      if (i.kind == draw::Item::Kind::Text) titles.insert(i.text);
  for (const char* t : {"柱脚（土台・基礎）", "柱頭（横架材）", "土台の継手・アンカーボルト", "梁の端（受け材の梁）", "垂木と軒桁", "垂木と棟木", "小屋束の上と下", "火打梁の端（上から見た図）"})
    EXPECT_TRUE(std::any_of(titles.begin(), titles.end(), [&](const std::string& s) { return s.find(t) != std::string::npos; })) << t;
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  // Each sheet on A3 (the permit set's paper), with no words on lines.
  for (const char* name : {"構造詳細図（柱脚・柱頭の仕口・金物）", "構造詳細図（筋かい・継手・梁端）", "構造詳細図（小屋組の仕口・金物）"}) {
    const auto at = std::find(set->names.begin(), set->names.end(), std::string(name));
    ASSERT_NE(at, set->names.end()) << name;
    const auto& sheet = set->sheets[static_cast<std::size_t>(at - set->names.begin())];
    EXPECT_EQ(sheet.paper, "A3") << name;
    for (const auto& f : draw::checkSheet(sheet)) ADD_FAILURE() << name << ": " << f.kind << " " << f.text << " / " << f.other;
  }
}
