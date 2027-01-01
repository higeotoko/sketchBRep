#include "sbr/doc/HeightGround.h"

#include <cmath>
#include <cstdio>

#include "sbr/doc/Document.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/Zoning.h"

namespace sbr::doc {

std::optional<double> absoluteHeightGroundZ(const Document& document) {
  if (const GroundLevelStudy ground = groundLevelStudy(document); ground.state == "算出" && ground.levelZ) return *ground.levelZ;
  if (const auto study = savedHeightStudy(document)) return study->groundZMm;
  if (const ShadowMeasure m = shadowMeasure(document); m.known) return m.groundZ;
  return std::nullopt;
}

std::optional<double> heightStudyGroundOverMm(const Document& document) {
  const auto study = savedHeightStudy(document);
  if (!study || !(study->neighbor || study->northRiseMm || study->district)) return std::nullopt;
  const GroundLevelStudy ground = groundLevelStudy(document);
  if (ground.state != "算出" || !ground.levelZ) return std::nullopt;
  const double over = study->groundZMm - *ground.levelZ;
  if (std::abs(over) <= 5.0) return std::nullopt;  // as height_ground_differs
  return over;
}

std::string heightStudyGroundNote(const Document& document) {
  const auto over = heightStudyGroundOverMm(document);
  if (!over) return {};
  const std::string mm = std::to_string(std::llround(std::abs(*over)));
  return "要確認：斜線の検討の地盤面（入力）は平均地盤面より " + mm + (*over > 0 ? " mm 高い（限度もその分高い）" : " mm 低い（限度もその分低い）");
}

std::string article56RestNote(const Document& document) {
  const SiteHeightConditions site = siteHeightConditions(document);
  const auto study = savedHeightStudy(document);
  const std::string& zone = site.zone;
  if (zone.empty() || (study && study->neighbor && study->northRiseMm)) return {};
  const ShadowMeasure measured = shadowMeasure(document);
  const std::optional<double> height = measured.known && !measured.groundUnknown ? measured.mostHeightMm() : std::nullopt;
  if (!height) return {};
  if (straddledZones(document).two) return "2 つの用途地域にまたがる：隣地斜線・北側斜線（法56条1項二号・三号）は部分ごと（工程 10「高さ制限との照合」）";  // lane twozones1
  const bool low = lowRiseResidentialZone(zone), mid = zone == "mid_high_1" || zone == "mid_high_2";
  char tall[48];
  std::snprintf(tall, sizeof tall, "最高の高さ %.3f m", *height / 1000.0);
  std::string out;
  const auto add = [&](const std::string& words) { out += (out.empty() ? "" : "。") + words; };
  if (!study || !study->neighbor) {
    const std::string name = "隣地斜線（法56条1項二号）：";
    // 20 m where the factor is 1.25, 31 m where 2.5 (a 特定行政庁 may choose for the first and for a place with no zone: the lower here).
    const bool residential = mid || zone == "residential_1" || zone == "residential_2" || zone == "quasi_residential" || zone == "none";
    const int rise = residential ? 20 : 31;
    if (low) add(name + "この用途地域には無し");
    else if (*height <= rise * 1000.0) add(name + tall + " ≦ 立上り " + std::to_string(rise) + " m なので掛からない");
    else add(name + "高さの検討に未入力");
  }
  if (!study || !study->northRiseMm) {
    if (low || mid) {
      const double rise = low ? 5000.0 : 10000.0;
      // The 高度地区's slant (drawn) under 立上り＋1.25×距離 at every distance: that one line holds both.
      const RegionHeightDistrict* rule = study && study->district ? heightDistrictByCode(site.district) : nullptr;
      bool under = rule && !rule->slant.empty();
      for (double d = 0; under && d <= 100000.0; d += 100.0) under = slantHeightAt(rule->slant, d) <= rise + 1.25 * d + 1e-6;
      if (*height <= rise) add("北側斜線（同三号）：" + std::string(tall) + " ≦ 立上り " + (low ? "5" : "10") + " m なので限度に届かない");
      else
        add(std::string("北側斜線（同三号、立上り ") + (low ? "5" : "10") + " m・勾配 1.25）：" +
            (under ? "高度地区の北側の斜線の方がどこでも低い" : "高さの検討に未入力"));
    } else {
      add("北側斜線（同三号）：この用途地域には無し");
    }
  }
  return out;
}

}  // namespace sbr::doc
