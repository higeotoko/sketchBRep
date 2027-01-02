#pragma once

// Lane permitread2 (docs/lanes/permitread2.md, 例題E): a 採光補正係数 a person gave with no working is 「採光に有効な部分の面積及び
// その算出方法」 (施行規則 第1条の3 表二（九）) half said. Where the model has the two distances (the ★ of the 配置図 and the 立面図),
// the 採光・換気計算表 tells the factor they give beside the one used. Only for the factors at or under the model's (the safe side):
// one over it is inputDiffers' (要確認).

#include <string>

namespace sbr::doc {

class Document;

// One note for the 採光・換気計算表; empty when every factor is the model's own or the model gives none.
std::string givenDaylightFactorNote(const Document& document);

}  // namespace sbr::doc
