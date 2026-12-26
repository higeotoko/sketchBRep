// Lane refbuild6: reading and drawing the foundation dug down under a floor let down. See sbr/doc/FoundationDeep.h.
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationDeepWork.h"  // lane digdetail1
#include "sbr/doc/FoundationStepPassage.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <nlohmann/json.hpp>

#include "GroundWork.h"
#include "sbr/doc/SpecInputs.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using nlohmann::json;

std::string whole(double v) {
  std::string d = std::to_string(std::llround(std::abs(v)));
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}
std::string cubic(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.2f", v);
  return text;
}
json manifestOf(const Object& o) {
  const auto stored = o.attributes.find("foundation_plan");
  if (stored == o.attributes.end()) return {};
  json j = json::parse(stored->second, nullptr, false);
  return j.is_object() && j.contains("inputs") && j.at("inputs").is_object() ? j : json();
}
std::string given(const SpecInputs& inputs, const char* key) {
  const auto it = inputs.items.find(key);
  return it == inputs.items.end() ? std::string() : it->second;
}
struct Laid {
  const char* key;
  const char* name;
};
constexpr Laid kLaid[] = {{"ground_blinding", "捨てコンクリート"}, {"ground_base", "砕石など"}};
std::string placeOf(const DeepFoundation& d) { return d.roomName.empty() ? "掘り下げ " + std::to_string(d.no) : "「" + d.roomName + "」の下"; }
std::string loweredPart(const DeepFoundation& d) { return d.mat ? "耐圧盤" : d.damp ? "底盤・防湿コンクリート" : "底盤"; }
}  // namespace

std::vector<DeepFoundation> deepFoundations(const Document& document) {
  std::vector<DeepFoundation> out;
  for (const Object& root : document.objects()) {
    const json m = manifestOf(root);
    if (!m.is_object() || !m.contains("deep_zones") || !m.at("deep_zones").is_array()) continue;
    for (const auto& z : m.at("deep_zones")) {
      if (!z.is_object() || !z.contains("outline")) continue;
      DeepFoundation d;
      d.plan = root.id;
      d.room = z.value("room", std::string());
      if (const Object* room = d.room.empty() ? nullptr : document.find(d.room)) {
        const auto* note = std::get_if<TextNote>(&room->recipe.base);
        d.roomName = note ? note->text : room->name;
      }
      d.no = z.value("no", 0);
      d.mat = m.at("inputs").value("type", std::string("strip")) == "mat";
      const json& in = m.at("inputs");
      d.damp = !d.mat && in.contains("damp_proof_thickness") && in.at("damp_proof_thickness").is_number() && in.at("damp_proof_thickness").get<double>() > 0;
      d.inner = z.value("inner_side", false);
      for (const auto& p : z.at("outline"))
        if (p.is_array() && p.size() == 2) d.outline.emplace_back(p[0].get<double>(), p[1].get<double>(), 0.0);
      d.depth = z.value("depth", 0.0), d.slope = z.value("slope", 0.0);
      d.baseZ = z.value("base_z", 0.0), d.bottomZ = z.value("bottom_z", 0.0);
      d.areaM2 = z.value("plan_area_m2", 0.0), d.slopeAreaM2 = z.value("slope_area_m2", 0.0);
      d.stepM3 = z.value("step_m3", 0.0), d.excavationM3 = z.value("excavation_m3", 0.0);
      out.push_back(std::move(d));
    }
  }
  return out;
}

std::string deepQuantityWords(const Document& document, const DeepFoundation& d) {
  const SpecInputs inputs = specInputsOf(document);
  const double area = d.areaM2 + d.slopeAreaM2;
  std::string out = "根切り（ふだんの基礎より増える分。コンクリートの形どおりで、余掘り・法面は含まない） " + cubic(d.excavationM3) + " m³";
  for (const Laid& l : kLaid) {
    const std::string words = given(inputs, l.key);
    const auto t = thicknessIn(words);
    out += std::string("、") + l.name + " " +
           (t ? cubic(area * *t / 1000.0) + " m³（掘り下げた所の全部：底と斜めの面 " + cubic(area) + " m²×" + whole(*t) + "）"
              : words.empty() ? std::string("未入力") : words.rfind("なし", 0) == 0 ? std::string("なし") : "未入力（厚さが読めない）");
  }
  if (const std::string earth = deepEarthWords(document, d); !earth.empty()) out += "。" + earth;  // lane digdetail1
  return out;
}

std::vector<std::string> deepFoundationNotes(const Document& document) {
  std::vector<std::string> out;
  const auto depth = foundationDepth(document);
  for (const DeepFoundation& d : deepFoundations(document)) {
    std::string words = "掘り下げた基礎（" + placeOf(d) + "）：" + loweredPart(d) + "を " + whole(d.depth) + " 下げる";
    if (depth && depth->ground) words += "。基礎の下端は GL−" + whole(*depth->ground - d.bottomZ);
    words += d.slope > 0 ? "。境は斜めの打ち増し（水平 " + whole(d.slope) + "：作図用の寸法、要確認）" : "。境は垂直";
    if (const std::string bars = deepBarWords(document, d.plan); !bars.empty()) words += "。配筋（入力の値）：" + bars;  // lane digdetail1
    out.push_back(words + "。段差の壁の土圧・配筋・定着・打ち継ぎ・止水は未評価。");
  }
  return out;
}

std::string deepFoundationWords(const Document& document, const ObjectId& room) {
  for (const DeepFoundation& d : deepFoundations(document))
    if (d.room == room) return std::string(d.mat ? "耐圧盤" : "底盤") + "を " + whole(d.depth) + " 下げる";
  return {};
}

bool onDeepEdge(const std::vector<DeepFoundation>& all, double x, double y, bool sloped) {
  for (const DeepFoundation& d : all)
    for (std::size_t i = 0; i < d.outline.size(); ++i) {
      const gp_Pnt &a = d.outline[i], &b = d.outline[(i + 1) % d.outline.size()];
      const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), l2 = dx * dx + dy * dy;
      if (l2 < 1.0) continue;
      const double t = std::clamp(((x - a.X()) * dx + (y - a.Y()) * dy) / l2, 0.0, 1.0);
      if (std::hypot(x - a.X() - t * dx, y - a.Y() - t * dy) < (sloped ? d.slope + 400.0 : 60.0)) return true;
    }
  return false;
}

std::optional<draw::View> foundationStepDetailView(const Document& document, bool works) {
  const auto all = deepFoundations(document);
  if (all.empty()) return std::nullopt;
  // The deepest with a side inside the house; else the deepest.
  const DeepFoundation* d = &all.front();
  for (const auto& e : all)
    if (e.inner != d->inner ? e.inner : e.depth > d->depth) d = &e;
  const Object* root = document.find(d->plan);
  const json m = root ? manifestOf(*root) : json();
  if (!m.is_object()) return std::nullopt;
  const json& in = m.at("inputs");
  const double top = m.value("top_z", 0.0), low = d->baseZ, base = low + d->depth;
  const double sw = d->inner ? in.value("inner_stem_width", in.value("stem_width", 150.0)) : in.value("stem_width", 150.0);
  const double stemTop = d->inner && in.contains("inner_stem_height") ? base + in.value("inner_stem_height", 400.0) : top;
  const double thick = d->mat ? in.value("slab_thickness", 150.0) : in.value("footing_thickness", 150.0);
  const double foot = low - thick, under = base - thick;
  draw::View view;
  view.spec.kind = draw::ViewKind::Section;
  view.spec.title = "構造詳細図（基礎の段差の断面）";
  const auto P = [](double u, double v) { return gp_Pnt2d(u, v); };
  const auto concrete = [&](const std::vector<gp_Pnt2d>& loop) {
    Item fill;
    fill.kind = Item::Kind::Fill;
    fill.pen = Pen::Fill;
    fill.points = loop;
    view.items.push_back(fill);
    Item outline;
    outline.kind = Item::Kind::Polyline;
    outline.pen = Pen::Cut;
    outline.closed = true;
    outline.points = loop;
    view.items.push_back(std::move(outline));
  };
  const auto dim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset) { view.dimensions.push_back({a, b, offset, whole(a.Distance(b))}); };
  const auto name = [&](gp_Pnt2d at, const std::string& text) {
    view.bracingMarks.push_back({at, text, 2.5});
    view.bracingMarks.back().area = true;
  };
  // The place dug down on the right, the wall centred on 0, the usual foundation (or the outside) on the left.
  const double right = 1000.0, half = sw / 2;
  std::vector<gp_Pnt2d> underside;  // left to right: what the layers under it follow
  if (d->mat) {
    const double beamDepth = d->inner ? in.value("inner_depth", 0.0) : in.value("edge_depth", 150.0);
    const double beamWidth = d->inner ? in.value("inner_width", 300.0) : in.value("edge_width", 300.0);
    const double wide = beamDepth > 0 ? std::max(beamWidth / 2, half) : half;
    const double left = -(wide + (d->inner ? d->slope : 0) + 700.0);
    if (d->inner) {
      underside = {P(left, under), P(-wide - d->slope, under)};
      underside.push_back(P(-wide, foot));
    } else {
      underside = {P(-half, foot)};
      if (beamDepth > 0 && wide > half) underside.push_back(P(-wide, foot));
    }
    if (beamDepth > 0) {
      underside.push_back(P(-wide, foot - beamDepth));
      underside.push_back(P(wide, foot - beamDepth));
      underside.push_back(P(wide, foot));
    }
    underside.push_back(P(right, foot));
    std::vector<gp_Pnt2d> loop{P(right, low), P(half, low), P(half, stemTop), P(-half, stemTop)};
    if (d->inner) loop.push_back(P(-half, base)), loop.push_back(P(left, base));
    loop.insert(loop.end(), underside.begin(), underside.end());
    concrete(loop);
    dim(P(right, low), P(right, foot), gp_Vec2d(250, 0));
    if (d->inner) {
      dim(P(left, under), P(left, base), gp_Vec2d(-250, 0));
      if (d->slope > 0) dim(P(-wide - d->slope, under), P(-wide, under), gp_Vec2d(0, -(d->depth + beamDepth + 500)));
      name(P(left + 250, base - thick / 2), "耐圧盤（鉄筋コンクリート造）");
      if (d->slope > 0) name(P(-wide - d->slope / 3, under - d->depth / 4), "斜めの打ち増し");
    }
    name(P(right - 300, low - thick / 2), "掘り下げた耐圧盤");
  } else {
    const double fw = in.value("footing_width", 450.0) / 2;
    underside = {P(-fw, foot), P(fw, foot)};
    concrete({P(fw, foot), P(fw, low), P(half, low), P(half, stemTop), P(-half, stemTop), P(-half, low), P(-fw, low), P(-fw, foot)});
    dim(P(fw, low), P(fw, foot), gp_Vec2d(250, 0));
    dim(P(-fw, foot), P(fw, foot), gp_Vec2d(0, -350));
    if (const double damp = in.contains("damp_proof_thickness") && in.at("damp_proof_thickness").is_number() ? in.at("damp_proof_thickness").get<double>() : 0.0; damp > 0) {
      concrete({P(half, low), P(right, low), P(right, low + damp), P(half, low + damp)});
      name(P(right - 250, low + damp / 2), "防湿コンクリート（土間） " + whole(damp));
      if (d->inner) concrete({P(-right, base), P(-half, base), P(-half, base + damp), P(-right, base + damp)});
    }
    name(P(-fw / 2 - half / 2, low - thick / 2), "掘り下げた底盤");
    if (d->slope > 0) view.calculationNotes.push_back("直角に取り付く布基礎の底盤は、境で水平 " + whole(d->slope) + " の斜めの打ち増しで下げています（この断面には出ません）。");
  }
  dim(P(-half, stemTop), P(half, stemTop), gp_Vec2d(0, 250));
  dim(P(half, stemTop), P(half, base), gp_Vec2d(650, 0));
  dim(P(half, base), P(half, low), gp_Vec2d(650, 0));
  // Lane stepcrawl1: the 人通口 in this wall, beyond the cut.
  int seen = 0;
  for (const StepPassage& p : stepPassages(document, d->plan)) {
    if (!p.made || std::max(p.left, p.right) != d->no || std::min(p.left, p.right) != 0 || !d->inner) continue;
    if (seen++) continue;
    for (const double z : {p.z0, p.z1}) {
      Item edge;
      edge.kind = Item::Kind::Line;
      edge.pen = Pen::Hidden;
      edge.points = {P(-half, z), P(half, z)};
      view.items.push_back(std::move(edge));
    }
    dim(P(-half, p.z0), P(-half, p.z1), gp_Vec2d(-120, 0));
    name(P(-half - 60, (p.z0 + p.z1) / 2), "段差の人通口（この断面の奥）");
    view.calculationNotes.push_back("破線は、この断面の奥の段差の人通口 " + std::to_string(p.no) + "：幅 " + whole(p.width) + "・高さ " + whole(p.height) + "、下端はふだんの底盤の上端から " + whole(p.sill) + "。" + stepPassageWords(p) + "。");
  }
  if (seen > 1) view.calculationNotes.push_back("段差の人通口は、この壁の周りに " + std::to_string(seen) + " か所あります。ほかの所は「基礎の段差の人通口の表」によります。");
  name(P(0, stemTop - (stemTop - base) / 4), "立上り");
  name(P(0, (base + low) / 2), "段差の壁");
  if (works) {
    const SpecInputs inputs = specInputsOf(document);
    double down = 0;
    for (const Laid& l : kLaid) {
      const std::string words = given(inputs, l.key);
      const auto t = thicknessIn(words);
      if (!t) continue;
      for (std::size_t k = 0; k + 1 < underside.size(); ++k) {
        const gp_Pnt2d &a = underside[k], &b = underside[k + 1];
        if (b.X() - a.X() < 1) continue;  // upright faces have nothing laid on them
        Item band;
        band.kind = Item::Kind::Polyline;
        band.pen = Pen::Visible;
        band.closed = true;
        band.points = {P(a.X(), a.Y() - down - *t), P(b.X(), b.Y() - down - *t), P(b.X(), b.Y() - down), P(a.X(), a.Y() - down)};
        view.items.push_back(std::move(band));
      }
      name(P(underside.back().X() - 150, underside.back().Y() - down - *t / 2), std::string(l.name) + " " + words);
      down += *t;
    }
    if (d->inner) view.calculationNotes.push_back("断面記号 F2：掘り下げた所の周りの、家の内側の立上り（基礎・土台伏図の F2 の所）。左がふだんの基礎、右が掘り下げた所。");
    view.calculationNotes.push_back("基礎の下（地業）：" + groundWorkWords(document) + "。厚さの分かる物だけ描いています。");
    view.calculationNotes.push_back(placeOf(*d) + "：" + deepQuantityWords(document, *d) + "。");
  }
  for (std::string& n : deepFoundationNotes(document)) view.calculationNotes.push_back(std::move(n));
  if (all.size() > 1) view.calculationNotes.push_back("この断面は" + placeOf(*d) + "の物です。ほかの所は、深さと幅を上の注の値に読み替えます。");
  // Lane digdetail1: the bars given.
  const double wide = d->mat ? std::max(half, d->inner ? (in.value("inner_depth", 0.0) > 0 ? in.value("inner_width", 300.0) / 2 : 0.0)
                                                      : (in.value("edge_depth", 150.0) > 0 ? in.value("edge_width", 300.0) / 2 : 0.0))
                             : in.value("footing_width", 450.0) / 2;
  drawDeepBars(document, view, *d, {base, low, thick, half, wide, right, d->mat ? (d->inner ? in.value("inner_depth", 0.0) : in.value("edge_depth", 150.0)) : 0.0, stemTop});
  return view;
}
}  // namespace sbr::doc
