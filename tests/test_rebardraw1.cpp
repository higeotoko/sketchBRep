// Lane rebardraw1 (docs/lanes/rebardraw1.md): the bars' real shapes and where they lie in a foundation's stem.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "../src/core/src/FoundationSectionDraw.h"
#include "../src/core/src/SectionInk.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/FoundationSections.h"
#include "sbr/doc/FoundationStepPassage.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/RebarShapes.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using nlohmann::json;

namespace {
double widest(const draw::BarShape& s) {
  double lo = 1e300, hi = -1e300;
  for (const auto& p : s.outline) lo = std::min(lo, p.X()), hi = std::max(hi, p.X());
  return hi - lo;
}
const json kMat = {{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"web", {{"bar", "D10"}, {"count", 1}}},
                   {"vertical", {{"bar", "D10"}, {"pitch", 300}, {"hook", true}}}, {"slab", {{"bar", "D13"}, {"pitch", 300}, {"both_ways", true}, {"layers", 2}}},
                   {"cover_stem", 40}, {"cover_base", 60}};
const json kStrip = {{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"web", {{"bar", "D10"}, {"count", 1}}},
                     {"vertical", {{"bar", "D10"}, {"pitch", 300}, {"hook", true}}}, {"footing", {{"bar", "D10"}, {"pitch", 300}}}, {"footing_edge", {{"bar", "D10"}}},
                     {"cover_stem", 40}, {"cover_base", 60}};
doc::StemPiece matOuter() {
  doc::StemPiece p;
  p.mat = true, p.stem = 150, p.top = 450, p.base = -150, p.thick = 180, p.ribWidth = 300, p.ribDepth = 200, p.right = 700;
  return p;
}
doc::StemPiece matInner() {
  doc::StemPiece p = matOuter();
  p.ribDepth = 0, p.left = 600, p.right = 600, p.at = 2000;
  return p;
}
doc::StemPiece strip() {
  doc::StemPiece p;
  p.mat = false, p.stem = 150, p.top = 400, p.base = -250, p.thick = 150, p.footing = 450;
  return p;
}
double coverOf(const doc::StemPiece& p, const draw::BarShape& s) {
  std::vector<std::size_t> open;
  const auto loop = doc::stemConcrete(p, &open);
  return draw::barCover(s, loop, open);
}
// In the concrete, none through another.
void sound(const doc::StemPiece& p, const doc::StemBars& made, const std::string& what) {
  for (std::size_t i = 0; i < made.bars.size(); ++i) {
    EXPECT_GE(coverOf(p, made.bars[i].shape), 0) << what << " " << made.bars[i].role;
    for (std::size_t j = i + 1; j < made.bars.size(); ++j)
      EXPECT_FALSE(doc::barsClash(made.bars[i].shape, made.bars[j].shape)) << what << " " << made.bars[i].role << " / " << made.bars[j].role;
  }
}
int countOf(const doc::StemBars& made, const std::string& role) {
  return static_cast<int>(std::count_if(made.bars.begin(), made.bars.end(), [&](const doc::StemBar& b) { return b.role == role; }));
}
}  // namespace

TEST(RebarShapes, ABarIsAsWideAsItsNameAndBendsAtItsRadius) {
  draw::BarPath path;
  path.dia = 13, path.points = {{0, 0}, {0, 500}, {300, 500}}, path.bendRadius = 20;
  const auto bent = draw::barFromSide(path, true);
  // Two straight parts and a quarter of the centre line's circle (20 + 6.5).
  EXPECT_NEAR(bent.length, (500 - 26.5) + (300 - 26.5) + 26.5 * M_PI / 2, 0.1);
  EXPECT_FALSE(bent.ribs.empty());
  path.deformed = false;
  EXPECT_TRUE(draw::barFromSide(path, true).ribs.empty());  // 丸鋼
  path.points = {{0, 0}, {0, 500}};
  EXPECT_NEAR(widest(draw::barFromSide(path, false)), 13, 1e-9);
  EXPECT_NEAR(widest(draw::barCut({0, 0}, 13)), 13, 1e-9);
  EXPECT_NEAR(widest(draw::barCut({0, 0}, 10)), 10, 1e-9);
}

TEST(RebarShapes, HooksTurnTheirAngleAndKeepTheTail) {
  for (const auto& [end, angle] : {std::pair{draw::BarEnd::Hook90, 90.0}, std::pair{draw::BarEnd::Hook135, 135.0}, std::pair{draw::BarEnd::Hook180, 180.0}}) {
    draw::BarPath path;
    path.dia = 10, path.points = {{0, 0}, {0, 500}}, path.bendRadius = 6.5, path.end = end, path.endLeft = false, path.endTail = 40;
    const auto s = draw::barFromSide(path, false);
    EXPECT_NEAR(s.length, 500 + 11.5 * angle * M_PI / 180 + 40, 0.1) << angle;
    const auto &a = s.centre[s.centre.size() - 2], &b = s.centre.back();
    EXPECT_NEAR(std::atan2(b.X() - a.X(), b.Y() - a.Y()) * 180 / M_PI, angle, 1e-6);
  }
}

TEST(FoundationSections, TheVerticalBarIsOutsideTheMainBarsAndTouchesThem) {
  for (const auto& [p, r] : {std::pair{matOuter(), kMat}, std::pair{matInner(), kMat}, std::pair{strip(), kStrip}}) {
    const auto made = doc::stemBars(p, r);
    const std::string what = p.mat ? p.outer() ? "mat outer" : "mat inner" : "strip";
    EXPECT_TRUE(made.check.empty()) << what << " " << (made.check.empty() ? "" : made.check[0]);
    sound(p, made, what);
    const auto *vertical = made.find("vertical"), *top = made.find("top"), *bottom = made.find("bottom"), *web = made.find("web");
    ASSERT_TRUE(vertical && top && bottom && web) << what;
    for (const auto* b : {top, bottom, web}) {
      EXPECT_NEAR(draw::barGap(vertical->shape, b->shape), 0, 0.2) << what << " " << b->role;
      EXPECT_GT(b->shape.centre[0].X(), p.at - p.stem / 2 + 40 + 10) << what;  // inside of it
    }
    // The covers as given: over the hook, beside the bar; at the ground.
    double high = -1e300, left = 1e300, low = 1e300;
    for (const auto& q : vertical->shape.outline) high = std::max(high, q.Y()), left = std::min(left, q.X()), low = std::min(low, q.Y());
    EXPECT_NEAR(p.top - high, 40, 0.1) << what;
    EXPECT_NEAR(left - (p.at - p.stem / 2), 40, 0.1) << what;
    if (p.mat && p.outer()) EXPECT_NEAR(low - p.foot(), 60, 0.1);
    else EXPECT_GE(low - p.foot(), 60 - 0.1) << what;
  }
}

TEST(FoundationSections, TheSlabsBarsCrossTouchingAtTheirPitch) {
  for (const auto& p : {matOuter(), matInner()}) {
    const auto made = doc::stemBars(p, kMat);
    std::vector<const draw::BarShape*> along;
    for (const auto& b : made.bars)
      if (b.role == "slab") along.push_back(&b.shape);
    ASSERT_EQ(along.size(), 2u);
    std::vector<double> low, high;
    for (const auto& b : made.bars) {
      if (b.role != "slab_across") continue;
      EXPECT_NEAR(std::min(std::abs(draw::barGap(*along[0], b.shape)), std::abs(draw::barGap(*along[1], b.shape))), 0, 0.05);
      (b.shape.centre[0].Y() < p.base - p.thick / 2 ? low : high).push_back(b.shape.centre[0].X());
    }
    for (auto* row : {&low, &high}) {
      std::sort(row->begin(), row->end());
      ASSERT_GE(row->size(), 2u);
      for (std::size_t k = 1; k < row->size(); ++k) EXPECT_NEAR((*row)[k] - (*row)[k - 1], 300, 1e-6);
    }
    if (!p.outer()) continue;
    // Their ends are in the outer stem: one up into it, one down into the part under the slab.
    double up = -1e300, down = 1e300;
    for (const auto* s : along)
      for (const auto& q : s->centre) up = std::max(up, q.Y()), down = std::min(down, q.Y());
    EXPECT_GT(up, p.base);
    EXPECT_LT(down, p.base - p.thick);
  }
}

TEST(FoundationSections, AnySizeKeepsTheBarsInTheConcreteAndApart) {
  int drawn = 0;
  for (const double stem : {120.0, 150.0, 180.0, 250.0})
    for (const double thick : {100.0, 120.0, 150.0, 180.0, 250.0})
      for (const double depth : {0.0, 100.0, 300.0})
        for (const int count : {1, 2, 3})
          for (const char* bar : {"D13", "D16", "D22"})
            for (const double pitch : {100.0, 200.0, 300.0})
              for (const int kind : {0, 1, 2}) {
                json r = kind == 2 ? kStrip : kMat;
                r["top"] = {{"bar", bar}, {"count", count}}, r["bottom"] = {{"bar", bar}, {"count", count}}, r["web"] = {{"bar", "D10"}, {"count", count}};
                if (kind != 2) r["slab"]["pitch"] = pitch, r["slab"]["layers"] = count > 1 ? 2 : 1;
                if (pitch == 200) r["anchorage"] = 40, r["bend"] = 3, r["hook_tail"] = 4;
                doc::StemPiece p = kind == 0 ? matOuter() : kind == 1 ? matInner() : strip();
                p.stem = stem, p.thick = thick;
                if (kind != 2) p.ribDepth = depth;
                const auto made = doc::stemBars(p, r, false);
                sound(p, made, std::to_string(kind) + " stem " + std::to_string(stem) + " t " + std::to_string(thick) + " d " + std::to_string(depth) + " n " +
                                   std::to_string(count) + " " + bar + " @" + std::to_string(pitch));
                // What is left out is told.
                if (countOf(made, "top") < count || countOf(made, "bottom") < count || countOf(made, "vertical") < 1) EXPECT_FALSE(made.check.empty());
                drawn += static_cast<int>(made.bars.size());
                if (HasFailure()) return;
              }
  EXPECT_GT(drawn, 10000);
}

TEST(FoundationSections, WhatIsNotGivenIsToldAndNotMadeUp) {
  json r = kMat;
  r.erase("cover_stem"), r.erase("cover_base");
  const auto made = doc::stemBars(matOuter(), r);
  EXPECT_FALSE(made.coverStemGiven);
  EXPECT_FALSE(made.coverBaseGiven);
  for (const char* want : {"立上りのかぶり厚さ", "底盤のかぶり厚さ", "定着の長さ", "曲げの内法", "フックの余長"})
    EXPECT_NE(std::find(made.unset.begin(), made.unset.end(), want), made.unset.end()) << want;
  r = kMat, r["anchorage"] = 40, r["bend"] = 3, r["hook_tail"] = 4;
  EXPECT_TRUE(doc::stemBars(matOuter(), r).unset.empty());
  EXPECT_TRUE(doc::stemBars(matOuter(), json()).bars.empty());
}

// base514: the model's bolt is a stand-in; its length was written as the embedment (200). Lane jointdraw1: a bolt no size is known of
// (not the M12 of the example, nothing given) says so.
TEST(FoundationSections, ABoltOfNoKnownEmbedmentSaysSo) {
  const doc::StemPiece p = matOuter();
  draw::SectionInk ink(10);
  doc::StemParts parts;
  parts.sillW = 120, parts.sillD = 120, parts.packing = 20;
  const double seat = p.top + 140;
  parts.bolt = doc::AnchorBolt{16, p.top - 200, seat + 30};
  std::vector<draw::SectionInk::Name> names;
  doc::drawStem(ink, p, doc::stemBars(p, kMat), parts, kMat, names);
  bool told = false;
  for (const auto& n : names) {
    if (n.text.find("アンカーボルト") == std::string::npos) continue;
    told = true;
    EXPECT_NE(n.text.find("埋込み 未入力"), std::string::npos) << n.text;
    EXPECT_EQ(n.text.find("200"), std::string::npos) << n.text;
  }
  EXPECT_TRUE(told);
  for (const auto& i : ink.take())
    for (const gp_Pnt2d& q : i.points) EXPECT_LE(q.Y(), seat + 40 + 1e-6);
}

// A leader stays on the bar it names; one inside a wide part goes to that part's edge.
TEST(SectionInk, TheLeaderEndsOnWhatIsNamed) {
  draw::SectionInk ink(10);
  ink.bar(draw::barCut({75, 300}, 13));
  ink.body({{0, 0}, {150, 0}, {150, 600}, {0, 600}}, draw::SectionInk::Material::None);
  ink.names({{{75, 300}, "主筋"}, {{120, 100}, "立上り"}}, 400, 500, 600, 0);
  const auto items = ink.take();
  int tips = 0;
  for (const auto& i : items) {
    if (!i.leaderTip) continue;
    ++tips;
    EXPECT_NEAR(i.centre.X(), i.text == "主筋" ? 75 : 150, 1e-6) << i.text;
  }
  EXPECT_EQ(tips, 2);
}

// The names' leaders do not cross, whatever the order the parts were named in.
TEST(SectionInk, TheLeadersDoNotCross) {
  draw::SectionInk ink(10);
  std::vector<draw::SectionInk::Name> names;
  for (int k = 0; k < 14; ++k) names.push_back({gp_Pnt2d((k * 389) % 900, (k * 577) % 1100), "名前" + std::to_string(k)});
  ink.names(names, 1000, 500, 1100, 0);
  const auto& all = ink.leaders();
  ASSERT_EQ(all.size(), names.size());
  const auto side = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c) { return (b.X() - a.X()) * (c.Y() - a.Y()) - (b.Y() - a.Y()) * (c.X() - a.X()); };
  for (std::size_t i = 0; i < all.size(); ++i)
    for (std::size_t j = i + 1; j < all.size(); ++j)
      for (std::size_t p = 0; p + 1 < all[i].size(); ++p)
        for (std::size_t q = 0; q + 1 < all[j].size(); ++q) {
          const auto &a = all[i][p], &b = all[i][p + 1], &c = all[j][q], &d = all[j][q + 1];
          EXPECT_FALSE(side(a, b, c) * side(a, b, d) < -1e-6 && side(c, d, a) * side(c, d, b) < -1e-6) << i << " " << j;
        }
}

namespace {
constexpr double M = 910;
struct RebarDraw1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string plan;
  json ok(const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void house(json inputs, bool dug) {
    m.newDocument();
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", {{{"from", {4, 0}}, {"to", {4, 4}}}}}}},
                                         {"preview", false}, {"expected_revision", m.history().revision()}});
    inputs["frame"] = f.at("frame"), inputs["passages_auto"] = false;
    plan = ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
    if (!dug) return;
    const json zone = {{"outline", {{4 * M, 0}, {6 * M, 0}, {6 * M, 4 * M}, {4 * M, 4 * M}}}, {"depth", 600}, {"slope", 600}};
    again({{"deep_zones", json::array({zone})}});
  }
  void again(const json& inputs) {
    ok("generate_foundation", {{"replace", plan}, {"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  static json passage(json reinforcement) {
    return json::array({{{"at", {4 * M, 2 * M}}, {"from", "step"}, {"width", 600}, {"height", 300}, {"sill", 20}, {"reinforcement", std::move(reinforcement)}}});
  }
  // On A3 at its own scale; no word under 2.5 mm; the names said; SBR_REBARDRAW: a folder to save the models in, to look at.
  void sheet(const std::optional<draw::View>& view, const std::string& what, double scale = 10) {
    ASSERT_TRUE(view.has_value()) << what;
    EXPECT_DOUBLE_EQ(view->spec.paperScale, scale) << what;
    draw::SheetSpec spec;
    spec.scale = view->spec.paperScale, spec.paper = "A3", spec.frame = true;
    const auto made = draw::layoutSheet(*view, spec);
    ASSERT_TRUE(bool(made)) << what << ": " << made.error();
    EXPECT_EQ(made->paper, "A3") << what;
    EXPECT_DOUBLE_EQ(made->scale, scale) << what;
    for (const auto& f : draw::checkSheet(*made, 50)) ADD_FAILURE() << what << ": " << f.kind << " " << f.text << " " << f.other;
    for (const auto& i : view->items)
      if (i.kind == draw::Item::Kind::Text) EXPECT_GE(i.height, 2.5) << what << ": " << i.text;
    if (const char* out = std::getenv("SBR_REBARDRAW")) EXPECT_TRUE(m.save(std::string(out) + "/" + what + ".sbr"));
  }
  static void faults(const std::optional<doc::BarDetail>& made, const std::string& what) {
    ASSERT_TRUE(made.has_value()) << what;
    EXPECT_FALSE(made->bars.empty()) << what;
    for (const auto& f : doc::barFaults(*made)) ADD_FAILURE() << what << " " << f;
  }
  static std::string said(const draw::View& v) {
    std::string out;
    for (const auto& i : v.items) out += i.text + "\n";
    for (const auto& n : v.calculationNotes) out += n + "\n";
    return out;
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
};
}  // namespace

// Lane jointdraw1: the section and the joints' details have the anchor bolt from one place, and say it in the same words.
TEST_F(RebarDraw1, TheAnchorBoltIsTheSameOnTheSectionAndTheJoints) {
  house({{"type", "mat"}, {"rebar", kMat}}, false);
  const auto whole = [&](const draw::View& v) {
    std::string s = said(v);
    s.erase(std::remove(s.begin(), s.end(), '\n'), s.end());
    return s;
  };
  for (const double given : {0.0, 300.0}) {
    if (given > 0) ok("set_structural_specs", {{"anchor_embed_mm", given}, {"source", "架空の仕様書"}});
    const std::string words = given > 0 ? "埋込み 300（入力）" : "埋込み 250（未入力のため標準の例）";
    for (const bool works : {true, false}) {
      const auto view = doc::foundationDetailView(m.document(), works);
      sheet(view, "bolt");
      EXPECT_TRUE(has(whole(*view), words)) << whole(*view);
      EXPECT_TRUE(has(whole(*view), "角座金 W4.5×40（未入力のため標準の例）"));
    }
    std::string joints;
    for (const draw::View& v : doc::jointDetailViews(m.document())) {
      joints += whole(v);
      for (const auto& w : v.leftOutWords) joints += w;  // lane plainframe1 (10): where a value is from is told by the check
    }
    EXPECT_TRUE(has(joints, given > 0 ? words : "埋込み 250・角座金 W4.5×40（未入力のため標準の例）")) << joints;
  }
}

TEST_F(RebarDraw1, TheSectionsGoOnA3AtOneToTen) {
  for (const bool mat : {true, false})
    for (const bool given : {true, false}) {
      json in = {{"type", mat ? "mat" : "strip"}};
      if (given) in["rebar"] = mat ? kMat : kStrip;
      const std::string name = std::string(mat ? "mat" : "strip") + (given ? "" : "_none");
      house(in, false);
      for (const bool works : {true, false}) sheet(doc::foundationDetailView(m.document(), works), name);
      const std::string submitted = said(*doc::foundationDetailView(m.document(), false)), works = said(*doc::foundationDetailView(m.document(), true));
      for (const char* word : {"砕石", "捨てコン", "根切り"}) EXPECT_FALSE(has(submitted, word)) << name << word;
      EXPECT_TRUE(has(works, "未入力")) << name;  // the laid layers' thicknesses are nobody's
      if (!given) EXPECT_FALSE(has(submitted, "かぶり 40")) << name;
    }
}

TEST_F(RebarDraw1, TheStepAndItsPassage) {
  const json wall = {{"vertical", {{"bar", "D13"}, {"pitch", 200}}}, {"horizontal", {{"bar", "D10"}, {"pitch", 200}}}};
  for (const bool mat : {true, false})
    for (const int layers : {1, 2}) {
      const std::string name = std::string(mat ? "step_mat" : "step_strip") + std::to_string(layers);
      json rebar = mat ? kMat : kStrip, work = {{"wall", wall}, {"anchorage", 40}};
      work["wall"]["layers"] = layers;
      if (mat) work["haunch"] = {{"bar", "D13"}, {"pitch", 200}};
      house({{"type", mat ? "mat" : "strip"}, {"rebar", rebar}}, true);
      again({{"deep_work", work}, {"passages", passage({{"bar", "D13"}, {"extend", 500}, {"diagonal", "D10"}, {"anchorage", 400}, {"over", 1}, {"under", mat ? 1 : 2}, {"corner", 4}, {"side", {{"bar", "D13"}, {"count", 1}}}})}});
      sheet(doc::foundationStepDetailView(m.document(), true), name);
      faults(doc::foundationStepDetail(m.document(), true), name);
      // Every bar given is there, and what is named is drawn.
      const auto made = doc::foundationStepDetail(m.document(), true);
      for (const std::string role : {"vertical", "bottom", "across", mat ? "slab_across" : "footing"})
        EXPECT_TRUE(std::any_of(made->bars.begin(), made->bars.end(), [&](const doc::StemBar& b) { return b.role == role; })) << name << " " << role;
      EXPECT_FALSE(has(said(made->view), "その分は描いていません")) << name;
      sheet(doc::stepPassageDetailView(m.document()), name);
      faults(doc::stepPassageDetail(m.document()), name + " passage");
    }
  // Nothing given: no bar, no number of one; said.
  house({{"type", "mat"}}, true);
  const auto bare = doc::foundationStepDetail(m.document(), false);
  ASSERT_TRUE(bare.has_value());
  EXPECT_TRUE(bare->bars.empty());
  EXPECT_TRUE(has(said(bare->view), "鉄筋は描いていません"));
}

TEST_F(RebarDraw1, TheOrdinaryPassage) {
  for (const bool mat : {true, false})
    for (const double height : {400.0, 600.0}) {
      const std::string name = std::string(mat ? "pass_mat" : "pass_strip") + std::to_string(static_cast<int>(height));
      house({{"type", mat ? "mat" : "strip"}, {"stem_height", height}, {"rebar", mat ? kMat : kStrip}}, false);
      again({{"passages", {{{"at", {4 * M, 2 * M}}, {"width", 600}, {"height", 330}, {"reinforcement", {{"bar", "D13"}, {"extend", 550}, {"diagonal", "D10"}, {"anchorage", 400}}}}}}});
      sheet(doc::foundationPassageDetailView(m.document()), name);
      faults(doc::foundationPassageDetail(m.document()), name);
    }
}
