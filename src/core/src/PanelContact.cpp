#include "sbr/PanelContact.h"

#include <Bnd_Box.hxx>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include "sbr/geom/Measure.h"

namespace sbr::construction {
namespace {
const std::vector<std::pair<std::string, std::string>>& parts() {
  static const std::vector<std::pair<std::string, std::string>> all = {
      {"column", "柱"},       {"through_column", "通し柱"}, {"stud", "間柱"},     {"sill", "土台"},          {"rim_beam", "胴差"},
      {"floor_beam", "床梁"}, {"eave_beam", "桁"},          {"roof_beam", "小屋梁"}, {"panel_blocking", "受け材"}};
  return all;
}
std::string attr(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.1f", v);
  std::string s = text;
  if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
  return s;
}
}  // namespace

const char* const kPanelContactBasis =
    "昭和56年建設省告示第1100号 第一 第一号・第二号（柱及び間柱並びにはり、けた、土台その他の横架材の片面に打ち付けた壁）。離れてよい寸法は告示に無い";

std::string panelMemberName(const std::string& role) {
  for (const auto& [key, name] : parts())
    if (key == role) return name;
  return role;
}

std::vector<PanelGap> panelGaps(const doc::Document& d, const doc::ObjectId& scope) {
  std::vector<PanelGap> out;
  struct Part {
    const doc::Object* object;
    Bnd_Box box;
    std::string role;
  };
  std::vector<const doc::Object*> sheets;
  for (const auto& o : d.objects())
    if (attr(o, "kind") == "wall_panel" && !o.isContainer() && (scope.empty() || d.isAncestor(scope, o.id))) sheets.push_back(&o);
  if (sheets.empty()) return out;
  std::vector<Part> members;
  for (const auto& o : d.objects()) {
    const std::string role = attr(o, "kind");
    if (o.isContainer() || attr(o, "material_class") != "timber" || panelMemberName(role) == role) continue;
    members.push_back({&o, d.worldBounds(o), role});
  }
  for (const doc::Object* sheet : sheets) {
    const std::string wall = attr(*sheet, "bearing_wall");
    double x = 0, y = 0, z = 0;
    if (const std::string at = attr(*sheet, "panel_start"); at.empty() || std::sscanf(at.c_str(), "%lf,%lf,%lf", &x, &y, &z) != 3) continue;
    // In the sheet's own axes: X along it, Y through it, Z up.
    const gp_Trsf into = d.worldTransform(*sheet).Inverted();
    const auto boxOf = [&](const doc::Object& o) { return geom::exactBounds(d.worldShape(o).Moved(TopLoc_Location(into))); };
    const Bnd_Box own = boxOf(*sheet);
    if (own.IsVoid()) continue;
    const gp_Pnt lo = own.CornerMin(), hi = own.CornerMax();
    const double line = gp_Pnt(x, y, z).Transformed(into).Y(), middle = (lo.Y() + hi.Y()) / 2;
    if (std::abs(line - middle) < 1) continue;  // moved onto the wall's line: no back to tell
    const bool above = line > middle;           // the timbers are on its +Y side
    Bnd_Box about = d.worldBounds(*sheet);
    about.Enlarge(150);
    for (const Part& m : members) {
      if (m.box.IsVoid() || about.IsOut(m.box)) continue;
      const Bnd_Box box = boxOf(*m.object);
      if (box.IsVoid()) continue;
      const gp_Pnt a = box.CornerMin(), b = box.CornerMax();
      if (std::min(b.X(), hi.X()) - std::max(a.X(), lo.X()) < 1 || std::min(b.Z(), hi.Z()) - std::max(a.Z(), lo.Z()) < 1) continue;
      const bool upright = b.Z() - a.Z() > std::max(b.X() - a.X(), b.Y() - a.Y());
      if (!upright && b.Y() - a.Y() > b.X() - a.X() && b.Y() - a.Y() > 200) continue;  // it runs across the wall: not one it is nailed along
      const bool ownPart = m.role == "panel_blocking" && !wall.empty() && attr(*m.object, "bearing_wall") == wall;
      if (!ownPart && (line < a.Y() - 1 || line > b.Y() + 1)) continue;  // another wall's
      if (m.role == "panel_blocking" && !ownPart) continue;
      // (a 受け材 of the wall's other face is on that face's side)
      if (ownPart && attr(*m.object, "panel_support") == "floor_receiver" && attr(*m.object, "panel_face") != attr(*sheet, "panel_face")) continue;
      const double gap = above ? a.Y() - hi.Y() : lo.Y() - b.Y();
      if (gap > kPanelGapTold) out.push_back({sheet->id, m.object->id, wall, m.role, gap});
    }
  }
  return out;
}

std::string panelGapWords(const std::vector<PanelGap>& gaps) {
  // one distance (to 0.1 mm), its roles: 「柱・間柱から 7.5 mm」
  std::map<std::string, std::set<std::string>> by;
  std::map<std::string, double> size;
  for (const auto& g : gaps) by[mm(g.gap)].insert(g.role), size[mm(g.gap)] = g.gap;
  std::vector<std::string> order;
  for (const auto& [text, roles] : by) order.push_back(text);
  std::sort(order.begin(), order.end(), [&](const auto& l, const auto& r) { return size[l] > size[r]; });
  std::string out;
  for (const auto& text : order) {
    std::string names;
    for (const auto& [role, name] : parts())
      if (by[text].count(role)) names += (names.empty() ? "" : "・") + name;
    out += (out.empty() ? "" : "、") + names + "から " + text + " mm";
  }
  return out;
}

std::string panelGapRemedy() {
  return "直し方：外周は、横架材（土台・胴差・桁）の外の面を柱の外の面にそろえて作り直します（「木造架構を作成・作り直し」の窓の「外周の横架材」。AI は align_outer_beams）。"
         "室内の側の面と間仕切りは、柱・間柱と横架材の幅を同じにします";
}

}  // namespace sbr::construction
