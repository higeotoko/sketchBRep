#include "sbr/doc/OpeningFrame.h"
#include "KeptArguments.h"  // lane fuzz1

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepBndLib.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Ax2.hxx>
#include <nlohmann/json.hpp>
#include "sbr/ConstructionGuide.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"

namespace sbr::doc {
namespace {
std::string kindOf(const Object& o) {
  const auto it = o.attributes.find("kind");
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string keyOf(const Object& o) {
  const auto it = o.attributes.find("frame_key");
  return it == o.attributes.end() ? o.name : it->second;
}
bool isFrameMember(const std::string& kind) { return kind == "column" || kind == "through_column" || kind == "brace"; }
std::string mmText(double v) {
  const long long n = std::llround(std::abs(v));
  std::string digits = std::to_string(n);
  for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
  return digits;
}
}  // namespace

OpeningFrameProbe::OpeningFrameProbe(const Document& document, const ObjectId& wall, const gp_Dir& normal, double bottom,
                                     double top, bool members)
    : normal_(normal.X(), normal.Y(), 0.0), u_(gp::DZ().Crossed(gp_Dir(normal.X(), normal.Y(), 0.0))) {
  const Object* host = document.find(wall);
  if (!host || top - bottom < 1.0) return;
  const TopoDS_Shape shape = document.worldShape(*host);
  // The wall's thickness along the normal and the face's extent along it.
  double n0 = 1e300, n1 = -1e300;
  std::vector<gp_Pnt> points;
  for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
    points.push_back(p);
    const double n = gp_Vec(p.XYZ()).Dot(gp_Vec(normal_));
    n0 = std::min(n0, n);
    n1 = std::max(n1, n);
  }
  if (points.empty() || n1 - n0 < 1.0) return;
  u0_ = 1e300;
  u1_ = -1e300;
  for (const gp_Pnt& p : points)
    if (std::abs(gp_Vec(p.XYZ()).Dot(gp_Vec(normal_)) - n1) < 1.0) {
      u0_ = std::min(u0_, along(p));
      u1_ = std::max(u1_, along(p));
    }
  if (u1_ - u0_ < 1.0) return;
  readGridLines(document);  // lane persona1b (F-16)
  if (!members) return;
  // The band of the wall at the opening's height (a little beyond the face's ends: a corner column).
  const double margin = 300.0;
  const gp_Pnt origin = gp_Pnt(0, 0, 0)
                            .Translated(gp_Vec(u_) * (u0_ - margin) + gp_Vec(normal_) * n1 + gp_Vec(0, 0, 1) * bottom);
  const TopoDS_Shape band =
      BRepPrimAPI_MakeBox(gp_Ax2(origin, gp::DZ(), u_), u1_ - u0_ + 2 * margin, n1 - n0, top - bottom).Shape();
  Bnd_Box bandBox;
  BRepBndLib::Add(band, bandBox);
  for (const Object& o : document.objects()) {
    const std::string kind = kindOf(o);
    if (!isFrameMember(kind) || o.shape.IsNull()) continue;
    const TopoDS_Shape member = document.worldShape(o);
    Bnd_Box box;
    BRepBndLib::Add(member, box);
    if (box.IsVoid() || box.IsOut(bandBox)) continue;
    KeptArguments<BRepAlgoAPI_Common> common(member, band);
    if (!common.IsDone() || common.HasErrors() || geom::volume(common.Shape()) < 1.0) continue;
    double a = 1e300, b = -1e300;
    for (TopExp_Explorer v(common.Shape(), TopAbs_VERTEX); v.More(); v.Next()) {
      const double s = along(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())));
      a = std::min(a, s);
      b = std::max(b, s);
    }
    if (b - a < 0.5) continue;
    members_.push_back({o.id, kind, keyOf(o), a, b});
  }
  // Lane gridframe: no frame in the model at all -> the columns foretold from the grid.
  if (members_.empty()) {
    bool anyFrame = false;
    for (const Object& o : document.objects())
      if (isFrameMember(kindOf(o))) { anyFrame = true; break; }
    if (!anyFrame) foretell(document, (n0 + n1) / 2, (n1 - n0) / 2);
  }
  std::sort(members_.begin(), members_.end(), [](const auto& l, const auto& r) { return l.from < r.from; });
}

// The wall's middle plane is at `middle` along the normal, `half` its half thickness. For each structural grid with a
// line along the wall inside its thickness: the other family's lines crossing the face's length are where a column
// will stand.
void OpeningFrameProbe::foretell(const Document& document, double middle, double half) {
  double width = 105.0;
  try {
    const auto& patches = document.settings().constructionOverrides;
    const auto patch = patches.find("timber");
    const std::string overrides = patch == patches.end() ? "{}" : patch->second;
    const auto guide = nlohmann::json::parse(construction::guideData("timber", overrides));
    width = construction::section(guide.at("roles").at("entries").at("column").at("default_section").get<std::string>(), overrides).width;
  } catch (const std::exception&) {
  }
  for (const Object& o : document.objects()) {
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (!group || !group->grid) continue;
    const gp_Trsf world = document.worldTransform(o);
    // family 0: the x lines (along the group's Y at x = offset); family 1: the y lines (along X at y = offset).
    const auto lineOf = [&](int family, double offset) {
      const gp_Pnt p = (family == 0 ? gp_Pnt(offset, 0, 0) : gp_Pnt(0, offset, 0)).Transformed(world);
      const gp_Vec d = (family == 0 ? gp_Vec(0, 1, 0) : gp_Vec(1, 0, 0)).Transformed(world);
      return std::make_pair(p, d);
    };
    for (int family = 0; family < 2; ++family) {
      const auto& own = family == 0 ? group->grid->x : group->grid->y;
      const auto& other = family == 0 ? group->grid->y : group->grid->x;
      bool onLine = false;
      for (const GridAxis& a : own) {
        const auto [p, d] = lineOf(family, a.offset);
        if (std::abs(d.Dot(gp_Vec(normal_))) > 1e-6 * d.Magnitude()) continue;  // not along the wall
        if (std::abs(gp_Vec(p.XYZ()).Dot(gp_Vec(normal_)) - middle) <= half + 1.0) onLine = true;
      }
      if (!onLine) continue;
      for (const GridAxis& a : other) {
        const auto [p, d] = lineOf(1 - family, a.offset);
        const double across = d.Dot(gp_Vec(normal_));
        if (std::abs(across) < 1e-6 * d.Magnitude()) continue;
        const double t = (middle - gp_Vec(p.XYZ()).Dot(gp_Vec(normal_))) / across;
        const double s = along(p.Translated(d * t));
        if (s < u0_ - 1.0 || s > u1_ + 1.0) continue;
        bool known = false;
        for (const OpeningFrameMember& m : members_) known = known || std::abs((m.from + m.to) / 2 - s) < 1.0;
        if (!known) members_.push_back({o.id, "grid_column", a.name, s - width / 2, s + width / 2});
      }
    }
  }
  foretold_ = !members_.empty();
}

// Lane persona1b (F-16): every structural grid's lines that cross the face's run (not along it), where they cross it.
void OpeningFrameProbe::readGridLines(const Document& document) {
  for (const Object& o : document.objects()) {
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (!group || !group->grid) continue;
    const gp_Trsf world = document.worldTransform(o);
    for (int family = 0; family < 2; ++family)
      for (const GridAxis& a : family == 0 ? group->grid->x : group->grid->y) {
        const gp_Pnt p = (family == 0 ? gp_Pnt(a.offset, 0, 0) : gp_Pnt(0, a.offset, 0)).Transformed(world);
        const gp_Vec d = (family == 0 ? gp_Vec(0, 1, 0) : gp_Vec(1, 0, 0)).Transformed(world);
        const double across = d.Dot(gp_Vec(u_));
        // Only lines square to the wall (a 910 grid's lines across it); a line along the wall or slanting is not a mark.
        if (std::abs(across) > 1e-3 * d.Magnitude()) continue;
        const double s = along(p);
        if (s < u0_ - 1.0 || s > u1_ + 1.0) continue;
        gridLines_.emplace_back(s, a.name);
      }
  }
  std::sort(gridLines_.begin(), gridLines_.end());
}

double OpeningFrameProbe::along(const gp_Pnt& p) const { return gp_Vec(p.XYZ()).Dot(gp_Vec(u_)); }

std::string OpeningFrameProbe::directionName() const {
  if (std::abs(u_.X()) > 0.99) return "X 方向に";
  if (std::abs(u_.Y()) > 0.99) return "Y 方向に";
  return "壁に沿って";
}
double OpeningFrameProbe::axisSign() const {
  if (std::abs(u_.X()) > 0.99) return u_.X() > 0 ? 1.0 : -1.0;
  if (std::abs(u_.Y()) > 0.99) return u_.Y() > 0 ? 1.0 : -1.0;
  return 1.0;
}

OpeningFrameCheck OpeningFrameProbe::check(double centre, double width, const std::vector<std::pair<double, double>>& taken, const RoughOpening& rough) const {
  OpeningFrameCheck out;
  out.frame = !members_.empty();
  if (members_.empty() || width < 1.0) return out;
  const double lo = centre - width / 2, hi = centre + width / 2, tol = 1.0;
  for (const OpeningFrameMember& m : members_)
    if (m.to > lo + tol && m.from < hi - tol) out.inOpening.push_back(m);
  // The clear bays: the face less the members and the other openings.
  std::vector<std::pair<double, double>> occupied;
  for (const OpeningFrameMember& m : members_) occupied.emplace_back(m.from, m.to);
  for (const auto& t : taken) occupied.push_back(t);
  std::sort(occupied.begin(), occupied.end());
  double from = u0_;
  std::vector<std::pair<double, double>> gaps;
  for (const auto& [a, b] : occupied) {
    if (a > from) gaps.emplace_back(from, std::min(a, u1_));
    from = std::max(from, b);
  }
  if (u1_ > from) gaps.emplace_back(from, u1_);
  std::vector<std::pair<double, std::pair<double, double>>> fits;  // (shift, bay)
  for (const auto& [a, b] : gaps) {
    if (b - a < width - tol) continue;
    const double first = a + width / 2, last = std::max(first, b - width / 2);
    fits.push_back({std::clamp(centre, first, last) - centre, {a, b}});
  }
  std::sort(fits.begin(), fits.end(), [](const auto& l, const auto& r) { return std::abs(l.first) < std::abs(r.first); });
  for (const auto& f : fits) out.bays.push_back(f.second);
  if (!fits.empty()) out.shift = fits.front().first;
  if (out.inOpening.empty()) {
    double left = -1e300, right = 1e300;  // lane roughopen1: the columns beside it
    for (const OpeningFrameMember& m : members_)
      if (m.kind != "brace") {
        if (m.to <= lo + tol) left = std::max(left, m.to);
        if (m.from >= hi - tol) right = std::min(right, m.from);
      }
    const double a = rough.aside() - (lo - left), b = rough.aside() - (right - hi);
    if (rough.aside() <= 0 || std::max(a, b) < 0.6) return out;
    out.between = right - left;
    const std::string what = foretold_ ? "柱が立つ通り芯" : "柱";
    if (a + b > 0.6) {
      out.roomNote = "枠（外形とすき間、片側 " + mmText(rough.aside()) + "）が両脇の" + what + "に掛かります。" + widthThatFits(out.between, rough) + "。";
    } else {
      const double s = (a > b ? 1 : -1) * std::ceil(std::max(a, b) - 1e-6) * axisSign();
      out.roomNote = "枠（外形とすき間、片側 " + mmText(rough.aside()) + "）が" + what + "に掛かります。" + directionName() + " " + (s > 0 ? "+" : "-") + mmText(s) + " mm 動かすと入ります。";
    }
    return out;
  }
  if (foretold_) {  // lane gridframe: said as a forecast
    std::string names;
    for (const OpeningFrameMember& m : out.inOpening) names += (names.empty() ? "" : "・") + m.key;
    if (!out.shift) {
      // Lane persona1b (F-15): every place on this wall has a grid line in the opening (the grid is narrower than the
      // opening, as a 910 grid is): moving it does not help, so it is not a warning on each hover (a person took it for a
      // wrong place). Said once, by the tool, in words that say what it means.
      out.narrowGridNote = "通り芯の間隔（" + names + " など）が開口の幅より狭いので、どこに置いても開口の中を通り芯が通ります。"
                           "架構を作ると外周の通り芯の交点に柱が立つので、開口の中の柱は架構の「柱を自動で立てない通り芯」で外します。";
      return out;
    }
    out.text = "通り芯 " + names + " がこの開口の中を通ります（架構を作ると、外周の通り芯の交点には柱が立ちます）。";
    if (out.shift) {
      const double s = *out.shift * axisSign();
      const auto& bay = out.bays.front();
      out.text += directionName() + " " + std::string(s > 0 ? "+" : "-") + mmText(s) + " mm 動かすと、柱が立つ所の間（幅 " +
                  mmText(bay.second - bay.first) + "）に収まります。";
    } else {
      out.text += "この壁には、開口の幅が収まる通り芯の間がありません（柱を立てない通りは、架構の「柱を自動で立てない通り芯」で決められます）。";
    }
    return out;
  }
  // Lane handfix (handson-pre §3 の 6): the members by count only. Their keys (column/0/5/1) are the program's, not the
  // person's; the members themselves are shown in red, and the keys stay in inOpening for the AI.
  int columns = 0, braces = 0;
  for (const OpeningFrameMember& m : out.inOpening) (m.kind == "brace" ? braces : columns) += 1;
  std::string what;
  if (columns > 0) what += "柱 " + std::to_string(columns) + " 本";
  if (braces > 0) what += std::string(what.empty() ? "" : "・") + "筋かい " + std::to_string(braces) + " 本";
  out.text = what + "がこの開口に掛かります（赤）。";
  if (out.shift) {
    const double s = *out.shift * axisSign();
    const auto& bay = out.bays.front();
    out.text += directionName() + " " + std::string(s > 0 ? "+" : "-") + mmText(s) + " mm 動かすと、柱・筋かいの無い区画（幅 " +
                mmText(bay.second - bay.first) + "）に入ります。";
  } else {
    out.text += "この壁には、この幅が入る柱・筋かいの無い区画がありません。";
  }
  return out;
}

std::vector<OpeningGridDistance> openingGridDistances(const Document& document, const ObjectId& host, const gp_Pnt& centre,
                                                      const gp_Dir& normal, double bottom, double height, double offset) {
  std::vector<OpeningGridDistance> out;
  // Lane guidefix1: a hole through something flat, or a foundation stem's cut from above, has no place along a wall
  // (selecting such a stem raised an exception and left the properties unfilled).
  if (std::hypot(normal.X(), normal.Y()) < 1e-6) return out;
  const OpeningFrameProbe probe(document, host, normal, bottom, bottom + std::max(height, 2.0), false);
  const double c = probe.along(centre);
  for (const auto& [u, name] : probe.gridLines()) out.push_back({name, c - u, u, c, offset});
  std::stable_sort(out.begin(), out.end(),
                   [](const OpeningGridDistance& a, const OpeningGridDistance& b) { return std::abs(a.fromLine) < std::abs(b.fromLine); });
  return out;
}

std::string openingFrameNotes(const Document& document, const ObjectId& host, std::size_t first) {
  nlohmann::json rows = nlohmann::json::array();
  const auto list = Modeler::openingsIn(document, host);
  if (!list) return rows.dump();
  std::map<std::tuple<long long, long long, long long, long long>, OpeningFrameProbe> probes;
  for (const Modeler::OpeningInfo& o : *list) {
    if (o.index < first) continue;
    const auto key = std::make_tuple(std::llround(o.normal.X() * 1e6), std::llround(o.normal.Y() * 1e6), std::llround(o.bottom),
                                     std::llround(o.bottom + o.height));
    auto it = probes.find(key);
    if (it == probes.end()) it = probes.emplace(key, OpeningFrameProbe(document, host, o.normal, o.bottom, o.bottom + o.height)).first;
    const OpeningFrameProbe& probe = it->second;
    if (!probe.anyMembers()) continue;
    std::vector<std::pair<double, double>> taken;
    for (const Modeler::OpeningInfo& other : *list) {
      if (other.index == o.index || std::abs(other.normal.Dot(o.normal)) < 1.0 - 1e-6) continue;
      if (std::min(other.bottom + other.height, o.bottom + o.height) - std::max(other.bottom, o.bottom) <= 1.0) continue;
      const double c = probe.along(other.center);
      taken.emplace_back(c - other.along / 2, c + other.along / 2);
    }
    const double centre = probe.along(o.center);
    const Object* wall = document.find(host);
    const RoughOpening rough = wall ? roughOpening(document, *wall, o) : RoughOpening{};
    const OpeningFrameCheck c = probe.check(centre, o.along, taken, rough);
    if (c.inOpening.empty()) {
      if (!c.roomNote.empty()) {  // lane roughopen1
        rows.push_back({{"opening", o.index}, {"id", o.id}, {"members_in_opening", nlohmann::json::array()}, {"text", c.roomNote}});
        if (c.between < 1e9)
          rows.back()["frame_room"] = {{"between_columns_mm", std::llround(c.between)}, {"asked_mm", std::llround(o.along + 2 * rough.aside())},
                                       {"max_width_mm", std::llround(std::floor(c.between - 2 * rough.aside() + 1e-6))}};
        if (probe.foretold()) rows.back()["foretold_from_grid"] = true;
      }
      continue;
    }
    nlohmann::json members = nlohmann::json::array();
    for (const OpeningFrameMember& m : c.inOpening) members.push_back({{"id", m.id}, {"kind", m.kind}, {"key", m.key}});
    nlohmann::json row{{"opening", o.index}, {"id", o.id}, {"members_in_opening", members},
                       {"text", c.text.empty() ? c.narrowGridNote : c.text}};  // lane persona1b: the AI is told either way
    if (probe.foretold()) row["foretold_from_grid"] = true;  // lane gridframe: no frame yet
    if (c.shift) {
      const auto& bay = c.bays.front();
      row["clear_bay"] = {{"direction", std::abs(o.normal.Y()) > 0.99 ? "x" : std::abs(o.normal.X()) > 0.99 ? "y" : "along"},
                          {"shift_mm", std::llround(*c.shift * probe.axisSign())},
                          {"width_mm", std::llround(bay.second - bay.first)},
                          {"centre_shift_mm", std::llround(((bay.first + bay.second) / 2 - centre) * probe.axisSign())}};
    }
    rows.push_back(row);
  }
  return rows.dump();
}

}  // namespace sbr::doc
