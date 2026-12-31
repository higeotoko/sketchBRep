// Lane sectab (例題H の 2 回目の比べ 申3): whether a point of the model is seen from the drawing's viewer, for the marks
// written on what is seen (a roof's pitch, its overhang): nothing else of the model between it and the viewer.
#include "DrawMemo.h"  // lane drawspeed1
#include "DrawingInternal.h"

#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <Precision.hxx>
#include <Standard_Failure.hxx>
#include <gp_Lin.hxx>

#include <any>
#include <memory>
#include <optional>

#include "sbr/doc/Document.h"

namespace sbr::draw::detail {

static bool seenNow(const doc::Document& document, const gp_Pnt& point, const gp_Dir& towardsViewer, const std::string& itself,
                    double keepBeyond, memo::Store* store) {
  // From a little in front of the point (its own surface, the wall it bears on, are not in the way) towards the viewer.
  const gp_Lin ray(point.Translated(gp_Vec(towardsViewer) * 20.0), towardsViewer);
  for (const doc::Object& o : document.objects()) {
    if (o.id == itself || o.shape.IsNull() || !document.isVisible(o.id) || o.isContainer()) continue;
    const auto kind = o.attributes.find("kind");
    // The building's bodies: what a reader sees the mark written on. (Site things, guides and loose lines are not.)
    static const char* const kBodies[] = {"wall", "roof", "slab", "floor", "balcony", "porch", "canopy", "baywindow", "column"};
    bool body = false;
    if (kind != o.attributes.end())
      for (const char* k : kBodies) body |= kind->second == k;
    if (!body) continue;
    Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    box.Enlarge(1.0);
    if (box.IsOut(ray)) continue;
    try {
      // (Lane drawspeed1: made ready once for all the points of the set: most of the time of a ray.)
      using Rays = std::shared_ptr<IntCurvesFace_ShapeIntersector>;
      const TopoDS_Shape shape = document.worldShape(o);
      Rays ready;
      const std::optional<keys::Key> key = store ? std::optional(memo::shapeToken(*store, shape)) : std::nullopt;
      if (const std::any* before = key ? store->rays.find(*key, store->run) : nullptr) ready = std::any_cast<Rays>(*before);
      if (!ready) {
        ready = std::make_shared<IntCurvesFace_ShapeIntersector>();
        ready->Load(shape, Precision::Confusion());
        if (key) store->rays.put(*key, std::any(ready), store->run);
      }
      IntCurvesFace_ShapeIntersector& hits = *ready;
      // A section's viewer stands at the cut: what is past it towards the viewer is gone (keepBeyond: how far on).
      hits.Perform(ray, 0.0, keepBeyond);
      if (hits.IsDone() && hits.NbPnt() > 0) return false;
    } catch (const Standard_Failure&) {
      continue;  // unknown: not taken as hiding it
    }
  }
  return true;
}

// Lane drawspeed1: asked again at the same points when an elevation is drawn at another scale (its paper chosen), and for the
// 見付面積算定図: the answer kept for the set's model, by all that is asked.
bool seenFromViewer(const doc::Document& document, const gp_Pnt& point, const gp_Dir& towardsViewer, const std::string& itself,
                    double keepBeyond) {
  memo::Store* const store = memo::current();
  if (!store || store->document != &document) return seenNow(document, point, towardsViewer, itself, keepBeyond, nullptr);
  const keys::Key key = keys::keyOf("seen from the viewer", store->model, point, towardsViewer, itself, keepBeyond);
  if (const std::any* before = store->others.find(key, store->run)) return std::any_cast<bool>(*before);
  return std::any_cast<bool>(store->others.put(key, std::any(seenNow(document, point, towardsViewer, itself, keepBeyond, store)), store->run));
}

}  // namespace sbr::draw::detail
