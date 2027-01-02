#include "sbr/doc/Document.h"

#include "SiteOutward.h"  // lane houses3
#include "sbr/Codec.h"
#include "sbr/geom/Operations.h"

#include <Bnd_Box.hxx>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <functional>
#include <unordered_set>

#include <sstream>

#include <BRepBndLib.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <BRep_Builder.hxx>
#include <Standard_Failure.hxx>
#include <GProp_GProps.hxx>
#include <gp_Ax2.hxx>
#include <gp_Pln.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Vec2d.hxx>
#include <TopoDS.hxx>
#include <TopLoc_Location.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Wire.hxx>
#include <gp.hxx>

namespace sbr::doc {
namespace {

const Object* findIn(const std::vector<Object>& objects, const ObjectId& id) {
  for (const Object& o : objects) {
    if (o.id == id) return &o;
  }
  return nullptr;
}

gp_Trsf worldIn(const std::vector<Object>& objects, const Object& object) {
  gp_Trsf t = object.transform;
  const Object* parent = findIn(objects, object.parent);
  int guard = 0;
  while (parent && guard++ < 1000) {
    t = parent->transform * t;
    parent = findIn(objects, parent->parent);
  }
  return t;
}

TopoDS_Shape placed(const TopoDS_Shape& shape, const gp_Trsf& t) {
  if (shape.IsNull() || t.Form() == gp_Identity) return shape;
  try {
    return shape.Moved(TopLoc_Location(t));
  } catch (const Standard_Failure&) {
    // OCCT 7 refuses a location with scale or mirror ("Moving with scaling
    // transformation is forbidden"); OCCT 8 accepts it. Keep the shared
    // location where allowed (sub-shape identity), else place a copy.
    return BRepBuilderAPI_Transform(shape, t, true).Shape();
  }
}

}  // namespace

bool secondParagraphRoad(const std::string& kind) {
  if (kind.find("2項") != std::string::npos || kind.find("２項") != std::string::npos || kind.find("みなし道路") != std::string::npos) return true;
  return kind.find("二項") != std::string::npos && kind.find("四十三条") == std::string::npos;  // 法第四十三条第二項: no 後退
}

std::string roadContactIssue(const std::vector<SiteRoadEdge>& roads) {
  if (roads.empty() || !std::all_of(roads.begin(), roads.end(), [](const SiteRoadEdge& r) { return r.road->frontageMm > 0 && r.road->frontageMm < 2000.0; }))
    return {};
  return "要確認：道路に接する長さが 2 m 未満です（建築基準法第43条第1項）。同条第2項の認定・許可があるかを確かめます。";
}

bool setbackNotTaken(const SiteBoundary& site) {
  const auto open = [](const SiteRoad& r) { return secondParagraphRoad(r.kind) && !(r.widthMm > 0); };
  return (site.road && open(*site.road)) || std::any_of(site.otherRoads.begin(), site.otherRoads.end(), open);
}

Result<SiteBoundaryGeometry> Document::siteBoundaryGeometry(const ObjectId& id) const {
  using R = Result<SiteBoundaryGeometry>;
  const auto* object = find(id);
  if (!object || object->shape.IsNull()) return R::failure("敷地境界の輪郭が見つかりません。指定し直します");
  const char* invalid = "敷地境界には、交差しない閉じた水平の折れ線か、水平面を1つ選びます";
  try {
    const TopoDS_Shape shape = BRepBuilderAPI_Copy(worldShape(*object), true, false).Shape();
    TopoDS_Wire wire;
    if (shape.ShapeType() == TopAbs_WIRE) {
      wire = TopoDS::Wire(shape);
    } else if (shape.ShapeType() == TopAbs_FACE) {
      // A coplanar building profile can punch an interior hole in this face.
      // The site is defined by the outside loop, independent of those edits.
      wire = BRepTools::OuterWire(TopoDS::Face(shape));
    } else {
      return R::failure(invalid);
    }
    if (wire.IsNull() || !BRep_Tool::IsClosed(wire)) return R::failure(invalid);
    SiteBoundaryGeometry out;
    for (BRepTools_WireExplorer edges(wire); edges.More(); edges.Next()) {
      if (BRepAdaptor_Curve(edges.Current()).GetType() != GeomAbs_Line) return R::failure(invalid);
      out.vertices.push_back(BRep_Tool::Pnt(edges.CurrentVertex()));
    }
    if (out.vertices.size() < 3) return R::failure(invalid);
    const gp_Pnt& origin = out.vertices.front();
    for (const gp_Pnt& vertex : out.vertices)
      if (std::abs(vertex.Z() - origin.Z()) > tolerance::kLinear) return R::failure(invalid);
    BRepBuilderAPI_MakeFace builder(gp_Pln(origin, gp::DZ()), wire, true);
    if (!builder.IsDone() || !BRepCheck_Analyzer(builder.Face()).IsValid()) return R::failure(invalid);
    GProp_GProps props;
    BRepGProp::SurfaceProperties(builder.Face(), props);
    out.areaMm2 = props.Mass();
    if (!std::isfinite(out.areaMm2) || out.areaMm2 <= tolerance::kLinear) return R::failure(invalid);
    out.outlineAreaMm2 = out.areaMm2;
    out.counted = out.vertices;
    // Lane draw5: the registered site's 法42条2項 roads entered under 4 m: the outline cut back to each one's setback line
    // (令第2条第1項第1号 ただし書); the parts beyond kept for the drawings.
    if (settings().siteBoundary && settings().siteBoundary->outline == id) {
      // The polygon's part on one side of a line (Sutherland–Hodgman): `side` > 0 kept.
      const auto clip = [](const std::vector<gp_Pnt>& poly, const std::function<double(const gp_Pnt&)>& side) {
        std::vector<gp_Pnt> kept;
        for (std::size_t i = 0; i < poly.size(); ++i) {
          const gp_Pnt& p = poly[i];
          const gp_Pnt& q = poly[(i + 1) % poly.size()];
          const double sp = side(p), sq = side(q);
          if (sp >= 0) kept.push_back(p);
          if ((sp >= 0) != (sq >= 0)) {
            const double t = sp / (sp - sq);
            kept.emplace_back(p.X() + (q.X() - p.X()) * t, p.Y() + (q.Y() - p.Y()) * t, p.Z());
          }
        }
        return kept;
      };
      const auto area = [](const std::vector<gp_Pnt>& poly) {
        double a = 0;
        for (std::size_t i = 0; i < poly.size(); ++i) {
          const gp_Pnt& p = poly[i];
          const gp_Pnt& q = poly[(i + 1) % poly.size()];
          a += p.X() * q.Y() - q.X() * p.Y();
        }
        return std::abs(a) / 2;
      };
      for (const SiteRoadEdge& on : siteRoadEdges(out)) {
        const SiteRoad& road = *on.road;
        if (!secondParagraphRoad(road.kind) || !(road.widthMm > 0) || road.widthMm >= 4000.0) continue;
        gp_Vec2d along(on.edge[1].X() - on.edge[0].X(), on.edge[1].Y() - on.edge[0].Y());
        if (along.Magnitude() < tolerance::kLinear) continue;
        along.Normalize();
        const gp_Vec outside = detail::siteOutward(out.vertices, on.edge[0], on.edge[1]);  // towards the road (lane houses3)
        const gp_Vec2d outward(outside.X(), outside.Y());
        // The setback line: 2 m from the centre line (width / 2 out from the edge), on the site's side.
        const gp_XY onLine = gp_XY(on.edge[0].X(), on.edge[0].Y()) + outward.XY() * (road.widthMm / 2 - 2000.0);
        const auto beyond = [&](const gp_Pnt& p) { return gp_Vec2d(gp_Pnt2d(onLine), gp_Pnt2d(p.X(), p.Y())).Dot(outward); };
        auto part = clip(out.vertices, beyond);
        if (part.size() >= 3 && area(part) > 1.0) out.setbackParts.push_back(std::move(part));
        out.counted = clip(out.counted, [&](const gp_Pnt& p) { return -beyond(p); });
      }
      if (!out.setbackParts.empty() && out.counted.size() >= 3) {
        out.areaMm2 = area(out.counted);
        out.setbackMm2 = out.outlineAreaMm2 - out.areaMm2;
      } else {
        out.setbackParts.clear();
        out.counted = out.vertices;
      }
    }
    return out;
  } catch (const Standard_Failure&) {
    return R::failure(invalid);
  }
}

std::optional<std::array<gp_Pnt, 2>> SiteBoundaryGeometry::matchEdge(const gp_Pnt& a, const gp_Pnt& b) const {
  for (std::size_t i = 0; i < vertices.size(); ++i) {
    const gp_Pnt& p = vertices[i];
    const gp_Pnt& q = vertices[(i + 1) % vertices.size()];
    // Lane houses6b (D-5): in plan: an edge given with the ground's heights at its ends is the outline's edge all the same.
    const auto same = [](const gp_Pnt& u, const gp_Pnt& v) { return std::hypot(u.X() - v.X(), u.Y() - v.Y()) <= tolerance::kLinear; };
    if ((same(p, a) && same(q, b)) || (same(p, b) && same(q, a)))
      return std::array<gp_Pnt, 2>{p, q};
  }
  return std::nullopt;
}

std::optional<std::array<gp_Pnt, 2>> Document::siteRoadEdge(const SiteBoundaryGeometry& geometry) const {
  if (!settings().siteBoundary || !settings().siteBoundary->road) return std::nullopt;
  const auto& boundary = *settings().siteBoundary;
  const Object* outline = find(boundary.outline);
  if (!outline) return std::nullopt;
  const gp_Trsf toWorld = worldTransform(*outline);
  const auto& edge = boundary.road->localEdge;
  const auto point = [&](std::size_t i) {
    return gp_Pnt(edge[i][0], edge[i][1], edge[i][2]).Transformed(toWorld);
  };
  return geometry.matchEdge(point(0), point(1));
}

std::vector<SiteRoadEdge> Document::siteRoadEdges(const SiteBoundaryGeometry& geometry) const {
  std::vector<SiteRoadEdge> out;
  const auto& boundary = settings().siteBoundary;
  if (!boundary) return out;
  const Object* outline = find(boundary->outline);
  if (!outline) return out;
  const gp_Trsf toWorld = worldTransform(*outline);
  const auto add = [&](const SiteRoad& road, bool first) {
    const auto point = [&](std::size_t i) {
      return gp_Pnt(road.localEdge[i][0], road.localEdge[i][1], road.localEdge[i][2]).Transformed(toWorld);
    };
    if (const auto edge = geometry.matchEdge(point(0), point(1))) out.push_back({*edge, &road, first});
  };
  if (boundary->road) add(*boundary->road, true);
  for (const SiteRoad& road : boundary->otherRoads) add(road, false);
  return out;
}

bool Document::siteRoadsOnOutline(const SiteBoundaryGeometry& geometry) const {
  const auto& boundary = settings().siteBoundary;
  if (!boundary) return true;
  return siteRoadEdges(geometry).size() == (boundary->road ? 1u : 0u) + boundary->otherRoads.size();
}

Result<SiteGroundPlacement> Document::siteGroundBuildingPlacement(const ObjectId& outline, const ObjectId& building) const {
  using R = Result<SiteGroundPlacement>;
  const auto* object = find(building);
  if (!object) return R::failure("関連付けた建物が見つかりません。建物を選び直します");
  if (building == outline || (settings().siteBoundary && building == settings().siteBoundary->outline))
    return R::failure("関連付けには敷地境界・接地外周と別の建物を選びます");
  const auto kind = object->kind();
  if (kind != ObjectKind::Group && kind != ObjectKind::Solid && kind != ObjectKind::Shell && kind != ObjectKind::Instance)
    return R::failure("関連付けには建物のグループ、立体、シェル、コンポーネントを選びます");
  SiteGroundPlacement placement{building};
  const auto world = worldTransform(*object);
  std::size_t i = 0;
  for (int row = 1; row <= 3; ++row) {
    for (int col = 1; col <= 4; ++col) {
      const double value = world.Value(row, col);
      if (!std::isfinite(value)) return R::failure("建物の現在位置を確認できません");
      placement.worldTransform[i++] = value;
    }
  }
  return placement;
}

ObjectId Document::frameOnSiteGround(const ObjectId& outline) const {
  const auto geometry = siteBoundaryGeometry(outline);
  if (!geometry) return {};
  const Object* frame = nullptr;
  for (const Object& o : objects()) {
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (!group || group->constructionFrame.empty()) continue;
    if (frame) return {};  // more than one: the person chooses
    frame = &o;
  }
  if (!frame) return {};
  Bnd_Box box;  // of its columns (the frame's own bounds hold its endless grid lines)
  for (const ObjectId& id : subtree(frame->id)) {
    const Object* o = find(id);
    const auto kind = o ? o->attributes.find("kind") : std::map<std::string, std::string>::const_iterator();
    if (o && kind != o->attributes.end() && (kind->second == "column" || kind->second == "through_column")) box.Add(worldBounds(*o));
  }
  if (box.IsVoid()) return {};
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  return overSitePerimeter(geometry->vertices, (x0 + x1) / 2, (y0 + y1) / 2) ? frame->id : ObjectId{};
}

bool overSitePerimeter(const std::vector<gp_Pnt>& vertices, double x, double y) {
  if (vertices.empty()) return false;
  double x0 = vertices.front().X(), x1 = x0, y0 = vertices.front().Y(), y1 = y0;
  for (const gp_Pnt& p : vertices) {
    x0 = std::min(x0, p.X());
    x1 = std::max(x1, p.X());
    y0 = std::min(y0, p.Y());
    y1 = std::max(y1, p.Y());
  }
  return x > x0 && x < x1 && y > y0 && y < y1;
}

Status Document::checkSiteGroundPlacement(const SiteGround& ground) const {
  if (!ground.placement) return Status::success();
  const auto current = siteGroundBuildingPlacement(ground.outline, ground.placement->building);
  if (!current) return Status::failure(current.error());
  for (std::size_t i = 0; i < current->worldTransform.size(); ++i) {
    const double toleranceMmOrRatio = i % 4 == 3 ? tolerance::kLinear : tolerance::kAngular;
    if (std::abs(current->worldTransform[i] - ground.placement->worldTransform[i]) > toleranceMmOrRatio)
      return Status::failure("建物の配置が変わりました。接地外周と測点を再照合します");
  }
  return Status::success();
}

Result<SiteGroundReport> Document::siteGroundReport(const SiteGround& ground) const {
  using R = Result<SiteGroundReport>;
  const auto& boundary = settings().siteBoundary;
  if (!boundary) return R::failure("先に敷地境界を指定します");
  if (boundary->outline == ground.outline) return R::failure("建物が地面に接する輪郭を別に選びます");
  if (ground.datum.empty() || ground.source.empty()) return R::failure("高さの基準点と確認資料を入力します");
  const auto geometry = siteBoundaryGeometry(ground.outline);
  if (!geometry) return R::failure("接地外周には、交差しない閉じた水平の折れ線か水平面を指定します");
  const auto& samples = ground.samples;
  const std::size_t n = geometry->vertices.size();
  const char* mismatch = "接地外周と測点が一致しません。輪郭と高さを確認して再入力します";
  if (samples.size() != n) return R::failure(mismatch);
  for (const auto& row : samples)
    for (double value : row)
      if (!std::isfinite(value)) return R::failure("すべての測点に有限の座標と高さを入力します");
  const auto matches = [&](std::size_t vertex, std::size_t sample) {
    const auto& p = geometry->vertices[vertex];
    const auto& q = samples[sample];
    return std::hypot(p.X() - q[0], p.Y() - q[1]) <= tolerance::kLinear;
  };
  // Accept either traversal and a different start point, keeping point IDs stable in the report.
  std::vector<gp_Pnt> ordered;
  for (std::size_t start = 0; start < n && ordered.empty(); ++start) {
    if (!matches(start, 0)) continue;
    for (const std::size_t step : {std::size_t{1}, n - 1}) {
      std::size_t vertex = start;
      while (ordered.size() < n && matches(vertex, ordered.size())) {
        ordered.push_back(geometry->vertices[vertex]);
        vertex = (vertex + step) % n;
      }
      if (ordered.size() == n) break;
      ordered.clear();
    }
  }
  if (ordered.empty()) return R::failure(mismatch);
  SiteGroundReport out;
  out.vertices = std::move(ordered);
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    const double length = std::hypot(out.vertices[j].X() - out.vertices[i].X(),
                                     out.vertices[j].Y() - out.vertices[i].Y());
    out.lengthMm += length;
    out.heightsMm.push_back(samples[i][2]);
    out.lengthsMm.push_back(length);
    out.weightedSumMm2 += length * (samples[i][2] / 2 + samples[j][2] / 2);
  }
  if (!(out.lengthMm > 0) || !std::isfinite(out.lengthMm) || !std::isfinite(out.weightedSumMm2) ||
      !std::isfinite(out.averageMm())) return R::failure("接地外周の参考平均を計算できません");
  return out;
}

Result<TopoDS_Shape> buildDefinitionShape(const ComponentDefinition& definition,
                                          const RegenContext& context) {
  (void)context;
  TopoDS_Compound compound;
  BRep_Builder builder;
  builder.MakeCompound(compound);
  int count = 0;
  for (const Object& o : definition.objects) {
    if (o.shape.IsNull()) continue;
    builder.Add(compound, placed(o.shape, worldIn(definition.objects, o)));
    ++count;
  }
  if (count == 0) return Result<TopoDS_Shape>::failure("Component definition is empty");
  return TopoDS_Shape(compound);
}

Result<ComponentDefinition> applyOverrides(const ComponentDefinition& definition,
                                           const std::vector<ParameterOverride>& overrides,
                                           const RegenContext& context,
                                           std::vector<ParameterOverride>* dropped) {
  ComponentDefinition result = definition;
  std::vector<std::string> touched;
  for (const ParameterOverride& p : overrides) {
    Object* target = nullptr;
    for (Object& o : result.objects) {
      if (o.id == p.object) target = &o;
    }
    if (!target || !setParameter(target->recipe, p.key, p.value)) {
      if (dropped) dropped->push_back(p);
      continue;
    }
    if (std::find(touched.begin(), touched.end(), p.object) == touched.end()) touched.push_back(p.object);
  }
  for (Object& o : result.objects) {
    if (std::find(touched.begin(), touched.end(), o.id) == touched.end()) continue;
    const Status built = rebuild(o, context);
    if (!built) return Result<ComponentDefinition>::failure("'" + o.name + "': " + built.message());
  }
  if (!touched.empty()) {
    auto shape = buildDefinitionShape(result, context);
    if (!shape) return Result<ComponentDefinition>::failure(shape.error());
    result.shape = shape.value();
  }
  return result;
}

gp_Trsf componentMirror() {
  gp_Trsf m;
  m.SetMirror(gp_Ax2(gp::Origin(), gp::DX()));
  return m;
}

Result<TopoDS_Shape> buildInstanceShape(const ComponentDefinition& definition, const ComponentInstance& instance,
                                        const RegenContext& context) {
  if (definition.shape.IsNull()) return Result<TopoDS_Shape>::failure("Component definition is empty");
  TopoDS_Shape shape = definition.shape;
  if (!instance.overrides.empty()) {
    auto variant = applyOverrides(definition, instance.overrides, context);
    if (!variant) return Result<TopoDS_Shape>::failure(variant.error());
    shape = variant.value().shape;
  }
  if (instance.mirrored) {
    // A copy, so the geometry itself is mirrored (faces stay outward).
    BRepBuilderAPI_Transform mirror(shape, componentMirror(), true);
    if (!mirror.IsDone()) return Result<TopoDS_Shape>::failure("The component could not be mirrored");
    shape = mirror.Shape();
  }
  for (const StretchOp& op : instance.stretches) {
    auto stretched =
        geom::stretchShape(shape, geom::stretchTransform(op.center, op.xDir, op.yDir, op.fx, op.fy, op.fz));
    if (!stretched) return Result<TopoDS_Shape>::failure("The placement could not be stretched: " + stretched.error());
    shape = stretched.value();
  }
  return shape;
}

std::string placementKey(const ComponentInstance& instance) {
  std::ostringstream key;
  key.precision(17);
  key << instance.mirrored;
  for (const ParameterOverride& p : instance.overrides) key << '|' << p.object << '/' << p.key << '=' << p.value;
  for (const StretchOp& op : instance.stretches) {
    key << "|s" << op.center.X() << ',' << op.center.Y() << ',' << op.center.Z() << ',' << op.xDir.X() << ','
        << op.xDir.Y() << ',' << op.xDir.Z() << ',' << op.yDir.X() << ',' << op.yDir.Y() << ',' << op.yDir.Z() << ','
        << op.fx << ',' << op.fy << ',' << op.fz;
  }
  return key.str();
}

void Document::invalidateIndex() const {
  indexValid_ = false;
  childrenValid_ = false;
  index_.clear();
  children_.clear();
}

void Document::ensureIndex() const {
  if (indexValid_) return;
  index_.clear();
  index_.reserve(objects_.size());
  for (std::size_t i = 0; i < objects_.size(); ++i) index_.emplace(objects_[i].id, i);
  indexValid_ = true;
}

void Document::ensureChildren() const {
  if (childrenValid_) return;
  children_.clear();
  for (const Object& o : objects_) {
    if (!o.parent.empty()) children_[o.parent].push_back(o.id);
  }
  childrenValid_ = true;
}

const Object* Document::find(const ObjectId& id) const {
  const auto i = indexOf(id);
  return i ? &objects_[*i] : nullptr;
}

std::optional<std::size_t> Document::indexOf(const ObjectId& id) const {
  if (id.empty()) return std::nullopt;
  ensureIndex();
  const auto it = index_.find(id);
  if (it == index_.end()) return std::nullopt;
  return it->second;
}

std::vector<ObjectId> Document::children(const ObjectId& id) const {
  if (id.empty()) return {};
  ensureChildren();
  const auto it = children_.find(id);
  return it == children_.end() ? std::vector<ObjectId>{} : it->second;
}

std::vector<ObjectId> Document::subtree(const ObjectId& id) const {
  std::vector<ObjectId> out;
  if (!find(id)) return out;
  out.push_back(id);
  for (std::size_t i = 0; i < out.size(); ++i) {
    for (const ObjectId& c : children(out[i])) out.push_back(c);
  }
  return out;
}

ObjectId Document::rootOf(const ObjectId& id) const {
  const Object* o = find(id);
  int guard = 0;
  while (o && !o->parent.empty() && guard++ < 1000) {
    const Object* p = find(o->parent);
    if (!p) break;
    o = p;
  }
  return o ? o->id : ObjectId();
}

bool Document::isAncestor(const ObjectId& ancestor, const ObjectId& id) const {
  const Object* o = find(id);
  int guard = 0;
  while (o && !o->parent.empty() && guard++ < 1000) {
    if (o->parent == ancestor) return true;
    o = find(o->parent);
  }
  return false;
}

bool Document::isVisible(const ObjectId& id) const {
  const Object* o = find(id);
  int guard = 0;
  while (o && guard++ < 1000) {
    if (!o->visible || settings_.hiddenTags.count(o->layer)) return false;
    if (o->parent.empty()) return true;
    o = find(o->parent);
  }
  return o != nullptr;
}

gp_Trsf Document::parentTransform(const Object& object) const {
  const Object* parent = find(object.parent);
  return parent ? worldTransform(*parent) : gp_Trsf();
}

gp_Trsf Document::worldTransform(const Object& object) const {
  gp_Trsf t = object.transform;
  const Object* parent = find(object.parent);
  int guard = 0;
  while (parent && guard++ < 1000) {
    t = parent->transform * t;
    parent = find(parent->parent);
  }
  return t;
}

TopoDS_Shape Document::worldShape(const Object& object) const {
  return placed(object.shape, worldTransform(object));
}

Bnd_Box Document::worldBounds(const Object& object) const {
  if (object.shape.IsNull()) return Bnd_Box();
  // Placement of the world shape: the object's world transform and its
  // shape's own location (no world shape built to find it out).
  const gp_Trsf t = worldTransform(object) * object.shape.Location().Transformation();
  std::array<double, 12> placement{};
  for (int r = 1; r <= 3; ++r) {
    for (int c = 1; c <= 4; ++c) placement[static_cast<std::size_t>((r - 1) * 4 + c - 1)] = t.Value(r, c);
  }
  // Kept on the object itself (no lookup: loops over thousands of objects
  // ask it of each).
  if (object.boundsShape.IsNull() || object.boundsShape.TShape() != object.shape.TShape() ||
      object.boundsPlacement != placement) {
    object.boundsShape = object.shape;
    object.boundsPlacement = placement;
    object.bounds = Bnd_Box();
    BRepBndLib::Add(worldShape(object), object.bounds);
  }
  return object.bounds;
}

TopoDS_Shape Document::worldShape(const ObjectId& id) const {
  const Object* o = find(id);
  return o ? worldShape(*o) : TopoDS_Shape();
}

const ComponentDefinition* Document::findDefinition(const std::string& id) const {
  for (const ComponentDefinition& d : definitions_) {
    if (d.id == id) return &d;
  }
  return nullptr;
}

std::size_t Document::instanceCount(const std::string& definitionId) const {
  std::size_t n = 0;
  for (const Object& o : objects_) {
    const auto* c = std::get_if<ComponentInstance>(&o.recipe.base);
    if (c && c->definitionId == definitionId) ++n;
  }
  return n;
}

RegenContext Document::regenContext() const {
  RegenContext context;
  context.definitionShape = [this](const std::string& id) -> std::optional<TopoDS_Shape> {
    const ComponentDefinition* d = findDefinition(id);
    if (!d || d->shape.IsNull()) return std::nullopt;
    return d->shape;
  };
  context.instanceShape = [this](const ComponentInstance& instance) -> Result<TopoDS_Shape> {
    const ComponentDefinition* d = findDefinition(instance.definitionId);
    if (!d) return Result<TopoDS_Shape>::failure("Unknown component definition " + instance.definitionId);
    std::ostringstream key;
    key << instance.definitionId << '|' << placementKey(instance);
    auto it = variants_.find(key.str());
    if (it != variants_.end() && it->second.definitionShape.IsSame(d->shape)) return it->second.shape;
    RegenContext plain;
    plain.definitionShape = [this](const std::string& id) -> std::optional<TopoDS_Shape> {
      const ComponentDefinition* def = findDefinition(id);
      if (!def || def->shape.IsNull()) return std::nullopt;
      return def->shape;
    };
    auto shape = buildInstanceShape(*d, instance, plain);
    if (shape) variants_[key.str()] = VariantEntry{d->shape, shape.value()};
    return shape;
  };
  return context;
}

// Lane blankwalk2: a sign (a point and its words, no body) at the top of the model, as placeDevice makes it.
static bool isBareDevice(const Object& o) {
  const auto kind = o.attributes.find("kind");
  return kind != o.attributes.end() && kind->second == "device" && o.parent.empty() && std::holds_alternative<TextNote>(o.recipe.base) && !o.isContainer();
}

void Document::insert(Object object, std::optional<std::size_t> index) {
  if (isBareDevice(object)) ++devicesOnly_;
  const std::size_t at = std::min(index.value_or(objects_.size()), objects_.size());
  const ObjectId id = object.id;
  const ObjectId parent = object.parent;
  if (at == objects_.size() && indexValid_) {
    // Appending keeps the indexes valid (children stay in list order).
    index_[id] = objects_.size();
    if (!parent.empty() && childrenValid_) children_[parent].push_back(id);
  } else {
    invalidateIndex();
  }
  objects_.insert(objects_.begin() + static_cast<std::ptrdiff_t>(at), std::move(object));
  touch(id);
  notify();
}

void Document::replace(const Object& object) {
  const auto i = indexOf(object.id);
  if (!i) return;
  Object& o = objects_[*i];
  if (o.parent != object.parent) childrenValid_ = false;  // positions stay
  if (isBareDevice(o) && isBareDevice(object)) ++devicesOnly_;
  o = object;
  touch(object.id);
  notify();
}

void Document::remove(const ObjectId& id) {
  const auto i = indexOf(id);
  if (!i) return;
  if (isBareDevice(objects_[*i])) ++devicesOnly_;
  objects_.erase(objects_.begin() + static_cast<std::ptrdiff_t>(*i));
  invalidateIndex();
  touch(id);
  notify();
}

void Document::removeMany(const std::vector<ObjectId>& ids) {
  if (ids.empty()) return;
  const std::unordered_set<ObjectId> going(ids.begin(), ids.end());
  for (const ObjectId& id : ids)
    if (const auto i = indexOf(id); i && isBareDevice(objects_[*i])) ++devicesOnly_;
  objects_.erase(std::remove_if(objects_.begin(), objects_.end(),
                                [&](const Object& o) { return going.count(o.id) > 0; }),
                 objects_.end());
  invalidateIndex();
  for (const ObjectId& id : ids) touch(id);
  notify();
}

void Document::insertMany(std::vector<std::pair<Object, std::optional<std::size_t>>> objects) {
  if (objects.empty()) return;
  bool appended = true;
  for (auto& [object, index] : objects) {
    const std::size_t at = std::min(index.value_or(objects_.size()), objects_.size());
    appended = appended && at == objects_.size();
    const ObjectId id = object.id;
    if (isBareDevice(object)) ++devicesOnly_;
    objects_.insert(objects_.begin() + static_cast<std::ptrdiff_t>(at), std::move(object));
    if (appended && indexValid_) {
      index_[id] = objects_.size() - 1;
      if (!objects_.back().parent.empty() && childrenValid_) children_[objects_.back().parent].push_back(id);
    }
    touch(id);
  }
  if (!appended) invalidateIndex();
  notify();
}

void Document::replaceMany(const std::vector<const Object*>& objects) {
  if (objects.empty()) return;
  for (const Object* object : objects) {
    const auto i = indexOf(object->id);
    if (!i) continue;
    Object& o = objects_[*i];
    if (o.parent != object->parent) childrenValid_ = false;
    if (isBareDevice(o) && isBareDevice(*object)) ++devicesOnly_;
    o = *object;
    touch(object->id);
  }
  notify();
}

// Lane perf4: see modelStamp().
void Document::changed() {
  static std::atomic<std::uint64_t> last{0};
  stamp_ = ++last;
}

void Document::touch(const ObjectId& id) {
  changed();
  ++sequence_;
  log_.push_back({sequence_, id});
  // Bound the log: consumers further behind resynchronise fully.
  constexpr std::size_t kMaxLog = 1 << 16;
  if (log_.size() > kMaxLog) log_.erase(log_.begin(), log_.begin() + kMaxLog / 2);
}

std::optional<std::vector<ObjectId>> Document::changedSince(std::uint64_t sequence) const {
  if (sequence < fullChangeSequence_ || sequence > sequence_) return std::nullopt;  // (past the last: of another run)
  if (sequence == sequence_) return std::vector<ObjectId>{};
  if (log_.empty() || log_.front().sequence > sequence + 1) return std::nullopt;
  std::vector<ObjectId> ids;
  auto it = std::lower_bound(log_.begin(), log_.end(), sequence + 1,
                             [](const LogEntry& e, std::uint64_t s) { return e.sequence < s; });
  for (; it != log_.end(); ++it) if (!it->id.empty()) ids.push_back(it->id);
  std::sort(ids.begin(), ids.end());
  ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  return ids;
}

void Document::settingsChanged(bool affectsObjects, bool layoutOnly, bool marksOnly) {
  const std::uint64_t stamp = stamp_;
  if (affectsObjects) changed(), fullChangeSequence_ = ++sequence_;
  else touch({});  // A view-only revision, without invalidating object displays.
  if (layoutOnly) ++layoutOnly_, stamp_ = stamp;  // lane f6: the model's stamp stays
  if (marksOnly) ++marksOnly_;    // lane permitspeed: the kept results that do not read the marks stay
  notify();
}

void Document::putDefinition(const ComponentDefinition& definition, std::optional<std::size_t> index) {
  for (ComponentDefinition& d : definitions_) {
    if (d.id == definition.id) {
      d = definition;
      ++definitionsOnly_, changed();  // lane perf4: what is kept of the document (kept, modelStamp) is of the old one
      notify();
      return;
    }
  }
  definitions_.insert(definitions_.begin() + static_cast<std::ptrdiff_t>(std::min(index.value_or(definitions_.size()), definitions_.size())), definition);
  ++definitionsOnly_, changed();  // lane perf4
  notify();
}

void Document::removeDefinition(const std::string& id) {
  const auto it = std::remove_if(definitions_.begin(), definitions_.end(),
                                 [&](const ComponentDefinition& d) { return d.id == id; });
  if (it == definitions_.end()) return;
  definitions_.erase(it, definitions_.end());
  ++definitionsOnly_, changed();  // lane perf4
  notify();
}

std::string Document::addImage(const std::string& bytes, const std::string& name) {
  const std::string hash = codec::sha256Hex(bytes);
  images_.try_emplace(hash, Image{name, bytes});
  return hash;
}

const Document::Image* Document::findImage(const std::string& hash) const {
  const auto it = images_.find(hash);
  return it == images_.end() ? nullptr : &it->second;
}

const Material* Document::findMaterial(const std::string& id) const {
  if (id.empty()) return nullptr;
  for (const Material& m : materials_) {
    if (m.id == id) return &m;
  }
  return nullptr;
}

std::string Document::inheritedMaterial(const Object& object) const {
  if (!object.material.empty()) return object.material;
  for (ObjectId p = object.parent; !p.empty();) {
    const Object* parent = find(p);
    if (!parent) break;
    if (!parent->material.empty()) return parent->material;
    p = parent->parent;
  }
  return {};
}

Color Document::materialColor(const std::string& id, const Color& fallback) const {
  const Material* m = findMaterial(id);
  return m ? m->color : fallback;
}

Color Document::displayColor(const Object& object) const {
  return materialColor(inheritedMaterial(object), object.color);
}

double Document::materialOpacity(const std::string& id) const {
  const Material* m = findMaterial(id);
  return m ? m->opacity : 1.0;
}

double Document::displayOpacity(const Object& object) const { return materialOpacity(inheritedMaterial(object)); }

void Document::putMaterial(const Material& material, std::optional<std::size_t> index) {
  bool found = false;
  for (Material& m : materials_) {
    if (m.id == material.id) {
      m = material;
      found = true;
    }
  }
  if (!found) materials_.insert(materials_.begin() + static_cast<std::ptrdiff_t>(std::min(index.value_or(materials_.size()), materials_.size())), material);
  changed();
  fullChangeSequence_ = ++sequence_;
  notify();
}

void Document::removeMaterial(const std::string& id) {
  const auto it = std::remove_if(materials_.begin(), materials_.end(), [&](const Material& m) { return m.id == id; });
  if (it == materials_.end()) return;
  materials_.erase(it, materials_.end());
  changed();
  fullChangeSequence_ = ++sequence_;
  notify();
}

void Document::clear() {
  objects_.clear();
  definitions_.clear();
  materials_.clear();
  images_.clear();
  variants_.clear();
  settings_ = DocumentSettings{};
  invalidateIndex();
  log_.clear();
  changed();
  fullChangeSequence_ = ++sequence_;
  notify();
}

void Document::notify() const {
  for (const Listener& listener : listeners_) listener();
}

}  // namespace sbr::doc

namespace sbr::doc {

namespace {
thread_local const std::atomic<bool>* keptStop = nullptr;
}
KeptStopScope::KeptStopScope(const std::atomic<bool>* stop) : before_(keptStop) { keptStop = stop; }
KeptStopScope::~KeptStopScope() { keptStop = before_; }
const std::atomic<bool>* KeptStopScope::current() { return keptStop; }
bool KeptStopScope::asked() { return keptStop && keptStop->load(); }

// Lane permitspeed: the document's state for the results kept with it (KeptResults): its sequence counts every change of
// the objects, definitions, materials and settings made through it, but the drawings' hand work and (without `withMarks`)
// the permit workflow's marks; the persistent settings are compared as well, those two left out the same way (a copy may
// have its settings written directly), and the day (UTC) for the checks that look at the date.
std::optional<std::any> KeptResults::find(const std::string& name, const KeptState& now) {
  const std::lock_guard<std::mutex> lock(mutex_);
  const auto it = entries_.find(name);
  if (!state_ || !(*state_ == now) || it == entries_.end()) return std::nullopt;
  if (it->second.devices) Document::readsDevices();
  return it->second.value;
}

std::uint64_t& Document::devicesRead() {
  static thread_local std::uint64_t count = 0;
  return count;
}

void KeptResults::put(const std::string& name, const KeptState& now, std::any value, bool devices) {
  const std::lock_guard<std::mutex> lock(mutex_);
  if (!state_ || !(*state_ == now)) {
    entries_.clear();
    state_ = now;
  }
  entries_[name] = Entry{std::move(value), devices};
}

void KeptResults::take(KeptResults& from, const KeptState& now) {
  if (&from == this) return;
  const std::scoped_lock lock(mutex_, from.mutex_);
  if (!from.state_ || !(*from.state_ == now)) return;
  if (!state_ || !(*state_ == now)) {
    entries_.clear();
    state_ = now;
  }
  for (const auto& [name, value] : from.entries_) entries_.try_emplace(name, value);
}

void Document::takeKept(const Document& from) const { keptButDevices_.take(from.keptButDevices_, keptState(false, true)); }

KeptState Document::keptState(bool withMarks, bool butDevices) const {
  KeptState state;
  state.sequence = sequence_ + definitionsOnly_ - layoutOnly_ - (withMarks ? 0 : marksOnly_) - (butDevices ? devicesOnly_ : 0);
  const std::time_t now = std::time(nullptr);
  std::tm utc{};
#ifdef _WIN32
  gmtime_s(&utc, &now);
#else
  gmtime_r(&now, &utc);
#endif
  char day[16];
  std::strftime(day, sizeof day, "%Y-%m-%d", &utc);
  state.day = day;
  state.settings = PersistentSettings::of(settings_);
  state.settings.labelPlacements.clear();
  if (!withMarks) state.settings.permitConfirmations.clear();
  return state;
}

}  // namespace sbr::doc
