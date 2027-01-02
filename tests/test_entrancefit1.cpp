// Lane entrancefit1 (docs/lanes/entrancefit1.md): the 部分詳細図（玄関まわり） holds on an A3 sheet at its scales, whatever the house: the step under
// the door's foot, beside it, the floors broken off nearer, or on a sheet of its own.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "../src/core/src/DetailSheet.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
const std::string kEntrance = "部分詳細図（玄関まわり）", kStep = "部分詳細図（上がり框・土間）";
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
std::string words(const PartialDetail& d) {
  std::string out;
  for (const auto& i : d.view.items)
    if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
  return out;
}
draw::Sheet onA3(const PartialDetail& d) {
  draw::SheetSpec paper;
  paper.paper = "A3", paper.scale = d.scale, paper.title.drawing = d.name;
  auto laid = draw::layoutSheet(d.view, paper);
  EXPECT_TRUE(laid) << d.name;
  return laid ? *laid : draw::Sheet{};
}
// What is wrong on the sheet: beyond the paper or its frame, or words on words.
std::string wrong(const PartialDetail& d) {
  const draw::Sheet sheet = onA3(d);
  std::string out = sheet.overflows ? "overflows\n" : "";
  for (const auto& f : draw::checkSheet(sheet))
    if (f.kind == "text_on_text" || f.kind == "line_through_text" || f.kind == "off_paper" || f.kind == "off_frame" || f.kind == "does_not_fit") out += f.kind + ": " + f.text + " / " + f.other + "\n";
  return out;
}
class EntranceFit1Houses : public testing::TestWithParam<const char*> {};
}  // namespace

TEST_P(EntranceFit1Houses, TheEntranceHoldsOnItsSheet) {
  Modeler m;
  ASSERT_TRUE(m.load(std::string(SBR_SOURCE_DIR) + "/examples/example_" + GetParam() + ".sbr"));
  bool door = false, step = false;
  for (const PartialDetail& d : partialDetails(m.document())) {
    if (d.name != kEntrance && d.name != kStep) continue;
    EXPECT_EQ(wrong(d), "") << d.name;
    const std::string w = words(d);
    if (has(w, "a 玄関の戸の下（断面）")) {
      door = true;
      EXPECT_EQ(d.scale, 10.0);
    }
    if (has(w, "上がり框（断面）")) {
      step = true;
      EXPECT_TRUE(d.scale == 5.0 || d.view.secondScale == 5.0);
    }
  }
  EXPECT_TRUE(door && step);
}
INSTANTIATE_TEST_SUITE_P(Examples, EntranceFit1Houses, testing::Values("e", "f", "g", "h", "j", "k", "n"));

// The door's foot given as a plain frame of some size (paper mm): what is done with the step.
TEST(EntranceFit1, TheStepGoesUnderBesideOrToItsOwnSheet) {
  Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  };
  constexpr double M = 910;
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", 600}, {"thickness", 24}});
  ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 400}});
  const std::string room = ok("create_room", {{"at", {3 * M, 2 * M}}, {"base", 600}, {"name", "玄関"}}).at("id");
  ok("make_earth_floor", {{"room", room}, {"outline", json::array({{0, 0}, {2 * M, 0}, {2 * M, 4 * M}, {0, 4 * M}})}, {"floor_offset", -180}});
  const json parts = json::array();
  const detail::DetailContext context{m.document(), parts};
  const auto with = [&](double wide, double high) {
    detail::Sheet s;
    s.k = 10;
    s.path({gp_Pnt2d(0, 0), gp_Pnt2d(wide * 10, 0), gp_Pnt2d(wide * 10, high * 10), gp_Pnt2d(0, high * 10)}, true, 0.3);
    PartialDetail entrance;
    entrance.name = kEntrance;
    detail::finish(entrance, std::move(s));
    auto apart = detail::stepDetails(context, &entrance);
    EXPECT_EQ(wrong(entrance), "");
    for (const PartialDetail& d : apart) EXPECT_EQ(wrong(d), "");
    // Where the step's title is against the frame: -1 under it, 1 beside it, 0: not on this sheet.
    int where = 0;
    for (const auto& i : entrance.view.items)
      if (i.kind == draw::Item::Kind::Text && has(i.text, "b 上がり框")) where = i.points.front().Y() < 0 ? -1 : 1;
    EXPECT_EQ(apart.size(), where == 0 ? 1u : 0u);
    EXPECT_EQ(entrance.scale, 10.0);
    return where;
  };
  EXPECT_EQ(with(150, 60), -1);
  EXPECT_EQ(with(60, 150), 1);
  EXPECT_EQ(with(250, 150), 0);
}
