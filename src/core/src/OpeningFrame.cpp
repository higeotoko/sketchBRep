#include "sbr/doc/OpeningFrame.h"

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
                                     double top)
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
    BRepAlgoAPI_Common common(member, band);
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
  std::sort(members_.begin(), members_.end(), [](const auto& l, const auto& r) { return l.from < r.from; });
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

OpeningFrameCheck OpeningFrameProbe::check(double centre, double width, const std::vector<std::pair<double, double>>& taken) const {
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
  if (out.inOpening.empty()) return out;
  int columns = 0, braces = 0;
  std::string keys;
  for (const OpeningFrameMember& m : out.inOpening) {
    (m.kind == "brace" ? braces : columns) += 1;
    keys += (keys.empty() ? "" : "・") + m.key;
  }
  std::string what;
  if (columns > 0) what += "柱 " + std::to_string(columns) + " 本";
  if (braces > 0) what += std::string(what.empty() ? "" : "・") + "筋かい " + std::to_string(braces) + " 本";
  out.text = what + "（" + keys + "）がこの開口の中を通ります。";
  if (out.shift) {
    const double s = *out.shift * axisSign();
    const auto& bay = out.bays.front();
    out.text += directionName() + " " + std::string(s > 0 ? "+" : "-") + mmText(s) + " mm 動かすと、柱・筋かいの無い区画（幅 " +
                mmText(bay.second - bay.first) + "）に収まります。";
  } else {
    out.text += "この壁のこの高さには、開口の幅が収まる柱・筋かいの無い区画がありません。";
  }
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
    const OpeningFrameCheck c = probe.check(centre, o.along, taken);
    if (c.inOpening.empty()) continue;
    nlohmann::json members = nlohmann::json::array();
    for (const OpeningFrameMember& m : c.inOpening) members.push_back({{"id", m.id}, {"kind", m.kind}, {"key", m.key}});
    nlohmann::json row{{"opening", o.index}, {"id", o.id}, {"members_in_opening", members}, {"text", c.text}};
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
