// Lane sashshape1 (docs/lanes/sashshape1.md): the section of a sash as its real parts.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "sbr/doc/SashSection.h"

namespace {
using namespace sbr::doc;

void setFolder(const std::string& value) {
#ifdef _WIN32
  _putenv_s("SBR_SASH_SECTIONS_DIR", value.c_str());
#else
  setenv("SBR_SASH_SECTIONS_DIR", value.c_str(), 1);
#endif
}
// Every test of this program draws the standard sash: a PC that has the makers' sections would draw others (and the golden).
const bool kNoMakers = [] {
  setFolder("none");
  return true;
}();

SashAsk window(SashWay way, double W, double H, bool toFloor = false) {
  SashAsk a;
  a.way = way, a.W = W, a.H = H, a.toFloor = toFloor;
  return a;
}
double areaOf(const std::vector<gp_Pnt2d>& l) {
  double a = 0;
  for (std::size_t i = 0; i < l.size(); ++i) a += l[i].X() * l[(i + 1) % l.size()].Y() - l[(i + 1) % l.size()].X() * l[i].Y();
  return a / 2;
}
double least(const SashProfile& p, bool a) {
  double v = 1e300;
  for (const gp_Pnt2d& q : p.outline) v = std::min(v, a ? q.X() : q.Y());
  return v;
}
double most(const SashProfile& p, bool a) {
  double v = -1e300;
  for (const gp_Pnt2d& q : p.outline) v = std::max(v, a ? q.X() : q.Y());
  return v;
}
}  // namespace

TEST(SashSection, EveryWayHasItsPartsInTheFrame) {
  ASSERT_TRUE(kNoMakers);
  for (const SashWay way : {SashWay::Fixed, SashWay::Sliding, SashWay::Casement, SashWay::Awning, SashWay::Hung, SashWay::GlassDoor, SashWay::EntranceDoor})
    for (const bool upright : {true, false}) {
      const bool door = way == SashWay::GlassDoor || way == SashWay::EntranceDoor;
      const SashSection s = sashSection(window(way, 780, 2030, door), upright);
      SCOPED_TRACE(std::to_string(static_cast<int>(way)) + (upright ? " upright" : " level"));
      EXPECT_FALSE(s.maker);
      EXPECT_DOUBLE_EQ(s.span, upright ? 2030 : 780);
      const auto has = [&](SashRole r) { return std::any_of(s.profiles.begin(), s.profiles.end(), [&](const auto& p) { return p.role == r; }); };
      EXPECT_TRUE(has(SashRole::Frame));
      EXPECT_EQ(has(SashRole::Leaf), way != SashWay::Fixed);
      EXPECT_EQ(has(SashRole::Glass), way != SashWay::EntranceDoor);
      for (const SashProfile& p : s.profiles) {
        EXPECT_GT(areaOf(p.outline), 0) << "an outline goes round anticlockwise";
        EXPECT_GT(p.wall(), 0);
        EXPECT_GE(least(p, false), -0.01);
        EXPECT_LE(most(p, false), s.depth + 0.01);
        for (const auto& h : p.holes) EXPECT_LT(areaOf(h), 0);
      }
      // The nailing fin at both ends (at a floor the sill has it under the floor).
      for (const SashSide side : {SashSide::Low, SashSide::High})
        EXPECT_TRUE(std::any_of(s.profiles.begin(), s.profiles.end(), [&](const auto& p) {
          return p.role == SashRole::Frame && p.side == side && (side == SashSide::Low ? least(p, true) < -20 : most(p, true) > s.span + 20);
        }));
    }
}

// An extrusion keeps its size and its distance from its own end; the panes alone grow.
TEST(SashSection, OnlyThePanesGrow) {
  const SashSection a = sashSection(window(SashWay::Sliding, 1690, 1170), false), b = sashSection(window(SashWay::Sliding, 2600, 1170), false);
  ASSERT_EQ(a.profiles.size(), b.profiles.size());
  int grown = 0;
  for (std::size_t i = 0; i < a.profiles.size(); ++i) {
    const SashProfile &p = a.profiles[i], &q = b.profiles[i];
    ASSERT_EQ(p.outline.size(), q.outline.size());
    if (p.role == SashRole::Glass) {
      grown += (most(q, true) - least(q, true)) - (most(p, true) - least(p, true)) > 400;
      continue;
    }
    const double move = p.side == SashSide::Low ? 0 : p.side == SashSide::High ? 910 : 455;
    for (std::size_t k = 0; k < p.outline.size(); ++k) {
      EXPECT_NEAR(q.outline[k].X() - p.outline[k].X(), move, 1e-6);
      EXPECT_NEAR(q.outline[k].Y(), p.outline[k].Y(), 1e-6);
    }
  }
  EXPECT_EQ(grown, 4);  // two panes of each leaf
}

// 引違い: the leaf on the right as seen from the room is the inner one, and the two overlap at the meeting stiles.
TEST(SashSection, TheRightLeafIsTheInnerOne) {
  const SashSection s = sashSection(window(SashWay::Sliding, 1690, 1170), false);
  double outerTo = 0, innerFrom = 1e300, outerD = 1e300, innerD = -1e300;
  for (const SashProfile& p : s.profiles) {
    if (p.role != SashRole::Leaf) continue;
    if (p.leaf == 0) outerTo = std::max(outerTo, most(p, true)), outerD = std::min(outerD, p.side == SashSide::Low ? least(p, false) : 1e300);
    if (p.leaf == 1) innerFrom = std::min(innerFrom, least(p, true)), innerD = std::max(innerD, p.side == SashSide::High ? most(p, false) : -1e300);
  }
  EXPECT_GT(outerTo, innerFrom + 20);
  EXPECT_GT(outerD, innerD);
}

TEST(SashSection, TheTrimMeetsTheFramesAngle) {
  const SashSection s = sashSection(window(SashWay::Sliding, 1690, 1170), true);
  const auto trim = sashTrim(s, false, 70, 20);
  ASSERT_EQ(trim.size(), 2u);
  EXPECT_DOUBLE_EQ(most(trim[0], true), 40);
  EXPECT_DOUBLE_EQ(least(trim[1], true), 1140);
  EXPECT_DOUBLE_EQ(least(trim[0], false), -70);
  EXPECT_EQ(sashTrim(sashSection(window(SashWay::Sliding, 1690, 2030, true), true), true, 70, 20).size(), 1u);
}

// A maker's section on this PC is used for its product, moved to the opening's ends; a broken file is not.
TEST(SashSection, AMakersSectionIsUsedForItsProduct) {
  namespace fs = std::filesystem;
  const fs::path folder = fs::temp_directory_path() / "sbr_sashshape1";
  fs::create_directories(folder);
  std::ofstream(folder / "index.json") << R"({"families":{"made-up":[{"file":"v.json","axis":"H","note":"","spec":"x"},{"file":"broken.json","axis":"W","note":"","spec":"x"}]}})";
  std::ofstream(folder / "v.json") << R"({"schema":"sbr-sash-section/1","drawing":"MADE-UP","depth":100,"fin":50,"inset_low":40,"inset_high":30,
    "profiles":[{"side":"high","role":"frame","outline":[[0,0],[10,0],[10,20],[0,20]],"holes":[]}],
    "glass":[{"leaf":0,"outside":80,"panes":[3,3],"gaps":[16],"from":{"side":"low","a":50},"to":{"side":"high","a":40}}]})";
  std::ofstream(folder / "broken.json") << "{";
  setFolder(folder.u8string());
  SashAsk ask = window(SashWay::Fixed, 640, 1000);
  ask.family = "made-up";
  const SashSection v = sashSection(ask, true), h = sashSection(ask, false), own = sashSection(ask, true, false);
  setFolder("none");
  EXPECT_TRUE(v.maker);
  EXPECT_EQ(v.source, "MADE-UP");
  ASSERT_GE(v.profiles.size(), 3u);
  EXPECT_DOUBLE_EQ(least(v.profiles[0], true), 990);
  EXPECT_DOUBLE_EQ(most(v.profiles[0], true), 1000);
  EXPECT_GT(areaOf(v.profiles[0].outline), 0);
  EXPECT_DOUBLE_EQ(least(v.profiles[1], true), 50);
  EXPECT_DOUBLE_EQ(most(v.profiles[1], true), 960);
  EXPECT_FALSE(h.maker);
  EXPECT_FALSE(own.maker);
  EXPECT_FALSE(sashSection(ask, true).maker);
}

TEST(SashSection, TheWordsOfAGlass) {
  std::vector<double> panes, gaps;
  EXPECT_TRUE(sashGlassOf("網6.8+12+3 Low-E グリーン（アルゴン）", panes, gaps));
  EXPECT_EQ(panes, (std::vector<double>{6.8, 3}));
  EXPECT_EQ(gaps, (std::vector<double>{12}));
  EXPECT_FALSE(sashGlassOf("複層ガラス", panes, gaps));
  EXPECT_EQ(sashWayOf("projected", "horizontal", "", false, true), SashWay::Awning);
  EXPECT_EQ(sashWayOf("sliding_double", "", "", false, true), SashWay::Sliding);
}
