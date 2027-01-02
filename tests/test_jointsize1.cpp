// Lane jointsize1 (docs/lanes/jointsize1.md): the splices of the sills and beams one by one: another size where it is given for one place alone,
// the beams' figure with the member's own section, and the same names, sizes and counts on the plans, the figures and the table.
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <regex>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StandardSpecs.h"
#include "sbr/doc/WoodJointPlaces.h"
#include "sbr/doc/WoodJoints.h"

using namespace sbr;
using json = nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
struct JointSize1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json frame;
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::string refused(const json& args) {
    const std::string before = m.document().settings().projectOutline;
    const json r = json::parse(api.execute(json{{"command", "set_wood_joint_places"}, {"args", args}}.dump()));
    EXPECT_FALSE(r.value("ok", true)) << r.dump().substr(0, 400);
    EXPECT_EQ(m.document().settings().projectOutline, before);
    return r.dump();
  }
  // Two storeys, 12 bays long: sills, 胴差, 桁 longer than the stock.
  void house(json more = json::object()) {
    json in = {{"x_bays", 12}, {"y_bays", 6}, {"storeys", 2}};
    in.update(more);
    frame = ok("generate_frame", {{"inputs", in}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", frame.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  std::vector<doc::WoodJointPlace> of(const std::string& group) const {
    std::vector<doc::WoodJointPlace> out;
    for (doc::WoodJointPlace& p : doc::woodJointPlaces(m.document()))
      if (p.group == group) out.push_back(std::move(p));
    return out;
  }
  void building() {
    ok("set_wood_joints", {{"values", {{"beam_splice_kind", "腰掛け鎌継ぎ"}, {"beam_splice_neck", 61}, {"beam_splice_head", 62}, {"beam_splice_seat", 16}, {"beam_splice_depth", "2/3"}, {"beam_splice_upper", "架空の側"},
                                       {"sill_splice_kind", "腰掛け鎌継ぎ"}, {"sill_splice_neck", 51}, {"sill_splice_head", 52}, {"sill_splice_seat", 15}, {"sill_splice_depth", "70"}}},
                           {"sources", {{"beam_splice", "架空の加工図"}, {"sill_splice", "架空の加工図"}}}});
  }
  // Each figure's words (its title and the lines under it are one figure's: from a numbered title to the next).
  std::string figures() const {
    std::string out;
    for (const draw::View& v : doc::jointDetailViews(m.document())) {
      for (const draw::Item& i : v.items)
        if (i.kind == draw::Item::Kind::Text) out += i.text;  // (a line broken on the figure is read through)
      for (const std::string& n : v.calculationNotes) out += "\n" + n;
      for (const std::string& n : v.leftOutWords) out += "\n" + n;  // lane plainframe1 (9・10): what is open is in the check's list
      out += "\n";
    }
    return out;
  }
  std::vector<std::vector<std::string>> rows(const std::string& name) const {
    draw::Table t = doc::structuralSpecTable(m.document());
    doc::addWoodJointRows(m.document(), t);
    std::vector<std::vector<std::string>> out;
    for (auto& r : t.rows)
      if (r[0] == name) out.push_back(r);
    return out;
  }
  std::string tableNotes() const {
    draw::Table t = doc::structuralSpecTable(m.document());
    doc::addWoodJointRows(m.document(), t);
    std::string out;
    for (const std::string& n : t.notes) out += n + "\n";
    return out;
  }
  std::string plan(const std::string& preset) const {
    const auto made = draw::framingView(m.document(), preset, "", false, {});
    if (!made) return {};
    draw::ViewSpec spec = *made;
    spec.paperScale = 50, spec.workInFull = true;
    const auto view = draw::makeView(m.document(), spec);
    std::string out;
    if (view)
      for (const std::string& n : view->calculationNotes)
        if (has(n, "継手（▽）")) out += n + "\n";
    if (view)
      for (const std::string& n : view->leftOutWords)  // lane plainframe1 (10)
        if (has(n, "継手の形")) out += n + "\n";
    return out;
  }
};
// 「<words> 4 か所」 all through a text: the sum.
int counted(const std::string& text, const std::string& before) {
  int sum = 0;
  for (auto at = text.find(before); at != std::string::npos; at = text.find(before, at + 1)) sum += std::atoi(text.c_str() + at + before.size());
  return sum;
}
}  // namespace

TEST_F(JointSize1, EachSpliceHasItsMembersOwnSection) {
  house();
  const auto beams = of("beam_splice"), sills = of("sill_splice");
  ASSERT_FALSE(beams.empty());
  ASSERT_FALSE(sills.empty());
  for (const auto& p : beams) {
    const doc::Object* o = m.document().find(p.member);
    ASSERT_TRUE(o);
    const json one = ok("get_object", {{"id", p.member}});
    EXPECT_GT(p.w, 80) << p.where;
    EXPECT_GE(p.d, p.w - 0.5) << p.where;
    EXPECT_TRUE(p.kind.words.empty());
    EXPECT_FALSE(p.where.empty());
  }
  std::set<std::string> joints;
  for (const auto& p : beams) joints.insert(p.joint);
  EXPECT_EQ(joints.size(), beams.size());
  // The figure is of a beam's own section, and says that its form is not given.
  const std::string all = figures();
  const std::string size = std::to_string(std::lround(beams[0].w)) + "×" + std::to_string(std::lround(beams[0].d));
  EXPECT_TRUE(has(all, "梁・桁の継手")) << all;
  EXPECT_TRUE(has(all, "継手 " + std::to_string(beams.size()) + " か所。形：腰掛け鎌継ぎ")) << all;  // lane plainframe1 (9): the usual shape is drawn where none is chosen
  EXPECT_TRUE(has(all, "梁・桁の継手の形は 未入力（構造の仕様）")) << all;
  EXPECT_TRUE(has(all, "緊結：未入力")) << all;
  EXPECT_TRUE(has(all, beams[0].roleName + " " + size)) << size << "\n" << all;
}

TEST_F(JointSize1, OnePlaceIsChangedAndTheOthersStayTheBuildings) {
  house();
  building();
  const auto before = of("beam_splice");
  ASSERT_GE(before.size(), 2u);
  EXPECT_EQ(before[0].words(), "腰掛け鎌継ぎ・首 61・頭 62・腰掛け 16・せいは 2/3・上木は 架空の側");
  EXPECT_TRUE(has(doc::jointFormWords(m.document()).content, "継手 腰掛け鎌継ぎ"));
  const auto steps = m.history().undoCount();
  EXPECT_TRUE(has(refused({{"ids", {before[0].joint}}, {"values", {{"beam_splice_neck", 75}}}}), "根拠"));
  ok("set_wood_joint_places", {{"ids", {before[0].joint}}, {"values", {{"beam_splice_neck", 75}}}, {"source", "架空の加工図 B"}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  auto now = of("beam_splice");
  for (const auto& p : now) {
    const bool changed = p.joint == before[0].joint;
    EXPECT_EQ(p.joints.words("beam_splice_neck"), changed ? "75" : "61") << p.where;
    EXPECT_EQ(p.joints.words("beam_splice_head"), "62");  // the building's here too
    EXPECT_EQ(p.own.values.size(), changed ? 1u : 0u);
  }
  EXPECT_EQ(doc::woodJointsOf(m.document()).words("beam_splice_neck"), "61");
  // The building's changed later: the one place keeps its own, and follows in the rest.
  ok("set_wood_joints", {{"values", {{"beam_splice_neck", 65}, {"beam_splice_head", 66}}}});
  now = of("beam_splice");
  for (const auto& p : now) {
    EXPECT_EQ(p.joints.words("beam_splice_neck"), p.joint == before[0].joint ? "75" : "65");
    EXPECT_EQ(p.joints.words("beam_splice_head"), "66");
  }
  ok("set_wood_joint_places", {{"ids", {before[0].joint}}, {"building", true}});
  for (const auto& p : of("beam_splice")) EXPECT_EQ(p.joints.words("beam_splice_neck"), "65");
  EXPECT_FALSE(has(m.document().settings().projectOutline, "\"places\""));
}

TEST_F(JointSize1, WhatDoesNotFitIsRefused) {
  house();
  building();
  const auto beam = of("beam_splice")[0], sill = of("sill_splice")[0];
  EXPECT_TRUE(has(refused({{"ids", {beam.joint}}, {"values", {{"sill_splice_neck", 60}}}, {"source", "架空"}}), "に入りません"));
  EXPECT_TRUE(has(refused({{"ids", {beam.joint, sill.joint}}, {"values", {{"beam_splice_neck", 60}}}, {"source", "架空"}}), "に入りません"));
  EXPECT_TRUE(has(refused({{"ids", {beam.joint}}, {"values", {{"post_tenon", 60}}}, {"source", "架空"}}), "継手だけ"));
  EXPECT_TRUE(has(refused({{"ids", {beam.joint}}, {"values", {{"beam_splice_neck", 9000}}}, {"source", "架空"}}), "mm の数"));
  EXPECT_TRUE(has(refused({{"ids", {beam.joint}}, {"values", {{"beam_splice_tail", 40}}}, {"source", "架空"}}), "はありません"));  // a 鎌継ぎ has no 蟻
  EXPECT_TRUE(has(refused({{"ids", {"none"}}, {"values", {{"beam_splice_neck", 60}}}, {"source", "架空"}}), "部材がありません"));
  std::string post;
  for (const doc::Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "column") post = o.id;
  EXPECT_TRUE(has(refused({{"ids", {post}}, {"values", {{"beam_splice_neck", 60}}}, {"source", "架空"}}), "継手はありません"));
  EXPECT_TRUE(has(refused({{"ids", {beam.joint}}, {"standards", {{"beam_splice_neck", "beam-splice-head-gifu"}}}}), "標準の行"));
}

// Another kind here: the building's sizes are of its own kind and are not taken for it.
TEST_F(JointSize1, AnotherKindDoesNotTakeTheBuildingsSizes) {
  house();
  building();
  const auto one = of("beam_splice")[0];
  ok("set_wood_joint_places", {{"ids", {one.joint}}, {"values", {{"beam_splice_kind", "腰掛け蟻継ぎ"}}}, {"source", "架空の加工図"}});
  const auto find = [&] {
    for (auto& p : of("beam_splice"))
      if (p.joint == one.joint) return p;
    return doc::WoodJointPlace{};
  };
  EXPECT_EQ(find().words(), "腰掛け蟻継ぎ");
  EXPECT_EQ(find().open, (std::vector<std::string>{"蟻の長さ", "腰掛けの長さ", "鎌・蟻のせい"}));
  EXPECT_TRUE(has(figures(), "梁の継手の寸法は 未入力：蟻の長さ・腰掛けの長さ・鎌・蟻のせい")) << figures();
  // Its sizes of before go with the kind.
  ok("set_wood_joint_places", {{"ids", {one.joint}}, {"values", {{"beam_splice_tail", 45}}}});
  ok("set_wood_joint_places", {{"ids", {one.joint}}, {"values", {{"beam_splice_kind", ""}, {"beam_splice_neck", 70}}}});
  EXPECT_EQ(find().words(), "腰掛け鎌継ぎ・首 70・頭 62・腰掛け 16・せいは 2/3・上木は 架空の側");
  // The member's own choice (set_frame_joints) is the kind there before the building's.
  const auto other = of("beam_splice").back();
  ok("set_frame_joints", {{"ids", {other.member}}, {"spec", "okkake_daisen"}});
  bool seen = false;
  for (const auto& p : of("beam_splice"))
    if (p.joint == other.joint) {
      seen = true;
      EXPECT_EQ(p.kind.from, "member");
      EXPECT_TRUE(has(p.words(), "追掛け大栓継ぎ（込み栓打）（部材に選んだ継手）")) << p.words();
      EXPECT_FALSE(has(p.words(), "61"));
    }
  EXPECT_TRUE(seen);
}

TEST_F(JointSize1, AStandardsRowGoesInAtOnePlaceWithItsSource) {
  house();
  const auto places = of("beam_splice");
  ok("set_wood_joint_places", {{"ids", {places[0].joint}}, {"standards", {{"beam_splice_kind", "beam-splice-bow-flat35"}, {"beam_splice_neck", "beam-splice-neck-gifu"}}}});
  EXPECT_TRUE(has(figures(), "標準の仕様から：梁・桁の継手：")) << figures();
  EXPECT_TRUE(has(tableNotes(), "図11-4")) << tableNotes();
  EXPECT_TRUE(doc::standardMarks(m.document()).empty());  // (the building's are not the standard's)
  // Typed over: the person's, with a source of its own.
  EXPECT_TRUE(has(refused({{"ids", {places[0].joint}}, {"values", {{"beam_splice_neck", 60}}}}), "根拠"));
  ok("set_wood_joint_places", {{"ids", {places[0].joint}}, {"values", {{"beam_splice_neck", 60}}}, {"source", "架空の加工図"}});
  EXPECT_FALSE(has(tableNotes(), "図11-4")) << tableNotes();
}

// The names, the sizes and the counts: the plans', the figures' and the table's are the same.
TEST_F(JointSize1, ThePlansTheFiguresAndTheTableAgree) {
  house();
  for (int turn = 0; turn < 4; ++turn) {
    if (turn == 1) building();
    if (turn == 2) {
      const auto beams = of("beam_splice"), sills = of("sill_splice");
      ok("set_wood_joint_places", {{"ids", {beams[0].joint}}, {"values", {{"beam_splice_neck", 77}}}, {"source", "架空の加工図"}});
      ok("set_wood_joint_places", {{"ids", {beams.back().joint}}, {"values", {{"beam_splice_kind", "腰掛け蟻継ぎ"}, {"beam_splice_tail", 43}}}, {"source", "架空の加工図"}});
      ok("set_wood_joint_places", {{"ids", {sills[0].joint}}, {"values", {{"sill_splice_kind", "腰掛け蟻継ぎ"}, {"sill_splice_tail", 44}}}, {"source", "架空の加工図"}});
    }
    if (turn == 3) ok("set_frame_joints", {{"ids", {of("beam_splice")[1].member}}, {"spec", "okkake_daisen"}});
    SCOPED_TRACE(turn);
    const std::string drawn = figures();
    const std::map<std::string, std::string> plans{{"sill_splice", plan("foundation")}, {"beam_splice", plan("first_floor") + plan("second_floor") + plan("roof")}};
    for (const auto& [group, label] : {std::pair<std::string, std::string>{"sill_splice", "土台の継手"}, {"beam_splice", "梁・桁の継手"}}) {
      const auto places = of(group);
      ASSERT_FALSE(places.empty());
      const auto alike = doc::woodJointsAlike(places, group);
      const auto table = rows(label);
      EXPECT_EQ(table.size(), turn == 0 ? 0u : alike.size());
      std::map<std::string, int> kinds;
      for (std::size_t k = 0; k < alike.size(); ++k) {
        const auto& p = places[alike[k].at[0]];
        const std::string n = std::to_string(alike[k].at.size());
        const std::string form = p.kind.words.empty() ? "腰掛け鎌継ぎ" : p.kind.words;
        kinds[p.kind.words] += static_cast<int>(alike[k].at.size());
        EXPECT_TRUE(has(drawn, "継手 " + n + " か所。形：" + form)) << n << form << "\n" << drawn;
        if (!p.sizes().empty()) {
          EXPECT_TRUE(has(drawn, p.sizes())) << p.sizes() << "\n" << drawn;
        }
        if (turn == 0) continue;
        EXPECT_TRUE(has(table[k][1], p.words())) << table[k][1];
        EXPECT_TRUE(has(table[k][1], alike.size() == 1 ? "（" + n + " か所）" : "うち " + n + " か所")) << table[k][1];
      }
      const std::string& told = plans.at(group);
      if (std::any_of(places.begin(), places.end(), [](const auto& p) { return p.kind.words.empty(); })) {
        EXPECT_TRUE(has(doc::openJointForms(m.document()), "継手の形"));
      }
      ASSERT_FALSE(told.empty());
      for (const auto& [words, n] : kinds) {
        EXPECT_TRUE(has(told, !words.empty() ? words : group == "beam_splice" ? "継手の形・上木と下木の別は 未入力" : "継手の形は 未入力")) << told;
        if (kinds.size() > 1 && group == "sill_splice") {
          EXPECT_EQ(counted(told, words + " "), n) << told;
        }
      }
      const int own = static_cast<int>(std::count_if(places.begin(), places.end(), [](const auto& p) { return !p.own.values.empty(); }));
      EXPECT_EQ(counted(told, "場所ごとに変えた継手 "), own) << told;
    }
  }
}

// The frame made again: the values stay with their joint; those of a joint that is gone are told, and taken away when asked.
TEST_F(JointSize1, TheValuesStayWithTheirJointWhenTheFrameIsMadeAgain) {
  house();
  building();
  const auto one = of("sill_splice")[0];
  ok("set_wood_joint_places", {{"ids", {one.joint}}, {"values", {{"sill_splice_neck", 58}}}, {"source", "架空の加工図"}});
  ok("generate_frame", {{"replace", frame.at("frame")}, {"inputs", {{"x_bays", 12}, {"y_bays", 6}, {"storeys", 2}, {"sill_section", "TIMBER-120x120"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  int own = 0;
  for (const auto& p : of("sill_splice")) own += p.joints.words("sill_splice_neck") == "58";
  EXPECT_EQ(own, 1);
  EXPECT_TRUE(doc::woodJointPlacesGone(m.document()).empty());
  ok("delete", {{"ids", {of("sill_splice")[0].joint}}});
  if (!doc::woodJointPlacesGone(m.document()).empty()) {
    EXPECT_TRUE(has(tableNotes(), "モデルに無くなりました")) << tableNotes();
    ok("set_wood_joint_places", {{"drop_gone", true}});
    EXPECT_TRUE(doc::woodJointPlacesGone(m.document()).empty());
  }
}

// The upright section and the run of a frame turned on the plan are the timber's, not its box's.
TEST_F(JointSize1, AFrameTurnedOnThePlanHasTheSameSections) {
  house();
  const auto before = of("beam_splice");
  ok("rotate", {{"ids", {frame.at("frame")}}, {"axis_origin", {0, 0, 0}}, {"axis_direction", {0, 0, 1}}, {"angle", 30}});
  const auto now = of("beam_splice");
  ASSERT_EQ(now.size(), before.size());
  std::multiset<std::pair<long, long>> a, b;
  for (const auto& p : before) a.insert({std::lround(p.w), std::lround(p.d)});
  for (const auto& p : now) b.insert({std::lround(p.w), std::lround(p.d)});
  EXPECT_EQ(a, b);
}
