#include "sbr/doc/OtherColumns.h"

#include <algorithm>
#include <cstdlib>

#include <nlohmann/json.hpp>

#include "DrawingInternal.h"
#include "PrecutTables.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {
namespace {
constexpr char kUngiven[] = "未入力（構造の仕様「耐力壁の付かない柱の柱頭・柱脚」、又は柱の端ごとの接合金物で入れる）";
constexpr char kArticle[] = "令第47条第1項";

std::string marksOf(const std::map<std::string, int>& marks) {
  std::string out;
  for (const auto& [mark, n] : marks) out += (out.empty() ? "" : "、") + mark + " " + std::to_string(n);
  return out;
}
}  // namespace

OtherColumnJoints otherColumnJoints(const Document& document) {
  OtherColumnJoints out;
  const auto made = construction::columnNValues(document);
  if (!made) return out;
  const nlohmann::json n = nlohmann::json::parse(*made, nullptr, false);
  if (!n.is_object()) return out;
  const nlohmann::json others = n.value("others", nlohmann::json::array());
  for (const auto& c : others) {
    OtherColumnJoints::Column column;
    column.floor = c.value("floor", std::string());
    column.floorId = c.value("floor_id", std::string());
    column.number = c.value("number", 0);
    column.x = c.at("at").at(0).get<double>();
    column.y = c.at("at").at(1).get<double>();
    const nlohmann::json put = c.value("installed", nlohmann::json::object());
    for (const bool head : {true, false}) {
      const char* end = head ? "head" : "foot";
      if (!put.contains(end)) continue;  // a through column's continuous end
      if (put.at(end).is_string()) {
        ++(head ? out.heads : out.feet)[put.at(end).get<std::string>()];
      } else {
        column.open.push_back(head ? "柱頭" : "柱脚");
        ++(head ? out.openHeads : out.openFeet);
      }
    }
    out.columns.push_back(std::move(column));
  }
  if (!out.columns.empty()) out.given = structuralSpecsOf(document).otherColumnJoint;
  return out;
}

std::string otherColumnNote(const Document& document, const std::string& floorId) {
  const OtherColumnJoints all = otherColumnJoints(document);
  std::string numbers;
  int count = 0;
  bool open = false;
  for (const auto& c : all.columns) {
    if (!floorId.empty() && c.floorId != floorId) continue;
    ++count;
    open = open || !c.open.empty();
    numbers += (numbers.empty() ? "" : "・") + std::to_string(c.number);
  }
  if (count == 0) return {};
  std::string text = "耐力壁の付かない柱 " + std::to_string(count) + " 本" + (floorId.empty() ? std::string() : "（柱番号 " + numbers + "）") +
                     "は N値計算の対象外。柱頭・柱脚の留め方（" + kArticle + "）：";
  const bool some = !all.heads.empty() || !all.feet.empty();
  if (open) text += (all.given.empty() ? std::string(kUngiven) : all.given) + (some ? "。柱の端ごとに入れた所はその接合方法（接合金物の一覧）" : "");
  else text += "柱の端ごとに入れた接合方法（接合金物の一覧）";
  return text + "。";
}

std::vector<std::vector<std::string>> otherColumnRows(const Document& document) {
  std::vector<std::vector<std::string>> out;
  const OtherColumnJoints all = otherColumnJoints(document);
  if (all.columns.empty()) return out;
  std::map<std::string, std::string> names;
  for (const auto& m : construction::jointMethods()) names[m.mark] = m.name;
  const std::string why = std::string("N値計算の対象外の柱（") + kArticle + "）";
  for (const bool head : {true, false}) {
    const std::string part = std::string(head ? "柱頭" : "柱脚") + "（耐力壁の付かない柱）";
    for (const auto& [mark, n] : head ? all.heads : all.feet)
      out.push_back({part, mark + " " + names[mark] + "、又はこれらと同等以上の接合方法", std::to_string(n), "柱の端ごとの入力", why});
    if (const int open = head ? all.openHeads : all.openFeet)
      out.push_back({part, all.given.empty() ? std::string("留め方 未入力") : all.given, std::to_string(open),
                     all.given.empty() ? kUngiven : "構造の仕様の入力", why});
  }
  return out;
}

std::vector<std::vector<std::string>> holdDownBoltRows(const Document& document) {
  std::map<std::string, std::string> names;
  for (const auto& m : construction::jointMethods()) names[m.mark] = m.abbreviation;
  std::map<std::string, std::vector<std::string>> places;
  int bolts = 0;
  const auto holds = draw::detail::holdDownColumns(document);
  for (const auto& h : holds) {
    if (!h.firstStorey || !h.foot) continue;
    const std::string& name = names[h.mark];
    int each = 1;  // one bolt for each metal at the foot (「HD-B15×2」 is two)
    if (const auto at = name.rfind("×"); at != std::string::npos) each = std::max(1, std::atoi(name.c_str() + at + std::string("×").size()));
    bolts += each;
    places[h.mark + (name.empty() ? "" : " " + name)].push_back(gridPlace(document, h.x, h.y));
  }
  std::vector<std::vector<std::string>> out;
  const AnchorSpec anchor = anchorSpecOf(document);  // lane jointdraw1
  const std::string row = "アンカーボルト M" + std::to_string(static_cast<int>(anchor.holdDia)) + kHoldDownBoltRow;
  std::string where;
  for (const auto& [mark, at] : places) {
    where += (where.empty() ? "" : "／") + mark + "：";
    for (std::size_t k = 0; k < at.size(); ++k) where += (k ? "、" : "") + at[k];
  }
  if (bolts > 0)
    out.push_back({"1階の柱脚と基礎", row, std::to_string(bolts), "製品 未入力。" + anchor.holdWords(),
                   kHoldDownBoltPlace + std::string("（金物の略称の「×2」は 1 本の柱に 2 本）。") + where});
  // Lane codereview4: the columns whose N value is not evaluated are not counted: said, not left out of the order.
  if (const std::string open = draw::detail::openHoldDownWords(document, holds); !open.empty())
    out.push_back({"1階の柱脚と基礎", row, "未評価", "金物が決まっていない", "要確認：" + open + "。本数に入れていない"});
  return out;
}
}  // namespace sbr::doc
