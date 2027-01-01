// Lane permitread3 (docs/lanes/permitread3.md): a section of a site in two 用途地域. 建築基準法施行規則 第1条の3 表二（二十七）（二十八）
// (e-Gov 325M50004000040_20261124_508M60000800088, read 2027-01-01) asks the 断面図 for 「用途地域の境界線」 beside 「各部分の高さの限度」:
// the line between the two stands on the section where the cut crosses it; where it does not, the zone the cut runs in is said.
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include <gp_Trsf.hxx>

#include "DrawingInternal.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Zoning.h"

namespace sbr::draw::detail {

std::vector<double> addZoneBorderOnSection(const doc::Document& document, const ViewSpec& spec, double groundV, double topV, View& view) {
  std::vector<double> crossings;
  if (spec.kind != ViewKind::Section || spec.withoutSite) return crossings;
  const doc::ZoneBorder border = doc::zoneBorder(document);
  if (!border.two) return crossings;
  if (!border.open.empty()) {
    view.calculationNotes.push_back("要確認：敷地が 2 つの用途地域にまたがるが、用途地域の境界線の位置が未入力なので、断面図に描いていない");
    return crossings;
  }
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  gp_Trsf toSection;
  toSection.SetTransformation(spec.frame);
  for (const auto& l : border.lines) {
    const gp_Pnt a = l[0].Transformed(toSection), b = l[1].Transformed(toSection);
    if ((a.Z() > 0) == (b.Z() > 0)) continue;
    const double u = a.X() + (b.X() - a.X()) * (a.Z() / (a.Z() - b.Z()));
    Item upright;
    upright.kind = Item::Kind::Line;
    upright.pen = Pen::Grid;
    upright.points = {gp_Pnt2d(u, groundV), gp_Pnt2d(u, topV)};
    upright.legend = "用途地域の境界線";
    view.items.push_back(std::move(upright));
    Item name;
    name.kind = Item::Kind::Text;
    name.pen = Pen::Text;
    name.text = "用途地域の境界線";
    name.height = 2.5;
    name.angle = M_PI / 2;
    name.hAlign = 0;  // over the line's end: beside it the sheet cut the line for the words, and the roof's pitch mark was under them
    name.vAlign = 1;
    name.points = {gp_Pnt2d(u, topV + 1.0 * sp)};
    view.items.push_back(std::move(name));
    crossings.push_back(u);
  }
  const doc::StraddledZones zones = doc::straddledZones(document);
  if (!crossings.empty()) {
    // Which zone is to the sheet's right of the line: by the way across it that the section's X runs.
    const gp_Dir x = spec.frame.XDirection();
    const int right = x.X() * border.toward[0] + x.Y() * border.toward[1] > 0 ? 1 : 0;
    view.calculationNotes.push_back("用途地域の境界線：" + border.text + "（配置図）。線の左は" + doc::useZoneName(zones.zone[1 - right]) + "、右は" +
                                    doc::useZoneName(zones.zone[right]));
  } else {
    const int part = border.side(spec.frame.Location()) > 0 ? 1 : 0;
    view.calculationNotes.push_back("用途地域の境界線（" + border.text + "）は、この断面を横切らない（配置図）。この断面は" + doc::useZoneName(zones.zone[part]) + "の部分");
  }
  return crossings;
}

}  // namespace sbr::draw::detail
