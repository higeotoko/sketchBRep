// Lane look1 (docs/lanes/look1.md): the sheets read as a drafter writes them (SumiCAD との比べ §3-7), as rules for any house:
// - a sheet's notes, two or more, are numbered 注1, 注2 ..., the lines a note wraps to standing in from its number (a
//   hanging indent), each wrapped at a break between words; every note is still there, word for word; a single note as
//   before;
// - a member's or a point's words are put where their leader crosses no leader already drawn, when such a place is found
//   by the same searches as before; two whose leaders still cross have their places swapped when that uncrosses them
//   (引出線どうしを交差させない).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Look1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // A house 5,460 x 3,640 on a grid of 910.
  void smallHouse() {
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910, 910, 910}}, {"y_spacings", {910, 910, 910, 910}}});
    ok("create_wall", {{"points", json::array({{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}})}, {"thickness", 120}, {"height", 2700}});
  }
  // A 2-storey house of 6 x 4 bays with a gable roof, its frame and its 布基礎 (as test_structdraw's).
  void framedHouse() {
    constexpr double M = 910, FL1 = 600, FL2 = 3500, PLATE = 6200;
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                       {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                       {"base", FL2}, {"height", PLATE - FL2}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", PLATE},
                       {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    json args = {{"from_walls", true}};
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    const json made = ok("generate_frame", args);
    ok("generate_foundation", {{"inputs", {{"frame", made.value("frame", std::string())}}}, {"preview", false},
                               {"expected_revision", m.history().revision()}});
  }
  static std::vector<std::string> texts(const draw::Sheet& sheet) {
    std::vector<std::string> out;
    for (const draw::Item& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::Text) out.push_back(i.text);
    return out;
  }
  // Leaders (the words' pen's lines) crossing each other away from their ends (a shoulder and its slant share an end).
  static int leaderCrossings(const draw::Sheet& sheet) {
    const double s = sheet.scale > 0 ? sheet.scale : 1.0;
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> leaders;
    for (const draw::Item& i : sheet.items)
      if (i.pen == draw::Pen::Text && i.kind == draw::Item::Kind::Line && i.points.size() == 2 && i.points[0].Distance(i.points[1]) > 1e-6)
        leaders.push_back({i.points[0], i.points[1]});
    const auto orient = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c) {
      return (b.X() - a.X()) * (c.Y() - a.Y()) - (b.Y() - a.Y()) * (c.X() - a.X());
    };
    int n = 0;
    for (std::size_t a = 0; a < leaders.size(); ++a)
      for (std::size_t b = a + 1; b < leaders.size(); ++b) {
        const auto& [p, q] = leaders[a];
        const auto& [u, v] = leaders[b];
        if (!(orient(p, q, u) * orient(p, q, v) < 0 && orient(u, v, p) * orient(u, v, q) < 0)) continue;
        // where they cross, away from every end (0.5 mm on the paper)
        const double t = orient(u, v, p) / (orient(u, v, p) - orient(u, v, q));
        const gp_Pnt2d x(p.X() + (q.X() - p.X()) * t, p.Y() + (q.Y() - p.Y()) * t);
        if (std::min({x.Distance(p), x.Distance(q), x.Distance(u), x.Distance(v)}) < 0.5 * s) continue;
        ++n;
        if (std::getenv("LOOK1_DEBUG")) {  // the words nearest each leader's ends
          const auto nearest = [&](const gp_Pnt2d& at) {
            std::string best;
            double d = 1e300;
            for (const draw::Item& i : sheet.items)
              if (i.kind == draw::Item::Kind::Text && !i.points.empty() && i.points[0].Distance(at) < d) d = i.points[0].Distance(at), best = i.text;
            return best + "@" + std::to_string(d / s);
          };
          std::printf("CROSS [%s | %s] x [%s | %s] lens %.1f %.1f\n", nearest(p).c_str(), nearest(q).c_str(), nearest(u).c_str(),
                      nearest(v).c_str(), p.Distance(q) / s, u.Distance(v) / s);
        }
      }
    return n;
  }
};
}  // namespace

TEST_F(Look1, NotesAreNumberedWithAHangingIndent) {
  smallHouse();
  draw::ViewSpec spec = draw::planView(1100);
  spec.title = "1FL 平面図";
  auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  const std::string longNote =
      "延焼ラインは登録した基準線からの範囲で、例外と防火設備は別途照合します。開口部の防火設備の仕様は建具表に、外壁と軒裏の構造は"
      "立面図に書いています。外壁の仕上げと下地の構成は矩計図に、軒の出と勾配は断面図に、塀と擁壁の高さは配置図に書いて"
      "います。";
  draw::View noted = *view;
  noted.calculationNotes = {"室名だけを書いた室：トイレ・物入", longNote, "寸法は壁芯"};
  draw::SheetSpec sheetSpec;
  sheetSpec.scale = 100;
  sheetSpec.paper = "A3";
  const auto sheet = draw::layoutSheet(noted, sheetSpec);
  ASSERT_TRUE(sheet) << sheet.error();
  const auto words = texts(*sheet);
  const auto starts = [&](const std::string& head) {
    return std::count_if(words.begin(), words.end(), [&](const std::string& w) { return w.rfind(head, 0) == 0; });
  };
  EXPECT_EQ(starts("注1　室名だけを書いた室"), 1);
  EXPECT_EQ(starts("注2　延焼ライン"), 1);
  EXPECT_EQ(starts("注3　寸法は壁芯"), 1);
  // the long note wraps: its next line stands in from 「注2　」 (as wide: 注, a figure, the space)
  EXPECT_GE(starts("　 　"), 1) << "the hanging indent";
  // every word of the notes is still on the sheet (the lines put back together)
  std::string all;
  for (const std::string& w : words) {
    std::string line = w;
    if (line.rfind("　 　", 0) == 0) line = line.substr(std::string("　 　").size());
    all += line;
  }
  for (const std::string& part : {std::string("例外と防火設備は別途照合します。"), std::string("立面図に書いています。")})
    EXPECT_NE(all.find(part), std::string::npos) << part;
  // A single note: as before, no heading or number.
  draw::View one = *view;
  one.calculationNotes = {"寸法は壁芯"};
  const auto single = draw::layoutSheet(one, sheetSpec);
  ASSERT_TRUE(single) << single.error();
  const auto oneWords = texts(*single);
  EXPECT_EQ(std::count_if(oneWords.begin(), oneWords.end(), [](const std::string& w) { return w.rfind("注1", 0) == 0; }), 0);
  EXPECT_EQ(std::count(oneWords.begin(), oneWords.end(), std::string("寸法は壁芯")), 1);
}

TEST_F(Look1, MemberLeadersCrossNoOtherLeader) {
  framedHouse();
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set.ok()) << (set.ok() ? "" : set.error());
  int sheets = 0, crossings = 0;
  std::string where;
  for (std::size_t k = 0; k < set->sheets.size(); ++k) {
    const std::string& name = set->names[k];
    if (name.find("伏図") == std::string::npos && name.find("軸組図") == std::string::npos) continue;
    ++sheets;
    const int n = leaderCrossings(set->sheets[k]);
    crossings += n;
    if (n) where += name + " " + std::to_string(n) + "; ";
  }
  EXPECT_GE(sheets, 4);
  // One pair is left on this house: 「KG01 240」 and 「HU01」, too unlike in width for either to take the other's place clear
  // of the lines there (the rule swaps only then). Before this lane the framing plans and 軸組図 had 6 crossings (§4 of
  // the record).
  EXPECT_LE(crossings, 1) << where;
}
