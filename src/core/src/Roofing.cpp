#include "sbr/doc/Roofing.h"

#include <algorithm>

#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/RoofLayers.h"

namespace sbr::doc {
namespace {
bool has(const std::string& words, const char* part) { return words.find(part) != std::string::npos; }
}  // namespace

std::string roofingKind(const std::string& words) {
  if (has(words, "スレート")) return "化粧スレート";
  if (has(words, "瓦")) return "瓦";
  for (const char* metal : {"金属", "鋼板", "ガルバリウム", "ガルバ", "銅板", "ステンレス", "トタン", "アルミ", "チタン"})
    if (has(words, metal)) return "金属板";
  return "";
}

std::string roofingWay(const std::string& words) {
  if (has(words, "立平") || has(words, "縦葺")) return "立平";
  if (has(words, "横葺") || has(words, "段葺") || has(words, "一文字")) return "横葺";
  return "";
}

RoofingText roofingText(const Document& document, const std::vector<const Object*>& roofs) {
  std::vector<const Object*> all = roofs;
  if (all.empty())
    for (const Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind != o.attributes.end() && kind->second == "roof") all.push_back(&o);
    }
  std::vector<std::string> built;  // the build-ups' roofings, each once
  for (const Object* roof : all)
    if (const construction::RoofType* t = roof ? roofTypeOf(*roof) : nullptr)
      if (std::find(built.begin(), built.end(), t->roofing) == built.end()) built.push_back(t->roofing);
  std::string joined;
  for (const auto& b : built) joined += (joined.empty() ? "" : "・") + b;
  const std::string given = structuralSpecsOf(document).roofing;
  if (given.empty() && built.empty()) return {"未入力（構造の仕様、又は屋根の構成）", "未入力", ""};
  if (built.empty()) return {given, "入力済み", ""};
  if (given.empty()) return {joined + "（屋根の構成から）", "入力済み", ""};
  const std::string kind = roofingKind(given), way = roofingWay(given);
  std::string differs;
  bool unknown = kind.empty();
  for (const auto& b : built) {
    const std::string k = roofingKind(b), w = roofingWay(b);
    if (k.empty()) unknown = true;
    else if (!kind.empty() && (k != kind || (!way.empty() && !w.empty() && w != way)))
      differs += (differs.empty() ? "" : "・") + b;
  }
  if (!differs.empty())
    return {given + "（構造の仕様）", "要確認",
            "屋根の構成のふき材「" + differs + "」が、構造の仕様の「" + given + "」と食い違います。どちらかを直します"};
  if (unknown)
    return {given + "（構造の仕様）", "要確認",
            "構造の仕様の「" + given + "」と屋根の構成の「" + joined + "」が同じ種別か、言葉から読めません。確かめます"};
  return {given + "（構造の仕様。屋根の構成「" + joined + "」と合う）", "入力済み", ""};
}
}  // namespace sbr::doc
