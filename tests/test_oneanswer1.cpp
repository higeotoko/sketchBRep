// Lane oneanswer1 (docs/lanes/oneanswer1.md; the findings B-3 and B-5 of docs/lanes/fatalcheck1.md): a wrong answer must not look
// right. 1) the values given by hand for the wall quantity, left behind by the model: one judgement, the same in every place.
// 2) what the app did not check, on one sheet beside the application set. Every load and strength is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Overlays.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SubmissionControl.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "計算テストの仮の値";

bool has(const std::string& all, const std::string& part) { return all.find(part) != std::string::npos; }
std::string joined(std::string s) {
  s.erase(std::remove(s.begin(), s.end(), '\n'), s.end());
  return s;
}

struct OneAnswer1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string roof;
  double eave = 0, fl1 = 0, fl2 = 0;
  std::string n1 = "1階", n2 = "2階";

  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json ring(double x, double y) { return json::array({{0, 0}, {x, 0}, {x, y}, {0, y}, {0, 0}}); }
  // 8 x 6 bays, two storeys with a frame, a gable roof, walls round both storeys, the loads the weight asks for.
  void house() {
    const auto generate = [&](const json& inputs, const json& more) {
      json a = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
      a.merge_patch(more);
      return ok("generate_frame", a);
    };
    const json made = generate({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}}, json::object());
    for (const auto& l : m.levels()) {
      const json& at = made.at("levels");
      if (at.contains("first_fl") && l.id == at.at("first_fl")) n1 = l.name, fl1 = l.elevation;
      if (at.contains("second_fl") && l.id == at.at("second_fl")) n2 = l.name, fl2 = l.elevation;
      if (at.contains("eave_top") && l.id == at.at("eave_top")) eave = l.elevation;
    }
    roof = ok("create_roof", {{"outline", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}}}, {"height", eave}, {"pitch", 4}, {"eave", 600},
                              {"gable_eave", 450}, {"kind", "gable"}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    const auto wall = [&](double base, double top) {
      ok("create_wall", {{"points", ring(8 * M, 6 * M)}, {"type", "exterior_lath_mortar"}, {"height", top - base}, {"base", base}});
    };
    wall(fl1, fl2);
    wall(fl2, eave);
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_board"}}}, {"purlin", {{"row", "purlin_2m"}}},
                                      {"floor_beam_upper", {{"row", "floor_beam_4m"}}}, {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kFake}}}}}});
  }
  json suggested() { return ok("structure_assist").at("suggested_wall_floors"); }
  // The model's own values given by hand, and on each side of each storey a bearing wall so long that the existing quantity is
  // `x1` metres on the 1st storey along X (a table of the test's own: 1 m of wall is 5 m), 60 m elsewhere.
  json inputsOf(double x1, double wind = 50, double x2 = 60) {
    json floors = json::array();
    const json own = suggested();
    for (std::size_t i = 0; i < own.size(); ++i) {
      json f = own[i];
      f["id"] = std::to_string(i + 1);
      f["name"] = i == 0 ? n1 : n2;
      f["walls_complete"] = true;
      floors.push_back(f);
    }
    json walls = json::array();
    const auto wall = [&](const std::string& id, const char* floor, const char* dir, json a, json b) {
      walls.push_back({{"id", id}, {"floor", floor}, {"direction", dir}, {"spec", "board5"}, {"start", a}, {"end", b}, {"height_mm", 2700}, {"verified", true}});
    };
    for (const char* f : {"1", "2"}) {
      const double half = (std::string(f) == "1" ? x1 : x2) / 10 * 1000;
      wall(std::string("xs") + f, f, "X", {0, 0}, {half, 0});
      wall(std::string("xn") + f, f, "X", {0, 6 * M}, {half, 6 * M});
      wall(std::string("yw") + f, f, "Y", {0, 0}, {0, 6 * M});
      wall(std::string("ye") + f, f, "Y", {8 * M, 0}, {8 * M, 6 * M});
    }
    json t = json::parse(construction::wallTables());
    t["version"] = "oneanswer1-test-v1";
    t["normative"] = "user";
    t["source"]["name"] = "計算テストの独自表（実の資料ではない）";
    t["entries"]["board5"] = {{"name", "面材（計算テスト 5.0）"}, {"ratio", 5.0}, {"brace", false}, {"conditions", "計算テスト"}};
    t["entries"]["board25"] = {{"name", "面材（計算テスト 2.5）"}, {"ratio", 2.5}, {"brace", false}, {"conditions", "計算テスト"}};
    return {{"height_m", 0}, {"co_designated", false}, {"wind_coefficient_cm_m2", wind}, {"input_basis", kFake}, {"floors", floors}, {"walls", walls}, {"table_snapshot", t}};
  }
  double modelHeightM() { return std::round(*shadowMeasure(m.document()).heightMm) / 1000; }
  void give(json in) {
    if (in.at("height_m") == 0) in["height_m"] = modelHeightM();
    const auto set = m.setWallCalculation(in.dump());
    ASSERT_TRUE(set) << set.message();
  }
  json row(const char* list = "rows", const char* floor = "1", const char* direction = "X") {
    const json r = ok("check_wall_quantity");
    for (const auto& one : r.at(list))
      if (one.at("floor") == floor && one.at("direction") == direction) return one;
    ADD_FAILURE() << list;
    return json::object();
  }
  PermitCheck stage(const std::string& item) {
    for (const auto& c : permitBraceChecks(m.document()))
      if (c.item == item) return c;
    ADD_FAILURE() << item;
    return {};
  }
  std::string table(int which) {
    const auto t = scheduleTable(m.document(), which);
    std::string out;
    for (const auto& r : t.rows) {
      for (const auto& c : r) out += c + "|";
      out += "\n";
    }
    for (const auto& n : t.notes) out += n + "\n";
    return out;
  }
  // The 1st storey's X: every place that tells it, by its state.
  void everyPlaceSays(bool toConfirm, const std::string& floor = "1") {
    const std::string name = floor == "1" ? n1 : n2;
    const json r = row("rows", floor.c_str());
    EXPECT_EQ(r.at("status"), toConfirm ? "not_evaluated" : "pass") << r.dump();
    EXPECT_EQ(r.value("to_confirm", false), toConfirm) << r.dump();
    EXPECT_EQ(r.value("model_short", false), toConfirm) << r.dump();
    const json checks = ok("check_structure", {{"include_pass", true}});
    bool seen = false;
    std::string lat;
    for (const auto& c : checks.at("checks")) {
      if (c.at("rule") == "LAT-01") lat += c.dump() + "\n";
      if (c.at("rule") == "LAT-01" && c.at("message").get<std::string>().rfind(floor + " X", 0) == 0) {
        seen = true;
        EXPECT_EQ(c.at("status"), toConfirm ? "not_evaluated" : "pass") << c.dump();
        EXPECT_EQ(has(c.at("message"), "要確認"), toConfirm) << c.dump();
      }
    }
    EXPECT_TRUE(seen || !toConfirm) << lat;
    const PermitCheck s = stage(name + " X 方向の壁量");
    EXPECT_EQ(s.state, toConfirm ? "要確認" : "参考値内") << s.details;
    EXPECT_EQ(s.attention, toConfirm) << s.details;
    const std::string sheet = table(7);
    const std::size_t at = sheet.find(name + "|X|");
    const std::string line = at == std::string::npos ? sheet : sheet.substr(at, sheet.find('\n', at) - at);
    EXPECT_EQ(has(line, "|要確認|"), toConfirm) << line;
    for (const auto& i : overlayOf(m.document(), "walls").items)
      if (i.label == floor + " X 方向") EXPECT_EQ(i.grading.least == "unknown" || has(i.detail, "要確認"), toConfirm) << i.detail;
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    ASSERT_TRUE(set) << set.error();
    bool error = false;
    for (const auto& f : checkDrawingSetContents(m.document(), *set))
      if ((f.kind == "wind_area_short" || f.kind == "wall_model_short") && has(f.other, name + " X")) error = error || f.severity == "error";
    EXPECT_EQ(error, toConfirm);
  }
};
}  // namespace

// B-3: the roof made steeper after the 見付面積 was given: enough for the old value, short for the model's.
TEST_F(OneAnswer1, AWindAreaLeftBehindByTheRoofIsToBeConfirmedEverywhere) {
  house();
  const double before = suggested()[0].at("wind_x_m2").get<double>();
  give(inputsOf(before * 0.75 + 0.5, 75));  // need: the wind's, 0.5 m to spare
  const json first = row();
  ASSERT_EQ(first.at("status"), "pass") << first.dump();
  everyPlaceSays(false);
  const std::string given = m.document().settings().wallCalculation;
  const json changed = ok("change_roof", {{"id", roof}, {"pitch", 10}, {"effects", true}});
  const double after = suggested()[0].at("wind_x_m2").get<double>();
  ASSERT_GT(after * 0.75, before * 0.75 + 0.6);
  EXPECT_EQ(m.document().settings().wallCalculation, given);  // nothing given is changed
  everyPlaceSays(true);
  const json now = row();
  EXPECT_EQ(now.at("required_m"), first.at("required_m"));  // the numbers of the inputs as they are
  EXPECT_NEAR(now.at("model_check").at("required_m").get<double>(), after * 0.75, 1e-6);
  EXPECT_TRUE(has(now.at("state_text"), "モデルの値にすると、あと")) << now.dump();
  EXPECT_FALSE(windAreaShortfalls(m.document()).empty());
  // the answer of the edit itself
  EXPECT_TRUE(has(changed.dump(), "壁量") && has(changed.dump(), "要確認")) << changed.dump().substr(0, 3000);
}

// The height h alone (an 階高 or a roof changed): the 2nd storey's Ai by it (the 1st's is 1).
TEST_F(OneAnswer1, AHeightLeftBehindIsJudgedWithTheModels) {
  house();
  json in = inputsOf(60);
  in["height_m"] = 1.0;
  give(in);
  const double low = row("rows", "2").at("required_m").get<double>();
  in["height_m"] = 0;
  give(in);
  const double right = row("rows", "2").at("required_m").get<double>();
  ASSERT_GT(right, low + 0.05);
  in = inputsOf(60, 50, (low + right) / 2);
  in["height_m"] = 1.0;
  give(in);
  everyPlaceSays(true, "2");
  EXPECT_TRUE(has(row("rows", "2").at("reasons").dump(), "建物の高さ h")) << row("rows", "2").dump();
}

// The floor area and the weight given by hand.
TEST_F(OneAnswer1, AnAreaOrAWeightLeftBehindIsJudgedWithTheModels) {
  house();
  give(inputsOf(60));
  const double need = row().at("required_m").get<double>();
  const double sum = row().at("lw_model").at("sum_kn").get<double>(), lw = row().at("lw_model").at("lw_cm_m2").get<double>();
  {
    json in = inputsOf(need * 0.95);
    in["floors"][0]["lw_cm_m2"] = lw / 2, in["floors"][0]["lw_source"] = kFake;
    give(in);
    EXPECT_TRUE(row().value("model_short", false)) << row().dump();
    everyPlaceSays(true);
  }
  {
    json in = inputsOf(need * 0.95);
    in["floors"][0]["weight_kn"] = sum / 2;
    give(in);
    EXPECT_TRUE(row().value("model_short", false)) << row().dump();
    EXPECT_TRUE(has(row().at("reasons").dump(), "累積荷重")) << row().dump();
  }
  {
    json in = inputsOf(need * 0.95);
    in["floors"][0]["area_m2"] = in["floors"][0]["area_m2"].get<double>() / 2;
    in["floors"][0]["lw_cm_m2"] = lw, in["floors"][0]["lw_source"] = kFake;
    give(in);
    EXPECT_TRUE(row().value("model_short", false)) << row().dump();
    EXPECT_TRUE(has(row().at("reasons").dump(), "床面積")) << row().dump();
  }
}

// Enough with both: a note as before, never 要確認 on the row; the inputs' own row of stage 7 asks.
TEST_F(OneAnswer1, ADifferenceThatIsStillEnoughIsANote) {
  house();
  give(inputsOf(70, 50));
  ok("change_roof", {{"id", roof}, {"pitch", 10}});
  everyPlaceSays(false);
  const json r = row();
  EXPECT_TRUE(r.contains("model_check")) << r.dump();
  EXPECT_TRUE(has(r.value("input_notes", json::array()).dump(), "見付面積")) << r.dump();
  EXPECT_TRUE(has(stage(n1 + " X 方向の壁量").details, "参考")) << stage(n1 + " X 方向の壁量").details;
  json in = inputsOf(70, 50);
  in["floors"][0]["area_m2"] = in["floors"][0]["area_m2"].get<double>() - 5;
  give(in);
  everyPlaceSays(false);
  EXPECT_EQ(stage("壁量の計算の入力とモデル").state, "要確認");
}

// The balance (四分割): the plan given is smaller than the house.
TEST_F(OneAnswer1, ABalanceEnoughByTheGivenPlanOnly) {
  house();
  give(inputsOf(70, 50));
  const json whole = row("quarter_balance", "1", "Y");
  ASSERT_EQ(whole.at("status"), "pass") << whole.dump();
  // a little wall on the north, much on the south; the plan given half as long as the house
  json in = inputsOf(30, 50);
  for (json& w : in["walls"])
    if (w.at("id") == "xn1") w["spec"] = "board25", w["end"][0] = M;
  in["floors"][0]["plan"]["x"] = {0, 4 * M};
  give(in);
  const json q = row("quarter_balance", "1", "X");
  EXPECT_EQ(q.at("status"), "not_evaluated") << q.dump();
  EXPECT_TRUE(q.value("model_short", false)) << q.dump();
  EXPECT_EQ(stage(n1 + " X 方向の四分割").state, "要確認") << stage(n1 + " X 方向の四分割").details;
  EXPECT_TRUE(has(table(9), "要確認")) << table(9);
}

// The same for another value by hand: a 採光補正係数 larger than the model's that alone makes the room enough (令20条): 要確認 by the
// one judgement (roomDaylightCheck), as check_drawing_set tells it.
TEST_F(OneAnswer1, ADaylightFactorOverTheModelsIsToBeConfirmed) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -600}, {"", "1FL", 0}}));
  const std::string south = ok("create_wall", {{"points", ring(8000, 5000)}, {"thickness", 120}, {"height", 5600}})["ids"][0];
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 2300}, {"height", 1100}, {"sill", 900}});
  const std::string outline = ok("create_polygon", {{"points", {{-5000, -1500, 0}, {13000, -1500, 0}, {13000, 10000, 0}, {-5000, 10000, 0}}}}).at("id");
  ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
  ok("set_site_zone", {{"zone", "residential"}, {"source", "架空の都市計画図"}});
  const std::string room = ok("create_room", {{"at", {4000, 2500}}, {"name", "居間"}}).at("id");
  ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}});
  const auto check = [&] {
    for (const auto& r : roomOpeningInputs(m.document()).rooms)
      if (r.room.id == room) return roomDaylightCheck(r);
    return RoomDaylightCheck{};
  };
  ok("set_opening_daylight", {{"host", south}, {"factor", 3.0}, {"basis", "架空"}});
  const auto told = check();
  EXPECT_EQ(told.daylightState, "要確認") << told.daylightText;
  EXPECT_TRUE(has(told.daylightText, "モデルの値にすると")) << told.daylightText;
  double own = -1;
  for (const auto& e : daylightFactorEstimates(m.document()))
    if (e.host == south) own = e.factor;
  ASSERT_GE(own, 0);
  ok("set_opening_daylight", {{"host", south}, {"factor", std::floor(own * 100) / 100}, {"basis", "架空"}});
  EXPECT_EQ(check().daylightState, "参考値を外れる") << check().daylightText;
}

// B-5: the sentences taken out of the application set's drawings are collected, the words left are the same.
TEST(OneAnswer1Words, TheSentencesLeftOutAreCollected) {
  const std::string note = "壁量は令第46条第4項による。適合の判断ではありません。表は 2025 年版";
  std::vector<std::string> left;
  EXPECT_EQ(asSubmittedCalculation(note, left), asSubmittedCalculation(note));
  ASSERT_EQ(left.size(), 1u);
  EXPECT_EQ(left[0], "適合の判断ではありません");
}

// B-5: the control sheet: made from the set's own results, told apart from the sheets of the application.
TEST_F(OneAnswer1, TheControlSheetTellsWhatWasNotChecked) {
  house();
  give(inputsOf(70, 50));
  DrawingSetSpec spec;
  spec.purpose = "submit";
  const auto set = drawingSet(m.document(), spec);
  ASSERT_TRUE(set) << set.error();
  const auto control = submissionControl(m.document(), *set, spec);
  ASSERT_TRUE(control) << control.error();
  ASSERT_FALSE(control->rows.empty());
  // (one sheet before lane plainframe1, which takes the sentences for the check off the structure's drawings too: they are listed here)
  ASSERT_LE(control->sheets.size(), 2u);
  std::string words;
  for (const auto& s : control->sheets)
    for (const auto& i : s.items) words += joined(i.text);
  EXPECT_FALSE(has(words, "AI は")) << words;
  EXPECT_TRUE(has(words, "アプリが照らしていない物の一覧") && has(words, "提出しない") && has(words, "確かめた印")) << words;
  // every sentence taken out of a sheet, with the sheet
  std::size_t sentences = 0;
  for (std::size_t i = 0; i < set->sheets.size(); ++i)
    for (const std::string& left : set->sheets[i].leftOutWords) {
      ++sentences;
      EXPECT_TRUE(std::any_of(control->rows.begin(), control->rows.end(),
                              [&](const auto& r) { return has(joined(r.what), joined(left)) && has(r.where, set->numbers[i]); })) << set->names[i] << " " << left;
    }
  EXPECT_GT(sentences, 0u);
  // the sheets kept out of the set
  ASSERT_FALSE(set->leftOutSheets.empty());
  for (const auto& l : set->leftOutSheets)
    EXPECT_TRUE(std::any_of(control->rows.begin(), control->rows.end(), [&](const auto& r) { return has(r.where + r.what, l.name); })) << l.name;
  // the checks not evaluated: real rows of the stages
  bool open = false;
  for (int stage = 1; stage <= 10; ++stage)
    for (const auto& c : permitChecks(m.document(), stage))
      if (c.state == "未評価") {
        open = true;
        EXPECT_TRUE(std::any_of(control->rows.begin(), control->rows.end(), [&](const auto& r) { return has(r.what, c.item); })) << c.item;
      }
  EXPECT_TRUE(open);
  // no sheet of the set has the control sheet's words, and the kept set none of it
  for (const auto& s : set->sheets)
    for (const auto& i : s.items) EXPECT_FALSE(has(i.text, "アプリが照らしていない物"));
  // another model, other rows
  const std::size_t before = control->rows.size();
  Modeler empty;
  const auto bare = drawingSet(empty.document(), spec);
  if (bare) {
    const auto other = submissionControl(empty.document(), *bare, spec);
    ASSERT_TRUE(other) << other.error();
    EXPECT_NE(other->rows.size(), before);
  }
}

// B-5: written beside the set by the command, for the application set only; the answer's sheets are the set's.
TEST_F(OneAnswer1, TheCommandWritesTheControlSheetBesideTheSet) {
  house();
  give(inputsOf(70, 50));
  const auto base = std::filesystem::temp_directory_path() / "sbr_oneanswer1";
  std::error_code e;
  std::filesystem::remove_all(base, e);
  for (const char* purpose : {"submit", "keep"}) {
    const auto folder = base / purpose;
    std::filesystem::create_directories(folder);
    const json r = ok("export_drawing_set", {{"folder", folder.u8string()}, {"purpose", purpose}});
    std::size_t files = 0;
    for (const auto& f : std::filesystem::directory_iterator(folder)) files += f.is_regular_file();
    if (std::string(purpose) == "submit") {
      ASSERT_TRUE(r.contains("control_sheet")) << r.dump().substr(0, 800);
      for (const auto& p : r.at("control_sheet").at("files")) EXPECT_TRUE(std::filesystem::exists(std::filesystem::u8path(p.get<std::string>())));
      EXPECT_EQ(files, r.at("sheets").size() + r.at("control_sheet").at("files").size());
      EXPECT_FALSE(has(r.at("sheets").dump(), "控え"));
    } else {
      EXPECT_FALSE(r.contains("control_sheet"));
      EXPECT_EQ(files, r.at("sheets").size());
    }
  }
}
