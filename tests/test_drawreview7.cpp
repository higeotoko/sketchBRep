// docs/lanes/drawreview7c.md: what was wrong on the drawings of a made-up house with a 中庭 (an L of two storeys, closed by one of
// one storey), and its wall quantity with a 準耐力壁. Every value is 「架空」.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Ax3.hxx>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/doc/UnderfloorReach.h"
#include <functional>
#include "../src/core/src/DrawingInternal.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "架空（drawreview7）";
bool has(const std::string& all, const std::string& part) { return all.find(part) != std::string::npos; }

struct DrawReview7 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json made;  // generate_frame's answer

  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static std::string attr(const Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  }
  static json room(const std::string& name, std::vector<double> rect, json openings = json::array()) {
    json r = json::array();
    for (double v : rect) r.push_back(v * M);
    return {{"name", name}, {"rect", r}, {"use", "寝室"}, {"finish", {{"ceiling_height", 2400}}}, {"openings", openings}, {"daylight", {{"kind", "dwelling"}}}};
  }
  static json window(const char* side, double at, double width, double height, double sill) {
    return {{"side", side}, {"kind", "window"}, {"at", at * M}, {"width", width}, {"height", height}, {"sill", sill}, {"fitting", {{"type", "sliding_double"}}}};
  }
  static json ring(const std::vector<std::pair<double, double>>& points) {
    json out = json::array();
    for (const auto& [x, y] : points) out.push_back({x * M, y * M});
    return out;
  }
  // The court is (3, 4)-(7, 8): LDK south of it, a 廊下 (one storey) north, their windows in line.
  void house(bool roomInCourt = false) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "2FL"}, {"elevation", 3450}}, {{"name", "軒高"}, {"elevation", 6250}}}}});
    const auto storey = [&](const char* level, double height, const json& rooms) {
      ok("layout_storey", {{"level", level}, {"height", height}, {"exterior_type", "exterior_siding"}, {"interior_type", "interior_board"}, {"rooms", rooms}});
    };
    storey("1FL", 2900,
           {room("LDK", {0, 0, 10, 4}, json::array({window("south", 2, 1690, 1100, 900), window("north", 5, 1690, 2000, 0)})), room("洋室", {0, 4, 3, 10}), room("和室", {7, 4, 10, 10}),
            room("廊下", {3, 8, 7, 10}, json::array({window("south", 5, 1690, 2000, 0), window("north", 5, 780, 900, 1100)}))});
    storey("2FL", 2800, {room("寝室", {0, 0, 10, 4}), room("書斎", {0, 4, 3, 10})});
    std::vector<std::string> roofs;
    roofs.push_back(ok("create_roof", {{"outline", ring({{0, 0}, {10, 0}, {10, 4}, {3, 4}, {3, 10}, {0, 10}})}, {"kind", "hip"}, {"height", 6250}, {"pitch", 4}, {"eave", 500}, {"thickness", 100}}).at("id"));
    roofs.push_back(ok("create_roof", {{"outline", ring({{10, 4}, {10, 10}, {3, 10}, {3, 8}, {7, 8}, {7, 4}})}, {"kind", "hip"}, {"height", 3450}, {"pitch", 3}, {"eave", 450}, {"thickness", 100}, {"wall_sides", {2, 5}}}).at("id"));
    for (const auto& r : roofs) ok("fit_walls_to_roof", {{"roof", r}});
    ok("set_roof_type", {{"ids", roofs}, {"type", "slate"}});
    if (roomInCourt) ok("create_room", {{"at", {5 * M, 6 * M}}, {"base", 550}, {"name", "サンルーム"}});
    made = ok("generate_frame", {{"system", "timber"}, {"recipe", "post_beam_2storey"}, {"from_walls", true}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
};
}  // namespace

// 大引・根太・床束 under the court and the 小屋梁 over it, in the open air.
TEST_F(DrawReview7, NoFrameStandsInACourt) {
  house();
  EXPECT_TRUE(has(made.dump(), "中庭と読みました")) << made.dump().substr(0, 3000);
  int seen = 0;
  for (const auto& o : m.document().objects()) {
    if (attr(o, "frame_key").empty() || attr(o, "frame_key").rfind("grid/", 0) == 0 || o.shape.IsNull()) continue;
    ++seen;
    const Bnd_Box b = m.document().worldBounds(o);
    const double x0 = std::max(b.CornerMin().X(), 3 * M + 200), x1 = std::min(b.CornerMax().X(), 7 * M - 200);
    const double y0 = std::max(b.CornerMin().Y(), 4 * M + 200), y1 = std::min(b.CornerMax().Y(), 8 * M - 200);
    const std::string kind = attr(o, "kind");
    if (x1 <= x0 || y1 <= y0) continue;
    EXPECT_TRUE(has(kind, "rafter")) << kind << " " << attr(o, "frame_key");  // (the eaves reach out over it)
  }
  EXPECT_GT(seen, 100);
}

// The stems round the court have no 人通口 out to it, and its ground is no part of the underfloor.
TEST_F(DrawReview7, NoPassageOpensToTheCourt) {
  house();
  const json plan = ok("generate_foundation", {{"inputs", {{"frame", made["frame"]}}}, {"preview", true}});
  const json f = ok("generate_foundation", {{"inputs", {{"frame", made["frame"]}}}, {"preview", false}, {"expected_revision", plan["apply"]["expected_revision"]}});
  int passages = 0;
  const std::function<void(const json&)> walk = [&](const json& j) {
    if (j.is_object() && j.contains("at") && j.contains("width") && j["at"].is_array() && j["at"].size() == 2 && j["at"][0].is_number()) {
      const double x = j["at"][0].get<double>(), y = j["at"][1].get<double>();
      ++passages;
      EXPECT_FALSE(x > 3 * M - 100 && x < 7 * M + 100 && y > 4 * M - 100 && y < 8 * M + 100) << j.dump();
    }
    if (j.is_structured()) for (const auto& v : j) walk(v);
  };
  walk(f);
  EXPECT_GT(passages, 0);
  for (const auto& part : doc::underfloorReach(m.document()).parts)
    EXPECT_FALSE(part.at.X() > 3 * M && part.at.X() < 7 * M && part.at.Y() > 4 * M && part.at.Y() < 8 * M);
}

// A room there (its roof not drawn yet) is a part of the storey, as before.
TEST_F(DrawReview7, ARoomWithNoRoofYetIsNoCourt) {
  house(true);
  EXPECT_FALSE(has(made.dump(), "中庭と読みました"));
  bool floor = false;
  for (const auto& o : m.document().objects()) floor = floor || attr(o, "frame_key") == "floor/post/5/5";
  EXPECT_TRUE(floor);
}

// The 2nd storey's eave over the corner of the 下屋: its 束 and 間柱 went up to it, 2.6 m out of the 下屋's roof.
TEST_F(DrawReview7, WhatStandsOnTheLowerWallStopsUnderItsRoof) {
  house();
  int seen = 0;
  for (const auto& o : m.document().objects())
    if (attr(o, "frame_key").rfind("roof/lower/", 0) == 0) {
      ++seen;
      EXPECT_LT(m.document().worldBounds(o).CornerMax().Z(), 3450 + 1.5 * M * 0.3 + 120) << attr(o, "frame_key");
    }
  EXPECT_GT(seen, 20);
}

// The LDK's door on the court is behind the 廊下: seen through two windows in line, its mark and its ★H stood on the 廊下's window.
TEST_F(DrawReview7, AWindowOfTheCourtIsNotOnTheElevation) {
  house();
  const auto rows = openingSchedule(m.document()).rows;
  const auto seen = [&](double y, const gp_Dir& viewer) {
    for (const auto& r : rows)
      if (std::abs(r.center.X() - 5 * M) < 50 && std::abs(r.center.Y() - y * M) < 200) return draw::detail::openingSeenAt(m.document(), rows, r, viewer).has_value();
    ADD_FAILURE() << "no opening at y " << y;
    return false;
  };
  EXPECT_TRUE(seen(10, gp_Dir(0, 1, 0)));   // the 廊下's own, from the north
  EXPECT_FALSE(seen(4, gp_Dir(0, 1, 0)));   // the LDK's behind it
  EXPECT_TRUE(seen(8, gp_Dir(0, 1, 0)) == false) << "the 廊下's on the court, from behind, through its own north window";
}

// The model's own Wd and a 準耐力壁 together: the wall quantity asked the columns for their lengths, the columns the wall quantity
// for the Wd, round and round until the app was gone.
TEST_F(DrawReview7, ASemiBearingWallWithTheWeightsOfTheModel) {
  house();
  const auto own = [&](double v) { return json{{"n_m2", v}, {"source", kFake}}; };
  ok("set_load_inputs", {{"parts", {{"roof:slate", own(340)}, {"wall_out:exterior_siding", own(150)}, {"wall_in:exterior_siding", own(100)}, {"wall_out:interior_board", own(100)}, {"wall_in:interior_board", own(100)},
                                    {"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}}, {"floor_upper", {{"row", "floor_board"}}}}}});
  ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 5000}, {"source", kFake}}}}}});  // lane topublic: the weights ask for it; the court asks for no roof
  const json semi = {{"id", "s1"}, {"floor", "1F"}, {"direction", "X"}, {"start", {7 * M, 4 * M}}, {"end", {10 * M, 4 * M}}, {"height_mm", 2900}, {"verified", true}, {"spec", "semi"},
                     {"semi", {{"clear_height_mm", 2400}, {"layers", json::array({{{"material", "board"}, {"base_ratio", 0.9}, {"base_source", kFake}, {"table2_item", "12"}, {"faces", 2}, {"heights_mm", {2300}}}})}}}};
  json floors = json::array();
  for (const char* f : {"1F", "2F"}) floors.push_back({{"id", f}, {"name", std::string(f).substr(0, 1) + "階"}, {"walls_complete", true}});
  ok("set_wall_calculation", {{"from_model", true}, {"inputs", {{"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake}, {"walls", json::array({semi})}, {"floors", floors}}}});
  ASSERT_TRUE(has(m.document().settings().wallCalculation, "モデルの重さから")) << ok("seismic_load").dump().substr(0, 6000);
  const json r = ok("check_wall_quantity");
  // The height between the 横架材 is not the model's: told.
  const auto lengths = columnClearHeights(m.document());
  ASSERT_TRUE(lengths.count(1));
  bool told = false;
  for (const auto& row : r.at("rows"))
    if (row.at("floor") == "1F" && row.at("direction") == "X" && row.contains("model_check"))
      for (const auto& d : row.at("model_check").at("differs")) told = told || (d.at("key") == "clear_height_mm" && d.at("model") == *lengths.at(1).rbegin());
  EXPECT_TRUE(told) << r.at("rows").dump().substr(0, 3000);
  for (const auto& row : columnRows(m.document())) EXPECT_TRUE(row.wdNm2.has_value()) << row.role;
}

// The × is the mark of a cut across a member. Along it (a post or a 大引 in the cut's plane) it was two lines metres long.
TEST_F(DrawReview7, NoCrossOnAMemberCutAlongItsLength) {
  house();
  draw::ViewSpec spec;
  spec.kind = draw::ViewKind::Section;
  spec.paperScale = 50;
  spec.hatchScale = 50;
  spec.fill = true;
  spec.frame = gp_Ax3(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0), gp_Dir(1, 0, 0));  // along the south wall's line: its posts, 土台, 胴差, 軒桁
  const auto v = draw::makeView(m.document(), spec);
  ASSERT_TRUE(v) << v.error();
  int slanted = 0;
  double longest = 0;
  for (const auto& i : v->items)
    for (std::size_t k = 1; k < i.points.size(); ++k) {
      const double du = std::abs(i.points[k].X() - i.points[k - 1].X()), dv = std::abs(i.points[k].Y() - i.points[k - 1].Y());
      if (du > 20 && dv > 20 && i.points[k].Y() < 6150 && i.points[k - 1].Y() < 6150) ++slanted, longest = std::max(longest, std::hypot(du, dv));
    }
  EXPECT_GT(slanted, 10);  // the beams that end there are crossed
  EXPECT_LT(longest, 700);
}
