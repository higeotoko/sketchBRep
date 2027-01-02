// Lane fitout1 (docs/lanes/fitout1.md): the 造作 where no view draws them: the 下地 behind them in plan, what is high on the walls
// on the 天井伏図, the 手すり・柵 on the 断面詳細図; and their words for the 造作の図 and the 造作表.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>

#include "sbr/doc/Furnishing.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The width of 下地 behind it as a heavy broken line in its wall; none unless its width is given.
std::vector<draw::Item> backingInPlan(const FurnishingInfo& f, double unit, const std::function<gp_Pnt2d(const gp_Pnt&)>& uv);
// 「造1・造3」: those whose wall needs 下地 and whose part is not given; "" with none.
std::string backingNotGiven(const std::vector<FurnishingInfo>& of);
// 「幅 900・床から 1,000〜1,300」, 「範囲 未入力」.
std::string backingRangeWords(const FurnishingSpec& spec);

// On the 天井伏図: the curtain rails, the 物干し金物 and what of the small things reaches 1,800 mm up, dashed, with their marks. The
// items are added to `view` and to `marks` (what the words after them keep clear of).
void addCeilingFurnishings(const Document& document, double floor, double next, double unit, const std::function<gp_Pnt2d(const gp_Pnt&)>& uv,
                           draw::View& view, std::vector<draw::Item>& marks);

// On the 断面詳細図: the 手すり・柵 the section cuts, and those ahead of it in the room it cuts.
void addSectionGuards(const Document& document, draw::View& view);

// 「棚板 可動」「引出し 3 段（右）」「縦格子 9 本（芯々 180）」 …, what of them is not given said so.
std::vector<std::string> furnishingInsideWords(const FurnishingSpec& spec);
// Beside the 1,100 of 令第126条第1項, the one height of a rail this application has a rule for; "" with no 手すり・柵.
std::string guardHeightNote(const std::vector<FurnishingInfo>& of);
}  // namespace sbr::doc
