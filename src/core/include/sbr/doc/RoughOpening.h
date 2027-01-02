#pragma once
// Lane roughopen1 (docs/lanes/roughopen1.md): how much larger than an opening the hole of the frame round it is (粗い開口):
// the outline of the sash's or the door's frame, and the gap it is set with. An opening of the model is the inside of its
// frame (内のり w・h); the まぐさ, the 窓台 and the posts beside it stand outside of the frame. One place for the frame made
// (ConstructionFrame), the parts that go along with an opening moved (OpeningFollow), what is told when an opening is placed
// (OpeningFrame), the check of what fits (SiteFit) and the window's detail (WindowDetail).
//
// The values, from the makers' published words (read 2026-12-31), no law's:
//   半外付サッシ (windows, 掃出し, 出入口): the frame 20 each side, 30 over and 40 under the opening (under: none at a floor); the
//     hole 5 more each side and over (チリ寸法 5). 一般社団法人日本サッシ協会「住宅サッシ／住宅出入り口商品「標準規格寸法」寸法設定と
//     標準規格について」2021 年 4 月改訂, p.8, p.9, p.11.
//   a product chosen (set_opening_sash): its own W・H round its w・h, the same gap.
//   a hinged inner door: the opening is its frame's outline (枠外寸法); the hole W+10, H+5. LIXIL 室内ドア 枠 取付け説明書 MAP-530.
//   an inner sliding or folding door, an inner window, an opening without a fitting, a bay window's hole, a wall whose kind is
//     not given: the opening itself (no published words read for them).
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/doc/Modeler.h"

namespace sbr::doc {

inline constexpr double kSashSideMm = 20.0, kSashHeadMm = 30.0, kSashFootMm = 40.0, kFrameGapMm = 5.0;

struct RoughOpening {
  double side = 0, head = 0, foot = 0;  // the frame's outline past the opening
  double gapSide = 0, gapHead = 0;      // the gap round the frame
  bool sash = false;                    // of an outer wall (規格の幅 are its widths)
  double aside() const { return side + gapSide; }
  double above() const { return head + gapHead; }
  double below() const { return foot; }
  bool any() const { return aside() > 1e-6 || above() > 1e-6 || below() > 1e-6; }
};
RoughOpening roughOpening(const Document& document, const Object& wall, const Modeler::OpeningInfo& opening);

// The widest standard width (規格の内法幅 w, 在来・関東間; the same document) not over `most`; 0: none.
double standardSashWidth(double most);
// 「柱の間 1,715 に入る窓の内のりの幅は 1,665 まで（規格の幅なら 1,650）」
std::string widthThatFits(double between, const RoughOpening& rough);

// An opening of the model whose frame has less room than it asks for between the parts that stand there now (kept or moved by
// hand, held by the grid, or made before this rule).
struct OpeningShort {
  ObjectId host;
  std::string opening;
  std::size_t index = 0;
  gp_Pnt at;                       // the middle of the opening's foot
  double head = 0, foot = 0;       // the まぐさ too low, the 窓台 too high by
  double sides = 0;                // the posts too near by, both sides together (0: each has its room)
  double shift = 0;                // the opening moved so much along (Z x its normal) has its room (sides == 0)
  double between = 0;              // from post to post, when both are there
  RoughOpening rough;
  std::vector<ObjectId> ids;       // the parts in its way
};
// `only`: read against these parts alone (those a frame made again keeps).
std::vector<OpeningShort> shortOpenings(const Document& document, const std::set<ObjectId>* only = nullptr);
}  // namespace sbr::doc
