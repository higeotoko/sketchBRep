// Lane worklist1 (docs/lanes/worklist1.md): 「着工前に確かめる事」 whose every row says of what, the outdoor units, pipes and ceiling lights
// against what is round them, and the sleeves' number that is the house's.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/WorkSetWords.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
using Row = std::vector<std::string>;
std::string said(const draw::Table& t) {
  std::string out;
  for (const auto& r : t.rows) {
    for (const auto& c : r) out += c + " | ";
    out += "\n";
  }
  return out;
}
// Labels beside a drawing, each of its own lines (3.6 mm one under another, as DetailSheet sets them).
draw::Sheet drawing(const std::vector<std::vector<std::string>>& labels, double scale = 10) {
  draw::Sheet s;
  s.scale = scale;
  double y = 400;
  for (const auto& l : labels) {
    y -= 8;
    for (const auto& t : l) {
      draw::Item i;
      i.kind = draw::Item::Kind::Text, i.text = t, i.height = 2.5, i.points = {gp_Pnt2d(10 * scale, (y -= 3.6) * scale)};
      s.items.push_back(i);
    }
  }
  return s;
}
}  // namespace

// 1: a label is its thing and what is open of it, never 「材 未入力」 alone nor a line's end.
TEST(Worklist1Words, ALabelIsOneRowWithItsThing) {
  const draw::Sheet frame = drawing({{"上がり框 幅 90×せい 180", "材 未入力", "仕上げ 未入力"}, {"框の留め方 未入力"}, {"下地モルタル 厚 未入力"}});
  const draw::Sheet stair = drawing({{"踏板 厚 未入力　材 未入力"}, {"手すりの受け 未入力", "間隔 未入力"}, {"差し筋 D13@200（埋込", "　み長さ 未入力）"}, {"端は外周の立上りの中で折り曲げる：定着 未", "入力"}});
  const draw::Sheet side = drawing({{"踏板 厚 未入力"}, {"手すり φ35", "材 未入力"}});
  const draw::Table t = beforeWorkTable({{"A-47", "部分詳細図（上がり框・土間）", {}, &frame}, {"A-45", "部分詳細図（階段）", {}, &stair}, {"A-48", "部分詳細図（階段の側板と手すり）", {}, &side}}, {});
  const auto row = [&](const std::string& what) -> Row {
    for (const auto& r : t.rows)
      if (r[1] == what) return r;
    ADD_FAILURE() << what << "\n" << said(t);
    return Row(4);
  };
  EXPECT_EQ(row("上がり框の材・仕上げ"), (Row{"未入力", "上がり框の材・仕上げ", "上がり框・土間", "A-47"}));
  EXPECT_EQ(row("框の留め方")[3], "A-47");
  EXPECT_EQ(row("下地モルタルの厚さ")[2], "上がり框・土間");
  EXPECT_EQ(row("踏板の厚さ・材")[3], "A-45・A-48");  // one decision, one row
  EXPECT_EQ(row("手すりの受けと、その間隔")[2], "階段");
  EXPECT_EQ(row("差し筋 D13@200 の埋込み長さ")[2], "階段");
  EXPECT_EQ(row("手すりの材")[3], "A-48");
  EXPECT_EQ(t.rows.size(), 8u) << said(t);
  for (const auto& r : t.rows) {
    EXPECT_FALSE(has(r[1], "未入力")) << r[1];
    EXPECT_NE(r[2], "―") << r[1];
    EXPECT_NE(r[3], "―") << r[1];
  }
}

// The details' own table says the same things again: their row with its sheet too; what no label says is a row of its own.
TEST(Worklist1Words, TheDetailsTableIsNotASecondRow) {
  const draw::Sheet stair = drawing({{"踏板 厚 未入力　材 未入力"}});
  const draw::Table spec{"部分詳細図の仕様", {"図", "部位", "内容"}, {{"階段", "踏板", "厚さ 未入力、材 未入力"}, {"階段", "側板の留め方", "未入力"}, {"階段", "蹴上", "181.2×16段"}}, {}};
  const draw::Table t = beforeWorkTable({{"A-45", "部分詳細図（階段）", {}, &stair}, {"A-49", "部分詳細図の仕様", {&spec}, nullptr}}, {});
  EXPECT_EQ(t.rows, (std::vector<Row>{{"未入力", "踏板の厚さ・材", "階段", "A-45・A-49"}, {"未入力", "側板の留め方", "階段", "A-49"}})) << said(t);
}

// One decision said on two drawings, and a table's row with no code.
TEST(Worklist1Words, OneDecisionOnTwoDrawingsIsOneRow) {
  const draw::Sheet frame = drawing({{"上がり框 幅 90×せい 180", "材 未入力"}});
  const draw::Sheet porch = drawing({{"上がり框 90×180", "材 未入力"}, {"床 構成 未入力"}});
  const draw::Sheet deck = drawing({{"床 構成 未入力"}});
  const draw::Sheet stair = drawing({{"蹴込み板 厚 未入力　溝 未入力"}, {"側板への差し込み 未入力"}});
  const draw::Sheet side = drawing({{"蹴込み板の溝（深さ 未入力）"}, {"側板への差し込み 未入力　留め方 未入力"}});
  const draw::Table t = beforeWorkTable({{"A-41", "部分詳細図（玄関まわり）", {}, &porch}, {"A-44", "部分詳細図（バルコニーまわり）", {}, &deck}, {"A-45", "部分詳細図（階段）", {}, &stair},
                                         {"A-47", "部分詳細図（上がり框・土間）", {}, &frame}, {"A-48", "部分詳細図（階段の側板と手すり）", {}, &side}}, {});
  const auto rows = [&](const std::string& what) {
    std::vector<Row> out;
    for (const auto& r : t.rows)
      if (r[1].find(what) != std::string::npos) out.push_back(r);
    return out;
  };
  ASSERT_EQ(rows("上がり框").size(), 1u) << said(t);
  EXPECT_EQ(rows("上がり框")[0][3], "A-41・A-47");
  EXPECT_EQ(rows("床の構成").size(), 2u) << said(t);  // the entrance's floor is not the balcony's
  ASSERT_EQ(rows("差し込み").size(), 1u) << said(t);
  EXPECT_EQ(rows("差し込み")[0][1], "側板への差し込みと、その留め方");
  ASSERT_EQ(rows("蹴込み板の溝").size(), 1u) << said(t);
  EXPECT_EQ(rows("蹴込み板の溝")[0][1], "蹴込み板の溝と、その深さ");
  EXPECT_EQ(rows("蹴込み板の溝")[0][3], "A-45・A-48");

  const draw::Table floors{"部位の構成表", {"符号", "部位", "構成"}, {{"―", "床の構造", "構成 未入力（モデルの床板の厚さ 24）"}}, {}};
  EXPECT_EQ(beforeWorkTable({{"A-16", "部位の構成表", {&floors}, nullptr}}, {}).rows, (std::vector<Row>{{"未入力", "部位の構成表の「構成」", "床の構造", "A-16"}}));
  const draw::Table warm{"断熱仕様表", {"符号", "断熱材", "部位"}, {{"―", "押出法ポリスチレンフォーム", "基礎壁（外気に接するかは未入力）"}}, {}};
  EXPECT_EQ(beforeWorkTable({{"A-76", "断熱仕様表", {&warm}, nullptr}}, {}).rows.at(0).at(2), "基礎壁（外気に接するかは未入力）");

  const draw::Sheet west = drawing({{"レンジフードの排気口 （径 未入力） 1FL+2,340"}});
  const draw::Sheet framing = drawing({{"注1　床下地合板：構造用合板 t24　厚 24 mm　くぎ・間隔 未入力（構造の仕様）　床の全面に張る"}});
  EXPECT_EQ(beforeWorkTable({{"A-29", "西立面図", {}, &west}, {"S-13", "2階床伏図", {}, &framing}}, {}).rows,
            (std::vector<Row>{{"未入力", "レンジフードの排気口 1FL+2,340 の径", "西立面図", "A-29"}, {"未入力", "床下地合板のくぎ・間隔", "2階床伏図", "S-13"}}));
}

// The dimensions with no value: a drawing's in one row.
TEST(Worklist1Words, DimensionsWithNoValueAreOneRow) {
  draw::Sheet s = drawing({{"側板の内々 未入力"}, {"仕上げまで 未入力"}});
  for (auto& i : s.items) i.pen = draw::Pen::Dimension;
  const draw::Table t = beforeWorkTable({{"A-48", "部分詳細図（階段）", {}, &s}}, {});
  EXPECT_EQ(t.rows, (std::vector<Row>{{"未入力", "図の寸法：側板の内々・仕上げまで", "階段", "A-48"}})) << said(t);
}

namespace {
struct Worklist1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  std::string wall;
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {9100, 0}, {9100, 5460}, {0, 5460}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_room", {{"at", {1800, 1800}}, {"name", "居間"}});
    for (const Object& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall" && m.document().worldBounds(o).CornerMax().Y() < 500) wall = o.id;
  }
  std::vector<SiteFit> of(const std::string& kind) {
    std::vector<SiteFit> out;
    for (const SiteFit& f : siteFits(m.document()))
      if (f.kind == kind) out.push_back(f);
    return out;
  }
  std::string device(const char* kind, double x, double y, double z, bool south = true) {
    LightDeviceInput in;
    in.kind = kind, in.position = gp_Pnt(x, y, z);
    if (south) in.front = gp_Dir(0, -1, 0);
    const auto id = placeLightDevice(m, in);
    EXPECT_TRUE(id) << (id ? "" : id.error());
    return id ? id.value() : std::string();
  }
  // A porch before the south wall, 1.8 m wide, as made (its size is read back).
  json porch() {
    ok("place_openings", {{"host", wall}, {"at", {4550, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 900}, {"height", 2000}, {"sill", 0}});
    return ok("make_porch", {{"host", wall}, {"opening", 1}, {"width", 1800}, {"depth", 900}});
  }
  bool checked(const std::string& kind) {
    const json all = ok("check_drawing_set", {{"purpose", "construction"}});
    for (const json& f : all.at("model"))
      if (f.value("kind", "") == kind) return true;
    return false;
  }
};
}  // namespace

// 2: an outdoor unit over a ます, and on a 竪樋: told, with a place along its wall that is free, and moved there only when asked.
TEST_F(Worklist1, AnOutdoorUnitOnABasinOrADownspoutIsTold) {
  house();
  const json ground = ok("create_polygon", {{"points", {{-3000, -3000, -600}, {12000, -3000, -600}, {12000, 9000, -600}, {-3000, 9000, -600}}}});
  ok("set_site_boundary", {{"outline", ground.at("id")}, {"source", "架空の測量図"}});
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {2000, -400}}, {"name", "No.3"}}, {{"kind", "downspout"}, {"at", {7000, -160}}}}}, {"source", "架空"}});
  device("ac_outdoor", 4500, -330, -600);
  EXPECT_TRUE(of("outdoor_unit_meets").empty());
  const std::string over = device("ac_outdoor", 2100, -330, -600);
  device("ac_outdoor", 7200, -330, -600);
  const auto told = of("outdoor_unit_meets");
  ASSERT_EQ(told.size(), 2u);
  EXPECT_TRUE(has(told[0].text, "室外機") && has(told[0].text, "No.3") && has(told[0].text, "この図の目安") && has(told[0].text, "品番で確かめる")) << told[0].text;
  EXPECT_TRUE(has(told[1].text, "竪樋")) << told[1].text;
  for (const auto& f : told) {
    ASSERT_TRUE(f.to) << f.text;
    EXPECT_NEAR(f.to->Y(), -330, 60) << f.text;  // along its wall
    EXPECT_FALSE(has(f.text, "適合") || has(f.text, "合格") || has(f.text, "基準")) << f.text;
  }
  EXPECT_TRUE(checked("outdoor_unit_meets"));
  // Both ways a person or an AI asks for a place: the list of what does not fit, and fit_devices.
  bool proposed = false;
  const json fixes = ok("site_fit_fixes");
  for (const json& f : fixes.at("fits")) proposed = proposed || (f.dump().find("outdoor_unit_meets") != std::string::npos && f.contains("proposal") && f["proposal"].is_object());
  EXPECT_TRUE(proposed);
  const json plan = ok("fit_devices", {{"alarms", false}, {"ids", json::array({over})}});
  ASSERT_EQ(plan.at("moves").size(), 1u) << plan.dump();
  EXPECT_EQ(of("outdoor_unit_meets").size(), 2u);  // a preview moves nothing
  std::string notes;  // the 外構図 the list sends its reader to says it itself
  const auto site = draw::makeView(m.document(), exteriorPlanSpec());
  ASSERT_TRUE(site) << site.error();
  for (const std::string& n : site.value().calculationNotes) notes += n + "\n";
  EXPECT_TRUE(has(notes, "室外機") && has(notes, "No.3") && has(notes, "竪樋")) << notes;
  EXPECT_TRUE(siteFitBelongs(told[0], "外構図"));
  EXPECT_FALSE(siteFitBelongs(told[0], "配置図"));
  json apply = plan.at("apply");
  apply["alarms"] = false, apply["ids"] = json::array({over});
  ok("fit_devices", apply);
  EXPECT_EQ(of("outdoor_unit_meets").size(), 1u);
}
TEST_F(Worklist1, AnOutdoorUnitOnAStepIsToldAndAPipeThroughAPorch) {
  house();
  porch();
  device("ac_outdoor", 5300, -330, -600);
  EXPECT_EQ(of("outdoor_unit_meets").size(), 1u);
  EXPECT_TRUE(of("pipe_through_steps").empty());
  ok("set_pipe_run", {{"system", "gas"}, {"points", {{1000, -300, -500}, {8000, -300, -500}}}, {"size", "20A"}});
  auto told = of("pipe_through_steps");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_TRUE(has(told[0].text, "ガス") && has(told[0].text, "の中を 1800 mm 通る")) << told[0].text;
  EXPECT_TRUE(checked("pipe_through_steps"));
  EXPECT_EQ(told[0].storey, 1);  // under its floor, and the lowest storey's
  EXPECT_TRUE(siteFitBelongs(told[0], "1FL 給排水衛生・電気設備図"));
  EXPECT_FALSE(siteFitBelongs(told[0], "2FL 給排水衛生・電気設備図"));
}
TEST_F(Worklist1, APipeUnderAPorchOrBesideItIsToldAsItIs) {
  house();
  porch();
  ok("set_pipe_run", {{"system", "water"}, {"points", {{1000, -3000, -900}, {8000, -3000, -900}}}, {"size", "20A"}});
  EXPECT_TRUE(of("pipe_through_steps").empty());
  ok("set_pipe_run", {{"system", "water"}, {"points", {{1000, -300, -900}, {8000, -300, -900}}}, {"size", "20A"}});
  const auto told = of("pipe_through_steps");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_TRUE(has(told[0].text, "の下を 1800 mm 通る")) << told[0].text;
}
// docs/lanes/codereview17.md: a drain drawn level is told by the height its slope and its basin give it, as the sleeves and the clashes
// have it; while they are not given, the row says the height is the drawn line's.
TEST_F(Worklist1, ADrainUnderAPorchIsToldByItsOwnHeight) {
  house();
  porch();
  const json ground = ok("create_polygon", {{"points", {{-3000, -3000, -600}, {12000, -3000, -600}, {12000, 9000, -600}, {-3000, 9000, -600}}}});
  ok("set_site_boundary", {{"outline", ground.at("id")}, {"source", "架空の測量図"}});
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {1000, -300}}, {"invert_mm", -1000}}}}, {"no_retaining_wall", true}, {"source", "架空"}});
  const std::string run = ok("set_pipe_run", {{"system", "drain"}, {"points", {{8000, -300, -500}, {1000, -300, -500}}}, {"size", "VU 75"}, {"to", "basin:1"}}).at("id");
  auto told = of("pipe_through_steps");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_TRUE(has(told[0].text, "の中を") && has(told[0].text, "勾配") && has(told[0].text, "未入力")) << told[0].text;
  ok("set_pipe_run", {{"id", run}, {"slope", "1/100"}});  // from a 管底 at 1,000 under the first floor: the porch is over it
  told = of("pipe_through_steps");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_TRUE(has(told[0].text, "の下を 1800 mm 通る")) << told[0].text;
  EXPECT_FALSE(has(told[0].text, "未入力")) << told[0].text;
}
TEST_F(Worklist1, ADownlightAtAWallOrUnderABeamIsTold) {
  house();
  const auto light = [&](double x, double y) { return device("downlight", x, y, 2400, false); };
  light(3000, 3000);
  EXPECT_TRUE(of("ceiling_light_framing").empty());
  const std::string by = light(120, 2000);  // (the wall's inner face is some 60 to 80 mm from its line)
  auto told = of("ceiling_light_framing");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_TRUE(has(told[0].text, "壁") && has(told[0].text, "この図の目安")) << told[0].text;
  ASSERT_TRUE(told[0].to);
  EXPECT_GT(told[0].to->X(), 120);
  const std::string beam = ok("create_box", {{"origin", {2000, 0, 2450}}, {"width", 120}, {"depth", 5460}, {"height", 240}}).at("id");
  ok("set_attribute", {{"ids", json::array({beam})}, {"key", "kind"}, {"value", "floor_beam"}});
  light(2060, 3000);
  told = of("ceiling_light_framing");
  ASSERT_EQ(told.size(), 2u);
  EXPECT_TRUE(has(told[1].text, "床梁") && has(told[1].text, "すぐ上")) << told[1].text;
  // On its sheet one sentence with the places; in the list one row.
  std::string notes;
  for (const auto& n : siteFitNotes(told, "1FL 天井伏図")) notes += n;
  EXPECT_TRUE(has(notes, "居間")) << notes;
  json apply = ok("fit_devices", {{"alarms", false}}).at("apply");
  apply["alarms"] = false;
  ok("fit_devices", apply);
  EXPECT_TRUE(of("ceiling_light_framing").empty());
}

// 3: the sleeves' number is the house's, and this paper's beside it.
TEST_F(Worklist1, TheSleevesNumberIsTheHouses) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("generate_foundation", {{"inputs", {{"type", "strip"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double top = 0;
  for (const Object& o : m.document().objects())
    if (const auto it = o.attributes.find("foundation_plan"); it != o.attributes.end()) top = json::parse(it->second).at("top_z").get<double>();
  for (const double x : {500.0, 1400.0, 4900.0}) ok("set_pipe_run", {{"system", "drain"}, {"points", {{x, -600, top - 200}, {x, 900, top - 200}}}, {"size", "50φ"}});
  ASSERT_EQ(pipeSleeves(m.document()).sleeves.size(), 3u);
  const auto note = [&](bool half) {
    auto spec = *draw::framingView(m.document(), "foundation", "", false, {});
    spec.paperScale = 50, spec.workInFull = true;
    if (half) spec.window = std::array<double, 4>{-1000, -1000, 2700, 6000};
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v);
    for (const auto& n : v->calculationNotes)
      if (has(n, "S1〜")) return n;
    return std::string();
  };
  EXPECT_TRUE(has(note(false), "S1〜：配管が基礎を貫く所（全部で 3 か所）。")) << note(false);
  EXPECT_TRUE(has(note(true), "全部で 3 か所。この紙に 2 か所）")) << note(true);
}
