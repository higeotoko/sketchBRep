// Lane jointsheet1 (docs/lanes/jointsheet1.md): the sheets of the 構造詳細図 of the joints hold on an A3 at 1:10 with all their notes, whatever
// the house: what does not go on one goes on the next, and no words are on others or on lines.
#include <gtest/gtest.h>

#include <array>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "../src/core/src/JointFigures.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StandardSpecs.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct House {
  Modeler m;
  api::CommandApi api{m};
  std::vector<json> answers;
  std::string failed;  // every call that did not go through

  json run(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // "$revision", or "$<call>.<path>": the answer of an earlier call.
  json filled(const json& v) {
    if (v.is_string() && v.get_ref<const std::string&>().rfind("$", 0) == 0) {
      const std::string s = v.get<std::string>().substr(1);
      if (s == "revision") return m.history().revision();
      std::stringstream in(s);
      std::string part;
      std::getline(in, part, '.');
      json at = answers.at(std::stoul(part));
      while (std::getline(in, part, '.')) at = at.is_array() ? json(at.at(std::stoul(part))) : json(at.at(part));
      return at;
    }
    if (!v.is_structured()) return v;
    json out = v;
    for (auto& x : out) x = filled(x);
    return out;
  }
  void make(const std::string& name) {
    std::ifstream in(std::string(SBR_SOURCE_DIR) + "/tools/examples/shapes3/house_" + name + "_calls.json", std::ios::binary);
    if (!in) {
      failed = "no calls";
      return;
    }
    const json calls = json::parse(in);
    for (const auto& c : calls) {
      const std::string which = "call " + std::to_string(answers.size()) + " " + c.at("tool").get<std::string>() + ": ";
      json r;
      try {
        r = run(c.at("tool"), filled(c.at("args")));
        if (!r.value("ok", false)) failed += which + r.value("error", std::string()).substr(0, 400) + "\n";
      } catch (const std::exception& e) {
        failed += which + "an earlier answer has no " + e.what() + "\n";
      }
      answers.push_back(r.value("result", json::object()));
    }
  }
};

// What is wrong on the sheet of it at a scale: beyond the paper or its frame, words on words or on lines.
std::string wrong(const draw::View& view, double scale) {
  draw::SheetSpec paper;
  paper.paper = "A3", paper.scale = scale, paper.title.drawing = view.spec.title;
  const auto laid = draw::layoutSheet(view, paper);
  if (!laid) return "not laid\n";
  std::string out = laid->overflows ? "overflows\n" : "";
  for (const auto& f : draw::checkSheet(*laid))
    if (f.kind == "text_on_text" || f.kind == "line_through_text" || f.kind == "off_paper" || f.kind == "off_frame" || f.kind == "does_not_fit") out += f.kind + ": " + f.text + " / " + f.other + "\n";
  return out;
}
void holds(const Document& d) {
  auto views = jointDetailViews(d);
  EXPECT_GE(views.size(), 3u);
  int number = 0;  // the figures' numbers go on over the sheets
  for (draw::View& v : views) {
    noteStandardValues(d, v);
    EXPECT_EQ(v.spec.paperScale, 10.0) << v.spec.title;
    EXPECT_EQ(wrong(v, v.spec.paperScale), "") << v.spec.title;
    int here = 0;
    std::string before;  // no number or size in two lines
    for (const auto& i : v.items) {
      if (i.kind != draw::Item::Kind::Text) continue;
      EXPECT_FALSE(!before.empty() && std::isdigit(static_cast<unsigned char>(before.back())) && i.text.rfind("0 が", 0) == 0) << before << " / " << i.text;
      before = i.text;
    }
    for (const auto& i : v.items)
      if (i.kind == draw::Item::Kind::Text && i.height > 3.4 && std::atoi(i.text.c_str()) > 0) ++here;
    EXPECT_GT(here, 0) << v.spec.title;
    number += here;
  }
  EXPECT_GE(number, 5);
}
class JointSheet1Examples : public testing::TestWithParam<const char*> {};
class JointSheet1Shapes : public testing::TestWithParam<const char*> {};
}  // namespace

TEST_P(JointSheet1Examples, EachSheetHoldsAtOneToTen) {
  Modeler m;
  ASSERT_TRUE(m.load(std::string(SBR_SOURCE_DIR) + "/examples/example_" + GetParam() + ".sbr"));
  holds(m.document());
}
INSTANTIATE_TEST_SUITE_P(Examples, JointSheet1Examples, testing::Values("e", "f", "g", "h", "j", "k", "n"));

TEST_P(JointSheet1Shapes, EachSheetHoldsAtOneToTen) {
  House h;
  h.make(GetParam());
  ASSERT_EQ(h.failed, "");
  holds(h.m.document());
}
INSTANTIATE_TEST_SUITE_P(Houses, JointSheet1Shapes, testing::Values("a", "b", "c", "d", "e", "f"));

// At a smaller scale the figures are drawn again for it, the words' room as wide on the paper; those of 1:10 put at 1:15 have words on others.
TEST(JointSheet1, ASmallerScaleIsDrawnForIt) {
  JointFigureInput in;
  in.sillKnown = in.columnKnown = in.beamKnown = true;
  std::vector<JointUse> uses;
  for (const auto& [mark, name, part] : {std::array{"(ち)", "20kN 引き寄せ金物", "HD-B20"}, std::array{"(ほ)", "羽子板ボルト又は短冊金物（スクリュー釘あり）", "SB-F"}, std::array{"(は)", "山形プレート VP 又はかど金物 CP-T", "VP"}}) {
    JointUse u;
    u.mark = mark, u.name = name, u.abbreviation = part;
    u.feet = {"1階 X1・Y9", "1階 X9・Y1"}, u.heads = {"1階 X1・Y9"};
    uses.push_back(u);
  }
  JointFigureInput::Brace brace;
  brace.thick = 45, brace.wide = 90, brace.count = 4, brace.run = 910, brace.rise = 2700, brace.alike = 4;
  in.braces.push_back(brace), in.sillJoints = 4, in.anchorBolts = 40, in.endsOnBeams = 20, in.endsOnThrough = 4, in.throughW = 120, in.girderKnown = true;
  for (const double scale : {10.0, 15.0, 20.0}) {
    in.paper = scale;
    int number = 1;
    for (const auto& views : {columnEndFigures(in, uses, number), memberEndFigures(in, number)})
      for (const draw::View& v : views) {
        EXPECT_EQ(v.spec.paperScale, scale);
        EXPECT_EQ(wrong(v, scale), "") << scale;
      }
    EXPECT_GT(number, 5) << scale;
  }
  in.paper = 10;
  int number = 1;
  std::string old;
  for (const draw::View& v : columnEndFigures(in, uses, number)) old += wrong(v, 15);
  EXPECT_NE(old, "");
}
