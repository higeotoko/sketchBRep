#include "sbr/doc/EnvelopeDetails.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include <Bnd_Box.hxx>

#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {

std::string kindOf(const Object& o) {
  const auto k = o.attributes.find("kind");
  return k == o.attributes.end() ? std::string() : k->second;
}

std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.0f", v);
  return text;
}

struct Box {
  double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
};

std::optional<Box> boxOf(const Document& document, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = document.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  Box out;
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}

}  // namespace

std::optional<EnvelopeDetail> eaveDetail(const Document& document) {
  // The roof that reaches furthest to -Y (the southmost eave) and the outer wall under it.
  const Object* roof = nullptr;
  Box roofBox;
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "roof" || !document.isVisible(o.id)) continue;
    const auto b = boxOf(document, o);
    if (b && (!roof || b->y0 < roofBox.y0)) {
      roof = &o;
      roofBox = *b;
    }
  }
  if (!roof) return std::nullopt;
  const Object* wall = nullptr;
  Box wallBox;
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "wall" || !document.isVisible(o.id)) continue;
    const auto b = boxOf(document, o);
    if (!b || b->x1 - b->x0 < b->y1 - b->y0) continue;  // a wall running along X (its face to -Y)
    if (b->x1 < roofBox.x0 || b->x0 > roofBox.x1 || b->y0 < roofBox.y0) continue;  // under the roof
    if (b->z1 < roofBox.z0 - 1500 || b->z1 > roofBox.z1) continue;                // its top near the eave
    // The southmost such wall; of two, the taller (the one the eave stands on).
    if (!wall || b->y0 < wallBox.y0 - 1.0 || (std::abs(b->y0 - wallBox.y0) <= 1.0 && b->z1 > wallBox.z1)) {
      wall = &o;
      wallBox = *b;
    }
  }
  if (!wall) return std::nullopt;

  // The section through the wall's middle, seen from +X (its outside, -Y, on the left).
  const double x = (wallBox.x0 + wallBox.x1) / 2;
  const double eaveZ = roofBox.z0;
  draw::ViewSpec spec = draw::sectionView(gp_Pnt(x, (wallBox.y0 + wallBox.y1) / 2, eaveZ), gp_Dir(1, 0, 0));
  spec.title = "外壁・軒先の断面";
  spec.paperScale = 20;
  spec.hatchScale = 20;
  spec.sectionDepth = 200;
  spec.grid = false;
  spec.levels = false;
  // The window: from the eave's edge (and a little past it) to well inside the wall, from below the wall's top to above
  // the roof's edge.
  const auto uv = [&](double y, double z) {
    const gp_Vec d(spec.frame.Location(), gp_Pnt(x, y, z));
    return gp_Pnt2d(d.Dot(gp_Vec(spec.frame.XDirection())), d.Dot(gp_Vec(spec.frame.YDirection())));
  };
  const gp_Pnt2d a = uv(roofBox.y0 - 300, std::min(eaveZ, wallBox.z1) - 1200);
  const gp_Pnt2d b = uv(wallBox.y1 + 1500, std::max(eaveZ, wallBox.z1) + 900);
  spec.window = std::array<double, 4>{std::min(a.X(), b.X()), std::min(a.Y(), b.Y()), std::max(a.X(), b.X()),
                                      std::max(a.Y(), b.Y())};
  auto made = draw::makeView(document, spec);
  if (!made) return std::nullopt;
  EnvelopeDetail out;
  out.view = std::move(*made);
  out.view.spec.title = "構造詳細図（外壁・軒先の断面）";

  // The table of the build-ups.
  draw::Table& t = out.table;
  t.title = "外壁・屋根の構成";
  t.headers = {"部位", "層（外から・上から）", "厚さ (mm)", "断熱"};
  const auto layers = [&](const Object& o, const std::string& part) {
    const auto usage = Modeler::layerUsage(document, o);
    if (!usage || usage->layers.empty()) {
      t.rows.push_back({part, "層の入力なし（種類で層を決めると出ます）", "", ""});
      return;
    }
    const std::string insulation = Modeler::insulationText(o);
    for (std::size_t i = 0; i < usage->layers.size(); ++i)
      t.rows.push_back({i == 0 ? part + (usage->setName.empty() ? "" : "（" + usage->setName + "）") : "", usage->layers[i].name,
                        mm(usage->layers[i].thickness), i == 0 ? insulation : ""});
  };
  layers(*wall, "外壁");
  layers(*roof, "屋根");
  const StructuralSpecs specs = structuralSpecsOf(document);
  t.rows.push_back({"屋根ふき材の種別", specs.roofing.empty() ? "未入力（構造の仕様）" : specs.roofing, "", ""});
  t.rows.push_back({"軒の出", mm(std::max(0.0, wallBox.y0 - roofBox.y0)) + "（外壁の外面から屋根の端まで、この断面で）", "", ""});
  t.rows.push_back({"軒裏", "未入力（軒裏の仕上げ・防火の仕様は、モデルにまだ無い。ロードマップ A8-7）", "", ""});
  t.rows.push_back({"外壁の防火の仕様", "未入力（同上）", "", ""});
  t.notes = {"断面はモデルの外壁と屋根を、外壁の中ほどで切った物（1:20）。層の線と切り口はモデルの種類の層から描いている。",
             "法22条（屋根）・法23条／準防火地域（外壁・軒裏）の構造方法との照らし合わせは、まだしていない（ロードマップ A8-6 第2段）。"};
  return out;
}

}  // namespace sbr::doc
