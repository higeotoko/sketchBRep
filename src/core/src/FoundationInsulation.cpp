// Lane energyfix (docs/lanes/energyfix.md, 2): see FoundationInsulation.h.
#include "sbr/doc/FoundationInsulation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SheetNotes.h"  // energyRegion
#include "ThicknessText.h"  // lane tablefix

namespace sbr::doc {
namespace {

using nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::string fixed(double v, int digits) {
  char text[32];
  std::snprintf(text, sizeof text, "%.*f", digits, v);
  return text;
}

double numberIn(const json& j, const char* key) {
  return j.contains(key) && j.at(key).is_number() ? j.at(key).get<double>() : 0.0;
}

// 土間床等の外周部分の基礎壁, 木造軸組構法 (告示第266号 1(2)ロ(イ)の表、国土交通省の告示本文 PDF、最終改正 令和6年告示第975号、
// 2026-12-06・2026-12-17 に読んだ: docs/lanes/sheetnotes.md, energydoc.md). Below 0: no value for the region (8).
double needOf(int region, bool other) {
  if (region > 7) return -1.0;
  return other ? (region <= 3 ? 1.2 : 0.5) : (region <= 3 ? 3.5 : 1.7);
}

}  // namespace

std::vector<FoundationStemInsulation> foundationStemInsulation(const Document& document) {
  std::vector<FoundationStemInsulation> out;
  const int region = energyRegion(document);
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "foundation_stem") continue;
    FoundationStemInsulation s;
    s.id = o.id;
    s.name = o.name;
    s.text = Modeler::insulationText(o);
    s.exposure = attr(o, "insulation_exposure");
    double made = 0.0;  // lane lawsafe1 E12: thickness ÷ λ, where an R is given too
    if (s.text.empty() && s.exposure.empty()) continue;
    if (!s.text.empty()) {
      const json j = json::parse(attr(o, "insulation"), nullptr, false);
      s.material = j.value("material", std::string());
      s.placement = j.value("placement", std::string());
      s.thickness = numberIn(j, "thickness_mm");
      if (const double r = numberIn(j, "resistance"); r > 0) {
        s.resistance = r;
        if (const double lambda = numberIn(j, "conductivity"); lambda > 0) made = s.thickness / 1000.0 / lambda;
      }
      else if (const double lambda = numberIn(j, "conductivity"); lambda > 0) s.resistance = s.thickness / 1000.0 / lambda;
    }
    if (region < 1 || region > 8) {
      s.need = "地域未入力";
      s.verdict = "未評価";
    } else {
      const double outside = needOf(region, false), other = needOf(region, true);
      const double need = s.exposure == "other" ? other : outside;
      s.need = need < 0 ? "基準なし" : "R≧" + fixed(need, 1);
      if (need < 0) s.verdict = "対象外";
      else if (s.text.empty()) s.verdict = "未入力";
      else if (s.resistance <= 0) s.verdict = "未評価";
      else if (s.resistance + 1e-9 >= need) s.verdict = "満たす";
      else s.verdict = s.exposure.empty() && s.resistance + 1e-9 >= other ? "要確認" : "不足";
      // The two disagree by over 5 % and the smaller falls short: which one is right is the person's to say.
      if (s.verdict == "満たす" && made > 0 && made < 0.95 * s.resistance && made + 1e-9 < need)
        s.verdict = "要確認（厚さ÷λ は R=" + fixed(made, 2) + "）";
    }
    out.push_back(std::move(s));
  }
  return out;
}

std::string foundationInsulationText(const Document& document) {
  std::vector<std::string> seen;
  std::string out;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "foundation_stem") continue;
    const std::string text = Modeler::insulationText(o);
    if (text.empty() || std::find(seen.begin(), seen.end(), text) != seen.end()) continue;
    seen.push_back(text);
    out += (out.empty() ? "" : "、") + text;
  }
  return out;
}

bool foundationInsulationForEarthOnly(const Document& document) {
  if (earthFloorsIn(document).empty()) return false;
  bool any = false;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "foundation_stem" || Modeler::insulationText(o).empty()) continue;
    any = true;
  }
  if (!any) return false;
  const EnvelopeInputs in = envelopeInputs(document);
  return in.foundation.any && in.foundation.scope == "earth";
}

std::string foundationInsulationWithScope(const Document& document) {
  const std::string text = foundationInsulationText(document);
  return text.empty() || !foundationInsulationForEarthOnly(document) ? text : text + "（土間床等のまわりだけ）";
}

std::optional<gp_Dir> intoEarthFloorAt(const Document& document, const gp_Pnt& at, double within) {
  std::optional<gp_Dir> out;
  double best = within;
  for (const EarthFloorShape& f : earthFloorsIn(document))
    for (std::size_t k = 0; k < f.outline.size(); ++k) {
      const gp_Pnt &a = f.outline[k], &b = f.outline[(k + 1) % f.outline.size()];
      const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), length = std::hypot(dx, dy);
      if (length < 1.0) continue;
      const double along = ((at.X() - a.X()) * dx + (at.Y() - a.Y()) * dy) / length;
      const double across = (-(at.X() - a.X()) * dy + (at.Y() - a.Y()) * dx) / length;
      if (along < 1.0 || along > length - 1.0 || std::abs(across) > best) continue;
      best = std::abs(across);
      out = gp_Dir(-dy / length, dx / length, 0);  // the outline runs counter-clockwise: its left is inside
    }
  return out;
}

std::vector<std::vector<std::string>> foundationInsulationRows(const Document& document) {
  std::vector<std::vector<std::string>> rows;
  std::vector<int> counts;
  for (const FoundationStemInsulation& s : foundationStemInsulation(document)) {
    const std::string part = s.exposure == "other"         ? "基礎壁（その他の部分）"
                             : s.exposure == "outside_air" ? "基礎壁（外気に接する部分）"
                                                           : "基礎壁（外気に接するかは未入力）";
    const std::string placed = s.placement == "fill" ? "（充填）" : s.placement == "outside" ? "（外張り）" : s.placement == "inside" ? "（内張り）" : "";
    std::vector<std::string> row = {part,
                                    s.text.empty() ? "断熱材の入力なし" : s.material + placed,
                                    s.text.empty() ? "" : thicknessText(s.thickness),
                                    s.resistance > 0 ? "R=" + fixed(s.resistance, 2) : "未入力",
                                    "",
                                    s.need,
                                    s.verdict};
    const auto same = std::find(rows.begin(), rows.end(), row);
    if (same == rows.end()) {
      rows.push_back(std::move(row));
      counts.push_back(1);
    } else {
      ++counts[static_cast<std::size_t>(same - rows.begin())];
    }
  }
  for (std::size_t i = 0; i < rows.size(); ++i) rows[i][4] = std::to_string(counts[i]);
  return rows;
}

}  // namespace sbr::doc
