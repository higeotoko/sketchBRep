// Lane refbuild6: reading and drawing the foundation dug down under a floor let down. See sbr/doc/FoundationDeep.h.
#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationDeepWork.h"  // lane digdetail1
#include "sbr/doc/FoundationStepPassage.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <nlohmann/json.hpp>

#include "FoundationSectionDraw.h"  // lane rebardraw1
#include "GroundWork.h"
#include "sbr/doc/SpecInputs.h"

namespace sbr::doc {
namespace {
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
  auto made = foundationStepDetail(document, works);
  return made ? std::optional<draw::View>(std::move(made->view)) : std::nullopt;
}

std::optional<BarDetail> foundationStepDetail(const Document& document, bool works) {
  using Mark = draw::SectionInk::Material;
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
  const double foot = low - thick, under = base - thick, half = sw / 2;
  const double beamDepth = d->mat ? std::max(0.0, d->inner ? in.value("inner_depth", 0.0) : in.value("edge_depth", 150.0)) : 0.0;
  const double beamWidth = d->inner ? in.value("inner_width", 300.0) : in.value("edge_width", 300.0);
  const double wide = d->mat ? (beamDepth > 0 ? std::max(beamWidth / 2, half) : half) : in.value("footing_width", 450.0) / 2;
  const auto depth = foundationDepth(document);

  // One drawing at a scale; the place dug down on the right, the wall centred on 0, the usual foundation (or the outside) on the left.
  const auto arrange = [&](double scale, double* width, double* height) {
    BarDetail made;
    draw::View& view = made.view;
    view.spec.kind = draw::ViewKind::Section;
    view.spec.title = "構造詳細図（基礎の段差の断面）";
    view.spec.paperScale = scale;
    std::vector<std::string>& notes = view.calculationNotes;
    draw::SectionInk ink(scale);
    const auto U = [&](double paper) { return ink.paper(paper); };
    const auto P = [](double u, double v) { return gp_Pnt2d(u, v); };
    const auto dim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset) { view.dimensions.push_back({a, b, offset, whole(a.Distance(b))}); };
    std::vector<draw::SectionInk::Name> names;
    const auto name = [&](double u, double v, const std::string& text) { names.push_back({P(u, v), text}); };
    // How much of the slabs is shown each side: what the paper has left.
    const double namesWide = U(58), gap = U(8), tiers = U(24), heights = U(57);
    const double fixed = 2 * wide + (d->inner && d->mat ? d->slope : 0.0);
    const double spare = std::max(U(24), (U(372) - fixed - namesWide - gap - tiers - heights) / 2);
    const double right = wide + std::min(spare, 900.0), left = -(wide + (d->inner && d->mat ? d->slope : 0.0) + std::min(spare, 700.0));
    std::vector<gp_Pnt2d>& loop = made.concrete;
    std::vector<gp_Pnt2d> underside;  // left to right: what the layers under it follow
    if (d->mat) {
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
      loop = {P(right, low), P(half, low), P(half, stemTop), P(-half, stemTop)};
      if (d->inner) {
        loop.push_back(P(-half, base)), loop.push_back(P(left, base));
        made.open.push_back(loop.size() - 1);
      }
      loop.insert(loop.end(), underside.begin(), underside.end());
      made.open.push_back(loop.size() - 1);
    } else {
      underside = {P(-wide, foot), P(wide, foot)};
      loop = {P(wide, foot), P(wide, low), P(half, low), P(half, stemTop), P(-half, stemTop), P(-half, low), P(-wide, low), P(-wide, foot)};
      if (d->slope > 0) notes.push_back("直角に取り付く布基礎の底盤は、境で水平 " + whole(d->slope) + " の斜めの打ち増しで下げています（この断面には出ません）。");
    }
    std::vector<std::string> barNotes;
    DeepBarShapes bars = deepBarShapes(document, *d, {base, low, thick, half, wide, right, left, beamDepth, stemTop}, loop, made.open, scale < 15, barNotes);
    for (const StemBar& b : bars.bars) ink.bar(b.shape);
    for (const auto& [at, words] : bars.names) name(at.X(), at.Y(), words);
    // Lane stepcrawl1: the 人通口 in this wall, beyond the cut.
    int seen = 0;
    for (const StepPassage& p : stepPassages(document, d->plan)) {
      if (!p.made || std::max(p.left, p.right) != d->no || std::min(p.left, p.right) != 0 || !d->inner) continue;
      if (seen++) continue;
      for (const double z : {p.z0, p.z1}) ink.line(Pen::Hidden, P(-half, z), P(half, z));
      dim(P(-half, p.z0), P(-half, p.z1), gp_Vec2d(-U(8), 0));
      name(half * 0.6, p.z1, "段差の人通口（この断面の奥）");
      notes.push_back("破線は、この断面の奥の段差の人通口 " + std::to_string(p.no) + "：幅 " + whole(p.width) + "・高さ " + whole(p.height) + "、下端はふだんの底盤の上端から " + whole(p.sill) + "。" + stepPassageWords(p) + "。");
    }
    if (seen > 1) notes.push_back("段差の人通口は、この壁の周りに " + std::to_string(seen) + " か所あります。ほかの所は「基礎の段差の人通口の表」によります。");
    for (const std::size_t k : made.open) ink.breakLine(loop[k], loop[(k + 1) % loop.size()]);
    const Mark concrete = concreteMark(foundationBarsGiven(in) || !bars.bars.empty());
    ink.body(loop, concrete, made.open);
    name(half - U(1.2), stemTop - (stemTop - base) / 3, "立上り" + concreteWords(concrete));
    name(half - U(1.2), low + (base - low) * 0.6, "段差の壁");
    if (d->mat) {
      if (d->inner) {
        ink.words(P(left + U(2), base + U(3)), "ふだんの耐圧盤");
        if (d->slope > 0) name(-wide - d->slope * 0.45, under - d->depth * 0.55, "斜めの打ち増し");
      }
      name(right - U(3), low - thick * 0.4, "掘り下げた耐圧盤");
    } else {
      if (const double damp = in.contains("damp_proof_thickness") && in.at("damp_proof_thickness").is_number() ? in.at("damp_proof_thickness").get<double>() : 0.0; damp > 0) {
        const auto slab = [&](double from, double to, double v) {
          const draw::Loop l{P(from, v), P(to, v), P(to, v + damp), P(from, v + damp)};
          ink.breakLine(l[1], l[2]);
          ink.body(l, Mark::PlainConcrete, {1}, 0.35);
          ink.groundMark(l[0], l[1]);
        };
        slab(half, right, low);
        name(right - U(3), low + damp / 2, "防湿コンクリート（土間） " + whole(damp));
        if (d->inner) slab(-half, left, base);
      }
      name(wide - U(1.5), low - thick * 0.25, "掘り下げた底盤");
    }
    double lowest = foot - beamDepth;
    const std::vector<GroundLayer> layers = works ? groundLayers(document, scale) : std::vector<GroundLayer>{};
    drawLayers(ink, underside, layers, names);
    lowest -= layersDepth(layers) + U(1);
    if (!d->inner && depth && depth->ground) {
      ink.line(Pen::Ground, P(left - tiers, *depth->ground), P(-half, *depth->ground));
      ink.groundMark(P(left - tiers, *depth->ground), P(-half, *depth->ground));
    }
    // The sizes: the heights on the left, the widths over and under.
    const double tier = (d->inner ? left : -wide) - U(10);
    const auto upright = [&](double u, double a, double b, double line) { dim(P(u, a), P(u, b), gp_Vec2d(line - u, 0)); };
    if (d->mat && d->inner) upright(left, under, base, tier);
    upright(-half, base, stemTop, tier);
    // (the lowered side's too, in a tier of their own: on the right they would stand in the way of the names' leaders)
    const double lowered = d->mat && d->inner ? tier - U(7) : tier, from = d->mat && d->inner ? left : -half;
    upright(from, low, base, lowered);
    upright(d->mat ? from : -wide, foot, low, lowered);
    if (beamDepth > 0) upright(d->mat && d->inner ? left : -wide, foot - beamDepth, foot, lowered);
    dim(P(-half, stemTop), P(half, stemTop), gp_Vec2d(0, U(8)));
    const double widths = lowest - U(8);
    if (d->mat && d->inner && d->slope > 0) dim(P(-wide - d->slope, lowest), P(-wide, lowest), gp_Vec2d(0, widths - lowest));
    if (!d->mat || beamDepth > 0) dim(P(-wide, foot - beamDepth), P(wide, foot - beamDepth), gp_Vec2d(0, widths - foot + beamDepth));
    ink.names(names, right + gap, namesWide, stemTop + U(4), lowest - U(2));
    view.items = ink.take();
    view.hatchPatterns = ink.patterns();
    const double zero = setLevelDatum(document, view);  // the set's one ±0
    view.levels.push_back({stemTop, "基礎天端", stemTop - zero});
    view.levels.push_back({base, d->mat ? "ふだんの耐圧盤の上端" : "ふだんの底盤の上端", base - zero});
    view.levels.push_back({low, d->mat ? "掘り下げた耐圧盤の上端" : "掘り下げた底盤の上端", low - zero});
    if (depth && depth->ground) view.levels.push_back({*depth->ground, "GL", *depth->ground - zero});
    *width = right + gap + namesWide - (lowered - U(4)) + heights, *height = stemTop + U(14) - (widths - U(4));
    if (works) {
      if (d->inner) notes.push_back("断面記号 F2：掘り下げた所の周りの、家の内側の立上り（基礎・土台伏図の F2 の所）。左がふだんの基礎、右が掘り下げた所。");
      notes.push_back("基礎の下（地業）：" + groundWorkWords(document) + "。厚さの無い物は、位置だけの絵です。");
      notes.push_back(placeOf(*d) + "：" + deepQuantityWords(document, *d) + "。");
    }
    for (std::string& n : deepFoundationNotes(document)) notes.push_back(std::move(n));
    if (all.size() > 1) notes.push_back("この断面は" + placeOf(*d) + "の物です。ほかの所は、深さと幅を上の注の値に読み替えます。");
    notes.insert(notes.end(), barNotes.begin(), barNotes.end());
    made.bars = std::move(bars.bars);
    return made;
  };
  double width = 0, height = 0;
  BarDetail made = arrange(10.0, &width, &height);
  if (!fitsA3(width, height, 10.0, made.view.calculationNotes)) made = arrange(20.0, &width, &height);
  return made;
}
}  // namespace sbr::doc
