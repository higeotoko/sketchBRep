// Lane structfig1 (docs/lanes/structurecalc.md): the drawings of the 構造計算書 say what 3D, the AI's member_results and the chapters say, nothing
// of their own; every word can be read; a member that waits for an input is never 以内. SBR_STRUCTFIG_OUT: a folder the house is saved to.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>

#include "LinkHouse.h"
#include "sbr/MemberFixes.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/MemberResults.h"
#include "sbr/doc/ReportLayout.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralFigures.h"
#include "sbr/doc/StructuralReport.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructFig1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& c, json a = json::object()) {
    const json r = json::parse(api.execute(json{{"command", c}, {"args", a}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << c << r.dump().substr(0, 500);
    return r.value("result", json::object());
  }
  void house(bool everything) {
    const test::LinkCall call = [this](const std::string& c, json a) { return run(c, std::move(a)); };
    test::linkHouse(m, call, true);
    if (!everything) return;
    test::linkLoads(call);
    test::linkEverything(call);
  }
  std::map<std::string, json> members() {
    std::map<std::string, json> out;
    for (const char* group : {"beam", "column", "wall", "foundation"}) {
      const json r = run("member_results", {{"group", group}});
      for (const auto& one : r.at("members")) out[one.at("id")] = one;
    }
    return out;
  }
  static bool same(const json& a, const json& b) { return a.is_null() ? b.is_null() : b.is_number() && std::abs(a.get<double>() - b.get<double>()) < 1e-6; }
};

std::array<double, 4> boxOf(const draw::Item& t, double scale) {
  const double w = reportTextWidth(t.text, t.height) * scale, h = t.height * scale, x0 = -w * t.hAlign / 2, c = std::cos(t.angle), s = std::sin(t.angle);
  std::array<double, 4> b{1e300, 1e300, -1e300, -1e300};
  for (const double x : {x0, x0 + w})
    for (const double y : {-h / 2, h / 2}) {
      const double u = t.points.front().X() + x * c - y * s, v = t.points.front().Y() + x * s + y * c;
      b = {std::min(b[0], u), std::min(b[1], v), std::max(b[2], u), std::max(b[3], v)};
    }
  return b;
}
}  // namespace

TEST_F(StructFig1, TheDrawingsSayWhatTheMembersSay) {
  house(true);
  if (const char* out = std::getenv("SBR_STRUCTFIG_OUT")) run("save", {{"path", std::string(out) + "/link.sbr"}});
  const auto truth = members();
  const json r = run("structural_figures");
  std::set<std::string> inPlan, wallsSeen;
  std::map<std::string, double> most;
  int frames = 0;
  for (const auto& f : r.at("figures")) {
    if (f.at("kind") != "ratio_plan" && f.at("kind") != "ratio_frame") continue;
    const bool plan = f.at("kind") == "ratio_plan";
    frames += !plan;
    for (const auto& one : f.at("members")) {
      const std::string id = one.at("id");
      ASSERT_TRUE(truth.count(id)) << one.dump();
      const json& t = truth.at(id);
      if (plan) {
        inPlan.insert(id);
        EXPECT_EQ(one.at("status"), t.at("status"));
        EXPECT_TRUE(same(one.at("ratio"), t.at("ratio"))) << one.dump() << t.at("ratio");
      } else {
        if (one.at("group") == "wall" && one.at("status") != "none") wallsSeen.insert(id);
        if (one.at("ratio").is_number()) most[id] = std::max(most[id], one.at("ratio").get<double>());
        if (one.at("status") == "within") EXPECT_EQ(t.at("status"), "within") << one.dump();
      }
      // the number and the mark on the paper are the member's
      const std::string text = one.at("text"), status = one.at("status");
      if (status == "none") EXPECT_TRUE(text.empty());
      else EXPECT_EQ(text, memberStatusMark(status) + (one.at("ratio").is_number() ? reportRatioText(one.at("ratio"), status == "over") : std::string()));
    }
  }
  EXPECT_GE(frames, 8);
  // long and short together: the member's own
  for (const auto& [id, ratio] : most)
    EXPECT_NEAR(ratio, truth.at(id).at("ratio").get<double>(), 1e-6) << truth.at(id).at("name");
  for (const auto& [id, t] : truth) {
    if (t.at("group") == "beam" || t.at("group") == "column" || t.at("kind") == "sill" || t.at("kind") == "anchor_bolt") EXPECT_TRUE(inPlan.count(id)) << t.at("name") << t.at("place");
    if (t.at("group") == "wall") EXPECT_TRUE(wallsSeen.count(id)) << t.at("name");
  }

  // 基礎反力図: the 接地圧 chapter's own, and the outline is the 区画's
  const json p = run("foundation_pressure");
  int regions = 0;
  for (const auto& f : r.at("figures"))
    if (f.at("id") == "reaction/vertical")
      for (const auto& one : f.at("members"))
        for (const auto& g : p.at("regions")) {
          if (one.at("id") != "region:" + g.at("name").get<std::string>()) continue;
          ++regions;
          EXPECT_TRUE(same(one.at("ratio"), g.at("ratio")));
          EXPECT_EQ(one.at("status"), g.at("status"));
          double area = 0;
          for (const auto& loop : g.at("outline")) {
            double twice = 0;
            for (std::size_t k = 0; k < loop.size(); ++k) twice += loop[k][0].get<double>() * loop[(k + 1) % loop.size()][1].get<double>() - loop[(k + 1) % loop.size()][0].get<double>() * loop[k][1].get<double>();
            area += (&loop == &g.at("outline")[0] ? 1 : -1) * std::abs(twice) / 2e6;
          }
          EXPECT_NEAR(area, g.at("area_m2").get<double>(), 0.02);
        }
  EXPECT_EQ(regions, static_cast<int>(p.at("regions").size()));
  EXPECT_GT(regions, 0);

  // the table of the beams: the members chapter's greatest
  const json chapter = run("member_checks");
  ASSERT_FALSE(r.at("beams").at("rows").empty());
  double greatest = -1, told = -1;
  for (const auto& b : chapter.at("members"))
    if (b.at("group") == "beam")
      for (const auto& c : b.at("cases"))
        if (c.contains("bending") && c.at("bending").is_object() && c.at("bending").value("ratio", json()).is_number()) greatest = std::max(greatest, c.at("bending").at("ratio").get<double>());
  for (const auto& row : r.at("beams").at("rows"))
    if (row[4] != "―") told = std::max(told, std::stod(row[4].get<std::string>()));
  EXPECT_NEAR(told, greatest, 0.0051);

  // On the paper: no word smaller than 2.5 mm, none over another, and every number on the drawing or in its table.
  StructuralChain chain(m.document());
  const StructuralFigures all = structuralFigures(chain);
  for (const auto* list : {&all.ratio, &all.stress, &all.reaction})
    for (const auto& f : *list) {
      const FigurePaper laid = f.lay(100);
      std::vector<std::pair<std::array<double, 4>, std::string>> boxes;
      std::string paper;
      for (const auto& i : laid.sheet.items) {
        if (i.kind != draw::Item::Kind::Text) continue;
        EXPECT_GE(i.height, 2.5);
        paper += i.text + "\n";
        boxes.push_back({boxOf(i, 100), i.text});
      }
      for (std::size_t a = 0; a < boxes.size(); ++a)
        for (std::size_t b = a + 1; b < boxes.size(); ++b) {
          const auto &x = boxes[a].first, &y = boxes[b].first;
          const double over = std::min(std::min(x[2], y[2]) - std::max(x[0], y[0]), std::min(x[3], y[3]) - std::max(x[1], y[1]));
          EXPECT_LT(over, 10) << f.id << ": " << boxes[a].second << " / " << boxes[b].second;
        }
      for (const auto& row : laid.table.rows)
        for (const auto& c : row) paper += c + "\n";
      if (f.kind == "ratio_plan" || f.kind == "ratio_frame")
        for (const auto& one : f.members)
          if (one.ratio && !(f.kind == "ratio_plan" && one.group == "foundation" && one.status != "over")) EXPECT_NE(paper.find(one.text), std::string::npos) << f.id << one.name << one.place;
    }

  // The sets: the drawings alone, and in the book; the drawing sets are not touched.
  DrawingSetSpec spec;
  spec.purpose = kStructureFiguresPurpose;
  const auto set = structuralReportSet(m.document(), spec);
  ASSERT_TRUE(set) << set.error();
  EXPECT_EQ(set->purpose, kStructureFiguresPurpose);
  EXPECT_TRUE(set->notes.empty()) << set->notes.front();
  std::string words;
  for (const auto& s : set->sheets)
    for (const auto& i : s.items) words += i.text;
  EXPECT_NE(words.find("Σ反力の数値＝"), std::string::npos);
  EXPECT_NE(words.find("断面検定比図（短期荷重時）"), std::string::npos);
  // the list of the sheets tells what each one shows
  for (const auto& name : set->names) EXPECT_TRUE(name.find("検定比図（") == std::string::npos || name.find("）　") != std::string::npos) << name;
  EXPECT_TRUE(std::any_of(set->names.begin(), set->names.end(), [](const auto& n) { return n.find("暴風 X") != std::string::npos && n.find(" 通り") != std::string::npos; }));

  // 屋根の吹上げ: no two rows of the table alike
  std::set<std::string> roofs;
  const json wind = run("wind_load");
  for (const auto& row : wind.at("roof")) EXPECT_TRUE(roofs.insert(row.at("name").get<std::string>() + row.at("faces").get<std::string>() + row.at("where").get<std::string>()).second) << row.dump();
  EXPECT_GE(roofs.size(), 2u);
}

// The 応力図 of the horizontal loads: every number is a chapter's own. The walls' Q of a line come to the line's force, a column's N is the walls' part of
// the 引抜き of the joints' chapter, a beam's the greatest of its causes of that load and way.
TEST_F(StructFig1, TheHorizontalLoadsDrawingsSayWhatTheChaptersSay) {
  house(true);
  const json r = run("structural_figures", {{"kind", "stress_frame"}}), lines = run("check_wall_lines"), joints = run("column_joint_checks"), beams = run("wind_beam_checks"), posts = run("column_post_checks");
  std::map<std::string, const json*> figure;
  for (const auto& f : r.at("figures")) EXPECT_TRUE(figure.emplace(f.at("id").get<std::string>(), &f).second) << f.at("id");
  std::set<std::string> loads;
  for (const auto& [id, f] : figure) loads.insert(f->at("load").get<std::string>());
  EXPECT_EQ(loads, (std::set<std::string>{"鉛直", "地震 X", "地震 Y", "暴風 X", "暴風 Y"}));
  const auto sum = [&](const std::string& head, const std::string& storey, const std::set<std::string>& names) {
    double q = 0;
    for (const auto& [id, f] : figure)
      if (id.rfind(head, 0) == 0 && id.find("/out/") == std::string::npos)
        for (const auto& one : f->at("members"))
          for (const auto& name : names)
            if (one.at("group") == "wall" && one.at("name").get<std::string>() == "耐力壁 " + name) {
              const std::string text = one.at("text");
              EXPECT_EQ(text.rfind("Q", 0), 0u) << text << storey;
              q += std::stod(text.substr(1));
            }
    return q;
  };
  int compared = 0;
  for (const auto& s : lines.at("storeys"))
    for (const auto& d : s.at("directions"))
      for (const auto& l : d.at("lines"))
        for (const bool wind : {false, true}) {
          const json& force = l.at(wind ? "qw_by_push_kn" : "qe_by_push_kn");
          ASSERT_TRUE(force.at(0).is_number()) << l.dump();
          const std::set<std::string> names = l.at("walls").get<std::set<std::string>>();
          EXPECT_NEAR(sum(std::string("stress_frame/") + (wind ? "wind/" : "quake/") + d.at("direction").get<std::string>() + "/", s.at("name"), names), force.at(0).get<double>(), 0.006 * static_cast<double>(names.size())) << l.dump();
          ++compared;
        }
  EXPECT_GE(compared, 16);
  // the columns
  int pulls = 0;
  for (const auto& c : joints.at("columns"))
    for (const auto& k : c.at("cases")) {
      double pull = k.at("own_foot_kn");
      for (const auto& u : k.at("upper")) pull += u.at("kn").get<double>();
      if (std::abs(pull) < 0.006) continue;
      char number[32];
      std::snprintf(number, sizeof number, "%.2f", std::abs(pull));
      const std::string want = k.at("load").get<std::string>() + (pull > 0 ? "T" : "C") + number,
                        head = std::string("stress_frame/") + (k.at("storm") == json(true) ? "wind/" : "quake/") + k.at("direction").get<std::string>() + "/";
      std::string object;
      for (const auto& p : posts.at("columns"))
        if (p.at("key") == "member:" + c.at("column").get<std::string>() + "@" + std::to_string(c.at("storey").get<int>())) object = p.at("id");
      bool told = false;
      for (const auto& [id, f] : figure)
        if (id.rfind(head, 0) == 0 && id.find("/out/") == std::string::npos)
          for (const auto& one : f->at("members"))
            if (one.at("id") == object) {
              const std::string text = one.at("text");
              told = told || text.find(want) != std::string::npos;
              EXPECT_LE(std::count(text.begin(), text.end(), '.'), 2) << id << " " << text;  // one force for each way of the push: not the other load's too
            }
      EXPECT_TRUE(told) << want << " " << c.at("column");
      ++pulls;
    }
  EXPECT_GT(pulls, 10);
  // a column with no wall at it or over it: nothing, not 「？」, though the storm lifts the roof on it
  int bare = 0;
  for (const auto& p : posts.at("columns")) {
    const std::string key = p.at("key");
    if (posts.at("member_forces").at(key).at("w").at("walls_kn") != json(0.0)) continue;
    ++bare;
    for (const auto& [id, f] : figure)
      if (id.rfind("stress_frame/wind/", 0) == 0 && id.find("/out/") == std::string::npos)
        for (const auto& one : f->at("members"))
          if (one.at("id") == p.at("id")) EXPECT_NE(one.at("text"), "？") << id << " " << key;
  }
  EXPECT_GT(bare, 0);
  // the beams' N: what is drawn is a cause's own, and a cause's own is no greater than the row's
  int axial = 0;
  for (const auto& row : beams.at("axial")) {
    std::set<std::string> own;
    for (const auto& one : row.at("forces")) {
      if (!one.at("n_kn").is_number()) continue;
      EXPECT_LE(one.at("n_kn").get<double>(), row.at("n_kn").get<double>() + 1e-9);
      char number[32];
      std::snprintf(number, sizeof number, "N%.2f", one.at("n_kn").get<double>());
      own.insert(number);
    }
    for (const auto& [id, f] : figure)
      if (f->at("load") != "鉛直")
        for (const auto& one : f->at("members"))
          if (const std::string text = one.at("text"); one.at("id") == row.at("id") && text.find('N') != std::string::npos) {
            EXPECT_TRUE(own.count(text.substr(text.find('N')))) << text << row.at("forces").dump();
            ++axial;
          }
  }
  EXPECT_GT(axial, 0);
}

// Lane structfig1: at any scale no word lies on a line or on another word; what finds no room is in the table.
TEST_F(StructFig1, NoWordLiesOnALineOrAnother) {
  house(true);
  StructuralChain chain(m.document());
  const StructuralFigures all = structuralFigures(chain);
  int figures = 0;
  for (const auto* set : {&all.ratio, &all.stress, &all.reaction})
    for (const auto& f : *set)
      for (const double scale : {50.0, 100.0, 150.0, 200.0}) {
        const FigurePaper paper = f.lay(scale);
        ++figures;
        for (const auto& one : draw::checkSheet(paper.sheet))
          if (one.kind == "text_on_text" || one.kind == "line_through_text") ADD_FAILURE() << f.id << " 1/" << scale << " " << one.kind << " " << one.text << " | " << one.other;
      }
  EXPECT_GT(figures, 20);
}

TEST_F(StructFig1, NothingIsWithinWhileAnInputIsMissing) {
  house(false);
  const json r = run("structural_figures");
  // no force of the horizontal loads yet: no drawing of them, and told so
  for (const auto& f : r.at("figures")) EXPECT_TRUE(f.at("kind") != "stress_frame" || f.at("load") == "鉛直") << f.at("id");
  EXPECT_NE(r.at("notes").dump().find("水平荷重時の応力図が未評価の通り"), std::string::npos);
  int open = 0;
  for (const auto& f : r.at("figures"))
    for (const auto& one : f.at("members")) {
      EXPECT_NE(one.at("status"), "within") << f.at("id") << one.dump();
      open += one.at("status") == "not_evaluated";
    }
  EXPECT_GT(open, 0);
  const json brief = run("structural_figures", {{"kind", "ratio_plan"}, {"brief", true}});
  ASSERT_FALSE(brief.at("figures").empty());
  for (const auto& f : brief.at("figures")) EXPECT_TRUE(f.at("kind") == "ratio_plan" && !f.contains("members"));
  EXPECT_TRUE(validDrawingSetPurpose(kStructureFiguresPurpose));
}

// A column at the far end of a beam that carries its load past the near one: N is a pull. No ratio of 圧縮 in any of the answers, the 引抜き's
// chapters have the pull in their T though no wall is at the column, and what nobody looks at (the pull that is always there) keeps it 未評価.
TEST_F(StructFig1, AColumnThatIsLiftedHasNoCompressionRatioAnywhere) {
  house(true);
  double sill = 0, beam = 0;
  for (const auto& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end()) continue;
    const auto box = m.document().worldBounds(o);
    if (box.IsVoid()) continue;
    if (kind->second == "sill") sill = std::max(sill, box.CornerMax().Z());
    if (kind->second == "rim_beam") beam = beam > 0 ? std::min(beam, box.CornerMax().Z()) : box.CornerMax().Z();
  }
  ASSERT_GT(beam, sill + 2000);
  const auto member = [&](const char* role, std::array<double, 3> a, std::array<double, 3> b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = gp_Pnt(a[0], a[1], a[2]), s.end = gp_Pnt(b[0], b[1], b[2]);
    s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (a[2] == b[2]) s.up = gp::DZ(), s.anchor.up = 1;
    const auto made = m.createMember(s);
    EXPECT_TRUE(made) << (made ? "" : made.error());
    return made ? *made : std::string();
  };
  const double y = 9000;
  member("sill", {0, y, sill}, {3600, y, sill}, 105, 105);
  member("rim_beam", {0, y, beam}, {3600, y, beam}, 120, 240);
  member("column", {2700, y, sill}, {2700, y, beam - 240}, 105, 105);
  const auto lifted = member("column", {3540, y, sill}, {3540, y, beam - 240}, 105, 105);
  for (const auto& o : m.document().objects())  // of the frame's 1st storey: the 引抜き is worked for the frame's columns only
    if (const auto key = o.attributes.find("frame_key"); key != o.attributes.end() && key->second.rfind("column/", 0) == 0 && key->second.size() > 2 && key->second.substr(key->second.size() - 2) == "/1") {
      const std::string tag = o.layer;
      run("set_tag", {{"id", lifted}, {"tag", tag}});
      break;
    }
  run("set_attribute", {{"ids", json::array({lifted})}, {"key", "frame_key"}, {"value", "column/90/90/1"}});
  run("create_wall", {{"points", json::array({{0, y}, {2000, y}})}, {"type", "exterior_lath_mortar"}, {"height", 2600}, {"base", beam}});

  const auto of = [&](const json& all, const char* key) {
    for (const auto& c : all.at("columns"))
      if (const auto told = c.at(key).get<std::string>(); told == lifted || told.find("column/90/90/1") != std::string::npos) return c;
    ADD_FAILURE() << key << all.at("columns").dump().substr(0, 300);
    return json();
  };
  const json post = of(run("column_post_checks"), "id");
  const double kn = post.at("axial").at("gp_kn");
  ASSERT_LT(kn, -0.5) << post.dump();
  for (const auto& k : post.at("cases")) EXPECT_TRUE(k.at("ratio").is_null() || k.at("ratio").get<double>() >= 0) << k.dump();
  // the 引抜き: T is the pull, at the 柱脚, the 土台 and the bolts
  const json joint = of(run("column_joint_checks"), "column");
  EXPECT_NEAR(joint.at("nw_kn").get<double>(), post.at("axial").at("g_kn").get<double>() + std::min(0.0, post.at("axial").at("p_kn").get<double>()), 0.002);
  EXPECT_LT(joint.at("nw_kn").get<double>(), -0.5);
  EXPECT_NEAR(joint.at("ends").at("foot").at("pull_kn").get<double>(), -joint.at("nw_kn").get<double>(), 0.002);
  const json sills = of(run("sill_checks"), "key");
  EXPECT_NE(sills.at("status"), "not_needed") << sills.dump();
  EXPECT_NEAR(sills.at("pull_kn").get<double>(), -joint.at("nw_kn").get<double>(), 0.002);
  // the pull with no push on the walls: the same force as the column's own check has
  for (const auto& k : post.at("cases"))
    if (k.at("case") == "long_always") EXPECT_EQ(sills.at("vertical").at(0).at("lift_kn"), k.at("lift_kn")) << sills.dump();
  // 3D's and the AI's list, and the drawing
  const json one = members().at(lifted);
  EXPECT_NE(one.at("status"), "within");
  bool told = false;
  for (const auto& f : one.at("findings")) {
    EXPECT_TRUE(!f.contains("ratio") || f.at("ratio").is_null() || f.at("ratio").get<double>() >= 0) << f.dump();
    told = told || f.at("what") == "引張り（圧縮の検定は無し）";
  }
  EXPECT_TRUE(told) << one.dump();
  EXPECT_NE(one.at("missing").dump().find("引き上げる"), std::string::npos) << one.at("missing");
  bool drawn = false;
  const json figures = run("structural_figures");
  for (const auto& f : figures.at("figures"))
    for (const auto& w : f.at("members"))
      if (w.at("id") == lifted) {
        EXPECT_EQ(w.at("text").dump().find("-0"), std::string::npos) << w.dump();
        if (f.at("kind") == "stress_frame") drawn = drawn || w.at("text").get<std::string>().find("T") != std::string::npos;
      }
  EXPECT_TRUE(drawn);
  // the book
  DrawingSetSpec spec;
  spec.purpose = "structure";
  const auto set = structuralReportSet(m.document(), spec);
  ASSERT_TRUE(set) << set.error();
  std::string words;
  for (const auto& s : set->sheets)
    for (const auto& i : s.items) words += i.text;
  EXPECT_NE(words.find("引張り（圧縮の検定は無し）"), std::string::npos);
  EXPECT_NE(words.find("柱頭・柱脚を引き上げる力"), std::string::npos);

  // the 金物's long-term capacity: nobody's until the person gives it, with its source
  const auto refused = [&](const json& row) {
    return !json::parse(api.execute(json{{"command", "set_column_joint_check"}, {"args", {{"capacity", {{"(に)", row}}}}}}.dump())).value("ok", true);
  };
  const auto ends = [&] { return json(of(run("column_joint_checks"), "column").at("ends")); };
  const auto always = [](const json& list, const char* id) {
    for (const auto& v : list)
      if (v.at(id) == "long_always") return v;
    ADD_FAILURE() << list.dump();
    return json();
  };
  for (const char* end : {"head", "foot"}) {  // the frame's 金物 at its two ends, which the marks go to
    const auto plate = run("create_box", {{"origin", {3500, y + 200, sill}}, {"width", 50}, {"depth", 5}, {"height", 50}}).at("id").get<std::string>();
    run("set_attribute", {{"ids", json::array({plate})}, {"key", "kind"}, {"value", "column_connection"}});
    run("set_attribute", {{"ids", json::array({plate})}, {"key", "frame_key"}, {"value", std::string("column/90/90/") + end}});
  }
  const json bare = ends();
  json items = json::array();
  for (const char* end : {"head", "foot"}) {
    ASSERT_TRUE(bare.at(end).contains("key")) << bare.dump();
    EXPECT_EQ(always(bare.at(end).at("vertical"), "id").at("status"), "not_evaluated");
    items.push_back({{"key", bare.at(end).at("key")}, {"mark", "(に)"}});
  }
  run("set_column_joints", {{"items", items}});
  EXPECT_TRUE(refused({{"ta_kn", 80}, {"ta_long_kn", 60}}));                        // no source
  EXPECT_TRUE(refused({{"ta_kn", 50}, {"ta_long_kn", 60}, {"source", "計算テスト"}}));  // the long term over the short one
  const auto give = [&](json row) {
    row["source"] = "計算テスト";
    run("set_column_joint_check", {{"capacity", {{"(に)", row}}}});
  };
  give({{"ta_kn", 80}});  // the short-term one alone says nothing of it
  json foot = ends().at("foot");
  EXPECT_EQ(foot.at("status"), "not_evaluated");
  EXPECT_NE(always(foot.at("vertical"), "id").at("missing").dump().find("長期の許容引張耐力"), std::string::npos) << foot.dump();
  EXPECT_NE(always(of(run("column_post_checks"), "id").at("cases"), "case").at("missing").dump().find("ta_long_kn"), std::string::npos);
  give({{"ta_kn", 80}, {"ta_long_kn", 60}});
  const json held = ends();
  for (const char* end : {"head", "foot"})
    for (const auto& v : held.at(end).at("vertical")) {
      EXPECT_EQ(v.at("status"), "within") << v.dump();
      EXPECT_NEAR(v.at("ratio").get<double>(), v.at("pull_kn").get<double>() / 60, 1e-9);
    }
  const json timber = always(of(run("column_post_checks"), "id").at("cases"), "case");
  EXPECT_EQ(timber.at("lift_kn"), always(held.at("foot").at("vertical"), "id").at("pull_kn"));
  EXPECT_EQ(timber.at("missing").dump().find("ta_long_kn"), std::string::npos) << timber.dump();
  if (const char* out = std::getenv("SBR_STRUCTFIG_OUT")) run("save", {{"path", std::string(out) + "/lifted.sbr"}});
  // less than the pull: over in the long term; in a snow not known between the two capacities
  give({{"ta_kn", 80}, {"ta_long_kn", 0.1}});
  foot = ends().at("foot");
  EXPECT_EQ(foot.at("status"), "over");
  for (const auto& v : foot.at("vertical")) EXPECT_EQ(v.at("status"), v.at("id") == "long_always" ? "over" : "not_evaluated") << v.dump();
  EXPECT_EQ(members().at(lifted).at("status"), "over");
}

// ---- docs/406 その 41: the owner's answers of 2026-12-31 (docs/lanes/structurecalc.md §11)
namespace {
json turning(const json& pressure, const char* direction, const char* cause) {
  for (const auto& o : pressure.at("overturning"))
    if (o.at("direction") == direction && o.at("cause") == cause) return o;
  ADD_FAILURE() << direction << cause;
  return json();
}
double numberOf(const json& j, const char* key) { return j.contains(key) && j.at(key).is_number() ? j.at(key).get<double>() : std::nan(""); }
}  // namespace

// (a) What the walls weigh over their windows holds nothing down; what presses keeps the whole wall.
TEST_F(StructFig1, AWindowsWallIsTakenOffOnlyWhereItsWeightHoldsDown) {
  house(true);
  const auto posts = [&] {
    std::map<std::string, json> out;
    const json all = run("column_post_checks");
    for (const auto& c : all.at("columns")) out[c.at("id")] = c;
    return out;
  };
  const auto joints = [&] {
    std::map<std::string, double> out;
    const json all = run("column_joint_checks");
    for (const auto& c : all.at("columns"))
      if (c.at("nw_kn").is_number()) out[c.at("column")] = c.at("nw_kn");
    return out;
  };
  const auto before = posts();
  const auto heldBefore = joints();
  const json was = run("foundation_pressure");
  std::string south;
  double base = 1e9;
  for (const auto& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall") continue;
    const auto box = m.document().worldBounds(o);
    if (box.IsVoid() || box.CornerMin().Y() > 0 || box.CornerMax().Y() > 910 || box.CornerMin().Z() > base) continue;
    south = o.id, base = box.CornerMin().Z();
  }
  ASSERT_FALSE(south.empty());
  run("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {4 * 910.0, 0, base + 1500}}, {"width", 1650}, {"height", 1100}, {"sill", 950}});
  const auto after = posts();
  const auto heldAfter = joints();
  int lighter = 0;
  for (const auto& [id, c] : after) {
    ASSERT_TRUE(before.count(id));
    EXPECT_NEAR(numberOf(c.at("axial"), "gp_kn"), numberOf(before.at(id).at("axial"), "gp_kn"), 1e-6) << id;  // the press is as it was
    const double open = numberOf(c.at("axial"), "open_kn");
    if (open < 0.01) continue;
    ++lighter;
    if (heldBefore.count(id) && heldAfter.count(id)) EXPECT_NEAR(heldAfter.at(id), heldBefore.at(id) - open, 0.02) << id;
  }
  EXPECT_GE(lighter, 1);
  const json now = run("foundation_pressure");
  EXPECT_NEAR(numberOf(now.at("whole"), "total_kn"), numberOf(was.at("whole"), "total_kn"), 1e-6);
  EXPECT_NEAR(numberOf(now.at("whole"), "openings_m2"), 1.65 * 1.1, 0.01);
  EXPECT_GT(numberOf(now.at("whole"), "openings_kn"), 0.5);
  for (const char* cause : {"earthquake", "wind"})
    for (const char* axis : {"X", "Y"}) {
      EXPECT_GE(numberOf(turning(now, axis, cause), "pressure_kn_m2"), numberOf(turning(was, axis, cause), "pressure_kn_m2") - 1e-9);
      EXPECT_GE(numberOf(turning(now, axis, cause), "eccentricity_most_m"), numberOf(turning(was, axis, cause), "eccentricity_most_m") - 1e-9);
    }
}

// (c) The wind on the 1st storey's lower half turns the building over too: 風圧力's own force, about the bottom of the foundation.
TEST_F(StructFig1, TheWindOnTheLowerHalfTurnsTheBuildingToo) {
  house(true);
  const json r = run("foundation_pressure"), wind = run("wind_load");
  for (const char* axis : {"X", "Y"}) {
    const json o = turning(r, axis, "wind");
    double most = 0, sum = 0;
    for (const auto& s : wind.at("sides"))
      if (s.at("wind").get<std::string>().back() == axis[0]) most = std::max(most, s.at("to_foundation").at("force_kn").get<double>());
    ASSERT_GT(most, 1);
    EXPECT_NEAR(numberOf(o, "low_kn"), most, 0.01);
    for (std::size_t i = 0; i < o.at("forces").size(); ++i) sum += o.at("forces")[i].at("q_kn").get<double>() * r.at("storeys")[i].at("arm_m").get<double>();
    // its arm: over the ground (it is under half the 1st storey), and the foundation's depth under it
    const double arm = (o.at("moment_knm").get<double>() - sum) / most, depth = r.at("whole").at("depth_m");
    EXPECT_GT(arm, depth) << axis;
    EXPECT_LT(arm, depth + 2.2) << axis;
  }
  const double moment = numberOf(turning(r, "X", "wind"), "moment_knm");
  run("set_foundation_pressure", {{"wind_low_x", {{"kn", 0}, {"source", "計算テスト"}}}});
  EXPECT_LT(numberOf(turning(run("foundation_pressure"), "X", "wind"), "moment_knm"), moment - 1);
}

// (e) With no lift of the roof known, whether the wind turns it over is 未評価, and what is wanting is said.
TEST_F(StructFig1, TheWindsTurningWaitsForTheRoofsLift) {
  house(true);
  ASSERT_TRUE(turning(run("foundation_pressure"), "X", "wind").at("pressure_kn_m2").is_number());
  std::vector<std::string> roofs;
  for (const auto& o : m.document().objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "roof") roofs.push_back(o.id);
  ASSERT_FALSE(roofs.empty());
  json storeys = json::object();
  const json before = run("foundation_pressure");
  for (std::size_t i = 0; i < before.at("storeys").size(); ++i)
    storeys[before.at("storeys")[i].at("name").get<std::string>()] = {{"q_earthquake_kn", 30}, {"q_wind_x_kn", 20}, {"q_wind_y_kn", 20}, {"source", "計算テスト"}};
  run("set_foundation_pressure", {{"storeys", storeys}, {"wind_low_x", {{"kn", 5}, {"source", "計算テスト"}}}, {"wind_low_y", {{"kn", 5}, {"source", "計算テスト"}}}});
  run("delete", {{"ids", roofs}});
  json r = run("foundation_pressure");
  for (const char* axis : {"X", "Y"}) EXPECT_EQ(turning(r, axis, "wind").at("status"), "not_evaluated") << axis;
  EXPECT_NE(r.at("missing").dump().find("屋根の風の吹上げ"), std::string::npos) << r.at("missing");
  run("set_foundation_pressure", {{"wind_lift", {{"kn", 12}, {"source", "計算テスト"}}}});
  r = run("foundation_pressure");
  EXPECT_EQ(r.at("missing").dump().find("屋根の風の吹上げ"), std::string::npos) << r.at("missing");
}

// (d) The wind that presses the roof is in the columns' storm, and in no other.
TEST_F(StructFig1, TheRoofsPressIsInTheColumnsStorm) {
  house(true);
  const json r = run("column_post_checks");
  const double q = run("wind_load").at("q_n_m2");
  int pressed = 0;
  for (const auto& c : r.at("columns")) {
    const json& most = c.at("axial").at("press_cf_m2");
    ASSERT_TRUE(most.is_array());
    double cf = 0;
    for (const auto& v : most) cf = std::max(cf, v.get<double>());
    if (cf < 0.05) continue;
    double w = std::nan(""), longs = std::nan("");
    for (const auto& k : c.at("cases")) {
      const std::string text = k.at("text");
      if (k.at("case") == "long_always") EXPECT_EQ(text.find("屋根を押す風"), std::string::npos);
      if (k.at("case") == "wind" || k.at("case") == "short_wind") {
        w = numberOf(k, "n_kn");
        if (w > 0) EXPECT_NE(text.find("屋根を押す風"), std::string::npos) << text;
      }
      if (k.at("case") == "long_always") longs = numberOf(k, "n_kn");
    }
    if (std::isnan(w) || std::isnan(longs) || longs < 0) continue;
    ++pressed;
    EXPECT_GE(w, longs + cf * q / 1000 - 0.01) << c.at("name");
  }
  EXPECT_GE(pressed, 4);
}

// What holds a foundation beam that is over is one press away: thicker bars, a crossing beam, a deeper section; each in the foundation itself.
TEST_F(StructFig1, AFoundationBeamThatIsOverHasItsProposals) {
  house(true);
  EXPECT_NE(run("foundation_beam_checks").at("status"), "over");
  std::string plan;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("foundation_plan")) plan = o.id;
  const json thin = {{"bar", "D13"}, {"count", 2}};
  run("generate_foundation", {{"replace", plan}, {"inputs", {{"rebar", {{"top", thin}, {"bottom", thin}}}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const json r = run("foundation_beam_checks");
  ASSERT_EQ(r.at("status"), "over") << r.at("premise");
  std::string id;
  double was = 0;
  const json members = run("member_results", {{"group", "foundation"}});
  for (const auto& one : members.at("members"))
    if (one.at("kind") == "foundation_beam") id = one.at("id"), was = one.at("ratio");
  ASSERT_GT(was, 1);
  const json fixes = construction::memberFixes(m, id, 5, {});
  std::set<std::string> kinds;
  for (const auto& p : fixes.at("proposals")) {
    kinds.insert(p.at("kind").get<std::string>());
    EXPECT_LE(p.at("effect").at("ratio_after").get<double>(), 1) << p.at("title");
  }
  for (const char* kind : {"foundation_bars", "foundation_crossing", "foundation_depth"}) EXPECT_TRUE(kinds.count(kind)) << kind << fixes.at("not_proposed").dump();
  for (const auto& p : fixes.at("proposals")) {
    construction::putMemberFix(m, p);
    const json after = run("foundation_beam_checks");
    for (const auto& b : after.at("beams"))
      for (const auto& c : b.at("checks")) EXPECT_FALSE(c.at("ratio").is_number() && c.at("ratio").get<double>() > 1) << p.at("title") << b.at("name") << c.dump();
    run("undo");
    EXPECT_EQ(run("foundation_beam_checks").at("status"), "over");
  }
}

// The outline's timbers stand some mm beside their lines (their outer faces set to the columns'): loads, supports, spans, ratios and the
// names of places are those of the same house with the timbers on the lines.
TEST_F(StructFig1, TheOutlinesTimbersBesideTheirLinesAreWorkedOutOnThem) {
  house(true);
  const auto all = [&] {
    std::multiset<std::string> out;
    const auto place = [](const json& one) {  // (a 土台's ends are where it is cut: at the crossing timber's face, which did move)
      const std::string p = one.at("place");
      return one.at("name") == "土台" ? p.substr(0, p.find(" 通り")) : p;
    };
    for (const auto& [id, one] : members()) out.insert(one.at("group").get<std::string>() + "|" + one.at("name").get<std::string>() + "|" + place(one) + "|" + one.at("status").get<std::string>() + "|" + one.at("says").get<std::string>());
    return out;
  };
  const auto lowest = [&] {
    double y = 1e9;
    for (const auto& o : m.document().objects())
      if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "sill") y = std::min(y, m.document().worldBounds(o).CornerMin().Y());
    return y;
  };
  // Both made again the same way, so that only where the outline's timbers stand differs.
  const auto set = [&](const char* where) {
    std::string frame;
    for (const auto& o : m.document().objects())
      if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "sill") frame = m.document().find(o.parent)->parent;  // (its stage's)
    run("generate_frame", {{"replace", frame}, {"inputs", {{"outer_beams", where}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    std::string plan;  // (it is made from the sills: it says itself that it has to follow them)
    for (const auto& o : m.document().objects())
      if (o.attributes.count("foundation_plan")) plan = o.id;
    run("generate_foundation", {{"replace", plan}, {"preview", false}, {"expected_revision", m.history().revision()}});
  };
  set("column_face");
  const auto beside = all();
  const double at = lowest();
  set("centre");
  ASSERT_NEAR(at - lowest(), 7.5, 0.1);
  const auto on = all();
  EXPECT_GT(on.size(), 60U);
  for (const auto& l : beside) EXPECT_EQ(on.count(l), beside.count(l)) << l;
  for (const auto& l : on) EXPECT_EQ(on.count(l), beside.count(l)) << "on the lines: " << l;
  EXPECT_EQ(on.size(), beside.size());
}

// 通し柱 and timbers set to the columns' faces are drawn on their lines: no 「X1+8」, no 902 between two lines 910 apart.
TEST_F(StructFig1, TheFiguresOfAHouseSetToTheColumnsFacesAreOnItsLines) {
  house(true);
  std::string frame;
  for (const auto& o : m.document().objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "sill") frame = m.document().find(o.parent)->parent;
  run("generate_frame", {{"replace", frame}, {"inputs", {{"outer_beams", "column_face"}, {"sections", {{"rafter", "TIMBER-45x105"}, {"through_column", "TIMBER-120x120"}}}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  int beside = 0;
  for (const auto& o : m.document().objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "through_column") beside += o.attributes.count("member_anchor_side");
  ASSERT_GT(beside, 0);
  StructuralChain chain(m.document());
  const StructuralFigures all = structuralFigures(chain);
  const std::regex off("[XY][0-9.]+(\\+|−|-)[0-9]+|90[1-9]|91[1-9]|181[0-9]|182[1-9]");
  int words = 0;
  for (const auto* list : {&all.ratio, &all.stress, &all.reaction})
    for (const auto& f : *list) {
      const FigurePaper laid = f.lay(100);
      for (const auto& i : laid.sheet.items) {
        if (i.kind != draw::Item::Kind::Text) continue;
        ++words;
        EXPECT_FALSE(std::regex_match(i.text, off)) << f.id << ": " << i.text;
      }
    }
  EXPECT_GT(words, 200);
}

// One 準耐力壁等 whose end is at no column: the columns on both sides of that end wait, with the reason and what to do; no other member does.
TEST_F(StructFig1, AWallsLooseEndStopsOnlyTheColumnsItReaches) {
  house(true);
  const auto before = members();
  std::vector<double> line;  // the 1st storey's columns on Y 0
  for (const char* list : {"columns", "others"})
    for (const auto& c : run("column_n_values").value(list, json::array()))
      if (c.at("floor_id") == "1" && std::abs(c.at("at")[1].get<double>()) < 1) line.push_back(c.at("at")[0]);
  std::sort(line.begin(), line.end());
  line.erase(std::unique(line.begin(), line.end(), [](double a, double b) { return std::abs(a - b) < 1; }), line.end());
  ASSERT_GE(line.size(), 4U);
  const double from = line[1], end = (line[2] + line[3]) / 2;
  json inputs = json::parse(m.document().settings().wallCalculation);
  inputs["walls"].push_back({{"id", "loose"}, {"floor", "1"}, {"direction", "X"}, {"spec", "plywood_n50_150"}, {"start", {from, 0}}, {"end", {end, 0}}, {"height_mm", 2944}, {"verified", true},
                             {"semi", {{"clear_height_mm", 2944}, {"layers", {{{"material", "board"}, {"table2_item", "12"}, {"base_ratio", 0.9}, {"base_source", test::kLinkSource}, {"faces", 1}, {"heights_mm", {2400}}}}}}}});
  run("set_wall_calculation", {{"inputs", inputs}});
  const auto after = members();
  std::set<std::string> open;
  for (const auto& [id, one] : after) {
    if (one.at("status") != "not_evaluated" || !before.count(id) || before.at(id).at("status") == "not_evaluated") continue;
    if (one.at("group") != "column") continue;  // (what is under them: the foundation there)
    open.insert(one.at("place").get<std::string>());
    EXPECT_NE(one.at("missing").dump().find("端（X"), std::string::npos) << one.at("missing");
    EXPECT_NE(one.at("missing").dump().find("柱を立てます"), std::string::npos) << one.at("missing");
  }
  EXPECT_GE(open.size(), 1U);
  EXPECT_LE(open.size(), 2U) << json(open).dump();
  const auto placed = [](double x) {
    char text[64];
    std::snprintf(text, sizeof text, "%.0f・Y 0", x);
    return std::string(text);
  };
  for (const auto& p : open) EXPECT_TRUE(p.find(placed(line[2])) != std::string::npos || p.find(placed(line[3])) != std::string::npos) << p;
}

// A column beside an opening has its own joints' keys: a mark can be given to it, and is read back.
TEST_F(StructFig1, AColumnBesideAnOpeningTakesItsJoints) {
  house(false);
  Modeler& model = m;
  EXPECT_TRUE(model.setColumnJoints({{"opening/3/post/0/foot", "(ろ)"}, {"opening/3/post/0/head", "(ろ)"}}));
  EXPECT_FALSE(model.setColumnJoints({{"opening/3/foot", "(ろ)"}}));
  EXPECT_FALSE(model.setColumnJoints({{"opening/3/post/0", "(ろ)"}}));
  const auto given = Modeler::columnJointsOf(model.document());
  EXPECT_EQ(given.at("opening/3/post/0/foot"), "(ろ)");
}
