// Lane partdetail2 (docs/lanes/partdetail2.md). See EntrancePlatform.h.
#include "sbr/doc/EntrancePlatform.h"

#include <algorithm>
#include <cmath>

#include <Bnd_Box.hxx>
#include <gp_Vec.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Furnishing.h"

namespace sbr::doc {
std::vector<std::array<double, 6>> platformParts(const FurnishingSpec& s) {
  const double w = s.width / 2, t = s.board, z0 = s.mount, z1 = s.mount + s.height, back = std::min(20.0, s.depth / 8), side = std::min(30.0, s.width / 10);
  const double panel = std::min(t, 24.0), front = -s.depth + back;
  std::vector<std::array<double, 6>> out{{-w, -s.depth, z1 - t, w, 0, z1}};
  if (z1 - t - z0 < 5.0) return out;
  out.push_back({-w + side, front, z0, w - side, front + panel, z1 - t});  // the front board, a little back
  // The bearers across it, 455 apart at most.
  const double a = -w + side, b = w - side - panel;
  const int n = std::max(1, static_cast<int>(std::ceil((b - a) / 455.0)));
  for (int k = 0; k <= n; ++k) {
    const double x = a + (b - a) * k / n;
    out.push_back({x, front + panel, z0, x + panel, 0, z1 - t});
  }
  return out;
}

std::optional<StepFace> stepFaceNear(const Document& document, const gp_Pnt& at) {
  std::optional<StepFace> best;
  for (const EarthFloorShape& e : earthFloorsIn(document)) {
    if (e.outline.size() < 3 || e.top() > e.floorZ - 1.0) continue;
    if (std::abs(e.floorZ - at.Z()) > 1000.0) continue;  // another storey's
    gp_XYZ sum(0, 0, 0);
    for (const gp_Pnt& p : e.outline) sum += p.XYZ();
    const gp_Pnt middle(sum / static_cast<double>(e.outline.size()));
    for (const Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind"), room = o.attributes.find("earth_floor_room");
      if (kind == o.attributes.end() || kind->second != "entrance_step" || room == o.attributes.end() || room->second != e.room || !document.isVisible(o.id) || o.shape.IsNull()) continue;
      const Bnd_Box box = document.worldBounds(o);
      if (box.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      box.Get(x0, y0, z0, x1, y1, z1);
      StepFace f;
      f.step = o.id, f.room = e.room, f.name = e.name, f.drop = -e.floorOffset;
      if (x1 - x0 >= y1 - y0) {
        const bool under = middle.Y() < (y0 + y1) / 2;
        const double y = under ? y0 : y1;
        f.a = gp_Pnt(x0, y, e.top()), f.b = gp_Pnt(x1, y, e.top()), f.front = gp_Dir(0, under ? -1 : 1, 0);
      } else {
        const bool left = middle.X() < (x0 + x1) / 2;
        const double x = left ? x0 : x1;
        f.a = gp_Pnt(x, y0, e.top()), f.b = gp_Pnt(x, y1, e.top()), f.front = gp_Dir(left ? -1 : 1, 0, 0);
      }
      const gp_Vec along(f.a, f.b);
      const double length = along.Magnitude();
      if (length < 100.0) continue;
      const double t = std::clamp(gp_Vec(f.a, gp_Pnt(at.X(), at.Y(), e.top())).Dot(along) / length, 0.0, length);
      const gp_Pnt foot = f.a.Translated(along * (t / length));
      f.away = std::hypot(foot.X() - at.X(), foot.Y() - at.Y());
      if (!best || f.away < best->away) best = f;
    }
  }
  return best;
}

FurnishingFit fitPlatform(const Document& document, const FurnishingSpec& spec, const gp_Pnt& pick, bool keepWidth) {
  FurnishingFit out;
  out.spec = spec;
  out.place = furnishingPlace(pick, gp_Dir(0, -1, 0));
  const auto face = stepFaceNear(document, pick);
  if (!face || face->away > 3000.0) {
    out.said = "近くに上がり框（土間と床の段）が無いので、その場に置きます。先に室の「土間」› 土間にする で土間を作ると、框に付きます";
    return out;
  }
  const gp_Vec along(face->a, face->b);
  const double length = along.Magnitude();
  if (!keepWidth || out.spec.width > length) out.spec.width = std::floor(length);
  if (out.spec.guide && face->drop > 60.0) out.spec.height = std::round(face->drop / 2);
  const double half = out.spec.width / 2, t = std::clamp(gp_Vec(face->a, gp_Pnt(pick.X(), pick.Y(), face->a.Z())).Dot(along) / length, half, std::max(half, length - half));
  out.place = furnishingPlace(face->a.Translated(along * (t / length)), face->front);
  out.inRoom = true, out.room = face->name;
  const bool same = gp_Vec(1, 0, 0).Transformed(out.place).Dot(along) > 0;
  out.wallLeft = same ? -t : t - length, out.wallRight = same ? length - t : t;
  out.said = face->name + " の上がり框の前に置きます（高さは土間から）";
  return out;
}
}  // namespace sbr::doc
