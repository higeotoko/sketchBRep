#include "sbr/doc/Roofing.h"

#include <algorithm>
#include <cstdio>

#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"  // docs/lanes/kanto2.md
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

std::string tileShapeLabel(const std::string& code) {
  if (code == "J" || code == "S" || code == "F") return code + " 形";
  return "";
}

TileFastening tileFastening(const Document& document, const Object& roof) {
  TileFastening out;
  const construction::RoofType* t = roofTypeOf(roof);
  if (!t || roofingKind(t->roofing) != "瓦") return out;
  out.tile = true;
  const auto attr = [&](const char* key) {
    const auto it = roof.attributes.find(key);
    return it == roof.attributes.end() ? std::string() : it->second;
  };
  const std::string shape = attr("tile_shape"), nails = attr("tile_nails");
  const Region* region = regionOf(document);
  const SiteWind wind = siteWind(document);  // docs/lanes/kanto2.md: the part of the city where V0 differs
  out.v0 = wind.v0;
  const std::string basis = "（告示109号 第1 第3号ニ）";
  char v[32];
  std::snprintf(v, sizeof v, "%.0f", out.v0);
  const std::string v0 = std::string("V0＝") + v + " m/s";
  if (out.v0 <= 0) {
    out.state = "要確認";
    out.text = (wind.missing.empty() ? (region ? region->name : std::string("この敷地の市町村")) +
                                           "の基準風速 V0（平成12年建設省告示第1454号 第2）が地域のデータに無く"
                                     : wind.missing) +
               "、平部の桟瓦をフックなどで組み合わせるかを決めて"
               "いません（V0 が 38 m/s 以上、又は 32 m/s 以上で F 形の桟瓦を 2 本以上のくぎ等で緊結しない時に要る）。";
    out.line = "平部：桟瓦をくぎ等で緊結。V0 未確認（組み合わせの要否は未確認）" + basis;
    return out;
  }
  const std::string where = (region ? region->name + (wind.part.empty() ? std::string() : "（" + wind.part + "）") + "　" : std::string()) + v0 + "（" +
                            (region && !region->wind.source.citation.empty() ? region->wind.source.citation : std::string("告示1454号 第2")) + "）";
  if (out.v0 >= 38.0 - 1e-9) {
    out.state = "要確認";
    out.text = where + "：38 m/s 以上なので、平部の桟瓦をくぎ等で緊結し、隣の桟瓦とフックなどで構造耐力上有効に組み合わせます。"
               "組み合わせる瓦（防災瓦など）かを製品の仕様で確かめます。";
    out.line = "平部：桟瓦をくぎ等で緊結＋フック等で組み合わせ（" + v0 + "）" + basis;
    return out;
  }
  if (out.v0 >= 32.0 - 1e-9) {
    if (shape.empty()) {
      out.state = "要確認";
      out.text = where + "：32 m/s 以上 38 m/s 未満。F 形の桟瓦なら、2 本以上のくぎ等で緊結するか、フックなどで組み合わせます。瓦の形"
                 "（J・S・F）が未入力です（屋根のプロパティの「瓦の形」、AI は set_roof_tiles）。";
      out.line = "平部：桟瓦をくぎ等で緊結（" + v0 + "。F 形は 2 本以上のくぎ等又はフック等）" + basis;
    } else if (shape != "F") {
      out.state = "参考値内";
      out.text = where + "：32 m/s 以上 38 m/s 未満で " + tileShapeLabel(shape) + "の桟瓦なので、平部はくぎ等で緊結（組み合わせは要りません）。";
      out.line = "平部：" + tileShapeLabel(shape) + "桟瓦をくぎ等で緊結（" + v0 + "）" + basis;
    } else if (nails == "2") {
      out.state = "参考値内";
      out.text = where + "：F 形の桟瓦を 2 本以上のくぎ等で緊結するので、フックなどの組み合わせは要りません。";
      out.line = "平部：F 形桟瓦を 2 本以上のくぎ等で緊結（" + v0 + "）" + basis;
    } else {
      out.state = "要確認";
      out.text = where + "：F 形の桟瓦" + (nails.empty() ? std::string("（平部のくぎ等の本数が未入力）") : std::string("を 1 本のくぎ等で緊結")) +
                 "。2 本以上のくぎ等で緊結するか、隣の桟瓦とフックなどで構造耐力上有効に組み合わせます（製品の仕様で確かめます）。"
                 "2 本以上で留めるなら、屋根のプロパティの「平部のくぎ等」を「2 本以上」にします。";
      out.line = "平部：F 形桟瓦をくぎ等で緊結＋フック等で組み合わせ（" + v0 + "。2 本以上のくぎ等なら不要）" + basis;
    }
    return out;
  }
  out.state = "参考値内";
  out.text = where + "：32 m/s 未満なので、平部はくぎ等で緊結（組み合わせは要りません）。";
  out.line = "平部：桟瓦をくぎ等で緊結（" + v0 + "）" + basis;
  return out;
}
}  // namespace sbr::doc
