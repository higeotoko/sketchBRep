// Lane submitset (docs/lanes/submitset.md §9): a 特定木造建築物's plans in the application's set (提出用) show the beams over
// each storey, since its framing plans are not attached: 建築基準法施行規則 第1条の3 表二（一）令第3章第3節「特定木造建築物に
// 限る」の各階平面図 に明示すべき事項「構造耐力上主要な部分である部材の位置及び寸法並びに開口部の位置、形状及び寸法」
// (e-Gov 325M50004000040_20261124_508M60000800088, read 2026-12-17). The columns, walls and braces are on the plan already
// (docs/327・docs/340, the bracing marks); added here: the 床梁・小屋梁・登り梁 above the cut and below the next storey's cut,
// dashed as what is above the cut plane is drawn on a plan, each with its section (幅×せい) placed as the members' words
// (the leader, clear of the other words). The 胴差 and 桁 lie on the outer walls (their sections in the 仕様表).
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "DrawingInternal.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Recipe.h"

namespace sbr::draw::detail {
namespace {

std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

}  // namespace

const std::set<std::string>& beamsAboveRoles() {
  static const std::set<std::string> roles = {"floor_beam", "roof_beam", "sloped_beam"};
  return roles;
}

void addBeamsAbove(const doc::Document& document, const ViewSpec& spec, View& view) {
  if (spec.kind != ViewKind::Plan || !spec.beamsAboveTo || !spec.framingPreset.empty()) return;
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const double cutZ = spec.frame.Location().Z(), upTo = *spec.beamsAboveTo;
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt l = p.Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  // The sections as the take-off names them (105×240), by the member's id.
  std::map<std::string, std::string> sections;
  if (const auto taken = construction::takeOff(document, nlohmann::json{{"visible_only", !spec.includeHidden}}.dump())) {
    const auto report = nlohmann::json::parse(*taken, nullptr, false);
    if (report.is_object())
      for (const auto& part : report.value("parts", nlohmann::json::array()))
        if (const std::string role = part.value("role", std::string()); beamsAboveRoles().count(role) || role == "column" || role == "through_column")
          sections[part.value("id", std::string())] = part.value("section", std::string());
  }
  // The grid lines (world X of the x lines, world Y of the y lines; grids turned in plan are not named here).
  std::vector<std::pair<double, std::string>> gridX, gridY;
  for (const doc::Object& o : document.objects()) {
    const auto* node = std::get_if<doc::GroupNode>(&o.recipe.base);
    if (!node || !node->grid || (!spec.includeHidden && !document.isVisible(o.id))) continue;
    const gp_Trsf w = document.worldTransform(o);
    if (std::abs(gp::DX().Transformed(w).Y()) > 1e-6) continue;
    for (const doc::GridAxis& g : node->grid->x) gridX.push_back({gp_Pnt(g.offset, 0, 0).Transformed(w).X(), g.name});
    for (const doc::GridAxis& g : node->grid->y) gridY.push_back({gp_Pnt(0, g.offset, 0).Transformed(w).Y(), g.name});
  }
  const auto nearest = [](const std::vector<std::pair<double, std::string>>& lines, double at) -> std::string {
    const std::pair<double, std::string>* best = nullptr;
    for (const auto& l : lines)
      if (!best || std::abs(l.first - at) < std::abs(best->first - at)) best = &l;
    return best && std::abs(best->first - at) <= 100.0 ? best->second : std::string();
  };
  struct Beam {
    std::string section, where;
    std::array<double, 6> box{};  // lane sheeteyes2: x0, y0, z0, x1, y1, z1
    bool alongX = false;
  };
  std::vector<Beam> beams;
  for (const doc::Object& o : document.objects()) {
    const std::string role = attribute(o, "kind");
    if (!beamsAboveRoles().count(role) || o.shape.IsNull() || attribute(o, "display_only") == "true") continue;
    if (!spec.includeHidden && !document.isVisible(o.id)) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    if (z0 < cutZ || z0 >= upTo) continue;  // under the cut (seen as cut or below) or the next storey's
    Item outline;
    outline.kind = Item::Kind::Polyline;
    outline.pen = Pen::Hidden;
    outline.closed = true;
    outline.points = {uv(gp_Pnt(x0, y0, z0)), uv(gp_Pnt(x1, y0, z0)), uv(gp_Pnt(x1, y1, z0)), uv(gp_Pnt(x0, y1, z0))};
    outline.legend = "上部の床梁・小屋梁（破線）";
    view.items.push_back(std::move(outline));
    // Where it is, by the grid: the line it runs on and the lines at its two ends (Y4 通り X1〜X5).
    const bool alongX = x1 - x0 >= y1 - y0;
    const std::string on = alongX ? nearest(gridY, (y0 + y1) / 2) : nearest(gridX, (x0 + x1) / 2);
    const std::string from = alongX ? nearest(gridX, x0) : nearest(gridY, y0), to = alongX ? nearest(gridX, x1) : nearest(gridY, y1);
    std::string where = on.empty() ? std::string() : on + " 通り";
    if (!from.empty() && !to.empty()) where += (where.empty() ? "" : " ") + from + "〜" + to;
    const auto it = sections.find(o.id);
    beams.push_back({it == sections.end() ? std::string() : it->second, where, {x0, y0, z0, x1, y1, z1}, alongX});
  }
  // Lane permitread3: the columns this plan cuts, with their sections too (the same row of 表二（一）: 位置及び寸法; the legend had
  // their marks alone): what most of a kind have, and the others by the grid.
  {
    std::map<std::string, std::map<std::string, std::vector<std::string>>> columns;  // role -> section -> places
    for (const doc::Object& o : document.objects()) {
      const std::string role = attribute(o, "kind");
      if ((role != "column" && role != "through_column") || o.shape.IsNull() || attribute(o, "display_only") == "true") continue;
      if (!spec.includeHidden && !document.isVisible(o.id)) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      if (z0 > cutZ || z1 < cutZ) continue;
      const std::string gx = nearest(gridX, (x0 + x1) / 2), gy = nearest(gridY, (y0 + y1) / 2);
      const auto it = sections.find(o.id);
      columns[role][it == sections.end() || it->second.empty() ? std::string("断面不明") : it->second].push_back(
          gx.empty() || gy.empty() ? std::string("通り芯の外") : gx + "・" + gy);
    }
    std::string words;
    for (const auto& [role, name] : {std::pair<const char*, const char*>{"through_column", "通し柱"}, {"column", "管柱"}}) {
      const auto found = columns.find(role);
      if (found == columns.end()) continue;
      const auto& kinds = found->second;
      const auto most = std::max_element(kinds.begin(), kinds.end(), [](const auto& a, const auto& b) { return a.second.size() < b.second.size(); });
      words += (words.empty() ? "" : "、") + std::string(name) + " " + most->first;
      for (auto it = kinds.begin(); it != kinds.end(); ++it) {
        if (it == most) continue;
        std::string list;
        const std::set<std::string> places(it->second.begin(), it->second.end());
        for (const auto& w : places) list += (list.empty() ? "" : "、") + w;
        words += "（" + it->first + "：" + list + "）";
      }
    }
    if (!words.empty()) view.calculationNotes.push_back("柱の断面（mm）：" + words);
  }
  if (beams.empty()) return;
  // Lane sheeteyes2 (例題F: 「Y5 通り X3〜X5」 beside 「X2〜X4」「X4〜X5」 of the same line read as one beam written twice): a beam right
  // under another along the same line (a support of an upper column) is said to be the lower of the two.
  for (Beam& low : beams)
    for (const Beam& up : beams) {
      if (&low == &up || low.alongX != up.alongX || low.where.empty() || std::abs(up.box[2] - low.box[5]) > 5.0) continue;
      const double shareX = std::min(low.box[3], up.box[3]) - std::max(low.box[0], up.box[0]);
      const double shareY = std::min(low.box[4], up.box[4]) - std::max(low.box[1], up.box[1]);
      if ((low.alongX ? shareX : shareY) < 300.0 || (low.alongX ? shareY : shareX) < 10.0) continue;
      low.where += "（上の梁のすぐ下に重なる 2 段目）";
      break;
    }
  // The section most of them have (特記なき限り), and the others by where they are.
  std::map<std::string, int> counts;
  for (const Beam& b : beams)
    if (!b.section.empty()) ++counts[b.section];
  std::string usual;
  for (const auto& [section, n] : counts)
    if (usual.empty() || n > counts[usual]) usual = section;
  std::map<std::string, std::vector<std::string>> others;  // section -> places
  for (const Beam& b : beams)
    if (b.section != usual) {
      auto& places = others[b.section.empty() ? std::string("断面不明") : b.section];
      const std::string w = b.where.empty() ? std::string("位置は通り芯の外") : b.where;
      if (std::find(places.begin(), places.end(), w) == places.end()) places.push_back(w);
    }
  std::string note = "破線はこの階の上の床梁・小屋梁（構造耐力上主要な部分である部材の位置）。断面（幅×せい mm）は特記なき限り " +
                     (usual.empty() ? std::string("不明") : usual);
  for (const auto& [section, places] : others) {
    std::string list;
    for (const auto& w : places) list += (list.empty() ? "" : "、") + w;
    note += "、" + section + "：" + list;
  }
  note += "。胴差・桁は外壁の上にあり、断面は仕様表（施行規則 第1条の3 表二（一）、特定木造建築物の各階平面図）。";
  view.calculationNotes.push_back(note);
}

}  // namespace sbr::draw::detail
