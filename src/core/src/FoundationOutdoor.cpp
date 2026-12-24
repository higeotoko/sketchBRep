// Lane porch2 (docs/lanes/porch2.md): the interior stems' own size and the outdoor footings of a foundation plan, on paper.
// See sbr/doc/FoundationOutdoor.h.
#include "sbr/doc/FoundationOutdoor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/PileSheets.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
std::string fmt(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.0f", v);
  return buf;
}
std::string mm(double v) { return fmt(v) + " mm"; }
const json* outdoorOf(const json& manifest) {
  return manifest.is_object() && manifest.contains("outdoor") && manifest.at("outdoor").is_array() && !manifest.at("outdoor").empty()
             ? &manifest.at("outdoor")
             : nullptr;
}
std::optional<double> groundLevel(const Document& document) {
  for (const FloorLevel& l : document.settings().levels)
    if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) return l.elevation;
  return std::nullopt;
}
std::string levelText(double z, double gl) {
  const long long d = std::llround(z - gl);
  return d == 0 ? std::string("GL±0") : "GL" + std::string(d > 0 ? "+" : "-") + std::to_string(std::llabs(d));
}
}  // namespace

void addFoundationOutdoorRows(const Document& /*document*/, const json& manifest, const std::string& part, std::vector<FoundationRow>& rows) {
  if (!manifest.is_object() || !manifest.contains("inputs")) return;
  const json& in = manifest.at("inputs");
  if (in.contains("inner_stem_width") || in.contains("inner_stem_height")) {
    const double w = in.value("inner_stem_width", in.value("stem_width", 150.0));
    const double h = in.value("inner_stem_height", in.value("stem_height", 400.0));
    rows.push_back({part, "内部の立上りの厚さ", mm(w), "第3項三号：120 mm 以上", w >= 120.0 - 1e-6 ? "規定内" : "規定外"});
    rows.push_back({part, "内部の立上りの高さ", mm(h) + (in.value("type", std::string()) == "mat" ? "（耐圧盤の上から）" : ""),
                    "（外周の立上り " + mm(in.value("stem_height", 400.0)) + "）", ""});
  }
  const json* outdoor = outdoorOf(manifest);
  if (!outdoor) return;
  int posts = 0, terraces = 0;
  for (const json& o : *outdoor) (o.value("kind", std::string()) == "post" ? posts : terraces) += 1;
  const json given = in.value("porch_footings", json::object());
  const json post = given.value("post", json::object()), terrace = given.value("terrace", json::object());
  if (posts)
    rows.push_back({part, "独立柱の基礎", std::to_string(posts) + " か所（" + mm(post.value("width", 600.0)) + " 角・GL から深さ " +
                                            mm(post.value("depth", 400.0)) + "）" +
                                            (post.contains("rebar") ? "、" + post.value("rebar", std::string()) : std::string()) +
                                            (post.contains("hardware") ? "、柱脚 " + post.value("hardware", std::string()) : std::string()),
                    "ポーチ・スロープの柱の基礎。告示1347号の数値は当てていない（建物の基礎として当たるかは確認検査機関に確かめる）", ""});
  if (terraces)
    rows.push_back({part, "テラス基礎", std::to_string(terraces) + " か所（厚さ " + mm(terrace.value("thickness", 150.0)) + "・縁 " +
                                          mm(terrace.value("edge_width", 150.0)) + " × 深さ " + mm(terrace.value("edge_depth", 250.0)) + "）",
                    "ポーチ・スロープの床の下。告示1347号の数値は当てていない", ""});
}

std::vector<draw::Item> foundationOutdoorMarks(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                               std::vector<std::string>& notes) {
  std::vector<draw::Item> out;
  if (spec.kind != draw::ViewKind::Plan || spec.framingPreset != "foundation") return out;
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const auto gl = groundLevel(document);
  const auto uv = [&](double x, double y, double z) {
    const gp_Pnt l = gp_Pnt(x, y, z).Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  std::map<std::string, int> postNotes;
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end() || !document.isVisible(root.id)) continue;
    if (!spec.within.empty() && root.id != spec.within && !document.isAncestor(spec.within, root.id)) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    const json* outdoor = outdoorOf(manifest);
    if (!outdoor) continue;
    for (const json& o : *outdoor) {
      const double top = o.value("top_z", 0.0);
      if (o.value("kind", std::string()) == "post" && o.contains("at")) {  // said once in the notes (the grid crosses them)
        postNotes["独立柱の基礎 " + fmt(o.value("width", 600.0)) + "角" + (gl ? " " + levelText(o.value("bottom_z", top), *gl) : std::string())] += 1;
        continue;
      }
      if (!o.contains("outline") || o.at("outline").empty()) continue;
      // A terrace: its words in its middle (a little above it: a pile's mark may be there), clear of the grid's lines outside.
      double x = 0, y = 0;
      for (const auto& p : o.at("outline")) x += p[0].get<double>(), y += p[1].get<double>();
      x /= static_cast<double>(o.at("outline").size());
      y /= static_cast<double>(o.at("outline").size());
      draw::Item t;
      t.kind = draw::Item::Kind::Text;
      t.pen = draw::Pen::Text;
      t.height = textHeights(document).mark;  // lane drawcheck §11: the readable height (was 2.0)
      t.hAlign = 1;
      t.vAlign = 1;
      const gp_Pnt2d c = uv(x, y, top);
      // Lane symscale: above the pile's mark the middle may have (its cross's reach, half the words' height and 0.5 mm):
      // the 1.5 mm it was had been 3 mm on the paper while the 伏図 was drawn for 1:100 on its 1:50 sheet.
      t.points = {gp_Pnt2d(c.X(), c.Y() + (kPileMarkReachMm + t.height / 2 + 0.5) * sp)};
      t.text = "テラス基礎 t" + fmt(top - o.value("bottom_z", top));
      out.push_back(std::move(t));
    }
  }
  for (const auto& [words, count] : postNotes)
    notes.push_back(words + "（" + std::to_string(count) + " か所：ポーチ・スロープの独立柱の下。断面は構造詳細図）");
  return out;
}

std::optional<draw::View> outdoorFoundationDetailView(const Document& document) {
  using draw::Item;
  using draw::Pen;
  const json* outdoor = nullptr;
  json manifest;
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    manifest = json::parse(stored->second, nullptr, false);
    if ((outdoor = outdoorOf(manifest))) break;
  }
  if (!outdoor) return std::nullopt;
  const json& in = manifest.at("inputs");
  const json given = in.value("porch_footings", json::object());
  const json post = given.value("post", json::object()), terrace = given.value("terrace", json::object());
  const json* firstPost = nullptr;
  const json* firstTerrace = nullptr;
  for (const json& o : *outdoor) {
    if (!firstPost && o.value("kind", std::string()) == "post") firstPost = &o;
    if (!firstTerrace && o.value("kind", std::string()) == "terrace") firstTerrace = &o;
  }
  const double gl = groundLevel(document).value_or(firstTerrace ? firstTerrace->value("top_z", 0.0) : firstPost->value("top_z", 0.0));
  draw::View view;
  view.spec.kind = draw::ViewKind::Section;
  view.spec.title = "構造詳細図（独立柱の基礎・テラス基礎の断面）";
  const auto P = [](double u, double v) { return gp_Pnt2d(u, v); };
  const auto concrete = [&](std::vector<gp_Pnt2d> loop, Pen pen = Pen::Cut) {
    Item fill;
    fill.kind = Item::Kind::Fill;
    fill.pen = Pen::Fill;
    fill.points = loop;
    view.items.push_back(fill);
    Item outline;
    outline.kind = Item::Kind::Polyline;
    outline.pen = pen;
    outline.closed = true;
    outline.points = std::move(loop);
    view.items.push_back(std::move(outline));
  };
  const auto line = [&](Pen pen, gp_Pnt2d a, gp_Pnt2d b) {
    Item l;
    l.kind = Item::Kind::Line;
    l.pen = pen;
    l.points = {a, b};
    view.items.push_back(std::move(l));
  };
  const auto dim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset) { view.dimensions.push_back({a, b, offset, fmt(a.Distance(b))}); };
  // The porch's floor over the footings: the first porch's top from the ground.
  double floorTop = gl;
  std::string postName;
  double postSize = 105.0;
  for (const json* o : {firstPost, firstTerrace}) {
    if (!o) continue;
    const Object* from = document.find(o->value("from", std::string()));
    if (const auto p = from ? porchOf(document, *from) : std::nullopt) {
      floorTop = std::max(floorTop, p->slope() ? p->topZ : p->topZ);
      postSize = p->spec.postSize;
      postName = p->name;
    }
  }
  double u = 0.0;
  // The post's footing: centred on u = 0.
  if (firstPost) {
    const double w = firstPost->value("width", 600.0), bottom = firstPost->value("bottom_z", gl - 400.0), top = firstPost->value("top_z", gl);
    concrete({P(-w / 2, bottom), P(w / 2, bottom), P(w / 2, top), P(-w / 2, top)});
    dim(P(-w / 2, bottom), P(w / 2, bottom), gp_Vec2d(0, -250));
    dim(P(w / 2, bottom), P(w / 2, top), gp_Vec2d(300, 0));
    // The porch's floor over it (the slab of the porch, drawn as seen) and the post up from it, cut off.
    if (floorTop > top + 1.0) {
      Item floor;
      floor.kind = Item::Kind::Polyline;
      floor.pen = Pen::Visible;
      floor.closed = true;
      floor.points = {P(-w / 2 - 300, top), P(w / 2 + 300, top), P(w / 2 + 300, floorTop), P(-w / 2 - 300, floorTop)};
      view.items.push_back(floor);
    }
    const double h = postSize / 2, postTop = floorTop + 700.0;
    Item column;
    column.kind = Item::Kind::Polyline;
    column.pen = Pen::Cut;
    column.points = {P(-h, postTop), P(-h, floorTop), P(h, floorTop), P(h, postTop)};
    view.items.push_back(column);
    line(Pen::Visible, P(-h - 40, postTop), P(h + 40, postTop));
    std::string words = "独立柱の基礎 " + fmt(w) + "角（鉄筋コンクリート造）";
    if (post.contains("rebar")) words += " " + post.value("rebar", std::string());
    view.bracingMarks.push_back({P(0, (bottom + top) / 2), words, 2.5});
    view.bracingMarks.back().area = true;  // lane drawpolish1: the footing's body
    std::string col = "柱 " + fmt(postSize) + "角";
    if (post.contains("hardware")) col += "　柱脚金物 " + post.value("hardware", std::string());
    view.bracingMarks.push_back({P(0, postTop + 250), col, 2.5});
    line(Pen::Ground, P(-w / 2 - 600, gl), P(w / 2 + 600, gl));
    dim(P(-w / 2, gl), P(-w / 2, bottom), gp_Vec2d(-350, 0));
    u = w / 2 + 1800.0;
  }
  // The terrace: its slab from the ground down and an edge band, centred at u.
  if (firstTerrace) {
    const double t = terrace.value("thickness", 150.0), ew = terrace.value("edge_width", 150.0), ed = terrace.value("edge_depth", 250.0);
    const double top = firstTerrace->value("top_z", gl), bottom = top - t, span = 1200.0;
    std::vector<gp_Pnt2d> loop{P(u, top), P(u + span, top), P(u + span, bottom)};
    if (ed > 0) {
      loop.push_back(P(u + ew, bottom));
      loop.push_back(P(u + ew, bottom - ed));
      loop.push_back(P(u, bottom - ed));
    } else {
      loop.push_back(P(u, bottom));
    }
    concrete(loop);
    dim(P(u + span, top), P(u + span, bottom), gp_Vec2d(250, 0));
    if (ed > 0) {
      dim(P(u, bottom - ed), P(u + ew, bottom - ed), gp_Vec2d(0, -250));
      dim(P(u, top), P(u, bottom - ed), gp_Vec2d(-350, 0));
    }
    if (floorTop > top + 1.0) {
      Item floor;
      floor.kind = Item::Kind::Polyline;
      floor.pen = Pen::Visible;
      floor.closed = true;
      floor.points = {P(u, top), P(u + span, top), P(u + span, floorTop), P(u, floorTop)};
      view.items.push_back(floor);
      dim(P(u, top), P(u, floorTop), gp_Vec2d(-350, 0));
    }
    line(Pen::Ground, P(u - 600, gl), P(u + span + 300, gl));
    view.bracingMarks.push_back({P(u + span / 2, top - t / 2), "テラス基礎（鉄筋コンクリート造）", 2.5});
    view.bracingMarks.back().area = true;
  }
  view.calculationNotes.push_back("基礎計画（generate_foundation の porch_footings）の寸法から描いた断面です。寸法の初期値は描くための値で、設計値ではありません。");
  view.calculationNotes.push_back("配筋・柱脚金物は入力の字のまま（照合していません）。地盤・支持力は基礎・地盤説明書によります。");
  if (!postName.empty()) view.calculationNotes.push_back("上の床は " + postName + " の床（" + levelText(floorTop, gl) + "）。");
  return view;
}

void addInnerStemDetail(draw::View& view, const json& manifest, double top, double base, double slab) {
  if (!manifest.is_object() || !manifest.contains("inputs")) return;
  const json& in = manifest.at("inputs");
  if (!in.contains("inner_stem_width") && !in.contains("inner_stem_height")) return;
  const double w = in.value("inner_stem_width", in.value("stem_width", 150.0));
  const double h = in.value("inner_stem_height", in.value("stem_height", 400.0));
  const double c = 2300.0;  // right of the outer stem's section, past its break
  const auto P = [](double u, double v) { return gp_Pnt2d(u, v); };
  std::vector<gp_Pnt2d> loop{P(c - 500, base), P(c - w / 2, base), P(c - w / 2, base + h), P(c + w / 2, base + h), P(c + w / 2, base),
                             P(c + 500, base)};
  if (slab > 0) {
    loop.push_back(P(c + 500, base - slab));
    loop.push_back(P(c - 500, base - slab));
  }
  draw::Item fill;
  fill.kind = draw::Item::Kind::Fill;
  fill.pen = draw::Pen::Fill;
  fill.points = loop;
  view.items.push_back(fill);
  draw::Item outline;
  outline.kind = draw::Item::Kind::Polyline;
  outline.pen = draw::Pen::Cut;
  outline.closed = slab > 0;
  outline.points = loop;
  view.items.push_back(outline);
  view.dimensions.push_back({P(c - w / 2, base + h), P(c + w / 2, base + h), gp_Vec2d(0, 250), fmt(w)});
  view.dimensions.push_back({P(c + w / 2, base), P(c + w / 2, base + h), gp_Vec2d(500, 0), fmt(h)});
  view.bracingMarks.push_back({P(c, base + h + 500), "内部の立上り", 2.5});
  if (std::abs(base + h - top) > 0.5)
    view.calculationNotes.push_back("内部の立上りの天端は外周より " + fmt(top - base - h) + " mm 低い（土台の下はパッキン等で調整：照合していません）。");
}
}  // namespace sbr::doc
