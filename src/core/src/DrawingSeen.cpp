// Lane sectab (例題H の 2 回目の比べ 申3): whether a point of the model is seen from the drawing's viewer, for the marks
// written on what is seen (a roof's pitch, its overhang): nothing else of the model between it and the viewer.
#include "DrawingInternal.h"

#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <Precision.hxx>
#include <Standard_Failure.hxx>
#include <gp_Lin.hxx>

#include "sbr/doc/Document.h"

namespace sbr::draw::detail {

bool seenFromViewer(const doc::Document& document, const gp_Pnt& point, const gp_Dir& towardsViewer, const std::string& itself,
                    double keepBeyond) {
  // From a little in front of the point (its own surface, the wall it bears on, are not in the way) towards the viewer.
  const gp_Lin ray(point.Translated(gp_Vec(towardsViewer) * 20.0), towardsViewer);
  for (const doc::Object& o : document.objects()) {
    if (o.id == itself || o.shape.IsNull() || !document.isVisible(o.id) || o.isContainer()) continue;
    const auto kind = o.attributes.find("kind");
    // The building's bodies: what a reader sees the mark written on. (Site things, guides and loose lines are not.)
    static const char* const kBodies[] = {"wall", "roof", "slab", "floor", "balcony", "porch", "canopy", "bay_window", "column"};
    bool body = false;
    if (kind != o.attributes.end())
      for (const char* k : kBodies) body |= kind->second == k;
    if (!body) continue;
    Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    box.Enlarge(1.0);
    if (box.IsOut(ray)) continue;
    try {
      IntCurvesFace_ShapeIntersector hits;
      hits.Load(document.worldShape(o), Precision::Confusion());
      // A section's viewer stands at the cut: what is past it towards the viewer is gone (keepBeyond: how far on).
      hits.Perform(ray, 0.0, keepBeyond);
      if (hits.IsDone() && hits.NbPnt() > 0) return false;
    } catch (const Standard_Failure&) {
      continue;  // unknown: not taken as hiding it
    }
  }
  return true;
}

}  // namespace sbr::draw::detail
