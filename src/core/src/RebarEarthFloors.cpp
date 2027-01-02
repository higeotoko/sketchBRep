// Lane rebarcorner1: the 土間コンクリート of the 玄関・浴室… with the edge it has at the stem, and the porch's floor.
#include <algorithm>
#include <cmath>
#include <map>

#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "FoundationSectionDraw.h"
#include "RebarPanels.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Porch.h"

namespace sbr::doc::rebar {
namespace {
using draw::Pen;
using Mark = draw::SectionInk::Material;
gp_Pnt2d P(double u, double v) { return gp_Pnt2d(u, v); }

struct Mesh {
  std::optional<RebarBar> bar;
  double pitch = 200;
  std::optional<double> cover;       // from the floor's top
};
Mesh meshOf(const Plan& plan, const char* key) {
  Mesh m;
  m.bar = plan.bar(key);
  if (!m.bar) return m;
  const json& j = plan.bars.at(key);
  m.pitch = std::max(50.0, j.value("pitch", 200.0));
  if (j.contains("cover") && j.at("cover").is_number()) m.cover = j.at("cover").get<double>();
  return m;
}
std::string meshWords(const Mesh& m, const std::string& what) {
  return m.bar ? what + "の鉄筋 " + m.bar->text + "@" + figure(m.pitch) + " 縦横" : what + "の鉄筋 未入力";
}
// The mesh in a slab from u0 to u1 whose top is at `top`: along the section, and across it under those. Says where it lies.
double putMesh(Panel& p, const Mesh& m, const std::string& what, double u0, double u1, double top, double thick) {
  if (!m.bar) {
    p.wanted({P(u0, top - thick / 2), P(u1, top - thick / 2)}, P(u1 - p.U(6), top - thick / 2), meshWords(m, what));
    addOnce(p.unset, what + "の鉄筋");
    return top - thick / 2;
  }
  const double d = m.bar->dia, v = m.cover ? top - *m.cover - d / 2 : top - thick / 2 + d / 2;
  p.put("mesh", straightBar(*m.bar, {P(u0, v), P(u1, v)}, 0, p.ribs()), what + "の鉄筋");
  for (double u = u0 + m.pitch / 2; u < u1 - d / 2; u += m.pitch) p.put("mesh_across", draw::barCut(P(u, v - d), d), what + "の鉄筋");
  p.name(P(u1 - p.U(6), v), meshWords(m, what));
  if (m.cover) closeDimension(p.ink, P(u1 - p.U(20), v + d / 2), P(u1 - p.U(20), top), P(u1 - p.U(20), top + p.U(3)), "かぶり " + figure(*m.cover), 1);
  else addOnce(p.unset, what + "のかぶり厚さ");
  return v;
}

std::optional<Panel> floorPanel(const Plan& plan, const std::vector<EarthFloorShape>& floors, draw::MarkOf concrete, double scale) {
  const EarthFloorShape& f = floors[0];
  std::vector<std::string> names;
  for (const auto& one : floors) addOnce(names, one.whole ? one.name : earthFloorRowName(one));
  const double w = plan.outer.stem, t = f.thickness, top = 0;
  Panel p(scale, "土間の配筋：" + joined(names, "・"));
  p.below = {"土間コンクリート 厚さ " + figure(t) + "。立上りとの取合いの断面"};
  const double up = p.U(16), down = std::max(p.U(18), t + p.U(12)), end = w + p.U(78);
  p.detail.concrete = {P(0, up), P(w, up), P(w, top), P(end, top), P(end, -t), P(w, -t), P(w, -down), P(0, -down)};
  p.detail.open = {0, 3, 6};
  const Mesh mesh = meshOf(plan, "earth_floor");
  const double room = mesh.bar ? mesh.bar->dia : 10;
  const double v = putMesh(p, mesh, "土間", w + std::max(20.0, 2 * room), end, top, t);
  // 差し筋: out of the stem over the slab's bars, turned down in the stem.
  const auto dowel = plan.bar("earth_dowel");
  const double d = dowel ? dowel->dia : 10, over = v + (mesh.bar ? mesh.bar->dia / 2 : 5) + d / 2, own = plan.coverStem + d / 2;
  const auto hold = plan.length("anchorage", d), lap = plan.length("lap", d);
  const double in = std::max(p.U(8), hold ? *hold - (w - own) : p.U(12)), out = lap.value_or(p.U(26));
  const std::vector<gp_Pnt2d> line{P(own, std::max(over - in, -down + d)), P(own, over), P(std::min(w + out, end - p.U(4)), over)};
  if (dowel) {
    const double pitch = plan.bars.at("earth_dowel").value("pitch", 0.0);
    if (p.put("earth_dowel", straightBar(*dowel, line, plan.bend(d), p.ribs()), "土間の差し筋"))
      p.name(P(w + (line[2].X() - w) * 0.6, over), "立上りからの差し筋 " + dowel->text + (pitch > 0 ? "@" + figure(pitch) : std::string()) + "（" + plan.lengthWords("定着", "anchorage", d) + "・" + plan.lengthWords("重ね", "lap", d) + "）");
    if (!hold) addOnce(p.unset, "定着の長さ");
    if (!lap) addOnce(p.unset, "重ねの長さ");
    if (lap && w + *lap < end - p.U(4)) p.dimension(P(w, over), P(w + *lap, over), gp_Vec2d(0, top - over + p.U(9)), plan.lengthWords("重ね", "lap", d));
  } else {
    p.wanted(line, P(w + (line[2].X() - w) * 0.6, over), "立上りからの差し筋 未入力");
    addOnce(p.unset, "土間の差し筋");
  }
  p.name(P(end - p.U(12), -t), f.fill ? "土間の下：埋め戻し" : "土間の下");
  p.name(P(w, -down + p.U(3)), "立上り 幅 " + figure(w) + "（自身の鉄筋は省く）");
  closeDimension(p.ink, P(end - p.U(34), top), P(end - p.U(34), -t), P(end - p.U(34), -t - p.U(4)), "厚さ " + figure(t), 1);
  if (!plan.number("cover_stem")) addOnce(p.unset, "立上りのかぶり厚さ");
  p.drawBars();
  p.ink.line(Pen::Visible, P(w, top), P(w, -t));  // the joint
  p.breakOpen();
  p.ink.body(p.detail.concrete, concrete, p.detail.open);
  p.ink.groundMark(P(w, -t), P(end, -t));
  p.finish(end + p.U(14), up, -down);
  return p;
}

std::optional<Panel> porchPanel(const Plan& plan, const PorchInfo& porch, double scale) {
  const double deep = porch.v1 - porch.v0, high = porch.topZ - porch.groundZ;
  if (deep < 100 || high < 20) return std::nullopt;
  const int steps = std::max(0, porch.spec.steps);
  const double run = steps * porch.spec.tread, G = porch.groundZ - porch.topZ;
  const json* terrace = nullptr;
  const json none = json::array();
  const json& outdoor = plan.manifest.contains("outdoor") && plan.manifest.at("outdoor").is_array() ? plan.manifest.at("outdoor") : none;
  for (const json& o : outdoor)
    if (!terrace && o.value("kind", std::string()) == "terrace" && o.value("from", std::string()) == porch.id) terrace = &o;
  Panel p(scale, (porch.name.empty() ? std::string("ポーチ") : porch.name) + "の土間の配筋");
  p.below = {"建物の外壁の面から外へ切った断面"};
  auto& c = p.detail.concrete;
  c = {P(0, 0), P(deep, 0)};
  for (int k = 1; k <= steps; ++k) {
    const double v = -porch.rise * k, x = deep + (k - 1) * porch.spec.tread;
    if (v <= G + 1) break;
    c.push_back(P(x, v)), c.push_back(P(x + porch.spec.tread, v));
  }
  const double front = c.back().X();
  double foot = G;
  c.push_back(P(front, G));
  double thick = high, top = 0, end = deep;
  if (terrace) {
    const json in = plan.in.value("porch_footings", json::object()).value("terrace", json::object());
    const double under = terrace->value("bottom_z", porch.groundZ) - porch.topZ, edge = terrace->value("edge_bottom_z", porch.groundZ) - porch.topZ, ew = in.value("edge_width", 150.0);
    if (front > deep + 1) c.push_back(P(deep, G));
    if (edge < under - 1) c.push_back(P(deep, edge)), c.push_back(P(deep - ew, edge)), c.push_back(P(deep - ew, under));
    else c.push_back(P(deep, under));
    c.push_back(P(0, under));
    thick = G - under, top = G, foot = std::min(edge, under);
  } else c.push_back(P(0, G));
  const double cover = plan.coverBase;
  const Mesh mesh = meshOf(plan, "porch_floor");
  const double side = mesh.cover.value_or(cover);
  if (deep < 2 * side + 100) return std::nullopt;
  putMesh(p, mesh, terrace ? "ポーチの基礎" : "ポーチの土間", side, end - side, top, terrace ? thick : std::min(thick, mesh.cover ? 1e9 : 2 * (cover + 20)));
  if (steps > 0) addOnce(p.notes, "ポーチの段の鉄筋は入力の欄が無く、描いていません。");
  p.name(P(front, G + (steps > 0 ? porch.rise * 0.5 : high * 0.4)), "ポーチ 奥行 " + figure(deep) + (steps > 0 ? "・段 " + std::to_string(steps) : std::string()));
  p.dimension(P(0, foot), P(deep, foot), gp_Vec2d(0, -p.U(8)), figure(deep));
  p.dimension(P(0, G), P(0, 0), gp_Vec2d(-p.U(7), 0), figure(high));
  if (terrace) p.dimension(P(0, G - thick), P(0, G), gp_Vec2d(-p.U(7), 0), figure(thick));
  if (run > 0) p.name(P(front - porch.spec.tread / 2, G + porch.rise), "段の踏面 " + figure(porch.spec.tread) + "・蹴上 " + figure(std::round(porch.rise)));
  p.drawBars();
  if (terrace) p.ink.line(Pen::Visible, P(0, G), P(deep, G));
  p.ink.body(c, concreteMark(mesh.bar.has_value()));
  p.ink.line(Pen::Visible, P(front, G), P(front + p.U(12), G), 0.35);
  p.ink.groundMark(P(front, G), P(front + p.U(12), G));
  p.finish(front + p.U(18), p.U(4), foot);
  return p;
}
}  // namespace

void earthFloorPanels(const Document& document, const Plan& plan, std::vector<Make>& out) {
  std::map<std::pair<long, bool>, std::vector<EarthFloorShape>> groups;
  for (const EarthFloorShape& f : earthFloorsIn(document)) groups[{std::lround(f.thickness), f.fill}].push_back(f);
  for (const auto& [key, floors] : groups) out.push_back([plan, floors = floors, concrete = earthFloorConcrete(document, floors[0].room)](double scale) { return floorPanel(plan, floors, concrete, scale); });
  for (const PorchInfo& p : porchesIn(document)) {
    if (p.slope()) continue;
    out.push_back([plan, p](double scale) { return porchPanel(plan, p, scale); });
  }
}
}  // namespace sbr::doc::rebar
