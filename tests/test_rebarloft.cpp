// Lane rebarloft (docs/lanes/rebarloft.md, docs/428 「致命傷になりうる物」の 2・3):
// - a foundation plan's rebar compared with 告示1347号 第一 (第3項五号・第4項三号), 令73・74・79 for reference, the 人通口
//   on a strip foundation with its reinforcement (drawn, not compared), the 仕様表・断面詳細・工程 8;
// - the 小屋裏物置: 住指発第682号 (1.4 m・1/2), 横浜市 (神奈川県取扱基準: 窓 1/20・固定階段), 告示1100号 第三 第2項
//   (a = h/2.1 × A, to its storey and the ones under it; 1/8 → 0; the side parts by the part over them).
#include <gtest/gtest.h>

#include <cmath>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/AtticStorage.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/FoundationSections.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
json kumamoto(bool mat) {
  json r = {{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}},
            {"vertical", {{"bar", "D10"}, {"pitch", 300}, {"hook", true}}}, {"grade", "SD295"}, {"concrete_fc", 24}, {"slump", 18},
            {"cover_stem", 40}, {"cover_base", 60}};
  if (mat) r["slab"] = {{"bar", "D13"}, {"pitch", 300}, {"both_ways", true}};
  else {
    r["footing"] = {{"bar", "D10"}, {"pitch", 300}};
    r["footing_edge"] = {{"bar", "D10"}};
  }
  return r;
}

struct Rebar : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::vector<ObjectId> ids;
  ObjectId sill(gp_Pnt a, gp_Pnt b) {
    Modeler::MemberSpec spec;
    spec.start = a;
    spec.end = b;
    spec.section.width = spec.section.depth = 120;
    spec.up = gp::DZ();
    spec.anchor.up = 1;
    spec.role = "sill";
    spec.materialClass = "timber";
    auto id = m.createMember(spec);
    EXPECT_TRUE(id);
    if (!id) return {};
    ids.push_back(*id);
    return *id;
  }
  // A ring 3000 × 2000 with an interior sill along y = 1000.
  void ring() {
    sill({0, 0, 540}, {3000, 0, 540});
    sill({3000, 0, 540}, {3000, 2000, 540});
    sill({3000, 2000, 540}, {0, 2000, 540});
    sill({0, 2000, 540}, {0, 0, 540});
    sill({0, 1000, 540}, {3000, 1000, 540});
  }
  json generate(json inputs, std::string replace = {}) {
    json args = {{"inputs", inputs}};
    if (!replace.empty()) args["replace"] = replace;
    auto r = m.generateFoundation(args.dump());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r) : json::object();
  }
  std::string refused(json inputs) {
    const auto before = serializeDocument(m.document());
    auto r = m.generateFoundation(json{{"inputs", inputs}}.dump());
    EXPECT_FALSE(r);
    EXPECT_EQ(serializeDocument(m.document()), before);
    return r ? std::string() : r.error();
  }
  std::map<std::string, std::string> results() {
    std::map<std::string, std::string> out;
    for (const auto& r : foundationGroundStudy(m.document()).rows) out[r.item] = r.result;
    return out;
  }
  const PermitCheck* stage8(const std::string& containing) {
    static std::vector<PermitCheck> rows;
    rows = permitFoundationChecks(m.document());
    for (const auto& r : rows)
      if (r.item.find(containing) != std::string::npos) return &r;
    return nullptr;
  }
};
}  // namespace

TEST_F(Rebar, MatRebarOfTheExampleIsWithinTheNoticeAndShownEverywhere) {
  ring();
  json in = {{"type", "mat"}, {"sources", ids}};
  // Without rebar: 未入力 (not 未評価), and stage 8 asks for it.
  generate(in);
  EXPECT_EQ(results()["配筋"], "未入力");
  ASSERT_NE(stage8("配筋（告示1347号"), nullptr);
  EXPECT_EQ(stage8("配筋（告示1347号")->state, "未入力");
  // The example's bars (熊本県の作成例・審査マニュアル): within 第3項五号・六号・七号.
  std::string plan;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("foundation_plan")) plan = o.id;
  const json r = generate({{"rebar", kumamoto(true)}}, plan);
  EXPECT_EQ(r["inputs"]["rebar"]["top"]["bar"], "D13");
  EXPECT_EQ(r["inputs"]["rebar"]["slab"]["layers"], 1);
  auto res = results();
  EXPECT_EQ(res["立上りの主筋（上端）"], "規定内");
  EXPECT_EQ(res["立上りの主筋（下部の底盤）"], "規定内");
  EXPECT_EQ(res["立上りの補強筋（縦）"], "規定内");
  EXPECT_EQ(res["耐圧盤（底盤）の補強筋"], "規定内");
  EXPECT_EQ(res["コンクリートの強度"], "参考（以上）");
  EXPECT_EQ(res["かぶり厚さ"], "参考（以上）");
  EXPECT_EQ(res["換気口の周辺の補強筋"], "未入力");  // the underfloor ventilation is not given
  EXPECT_EQ(stage8("配筋（告示1347号")->state, "未入力");
  // 基礎パッキン: no vents in the stems.
  StructuralSpecs specs;
  specs.underfloorVent = "packing";
  specs.packingCm2PerM = 75;
  specs.source = "テスト";
  ASSERT_TRUE(m.setStructuralSpecs(specs));
  EXPECT_EQ(results()["換気口の周辺の補強筋"], "対象外");
  EXPECT_EQ(stage8("配筋（告示1347号")->state, "入力済み");
  ASSERT_NE(stage8("令73・74・79"), nullptr);
  // The 仕様表 has the summary; the section detail draws the bars and its table is there.
  bool summary = false;
  for (const auto& row : specificationTable(m.document()).rows)
    summary |= row[1].find("配筋のまとめ") != std::string::npos && row[2].find("上端主筋 1-D13") != std::string::npos;
  EXPECT_TRUE(summary);
  const auto detail = foundationDetailView(m.document());
  ASSERT_TRUE(detail);
  bool drawn = false;
  for (const auto& mark : detail->items) drawn |= mark.text.find("上端主筋") != std::string::npos;
  EXPECT_TRUE(drawn);
  EXPECT_FALSE(foundationRebarTable(m.document()).rows.empty());
  // Out of the notice: a 350 pitch, a round 12 mm bar at the top, the slab one way only.
  json out = kumamoto(true);
  out["vertical"]["pitch"] = 350;
  out["top"]["bar"] = "φ12";
  out["slab"]["both_ways"] = false;
  generate({{"rebar", out}}, plan);
  res = results();
  EXPECT_EQ(res["立上りの補強筋（縦）"], "規定外");
  EXPECT_EQ(res["立上りの主筋（上端）"], "規定外");
  EXPECT_EQ(res["耐圧盤（底盤）の補強筋"], "規定外");
  EXPECT_EQ(stage8("配筋（告示1347号")->state, "要確認");
  // null takes the rebar away.
  generate({{"rebar", nullptr}}, plan);
  EXPECT_EQ(results()["配筋"], "未入力");
}

TEST_F(Rebar, BadBarsAndWrongPartsAreRefusedWithNothingChanged) {
  ring();
  EXPECT_NE(refused({{"type", "mat"}, {"sources", ids}, {"rebar", {{"top", {{"bar", "X13"}}}}}}).find("D13"), std::string::npos);
  EXPECT_NE(refused({{"sources", ids}, {"rebar", {{"slab", {{"bar", "D13"}, {"pitch", 300}}}}}}).find("布基礎"), std::string::npos);
  EXPECT_NE(refused({{"sources", ids}, {"rebar", {{"vertical", {{"bar", "D10"}}}}}}).find("間隔"), std::string::npos);
  EXPECT_NE(refused({{"sources", ids}, {"rebar", {{"mystery", 1}}}}).find("不明"), std::string::npos);
}

TEST_F(Rebar, StripFootingBarsOnlyOverTwoHundredFortyAndPassagesCutFromTheTop) {
  ring();
  // 240 mm wide: 第4項三号 does not apply.
  // lane floorfound: no 人通口 added (the passage given below is the one measured)
  generate({{"sources", ids}, {"footing_width", 240}, {"rebar", kumamoto(false)}, {"passages_auto", false}});
  EXPECT_EQ(results()["底盤の補強筋"], "対象外");
  std::string plan;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("foundation_plan")) plan = o.id;
  // 450 wide: the footing's bars and its end bars.
  json r = generate({{"footing_width", 450}}, plan);
  EXPECT_EQ(results()["底盤の補強筋"], "規定内");
  json noEdge = kumamoto(false);
  noEdge["footing_edge"] = nullptr;  // a merge patch: null takes it away
  generate({{"rebar", noEdge}}, plan);
  EXPECT_EQ(results()["底盤の補強筋"], "未入力");
  // A 人通口 through the interior stem of the strip foundation, from its top down: 600 × 330 out of the stem.
  const double before = r["quantities"]["foundation_stem"]["volume_m3"].get<double>();
  r = generate({{"passages", {{{"at", {1500, 1000}}, {"reinforcement", {{"bar", "D13"}, {"extend", 550}, {"diagonal", "D10"}, {"anchorage", 400}}}}}}},
               plan);
  EXPECT_NEAR(r["quantities"]["foundation_stem"]["volume_m3"].get<double>(), before - .6 * .15 * .33, 1e-8);
  EXPECT_EQ(r["inputs"]["passages"][0]["reinforcement"]["bar"], "D13");
  EXPECT_FALSE(r["inputs"]["passages"][0].contains("from"));  // the strip's default (top)
  // Lane sheetfix1: the guide's verdict (審査マニュアル 図3-35) is not on the 基礎・地盤説明書, which is submitted; the row stays there
  // without one, and stage 8 below tells it.
  ASSERT_EQ(results().count("人通口"), 1u);
  EXPECT_EQ(results()["人通口"], "");
  // The sill over it spans it: still carried (the notch's bottom is no second top of the stem).
  {
    const auto supports = construction::foundationSupports(m.document());
    ASSERT_TRUE(supports) << supports.error();
    int bridged = 0, carried = 0, sills = 0;
    const json report = json::parse(*supports);  // kept: a temporary's member would dangle in the loop
    for (const auto& row : report["rows"]) {
      ++sills;  // the five sills are all there is to look at
      carried += row["status"] == "detected";
      for (const auto& c : row["candidates"]) bridged += c.contains("over_passage_mm2");
    }
    EXPECT_EQ(sills, 5);
    EXPECT_EQ(carried, 5) << *supports;
    EXPECT_EQ(bridged, 1);
  }
  ASSERT_NE(stage8("人通口"), nullptr);
  // Its detail and its mark on the 基礎・土台伏図.
  const auto detail = foundationPassageDetailView(m.document());
  ASSERT_TRUE(detail);
  EXPECT_EQ(detail->spec.title, "構造詳細図（人通口まわりの補強）");
  // Lane houses2: its bars stay in the stem's concrete (the 45° ones ran out over the top).
  {
    double lowest = 1e300, highest = -1e300;
    for (const auto& i : detail->items)
      if (i.closed && i.pen == draw::Pen::Cut)
        for (const auto& p : i.points) lowest = std::min(lowest, p.Y()), highest = std::max(highest, p.Y());
    ASSERT_LT(lowest, highest);
    // Lane rebardraw1: the bars are shapes now: none out of the concrete, in the opening or through another.
    const auto made = foundationPassageDetail(m.document());
    ASSERT_TRUE(made);
    EXPECT_GE(std::count_if(made->bars.begin(), made->bars.end(), [](const auto& b) { return b.role == "diagonal"; }), 2);
    for (const auto& f : barFaults(*made)) ADD_FAILURE() << f;
    for (const auto& b : made->bars)
      for (const auto& p : b.shape.outline) {
        EXPECT_GE(p.Y(), lowest - 1);
        EXPECT_LE(p.Y(), highest + 1);
      }
  }
  draw::ViewSpec spec;
  spec.kind = draw::ViewKind::Plan;
  spec.framingPreset = "foundation";
  spec.frame = gp_Ax3(gp_Pnt(0, 0, 300), gp::DZ(), gp::DX());
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  bool marked = false;
  for (const auto& i : foundationPassageMarks(m.document(), spec, toLocal)) marked |= i.text.rfind("人通口 W600", 0) == 0;  // lane ownerans1: and its reinforcement
  EXPECT_TRUE(marked);
  // An outer stem is refused.
  EXPECT_FALSE(m.generateFoundation(json{{"replace", plan}, {"inputs", {{"passages", {{{"at", {1500, 0}}}}}}}}.dump()));
}

namespace {
constexpr double M = 910;
struct Attic : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  std::string failed(const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_FALSE(r.value("ok", true));
    return r.value("error", std::string());
  }
  // Two storeys 6 × 4 bays (19.87 m² each by the walls' centre lines), floors on both.
  void house() {
    ASSERT_TRUE(m.setLevels({{"", "1FL", 500}, {"", "2FL", 3400}}));
    for (double z : {500.0, 3400.0}) {
      ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                         {"height", 2400}, {"base", z}});
      ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", z}, {"thickness", 24}});
    }
  }
  // 3640 × 1820 (6.62 m², the 熊本 example's size) over the 2nd storey, inner heights 1400 / 1100.
  json loft(json extra = json::object()) {
    json item = {{"name", "ロフト"}, {"level", "2FL"}, {"outline", json::array({{M, M}, {5 * M, M}, {5 * M, 3 * M}, {M, 3 * M}})},
                 {"floor_z", 3400 + 2400}, {"h_max", 1400}, {"h_avg", 1100}};
    item.merge_patch(extra);
    return item;
  }
};
json wallFloor(std::string id, std::string name, double weight, double area) {
  return {{"id", id}, {"name", name}, {"area_m2", area}, {"weight_kn", weight}, {"wind_x_m2", 20}, {"wind_y_m2", 10}, {"walls_complete", true},
          {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
}
json wallInputs(double area = 19.8744) {
  return {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
          {"floors", json::array({wallFloor("1F", "1階", 120, area), wallFloor("2F", "2階", 60, area)})}, {"walls", json::array()}};
}
}  // namespace

TEST_F(Attic, NotAStoreyByTheAdviceAndTheRegionsHandling) {
  house();
  const json r = ok("set_attic_storages", {{"items", json::array({loft()})}, {"source", "断面図"}});
  ASSERT_EQ(r["items"].size(), 1u);
  const json& item = r["items"][0];
  EXPECT_NEAR(item["area_m2"].get<double>(), 6.6248, 1e-3);
  // Lane hlast: the storey's floor area as the permit's papers write it (小数第3位以下を切り捨て: 19.8744 → 19.87).
  EXPECT_NEAR(item["storey_floor_m2"].get<double>(), std::floor(6 * M * 4 * M / 1e4) / 100, 1e-6);
  EXPECT_EQ(item["not_a_storey"], true);
  EXPECT_EQ(item["floor_area_handling"], "未評価");  // no region chosen: the handling is not in the data
  // 横浜市: 神奈川県建築基準法取扱基準 第6章 (windows 1/20).
  ok("set_site_region", {{"region", "jp-14100"}});
  json read = ok("attic_storages");
  EXPECT_EQ(read["items"][0]["floor_area_handling"], "値の内");
  ok("set_attic_storages", {{"items", json::array({loft({{"window_area_m2", 0.5}})})}});
  read = ok("attic_storages");
  EXPECT_EQ(read["items"][0]["floor_area_handling"], "要確認");  // 0.5 > 6.62 / 20
  // A fixed stair: allowed in 横浜市, its plan area counted; 令23・25 is a thing to look at.
  ok("set_attic_storages", {{"items", json::array({loft({{"access", "fixed_stair"}, {"stair_area_m2", 1.0}})})}});
  read = ok("attic_storages");
  EXPECT_NEAR(read["items"][0]["counted_m2"].get<double>(), 7.6248, 1e-3);
  bool stair = false;
  for (const auto& t : read["items"][0]["to_check"]) stair |= t.get<std::string>().find("令第23条") != std::string::npos;
  EXPECT_TRUE(stair);
  // Too tall: a storey (stage 3 says so).
  ok("set_attic_storages", {{"items", json::array({loft({{"h_max", 1500}})})}});
  bool flagged = false;
  std::string seen;
  for (const auto& c : permitPlanChecks(m.document()))
    if (c.item.rfind("小屋裏物置", 0) == 0) {
      flagged = c.state == "要確認";
      seen += c.state + "|" + c.details;
    }
  if (!flagged)
    for (const auto& c : permitPlanChecks(m.document())) seen += "\n" + c.item + "=" + c.state;
  EXPECT_TRUE(flagged) << seen << m.document().settings().atticStorages;
  // Refusals: an unknown level, the average over the highest, a fixed stair with no area; nothing changed.
  const auto before = m.document().settings().atticStorages;
  EXPECT_NE(failed("set_attic_storages", {{"items", json::array({loft({{"level", "9FL"}})})}}).find("level"), std::string::npos);
  EXPECT_NE(failed("set_attic_storages", {{"items", json::array({loft({{"h_avg", 1600}})})}}).find("平均"), std::string::npos);
  EXPECT_NE(failed("set_attic_storages", {{"items", json::array({loft({{"access", "fixed_stair"}})})}}).find("stair_area_m2"), std::string::npos);
  EXPECT_EQ(m.document().settings().atticStorages, before);
  // One undo step; saved and read back.
  ASSERT_TRUE(m.undo());
  EXPECT_NE(m.document().settings().atticStorages, before);
  Document copy;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), copy));
  EXPECT_EQ(copy.settings().atticStorages, m.document().settings().atticStorages);
}

TEST_F(Attic, WallQuantityAddsTheAtticAreaToItsStoreyAndTheOneUnder) {
  house();
  const auto run = [&] {
    const auto r = construction::checkWallQuantity(m.document(), json{{"inputs", wallInputs()}}.dump());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r) : json::object();
  };
  const json plain = run();
  ok("set_attic_storages", {{"items", json::array({loft()})}});
  const json with = run();
  const double a = 1.1 / 2.1 * 6.6248;
  int added = 0;
  for (std::size_t k = 0; k < with["rows"].size(); ++k) {
    const json& row = with["rows"][k];
    ASSERT_TRUE(row.contains("attic_m2")) << row.dump();
    EXPECT_NEAR(row["attic_m2"].get<double>(), a, 1e-3);
    ++added;
    // Lw's Af is the floor area with the attic area too: the storey's required quantity stays (告示1100号 第三 第1項一号).
    EXPECT_NEAR(row["earthquake_m"].get<double>(), plain["rows"][k]["earthquake_m"].get<double>(), 1e-9);
    EXPECT_LT(row["earthquake_cm_m2"].get<double>(), plain["rows"][k]["earthquake_cm_m2"].get<double>());
  }
  EXPECT_EQ(added, 4);  // 1F and 2F, both directions
  // The side parts: the part of the attic over each quarter. The loft spans x 910..4550 (over both X-end quarters,
  // 455 mm each: the Y direction's side parts) and y 910..2730 (touching the Y-end quarters only: none).
  for (const auto& q : with["quarter_balance"])
    for (const auto& s : q["strips"]) {
      if (q["direction"] == "Y") {
        ASSERT_TRUE(s.contains("attic_m2")) << s.dump();
        EXPECT_NEAR(s["attic_m2"].get<double>(), a * (455 * 1820) / (3640 * 1820), 1e-6);
      } else {
        EXPECT_FALSE(s.contains("attic_m2")) << s.dump();
      }
    }
  // Lane mockreview3 (例題H): over the middle only, the quarter table says that nothing is added and why; else it does not.
  ok("set_wall_calculation", {{"inputs", wallInputs()}});
  const auto saysNone = [&] {
    for (const auto& n : scheduleTable(m.document(), 9).notes)
      if (n.find("どの側端部分にも掛からない") != std::string::npos) return true;
    return false;
  };
  EXPECT_FALSE(saysNone());
  ok("set_attic_storages", {{"items", json::array({loft({{"outline", json::array({{1.5 * M, M}, {4.5 * M, M}, {4.5 * M, 3 * M}, {1.5 * M, 3 * M}})}})})}});
  EXPECT_TRUE(saysNone());
  // The notice's words as they stand (side_parts: whole, the switch): the storey's whole a in every side part.
  ok("set_attic_storages", {{"items", json::array({loft()})}, {"side_parts", "whole"}});
  EXPECT_EQ(ok("attic_storages")["side_parts"], "whole");
  for (const auto& q : json(run()["quarter_balance"]))
    for (const auto& s : q["strips"]) {
      ASSERT_TRUE(s.contains("attic_m2")) << s.dump();
      EXPECT_NEAR(s["attic_m2"].get<double>(), a, 1e-6);
    }
  EXPECT_NE(failed("set_attic_storages", {{"items", json::array({loft()})}, {"side_parts", "half"}}).find("side_parts"), std::string::npos);
  // At 1/8 or less: 0 (and the person may choose to add it anyway).
  ok("set_attic_storages", {{"items", json::array({loft({{"outline", json::array({{M, M}, {M + 1820, M}, {M + 1820, M + 1200}, {M, M + 1200}})}})})}});
  const json small = run();
  EXPECT_FALSE(small["rows"][0].contains("attic_m2"));
  ok("set_attic_storages", {{"items", json::array({loft({{"outline", json::array({{M, M}, {M + 1820, M}, {M + 1820, M + 1200}, {M, M + 1200}})}})})},
                            {"eighth_zero", false}});
  EXPECT_TRUE(run()["rows"][0].contains("attic_m2"));
  // Stage 7 names it.
  ok("set_wall_calculation", {{"inputs", wallInputs()}});
  bool named = false;
  for (const auto& c : permitBraceChecks(m.document())) named |= c.item == "小屋裏物置の壁量の加算";
  EXPECT_TRUE(named);
}

TEST_F(Attic, DrawnDashedOnItsStoreysPlanAndOnASectionAndListedInTheDrawingSet) {
  house();
  ok("set_attic_storages", {{"items", json::array({loft()})}});
  draw::ViewSpec plan;
  plan.kind = draw::ViewKind::Plan;
  plan.frame = gp_Ax3(gp_Pnt(0, 0, 3400 + 1100), gp::DZ(), gp::DX());
  gp_Trsf toLocal;
  toLocal.SetTransformation(plan.frame);
  std::vector<draw::View::BracingMark> marks;
  const auto items = atticStorageItems(m.document(), plan, toLocal, marks);
  ASSERT_EQ(items.size(), 1u);
  EXPECT_EQ(items[0].pen, draw::Pen::Hidden);
  ASSERT_EQ(marks.size(), 1u);
  EXPECT_NE(marks[0].text.find("CH≦1,400"), std::string::npos);
  // Not on the first storey's plan.
  plan.frame = gp_Ax3(gp_Pnt(0, 0, 500 + 1100), gp::DZ(), gp::DX());
  toLocal.SetTransformation(plan.frame);
  marks.clear();
  EXPECT_TRUE(atticStorageItems(m.document(), plan, toLocal, marks).empty());
  // A section along x = 2730 looking +X... (the cut plane through the loft).
  draw::ViewSpec section;
  section.kind = draw::ViewKind::Section;
  section.frame = gp_Ax3(gp_Pnt(3 * M, 0, 0), gp::DX(), gp::DY());
  toLocal.SetTransformation(section.frame);
  marks.clear();
  const auto cut = atticStorageItems(m.document(), section, toLocal, marks);
  ASSERT_EQ(cut.size(), 1u);
  ASSERT_EQ(cut[0].points.size(), 4u);
  EXPECT_NEAR(std::abs(cut[0].points[2].Y() - cut[0].points[1].Y()), 1400, 1e-6);
  EXPECT_FALSE(atticStorageTable(m.document()).rows.empty());
}
