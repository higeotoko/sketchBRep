#include "sbr/doc/DrawnOnce.h"  // lane housefix1
#include "sbr/ConstructionRoofParts.h"  // lane roofux1fix
#include "sbr/doc/BayWindow.h"  // lane slopewin1
#include "sbr/doc/CeilingHeight.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PlanPlaces.h"  // lane houses5: letterCount
#include "KeptArguments.h"  // lane fuzz1
#include "MadeAgain.h"  // lane fuzz1
#include "ToldBeside.h"  // lane fuzz1
#include "WallShapes.h"  // lane perf6
#include "sbr/doc/RoofPartsJson.h"
#include "TrimWall.h"  // lane trimedit
#include "sbr/doc/SlopedCeiling.h"  // lane nobori4
#include "sbr/doc/SitePassage.h"  // lane refcompare1
#include "sbr/doc/SiteMarkers.h"  // lane refcompare2
#include "sbr/doc/ExteriorWorks.h"  // lane exterior1
#include "sbr/InputGuard.h"  // lane robust1
#include "sbr/doc/SiteFence.h"  // docs/lanes/fence.md
#include "sbr/doc/Lighting.h"  // docs/lanes/light1.md
#include "sbr/doc/Mep.h"  // docs/lanes/mep1.md
#include "sbr/doc/DistrictPlan.h"  // lane district
#include "sbr/doc/SelectionTools.h"  // lane smalltools
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"  // lane drawpolish1
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/OtherLaws.h"  // lane otherlaw1
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/VentilationBasis.h"
#include "sbr/doc/FireEnvelope.h"  // docs/lanes/fire.md
#include "sbr/doc/DrawingStyle.h"  // docs/lanes/drawsmall.md
#include "sbr/doc/SectionDetails.h"  // docs/lanes/kanabakari.md
#include "sbr/geom/RoofCut.h"
#include "sbr/geom/RoofFlashing.h"
#include "sbr/geom/RoofJoin.h"
#include "sbr/geom/RoomRegions.h"
#include "sbr/geom/WallJunctions.h"

#include <BRepBuilderAPI_Transform.hxx>
#include "sbr/WallTypes.h"
#include "sbr/RoofTypes.h"  // docs/lanes/rooflayers.md
#include "sbr/doc/RoofLayers.h"  // docs/lanes/rooflayers.md
#include "sbr/doc/Loads.h"  // docs/lanes/guidefix1.md
#include "sbr/FittingExtras.h"  // lane fittings1
#include "sbr/OpeningSymbols.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionWall.h"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <unordered_set>
#include <deque>
#include <cmath>
#include <optional>  // lane persona1b
#include <ctime>
#include <limits>
#include <map>
#include <mutex>  // lane perf6
#include <atomic>
#include <set>

#include <BRepBndLib.hxx>
#include <memory>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRep_Builder.hxx>
#include <Bnd_Box.hxx>
#include <TopoDS_Compound.hxx>
#include <BRep_Tool.hxx>
#include <Geom_Curve.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <gp_Pln.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <GCPnts_AbscissaPoint.hxx>
#include <GeomAPI_ProjectPointOnCurve.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <TopExp.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <gp_Ax3.hxx>
#include <gp_Pnt2d.hxx>
#include <GProp_GProps.hxx>
#include <BRepGProp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Wire.hxx>
#include <functional>
#include <sstream>
#include <BRepAdaptor_Surface.hxx>
#include <TopExp_Explorer.hxx>
#include <TopLoc_Location.hxx>
#include <gp_Ax2.hxx>
#include <BRepTools.hxx>
#include <BRepGProp_Face.hxx>
#include <array>
#include <TopoDS.hxx>
#include <TopoDS_Iterator.hxx>

#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/ChangeSummary.h"
#include "sbr/geom/Freeform.h"
#include "sbr/geom/Surfaces.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Arrangement.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/Rhino3dm.h"
#include "sbr/geom/ShapeIO.h"
#include "sbr/Probe.h"

namespace sbr::doc {
namespace {

std::string opKey(std::size_t index) { return "op" + std::to_string(index) + ".distance"; }

bool faceCentroid(const TopoDS_Shape& face, gp_Pnt& centroid) {
  const auto ref = geom::FaceRef::fromFace(TopoDS::Face(face));
  if (!ref) return false;
  centroid = ref->centroid;
  return true;
}

// Collects object/definition changes and turns them into one undoable
// command with a delta order that restores indices correctly on undo.
class ChangeSet {
 public:
  explicit ChangeSet(const Document& document) : document_(document) {}
  const Document& document() const { return document_; }

  void modify(const Object& object) {
    for (ObjectDelta& d : modified_) {
      if (d.id == object.id) {  // changed again in the same step: one delta
        d.after = object;
        return;
      }
    }
    modified_.push_back(
        ObjectDelta{object.id, *document_.find(object.id), object, document_.indexOf(object.id)});
  }
  // The object as this change set leaves it (null: not changed here).
  const Object* pending(const ObjectId& id) const {
    for (const ObjectDelta& d : modified_) {
      if (d.id == id && d.after) return &*d.after;
    }
    return nullptr;
  }
  bool erased(const ObjectId& id) const {
    for (const ObjectDelta& d : removed_) {
      if (d.id == id) return true;
    }
    return false;
  }
  void add(const Object& object) {
    added_.push_back(ObjectDelta{object.id, std::nullopt, object, std::nullopt});
  }
  void erase(const ObjectId& id) {
    for (const ObjectDelta& d : removed_) {
      if (d.id == id) return;
    }
    removed_.push_back(ObjectDelta{id, *document_.find(id), std::nullopt, document_.indexOf(id)});
  }
  void putDefinition(const ComponentDefinition& definition) {
    const ComponentDefinition* before = document_.findDefinition(definition.id);
    definitions_.push_back(DefinitionDelta{
        definition.id, before ? std::optional<ComponentDefinition>(*before) : std::nullopt,
        definition});
  }

  void putMaterial(const Material& material) {
    const Material* before = document_.findMaterial(material.id);
    materials_.push_back(MaterialDelta{material.id, before ? std::optional<Material>(*before) : std::nullopt, material});
  }
  void removeMaterial(const std::string& id) {
    const Material* before = document_.findMaterial(id);
    if (before) materials_.push_back(MaterialDelta{id, *before, std::nullopt});
  }
  // The material made from a plain colour, added to the library if missing.
  std::string colorMaterialFor(const Color& color) {
    const Material plain = colorMaterial(color);
    for (int n = 1;; ++n) {
      Material m = plain;
      if (n > 1) m.id += "-" + std::to_string(n), m.name += " " + std::to_string(n);
      std::optional<Material> known;
      if (const Material* stored = document_.findMaterial(m.id)) known = *stored;
      for (const MaterialDelta& d : materials_)
        if (d.id == m.id) known = d.after;
      if (!known) {
        putMaterial(m);
        return m.id;
      }
      if (colorMaterial(known->color).id == plain.id) return m.id;  // (else given another colour since: lane fuzz2)
    }
  }

  // Lane wallmove: the object as this change set leaves it, changed or added here, to be finished in place (null: not
  // changed or added here).
  Object* writable(const ObjectId& id) {
    for (auto* list : {&modified_, &added_})
      for (ObjectDelta& d : *list)
        if (d.id == id && d.after) return &*d.after;
    return nullptr;
  }
  // Whether something of that kind is added, erased or changed here (docs/lanes/roofparts1.md).
  bool touches(const std::string& kind) const {
    const auto is = [&](const std::optional<Object>& o) {
      if (!o) return false;
      const auto k = o->attributes.find("kind");
      return k != o->attributes.end() && k->second == kind;
    };
    for (const auto* list : {&modified_, &added_, &removed_})
      for (const ObjectDelta& d : *list)
        if (is(d.before) || is(d.after)) return true;
    return false;
  }
  // The objects as this change set leaves them, those it erases as they were.
  std::vector<const Object*> touched() const {
    std::vector<const Object*> out;
    for (const auto* list : {&modified_, &added_, &removed_})
      for (const ObjectDelta& d : *list) out.push_back(d.after ? &*d.after : &*d.before);
    return out;
  }
  // Lane wallmove: back to what `other` (of the same document) held.
  void restore(const ChangeSet& other) {
    modified_ = other.modified_;
    added_ = other.added_;
    removed_ = other.removed_;
    definitions_ = other.definitions_;
    materials_ = other.materials_;
  }

  Command build(const std::string& name) {
    // Undo applies deltas in reverse: removals must come back in ascending
    // index order, so store them descending.
    std::sort(removed_.begin(), removed_.end(), [](const ObjectDelta& a, const ObjectDelta& b) {
      return a.indexBefore.value_or(0) > b.indexBefore.value_or(0);
    });
    Command command{name, {}, definitions_, materials_};
    for (auto* list : {&modified_, &added_, &removed_}) {
      command.deltas.insert(command.deltas.end(), list->begin(), list->end());
    }
    return command;
  }

 private:
  const Document& document_;
  std::vector<ObjectDelta> modified_;
  std::vector<ObjectDelta> added_;
  std::vector<ObjectDelta> removed_;
  std::vector<DefinitionDelta> definitions_;
  std::vector<MaterialDelta> materials_;
};

// --- walls made once (lane wallmove, docs/lanes/wallmove.md) ------------------------------------------------------
// An edit that moves walls sets, stage after stage, what the walls that follow are to be: joined walls longer or shorter
// (followWallJoins), up to the roof (fitWallToRoof), their corners (refitWallCorners), their skirts (refitWallSkirts).
// Each stage used to make the wall's shape (its Booleans) again, so one wall was made three or four times in one edit.
// In a batch, a stage sets the wall's recipe and leaves its shape as it was; at the end every such wall is made once
// from its last recipe, which is the recipe the last stage made it from before. Between the stages a wall's shape is
// read only for its height (wallBand: z0, z1; for which storey it is on), which the stages do not change but by the
// roof's cut at its top. A wall that cannot be made at the end (no solid left): the whole batch is done again stage
// after stage, as before, so that what an edit that fails a stage makes stays what it was.
// (SBR_BATCHED_WALLS=0 in the environment: off from the start, for comparing a whole run.)
std::atomic<bool> gBatchedWalls{[] {
  const char* given = std::getenv("SBR_BATCHED_WALLS");
  return !(given && std::string(given) == "0");
}()};

struct WallBatch {
  std::set<ObjectId> stale;  // walls whose recipe was set in this batch, their shapes not made yet
  struct Heights {           // a storey asked of two walls (apartInHeight), one of them or both not made yet
    ObjectId a, b;
    bool staleA, staleB;
    double a0, a1, b0, b1;   // their heights as read
  };
  std::vector<Heights> heights;
};
std::atomic<long long> gBatchesRedone{0};
thread_local WallBatch* tWallBatch = nullptr;
thread_local bool tStageAfterStage = false;  // a batch being done again as before: no batch inside it either

// For a wall a stage has set, before its rebuild(): in a batch, left to be made at its end (true: the stage goes on as
// if it was made); else false, and the stage makes it now, as before.
bool deferWall(const Object& wall) {
  if (!tWallBatch) return false;
  tWallBatch->stale.insert(wall.id);
  return true;
}

// After a batch's walls are made: whether every storey asked of a wall not made yet (apartInHeight) is answered so of
// the walls as made, and not within a hair of the line (below).
bool heightsHold(ChangeSet& changes, const WallBatch& batch);

// `work` (which adds to `changes`; it may be done twice, so it starts over from what it is given) done as one batch:
// the walls it set made once at the end. Inside a batch already: part of that one.
void batchedWalls(ChangeSet& changes, const RegenContext& context, const std::function<void()>& work) {
  if (tWallBatch || tStageAfterStage || !gBatchedWalls.load()) {
    work();
    return;
  }
  const ChangeSet before = changes;
  WallBatch batch;
  {
    struct Scope {
      explicit Scope(WallBatch* b) { tWallBatch = b; }
      ~Scope() { tWallBatch = nullptr; }
    } scope(&batch);
    work();
  }
  SBR_PROBE("walls made once");
  std::vector<Object*> walls;
  for (const ObjectId& id : batch.stale)
    if (Object* wall = changes.writable(id)) walls.push_back(wall);  // (none: set, then not kept by its stage)
  if (wallshapes::rebuildAll(walls, context) && heightsHold(changes, batch)) return;
  ++gBatchesRedone;
  changes.restore(before);
  struct Again {
    Again() { tStageAfterStage = true; }
    ~Again() { tStageAfterStage = false; }
  } again;
  work();
}

bool sameTrsf(const gp_Trsf& a, const gp_Trsf& b) {
  for (int r = 1; r <= 3; ++r) {
    for (int c = 1; c <= 4; ++c) {
      if (std::abs(a.Value(r, c) - b.Value(r, c)) > 1e-9) return false;
    }
  }
  return true;
}

// Objects following something (docs/42) after the moves in `changes`: one
// whose host moved goes with it, once; one moved itself (by hand, with its
// group or together with the host) keeps following from where it is now.
void followUp(const Document& document, ChangeSet& changes) {
  // Only objects someone asked to follow: one field looked at per object.
  std::vector<ObjectId> followers;
  for (const Object& o : document.objects()) {
    if (o.follow) followers.push_back(o.id);
  }
  if (followers.empty()) return;
  auto current = [&](const ObjectId& id) -> const Object* {
    if (const Object* p = changes.pending(id)) return p;
    return document.find(id);
  };
  std::function<gp_Trsf(const ObjectId&)> after = [&](const ObjectId& id) -> gp_Trsf {
    const Object* o = current(id);
    if (!o) return gp_Trsf();
    return o->parent.empty() ? o->transform : after(o->parent) * o->transform;
  };
  auto before = [&](const ObjectId& id) {
    const Object* o = document.find(id);
    return o ? document.worldTransform(*o) : gp_Trsf();
  };
  // Rounds: a follower moved by its host moves its own followers next.
  for (std::size_t round = 0; round <= followers.size(); ++round) {
    bool moved = false;
    for (const ObjectId& id : followers) {
      Object f = *current(id);
      if (!f.follow) continue;
      const ObjectId host = f.follow->host;
      const bool selfMoved = !sameTrsf(after(id), before(id));
      if (!document.find(host)) {
        // Suspended: it stays where it is put; the offset is taken again
        // once the host is back.
        if (selfMoved && !f.follow->rebase) {
          f.follow->rebase = true;
          changes.modify(f);
        }
        continue;
      }
      if (selfMoved) {
        // Put somewhere by hand (or moved with its group, or with the host):
        // it keeps following from there, never let go.
        const gp_Trsf offset = after(host).Inverted() * after(id);
        if (f.follow->rebase || !sameTrsf(offset, f.follow->offset)) {
          f.follow->offset = offset;
          f.follow->rebase = false;
          changes.modify(f);
        }
        continue;
      }
      if (f.locked || sameTrsf(after(host), before(host))) continue;
      // The host moved and it did not: once, to the same place on the host.
      const gp_Trsf offset = f.follow->rebase ? before(host).Inverted() * before(id) : f.follow->offset;
      const gp_Trsf parentWorld = f.parent.empty() ? gp_Trsf() : after(f.parent);
      f.transform = parentWorld.Inverted() * after(host) * offset;
      f.follow->offset = offset;
      f.follow->rebase = false;
      changes.modify(f);
      moved = true;
    }
    if (!moved) break;
  }
}


// Materials through Booleans (docs/11_materials.md): the result takes the
// first input's material; a face of the result lying on a face of an input
// (same plane, same facing) keeps what that face showed when it differs
// from the result's material. Faces made by cutting face the other way and
// inherit the result's. `eitherSide`: faces drawn one by one face either
// way; what they showed goes to the solid's face on them whichever way.
void carryMaterials(Object& result, const std::vector<std::pair<const Object*, gp_Trsf>>& inputs,
                    bool eitherSide = false) {
  if (inputs.empty() || result.shape.IsNull()) return;
  result.material = inputs.front().first->material;
  if (eitherSide) {
    // Faces drawn one by one: the whole takes a material only when they all
    // had it; otherwise each face keeps its own.
    for (const auto& [o, placement] : inputs) {
      if (o->material != result.material) result.material.clear();
    }
  }
  struct Source {
    TopoDS_Face face;
    gp_Dir normal;
    gp_Pnt point;  // on its plane
    std::string material;
  };
  std::vector<Source> sources;
  for (const auto& [o, placement] : inputs) {
    if (o->shape.IsNull()) continue;
    std::map<int, std::string> own;
    for (const auto& [i, m] : resolveFaceMaterials(*o).faces) own[i] = m;
    TopTools_IndexedMapOfShape faces;
    TopExp::MapShapes(o->shape, TopAbs_FACE, faces);
    for (int i = 1; i <= faces.Extent(); ++i) {
      const auto it = own.find(i);
      const std::string material = it != own.end() ? it->second : o->material;
      if (material.empty() || material == result.material) continue;
      const TopoDS_Face placed = TopoDS::Face(faces(i).Moved(TopLoc_Location(placement)));
      const auto ref = geom::FaceRef::fromFace(placed);
      if (!ref) continue;
      sources.push_back({placed, ref->normal, ref->centroid, material});
    }
  }
  if (sources.empty()) return;
  TopTools_IndexedMapOfShape faces;
  TopExp::MapShapes(result.shape, TopAbs_FACE, faces);
  for (int i = 1; i <= faces.Extent(); ++i) {
    const TopoDS_Face face = TopoDS::Face(faces(i));
    auto mine = FaceMaterial::of(face, std::string());
    if (!mine || !mine->plane || !mine->plane->inside) continue;
    const gp_Pnt p = *mine->plane->inside;
    for (const Source& src : sources) {
      if (eitherSide ? !src.normal.IsParallel(mine->plane->normal, 1e-6) : src.normal.Angle(mine->plane->normal) > 1e-6) {
        continue;
      }
      if (std::abs(gp_Vec(src.point, p).Dot(gp_Vec(src.normal))) > 1e-3) continue;
      BRepClass_FaceClassifier classifier(src.face, p, 1e-6);
      if (classifier.State() != TopAbs_IN) continue;
      mine->material = src.material;
      result.faceMaterials.push_back(std::move(*mine));
      break;
    }
  }
}

gp_Trsf localDelta(const gp_Trsf& parentWorld, const gp_Trsf& worldDelta) {
  return parentWorld.Inverted() * worldDelta * parentWorld;
}

}  // namespace

Modeler::Modeler() : history_(document_) {
  history_.setOnRecorded([this](const Command& step) {
    noteEditedWalls(step);
    followCeilings(step);
    followRoofCuts(step);
  });
}

void Modeler::setBatchedWallRebuilds(bool on) { gBatchedWalls.store(on); }
bool Modeler::batchedWallRebuilds() { return gBatchedWalls.load(); }
long long Modeler::batchedWallsRedone() { return gBatchesRedone.load(); }

std::string Modeler::uniqueName(const std::string& base) const {
  // Names taken, gathered once (each candidate checked against every object
  // made drawing in a model of thousands ever slower).
  const std::string prefix = base + " ";
  // Lane bugfix3 (review 20): the app named a wall 「Wall 3」 before it named it 「壁 3」 (isAppDefaultName reads both). A file with
  // 「Wall 1」〜「Wall 5」 given a new wall made 「壁 3」: two 3s on the same list (the id told them apart, a person did not).
  // The number of an English-named one is taken too: the new one is 「壁 6」.
  static const std::map<std::string, std::string> english{
      {"壁", "Wall"}, {"屋根", "Roof"},   {"階段", "Stair"},   {"床", "Slab"},     {"柱", "Column"},  {"梁", "Beam"},
      {"バルコニー", "Balcony"}, {"ポーチ", "Porch"}, {"庇", "Canopy"}, {"室", "Room"}, {"天井", "Ceiling"}, {"開口", "Opening"}};
  const auto english_name = english.find(base);
  const std::string englishPrefix = english_name == english.end() ? std::string() : english_name->second + " ";
  std::unordered_set<std::string> taken;
  auto note = [&](const std::string& name) {
    if (name.size() > prefix.size() && name.compare(0, prefix.size(), prefix) == 0) taken.insert(name);
    else if (!englishPrefix.empty() && name.size() > englishPrefix.size() && name.compare(0, englishPrefix.size(), englishPrefix) == 0)
      taken.insert(prefix + name.substr(englishPrefix.size()));
  };
  for (const Object& o : document_.objects()) note(o.name);
  for (const ComponentDefinition& d : document_.definitions()) note(d.name);
  for (int n = 1;; ++n) {
    std::string candidate = prefix + std::to_string(n);
    if (!taken.count(candidate)) return candidate;
  }
}

std::vector<ObjectId> Modeler::topmost(const std::vector<ObjectId>& ids) const { return topmostOf(document_, ids); }

std::vector<ObjectId> Modeler::topmostOf(const Document& document, const std::vector<ObjectId>& ids) {
  // Kept: those not inside another one given (a parent walk per object,
  // not a check against every other one).
  const std::unordered_set<ObjectId> given(ids.begin(), ids.end());
  std::unordered_set<ObjectId> seen;
  std::vector<ObjectId> out;
  for (const ObjectId& id : ids) {
    const Object* o = document.find(id);
    if (!o || !seen.insert(id).second) continue;
    bool covered = false;
    for (const Object* a = o->parent.empty() ? nullptr : document.find(o->parent); a && !covered;
         a = a->parent.empty() ? nullptr : document.find(a->parent)) {
      covered = given.count(a->id) > 0;
    }
    if (!covered) out.push_back(id);
  }
  return out;
}

Status Modeler::checkSameParent(const std::vector<ObjectId>& ids, ObjectId& parent) const {
  if (ids.empty()) return Status::failure("Nothing selected");
  for (std::size_t i = 0; i < ids.size(); ++i) {
    const Object* o = document_.find(ids[i]);
    if (!o) return Status::failure("Object not found");
    if (i == 0) parent = o->parent;
    if (o->parent != parent) return Status::failure("Objects must be in the same group");
  }
  return Status::success();
}

std::vector<Object> Modeler::cloneSubtree(const ObjectId& id, const ObjectId& newParent,
                                          std::map<ObjectId, ObjectId>* copies) const {
  std::vector<Object> out;
  std::map<ObjectId, ObjectId> mapping;
  for (const ObjectId& old : document_.subtree(id)) {
    Object c = *document_.find(old);
    c.id = generateObjectId();
    mapping[old] = c.id;
    c.parent = old == id ? newParent : mapping[c.parent];
    out.push_back(std::move(c));
  }
  if (copies) copies->insert(mapping.begin(), mapping.end());
  return out;
}

Result<ObjectId> Modeler::addObject(Object object, const std::string& commandName) {
  if (object.id.empty()) object.id = generateObjectId();
  // New geometry is created in world coordinates; while a group is being
  // edited it goes into that group with an equivalent placement.
  if (object.parent.empty() && !activeGroup_.empty()) {
    if (const Object* group = document_.find(activeGroup_)) {
      object.parent = activeGroup_;
      object.transform = document_.worldTransform(*group).Inverted() * object.transform;
    }
  }
  const Status built = rebuild(object, document_.regenContext());
  if (!built) return Result<ObjectId>::failure(built.message());
  const ObjectId id = object.id;
  history_.execute(Command{commandName, {ObjectDelta{id, std::nullopt, object, std::nullopt}}, {}});
  return id;
}

Status Modeler::commitModified(Object object, const std::string& commandName) {
  const Object* current = document_.find(object.id);
  if (!current) return Status::failure("Object not found");
  // Regenerate the full recipe; on failure the document is left untouched.
  const Status built = rebuild(object, document_.regenContext());
  if (!built) return built;
  history_.execute(Command{
      commandName, {ObjectDelta{object.id, *current, object, document_.indexOf(object.id)}}, {}});
  return Status::success();
}

// --- creation -----------------------------------------------------------------

Result<ObjectId> Modeler::createRectangle(const geom::SketchPlane& plane, double width,
                                          double height, const std::string& name) {
  Object o;
  o.name = name.empty() ? uniqueName("Rectangle") : name;
  o.recipe.base = RectangleProfile{plane, width, height};
  return addProfile(std::move(o), "Rectangle");
}

Result<ObjectId> Modeler::createCircle(const geom::SketchPlane& plane, double radius,
                                       const std::string& name) {
  Object o;
  o.name = name.empty() ? uniqueName("Circle") : name;
  o.recipe.base = CircleProfile{plane, radius};
  return addProfile(std::move(o), "Circle");
}

Result<ObjectId> Modeler::createRegularPolygon(const geom::SketchPlane& plane, double radius, int sides,
                                               const std::string& name) {
  Object o;
  o.name = name.empty() ? uniqueName("Polygon") : name;
  o.recipe.base = RegularPolygonProfile{plane, radius, sides};
  return addProfile(std::move(o), "Polygon");
}

Result<ObjectId> Modeler::createArc(const gp_Pnt& start, const gp_Pnt& end, const gp_Dir& normal,
                                    double bulge, bool closed, const std::string& name) {
  Object o;
  o.name = name.empty() ? uniqueName("Arc") : name;
  o.recipe.base = ArcCurve{start, end, normal, bulge, closed};
  return closed ? addProfile(std::move(o), "Arc") : addObject(std::move(o), "Arc");
}

Result<ObjectId> Modeler::createDimension(const gp_Pnt& start, const gp_Pnt& end, const gp_Vec& offset,
                                          const std::string& text) {
  Object o;
  o.name = uniqueName("Dimension");
  o.layer = "Annotations";
  o.recipe.base = LinearDimension{start, end, offset, text};
  return addObject(std::move(o), "Dimension");
}

Result<ObjectId> Modeler::createText(const gp_Pnt& position, const std::optional<gp_Pnt>& target,
                                     const std::string& text) {
  if (text.empty()) return Result<ObjectId>::failure("Text must not be empty");
  Object o;
  o.name = uniqueName("Text");
  o.layer = "Annotations";
  o.recipe.base = TextNote{position, target, text};
  return addObject(std::move(o), "Text");
}

Result<ObjectId> Modeler::createGuide(const gp_Pnt& point, const gp_Dir& direction, const std::string& name,
                                      const std::string& layer) {
  Object o;
  o.name = name.empty() ? uniqueName("Guide") : name;
  o.layer = layer;
  o.recipe.base = GuideLine{point, direction};
  return addObject(std::move(o), "Guide");
}

Result<ObjectId> Modeler::addImageUnderlay(const std::string& bytes, const std::string& name, int pixelWidth,
                                          int pixelHeight, const geom::SketchPlane& plane, double width) {
  if (bytes.empty() || pixelWidth <= 0 || pixelHeight <= 0) return Result<ObjectId>::failure("Not an image");
  if (!(width > tolerance::kMinDimension)) return Result<ObjectId>::failure("Width must be positive");
  ImageUnderlay u;
  u.image = document_.addImage(bytes, name);
  u.plane = plane;
  u.width = width;
  u.height = width * pixelHeight / pixelWidth;
  Object o;
  o.name = uniqueName(name.empty() ? "Image" : name);
  o.layer = "Images";
  o.recipe.base = u;
  return addObject(std::move(o), "Import Image");
}

Status Modeler::setLocked(const std::vector<ObjectId>& ids, bool locked) {
  ChangeSet changes(document_);
  bool any = false;
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (current->locked == locked) continue;
    Object o = *current;
    o.locked = locked;
    changes.modify(o);
    any = true;
  }
  if (any) history_.execute(changes.build(locked ? "Lock" : "Unlock"));
  return Status::success();
}

Status Modeler::clearGuides() {
  std::vector<ObjectId> guides;
  for (const Object& o : document_.objects()) {
    if (o.kind() == ObjectKind::Guide && o.layer == "Guides") guides.push_back(o.id);
  }
  if (guides.empty()) return Status::failure("There are no guides");
  return remove(guides);
}

namespace {

std::string attributeOf(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

const GridSpec* gridOf(const Object* o) {
  if (!o) return nullptr;
  const auto* node = std::get_if<GroupNode>(&o->recipe.base);
  return node && node->grid ? &*node->grid : nullptr;
}

// What a grid's group holds, made from its description (group
// coordinates): each part keyed by "grid_part" and "grid_axis".
std::vector<Object> gridParts(const GridSpec& spec) {
  std::vector<Object> parts;
  auto part = [&](const std::string& kind, const std::string& key, const std::string& name, BaseFeature base) {
    Object o;
    o.name = name;
    o.layer = "Grid";
    o.attributes["grid_part"] = kind;
    o.attributes["grid_axis"] = key;
    o.recipe.base = std::move(base);
    parts.push_back(std::move(o));
  };
  auto ordered = [](std::vector<GridAxis> axes) {
    std::sort(axes.begin(), axes.end(), [](const GridAxis& a, const GridAxis& b) { return a.offset < b.offset; });
    return axes;
  };
  const std::vector<GridAxis> xs = ordered(spec.x), ys = ordered(spec.y);
  const double x0 = xs.empty() ? 0.0 : xs.front().offset;
  const double y0 = ys.empty() ? 0.0 : ys.front().offset;
  for (const GridAxis& a : xs) part("line", a.id, a.name, GuideLine{gp_Pnt(a.offset, y0, 0), gp::DY()});
  for (const GridAxis& a : ys) part("line", a.id, a.name, GuideLine{gp_Pnt(x0, a.offset, 0), gp::DX()});
  for (const GridAxis& a : xs) {
    part("label", a.id, "Grid " + a.name, TextNote{gp_Pnt(a.offset, y0 - spec.labelOffset, 0), std::nullopt, a.name});
  }
  for (const GridAxis& a : ys) {
    part("label", a.id, "Grid " + a.name, TextNote{gp_Pnt(x0 - spec.labelOffset, a.offset, 0), std::nullopt, a.name});
  }
  const double dimOffset = spec.labelOffset / 2;
  for (std::size_t i = 0; i + 1 < xs.size(); ++i) {
    part("dimension", xs[i].id + ":" + xs[i + 1].id, "Grid Dimension",
         LinearDimension{gp_Pnt(xs[i].offset, y0, 0), gp_Pnt(xs[i + 1].offset, y0, 0), gp_Vec(0, -dimOffset, 0), {}});
  }
  for (std::size_t i = 0; i + 1 < ys.size(); ++i) {
    part("dimension", ys[i].id + ":" + ys[i + 1].id, "Grid Dimension",
         LinearDimension{gp_Pnt(x0, ys[i].offset, 0), gp_Pnt(x0, ys[i + 1].offset, 0), gp_Vec(-dimOffset, 0, 0), {}});
  }
  return parts;
}

Status checkGrid(const GridSpec& spec) {
  if (spec.x.empty() || spec.y.empty()) return Status::failure("A grid needs at least one line in each direction");
  if (!(spec.labelOffset > 0)) return Status::failure("Label offset must be positive");
  std::set<std::string> ids, names;
  for (const auto* list : {&spec.x, &spec.y}) {
    std::vector<double> at;
    for (const GridAxis& a : *list) {
      if (a.id.empty() || !ids.insert(a.id).second) return Status::failure("Grid line ids must be unique");
      if (a.name.empty()) return Status::failure("Grid lines need names");
      if (!names.insert(a.name).second) return Status::failure("Grid line name '" + a.name + "' is used twice");
      if (!std::isfinite(a.offset)) return Status::failure("Grid line positions must be finite");
      for (double o : at) {
        if (std::abs(o - a.offset) < tolerance::kMinDimension) {
          return Status::failure("Two grid lines at the same place ('" + a.name + "')");
        }
      }
      at.push_back(a.offset);
    }
  }
  return Status::success();
}

// The grid's group with `spec`, its parts made again in `changes`: a part
// still wanted keeps its id (and whether it is shown), others are added or
// erased. Parts erased already in `changes` stay erased.
Status regrid(const Document& document, const Object& group, const GridSpec& spec, ChangeSet& changes,
              const RegenContext& context) {
  Object g = group;
  std::get<GroupNode>(g.recipe.base).grid = spec;
  changes.modify(g);
  std::map<std::string, ObjectId> existing;
  for (const ObjectId& id : document.children(group.id)) {
    const Object* c = document.find(id);
    const std::string kind = attributeOf(*c, "grid_part");
    if (kind.empty()) continue;  // drawn into the group by hand: left alone
    existing[kind + "/" + attributeOf(*c, "grid_axis")] = id;
  }
  for (Object& part : gridParts(spec)) {
    const std::string key = part.attributes["grid_part"] + "/" + part.attributes["grid_axis"];
    const auto it = existing.find(key);
    if (it != existing.end()) {
      const ObjectId id = it->second;
      existing.erase(it);
      if (changes.erased(id)) continue;
      const Object* before = changes.pending(id);
      if (!before) before = document.find(id);
      Object o = *before;
      o.name = part.name;
      o.recipe = part.recipe;
      o.transform = gp_Trsf();
      if (const Status built = rebuild(o, context); !built) return built;
      changes.modify(o);
    } else {
      part.id = generateObjectId();
      part.parent = group.id;
      if (const Status built = rebuild(part, context); !built) return built;
      changes.add(part);
    }
  }
  for (const auto& [key, id] : existing) changes.erase(id);
  return Status::success();
}

// Lines of grids moved or erased in `changes` (inside the group, by hand):
// the grid takes the line's new place, or loses the line (erasing a label
// takes its line too), and is made again.
Status gridUp(const Document& document, ChangeSet& changes, const RegenContext& context) {
  for (const Object& g : document.objects()) {
    const GridSpec* spec = gridOf(&g);
    if (!spec || changes.erased(g.id)) continue;
    const Object* now = changes.pending(g.id);
    GridSpec next = *gridOf(now ? now : &g);
    bool changed = false;
    for (const ObjectId& id : document.children(g.id)) {
      const Object* c = document.find(id);
      const std::string kind = attributeOf(*c, "grid_part");
      if (kind != "line" && kind != "label") continue;
      const std::string axis = attributeOf(*c, "grid_axis");
      const bool alongY = std::any_of(next.x.begin(), next.x.end(), [&](const GridAxis& a) { return a.id == axis; });
      std::vector<GridAxis>& list = alongY ? next.x : next.y;
      const auto found = std::find_if(list.begin(), list.end(), [&](const GridAxis& a) { return a.id == axis; });
      if (found == list.end()) continue;
      if (changes.erased(id)) {
        list.erase(found);
        changed = true;
        continue;
      }
      const Object* moved = changes.pending(id);
      if (!moved || sameTrsf(moved->transform, gp_Trsf())) continue;
      gp_Pnt at;
      if (const auto* line = std::get_if<GuideLine>(&moved->recipe.base)) at = line->point;
      else if (const auto* note = std::get_if<TextNote>(&moved->recipe.base)) at = note->position;
      else continue;
      at.Transform(moved->transform);
      found->offset = alongY ? at.X() : at.Y();
      changed = true;
    }
    if (!changed) continue;
    if (next.x.empty() || next.y.empty()) {
      return Status::failure("A grid needs at least one line in each direction (erase the whole grid instead)");
    }
    if (const Status valid = checkGrid(next); !valid) return valid;
    if (const Status made = regrid(document, now ? *now : g, next, changes, context); !made) return made;
  }
  return Status::success();
}

// Where a crossing of a grid is (world), as `grid` and `spec` say.
std::optional<gp_Pnt> crossingOf(const GridSpec& spec, const gp_Trsf& gridWorld, const std::string& x,
                                 const std::string& y) {
  const GridAxis* a = nullptr;
  const GridAxis* b = nullptr;
  for (const GridAxis& g : spec.x) {
    if (g.id == x) a = &g;
  }
  for (const GridAxis& g : spec.y) {
    if (g.id == y) b = &g;
  }
  if (!a || !b) return std::nullopt;
  return gp_Pnt(a->offset, b->offset, 0).Transformed(gridWorld);
}

double levelHeight(const std::vector<FloorLevel>& levels, const std::string& id, bool& found) {
  for (const FloorLevel& l : levels) {
    if (l.id == id) {
      found = true;
      return l.elevation;
    }
  }
  found = false;
  return 0.0;
}

// Walls joined to walls under `roots` that move by `d` follow (docs/90 G-05); defined with
// the wall helpers below.
void followWallJoins(const Document& document, ChangeSet& changes, const RegenContext& context,
                     const std::vector<ObjectId>& roots, const gp_Vec& d, JoinFollow& report);
// The same for walls turned in plan (docs/lanes/corners.md), and whether a motion is such a turn.
void followWallTurn(const Document& document, ChangeSet& changes, const RegenContext& context,
                    const std::vector<ObjectId>& roots, const gp_Trsf& turn, JoinFollow& report);
// Lane modeler-c: walls among `roots` that lie across walls standing still after the move are
// parted at those walls' faces (docs/lanes/modeler-c.md); defined with the wall helpers below.
void splitWallsAcross(const Document& document, ChangeSet& changes, const RegenContext& context,
                      const std::vector<ObjectId>& roots, const std::function<std::string()>& newName, JoinFollow& report);
bool planTurn(const gp_Trsf& t) {
  return !t.IsNegative() && std::abs(t.ScaleFactor() - 1.0) < 1e-12 && t.Value(3, 3) > 1.0 - 1e-12 &&
         std::abs(t.TranslationPart().Z()) < tolerance::kLinear && (std::abs(t.Value(1, 2)) > 1e-12 || t.Value(1, 1) < 1.0 - 1e-12);
}

// Walls pinned to a grid (docs/129) after a grid change in `changes`: each end goes as far as
// its crossing did; walls joined to a wall that went sideways follow. Defined with the wall
// helpers below.
void wallPinUp(const Document& document, ChangeSet& changes, const RegenContext& context);
constexpr const char* kWallGridPin = "wall_grid_pin";

// Walls fitted to a roof (docs/97 N-05) are fitted again when they or their roof are among
// `changes`; defined with the roof helpers below.
void refitWallsToRoofs(const Document& document, ChangeSet& changes, const RegenContext& context);

// Floors opened for stairs (docs/103) are opened again when they or their stair are among
// `changes` (closed when the stair is erased); defined with the stair helpers below.
void refitStairOpenings(const Document& document, ChangeSet& changes, const RegenContext& context);
// A stair on levels: its foot moved by `dBase`, its top by `dTop` (the risers worked out again).
bool shiftStair(const Document& document, const Object& was, Object& o, double dBase, double dTop,
                const RegenContext& context);

// Walls and slabs on levels (docs/90 G-02) after the levels go from `before` to `after`;
// defined with the wall helpers below.
void levelUp(const Document& document, ChangeSet& changes, const RegenContext& context,
             const std::vector<FloorLevel>& before, const std::vector<FloorLevel>& after);

// Members pinned to grid crossings (docs/43) and levels (docs/45) after
// `changes` (and the levels going from `levelsBefore` to `levelsAfter`):
// each end moves by as much as its crossing and its level did. A member
// moved itself in the same step keeps where it was put.
void pinUp(const Document& document, ChangeSet& changes, const RegenContext& context,
           const std::vector<FloorLevel>& levelsBefore, const std::vector<FloorLevel>& levelsAfter) {
  std::vector<ObjectId> pinned;
  for (const Object& o : document.objects()) {
    if (o.gridPin && !changes.erased(o.id)) pinned.push_back(o.id);
  }
  if (pinned.empty()) return;
  auto current = [&](const ObjectId& id) -> const Object* {
    if (changes.erased(id)) return nullptr;
    if (const Object* p = changes.pending(id)) return p;
    return document.find(id);
  };
  std::function<gp_Trsf(const ObjectId&)> after = [&](const ObjectId& id) -> gp_Trsf {
    const Object* o = current(id);
    if (!o) return gp_Trsf();
    return o->parent.empty() ? o->transform : after(o->parent) * o->transform;
  };
  std::map<ObjectId, Object> frameRoots;
  std::map<ObjectId, nlohmann::json> frameManifests;
  for (const ObjectId& id : pinned) {
    const Object* was = document.find(id);
    const GridPin& pin = *was->gridPin;
    if (was->locked) continue;
    if (!sameTrsf(after(id), document.worldTransform(*was))) continue;  // moved itself
    const Object* gridBefore = document.find(pin.grid);
    const Object* gridAfter = current(pin.grid);
    const GridSpec* specBefore = gridOf(gridBefore);
    const GridSpec* specAfter = gridOf(gridAfter);
    auto delta = [&](const std::string& x, const std::string& y, const std::string& level) {
      gp_Vec d(0, 0, 0);
      if (specBefore && specAfter) {
        const auto from = crossingOf(*specBefore, document.worldTransform(*gridBefore), x, y);
        const auto to = crossingOf(*specAfter, after(pin.grid), x, y);
        if (from && to) d = gp_Vec(*from, *to);
      }
      if (!level.empty()) {
        bool had = false, has = false;
        const double from = levelHeight(levelsBefore, level, had);
        const double to = levelHeight(levelsAfter, level, has);
        if (had && has) d += gp_Vec(0, 0, to - from);
      }
      return d;
    };
    const gp_Vec dStart = delta(pin.startX, pin.startY, pin.startLevel);
    const gp_Vec dEnd = delta(pin.endX, pin.endY, pin.endLevel);
    if (dStart.Magnitude() < 1e-9 && dEnd.Magnitude() < 1e-9) continue;
    Object o = *current(id);
    if (auto* member = std::get_if<LinearMember>(&o.recipe.base)) {
      const gp_Trsf toLocal = after(id).Inverted();
      member->start.Translate(dStart.Transformed(toLocal));
      member->end.Translate(dEnd.Transformed(toLocal));
      if (!rebuild(o, context)) continue;
    } else if (std::holds_alternative<ComponentInstance>(o.recipe.base)) {
      if (!construction::moveFrameInstance(o, document, after(id), dStart, dEnd)) continue;
    } else
      continue;
    changes.modify(o);
    // An automatic level/grid move is not a hand edit. Advance only clean
    // generated stamps, keeping earlier manual edits dirty for regeneration.
    ObjectId parent = was->parent;
    while (!parent.empty()) {
      const Object* container = document.find(parent);
      if (!container) break;
      const auto* group = std::get_if<GroupNode>(&container->recipe.base);
      if (group && !group->constructionFrame.empty()) {
        auto found = frameRoots.find(parent);
        if (found == frameRoots.end()) {
          frameRoots.emplace(parent, *container);
          frameManifests.emplace(parent, nlohmann::json::parse(group->constructionFrame));
        }
        auto& manifest = frameManifests.at(parent);
        if (manifest.at("objects").contains(id) &&
            manifest.at("objects").at(id) == construction::frameFingerprint(*was)) {
          manifest["objects"][id] = construction::frameFingerprint(o);
        }
        break;
      }
      parent = container->parent;
    }
  }
  for (auto& [id, root] : frameRoots) {
    std::get<GroupNode>(root.recipe.base).constructionFrame = frameManifests.at(id).dump();
    changes.modify(root);
  }
}

// Everything that goes with moves and grid changes in `changes`: grids
// take moved lines, pinned members follow their crossings, objects
// follow their hosts (docs/42).
Status settleMoves(const Document& document, ChangeSet& changes, const RegenContext& context) {
  if (const Status grids = gridUp(document, changes, context); !grids) return grids;
  pinUp(document, changes, context, document.settings().levels, document.settings().levels);
  wallPinUp(document, changes, context);
  followUp(document, changes);
  return Status::success();
}

}  // namespace

Result<Modeler::GridLines> Modeler::createGridLines(const gp_Pnt& origin, const std::vector<double>& xSpacings,
                                                    const std::vector<double>& ySpacings, double labelOffset) {
  for (const auto* list : {&xSpacings, &ySpacings}) {
    for (double s : *list) {
      if (!(s > tolerance::kMinDimension)) return Result<GridLines>::failure("Grid spacings must be positive");
    }
  }
  GridSpec spec;
  spec.labelOffset = labelOffset;
  auto axes = [&](const std::string& prefix, const std::vector<double>& spacings) {
    std::vector<GridAxis> out;
    double at = 0.0;
    for (std::size_t i = 0; i <= spacings.size(); ++i) {
      if (i > 0) at += spacings[i - 1];
      out.push_back({"a" + std::to_string(spec.nextId++), prefix + std::to_string(i + 1), at});
    }
    return out;
  };
  spec.x = axes("X", xSpacings);
  spec.y = axes("Y", ySpacings);
  if (const Status valid = checkGrid(spec); !valid) return Result<GridLines>::failure(valid.message());

  Object group;
  group.id = generateObjectId();
  group.name = uniqueName("Grid");
  group.layer = "Grid";
  group.recipe.base = GroupNode{};
  gp_Trsf place;
  place.SetTranslation(gp_Vec(origin.XYZ()));
  // Drawn while a group is open: into that group, as other new geometry.
  if (!activeGroup_.empty()) {
    if (const Object* open = document_.find(activeGroup_)) {
      group.parent = activeGroup_;
      place = document_.worldTransform(*open).Inverted() * place;
    }
  }
  group.transform = place;
  ChangeSet changes(document_);
  changes.add(group);
  // Parts made against a document that does not hold the group yet: put
  // the group in first, then make the parts.
  history_.beginGroup("Grid Lines");
  history_.execute(changes.build("Grid Lines"));
  ChangeSet parts(document_);
  if (const Status made = regrid(document_, *document_.find(group.id), spec, parts, document_.regenContext()); !made) {
    history_.abortGroup();
    return Result<GridLines>::failure(made.message());
  }
  history_.execute(parts.build("Grid Lines"));
  history_.endGroup();

  GridLines out;
  out.grid = group.id;
  std::map<std::string, ObjectId> byKey;
  for (const ObjectId& id : document_.children(group.id)) {
    const Object* c = document_.find(id);
    byKey[attributeOf(*c, "grid_part") + "/" + attributeOf(*c, "grid_axis")] = id;
    if (attributeOf(*c, "grid_part") == "dimension") out.dimensions.push_back(id);
  }
  for (const auto* list : {&spec.x, &spec.y}) {
    for (const GridAxis& a : *list) {
      out.lines.push_back(byKey["line/" + a.id]);
      out.labels.push_back(byKey["label/" + a.id]);
    }
  }
  return out;
}

const GridSpec* Modeler::gridSpec(const ObjectId& grid) const { return gridOf(document_.find(grid)); }

Status Modeler::setLevels(std::vector<FloorLevel> levels) {
  std::set<std::string> ids, names;
  int next = 1;
  const auto past = [&next](const std::string& id) {
    if (id.size() > 1 && id.size() < 9 && id[0] == 'L') {
      try {
        next = std::max(next, std::stoi(id.substr(1)) + 1);
      } catch (...) {
      }
    }
  };
  // Lane fuzz2: an id something still names (its level was taken away) is never given to another level.
  const auto named = [&](const Object& o) {
    for (const char* key : {"base_level", "top_level"})
      if (const auto it = o.attributes.find(key); it != o.attributes.end()) past(it->second);
    if (o.gridPin) past(o.gridPin->startLevel), past(o.gridPin->endLevel);
  };
  for (const FloorLevel& l : document_.settings().levels) past(l.id);
  for (const Object& o : document_.objects()) named(o);
  for (const ComponentDefinition& d : document_.definitions())
    for (const Object& o : d.objects) named(o);
  for (FloorLevel& l : levels) {
    if (l.name.empty()) return Status::failure("Levels need names");
    if (!std::isfinite(l.elevation)) return Status::failure("Level heights must be numbers");
    if (!names.insert(l.name).second) return Status::failure("Level name '" + l.name + "' is used twice");
    if (l.basement != "" && l.basement != "yes" && l.basement != "no")  // A4-4
      return Status::failure("A level's basement is \"\", \"yes\" or \"no\"");
    if (l.id.empty()) l.id = "L" + std::to_string(next++);
    if (!ids.insert(l.id).second) return Status::failure("Level ids must be unique");
  }
  // Lane fuzz1: a generated frame is made again on its own levels: with one of them gone it never could be.
  for (const Object& o : document_.objects()) {
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (!group || group->constructionFrame.empty()) continue;
    const nlohmann::json frame = nlohmann::json::parse(group->constructionFrame, nullptr, false);
    if (!frame.is_object() || !frame.contains("levels") || !frame["levels"].is_object()) continue;
    for (const FloorLevel& l : document_.settings().levels)
      if (!ids.count(l.id) && std::any_of(frame["levels"].begin(), frame["levels"].end(), [&](const nlohmann::json& of) { return of == l.id; }))
        return Status::failure("レベル「" + l.name + "」は架構「" + o.name + "」が使っているので消せません。高さだけ変えるか、先に架構を消します");
  }
  std::stable_sort(levels.begin(), levels.end(),
                   [](const FloorLevel& a, const FloorLevel& b) { return a.elevation < b.elevation; });
  const PersistentSettings before = PersistentSettings::of(document_.settings());
  PersistentSettings after = before;
  after.levels = levels;
  // Lane fuzz2: the attic storages name their level by its name; they go with its new one.
  std::map<std::string, std::string> renamed;
  for (const FloorLevel& was : before.levels)
    for (const FloorLevel& now : levels)
      if (was.id == now.id && was.name != now.name) renamed[was.name] = now.name;
  if (!renamed.empty() && !after.atticStorages.empty()) {
    nlohmann::json attic = nlohmann::json::parse(after.atticStorages, nullptr, false);
    bool any = false;
    if (attic.is_object() && attic.contains("items") && attic["items"].is_array())
      for (auto& item : attic["items"]) {
        if (!item.is_object() || !item.contains("level") || !item["level"].is_string()) continue;
        const auto it = renamed.find(item["level"].get<std::string>());
        if (it != renamed.end()) item["level"] = it->second, any = true;
      }
    if (any) after.atticStorages = attic.dump();
  }
  if (after == before) return Status::success();
  ChangeSet changes(document_);
  pinUp(document_, changes, document_.regenContext(), before.levels, after.levels);
  levelUp(document_, changes, document_.regenContext(), before.levels, after.levels);
  refitWallsToRoofs(document_, changes, document_.regenContext());
  refitStairOpenings(document_, changes, document_.regenContext());
  followUp(document_, changes);  // lane fuzz2: what follows a wall or slab the levels moved (docs/42)
  Command command = changes.build("Edit Levels");
  command.settings = SettingsDelta{before, after};
  history_.execute(std::move(command));
  return Status::success();
}

Status Modeler::setGrid(const ObjectId& grid, const GridSpec& spec) {
  const Object* g = document_.find(grid);
  if (!gridOf(g)) return Status::failure("Not a grid");
  if (g->locked) return Status::failure("'" + g->name + "' is locked");
  if (const Status valid = checkGrid(spec); !valid) return valid;
  GridSpec next = spec;
  // New ids never reuse old ones (pins of erased lines stay broken).
  for (const auto* list : {&next.x, &next.y}) {
    for (const GridAxis& a : *list) {
      if (a.id.size() > 1 && a.id[0] == 'a') {
        try {
          next.nextId = std::max(next.nextId, std::stoi(a.id.substr(1)) + 1);
        } catch (...) {
        }
      }
    }
  }
  next.nextId = std::max(next.nextId, gridOf(g)->nextId);
  if (next == *gridOf(g)) return Status::success();
  ChangeSet changes(document_);
  if (const Status made = regrid(document_, *g, next, changes, document_.regenContext()); !made) return made;
  if (const Status settled = settleMoves(document_, changes, document_.regenContext()); !settled) return settled;
  // smallfix5: walls the grid moved or stretched: their mitred corners (and roofs) made again where they are now, as
  // after a move (else a mitred wall's old corner trim cuts off what it grew by).
  refitWallsToRoofs(document_, changes, document_.regenContext());
  history_.execute(changes.build("Edit Grid"));
  return Status::success();
}

Result<Modeler::GridMembers> Modeler::placeMembersOnGrid(const ObjectId& grid, const GridMemberOptions& options) {
  using R = Result<GridMembers>;
  const Object* g = document_.find(grid);
  const GridSpec* spec = gridOf(g);
  if (!spec) return R::failure("Not a grid");
  if (!options.columns && !options.xBeams && !options.yBeams) return R::failure("Nothing to place");
  GridMemberOptions levelled = options;
  if (!options.baseLevel.empty() || !options.topLevel.empty()) {
    bool hasBase = false, hasTop = false;
    const double base = levelHeight(document_.settings().levels, options.baseLevel, hasBase);
    const double top = levelHeight(document_.settings().levels, options.topLevel, hasTop);
    if (!hasBase || !hasTop) return R::failure("Give both levels (base and top) that exist");
    // Levels are world heights; the grid's own plane may sit higher.
    levelled.base = base - document_.worldTransform(*g).TranslationPart().Z();
    levelled.height = top - base;
  }
  if (!(levelled.height > tolerance::kMinDimension) || !std::isfinite(levelled.base)) {
    return R::failure("The height must be positive");
  }
  auto pick = [](const std::vector<GridAxis>& all, const std::vector<std::string>& wanted) -> Result<std::vector<GridAxis>> {
    std::vector<GridAxis> out;
    for (const GridAxis& a : all) {
      if (wanted.empty() || std::find(wanted.begin(), wanted.end(), a.id) != wanted.end()) out.push_back(a);
    }
    for (const std::string& w : wanted) {
      if (std::none_of(all.begin(), all.end(), [&](const GridAxis& a) { return a.id == w; })) {
        return Result<std::vector<GridAxis>>::failure("No grid line with id '" + w + "'");
      }
    }
    std::sort(out.begin(), out.end(), [](const GridAxis& a, const GridAxis& b) { return a.offset < b.offset; });
    return out;
  };
  auto xs = pick(spec->x, options.x);
  if (!xs) return R::failure(xs.error());
  auto ys = pick(spec->y, options.y);
  if (!ys) return R::failure(ys.error());
  // Members go next to the grid (same parent), in its parent's coordinates.
  const gp_Trsf place = g->transform;
  const gp_Dir up = gp::DZ().Transformed(place);
  auto at = [&](const GridAxis& x, const GridAxis& y, double z) { return gp_Pnt(x.offset, y.offset, z).Transformed(place); };
  // Pins already there: the same thing is not placed twice.
  std::set<std::string> taken;
  // (A column of another storey, between other levels, is another one.)
  auto key = [](const GridPin& p) {
    return p.startX + "/" + p.startY + "@" + p.startLevel + "-" + p.endX + "/" + p.endY + "@" + p.endLevel;
  };
  for (const Object& o : document_.objects()) {
    if (o.gridPin && o.gridPin->grid == grid) taken.insert(key(*o.gridPin));
  }
  ChangeSet changes(document_);
  GridMembers out;
  const RegenContext context = document_.regenContext();
  auto add = [&](const MemberSpec& base, const gp_Pnt& from, const gp_Pnt& to, const GridPin& pin,
                 std::vector<ObjectId>& list) -> Status {
    const std::string k = key(pin);
    if (!taken.insert(k).second) {
      ++out.skipped;
      return Status::success();
    }
    MemberSpec s = base;
    s.start = from;
    s.end = to;
    s.up = up;
    s.name.clear();
    auto made = memberObject(s);
    if (!made) return Status::failure(made.error());
    Object o = *made;
    o.id = generateObjectId();
    o.parent = g->parent;
    o.gridPin = pin;
    // Names unique within this step too.
    o.name += " " + std::to_string(out.columns.size() + out.beams.size() + 1);
    if (const Status built = rebuild(o, context); !built) return built;
    changes.add(o);
    list.push_back(o.id);
    return Status::success();
  };
  const double top = levelled.base + levelled.height;
  const std::string& baseLevel = options.baseLevel;
  const std::string& topLevel = options.topLevel;
  if (options.columns) {
    for (const GridAxis& x : *xs) {
      for (const GridAxis& y : *ys) {
        const Status s = add(*options.columns, at(x, y, levelled.base), at(x, y, top),
                             GridPin{grid, x.id, y.id, x.id, y.id, baseLevel, topLevel}, out.columns);
        if (!s) return R::failure(s.message());
      }
    }
  }
  if (options.xBeams) {
    for (const GridAxis& x : *xs) {
      for (std::size_t i = 0; i + 1 < ys->size(); ++i) {
        const GridAxis& a = (*ys)[i];
        const GridAxis& b = (*ys)[i + 1];
        const Status s = add(*options.xBeams, at(x, a, top), at(x, b, top), GridPin{grid, x.id, a.id, x.id, b.id, topLevel, topLevel}, out.beams);
        if (!s) return R::failure(s.message());
      }
    }
  }
  if (options.yBeams) {
    for (const GridAxis& y : *ys) {
      for (std::size_t i = 0; i + 1 < xs->size(); ++i) {
        const GridAxis& a = (*xs)[i];
        const GridAxis& b = (*xs)[i + 1];
        const Status s = add(*options.yBeams, at(a, y, top), at(b, y, top), GridPin{grid, a.id, y.id, b.id, y.id, topLevel, topLevel}, out.beams);
        if (!s) return R::failure(s.message());
      }
    }
  }
  if (out.columns.empty() && out.beams.empty()) {
    return out.skipped ? R::failure("Every member asked for is there already") : R::failure("Nothing to place");
  }
  history_.execute(changes.build("Members on Grid"));
  return out;
}

Status Modeler::setAnnotationText(const ObjectId& id, const std::string& text) {
  const Object* current = document_.find(id);
  if (!current) return Status::failure("Object not found");
  Object object = *current;
  if (auto* d = std::get_if<LinearDimension>(&object.recipe.base)) {
    d->text = text;  // empty = back to the measured length
  } else if (auto* t = std::get_if<TextNote>(&object.recipe.base)) {
    if (text.empty()) return Status::failure("Text must not be empty");
    t->text = text;
  } else {
    return Status::failure("Not an annotation");
  }
  return commitModified(std::move(object), "Edit Text");
}

namespace {

struct SplitCandidate {
  const Object* object = nullptr;
  TopoDS_Face face;  // world coordinates
  bool profile = false;
};

bool lineCrossesFace(const TopoDS_Face& face, const std::vector<gp_Pnt>& points) {
  if (!geom::isPlanarFace(face)) return false;
  for (const gp_Pnt& p : points) {
    if (!geom::pointOnFace(face, p)) return false;
  }
  return geom::pointOnFaceBoundary(face, points.front()) && geom::pointOnFaceBoundary(face, points.back());
}

// Faces a line could split, in the order to try: loose profiles first (they
// lie on top of solid faces), then faces of solids.
std::vector<SplitCandidate> splitCandidates(const Document& document, const ObjectId& context,
                                            const std::vector<gp_Pnt>& points) {
  std::vector<SplitCandidate> out;
  if (points.size() < 2) return out;
  // Only objects whose box the line reaches (this runs as the pointer
  // moves, for the hint, over every object of a large model).
  Bnd_Box reach;
  for (const gp_Pnt& p : points) reach.Add(p);
  reach.Enlarge(1e-3);
  for (int pass = 0; pass < 2; ++pass) {
    for (const Object& o : document.objects()) {
      if (o.parent != context || o.shape.IsNull() || document.worldBounds(o).IsOut(reach)) continue;
      if (!document.isVisible(o.id)) continue;
      const bool profile = o.kind() == ObjectKind::Face;
      if ((pass == 0) != profile || (!profile && o.kind() != ObjectKind::Solid)) continue;
      const TopoDS_Shape shape = document.worldShape(o);
      for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
        const TopoDS_Face face = TopoDS::Face(e.Current());
        if (lineCrossesFace(face, points)) out.push_back({&o, face, profile});
      }
    }
  }
  return out;
}

}  // namespace

std::optional<ObjectId> Modeler::splitTarget(const std::vector<gp_Pnt>& worldPoints) const {
  // Cheap test for hover hints: the line runs edge to edge across a face.
  const auto candidates = splitCandidates(document_, activeGroup_, worldPoints);
  if (candidates.empty()) return std::nullopt;
  return candidates.front().object->id;
}

Result<ObjectId> Modeler::addProfile(Object object, const std::string& commandName) {
  history_.beginGroup(commandName);
  auto id = addObject(std::move(object), commandName);
  if (!id) {
    history_.abortGroup();
    return id;
  }
  punchHole(*id);
  // Drawn where a face already is: not stacked twice.
  auto settled = settleOverlaps({*id});
  if (!settled) {
    history_.abortGroup();
    return Result<ObjectId>::failure(settled.error());
  }
  history_.endGroup();
  const std::vector<ObjectId> now = settledIds({*id}, *settled);
  return now.empty() ? *id : now.front();
}

void Modeler::punchHole(const ObjectId& profileId) {
  const Object* inner = document_.find(profileId);
  if (!inner || inner->kind() != ObjectKind::Face) return;
  const TopoDS_Shape innerShape = document_.worldShape(*inner);
  if (innerShape.ShapeType() != TopAbs_FACE) return;
  // The smallest coplanar profile around it is the one to cut.
  const Object* host = nullptr;
  double hostArea = 0.0;
  const Bnd_Box innerBox = document_.worldBounds(*inner);
  // Only a face whose box holds the inner one's (boxes first: a floor of
  // thousands of faces checked each geometrically took ever longer).
  auto holds = [&](const Bnd_Box& outer) {
    if (outer.IsVoid() || innerBox.IsVoid()) return false;
    double a0, b0, c0, a1, b1, c1, x0, y0, z0, x1, y1, z1;
    outer.Get(a0, b0, c0, a1, b1, c1);
    innerBox.Get(x0, y0, z0, x1, y1, z1);
    constexpr double slack = 1e-3;
    return x0 >= a0 - slack && y0 >= b0 - slack && z0 >= c0 - slack && x1 <= a1 + slack && y1 <= b1 + slack &&
           z1 <= c1 + slack;
  };
  for (const Object& o : document_.objects()) {
    if (o.id == profileId || o.parent != inner->parent || o.kind() != ObjectKind::Face ||
        !document_.isVisible(o.id) || !holds(document_.worldBounds(o))) {
      continue;
    }
    const TopoDS_Shape outer = document_.worldShape(o);
    if (outer.ShapeType() != TopAbs_FACE) continue;
    if (!geom::faceInsideFace(TopoDS::Face(innerShape), TopoDS::Face(outer))) continue;
    const double a = geom::area(outer);
    if (!host || a < hostArea) {
      host = &o;
      hostArea = a;
    }
  }
  if (!host) return;
  Object cut = *host;
  // The outline's placement in the host's own coordinates.
  const gp_Trsf placement = host->transform.Inverted() * inner->transform;
  cut.recipe.modifiers.push_back(
      HoleOp{BooleanOperand{std::make_shared<const Recipe>(inner->recipe), placement, inner->name}});
  commitModified(std::move(cut), "Hole");  // on failure the host stays as it was
}

Result<ObjectId> Modeler::splitWithLine(const std::vector<gp_Pnt>& worldPoints) {
  if (worldPoints.size() < 2) return Result<ObjectId>::failure("Split needs a line");
  std::string lastError = "The line does not cross a face from edge to edge";
  for (const SplitCandidate& c : splitCandidates(document_, activeGroup_, worldPoints)) {
    // A copy: adding objects below may move the document's storage.
    const Object candidate = *c.object;
    if (c.profile) {
      // Work in the parent's frame, where the profile's placement lives.
      const gp_Trsf toParent = document_.parentTransform(candidate).Inverted();
      std::vector<gp_Pnt> line;
      for (const gp_Pnt& p : worldPoints) line.push_back(p.Transformed(toParent));
      const TopoDS_Face placed = TopoDS::Face(c.face.Moved(TopLoc_Location(toParent)));
      auto parts = geom::splitPlanarFace(placed, line);
      // As the part regenerates (FacePart): e.g. a line across a hole.
      if (!parts) parts = geom::splitPlanarFaceExtended(placed, line);
      if (!parts) {
        lastError = parts.error();
        continue;
      }
      history_.beginGroup("Split Face");
      std::vector<ObjectId> created;
      bool ok = true;
      for (const TopoDS_Face& part : parts.value()) {
        const auto inside = geom::SurfaceRef::fromFace(part);
        if (!inside) {
          ok = false;
          break;
        }
        Object o;
        o.name = uniqueName(candidate.name);
        o.parent = candidate.parent;
        o.layer = candidate.layer;
        o.color = candidate.color;
        o.material = candidate.material;
        o.faceMaterials = candidate.faceMaterials;  // found again on each part
        o.recipe.base = FacePart{{BooleanOperand{std::make_shared<const Recipe>(candidate.recipe),
                                                 candidate.transform, candidate.name}},
                                 line, inside->point};
        auto id = addObject(std::move(o), "Split Face");
        if (!id) {
          lastError = id.error();
          ok = false;
          break;
        }
        created.push_back(*id);
      }
      if (ok && remove({candidate.id})) {
        history_.endGroup();
        return created.front();
      }
      history_.abortGroup();
      continue;
    }
    const gp_Trsf toLocal = document_.worldTransform(candidate).Inverted();
    const TopoDS_Face localFace = TopoDS::Face(c.face.Moved(TopLoc_Location(toLocal)));
    const auto ref = geom::FaceRef::identify(localFace);
    if (!ref) continue;
    std::vector<gp_Pnt> local;
    for (const gp_Pnt& p : worldPoints) local.push_back(p.Transformed(toLocal));
    Object object = candidate;
    object.recipe.modifiers.push_back(SplitOp{*ref, local,std::nullopt});
    const Status s = commitModified(std::move(object), "Split Face");
    if (s) return candidate.id;
    lastError = s.message();
  }
  return Result<ObjectId>::failure(lastError);
}

namespace {

double distanceToPolyline(const gp_Pnt& p, const std::vector<gp_Pnt>& line) {
  double best = std::numeric_limits<double>::max();
  for (std::size_t k = 1; k < line.size(); ++k) {
    const gp_Vec ab(line[k - 1], line[k]);
    const double len2 = ab.SquareMagnitude();
    double t = len2 > 0 ? gp_Vec(line[k - 1], p).Dot(ab) / len2 : 0.0;
    t = std::clamp(t, 0.0, 1.0);
    best = std::min(best, p.Distance(line[k - 1].Translated(ab * t)));
  }
  return best;
}

// The edge lies along the polyline (both ends and the middle).
bool edgeOnLine(const TopoDS_Edge& edge, const std::vector<gp_Pnt>& line) {
  BRepAdaptor_Curve c(edge);
  for (double f : {0.0, 0.5, 1.0}) {
    const gp_Pnt p = c.Value(c.FirstParameter() + f * (c.LastParameter() - c.FirstParameter()));
    if (distanceToPolyline(p, line) > 1e-3) return false;
  }
  return true;
}

int faceCount(const TopoDS_Shape& shape) {
  TopTools_IndexedMapOfShape faces;
  TopExp::MapShapes(shape, TopAbs_FACE, faces);
  return faces.Extent();
}

}  // namespace

std::vector<TopoDS_Face> Modeler::facesAtEdge(const ObjectId& id, const TopoDS_Edge& worldEdge) const {
  std::vector<TopoDS_Face> out;
  const Object* o = document_.find(id);
  if (!o || o->shape.IsNull()) return out;
  const TopoDS_Shape world = document_.worldShape(*o);
  TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
  TopExp::MapShapesAndAncestors(world, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
  int index = edgeFaces.FindIndex(worldEdge);
  for (int i = 1; i <= edgeFaces.Extent() && index == 0; ++i) {
    if (edgeFaces.FindKey(i).TShape() == worldEdge.TShape()) index = i;
  }
  if (index == 0) return out;
  for (const TopoDS_Shape& f : edgeFaces(index)) {
    const TopoDS_Face face = TopoDS::Face(f);
    if (std::none_of(out.begin(), out.end(), [&](const TopoDS_Face& g) { return g.IsSame(face); })) out.push_back(face);
  }
  return out;
}

Status Modeler::eraseCornerEdge(const ObjectId& id, const TopoDS_Edge& worldEdge) {
  const Object* o = document_.find(id);
  if (!o || o->shape.IsNull()) return Status::failure("Object not found");
  if (o->locked) return Status::failure("The object is locked");
  if (o->kind() != ObjectKind::Solid && o->kind() != ObjectKind::Shell) {
    return Status::failure("Only edges of solids and open shapes take their faces with them");
  }
  const std::vector<TopoDS_Face> faces = facesAtEdge(id, worldEdge);
  if (faces.empty()) return Status::failure("The edge is not part of this object");
  return removeFaces(id, faces);
}

Status Modeler::removeFaces(const ObjectId& id, const std::vector<TopoDS_Face>& worldFaces) {
  const Object* current = document_.find(id);
  if (!current || current->shape.IsNull()) return Status::failure("Object not found");
  if (current->kind() != ObjectKind::Solid && current->kind() != ObjectKind::Shell) {
    return Status::failure("Only faces of solids and open shells are deleted on their own");
  }
  Object object = *current;
  const gp_Trsf toLocal = document_.worldTransform(object).Inverted();
  TopTools_IndexedMapOfShape faces;
  TopExp::MapShapes(object.shape, TopAbs_FACE, faces);
  for (const TopoDS_Face& world : worldFaces) {
    int index = faces.FindIndex(world.Moved(TopLoc_Location(toLocal)));
    for (int i = 1; i <= faces.Extent() && index == 0; ++i) {
      if (faces(i).TShape() == world.TShape()) index = i;
    }
    if (index == 0) return Status::failure("The face is not part of this object");
    const TopoDS_Face local = TopoDS::Face(faces(index));
    RemoveFaceOp op;
    if (auto plane = geom::FaceRef::identify(local)) {
      op.plane = plane.value();
    } else if (auto surface = geom::SurfaceRef::fromFace(local)) {
      op.surface = surface.value();
    } else {
      return Status::failure("This face cannot be deleted on its own");
    }
    object.recipe.modifiers.push_back(std::move(op));
  }
  return commitModified(std::move(object), "Delete Face");
}

Status Modeler::fillHoles(const std::vector<ObjectId>& ids) {
  ChangeSet changes(document_);
  bool any = false;
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (current->kind() != ObjectKind::Shell) continue;
    Object object = *current;
    object.recipe.modifiers.push_back(CapHolesOp{});
    const Status built = rebuild(object, document_.regenContext());
    if (!built) return built;
    changes.modify(object);
    any = true;
  }
  if (!any) return Status::failure("Select an open shape (with deleted faces) to fill");
  history_.execute(changes.build("Fill Holes"));
  return Status::success();
}

Status Modeler::reverseFaces(const std::vector<ObjectId>& ids) {
  ChangeSet changes(document_);
  bool any = false;
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (current->kind() != ObjectKind::Shell && current->kind() != ObjectKind::Face) continue;
    Object object = *current;
    // Reversing twice is no reversal: drop the earlier one instead.
    if (!object.recipe.modifiers.empty() && std::holds_alternative<ReverseOp>(object.recipe.modifiers.back())) {
      object.recipe.modifiers.pop_back();
    } else {
      object.recipe.modifiers.push_back(ReverseOp{});
    }
    const Status built = rebuild(object, document_.regenContext());
    if (!built) return built;
    changes.modify(object);
    any = true;
  }
  if (!any) return Status::failure("Solids always face outwards; reverse open shapes or single faces");
  history_.execute(changes.build("Reverse Faces"));
  return Status::success();
}

namespace {

// Corners of a face, in no particular order.
std::vector<gp_Pnt> cornersOf(const TopoDS_Face& face) {
  std::vector<gp_Pnt> out;
  TopTools_IndexedMapOfShape vertices;
  TopExp::MapShapes(face, TopAbs_VERTEX, vertices);
  for (int i = 1; i <= vertices.Extent(); ++i) out.push_back(BRep_Tool::Pnt(TopoDS::Vertex(vertices(i))));
  return out;
}

bool sameCorners(std::vector<gp_Pnt> a, const std::vector<gp_Pnt>& b) {
  if (a.size() != b.size()) return false;
  for (const gp_Pnt& p : b) {
    auto it = std::find_if(a.begin(), a.end(), [&](const gp_Pnt& q) { return q.Distance(p) < 1e-3; });
    if (it == a.end()) return false;
    a.erase(it);
  }
  return true;
}

}  // namespace

Result<Object> Modeler::movedVertices(const Object& current, const std::vector<gp_Pnt>& worldPoints,
                                      const gp_Vec& worldDelta, bool autofold) const {
  using R = Result<Object>;
  if (current.shape.IsNull()) return R::failure("Object not found");
  if (current.locked) return R::failure("The object is locked");
  const ObjectKind kind = current.kind();
  if (kind == ObjectKind::Instance) {
    return R::failure("Component instances cannot be reshaped directly; edit the component (double-click)");
  }
  if (kind != ObjectKind::Solid && kind != ObjectKind::Face && kind != ObjectKind::Shell) {
    return R::failure("Only solids, faces and open shapes can be reshaped by moving corners");
  }
  const gp_Trsf toLocal = document_.worldTransform(current).Inverted();
  MoveVerticesOp op;
  for (gp_Pnt p : worldPoints) {
    p.Transform(toLocal);
    if (std::none_of(op.points.begin(), op.points.end(), [&](const gp_Pnt& q) { return q.Distance(p) < 1e-6; })) {
      op.points.push_back(p);
    }
  }
  const gp_Vec delta = worldDelta.Transformed(toLocal);
  // Lane trimedit (G-D): no move at all only adds points on edges (insertEdgePoints).
  op.direction = delta.Magnitude() < 1e-12 ? gp::DZ() : gp_Dir(delta);
  op.distance = delta.Magnitude() < 1e-12 ? 0.0 : delta.Magnitude();
  op.autofold = autofold;

  Object object = current;
  object.recipe.modifiers.push_back(op);
  const Status built = rebuild(object, document_.regenContext());
  if (!built) return R::failure(built.message());

  // Painted faces: the face rebuilt from the same corners (moved ones moved).
  // A face folded in two keeps its material on both pieces.
  if (!current.faceMaterials.empty()) {
    TopTools_IndexedMapOfShape before;
    TopExp::MapShapes(current.shape, TopAbs_FACE, before);
    std::vector<TopoDS_Face> after;
    for (TopExp_Explorer e(object.shape, TopAbs_FACE); e.More(); e.Next()) after.push_back(TopoDS::Face(e.Current()));
    std::vector<FaceMaterial> carried;
    for (const auto& [index, material] : resolveFaceMaterials(current).faces) {
      const TopoDS_Face beforeFace = TopoDS::Face(before(index));
      std::vector<gp_Pnt> corners = cornersOf(beforeFace);
      for (gp_Pnt& c : corners) {
        if (std::any_of(op.points.begin(), op.points.end(), [&](const gp_Pnt& q) { return q.Distance(c) < 1e-3; })) {
          c.Translate(delta);
        }
      }
      // Lane trimedit: points added on the face's edges are its corners now.
      for (const gp_Pnt& q : op.points) {
        if (geom::onStraightEdge(beforeFace, q)) corners.push_back(q.Translated(delta));
      }
      for (const TopoDS_Face& f : after) {
        const std::vector<gp_Pnt> mine = cornersOf(f);
        const bool same = sameCorners(mine, corners);
        // A piece of a folded face: all its corners are corners of the face.
        const bool piece = !same && std::all_of(mine.begin(), mine.end(), [&](const gp_Pnt& c) {
          return std::any_of(corners.begin(), corners.end(), [&](const gp_Pnt& d) { return c.Distance(d) < 1e-3; });
        });
        if (!same && !piece) continue;
        if (auto fm = FaceMaterial::of(f, material)) carried.push_back(*fm);
        if (same) break;
      }
    }
    object.faceMaterials = std::move(carried);
  }
  return object;
}

Status Modeler::moveVertices(const ObjectId& id, const std::vector<gp_Pnt>& worldPoints, const gp_Vec& worldDelta,
                             bool autofold) {
  if (worldDelta.Magnitude() < tolerance::kMinDimension) return Status::failure("Distance must be non-zero");
  return reshapeVertices(id, worldPoints, worldDelta, autofold, worldPoints.size() == 1 ? "Move Corner" : "Move Edge");
}

Status Modeler::insertEdgePoints(const ObjectId& id, const std::vector<gp_Pnt>& worldPoints) {
  const Object* current = document_.find(id);
  if (!current || current->shape.IsNull()) return Status::failure("Object not found");
  if (worldPoints.empty()) return Status::failure("No points to add");
  const TopoDS_Shape world = document_.worldShape(*current);
  for (const gp_Pnt& p : worldPoints) {
    if (!geom::onStraightEdge(world, p)) {
      return Status::failure("A point to add is not inside a straight edge of the shape (a corner is there already, "
                             "or the point is off its edges)");
    }
  }
  return reshapeVertices(id, worldPoints, gp_Vec(0, 0, 0), false, worldPoints.size() == 1 ? "Add Point" : "Add Points");
}

Status Modeler::reshapeVertices(const ObjectId& id, const std::vector<gp_Pnt>& worldPoints, const gp_Vec& worldDelta,
                                bool autofold, const std::string& commandName) {
  const Object* current = document_.find(id);
  if (!current || current->shape.IsNull()) return Status::failure("Object not found");
  auto moved = movedVertices(*current, worldPoints, worldDelta, autofold);
  if (!moved) return moved.status();
  ChangeSet changes(document_);
  changes.modify(moved.value());

  // Shared boundaries follow (SketchUp): a face, shell or solid beside it in
  // the same group that shares an edge with it (the other half of a split
  // face, a neighbouring profile) moves its corners at those points too.
  // Coordinates alone are not enough: without a shared edge nothing else
  // moves.
  const TopoDS_Shape source = document_.worldShape(*current);
  TopTools_IndexedMapOfShape sourceEdges;
  TopExp::MapShapes(source, TopAbs_EDGE, sourceEdges);
  auto endsOf = [](const TopoDS_Shape& e) {
    return std::make_pair(BRep_Tool::Pnt(TopExp::FirstVertex(TopoDS::Edge(e))),
                          BRep_Tool::Pnt(TopExp::LastVertex(TopoDS::Edge(e))));
  };
  auto sameEdge = [](const std::pair<gp_Pnt, gp_Pnt>& a, const std::pair<gp_Pnt, gp_Pnt>& b) {
    return (a.first.Distance(b.first) < 1e-3 && a.second.Distance(b.second) < 1e-3) ||
           (a.first.Distance(b.second) < 1e-3 && a.second.Distance(b.first) < 1e-3);
  };
  std::vector<std::pair<gp_Pnt, gp_Pnt>> sourceEnds;
  for (int i = 1; i <= sourceEdges.Extent(); ++i) sourceEnds.push_back(endsOf(sourceEdges(i)));
  int followers = 0;
  for (const Object& o : document_.objects()) {
    if (o.id == id || o.parent != current->parent || o.locked || !document_.isVisible(o.id)) continue;
    const ObjectKind k = o.kind();
    if (k != ObjectKind::Face && k != ObjectKind::Shell && k != ObjectKind::Solid) continue;
    const TopoDS_Shape world = document_.worldShape(o);
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(world, TopAbs_EDGE, edges);
    bool connected = false;
    for (int i = 1; i <= edges.Extent() && !connected; ++i) {
      const auto ends = endsOf(edges(i));
      connected = std::any_of(sourceEnds.begin(), sourceEnds.end(), [&](const auto& s) { return sameEdge(s, ends); });
    }
    if (!connected) continue;
    TopTools_IndexedMapOfShape vertices;
    TopExp::MapShapes(world, TopAbs_VERTEX, vertices);
    std::vector<gp_Pnt> mine;
    for (const gp_Pnt& p : worldPoints) {
      bool corner = false;
      for (int i = 1; i <= vertices.Extent() && !corner; ++i) {
        corner = BRep_Tool::Pnt(TopoDS::Vertex(vertices(i))).Distance(p) < 1e-3;
      }
      // Lane trimedit: a point added inside an edge it shares is added to it too.
      if (corner || geom::onStraightEdge(world, p)) mine.push_back(p);
    }
    if (mine.empty()) continue;
    auto follow = movedVertices(o, mine, worldDelta, autofold);
    if (!follow) {
      return Status::failure("'" + o.name + "' shares this edge and cannot follow: " + follow.error());
    }
    changes.modify(follow.value());
    ++followers;
  }
  history_.execute(changes.build(commandName));
  return Status::success();
}

Status Modeler::setEdgesHidden(const ObjectId& id, const std::vector<TopoDS_Edge>& worldEdges, bool hidden) {
  const Object* current = document_.find(id);
  if (!current || current->shape.IsNull()) return Status::failure("Object not found");
  const ObjectKind kind = current->kind();
  if (kind != ObjectKind::Solid && kind != ObjectKind::Face && kind != ObjectKind::Shell) {
    return Status::failure("Edges are hidden on solids, faces and open shapes (inside a group or component, edit it)");
  }
  Object o = *current;
  const gp_Trsf toLocal = document_.worldTransform(o).Inverted();
  TopTools_IndexedMapOfShape edges;
  TopExp::MapShapes(o.shape, TopAbs_EDGE, edges);
  bool changed = false;
  for (const TopoDS_Edge& world : worldEdges) {
    const TopoDS_Shape moved = world.Moved(TopLoc_Location(toLocal));
    int index = edges.FindIndex(moved);
    for (int i = 1; i <= edges.Extent() && index == 0; ++i) {
      if (edges(i).TShape() == world.TShape()) index = i;
    }
    if (index == 0) return Status::failure("The edge is not part of this object");
    const std::vector<int> before = hiddenEdgeIndices(o);
    const bool isHidden = std::find(before.begin(), before.end(), index) != before.end();
    if (hidden == isHidden) continue;
    if (hidden) {
      const auto mark = edgeMark(TopoDS::Edge(edges(index)));
      if (!mark) return Status::failure("This edge cannot be hidden");
      o.hiddenEdges.push_back(*mark);
    } else {
      // Every mark that finds this edge goes.
      std::vector<EdgeMark> kept;
      for (const EdgeMark& mark : o.hiddenEdges) {
        Object probe = o;
        probe.hiddenEdges = {mark};
        const std::vector<int> on = hiddenEdgeIndices(probe);
        if (std::find(on.begin(), on.end(), index) == on.end()) kept.push_back(mark);
      }
      o.hiddenEdges = std::move(kept);
    }
    changed = true;
  }
  if (!changed) return Status::success();
  history_.execute(Command{hidden ? "Hide Edge" : "Show Edge",
                           {ObjectDelta{o.id, *current, o, document_.indexOf(o.id)}}, {}});
  return Status::success();
}

Status Modeler::showHiddenEdges(const std::vector<ObjectId>& ids) {
  ChangeSet changes(document_);
  bool any = false;
  for (const ObjectId& root : ids) {
    for (const ObjectId& id : document_.subtree(root)) {
      const Object* current = document_.find(id);
      if (!current || current->hiddenEdges.empty()) continue;
      Object o = *current;
      o.hiddenEdges.clear();
      changes.modify(o);
      any = true;
    }
  }
  if (any) history_.execute(changes.build("Show Hidden Edges"));
  return Status::success();
}

Result<ObjectId> Modeler::eraseEdge(const ObjectId& id, const TopoDS_Edge& worldEdge) {
  using R = Result<ObjectId>;
  const Object* current = document_.find(id);
  if (!current || current->shape.IsNull()) return R::failure("Object not found");
  const R corner = R::failure("This edge is a corner of the shape, not a line dividing a face; "
                              "erase the whole object by clicking a face");
  // Loose profile split in parts: put them back together.
  if (const auto* part = std::get_if<FacePart>(&current->recipe.base); part && current->recipe.modifiers.empty()) {
    const TopoDS_Edge inParent = TopoDS::Edge(worldEdge.Moved(TopLoc_Location(document_.parentTransform(*current).Inverted())));
    if (part->source.empty() || !edgeOnLine(inParent, part->line)) return corner;
    std::vector<ObjectId> parts;
    for (const Object& o : document_.objects()) {
      const auto* other = std::get_if<FacePart>(&o.recipe.base);
      if (!other || o.parent != current->parent || !o.recipe.modifiers.empty() || other->source.empty()) continue;
      if (other->line.size() != part->line.size()) continue;
      bool same = other->source.front().name == part->source.front().name;
      for (std::size_t k = 0; same && k < part->line.size(); ++k) same = other->line[k].Distance(part->line[k]) < 1e-9;
      if (same) parts.push_back(o.id);
    }
    if (parts.size() < 2) return R::failure("The other part of this face is gone (extruded or deleted); cannot merge");
    const BooleanOperand& source = part->source.front();
    Object merged;
    merged.id = generateObjectId();
    merged.name = source.name.empty() ? current->name : source.name;
    merged.parent = current->parent;
    merged.layer = current->layer;
    merged.color = current->color;
    merged.material = current->material;
    merged.transform = source.placement;
    merged.recipe = *source.recipe;
    if (!rebuild(merged, document_.regenContext())) return R::failure("The original face could not be rebuilt");
    ChangeSet changes(document_);
    for (const ObjectId& p : parts) changes.erase(p);
    changes.add(merged);
    history_.execute(changes.build("Erase Line"));
    return merged.id;
  }
  if (current->kind() != ObjectKind::Solid && current->kind() != ObjectKind::Face &&
      current->kind() != ObjectKind::Shell) return corner;
  // Solids: the two faces beside the edge must lie on one surface (one
  // plane, or one cylinder / cone a line was drawn across).
  const gp_Trsf toLocal = document_.worldTransform(*current).Inverted();
  const TopoDS_Edge local = TopoDS::Edge(worldEdge.Moved(TopLoc_Location(toLocal)));
  TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
  TopExp::MapShapesAndAncestors(current->shape, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
  int index = edgeFaces.FindIndex(local);
  for (int i = 1; i <= edgeFaces.Extent() && index == 0; ++i) {
    if (edgeFaces.FindKey(i).TShape() == worldEdge.TShape()) index = i;
  }
  if (index == 0) return R::failure("The edge is not part of this object");
  const TopTools_ListOfShape& beside = edgeFaces(index);
  if (beside.Extent() != 2) return corner;
  if (beside.First().IsSame(beside.Last()) ||  // the seam of a round face
      !geom::sameSurface(TopoDS::Face(beside.First()), TopoDS::Face(beside.Last()))) return corner;
  // That segment only, as SketchUp's eraser: a step merging the two faces
  // beside it, added after everything else (lines drawn later across it
  // stay; dropping the split that drew it took the whole line and failed
  // when later lines crossed it). Nothing else may change: the same
  // volume, one face less.
  const double volume = geom::volume(current->shape);
  const int faces = faceCount(current->shape);
  const auto mark = edgeMark(TopoDS::Edge(edgeFaces.FindKey(index)));
  if (!mark) return corner;
  Object object = *current;
  object.recipe.modifiers.push_back(MergeAcrossOp{mark->point, mark->direction});
  if (!rebuild(object, document_.regenContext()) || faceCount(object.shape) != faces - 1 ||
      std::abs(geom::volume(object.shape) - volume) > 1e-6 * std::max(1.0, std::abs(volume))) {
    return R::failure("This line cannot be erased: the faces beside it do not join into one");
  }
  const Status s = commitModified(std::move(object), "Erase Line");
  if (!s) return R::failure(s.message());
  return id;
}

namespace {

// End points of an open curve object (world), if it is one.
std::optional<std::pair<gp_Pnt, gp_Pnt>> curveEnds(const Document& document, const Object& o) {
  if (o.kind() != ObjectKind::Curve || !document.isVisible(o.id)) return std::nullopt;
  const TopoDS_Shape shape = document.worldShape(o);
  TopoDS_Vertex a, b;
  if (shape.ShapeType() == TopAbs_EDGE) TopExp::Vertices(TopoDS::Edge(shape), a, b);
  else if (shape.ShapeType() == TopAbs_WIRE) TopExp::Vertices(TopoDS::Wire(shape), a, b);
  else return std::nullopt;  // A layer compound is not a single chain.
  if (a.IsNull() || b.IsNull()) return std::nullopt;
  const gp_Pnt pa = BRep_Tool::Pnt(a), pb = BRep_Tool::Pnt(b);
  if (pa.Distance(pb) < 1e-3) return std::nullopt;  // already closed
  return std::make_pair(pa, pb);
}

}  // namespace

bool Modeler::facesIntoSolid(const TopoDS_Face& worldFace, const ObjectId& parent) const {
  const auto n = geom::planarFaceNormal(worldFace);
  const auto inside = geom::SurfaceRef::fromFace(worldFace);
  if (!n || !inside) return false;
  for (const Object& o : document_.objects()) {
    if (o.kind() != ObjectKind::Solid || o.parent != parent || !document_.isVisible(o.id)) continue;
    for (TopExp_Explorer e(document_.worldShape(o), TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face host = TopoDS::Face(e.Current());
      const auto hn = geom::planarFaceNormal(host);
      if (hn && hn->IsParallel(*n, 1e-6) && geom::pointOnFace(host, inside->point)) return hn->Dot(*n) < 0;
    }
  }
  return false;
}

bool Modeler::isLooseCurveEnd(const gp_Pnt& p) const {
  for (const Object& o : document_.objects()) {
    if (const auto ends = curveEnds(document_, o)) {
      if (ends->first.Distance(p) < 1e-3 || ends->second.Distance(p) < 1e-3) return true;
    }
  }
  return false;
}

std::vector<gp_Pnt> Modeler::openCurveEnds() const {
  std::vector<gp_Pnt> ends;
  for (const Object& o : document_.objects()) {
    if (o.parent != activeGroup_) continue;
    if (const auto e = curveEnds(document_, o)) {
      ends.push_back(e->first);
      ends.push_back(e->second);
    }
  }
  // Ends met by no other end: compared with the ends in the same and the
  // neighbouring cells only (every pair took long with thousands of lines).
  constexpr double tol = 1e-3;
  auto cellOf = [](const gp_Pnt& p) {
    return std::array<long long, 3>{std::llround(std::floor(p.X() / (4 * tol))),
                                    std::llround(std::floor(p.Y() / (4 * tol))),
                                    std::llround(std::floor(p.Z() / (4 * tol)))};
  };
  std::map<std::array<long long, 3>, std::vector<std::size_t>> cells;
  for (std::size_t i = 0; i < ends.size(); ++i) cells[cellOf(ends[i])].push_back(i);
  std::vector<gp_Pnt> open;
  for (std::size_t i = 0; i < ends.size(); ++i) {
    int shared = 0;
    const auto c = cellOf(ends[i]);
    for (long long dx = -1; dx <= 1; ++dx) {
      for (long long dy = -1; dy <= 1; ++dy) {
        for (long long dz = -1; dz <= 1; ++dz) {
          const auto it = cells.find({c[0] + dx, c[1] + dy, c[2] + dz});
          if (it == cells.end()) continue;
          for (std::size_t j : it->second) shared += ends[i].Distance(ends[j]) < tol;
        }
      }
    }
    if (shared == 1) open.push_back(ends[i]);
  }
  return open;
}

Result<ObjectId> Modeler::faceFromLoop(const ObjectId& curveId, bool* loopFound) {
  if (loopFound) *loopFound = false;
  const Object* start = document_.find(curveId);
  if (!start) return Result<ObjectId>::failure("Object not found");
  const auto startEnds = curveEnds(document_, *start);
  if (!startEnds) return Result<ObjectId>::failure("Not an open curve");
  struct Candidate {
    const Object* object;
    gp_Pnt a, b;
  };
  // Both ends must meet another curve for a loop (most lines drawn do not):
  // found by boxes first, without reading every curve's ends.
  auto metAt = [&](const gp_Pnt& p) {
    Bnd_Box at;
    at.Add(p);
    at.Enlarge(1e-3);
    for (const Object& o : document_.objects()) {
      if (o.id == curveId || o.parent != start->parent || o.shape.IsNull() || document_.worldBounds(o).IsOut(at)) {
        continue;
      }
      const auto ends = curveEnds(document_, o);
      if (ends && (ends->first.Distance(p) < 1e-3 || ends->second.Distance(p) < 1e-3)) return true;
    }
    return false;
  };
  if (!metAt(startEnds->first) || !metAt(startEnds->second)) {
    return Result<ObjectId>::failure("The curve does not close a loop");
  }
  std::vector<Candidate> candidates;
  for (const Object& o : document_.objects()) {
    if (o.id == curveId || o.parent != start->parent) continue;
    if (const auto ends = curveEnds(document_, o)) candidates.push_back({&o, ends->first, ends->second});
  }
  // The shortest chain from the curve's end back to its start, breadth
  // first over the meeting points (each point once): a depth-first walk
  // through every route froze for minutes on a grid of lines the curve
  // did not close against.
  constexpr double tol = 1e-3;
  std::vector<gp_Pnt> nodes;
  std::map<std::array<long long, 3>, std::vector<int>> cells;
  auto cellOf = [&](const gp_Pnt& p) {
    return std::array<long long, 3>{std::llround(std::floor(p.X() / (4 * tol))),
                                    std::llround(std::floor(p.Y() / (4 * tol))),
                                    std::llround(std::floor(p.Z() / (4 * tol)))};
  };
  auto nodeOf = [&](const gp_Pnt& p) {
    const auto c = cellOf(p);
    for (long long dx = -1; dx <= 1; ++dx) {
      for (long long dy = -1; dy <= 1; ++dy) {
        for (long long dz = -1; dz <= 1; ++dz) {
          const auto it = cells.find({c[0] + dx, c[1] + dy, c[2] + dz});
          if (it == cells.end()) continue;
          for (int n : it->second) {
            if (nodes[static_cast<std::size_t>(n)].Distance(p) < tol) return n;
          }
        }
      }
    }
    nodes.push_back(p);
    cells[c].push_back(static_cast<int>(nodes.size()) - 1);
    return static_cast<int>(nodes.size()) - 1;
  };
  const int from = nodeOf(startEnds->second), to = nodeOf(startEnds->first);
  std::vector<std::vector<std::pair<int, int>>> links;  // node -> (candidate, other node)
  for (std::size_t i = 0; i < candidates.size(); ++i) {
    const int a = nodeOf(candidates[i].a), b = nodeOf(candidates[i].b);
    if (static_cast<int>(links.size()) < static_cast<int>(nodes.size())) links.resize(nodes.size());
    if (a == b) continue;
    links[static_cast<std::size_t>(a)].push_back({static_cast<int>(i), b});
    links[static_cast<std::size_t>(b)].push_back({static_cast<int>(i), a});
  }
  links.resize(nodes.size());
  std::vector<std::pair<int, int>> came(nodes.size(), {-1, -1});  // (candidate, previous node)
  std::vector<int> depth(nodes.size(), -1);
  std::deque<int> queue{from};
  depth[static_cast<std::size_t>(from)] = 0;
  while (!queue.empty() && depth[static_cast<std::size_t>(to)] < 0) {
    const int at = queue.front();
    queue.pop_front();
    if (depth[static_cast<std::size_t>(at)] > 32) break;
    for (const auto& [candidate, next] : links[static_cast<std::size_t>(at)]) {
      if (depth[static_cast<std::size_t>(next)] >= 0) continue;
      depth[static_cast<std::size_t>(next)] = depth[static_cast<std::size_t>(at)] + 1;
      came[static_cast<std::size_t>(next)] = {candidate, at};
      queue.push_back(next);
    }
  }
  if (from == to || depth[static_cast<std::size_t>(to)] < 0) {
    return faceFromCurveJunctions(curveId, loopFound);
  }
  std::vector<int> path;
  for (int at = to; at != from; at = came[static_cast<std::size_t>(at)].second) {
    path.push_back(came[static_cast<std::size_t>(at)].first);
  }
  std::reverse(path.begin(), path.end());
  if (loopFound) *loopFound = true;

  std::vector<const Object*> members = {start};
  for (int i : path) members.push_back(candidates[static_cast<std::size_t>(i)].object);
  LoopProfile loop;
  std::vector<ObjectId> ids;
  for (const Object* o : members) {
    loop.curves.push_back(BooleanOperand{std::make_shared<const Recipe>(o->recipe), o->transform, o->name});
    ids.push_back(o->id);
  }
  // Drawn on a face of a solid: face outwards like it (as profiles drawn
  // with the rectangle tool do), so pushing in cuts and pulling out adds.
  {
    std::vector<TopoDS_Shape> placed;
    for (const BooleanOperand& c : loop.curves) {
      auto shape = regenerate(*c.recipe, document_.regenContext());
      if (!shape) break;
      placed.push_back(shape->Moved(TopLoc_Location(document_.parentTransform(*start) * c.placement)));
    }
    auto candidate = placed.size() == loop.curves.size() ? geom::faceFromCurves(placed)
                                                          : Result<TopoDS_Face>::failure("");
    if (candidate) loop.reversed = facesIntoSolid(candidate.value(), start->parent);
    // There and back along the same line (e.g. a line drawn again over one
    // already there): no area, not a loop.
    if (candidate && geom::area(candidate.value()) < tolerance::kMinDimension * tolerance::kMinDimension) {
      if (loopFound) *loopFound = false;
      return Result<ObjectId>::failure("The curve does not close a loop");
    }
  }
  Object face;
  face.name = uniqueName("Face");
  face.parent = start->parent;
  face.recipe.base = std::move(loop);
  history_.beginGroup("Face");
  auto id = addObject(std::move(face), "Face");
  if (!id) {
    history_.abortGroup();
    return id;
  }
  punchHole(*id);
  if (const Status removed = remove(ids); !removed) {
    history_.abortGroup();
    return Result<ObjectId>::failure(removed.message());
  }
  history_.endGroup();
  return id;
}

namespace {

// The loose straight lines a chain can close areas with: same group, same
// plane, visible. Segments of `chain` come first (fresh).
struct CrossingSetup {
  gp_Pln plane;
  std::vector<std::pair<gp_Pnt, gp_Pnt>> segments;
  std::vector<bool> fresh;
  std::vector<std::pair<const Object*, std::size_t>> owners;  // (object, segment index in it), null = chain
  std::vector<bool> fixed;               // an edge of a solid: bounds faces, never replaced
  std::vector<TopoDS_Face> existing;     // faces of those solids on the plane (already faces)
};

std::vector<gp_Pnt> worldPolyline(const Document& document, const Object& o) {
  std::vector<gp_Pnt> out;
  const auto* line = std::get_if<PolylineCurve>(&o.recipe.base);
  if (!line || !o.recipe.modifiers.empty()) return out;
  if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "room_line") return out;
  const gp_Trsf world = document.worldTransform(o);
  for (const gp_Pnt& p : line->points) out.push_back(p.Transformed(world));
  return out;
}

std::optional<CrossingSetup> crossingSetup(const Document& document, const std::vector<gp_Pnt>& chain,
                                           const ObjectId& parent, const ObjectId& skip,
                                           std::optional<gp_Pln> forced = std::nullopt) {
  constexpr double kTol = 1e-4;
  if (chain.size() < 2) return std::nullopt;
  std::vector<const Object*> others;
  for (const Object& o : document.objects()) {
    if (o.id == skip || o.parent != parent || o.kind() != ObjectKind::Curve || !document.isVisible(o.id)) continue;
    if (worldPolyline(document, o).size() >= 2) others.push_back(&o);
  }
  // The plane: the chain's own, else the chain's line with a line it crosses.
  std::optional<gp_Pln> plane = forced;
  const gp_Vec d(chain.front(), chain.back());
  for (std::size_t i = 1; i + 1 < chain.size() && !plane; ++i) {
    const gp_Vec n = gp_Vec(chain.front(), chain[i]).Crossed(gp_Vec(chain.front(), chain.back()));
    if (n.Magnitude() > 1e-6 * d.SquareMagnitude() + 1e-9) plane = gp_Pln(chain.front(), gp_Dir(n));
  }
  for (std::size_t k = 1; k < chain.size() && !plane; ++k) {
    const gp_Vec dk(chain[k - 1], chain[k]);
    if (dk.Magnitude() < kTol) continue;
    for (const Object* o : others) {
      const std::vector<gp_Pnt> pts = worldPolyline(document, *o);
      for (std::size_t j = 1; j < pts.size() && !plane; ++j) {
        const gp_Vec e(pts[j - 1], pts[j]);
        const gp_Vec n = dk.Crossed(e);
        if (n.Magnitude() < 1e-9 * dk.Magnitude() * e.Magnitude()) continue;
        const gp_Pln candidate(chain[k - 1], gp_Dir(n));
        if (candidate.Distance(pts[j - 1]) < kTol) plane = candidate;  // they meet (same plane)
      }
    }
  }
  if (!plane) return std::nullopt;
  // Faces drawn on the ground look up; vertical ones keep the plane's side.
  if (plane->Axis().Direction().Z() < -1e-9) plane = gp_Pln(plane->Location(), plane->Axis().Direction().Reversed());
  for (const gp_Pnt& p : chain) {
    if (plane->Distance(p) > kTol) return std::nullopt;  // not flat: no faces
  }
  CrossingSetup setup;
  setup.plane = *plane;
  for (std::size_t k = 1; k < chain.size(); ++k) {
    setup.segments.emplace_back(chain[k - 1], chain[k]);
    setup.fresh.push_back(true);
    setup.owners.emplace_back(nullptr, k - 1);
  }
  // Lines on the plane, kept only when joined to the chain (touching or
  // crossing it, directly or through other such lines): the rest cannot
  // bound a region with it, and arranging every line of a large drawing
  // took ever longer.
  struct Line {
    const Object* object;
    std::vector<gp_XY> pts;
    std::vector<gp_Pnt> world;
    bool joined = false;
  };
  const gp_Ax3 frame = plane->Position();
  auto to2d = [&](const gp_Pnt& p) {
    const gp_XYZ d = p.XYZ() - frame.Location().XYZ();
    return gp_XY(d.Dot(frame.XDirection().XYZ()), d.Dot(frame.YDirection().XYZ()));
  };
  std::vector<Line> lines;
  for (const Object* o : others) {
    std::vector<gp_Pnt> pts = worldPolyline(document, *o);
    if (std::any_of(pts.begin(), pts.end(), [&](const gp_Pnt& p) { return plane->Distance(p) > kTol; })) continue;
    Line line{o, {}, std::move(pts), false};
    for (const gp_Pnt& p : line.world) line.pts.push_back(to2d(p));
    lines.push_back(std::move(line));
  }
  // Segments by the cells they pass through (within kTol): column by
  // column, the rows the segment spans there. A slanted line covers about
  // as many cells as it is long, not as its bounding box is large (a 1 km
  // diagonal covered a million).
  constexpr double kCell = 1000.0;  // mm
  auto cellRange = [&](const gp_XY& a, const gp_XY& b, auto&& visit) {
    auto cell = [](double v) { return std::llround(std::floor(v / kCell)); };
    const gp_XY& left = a.X() <= b.X() ? a : b;
    const gp_XY& right = a.X() <= b.X() ? b : a;
    const double dx = right.X() - left.X();
    const long long x0 = cell(left.X() - kTol), x1 = cell(right.X() + kTol);
    for (long long x = x0; x <= x1; ++x) {
      // The part of the segment over this column (widened by kTol).
      const double xa = std::max(left.X(), x * kCell - kTol), xb = std::min(right.X(), (x + 1) * kCell + kTol);
      double ya = left.Y(), yb = right.Y();
      if (dx > 1e-12) {
        ya = left.Y() + (right.Y() - left.Y()) * std::clamp((xa - left.X()) / dx, 0.0, 1.0);
        yb = left.Y() + (right.Y() - left.Y()) * std::clamp((xb - left.X()) / dx, 0.0, 1.0);
      }
      const long long y0 = cell(std::min(ya, yb) - kTol), y1 = cell(std::max(ya, yb) + kTol);
      for (long long y = y0; y <= y1; ++y) visit(std::make_pair(x, y));
    }
  };
  std::map<std::pair<long long, long long>, std::vector<std::size_t>> cells;
  for (std::size_t i = 0; i < lines.size(); ++i) {
    for (std::size_t k = 1; k < lines[i].pts.size(); ++k) {
      cellRange(lines[i].pts[k - 1], lines[i].pts[k], [&](const auto& c) { cells[c].push_back(i); });
    }
  }
  auto meet = [&](const gp_XY& a, const gp_XY& b, const gp_XY& c, const gp_XY& d) {
    // Segments ab and cd crossing or touching (within kTol).
    auto distance = [](const gp_XY& p, const gp_XY& u, const gp_XY& v) {
      const gp_XY uv = v - u;
      const double len2 = uv.SquareModulus();
      const double t = len2 < 1e-18 ? 0.0 : std::clamp((p - u).Dot(uv) / len2, 0.0, 1.0);
      return (p - (u + uv * t)).Modulus();
    };
    auto side = [](const gp_XY& u, const gp_XY& v, const gp_XY& p) { return (v - u).Crossed(p - u); };
    const double s1 = side(a, b, c), s2 = side(a, b, d), s3 = side(c, d, a), s4 = side(c, d, b);
    if (((s1 > 0 && s2 < 0) || (s1 < 0 && s2 > 0)) && ((s3 > 0 && s4 < 0) || (s3 < 0 && s4 > 0))) return true;
    return distance(c, a, b) < kTol || distance(d, a, b) < kTol || distance(a, c, d) < kTol || distance(b, c, d) < kTol;
  };
  std::vector<std::pair<gp_XY, gp_XY>> frontier;
  for (std::size_t k = 1; k < chain.size(); ++k) frontier.emplace_back(to2d(chain[k - 1]), to2d(chain[k]));
  while (!frontier.empty()) {
    const auto [a, b] = frontier.back();
    frontier.pop_back();
    cellRange(a, b, [&](const auto& c) {
      const auto it = cells.find(c);
      if (it == cells.end()) return;
      for (std::size_t i : it->second) {
        Line& line = lines[i];
        if (line.joined) continue;
        for (std::size_t k = 1; k < line.pts.size() && !line.joined; ++k) {
          line.joined = meet(a, b, line.pts[k - 1], line.pts[k]);
        }
        if (!line.joined) continue;
        for (std::size_t k = 1; k < line.pts.size(); ++k) frontier.emplace_back(line.pts[k - 1], line.pts[k]);
      }
    });
  }
  for (const Line& line : lines) {
    if (!line.joined) continue;
    for (std::size_t k = 1; k < line.world.size(); ++k) {
      setup.segments.emplace_back(line.world[k - 1], line.world[k]);
      setup.fresh.push_back(false);
      setup.owners.emplace_back(line.object, k - 1);
    }
  }
  setup.fixed.assign(setup.segments.size(), false);
  return setup;
}

// Ungrouped solids and open shells beside the chain (same group, visible)
// whose bounding box reaches it: their faces can close areas with it.
std::vector<const Object*> solidsNear(const Document& document, const std::vector<gp_Pnt>& chain,
                                      const ObjectId& parent) {
  Bnd_Box reach;
  for (const gp_Pnt& p : chain) reach.Add(p);
  reach.Enlarge(1e-3);
  std::vector<const Object*> out;
  for (const Object& o : document.objects()) {
    if (o.parent != parent || o.shape.IsNull() || document.worldBounds(o).IsOut(reach)) continue;
    if (o.kind() != ObjectKind::Solid && o.kind() != ObjectKind::Shell) continue;
    if (document.isVisible(o.id)) out.push_back(&o);
  }
  return out;
}

// The setups on planes of solid faces that hold the whole chain: the chain,
// loose lines on that plane, and the straight edges of those solids lying on
// it (fixed: they bound new faces but stay as they are).
std::vector<CrossingSetup> solidSetups(const Document& document, const std::vector<gp_Pnt>& chain,
                                       const ObjectId& parent, const ObjectId& skip) {
  constexpr double kTol = 1e-4;
  std::vector<CrossingSetup> out;
  const std::vector<const Object*> solids = solidsNear(document, chain, parent);
  if (solids.empty()) return out;
  std::vector<gp_Pln> planes;
  for (const Object* o : solids) {
    for (TopExp_Explorer f(document.worldShape(*o), TopAbs_FACE); f.More(); f.Next()) {
      gp_Pln pln;
      if (!geom::isPlanarFace(TopoDS::Face(f.Current()), &pln)) continue;
      if (std::any_of(chain.begin(), chain.end(), [&](const gp_Pnt& p) { return pln.Distance(p) > kTol; })) continue;
      const bool known = std::any_of(planes.begin(), planes.end(), [&](const gp_Pln& q) {
        return q.Axis().Direction().IsParallel(pln.Axis().Direction(), 1e-9) && q.Distance(pln.Location()) < kTol;
      });
      if (!known) planes.push_back(pln);
    }
  }
  for (const gp_Pln& pln : planes) {
    auto setup = crossingSetup(document, chain, parent, skip, pln);
    if (!setup) continue;
    for (const Object* o : solids) {
      const TopoDS_Shape world = document.worldShape(*o);
      for (TopExp_Explorer f(world, TopAbs_FACE); f.More(); f.Next()) {
        gp_Pln on;
        const TopoDS_Face face = TopoDS::Face(f.Current());
        if (geom::isPlanarFace(face, &on) && on.Axis().Direction().IsParallel(pln.Axis().Direction(), 1e-9) &&
            on.Distance(pln.Location()) < kTol) {
          setup->existing.push_back(face);
        }
      }
      TopTools_IndexedMapOfShape edges;
      TopExp::MapShapes(world, TopAbs_EDGE, edges);
      for (int i = 1; i <= edges.Extent(); ++i) {
        const TopoDS_Edge edge = TopoDS::Edge(edges(i));
        if (BRep_Tool::Degenerated(edge) || BRepAdaptor_Curve(edge).GetType() != GeomAbs_Line) continue;
        const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(edge));
        const gp_Pnt b = BRep_Tool::Pnt(TopExp::LastVertex(edge));
        if (pln.Distance(a) > kTol || pln.Distance(b) > kTol) continue;
        setup->segments.emplace_back(a, b);
        setup->fresh.push_back(false);
        setup->owners.emplace_back(nullptr, 0);
        setup->fixed.push_back(true);
      }
    }
    out.push_back(std::move(*setup));
  }
  return out;
}

// A point strictly inside a simple polygon lying in `plane`.
std::optional<gp_Pnt> insidePolygon(const std::vector<gp_Pnt>& polygon, const gp_Pln& plane) {
  const gp_Ax3 frame = plane.Position();
  auto uv = [&](const gp_Pnt& p) {
    const gp_Vec d(frame.Location(), p);
    return gp_Pnt2d(d.Dot(gp_Vec(frame.XDirection())), d.Dot(gp_Vec(frame.YDirection())));
  };
  std::vector<gp_Pnt2d> pts;
  for (const gp_Pnt& p : polygon) pts.push_back(uv(p));
  auto inside = [&](const gp_Pnt2d& q) {
    bool in = false;
    for (std::size_t i = 0, j = pts.size() - 1; i < pts.size(); j = i++) {
      if ((pts[i].Y() > q.Y()) != (pts[j].Y() > q.Y()) &&
          q.X() < (pts[j].X() - pts[i].X()) * (q.Y() - pts[i].Y()) / (pts[j].Y() - pts[i].Y()) + pts[i].X()) {
        in = !in;
      }
    }
    return in;
  };
  const std::size_t n = pts.size();
  if (n < 3) return std::nullopt;
  std::vector<gp_Pnt2d> tries;
  gp_XY c(0, 0);
  for (const gp_Pnt2d& p : pts) c += p.XY();
  tries.emplace_back(c / static_cast<double>(n));
  for (std::size_t i = 0; i < n; ++i) {  // centres of corner triangles
    tries.emplace_back((pts[(i + n - 1) % n].XY() + pts[i].XY() + pts[(i + 1) % n].XY()) / 3.0);
  }
  for (const gp_Pnt2d& q : tries) {
    if (!inside(q)) continue;
    return gp_Pnt(frame.Location().XYZ() + q.X() * frame.XDirection().XYZ() + q.Y() * frame.YDirection().XYZ());
  }
  return std::nullopt;
}

// Regions of an arrangement that are not already faces of the solids, and
// which pieces bound them.
void keepNewRegions(const CrossingSetup& setup, geom::LineArrangement& arrangement) {
  if (setup.existing.empty()) return;
  std::vector<std::vector<gp_Pnt>> kept;
  for (const auto& region : arrangement.regions) {
    const auto at = insidePolygon(region, setup.plane);
    if (!at) continue;
    const bool covered = std::any_of(setup.existing.begin(), setup.existing.end(), [&](const TopoDS_Face& f) {
      return BRepClass_FaceClassifier(f, *at, 1e-6).State() == TopAbs_IN;
    });
    if (!covered) kept.push_back(region);
  }
  arrangement.regions = kept;
  for (auto& piece : arrangement.pieces) {
    piece.bounding = false;
    for (const auto& region : kept) {
      for (std::size_t i = 0; i < region.size() && !piece.bounding; ++i) {
        const gp_Pnt& a = region[i];
        const gp_Pnt& b = region[(i + 1) % region.size()];
        piece.bounding = (a.Distance(piece.a) < 1e-6 && b.Distance(piece.b) < 1e-6) ||
                         (a.Distance(piece.b) < 1e-6 && b.Distance(piece.a) < 1e-6);
      }
    }
  }
}

// The first setup (the chain's own plane, else a solid face's plane through
// it) whose arrangement closes new areas.
std::optional<std::pair<CrossingSetup, geom::LineArrangement>> closingSetup(const Document& document,
                                                                            const std::vector<gp_Pnt>& chain,
                                                                            const ObjectId& parent,
                                                                            const ObjectId& skip) {
  std::vector<CrossingSetup> setups;
  if (auto own = crossingSetup(document, chain, parent, skip)) setups.push_back(std::move(*own));
  for (CrossingSetup& s : solidSetups(document, chain, parent, skip)) setups.push_back(std::move(s));
  for (CrossingSetup& setup : setups) {
    if (setup.segments.size() < 3) continue;
    geom::LineArrangement arrangement = geom::arrangeLines(setup.segments, setup.fresh, setup.plane);
    keepNewRegions(setup, arrangement);
    if (!arrangement.regions.empty()) return std::make_pair(std::move(setup), std::move(arrangement));
  }
  return std::nullopt;
}

}  // namespace

bool Modeler::closesByCrossing(const std::vector<gp_Pnt>& chain) const {
  return closingSetup(document_, chain, activeGroup_, {}).has_value();
}

Result<std::vector<ObjectId>> Modeler::facesFromCrossings(const ObjectId& curveId) {
  using R = Result<std::vector<ObjectId>>;
  const Object* start = document_.find(curveId);
  if (!start) return R::failure("Object not found");
  const std::vector<gp_Pnt> chain = worldPolyline(document_, *start);
  if (chain.size() < 2) return std::vector<ObjectId>{};
  auto closing = closingSetup(document_, chain, start->parent, curveId);
  if (!closing) return std::vector<ObjectId>{};
  const CrossingSetup* setup = &closing->first;
  const geom::LineArrangement& arrangement = closing->second;

  // Lines with a piece bounding a new face are replaced: their other pieces
  // (tails) come back as lines, in order.
  std::vector<const Object*> touched{start};
  for (const geom::LineArrangement::Piece& piece : arrangement.pieces) {
    const Object* owner = setup->owners[static_cast<std::size_t>(piece.segment)].first;
    if (piece.bounding && owner && std::find(touched.begin(), touched.end(), owner) == touched.end()) {
      touched.push_back(owner);
    }
  }
  std::vector<std::vector<gp_Pnt>> leftovers;
  for (const Object* o : touched) {
    std::vector<gp_Pnt> run;
    for (const geom::LineArrangement::Piece& piece : arrangement.pieces) {
      if (setup->fixed[static_cast<std::size_t>(piece.segment)]) continue;  // a solid's edge
      const Object* owner = setup->owners[static_cast<std::size_t>(piece.segment)].first;
      if ((owner ? owner : start) != o) continue;
      if (piece.bounding || (!run.empty() && run.back().Distance(piece.a) > 1e-6)) {
        if (run.size() >= 2) leftovers.push_back(run);
        run.clear();
      }
      if (piece.bounding) continue;
      if (run.empty()) run.push_back(piece.a);
      run.push_back(piece.b);
    }
    if (run.size() >= 2) leftovers.push_back(run);
  }

  history_.beginGroup("Faces");
  std::vector<ObjectId> faces;
  std::vector<ObjectId> removed;
  for (const Object* o : touched) removed.push_back(o->id);
  if (const Status s = remove(removed); !s) {
    history_.abortGroup();
    return R::failure(s.message());
  }
  for (const std::vector<gp_Pnt>& region : arrangement.regions) {
    auto face = createPolygon(region);
    if (!face) {
      history_.abortGroup();
      return R::failure(face.error());
    }
    faces.push_back(*face);
  }
  for (const std::vector<gp_Pnt>& run : leftovers) {
    if (auto line = createPolyline(run); !line) {
      history_.abortGroup();
      return R::failure(line.error());
    }
  }
  history_.endGroup();
  return faces;
}

namespace {

// A sub-edge of `edge` between curve parameters (null when too short).
TopoDS_Edge subEdge(const TopoDS_Edge& edge, double t0, double t1) {
  if (t1 - t0 < 1e-9) return {};
  double f, l;
  const Handle(Geom_Curve) curve = BRep_Tool::Curve(edge, f, l);
  if (curve.IsNull()) return {};
  BRepBuilderAPI_MakeEdge make(curve, t0, t1);
  if (!make.IsDone()) return {};
  const TopoDS_Edge piece = make.Edge();
  if (GCPnts_AbscissaPoint::Length(BRepAdaptor_Curve(piece)) < tolerance::kMinDimension) return {};
  return piece;
}

// Edges of a wire / curve shape in drawing order.
std::vector<TopoDS_Edge> chainOf(const TopoDS_Shape& shape) {
  std::vector<TopoDS_Edge> out;
  for (TopExp_Explorer w(shape, TopAbs_WIRE); w.More(); w.Next()) {
    for (BRepTools_WireExplorer e(TopoDS::Wire(w.Current())); e.More(); e.Next()) out.push_back(e.Current());
    return out;
  }
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) out.push_back(TopoDS::Edge(e.Current()));
  return out;
}

// Loose-line recipes (world coordinates) for edges in order: runs of
// straight edges -> one polyline, circular -> arc, others -> the curve as it
// is (exact, never a polyline through points on it).
std::vector<std::pair<Recipe, std::string>> curveRecipes(const std::vector<TopoDS_Edge>& run) {
  std::vector<std::pair<Recipe, std::string>> out;
  std::vector<gp_Pnt> polyline;
  auto flush = [&] {
    if (polyline.size() >= 2) {
      Recipe r;
      r.base = PolylineCurve{polyline};
      out.emplace_back(std::move(r), "Line");
    }
    polyline.clear();
  };
  for (const TopoDS_Edge& edge : run) {
    const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(edge, true));
    const gp_Pnt b = BRep_Tool::Pnt(TopExp::LastVertex(edge, true));
    BRepAdaptor_Curve c(edge);
    if (c.GetType() == GeomAbs_Line) {
      if (polyline.empty() || polyline.back().Distance(a) > 1e-6) {
        flush();
        polyline.push_back(a);
      }
      polyline.push_back(b);
      continue;
    }
    flush();
    const gp_Pnt mid = c.Value(0.5 * (c.FirstParameter() + c.LastParameter()));
    Recipe r;
    if (c.GetType() == GeomAbs_Circle && a.Distance(b) > tolerance::kMinDimension) {
      const gp_Dir normal = c.Circle().Axis().Direction();
      const gp_Vec chord(a, b);
      const gp_Vec side = gp_Vec(normal).Crossed(chord);
      const gp_Pnt chordMid((a.XYZ() + b.XYZ()) / 2.0);
      r.base = ArcCurve{a, b, normal, gp_Vec(chordMid, mid).Dot(side.Normalized()), false};
      out.emplace_back(std::move(r), "Arc");
      continue;
    }
    // A whole circle, an ellipse, a spline: kept exactly as it is.
    r.base = ImportedShape{BRepBuilderAPI_Copy(edge).Shape(), "line"};
    out.emplace_back(std::move(r), c.GetType() == GeomAbs_Circle ? "Circle" : "Curve");
  }
  flush();
  return out;
}

// Turns edges (in order, world coordinates) back into loose lines (see
// curveRecipes).
Status recreateCurves(Modeler& m, const std::vector<TopoDS_Edge>& run, std::vector<ObjectId>& made) {
  for (auto& [recipe, kind] : curveRecipes(run)) {
    Result<ObjectId> id = Result<ObjectId>::failure("");
    if (const auto* line = std::get_if<PolylineCurve>(&recipe.base)) {
      id = m.createPolyline(line->points);
    } else if (const auto* arc = std::get_if<ArcCurve>(&recipe.base)) {
      id = m.createArc(arc->start, arc->end, arc->normal, arc->bulge, false);
    } else {
      id = m.importShape(std::get<ImportedShape>(recipe.base).shape, kind, "line");
    }
    if (!id) return id.status();
    made.push_back(*id);
  }
  return Status::success();
}

}  // namespace

Result<std::vector<ObjectId>> Modeler::eraseLinePiece(const ObjectId& id, const TopoDS_Edge& worldEdge,
                                                      const gp_Pnt& worldPoint) {
  using R = Result<std::vector<ObjectId>>;
  const Object* o = document_.find(id);
  if (!o || o->shape.IsNull()) return R::failure("Object not found");
  if (o->locked) return R::failure("The object is locked");
  const ObjectKind kind = o->kind();
  if (kind != ObjectKind::Curve && kind != ObjectKind::Face) {
    return R::failure("Lines are erased piece by piece on loose lines and flat faces");
  }
  const TopoDS_Shape world = document_.worldShape(*o);
  // The chains of edges: one for a line; each loop of a face (outer first).
  std::vector<std::vector<TopoDS_Edge>> chains;
  std::vector<bool> closed;
  if (kind == ObjectKind::Curve) {
    chains.push_back(chainOf(world));
    closed.push_back(false);
  } else {
    if (world.ShapeType() != TopAbs_FACE) return R::failure("Lines are erased piece by piece on flat faces only");
    const TopoDS_Face face = TopoDS::Face(world);
    const TopoDS_Wire outer = BRepTools::OuterWire(face);
    std::vector<TopoDS_Wire> wires{outer};
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
      if (!w.Current().IsSame(outer)) wires.push_back(TopoDS::Wire(w.Current()));
    }
    for (const TopoDS_Wire& w : wires) {
      std::vector<TopoDS_Edge> chain;
      for (BRepTools_WireExplorer e(w, face); e.More(); e.Next()) chain.push_back(e.Current());
      chains.push_back(chain);
      closed.push_back(true);
    }
  }
  std::size_t ci = 0, ei = 0;
  bool found = false;
  for (std::size_t c = 0; c < chains.size() && !found; ++c) {
    for (std::size_t e = 0; e < chains[c].size() && !found; ++e) {
      if (chains[c][e].IsSame(worldEdge) || chains[c][e].TShape() == worldEdge.TShape()) {
        ci = c;
        ei = e;
        found = true;
      }
    }
  }
  if (!found) return R::failure("The edge is not part of this object");
  const TopoDS_Edge edge = chains[ci][ei];

  // Break points on it: where lines or face outlines of the same group (and
  // the object's other edges) cross or end on it.
  double f, l;
  const Handle(Geom_Curve) curve = BRep_Tool::Curve(edge, f, l);
  if (curve.IsNull()) return R::failure("This line cannot be erased piece by piece");
  std::vector<double> cuts{f, l};
  std::vector<TopoDS_Shape> others;
  for (const Object& other : document_.objects()) {
    if (other.id == id || other.parent != o->parent || !document_.isVisible(other.id)) continue;
    if (other.kind() == ObjectKind::Curve || other.kind() == ObjectKind::Face) others.push_back(document_.worldShape(other));
  }
  for (const auto& chain : chains) {
    for (const TopoDS_Edge& e : chain) {
      if (!e.IsSame(edge)) others.push_back(e);
    }
  }
  for (const TopoDS_Shape& other : others) {
    for (TopExp_Explorer oe(other, TopAbs_EDGE); oe.More(); oe.Next()) {
      BRepExtrema_DistShapeShape d(edge, oe.Current());
      if (!d.IsDone() || d.Value() > 1e-3) continue;
      for (int k = 1; k <= d.NbSolution(); ++k) {
        GeomAPI_ProjectPointOnCurve on(d.PointOnShape1(k), curve, f, l);
        if (on.NbPoints() > 0 && on.LowerDistance() < 1e-3) cuts.push_back(on.LowerDistanceParameter());
      }
    }
  }
  std::sort(cuts.begin(), cuts.end());
  GeomAPI_ProjectPointOnCurve click(worldPoint, curve, f, l);
  const double t = click.NbPoints() > 0 ? click.LowerDistanceParameter() : 0.5 * (f + l);
  double ta = f, tb = l;
  for (double c : cuts) {
    if (c <= t) ta = std::max(ta, c);
    if (c >= t) tb = std::min(tb, c);
  }
  if (tb - ta < 1e-12) return R::failure("Click on the line piece to erase");
  // The pieces of the edge before and after the erased one, in chain order.
  const bool reversed = edge.Orientation() == TopAbs_REVERSED;
  TopoDS_Edge low = subEdge(edge, f, ta), high = subEdge(edge, tb, l);
  if (reversed) {
    if (!low.IsNull()) low.Reverse();
    if (!high.IsNull()) high.Reverse();
    std::swap(low, high);
  }
  std::vector<std::vector<TopoDS_Edge>> runs;
  const std::vector<TopoDS_Edge>& chain = chains[ci];
  if (closed[ci]) {
    std::vector<TopoDS_Edge> run;
    if (!high.IsNull()) run.push_back(high);
    for (std::size_t k = 1; k < chain.size(); ++k) run.push_back(chain[(ei + k) % chain.size()]);
    if (!low.IsNull()) run.push_back(low);
    runs.push_back(run);
  } else {
    std::vector<TopoDS_Edge> before(chain.begin(), chain.begin() + static_cast<std::ptrdiff_t>(ei));
    if (!low.IsNull()) before.push_back(low);
    std::vector<TopoDS_Edge> after;
    if (!high.IsNull()) after.push_back(high);
    after.insert(after.end(), chain.begin() + static_cast<std::ptrdiff_t>(ei) + 1, chain.end());
    runs.push_back(before);
    runs.push_back(after);
  }
  for (std::size_t c = 0; c < chains.size(); ++c) {
    if (c != ci) runs.push_back(chains[c]);  // a face's holes stay as lines
  }

  history_.beginGroup("Erase Line");
  if (const Status removed = remove({id}); !removed) {
    history_.abortGroup();
    return R::failure(removed.message());
  }
  std::vector<ObjectId> made;
  for (const auto& run : runs) {
    if (run.empty()) continue;
    if (const Status s = recreateCurves(*this, run, made); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  history_.endGroup();
  return made;
}

namespace {

// Edges joined end to end into runs (each oriented along its run), so that
// lines come back as polylines rather than one object per edge.
std::vector<std::vector<TopoDS_Edge>> chainRuns(std::vector<TopoDS_Edge> edges) {
  auto first = [](const TopoDS_Edge& e) { return BRep_Tool::Pnt(TopExp::FirstVertex(e, true)); };
  auto last = [](const TopoDS_Edge& e) { return BRep_Tool::Pnt(TopExp::LastVertex(e, true)); };
  std::vector<std::vector<TopoDS_Edge>> runs;
  std::vector<bool> used(edges.size(), false);
  for (std::size_t s = 0; s < edges.size(); ++s) {
    if (used[s]) continue;
    used[s] = true;
    std::deque<TopoDS_Edge> run{edges[s]};
    for (bool grown = true; grown;) {
      grown = false;
      for (std::size_t k = 0; k < edges.size() && !grown; ++k) {
        if (used[k]) continue;
        const TopoDS_Edge e = edges[k];
        if (first(e).Distance(last(run.back())) < 1e-6) {
          run.push_back(e);
        } else if (last(e).Distance(last(run.back())) < 1e-6) {
          run.push_back(TopoDS::Edge(e.Reversed()));
        } else if (last(e).Distance(first(run.front())) < 1e-6) {
          run.push_front(e);
        } else if (first(e).Distance(first(run.front())) < 1e-6) {
          run.push_front(TopoDS::Edge(e.Reversed()));
        } else {
          continue;
        }
        used[k] = true;
        grown = true;
      }
    }
    runs.emplace_back(run.begin(), run.end());
  }
  return runs;
}

bool containsEdge(const std::vector<TopoDS_Edge>& list, const TopoDS_Edge& e) {
  return std::any_of(list.begin(), list.end(),
                     [&](const TopoDS_Edge& x) { return x.IsSame(e) || x.TShape() == e.TShape(); });
}

}  // namespace

Result<std::vector<ObjectId>> Modeler::deleteFaces(const ObjectId& id, const std::vector<TopoDS_Face>& worldFaces,
                                                   const std::vector<TopoDS_Edge>& droppedEdges) {
  using R = Result<std::vector<ObjectId>>;
  const Object* o = document_.find(id);
  if (!o || o->shape.IsNull()) return R::failure("Object not found");
  if (o->locked) return R::failure("The object is locked");
  const ObjectKind kind = o->kind();
  if (kind != ObjectKind::Face && kind != ObjectKind::Solid && kind != ObjectKind::Shell) {
    return R::failure("Only faces of profiles, solids and open shapes are deleted on their own");
  }
  if (worldFaces.empty() && droppedEdges.empty()) return R::failure("No face to delete");
  if (o->parent != activeGroup_) return R::failure("Open the group to delete faces inside it");
  const TopoDS_Shape world = document_.worldShape(*o);
  TopTools_IndexedMapOfShape allFaces;
  TopExp::MapShapes(world, TopAbs_FACE, allFaces);
  TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
  TopExp::MapShapesAndAncestors(world, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
  // The faces that go: those asked for, and those an edge taken away bounds.
  auto indexOf = [&](const TopoDS_Shape& f) {
    int index = allFaces.FindIndex(f);
    for (int i = 1; i <= allFaces.Extent() && index == 0; ++i) {
      if (allFaces(i).TShape() == f.TShape()) index = i;
    }
    return index;
  };
  std::set<int> going;
  for (const TopoDS_Face& f : worldFaces) {
    const int index = indexOf(f);
    if (index == 0) return R::failure("The face is not part of this object");
    going.insert(index);
  }
  std::vector<TopoDS_Edge> dropped;
  for (const TopoDS_Edge& e : droppedEdges) {
    int index = edgeFaces.FindIndex(e);
    for (int i = 1; i <= edgeFaces.Extent() && index == 0; ++i) {
      if (edgeFaces.FindKey(i).TShape() == e.TShape()) index = i;
    }
    if (index == 0) return R::failure("The edge is not part of this object");
    dropped.push_back(TopoDS::Edge(edgeFaces.FindKey(index)));
    for (const TopoDS_Shape& f : edgeFaces(index)) going.insert(indexOf(f));
  }
  // Lines left: edges of the faces that go which no remaining face uses.
  std::vector<TopoDS_Edge> lines;
  for (int i = 1; i <= edgeFaces.Extent(); ++i) {
    const TopoDS_Edge edge = TopoDS::Edge(edgeFaces.FindKey(i));
    if (BRep_Tool::Degenerated(edge) || containsEdge(dropped, edge)) continue;
    bool byGoing = false, byStaying = false;
    for (const TopoDS_Shape& f : edgeFaces(i)) (going.count(indexOf(f)) ? byGoing : byStaying) = true;
    if (byGoing && !byStaying) lines.push_back(edge);
  }
  const bool everything = static_cast<int>(going.size()) == allFaces.Extent();
  const std::string layer = o->layer;
  history_.beginGroup("Delete");
  if (everything) {
    if (const Status s = remove({id}); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  } else {
    std::vector<TopoDS_Face> faces;
    for (int index : going) faces.push_back(TopoDS::Face(allFaces(index)));
    if (const Status s = removeFaces(id, faces); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  std::vector<ObjectId> made;
  for (const auto& run : chainRuns(lines)) {
    if (const Status s = recreateCurves(*this, run, made); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  for (const ObjectId& line : made) {
    if (layer.empty()) continue;
    if (const Status s = setLayer(line, layer); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  history_.endGroup();
  return made;
}

namespace {

// An edge recognised by its geometry: both ends and its middle.
struct EdgeKey {
  gp_Pnt a, b, mid;
  static EdgeKey of(const TopoDS_Edge& e) {
    BRepAdaptor_Curve c(e);
    return {BRep_Tool::Pnt(TopExp::FirstVertex(e)), BRep_Tool::Pnt(TopExp::LastVertex(e)),
            c.Value(0.5 * (c.FirstParameter() + c.LastParameter()))};
  }
  bool matches(const TopoDS_Edge& e) const {
    const EdgeKey k = of(e);
    const bool ends = (a.Distance(k.a) < 1e-6 && b.Distance(k.b) < 1e-6) || (a.Distance(k.b) < 1e-6 && b.Distance(k.a) < 1e-6);
    return ends && mid.Distance(k.mid) < 1e-6;
  }
};

// A face recognised by a point strictly inside it and its plane's normal.
struct FaceKey {
  gp_Pnt inside;
  gp_Dir normal;
  bool matches(const TopoDS_Face& f) const {
    const auto n = geom::planarFaceNormal(f);
    if (n && n->Angle(normal) > 1e-6) return false;
    return BRepClass_FaceClassifier(f, inside, 1e-6).State() == TopAbs_IN;
  }
};

}  // namespace

Result<DeleteOutcome> Modeler::deleteSelection(const std::vector<DeleteTarget>& targets) {
  using R = Result<DeleteOutcome>;
  if (targets.empty()) return R::failure("Nothing selected to delete");
  // Faces inside an opening (its jambs, head or sill) stand for the opening: deleting them
  // removes that opening and the wall is whole again there (docs/90 G-01), instead of tearing
  // those faces out of the wall. Only when nothing else is selected with them.
  {
    std::map<ObjectId, std::set<std::size_t>> byHost;
    bool reveals = true;
    for (const DeleteTarget& t : targets) {
      if (t.whole || t.faces.empty() || !t.edges.empty()) reveals = false;
      for (std::size_t i = 0; reveals && i < t.faces.size(); ++i) {
        const auto index = openingOfFace(t.id, t.faces[i]);
        if (index) byHost[t.id].insert(*index);
        else reveals = false;
      }
      if (!reveals) break;
    }
    if (reveals && !byHost.empty()) {
      DeleteOutcome out;
      history_.beginGroup("Remove Opening");
      for (const auto& [host, indices] : byHost) {
        const Status removed = removeOpenings(host, std::vector<std::size_t>(indices.begin(), indices.end()));
        if (!removed) {
          history_.abortGroup();
          return R::failure(removed.message());
        }
        out.openings += static_cast<int>(indices.size());
      }
      history_.endGroup();
      return out;
    }
  }
  // 1. Everything located and described before anything changes.
  struct Plan {
    ObjectId id;
    ObjectId parent;
    std::string name;
    std::vector<FaceKey> faces;
    std::vector<EdgeKey> edges;
  };
  std::vector<ObjectId> whole;
  std::vector<Plan> plans;
  for (const DeleteTarget& t : targets) {
    const Object* o = document_.find(t.id);
    if (!o) return R::failure("Something selected no longer exists; select again");
    if (o->locked) return R::failure("'" + o->name + "' is locked");
    if (t.whole || (t.faces.empty() && t.edges.empty())) {
      whole.push_back(t.id);
      continue;
    }
    const ObjectKind kind = o->kind();
    if (kind != ObjectKind::Curve && kind != ObjectKind::Face && kind != ObjectKind::Shell && kind != ObjectKind::Solid) {
      return R::failure("Faces and edges of '" + o->name + "' cannot be deleted on their own; delete the whole object");
    }
    Plan plan{t.id, o->parent, o->name, {}, {}};
    for (const TopoDS_Face& f : t.faces) {
      auto ref = geom::FaceRef::identify(f);
      if (!ref || !ref->inside) return R::failure("A selected face of '" + o->name + "' is not flat; delete the whole object");
      plan.faces.push_back({*ref->inside, ref->normal});
    }
    for (const TopoDS_Edge& e : t.edges) plan.edges.push_back(EdgeKey::of(e));
    plans.push_back(std::move(plan));
  }
  // Parts of objects that go as a whole anyway.
  plans.erase(std::remove_if(plans.begin(), plans.end(), [&](const Plan& p) {
                return std::any_of(whole.begin(), whole.end(), [&](const ObjectId& w) {
                  return w == p.id || document_.isAncestor(w, p.id);
                });
              }),
              plans.end());

  // Finds an element again, in its object or (after a merge made a new
  // object) among the objects beside it.
  auto candidates = [&](const Plan& p) {
    std::vector<const Object*> out;
    if (const Object* o = document_.find(p.id)) out.push_back(o);
    for (const Object& o : document_.objects()) {
      if (o.id != p.id && o.parent == p.parent && !o.shape.IsNull() && document_.isVisible(o.id)) out.push_back(&o);
    }
    return out;
  };
  auto findEdge = [&](const Plan& p, const EdgeKey& key) -> std::optional<std::pair<ObjectId, TopoDS_Edge>> {
    for (const Object* o : candidates(p)) {
      TopTools_IndexedMapOfShape edges;
      TopExp::MapShapes(document_.worldShape(*o), TopAbs_EDGE, edges);
      for (int i = 1; i <= edges.Extent(); ++i) {
        if (key.matches(TopoDS::Edge(edges(i)))) return std::make_pair(o->id, TopoDS::Edge(edges(i)));
      }
    }
    return std::nullopt;
  };
  auto findFace = [&](const Plan& p, const FaceKey& key) -> std::optional<std::pair<ObjectId, TopoDS_Face>> {
    for (const Object* o : candidates(p)) {
      for (TopExp_Explorer f(document_.worldShape(*o), TopAbs_FACE); f.More(); f.Next()) {
        if (key.matches(TopoDS::Face(f.Current()))) return std::make_pair(o->id, TopoDS::Face(f.Current()));
      }
    }
    return std::nullopt;
  };

  DeleteOutcome outcome;
  history_.beginGroup("Delete");
  auto fail = [&](const std::string& why) {
    history_.abortGroup();
    return R::failure(why);
  };
  if (!whole.empty()) {
    if (const Status s = remove(whole); !s) return fail(s.message());
    outcome.removed = whole;
  }
  for (const Plan& plan : plans) {
    const Object* o = document_.find(plan.id);
    // 2. Lines: just the selected edges go; the rest stays as lines.
    if (o && o->kind() == ObjectKind::Curve) {
      TopTools_IndexedMapOfShape edges;
      TopExp::MapShapes(document_.worldShape(*o), TopAbs_EDGE, edges);
      std::vector<TopoDS_Edge> rest;
      int hit = 0;
      for (int i = 1; i <= edges.Extent(); ++i) {
        const TopoDS_Edge e = TopoDS::Edge(edges(i));
        const bool chosen =
            std::any_of(plan.edges.begin(), plan.edges.end(), [&](const EdgeKey& k) { return k.matches(e); });
        hit += chosen;
        if (!chosen) rest.push_back(e);
      }
      if (hit == 0) return fail("The selected line of '" + plan.name + "' was not found any more; select again");
      const std::string layer = o->layer;
      if (const Status s = remove({plan.id}); !s) return fail(s.message());
      outcome.removed.push_back(plan.id);
      std::vector<ObjectId> made;
      for (const auto& run : chainRuns(rest)) {
        if (const Status s = recreateCurves(*this, run, made); !s) return fail(s.message());
      }
      for (const ObjectId& line : made) {
        if (!layer.empty()) {
          if (const Status s = setLayer(line, layer); !s) return fail(s.message());
        }
      }
      outcome.lines.insert(outcome.lines.end(), made.begin(), made.end());
      continue;
    }
    // 3. Lines dividing a flat face: the faces join (if that is all the
    //    edge does; a selected face beside it goes below instead).
    std::vector<EdgeKey> bounding;
    for (const EdgeKey& key : plan.edges) {
      auto found = findEdge(plan, key);
      if (!found) continue;  // went with an earlier one
      const auto beside = facesAtEdge(found->first, found->second);
      const bool besideSelected = std::any_of(beside.begin(), beside.end(), [&](const TopoDS_Face& f) {
        return std::any_of(plan.faces.begin(), plan.faces.end(), [&](const FaceKey& k) { return k.matches(f); });
      });
      bool dividing = false;
      if (beside.size() == 2 && !besideSelected) {
        const auto n0 = geom::planarFaceNormal(beside[0]);
        const auto n1 = geom::planarFaceNormal(beside[1]);
        dividing = (n0 && n1 && n0->Angle(*n1) < 1e-6) ||
                   (!beside[0].IsSame(beside[1]) && geom::sameSurface(beside[0], beside[1]));  // across a cylinder
      }
      const Object* owner = document_.find(found->first);
      const bool facePart = owner && std::holds_alternative<FacePart>(owner->recipe.base);
      if (dividing || (facePart && !besideSelected)) {
        auto merged = eraseEdge(found->first, found->second);
        if (merged) {
          ++outcome.merged;
          continue;
        }
        // Taking it away as a boundary would delete both faces: refused.
        if (dividing) return fail("'" + plan.name + "': " + merged.error());
      }
      bounding.push_back(key);
    }
    // 4. Faces, and the faces that selected edges bound.
    if (plan.faces.empty() && bounding.empty()) continue;
    std::map<ObjectId, std::pair<std::vector<TopoDS_Face>, std::vector<TopoDS_Edge>>> work;
    for (const FaceKey& key : plan.faces) {
      auto found = findFace(plan, key);
      if (!found) continue;  // went with an earlier one
      work[found->first].first.push_back(found->second);
    }
    for (const EdgeKey& key : bounding) {
      auto found = findEdge(plan, key);
      if (!found) continue;
      work[found->first].second.push_back(found->second);
    }
    for (const auto& [id, elements] : work) {
      const bool existed = document_.find(id) != nullptr;
      auto lines = deleteFaces(id, elements.first, elements.second);
      if (!lines) return fail("'" + plan.name + "': " + lines.error());
      outcome.lines.insert(outcome.lines.end(), lines->begin(), lines->end());
      if (existed && !document_.find(id)) outcome.removed.push_back(id);
    }
  }
  history_.endGroup();
  return outcome;
}

namespace {

// The transform maps everything onto itself (a whole number of turns,
// no shift), within the model tolerance at 100 m from the axis.
bool landsOnItself(const gp_Trsf& t) {
  for (const gp_Pnt& p : {gp_Pnt(0, 0, 0), gp_Pnt(1e5, 0, 0), gp_Pnt(0, 1e5, 0), gp_Pnt(0, 0, 1e5)}) {
    if (p.Transformed(t).Distance(p) > tolerance::kMinDimension) return false;
  }
  return true;
}

}  // namespace

Result<std::vector<ObjectId>> Modeler::copyEdges(const std::vector<TopoDS_Edge>& worldEdges,
                                                 const gp_Trsf& worldDelta, int count) {
  using R = Result<std::vector<ObjectId>>;
  if (worldEdges.empty()) return R::failure("No edges to copy");
  if (count < 1 || count > 10000) return R::failure("Count must be between 1 and 10000");
  // Straight edges already there (this group, shown): a copy landing on one
  // is not made again.
  auto onExisting = [&](const TopoDS_Edge& e) {
    if (BRepAdaptor_Curve(e).GetType() != GeomAbs_Line) return false;
    const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(e)), b = BRep_Tool::Pnt(TopExp::LastVertex(e));
    for (const Object& o : document_.objects()) {
      if (o.parent != activeGroup_ || !document_.isVisible(o.id) || o.shape.IsNull()) continue;
      const ObjectKind k = o.kind();
      if (k != ObjectKind::Curve && k != ObjectKind::Face && k != ObjectKind::Shell && k != ObjectKind::Solid) continue;
      TopTools_IndexedMapOfShape edges;
      TopExp::MapShapes(document_.worldShape(o), TopAbs_EDGE, edges);
      for (int i = 1; i <= edges.Extent(); ++i) {
        const TopoDS_Edge x = TopoDS::Edge(edges(i));
        const gp_Pnt c = BRep_Tool::Pnt(TopExp::FirstVertex(x)), d = BRep_Tool::Pnt(TopExp::LastVertex(x));
        if ((a.Distance(c) < 1e-6 && b.Distance(d) < 1e-6) || (a.Distance(d) < 1e-6 && b.Distance(c) < 1e-6)) {
          return true;
        }
      }
    }
    return false;
  };
  history_.beginGroup("Copy");
  std::vector<ObjectId> made;
  gp_Trsf at;
  for (int k = 1; k <= count; ++k) {
    at = worldDelta * at;
    if (landsOnItself(at)) continue;
    std::vector<TopoDS_Edge> moved;
    for (const TopoDS_Edge& e : worldEdges) {
      const TopoDS_Edge copy = TopoDS::Edge(BRepBuilderAPI_Transform(e, at, Standard_True).Shape());
      if (!onExisting(copy)) moved.push_back(copy);
    }
    for (const auto& run : chainRuns(moved)) {
      // A straight run across a face divides it (no line of its own then).
      const bool straight = std::all_of(run.begin(), run.end(), [](const TopoDS_Edge& e) {
        return BRepAdaptor_Curve(e).GetType() == GeomAbs_Line;
      });
      if (straight) {
        std::vector<gp_Pnt> points{BRep_Tool::Pnt(TopExp::FirstVertex(run.front(), true))};
        for (const TopoDS_Edge& e : run) points.push_back(BRep_Tool::Pnt(TopExp::LastVertex(e, true)));
        // A closed flat outline (e.g. a face's edges copied): a face, as
        // drawing it would make (SketchUp) - unless its sides run across
        // faces there (a top face's edges copied down a box): then they
        // divide those faces, side by side, and no face fills the outline.
        if (points.size() >= 4 && points.front().Distance(points.back()) < 1e-6) {
          int divided = 0;
          std::vector<std::vector<gp_Pnt>> rest;
          for (std::size_t i = 1; i < points.size(); ++i) {
            auto d = splitAcross({points[i - 1], points[i]});
            if (!d) {
              history_.abortGroup();
              return R::failure(d.error());
            }
            divided += d->faces;
            rest.insert(rest.end(), d->rest.begin(), d->rest.end());
          }
          if (divided > 0) {
            for (const std::vector<gp_Pnt>& part : rest) {
              auto id = createPolyline(part);
              if (!id) {
                history_.abortGroup();
                return R::failure(id.error());
              }
              made.push_back(*id);
            }
            continue;
          }
          points.pop_back();
          if (auto face = createPolygon(points)) {
            made.push_back(*face);
            continue;
          }
          points.push_back(points.front());
        }
        if (splitWithLine(points)) continue;
      }
      if (const Status s = recreateCurves(*this, run, made); !s) {
        history_.abortGroup();
        return R::failure(s.message());
      }
    }
  }
  // Partly on lines already there: only the new pieces stay.
  auto settled = settleOverlaps(made);
  if (!settled) {
    history_.abortGroup();
    return R::failure(settled.error());
  }
  history_.endGroup();
  return settledIds(made, *settled);
}

// --- overlaps -----------------------------------------------------------------------

namespace {

struct Segment {
  gp_Pnt a, b;
};

void collectEdges(const TopoDS_Shape& world, std::vector<Segment>& straight, std::vector<TopoDS_Edge>& curved) {
  TopTools_IndexedMapOfShape edges;
  TopExp::MapShapes(world, TopAbs_EDGE, edges);
  for (int i = 1; i <= edges.Extent(); ++i) {
    const TopoDS_Edge e = TopoDS::Edge(edges(i));
    if (BRep_Tool::Degenerated(e)) continue;
    if (BRepAdaptor_Curve(e).GetType() == GeomAbs_Line) {
      straight.push_back({BRep_Tool::Pnt(TopExp::FirstVertex(e)), BRep_Tool::Pnt(TopExp::LastVertex(e))});
    } else {
      curved.push_back(e);
    }
  }
}

gp_Pnt midOf(const TopoDS_Edge& e) {
  BRepAdaptor_Curve c(e);
  return c.Value(0.5 * (c.FirstParameter() + c.LastParameter()));
}

// The same curved edge (ends either way round and the middle).
bool sameCurvedEdge(const TopoDS_Edge& x, const TopoDS_Edge& y, double tol) {
  const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(x)), b = BRep_Tool::Pnt(TopExp::LastVertex(x));
  const gp_Pnt c = BRep_Tool::Pnt(TopExp::FirstVertex(y)), d = BRep_Tool::Pnt(TopExp::LastVertex(y));
  const bool ends = (a.Distance(c) < tol && b.Distance(d) < tol) || (a.Distance(d) < tol && b.Distance(c) < tol);
  return ends && midOf(x).Distance(midOf(y)) < tol;
}

// The parts of [0, length] no interval in `covers` takes (each > tol).
std::vector<std::pair<double, double>> uncovered(double length, std::vector<std::pair<double, double>> covers,
                                                 double tol) {
  std::sort(covers.begin(), covers.end());
  std::vector<std::pair<double, double>> out;
  double at = 0.0;
  for (const auto& [lo, hi] : covers) {
    if (lo - at > tol) out.emplace_back(at, lo);
    at = std::max(at, hi);
  }
  if (length - at > tol) out.emplace_back(at, length);
  return out;
}

// The one flat face of a shape (a face object), else null.
TopoDS_Face lonePlanarFace(const TopoDS_Shape& shape, gp_Pln* plane) {
  TopTools_IndexedMapOfShape faces;
  TopExp::MapShapes(shape, TopAbs_FACE, faces);
  if (faces.Extent() != 1) return {};
  const TopoDS_Face face = TopoDS::Face(faces(1));
  if (!geom::isPlanarFace(face, plane)) return {};
  return face;
}

// Faces of a boolean result worth keeping, turned to face along `normal`.
std::vector<TopoDS_Face> regionsOf(const TopoDS_Shape& shape, const gp_Dir& normal, double minArea) {
  std::vector<TopoDS_Face> out;
  if (shape.IsNull()) return out;
  for (TopExp_Explorer f(shape, TopAbs_FACE); f.More(); f.Next()) {
    TopoDS_Face face = TopoDS::Face(f.Current());
    if (geom::area(face) < minArea) continue;
    const auto n = geom::planarFaceNormal(face);
    if (n && n->Dot(normal) < 0) face = TopoDS::Face(face.Reversed());
    out.push_back(TopoDS::Face(BRepBuilderAPI_Copy(face).Shape()));
  }
  return out;
}

TopoDS_Shape faceBoolean(bool common, const TopoDS_Shape& a, const TopoDS_Shape& b) {
  TopTools_ListOfShape args, tools;
  args.Append(a);
  tools.Append(b);
  std::unique_ptr<BRepAlgoAPI_BooleanOperation> op;
  if (common) {
    op = std::make_unique<BRepAlgoAPI_Common>();
  } else {
    op = std::make_unique<BRepAlgoAPI_Cut>();
  }
  op->SetArguments(args);
  op->SetTools(tools);
  op->SetFuzzyValue(tolerance::kMinDimension);
  op->SetNonDestructive(Standard_True);  // lane fuzz1: the faces beside a new one stay as they were
  op->Build();
  if (!op->IsDone() || op->HasErrors()) return {};
  return op->Shape();
}

}  // namespace

Result<Modeler::Divided> Modeler::splitAcross(const std::vector<gp_Pnt>& worldPoints) {
  constexpr double tol = tolerance::kMinDimension;
  Divided out;
  if (worldPoints.size() < 2) return out;
  history_.beginGroup("Split Face");
  // The whole line on one face, from edge to edge: as before.
  if (splitWithLine(worldPoints)) {
    out.faces = 1;
    history_.endGroup();
    return out;
  }
  std::vector<gp_Pnt> rest;
  auto flushRest = [&] {
    if (rest.size() >= 2) out.rest.push_back(rest);
    rest.clear();
  };
  auto keep = [&](const gp_Pnt& p, const gp_Pnt& q) {
    if (p.Distance(q) < tol) return;
    if (rest.empty() || rest.back().Distance(p) > 1e-6) {
      flushRest();
      rest.push_back(p);
    }
    rest.push_back(q);
  };
  for (std::size_t k = 1; k < worldPoints.size(); ++k) {
    const gp_Pnt a = worldPoints[k - 1], b = worldPoints[k];
    const double length = a.Distance(b);
    if (length < tol) continue;
    const gp_Dir d(gp_Vec(a, b));
    const TopoDS_Edge segment = BRepBuilderAPI_MakeEdge(a, b).Edge();
    Bnd_Box reach;
    BRepBndLib::Add(segment, reach);
    reach.Enlarge(tol);
    // The parts of the segment running across a face of this group from
    // edge to edge, on the face's own plane (found first, then applied one
    // at a time: dividing changes the shapes).
    std::vector<std::pair<double, double>> portions;
    for (int pass = 0; pass < 2; ++pass) {
      for (const Object& o : document_.objects()) {
        if (o.parent != activeGroup_ || o.locked || o.shape.IsNull() || document_.worldBounds(o).IsOut(reach)) continue;
        const bool profile = o.kind() == ObjectKind::Face;
        if ((pass == 0) != profile || (!profile && o.kind() != ObjectKind::Solid)) continue;
        if (!document_.isVisible(o.id)) continue;
        const TopoDS_Shape shape = document_.worldShape(o);
        for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
          const TopoDS_Face face = TopoDS::Face(e.Current());
          gp_Pln plane;
          if (!geom::isPlanarFace(face, &plane) || plane.Distance(a) > tol || plane.Distance(b) > tol) continue;
          KeptArguments<BRepAlgoAPI_Common> common(segment, face);
          common.SetFuzzyValue(tol);
          common.Build();
          if (!common.IsDone() || common.HasErrors()) continue;
          for (TopExp_Explorer pe(common.Shape(), TopAbs_EDGE); pe.More(); pe.Next()) {
            const TopoDS_Edge piece = TopoDS::Edge(pe.Current());
            const gp_Pnt p0 = BRep_Tool::Pnt(TopExp::FirstVertex(piece)), p1 = BRep_Tool::Pnt(TopExp::LastVertex(piece));
            double t0 = gp_Vec(a, p0).Dot(gp_Vec(d)), t1 = gp_Vec(a, p1).Dot(gp_Vec(d));
            if (t0 > t1) std::swap(t0, t1);
            if (t1 - t0 < tol) continue;
            const gp_Pnt mid = a.Translated(gp_Vec(d) * (0.5 * (t0 + t1)));
            // Across the face (not along its edge), and from edge to edge
            // (a part stopping inside the face is not extended).
            if (geom::pointOnFaceBoundary(face, mid) || !geom::pointOnFaceBoundary(face, p0) ||
                !geom::pointOnFaceBoundary(face, p1)) {
              continue;
            }
            const bool known = std::any_of(portions.begin(), portions.end(), [&](const auto& q) {
              return std::abs(q.first - t0) < tol && std::abs(q.second - t1) < tol;
            });
            if (!known) portions.emplace_back(t0, t1);
          }
        }
      }
    }
    std::sort(portions.begin(), portions.end());
    std::vector<std::pair<double, double>> used, failed;
    auto at = [&](double t) { return a.Translated(gp_Vec(d) * t); };
    for (const auto& [t0, t1] : portions) {
      if (splitWithLine({at(t0), at(t1)})) {
        used.emplace_back(t0, t1);
        ++out.faces;
      } else {
        failed.emplace_back(t0, t1);
      }
    }
    // Parts that divide nothing alone, of one and the same face (on both
    // sides of a hole): together they do, as one line across the hole.
    auto faceAt = [&](const gp_Pnt& p) -> std::pair<ObjectId, TopoDS_Face> {
      for (const Object& o : document_.objects()) {
        if (o.parent != activeGroup_ || !document_.isVisible(o.id) || o.locked) continue;
        if (o.kind() != ObjectKind::Face && o.kind() != ObjectKind::Solid) continue;
        for (TopExp_Explorer e(document_.worldShape(o), TopAbs_FACE); e.More(); e.Next()) {
          const TopoDS_Face f = TopoDS::Face(e.Current());
          if (geom::pointOnFace(f, p) && !geom::pointOnFaceBoundary(f, p)) return {o.id, f};
        }
      }
      return {};
    };
    for (std::size_t i = 0; i + 1 < failed.size(); ++i) {
      const auto first = faceAt(at(0.5 * (failed[i].first + failed[i].second)));
      const auto second = faceAt(at(0.5 * (failed[i + 1].first + failed[i + 1].second)));
      if (first.first.empty() || first.first != second.first || !first.second.IsSame(second.second)) continue;
      if (splitWithLine({at(failed[i].first), at(failed[i + 1].second)})) {
        used.emplace_back(failed[i].first, failed[i].second);
        used.emplace_back(failed[i + 1].first, failed[i + 1].second);
        ++out.faces;
        ++i;
      }
    }
    if (used.empty()) {
      keep(a, b);
      continue;
    }
    for (const auto& [s0, s1] : uncovered(length, used, tol)) {
      keep(a.Translated(gp_Vec(d) * s0), a.Translated(gp_Vec(d) * s1));
    }
  }
  flushRest();
  // Nothing divided: nothing was done either. (abortGroup would take back
  // the caller's whole step, this group being inside it.)
  history_.endGroup();
  if (out.faces == 0) out.rest = {worldPoints};
  return out;
}

Result<bool> Modeler::splitWithCurve(const ObjectId& curveId) {
  const auto* object=document_.find(curveId);
  if(!object)return Result<bool>::failure("Object not found");
  if(object->kind()!=ObjectKind::Curve)return false;
  history_.beginGroup("Split Face");
  std::vector<ObjectId> now{curveId};
  const auto status=divideWithCurve(curveId,now);
  if(!status){history_.abortGroup();return Result<bool>::failure(status.message());}
  history_.endGroup();
  return now!=std::vector<ObjectId>{curveId};
}

namespace {

// Curved faces painted on their own and divided from `before` to `after`:
// every part carries the paint on (the mark of a curved face is one point
// on it, which may now be on the dividing line or in one part only).
void paintTheParts(std::vector<FaceMaterial>& faceMaterials, const TopoDS_Shape& before, const TopoDS_Shape& after) {
  std::vector<FaceMaterial> out;
  for (const FaceMaterial& fm : faceMaterials) {
    const auto old = fm.surface && !fm.plane ? fm.surface->resolve(before) : Result<TopoDS_Face>::failure("");
    if (!old) {
      out.push_back(fm);
      continue;
    }
    std::size_t parts = 0;
    for (TopExp_Explorer e(after, TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face part = TopoDS::Face(e.Current());
      const auto inside = geom::SurfaceRef::fromFace(part);
      if (!inside || !geom::sameSurface(part, *old) ||
          BRepClass_FaceClassifier(*old, inside->point, 1e-6).State() != TopAbs_IN) continue;
      if (auto again = FaceMaterial::of(part, fm.material)) {
        out.push_back(std::move(*again));
        ++parts;
      }
    }
    if (parts == 0) out.push_back(fm);
  }
  faceMaterials = std::move(out);
}

}  // namespace

Status Modeler::divideWithCurve(const ObjectId& curveId, std::vector<ObjectId>& now) {
  const auto* found=document_.find(curveId);
  if(!found)return Status::success();
  const Object curveObject=*found;
  if(curveObject.locked || !document_.isVisible(curveId) || curveObject.parent!=activeGroup_)return Status::success();
  const auto world=document_.worldShape(curveObject);
  const auto edges=chainOf(world);
  // Arc and interpolated-curve tools create one exact edge. Drawing layers
  // and arbitrary multi-edge imports are not treated as one sketch stroke.
  // A straight line divides flat faces elsewhere (splitAcross); here only
  // the curved ones it lies on.
  if(edges.size()!=1)return Status::success();
  const bool straight=BRepAdaptor_Curve(edges.front()).GetType()==GeomAbs_Line;
  const auto edge=edges.front();BRepAdaptor_Curve original(edge);
  const double first=original.FirstParameter(),last=original.LastParameter();
  Bnd_Box reach;BRepBndLib::Add(world,reach);reach.Enlarge(tolerance::kMinDimension);
  std::vector<ObjectId> targets;
  for(const auto& o:document_.objects()) {
    if(o.id==curveId || o.parent!=curveObject.parent || o.locked || !document_.isVisible(o.id) ||
       (o.kind()!=ObjectKind::Face && o.kind()!=ObjectKind::Solid && o.kind()!=ObjectKind::Shell) ||
       document_.worldBounds(o).IsOut(reach))continue;
    targets.push_back(o.id);
  }
  std::vector<std::pair<double,double>> used;
  for(const auto& id:targets) {
    // Revisit a solid after each split: the cutter may cross several of its
    // existing coplanar regions. Previously inserted edges divide nothing.
    // (Open shells: only their curved faces, below.)
    const bool flat=!straight && document_.find(id)->kind()!=ObjectKind::Shell;
    for(int pass=0;flat && pass<256;++pass) {
      const auto* current=document_.find(id);if(!current)break;
      const Object candidate=*current;
      const auto toLocal=document_.worldTransform(candidate).Inverted();
      const auto localCurve=world.Moved(TopLoc_Location(toLocal));
      bool divided=false;
      for(TopExp_Explorer e(candidate.shape,TopAbs_FACE);e.More();e.Next()) {
        const auto face=TopoDS::Face(e.Current());
        if(!geom::isPlanarFace(face))continue;
        Bnd_Box bounds;BRepBndLib::Add(face.Moved(TopLoc_Location(document_.worldTransform(candidate))),bounds);
        if(bounds.IsOut(reach))continue;
        auto result=geom::splitFaceWithCurve(candidate.shape,face,localCurve);
        if(!result)continue;
        // Common preserves the source curve's parameterization. Consume only
        // edge-to-edge or closed portions that were offered to the splitter.
        BRepAlgoAPI_Common common;TopTools_ListOfShape arguments,tools;arguments.Append(localCurve);tools.Append(face);
        common.SetArguments(arguments);common.SetTools(tools);common.SetNonDestructive(Standard_True);common.Build();
        std::vector<std::pair<double,double>> portions;
        if(common.IsDone() && !common.HasErrors())for(TopExp_Explorer pe(common.Shape(),TopAbs_EDGE);pe.More();pe.Next()) {
          BRepAdaptor_Curve c(TopoDS::Edge(pe.Current()));
          const auto a=c.Value(c.FirstParameter()),b=c.Value(c.LastParameter());
          if(geom::pointOnFaceBoundary(face,c.Value((c.FirstParameter()+c.LastParameter())/2)))continue;
          if(a.Distance(b)>1e-6 && (!geom::pointOnFaceBoundary(face,a)||!geom::pointOnFaceBoundary(face,b)))continue;
          portions.emplace_back(c.FirstParameter()-first,c.LastParameter()-first);
        }
        if(portions.empty())continue;
        Recipe cutter;cutter.base=ImportedShape{BRepBuilderAPI_Copy(localCurve).Shape(),"Planar split curve"};
        BooleanOperand operand{std::make_shared<const Recipe>(cutter),gp_Trsf(),curveObject.name};
        if(candidate.shape.ShapeType()==TopAbs_FACE) {
          auto parts=geom::splitPlanarFaceWithCurve(face,localCurve);
          if(!parts)return parts.status();
          std::string material=candidate.material;
          for(const auto& entry:resolveFaceMaterials(candidate).faces)if(entry.first==1)material=entry.second;
          std::size_t n=0;
          for(const auto& part:*parts) {
            auto inside=geom::SurfaceRef::fromFace(part);if(!inside)return inside.status();
            Object o=candidate;o.recipe=Recipe{};
            o.recipe.base=FacePart{{{std::make_shared<const Recipe>(candidate.recipe),gp_Trsf(),candidate.name},operand},{},inside->point};
            o.material=material;o.faceMaterials.clear();o.hiddenEdges.clear();
            if(n++==0){if(auto status=commitModified(std::move(o),"Split Face");!status)return status;}
            else{o.id=generateObjectId();o.name=uniqueName(candidate.name);auto added=addObject(std::move(o),"Split Face");if(!added)return added.status();}
          }
        } else {
          auto ref=geom::FaceRef::identify(face);if(!ref)return ref.status();
          Object o=candidate;o.recipe.modifiers.push_back(SplitOp{*ref,{},operand});
          if(auto status=commitModified(std::move(o),"Split Face");!status)return status;
        }
        used.insert(used.end(),portions.begin(),portions.end());
        divided=true;break;
      }
      if(!divided || candidate.shape.ShapeType()==TopAbs_FACE)break;
      if(pass==255)return Status::failure("Too many face regions for one curved stroke");
    }
    // Cylinders and cones: the parts of the stroke lying exactly on them,
    // drawn into all of them in one step (never projected, no chords).
    const auto* current=document_.find(id);
    if(!current || current->shape.ShapeType()==TopAbs_FACE)continue;
    const Object candidate=*current;
    const gp_Trsf toWorld=document_.worldTransform(candidate);
    const auto localCurve=world.Moved(TopLoc_Location(toWorld.Inverted()));
    BRep_Builder builder;TopoDS_Compound pieces;builder.MakeCompound(pieces);
    std::vector<std::pair<double,double>> portions;
    for(TopExp_Explorer e(candidate.shape,TopAbs_FACE);e.More();e.Next()) {
      const auto face=TopoDS::Face(e.Current());
      if(!geom::isCylinderOrCone(face))continue;
      Bnd_Box bounds;BRepBndLib::Add(face.Moved(TopLoc_Location(toWorld)),bounds);
      if(bounds.IsOut(reach))continue;
      for(const auto& piece:geom::curvePortionsAcross(face,localCurve)) {
        BRepAdaptor_Curve c(piece);
        portions.emplace_back(c.FirstParameter()-first,c.LastParameter()-first);
      }
    }
    if(portions.empty())continue;
    // Parts on faces side by side drawn as one edge (one line across a
    // divided cylinder is one tool for the splitter, not one per face).
    std::sort(portions.begin(),portions.end());
    std::vector<std::pair<double,double>> runs;
    for(const auto& p:portions) {
      if(!runs.empty() && p.first<=runs.back().second+1e-9)runs.back().second=std::max(runs.back().second,p.second);
      else runs.push_back(p);
    }
    const auto localEdge=TopoDS::Edge(edge.Moved(TopLoc_Location(toWorld.Inverted())));
    for(const auto& run:runs) {
      const auto piece=subEdge(localEdge,first+run.first,first+run.second);
      if(!piece.IsNull())builder.Add(pieces,piece);
    }
    const TopoDS_Shape copy=BRepBuilderAPI_Copy(pieces).Shape();
    std::vector<TopoDS_Edge> drawnEdges;
    for(TopExp_Explorer e(copy,TopAbs_EDGE);e.More();e.Next())drawnEdges.push_back(TopoDS::Edge(e.Current()));
    // Drawn into the current shape: the same as regenerating the recipe with
    // the step added, without going through every earlier step again.
    auto next=geom::imprintEdges(candidate.shape,drawnEdges);
    if(!next)return next.status();
    if(faceCount(*next)<=faceCount(candidate.shape))continue;  // it divided nothing
    Recipe drawn;drawn.base=ImportedShape{copy,"Curved face division"};
    Object o=candidate;
    o.recipe.modifiers.push_back(ImprintOp{BooleanOperand{std::make_shared<const Recipe>(drawn),gp_Trsf(),curveObject.name}});
    o.shape=*next;
    paintTheParts(o.faceMaterials,candidate.shape,o.shape);
    history_.execute(Command{"Split Face",{ObjectDelta{o.id,candidate,o,document_.indexOf(o.id)}},{}});
    used.insert(used.end(),portions.begin(),portions.end());
  }
  if(used.empty())return Status::success();
  if(auto status=remove({curveId});!status)return status;
  now.erase(std::remove(now.begin(),now.end(),curveId),now.end());
  for(const auto& interval:uncovered(last-first,used,1e-9)) {
    if(straight) {
      // What is left of a straight line stays a line (faces close on it).
      auto id=createPolyline({original.Value(first+interval.first),original.Value(first+interval.second)});
      if(!id)return id.status();
      Object o=*document_.find(*id);o.layer=curveObject.layer;o.material=curveObject.material;o.color=curveObject.color;
      o.attributes=curveObject.attributes;
      if(auto status=commitModified(std::move(o),"Split Face");!status)return status;
      now.push_back(*id);continue;
    }
    auto piece=subEdge(edge,first+interval.first,first+interval.second);if(piece.IsNull())continue;
    Object o=curveObject;o.id=generateObjectId();o.name=uniqueName(curveObject.name);o.recipe=Recipe{};
    o.recipe.base=ImportedShape{piece.Moved(TopLoc_Location(document_.worldTransform(curveObject).Inverted())),"Unused curve portion"};
    auto added=addObject(std::move(o),"Split Face");if(!added)return added.status();now.push_back(*added);
  }
  return Status::success();
}

Status Modeler::divideWithLine(const ObjectId& lineId, std::vector<ObjectId>& now) {
  const Object* found = document_.find(lineId);
  if (!found) return Status::success();
  const Object line = *found;
  const std::vector<gp_Pnt> points = worldPolyline(document_, line);
  if (points.size() < 2) return divideWithCurve(lineId,now);
  auto divided = splitAcross(points);
  if (!divided) return divided.status();
  if (divided->faces == 0) return divideWithCurve(lineId, now);  // perhaps along a cylinder
  if (const Status s = remove({lineId}); !s) return s;
  now.erase(std::remove(now.begin(), now.end(), lineId), now.end());
  for (const std::vector<gp_Pnt>& part : divided->rest) {
    auto id = createPolyline(part);
    if (!id) return id.status();
    Object o = *document_.find(*id);
    o.layer = line.layer;
    o.material = line.material;
    o.color = line.color;
    o.attributes = line.attributes;
    if (const Status s = commitModified(std::move(o), "Split Face"); !s) return s;
    now.push_back(*id);
  }
  return Status::success();
}

std::vector<ObjectId> Modeler::settledIds(const std::vector<ObjectId>& ids, const Settled& settled) {
  std::vector<ObjectId> out;
  auto add = [&](const ObjectId& id) {
    if (std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
  };
  for (const ObjectId& id : ids) {
    const auto it = settled.became.find(id);
    if (it == settled.became.end()) {
      add(id);
    } else {
      for (const ObjectId& now : it->second) add(now);
    }
  }
  return out;
}

Status Modeler::closeIntoSolid(const ObjectId& id, Settled& out) {
  const Object* start = document_.find(id);
  if (!start || start->locked || !document_.isVisible(id)) return Status::success();
  if (start->kind() != ObjectKind::Face && start->kind() != ObjectKind::Shell) return Status::success();
  const ObjectId parent = start->parent;
  // Faces and open shells of the same group. Their edges (ends and middle)
  // are read only for pieces reached so far and the ones whose box touches
  // them, so drawing on a large floor does not read the whole floor.
  struct Piece {
    const Object* object;
    Bnd_Box box;
    bool read = false;
    std::vector<std::array<gp_Pnt, 3>> edges;
    std::vector<std::optional<gp_Pln>> planes;  // of the face along each edge
  };
  constexpr double tol = geom::kSewTolerance;
  std::vector<Piece> pieces;
  for (const Object& o : document_.objects()) {
    if (o.parent != parent || o.locked || !document_.isVisible(o.id) || o.shape.IsNull()) continue;
    if (o.kind() != ObjectKind::Face && o.kind() != ObjectKind::Shell) continue;
    Piece piece{&o, document_.worldBounds(o), false, {}, {}};
    piece.box.Enlarge(tol);
    pieces.push_back(std::move(piece));
  }
  // Edges by their middle on a grid.
  struct EdgeAt {
    std::size_t piece;
    std::size_t edge;
  };
  constexpr double cell = 1.0;  // mm
  using Key = std::array<long long, 3>;
  auto keyOf = [&](const gp_Pnt& p) {
    return Key{std::llround(std::floor(p.X() / cell)), std::llround(std::floor(p.Y() / cell)),
               std::llround(std::floor(p.Z() / cell))};
  };
  std::map<Key, std::vector<EdgeAt>> grid;
  auto read = [&](std::size_t i) {
    Piece& piece = pieces[i];
    if (piece.read) return;
    piece.read = true;
    // Its free edges (an open shell's edges between two of its own faces
    // are joined already).
    TopTools_IndexedDataMapOfShapeListOfShape edges;
    TopExp::MapShapesAndAncestors(document_.worldShape(*piece.object), TopAbs_EDGE, TopAbs_FACE, edges);
    for (int k = 1; k <= edges.Extent(); ++k) {
      const TopoDS_Edge e = TopoDS::Edge(edges.FindKey(k));
      if (BRep_Tool::Degenerated(e) || edges(k).Extent() > 1) continue;
      BRepAdaptor_Curve c(e);
      piece.edges.push_back({c.Value(c.FirstParameter()), c.Value(0.5 * (c.FirstParameter() + c.LastParameter())),
                             c.Value(c.LastParameter())});
      gp_Pln plane;
      piece.planes.push_back(geom::isPlanarFace(TopoDS::Face(edges(k).First()), &plane) ? std::optional(plane)
                                                                                          : std::nullopt);
      grid[keyOf(piece.edges.back()[1])].push_back({i, piece.edges.size() - 1});
    }
  };
  // Before looking for a piece's partners: everything that could touch it.
  auto readAround = [&](std::size_t i) {
    read(i);
    for (std::size_t k = 0; k < pieces.size(); ++k) {
      if (!pieces[k].read && !pieces[k].box.IsOut(pieces[i].box)) read(k);
    }
  };
  auto same = [&](const std::array<gp_Pnt, 3>& x, const std::array<gp_Pnt, 3>& y) {
    if (x[1].Distance(y[1]) > tol) return false;
    return (x[0].Distance(y[0]) < tol && x[2].Distance(y[2]) < tol) ||
           (x[0].Distance(y[2]) < tol && x[2].Distance(y[0]) < tol);
  };
  // Two faces meeting at an edge on one plane (side by side, not at an
  // angle): not joined while open (SketchUp joins them too; later stage).
  auto flat = [&](const std::optional<gp_Pln>& a, const std::optional<gp_Pln>& b) {
    return a && b && a->Axis().Direction().IsParallel(b->Axis().Direction(), 1e-9) &&
           a->Distance(b->Location()) < tol;
  };
  // The other pieces sharing this edge (only at an angle: `angled`).
  auto partners = [&](std::size_t piece, std::size_t edge, bool angled) {
    std::vector<std::size_t> out;
    const auto& x = pieces[piece].edges[edge];
    const Key k = keyOf(x[1]);
    for (long long dx = -1; dx <= 1; ++dx) {
      for (long long dy = -1; dy <= 1; ++dy) {
        for (long long dz = -1; dz <= 1; ++dz) {
          const auto it = grid.find(Key{k[0] + dx, k[1] + dy, k[2] + dz});
          if (it == grid.end()) continue;
          for (const EdgeAt& at : it->second) {
            if (at.piece == piece || !same(x, pieces[at.piece].edges[at.edge])) continue;
            if (angled && flat(pieces[piece].planes[edge], pieces[at.piece].planes[at.edge])) continue;
            out.push_back(at.piece);
          }
        }
      }
    }
    return out;
  };
  // Everything joined to the start, edge by edge. With `open`: stops at the
  // first edge nobody shares (then no volume is closed).
  auto reach = [&](bool angled, bool* open) {
    std::vector<std::size_t> joined;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
      if (pieces[i].object->id == id) joined.push_back(i);
    }
    for (std::size_t k = 0; k < joined.size(); ++k) {
      const std::size_t piece = joined[k];
      readAround(piece);
      for (std::size_t e = 0; e < pieces[piece].edges.size(); ++e) {
        const auto others = partners(piece, e, angled);
        if (others.empty() && open) {
          *open = true;
          return joined;
        }
        for (std::size_t other : others) {
          if (std::find(joined.begin(), joined.end(), other) == joined.end()) joined.push_back(other);
        }
      }
    }
    std::sort(joined.begin(), joined.end());  // in the order they were drawn
    return joined;
  };
  const gp_Trsf toParent =
      parent.empty() ? gp_Trsf() : document_.worldTransform(*document_.find(parent)).Inverted();
  auto placedOf = [&](const std::vector<std::size_t>& joined) {
    std::vector<TopoDS_Shape> placed;
    for (std::size_t i : joined) {
      placed.push_back(pieces[i].object->shape.Moved(TopLoc_Location(toParent * document_.worldTransform(*pieces[i].object))));
    }
    return placed;
  };
  // Closing a volume (every edge shared - else no need to try): a solid.
  // Otherwise the faces meeting at an angle share their edges as one open
  // shape (a box being drawn side by side), never a face twice or a fin.
  // The joined object as its recipe makes it (the faces sewn once: what
  // closes a volume is told from this result, not from a trial sewing
  // done twice).
  auto build = [&](const std::vector<std::size_t>& joined, Object& result,
                   std::vector<std::pair<const Object*, gp_Trsf>>& inputs) {
    SewnFeature feature;
    inputs.clear();
    for (std::size_t i : joined) {
      const Object* o = pieces[i].object;
      const gp_Trsf at = toParent * document_.worldTransform(*o);
      inputs.emplace_back(o, at);
      // Faces joined before: their own faces again (one sewing, not nested).
      const auto* sewn = std::get_if<SewnFeature>(&o->recipe.base);
      if (sewn && o->recipe.modifiers.empty()) {
        for (const BooleanOperand& f : sewn->faces) feature.faces.push_back(BooleanOperand{f.recipe, at * f.placement, f.name});
        continue;
      }
      feature.faces.push_back(BooleanOperand{std::make_shared<const Recipe>(o->recipe), at, o->name});
    }
    result = Object();
    result.id = generateObjectId();
    result.parent = parent;
    const Object& first = *pieces[joined.front()].object;
    result.layer = first.layer;
    result.color = first.color;
    result.attributes = first.attributes;
    result.recipe.base = std::move(feature);
    return rebuild(result, document_.regenContext()).ok();
  };
  Object result;
  std::vector<std::pair<const Object*, gp_Trsf>> inputs;
  bool built = false;
  bool open = false;
  std::vector<std::size_t> joined = reach(false, &open);
  if (!open && joined.size() >= 2) {
    built = build(joined, result, inputs);
    if (built && result.kind() != ObjectKind::Solid) {
      // Did not close after all: the faces meeting at an angle instead,
      // the same result when they are the same faces.
      if (reach(true, nullptr) != joined) built = false;
    }
  }
  if (!built) {
    joined = reach(true, nullptr);
    if (joined.size() < 2) return Status::success();
    if (!build(joined, result, inputs)) return Status::success();
  }
  result.name = uniqueName(result.kind() == ObjectKind::Solid ? "Solid" : "Surface");
  carryMaterials(result, inputs, true);
  ChangeSet changes(document_);
  for (std::size_t i : joined) {
    const ObjectId gone = pieces[i].object->id;
    changes.erase(gone);
    // What became this piece earlier in the settling became the solid too.
    for (auto& [was, now] : out.became) {
      for (ObjectId& n : now) {
        if (n == gone) n = result.id;
      }
      now.erase(std::unique(now.begin(), now.end()), now.end());
    }
    out.became[gone] = {result.id};
  }
  changes.add(result);
  history_.execute(changes.build(result.kind() == ObjectKind::Solid ? "Close Into Solid" : "Join Faces"));
  return Status::success();
}

namespace {
// An imported drawing layer is an assembly of independent curves, not a
// single sketch chain. Moving it must preserve its contents and identity.
bool importedCurveBatch(const Object& object) {
  return std::holds_alternative<ImportedShape>(object.recipe.base) &&
         !object.shape.IsNull() && object.shape.ShapeType() == TopAbs_COMPOUND &&
         object.kind() == ObjectKind::Curve;
}
}

Result<Modeler::Settled> Modeler::settleOverlaps(const std::vector<ObjectId>& ids) {
  using R = Result<Settled>;
  Settled out;
  if (settling_) return out;
  settling_ = true;
  struct Reset {
    bool& flag;
    ~Reset() { flag = false; }
  } reset{settling_};
  history_.beginGroup("Tidy");
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o || o->locked || !document_.isVisible(id) || importedCurveBatch(*o)) continue;
    const ObjectKind kind = o->kind();
    Status s = Status::success();
    if (kind == ObjectKind::Curve) s = settleLine(id, out);
    if (kind == ObjectKind::Face) s = settleFace(id, out);
    if (!s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  // Faces closing a volume with the ones already there: one solid.
  for (const ObjectId& id : settledIds(ids, out)) {
    if (const Status s = closeIntoSolid(id, out); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  history_.endGroup();
  return out;
}

Status Modeler::settleLine(const ObjectId& id, Settled& out) {
  constexpr double tol = tolerance::kMinDimension;
  const Object line = *document_.find(id);
  const TopoDS_Shape world = document_.worldShape(line);
  Bnd_Box reach;
  BRepBndLib::Add(world, reach);
  reach.Enlarge(10 * tol);
  // Edges already there nearby: lines, and faces' / solids' edges.
  std::vector<Segment> straight;
  std::vector<TopoDS_Edge> curved;
  std::vector<ObjectId> loose;
  for (const Object& o : document_.objects()) {
    if (o.id == id || o.parent != line.parent || o.shape.IsNull() || document_.worldBounds(o).IsOut(reach)) continue;
    const ObjectKind k = o.kind();
    if (k != ObjectKind::Curve && k != ObjectKind::Face && k != ObjectKind::Shell && k != ObjectKind::Solid) continue;
    if (!document_.isVisible(o.id)) continue;
    const TopoDS_Shape shape = document_.worldShape(o);
    collectEdges(shape, straight, curved);
    if (k == ObjectKind::Curve && !o.locked && !importedCurveBatch(o)) loose.push_back(o.id);
  }
  // The pieces of the line not lying on one of them.
  std::vector<TopoDS_Edge> kept;
  bool trimmed = false;
  for (const TopoDS_Edge& e : chainOf(world)) {
    const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(e, true));
    const gp_Pnt b = BRep_Tool::Pnt(TopExp::LastVertex(e, true));
    if (BRepAdaptor_Curve(e).GetType() != GeomAbs_Line) {
      if (std::any_of(curved.begin(), curved.end(), [&](const TopoDS_Edge& c) { return sameCurvedEdge(e, c, tol); })) {
        trimmed = true;
      } else {
        kept.push_back(e);
      }
      continue;
    }
    const double length = a.Distance(b);
    if (length < tol) continue;
    const gp_Dir d(gp_Vec(a, b));
    const gp_Lin axis(a, d);
    std::vector<std::pair<double, double>> covers;
    for (const Segment& s : straight) {
      if (axis.Distance(s.a) > tol || axis.Distance(s.b) > tol) continue;
      const double t0 = gp_Vec(a, s.a).Dot(gp_Vec(d)), t1 = gp_Vec(a, s.b).Dot(gp_Vec(d));
      const double lo = std::max(0.0, std::min(t0, t1)), hi = std::min(length, std::max(t0, t1));
      if (hi - lo > tol) covers.emplace_back(lo, hi);
    }
    if (covers.empty()) {
      kept.push_back(e);
      continue;
    }
    trimmed = true;
    for (const auto& [t0, t1] : uncovered(length, covers, tol)) {
      kept.push_back(BRepBuilderAPI_MakeEdge(a.Translated(gp_Vec(d) * t0), a.Translated(gp_Vec(d) * t1)).Edge());
    }
  }
  std::vector<ObjectId> now{id};
  if (trimmed) {
    if (const Status s = remove({id}); !s) return s;
    now.clear();
    for (const auto& run : chainRuns(kept)) {
      if (const Status s = recreateCurves(*this, run, now); !s) return s;
    }
    for (const ObjectId& n : now) {
      Object o = *document_.find(n);
      o.layer = line.layer;
      o.material = line.material;
      o.color = line.color;
      o.attributes = line.attributes;
      if (const Status s = commitModified(std::move(o), "Tidy"); !s) return s;
    }
    out.became[id] = now;
    ++out.linesTrimmed;
  }
  // Running across faces of this group from edge to edge: they are divided
  // there (as drawing it across them does), whatever made the line (drawn,
  // copied, moved, pasted); only the parts not used stay a line.
  {
    const std::vector<ObjectId> before = now;
    for (const ObjectId& n : before) {
      if (const Status s = divideWithLine(n, now); !s) return s;
    }
    if (now != before) out.became[id] = now;
  }
  // Where the line ends on another loose line, that one gets a vertex.
  std::vector<gp_Pnt> ends;
  for (const ObjectId& n : now) {
    TopTools_IndexedMapOfShape vertices;
    TopExp::MapShapes(document_.worldShape(*document_.find(n)), TopAbs_VERTEX, vertices);
    for (int i = 1; i <= vertices.Extent(); ++i) ends.push_back(BRep_Tool::Pnt(TopoDS::Vertex(vertices(i))));
  }
  for (const ObjectId& other : loose) {
    const Object* o = document_.find(other);
    if (!o) continue;
    const Object before = *o;
    std::vector<TopoDS_Edge> pieces;
    bool split = false;
    for (const TopoDS_Edge& e : chainOf(document_.worldShape(before))) {
      const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(e, true));
      const gp_Pnt b = BRep_Tool::Pnt(TopExp::LastVertex(e, true));
      if (BRepAdaptor_Curve(e).GetType() != GeomAbs_Line || a.Distance(b) < tol) {
        pieces.push_back(e);
        continue;
      }
      const double length = a.Distance(b);
      const gp_Dir d(gp_Vec(a, b));
      const gp_Lin axis(a, d);
      std::vector<double> cuts;
      for (const gp_Pnt& p : ends) {
        const double t = gp_Vec(a, p).Dot(gp_Vec(d));
        if (t > tol && t < length - tol && axis.Distance(p) < tol) cuts.push_back(t);
      }
      if (cuts.empty()) {
        pieces.push_back(e);
        continue;
      }
      split = true;
      std::sort(cuts.begin(), cuts.end());
      double from = 0.0;
      cuts.push_back(length);
      for (double t : cuts) {
        if (t - from > tol) {
          pieces.push_back(
              BRepBuilderAPI_MakeEdge(a.Translated(gp_Vec(d) * from), a.Translated(gp_Vec(d) * t)).Edge());
        }
        from = t;
      }
    }
    if (!split) continue;
    if (const Status s = remove({other}); !s) return s;
    std::vector<ObjectId> made;
    for (const auto& run : chainRuns(pieces)) {
      // Each piece a line of its own: the vertex is where they meet.
      for (const TopoDS_Edge& e : run) {
        if (const Status s = recreateCurves(*this, {e}, made); !s) return s;
      }
    }
    for (const ObjectId& n : made) {
      Object m = *document_.find(n);
      m.layer = before.layer;
      m.material = before.material;
      m.color = before.color;
      m.attributes = before.attributes;
      if (const Status s = commitModified(std::move(m), "Tidy"); !s) return s;
    }
    ++out.linesSplit;
  }
  return Status::success();
}

Result<std::vector<ObjectId>> Modeler::replaceByFaces(const Object& base, const std::vector<TopoDS_Face>& worldFaces) {
  using R = Result<std::vector<ObjectId>>;
  std::vector<ObjectId> ids;
  const gp_Trsf toLocal = document_.worldTransform(base).Inverted();
  // A face painted on its own is the whole object here: its material goes
  // onto each region.
  std::string material = base.material;
  for (const auto& [index, id] : resolveFaceMaterials(base).faces) {
    if (index == 1) material = id;
  }
  for (std::size_t i = 0; i < worldFaces.size(); ++i) {
    Object o = base;
    o.recipe = Recipe{};
    o.recipe.base = ImportedShape{worldFaces[i].Moved(TopLoc_Location(toLocal)), "Region of " + base.name};
    o.material = material;
    o.faceMaterials.clear();
    o.hiddenEdges.clear();
    if (i == 0) {
      if (const Status s = commitModified(o, "Tidy"); !s) return R::failure(s.message());
      ids.push_back(o.id);
    } else {
      o.id = generateObjectId();
      o.name = uniqueName(base.name);
      auto added = addObject(std::move(o), "Tidy");
      if (!added) return R::failure(added.error());
      ids.push_back(*added);
    }
  }
  return ids;
}

Status Modeler::settleFace(const ObjectId& id, Settled& out) {
  constexpr double tol = tolerance::kMinDimension;
  const Object fresh = *document_.find(id);
  gp_Pln plane;
  const TopoDS_Face face = lonePlanarFace(document_.worldShape(fresh), &plane);
  if (face.IsNull()) return Status::success();
  const auto normal = geom::planarFaceNormal(face);
  if (!normal) return Status::success();
  const double minArea = tol * tol;
  Bnd_Box reach;
  BRepBndLib::Add(face, reach);
  reach.Enlarge(tol);
  // Faces already there on the same plane (either side), nearby.
  std::vector<ObjectId> others;
  for (const Object& o : document_.objects()) {
    if (o.id == id || o.parent != fresh.parent || o.kind() != ObjectKind::Face || !document_.isVisible(o.id) ||
        document_.worldBounds(o).IsOut(reach)) {
      continue;
    }
    gp_Pln on;
    const TopoDS_Face f = lonePlanarFace(document_.worldShape(o), &on);
    if (f.IsNull() || !on.Axis().Direction().IsParallel(plane.Axis().Direction(), 1e-9) ||
        plane.Distance(on.Location()) > tol) {
      continue;
    }
    others.push_back(o.id);
  }
  std::vector<TopoDS_Face> parts{face};
  std::vector<ObjectId> takenBy;
  bool overlapped = false;
  for (const ObjectId& otherId : others) {
    const Object* other = document_.find(otherId);
    if (!other) continue;
    const Object existing = *other;
    const TopoDS_Face there = lonePlanarFace(document_.worldShape(existing), nullptr);
    if (there.IsNull()) continue;
    if (geom::area(faceBoolean(true, face, there)) < minArea) continue;  // touching at most
    overlapped = true;
    // The new face loses what is already there.
    std::vector<TopoDS_Face> rest;
    for (const TopoDS_Face& p : parts) {
      if (geom::area(faceBoolean(true, p, there)) < minArea) {
        rest.push_back(p);
        continue;
      }
      for (const TopoDS_Face& r : regionsOf(faceBoolean(false, p, there), *normal, minArea)) rest.push_back(r);
    }
    parts = rest;
    // The face there is divided along the new outline (keeping its side);
    // its regions under the new face are what the new face became.
    const auto thereNormal = geom::planarFaceNormal(there);
    std::vector<TopoDS_Face> regions;
    if (!existing.locked && thereNormal) regions = regionsOf(faceBoolean(false, there, face), *thereNormal, minArea);
    if (regions.empty()) {  // all of it under the new one (or locked): stays whole
      takenBy.push_back(otherId);
      continue;
    }
    const std::size_t outside = regions.size();
    for (const TopoDS_Face& r : regionsOf(faceBoolean(true, there, face), *thereNormal, minArea)) regions.push_back(r);
    auto replaced = replaceByFaces(existing, regions);
    if (!replaced) return replaced.status();
    takenBy.insert(takenBy.end(), replaced->begin() + static_cast<std::ptrdiff_t>(outside), replaced->end());
    ++out.facesDivided;
  }
  if (!overlapped) return divideWithLinesOn(fresh.parent, face, plane);
  if (parts.empty()) {
    if (const Status s = remove({id}); !s) return s;
    out.became[id] = takenBy;  // what was there takes its place
    return Status::success();
  }
  auto replaced = replaceByFaces(fresh, parts);
  if (!replaced) return replaced.status();
  out.became[id] = *replaced;
  ++out.facesDivided;
  return divideWithLinesOn(fresh.parent, face, plane);
}

Status Modeler::divideWithLinesOn(const ObjectId& parent, const TopoDS_Face& face, const gp_Pln& plane) {
  // Lines drawn first, the face after: loose lines lying on it across it
  // divide it the same way.
  constexpr double tol = tolerance::kMinDimension;
  Bnd_Box reach;
  BRepBndLib::Add(face, reach);
  reach.Enlarge(tol);
  std::vector<ObjectId> lines;
  for (const Object& o : document_.objects()) {
    if (o.parent != parent || o.kind() != ObjectKind::Curve || o.locked || !document_.isVisible(o.id)) continue;
    const std::vector<gp_Pnt> points = worldPolyline(document_, o);
    if (points.size() < 2) continue;
    if (std::any_of(points.begin(), points.end(), [&](const gp_Pnt& p) { return plane.Distance(p) > tol; })) continue;
    Bnd_Box box;
    for (const gp_Pnt& p : points) box.Add(p);
    if (!box.IsOut(reach)) lines.push_back(o.id);
  }
  for (const ObjectId& line : lines) {
    std::vector<ObjectId> now{line};
    if (const Status s = divideWithLine(line, now); !s) return s;
  }
  return Status::success();
}

namespace {
// Records a change of the persistent settings as one undo step (review A),
// or nothing if `edit` leaves them as they are.
void editSettings(Document& document, CommandStack& history, const std::string& name,
                  const std::function<void(PersistentSettings&)>& edit) {
  const PersistentSettings before = PersistentSettings::of(document.settings());
  PersistentSettings after = before;
  edit(after);
  if (after == before) return;
  history.execute(Command{name, {}, {}, {}, SettingsDelta{before, after}});
}
}  // namespace

Status Modeler::setWallCalculation(const std::string& inputs) {
  try {
    const auto normalized = construction::normalizeWallInputs(inputs);
    editSettings(document_, history_, "Wall Quantity Inputs",
                 [&](PersistentSettings& s) { s.wallCalculation = normalized; });
    return Status::success();
  } catch (const std::exception& e) {
    return Status::failure(e.what());
  }
}

Status Modeler::setSun(const geom::SunSettings& sun) {
  if (const char* error = geom::sunSettingsError(sun); *error) return Status::failure(error);
  editSettings(document_, history_, "Sun", [&](PersistentSettings& s) {
    s.sun = sun;
    if (s.siteNorth) s.sun.northAngle = s.siteNorth->angle;
  });
  return Status::success();
}

Status Modeler::setSiteNorth(const SiteNorth& north) {
  if (!std::isfinite(north.angle) || north.source.empty() || north.checkedOn.empty())
    return Status::failure("Site north needs a finite angle, source and confirmation date");
  editSettings(document_, history_, "Site North", [&](PersistentSettings& s) {
    s.siteNorth = north;
    s.siteNorth->angle = std::remainder(north.angle, 360.0);
    s.sun.northAngle = s.siteNorth->angle;
  });
  return Status::success();
}

Status Modeler::setSiteNorthFromPoints(const gp_Pnt& tail, const gp_Pnt& tip, const std::string& source,
                                       const std::string& checkedOn) {
  const double x = tip.X() - tail.X(), y = tip.Y() - tail.Y();
  if (!std::isfinite(x) || !std::isfinite(y) || std::hypot(x, y) <= tolerance::kMinDimension)
    return Status::failure("Choose two distinct points in plan");
  return setSiteNorth({std::atan2(x, y) * 180.0 / std::acos(-1.0), source, checkedOn});
}

namespace {
bool oneLine(const std::string& s, std::size_t max) { return s.size() <= max && s.find_first_of("\r\n") == std::string::npos; }
}  // namespace

Status Modeler::setEnergyRoute(const std::string& route, int region, const std::string& source) {
  const auto& site = document_.settings().siteBoundary;
  if (!site) return Status::failure("敷地境界を先に登録します（地域の区分は敷地に持たせます）");
  if (!route.empty() && route != "spec" && route != "performance" && route != "other")
    return Status::failure("適用ルートは spec / performance / other のどれかです");
  if (region < 0 || region > 8) return Status::failure("地域の区分は 1〜8 です（0：未入力）");
  if ((!route.empty() || region > 0) && source.empty()) return Status::failure("確認資料を入力します");
  if (!oneLine(source, 300)) return Status::failure("確認資料は1行、100 字までです");
  const Object* outline = document_.find(site->outline);
  if (!outline) return Status::failure("敷地境界の輪郭が見つかりません");
  if (outline->locked) return Status::failure("The object is locked");
  Object object = *outline;
  for (const char* key : {"energy_route", "energy_region", "energy_source"}) object.attributes.erase(key);
  if (!route.empty()) object.attributes["energy_route"] = route;
  if (region > 0) object.attributes["energy_region"] = std::to_string(region);
  if (!route.empty() || region > 0) object.attributes["energy_source"] = source;
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Energy Route"));
  return Status::success();
}

Status Modeler::setInsulation(const std::vector<ObjectId>& ids, const std::string& material, double thicknessMm,
                              double conductivity, double resistance, const std::string& placement, const std::string& source,
                              const std::string& position, const std::optional<std::string>& exposure) {
  if (ids.empty()) return Status::failure("Nothing selected");
  // Lane energyext: 外気に接する部分 / その他の部分, floors and foundation stems only.
  if (exposure) {
    if (!exposure->empty() && *exposure != "outside_air" && *exposure != "other")
      return Status::failure("外気に接するかは outside_air（外気に接する部分）か other（その他の部分）です");
    if (!exposure->empty())
      for (const ObjectId& id : ids)
        if (const Object* o = document_.find(id); o && attributeOf(*o, "kind") != "slab" && attributeOf(*o, "kind") != "foundation_stem")
          return Status::failure("外気に接する部分・その他の部分は、床と基礎の立上りに選びます（" + o->name + " はどちらでもありません）");
  }
  // docs/lanes/rooflayers.md (A3-4): where a ceiling's insulation lies.
  if (!position.empty() && position != "ceiling" && position != "beam_top")
    return Status::failure("天井の断熱の位置は ceiling（天井断熱）か beam_top（桁上断熱）です");
  if (!position.empty())
    for (const ObjectId& id : ids)
      if (const Object* o = document_.find(id); o && attributeOf(*o, "kind") != "ceiling")
        return Status::failure("断熱の位置（天井断熱・桁上断熱）は天井に選びます（" + o->name + " は天井ではありません）");
  if (position == "beam_top" && (placement == "fill" || placement == "inside"))
    return Status::failure("桁上断熱は、小屋梁・軒桁の室外側に入れる外張断熱です（告示266号 1(2)ロ(イ) 備考1）。入れ方は外張りにします");
  if (!oneLine(material, 180) || !oneLine(source, 300)) return Status::failure("断熱材の名前・資料は1行です");
  if (!material.empty()) {
    if (!(thicknessMm > 0 && thicknessMm <= 1000)) return Status::failure("断熱材の厚さは 0〜1000 mm です");
    if (!std::isfinite(conductivity) || conductivity < 0 || conductivity > 10) return Status::failure("熱伝導率は 0〜10 W/(m·K) です（0：未入力）");
    if (!std::isfinite(resistance) || resistance < 0 || resistance > 100) return Status::failure("熱抵抗は 0〜100 m²·K/W です（0：未入力）");
    if (!placement.empty() && placement != "fill" && placement != "outside" && placement != "inside")
      return Status::failure("入れ方は fill / outside / inside のどれかです");
    if (source.empty()) return Status::failure("断熱材の資料（カタログ・仕様書など）を入力します");
  }
  ChangeSet changes(document_);
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o) return Status::failure("Object not found");
    const auto kind = o->attributes.find("kind");
    if (kind == o->attributes.end() ||
        (kind->second != "wall" && kind->second != "slab" && kind->second != "roof" && kind->second != "ceiling" &&
         kind->second != "foundation_stem"))  // docs/236; docs/lanes/energy3.md: 基礎の立上り (基礎断熱)
      return Status::failure("断熱は壁・床・屋根・天井・基礎の立上りに入れます（" + o->name + " はどれでもありません）");
    if (o->locked) return Status::failure("The object is locked");
    Object object = *o;
    if (material.empty()) {
      object.attributes.erase("insulation");
    } else {
      nlohmann::json j{{"material", material}, {"thickness_mm", thicknessMm}, {"source", source}};
      if (conductivity > 0) j["conductivity"] = conductivity;
      if (resistance > 0) j["resistance"] = resistance;
      if (!placement.empty()) j["placement"] = placement;
      // A3-4: a ceiling keeps the position it had unless another is given; 桁上断熱 is 外張り.
      std::string where = position;
      if (where.empty() && attributeOf(*o, "kind") == "ceiling") {
        const nlohmann::json before = nlohmann::json::parse(attributeOf(*o, "insulation"), nullptr, false);
        if (before.is_object()) where = before.value("position", std::string());
      }
      if (!where.empty()) j["position"] = where;
      if (where == "beam_top") {
        if (placement == "fill" || placement == "inside")
          return Status::failure("桁上断熱は外張断熱です（告示266号 1(2)ロ(イ) 備考1）。入れ方は外張りにします");
        j["placement"] = "outside";
      }
      object.attributes["insulation"] = j.dump();
    }
    if (exposure) {  // lane energyext
      if (exposure->empty()) object.attributes.erase("insulation_exposure");
      else object.attributes["insulation_exposure"] = *exposure;
    }
    changes.modify(object);
  }
  history_.execute(changes.build("Insulation"));
  return Status::success();
}

Status Modeler::setInsulationExposure(const std::vector<ObjectId>& ids, const std::string& exposure) {
  if (ids.empty()) return Status::failure("Nothing selected");
  if (!exposure.empty() && exposure != "outside_air" && exposure != "other")
    return Status::failure("外気に接するかは outside_air（外気に接する部分）か other（その他の部分）です");
  ChangeSet changes(document_);
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o) return Status::failure("Object not found");
    if (attributeOf(*o, "kind") != "slab" && attributeOf(*o, "kind") != "foundation_stem")
      return Status::failure("外気に接する部分・その他の部分は、床と基礎の立上りに選びます（" + o->name + " はどちらでもありません）");
    if (o->locked) return Status::failure("The object is locked");
    Object object = *o;
    if (exposure.empty()) object.attributes.erase("insulation_exposure");
    else object.attributes["insulation_exposure"] = exposure;
    changes.modify(object);
  }
  history_.execute(changes.build("Insulation Exposure"));
  return Status::success();
}

Status Modeler::setSiteZone(const std::string& zone, const std::string& source) {
  const auto& site = document_.settings().siteBoundary;
  if (!site) return Status::failure("敷地境界を先に登録します");
  if (!zone.empty() && zone != "residential" && zone != "industrial" && zone != "commercial")
    return Status::failure("用途地域の区分は residential / industrial / commercial のどれかです");
  if (!zone.empty() && source.empty()) return Status::failure("用途地域の確認資料を入力します");
  if (source.size() > 300 || source.find_first_of("\r\n") != std::string::npos)
    return Status::failure("確認資料は1行、100 字までです");
  const Object* outline = document_.find(site->outline);
  if (!outline) return Status::failure("敷地境界の輪郭が見つかりません");
  if (outline->locked) return Status::failure("The object is locked");
  Object object = *outline;
  if (zone.empty()) {
    object.attributes.erase("use_zone");
    object.attributes.erase("use_zone_source");
  } else {
    object.attributes["use_zone"] = zone;
    object.attributes["use_zone_source"] = source;
  }
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Site Zone"));
  return Status::success();
}

Status Modeler::setSiteHeightConditions(const std::string& zone, const std::string& district, const std::string& source) {
  const auto& site = document_.settings().siteBoundary;
  if (!site) return Status::failure("敷地境界を先に登録します");
  const auto validChoice = [](const auto& choices, const std::string& code) {
    return code.empty() || std::any_of(choices.begin(), choices.end(), [&](const auto& choice) { return choice.first == code; });
  };
  if (!validChoice(heightZoneChoices(), zone) || !validChoice(heightDistrictChoices(), district))
    return Status::failure("用途地域と高度地区は決まった値から選びます");
  if (!oneLine(source, 300) ||
      ((!zone.empty() || !district.empty()) && source.find_first_not_of(" \t") == std::string::npos))
    return Status::failure("確認資料を1行、100 字までで入力します");
  const Object* outline = document_.find(site->outline);
  if (!outline) return Status::failure("敷地境界の輪郭が見つかりません");
  if (outline->locked) return Status::failure("The object is locked");
  const auto current = siteHeightConditions(document_);
  const std::string savedSource = zone.empty() && district.empty() ? std::string() : source;
  if (current.zone == zone && current.district == district && current.source == savedSource) return Status::success();
  Object object = *outline;
  if (zone.empty() && district.empty()) {
    object.attributes.erase("height_conditions");
  } else {
    object.attributes["height_conditions"] = nlohmann::json{{"zone", zone}, {"district", district}, {"source", savedSource}}.dump();
  }
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Site Height Conditions"));
  return Status::success();
}

namespace {
// Lane persona1b (G-08): a number field of the outline (its label ends in （%） or （m）): full-width digits and signs to
// ASCII, the unit written after it left out (「４００」「80%」「7.32m」 → 400, 80, 7.32); none when it is not a number.
std::optional<std::string> outlineNumber(const std::string& value) {
  std::string s;
  for (std::size_t i = 0; i < value.size();) {
    const unsigned char c = static_cast<unsigned char>(value[i]);
    if (c == 0xEF && i + 2 < value.size() && static_cast<unsigned char>(value[i + 1]) == 0xBC) {
      const unsigned char d = static_cast<unsigned char>(value[i + 2]);
      if (d >= 0x90 && d <= 0x99) s += static_cast<char>('0' + (d - 0x90));  // ０-９
      else if (d == 0x8E) s += '.';                                          // ．
      else if (d == 0x8D) s += '-';                                          // －
      else if (d == 0x85) s += '%';                                          // ％
      else if (d == 0x8B) s += '+';                                          // ＋
      else s += value.substr(i, 3);
      i += 3;
      continue;
    }
    if (c == 0xEF && i + 2 < value.size() && static_cast<unsigned char>(value[i + 1]) == 0xBD &&
        static_cast<unsigned char>(value[i + 2]) == 0x8D) {  // ｍ
      s += 'm';
      i += 3;
      continue;
    }
    if (c != ' ' && c != ',') s += value[i];
    ++i;
  }
  if (s.size() > 3 && s.compare(s.size() - 3, 3, "㎡") == 0) s.resize(s.size() - 3);  // lane formcheck1: 「24.5㎡」
  while (!s.empty() && (s.back() == '%' || s.back() == 'm')) s.pop_back();
  if (s.empty()) return std::nullopt;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end != s.c_str() + s.size() || !std::isfinite(v)) return std::nullopt;
  return s;
}
bool numberField(const std::string& label) {
  for (const std::string unit : {"（%）", "（m）", "（㎡）"})
    if (label.size() >= unit.size() && label.compare(label.size() - unit.size(), unit.size(), unit) == 0) return true;
  return false;
}
}  // namespace

namespace {
// The outline's fields set in `all` (as setProjectOutline checks them).
Status applyOutlineItems(nlohmann::json& all, const std::map<std::string, std::string>& items) {
  for (const auto& [key, value] : items) {
    const auto& fields = projectOutlineFields();
    const auto field = std::find_if(fields.begin(), fields.end(), [&](const ProjectOutlineField& f) { return f.key == key; });
    if (field == fields.end()) return Status::failure("計画概要の項目に " + key + " はありません");
    if (!oneLine(value, 300)) return Status::failure(field->label + " は1行、100 字までです");
    if (!value.empty() && !field->choices.empty() &&
        std::none_of(field->choices.begin(), field->choices.end(), [&](const auto& c) { return c.first == value; }))
      return Status::failure(field->label + " は決まった値から選びます");
    // Lane persona1b (G-08): a number field takes the number only; words it cannot read are refused, naming the field.
    std::string stored = value;
    if (!value.empty() && numberField(field->label)) {
      const auto number = outlineNumber(value);
      if (!number) return Status::failure(field->label + " は数値で入れます（「" + value + "」は読めません）");
      stored = *number;
    }
    if (stored.empty()) all.erase(key);
    else all[key] = stored;
  }
  return Status::success();
}
}  // namespace

Status Modeler::setProjectOutline(const std::map<std::string, std::string>& items) {
  nlohmann::json all = nlohmann::json::parse(document_.settings().projectOutline, nullptr, false);
  if (!all.is_object()) all = nlohmann::json::object();
  if (Status s = applyOutlineItems(all, items); !s) return s;
  const std::string text = all.dump();
  editSettings(document_, history_, "Project Outline", [&](PersistentSettings& s) { s.projectOutline = text; });
  return Status::success();
}

Status Modeler::setOtherLaws(const std::string& patchJson) {
  std::string record;
  std::map<std::string, std::string> outline;
  if (const std::string error = mergeOtherLaws(document_, patchJson, &record, &outline); !error.empty())
    return Status::failure("その他の申請・届出：" + error);
  nlohmann::json all = nlohmann::json::parse(document_.settings().projectOutline, nullptr, false);
  if (!all.is_object()) all = nlohmann::json::object();
  if (Status s = applyOutlineItems(all, outline); !s) return s;
  const nlohmann::json r = nlohmann::json::parse(record);
  if (r.empty()) all.erase(kOtherLawsKey);
  else all[kOtherLawsKey] = r;
  const std::string text = all.dump();
  editSettings(document_, history_, "Other Laws", [&](PersistentSettings& s) { s.projectOutline = text; });
  return Status::success();
}

Status Modeler::setEnergyWebRecord(const std::string& recordJson, const std::string& line) {
  const nlohmann::json record = nlohmann::json::parse(recordJson, nullptr, false);
  if (!record.is_object()) return Status::failure("省エネ計算の結果の形が違います");
  if (!oneLine(line, 300)) return Status::failure("省エネ計算の結果は1行、100 字までです");
  nlohmann::json all = nlohmann::json::parse(document_.settings().projectOutline, nullptr, false);
  if (!all.is_object()) all = nlohmann::json::object();
  all["energy_web"] = record;
  if (line.empty()) all.erase("energy_web_result");
  else all["energy_web_result"] = line;
  const std::string text = all.dump();
  editSettings(document_, history_, "Energy Web Result", [&](PersistentSettings& s) { s.projectOutline = text; });
  return Status::success();
}

Status Modeler::freezePermitSet(const std::string& date, const std::string& number, const std::string& snapshot) {
  if (date.empty()) return Status::failure("確認済証の交付日を入れます");
  if (number.empty()) return Status::failure("確認済証の番号を入れます");
  if (!oneLine(date, 60) || !oneLine(number, 200)) return Status::failure("交付日・番号は 1 行で入れます");
  const nlohmann::json shot = nlohmann::json::parse(snapshot, nullptr, false);
  if (!shot.is_object()) return Status::failure("凍結する図書の写しが読めません");
  const nlohmann::json outline = nlohmann::json::parse(document_.settings().projectOutline, nullptr, false);
  if (outline.is_object() && outline.contains("permit_freeze")) return Status::failure("もう凍結しています（解いてから凍結し直します）");
  return setProjectOutlineData("permit_freeze", nlohmann::json{{"date", date}, {"number", number}, {"snapshot", shot}}.dump(), "", "",
                               "Freeze Permitted Set");
}

Status Modeler::unfreezePermitSet() {
  const nlohmann::json outline = nlohmann::json::parse(document_.settings().projectOutline, nullptr, false);
  if (!outline.is_object() || !outline.contains("permit_freeze")) return Status::failure("凍結していません");
  return setProjectOutlineData("permit_freeze", "{}", "", "", "Unfreeze Permitted Set");
}

Status Modeler::setRegionValues(const RegionValuesEdit& edit) {
  const RegionValuesResult r = editRegionValues(document_, edit);
  if (!r.error.empty()) return Status::failure(r.error);
  history_.beginGroup("Region Values");
  Status done = setProjectOutlineData("region_values", r.json, "", "", "Region Values");
  if (done && r.energyZone) {
    std::string route;
    if (const auto& site = document_.settings().siteBoundary)
      if (const Object* outline = document_.find(site->outline))
        if (const auto it = outline->attributes.find("energy_route"); it != outline->attributes.end()) route = it->second;
    done = setEnergyRoute(route, *r.energyZone, r.energySource);
  }
  if (done && r.frostMm) {
    FoundationGround g = foundationGroundOf(document_);
    g.frostDepthMm = *r.frostMm;
    if (g.source.empty()) g.source = r.frostSource;
    done = setFoundationGround(g);
  }
  if (!done) {
    history_.abortGroup();
    return done;
  }
  history_.endGroup();
  return Status::success();
}

Status Modeler::setProjectOutlineData(const std::string& key, const std::string& json, const std::string& lineKey,
                                      const std::string& line, const std::string& name) {
  const nlohmann::json data = nlohmann::json::parse(json, nullptr, false);
  if (!data.is_object()) return Status::failure("計画概要に入れる物の形が違います");
  if (!oneLine(line, 300)) return Status::failure("1行、100 字までです");
  nlohmann::json all = nlohmann::json::parse(document_.settings().projectOutline, nullptr, false);
  if (!all.is_object()) all = nlohmann::json::object();
  if (data.empty()) all.erase(key);
  else all[key] = data;
  if (!lineKey.empty()) {
    if (line.empty()) all.erase(lineKey);
    else all[lineKey] = line;
  }
  const std::string text = all.dump();
  editSettings(document_, history_, name, [&](PersistentSettings& s) { s.projectOutline = text; });
  return Status::success();
}

const std::vector<std::pair<std::string, std::string>>& Modeler::deviceKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds = {
      {"heat_detector", "住宅用防災機器（熱式感知器）"},
      {"smoke_detector", "住宅用防災機器（煙式感知器）"},
      {"range_hood", "レンジフード（排気）"},
      {"exhaust_fan", "換気扇（排気）"},
      {"supply_vent", "給気口"},
      {"undercut", "ドアのアンダーカット等（通気措置）"},
      {"water_heater", "給湯器"},
      {"floor_hatch", "床下点検口"},
      {"cooking_appliance", "こんろ等（火を使用する設備器具）"},
      {"ceiling_hatch", "天井点検口"}};  // lane ceiling1: on the 天井伏図 (CeilingPlan.h), its size in the note
  // Lane mep1 (docs/lanes/mep1.md): the services' points (Mep.h) after these.
  static const std::vector<std::pair<std::string, std::string>> all = [] {
    auto out = kinds;
    for (const MepDeviceKind& k : mepDeviceKinds()) out.push_back({k.key, k.label});
    for (const LightDeviceKind& k : lightDeviceKinds()) out.push_back({k.key, k.label});  // lane light1 (Lighting.h)
    return out;
  }();
  return all;
}

namespace {
// docs/lanes/smallfix.md (A2-4): a detector's mount; the words when it is wrong.
std::string deviceMountProblem(const std::string& kind, const std::string& mount) {
  if (mount.empty()) return {};
  if (!Modeler::deviceTakesMount(kind)) return "付け方（天井付け・壁付け）は感知器に入れます";
  if (mount != "ceiling" && mount != "wall") return "付け方は ceiling（天井付け）・wall（壁付け）です";
  return {};
}
}  // namespace

bool Modeler::deviceTakesMount(const std::string& kind) { return kind == "smoke_detector" || kind == "heat_detector"; }

Result<ObjectId> Modeler::placeDevice(const std::string& kind, const gp_Pnt& position, const std::optional<gp_Dir>& airflow,
                                      const std::string& note, const std::string& mount) {
  const auto& kinds = deviceKinds();
  const auto found = std::find_if(kinds.begin(), kinds.end(), [&](const auto& k) { return k.first == kind; });
  if (found == kinds.end())
    return Result<ObjectId>::failure("device kind: smoke_detector, heat_detector, exhaust_fan, range_hood, supply_vent, water_heater, floor_hatch, undercut, cooking_appliance, ceiling_hatch"
                                     " or (lane mep1) service_point, power_meter, distribution_board, water_meter, stop_valve, outdoor_tap, drain_stack, vent_pipe, trap, cleanout, gas_meter, gas_cock"
                                     " or (lane light1) ceiling_light, downlight, wall_light, switch, switch_3way, outlet, data_outlet, tv_outlet, ac_indoor, ac_outdoor, intercom_main, intercom_door, heater_remote");
  if (const std::string problem = deviceMountProblem(kind, mount); !problem.empty()) return Result<ObjectId>::failure(problem);
  // docs/337: a cooking appliance is shown with its kind and heat output (規則第1条の3 表1: かまど、こんろその他設備器具の
  // 位置、種別及び発熱量), which its note carries.
  if (kind == "cooking_appliance" && note.empty())
    return Result<ObjectId>::failure("こんろ等は note に種別と発熱量を書きます（例：「ガスこんろ 都市ガス 10.78kW」）");
  if (note.find_first_of("\r\n") != std::string::npos) return Result<ObjectId>::failure("The note is one line");
  const bool flows = kind == "exhaust_fan" || kind == "range_hood" || kind == "supply_vent" || kind == "undercut";
  if (flows && (!airflow || std::abs(airflow->Z()) > 1e-6))
    return Result<ObjectId>::failure("A fan, a vent or an undercut needs 'airflow': the horizontal way its air goes");
  Object o;
  o.name = uniqueName(found->second);
  o.layer = "Annotations";
  o.recipe.base = TextNote{position, std::nullopt, found->second};
  o.attributes["kind"] = "device";
  o.attributes["device"] = kind;
  if (!note.empty()) o.attributes["device_note"] = note;
  if (!mount.empty()) o.attributes["device_mount"] = mount;
  if (flows) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.6f %.6f", airflow->X(), airflow->Y());
    o.attributes["device_airflow"] = buf;
  }
  return addObject(std::move(o), "Place device");
}

Status Modeler::setDevice(const ObjectId& id, const gp_Pnt& position, const std::optional<gp_Dir>& airflow,
                          const std::string& note) {
  const Object* current = document_.find(id);
  if (!current || current->attributes.count("kind") == 0 || current->attributes.at("kind") != "device" ||
      !std::holds_alternative<TextNote>(current->recipe.base))
    return Status::failure("Not a device");
  const std::string kind = current->attributes.count("device") ? current->attributes.at("device") : std::string();
  if (kind == "cooking_appliance" && note.empty())
    return Status::failure("こんろ等は note に種別と発熱量を書きます（例：「ガスこんろ 都市ガス 10.78kW」）");
  if (note.find_first_of("\r\n") != std::string::npos) return Status::failure("The note is one line");
  const bool flows = kind == "exhaust_fan" || kind == "range_hood" || kind == "supply_vent" || kind == "undercut";
  if (flows && (!airflow || std::abs(airflow->Z()) > 1e-6))
    return Status::failure("A fan, a vent or an undercut needs 'airflow': the horizontal way its air goes");
  Object object = *current;
  // The position and the way are given in world; the note's are its own (under its parents' transform).
  const gp_Trsf toLocal = document_.worldTransform(*current).Inverted();
  std::get<TextNote>(object.recipe.base).position = position.Transformed(toLocal);
  if (!note.empty()) object.attributes["device_note"] = note;
  else object.attributes.erase("device_note");
  if (flows) {
    const gp_Dir local = airflow->Transformed(toLocal);
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.6f %.6f", local.X(), local.Y());
    object.attributes["device_airflow"] = buf;
  }
  return commitModified(std::move(object), "Edit device");
}

Status Modeler::setDeviceVentilation(const ObjectId& id, const DeviceVentilation& v) {
  const Object* current = document_.find(id);
  if (!current || current->attributes.count("kind") == 0 || current->attributes.at("kind") != "device")
    return Status::failure("Not a device");
  const std::string kind = current->attributes.count("device") ? current->attributes.at("device") : std::string();
  Object object = *current;
  const auto setOrErase = [&](const char* key, const std::string& value) {
    if (value.empty()) object.attributes.erase(key);
    else object.attributes[key] = value;
  };
  const auto numberText = [](double x) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.6g", x);
    return std::string(buf);
  };
  if (kind == "cooking_appliance") {
    if (!v.fuel.empty() && v.fuel != "city_gas" && v.fuel != "lpg" && v.fuel != "kerosene" && v.fuel != "electric")
      return Status::failure("燃料は city_gas（都市ガス）・lpg（LPガス）・kerosene（灯油）・electric（電気）です");
    if (v.heat && !(*v.heat > 0 && *v.heat < 1000)) return Status::failure("発熱量は 0 より大きい数値です（kW、灯油は kg/h）");
    setOrErase("device_fuel", v.fuel);
    setOrErase("device_heat", v.heat ? numberText(*v.heat) : std::string());
    setOrErase("device_sealed", v.sealed ? "1" : "");
  } else if (kind == "range_hood" || kind == "exhaust_fan") {
    if (!v.hood.empty() && v.hood != "i" && v.hood != "ro" && v.hood != "none")
      return Status::failure("フードの形は i（イ形）・ro（ロ形）・none（フードなし）です");
    if (kind == "exhaust_fan" && (v.hood == "i" || v.hood == "ro")) return Status::failure("換気扇にフードの形はありません");
    if (v.flowM3h && !(*v.flowM3h > 0 && *v.flowM3h <= 100000)) return Status::failure("有効換気量は 0〜100000 m³/h です");
    if (v.flowSource.find_first_of("\r\n") != std::string::npos) return Status::failure("出どころは1行です");
    setOrErase("device_hood", v.hood);
    setOrErase("device_flow", v.flowM3h ? numberText(*v.flowM3h) : std::string());
    setOrErase("device_flow_source", v.flowSource);
  } else if (kind == "supply_vent") {  // lane refcompare5: its airflow, for the 換気・空調図
    if (!v.hood.empty()) return Status::failure("給気口にフードの形はありません");
    if (v.flowM3h && !(*v.flowM3h > 0 && *v.flowM3h <= 100000)) return Status::failure("風量は 0〜100000 m³/h です");
    if (v.flowSource.find_first_of("\r\n") != std::string::npos) return Status::failure("出どころは1行です");
    setOrErase("device_flow", v.flowM3h ? numberText(*v.flowM3h) : std::string());
    setOrErase("device_flow_source", v.flowSource);
  } else {
    return Status::failure("火を使用する室の入力は、こんろ等・レンジフード・換気扇に入れます");
  }
  return commitModified(std::move(object), "Edit device ventilation");
}

Status Modeler::setDeviceMount(const ObjectId& id, const std::string& mount) {
  const Object* current = document_.find(id);
  if (!current || current->attributes.count("kind") == 0 || current->attributes.at("kind") != "device")
    return Status::failure("Not a device");
  const std::string kind = current->attributes.count("device") ? current->attributes.at("device") : std::string();
  if (!deviceTakesMount(kind)) return Status::failure("付け方（天井付け・壁付け）は感知器に入れます");
  if (const std::string problem = deviceMountProblem(kind, mount); !problem.empty()) return Status::failure(problem);
  const auto now = current->attributes.find("device_mount");
  if ((now == current->attributes.end() ? std::string() : now->second) == mount) return Status::success();
  Object object = *current;
  if (mount.empty()) object.attributes.erase("device_mount");
  else object.attributes["device_mount"] = mount;
  return commitModified(std::move(object), "Edit device mount");
}

std::vector<Modeler::DeviceInfo> Modeler::devicesIn(const Document& document) {
  std::vector<DeviceInfo> out;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    const auto device = o.attributes.find("device");
    const auto* note = std::get_if<TextNote>(&o.recipe.base);
    if (kind == o.attributes.end() || kind->second != "device" || device == o.attributes.end() || !note) continue;
    DeviceInfo d;
    d.id = o.id;
    d.kind = device->second;
    if (const auto n = o.attributes.find("device_note"); n != o.attributes.end()) d.note = n->second;
    d.position = note->position.Transformed(document.worldTransform(o));
    if (const auto a = o.attributes.find("device_airflow"); a != o.attributes.end()) {
      double x = 0, y = 0;
      if (std::sscanf(a->second.c_str(), "%lf %lf", &x, &y) == 2 && std::hypot(x, y) > 1e-9)
        d.airflow = gp_Dir(x, y, 0).Transformed(document.worldTransform(o));
    }
    // docs/395
    const auto text = [&](const char* key) {
      const auto it = o.attributes.find(key);
      return it == o.attributes.end() ? std::string() : it->second;
    };
    const auto number = [&](const char* key) -> std::optional<double> {
      const std::string t = text(key);
      if (t.empty()) return std::nullopt;
      char* end = nullptr;
      const double x = std::strtod(t.c_str(), &end);
      return end != t.c_str() && std::isfinite(x) ? std::optional<double>(x) : std::nullopt;
    };
    d.fuel = text("device_fuel");
    d.heat = number("device_heat");
    d.sealed = text("device_sealed") == "1";
    d.hood = text("device_hood");
    d.flowM3h = number("device_flow");
    d.flowSource = text("device_flow_source");
    d.mount = text("device_mount");
    out.push_back(std::move(d));
  }
  return out;
}

const std::vector<std::pair<std::string, std::string>>& Modeler::equipmentKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds = {
      {"heating_cooling", "暖冷房設備"}, {"ventilation", "換気設備"}, {"hot_water", "給湯設備"},
      {"lighting", "照明設備"},          {"solar", "太陽光発電設備"}, {"other", "その他の設備"},
      // docs/lanes/energy3.md: 規則第3条 表（は）の機器表の残りの 2 つ
      {"solar_hot_water", "太陽熱給湯設備"}, {"water_saving", "節湯器具"}};
  return kinds;
}

std::vector<Modeler::EquipmentItem> Modeler::equipmentOf(const Document& document) {
  std::vector<EquipmentItem> out;
  const nlohmann::json all = nlohmann::json::parse(document.settings().equipment, nullptr, false);
  if (!all.is_array()) return out;
  for (const auto& j : all) {
    if (!j.is_object()) continue;
    EquipmentItem e;
    e.kind = j.value("kind", std::string());
    e.name = j.value("name", std::string());
    e.model = j.value("model", std::string());
    e.value = j.value("value", std::string());
    e.source = j.value("source", std::string());
    e.count = j.value("count", 1);
    e.location = j.value("location", std::string());  // docs/lanes/energy3.md
    e.control = j.value("control", std::string());
    out.push_back(std::move(e));
  }
  return out;
}

Status Modeler::setEquipment(const std::vector<EquipmentItem>& items) {
  nlohmann::json all = nlohmann::json::array();
  const auto& kinds = equipmentKinds();
  for (std::size_t i = 0; i < items.size(); ++i) {
    const EquipmentItem& e = items[i];
    const std::string where = "設備 " + std::to_string(i + 1) + ": ";
    if (std::none_of(kinds.begin(), kinds.end(), [&](const auto& k) { return k.first == e.kind; }))
      return Status::failure(where + "種類は heating_cooling・ventilation・hot_water・lighting・solar・other・"
                                     "solar_hot_water・water_saving のどれかです");
    if (e.name.empty()) return Status::failure(where + "名前が要ります");
    for (const std::string* text : {&e.name, &e.model, &e.value, &e.source, &e.location, &e.control})
      if (!oneLine(*text, 300)) return Status::failure(where + "名前・型番・性能値・資料・位置・制御方法は1行、100 字までです");
    if (e.count < 1 || e.count > 999) return Status::failure(where + "台数は 1〜999 です");
    nlohmann::json j{{"kind", e.kind}, {"name", e.name}, {"count", e.count}};
    if (!e.model.empty()) j["model"] = e.model;
    if (!e.value.empty()) j["value"] = e.value;
    if (!e.source.empty()) j["source"] = e.source;
    if (!e.location.empty()) j["location"] = e.location;  // docs/lanes/energy3.md
    if (!e.control.empty()) j["control"] = e.control;
    all.push_back(std::move(j));
  }
  const std::string text = all.dump();
  editSettings(document_, history_, "Equipment", [&](PersistentSettings& s) { s.equipment = text; });
  return Status::success();
}

namespace {
// The 竪樋 of the site's drainage within `near` of `foot` (its row; none: -1).
int drainageDownspoutAt(const nlohmann::json& drainage, const gp_Pnt& foot, double near) {
  int best = -1;
  if (!drainage.is_object() || !drainage.contains("points")) return best;
  for (std::size_t i = 0; i < drainage.at("points").size(); ++i) {
    const auto& p = drainage.at("points")[i];
    if (p.value("kind", std::string()) != "downspout") continue;
    const double d = std::hypot(p.at("at")[0].get<double>() - foot.X(), p.at("at")[1].get<double>() - foot.Y());
    if (d < near) near = d, best = static_cast<int>(i);
  }
  return best;
}
}  // namespace

Status Modeler::setSiteDrainage(const std::string& json) {
  const auto given = normalizeSiteDrainage(json);
  if (!given) return Status::failure(given.error());
  // docs/lanes/roofparts1.md: a 竪樋 the model has on its roof is not kept a second time here.
  std::string normalized = *given;
  nlohmann::json rows = nlohmann::json::parse(normalized, nullptr, false);
  bool twice = false;
  for (const PlacedRoofPart& p : roofParts(document_)) {
    if (p.spec.kind != "downspout" || !p.foot || !p.ground || !p.lost.empty()) continue;
    for (int row = drainageDownspoutAt(rows, *p.foot, 100.0); row >= 0; row = drainageDownspoutAt(rows, *p.foot, 100.0)) {
      rows["points"].erase(rows["points"].begin() + row);
      twice = true;
    }
  }
  if (twice) {
    if (rows["points"].empty()) rows.erase("points");
    normalized = rows.dump();
  }
  if (normalized == document_.settings().siteDrainage) return Status::success();
  editSettings(document_, history_, "Site Drainage", [&](PersistentSettings& s) { s.siteDrainage = normalized; });
  return Status::success();
}

Status Modeler::setPlumbing(const std::string& json, const std::string& name) {  // lane mep1
  const auto normalized = normalizePlumbing(json);
  if (!normalized) return Status::failure(normalized.error());
  if (*normalized == document_.settings().plumbing) return Status::success();
  editSettings(document_, history_, name, [&](PersistentSettings& s) { s.plumbing = *normalized; });
  return Status::success();
}

Result<ObjectId> Modeler::createTaggedPolyline(const std::vector<gp_Pnt>& points, const std::string& name,
                                               const std::string& layer, const std::map<std::string, std::string>& attributes,
                                               const std::string& undoName) {  // lane mep1 段 2
  if (points.size() < 2) return Result<ObjectId>::failure("2 点以上が要ります");
  Object o;
  o.name = uniqueName(name);
  if (!layer.empty()) o.layer = layer;
  o.recipe.base = PolylineCurve{points};
  for (const auto& [key, value] : attributes)
    if (!value.empty()) o.attributes[key] = value;
  return addObject(std::move(o), undoName);
}

Status Modeler::setTaggedPolyline(const ObjectId& id, const std::optional<std::vector<gp_Pnt>>& points,
                                  const std::map<std::string, std::string>& attributes, const std::string& undoName) {
  const Object* current = document_.find(id);
  if (!current || !std::holds_alternative<PolylineCurve>(current->recipe.base)) return Status::failure("線ではありません: " + id);
  Object object = *current;
  if (points) {
    if (points->size() < 2) return Status::failure("2 点以上が要ります");
    const gp_Trsf toLocal = document_.worldTransform(*current).Inverted();
    std::vector<gp_Pnt> local;
    for (const gp_Pnt& p : *points) local.push_back(p.Transformed(toLocal));
    std::get<PolylineCurve>(object.recipe.base).points = local;
  }
  for (const auto& [key, value] : attributes) {
    if (value.empty()) object.attributes.erase(key);
    else object.attributes[key] = value;
  }
  if (!points && object.attributes == current->attributes) return Status::success();
  return commitModified(std::move(object), undoName);
}

Status Modeler::setSiteFences(const std::string& json) {  // docs/lanes/fence.md
  const auto normalized = normalizeSiteFences(json);
  if (!normalized) return Status::failure(normalized.error());
  if (*normalized == document_.settings().siteFences) return Status::success();
  editSettings(document_, history_, "Site Fences", [&](PersistentSettings& s) { s.siteFences = *normalized; });
  return Status::success();
}

Status Modeler::setExteriorWorks(const std::string& json) {  // lane exterior1
  const auto normalized = normalizeExteriorWorks(json);
  if (!normalized) return Status::failure(normalized.error());
  if (*normalized == document_.settings().exteriorWorks) return Status::success();
  editSettings(document_, history_, "Exterior Works", [&](PersistentSettings& s) { s.exteriorWorks = *normalized; });
  return Status::success();
}

Status Modeler::setSiteMarkers(const std::string& json) {  // lane refcompare2
  const auto normalized = normalizeSiteMarkers(document_, json);
  if (!normalized) return Status::failure(normalized.error());
  if (*normalized == document_.settings().siteMarkers) return Status::success();
  editSettings(document_, history_, "Site Markers", [&](PersistentSettings& s) { s.siteMarkers = *normalized; });
  return Status::success();
}

Status Modeler::setSitePassages(const std::string& json) {  // lane refcompare1
  const auto normalized = normalizeSitePassages(json);
  if (!normalized) return Status::failure(normalized.error());
  if (*normalized == document_.settings().sitePassage) return Status::success();
  editSettings(document_, history_, "Site Passages", [&](PersistentSettings& s) { s.sitePassage = *normalized; });
  return Status::success();
}

Status Modeler::setDistrictPlan(const std::string& json) {  // lane district
  const auto normalized = normalizeDistrictPlan(json);
  if (!normalized) return Status::failure(normalized.error());
  if (*normalized == document_.settings().districtPlan) return Status::success();
  editSettings(document_, history_, "District Plan", [&](PersistentSettings& s) { s.districtPlan = *normalized; });
  return Status::success();
}

// Lane frame238 (B): the joints' form and fastening (FrameJoints.h frameJointsText's text, checked there).
Status Modeler::setFrameJointsText(const std::string& text) {
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("継手の形・緊結の入力が読めません");
  if (text == document_.settings().frameJoints) return Status::success();
  editSettings(document_, history_, "Frame joints", [&](PersistentSettings& s) { s.frameJoints = text; });
  return Status::success();
}

// Lane smalltools (docs/lanes/smalltools.md): selections kept under a name.
Status Modeler::setSavedSelectionsText(const std::string& text) {
  if (!savedSelectionsTextValid(text)) return Status::failure("名前を付けた選択の入力が読めません");
  if (text == document_.settings().savedSelections) return Status::success();
  editSettings(document_, history_, "Saved selection", [&](PersistentSettings& s) { s.savedSelections = text; });
  return Status::success();
}

Status Modeler::setFoundationGround(const FoundationGround& g) {
  for (const std::string* text : {&g.surveyMethod, &g.surveyDate, &g.soil, &g.basis, &g.improvement, &g.source})
    if (!oneLine(*text, 300)) return Status::failure("地盤の欄は1行、100 字までです");
  if (g.allowableKNm2 && !(*g.allowableKNm2 > 0 && *g.allowableKNm2 < 10000))
    return Status::failure("長期許容応力度は 0 より大きい kN/m² で入れます");
  if (g.frostDepthMm && !(*g.frostDepthMm >= 0 && *g.frostDepthMm < 5000))
    return Status::failure("凍結深度は 0 以上の mm で入れます");
  if (!g.empty() && g.source.empty()) return Status::failure("調査の資料（地盤調査報告書など）が要ります");
  nlohmann::json j = nlohmann::json::object();
  const auto put = [&](const char* key, const std::string& value) {
    if (!value.empty()) j[key] = value;
  };
  put("survey_method", g.surveyMethod);
  put("survey_date", g.surveyDate);
  put("soil", g.soil);
  if (g.allowableKNm2) j["allowable_kn_m2"] = *g.allowableKNm2;
  put("basis", g.basis);
  put("improvement", g.improvement);
  if (g.frostDepthMm) j["frost_depth_mm"] = *g.frostDepthMm;
  put("source", g.source);
  for (const auto& [key, text] : {std::pair<const char*, const std::string*>{"sws", &g.sws}, {"improvement_detail", &g.improvementDetail},
                                  {"settlement_review", &g.settlementReview}})
    if (!text->empty()) {
      const auto parsed = nlohmann::json::parse(*text, nullptr, false);
      if (!parsed.is_object()) return Status::failure("地盤の入力（" + std::string(key) + "）が読めません");
      j[key] = parsed;
    }
  const std::string text = j.dump();
  editSettings(document_, history_, "Foundation ground", [&](PersistentSettings& s) { s.foundationGround = text; });
  return Status::success();
}

Status Modeler::setHeightStudyText(const std::string& text) {
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("高さ制限の条件が読めません");
  if (text == document_.settings().heightStudy) return Status::success();
  editSettings(document_, history_, "Height study", [&](PersistentSettings& p) { p.heightStudy = text; });
  return Status::success();
}

std::vector<Modeler::JointProduct> Modeler::jointProductsOf(const Document& document) {
  std::vector<JointProduct> out;
  const nlohmann::json all = nlohmann::json::parse(document.settings().jointProducts, nullptr, false);
  if (!all.is_array()) return out;
  for (const auto& j : all)
    if (j.is_object())
      out.push_back({j.value("mark", std::string()), j.value("product", std::string()), j.value("source", std::string())});
  return out;
}

Status Modeler::setJointProducts(const std::vector<JointProduct>& items) {
  nlohmann::json all = nlohmann::json::array();
  std::set<std::string> seen;
  for (std::size_t i = 0; i < items.size(); ++i) {
    const JointProduct& p = items[i];
    const std::string where = "金物 " + std::to_string(i + 1) + ": ";
    const auto& methods = construction::jointMethods();
    if (std::none_of(methods.begin(), methods.end(), [&](const construction::JointMethod& m) { return m.mark == p.mark; }))
      return Status::failure(where + "記号は告示1460号 表三の (い)〜(ぬ) です");
    if (!seen.insert(p.mark).second) return Status::failure(where + "同じ記号が2回あります: " + p.mark);
    if (p.product.empty()) return Status::failure(where + "製品名が要ります");
    if (p.source.empty()) return Status::failure(where + "資料（カタログ・認定書など）が要ります");
    for (const std::string* text : {&p.product, &p.source})
      if (!oneLine(*text, 300)) return Status::failure(where + "製品名・資料は1行、100 字までです");
    all.push_back({{"mark", p.mark}, {"product", p.product}, {"source", p.source}});
  }
  const std::string text = all.dump();
  if (text == document_.settings().jointProducts) return Status::success();
  editSettings(document_, history_, "Joint products", [&](PersistentSettings& s) { s.jointProducts = text; });
  return Status::success();
}

std::map<std::string, std::string> Modeler::columnJointsOf(const Document& document) {
  std::map<std::string, std::string> out;
  const nlohmann::json all = nlohmann::json::parse(document.settings().columnJoints, nullptr, false);
  if (!all.is_object()) return out;
  for (const auto& [key, mark] : all.items())
    if (mark.is_string()) out[key] = mark.get<std::string>();
  return out;
}

Status Modeler::setColumnJoints(const std::map<std::string, std::string>& items) {
  nlohmann::json all = nlohmann::json::parse(document_.settings().columnJoints, nullptr, false);
  if (!all.is_object()) all = nlohmann::json::object();
  const auto& methods = construction::jointMethods();
  for (const auto& [key, mark] : items) {
    if (key.rfind("column/", 0) != 0 || (key.size() < 5 || (key.substr(key.size() - 5) != "/foot" && key.substr(key.size() - 5) != "/head")))
      return Status::failure("柱の端の鍵「" + key + "」は架構の柱頭・柱脚の鍵（column/i/j/foot・column/i/j/head・column/i/j/2/foot ...）です");
    if (mark.empty()) {
      all.erase(key);
      continue;
    }
    if (std::none_of(methods.begin(), methods.end(), [&](const construction::JointMethod& m) { return m.mark == mark; }))
      return Status::failure("「" + mark + "」は告示1460号 表三の (い)〜(ぬ) ではありません");
    all[key] = mark;
  }
  const std::string text = all.dump();
  if (text == document_.settings().columnJoints) return Status::success();
  editSettings(document_, history_, "Column joints", [&](PersistentSettings& s) { s.columnJoints = text; });
  return Status::success();
}

// docs/lanes/permit-gaps.md: the 鋼製束 products.
Modeler::FloorPostProducts Modeler::floorPostProductsOf(const Document& document) {
  FloorPostProducts out;
  const nlohmann::json all = nlohmann::json::parse(document.settings().floorPostProducts, nullptr, false);
  if (!all.is_object()) return out;
  for (const auto& j : all.value("products", nlohmann::json::array()))
    if (j.is_object())
      out.products.push_back({j.value("name", std::string()), j.value("adjust_min_mm", 0.0), j.value("adjust_max_mm", 0.0),
                              j.value("load_kn", -1.0), j.value("source", std::string())});
  out.use = all.value("use", std::string());
  const nlohmann::json posts = all.value("posts", nlohmann::json::object());  // a named value: items() of a temporary dangles
  for (const auto& [key, value] : posts.items())
    if (value.is_string()) out.posts[key] = value.get<std::string>();
  return out;
}

bool Modeler::isSteelFloorPost(const Document&, const Object& o) {
  const auto kind = o.attributes.find("kind");
  const auto mark = o.attributes.find("display_only");
  return kind != o.attributes.end() && kind->second == "floor_post" && mark != o.attributes.end() && mark->second == "true";
}

std::optional<Modeler::FloorPostProduct> Modeler::floorPostProductFor(const Document& document, const Object& post) {
  if (!isSteelFloorPost(document, post)) return std::nullopt;
  const FloorPostProducts all = floorPostProductsOf(document);
  std::string name = all.use;
  if (const auto key = post.attributes.find("frame_key"); key != post.attributes.end())
    if (const auto own = all.posts.find(key->second); own != all.posts.end()) name = own->second;
  for (const auto& p : all.products)
    if (!name.empty() && p.name == name) return p;
  return std::nullopt;
}

namespace {
nlohmann::json floorPostProductsJson(const Modeler::FloorPostProducts& all) {
  nlohmann::json products = nlohmann::json::array();
  for (const auto& p : all.products) {
    nlohmann::json j = {{"name", p.name}, {"adjust_min_mm", p.adjustMin}, {"adjust_max_mm", p.adjustMax}, {"source", p.source}};
    if (p.loadKn >= 0) j["load_kn"] = p.loadKn;
    products.push_back(std::move(j));
  }
  nlohmann::json out = {{"products", products}};
  if (!all.use.empty()) out["use"] = all.use;
  if (!all.posts.empty()) out["posts"] = all.posts;
  if (all.products.empty() && all.use.empty() && all.posts.empty()) return nlohmann::json::object();
  return out;
}
}  // namespace

Status Modeler::setFloorPostProducts(const std::vector<FloorPostProduct>& products, const std::string& use) {
  FloorPostProducts all = floorPostProductsOf(document_);
  std::set<std::string> names;
  for (std::size_t i = 0; i < products.size(); ++i) {
    const FloorPostProduct& p = products[i];
    const std::string where = "鋼製束 " + std::to_string(i + 1) + ": ";
    if (p.name.empty()) return Status::failure(where + "製品名が要ります");
    if (!names.insert(p.name).second) return Status::failure(where + "同じ製品名が2回あります: " + p.name);
    if (p.source.empty()) return Status::failure(where + "資料（カタログ・認定書など。値の出どころ）が要ります");
    for (const std::string* text : {&p.name, &p.source})
      if (!oneLine(*text, 300)) return Status::failure(where + "製品名・資料は1行、100 字までです");
    if (!std::isfinite(p.adjustMin) || !std::isfinite(p.adjustMax) || p.adjustMin <= 0 || p.adjustMax < p.adjustMin ||
        p.adjustMax > 5000)
      return Status::failure(where + "調整できる高さ（mm）は 0 より大きく、最小 ≦ 最大（5,000 まで）で入れます");
    if (!std::isfinite(p.loadKn) || p.loadKn > 10000) return Status::failure(where + "耐力（kN）が範囲の外です");
  }
  if (!use.empty() && !names.count(use)) return Status::failure("床束にまとめて使う製品が一覧にありません: " + use);
  all.products = products;
  all.use = use;
  for (auto it = all.posts.begin(); it != all.posts.end();) it = names.count(it->second) ? std::next(it) : all.posts.erase(it);
  const std::string text = floorPostProductsJson(all).dump();
  if (text == document_.settings().floorPostProducts) return Status::success();
  editSettings(document_, history_, "Floor post products", [&](PersistentSettings& s) { s.floorPostProducts = text; });
  return Status::success();
}

Status Modeler::setFloorPostProduct(const std::vector<ObjectId>& ids, const std::string& name) {
  FloorPostProducts all = floorPostProductsOf(document_);
  if (!name.empty() && std::none_of(all.products.begin(), all.products.end(), [&](const auto& p) { return p.name == name; }))
    return Status::failure("鋼製束の製品が一覧にありません: " + name + "（構造・材料の入力 › 鋼製束 で製品を足します）");
  if (ids.empty()) return Status::failure("床束（鋼製束）を選びます");
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o || !isSteelFloorPost(document_, *o)) return Status::failure("鋼製束（架構の床束の目印）ではありません: " + id);
    const auto key = o->attributes.find("frame_key");
    if (key == o->attributes.end() || key->second.empty()) return Status::failure("架構の位置（frame_key）が無い床束です: " + id);
    if (name.empty()) all.posts.erase(key->second);
    else all.posts[key->second] = name;
  }
  const std::string text = floorPostProductsJson(all).dump();
  if (text == document_.settings().floorPostProducts) return Status::success();
  editSettings(document_, history_, "Floor post product", [&](PersistentSettings& s) { s.floorPostProducts = text; });
  return Status::success();
}

// docs/lanes/loads.md.
Status Modeler::setLoadInputs(const std::string& text) {
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("荷重の入力が読めません");
  if (text == document_.settings().loadInputs) return Status::success();
  editSettings(document_, history_, "Load inputs", [&](PersistentSettings& s) { s.loadInputs = text; });
  return Status::success();
}

// Lane ground2 (docs/lanes/ground2.md).
Status Modeler::setGroundStress(const std::string& text) {
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("地盤・材料の許容応力度の入力が読めません");
  if (text == document_.settings().groundStress) return Status::success();
  editSettings(document_, history_, "Ground stress", [&](PersistentSettings& s) { s.groundStress = text; });
  return Status::success();
}

// docs/lanes/beamcheck.md.
Status Modeler::setBeamTimber(const std::string& text) {
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("梁の材の入力が読めません");
  if (text == document_.settings().beamTimber) return Status::success();
  editSettings(document_, history_, "Beam timber", [&](PersistentSettings& s) { s.beamTimber = text; });
  return Status::success();
}

// docs/lanes/seismic1.md.
Status Modeler::setSeismicInputs(const std::string& text) {
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("地震力の入力が読めません");
  if (text == document_.settings().seismicInputs) return Status::success();
  editSettings(document_, history_, "Seismic inputs", [&](PersistentSettings& s) { s.seismicInputs = text; });
  return Status::success();
}

// Lane member1 (docs/lanes/member1.md).
Status Modeler::setMemberCheck(const std::string& text) {
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("部材の検定の入力が読めません");
  if (text == document_.settings().memberCheck) return Status::success();
  editSettings(document_, history_, "Member check", [&](PersistentSettings& s) { s.memberCheck = text; });
  return Status::success();
}

// Lane rebarloft (docs/lanes/rebarloft.md): the attic storage's text, checked by AtticStorage.cpp (atticStoragesText).
Status Modeler::setAtticStoragesText(const std::string& text) {
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("小屋裏物置の入力が読めません");
  if (text == document_.settings().atticStorages) return Status::success();
  editSettings(document_, history_, "Attic storage", [&](PersistentSettings& s) { s.atticStorages = text; });
  return Status::success();
}

// Lane hfinish: the drawing set's scales (SheetScales.h sheetScalesText's text, checked there). One undo step.
Status Modeler::setSheetScalesText(const std::string& text) {
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("図面一式の縮尺の入力が読めません");
  if (text == document_.settings().sheetScales) return Status::success();
  editSettings(document_, history_, "Sheet scales", [&](PersistentSettings& s) { s.sheetScales = text; });
  return Status::success();
}

Status Modeler::setStructuralSpecs(const StructuralSpecs& s) {
  for (const std::string* text : {&s.roofing, &s.frameMethod, &s.joints, &s.wallBase, &s.decay, &s.source, &s.rafterTie,
                                  &s.waterHeater, &s.supplyPipe, &s.drainPipe, &s.floorNailing, &s.beamNotch, &s.braceNotch,
                                  &s.floorBracing, &s.columnNotch, &s.otherColumnJoint, &s.atticVent})
    if (!oneLine(*text, 300)) return Status::failure("仕様の欄は1行、100 字までです");
  if (!s.empty() && s.source.empty()) return Status::failure("資料（仕様書・設計図書など）が要ります");
  // docs/397 (A7-2)
  if (!s.underfloorVent.empty() && s.underfloorVent != "vents" && s.underfloorVent != "packing" && s.underfloorVent != "airtight")
    return Status::failure("床下の換気は vents（換気孔）・packing（基礎パッキン）・airtight（気密パッキン、基礎断熱）のどれかです");
  for (const double v : {s.ventSpacingMm, s.ventAreaCm2, s.packingCm2PerM})
    if (!std::isfinite(v) || v < 0 || v > 100000) return Status::failure("床下の換気の値は 0 以上の数値です");
  nlohmann::json j = nlohmann::json::object();
  const auto put = [&](const char* key, const std::string& value) {
    if (!value.empty()) j[key] = value;
  };
  put("roofing", s.roofing);
  put("frame_method", s.frameMethod);
  put("joints", s.joints);
  put("wall_base", s.wallBase);
  put("decay", s.decay);
  put("source", s.source);
  put("underfloor_vent", s.underfloorVent);  // docs/397
  if (s.ventSpacingMm > 0) j["vent_spacing_mm"] = s.ventSpacingMm;
  if (s.ventAreaCm2 > 0) j["vent_area_cm2"] = s.ventAreaCm2;
  if (s.packingCm2PerM > 0) j["packing_cm2_per_m"] = s.packingCm2PerM;
  if (s.rodentGuard) j["rodent_guard"] = true;
  put("rafter_tie", s.rafterTie);  // lane sheetnotes
  put("water_heater", s.waterHeater);
  put("supply_pipe", s.supplyPipe);
  put("drain_pipe", s.drainPipe);
  put("floor_nailing", s.floorNailing);  // lane structdraw
  put("beam_notch", s.beamNotch);  // lane submitset
  put("brace_notch", s.braceNotch);
  put("floor_bracing", s.floorBracing);
  put("column_notch", s.columnNotch);
  put("other_column_joint", s.otherColumnJoint);  // lane housefix2
  put("attic_vent", s.atticVent);
  // docs/lanes/fire.md: the fire construction kept with them is not one of these fields: it stays.
  if (const auto before = nlohmann::json::parse(document_.settings().structuralSpecs, nullptr, false);
      before.is_object() && before.contains("fire"))
    j["fire"] = before.at("fire");
  const std::string text = j.dump();
  editSettings(document_, history_, "Structural specifications", [&](PersistentSettings& p) { p.structuralSpecs = text; });
  return Status::success();
}

Status Modeler::setFireEnvelope(const FireEnvelope& envelope) {
  if (const std::string problem = fireEnvelopeProblem(envelope); !problem.empty()) return Status::failure(problem);
  for (const auto& [room, k] : envelope.kitchens) {
    const Object* o = document_.find(room);
    const auto kind = o ? o->attributes.find("kind") : std::map<std::string, std::string>::const_iterator();
    if (!o || kind == o->attributes.end() || kind->second != "room") return Status::failure("台所の内装：室が見つかりません: " + room);
  }
  nlohmann::json j = nlohmann::json::parse(document_.settings().structuralSpecs, nullptr, false);
  if (!j.is_object()) j = nlohmann::json::object();
  const auto fire = nlohmann::json::parse(fireEnvelopeJson(envelope));
  if (fire.empty()) j.erase("fire");
  else j["fire"] = fire;
  const std::string text = j.dump();
  editSettings(document_, history_, "Fire construction", [&](PersistentSettings& p) { p.structuralSpecs = text; });
  return Status::success();
}

std::vector<Modeler::StructuralMaterial> Modeler::structuralMaterialsOf(const Document& document) {
  std::vector<StructuralMaterial> out;
  const nlohmann::json all = nlohmann::json::parse(document.settings().structuralMaterials, nullptr, false);
  if (!all.is_array()) return out;
  for (const auto& j : all) {
    if (!j.is_object()) continue;
    out.push_back({j.value("role", std::string()), j.value("material", std::string()), j.value("grade", std::string()),
                   j.value("source", std::string()), j.value("moisture", std::string()), j.value("treatment", std::string())});
  }
  return out;
}

Status Modeler::setStructuralMaterials(const std::vector<StructuralMaterial>& items) {
  const auto roles = nlohmann::json::parse(construction::guideData("timber")).at("roles").at("entries");
  nlohmann::json all = nlohmann::json::array();
  std::set<std::string> seen;
  for (std::size_t i = 0; i < items.size(); ++i) {
    const StructuralMaterial& m = items[i];
    const std::string where = "材料 " + std::to_string(i + 1) + ": ";
    if (m.role != "default" && !roles.contains(m.role))
      return Status::failure(where + "部位は木造の部材の役割（sill, column, beam など get_construction_guide の roles）か default です");
    if (construction::materialWithPart(m.role))  // lane roofux1fix
      return Status::failure(where + "鼻隠し（fascia）・野地板（roof_sheathing）は構造材ではありません。材料は、その部材か屋根を選んで属性の「屋根の部材」に入れます（AI は set_roof_members）");
    if (!seen.insert(m.role).second) return Status::failure(where + "同じ部位が2回あります: " + m.role);
    if (m.material.empty()) return Status::failure(where + "材料（樹種等）が要ります");
    for (const std::string* text : {&m.material, &m.grade, &m.source, &m.moisture, &m.treatment})
      if (!oneLine(*text, 300)) return Status::failure(where + "材料・等級・含水率・防腐防蟻・資料は1行、100 字までです");
    nlohmann::json j{{"role", m.role}, {"material", m.material}};
    if (!m.grade.empty()) j["grade"] = m.grade;
    if (!m.source.empty()) j["source"] = m.source;
    if (!m.moisture.empty()) j["moisture"] = m.moisture;
    if (!m.treatment.empty()) j["treatment"] = m.treatment;
    all.push_back(std::move(j));
  }
  const std::string text = all.dump();
  editSettings(document_, history_, "Structural materials", [&](PersistentSettings& s) { s.structuralMaterials = text; });
  return Status::success();
}

std::vector<Modeler::InteriorMaterial> Modeler::interiorMaterialsOf(const Document& document) {
  std::vector<InteriorMaterial> out;
  const nlohmann::json all = nlohmann::json::parse(document.settings().interiorMaterials, nullptr, false);
  if (!all.is_array()) return out;
  for (const auto& j : all)
    if (j.is_object())
      out.push_back({j.value("name", std::string()), j.value("class", std::string()), j.value("mark", std::string()),
                     j.value("source", std::string()), j.value("fire", std::string())});
  return out;
}

Status Modeler::setInteriorMaterials(const std::vector<InteriorMaterial>& items) {
  nlohmann::json all = nlohmann::json::array();
  std::set<std::string> seen;
  for (std::size_t i = 0; i < items.size(); ++i) {
    const InteriorMaterial& m = items[i];
    const std::string where = "内装材 " + std::to_string(i + 1) + ": ";
    if (m.name.empty()) return Status::failure(where + "材料名（室の仕上げと同じ書き方）が要ります");
    if (!seen.insert(m.name).second) return Status::failure(where + "同じ材料名が2回あります: " + m.name);
    // docs/lanes/fire.md: the class or the fire class (or both).
    if (m.cls.empty() && m.fire.empty()) return Status::failure(where + "ホルムアルデヒドの区分か防火の性能が要ります");
    if (!m.cls.empty() && m.cls != "first" && m.cls != "second" && m.cls != "third" && m.cls != "exempt")
      return Status::failure(where + "区分は first・second・third・exempt のどれかです");
    if (!validInteriorFireClass(m.fire))
      return Status::failure(where + "防火の性能は noncombustible・quasi_noncombustible・fire_retardant・none のどれかです");
    for (const std::string* text : {&m.name, &m.mark, &m.source})
      if (!oneLine(*text, 300)) return Status::failure(where + "材料名・表示・資料は1行、100 字までです");
    nlohmann::json j{{"name", m.name}};
    if (!m.cls.empty()) j["class"] = m.cls;
    if (!m.fire.empty()) j["fire"] = m.fire;
    if (!m.mark.empty()) j["mark"] = m.mark;
    if (!m.source.empty()) j["source"] = m.source;
    all.push_back(std::move(j));
  }
  const std::string text = all.dump();
  editSettings(document_, history_, "Interior materials", [&](PersistentSettings& s) { s.interiorMaterials = text; });
  return Status::success();
}

Status Modeler::setVicinityMap(double lat, double lon, int zoom, const std::string& layer,
                               const std::vector<VicinityMark>& marks) {
  const VicinityMap map{lat, lon, zoom, layer, marks};
  if (Status ok = checkVicinityMap(map); !ok) return ok;
  nlohmann::json j{{"lat", lat}, {"lon", lon}, {"zoom", zoom}, {"layer", layer}};
  if (!marks.empty()) {
    j["marks"] = nlohmann::json::array();
    for (const VicinityMark& m : marks) {
      nlohmann::json mark{{"name", m.name}, {"lat", m.lat}, {"lon", m.lon}};
      if (m.road) {  // A6-4 (docs/lanes/intake.md)
        mark["lat2"] = m.lat2;
        mark["lon2"] = m.lon2;
      }
      j["marks"].push_back(std::move(mark));
    }
  }
  const std::string text = j.dump();
  editSettings(document_, history_, "Vicinity Map", [&](PersistentSettings& s) { s.vicinityMap = text; });
  return Status::success();
}

Status Modeler::setLabelPlacement(const std::string& key, std::optional<std::pair<double, double>> offsetMm) {
  if (key.empty()) return Status::failure("文字の鍵がありません");
  if (offsetMm && (!std::isfinite(offsetMm->first) || !std::isfinite(offsetMm->second) ||
                   std::abs(offsetMm->first) > 2000 || std::abs(offsetMm->second) > 2000))
    return Status::failure("文字の位置は紙の上で ±2000 mm までの数で指定します");
  auto j = nlohmann::json::parse(document_.settings().labelPlacements, nullptr, false);
  if (!j.is_object()) j = nlohmann::json::object();
  // Lane f6: a word with more kept than its place (its line breaks, its leader) keeps the rest.
  if (j.contains(key) && j[key].is_object()) {
    if (offsetMm) j[key]["o"] = {offsetMm->first, offsetMm->second};
    else j[key].erase("o");
    if (j[key].empty()) j.erase(key);
  } else if (offsetMm) {
    j[key] = {offsetMm->first, offsetMm->second};
  } else {
    j.erase(key);
  }
  const std::string text = j.dump();
  editSettings(document_, history_, "Label Position", [&](PersistentSettings& s) { s.labelPlacements = text; });
  return Status::success();
}

Status Modeler::setLabelPlacementsText(const std::string& text) {  // lane f6
  if (!nlohmann::json::parse(text, nullptr, false).is_object()) return Status::failure("紙の手直しの入力が読めません");
  if (text == document_.settings().labelPlacements) return Status::success();
  editSettings(document_, history_, "Label Position", [&](PersistentSettings& s) { s.labelPlacements = text; });
  return Status::success();
}

Status Modeler::setInsulationLinePen(std::optional<std::pair<int, double>> pen) {  // A6-2 (docs/lanes/drawsmall.md)
  if (pen && (pen->first < 0 || pen->first > 0xFFFFFF))
    return Status::failure("断熱ラインの色は #000000〜#FFFFFF で指定します");
  if (pen && (!std::isfinite(pen->second) || pen->second < kLinePenMinWidth || pen->second > kLinePenMaxWidth))
    return Status::failure("断熱ラインの太さは紙の上で 0.13〜3.0 mm で指定します");
  auto j = nlohmann::json::parse(document_.settings().drawingStyle, nullptr, false);
  if (!j.is_object()) j = nlohmann::json::object();
  if (pen) j["insulation_line"] = {{"color", rgbText(pen->first)}, {"width", pen->second}};
  else j.erase("insulation_line");
  const std::string text = j.dump();
  editSettings(document_, history_, "Insulation Line Pen", [&](PersistentSettings& s) { s.drawingStyle = text; });
  return Status::success();
}

Status Modeler::setTextHeights(const std::map<std::string, double>& heights, bool reset) {  // lane hdraw
  for (const auto& [key, value] : heights) {
    if (std::isnan(textHeightOf(TextHeights{}, key)))
      return Status::failure("字の種類は room・level・level_value・dimension・note・mark のどれかです（" + key + "）");
    if (!std::isnan(value) && (!std::isfinite(value) || value < kTextMinHeight || value > kTextMaxHeight))
      return Status::failure("字の高さは紙の上で 1.8〜7.0 mm です（" + key + "）");
  }
  auto j = nlohmann::json::parse(document_.settings().drawingStyle, nullptr, false);
  if (!j.is_object()) j = nlohmann::json::object();
  nlohmann::json given = reset || !j.contains("text_heights") || !j.at("text_heights").is_object() ? nlohmann::json::object()
                                                                                                   : j.at("text_heights");
  for (const auto& [key, value] : heights) {
    if (std::isnan(value)) given.erase(key);
    else given[key] = value;
  }
  if (given.empty()) j.erase("text_heights");
  else j["text_heights"] = given;
  const std::string text = j.dump();
  if (text == document_.settings().drawingStyle) return Status::success();
  editSettings(document_, history_, "Text Heights", [&](PersistentSettings& s) { s.drawingStyle = text; });
  return Status::success();
}

Status Modeler::setLeaderAngle(int degrees) {  // lane hdraw
  const auto& allowed = leaderAngles();
  if (degrees != 0 && std::find(allowed.begin(), allowed.end(), degrees) == allowed.end())
    return Status::failure("引出線の角度は 15・30・45・60・75 度のどれかです");
  auto j = nlohmann::json::parse(document_.settings().drawingStyle, nullptr, false);
  if (!j.is_object()) j = nlohmann::json::object();
  if (degrees == 0) j.erase("leader_angle");
  else j["leader_angle"] = degrees;
  const std::string text = j.dump();
  if (text == document_.settings().drawingStyle) return Status::success();
  editSettings(document_, history_, "Leader Angle", [&](PersistentSettings& s) { s.drawingStyle = text; });
  return Status::success();
}

Status Modeler::setDrawingChoices(const std::map<std::string, std::string>& choices) {  // lane layout (docs/406 その 14)
  auto j = nlohmann::json::parse(document_.settings().drawingStyle, nullptr, false);
  if (!j.is_object()) j = nlohmann::json::object();
  for (const auto& [key, value] : choices) {
    const auto& kinds = drawingChoiceKinds();
    const auto kind = std::find_if(kinds.begin(), kinds.end(), [&](const DrawingChoiceKind& k) { return k.key == key; });
    if (kind == kinds.end()) {
      std::string keys;
      for (const DrawingChoiceKind& k : kinds) keys += (keys.empty() ? "" : "・") + k.key;
      return Status::failure("選べる物は " + keys + " のどれかです（" + key + "）");
    }
    if (value.empty() || value == kind->values.front().first) {
      j.erase(key);  // the default is not written
      continue;
    }
    std::string allowed;
    bool ok = false;
    for (const auto& [v, label] : kind->values) {
      ok = ok || v == value;
      allowed += (allowed.empty() ? "" : "・") + v;
    }
    if (!ok) return Status::failure(kind->label + "は " + allowed + " のどれかです（" + value + "）");
    j[key] = value;
  }
  const std::string text = j.dump();
  if (text == document_.settings().drawingStyle) return Status::success();
  editSettings(document_, history_, "Drawing Choices", [&](PersistentSettings& s) { s.drawingStyle = text; });
  return Status::success();
}

Status Modeler::setDetailDrawings(const DetailDrawings& drawings) {  // A6-6 (docs/lanes/kanabakari.md)
  if (const std::string problem = detailDrawingsProblem(document_, drawings); !problem.empty()) return Status::failure(problem);
  auto j = nlohmann::json::parse(document_.settings().drawingStyle, nullptr, false);
  if (!j.is_object()) j = nlohmann::json::object();
  const auto chosen = nlohmann::json::parse(detailDrawingsJson(drawings));
  if (chosen.empty()) j.erase("detail_drawings");
  else j["detail_drawings"] = chosen;
  const std::string text = j.dump();
  editSettings(document_, history_, "Detail Drawings", [&](PersistentSettings& s) { s.drawingStyle = text; });
  return Status::success();
}

Status Modeler::clearLabelPlacements(const std::string& prefix) {
  auto j = nlohmann::json::parse(document_.settings().labelPlacements, nullptr, false);
  if (!j.is_object()) j = nlohmann::json::object();
  nlohmann::json kept = nlohmann::json::object();
  for (const auto& [key, at] : j.items())
    if (!prefix.empty() && key.rfind(prefix, 0) != 0) kept[key] = at;
  const std::string text = kept.dump();
  editSettings(document_, history_, "Label Positions", [&](PersistentSettings& s) { s.labelPlacements = text; });
  return Status::success();
}

Status Modeler::clearVicinityMap() {
  if (document_.settings().vicinityMap == "{}") return Status::success();
  editSettings(document_, history_, "Vicinity Map", [&](PersistentSettings& s) { s.vicinityMap = "{}"; });
  return Status::success();
}

Status Modeler::setPermitConfirmation(int stage, bool confirmed, const std::string& by, const std::string& note,
                                      const std::string& on) {
  if (stage < 1 || stage > 12) return Status::failure("工程は 1〜12 です");
  nlohmann::json all = nlohmann::json::parse(document_.settings().permitConfirmations, nullptr, false);
  if (!all.is_object()) all = nlohmann::json::object();
  const std::string key = std::to_string(stage);
  if (!confirmed) {
    if (!all.contains(key)) return Status::success();
    all.erase(key);
  } else {
    if (!oneLine(by, 100) || !oneLine(note, 600)) return Status::failure("確認した人・メモは1行です");
    std::string date = on;
    if (date.empty()) {
      const std::time_t now = std::time(nullptr);
      std::tm local{};
#ifdef _WIN32
      localtime_s(&local, &now);
#else
      localtime_r(&now, &local);
#endif
      char buffer[16];
      std::strftime(buffer, sizeof buffer, "%Y-%m-%d", &local);
      date = buffer;
    }
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') return Status::failure("確認日は YYYY-MM-DD で入れます");
    const auto rows = permitChecks(document_, stage);
    nlohmann::json printed = nlohmann::json::object();
    for (const auto& [item, print] : permitRowFingerprints(rows)) printed[item] = print;
    nlohmann::json record = {{"fingerprint", permitStageFingerprint(rows)}, {"rows", printed}, {"on", date}};
    if (!by.empty()) record["by"] = by;
    if (!note.empty()) record["note"] = note;
    all[key] = record;
  }
  const std::string text = all.dump();
  editSettings(document_, history_, confirmed ? "Confirm Permit Stage" : "Clear Permit Confirmation",
               [&](PersistentSettings& s) { s.permitConfirmations = text; });
  return Status::success();
}

Status Modeler::setSiteBoundary(const std::optional<SiteBoundary>& boundary) {
  if (boundary) {
    if (boundary->source.empty()) return Status::failure("敷地境界の確認資料を入力します");
    const auto geometry = document_.siteBoundaryGeometry(boundary->outline);
    if (!geometry) return Status::failure(geometry.error());
  }
  editSettings(document_, history_, "Site Boundary", [&](PersistentSettings& s) {
    auto next = boundary;
    if (next) {
      const bool sameOutline = s.siteBoundary && s.siteBoundary->outline == next->outline;
      next->road = sameOutline ? s.siteBoundary->road : std::nullopt;
      next->otherRoads = sameOutline ? s.siteBoundary->otherRoads : std::vector<SiteRoad>{};
      next->ground = sameOutline ? s.siteBoundary->ground : std::nullopt;
    }
    s.siteBoundary = std::move(next);
  });
  return Status::success();
}

Status Modeler::setSiteRoad(const std::array<gp_Pnt, 2>& edge, SiteRoad road, bool another) {
  if (road.source.empty() || !std::isfinite(road.widthMm) || !std::isfinite(road.frontageMm) ||
      road.widthMm < 0 || road.frontageMm < 0 || (road.surfaceZ && !std::isfinite(*road.surfaceZ)))
    return Status::failure("道路の根拠と、確認できた寸法を入力します");
  // Lane lawsafe1: millimetres given for metres (4000 m read as 「12 m 以上」, 法第52条第2項 not applied).
  if (road.widthMm > 200e3 || road.frontageMm > 10000e3)
    return Status::failure("道路の幅員は 200 m まで、接道長は 10,000 m までです。単位（m）を確かめて入れ直します");
  const auto& boundary = document_.settings().siteBoundary;
  if (!boundary) return Status::failure("先に敷地境界を指定します");
  const auto geometry = document_.siteBoundaryGeometry(boundary->outline);
  if (!geometry) return Status::failure(geometry.error());
  const auto match = geometry->matchEdge(edge[0], edge[1]);
  if (!match) return Status::failure("敷地境界の外周の辺を1本選びます");
  const gp_Trsf toLocal = document_.worldTransform(*document_.find(boundary->outline)).Inverted();
  for (std::size_t i = 0; i < match->size(); ++i) {
    const gp_Pnt p = (*match)[i].Transformed(toLocal);
    road.localEdge[i] = {p.X(), p.Y(), p.Z()};
  }
  const auto sameEdge = [&](const SiteRoad& other) {
    const auto near = [](const std::array<double, 3>& p, const std::array<double, 3>& q) {
      return std::hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]) <= tolerance::kLinear;
    };
    const auto& a = other.localEdge;
    const auto& b = road.localEdge;
    return (near(a[0], b[0]) && near(a[1], b[1])) || (near(a[0], b[1]) && near(a[1], b[0]));
  };
  editSettings(document_, history_, "Site Road", [&](PersistentSettings& s) {
    auto& site = *s.siteBoundary;
    // A road is on one edge only: the one given replaces whatever other road was on its edge.
    site.otherRoads.erase(std::remove_if(site.otherRoads.begin(), site.otherRoads.end(), sameEdge), site.otherRoads.end());
    if (another && site.road && !sameEdge(*site.road)) site.otherRoads.push_back(road);
    else site.road = road;
  });
  return Status::success();
}

void Modeler::clearSiteRoad() {
  const auto& site = document_.settings().siteBoundary;
  if (!site || (!site->road && site->otherRoads.empty())) return;
  editSettings(document_, history_, "Clear Site Road", [](PersistentSettings& s) {
    s.siteBoundary->road.reset();
    s.siteBoundary->otherRoads.clear();
  });
}

Status Modeler::clearSiteRoadAt(const std::array<gp_Pnt, 2>& edge) {
  const auto& boundary = document_.settings().siteBoundary;
  if (!boundary) return Status::failure("先に敷地境界を指定します");
  const auto geometry = document_.siteBoundaryGeometry(boundary->outline);
  if (!geometry) return Status::failure(geometry.error());
  const auto match = geometry->matchEdge(edge[0], edge[1]);
  if (!match) return Status::failure("敷地境界の外周の辺を1本選びます");
  const auto roads = document_.siteRoadEdges(*geometry);
  const auto found = std::find_if(roads.begin(), roads.end(), [&](const SiteRoadEdge& r) {
    return r.edge[0].Distance((*match)[0]) <= tolerance::kLinear && r.edge[1].Distance((*match)[1]) <= tolerance::kLinear;
  });
  if (found == roads.end()) return Status::failure("その辺に道路はありません");
  const bool first = found->first;
  const auto index = first ? std::size_t{0} : static_cast<std::size_t>(found->road - boundary->otherRoads.data());
  editSettings(document_, history_, "Clear Site Road", [&](PersistentSettings& s) {
    auto& site = *s.siteBoundary;
    if (first) {
      site.road.reset();
      if (!site.otherRoads.empty()) {
        site.road = site.otherRoads.front();
        site.otherRoads.erase(site.otherRoads.begin());
      }
    } else if (index < site.otherRoads.size()) {
      site.otherRoads.erase(site.otherRoads.begin() + static_cast<std::ptrdiff_t>(index));
    }
  });
  return Status::success();
}

Status Modeler::setSiteGround(SiteGround ground, ObjectId building, bool confirmedPlacement) {
  const auto report = document_.siteGroundReport(ground);
  if (!report) return Status::failure(report.error());
  if (!ground.zones.empty())  // A4-1
    if (const auto zones = groundZones(*report, ground.zones); !zones) return Status::failure(zones.error());
  const auto& previous = document_.settings().siteBoundary->ground;
  if (previous) {
    const ObjectId linked = previous->placement ? previous->placement->building : ObjectId{};
    if (building.empty()) building = linked;
    if ((building != linked || !document_.checkSiteGroundPlacement(*previous)) &&
        !confirmedPlacement) return Status::failure("接地外周・測点と建物の現在位置を照合して確定します");
  }
  ground.placement.reset();
  if (!building.empty()) {
    const auto current = document_.siteGroundBuildingPlacement(ground.outline, building);
    if (!current) return Status::failure(current.error());
    ground.placement = *current;
  }
  editSettings(document_, history_, "Site Ground", [&](PersistentSettings& s) { s.siteBoundary->ground = std::move(ground); });
  return Status::success();
}

Status Modeler::setSiteGroundZones(std::vector<SiteGroundZone> zones) {
  const auto& site = document_.settings().siteBoundary;
  if (!site || !site->ground) return Status::failure("先に建物の接地外周と測点の高さを入力します");
  if (!zones.empty()) {
    const auto report = document_.siteGroundReport(*site->ground);
    if (!report) return Status::failure(report.error());
    if (const auto checked = groundZones(*report, zones); !checked) return Status::failure(checked.error());
  }
  if (zones == site->ground->zones) return Status::success();
  editSettings(document_, history_, "Site Ground Zones", [&](PersistentSettings& s) { s.siteBoundary->ground->zones = std::move(zones); });
  return Status::success();
}

void Modeler::clearSiteGround() {
  if (!document_.settings().siteBoundary || !document_.settings().siteBoundary->ground) return;
  editSettings(document_, history_, "Clear Site Ground", [](PersistentSettings& s) { s.siteBoundary->ground.reset(); });
}

Status Modeler::setConstructionOverrides(const std::string& system, const std::string& patch) {
  try {
    construction::validateOverrides(system, patch);
    editSettings(document_, history_, "Construction Defaults", [&](PersistentSettings& s) {
      s.constructionOverrides[system] = patch;
    });
    return Status::success();
  } catch (const std::exception& e) {
    return Status::failure(e.what());
  }
}

void Modeler::setTagVisible(const std::string& tag, bool visible) {
  editSettings(document_, history_, visible ? "Show Tag" : "Hide Tag", [&](PersistentSettings& s) {
    if (visible) {
      s.hiddenTags.erase(tag);
    } else {
      s.hiddenTags.insert(tag);
    }
  });
}

void Modeler::setSectionVisible(bool visible) {
  editSettings(document_, history_, visible ? "Show Section Cuts" : "Hide Section Cuts", [&](PersistentSettings& s) {
    s.sectionDisplay.cuts = visible;
    if (visible && !s.sections.empty() && std::none_of(s.sections.begin(), s.sections.end(), [](const auto& p) { return p.active; }))
      s.sections.back().active = true;
  });
}

void Modeler::updateSection(std::size_t index, const SectionPlane& plane) {
  if (index >= document_.settings().sections.size()) return;
  double length = 0;
  for (int i = 0; i < 3; ++i) {
    if (!std::isfinite(plane.origin[i]) || !std::isfinite(plane.normal[i])) return;
    length += plane.normal[i] * plane.normal[i];
  }
  if (!std::isfinite(length) || length < 1e-20) return;
  editSettings(document_, history_, "Edit Section", [&](PersistentSettings& s) {
    if (plane.active) for (auto& p : s.sections) p.active = false;
    s.sections[index] = plane;
  });
}

void Modeler::activateSection(std::size_t index) {
  if (index >= document_.settings().sections.size()) return;
  editSettings(document_, history_, "Activate Section", [&](PersistentSettings& s) {
    for (std::size_t i = 0; i < s.sections.size(); ++i) s.sections[i].active = i == index;
    s.sectionDisplay.cuts = true;
  });
}

bool Modeler::setSectionDrawing(std::size_t index, bool drawing) {
  if (index >= document_.settings().sections.size()) return false;
  if (document_.settings().sections[index].drawing == drawing) return true;
  editSettings(document_, history_, drawing ? "Section In The Drawing Set" : "Section Out Of The Drawing Set",
               [&](PersistentSettings& s) { s.sections[index].drawing = drawing; });
  return true;
}

void Modeler::setSectionPlanesVisible(bool visible) {
  editSettings(document_, history_, "Section Plane Visibility", [&](PersistentSettings& s) {
    s.sectionDisplay.planes = visible;
  });
}

void Modeler::setSectionFillVisible(bool visible) {
  editSettings(document_, history_, "Section Fill Visibility", [&](PersistentSettings& s) { s.sectionDisplay.fill = visible; });
}

void Modeler::removeSection(std::size_t index) {
  if (index >= document_.settings().sections.size()) return;
  editSettings(document_, history_, "Delete Section", [&](PersistentSettings& s) {
    s.sections.erase(s.sections.begin() + index);
  });
}

bool Modeler::sectionVisible() const {
  if (!document_.settings().sectionDisplay.cuts) return false;
  for (const SectionPlane& p : document_.settings().sections) {
    if (p.active) return true;
  }
  return false;
}

void Modeler::clearSections() {
  editSettings(document_, history_, "Clear Sections", [](PersistentSettings& s) { s.sections.clear(); });
}

std::vector<std::string> Modeler::tags() const {
  std::set<std::string> all;
  for (const Object& o : document_.objects()) all.insert(o.layer);
  for (const std::string& t : document_.settings().hiddenTags) all.insert(t);
  return {all.begin(), all.end()};
}

void Modeler::setSection(const std::optional<SectionPlane>& plane) {
  editSettings(document_, history_, plane ? "Section" : "Hide Section", [&](PersistentSettings& s) {
    for (SectionPlane& p : s.sections) p.active = false;
    if (plane) {
      SectionPlane p = *plane;
      if (p.name.empty()) p.name = "Section " + std::to_string(s.sections.size() + 1);
      p.active = true;
      s.sectionDisplay.planes = true;
      s.sectionDisplay.cuts = true;
      s.sections.push_back(p);
    }
  });
}

Result<ObjectId> Modeler::createPolygon(const std::vector<gp_Pnt>& points, const std::string& name) {
  Object o;
  o.name = name.empty() ? uniqueName("Face") : name;
  // On a solid's face, face outwards like it (see faceFromLoop).
  std::vector<gp_Pnt> pts = points;
  if (auto face = geom::makePolygonFace(pts);
      face && facesIntoSolid(face.value(), activeGroup_)) {
    std::reverse(pts.begin(), pts.end());
  }
  o.recipe.base = PolygonProfile{pts};
  return addProfile(std::move(o), "Face");
}

Result<ObjectId> Modeler::createPolyline(const std::vector<gp_Pnt>& points,
                                         const std::string& name) {
  Object o;
  o.name = name.empty() ? uniqueName("Line") : name;
  o.recipe.base = PolylineCurve{points};
  return addObject(std::move(o), "Line");
}

Result<ObjectId> Modeler::importShape(const TopoDS_Shape& shape, const std::string& name,
                                      const std::string& source) {
  Object o;
  o.name = name.empty() ? uniqueName("Imported") : name;
  o.recipe.base = ImportedShape{shape, source};
  return addObject(std::move(o), "Import");
}

// --- editing --------------------------------------------------------------------

Result<PushPullResult> Modeler::pushPull(const ObjectId& id, const TopoDS_Face& worldFace,
                                         double distance, bool keepStartFace) {
  lastJoins_ = JoinFollow{};
  const Object* current = document_.find(id);
  if (!current) return Result<PushPullResult>::failure("Object not found");
  if (current->kind() == ObjectKind::Instance) {
    return Result<PushPullResult>::failure(
        "Component instances cannot be pushed/pulled; edit the definition or explode it");
  }
  if (!std::isfinite(distance) || std::abs(distance) < tolerance::kMinDimension) {
    return Result<PushPullResult>::failure("Distance must be non-zero");
  }
  // An open shape (faces drawn edge to edge, or a solid with faces
  // deleted): the face moves out with side faces back to where it was, as
  // on a SketchUp surface; closing it makes a solid.
  if (current->kind() == ObjectKind::Shell ||
      (current->kind() == ObjectKind::Face && current->shape.ShapeType() != TopAbs_FACE)) {
    // Ctrl (SketchUp: keep the starting face): a volume of its own instead.
    if (keepStartFace) return volumeFromOpenFace(id, worldFace, distance);
    Object object = *current;
    const TopoDS_Face face =
        TopoDS::Face(worldFace.Moved(TopLoc_Location(document_.worldTransform(object).Inverted())));
    if (!geom::planarFaceNormal(face)) {
      return Result<PushPullResult>::failure("Curved faces of open shapes cannot be pushed/pulled (only flat ones)");
    }
    auto ref = geom::FaceRef::identify(face);
    if (!ref) return Result<PushPullResult>::failure(ref.error());
    object.recipe.modifiers.push_back(PushPullOp{ref.value(), distance});
    const std::string key = opKey(object.recipe.modifiers.size() - 1);
    const Status committed = commitModified(std::move(object), "Push/Pull");
    if (!committed) return Result<PushPullResult>::failure(committed.message());
    return PushPullResult{id, key};
  }
  Object object = *current;
  const gp_Trsf world = document_.worldTransform(object);
  const TopoDS_Face face = TopoDS::Face(worldFace.Moved(TopLoc_Location(world.Inverted())));
  const auto pickedNormal = geom::planarFaceNormal(face);
  // docs/lanes/corners.md: a wall's end, side or top face: its length, thickness or height.
  if (pickedNormal && !keepStartFace && attributeOf(object, "kind") == "wall")
    if (auto asWall = pushPullWall(*current, worldFace, distance)) return *asWall;
  // A member's end face pushed / pulled along it: its length, kept as the
  // member's own parameter (docs/40). Only when the member then rebuilds;
  // otherwise as any other face.
  if (const auto* member = std::get_if<LinearMember>(&object.recipe.base); member && pickedNormal && !keepStartFace) {
    const gp_Vec along(member->start, member->end);
    gp_Pln plane;
    if (along.Magnitude() > tolerance::kMinDimension && pickedNormal->IsParallel(gp_Dir(along), 1e-9) &&
        geom::isPlanarFace(face, &plane)) {
      Object longer = object;
      auto& m = std::get<LinearMember>(longer.recipe.base);
      const gp_Vec move = gp_Vec(*pickedNormal) * distance;
      bool atEnd = plane.Distance(member->end) < tolerance::kLinear;
      bool atStart = !atEnd && plane.Distance(member->start) < tolerance::kLinear;
      if (atEnd) m.end.Translate(move);
      if (atStart) m.start.Translate(move);
      if ((atEnd || atStart) && m.start.Distance(m.end) >= tolerance::kMinDimension &&
          gp_Vec(m.start, m.end).Dot(along) > 0 && commitModified(std::move(longer), "Push/Pull")) {
        return PushPullResult{id, "length"};
      }
    }
  }
  if (!pickedNormal) {
    if (object.kind() != ObjectKind::Solid) {
      return Result<PushPullResult>::failure("Only planar faces of profiles can be pushed/pulled");
    }
    std::string curvedKey;
    // One part of a divided cylinder / cone (a line drawn across it): only
    // that part moves, with a step to the rest (SketchUp).
    bool part = false;
    for (TopExp_Explorer e(object.shape, TopAbs_FACE); e.More() && !part; e.Next()) {
      const TopoDS_Face other = TopoDS::Face(e.Current());
      part = other.TShape() != face.TShape() && geom::sameSurface(other, face);  // (face is moved here)
    }
    if (part) {
      const auto ref = geom::SurfaceRef::fromFace(face);
      if (!ref) return Result<PushPullResult>::failure(ref.error());
      object.recipe.modifiers.push_back(OffsetFaceOp{ref.value(), distance, true});
      curvedKey = opKey(object.recipe.modifiers.size() - 1);
    } else if (auto* circle = std::get_if<CircleProfile>(&object.recipe.base);  // a circle's side: its radius
        circle && object.recipe.modifiers.size() == 1 &&
        std::holds_alternative<ExtrudeOp>(object.recipe.modifiers.front()) &&
        BRepAdaptor_Surface(face).GetType() == GeomAbs_Cylinder) {
      circle->radius += distance;
      curvedKey = "radius";
    } else {
      // Any other curved face: parametric offset of that face.
      const auto ref = geom::SurfaceRef::fromFace(face);
      if (!ref) return Result<PushPullResult>::failure(ref.error());
      object.recipe.modifiers.push_back(OffsetFaceOp{ref.value(), distance});
      curvedKey = opKey(object.recipe.modifiers.size() - 1);
    }
    const Status committed = commitModified(object, "Push/Pull");
    if (!committed) return Result<PushPullResult>::failure(committed.message());
    return PushPullResult{id, curvedKey};
  }

  // A face painted on its own moves with it (docs/11_materials.md).
  {
    gp_Trsf shift;
    shift.SetTranslation(gp_Vec(*pickedNormal) * distance);
    for (FaceMaterial& fm : object.faceMaterials) {
      if (!fm.plane) continue;
      const std::vector<TopoDS_Face> on = fm.facesIn(object.shape);
      if (std::any_of(on.begin(), on.end(), [&](const TopoDS_Face& f) { return f.TShape() == face.TShape(); })) {
        fm.plane = fm.plane->transformed(shift);
      }
    }
  }

  auto& mods = object.recipe.modifiers;
  const RegenContext context = document_.regenContext();
  std::string key;

  if (object.kind() == ObjectKind::Face) {
    // Profile face -> parametric extrusion.
    const auto profileNormal = geom::planarFaceNormal(TopoDS::Face(object.shape));
    if (!profileNormal) return Result<PushPullResult>::failure("Profile is not planar");
    const double sign = profileNormal->Dot(*pickedNormal) >= 0 ? 1.0 : -1.0;
    mods.push_back(ExtrudeOp{distance * sign});
    key = opKey(mods.size() - 1);
    // A profile drawn on a face of another solid cuts into it or grows it,
    // as in SketchUp (parametric Boolean, one undo step).
    if (auto merged = mergeIntoHost(*current, object, key)) return *merged;
    if (auto joined = joinTouching(*current, object, key)) return *joined;
  } else if (object.kind() == ObjectKind::Solid) {
    // Pulling the cap of a solid whose last step is an extrusion edits the
    // extrusion distance instead of adding a new operation.
    bool isCap = false;
    if (!mods.empty() && std::holds_alternative<ExtrudeOp>(mods.back())) {
      auto& extrude = std::get<ExtrudeOp>(mods.back());
      Recipe before{object.recipe.base, {mods.begin(), mods.end() - 1}};
      const auto profile = regenerate(before, context);
      gp_Pnt profileCentroid, pickedCentroid;
      std::optional<gp_Dir> profileNormal;
      if (profile && !profile->IsNull() && profile->ShapeType() == TopAbs_FACE) {
        profileNormal = geom::planarFaceNormal(TopoDS::Face(profile.value()));
      }
      if (profileNormal && faceCentroid(profile.value(), profileCentroid) &&
          faceCentroid(face, pickedCentroid)) {
        const double sign = extrude.distance >= 0 ? 1.0 : -1.0;
        const gp_Dir capNormal = sign > 0 ? *profileNormal : profileNormal->Reversed();
        const double offset = gp_Vec(profileCentroid, pickedCentroid).Dot(gp_Vec(*profileNormal));
        isCap = pickedNormal->Angle(capNormal) < 1e-6 &&
                std::abs(offset - extrude.distance) < 1e-3;
        if (isCap) {
          extrude.distance += sign * distance;
          key = opKey(mods.size() - 1);
        }
      }
    }
    if (!isCap) {
      auto ref = geom::FaceRef::identify(face);
      if (!ref) return Result<PushPullResult>::failure(ref.error());
      mods.push_back(PushPullOp{ref.value(), distance});
      key = opKey(mods.size() - 1);
    }
  } else {
    return Result<PushPullResult>::failure("Push/pull needs a face or a solid");
  }

  const Status committed = commitModified(std::move(object), "Push/Pull");
  if (!committed) return Result<PushPullResult>::failure(committed.message());
  return PushPullResult{id, key};
}

Result<PushPullResult> Modeler::volumeFromOpenFace(const ObjectId& id, const TopoDS_Face& worldFace,
                                                   double distance) {
  using R = Result<PushPullResult>;
  const Object* shell = document_.find(id);
  if (!shell) return R::failure("Object not found");
  if (shell->locked) return R::failure("The object is locked");
  const auto normal = geom::planarFaceNormal(worldFace);
  if (!normal) {
    return R::failure("Only flat faces of an open shape can be pushed/pulled into a volume (this face is curved)");
  }
  // The face as it is in the open shape (its orientation is the shape's
  // outside): the volume grows that way for a positive distance.
  TopTools_IndexedMapOfShape faces;
  TopExp::MapShapes(document_.worldShape(*shell), TopAbs_FACE, faces);
  int index = faces.FindIndex(worldFace);
  for (int i = 1; i <= faces.Extent() && index == 0; ++i) {
    if (faces(i).TShape() == worldFace.TShape()) index = i;
  }
  if (index == 0) return R::failure("The face is not part of this open shape (select it again)");
  const TopoDS_Face face = TopoDS::Face(faces(index));
  const auto outward = geom::planarFaceNormal(face);
  if (!outward) return R::failure("The face is not flat");

  // The new volume: a profile from the face, extruded (the distance stays
  // editable, as for any push/pull). It is an object of its own beside the
  // open shape: a solid, the shape stays open.
  Object volume;
  volume.id = generateObjectId();
  volume.name = uniqueName("Volume");
  volume.parent = shell->parent;
  volume.layer = shell->layer;
  volume.color = shell->color;
  volume.material = shell->material;
  const gp_Trsf toParent = document_.parentTransform(*shell).Inverted();
  TopoDS_Face profile = TopoDS::Face(BRepBuilderAPI_Copy(face).Shape());
  profile = TopoDS::Face(profile.Moved(TopLoc_Location(toParent)));
  volume.recipe.base = ImportedShape{profile, "Face of " + shell->name};
  // The profile's own normal decides the extrusion side: follow the face's
  // outside for a positive distance.
  const auto profileNormal = geom::planarFaceNormal(profile);
  const double sign = profileNormal && profileNormal->Transformed(document_.parentTransform(*shell)).Dot(*outward) < 0
                          ? -1.0
                          : 1.0;
  volume.recipe.modifiers.push_back(ExtrudeOp{distance * sign});
  const std::string key = opKey(volume.recipe.modifiers.size() - 1);
  if (const Status built = rebuild(volume, document_.regenContext()); !built) {
    return R::failure("No volume can be made from this face: " + built.message());
  }
  if (volume.kind() != ObjectKind::Solid) return R::failure("No closed volume can be made from this face");

  // The face itself becomes the volume's face: taken out of the open shape
  // so that no two faces lie on top of each other. The shape keeps all its
  // other faces and stays open (nothing is filled).
  history_.beginGroup("Push/Pull");
  ChangeSet changes(document_);
  changes.add(volume);
  history_.execute(changes.build("Push/Pull"));
  if (faces.Extent() > 1) {
    if (const Status s = removeFaces(id, {worldFace}); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  } else if (const Status s = remove({id}); !s) {  // it was that face alone
    history_.abortGroup();
    return R::failure(s.message());
  }
  history_.endGroup();
  return PushPullResult{volume.id, key};
}

std::optional<Result<PushPullResult>> Modeler::mergeIntoHost(const Object& profileBefore,
                                                               Object extruded,
                                                               const std::string& key) {
  const TopoDS_Shape profile = document_.worldShape(profileBefore);
  if (profile.IsNull() || profile.ShapeType() != TopAbs_FACE) return std::nullopt;
  const auto profileNormal = geom::planarFaceNormal(TopoDS::Face(profile));
  const auto* extrude = std::get_if<ExtrudeOp>(&extruded.recipe.modifiers.back());
  if (!profileNormal || !extrude) return std::nullopt;
  const gp_Dir direction = extrude->distance >= 0 ? *profileNormal : profileNormal->Reversed();

  std::vector<gp_Pnt> corners;
  for (TopExp_Explorer it(profile, TopAbs_VERTEX); it.More(); it.Next()) {
    corners.push_back(BRep_Tool::Pnt(TopoDS::Vertex(it.Current())));
  }
  gp_Pnt centroid;
  if (!faceCentroid(profile, centroid)) return std::nullopt;
  corners.push_back(centroid);

  for (const Object& host : document_.objects()) {
    if (host.id == profileBefore.id || host.parent != profileBefore.parent ||
        host.kind() != ObjectKind::Solid || !document_.isVisible(host.id)) {
      continue;
    }
    const TopoDS_Shape hostShape = document_.worldShape(host);
    for (TopExp_Explorer it(hostShape, TopAbs_FACE); it.More(); it.Next()) {
      const TopoDS_Face face = TopoDS::Face(it.Current());
      gp_Pln plane;
      const auto n = geom::planarFaceNormal(face);
      if (!n || !geom::isPlanarFace(face, &plane) || !n->IsParallel(*profileNormal, 1e-6)) continue;
      if (plane.Distance(centroid) > 1e-3) continue;
      const bool inside = std::all_of(corners.begin(), corners.end(), [&](const gp_Pnt& p) {
        BRepClass_FaceClassifier classifier(face, p, 1e-3);
        return classifier.State() == TopAbs_IN || classifier.State() == TopAbs_ON;
      });
      if (!inside) continue;

      const bool inward = direction.Dot(*n) < 0;
      Object result;
      result.id = generateObjectId();
      result.parent = host.parent;
      result.name = host.name;
      result.color = host.color;
      result.layer = host.layer;
      BooleanFeature feature;
      feature.kind = inward ? BooleanKind::Subtract : BooleanKind::Union;
      // Operands are placed in the common parent's frame.
      const gp_Trsf toParent = document_.parentTransform(host).Inverted();
      feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(host.recipe),
                                                toParent * document_.worldTransform(host),
                                                host.name});
      rememberShape(feature.operands.back().recipe, host.shape);
      feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(extruded.recipe),
                                                toParent * document_.worldTransform(profileBefore),
                                                profileBefore.name});
      result.recipe.base = std::move(feature);
      if (!rebuild(result, document_.regenContext())) return std::nullopt;  // plain extrusion
      carryMaterials(result, {{&host, toParent * document_.worldTransform(host)},
                              {&profileBefore, toParent * document_.worldTransform(profileBefore)}});

      ChangeSet changes(document_);
      changes.erase(host.id);
      changes.erase(profileBefore.id);
      changes.add(result);
      history_.execute(changes.build(inward ? "Push/Pull (cut)" : "Push/Pull (join)"));
      return Result<PushPullResult>(PushPullResult{result.id, "in1." + key});
    }
  }
  return std::nullopt;
}

std::optional<Result<PushPullResult>> Modeler::joinTouching(const Object& profileBefore, Object extruded,
                                                              const std::string& key) {
  // The new volume where it will be.
  Object built = extruded;
  if (!rebuild(built, document_.regenContext()) || built.kind() != ObjectKind::Solid) return std::nullopt;
  const gp_Trsf profileWorld = document_.worldTransform(profileBefore);
  Bnd_Box reach;
  BRepBndLib::Add(built.shape.Moved(TopLoc_Location(profileWorld)), reach);
  reach.Enlarge(tolerance::kLinear);
  const TopoDS_Shape volume = built.shape.Moved(TopLoc_Location(profileWorld));
  std::vector<const Object*> hosts;
  for (const Object& o : document_.objects()) {
    if (o.id == profileBefore.id || o.parent != profileBefore.parent || o.kind() != ObjectKind::Solid ||
        o.locked || !document_.isVisible(o.id) || document_.worldBounds(o).IsOut(reach)) {
      continue;
    }
    // Joined by a shared face or volume: the two make one solid (along an
    // edge or at a point only, or apart: they stay apart).
    const auto pair = geom::booleanCombine(geom::BooleanOp::Union, {document_.worldShape(o), volume});
    if (pair && pair->ShapeType() == TopAbs_SOLID) hosts.push_back(&o);
  }
  if (hosts.empty()) return std::nullopt;
  // All of them and the volume in one union; only when that is one solid
  // (touching along an edge or at a point only, they stay apart).
  Object result;
  result.id = generateObjectId();
  result.parent = profileBefore.parent;
  result.name = hosts.front()->name;
  result.color = hosts.front()->color;
  result.layer = hosts.front()->layer;
  result.material = hosts.front()->material;
  BooleanFeature feature;
  feature.kind = BooleanKind::Union;
  std::vector<std::pair<const Object*, gp_Trsf>> inputs;
  for (const Object* host : hosts) {
    const gp_Trsf at = document_.parentTransform(*host).Inverted() * document_.worldTransform(*host);
    feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(host->recipe), at, host->name});
    rememberShape(feature.operands.back().recipe, host->shape);
    inputs.emplace_back(host, at);
  }
  const gp_Trsf profileAt = document_.parentTransform(profileBefore).Inverted() * profileWorld;
  feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(extruded.recipe), profileAt,
                                            profileBefore.name});
  inputs.emplace_back(&profileBefore, profileAt);
  result.recipe.base = std::move(feature);
  if (!rebuild(result, document_.regenContext()) || result.shape.ShapeType() != TopAbs_SOLID) return std::nullopt;
  carryMaterials(result, inputs);
  ChangeSet changes(document_);
  for (const Object* host : hosts) changes.erase(host->id);
  changes.erase(profileBefore.id);
  changes.add(result);
  history_.execute(changes.build("Push/Pull (join)"));
  return Result<PushPullResult>(PushPullResult{result.id, "in" + std::to_string(hosts.size()) + "." + key});
}

Result<PushPullResult> Modeler::extrude(const ObjectId& id, double distance) {
  const Object* current = document_.find(id);
  if (!current) return Result<PushPullResult>::failure("Object not found");
  if (current->kind() != ObjectKind::Face) {
    return Result<PushPullResult>::failure("Only profile faces can be extruded");
  }
  Object object = *current;
  object.recipe.modifiers.push_back(ExtrudeOp{distance});
  const std::string key = opKey(object.recipe.modifiers.size() - 1);
  const Status committed = commitModified(std::move(object), "Extrude");
  if (!committed) return Result<PushPullResult>::failure(committed.message());
  return PushPullResult{id, key};
}

Result<PushPullResult> Modeler::offset(const ObjectId& id, double distance) {
  const Object* current = document_.find(id);
  if (!current) return Result<PushPullResult>::failure("Object not found");
  if (current->kind() != ObjectKind::Face) {
    return Result<PushPullResult>::failure("Only planar profile faces can be offset");
  }
  Object object = *current;
  object.id = generateObjectId();
  object.name = uniqueName("Offset");
  object.recipe.modifiers.push_back(OffsetOp{distance});
  const std::string key = opKey(object.recipe.modifiers.size() - 1);
  // The two outlines divide the plane (SketchUp): inwards, the original
  // face becomes the frame around the new one; outwards, the new face is
  // the frame around the original. Either can be pushed / pulled alone.
  history_.beginGroup("Offset");
  auto added = addObject(std::move(object), "Offset");
  if (!added) {
    history_.abortGroup();
    return Result<PushPullResult>::failure(added.error());
  }
  punchHole(distance < 0 ? added.value() : id);
  if (auto settled = settleOverlaps({added.value()}); !settled) {
    history_.abortGroup();
    return Result<PushPullResult>::failure(settled.error());
  }
  history_.endGroup();
  return PushPullResult{added.value(), key};
}

Result<ObjectId> Modeler::offsetSolidFace(const ObjectId& id, const TopoDS_Face& worldFace,
                                          double distance) {
  const Object* owner = document_.find(id);
  if (!owner) return Result<ObjectId>::failure("Object not found");
  if (owner->kind() != ObjectKind::Solid) return Result<ObjectId>::failure("Not a solid");
  if (distance < 0) {
    // Inwards: drawn onto the face, which is divided into frame and inner
    // face (parametric InsetOp on the solid; the distance stays editable).
    const TopoDS_Face local =
        TopoDS::Face(worldFace.Moved(TopLoc_Location(document_.worldTransform(*owner).Inverted())));
    auto ref = geom::FaceRef::identify(local);
    if (!ref) return Result<ObjectId>::failure(ref.error());
    Object object = *owner;
    object.recipe.modifiers.push_back(InsetOp{ref.value(), distance});
    const Status s = commitModified(std::move(object), "Offset");
    if (!s) return Result<ObjectId>::failure(s.message());
    return id;
  }
  auto face = geom::offsetFace(worldFace, distance);
  if (!face) return Result<ObjectId>::failure(face.error());
  // Outwards the outline leaves the face: a new face of its own in the
  // owner's group, expressed in that group's frame (committed directly: it
  // must not be re-homed into another group).
  Object o;
  o.id = generateObjectId();
  o.name = uniqueName("Offset");
  o.parent = owner->parent;
  const gp_Trsf toParent = document_.parentTransform(*owner).Inverted();
  o.recipe.base = ImportedShape{face->Moved(TopLoc_Location(toParent)), "Offset of " + owner->name};
  const Status built = rebuild(o, document_.regenContext());
  if (!built) return Result<ObjectId>::failure(built.message());
  history_.execute(Command{"Offset", {ObjectDelta{o.id, std::nullopt, o, std::nullopt}}, {}});
  return o.id;
}

namespace {
Status openingsStillInside(const Document& document, const Object& before, const Object& after);  // below, with the walls
}

Status Modeler::setParameter(const ObjectId& id, const std::string& key, double value) {
  const Object* current = document_.find(id);
  if (!current) return Status::failure("Object not found");
  Object object = *current;
  std::string label = key;
  for (const Parameter& p : doc::parameters(object.recipe)) {
    if (p.key == key) label = p.label;
  }
  const Status changed = doc::setParameter(object.recipe, key, value);
  if (!changed) return changed;
  const Status built = rebuild(object, document_.regenContext());
  if (!built) return built;
  if (const Status inside = openingsStillInside(document_, *current, object); !inside) return inside;
  // A profile that cuts a hole into a face around it (drawn inside it, or
  // offset inwards): the hole follows its new size, in the same step.
  ChangeSet changes(document_);
  if (current->kind() == ObjectKind::Face) {
    const std::string before = describe(current->recipe);
    for (const Object& o : document_.objects()) {
      if (o.id == id || o.parent != current->parent) continue;
      Object host = o;
      bool follows = false;
      for (Modifier& m : host.recipe.modifiers) {
        auto* hole = std::get_if<HoleOp>(&m);
        if (!hole || hole->outline.name != current->name || !hole->outline.recipe ||
            describe(*hole->outline.recipe) != before) {
          continue;
        }
        hole->outline.recipe = std::make_shared<const Recipe>(object.recipe);
        follows = true;
      }
      if (!follows) continue;
      if (const Status s = rebuild(host, document_.regenContext()); !s) {
        return Status::failure("The face around it cannot take the new size: " + s.message());
      }
      changes.modify(host);
    }
  }
  changes.modify(object);
  history_.execute(changes.build("Edit " + label));
  return Status::success();
}

namespace {
template <class Fn>
Status modifyAttribute(Document& document, CommandStack& history, const ObjectId& id,
                       const std::string& name, Fn&& fn) {
  const Object* current = document.find(id);
  if (!current) return Status::failure("Object not found");
  Object object = *current;
  fn(object);
  history.execute(Command{name, {ObjectDelta{id, *current, object, document.indexOf(id)}}, {}});
  return Status::success();
}
}  // namespace

Status Modeler::rename(const ObjectId& id, const std::string& name) {
  if (name.empty()) return Status::failure("Name must not be empty");
  return modifyAttribute(document_, history_, id, "Rename", [&](Object& o) { o.name = name; });
}

Status Modeler::setVisible(const ObjectId& id, bool visible) {
  return modifyAttribute(document_, history_, id, visible ? "Show" : "Hide",
                         [&](Object& o) { o.visible = visible; });
}

Status Modeler::hide(const std::vector<ObjectId>& ids) {
  if (ids.empty()) return Status::failure("Nothing selected");
  ChangeSet changes(document_);
  for (const ObjectId& id : topmost(ids)) {
    const Object* o = document_.find(id);
    if (!o) return Status::failure("Object not found");
    if (!o->visible) continue;
    Object changed = *o;
    changed.visible = false;
    changes.modify(changed);
  }
  history_.execute(changes.build("Hide"));
  return Status::success();
}

Status Modeler::unhideAll() {
  ChangeSet changes(document_);
  bool any = false;
  for (const Object& o : document_.objects()) {
    if (o.visible) continue;
    Object changed = o;
    changed.visible = true;
    changes.modify(changed);
    any = true;
  }
  if (!any) return Status::failure("Nothing is hidden");
  history_.execute(changes.build("Unhide All"));
  return Status::success();
}

Status Modeler::setLayer(const ObjectId& id, const std::string& layer) {
  if (layer.empty()) return Status::failure("Tag must not be empty");
  return modifyAttribute(document_, history_, id, "Set Tag", [&](Object& o) { o.layer = layer; });
}

Status Modeler::setAttribute(const std::vector<ObjectId>& ids, const std::string& key, const std::string& value) {
  if (key.empty()) return Status::failure("Attribute name must not be empty");
  if (ids.empty()) return Status::failure("Nothing selected");
  ChangeSet changes(document_);
  bool any = false;
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    Object o = *current;
    if (value.empty()) {
      o.attributes.erase(key);
    } else {
      o.attributes[key] = value;
    }
    if (o.attributes == current->attributes) continue;
    changes.modify(o);
    any = true;
  }
  if (any) history_.execute(changes.build("Set Attribute"));
  return Status::success();
}

Status Modeler::setAttributeValues(const std::string& key, const std::vector<std::pair<ObjectId, std::string>>& values) {
  if (key.empty()) return Status::failure("Attribute name must not be empty");
  if (values.empty()) return Status::failure("Nothing selected");
  ChangeSet changes(document_);
  std::map<ObjectId, Object> changed;
  for (const auto& [id, value] : values) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    auto it = changed.find(id);
    if (it == changed.end()) it = changed.emplace(id, *current).first;
    if (value.empty()) it->second.attributes.erase(key);
    else it->second.attributes[key] = value;
  }
  bool any = false;
  for (const auto& [id, o] : changed) {
    if (o.attributes == document_.find(id)->attributes) continue;
    changes.modify(o);
    any = true;
  }
  if (any) history_.execute(changes.build("Set Attribute"));
  return Status::success();
}

Status Modeler::setColor(const ObjectId& id, const Color& color) { return paint({id}, color); }

Status Modeler::paint(const std::vector<ObjectId>& ids, const Color& color) {
  for (const ObjectId& id : ids) {
    if (!document_.find(id)) return Status::failure("Object not found");
  }
  ChangeSet changes(document_);
  const std::string material = changes.colorMaterialFor(color);
  bool any = false;
  for (const ObjectId& id : topmost(ids)) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (current->material == material) continue;
    Object o = *current;
    o.material = material;
    changes.modify(o);
    any = true;
  }
  if (!any) return Status::success();
  history_.execute(changes.build("Paint"));
  return Status::success();
}

// --- materials ---------------------------------------------------------------------

Result<std::string> Modeler::createMaterial(const std::string& name, const Color& color) {
  if (name.empty()) return Result<std::string>::failure("Name must not be empty");
  Material m;
  m.id = "mat-" + generateObjectId();
  m.name = name;
  m.color = color;
  ChangeSet changes(document_);
  changes.putMaterial(m);
  history_.execute(changes.build("New Material"));
  return m.id;
}

namespace {

Status checkMaterial(const Document& document, const Material& m) {
  if (m.name.empty()) return Status::failure("Name must not be empty");
  auto unit = [](double v) { return std::isfinite(v) && v >= 0.0 && v <= 1.0; };
  if (!unit(m.color.r) || !unit(m.color.g) || !unit(m.color.b)) return Status::failure("Colour components go from 0 to 1");
  if (!unit(m.opacity)) return Status::failure("Opacity goes from 0 to 1");
  if (!unit(m.metallic) || !unit(m.roughness) || !unit(m.reflectance)) {
    return Status::failure("Metallic, roughness and reflectance go from 0 to 1");
  }
  if (m.texture) {
    if (!document.findImage(m.texture->image)) return Status::failure("The texture picture is not in the document");
    if (!(m.texture->width > tolerance::kMinDimension) || !(m.texture->height > tolerance::kMinDimension)) {
      return Status::failure("The texture size must be positive");
    }
  }
  return Status::success();
}

}  // namespace

Status Modeler::editMaterial(const Material& changed, bool continuing) {
  const Material* current = document_.findMaterial(changed.id);
  if (!current) return Status::failure("Unknown material " + changed.id);
  if (const Status ok = checkMaterial(document_, changed); !ok) return ok;
  if (changed == *current) return Status::success();
  // Dragging a colour slider is one undo step: further edits of the same
  // material right after merge into it.
  const Command* last = history_.lastCommand();
  const bool amend = continuing && last && last->name == "Edit Material" && last->deltas.empty() &&
                     last->materialDeltas.size() == 1 && last->materialDeltas.front().id == changed.id;
  ChangeSet changes(document_);
  changes.putMaterial(changed);
  if (amend) history_.beginAmend();
  history_.execute(changes.build("Edit Material"));
  if (amend) history_.endAmend();
  return Status::success();
}

Result<std::string> Modeler::duplicateMaterial(const std::string& id, const std::string& name) {
  using R = Result<std::string>;
  const Material* current = document_.findMaterial(id);
  if (!current) return R::failure("Unknown material " + id);
  Material copy = *current;
  copy.id = "mat-" + generateObjectId();
  copy.name = name;
  if (copy.name.empty()) {
    // "Brick" -> "Brick 2", the first free number.
    for (int n = 2;; ++n) {
      const std::string candidate = current->name + " " + std::to_string(n);
      const auto& all = document_.materials();
      if (std::none_of(all.begin(), all.end(), [&](const Material& m) { return m.name == candidate; })) {
        copy.name = candidate;
        break;
      }
    }
  }
  if (const Status ok = checkMaterial(document_, copy); !ok) return R::failure(ok.message());
  ChangeSet changes(document_);
  changes.putMaterial(copy);
  history_.execute(changes.build("Duplicate Material"));
  return copy.id;
}

std::string Modeler::addTextureImage(const std::string& bytes, const std::string& name) {
  return document_.addImage(bytes, name);
}

Status Modeler::updateMaterial(const std::string& id, std::optional<std::string> name, std::optional<Color> color) {
  const Material* current = document_.findMaterial(id);
  if (!current) return Status::failure("Unknown material " + id);
  Material m = *current;
  if (name) {
    if (name->empty()) return Status::failure("Name must not be empty");
    m.name = *name;
  }
  if (color) m.color = *color;
  if (m == *current) return Status::success();
  ChangeSet changes(document_);
  changes.putMaterial(m);
  history_.execute(changes.build("Edit Material"));
  return Status::success();
}

Status Modeler::deleteMaterial(const std::string& id) {
  if (!document_.findMaterial(id)) return Status::failure("Unknown material " + id);
  ChangeSet changes(document_);
  auto strip = [&](Object& o) {
    bool changed = false;
    if (o.material == id) {
      o.material.clear();
      changed = true;
    }
    const auto end = std::remove_if(o.faceMaterials.begin(), o.faceMaterials.end(),
                                    [&](const FaceMaterial& f) { return f.material == id; });
    changed |= end != o.faceMaterials.end();
    o.faceMaterials.erase(end, o.faceMaterials.end());
    return changed;
  };
  for (const Object& current : document_.objects()) {
    Object o = current;
    if (strip(o)) changes.modify(o);
  }
  for (const ComponentDefinition& current : document_.definitions()) {
    ComponentDefinition d = current;
    bool changed = false;
    for (Object& o : d.objects) changed |= strip(o);
    if (changed) changes.putDefinition(d);
  }
  changes.removeMaterial(id);
  history_.execute(changes.build("Delete Material"));
  return Status::success();
}

Status Modeler::assignMaterial(const std::vector<ObjectId>& ids, const std::string& material) {
  if (!material.empty() && !document_.findMaterial(material)) return Status::failure("Unknown material " + material);
  for (const ObjectId& id : ids) {
    if (!document_.find(id)) return Status::failure("Object not found");
  }
  ChangeSet changes(document_);
  bool any = false;
  for (const ObjectId& id : topmost(ids)) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (current->material == material) continue;
    Object o = *current;
    o.material = material;
    changes.modify(o);
    any = true;
  }
  if (any) history_.execute(changes.build(material.empty() ? "Inherit Material" : "Paint"));
  return Status::success();
}

Status Modeler::paintFaces(const ObjectId& id, const std::vector<TopoDS_Face>& worldFaces,
                           const std::string& material) {
  if (!material.empty() && !document_.findMaterial(material)) return Status::failure("Unknown material " + material);
  const Object* current = document_.find(id);
  if (!current || current->shape.IsNull()) return Status::failure("Object not found");
  if (current->isContainer() || current->kind() == ObjectKind::Instance) {
    return Status::failure("Faces of a group or component are painted inside it (or paint it as a whole)");
  }
  Object o = *current;
  const gp_Trsf toLocal = document_.worldTransform(o).Inverted();
  TopTools_IndexedMapOfShape faces;
  TopExp::MapShapes(o.shape, TopAbs_FACE, faces);
  bool any = false;
  for (const TopoDS_Face& world : worldFaces) {
    // The picked face as a face of the object's own shape.
    const TopoDS_Shape moved = world.Moved(TopLoc_Location(toLocal));
    int index = faces.FindIndex(moved);
    if (index == 0) {
      for (int i = 1; i <= faces.Extent() && index == 0; ++i) {
        if (faces(i).TShape() == world.TShape()) index = i;
      }
    }
    if (index == 0) return Status::failure("The face is not part of this object");
    const TopoDS_Face local = TopoDS::Face(faces(index));
    // Whatever painted this face before gives way.
    std::vector<FaceMaterial> kept;
    for (FaceMaterial& fm : o.faceMaterials) {
      const std::vector<TopoDS_Face> on = fm.facesIn(o.shape);
      const bool here = std::any_of(on.begin(), on.end(), [&](const TopoDS_Face& f) { return f.IsSame(local); });
      if (!here) {
        kept.push_back(std::move(fm));
        continue;
      }
      // Pieces of a split face keep it on their other parts.
      for (const TopoDS_Face& f : on) {
        if (f.IsSame(local)) continue;
        if (auto rest = FaceMaterial::of(f, fm.material)) kept.push_back(std::move(*rest));
      }
    }
    o.faceMaterials = std::move(kept);
    if (!material.empty()) {
      auto assigned = FaceMaterial::of(local, material);
      if (!assigned) return Status::failure("This face cannot be painted on its own");
      o.faceMaterials.push_back(std::move(*assigned));
    }
    any = true;
  }
  if (!any) return Status::success();
  if (compareObjects(*current, o) == 0) return Status::success();
  ChangeSet changes(document_);
  changes.modify(o);
  history_.execute(changes.build(material.empty() ? "Inherit Material" : "Paint Face"));
  return Status::success();
}

Status Modeler::clearFaceMaterials(const std::vector<ObjectId>& ids) {
  ChangeSet changes(document_);
  bool any = false;
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (current->faceMaterials.empty()) continue;
    Object o = *current;
    o.faceMaterials.clear();
    changes.modify(o);
    any = true;
  }
  if (any) history_.execute(changes.build("Inherit Material"));
  return Status::success();
}

namespace {

// A SketchUp placement can express the uniform scales without baking them into the definition.
std::optional<gp_Trsf> componentUniformScale(const ComponentInstance& instance) {
  if (!instance.overrides.empty() || instance.mirrored) return std::nullopt;
  gp_Trsf combined;
  for (const StretchOp& op : instance.stretches) {
    if (!std::isfinite(op.fx) || op.fx < 1e-6 || op.fx != op.fy || op.fx != op.fz) return std::nullopt;
    gp_Trsf scale;
    scale.SetScale(op.center, op.fx);
    combined = scale * combined;
  }
  return combined;
}

// buildDefinitionShape adds the leaves in definition order. Map their material
// assignments to the face indices of the placed compound.
std::map<int, std::string> componentFaceMaterials(const ComponentDefinition& definition, const TopoDS_Shape& shape) {
  std::map<int, std::string> materials;
  TopTools_IndexedMapOfShape allFaces;
  TopExp::MapShapes(shape, TopAbs_FACE, allFaces);
  TopoDS_Iterator placed(shape);
  for (const Object& leaf : definition.objects) {
    if (leaf.shape.IsNull()) continue;
    if (!placed.More()) break;
    TopTools_IndexedMapOfShape faces;
    TopExp::MapShapes(placed.Value(), TopAbs_FACE, faces);
    placed.Next();
    std::string base = leaf.material;
    for (std::string parent = leaf.parent; base.empty() && !parent.empty();) {
      const auto group = std::find_if(definition.objects.begin(), definition.objects.end(),
                                      [&](const Object& child) { return child.id == parent; });
      if (group == definition.objects.end()) break;
      base = group->material;
      parent = group->parent;
    }
    const auto resolved = resolveFaceMaterials(leaf).faces;
    const std::map<int, std::string> painted(resolved.begin(), resolved.end());
    for (int i = 1; i <= faces.Extent(); ++i) {
      const auto own = painted.find(i);
      const std::string& material = own == painted.end() ? base : own->second;
      if (const int index = allFaces.FindIndex(faces(i)); index > 0 && !material.empty())
        materials[index] = material;
    }
  }
  return materials;
}

}  // namespace

Result<Modeler::MaterialAt> Modeler::materialAt(const ObjectId& id, const TopoDS_Face& worldFace) const {
  const Object* o = document_.find(id);
  if (!o) return Result<MaterialAt>::failure("Object not found");
  MaterialAt out;
  const auto* instance = std::get_if<ComponentInstance>(&o->recipe.base);
  const auto* definition = instance && componentUniformScale(*instance) ? document_.findDefinition(instance->definitionId) : nullptr;
  if ((!o->faceMaterials.empty() || definition) && !o->shape.IsNull()) {
    TopTools_IndexedMapOfShape faces;
    TopExp::MapShapes(o->shape, TopAbs_FACE, faces);
    const TopoDS_Shape local = worldFace.Moved(TopLoc_Location(document_.worldTransform(*o).Inverted()));
    int index = faces.FindIndex(local);
    for (int i = 1; i <= faces.Extent() && index == 0; ++i) {
      if (faces(i).TShape() == worldFace.TShape()) index = i;
    }
    for (const auto& [i, material] : resolveFaceMaterials(*o).faces) {
      if (i == index) {
        out.material = material;
        out.source = "face";
      }
    }
    if (out.source.empty() && definition && index > 0) {
      const auto materials = componentFaceMaterials(*definition, o->shape);
      const auto material = materials.find(index);
      if (material != materials.end()) {
        out.material = material->second;
        out.source = "face";
      }
    }
  }
  if (out.source.empty()) {
    out.material = document_.inheritedMaterial(*o);
    out.source = out.material.empty() ? "none" : o->material.empty() ? "container" : "object";
  }
  out.color = document_.materialColor(out.material, o->color);
  return out;
}

namespace {
// Lane fuzz1: the frames and foundations made on these (a grid, a frame) that stay when these go, and could not be made again.
std::string madeOn(const Document& document, const std::set<ObjectId>& going) {
  std::string out;
  const auto uses = [&](const std::string& stored, const char* key) {
    const nlohmann::json plan = stored.empty() ? nlohmann::json() : nlohmann::json::parse(stored, nullptr, false);
    const nlohmann::json inputs = plan.is_object() ? plan.value("inputs", nlohmann::json::object()) : nlohmann::json();
    return inputs.is_object() && inputs.contains(key) && inputs[key].is_string() && going.count(inputs[key].get<std::string>()) > 0;
  };
  for (const Object& o : document.objects()) {
    if (going.count(o.id)) continue;
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (!group) continue;
    if (uses(group->constructionFrame, "grid")) out += (out.empty() ? "" : "・") + ("架構「" + o.name + "」");
    if (uses(attributeOf(o, "foundation_plan"), "frame")) out += (out.empty() ? "" : "・") + ("基礎「" + o.name + "」");
  }
  return out;
}
// ... and how many walls and members that stay are pinned to them.
void tellPinned(const Document& document, const std::set<ObjectId>& going) {
  const auto pinned = std::count_if(document.objects().begin(), document.objects().end(), [&](const Object& o) {
    if (going.count(o.id)) return false;
    if (o.gridPin && going.count(o.gridPin->grid)) return true;
    const std::string wall = attributeOf(o, kWallGridPin);
    return !wall.empty() && std::any_of(going.begin(), going.end(), [&](const ObjectId& id) { return wall.find(id) != std::string::npos; });
  });
  if (pinned > 0) tellBeside("この通り芯に付けてあった " + std::to_string(pinned) + " 個は、もう通り芯について動きません（取り消しで戻ります）");
}
}  // namespace

Status Modeler::remove(const std::vector<ObjectId>& ids) {
  ChangeSet changes(document_);
  bool any = false;
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o) return Status::failure("Object not found");
    if (o->locked) return Status::failure("'" + o->name + "' is locked");
    if (attributeOf(*o, "kind") == "skylight")  // lane fuzz2: its opening is in the roof
      if (const Object* roof = document_.find(attributeOf(*o, kRoofPartOf)); roof && roof->locked)
        return Status::failure("'" + roof->name + "' is locked");
  }
  for (const ObjectId& root : topmost(ids)) {
    for (const ObjectId& id : document_.subtree(root)) {
      changes.erase(id);
      any = true;
    }
  }
  if (!any) return Status::failure("Nothing selected");
  // Lines of a grid erased: the grid without them (docs/43).
  if (const Status grids = gridUp(document_, changes, document_.regenContext()); !grids) return grids;
  refitStairOpenings(document_, changes, document_.regenContext());  // a stair erased: its floor closes
  refitWallsToRoofs(document_, changes, document_.regenContext());   // a wall erased: its neighbours' mitres (docs/159)
  std::set<ObjectId> going;
  bool groups = false;
  for (const ObjectId& id : ids)
    for (const ObjectId& one : document_.subtree(id)) {
      going.insert(one);
      groups = groups || std::holds_alternative<GroupNode>(document_.find(one)->recipe.base);
    }
  if (groups) {
    tellPinned(document_, going);
    if (const std::string left = madeOn(document_, going); !left.empty())
      tellBeside("元になる物（通り芯か架構）を消したので、" + left + "は作り直せなくなりました（取り消しで戻ります）");
  }
  history_.execute(changes.build("Delete"));
  return Status::success();
}

// --- placement ------------------------------------------------------------------

namespace {
bool inPlanRing(const std::vector<gp_Pnt>& ring, const gp_Pnt& p) {
  bool in = false;
  for (std::size_t a = 0, b = ring.size() - 1; a < ring.size(); b = a++)
    if ((ring[a].Y() > p.Y()) != (ring[b].Y() > p.Y()) &&
        p.X() < (ring[b].X() - ring[a].X()) * (p.Y() - ring[a].Y()) / (ring[b].Y() - ring[a].Y()) + ring[a].X())
      in = !in;
  return in;
}

// Lane houses7 (F-2): a wall moved up to or past a room's marker left the marker in the wall (the room's ceiling and its
// insulation were then not found) or in the room next door (both rooms measured as one, the other with none). The marker
// goes with the wall: half as far (the middle of a room whose other wall stays is its middle again), else as far as it.
// Where neither lands clear inside a region of its own, it stays, and is named when it shares one.
void keepRoomMarkers(const Document& document, ChangeSet& changes, const std::vector<RoomInfo>& before,
                     const std::vector<ObjectId>& roots, const gp_Vec& offset, JoinFollow& report) {
  const gp_Vec flat(offset.X(), offset.Y(), 0);
  const auto now = Modeler::roomsIn(document);
  const auto roomOf = [](const std::vector<RoomInfo>& list, const ObjectId& id) {
    return std::find_if(list.begin(), list.end(), [&](const RoomInfo& r) { return r.id == id; });
  };
  const auto inside = [](const RoomInfo& r, const gp_Pnt& p) { return !r.innerKnown || r.inner.size() < 3 || inPlanRing(r.inner, p); };
  std::set<ObjectId> putBack;
  const auto shares = [&](const RoomInfo& r) {  // with a room whose marker stayed
    return std::any_of(now.begin(), now.end(), [&](const RoomInfo& o) {
      return o.id != r.id && !putBack.count(o.id) && o.closed && std::abs(o.at.Z() - r.at.Z()) < 1.0 && r.centre.size() >= 3 && inPlanRing(r.centre, o.at) && inPlanRing(o.centre, r.at);
    });
  };
  std::vector<const RoomInfo*> stuck;
  for (const RoomInfo& was : before) {
    if (!was.closed || !was.problem.empty() || !inside(was, was.at)) continue;
    if (std::none_of(was.walls.begin(), was.walls.end(), [&](const ObjectId& w) { return std::find(roots.begin(), roots.end(), w) != roots.end(); })) continue;
    const auto is = roomOf(now, was.id);
    if (is == now.end() || is->at.Distance(was.at) > tolerance::kLinear) continue;  // moved itself
    const bool shared = is->closed && shares(*is);
    if (is->closed && !shared && inside(*is, is->at)) continue;
    const Object* marker = document.find(was.id);
    bool put = false;
    for (const double part : {0.5, 1.0}) {
      if (!marker || marker->locked) break;
      const gp_Pnt at = was.at.Translated(flat * part);
      const RoomInfo there = roomRegionAt(document, at);
      if (!there.closed || !inside(there, at)) continue;
      if (std::any_of(now.begin(), now.end(), [&](const RoomInfo& o) {
            return o.id != was.id && std::abs(o.at.Z() - at.Z()) < 1.0 && inPlanRing(there.centre, o.at);
          }))
        continue;
      gp_Trsf delta;
      delta.SetTranslation(flat * part);
      Object o = *marker;
      o.transform = localDelta(document.parentTransform(o), delta) * o.transform;
      changes.modify(o);
      putBack.insert(was.id);
      put = true;
      break;
    }
    if (!put && shared) stuck.push_back(&*is);
  }
  report.rooms = static_cast<int>(putBack.size());
  for (const RoomInfo* r : stuck)
    if (shares(*r)) report.sharedRooms.push_back(r->name);
}
}  // namespace

Status Modeler::transform(const std::vector<ObjectId>& ids, const gp_Trsf& worldDelta,
                          const std::string& commandName) {
  SBR_PROBE("Modeler::transform");
  const std::vector<ObjectId> roots = topmost(ids);
  if (roots.empty()) return Status::failure("Nothing selected");
  for (const ObjectId& id : roots) {
    const Object* o = document_.find(id);
    if (o && o->locked) return Status::failure("'" + o->name + "' is locked");
    if (o && attributeOf(*o, "kind") == "skylight")  // lane fuzz2: its opening is in the roof
      if (const Object* roof = document_.find(attributeOf(*o, kRoofPartOf)); roof && roof->locked)
        return Status::failure("'" + roof->name + "' is locked");
  }
  // Lane houses7 (F-2): the rooms before a wall moves in plan (their markers may have to go with it).
  std::vector<RoomInfo> roomsBefore;
  if (keepWallJoins_ && worldDelta.Form() == gp_Translation &&
      std::hypot(worldDelta.TranslationPart().X(), worldDelta.TranslationPart().Y()) > tolerance::kLinear &&
      std::any_of(roots.begin(), roots.end(), [&](const ObjectId& id) { const Object* o = document_.find(id); return o && attributeOf(*o, "kind") == "wall"; }))
    roomsBefore = roomsIn(document_);
  ChangeSet changes(document_);
  for (const ObjectId& id : roots) {
    Object o = *document_.find(id);
    o.transform = localDelta(document_.parentTransform(o), worldDelta) * o.transform;
    changes.modify(o);
  }
  // Lane wallmove: the walls that follow (joined, split, up to roofs, corners, skirts) made once, at the end.
  batchedWalls(changes, document_.regenContext(), [&] {
  lastJoins_ = JoinFollow{};
  if (keepWallJoins_ && worldDelta.Form() == gp_Translation) {
    SBR_PROBE("followWallJoins");
    followWallJoins(document_, changes, document_.regenContext(), roots, gp_Vec(worldDelta.TranslationPart()),
                    lastJoins_);
  }
  else if (keepWallJoins_ && planTurn(worldDelta))  // docs/lanes/corners.md: a wall turned keeps its corners
    followWallTurn(document_, changes, document_.regenContext(), roots, worldDelta, lastJoins_);
  // Lane modeler-c: moved across a wall that stands: two walls, one to each of its faces.
  if (keepWallJoins_ && (worldDelta.Form() == gp_Translation || planTurn(worldDelta))) {
    int made = 0;
    SBR_PROBE("splitWallsAcross");
    splitWallsAcross(document_, changes, document_.regenContext(), roots,
                     [&] {
                       const std::string name = uniqueName("壁");
                       return made++ == 0 ? name : name + "-" + std::to_string(made);
                     },
                     lastJoins_);
  }
  {
    SBR_PROBE("transform refitWallsToRoofs");
    refitWallsToRoofs(document_, changes, document_.regenContext());
  }
  });
  {
    SBR_PROBE("refitStairOpenings");
    refitStairOpenings(document_, changes, document_.regenContext());
  }
  {
    SBR_PROBE("settleMoves");
    if (const Status settled = settleMoves(document_, changes, document_.regenContext()); !settled) return settled;
  }
  history_.beginGroup(commandName);
  {
    SBR_PROBE("transform build+execute");
    history_.execute(changes.build(commandName));
  }
  if (!lastJoins_.splitIds.empty()) {
    // The new walls are in the document now: their ends, and the ends beside them, fitted.
    ChangeSet fitted(document_);
    refitWallsToRoofs(document_, fitted, document_.regenContext());
    Command fit = fitted.build(commandName);
    if (!fit.deltas.empty()) history_.execute(std::move(fit));
  }
  if (!roomsBefore.empty()) {
    SBR_PROBE("keepRoomMarkers");
    ChangeSet markers(document_);
    keepRoomMarkers(document_, markers, roomsBefore, roots, gp_Vec(worldDelta.TranslationPart()), lastJoins_);
    Command put = markers.build(commandName);
    if (!put.deltas.empty()) history_.execute(std::move(put));
  }
  // Moved onto lines or faces already there: not stacked twice.
  SBR_PROBE("settleOverlaps");
  if (auto settled = settleOverlaps(roots); !settled) {
    history_.abortGroup();
    return Status::failure(settled.error());
  }
  history_.endGroup();
  return Status::success();
}

bool Modeler::movesWall(const std::vector<ObjectId>& ids) const {
  if (!keepWallJoins_) return false;
  for (const ObjectId& id : ids)
    for (const ObjectId& each : document_.subtree(id))
      if (const Object* o = document_.find(each); o && attributeOf(*o, "kind") == "wall") return true;
  return false;
}

TopoDS_Shape Modeler::followPreview(const std::vector<ObjectId>& ids, const gp_Trsf& worldDelta) const {
  if (!keepWallJoins_) return {};
  return followPreviewOf(document_, ids, worldDelta);
}

TopoDS_Shape Modeler::followPreviewOf(const Document& document, const std::vector<ObjectId>& ids, const gp_Trsf& worldDelta) {
  const bool moves = worldDelta.Form() == gp_Translation, turns = !moves && planTurn(worldDelta);
  if (!moves && !turns) return {};
  const std::vector<ObjectId> roots = topmostOf(document, ids);
  std::set<ObjectId> moved;
  bool anyWall = false;
  for (const ObjectId& rootId : roots) {
    const Object* root = document.find(rootId);
    if (!root || root->locked) return {};
    for (const ObjectId& id : document.subtree(rootId)) {
      moved.insert(id);
      if (const Object* o = document.find(id)) anyWall = anyWall || attributeOf(*o, "kind") == "wall";
    }
  }
  if (!anyWall) return {};
  ChangeSet changes(document);
  for (const ObjectId& id : roots) {
    Object o = *document.find(id);
    o.transform = localDelta(document.parentTransform(o), worldDelta) * o.transform;
    changes.modify(o);
  }
  JoinFollow report;
  const RegenContext context = document.regenContext();
  {
    // Lane perf6: the walls made once, as transform() makes them; kept for it (WallShapes.h), so that letting go does not
    // make them again.
    const wallshapes::Trial trial;
    batchedWalls(changes, context, [&] {
      report = JoinFollow{};
      if (moves) followWallJoins(document, changes, context, roots, gp_Vec(worldDelta.TranslationPart()), report);
      else followWallTurn(document, changes, context, roots, worldDelta, report);
      refitWallsToRoofs(document, changes, context);
    });
  }
  TopoDS_Compound all;
  BRep_Builder builder;
  builder.MakeCompound(all);
  bool any = false;
  for (const ObjectDelta& d : changes.build("Preview").deltas) {
    if (!d.after || moved.count(d.id) || d.after->shape.IsNull()) continue;
    // A copy to show: the view adds its mesh to what it shows, and being put in a compound marks a shape as not free, while the
    // shapes kept for the move are to stay as made.
    const TopoDS_Shape shown = BRepBuilderAPI_Copy(d.after->shape, Standard_False, Standard_False).Shape();
    builder.Add(all, shown.Moved(TopLoc_Location(document.parentTransform(*d.after) * d.after->transform)));
    any = true;
  }
  return any ? TopoDS_Shape(all) : TopoDS_Shape();
}

namespace {
// Lane fuzz2: a grid is set out by its spacings: its lines scaled alone would jump back at the next set_grid.
Status notOfAGrid(const Object* o) {
  if (!o || (!gridOf(o) && !o->attributes.count("grid_part"))) return Status::success();
  return Status::failure("'" + o->name + "' is a grid or part of one: grids are set out by their spacings (change them with set_grid; nothing was changed)");
}

// A stretch keeps the topology: face / edge k of `was` is face / edge k of `o` (painted faces, hidden lines).
void carryMarksByIndex(const Object& was, Object& o) {
  if (!was.faceMaterials.empty() && !was.shape.IsNull()) {
    TopTools_IndexedMapOfShape after;
    TopExp::MapShapes(o.shape, TopAbs_FACE, after);
    std::vector<FaceMaterial> carried;
    for (const auto& [index, material] : resolveFaceMaterials(was).faces) {
      if (index < 1 || index > after.Extent()) continue;
      if (auto fm = FaceMaterial::of(TopoDS::Face(after(index)), material)) carried.push_back(*fm);
    }
    o.faceMaterials = std::move(carried);
  }
  if (!was.hiddenEdges.empty()) {
    TopTools_IndexedMapOfShape after;
    TopExp::MapShapes(o.shape, TopAbs_EDGE, after);
    std::vector<EdgeMark> marks;
    for (int index : hiddenEdgeIndices(was)) {
      if (index < 1 || index > after.Extent()) continue;
      if (auto mark = edgeMark(TopoDS::Edge(after(index)))) marks.push_back(*mark);
    }
    o.hiddenEdges = std::move(marks);
  }
}
}  // namespace

Status Modeler::scale(const std::vector<ObjectId>& ids, const gp_Pnt& center, double factor) {
  if (!std::isfinite(factor) || factor < 1e-6) return Status::failure("Scale factor must be positive");
  const std::vector<ObjectId> roots = topmost(ids);
  if (roots.empty()) return Status::failure("Nothing selected");
  for (const ObjectId& id : roots) {
    if (const Object* o = document_.find(id); o && o->locked) return Status::failure("'" + o->name + "' is locked");
  }
  ChangeSet changes(document_);
  const RegenContext context = document_.regenContext();
  for (const ObjectId& root : roots) {
    for (const ObjectId& id : document_.subtree(root)) {
      const Object* current = document_.find(id);
      if (const Status plain = notOfAGrid(current); !plain) return plain;
      if (!current || std::holds_alternative<GroupNode>(current->recipe.base)) continue;
      if (std::holds_alternative<ComponentInstance>(current->recipe.base)) {
        // This placement alone, like its own stretch (XFORM-05): the
        // definition and the other placements stay as they are.
        Object o = *current;
        const gp_Pnt c = center.Transformed(document_.worldTransform(o).Inverted());
        std::get<ComponentInstance>(o.recipe.base).stretches.push_back(StretchOp{c, gp::DX(), gp::DY(), factor, factor, factor});
        if (const Status built = rebuild(o, context); !built) return built;
        changes.modify(o);
        continue;
      }
      Object o = *current;
      // The fixed point in this object's own coordinates.
      const gp_Pnt c = center.Transformed(document_.worldTransform(o).Inverted());
      auto scalePoint = [&](gp_Pnt& p) { p = c.Translated(gp_Vec(c, p) * factor); };
      if (auto* g = std::get_if<GuideLine>(&o.recipe.base)) {
        scalePoint(g->point);
      } else if (auto* d = std::get_if<LinearDimension>(&o.recipe.base)) {
        scalePoint(d->start);
        scalePoint(d->end);
        d->offset *= factor;
      } else if (auto* t = std::get_if<TextNote>(&o.recipe.base)) {
        scalePoint(t->position);
        if (t->target) scalePoint(*t->target);
      } else if (auto* u = std::get_if<ImageUnderlay>(&o.recipe.base)) {
        scalePoint(u->plane.origin);  // calibrating an image: two points and the real distance
        u->width *= factor;
        u->height *= factor;
      } else if (auto* last = o.recipe.modifiers.empty() ? nullptr : std::get_if<ScaleOp>(&o.recipe.modifiers.back());
                 last && last->center.Distance(c) < tolerance::kLinear) {
        last->factor *= factor;
      } else {
        o.recipe.modifiers.push_back(ScaleOp{c, factor});
      }
      gp_Trsf scaling;
      scaling.SetScale(c, factor);
      for (FaceMaterial& fm : o.faceMaterials) {  // painted faces scale with the object
        if (fm.plane) fm.plane = fm.plane->transformed(scaling);
        if (fm.surface) fm.surface->point.Transform(scaling);
      }
      for (EdgeMark& mark : o.hiddenEdges) mark.point.Transform(scaling);
      const Status built = rebuild(o, context);
      if (!built) return built;
      changes.modify(o);
    }
  }
  history_.execute(changes.build("Scale"));
  return Status::success();
}

Status Modeler::stretch(const std::vector<ObjectId>& ids, const gp_Pnt& worldCenter, const gp_Dir& xDir,
                        const gp_Dir& yDir, double fx, double fy, double fz) {
  for (double f : {fx, fy, fz}) {
    if (!std::isfinite(f) || f < 1e-6) return Status::failure("Scale factors must be positive (mirroring is separate)");
  }
  if (std::abs(xDir.Dot(yDir)) > 1e-9) return Status::failure("The scale directions must be perpendicular");
  if (std::abs(fx - fy) < 1e-12 && std::abs(fy - fz) < 1e-12) return scale(ids, worldCenter, fx);
  const std::vector<ObjectId> roots = topmost(ids);
  if (roots.empty()) return Status::failure("Nothing selected");
  for (const ObjectId& id : roots) {
    if (const Object* o = document_.find(id); o && o->locked) return Status::failure("'" + o->name + "' is locked");
  }
  ChangeSet changes(document_);
  const RegenContext context = document_.regenContext();
  for (const ObjectId& root : roots) {
    for (const ObjectId& id : document_.subtree(root)) {
      const Object* current = document_.find(id);
      if (const Status plain = notOfAGrid(current); !plain) return plain;
      if (!current || std::holds_alternative<GroupNode>(current->recipe.base)) continue;
      if (std::holds_alternative<ComponentInstance>(current->recipe.base)) {
        // This placement alone: its own stretch, in its own coordinates
        // (the placement transform stays rigid); the definition and the
        // other placements stay as they are.
        Object o = *current;
        const gp_Trsf toLocal = document_.worldTransform(o).Inverted();
        std::get<ComponentInstance>(o.recipe.base)
            .stretches.push_back(StretchOp{worldCenter.Transformed(toLocal), xDir.Transformed(toLocal),
                                           yDir.Transformed(toLocal), fx, fy, fz});
        if (const Status built = rebuild(o, context); !built) return built;
        changes.modify(o);
        continue;
      }
      if (std::holds_alternative<ImageUnderlay>(current->recipe.base)) {
        return Status::failure("Images are scaled uniformly only");
      }
      Object o = *current;
      // The frame in this object's own coordinates.
      const gp_Trsf toLocal = document_.worldTransform(o).Inverted();
      StretchOp op{worldCenter.Transformed(toLocal), xDir.Transformed(toLocal), yDir.Transformed(toLocal), fx, fy, fz};
      const gp_GTrsf g = geom::stretchTransform(op.center, op.xDir, op.yDir, fx, fy, fz);
      auto apply = [&](gp_Pnt& p) {
        gp_XYZ xyz = p.XYZ();
        g.Transforms(xyz);
        p = gp_Pnt(xyz);
      };
      if (auto* guide = std::get_if<GuideLine>(&o.recipe.base)) {
        gp_Pnt a = guide->point, b = guide->point.Translated(gp_Vec(guide->direction) * 1000.0);
        apply(a);
        apply(b);
        guide->point = a;
        if (a.Distance(b) > 1e-9) guide->direction = gp_Dir(gp_Vec(a, b));
      } else if (auto* d = std::get_if<LinearDimension>(&o.recipe.base)) {
        gp_Pnt tip = d->start.Translated(d->offset);
        apply(d->start);
        apply(d->end);
        apply(tip);
        d->offset = gp_Vec(d->start, tip);
      } else if (auto* t = std::get_if<TextNote>(&o.recipe.base)) {
        apply(t->position);
        if (t->target) apply(*t->target);
      } else {
        o.recipe.modifiers.push_back(op);
      }
      const Status built = rebuild(o, context);
      if (!built) return built;
      carryMarksByIndex(*current, o);
      changes.modify(o);
    }
  }
  history_.execute(changes.build("Scale"));
  return Status::success();
}

namespace {
// Each opening's own, never its fitting type's.
constexpr const char* kFittingHands[] = {"hinge", "swing", "slide", "fold", "cover_side"};  // (cover_side: lane fittings1)
// Lane fittings1: 3枚引違い ("slide": both) and 両側へたたむ ("fold": both) are kinds, not hands: a type has them, an opening's hand does not.
bool handOf(const nlohmann::json& fitting, const std::string& key) {
  return fitting.contains(key) && !((key == "slide" || key == "fold") && fitting.at(key) == "both");
}
void takeHands(const nlohmann::json& from, nlohmann::json& to) {
  for (const std::string key : kFittingHands)
    if (handOf(from, key) && (!to.contains(key) || handOf(to, key))) to[key] = from.at(key);
}

struct OpeningRef {
  std::size_t index;                // 1, 2, ... in the order they were cut
  std::vector<std::size_t> path;    // operand indices from the host's recipe down
  gp_Trsf placement;                // profile frame -> host local
  const BooleanOperand* operand;
  const RectangleProfile* rect;
};

// Walls with several openings nest Subtracts (each cut wraps the previous
// result as operand 0): collect the rectangles at every level, oldest first.
void collectOpenings(const Recipe& recipe, std::vector<std::size_t> path, const gp_Trsf& placement,
                     std::vector<OpeningRef>& out) {
  const auto* boolean = std::get_if<BooleanFeature>(&recipe.base);
  if (!boolean || boolean->kind != BooleanKind::Subtract || boolean->operands.empty()) return;
  const BooleanOperand& base = boolean->operands.front();
  if (base.recipe && base.recipe->modifiers.empty()) {
    std::vector<std::size_t> inner = path;
    inner.push_back(0);
    collectOpenings(*base.recipe, inner, placement * base.placement, out);
  }
  for (std::size_t i = 1; i < boolean->operands.size(); ++i) {
    const BooleanOperand& op = boolean->operands[i];
    if (!op.recipe) continue;
    if (const auto* rect = std::get_if<RectangleProfile>(&op.recipe->base)) {
      std::vector<std::size_t> at = path;
      at.push_back(i);
      out.push_back({out.size() + 1, at, placement * op.placement, &op, rect});
    }
  }
}

std::vector<OpeningRef> rectangularOpenings(const Object& host) {
  std::vector<OpeningRef> out;
  if (host.recipe.modifiers.empty()) collectOpenings(host.recipe, {}, gp_Trsf(), out);
  return out;
}

// World position of a point given in an opening's profile plane.
gp_Pnt openingPoint(const gp_Trsf& hostWorld, const OpeningRef& o, double u, double v) {
  return o.rect->plane.toWorld(u, v).Transformed(hostWorld * o.placement);
}

// Where an opening sits on its wall: along u = Z x normal and in Z.
struct OpeningExtent {
  std::size_t index;
  gp_Dir normal;
  double u0, u1, z0, z1;
};

std::vector<OpeningExtent> openingExtents(const Object& host, const gp_Trsf& hostWorld) {
  std::vector<OpeningExtent> out;
  for (const OpeningRef& o : rectangularOpenings(host)) {
    const gp_Dir n = gp_Dir(o.rect->plane.normal).Transformed(hostWorld * o.placement);
    if (std::abs(n.Z()) > 1e-6) continue;  // only openings in vertical faces
    const gp_Vec u(gp::DZ().Crossed(n));
    OpeningExtent e{o.index, n, 1e300, -1e300, 1e300, -1e300};
    for (double a : {0.0, o.rect->width}) {
      for (double b : {0.0, o.rect->height}) {
        const gp_Pnt p = openingPoint(hostWorld, o, a, b);
        const double d = gp_Vec(p.XYZ()).Dot(u);
        e.u0 = std::min(e.u0, d);
        e.u1 = std::max(e.u1, d);
        e.z0 = std::min(e.z0, p.Z());
        e.z1 = std::max(e.z1, p.Z());
      }
    }
    out.push_back(e);
  }
  return out;
}

// Positive-area overlap of two rectangles on the same (or the opposite)
// side of a wall; touching edges are fine. u is measured along Z x n, so
// for an opening seen from the other side it runs the other way.
bool openingsOverlap(const OpeningExtent& a, const gp_Dir& n, double u0, double u1, double z0, double z1) {
  const double along = a.normal.Dot(n);
  if (std::abs(along) < 1.0 - 1e-6) return false;
  const double a0 = along > 0 ? a.u0 : -a.u1, a1 = along > 0 ? a.u1 : -a.u0;
  return std::min(a1, u1) - std::max(a0, u0) > tolerance::kLinear &&
         std::min(a.z1, z1) - std::max(a.z0, z0) > tolerance::kLinear;
}

// Replaces the operand recipe at `path` (copy on write along the way).
void replaceOperand(Recipe& recipe, const std::vector<std::size_t>& path, std::size_t depth, Recipe replacement) {
  auto& boolean = std::get<BooleanFeature>(recipe.base);
  BooleanOperand& op = boolean.operands[path[depth]];
  if (depth + 1 == path.size()) {
    op.recipe = std::make_shared<const Recipe>(std::move(replacement));
    return;
  }
  Recipe inner = *op.recipe;
  replaceOperand(inner, path, depth + 1, std::move(replacement));
  op.recipe = std::make_shared<const Recipe>(std::move(inner));
}

// The operand at `path`, made writable (copy on write along the way).
BooleanOperand& writableOperand(Recipe& recipe, const std::vector<std::size_t>& path, std::size_t depth = 0) {
  auto& boolean = std::get<BooleanFeature>(recipe.base);
  BooleanOperand& op = boolean.operands[path[depth]];
  if (depth + 1 == path.size()) return op;
  auto inner = std::make_shared<Recipe>(*op.recipe);
  BooleanOperand& found = writableOperand(*inner, path, depth + 1);
  op.recipe = inner;  // the operand lives in `inner`, which the host now owns
  return found;
}

// A floor opened for a stair (docs/103): the slab's own recipe is operand 0 of a subtraction
// whose other operands are the openings, each with the id "stair:<the stair's id>".
constexpr const char* kStairHole = "stair:";
// Lane doma (docs/428 P0'): and the openings for earth floors (玄関の土間), each with the id "doma:<the room's id>".
constexpr const char* kEarthHole = "doma:";
bool slabHoleId(const std::string& id) { return id.rfind(kStairHole, 0) == 0 || id.rfind(kEarthHole, 0) == 0; }

// A slab's own outline and push: the recipe itself, or what its stair openings are cut from.
// Null when it is cut by anything else.
const Recipe* slabCore(const Recipe& recipe) {
  const auto* cut = std::get_if<BooleanFeature>(&recipe.base);
  if (!cut) return &recipe;
  if (cut->kind != BooleanKind::Subtract || cut->operands.size() < 2 || !recipe.modifiers.empty() || !cut->operands.front().recipe)
    return nullptr;
  for (std::size_t i = 1; i < cut->operands.size(); ++i)
    if (!slabHoleId(cut->operands[i].id)) return nullptr;
  return cut->operands.front().recipe.get();
}

void setSlabCore(Recipe& recipe, Recipe core) {
  if (auto* cut = std::get_if<BooleanFeature>(&recipe.base)) cut->operands.front().recipe = std::make_shared<const Recipe>(std::move(core));
  else recipe = std::move(core);
}

// Removes the operand at `path` (copy on write along the way).
void eraseOperand(Recipe& recipe, const std::vector<std::size_t>& path, std::size_t depth = 0) {
  auto& boolean = std::get<BooleanFeature>(recipe.base);
  if (depth + 1 == path.size()) {
    boolean.operands.erase(boolean.operands.begin() + static_cast<std::ptrdiff_t>(path[depth]));
    return;
  }
  BooleanOperand& op = boolean.operands[path[depth]];
  Recipe inner = *op.recipe;
  eraseOperand(inner, path, depth + 1);
  op.recipe = std::make_shared<const Recipe>(std::move(inner));
}

// A Subtract left with nothing to subtract is its first operand: an inner one is replaced by
// that operand in its parent, the outermost by the operand's recipe with `placement` taking
// the operand's placement.
bool hasLoneSubtract(const Recipe& recipe) {
  const auto* boolean = std::get_if<BooleanFeature>(&recipe.base);
  if (!boolean) return false;
  if (boolean->kind == BooleanKind::Subtract && boolean->operands.size() == 1) return true;
  return std::any_of(boolean->operands.begin(), boolean->operands.end(),
                     [](const BooleanOperand& op) { return op.recipe && hasLoneSubtract(*op.recipe); });
}
void collapseSubtracts(Recipe& recipe, gp_Trsf& placement) {
  auto* boolean = std::get_if<BooleanFeature>(&recipe.base);
  if (!boolean) return;
  // Lane mcpwalk1: at any depth (a wall with mitred corners or fitted to a roof holds its openings inside another Boolean).
  for (BooleanOperand& op : boolean->operands) {
    if (!op.recipe || !hasLoneSubtract(*op.recipe)) continue;
    Recipe inner = *op.recipe;
    gp_Trsf p = op.placement;
    collapseSubtracts(inner, p);
    op.recipe = std::make_shared<const Recipe>(std::move(inner));
    op.placement = p;
  }
  if (boolean->kind != BooleanKind::Subtract || boolean->operands.size() != 1 || !recipe.modifiers.empty()) return;
  const BooleanOperand& base = boolean->operands.front();
  if (!base.recipe) return;
  placement = placement * base.placement;
  Recipe only = *base.recipe;  // `base` lives in `recipe`: copy before replacing it
  recipe = std::move(only);
}

// What an opening's fitting is stored under: its id, or its number while it has none.
std::string openingKey(const OpeningRef& o) { return o.operand->id.empty() ? std::to_string(o.index) : o.operand->id; }

nlohmann::json storedFittings(const Object& host) {
  if (const auto it = host.attributes.find("opening_fittings"); it != host.attributes.end()) {
    auto all = nlohmann::json::parse(it->second, nullptr, false);
    if (all.is_object()) return all;
  }
  return nlohmann::json::object();
}

// Gives every opening that has none an id of its own, and moves its fitting from its number to
// that id. From then on removing an opening cannot shift another opening's fitting.
void ensureOpeningIds(Object& object) {
  std::vector<std::pair<std::vector<std::size_t>, std::size_t>> missing;
  for (const OpeningRef& o : rectangularOpenings(object))
    if (o.operand->id.empty()) missing.emplace_back(o.path, o.index);
  if (missing.empty()) return;
  nlohmann::json fittings = storedFittings(object);
  for (const auto& [path, index] : missing) {
    const std::string id = "opening-" + generateObjectId();
    writableOperand(object.recipe, path).id = id;
    const std::string old = std::to_string(index);
    if (fittings.contains(old)) {
      fittings[id] = fittings.at(old);
      fittings.erase(old);
    }
  }
  if (object.attributes.count("opening_fittings")) object.attributes["opening_fittings"] = fittings.dump();
}

// Lane lawsafe1: what was given for an opening's former window (attribute "opening_daylight") goes with that window.
void forgetOpeningValues(Object& object, const std::string& key, const std::vector<const char*>& names) {
  const auto stored = object.attributes.find("opening_daylight");
  if (stored == object.attributes.end()) return;
  nlohmann::json all = nlohmann::json::parse(stored->second, nullptr, false);
  if (!all.is_object() || !all.contains(key) || !all.at(key).is_object()) return;
  std::size_t gone = 0;
  for (const char* name : names) gone += all.at(key).erase(name);
  if (gone > 0)
    tellBeside("「" + object.name + "」の開口の大きさが変わったので、前の大きさで入れてあった値（換気に有効な面積）を外しました。入れ直します（set_opening_daylight）");
  if (all.at(key).empty()) all.erase(key);
  if (all.empty()) object.attributes.erase(stored);
  else stored->second = all.dump();
}

// Lane detailfix1 (docs/lanes/detailfix1.md): the opening's fitting became one of another kind (`next`; "none": taken away):
// what was given for the former fitting alone goes with it: its glass, its openable parts, its U, its papers as 防火設備, its
// product and that product's choice, its hardware; between a window, a door, a shutter and a hatch its material, finish and
// 網戸 too. What belongs to the place stays: the size, the mark, the 採光補正係数, the veranda, a note, a cover the new one can
// have. Told once for each wall.
void forgetFormerFitting(Object& object, const std::string& key, const nlohmann::json& before, const nlohmann::json& next, double sill) {
  std::vector<std::string> gone;
  const auto drop = [&](const char* attribute, const std::vector<std::pair<const char*, const char*>>& names, bool whole = false) {
    const auto stored = object.attributes.find(attribute);
    if (stored == object.attributes.end()) return;
    nlohmann::json all = nlohmann::json::parse(stored->second, nullptr, false);
    if (!all.is_object() || !all.contains(key) || !all.at(key).is_object()) return;
    nlohmann::json& one = all.at(key);
    bool any = false;
    for (const auto& [name, words] : names) {
      const auto it = one.find(name);
      if (it == one.end()) continue;
      const bool empty = it->is_string() && it->get<std::string>().empty();
      one.erase(it);
      any = true;
      if (!empty && *words && std::find(gone.begin(), gone.end(), words) == gone.end()) gone.push_back(words);
    }
    if (!any && !whole) return;
    if (whole || one.empty() || (one.size() == 1 && one.contains("mark") && one.at("mark") == "")) all.erase(key);
    if (all.empty()) object.attributes.erase(stored);
    else stored->second = all.dump();
  };
  const std::string was = before.value("type", std::string()), now = next.value("type", std::string());
  const auto part = [&](const std::string& type) {
    return type == "shutter" || type == "hatch" || type == "none" ? type : std::string(draw::doorFitting(type, sill) ? "door" : "window");
  };
  drop("opening_daylight", {{"glass_m2", "ガラスの面積"}, {"ventilation_m2", "換気に有効な面積"}, {"smoke_ratio", "排煙の割合"}, {"smoke_basis", ""}});
  drop("opening_performance", {{"u", "熱貫流率・ガラスなどの性能"}}, true);
  drop("opening_fire", {{"spec", "防火設備の記録"}}, true);
  drop("opening_marks", {{"product", "品番"}});
  drop("opening_sash", {{"product", "選んだ製品"}}, true);
  if (part(was) != part(now)) drop("opening_joinery", {{"material", "材質"}, {"finish", "仕上げ"}, {"hardware", "金物"}, {"screen", "網戸"}});
  else drop("opening_joinery", {{"hardware", "金物"}});
  if (now != "none" && before.contains("cover") && !next.contains("cover") && !draw::takesCover(now))
    gone.push_back(before.value("cover", std::string()) == "amado" ? "雨戸" : "窓シャッター");
  if (gone.empty()) return;
  std::string list;
  for (const std::string& g : gone) list += (list.empty() ? "" : "・") + g;
  tellBeside("「" + object.name + "」の開口の建具の種類が変わったので、前の建具の値（" + list +
             "）を外しました。新しい建具の値は入れ直します（元に戻すと、前の値も戻ります）");
}

// Lane sillwall (docs/lanes/sillwall.md): how far a wall's skirt past the sill hangs below its foot (0: none).
double skirtDropOf(const Object& wall) {
  const auto it = wall.attributes.find("sill_skirt");
  if (it == wall.attributes.end()) return 0.0;
  const nlohmann::json j = nlohmann::json::parse(it->second, nullptr, false);
  return j.is_object() ? std::max(0.0, j.value("drop", 0.0)) : 0.0;
}

// The host's extent along u and in Z (world), from its vertices.
std::array<double, 4> hostExtent(const TopoDS_Shape& world, const gp_Vec& u) {
  std::array<double, 4> e{1e300, -1e300, 1e300, -1e300};
  for (TopExp_Explorer v(world, TopAbs_VERTEX); v.More(); v.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
    const double d = gp_Vec(p.XYZ()).Dot(u);
    e[0] = std::min(e[0], d);
    e[1] = std::max(e[1], d);
    e[2] = std::min(e[2], p.Z());
    e[3] = std::max(e[3], p.Z());
  }
  return e;
}

}  // namespace

Result<std::vector<Modeler::OpeningInfo>> Modeler::openings(const ObjectId& hostId) const {
  return openingsIn(document_, hostId);
}

std::optional<std::size_t> Modeler::openingOfFace(const ObjectId& hostId, const TopoDS_Face& worldFace) const {
  const Object* host = document_.find(hostId);
  if (!host || worldFace.IsNull()) return std::nullopt;
  const std::vector<OpeningExtent> extents = openingExtents(*host, document_.worldTransform(*host));
  if (extents.empty()) return std::nullopt;
  std::vector<gp_Pnt> corners;
  for (TopExp_Explorer v(worldFace, TopAbs_VERTEX); v.More(); v.Next())
    corners.push_back(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())));
  if (corners.size() < 3) return std::nullopt;
  const double tol = 10 * tolerance::kLinear;
  for (const OpeningExtent& e : extents) {
    // A face of the hole lies within the opening's outline, through the wall. The wall's own
    // faces around the hole reach past it.
    const gp_Vec u(gp::DZ().Crossed(e.normal));
    bool inside = true, through = false;
    double n0 = 1e300, n1 = -1e300;
    for (const gp_Pnt& p : corners) {
      const double d = gp_Vec(p.XYZ()).Dot(u), n = gp_Vec(p.XYZ()).Dot(gp_Vec(e.normal));
      inside &= d >= e.u0 - tol && d <= e.u1 + tol && p.Z() >= e.z0 - tol && p.Z() <= e.z1 + tol;
      n0 = std::min(n0, n);
      n1 = std::max(n1, n);
    }
    through = n1 - n0 > tol;  // it runs through the wall, not along its face
    if (inside && through) return e.index;
  }
  return std::nullopt;
}

Result<std::vector<std::size_t>> Modeler::openingIndices(const ObjectId& hostId,
                                                         const std::vector<std::string>& ids) const {
  using R = Result<std::vector<std::size_t>>;
  const auto list = openings(hostId);
  if (!list) return R::failure(list.status().message());
  std::vector<std::size_t> out;
  for (const std::string& id : ids) {
    const auto it = std::find_if(list->begin(), list->end(), [&](const OpeningInfo& o) { return o.id == id; });
    if (it == list->end()) return R::failure("No opening '" + id + "' in this object");
    out.push_back(it->index);
  }
  return out;
}

namespace {
// The host with one opening moved (not rebuilt yet), or why it cannot go there.
// `under`: how far under the wall's foot it may reach (a door let down to an earth floor); one there already stays there.
Result<Object> withOpeningMoved(const Document& document_, const ObjectId& hostId, std::size_t index,
                                const gp_Vec& worldDelta, double under = 0.0) {
  using R = Result<Object>;
  const Object* current = document_.find(hostId);
  if (!current) return R::failure("Object not found");
  if (current->locked) return R::failure("The object is locked");
  Object object = *current;
  ensureOpeningIds(object);
  const gp_Trsf world = document_.worldTransform(*current);
  bool found = false;
  for (const OpeningRef& o : rectangularOpenings(object)) {
    if (o.index != index) continue;
    found = true;
    const gp_Trsf frame = world * o.placement;
    const gp_Dir n = gp_Dir(o.rect->plane.normal).Transformed(frame);
    if (std::abs(n.Z()) > 1e-6) return R::failure("Only openings in a vertical face can be moved this way");
    // Keep the opening in its face: drop the part of the move through the wall.
    const gp_Vec u(gp::DZ().Crossed(n));
    const gp_Vec inFace = u * worldDelta.Dot(u) + gp_Vec(gp::DZ()) * worldDelta.Z();
    if (inFace.Magnitude() < tolerance::kLinear) return R::failure("The opening would not move");
    Recipe recipe = *o.operand->recipe;  // operands are shared snapshots: copy on write
    auto& rect = std::get<RectangleProfile>(recipe.base);
    rect.plane.origin.Translate(inFace.Transformed(frame.Inverted()));
    replaceOperand(object.recipe, o.path, 0, std::move(recipe));
    break;
  }
  if (!found) return R::failure("No opening " + std::to_string(index) + " in this object");
  const std::vector<OpeningExtent> extents = openingExtents(object, world);
  const TopoDS_Shape shape = document_.worldShape(*current);
  const std::vector<OpeningExtent> was = openingExtents(*current, world);
  for (const OpeningExtent& e : extents) {
    if (e.index != index) continue;
    auto wall = hostExtent(shape, gp_Vec(gp::DZ().Crossed(e.normal)));
    wall[2] += skirtDropOf(*current);  // lane sillwall: from the wall's foot
    double lowest = wall[2] - under;
    for (const OpeningExtent& o : was)
      if (o.index == index) lowest = std::min(lowest, o.z0);
    wall[2] = lowest;
    if (e.u0 < wall[0] - tolerance::kLinear || e.u1 > wall[1] + tolerance::kLinear ||
        e.z0 < wall[2] - tolerance::kLinear || e.z1 > wall[3] + tolerance::kLinear)
      return R::failure("The opening does not fit on the wall there");
    for (const OpeningExtent& other : extents)
      if (other.index != index && openingsOverlap(other, e.normal, e.u0, e.u1, e.z0, e.z1))
        return R::failure("The opening would overlap opening " + std::to_string(other.index));
  }
  return object;
}
}  // namespace

namespace {
// The wall's outer skirt and 水切り made again, open at the doors that reach under its foot (defined with the skirts).
void openSkirtAtDoors(const Document& document, Object& wall, const RegenContext& context);
}  // namespace

Status Modeler::moveOpening(const ObjectId& hostId, std::size_t index, const gp_Vec& worldDelta) {
  auto moved = withOpeningMoved(document_, hostId, index, worldDelta);
  if (!moved) return moved.status();
  openSkirtAtDoors(document_, moved.value(), document_.regenContext());
  return commitModified(std::move(moved.value()), "Move Opening");
}

Status Modeler::lowerDoorToFloor(const ObjectId& hostId, std::size_t index, double z) {
  const auto list = openings(hostId);
  if (!list) return list.status();
  for (const OpeningInfo& o : *list) {
    if (o.index != index) continue;
    if (std::abs(o.bottom - z) < tolerance::kLinear) return Status::success();
    auto moved = withOpeningMoved(document_, hostId, index, gp_Vec(0, 0, z - o.bottom), 600.0);
    if (!moved) return moved.status();
    openSkirtAtDoors(document_, moved.value(), document_.regenContext());
    return commitModified(std::move(moved.value()), "Door To Floor");
  }
  return Status::failure("No opening " + std::to_string(index) + " in this object");
}

Status Modeler::canMoveOpening(const ObjectId& hostId, std::size_t index, const gp_Vec& worldDelta) const {
  return withOpeningMoved(document_, hostId, index, worldDelta).status();
}

Status Modeler::placeOpening(const ObjectId& hostId, std::size_t index, std::optional<double> offset,
                             std::optional<double> sill) {
  for (const std::optional<double>& d : {offset, sill})
    if (d && (!std::isfinite(*d) || *d < -tolerance::kLinear))
      return Status::failure("Opening positions must not be negative");
  if (!offset && !sill) return Status::failure("Give an offset or a sill height");
  const auto list = openings(hostId);
  if (!list) return list.status();
  for (const OpeningInfo& o : *list) {
    if (o.index != index) continue;
    if (std::abs(o.normal.Z()) > 1e-6) return Status::failure("Only openings in a vertical face can be moved this way");
    const gp_Vec u(gp::DZ().Crossed(o.normal));
    return moveOpening(hostId, index,
                       u * (offset ? *offset - o.offset : 0.0) + gp_Vec(gp::DZ()) * (sill ? *sill - o.sill : 0.0));
  }
  return Status::failure("No opening " + std::to_string(index) + " in this object");
}

namespace {
// The left of a wall made by its tool, looking along its line (defined with the wall helpers).
std::optional<gp_Dir> wallLeftSide(const Document& document, const Object& o);
}  // namespace

Result<std::string> Modeler::copyOpening(const ObjectId& hostId, std::size_t index, const gp_Vec& worldDelta,
                                         const std::optional<ObjectId>& target) {
  using R = Result<std::string>;
  const auto list = openings(hostId);
  if (!list) return R::failure(list.status().message());
  const auto original = std::find_if(list->begin(), list->end(), [&](const OpeningInfo& o) { return o.index == index; });
  if (original == list->end()) return R::failure("No opening " + std::to_string(index) + " in this object");
  if (std::abs(original->normal.Z()) > 1e-6) return R::failure("Only openings in a vertical face can be copied");
  const ObjectId into = target.value_or(hostId);
  const Object* destination = document_.find(into);
  if (!destination) return R::failure("Object not found");
  if (destination->locked) return R::failure("'" + destination->name + "' is locked");
  gp_Dir normal = original->normal;
  gp_Pnt at;
  double sill = original->sill;
  if (into == hostId) {
    // In its own face: along the wall and up / down.
    const gp_Vec u(gp::DZ().Crossed(original->normal));
    const gp_Vec inFace = u * worldDelta.Dot(u) + gp_Vec(gp::DZ()) * worldDelta.Z();
    if (inFace.Magnitude() < tolerance::kLinear) return R::failure("The copy would lie on the opening itself");
    at = original->center.Translated(inFace);
    sill += inFace.Z();
    if (sill < -tolerance::kLinear) return R::failure("The opening does not fit on the wall there");
  } else {
    // Another wall: the side facing the original's way (a wall made by its tool), at the point given.
    if (const auto left = wallLeftSide(document_, *destination)) {
      const double facing = gp_Vec(*left).Dot(gp_Vec(original->normal));
      normal = facing >= 0 ? *left : left->Reversed();
    }
    at = gp_Pnt(worldDelta.XYZ());
    sill = std::max(sill, 0.0);  // a door let down to an earth floor stands on the other wall's foot
  }
  // What the openings were before: the new one is the one not among them.
  std::set<std::string> before;
  if (const auto there = openings(into)) {
    for (const OpeningInfo& o : *there) before.insert(o.id);
  }
  std::string fitting;
  if (const auto stored = document_.find(hostId)->attributes.find("opening_fittings");
      stored != document_.find(hostId)->attributes.end()) {
    const nlohmann::json all = nlohmann::json::parse(stored->second, nullptr, false);
    if (all.is_object() && all.contains(original->id)) fitting = all.at(original->id).dump();
  }
  std::string mark, product;
  if (const auto stored = document_.find(hostId)->attributes.find("opening_marks");
      stored != document_.find(hostId)->attributes.end()) {
    const nlohmann::json all = nlohmann::json::parse(stored->second, nullptr, false);
    if (all.is_object() && all.contains(original->id) && all.at(original->id).is_object()) {
      if (!all.at(original->id).value("fixed", false)) mark = all.at(original->id).value("mark", std::string());  // (a fixed one is the opening's alone)
      product = all.at(original->id).value("product", std::string());
    }
  }
  JoineryChange joinery;  // lane refcompare5
  if (const auto stored = document_.find(hostId)->attributes.find("opening_joinery"); stored != document_.find(hostId)->attributes.end()) {
    const nlohmann::json all = nlohmann::json::parse(stored->second, nullptr, false);
    if (all.is_object() && all.contains(original->id) && all.at(original->id).is_object())
      for (const auto& [key, to] : {std::pair{"material", &joinery.material}, std::pair{"finish", &joinery.finish}, std::pair{"hardware", &joinery.hardware},
                                    std::pair{"screen", &joinery.screen}, std::pair{"note", &joinery.note}})
        if (const std::string words = all.at(original->id).value(key, std::string()); !words.empty()) *to = words;
  }
  history_.beginGroup("Copy Opening");
  const auto cut = placeOpeningAt(into, normal, at, original->width, original->height, sill);
  if (!cut) {
    history_.abortGroup();
    return R::failure(cut.error());
  }
  const auto after = openings(into);
  std::optional<OpeningInfo> made;
  if (after)
    for (const OpeningInfo& o : *after)
      if (!before.count(o.id)) made = o;
  if (!made) {
    history_.abortGroup();
    return R::failure("The copy could not be found in the wall");
  }
  if (original->shape().raked()) {  // lane slopewin1
    if (const Status s = setOpeningTop(into, {made->index}, original->shape().leftHeight(), original->shape().rightHeight()); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  if (!fitting.empty()) {
    if (const Status s = setOpeningFittings(into, {made->index}, fitting); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  if (!mark.empty() || !product.empty()) {
    if (const Status s = setOpeningMarks(into, {made->index}, mark, product); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  if (joinery.material || joinery.finish || joinery.hardware || joinery.screen || joinery.note) {  // lane refcompare5
    if (const Status s = setJoinerySpec({{into, made->index}}, joinery); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  }
  history_.endGroup();
  return made->id;
}

Status Modeler::removeOpenings(const ObjectId& hostId, const std::vector<std::size_t>& indices) {
  const Object* current = document_.find(hostId);
  if (!current) return Status::failure("Object not found");
  if (current->locked) return Status::failure("The object is locked");
  if (indices.empty()) return Status::failure("Give the openings to remove");
  Object object = *current;
  ensureOpeningIds(object);
  std::set<std::string> ids;
  {
    const std::vector<OpeningRef> all = rectangularOpenings(object);
    for (const std::size_t index : indices) {
      const auto it = std::find_if(all.begin(), all.end(), [&](const OpeningRef& o) { return o.index == index; });
      if (it == all.end()) return Status::failure("No opening " + std::to_string(index) + " in this object");
      ids.insert(it->operand->id);
    }
  }
  nlohmann::json fittings = storedFittings(object);
  for (const std::string& id : ids) {
    // One at a time: removing an operand shifts the paths of the others.
    for (const OpeningRef& o : rectangularOpenings(object)) {
      if (o.operand->id != id) continue;
      eraseOperand(object.recipe, o.path);
      break;
    }
    fittings.erase(id);
  }
  if (object.attributes.count("opening_fittings")) object.attributes["opening_fittings"] = fittings.dump();
  if (const auto stored = object.attributes.find("opening_joinery"); stored != object.attributes.end()) {  // lane refcompare5
    nlohmann::json all = nlohmann::json::parse(stored->second, nullptr, false);
    if (all.is_object())
      for (const std::string& id : ids) all.erase(id);
    if (!all.is_object() || all.empty()) object.attributes.erase(stored);
    else stored->second = all.dump();
  }
  gp_Trsf placement = object.transform;
  collapseSubtracts(object.recipe, placement);
  object.transform = placement;
  object.faceMaterials.clear();
  object.hiddenEdges.clear();
  if (const Status built = rebuild(object, document_.regenContext()); !built) return built;
  // Painted faces stay painted: carried from the wall as it was, in the new wall's own frame.
  carryMaterials(object, {{current, object.transform.Inverted() * current->transform}});
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Remove Opening"));
  return Status::success();
}

Result<std::vector<Modeler::OpeningInfo>> Modeler::openingsIn(const Document& document_, const ObjectId& hostId) {
  const Object* host = document_.find(hostId);
  if (!host) return Result<std::vector<OpeningInfo>>::failure("Object not found");
  const gp_Trsf world = document_.worldTransform(*host);
  std::vector<OpeningInfo> out;
  for (const OpeningRef& o : rectangularOpenings(*host)) {
    OpeningInfo info;
    info.index = o.index;
    info.id = openingKey(o);
    info.name = o.operand->name;
    info.width = std::abs(o.rect->width);
    info.height = std::abs(o.rect->height);
    info.center = openingPoint(world, o, o.rect->width / 2, o.rect->height / 2);
    info.bottom = std::numeric_limits<double>::max();
    info.normal = gp_Dir(o.rect->plane.normal).Transformed(world * o.placement);
    const gp_Vec along = std::abs(info.normal.Z()) < 1.0 - 1e-9 ? gp_Vec(gp::DZ().Crossed(info.normal)) : gp_Vec();
    double a0 = 1e300, a1 = -1e300;
    for (double u : {0.0, o.rect->width}) {
      for (double v : {0.0, o.rect->height}) {
        const gp_Pnt p = openingPoint(world, o, u, v);
        info.bottom = std::min(info.bottom, p.Z());
        a0 = std::min(a0, gp_Vec(p.XYZ()).Dot(along));
        a1 = std::max(a1, gp_Vec(p.XYZ()).Dot(along));
      }
    }
    info.along = a1 - a0;
    if (o.rect->raked()) {  // lane slopewin1: which end is the left one, seen from the cut side
      const bool startLeft = gp_Vec(openingPoint(world, o, 0, 0), openingPoint(world, o, o.rect->width, 0)).Dot(along) > 0;
      info.dropLeft = startLeft ? o.rect->dropStart : o.rect->dropEnd;
      info.dropRight = startLeft ? o.rect->dropEnd : o.rect->dropStart;
    }
    if (along.Magnitude() > 0.5) {
      auto wall = hostExtent(document_.worldShape(*host), along);
      wall[2] += skirtDropOf(*host);  // lane sillwall: the sill height is from the wall's foot
      info.offset = a0 - wall[0];
      info.sill = info.bottom - wall[2];
    }
    // The cutter is extruded through the host from the face: its distance is the thickness.
    for (const auto& m : o.operand->recipe->modifiers)
      if (const auto* e = std::get_if<ExtrudeOp>(&m)) info.depth = std::abs(e->distance);
    out.push_back(info);
  }
  return out;
}

Status Modeler::setOpeningFittings(const ObjectId& hostId, const std::vector<std::size_t>& indices,
                                   const std::string& fitting) {
  const Object* host = document_.find(hostId);
  if (!host) return Status::failure("Object not found");
  const auto list = openings(hostId);
  if (!list) return list.status();
  if (list->empty()) return Status::failure("この物には開口がありません。窓・戸のある壁を選びます（開口の一覧は list_openings）");
  // docs/171: a fitting type by its name: its kind and sizes, the hands given kept.
  std::string given = fitting;
  {
    const nlohmann::json in = nlohmann::json::parse(fitting, nullptr, false);
    if (in.is_object() && in.contains("type_name") && !in.contains("type")) {
      const auto types = fittingTypes();
      const auto found = in.at("type_name").is_string() ? types.find(in.at("type_name").get<std::string>()) : types.end();
      if (found == types.end()) return Status::failure("No fitting type of that name is registered");
      nlohmann::json merged = nlohmann::json::parse(found->second);
      takeHands(in, merged);
      merged["type_name"] = found->first;
      given = merged.dump();
    }
  }
  const auto checked = draw::normalizeFitting(given);
  if (!checked) return checked.status();
  // Fittings are kept under the openings' ids, so they stay with their openings when another
  // one is removed. Openings from before ids existed get theirs here.
  Object object = *host;
  ensureOpeningIds(object);
  nlohmann::json all = storedFittings(object);
  nlohmann::json value = nlohmann::json::parse(*checked);
  // Lane fittings1: a 雨戸・窓シャッター stays on the window given another fitting that says nothing of it ("none": taken away).
  const nlohmann::json asked = nlohmann::json::parse(given, nullptr, false);
  if (asked.contains("cover") && !value.contains("cover")) value["cover"] = "none";
  std::vector<std::size_t> targets = indices;
  if (targets.empty())
    for (const auto& o : *list) targets.push_back(o.index);
  const std::vector<OpeningRef> refs = rectangularOpenings(object);
  for (const std::size_t index : targets) {
    const auto it = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& o) { return o.index == index; });
    if (it == refs.end()) return Status::failure("No opening " + std::to_string(index));
    if (const auto was = all.find(openingKey(*it)); was != all.end() && was->is_object() && was->value("type", std::string()) != value.at("type").get<std::string>()) {
      const auto info = std::find_if(list->begin(), list->end(), [&](const auto& o) { return o.index == index; });
      forgetFormerFitting(object, openingKey(*it), *was, value, info == list->end() ? 0.0 : info->sill);
    }
    if (value.at("type") == "none") {
      all.erase(openingKey(*it));
    } else {
      nlohmann::json its = value;  // lane fittings1
      if (all.contains(openingKey(*it))) draw::keepCover(all.at(openingKey(*it)), its);
      if (its.value("cover", std::string()) == "none") its.erase("cover");
      all[openingKey(*it)] = its;
    }
  }
  object.attributes["opening_fittings"] = all.dump();
  // Lane smallfix8: a fitting given takes away the decision "建具なし" (opening_no_fitting).
  if (const auto stored = object.attributes.find("opening_no_fitting"); stored != object.attributes.end()) {
    nlohmann::json without = nlohmann::json::parse(stored->second, nullptr, false);
    if (without.is_object()) {
      for (const auto& [key, unused] : all.items()) without.erase(key);
      if (without.empty()) object.attributes.erase(stored);
      else stored->second = without.dump();
    }
  }
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Set Attribute"));
  return Status::success();
}

namespace {
constexpr const char* kTypeName = "type_name";

nlohmann::json typeRegister(const Document& d) {
  nlohmann::json j = nlohmann::json::parse(d.settings().elementTypes, nullptr, false);
  return j.is_object() ? j : nlohmann::json::object();
}
const char* partOfKind(const std::string& kind) { return kind == "slab" ? "floor" : kind == "roof" ? "roof" : ""; }
void putValues(nlohmann::json& entry, const Modeler::ElementTypeChange& c) {
  if (c.thickness) entry["thickness"] = *c.thickness;
  if (c.pitch) entry["pitch"] = *c.pitch;
  if (c.eave) entry["eave"] = *c.eave;
  if (c.gableEave) entry["gable_eave"] = *c.gableEave;
}
Modeler::ElementTypeChange valuesOf(const nlohmann::json& entry) {
  Modeler::ElementTypeChange c;
  if (entry.contains("thickness")) c.thickness = entry.at("thickness").get<double>();
  if (entry.contains("pitch")) c.pitch = entry.at("pitch").get<double>();
  if (entry.contains("eave")) c.eave = entry.at("eave").get<double>();
  if (entry.contains("gable_eave")) c.gableEave = entry.at("gable_eave").get<double>();
  return c;
}
std::string typeValuesError(const std::string& part, const Modeler::ElementTypeChange& c) {
  if (part != "floor" && part != "roof") return "A type is for a floor or a roof";
  if (part == "floor" && (c.pitch || c.eave || c.gableEave)) return "A floor type has a thickness only";
  if (!c.thickness && !c.pitch && !c.eave && !c.gableEave) return "Give the type a value (thickness, pitch, eaves)";
  auto in = [](const std::optional<double>& v, double lo, double hi) { return !v || (std::isfinite(*v) && *v >= lo && *v <= hi); };
  if (!in(c.thickness, 10.0, 2000.0)) return "A type's thickness is 10 to 2000";
  if (c.pitch && !(std::isfinite(*c.pitch) && *c.pitch > 0.0 && *c.pitch <= 30.0)) return "A roof's pitch is above 0 and at most 30";
  if (!in(c.eave, 0.0, 3000.0) || !in(c.gableEave, 0.0, 3000.0)) return "A roof's overhangs are 0 to 3000";
  return {};
}
}  // namespace

Status Modeler::setTypeName(const std::vector<ObjectId>& ids, const std::string& name) {
  if (ids.empty()) return Status::failure("Nothing selected");
  if (letterCount(name) > 40 || name.find_first_of("\r\n") != std::string::npos)  // lane houses5: letters, not bytes (13 in Japanese)
    return Status::failure("種類名は 1 行・40 文字までです");
  const nlohmann::json reg = typeRegister(document_);
  const nlohmann::json* registered = !name.empty() && reg.contains(name) ? &reg.at(name) : nullptr;
  ChangeSet changes(document_);
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o) return Status::failure("Object not found");
    const std::string kind = attributeOf(*o, "kind");
    if (kind != "slab" && kind != "roof") return Status::failure("Type names are for slabs and roofs ('" + o->name + "' is neither)");
    if (o->locked) return Status::failure("'" + o->name + "' is locked");
    if (registered && registered->value("part", "") != partOfKind(kind))
      return Status::failure("'" + name + "' is registered as a " + registered->value("part", "") + " type ('" + o->name + "' is not one)");
    Object named = *o;
    if (name.empty()) named.attributes.erase(kTypeName);
    else named.attributes[kTypeName] = name;
    changes.modify(named);
  }
  if (!registered) {
    history_.execute(changes.build("Set Type Name"));
    return Status::success();
  }
  // A registered type: named and given its values, in one step.
  history_.beginGroup("Set Type Name");
  history_.execute(changes.build("Set Type Name"));
  if (const Status s = applyElementValues(ids, valuesOf(*registered)); !s) {
    history_.abortGroup();
    return s;
  }
  history_.endGroup();
  return Status::success();
}

Status Modeler::applyElementValues(const std::vector<ObjectId>& ids, const ElementTypeChange& change) {
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o) return Status::failure("Object not found");
    const std::string kind = attributeOf(*o, "kind");
    if (kind == "slab") {
      if (!change.thickness) continue;
      MemberChange c;
      c.thickness = *change.thickness;
      c.keep = "top";
      if (const auto done = changeMember(id, c); !done) return Status::failure(done.error());
    } else if (kind == "roof") {
      const auto info = roofInfo(id);
      if (!info) return Status::failure(info.error());
      geom::RoofSpec spec = info->spec;
      if (change.thickness) spec.thickness = *change.thickness;
      if (change.pitch) spec.pitch = *change.pitch;
      if (change.eave) spec.eave = *change.eave;
      if (change.gableEave) spec.gableEave = *change.gableEave;
      if (const Status s = changeRoof(id, spec); !s) return s;
    }
  }
  return Status::success();
}

std::vector<Modeler::ElementTypeDefinition> Modeler::elementTypes() const {
  std::vector<ElementTypeDefinition> out;
  const nlohmann::json reg = typeRegister(document_);  // kept: items() refers into it
  for (const auto& [name, entry] : reg.items()) {
    if (!entry.is_object() || entry.value("part", "") == "fitting") continue;  // fitting types: fittingTypes()
    ElementTypeDefinition t{name, entry.value("part", ""), valuesOf(entry), {}};
    if (entry.contains("layers") && entry.at("layers").is_array())
      for (const auto& l : entry.at("layers")) t.layers.push_back({l.value("name", ""), l.value("thickness", 0.0)});
    out.push_back(std::move(t));
  }
  return out;
}

// The layers of a slab's or roof's type, down from its top (their lower edges, the last one its underside); empty when it has
// none or they no longer add up to its thickness.
static std::vector<double> typeLayerEdges(const Document& document, const Object& element) {
  const std::string kind = attributeOf(element, "kind");
  if (kind != "slab" && kind != "roof") return {};
  const std::string name = attributeOf(element, kTypeName);
  if (name.empty()) return {};
  const nlohmann::json reg = typeRegister(document);
  if (!reg.contains(name)) return {};
  const nlohmann::json& entry = reg.at(name);
  if (entry.value("part", "") != partOfKind(kind) || !entry.contains("layers") || !entry.at("layers").is_array()) return {};
  std::vector<double> depths;
  double sum = 0.0;
  for (const auto& l : entry.at("layers")) depths.push_back(sum += l.value("thickness", 0.0));
  if (depths.empty()) return {};
  double thickness = 0.0;
  if (kind == "roof") {
    // Across the slope, as the roof was made.
    const nlohmann::json spec = nlohmann::json::parse(attributeOf(element, "roof_spec"), nullptr, false);
    if (!spec.is_object()) return {};
    thickness = spec.value("thickness", 0.0);
  } else {
    const TopoDS_Shape shape = document.worldShape(element);
    if (shape.IsNull()) return {};
    const Bnd_Box b = geom::exactBounds(shape);
    if (b.IsVoid()) return {};
    thickness = b.CornerMax().Z() - b.CornerMin().Z();
  }
  if (std::abs(thickness - sum) > 0.5) return {};
  return depths;
}

std::vector<double> Modeler::typeLayerDepths(const Document& document, const Object& element) {
  std::vector<double> depths = typeLayerEdges(document, element);
  if (!depths.empty()) depths.pop_back();  // the lines between two layers: none in one of a single layer
  return depths;
}

Result<int> Modeler::defineElementType(const std::string& name, const std::string& part, const ElementTypeChange& given,
                                       const std::optional<std::vector<TypeLayer>>& layers) {
  using R = Result<int>;
  if (name.empty() || letterCount(name) > 40 || name.find_first_of("\r\n") != std::string::npos)  // lane houses5
    return R::failure("種類名は 1 行・40 文字までです（空にはできません）");
  ElementTypeChange values = given;
  nlohmann::json layerList = nlohmann::json::array();
  if (layers && !layers->empty()) {
    double sum = 0.0;
    for (const TypeLayer& l : *layers) {
      if (l.name.empty() || letterCount(l.name) > 40 || l.name.find_first_of("\r\n") != std::string::npos)  // lane houses5
        return R::failure("層の名前は 1 行・40 文字までです（空にはできません）");
      if (!(std::isfinite(l.thickness) && l.thickness > 0.0 && l.thickness <= 1000.0)) return R::failure("A layer is above 0 and at most 1000 thick");
      sum += l.thickness;
      layerList.push_back({{"name", l.name}, {"thickness", l.thickness}});
    }
    if (values.thickness && std::abs(*values.thickness - sum) > 0.5)
      return R::failure("The layers add up to " + std::to_string(static_cast<int>(std::lround(sum))) + ", not the thickness given");
    values.thickness = sum;
  } else if (layers && !values.thickness && !values.pitch && !values.eave && !values.gableEave) {
    // Only taking the layers off: the thickness as registered.
    const nlohmann::json reg = typeRegister(document_);
    if (reg.contains(name) && reg.at(name).contains("thickness")) values.thickness = reg.at(name).at("thickness").get<double>();
  }
  if (const std::string error = typeValuesError(part, values); !error.empty()) return R::failure(error);
  std::vector<ObjectId> named;
  for (const Object& o : document_.objects()) {
    if (attributeOf(o, kTypeName) != name) continue;
    const std::string kind = attributeOf(o, "kind");
    if (kind != "slab" && kind != "roof") continue;
    if (partOfKind(kind) != part) return R::failure("'" + name + "' is used by " + (part == "floor" ? "roofs" : "floors"));
    if (o.locked) return R::failure("'" + o.name + "' is locked");
    named.push_back(o.id);
  }
  nlohmann::json reg = typeRegister(document_);
  nlohmann::json entry = reg.contains(name) && reg.at(name).value("part", "") == part ? reg.at(name) : nlohmann::json::object();
  entry["part"] = part;
  putValues(entry, values);
  if (layers && layers->empty()) entry.erase("layers");
  else if (layers) entry["layers"] = layerList;
  reg[name] = entry;
  history_.beginGroup("Define Type");
  editSettings(document_, history_, "Define Type", [&](PersistentSettings& s) { s.elementTypes = reg.dump(); });
  if (const Status s = applyElementValues(named, values); !s) {
    history_.abortGroup();
    return R::failure(s.message());
  }
  history_.endGroup();
  return static_cast<int>(named.size());
}

Result<int> Modeler::setRoofType(const std::vector<ObjectId>& ids, const std::string& type) {  // docs/lanes/rooflayers.md
  using R = Result<int>;
  if (ids.empty()) return R::failure("Nothing selected");
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o) return R::failure("Object not found");
    if (attributeOf(*o, "kind") != "roof") return R::failure("屋根の種類は屋根に選びます（" + o->name + " は屋根ではありません）");
    if (o->locked) return R::failure("'" + o->name + "' is locked");
  }
  const construction::RoofType* t = type.empty() ? nullptr : construction::roofType(type);
  if (!type.empty() && !t) return R::failure("屋根の種類がありません: " + type + "（roof_types で一覧）");
  history_.beginGroup("Roof Type");
  auto fail = [&](const std::string& why) {
    history_.abortGroup();
    return R::failure(why);
  };
  if (const Status s = setTypeName(ids, t ? t->name : std::string()); !s) return fail(s.message());
  int changed = static_cast<int>(ids.size());
  if (t) {
    std::vector<TypeLayer> layers;
    for (const auto& l : t->layers) layers.push_back({l.name, l.thickness});
    // Lane fuzz2: registered already with these layers, the thicknesses given there stay (set_roof_rafter_layer).
    for (const auto& known : elementTypes())
      if (known.name == t->name && known.part == "roof" && known.layers.size() == layers.size() &&
          std::equal(layers.begin(), layers.end(), known.layers.begin(), [](const TypeLayer& a, const TypeLayer& b) { return a.name == b.name; }))
        layers = known.layers;
    const auto defined = defineElementType(t->name, "roof", {}, layers);
    if (!defined) return fail(defined.error());
    changed = *defined;
  }
  const BuildUpLoads loads = loadsForBuildUp(document_, ids, type);  // lane guidefix1: before the roofs change
  if (const Status s = setAttribute(ids, "roof_type", type); !s) return fail(s.message());
  if (loads.carried)
    if (const Status s = setLoadInputs(loads.text); !s) return fail(s.message());
  history_.endGroup();
  return changed;
}

std::optional<double> Modeler::frameRafterDepth(const Document& document, const Object& roof) {  // lane nobori4
  const TopoDS_Shape shape = document.worldShape(roof);
  if (shape.IsNull()) return std::nullopt;
  const Bnd_Box box = geom::exactBounds(shape);
  if (box.IsVoid()) return std::nullopt;
  double deepest = 0.0;
  for (const Object& o : document.objects()) {
    if (attributeOf(o, "kind") != "rafter") continue;
    const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
    const auto* d = instance ? document.findDefinition(instance->definitionId) : nullptr;
    if (!d) continue;
    const Bnd_Box at = document.worldBounds(o);
    if (at.IsVoid()) continue;
    const gp_Pnt mid((at.CornerMin().XYZ() + at.CornerMax().XYZ()) / 2);
    if (mid.X() < box.CornerMin().X() || mid.X() > box.CornerMax().X() || mid.Y() < box.CornerMin().Y() ||
        mid.Y() > box.CornerMax().Y())
      continue;
    for (const auto& inner : d->objects)
      if (const auto* m = std::get_if<LinearMember>(&inner.recipe.base)) deepest = std::max(deepest, m->section.depth);
  }
  if (deepest > 0) return deepest;
  try {
    const auto patch = document.settings().constructionOverrides.find("timber");
    const std::string overrides = patch == document.settings().constructionOverrides.end() ? "{}" : patch->second;
    const nlohmann::json data = nlohmann::json::parse(construction::guideData("timber", overrides));
    const std::string id = data.at("roles").at("entries").at("rafter").at("default_section").get<std::string>();
    const double depth = construction::section(id, overrides).depth;
    if (depth > 0) return depth;
  } catch (const std::exception&) {
  }
  return std::nullopt;
}

Result<double> Modeler::fitRoofRafterLayer(const std::vector<ObjectId>& ids, std::optional<double> depth) {  // lane nobori4
  using R = Result<double>;
  if (ids.empty()) return R::failure("Nothing selected");
  if (depth && (!std::isfinite(*depth) || *depth < 1 || *depth > 600)) return R::failure("垂木の層の厚さは 1〜600 mm です");
  struct Job {
    std::string name;
    std::vector<TypeLayer> layers;
  };
  std::vector<Job> jobs;
  double taken = 0.0;
  const auto registered = elementTypes();
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o) return R::failure("Object not found");
    if (attributeOf(*o, "kind") != "roof") return R::failure("垂木の層は屋根に合わせます（" + o->name + " は屋根ではありません）");
    if (o->locked) return R::failure("'" + o->name + "' is locked");
    const construction::RoofType* t = roofTypeOf(*o);
    if (!t) return R::failure("屋根の構成を選んでから合わせます（" + o->name + "）");
    std::vector<std::string> core;
    for (const auto& l : t->layers)
      if (l.role == "core") core.push_back(l.name);
    if (core.empty()) return R::failure("「" + t->name + "」には垂木の層がありません（登り梁・野地直張り）");
    const auto d = depth ? depth : frameRafterDepth(document_, *o);
    if (!d) return R::failure("架構の垂木の断面が読めません（架構を作るか、厚さを入れます）");
    taken = *d;
    const auto type = std::find_if(registered.begin(), registered.end(), [&](const auto& e) { return e.name == t->name; });
    std::vector<TypeLayer> layers;
    if (type != registered.end() && !type->layers.empty()) layers = type->layers;
    else
      for (const auto& l : t->layers) layers.push_back({l.name, l.thickness});
    for (TypeLayer& l : layers)
      if (std::find(core.begin(), core.end(), l.name) != core.end()) l.thickness = *d;
    const auto same = std::find_if(jobs.begin(), jobs.end(), [&](const Job& j) { return j.name == t->name; });
    if (same == jobs.end()) jobs.push_back({t->name, layers});
    else same->layers = layers;
  }
  history_.beginGroup("Rafter Layer");
  for (const Job& j : jobs) {
    const auto defined = defineElementType(j.name, "roof", {}, j.layers);
    if (!defined) {
      history_.abortGroup();
      return R::failure(defined.error());
    }
  }
  history_.endGroup();
  return taken;
}

Result<int> Modeler::setRoofTiles(const std::vector<ObjectId>& ids, const std::optional<std::string>& shape,
                                  const std::optional<std::string>& nails) {  // docs/lanes/smallrules.md
  using R = Result<int>;
  if (ids.empty()) return R::failure("Nothing selected");
  if (shape && !shape->empty() && *shape != "J" && *shape != "S" && *shape != "F")
    return R::failure("瓦の形は J・S・F のどれかです（\"\" で消す）: " + *shape);
  if (nails && !nails->empty() && *nails != "1" && *nails != "2")
    return R::failure("平部のくぎ等の本数は \"1\"（1 本）か \"2\"（2 本以上）です（\"\" で消す）: " + *nails);
  ChangeSet changes(document_);
  int changed = 0;
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return R::failure("Object not found");
    if (attributeOf(*current, "kind") != "roof") return R::failure("瓦は屋根に入れます（" + current->name + " は屋根ではありません）");
    if (current->locked) return R::failure("'" + current->name + "' is locked");
    Object o = *current;
    const auto put = [&](const char* key, const std::optional<std::string>& v) {
      if (!v) return;
      if (v->empty()) o.attributes.erase(key);
      else o.attributes[key] = *v;
    };
    put("tile_shape", shape);
    put("tile_nails", nails);
    if (o.attributes == current->attributes) continue;
    changes.modify(o);
    ++changed;
  }
  if (changed > 0) history_.execute(changes.build("Roof Tiles"));
  return changed;
}

Result<int> Modeler::registerElementType(const ObjectId& id) {
  using R = Result<int>;
  const Object* o = document_.find(id);
  if (!o) return R::failure("Object not found");
  const std::string name = attributeOf(*o, kTypeName);
  if (name.empty()) return R::failure("It has no type name: give it one first");
  const std::string kind = attributeOf(*o, "kind");
  ElementTypeChange values;
  if (kind == "roof") {
    const auto info = roofInfo(id);
    if (!info) return R::failure(info.error());
    values.thickness = info->spec.thickness;
    values.pitch = info->spec.pitch;
    values.eave = info->spec.eave;
    values.gableEave = info->spec.gableEave;
  } else if (kind == "slab") {
    const auto info = memberInfo(id);
    if (!info) return R::failure(info.error());
    for (const auto& field : info->fields)
      if (field.key == "thickness") values.thickness = field.value;
    if (!values.thickness) return R::failure("Its thickness cannot be read");
  } else {
    return R::failure("Types are for slabs and roofs");
  }
  const auto changed = defineElementType(name, partOfKind(kind), values);
  if (!changed) return changed;
  return *changed - 1;  // the others
}

std::map<std::string, std::string> Modeler::fittingTypes() const {
  std::map<std::string, std::string> out;
  const nlohmann::json reg = typeRegister(document_);
  for (const auto& [name, entry] : reg.items())
    if (entry.is_object() && entry.value("part", "") == "fitting" && entry.contains("fitting")) out[name] = entry.at("fitting").dump();
  return out;
}

namespace {
// Every wall's fittings of a type's name, rewritten by `rewrite` (nullopt: as they are).
ChangeSet fittingsOfType(const Document& document, const std::string& name,
                         const std::function<std::optional<nlohmann::json>(const nlohmann::json&)>& rewrite, int& count) {
  ChangeSet changes(document);
  for (const Object& o : document.objects()) {
    const auto stored = o.attributes.find("opening_fittings");
    if (stored == o.attributes.end()) continue;
    nlohmann::json all = nlohmann::json::parse(stored->second, nullptr, false);
    if (!all.is_object()) continue;
    bool any = false;
    Object object = o;
    std::optional<std::vector<Modeler::OpeningInfo>> list;
    for (auto& [key, fitting] : all.items()) {
      if (!fitting.is_object() || fitting.value("type_name", std::string()) != name) continue;
      if (const auto next = rewrite(fitting)) {
        if (fitting.value("type", std::string()) != next->value("type", std::string())) {  // lane detailfix1: the type is of another kind now
          if (!list) {
            const auto read = Modeler::openingsIn(document, o.id);
            list = read ? *read : std::vector<Modeler::OpeningInfo>{};
          }
          const auto info = std::find_if(list->begin(), list->end(), [&, id = key](const auto& op) { return op.id == id; });
          forgetFormerFitting(object, key, fitting, *next, info == list->end() ? 0.0 : info->sill);
        }
        fitting = *next;
        any = true;
        ++count;
      }
    }
    if (!any) continue;
    object.attributes["opening_fittings"] = all.dump();
    changes.modify(object);
  }
  return changes;
}
}  // namespace

std::optional<Modeler::FittingOpeningSize> Modeler::fittingOpeningSize(const std::string& name) const {
  const auto reg = typeRegister(document_);
  const auto entry = reg.find(name);
  if (entry == reg.end() || !entry->is_object() || entry->value("part", "") != "fitting") return std::nullopt;
  const auto size = entry->find("opening_size");
  if (size == entry->end() || !size->is_object()) return std::nullopt;
  for (const char* key : {"width", "height", "sill"})
    if (!size->contains(key) || !size->at(key).is_number()) return std::nullopt;
  return FittingOpeningSize{size->at("width").get<double>(), size->at("height").get<double>(),
                            size->at("sill").get<double>()};
}

Result<int> Modeler::defineFittingType(const std::string& name, const std::string& fitting, const ObjectId& host,
                                     std::size_t index, std::optional<FittingOpeningSize> openingSize) {
  using R = Result<int>;
  if (name.empty() || name.size() > 120 || name.find_first_of("\r\n") != std::string::npos)
    return R::failure("A type name is one line of at most 40 characters");
  nlohmann::json in = nlohmann::json::parse(fitting, nullptr, false);
  if (!in.is_object()) return R::failure("fitting needs {\"type\": ...}");
  // The type is its kind and sizes; the hands are each opening's own.
  for (const char* key : {"type_name", "hinge", "swing", "slide", "fold"})
    if (std::string(key) == "type_name" || handOf(in, key)) in.erase(key);
  const auto checked = draw::normalizeFitting(in.dump());
  if (!checked) return R::failure(checked.error());
  nlohmann::json type = nlohmann::json::parse(*checked);
  for (const char* key : kFittingHands)
    if (handOf(type, key)) type.erase(key);
  if (type.value("type", std::string()) == "none") return R::failure("A fitting type is a door or a window, not none");
  nlohmann::json reg = typeRegister(document_);
  if (reg.contains(name) && reg.at(name).value("part", "") != "fitting") return R::failure("'" + name + "' is a type of floors or roofs");
  if (!host.empty()) {
    const auto list = openings(host);
    if (!list) return R::failure(list.error());
    const auto source = std::find_if(list->begin(), list->end(), [index](const OpeningInfo& op) { return op.index == index; });
    if (source == list->end()) return R::failure("No opening " + std::to_string(index));
    if (!openingSize) openingSize = FittingOpeningSize{source->width, source->height, source->sill};
  }
  if (!openingSize) openingSize = fittingOpeningSize(name);
  if (openingSize) {
    const auto [w, h, sill] = *openingSize;
    if (!std::isfinite(w) || !std::isfinite(h) || !std::isfinite(sill) ||
        w <= tolerance::kMinDimension || h <= tolerance::kMinDimension || sill < 0)
      return R::failure("Opening width and height must be positive and sill must be nonnegative");
  }
  reg[name] = {{"part", "fitting"}, {"fitting", type}};
  if (openingSize)
    reg[name]["opening_size"] = {{"width", openingSize->width}, {"height", openingSize->height}, {"sill", openingSize->sill}};
  int count = 0;
  ChangeSet changes = fittingsOfType(document_, name, [&](const nlohmann::json& old) -> std::optional<nlohmann::json> {
    nlohmann::json next = type;
    takeHands(old, next);
    draw::keepCover(old, next);  // lane fittings1
    next["type_name"] = name;
    const auto again = draw::normalizeFitting(next.dump());
    if (!again) return std::nullopt;
    return nlohmann::json::parse(*again);
  }, count);
  history_.beginGroup("Define Fitting Type");
  editSettings(document_, history_, "Define Fitting Type", [&](PersistentSettings& s) { s.elementTypes = reg.dump(); });
  if (count > 0) history_.execute(changes.build("Define Fitting Type"));
  if (!host.empty()) {
    // The opening it was registered from takes the name (its hands kept).
    nlohmann::json own = {{"type_name", name}};
    const nlohmann::json given = nlohmann::json::parse(fitting, nullptr, false);
    if (given.is_object()) takeHands(given, own);
    if (const Status s = setOpeningFittings(host, {index}, own.dump()); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
    ++count;
  }
  history_.endGroup();
  return count;
}

Result<int> Modeler::removeFittingType(const std::string& name) {
  using R = Result<int>;
  nlohmann::json reg = typeRegister(document_);
  if (!reg.contains(name) || reg.at(name).value("part", "") != "fitting") return R::failure("No fitting type '" + name + "' is registered");
  reg.erase(name);
  int count = 0;
  ChangeSet changes = fittingsOfType(document_, name, [](const nlohmann::json& old) -> std::optional<nlohmann::json> {
    nlohmann::json next = old;
    next.erase("type_name");
    return next;
  }, count);
  history_.beginGroup("Remove Fitting Type");
  editSettings(document_, history_, "Remove Fitting Type", [&](PersistentSettings& s) { s.elementTypes = reg.dump(); });
  if (count > 0) history_.execute(changes.build("Remove Fitting Type"));
  history_.endGroup();
  return count;
}

Status Modeler::removeElementType(const std::string& name) {
  nlohmann::json reg = typeRegister(document_);
  if (!reg.contains(name)) return Status::failure("No type '" + name + "' is registered");
  if (reg.at(name).value("part", "") == "fitting") return Status::failure("'" + name + "' is a fitting type: remove it as one");
  reg.erase(name);
  editSettings(document_, history_, "Remove Type", [&](PersistentSettings& s) { s.elementTypes = reg.dump(); });
  return Status::success();
}

Result<int> Modeler::changeElementType(const std::string& name, const ElementTypeChange& change) {
  using R = Result<int>;
  if (name.empty()) return R::failure("Name the type to change");
  std::vector<ObjectId> slabs, roofs;
  for (const Object& o : document_.objects()) {
    if (attributeOf(o, kTypeName) != name) continue;
    const std::string kind = attributeOf(o, "kind");
    if (kind == "slab") slabs.push_back(o.id);
    else if (kind == "roof") roofs.push_back(o.id);
  }
  if (slabs.empty() && roofs.empty()) return R::failure("Nothing has the type '" + name + "'");
  history_.beginGroup("Change Type");
  std::vector<ObjectId> all = slabs;
  all.insert(all.end(), roofs.begin(), roofs.end());
  if (const Status s = applyElementValues(all, change); !s) {
    history_.abortGroup();
    return R::failure(s.message());
  }
  // A registered type (docs/149) changes with them.
  nlohmann::json reg = typeRegister(document_);
  if (reg.contains(name)) {
    ElementTypeChange kept = change;
    if (reg.at(name).value("part", "") == "floor") kept.pitch = kept.eave = kept.gableEave = std::nullopt;
    putValues(reg[name], kept);
    editSettings(document_, history_, "Change Type", [&](PersistentSettings& s) { s.elementTypes = reg.dump(); });
  }
  history_.endGroup();
  return static_cast<int>(all.size());
}

Result<int> Modeler::matchElementType(const ObjectId& id) {
  using R = Result<int>;
  const Object* o = document_.find(id);
  if (!o) return R::failure("Object not found");
  const std::string name = attributeOf(*o, kTypeName);
  if (name.empty()) return R::failure("It has no type name: give it one first");
  int others = 0;
  for (const Object& other : document_.objects()) others += other.id != id && attributeOf(other, kTypeName) == name;
  if (others == 0) return 0;
  ElementTypeChange change;
  if (attributeOf(*o, "kind") == "roof") {
    const auto info = roofInfo(id);
    if (!info) return R::failure(info.error());
    change.thickness = info->spec.thickness;
    change.pitch = info->spec.pitch;
    change.eave = info->spec.eave;
    change.gableEave = info->spec.gableEave;
  } else {
    const auto info = memberInfo(id);
    if (!info) return R::failure(info.error());
    for (const auto& field : info->fields)
      if (field.key == "thickness") change.thickness = field.value;
    if (!change.thickness) return R::failure("Its thickness cannot be read");
  }
  const auto changed = changeElementType(name, change);
  if (!changed) return changed;
  return others;
}

Result<ObjectId> Modeler::makeCanopy(const ObjectId& host, std::size_t index, const CanopySpec& spec) {
  using R = Result<ObjectId>;
  if (!(spec.depth >= 100.0 && spec.depth <= 5000.0)) return R::failure("A canopy stands out 100 to 5000");
  if (!(spec.thickness >= 10.0 && spec.thickness <= 500.0)) return R::failure("A canopy is 10 to 500 thick");
  if (!(spec.extra >= 0.0 && spec.extra <= 2000.0) || !(spec.above >= 0.0 && spec.above <= 2000.0))
    return R::failure("A canopy's overhang at the sides and height over the opening are 0 to 2000");
  const auto list = openings(host);
  if (!list) return R::failure(list.status().message());
  const auto o = std::find_if(list->begin(), list->end(), [&](const OpeningInfo& x) { return x.index == index; });
  if (o == list->end()) return R::failure("No opening " + std::to_string(index) + " in this object");
  if (std::abs(o->normal.Z()) > 1e-6) return R::failure("A canopy goes over an opening in a wall");
  const gp_Vec n(o->normal.X(), o->normal.Y(), 0), u = gp_Vec(0, 0, 1).Crossed(n);
  const double half = o->width / 2 + spec.extra;
  const gp_Pnt face(o->center.X(), o->center.Y(), 0.0);
  const std::vector<gp_Pnt> outline = {face.Translated(u * -half), face.Translated(u * half), face.Translated(u * half + n * spec.depth),
                                       face.Translated(u * -half + n * spec.depth)};
  const double top = o->bottom + o->height + spec.above + spec.thickness;
  history_.beginGroup("Canopy");
  const auto made = createSlab(outline, top, spec.thickness);
  if (!made) {
    history_.abortGroup();
    return R::failure(made.error());
  }
  Object board = *document_.find(*made);
  board.name = uniqueName("庇");
  board.attributes["kind"] = "canopy";
  board.attributes["host"] = host;
  board.attributes["opening"] = o->id;
  board.attributes.erase("top_level");
  board.attributes.erase("base_level");
  // Where it stands out from (the face; the wall's line half its depth behind), for the building area.
  board.attributes["canopy"] = nlohmann::json{{"face", {face.X(), face.Y()}}, {"out", {n.X(), n.Y()}}, {"width", 2 * half},
                                              {"depth", spec.depth}, {"behind", o->depth / 2}, {"top", top},
                                              {"thickness", spec.thickness}, {"extra", spec.extra}, {"above", spec.above}}
                                   .dump();
  ChangeSet changes(document_);
  changes.modify(board);
  history_.execute(changes.build("Canopy"));
  history_.endGroup();
  return *made;
}

Result<Modeler::CanopySpec> Modeler::canopySpec(const ObjectId& id) const {
  using R = Result<CanopySpec>;
  const Object* c = document_.find(id);
  if (!c) return R::failure("Object not found");
  if (attributeOf(*c, "kind") != "canopy") return R::failure("It is not a canopy");
  const nlohmann::json j = nlohmann::json::parse(attributeOf(*c, "canopy"), nullptr, false);
  if (!j.is_object()) return R::failure("Its sizes are not kept: make the canopy again");
  CanopySpec spec;
  spec.depth = j.value("depth", spec.depth);
  spec.thickness = j.value("thickness", spec.thickness);
  spec.extra = j.value("extra", spec.extra);
  spec.above = j.value("above", spec.above);
  return spec;
}

namespace {
// Lane fuzz2: an object made again in place of `was`: what a person put on it stays (its name, tag, paint and the
// attributes its tool does not write).
void keepWhatWasPutOn(const Object& was, Object& made) {
  made.name = was.name;
  made.layer = was.layer;
  made.visible = was.visible;
  made.color = was.color;
  made.material = was.material;
  for (const auto& [key, value] : was.attributes)
    if (key != "top_level" && key != "base_level" && key != "ceiling_made" && key != "ceiling_shape") made.attributes.emplace(key, value);
}
}  // namespace

Result<ObjectId> Modeler::changeCanopy(const ObjectId& id, const CanopySpec& spec) {
  using R = Result<ObjectId>;
  const Object* c = document_.find(id);
  if (!c) return R::failure("Object not found");
  if (attributeOf(*c, "kind") != "canopy") return R::failure("It is not a canopy");
  if (c->locked) return R::failure("'" + c->name + "' is locked");
  const std::string host = attributeOf(*c, "host"), openingId = attributeOf(*c, "opening");
  const Object was = *c;
  const auto list = openings(host);
  const auto op = !list ? std::vector<OpeningInfo>::const_iterator() :
                          std::find_if(list->begin(), list->end(), [&](const OpeningInfo& x) { return x.id == openingId; });
  if (!list || op == list->end()) return R::failure("Its opening is gone: make the canopy again");
  const std::size_t index = op->index;
  const auto made = madeAgain(*this, was, [&] { return makeCanopy(host, index, spec); });
  if (!made) return R::failure(made.error());
  Object again = *made;
  keepWhatWasPutOn(was, again);
  ChangeSet changes(document_);
  changes.modify(again);
  history_.execute(changes.build("Change Canopy"));
  return id;
}

Result<int> Modeler::changeOpeningType(const std::string& mark, const OpeningTypeChange& change) {
  using R = Result<int>;
  if (mark.empty()) return R::failure("Name the mark of the openings to change");
  if (change.width && !(*change.width > 0)) return R::failure("An opening's width and height must be positive");
  if (change.height && !(*change.height > 0)) return R::failure("An opening's width and height must be positive");
  if (change.fitting) {
    const nlohmann::json parsed = nlohmann::json::parse(*change.fitting, nullptr, false);
    if (!parsed.is_object()) return R::failure("A fitting is a JSON object, e.g. {\"type\":\"window\"}");
  }
  // The openings of that mark, by wall, as the schedule has them now (their ids stay theirs).
  struct Of {
    std::vector<std::string> ids;
  };
  std::map<ObjectId, Of> byHost;
  int count = 0;
  for (const OpeningRow& r : openingSchedule(document_).rows) {
    if (r.mark != mark) continue;
    Of& of = byHost[r.host];
    of.ids.push_back(r.openingId);
    ++count;
  }
  if (count == 0) return R::failure("No openings have the mark '" + mark + "'");
  for (const auto& [host, of] : byHost)
    if (const Object* o = document_.find(host); o && o->locked) return R::failure("'" + o->name + "' is locked");
  history_.beginGroup("Change Opening Type");
  auto fail = [&](const std::string& why) {
    history_.abortGroup();
    return R::failure(why);
  };
  for (const auto& [host, of] : byHost) {
    auto indices = openingIndices(host, of.ids);
    if (!indices) return fail(indices.error());
    if (change.width || change.height)
      if (const Status s = setOpeningSize(host, *indices, change.width, change.top ? std::nullopt : change.height); !s) return fail(s.message());
    if (change.top) {  // lane slopewin1
      std::vector<std::size_t> other;
      const auto now = openings(host);
      if (now)
        for (const OpeningInfo& o : *now)
          if (std::find(indices->begin(), indices->end(), o.index) != indices->end() &&
              (std::abs(o.shape().leftHeight() - change.top->first) > 1e-6 || std::abs(o.shape().rightHeight() - change.top->second) > 1e-6))
            other.push_back(o.index);
      if (!other.empty())
        if (const Status s = setOpeningTop(host, other, change.top->first, change.top->second); !s) return fail(s.message());
    }
    if (change.fitting) {
      indices = openingIndices(host, of.ids);
      if (!indices) return fail(indices.error());
      if (const Status s = setOpeningFittings(host, *indices, *change.fitting); !s) return fail(s.message());
    }
    if (change.product) {
      indices = openingIndices(host, of.ids);
      if (!indices) return fail(indices.error());
      // A mark given by hand or fixed stays; a worked-out one stays worked out.
      if (const Status s = setOpeningMarks(host, *indices, std::nullopt, *change.product); !s) return fail(s.message());
    }
  }
  history_.endGroup();
  return count;
}

Result<int> Modeler::matchOpeningType(const ObjectId& host, std::size_t index) {
  using R = Result<int>;
  const auto list = openings(host);
  if (!list) return R::failure(list.status().message());
  const auto self = std::find_if(list->begin(), list->end(), [&](const OpeningInfo& o) { return o.index == index; });
  if (self == list->end()) return R::failure("No opening " + std::to_string(index) + " in this object");
  const OpeningRow* row = nullptr;
  const OpeningSchedule schedule = openingSchedule(document_);
  for (const OpeningRow& r : schedule.rows)
    if (r.host == host && r.openingId == self->id) row = &r;
  if (!row) return R::failure("This opening is not in the door and window schedule");
  int others = 0;
  for (const OpeningRow& r : schedule.rows) others += r.mark == row->mark && !(r.host == host && r.openingId == self->id);
  if (others == 0) return 0;
  std::string fitting = R"({"type":"none"})";
  if (const auto stored = document_.find(host)->attributes.find("opening_fittings"); stored != document_.find(host)->attributes.end()) {
    const nlohmann::json all = nlohmann::json::parse(stored->second, nullptr, false);
    if (all.is_object() && all.contains(self->id)) {
      nlohmann::json its = all.at(self->id);
      if (!its.contains("cover")) its["cover"] = "none";  // lane fittings1: the others without one too
      fitting = its.dump();
    }
  }
  OpeningTypeChange change;
  change.width = self->width;
  change.top = std::make_pair(self->shape().leftHeight(), self->shape().rightHeight());  // lane slopewin1 (level: the height)
  change.fitting = fitting;
  change.product = row->product;
  const auto changed = changeOpeningType(row->mark, change);
  if (!changed) return changed;
  return others;
}

namespace {
bool isRoomMarker(const Object& o);  // with the rooms below
}  // namespace

Status Modeler::setOpeningPerformance(const ObjectId& hostId, const std::vector<std::size_t>& indices, double uValue,
                                      const std::string& glass, const std::string& source, double solarGain,
                                      double glassSolarGain, const std::string& shading) {
  if (!std::isfinite(glassSolarGain) || glassSolarGain > 1) return Status::failure("ガラスの日射熱取得率は 0〜1 です");  // docs/396
  if (!shading.empty() && shading != "shoji" && shading != "blind" && shading != "other")
    return Status::failure("付属部材は shoji（紙障子）・blind（外付けブラインド）・other（同等以上の物）です");
  const Object* host = document_.find(hostId);
  if (!host) return Status::failure("Object not found");
  if (host->locked) return Status::failure("The object is locked");
  const auto list = openings(hostId);
  if (!list) return list.status();
  if (list->empty()) return Status::failure("この物には開口がありません。窓・戸のある壁を選びます（開口の一覧は list_openings）");
  if (!std::isfinite(uValue) || uValue > 10) return Status::failure("熱貫流率は 0〜10 W/(m²·K) です");
  if (!std::isfinite(solarGain) || solarGain > 1) return Status::failure("日射熱取得率 η は 0〜1 です");  // docs/227
  // Lane lawsafe1 E9: no opening has 0; it read as 「満たす」.
  if (uValue == 0 || solarGain == 0 || glassSolarGain == 0)
    return Status::failure("熱貫流率・日射熱取得率に 0 は入れられません（分からない時は未入力にします）");
  if (!oneLine(glass, 180) || !oneLine(source, 300)) return Status::failure("ガラス・資料は1行です");
  if (uValue >= 0 && source.empty()) return Status::failure("建具の性能の資料（カタログなど）を入力します");
  Object object = *host;
  ensureOpeningIds(object);
  nlohmann::json all = nlohmann::json::object();
  if (const auto stored = object.attributes.find("opening_performance"); stored != object.attributes.end()) {
    const nlohmann::json parsed = nlohmann::json::parse(stored->second, nullptr, false);
    if (parsed.is_object()) all = parsed;
  }
  std::vector<std::size_t> targets = indices;
  if (targets.empty())
    for (const auto& o : *list) targets.push_back(o.index);
  const std::vector<OpeningRef> refs = rectangularOpenings(object);
  // Lane lawsafe1 E8: what the figures are given for, kept with them: another fitting or product later has not these.
  const auto wordOf = [&](const char* attribute, const std::string& key, const char* word) {
    const auto stored = object.attributes.find(attribute);
    const nlohmann::json j = stored == object.attributes.end() ? nlohmann::json() : nlohmann::json::parse(stored->second, nullptr, false);
    if (!j.is_object() || !j.contains(key) || !j.at(key).is_object()) return std::string();
    const auto& one = j.at(key);
    return one.contains(word) && one.at(word).is_string() ? one.at(word).get<std::string>() : std::string();
  };
  for (const std::size_t index : targets) {
    const auto it = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& o) { return o.index == index; });
    if (it == refs.end()) return Status::failure("No opening " + std::to_string(index));
    if (uValue < 0) all.erase(openingKey(*it));
    else {
      all[openingKey(*it)] = {{"u", uValue}, {"glass", glass}, {"source", source}};
      if (solarGain >= 0) all[openingKey(*it)]["eta"] = solarGain;  // docs/227
      if (glassSolarGain >= 0) all[openingKey(*it)]["glass_eta"] = glassSolarGain;  // docs/396
      if (!shading.empty()) all[openingKey(*it)]["shading"] = shading;
      if (const auto type = wordOf("opening_fittings", openingKey(*it), "type"); !type.empty()) all[openingKey(*it)]["for_fitting"] = type;
      if (const auto product = wordOf("opening_marks", openingKey(*it), "product"); !product.empty()) all[openingKey(*it)]["for_product"] = product;
    }
  }
  if (all.empty()) object.attributes.erase("opening_performance");
  else object.attributes["opening_performance"] = all.dump();
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Opening Performance"));
  return Status::success();
}

Status Modeler::setOpeningFireEquipment(const ObjectId& hostId, const std::vector<std::size_t>& indices, const std::string& spec,
                                        const std::string& certification, const std::string& source) {
  const Object* host = document_.find(hostId);
  if (!host) return Status::failure("Object not found");
  if (host->locked) return Status::failure("The object is locked");
  const auto list = openings(hostId);
  if (!list) return list.status();
  if (list->empty()) return Status::failure("この物には開口がありません。窓・戸のある壁を選びます（開口の一覧は list_openings）");
  if (!oneLine(spec, 180) || !oneLine(certification, 120) || !oneLine(source, 300))
    return Status::failure("仕様・認定番号・資料は1行です");
  if (!spec.empty() && source.empty()) return Status::failure("防火設備の資料（カタログ・認定書など）を入力します");
  Object object = *host;
  ensureOpeningIds(object);
  nlohmann::json all = nlohmann::json::object();
  if (const auto stored = object.attributes.find("opening_fire"); stored != object.attributes.end()) {
    const nlohmann::json parsed = nlohmann::json::parse(stored->second, nullptr, false);
    if (parsed.is_object()) all = parsed;
  }
  std::vector<std::size_t> targets = indices;
  if (targets.empty())
    for (const auto& o : *list) targets.push_back(o.index);
  const std::vector<OpeningRef> refs = rectangularOpenings(object);
  for (const std::size_t index : targets) {
    const auto it = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& o) { return o.index == index; });
    if (it == refs.end()) return Status::failure("No opening " + std::to_string(index));
    if (spec.empty()) all.erase(openingKey(*it));
    else all[openingKey(*it)] = {{"spec", spec}, {"certification", certification}, {"source", source}};
  }
  if (all.empty()) object.attributes.erase("opening_fire");
  else object.attributes["opening_fire"] = all.dump();
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Opening Fire Equipment"));
  return Status::success();
}

Status Modeler::setOpeningVeranda(const ObjectId& hostId, const std::vector<std::size_t>& indices, bool veranda) {
  const Object* host = document_.find(hostId);
  if (!host) return Status::failure("Object not found");
  if (host->locked) return Status::failure("The object is locked");
  const auto list = openings(hostId);
  if (!list) return list.status();
  if (list->empty()) return Status::failure("この物には開口がありません。窓・戸のある壁を選びます（開口の一覧は list_openings）");
  Object object = *host;
  ensureOpeningIds(object);
  nlohmann::json all = nlohmann::json::object();
  if (const auto stored = object.attributes.find("opening_daylight"); stored != object.attributes.end()) {
    const nlohmann::json parsed = nlohmann::json::parse(stored->second, nullptr, false);
    if (parsed.is_object()) all = parsed;
  }
  std::vector<std::size_t> targets = indices;
  if (targets.empty())
    for (const auto& o : *list) targets.push_back(o.index);
  const std::vector<OpeningRef> refs = rectangularOpenings(object);
  for (const std::size_t index : targets) {
    const auto it = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& o) { return o.index == index; });
    if (it == refs.end()) return Status::failure("No opening " + std::to_string(index));
    nlohmann::json one = all.contains(openingKey(*it)) && all.at(openingKey(*it)).is_object() ? all.at(openingKey(*it)) : nlohmann::json::object();
    if (veranda) one["veranda"] = true;
    else one.erase("veranda");
    if (one.empty()) all.erase(openingKey(*it));
    else all[openingKey(*it)] = one;
  }
  if (all.empty()) object.attributes.erase("opening_daylight");
  else object.attributes["opening_daylight"] = all.dump();
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Opening Veranda"));
  return Status::success();
}

Status Modeler::setOpeningSmoke(const ObjectId& hostId, const std::vector<std::size_t>& indices, double ratio,
                                const std::string& basis) {
  const Object* host = document_.find(hostId);
  if (!host) return Status::failure("Object not found");
  if (host->locked) return Status::failure("The object is locked");
  const auto list = openings(hostId);
  if (!list) return list.status();
  if (list->empty()) return Status::failure("この物には開口がありません。窓・戸のある壁を選びます（開口の一覧は list_openings）");
  if (!std::isfinite(ratio) || ratio > 1.0) return Status::failure("The part that opens is 0 to 1 (below 0 takes it away)");
  if (ratio >= 0.0 && basis.empty())
    return Status::failure("Give the basis (the maker's angle and how the part was read) with the part that opens");
  if (basis.size() > 600 || basis.find_first_of("\r\n") != std::string::npos)
    return Status::failure("A basis is one line of at most 200 characters");
  Object object = *host;
  ensureOpeningIds(object);
  nlohmann::json all = nlohmann::json::object();
  if (const auto stored = object.attributes.find("opening_daylight"); stored != object.attributes.end()) {
    const nlohmann::json parsed = nlohmann::json::parse(stored->second, nullptr, false);
    if (parsed.is_object()) all = parsed;
  }
  std::vector<std::size_t> targets = indices;
  if (targets.empty())
    for (const auto& o : *list) targets.push_back(o.index);
  const std::vector<OpeningRef> refs = rectangularOpenings(object);
  for (const std::size_t index : targets) {
    const auto it = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& o) { return o.index == index; });
    if (it == refs.end()) return Status::failure("No opening " + std::to_string(index));
    nlohmann::json one = all.contains(openingKey(*it)) && all.at(openingKey(*it)).is_object() ? all.at(openingKey(*it)) : nlohmann::json::object();
    if (ratio >= 0.0) {
      one["smoke_ratio"] = ratio;
      one["smoke_basis"] = basis;
    } else {
      one.erase("smoke_ratio");
      one.erase("smoke_basis");
    }
    if (one.empty()) all.erase(openingKey(*it));
    else all[openingKey(*it)] = one;
  }
  if (all.empty()) object.attributes.erase("opening_daylight");
  else object.attributes["opening_daylight"] = all.dump();
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Opening Smoke"));
  return Status::success();
}

Status Modeler::setRoomSmoke(const ObjectId& room, const std::string& exemption, const std::string& source) {
  const Object* marker = document_.find(room);
  if (!marker || !isRoomMarker(*marker)) return Status::failure("Not a room made by the room tool");
  if (marker->locked) return Status::failure("The object is locked");
  if (!exemption.empty() && exemption != "notice1436_3i" && exemption != "equipment" && exemption != "other")
    return Status::failure("A room's smoke decision is notice1436_3i, equipment, other or empty");
  if (!exemption.empty() && source.empty()) return Status::failure("Give the source read for the decision");
  if (source.size() > 600 || source.find_first_of("\r\n") != std::string::npos)
    return Status::failure("A source is one line of at most 200 characters");
  Object object = *marker;
  nlohmann::json j = nlohmann::json::object();
  if (const auto it = object.attributes.find("room_daylight"); it != object.attributes.end()) {
    const nlohmann::json parsed = nlohmann::json::parse(it->second, nullptr, false);
    if (parsed.is_object()) j = parsed;
  }
  j.erase("smoke_exemption");
  j.erase("smoke_source");
  if (!exemption.empty()) {
    j["smoke_exemption"] = exemption;
    j["smoke_source"] = source;
  }
  if (j.empty()) object.attributes.erase("room_daylight");
  else object.attributes["room_daylight"] = j.dump();
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Room Smoke"));
  return Status::success();
}

Status Modeler::setOpeningNoFitting(const ObjectId& hostId, const std::vector<std::size_t>& indices, bool noFitting) {
  const Object* host = document_.find(hostId);
  if (!host) return Status::failure("Object not found");
  if (host->locked) return Status::failure("The object is locked");
  const auto list = openings(hostId);
  if (!list) return list.status();
  if (list->empty()) return Status::failure("この物には開口がありません。窓・戸のある壁を選びます（開口の一覧は list_openings）");
  Object object = *host;
  ensureOpeningIds(object);
  nlohmann::json all = nlohmann::json::object();
  if (const auto stored = object.attributes.find("opening_no_fitting"); stored != object.attributes.end()) {
    const nlohmann::json parsed = nlohmann::json::parse(stored->second, nullptr, false);
    if (parsed.is_object()) all = parsed;
  }
  const nlohmann::json fittings = storedFittings(object);
  std::vector<std::size_t> targets = indices;
  if (targets.empty())
    for (const auto& o : *list) targets.push_back(o.index);
  const std::vector<OpeningRef> refs = rectangularOpenings(object);
  for (const std::size_t index : targets) {
    const auto it = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& o) { return o.index == index; });
    if (it == refs.end()) return Status::failure("No opening " + std::to_string(index));
    if (noFitting && fittings.contains(openingKey(*it)))
      return Status::failure("Opening " + std::to_string(index) + " has a fitting: set its fitting to none first (建具なしにするには、先に建具を外す)");
    if (noFitting) all[openingKey(*it)] = true;
    else all.erase(openingKey(*it));
  }
  if (all.empty()) object.attributes.erase("opening_no_fitting");
  else object.attributes["opening_no_fitting"] = all.dump();
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Opening Without Fitting"));
  return Status::success();
}

Status Modeler::setOpeningDaylight(const ObjectId& hostId, const std::vector<std::size_t>& indices, double factor,
                                   const std::string& basis, double ventilationM2, double glassM2) {
  const Object* host = document_.find(hostId);
  if (!host) return Status::failure("Object not found");
  if (host->locked) return Status::failure("The object is locked");
  const auto list = openings(hostId);
  if (!list) return list.status();
  if (list->empty()) return Status::failure("この物には開口がありません。窓・戸のある壁を選びます（開口の一覧は list_openings）");
  // NaN: not given (what is stored stays); below 0: taken away.
  if (std::isinf(factor) || factor > 3.0) return Status::failure("A daylight factor is 0 to 3 (令 20 条 2 項: at most 3.0)");
  if (std::isinf(ventilationM2) || ventilationM2 > 100.0) return Status::failure("An area open for ventilation is 0 to 100 m2");
  if (std::isinf(glassM2)) return Status::failure("ガラスの面積は、開口の面積までの数です（㎡）");
  // (200 as the smoke's: the basis daylightFactorEstimates writes itself is over 100 where a ridge behind the wall decides it)
  if (basis.size() > 600 || basis.find_first_of("\r\n") != std::string::npos)
    return Status::failure("A basis is one line of at most 200 characters");
  Object object = *host;
  ensureOpeningIds(object);
  nlohmann::json all = nlohmann::json::object();
  if (const auto stored = object.attributes.find("opening_daylight"); stored != object.attributes.end()) {
    const nlohmann::json parsed = nlohmann::json::parse(stored->second, nullptr, false);
    if (parsed.is_object()) all = parsed;
  }
  std::vector<std::size_t> targets = indices;
  if (targets.empty())
    for (const auto& o : *list) targets.push_back(o.index);
  const std::vector<OpeningRef> refs = rectangularOpenings(object);
  for (const std::size_t index : targets) {
    const auto it = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& o) { return o.index == index; });
    if (it == refs.end()) return Status::failure("No opening " + std::to_string(index));
    nlohmann::json one = all.contains(openingKey(*it)) && all.at(openingKey(*it)).is_object() ? all.at(openingKey(*it))
                                                                                              : nlohmann::json::object();
    if (factor >= 0.0) {
      one["factor"] = factor;
      if (!basis.empty()) one["basis"] = basis;
    } else if (factor < 0.0) {
      one.erase("factor");
      one.erase("basis");
    }
    if (ventilationM2 >= 0.0) one["ventilation_m2"] = ventilationM2;
    else if (ventilationM2 < 0.0) one.erase("ventilation_m2");
    if (glassM2 >= 0.0) {  // lane reviewfix1
      const auto size = std::find_if(list->begin(), list->end(), [&](const auto& o) { return o.index == index; });
      if (size != list->end() && glassM2 > size->shape().area() / 1e6 + 1e-6)
        return Status::failure("ガラスの面積が開口の面積より大きい（開口 " + std::to_string(index) + "）");
      one["glass_m2"] = glassM2;
    } else if (glassM2 < 0.0) {
      one.erase("glass_m2");
    }
    if (one.empty()) all.erase(openingKey(*it));
    else all[openingKey(*it)] = one;
  }
  if (all.empty()) object.attributes.erase("opening_daylight");
  else object.attributes["opening_daylight"] = all.dump();
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Set Opening Daylight"));
  return Status::success();
}

Status Modeler::setRoomVentilation(const ObjectId& room, const std::string& joinedWith, double fanM3h,
                                   const std::optional<std::string>& fanUnit, const VentilationBasis& basis) {
  const Object* marker = document_.find(room);
  if (!marker || !isRoomMarker(*marker)) return Status::failure("Not a room made by the room tool");
  if (marker->locked) return Status::failure("The object is locked");
  if (std::isinf(fanM3h) || fanM3h > 100000) return Status::failure("有効換気量は 0〜100000 m³/h です");
  if (fanUnit && (fanUnit->size() > 120 || fanUnit->find_first_of("\r\n") != std::string::npos))
    return Status::failure("換気設備の名前は1行、40 字までです");
  // A2-3 (VentilationBasis.h).
  if (basis.method && !validVentMethod(*basis.method)) return Status::failure("換気の方式は type1・type2・type3 のどれかです");
  if (basis.pressure && !validVentPressure(*basis.pressure))
    return Status::failure("天井裏等との空気圧は positive・airtight・f3star のどれかです");
  if (basis.capacity && !validVentCapacity(*basis.capacity))
    return Status::failure("能力の確かめ方は calculated・obvious のどちらかです");
  if (basis.capacityBasis && (basis.capacityBasis->size() > 600 || basis.capacityBasis->find_first_of("\r\n") != std::string::npos))
    return Status::failure("能力の根拠は1行、200 字までです");
  // docs/lanes/vent2.md.
  if (basis.hchoRoute && !validHchoRoute(*basis.hchoRoute))
    return Status::failure("告示273号の扱いは n1・n2_1・n2_2・n2_3・n2_4 のどれかです");
  if (basis.hchoShinkabe && !validHchoShinkabe(*basis.hchoShinkabe))
    return Status::failure("真壁造の条件は no_boards・wood_frames のどちらかです");
  if (basis.fireRoom && !validFireRoom(*basis.fireRoom)) return Status::failure("火を使用する室は kitchen・other のどちらかです");
  if (basis.wholeHouse && !basis.wholeHouse->empty() && *basis.wholeHouse != "include" && *basis.wholeHouse != "exclude")
    return Status::failure("全体の換気の計算に入れるかは include・exclude のどちらか（空で換気経路から）です");  // lane hdraw
  if (basis.hchoOpenM2 && (std::isnan(*basis.hchoOpenM2) || std::isinf(*basis.hchoOpenM2) || *basis.hchoOpenM2 > 100.0))
    return Status::failure("開口部等の換気上有効な面積は 0〜100 ㎡ です");
  const auto applyOwn = [&basis](nlohmann::json& j) {
    const auto one = [&j](const std::optional<std::string>& v, const char* key) {
      if (!v) return;
      if (v->empty()) j.erase(key);
      else j[key] = *v;
    };
    one(basis.hchoRoute, "hcho_route");
    one(basis.hchoShinkabe, "hcho_shinkabe");
    one(basis.fireRoom, "fire_room");
    one(basis.wholeHouse, "whole_house");  // lane hdraw (docs/439)
    if (basis.hchoOpenM2) {
      if (*basis.hchoOpenM2 >= 0) j["hcho_open_m2"] = *basis.hchoOpenM2;
      else j.erase("hcho_open_m2");
    }
  };
  const auto applyBasis = [&basis](nlohmann::json& j) {
    const auto one = [&j](const std::optional<std::string>& v, const char* key) {
      if (!v) return;
      if (v->empty()) j.erase(key);
      else j[key] = *v;
    };
    one(basis.method, "vent_method");
    one(basis.pressure, "vent_pressure");
    one(basis.capacity, "vent_capacity");
    one(basis.capacityBasis, "vent_capacity_basis");
  };
  const auto stored = [](const Object& o) {
    const auto it = o.attributes.find("room_daylight");
    const nlohmann::json j = it == o.attributes.end() ? nlohmann::json() : nlohmann::json::parse(it->second, nullptr, false);
    return j.is_object() ? j : nlohmann::json::object();
  };
  const auto put = [](Object& o, const nlohmann::json& j) {
    if (j.empty()) o.attributes.erase("room_daylight");
    else o.attributes["room_daylight"] = j.dump();
  };
  ChangeSet changes(document_);
  Object object = *marker;
  nlohmann::json mine = stored(object);
  const std::string before = mine.value("joined_with", std::string());
  if (joinedWith != before) {
    // The pair is kept on both rooms; the old partner lets go.
    if (!joinedWith.empty()) {
      const Object* other = document_.find(joinedWith);
      if (!other || !isRoomMarker(*other) || joinedWith == room) return Status::failure("一続きにする相手は、別の室にします");
      Object partner = *other;
      nlohmann::json theirs = stored(partner);
      // Lane lawsafe1: two rooms are one (法28条4項「二室」), not three: the one it was joined to lets go too.
      if (const std::string third = theirs.value("joined_with", std::string()); !third.empty() && third != room && third != before)
        if (const Object* was = document_.find(third)) {
          Object freed = *was;
          nlohmann::json its = stored(freed);
          if (its.value("joined_with", std::string()) == joinedWith) its.erase("joined_with");
          put(freed, its);
          changes.modify(freed);
        }
      theirs["joined_with"] = room;
      put(partner, theirs);
      changes.modify(partner);
    }
    if (!before.empty())
      if (const Object* old = document_.find(before)) {
        Object partner = *old;
        nlohmann::json theirs = stored(partner);
        if (theirs.value("joined_with", std::string()) == room) theirs.erase("joined_with");
        put(partner, theirs);
        changes.modify(partner);
      }
    if (joinedWith.empty()) mine.erase("joined_with");
    else mine["joined_with"] = joinedWith;
  }
  if (fanUnit) {
    if (fanUnit->empty()) mine.erase("fan_unit");
    else mine["fan_unit"] = *fanUnit;
  }
  if (!std::isnan(fanM3h)) {
    if (fanM3h > 0) mine["fan_m3h"] = fanM3h;
    else mine.erase("fan_m3h");
  }
  applyBasis(mine);
  applyOwn(mine);
  put(object, mine);
  changes.modify(object);
  // docs/213: the airflow of a unit goes to every room it serves (A2-3: and so does the basis given).
  const std::string unit = mine.value("fan_unit", std::string());
  if (!unit.empty() && (!std::isnan(fanM3h) || basis.any())) {
    for (const Object& listed : document_.objects()) {
      if (listed.id == room || !isRoomMarker(listed) || listed.locked) continue;
      const Object* pending = changes.pending(listed.id);  // a partner changed above
      Object copy = pending ? *pending : listed;
      nlohmann::json theirs = stored(copy);
      if (theirs.value("fan_unit", std::string()) != unit) continue;
      if (!std::isnan(fanM3h)) {
        if (fanM3h > 0) theirs["fan_m3h"] = fanM3h;
        else theirs.erase("fan_m3h");
      }
      applyBasis(theirs);
      put(copy, theirs);
      changes.modify(copy);
    }
  }
  history_.execute(changes.build("Room Ventilation"));
  return Status::success();
}

Status Modeler::setRoomDaylight(const ObjectId& room, const std::string& kind, const std::string& ventilation) {
  const Object* marker = document_.find(room);
  if (!marker || !isRoomMarker(*marker)) return Status::failure("Not a room made by the room tool");
  if (marker->locked) return Status::failure("The object is locked");
  if (!kind.empty() && kind != "dwelling" && kind != "other" && kind != "none")
    return Status::failure("A room's kind for daylight is dwelling, other or none");
  if (!ventilation.empty() && ventilation != "window" && ventilation != "equipment")
    return Status::failure("A room is ventilated by window or equipment");
  Object object = *marker;
  // docs/211: what else is kept there (the room joined to it, the airflow) stays.
  nlohmann::json j = nlohmann::json::object();
  if (const auto it = object.attributes.find("room_daylight"); it != object.attributes.end()) {
    const nlohmann::json parsed = nlohmann::json::parse(it->second, nullptr, false);
    if (parsed.is_object()) j = parsed;
  }
  j.erase("kind");
  j.erase("ventilation");
  if (!kind.empty()) j["kind"] = kind;
  if (!ventilation.empty()) j["ventilation"] = ventilation;
  if (j.empty()) object.attributes.erase("room_daylight");
  else object.attributes["room_daylight"] = j.dump();
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Set Room Daylight"));
  return Status::success();
}

Status Modeler::setOpeningMarks(const ObjectId& hostId, const std::vector<std::size_t>& indices, const std::optional<std::string>& mark,
                                const std::string& product) {
  const Object* host = document_.find(hostId);
  if (!host) return Status::failure("Object not found");
  const auto list = openings(hostId);
  if (!list) return list.status();
  if (list->empty()) return Status::failure("この物には開口がありません。窓・戸のある壁を選びます（開口の一覧は list_openings）");
  if ((mark && letterCount(*mark) > 40) || letterCount(product) > 120) return Status::failure("A mark is at most 40 and a product number 120 characters");  // lane houses5: letters
  if ((mark && mark->find_first_of("\r\n") != std::string::npos) || product.find_first_of("\r\n") != std::string::npos)
    return Status::failure("A mark or a product number is one line");
  Object object = *host;
  ensureOpeningIds(object);
  nlohmann::json all = nlohmann::json::object();
  if (const auto stored = object.attributes.find("opening_marks"); stored != object.attributes.end()) {
    const nlohmann::json parsed = nlohmann::json::parse(stored->second, nullptr, false);
    if (parsed.is_object()) all = parsed;
  }
  std::vector<std::size_t> targets = indices;
  if (targets.empty())
    for (const auto& o : *list) targets.push_back(o.index);
  const std::vector<OpeningRef> refs = rectangularOpenings(object);
  for (const std::size_t index : targets) {
    const auto it = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& o) { return o.index == index; });
    if (it == refs.end()) return Status::failure("No opening " + std::to_string(index));
    const std::string key = openingKey(*it);
    nlohmann::json one = {{"mark", mark.value_or("")}, {"product", product}};
    if (!mark && all.contains(key) && all.at(key).is_object()) one = all.at(key), one["product"] = product;
    if (one.value("mark", std::string()).empty() && product.empty()) all.erase(key);
    else all[key] = one;
  }
  if (all.empty()) object.attributes.erase("opening_marks");
  else object.attributes["opening_marks"] = all.dump();
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Set Opening Mark"));
  return Status::success();
}

Status Modeler::setJoinerySpec(const std::vector<std::pair<ObjectId, std::size_t>>& openings, const JoineryChange& change) {
  const std::vector<std::pair<const char*, const std::optional<std::string>*>> given{
      {"material", &change.material}, {"finish", &change.finish}, {"hardware", &change.hardware}, {"screen", &change.screen}, {"note", &change.note}};
  if (openings.empty()) return Status::failure("建具の材質・金物などを入れる開口（建具の符号か、開口の id）を指定します");
  if (std::none_of(given.begin(), given.end(), [](const auto& g) { return g.second->has_value(); }))
    return Status::failure("変える項目（材質・仕上げ・金物・網戸・備考）を 1 つ以上指定します");
  for (const auto& [key, words] : given)
    if (*words && ((*words)->size() > 300 || (*words)->find_first_of("\r\n") != std::string::npos))
      return Status::failure("建具の材質・仕上げ・金物・備考は 1 行、100 字くらいまでです");
  if (change.screen && !change.screen->empty() && *change.screen != "yes" && *change.screen != "no")
    return Status::failure("網戸は yes（あり）・no（なし）・空（未入力）です");
  std::map<ObjectId, std::vector<std::size_t>> byHost;
  for (const auto& [host, index] : openings) byHost[host].push_back(index);
  ChangeSet changes(document_);
  for (const auto& [host, indices] : byHost) {
    const Object* found = document_.find(host);
    if (!found) return Status::failure("Object not found");
    if (found->locked) return Status::failure("「" + found->name + "」はロックされています");
    Object object = *found;
    ensureOpeningIds(object);
    nlohmann::json all = nlohmann::json::object();
    if (const auto stored = object.attributes.find("opening_joinery"); stored != object.attributes.end()) {
      const nlohmann::json parsed = nlohmann::json::parse(stored->second, nullptr, false);
      if (parsed.is_object()) all = parsed;
    }
    const std::vector<OpeningRef> refs = rectangularOpenings(object);
    for (const std::size_t index : indices) {
      const auto it = std::find_if(refs.begin(), refs.end(), [&, i = index](const OpeningRef& o) { return o.index == i; });
      if (it == refs.end()) return Status::failure("No opening " + std::to_string(index));
      const std::string key = openingKey(*it);
      nlohmann::json one = all.contains(key) && all.at(key).is_object() ? all.at(key) : nlohmann::json::object();
      for (const auto& [name, words] : given) {
        if (!*words) continue;
        if ((*words)->empty()) one.erase(name);
        else one[name] = **words;
      }
      if (one.empty()) all.erase(key);
      else all[key] = one;
    }
    if (all.empty()) object.attributes.erase("opening_joinery");
    else object.attributes["opening_joinery"] = all.dump();
    changes.modify(object);
  }
  history_.execute(changes.build("Set Joinery Specification"));
  return Status::success();
}

Result<int> Modeler::fixOpeningMarks(bool release) {
  const OpeningSchedule schedule = openingSchedule(document_);
  std::map<ObjectId, std::vector<const OpeningRow*>> byHost;
  for (const OpeningRow& r : schedule.rows)
    if (release ? r.fixedMark : !r.ownMark && !r.mark.empty()) byHost[r.host].push_back(&r);
  ChangeSet changes(document_);
  int changed = 0;
  for (const auto& [hostId, rows] : byHost) {
    const Object* host = document_.find(hostId);
    if (!host) continue;
    Object object = *host;
    ensureOpeningIds(object);
    nlohmann::json all = nlohmann::json::object();
    if (const auto stored = object.attributes.find("opening_marks"); stored != object.attributes.end()) {
      const nlohmann::json parsed = nlohmann::json::parse(stored->second, nullptr, false);
      if (parsed.is_object()) all = parsed;
    }
    const std::vector<OpeningRef> refs = rectangularOpenings(object);
    for (const OpeningRow* r : rows) {
      const auto it = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& o) { return o.index == r->index; });
      if (it == refs.end()) continue;
      const std::string key = openingKey(*it);
      if (release) {
        if (!all.contains(key) || !all.at(key).is_object() || !all.at(key).value("fixed", false)) continue;  // joined, not stored
        const std::string product = all.at(key).value("product", std::string());
        if (product.empty()) all.erase(key);
        else all[key] = {{"mark", ""}, {"product", product}};
      } else {
        all[key] = {{"mark", r->mark}, {"product", r->product}, {"fixed", true}};
      }
      ++changed;
    }
    if (all.empty()) object.attributes.erase("opening_marks");
    else object.attributes["opening_marks"] = all.dump();
    changes.modify(object);
  }
  if (changed == 0) return changed;
  history_.execute(changes.build(release ? "Release Opening Marks" : "Fix Opening Marks"));
  return changed;
}

namespace {
// Mitred corners (docs/159): the wall's own rectangle is united with "corner-fill" pieces and
// "corner-trim" pieces are taken from it, innermost of all its cuts. The rectangle stays the
// wall as drawn: joins, rooms, lengths and openings read it as before.
constexpr const char* kCornerFill = "corner-fill";
constexpr const char* kCornerTrim = "corner-trim";

// A Boolean of `kind` whose operands after the first all are corner pieces of that prefix.
bool cornerNode(const Recipe& r, BooleanKind kind, const char* prefix) {
  const auto* b = std::get_if<BooleanFeature>(&r.base);
  if (!b || b->kind != kind || b->operands.size() < 2 || !r.modifiers.empty()) return false;
  for (std::size_t i = 1; i < b->operands.size(); ++i)
    if (b->operands[i].id.rfind(prefix, 0) != 0) return false;
  return true;
}

// A wall as drawn: its pushed-up rectangle (inside any opening cuts) and the line it was drawn on.
struct WallBand {
  const Object* object = nullptr;
  std::vector<std::size_t> path;  // operand indices down to the wall's own recipe
  gp_Trsf toWorld;                // the rectangle's frame -> world
  Recipe recipe;                  // the rectangle + push (copy)
  double lineOffset = 0.0;        // the drawn line, from the right face (rectangle origin side)
  gp_Pnt start;                   // world: the line where the rectangle starts
  gp_Dir dir, left;               // world: along the line, and to its left
  double length = 0.0;            // the rectangle's length along the line
  double right = 0.0, leftExt = 0.0;  // band: from -right to +leftExt across the line
  double z0 = 0.0, z1 = 0.0;
  bool stale = false;  // lane wallmove: z0, z1 read from the shape it had before a batch set it anew (not made yet)
};

// Lane wallmove: whether two walls stand on different storeys (they share less than 1 mm of height). Asked of a wall
// whose shape is not made yet in a batch, the answer is noted, to be asked again of the walls as they are made.
bool apartInHeight(const WallBand& a, const WallBand& b) {
  const double overlap = std::min(a.z1, b.z1) - std::max(a.z0, b.z0);
  if (tWallBatch && (a.stale || b.stale))
    tWallBatch->heights.push_back({a.object->id, b.object->id, a.stale, b.stale, a.z0, a.z1, b.z0, b.z1});
  return overlap < 1.0;
}

std::optional<WallBand> wallBand(const Document& document, const Object& o);

// A wall's height, as read when its shape was not made yet, against its height as made. The stages one after another
// would have read the height of the shape made after each stage: taken to lie between the height read and the height
// made, give or take 10 mm (the corner pieces and skirts a later stage adds); a height the same but for the last
// digits of how the box round a solid is found (1e-6 mm) is the height read. The storey asked (apartInHeight) holds
// when every height in those spans gives the same answer; else the batch is done again stage after stage.
bool heightsHold(ChangeSet& changes, const WallBatch& batch) {
  if (batch.heights.empty()) return true;
  const Document& document = changes.document();
  std::map<ObjectId, std::optional<std::pair<double, double>>> made;
  auto heightOf = [&](const ObjectId& id) -> std::optional<std::pair<double, double>> {
    const auto it = made.find(id);
    if (it != made.end()) return it->second;
    const Object* o = changes.writable(id);
    if (!o) o = document.find(id);
    std::optional<std::pair<double, double>> z;
    if (o)
      if (const auto band = wallBand(document, *o)) z = std::make_pair(band->z0, band->z1);
    made[id] = z;
    return z;
  };
  // The span a height may have had: [lo, hi].
  auto span = [](double read, double now) {
    const double slack = std::abs(now - read) <= 1e-6 ? 1e-6 : 10.0;
    return std::make_pair(std::min(read, now) - slack, std::max(read, now) + slack);
  };
  for (const WallBatch::Heights& h : batch.heights) {
    double a0 = h.a0, a1 = h.a1, b0 = h.b0, b1 = h.b1;
    if (h.staleA) {
      const auto z = heightOf(h.a);
      if (!z) return false;
      std::tie(a0, a1) = *z;
    }
    if (h.staleB) {
      const auto z = heightOf(h.b);
      if (!z) return false;
      std::tie(b0, b1) = *z;
    }
    const auto sa0 = span(h.a0, a0), sa1 = span(h.a1, a1), sb0 = span(h.b0, b0), sb1 = span(h.b1, b1);
    const double least = std::min(sa1.first, sb1.first) - std::max(sa0.second, sb0.second);
    const double most = std::min(sa1.second, sb1.second) - std::max(sa0.first, sb0.first);
    if (least < 1.0 && most >= 1.0) return false;
  }
  return true;
}

std::optional<WallBand> wallBand(const Document& document, const Object& o) {
  const auto kind = o.attributes.find("kind");
  if (kind == o.attributes.end() || kind->second != "wall" || o.shape.IsNull()) return std::nullopt;
  WallBand w;
  w.object = &o;
  const Recipe* recipe = &o.recipe;
  gp_Trsf placement;
  while (const auto* cut = std::get_if<BooleanFeature>(&recipe->base)) {
    const bool cuts = cut->kind == BooleanKind::Subtract, fills = cornerNode(*recipe, BooleanKind::Union, kCornerFill);
    if (!recipe->modifiers.empty() || (!cuts && !fills) || cut->operands.empty() || !cut->operands.front().recipe)
      return std::nullopt;
    placement = placement * cut->operands.front().placement;
    w.path.push_back(0);
    recipe = cut->operands.front().recipe.get();
  }
  const auto* rect = std::get_if<RectangleProfile>(&recipe->base);
  if (!rect || recipe->modifiers.size() != 1 || !std::holds_alternative<ExtrudeOp>(recipe->modifiers.front()) ||
      rect->width <= 0 || rect->height <= 0)
    return std::nullopt;
  w.recipe = *recipe;
  w.toWorld = document.worldTransform(o) * placement;
  if (std::abs(w.toWorld.ScaleFactor() - 1.0) > 1e-9) return std::nullopt;
  const gp_Dir normal = rect->plane.normal.Transformed(w.toWorld);
  if (normal.Z() < 1 - 1e-9) return std::nullopt;  // drawn on the ground plane, pushed up
  const auto line = o.attributes.find("wall_line");
  const std::string ref = line == o.attributes.end() ? "center" : line->second;
  w.lineOffset = ref == "right" ? 0.0 : ref == "left" ? rect->height : rect->height / 2;
  if (ref == "offset") {
    const auto at = o.attributes.find("wall_line_offset");
    try {
      w.lineOffset = at == o.attributes.end() ? rect->height / 2 : std::stod(at->second);
    } catch (...) {
      return std::nullopt;
    }
  }
  w.dir = rect->plane.xDir.Transformed(w.toWorld);
  w.left = rect->plane.yDir().Transformed(w.toWorld);
  w.start = rect->plane.toWorld(0, w.lineOffset).Transformed(w.toWorld);
  w.length = rect->width;
  w.right = w.lineOffset;
  w.leftExt = rect->height - w.lineOffset;
  const Bnd_Box box = document.worldBounds(o);
  if (box.IsVoid()) return std::nullopt;
  w.z0 = box.CornerMin().Z();
  w.z1 = box.CornerMax().Z();
  // Lane sillwall: a wall with its skirt past the sill: its foot is where it was drawn, not the skirt's.
  if (o.attributes.count("sill_skirt")) w.z0 = std::max(w.z0, w.start.Z());
  w.stale = tWallBatch && tWallBatch->stale.count(o.id) > 0;
  return w;
}

// Where the line through `a` along `da` meets the line through `b` along `db` (plan):
// parameters along each; nullopt when parallel.
std::optional<std::pair<double, double>> meet(const gp_Pnt& a, const gp_Dir& da, const gp_Pnt& b, const gp_Dir& db) {
  const double den = da.X() * db.Y() - da.Y() * db.X();
  if (std::abs(den) < 1e-6) return std::nullopt;
  const double ex = b.X() - a.X(), ey = b.Y() - a.Y();
  return std::make_pair((ex * db.Y() - ey * db.X()) / den, (ex * da.Y() - ey * da.X()) / den);
}

// --- wall joints follow moved walls (docs/90 G-05, docs/102) -------------------------------
// A wall butts against another where its end lies on one of the other's faces (how the wall
// tool makes corners, and how a partition meets a wall).
//  - A wall moved sideways: the ends on its faces go to the same faces again (those walls get
//    longer or shorter).
//  - A wall moved along its own line, or made longer / shorter: the walls at its corners are
//    carried along (they move as they are), and the walls joined to *them* get longer or shorter.
//  - Slabs: a corner of a slab's outline standing in a wall goes with that wall's sideways move.
// Everything is read from the walls as they are before the move.
struct WallEnd {
  std::optional<std::size_t> partner;  // the wall this end reaches
  bool joined = false;                 // ...and lies on one of its faces
  bool far = false;                    // on the face farther along this wall's line
  double onPartner = 0.0;              // where along the partner's line
  double reach = 0.0;
  bool atNode = false;                 // joined end to end with a wall that runs (nearly) straight on (docs/lanes/corners.md)
  bool fold = false;                   // ...or that doubles back at a sharp angle (lane modeler-c): `atNode` too
};

std::vector<std::array<WallEnd, 2>> wallEnds(const std::vector<WallBand>& walls) {
  std::vector<std::array<WallEnd, 2>> ends(walls.size());
  for (std::size_t k = 0; k < walls.size(); ++k) {
    const WallBand& w = walls[k];
    for (int end = 0; end < 2; ++end) {
      const double s = end == 0 ? 0.0 : w.length;
      WallEnd& e = ends[k][static_cast<std::size_t>(end)];
      // The nearest other wall line this end reaches; of several, one whose face the end is on
      // (where three walls meet, the nearest line need not be the wall it ends against).
      double bestGap = 1e300;
      for (std::size_t i = 0; i < walls.size(); ++i) {
        if (i == k) continue;
        const WallBand& o = walls[i];
        if (apartInHeight(w, o)) continue;  // another storey
        const auto m = meet(w.start, w.dir, o.start, o.dir);
        if (!m) continue;
        const double reach = o.right + o.leftExt + std::max(w.right + w.leftExt, 1.0) + 1.0;
        const double gap = std::abs(m->first - s);
        if (gap > reach || m->second < -reach || m->second > o.length + reach) continue;
        const auto a = meet(w.start, w.dir, o.start.Translated(gp_Vec(o.left) * o.leftExt), o.dir);
        const auto b = meet(w.start, w.dir, o.start.Translated(gp_Vec(o.left) * -o.right), o.dir);
        bool far = false, joined = false;
        if (a && b) {
          const double nearFace = std::min(a->first, b->first), farFace = std::max(a->first, b->first);
          far = std::abs(s - farFace) < std::abs(s - nearFace);
          joined = std::min(std::abs(s - farFace), std::abs(s - nearFace)) <= 1.0;  // an end this near a face is on it
        }
        if (e.partner && (joined != e.joined ? !joined : gap >= bestGap)) continue;
        bestGap = gap;
        e.partner = i;
        e.onPartner = m->second;
        e.reach = reach;
        e.far = far;
        e.joined = joined;
      }
    }
  }
  // Lane modeler-c: corners that are not square in files from before docs/107 have their ends
  // at the distances of a square corner (the other wall's half thickness from where the lines
  // meet), short of the face or past it: joined all the same (an end on a face comes first).
  // The ends go to the faces the next time one of the two walls is changed; the solids are
  // closed at once.
  for (std::size_t k = 0; k < walls.size(); ++k) {
    const WallBand& w = walls[k];
    for (int end = 0; end < 2; ++end) {
      WallEnd& e = ends[k][static_cast<std::size_t>(end)];
      if (e.joined) continue;
      const double s = end == 0 ? 0.0 : w.length;
      for (std::size_t i = 0; i < walls.size() && !e.joined; ++i) {
        if (i == k) continue;
        const WallBand& o = walls[i];
        if (apartInHeight(w, o)) continue;
        const double sine = std::abs(gp_Vec(w.dir).Crossed(gp_Vec(o.dir)).Z());
        if (sine < 0.25 || sine > 1.0 - 1e-6) continue;
        const auto m = meet(w.start, w.dir, o.start, o.dir);
        if (!m) continue;
        const double reach = o.right + o.leftExt + std::max(w.right + w.leftExt, 1.0) + 1.0;
        if (std::abs(m->second) > reach && std::abs(m->second - o.length) > reach) continue;  // at that wall's end only
        const double beyond = (s - m->first) * (end == 0 ? -1.0 : 1.0);  // + past where the lines meet
        const double across = gp_Vec(o.start, w.start.Translated(gp_Vec(w.dir) * (end == 0 ? w.length : 0.0))).Dot(gp_Vec(o.left));
        // Past the meeting point by the half on the far side of this wall's body; short of it by the half on its side.
        const double farHalf = across > 0 ? o.right : o.leftExt, nearHalf = across > 0 ? o.leftExt : o.right;
        if (farHalf <= 1.0 || nearHalf <= 1.0) continue;
        if (std::abs(beyond - farHalf) > 1.0 && std::abs(beyond + nearHalf) > 1.0) continue;
        // ...and that wall's end stands the same way against this one (a corner of the two).
        bool both = false;
        for (int other = 0; other < 2 && !both; ++other) {
          const double t = other == 0 ? 0.0 : o.length;
          const double theirs = (t - m->second) * (other == 0 ? -1.0 : 1.0);
          both = std::abs(theirs - w.right) <= 1.0 || std::abs(theirs - w.leftExt) <= 1.0 || std::abs(theirs + w.right) <= 1.0 ||
                 std::abs(theirs + w.leftExt) <= 1.0;
        }
        if (!both) continue;
        e.partner = i;
        e.joined = true;
        e.far = beyond > 0;
        e.onPartner = m->second;
        e.reach = reach;
      }
    }
  }
  // docs/lanes/corners.md (C2-2): an end on no face, at the end of a wall that runs (nearly)
  // straight on from it (a shallow bend of one run, or two walls in one line): joined end to end.
  auto endPoint = [&](std::size_t i, int end) { return walls[i].start.Translated(gp_Vec(walls[i].dir) * (end == 0 ? 0.0 : walls[i].length)); };
  for (std::size_t k = 0; k < walls.size(); ++k) {
    const WallBand& w = walls[k];
    for (int end = 0; end < 2; ++end) {
      WallEnd& e = ends[k][static_cast<std::size_t>(end)];
      if (e.joined) continue;
      const gp_Pnt at = endPoint(k, end);
      const gp_Vec into = gp_Vec(w.dir) * (end == 0 ? 1.0 : -1.0);
      for (std::size_t i = 0; i < walls.size() && !e.joined; ++i) {
        if (i == k) continue;
        const WallBand& o = walls[i];
        if (apartInHeight(w, o)) continue;
        if (std::abs(gp_Vec(w.dir).Crossed(gp_Vec(o.dir)).Z()) >= 0.25) continue;
        for (int other = 0; other < 2; ++other) {
          const gp_Pnt theirs = endPoint(i, other);
          if (std::hypot(theirs.X() - at.X(), theirs.Y() - at.Y()) > 1.0) continue;
          // Doubling back (lane modeler-c): a fold at a sharp angle is joined end to end as well;
          // not two walls lying over each other (under about 1.1 degrees).
          const bool back = into.Dot(gp_Vec(o.dir) * (other == 0 ? 1.0 : -1.0)) >= 0;
          if (back && std::abs(gp_Vec(w.dir).Crossed(gp_Vec(o.dir)).Z()) < 0.02) continue;
          e.partner = i;
          e.joined = e.atNode = true;
          e.fold = back;
          e.far = false;
          e.onPartner = other == 0 ? 0.0 : o.length;
          e.reach = o.right + o.leftExt + std::max(w.right + w.leftExt, 1.0) + 1.0;
          break;
        }
      }
    }
  }
  return ends;
}

// The walls at the corner of wall `i`'s end `end` (0 start, 1 far end).
std::vector<std::size_t> cornerPartners(const std::vector<WallBand>& walls, const std::vector<std::array<WallEnd, 2>>& ends,
                                        std::size_t i, int end) {
  std::vector<std::size_t> out;
  const WallBand& w = walls[i];
  // This end on another wall's face, at that wall's end.
  const WallEnd& mine = ends[i][static_cast<std::size_t>(end)];
  if (mine.partner && mine.joined) {
    const WallBand& o = walls[*mine.partner];
    if (std::abs(mine.onPartner) <= mine.reach || std::abs(mine.onPartner - o.length) <= mine.reach) out.push_back(*mine.partner);
  }
  // Another wall's end on this wall's face, at this end.
  const double s = end == 0 ? 0.0 : w.length;
  for (std::size_t j = 0; j < walls.size(); ++j) {
    if (j == i) continue;
    for (const WallEnd& theirs : ends[j]) {
      if (!theirs.partner || *theirs.partner != i || !theirs.joined) continue;
      if (std::abs(theirs.onPartner - s) > theirs.reach) continue;
      if (std::find(out.begin(), out.end(), j) == out.end()) out.push_back(j);
    }
  }
  return out;
}

// --- three or more walls at one point (docs/lanes/corners.md, C2-2) ----------------------------
// The end of wall `j` at the place where wall `i`'s end `end` is.
int endNear(const std::vector<WallBand>& walls, std::size_t i, int end, std::size_t j) {
  const gp_Pnt at = walls[i].start.Translated(gp_Vec(walls[i].dir) * (end == 0 ? 0.0 : walls[i].length));
  const WallBand& o = walls[j];
  return at.Distance(o.start) < at.Distance(o.start.Translated(gp_Vec(o.dir) * o.length)) ? 0 : 1;
}

// The walls that make a corner with wall `i` at `end` from both sides: each one's end on the
// other's face (how the wall tool makes a corner), or the two end to end.
std::vector<std::size_t> mutualPartners(const std::vector<WallBand>& walls, const std::vector<std::array<WallEnd, 2>>& ends,
                                        std::size_t i, int end) {
  std::vector<std::size_t> out;
  const WallEnd& mine = ends[i][static_cast<std::size_t>(end)];
  if (!mine.partner || !mine.joined) return out;
  const std::size_t j = *mine.partner;
  if (mine.atNode) return {j};
  if (std::abs(mine.onPartner) > mine.reach && std::abs(mine.onPartner - walls[j].length) > mine.reach) return out;
  const double s = end == 0 ? 0.0 : walls[i].length;
  for (const WallEnd& theirs : ends[j])
    if (theirs.partner && *theirs.partner == i && theirs.joined && std::abs(theirs.onPartner - s) <= theirs.reach) return {j};
  return out;
}

// The wall whose corner with wall `i` at `end` is mitred (docs/159): the only wall at that
// corner, or, where more walls come to it, the one that makes the corner from both sides. A
// wall that comes to a corner two others make has none (it ends against that corner, as at a T).
std::optional<std::size_t> mitrePartner(const std::vector<WallBand>& walls, const std::vector<std::array<WallEnd, 2>>& ends,
                                        std::size_t i, int end) {
  const std::vector<std::size_t> partners = cornerPartners(walls, ends, i, end);
  if (partners.empty()) return std::nullopt;
  if (partners.size() == 1) {
    const std::size_t j = partners.front();
    const std::vector<std::size_t> theirs = mutualPartners(walls, ends, j, endNear(walls, i, end, j));
    if (theirs.empty() || theirs.front() == i) return j;
    return std::nullopt;
  }
  const std::vector<std::size_t> mutual = mutualPartners(walls, ends, i, end);
  if (mutual.size() == 1) return mutual.front();
  return std::nullopt;
}

// Wall `w` with its ends at s0 and s1 along its line (its openings must stay in it): into
// `object` (a copy of it), rebuilt. False when it cannot be.
bool reshapeWallBand(const Document& document, const WallBand& w, double s0, double s1, Object& object,
                     const RegenContext& context) {
  if (s1 - s0 < tolerance::kMinDimension) return false;
  Recipe recipe = w.recipe;
  auto& rect = std::get<RectangleProfile>(recipe.base);
  const gp_Pnt p0 = w.start.Translated(gp_Vec(w.dir) * s0), p1 = w.start.Translated(gp_Vec(w.dir) * s1);
  rect.plane.origin = p0.Translated(gp_Vec(w.left) * -w.right).Transformed(w.toWorld.Inverted());
  rect.width = s1 - s0;
  if (w.path.empty()) object.recipe = std::move(recipe);
  else replaceOperand(object.recipe, w.path, 0, std::move(recipe));
  for (const OpeningExtent& e : openingExtents(*w.object, document.worldTransform(*w.object))) {
    const gp_Vec u(gp::DZ().Crossed(e.normal));
    const double a = gp_Vec(p0.XYZ()).Dot(u), b = gp_Vec(p1.XYZ()).Dot(u);
    if (e.u0 < std::min(a, b) - tolerance::kLinear || e.u1 > std::max(a, b) + tolerance::kLinear) return false;
  }
  if (deferWall(object)) return true;  // lane wallmove: made once, at the end of the batch
  return static_cast<bool>(wallshapes::rebuildOne(object, context));
}

// `displaced`: how each moved wall goes (plan). `primary`: walls moved by the user as they
// are (never reshaped here). `keepShape`: walls whose own change is being made by the caller.
std::string roofSpecText(const geom::RoofSpec& s);                                            // roofs, below
Result<std::pair<geom::RoofSpec, gp_Trsf>> storedRoofOf(const Document& document, const Object* o);  // roofs, below
geom::RoofSpec roofInFrame(geom::RoofSpec s, const gp_Trsf& t);                                // roofs, below

// How a wall goes in an edit (docs/lanes/corners.md): as a whole in plan (`motion`: moved, or
// turned about an upright axis) and / or its band changed (thicker, thinner; its line stays).
// A wall that is not named stays as it is.
struct WallAfter {
  gp_Trsf motion;
  std::optional<std::pair<double, double>> band;  // right, leftExt
  std::optional<std::pair<double, double>> ends;  // where its two ends are along its line as drawn (made longer, shorter)
};
using WallsAfter = std::map<std::size_t, WallAfter>;

WallsAfter wallsMoved(const std::map<std::size_t, gp_Vec>& displaced) {
  WallsAfter out;
  for (const auto& [index, d] : displaced) out[index].motion.SetTranslation(d);
  return out;
}

// Whether a motion (plan) leaves things where they are / turns them.
bool motionTurns(const gp_Trsf& t) { return std::abs(t.Value(1, 2)) > 1e-12 || t.Value(1, 1) < 1.0 - 1e-12; }
bool motionStill(const gp_Trsf& t) { return !motionTurns(t) && t.TranslationPart().Modulus() < tolerance::kLinear; }

// Wall `index` as it is after the edit, seen from a wall that goes by `viewer` (its end is still
// where it was drawn; `length` too).
WallBand wallAfter(const std::vector<WallBand>& walls, const WallsAfter& after, std::size_t index, const gp_Trsf& viewer) {
  WallBand out = walls[index];
  const auto it = after.find(index);
  const gp_Trsf relative = it == after.end() ? viewer.Inverted() : viewer.Inverted() * it->second.motion;
  out.start.Transform(relative);
  out.dir.Transform(relative);
  out.left.Transform(relative);
  if (it != after.end() && it->second.band) {
    out.right = it->second.band->first;
    out.leftExt = it->second.band->second;
  }
  return out;
}

void settleWallJoins(const Document& document, ChangeSet& changes, const RegenContext& context,
                     const std::vector<WallBand>& walls, const std::vector<std::array<WallEnd, 2>>& ends,
                     const WallsAfter& after, const std::set<std::size_t>& primary,
                     const std::set<std::size_t>& keepShape, const std::set<ObjectId>& movedObjects, JoinFollow& report) {
  (void)primary;
  auto motionOf = [&](std::size_t index) {
    const auto it = after.find(index);
    return it == after.end() ? gp_Trsf() : it->second.motion;
  };
  // An end on another wall's face stays on that face, whichever of the two walls goes: the end
  // is put where this wall's line meets the face as both are after the edit (docs/107). At
  // right-angled corners this changes only the walls joined to a displaced wall; at other
  // angles the displaced wall itself (also one the user moved) is made longer or shorter so
  // that the corner stays closed. The same for a wall turned, or made thicker
  // (docs/lanes/corners.md): its neighbours' ends go to where its faces are now.
  for (std::size_t k = 0; k < walls.size(); ++k) {
    if (keepShape.count(k)) continue;
    const WallBand& w = walls[k];
    const gp_Trsf own = motionOf(k);
    double s0 = 0.0, s1 = w.length;
    bool touched = false;
    for (int end = 0; end < 2; ++end) {
      const WallEnd& e = ends[k][static_cast<std::size_t>(end)];
      if (!e.partner || !e.joined || (!after.count(*e.partner) && !after.count(k))) continue;
      const WallBand& o = walls[*e.partner];
      const gp_Trsf relative = own.Inverted() * motionOf(*e.partner);  // how the partner goes, seen from this wall
      const WallBand now = wallAfter(walls, after, *e.partner, own);
      const bool sameBand = std::abs(now.right - o.right) < tolerance::kLinear && std::abs(now.leftExt - o.leftExt) < tolerance::kLinear;
      if (e.atNode) {
        // End to end with a wall that runs (nearly) straight on (C2-2): the end goes to where
        // the two lines meet now; in one line, to the other wall's end.
        const auto given = after.find(*e.partner);
        const bool first = e.onPartner < o.length / 2;
        const double theirs = given != after.end() && given->second.ends ? (first ? given->second.ends->first : given->second.ends->second)
                                                                          : (first ? 0.0 : o.length);
        if (motionStill(relative) && std::abs(theirs - (first ? 0.0 : o.length)) < tolerance::kLinear) continue;
        const double s = end == 0 ? 0.0 : w.length;
        const auto there = std::abs(gp_Vec(w.dir).Crossed(gp_Vec(now.dir)).Z()) >= 0.02 ? meet(w.start, w.dir, now.start, now.dir) : std::nullopt;
        const double value = there ? there->first
                                   : gp_Vec(w.start, now.start.Translated(gp_Vec(now.dir) * theirs)).Dot(gp_Vec(w.dir));
        if (std::abs(value - s) < 1e-6) continue;
        (end == 0 ? s0 : s1) = value;
        touched = true;
        continue;
      }
      if (motionStill(relative) && sameBand) continue;
      // Turned until the two run (nearly) alongside: no corner any more, let go.
      if (motionTurns(relative) && std::abs(gp_Vec(w.dir).Crossed(gp_Vec(now.dir)).Z()) < 0.25) continue;
      const double s = end == 0 ? 0.0 : w.length;
      const auto a0 = meet(w.start, w.dir, o.start.Translated(gp_Vec(o.left) * o.leftExt), o.dir);
      const auto b0 = meet(w.start, w.dir, o.start.Translated(gp_Vec(o.left) * -o.right), o.dir);
      const auto a = meet(w.start, w.dir, now.start.Translated(gp_Vec(now.left) * now.leftExt), now.dir);
      const auto b = meet(w.start, w.dir, now.start.Translated(gp_Vec(now.left) * -now.right), now.dir);
      if (!a || !b || !a0 || !b0) continue;
      // Still beside the partner where it goes? (Gone past this wall: let go.) Not asked at a
      // corner, where the partner's own end follows this wall (docs/159: a slanted wall moved
      // outwards used to let go of both corners and stick out through them).
      const auto there = meet(w.start, w.dir, now.start, now.dir);
      const bool corner = std::abs(e.onPartner) <= e.reach || std::abs(e.onPartner - o.length) <= e.reach;
      if (!there || (!corner && (there->second < -e.reach || there->second > o.length + e.reach))) continue;
      // The face it was on (the partner's left or right one), where that face is now.
      const bool onLeft = std::abs(s - a0->first) < std::abs(s - b0->first);
      const double value = onLeft ? a->first : b->first;
      if (std::abs(value - s) < 1e-6) continue;
      (end == 0 ? s0 : s1) = value;
      touched = true;
    }
    if (!touched) continue;
    const Object& was = *w.object;
    auto stays = [&] { report.left.push_back(was.name); };
    if (was.locked || s1 - s0 < tolerance::kMinDimension) {
      stays();
      continue;
    }
    const Object* pending = changes.pending(was.id);
    Object object = pending ? *pending : was;
    Recipe recipe = w.recipe;
    auto& rect = std::get<RectangleProfile>(recipe.base);
    const gp_Pnt p0 = w.start.Translated(gp_Vec(w.dir) * s0), p1 = w.start.Translated(gp_Vec(w.dir) * s1);
    rect.plane.origin = p0.Translated(gp_Vec(w.left) * -w.right).Transformed(w.toWorld.Inverted());
    rect.width = s1 - s0;
    if (w.path.empty()) object.recipe = std::move(recipe);
    else replaceOperand(object.recipe, w.path, 0, std::move(recipe));
    // Its openings stay where they are (in the wall's own frame): all must still be in the wall.
    bool inside = true;
    for (const OpeningExtent& e : openingExtents(was, document.worldTransform(was))) {
      const gp_Vec u(gp::DZ().Crossed(e.normal));
      const double a = gp_Vec(p0.XYZ()).Dot(u), b = gp_Vec(p1.XYZ()).Dot(u);
      inside &= e.u0 >= std::min(a, b) - tolerance::kLinear && e.u1 <= std::max(a, b) + tolerance::kLinear;
    }
    if (!inside || (!deferWall(object) && !wallshapes::rebuildOne(object, context))) {  // (lane wallmove: in a batch, made at its end)
      stays();
      continue;
    }
    changes.modify(object);
    ++report.followed;
  }
  // Where a plan point standing in walls goes with them (docs/102, docs/169; docs/lanes/corners.md):
  // the walls it stands in (within a wall's thickness, and at a corner the other wall's too) whose
  // height is within `above` of `z0`..`z1`. It keeps its place across each of them: on a face it
  // stays on that face (a floor drawn to the inner faces), else as far from the wall's line. In
  // two walls that are not parallel it goes to where those two lines meet now (so it follows a
  // slanted corner along the other wall); in one wall, straight across with that wall's line.
  auto followAt = [&](const gp_Pnt& p, double z0, double z1, double above) {
    struct Holder {
      gp_Pnt at;  // a point of the line through `p` along the wall, as it is now
      gp_Dir dir, was;
      bool changed = false;
    };
    std::vector<Holder> holders;
    for (std::size_t index = 0; index < walls.size(); ++index) {
      const WallBand& w = walls[index];
      if (z1 < w.z0 - 1.0 || z0 > w.z1 + above) continue;  // not at this wall's height
      const gp_Vec to(w.start, gp_Pnt(p.X(), p.Y(), w.start.Z()));
      const double along = to.Dot(gp_Vec(w.dir)), across = to.Dot(gp_Vec(w.left));
      const double thick = w.right + w.leftExt + 1.0;
      if (along < -thick || along > w.length + thick || across < -w.right - 1.0 || across > w.leftExt + 1.0) continue;
      const WallBand now = wallAfter(walls, after, index, gp_Trsf());
      double offset = across;
      if (std::abs(across - w.leftExt) <= 1.0) offset += now.leftExt - w.leftExt;
      else if (std::abs(across + w.right) <= 1.0) offset -= now.right - w.right;
      Holder h{now.start.Translated(gp_Vec(now.left) * offset), now.dir, w.dir, false};
      // (Moved along its own line only: its line is where it was.)
      const gp_Vec gone(gp_Pnt(p.X(), p.Y(), h.at.Z()), h.at);
      h.changed = after.count(index) > 0 && (!now.dir.IsParallel(w.dir, 1e-12) ||
                                             (gone - gp_Vec(now.dir) * gone.Dot(gp_Vec(now.dir))).Magnitude() >= tolerance::kLinear);
      holders.push_back(h);
    }
    const auto first = std::find_if(holders.begin(), holders.end(), [](const Holder& h) { return h.changed; });
    if (first == holders.end()) return gp_Vec(0, 0, 0);
    // The other wall of a corner: one that goes too, else one that stays.
    const Holder* other = nullptr;
    for (const bool changed : {true, false})
      for (const Holder& h : holders)
        if (!other && h.changed == changed && !h.was.IsParallel(first->was, 1e-6) && !h.dir.IsParallel(first->dir, 1e-6)) other = &h;
    // A wall turned: the point stays where its corner is let go (the two walls run alongside
    // each other now, as for the walls' own ends above), or, standing in that wall alone, where
    // the wall was turned right away from it.
    const bool turned = !first->dir.IsParallel(first->was, 1e-12) || gp_Vec(first->dir).Dot(gp_Vec(first->was)) < 0;
    if (turned) {
      const bool hadCorner = std::any_of(holders.begin(), holders.end(), [&](const Holder& h) { return !h.was.IsParallel(first->was, 1e-6); });
      if (hadCorner && (!other || std::abs(gp_Vec(first->dir).Crossed(gp_Vec(other->dir)).Z()) < 0.25)) return gp_Vec(0, 0, 0);
      if (!hadCorner && gp_Vec(first->dir).Dot(gp_Vec(first->was)) < 0.7071) return gp_Vec(0, 0, 0);
    }
    gp_Pnt q;
    const auto corner = other ? meet(first->at, first->dir, other->at, other->dir) : std::nullopt;
    if (corner) {
      q = first->at.Translated(gp_Vec(first->dir) * corner->first);
    } else {
      const gp_Vec to(first->at, gp_Pnt(p.X(), p.Y(), first->at.Z()));
      q = first->at.Translated(gp_Vec(first->dir) * to.Dot(gp_Vec(first->dir)));
    }
    return gp_Vec(q.X() - p.X(), q.Y() - p.Y(), 0.0);
  };
  // Slabs: an outline corner standing in a wall that goes sideways goes with it.
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "slab" || o.locked || movedObjects.count(o.id)) continue;
    const Recipe* core = slabCore(o.recipe);
    const auto* polygon = core ? std::get_if<PolygonProfile>(&core->base) : nullptr;
    if (!polygon || core->modifiers.empty() || !std::holds_alternative<ExtrudeOp>(core->modifiers.front())) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    const double top = box.CornerMax().Z(), bottom = box.CornerMin().Z();
    const gp_Trsf world = document.worldTransform(o);
    std::vector<gp_Pnt> points = polygon->points;
    bool any = false;
    for (gp_Pnt& local : points) {
      const gp_Pnt p = local.Transformed(world);
      const gp_Vec delta = followAt(p, bottom, top, 1.0);
      if (delta.Magnitude() < tolerance::kLinear) continue;
      local = p.Translated(delta).Transformed(world.Inverted());
      any = true;
    }
    if (!any) continue;
    const Object* pending = changes.pending(o.id);
    Object slab = pending ? *pending : o;
    const Recipe* own = slabCore(slab.recipe);
    if (!own || !std::holds_alternative<PolygonProfile>(own->base)) continue;
    Recipe moved = *own;
    std::get<PolygonProfile>(moved.base).points = points;
    setSlabCore(slab.recipe, std::move(moved));
    slab.faceMaterials.clear();
    slab.hiddenEdges.clear();
    if (!rebuild(slab, context)) {
      report.left.push_back(o.name);
      continue;
    }
    changes.modify(slab);
    ++report.slabs;
  }
  // docs/169: the sideways move of the displaced walls a plan point stands in (within a wall's
  // thickness, and at a corner the other wall's too; two walls of one direction count once),
  // when `z0`..`z1` is within `reach` of the wall's height.
  const auto& sidewaysAt = followAt;
  // Columns standing in a wall, and beams lying along one (on it or in it): moved with its
  // sideways move, as they are. Beams across a wall (their length would change) stay.
  for (const Object& o : document.objects()) {
    if (o.locked || movedObjects.count(o.id) || changes.erased(o.id)) continue;
    const auto* m = std::get_if<LinearMember>(&o.recipe.base);
    if (!m) continue;
    const gp_Trsf world = document.worldTransform(o);
    const gp_Pnt a = m->start.Transformed(world), b = m->end.Transformed(world);
    const gp_Vec axis(a, b);
    if (axis.Magnitude() < tolerance::kLinear) continue;
    const gp_Dir dir(axis);
    gp_Vec delta(0, 0, 0);
    if (std::abs(dir.Z()) > 0.999) {
      // A column: its axis in the wall, its height overlapping the wall's.
      delta = sidewaysAt(a, std::min(a.Z(), b.Z()), std::max(a.Z(), b.Z()), 1.0);
    } else if (std::abs(dir.Z()) < 1e-3) {
      // A beam: both ends in the same walls, along them (on the wall: up to 600 over its top).
      const gp_Vec da = sidewaysAt(a, a.Z(), a.Z(), 600.0), db = sidewaysAt(b, b.Z(), b.Z(), 600.0);
      if (da.Magnitude() < tolerance::kLinear || (da - db).Magnitude() > tolerance::kLinear) continue;
      // Along a displaced wall: the move is across the beam, not along it.
      if (std::abs(gp_Vec(dir).Dot(da.Normalized())) > 1e-3) continue;
      delta = da;
    }
    if (delta.Magnitude() < tolerance::kLinear) continue;
    const Object* pending = changes.pending(o.id);
    Object member = pending ? *pending : o;
    gp_Trsf shift;
    shift.SetTranslation(delta);
    member.transform = localDelta(document.parentTransform(o), shift) * member.transform;
    changes.modify(member);
    ++report.members;
  }
  // Lane modeler-c (C2-1, what docs/169 left): a beam that ends in a wall it runs across (a beam
  // from wall to wall, or from a wall to a post) keeps that end where it stood across the wall:
  // on the face it reached, else as far from the wall's line. The beam stays on its own line and
  // is made longer or shorter; a wall that only slides along itself changes nothing.
  for (const Object& o : document.objects()) {
    if (o.locked || movedObjects.count(o.id) || changes.erased(o.id) || changes.pending(o.id)) continue;
    const auto* m = std::get_if<LinearMember>(&o.recipe.base);
    if (!m) continue;
    const gp_Trsf world = document.worldTransform(o);
    if (std::abs(world.ScaleFactor() - 1.0) > 1e-9) continue;
    const gp_Pnt ends2[2] = {m->start.Transformed(world), m->end.Transformed(world)};
    const gp_Vec axis(ends2[0], ends2[1]);
    if (axis.Magnitude() < tolerance::kLinear || std::abs(gp_Dir(axis).Z()) >= 1e-3) continue;
    const gp_Dir dir(axis);
    gp_Pnt now2[2] = {ends2[0], ends2[1]};
    bool any = false;
    for (int end = 0; end < 2; ++end) {
      const gp_Pnt& p = ends2[end];
      for (std::size_t index = 0; index < walls.size(); ++index) {
        if (!after.count(index)) continue;
        const WallBand& w = walls[index];
        if (p.Z() < w.z0 - 1.0 || p.Z() > w.z1 + 600.0) continue;  // in the wall, or on it (as for beams along a wall)
        if (std::abs(gp_Vec(dir).Crossed(gp_Vec(w.dir)).Z()) < 0.25) continue;  // along it: carried above
        const gp_Vec to(w.start, gp_Pnt(p.X(), p.Y(), w.start.Z()));
        const double along = to.Dot(gp_Vec(w.dir)), across = to.Dot(gp_Vec(w.left));
        if (along < -1.0 || along > w.length + 1.0 || across < -w.right - 1.0 || across > w.leftExt + 1.0) continue;
        const WallBand there = wallAfter(walls, after, index, gp_Trsf());
        double offset = across;
        if (std::abs(across - w.leftExt) <= 1.0) offset += there.leftExt - w.leftExt;
        else if (std::abs(across + w.right) <= 1.0) offset -= there.right - w.right;
        if (std::abs(gp_Vec(dir).Crossed(gp_Vec(there.dir)).Z()) < 0.25) break;  // turned alongside the beam: let go
        const gp_Pnt on = there.start.Translated(gp_Vec(there.left) * offset);
        const auto met = meet(gp_Pnt(p.X(), p.Y(), on.Z()), dir, on, there.dir);
        if (!met || std::abs(met->first) < tolerance::kLinear) break;
        now2[end] = p.Translated(gp_Vec(dir) * met->first);
        any = true;
        break;
      }
    }
    if (!any) continue;
    if (gp_Vec(now2[0], now2[1]).Dot(gp_Vec(dir)) < tolerance::kMinDimension) {
      report.left.push_back(o.name);
      continue;
    }
    Object member = o;
    auto& own = std::get<LinearMember>(member.recipe.base);
    own.start = now2[0].Transformed(world.Inverted());
    own.end = now2[1].Transformed(world.Inverted());
    if (!rebuild(member, context)) {
      report.left.push_back(o.name);
      continue;
    }
    changes.modify(member);
    ++report.beams;
  }
  // Roofs: an outline corner standing in a displaced wall (the roof bearing on it) goes with it.
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "roof" || o.locked || movedObjects.count(o.id) || changes.erased(o.id)) continue;
    const auto stored = storedRoofOf(document, &o);
    if (!stored) continue;
    geom::RoofSpec spec = roofInFrame(stored->first, stored->second);
    bool any = false;
    for (gp_Pnt& p : spec.outline) {
      const gp_Vec delta = sidewaysAt(p, spec.height, spec.height, 1.0);
      if (delta.Magnitude() < tolerance::kLinear) continue;
      p.Translate(gp_Vec(delta.X(), delta.Y(), 0));
      any = true;
    }
    // C1-1: the corners of its holes stand in the upper storey's walls.
    for (auto& hole : spec.holes)
      for (gp_Pnt& p : hole) {
        const gp_Vec delta = sidewaysAt(p, spec.height, spec.height + 1000.0, 1.0);
        if (delta.Magnitude() < tolerance::kLinear) continue;
        p.Translate(gp_Vec(delta.X(), delta.Y(), 0));
        any = true;
      }
    if (!any) continue;
    const geom::RoofSpec local = roofInFrame(spec, stored->second.Inverted());
    const auto roof = geom::makeRoof(local);
    if (!roof) {
      report.left.push_back(o.name);
      continue;
    }
    const Object* pending = changes.pending(o.id);
    Object object = pending ? *pending : o;
    object.recipe.base = ImportedShape{roof->solid, "roof"};
    object.attributes["roof_spec"] = roofSpecText(local);
    object.faceMaterials.clear();
    object.hiddenEdges.clear();
    if (!rebuild(object, context)) {
      report.left.push_back(o.name);
      continue;
    }
    changes.modify(object);
    ++report.roofs;
  }
}

// Carries the walls at the corners of displaced walls along with the part of the move that
// runs along those walls. `ends`: which ends of each wall moved along its line (both for a
// slide, one for a change of length).
void carryCorners(const Document& document, ChangeSet& changes, const std::vector<WallBand>& walls,
                  const std::vector<std::array<WallEnd, 2>>& ends, const std::map<std::size_t, gp_Vec>& along,
                  const std::map<std::size_t, std::array<bool, 2>>& movedEnds, std::map<std::size_t, gp_Vec>& displaced,
                  const std::set<std::size_t>& primary, JoinFollow& report) {
  for (const auto& [i, p] : along) {
    if (p.Magnitude() < tolerance::kLinear) continue;
    for (int end = 0; end < 2; ++end) {
      if (!movedEnds.at(i)[static_cast<std::size_t>(end)]) continue;
      for (std::size_t j : cornerPartners(walls, ends, i, end)) {
        if (primary.count(j) || displaced.count(j)) continue;  // moved by the user, or carried already
        const Object& was = *walls[j].object;
        if (was.locked) {
          report.left.push_back(was.name);
          continue;
        }
        gp_Trsf t;
        t.SetTranslation(p);
        const Object* pending = changes.pending(was.id);
        Object o = pending ? *pending : was;
        o.transform = localDelta(document.parentTransform(o), t) * o.transform;
        changes.modify(o);
        displaced[j] = p;
        ++report.carried;
      }
    }
  }
}

std::optional<gp_Dir> wallLeftSide(const Document& document, const Object& o) {
  const auto band = wallBand(document, o);
  return band ? std::optional<gp_Dir>(band->left) : std::nullopt;
}

std::vector<WallBand> allWallBands(const Document& document) {
  std::vector<WallBand> walls;
  for (const Object& o : document.objects())
    if (auto w = wallBand(document, o)) walls.push_back(std::move(*w));
  return walls;
}

}  // namespace

namespace {
const FloorLevel* levelAtHeight(const std::vector<FloorLevel>& levels, double z);  // with the level helpers
}  // namespace

Result<Modeler::GridPinning> Modeler::pinToGrid(const std::vector<ObjectId>& ids, const std::string& grid,
                                                double tolerance) {
  using R = Result<GridPinning>;
  // The grid: the one named, or the only one.
  const Object* gridObject = nullptr;
  if (!grid.empty()) {
    gridObject = document_.find(grid);
    if (!gridObject || !gridSpec(grid)) return R::failure("No grid '" + grid + "'");
  } else {
    for (const Object& o : document_.objects()) {
      if (!gridSpec(o.id)) continue;
      if (gridObject) {
        // Lane mcpwalk1: which ones there are, so that the next call can name one.
        std::string named;
        for (const Object& g : document_.objects())
          if (gridSpec(g.id)) named += (named.empty() ? "" : ", ") + g.name + " = " + g.id;
        return R::failure("There are several grids: name the one to pin to: " + named);
      }
      gridObject = &o;
    }
    if (!gridObject) return R::failure("There is no grid to pin to");
  }
  const GridSpec& spec = *gridSpec(gridObject->id);
  const gp_Trsf gridWorld = document_.worldTransform(*gridObject);
  auto crossingAt = [&](const gp_Pnt& p) -> std::optional<std::pair<std::string, std::string>> {
    for (const GridAxis& x : spec.x)
      for (const GridAxis& y : spec.y) {
        const auto c = crossingOf(spec, gridWorld, x.id, y.id);
        if (c && std::hypot(c->X() - p.X(), c->Y() - p.Y()) <= tolerance) return std::make_pair(x.id, y.id);
      }
    return std::nullopt;
  };
  std::vector<ObjectId> targets = ids;
  if (targets.empty())
    for (const Object& o : document_.objects())
      if ((std::holds_alternative<LinearMember>(o.recipe.base) && !o.gridPin) ||
          (attributeOf(o, "kind") == "wall" && !o.attributes.count(kWallGridPin)))
        targets.push_back(o.id);
  if (targets.empty()) return R::failure("No members to pin");
  GridPinning out;
  ChangeSet changes(document_);
  for (const ObjectId& id : targets) {
    const Object* o = document_.find(id);
    if (!o) return R::failure("Object not found");
    // A wall (docs/129): each end of its line pinned to the nearest crossing within its thickness
    // (+ `tolerance`) in plan, the two ends to two crossings.
    if (attributeOf(*o, "kind") == "wall" && !o->locked) {
      const auto w = wallBand(document_, *o);
      if (!w) {
        out.left.push_back(o->name);
        continue;
      }
      const double reach = w->right + w->leftExt + tolerance;
      auto nearest = [&](const gp_Pnt& p) -> std::optional<std::pair<std::string, std::string>> {
        std::optional<std::pair<std::string, std::string>> best;
        double gap = reach;
        for (const GridAxis& x : spec.x)
          for (const GridAxis& y : spec.y) {
            const auto c = crossingOf(spec, gridWorld, x.id, y.id);
            if (!c) continue;
            const double g = std::hypot(c->X() - p.X(), c->Y() - p.Y());
            if (g <= gap) gap = g, best = std::make_pair(x.id, y.id);
          }
        return best;
      };
      const auto ca = nearest(w->start), cb = nearest(w->start.Translated(gp_Vec(w->dir) * w->length));
      if (!ca || !cb || *ca == *cb) {
        out.left.push_back(o->name);
        continue;
      }
      Object pinned = *o;
      pinned.attributes[kWallGridPin] =
          nlohmann::json{{"grid", gridObject->id}, {"ends", nlohmann::json::array({nlohmann::json::array({ca->first, ca->second}), nlohmann::json::array({cb->first, cb->second})})}}.dump();
      changes.modify(pinned);
      ++out.pinned;
      ++out.walls;
      continue;
    }
    const auto* member = std::get_if<LinearMember>(&o->recipe.base);
    if (!member || o->locked) {
      out.left.push_back(o->name);
      continue;
    }
    const gp_Trsf world = document_.worldTransform(*o);
    const gp_Pnt a = member->start.Transformed(world), b = member->end.Transformed(world);
    const auto ca = crossingAt(a), cb = crossingAt(b);
    if (!ca || !cb) {
      out.left.push_back(o->name);
      continue;
    }
    GridPin pin;
    pin.grid = gridObject->id;
    pin.startX = ca->first;
    pin.startY = ca->second;
    pin.endX = cb->first;
    pin.endY = cb->second;
    if (const FloorLevel* l = levelAtHeight(document_.settings().levels, a.Z())) pin.startLevel = l->id;
    if (const FloorLevel* l = levelAtHeight(document_.settings().levels, b.Z())) pin.endLevel = l->id;
    Object pinned = *o;
    pinned.gridPin = pin;
    changes.modify(pinned);
    ++out.pinned;
  }
  if (out.pinned == 0) return R::failure("No member or wall has both ends on crossings of the grid (nothing was changed)");
  history_.execute(changes.build("Pin To Grid"));
  return out;
}

Result<int> Modeler::unpinFromGrid(const std::vector<ObjectId>& ids) {
  using R = Result<int>;
  ChangeSet changes(document_);
  int count = 0;
  auto letGo = [&](const Object& o) {
    if (!o.gridPin && !o.attributes.count(kWallGridPin)) return;
    if (o.locked) return;
    Object free = o;
    free.gridPin.reset();
    free.attributes.erase(kWallGridPin);
    changes.modify(free);
    ++count;
  };
  if (ids.empty()) {
    for (const Object& o : document_.objects()) letGo(o);
  } else {
    for (const ObjectId& id : ids) {
      const Object* o = document_.find(id);
      if (!o) return R::failure("Object not found");
      letGo(*o);
    }
  }
  if (count == 0) return R::failure("Nothing here is pinned to a grid");
  history_.execute(changes.build("Unpin From Grid"));
  return count;
}

Result<Modeler::StoreyCopy> Modeler::copyStorey(const std::string& fromLevel, const std::string& toLevel) {
  using R = Result<StoreyCopy>;
  const std::vector<FloorLevel>& levels = document_.settings().levels;
  const auto level = [&](const std::string& id) -> const FloorLevel* {
    for (const FloorLevel& l : levels)
      if (l.id == id || l.name == id) return &l;
    return nullptr;
  };
  const FloorLevel* from = level(fromLevel);
  const FloorLevel* to = level(toLevel);
  if (!from || !to) return R::failure("No such level");
  const double dz = to->elevation - from->elevation;
  if (std::abs(dz) < 1.0) return R::failure("The two levels are at one height");
  auto ceilingOf = [&](double floor) {
    std::optional<double> next;
    for (const FloorLevel& l : levels)
      if (l.elevation > floor + 1e-6 && (!next || l.elevation < *next)) next = l.elevation;
    return next;
  };
  auto inStorey = [&](double z0, double floor) {
    const auto ceiling = ceilingOf(floor);
    return z0 >= floor - 300.0 && (!ceiling || z0 < *ceiling - 300.0);
  };
  auto bottom = [&](const Object& o) -> std::optional<double> {
    const Bnd_Box box = document_.worldBounds(o);
    if (box.IsVoid()) return std::nullopt;
    return box.CornerMin().Z() + box.GetGap();
  };
  auto kindOf = [](const Object& o) { const auto k = o.attributes.find("kind"); return k == o.attributes.end() ? std::string() : k->second; };
  // What stands in each storey now.
  std::vector<ObjectId> picked;
  bool targetHasSlab = false;
  for (const Object& o : document_.objects()) {
    if (!o.parent.empty() || o.attributes.count("grid_part")) continue;
    const std::string kind = kindOf(o);
    if (kind == "room") {
      const auto* note = std::get_if<TextNote>(&o.recipe.base);
      if (!note) continue;
      const double z = note->position.Transformed(document_.worldTransform(o)).Z();
      if (inStorey(z, from->elevation)) picked.push_back(o.id);
      continue;
    }
    const ObjectKind k = o.kind();
    if (k != ObjectKind::Solid && k != ObjectKind::Shell && k != ObjectKind::Instance && k != ObjectKind::Group) continue;
    const auto z0 = bottom(o);
    if (!z0) continue;
    if (inStorey(*z0, to->elevation)) {
      if (kind == "wall") return R::failure("Walls already stand on '" + to->name + "': copying would double them (nothing was changed)");
      if (kind == "slab") targetHasSlab = true;
    }
    if (inStorey(*z0, from->elevation)) picked.push_back(o.id);
  }
  StoreyCopy out;
  std::vector<ObjectId> roots;
  for (const ObjectId& id : picked) {
    const Object* o = document_.find(id);
    if (kindOf(*o) == "slab" && targetHasSlab) {
      out.slabsLeft = true;
      continue;
    }
    roots.push_back(id);
  }
  if (roots.empty()) return R::failure("Nothing stands on '" + from->name + "' to copy");
  history_.beginGroup("Copy Storey");
  gp_Trsf up;
  up.SetTranslation(gp_Vec(0, 0, dz));
  const auto made = copy(roots, up);
  if (!made) {
    history_.abortGroup();
    return R::failure(made.error());
  }
  // Levels: what was on a level goes onto the one as far above, or loses it.
  auto shifted = [&](const std::string& id) -> std::optional<std::string> {
    for (const FloorLevel& l : levels)
      if (l.id == id) {
        for (const FloorLevel& m : levels)
          if (std::abs(m.elevation - (l.elevation + dz)) < 1e-6) return m.id;
        return std::nullopt;
      }
    return std::nullopt;
  };
  // docs/186: each room copied, by the room it was copied from (the same place, dz higher).
  std::map<ObjectId, ObjectId> roomCopies;
  auto notePoint = [&](const Object& o) -> std::optional<gp_Pnt> {
    const auto* note = std::get_if<TextNote>(&o.recipe.base);
    if (!note) return std::nullopt;
    return note->position.Transformed(document_.worldTransform(o));
  };
  for (const ObjectId& id : *made) {
    const Object* copied = document_.find(id);
    if (!copied || kindOf(*copied) != "room") continue;
    const auto at = notePoint(*copied);
    if (!at) continue;
    for (const ObjectId& original : roots) {
      const Object* was = document_.find(original);
      if (!was || kindOf(*was) != "room" || roomCopies.count(original)) continue;
      const auto from = notePoint(*was);
      if (from && from->Translated(gp_Vec(0, 0, dz)).Distance(*at) < 1e-6) {
        roomCopies[original] = id;
        break;
      }
    }
  }
  ChangeSet changes(document_);
  bool any = false;
  for (const ObjectId& id : *made) {
    const Object* copied = document_.find(id);
    if (!copied) continue;
    Object o = *copied;
    bool changed = false;
    if (kindOf(o) == "ceiling") {
      // It belongs to the copied room, and was made dz higher (so it still follows that room).
      const auto room = o.attributes.find("room");
      if (room != o.attributes.end() && roomCopies.count(room->second)) room->second = roomCopies.at(room->second), changed = true;
      nlohmann::json madeAs = nlohmann::json::parse(attributeOf(o, "ceiling_made"), nullptr, false);
      if (madeAs.is_object() && madeAs.contains("underside")) {
        madeAs["underside"] = madeAs.value("underside", 0.0) + dz;
        o.attributes["ceiling_made"] = madeAs.dump();
        changed = true;
      }
    }
    if (kindOf(o) == "room") {  // lane lawsafe1: joined to the copy of its partner (法28条4項), not to the room below
      nlohmann::json daylight = nlohmann::json::parse(attributeOf(o, "room_daylight"), nullptr, false);
      if (daylight.is_object() && daylight.contains("joined_with")) {
        const auto partner = roomCopies.find(daylight.value("joined_with", std::string()));
        if (partner != roomCopies.end()) daylight["joined_with"] = partner->second;
        else daylight.erase("joined_with");
        if (daylight.empty()) o.attributes.erase("room_daylight");
        else o.attributes["room_daylight"] = daylight.dump();
        changed = true;
      }
    }
    for (const char* key : {"base_level", "top_level"}) {
      const auto it = o.attributes.find(key);
      if (it == o.attributes.end()) continue;
      const auto now = shifted(it->second);
      if (now) it->second = *now;
      else o.attributes.erase(it);
      changed = true;
    }
    if (o.gridPin)  // lane fuzz2: a column's too
      for (std::string* level : {&o.gridPin->startLevel, &o.gridPin->endLevel}) {
        if (level->empty()) continue;
        *level = shifted(*level).value_or(std::string());
        changed = true;
      }
    if (changed) changes.modify(o), any = true;
    const std::string kind = kindOf(o);
    if (kind == "wall") ++out.walls;
    else if (kind == "slab") ++out.slabs;
    else if (kind == "room") ++out.rooms;
    else ++out.others;
    out.made.push_back(id);
  }
  if (any) history_.execute(changes.build("Copy Storey"));
  history_.endGroup();
  return out;
}

namespace {
// A wall's layer lines across it (from its outer face inwards), empty when it has no layers
// (or they no longer add up to its thickness).
std::vector<double> layerAcross(const WallBand& w) {
    std::vector<double> across;
    const auto layersText = w.object->attributes.find("wall_layers");
    const auto outside = w.object->attributes.find("wall_outside");
    if (layersText == w.object->attributes.end() || outside == w.object->attributes.end()) return across;
    const nlohmann::json layers = nlohmann::json::parse(layersText->second, nullptr, false);
    if (!layers.is_array() || layers.size() < 2) return across;
    double total = 0.0;
    for (const auto& l : layers) total += l.value("thickness", 0.0);
    if (std::abs(total - (w.right + w.leftExt)) > 1.0) return across;  // changed since: not the layers any more
    const bool outRight = outside->second == "right";
    double run = 0.0;
    for (std::size_t i = 0; i + 1 < layers.size(); ++i) {
      run += layers[i].value("thickness", 0.0);
      across.push_back(outRight ? -w.right + run : w.leftExt - run);
    }
    return across;
}

// --- mitred corners (docs/159) and T joints (docs/177) of walls -------------------------------
constexpr const char* kMitre = "corner_mitre";           // on a wall: its corners are mitred where the other wall's are too
constexpr const char* kMitreMade = "corner_mitre_made";  // what was made for it: made again only when this changes

// A wall's layer edges across it (its left coordinate), from its outer face inwards, and which
// layer is its core. None without layers that add up, or without a core.
struct LayerEdges {
  std::vector<double> edges;  // layer k lies between edges[k] and edges[k + 1]
  std::size_t core = 0;
};

std::optional<LayerEdges> layerEdges(const WallBand& w) {
  if (layerAcross(w).empty()) return std::nullopt;
  const nlohmann::json layers = nlohmann::json::parse(attributeOf(*w.object, "wall_layers"), nullptr, false);
  if (!layers.is_array()) return std::nullopt;
  const bool outRight = attributeOf(*w.object, "wall_outside") == "right";
  LayerEdges out;
  double e = outRight ? -w.right : w.leftExt;
  out.edges.push_back(e);
  bool found = false;
  for (std::size_t k = 0; k < layers.size(); ++k) {
    e += (outRight ? 1.0 : -1.0) * layers[k].value("thickness", 0.0);
    out.edges.push_back(e);
    if (!found && layers[k].value("role", std::string()) == "core") {
      out.core = k;
      found = true;
    }
  }
  if (!found) return std::nullopt;
  return out;
}

// docs/218: where a wall's insulation mark goes across it (its left coordinate, from..to): a layer
// of its build-up named as insulation (断熱, or the material given), else for 充填 (fill) its core
// (柱・間柱), else the whole wall. `place`: "layer", "core" or "middle".
struct InsulationPlace {
  double from = 0.0, to = 0.0;
  std::string place = "middle";
};
InsulationPlace wallInsulationPlace(const WallBand& w) {
  InsulationPlace out{-w.right, w.leftExt, "middle"};
  const nlohmann::json given = nlohmann::json::parse(attributeOf(*w.object, "insulation"), nullptr, false);
  const auto edges = layerEdges(w);
  if (!edges || !given.is_object()) return out;
  const nlohmann::json layers = nlohmann::json::parse(attributeOf(*w.object, "wall_layers"), nullptr, false);
  const std::string material = given.value("material", std::string());
  for (std::size_t k = 0; k < layers.size() && k + 1 < edges->edges.size(); ++k) {
    const std::string name = layers[k].value("name", std::string());
    if (name.find("断熱") != std::string::npos || (!material.empty() && name.find(material) != std::string::npos)) {
      out.from = std::min(edges->edges[k], edges->edges[k + 1]);
      out.to = std::max(edges->edges[k], edges->edges[k + 1]);
      out.place = "layer";
      return out;
    }
  }
  if (given.value("placement", std::string()) == "fill") {
    const std::size_t k = edges->core;
    out.from = std::min(edges->edges[k], edges->edges[k + 1]);
    out.to = std::max(edges->edges[k], edges->edges[k + 1]);
    out.place = "core";
  }
  return out;
}

// A partition `p` whose end `end` meets wall `e` at a T (docs/177): p's core goes on through e's
// layers on that side up to e's core, and e gives those layers up over p's core, so that the
// boards turn the corner. In plan (world).
struct TeePieces {
  std::vector<gp_Pnt> fill;  // for p: its core from just inside its end up to e's core face
  std::vector<gp_Pnt> trim;  // for e: its layers on that side over p's core (and a little beyond its face)
  double faceAcross = 0.0, coreAcross = 0.0;  // e's face p meets and e's core face there (e's left coordinate)
  double core[2] = {0.0, 0.0};                // p's core edges (p's left coordinate)
};

std::optional<TeePieces> teeAt(const WallBand& p, int end, const WallBand& e) {
  if (std::abs(gp_Vec(p.dir).Crossed(gp_Vec(e.dir)).Z()) < 0.25) return std::nullopt;
  const auto pe = layerEdges(p), ee = layerEdges(e);
  if (!pe || !ee) return std::nullopt;
  const gp_Pnt at = p.start.Translated(gp_Vec(p.dir) * (end == 0 ? 0.0 : p.length));
  const double across = gp_Vec(e.start, gp_Pnt(at.X(), at.Y(), e.start.Z())).Dot(gp_Vec(e.left));
  const bool leftFace = std::abs(across - e.leftExt) < std::abs(across + e.right);
  TeePieces out;
  out.faceAcross = leftFace ? e.leftExt : -e.right;
  const double k0 = ee->edges[ee->core], k1 = ee->edges[ee->core + 1];
  out.coreAcross = std::abs(k0 - out.faceAcross) < std::abs(k1 - out.faceAcross) ? k0 : k1;
  if (std::abs(out.coreAcross - out.faceAcross) < 1.0) return std::nullopt;  // no layers on that side
  out.core[0] = pe->edges[pe->core];
  out.core[1] = pe->edges[pe->core + 1];
  // Where p's core edge k crosses e's line at `eAcross`.
  auto point = [&](int k, double eAcross) -> std::optional<gp_Pnt> {
    const gp_Pnt a = p.start.Translated(gp_Vec(p.left) * out.core[k]);
    const auto m = meet(a, p.dir, e.start.Translated(gp_Vec(e.left) * eAcross), e.dir);
    if (!m) return std::nullopt;
    return a.Translated(gp_Vec(p.dir) * m->first);
  };
  const double outward = leftFace ? 50.0 : -50.0;
  gp_Pnt coreAt[2], faceAt[2], beyond[2];
  for (int k = 0; k < 2; ++k) {
    const auto c = point(k, out.coreAcross), f = point(k, out.faceAcross), b = point(k, out.faceAcross + outward);
    if (!c || !f || !b) return std::nullopt;
    coreAt[k] = *c;
    faceAt[k] = *f;
    beyond[k] = *b;
  }
  const gp_Vec in = gp_Vec(p.dir) * (end == 0 ? 10.0 : -10.0);  // the fill overlaps p's own body by this much
  out.fill = {coreAt[0], coreAt[1], faceAt[1].Translated(in), faceAt[0].Translated(in)};
  out.trim = {coreAt[0], coreAt[1], beyond[1], beyond[0]};
  return out;
}

// The T joints between walls that both have the mark: a wall's end on another's face away from
// that wall's ends (where it is a corner).
struct Tee {
  std::size_t p = 0;
  int end = 0;
  std::size_t e = 0;
  TeePieces pieces;
};

std::vector<Tee> teeJoins(const std::vector<WallBand>& walls, const std::vector<std::array<WallEnd, 2>>& ends) {
  std::vector<Tee> out;
  for (std::size_t k = 0; k < walls.size(); ++k) {
    if (!walls[k].object->attributes.count(kMitre)) continue;
    for (int end = 0; end < 2; ++end) {
      const WallEnd& we = ends[k][static_cast<std::size_t>(end)];
      if (!we.partner || !we.joined || !walls[*we.partner].object->attributes.count(kMitre)) continue;
      const auto corner = cornerPartners(walls, ends, k, end);
      if (std::find(corner.begin(), corner.end(), *we.partner) != corner.end()) continue;
      if (const auto pieces = teeAt(walls[k], end, walls[*we.partner])) out.push_back({k, end, *we.partner, *pieces});
    }
  }
  return out;
}
}  // namespace

// docs/90 G-10: walls this step left as shapes that are walls no longer.
void Modeler::noteEditedWalls(const Command& step) {
  std::vector<std::string> names;
  for (const ObjectDelta& d : step.deltas) {
    if (!d.before || !d.after || attributeOf(*d.after, "kind") != "wall" || attributeOf(*d.before, "kind") != "wall") continue;
    if (d.after->shape.IsNull() || wallBand(document_, *d.after)) continue;
    // (Read as it was before: with the placement it has now, which a reshaping edit leaves alone.)
    Object before = *d.before;
    before.transform = d.after->transform;
    if (wallBand(document_, before) || wallBand(document_, *d.before)) names.push_back(d.after->name);
  }
  if (names.empty()) return;
  editedWalls_ = std::move(names);
  ++editedWallsSerial_;
}

bool Modeler::isEditedWall(const ObjectId& id) const {
  const Object* o = document_.find(id);
  return o && attributeOf(*o, "kind") == "wall" && !o->shape.IsNull() && !wallBand(document_, *o);
}

std::optional<gp_Dir> Modeler::exteriorWallNormal(const Document& document, const Object& wall) {
  const auto type = construction::wallType(attributeOf(wall, "wall_type"));
  const auto side = attributeOf(wall, "wall_outside");
  if (!type || !type->exterior || (side != "left" && side != "right")) return std::nullopt;
  const auto band = wallBand(document, wall);
  if (!band) return std::nullopt;
  return side == "left" ? band->left : band->left.Reversed();
}

std::optional<Modeler::LayerUsage> Modeler::layerUsage(const Document& document, const Object& element) {
  const std::string kind = attributeOf(element, "kind");
  LayerUsage usage;
  if (kind == "wall") {
    const auto w = wallBand(document, element);
    if (!w) return std::nullopt;
    const nlohmann::json layers = nlohmann::json::parse(attributeOf(element, "wall_layers"), nullptr, false);
    // Lane houses3 (家 B-6): one layer has no line between two, and is a build-up all the same.
    const bool single = layers.is_array() && layers.size() == 1 && element.attributes.count("wall_outside") &&
                        std::abs(layers[0].value("thickness", 0.0) - (w->right + w->leftExt)) <= 1.0;
    if (!single && layerAcross(*w).empty()) return std::nullopt;  // none, or they no longer add up
    for (const auto& l : layers) usage.layers.push_back({l.value("name", std::string()), l.value("thickness", 0.0)});
    usage.wall = true;
    usage.setName = attributeOf(element, "wall_type_name");
    if (usage.setName.empty()) usage.setName = attributeOf(element, "wall_type");
    // From its outer face: on the left of the drawn line the layers go right, and the other way.
    const bool outRight = attributeOf(element, "wall_outside") == "right";
    usage.offset = outRight ? -w->right : w->leftExt;
    usage.towardsLeft = outRight;
    return usage;
  }
  if (kind != "slab" && kind != "roof") return std::nullopt;
  // Lane houses3 (家 B-6): one layer is a build-up too (a floor of 24 mm plywood alone was written 「構成 未入力」).
  if (typeLayerEdges(document, element).empty()) return std::nullopt;
  const std::string name = attributeOf(element, kTypeName);
  const nlohmann::json reg = typeRegister(document);
  for (const auto& l : reg.at(name).at("layers")) usage.layers.push_back({l.value("name", std::string()), l.value("thickness", 0.0)});
  usage.setName = name;
  return usage;
}

std::optional<std::pair<gp_Pnt, gp_Pnt>> Modeler::wallReferenceLine(const Document& document, const Object& wall) {
  const auto band = wallBand(document, wall);
  if (!band) return std::nullopt;
  return std::pair{band->start, band->start.Translated(gp_Vec(band->dir) * band->length)};
}

std::vector<std::pair<gp_Pnt, gp_Dir>> Modeler::wallLayerPlanes(const Document& document, const Object& wall) {
  std::vector<std::pair<gp_Pnt, gp_Dir>> out;
  const auto w = wallBand(document, wall);
  if (!w) return out;
  for (const double a : layerAcross(*w)) out.emplace_back(w->start.Translated(gp_Vec(w->left) * a), w->left);
  return out;
}

std::string Modeler::insulationText(const Object& object) {
  const auto it = object.attributes.find("insulation");
  if (it == object.attributes.end()) return {};
  const nlohmann::json j = nlohmann::json::parse(it->second, nullptr, false);
  if (!j.is_object() || j.value("material", std::string()).empty()) return {};
  char thickness[32];
  std::snprintf(thickness, sizeof thickness, "%g", j.value("thickness_mm", 0.0));
  const std::string placement = j.value("placement", std::string());
  if (j.value("position", std::string()) == "beam_top")  // docs/lanes/rooflayers.md (A3-4)
    return j.value("material", std::string()) + " " + thickness + " mm（桁上断熱・外張り）";
  return j.value("material", std::string()) + " " + thickness + " mm" +
         (placement == "fill" ? "（充填）" : placement == "outside" ? "（外張り）" : placement == "inside" ? "（内張り）" : "");
}

std::vector<Modeler::InsulationRun> Modeler::insulationRuns(const Document& document, double z) {
  std::vector<InsulationRun> out;
  const std::vector<WallBand> walls = allWallBands(document);
  const auto ends = wallEnds(walls);
  for (std::size_t wi = 0; wi < walls.size(); ++wi) {
    const WallBand& w = walls[wi];
    if (z < w.z0 || z > w.z1) continue;
    const std::string text = insulationText(*w.object);
    if (text.empty()) continue;
    const InsulationPlace place = wallInsulationPlace(w);  // docs/218
    const double middle = (place.from + place.to) / 2;
    // docs/220: at a corner with a wall that has insulation too, the mark ends where it meets that
    // wall's mark (as the layer lines' mitres), so the two meet and neither runs through the
    // other's outer layers; otherwise at this wall's end.
    double startAt = 0.0, endAt = w.length;
    for (int end = 0; end < 2; ++end) {
      const double s = end == 0 ? 0.0 : w.length;
      for (const std::size_t j : cornerPartners(walls, ends, wi, end)) {
        const WallBand& o = walls[j];
        if (insulationText(*o.object).empty()) continue;
        const InsulationPlace theirs = wallInsulationPlace(o);
        const auto m = meet(w.start.Translated(gp_Vec(w.left) * middle), w.dir,
                            o.start.Translated(gp_Vec(o.left) * ((theirs.from + theirs.to) / 2)), o.dir);
        if (!m || std::abs(m->first - s) > w.right + w.leftExt + o.right + o.leftExt) continue;
        (end == 0 ? startAt : endAt) = m->first;
        break;
      }
    }
    // Broken where the plan passes through an opening, as the layer lines.
    std::vector<std::pair<double, double>> gaps;
    if (const auto openings = openingsIn(document, w.object->id))
      for (const OpeningInfo& o : *openings) {
        if (std::abs(o.normal.Z()) > 1e-6 || z < o.bottom || z > o.bottom + o.height) continue;
        const double c = gp_Vec(w.start, gp_Pnt(o.center.X(), o.center.Y(), w.start.Z())).Dot(gp_Vec(w.dir));
        gaps.emplace_back(c - o.along / 2, c + o.along / 2);
      }
    std::sort(gaps.begin(), gaps.end());
    double from = startAt;
    const auto add = [&](double s0, double s1) {
      if (s1 - s0 < 1.0) return;
      gp_Pnt a = w.start.Translated(gp_Vec(w.left) * middle + gp_Vec(w.dir) * s0);
      gp_Pnt b = w.start.Translated(gp_Vec(w.left) * middle + gp_Vec(w.dir) * s1);
      a.SetZ(z);
      b.SetZ(z);
      out.push_back({w.object->id, a, b, place.to - place.from, text, place.place});
    };
    for (const auto& [g0, g1] : gaps) {
      add(from, std::min(g0, endAt));
      from = std::max(from, g1);
    }
    add(from, endAt);
  }
  return out;
}

std::vector<Modeler::WallLine> Modeler::wallLines(const Document& document, double z) {
  std::vector<WallLine> out;
  for (const WallBand& w : allWallBands(document)) {
    if (z < w.z0 || z > w.z1 || w.length < 1.0) continue;
    const double middle = (w.leftExt - w.right) / 2;
    std::vector<std::pair<double, double>> gaps;
    if (const auto openings = openingsIn(document, w.object->id))
      for (const OpeningInfo& o : *openings) {
        if (std::abs(o.normal.Z()) > 1e-6) continue;
        const double c = gp_Vec(w.start, gp_Pnt(o.center.X(), o.center.Y(), w.start.Z())).Dot(gp_Vec(w.dir));
        const double g0 = std::max(0.0, c - o.along / 2), g1 = std::min(w.length, c + o.along / 2);
        if (g1 - g0 >= 1.0) gaps.emplace_back(g0, g1);
      }
    std::sort(gaps.begin(), gaps.end());
    const auto at = [&](double s) {
      gp_Pnt p = w.start.Translated(gp_Vec(w.left) * middle + gp_Vec(w.dir) * s);
      p.SetZ(z);
      return p;
    };
    double from = 0.0;
    for (const auto& [g0, g1] : gaps) {
      if (g1 <= from) continue;
      const double s0 = std::max(g0, from);
      if (s0 - from >= 1.0) out.push_back({w.object->id, at(from), at(s0), false});
      out.push_back({w.object->id, at(s0), at(g1), true});
      from = g1;
    }
    if (w.length - from >= 1.0) out.push_back({w.object->id, at(from), at(w.length), false});
  }
  return out;
}

std::vector<Modeler::WallAtPoint> Modeler::wallsAtPoint(const Document& document, const gp_Pnt& p) {
  constexpr double tol = 1.0;  // mm
  std::vector<WallAtPoint> out;
  for (const WallBand& w : allWallBands(document)) {
    if (w.length < 1.0 || p.Z() < w.z0 - tol || p.Z() >= w.z1 - tol) continue;
    const gp_Vec d(w.start, gp_Pnt(p.X(), p.Y(), w.start.Z()));
    const double across = d.Dot(gp_Vec(w.left));
    if (across < -w.right - tol || across > w.leftExt + tol) continue;
    const double along = d.Dot(gp_Vec(w.dir));
    out.push_back({w.object->id, w.dir, w.left, along, w.length, along >= -tol && along <= w.length + tol});
  }
  return out;
}

std::optional<Modeler::InsulationBand> Modeler::insulationBand(const Document& document, const Object& object) {
  InsulationBand band;
  band.text = insulationText(object);
  if (band.text.empty()) return std::nullopt;
  const std::string kind = attributeOf(object, "kind");
  if (kind == "wall") {
    const auto w = wallBand(document, object);
    if (!w) return std::nullopt;
    const InsulationPlace place = wallInsulationPlace(*w);  // docs/218
    band.middle = std::make_pair(w->start.Translated(gp_Vec(w->left) * ((place.from + place.to) / 2)), w->left);
    band.thickness = place.to - place.from;
    band.place = place.place;
  } else if (kind == "roof") {
    const nlohmann::json spec = nlohmann::json::parse(attributeOf(object, "roof_spec"), nullptr, false);
    if (!spec.is_object()) return std::nullopt;
    band.thickness = spec.value("thickness", 0.0);
  } else if (kind == "slab" || kind == "ceiling") {  // docs/236: a ceiling as a floor
    const TopoDS_Shape shape = document.worldShape(object);
    if (shape.IsNull()) return std::nullopt;
    const Bnd_Box b = geom::exactBounds(shape);
    if (b.IsVoid()) return std::nullopt;
    band.thickness = b.CornerMax().Z() - b.CornerMin().Z();
  } else {
    return std::nullopt;
  }
  if (band.thickness < 1.0) return std::nullopt;
  band.depth = band.thickness / 2;
  if (kind == "ceiling") {
    // docs/lanes/rooflayers.md (A3-4): a layer of its own over the board (天井断熱) or on the 桁 (桁上断熱): drawn
    // above the board's top (a negative depth), between two lines of its own.
    const auto layer = ceilingInsulationLayer(document, object);
    if (!layer) return std::nullopt;
    const double over = layer->bottom - layer->ceilingTop;
    band.thickness = layer->thickness;
    band.depth = -over - layer->thickness / 2;
    band.edges = {-over, -over - layer->thickness};
    band.place = layer->position;
    return band;
  }
  // docs/218: a floor or roof of a type with a layer named as insulation: at that layer.
  if (!band.middle && !typeLayerDepths(document, object).empty()) {
    if (const auto usage = layerUsage(document, object)) {
      const nlohmann::json given = nlohmann::json::parse(attributeOf(object, "insulation"), nullptr, false);
      const std::string material = given.is_object() ? given.value("material", std::string()) : std::string();
      double d = 0.0;
      for (const auto& l : usage->layers) {
        if (l.name.find("断熱") != std::string::npos || (!material.empty() && l.name.find(material) != std::string::npos)) {
          band.depth = d + l.thickness / 2;
          band.thickness = l.thickness;
          band.place = "layer";
          break;
        }
        d += l.thickness;
      }
      // Lane drawpolish1: 充填 with no layer named as insulation: in the layer it is filled in (垂木, 根太), not half way down.
      if (band.place != "layer")
        if (const auto in = insulatedLayers(document, object); !in.empty()) {
          d = 0.0;
          for (std::size_t k = 0; k < in.front(); ++k) d += usage->layers[k].thickness;
          band.depth = d + usage->layers[in.front()].thickness / 2;
          band.thickness = usage->layers[in.front()].thickness;
          band.place = "core";
        }
    }
  }
  return band;
}

std::vector<std::pair<gp_Pnt, gp_Pnt>> Modeler::wallLayerLines(const Document& document, double z,
                                                               const std::set<ObjectId>& only) {
  std::vector<std::pair<gp_Pnt, gp_Pnt>> out;
  const std::vector<WallBand> walls = allWallBands(document);
  const auto acrossOf = [](const WallBand& w) { return layerAcross(w); };
  const auto ends = wallEnds(walls);
  const auto tees = teeJoins(walls, ends);
  for (std::size_t wi = 0; wi < walls.size(); ++wi) {
    const WallBand& w = walls[wi];
    if (!only.empty() && !only.count(w.object->id)) continue;
    if (z < w.z0 || z > w.z1) continue;
    const std::vector<double> across = acrossOf(w);
    if (across.empty()) continue;
    // Corners with a wall of the same build-up (docs/140): each layer line ends where it meets
    // the same layer's line of the other wall (counted from the outer faces), as a mitre.
    std::vector<std::array<double, 2>> endAt(across.size(), {0.0, w.length});
    for (int end = 0; end < 2; ++end) {
      for (const std::size_t j : cornerPartners(walls, ends, wi, end)) {
        const WallBand& o = walls[j];
        if (o.object->attributes.count("wall_layers") == 0 ||
            o.object->attributes.at("wall_layers") != w.object->attributes.at("wall_layers"))
          continue;
        const std::vector<double> other = acrossOf(o);
        if (other.size() != across.size()) continue;
        // The outer faces must meet at the outside of the corner: the outermost lines' meeting
        // point is the farthest from the inside of the corner, i.e. along each wall it lies
        // beyond the innermost lines' meeting point.
        std::vector<double> at(across.size());
        bool fits = true;
        for (std::size_t k = 0; k < across.size() && fits; ++k) {
          const auto m = meet(w.start.Translated(gp_Vec(w.left) * across[k]), w.dir, o.start.Translated(gp_Vec(o.left) * other[k]), o.dir);
          if (!m) fits = false;
          else at[k] = m->first;
        }
        if (!fits) continue;
        const double s = end == 0 ? 0.0 : w.length, reach = w.right + w.leftExt + o.right + o.leftExt;
        bool near = true;
        for (const double a : at) near = near && std::abs(a - s) <= reach;
        // Outermost beyond innermost (seen from the wall's middle): the outer faces are on one side.
        const bool outward = end == 0 ? at.front() <= at.back() + 1e-6 : at.front() >= at.back() - 1e-6;
        if (!near || !outward) continue;
        for (std::size_t k = 0; k < across.size(); ++k) endAt[k][static_cast<std::size_t>(end)] = at[k];
        break;
      }
    }
    // T joints (docs/177): this partition's core lines go on to the other wall's core face; that
    // wall's lines between its face and its core break over the partition's core.
    std::vector<std::vector<std::pair<double, double>>> lineGaps(across.size());
    for (const Tee& t : tees) {
      if (t.p == wi) {
        const WallBand& e = walls[t.e];
        for (std::size_t k = 0; k < across.size(); ++k) {
          if (std::abs(across[k] - t.pieces.core[0]) > 1e-6 && std::abs(across[k] - t.pieces.core[1]) > 1e-6) continue;
          const auto m = meet(w.start.Translated(gp_Vec(w.left) * across[k]), w.dir, e.start.Translated(gp_Vec(e.left) * t.pieces.coreAcross), e.dir);
          if (m) endAt[k][static_cast<std::size_t>(t.end)] = m->first;
        }
      }
      if (t.e == wi) {
        const WallBand& p = walls[t.p];
        const double lo = std::min(t.pieces.faceAcross, t.pieces.coreAcross), hi = std::max(t.pieces.faceAcross, t.pieces.coreAcross);
        for (std::size_t k = 0; k < across.size(); ++k) {
          // docs/196 (owner, checklist 2-8): the line of its core face breaks too, so the
          // partition's core runs into this wall's core with no line across the partition.
          const bool coreFace = std::abs(across[k] - t.pieces.coreAcross) <= 1e-6;
          if (!coreFace && (across[k] <= lo + 1e-6 || across[k] >= hi - 1e-6)) continue;
          const gp_Pnt line = w.start.Translated(gp_Vec(w.left) * across[k]);
          const auto m0 = meet(line, w.dir, p.start.Translated(gp_Vec(p.left) * t.pieces.core[0]), p.dir);
          const auto m1 = meet(line, w.dir, p.start.Translated(gp_Vec(p.left) * t.pieces.core[1]), p.dir);
          if (m0 && m1) lineGaps[k].emplace_back(std::min(m0->first, m1->first), std::max(m0->first, m1->first));
        }
      }
    }
    // Along the wall: its length less the openings the plan passes through.
    std::vector<std::pair<double, double>> gaps;
    if (const auto openings = openingsIn(document, w.object->id)) {
      for (const OpeningInfo& o : *openings) {
        if (std::abs(o.normal.Z()) > 1e-6 || z < o.bottom || z > o.bottom + o.height) continue;
        const double c = gp_Vec(w.start, gp_Pnt(o.center.X(), o.center.Y(), w.start.Z())).Dot(gp_Vec(w.dir));
        gaps.emplace_back(c - o.along / 2, c + o.along / 2);
      }
    }
    auto runsOf = [&](std::vector<std::pair<double, double>> cuts) {
      std::sort(cuts.begin(), cuts.end());
      std::vector<std::pair<double, double>> runs;
      double from = 0.0;
      for (const auto& [g0, g1] : cuts) {
        if (g0 > from + 1e-6) runs.emplace_back(from, std::min(g0, w.length));
        from = std::max(from, g1);
      }
      if (from < w.length - 1e-6) runs.emplace_back(from, w.length);
      return runs;
    };
    for (std::size_t k = 0; k < across.size(); ++k) {
      std::vector<std::pair<double, double>> cuts = gaps;
      cuts.insert(cuts.end(), lineGaps[k].begin(), lineGaps[k].end());
      for (const auto& [r0, r1] : runsOf(std::move(cuts))) {
        const double a = across[k];
        // The wall's own ends moved to the mitre (a run starting / ending at an opening stays).
        const double s0 = r0 <= 1e-6 ? endAt[k][0] : r0, s1 = r1 >= w.length - 1e-6 ? endAt[k][1] : r1;
        if (s1 - s0 < 1e-6) continue;
        gp_Pnt p0 = w.start.Translated(gp_Vec(w.dir) * s0 + gp_Vec(w.left) * a);
        gp_Pnt p1 = w.start.Translated(gp_Vec(w.dir) * s1 + gp_Vec(w.left) * a);
        p0.SetZ(z);
        p1.SetZ(z);
        out.emplace_back(p0, p1);
      }
    }
  }
  return out;
}

Result<std::string> Modeler::pasteOpening(const ObjectId& host, const std::string& openingId, const gp_Pnt& point) {
  using R = Result<std::string>;
  const auto list = openings(host);
  if (!list) return R::failure("The copied opening is no longer there");
  const auto original = std::find_if(list->begin(), list->end(), [&](const OpeningInfo& o) { return o.id == openingId; });
  if (original == list->end()) return R::failure("The copied opening is no longer there");
  // The point as given (a face of a wall in 3D), else at the opening's own height (a plan).
  std::optional<ObjectId> into = wallAt(point);
  if (!into) into = wallAt(gp_Pnt(point.X(), point.Y(), original->center.Z()));
  if (!into) return R::failure("Click on a wall to paste the opening into");
  if (*into == host) {
    const gp_Vec along(point.X() - original->center.X(), point.Y() - original->center.Y(), 0.0);
    return copyOpening(host, original->index, along);
  }
  return copyOpening(host, original->index, gp_Vec(point.XYZ()), *into);
}

std::optional<ObjectId> Modeler::wallAt(const gp_Pnt& p) const {
  std::optional<ObjectId> found;
  double best = 1e300;
  for (const WallBand& w : allWallBands(document_)) {
    if (p.Z() < w.z0 - tolerance::kLinear || p.Z() > w.z1 + tolerance::kLinear) continue;
    const gp_Vec to(w.start, gp_Pnt(p.X(), p.Y(), w.start.Z()));
    const double along = to.Dot(gp_Vec(w.dir)), across = to.Dot(gp_Vec(w.left));
    if (along < -tolerance::kLinear || along > w.length + tolerance::kLinear) continue;
    if (across < -w.right - tolerance::kLinear || across > w.leftExt + tolerance::kLinear) continue;
    const double off = std::abs(across - (w.leftExt - w.right) / 2);
    if (off < best) best = off, found = w.object->id;
  }
  return found;
}

std::vector<std::pair<std::size_t, std::string>> Modeler::wallsMeetingOpenings(const ObjectId& host) const {
  std::vector<std::pair<std::size_t, std::string>> out;
  const auto list = openings(host);
  if (!list || list->empty()) return out;
  const std::vector<WallBand> walls = allWallBands(document_);
  std::optional<std::size_t> hostIndex;
  for (std::size_t i = 0; i < walls.size(); ++i)
    if (walls[i].object->id == host) hostIndex = i;
  if (!hostIndex) return out;
  const auto ends = wallEnds(walls);
  for (std::size_t k = 0; k < walls.size(); ++k) {
    if (k == *hostIndex) continue;
    const WallBand& w = walls[k];
    for (int end = 0; end < 2; ++end) {
      const WallEnd& e = ends[k][static_cast<std::size_t>(end)];
      // Its end at the host: on a face of it, or inside it (drawn to the host's line).
      if (!e.partner || *e.partner != *hostIndex) continue;
      // Where its line meets the host, and how wide it is along the host.
      const gp_Pnt at = w.start.Translated(gp_Vec(w.dir) * (end == 0 ? 0.0 : w.length));
      const double half = (w.right + w.leftExt) / 2;
      for (const OpeningInfo& o : *list) {
        if (std::abs(o.normal.Z()) > 1e-6) continue;
        const gp_Vec u(gp::DZ().Crossed(o.normal));
        const double du = gp_Vec(o.center, gp_Pnt(at.X(), at.Y(), o.center.Z())).Dot(u);
        if (std::abs(du) >= o.along / 2 + half - tolerance::kLinear) continue;
        if (w.z1 <= o.bottom + tolerance::kLinear || w.z0 >= o.bottom + o.height - tolerance::kLinear) continue;
        out.emplace_back(o.index, w.object->name);
      }
    }
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

namespace {

void followWallJoins(const Document& document, ChangeSet& changes, const RegenContext& context,
                     const std::vector<ObjectId>& roots, const gp_Vec& d, JoinFollow& report) {
  const gp_Vec flat(d.X(), d.Y(), 0);
  if (flat.Magnitude() < tolerance::kLinear) return;
  std::set<ObjectId> moved;
  for (const ObjectId& rootId : roots)
    for (const ObjectId& id : document.subtree(rootId)) moved.insert(id);
  const std::vector<WallBand> walls = allWallBands(document);
  std::map<std::size_t, gp_Vec> displaced, along;
  std::map<std::size_t, std::array<bool, 2>> movedEnds;
  std::set<std::size_t> primary;
  for (std::size_t i = 0; i < walls.size(); ++i) {
    if (!moved.count(walls[i].object->id)) continue;
    primary.insert(i);
    displaced[i] = flat;
    along[i] = gp_Vec(walls[i].dir) * flat.Dot(gp_Vec(walls[i].dir));
    movedEnds[i] = {true, true};
  }
  if (primary.empty()) return;
  const auto ends = wallEnds(walls);
  carryCorners(document, changes, walls, ends, along, movedEnds, displaced, primary, report);
  settleWallJoins(document, changes, context, walls, ends, wallsMoved(displaced), primary, {}, moved, report);
}

// Walls under `roots` turned in plan by `turn` (about an upright axis; docs/lanes/corners.md):
// the ends on their faces, and their own ends on other walls' faces, go to where the lines meet
// now. A corner turned until the walls run alongside each other is let go.
void followWallTurn(const Document& document, ChangeSet& changes, const RegenContext& context,
                    const std::vector<ObjectId>& roots, const gp_Trsf& turn, JoinFollow& report) {
  std::set<ObjectId> moved;
  for (const ObjectId& rootId : roots)
    for (const ObjectId& id : document.subtree(rootId)) moved.insert(id);
  const std::vector<WallBand> walls = allWallBands(document);
  WallsAfter after;
  std::set<std::size_t> primary;
  for (std::size_t i = 0; i < walls.size(); ++i) {
    if (!moved.count(walls[i].object->id)) continue;
    primary.insert(i);
    after[i].motion = turn;
  }
  if (primary.empty()) return;
  settleWallJoins(document, changes, context, walls, wallEnds(walls), after, primary, {}, moved, report);
}

// A wall changed by its own sizes (`changed`: the wall as it will be, made by the caller and
// among `changes`; in the document it is still as it was). Read from the two:
//  - an end moved along its line (longer, shorter, at either end): the walls at that corner are
//    carried, and what is joined to them follows (docs/102);
//  - its band (thicker, thinner, its line across it): the ends on its faces go to where the
//    faces are now, and floors drawn to a face go with that face (docs/lanes/corners.md).
void followWallChange(const Document& document, ChangeSet& changes, const RegenContext& context, const Object& changed,
                      JoinFollow& report) {
  const std::vector<WallBand> walls = allWallBands(document);
  std::optional<std::size_t> index;
  for (std::size_t i = 0; i < walls.size(); ++i)
    if (walls[i].object->id == changed.id) index = i;
  const auto now = wallBand(document, changed);
  if (!index || !now) return;
  const WallBand& was = walls[*index];
  if (!now->dir.IsEqual(was.dir, 1e-9)) return;  // not the same line any more
  const gp_Vec gone(was.start, now->start);
  const double across = gone.Dot(gp_Vec(was.left));
  const double moved[2] = {gone.Dot(gp_Vec(was.dir)), gone.Dot(gp_Vec(was.dir)) + now->length - was.length};
  const bool banded = std::abs(now->right - was.right) >= tolerance::kLinear || std::abs(now->leftExt - was.leftExt) >= tolerance::kLinear;
  const bool shifted = std::abs(across) >= tolerance::kLinear;
  if (std::abs(moved[0]) < tolerance::kLinear && std::abs(moved[1]) < tolerance::kLinear && !banded && !shifted) return;
  const auto ends = wallEnds(walls);
  std::map<std::size_t, gp_Vec> displaced;
  for (int end = 0; end < 2; ++end) {
    if (std::abs(moved[end]) < tolerance::kLinear) continue;
    const std::map<std::size_t, gp_Vec> along = {{*index, gp_Vec(was.dir) * moved[end]}};
    const std::map<std::size_t, std::array<bool, 2>> movedEnds = {{*index, {end == 0, end == 1}}};
    carryCorners(document, changes, walls, ends, along, movedEnds, displaced, {}, report);
  }
  WallsAfter after = wallsMoved(displaced);
  if (banded || shifted) {
    WallAfter& own = after[*index];
    own.motion.SetTranslation(gp_Vec(was.left) * across);
    own.band = std::make_pair(now->right, now->leftExt);
  }
  if (std::abs(moved[0]) >= tolerance::kLinear || std::abs(moved[1]) >= tolerance::kLinear)
    after[*index].ends = std::make_pair(moved[0], was.length + moved[1]);
  settleWallJoins(document, changes, context, walls, ends, after, {}, {*index}, {changed.id}, report);
}

// Lane modeler-c (roadmap C2-2: "walls that come to lie across each other by a move"). A wall
// drawn across a standing wall is two walls (docs/lanes/corners.md); so is a wall moved or turned
// across one: the moved wall is parted at the standing wall's faces, the standing wall stays as
// it is. Its openings go with the part they are in; with an opening where the walls cross, the
// wall is left whole and named in `report.unsplit`.
void splitWallsAcross(const Document& document, ChangeSet& changes, const RegenContext& context,
                      const std::vector<ObjectId>& roots, const std::function<std::string()>& newName, JoinFollow& report) {
  std::set<ObjectId> moved;
  for (const ObjectId& rootId : roots)
    for (const ObjectId& id : document.subtree(rootId)) moved.insert(id);
  // The walls that stand still, as they are after the edit (joined ones may have followed).
  std::vector<WallBand> standing;
  for (const Object& stored : document.objects()) {
    if (moved.count(stored.id) || changes.erased(stored.id)) continue;
    const Object* now = changes.pending(stored.id);
    if (const auto band = wallBand(document, now ? *now : stored)) standing.push_back(*band);
  }
  if (standing.empty()) return;
  for (const ObjectId& id : roots) {
    const Object* pending = changes.pending(id);
    if (!pending || attributeOf(*pending, "kind") != "wall" || pending->locked) continue;
    Object whole = *pending;
    const auto band = wallBand(document, whole);
    if (!band) continue;
    const double thickness = band->right + band->leftExt;
    struct Hit {
      double at, in, out;
    };
    std::vector<Hit> hits;
    for (const WallBand& w : standing) {
      if (apartInHeight(w, *band)) continue;
      const double sine = std::abs(gp_Vec(band->dir).Crossed(gp_Vec(w.dir)).Z());
      if (sine < 0.25) continue;
      const auto m = meet(band->start, band->dir, w.start, w.dir);
      const auto f0 = meet(band->start, band->dir, w.start.Translated(gp_Vec(w.left) * w.leftExt), w.dir);
      const auto f1 = meet(band->start, band->dir, w.start.Translated(gp_Vec(w.left) * -w.right), w.dir);
      if (!m || !f0 || !f1) continue;
      // (As for a wall drawn across: not where so little is left beyond the crossing that it would be no wall.)
      const double clear = (w.right + w.leftExt) / sine + thickness;
      if (m->first < clear || m->first > band->length - clear || m->second < 1.0 || m->second > w.length - 1.0) continue;
      hits.push_back({m->first, std::min(f0->first, f1->first), std::max(f0->first, f1->first)});
    }
    if (hits.empty()) continue;
    std::sort(hits.begin(), hits.end(), [](const Hit& x, const Hit& y) { return x.at < y.at; });
    std::vector<std::pair<double, double>> parts;
    double from = 0.0;
    for (const Hit& h : hits) {
      if (h.in - from < thickness) continue;  // two walls crossed too close together: the second as it is
      parts.emplace_back(from, h.in);
      from = h.out;
    }
    parts.emplace_back(from, band->length);
    if (parts.size() < 2) continue;
    // Each opening in one part.
    ensureOpeningIds(whole);
    const gp_Trsf world = document.worldTransform(whole);
    std::map<std::string, std::size_t> partOf;
    bool clear = true;
    {
      const std::vector<OpeningRef> refs = rectangularOpenings(whole);
      for (const OpeningExtent& e : openingExtents(whole, world)) {
        const gp_Vec u(gp::DZ().Crossed(e.normal));
        std::optional<std::size_t> in;
        for (std::size_t i = 0; i < parts.size() && !in; ++i) {
          const double a = gp_Vec(band->start.Translated(gp_Vec(band->dir) * parts[i].first).XYZ()).Dot(u);
          const double b = gp_Vec(band->start.Translated(gp_Vec(band->dir) * parts[i].second).XYZ()).Dot(u);
          if (e.u0 >= std::min(a, b) - tolerance::kLinear && e.u1 <= std::max(a, b) + tolerance::kLinear) in = i;
        }
        const auto ref = std::find_if(refs.begin(), refs.end(), [&](const OpeningRef& r) { return r.index == e.index; });
        if (!in || ref == refs.end()) {
          clear = false;
          break;
        }
        partOf[ref->operand->id] = *in;
      }
    }
    std::vector<Object> made;
    for (std::size_t i = 0; i < parts.size() && clear; ++i) {
      Object part = whole;
      // The openings of the other parts taken out (one at a time: removing an operand shifts the others' paths).
      std::vector<std::string> gone;
      for (const auto& [openingId, in] : partOf)
        if (in != i) gone.push_back(openingId);
      for (const std::string& openingId : gone)
        for (const OpeningRef& o : rectangularOpenings(part)) {
          if (o.operand->id != openingId) continue;
          eraseOperand(part.recipe, o.path);
          break;
        }
      if (!gone.empty()) {
        gp_Trsf placement = part.transform;
        collapseSubtracts(part.recipe, placement);
        part.transform = placement;
        for (const char* key : {"opening_fittings", "opening_marks", "opening_performance", "opening_fire", "opening_daylight", "opening_joinery"}) {
          const auto stored = part.attributes.find(key);
          if (stored == part.attributes.end()) continue;
          nlohmann::json all = nlohmann::json::parse(stored->second, nullptr, false);
          if (!all.is_object()) continue;
          for (const std::string& openingId : gone) all.erase(openingId);
          if (all.empty()) part.attributes.erase(key);
          else part.attributes[key] = all.dump();
        }
      }
      part.attributes.erase(kWallGridPin);  // no longer from crossing to crossing
      part.hiddenEdges.clear();
      const auto own = wallBand(document, part);
      Object shaped = part;
      if (!own || !reshapeWallBand(document, *own, parts[i].first, parts[i].second, shaped, context)) {
        clear = false;
        break;
      }
      made.push_back(std::move(shaped));
    }
    if (!clear) {
      report.unsplit.push_back(whole.name);
      continue;
    }
    changes.modify(made.front());
    for (std::size_t i = 1; i < made.size(); ++i) {
      made[i].id = generateObjectId();
      made[i].name = newName();
      if (tWallBatch) deferWall(made[i]);  // lane wallmove: made at the end of the batch, under its own id
      changes.add(made[i]);
      report.splitIds.push_back(made[i].id);
    }
    ++report.split;
  }
}

void wallPinUp(const Document& document, ChangeSet& changes, const RegenContext& context) {
  std::vector<WallBand> walls;
  bool any = false;
  for (const Object& o : document.objects()) any |= o.attributes.count(kWallGridPin) > 0;
  if (!any) return;
  walls = allWallBands(document);
  // A grid's world placement after `changes`.
  std::function<gp_Trsf(const ObjectId&)> after = [&](const ObjectId& id) -> gp_Trsf {
    const Object* p = changes.pending(id);
    const Object* o = p ? p : document.find(id);
    if (!o) return gp_Trsf();
    return o->parent.empty() ? o->transform : after(o->parent) * o->transform;
  };
  std::map<std::size_t, gp_Vec> displaced;
  std::set<std::size_t> pinned;
  std::set<ObjectId> moved;
  for (std::size_t i = 0; i < walls.size(); ++i) {
    const WallBand& w = walls[i];
    const Object& was = *w.object;
    const std::string text = attributeOf(was, kWallGridPin);
    if (text.empty() || was.locked || changes.erased(was.id) || changes.pending(was.id)) continue;
    const nlohmann::json pin = nlohmann::json::parse(text, nullptr, false);
    if (!pin.is_object() || !pin.contains("grid") || !pin.contains("ends") || pin.at("ends").size() != 2) continue;
    const std::string gridId = pin.value("grid", std::string());
    const Object* gridBefore = document.find(gridId);
    const Object* gridAfter = changes.erased(gridId) ? nullptr : changes.pending(gridId);
    if (!gridBefore || !gridAfter) continue;  // the grid is as it was (or gone)
    const GridSpec* specBefore = gridOf(gridBefore);
    const GridSpec* specAfter = gridOf(gridAfter);
    if (!specBefore || !specAfter) continue;
    gp_Vec d[2];
    bool found = true;
    for (int k = 0; k < 2; ++k) {
      const nlohmann::json& e = pin.at("ends")[static_cast<std::size_t>(k)];
      if (!e.is_array() || e.size() < 2 || !e[0].is_string() || !e[1].is_string()) {
        found = false;
        break;
      }
      const auto from = crossingOf(*specBefore, document.worldTransform(*gridBefore), e[0].get<std::string>(), e[1].get<std::string>());
      const auto to = crossingOf(*specAfter, after(gridId), e[0].get<std::string>(), e[1].get<std::string>());
      if (!from || !to) {
        found = false;
        break;
      }
      d[k] = gp_Vec(to->X() - from->X(), to->Y() - from->Y(), 0.0);
    }
    if (!found || (d[0].Magnitude() < tolerance::kLinear && d[1].Magnitude() < tolerance::kLinear)) continue;
    // Across its line both ends go alike (else it would turn: left as it is); along it, each its own way.
    const double across0 = d[0].Dot(gp_Vec(w.left)), across1 = d[1].Dot(gp_Vec(w.left));
    if (std::abs(across0 - across1) > tolerance::kLinear) continue;
    const double s0 = d[0].Dot(gp_Vec(w.dir)), s1 = w.length + d[1].Dot(gp_Vec(w.dir));
    if (s1 - s0 < tolerance::kMinDimension) continue;
    Object object = was;
    if (std::abs(s0) > tolerance::kLinear || std::abs(s1 - w.length) > tolerance::kLinear) {
      Recipe recipe = w.recipe;
      auto& rect = std::get<RectangleProfile>(recipe.base);
      const gp_Pnt p0 = w.start.Translated(gp_Vec(w.dir) * s0), p1 = w.start.Translated(gp_Vec(w.dir) * s1);
      rect.plane.origin = p0.Translated(gp_Vec(w.left) * -w.right).Transformed(w.toWorld.Inverted());
      rect.width = s1 - s0;
      if (w.path.empty()) object.recipe = std::move(recipe);
      else replaceOperand(object.recipe, w.path, 0, std::move(recipe));
      // Its openings stay where they are along it: all must still be in the wall.
      bool inside = true;
      for (const OpeningExtent& e : openingExtents(was, document.worldTransform(was))) {
        const gp_Vec u(gp::DZ().Crossed(e.normal));
        const double a = gp_Vec(p0.XYZ()).Dot(u), b = gp_Vec(p1.XYZ()).Dot(u);
        inside &= e.u0 >= std::min(a, b) - tolerance::kLinear && e.u1 <= std::max(a, b) + tolerance::kLinear;
      }
      if (!inside || !rebuild(object, context)) continue;
    }
    const gp_Vec sideways = gp_Vec(w.left) * across0;
    if (sideways.Magnitude() > tolerance::kLinear) {
      gp_Trsf t;
      t.SetTranslation(sideways);
      object.transform = localDelta(document.parentTransform(was), t) * object.transform;
      displaced[i] = sideways;
    }
    changes.modify(object);
    pinned.insert(i);
    moved.insert(was.id);
  }
  // Walls (and slab corners) joined to a pinned wall that went sideways follow it.
  if (!displaced.empty()) {
    JoinFollow report;
    settleWallJoins(document, changes, context, walls, wallEnds(walls), wallsMoved(displaced), pinned, pinned, moved, report);
  }
}

// --- rooms (docs/90 G-07) ------------------------------------------------------------------
constexpr double kRoomCut = 1100.0;  // a wall bounds rooms on a floor when a plan cut this high meets it
const FloorLevel* levelAtHeight(const std::vector<FloorLevel>& levels, double z);  // below

struct StoreyWalls {
  std::vector<geom::PlanWall> plan;
  std::vector<ObjectId> ids;
  int unreadable = 0;
};

StoreyWalls storeyWalls(const Document& document, double floor) {
  StoreyWalls out;
  const double cut = floor + kRoomCut;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall" || o.shape.IsNull()) continue;
    const auto w = wallBand(document, o);
    if (!w) {
      const Bnd_Box box = document.worldBounds(o);
      if (!box.IsVoid() && box.CornerMin().Z() <= cut && cut < box.CornerMax().Z()) ++out.unreadable;
      continue;
    }
    // Lane sheeteyes2: a low wall just as high as the cut (a 手すり壁 of 1,100 round a stair's hole) is not met by it; by the
    // numbers' last digits it was, and the hall it stands in had no inner area (例題K の室の表が「未評価」になった).
    if (!(w->z0 <= cut && cut < w->z1 - 1.0)) continue;
    const gp_Pnt end = w->start.Translated(gp_Vec(w->dir) * w->length);
    out.plan.push_back({{w->start.X(), w->start.Y()}, {end.X(), end.Y()}, w->right, w->leftExt});
    out.ids.push_back(o.id);
  }
  return out;
}

// The walls of a storey and the regions they enclose, worked out once for every room at that
// height (docs/118: per room it grew with the square of the rooms).
struct StoreyRegions {
  StoreyWalls walls;  // then the room_lines' segments (lane refbuild2), from `lineFrom` on
  geom::RoomRegions regions;
  std::size_t lineFrom = 0;
  std::vector<int> space, spaceSize;  // each region's space (regions with only a line between them are one), and its regions
};
bool isRoomLine(const Object& o) {
  const auto kind = o.attributes.find("kind");
  return kind != o.attributes.end() && kind->second == "room_line" && std::holds_alternative<PolylineCurve>(o.recipe.base);
}

StoreyRegions storeyRegions(const Document& document, double floor) {
  StoreyRegions out;
  out.walls = storeyWalls(document, floor);
  if (out.walls.plan.empty()) return out;
  out.lineFrom = out.walls.plan.size();
  for (const Object& o : document.objects()) {
    if (!isRoomLine(o)) continue;
    const gp_Trsf world = document.worldTransform(o);
    const auto& pts = std::get<PolylineCurve>(o.recipe.base).points;
    for (std::size_t k = 0; k + 1 < pts.size(); ++k) {
      const gp_Pnt a = pts[k].Transformed(world), b = pts[k + 1].Transformed(world);
      if (std::abs(a.Z() - floor) > 1.0 || std::abs(b.Z() - floor) > 1.0) continue;
      out.walls.plan.push_back({{a.X(), a.Y()}, {b.X(), b.Y()}, 0.0, 0.0});
      out.walls.ids.push_back(o.id);
    }
  }
  // A line that parts nothing (its wall was moved or taken away) is as if it were not there: it would else be read as a
  // wall ending in the room.
  for (;;) {
    out.regions = geom::roomRegions(out.walls.plan);
    std::vector<std::size_t> idle;
    for (std::size_t i = out.lineFrom; i < out.walls.plan.size(); ++i) {
      const auto& w = out.walls.plan[i];
      int beside = 0;
      for (const auto& r : out.regions.regions) beside += std::find(r.walls.begin(), r.walls.end(), i) != r.walls.end();
      bool loose = false;
      for (const auto& p : out.regions.looseEnds)
        loose = loose || std::hypot(p.x - w.a.x, p.y - w.a.y) < 1e-6 || std::hypot(p.x - w.b.x, p.y - w.b.y) < 1e-6;
      if (beside < 2 || loose) idle.push_back(i);
    }
    if (idle.empty()) break;
    for (auto it = idle.rbegin(); it != idle.rend(); ++it) {
      out.walls.plan.erase(out.walls.plan.begin() + static_cast<std::ptrdiff_t>(*it));
      out.walls.ids.erase(out.walls.ids.begin() + static_cast<std::ptrdiff_t>(*it));
    }
  }
  const auto& regions = out.regions.regions;
  out.space.resize(regions.size());
  for (std::size_t r = 0; r < regions.size(); ++r) out.space[r] = static_cast<int>(r);
  for (std::size_t i = out.lineFrom; i < out.walls.plan.size(); ++i) {
    int one = -1;
    for (std::size_t r = 0; r < regions.size(); ++r) {
      if (std::find(regions[r].walls.begin(), regions[r].walls.end(), i) == regions[r].walls.end()) continue;
      const int was = out.space[r];
      if (one < 0) one = was;
      else if (was != one)
        for (int& s : out.space)
          if (s == was) s = one;
    }
  }
  out.spaceSize.assign(regions.size(), 0);
  for (const int s : out.space) ++out.spaceSize[static_cast<std::size_t>(s)];
  return out;
}

RoomInfo regionInfo(const Document& document, const gp_Pnt& at, const StoreyRegions& storey);

RoomInfo regionInfo(const Document& document, const gp_Pnt& at) {
  return regionInfo(document, at, storeyRegions(document, at.Z()));
}

RoomInfo regionInfo(const Document& document, const gp_Pnt& at, const StoreyRegions& storey) {
  RoomInfo info;
  info.at = at;
  if (const FloorLevel* level = levelAtHeight(document.settings().levels, at.Z())) info.level = level->id;
  const StoreyWalls& walls = storey.walls;
  info.unreadableWalls = walls.unreadable;
  if (walls.plan.empty()) {
    info.problem = "No walls made by the wall tool stand at this height";
    return info;
  }
  const geom::RoomRegions& regions = storey.regions;
  const auto found = geom::regionAt(regions, {at.X(), at.Y()});
  if (!found) {
    info.problem = "Not enclosed by walls here";
    // The loose wall ends nearest the place: where the outline is likely open.
    std::vector<gp_Pnt> ends;
    for (const geom::PlanPoint& p : regions.looseEnds) ends.emplace_back(p.x, p.y, at.Z());
    std::sort(ends.begin(), ends.end(), [&](const gp_Pnt& a, const gp_Pnt& b) { return a.Distance(at) < b.Distance(at); });
    if (ends.size() > 4) ends.resize(4);
    info.looseEnds = std::move(ends);
    return info;
  }
  const geom::RoomRegion& region = regions.regions[*found];
  info.closed = true;
  info.centreArea = region.centreArea;
  info.innerKnown = region.innerKnown;
  info.innerArea = region.innerArea;
  info.innerPerimeter = region.innerPerimeter;
  for (const geom::PlanPoint& p : region.centre) info.centre.emplace_back(p.x, p.y, at.Z());
  for (const geom::PlanPoint& p : region.inner) info.inner.emplace_back(p.x, p.y, at.Z());
  for (const geom::PlanPoint& p : region.faces) info.faces.emplace_back(p.x, p.y, at.Z());
  for (std::size_t i : region.walls) {
    if (i < storey.lineFrom) {
      info.walls.push_back(walls.ids[i]);
      continue;
    }
    if (std::find(info.lines.begin(), info.lines.end(), walls.ids[i]) == info.lines.end()) info.lines.push_back(walls.ids[i]);
    const auto& w = walls.plan[i];
    info.edges.push_back({i, gp_Pnt((w.a.x + w.b.x) / 2, (w.a.y + w.b.y) / 2, at.Z())});
  }
  info.space = storey.space[*found];
  info.spaceRegions = storey.spaceSize[static_cast<std::size_t>(info.space)];
  return info;
}

bool isRoomMarker(const Object& o) {
  const auto kind = o.attributes.find("kind");
  return kind != o.attributes.end() && kind->second == "room" && std::holds_alternative<TextNote>(o.recipe.base);
}

// --- walls and slabs on levels (docs/90 G-02) ---------------------------------------------
constexpr const char* kBaseLevel = "base_level";
constexpr const char* kTopLevel = "top_level";

std::string attributeText(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

// The level at height z, if any: one named "...FL" first (GL and 1FL may share a height).
const FloorLevel* levelAtHeight(const std::vector<FloorLevel>& levels, double z) {
  const FloorLevel* found = nullptr;
  for (const FloorLevel& l : levels) {
    if (std::abs(l.elevation - z) > 1e-6) continue;
    const bool floor = isFloorLevelName(l.name);  // lane bugfix5: 「1階」 too
    if (!found || floor) found = &l;
    if (floor) break;
  }
  return found;
}

// Moves a wall's foot by `dBase` and its top by `dTop` (world Z; its openings stay at their
// height above the foot), or a slab as a whole by `dTop`. `was` is the object in the document,
// `o` the copy being changed. False (and `o` is not to be used) when a wall would be left
// without height, is no longer the pushed-up rectangle its tool made, or cannot be rebuilt.
bool shiftOnLevels(const Document& document, const Object& was, Object& o, double dBase, double dTop,
                   const RegenContext& context) {
  const bool wall = attributeText(was, "kind") == "wall";
  const double move = wall ? dBase : dTop;
  if (std::abs(move) > 1e-9) {
    gp_Trsf t;
    t.SetTranslation(gp_Vec(0, 0, move).Transformed(document.parentTransform(was).Inverted()));
    o.transform = t * o.transform;
  }
  const double grow = wall ? dTop - dBase : 0.0;
  if (std::abs(grow) < 1e-9) return true;
  const auto band = wallBand(document, was);
  if (!band) return false;
  Recipe recipe = band->recipe;
  auto& push = std::get<ExtrudeOp>(recipe.modifiers.front());
  const double height = std::abs(push.distance) + grow;
  if (height < tolerance::kMinDimension) return false;
  push.distance = std::copysign(height, push.distance);
  if (band->path.empty()) o.recipe = std::move(recipe);
  else replaceOperand(o.recipe, band->path, 0, std::move(recipe));
  return static_cast<bool>(rebuild(o, context));
}

void levelUp(const Document& document, ChangeSet& changes, const RegenContext& context,
             const std::vector<FloorLevel>& before, const std::vector<FloorLevel>& after) {
  auto moved = [&](const std::string& level) {
    if (level.empty()) return 0.0;
    bool had = false, has = false;
    const double from = levelHeight(before, level, had), to = levelHeight(after, level, has);
    return had && has ? to - from : 0.0;  // a level that is gone: what stood on it stays put
  };
  std::vector<ObjectId> ids;
  for (const Object& o : document.objects())
    if ((o.attributes.count(kBaseLevel) || o.attributes.count(kTopLevel)) && !changes.erased(o.id)) ids.push_back(o.id);
  for (const ObjectId& id : ids) {
    const Object* was = document.find(id);
    if (!was || was->locked) continue;
    const std::string base = attributeText(*was, kBaseLevel), top = attributeText(*was, kTopLevel);
    const double dBase = moved(base);
    // A top that is on no level goes with the foot: the wall keeps its height.
    const double dTop = top.empty() ? dBase : moved(top);
    if (std::abs(dBase) < 1e-9 && std::abs(dTop) < 1e-9) continue;
    const Object* pending = changes.pending(id);
    Object o = pending ? *pending : *was;
    if (attributeText(*was, "kind") == "stair") {
      if (shiftStair(document, *was, o, dBase, dTop, context)) changes.modify(o);
      continue;
    }
    if (shiftOnLevels(document, *was, o, dBase, dTop, context)) {
      changes.modify(o);
      continue;
    }
    // The height could not follow (an edited wall, or it would vanish): the foot still does.
    Object rigid = pending ? *pending : *was;
    if (std::abs(dBase) > 1e-9 && shiftOnLevels(document, *was, rigid, dBase, dBase, context)) changes.modify(rigid);
  }
}
}  // namespace

// --- roofs (docs/90 G-08) ------------------------------------------------------------------
namespace {
std::string roofSpecText(const geom::RoofSpec& s) {
  nlohmann::json outline = nlohmann::json::array();
  for (const gp_Pnt& p : s.outline) outline.push_back({p.X(), p.Y()});
  nlohmann::json j{{"kind", s.kind}, {"outline", outline}, {"height", s.height}, {"pitch", s.pitch},
                   {"eave", s.eave}, {"gable_eave", s.gableEave}, {"thickness", s.thickness},
                   {"ridge", s.ridge}, {"fall", {s.fallX, s.fallY}}, {"gable_sides", s.gableSides}};
  // docs/160: sides with a pitch / an overhang of their own (left out when there are none).
  nlohmann::json sides = nlohmann::json::array();
  for (const auto& [side, pitch] : s.sidePitch) {
    nlohmann::json one{{"side", side}, {"pitch", pitch}};
    if (const auto it = s.sideEave.find(side); it != s.sideEave.end()) one["eave"] = it->second;
    sides.push_back(one);
  }
  for (const auto& [side, eave] : s.sideEave)
    if (!s.sidePitch.count(side)) sides.push_back({{"side", side}, {"eave", eave}});
  if (!sides.empty()) j["sides"] = sides;
  if (!s.wallSides.empty()) j["wall_sides"] = s.wallSides;  // docs/161
  if (!s.holes.empty()) {  // C1-1: roof all round an upper storey
    nlohmann::json holes = nlohmann::json::array();
    for (const auto& hole : s.holes) {
      nlohmann::json one = nlohmann::json::array();
      for (const gp_Pnt& p : hole) one.push_back({p.X(), p.Y()});
      holes.push_back(one);
    }
    j["holes"] = holes;
  }
  return j.dump();
}

std::optional<geom::RoofSpec> roofSpecFrom(const std::string& text) {
  try {
    const nlohmann::json j = nlohmann::json::parse(text);
    geom::RoofSpec s;
    s.kind = j.at("kind").get<std::string>();
    for (const auto& p : j.at("outline")) s.outline.emplace_back(p.at(0).get<double>(), p.at(1).get<double>(), 0.0);
    s.height = j.at("height").get<double>();
    s.pitch = j.at("pitch").get<double>();
    s.eave = j.at("eave").get<double>();
    s.gableEave = j.at("gable_eave").get<double>();
    s.thickness = j.at("thickness").get<double>();
    s.ridge = j.at("ridge").get<std::string>();
    s.fallX = j.at("fall").at(0).get<double>();
    s.fallY = j.at("fall").at(1).get<double>();
    s.gableSides = j.value("gable_sides", std::vector<int>{});  // roofs made before docs/138: chosen
    s.wallSides = j.value("wall_sides", std::vector<int>{});
    if (j.contains("holes"))
      for (const auto& one : j.at("holes")) {
        std::vector<gp_Pnt> hole;
        for (const auto& p : one) hole.emplace_back(p.at(0).get<double>(), p.at(1).get<double>(), 0.0);
        s.holes.push_back(std::move(hole));
      }
    if (j.contains("sides"))
      for (const auto& one : j.at("sides")) {
        const int side = one.at("side").get<int>();
        if (one.contains("pitch")) s.sidePitch[side] = one.at("pitch").get<double>();
        if (one.contains("eave")) s.sideEave[side] = one.at("eave").get<double>();
      }
    return s;
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

// The stored roof (in the object's own coordinates) and where the object stands, or why it is
// no longer a roof whose sizes can be read. `o` may be a changed copy not in the document yet.
Result<std::pair<geom::RoofSpec, gp_Trsf>> storedRoofOf(const Document& document, const Object* o) {
  using R = Result<std::pair<geom::RoofSpec, gp_Trsf>>;
  if (!o) return R::failure("Object not found");
  const auto kind = o->attributes.find("kind");
  const auto text = o->attributes.find("roof_spec");
  if (kind == o->attributes.end() || kind->second != "roof" || text == o->attributes.end())
    return R::failure("'" + o->name + "' is not a roof made by the roof tool");
  if (!std::holds_alternative<ImportedShape>(o->recipe.base) || !o->recipe.modifiers.empty())
    return R::failure("'" + o->name + "' was reshaped by hand: its roof sizes can no longer be read or changed");
  const auto spec = roofSpecFrom(text->second);
  if (!spec) return R::failure("'" + o->name + "': its roof sizes cannot be read");
  const gp_Trsf world = document.worldTransform(*o);
  if (std::abs(world.ScaleFactor() - 1.0) > 1e-9 || gp_Vec(0, 0, 1).Transformed(world).Z() < 1.0 - 1e-9)
    return R::failure("'" + o->name + "' was tilted or scaled: its roof sizes can no longer be read or changed");
  return std::make_pair(*spec, world);
}

Result<std::pair<geom::RoofSpec, gp_Trsf>> storedRoof(const Document& document, const ObjectId& id) {
  return storedRoofOf(document, document.find(id));
}

std::vector<Modeler::InsulationArea> insulationAreasOf(const Document& document, double z) {  // docs/221: Modeler::insulationAreas
  std::vector<Modeler::InsulationArea> out;
  // This storey's level (the highest at or below z) and the next two up.
  std::vector<double> levels;
  for (const FloorLevel& l : document.settings().levels) levels.push_back(l.elevation);
  std::sort(levels.begin(), levels.end());
  levels.erase(std::unique(levels.begin(), levels.end(), [](double a, double b) { return std::abs(a - b) < 1e-6; }), levels.end());
  std::optional<double> here, above;
  for (const double e : levels) {
    if (e <= z + 1e-6) here = e;
    else if (!above) above = e;
  }
  constexpr double kNear = 600.0;  // a floor's top this near a level stands on it
  for (const Object& o : document.objects()) {
    if (!document.isVisible(o.id) || o.shape.IsNull()) continue;
    const std::string kind = attributeOf(o, "kind");
    if (kind != "slab" && kind != "roof" && kind != "ceiling") continue;  // docs/236: ceilings too
    const std::string text = Modeler::insulationText(o);
    if (text.empty()) continue;
    Modeler::InsulationArea area{o.id, "", text, TopoDS_Shape(), TopoDS_Shape()};
    if (kind == "ceiling") {
      // docs/236: a ceiling with insulation (天井断熱) on the plan of the storey it is in: above the cut,
      // below the next level up (or anywhere above when there is none). Its range as a slab's.
      const TopoDS_Shape world = document.worldShape(o);
      const Bnd_Box b = geom::exactBounds(world);
      if (b.IsVoid()) continue;
      const double top = b.CornerMax().Z(), bottom = b.CornerMin().Z();
      if (bottom <= z || (above && bottom > *above + kNear)) continue;
      area.part = ceilingInsulationPosition(o) == "beam_top" ? "桁上" : "天井";  // docs/lanes/rooflayers.md (A3-4)
      BRepAlgoAPI_Section cut(world, gp_Pln(gp_Pnt(0, 0, (top + bottom) / 2), gp::DZ()), Standard_False);
      cut.SetNonDestructive(Standard_True);
      cut.Build();
      if (!cut.IsDone() || cut.Shape().IsNull()) continue;
      area.outline = cut.Shape();
      BRepBuilderAPI_MakeFace sheet(gp_Pln(gp_Pnt(0, 0, (top + bottom) / 2), gp::DZ()), b.CornerMin().X() - 1.0,
                                    b.CornerMax().X() + 1.0, b.CornerMin().Y() - 1.0, b.CornerMax().Y() + 1.0);
      if (sheet.IsDone()) {
        KeptArguments<BRepAlgoAPI_Common> inside(world, sheet.Face());
        if (inside.IsDone()) area.region = inside.Shape();
      }
      out.push_back(std::move(area));
      continue;
    }
    if (kind == "slab") {
      // Lane housefix1: without the places of the bathrooms that have no floor framing (no floor insulation there).
      const DrawnOnce once = drawnOnce(document);
      const auto floor = once.floors.find(o.id);
      const TopoDS_Shape world = floor != once.floors.end() ? floor->second.open : document.worldShape(o);
      const Bnd_Box b = geom::exactBounds(world);
      if (b.IsVoid()) continue;
      const double top = b.CornerMax().Z(), bottom = b.CornerMin().Z();
      // docs/222: each floor on its own storey's plan only (as the examples of how insulation is
      // shown for 省エネ: a floor over outside air is marked on the plan of the storey it carries).
      if (here ? std::abs(top - *here) <= kNear && top <= z : top <= z && top >= z - 2000.0) area.part = "床";
      else continue;
      BRepAlgoAPI_Section cut(world, gp_Pln(gp_Pnt(0, 0, (top + bottom) / 2), gp::DZ()), Standard_False);
      cut.SetNonDestructive(Standard_True);
      cut.Build();
      if (!cut.IsDone() || cut.Shape().IsNull()) continue;
      area.outline = cut.Shape();
      // docs/222: the range itself, for the cross drawn over it: the slab where a plane at half its
      // height passes through it.
      BRepBuilderAPI_MakeFace sheet(gp_Pln(gp_Pnt(0, 0, (top + bottom) / 2), gp::DZ()), b.CornerMin().X() - 1.0,
                                    b.CornerMax().X() + 1.0, b.CornerMin().Y() - 1.0, b.CornerMax().Y() + 1.0);
      if (sheet.IsDone()) {
        KeptArguments<BRepAlgoAPI_Common> inside(world, sheet.Face());
        if (inside.IsDone()) area.region = inside.Shape();
      }
    } else {
      const auto roof = storedRoofOf(document, &o);
      if (!roof || roof->first.outline.size() < 3) continue;
      // docs/222: where the roof is seen from above, as in the examples: a lower roof (下屋) under a
      // storey whose walls stand on a level at or above where it bears, on that storey's plan; the
      // roof over the top storey on the plan of the highest storey below it.
      const double bears = gp_Pnt(0, 0, roof->first.height).Transformed(roof->second).Z();
      std::optional<double> seenFrom;  // the level of the storey above it, if a storey stands there
      for (const double e : levels) {
        if (e < bears - kNear) continue;
        bool walls = false;
        for (const Object& w : document.objects()) {
          if (walls || attributeOf(w, "kind") != "wall" || w.shape.IsNull() || !document.isVisible(w.id)) continue;
          const Bnd_Box wb = document.worldBounds(w);
          walls = !wb.IsVoid() && wb.CornerMin().Z() >= e - kNear && wb.CornerMin().Z() <= e + kNear;
        }
        if (walls) {
          seenFrom = e;
          break;
        }
      }
      if (seenFrom ? !(here && std::abs(*here - *seenFrom) < 1e-6) : (bears <= z || (above && bears > *above + kNear))) continue;
      BRepBuilderAPI_MakePolygon polygon;
      for (const gp_Pnt& p : roof->first.outline) polygon.Add(gp_Pnt(p.X(), p.Y(), roof->first.height).Transformed(roof->second));
      polygon.Close();
      if (!polygon.IsDone()) continue;
      area.part = "屋根";
      area.outline = polygon.Wire();
      BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);  // docs/222
      if (face.IsDone()) area.region = face.Face();
    }
    out.push_back(std::move(area));
  }
  return out;
}

geom::RoofSpec roofInFrame(geom::RoofSpec s, const gp_Trsf& t);

// --- mitred wall corners (docs/159) --------------------------------------------------------

// The mitre of wall `w`'s end (0 start, 1 far end) with `o` at their corner, in plan (world):
// `fill` is the wall's band from just inside its body up to the mitre line (the line through the
// points where the walls' faces meet on the inside and on the outside of the corner), `trim`
// what lies beyond that line. Nothing for turns too shallow to be a corner.
struct MitrePieces {
  std::vector<gp_Pnt> fill, trim;
};

std::optional<MitrePieces> mitreAt(const WallBand& w, int end, const WallBand& o, bool shallow = false) {
  // (`shallow`, C2-2: two walls end to end at a slight bend are mitred on the bend's bisector.)
  if (!shallow && std::abs(gp_Vec(w.dir).Crossed(gp_Vec(o.dir)).Z()) < 0.25) return std::nullopt;
  auto face = [](const WallBand& b, int left) { return b.start.Translated(gp_Vec(b.left) * (left ? b.leftExt : -b.right)); };
  gp_Pnt q[2][2];
  gp_XYZ sum(0, 0, 0);
  for (int a = 0; a < 2; ++a) {
    for (int b = 0; b < 2; ++b) {
      const auto m = meet(face(w, a), w.dir, face(o, b), o.dir);
      if (!m) return std::nullopt;
      q[a][b] = face(w, a).Translated(gp_Vec(w.dir) * m->first);
      sum += q[a][b].XYZ();
    }
  }
  const gp_Pnt centre(sum / 4.0);
  // Into each wall's body from the corner.
  const gp_Vec intoW = gp_Vec(w.dir) * (end == 0 ? 1.0 : -1.0);
  // (At a slight bend two of the four points are far off: there, by the nearer end of `o`.)
  const gp_Pnt meeting = shallow ? w.start.Translated(gp_Vec(w.dir) * (end == 0 ? 0.0 : w.length)) : centre;
  const gp_Vec intoO = gp_Vec(o.dir) * (gp_Vec(o.start, meeting).Dot(gp_Vec(o.dir)) < o.length / 2 ? 1.0 : -1.0);
  auto cross = [](const gp_Vec& a, const gp_Vec& b) { return a.X() * b.Y() - a.Y() * b.X(); };
  // The diagonal of the corner's quadrilateral with the two bodies on opposite sides.
  gp_Pnt m0, m1;
  bool found = false;
  for (int k = 0; k < 2 && !found; ++k) {
    m0 = q[0][k];      // on w's right face
    m1 = q[1][1 - k];  // on w's left face
    const gp_Vec d(m0, m1);
    if (d.Magnitude() < 1e-6) return std::nullopt;
    found = cross(d, intoW) * cross(d, intoO) < 0;
  }
  if (!found) return std::nullopt;
  const double p0 = gp_Vec(w.start, m0).Dot(gp_Vec(w.dir)), p1 = gp_Vec(w.start, m1).Dot(gp_Vec(w.dir));
  const double inside = 10.0;  // the fill overlaps the wall's own body by this much
  const double target = end == 1 ? std::min({p0, p1, w.length}) - inside : std::max({p0, p1, 0.0}) + inside;
  if (end == 1 ? target <= 0.0 : target >= w.length) return std::nullopt;  // shorter than its corner
  MitrePieces out;
  out.fill = {m0, m1, m1.Translated(gp_Vec(w.dir) * (target - p1)), m0.Translated(gp_Vec(w.dir) * (target - p0))};
  const gp_Vec along = gp_Vec(m0, m1).Normalized();
  const double thickness = w.right + w.leftExt + o.right + o.leftExt;
  const double at = end == 1 ? w.length : 0.0;
  const double beyond = std::abs(at - p0) + std::abs(at - p1) + 2 * thickness + 500.0;
  const gp_Pnt a = m0.Translated(along * -500.0), b = m1.Translated(along * 500.0);
  out.trim = {a, b, b.Translated(intoW * -beyond), a.Translated(intoW * -beyond)};
  return out;
}

// Lane modeler-c: wall `w`'s end where it is joined end to end with `o`, which doubles back at
// a sharp angle (under about 14.5 degrees between the two). A mitre there would be a spike
// many times the walls' thickness long, so the fold is cut blunt: the two bands run on past the
// point they meet at as far as a line square to the fold's bisector, the walls' outer half
// thickness beyond that point, and are parted along the line through the points where their
// inner and their outer faces meet. `fill`: w's band on to that line; `trims`: what of it lies
// beyond the line, and on o's side of the parting line.
struct FoldPieces {
  std::vector<gp_Pnt> fill;
  std::vector<std::vector<gp_Pnt>> trims;
  gp_Pnt inner, outer, cap;  // (for the note of what was made)
};

std::optional<FoldPieces> foldAt(const WallBand& w, int end, const WallBand& o) {
  auto flat = [](const gp_Vec& v) { return gp_Vec(v.X(), v.Y(), 0.0); };
  const gp_Pnt e = w.start.Translated(gp_Vec(w.dir) * (end == 0 ? 0.0 : w.length));
  const gp_Vec intoW = gp_Vec(w.dir) * (end == 0 ? 1.0 : -1.0);
  const gp_Pnt oFar = o.start.Translated(gp_Vec(o.dir) * o.length);
  const gp_Vec intoO = gp_Vec(o.dir) * (e.Distance(o.start) < e.Distance(oFar) ? 1.0 : -1.0);
  const double turn = intoW.X() * intoO.Y() - intoW.Y() * intoO.X();
  if (std::abs(turn) < 0.02 || intoW.Dot(intoO) <= 0) return std::nullopt;
  // `o` lies to w's left (turn > 0) or right: the faces towards each other are the inner ones.
  const bool oOnLeft = (turn > 0) == (end == 0);                         // in w's own left / right
  const bool wOnLeftOfO = (turn < 0) == (gp_Vec(o.dir).Dot(intoO) > 0);  // in o's
  auto face = [](const WallBand& b, bool left) { return b.start.Translated(gp_Vec(b.left) * (left ? b.leftExt : -b.right)); };
  const auto in = meet(face(w, oOnLeft), w.dir, face(o, wOnLeftOfO), o.dir);
  const auto out = meet(face(w, !oOnLeft), w.dir, face(o, !wOnLeftOfO), o.dir);
  if (!in || !out) return std::nullopt;
  FoldPieces pieces;
  pieces.inner = face(w, oOnLeft).Translated(gp_Vec(w.dir) * in->first);
  pieces.outer = face(w, !oOnLeft).Translated(gp_Vec(w.dir) * out->first);
  const gp_Vec bisector = flat(intoW + intoO).Normalized();
  gp_Vec parting = flat(gp_Vec(pieces.outer, pieces.inner));
  parting = parting.Magnitude() < 1e-6 ? bisector : parting.Normalized();
  if (parting.Dot(bisector) <= 0) return std::nullopt;
  const double outerHalf = std::max(oOnLeft ? w.right : w.leftExt, wOnLeftOfO ? o.right : o.leftExt);
  const double thickness = w.right + w.leftExt + o.right + o.leftExt;
  pieces.cap = e.Translated(bisector * -outerHalf);
  const gp_Vec capAlong(-bisector.Y(), bisector.X(), 0.0);
  // w's band on to the cap line.
  const gp_Vec outwards = -intoW, left(w.left);
  double reach = 0.0;
  for (const double y : {-w.right, w.leftExt}) {
    const auto m = meet(e.Translated(left * y), gp_Dir(outwards), pieces.cap, gp_Dir(capAlong));
    if (!m) return std::nullopt;
    reach = std::max(reach, m->first);
  }
  const double back = std::min(10.0, w.length / 2);
  if (reach > 1e-6) {
    auto at = [&](double y, double x) { return e.Translated(left * y + outwards * x); };
    pieces.fill = {at(-w.right, -back), at(w.leftExt, -back), at(w.leftExt, reach + 1.0), at(-w.right, reach + 1.0)};
  }
  // Beyond the cap line.
  const double wide = thickness + 500.0, deep = reach + thickness + 500.0;
  pieces.trims.push_back({pieces.cap.Translated(capAlong * wide), pieces.cap.Translated(capAlong * -wide),
                          pieces.cap.Translated(capAlong * -wide - bisector * deep), pieces.cap.Translated(capAlong * wide - bisector * deep)});
  // On o's side of the parting line, from beyond the cap to past where the inner faces meet.
  const double side = parting.X() * intoO.Y() - parting.Y() * intoO.X() > 0 ? 1.0 : -1.0;
  const gp_Vec towardsO = gp_Vec(-parting.Y(), parting.X(), 0.0) * side;
  const gp_Pnt a = pieces.outer.Translated(parting * -deep);
  const gp_Pnt b = pieces.inner.Translated(parting * 500.0);
  pieces.trims.push_back({a, b, b.Translated(towardsO * wide), a.Translated(towardsO * wide)});
  return pieces;
}

// A prism over a plan polygon (world) from z0 to z1, in the frame `toLocal` leads to.
TopoDS_Shape planPrism(std::vector<gp_Pnt> polygon, double z0, double z1, const gp_Trsf& toLocal) {
  double area2 = 0.0;
  for (std::size_t i = 0; i < polygon.size(); ++i) {
    const gp_Pnt& p = polygon[i];
    const gp_Pnt& n = polygon[(i + 1) % polygon.size()];
    area2 += p.X() * n.Y() - n.X() * p.Y();
  }
  if (std::abs(area2) < 1e-6 || z1 - z0 < 1e-6) return {};
  if (area2 < 0) std::reverse(polygon.begin(), polygon.end());
  BRepBuilderAPI_MakePolygon wire;
  for (const gp_Pnt& p : polygon) wire.Add(gp_Pnt(p.X(), p.Y(), z0));
  wire.Close();
  if (!wire.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(wire.Wire(), Standard_True);
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, 0, z1 - z0));
  if (!prism.IsDone()) return {};
  return BRepBuilderAPI_Transform(prism.Shape(), toLocal, Standard_True).Shape();
}

// The recipe `depth` operands down the first operands.
const Recipe* firstOperandDown(const Recipe& root, std::size_t depth) {
  const Recipe* r = &root;
  for (std::size_t i = 0; i < depth; ++i) {
    const auto* b = std::get_if<BooleanFeature>(&r->base);
    if (!b || b->operands.empty() || !b->operands.front().recipe) return nullptr;
    r = b->operands.front().recipe.get();
  }
  return r;
}

// Lane sillwall (docs/lanes/sillwall.md): an outer wall's skirt past the 土台 under it, and the 水切り at its foot.
// Attribute sill_skirt: {"drop": mm from the wall's foot down to the sill's underside, "inner": mm from the wall's
// line out to the skirt's inner face (the core's or the sill's outer face, the farther)}. The pieces are fills of the
// wall's rectangle (ids "corner-fill-skirt-n"), so the rectangle stays the wall as drawn.
constexpr const char* kSillSkirt = "sill_skirt";
constexpr const char* kSkirtPiece = "corner-fill-skirt";
constexpr double kDripOut = 20.0, kDripHigh = 30.0;  // the 水切り as drawn (目安: not a product's size)

std::vector<TopoDS_Shape> skirtPieces(const Object& o, const WallBand& band) {
  std::vector<TopoDS_Shape> out;
  const auto it = o.attributes.find(kSillSkirt);
  if (it == o.attributes.end()) return out;
  const nlohmann::json j = nlohmann::json::parse(it->second, nullptr, false);
  if (!j.is_object()) return out;
  const double drop = j.value("drop", 0.0), inner = j.value("inner", 0.0);
  const auto& rect = std::get<RectangleProfile>(band.recipe.base);
  const double length = std::abs(rect.width), thick = std::abs(rect.height);
  if (!(drop > 1) || !(length > 1)) return out;
  // Across the wall's line (to its left +): the outer face, and the skirt's inner face.
  const bool outsideRight = attributeOf(o, "wall_outside") == "right";
  const double side = outsideRight ? -1.0 : 1.0;
  const double face = outsideRight ? -band.lineOffset : thick - band.lineOffset;
  const double innerAt = side * inner;
  if (side * (face - innerAt) < 1) return out;
  // Each end: square at the rectangle's end, or on the mitre line of its corner ("ends": [a0, c0, a1, c1] along /
  // across the line, two points of that line; the corner's trim only reaches 50 below the wall's foot).
  const nlohmann::json ends = j.value("ends", nlohmann::json::array());
  const auto alongAt = [&](int end, double across) {
    const double square = end == 0 ? 0.0 : length;
    if (!ends.is_array() || ends.size() != 2 || !ends[static_cast<std::size_t>(end)].is_array() || ends[static_cast<std::size_t>(end)].size() != 4) return square;
    const auto& e = ends[static_cast<std::size_t>(end)];
    const double a0 = e[0].get<double>(), c0 = e[1].get<double>(), a1 = e[2].get<double>(), c1 = e[3].get<double>();
    if (std::abs(c1 - c0) < 1e-6) return square;
    return a0 + (a1 - a0) * (across - c0) / (c1 - c0);
  };
  const gp_Vec x(rect.plane.xDir), y(rect.plane.yDir()), z(rect.plane.normal);
  const gp_Pnt lineStart = rect.plane.origin.Translated(y * band.lineOffset);  // the wall's line, at its start
  // docs/467 §6: "gaps" [[from, to], ...] along the line, in order: the doors that reach under the wall's foot.
  std::vector<std::pair<std::optional<double>, std::optional<double>>> runs;  // empty: the wall's end
  std::optional<double> from;
  bool open = true;  // a run may start here
  for (const auto& g : j.value("gaps", nlohmann::json::array())) {
    if (!g.is_array() || g.size() != 2) continue;
    const double a = g[0].get<double>(), b = g[1].get<double>();
    if (a > (from ? *from : 0.0) + 1) runs.emplace_back(from, a);
    from = b;
    open = b < length - 1;
  }
  if (open) runs.emplace_back(from, std::nullopt);
  const auto strip = [&](const auto& run, double ca, double cb, double za, double zb) -> TopoDS_Shape {
    const auto at = [&](double along, double across) { return lineStart.Translated(x * along + y * across + z * za); };
    const auto start = [&](double across) { return run.first ? *run.first : alongAt(0, across); };
    const auto end = [&](double across) { return run.second ? *run.second : alongAt(1, across); };
    BRepBuilderAPI_MakePolygon polygon;
    polygon.Add(at(start(ca), ca));
    polygon.Add(at(end(ca), ca));
    polygon.Add(at(end(cb), cb));
    polygon.Add(at(start(cb), cb));
    polygon.Close();
    if (!polygon.IsDone()) return {};
    BRepBuilderAPI_MakeFace made(polygon.Wire(), Standard_True);
    if (!made.IsDone()) return {};
    return BRepPrimAPI_MakePrism(made.Face(), z * (zb - za)).Shape();
  };
  try {
    for (const auto& run : runs) {
      const TopoDS_Shape skirt = strip(run, innerAt, face, -drop, 0.0);
      if (skirt.IsNull()) continue;
      out.push_back(skirt);
      // 水切り: out from the outer face, at the foot of the skirt.
      if (drop > kDripHigh + 1) {
        const TopoDS_Shape drip = strip(run, face, face + side * kDripOut, -drop, -drop + kDripHigh);
        if (!drip.IsNull()) out.push_back(drip);
      }
    }
  } catch (const Standard_Failure&) {
    out.clear();
  }
  return out;
}

// The wall's own rectangle with these corner pieces (given in its frame), or bare without any.
void setCornerPieces(Object& o, const WallBand& band, const std::vector<TopoDS_Shape>& fills,
                     const std::vector<TopoDS_Shape>& trims) {
  // Where the rectangle (with the corner pieces it has now) sits in the chain of cuts.
  // (Either may be missing: a T joint gives a partition a fill only and its wall a trim only.)
  std::size_t depth = band.path.size();
  if (depth > 0) {
    const Recipe* parent = firstOperandDown(o.recipe, depth - 1);
    if (parent && cornerNode(*parent, BooleanKind::Union, kCornerFill)) --depth;
  }
  if (depth > 0) {
    const Recipe* outer = firstOperandDown(o.recipe, depth - 1);
    if (outer && cornerNode(*outer, BooleanKind::Subtract, kCornerTrim)) --depth;
  }
  Recipe node = band.recipe;
  auto piece = [](const TopoDS_Shape& shape, const char* id, std::size_t i) {
    Recipe r;
    r.base = ImportedShape{shape, id};
    return BooleanOperand{std::make_shared<const Recipe>(std::move(r)), gp_Trsf(), "Corner", std::string(id) + "-" + std::to_string(i)};
  };
  const std::vector<TopoDS_Shape> skirt = skirtPieces(o, band);  // lane sillwall
  if (!fills.empty() || !skirt.empty()) {
    BooleanFeature filled;
    filled.kind = BooleanKind::Union;
    filled.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(std::move(node)), gp_Trsf(), o.name, {}});
    for (std::size_t i = 0; i < fills.size(); ++i) filled.operands.push_back(piece(fills[i], kCornerFill, i));
    for (std::size_t i = 0; i < skirt.size(); ++i) filled.operands.push_back(piece(skirt[i], kSkirtPiece, i));
    node = Recipe{};
    node.base = std::move(filled);
  }
  if (!trims.empty()) {
    BooleanFeature trimmed;
    trimmed.kind = BooleanKind::Subtract;
    trimmed.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(std::move(node)), gp_Trsf(), o.name, {}});
    for (std::size_t i = 0; i < trims.size(); ++i) trimmed.operands.push_back(piece(trims[i], kCornerTrim, i));
    node = Recipe{};
    node.base = std::move(trimmed);
  }
  if (depth == 0) o.recipe = std::move(node);
  else replaceOperand(o.recipe, std::vector<std::size_t>(depth, 0), 0, std::move(node));
}

// Lane sillwall: the corner pieces the wall has now (not its skirt), read back from its recipe.
void cornerPiecesNow(const Object& o, const WallBand& band, std::vector<TopoDS_Shape>& fills, std::vector<TopoDS_Shape>& trims) {
  const auto read = [&](const Recipe* node, BooleanKind kind, const char* prefix, std::vector<TopoDS_Shape>& out) {
    if (!node || !cornerNode(*node, kind, prefix)) return false;
    const auto& b = std::get<BooleanFeature>(node->base);
    for (std::size_t i = 1; i < b.operands.size(); ++i) {
      if (b.operands[i].id.rfind(kSkirtPiece, 0) == 0 || !b.operands[i].recipe) continue;
      if (const auto* shape = std::get_if<ImportedShape>(&b.operands[i].recipe->base)) out.push_back(shape->shape);
    }
    return true;
  };
  std::size_t depth = band.path.size();
  if (depth > 0 && read(firstOperandDown(o.recipe, depth - 1), BooleanKind::Union, kCornerFill, fills)) --depth;
  if (depth > 0) read(firstOperandDown(o.recipe, depth - 1), BooleanKind::Subtract, kCornerTrim, trims);
}

// The sill (土台) under a wall's line: {drop, inner} for its skirt, or why not.
struct SillUnder {
  bool found = false;
  double drop = 0.0, inner = 0.0;
  std::string status, text;
};
SillUnder sillUnder(const Document& document, const Object& o, const WallBand& band) {
  SillUnder out;
  const auto type = construction::wallType(attributeOf(o, "wall_type"));
  const nlohmann::json layers = nlohmann::json::parse(attributeOf(o, "wall_layers"), nullptr, false);
  if (!type || !type->exterior || !layers.is_array()) {
    out.status = "not_outer";
    out.text = "外壁の種類（窯業系サイディングなど）の壁ではありません";
    return out;
  }
  // The layers outside the core, and the core's half (the wall's line is the core's middle).
  double outer = 0, core = 0;
  for (const auto& l : layers) {
    if (l.value("role", std::string()) == "core") {
      core = l.value("thickness", 0.0);
      break;
    }
    outer += l.value("thickness", 0.0);
  }
  const bool outsideRight = attributeOf(o, "wall_outside") == "right";
  const gp_Vec along(band.dir), outward = gp_Vec(band.left) * (outsideRight ? -1.0 : 1.0);
  const double base = band.z0;
  std::vector<std::pair<double, double>> covered;
  double under = 1e300, sillOut = 0;
  for (const Object& s : document.objects()) {
    if (attributeOf(s, "kind") != "sill" || s.shape.IsNull()) continue;
    const Bnd_Box box = document.worldBounds(s);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    if (z1 > base + 1 || z1 < base - 400) continue;
    double t0 = 1e300, t1 = -1e300, a0 = 1e300, a1 = -1e300;
    for (const double px : {x0, x1})
      for (const double py : {y0, y1}) {
        const gp_Vec to(band.start, gp_Pnt(px, py, band.start.Z()));
        t0 = std::min(t0, to.Dot(along));
        t1 = std::max(t1, to.Dot(along));
        a0 = std::min(a0, to.Dot(outward));
        a1 = std::max(a1, to.Dot(outward));
      }
    if (a1 - a0 > 400 || std::abs((a0 + a1) / 2) > 60) continue;  // not along this wall's line
    const double from = std::max(t0, 0.0), to = std::min(t1, band.length);
    if (to - from < 1) continue;
    covered.emplace_back(from, to);
    under = std::min(under, z0);
    sillOut = std::max(sillOut, a1);
  }
  std::sort(covered.begin(), covered.end());
  double have = 0, at = 0;
  for (const auto& [from, to] : covered) {
    if (to <= at) continue;
    have += to - std::max(from, at);
    at = to;
  }
  if (covered.empty() || have < band.length * 0.9) {
    out.status = "no_sill";
    out.text = covered.empty() ? "壁の線の下に土台がありません（2 階の壁には要りません。1 階の壁なら、架構を作ってから、もう一度）"
                               : "壁の下の土台が、壁の長さの一部にしかありません";
    return out;
  }
  out.drop = base - under;
  out.inner = std::max(core / 2, sillOut);
  if (out.inner > core / 2 + outer - 1 || out.drop < 1) {
    out.status = "nothing_to_lower";
    out.text = "土台の外面が外壁の外面より外にあるか、壁の下端が土台の下端にあります（下ろす層がありません）";
    return out;
  }
  out.found = true;
  out.status = "fitted";
  char text[200];
  std::snprintf(text, sizeof text, "外壁の外側の層（%.0f mm）を、土台の外側を通して基礎天端まで %.0f mm 下ろし、水切りを付けます", core / 2 + outer - out.inner, out.drop);
  out.text = text;
  return out;
}

// The mitre lines of a wall's two ends, along / across its line ([a0, c0, a1, c1], or null: a square end), with the
// walls as `changes` leaves them (null: as they stand).
nlohmann::json skirtEnds(const Document& document, const ChangeSet* changes, const Object& wall) {
  nlohmann::json out = nlohmann::json::array({nullptr, nullptr});
  if (!wall.attributes.count(kMitre)) return out;
  std::vector<const Object*> objects;
  for (const Object& stored : document.objects()) {
    if (changes && changes->erased(stored.id)) continue;
    const Object* now = stored.id == wall.id ? &wall : changes ? changes->pending(stored.id) : nullptr;
    if (!now) now = &stored;
    if (attributeOf(*now, "kind") == "wall") objects.push_back(now);
  }
  std::vector<WallBand> bands;
  std::optional<std::size_t> own;
  for (const Object* o : objects)
    if (const auto band = wallBand(document, *o)) {
      if (o->id == wall.id) own = bands.size();
      bands.push_back(*band);
    }
  if (!own) return out;
  const auto ends = wallEnds(bands);
  const WallBand& w = bands[*own];
  for (int end = 0; end < 2; ++end) {
    const auto partner = mitrePartner(bands, ends, *own, end);
    if (!partner || !bands[*partner].object->attributes.count(kMitre)) continue;
    const auto pieces = mitreAt(w, end, bands[*partner], ends[*own][static_cast<std::size_t>(end)].atNode);
    if (!pieces) continue;
    nlohmann::json line = nlohmann::json::array();
    for (int k = 0; k < 2; ++k) {
      const gp_Vec to(w.start, pieces->fill[static_cast<std::size_t>(k)]);
      line.push_back(to.Dot(gp_Vec(w.dir)));
      line.push_back(to.Dot(gp_Vec(w.left)));
    }
    out[static_cast<std::size_t>(end)] = line;
  }
  return out;
}

// The wall's skirt made (again) from its attribute and its rectangle as it is now.
bool applyWallSkirt(const Document& document, Object& wall, const RegenContext& context, const ChangeSet* changes = nullptr) {
  if (const auto it = wall.attributes.find(kSillSkirt); it != wall.attributes.end()) {
    nlohmann::json j = nlohmann::json::parse(it->second, nullptr, false);
    if (j.is_object()) {
      j["ends"] = skirtEnds(document, changes, wall);
      j.erase("gaps");
      if (const auto own = wallBand(document, wall)) {
        std::vector<std::pair<double, double>> gaps;
        for (const OpeningExtent& e : openingExtents(wall, document.worldTransform(wall))) {
          if (e.z0 > own->z0 - 1.0) continue;
          const gp_Vec u(gp::DZ().Crossed(e.normal));
          const double at = gp_Vec(own->start.XYZ()).Dot(u), way = gp_Vec(own->dir).Dot(u) < 0 ? -1.0 : 1.0;
          const double a = (e.u0 - at) * way, b = (e.u1 - at) * way;
          gaps.emplace_back(std::min(a, b), std::max(a, b));
        }
        std::sort(gaps.begin(), gaps.end());
        if (!gaps.empty()) j["gaps"] = gaps;
      }
      wall.attributes[kSillSkirt] = j.dump();
    }
  }
  const auto band = wallBand(document, wall);
  if (!band) return false;
  std::vector<TopoDS_Shape> fills, trims;
  cornerPiecesNow(wall, *band, fills, trims);
  setCornerPieces(wall, *band, fills, trims);
  wall.faceMaterials.clear();
  wall.hiddenEdges.clear();
  if (deferWall(wall)) return true;  // lane wallmove
  return wallshapes::rebuildOne(wall, context) && !wall.shape.IsNull();
}

void openSkirtAtDoors(const Document& document, Object& wall, const RegenContext& context) {
  const auto skirt = wall.attributes.find(kSillSkirt);
  if (skirt == wall.attributes.end()) return;
  bool under = skirt->second.find("\"gaps\"") != std::string::npos;
  if (const auto band = wallBand(document, wall))
    for (const OpeningExtent& e : openingExtents(wall, document.worldTransform(wall))) under |= e.z0 < band->z0 - 1.0;
  if (!under) return;
  const auto materials = wall.faceMaterials;
  const auto hidden = wall.hiddenEdges;
  if (applyWallSkirt(document, wall, context)) return;
  wall.faceMaterials = materials;
  wall.hiddenEdges = hidden;
}

// The skirts of the walls changed in `changes` (moved, longer, another build-up): made again; where the sill under
// the wall is found, from it as it is now.
void refitWallSkirts(const Document& document, ChangeSet& changes, const RegenContext& context) {
  std::vector<ObjectId> walls;
  for (const Object& o : document.objects())
    if (o.attributes.count(kSillSkirt) && !changes.erased(o.id) && changes.pending(o.id)) walls.push_back(o.id);
  for (const ObjectId& id : walls) {
    Object wall = *changes.pending(id);
    if (wall.locked || !wall.attributes.count(kSillSkirt)) continue;
    if (const auto band = wallBand(document, wall)) {
      const SillUnder sill = sillUnder(document, wall, *band);
      if (sill.found) wall.attributes[kSillSkirt] = nlohmann::json{{"drop", sill.drop}, {"inner", sill.inner}}.dump();
      else if (sill.status == "not_outer") wall.attributes.erase(kSillSkirt);  // lane fuzz2: an inner wall now
    }
    if (applyWallSkirt(document, wall, context, &changes)) changes.modify(wall);
  }
}

// Walls with mitred corners after the changes in `changes` (moved, longer, thicker, their
// neighbour gone, the flag set or taken off): their corner pieces made again. A corner is
// mitred when exactly two walls meet there and both have the flag. Returns the wall ends mitred.
int refitWallCorners(const Document& document, ChangeSet& changes, const RegenContext& context) {
  probe::Laps laps("refitWallCorners");
  std::vector<const Object*> objects;
  for (const Object& stored : document.objects()) {
    if (changes.erased(stored.id)) continue;
    const Object* now = changes.pending(stored.id);
    if (!now) now = &stored;
    if (attributeOf(*now, "kind") != "wall") continue;
    objects.push_back(now);
  }
  // (Walls without the mark too, lane modeler-c: their ends are cut by the faces they stand
  // against, butt-joined, where they are not square to them.)
  if (objects.size() < 2) return 0;
  std::vector<WallBand> bands;
  for (const Object* o : objects)
    if (const auto band = wallBand(document, *o)) bands.push_back(*band);
  laps("bands");
  const auto ends = wallEnds(bands);
  const auto tees = teeJoins(bands, ends);
  laps("ends and tees");
  auto pushOf = [](const WallBand& b) {
    const double foot = b.start.Z(), push = std::get<ExtrudeOp>(b.recipe.modifiers.front()).distance;
    return std::make_pair(std::min(foot, foot + push), std::max(foot, foot + push));
  };
  struct Plan {
    ObjectId id;
    std::vector<TopoDS_Shape> fills, trims;
    std::string made;
  };
  std::vector<Plan> plans;
  int mitred = 0;
  for (std::size_t k = 0; k < bands.size(); ++k) {
    const WallBand& w = bands[k];
    const bool flagged = w.object->attributes.count(kMitre) > 0;
    Plan plan{w.object->id, {}, {}, {}};
    // The wall's own push: from its foot (its present top may be cut by a roof).
    const double foot = w.start.Z();
    const double push = std::get<ExtrudeOp>(w.recipe.modifiers.front()).distance;
    const double z0 = std::min(foot, foot + push), z1 = std::max(foot, foot + push);
    const gp_Trsf toLocal = w.toWorld.Inverted();
    auto marked = [&](std::size_t i) { return bands[i].object->attributes.count(kMitre) > 0; };
    auto planOf = [](const WallBand& b) { return geom::WallPlanBand{b.start, b.dir, b.left, b.length, b.right, b.leftExt}; };
    // C2-2 (docs/lanes/corners.md): this end against the face of a wall it makes no mitred corner
    // with: a T that is not square, or the corner two other walls make (three walls at one
    // point). It is cut by the faces it meets; walls that came to the same place before it keep
    // their own. Nothing for a square T (as before).
    // Lane modeler-c: with or without the mark (a wall of an older file, or one whose corners
    // are kept butted): the mark chooses between mitred and butted corners, not whether an end
    // fits what it stands against. `plain`: the two make a corner that is not mitred (one of
    // them without the mark): this end is cut along the other wall's face it lies on.
    auto butt = [&](int end, bool plain = false) {
      const WallEnd& we = ends[k][static_cast<std::size_t>(end)];
      if (!we.partner || !we.joined || we.atNode) return;
      const std::size_t h = *we.partner;
      const auto corner = cornerPartners(bands, ends, k, end);
      const bool atCorner = !plain && std::find(corner.begin(), corner.end(), h) != corner.end();
      std::optional<std::size_t> other;
      if (atCorner) {
        other = mitrePartner(bands, ends, h, endNear(bands, k, end, h));
        if (other && *other == k) return;
      }
      std::optional<std::pair<double, double>> keep;
      double keepDepth = 0.0;
      if (!atCorner && !plain && flagged && marked(h))
        if (const auto tee = teeAt(w, end, bands[h])) {
          keep = std::make_pair(tee->core[0], tee->core[1]);
          keepDepth = std::abs(tee->coreAcross - tee->faceAcross);
        }
      const geom::WallPlanBand mine = planOf(w), host = planOf(bands[h]);
      const geom::WallPlanBand with = other ? planOf(bands[*other]) : geom::WallPlanBand{};
      auto pieces = geom::wallButtEnd(mine, end, host, other ? &with : nullptr, keep, keepDepth);
      if (!pieces) return;
      const auto [hz0, hz1] = pushOf(bands[h]);
      const double lo = std::max(z0, hz0), hi = std::min(z1, hz1);
      if (hi - lo < 1.0) return;
      // Walls that came to this place before (drawn earlier): their bands are theirs.
      const gp_Pnt at = w.start.Translated(gp_Vec(w.dir) * (end == 0 ? 0.0 : w.length));
      for (std::size_t j = 0; j < k && atCorner; ++j) {
        if (j == h || (other && j == *other)) continue;
        for (int theirEnd = 0; theirEnd < 2; ++theirEnd) {
          const WallEnd& theirs = ends[j][static_cast<std::size_t>(theirEnd)];
          if (!theirs.partner || !theirs.joined || theirs.atNode || (*theirs.partner != h && !(other && *theirs.partner == *other))) continue;
          const WallBand& b = bands[j];
          const gp_Pnt there = b.start.Translated(gp_Vec(b.dir) * (theirEnd == 0 ? 0.0 : b.length));
          const double around = w.right + w.leftExt + b.right + b.leftExt + bands[h].right + bands[h].leftExt;
          if (there.Distance(at) > 2 * around || mitrePartner(bands, ends, j, theirEnd)) continue;
          const double from = theirEnd == 0 ? -around : 0.0, to = theirEnd == 0 ? b.length : b.length + around;
          auto corner4 = [&](double along, double across) { return b.start.Translated(gp_Vec(b.dir) * along + gp_Vec(b.left) * across); };
          pieces->trims.push_back({corner4(from, -b.right), corner4(to, -b.right), corner4(to, b.leftExt), corner4(from, b.leftExt)});
        }
      }
      const double t0 = lo > z0 + 1e-6 ? lo : lo - 50.0, t1 = hi < z1 - 1e-6 ? hi : hi + 50.0;
      std::string text = "B" + std::to_string(end) + ":";
      auto note = [&](const std::vector<gp_Pnt>& polygon) {
        for (const gp_Pnt& p : polygon) {
          char one[64];
          std::snprintf(one, sizeof one, "%.3f,%.3f,", p.X(), p.Y());
          text += one;
        }
        text += "/";
      };
      std::vector<TopoDS_Shape> fills, trims;
      for (const auto& polygon : pieces->fills) {
        const TopoDS_Shape fill = planPrism(polygon, lo, hi, toLocal);
        if (fill.IsNull()) return;
        fills.push_back(fill);
        note(polygon);
      }
      for (const auto& polygon : pieces->trims) {
        const TopoDS_Shape trim = planPrism(polygon, t0, t1, toLocal);
        if (trim.IsNull()) continue;
        trims.push_back(trim);
        note(polygon);
      }
      char heights[64];
      std::snprintf(heights, sizeof heights, "%.3f,%.3f;", lo, hi);
      plan.fills.insert(plan.fills.end(), fills.begin(), fills.end());
      plan.trims.insert(plan.trims.end(), trims.begin(), trims.end());
      plan.made += text + heights;
    };
    for (int end = 0; end < 2; ++end) {
      const auto partner = mitrePartner(bands, ends, k, end);
      if (!partner) {
        butt(end);
        continue;
      }
      // (A slight bend of one run is cut on its bisector with or without the mark: there is no
      // butted way to close it.)
      const bool atNode = ends[k][static_cast<std::size_t>(end)].atNode;
      if (!atNode && (!flagged || !marked(*partner))) {
        if (ends[k][static_cast<std::size_t>(end)].partner == partner) butt(end, true);
        continue;
      }
      if (ends[k][static_cast<std::size_t>(end)].fold) {
        // A sharp fold: cut blunt (see foldAt()).
        const auto fold = foldAt(w, end, bands[*partner]);
        if (!fold) continue;
        std::vector<TopoDS_Shape> shapes;
        bool made = true;
        for (const auto& polygon : fold->trims) {
          shapes.push_back(planPrism(polygon, z0 - 50.0, z1 + 50.0, toLocal));
          made = made && !shapes.back().IsNull();
        }
        const TopoDS_Shape fill = fold->fill.empty() ? TopoDS_Shape() : planPrism(fold->fill, z0, z1, toLocal);
        if (!made || (!fold->fill.empty() && fill.IsNull())) continue;
        if (!fill.IsNull()) plan.fills.push_back(fill);
        plan.trims.insert(plan.trims.end(), shapes.begin(), shapes.end());
        char text[240];
        std::snprintf(text, sizeof text, "F%d:%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f;", end, fold->inner.X(), fold->inner.Y(), fold->outer.X(),
                      fold->outer.Y(), fold->cap.X(), fold->cap.Y(), z0, z1);
        plan.made += text;
        continue;
      }
      const auto pieces = mitreAt(w, end, bands[*partner], atNode);
      if (!pieces) continue;
      const TopoDS_Shape fill = planPrism(pieces->fill, z0, z1, toLocal);
      const TopoDS_Shape trim = planPrism(pieces->trim, z0 - 50.0, z1 + 50.0, toLocal);
      if (fill.IsNull() || trim.IsNull()) continue;
      plan.fills.push_back(fill);
      plan.trims.push_back(trim);
      char text[200];
      std::snprintf(text, sizeof text, "%d:%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f;", end, pieces->fill[0].X(), pieces->fill[0].Y(),
                    pieces->fill[1].X(), pieces->fill[1].Y(), pieces->fill[2].X(), pieces->fill[2].Y(), z0, z1);
      plan.made += text;
      ++mitred;
    }
    // T joints (docs/177): the partition's core on into the wall, the wall's layers there taken
    // away, both only as high as the two walls stand together.
    for (const Tee& t : tees) {
      if (!flagged || (t.p != k && t.e != k)) continue;
      const auto [pz0, pz1] = pushOf(bands[t.p]);
      const auto [ez0, ez1] = pushOf(bands[t.e]);
      const double lo = std::max(pz0, ez0), hi = std::min(pz1, ez1);
      if (hi - lo < 1.0) continue;
      const bool partition = t.p == k;
      const std::vector<gp_Pnt>& polygon = partition ? t.pieces.fill : t.pieces.trim;
      // The wall's trim reaches past its own foot and top where the partition stands as high.
      const double b0 = partition || lo > ez0 + 1e-6 ? lo : lo - 50.0, b1 = partition || hi < ez1 - 1e-6 ? hi : hi + 50.0;
      const TopoDS_Shape shape = planPrism(polygon, b0, b1, toLocal);
      if (shape.IsNull()) continue;
      (partition ? plan.fills : plan.trims).push_back(shape);
      char text[200];
      std::snprintf(text, sizeof text, "T%c%d:%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f;", partition ? 'p' : 'e', t.end, polygon[0].X(),
                    polygon[0].Y(), polygon[1].X(), polygon[1].Y(), polygon[2].X(), polygon[2].Y(), b0, b1);
      plan.made += text;
    }
    if (plan.made == attributeOf(*w.object, kMitreMade)) continue;  // as it is
    plans.push_back(std::move(plan));
  }
  laps("plans");
  for (const Plan& plan : plans) {
    const Object* now = changes.pending(plan.id);
    Object wall = now ? *now : *document.find(plan.id);
    if (wall.locked) continue;
    const auto band = wallBand(document, wall);
    if (!band) continue;
    setCornerPieces(wall, *band, plan.fills, plan.trims);
    if (plan.made.empty()) wall.attributes.erase(kMitreMade);
    else wall.attributes[kMitreMade] = plan.made;
    wall.hiddenEdges.clear();
    if (!deferWall(wall) && (!wallshapes::rebuildOne(wall, context) || wall.shape.IsNull() || !TopExp_Explorer(wall.shape, TopAbs_SOLID).More()))
      continue;  // (lane wallmove: in a batch, made at its end)
    changes.modify(wall);
  }
  laps("walls made again");
  return mitred;
}

// --- walls up to a roof (docs/97 N-05) -----------------------------------------------------
constexpr const char* kTopRoof = "top_roof";            // on a wall: the roof it stands up to
constexpr const char* kRoofTrim = "roof-trim";          // id of the operand that takes the wall's top away
constexpr const char* kHeightBefore = "roof_trim_height";  // the wall's own height before it was fitted

// The operand that trims the wall, down the chain of cuts: its path and the frame its
// siblings are given in (that frame -> the object's own coordinates).
bool findRoofTrim(const Recipe& recipe, std::vector<std::size_t>& path, gp_Trsf& frame) {
  const auto* cut = std::get_if<BooleanFeature>(&recipe.base);
  if (!cut || cut->kind != BooleanKind::Subtract || cut->operands.empty() || !recipe.modifiers.empty()) return false;
  for (std::size_t i = 1; i < cut->operands.size(); ++i) {
    if (cut->operands[i].id != kRoofTrim) continue;
    path.push_back(i);
    return true;
  }
  const BooleanOperand& base = cut->operands.front();
  if (!base.recipe) return false;
  const gp_Trsf outer = frame;
  path.push_back(0);
  frame = frame * base.placement;
  if (findRoofTrim(*base.recipe, path, frame)) return true;
  path.pop_back();
  frame = outer;
  return false;
}

// What the roof takes from walls under it (world), and its highest point.
struct RoofCut {
  TopoDS_Shape above;
  double top = 0.0;
};

// Every size of a roof, bit by bit.
std::string roofSpecBits(const geom::RoofSpec& s) {
  std::string out;
  const auto number = [&](double v) { out.append(reinterpret_cast<const char*>(&v), sizeof v); };
  const auto count = [&](std::size_t n) { number(static_cast<double>(n)); };
  const auto text = [&](const std::string& t) {
    count(t.size());
    out += t;
  };
  const auto points = [&](const std::vector<gp_Pnt>& ps) {
    count(ps.size());
    for (const gp_Pnt& p : ps) number(p.X()), number(p.Y()), number(p.Z());
  };
  const auto sides = [&](const std::vector<int>& list) {
    count(list.size());
    for (const int side : list) number(side);
  };
  const auto bySide = [&](const std::map<int, double>& map) {
    count(map.size());
    for (const auto& [side, v] : map) number(side), number(v);
  };
  text(s.kind);
  points(s.outline);
  for (const double v : {s.height, s.pitch, s.eave, s.gableEave, s.thickness, s.fallX, s.fallY}) number(v);
  text(s.ridge);
  sides(s.gableSides);
  bySide(s.sidePitch);
  bySide(s.sideEave);
  sides(s.wallSides);
  count(s.holes.size());
  for (const auto& hole : s.holes) points(hole);
  return out;
}

Result<RoofCut> roofCut(const Document& document, const Object* roof) {
  using R = Result<RoofCut>;
  const auto stored = storedRoofOf(document, roof);
  if (!stored) return R::failure(stored.error());
  const geom::RoofSpec world = roofInFrame(stored->first, stored->second);
  // Lane perf6: made of the roof's sizes alone (0.1 s for a hipped one with a lean-to's corner), and asked for again at every
  // step of a wall being moved: the last few kept, by every bit of the sizes. Only read (each wall cuts with a copy of it).
  static std::mutex mutex;
  static std::deque<std::pair<std::string, RoofCut>> kept;
  const std::string key = roofSpecBits(world);
  {
    const std::lock_guard<std::mutex> lock(mutex);
    for (const auto& [sizes, cut] : kept)
      if (sizes == key) return cut;
  }
  const auto shape = geom::makeRoof(world);
  if (!shape) return R::failure(shape.error());
  const auto above = geom::roofSpaceAbove(world, 100000.0);
  if (!above) return R::failure(above.error());
  const RoofCut cut{above.value(), shape->ridgeHeight};
  const std::lock_guard<std::mutex> lock(mutex);
  constexpr std::size_t kMostKept = 16;
  if (kept.size() >= kMostKept) kept.pop_front();
  kept.emplace_back(key, cut);
  return cut;
}

// `o` (a wall, possibly a changed copy) made tall enough and cut to the roof. False when it
// is not a wall its tool made any more, or nothing of it would be left.
bool fitWallToRoof(const Document& document, Object& o, const RoofCut& cut, const RegenContext& context) {
  const auto band = wallBand(document, o);
  if (!band) return false;
  // Tall enough to reach the roof everywhere (its own height is remembered once).
  Recipe recipe = band->recipe;
  auto& push = std::get<ExtrudeOp>(recipe.modifiers.front());
  const double own = std::abs(push.distance);
  if (!o.attributes.count(kHeightBefore)) {
    char text[32];
    std::snprintf(text, sizeof text, "%.9g", own);
    o.attributes[kHeightBefore] = text;
  }
  // The wall's foot: from its own recipe (its present top may already be cut).
  const gp_Pnt foot = std::get<RectangleProfile>(band->recipe.base).plane.origin.Transformed(band->toWorld);
  const double needed = cut.top - foot.Z();
  if (needed > own) push.distance = std::copysign(needed, push.distance);
  if (band->path.empty()) o.recipe = std::move(recipe);
  else replaceOperand(o.recipe, band->path, 0, std::move(recipe));
  // The cut, in the frame its fellow operands are in.
  const gp_Trsf world = document.worldTransform(o);
  std::vector<std::size_t> path;
  gp_Trsf frame;
  const bool has = findRoofTrim(o.recipe, path, frame);
  const gp_Trsf toLocal = (world * frame).Inverted();
  Recipe trim;
  trim.base = ImportedShape{BRepBuilderAPI_Transform(cut.above, toLocal, Standard_True).Shape(), kRoofTrim};
  if (has) {
    writableOperand(o.recipe, path).recipe = std::make_shared<const Recipe>(std::move(trim));
  } else {
    BooleanFeature feature;
    feature.kind = BooleanKind::Subtract;
    feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(o.recipe), gp_Trsf(), o.name, {}});
    feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(std::move(trim)), gp_Trsf(), "Roof", kRoofTrim});
    o.recipe = Recipe{};
    o.recipe.base = std::move(feature);
  }
  o.faceMaterials.clear();
  o.hiddenEdges.clear();
  if (deferWall(o)) return true;  // lane wallmove: made once, at the end of the batch
  if (!wallshapes::rebuildOne(o, context) || o.shape.IsNull()) return false;
  return TopExp_Explorer(o.shape, TopAbs_SOLID).More();
}

// --- roofs joined to each other (C1-1, docs/lanes/roof.md) -----------------------------------
// A roof joined to others names them (attribute roof_joins: their ids). Its shape is then the
// roof its sizes make without what is hidden under those roofs (geom::joinRoofSolids); its sizes
// stay as they are, so it is still a roof (changed, moved, read as before).
constexpr const char* kRoofJoins = "roof_joins";
// Lane modeler-c (C1-1): on a roof cut by the upper storey (and still one roof): its sizes with
// the outline it was drawn with, in its own coordinates. Cut again from it when walls change.
constexpr const char* kRoofCutFrom = "roof_cut_from";
// ...and the sizes of the flashing it had when it was made whole again (no side against a wall
// left, so the flashing went): put back when it is cut again.
constexpr const char* kRoofCutFlashing = "roof_cut_flashing";

std::set<ObjectId> roofJoinIds(const Object& o) {
  std::set<ObjectId> out;
  const auto it = o.attributes.find(kRoofJoins);
  if (it == o.attributes.end()) return out;
  std::string id;
  for (const char c : it->second + ",") {
    if (c != ',') {
      id += c;
      continue;
    }
    if (!id.empty()) out.insert(id);
    id.clear();
  }
  return out;
}

std::string roofJoinText(const std::set<ObjectId>& ids) {
  std::string out;
  for (const ObjectId& id : ids) out += (out.empty() ? "" : ",") + id;
  return out;
}

// The roofs joined to a roof that changed in `changes` (or is in `forced`) are worked out again,
// all the roofs of such a group together; a roof whose partners are all gone stands as its sizes
// make it again. `strict`: the reason when a group cannot be joined, and nothing more is done;
// otherwise the roofs of such a group stand as their sizes make them. `lost`: how many roofs
// lost something to another.
Status rejoinRoofs(const Document& document, ChangeSet& changes, const RegenContext& context, const std::set<ObjectId>& forced = {},
                   bool strict = false, int* lost = nullptr) {
  struct Member {
    Object now;
    bool touched = false;
    std::set<ObjectId> partners;
  };
  std::map<ObjectId, Member> roofs;
  bool any = !forced.empty();
  for (const Object& o : document.objects()) {
    if (changes.erased(o.id)) continue;
    const Object* pending = changes.pending(o.id);
    const Object& now = pending ? *pending : o;
    if (attributeText(now, "kind") != "roof") continue;
    any = any || now.attributes.count(kRoofJoins) > 0;
    roofs.emplace(o.id, Member{now, pending != nullptr || forced.count(o.id) > 0, {}});
  }
  if (!any) return Status::success();
  // Joined both ways, among the roofs that are there.
  for (auto& [id, member] : roofs)
    for (const ObjectId& partner : roofJoinIds(member.now)) {
      const auto other = roofs.find(partner);
      if (partner == id || other == roofs.end()) continue;
      member.partners.insert(partner);
      other->second.partners.insert(id);
    }
  std::set<ObjectId> seen;
  for (const auto& [first, start] : roofs) {
    if (seen.count(first)) continue;
    if (start.partners.empty() && !start.now.attributes.count(kRoofJoins) && !forced.count(first)) continue;
    std::vector<ObjectId> group, open{first};
    seen.insert(first);
    while (!open.empty()) {
      const ObjectId id = open.back();
      open.pop_back();
      group.push_back(id);
      for (const ObjectId& partner : roofs.at(id).partners)
        if (seen.insert(partner).second) open.push_back(partner);
    }
    bool again = false;
    for (const ObjectId& id : group) {
      const Member& member = roofs.at(id);
      again = again || member.touched || roofJoinText(member.partners) != attributeText(member.now, kRoofJoins);
    }
    if (!again) continue;
    // As their sizes make them, in the world.
    std::vector<geom::RoofSpec> specs;
    std::vector<TopoDS_Shape> solids;
    std::vector<gp_Trsf> frames;
    std::string why;
    for (const ObjectId& id : group) {
      const auto stored = storedRoofOf(document, &roofs.at(id).now);
      if (!stored) {
        why = stored.error();
        break;
      }
      const geom::RoofSpec world = roofInFrame(stored->first, stored->second);
      const auto made = geom::makeRoof(world);
      if (!made) {
        why = made.error();
        break;
      }
      specs.push_back(world);
      solids.push_back(made->solid);
      frames.push_back(stored->second);
    }
    if (solids.size() != group.size()) {
      if (strict) return Status::failure(why);
      continue;  // a roof reshaped by hand: the group stays as it is
    }
    auto joined = geom::joinRoofs(specs);
    if (!joined) {
      if (strict) return joined.status();
      joined = geom::RoofJoin{solids, std::vector<bool>(solids.size(), false)};
    }
    for (std::size_t i = 0; i < group.size(); ++i) {
      const Member& member = roofs.at(group[i]);
      if (member.now.locked) continue;
      Object object = member.now;
      object.recipe.base = ImportedShape{BRepBuilderAPI_Transform(joined->roofs[i], frames[i].Inverted(), Standard_True).Shape(), "roof"};
      if (member.partners.empty()) object.attributes.erase(kRoofJoins);
      else object.attributes[kRoofJoins] = roofJoinText(member.partners);
      object.faceMaterials.clear();
      object.hiddenEdges.clear();
      if (const Status built = rebuild(object, context); !built) {
        if (strict) return built;
        continue;
      }
      changes.modify(object);
      if (lost && joined->changed[i]) ++*lost;
    }
  }
  return Status::success();
}

// --- the flashing at a roof's sides against walls (C1-1, docs/lanes/roof.md: 雨押さえ) ----------
// An object of its own (kind roof_flashing) that names its roof (attribute flashing_of) and keeps
// its sizes (flashing_spec: "[rise, width]"); its shape lies on the roof as the roof stands, in the
// roof's own coordinates, placed where the roof is. Made again when the roof changes or moves;
// gone with the roof, or when the roof has no side against a wall any more.
constexpr const char* kFlashingOf = "flashing_of";
constexpr const char* kFlashingSpec = "flashing_spec";
constexpr const char* kFlashingLength = "flashing_length";  // "[all, level]" (mm): along the roof's edge at the walls

// A pair of numbers kept as text ("[a, b]").
std::optional<std::pair<double, double>> numberPair(const std::string& text) {
  try {
    const nlohmann::json j = nlohmann::json::parse(text);
    return std::make_pair(j.at(0).get<double>(), j.at(1).get<double>());
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

geom::RoofFlashingSpec flashingSpecOf(const Object& o) {
  geom::RoofFlashingSpec spec;
  if (const auto pair = numberPair(attributeText(o, kFlashingSpec))) {
    spec.rise = pair->first;
    spec.width = pair->second;
  }
  return spec;
}

// Along the walls, of that level, and in valleys (mm).
std::array<double, 3> flashingLengthOf(const Object& o) {
  std::array<double, 3> out{0.0, 0.0, 0.0};
  try {
    const nlohmann::json j = nlohmann::json::parse(attributeText(o, kFlashingLength));
    for (std::size_t i = 0; i < out.size() && i < j.size(); ++i) out[i] = j.at(i).get<double>();
  } catch (const std::exception&) {
  }
  return out;
}

// `flashing` shaped for `roof` as it is now (its sizes read from `flashing`). `changes`: what
// is being changed in this step (the roofs it is joined to are taken as that leaves them).
// `noRoof`: the reason is that `roof` is not a roof whose sizes can be read (not that it has
// nowhere to flash).
Status shapeFlashing(const Document& document, const ChangeSet* changes, const Object& roof, Object& flashing, const RegenContext& context,
                     bool* noRoof = nullptr) {
  const auto stored = storedRoofOf(document, &roof);
  if (noRoof) *noRoof = !stored;
  if (!stored) return stored.status();
  const geom::RoofFlashingSpec spec = flashingSpecOf(flashing);
  // The roofs it is joined to, in this roof's own coordinates: where it runs into their slopes, valleys.
  std::vector<TopoDS_Shape> partners;
  for (const ObjectId& id : roofJoinIds(roof)) {
    if (changes && changes->erased(id)) continue;
    const Object* pending = changes ? changes->pending(id) : nullptr;
    const Object* other = pending ? pending : document.find(id);
    if (!other || other->shape.IsNull() || attributeText(*other, "kind") != "roof") continue;
    const gp_Trsf toRoof = stored->second.Inverted() * document.worldTransform(*other);
    partners.push_back(BRepBuilderAPI_Transform(other->shape, toRoof, Standard_True).Shape());
  }
  const auto made = geom::makeRoofFlashing(stored->first, std::get<ImportedShape>(roof.recipe.base).shape, spec, partners);
  if (!made) return made.status();
  flashing.parent = roof.parent;
  flashing.transform = roof.transform;
  flashing.recipe = Recipe{};
  flashing.recipe.base = ImportedShape{made->solid, "roof_flashing"};
  flashing.attributes["kind"] = "roof_flashing";
  flashing.attributes[kFlashingOf] = roof.id;
  flashing.attributes[kFlashingSpec] = nlohmann::json::array({spec.rise, spec.width}).dump();
  flashing.attributes[kFlashingLength] = nlohmann::json::array({made->length, made->levelLength, made->valleyLength}).dump();
  flashing.faceMaterials.clear();
  flashing.hiddenEdges.clear();
  return rebuild(flashing, context);
}

// The flashings of roofs that changed in `changes` (and flashings moved or changed themselves)
// are made again; those whose roof is gone, or has no side against a wall any more, go too.
void reflashRoofs(const Document& document, ChangeSet& changes, const RegenContext& context) {
  std::vector<ObjectId> ids;
  for (const Object& o : document.objects())
    if (o.attributes.count(kFlashingOf) && !changes.erased(o.id)) ids.push_back(o.id);
  for (const ObjectId& id : ids) {
    const Object* flashingNow = changes.pending(id);
    const Object& current = flashingNow ? *flashingNow : *document.find(id);
    const auto named = current.attributes.find(kFlashingOf);
    if (named == current.attributes.end()) continue;  // made an ordinary object in this step
    const ObjectId roofId = named->second;
    if (changes.erased(roofId) || !document.find(roofId)) {
      if (!flashingNow && !current.locked) changes.erase(id);
      continue;
    }
    const Object* roofNow = changes.pending(roofId);
    if (!roofNow && !flashingNow) continue;  // neither changed
    if (current.locked) continue;
    Object flashing = current;
    bool noRoof = false;
    if (shapeFlashing(document, &changes, roofNow ? *roofNow : *document.find(roofId), flashing, context, &noRoof)) changes.modify(flashing);
    else if (!noRoof && !flashingNow) changes.erase(id);  // nowhere to flash any more (a roof reshaped by hand: it stays)
  }
}

void refitWallsToRoofsNow(const Document& document, ChangeSet& changes, const RegenContext& context) {
  {
    SBR_PROBE("rejoinRoofs");
    rejoinRoofs(document, changes, context);  // roofs joined to a roof that changed: before the walls under them
  }
  {
    SBR_PROBE("reflashRoofs");
    reflashRoofs(document, changes, context);  // and the flashings on them
  }
  SBR_PROBE("fitWallsToRoof+corners+skirts");
  std::map<ObjectId, std::optional<RoofCut>> cuts;
  std::vector<ObjectId> walls;
  for (const Object& o : document.objects())
    if (o.attributes.count(kTopRoof) && !changes.erased(o.id)) walls.push_back(o.id);
  for (const ObjectId& id : walls) {
    const Object* was = document.find(id);
    const ObjectId roofId = was->attributes.at(kTopRoof);
    const Object* wallNow = changes.pending(id);
    const Object* roofNow = changes.pending(roofId);
    if (!wallNow && !roofNow) continue;  // neither changed
    if (changes.erased(roofId)) continue;  // the roof is gone: the wall keeps its shape
    const Object* roof = roofNow ? roofNow : document.find(roofId);
    if (!roof) continue;
    if (!cuts.count(roofId)) {
      SBR_PROBE("roofCut");
      const auto cut = roofCut(document, roof);
      cuts[roofId] = cut ? std::optional<RoofCut>(cut.value()) : std::nullopt;
    }
    if (!cuts[roofId]) continue;  // a roof reshaped by hand: the walls stay as they are
    Object wall = wallNow ? *wallNow : *was;
    if (wall.locked) continue;
    SBR_PROBE("fitWallToRoof");
    if (fitWallToRoof(document, wall, *cuts[roofId], context)) changes.modify(wall);
  }
  // Mitred corners (docs/159) after the same changes; after the roofs, which set the walls' heights.
  {
    SBR_PROBE("refitWallCorners");
    refitWallCorners(document, changes, context);
  }
  SBR_PROBE("refitWallSkirts");
  refitWallSkirts(document, changes, context);  // lane sillwall: and the skirts past the sills
}

// --- the parts on a roof (docs/lanes/roofparts1.md, RoofParts.h): 軒樋・竪樋・雪止め・トップライト・換気棟 ------------
// After `changes`: the parts of every roof that changed, or one of whose parts did, are made again on the roof as it
// stands now (and the 竪樋 when walls changed), and the roof is cut again for its skylights when they or it changed. The
// parts of a roof that is gone go too.
void refitRoofParts(const Document& document, ChangeSet& changes, const RegenContext& context) {
  const auto partOrCut = [](const Object& o) { return o.attributes.count(kRoofPartOf) > 0 || o.attributes.count(kRoofOpenings) > 0; };
  const auto touchedNow = changes.touched();
  if (touchedNow.empty()) return;
  if (std::none_of(document.objects().begin(), document.objects().end(), partOrCut) &&
      std::none_of(touchedNow.begin(), touchedNow.end(), [&](const Object* o) { return partOrCut(*o); }))
    return;
  SBR_PROBE("refitRoofParts");
  const auto put = [&](const Object& o) {
    if (Object* mine = changes.writable(o.id)) *mine = o;
    else changes.modify(o);
  };
  for (const bool again : {true, false}) {
    // The model as the changes leave it.
    Document after = document;
    {
      ChangeSet copy = changes;
      CommandStack(after).execute(copy.build("Roof Parts"));
    }
    std::set<ObjectId> roofs, moved;
    for (const Object* o : changes.touched()) {
      if (attributeText(*o, "kind") == "roof") roofs.insert(o->id);
      if (!o->attributes.count(kRoofPartOf)) continue;
      roofs.insert(attributeText(*o, kRoofPartOf));
      if (!changes.erased(o->id)) moved.insert(o->id);
    }
    if (changes.touches("wall"))
      for (const Object& o : after.objects())
        if (attributeText(o, "kind") == "downspout" && o.attributes.count(kRoofPartOf)) roofs.insert(attributeText(o, kRoofPartOf));
    for (const Object& o : after.objects()) {
      if (!o.attributes.count(kRoofPartOf) || after.find(attributeText(o, kRoofPartOf))) continue;
      if (!roofs.count(attributeText(o, kRoofPartOf))) continue;
      if (!moved.count(o.id)) {
        if (!o.locked) changes.erase(o.id);  // gone with its roof
        continue;
      }
      Object alone = o;  // (brought here without its roof)
      alone.attributes[kRoofPartLost] = "付いていた屋根が無い";
      put(alone);
    }
    std::map<ObjectId, RoofPartsFit> fits;
    std::set<ObjectId> cuts, joined;
    const auto baseOf = [](const Object* o) {
      const auto* base = o ? std::get_if<ImportedShape>(&o->recipe.base) : nullptr;
      return base ? base->shape : TopoDS_Shape();
    };
    for (const ObjectId& id : roofs) {
      const Object* roof = after.find(id);
      if (!roof) continue;
      const RoofPartsFit& fit = fits.emplace(id, fitRoofParts(after, id, moved)).first->second;
      const std::string has = attributeText(*roof, kRoofOpenings);
      if (roof->locked || (fit.openings.empty() && has.empty()) || !storedRoofOf(after, roof)) continue;
      const bool asItWas = baseOf(roof).IsSame(baseOf(document.find(id)));
      if (asItWas && has == fit.openings) continue;
      cuts.insert(id);
      if (asItWas && roof->attributes.count(kRoofJoins)) joined.insert(id);
    }
    if (again && !joined.empty()) {
      rejoinRoofs(document, changes, context, joined);  // the joined roofs as they are without any opening
      continue;
    }
    for (const auto& [id, fit] : fits) {
      const Object* roof = after.find(id);
      bool cut = true;
      if (cuts.count(id)) {
        Object object = *roof;
        TopoDS_Shape whole = baseOf(roof);
        if (!object.attributes.count(kRoofJoins)) {
          const auto made = geom::makeRoof(storedRoofOf(after, roof)->first);
          if (made) whole = made->solid;
        }
        const TopoDS_Shape shape = fit.cut(whole);
        object.recipe.base = ImportedShape{shape.IsNull() ? whole : shape, "roof"};
        if (fit.openings.empty() || shape.IsNull()) object.attributes.erase(kRoofOpenings);
        else object.attributes[kRoofOpenings] = fit.openings;
        cut = !shape.IsNull();
        if (rebuild(object, context)) put(object);
      }
      const Object* before = document.find(id);
      const bool sameRoof = before && !cuts.count(id) && baseOf(roof).IsSame(baseOf(before));
      for (Object part : fit.parts) {
        if (!cut && attributeText(part, "kind") == "skylight") part.attributes[kRoofPartLost] = "屋根に開口を抜けなかった";
        const Object* now = after.find(part.id);
        if (sameRoof && !now->shape.IsNull() && now->attributes == part.attributes && now->parent == part.parent &&
            sameTrsf(now->transform, part.transform) && attributeText(part, "kind") != "downspout")
          continue;
        if (part.attributes.count(kRoofPartLost) && now->shape.IsNull()) {
          put(part);  // (a new one with no place: refused by who asked)
          continue;
        }
        if (rebuild(part, context)) put(part);
      }
    }
    return;
  }
}

// The walls up to roofs, their corners and skirts after `changes` (above), each wall made once (lane wallmove).
void refitWallsToRoofs(const Document& document, ChangeSet& changes, const RegenContext& context) {
  batchedWalls(changes, context, [&] { refitWallsToRoofsNow(document, changes, context); });
  refitRoofParts(document, changes, context);  // and the parts on the roofs
}

geom::RoofSpec roofInFrame(geom::RoofSpec s, const gp_Trsf& t) {
  for (gp_Pnt& p : s.outline) {
    p.Transform(t);
    p.SetZ(0);
  }
  for (auto& hole : s.holes)
    for (gp_Pnt& p : hole) {
      p.Transform(t);
      p.SetZ(0);
    }
  s.height += t.TranslationPart().Z();
  const gp_Vec fall = gp_Vec(s.fallX, s.fallY, 0).Transformed(t);
  s.fallX = fall.X();
  s.fallY = fall.Y();
  return s;
}
}  // namespace

Result<ObjectId> Modeler::createRoof(const geom::RoofSpec& spec) {
  using R = Result<ObjectId>;
  const auto roof = geom::makeRoof(spec);
  if (!roof) return R::failure(roof.error());
  Object o;
  o.name = uniqueName("屋根");
  o.recipe.base = ImportedShape{roof->solid, "roof"};
  o.attributes["kind"] = "roof";
  o.attributes["roof_spec"] = roofSpecText(spec);
  if (const FloorLevel* level = levelAtHeight(document_.settings().levels, spec.height))
    o.attributes[kTopLevel] = level->id;
  return addObject(std::move(o), "Roof");
}

std::optional<double> Modeler::roofBearingZ(const Document& document, const ObjectId& roof) {
  const auto stored = storedRoof(document, roof);
  if (!stored) return std::nullopt;
  return roofInFrame(stored->first, stored->second).height;
}

Result<RoofInfo> Modeler::roofInfo(const ObjectId& id) const {
  using R = Result<RoofInfo>;
  const auto stored = storedRoof(document_, id);
  if (!stored) return R::failure(stored.error());
  const auto roof = geom::makeRoof(stored->first);
  if (!roof) return R::failure(roof.error());
  RoofInfo info;
  info.spec = roofInFrame(stored->first, stored->second);
  info.planArea = roof->planArea;
  info.slopeArea = roof->slopeArea;
  const double dz = stored->second.TranslationPart().Z();
  info.ridgeHeight = roof->ridgeHeight + dz;
  info.eaveHeight = roof->eaveHeight + dz;
  info.parts = roof->parts;
  info.level = attributeText(*document_.find(id), kTopLevel);
  for (const ObjectId& other : roofJoinIds(*document_.find(id)))
    if (document_.find(other)) info.joins.push_back(other);
  if (!info.joins.empty()) {
    // Joined to other roofs: its areas are of what is left of it (its faces that look up), so
    // that the roofs together are counted once.
    double plan = 0.0, slope = 0.0;
    for (TopExp_Explorer e(document_.find(id)->shape, TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face face = TopoDS::Face(e.Current());
      double u0, u1, v0, v1;
      BRepTools::UVBounds(face, u0, u1, v0, v1);
      BRepGProp_Face props(face);
      gp_Pnt at;
      gp_Vec normal;
      props.Normal((u0 + u1) / 2, (v0 + v1) / 2, at, normal);
      if (normal.Magnitude() < 1e-12 || normal.Z() / normal.Magnitude() <= 1e-6) continue;
      if (roofOpeningSide(*document_.find(id), face)) continue;
      const double area = geom::area(face);
      slope += area;
      plan += area * normal.Z() / normal.Magnitude();
    }
    if (slope > 0.0) {
      // (its skylights' openings are counted, as in a roof that stands alone: docs/lanes/roofparts1.md)
      const auto openings = roofOpeningAreas(*document_.find(id));
      info.planArea = plan + openings.second;
      info.slopeArea = slope + openings.first;
    }
  }
  info.flashing = roofFlashing(id);
  return info;
}

Result<geom::RoofSpec> Modeler::roofSpecIn(const Document& document, const ObjectId& id) {
  const auto stored = storedRoof(document, id);
  if (!stored) return Result<geom::RoofSpec>::failure(stored.error());
  return roofInFrame(stored->first, stored->second);
}

Status Modeler::changeRoof(const ObjectId& id, const geom::RoofSpec& spec) {
  const auto stored = storedRoof(document_, id);
  if (!stored) return stored.status();
  const Object* current = document_.find(id);
  if (current->locked) return Status::failure("The object is locked");
  // Kept in the object's own coordinates: the roof stays where it was moved to.
  const geom::RoofSpec local = roofInFrame(spec, stored->second.Inverted());
  const auto roof = geom::makeRoof(local);
  if (!roof) return roof.status();
  Object object = *current;
  object.recipe.base = ImportedShape{roof->solid, "roof"};
  object.attributes["roof_spec"] = roofSpecText(local);
  object.faceMaterials.clear();
  object.hiddenEdges.clear();
  // Lane modeler-c: a roof cut by the upper storey remembers the outline it was drawn with.
  // Changed by hand: its other sizes go into that too (a pitch typed later holds when it is cut
  // again); with another outline or other sides of their own it is the roof as given from now on.
  if (!followingRoofCuts_ && object.attributes.count(kRoofCutFrom)) {
    auto drawn = roofSpecFrom(object.attributes.at(kRoofCutFrom));
    const geom::RoofSpec& was = stored->first;
    bool same = drawn && was.outline.size() == local.outline.size() && was.wallSides == local.wallSides && was.gableSides == local.gableSides &&
                was.sidePitch == local.sidePitch && was.sideEave == local.sideEave && was.holes.size() == local.holes.size();
    for (std::size_t i = 0; same && i < local.outline.size(); ++i)
      same = std::hypot(was.outline[i].X() - local.outline[i].X(), was.outline[i].Y() - local.outline[i].Y()) < 1e-6;
    if (same) {
      drawn->kind = local.kind;
      drawn->pitch = local.pitch;
      drawn->eave = local.eave;
      drawn->gableEave = local.gableEave;
      drawn->thickness = local.thickness;
      drawn->ridge = local.ridge;
      if (drawn->kind != "shed") drawn->height = local.height;  // (a shed's bearing height is that of its low side as cut)
      object.attributes[kRoofCutFrom] = roofSpecText(*drawn);
    } else {
      object.attributes.erase(kRoofCutFrom);
    }
  }
  // A bearing height typed in: the roof follows the level at that height, or none.
  if (std::abs(spec.height - roofInFrame(stored->first, stored->second).height) > 1e-6) {
    if (const FloorLevel* level = levelAtHeight(document_.settings().levels, spec.height)) object.attributes[kTopLevel] = level->id;
    else object.attributes.erase(kTopLevel);
  }
  if (const Status built = rebuild(object, document_.regenContext()); !built) return built;
  // The walls standing up to it follow, in the same step.
  ChangeSet changes(document_);
  changes.modify(object);
  refitWallsToRoofs(document_, changes, document_.regenContext());
  history_.execute(changes.build("Change Roof"));
  return Status::success();
}

Result<int> Modeler::mitreWallCorners(const std::vector<ObjectId>& walls, bool on) {
  using R = Result<int>;
  std::vector<ObjectId> ids = walls;
  if (ids.empty())
    for (const Object& o : document_.objects())
      if (wallBand(document_, o) && !o.locked) ids.push_back(o.id);
  if (ids.empty()) return R::failure("There are no walls");
  ChangeSet changes(document_);
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return R::failure("Object not found");
    if (!wallBand(document_, *current)) return R::failure("'" + current->name + "' is not a wall as its tool made it");
    if (current->locked) return R::failure("'" + current->name + "' is locked");
    if ((current->attributes.count(kMitre) > 0) == on) continue;
    Object wall = *current;
    if (on) wall.attributes[kMitre] = "1";
    else wall.attributes.erase(kMitre);
    changes.modify(wall);
  }
  const int ends = refitWallCorners(document_, changes, document_.regenContext());
  refitWallSkirts(document_, changes, document_.regenContext());  // lane sillwall: their skirts end on the mitres
  history_.execute(changes.build(on ? "Mitre Wall Corners" : "Square Wall Corners"));
  return ends / 2;
}

// docs/lanes/sillwall.md.
Result<std::vector<Modeler::WallSillFit>> Modeler::fitWallsToSill(const std::vector<ObjectId>& walls) {
  using R = Result<std::vector<WallSillFit>>;
  std::vector<ObjectId> ids = walls;
  const bool all = ids.empty();
  if (all)
    for (const Object& o : document_.objects())
      if (attributeOf(o, "kind") == "wall" && !o.locked) {
        const auto type = construction::wallType(attributeOf(o, "wall_type"));
        if (type && type->exterior) ids.push_back(o.id);
      }
  if (ids.empty()) return R::failure("外壁（外壁の種類の壁）がありません");
  std::vector<WallSillFit> out;
  ChangeSet changes(document_);
  int fitted = 0;
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return R::failure("Object not found");
    WallSillFit fit;
    fit.wall = id;
    fit.name = current->name;
    const auto band = wallBand(document_, *current);
    if (!band) {
      fit.status = "not_a_wall";
      fit.text = "壁の道具で描いた壁ではありません（形を手で変えた壁は下ろせません）";
      out.push_back(fit);
      continue;
    }
    if (current->locked) return R::failure("'" + current->name + "' is locked");
    const SillUnder sill = sillUnder(document_, *current, *band);
    fit.status = sill.status;
    fit.text = sill.text;
    fit.drop = sill.drop;
    if (sill.found) {
      Object wall = *current;
      wall.attributes[kSillSkirt] = nlohmann::json{{"drop", sill.drop}, {"inner", sill.inner}}.dump();
      if (!applyWallSkirt(document_, wall, document_.regenContext()))
        return R::failure("'" + current->name + "' の外壁を土台まで下ろせませんでした（何も変えていません）");
      changes.modify(wall);
      ++fitted;
    }
    out.push_back(fit);
  }
  if (fitted == 0 && !all) {
    std::string why;
    for (const auto& f : out) why += (why.empty() ? "" : "／") + f.name + "：" + f.text;
    return R::failure("土台まで下ろせる外壁がありません（" + why + "）");
  }
  if (fitted > 0) history_.execute(changes.build("Fit Walls To Sill"));
  return out;
}

Status Modeler::releaseWallsFromSill(const std::vector<ObjectId>& walls) {
  std::vector<ObjectId> ids = walls;
  if (ids.empty())
    for (const Object& o : document_.objects())
      if (o.attributes.count(kSillSkirt)) ids.push_back(o.id);
  ChangeSet changes(document_);
  int released = 0;
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (!current->attributes.count(kSillSkirt)) continue;
    if (current->locked) return Status::failure("'" + current->name + "' is locked");
    Object wall = *current;
    wall.attributes.erase(kSillSkirt);
    if (!applyWallSkirt(document_, wall, document_.regenContext()))
      return Status::failure("'" + current->name + "' の裾を外せませんでした（何も変えていません）");
    changes.modify(wall);
    ++released;
  }
  if (released == 0) return Status::failure("土台まで下ろしてある外壁がありません");
  history_.execute(changes.build("Release Walls From Sill"));
  return Status::success();
}

std::optional<double> Modeler::wallFootZ(const Document& document, const Object& wall) {
  const auto band = wallBand(document, wall);
  return band ? std::optional<double>(band->start.Z()) : std::nullopt;
}

std::vector<Modeler::WallSillFit> Modeler::wallSillFits(const Document& document) {
  std::vector<WallSillFit> out;
  for (const Object& o : document.objects()) {
    if (attributeOf(o, "kind") != "wall") continue;
    const auto type = construction::wallType(attributeOf(o, "wall_type"));
    if (!type || !type->exterior) continue;
    WallSillFit fit;
    fit.wall = o.id;
    fit.name = o.name;
    const auto band = wallBand(document, o);
    if (const auto it = o.attributes.find(kSillSkirt); it != o.attributes.end()) {
      const nlohmann::json j = nlohmann::json::parse(it->second, nullptr, false);
      fit.status = "fitted";
      fit.drop = j.is_object() ? j.value("drop", 0.0) : 0.0;
      char text[160];
      std::snprintf(text, sizeof text, "外側の層を基礎天端まで %.0f mm 下ろしてあります（水切りつき）", fit.drop);
      fit.text = text;
    } else if (!band) {
      fit.status = "not_a_wall";
      fit.text = "壁の道具で描いた壁ではありません";
    } else {
      const SillUnder sill = sillUnder(document, o, *band);
      fit.status = sill.found ? "open" : sill.status;
      fit.drop = sill.drop;
      fit.text = sill.found ? "下に土台があります。外壁がまだ土台まで下りていません（土台が外から見えます）" : sill.text;
    }
    out.push_back(fit);
  }
  return out;
}

Status Modeler::fitWallsToRoof(const std::vector<ObjectId>& walls, const ObjectId& roofId) {
  if (walls.empty()) return Status::failure("Choose the walls to fit to the roof");
  const auto cut = roofCut(document_, document_.find(roofId));
  if (!cut) return cut.status();
  ChangeSet changes(document_);
  for (const ObjectId& id : walls) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (current->locked) return Status::failure("'" + current->name + "' is locked");
    Object wall = *current;
    // Lane houses6b (D-8): fitted to another roof before: from its own height again. As tall as that roof made it and cut by
    // this one alone, it stood up through that roof (the wall between a house and its lean-to, up to the ridge).
    if (const auto was = wall.attributes.find(kTopRoof); was != wall.attributes.end() && was->second != roofId)
      if (const auto own = wall.attributes.find(kHeightBefore); own != wall.attributes.end())
        if (const auto band = wallBand(document_, wall)) {
          Recipe recipe = band->recipe;
          auto& push = std::get<ExtrudeOp>(recipe.modifiers.front());
          push.distance = std::copysign(std::strtod(own->second.c_str(), nullptr), push.distance);
          if (std::abs(push.distance) > 1.0) {
            if (band->path.empty()) wall.recipe = std::move(recipe);
            else replaceOperand(wall.recipe, band->path, 0, std::move(recipe));
          }
        }
    wall.attributes[kTopRoof] = roofId;
    wall.attributes.erase(kTopLevel);  // its top is the roof's now
    if (!fitWallToRoof(document_, wall, cut.value(), document_.regenContext()))
      return Status::failure("'" + current->name + "' cannot be fitted to the roof: it is no longer the wall its tool made, "
                             "or all of it is above the roof (nothing was changed)");
    changes.modify(wall);
  }
  refitWallCorners(document_, changes, document_.regenContext());  // lane fuzz2: their corner pieces to the new height, now and not at the next edit
  history_.execute(changes.build("Fit Walls To Roof"));
  return Status::success();
}

// --- stairs (docs/90 G-09, docs/103) --------------------------------------------------------
namespace {
constexpr const char* kStairHeadroom = "opening_headroom";

std::string stairSpecText(const geom::StairSpec& s) {
  nlohmann::json path = nlohmann::json::array();
  for (const gp_Pnt& p : s.path) path.push_back({p.X(), p.Y()});
  return nlohmann::json{{"path", path}, {"base", s.base}, {"rise", s.rise}, {"width", s.width}, {"risers", s.risers},
                        {"riser_limit", s.riserLimit}, {"turns", s.turns}, {"style", s.style}, {"thickness", s.thickness},
                        {"handrail", s.handrail}, {"handrail_height", s.handrailHeight},
                        {"stringer", s.stringer}, {"stringer_thickness", s.stringerThickness},
                        {"stringer_style", s.stringerStyle}, {"riser_boards", s.riserBoards}, {"riser_thickness", s.riserThickness},
                        {"newels", s.newels}, {"newel_size", s.newelSize}, {"nosing", s.nosing},
                        {"shape", s.shape}, {"sweep", s.sweep}}
      .dump();
}

std::optional<geom::StairSpec> stairSpecFrom(const std::string& text) {
  try {
    const nlohmann::json j = nlohmann::json::parse(text);
    geom::StairSpec s;
    for (const auto& p : j.at("path")) s.path.emplace_back(p.at(0).get<double>(), p.at(1).get<double>(), 0.0);
    s.base = j.at("base").get<double>();
    s.rise = j.at("rise").get<double>();
    s.width = j.at("width").get<double>();
    s.risers = j.at("risers").get<int>();
    s.riserLimit = j.at("riser_limit").get<double>();
    s.turns = j.at("turns").get<std::vector<int>>();
    s.style = j.at("style").get<std::string>();
    s.handrail = j.value("handrail", std::string("none"));  // stairs made before docs/116 have none
    s.handrailHeight = j.value("handrail_height", 850.0);
    s.stringer = j.value("stringer", std::string("none"));  // stairs made before docs/128 have none
    s.stringerThickness = j.value("stringer_thickness", 36.0);
    s.stringerStyle = j.value("stringer_style", std::string("side"));  // stairs made before docs/135
    s.riserBoards = j.value("riser_boards", false);
    s.riserThickness = j.value("riser_thickness", 15.0);
    s.newels = j.value("newels", false);
    s.newelSize = j.value("newel_size", 105.0);
    s.nosing = j.value("nosing", 0.0);  // stairs made before docs/137
    s.shape = j.value("shape", std::string("line"));  // before docs/139
    s.sweep = j.value("sweep", 270.0);
    s.thickness = j.at("thickness").get<double>();
    return s;
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

// The stored stair (in the object's own coordinates) and where the object stands, or why its
// sizes can no longer be read. `o` may be a changed copy not in the document yet.
Result<std::pair<geom::StairSpec, gp_Trsf>> storedStairOf(const Document& document, const Object* o) {
  using R = Result<std::pair<geom::StairSpec, gp_Trsf>>;
  if (!o) return R::failure("Object not found");
  const auto kind = o->attributes.find("kind");
  const auto text = o->attributes.find("stair_spec");
  if (kind == o->attributes.end() || kind->second != "stair" || text == o->attributes.end())
    return R::failure("'" + o->name + "' is not a stair made by the stair tool");
  if (!std::holds_alternative<ImportedShape>(o->recipe.base) || !o->recipe.modifiers.empty())
    return R::failure("'" + o->name + "' was reshaped by hand: its stair sizes can no longer be read or changed");
  const auto spec = stairSpecFrom(text->second);
  if (!spec) return R::failure("'" + o->name + "': its stair sizes cannot be read");
  const gp_Trsf world = document.worldTransform(*o);
  if (std::abs(world.ScaleFactor() - 1.0) > 1e-9 || gp_Vec(0, 0, 1).Transformed(world).Z() < 1.0 - 1e-9)
    return R::failure("'" + o->name + "' was tilted or scaled: its stair sizes can no longer be read or changed");
  return std::make_pair(*spec, world);
}

geom::StairSpec stairInFrame(geom::StairSpec s, const gp_Trsf& t) {
  for (gp_Pnt& p : s.path) {
    p.Transform(t);
    p.SetZ(0);
  }
  s.base += t.TranslationPart().Z();
  return s;
}

// World z of a slab's underside and top, from its own outline and push.
bool slabLevels(const Document& document, const Object& slab, double& bottom, double& top) {
  const Recipe* core = slabCore(slab.recipe);
  const auto* outline = core ? std::get_if<PolygonProfile>(&core->base) : nullptr;
  if (!outline || outline->points.empty() || core->modifiers.empty() || !std::holds_alternative<ExtrudeOp>(core->modifiers.front()))
    return false;
  const double z = outline->points.front().Transformed(document.worldTransform(slab)).Z();
  const double push = std::get<ExtrudeOp>(core->modifiers.front()).distance;
  bottom = std::min(z, z + push);
  top = std::max(z, z + push);
  return true;
}

// What opens `slab` for `stair` (both may be changed copies), in the slab's own coordinates;
// none when the stair's sizes cannot be read or it needs nothing of this floor.
std::optional<Recipe> stairHole(const Document& document, const Object& slab, const Object& stair) {
  const auto stored = storedStairOf(document, &stair);
  double bottom = 0, top = 0;
  if (!stored || !slabLevels(document, slab, bottom, top)) return std::nullopt;
  double headroom = 2000.0;
  if (const auto it = stair.attributes.find(kStairHeadroom); it != stair.attributes.end()) headroom = std::atof(it->second.c_str());
  const geom::StairSpec world = stairInFrame(stored->first, stored->second);
  const auto tool = geom::stairOpening(world, bottom, top, headroom);
  if (!tool) return std::nullopt;
  TopoDS_Shape open = tool.value();
  // Lane stairfix1 (例題K): the frame has no beam and no board in its hole over the stair: the slab is open there too, not only
  // over the treads that want it.
  // (The hole is a box along the axes: not for a stair in a house that is turned.)
  bool square = true;
  for (std::size_t i = 1; world.shape == "line" && i < world.path.size(); ++i)
    square = square && std::min(std::abs(world.path[i].X() - world.path[i - 1].X()), std::abs(world.path[i].Y() - world.path[i - 1].Y())) < 1.0;
  if (const Bnd_Box need = geom::exactBounds(open); square && !need.IsVoid()) {
    const gp_Pnt lo = need.CornerMin(), hi = need.CornerMax();
    std::optional<double> second;
    for (const FloorLevel& l : document.settings().levels)
      if (floorLevelStorey(l.name) == 2 && (!second || l.elevation < *second)) second = l.elevation;
    if (second && std::abs(world.base + world.rise - *second) < 300.0)
      if (const auto h = frameHoleOver(document, {lo.X(), lo.Y(), hi.X(), hi.Y()}))
        open = BRepPrimAPI_MakeBox(gp_Pnt((*h)[0], (*h)[1], bottom - 10.0), gp_Pnt((*h)[2], (*h)[3], top + 10.0)).Shape();
  }
  Recipe hole;
  hole.base = ImportedShape{BRepBuilderAPI_Transform(open, document.worldTransform(slab).Inverted(), Standard_True).Shape(),
                            "stair-opening"};
  return hole;
}

// `slab` with its opening for the stair set to `hole`, or taken away. False for a slab that
// is no longer the slab its tool made.
bool setSlabHole(Object& slab, const std::string& id, const char* label, std::optional<Recipe> hole);
bool setStairHole(Object& slab, const ObjectId& stairId, std::optional<Recipe> hole) {
  return setSlabHole(slab, kStairHole + stairId, "Stair", std::move(hole));
}
// The same for any opening of a slab by its id ("stair:<id>", "doma:<id>").
bool setSlabHole(Object& slab, const std::string& id, const char* label, std::optional<Recipe> hole) {
  const Recipe* core = slabCore(slab.recipe);
  if (!core) return false;
  if (core == &slab.recipe) {
    if (!hole) return true;
    BooleanFeature feature;
    feature.kind = BooleanKind::Subtract;
    feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(slab.recipe), gp_Trsf(), slab.name, {}});
    feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(std::move(*hole)), gp_Trsf(), label, id});
    slab.recipe = Recipe{};
    slab.recipe.base = std::move(feature);
  } else {
    auto& cut = std::get<BooleanFeature>(slab.recipe.base);
    const auto it = std::find_if(cut.operands.begin() + 1, cut.operands.end(), [&](const BooleanOperand& op) { return op.id == id; });
    if (hole) {
      if (it != cut.operands.end()) it->recipe = std::make_shared<const Recipe>(std::move(*hole));
      else cut.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(std::move(*hole)), gp_Trsf(), label, id});
    } else if (it != cut.operands.end()) {
      cut.operands.erase(it);
      if (cut.operands.size() == 1) {
        const Recipe own = *cut.operands.front().recipe;
        slab.recipe = own;
      }
    }
  }
  slab.faceMaterials.clear();
  slab.hiddenEdges.clear();
  return true;
}

// Lane stairfix1: is the slab's opening for the stair other than `hole` (as stairHole makes it now)?
bool stairHoleDiffers(const Object& slab, const ObjectId& stairId, const Recipe& hole) {
  const auto* cut = std::get_if<BooleanFeature>(&slab.recipe.base);
  if (!cut) return true;
  for (const BooleanOperand& op : cut->operands) {
    if (op.id != kStairHole + stairId || !op.recipe) continue;
    const auto* was = std::get_if<ImportedShape>(&op.recipe->base);
    const auto* now = std::get_if<ImportedShape>(&hole.base);
    if (!was || !now || was->shape.IsNull() || now->shape.IsNull()) return true;
    const Bnd_Box a = geom::exactBounds(was->shape), b = geom::exactBounds(now->shape);
    return a.IsVoid() || b.IsVoid() || a.CornerMin().Distance(b.CornerMin()) > 0.5 || a.CornerMax().Distance(b.CornerMax()) > 0.5 ||
           std::abs(geom::volume(was->shape) - geom::volume(now->shape)) > 1000.0;
  }
  return true;
}

// The stairs a slab is opened for.
std::vector<ObjectId> stairsOpening(const Object& slab) {
  std::vector<ObjectId> out;
  const auto* cut = std::get_if<BooleanFeature>(&slab.recipe.base);
  if (!cut || !slabCore(slab.recipe)) return out;
  for (std::size_t i = 1; i < cut->operands.size(); ++i)
    if (cut->operands[i].id.rfind(kStairHole, 0) == 0) out.push_back(cut->operands[i].id.substr(std::strlen(kStairHole)));
  return out;
}

// Lane fuzz2: the rooms a slab is opened for (make_earth_floor).
std::vector<ObjectId> earthRoomsOpening(const Object& slab) {
  std::vector<ObjectId> out;
  const auto* cut = std::get_if<BooleanFeature>(&slab.recipe.base);
  if (!cut || !slabCore(slab.recipe)) return out;
  for (std::size_t i = 1; i < cut->operands.size(); ++i)
    if (cut->operands[i].id.rfind(kEarthHole, 0) == 0) out.push_back(cut->operands[i].id.substr(std::strlen(kEarthHole)));
  return out;
}

// Lane doma: does the slab have the opening `id` now?
bool hasSlabHole(const Object& slab, const std::string& id) {
  const auto* cut = std::get_if<BooleanFeature>(&slab.recipe.base);
  if (!cut || !slabCore(slab.recipe)) return false;
  for (std::size_t i = 1; i < cut->operands.size(); ++i)
    if (cut->operands[i].id == id) return true;
  return false;
}

void refitStairOpenings(const Document& document, ChangeSet& changes, const RegenContext& context) {
  std::vector<ObjectId> slabs, steps;
  for (const Object& o : document.objects()) {
    if (changes.erased(o.id)) continue;
    // Lane fuzz2: the 上がり框 go with their room, and the floor opened for its earth floor closes.
    if (attributeText(o, "kind") == "entrance_step" && !o.locked && changes.erased(attributeText(o, "earth_floor_room"))) steps.push_back(o.id);
    if (attributeText(o, "kind") != "slab") continue;
    if (const std::string of = attributeText(o, "lowered_floor_room"); !of.empty() && !o.locked && changes.erased(of)) {
      steps.push_back(o.id);  // lane refbuild3: a lowered floor goes with its room, as the steps
      continue;
    }
    const Object* now = changes.pending(o.id);
    if (!stairsOpening(now ? *now : o).empty() || !earthRoomsOpening(now ? *now : o).empty()) slabs.push_back(o.id);
  }
  for (const ObjectId& id : steps) changes.erase(id);
  for (const ObjectId& id : slabs) {
    const Object* was = document.find(id);
    const Object* pending = changes.pending(id);
    Object slab = pending ? *pending : *was;
    if (slab.locked) continue;
    bool any = false;
    for (const ObjectId& room : earthRoomsOpening(slab))
      if (changes.erased(room)) any |= setSlabHole(slab, kEarthHole + room, "Earth floor", std::nullopt);
    for (const ObjectId& stairId : stairsOpening(slab)) {
      if (changes.erased(stairId)) {
        any |= setStairHole(slab, stairId, std::nullopt);  // the stair is gone: the floor closes
        continue;
      }
      const Object* stairNow = changes.pending(stairId);
      if (!pending && !stairNow) continue;  // neither changed
      const Object* stair = stairNow ? stairNow : document.find(stairId);
      if (!stair || !storedStairOf(document, stair)) continue;  // reshaped by hand: the opening stays
      any |= setStairHole(slab, stairId, stairHole(document, slab, *stair));
    }
    if (any && rebuild(slab, context) && !slab.shape.IsNull()) changes.modify(slab);
  }
}

bool shiftStair(const Document& document, const Object& was, Object& o, double dBase, double dTop,
                const RegenContext& context) {
  if (std::abs(dBase) > 1e-9) {
    gp_Trsf t;
    t.SetTranslation(gp_Vec(0, 0, dBase).Transformed(document.parentTransform(was).Inverted()));
    o.transform = t * o.transform;
  }
  const double grow = dTop - dBase;
  if (std::abs(grow) < 1e-9) return true;
  // A stair reshaped by hand, or one that cannot be built to the new height, only moves.
  const auto stored = storedStairOf(document, &was);
  if (!stored) return true;
  geom::StairSpec local = stored->first;
  local.rise += grow;
  const auto stair = geom::makeStair(local);
  if (!stair) return true;
  o.recipe.base = ImportedShape{stair->solid, "stair"};
  o.attributes["stair_spec"] = stairSpecText(local);
  o.faceMaterials.clear();
  o.hiddenEdges.clear();
  return static_cast<bool>(rebuild(o, context));
}
}  // namespace

std::optional<geom::StairSpec> stairInWorld(const Document& document, const Object& object) {
  const auto stored = storedStairOf(document, &object);
  if (!stored) return std::nullopt;
  return stairInFrame(stored->first, stored->second);
}

Result<ObjectId> Modeler::createStair(const geom::StairSpec& spec) {
  using R = Result<ObjectId>;
  const auto stair = geom::makeStair(spec);
  if (!stair) return R::failure(stair.error());
  Object o;
  o.name = uniqueName("階段");
  o.recipe.base = ImportedShape{stair->solid, "stair"};
  o.attributes["kind"] = "stair";
  o.attributes["stair_spec"] = stairSpecText(spec);
  const auto& levels = document_.settings().levels;
  if (const FloorLevel* level = levelAtHeight(levels, spec.base)) o.attributes[kBaseLevel] = level->id;
  if (const FloorLevel* level = levelAtHeight(levels, spec.base + spec.rise)) o.attributes[kTopLevel] = level->id;
  return addObject(std::move(o), "Stair");
}

Result<StairInfo> Modeler::stairInfo(const ObjectId& id) const {
  using R = Result<StairInfo>;
  const auto stored = storedStairOf(document_, document_.find(id));
  if (!stored) return R::failure(stored.error());
  const auto stair = geom::makeStair(stored->first);
  if (!stair) return R::failure(stair.error());
  StairInfo info;
  info.spec = stairInFrame(stored->first, stored->second);
  info.risers = stair->risers;
  info.riser = stair->riser;
  info.treads = static_cast<int>(stair->treads.size());
  info.goingMin = stair->goingMin;
  info.goingMax = stair->goingMax;
  info.winderGoing = stair->winderGoing;
  info.walkLength = stair->walkLength;
  info.flights = stair->flights;
  info.landings = stair->landings;
  info.winders = stair->winders;
  info.checks = stair->checks;
  const Object& o = *document_.find(id);
  info.baseLevel = attributeText(o, kBaseLevel);
  info.topLevel = attributeText(o, kTopLevel);
  for (const Object& slab : document_.objects()) {
    if (attributeText(slab, "kind") != "slab") continue;
    const auto stairs = stairsOpening(slab);
    if (std::find(stairs.begin(), stairs.end(), id) != stairs.end()) info.openedSlabs.push_back(slab.id);
  }
  return info;
}

Status Modeler::changeStair(const ObjectId& id, const geom::StairSpec& spec) {
  const auto stored = storedStairOf(document_, document_.find(id));
  if (!stored) return stored.status();
  const Object* current = document_.find(id);
  if (current->locked) return Status::failure("The object is locked");
  // Kept in the object's own coordinates: the stair stays where it was moved to.
  const geom::StairSpec local = stairInFrame(spec, stored->second.Inverted());
  const auto stair = geom::makeStair(local);
  if (!stair) return stair.status();
  Object object = *current;
  object.recipe.base = ImportedShape{stair->solid, "stair"};
  object.attributes["stair_spec"] = stairSpecText(local);
  object.faceMaterials.clear();
  object.hiddenEdges.clear();
  // A foot or a top typed in: it follows the level at that height, or none.
  const geom::StairSpec before = stairInFrame(stored->first, stored->second);
  const auto& levels = document_.settings().levels;
  auto follow = [&](const char* key, double was, double now) {
    if (std::abs(was - now) < 1e-6) return;
    if (const FloorLevel* level = levelAtHeight(levels, now)) object.attributes[key] = level->id;
    else object.attributes.erase(key);
  };
  follow(kBaseLevel, before.base, spec.base);
  follow(kTopLevel, before.base + before.rise, spec.base + spec.rise);
  if (const Status built = rebuild(object, document_.regenContext()); !built) return built;
  ChangeSet changes(document_);
  changes.modify(object);
  refitStairOpenings(document_, changes, document_.regenContext());
  history_.execute(changes.build("Change Stair"));
  return Status::success();
}

std::vector<Modeler::StairFloorHole> Modeler::stairFloorHoles(const Document& document, double floorZ) {
  std::vector<StairFloorHole> out;
  for (const Object& o : document.objects()) {
    if (attributeText(o, "kind") != "stair") continue;
    const auto stored = storedStairOf(document, &o);
    if (!stored) continue;
    const geom::StairSpec world = stairInFrame(stored->first, stored->second);
    const double arrives = world.base + world.rise;
    if (std::abs(arrives - floorZ) > 300.0) continue;
    double headroom = 2000.0;
    if (const auto it = o.attributes.find(kStairHeadroom); it != o.attributes.end()) headroom = std::atof(it->second.c_str());
    const auto tool = geom::stairOpening(world, floorZ - 250.0, floorZ, headroom);
    if (!tool) continue;
    Bnd_Box box;
    BRepBndLib::Add(tool.value(), box);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    out.push_back({o.id, o.name, x0, y0, x1, y1, arrives});
  }
  return out;
}

std::vector<Modeler::StairFloorIssue> Modeler::stairFloorIssues(const Document& document) {
  std::vector<StairFloorIssue> out;
  for (const Object& o : document.objects()) {
    if (attributeText(o, "kind") != "stair") continue;
    const auto stored = storedStairOf(document, &o);
    if (!stored) continue;
    const geom::StairSpec world = stairInFrame(stored->first, stored->second);
    const double arrives = world.base + world.rise;
    double headroom = 2000.0;
    if (const auto it = o.attributes.find(kStairHeadroom); it != o.attributes.end()) headroom = std::atof(it->second.c_str());
    const auto tool = geom::stairOpening(world, arrives - 250.0, arrives, headroom);
    if (!tool) continue;
    Bnd_Box toolBox;
    BRepBndLib::Add(tool.value(), toolBox);
    if (toolBox.IsVoid()) continue;
    int closing = 0;
    std::vector<ObjectId> closers;
    for (const Object& p : document.objects()) {
      const std::string kind = attributeText(p, "kind");
      if (kind != "floor_sheathing" && kind != "slab") continue;
      const Bnd_Box pb = document.worldBounds(p);
      if (pb.IsVoid() || pb.IsOut(toolBox)) continue;
      double px0, py0, pz0, px1, py1, pz1;
      pb.Get(px0, py0, pz0, px1, py1, pz1);
      if (pz1 < arrives - 150.0 || pz1 > arrives + 50.0) continue;  // the floor the stair arrives at
      // Lane mcpwalk1: a slab is looked at with the opening open_floor_for_stair cuts in it (from its own underside), not
      // with the 250 mm of a floor made of members: a slab just opened was said to close the stair.
      TopoDS_Shape hole = tool.value();
      double bottom = 0, top = 0;
      if (kind == "slab" && slabLevels(document, p, bottom, top) && bottom < arrives) {
        if (const auto own = geom::stairOpening(world, bottom, arrives, headroom)) hole = own.value();
      }
      try {
        KeptArguments<BRepAlgoAPI_Common> common(document.worldShape(p), hole);
        if (!common.IsDone()) continue;
        if (geom::volume(common.Shape()) > 20000.0) {  // 20 cm3
          ++closing;
          closers.push_back(p.id);
        }
      } catch (const Standard_Failure&) {
      }
    }
    if (closing > 0) out.push_back({o.id, o.name, closing, std::move(closers)});
  }
  return out;
}

Result<std::vector<ObjectId>> Modeler::openFloorForStair(const ObjectId& stairId, const std::vector<ObjectId>& slabs,
                                                         double headroom) {
  using R = Result<std::vector<ObjectId>>;
  const auto stored = storedStairOf(document_, document_.find(stairId));
  if (!stored) return R::failure(stored.error());
  if (!(headroom >= 0.0) || !std::isfinite(headroom)) return R::failure("The headroom is 0 or more");
  Object stair = *document_.find(stairId);
  char text[32];
  std::snprintf(text, sizeof text, "%.9g", headroom);
  stair.attributes[kStairHeadroom] = text;
  const geom::StairSpec world = stairInFrame(stored->first, stored->second);
  const double arrives = world.base + world.rise;
  std::vector<ObjectId> candidates = slabs;
  if (slabs.empty()) {
    for (const Object& o : document_.objects()) {
      double bottom = 0, top = 0;
      if (attributeText(o, "kind") != "slab" || o.locked || !slabLevels(document_, o, bottom, top)) continue;
      if (arrives > bottom + 1.0 && arrives < top + 1.0) candidates.push_back(o.id);
    }
  }
  ChangeSet changes(document_);
  changes.modify(stair);
  std::vector<ObjectId> opened;
  for (const ObjectId& id : candidates) {
    const Object* current = document_.find(id);
    if (!current) return R::failure("Object not found");
    const bool named = !slabs.empty();
    if (attributeText(*current, "kind") != "slab" || !slabCore(current->recipe)) {
      if (named) return R::failure("'" + current->name + "' is not a floor made by the slab tool (nothing was changed)");
      continue;
    }
    if (current->locked) {
      if (named) return R::failure("'" + current->name + "' is locked");
      continue;
    }
    const auto already = stairsOpening(*current);
    const bool had = std::find(already.begin(), already.end(), stairId) != already.end();
    if (had && attributeText(*document_.find(stairId), kStairHeadroom) == text) {
      const auto now = stairHole(document_, *current, stair);
      if (!now || !stairHoleDiffers(*current, stairId, *now)) {
        opened.push_back(id);  // open already, for this headroom (lane stairfix1: and as the frame's hole is)
        continue;
      }
    }
    // Lane fuzz2: compared with the floor without this stair's opening (a smaller headroom makes the opening smaller).
    Object closed = *current;
    if (had && (!setStairHole(closed, stairId, std::nullopt) || !rebuild(closed, document_.regenContext()) || closed.shape.IsNull()))
      return R::failure("'" + current->name + "' could not be opened again (nothing was changed)");
    Object slab = *current;
    auto hole = stairHole(document_, slab, stair);
    const double before = geom::volume(closed.shape);
    if (!hole || !setStairHole(slab, stairId, std::move(hole)) || !rebuild(slab, document_.regenContext()) || slab.shape.IsNull() ||
        geom::volume(slab.shape) > before - 1.0) {
      if (named) return R::failure("'" + current->name + "' does not lie over the stair where it needs headroom (nothing was changed)");
      if (had) changes.modify(closed);  // no opening is needed here any more
      continue;
    }
    changes.modify(slab);
    opened.push_back(id);
  }
  if (opened.empty()) return R::failure("No floor made by the slab tool lies over the top of this stair");
  history_.execute(changes.build("Open Floor For Stair"));
  return opened;
}

// Lane doma (docs/428 P0'): the floors made by the slab tool whose top is at `floorZ` (within 200 mm under it) are opened
// over `outline` (world, plan) for the earth floor of `room`; an empty outline closes them. The slabs opened (closed).
Result<std::vector<ObjectId>> Modeler::setEarthFloorOpenings(const ObjectId& room, const std::vector<gp_Pnt>& outline, double floorZ) {
  using R = Result<std::vector<ObjectId>>;
  const std::string id = kEarthHole + room;
  TopoDS_Shape tool;
  if (outline.size() >= 3) {
    BRepBuilderAPI_MakePolygon polygon;
    for (const gp_Pnt& p : outline) polygon.Add(gp_Pnt(p.X(), p.Y(), floorZ - 1000.0));
    polygon.Close();
    if (!polygon.IsDone()) return R::failure("The earth floor's outline is not a polygon");
    BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
    if (!face.IsDone()) return R::failure("The earth floor's outline is not a flat polygon");
    BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, 0, 2000.0));
    if (!prism.IsDone()) return R::failure("The earth floor's opening could not be made");
    tool = prism.Shape();
  }
  ChangeSet changes(document_);
  std::vector<ObjectId> done;
  for (const Object& o : document_.objects()) {
    if (attributeText(o, "kind") != "slab" || o.locked) continue;
    const bool had = hasSlabHole(o, id);
    double bottom = 0, top = 0;
    const bool here = slabLevels(document_, o, bottom, top) && top < floorZ + 1.0 && top > floorZ - 200.0;
    if (!had && (tool.IsNull() || !here)) continue;
    Object slab = o;
    std::optional<Recipe> hole;
    if (!tool.IsNull() && here) {
      Recipe r;
      r.base = ImportedShape{BRepBuilderAPI_Transform(tool, document_.worldTransform(slab).Inverted(), Standard_True).Shape(),
                             "earth-floor-opening"};
      hole = std::move(r);
    }
    const bool opening = hole.has_value();
    const double before = had ? 0.0 : geom::volume(slab.shape);
    if (!setSlabHole(slab, id, "Earth floor", std::move(hole)) || !rebuild(slab, document_.regenContext()) || slab.shape.IsNull()) continue;
    if (opening && !had && geom::volume(slab.shape) > before - 1.0) continue;  // the slab does not lie over the earth floor
    changes.modify(slab);
    done.push_back(slab.id);
  }
  if (!done.empty()) history_.execute(changes.build(tool.IsNull() ? "Close Floor For Earth Floor" : "Open Floor For Earth Floor"));
  return done;
}

Status Modeler::closeFloorForStair(const ObjectId& stairId) {
  ChangeSet changes(document_);
  bool any = false;
  for (const Object& o : document_.objects()) {
    if (attributeText(o, "kind") != "slab") continue;
    const auto stairs = stairsOpening(o);
    if (std::find(stairs.begin(), stairs.end(), stairId) == stairs.end()) continue;
    if (o.locked) return Status::failure("'" + o.name + "' is locked");
    Object slab = o;
    if (!setStairHole(slab, stairId, std::nullopt)) continue;
    if (const Status built = rebuild(slab, document_.regenContext()); !built) return built;
    changes.modify(slab);
    any = true;
  }
  if (!any) return Status::failure("No floor is opened for this stair");
  history_.execute(changes.build("Close Floor For Stair"));
  return Status::success();
}

Status Modeler::releaseWallsFromRoof(const std::vector<ObjectId>& walls) {
  if (walls.empty()) return Status::failure("Choose the walls to release");
  ChangeSet changes(document_);
  for (const ObjectId& id : walls) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (current->locked) return Status::failure("'" + current->name + "' is locked");
    if (!current->attributes.count(kTopRoof)) return Status::failure("'" + current->name + "' is not fitted to a roof");
    Object wall = *current;
    std::vector<std::size_t> path;
    gp_Trsf frame;
    if (findRoofTrim(wall.recipe, path, frame)) {
      eraseOperand(wall.recipe, path);
      gp_Trsf placement = wall.transform;
      collapseSubtracts(wall.recipe, placement);
      wall.transform = placement;
    }
    // Its own height again.
    const auto band = wallBand(document_, wall);
    const auto before = wall.attributes.find(kHeightBefore);
    if (band && before != wall.attributes.end()) {
      Recipe recipe = band->recipe;
      auto& push = std::get<ExtrudeOp>(recipe.modifiers.front());
      try {
        push.distance = std::copysign(std::stod(before->second), push.distance);
      } catch (const std::exception&) {
      }
      if (band->path.empty()) wall.recipe = std::move(recipe);
      else replaceOperand(wall.recipe, band->path, 0, std::move(recipe));
    }
    wall.attributes.erase(kTopRoof);
    wall.attributes.erase(kHeightBefore);
    wall.faceMaterials.clear();
    wall.hiddenEdges.clear();
    if (const Status built = rebuild(wall, document_.regenContext()); !built)
      return Status::failure("'" + current->name + "': " + built.message());
    if (!wall.attributes.count(kTopLevel))  // lane fuzz2: on the level its top is at again, as when it was drawn
      if (const auto now = wallBand(document_, wall))
        if (const FloorLevel* level = levelAtHeight(document_.settings().levels, now->start.Z() + std::abs(std::get<ExtrudeOp>(now->recipe.modifiers.front()).distance)))
          wall.attributes[kTopLevel] = level->id;
    changes.modify(wall);
  }
  // smallfix5: a mitred wall's corner pieces were made to the height it was raised to under the roof: made again to
  // its own height (else its corners stay up at the roof's ridge).
  refitWallCorners(document_, changes, document_.regenContext());
  history_.execute(changes.build("Release Walls From Roof"));
  return Status::success();
}

std::vector<ObjectId> Modeler::wallsFittedToRoof(const ObjectId& roof) const {
  std::vector<ObjectId> out;
  for (const Object& o : document_.objects()) {
    const auto it = o.attributes.find(kTopRoof);
    if (it != o.attributes.end() && it->second == roof) out.push_back(o.id);
  }
  return out;
}

namespace {
// Lane houses6fix: how near the wall's line is to a side of a plan outline that runs with it, all of its middle: under it.
bool onOutline(const std::vector<gp_Pnt>& poly, const WallBand& band) {
  const gp_Pnt mid = band.start.Translated(gp_Vec(band.dir) * (band.length / 2));
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const gp_Vec2d ab(poly[i].X() - poly[j].X(), poly[i].Y() - poly[j].Y());
    const double length = ab.Magnitude();
    if (length < 1.0 || std::abs(ab.X() * band.dir.X() + ab.Y() * band.dir.Y()) < 0.999 * length) continue;
    const gp_Vec2d at(mid.X() - poly[j].X(), mid.Y() - poly[j].Y());
    if (std::abs(at.Crossed(ab)) / length < 300.0 && at.Dot(ab) > 0 && at.Dot(ab) < length * length) return true;
  }
  return false;
}
// The outlines of the roofs that bear higher than `roof`.
std::vector<std::vector<gp_Pnt>> higherRoofs(const Document& document, const geom::RoofSpec& roof, const ObjectId& id) {
  std::vector<std::vector<gp_Pnt>> out;
  for (const Object& o : document.objects()) {
    if (o.id == id || attributeText(o, "kind") != "roof") continue;
    if (const auto other = Modeler::roofSpecIn(document, o.id); other && other->height > roof.height + 1.0 && other->outline.size() >= 3) out.push_back(other->outline);
  }
  return out;
}
gp_Pnt wallFoot(const WallBand& band) { return std::get<RectangleProfile>(band.recipe.base).plane.origin.Transformed(band.toWorld); }
// The wall's top over its foot as drawn, not as fitted to a roof.
double drawnTop(const WallBand& band, double foot) {
  const auto drawn = band.object->attributes.find(kHeightBefore);
  return drawn == band.object->attributes.end() ? band.z1 : foot + std::atof(drawn->second.c_str());
}
bool insideOutline(const std::vector<gp_Pnt>& poly, const geom::PlanPoint& p) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
    if ((poly[i].Y() > p.y) != (poly[j].Y() > p.y) &&
        p.x < (poly[j].X() - poly[i].X()) * (p.y - poly[i].Y()) / (poly[j].Y() - poly[i].Y()) + poly[i].X())
      in = !in;
  return in;
}
// Lane houses6fix: the storey a roof is of when it bears less than a metre over that storey's floor (小屋裏 2 階), told by where the
// walls stand and not by how high they are drawn: Modeler::roofOwnFloor, wallsUnderRoof, roofSidesAtWalls, storeyShapesAbove.
struct RoofStorey {
  std::optional<double> floor;
  std::vector<gp_Pnt> outline;
  std::vector<std::vector<gp_Pnt>> higher;  // the outlines of the roofs that bear higher
  geom::RoomRegions rooms;                  // what the walls of that floor enclose
  double lowest = 1e300, bearing = 0;       // the lowest top (as drawn) of its walls on the outline

  static constexpr double kIn = 500;  // how far off a side it is asked which side a room is on
  bool room(const gp_Pnt& p) const { return geom::regionAt(rooms, {p.X(), p.Y()}).has_value(); }
  bool underHigher(const WallBand& w) const {
    return std::any_of(higher.begin(), higher.end(), [&](const auto& other) { return onOutline(other, w); });
  }

  RoofStorey(const Document& document, const geom::RoofSpec& roof, const ObjectId& id) : bearing(roof.height) {
    if (roof.outline.size() < 3) return;
    std::vector<std::pair<double, WallBand>> walls;  // all, by their feet
    std::vector<double> floors;                      // the feet less than a metre under the roof's bearing height
    for (const Object& o : document.objects())
      if (auto band = wallBand(document, o)) {
        const double foot = wallFoot(*band).Z();
        walls.emplace_back(foot, std::move(*band));
        if (foot < bearing - 1.0 && foot >= bearing - 1000.0 && std::none_of(floors.begin(), floors.end(), [&](double z) { return std::abs(z - foot) < 1.0; }))
          floors.push_back(foot);
      }
    if (floors.empty()) return;
    higher = higherRoofs(document, roof, id);
    for (const gp_Pnt& p : roof.outline)  // as the roof numbers its sides (roofSidesAtWalls)
      if (const gp_Pnt flat(p.X(), p.Y(), 0); outline.empty() || outline.back().Distance(flat) > 0.01) outline.push_back(flat);
    if (outline.size() > 1 && outline.front().Distance(outline.back()) <= 0.01) outline.pop_back();
    if (outline.size() < 3) return;
    std::sort(floors.begin(), floors.end(), std::greater<double>());
    for (const double z : floors) {
      std::vector<geom::PlanWall> plan;
      for (const auto& [foot, w] : walls)
        if (std::abs(foot - z) <= 1.0) {
          const gp_Pnt end = w.start.Translated(gp_Vec(w.dir) * w.length);
          plan.push_back({{w.start.X(), w.start.Y()}, {end.X(), end.Y()}, w.right, w.leftExt});
        }
      rooms = geom::roomRegions(plan);
      lowest = 1e300;
      double all = 0, stood = 0, below = 0;
      for (std::size_t k = 0; k < outline.size(); ++k) {
        if (std::find(roof.wallSides.begin(), roof.wallSides.end(), static_cast<int>(k)) != roof.wallSides.end()) continue;
        const gp_Pnt &a = outline[k], &b = outline[(k + 1) % outline.size()];
        const gp_Vec along(a, b);
        const double length = along.Magnitude();
        if (length < 1.0) continue;
        all += length;
        gp_Vec in(-along.Y() / length, along.X() / length, 0);
        const gp_Pnt mid = a.Translated(along * 0.5);
        if (const gp_Pnt near1 = mid.Translated(in * 1.0); !insideOutline(outline, {near1.X(), near1.Y()})) in.Reverse();
        // The parts of the side with a wall of this floor under them, and with one of a storey further down.
        std::vector<std::pair<double, double>> here, under;
        for (const auto& [foot, w] : walls) {
          const bool same = std::abs(foot - z) <= 1.0;
          if ((!same && foot > z) || std::abs(along.Dot(gp_Vec(w.dir))) < 0.999 * length) continue;
          const gp_Vec to(a, gp_Pnt(w.start.X(), w.start.Y(), 0));
          if (along.Crossed(to).Magnitude() / length > 300.0 || (same && underHigher(w))) continue;
          const double s0 = to.Dot(along) / length, s1 = s0 + w.length * gp_Vec(w.dir).Dot(along) / length;
          const double from = std::max(0.0, std::min(s0, s1)), until = std::min(length, std::max(s0, s1));
          if (until <= from) continue;
          (same ? here : under).emplace_back(from, until);
          if (same) lowest = std::min(lowest, drawnTop(w, foot));
        }
        const auto on = [](const auto& parts, double s) { return std::any_of(parts.begin(), parts.end(), [&](const auto& p) { return p.first <= s && s <= p.second; }); };
        const int steps = std::max(1, static_cast<int>(std::ceil(length / 100.0)));
        for (int i = 0; i < steps; ++i) {
          const double s = (i + 0.5) * length / steps, piece = length / steps;
          const gp_Pnt at = a.Translated(along * (s / length));
          const bool inside = room(at.Translated(in * kIn));
          // (a wall with its room only on the other side is the storey's beside the roof: a 下屋 in the bend of an upper storey)
          if (on(here, s) && (inside || !room(at.Translated(in * -kIn)))) stood += piece;
          else if (!inside && !rooms.regions.empty() && !on(here, s) && on(under, s)) below += piece;
        }
      }
      // (below: the storey's rooms stop short of a side the storey further down goes on to: a lower roof drawn on under them)
      if (all > 0 && stood > 0.51 * all && below < 600.0) {
        floor = z;
        return;
      }
    }
  }

  // Whether the wall is this storey's, so not one standing higher than the roof, whatever it is drawn to. Not under a higher roof, nor
  // the wall to a further part of the same floor when it is drawn well above the others (a whole storey beside a 小屋裏).
  bool owns(const WallBand& w) const {
    const double foot = wallFoot(w).Z();
    if (!floor || foot < *floor - 1.0 || foot >= bearing - 1.0 || underHigher(w)) return false;
    if (drawnTop(w, foot) <= lowest + 500.0 || !onOutline(outline, w)) return true;
    const gp_Pnt mid = w.start.Translated(gp_Vec(w.dir) * (w.length / 2));
    const gp_Pnt l = mid.Translated(gp_Vec(w.left) * kIn), r = mid.Translated(gp_Vec(w.left) * -kIn);
    return room(insideOutline(outline, {l.X(), l.Y()}) ? r : l) == false;
  }
};
}  // namespace

std::optional<double> Modeler::roofOwnFloor(const Document& document, const geom::RoofSpec& roof, const ObjectId& id) {
  return RoofStorey(document, roof, id).floor;
}

std::vector<ObjectId> Modeler::wallsUnderRoof(const ObjectId& roofId) const {
  std::vector<ObjectId> out;
  const auto stored = storedRoof(document_, roofId);
  if (!stored) return out;
  const geom::RoofSpec roof = roofInFrame(stored->first, stored->second);
  // Lane persona1a (F-13, ペルソナ点検 若手・平屋): by default only the walls on the roof's outline (the outer walls and the
  // gable-end walls, their line within 300 mm of an outline side) stand up to the roof; the partitions inside stay at
  // their height (a ceiling's height, not up through the attic). An inner wall is fitted when named (fit_walls_to_roof
  // walls). Before, every wall inside the outline was.
  // On the outline grown a little (walls stand on its lines).
  auto within = [&](const gp_Pnt& p) {
    bool in = false;
    double nearest = 1e300;
    const auto& poly = roof.outline;
    for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
      const gp_Pnt& a = poly[i];
      const gp_Pnt& b = poly[j];
      if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
      const gp_Vec ab(a, b), ap(a, gp_Pnt(p.X(), p.Y(), 0));
      const double t = ab.SquareMagnitude() < 1e-12 ? 0.0 : std::clamp(ap.Dot(ab) / ab.SquareMagnitude(), 0.0, 1.0);
      nearest = std::min(nearest, gp_Pnt(p.X(), p.Y(), 0).Distance(a.Translated(ab * t)));
    }
    (void)in;
    return nearest < 300.0;
  };
  // Lane persona1a (K-05, ペルソナ点検 工務店): nor a wall with the upper storey's wall standing on it (a lean-to's roof
  // meeting the upper wall: the wall under that side carries the upper storey, its top is that storey's floor).
  std::vector<WallBand> bands;
  for (const Object& o : document_.objects())
    if (auto band = wallBand(document_, o)) bands.push_back(*band);
  const auto carriesAWall = [&](const WallBand& w) {
    const gp_Pnt a = w.start, b = w.start.Translated(gp_Vec(w.dir) * w.length);
    for (const WallBand& u : bands) {
      if (u.object == w.object || std::abs(u.z0 - w.z1) > 60.0) continue;  // standing on its top
      if (std::abs(u.dir.Dot(w.dir)) < 0.999) continue;                     // the same line's direction
      const gp_Vec across(w.start, u.start);
      if (std::abs(across.Dot(gp_Vec(w.left))) > 150.0) continue;           // on the same line (within 150 mm)
      const double s0 = gp_Vec(a, u.start).Dot(gp_Vec(w.dir));
      const double s1 = gp_Vec(a, u.start.Translated(gp_Vec(u.dir) * u.length)).Dot(gp_Vec(w.dir));
      const double overlap = std::min(std::max(s0, s1), a.Distance(b)) - std::max(std::min(s0, s1), 0.0);
      if (overlap > 0.5 * std::min(w.length, u.length)) return true;
    }
    return false;
  };
  // The storey under the roof (docs/158): the highest level below its bearing height. Walls of
  // the storeys further down are not "under" it (fitted, they would stand up through the storeys
  // between), unless they reach the bearing height themselves (walls through several storeys).
  // Lane houses6a: a 下屋 raised a little over the upper floor (for its 登り梁) is still over the storey below. The upper
  // storey's wall beside it starts less than a metre below its bearing height and is itself (as drawn, not as fitted) well
  // above that; such a level counts only where a low wall of that storey (小屋裏) stands on it.
  // Lane houses6fix: not by the walls' heights alone. A 小屋裏 storey's walls drawn well over the roof's bearing height were taken for
  // the upper storey beside a 下屋, and the storey below went up through its floor: where most of the outline has walls of that
  // storey under it, the roof is that storey's, however high they are drawn. (A wall under a higher roof is still that roof's.)
  const RoofStorey own(document_, roof, roofId);
  const auto footOf = [](const WallBand& band) { return wallFoot(band); };
  const auto beside = [&](const WallBand& band, double foot) {
    return foot >= roof.height - 1000.0 && drawnTop(band, foot) > roof.height + 500.0 && !own.owns(band);
  };
  const auto standsOn = [&](double level) {
    for (const Object& o : document_.objects())
      if (const auto band = wallBand(document_, o))
        if (const double foot = footOf(*band).Z(); std::abs(foot - level) < 1.0 && !beside(*band, foot) &&
                                                   within(band->start.Translated(gp_Vec(band->dir) * (band->length / 2))))
          return true;
    return false;
  };
  std::optional<double> storey;
  for (const FloorLevel& l : document_.settings().levels)
    if (l.elevation < roof.height - 1.0 && (!storey || l.elevation > *storey) && (l.elevation < roof.height - 1000.0 || standsOn(l.elevation)))
      storey = l.elevation;
  if (own.floor && (!storey || *own.floor > *storey)) storey = own.floor;  // (its floor need not be in the levels)
  for (const Object& o : document_.objects()) {
    const auto band = wallBand(document_, o);
    if (!band) continue;
    const gp_Pnt foot = footOf(*band);
    if (foot.Z() >= roof.height - 1.0 || beside(*band, foot.Z())) continue;  // stands on or above the bearing height: another storey
    double top = band->z1;  // lane houses6fix: as drawn (one raised to a roof is no wall through the storeys for that)
    if (const auto drawn = o.attributes.find(kHeightBefore); drawn != o.attributes.end()) top = std::min(top, foot.Z() + std::atof(drawn->second.c_str()));
    if (storey && foot.Z() < *storey - 1.0 && top < roof.height - 1.0) continue;  // a storey further down
    // Lane houses6b (D-8): nor one fitted to a higher roof already (the wall a lean-to stands against: its top is that roof's).
    if (const auto fitted = o.attributes.find(kTopRoof); fitted != o.attributes.end() && fitted->second != roofId)
      if (const auto other = storedRoof(document_, fitted->second); other && roofInFrame(other->first, other->second).height > roof.height + 1.0) continue;
    const gp_Pnt mid = band->start.Translated(gp_Vec(band->dir) * (band->length / 2));
    if (within(mid) && !carriesAWall(*band)) out.push_back(o.id);
  }
  return out;
}

std::vector<int> Modeler::roofSidesAtWalls(const geom::RoofSpec& roof) const {
  // The outline without repeated points, as the roof numbers its sides.
  std::vector<gp_Pnt> points;
  for (const gp_Pnt& p : roof.outline) {
    const gp_Pnt flat(p.X(), p.Y(), 0);
    if (points.empty() || points.back().Distance(flat) > 0.01) points.push_back(flat);
  }
  if (points.size() > 1 && points.front().Distance(points.back()) <= 0.01) points.pop_back();
  std::vector<int> out;
  const std::size_t n = points.size();
  if (n < 3) return out;
  // Walls that stand well above the roof's bearing height and start no more than a metre above it.
  // Lane houses6fix: not those of the storey the roof is itself of (小屋裏 2 階), however high they are drawn.
  const RoofStorey own(document_, roof, {});
  std::vector<WallBand> walls;
  for (const Object& o : document_.objects())
    if (const auto band = wallBand(document_, o); band && band->z1 > roof.height + 500.0 && band->z0 < roof.height + 1000.0 && !own.owns(*band)) walls.push_back(*band);
  for (std::size_t k = 0; k < n; ++k) {
    const gp_Pnt &a = points[k], &b = points[(k + 1) % n];
    const double length = a.Distance(b);
    if (length < 1.0) continue;
    // The parts of the side that lie along a wall, within its thickness.
    std::vector<std::pair<double, double>> parts;
    for (const WallBand& w : walls) {
      const gp_Vec along(w.dir), across(w.left);
      const gp_Pnt start(w.start.X(), w.start.Y(), 0);
      const double ca = gp_Vec(start, a).Dot(across), cb = gp_Vec(start, b).Dot(across);
      if (std::abs(ca - cb) > 1.0 + length * 1e-3) continue;  // not along it
      if (std::min(ca, cb) < -w.right - 1.0 || std::max(ca, cb) > w.leftExt + 1.0) continue;
      double t0 = gp_Vec(start, a).Dot(along), t1 = gp_Vec(start, b).Dot(along);
      const bool back = t0 > t1;
      if (back) std::swap(t0, t1);
      // The wall's own length, and its thickness more at each end (the corner it runs into).
      const double reach = w.right + w.leftExt;
      const double from = std::max(t0, -reach), to = std::min(t1, w.length + reach);
      if (to - from < 1.0) continue;
      parts.push_back(back ? std::make_pair(t1 - to, t1 - from) : std::make_pair(from - t0, to - t0));
    }
    std::sort(parts.begin(), parts.end());
    double covered = 0.0, upTo = 0.0;
    for (const auto& [from, to] : parts) {
      if (to <= upTo) continue;
      covered += to - std::max(from, upTo);
      upTo = to;
    }
    if (covered >= 0.9 * length) out.push_back(static_cast<int>(k));
  }
  return out;
}

// C1-1 (docs/lanes/roof.md): the upper storey over a lower roof.
std::vector<std::vector<gp_Pnt>> Modeler::storeyShapesAbove(const geom::RoofSpec& roof, const ObjectId& roofId) const {
  // The walls docs/161 counts as standing higher: well above the roof's bearing height, starting
  // no more than a metre above it. Not the walls standing up to this roof itself (their bands
  // reach its ridge), nor (lane houses6fix) those of the storey it is of (小屋裏 2 階), however high they are drawn.
  const RoofStorey own(document_, roof, roofId);
  std::vector<geom::PlanWall> plan;
  for (const Object& o : document_.objects()) {
    const auto band = wallBand(document_, o);
    if (!band || !(band->z1 > roof.height + 500.0 && band->z0 < roof.height + 1000.0) || own.owns(*band)) continue;
    if (const auto fitted = o.attributes.find(kTopRoof); !roofId.empty() && fitted != o.attributes.end() && fitted->second == roofId) continue;
    const gp_Pnt end = band->start.Translated(gp_Vec(band->dir) * band->length);
    plan.push_back({{band->start.X(), band->start.Y()}, {end.X(), end.Y()}, band->right, band->leftExt});
  }
  std::vector<std::vector<gp_Pnt>> out;
  if (plan.empty()) return out;
  for (const geom::RoomRegion& region : geom::roomRegions(plan).regions) {
    std::vector<gp_Pnt> outline;
    for (const geom::PlanPoint& p : region.centre) outline.emplace_back(p.x, p.y, 0.0);
    if (outline.size() >= 3) out.push_back(std::move(outline));
  }
  return out;
}

Result<std::vector<ObjectId>> Modeler::cutRoofByUpperStorey(const ObjectId& id) {
  using R = Result<std::vector<ObjectId>>;
  const auto stored = storedRoof(document_, id);
  if (!stored) return R::failure(stored.error());
  const Object* current = document_.find(id);
  if (current->locked) return R::failure("The object is locked");
  const geom::RoofSpec world = roofInFrame(stored->first, stored->second);
  const auto regions = storeyShapesAbove(world, id);
  if (regions.empty()) return R::failure("No walls standing higher than this roof enclose a storey: there is nothing to cut it by");
  const auto cut = geom::cutRoofOutline(world, regions);
  if (!cut) return R::failure(cut.error());
  ChangeSet changes(document_);
  std::vector<ObjectId> ids;
  std::set<std::string> names;
  for (const Object& o : document_.objects()) names.insert(o.name);
  const gp_Trsf toLocal = stored->second.Inverted();
  for (std::size_t i = 0; i < cut->pieces.size(); ++i) {
    const geom::RoofSpec& piece = cut->pieces[i];
    // Kept in the object's own coordinates, as changeRoof keeps it.
    const geom::RoofSpec local = roofInFrame(piece, toLocal);
    const auto roof = geom::makeRoof(local);
    if (!roof) return R::failure(roof.error());
    Object object = *current;
    if (i > 0) {
      // A further part: a roof of its own, like the first in everything else.
      object.id = generateObjectId();
      object.attributes.erase(kRoofJoins);  // joined roofs name each other: a new roof is joined when asked
      for (int k = 2;; ++k) {
        object.name = current->name + "-" + std::to_string(k);
        if (names.insert(object.name).second) break;
      }
    }
    object.recipe.base = ImportedShape{roof->solid, "roof"};
    object.attributes["roof_spec"] = roofSpecText(local);
    // Lane modeler-c: one roof still: it remembers the outline it was drawn with, and is cut
    // again from it when the walls change (followRoofCuts). In parts, each is a roof as it is.
    if (cut->pieces.size() == 1) {
      if (!object.attributes.count(kRoofCutFrom)) object.attributes[kRoofCutFrom] = roofSpecText(stored->first);
    } else {
      object.attributes.erase(kRoofCutFrom);
    }
    object.faceMaterials.clear();
    object.hiddenEdges.clear();
    // A shed roof whose low side was cut away bears higher now: it follows the level there, or none.
    if (std::abs(piece.height - world.height) > 1e-6) {
      if (const FloorLevel* level = levelAtHeight(document_.settings().levels, piece.height)) object.attributes[kTopLevel] = level->id;
      else object.attributes.erase(kTopLevel);
    }
    if (const Status built = rebuild(object, document_.regenContext()); !built) return R::failure(built.message());
    if (i == 0) changes.modify(object);
    else changes.add(object);
    ids.push_back(object.id);
  }
  // The walls standing up to it follow, in the same step.
  refitWallsToRoofs(document_, changes, document_.regenContext());
  history_.execute(changes.build("Cut Roof By Upper Storey"));
  return ids;
}

Result<ObjectId> Modeler::createRoofCutByUpperStorey(const geom::RoofSpec& spec, std::size_t* cut) {
  if (cut) *cut = 0;
  history_.beginGroup("Roof");
  const auto id = createRoof(spec);
  if (!id) {
    history_.abortGroup();
    return id;
  }
  // (Nothing standing higher inside it, or no way to cut it: the roof as drawn.)
  if (const auto pieces = cutRoofByUpperStorey(*id); pieces && cut) *cut = pieces->size();
  history_.endGroup();
  return id;
}

// Lane modeler-c (C1-1, "the roof looked at again when walls are moved"): after a step that
// changed walls, each roof cut by the upper storey is cut again from the outline it was drawn
// with, by the storey as it stands now, in the same undo step: the storey's wall moved, the cut
// goes with it; the storey gone, the roof is whole again; back, cut again.
void Modeler::followRoofCuts(const Command& step) {
  if (followingRoofCuts_) return;
  bool walls = false;
  for (const ObjectDelta& d : step.deltas) {
    for (const auto* o : {d.before ? &*d.before : nullptr, d.after ? &*d.after : nullptr})
      walls = walls || (o && attributeOf(*o, "kind") == "wall");
    if (walls) break;
  }
  if (!walls) return;
  struct Recut {
    ObjectId id;
    geom::RoofSpec to;  // world
    std::string name;
  };
  std::vector<Recut> recuts;
  for (const Object& o : document_.objects()) {
    const auto from = o.attributes.find(kRoofCutFrom);
    if (from == o.attributes.end() || o.locked) continue;
    const auto stored = storedRoofOf(document_, &o);
    const auto drawn = roofSpecFrom(from->second);
    if (!stored || !drawn) continue;
    const geom::RoofSpec whole = roofInFrame(*drawn, stored->second);
    geom::RoofSpec to = whole;
    if (const auto regions = storeyShapesAbove(whole, o.id); !regions.empty()) {
      const auto cut = geom::cutRoofOutline(whole, regions);
      if (cut) {
        if (cut->pieces.size() != 1) continue;  // it would be parts now: left as it is (cut it again by hand)
        to = cut->pieces.front();
      } else if (cut.error().find("Nothing stands higher") == std::string::npos) {
        continue;  // no roof would be left, or it cannot be made: as it is
      }
      // (Else: nothing of the storey lies inside the outline any more: the roof whole.)
    }
    if (roofSpecText(roofInFrame(to, stored->second.Inverted())) == attributeOf(o, "roof_spec")) continue;
    recuts.push_back({o.id, to, o.name});
  }
  if (recuts.empty()) return;
  followingRoofCuts_ = true;
  const bool wasAmending = history_.amending();
  history_.beginAmend();
  std::vector<std::string> names;
  for (const Recut& r : recuts) {
    const auto had = roofFlashing(r.id);
    if (!changeRoof(r.id, r.to)) continue;
    names.push_back(r.name);
    // Its flashing: gone with the last side against a wall, it is remembered; back with one, it is put back.
    const Object* now = document_.find(r.id);
    if (!now || roofFlashing(r.id)) continue;
    Object roof = *now;
    if (had) {
      roof.attributes[kRoofCutFlashing] = nlohmann::json::array({had->rise, had->width}).dump();
    } else if (const auto kept = numberPair(attributeText(roof, kRoofCutFlashing)); kept && flashRoof(r.id, kept->first, kept->second)) {
      roof = *document_.find(r.id);
      roof.attributes.erase(kRoofCutFlashing);
    } else {
      continue;
    }
    ChangeSet remembered(document_);
    remembered.modify(roof);
    history_.execute(remembered.build("Change Roof"));
  }
  if (!wasAmending) history_.endAmend();
  followingRoofCuts_ = false;
  if (names.empty()) return;
  recutRoofs_ = std::move(names);
  ++recutRoofsSerial_;
}

// C1-1 (docs/lanes/roof.md): roofs that run into each other.
std::vector<ObjectId> Modeler::roofsRunningInto(const ObjectId& id) const {
  std::vector<ObjectId> out;
  const auto stored = storedRoof(document_, id);
  if (!stored) return out;
  const geom::RoofSpec roof = roofInFrame(stored->first, stored->second);
  for (const Object& o : document_.objects()) {
    if (o.id == id || attributeText(o, "kind") != "roof") continue;
    const auto other = storedRoofOf(document_, &o);
    if (!other) continue;
    // Joined, one of the two would lose something (not when one only passes under the other's eave).
    const auto pair = geom::joinRoofs({roof, roofInFrame(other->first, other->second)});
    if (pair && (pair->changed[0] || pair->changed[1])) out.push_back(o.id);
  }
  return out;
}

Result<std::vector<ObjectId>> Modeler::joinRoofs(const std::vector<ObjectId>& roofs) {
  using R = Result<std::vector<ObjectId>>;
  std::set<ObjectId> ids(roofs.begin(), roofs.end());
  if (ids.empty()) return R::failure("Choose the roofs to join");
  for (const ObjectId& id : ids) {
    const auto stored = storedRoof(document_, id);
    if (!stored) return R::failure(stored.error());
    if (document_.find(id)->locked) return R::failure("'" + document_.find(id)->name + "' is locked");
  }
  // Which of them run into which.
  std::map<ObjectId, std::set<ObjectId>> meets;
  if (ids.size() == 1) {
    // One roof: with every roof that runs into it.
    const ObjectId only = *ids.begin();
    for (const ObjectId& id : roofsRunningInto(only)) {
      if (document_.find(id)->locked) continue;
      meets[only].insert(id);
      meets[id].insert(only);
      ids.insert(id);
    }
    if (ids.size() == 1) return R::failure("No other roof runs into this roof: there is nothing to join it with");
  } else {
    for (const ObjectId& id : ids)
      for (const ObjectId& other : roofsRunningInto(id))
        if (ids.count(other)) meets[id].insert(other);
    for (const ObjectId& id : ids)
      if (meets[id].empty()) return R::failure("'" + document_.find(id)->name + "' does not run into the other roofs: there is nothing to join");
  }
  ChangeSet changes(document_);
  for (const ObjectId& id : ids) {
    Object roof = *document_.find(id);
    std::set<ObjectId> partners = roofJoinIds(roof);
    partners.insert(meets[id].begin(), meets[id].end());
    roof.attributes[kRoofJoins] = roofJoinText(partners);
    changes.modify(roof);
  }
  int lost = 0;
  if (const Status joined = rejoinRoofs(document_, changes, document_.regenContext(), ids, true, &lost); !joined) return R::failure(joined.message());
  if (lost == 0) return R::failure("These roofs do not run into each other: there is nothing to join");
  reflashRoofs(document_, changes, document_.regenContext());  // a flashing on one of them: its valleys
  refitRoofParts(document_, changes, document_.regenContext());
  history_.execute(changes.build("Join Roofs"));
  return std::vector<ObjectId>(ids.begin(), ids.end());
}

Status Modeler::releaseRoofJoins(const std::vector<ObjectId>& roofs) {
  std::set<ObjectId> ids, touched;
  for (const ObjectId& id : roofs) {
    const Object* o = document_.find(id);
    if (!o) return Status::failure("Object not found");
    if (!o->attributes.count(kRoofJoins)) continue;
    if (o->locked) return Status::failure("'" + o->name + "' is locked");
    ids.insert(id);
  }
  if (ids.empty()) return Status::failure("These roofs are not joined to other roofs");
  ChangeSet changes(document_);
  for (const Object& o : document_.objects()) {
    if (!o.attributes.count(kRoofJoins)) continue;
    std::set<ObjectId> partners = roofJoinIds(o);
    if (ids.count(o.id)) partners.clear();
    for (const ObjectId& id : ids) partners.erase(id);
    if (partners == roofJoinIds(o)) continue;
    if (o.locked) return Status::failure("'" + o.name + "' is locked");
    Object roof = o;
    if (partners.empty()) roof.attributes.erase(kRoofJoins);
    else roof.attributes[kRoofJoins] = roofJoinText(partners);
    changes.modify(roof);
    touched.insert(o.id);
  }
  rejoinRoofs(document_, changes, document_.regenContext(), touched);
  reflashRoofs(document_, changes, document_.regenContext());
  refitRoofParts(document_, changes, document_.regenContext());
  history_.execute(changes.build("Release Roof Joins"));
  return Status::success();
}

// C1-1 (docs/lanes/roof.md): the flashing at a roof's sides against walls.
std::optional<RoofFlashingInfo> Modeler::roofFlashing(const ObjectId& roof) const {
  for (const Object& o : document_.objects()) {
    if (attributeText(o, kFlashingOf) != roof || roof.empty()) continue;
    RoofFlashingInfo info;
    info.id = o.id;
    const geom::RoofFlashingSpec spec = flashingSpecOf(o);
    info.rise = spec.rise;
    info.width = spec.width;
    const auto lengths = flashingLengthOf(o);
    info.length = lengths[0];
    info.levelLength = lengths[1];
    info.valleyLength = lengths[2];
    return info;
  }
  return std::nullopt;
}

Result<ObjectId> Modeler::flashRoof(const ObjectId& roofId, double rise, double width) {
  using R = Result<ObjectId>;
  const auto stored = storedRoof(document_, roofId);
  if (!stored) return R::failure(stored.error());
  const Object* roof = document_.find(roofId);
  const auto existing = roofFlashing(roofId);
  Object flashing;
  if (existing) {
    flashing = *document_.find(existing->id);
    if (flashing.locked) return R::failure("'" + flashing.name + "' is locked");
  } else {
    flashing.id = generateObjectId();
    flashing.name = uniqueName("雨押さえ");
    flashing.layer = roof->layer;
  }
  flashing.attributes[kFlashingSpec] = nlohmann::json::array({rise, width}).dump();
  if (const Status shaped = shapeFlashing(document_, nullptr, *roof, flashing, document_.regenContext()); !shaped) return R::failure(shaped.message());
  ChangeSet changes(document_);
  if (existing) changes.modify(flashing);
  else changes.add(flashing);
  history_.execute(changes.build("Flash Roof"));
  return flashing.id;
}

Status Modeler::removeRoofFlashing(const ObjectId& roof) {
  const auto existing = roofFlashing(roof);
  if (!existing) return Status::failure("This roof has no flashing");
  if (document_.find(existing->id)->locked) return Status::failure("'" + document_.find(existing->id)->name + "' is locked");
  ChangeSet changes(document_);
  changes.erase(existing->id);
  history_.execute(changes.build("Remove Roof Flashing"));
  return Status::success();
}

// --- the parts on a roof (docs/lanes/roofparts1.md) ------------------------------------------
namespace {
// `spec` (in the world) onto the line it is for, in the roof's own coordinates. No line of its kind: the reason.
Result<RoofPartSpec> roofPartOnRoof(const Document& document, const Object& roof, RoofPartSpec spec) {
  using R = Result<RoofPartSpec>;
  if (spec.kind != "skylight" && std::hypot(spec.way[0], spec.way[1]) < 0.5) {
    const RoofPartLine* best = nullptr;
    double near = 1e300;
    const auto lines = roofPartLines(document, roof.id, spec.kind);
    for (const RoofPartLine& l : lines) {
      if (!spec.line.empty() && l.line != spec.line) continue;
      const gp_XY a(l.a.X(), l.a.Y()), u(l.b.X() - l.a.X(), l.b.Y() - l.a.Y()), p(spec.at[0], spec.at[1]);
      const double t = std::clamp(u.Dot(p - a) / u.SquareModulus(), 0.0, 1.0);
      const double d = (a + u * t - p).Modulus();
      if (d < near) near = d, best = &l;
    }
    if (!best)
      return R::failure("'" + roof.name + "' に、" + roofPartWord(spec.kind) + "が付く" + (spec.kind == "ridge_vent" ? "棟（または水上の端）" : "軒先") + "がありません");
    spec.line = best->line;
    spec.way = best->way;
  }
  const gp_Trsf local = document.worldTransform(roof).Inverted();
  const gp_Pnt at = gp_Pnt(spec.at[0], spec.at[1], 0).Transformed(local);
  const gp_Vec way = gp_Vec(spec.way[0], spec.way[1], 0).Transformed(local);
  spec.at = {at.X(), at.Y()};
  spec.way = {way.X(), way.Y()};
  return spec;
}
}  // namespace

std::vector<RoofPartSpec> Modeler::roofPartsAlongAll(const ObjectId& roof, const RoofPartSpec& spec) const {
  std::vector<RoofPartSpec> out;
  const auto had = roofParts(document_, true);
  for (const RoofPartLine& l : roofPartLines(document_, roof, spec.kind)) {
    const gp_XY a(l.a.X(), l.a.Y()), u(l.b.X() - l.a.X(), l.b.Y() - l.a.Y());
    const bool taken = std::any_of(had.begin(), had.end(), [&](const PlacedRoofPart& p) {
      if (p.roof != roof || p.spec.kind != spec.kind || !p.lost.empty()) return false;
      const gp_XY d(p.spec.at[0] - a.X(), p.spec.at[1] - a.Y());
      const double t = d.Dot(u) / u.SquareModulus();
      return std::abs(u.Crossed(d)) / u.Modulus() < 5.0 && t > -0.01 && t < 1.01;
    });
    if (taken) continue;
    RoofPartSpec one = spec;
    one.at = {(l.a.X() + l.b.X()) / 2, (l.a.Y() + l.b.Y()) / 2};
    one.line = l.line;
    one.way = l.way;
    out.push_back(std::move(one));
  }
  return out;
}

Result<std::vector<ObjectId>> Modeler::addRoofParts(const ObjectId& roofId, const std::vector<RoofPartSpec>& parts) {
  using R = Result<std::vector<ObjectId>>;
  const Object* roof = document_.find(roofId);
  if (!roof || attributeText(*roof, "kind") != "roof") return R::failure("屋根の部品は、屋根に付けます（屋根が見つかりません）");
  if (roof->locked) return R::failure("'" + roof->name + "' is locked");
  if (parts.empty()) return R::failure("屋根の部品がありません");
  ChangeSet changes(document_);
  std::vector<ObjectId> ids;
  std::map<std::string, int> numbered;
  std::set<std::string> names;
  for (const Object& o : document_.objects()) names.insert(o.name);
  for (const RoofPartSpec& given : parts) {
    if (!isRoofPartKind(given.kind)) return R::failure("屋根の部品の種類が違います");
    const auto spec = roofPartOnRoof(document_, *roof, given);
    if (!spec) return R::failure(spec.error());
    Object o;
    o.id = generateObjectId();
    int& n = numbered[given.kind];
    do o.name = std::string(roofPartWord(given.kind)) + " " + std::to_string(++n);
    while (names.count(o.name));
    names.insert(o.name);
    o.layer = roof->layer;
    o.parent = roof->parent;
    o.transform = roof->transform;
    o.recipe.base = ImportedShape{TopoDS_Shape(), "roof_part"};
    o.attributes["kind"] = given.kind;
    o.attributes[kRoofPartOf] = roofId;
    o.attributes[kRoofPart] = roofPartJson(*spec).dump();
    ids.push_back(o.id);
    changes.add(o);
  }
  refitRoofParts(document_, changes, document_.regenContext());
  nlohmann::json drainage = nlohmann::json::parse(document_.settings().siteDrainage, nullptr, false);
  bool taken = false;
  for (const ObjectId& id : ids) {
    Object* o = changes.writable(id);
    const std::string lost = attributeText(*o, kRoofPartLost);
    if (!lost.empty() || o->shape.IsNull())
      return R::failure(std::string(roofPartWord(attributeText(*o, "kind"))) + "を置けません：" + (lost.empty() ? "形が作れない" : lost));
    if (attributeText(*o, "kind") != "downspout") continue;
    const auto made = roofPartOf(document_, *o);
    if (!made || !made->foot || !made->ground) continue;
    const int row = drainageDownspoutAt(drainage, *made->foot, 300.0);
    if (row < 0) continue;
    // The one the site's drainage has here is this one: its name and note come over, and the row goes.
    const auto point = drainage["points"][static_cast<std::size_t>(row)];
    nlohmann::json spec = nlohmann::json::parse(attributeText(*o, kRoofPart));
    if (!spec.contains("mark") && point.contains("name")) spec["mark"] = point.at("name");
    if (!spec.contains("note") && point.contains("note")) spec["note"] = point.at("note");
    o->attributes[kRoofPart] = spec.dump();
    drainage["points"].erase(drainage["points"].begin() + row);
    if (drainage["points"].empty()) drainage.erase("points");
    taken = true;
  }
  const std::string step = ids.size() > 1 ? "Roof Parts" : "Roof Part";
  history_.beginGroup(step);
  history_.execute(changes.build(step));
  if (taken) editSettings(document_, history_, step, [&](PersistentSettings& s) { s.siteDrainage = drainage.dump(); });
  history_.endGroup();
  return ids;
}

Status Modeler::changeRoofPart(const ObjectId& id, const RoofPartSpec& given) {
  const Object* current = document_.find(id);
  const auto now = current ? roofPartOf(document_, *current) : std::nullopt;
  if (!now) return Status::failure("屋根の部品が見つかりません");
  if (current->locked) return Status::failure("'" + current->name + "' is locked");
  if (given.kind != now->spec.kind) return Status::failure("部品の種類は変えられません（消して置き直します）");
  const Object* roof = document_.find(now->roof);
  if (!roof) return Status::failure("付いていた屋根がありません");
  if (roof->locked) return Status::failure("'" + roof->name + "' is locked");
  const auto spec = roofPartOnRoof(document_, *roof, given);
  if (!spec) return spec.status();
  Object o = *current;
  o.attributes[kRoofPart] = roofPartJson(*spec).dump();
  ChangeSet changes(document_);
  changes.modify(o);
  refitRoofParts(document_, changes, document_.regenContext());
  const Object* made = changes.pending(id);
  if (const std::string lost = attributeText(*made, kRoofPartLost); !lost.empty() && now->lost.empty())
    return Status::failure(std::string(roofPartWord(given.kind)) + "を直せません：" + lost);
  history_.execute(changes.build("Change Roof Part"));
  return Status::success();
}

Result<std::vector<ObjectId>> Modeler::roofDownspoutsFromDrainage(const RoofPartSpec& spec) {
  using R = Result<std::vector<ObjectId>>;
  const nlohmann::json drainage = nlohmann::json::parse(document_.settings().siteDrainage, nullptr, false);
  std::map<ObjectId, std::vector<RoofPartSpec>> byRoof;
  int found = 0;
  if (drainage.is_object() && drainage.contains("points"))
    for (const auto& p : drainage.at("points")) {
      if (p.value("kind", std::string()) != "downspout") continue;
      ++found;
      const gp_XY at(p.at("at")[0].get<double>(), p.at("at")[1].get<double>());
      ObjectId best;
      RoofPartSpec one = spec;
      double near = 3000.0;
      for (const Object& o : document_.objects()) {
        if (attributeText(o, "kind") != "roof" || !document_.isVisible(o.id)) continue;
        for (const RoofPartLine& l : roofPartLines(document_, o.id, "downspout")) {
          const gp_XY a(l.a.X(), l.a.Y()), u(l.b.X() - l.a.X(), l.b.Y() - l.a.Y());
          const double t = std::clamp(u.Dot(at - a) / u.SquareModulus(), 0.0, 1.0);
          const gp_XY on = a + u * t;
          const double d = (on - at).Modulus();
          if (d >= near) continue;
          near = d;
          best = o.id;
          one.at = {on.X(), on.Y()};
          one.line = l.line;
          one.way = l.way;
          // Where the person has it, in from the eave.
          one.offset = -(gp_XY(l.way[0], l.way[1]).Dot(at - on));
        }
      }
      if (best.empty()) return R::failure("配置図の竪樋（" + std::to_string(std::llround(at.X())) + ", " + std::to_string(std::llround(at.Y())) + "）の近く（3 m 以内）に軒先がありません");
      one.mark = p.value("name", std::string());
      one.note = p.value("note", std::string());
      byRoof[best].push_back(std::move(one));
    }
  if (found == 0) return R::failure("配置図の排水に竪樋がありません");
  std::vector<ObjectId> ids;
  history_.beginGroup("Roof Parts");
  for (const auto& [roof, specs] : byRoof) {
    const auto made = addRoofParts(roof, specs);
    if (!made) {
      history_.abortGroup();
      return R::failure(made.error());
    }
    ids.insert(ids.end(), made->begin(), made->end());
  }
  history_.endGroup();
  return ids;
}

// --- balconies (docs/97 N-03, docs/163) ------------------------------------------------------
namespace {
struct BalconyPlace {
  gp_Pnt face;  // on the wall's face, under the middle of the balcony (z 0)
  gp_Vec u, n;  // along the wall, and out from the face
  double behind = 0.0;  // from the wall's drawn line to that face
};

Result<BalconyPlace> balconyPlace(const Document& document, const Modeler::BalconySpec& spec) {
  using R = Result<BalconyPlace>;
  const Object* host = document.find(spec.host);
  if (!host) return R::failure("Object not found");
  const auto band = wallBand(document, *host);
  if (!band) return R::failure("A balcony goes on a wall made by the wall tool");
  if (spec.along < -0.5 || spec.along > band->length + 0.5) return R::failure("The middle of a balcony is within its wall's length");
  BalconyPlace place;
  const bool left = spec.side >= 0;
  place.behind = left ? band->leftExt : band->right;
  place.u = gp_Vec(band->dir);
  place.n = gp_Vec(band->left) * (left ? 1.0 : -1.0);
  const gp_Pnt on = band->start.Translated(place.u * spec.along + place.n * place.behind);
  place.face = gp_Pnt(on.X(), on.Y(), 0.0);
  return place;
}

Status balconySizes(const Modeler::BalconySpec& s) {
  if (!(s.width >= 300.0 && s.width <= 20000.0)) return Status::failure("A balcony is 300 to 20000 wide");
  if (!(s.depth >= 300.0 && s.depth <= 5000.0)) return Status::failure("A balcony stands out 300 to 5000");
  if (!(s.thickness >= 50.0 && s.thickness <= 500.0)) return Status::failure("A balcony's floor is 50 to 500 thick");
  if (s.rail != "wall" && s.rail != "bars" && s.rail != "none") return Status::failure("A balcony's rail: wall, bars or none");
  if (s.rail != "none" && !(s.railHeight >= 300.0 && s.railHeight <= 2000.0)) return Status::failure("A balcony's rail is 300 to 2000 high");
  if (!std::isfinite(s.top) || !std::isfinite(s.along)) return Status::failure("A balcony's height and place are numbers");
  if (!s.floorArea.empty() && s.floorArea != "count" && s.floorArea != "exclude")
    return Status::failure("A balcony's floor area: count, exclude or empty (not evaluated)");
  if (s.posts != 0 && (s.posts < 2 || s.posts > 6)) return Status::failure("A balcony has no posts or 2 to 6");
  if (!s.wrap.empty() && s.wrap != "start" && s.wrap != "end") return Status::failure("A balcony goes round the corner at the wall's start or end");
  if (s.posts > 0 && !(s.postSize >= 50.0 && s.postSize <= 500.0 && s.postSize <= s.depth && s.postSize * s.posts <= s.width))
    return Status::failure("A balcony's posts are 50 to 500 square and fit under its front");
  return Status::success();
}

using Poly = std::vector<gp_Pnt>;

// A balcony's plan (docs/163, docs/168): its floor's outline, the edges of it not on a wall
// (where its rail goes), and the part of it counted in the building area. Straight on one wall,
// or round the outer corner where its wall meets another (an L).
struct BalconyPlan {
  Poly floor;                                   // world, z 0
  std::vector<std::pair<gp_Pnt, gp_Pnt>> free;  // along the floor's outline, not on a wall
  std::vector<gp_Pnt> corners;                  // the far corners (where posts go)
  Poly counted;                                 // in the building area (empty: none)
  bool wraps = false;
};

double polyArea2(const Poly& p) {
  double a = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) a += p[i].X() * p[(i + 1) % p.size()].Y() - p[(i + 1) % p.size()].X() * p[i].Y();
  return a;
}

std::optional<gp_Pnt> crossing(const gp_Pnt& a, const gp_Vec& da, const gp_Pnt& b, const gp_Vec& db) {
  const auto m = meet(a, gp_Dir(da), b, gp_Dir(db));
  if (!m) return std::nullopt;
  return a.Translated(gp_Vec(gp_Dir(da)) * m->first);
}

Result<BalconyPlan> balconyPlan(const Document& document, const Modeler::BalconySpec& s, const BalconyPlace& at) {
  using R = Result<BalconyPlan>;
  BalconyPlan plan;
  const double half = s.width / 2;
  // How far out from the faces the building area takes it: on posts to their centre line, else
  // back 1 m from its end (counted only beyond the wall's line by 1 m or more).
  const double counted = s.posts > 0 ? s.depth - s.postSize / 2 : (s.depth + at.behind >= 1000.0 ? s.depth - 1000.0 : 0.0);
  if (s.wrap.empty()) {
    const gp_Pnt a0 = at.face.Translated(at.u * -half), a1 = at.face.Translated(at.u * half);
    plan.floor = {a0, a1, a1.Translated(at.n * s.depth), a0.Translated(at.n * s.depth)};
    plan.free = {{a1, a1.Translated(at.n * s.depth)}, {a1.Translated(at.n * s.depth), a0.Translated(at.n * s.depth)}, {a0.Translated(at.n * s.depth), a0}};
    plan.corners = {a0.Translated(at.n * s.depth), a1.Translated(at.n * s.depth)};
    if (counted > 1e-6) plan.counted = {a0, a1, a1.Translated(at.n * counted), a0.Translated(at.n * counted)};
    return plan;
  }
  // Round the corner at the wall's start or end: the wall it meets there.
  if (s.wrap != "start" && s.wrap != "end") return R::failure("A balcony goes round the corner at the wall's start or end");
  const std::vector<WallBand> walls = allWallBands(document);
  std::optional<std::size_t> hi;
  for (std::size_t i = 0; i < walls.size(); ++i)
    if (walls[i].object->id == s.host) hi = i;
  if (!hi) return R::failure("A balcony goes on a wall made by the wall tool");
  const auto ends = wallEnds(walls);
  const int end = s.wrap == "start" ? 0 : 1;
  const auto partners = cornerPartners(walls, ends, *hi, end);
  if (partners.empty()) return R::failure("No wall meets this wall at that end: the balcony cannot go round the corner");
  const WallBand& w = walls[*hi];
  const WallBand& o = walls[partners.front()];
  // Its other face: the one away from this wall's body.
  const gp_Pnt middle = w.start.Translated(gp_Vec(w.dir) * (w.length / 2));
  const double side = gp_Vec(o.start, gp_Pnt(middle.X(), middle.Y(), o.start.Z())).Dot(gp_Vec(o.left));
  const gp_Vec nb = gp_Vec(o.left) * (side > 0 ? -1.0 : 1.0);
  const gp_Pnt oFace = o.start.Translated(gp_Vec(o.left) * (side > 0 ? -o.right : o.leftExt));
  const gp_Vec towards = at.u * (end == 0 ? -1.0 : 1.0);  // along this wall, to the corner
  // Round an outer corner only: the other wall runs back from the corner on this wall's inner side.
  gp_Vec db(o.dir);
  if (db.Dot(at.n) > 0) db.Reverse();
  const gp_Pnt here(at.face.X(), at.face.Y(), 0), oFlat(oFace.X(), oFace.Y(), 0);
  // The other wall's far end lies behind this face (on the building's side): an outer corner.
  const gp_Pnt oEnd0(o.start.X(), o.start.Y(), 0), oEnd1 = oEnd0.Translated(gp_Vec(o.dir) * o.length);
  const double behind0 = gp_Vec(here, oEnd0).Dot(at.n), behind1 = gp_Vec(here, oEnd1).Dot(at.n);
  if (nb.Dot(towards) <= 1e-6 || db.Dot(at.n) > -1e-6 || std::min(behind0, behind1) > -300.0)
    return R::failure("A balcony goes round an outer corner only");
  const auto corner = crossing(here, towards, oFlat, db);
  if (!corner) return R::failure("A balcony goes round an outer corner only");
  const gp_Pnt a0 = here.Translated(towards * -half);  // the far end of the leg along this wall
  if (gp_Vec(a0, *corner).Dot(towards) < 300.0) return R::failure("A balcony round a corner needs 300 or more along its wall up to the corner");
  if (!(s.wrapLength >= 300.0 && s.wrapLength <= 20000.0)) return R::failure("A balcony goes 300 to 20000 round the corner");
  auto outline = [&](double d) -> std::optional<Poly> {
    const auto outer = crossing(a0.Translated(at.n * d), towards, corner->Translated(nb * d), db);
    if (!outer) return std::nullopt;
    const gp_Pnt b1 = corner->Translated(db * s.wrapLength);
    return Poly{a0, a0.Translated(at.n * d), *outer, b1.Translated(nb * d), b1, *corner};
  };
  const auto floor = outline(s.depth);
  if (!floor) return R::failure("The balcony could not be built");
  plan.floor = *floor;
  plan.wraps = true;
  for (std::size_t k = 0; k < 4; ++k) plan.free.push_back({plan.floor[k], plan.floor[k + 1]});
  plan.corners = {plan.floor[1], plan.floor[2], plan.floor[3]};
  if (counted > 1e-6)
    if (const auto c = outline(counted)) plan.counted = *c;
  return plan;
}

// A square post of `size` at a corner of the outline, inside it (its sides along the edges there).
Poly postAt(const Poly& floor, std::size_t k, double size) {
  const std::size_t n = floor.size();
  const gp_Pnt v = floor[k];
  gp_Vec in1(v, floor[(k + n - 1) % n]), in2(v, floor[(k + 1) % n]);
  if (in1.Magnitude() < 1e-9 || in2.Magnitude() < 1e-9) return {};
  in1.Normalize();
  in2.Normalize();
  return {v, v.Translated(in2 * size), v.Translated(in1 * size + in2 * size), v.Translated(in1 * size)};
}

// The solid of a balcony round a corner (docs/168): the floor, a rail along its free edges, posts
// under its far corners.
Result<TopoDS_Shape> wrappedSolid(const BalconyPlan& plan, const Modeler::BalconySpec& s, double postBase) {
  using R = Result<TopoDS_Shape>;
  Poly floor = plan.floor;
  const bool ccw = polyArea2(floor) > 0;
  std::vector<TopoDS_Shape> parts{planPrism(floor, s.top - s.thickness, s.top, gp_Trsf())};
  // A strip inside the floor along an edge, `t` wide.
  auto strip = [&](const gp_Pnt& a, const gp_Pnt& b, double t, double z0, double z1) {
    gp_Vec d(a, b);
    if (d.Magnitude() < 1e-9) return TopoDS_Shape();
    d.Normalize();
    const gp_Vec in = ccw ? gp_Vec(-d.Y(), d.X(), 0) : gp_Vec(d.Y(), -d.X(), 0);
    return planPrism({a, b, b.Translated(in * t), a.Translated(in * t)}, z0, z1, gp_Trsf());
  };
  if (s.rail == "wall") {
    const double t = std::min(100.0, s.depth / 2);
    for (const auto& [a, b] : plan.free) parts.push_back(strip(a, b, t, s.top, s.top + s.railHeight));
  } else if (s.rail == "bars") {
    const double b = 50.0, z1 = s.top + s.railHeight;
    for (const auto& [p, q] : plan.free) {
      parts.push_back(strip(p, q, b, z1 - b, z1));
      // Posts no more than 1000 apart along it, from its start to its end.
      const double length = p.Distance(q);
      const int bays = std::max(1, static_cast<int>(std::ceil((length - b) / 1000.0 - 1e-9)));
      gp_Vec d(p, q);
      d.Normalize();
      for (int i = 0; i <= bays; ++i) {
        const gp_Pnt at = p.Translated(d * ((length - b) * i / bays));
        parts.push_back(strip(at, at.Translated(d * b), b, s.top, z1 - b));
      }
    }
  }
  if (s.posts > 0) {
    for (std::size_t k = 1; k + 2 < floor.size(); ++k) {  // the far corners (not those on the walls)
      const Poly square = postAt(floor, k, s.postSize);
      if (square.empty()) return R::failure("The balcony could not be built");
      parts.push_back(planPrism(square, postBase, s.top - s.thickness, gp_Trsf()));
    }
  }
  for (const TopoDS_Shape& part : parts)
    if (part.IsNull()) return R::failure("The balcony could not be built");
  if (parts.size() == 1) return parts.front();  // the floor alone
  auto all = geom::booleanCombine(geom::BooleanOp::Union, parts);
  if (!all) return R::failure("The balcony could not be built: " + all.error());
  return all.value();
}

// Where a balcony's posts stand (docs/167): the highest level below its floor; else 0 when its
// floor is above it. nullopt: nothing to stand on.
std::optional<double> balconyPostBase(const Document& document, const Modeler::BalconySpec& s) {
  const double bottom = s.top - s.thickness;
  std::optional<double> best;
  for (const FloorLevel& l : document.settings().levels)
    if (l.elevation < bottom - 100.0 && (!best || l.elevation > *best)) best = l.elevation;
  if (!best && bottom > 100.0) best = 0.0;
  return best;
}

// Its floor, its rail on the three sides away from the wall and its posts (from `postBase`), as
// one solid (world).
Result<TopoDS_Shape> balconySolid(const BalconyPlace& at, const Modeler::BalconySpec& s, double postBase = 0.0) {
  using R = Result<TopoDS_Shape>;
  const double half = s.width / 2;
  // A box from (u0, n0) to (u1, n1) in the balcony's frame, z0 to z1.
  auto box = [&](double u0, double n0, double u1, double n1, double z0, double z1) {
    auto p = [&](double u, double n) { return at.face.Translated(at.u * u + at.n * n); };
    return planPrism({p(u0, n0), p(u1, n0), p(u1, n1), p(u0, n1)}, z0, z1, gp_Trsf());
  };
  std::vector<TopoDS_Shape> parts{box(-half, 0, half, s.depth, s.top - s.thickness, s.top)};
  if (s.rail == "wall") {
    const double t = std::min(100.0, std::min(s.depth, s.width / 2) / 2);  // the parapet's thickness
    const double z1 = s.top + s.railHeight;
    parts.push_back(box(-half, s.depth - t, half, s.depth, s.top, z1));
    parts.push_back(box(-half, 0, -half + t, s.depth - t, s.top, z1));
    parts.push_back(box(half - t, 0, half, s.depth - t, s.top, z1));
  } else if (s.rail == "bars") {
    const double b = 50.0;  // top rail and posts, square
    const double z1 = s.top + s.railHeight;
    parts.push_back(box(-half, s.depth - b, half, s.depth, z1 - b, z1));
    parts.push_back(box(-half, 0, -half + b, s.depth - b, z1 - b, z1));
    parts.push_back(box(half - b, 0, half, s.depth - b, z1 - b, z1));
    // Posts: at the corners, at the wall, and no more than 1000 apart along the front.
    const int bays = std::max(1, static_cast<int>(std::ceil((s.width - b) / 1000.0 - 1e-9)));
    for (int i = 0; i <= bays; ++i) {
      const double u0 = -half + (s.width - b) * i / bays;
      parts.push_back(box(u0, s.depth - b, u0 + b, s.depth, s.top, z1 - b));
    }
    for (const double u0 : {-half, half - b}) parts.push_back(box(u0, 0, u0 + b, b, s.top, z1 - b));
  }
  // Posts (docs/167): under the front edge, the outer two at its corners, the others between.
  for (int i = 0; i < s.posts; ++i) {
    const double u0 = -half + (s.width - s.postSize) * i / (s.posts - 1);
    parts.push_back(box(u0, s.depth - s.postSize, u0 + s.postSize, s.depth, postBase, s.top - s.thickness));
  }
  for (const TopoDS_Shape& part : parts)
    if (part.IsNull()) return R::failure("The balcony could not be built");
  if (parts.size() == 1) return parts.front();
  auto all = geom::booleanCombine(geom::BooleanOp::Union, parts);
  if (!all) return R::failure("The balcony could not be built: " + all.error());
  return all.value();
}

nlohmann::json pointsJson(const Poly& p) {
  nlohmann::json out = nlohmann::json::array();
  for (const gp_Pnt& q : p) out.push_back({q.X(), q.Y()});
  return out;
}

std::string balconyText(const Modeler::BalconySpec& s, const BalconyPlace& at, const Bnd_Box& box, double postBase, const BalconyPlan& plan,
                        double within2m) {
  nlohmann::json j = nlohmann::json{{"wrap", s.wrap}, {"wrap_length", s.wrapLength}, {"outline", pointsJson(plan.floor)}, {"counted", pointsJson(plan.counted)},
                        {"plan_area", std::abs(polyArea2(plan.floor)) / 2}, {"within_2m_area", within2m},
                        {"along", s.along}, {"side", s.side >= 0 ? 1 : -1}, {"width", s.width}, {"depth", s.depth},
                        {"top", s.top}, {"thickness", s.thickness}, {"rail_height", s.railHeight}, {"rail", s.rail},
                        {"floor_area", s.floorArea}, {"posts", s.posts}, {"post_size", s.postSize}, {"post_base", postBase},
                        // As made: where it stands out from (for the building area, and to tell whether it was moved by hand).
                        {"face", {at.face.X(), at.face.Y()}}, {"out", {at.n.X(), at.n.Y()}}, {"behind", at.behind},
                        {"min", {box.CornerMin().X(), box.CornerMin().Y(), box.CornerMin().Z()}},
                        {"max", {box.CornerMax().X(), box.CornerMax().Y(), box.CornerMax().Z()}}};
  if (!s.waterproof.empty()) j["waterproof"] = s.waterproof;  // lane persona3a (K-11)
  if (!s.drain.empty()) j["drain"] = s.drain;
  return j.dump();
}
}  // namespace

Result<Modeler::BalconySpec> Modeler::defaultBalcony(const ObjectId& wall) const {
  using R = Result<BalconySpec>;
  const Object* host = document_.find(wall);
  if (!host) return R::failure("Object not found");
  const auto band = wallBand(document_, *host);
  if (!band) return R::failure("A balcony goes on a wall made by the wall tool");
  BalconySpec spec;
  spec.host = wall;
  spec.along = band->length / 2;
  spec.width = std::max(300.0, std::min(spec.width, band->length));
  spec.top = band->z0;
  return spec;
}

Result<std::pair<double, int>> Modeler::balconyNear(const ObjectId& wall, const gp_Pnt& at) const {
  using R = Result<std::pair<double, int>>;
  const Object* host = document_.find(wall);
  if (!host) return R::failure("Object not found");
  const auto band = wallBand(document_, *host);
  if (!band) return R::failure("A balcony goes on a wall made by the wall tool");
  const gp_Vec to(gp_Pnt(band->start.X(), band->start.Y(), 0), gp_Pnt(at.X(), at.Y(), 0));
  const double middle = (band->leftExt - band->right) / 2;  // of the wall's thickness, from its line
  return std::make_pair(std::clamp(to.Dot(gp_Vec(band->dir)), 0.0, band->length), to.Dot(gp_Vec(band->left)) >= middle ? 1 : -1);
}

namespace {
// The balcony of `spec` as an object in world coordinates, without a name.
Result<Object> balconyObject(const Document& document, const Modeler::BalconySpec& spec) {
  using R = Result<Object>;
  if (const Status s = balconySizes(spec); !s) return R::failure(s.message());
  const auto place = balconyPlace(document, spec);
  if (!place) return R::failure(place.error());
  double postBase = 0.0;
  if (spec.posts > 0) {
    const auto base = balconyPostBase(document, spec);
    if (!base) return R::failure("A balcony's posts need a floor below it to stand on");
    postBase = *base;
  }
  const auto plan = balconyPlan(document, spec, place.value());
  if (!plan) return R::failure(plan.error());
  const auto solid = plan->wraps ? wrappedSolid(*plan, spec, postBase) : balconySolid(place.value(), spec, postBase);
  if (!solid) return R::failure(solid.error());
  Object o;
  o.recipe.base = ImportedShape{solid.value(), "balcony"};
  o.attributes["kind"] = "balcony";
  o.attributes["host"] = spec.host;
  // docs/175: the part within 2 m of the wall's centre line (the notice on open balconies).
  double within2m = 0.0;
  {
    const double d2 = std::min(spec.depth, 2000.0 - place->behind);
    if (d2 >= spec.depth - 1e-6) {
      within2m = std::abs(polyArea2(plan->floor)) / 2;
    } else if (d2 > 1e-6) {
      Modeler::BalconySpec near = spec;
      near.depth = d2;
      near.posts = 0;
      if (const auto part = balconyPlan(document, near, place.value())) within2m = std::abs(polyArea2(part->floor)) / 2;
    }
  }
  o.attributes["balcony"] = balconyText(spec, place.value(), geom::exactBounds(solid.value()), postBase, *plan, within2m);
  return o;
}
}  // namespace

Result<ObjectId> Modeler::createBalcony(const BalconySpec& spec) {
  auto made = balconyObject(document_, spec);
  if (!made) return Result<ObjectId>::failure(made.error());
  Object o = std::move(made.value());
  o.name = uniqueName("バルコニー");
  return addObject(std::move(o), "Balcony");
}

Result<Modeler::BalconySpec> Modeler::balconySpec(const ObjectId& id) const {
  using R = Result<BalconySpec>;
  const Object* b = document_.find(id);
  if (!b) return R::failure("Object not found");
  if (attributeOf(*b, "kind") != "balcony") return R::failure("It is not a balcony");
  const nlohmann::json j = nlohmann::json::parse(attributeOf(*b, "balcony"), nullptr, false);
  if (!j.is_object()) return R::failure("Its sizes are not kept: make the balcony again");
  BalconySpec spec;
  spec.host = attributeOf(*b, "host");
  spec.along = j.value("along", 0.0);
  spec.side = j.value("side", 1);
  spec.width = j.value("width", spec.width);
  spec.depth = j.value("depth", spec.depth);
  spec.top = j.value("top", 0.0);
  spec.thickness = j.value("thickness", spec.thickness);
  spec.railHeight = j.value("rail_height", spec.railHeight);
  spec.rail = j.value("rail", spec.rail);
  spec.floorArea = j.value("floor_area", std::string());
  spec.posts = j.value("posts", 0);
  spec.postSize = j.value("post_size", spec.postSize);
  spec.wrap = j.value("wrap", std::string());
  spec.wrapLength = j.value("wrap_length", spec.wrapLength);
  spec.waterproof = j.value("waterproof", std::string());  // lane persona3a (K-11)
  spec.drain = j.value("drain", std::string());
  return spec;
}

Result<Modeler::BalconyParts> Modeler::balconyParts(const ObjectId& id) const {
  using R = Result<BalconyParts>;
  const auto spec = balconySpec(id);
  if (!spec) return R::failure(spec.error());
  const Object* b = document_.find(id);
  const nlohmann::json j = nlohmann::json::parse(attributeOf(*b, "balcony"), nullptr, false);
  const TopoDS_Shape world = document_.worldShape(*b);
  if (world.IsNull() || !j.contains("min") || !j.contains("max")) return R::failure("Its sizes are not kept: make the balcony again");
  const Bnd_Box box = geom::exactBounds(world);
  const gp_Pnt low(j.at("min")[0].get<double>(), j.at("min")[1].get<double>(), j.at("min")[2].get<double>());
  const gp_Pnt high(j.at("max")[0].get<double>(), j.at("max")[1].get<double>(), j.at("max")[2].get<double>());
  if (box.IsVoid() || box.CornerMin().Distance(low) > 0.5 || box.CornerMax().Distance(high) > 0.5)
    return R::failure("The balcony was moved or reshaped by hand");
  // Cut apart by height: the posts below its floor, the floor, the rail above it.
  const double floorBottom = spec->top - spec->thickness, floorTop = spec->top;
  const double far = box.CornerMin().Distance(box.CornerMax()) + 1000.0;
  auto slab = [&](double z0, double z1) -> TopoDS_Shape {
    if (z1 - z0 < 1e-6) return {};
    const gp_Pnt c((box.CornerMin().X() + box.CornerMax().X()) / 2, (box.CornerMin().Y() + box.CornerMax().Y()) / 2, 0);
    const TopoDS_Shape cutter = planPrism({gp_Pnt(c.X() - far, c.Y() - far, 0), gp_Pnt(c.X() + far, c.Y() - far, 0),
                                           gp_Pnt(c.X() + far, c.Y() + far, 0), gp_Pnt(c.X() - far, c.Y() + far, 0)},
                                          z0, z1, gp_Trsf());
    if (cutter.IsNull()) return {};
    const auto part = geom::booleanCombine(geom::BooleanOp::Intersect, {world, cutter});
    if (!part || geom::volume(part.value()) < 1.0) return {};
    return part.value();
  };
  BalconyParts parts;
  parts.floor = slab(floorBottom, floorTop);
  if (parts.floor.IsNull()) return R::failure("The balcony's floor could not be read");
  if (spec->rail != "none") parts.rail = slab(floorTop, box.CornerMax().Z() + 1.0);
  if (spec->posts > 0) parts.posts = slab(box.CornerMin().Z() - 1.0, floorBottom);
  return parts;
}

Result<ObjectId> Modeler::changeBalcony(const ObjectId& id, const BalconySpec& spec) {
  using R = Result<ObjectId>;
  const Object* b = document_.find(id);
  if (!b) return R::failure("Object not found");
  if (attributeOf(*b, "kind") != "balcony") return R::failure("It is not a balcony");
  if (b->locked) return R::failure("'" + b->name + "' is locked");
  if (const Status s = balconySizes(spec); !s) return R::failure(s.message());
  if (const auto place = balconyPlace(document_, spec); !place) return R::failure(place.error());
  const Object was = *b;
  const gp_Trsf inParent = document_.parentTransform(*b).Inverted();  // (it is made in world coordinates)
  const auto made = madeAgain(*this, was, [&] { return createBalcony(spec); });
  if (!made) return R::failure(made.error());
  // Its name, and what else was put on it (its tag, its material, its group: lane fuzz2), stay.
  Object again = *made;
  again.name = was.name;
  again.layer = was.layer;
  again.material = was.material;
  again.color = was.color;
  again.visible = was.visible;
  if (!was.parent.empty() && document_.find(was.parent)) {
    again.parent = was.parent;
    again.transform = inParent;
  }
  for (const auto& [key, value] : was.attributes)
    if (key != "kind" && key != "host" && key != "balcony") again.attributes[key] = value;
  ChangeSet changes(document_);
  changes.modify(again);
  history_.execute(changes.build("Change Balcony"));
  return id;
}

RoomInfo Modeler::roomAt(const gp_Pnt& at) const { return regionInfo(document_, at); }
RoomInfo roomRegionAt(const Document& document, const gp_Pnt& at) { return regionInfo(document, at); }  // lane visual1

std::vector<RoomInfo> Modeler::rooms() const { return roomsIn(document_); }

Modeler::EnclosedArea Modeler::enclosedAt(const Document& document, double floor) {
  EnclosedArea out;
  const StoreyWalls walls = storeyWalls(document, floor);
  out.unreadableWalls = walls.unreadable;
  if (walls.plan.empty()) return out;
  for (const geom::RoomRegion& region : geom::roomRegions(walls.plan).regions) {
    out.area += region.centreArea;
    ++out.regions;
  }
  return out;
}

std::vector<std::vector<gp_Pnt>> Modeler::enclosedOutlines(const Document& document, double floor) {
  std::vector<std::vector<gp_Pnt>> out;
  const StoreyWalls walls = storeyWalls(document, floor);
  if (walls.plan.empty()) return out;
  for (const geom::RoomRegion& region : geom::roomRegions(walls.plan).regions) {
    std::vector<gp_Pnt> outline;
    for (const geom::PlanPoint& p : region.centre) outline.emplace_back(p.x, p.y, 0.0);
    if (outline.size() >= 3) out.push_back(std::move(outline));
  }
  return out;
}

std::vector<std::vector<gp_Pnt>> Modeler::parapetOutlines(const Document& document, double floor) {
  constexpr double kParapet = 1500.0;  // higher ones may be a storey whose roof is not drawn yet: read as before
  std::vector<std::vector<gp_Pnt>> out;
  const StoreyWalls walls = storeyWalls(document, floor);
  if (walls.plan.empty()) return out;
  const auto regions = geom::roomRegions(walls.plan).regions;
  std::vector<int> sides(walls.ids.size(), 0);  // the regions each wall bounds
  for (const auto& r : regions)
    for (const std::size_t w : std::set<std::size_t>(r.walls.begin(), r.walls.end())) ++sides[w];
  std::vector<char> low(regions.size(), 0);
  for (std::size_t i = 0; i < regions.size(); ++i) {
    bool any = false, all = true;
    for (const std::size_t w : regions[i].walls) {
      if (sides[w] > 1) continue;
      const Object* wall = document.find(walls.ids[w]);
      any = true;
      all = all && wall && document.worldBounds(*wall).CornerMax().Z() <= floor + kParapet + 1.0;
    }
    low[i] = any && all;
  }
  // One within a region that is a storey's (a stair behind low walls) is not a roof deck.
  const auto within = [](const auto& ring, const geom::PlanPoint& p) {
    bool in = false;
    for (std::size_t a = 0, b = ring.size() - 1; a < ring.size(); b = a++)
      if ((ring[a].y > p.y) != (ring[b].y > p.y) && p.x < (ring[b].x - ring[a].x) * (p.y - ring[a].y) / (ring[b].y - ring[a].y) + ring[a].x) in = !in;
    return in;
  };
  for (std::size_t i = 0; i < regions.size(); ++i) {
    if (!low[i] || regions[i].centre.size() < 3) continue;
    bool inside = false;
    for (std::size_t j = 0; j < regions.size(); ++j) {
      if (low[j] || regions[j].centre.size() < 3) continue;
      std::size_t in = 0;
      for (const auto& p : regions[i].centre) in += within(regions[j].centre, p) ? 1 : 0;
      inside = inside || in * 2 > regions[i].centre.size();
    }
    if (inside) continue;
    std::vector<gp_Pnt> outline;
    for (const geom::PlanPoint& p : regions[i].centre) outline.emplace_back(p.x, p.y, 0.0);
    out.push_back(std::move(outline));
  }
  return out;
}

std::vector<RoomInfo> Modeler::roomsIn(const Document& document_) {
  // Lane perf7: 40 places ask, every view of a drawing set among them: worked out once while the model stays.
  return document_.kept<std::vector<RoomInfo>>("rooms_in", [&] {
  std::vector<RoomInfo> out;
  std::map<double, StoreyRegions> storeys;
  for (const Object& o : document_.objects()) {
    if (!isRoomMarker(o)) continue;
    const TextNote& note = std::get<TextNote>(o.recipe.base);
    const gp_Pnt at = note.position.Transformed(document_.worldTransform(o));
    // One working-out of the walls per height the markers stand at.
    auto storey = storeys.find(at.Z());
    if (storey == storeys.end()) storey = storeys.emplace(at.Z(), storeyRegions(document_, at.Z())).first;
    RoomInfo info = regionInfo(document_, at, storey->second);
    info.id = o.id;
    info.name = note.text;
    if (info.closed) {
      // Two markers in one region: the later one says so (areas would be counted twice).
      for (const RoomInfo& earlier : out) {
        if (!earlier.closed || earlier.centre.size() != info.centre.size() ||
            std::abs(earlier.centreArea - info.centreArea) > 1e-6 || std::abs(earlier.at.Z() - info.at.Z()) > 1e-6)
          continue;
        bool same = true;
        for (std::size_t i = 0; same && i < info.centre.size(); ++i) same = earlier.centre[i].Distance(info.centre[i]) < 1e-6;
        if (same) info.problem = "Shares its region with room '" + earlier.name + "'";
      }
    }
    out.push_back(std::move(info));
  }
  // Lane refbuild2: the rooms a room_line parts, each other's.
  for (RoomInfo& a : out) {
    if (!a.closed || a.spaceRegions < 2) continue;
    int marked = 1;
    for (const RoomInfo& b : out) {
      if (&b == &a || !b.closed || !b.problem.empty() || b.space != a.space || std::abs(b.at.Z() - a.at.Z()) > 1e-6) continue;
      ++marked;
      RoomInfo::OpenTo to{b.id, b.name, std::nullopt};
      for (const auto& [i, at] : a.edges)
        for (const auto& other : b.edges)
          if (other.first == i && !to.at) to.at = at;
      a.openTo.push_back(std::move(to));
    }
    a.openUnnamed = marked < a.spaceRegions;
  }
  return out;
  });
}

const std::vector<FloorRatioPart>& floorRatioParts() {
  static const std::vector<FloorRatioPart> parts = {
      {"garage", "自動車車庫等", 1.0 / 5, "令 2 条 1 項 4 号イ・3 項 1 号"},
      {"stockpile", "備蓄倉庫", 1.0 / 50, "令 2 条 1 項 4 号ロ・3 項 2 号"},
      {"battery", "蓄電池", 1.0 / 50, "令 2 条 1 項 4 号ハ・3 項 3 号"},
      {"generator", "自家発電設備", 1.0 / 100, "令 2 条 1 項 4 号ニ・3 項 4 号"},
      {"water_tank", "貯水槽", 1.0 / 100, "令 2 条 1 項 4 号ホ・3 項 5 号"},
      {"delivery_box", "宅配ボックス", 1.0 / 100, "令 2 条 1 項 4 号ヘ・3 項 6 号"},
      {"elevator", "エレベーターの昇降路", 0.0, "法 52 条 6 項 1 号・令 135 条の 16"},
      {"common_hall", "共同住宅・老人ホーム等の共用の廊下・階段", 0.0, "法 52 条 6 項 2 号"},
      // docs/166: only where the room is in a basement whose ceiling is 1 m or less over the ground.
      {"basement_dwelling", "地階の住宅・老人ホーム等の部分", 1.0 / 3, "法 52 条 3 項"},
  };
  return parts;
}

RoomFinish roomFinishOf(const Object& marker) {
  RoomFinish out;
  const auto stored = marker.attributes.find("room_finish");
  if (stored == marker.attributes.end()) return out;
  const nlohmann::json j = nlohmann::json::parse(stored->second, nullptr, false);
  if (!j.is_object()) return out;
  out.use = j.value("use", std::string());
  out.floor = j.value("floor", std::string());
  out.wall = j.value("wall", std::string());
  out.ceiling = j.value("ceiling", std::string());
  out.ceilingHeight = j.value("ceiling_height", 0.0);
  out.ratioPart = j.value("ratio_part", std::string());
  if (j.contains("floor_offset") && j.at("floor_offset").is_number()) out.floorOffset = j.at("floor_offset").get<double>();
  out.useCode = j.value("use_code", std::string());
  out.useName = j.value("use_name", std::string());
  out.kind = j.value("kind", std::string());
  out.noCeiling = j.value("no_ceiling", false);  // docs/lanes/smallrules.md
  out.floorBase = j.value("floor_base", std::string());  // lane sheetnotes
  out.wallBase = j.value("wall_base", std::string());
  out.ceilingBase = j.value("ceiling_base", std::string());
  out.skirting = j.value("skirting", std::string());
  out.cornice = j.value("cornice", std::string());
  out.fittings = j.value("fittings", std::string());  // lane hlast
  out.slopedCeiling = j.value("ceiling_shape", std::string()) == "sloped";  // lane nobori4
  return out;
}

const std::vector<RoomKind>& roomKinds() {
  // Order matters for guessing: "浴室・洗面" is a bath, "洗面脱衣室" a washroom, "LDK" has a kitchen.
  static const std::vector<RoomKind> kinds = {
      {"bath", "浴室", true, false, {"浴室", "風呂", "バス", "シャワー"}},
      {"washroom", "洗面所・脱衣室", true, false, {"洗面", "脱衣"}},
      {"kitchen", "台所", true, true, {"台所", "キッチン", "厨房", "LDK", "ＬＤＫ", "DK", "ＤＫ"}},
      {"toilet", "便所", false, false, {"便所", "トイレ", "WC", "ＷＣ"}},
      {"living", "居間・食堂", false, true, {"居間", "リビング", "食堂", "ダイニング", "LD", "ＬＤ"}},
      {"bedroom", "寝室・個室", false, true, {"寝室", "個室", "子供室", "子ども室", "子供部屋", "子ども部屋", "洋室", "和室", "書斎"}},
      {"entrance", "玄関", false, false, {"玄関"}},
      {"hall", "廊下・ホール・階段", false, false, {"廊下", "ホール", "階段"}},
      {"storage", "収納・納戸", false, false, {"納戸", "収納", "物入", "押入", "クローゼット", "WIC", "倉庫"}},
      {"other_habitable", "その他の居室", false, true, {}},
      {"other", "その他の室", false, false, {}},
  };
  return kinds;
}

const RoomKind* findRoomKind(const std::string& code) {
  for (const RoomKind& k : roomKinds())
    if (code == k.code) return &k;
  return nullptr;
}

std::string guessRoomKind(const std::string& name, const std::string& use) {
  for (const RoomKind& k : roomKinds())
    for (const char* word : k.words)
      if (name.find(word) != std::string::npos || use.find(word) != std::string::npos) return k.code;
  return {};
}

namespace {
// Lane houses2: the holes of the floor over a room (a 吹抜け, the stair's): no ceiling there (例題K's 吹抜け was closed by the
// LDK's board: in the sections, the 矩計図 and the 3D view). [x0, y0, x1, y1] in plan. A stair's hole is left to the room that has
// most of it under it: a store under the stair keeps its ceiling.
std::vector<std::array<double, 4>> ceilingHoles(const Document& document, const RoomInfo& room, const std::vector<FloorHole>& holes,
                                                double underside) {
  std::vector<std::array<double, 4>> out;
  bool first = false;
  for (const FloorLevel& l : document.settings().levels) first |= floorLevelStorey(l.name) == 1 && std::abs(l.elevation - room.at.Z()) < 1.0;
  if (!first || room.inner.size() < 3) return out;
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const gp_Pnt& p : room.inner) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
  for (const FloorHole& hole : holes) {
    const auto& h = hole.at;
    const double w = std::min(x1, h[2]) - std::max(x0, h[0]), d = std::min(y1, h[3]) - std::max(y0, h[1]);
    if (w < 100 || d < 100) continue;
    if (hole.stair && w * d < 0.5 * (h[2] - h[0]) * (h[3] - h[1])) continue;
    for (const auto& part : holeWithoutCeiling(document, hole, underside))  // lane housefix1: not the corner a stair does not go through
      if (std::min(x1, part[2]) - std::max(x0, part[0]) > 1 && std::min(y1, part[3]) - std::max(y0, part[1]) > 1) out.push_back(part);
  }
  return out;
}
// Lane fuzz1: the board just made is the one that was there before (`was`, taken away in this same step), at its place in the
// list: what follows the ceiling or names it by its id keeps it when a wall moves.
Command ceilingStays(const Document& document, const ObjectId& made, Object board, const Object& was, std::optional<std::size_t> place) {
  board.id = was.id;
  Command command;
  command.name = "Ceiling";
  command.deltas.push_back({made, *document.find(made), std::nullopt, document.indexOf(made)});
  command.deltas.push_back({board.id, std::nullopt, std::move(board), place});
  return command;
}
}  // namespace

Result<Modeler::Ceilings> Modeler::makeCeilings(const std::vector<ObjectId>& rooms) {
  using R = Result<Ceilings>;
  constexpr double kBoard = 10.0;
  Ceilings out;
  std::vector<RoomInfo> chosen;
  for (const RoomInfo& r : roomsIn(document_))
    if (rooms.empty() || std::find(rooms.begin(), rooms.end(), r.id) != rooms.end()) chosen.push_back(r);
  if (chosen.empty()) return R::failure("No rooms to make ceilings for");
  const std::vector<FloorHole> floorOpen = ceilingFloorHoles(document_);
  bool opened = false;  // a ceiling there was taken away whole: its room is under the hole
  history_.beginGroup("Ceilings");
  for (const RoomInfo& r : chosen) {
    const Object* marker = document_.find(r.id);
    const RoomFinish finish = marker ? roomFinishOf(*marker) : RoomFinish{};
    // Lane nobori4: a sloped ceiling (勾配天井) follows the roofs over the room (doc::slopedCeiling).
    const std::optional<SlopedCeiling> sloped = finish.slopedCeiling ? slopedCeiling(document_, r, finish) : std::nullopt;
    if ((finish.slopedCeiling ? !sloped : finish.ceilingHeight <= 0) || !r.closed || !r.innerKnown || r.inner.size() < 3) {
      out.left.push_back(r.name);
      continue;
    }
    // The ceiling made before for this room goes; only one in this room's storey (a storey copied
    // before docs/186 left the upper ceilings naming the rooms below).
    std::vector<ObjectId> old;
    const double top = sloped ? sloped->floorZ + sloped->highest : ceilingUndersideZ(r.at.Z(), finish.floorOffset, finish.ceilingHeight);
    for (const Object& o : document_.objects()) {
      const auto kind = o.attributes.find("kind"), of = o.attributes.find("room");
      if (kind == o.attributes.end() || kind->second != "ceiling" || of == o.attributes.end() || of->second != r.id) continue;
      const Bnd_Box box = document_.worldBounds(o);
      if (!box.IsVoid() && (box.CornerMin().Z() < r.at.Z() - 1.0 || box.CornerMin().Z() > top + 1000.0)) continue;  // another storey's
      old.push_back(o.id);
    }
    const std::optional<Object> before = old.empty() ? std::nullopt : std::optional<Object>(*document_.find(old.front()));
    const auto place = old.empty() ? std::nullopt : document_.indexOf(old.front());
    if (!old.empty()) {
      if (const Status gone = remove(old); !gone) {
        history_.abortGroup();
        return R::failure(gone.message());
      }
    }
    if (sloped) {  // lane nobori4: one board over every piece, as worked out (not followed when walls move)
      const auto made = importShape(slopedCeilingBoard(*sloped, kBoard), uniqueName("天井"), "sloped_ceiling");
      if (!made) {
        history_.abortGroup();
        return R::failure("The ceiling of '" + r.name + "' could not be made: " + made.error());
      }
      Object board = *document_.find(*made);
      board.attributes["kind"] = "ceiling";
      board.attributes["room"] = r.id;
      board.attributes["ceiling_shape"] = "sloped";
      board.attributes["ceiling_made"] = nlohmann::json{{"sloped", true},
                                                        {"average", std::round(sloped->average)},
                                                        {"lowest", std::round(sloped->lowest)},
                                                        {"highest", std::round(sloped->highest)},
                                                        {"volume", std::round(sloped->volume / 1e6)}}
                                             .dump();
      if (before) {
        keepWhatWasPutOn(*before, board);  // lane fuzz2: its insulation, a material, a tag
        history_.execute(ceilingStays(document_, *made, std::move(board), *before, place));
        out.made.push_back(before->id);
        continue;
      }
      ChangeSet changes(document_);
      changes.modify(board);
      history_.execute(changes.build("Ceiling"));
      out.made.push_back(*made);
      continue;
    }
    const double underside = ceilingUndersideZ(r.at.Z(), finish.floorOffset, finish.ceilingHeight);
    std::vector<gp_Pnt> outline;
    for (const gp_Pnt& p : r.inner) outline.emplace_back(p.X(), p.Y(), 0.0);
    // Lane housemerge1: looked at before the board is made: it is a slab until it is named a ceiling, and was read as the floor above.
    const auto holes = ceilingHoles(document_, r, floorOpen, underside);
    const auto made = createSlab(outline, underside + kBoard, kBoard);
    if (!made) {
      history_.abortGroup();
      return R::failure("The ceiling of '" + r.name + "' could not be made: " + made.error());
    }
    ObjectId madeId = *made;
    double openVolume = 0.0;
    if (!holes.empty()) {
      const TopoDS_Shape whole = document_.worldShape(*document_.find(madeId));
      std::vector<TopoDS_Shape> parts{whole};
      for (const auto& h : holes)
        parts.push_back(BRepPrimAPI_MakeBox(gp_Pnt(h[0], h[1], underside - 100), gp_Pnt(h[2], h[3], underside + kBoard + 100)).Shape());
      const auto cut = geom::booleanCombine(geom::BooleanOp::Subtract, parts);
      const double left = cut ? geom::volume(*cut) : 0.0;
      openVolume = geom::volume(whole) - left;  // nothing left of it: no shape
      if (openVolume > 1e3) {  // some of the room is under the hole
        if (const Status gone = remove({madeId}); !gone) {
          history_.abortGroup();
          return R::failure(gone.message());
        }
        if (left < 1e5) {  // all of it
          opened = opened || !old.empty();
          out.left.push_back(r.name);
          continue;
        }
        const auto open = importShape(*cut, uniqueName("天井"), "ceiling");
        if (!open) {
          history_.abortGroup();
          return R::failure("The ceiling of '" + r.name + "' could not be made: " + open.error());
        }
        madeId = *open;
      }
    }
    Object board = *document_.find(madeId);
    board.name = uniqueName("天井");
    board.attributes["kind"] = "ceiling";
    board.attributes["room"] = r.id;
    board.attributes.erase("top_level");
    // What it was made as (docs/142): followed while it is still that.
    nlohmann::json made_ = {{"underside", underside}, {"outline", nlohmann::json::array()}};
    for (const gp_Pnt& p : outline) made_["outline"].push_back({p.X(), p.Y()});
    if (!holes.empty()) made_["holes"] = holes;  // as looked at, also when none of the room was under them (codereview3)
    if (openVolume > 1e3) made_["open_volume"] = openVolume;
    board.attributes["ceiling_made"] = made_.dump();
    if (before) {
      keepWhatWasPutOn(*before, board);
      history_.execute(ceilingStays(document_, madeId, std::move(board), *before, place));
      out.made.push_back(before->id);
      continue;
    }
    ChangeSet changes(document_);
    changes.modify(board);
    history_.execute(changes.build("Ceiling"));
    out.made.push_back(madeId);
  }
  if (out.made.empty() && !opened) {
    history_.abortGroup();
    return R::failure("No room has a ceiling height and an outline within its walls (nothing was changed)");
  }
  history_.endGroup();
  return out;
}

// Lane stairfix1: a slab opened for a stair goes with the frame's hole over it, when a step changed the frame or the stair.
void Modeler::followStairHoles(const Command& step) {
  const bool relevant = std::any_of(step.deltas.begin(), step.deltas.end(), [](const ObjectDelta& d) {
    for (const auto* o : {d.before ? &*d.before : nullptr, d.after ? &*d.after : nullptr}) {
      if (!o) continue;
      const auto* group = std::get_if<GroupNode>(&o->recipe.base);
      if (attributeOf(*o, "kind") == "stair" || (group && !group->constructionFrame.empty())) return true;
    }
    return false;
  });
  if (!relevant) return;
  ChangeSet changes(document_);
  bool any = false;
  for (const Object& o : document_.objects()) {
    if (o.locked || attributeOf(o, "kind") != "slab") continue;
    Object slab = o;
    bool differs = false;
    for (const ObjectId& stairId : stairsOpening(o)) {
      const Object* stair = document_.find(stairId);
      if (!stair) continue;
      auto hole = stairHole(document_, slab, *stair);
      if (!hole || !stairHoleDiffers(slab, stairId, *hole)) continue;
      differs |= setStairHole(slab, stairId, std::move(hole));
    }
    if (!differs || !rebuild(slab, document_.regenContext()) || slab.shape.IsNull()) continue;
    changes.modify(slab);
    any = true;
  }
  if (!any) return;
  followingCeilings_ = true;
  const bool wasAmending = history_.amending();
  history_.beginAmend();  // into the step just recorded
  history_.execute(changes.build("Open Floor For Stair"));
  if (!wasAmending) history_.endAmend();
  followingCeilings_ = false;
}

void Modeler::followCeilings(const Command& step) {
  if (followingCeilings_) return;
  followStairHoles(step);
  // Only a step that changed walls or rooms (or their finishes) moves ceilings.
  bool relevant = false;
  for (const ObjectDelta& d : step.deltas) {
    for (const auto* o : {d.before ? &*d.before : nullptr, d.after ? &*d.after : nullptr}) {
      if (!o) continue;
      const std::string kind = attributeOf(*o, "kind");
      // lane nobori4: a sloped ceiling follows the roofs and the 登り梁 too
      // lane codereview3: and the holes of the floor over it (a stair; the frame's floor_openings, by the grid's lines)
      relevant |= kind == "wall" || isRoomMarker(*o) || kind == "roof" || kind == "sloped_beam" || kind == "stair";
      const auto* group = std::get_if<GroupNode>(&o->recipe.base);
      relevant |= group && (group->grid || !group->constructionFrame.empty());
    }
    if (relevant) break;
  }
  if (!relevant) return;
  // Canopies still as made (docs/148) go with their opening: made again over it as it is now.
  struct Canopy {
    ObjectId id, host;
    std::size_t index = 0;
    CanopySpec spec;
  };
  std::vector<Canopy> canopies;
  for (const Object& o : document_.objects()) {
    if (attributeOf(o, "kind") != "canopy" || o.locked) continue;
    const nlohmann::json c = nlohmann::json::parse(attributeOf(o, "canopy"), nullptr, false);
    if (!c.is_object() || !c.contains("top") || !c.contains("face")) continue;  // made before docs/148
    const std::string host = attributeOf(o, "host"), openingId = attributeOf(o, "opening");
    const auto list = openings(host);
    if (!list) continue;
    const auto op = std::find_if(list->begin(), list->end(), [&](const OpeningInfo& x) { return x.id == openingId; });
    if (op == list->end() || std::abs(op->normal.Z()) > 1e-6) continue;  // the opening is gone: it stays
    CanopySpec spec;
    spec.depth = c.value("depth", spec.depth);
    spec.thickness = c.value("thickness", spec.thickness);
    spec.extra = c.value("extra", spec.extra);
    spec.above = c.value("above", spec.above);
    // As made: its bounds those of the board it was made as.
    const gp_Pnt face(c.at("face")[0].get<double>(), c.at("face")[1].get<double>(), 0);
    const gp_Vec n(c.at("out")[0].get<double>(), c.at("out")[1].get<double>(), 0), u = gp_Vec(0, 0, 1).Crossed(n);
    const double half = c.value("width", 0.0) / 2, top = c.value("top", 0.0);
    Bnd_Box was;
    for (const gp_Pnt& p : {face.Translated(u * -half), face.Translated(u * half), face.Translated(u * half + n * spec.depth),
                            face.Translated(u * -half + n * spec.depth)}) {
      was.Add(gp_Pnt(p.X(), p.Y(), top));
      was.Add(gp_Pnt(p.X(), p.Y(), top - spec.thickness));
    }
    const TopoDS_Shape shape = document_.worldShape(o);
    if (shape.IsNull()) continue;
    const Bnd_Box now = geom::exactBounds(shape);
    if (now.IsVoid() || now.CornerMin().Distance(was.CornerMin()) > 0.5 || now.CornerMax().Distance(was.CornerMax()) > 0.5) continue;
    // Where it would be now.
    const gp_Pnt to(op->center.X(), op->center.Y(), 0);
    const double topNow = op->bottom + op->height + spec.above + spec.thickness;
    const bool moved = to.Distance(face) > 0.5 || std::abs(topNow - top) > 0.5 || std::abs(op->width / 2 + spec.extra - half) > 0.5 ||
                       gp_Vec(op->normal.X(), op->normal.Y(), 0).Angle(n) > 1e-6;
    if (moved) canopies.push_back({o.id, host, op->index, spec});
  }
  if (!canopies.empty()) {
    followingCeilings_ = true;
    const bool wasAmending = history_.amending();
    history_.beginAmend();
    history_.beginGroup("Canopies Follow");
    bool ok = true;
    for (const Canopy& c : canopies) {
      const Object was = *document_.find(c.id);
      const auto made = madeAgain(*this, was, [&] { return makeCanopy(c.host, c.index, c.spec); });
      if (!made) {
        ok = false;
        break;
      }
      Object again = *made;
      keepWhatWasPutOn(was, again);
      ChangeSet changes(document_);
      changes.modify(again);
      history_.execute(changes.build("Canopies Follow"));
    }
    if (ok) history_.endGroup();
    else history_.abortGroup();  // as they were
    if (!wasAmending) history_.endAmend();
    followingCeilings_ = false;
  }
  // Balconies still as made (docs/163) go with their wall: made again on it as it is now.
  {
    std::vector<std::pair<ObjectId, BalconySpec>> balconies;
    for (const Object& o : document_.objects()) {
      if (attributeOf(o, "kind") != "balcony" || o.locked) continue;
      const auto spec = balconySpec(o.id);
      const nlohmann::json j = nlohmann::json::parse(attributeOf(o, "balcony"), nullptr, false);
      if (!spec || !j.is_object() || !j.contains("face") || !j.contains("min") || !j.contains("max")) continue;
      BalconySpec now = *spec;
      const Object* host = document_.find(now.host);
      const auto band = host ? wallBand(document_, *host) : std::nullopt;
      if (!band) continue;  // its wall is gone, or no longer read as a wall: it stays
      now.along = std::clamp(now.along, 0.0, band->length);
      const auto place = balconyPlace(document_, now);
      if (!place) continue;
      const gp_Pnt face(j.at("face")[0].get<double>(), j.at("face")[1].get<double>(), 0);
      const gp_Vec out(j.at("out")[0].get<double>(), j.at("out")[1].get<double>(), 0);
      if (j.contains("outline") && j.at("outline").is_array()) {
        // docs/168: as it would be made now (round a corner: the other wall counts too).
        const auto plan = balconyPlan(document_, now, *place);
        if (!plan) continue;  // no longer makes a balcony there: it stays
        bool same = plan->floor.size() == j.at("outline").size() && std::abs(place->behind - j.value("behind", 0.0)) <= 0.5;
        for (std::size_t k = 0; same && k < plan->floor.size(); ++k)
          same = plan->floor[k].Distance(gp_Pnt(j.at("outline")[k][0].get<double>(), j.at("outline")[k][1].get<double>(), 0)) <= 0.5;
        if (same) continue;
      } else if (place->face.Distance(face) <= 0.5 && place->n.Angle(out) <= 1e-6 && std::abs(place->behind - j.value("behind", 0.0)) <= 0.5) {
        continue;
      }
      // As made: its bounds those it was made with.
      const TopoDS_Shape shape = document_.worldShape(o);
      if (shape.IsNull()) continue;
      const Bnd_Box box = geom::exactBounds(shape);
      const gp_Pnt low(j.at("min")[0].get<double>(), j.at("min")[1].get<double>(), j.at("min")[2].get<double>());
      const gp_Pnt high(j.at("max")[0].get<double>(), j.at("max")[1].get<double>(), j.at("max")[2].get<double>());
      if (box.IsVoid() || box.CornerMin().Distance(low) > 0.5 || box.CornerMax().Distance(high) > 0.5) continue;
      balconies.push_back({o.id, now});
    }
    if (!balconies.empty()) {
      followingCeilings_ = true;
      const bool wasAmending = history_.amending();
      history_.beginAmend();
      history_.beginGroup("Balconies Follow");
      bool ok = true;
      for (const auto& [id, spec] : balconies) ok = ok && changeBalcony(id, spec);
      if (ok) history_.endGroup();
      else history_.abortGroup();  // as they were
      if (!wasAmending) history_.endAmend();
      followingCeilings_ = false;
    }
  }
  struct Follow {
    ObjectId ceiling;
    RoomInfo room;
    double underside = 0.0;
  };
  std::vector<Follow> follow;
  std::optional<std::vector<RoomInfo>> rooms;
  std::optional<std::vector<FloorHole>> floorOpen;
  for (const Object& o : document_.objects()) {
    if (attributeOf(o, "kind") != "ceiling" || o.locked) continue;
    const nlohmann::json made = nlohmann::json::parse(attributeOf(o, "ceiling_made"), nullptr, false);
    if (made.is_object() && made.value("sloped", false)) {  // lane nobori4: a sloped ceiling, made again when it differs
      if (!rooms) rooms = roomsIn(document_);
      const std::string roomId = attributeOf(o, "room");
      const auto r = std::find_if(rooms->begin(), rooms->end(), [&](const RoomInfo& x) { return x.id == roomId; });
      if (r == rooms->end() || !r->closed || !r->innerKnown || r->inner.size() < 3) continue;
      const Object* marker = document_.find(r->id);
      const RoomFinish finish = marker ? roomFinishOf(*marker) : RoomFinish{};
      if (!finish.slopedCeiling) {
        if (finish.ceilingHeight > 0) follow.push_back({o.id, *r, ceilingUndersideZ(r->at.Z(), finish.floorOffset, finish.ceilingHeight)});  // flat again
        continue;
      }
      const auto now = slopedCeiling(document_, *r, finish);
      if (!now) continue;  // no roof over it now: it stays
      if (std::abs(std::round(now->average) - made.value("average", 0.0)) > 0.5 ||
          std::abs(std::round(now->lowest) - made.value("lowest", 0.0)) > 0.5 ||
          std::abs(std::round(now->highest) - made.value("highest", 0.0)) > 0.5 ||
          std::abs(std::round(now->volume / 1e6) - made.value("volume", 0.0)) > 0.5)
        follow.push_back({o.id, *r, 0.0});
      continue;
    }
    if (!made.is_object() || !made.contains("outline")) continue;  // made before docs/142, or not by makeCeilings
    // Still as made: its plan bounds, height and volume those of the outline it was made over.
    const double underside = made.value("underside", 0.0);
    std::vector<gp_Pnt> was;
    for (const auto& p : made.at("outline")) was.emplace_back(p.at(0).get<double>(), p.at(1).get<double>(), 0.0);
    if (was.size() < 3) continue;
    double twice = 0.0, x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
    for (std::size_t i = 0; i < was.size(); ++i) {
      const gp_Pnt &p = was[i], &q = was[(i + 1) % was.size()];
      twice += p.X() * q.Y() - q.X() * p.Y();
      x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
    }
    const TopoDS_Shape shape = document_.worldShape(o);
    if (shape.IsNull()) continue;
    const Bnd_Box box = geom::exactBounds(shape);
    if (box.IsVoid()) continue;
    const bool asMade = std::abs(box.CornerMin().Z() - underside) < 0.5 && std::abs(box.CornerMax().Z() - underside - 10.0) < 0.5 &&
                        // lane houses2: with a part open under a hole of the floor above, its bounds may be less than the outline's
                        (made.contains("holes") || (std::abs(box.CornerMin().X() - x0) < 0.5 && std::abs(box.CornerMax().X() - x1) < 0.5 &&
                                                    std::abs(box.CornerMin().Y() - y0) < 0.5 && std::abs(box.CornerMax().Y() - y1) < 0.5)) &&
                        std::abs(geom::volume(shape) + made.value("open_volume", 0.0) - std::abs(twice) / 2 * 10.0) < 1.0 + 1e-6 * std::abs(twice);
    if (!asMade) continue;  // changed by hand: it stays
    if (!rooms) rooms = roomsIn(document_);
    const std::string roomId = attributeOf(o, "room");
    const auto r = std::find_if(rooms->begin(), rooms->end(), [&](const RoomInfo& x) { return x.id == roomId; });
    if (r == rooms->end() || !r->closed || !r->innerKnown || r->inner.size() < 3) continue;  // nothing to follow: stays
    const Object* marker = document_.find(r->id);
    const RoomFinish finish = marker ? roomFinishOf(*marker) : RoomFinish{};
    if (finish.slopedCeiling) {  // lane nobori4: chosen to follow the roof: made again as a sloped one
      if (slopedCeiling(document_, *r, finish)) follow.push_back({o.id, *r, 0.0});
      continue;
    }
    if (finish.ceilingHeight <= 0) continue;
    const double now = ceilingUndersideZ(r->at.Z(), finish.floorOffset, finish.ceilingHeight);
    bool same = std::abs(now - underside) < 0.5 && r->inner.size() == was.size();
    for (std::size_t i = 0; same && i < was.size(); ++i)
      same = std::hypot(r->inner[i].X() - was[i].X(), r->inner[i].Y() - was[i].Y()) < 0.5;
    if (same) {  // lane codereview3: a hole of the floor above opened, moved or closed since
      if (!floorOpen) floorOpen = ceilingFloorHoles(document_);
      const auto open = ceilingHoles(document_, *r, *floorOpen, now);
      const nlohmann::json before = made.value("holes", nlohmann::json::array());
      same = before.is_array() && before.size() == open.size();
      for (std::size_t i = 0; same && i < open.size(); ++i)
        for (std::size_t k = 0; same && k < 4; ++k)
          same = before[i].is_array() && before[i].size() == 4 && before[i][k].is_number() && std::abs(before[i][k].get<double>() - open[i][k]) < 0.5;
    }
    if (!same) follow.push_back({o.id, *r, now});
  }
  if (follow.empty()) return;
  followingCeilings_ = true;
  const bool wasAmending = history_.amending();
  history_.beginAmend();  // into the step just recorded
  std::vector<ObjectId> rooms_;
  for (const Follow& f : follow) rooms_.push_back(f.room.id);
  const auto remade = makeCeilings(rooms_);
  (void)remade;  // a room that cannot have one now keeps the board it had (makeCeilings leaves it)
  if (!wasAmending) history_.endAmend();
  followingCeilings_ = false;
}

Status Modeler::setRoomFinish(const ObjectId& room, const RoomFinish& finish) {
  const Object* marker = document_.find(room);
  if (!marker || !isRoomMarker(*marker)) return Status::failure("Not a room made by the room tool");
  if (marker->locked) return Status::failure("The object is locked");
  for (const std::string* word : {&finish.use, &finish.floor, &finish.wall, &finish.ceiling, &finish.floorBase, &finish.wallBase,
                                  &finish.ceilingBase, &finish.skirting, &finish.cornice, &finish.fittings}) {
    if (word->size() > 180) return Status::failure("A finish is at most 60 characters");
    if (word->find_first_of("\r\n") != std::string::npos) return Status::failure("A finish is one line");
  }
  if (!std::isfinite(finish.ceilingHeight) || finish.ceilingHeight < 0 ||
      (finish.ceilingHeight > 0 && (finish.ceilingHeight < 1000 || finish.ceilingHeight > 10000)))
    return Status::failure("A ceiling height is 1000 to 10000 (or 0: not given)");
  if (finish.floorOffset && (!std::isfinite(*finish.floorOffset) || std::abs(*finish.floorOffset) > 5000))
    return Status::failure("A room's floor is within 5000 mm of its storey's FL");
  if (!finish.useCode.empty() && (finish.useCode.size() != 5 ||
                                  finish.useCode.find_first_not_of("0123456789") != std::string::npos))
    return Status::failure("A room's use code is the form's five digits (e.g. 08010)");
  if (finish.useName.size() > 120 || finish.useName.find_first_of("\r\n") != std::string::npos)
    return Status::failure("A room's use name is one line of at most 40 characters");
  if (finish.useCode.empty() != finish.useName.empty())
    return Status::failure("A room's use needs both its code and its name");
  if (!finish.kind.empty() && !findRoomKind(finish.kind))  // A3-5 (docs/lanes/energy2.md)
    return Status::failure("A room's kind is one of the listed codes (bath, washroom, kitchen, toilet, living, bedroom, "
                           "entrance, hall, storage, other_habitable, other)");
  if (!finish.ratioPart.empty()) {
    bool known = false;
    for (const FloorRatioPart& part : floorRatioParts()) known = known || finish.ratioPart == part.code;
    if (!known) return Status::failure("A room's part for the floor area ratio is one of the listed codes");
  }
  if (finish.noCeiling && finish.ceilingHeight > 0)  // docs/lanes/smallrules.md
    return Status::failure("A room with no ceiling has no ceiling height (take the height away first)");
  if (finish.noCeiling && finish.slopedCeiling)  // lane nobori4
    return Status::failure("天井なしの室に勾配天井は張れません（天井なしを外してから選びます）");
  Object object = *marker;
  if (finish.empty()) {
    object.attributes.erase("room_finish");
  } else {
    nlohmann::json j = nlohmann::json::object();
    if (!finish.use.empty()) j["use"] = finish.use;
    if (!finish.floor.empty()) j["floor"] = finish.floor;
    if (!finish.wall.empty()) j["wall"] = finish.wall;
    if (!finish.ceiling.empty()) j["ceiling"] = finish.ceiling;
    if (finish.ceilingHeight > 0) j["ceiling_height"] = finish.ceilingHeight;
    if (!finish.ratioPart.empty()) j["ratio_part"] = finish.ratioPart;
    if (finish.floorOffset) j["floor_offset"] = *finish.floorOffset;
    if (!finish.useCode.empty()) j["use_code"] = finish.useCode;
    if (!finish.useName.empty()) j["use_name"] = finish.useName;
    if (!finish.kind.empty()) j["kind"] = finish.kind;
    if (finish.noCeiling) j["no_ceiling"] = true;  // docs/lanes/smallrules.md
    if (finish.slopedCeiling) j["ceiling_shape"] = "sloped";  // lane nobori4
    using Word = std::pair<const char*, const std::string*>;  // lane sheetnotes
    const Word words[] = {{"floor_base", &finish.floorBase}, {"wall_base", &finish.wallBase}, {"ceiling_base", &finish.ceilingBase},
                          {"skirting", &finish.skirting}, {"cornice", &finish.cornice}, {"fittings", &finish.fittings}};
    for (const auto& [key, word] : words)
      if (!word->empty()) j[key] = *word;
    object.attributes["room_finish"] = j.dump();
  }
  ChangeSet changes(document_);
  changes.modify(object);
  history_.execute(changes.build("Room Finish"));
  return Status::success();
}

Result<ObjectId> Modeler::createRoom(const gp_Pnt& at, const std::string& name) {
  using R = Result<ObjectId>;
  if (name.empty()) return R::failure("A room needs a name");
  const RoomInfo region = roomAt(at);
  if (!region.closed) return R::failure(region.problem + " (nothing was closed or added)");
  for (const RoomInfo& other : rooms()) {
    if (!other.closed || std::abs(other.at.Z() - at.Z()) > 1e-6 || other.centre.size() != region.centre.size()) continue;
    bool same = std::abs(other.centreArea - region.centreArea) < 1e-6;
    for (std::size_t i = 0; same && i < region.centre.size(); ++i) same = other.centre[i].Distance(region.centre[i]) < 1e-6;
    if (same) return R::failure("Room '" + other.name + "' is already here");
  }
  Object o;
  o.name = uniqueName("室");
  o.layer = "Annotations";
  o.recipe.base = TextNote{at, std::nullopt, name};
  o.attributes["kind"] = "room";
  return addObject(std::move(o), "Room");
}

Result<Modeler::RoomDivision> Modeler::divideRoom(const std::vector<gp_Pnt>& points, const std::string& name,
                                                  const std::optional<gp_Pnt>& at) {
  using R = Result<RoomDivision>;
  if (points.size() < 2) return R::failure("室を分ける線は、2 点以上です");
  const double floor = points.front().Z();
  for (std::size_t k = 0; k < points.size(); ++k) {
    if (std::abs(points[k].Z() - floor) > 1e-6) return R::failure("室を分ける線は、1 つの床の高さに引きます");
    if (k > 0 && points[k].Distance(points[k - 1]) < tolerance::kMinDimension) return R::failure("室を分ける線の点が重なっています");
  }
  const std::size_t before = storeyRegions(document_, floor).regions.regions.size();
  if (before == 0) return R::failure("この高さに、壁で囲まれた所がありません");
  // A line on from the end of a wing wall is pointed at the corner of its end, half its thickness off its line: put on the
  // line, both ends together (a straight line stays parallel to the walls).
  std::vector<gp_Pnt> at3 = points;
  if (points.size() == 2) {
    const double dx = points[1].X() - points[0].X(), dy = points[1].Y() - points[0].Y(), len = std::hypot(dx, dy);
    for (const auto& w : storeyWalls(document_, floor).plan) {
      const double wx = w.b.x - w.a.x, wy = w.b.y - w.a.y, wl = std::hypot(wx, wy);
      if (wl < 1.0 || std::abs(wx * dy - wy * dx) > 1e-3 * wl * len) continue;
      bool moved = false;
      for (const auto& end : {w.a, w.b})
        for (const gp_Pnt& p : points) {
          if (std::hypot(p.X() - end.x, p.Y() - end.y) > w.left + w.right + 1.0) continue;
          const double off = ((end.x - p.X()) * -dy + (end.y - p.Y()) * dx) / len;
          at3[0].SetCoord(points[0].X() - dy / len * off, points[0].Y() + dx / len * off, floor);
          at3[1].SetCoord(points[1].X() - dy / len * off, points[1].Y() + dx / len * off, floor);
          at3[&p == &points[0] ? 0 : 1].SetCoord(end.x, end.y, floor);
          moved = true;
        }
      if (moved) break;
    }
  }
  history_.beginGroup("Divide Room");
  const auto fail = [&](const std::string& why) {
    history_.abortGroup();
    return R::failure(why);
  };
  Object o;
  o.name = uniqueName("室の線");
  o.layer = "Annotations";
  o.recipe.base = PolylineCurve{at3};
  o.attributes["kind"] = "room_line";
  const auto line = addObject(std::move(o), "Divide Room");
  if (!line) return fail(line.error());
  RoomDivision out;
  out.line = *line;
  const StoreyRegions storey = storeyRegions(document_, floor);
  const auto& regions = storey.regions.regions;
  std::size_t kept = 0;
  std::set<std::size_t> beside;
  for (std::size_t i = storey.lineFrom; i < storey.walls.ids.size(); ++i) {
    if (storey.walls.ids[i] != *line) continue;
    ++kept;
    for (std::size_t r = 0; r < regions.size(); ++r)
      if (std::find(regions[r].walls.begin(), regions[r].walls.end(), i) != regions[r].walls.end()) beside.insert(r);
  }
  if (kept + 1 < points.size() || regions.size() <= before)
    return fail("この線では室が分かれません。壁から壁（または、ほかの室の線）まで引きます");
  std::set<std::size_t> marked;
  for (const RoomInfo& room : roomsIn(document_))
    if (room.closed && std::abs(room.at.Z() - floor) < 1e-6)
      if (const auto r = geom::regionAt(storey.regions, {room.at.X(), room.at.Y()})) marked.insert(*r);
  // A point well inside a part: the one furthest from its outline on a grid over it.
  const auto inside = [&](std::size_t r) {
    const auto& ring = regions[r].centre;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300, best = -1;
    for (const auto& p : ring) x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
    gp_Pnt found(ring[0].x, ring[0].y, floor);
    for (int i = 1; i < 24; ++i)
      for (int j = 1; j < 24; ++j) {
        const geom::PlanPoint p{x0 + (x1 - x0) * i / 24, y0 + (y1 - y0) * j / 24};
        const auto in = geom::regionAt(storey.regions, p);
        if (!in || *in != r) continue;
        double near2 = 1e300;
        for (std::size_t k = 0; k < ring.size(); ++k) {
          const auto& a = ring[k];
          const auto& b = ring[(k + 1) % ring.size()];
          const double dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
          const double t = len2 < 1e-9 ? 0.0 : std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / len2, 0.0, 1.0);
          near2 = std::min(near2, std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy));
        }
        if (near2 > best + 1e-6) best = near2, found = gp_Pnt(p.x, p.y, floor);
      }
    return found;
  };
  std::vector<std::size_t> open;
  for (const std::size_t r : beside)
    if (!marked.count(r)) open.push_back(r);
  if (!name.empty()) {
    std::optional<gp_Pnt> where;
    if (at) where = gp_Pnt(at->X(), at->Y(), floor);
    else if (open.size() == 1) where = inside(open.front());
    if (!where)
      return fail(open.empty() ? "線の両側に、もう室があります（室名は室の印で直します）" : "室名を付ける側が決まりません。その側の点（at）を渡します");
    const auto room = createRoom(*where, name);
    if (!room) return fail(room.error());
    out.room = *room;
    if (const auto r = geom::regionAt(storey.regions, {where->X(), where->Y()})) open.erase(std::remove(open.begin(), open.end(), *r), open.end());
  }
  for (const std::size_t r : open) out.unnamed.push_back(inside(r));
  history_.endGroup();
  return out;
}

Status Modeler::attachToLevels(const std::vector<ObjectId>& ids, std::optional<std::string> base,
                               std::optional<std::string> top) {
  if (ids.empty()) return Status::failure("Nothing selected");
  if (!base && !top) return Status::failure("Give a base or a top level");
  const std::vector<FloorLevel>& levels = document_.settings().levels;
  auto resolve = [&](const std::string& text) -> const FloorLevel* {
    for (const FloorLevel& l : levels)
      if (l.id == text) return &l;
    for (const FloorLevel& l : levels)
      if (l.name == text) return &l;
    return nullptr;
  };
  const FloorLevel* baseLevel = base && !base->empty() ? resolve(*base) : nullptr;
  const FloorLevel* topLevel = top && !top->empty() ? resolve(*top) : nullptr;
  if (base && !base->empty() && !baseLevel) return Status::failure("No level '" + *base + "'");
  if (top && !top->empty() && !topLevel) return Status::failure("No level '" + *top + "'");
  ChangeSet changes(document_);
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    if (current->locked) return Status::failure("'" + current->name + "' is locked");
    const std::string kind = attributeText(*current, "kind");
    if (kind != "wall" && kind != "slab")
      return Status::failure("'" + current->name + "' is not a wall or a slab made by those tools");
    if (kind == "slab" && base && !base->empty())
      return Status::failure("A slab lies with its top on a level: give 'top'");
    const Bnd_Box box = geom::exactBounds(document_.worldShape(*current));
    if (box.IsVoid()) return Status::failure("'" + current->name + "' has no shape");
    double z0 = box.CornerMin().Z();
    const double z1 = box.CornerMax().Z();
    if (current->attributes.count(kSillSkirt))  // lane fuzz2: its foot, not that of the layers over the 土台
      if (const auto band = wallBand(document_, *current)) z0 = band->start.Z();
    if (topLevel && current->attributes.count(kTopRoof))
      return Status::failure("'" + current->name + "' stands up to a roof: release it first (release_walls_from_roof)");
    Object o = *current;
    auto set = [&](const char* key, const std::optional<std::string>& value, const FloorLevel* level) {
      if (!value) return;
      if (level) o.attributes[key] = level->id;
      else o.attributes.erase(key);
    };
    set(kBaseLevel, base, baseLevel);
    set(kTopLevel, top, topLevel);
    const double dBase = baseLevel ? baseLevel->elevation - z0 : 0.0;
    // The top goes to its new level; one staying on a level stays where it is; a free one
    // goes with the foot.
    const double dTop = topLevel ? topLevel->elevation - z1 : o.attributes.count(kTopLevel) ? 0.0 : dBase;
    if (!shiftOnLevels(document_, *current, o, dBase, dTop, document_.regenContext()))
      return Status::failure("'" + current->name + "' cannot be put on those levels: its top would not be above its "
                             "foot, or it is no longer the wall its tool made (nothing was changed)");
    changes.modify(o);
  }
  // Lane gui3 (hands-on report 2-2): the walls' corner pieces (mitres, T joints) made again to their new height, in the
  // same step (they stayed at the old top, standing 100 above the 2FL).
  refitWallsToRoofs(document_, changes, document_.regenContext());  // (lane fuzz2: and up to their roofs)
  followUp(document_, changes);
  history_.execute(changes.build("Attach To Levels"));
  return Status::success();
}

Result<std::vector<ObjectId>> Modeler::setWallType(const std::vector<ObjectId>& ids, const std::string& typeId,
                                                  double core, const std::string& outside) {
  using R = Result<std::vector<ObjectId>>;
  const auto type = construction::wallType(typeId, core);
  if (!type) return R::failure(type.error());
  if (outside != "auto" && outside != "left" && outside != "right" && outside != "flip")
    return R::failure("outside: auto, left, right or flip");
  if (ids.empty()) return R::failure("Choose the walls to change");
  // Every wall of the model (neighbours are fitted again too).
  std::vector<WallBand> walls;
  std::map<ObjectId, std::size_t> at;
  for (const Object& o : document_.objects())
    if (auto w = wallBand(document_, o)) {
      at[o.id] = walls.size();
      walls.push_back(std::move(*w));
    }
  std::set<std::size_t> targets;
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o) return R::failure("Object not found");
    if (o->locked) return R::failure("'" + o->name + "' is locked");  // lane fuzz2, as the other wall commands
    const auto it = at.find(id);
    if (it == at.end())
      return R::failure("'" + o->name + "' is not a wall drawn as a band (kind = wall, pushed up, not edited since)");
    targets.insert(it->second);
  }
  // Which side is outside.
  auto middle = [&](const std::set<std::size_t>& of) {
    gp_XYZ sum(0, 0, 0);
    for (std::size_t i : of) sum += walls[i].start.Translated(gp_Vec(walls[i].dir) * (walls[i].length / 2)).XYZ();
    return gp_Pnt(sum / static_cast<double>(of.size()));
  };
  std::set<std::size_t> everything;
  for (std::size_t i = 0; i < walls.size(); ++i) everything.insert(i);
  const gp_Pnt centre = middle(targets.size() > 1 ? targets : everything);
  std::map<std::size_t, std::pair<double, double>> before;  // index -> (right, left) as they were
  std::map<std::size_t, bool> outsideRight;
  for (std::size_t i : targets) {
    WallBand& w = walls[i];
    before[i] = {w.right, w.leftExt};
    bool right = outside == "right";
    if (outside == "auto" || outside == "flip") {
      const auto kept = w.object->attributes.find("wall_outside");
      if (kept != w.object->attributes.end()) {
        right = kept->second == "right";
      } else {
        const gp_Pnt mid = w.start.Translated(gp_Vec(w.dir) * (w.length / 2));
        const double side = gp_Vec(mid, centre).Dot(gp_Vec(w.left));
        right = side > 1.0;  // the middle of the walls is on the left: outside to the right
      }
    }
    if (outside == "flip") right = !right;  // the other way round from now
    outsideRight[i] = right;
    w.right = right ? type->outside() : type->inside();
    w.leftExt = right ? type->inside() : type->outside();
  }
  // Ends: [s0, s1] along each wall's line from its start; refit those touching a changed wall.
  std::vector<std::pair<double, double>> ends(walls.size());
  for (std::size_t i = 0; i < walls.size(); ++i) ends[i] = {0.0, walls[i].length};
  std::set<std::size_t> changed(targets.begin(), targets.end());
  for (std::size_t i = 0; i < walls.size(); ++i) {
    const WallBand& w = walls[i];
    for (int end = 0; end < 2; ++end) {
      const double s = end == 0 ? 0.0 : w.length;
      // The node: the nearest other wall line this end reaches.
      std::optional<std::size_t> partner;
      double bestGap = 1e300;
      bool corner = false;
      for (std::size_t j = 0; j < walls.size(); ++j) {
        if (j == i) continue;
        const WallBand& o = walls[j];
        if (std::min(w.z1, o.z1) - std::max(w.z0, o.z0) < 1.0) continue;  // another storey
        const auto m = meet(w.start, w.dir, o.start, o.dir);
        if (!m) continue;
        const double reach = std::max(before.count(j) ? before[j].first + before[j].second : o.right + o.leftExt,
                                      o.right + o.leftExt) + std::max(w.right + w.leftExt, 1.0) + 1.0;
        const double gap = std::abs(m->first - s);
        if (gap > reach || m->second < -reach || m->second > o.length + reach || gap >= bestGap) continue;
        bestGap = gap;
        partner = j;
        corner = std::abs(m->second) <= reach || std::abs(m->second - o.length) <= reach;
      }
      if (!partner) continue;  // a free end stays
      const std::size_t j = *partner;
      if (!targets.count(i) && !targets.count(j)) continue;  // nothing about it changes
      const WallBand& o = walls[j];
      // The partner's two faces across this wall's line.
      double f0 = 0, f1 = 0;
      {
        const auto a = meet(w.start, w.dir, o.start.Translated(gp_Vec(o.left) * o.leftExt), o.dir);
        const auto b = meet(w.start, w.dir, o.start.Translated(gp_Vec(o.left) * -o.right), o.dir);
        if (!a || !b) continue;
        f0 = std::min(a->first, b->first);
        f1 = std::max(a->first, b->first);
      }
      const bool incoming = end == 1;
      bool owner = false;  // runs through the corner square
      if (corner) {
        // The partner's end at the node: incoming if it is its far end.
        const auto m = meet(o.start, o.dir, w.start, w.dir);
        const bool partnerIncoming = m && std::abs(m->first - o.length) < std::abs(m->first);
        owner = incoming != partnerIncoming ? incoming : i < j;
      }
      const double value = owner ? (incoming ? f1 : f0) : (incoming ? f0 : f1);
      if (end == 0) ends[i].first = value;
      else ends[i].second = value;
      changed.insert(i);
    }
  }
  // Rebuild every changed wall.
  Command command{"Wall Type", {}, {}};
  std::vector<ObjectId> out;
  for (std::size_t i : changed) {
    const WallBand& w = walls[i];
    Object object = *w.object;
    Recipe recipe = w.recipe;
    auto& rect = std::get<RectangleProfile>(recipe.base);
    const auto [s0, s1] = ends[i];
    if (object.locked && (std::abs(s0) > tolerance::kLinear || std::abs(s1 - w.length) > tolerance::kLinear))
      return R::failure("'" + object.name + "' is joined to these walls and is locked: unlock it first (nothing was changed)");
    if (s1 - s0 < tolerance::kMinDimension)
      return R::failure("'" + object.name + "' would be shorter than the walls are thick");
    const gp_Trsf toLocal = w.toWorld.Inverted();
    const gp_Pnt origin = w.start.Translated(gp_Vec(w.dir) * s0 + gp_Vec(w.left) * -w.right);
    rect.plane.origin = origin.Transformed(toLocal);
    rect.width = s1 - s0;
    const double oldThick = rect.height;
    rect.height = w.right + w.leftExt;
    if (w.path.empty()) {
      object.recipe = recipe;
    } else {
      replaceOperand(object.recipe, w.path, 0, std::move(recipe));
    }
    if (targets.count(i)) {
      // Openings: from the face they were cut from, through the new thickness.
      const auto [right0, left0] = before.at(i);
      const gp_Trsf hostWorld = document_.worldTransform(*w.object);
      for (const OpeningRef& op : rectangularOpenings(*w.object)) {
        Recipe cutter = *op.operand->recipe;
        auto& face = std::get<RectangleProfile>(cutter.base);
        const gp_Trsf cutterWorld = hostWorld * op.placement;
        const gp_Dir n = face.plane.normal.Transformed(cutterWorld);
        const bool fromLeft = gp_Vec(n).Dot(gp_Vec(w.left)) > 0;
        const double move = fromLeft ? w.leftExt - left0 : w.right - right0;
        face.plane.origin.Translate(gp_Vec(n).Transformed(cutterWorld.Inverted()) * move);
        for (auto& m : cutter.modifiers)
          if (auto* e = std::get_if<ExtrudeOp>(&m))
            e->distance = std::copysign(std::abs(e->distance) + (rect.height - oldThick), e->distance);
        replaceOperand(object.recipe, op.path, 0, std::move(cutter));
      }
      char offset[32];
      std::snprintf(offset, sizeof offset, "%.6g", w.right);
      object.attributes["wall_line"] = "offset";
      object.attributes["wall_line_offset"] = offset;
      object.attributes["wall_type"] = type->id;
      object.attributes["wall_type_name"] = type->name;
      object.attributes["wall_outside"] = outsideRight.at(i) ? "right" : "left";
      object.attributes["wall_layers"] = type->layersJson();
    }
    const Status built = rebuild(object, document_.regenContext());
    if (!built) return R::failure("'" + object.name + "': " + built.message());
    command.deltas.push_back(ObjectDelta{object.id, *w.object, object, document_.indexOf(object.id)});
    out.push_back(object.id);
  }
  // Mitred corners (docs/159) are made again for the new thicknesses, in the same undo step.
  const BuildUpLoads loads = loadsForBuildUp(document_, ids, type->id);  // lane guidefix1: before the walls change
  history_.beginGroup(command.name);
  history_.execute(std::move(command));
  ChangeSet corners(document_);
  for (const ObjectId& id : out)  // lane fuzz2: the layers over a 土台 are those of the new build-up
    if (const Object* o = document_.find(id); o && o->attributes.count(kSillSkirt)) corners.modify(*o);
  refitWallCorners(document_, corners, document_.regenContext());
  refitWallSkirts(document_, corners, document_.regenContext());
  history_.execute(corners.build("Wall Type"));
  if (loads.carried)
    if (const Status s = setLoadInputs(loads.text); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
  history_.endGroup();
  return out;
}

namespace {
// Openings `wanted` (all when empty) as they are in `object` (`was` before): clear of each other and on the wall.
Status openingsStand(const Document& document_, const Object& was, const Object& object, const std::set<std::size_t>& wanted);
}  // namespace

Status Modeler::setOpeningSize(const ObjectId& hostId, const std::vector<std::size_t>& indices,
                               std::optional<double> width, std::optional<double> height, bool keepCenter) {
  for (const std::optional<double>& d : {width, height}) {
    if (d && (!std::isfinite(*d) || *d < tolerance::kMinDimension)) {
      return Status::failure("Opening sizes must be positive");
    }
  }
  if (!width && !height) return Status::failure("Give a width or a height");
  const Object* current = document_.find(hostId);
  if (!current) return Status::failure("Object not found");
  const std::vector<OpeningRef> found = rectangularOpenings(*current);
  if (found.empty()) return Status::failure("This object has no rectangular openings");
  std::set<std::size_t> wanted(indices.begin(), indices.end());
  for (std::size_t i : wanted) {
    bool known = false;
    for (const OpeningRef& o : found) known |= o.index == i;
    if (!known) return Status::failure("No opening " + std::to_string(i) + " in this object");
  }
  const gp_Trsf world = document_.worldTransform(*current);
  Object object = *current;
  for (const OpeningRef& o : found) {
    if (!wanted.empty() && !wanted.count(o.index)) continue;
    Recipe recipe = *o.operand->recipe;  // operands are shared snapshots: copy on write
    auto& rect = std::get<RectangleProfile>(recipe.base);
    const std::pair<double, double> was{rect.width, rect.height};
    // Keep the sign (direction) of each side, change its length.
    const double w = width ? std::copysign(*width, rect.width) : rect.width;
    const double h = height ? std::copysign(*height, rect.height) : rect.height;
    if (height && rect.raked()) {  // lane slopewin1: the height is the higher end's; the lower end keeps its own
      const double low = std::abs(rect.height) - std::max(rect.dropStart, rect.dropEnd);
      if (*height < low - tolerance::kLinear)
        return Status::failure("上が傾いた開口 " + std::to_string(o.index) + " の高さは、低い側の高さ " + std::to_string(std::llround(low)) +
                               " mm より小さくできません（左右の高さは set_opening_top、画面では開口の「左の高さ」「右の高さ」で変えます）");
      (rect.dropStart > rect.dropEnd ? rect.dropStart : rect.dropEnd) = std::max(0.0, *height - low);
    }
    // Anchor in the plane: horizontal centre, and the lower edge (sill) or
    // the centre vertically. "Lower" is decided in world coordinates.
    const gp_Vec up = gp_Vec(rect.plane.yDir()).Transformed(world * o.placement);
    double fv = 0.5;
    if (!keepCenter && std::abs(up.Z()) > 1e-6) fv = (up.Z() * rect.height > 0) ? 0.0 : 1.0;
    const double fu = 0.5;
    rect.plane.origin.Translate(gp_Vec(rect.plane.xDir) * (fu * (rect.width - w)) +
                                gp_Vec(rect.plane.yDir()) * (fv * (rect.height - h)));
    rect.width = w;
    rect.height = h;
    if (std::abs(rect.width - was.first) > 0.5 || std::abs(rect.height - was.second) > 0.5)
      forgetOpeningValues(object, openingKey(o), {"ventilation_m2"});
    replaceOperand(object.recipe, o.path, 0, std::move(recipe));
  }
  openSkirtAtDoors(document_, object, document_.regenContext());
  if (const Status s = openingsStand(document_, *current, object, wanted); !s) return s;
  return commitModified(std::move(object), "Opening Size");
}

// Lane slopewin1.
Status Modeler::setOpeningTop(const ObjectId& hostId, const std::vector<std::size_t>& indices, double left, double right) {
  for (const double d : {left, right})
    if (!std::isfinite(d) || d < 0) return Status::failure("開口の左右の高さは 0 以上の mm で指定します");
  if (left < 1.0) left = 0.0;
  if (right < 1.0) right = 0.0;
  if (std::abs(left - right) < 1e-6) right = left;
  const double high = std::max(left, right);
  if (high < 1.0) return Status::failure("開口の左右の高さが両方 0 です。どちらかは 0 より大きくします");
  const Object* current = document_.find(hostId);
  if (!current) return Status::failure("Object not found");
  const std::vector<OpeningRef> found = rectangularOpenings(*current);
  if (found.empty()) return Status::failure("This object has no rectangular openings");
  const std::set<std::size_t> wanted(indices.begin(), indices.end());
  for (const std::size_t i : wanted)
    if (std::none_of(found.begin(), found.end(), [&](const OpeningRef& o) { return o.index == i; }))
      return Status::failure("No opening " + std::to_string(i) + " in this object");
  const gp_Trsf world = document_.worldTransform(*current);
  Object object = *current;
  ensureOpeningIds(object);
  const Object kept = object;  // what the loop reads while `object` changes
  bool changed = false;
  std::vector<std::pair<std::string, std::vector<gp_Pnt>>> heads;  // points just under the new top edges, by opening id
  std::vector<std::vector<double>> stations;
  for (const OpeningRef& o : rectangularOpenings(kept)) {
    if (!wanted.empty() && !wanted.count(o.index)) continue;
    const gp_Trsf frame = world * o.placement;
    const gp_Dir n = gp_Dir(o.rect->plane.normal).Transformed(frame);
    if (std::abs(n.Z()) > 1e-6) return Status::failure("上の辺を傾けられるのは、立っている壁の開口だけです");
    if (left != right && bayWindowOutlineAt(document_, hostId, openingKey(o)).size() >= 3)
      return Status::failure("この開口には出窓が付いているので、上の辺を傾けられません（出窓を消してから行います）");
    const gp_Vec u(gp::DZ().Crossed(n));
    const gp_Vec x = gp_Vec(o.rect->plane.xDir).Transformed(frame);
    if (std::abs(x.Dot(u)) < 1 - 1e-6 && std::abs(x.Z()) < 1 - 1e-6)
      return Status::failure("開口 " + std::to_string(o.index) + " は壁の中で回っているので、上の辺を傾けられません");
    // The same rectangle written from its lower left corner, so that its far edge is the top one.
    gp_Pnt corner = openingPoint(world, o, 0, 0);
    double width = 0;
    {
      double u0 = 1e300, u1 = -1e300, z0 = 1e300;
      for (const double a : {0.0, o.rect->width})
        for (const double b : {0.0, o.rect->height}) {
          const gp_Pnt p = openingPoint(world, o, a, b);
          u0 = std::min(u0, gp_Vec(p.XYZ()).Dot(u)), u1 = std::max(u1, gp_Vec(p.XYZ()).Dot(u)), z0 = std::min(z0, p.Z());
        }
      corner.Translate(u * (u0 - gp_Vec(corner.XYZ()).Dot(u)));
      corner.SetZ(z0);
      width = u1 - u0;
    }
    Recipe recipe = *o.operand->recipe;  // operands are shared snapshots: copy on write
    auto& rect = std::get<RectangleProfile>(recipe.base);
    const RectangleProfile was = rect;
    const gp_Trsf inverse = frame.Inverted();
    rect.plane.origin = corner.Transformed(inverse);
    rect.plane.xDir = gp_Dir(u).Transformed(inverse);
    rect.width = width;
    rect.height = high;
    rect.dropStart = high - left;
    rect.dropEnd = high - right;
    {
      const bool startLeft = gp_Vec(openingPoint(world, o, 0, 0), openingPoint(world, o, was.width, 0)).Dot(u) > 0;
      const double h = std::abs(was.height), l = h - (startLeft ? was.dropStart : was.dropEnd), r = h - (startLeft ? was.dropEnd : was.dropStart);
      if (std::abs(l - left) < 1e-6 && std::abs(r - right) < 1e-6) continue;
    }
    changed = true;
    forgetOpeningValues(object, openingKey(o), {"ventilation_m2"});
    double depth = 0;
    for (const auto& m : recipe.modifiers)
      if (const auto* e = std::get_if<ExtrudeOp>(&m)) depth = e->distance;
    std::vector<gp_Pnt> under;
    std::vector<double> at;
    for (const double t : {0.02, 0.25, 0.5, 0.75, 0.98}) {
      const double z = left + (right - left) * t - 1.0;
      if (z <= 1.0) continue;
      under.push_back(corner.Translated(u * (width * t) + gp_Vec(n) * (depth / 2) + gp_Vec(0, 0, z)));
      at.push_back(width * t);
    }
    heads.emplace_back(openingKey(o), std::move(under));
    stations.push_back(std::move(at));
    replaceOperand(object.recipe, o.path, 0, std::move(recipe));
  }
  if (!changed) return Status::failure("The opening would not change");
  openSkirtAtDoors(document_, object, document_.regenContext());
  if (const Status s = openingsStand(document_, *current, object, wanted); !s) return s;
  // Under the wall's own top, which may follow the roof: the wall without these openings has material there.
  {
    Object whole = object;
    for (const auto& [id, points] : heads)
      for (const OpeningRef& o : rectangularOpenings(whole))
        if (openingKey(o) == id) {
          eraseOperand(whole.recipe, o.path);
          break;
        }
    gp_Trsf placement = whole.transform;
    collapseSubtracts(whole.recipe, placement);
    whole.transform = placement;
    if (rebuild(whole, document_.regenContext()).ok() && !whole.shape.IsNull()) {
      const TopoDS_Shape shape = whole.shape.Moved(TopLoc_Location(document_.parentTransform(whole) * whole.transform));
      BRepClass3d_SolidClassifier inside(shape);
      for (std::size_t k = 0; k < heads.size(); ++k)
        for (std::size_t i = 0; i < heads[k].second.size(); ++i) {
          inside.Perform(heads[k].second[i], tolerance::kLinear);
          if (inside.State() == TopAbs_OUT)
            return Status::failure("開口の上の辺が、壁の上端より上に出ます（開口の左から " + std::to_string(std::llround(stations[k][i])) +
                                   " mm の所）。その側の高さを下げます");
        }
    }
  }
  return commitModified(std::move(object), "Opening Top");
}

namespace {
Status openingsStand(const Document& document_, const Object& was, const Object& object, const std::set<std::size_t>& wanted) {
  const gp_Trsf world = document_.worldTransform(was);
  const Object* current = &was;
  // Grown openings must not run into each other (holes would merge).
  const std::vector<OpeningExtent> extents = openingExtents(object, world);
  for (std::size_t i = 0; i < extents.size(); ++i) {
    for (std::size_t j = i + 1; j < extents.size(); ++j) {
      const OpeningExtent& b = extents[j];
      if ((wanted.empty() || wanted.count(extents[i].index) || wanted.count(b.index)) &&
          openingsOverlap(extents[i], b.normal, b.u0, b.u1, b.z0, b.z1)) {
        return Status::failure("Openings " + std::to_string(extents[i].index) + " and " +
                               std::to_string(b.index) + " would overlap");
      }
    }
  }
  // Lane fuzz2: nor out of the wall, as place_openings and move_opening say (one that reached out stays as far out).
  const std::vector<OpeningExtent> before = openingExtents(*current, world);
  const TopoDS_Shape wallShape = document_.worldShape(*current);
  for (const OpeningExtent& e : extents) {
    if ((!wanted.empty() && !wanted.count(e.index)) || std::abs(e.normal.Z()) > 1e-6) continue;
    auto wall = hostExtent(wallShape, gp_Vec(gp::DZ().Crossed(e.normal)));
    wall[2] += skirtDropOf(*current);
    for (const OpeningExtent& o : before)
      if (o.index == e.index)
        wall = {std::min(wall[0], o.u0), std::max(wall[1], o.u1), std::min(wall[2], o.z0), std::max(wall[3], o.z1)};
    if (e.u0 < wall[0] - tolerance::kLinear || e.u1 > wall[1] + tolerance::kLinear || e.z0 < wall[2] - tolerance::kLinear ||
        e.z1 > wall[3] + tolerance::kLinear)
      return Status::failure("The opening does not fit on the wall there");
  }
  return Status::success();
}
}  // namespace

Result<std::vector<ObjectId>> Modeler::assignLevels(const std::vector<ObjectId>& ids, std::vector<Level> levels,
                                                    const std::string& key) {
  if (levels.empty()) return Result<std::vector<ObjectId>>::failure("Give at least one level");
  if (key.empty()) return Result<std::vector<ObjectId>>::failure("Attribute name must not be empty");
  std::sort(levels.begin(), levels.end(), [](const Level& a, const Level& b) { return a.elevation < b.elevation; });
  std::vector<ObjectId> targets;
  if (ids.empty()) {
    for (const Object& o : document_.objects()) {
      if (o.parent.empty()) targets.push_back(o.id);
    }
  } else {
    targets = topmost(ids);
  }
  ChangeSet changes(document_);
  std::vector<ObjectId> below;
  for (const ObjectId& id : targets) {
    const Object* o = document_.find(id);
    if (!o) return Result<std::vector<ObjectId>>::failure("Object not found");
    TopoDS_Shape world = document_.worldShape(*o);
    if (o->isContainer()) {
      // A group's extent is that of its contents.
      BRep_Builder builder;
      TopoDS_Compound all;
      builder.MakeCompound(all);
      for (const ObjectId& c : document_.subtree(id)) {
        const Object* child = document_.find(c);
        if (child && !child->shape.IsNull()) builder.Add(all, document_.worldShape(*child));
      }
      world = all;
    }
    if (world.IsNull()) continue;
    const Bnd_Box box = geom::exactBounds(world);
    if (box.IsVoid()) continue;
    const double bottom = box.CornerMin().Z() + tolerance::kLinear;  // a slab top at the level counts
    const Level* level = nullptr;
    for (const Level& l : levels) {
      if (l.elevation <= bottom + 1.0) level = &l;  // 1 mm: drawn "on" the level
    }
    if (!level) {
      below.push_back(id);
      continue;
    }
    if (const auto it = o->attributes.find(key); it != o->attributes.end() && it->second == level->name) continue;
    Object changed = *o;
    changed.attributes[key] = level->name;
    changes.modify(changed);
  }
  history_.execute(changes.build("Assign Levels"));
  return below;
}

Status Modeler::align(const std::vector<ObjectId>& ids, int axis, int edge, std::optional<double> value) {
  if (axis < 0 || axis > 2) return Status::failure("Axis must be x, y or z");
  const std::vector<ObjectId> roots = topmost(ids);
  if (roots.empty()) return Status::failure("Nothing selected");
  auto coordinate = [&](const ObjectId& id) -> std::optional<double> {
    BRep_Builder builder;
    TopoDS_Compound all;
    builder.MakeCompound(all);
    bool any = false;
    for (const ObjectId& c : document_.subtree(id)) {
      const Object* o = document_.find(c);
      if (o && !o->shape.IsNull()) {
        builder.Add(all, document_.worldShape(*o));
        any = true;
      }
    }
    if (!any) return std::nullopt;
    const Bnd_Box box = geom::exactBounds(all);
    if (box.IsVoid()) return std::nullopt;
    const double lo = box.CornerMin().Coord(axis + 1), hi = box.CornerMax().Coord(axis + 1);
    return edge < 0 ? lo : edge > 0 ? hi : 0.5 * (lo + hi);
  };
  std::optional<double> target = value;
  if (!target) target = coordinate(roots.front());
  if (!target) return Status::failure("The first object has no geometry");
  ChangeSet changes(document_);
  for (const ObjectId& id : roots) {
    const auto at = coordinate(id);
    if (!at || std::abs(*at - *target) < 1e-9) continue;
    gp_Vec v(0, 0, 0);
    v.SetCoord(axis + 1, *target - *at);
    gp_Trsf delta;
    delta.SetTranslation(v);
    Object o = *document_.find(id);
    o.transform = localDelta(document_.parentTransform(o), delta) * o.transform;
    changes.modify(o);
  }
  // Lane smallfix6 (smallfix5 §5 の 3): walls lined up: their mitred corners (and their neighbours') made again where
  // they are now, as after a move (else the old mitre cut stays on the wall they left).
  refitWallsToRoofs(document_, changes, document_.regenContext());
  refitStairOpenings(document_, changes, document_.regenContext());
  if (const Status settled = settleMoves(document_, changes, document_.regenContext()); !settled) return settled;
  history_.execute(changes.build("Align"));
  return Status::success();
}

Result<std::vector<ObjectId>> Modeler::createWalls(std::vector<gp_Pnt> points, double thickness, double height,
                                                  int justification) {
  const double o = justification < 0 ? 0.0 : justification > 0 ? -thickness : -thickness / 2;
  return createWallBands(std::move(points), thickness, height, o,
                         {{"wall_line", justification < 0 ? "right" : justification > 0 ? "left" : "center"}});
}

Result<std::vector<ObjectId>> Modeler::createTypedWalls(std::vector<gp_Pnt> points, double height,
                                                       const std::string& typeId, double core, bool outsideRight) {
  using R = Result<std::vector<ObjectId>>;
  const auto type = construction::wallType(typeId, core);
  if (!type) return R::failure(type.error());
  // A closed outline drawn anticlockwise has its inside on the left: turn it round so the
  // outside (left) faces out.
  const bool closed = points.size() > 3 && points.front().Distance(points.back()) < tolerance::kLinear;
  if (closed && type->exterior) {
    double area2 = 0.0;
    for (std::size_t i = 0; i + 1 < points.size(); ++i)
      area2 += points[i].X() * points[i + 1].Y() - points[i + 1].X() * points[i].Y();
    if ((area2 > 0) != outsideRight) std::reverse(points.begin(), points.end());
  }
  const double left = outsideRight ? type->inside() : type->outside();
  const double right = outsideRight ? type->outside() : type->inside();
  char offset[32];
  std::snprintf(offset, sizeof offset, "%.6g", right);
  return createWallBands(std::move(points), left + right, height, -right,
                         {{"wall_line", "offset"},
                          {"wall_line_offset", offset},
                          {"wall_type", type->id},
                          {"wall_type_name", type->name},
                          {"wall_outside", outsideRight ? "right" : "left"},
                          {"wall_layers", type->layersJson()}});
}

Result<std::vector<ObjectId>> Modeler::createWallBands(std::vector<gp_Pnt> points, double thickness, double height,
                                                      double o,
                                                      const std::vector<std::pair<std::string, std::string>>& attributes) {
  using R = Result<std::vector<ObjectId>>;
  if (points.size() < 2) return R::failure("A wall needs at least two points");
  if (!(thickness > tolerance::kMinDimension) || !(height > tolerance::kMinDimension)) {
    return R::failure("Wall thickness and height must be positive");
  }
  const double base = points.front().Z();
  for (gp_Pnt& p : points) {
    if (std::abs(p.Z() - base) > tolerance::kLinear) return R::failure("Wall points must be at one height");
    p.SetZ(base);
  }
  const bool closed = points.size() > 3 && points.front().Distance(points.back()) < tolerance::kLinear;
  if (closed) points.pop_back();
  // C2-2 (docs/lanes/corners.md): a segment drawn across a wall already standing is two walls,
  // one to each face of that wall (a cross is two T joints); that wall stays as it is. Not where
  // the crossing is so near the segment's end that nothing of a wall would be left.
  const std::vector<WallBand> standing = allWallBands(document_);
  std::map<std::size_t, std::pair<double, double>> crossings;  // point -> from it: where the wall before ends, the wall after starts
  {
    std::vector<gp_Pnt> through;
    const std::size_t drawn = closed ? points.size() : points.size() - 1;
    for (std::size_t i = 0; i < points.size(); ++i) {
      through.push_back(points[i]);
      if (i >= drawn) break;
      const gp_Pnt a = points[i];
      const gp_Vec v(a, points[(i + 1) % points.size()]);
      if (v.Magnitude() < tolerance::kMinDimension) continue;  // (refused below)
      const gp_Dir d(v);
      struct Hit {
        double at, in, out;
      };
      std::vector<Hit> hits;
      for (const WallBand& w : standing) {
        if (std::min(w.z1, base + height) - std::max(w.z0, base) < 1.0) continue;
        const double sine = std::abs(gp_Vec(d).Crossed(gp_Vec(w.dir)).Z());
        if (sine < 0.25) continue;
        const auto m = meet(a, d, w.start, w.dir);
        const auto f0 = meet(a, d, w.start.Translated(gp_Vec(w.left) * w.leftExt), w.dir);
        const auto f1 = meet(a, d, w.start.Translated(gp_Vec(w.left) * -w.right), w.dir);
        if (!m || !f0 || !f1) continue;
        const double clear = (w.right + w.leftExt) / sine + thickness;
        if (m->first < clear || m->first > v.Magnitude() - clear || m->second < 1.0 || m->second > w.length - 1.0) continue;
        hits.push_back({m->first, std::min(f0->first, f1->first) - m->first, std::max(f0->first, f1->first) - m->first});
      }
      std::sort(hits.begin(), hits.end(), [](const Hit& x, const Hit& y) { return x.at < y.at; });
      double reached = 0.0;
      for (const Hit& h : hits) {
        if (h.at + h.in - reached < thickness) continue;  // two walls crossed too close together: the second as before
        crossings[through.size()] = {h.in, h.out};
        through.push_back(a.Translated(gp_Vec(d) * h.at));
        reached = h.at + h.out;
      }
    }
    points = std::move(through);
  }
  const std::size_t segments = closed ? points.size() : points.size() - 1;
  std::vector<gp_Dir> dirs;
  for (std::size_t i = 0; i < segments; ++i) {
    const gp_Vec v(points[i], points[(i + 1) % points.size()]);
    if (v.Magnitude() < tolerance::kMinDimension) return R::failure("Two wall points coincide");
    dirs.emplace_back(v);
  }
  // The wall's band, measured to the left of its line: [o, o + thickness].
  // Butt joints (exact for right angles): at a corner the incoming wall
  // runs on to the far side of the corner square, the outgoing one starts
  // after it. turn = +1 left, -1 right, 0 straight on. A slight bend (under about 14.5 degrees,
  // C2-2) counts as straight on: both walls end at the point, joined end to end, and are mitred
  // on the bend's bisector when they are mitred (they used to keep the square distances, which
  // left a wedge open and one doubled).
  auto turn = [&](std::size_t in, std::size_t out) {
    const double z = gp_Vec(dirs[in]).Crossed(gp_Vec(dirs[out])).Z();
    // (Lane modeler-c: so does a sharp fold back, which is cut blunt there.)
    return std::abs(z) < 0.25 ? 0 : (z > 0 ? 1 : -1);
  };
  // docs/178: an open run's first or last point on the free end of another wall's line (drawn on
  // from it): a corner with that wall, butt-joined as within one run. That wall runs on to the
  // far face of the new one; the new one starts at its face.
  struct EndJoin {
    std::size_t wall = 0;  // in `existing` (read before the new walls are made)
    ObjectId id;           // that wall
    double length = 0.0;   // its length along its line
    int end = 0;           // that wall's end
    double run = 0.0;      // where that end goes along its line
    double cut = 0.0;      // the new wall's end from the point, into its body (+) or out (-)
    bool tee = false;      // docs/179: on that wall's line between its ends (that wall stays as it is)
    bool node = false;     // C2-2: where two or more walls already meet (they stay as they are; `cut` is known)
  };
  const std::vector<WallBand> existing = closed ? std::vector<WallBand>{} : standing;
  const auto existingEnds = wallEnds(existing);
  // The new wall's body lies from `at` along `into`.
  auto endJoin = [&](const gp_Pnt& at, const gp_Dir& into) -> std::optional<EndJoin> {
    // C2-2 (docs/lanes/corners.md): at the point where two or more walls already meet (a corner,
    // two walls in one line): the new wall is the third there. Those walls stay as they are; the
    // new one starts where its line comes out of them, and is cut by their faces (as at a T).
    {
      std::vector<geom::WallPlanBand> meeting;
      for (std::size_t k = 0; k < existing.size(); ++k) {
        const WallBand& w = existing[k];
        if (std::min(w.z1, base + height) - std::max(w.z0, base) < 1.0) continue;
        bool here = false;
        for (int end = 0; end < 2 && !here; ++end) {
          const WallEnd& we = existingEnds[k][static_cast<std::size_t>(end)];
          gp_Pnt node = w.start.Translated(gp_Vec(w.dir) * (end == 0 ? 0.0 : w.length));
          if (we.partner && we.joined && !we.atNode) {
            const WallBand& o = existing[*we.partner];
            if (std::abs(we.onPartner) > we.reach && std::abs(we.onPartner - o.length) > we.reach) continue;  // a T: the wall it stands on is found below
            if (const auto m = meet(w.start, w.dir, o.start, o.dir)) node = w.start.Translated(gp_Vec(w.dir) * m->first);
          }
          here = std::hypot(node.X() - at.X(), node.Y() - at.Y()) <= 0.5;
        }
        if (here) meeting.push_back(geom::WallPlanBand{w.start, w.dir, w.left, w.length, w.right, w.leftExt});
      }
      if (meeting.size() >= 2) {
        EndJoin j;
        j.tee = j.node = true;
        j.cut = geom::wallsExit(meeting, gp_Pnt(at.X(), at.Y(), meeting.front().start.Z()), into);
        return j;
      }
    }
    for (std::size_t k = 0; k < existing.size(); ++k) {
      const WallBand& w = existing[k];
      if (std::min(w.z1, base + height) - std::max(w.z0, base) < 1.0) continue;
      if (std::abs(gp_Vec(w.dir).Crossed(gp_Vec(into)).Z()) < 0.25) continue;
      for (int end = 0; end < 2; ++end) {
        const gp_Pnt e = w.start.Translated(gp_Vec(w.dir) * (end == 0 ? 0.0 : w.length));
        if (std::hypot(e.X() - at.X(), e.Y() - at.Y()) > 0.5) continue;
        if (existingEnds[k][static_cast<std::size_t>(end)].joined) continue;  // already at a wall
        EndJoin j;
        j.wall = k;
        j.id = w.object->id;
        j.length = w.length;
        j.end = end;
        return j;
      }
    }
    // docs/179: on another wall's line between its ends (drawn from its middle): a T joint, the
    // new wall starting at that wall's face.
    for (std::size_t k = 0; k < existing.size(); ++k) {
      const WallBand& w = existing[k];
      if (std::min(w.z1, base + height) - std::max(w.z0, base) < 1.0) continue;
      if (std::abs(gp_Vec(w.dir).Crossed(gp_Vec(into)).Z()) < 0.25) continue;
      const gp_Vec to(w.start, gp_Pnt(at.X(), at.Y(), w.start.Z()));
      const double along = to.Dot(gp_Vec(w.dir)), across = to.Dot(gp_Vec(w.left));
      if (std::abs(across) > 0.5 || along < 1.0 || along > w.length - 1.0) continue;
      EndJoin j;
      j.wall = k;
      j.id = w.object->id;
      j.length = w.length;
      j.tee = true;
      return j;
    }
    return std::nullopt;
  };
  std::optional<EndJoin> firstJoin, lastJoin;
  if (!closed) {
    firstJoin = endJoin(points.front(), dirs.front());
    lastJoin = endJoin(points.back(), gp_Dir(-gp_Vec(dirs.back())));
  }
  // The join's numbers once the new wall's band (offsets o, o + thickness to the left of the
  // segment's direction `segDir`) is known.
  auto settle = [&](EndJoin& j, const gp_Pnt& at, const gp_Dir& segDir, const gp_Dir& into) {
    if (j.node) return true;
    const WallBand& w = existing[j.wall];
    const gp_Dir left = gp::DZ().Crossed(segDir);
    // That wall runs on to the face of the new one farther from its own body.
    const auto f0 = meet(w.start, w.dir, at.Translated(gp_Vec(left) * o), segDir);
    const auto f1 = meet(w.start, w.dir, at.Translated(gp_Vec(left) * (o + thickness)), segDir);
    // The new one starts at that wall's face on its own side.
    const auto g0 = meet(at, into, w.start.Translated(gp_Vec(w.left) * w.leftExt), w.dir);
    const auto g1 = meet(at, into, w.start.Translated(gp_Vec(w.left) * -w.right), w.dir);
    if (!f0 || !f1 || !g0 || !g1) return false;
    j.run = j.end == 1 ? std::max(f0->first, f1->first) : std::min(f0->first, f1->first);
    j.cut = std::max(g0->first, g1->first);
    return true;
  };
  if (firstJoin && !settle(*firstJoin, points.front(), dirs.front(), dirs.front())) firstJoin.reset();
  if (lastJoin && !settle(*lastJoin, points.back(), dirs.back(), gp_Dir(-gp_Vec(dirs.back())))) lastJoin.reset();
  if (firstJoin && lastJoin && !firstJoin->tee && !lastJoin->tee && firstJoin->wall == lastJoin->wall && firstJoin->end == lastJoin->end)
    lastJoin.reset();
  history_.beginGroup("Walls");
  std::vector<ObjectId> walls;
  for (std::size_t i = 0; i < segments; ++i) {
    const gp_Pnt a = points[i], b = points[(i + 1) % points.size()];
    const double length = a.Distance(b);
    double startCut = 0.0, endRun = 0.0;
    if (i == 0 && firstJoin) startCut = firstJoin->cut;
    if (i + 1 == segments && lastJoin) endRun = -lastJoin->cut;
    // At a corner that is not a right angle the same faces are farther along the line: the
    // distances grow by 1 / sin(turn), so that each end lies on the other wall's face (and
    // the walls count as joined, docs/107). Nearly straight turns keep the square distances.
    auto slant = [&](std::size_t in, std::size_t out) {
      const double sine = std::abs(gp_Vec(dirs[in]).Crossed(gp_Vec(dirs[out])).Z());
      return sine < 0.25 ? 1.0 : 1.0 / sine;
    };
    if (closed || i > 0) {
      const std::size_t before = (i + segments - 1) % segments;
      const int t = turn(before, i);
      startCut = (t > 0 ? o + thickness : t < 0 ? -o : 0.0) * slant(before, i);
    }
    if (closed || i + 1 < segments) {
      const int t = turn(i, (i + 1) % segments);
      endRun = (t > 0 ? -o : t < 0 ? o + thickness : 0.0) * slant(i, (i + 1) % segments);
    }
    // C2-2: at a wall crossed, to its faces.
    if (const auto c = crossings.find(i); c != crossings.end()) startCut = c->second.second;
    if (const auto c = crossings.find((i + 1) % points.size()); c != crossings.end()) endRun = c->second.first;
    const gp_Dir& dir = dirs[i];
    const gp_Dir left = gp::DZ().Crossed(dir);
    geom::SketchPlane plane;
    plane.normal = gp::DZ();
    plane.xDir = dir;  // the rectangle spans +thickness to the left of its origin line
    plane.origin = a.Translated(gp_Vec(dir) * startCut + gp_Vec(left) * o);
    const double wallLength = length - startCut + endRun;
    if (wallLength < tolerance::kMinDimension) {
      history_.abortGroup();
      return R::failure("A wall segment is shorter than the wall is thick");
    }
    // docs/193: made as it is, not as a sketch: a loose face at its base (a site outline at GL)
    // is neither cut by it nor merged into it (a wall made of a region of that face is no wall).
    Object profile;
    profile.name = uniqueName("壁");
    profile.recipe.base = RectangleProfile{plane, wallLength, thickness};
    auto id = addObject(std::move(profile), "Rectangle");
    if (!id || !extrude(*id, height)) {
      history_.abortGroup();
      return R::failure(id ? "Wall could not be extruded" : id.error());
    }
    walls.push_back(*id);
  }
  Status tagged = setAttribute(walls, "kind", "wall");
  // Which face the drawn line is (looking along it): kept when the
  // thickness changes (docs/41); and a build-up's description.
  for (const auto& [key, value] : attributes)
    if (tagged) tagged = setAttribute(walls, key, value);
  // Made at a level's height: the walls stand on it, and reach up to the level their top is at
  // (docs/90 G-02). Elsewhere they are on no level.
  if (const FloorLevel* level = levelAtHeight(document_.settings().levels, base); level && tagged)
    tagged = setAttribute(walls, kBaseLevel, level->id);
  if (const FloorLevel* level = levelAtHeight(document_.settings().levels, base + height); level && tagged)
    tagged = setAttribute(walls, kTopLevel, level->id);
  if (!tagged) {
    history_.abortGroup();
    return R::failure(tagged.message());
  }
  // docs/178: the walls drawn on from run on to the new ones.
  if ((firstJoin && !firstJoin->tee) || (lastJoin && !lastJoin->tee)) {
    // (The bands read before are not used here: their objects may have moved in the document.)
    ChangeSet changes(document_);
    std::map<ObjectId, std::pair<double, double>> runs;
    for (const auto& j : {firstJoin, lastJoin}) {
      if (!j || j->tee) continue;
      auto& r = runs.emplace(j->id, std::make_pair(0.0, j->length)).first->second;
      (j->end == 0 ? r.first : r.second) = j->run;
    }
    int changed = 0;
    for (const auto& [id, r] : runs) {
      const Object* now = document_.find(id);
      if (!now || now->locked) continue;
      const auto band = wallBand(document_, *now);
      Object wall = *now;
      if (band && reshapeWallBand(document_, *band, r.first, r.second, wall, document_.regenContext())) {
        changes.modify(wall);
        ++changed;
      }
    }
    if (changed) {
      refitWallCorners(document_, changes, document_.regenContext());  // its mitres where it is now
      history_.execute(changes.build("Join Walls"));
    }
  }
  // docs/177: mitred from the start (the wall tool), with walls already marked where they meet.
  if (mitreNewWalls_) {
    if (const auto mitred = mitreWallCorners(walls, true); !mitred) {
      history_.abortGroup();
      return R::failure(mitred.error());
    }
  } else {
    // Lane modeler-c: without the mark too, ends that are not square to what they stand against
    // are cut by it (butted corners at an angle, a third wall at a corner, a T at an angle).
    ChangeSet changes(document_);
    refitWallCorners(document_, changes, document_.regenContext());
    Command fitted = changes.build("Join Walls");
    if (!fitted.deltas.empty()) history_.execute(std::move(fitted));
  }
  // Lane sillwall: outer walls drawn over a frame's sills come down past them from the start (the same undo step).
  {
    std::vector<ObjectId> outer;
    for (const ObjectId& id : walls) {
      const Object* o = document_.find(id);
      const auto band = o ? wallBand(document_, *o) : std::nullopt;
      if (band && sillUnder(document_, *o, *band).found) outer.push_back(id);
    }
    if (!outer.empty()) (void)fitWallsToSill(outer);
  }
  history_.endGroup();
  return walls;
}

// --- linear members -----------------------------------------------------------

namespace {

// How far the shape reaches along the member's axis (its vertices: the
// end faces are flat and every edge ends in one).
double extentAlong(const TopoDS_Shape& shape, const gp_Pnt& origin, const gp_Dir& axis) {
  double lo = 0, hi = 0;
  bool first = true;
  TopTools_IndexedMapOfShape vertices;
  TopExp::MapShapes(shape, TopAbs_VERTEX, vertices);
  for (int i = 1; i <= vertices.Extent(); ++i) {
    const double t = gp_Vec(origin, BRep_Tool::Pnt(TopoDS::Vertex(vertices(i)))).Dot(gp_Vec(axis));
    lo = first ? t : std::min(lo, t);
    hi = first ? t : std::max(hi, t);
    first = false;
  }
  return hi - lo;
}

std::string attributeOr(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

}  // namespace

// Walls and slabs made by their tools: an extruded rectangle (walls) or
// plan polygon (slabs), tagged kind = wall / slab.
std::optional<Modeler::MemberInfo> Modeler::wallOrSlabInfo(const Object& o) const {
  const std::string kind = attributeOr(o, "kind");
  if (kind != "wall" && kind != "slab") return std::nullopt;
  // A wall with openings cut into it (docs/90 G-04): its own rectangle and push lie inside the
  // cuts. Its length and height stay editable; its thickness changes with its build-up
  // (set_wall_type), which also refits the openings.
  if (kind == "wall" && std::holds_alternative<BooleanFeature>(o.recipe.base)) {
    const auto band = wallBand(document_, o);
    if (!band || band->path.empty()) return std::nullopt;
    const auto& r = std::get<RectangleProfile>(band->recipe.base);
    MemberInfo cut;
    cut.id = o.id;
    cut.element = kind;
    cut.role = kind;
    cut.materialClass = attributeOr(o, "material_class");
    cut.fields.push_back({"length", "wall length along its line", "mm", std::abs(r.width), "parameter", true,
                          "its openings stay where they are and must stay inside the wall"});
    // (Mitred corners alone, docs/159, are no openings: the thickness stays editable.)
    const bool openings = !rectangularOpenings(o).empty();
    cut.fields.push_back({"thickness", "wall thickness", "mm", std::abs(r.height), "parameter", !openings,
                          openings ? "a wall with openings changes thickness with its build-up (set_wall_type)"
                                   : "kept: the wall's " + (attributeOr(o, "wall_line").empty() ? std::string("centre (no line recorded)")
                                                                                                 : attributeOr(o, "wall_line") + " line")});
    cut.fields.push_back({"height", "wall height from its foot", "mm",
                          std::abs(std::get<ExtrudeOp>(band->recipe.modifiers.front()).distance), "parameter", true,
                          "its openings keep their sill heights and must stay inside the wall"});
    return cut;
  }
  if (kind == "slab" && std::holds_alternative<BooleanFeature>(o.recipe.base)) {
    // A floor opened for a stair: its own outline and thickness lie inside the cut.
    const Recipe* core = slabCore(o.recipe);
    if (!core) return std::nullopt;
    Object inner = o;
    inner.recipe = *core;
    return wallOrSlabInfo(inner);
  }
  if (o.recipe.modifiers.empty() || !std::holds_alternative<ExtrudeOp>(o.recipe.modifiers.front())) return std::nullopt;
  const double extrude = std::get<ExtrudeOp>(o.recipe.modifiers.front()).distance;
  MemberInfo info;
  info.id = o.id;
  info.element = kind;
  info.role = kind;
  info.materialClass = attributeOr(o, "material_class");
  info.edited = o.recipe.modifiers.size() > 1;
  const std::string note = info.edited ? "edits made since are redone on a change, or nothing changes" : "";
  if (kind == "wall") {
    const auto* r = std::get_if<RectangleProfile>(&o.recipe.base);
    if (!r) return std::nullopt;
    info.fields.push_back({"length", "wall length along its line", "mm", std::abs(r->width), "parameter", true, note});
    info.fields.push_back({"thickness", "wall thickness", "mm", std::abs(r->height), "parameter", true,
                           "kept: the wall's " + (attributeOr(o, "wall_line").empty() ? std::string("centre (no line recorded)")
                                                                                       : attributeOr(o, "wall_line") + " line") +
                               (note.empty() ? "" : "; " + note)});
    info.fields.push_back({"height", "wall height from its foot", "mm", std::abs(extrude), "parameter", true, note});
    return info;
  }
  const auto* p = std::get_if<PolygonProfile>(&o.recipe.base);
  if (!p || p->points.empty()) return std::nullopt;
  const double bottom = p->points.front().Z();
  if (info.edited) {
    // Its top or bottom pushed / pulled since: what it is now.
    const Bnd_Box box = geom::exactBounds(o.shape);
    info.fields.push_back({"thickness", "slab thickness (vertical extent now)", "mm",
                           box.IsVoid() ? std::abs(extrude) : box.CornerMax().Z() - box.CornerMin().Z(), "shape", true, note});
    info.fields.push_back({"top", "top level now", "mm", box.IsVoid() ? bottom + extrude : box.CornerMax().Z(), "shape",
                           false, ""});
  } else {
    info.fields.push_back({"thickness", "slab thickness", "mm", extrude, "parameter", true, "keep: top (default), bottom or center"});
    info.fields.push_back({"top", "top level", "mm", bottom + extrude, "parameter", false, ""});
  }
  return info;
}

namespace {
// Lane modeler-c (C2-1): a wall's band made thicker or thinner (`right`, `leftExt` as they are
// now; `was` the wall before): its openings stay where they are along it, start at the face
// they were cut from where that face is now, and go through the new thickness (as set_wall_type
// refits them, docs/79). `object`: the wall being changed, its openings still as in `was`.
void refitOpeningsToBand(const Document& document, Object& object, const WallBand& was, double right, double leftExt) {
  const gp_Trsf hostWorld = document.worldTransform(*was.object);
  const double grown = right + leftExt - was.right - was.leftExt;
  for (const OpeningRef& op : rectangularOpenings(*was.object)) {
    Recipe cutter = *op.operand->recipe;
    auto& face = std::get<RectangleProfile>(cutter.base);
    const gp_Trsf cutterWorld = hostWorld * op.placement;
    const gp_Dir n = face.plane.normal.Transformed(cutterWorld);
    if (std::abs(n.Z()) > 1e-6) continue;
    const bool fromLeft = gp_Vec(n).Dot(gp_Vec(was.left)) > 0;
    const double move = fromLeft ? leftExt - was.leftExt : right - was.right;
    face.plane.origin.Translate(gp_Vec(n).Transformed(cutterWorld.Inverted()) * move);
    for (auto& m : cutter.modifiers)
      if (auto* e = std::get_if<ExtrudeOp>(&m)) e->distance = std::copysign(std::abs(e->distance) + grown, e->distance);
    replaceOperand(object.recipe, op.path, 0, std::move(cutter));
  }
}
}  // namespace

// A wall's own change committed; when its far end moved along its line by `lengthened`, the
// walls at that corner go with it (docs/102), in the same undo step.
Status Modeler::commitWallChange(Object object, const std::string& commandName) {
  if (const Status built = rebuild(object, document_.regenContext()); !built) return built;
  ChangeSet changes(document_);
  changes.modify(object);
  lastJoins_ = JoinFollow{};
  if (keepWallJoins_) followWallChange(document_, changes, document_.regenContext(), object, lastJoins_);
  refitWallsToRoofs(document_, changes, document_.regenContext());
  refitStairOpenings(document_, changes, document_.regenContext());
  history_.execute(changes.build(commandName));
  return Status::success();
}

namespace {
// The openings of a wall made by its tool that are not inside it (their numbers).
std::set<std::size_t> openingsOutside(const Document& document, const Object& o) {
  std::set<std::size_t> out;
  const auto band = wallBand(document, o);
  if (!band) return out;
  for (const OpeningExtent& e : openingExtents(o, document.worldTransform(o))) {
    if (std::abs(e.normal.Z()) > 1e-6) continue;
    const gp_Vec u(gp::DZ().Crossed(e.normal));
    const double s = gp_Vec(band->start.XYZ()).Dot(u);
    const bool along = u.Dot(gp_Vec(band->dir)) > 0;
    const double t0 = along ? e.u0 - s : s - e.u1, t1 = along ? e.u1 - s : s - e.u0;
    if (t0 < -tolerance::kLinear || t1 > band->length + tolerance::kLinear || e.z0 < band->z0 - tolerance::kLinear || e.z1 > band->z1 + tolerance::kLinear)
      out.insert(e.index);
  }
  return out;
}
// Lane fuzz2: a wall (or an opening) changed by a parameter keeps its openings inside, as change_member says.
Status openingsStillInside(const Document& document, const Object& before, const Object& after) {
  const std::set<std::size_t> now = openingsOutside(document, after);
  if (now.empty()) return Status::success();
  const std::set<std::size_t> was = openingsOutside(document, before);
  for (std::size_t i : now)
    if (!was.count(i))
      return Status::failure("Opening " + std::to_string(i) + " would no longer be inside the wall: move or remove it first (nothing was changed)");
  return Status::success();
}
}  // namespace

Result<Modeler::MemberInfo> Modeler::changeWallOrSlab(const ObjectId& id, const MemberChange& change) {
  using R = Result<MemberInfo>;
  const Object* current = document_.find(id);
  Object object = *current;
  const std::string kind = attributeOr(object, "kind");
  if (change.catalog || change.width || change.depth || change.web || change.flange || change.radius || change.roll ||
      change.anchor || change.diameter) {
    return R::failure("A " + kind + " has no section: use thickness" + (kind == "wall" ? ", height and length" : "") +
                      " (nothing was changed)");
  }
  auto positive = [](const std::optional<double>& v) { return !v || (std::isfinite(*v) && *v >= tolerance::kMinDimension); };
  if (!positive(change.thickness) || !positive(change.height) || !positive(change.length)) {
    return R::failure("Sizes must be positive (nothing was changed)");
  }
  // docs/lanes/corners.md: a wall's length from either end. With the far end kept, the end the
  // wall was drawn from moves (the rectangle starts earlier or later along its line).
  const std::string fixedEnd = change.fixedEnd.value_or("start");
  if (kind == "wall" && fixedEnd != "start" && fixedEnd != "end") return R::failure("fixed_end: start or end (nothing was changed)");
  auto lengthen = [&](RectangleProfile& r) {
    const double after = (r.width < 0 ? -1 : 1) * *change.length;
    if (fixedEnd == "end") r.plane.origin.Translate(gp_Vec(r.plane.xDir) * (r.width - after));
    r.width = after;
  };
  // A wall's thickness: the band runs from the rectangle's origin line to the left (+yDir) by its
  // height; the recorded line (or the one asked for) stays.
  auto thicken = [&](RectangleProfile& r) -> Status {
    const std::string keep = change.keep.value_or(attributeOr(object, "wall_line").empty() ? "center"
                                                                                             : attributeOr(object, "wall_line"));
    // A build-up wall (line at an offset): its right face, and so its line, stay.
    if (keep != "left" && keep != "right" && keep != "center" && keep != "offset") return Status::failure("keep: left, right or center");
    const double before = r.height, after = (r.height < 0 ? -1 : 1) * *change.thickness;
    const double shift = keep == "right" || keep == "offset" ? 0.0 : keep == "left" ? before - after : (before - after) / 2;
    r.plane.origin.Translate(gp_Vec(r.plane.yDir()) * shift);
    r.height = after;
    return Status::success();
  };
  if (kind == "wall" && std::holds_alternative<BooleanFeature>(object.recipe.base)) {
    // A wall with openings (or mitred corners): its rectangle and push inside the cuts change; the
    // openings stay where they are (in the world) and must still lie inside the wall.
    const std::vector<OpeningExtent> openings = openingExtents(*current, document_.worldTransform(*current));
    const auto band = wallBand(document_, *current);
    if (!band || band->path.empty()) return R::failure("This wall is no longer the wall its tool made (nothing was changed)");
    Recipe recipe = band->recipe;
    auto& r = std::get<RectangleProfile>(recipe.base);
    auto& push = std::get<ExtrudeOp>(recipe.modifiers.front());
    const double startMoved = change.length && fixedEnd == "end" ? band->length - *change.length : 0.0;
    if (change.length) lengthen(r);
    if (change.height) push.distance = std::copysign(*change.height, push.distance);
    if (change.height && object.attributes.count(kTopRoof)) {  // lane fuzz2: its own height, for when it is released from its roof
      char own[32];
      std::snprintf(own, sizeof own, "%.9g", *change.height);
      object.attributes[kHeightBefore] = own;
    }
    if (change.thickness)
      if (const Status s = thicken(r); !s) return R::failure(s.message());
    const double length = r.width, top = band->z0 + std::abs(push.distance);
    for (const OpeningExtent& e : openings) {
      const gp_Vec u(gp::DZ().Crossed(e.normal));
      const double s = gp_Vec(band->start.Translated(gp_Vec(band->dir) * startMoved).XYZ()).Dot(u);
      const bool along = u.Dot(gp_Vec(band->dir)) > 0;
      const double t0 = along ? e.u0 - s : s - e.u1, t1 = along ? e.u1 - s : s - e.u0;
      if (t0 < -tolerance::kLinear || t1 > length + tolerance::kLinear || e.z1 > top + tolerance::kLinear)
        return R::failure("Opening " + std::to_string(e.index) +
                          " would no longer be inside the wall: move or remove it first (nothing was changed)");
    }
    // Lane modeler-c: with openings too: they are cut again from where their faces are now.
    const double thickNow = std::abs(r.height);
    const double rightNow = band->right + gp_Vec(std::get<RectangleProfile>(band->recipe.base).plane.origin, r.plane.origin)
                                              .Dot(gp_Vec(std::get<RectangleProfile>(band->recipe.base).plane.yDir())) * -1.0;
    replaceOperand(object.recipe, band->path, 0, std::move(recipe));
    if (change.thickness && !openings.empty()) refitOpeningsToBand(document_, object, *band, rightNow, thickNow - rightNow);
    const Status committed = commitWallChange(std::move(object), "Change wall");
    if (!committed) return R::failure("The wall was not changed: " + committed.message());
    return memberInfo(id);
  }
  if (kind == "slab" && std::holds_alternative<BooleanFeature>(object.recipe.base)) {
    // A floor opened for a stair: the slab inside the cut changes, the opening is made again.
    const Recipe* core = slabCore(object.recipe);
    if (!core || !std::holds_alternative<PolygonProfile>(core->base) || core->modifiers.empty() ||
        !std::holds_alternative<ExtrudeOp>(core->modifiers.front()))
      return R::failure("This slab is no longer the slab its tool made (nothing was changed)");
    if (change.length) return R::failure("A slab's outline changes by editing it directly (nothing was changed)");
    if (change.height) return R::failure("A slab has a thickness, not a height (nothing was changed)");
    Recipe inner = *core;
    if (change.thickness) {
      auto& push = std::get<ExtrudeOp>(inner.modifiers.front());
      const std::string keep = change.keep.value_or("top");
      if (keep != "top" && keep != "bottom" && keep != "center") return R::failure("keep: top, bottom or center");
      const double before = push.distance, after = *change.thickness;
      const double lift = keep == "bottom" ? 0.0 : keep == "top" ? before - after : (before - after) / 2;
      for (gp_Pnt& q : std::get<PolygonProfile>(inner.base).points) q.SetZ(q.Z() + lift);
      push.distance = after;
    }
    setSlabCore(object.recipe, std::move(inner));
    if (const Status built = rebuild(object, document_.regenContext()); !built)
      return R::failure("The slab was not changed: " + built.message());
    ChangeSet changes(document_);
    changes.modify(object);
    refitStairOpenings(document_, changes, document_.regenContext());
    history_.execute(changes.build("Change slab"));
    return memberInfo(id);
  }
  auto& extrude = std::get<ExtrudeOp>(object.recipe.modifiers.front());
  if (kind == "wall") {
    auto& r = std::get<RectangleProfile>(object.recipe.base);
    if (change.length) lengthen(r);
    if (change.height) extrude.distance = (extrude.distance < 0 ? -1 : 1) * *change.height;
    if (change.thickness)
      if (const Status s = thicken(r); !s) return R::failure(s.message());
  } else {
    if (change.length) return R::failure("A slab's outline changes by editing it directly (nothing was changed)");
    if (change.height) return R::failure("A slab has a thickness, not a height (nothing was changed)");
    if (change.thickness) {
      auto& p = std::get<PolygonProfile>(object.recipe.base);
      const std::string keep = change.keep.value_or("top");
      if (keep != "top" && keep != "bottom" && keep != "center") return R::failure("keep: top, bottom or center");
      const double before = extrude.distance, after = *change.thickness;
      const double lift = keep == "bottom" ? 0.0 : keep == "top" ? before - after : (before - after) / 2;
      for (gp_Pnt& q : p.points) q.SetZ(q.Z() + lift);
      extrude.distance = after;
    }
  }
  const Status committed = kind == "wall" ? commitWallChange(std::move(object), "Change wall")
                                          : commitModified(std::move(object), "Change " + kind);
  if (!committed) {
    return R::failure("The " + kind + " was not changed: " + committed.message() +
                      " (the edits made to it could not be redone; its shape can still be edited directly)");
  }
  return memberInfo(id);
}

Result<Object> Modeler::memberObject(const MemberSpec& spec) {
  using R = Result<Object>;
  if (const Status valid = geom::validateSection(spec.section); !valid) return R::failure(valid.message());
  if (std::abs(spec.anchor.across) > 1 || std::abs(spec.anchor.up) > 1) return R::failure("Unknown section anchor");
  const gp_Vec along(spec.start, spec.end);
  if (!(along.Magnitude() >= tolerance::kMinDimension)) {
    return R::failure("A member needs two different, finite points");
  }
  auto up = spec.up ? geom::memberUp(gp_Dir(along), *spec.up) : geom::memberUp(gp_Dir(along));
  if (!up) return R::failure(up.error());
  LinearMember member{spec.start, spec.end, *up, spec.roll, spec.section, spec.anchor, spec.section.catalog};
  Object o;
  o.name = spec.name.empty() ? uniqueName(spec.role == "column" ? "Column" : spec.role == "beam" ? "Beam" : "Member")
                             : spec.name;
  o.recipe.base = member;
  // Meaning in the same step (no attribute pass afterwards).
  if (!spec.role.empty()) o.attributes["kind"] = spec.role;
  if (!spec.materialClass.empty()) o.attributes["material_class"] = spec.materialClass;
  return o;
}

Result<ObjectId> Modeler::createMember(const MemberSpec& spec) {
  auto o = memberObject(spec);
  if (!o) return Result<ObjectId>::failure(o.error());
  return addObject(*o, "Member");
}

Result<Modeler::MemberInfo> Modeler::memberInfo(const ObjectId& id) const {
  using R = Result<MemberInfo>;
  const Object* o = document_.find(id);
  if (!o) return R::failure("Object not found");
  const auto expanded = construction::frameMemberObject(document_, *o);
  if (expanded) o = &*expanded;
  const auto* m = std::get_if<LinearMember>(&o->recipe.base);
  if (!m) {
    if (auto other = wallOrSlabInfo(*o)) return *other;
    return R::failure("Not a member, wall or slab made by those tools (no basic sizes to edit; its shape can still be "
                      "edited directly)");
  }
  MemberInfo info;
  info.element = "member";
  info.id = id;
  info.section = geom::sectionName(m->section);
  info.catalog = m->section.catalog;
  info.origin = m->origin;
  info.kind = m->section.kind;
  info.anchor = m->anchor;
  info.edited = !o->recipe.modifiers.empty();
  info.role = attributeOr(*o, "kind");
  info.materialClass = attributeOr(*o, "material_class");
  const double parameterLength = m->start.Distance(m->end);
  if (info.edited) {
    // After other edits the member's own length is what it was made with;
    // what it is now is measured along its axis.
    const double now = extentAlong(o->shape, m->start, gp_Dir(gp_Vec(m->start, m->end)));
    info.fields.push_back({"length", "length along the member axis", "mm", now, "shape", true,
                           "measured on the edited shape; changing it moves the end (a column: its top)"});
  } else {
    info.fields.push_back({"length", "length along the member axis", "mm", parameterLength, "parameter", true, ""});
  }
  const std::string sectionNote =
      info.edited ? "section as made; the edits made since are redone on a changed section, or nothing changes" : "";
  const bool catalogOutline = m->section.kind == geom::Section::Kind::Profile;
  const std::string sizeNote = catalogOutline ? "the catalog section's overall size; change it by choosing another "
                                                "catalog section"
                                              : sectionNote;
  if (m->section.kind == geom::Section::Kind::Circle) {
    info.fields.push_back({"diameter", "section diameter", "mm", m->section.width, "parameter", true, sectionNote});
  } else {
    info.fields.push_back({"width", "section width (across)", "mm", m->section.width, "parameter", !catalogOutline, sizeNote});
    info.fields.push_back({"depth", "section depth (up)", "mm", m->section.depth, "parameter", !catalogOutline, sizeNote});
  }
  if (m->section.kind == geom::Section::Kind::H) {
    info.fields.push_back({"web", "web thickness", "mm", m->section.web, "parameter", true, sectionNote});
    info.fields.push_back({"flange", "flange thickness", "mm", m->section.flange, "parameter", true, sectionNote});
    info.fields.push_back({"radius", "fillet radius", "mm", m->section.radius, "parameter", true, sectionNote});
  }
  info.fields.push_back({"roll", "rotation about the axis", "deg", m->roll * 180.0 / M_PI, "parameter", true, ""});
  return info;
}

std::optional<Result<PushPullResult>> Modeler::pushPullWall(const Object& wall, const TopoDS_Face& worldFace, double distance) {
  using R = Result<PushPullResult>;
  const auto band = wallBand(document_, wall);
  const auto normal = geom::planarFaceNormal(worldFace);
  gp_Pln plane;
  if (!band || !normal || !geom::isPlanarFace(worldFace, &plane)) return std::nullopt;
  const double push = std::get<ExtrudeOp>(band->recipe.modifiers.front()).distance;
  const gp_Pnt start = band->start, far = start.Translated(gp_Vec(band->dir) * band->length);
  auto on = [&](const gp_Pnt& p) { return plane.Distance(p) < tolerance::kLinear; };
  const ObjectId id = wall.id;  // (`wall` is the document's own: gone once the change is made)
  MemberChange change;
  std::string key;
  if (normal->IsParallel(band->dir, 1e-9)) {
    // An end face (not the jamb of an opening, nor a mitred end, which is no such face).
    const bool forward = gp_Vec(*normal).Dot(gp_Vec(band->dir)) > 0;
    if (!on(forward ? far : start)) return std::nullopt;
    if (band->length + distance < tolerance::kMinDimension) return R::failure("The wall would have no length left");
    change.length = band->length + distance;
    change.fixedEnd = forward ? "start" : "end";
    key = "wall.length";
  } else if (normal->Z() > 1.0 - 1e-9) {
    // Its own top (a top cut to a roof is not flat at this height).
    const double top = std::max(start.Z(), start.Z() + push);
    if (!on(gp_Pnt(start.X(), start.Y(), top))) return std::nullopt;
    if (std::abs(push) + distance < tolerance::kMinDimension) return R::failure("The wall would have no height left");
    change.height = std::abs(push) + distance;
    key = "wall.height";
  } else if (normal->IsParallel(band->left, 1e-9)) {
    // A side face: that face moves, the other one and the wall's line stay where they are.
    const bool leftFace = gp_Vec(*normal).Dot(gp_Vec(band->left)) > 0;
    if (!on(start.Translated(gp_Vec(band->left) * (leftFace ? band->leftExt : -band->right)))) return std::nullopt;
    const double thickness = band->right + band->leftExt + distance;
    if (thickness < tolerance::kMinDimension) return R::failure("The wall would have no thickness left");
    Object object = wall;
    Recipe recipe = band->recipe;
    auto& r = std::get<RectangleProfile>(recipe.base);
    double lineOffset = band->lineOffset;  // from the right face
    if (!leftFace) {
      r.plane.origin.Translate(gp_Vec(r.plane.yDir()) * -distance);
      lineOffset += distance;
    }
    r.height = thickness;
    lineOffset = std::clamp(lineOffset, 0.0, thickness);  // a face pushed past the line takes the line with it
    const std::string line = attributeOf(wall, "wall_line");
    if (!(line == "right" && leftFace) && !(line == "left" && !leftFace)) {
      char text[32];
      std::snprintf(text, sizeof text, "%.9g", lineOffset);
      object.attributes["wall_line"] = "offset";
      object.attributes["wall_line_offset"] = text;
    }
    if (band->path.empty()) object.recipe = std::move(recipe);
    else replaceOperand(object.recipe, band->path, 0, std::move(recipe));
    // Lane modeler-c: a wall with openings too: they start at the pushed face where it is now.
    refitOpeningsToBand(document_, object, *band, band->right + (leftFace ? 0.0 : distance), band->leftExt + (leftFace ? distance : 0.0));
    if (const Status committed = commitWallChange(std::move(object), "Push/Pull"); !committed) return R::failure(committed.message());
    return R(PushPullResult{id, "wall.thickness"});
  } else {
    return std::nullopt;
  }
  const auto changed = changeWallOrSlab(id, change);
  if (!changed) return R::failure(changed.error());
  return R(PushPullResult{id, key});
}

Result<Modeler::MemberInfo> Modeler::changeMember(const ObjectId& id, const MemberChange& change) {
  using R = Result<MemberInfo>;
  lastJoins_ = JoinFollow{};
  const Object* current = document_.find(id);
  if (!current) return R::failure("Object not found");
  const auto expanded = construction::frameMemberObject(document_, *current);
  if (expanded) current = &*expanded;
  if (!std::holds_alternative<LinearMember>(current->recipe.base)) {
    if (wallOrSlabInfo(*current)) return changeWallOrSlab(id, change);
    return R::failure("Not a member, wall or slab made by those tools (no basic sizes to edit; its shape can still be "
                      "edited directly)");
  }
  if (change.thickness || change.height || change.keep) {
    return R::failure("A member has no thickness or height: use width, depth and length (nothing was changed)");
  }
  Object object = *current;
  auto& m = std::get<LinearMember>(object.recipe.base);
  if (change.section) {
    if (const Status valid = geom::validateSection(*change.section); !valid) return R::failure(valid.message());
    m.section = *change.section;
    m.origin = change.section->catalog;
  }
  if (change.catalog) {
    const geom::CatalogSection* entry = geom::findSection(*change.catalog);
    if (!entry) return R::failure("No section '" + *change.catalog + "' in the catalog (nothing was changed)");
    m.section = entry->section;
    m.origin = entry->id;
  }
  // The section's own dimensions, all at once (one check of the result).
  geom::Section section = m.section;
  const bool h = section.kind == geom::Section::Kind::H;
  bool own = false;
  auto set = [&](const std::optional<double>& v, double& field, bool applies, const char* name) -> Status {
    if (!v) return Status::success();
    if (!applies) return Status::failure(std::string("A ") + geom::sectionName(section) + " section has no " + name);
    if (std::abs(field - *v) > 1e-12) own = true;
    field = *v;
    return Status::success();
  };
  const bool round = section.kind == geom::Section::Kind::Circle;
  const bool outline = section.kind == geom::Section::Kind::Profile;
  if (outline && (change.width || change.depth || change.web || change.flange || change.radius)) {
    return R::failure("A catalog section (" + geom::sectionName(section) +
                      ") changes size by choosing another catalog section; nothing was changed");
  }
  if (change.diameter) {
    if (!round) return R::failure("Only a round section has a diameter");
    if (std::abs(section.width - *change.diameter) > 1e-12) own = true;
    section.width = section.depth = *change.diameter;
  }
  for (const Status& s : {set(change.width, section.width, !round, "width"), set(change.depth, section.depth, !round, "depth"),
                          set(change.web, section.web, h, "web"), set(change.flange, section.flange, h, "flange"),
                          set(change.radius, section.radius, h, "fillet radius")}) {
    if (!s) return R::failure(s.message());
  }
  if (own) section.catalog.clear();
  if (const Status valid = geom::validateSection(section); !valid) return R::failure(valid.message());
  m.section = section;
  if (change.roll) {
    if (!std::isfinite(*change.roll)) return R::failure("The rotation must be finite");
    m.roll = *change.roll;
  }
  if (change.anchor) {
    if (std::abs(change.anchor->across) > 1 || std::abs(change.anchor->up) > 1) return R::failure("Unknown section anchor");
    // The member stays; its axis line moves to the new anchor.
    auto frame = geom::memberFrame(m.start, m.end, m.up, m.roll);
    if (!frame) return R::failure(frame.error());
    const auto [u0, v0] = geom::anchorOffset(m.section, m.anchor);
    const auto [u1, v1] = geom::anchorOffset(m.section, *change.anchor);
    const gp_Vec shift = gp_Vec(frame->XDirection()) * (u1 - u0) + gp_Vec(frame->YDirection()) * (v1 - v0);
    m.start.Translate(shift);
    m.end.Translate(shift);
    m.anchor = *change.anchor;
  }
  if (change.length) {
    double target = *change.length;
    if (!object.recipe.modifiers.empty()) {
      // Edited since: the measured length is what was asked about.
      const double now = extentAlong(current->shape, std::get<LinearMember>(current->recipe.base).start,
                                     gp_Dir(gp_Vec(m.start, m.end)));
      target = m.start.Distance(m.end) + (*change.length - now);
    }
    if (const Status s = ::sbr::doc::setParameter(object.recipe, "length", target); !s) return R::failure(s.message());
  }
  const Status committed = commitModified(std::move(object), "Change Member");
  if (!committed) {
    return R::failure("The member was not changed: " + committed.message() +
                      " (the edits made to it could not be redone; its shape can still be edited directly)");
  }
  return memberInfo(id);
}

Result<ObjectId> Modeler::createSlab(const std::vector<gp_Pnt>& outline, double top, double thickness) {
  if (outline.size() < 3) return Result<ObjectId>::failure("A slab needs at least three corners");
  if (!(thickness > tolerance::kMinDimension)) return Result<ObjectId>::failure("Slab thickness must be positive");
  std::vector<gp_Pnt> pts;
  for (const gp_Pnt& p : outline) pts.emplace_back(p.X(), p.Y(), top - thickness);
  if (pts.size() > 3 && pts.front().Distance(pts.back()) < tolerance::kLinear) pts.pop_back();
  // Counter-clockwise in plan so that extruding goes up.
  double twiceArea = 0.0;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    const gp_Pnt& p = pts[i];
    const gp_Pnt& q = pts[(i + 1) % pts.size()];
    twiceArea += p.X() * q.Y() - q.X() * p.Y();
  }
  if (std::abs(twiceArea) < tolerance::kMinDimension) return Result<ObjectId>::failure("The slab outline has no area");
  if (twiceArea < 0) std::reverse(pts.begin(), pts.end());
  history_.beginGroup("Slab");
  // docs/193: made as it is (as the walls): a loose face where it starts keeps no hole of it.
  Object profile;
  profile.name = uniqueName("床");
  profile.recipe.base = PolygonProfile{pts};
  auto id = addObject(std::move(profile), "Face");
  if (!id || !extrude(*id, thickness) || !setAttribute({*id}, "kind", "slab")) {
    history_.abortGroup();
    return Result<ObjectId>::failure(id ? "Slab could not be extruded" : id.error());
  }
  // Its top at a level's height: it lies on that level (docs/90 G-02).
  if (const FloorLevel* level = levelAtHeight(document_.settings().levels, top))
    setAttribute({*id}, kTopLevel, level->id);
  history_.endGroup();
  return id;
}

Result<ObjectId> Modeler::placeOpenings(const ObjectId& hostId, const gp_Dir& faceNormal, int count, double width,
                                        double height, double sill, std::optional<double> spacing) {
  return cutOpenings(hostId, faceNormal, count, width, height, sill, spacing, std::nullopt);
}

Result<ObjectId> Modeler::placeOpeningAt(const ObjectId& hostId, const gp_Dir& faceNormal, const gp_Pnt& at,
                                         double width, double height, double sill) {
  return cutOpenings(hostId, faceNormal, 1, width, height, sill, std::nullopt, at);
}

Result<ObjectId> Modeler::withFitting(const ObjectId& hostId, const std::string& fitting,
                                      const std::function<Result<ObjectId>()>& cut) {
  using R = Result<ObjectId>;
  const auto checked = draw::normalizeFitting(fitting);
  if (!checked) return R::failure(checked.status().message());
  const bool none = nlohmann::json::parse(*checked).at("type") == "none";
  if (none) return cut();
  const auto before = openings(hostId);
  const std::size_t had = before ? before->size() : 0;
  history_.beginGroup("Opening");
  const auto made = cut();
  if (!made) {
    history_.abortGroup();
    return made;
  }
  const auto after = openings(*made);
  std::vector<std::size_t> fresh;
  if (after)
    for (std::size_t i = had + 1; i <= after->size(); ++i) fresh.push_back(i);
  if (fresh.empty()) {
    history_.endGroup();
    return made;
  }
  const Status fitted = setOpeningFittings(*made, fresh, *checked);
  if (!fitted) {
    history_.abortGroup();
    return R::failure(fitted.message());
  }
  history_.endGroup();
  return made;
}

Result<ObjectId> Modeler::placeOpeningAt(const ObjectId& hostId, const gp_Dir& faceNormal, const gp_Pnt& at,
                                         double width, double height, double sill, const std::string& fitting) {
  return withFitting(hostId, fitting, [&] { return placeOpeningAt(hostId, faceNormal, at, width, height, sill); });
}

Result<ObjectId> Modeler::placeOpenings(const ObjectId& hostId, const gp_Dir& faceNormal, int count, double width,
                                        double height, double sill, std::optional<double> spacing,
                                        const std::string& fitting) {
  return withFitting(hostId, fitting,
                     [&] { return placeOpenings(hostId, faceNormal, count, width, height, sill, spacing); });
}

Result<ObjectId> Modeler::cutOpenings(const ObjectId& hostId, const gp_Dir& faceNormal, int count, double width,
                                      double height, double sill, std::optional<double> spacing,
                                      std::optional<gp_Pnt> at) {
  using R = Result<ObjectId>;
  if (count < 1 || count > 200) return R::failure("Give 1 to 200 openings");
  if (!(width > tolerance::kMinDimension) || !(height > tolerance::kMinDimension) || sill < 0) {
    return R::failure("Opening sizes must be positive");
  }
  if (std::abs(faceNormal.Z()) > 1e-6) return R::failure("Openings go into a vertical face");
  const Object* host = document_.find(hostId);
  if (!host || host->shape.IsNull()) return R::failure("Object not found");
  const TopoDS_Shape world = document_.worldShape(*host);
  // The outermost plane facing that way: all its faces together (a wall
  // face split by a drawn line is still one wall side).
  // Lane sillwall: a wall with its skirt past the sill: the wall's side is what stands from its foot up (the skirt
  // and the 水切り below it are not where openings go, and sill heights are measured from the wall's foot).
  const auto hostBand = wallBand(document_, *host);
  const double foot = hostBand && host->attributes.count(kSillSkirt) ? hostBand->z0 : -1e300;
  std::vector<std::pair<double, TopoDS_Face>> facing;
  for (TopExp_Explorer e(world, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face f = TopoDS::Face(e.Current());
    const auto ref = geom::FaceRef::fromFace(f);
    if (!ref || !ref->normal.IsEqual(faceNormal, 1e-6)) continue;
    if (foot > -1e299) {
      double top = -1e300;
      for (TopExp_Explorer v(f, TopAbs_VERTEX); v.More(); v.Next()) top = std::max(top, BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Z());
      if (top <= foot + tolerance::kLinear) continue;
    }
    facing.emplace_back(gp_Vec(ref->centroid.XYZ()).Dot(gp_Vec(faceNormal)), f);
  }
  if (facing.empty()) return R::failure("No face of this object faces that way");
  const double best =
      std::max_element(facing.begin(), facing.end(), [](const auto& a, const auto& b) { return a.first < b.first; })
          ->first;
  BRep_Builder sideBuilder;
  TopoDS_Compound side;
  sideBuilder.MakeCompound(side);
  std::optional<TopoDS_Face> face;
  for (const auto& [out, f] : facing) {
    if (out < best - tolerance::kLinear) continue;
    sideBuilder.Add(side, f);
    if (!face) face = f;
  }
  // Face extent: along the wall (u, horizontal) and up; thickness along
  // the normal from the whole shape.
  const gp_Dir u = gp::DZ().Crossed(faceNormal);  // with the normal, gives an upward plane
  double u0 = 1e300, u1 = -1e300, z0 = 1e300, z1 = -1e300, n0 = 1e300, n1 = -1e300;
  for (TopExp_Explorer v(side, TopAbs_VERTEX); v.More(); v.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
    u0 = std::min(u0, gp_Vec(p.XYZ()).Dot(gp_Vec(u)));
    u1 = std::max(u1, gp_Vec(p.XYZ()).Dot(gp_Vec(u)));
    z0 = std::min(z0, p.Z());
    z1 = std::max(z1, p.Z());
  }
  z0 = std::max(z0, foot);
  for (TopExp_Explorer v(world, TopAbs_VERTEX); v.More(); v.Next()) {
    if (BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Z() < foot - tolerance::kLinear) continue;  // the skirt, the 水切り
    const double d = gp_Vec(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).XYZ()).Dot(gp_Vec(faceNormal));
    n0 = std::min(n0, d);
    n1 = std::max(n1, d);
  }
  const double length = u1 - u0, depth = n1 - n0;

  // Openings go through a wall's thickness. From the edge of a slab (or a
  // block deeper than it is tall) the cut would tunnel through the whole
  // object instead.
  const auto kindAttribute = host->attributes.find("kind");
  if ((kindAttribute != host->attributes.end() && kindAttribute->second == "slab") ||
      depth > (z1 - z0) + tolerance::kLinear) {
    return R::failure("Openings go through the side of a wall; this face is the edge of a slab or a block, and the "
                      "cut would run through all of it. For a floor opening, draw a rectangle on the top and "
                      "push it through");
  }
  if (sill + height > z1 - z0 + tolerance::kLinear) return R::failure("The openings are taller than the wall");
  std::vector<double> centres;
  if (at) {
    const double c = gp_Vec(at->XYZ()).Dot(gp_Vec(u));
    if (c - width / 2 < u0 - tolerance::kLinear || c + width / 2 > u1 + tolerance::kLinear) {
      // lane houses4: with the widths, so that the next try is right
      const auto mm = [](double v) { return std::to_string(std::lround(v)); };
      const double out = std::max(u0 - (c - width / 2), (c + width / 2) - u1);
      return R::failure("開口が壁に入りません：壁の面の幅 " + mm(length) + " mm、開口の幅 " + mm(width) + " mm" +
                        (width > length + tolerance::kLinear ? "（幅を " + mm(std::floor(length + 1e-6)) + " mm 以下にするか、広い壁へ移します）"
                                                             : "（壁の端から " + mm(std::ceil(out - 1e-6)) + " mm はみ出します。壁の中の方へその分ずらします）"));
    }
    centres.push_back(c);
  } else if (spacing) {
    if (!(*spacing >= width)) return R::failure("Spacing must be at least the opening width");
    const double mid = 0.5 * (u0 + u1), start = mid - 0.5 * (count - 1) * *spacing;
    for (int k = 0; k < count; ++k) centres.push_back(start + k * *spacing);
    if (centres.front() - width / 2 < u0 - tolerance::kLinear || centres.back() + width / 2 > u1 + tolerance::kLinear) {
      return R::failure("The openings do not fit along the wall");
    }
  } else {
    const double gap = (length - count * width) / (count + 1);
    if (gap < tolerance::kMinDimension) return R::failure("The openings do not fit along the wall");
    for (int k = 0; k < count; ++k) centres.push_back(u0 + gap * (k + 1) + width * (k + 0.5));
  }
  // Openings already in the wall must not be cut into again.
  const std::vector<OpeningExtent> existing = openingExtents(*host, document_.worldTransform(*host));
  for (double c : centres) {
    for (const OpeningExtent& e : existing) {
      if (openingsOverlap(e, faceNormal, c - width / 2, c + width / 2, z0 + sill, z0 + sill + height)) {
        return R::failure("The opening would overlap opening " + std::to_string(e.index));
      }
    }
  }
  // A point on the face plane to place the profiles on.
  const auto ref = geom::FaceRef::fromFace(*face);
  const double planeOffset = gp_Vec(ref->centroid.XYZ()).Dot(gp_Vec(faceNormal));
  // Every opening is cut in one Boolean (the wall minus all of them): one
  // push-through per opening recomputed the whole wall again for each, ever
  // slower as it gained holes (40 openings took minutes). The recipe is the
  // same kind as a push-through: rectangles extruded through, operands
  // 1..n of a Subtract, so they are listed and resized the same way.
  // Openings already there get ids first (and their fittings move to them), so the numbers
  // they had are not needed again.
  Object hostObject = *host;
  ensureOpeningIds(hostObject);
  const gp_Trsf toParent = document_.parentTransform(hostObject).Inverted();
  const std::string name = uniqueName("開口");
  BooleanFeature feature;
  feature.kind = BooleanKind::Subtract;
  feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(hostObject.recipe),
                                            toParent * document_.worldTransform(hostObject), hostObject.name});
  rememberShape(feature.operands.back().recipe, hostObject.shape);
  for (double c : centres) {
    geom::SketchPlane plane;
    plane.normal = faceNormal;
    plane.xDir = u;  // u = Z x n keeps yDir (= n x xDir) pointing up
    gp_XYZ origin = gp_Vec(faceNormal).XYZ() * planeOffset + gp_Vec(u).XYZ() * (c - width / 2);
    origin.SetZ(z0 + sill);
    plane.origin = gp_Pnt(origin);
    Recipe tool;
    tool.base = RectangleProfile{plane, width, height};
    tool.modifiers.push_back(ExtrudeOp{-depth});
    feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(std::move(tool)), toParent, name,
                                              "opening-" + generateObjectId()});
  }
  // The wall stays the same object (its id, tags, what follows it): it only gains openings.
  Object result = hostObject;
  result.transform = gp_Trsf();
  result.recipe = Recipe{};
  result.recipe.base = std::move(feature);
  result.faceMaterials.clear();
  result.hiddenEdges.clear();
  if (const Status built = rebuild(result, document_.regenContext()); !built) return R::failure(built.message());
  // An opening must leave the wall in one piece.
  auto solids = [](const TopoDS_Shape& s) {
    int n = 0;
    for (TopExp_Explorer e(s, TopAbs_SOLID); e.More(); e.Next()) ++n;
    return n;
  };
  if (solids(result.shape) > solids(world)) return R::failure("The opening would cut the wall in two");
  if (std::abs(geom::volume(result.shape) - geom::volume(hostObject.shape)) < tolerance::kLinear) {
    return R::failure("The opening did not cut the wall");
  }
  carryMaterials(result, {{&hostObject, toParent * document_.worldTransform(hostObject)}});
  ChangeSet changes(document_);
  changes.modify(result);
  history_.execute(changes.build("Openings"));
  return result.id;
}

Status Modeler::move(const std::vector<ObjectId>& ids, const gp_Vec& offset) {
  gp_Trsf t;
  t.SetTranslation(offset);
  return transform(ids, t, "Move");
}

Status Modeler::rotate(const std::vector<ObjectId>& ids, const gp_Ax1& axis, double angle) {
  if (!std::isfinite(angle)) return Status::failure("Angle must be finite");
  gp_Trsf t;
  t.SetRotation(axis, angle);
  return transform(ids, t, "Rotate");
}

Result<std::vector<ObjectId>> Modeler::copy(const std::vector<ObjectId>& ids,
                                            const gp_Trsf& worldDelta, int count) {
  if (count < 1 || count > 10000) {
    return Result<std::vector<ObjectId>>::failure("Copy count must be between 1 and 10000");
  }
  const std::vector<ObjectId> roots = topmost(ids);
  if (roots.empty()) return Result<std::vector<ObjectId>>::failure("Nothing selected");
  // What the copies would make in all (each copy repeats the whole content
  // of groups), counted before anything is made; an enclosing step (an AI
  // batch, edit_each) shares one budget with its earlier commands.
  std::size_t perCopy = 0;
  for (const ObjectId& id : roots) perCopy += document_.subtree(id).size();
  const std::size_t spent = history_.groupObjectChanges();
  const std::size_t room = spent < kMaxObjectsPerStep ? kMaxObjectsPerStep - spent : 0;
  if (perCopy * static_cast<std::size_t>(count) > room) {
    return Result<std::vector<ObjectId>>::failure(
        "The copies would make " + std::to_string(perCopy * static_cast<std::size_t>(count)) + " objects (" +
        std::to_string(perCopy) + " per copy x " + std::to_string(count) + "), more than the " +
        std::to_string(room) + " one step may still make; nothing was changed");
  }

  ChangeSet changes(document_);
  std::vector<ObjectId> created;
  std::vector<std::pair<std::map<ObjectId, ObjectId>, std::vector<ObjectId>>> copies;  // per copy k
  gp_Trsf step;  // worldDelta^k
  for (int k = 1; k <= count; ++k) {
    step = worldDelta * step;
    // A copy landing back on the original (a polar array going full
    // circle, e.g. 30 degrees x 12) is not made: it would only double it.
    if (landsOnItself(step)) continue;
    copies.emplace_back();
    for (const ObjectId& id : roots) {
      std::vector<Object> clones = cloneSubtree(id, document_.find(id)->parent, &copies.back().first);
      Object& root = clones.front();
      root.transform = localDelta(document_.parentTransform(root), step) * root.transform;
      created.push_back(root.id);
      copies.back().second.push_back(root.id);
      for (const Object& c : clones) changes.add(c);
    }
  }
  history_.beginGroup(count == 1 ? "Copy" : "Array");
  history_.execute(changes.build(count == 1 ? "Copy" : "Array"));
  for (const auto& [copyOf, made] : copies) refollowCopies(copyOf, made);
  auto settled = settleOverlaps(created);
  if (!settled) {
    history_.abortGroup();
    return Result<std::vector<ObjectId>>::failure(settled.error());
  }
  history_.endGroup();
  return settledIds(created, *settled);
}

Result<Modeler::Clipboard> Modeler::copyToClipboard(const std::vector<ObjectId>& ids) const {
  const std::vector<ObjectId> roots = topmost(ids);
  if (roots.empty()) return Result<Clipboard>::failure("Nothing selected");
  Clipboard clip;
  BRep_Builder builder;
  TopoDS_Compound preview;
  builder.MakeCompound(preview);
  Bnd_Box box;
  for (const ObjectId& root : roots) {
    const Object* r = document_.find(root);
    if (!r) return Result<Clipboard>::failure("Object not found");
    std::vector<Object> clones = cloneSubtree(root, {});
    clones.front().transform = document_.worldTransform(*r);
    for (const ObjectId& id : document_.subtree(root)) {
      const Object* o = document_.find(id);
      if (!o || o->isContainer() || o->shape.IsNull()) continue;
      const TopoDS_Shape world = document_.worldShape(*o);
      builder.Add(preview, world);
      BRepBndLib::Add(world, box);
    }
    for (Object& c : clones) clip.objects.push_back(std::move(c));
  }
  clip.preview = preview;
  if (!box.IsVoid()) {
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    clip.anchor = gp_Pnt(x0, y0, z0);
  }
  return clip;
}

Result<Modeler::Clipboard> Modeler::copyToClipboard(const std::vector<DeleteTarget>& targets) const {
  using R = Result<Clipboard>;
  std::vector<ObjectId> whole;
  for (const DeleteTarget& t : targets) {
    if (t.whole) whole.push_back(t.id);
  }
  Clipboard clip;
  if (!whole.empty()) {
    auto objects = copyToClipboard(whole);
    if (!objects) return objects;
    clip = std::move(objects.value());
  }
  BRep_Builder builder;
  TopoDS_Compound preview;
  builder.MakeCompound(preview);
  Bnd_Box box;
  if (!clip.preview.IsNull()) {
    builder.Add(preview, clip.preview);
    BRepBndLib::Add(clip.preview, box);
  }
  int counter = 0;
  auto add = [&](Object o, const TopoDS_Shape& world) -> Status {
    o.id = "clip-" + std::to_string(++counter);
    if (const Status built = rebuild(o, document_.regenContext()); !built) return built;
    builder.Add(preview, world);
    BRepBndLib::Add(world, box);
    clip.objects.push_back(std::move(o));
    return Status::success();
  };
  for (const DeleteTarget& t : targets) {
    if (t.whole || (t.faces.empty() && t.edges.empty())) continue;
    const Object* owner = document_.find(t.id);
    if (!owner) return R::failure("Object not found");
    // Faces: each its own face, in world coordinates, with its material.
    TopTools_IndexedMapOfShape faceEdges;
    for (const TopoDS_Face& face : t.faces) {
      TopExp::MapShapes(face, TopAbs_EDGE, faceEdges);
      Object o;
      o.name = owner->name + " (face)";
      o.layer = owner->layer;
      o.color = owner->color;
      if (auto m = materialAt(t.id, face)) o.material = m->material;
      const TopoDS_Shape copy = BRepBuilderAPI_Copy(face).Shape();
      o.recipe.base = ImportedShape{copy, "Face of " + owner->name};
      if (const Status s = add(std::move(o), copy); !s) return R::failure(s.message());
    }
    // Edges on their own (not an edge of a copied face): loose lines.
    std::vector<TopoDS_Edge> loose;
    for (const TopoDS_Edge& e : t.edges) {
      bool bounding = false;
      for (int i = 1; i <= faceEdges.Extent() && !bounding; ++i) bounding = faceEdges(i).IsSame(e);
      if (!bounding) loose.push_back(e);
    }
    for (const auto& run : chainRuns(loose)) {
      for (auto& [recipe, kind] : curveRecipes(run)) {
        Object o;
        o.name = kind;
        o.layer = owner->layer;
        o.color = owner->color;
        o.recipe = std::move(recipe);
        Object probe = o;
        if (const Status built = rebuild(probe, document_.regenContext()); !built) return R::failure(built.message());
        if (const Status s = add(std::move(o), probe.shape); !s) return R::failure(s.message());
      }
    }
  }
  if (clip.objects.empty()) return R::failure("Nothing selected");
  clip.preview = preview;
  if (!box.IsVoid()) {
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    clip.anchor = gp_Pnt(x0, y0, z0);
  }
  return clip;
}

Result<std::vector<ObjectId>> Modeler::copyElements(const std::vector<DeleteTarget>& targets,
                                                    const gp_Trsf& worldDelta, int count) {
  using R = Result<std::vector<ObjectId>>;
  if (count < 1 || count > 10000) return R::failure("Copy count must be between 1 and 10000");
  auto clip = copyToClipboard(targets);
  if (!clip) return R::failure(clip.error());
  history_.beginGroup(count == 1 ? "Copy" : "Array");
  std::vector<ObjectId> made;
  gp_Trsf at;
  for (int k = 1; k <= count; ++k) {
    at = worldDelta * at;
    if (landsOnItself(at)) continue;
    auto ids = paste(*clip, at);
    if (!ids) {
      history_.abortGroup();
      return R::failure(ids.error());
    }
    made.insert(made.end(), ids->begin(), ids->end());
  }
  history_.endGroup();
  return made;
}

Result<std::vector<ObjectId>> Modeler::paste(const Clipboard& clipboard, const gp_Trsf& worldDelta) {
  if (clipboard.empty()) return Result<std::vector<ObjectId>>::failure("The clipboard is empty");
  // Instances need their definition (it may have been purged since).
  for (const Object& o : clipboard.objects) {
    if (const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base)) {
      if (!document_.findDefinition(instance->definitionId)) {
        return Result<std::vector<ObjectId>>::failure("The copied component no longer exists");
      }
    }
  }
  gp_Trsf parentWorld;
  if (!activeGroup_.empty()) {
    if (const Object* group = document_.find(activeGroup_)) parentWorld = document_.worldTransform(*group);
  }
  ChangeSet changes(document_);
  std::map<ObjectId, ObjectId> mapping;
  std::vector<ObjectId> created;
  for (const Object& source : clipboard.objects) {
    Object o = source;
    o.id = generateObjectId();
    mapping[source.id] = o.id;
    if (source.parent.empty()) {
      o.parent = activeGroup_;
      o.transform = parentWorld.Inverted() * worldDelta * source.transform;
      created.push_back(o.id);
    } else {
      o.parent = mapping[source.parent];
    }
    changes.add(o);
  }
  history_.beginGroup("Paste");
  history_.execute(changes.build("Paste"));
  refollowCopies(mapping, created);
  // Pasted together they are as they were copied (settled already): only
  // what is there already can overlap them. Nothing there near them: no
  // settling (pasting thousands far off checked each against everything).
  Bnd_Box pastedBox;
  std::unordered_set<ObjectId> pasted;
  for (const ObjectId& id : created) {
    for (const ObjectId& part : document_.subtree(id)) {
      pasted.insert(part);
      if (const Object* o = document_.find(part)) pastedBox.Add(document_.worldBounds(*o));
    }
  }
  pastedBox.Enlarge(tolerance::kMinDimension);
  bool near = false;
  for (const Object& o : document_.objects()) {
    if (o.parent != activeGroup_ || pasted.count(o.id) || o.shape.IsNull()) continue;
    if (!document_.worldBounds(o).IsOut(pastedBox)) {
      near = true;
      break;
    }
  }
  if (!near) {
    history_.endGroup();
    return created;
  }
  auto settled = settleOverlaps(created);
  if (!settled) {
    history_.abortGroup();
    return Result<std::vector<ObjectId>>::failure(settled.error());
  }
  history_.endGroup();
  return settledIds(created, *settled);
}

Status Modeler::setPosition(const ObjectId& id, const gp_Vec& translation) {
  const Object* current = document_.find(id);
  if (!current) return Status::failure("Object not found");
  Object o = *current;
  o.transform.SetTranslationPart(translation);
  ChangeSet changes(document_);
  changes.modify(o);
  refitWallsToRoofs(document_, changes, document_.regenContext());  // lane smallfix6: as align (the corners made again)
  refitStairOpenings(document_, changes, document_.regenContext());
  if (const Status settled = settleMoves(document_, changes, document_.regenContext()); !settled) return settled;
  history_.execute(changes.build("Set Position"));
  return Status::success();
}

// --- following (docs/42) ------------------------------------------------------

Status Modeler::setFollow(const std::vector<ObjectId>& ids, const std::optional<ObjectId>& host) {
  if (ids.empty()) return Status::failure("Nothing selected");
  const Object* h = host ? document_.find(*host) : nullptr;
  if (host && !h) return Status::failure("The object to follow was not found");
  ChangeSet changes(document_);
  for (const ObjectId& id : ids) {
    const Object* current = document_.find(id);
    if (!current) return Status::failure("Object not found");
    Object o = *current;
    if (!host) {
      if (!o.follow) continue;
      o.follow.reset();
      changes.modify(o);
      continue;
    }
    if (id == *host) return Status::failure("An object cannot follow itself");
    // Inside the host (or holding it): it moves with it already.
    for (const ObjectId& part : document_.subtree(id)) {
      if (part == *host) return Status::failure("'" + o.name + "' contains the object to follow");
    }
    for (const ObjectId& part : document_.subtree(*host)) {
      if (part == id) return Status::failure("'" + o.name + "' is inside the object to follow; it moves with it already");
    }
    // Following round in a circle: refused, both stay as they are.
    std::set<ObjectId> seen{id};
    for (const Object* next = h; next && next->follow;) {
      if (!seen.insert(next->follow->host).second || next->follow->host == id) {
        return Status::failure("'" + o.name + "' would end up following itself (through '" + next->name + "')");
      }
      next = document_.find(next->follow->host);
    }
    o.follow = Follow{*host, document_.worldTransform(*h).Inverted() * document_.worldTransform(o), false};
    changes.modify(o);
  }
  history_.execute(changes.build(host ? "Follow" : "Stop Following"));
  return Status::success();
}

Modeler::FollowState Modeler::followState(const ObjectId& id) const {
  const Object* o = document_.find(id);
  if (!o || !o->follow) return FollowState::None;
  return document_.find(o->follow->host) ? FollowState::Active : FollowState::Suspended;
}

namespace {
// Lane fuzz2: what an object names by id (its roof, its wall, its room, the opening of a slab for a stair) after a copy or
// new ids: the copy names the copy. True when something was renamed. (follow and gridPin are the caller's.)
bool renameReferences(Object& o, const std::map<ObjectId, ObjectId>& ids) {
  bool any = false;
  const std::string kind = attributeOf(o, "kind");
  for (const char* key : {kTopRoof, kFlashingOf, kRoofPartOf, "host", "room", "earth_floor_room"}) {
    if (kind == "balcony" && std::string(key) == "host") continue;  // with its place (balconyOfCopy)
    const auto at = o.attributes.find(key);
    if (at == o.attributes.end()) continue;
    if (const auto it = ids.find(at->second); it != ids.end()) at->second = it->second, any = true;
  }
  if (o.attributes.count(kRoofJoins)) {
    std::set<ObjectId> now;
    for (const ObjectId& id : roofJoinIds(o))
      if (const auto it = ids.find(id); it != ids.end()) now.insert(it->second);
    if (!now.empty()) o.attributes[kRoofJoins] = roofJoinText(now), any = true;
  }
  if (const auto pin = o.attributes.find(kWallGridPin); pin != o.attributes.end()) {
    nlohmann::json j = nlohmann::json::parse(pin->second, nullptr, false);
    if (j.is_object() && j.contains("grid") && j["grid"].is_string())
      if (const auto it = ids.find(j["grid"].get<std::string>()); it != ids.end()) j["grid"] = it->second, pin->second = j.dump(), any = true;
  }
  if (kind == "porch") {
    nlohmann::json j = nlohmann::json::parse(attributeOf(o, "porch"), nullptr, false);
    bool named = false;
    if (j.is_object() && j.contains("spec") && j["spec"].is_object())
      for (const char* key : {"canopy", "landing", "roof"})
        if (j["spec"].contains(key) && j["spec"][key].is_string())
          if (const auto it = ids.find(j["spec"][key].get<std::string>()); it != ids.end()) j["spec"][key] = it->second, named = true;
    if (named) o.attributes["porch"] = j.dump(), any = true;
  }
  if (auto* cut = kind == "slab" ? std::get_if<BooleanFeature>(&o.recipe.base) : nullptr)
    for (BooleanOperand& op : cut->operands) {
      if (!slabHoleId(op.id)) continue;
      const auto colon = op.id.find(':');
      if (const auto it = ids.find(op.id.substr(colon + 1)); it != ids.end()) op.id = op.id.substr(0, colon + 1) + it->second, any = true;
    }
  return any;
}

// The place a canopy, a bay window or a porch was made at, kept in its attribute, for a copy put `d` away.
void movePlaceMade(const Document& document, Object& o, const gp_Trsf& d) {
  const std::string kind = attributeOf(o, "kind");
  if (kind != "canopy" && kind != "baywindow" && kind != "porch") return;
  nlohmann::json j = nlohmann::json::parse(attributeOf(o, kind), nullptr, false);
  if (!j.is_object() || !j.contains("face") || !j.contains("out")) return;
  const gp_Pnt face = gp_Pnt(j["face"][0].get<double>(), j["face"][1].get<double>(), 0).Transformed(d);
  const gp_Vec out = gp_Vec(j["out"][0].get<double>(), j["out"][1].get<double>(), 0).Transformed(d);
  j["face"] = {face.X(), face.Y()};
  j["out"] = {out.X(), out.Y()};
  for (const char* z : {"top", "top_z", "bottom_z", "opening_bottom", "fl", "ground_z"})
    if (j.contains(z) && j[z].is_number()) j[z] = j[z].get<double>() + face.Z();
  if (j.contains("min") && j.contains("max"))
    if (const Bnd_Box box = document.worldBounds(o); !box.IsVoid()) {
      j["min"] = {box.CornerMin().X(), box.CornerMin().Y(), box.CornerMin().Z()};
      j["max"] = {box.CornerMax().X(), box.CornerMax().Y(), box.CornerMax().Z()};
    }
  o.attributes[kind] = j.dump();
}
}  // namespace

// Copies and pasted objects that follow something: their copy keeps
// following - the copied host when it was copied with them, otherwise the
// same host from where the copy was put.
void Modeler::refollowCopies(const std::map<ObjectId, ObjectId>& copyOf, const std::vector<ObjectId>& created) {
  ChangeSet changes(document_);
  bool any = false;
  std::map<ObjectId, ObjectId> sourceOf;
  for (const auto& [was, now] : copyOf) sourceOf[now] = was;
  // Lane fuzz2: a balcony copied with its wall is on the copy of the wall, at its height. One round a corner whose other wall was not
  // copied, a mirror image or one moved by hand stays as it was copied.
  const auto balconyOfCopy = [&](const Object& now) -> std::optional<Object> {
    if (attributeText(now, "kind") != "balcony") return std::nullopt;
    const auto source = sourceOf.find(now.id);
    const Object* from = source == sourceOf.end() ? nullptr : document_.find(source->second);
    const auto wall = copyOf.find(attributeText(now, "host"));
    if (!from || wall == copyOf.end() || !balconyParts(from->id)) return std::nullopt;
    const gp_Trsf put = document_.worldTransform(now) * document_.worldTransform(*from).Inverted();
    auto spec = balconySpec(now.id);
    if (!spec || put.IsNegative()) return std::nullopt;
    spec.value().host = wall->second;
    spec.value().top += put.TranslationPart().Z();
    const auto made = balconyObject(document_, spec.value());
    if (!made) return std::nullopt;
    Object o = now;
    o.recipe = made.value().recipe;
    o.transform = document_.parentTransform(now).Inverted();
    o.attributes["host"] = made.value().attributes.at("host");
    o.attributes["balcony"] = made.value().attributes.at("balcony");
    if (!rebuild(o, document_.regenContext()) || o.shape.IsNull()) return std::nullopt;
    return o;
  };
  for (const ObjectId& root : created) {
    for (const ObjectId& id : document_.subtree(root)) {
      const Object* c = document_.find(id);
      if (!c) continue;
      const bool roofPart = c->attributes.count(kRoofPartOf) > 0;  // docs/lanes/roofparts1.md
      const auto balcony = balconyOfCopy(*c);
      Object o = balcony ? *balcony : *c;
      const ObjectId hostWas = attributeText(o, "host");
      bool named = renameReferences(o, copyOf);
      if (const auto host = copyOf.find(hostWas); named && host != copyOf.end())
        if (const Object *a = document_.find(hostWas), *b = document_.find(host->second); a && b)
          movePlaceMade(document_, o, document_.worldTransform(*b) * document_.worldTransform(*a).Inverted());
      // A wall put where no 土台 is under it: without the layers that went down past one.
      if (o.attributes.count(kSillSkirt))
        if (const auto band = wallBand(document_, o); band && !sillUnder(document_, o, *band).found) {
          Object bare = o;
          bare.attributes.erase(kSillSkirt);
          if (applyWallSkirt(document_, bare, document_.regenContext())) o = std::move(bare), named = true;
        }
      if (!c->follow && !c->gridPin && !roofPart && !c->attributes.count(kRoofOpenings) && !balcony && !named) continue;
      // Pinned to a grid copied with it: to the copy. Copied alone: the
      // same grid (docs/43).
      bool touched = roofPart || balcony || named || o.attributes.count(kRoofOpenings) > 0;
      // A part on a roof copied with it: on the copy. Copied alone: on the same roof, where it was put.
      if (roofPart)
        if (const auto it = copyOf.find(o.attributes.at(kRoofPartOf)); it != copyOf.end()) o.attributes[kRoofPartOf] = it->second;
      if (o.gridPin) {
        if (const auto it = copyOf.find(o.gridPin->grid); it != copyOf.end()) {
          o.gridPin->grid = it->second;
          touched = true;
        }
      }
      if (o.follow) {
        touched = true;
        if (const auto it = copyOf.find(o.follow->host); it != copyOf.end()) {
          o.follow->host = it->second;
        } else if (const Object* h = document_.find(o.follow->host)) {
          o.follow->offset = document_.worldTransform(*h).Inverted() * document_.worldTransform(o);
          o.follow->rebase = false;
        } else {
          o.follow->rebase = true;
        }
      }
      if (!touched) continue;
      changes.modify(o);
      any = true;
    }
  }
  if (any) {
    refitRoofParts(document_, changes, document_.regenContext());
    history_.execute(changes.build("Follow"));
  }
}

// --- structure ------------------------------------------------------------------

Result<ObjectId> Modeler::group(const std::vector<ObjectId>& ids, const std::string& name) {
  const std::vector<ObjectId> roots = topmost(ids);
  ObjectId parent;
  const Status same = checkSameParent(roots, parent);
  if (!same) return Result<ObjectId>::failure(same.message());

  Object groupObject;
  groupObject.id = generateObjectId();
  groupObject.parent = parent;
  groupObject.name = name.empty() ? uniqueName("Group") : name;
  groupObject.recipe.base = GroupNode{};

  ChangeSet changes(document_);
  changes.add(groupObject);
  for (const ObjectId& id : roots) {
    Object child = *document_.find(id);
    child.parent = groupObject.id;
    changes.modify(child);
  }
  history_.execute(changes.build("Group"));
  return groupObject.id;
}

Status Modeler::ungroup(const ObjectId& groupId) {
  const Object* g = document_.find(groupId);
  if (!g || g->kind() != ObjectKind::Group) return Status::failure("Not a group");
  const std::string left = madeOn(document_, {groupId});
  if (!left.empty() && std::get<GroupNode>(g->recipe.base).grid)  // lane fuzz1: it was let go of without a word
    return Status::failure("通り芯「" + g->name + "」は" + left + "が使っているので、ほどけません");
  if (!left.empty()) tellBeside("「" + g->name + "」をほどいたので、" + left + "は作り直せなくなりました（取り消しで戻ります）");
  if (!std::get<GroupNode>(g->recipe.base).constructionFrame.empty())
    tellBeside("架構「" + g->name + "」をほどいたので、部材は残りますが、架構としては作り直せなくなりました（取り消しで戻ります）");
  tellPinned(document_, {groupId});
  ChangeSet changes(document_);
  for (const ObjectId& id : document_.children(groupId)) {
    Object child = *document_.find(id);
    child.parent = g->parent;
    child.transform = g->transform * child.transform;
    if (child.material.empty()) child.material = g->material;  // lane fuzz2: what it showed (docs/11)
    changes.modify(child);
  }
  changes.erase(groupId);
  history_.execute(changes.build("Ungroup"));
  return Status::success();
}

namespace {

// Every placement of `definition` (about to replace the stored one) gets its
// geometry again: plain ones share the definition's shape, the others are
// rebuilt with their own parameters / mirror. Overrides of objects or keys
// gone from the definition are dropped.
Status updatePlacements(const Document& document, ChangeSet& changes, const ComponentDefinition& definition,
                        const std::function<void(Object&)>& adjust = {}) {
  std::map<std::string, TopoDS_Shape> shared;
  for (const Object& o : document.objects()) {
    const auto* c = std::get_if<ComponentInstance>(&o.recipe.base);
    if (!c || c->definitionId != definition.id) continue;
    Object updated = o;
    auto& ref = std::get<ComponentInstance>(updated.recipe.base);
    if (!ref.overrides.empty()) {
      std::vector<ParameterOverride> dropped;
      auto variant = applyOverrides(definition, ref.overrides, document.regenContext(), &dropped);
      if (!variant) return Status::failure("'" + o.name + "': " + variant.error());
      ref.overrides.erase(std::remove_if(ref.overrides.begin(), ref.overrides.end(),
        [&](const ParameterOverride& p) {
          return std::find(dropped.begin(), dropped.end(), p) != dropped.end();
        }),
        ref.overrides.end());
    }
    // Placements with the same settings share one shape (and display mesh).
    const std::string key = placementKey(ref);
    auto known = shared.find(key);
    if (known == shared.end()) {
      auto shape = buildInstanceShape(definition, ref, document.regenContext());
      if (!shape) return Status::failure("'" + o.name + "': " + shape.error());
      known = shared.emplace(key, shape.value()).first;
    }
    updated.shape = known->second;
    if (adjust) adjust(updated);
    changes.modify(updated);
  }
  return Status::success();
}

// A rigid transform from its matrix (drops the scale sign two mirrors leave).
gp_Trsf rigid(const gp_Trsf& t) {
  gp_Trsf r;
  r.SetValues(t.Value(1, 1), t.Value(1, 2), t.Value(1, 3), t.Value(1, 4), t.Value(2, 1), t.Value(2, 2),
              t.Value(2, 3), t.Value(2, 4), t.Value(3, 1), t.Value(3, 2), t.Value(3, 3), t.Value(3, 4));
  return r;
}

}  // namespace

Result<ObjectId> Modeler::makeComponent(const std::vector<ObjectId>& ids, const std::string& name) {
  const std::vector<ObjectId> roots = topmost(ids);
  ObjectId parent;
  const Status same = checkSameParent(roots, parent);
  if (!same) return Result<ObjectId>::failure(same.message());

  Bnd_Box box;
  for (const ObjectId& root : roots) {
    for (const ObjectId& id : document_.subtree(root)) {
      const Object* o = document_.find(id);
      if (o->kind() == ObjectKind::Instance) {
        return Result<ObjectId>::failure("Nested components are not supported yet");
      }
      box.Add(geom::exactBounds(document_.worldShape(*o)));
    }
  }
  if (box.IsVoid()) return Result<ObjectId>::failure("Selection has no geometry");

  // The component origin is the lower corner of the selection, as in SketchUp.
  const gp_Trsf parentWorld = parent.empty() ? gp_Trsf() : document_.worldTransform(*document_.find(parent));
  const gp_Pnt origin = box.CornerMin().Transformed(parentWorld.Inverted());
  gp_Trsf toOrigin;
  toOrigin.SetTranslation(gp_Vec(origin.XYZ()).Reversed());

  ComponentDefinition definition;
  definition.id = generateObjectId();
  definition.name = name.empty() ? uniqueName("Component") : name;
  for (const ObjectId& root : roots) {
    for (const ObjectId& id : document_.subtree(root)) {
      Object o = *document_.find(id);
      if (id == root) {
        o.parent.clear();
        o.transform = toOrigin * o.transform;
      }
      definition.objects.push_back(std::move(o));
    }
  }
  auto shape = buildDefinitionShape(definition);
  if (!shape) return Result<ObjectId>::failure(shape.error());
  definition.shape = shape.value();

  Object instance;
  instance.id = generateObjectId();
  instance.parent = parent;
  instance.name = definition.name;
  instance.transform.SetTranslation(gp_Vec(origin.XYZ()));
  instance.recipe.base = ComponentInstance{definition.id, {}, false};
  instance.shape = definition.shape;

  ChangeSet changes(document_);
  changes.putDefinition(definition);
  for (const ObjectId& root : roots) {
    for (const ObjectId& id : document_.subtree(root)) changes.erase(id);
  }
  changes.add(instance);
  history_.execute(changes.build("Make Component"));
  return instance.id;
}

namespace {

// The definition as one placement shows it: its own parameters written in
// and its own stretches baked into the recipe of every object (a StretchOp
// in that object's own coordinates, so it stays parametric). A placement
// both mirrored and stretched, or a component inside, is refused.
Result<ComponentDefinition> placementDefinition(const ComponentDefinition& stored, const ComponentInstance& ref,
                                                const RegenContext& context) {
  using R = Result<ComponentDefinition>;
  auto written = applyOverrides(stored, ref.overrides, context);
  if (!written || ref.stretches.empty()) return written;
  if (ref.mirrored) return R::failure("A placement both mirrored and stretched cannot be baked yet; mirror it back first");
  ComponentDefinition definition = written.value();
  std::map<ObjectId, const Object*> byId;
  for (const Object& o : definition.objects) byId[o.id] = &o;
  // Each object's placement in the definition (its parents' and its own).
  auto chain = [&](const Object& o) {
    gp_Trsf t = o.transform;
    ObjectId parent = o.parent;
    int guard = 0;
    while (!parent.empty() && guard++ < 1000) {
      const auto it = byId.find(parent);
      if (it == byId.end()) break;
      t = it->second->transform * t;
      parent = it->second->parent;
    }
    return t;
  };
  std::vector<gp_Trsf> placements;
  for (const Object& o : definition.objects) placements.push_back(chain(o));
  for (std::size_t i = 0; i < definition.objects.size(); ++i) {
    Object& o = definition.objects[i];
    if (o.kind() == ObjectKind::Group) continue;  // what is in it is stretched
    if (o.kind() == ObjectKind::Instance) {
      return R::failure("A stretched placement with a component inside cannot be baked yet");
    }
    const Object was = o;
    const gp_Trsf toLocal = placements[i].Inverted();
    for (const StretchOp& s : ref.stretches) {
      o.recipe.modifiers.push_back(StretchOp{s.center.Transformed(toLocal), s.xDir.Transformed(toLocal),
                                             s.yDir.Transformed(toLocal), s.fx, s.fy, s.fz});
    }
    if (const Status built = rebuild(o, context); !built) {
      return R::failure("'" + o.name + "' cannot be stretched: " + built.message());
    }
    carryMarksByIndex(was, o);  // lane fuzz2
  }
  auto shape = buildDefinitionShape(definition, context);
  if (!shape) return R::failure(shape.error());
  definition.shape = shape.value();
  return definition;
}

}  // namespace

namespace {
// Lane fuzz2: the parts of a definition given new ids name each other by them.
void renameParts(Object& o, const std::map<ObjectId, ObjectId>& ids) {
  if (o.follow)
    if (const auto it = ids.find(o.follow->host); it != ids.end()) o.follow->host = it->second;
  if (o.gridPin)
    if (const auto it = ids.find(o.gridPin->grid); it != ids.end()) o.gridPin->grid = it->second;
  renameReferences(o, ids);
}
}  // namespace

Result<std::vector<ObjectId>> Modeler::explode(const ObjectId& instanceId) {
  const Object* instance = document_.find(instanceId);
  if (!instance || instance->kind() != ObjectKind::Instance) {
    return Result<std::vector<ObjectId>>::failure("Not a component instance");
  }
  const auto& ref = std::get<ComponentInstance>(instance->recipe.base);
  const ComponentDefinition* stored = document_.findDefinition(ref.definitionId);
  if (!stored) return Result<std::vector<ObjectId>>::failure("Definition not found");
  if (ref.mirrored) {
    // Its pieces would need mirrored placements, which stay rigid here.
    return Result<std::vector<ObjectId>>::failure("A mirrored component cannot be exploded; mirror it back first");
  }
  // Stretched on its own: its pieces come out stretched (baked, LIM-02).
  auto definition = placementDefinition(*stored, ref, document_.regenContext());
  if (!definition) return Result<std::vector<ObjectId>>::failure(definition.error());

  ChangeSet changes(document_);
  std::map<ObjectId, ObjectId> mapping;
  std::vector<ObjectId> roots;
  for (const Object& source : definition.value().objects) mapping[source.id] = generateObjectId();
  for (const Object& source : definition.value().objects) {
    Object o = source;
    o.id = mapping[source.id];
    renameParts(o, mapping);
    if (o.follow && !ref.stretches.empty()) o.follow->rebase = true;  // the parts stand farther apart now
    if (source.parent.empty()) {
      o.parent = instance->parent;
      o.transform = instance->transform * source.transform;
      if (o.material.empty()) o.material = instance->material;  // lane fuzz2: what it showed (docs/11)
      roots.push_back(o.id);
    } else {
      o.parent = mapping[source.parent];
    }
    changes.add(o);
  }
  changes.erase(instanceId);
  history_.execute(changes.build("Explode"));
  return roots;
}

std::vector<Parameter> Modeler::definitionParameters(const std::string& definitionId,
                                                     const ObjectId& objectId) const {
  const ComponentDefinition* d = document_.findDefinition(definitionId);
  if (!d) return {};
  for (const Object& o : d->objects) {
    if (o.id == objectId) return doc::parameters(o.recipe);
  }
  return {};
}

Status Modeler::setDefinitionParameter(const std::string& definitionId, const ObjectId& objectId,
                                       const std::string& key, double value) {
  const ComponentDefinition* current = document_.findDefinition(definitionId);
  if (!current) return Status::failure("Definition not found");
  ComponentDefinition definition = *current;
  bool found = false;
  for (Object& o : definition.objects) {
    if (o.id != objectId) continue;
    found = true;
    const Status changed = doc::setParameter(o.recipe, key, value);
    if (!changed) return changed;
    const Status built = rebuild(o, document_.regenContext());
    if (!built) return built;
  }
  if (!found) return Status::failure("Object not found in definition");
  auto shape = buildDefinitionShape(definition);
  if (!shape) return shape.status();
  definition.shape = shape.value();

  ChangeSet changes(document_);
  changes.putDefinition(definition);
  const Status placed = updatePlacements(document_, changes, definition);
  if (!placed) return placed;
  history_.execute(changes.build("Edit Component"));
  return Status::success();
}

Status Modeler::renameDefinition(const std::string& definitionId, const std::string& name) {
  const ComponentDefinition* current = document_.findDefinition(definitionId);
  if (!current) return Status::failure("Definition not found");
  if (name.empty()) return Status::failure("Name must not be empty");
  ComponentDefinition definition = *current;
  definition.name = name;
  ChangeSet changes(document_);
  changes.putDefinition(definition);
  history_.execute(changes.build("Rename Component"));
  return Status::success();
}

Result<ObjectId> Modeler::boolean(BooleanKind kind, const std::vector<ObjectId>& ids) {
  std::vector<ObjectId> unique;
  for (const ObjectId& id : ids) {
    if (std::find(unique.begin(), unique.end(), id) == unique.end()) unique.push_back(id);
  }
  if (unique.size() < 2) return Result<ObjectId>::failure("Select at least two solids");

  Object result;
  result.id = generateObjectId();
  BooleanFeature feature;
  feature.kind = kind;
  // The result stays in the operands' group when they share one.
  ObjectId parent;
  if (!checkSameParent(unique, parent)) parent.clear();
  const gp_Trsf toParent =
      parent.empty() ? gp_Trsf() : document_.worldTransform(*document_.find(parent)).Inverted();
  result.parent = parent;
  for (const ObjectId& id : unique) {
    const Object* o = document_.find(id);
    if (!o) return Result<ObjectId>::failure("Object not found");
    if (o->locked) return Result<ObjectId>::failure("'" + o->name + "' is locked");  // lane fuzz2: it would be used up
    if (o->kind() != ObjectKind::Solid) {
      return Result<ObjectId>::failure("'" + o->name + "' is not a solid");
    }
    feature.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(o->recipe),
                                              toParent * document_.worldTransform(*o), o->name});
    rememberShape(feature.operands.back().recipe, o->shape);
  }
  const Object& first = *document_.find(unique.front());
  result.color = first.color;
  result.layer = first.layer;
  result.name = uniqueName(toString(kind));
  result.recipe.base = std::move(feature);
  const Status built = rebuild(result, document_.regenContext());
  if (!built) return Result<ObjectId>::failure(built.message());
  std::vector<std::pair<const Object*, gp_Trsf>> inputs;
  for (const ObjectId& id : unique) {
    const Object* o = document_.find(id);
    inputs.emplace_back(o, toParent * document_.worldTransform(*o));
  }
  carryMaterials(result, inputs);

  ChangeSet changes(document_);
  for (const ObjectId& id : unique) changes.erase(id);
  changes.add(result);
  history_.execute(changes.build(std::string("Solid ") + toString(kind)));
  return result.id;
}

// --- files ----------------------------------------------------------------------

void Modeler::newDocument() {
  loadedPath_.clear();  // lane mcpaudit1: no file is open any more
  activeGroup_.clear();
  history_.clear();
  document_.clear();
}

Status Modeler::saveCopy(const std::string& path) const {
  const std::filesystem::path p = std::filesystem::u8path(path);
  std::string extension = p.extension().u8string();
  std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return std::tolower(c); });
  if (extension != ".sbr") return Status::failure("A copy is saved as a .sbr file");
  if (!p.is_absolute()) return Status::failure("Give the copy's full path");
  std::error_code error;
  if (std::filesystem::exists(p, error)) return Status::failure("A file is there already: a copy never replaces one");
  if (!std::filesystem::is_directory(p.parent_path(), error)) return Status::failure("The folder for the copy does not exist");
  return saveDocument(document_, path);
}

Status Modeler::save(const std::string& path, int backups, std::string* backupProblem) {
  const Status saved = saveDocument(document_, path, backups, backupProblem);
  if (saved) history_.markClean();
  return saved;
}

Result<ObjectId> Modeler::beginComponentEdit(const ObjectId& instanceId) {
  const Object* instance = document_.find(instanceId);
  const auto* ref = instance ? std::get_if<ComponentInstance>(&instance->recipe.base) : nullptr;
  if (!ref) return Result<ObjectId>::failure("Not a component instance");
  const ComponentDefinition* definition = document_.findDefinition(ref->definitionId);
  if (!definition) return Result<ObjectId>::failure("Definition not found");
  if (!ref->stretches.empty()) {
    // Editing shows the shared definition; this placement differs from it.
    return Result<ObjectId>::failure(
        "This placement is stretched on its own; edit the shared component from another placement (the edit "
        "applies to this one too), or Make Unique to bake the stretch into a definition of its own and edit that");
  }

  Object group;
  group.id = generateObjectId();
  group.name = definition->name;
  group.parent = instance->parent;
  group.transform = instance->transform;
  group.layer = instance->layer;
  group.color = instance->color;
  group.material = instance->material;
  group.recipe.base = GroupNode{definition->id, instance->id, instance->name, ref->overrides, ref->mirrored};

  ChangeSet changes(document_);
  changes.add(group);
  // The copies keep the definition's ids (placements' own parameters name
  // them); only an id already taken in the document gets a fresh one.
  // Parents follow, top-level ones go into the group.
  std::map<ObjectId, ObjectId> ids;
  for (const Object& o : definition->objects) ids[o.id] = document_.find(o.id) ? generateObjectId() : o.id;
  for (const Object& o : definition->objects) {
    Object copy = o;
    copy.id = ids[o.id];
    copy.parent = o.parent.empty() ? group.id : ids[o.parent];
    changes.add(copy);
  }
  changes.erase(instanceId);
  history_.execute(changes.build("Edit Component"));
  activeGroup_ = group.id;
  return group.id;
}

Status Modeler::endComponentEdit(const ObjectId& editGroupId) {
  const Object* group = document_.find(editGroupId);
  const auto* node = group ? std::get_if<GroupNode>(&group->recipe.base) : nullptr;
  if (!node || node->editingDefinition.empty()) return Status::failure("Not a component being edited");
  const ComponentDefinition* current = document_.findDefinition(node->editingDefinition);
  if (!current) return Status::failure("Definition not found");

  ComponentDefinition definition = *current;
  definition.objects.clear();
  for (const ObjectId& id : document_.subtree(editGroupId)) {
    if (id == editGroupId) continue;
    Object o = *document_.find(id);
    if (o.parent == editGroupId) o.parent.clear();
    definition.objects.push_back(o);
  }
  if (definition.objects.empty()) {
    return Status::failure("The component would be empty; delete the instance instead");
  }
  auto shape = buildDefinitionShape(definition, document_.regenContext());
  if (!shape) return shape.status();
  definition.shape = shape.value();

  Object instance;
  instance.id = node->editingInstance.empty() ? generateObjectId() : node->editingInstance;
  instance.name = node->editingInstanceName.empty() ? definition.name : node->editingInstanceName;
  instance.parent = group->parent;
  instance.transform = group->transform;
  instance.layer = group->layer;
  instance.color = group->color;
  instance.material = group->material;
  ComponentInstance ref{definition.id, node->editingOverrides, node->editingMirrored};
  std::vector<ParameterOverride> dropped;
  if (!ref.overrides.empty()) {
    auto variant = applyOverrides(definition, ref.overrides, document_.regenContext(), &dropped);
    if (!variant) return Status::failure("'" + instance.name + "': " + variant.error());
    ref.overrides.erase(std::remove_if(ref.overrides.begin(), ref.overrides.end(),
      [&](const ParameterOverride& p) {
        return std::find(dropped.begin(), dropped.end(), p) != dropped.end();
      }),
      ref.overrides.end());
  }
  auto own = buildInstanceShape(definition, ref, document_.regenContext());
  if (!own) return own.status();
  instance.recipe.base = ref;
  instance.shape = own.value();

  ChangeSet changes(document_);
  changes.putDefinition(definition);
  const Status placed = updatePlacements(document_, changes, definition);
  if (!placed) return placed;
  for (const ObjectId& id : document_.subtree(editGroupId)) changes.erase(id);
  changes.add(instance);
  history_.execute(changes.build("Edit Component"));
  if (activeGroup_ == editGroupId || document_.find(activeGroup_) == nullptr) activeGroup_.clear();
  return Status::success();
}

std::optional<ObjectId> Modeler::componentEditGroup(const ObjectId& id) const {
  for (const Object* o = document_.find(id); o; o = document_.find(o->parent)) {
    const auto* node = std::get_if<GroupNode>(&o->recipe.base);
    if (node && !node->editingDefinition.empty()) return o->id;
    if (o->parent.empty()) break;
  }
  return std::nullopt;
}

int Modeler::instanceCount(const std::string& definitionId) const {
  int n = 0;
  for (const Object& o : document_.objects()) {
    const auto* c = std::get_if<ComponentInstance>(&o.recipe.base);
    n += c && c->definitionId == definitionId;
  }
  return n;
}

std::vector<Modeler::PlacementParameter> Modeler::placementParameters(const ObjectId& instanceId) const {
  std::vector<PlacementParameter> out;
  const Object* instance = document_.find(instanceId);
  const auto* ref = instance ? std::get_if<ComponentInstance>(&instance->recipe.base) : nullptr;
  const ComponentDefinition* d = ref ? document_.findDefinition(ref->definitionId) : nullptr;
  if (!d) return out;
  for (const Object& o : d->objects) {
    for (const Parameter& p : doc::parameters(o.recipe)) {
      PlacementParameter row{o.id, o.name, p, p.value, false};
      for (const ParameterOverride& own : ref->overrides) {
        if (own.object == o.id && own.key == p.key) {
          row.parameter.value = own.value;
          row.own = true;
        }
      }
      out.push_back(row);
    }
  }
  return out;
}

namespace {

// Replaces the placement's settings and rebuilds its geometry.
Status changePlacement(Document& document, CommandStack& history, const Object& instance, ComponentInstance ref,
                       const std::string& name) {
  auto shape = doc::regenerate(Recipe{ref}, document.regenContext());
  if (!shape) return shape.status();
  Object updated = instance;
  updated.recipe.base = std::move(ref);
  updated.shape = shape.value();
  ChangeSet changes(document);
  changes.modify(updated);
  history.execute(changes.build(name));
  return Status::success();
}

}  // namespace

Status Modeler::setPlacementParameter(const ObjectId& instanceId, const ObjectId& objectId, const std::string& key,
                                      double value) {
  const Object* instance = document_.find(instanceId);
  const auto* current = instance ? std::get_if<ComponentInstance>(&instance->recipe.base) : nullptr;
  if (!current) return Status::failure("Not a component instance");
  if (instance->locked) return Status::failure("The object is locked");
  std::optional<double> shared;
  for (const PlacementParameter& p : placementParameters(instanceId)) {
    if (p.object == objectId && p.parameter.key == key) shared = p.shared;
  }
  if (!shared) return Status::failure("The component has no parameter '" + key + "' on that object");
  ComponentInstance ref = *current;
  ref.overrides.erase(std::remove_if(ref.overrides.begin(), ref.overrides.end(),
                                     [&](const ParameterOverride& p) { return p.object == objectId && p.key == key; }),
                      ref.overrides.end());
  if (std::abs(value - *shared) > 1e-9) ref.overrides.push_back({objectId, key, value});
  return changePlacement(document_, history_, *instance, std::move(ref), "Edit Placement");
}

Status Modeler::clearPlacementParameters(const ObjectId& instanceId) {
  const Object* instance = document_.find(instanceId);
  const auto* current = instance ? std::get_if<ComponentInstance>(&instance->recipe.base) : nullptr;
  if (!current) return Status::failure("Not a component instance");
  if (current->overrides.empty()) return Status::success();
  ComponentInstance ref = *current;
  ref.overrides.clear();
  return changePlacement(document_, history_, *instance, std::move(ref), "Reset Placement");
}

Result<std::string> Modeler::makeUnique(const ObjectId& instanceId) {
  using R = Result<std::string>;
  const Object* instance = document_.find(instanceId);
  const auto* ref = instance ? std::get_if<ComponentInstance>(&instance->recipe.base) : nullptr;
  if (!ref) return R::failure("Not a component instance");
  const ComponentDefinition* stored = document_.findDefinition(ref->definitionId);
  if (!stored) return R::failure("Definition not found");
  // The only placement: nothing to separate - unless it is stretched on its
  // own, then the stretch is baked into the definition (LIM-02).
  const bool only = document_.instanceCount(stored->id) < 2;
  if (only && ref->stretches.empty()) return R::failure("This is already the only placement of the component");
  auto written = placementDefinition(*stored, *ref, document_.regenContext());
  if (!written) return R::failure(written.error());

  ComponentDefinition definition = written.value();
  if (only) {
    // Baked into its own definition, the placement plain again.
    Object updated = *instance;
    auto& own = std::get<ComponentInstance>(updated.recipe.base);
    own.overrides.clear();
    own.stretches.clear();
    auto shape = buildInstanceShape(definition, own, document_.regenContext());
    if (!shape) return R::failure(shape.error());
    updated.shape = shape.value();
    ChangeSet changes(document_);
    changes.putDefinition(definition);
    changes.modify(updated);
    history_.execute(changes.build("Make Unique"));
    return definition.id;
  }
  definition.id = generateObjectId();
  // "Door" -> "Door #2", the first free number.
  for (int n = 2;; ++n) {
    const std::string name = stored->name + " #" + std::to_string(n);
    bool taken = false;
    for (const ComponentDefinition& d : document_.definitions()) taken = taken || d.name == name;
    if (!taken) {
      definition.name = name;
      break;
    }
  }
  std::map<ObjectId, ObjectId> ids;
  for (const Object& o : definition.objects) ids[o.id] = generateObjectId();
  for (Object& o : definition.objects) {
    o.id = ids[o.id];
    if (!o.parent.empty()) o.parent = ids[o.parent];
    renameParts(o, ids);
  }

  Object updated = *instance;
  ComponentInstance own{definition.id, {}, ref->mirrored, {}};  // its stretches are in the definition now
  auto shape = buildInstanceShape(definition, own, document_.regenContext());
  if (!shape) return R::failure(shape.error());
  updated.recipe.base = own;
  updated.shape = shape.value();
  if (updated.name == stored->name) updated.name = definition.name;

  ChangeSet changes(document_);
  changes.putDefinition(definition);
  changes.modify(updated);
  history_.execute(changes.build("Make Unique"));
  return definition.id;
}

Status Modeler::mirrorPlacement(const ObjectId& instanceId, int axis) {
  const Object* instance = document_.find(instanceId);
  const auto* current = instance ? std::get_if<ComponentInstance>(&instance->recipe.base) : nullptr;
  if (!current) return Status::failure("Not a component instance");
  if (axis < 0 || axis > 2) return Status::failure("Axis must be 0 (red), 1 (green) or 2 (blue)");
  if (instance->locked) return Status::failure("The object is locked");
  // In the parent's frame: mirror across the plane through the placement's
  // centre, normal to its axis. The new placement is that mirror composed
  // with the old one and the definition mirror, which is rigid again.
  const gp_Trsf& placement = instance->transform;
  const Bnd_Box box = geom::exactBounds(instance->shape.Moved(TopLoc_Location(placement)));
  if (box.IsVoid()) return Status::failure("The component has no geometry");
  const gp_Pnt center((box.CornerMin().XYZ() + box.CornerMax().XYZ()) / 2.0);
  const gp_Dir normal = gp_Dir(axis == 0 ? gp::DX() : axis == 1 ? gp::DY() : gp::DZ()).Transformed(placement);
  gp_Trsf across;
  across.SetMirror(gp_Ax2(center, normal));

  ComponentInstance ref = *current;
  ref.mirrored = !ref.mirrored;
  auto shape = doc::regenerate(Recipe{ref}, document_.regenContext());
  if (!shape) return shape.status();
  Object updated = *instance;
  updated.transform = rigid(across * placement * componentMirror());
  updated.recipe.base = ref;
  updated.shape = shape.value();
  ChangeSet changes(document_);
  changes.modify(updated);
  history_.execute(changes.build("Mirror"));
  return Status::success();
}

Status Modeler::setComponentOrigin(const ObjectId& instanceId, const gp_Pnt& worldOrigin,
                                   const std::optional<gp_Dir>& xDirection) {
  const Object* instance = document_.find(instanceId);
  const auto* ref = instance ? std::get_if<ComponentInstance>(&instance->recipe.base) : nullptr;
  if (!ref) return Status::failure("Not a component instance");
  const ComponentDefinition* stored = document_.findDefinition(ref->definitionId);
  if (!stored) return Status::failure("Definition not found");

  // The new frame in definition coordinates: T maps it to the old one.
  gp_Trsf toDefinition = document_.worldTransform(*instance).Inverted();
  if (ref->mirrored) toDefinition = componentMirror() * toDefinition;
  const gp_Pnt origin = worldOrigin.Transformed(toDefinition);
  gp_Trsf frame;
  if (xDirection) {
    const gp_Vec x = gp_Vec(*xDirection).Transformed(toDefinition);
    if (std::hypot(x.X(), x.Y()) < 1e-9) return Status::failure("The red axis must not point along the blue axis");
    frame.SetRotation(gp_Ax1(gp::Origin(), gp::DZ()), std::atan2(x.Y(), x.X()));
  }
  gp_Trsf shift;
  shift.SetTranslation(gp_Vec(origin.XYZ()));
  frame = rigid(shift * frame);

  ComponentDefinition definition = *stored;
  const gp_Trsf back = frame.Inverted();
  for (Object& o : definition.objects) {
    if (o.parent.empty()) o.transform = back * o.transform;
  }
  auto shape = buildDefinitionShape(definition, document_.regenContext());
  if (!shape) return shape.status();
  definition.shape = shape.value();

  ChangeSet changes(document_);
  changes.putDefinition(definition);
  // Placements move by the frame (seen through their mirror) so nothing moves.
  const Status placed = updatePlacements(document_, changes, definition, [&](Object& o) {
    const bool mirrored = std::get<ComponentInstance>(o.recipe.base).mirrored;
    o.transform = mirrored ? rigid(o.transform * componentMirror() * frame * componentMirror())
                           : rigid(o.transform * frame);
  });
  if (!placed) return placed;
  history_.execute(changes.build("Set Component Axes"));
  return Status::success();
}

void Modeler::copyFrom(const Modeler& other) {
  history_.startAt(other.history_.revision());  // lane fuzz2: an expected_revision previewed there holds here
  document_.clear();
  document_.settings() = other.document_.settings();
  for (const Material& mat : other.document_.materials()) document_.putMaterial(mat);
  for (const auto& [hash, image] : other.document_.images()) document_.addImage(image.bytes, image.name);
  for (const ComponentDefinition& d : other.document_.definitions()) document_.putDefinition(d);
  for (const Object& o : other.document_.objects()) document_.insert(o);
  activeGroup_ = other.activeGroup_;
  heldClipboard_ = other.heldClipboard_;  // lane mcpaudit1: a preview of a paste
}

std::vector<std::string> Modeler::verifyRecipes(std::size_t& cursor, std::size_t budget) const {
  std::vector<std::string> warnings;
  const auto& objects = document_.objects();
  const RegenContext context = document_.regenContext();
  if (cursor == 0) {
    // Component definitions once: placements only reference them.
    for (const ComponentDefinition& d : document_.definitions()) {
      for (const Object& o : d.objects) {
        if (o.shape.IsNull() || o.isContainer()) continue;
        if (auto w = checkRecipe(o, context)) warnings.push_back(d.name + ": " + *w);
      }
    }
  }
  for (std::size_t end = std::min(objects.size(), cursor + budget); cursor < end; ++cursor) {
    const Object& o = objects[cursor];
    if (o.shape.IsNull() || o.isContainer() || std::holds_alternative<ComponentInstance>(o.recipe.base)) continue;
    if (auto w = checkRecipe(o, context)) warnings.push_back(*w);
  }
  return warnings;
}

Status Modeler::load(const std::string& path, std::vector<std::string>* warnings, bool verifyRecipes) {
  SBR_PROBE("Modeler::load");
  probe::Laps laps("Modeler::load");
  Document loaded;
  // Lane perfprobe: checking the recipes against the stored shapes only gives warnings; with nobody to read them (the AI's
  // open, sbr_cli) it is not done (3-4 s on 例題H). The stored shapes are what is kept either way, and a shape that cannot
  // be read is still made from its recipe.
  const Status status = loadDocument(loaded, path, warnings, verifyRecipes && warnings);
  laps("read");
  if (!status) return status;
  loadedPath_ = path;
  activeGroup_.clear();
  history_.clear();
  document_.clear();
  document_.settings() = loaded.settings();
  for (const Material& mat : loaded.materials()) document_.putMaterial(mat);
  for (const auto& [hash, image] : loaded.images()) document_.addImage(image.bytes, image.name);
  for (const ComponentDefinition& d : loaded.definitions()) document_.putDefinition(d);
  for (const Object& o : loaded.objects()) document_.insert(o);
  laps("into the modeler's document");
  return Status::success();
}

std::vector<Modeler::FittingPart> Modeler::fittingParts(const std::vector<ObjectId>& wanted) const {
  std::vector<FittingPart> out;
  std::set<std::string> hosts;
  for (const ObjectId& id : wanted)
    if (document_.find(id) && document_.isVisible(id)) hosts.insert(id);  // walls, and the bay windows' own panes
  if (hosts.empty()) return out;
  std::map<std::string, std::string> marks;  // wall:opening -> AW1 ...
  const OpeningSchedule schedule = openingSchedule(document_);
  for (const OpeningRow& row : schedule.rows) marks[row.host + ":" + row.openingId] = row.mark;
  std::map<std::string, std::size_t> made;  // one part for each frame, glass and leaf of an opening
  BRep_Builder builder;
  for (const draw::FittingSolid& s : draw::fittingSolids(document_, &hosts)) {
    if (s.part == "symbol") continue;
    const std::string opening = s.host + ":" + s.openingId;
    const auto [it, fresh] = made.try_emplace(opening + ":" + s.part, out.size());
    if (fresh) {
      FittingPart part;
      TopoDS_Compound compound;
      builder.MakeCompound(compound);
      part.shape = compound;
      part.host = s.host;
      const auto mark = marks.find(opening);
      const bool glass = s.part == "glass", leaf = s.part == "leaf";
      const char* what = glass ? "ガラス" : leaf ? "扉" : s.part == "sash" ? "障子" : s.part == "cover" ? "雨戸・シャッター" : s.part == "handle" ? "取っ手" : "枠";
      part.name = (mark != marks.end() && !mark->second.empty() ? mark->second : std::string("建具")) + " " + what;
      part.material = std::string("建具 ") + what;
      if (const Object* host = document_.find(s.host)) part.layer = host->layer == "Default" ? std::string() : host->layer;
      if (glass) part.color = {0.62, 0.80, 0.92, 0.45};
      else if (leaf) part.color = {0.72, 0.56, 0.38, 1.0};
      else part.color = {0.30, 0.30, 0.32, 1.0};
      out.push_back(part);
    }
    builder.Add(out[it->second].shape, s.shape);
  }
  return out;
}

std::vector<geom::NamedShape> Modeler::exportParts(const std::vector<ObjectId>& ids) const {
  std::vector<ObjectId> wanted;
  if (ids.empty()) {
    for (const Object& o : document_.objects()) wanted.push_back(o.id);
  } else {
    for (const ObjectId& root : topmost(ids)) {
      for (const ObjectId& id : document_.subtree(root)) wanted.push_back(id);
    }
  }
  std::vector<geom::NamedShape> parts;
  for (const ObjectId& id : wanted) {
    const Object* o = document_.find(id);
    // Annotations are drawing aids, not model geometry.
    if (!o || o->shape.IsNull() || !document_.isVisible(id) || o->kind() == ObjectKind::Annotation ||
        o->kind() == ObjectKind::Guide) {
      continue;
    }
    parts.push_back(geom::NamedShape{document_.worldShape(*o), shownName(o->name),  // as the screen names it ("壁 1")
                                     [&] {
                                       const Color c = document_.displayColor(*o);  // per-face colours: not yet
                                       return std::array<double, 3>{c.r, c.g, c.b};
                                     }(),
                                     o->layer == "Default" ? std::string() : o->layer});
    auto& texts = parts.back().texts;
    texts.emplace_back("sbr_id", o->id);
    for (const char* key : {"kind", "wall_type_name", "type_name", "material_class"})
      if (const std::string value = attributeOf(*o, key); !value.empty()) texts.emplace_back(key, value);
    if (const Material* m = document_.findMaterial(document_.inheritedMaterial(*o))) texts.emplace_back("material", m->name);
  }
  for (const FittingPart& f : fittingParts(wanted))
    parts.push_back(geom::NamedShape{f.shape, f.name, std::array<double, 3>{f.color[0], f.color[1], f.color[2]}, f.layer,
                                     {{"kind", "opening_fitting"}, {"material", f.material}, {"host", f.host}}});
  return parts;
}

Status Modeler::exportStep(const std::string& path, const std::vector<ObjectId>& ids) const {
  const auto parts = exportParts(ids);
  if (parts.empty()) return Status::failure("Nothing to export");
  return geom::writeStepParts(parts, path);
}

Status Modeler::exportGltf(const std::string& path, const std::vector<ObjectId>& ids,
                           const geom::GltfExportOptions& options) const {
  for (const ObjectId& id : ids) {
    if (!document_.find(id)) return Status::failure("Object not found");
  }
  std::vector<ObjectId> wanted;
  if (ids.empty()) {
    for (const Object& o : document_.objects()) wanted.push_back(o.id);
  } else {
    for (const ObjectId& root : topmost(ids)) {
      for (const ObjectId& id : document_.subtree(root)) wanted.push_back(id);
    }
  }
  std::vector<geom::GltfPart> parts;
  for (const ObjectId& id : wanted) {
    const Object* o = document_.find(id);
    if (!o || o->shape.IsNull() || !document_.isVisible(id)) continue;
    // Only what has faces: lines, dimensions and guides do not render.
    if (o->kind() == ObjectKind::Annotation || o->kind() == ObjectKind::Guide || o->kind() == ObjectKind::Curve) continue;
    geom::GltfPart part;
    part.shape = document_.worldShape(*o);
    part.name = shownName(o->name);
    const Color c = document_.displayColor(*o);  // per-face materials: not yet
    part.color = {c.r, c.g, c.b, document_.displayOpacity(*o)};
    if (const Material* m = document_.findMaterial(document_.inheritedMaterial(*o))) {
      part.materialName = m->name;
      part.metallic = m->metallic;
      part.roughness = m->roughness;
    }
    parts.push_back(part);
  }
  for (const FittingPart& f : fittingParts(wanted)) {
    geom::GltfPart part;
    part.shape = f.shape;
    part.name = f.name;
    part.materialName = f.material;
    part.color = f.color;
    part.roughness = f.color[3] < 1.0 ? 0.1 : 0.6;
    parts.push_back(part);
  }
  if (parts.empty()) return Status::failure("Nothing to export");
  return geom::writeGltf(parts, path, options);
}

Status Modeler::export3dm(const std::string& path, const std::vector<ObjectId>& ids) const {
  const auto parts = exportParts(ids);
  if (parts.empty()) return Status::failure("Nothing to export");
  return geom::write3dm(parts, path);
}

Status Modeler::exportCollada(const std::string& path, const std::vector<ObjectId>& ids,
                              const geom::ColladaExportOptions& options) const {
  const auto coloured = colouredParts(ids);
  if (!coloured) return coloured.status();
  std::vector<geom::ColladaPart> parts = *coloured;
  for (geom::ColladaPart& part : parts) part.name = shownName(part.name);
  // Not into SketchUp's file: what comes back from it is matched with the model's objects (syncSkp).
  std::vector<ObjectId> wanted;
  if (ids.empty()) {
    for (const Object& o : document_.objects()) wanted.push_back(o.id);
  } else {
    for (const ObjectId& root : topmost(ids))
      for (const ObjectId& id : document_.subtree(root)) wanted.push_back(id);
  }
  for (const FittingPart& f : fittingParts(wanted)) {
    geom::ColladaPart part;
    part.shape = f.shape;
    part.name = f.name;
    part.color = {f.color[0], f.color[1], f.color[2], f.color[3]};
    parts.push_back(std::move(part));
  }
  return geom::writeCollada(parts, path, options);
}

Status Modeler::exportSkp(const std::string& path, const std::vector<ObjectId>& ids, const geom::SkpExportOptions& options) const {
  const auto parts = colouredParts(ids);
  if (!parts) return parts.status();
  return geom::writeSkp(*parts, path, options);
}

Result<std::vector<geom::ColladaPart>> Modeler::colouredParts(const std::vector<ObjectId>& ids) const {
  using R = Result<std::vector<geom::ColladaPart>>;
  for (const ObjectId& id : ids) {
    if (!document_.find(id)) return R::failure("Object not found");
  }
  std::vector<ObjectId> wanted;
  if (ids.empty()) {
    for (const Object& o : document_.objects()) wanted.push_back(o.id);
  } else {
    for (const ObjectId& root : topmost(ids)) {
      for (const ObjectId& id : document_.subtree(root)) wanted.push_back(id);
    }
  }
  auto colorOf = [&](const std::string& materialId, const Color& fallback) {
    if (const Material* m = document_.findMaterial(materialId)) return geom::ColladaColor{m->color.r, m->color.g, m->color.b, m->opacity};
    return geom::ColladaColor{fallback.r, fallback.g, fallback.b, 1.0};
  };
  std::vector<geom::ColladaPart> parts;
  for (const ObjectId& id : wanted) {
    const Object* o = document_.find(id);
    if (!o || o->shape.IsNull() || !document_.isVisible(id) || o->kind() == ObjectKind::Annotation ||
        o->kind() == ObjectKind::Guide || o->kind() == ObjectKind::Image) {
      continue;
    }
    geom::ColladaPart part;
    part.shape = document_.worldShape(*o);
    part.name = o->name;
    // docs/183: its tag and information (for SketchUp; COLLADA leaves them out).
    part.layer = o->layer;
    part.attributes = o->attributes;
    part.attributes["sbr_id"] = o->id;
    part.color = colorOf(document_.inheritedMaterial(*o), document_.displayColor(*o));
    std::map<int, geom::ColladaColor> faceColors;
    if (const auto* instance = std::get_if<ComponentInstance>(&o->recipe.base)) {
      const auto scale = componentUniformScale(*instance);
      const ComponentDefinition* d = document_.findDefinition(instance->definitionId);
      if (scale && d) {
        if (o->faceMaterials.empty()) {
          part.definition = d->id;
          part.definitionName = d->name;
          part.localShape = d->shape;
          part.placement = document_.worldTransform(*o) * *scale;
        }

        for (const auto& [index, material] : componentFaceMaterials(*d, o->shape))
          faceColors[index] = colorOf(material, o->color);
      }
    }
    for (const auto& [index, material] : resolveFaceMaterials(*o).faces)
      faceColors[index] = colorOf(material, document_.displayColor(*o));
    part.faceColors.assign(faceColors.begin(), faceColors.end());
    parts.push_back(std::move(part));
  }
  if (parts.empty()) return R::failure("Nothing to export");
  return parts;
}

Result<std::vector<ObjectId>> Modeler::importCollada(const std::string& path, geom::ColladaReport* report) {
  auto parts = geom::readCollada(path, report);
  if (!parts) return Result<std::vector<ObjectId>>::failure(parts.error());
  return addColouredParts(*parts, path, "Import COLLADA");
}

Result<std::vector<ObjectId>> Modeler::importSkp(const std::string& path, geom::SkpReport* report) {
  auto parts = geom::readSkp(path, report);
  if (!parts) return Result<std::vector<ObjectId>>::failure(parts.error());
  return addColouredParts(*parts, path, "Import SketchUp");
}

namespace {
// A placement written by writeSkp (the 3 x 4 matrix row by row); none when unreadable.
std::optional<gp_Trsf> placementFrom(const std::string& text) {
  std::istringstream in(text);
  double v[12];
  for (double& x : v)
    if (!(in >> x)) return std::nullopt;
  try {
    gp_Trsf t;
    t.SetValues(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11]);
    return t;
  } catch (...) {
    return std::nullopt;
  }
}

bool nearlySame(const gp_Trsf& a, const gp_Trsf& b) {
  for (int r = 1; r <= 3; ++r) {
    for (int c = 1; c <= 3; ++c)
      if (std::abs(a.Value(r, c) - b.Value(r, c)) > 1e-7) return false;
    if (std::abs(a.Value(r, 4) - b.Value(r, 4)) > 0.01) return false;
  }
  return true;
}

// The same shape, as far as a mesh read back can tell: the same box (1 mm) and, for solids,
// the same volume (2 %: curved faces come back as facets).
bool sameShape(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  const Bnd_Box ba = geom::exactBounds(a), bb = geom::exactBounds(b);
  if (ba.IsVoid() || bb.IsVoid()) return ba.IsVoid() == bb.IsVoid();
  double a0, a1, a2, a3, a4, a5, b0, b1, b2, b3, b4, b5;
  ba.Get(a0, a1, a2, a3, a4, a5);
  bb.Get(b0, b1, b2, b3, b4, b5);
  const double d[6] = {a0 - b0, a1 - b1, a2 - b2, a3 - b3, a4 - b4, a5 - b5};
  for (const double x : d)
    if (std::abs(x) > 1.0) return false;
  const double va = geom::volume(a), vb = geom::volume(b);
  if (std::abs(va) > 1.0 || std::abs(vb) > 1.0)
    if (std::abs(va - vb) > 0.02 * std::max(std::abs(va), std::abs(vb))) return false;
  return true;
}
}  // namespace

Result<Modeler::SkpSync> Modeler::syncSkp(const std::string& path, bool replaceEdited, bool removeMissing) {
  using R = Result<SkpSync>;
  SkpSync out;
  auto parts = geom::readSkp(path, &out.report);
  if (!parts) return R::failure(parts.error());
  // First decide everything against the model as it is; then change it.
  std::vector<geom::ColladaPart> fresh;
  std::vector<std::pair<gp_Trsf, std::vector<ObjectId>>> moves;  // objects moved alike, together
  std::vector<std::pair<ObjectId, const geom::ColladaPart*>> replacements;
  std::set<ObjectId> seen;
  for (const geom::ColladaPart& part : *parts) {
    const auto source = part.attributes.find("sbr_id");
    const Object* o = source == part.attributes.end() ? nullptr : document_.find(source->second);
    if (!o || seen.count(o->id)) {
      fresh.push_back(part);
      continue;
    }
    seen.insert(o->id);
    if (o->locked) {
      out.locked.push_back(o->id);
      continue;
    }
    gp_Trsf delta;
    const auto written = part.attributes.find("sbr_placement");
    const auto was = written == part.attributes.end() ? std::nullopt : placementFrom(written->second);
    if (part.placed && was) delta = part.placement * was->Inverted();
    // Not turned (only the rounding of SketchUp's inches): a plain move, so that joined walls
    // follow as they do for a move (they do not for a turn).
    {
      bool turned = false;
      for (int r = 1; r <= 3 && !turned; ++r)
        for (int c = 1; c <= 3; ++c)
          if (std::abs(delta.Value(r, c) - (r == c ? 1.0 : 0.0)) > 1e-7) turned = true;
      if (!turned) {
        const gp_XYZ shift = delta.TranslationPart();
        delta = gp_Trsf();
        delta.SetTranslation(gp_Vec(shift));
      }
    }
    // A different scale is an edit. Only a rigid delta can update the existing placement.
    const bool rigidDelta = std::abs(delta.ScaleFactor() - 1.0) < 1e-7;
    const TopoDS_Shape back = rigidDelta ? BRepBuilderAPI_Transform(part.shape, delta.Inverted(), Standard_True).Shape()
                                         : TopoDS_Shape();
    if (!rigidDelta || !sameShape(back, document_.worldShape(*o))) {
      if (replaceEdited) replacements.emplace_back(o->id, &part);
      else out.edited.push_back(o->id);
      continue;
    }
    if (nearlySame(delta, gp_Trsf())) {
      out.unchanged.push_back(o->id);
      continue;
    }
    auto group = std::find_if(moves.begin(), moves.end(), [&](const auto& m) { return nearlySame(m.first, delta); });
    if (group == moves.end()) moves.emplace_back(delta, std::vector<ObjectId>{o->id});
    else group->second.push_back(o->id);
  }
  for (const std::string& id : out.report.exportedIds) {
    if (seen.count(id)) continue;
    if (const Object* object = document_.find(id))
      (object->locked ? out.locked : out.missing).push_back(id);
  }

  history_.beginGroup("Update from SketchUp");
  for (const auto& [delta, ids] : moves) {
    if (const Status moved = transform(ids, delta, "Move (SketchUp)"); !moved) {
      history_.abortGroup();
      return R::failure(moved.message());
    }
    out.moved.insert(out.moved.end(), ids.begin(), ids.end());
  }
  if (!replacements.empty()) {
    ChangeSet changes(document_);
    for (const auto& [id, part] : replacements) {
      Object o = *document_.find(id);
      // The shape from SketchUp in the object's own frame; what it was kept as information.
      const gp_Trsf toLocal = document_.worldTransform(o).Inverted();
      nlohmann::json carried = nlohmann::json::object();
      for (const auto& [key, value] : o.attributes) carried[key] = value;
      o.attributes.clear();
      o.attributes["skp_attributes"] = carried.dump();
      o.attributes["skp_source_id"] = id;
      o.recipe = Recipe{};
      o.recipe.base = ImportedShape{BRepBuilderAPI_Transform(part->shape, toLocal, Standard_True).Shape(), path};
      o.faceMaterials.clear();
      o.hiddenEdges.clear();
      o.gridPin.reset();
      o.follow.reset();
      if (const Status built = rebuild(o); !built) {
        history_.abortGroup();
        return R::failure(built.message());
      }
      changes.modify(o);
      out.replaced.push_back(id);
    }
    history_.execute(changes.build("Replace From SketchUp"));
  }
  if (removeMissing && !out.missing.empty()) {
    if (const Status gone = remove(out.missing); !gone) {
      history_.abortGroup();
      return R::failure(gone.message());
    }
    out.removed = std::move(out.missing);
    out.missing.clear();
  }
  if (!fresh.empty()) {
    const auto added = addColouredParts(fresh, path, "Import SketchUp");
    if (!added) {
      history_.abortGroup();
      return R::failure(added.error());
    }
    out.added = *added;
  }
  history_.endGroup();
  return out;
}

Result<std::vector<ObjectId>> Modeler::addColouredParts(const std::vector<geom::ColladaPart>& parts, const std::string& path,
                                                        const std::string& commandName) {
  using R = Result<std::vector<ObjectId>>;
  ChangeSet changes(document_);
  std::vector<ObjectId> ids;
  std::map<std::string, ComponentDefinition> definitions;
  for (const geom::ColladaPart& part : parts) {
    Object o;
    o.id = generateObjectId();
    o.name = part.name.empty() ? uniqueName("Imported") : cleanUtf8(part.name);  // lane robust1
    // docs/183: the tag it came with; the information it carried kept as it was (not as the
    // object's own: the imported shape is not the wall, roof... its tool made), and the id of
    // the object it was written from.
    if (!part.layer.empty()) o.layer = cleanUtf8(part.layer);
    if (!part.attributes.empty()) {
      nlohmann::json carried = nlohmann::json::object();
      for (const auto& [key, value] : part.attributes) carried[key] = value;
      o.attributes["skp_attributes"] = carried.dump();
      const auto source = part.attributes.find("sbr_id");
      if (source != part.attributes.end()) o.attributes["skp_source_id"] = source->second;
    }
    o.color = Color{part.color.r, part.color.g, part.color.b};
    if (TopExp_Explorer(part.shape, TopAbs_FACE).More()) o.material = changes.colorMaterialFor(o.color);
    auto applyFaceColors = [&](Object& target, const TopoDS_Shape& shape) {
      if (part.faceColors.empty()) return;
      TopTools_IndexedMapOfShape faces;
      TopExp::MapShapes(shape, TopAbs_FACE, faces);
      for (const auto& [index, color] : part.faceColors) {
        if (index < 1 || index > faces.Extent()) continue;
        if (auto fm = FaceMaterial::of(TopoDS::Face(faces(index)),
                                      changes.colorMaterialFor(Color{color.r, color.g, color.b}))) {
          target.faceMaterials.push_back(std::move(*fm));
        }
      }
    };
    if (!part.definition.empty() && !part.localShape.IsNull()) {
      auto entry = definitions.find(part.definition);
      if (entry == definitions.end()) {
        Object leaf;
        leaf.id = generateObjectId();
        leaf.name = part.definitionName;
        leaf.color = o.color;
        leaf.material = o.material;
        leaf.recipe.base = ImportedShape{part.localShape, path};
        if (const Status built = rebuild(leaf); !built) return R::failure(built.message());
        applyFaceColors(leaf, leaf.shape);

        ComponentDefinition definition;
        definition.id = generateObjectId();
        definition.name = part.definitionName;
        definition.objects.push_back(std::move(leaf));
        const auto shape = buildDefinitionShape(definition);
        if (!shape) return R::failure(shape.error());
        definition.shape = *shape;
        changes.putDefinition(definition);
        entry = definitions.emplace(part.definition, std::move(definition)).first;
      }
      const ComponentDefinition& definition = entry->second;
      ComponentInstance instance{definition.id, {}, false};
      o.transform = part.placement;
      const double scale = o.transform.ScaleFactor();
      if (std::abs(scale - 1.0) >= 1e-9) {
        instance.stretches.push_back(StretchOp{gp::Origin(), gp::DX(), gp::DY(), scale, scale, scale});
        o.transform.SetScaleFactor(1.0);
      }
      const auto shape = buildInstanceShape(definition, instance);
      if (!shape) return R::failure(shape.error());
      o.shape = *shape;
      o.recipe.base = std::move(instance);
    } else {
      o.recipe.base = ImportedShape{part.shape, path};
      if (const Status built = rebuild(o); !built) return R::failure(built.message());
      applyFaceColors(o, o.shape);
    }
    ids.push_back(o.id);
    changes.add(o);
  }
  history_.execute(changes.build(commandName));
  return ids;
}

Result<TopoDS_Shape> Modeler::exportGeometry(const std::vector<ObjectId>& ids, bool facesOnly) const {
  for (const auto& id : ids) if (!document_.find(id)) return Result<TopoDS_Shape>::failure("Object not found");
  std::vector<ObjectId> wanted;
  if (ids.empty()) {
    for (const auto& o : document_.objects()) wanted.push_back(o.id);
  } else {
    for (const auto& root : topmost(ids)) {
      const auto children = document_.subtree(root);
      wanted.insert(wanted.end(), children.begin(), children.end());
    }
  }
  BRep_Builder builder;
  TopoDS_Compound shape; builder.MakeCompound(shape);
  for (const auto& id : wanted) {
    const auto* o = document_.find(id);
    if (!o || o->shape.IsNull() || !document_.isVisible(id) || o->kind()==ObjectKind::Image ||
        o->kind()==ObjectKind::Annotation || o->kind()==ObjectKind::Guide) continue;
    const auto part = document_.worldShape(*o);
    if (!facesOnly || TopExp_Explorer(part, TopAbs_FACE).More()) {
      // Adding a child freezes its TShape; never freeze a canonical object.
      builder.Add(shape, BRepBuilderAPI_Copy(part, Standard_False, Standard_False).Shape());
    }
  }
  return TopoDS_Shape(shape);
}

Status Modeler::exportStl(const std::string& path, const std::vector<ObjectId>& ids,
                         const geom::StlExportOptions& options) const {
  auto shape=exportGeometry(ids,true);
  return shape ? geom::writeStl(*shape,path,options) : shape.status();
}

Status Modeler::exportBrep(const std::string& path, const std::vector<ObjectId>& ids) const {
  auto shape=exportGeometry(ids);
  return shape ? geom::writeBrep(*shape,path) : shape.status();
}

Status Modeler::exportIges(const std::string& path, const std::vector<ObjectId>& ids) const {
  auto shape=exportGeometry(ids);
  return shape ? geom::writeIges(*shape,path) : shape.status();
}

Result<std::vector<ObjectId>> Modeler::importBrep(const std::string& path) {
  auto shape=geom::readBrep(path);
  if(!shape)return Result<std::vector<ObjectId>>::failure(shape.error());
  return addImported({{*shape,"BRep",std::nullopt,{}}},path,"Import BRep");
}

Result<std::vector<ObjectId>> Modeler::importIges(const std::string& path) {
  auto parts=geom::readIges(path);
  return parts ? addImported(*parts,path,"Import IGES") : Result<std::vector<ObjectId>>::failure(parts.error());
}

Result<std::vector<ObjectId>> Modeler::import3dm(const std::string& path, bool allowPartial,
                                                 geom::Import3dmReport* report) {
  geom::Import3dmReport local;
  geom::Import3dmReport& found = report ? *report : local;
  auto parts = geom::read3dm(path, &found);
  if (!parts) {
    if (found.objects == 0) return Result<std::vector<ObjectId>>::failure(parts.error());
    return Result<std::vector<ObjectId>>::failure(parts.error() + " (" + found.summary() + ")");
  }
  if (found.incomplete() && !allowPartial) {
    return Result<std::vector<ObjectId>>::failure(
        "The 3DM file did not come through whole (" + found.summary() +
        "); nothing was imported. Import again allowing a partial import to take what could be read");
  }
  return addImported(parts.value(), path, "Import 3DM");
}

Result<std::vector<ObjectId>> Modeler::importDxf(const std::string& path, const geom::DxfImportOptions& options,
                                                geom::DxfImportReport* report) {
  geom::DxfImportReport local;
  auto& found = report ? *report : local;
  auto parts = geom::readDxf(path, options, &found);
  if (!parts) return Result<std::vector<ObjectId>>::failure(parts.error());
  if (found.incomplete() && !options.allowPartial)
    return Result<std::vector<ObjectId>>::failure("DXF contains unsupported entities; nothing imported. " + found.summary());
  return addImported(*parts, path, "Import DXF");
}

Result<std::vector<ObjectId>> Modeler::importJww(const std::string& path, const geom::JwwImportOptions& options,
                                                geom::JwwImportReport* report) {
  auto parts = geom::readJww(path, options, report);
  if (!parts) return Result<std::vector<ObjectId>>::failure(parts.error());
  return addImported(*parts, path, "Import JWW");
}

Result<std::vector<ObjectId>> Modeler::importStep(const std::string& path) {
  auto parts = geom::readStepParts(path);
  if (!parts) return Result<std::vector<ObjectId>>::failure(parts.error());
  return addImported(parts.value(), path, "Import STEP");
}

Result<std::vector<ObjectId>> Modeler::addImported(const std::vector<geom::NamedShape>& parts,
                                                   const std::string& path, const std::string& commandName) {
  ChangeSet changes(document_);
  std::vector<ObjectId> ids;
  std::set<std::string> usedNames;
  std::map<std::string, int> nextSuffix;
  for (const geom::NamedShape& part : parts) {
    Object o;
    o.id = generateObjectId();
    if (!part.layer.empty()) o.layer = part.layer;
    o.layer = cleanUtf8(o.layer);  // lane robust1: a broken byte could not be written in a project file
    std::string name = part.name.empty() ? uniqueName("Imported") : cleanUtf8(part.name);
    // Keep names unique within the batch as well.
    const std::string baseName = name;
    auto& suffix = nextSuffix[baseName];
    if (suffix < 2) suffix = 2;
    while (usedNames.count(name)) name = baseName + " (" + std::to_string(suffix++) + ")";
    usedNames.insert(name);
    o.name = name;
    if (part.color) {
      o.color = Color{(*part.color)[0], (*part.color)[1], (*part.color)[2]};
      o.material = changes.colorMaterialFor(o.color);  // imported colours become materials
    }
    o.recipe.base = ImportedShape{part.shape, path};
    const Status built = rebuild(o);
    if (!built) return Result<std::vector<ObjectId>>::failure(built.message());
    ids.push_back(o.id);
    changes.add(o);
  }
  history_.execute(changes.build(commandName));
  return ids;
}

// --- queries ----------------------------------------------------------------------

std::vector<ObjectSummary> Modeler::listObjects() const {
  std::vector<ObjectSummary> out;
  for (const Object& o : document_.objects()) {
    out.push_back({o.id, o.parent, o.name, o.kind(), describe(o.recipe),
                   o.kind() == ObjectKind::Solid ? geom::volume(o.shape) : 0.0});
  }
  return out;
}

std::vector<Parameter> Modeler::parameters(const ObjectId& id) const {
  const Object* o = document_.find(id);
  return o ? doc::parameters(o->recipe) : std::vector<Parameter>{};
}

// --- freeform ------------------------------------------------------------------


Result<ObjectId> Modeler::createCurve(const std::vector<gp_Pnt>& points, bool closed,
                                      const std::string& name) {
  Object o;
  o.name = name.empty() ? uniqueName("Curve") : name;
  o.recipe.base = InterpolatedCurve{points, closed};
  return addObject(std::move(o), "Curve");
}

Result<ObjectId> Modeler::loftObjects(const std::vector<ObjectId>& sections, bool solid) {
  if (sections.size() < 2) return Result<ObjectId>::failure("Loft needs at least 2 sections");
  // Sections stay in the document; the loft keeps editable snapshots.
  LoftFeature loft;
  loft.solid = solid;
  for (const ObjectId& id : sections) {
    const Object* o = document_.find(id);
    if (!o || (o->kind() != ObjectKind::Face && o->kind() != ObjectKind::Curve)) {
      return Result<ObjectId>::failure("Loft sections must be curves or faces");
    }
    loft.sections.push_back(BooleanOperand{std::make_shared<const Recipe>(o->recipe),
                                           document_.worldTransform(*o), o->name});
  }
  Object object;
  object.name = uniqueName("Loft");
  object.recipe.base = std::move(loft);
  return addObject(std::move(object), "Loft");
}

Result<ObjectId> Modeler::revolveObject(const ObjectId& profile, const gp_Ax1& axis,
                                        double angle) {
  const Object* source = document_.find(profile);
  if (!source) return Result<ObjectId>::failure("Profile not found");
  if (source->kind() == ObjectKind::Face) {
    // Parametric: the revolve becomes a step of the profile's recipe, so the
    // angle stays editable ("op<N>.angle", degrees).
    Object object = *source;
    const gp_Trsf toLocal = document_.worldTransform(object).Inverted();
    object.recipe.modifiers.push_back(RevolveOp{axis.Transformed(toLocal), angle});
    const Status committed = commitModified(object, "Revolve");
    if (!committed) return Result<ObjectId>::failure(committed.message());
    return profile;
  }
  const TopoDS_Shape shape = document_.worldShape(profile);
  if (shape.IsNull()) return Result<ObjectId>::failure("Profile not found");
  auto result = geom::revolve(shape, axis, angle);
  if (!result) return Result<ObjectId>::failure(result.error());
  return importShape(result.value(), uniqueName("Revolve"), "Revolve");
}

Result<ObjectId> Modeler::sweepObject(const ObjectId& profile, const ObjectId& spine) {
  const Object* p = document_.find(profile);
  const Object* path = document_.find(spine);
  if (!p || !path) return Result<ObjectId>::failure("Profile or path not found");
  if (path->kind() != ObjectKind::Curve) return Result<ObjectId>::failure("Sweep path must be a curve");
  SweepFeature feature;
  for (const Object* o : {p, path}) {
    feature.inputs.push_back(BooleanOperand{std::make_shared<const Recipe>(o->recipe),
                                            document_.worldTransform(*o), o->name});
  }
  Object object;
  object.name = uniqueName("Sweep");
  object.recipe.base = std::move(feature);
  return addObject(std::move(object), "Sweep");
}

namespace {
// What a picked curve becomes in a recipe: the object's own recipe (whole
// curve), or a copy of one edge.
Result<BooleanOperand> curveOperand(const Document& d, const Modeler::CurvePick& pick) {
  using R = Result<BooleanOperand>;
  const Object* o = d.find(pick.id);
  if (!o) return R::failure("Curve not found");
  if (pick.edge) {
    Recipe r;
    r.base = ImportedShape{*pick.edge, "edge of " + o->name};
    return BooleanOperand{std::make_shared<const Recipe>(std::move(r)), gp_Trsf(), o->name + " (edge)"};
  }
  if (o->kind() != ObjectKind::Curve && o->kind() != ObjectKind::Face) {
    return R::failure("'" + o->name + "' is not a curve (pick a curve, or an edge of it)");
  }
  return BooleanOperand{std::make_shared<const Recipe>(o->recipe), d.worldTransform(*o), o->name};
}
}  // namespace

Result<ObjectId> Modeler::sweep2(const CurvePick& rail1, const CurvePick& rail2, const std::vector<CurvePick>& profiles) {
  using R = Result<ObjectId>;
  if (profiles.empty()) return R::failure("Sweep2 needs at least one profile");
  Sweep2Feature feature;
  std::vector<CurvePick> all{rail1, rail2};
  all.insert(all.end(), profiles.begin(), profiles.end());
  for (const CurvePick& p : all) {
    auto operand = curveOperand(document_, p);
    if (!operand) return R::failure(operand.error());
    feature.inputs.push_back(*operand);
  }
  Object o;
  o.name = uniqueName("Sweep2");
  o.recipe.base = std::move(feature);
  return addObject(std::move(o), "Sweep2");
}

Result<ObjectId> Modeler::surfaceFromCurves(const std::vector<CurvePick>& curves, bool patch) {
  using R = Result<ObjectId>;
  if (!patch && (curves.size() < 2 || curves.size() > 4)) return R::failure("Edge surface needs 2, 3 or 4 curves");
  if (curves.empty()) return R::failure("Patch needs a closed outline of curves");
  FillSurfaceFeature feature;
  feature.patch = patch;
  for (const CurvePick& p : curves) {
    auto operand = curveOperand(document_, p);
    if (!operand) return R::failure(operand.error());
    feature.curves.push_back(*operand);
  }
  Object o;
  o.name = uniqueName(patch ? "Patch" : "Edge Surface");
  o.recipe.base = std::move(feature);
  return addObject(std::move(o), patch ? "Patch" : "Edge Surface");
}

Result<std::string> Modeler::roundEdges(const ObjectId& id, const std::vector<TopoDS_Edge>& worldEdges, double size,
                                        bool chamfer) {
  using R = Result<std::string>;
  const Object* current = document_.find(id);
  if (!current) return R::failure("Object not found");
  if (current->locked) return R::failure("'" + current->name + "' is locked");
  if (current->kind() != ObjectKind::Solid) return R::failure(chamfer ? "Only edges of a solid can be chamfered" : "Only edges of a solid can be rounded");
  if (worldEdges.empty()) return R::failure("Choose the edges first");
  Object object = *current;
  const gp_Trsf toLocal = document_.worldTransform(object).Inverted();
  FilletOp op;
  op.distance = size;
  op.chamfer = chamfer;
  for (const TopoDS_Edge& e : worldEdges) {
    const auto [point, direction] = geom::edgeKey(TopoDS::Edge(e.Moved(TopLoc_Location(toLocal))));
    // An edge picked twice counts once.
    if (std::any_of(op.edges.begin(), op.edges.end(), [&](const EdgeRef& r) { return r.point.Distance(point) < 1e-6; })) continue;
    op.edges.push_back({point, direction});
  }
  object.recipe.modifiers.push_back(op);
  const std::string key = opKey(object.recipe.modifiers.size() - 1);
  if (const Status s = commitModified(std::move(object), chamfer ? "Chamfer" : "Fillet"); !s) return R::failure(s.message());
  return key;
}

Result<std::string> Modeler::roundCorners(const ObjectId& id, const std::vector<gp_Pnt>& worldCorners, double size,
                                          bool chamfer) {
  using R = Result<std::string>;
  const Object* current = document_.find(id);
  if (!current) return R::failure("Object not found");
  if (current->locked) return R::failure("'" + current->name + "' is locked");
  if (current->kind() != ObjectKind::Face) return R::failure("Only the corners of a flat face can be rounded here");
  if (worldCorners.empty()) return R::failure("Choose the corners first");
  Object object = *current;
  const gp_Trsf toLocal = document_.worldTransform(object).Inverted();
  FilletOp op;
  op.distance = size;
  op.chamfer = chamfer;
  for (const gp_Pnt& c : worldCorners) {
    const gp_Pnt local = c.Transformed(toLocal);
    if (std::any_of(op.corners.begin(), op.corners.end(), [&](const gp_Pnt& p) { return p.Distance(local) < 1e-6; })) continue;
    op.corners.push_back(local);
  }
  object.recipe.modifiers.push_back(op);
  const std::string key = opKey(object.recipe.modifiers.size() - 1);
  if (const Status s = commitModified(std::move(object), chamfer ? "Chamfer" : "Fillet"); !s) return R::failure(s.message());
  return key;
}

Result<std::optional<ObjectId>> Modeler::filletLines(const LinePick& a, const LinePick& b, double size, bool chamfer) {
  using R = Result<std::optional<ObjectId>>;
  if (!(size >= 0) || !std::isfinite(size)) return R::failure("The size must be 0 or more");
  struct Side {
    const LinePick* pick;
    Object object;
    std::vector<gp_Pnt> world;  // the line object's points
    gp_Pnt s0, s1;              // the segment
    gp_Dir kept;                // from the meeting point along the part kept
    std::size_t moved = 0;      // index of the point that moves
    double room = 0.0;          // length of the part kept, from the meeting point
  };
  std::vector<Side> sides;
  for (const LinePick* p : {&a, &b}) {
    const Object* o = document_.find(p->id);
    if (!o) return R::failure("Line not found");
    if (o->locked) return R::failure("'" + o->name + "' is locked");
    const auto* line = std::get_if<PolylineCurve>(&o->recipe.base);
    if (!line || !o->recipe.modifiers.empty()) return R::failure("Only straight lines can be joined this way");
    if (p->segment + 1 >= line->points.size()) return R::failure("No such piece of the line");
    Side side{p, *o, {}, {}, {}, gp::DX(), 0, 0.0};
    const gp_Trsf w = document_.worldTransform(*o);
    for (const gp_Pnt& q : line->points) side.world.push_back(q.Transformed(w));
    side.s0 = side.world[p->segment];
    side.s1 = side.world[p->segment + 1];
    if (side.s0.Distance(side.s1) < 1e-6) return R::failure("A line has no length");
    sides.push_back(std::move(side));
  }
  if (a.id == b.id && a.segment == b.segment) return R::failure("Pick two different lines");
  // Where the two lines (extended) meet.
  const gp_Vec u1(sides[0].s0, sides[0].s1), u2(sides[1].s0, sides[1].s1);
  const gp_Vec n = u1.Crossed(u2);
  if (n.Magnitude() < 1e-9 * u1.Magnitude() * u2.Magnitude()) return R::failure("The lines are parallel: they never meet");
  const gp_Vec w0(sides[1].s0, sides[0].s0);
  if (std::abs(w0.Dot(n.Normalized())) > 1e-3) return R::failure("The lines are not in one plane: they never meet");
  // s0 + u1 t = s0' + u2 s, in the plane.
  const double t = gp_Vec(sides[0].s0, sides[1].s0).Crossed(u2).Dot(n) / n.SquareMagnitude();
  const gp_Pnt meet = sides[0].s0.Translated(u1 * t);
  for (Side& side : sides) {
    gp_Vec u(side.s0, side.s1);
    u.Normalize();
    double along = gp_Vec(meet, side.pick->clicked).Dot(u);
    // Clicked right at the meeting point: keep the longer part.
    if (std::abs(along) < 1e-6) {
      along = std::abs(gp_Vec(meet, side.s0).Dot(u)) > std::abs(gp_Vec(meet, side.s1).Dot(u)) ? gp_Vec(meet, side.s0).Dot(u)
                                                                                          : gp_Vec(meet, side.s1).Dot(u);
    }
    side.kept = gp_Dir(along > 0 ? u : -u);
    const double d0 = gp_Vec(meet, side.s0).Dot(gp_Vec(side.kept)), d1 = gp_Vec(meet, side.s1).Dot(gp_Vec(side.kept));
    // The end nearer the meeting point moves; the far end stays.
    side.moved = d0 < d1 ? side.pick->segment : side.pick->segment + 1;
    side.room = std::max(d0, d1);
    if (side.room < 1e-6) return R::failure("The part kept would have no length (click the part to keep)");
  }
  const bool inside = a.id == b.id && sides[0].moved == sides[1].moved;  // a corner of one line object
  for (const Side& side : sides) {
    const std::size_t last = side.world.size() - 1;
    if (!inside && side.moved != 0 && side.moved != last) {
      return R::failure("A line can only be lengthened or shortened at a free end (this corner joins more lines)");
    }
  }
  if (inside && size <= 0) return R::failure("These lines already meet at a corner");
  // Where each line ends now, and what joins them.
  const double angle = gp_Vec(sides[0].kept).Angle(gp_Vec(sides[1].kept));
  if (angle < 1e-6 || angle > M_PI - 1e-6) return R::failure("The lines run straight on: nothing to round");
  double back = 0.0;  // from the meeting point along each line
  if (size > 0) back = chamfer ? size : size / std::tan(angle / 2);
  for (const Side& side : sides) {
    if (back > side.room - 1e-6) {
      char text[128];
      std::snprintf(text, sizeof text, "%s is too large for these lines (up to about %.0f mm)",
                    chamfer ? "The chamfer" : "The radius",
                    std::floor(chamfer ? std::min(sides[0].room, sides[1].room)
                                       : std::min(sides[0].room, sides[1].room) * std::tan(angle / 2)));
      return R::failure(text);
    }
  }
  const gp_Pnt t1 = meet.Translated(gp_Vec(sides[0].kept) * back);
  const gp_Pnt t2 = meet.Translated(gp_Vec(sides[1].kept) * back);
  history_.beginGroup(chamfer ? "Chamfer Lines" : "Fillet Lines");
  auto fail = [&](const std::string& why) {
    history_.abortGroup();
    return R::failure(why);
  };
  auto commitPoints = [&](Object object, const std::vector<gp_Pnt>& world) -> Status {
    const gp_Trsf toLocal = document_.worldTransform(object).Inverted();
    std::vector<gp_Pnt> local;
    for (const gp_Pnt& q : world) local.push_back(q.Transformed(toLocal));
    object.recipe.base = PolylineCurve{local};
    return commitModified(std::move(object), "Line");
  };
  std::vector<ObjectId> touched;
  if (inside) {
    // Split the line object at the corner: before it -> t, t' -> after it.
    const Side& s = sides[0];
    const std::size_t k = s.moved;
    // Which pick runs before the corner.
    const bool firstBefore = sides[0].pick->segment < sides[1].pick->segment;
    const gp_Pnt before = firstBefore ? t1 : t2, after = firstBefore ? t2 : t1;
    std::vector<gp_Pnt> head(s.world.begin(), s.world.begin() + k);
    head.push_back(before);
    std::vector<gp_Pnt> tail{after};
    tail.insert(tail.end(), s.world.begin() + k + 1, s.world.end());
    if (const Status st = commitPoints(s.object, head); !st) return fail(st.message());
    auto rest = createPolyline(tail);
    if (!rest) return fail(rest.error());
    touched = {s.object.id, *rest};
  } else {
    // Each free end moved to where the line now ends.
    std::vector<gp_Pnt> first = sides[0].world;
    first[sides[0].moved] = t1;
    if (a.id == b.id) {
      first[sides[1].moved] = t2;
      if (const Status st = commitPoints(sides[0].object, first); !st) return fail(st.message());
    } else {
      std::vector<gp_Pnt> second = sides[1].world;
      second[sides[1].moved] = t2;
      if (const Status st = commitPoints(sides[0].object, first); !st) return fail(st.message());
      if (const Status st = commitPoints(sides[1].object, second); !st) return fail(st.message());
    }
    touched = {sides[0].object.id};
    if (a.id != b.id) touched.push_back(sides[1].object.id);
  }
  std::optional<ObjectId> joint;
  if (back > 0) {
    if (chamfer) {
      auto cut = createPolyline({t1, t2});
      if (!cut) return fail(cut.error());
      joint = *cut;
    } else {
      // The arc t1 -> t2 tangent to both, its apex towards the meeting point.
      const gp_Dir normal(gp_Vec(sides[0].kept).Crossed(gp_Vec(sides[1].kept)));
      const double radius = size;
      const gp_Vec bis = (gp_Vec(sides[0].kept) + gp_Vec(sides[1].kept)).Normalized();
      const gp_Pnt centre = meet.Translated(bis * (radius / std::sin(angle / 2)));
      const gp_Pnt apex = centre.Translated(gp_Vec(centre, meet).Normalized() * radius);
      const gp_Pnt mid((t1.XYZ() + t2.XYZ()) / 2);
      const gp_Vec side = gp_Vec(normal).Crossed(gp_Vec(t1, t2)).Normalized();
      const double bulge = gp_Vec(mid, apex).Dot(side);
      auto arc = createArc(t1, t2, normal, bulge, false);
      if (!arc) return fail(arc.error());
      joint = *arc;
    }
  }
  history_.endGroup();
  // Closing an outline (as drawing it would): its face.
  if (joint) {
    bool loop = false;
    (void)faceFromLoop(*joint, &loop);
  } else {
    for (const ObjectId& id : touched) {
      bool loop = false;
      if (document_.find(id) && faceFromLoop(id, &loop)) break;
    }
  }
  return joint;
}

Result<std::string> Modeler::shellSolid(const ObjectId& id, const std::vector<TopoDS_Face>& worldFaces, double thickness) {
  using R = Result<std::string>;
  const Object* current = document_.find(id);
  if (!current) return R::failure("Object not found");
  if (current->locked) return R::failure("'" + current->name + "' is locked");
  if (current->kind() != ObjectKind::Solid) return R::failure("Only a solid can be shelled");
  Object object = *current;
  const gp_Trsf toLocal = document_.worldTransform(object).Inverted();
  ShellOp op;
  op.distance = thickness;
  for (const TopoDS_Face& f : worldFaces) {
    auto ref = geom::SurfaceRef::fromFace(TopoDS::Face(f.Moved(TopLoc_Location(toLocal))));
    if (!ref) return R::failure(ref.error());
    op.faces.push_back(*ref);
  }
  object.recipe.modifiers.push_back(op);
  const std::string key = opKey(object.recipe.modifiers.size() - 1);
  if (const Status s = commitModified(std::move(object), "Shell"); !s) return R::failure(s.message());
  return key;
}

Result<ObjectId> Modeler::followMeAlong(const ObjectId& profileIdIn, const BooleanOperand& path) {
  // A copy: the caller's id may live in the document, which changes below.
  const ObjectId profileId = profileIdIn;
  const Object* profile = document_.find(profileId);
  if (!profile || profile->kind() != ObjectKind::Face) {
    return Result<ObjectId>::failure("Follow Me needs a face to sweep");
  }
  SweepFeature feature;
  feature.inputs.push_back(BooleanOperand{std::make_shared<const Recipe>(profile->recipe),
                                          document_.worldTransform(*profile), profile->name});
  feature.inputs.push_back(path);
  Object object;
  object.name = uniqueName("Follow Me");
  object.color = profile->color;
  object.material = profile->material;
  object.layer = profile->layer;
  object.recipe.base = std::move(feature);
  // The swept solid replaces its profile, as in SketchUp: one undo step.
  history_.beginGroup("Follow Me");
  auto id = addObject(std::move(object), "Follow Me");
  if (!id) {
    history_.abortGroup();
    return id;
  }
  if (const Status removed = remove({profileId}); !removed) {
    history_.abortGroup();
    return Result<ObjectId>::failure(removed.message());
  }
  history_.endGroup();
  return id;
}

Result<ObjectId> Modeler::followMe(const ObjectId& profileId, const ObjectId& pathId) {
  const Object* path = document_.find(pathId);
  if (!path || path->kind() != ObjectKind::Curve) return Result<ObjectId>::failure("Sweep path must be a curve");
  return followMeAlong(profileId, BooleanOperand{std::make_shared<const Recipe>(path->recipe),
                                                 document_.worldTransform(*path), path->name});
}

Result<ObjectId> Modeler::followMe(const ObjectId& profileId, const TopoDS_Wire& worldPath) {
  if (worldPath.IsNull()) return Result<ObjectId>::failure("Sweep path must be a curve");
  Recipe path;
  path.base = ImportedShape{worldPath, "Follow Me path"};
  return followMeAlong(profileId, BooleanOperand{std::make_shared<const Recipe>(path), gp_Trsf(), "Path"});
}

Result<ObjectId> Modeler::followMe(const ObjectId& profileId, const std::vector<TopoDS_Edge>& worldEdges) {
  const Object* profile = document_.find(profileId);
  if (!profile || profile->kind() != ObjectKind::Face) {
    return Result<ObjectId>::failure("Follow Me needs a face to sweep");
  }
  // The profile's own outline is not part of the path (it may have been
  // swept up with a selection).
  const TopoDS_Shape profileShape = document_.worldShape(*profile);
  TopTools_IndexedMapOfShape own;
  TopExp::MapShapes(profileShape, TopAbs_EDGE, own);
  std::vector<TopoDS_Edge> path;
  for (const TopoDS_Edge& e : worldEdges) {
    bool mine = false;
    for (int i = 1; i <= own.Extent() && !mine; ++i) mine = own(i).IsSame(e) || own(i).TShape() == e.TShape();
    if (!mine) path.push_back(e);
  }
  if (path.empty()) return Result<ObjectId>::failure("Select the edges of the path first (not the profile's own)");
  gp_Pnt centre;
  {
    GProp_GProps props;
    BRepGProp::SurfaceProperties(profileShape, props);
    centre = props.CentreOfMass();
  }
  auto wire = geom::pathFromEdges(path, centre);
  if (!wire) return Result<ObjectId>::failure(wire.error());
  return followMe(profileId, wire.value());
}

Status Modeler::setCurvePoints(const ObjectId& id, const std::vector<gp_Pnt>& points) {
  const Object* current = document_.find(id);
  if (!current) return Status::failure("Object not found");
  if (!std::holds_alternative<InterpolatedCurve>(current->recipe.base)) {
    return Status::failure("Not a NURBS curve");
  }
  Object object = *current;
  std::get<InterpolatedCurve>(object.recipe.base).points = points;
  return commitModified(std::move(object), "Edit Curve");
}

Status Modeler::setActiveGroup(const ObjectId& groupId) {
  if (groupId.empty()) {
    activeGroup_.clear();
    return Status::success();
  }
  const Object* group = document_.find(groupId);
  if (!group || group->kind() != ObjectKind::Group) return Status::failure("Not a group");
  activeGroup_ = groupId;
  return Status::success();
}

std::vector<Modeler::InsulationArea> Modeler::insulationAreas(const Document& document, double z) {
  return insulationAreasOf(document, z);  // docs/221
}

// Lane trimedit (G-D): a wall and its joints as trim / extend reads them (TrimWall.h).
std::optional<TrimWallInfo> trimWallInfo(const Document& document, const ObjectId& id) {
  const std::vector<WallBand> walls = allWallBands(document);
  std::size_t k = walls.size();
  for (std::size_t i = 0; i < walls.size(); ++i)
    if (walls[i].object->id == id) k = i;
  if (k == walls.size()) return std::nullopt;
  const auto ends = wallEnds(walls);
  const WallBand& w = walls[k];
  TrimWallInfo info;
  info.start = w.start;
  info.dir = w.dir;
  info.left = w.left;
  info.length = w.length;
  info.z0 = w.z0;
  info.z1 = w.z1;
  info.pinned = w.object->attributes.count(kWallGridPin) > 0;
  for (std::size_t end = 0; end < 2; ++end) {
    const WallEnd& e = ends[k][end];
    if ((e.joined || e.atNode) && e.partner) info.joined[end] = walls[*e.partner].object->name;
  }
  for (std::size_t i = 0; i < walls.size(); ++i) {
    if (i == k) continue;
    for (std::size_t end = 0; end < 2; ++end) {
      const WallEnd& e = ends[i][end];
      if ((e.joined || e.atNode) && e.partner && *e.partner == k) info.joinedHere.emplace_back(walls[i].object->name, e.onPartner);
    }
  }
  return info;
}

// ---- lane mirror (G-E, docs/lanes/mirror.md): mirror, distribute, two-way array ----------------
namespace {

gp_Trsf mirrorAcross(const gp_Pnt& p, const gp_Dir& n) {
  gp_Trsf t;
  t.SetMirror(gp_Ax2(p, n));
  return t;
}

std::string swapHand(const std::string& v) { return v == "left" ? "right" : v == "right" ? "left" : v; }

// A wall's doors and windows turned over (hinge, slide, fold: left <-> right). How many changed.
int flipOpeningHands(Object& o) {
  const auto it = o.attributes.find("opening_fittings");
  if (it == o.attributes.end()) return 0;
  nlohmann::json all = nlohmann::json::parse(it->second, nullptr, false);
  if (!all.is_object()) return 0;
  int flipped = 0;
  for (auto& [key, fitting] : all.items()) {
    (void)key;
    if (!fitting.is_object()) continue;
    bool any = false;
    for (const char* hand : {"hinge", "slide", "fold", "cover_side"}) {
      if (!fitting.contains(hand) || !fitting.at(hand).is_string()) continue;
      const std::string was = fitting.at(hand).get<std::string>(), now = swapHand(was);
      if (now != was) {
        fitting[hand] = now;
        any = true;
      }
    }
    if (any) ++flipped;
  }
  it->second = all.dump();
  return flipped;
}

// An outline the same mirrored across its y axis (x -> -x): H, box and round tubes are; angles
// and channels are not.
bool outlineSymmetric(const geom::SectionOutline& outline) {
  auto key = [](double ax, double ay, double bx, double by, double bulge) {
    auto r = [](double v) { return std::llround(v * 1000.0); };
    return std::to_string(r(ax)) + "," + std::to_string(r(ay)) + ">" + std::to_string(r(bx)) + "," + std::to_string(r(by)) +
           ":" + std::to_string(r(bulge));
  };
  std::multiset<std::string> before, after;
  for (const auto& loop : outline.loops) {
    for (std::size_t i = 0; i < loop.size(); ++i) {
      const auto& a = loop[i];
      const auto& b = loop[(i + 1) % loop.size()];
      before.insert(key(a[0], a[1], b[0], b[1], a[2]));
      // Mirrored and run the other way round: from b' to a', the same bulge.
      after.insert(key(-b[0], b[1], -a[0], a[1], a[2]));
    }
  }
  return before == after;
}

std::string mirrorWhy(const Object& o, const std::string& why) { return "'" + o.name + "' " + why; }

// One object mirrored across `across` (world), in place: `world` is where it stands now and
// `parentWorld` its parent's placement (a copy's clone is mirrored with its original's).
// `o` is changed (its placement stays rigid); a refusal leaves the reason.
Status mirrorObjectForLane(Object& o, const gp_Trsf& parentWorld, const gp_Trsf& world, const gp_Trsf& across,
                           bool upright, bool flipHands, const RegenContext& context, int& hands, int& fixtures) {
  const std::string kind = attributeOf(o, "kind");
  const gp_Trsf toParent = parentWorld.Inverted();
  // The mirror in the object's own coordinates (the placement kept).
  const gp_Trsf local = world.Inverted() * across * world;
  // A placement for a shape `symmetry` (a mirror in own coordinates) leaves as it is.
  auto placeWith = [&](const gp_Trsf& symmetry) { o.transform = rigid(toParent * across * world * symmetry); };
  if (std::holds_alternative<GroupNode>(o.recipe.base)) return Status::success();  // its contents are mirrored
  if (o.attributes.count("grid_axis") || o.attributes.count("grid_part"))
    return Status::failure(mirrorWhy(o, "is a grid line: grids are set out by their spacings (mirror the grid by its own settings)"));
  if (std::holds_alternative<ImageUnderlay>(o.recipe.base))
    return Status::failure(mirrorWhy(o, "is an image: images are not mirrored"));
  const bool needsUpright = kind == "wall" || kind == "slab" || kind == "stair" || kind == "fixture" || kind == "device" || kind == "furnishing";
  if (needsUpright && !upright)
    return Status::failure(mirrorWhy(o, "is a " + kind + ": it is mirrored across an upright plane only (a line in plan)"));

  if (auto* instance = std::get_if<ComponentInstance>(&o.recipe.base)) {
    // The placement mirrored as mirrorPlacement does: the definition mirror, then its own stretches
    // turned over with it.
    instance->mirrored = !instance->mirrored;
    const gp_Trsf m = componentMirror();
    for (StretchOp& s : instance->stretches) {
      s.center.Transform(m);
      s.xDir.Transform(m);
      s.yDir.Transform(m);
    }
    placeWith(m);
    o.faceMaterials.clear();
    o.hiddenEdges.clear();
    return rebuild(o, context);
  }

  if (kind == "wall") {
    if (o.attributes.count(kWallGridPin))
      return Status::failure(mirrorWhy(o, "is pinned to the grid: unpin it first (it follows its grid lines)"));
    if (!o.recipe.modifiers.empty())
      return Status::failure(mirrorWhy(o, "is no longer the wall its tool made (its shape was edited): it cannot be mirrored as a wall"));
    // The band: the rectangle pushed up under the openings (and corner pieces), and its frame.
    std::vector<Recipe*> levels;  // the Booleans from the top down (copies written back below)
    gp_Trsf frame;
    const Recipe* recipe = &o.recipe;
    std::vector<gp_Trsf> levelFrames;
    while (const auto* cut = std::get_if<BooleanFeature>(&recipe->base)) {
      if (!recipe->modifiers.empty() || cut->operands.empty() || !cut->operands.front().recipe)
        return Status::failure(mirrorWhy(o, "is no longer the wall its tool made: it cannot be mirrored as a wall"));
      levelFrames.push_back(frame);
      frame = frame * cut->operands.front().placement;
      recipe = cut->operands.front().recipe.get();
    }
    const auto* rect = std::get_if<RectangleProfile>(&recipe->base);
    if (!rect || recipe->modifiers.size() != 1 || !std::holds_alternative<ExtrudeOp>(recipe->modifiers.front()) ||
        rect->width <= 0 || rect->height <= 0)
      return Status::failure(mirrorWhy(o, "is no longer the wall its tool made: it cannot be mirrored as a wall"));
    // The band is the same turned end for end: the wall is drawn the other way, so its left (its
    // outside) stays on the mirrored outside.
    const gp_Trsf ends = mirrorAcross(rect->plane.toWorld(rect->width / 2, 0).Transformed(frame),
                                      rect->plane.xDir.Transformed(frame));
    // Every other operand (openings, corner pieces) goes where the mirror puts it.
    std::function<Status(Recipe&, const gp_Trsf&)> walk = [&](Recipe& r, const gp_Trsf& at) -> Status {
      auto* cut = std::get_if<BooleanFeature>(&r.base);
      if (!cut) return Status::success();
      const gp_Trsf here = at.Inverted() * ends * at;  // `ends` in this level's coordinates
      for (std::size_t i = 1; i < cut->operands.size(); ++i) {
        BooleanOperand& op = cut->operands[i];
        if (!op.recipe) return Status::failure(mirrorWhy(o, "has an opening that cannot be read"));
        const Recipe& inner = *op.recipe;
        if (const auto* opening = std::get_if<RectangleProfile>(&inner.base)) {
          for (const Modifier& m : inner.modifiers)
            if (!std::holds_alternative<ExtrudeOp>(m))
              return Status::failure(mirrorWhy(o, "has an opening edited by hand: it cannot be mirrored as a wall"));
          // The opening is the same turned about its own middle: placed so.
          const gp_Trsf own = mirrorAcross(opening->plane.toWorld(opening->width / 2, 0), opening->plane.xDir);
          if (opening->raked()) {  // lane slopewin1: its higher end goes to the other side
            Recipe turned = inner;
            auto& r2 = std::get<RectangleProfile>(turned.base);
            std::swap(r2.dropStart, r2.dropEnd);
            op.recipe = std::make_shared<const Recipe>(std::move(turned));
          }
          op.placement = rigid(here * op.placement * own);
        } else if (const auto* piece = std::get_if<ImportedShape>(&inner.base); piece && inner.modifiers.empty()) {
          Recipe mirrored = inner;
          std::get<ImportedShape>(mirrored.base).shape =
              BRepBuilderAPI_Transform(piece->shape.Moved(TopLoc_Location(op.placement)), here, Standard_True).Shape();
          op.recipe = std::make_shared<const Recipe>(std::move(mirrored));
          op.placement = gp_Trsf();
        } else {
          return Status::failure(mirrorWhy(o, "has a cut that is not an opening: it cannot be mirrored as a wall"));
        }
      }
      if (cut->operands.front().recipe) {
        Recipe below = *cut->operands.front().recipe;
        if (const Status s = walk(below, at * cut->operands.front().placement); !s) return s;
        cut->operands.front().recipe = std::make_shared<const Recipe>(std::move(below));
      }
      return Status::success();
    };
    if (const Status s = walk(o.recipe, gp_Trsf()); !s) return s;
    placeWith(ends);
    if (flipHands) hands += flipOpeningHands(o);
    if (const auto it = o.attributes.find("opening_side"); it != o.attributes.end()) it->second = swapHand(it->second);
    o.hiddenEdges.clear();
    return rebuild(o, context);
  }

  if (auto* member = std::get_if<LinearMember>(&o.recipe.base)) {
    if (!o.recipe.modifiers.empty())
      return Status::failure(mirrorWhy(o, "was edited after it was made (push/pull, holes...): its sizes would no longer be read"));
    if (member->section.kind == geom::Section::Kind::Profile &&
        (!member->section.outline || !outlineSymmetric(*member->section.outline)))
      return Status::failure(mirrorWhy(o, "has a section with a left and a right (an angle, a channel...): mirrored it would be "
                                          "another section. Turn it (roll) or choose the section again after a copy"));
    const auto frame = geom::memberFrame(member->start, member->end, member->up, member->roll);
    if (!frame) return Status::failure(mirrorWhy(o, frame.error()));
    member->anchor.across = -member->anchor.across;
    placeWith(mirrorAcross(member->start, frame->XDirection()));
    o.faceMaterials.clear();
    o.hiddenEdges.clear();
    return rebuild(o, context);
  }

  if (kind == "stair") {
    const auto text = o.attributes.find("stair_spec");
    if (text == o.attributes.end() || !std::holds_alternative<ImportedShape>(o.recipe.base) || !o.recipe.modifiers.empty())
      return Status::failure(mirrorWhy(o, "was reshaped by hand: its stair sizes could no longer be read"));
    auto spec = stairSpecFrom(text->second);
    if (!spec) return Status::failure(mirrorWhy(o, "its stair sizes cannot be read"));
    const gp_Trsf own = mirrorAcross(gp::Origin(), gp::DX());
    for (gp_Pnt& p : spec->path) p.Transform(own);
    if (spec->shape == "spiral") spec->sweep = -spec->sweep;
    spec->handrail = swapHand(spec->handrail);
    spec->stringer = swapHand(spec->stringer);
    const auto stair = geom::makeStair(*spec);
    if (!stair) return Status::failure(mirrorWhy(o, stair.error()));
    o.recipe.base = ImportedShape{stair->solid, "stair"};
    o.attributes["stair_spec"] = stairSpecText(*spec);
    o.faceMaterials.clear();
    o.hiddenEdges.clear();
    placeWith(own);
    return rebuild(o, context);
  }

  if (kind == "furnishing") {  // lane furniture1: every kind is the same turned over about its own middle
    if (!o.recipe.modifiers.empty()) return Status::failure(mirrorWhy(o, "was reshaped by hand: its sizes could no longer be read"));
    placeWith(mirrorAcross(gp::Origin(), gp::DX()));
    o.faceMaterials.clear();
    o.hiddenEdges.clear();
    return rebuild(o, context);
  }

  if (kind == "slab") {
    // Its outline (and holes) mirrored where they are; the placement kept.
    const Recipe* core = slabCore(o.recipe);
    const auto* outline = core ? std::get_if<PolygonProfile>(&core->base) : nullptr;
    if (!outline) return Status::failure(mirrorWhy(o, "is no longer the slab its tool made: it cannot be mirrored as a slab"));
    Recipe newCore = *core;
    auto& points = std::get<PolygonProfile>(newCore.base).points;
    for (gp_Pnt& p : points) p.Transform(local);
    std::reverse(points.begin(), points.end());  // the same way round seen from above
    if (auto* cut = std::get_if<BooleanFeature>(&o.recipe.base)) {
      for (std::size_t i = 1; i < cut->operands.size(); ++i) {
        BooleanOperand& op = cut->operands[i];
        const auto* piece = op.recipe ? std::get_if<ImportedShape>(&op.recipe->base) : nullptr;
        if (!piece || !op.recipe->modifiers.empty())
          return Status::failure(mirrorWhy(o, "has an opening that cannot be mirrored"));
        Recipe mirrored = *op.recipe;
        std::get<ImportedShape>(mirrored.base).shape =
            BRepBuilderAPI_Transform(piece->shape.Moved(TopLoc_Location(op.placement)), local, Standard_True).Shape();
        op.recipe = std::make_shared<const Recipe>(std::move(mirrored));
        op.placement = gp_Trsf();
      }
    }
    setSlabCore(o.recipe, std::move(newCore));
    o.faceMaterials.clear();
    o.hiddenEdges.clear();
    return rebuild(o, context);
  }

  if (auto* note = std::get_if<TextNote>(&o.recipe.base)) {
    if (kind == "fixture" || kind == "device") {
      // Moved and turned rigidly about its own point (its front / airflow in the mirror plane's
      // reflection); a fixture is turned over as well.
      const char* key = kind == "fixture" ? "fixture_front" : o.attributes.count("device_front") ? "device_front" : "device_airflow";  // lane light1
      double x = 1, y = 0;
      bool has = false;
      if (const auto it = o.attributes.find(key); it != o.attributes.end())
        has = std::sscanf(it->second.c_str(), "%lf %lf", &x, &y) == 2 && std::hypot(x, y) > 1e-9;
      if (!has && kind == "fixture") x = 0, y = -1;
      const gp_Dir along(x, y, 0);
      placeWith(mirrorAcross(note->position, gp::DZ().Crossed(along)));
      if (kind == "fixture") {
        const bool was = attributeOf(o, "fixture_mirror") == "1";
        if (was) o.attributes.erase("fixture_mirror");
        else o.attributes["fixture_mirror"] = "1";
        ++fixtures;
      }
      return rebuild(o, context);
    }
    // Texts, a room's name: to the mirrored place.
    note->position.Transform(local);
    if (note->target) note->target->Transform(local);
    return rebuild(o, context);
  }
  if (!kind.empty() && kind != "unclassified" && kind != "member" && kind != "column" && kind != "beam" &&
      kind != "brace" && kind != "room")
    return Status::failure(mirrorWhy(o, "is a " + kind + ": its sizes are kept by its own tool and the mirror would break them "
                                        "(roofs, balconies, foundations... are refused)"));
  if (auto* guide = std::get_if<GuideLine>(&o.recipe.base)) {
    guide->point.Transform(local);
    guide->direction.Transform(local);
    return rebuild(o, context);
  }
  if (auto* d = std::get_if<LinearDimension>(&o.recipe.base)) {
    d->start.Transform(local);
    d->end.Transform(local);
    d->offset.Transform(local);
    return rebuild(o, context);
  }
  if (o.recipe.modifiers.empty()) {
    // Lines and flat outlines keep their points (other tools read them).
    if (auto* line = std::get_if<PolylineCurve>(&o.recipe.base)) {
      for (gp_Pnt& p : line->points) p.Transform(local);
      return rebuild(o, context);
    }
    if (auto* curve = std::get_if<InterpolatedCurve>(&o.recipe.base)) {
      for (gp_Pnt& p : curve->points) p.Transform(local);
      return rebuild(o, context);
    }
    if (auto* arc = std::get_if<ArcCurve>(&o.recipe.base)) {
      arc->start.Transform(local);
      arc->end.Transform(local);
      arc->normal.Transform(local);
      arc->bulge = -arc->bulge;
      return rebuild(o, context);
    }
    if (auto* polygon = std::get_if<PolygonProfile>(&o.recipe.base)) {
      for (gp_Pnt& p : polygon->points) p.Transform(local);
      std::reverse(polygon->points.begin(), polygon->points.end());
      for (FaceMaterial& fm : o.faceMaterials) {
        if (fm.plane) fm.plane = fm.plane->transformed(local);
        if (fm.surface) fm.surface->point.Transform(local);
      }
      return rebuild(o, context);
    }
  }
  // Any other shape: the exact mirror as the last step, its parameters kept.
  const gp_Pnt at = gp::Origin().Transformed(local).XYZ() * 0.5;  // a point of the local mirror plane
  gp_Dir normal = gp::DX();
  {
    // The local mirror's normal: the direction it turns round.
    for (const gp_Dir& d : {gp::DX(), gp::DY(), gp::DZ()}) {
      const gp_Vec moved = gp_Vec(d).Transformed(local) - gp_Vec(d);
      if (moved.Magnitude() > 1e-6) {
        normal = gp_Dir(moved);
        break;
      }
    }
  }
  o.recipe.modifiers.push_back(MirrorOp{at, normal});
  for (FaceMaterial& fm : o.faceMaterials) {
    if (fm.plane) fm.plane = fm.plane->transformed(local);
    if (fm.surface) fm.surface->point.Transform(local);
  }
  for (EdgeMark& mark : o.hiddenEdges) {
    mark.point.Transform(local);
    mark.direction.Transform(local);
  }
  return rebuild(o, context);
}

}  // namespace

Result<Modeler::MirrorReport> Modeler::mirror(const std::vector<ObjectId>& ids, const gp_Pnt& point, const gp_Dir& normal,
                                              bool copy, bool flipHands) {
  using R = Result<MirrorReport>;
  const std::vector<ObjectId> roots = topmost(ids);
  if (roots.empty()) return R::failure("Nothing selected");
  for (const ObjectId& id : roots) {
    const Object* o = document_.find(id);
    if (!o) return R::failure("Object not found: " + id);
    if (!copy && o->locked) return R::failure("'" + o->name + "' is locked");
  }
  const gp_Trsf across = mirrorAcross(point, normal);
  const bool upright = std::abs(normal.Z()) < 1e-9;
  const RegenContext context = document_.regenContext();
  ChangeSet changes(document_);
  MirrorReport report;
  std::map<ObjectId, ObjectId> copyOf;
  std::vector<ObjectId> made;
  std::size_t total = 0;
  for (const ObjectId& id : roots) total += document_.subtree(id).size();
  if (copy) {
    const std::size_t spent = history_.groupObjectChanges();
    if (total > (spent < kMaxObjectsPerStep ? kMaxObjectsPerStep - spent : 0))
      return R::failure("The copy would make more objects than one step may; nothing was changed");
  }
  for (const ObjectId& root : roots) {
    std::vector<Object> clones;
    std::map<ObjectId, ObjectId> mine;
    if (copy) {
      clones = cloneSubtree(root, document_.find(root)->parent, &mine);
      made.push_back(clones.front().id);
      copyOf.insert(mine.begin(), mine.end());
    }
    std::map<ObjectId, std::size_t> cloneAt;
    for (std::size_t i = 0; i < clones.size(); ++i) cloneAt[clones[i].id] = i;
    for (const ObjectId& id : document_.subtree(root)) {
      const Object* original = document_.find(id);
      if (!original) continue;
      Object o = *original;
      if (copy) {
        const auto c = mine.find(id);
        if (c == mine.end() || !cloneAt.count(c->second)) continue;
        o = clones[cloneAt.at(c->second)];
      }
      const gp_Trsf world = document_.worldTransform(*original), parentWorld = document_.parentTransform(*original);
      if (const Status s = mirrorObjectForLane(o, parentWorld, world, across, upright, flipHands, context, report.handsFlipped,
                                               report.fixturesFlipped);
          !s)
        return R::failure(s.message());
      if (copy) clones[cloneAt.at(o.id)] = o;
      else changes.modify(o);
    }
    for (const Object& c : clones) changes.add(c);
  }
  refitWallsToRoofs(document_, changes, context);
  refitStairOpenings(document_, changes, context);
  if (!copy)
    if (const Status settled = settleMoves(document_, changes, context); !settled) return R::failure(settled.message());
  const char* name = copy ? "Mirror Copy" : "Mirror";
  history_.beginGroup(name);
  history_.execute(changes.build(name));
  if (copy) refollowCopies(copyOf, made);
  auto settled = settleOverlaps(copy ? made : roots);
  if (!settled) {
    history_.abortGroup();
    return R::failure(settled.error());
  }
  history_.endGroup();
  report.ids = settledIds(copy ? made : roots, *settled);
  return report;
}

Result<Modeler::MirrorReport> Modeler::mirrorAcrossFace(const std::vector<ObjectId>& ids, const TopoDS_Face& worldFace,
                                                        bool copy, bool flipHands) {
  if (worldFace.IsNull()) return Result<MirrorReport>::failure("No face");
  const BRepAdaptor_Surface surface(worldFace);
  if (surface.GetType() != GeomAbs_Plane) return Result<MirrorReport>::failure("The mirror face must be flat");
  const gp_Pln plane = surface.Plane();
  return mirror(ids, plane.Location(), plane.Axis().Direction(), copy, flipHands);
}

Result<std::pair<gp_Pnt, gp_Dir>> Modeler::mirrorPlaneOfLine(const gp_Pnt& p, const gp_Pnt& q) {
  const gp_Vec along(q.X() - p.X(), q.Y() - p.Y(), 0.0);
  if (along.Magnitude() < tolerance::kMinDimension)
    return Result<std::pair<gp_Pnt, gp_Dir>>::failure("The mirror line must not be upright or of no length (two points apart in plan)");
  return std::make_pair(p, gp_Dir(-along.Y(), along.X(), 0.0));
}

Result<std::vector<ObjectId>> Modeler::copyPlaced(const std::vector<ObjectId>& ids, const std::vector<gp_Trsf>& placements,
                                                  const std::string& commandName) {
  using R = Result<std::vector<ObjectId>>;
  const std::vector<ObjectId> roots = topmost(ids);
  if (roots.empty()) return R::failure("Nothing selected");
  if (placements.empty()) return R::failure("No copies to make");
  if (placements.size() > 10000) return R::failure("At most 10000 copies in one step");
  std::size_t perCopy = 0;
  for (const ObjectId& id : roots) {
    if (!document_.find(id)) return R::failure("Object not found: " + id);
    perCopy += document_.subtree(id).size();
  }
  const std::size_t spent = history_.groupObjectChanges();
  const std::size_t room = spent < kMaxObjectsPerStep ? kMaxObjectsPerStep - spent : 0;
  if (perCopy * placements.size() > room)
    return R::failure("The copies would make " + std::to_string(perCopy * placements.size()) + " objects, more than the " +
                      std::to_string(room) + " one step may still make; nothing was changed");
  ChangeSet changes(document_);
  std::vector<ObjectId> created;
  std::vector<std::pair<std::map<ObjectId, ObjectId>, std::vector<ObjectId>>> copies;
  for (const gp_Trsf& at : placements) {
    if (landsOnItself(at)) continue;
    copies.emplace_back();
    for (const ObjectId& id : roots) {
      std::vector<Object> clones = cloneSubtree(id, document_.find(id)->parent, &copies.back().first);
      Object& root = clones.front();
      root.transform = localDelta(document_.parentTransform(root), at) * root.transform;
      created.push_back(root.id);
      copies.back().second.push_back(root.id);
      for (const Object& c : clones) changes.add(c);
    }
  }
  if (created.empty()) return R::failure("Every copy would land on the original");
  history_.beginGroup(commandName);
  history_.execute(changes.build(commandName));
  for (const auto& [copyOf, made] : copies) refollowCopies(copyOf, made);
  auto settled = settleOverlaps(created);
  if (!settled) {
    history_.abortGroup();
    return R::failure(settled.error());
  }
  history_.endGroup();
  return settledIds(created, *settled);
}

Result<std::vector<ObjectId>> Modeler::distribute(const std::vector<ObjectId>& ids, const gp_Pnt& from, const gp_Pnt& to,
                                                  int count) {
  if (count < 1 || count > 10000) return Result<std::vector<ObjectId>>::failure("count must be between 1 and 10000");
  const gp_Vec whole(from, to);
  if (whole.Magnitude() < tolerance::kMinDimension) return Result<std::vector<ObjectId>>::failure("The two points are the same");
  std::vector<gp_Trsf> placements;
  for (int k = 1; k <= count; ++k) {
    gp_Trsf t;
    t.SetTranslation(whole * (static_cast<double>(k) / count));
    placements.push_back(t);
  }
  return copyPlaced(ids, placements, "Distribute");
}

Result<std::vector<ObjectId>> Modeler::arrayGrid(const std::vector<ObjectId>& ids, const gp_Vec& xStep, int nx,
                                                 const gp_Vec& yStep, int ny) {
  using R = Result<std::vector<ObjectId>>;
  if (nx < 1 || ny < 1 || nx > 1000 || ny > 1000) return R::failure("Each count is 1 to 1000");
  if (nx * ny < 2) return R::failure("The array needs more than one place (nx x ny at least 2)");
  if (nx > 1 && xStep.Magnitude() < tolerance::kMinDimension) return R::failure("The first step has no length");
  if (ny > 1 && yStep.Magnitude() < tolerance::kMinDimension) return R::failure("The second step has no length");
  if (nx > 1 && ny > 1 && xStep.Crossed(yStep).Magnitude() < 1e-6 * xStep.Magnitude() * yStep.Magnitude())
    return R::failure("The two steps go the same way: the copies would lie on one line");
  std::vector<gp_Trsf> placements;
  for (int j = 0; j < ny; ++j) {
    for (int i = 0; i < nx; ++i) {
      if (i == 0 && j == 0) continue;
      gp_Trsf t;
      t.SetTranslation(xStep * i + yStep * j);
      placements.push_back(t);
    }
  }
  return copyPlaced(ids, placements, "Array");
}


}  // namespace sbr::doc

// ---- lane stretch (G-F, docs/lanes/stretch.md): what StretchRegion.cpp reads of walls and slabs ----
namespace sbr::doc {

std::map<ObjectId, TrimWallInfo> stretchWallInfos(const Document& document) {
  std::map<ObjectId, TrimWallInfo> out;
  const std::vector<WallBand> walls = allWallBands(document);
  const auto ends = wallEnds(walls);
  for (std::size_t k = 0; k < walls.size(); ++k) {
    const WallBand& w = walls[k];
    TrimWallInfo info;
    info.start = w.start;
    info.dir = w.dir;
    info.left = w.left;
    info.length = w.length;
    info.z0 = w.z0;
    info.z1 = w.z1;
    info.pinned = w.object->attributes.count(kWallGridPin) > 0;
    for (std::size_t end = 0; end < 2; ++end) {
      const WallEnd& e = ends[k][end];
      if ((e.joined || e.atNode) && e.partner) info.joined[end] = walls[*e.partner].object->id;
    }
    for (std::size_t i = 0; i < walls.size(); ++i) {
      if (i == k) continue;
      for (std::size_t end = 0; end < 2; ++end) {
        const WallEnd& e = ends[i][end];
        if ((e.joined || e.atNode) && e.partner && *e.partner == k) info.joinedHere.emplace_back(walls[i].object->id, e.onPartner);
      }
    }
    out.emplace(w.object->id, std::move(info));
  }
  return out;
}

const Recipe* stretchSlabCore(const Recipe& recipe) { return slabCore(recipe); }
void stretchSetSlabCore(Recipe& recipe, Recipe core) { setSlabCore(recipe, std::move(core)); }

}  // namespace sbr::doc
