// docs/lanes/codereview20.md: what came in with base520 and base521, looked at with another pair of eyes; and the rest of the
// envelope's walls over a low ceiling. Every house and every value is 「架空」.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SectionDetails.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "架空（codereview20）";

struct CodeReview20 : testing::Test {
  Modeler m;
  api::CommandApi api{m};

  json run(const std::string& command, const json& args) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json room(const std::string& name, std::vector<double> rect, double ceiling) {
    json r = json::array();
    for (double v : rect) r.push_back(v * M);
    return {{"name", name}, {"rect", r}, {"finish", {{"ceiling_height", ceiling}}}};
  }
  void storey(const std::string& level, double height, const json& rooms) {
    ok("layout_storey", {{"level", level}, {"height", height}, {"exterior_type", "exterior_siding"}, {"interior_type", "interior_board"}, {"rooms", rooms}});
  }
  static std::string attr(const Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  }
  std::string ceilingOf(const std::string& name) {
    for (const auto& r : m.rooms())
      if (r.name == name)
        for (const auto& o : m.document().objects())
          if (attr(o, "kind") == "ceiling" && attr(o, "room") == r.id) return o.id;
    ADD_FAILURE() << "no ceiling: " << name;
    return {};
  }
  void insulate(const json& ids, double thickness, const std::string& position = {}) {
    json a = {{"ids", ids}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", thickness}, {"conductivity", 0.038}, {"placement", position == "beam_top" ? "outside" : "fill"}, {"source", kFake}};
    if (!position.empty()) a["position"] = position;
    ok("set_insulation", a);
  }
  json outerWalls() {
    json ids = json::array();
    for (const auto& o : m.document().objects())
      if (attr(o, "kind") == "wall" && attr(o, "wall_type") == "exterior_siding") ids.push_back(o.id);
    return ids;
  }
  std::string partitionAt(double x, double y) {  // on the partition's line, its middle
    for (const auto& o : m.document().objects()) {
      if (attr(o, "kind") != "wall" || attr(o, "wall_type") != "interior_board") continue;
      const Bnd_Box b = m.document().worldBounds(o);
      if (x > b.CornerMin().X() - 1 && x < b.CornerMax().X() + 1 && y > b.CornerMin().Y() - 1 && y < b.CornerMax().Y() + 1) return o.id;
    }
    ADD_FAILURE() << "no partition at " << x << ", " << y;
    return {};
  }
  // The rows over a low ceiling, by the ceiling: their areas.
  std::map<std::string, double> over() {
    std::map<std::string, double> out;
    const json found = ok("envelope_inputs");
    const auto rooms = m.rooms();
    for (const auto& p : found.at("parts"))
      if (p.at("name").get<std::string>().find("小屋裏側") != std::string::npos) {
        EXPECT_EQ(p.at("adjacent"), "open");
        EXPECT_TRUE(p.at("missing").empty()) << p.dump();
        const std::string basis = p.at("area_basis");
        for (const char* name : {"LDK", "洋室", "洗面", "納戸"})
          if (std::any_of(rooms.begin(), rooms.end(), [&](const auto& r) { return r.name == name; }) &&
              basis.find("天井 " + m.document().find(ceilingOf(name))->name) != std::string::npos) out[name] += p.at("area_m2").get<double>();
      }
    return out;
  }
  // 平屋: LDK 2700, 洋室 2400, 洗面 2200 high, side by side.
  void oneStorey() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "軒高"}, {"elevation", 3550}}}}});
    storey("1FL", 3000, {room("LDK", {0, 0, 5, 6}, 2700), room("洋室", {5, 0, 9, 3}, 2400), room("洗面", {5, 3, 9, 6}, 2200)});
    ok("make_ceilings");
    insulate(outerWalls(), 105);
  }
};
}  // namespace

// By hand (mm): 洋室 beside LDK 2730 × 300 = 0.819 m²; 洗面 beside LDK 2730 × 500 = 1.365, beside 洋室 3640 × 200 = 0.728.
TEST_F(CodeReview20, TheStepBetweenTwoInsulatedCeilingsIsAWallOfTheEnvelope) {
  oneStorey();
  insulate({ceilingOf("LDK"), ceilingOf("洋室"), ceilingOf("洗面")}, 155);
  auto rows = over();
  EXPECT_EQ(rows.size(), 2u);
  EXPECT_NEAR(rows["洋室"], 0.819, 0.006);
  EXPECT_NEAR(rows["洗面"], 1.365 + 0.728, 0.011);
  // the partition's own insulation there, when it has one
  const std::string partition = partitionAt(5 * M, 1.5 * M);
  insulate({partition}, 50);
  int own = 0;
  const json found = ok("envelope_inputs");
  for (const auto& p : found.at("parts"))
    if (p.at("name").get<std::string>().find("小屋裏側") != std::string::npos && p.at("area_basis").get<std::string>().find("その壁の物") != std::string::npos) ++own;
  EXPECT_GE(own, 1);
  // The person counts the partition itself (its whole height, as an outer part): that row alone over its ceiling.
  ok("set_envelope_inputs", {{"items", {{{"id", partition}, {"adjacent", "open"}}}}});
  rows = over();
  EXPECT_EQ(rows.count("洋室"), 0u);
  ok("set_envelope_inputs", {{"items", {{{"id", partition}, {"adjacent", ""}}}}});
  // no insulated ceiling: none (屋根断熱)
  ok("set_insulation", {{"ids", {ceilingOf("LDK"), ceilingOf("洋室"), ceilingOf("洗面")}}, {"material", ""}});
  EXPECT_TRUE(over().empty());
}

TEST_F(CodeReview20, CeilingsAtOneHeightHaveNoStep) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "軒高"}, {"elevation", 3550}}}}});
  storey("1FL", 3000, {room("LDK", {0, 0, 5, 6}, 2400), room("洋室", {5, 0, 9, 6}, 2400)});
  ok("make_ceilings");
  insulate(outerWalls(), 105);
  insulate({ceilingOf("LDK"), ceilingOf("洋室")}, 155);
  EXPECT_TRUE(over().empty());
}

// 屋根断熱 over the LDK alone: from the low ceilings up to its roof (a flat one's underside at 3550 over the GL).
// By hand: 2730 × (3550 − 2950) = 1.638 m², 2730 × (3550 − 2750) = 2.184, and 洗面 beside 洋室 0.728.
TEST_F(CodeReview20, BesideAnInsulatedRoofTheWallGoesUpToIt) {
  oneStorey();
  const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {5 * M, 0}, {5 * M, 6 * M}, {0, 6 * M}}}, {"kind", "shed"}, {"fall", {0, 1}}, {"pitch", 0.01}, {"height", 3550}, {"eave", 0}, {"thickness", 100}}).at("id");
  insulate({ceilingOf("洋室"), ceilingOf("洗面")}, 155);
  insulate({roof}, 155);
  auto rows = over();
  EXPECT_NEAR(rows["洋室"], 1.638, 0.02);
  EXPECT_NEAR(rows["洗面"], 2.184 + 0.728, 0.03);
}

// 桁上断熱 over a 下屋: from the 桁 (the lean-to's roof at 3000) to the upper floor (3450): 3640 × 450 = 1.638 m²; with the
// insulation on the ceiling (550 + 2200) 3640 × 700 = 2.548.
TEST_F(CodeReview20, TheWallOverALeanToInsulatedOnItsBeams) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "2FL"}, {"elevation", 3450}}, {{"name", "軒高"}, {"elevation", 6250}}}}});
  storey("1FL", 2900, {room("LDK", {0, 0, 6, 6}, 2400), room("納戸", {6, 0, 9, 4}, 2200)});
  storey("2FL", 2800, json::array({room("洋室", {0, 0, 6, 6}, 2400)}));
  ok("create_roof", {{"outline", {{6 * M, 0}, {9 * M, 0}, {9 * M, 4 * M}, {6 * M, 4 * M}}}, {"kind", "shed"}, {"fall", {1, 0}}, {"height", 3000}, {"pitch", 1}, {"eave", 450}, {"gable_eave", 300}, {"thickness", 100}, {"wall_sides", {3}}});
  ok("make_ceilings");
  insulate(outerWalls(), 105);
  insulate({ceilingOf("納戸"), ceilingOf("洋室")}, 155);
  EXPECT_NEAR(over()["納戸"], 2.548, 0.006);
  insulate({ceilingOf("納戸")}, 155, "beam_top");
  EXPECT_NEAR(over()["納戸"], 1.638, 0.006);
}

// Saved under another name, the file before is the older work kept on purpose: an agent's save to it does not go over it unasked.
TEST_F(CodeReview20, TheFileBeforeASaveAsIsNotWrittenOverUnasked) {
  const auto folder = std::filesystem::temp_directory_path() / std::filesystem::u8path("codereview20 日本語");
  std::filesystem::remove_all(folder);
  std::filesystem::create_directories(folder);
  const auto at = [&](const char* name) { return (folder / std::filesystem::u8path(name)).u8string(); };
  const auto bytes = [&](const char* name) {
    std::ifstream in(folder / std::filesystem::u8path(name), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
  };
  ok("create_box", {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
  ok("save", {{"path", at("元.sbr")}});
  const std::string before = bytes("元.sbr");
  ok("create_box", {{"origin", {500, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
  ASSERT_TRUE(m.save(at("次.sbr")));  // 名前を付けて保存, by the person
  const json refused = run("save", {{"path", at("元.sbr")}});
  EXPECT_FALSE(refused.value("ok", true)) << refused.dump();
  EXPECT_EQ(bytes("元.sbr"), before);
  // once the person says so: the one there is kept
  const json r = ok("save", {{"path", at("元.sbr")}, {"replace", true}});
  EXPECT_TRUE(r.value("copy", false));
  EXPECT_EQ(bytes("元.sbr.bak1"), before);
  ok("create_box", {{"origin", {900, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
  ok("save", {{"path", at("元.sbr")}});  // this session's own copy, written again
  ok("save", {{"path", at("次.sbr")}});
  std::filesystem::remove_all(folder);
}

#ifdef _WIN32
// A path within Windows' 260 that the new file's longer name beside it goes over: opened, and it can be saved again.
TEST_F(CodeReview20, AFileAtTheEndOfALongPathCanBeSaved) {
  const auto folder = std::filesystem::temp_directory_path() / std::filesystem::u8path("codereview20 長い道のり");
  std::filesystem::remove_all(folder);
  std::filesystem::create_directories(folder);
  const auto there = folder.native().size() + 1;
  ASSERT_LT(there, 200u);
  const auto path = folder / (std::string(252 - there, 'a') + ".sbr");  // 256 in all
  ok("create_box", {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
  ok("save", {{"path", path.u8string()}});
  ok("create_box", {{"origin", {300, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
  ok("save", {{"path", path.u8string()}});
  Modeler again;
  ASSERT_TRUE(again.load(path.u8string()));
  EXPECT_EQ(again.document().objects().size(), 2u);
  const json over = run("save", {{"path", (folder / (std::string(258 - there, 'c') + ".sbr")).u8string()}});
  EXPECT_FALSE(over.value("ok", true));
  EXPECT_NE(over.dump().find("長すぎます"), std::string::npos) << over.dump();
  const json r = run("save", {{"path", (folder / (std::string(252, 'b') + ".sbr")).u8string()}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NE(r.dump().find("長すぎます"), std::string::npos) << r.dump();
  std::filesystem::remove_all(folder);
}
#endif

// コの字: the windows on the court have the other wing across. They face outside (they were told 「内壁の開口」, and their walls
// and windows had no direction), and the light is measured to that wing (令20条2項1号 「当該建築物の他の部分」の対向部), not the boundary.
TEST_F(CodeReview20, AWindowOnACourtFacesOutsideAndIsMeasuredToTheOtherWing) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "軒高"}, {"elevation", 3450}}}}});
  storey("1FL", 2900, {room("LDK", {0, 0, 3, 8}, 2400), room("廊下", {3, 0, 6, 2}, 2400), room("寝室", {6, 0, 9, 8}, 2400)});
  ok("set_site_boundary", {{"points", {{-5000, -5000}, {13190, -5000}, {13190, 12280}, {-5000, 12280}}}, {"source", kFake}});
  ok("set_site_zone", {{"zone", "residential"}, {"source", kFake}});
  ok("set_site_north", {{"angle", 90}, {"source", kFake}});
  std::string host;
  for (const auto& o : m.document().objects()) {
    if (attr(o, "kind") != "wall" || attr(o, "wall_type") != "exterior_siding") continue;
    const Bnd_Box b = m.document().worldBounds(o);
    if (b.CornerMin().X() > 2 * M && b.CornerMax().X() < 4 * M && b.CornerMax().Y() > 7 * M) host = o.id;
  }
  ASSERT_FALSE(host.empty());
  const Bnd_Box court = m.document().worldBounds(*m.document().find(host));
  const double clear = 2 * (4.5 * M - court.CornerMax().X());
  ok("place_openings", {{"host", host}, {"face_normal", {1, 0, 0}}, {"count", 1}, {"width", 1650}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
  const json e = ok("daylight_factor_estimates").at("openings").at(0);
  ASSERT_TRUE(e.contains("factor")) << e.dump();
  EXPECT_NEAR(e.at("horizontal_mm").get<double>(), clear, 2.0) << e.dump();
  const double high = court.CornerMax().Z() - (550 + 900 + 550);
  EXPECT_NEAR(e.at("vertical_mm").get<double>(), high, 1.0);
  EXPECT_NEAR(e.at("factor").get<double>(), std::min(3.0, clear / high * 6 - 1.4), 0.02);
  EXPECT_NE(e.at("basis").get<std::string>().find("向かい合うこの建物の部分"), std::string::npos);
  // (and its details are drawn: the wall is an outer one there too, its way out into the court)
  const auto cuts = kanabakariCandidates(m.document());
  const auto cut = std::find_if(cuts.begin(), cuts.end(), [&](const KanabakariCut& c) { return c.wall == host; });
  ASSERT_NE(cut, cuts.end());
  EXPECT_GT(cut->outward.X(), 0.99);
  insulate(outerWalls(), 105);
  const json inputs = ok("envelope_inputs");
  for (const auto& p : inputs.at("parts"))
    if (p.at("part") == "window" || p.at("part") == "wall") EXPECT_FALSE(p.value("direction", "").empty()) << p.dump();
}
