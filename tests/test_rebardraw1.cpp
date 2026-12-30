// Lane rebardraw1 (docs/lanes/rebardraw1.md): the bars' real shapes and where they lie in a foundation's stem.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/FoundationSections.h"
#include "sbr/draw/RebarShapes.h"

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
