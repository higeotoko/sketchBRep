// Lane porch2 (docs/lanes/porch2.md): the interior stems' own size and the outdoor footings of a foundation plan, on paper.
// See sbr/doc/FoundationOutdoor.h.
#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "sbr/doc/FoundationOutdoor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "FoundationSectionDraw.h"  // lane rebardraw1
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
  const std::string porchBars = porchBarWords(document);  // (codereview17: the terrace's too, as the bars' details have it)
  const json* firstPost = nullptr;
  const json* firstTerrace = nullptr;
  for (const json& o : *outdoor) {
    if (!firstPost && o.value("kind", std::string()) == "post") firstPost = &o;
    if (!firstTerrace && o.value("kind", std::string()) == "terrace") firstTerrace = &o;
  }
  const double gl = groundLevel(document).value_or(firstTerrace ? firstTerrace->value("top_z", 0.0) : firstPost->value("top_z", 0.0));
  // The porch's floor over the footings: the first porch's top from the ground.
  double floorTop = gl;
  std::string postName;
  double postSize = 105.0;
  for (const json* o : {firstPost, firstTerrace}) {
    if (!o) continue;
    const Object* from = document.find(o->value("from", std::string()));
    if (const auto p = from ? porchOf(document, *from) : std::nullopt) {
      floorTop = std::max(floorTop, p->topZ);
      postSize = p->spec.postSize;
      postName = p->name;
    }
  }
  // Lane rebardraw1: the post's footing and the terrace side by side, at 1:10 where they go on A3.
  using Mark = draw::SectionInk::Material;
  const auto P = [](double u, double v) { return gp_Pnt2d(u, v); };
  const auto arrange = [&](double scale, double* width, double* height) {
    draw::View view;
    view.spec.kind = draw::ViewKind::Section;
    view.spec.title = "構造詳細図（独立柱の基礎・テラス基礎の断面）";
    view.spec.paperScale = scale;
    draw::SectionInk ink(scale);
    const auto U = [&](double paper) { return ink.paper(paper); };
    const auto dim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset) { view.dimensions.push_back({a, b, offset, fmt(a.Distance(b))}); };
    const auto upright = [&](double u, double a, double b, double line) { dim(P(u, a), P(u, b), gp_Vec2d(line - u, 0)); };
    const auto ground = [&](double from, double to) {
      ink.line(Pen::Ground, P(from, gl), P(to, gl));
      ink.groundMark(P(from, gl), P(to, gl));
    };
    double lowest = gl, start = 0, u = 0, highest = floorTop;
    const double names = U(60), gap = U(8), terraceNames = U(48);
    const double floorOver = U(16);
    if (firstPost) {
      const double w = firstPost->value("width", 600.0), bottom = firstPost->value("bottom_z", gl - 400.0), top = firstPost->value("top_z", gl);
      std::vector<draw::SectionInk::Name> all;
      const double h = postSize / 2, postTop = floorTop + U(34), left = -w / 2 - floorOver, right = w / 2 + floorOver;
      // The post, cut off above; the porch's floor round it; the footing under it.
      ink.breakLine(P(h, postTop), P(-h, postTop));
      ink.body({P(-h, floorTop), P(h, floorTop), P(h, postTop), P(-h, postTop)}, Mark::None, {2});
      ink.line(Pen::Grid, P(0, bottom - U(3)), P(0, postTop + U(3)), 0.1);
      all.push_back({P(h * 0.5, floorTop + U(22)), "柱 " + fmt(postSize) + "角"});
      all.push_back({P(h * 0.5, floorTop + U(2)), "柱脚金物 " + (post.contains("hardware") ? post.value("hardware", std::string()) + "（形は製品の図による）" : std::string("未入力"))});
      if (floorTop > top + 1.0) {
        const draw::Loop floor{P(left, top), P(right, top), P(right, floorTop), P(left, floorTop)};
        ink.breakLine(floor[1], floor[2]), ink.breakLine(floor[3], floor[0]);
        ink.body(floor, porchConcrete(document), {1, 3}, 0.35);
        all.push_back({P(right - U(3), floorTop), "上の床"});
      }
      const std::string postBars = postBarWords(in, *firstPost);
      const Mark concrete = concreteByBars(postBars);
      ink.body({P(-w / 2, bottom), P(w / 2, bottom), P(w / 2, top), P(-w / 2, top)}, concrete);
      ink.groundMark(P(-w / 2, bottom), P(w / 2, bottom));
      all.push_back({P(w / 2 - U(3), bottom + (top - bottom) * 0.55), "独立柱の基礎 " + fmt(w) + "角" + concreteWords(concrete)});
      all.push_back({P(w / 2 - U(5), bottom + (top - bottom) * 0.3), "配筋 " + (postBars.empty() ? std::string("未入力") : postBars)});
      const double line = left - U(9);
      start = line - U(8);
      ground(line - U(5), floorTop > top + 1.0 && gl > top ? left : -w / 2);
      ground(w / 2, right);
      dim(P(-w / 2, bottom), P(w / 2, bottom), gp_Vec2d(0, -U(9)));
      upright(-w / 2, bottom, top, line);
      if (floorTop > top + 1.0) upright(left, top, floorTop, line);
      ink.names(all, right + gap, names, postTop, bottom - U(4));
      ink.words(P(-w / 2, bottom - U(17)), "独立柱の基礎", 0, 1, 3.5);
      lowest = bottom, highest = postTop;
      u = right + gap + names + U(26);
    }
    double end = u - U(26);
    if (firstTerrace) {
      const double t = terrace.value("thickness", 150.0), ew = terrace.value("edge_width", 150.0), ed = std::max(0.0, terrace.value("edge_depth", 250.0));
      const double top = firstTerrace->value("top_z", gl), bottom = top - t;
      if (!firstPost) start = -U(26);
      const double span = std::clamp(U(372 - 46) + start - u - gap - terraceNames, ew + U(20), 1200.0);
      std::vector<draw::SectionInk::Name> all;
      if (floorTop > top + 1.0) {
        const draw::Loop floor{P(u, top), P(u + span, top), P(u + span, floorTop), P(u, floorTop)};
        ink.breakLine(floor[1], floor[2]);
        ink.body(floor, porchConcrete(document), {1}, 0.35);
        all.push_back({P(u + span - U(3), floorTop), "上の床"});
      }
      std::vector<gp_Pnt2d> loop{P(u, top), P(u + span, top), P(u + span, bottom)};
      if (ed > 0) loop.insert(loop.end(), {P(u + ew, bottom), P(u + ew, bottom - ed), P(u, bottom - ed)});
      else loop.push_back(P(u, bottom));
      ink.breakLine(loop[1], loop[2]);
      const Mark concrete = porchConcrete(document);
      ink.body(loop, concrete, {1});
      ink.groundMark(P(u + (ed > 0 ? ew : 0), bottom), P(u + span, bottom));
      if (ed > 0) ink.groundMark(P(u, bottom - ed), P(u + ew, bottom - ed));
      all.push_back({P(u + span - U(3), bottom), "テラス基礎" + concreteWords(concrete)});
      all.push_back({P(u + span - U(6), bottom), "配筋 " + (porchBars.empty() ? std::string("未入力") : porchBars)});
      const double line = u - U(9);
      ground(line - U(5), u);
      upright(u, bottom, top, line);
      if (ed > 0) upright(u, bottom - ed, bottom, line), dim(P(u, bottom - ed), P(u + ew, bottom - ed), gp_Vec2d(0, -U(9)));
      if (floorTop > top + 1.0 && !firstPost) upright(u, top, floorTop, line);  // (else beside the post)
      ink.names(all, u + span + gap, terraceNames, std::max(floorTop, top) + U(6), bottom - ed - U(4));
      ink.words(P(u, bottom - ed - U(17)), "テラス基礎", 0, 1, 3.5);
      lowest = std::min(lowest, bottom - ed);
      end = u + span + gap + terraceNames;
    }
    view.items = ink.take();
    view.hatchPatterns = ink.patterns();
    const double zero = setLevelDatum(document, view);  // the set's one ±0
    view.levels.push_back({gl, "GL", gl - zero});
    if (floorTop > gl + 1.0) view.levels.push_back({floorTop, "床の上端", floorTop - zero});
    *width = end - start + U(44), *height = highest - lowest + U(26);
    return view;
  };
  double width = 0, height = 0;
  draw::View view = arrange(10.0, &width, &height);
  if (!fitsA3(width, height, 10.0, std::vector<std::string>(4))) view = arrange(20.0, &width, &height);
  view.calculationNotes.push_back("基礎計画（generate_foundation の porch_footings）の寸法から描いた断面です。寸法の初期値は描くための値で、設計値ではありません。");
  view.calculationNotes.push_back("配筋・柱脚金物は入力の字のままです（照合していません。並べ方・かぶりは入力に無いので、鉄筋の形は描いていません）。地盤・支持力は基礎・地盤説明書によります。");
  if (!postName.empty()) view.calculationNotes.push_back("上の床は " + postName + " の床（" + levelText(floorTop, gl) + "）。");
  return view;
}
}  // namespace sbr::doc
