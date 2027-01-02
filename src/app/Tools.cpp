#include "sbr/ConstructionRoofParts.h"  // lane roofmat1
#include "WorkedAhead.h"  // lane guispeed1
#include "sbr/ConstructionGuide.h"
#include "Tools.h"
#include "FurnishingTool.h"  // lane furniture1
#include "WallDrag.h"
#include "OpeningGrips.h"  // lane gui3
#include "sbr/WallTypes.h"
#include <chrono>
#include <nlohmann/json.hpp>
#include "sbr/OpeningSymbols.h"
#include "sbr/doc/OpeningSwing.h"  // lane housefix2
#include "sbr/doc/OpeningTop.h"  // docs/lanes/slopewin1.md
#include "sbr/doc/RegionalRules.h"  // lane blankwalk1
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SelectionTools.h"
#include "sbr/doc/SashCatalog.h"
#include "sbr/doc/Fixtures.h"  // docs/lanes/fixtures.md
#include "sbr/doc/CeilingPlan.h"  // lane ceiling1
#include "sbr/doc/Mep.h"  // docs/lanes/mep1.md

#include "Messages.h"

#include <algorithm>
#include <tuple>
#include <cmath>
#include <QDate>
#include <map>
#include <limits>
#include <set>

#include <QKeyEvent>
#include <QToolTip>
#include <Standard_Failure.hxx>
#include <Geom_Surface.hxx>
#include <Geom_OffsetSurface.hxx>
#include <QElapsedTimer>
#include <QTimer>
#include <QLineF>
#include <QMenu>
#include <QPointer>
#include <QPolygonF>
#include <QRegularExpression>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <gp_Ax3.hxx>
#include <IntAna_IntConicQuad.hxx>
#include <Precision.hxx>
#include <gp_Lin.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Wire.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <TopoDS.hxx>
#include <BRep_Tool.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>

#include "Cursors.h"
#include "Viewport.h"
#include "sbr/Units.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/geom/Annotation.h"
#include "sbr/geom/Freeform.h"
#include "sbr/geom/FaceRef.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Profile.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/Surfaces.h"
#include "sbr/doc/WorkGrid.h"  // C9-1 段4 (docs/lanes/ux4.md)

namespace sbr::app {
namespace {

// C9-1 段4 (docs/lanes/ux4.md): the red and green axes the person draws along: the work axis (WorkGrid.h), the
// model's X and Y unless it was turned. Blue stays Z.
gp_Dir redAxis(ToolHost& host) { return doc::workAxisFrame(doc::workGridOf(host.modeler().document())).XDirection(); }
gp_Dir greenAxis(ToolHost& host) { return doc::workAxisFrame(doc::workGridOf(host.modeler().document())).YDirection(); }

QString mm(double value) { return QString::number(value, 'f', 1); }

std::optional<double> parseOne(const QString& text) {
  return units::parseLength(text.toStdString());
}

// Lane occtdiff1 (docs/lanes/modeltools1.md 20): SketchUp's [X,Y,Z], a place, and <X,Y,Z>, from the point before; without
// the third number, the height stays (`from`'s). None when it is not written so.
bool writesAPoint(const QString& text) { return text.startsWith(QLatin1Char('[')) || text.startsWith(QLatin1Char('<')); }
std::optional<gp_Pnt> pointWritten(const QString& text, const gp_Pnt& from) {
  if (!writesAPoint(text)) return std::nullopt;
  const bool place = text.at(0) == QLatin1Char('[');
  QString inner = text.mid(1).trimmed();
  if (inner.endsWith(place ? QLatin1Char(']') : QLatin1Char('>'))) inner.chop(1);
  const auto at = units::parseLengthSlots(inner.toStdString());
  if (!at || at->size() < 2 || at->size() > 3) return std::nullopt;
  for (const auto& v : *at)
    if (!v) return std::nullopt;
  if (!place) return from.Translated(gp_Vec(*(*at)[0], *(*at)[1], at->size() == 3 ? *(*at)[2] : 0.0));
  return gp_Pnt(*(*at)[0], *(*at)[1], at->size() == 3 ? *(*at)[2] : from.Z());
}

}  // namespace

void RecentEdit::mark(doc::Modeler& m) {
  const bool empty = begun_ && *begun_ == m.history().revision();
  begun_.reset();
  token_ = Token{m.history().revision(), m.document().sequence(), empty};
}

bool RecentEdit::fresh(doc::Modeler& m) const {
  return token_ && token_->revision == m.history().revision() && token_->sequence == m.document().sequence();
}

Status RecentEdit::revise(doc::Modeler& m, const std::function<Status()>& edit) {
  if (!fresh(m)) return Status::failure("Nothing to change: the last edit is no longer the most recent one");
  // No step of its own: amending would change the step before it.
  const bool empty = token_->empty;
  if (!empty) m.history().beginAmend();
  begin(m);
  const Status s = edit();
  if (!empty) m.history().endAmend();
  if (s) mark(m);
  return s;
}

Status RecentEdit::replace(doc::Modeler& m, const std::function<Status()>& edit) {
  if (!fresh(m)) return Status::failure("Nothing to change: the last edit is no longer the most recent one");
  // An edit that recorded nothing (all of it was already there) has no
  // step to take back: undoing would take the one before it.
  const bool empty = token_->empty;
  if (!empty) m.undo();
  begin(m);
  const Status s = edit();
  if (!s) {
    if (!empty) m.redo();  // the original edit again
    begun_.reset();
    token_ = Token{m.history().revision(), m.document().sequence(), empty};
    return s;
  }
  mark(m);
  return s;
}

QString joinFollowText(const doc::JoinFollow& joins) {
  QStringList parts;
  if (joins.carried > 0) parts << QObject::tr("角の壁 %1 枚を一緒に動かしました").arg(joins.carried);
  if (joins.followed > 0) parts << QObject::tr("つながっている壁 %1 枚の長さを合わせました").arg(joins.followed);
  if (joins.slabs > 0) parts << QObject::tr("床 %1 枚の外周を合わせました").arg(joins.slabs);
  if (joins.members > 0) parts << QObject::tr("柱・梁 %1 本を一緒に動かしました").arg(joins.members);
  if (joins.roofs > 0) parts << QObject::tr("屋根 %1 つの外周を合わせました").arg(joins.roofs);
  if (joins.beams > 0) parts << QObject::tr("壁に掛かる梁 %1 本の長さを合わせました").arg(joins.beams);
  // Lane modeler-c: a wall moved across another wall.
  if (joins.split > 0)
    parts << QObject::tr("横切った壁の所で、壁 %1 枚を %2 枚に分けました（分けたくない時は Ctrl+Z、または「ツール > 壁を動かすと、つながっている壁も付いてくる」を外す）")
                 .arg(joins.split)
                 .arg(joins.split + static_cast<int>(joins.splitIds.size()));
  if (!joins.unsplit.empty()) {
    QStringList names;
    for (const std::string& n : joins.unsplit) names << QString::fromStdString(n);
    parts << QObject::tr("%1 はほかの壁と重なっています。重なる所に開口があるので分けていません（開口を「開口を動かす」でずらすか、壁を動かし直します）").arg(names.join(QStringLiteral("、")));
  }
  if (!joins.left.empty()) {
    QStringList names;
    for (const std::string& n : joins.left) names << QString::fromStdString(n);
    parts << QObject::tr("%1 は付いてこられませんでした（開口が壁の外になる・ロック中・長さがなくなる）").arg(names.join(QStringLiteral("、")));
  }
  return parts.join(QStringLiteral("。"));
}

QString snapLabel(snap::SnapKind kind) {
  switch (kind) {
    case snap::SnapKind::Endpoint: return QObject::tr("端点");
    case snap::SnapKind::Midpoint: return QObject::tr("中点");
    case snap::SnapKind::OnEdge: return QObject::tr("エッジ上");
    case snap::SnapKind::OnFace: return QObject::tr("面上");
    case snap::SnapKind::Origin: return QObject::tr("原点");
    case snap::SnapKind::AxisX: return QObject::tr("赤軸 (X) 方向");
    case snap::SnapKind::AxisY: return QObject::tr("緑軸 (Y) 方向");
    case snap::SnapKind::AxisZ: return QObject::tr("青軸 (Z) 方向");
    case snap::SnapKind::Locked: return QObject::tr("方向ロック中");
    case snap::SnapKind::Parallel: return QObject::tr("エッジに平行");
    case snap::SnapKind::Perpendicular: return QObject::tr("エッジに垂直");
    case snap::SnapKind::FromPoint: return QObject::tr("点から");
    case snap::SnapKind::WorkPlane: return QObject::tr("作業平面上");
    case snap::SnapKind::Intersection: return QObject::tr("交点");
    case snap::SnapKind::GridPoint: return QObject::tr("グリッド");  // C9-1 (docs/lanes/ux4.md)
    // Lane snaps (docs/lanes/snaps.md)
    case snap::SnapKind::Center: return QObject::tr("中心");
    case snap::SnapKind::ApparentIntersection: return QObject::tr("見かけの交点");
    case snap::SnapKind::Extension: return QObject::tr("延長");
    case snap::SnapKind::PerpendicularFoot: return QObject::tr("垂線の足");
    case snap::SnapKind::Tangent: return QObject::tr("接点");
    case snap::SnapKind::None: break;
  }
  return {};
}

// --- Select -------------------------------------------------------------------

QString SelectTool::name() const { return QObject::tr("選択"); }
QCursor SelectTool::cursor() const { return toolCursor(CursorKind::Select); }

void SelectTool::activate() {
  host_.viewport().setPickMode(PickMode::Elements);
  host_.setMeasurement(QString(), QString());
  // Lane wording2 (U-12): a building's part by one click, its faces and edges with Alt.
  host_.setStatus(QObject::tr("クリック：選ぶ　Alt+クリック：面・辺だけ　2 回：となりも　3 回：全部\n"
                              "クリック：壁・床・屋根・室などは物ごと、ほかは面・エッジを選びます\n"
                              "Alt+クリック：壁などの面・エッジ。窓・戸はガラスや扉を押しても選べ、その奥の物も Alt+クリック\n"
                              "ダブルクリック：となりの面・エッジも　トリプルクリック：物の全体\n"
                              "Ctrl：足す　Shift：選ぶ・外すの切り替え　Ctrl+Shift：外す"));
}

OpeningGrips& SelectTool::openingGrips() {
  if (!openingGrips_) openingGrips_ = std::make_shared<OpeningGrips>(host_, recent_);
  return *openingGrips_;
}

FurnishingGrips& SelectTool::furnishingGrips() {
  if (!furnishingGrips_) furnishingGrips_ = std::make_shared<FurnishingGrips>(host_, recent_);
  return *furnishingGrips_;
}

WallDrag& SelectTool::wallDrag() {
  if (!wallDrag_) wallDrag_ = std::make_shared<WallDrag>(host_, recent_);
  return *wallDrag_;
}

bool SelectTool::underway() const { return wallDrag_ && wallDrag_->dragging(); }

void SelectTool::deactivate() {
  cancel();
  openingGrips().clear();
  furnishingGrips().clear();
}

void SelectTool::selectionChanged() {
  const bool ofOpening = openingGrips().showing();
  if (!ofOpening && !selectedOpeningOf(host_)) return;
  if (!ofOpening) furnishingGrips().clear();  // the view has one set of grips
  openingGrips().refresh();
}

void SelectTool::applyMeasurement(const QString& text) {
  if (wallDrag().applyMeasurement(text)) return;
  if (!host_.wholeSelection().empty() && selectedFurnishingOf(host_) && furnishingGrips().applyMeasurement(text)) return;
  openingGrips().applyMeasurement(text);
}

void SelectTool::mouseMove(const ToolEvent& e) {
  if (wallDrag().mouseMove(e)) return;
  // Lane codereview2: the view has one set of grips: those of what was selected before go first, and what is selected shows its own.
  if (furnishingGrips().stale()) {
    furnishingGrips().clear();
    openingGrips().clear();
  }
  const bool ofOpening = openingGrips().showing();
  if (openingGrips().mouseMove(e)) return;  // lane gui3: dragging a door / window (or its end); else its grips
  if (ofOpening && !openingGrips().showing()) furnishingGrips().clear();
  if (!boxStart_ && furnishingGrips().mouseMove(e)) return;  // lane furniture1
  if (boxStart_) {
    if (!boxOverElement_ || (e.pos - *boxStart_).manhattanLength() >= 5) {
      host_.viewport().setRubberBand(QRect(*boxStart_, e.pos).normalized());
    }
    return;
  } host_.viewport().pickElement(e.pos); }

SelectTool::Mode SelectTool::modeOf(Qt::KeyboardModifiers modifiers) {
  const bool ctrl = modifiers & Qt::ControlModifier, shift = modifiers & Qt::ShiftModifier;
  if (ctrl && shift) return Mode::Remove;
  if (ctrl) return Mode::Add;
  if (shift) return Mode::Toggle;
  return Mode::Replace;
}

void SelectTool::apply(const std::vector<ElementRef>& elements, const std::vector<doc::ObjectId>& whole, Mode mode,
                       bool eachOnItsOwn) {
  std::vector<ElementRef> parts;
  std::vector<doc::ObjectId> wholes;
  if (mode != Mode::Replace) {
    parts = host_.elementSelection();
    wholes = host_.wholeSelection();
  }
  // Membership by set (thousands of faces and edges from one box): what is
  // in `parts` / `wholes`; the lists keep the order and drop what was
  // taken off at the end.
  using Key = std::tuple<doc::ObjectId, int, int>;
  auto key = [](const ElementRef& e) { return Key{e.objectId, static_cast<int>(e.type), e.index}; };
  std::set<Key> inParts;
  for (const ElementRef& e : parts) inParts.insert(key(e));
  std::set<doc::ObjectId> inWholes(wholes.begin(), wholes.end());
  auto addPart = [&](const ElementRef& e) {
    if (!inWholes.count(e.objectId) && inParts.insert(key(e)).second) parts.push_back(e);
  };
  auto addWhole = [&](const doc::ObjectId& id) {
    if (inWholes.insert(id).second) wholes.push_back(id);
  };
  // Toggle as one: everything picked selected already -> all off, else on.
  const bool allIn =
      std::all_of(elements.begin(), elements.end(), [&](const ElementRef& e) { return inParts.count(key(e)) > 0; }) &&
      std::all_of(whole.begin(), whole.end(), [&](const doc::ObjectId& id) { return inWholes.count(id) > 0; });
  for (const ElementRef& e : elements) {
    const bool in = inParts.count(key(e)) > 0;
    const bool off = mode == Mode::Remove || (mode == Mode::Toggle && (eachOnItsOwn ? in : allIn));
    if (off) {
      inParts.erase(key(e));
    } else {
      addPart(e);
    }
  }
  for (const doc::ObjectId& id : whole) {
    const bool in = inWholes.count(id) > 0;
    const bool off = mode == Mode::Remove || (mode == Mode::Toggle && (eachOnItsOwn ? in : allIn));
    if (off) {
      inWholes.erase(id);
    } else {
      addWhole(id);
    }
  }
  // Taken off, or covered by its whole object selected.
  parts.erase(std::remove_if(parts.begin(), parts.end(),
                             [&](const ElementRef& e) { return !inParts.count(key(e)) || inWholes.count(e.objectId); }),
              parts.end());
  wholes.erase(std::remove_if(wholes.begin(), wholes.end(), [&](const doc::ObjectId& id) { return !inWholes.count(id); }),
               wholes.end());
  host_.setMixedSelection(parts, wholes);
}

doc::ObjectId addressedIn(const doc::Document& document, const doc::ObjectId& leaf, const doc::ObjectId& context) {
  if (context.empty()) return document.rootOf(leaf);
  // Inside a group: the child of the edited group that contains the leaf.
  doc::ObjectId current = leaf;
  int guard = 0;
  while (guard++ < 1000) {
    const doc::Object* o = document.find(current);
    if (!o) break;
    if (o->parent == context) return current;
    if (o->parent.empty()) break;
    current = o->parent;
  }
  return {};  // outside the edited group
}

// In a plan (docs/114, lane handfix): the opening whose place in the plan is under the cursor, where its
// symbol and mark are drawn: within its width, from a little outside the wall to a little inside it, and cut by
// the plan. The move tool grabs it; the select tool picks it before what lies over it (the frame's joists).
std::optional<std::pair<doc::ObjectId, std::size_t>> planOpeningAt(ToolHost& host, const QPoint& pos) {
  const auto cut = host.viewport().planCut();
  if (!cut) return std::nullopt;
  const doc::Modeler& m = host.modeler();
  const snap::Ray ray = host.viewport().rayAt(pos);
  if (std::abs(ray.direction.Z()) <= 1e-6) return std::nullopt;
  const double t = (*cut - ray.origin.Z()) / ray.direction.Z();
  const gp_Pnt p = ray.origin.Translated(gp_Vec(ray.direction) * t);
  double best = 1e300;
  std::optional<std::pair<doc::ObjectId, std::size_t>> found;
  for (const doc::OpeningRow& r : doc::openingSchedule(m.document()).rows) {
    if (!host.viewport().inPlan(r)) continue;  // lane blankwalk1: a high window of the storey too
    if (addressedIn(m.document(), r.host, host.editingGroup()) != r.host) continue;
    const gp_Vec to(r.center, gp_Pnt(p.X(), p.Y(), r.center.Z()));
    const double along = to.Dot(gp_Vec(gp::DZ().Crossed(r.normal))), out = to.Dot(gp_Vec(r.normal));
    if (std::abs(along) > r.width / 2 + 50.0 || out > 150.0 || out < -r.depth - 150.0) continue;
    const double d = std::abs(along) + std::abs(out + r.depth / 2);
    if (d < best) best = d, found = std::make_pair(r.host, r.index);
  }
  return found;
}

// Lane wallmove1: in a plan, a post or a 筋かい drawn in a wall lay over it, and the click meant for the wall took the whole frame:
// the wall under the cursor, when what was picked is a frame's. Alt picks the frame as before.
std::optional<doc::ObjectId> planWallOverFrame(ToolHost& host, const ToolEvent& e, const doc::ObjectId& picked) {
  const auto cut = host.viewport().planCut();
  // docs/lanes/uiwin1.md: and the grid line it stands on (a click on the middle of a wall took the whole grid).
  if (!cut || (e.modifiers & Qt::AltModifier)) return std::nullopt;
  if (!host.viewport().inFrame(picked) && !host.modeler().gridSpec(host.modeler().document().rootOf(picked))) return std::nullopt;
  const snap::Ray ray = host.viewport().rayAt(e.pos);
  if (std::abs(ray.direction.Z()) <= 1e-6) return std::nullopt;
  const auto wall = host.modeler().wallAt(ray.origin.Translated(gp_Vec(ray.direction) * ((*cut - ray.origin.Z()) / ray.direction.Z())));
  if (!wall || !host.modeler().document().isVisible(*wall) || addressedIn(host.modeler().document(), *wall, host.editingGroup()) != *wall)
    return std::nullopt;
  return wall;
}

doc::ObjectId SelectTool::target(const doc::ObjectId& leaf) const {
  return addressedIn(host_.modeler().document(), leaf, host_.editingGroup());
}

void SelectTool::mousePress(const ToolEvent& e) {
  const Mode mode = modeOf(e.modifiers);
  // Lane handfix: in a plan, a click on a door / window's place picks that opening (its hole's faces), before
  // the frame's joists drawn over it, so its row in the properties (ポーチ・段・出窓・庇) is one click away.
  // Alt picks what lies there as before.
  // Lane gui3: the same in 3D (a face of the hole or its outline picks the whole opening), and a press on an opening
  // without Ctrl / Shift also takes it to drag along its wall; on a grip of the selected one, to drag that end.
  openingGrips().cancel();
  furnishingGrips().cancel();
  wallDrag().cancel();
  if (!(e.modifiers & Qt::AltModifier)) {
    if (mode == Mode::Replace && (openingGrips().pressGrip(e) || furnishingGrips().pressGrip(e))) return;
    // docs/lanes/uiwin4.md: a room's name is the room, whatever is drawn under it (the bath, a pipe, a wall behind a long name).
    if (const auto named = host_.viewport().roomNameAt(e.pos); named && target(*named) == *named) {
      beforeElements_ = host_.elementSelection();
      beforeWhole_ = host_.wholeSelection();
      boxStart_ = e.pos;
      boxMode_ = mode;
      boxOverElement_ = true;
      sinceDoubleClick_.invalidate();
      apply({}, {*named}, mode);
      return;
    }
    if (const auto under = openingUnderCursor(host_, e)) {
      const std::vector<ElementRef> hole = openingHoleFaces(host_, under->first, under->second);
      if (!hole.empty() && mode == Mode::Replace) {
        if (selectedOpeningOf(host_) != under) host_.setElementSelection(hole);
        sinceDoubleClick_.invalidate();
        openingGrips().armMove(e, under->first, under->second);
        if (!host_.viewport().planCut())  // lane roofux1fix: what is seen through the glass has its own way
          host_.setStatus(QObject::tr("開口を選びました。ガラスや扉の奥に見えている物を選ぶ時は Alt+クリックです"));
        return;
      }
      if (!hole.empty()) {
        beforeElements_ = host_.elementSelection();
        beforeWhole_ = host_.wholeSelection();
        boxStart_ = e.pos;
        boxMode_ = mode;
        boxOverElement_ = true;
        sinceDoubleClick_.invalidate();
        apply(hole, {}, mode);
        return;
      }
    }
  }
  auto picked = host_.viewport().pickElement(e.pos, e.modifiers & Qt::AltModifier);
  if (picked)  // lane wallmove1: the wall, before the posts and braces drawn in it
    if (const auto wall = planWallOverFrame(host_, e, picked->objectId)) picked = ElementRef{*wall};
  // Lane gui3 (hands-on report 4-1): in a plan, a click in a room (on nothing, its floor, a grid line or its marker)
  // picks the room, so its name and finishes are one click away (the grid's lines run over the rooms' labels).
  if (!(e.modifiers & Qt::AltModifier) && host_.viewport().planCut()) {
    bool background = !picked;
    if (picked) {
      const doc::Modeler& m = host_.modeler();
      const doc::ObjectId root = m.document().rootOf(picked->objectId);
      const doc::Object* leaf = m.document().find(picked->objectId);
      std::string kind;
      if (leaf)
        if (const auto it = leaf->attributes.find("kind"); it != leaf->attributes.end()) kind = it->second;
      // Lane uxwalk1: and on the joists under its floor, which lie everywhere: the click in the LDK took the whole frame.
      background = m.gridSpec(root) != nullptr || kind == "slab" || kind == "room" || host_.viewport().frameUnderFloor(picked->objectId);
    }
    // Lane uxwalk1: a fixture as drawn, before the room it stands in and the floor's framing under it.
    // Lane blankwalk6: a device's symbol the same way, and before the wall it is put in (a 給気口, a 換気扇).
    std::optional<doc::ObjectId> under = host_.viewport().deviceAt(e.pos);
    if (!under && (background || host_.viewport().inFrame(picked->objectId))) under = host_.viewport().fixtureAt(e.pos);
    if (under || background) {
      if (const auto room = under ? under : planRoomAt(host_, e.pos)) {
        beforeElements_ = host_.elementSelection();
        beforeWhole_ = host_.wholeSelection();
        boxStart_ = e.pos;
        boxMode_ = mode;
        boxOverElement_ = true;
        sinceDoubleClick_.invalidate();
        apply({}, {*room}, mode);
        return;
      }
    }
  }
  if (!picked) {
    // Empty space: a click clears the selection, a drag selects a box.
    boxStart_ = e.pos;
    boxMode_ = mode;
    boxOverElement_ = false;
    return;
  }
  // A drag from here draws a box all the same.
  beforeElements_ = host_.elementSelection();
  beforeWhole_ = host_.wholeSelection();
  boxStart_ = e.pos;
  boxMode_ = mode;
  boxOverElement_ = true;
  doc::ObjectId addressed = target(picked->objectId);
  if (addressed.empty()) {
    // Clicked outside the edited group: leave it, as in SketchUp.
    host_.exitGroup();
    addressed = target(picked->objectId);
  }
  const doc::Document& document = host_.modeler().document();
  const doc::Object* owner = document.find(picked->objectId);
  // Groups and components are picked as a whole, like SketchUp.
  // Locked ones too: selected whole (shown red), never their faces or edges.
  const doc::Object* addressedObject = document.find(addressed);
  // Lane roofmat1: a frame's 野地板・鼻隠し・けらばの腕木 pressed in the 3D is picked itself, so the fields of its 材料 are there at once; pressed
  // again, the whole frame, as any other member of it is.
  if (mode == Mode::Replace && !(e.modifiers & Qt::AltModifier) && !host_.viewport().planCut() && owner && addressed != picked->objectId && addressedObject &&
      !addressedObject->locked && !owner->locked) {
    const auto kind = owner->attributes.find("kind"), key = owner->attributes.find("frame_key");
    if (kind != owner->attributes.end() && key != owner->attributes.end() && !construction::roofOfFramePart(key->second).empty() &&
        (kind->second == "roof_sheathing" || kind->second == "fascia" || kind->second == "verge_arm") &&
        host_.wholeSelection() != std::vector<doc::ObjectId>{picked->objectId}) {
      apply({}, {picked->objectId}, mode);
      host_.setStatus(QObject::tr("%1を選びました。材料・厚さ・仕上げ・留め方は右の属性で入れます（もう一度クリックすると架構の全体）")
                          .arg(kind->second == "fascia" ? QObject::tr("鼻隠し") : kind->second == "verge_arm" ? QObject::tr("けらばの腕木") : QObject::tr("野地板")));
      return;
    }
  }
  if (addressed != picked->objectId || (owner && owner->kind() == doc::ObjectKind::Instance) ||
      (addressedObject && addressedObject->locked)) {
    apply({}, {addressed}, mode);
    return;
  }
  // Lane furniture1: a 造作 is picked whole; pressed without Ctrl / Shift it is taken to drag along the walls.
  if (!(e.modifiers & Qt::AltModifier) && owner && doc::isFurnishing(*owner)) {
    sinceDoubleClick_.invalidate();
    if (mode != Mode::Replace) {
      apply({}, {picked->objectId}, mode);
      return;
    }
    boxStart_.reset();
    if (host_.wholeSelection() != std::vector<doc::ObjectId>{picked->objectId} || !host_.elementSelection().empty()) host_.setSelection({picked->objectId});
    furnishingGrips().armMove(e, picked->objectId);
    return;
  }
  // Lane wording2 (U-12, docs/406 その 9「全部おすすめで」): a part of the building (wall, floor, roof, room, stair...) is
  // picked whole by one click, as the person means it; Alt picks its face or edge as before (push / pull a wall's face).
  if (!(e.modifiers & Qt::AltModifier) && owner) {
    static const std::set<std::string> parts{"wall", "slab", "roof", "room", "stair", "ceiling", "canopy", "balcony",
                                             "roof_flashing", "bay_window", "porch", "earth_floor",
                                             "roof_gutter", "downspout", "snow_guard", "skylight", "ridge_vent"};  // docs/lanes/roofparts1.md
    if (const auto k = owner->attributes.find("kind"); k != owner->attributes.end() && parts.count(k->second)) {
      sinceDoubleClick_.invalidate();
      if (mode == Mode::Replace && wallDrag().arm(e, picked->objectId)) {  // selected already: a drag moves it
        boxStart_.reset();
        return;
      }
      apply(host_.viewport().allElements(picked->objectId), {}, mode);
      if (mode == Mode::Replace && k->second == "wall" && host_.viewport().planCut())
        host_.setStatus(QObject::tr("壁を選びました。もう一度押してそのままドラッグすると動かせます（通り芯に吸い付きます）"));
      return;
    }
  }
  // Third click shortly after a double-click: the whole object.
  const bool triple = sinceDoubleClick_.isValid() && sinceDoubleClick_.elapsed() < 450 &&
                      (e.pos - doubleClickPos_).manhattanLength() < 6;
  sinceDoubleClick_.invalidate();
  if (triple) {
    apply(host_.viewport().allElements(picked->objectId), {}, mode);
    return;
  }
  apply({*picked}, {}, mode);
}

void SelectTool::cancel() {
  wallDrag().cancel();
  openingGrips().cancel();
  furnishingGrips().cancel();
  boxStart_.reset();
  host_.viewport().setRubberBand(std::nullopt);
}

void SelectTool::mouseRelease(const ToolEvent& e) {
  release(e);
  host_.clickedInView();
}

void SelectTool::release(const ToolEvent& e) {
  if (wallDrag().mouseRelease(e)) return;
  if (openingGrips().mouseRelease(e)) return;
  if (furnishingGrips().mouseRelease(e)) return;  // lane furniture1
  if (!boxStart_) return;
  const QPoint start = *boxStart_;
  boxStart_.reset();
  host_.viewport().setRubberBand(std::nullopt);
  if ((e.pos - start).manhattanLength() < 5) {
    if (boxMode_ == Mode::Replace && !boxOverElement_) host_.setSelection({});
    return;
  }
  if (boxOverElement_) host_.setMixedSelection(beforeElements_, beforeWhole_);  // the press only began the box
  boxSelect(QRect(start, e.pos).normalized(), e.pos.x() < start.x(), boxMode_);
}

namespace {

// An element's outline on screen: polylines through points along its edges.
std::vector<std::vector<QPointF>> screenOutline(Viewport& viewport, const TopoDS_Shape& element) {
  std::vector<std::vector<QPointF>> out;
  TopTools_IndexedMapOfShape edges;
  TopExp::MapShapes(element, TopAbs_EDGE, edges);
  for (int i = 1; i <= edges.Extent(); ++i) {
    const TopoDS_Edge edge = TopoDS::Edge(edges(i));
    if (BRep_Tool::Degenerated(edge)) continue;
    BRepAdaptor_Curve c(edge);
    const int steps = c.GetType() == GeomAbs_Line ? 1 : 24;
    std::vector<QPointF> line;
    for (int k = 0; k <= steps; ++k) {
      const double t = c.FirstParameter() + (c.LastParameter() - c.FirstParameter()) * k / steps;
      line.push_back(QPointF(viewport.toWidget(c.Value(t))));
    }
    out.push_back(std::move(line));
  }
  return out;
}

bool segmentMeetsRect(const QPointF& a, const QPointF& b, const QRectF& r) {
  if (r.contains(a) || r.contains(b)) return true;
  const QLineF ab(a, b);
  const QLineF sides[] = {QLineF(r.topLeft(), r.topRight()), QLineF(r.topRight(), r.bottomRight()),
                          QLineF(r.bottomRight(), r.bottomLeft()), QLineF(r.bottomLeft(), r.topLeft())};
  for (const QLineF& side : sides) {
    if (ab.intersects(side, nullptr) == QLineF::BoundedIntersection) return true;
  }
  return false;
}

// Window (left to right): the whole element inside. Crossing (right to
// left): any of it inside or touched - for a face also a box lying inside
// the face, when `inside` allows it (only the front face there, unless
// X-ray shows them all).
bool elementInBox(Viewport& viewport, const TopoDS_Shape& element, const QRectF& rect, bool crossing, bool inside) {
  const auto outline = screenOutline(viewport, element);
  if (outline.empty()) return false;
  if (!crossing) {
    for (const auto& line : outline) {
      for (const QPointF& p : line) {
        if (!rect.contains(p)) return false;
      }
    }
    return true;
  }
  for (const auto& line : outline) {
    for (std::size_t k = 1; k < line.size(); ++k) {
      if (segmentMeetsRect(line[k - 1], line[k], rect)) return true;
    }
  }
  if (element.ShapeType() != TopAbs_FACE || !inside) return false;
  // The box inside the face (outer outline round its centre, not in a hole).
  QPolygonF outer;
  for (TopExp_Explorer e(BRepTools::OuterWire(TopoDS::Face(element)), TopAbs_EDGE); e.More(); e.Next()) {
    for (const auto& line : screenOutline(viewport, e.Current())) {
      for (const QPointF& p : line) outer << p;
    }
  }
  return outer.containsPoint(rect.center(), Qt::OddEvenFill);
}

}  // namespace

void SelectTool::boxSelect(const QRect& rect, bool crossing, Mode mode) {
  // Like SketchUp: raw geometry of the current context is taken face by
  // face and edge by edge; groups, components (and locked objects) as one.
  const doc::Document& document = host_.modeler().document();
  const doc::ObjectId context = host_.editingGroup();
  Viewport& viewport = host_.viewport();
  const QRectF box(rect);
  // What the box holds; then combined with the selection by `mode`.
  std::vector<ElementRef> elements;
  std::vector<doc::ObjectId> whole;
  // A box lying inside faces only: the front one (X-ray: every one there).
  const std::optional<ElementRef> front =
      viewport.xRay() || !crossing ? std::nullopt : viewport.pickElement(box.center().toPoint());
  std::set<std::tuple<doc::ObjectId, int, int>> taken;
  auto addElement = [&](const ElementRef& e) {
    if (taken.emplace(e.objectId, static_cast<int>(e.type), e.index).second) elements.push_back(e);
  };
  // Exact bounds of each distinct shape once (placements of a component
  // share theirs), its corners then placed like each object: thousands of
  // copies in the box took seconds.
  std::map<const void*, Bnd_Box> localBounds;
  auto placedCorners = [&](const doc::Object& leaf, std::vector<gp_Pnt>& corners) {
    const TopoDS_Shape& local = leaf.shape;
    gp_Trsf world = document.worldTransform(leaf);
    Bnd_Box box;
    if (local.Location().IsIdentity()) {
      auto it = localBounds.find(local.TShape().get());
      if (it == localBounds.end()) it = localBounds.emplace(local.TShape().get(), geom::exactBounds(local)).first;
      box = it->second;
    } else {
      box = geom::exactBounds(document.worldShape(leaf));
      world = gp_Trsf();
    }
    if (box.IsVoid()) return;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    for (int i = 0; i < 8; ++i) {
      corners.push_back(gp_Pnt(i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0).Transformed(world));
    }
  };
  for (const doc::Object& o : document.objects()) {
    if (o.parent != context || !document.isVisible(o.id)) continue;
    const doc::ObjectKind kind = o.kind();
    const bool raw = !o.locked && (kind == doc::ObjectKind::Curve || kind == doc::ObjectKind::Face ||
                                   kind == doc::ObjectKind::Shell || kind == doc::ObjectKind::Solid);
    if (raw) {
      // The object's footprint first: wholly inside the box, every face and
      // edge is; clear of it, none is. Only objects across its border are
      // looked at element by element.
      std::vector<gp_Pnt> corners;
      placedCorners(o, corners);
      QRectF footprint;
      for (const gp_Pnt& c : corners) {
        const QPointF p(viewport.toWidget(c));
        footprint = footprint.isNull() ? QRectF(p, QSizeF(0.01, 0.01)) : footprint.united(QRectF(p, QSizeF(0.01, 0.01)));
      }
      const bool clear = !corners.empty() && !footprint.intersects(box);
      const bool within = !corners.empty() && box.contains(footprint);
      if (clear) continue;
      const std::vector<int> hidden = doc::hiddenEdgeIndices(o);
      for (const ElementRef& e : viewport.allElements(o.id)) {
        if (e.type == TopAbs_EDGE && std::find(hidden.begin(), hidden.end(), e.index) != hidden.end()) continue;
        if (within) {
          addElement(e);
          continue;
        }
        const TopoDS_Shape shape = viewport.elementShape(e);
        const bool inside = viewport.xRay() || (front && *front == e);
        if (!shape.IsNull() && elementInBox(viewport, shape, box, crossing, inside)) addElement(e);
      }
      continue;
    }
    // One unit: the screen footprint of its exact bounds (and its children's).
    std::vector<gp_Pnt> corners;
    for (const doc::ObjectId& id : document.subtree(o.id)) {
      const doc::Object* leaf = document.find(id);
      if (!leaf || leaf->shape.IsNull() || !document.isVisible(id)) continue;
      placedCorners(*leaf, corners);
    }
    if (corners.empty()) continue;
    QRect footprint;
    bool allInside = true;
    for (const gp_Pnt& corner : corners) {
      const QPoint p = viewport.toWidget(corner);
      allInside = allInside && rect.contains(p);
      footprint = footprint.isNull() ? QRect(p, QSize(1, 1)) : footprint.united(QRect(p, QSize(1, 1)));
    }
    const bool hit = crossing ? rect.intersects(footprint) : allInside;
    if (hit && std::find(whole.begin(), whole.end(), o.id) == whole.end()) whole.push_back(o.id);
  }
  apply(elements, whole, mode, true);
  int faces = 0, edges = 0;
  for (const ElementRef& e : elements) (e.type == TopAbs_FACE ? faces : edges)++;
  host_.setStatus(QObject::tr("面 %1 / エッジ %2 / オブジェクト %3 を選択（左→右: 完全に囲んだもの / 右→左: 触れたもの）")
                      .arg(faces)
                      .arg(edges)
                      .arg(whole.size()));
}

bool SelectTool::mouseDoubleClick(const ToolEvent& e) {
  const auto picked = host_.viewport().pickElement(e.pos);
  if (!picked) {
    // Only Select owns this gesture. Drawing tools keep their own finish
    // actions, and modifier-assisted selection must not end group editing.
    if (host_.editingGroup().empty() || e.modifiers != Qt::NoModifier) return false;
    cancel();
    sinceDoubleClick_.invalidate();
    host_.exitGroup();  // same component commit / edit cleanup as Escape
    return true;
  }
  const doc::Document& document = host_.modeler().document();
  const doc::ObjectId addressed = target(picked->objectId);
  if (addressed.empty()) return false;
  const doc::Object* o = document.find(addressed);
  if (o && o->locked) {  // not opened, its faces not picked
    host_.reportError(QObject::tr("ロックされています（右クリック > ロック解除 で編集できます）"));
    return true;
  }
  if (o && o->kind() == doc::ObjectKind::Group) {
    host_.enterGroup(addressed);  // edit inside the group
    return true;
  }
  if (o && o->kind() == doc::ObjectKind::Instance) {
    host_.enterGroup(addressed);  // edit the component's definition in place
    return true;
  }
  if (addressed != picked->objectId) return false;
  sinceDoubleClick_.start();
  doubleClickPos_ = e.pos;
  apply(host_.viewport().withNeighbours(*picked), {}, modeOf(e.modifiers));
  return true;
}

// --- Drawing base ---------------------------------------------------------------

snap::SnapResult DrawingTool::snapAt(const ToolEvent& e, std::optional<gp_Pnt> anchor,
                                     std::optional<gp_Pln> plane) {
  lastEvent_ = e;
  std::optional<gp_Pnt> sticky;
  if (last_.kind == snap::SnapKind::Endpoint || last_.kind == snap::SnapKind::Midpoint ||
      last_.kind == snap::SnapKind::Origin || last_.kind == snap::SnapKind::Center) {  // lane snaps: centres too
    sticky = last_.point;
  }
  last_ = host_.viewport().snap(e.pos, anchor, anchor ? locked_ : std::nullopt, plane,
                                trackedPoints_, trackedDirections_, sticky);
  host_.viewport().showSnap(last_, anchor);

  // Remember hovered points / edges for later inference (SketchUp tracking).
  const bool isPoint = last_.kind == snap::SnapKind::Endpoint ||
                       last_.kind == snap::SnapKind::Midpoint ||
                       last_.kind == snap::SnapKind::Origin ||
                       last_.kind == snap::SnapKind::Center ||        // lane snaps: tracked too
                       last_.kind == snap::SnapKind::Intersection;
  if (isPoint && (!anchor || anchor->Distance(last_.point) > 1e-6)) {
    const bool known = std::any_of(trackedPoints_.begin(), trackedPoints_.end(),
                                   [&](const gp_Pnt& p) { return p.Distance(last_.point) < 1e-6; });
    if (!known) {
      trackedPoints_.push_back(last_.point);
      if (trackedPoints_.size() > 2) trackedPoints_.erase(trackedPoints_.begin());
    }
  }
  if (last_.kind == snap::SnapKind::OnEdge && last_.edgeDirection) {
    trackedDirections_ = {*last_.edgeDirection};
  }
  return last_;
}

void DrawingTool::resetTracking() {
  trackedPoints_.clear();
  trackedDirections_.clear();
}

bool DrawingTool::keyPress(QKeyEvent* event) {
  if (event->isAutoRepeat()) return false;
  auto toggle = [&](const gp_Dir& d) {
    if (locked_ && locked_->IsParallel(d, 1e-9) && !shiftLock_) {
      locked_.reset();
    } else {
      locked_ = d;
      shiftLock_ = false;
    }
    refresh();
    return true;
  };
  switch (event->key()) {
    case Qt::Key_Shift:
      if (last_.axis) {
        locked_ = *last_.axis;
        shiftLock_ = true;
        refresh();
      }
      return true;
    case Qt::Key_Right: return toggle(redAxis(host_));
    case Qt::Key_Left: return toggle(greenAxis(host_));
    case Qt::Key_Up: return toggle(gp::DZ());
    case Qt::Key_Down:
      resetLock();
      refresh();
      return true;
    default: return false;
  }
}

bool DrawingTool::keyRelease(QKeyEvent* event) {
  if (event->isAutoRepeat() || event->key() != Qt::Key_Shift) return false;
  if (shiftLock_) {
    resetLock();
    refresh();
  }
  return true;
}

void DrawingTool::resetLock() {
  locked_.reset();
  shiftLock_ = false;
}

void DrawingTool::refresh() {
  if (lastEvent_) mouseMove(*lastEvent_);
}

namespace {

QString axisText(const gp_Dir& d, ToolHost& host) {
  if (!d.IsParallel(gp::DX(), 1e-9) && d.IsParallel(redAxis(host), 1e-9)) return QObject::tr("作業軸の赤");
  if (!d.IsParallel(gp::DY(), 1e-9) && d.IsParallel(greenAxis(host), 1e-9)) return QObject::tr("作業軸の緑");
  if (d.IsParallel(gp::DX(), 1e-9)) return QObject::tr("X 軸（赤）");
  if (d.IsParallel(gp::DY(), 1e-9)) return QObject::tr("Y 軸（緑）");
  if (d.IsParallel(gp::DZ(), 1e-9)) return QObject::tr("Z 軸（青）");
  return QObject::tr("推論した方向");
}

QString planeText(const gp_Pln& p) {
  const gp_Dir n = p.Axis().Direction();
  if (n.IsParallel(gp::DZ(), 1e-9)) {
    const double z = p.Location().Z();
    return std::abs(z) < 1e-6 ? QObject::tr("地面") : QObject::tr("高さ %1 の水平面").arg(QString::number(z, 'f', 0));
  }
  if (std::abs(n.Z()) < 1e-9) {
    const QString facing = n.IsParallel(gp::DX(), 1e-9)   ? QObject::tr("X 方向を向いた")
                           : n.IsParallel(gp::DY(), 1e-9) ? QObject::tr("Y 方向を向いた")
                                                          : QObject::tr("斜めを向いた");
    return QObject::tr("%1縦の面").arg(facing);
  }
  return QObject::tr("傾いた面");
}

QString objectName(ToolHost& host, const doc::ObjectId& id) {
  const doc::Object* o = host.modeler().document().find(id);
  if (!o) return {};
  // Lane uifuzz1: a part of a generated frame ("through_column column/0/0/1") by what it is (「通し柱」).
  if (const auto kind = o->attributes.find("kind"); kind != o->attributes.end() && o->name.rfind(kind->second + " ", 0) == 0 &&
      o->attributes.count("frame_key")) {
    std::string label;
    doc::similarKey(host.modeler().document(), *o, doc::SimilarBy::Kind, &label);
    if (!label.empty()) return QString::fromStdString(label);
  }
  return QString::fromStdString(doc::shownName(o->name));
}

}  // namespace

QString DrawingTool::constraintText() const {
  QStringList parts;
  if (const QString t = targetText(); !t.isEmpty()) parts << QObject::tr("対象: %1").arg(t);
  if (const auto plane = workingPlane()) parts << QObject::tr("作業面: %1").arg(planeText(*plane));
  if (locked_) {
    parts << (shiftLock_ ? QObject::tr("方向: %1 に固定（Shift を離すと解除）")
                         : QObject::tr("方向: %1 に固定（↓で解除）"))
                 .arg(axisText(*locked_, host_));
  }
  return parts.join(QStringLiteral(" ｜ "));
}

std::optional<gp_Pln> LineTool::workingPlane() const {
  if (points_.empty()) return std::nullopt;
  return drawPlane_ ? *drawPlane_ : gp_Pln(points_.front(), gp::DZ());
}

std::optional<gp_Pln> PlanPolylineTool::workingPlane() const {
  if (points_.empty()) return std::nullopt;
  return gp_Pln(points_.front(), gp::DZ());
}

std::optional<gp_Pln> ArcTool::workingPlane() const {
  if (stage_ == Stage::Start) return std::nullopt;
  return gp_Pln(plane_.origin, plane_.normal);
}

std::optional<gp_Pln> CircleTool::workingPlane() const {
  if (!hasCentre_) return std::nullopt;
  return gp_Pln(plane_.origin, plane_.normal);
}

std::optional<gp_Pln> PolygonTool::workingPlane() const {
  if (!hasCentre_) return std::nullopt;
  return gp_Pln(plane_.origin, plane_.normal);
}

std::optional<gp_Pln> RectangleTool::workingPlane() const {
  if (!hasCorner_) return std::nullopt;
  return gp_Pln(plane_.origin, plane_.normal);
}

std::optional<gp_Pln> RotateTool::workingPlane() const {
  if (stage_ == Stage::Center) return std::nullopt;
  return gp_Pln(center_, normal_);
}

QString RotateTool::targetText() const {
  if (stage_ == Stage::Center) return {};
  return targets_.size() == 1 ? objectName(host_, targets_.front()) : QObject::tr("%1 個").arg(targets_.size());
}

QString MoveTool::targetText() const {
  if (!moving_) return {};
  if (opening_) return QObject::tr("%1 の開口 %2（壁の中で動かす）").arg(objectName(host_, opening_->host)).arg(opening_->index);
  if (stretch_) return QObject::tr("%1 の面（法線方向に伸縮）").arg(objectName(host_, stretch_->first));
  if (corners_) return QObject::tr("%1 の%2（面は平らなまま）").arg(objectName(host_, corners_->object), corners_->what);
  return targets_.size() == 1 ? objectName(host_, targets_.front()) : QObject::tr("%1 個").arg(targets_.size());
}

QString PushPullTool::constraintText() const {
  if (!dragging_) return {};
  return QObject::tr("対象: %1 の面 ｜ 方向: 面の法線に固定").arg(objectName(host_, objectId_));
}

QString OpeningTool::constraintText() const {
  if (!hover_) return {};
  return QObject::tr("対象: %1 ｜ 作業面: %2").arg(objectName(host_, hover_->host), planeText(gp_Pln(hover_->at, hover_->normal)));
}

QString DrawingTool::lockSuffix() const {
  return locked_ ? QObject::tr("（方向ロック中・↓で解除）") : QString();
}

namespace {
// Sketch plane for a shape started at `r`: the face under the cursor when
// the click is on a face (or on one of its edges/corners), else horizontal.
// Why a closed loop could not become a face, for the user (F-04/F-06).
QString loopFailureText(const std::string& error) {
  if (error.find("not planar") != std::string::npos) {
    return QObject::tr("輪郭が同じ平面上にないため面にできません。線はそのまま残しました"
                       "（曲面を張るには曲面メニューのロフトを使います）");
  }
  if (error.find("crosses itself") != std::string::npos) {
    return QObject::tr("輪郭が自分自身と交差しているため面にできません。線はそのまま残しました");
  }
  return QObject::tr("輪郭を面にできませんでした（%1）。線はそのまま残しました").arg(QString::fromStdString(error));
}

// Creates a curve and, if it closes a loop, the face — one undo step (F-08).
template <class Create>
void createCurveAndFace(ToolHost& host, Create create, const char* undoName) {
  doc::Modeler& m = host.modeler();
  m.history().beginGroup(undoName);
  auto curve = create();
  if (!curve) {
    m.history().abortGroup();
    host.reportError(QString::fromStdString(curve.error()));
    return;
  }
  auto divided=m.splitWithCurve(*curve);
  if(!divided) {
    m.history().abortGroup();host.reportError(QString::fromStdString(divided.error()));return;
  }
  if(*divided) {
    m.history().endGroup();host.setStatus(QObject::tr("面を分割しました。分かれた面をプッシュ/プルできます"));return;
  }
  bool loopFound = false;
  auto face = m.faceFromLoop(*curve, &loopFound);
  // Not closed end to end: crossing other lines (or itself) may still close areas.
  std::optional<Result<std::vector<doc::ObjectId>>> crossed;
  if (!face && !loopFound) crossed = m.facesFromCrossings(*curve);
  // Lines or faces on top of ones already there: not stacked twice.
  std::vector<doc::ObjectId> made{face ? *face : *curve};
  if (crossed && *crossed) made.insert(made.end(), (*crossed)->begin(), (*crossed)->end());
  if (auto settled = m.settleOverlaps(made); !settled) {
    m.history().abortGroup();
    host.reportError(QString::fromStdString(settled.error()));
    return;
  }
  m.history().endGroup();
  if (face) {
    host.setStatus(QObject::tr("輪郭が閉じたので面を作成しました。そのままプッシュ/プルできます"));
  } else if (loopFound) {
    host.reportError(loopFailureText(face.error()));
  } else if (crossed && *crossed && !(*crossed)->empty()) {
    host.setStatus(QObject::tr("線が交差して囲んだところを面にしました（%1 面）。はみ出した線は残しています")
                       .arg((*crossed)->size()));
  } else if (crossed && !*crossed) {
    host.reportError(loopFailureText((*crossed).error()));
  }
}

geom::SketchPlane planeForStart(Viewport& viewport, const QPoint& pos, const snap::SnapResult& r) {
  // Empty space: the view's work plane (the ground, or an elevation's).
  gp_Dir normal = viewport.constructionPlane().Axis().Direction();
  if (r.kind == snap::SnapKind::OnFace && r.faceNormal) {
    normal = *r.faceNormal;
  } else {
    // A snapped boundary point may project just outside the face after
    // rounding to a pixel. Read a neighbouring visible face through it,
    // rather than silently drawing an arc on the horizontal work plane.
    for(const auto& offset:{QPoint(0,0),QPoint(1,0),QPoint(-1,0),QPoint(0,1),QPoint(0,-1),
                           QPoint(1,1),QPoint(-1,1),QPoint(1,-1),QPoint(-1,-1)}) {
      const auto face=viewport.faceAt(pos+offset);
      if(face && std::abs(gp_Vec(face->first,r.point).Dot(gp_Vec(face->second)))<1e-6) {
        normal=face->second;break;
      }
    }
  }
  return geom::SketchPlane::fromNormal(r.point, normal);
}
}  // namespace

bool DrawingTool::planeKey(QKeyEvent* event) {
  std::optional<gp_Dir> axis;
  switch (event->key()) {
    case Qt::Key_Right: axis = redAxis(host_); break;
    case Qt::Key_Left: axis = greenAxis(host_); break;
    case Qt::Key_Up: axis = gp::DZ(); break;
    case Qt::Key_Down: break;
    default: return false;
  }
  if (event->isAutoRepeat()) return true;
  if (!axis || (heldPlane_ && heldPlane_->IsParallel(*axis, 1e-9))) heldPlane_.reset();
  else heldPlane_ = axis;
  refresh();
  return true;
}

QString DrawingTool::planeHint() const {
  if (!heldPlane_) return QObject::tr("（矢印キーで面の向きを固定: →赤 ←緑 ↑青）");
  if (heldPlane_->IsParallel(redAxis(host_), 1e-9)) return QObject::tr("（赤軸に垂直な面に固定中、↓で解除）");
  if (heldPlane_->IsParallel(greenAxis(host_), 1e-9)) return QObject::tr("（緑軸に垂直な面に固定中、↓で解除）");
  return QObject::tr("（水平な面に固定中、↓で解除）");
}

geom::SketchPlane DrawingTool::standingPlane(const ToolEvent& e, const geom::SketchPlane& start) {
  if (heldPlane_) {
    return start.normal.IsParallel(*heldPlane_, 1e-9) ? start : geom::SketchPlane::fromNormal(start.origin, *heldPlane_);
  }
  // As the rectangle: only points of the model count (not faces).
  const snap::SnapResult r = snapAt(e, start.origin, std::nullopt);
  using K = snap::SnapKind;
  const bool model = r.kind == K::Endpoint || r.kind == K::Midpoint || r.kind == K::OnEdge || r.kind == K::Origin ||
                     r.kind == K::Intersection || r.kind == K::FromPoint;
  if (!model) return start;
  const gp_Vec d(start.origin, r.point);
  if (d.Magnitude() < tolerance::kMinDimension ||
      std::abs(d.Dot(gp_Vec(start.normal))) < tolerance::kMinDimension) {
    return start;
  }
  const gp_Dir view = host_.viewport().viewDirection();
  std::optional<gp_Dir> best;
  for (const gp_Dir& axis : {redAxis(host_), greenAxis(host_), gp::DZ()}) {
    if (axis.IsParallel(start.normal, 1e-9)) continue;
    if (std::abs(d.Dot(gp_Vec(axis))) > 0.25 * d.Magnitude()) continue;  // the point is not in this plane
    if (!best || std::abs(axis.Dot(view)) > std::abs(best->Dot(view))) best = axis;
  }
  return best ? geom::SketchPlane::fromNormal(start.origin, *best) : start;
}

// --- Line -----------------------------------------------------------------------

QString LineTool::name() const { return QObject::tr("線"); }
QCursor LineTool::cursor() const { return toolCursor(CursorKind::Pencil); }

void LineTool::activate() {
  resetTracking();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("長さ"), QString());
  host_.setStatus(QObject::tr("始点をクリック"));
}

void LineTool::cancel() {
  finish();
  host_.viewport().hideSnap();
}


std::optional<gp_Pnt> LineTool::pointAt(const ToolEvent& e) {
  std::optional<gp_Pnt> anchor;
  std::optional<gp_Pln> plane;
  if (!points_.empty()) {
    anchor = points_.back();
    // Stay on the plane the chain started on (a wall face, the ground, ...).
    plane = drawPlane_ ? *drawPlane_ : gp_Pln(*anchor, gp::DZ());
  }
  snap::SnapResult r = snapAt(e, anchor, plane);
  // Closing the loop: snap to the first point of the chain being drawn.
  if (points_.size() >= 2 && !locked_) {
    const snap::ScreenPoint s = host_.viewport().project(points_.front());
    if (std::hypot(s.x - e.pos.x(), s.y - e.pos.y()) < 10.0) {
      r.kind = snap::SnapKind::Endpoint;
      r.point = points_.front();
      r.axis.reset();
      last_ = r;
      host_.viewport().showSnap(r, anchor);
    }
  }
  if (!r.valid()) return std::nullopt;
  host_.setStatus((points_.empty() ? QObject::tr("始点をクリック")
                                   : QObject::tr("クリック：次の点　始点：閉じて面に　Enter・Esc・2 回：終わり")) +
                  QStringLiteral("  [") + snapLabel(r.kind) + QStringLiteral("]") + lockSuffix());
  return r.point;
}

void LineTool::mouseMove(const ToolEvent& e) {
  current_ = pointAt(e);
  if (!points_.empty() && current_) {
    host_.setMeasurement(QObject::tr("長さ"), mm(points_.back().Distance(*current_)));
    // Say what clicking here will do (P-05: predictable before commit).
    std::vector<gp_Pnt> line = points_;
    line.push_back(*current_);
    if (points_.size() >= 3 && current_->Distance(points_.front()) < 1e-6) {
      host_.setStatus(QObject::tr("クリックで閉じて面にします"));
    } else if (host_.modeler().isLooseCurveEnd(*current_)) {
      host_.setStatus(QObject::tr("クリックで線・円弧とつなぎます（輪郭が閉じれば面になります）"));
    } else if (host_.modeler().closesByCrossing(line)) {
      host_.setStatus(QObject::tr("クリックで、線が交差して囲んだところを面にします"));
    } else if (host_.modeler().splitTarget(line)) {
      host_.setStatus(QObject::tr("クリックで面をこの線で分割します"));
    }
  }
  updatePreview();
}

void LineTool::mousePress(const ToolEvent& e) {
  const auto p = pointAt(e);
  if (!p) return;
  if (points_.empty()) drawPlane_ = planeForStart(host_.viewport(), e.pos, last_).plane();
  addPoint(*p);
}

bool LineTool::mouseDoubleClick(const ToolEvent&) {
  finish();
  return true;
}

void LineTool::addPoint(const gp_Pnt& p) {
  if (!points_.empty() && p.Distance(points_.back()) < tolerance::kMinDimension) return;
  if (points_.size() >= 3 && p.Distance(points_.front()) < 1e-6) {
    auto face = host_.modeler().createPolygon(points_);
    if (!face) {
      std::vector<gp_Pnt> closed = points_;
      closed.push_back(points_.front());
      auto line = host_.modeler().createPolyline(closed);
      host_.reportError(QObject::tr("面を作成できませんでした（%1）。線として保存しました。")
                            .arg(QString::fromStdString(face.error())));
      (void)line;
    }
    points_.clear();
    drawPlane_.reset();
    resetLock();
    updatePreview();
    host_.setStatus(QObject::tr("始点をクリック"));
    return;
  }
  points_.push_back(p);
  // Edge to edge across a face of a solid: the face is split right away
  // (SketchUp-style) and the line ends there.
  if (points_.size() >= 2 && host_.modeler().splitWithLine(points_)) {
    points_.clear();
    current_.reset();
    drawPlane_.reset();
    resetLock();
    host_.viewport().clearPreview();
    host_.setStatus(QObject::tr("面を分割しました。分かれた面をプッシュ/プルできます"));
    return;
  }
  // Reaching the end of another loose line or arc, or crossing lines (or
  // itself) so that an area closes: finish here so it becomes a face.
  if (points_.size() >= 2 && (host_.modeler().isLooseCurveEnd(p) || host_.modeler().closesByCrossing(points_))) {
    finish();
    return;
  }
  resetLock();
  updatePreview();
}

// Lane modeltools1: Ctrl+Z while drawing: the last point back, the line goes on from the one before.
bool LineTool::takeBackPoint() {
  if (points_.empty()) return false;
  points_.pop_back();
  if (points_.empty()) {
    current_.reset();
    drawPlane_.reset();
    host_.setMeasurement(QObject::tr("長さ"), QString());
  }
  resetLock();
  updatePreview();
  host_.setStatus(points_.empty() ? QObject::tr("始点をクリック")
                                  : QObject::tr("最後の点を取り消しました。次の点をクリック / Enter・Esc で終了"));
  return true;
}

void LineTool::finish() {
  if (points_.size() >= 2) {
    const std::vector<gp_Pnt> pts = points_;
    createCurveAndFace(host_, [&] { return host_.modeler().createPolyline(pts); }, "Line");
  }
  points_.clear();
  current_.reset();
  drawPlane_.reset();
  resetLock();
  host_.viewport().clearPreview();
  host_.setMeasurement(QObject::tr("長さ"), QString());
}

void LineTool::updatePreview() {
  std::vector<gp_Pnt> pts = points_;
  if (current_ && !pts.empty()) pts.push_back(*current_);
  if (pts.size() < 2) {
    host_.viewport().clearPreview();
    return;
  }
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& p : pts) polygon.Add(p);
  host_.viewport().setPreview(polygon.IsDone() ? polygon.Shape() : TopoDS_Shape());
}

void LineTool::applyMeasurement(const QString& text) {
  if (text.trimmed().isEmpty()) {  // Lane modeltools1: Enter alone ends the line, as the wall's
    finish();
    host_.setStatus(QObject::tr("始点をクリック"));
    return;
  }
  if (writesAPoint(text)) {
    if (points_.empty() && text.startsWith(QLatin1Char('<'))) {
      host_.reportError(QObject::tr("前の点がまだ無いので、始点は [X,Y,Z] で入れます: %1").arg(text));
      return;
    }
    const auto at = pointWritten(text, points_.empty() ? gp_Pnt(0, 0, host_.viewport().workOffset()) : points_.back());
    if (!at || (!points_.empty() && at->Distance(points_.back()) < tolerance::kMinDimension)) {
      host_.reportError(QObject::tr("次の点は [X,Y,Z]（場所）か <X,Y,Z>（前の点から）で入れます: %1").arg(text));
      return;
    }
    addPoint(*at);
    if (points_.empty()) current_.reset();
    else current_ = *at;
    updatePreview();
    return;
  }
  const auto length = parseOne(text);
  if (!length || std::abs(*length) < tolerance::kMinDimension) {  // negative: the other way, as Move's
    host_.reportError(QObject::tr("長さを解釈できません: %1（点なら [X,Y,Z]、前の点からなら <X,Y,Z>）").arg(text));
    return;
  }
  if (points_.empty() || !current_ || current_->Distance(points_.back()) < 1e-9) {
    host_.reportError(QObject::tr("始点をクリックし、方向を示してから長さを入力します"));
    return;
  }
  const gp_Dir dir(gp_Vec(points_.back(), *current_));
  const gp_Pnt end = points_.back().Translated(gp_Vec(dir) * *length);
  addPoint(end);
  // The point may have finished the chain (a face divided, a loop closed):
  // then there is nothing left to follow.
  if (points_.empty()) {
    current_.reset();
    return;
  }
  current_ = end;
  updatePreview();
}

// --- Wall ------------------------------------------------------------------------

// --- Plan polylines (walls, slabs) ------------------------------------------

void PlanPolylineTool::activate() {
  resetTracking();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("最初の点 X,Y"), QString());
  // Lane uxwalk1: the stair's and the roof's own words carry the settings already (they stood twice in the line).
  const QString start = startText(), settings = settingsText();
  host_.setStatus(start.contains(settings) ? start : hintWith(start, QStringLiteral("（") + settings + QStringLiteral("）")));
}

void PlanPolylineTool::cancel() {
  points_.clear();
  current_.reset();
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

void PlanPolylineTool::deactivate() {
  // Switching tools keeps what was drawn (like the line tool).
  finish(false);
  cancel();
}

bool PlanPolylineTool::stepBack() {
  if (points_.empty()) return false;
  points_.pop_back();
  resetLock();
  updatePreview();
  host_.setStatus(points_.empty() ? startText() : QObject::tr("最後の点を取り消しました"));
  return true;
}

std::optional<gp_Pnt> PlanPolylineTool::pointAt(const ToolEvent& e) {
  std::optional<gp_Pnt> anchor;
  std::optional<gp_Pln> plane;
  if (!points_.empty()) {
    anchor = points_.back();
    plane = gp_Pln(points_.front(), gp::DZ());  // one level
  }
  snap::SnapResult r = snapAt(e, anchor, plane);
  if (points_.size() >= 2 && !locked_) {
    const snap::ScreenPoint s = host_.viewport().project(points_.front());
    if (std::hypot(s.x - e.pos.x(), s.y - e.pos.y()) < 10.0) {
      r.kind = snap::SnapKind::Endpoint;
      r.point = points_.front();
      r.axis.reset();
      last_ = r;
      host_.viewport().showSnap(r, anchor);
    }
  }
  if (!r.valid()) return std::nullopt;
  gp_Pnt p = r.point;
  if (!points_.empty()) p.SetZ(points_.front().Z());
  const QString start = startText(), settings = settingsText();
  const bool told = points_.empty() && start.contains(settings);  // lane uxwalk1: the settings once in the line
  host_.setStatus(hintWith((points_.empty() ? start
                                   : QObject::tr("クリック：次の点　始点：閉じる　Enter・2 回：決める　Esc：1 点戻す")),
                           QStringLiteral("  [") + snapLabel(r.kind) + QStringLiteral("]  ") + (told ? QString() : settings) + lockSuffix()));
  return p;
}

void PlanPolylineTool::mouseMove(const ToolEvent& e) {
  current_ = pointAt(e);
  if (!points_.empty() && current_) {
    host_.setMeasurement(QObject::tr("長さ"), mm(points_.back().Distance(*current_)));
    if (points_.size() >= 2 && current_->Distance(points_.front()) < 1e-6) {
      host_.setStatus(QObject::tr("クリックで閉じて作成します"));
    } else if (current_->Distance(points_.back()) >= tolerance::kMinDimension && endsAt(*current_)) {
      host_.setStatus(QObject::tr("クリックで、この壁までの壁を作ります"));
    }
  }
  updatePreview();
}

void PlanPolylineTool::mousePress(const ToolEvent& e) {
  const auto p = pointAt(e);
  if (p) addPoint(*p);
}

bool PlanPolylineTool::mouseDoubleClick(const ToolEvent&) {
  finish(closesOnFinish());
  return true;
}

void PlanPolylineTool::addPoint(const gp_Pnt& p) {
  if (!points_.empty() && p.Distance(points_.back()) < tolerance::kMinDimension) return;
  if (points_.size() >= 3 && p.Distance(points_.front()) < 1e-6) {
    finish(true);
    return;
  }
  points_.push_back(p);
  if (points_.size() >= 2 && endsAt(p)) {
    finish(false);
    return;
  }
  resetLock();
  updatePreview();
}

void PlanPolylineTool::finish(bool closed) {
  if (points_.size() >= (closed ? 3u : 2u)) {
    const auto created = commit(points_, closed);
    if (!created) {
      host_.reportError(QString::fromStdString(created.error()));
    } else {
      host_.setStatus(finishedText(created.value()));
    }
  }
  points_.clear();
  current_.reset();
  resetLock();
  host_.viewport().clearPreview();
  host_.setMeasurement(QObject::tr("最初の点 X,Y"), QString());
}

void PlanPolylineTool::updatePreview() {
  std::vector<gp_Pnt> pts = points_;
  if (current_ && !pts.empty()) pts.push_back(*current_);
  const TopoDS_Shape preview = pts.size() >= 2 ? previewShape(pts) : TopoDS_Shape();
  if (preview.IsNull()) {
    host_.viewport().clearPreview();
  } else {
    host_.viewport().setPreview(preview, true);
  }
}

void PlanPolylineTool::applyMeasurement(const QString& text) {
  if (text.trimmed().isEmpty()) {  // Enter: done
    finish(closesOnFinish());
    return;
  }
  // Lane uxwalk1: 「X,Y」 is a point's place in the plan (the first point too, which had to be clicked where a grid or a
  // corner caught it): 5915,3185 of a stair between two grid lines, or a roof's corners one after the other.
  if (text.contains(QLatin1Char(',')) || text.contains(QStringLiteral("，"))) {
    QString typed = text;
    typed.remove(QLatin1Char('[')).remove(QLatin1Char(']')).replace(QStringLiteral("，"), QStringLiteral(","));
    const auto at = units::parseLengthSlots(typed.toStdString());
    if (!at || at->size() != 2 || !(*at)[0] || !(*at)[1]) {
      host_.reportError(QObject::tr("点の位置は X,Y の形で入力します（例 1820,0）: %1").arg(text));
      return;
    }
    const gp_Pln plane = host_.viewport().constructionPlane();
    if (!plane.Axis().Direction().IsParallel(gp::DZ(), 1e-9)) {
      host_.reportError(QObject::tr("点の位置を数字で決められるのは、平面を見ている時です。立面では点をクリックします"));
      return;
    }
    const gp_Pnt point(*(*at)[0], *(*at)[1], points_.empty() ? plane.Location().Z() : points_.front().Z());
    if (!points_.empty() && point.Distance(points_.back()) < tolerance::kMinDimension) {
      host_.reportError(QObject::tr("前の点と同じ位置です: %1").arg(text));
      return;
    }
    addPoint(point);
    current_ = points_.empty() ? std::nullopt : std::optional<gp_Pnt>(point);
    updatePreview();
    if (points_.empty()) return;  // back on the first point, or on a wall: made
    host_.setMeasurement(QObject::tr("長さ"), QString());
    host_.setStatus(QObject::tr("%1 点目を X %2, Y %3 に決めました。次の点をクリックするか、位置 X,Y（または方向を示して長さ）を入力します。Enter で確定")
                        .arg(points_.size())
                        .arg(mm(*(*at)[0]), mm(*(*at)[1])));
    return;
  }
  const auto length = parseOne(text);
  if (!length || std::abs(*length) < tolerance::kMinDimension) {
    host_.reportError(QObject::tr("長さを解釈できません: %1").arg(text));
    return;
  }
  if (points_.empty() || !current_ || current_->Distance(points_.back()) < 1e-9) {
    host_.reportError(QObject::tr("始点をクリックし（または位置を X,Y で入力し）、方向を示してから長さを入力します"));
    return;
  }
  const gp_Dir dir(gp_Vec(points_.back(), *current_));
  addPoint(points_.back().Translated(gp_Vec(dir) * *length));
  current_ = points_.empty() ? std::nullopt : std::optional<gp_Pnt>(points_.back());
  updatePreview();
}

// --- Walls ----------------------------------------------------------------------

QString WallTool::name() const { return QObject::tr("壁"); }
QCursor WallTool::cursor() const { return toolCursor(CursorKind::Wall); }

QString WallTool::settingsText() const {
  if (!settings_.type.empty()) {
    const auto type = construction::wallType(settings_.type, settings_.core);
    if (type) {
      return QObject::tr("%1（柱心から外 %2・内 %3、厚さ %4）/ %5 / 外側＝進む向きの%6")
          .arg(QString::fromStdString(type->name), mm(type->outside()), mm(type->inside()), mm(type->thickness()),
               heightText(), settings_.outsideRight ? QObject::tr("右") : QObject::tr("左"));
    }
  }
  const QString just = settings_.justification < 0   ? QObject::tr("線の左")
                       : settings_.justification > 0 ? QObject::tr("線の右")
                                                      : QObject::tr("中心");
  return QObject::tr("厚さ %1 / %2 / %3").arg(mm(settings_.thickness), heightText(), just);
}

std::pair<double, QString> WallTool::heightAt(double z) const {
  if (settings_.topToNextLevel) {
    // The next floor level (…FL) above, else the next level of any kind (軒, 最高高さ ...): a frame's own levels in
    // between (土台天端, 胴差天端 ...) are not where a storey's walls end.
    for (const bool floorsOnly : {true, false}) {
      const doc::FloorLevel* above = nullptr;
      for (const doc::FloorLevel& l : host_.modeler().levels())
        // (lane blankwalk1: 1FL just over the ground is not where a wall begun on the ground ends: it was 550 high)
        if (l.elevation > z + (floorsOnly ? 1000.0 : 100.0) && (!floorsOnly || doc::isFloorLevelName(l.name)) &&
            (!above || l.elevation < above->elevation))
          above = &l;
      if (above) return {above->elevation - z, QString::fromStdString(above->name)};
    }
  }
  return {settings_.height, QString()};
}

// Lane blankwalk1 (S7): taken in hand in the plan of the ground (the site was just drawn there): the plan of the lowest floor, said so.
void WallTool::activate() {
  const Viewport& view = host_.viewport();
  QString moved;
  if (view.planCut()) {
    const double z = view.workOffset();
    const doc::FloorLevel* first = nullptr;
    for (const doc::FloorLevel& l : host_.modeler().levels())
      if (doc::floorLevelStorey(l.name) > 0 && (!first || l.elevation < first->elevation)) first = &l;
    if (first && first->elevation > z + 1.0 && first->elevation < z + 1000.0) {
      host_.showFloorPlan(first->elevation, QString::fromStdString(first->name));
      moved = QObject::tr("%1 の平面にしました（地面から立てる壁は、平面を GL に戻して描きます）　").arg(QString::fromStdString(first->name));
    }
  }
  PlanPolylineTool::activate();
  if (!moved.isEmpty()) host_.setStatus(moved + startText());
}

double WallTool::planZ() const {
  if (!points_.empty()) return points_.front().Z();
  if (const auto floor = host_.viewport().planFloor()) return *floor;
  return host_.viewport().workOffset();  // the work plane's height (0 on the ground)
}

QString WallTool::heightText() const {
  // Where the plan is drawn now: its level (the foot), else the work plane's height.
  const auto [height, level] = heightAt(planZ());
  return level.isEmpty() ? QObject::tr("高さ %1").arg(mm(height))
                         : QObject::tr("上端 %1（高さ %2）").arg(level, mm(height));
}

// --- DoorSwingTool (docs/188) -------------------------------------------------------------

namespace {
// Lane housefix2: 内開き・外開き seen from the door's room, as the 建具表 (OpeningSwing.h).
QString fittingLabel(const doc::Document& document, const doc::ObjectId& host, const std::string& opening, const std::string& fitting) {
  const nlohmann::json f = nlohmann::json::parse(fitting, nullptr, false);
  if (!f.is_object()) return {};
  const std::string type = f.value("type", std::string());
  const QString way =
      (f.value("swing", std::string("in")) == "out") != doc::OpeningSwing(document).roomAtFace(host, opening) ? QObject::tr("外開き") : QObject::tr("内開き");
  if (type == "swing_single") return QObject::tr("片開き・%1").arg(way);
  if (type == "swing_double") return QObject::tr("両開き・%1").arg(way);
  if (type == "swing_unequal") return QObject::tr("親子開き・%1").arg(way);
  if (type == "folding") return QObject::tr("折れ戸・%1").arg(way);
  if (type == "sliding_single") return QObject::tr("片引き");
  if (type == "sliding_pocket") return QObject::tr("引込み戸");  // lane fittings1
  if (type == "sliding_triple") return QObject::tr("3枚引き戸");
  return {};
}
}  // namespace

QString DoorSwingTool::name() const { return QObject::tr("開き勝手"); }

QCursor DoorSwingTool::cursor() const { return QCursor(Qt::PointingHandCursor); }

void DoorSwingTool::activate() {
  hover_.reset();
  host_.viewport().setOpeningSymbolHidden({});
  host_.viewport().clearPreview();
  host_.setStatus(QObject::tr("クリック：開く側・吊元にしたい半分で、開き方を決める\n扉の横で、開く側・吊元にしたい半分にマウスを乗せると、その開き方を描きます"
                              "（扉の無い開口は、先にプロパティで扉の形式を選びます）"));
}

void DoorSwingTool::cancel() {
  hover_.reset();
  host_.viewport().setOpeningSymbolHidden({});
  host_.viewport().clearPreview();
}

std::optional<DoorSwingTool::Pick> DoorSwingTool::pickAt(const ToolEvent& e) const {
  static const std::set<std::string> choosable = {"swing_single", "swing_double", "swing_unequal", "folding", "sliding_single",
                                                  "sliding_pocket", "sliding_triple"};  // lane fittings1
  doc::Modeler& m = host_.modeler();
  const snap::Ray ray = host_.viewport().rayAt(e.pos);
  if (std::abs(ray.direction.Z()) < 1e-9) return std::nullopt;
  std::optional<Pick> best;
  double nearest = 1e300;
  for (const doc::Object& o : m.document().objects()) {
    const auto stored = o.attributes.find("opening_fittings");
    if (stored == o.attributes.end() || o.locked || !m.document().isVisible(o.id)) continue;
    const nlohmann::json fittings = nlohmann::json::parse(stored->second, nullptr, false);
    if (!fittings.is_object()) continue;
    const auto list = m.openings(o.id);
    if (!list) continue;
    for (const auto& op : *list) {
      if (!fittings.contains(op.id) || std::abs(op.normal.Z()) > 1e-6) continue;
      const nlohmann::json& fit = fittings.at(op.id);
      if (!fit.is_object() || !choosable.count(fit.value("type", std::string()))) continue;
      if (fit.value("slide", std::string()) == "both" || fit.value("fold", std::string()) == "both") continue;  // lane fittings1: no side to choose
      // Where the ray meets the plan through the opening (at most 1000 up).
      const double z = op.bottom + std::min(1000.0, op.height / 2);
      const double t = (z - ray.origin.Z()) / ray.direction.Z();
      const gp_Pnt p = ray.origin.Translated(gp_Vec(ray.direction) * t);
      const gp_Vec n(op.normal.X(), op.normal.Y(), 0), u = gp_Vec(0, 0, 1).Crossed(n);
      const gp_Vec to(gp_Pnt(op.center.X(), op.center.Y(), 0), gp_Pnt(p.X(), p.Y(), 0));
      const double along = to.Dot(u), across = to.Dot(n) + op.depth / 2;
      if (std::abs(along) > op.along / 2 + 100 || std::abs(across) > op.depth / 2 + 2000) continue;
      if (std::abs(across) >= nearest) continue;
      const auto chosen = draw::fittingTowards(fit.dump(), op.center, op.normal, op.depth, p);
      if (!chosen) continue;
      nearest = std::abs(across);
      best = Pick{o.id, op.index, op.id, *chosen};
    }
  }
  return best;
}

void DoorSwingTool::mouseMove(const ToolEvent& e) {
  hover_ = pickAt(e);
  Viewport& vp = host_.viewport();
  if (!hover_) {
    vp.setOpeningSymbolHidden({});
    vp.clearPreview();
    host_.setStatus(QObject::tr("扉の横（開く側）にマウスを乗せます"));
    return;
  }
  // docs/299: the door as it is now is left out while the way it would be is shown.
  vp.setOpeningSymbolHidden(hover_->opening);
  // The symbol as it would be.
  const std::set<std::string> only{hover_->host};
  const auto list = host_.modeler().openings(hover_->host);
  double z = 1000.0;
  if (list)
    for (const auto& op : *list)
      if (op.id == hover_->opening) z = op.bottom + std::min(1000.0, op.height / 2);
  draw::SymbolOptions options;
  options.z = z;
  options.only = &only;
  options.onlyOpening = hover_->opening;
  options.fittingOverride = hover_->fitting;
  BRep_Builder builder;
  TopoDS_Compound preview;
  builder.MakeCompound(preview);
  for (const TopoDS_Edge& edge : draw::openingSymbols(host_.modeler().document(), options)) builder.Add(preview, edge);
  vp.setPreview(preview);
  host_.setStatus(QObject::tr("%1：クリックで決めます").arg(fittingLabel(host_.modeler().document(), hover_->host, hover_->opening, hover_->fitting)));
}

void DoorSwingTool::mousePress(const ToolEvent& e) {
  hover_ = pickAt(e);
  if (!hover_) return;
  const Status s = host_.modeler().setOpeningFittings(hover_->host, {hover_->index}, hover_->fitting);
  host_.viewport().setOpeningSymbolHidden({});
  host_.viewport().clearPreview();
  host_.setStatus(s ? QObject::tr("%1 にしました（Ctrl+Z で戻せます）").arg(fittingLabel(host_.modeler().document(), hover_->host, hover_->opening, hover_->fitting))
                    : QObject::tr("開き勝手を変えられません: %1").arg(QString::fromStdString(s.message())));
}

QString WallTool::startText() const { return QObject::tr("クリック：壁の始点。ほかの壁か始点に当てると、そこで出来上がり（途中で終える時は 2 回クリックか Enter）\n寸法は ツール › 設定（壁・部材・床・開口）› 壁の設定 で変えます"); }

QString WallTool::finishedText(std::size_t created) const {
  if (madeInside_)
    return QObject::tr("室内なので、内壁（石膏ボード両面）で %1 枚作りました。外壁にする時は、壁を選んで上の一覧から仕様を選びます（Ctrl+Z で戻せます）").arg(created);
  return QObject::tr("壁を %1 枚作成しました（Ctrl+Z で戻せます）").arg(created);
}

namespace {
// docs/lanes/uiwin1.md: whether a line drawn lies inside the house: the outside walls standing at that height go round the middle of
// each of its segments (met an odd number of times whichever way one looks; an outline still open does not).
bool insideTheHouse(const doc::Document& document, const std::vector<gp_Pnt>& points) {
  std::vector<std::pair<gp_Pnt, gp_Pnt>> round;
  const double z = points.front().Z() + 100.0;
  for (const doc::Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind"), type = o.attributes.find("wall_type");
    if (kind == o.attributes.end() || kind->second != "wall" || type == o.attributes.end() || type->second.rfind("exterior", 0) != 0) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || box.CornerMin().Z() > z || box.CornerMax().Z() < z) continue;
    if (const auto line = doc::Modeler::wallReferenceLine(document, o)) round.push_back(*line);
  }
  if (round.size() < 3) return false;
  bool any = false;
  for (std::size_t i = 0; i + 1 < points.size(); ++i) {
    if (points[i].Distance(points[i + 1]) < 1.0) continue;
    const double x = (points[i].X() + points[i + 1].X()) / 2, y = (points[i].Y() + points[i + 1].Y()) / 2;
    for (const auto& [dx, dy] : {std::pair{1.0, 0.0137}, {-1.0, 0.0171}, {0.0193, 1.0}, {0.0149, -1.0}}) {
      int met = 0;
      for (const auto& [a, b] : round) {
        const double ex = b.X() - a.X(), ey = b.Y() - a.Y(), den = dx * ey - dy * ex;
        if (std::abs(den) < 1e-9) continue;
        const double ax = a.X() - x, ay = a.Y() - y;
        const double t = (ax * ey - ay * ex) / den, u = (ax * dy - ay * dx) / den;
        if (std::hypot(ex, ey) > 1.0 && t > -1.0 && t < 1.0 && u >= 0.0 && u <= 1.0) return false;  // on the outside wall itself
        if (t > 0.0 && u >= 0.0 && u < 1.0) ++met;
      }
      if (met % 2 == 0) return false;
    }
    any = true;
  }
  return any;
}
}  // namespace

// docs/lanes/uiwin4.md: on the line of a wall standing at that height: the wall drawn is done there (two clicks from wall to wall).
bool WallTool::endsAt(const gp_Pnt& p) const {
  const doc::Document& document = host_.modeler().document();
  for (const doc::Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall" || !document.isVisible(o.id)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || box.CornerMin().Z() > p.Z() + 100.0 || box.CornerMax().Z() < p.Z() + 100.0) continue;
    const auto line = doc::Modeler::wallReferenceLine(document, o);
    if (!line) continue;
    const gp_Pnt a(line->first.X(), line->first.Y(), 0), b(line->second.X(), line->second.Y(), 0), at(p.X(), p.Y(), 0);
    const gp_Vec along(a, b);
    if (along.Magnitude() < 1.0) continue;
    const double t = std::clamp(gp_Vec(a, at).Dot(along) / along.SquareMagnitude(), 0.0, 1.0);
    if (at.Distance(a.Translated(along * t)) <= 60.0) return true;  // within the width of its core
  }
  return false;
}

std::string WallTool::typeFor(const std::vector<gp_Pnt>& points, bool closed) const {
  if (closed || points.size() < 2 || settings_.type.rfind("exterior", 0) != 0) return settings_.type;
  return insideTheHouse(host_.modeler().document(), points) ? "interior_board" : settings_.type;
}

Result<std::size_t> WallTool::commit(const std::vector<gp_Pnt>& points, bool closed) {
  std::vector<gp_Pnt> pts = points;
  if (closed) pts.push_back(points.front());
  // docs/177: mitred corners from the start (the wall settings); the modeler's setting put back.
  doc::Modeler& modeler = host_.modeler();
  const bool was = modeler.mitreNewWalls();
  modeler.setMitreNewWalls(settings_.mitre);
  // Lane guifix4: up to the level just above (createWalls puts the top on the level it reaches).
  const double height = heightAt(pts.front().Z()).first;
  const std::string type = typeFor(points, closed);
  madeInside_ = type != settings_.type;
  auto walls = settings_.type.empty()
                   ? host_.modeler().createWalls(pts, settings_.thickness, height, settings_.justification)
                   : host_.modeler().createTypedWalls(pts, height, type, settings_.core,
                                                      settings_.outsideRight);
  modeler.setMitreNewWalls(was);
  if (!walls) return Result<std::size_t>::failure(walls.error());
  host_.setSelection(*walls);  // docs/lanes/uiwin3.md: what was made is in the panel at once, as a roof is
  return walls->size();
}

TopoDS_Shape WallTool::previewShape(const std::vector<gp_Pnt>& pts) const {
  // Each segment's band raised to the wall height (joints are worked out
  // on commit; this shows where the walls go).
  BRep_Builder builder;
  TopoDS_Compound preview;
  builder.MakeCompound(preview);
  double t = settings_.thickness;
  double o = settings_.justification < 0 ? 0.0 : settings_.justification > 0 ? -t : -t / 2;
  if (!settings_.type.empty()) {
    if (const auto type = construction::wallType(typeFor(pts, false), settings_.core)) {
      // While drawing: the outside to the left (or right) of the line; a closed outline is
      // turned outwards on commit.
      t = type->thickness();
      o = settings_.outsideRight ? -type->outside() : -type->inside();
    }
  }
  for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
    const gp_Vec along(pts[i], pts[i + 1]);
    if (along.Magnitude() < tolerance::kMinDimension) continue;
    geom::SketchPlane plane;
    plane.normal = gp::DZ();
    plane.xDir = gp_Dir(along);
    plane.origin = pts[i].Translated(gp_Vec(gp::DZ().Crossed(plane.xDir)) * o);
    auto band = geom::makeRectangleFace(plane, along.Magnitude(), t);
    if (!band) continue;
    builder.Add(preview, BRepPrimAPI_MakePrism(band.value(), gp_Vec(0, 0, heightAt(pts[i].Z()).first)).Shape());
  }
  return preview;
}

// --- Members --------------------------------------------------------------------

QString MemberTool::name() const { return QObject::tr("部材"); }
QCursor MemberTool::cursor() const { return toolCursor(CursorKind::Member); }

QString MemberTool::settingsText() const {
  static const char* across[] = {"右", "中", "左"};
  static const char* up[] = {"下端", "芯", "上端"};
  const QString role = settings_.role == "column" ? QObject::tr("柱")
                       : settings_.role == "beam" ? QObject::tr("梁")
                       : settings_.role == "brace" ? QObject::tr("筋かい")
                       : settings_.role == "sill" ? QObject::tr("土台")
                       : settings_.role.empty() ? QObject::tr("用途なし")
                                                : QString::fromStdString(settings_.role);
  QString anchor = QString::fromUtf8(up[settings_.anchor.up + 1]);
  if (settings_.anchor.across != 0) anchor += QStringLiteral("・") + QString::fromUtf8(across[settings_.anchor.across + 1]);
  return QObject::tr("%1 / 基準 %2 / 回転 %3° / %4")
      .arg(QString::fromStdString(geom::sectionName(settings_.section)), anchor, QString::number(settings_.roll), role);
}

MemberTool::Settings MemberTool::settingsFor(const std::string& entry) const {
  if (entry == entry_) return settings_;
  if (const auto it = entries_.find(entry); it != entries_.end()) return it->second;
  // First time: the entry's usual start, the rest as it is now.
  Settings s = settings_;
  if (entry == "steel") {
    if (const geom::CatalogSection* h = geom::findSection("H-400x200x8x13")) s.section = h->section;
    s.materialClass = "steel";
    s.role.clear();
    s.anchor = {0, 0};
  } else if (entry == "column") {
    s.role = "column";
    s.anchor = {0, 0};
  } else if (entry == "beam") {
    s.role = "beam";
    s.anchor = {0, 1};  // on its top edge
  } else if (entry == "sill") {
    // 土台: the timber guide's default sill section, drawn on its top edge (the 土台天端 level).
    const auto& patches = host_.modeler().document().settings().constructionOverrides;
    const auto it = patches.find("timber");
    try {
      s.section = construction::section("TIMBER-120x120", it == patches.end() ? "{}" : it->second);
    } catch (...) {
      s.section.kind = geom::Section::Kind::Rectangle;
      s.section.width = s.section.depth = 120;
    }
    s.role = "sill";
    s.materialClass = "timber";
    s.anchor = {0, 1};
    s.roll = 0;
  }
  return s;
}

void MemberTool::useEntry(const std::string& entry) {
  const Settings next = settingsFor(entry);
  entries_[entry_] = settings_;
  entry_ = entry;
  settings_ = next;
}

void MemberTool::activate() {
  resetTracking();
  start_.reset();
  current_.reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("長さ"), QString());
  host_.setStatus(QObject::tr("部材の始点をクリック（断面は部材パネルで切り替え）  ") + settingsText());
}

void MemberTool::cancel() {
  start_.reset();
  current_.reset();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

bool MemberTool::stepBack() {
  if (!start_) return false;
  cancel();
  host_.setStatus(QObject::tr("部材の始点をクリック  ") + settingsText());
  return true;
}

std::optional<gp_Pln> MemberTool::workingPlane() const {
  if (!start_) return std::nullopt;
  return gp_Pln(*start_, gp::DZ());
}

std::optional<gp_Pnt> MemberTool::pointAt(const ToolEvent& e) {
  std::optional<gp_Pnt> anchor = start_;
  std::optional<gp_Pln> plane;
  if (start_) plane = gp_Pln(*start_, gp::DZ());  // up and down: the blue axis or a point
  snap::SnapResult r = snapAt(e, anchor, plane);
  if (!r.valid()) return std::nullopt;
  const bool column = settings_.role == "column";
  host_.setStatus((start_ ? (column ? QObject::tr("Enter：高さ %1 の柱　数値：高さ　クリック：傾けた柱の頂部　Esc：戻る")
                                          .arg(mm(settings_.columnHeight))
                                    : QObject::tr("終点をクリック / 長さを入力 / Esc で始点からやり直し"))
                          : (column ? QObject::tr("柱の脚部をクリック") : QObject::tr("部材の始点をクリック"))) +
                  QStringLiteral("  [") + snapLabel(r.kind) + QStringLiteral("]  ") + settingsText() + lockSuffix());
  return r.point;
}

void MemberTool::updatePreview() {
  if (!start_ || !current_ || start_->Distance(*current_) < tolerance::kMinDimension) {
    host_.viewport().clearPreview();
    return;
  }
  const gp_Dir axis(gp_Vec(*start_, *current_));
  auto up = geom::memberUp(axis);
  auto shape = up ? geom::makeMember(*start_, *current_, *up, settings_.roll * M_PI / 180.0, settings_.section,
                                     settings_.anchor)
                  : Result<TopoDS_Shape>::failure(up.error());
  host_.viewport().setPreview(shape ? shape.value() : TopoDS_Shape());
}

void MemberTool::mouseMove(const ToolEvent& e) {
  current_ = pointAt(e);
  if (start_ && current_) host_.setMeasurement(QObject::tr("長さ"), mm(start_->Distance(*current_)));
  updatePreview();
}

void MemberTool::place(const gp_Pnt& end) {
  doc::Modeler::MemberSpec spec;
  spec.start = *start_;
  spec.end = end;
  spec.section = settings_.section;
  spec.anchor = settings_.anchor;
  spec.roll = settings_.roll * M_PI / 180.0;
  spec.role = settings_.role;
  spec.materialClass = settings_.materialClass;
  recent_.begin(host_.modeler());
  auto id = host_.modeler().createMember(spec);
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
    return;
  }
  lastCreated_ = *id;
  recent_.mark(host_.modeler());
  start_.reset();
  current_.reset();
  host_.viewport().clearPreview();
  host_.setStatus(QObject::tr("部材を作成しました（%1）　数値：長さを直す　クリック：次の始点")
                      .arg(settingsText()));
}

void MemberTool::mousePress(const ToolEvent& e) {
  const auto p = pointAt(e);
  if (!p) return;
  if (!start_) {
    start_ = *p;
    return;
  }
  if (p->Distance(*start_) < tolerance::kMinDimension) return;
  place(*p);
}

void MemberTool::applyMeasurement(const QString& text) {
  const bool column = settings_.role == "column";
  if (text.trimmed().isEmpty()) {
    // Enter after a column's foot: straight up, the settings' height.
    if (start_ && column) place(start_->Translated(gp_Vec(0, 0, settings_.columnHeight)));
    return;
  }
  const auto length = parseOne(text);
  if (!length || *length <= 0) {
    host_.reportError(QObject::tr("長さを解釈できません: %1").arg(text));
    return;
  }
  doc::Modeler& m = host_.modeler();
  if (!start_ && lastCreated_ && recent_.fresh(m)) {
    // Right after one was made: its length (in the same undo step).
    const doc::ObjectId id = *lastCreated_;
    doc::Modeler::MemberChange change;
    change.length = *length;
    const Status s = recent_.revise(m, [&] { return m.changeMember(id, change).status(); });
    if (!s) host_.reportError(QString::fromStdString(s.message()));
    else host_.setStatus(QObject::tr("部材の長さを %1 にしました").arg(mm(*length)));
    return;
  }
  if (start_ && column && !locked_) {
    // A column's typed height: straight up, wherever the mouse is.
    place(start_->Translated(gp_Vec(0, 0, *length)));
    return;
  }
  if (!start_ || !current_ || current_->Distance(*start_) < 1e-9) {
    host_.reportError(QObject::tr("始点をクリックし、方向を示してから長さを入力します"));
    return;
  }
  place(start_->Translated(gp_Vec(gp_Dir(gp_Vec(*start_, *current_))) * *length));
}

// --- Slabs ----------------------------------------------------------------------

QString SlabTool::name() const { return QObject::tr("床"); }
QCursor SlabTool::cursor() const { return toolCursor(CursorKind::Slab); }

QString SlabTool::settingsText() const {
  const QString text = QObject::tr("厚さ %1（天端がクリックした高さ）").arg(mm(thickness_));
  return typeName_.empty() ? text : QObject::tr("種類 %1・").arg(QString::fromStdString(typeName_)) + text;
}

namespace {
// Made and named in one undo step (docs/150): a registered name gives its values.
Result<std::size_t> madeAndNamed(doc::Modeler& m, const std::string& typeName,
                                 const std::function<Result<doc::ObjectId>()>& make) {
  if (typeName.empty()) {
    const auto id = make();
    if (!id) return Result<std::size_t>::failure(id.error());
    return std::size_t(1);
  }
  m.history().beginGroup("Draw Typed");
  const auto id = make();
  if (!id) {
    m.history().abortGroup();
    return Result<std::size_t>::failure(id.error());
  }
  if (const Status s = m.setTypeName({*id}, typeName); !s) {
    m.history().abortGroup();
    return Result<std::size_t>::failure(s.message());
  }
  m.history().endGroup();
  return std::size_t(1);
}
}  // namespace

QString SlabTool::startText() const {
  return QObject::tr("床の角をクリック（地面、または壁の上端で 2 階の床）");
}

QString SlabTool::finishedText(std::size_t) const {
  if (stairsOpened_ > 0)
    return QObject::tr("床を作成し、下の階段 %1 か所の上に開口をあけました（Ctrl+Z 1 回で両方戻ります。"
                       "ふさぐ時は階段を選んで属性の「ふさぐ」）")
        .arg(stairsOpened_);
  return QObject::tr("床を作成しました（Ctrl+Z で戻せます）");
}

Result<std::size_t> SlabTool::commit(const std::vector<gp_Pnt>& points, bool) {
  doc::Modeler& m = host_.modeler();
  stairsOpened_ = 0;
  // Lane guifix4 (hands-on 4-2): a floor drawn over a stair is opened for it in the same step, as the stair tool does
  // for a floor already there (open_floor_for_stair: only where a tread lacks the headroom under this slab).
  m.history().beginGroup("Slab");
  std::optional<doc::ObjectId> slab;
  const auto made = madeAndNamed(m, typeName_, [&] {
    auto id = m.createSlab(points, points.front().Z(), thickness_);
    if (id) slab = *id;
    return id;
  });
  if (!made || !slab) {
    m.history().abortGroup();
    return made ? Result<std::size_t>::failure("The slab could not be made") : made;
  }
  std::vector<doc::ObjectId> stairs;
  for (const doc::Object& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind != o.attributes.end() && kind->second == "stair" && !o.locked) stairs.push_back(o.id);
  }
  for (const doc::ObjectId& stair : stairs)
    if (const auto opened = m.openFloorForStair(stair, {*slab}); opened && !opened->empty()) ++stairsOpened_;
  m.history().endGroup();
  return made;
}

TopoDS_Shape SlabTool::previewShape(const std::vector<gp_Pnt>& pts) const {
  if (pts.size() == 2) {  // just the first side for now
    BRepBuilderAPI_MakeEdge edge(pts[0], pts[1]);
    return edge.IsDone() ? TopoDS_Shape(edge.Edge()) : TopoDS_Shape();
  }
  std::vector<gp_Pnt> below;
  for (const gp_Pnt& p : pts) below.emplace_back(p.X(), p.Y(), p.Z() - thickness_);
  auto face = geom::makePolygonFace(below);
  if (!face) return {};
  return BRepPrimAPI_MakePrism(face.value(), gp_Vec(0, 0, thickness_)).Shape();
}

// --- Openings -------------------------------------------------------------------

QString OpeningTool::name() const { return QObject::tr("開口"); }
QCursor OpeningTool::cursor() const { return toolCursor(CursorKind::Opening); }

QString OpeningTool::settingsText() const {
  QString kind;
  for (const auto& c : draw::fittingChoices())
    if (nlohmann::json::parse(c.fitting) == nlohmann::json::parse(settings_.fitting, nullptr, false))
      kind = QString::fromStdString(c.label);
  if (!settings_.sash.empty())  // docs/lanes/sash.md
    return QObject::tr("製品「%1」・幅 %2 × 高さ %3・腰 %4")
        .arg(QString::fromStdString(settings_.sashLabel), mm(settings_.width), mm(settings_.height), mm(settings_.sill));
  return QObject::tr("幅 %1 × 高さ %2・腰 %3").arg(mm(settings_.width), mm(settings_.height), mm(settings_.sill)) +
         (settings_.topUnder.empty() ? QString() : settings_.topUnder == "roof" ? QObject::tr("・上の辺は屋根なり") : QObject::tr("・上の辺は勾配天井なり")) +
         (kind.isEmpty() ? QString() : QStringLiteral("・") + kind);
}

void OpeningTool::activate() {
  narrowGridShownAt_ = -1;  // lane persona1b (F-15)
  host_.viewport().setPickMode(PickMode::Faces);
  host_.setMeasurement(QObject::tr("幅,高さ[,腰]"), QString());
  host_.setStatus(QObject::tr("クリック：壁に開口（%1）\n平面では壁、3D・立面では壁面をクリックします。大きさは「1600,1100,900」（幅,高さ,腰）のように入力で変えます")
                      .arg(settingsText()));
}

void OpeningTool::cancel() {
  QToolTip::hideText();  // lane handfix
  if (choosing_) {  // docs/189: kept as placed, with the way it was given
    choosing_.reset();
    host_.viewport().clearPreview();
    host_.setStatus(QObject::tr("最初の開き方のまま置きました。続けて次の壁をクリック"));
    return;
  }
  hover_.reset();
  host_.viewport().clearPreview();
  host_.viewport().setRoleShapes({});
}

std::optional<FacePick> OpeningTool::planFaceAt(const ToolEvent& e) {
  auto& vp = host_.viewport();
  const auto& document = host_.modeler().document();
  const auto ray = vp.rayAt(e.pos);
  if (std::abs(ray.direction.Z()) < 1e-9) return std::nullopt;
  const auto at = ray.origin.Translated(gp_Vec(ray.direction) *
      ((vp.workOffset() - ray.origin.Z()) / ray.direction.Z()));
  std::optional<FacePick> best;
  double bestDistance = 8.0;
  ambiguousPlan_ = false;
  for (const auto& o : document.objects()) {
    if (o.parent != host_.editingGroup() || o.kind() != doc::ObjectKind::Solid || !document.isVisible(o.id)) continue;
    bool locked = false;
    for (const doc::Object* ancestor = &o; ancestor;
         ancestor = ancestor->parent.empty() ? nullptr : document.find(ancestor->parent))
      if (ancestor->locked) { locked = true; break; }
    if (locked) continue;
    const auto reference = construction::wallReferenceLine(o, document);
    if (!reference) continue;
    const auto u = reference->Direction();
    const gp_Dir n = gp::DZ().Crossed(u);
    const auto world = document.worldShape(o);
    double u0 = 1e300, u1 = -1e300, n0 = 1e300, n1 = -1e300, z0 = 1e300, z1 = -1e300;
    for (TopExp_Explorer v(world, TopAbs_VERTEX); v.More(); v.Next()) {
      const auto p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
      const double a = gp_Vec(p.XYZ()).Dot(gp_Vec(u)), b = gp_Vec(p.XYZ()).Dot(gp_Vec(n));
      u0 = std::min(u0, a); u1 = std::max(u1, a);
      n0 = std::min(n0, b); n1 = std::max(n1, b);
      z0 = std::min(z0, p.Z()); z1 = std::max(z1, p.Z());
    }
    // A floor plan targets walls spanning the work plane, not an upper
    // storey merely drawn over it. The top boundary belongs to the next floor.
    if (vp.workOffset() < z0 - tolerance::kLinear || vp.workOffset() >= z1 - tolerance::kLinear) continue;
    const double along = gp_Vec(at.XYZ()).Dot(gp_Vec(u));
    const double across = gp_Vec(at.XYZ()).Dot(gp_Vec(n));
    gp_Pnt nearest = at.Translated(gp_Vec(u) * (std::clamp(along, u0, u1) - along) +
                                  gp_Vec(n) * (std::clamp(across, n0, n1) - across));
    const auto screen = vp.project(nearest);
    const double distance = std::hypot(screen.x - e.pos.x(), screen.y - e.pos.y());
    if (distance > 8.0 || distance > bestDistance + 1.0) continue;
    const gp_Dir normal = across < (n0 + n1) / 2 ? n.Reversed() : n;
    std::optional<FacePick> candidate;
    double outermost = -1e300;
    for (TopExp_Explorer f(world, TopAbs_FACE); f.More(); f.Next()) {
      const auto face = TopoDS::Face(f.Current());
      const auto ref = geom::FaceRef::fromFace(face);
      if (!ref || !ref->normal.IsEqual(normal, 1e-6)) continue;
      const double offset = gp_Vec(ref->centroid.XYZ()).Dot(gp_Vec(normal));
      if (offset > outermost) {
        outermost = offset;
        candidate = FacePick{o.id, face, at.Translated(gp_Vec(normal) *
            (offset - gp_Vec(at.XYZ()).Dot(gp_Vec(normal))))};
      }
    }
    if (!candidate) continue;
    if (best && std::abs(distance - bestDistance) <= 1.0) { ambiguousPlan_ = true; continue; }
    best = candidate;
    bestDistance = distance;
    ambiguousPlan_ = false;
  }
  return ambiguousPlan_ ? std::nullopt : best;
}

std::optional<OpeningTool::Target> OpeningTool::targetAt(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  ambiguousPlan_ = false;
  const auto pick = vp.lockedView() == Viewport::StandardView::Top ? planFaceAt(e) : vp.pickFace(e.pos);
  if (!pick) return std::nullopt;
  const auto ref = geom::FaceRef::fromFace(pick->face);
  if (!ref || std::abs(ref->normal.Z()) > 1e-6) return std::nullopt;
  // Openings go through walls: solids only (a flat face has no thickness).
  const doc::Object* owner = host_.modeler().document().find(pick->objectId);
  if (!owner || owner->kind() != doc::ObjectKind::Solid) return std::nullopt;
  Target t{pick->objectId, ref->normal, pick->point, {}};
  // Positions along the wall it snaps to: the face's middle, flush with
  // its ends, next to / in line with openings already in this wall, and
  // the middle of each gap between them.
  const gp_Vec u(gp::DZ().Crossed(t.normal));
  double u0 = 1e300, u1 = -1e300;
  // Use the complete outer side, like cutOpenings: door cuts may split
  // that plane into several faces, none of which alone spans the wall.
  BRep_Builder builder;
  TopoDS_Compound side;
  builder.MakeCompound(side);
  const double planeOffset = gp_Vec(ref->centroid.XYZ()).Dot(gp_Vec(ref->normal));
  for (TopExp_Explorer f(host_.modeler().document().worldShape(*owner), TopAbs_FACE); f.More(); f.Next()) {
    const auto face = TopoDS::Face(f.Current());
    const auto other = geom::FaceRef::fromFace(face);
    if (other && other->normal.IsEqual(ref->normal, 1e-6) &&
        std::abs(gp_Vec(other->centroid.XYZ()).Dot(gp_Vec(ref->normal)) - planeOffset) < tolerance::kLinear)
      builder.Add(side, face);
  }
  for (TopExp_Explorer v(side, TopAbs_VERTEX); v.More(); v.Next()) {
    const double d = gp_Vec(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).XYZ()).Dot(u);
    u0 = std::min(u0, d);
    u1 = std::max(u1, d);
  }
  const double w = settings_.width;
  struct Candidate {
    double centre;
    QString label;
  };
  std::vector<Candidate> candidates{{0.5 * (u0 + u1), QObject::tr("面の中央")},
                                    {u0 + w / 2, QObject::tr("壁の端に揃う")},
                                    {u1 - w / 2, QObject::tr("壁の端に揃う")}};
  std::vector<std::pair<double, double>> taken;  // existing openings along u
  const auto existing = host_.modeler().openings(t.host);
  if (existing) {
    for (const doc::Modeler::OpeningInfo& o : *existing) {
      if (std::abs(o.normal.Dot(t.normal)) < 1.0 - 1e-6) continue;  // another face
      const double c = gp_Vec(o.center.XYZ()).Dot(u);
      taken.emplace_back(c - o.along / 2, c + o.along / 2);
      candidates.push_back({c, QObject::tr("開口と中心が揃う")});
      candidates.push_back({c - o.along / 2 - w / 2, QObject::tr("開口に接する")});
      candidates.push_back({c + o.along / 2 + w / 2, QObject::tr("開口に接する")});
    }
  }
  std::sort(taken.begin(), taken.end());
  double from = u0;
  for (const auto& [a, b] : taken) {
    if (a > from + w) candidates.push_back({0.5 * (from + a), QObject::tr("間の中央")});
    from = std::max(from, b);
  }
  if (!taken.empty() && u1 > from + w) candidates.push_back({0.5 * (from + u1), QObject::tr("間の中央")});
  // Lane smallfix6: the clear bays of the frame (no column, no brace at the opening's height), their middle and their
  // ends flush with the members, are snapped to as well.
  double zBottom = 1e300;
  for (TopExp_Explorer v(side, TopAbs_VERTEX); v.More(); v.Next()) zBottom = std::min(zBottom, BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Z());
  const doc::OpeningFrameProbe& frame = frameProbe(t.host, t.normal, zBottom + settings_.sill, zBottom + settings_.sill + settings_.height);
  if (frame.anyMembers()) {
    // u here and the probe's u are the same direction (Z x normal) but may differ in origin: both are from the world origin.
    for (const auto& [a, b] : frame.check(0.5 * (u0 + u1), w, taken).bays) {
      // Lane gridframe: before the frame is made, the bays between the grid lines' columns-to-be.
      candidates.push_back({0.5 * (a + b), frame.foretold() ? QObject::tr("柱が立つ通り芯の間の中央") : QObject::tr("柱・筋かいの無い区画の中央")});
      candidates.push_back({a + w / 2, frame.foretold() ? QObject::tr("柱が立つ所に接する") : QObject::tr("柱・筋かいに接する")});
      candidates.push_back({b - w / 2, frame.foretold() ? QObject::tr("柱が立つ所に接する") : QObject::tr("柱・筋かいに接する")});
    }
  }
  // Lane persona1b (F-16): the grid lines crossing the wall: the opening centred on one, its end on one, or centred
  // between two that it fits between (a 1690 window between X2 and X4 of a 910 grid). The positions said in the plan's
  // dimensions are then whole (they were 609・611・604...). Put last: at a tie the marks above (the frame's bays) win.
  {
    const auto& lines = frame.gridLines();
    std::vector<Candidate> onGrid;
    for (std::size_t i = 0; i < lines.size(); ++i) {
      const auto& [s, name] = lines[i];
      const QString n = QString::fromStdString(name);
      onGrid.push_back({s, QObject::tr("中心が通り芯 %1").arg(n)});
      onGrid.push_back({s + w / 2, QObject::tr("端が通り芯 %1").arg(n)});
      onGrid.push_back({s - w / 2, QObject::tr("端が通り芯 %1").arg(n)});
      for (std::size_t j = i + 1; j < lines.size() && j <= i + 4; ++j)
        if (lines[j].first - s >= w - 1.0) {
          onGrid.push_back({0.5 * (s + lines[j].first),
                            QObject::tr("通り芯 %1–%2 の中央").arg(n, QString::fromStdString(lines[j].second))});
          break;  // the nearest pair it fits between
        }
    }
    for (const Candidate& c : onGrid)
      if (c.centre - w / 2 >= u0 - 1.0 && c.centre + w / 2 <= u1 + 1.0) candidates.push_back(c);
  }
  const double here = gp_Vec(t.at.XYZ()).Dot(u);
  const auto cursor = vp.project(t.at);
  double best = 12.0;  // pixels
  for (const Candidate& c : candidates) {
    const gp_Pnt p = t.at.Translated(u * (c.centre - here));
    const snap::ScreenPoint s = vp.project(p);
    const double d = std::hypot(s.x - cursor.x, s.y - cursor.y);
    if (d < best) {
      best = d;
      t.at = p;
      t.snap = c.label;
    }
  }
  // Clear distances to the wall's ends, for the status line.
  const double c = gp_Vec(t.at.XYZ()).Dot(u);
  t.fromStart = c - w / 2 - u0;
  t.toEnd = u1 - (c + w / 2);
  // Would it run into one already there? (Placing it would be refused.)
  double z0 = 1e300;
  for (TopExp_Explorer v(side, TopAbs_VERTEX); v.More(); v.Next()) {
    z0 = std::min(z0, BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Z());
  }
  const double b0 = z0 + settings_.sill, b1 = b0 + settings_.height;
  for (const doc::Modeler::OpeningInfo& o : existing ? *existing : std::vector<doc::Modeler::OpeningInfo>{}) {
    if (std::abs(o.normal.Dot(t.normal)) < 1.0 - 1e-6) continue;
    const double oc = gp_Vec(o.center.XYZ()).Dot(u);
    if (std::min(oc + o.along / 2, c + w / 2) - std::max(oc - o.along / 2, c - w / 2) > tolerance::kLinear &&
        std::min(o.bottom + o.height, b1) - std::max(o.bottom, b0) > tolerance::kLinear) {
      t.overlaps = true;
    }
  }
  if (frame.anyMembers()) {  // lane smallfix6: told before it is placed
    doc::Modeler::OpeningInfo placed;  // lane roughopen1: the room its frame asks for, before it is placed
    placed.normal = t.normal, placed.sill = settings_.sill, placed.width = placed.along = w, placed.height = settings_.height;
    const doc::Object* wall = host_.modeler().document().find(t.host);
    const doc::OpeningFrameCheck check = frame.check(c, w, taken, wall ? doc::roughOpening(host_.modeler().document(), *wall, placed) : doc::RoughOpening{});
    for (const auto& m : check.inOpening)
      if (m.kind != "grid_column") t.frameHits.push_back(m.id);  // lane gridframe: a forecast has no member to show
    t.frameNote = QString::fromStdString(check.text.empty() ? check.roomNote : check.text);
    t.narrowGridNote = QString::fromStdString(check.narrowGridNote);
  }
  return t;
}

const doc::OpeningFrameProbe& OpeningTool::frameProbe(const doc::ObjectId& host, const gp_Dir& normal, double bottom, double top) {
  const long long revision = host_.modeler().history().revision();
  if (!frame_ || frame_->host != host || !frame_->normal.IsEqual(normal, 1e-9) || std::abs(frame_->bottom - bottom) > 0.5 ||
      std::abs(frame_->top - top) > 0.5 || frame_->revision != revision) {
    frame_ = FrameProbe{host, normal, bottom, top, revision,
                        std::make_shared<doc::OpeningFrameProbe>(host_.modeler().document(), host, normal, bottom, top)};
  }
  return *frame_->probe;
}

void OpeningTool::mouseMove(const ToolEvent& e) {
  if (choosing_) {
    chooseWayInPlan(e, false);
    return;
  }
  hover_ = targetAt(e);
  Viewport& vp = host_.viewport();
  vp.setRoleShapes({});
  // Lane handfix (handson-pre §3 の 6): the frame's note by the cursor as well; at 175 % the status bar shows only its
  // first words (the bar's other widgets take the rest).
  if (hover_ && !hover_->overlaps && !hover_->frameNote.isEmpty())
    QToolTip::showText(vp.mapToGlobal(e.pos + QPoint(16, 16)), hover_->frameNote, &vp);
  else
    QToolTip::hideText();
  if (!hover_) {
    vp.clearPreview();
    host_.setStatus(ambiguousPlan_ ? QObject::tr("壁が重なっています。交点から離すか、3D・立面で壁面を選びます") :
        QObject::tr("平面では作業面の高さにある壁を選びます。任意形状の壁は3D・立面で壁面を選びます（%1）").arg(settingsText()));
    return;
  }
  if (hover_->overlaps) {
    vp.clearPreview();
    host_.setStatus(QObject::tr("ここでは既にある開口と重なります（%1）").arg(settingsText()));
    return;
  }
  // The opening's box through the host, as it would be cut.
  const doc::Object* o = host_.modeler().document().find(hover_->host);
  if (!o) return;
  const TopoDS_Shape world = host_.modeler().document().worldShape(*o);
  const gp_Dir u = gp::DZ().Crossed(hover_->normal);
  double z0 = 1e300, n0 = 1e300, n1 = -1e300;
  for (TopExp_Explorer v(world, TopAbs_VERTEX); v.More(); v.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
    const double d = gp_Vec(p.XYZ()).Dot(gp_Vec(hover_->normal));
    n0 = std::min(n0, d);
    z0 = std::min(z0, p.Z());
  }
  double z1 = -1e300;
  for (TopExp_Explorer v(world, TopAbs_VERTEX); v.More(); v.Next()) {
    z1 = std::max(z1, BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Z());
  }
  const double atN = gp_Vec(hover_->at.XYZ()).Dot(gp_Vec(hover_->normal));
  const auto kind = o->attributes.find("kind");
  if ((kind != o->attributes.end() && kind->second == "slab") || atN - n0 > z1 - z0 + tolerance::kLinear) {
    // The edge of a slab: the cut would tunnel through all of it (refused).
    vp.clearPreview();
    host_.setStatus(QObject::tr("床やブロックの側面には開口をあけられません（床の開口は上の面に矩形を描いてプッシュ/プルで抜きます）"));
    return;
  }
  geom::SketchPlane plane;
  plane.normal = hover_->normal;
  plane.xDir = u;
  gp_Pnt origin = hover_->at.Translated(gp_Vec(u) * (-settings_.width / 2));
  origin.SetZ(z0 + settings_.sill);
  plane.origin = origin;
  auto face = geom::makeRectangleFace(plane, settings_.width, settings_.height);
  const double depth = atN - n0;
  if (face && depth > tolerance::kMinDimension) {
    BRepPrimAPI_MakePrism prism(face.value(), gp_Vec(hover_->normal) * -depth);
    if (prism.IsDone()) vp.setPreview(prism.Shape(), true);
  } else if (face) {
    vp.setPreview(face.value(), true);
  }
  if (vp.lockedView() == Viewport::StandardView::Top && depth > tolerance::kMinDimension) {
    // A window's cut is below the wall top (and may be under a roof).
    // Show its footprint above the display, without moving canonical geometry.
    geom::SketchPlane plan;
    plan.normal = gp::DZ();
    plan.xDir = u;
    plan.origin = origin;
    plan.origin.SetZ(vp.workOffset());
    const auto footprint = geom::makeRectangleFace(plan, settings_.width, depth);
    if (footprint) vp.setRoleShapes({{*footprint, Quantity_Color(.18, .42, .92, Quantity_TOC_RGB)}});
  }
  // Lane handfix (handson-pre §3 の 6): with a note about the frame, the note first and the opening's settings left out
  // (they are on the toolbar), so the note fits the status bar at 175 %.
  QString status = (hover_->frameNote.isEmpty()
                        ? QObject::tr("クリックで開口をあける（%1）  端から %2 / %3").arg(settingsText(), mm(hover_->fromStart), mm(hover_->toEnd))
                        : QObject::tr("クリックであける  端から %1 / %2").arg(mm(hover_->fromStart), mm(hover_->toEnd))) +
                   (hover_->snap.isEmpty() ? QString() : QStringLiteral("  [") + hover_->snap + QStringLiteral("]"));
  if (hover_->frameHits.empty() && !hover_->frameNote.isEmpty()) {
    // Lane gridframe: before the frame is made, the grid's columns-to-be are said (nothing to show in red).
    status = QObject::tr("注意：%1  ").arg(hover_->frameNote) + status;
  }
  // Lane persona1b (F-15): a grid narrower than the opening: said once after the tool is picked, not as a warning.
  if (hover_->frameNote.isEmpty() && !hover_->narrowGridNote.isEmpty()) {
    const long long now = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now().time_since_epoch()).count();
    if (narrowGridShownAt_ < 0) narrowGridShownAt_ = now;
    if (now - narrowGridShownAt_ < 8000) status = hover_->narrowGridNote + QStringLiteral("  ") + status;
  }
  if (!hover_->frameHits.empty()) {
    // Lane smallfix6: the frame's columns / braces in the way, in red, and said before the click (placing is not refused).
    std::vector<std::pair<TopoDS_Shape, Quantity_Color>> red;
    for (const doc::ObjectId& id : hover_->frameHits)
      if (const doc::Object* m = host_.modeler().document().find(id))
        red.push_back({host_.modeler().document().worldShape(*m), Quantity_Color(.86, .12, .12, Quantity_TOC_RGB)});
    vp.setRoleShapes(red);
    status = QObject::tr("注意：%1  ").arg(hover_->frameNote) + status;
  }
  host_.setStatus(status);
}

bool OpeningTool::place(const Target& t, bool chooseWay) {
  // A registered type can be redefined or removed after picking it in the toolbar.
  auto fitting = nlohmann::json::parse(settings_.fitting, nullptr, false);
  if (fitting.is_object() && fitting.contains("type_name")) {
    const auto name = fitting.at("type_name").get<std::string>();
    const auto registered = host_.modeler().fittingTypes();
    const auto type = registered.find(name);
    if (type == registered.end()) {
      fitting.erase("type_name");
    } else {
      auto current = nlohmann::json::parse(type->second);
      if (current.at("type") == fitting.at("type")) {
        for (const char* hand : {"hinge", "swing", "slide", "fold"})
          if (fitting.contains(hand)) current[hand] = fitting.at(hand);
      }
      current["type_name"] = name;
      fitting = std::move(current);
    }
    settings_.fitting = fitting.dump();
  }
  auto r = host_.modeler().placeOpeningAt(t.host, t.normal, t.at, settings_.width, settings_.height, settings_.sill,
                                          settings_.fitting);
  if (!r) {
    host_.reportError(QString::fromStdString(r.error()));
    return false;
  }
  host_.viewport().clearPreview();
  host_.viewport().setRoleShapes({});
  last_ = t;
  recent_.mark(host_.modeler());
  // docs/lanes/sash.md: the product chosen for placing goes on the new opening in the same undo step.
  std::string said;  // the way it opens, when the person should know (docs/lanes/sash.md (3))
  if (const auto choice = settings_.sash.empty() ? std::nullopt : doc::sashChoiceFromJson(settings_.sash)) {
    doc::Modeler& m = host_.modeler();
    if (const auto list = m.openings(*r); list && !list->empty()) {
      const std::size_t index = list->back().index;
      if (const Status s = recent_.revise(m, [&] { return doc::applySash(m, *r, index, *choice, &said); }); !s) {
        host_.reportError(QObject::tr("製品を入れられませんでした（開口はあきました）：%1").arg(QString::fromStdString(s.message())));
        return true;
      }
    }
  }
  if (!settings_.topUnder.empty() && settings_.sash.empty()) {  // lane slopewin1: along the roof / the ceiling, the same undo step
    doc::Modeler& m = host_.modeler();
    if (const auto list = m.openings(*r); list && !list->empty()) {
      const std::size_t index = list->back().index;
      const auto to = doc::openingTopUnder(m.document(), *r, index, settings_.topUnder, std::nullopt);
      Status s = to ? Status::success() : Status::failure(to.error());
      if (to && std::abs(to->first - to->second) > 0.05) s = recent_.revise(m, [&] { return m.setOpeningTop(*r, {index}, to->first, to->second); });
      if (!s) {
        host_.reportError(QObject::tr("上の辺を傾けられませんでした（開口は四角であきました）：%1").arg(QString::fromStdString(s.message())));
        return true;
      }
    }
  }
  QString status = QObject::tr("開口をあけました（%1）。続けて入力するとこの開口の大きさを変更").arg(settingsText());
  if (!said.empty()) status += QStringLiteral("。") + QString::fromStdString(said);
  if (!t.frameNote.isEmpty()) {  // lane smallfix6
    QString note = t.frameNote;
    while (note.endsWith(QStringLiteral("。"))) note.chop(1);
    status += QObject::tr("。注意：%1").arg(note);
  }
  host_.setSelection({*r});  // docs/lanes/uiwin3.md: its wall, with the opening's size, is in the panel at once
  choosing_.reset();
  if (chooseWay && fitting.is_object() && !draw::fittingWays(fitting.value("type", std::string())).empty() &&
      fitting.value("type", std::string()) != "shutter" && fitting.value("slide", std::string()) != "both" &&  // lane fittings1: no side to choose
      fitting.value("fold", std::string()) != "both") {
    // placeOpeningAt appends the new opening to the host's ordered openings.
    if (const auto list = host_.modeler().openings(*r); list && !list->empty()) {
      choosing_ = std::make_pair(*r, list->back().id);
      if (host_.viewport().lockedView() == Viewport::StandardView::Top) {
        host_.setStatus(QObject::tr("開口をあけました。開く側の半分をクリック（Esc でこのまま）\nマウスを、開く側・吊元にしたい半分へ動かすと、その開き方を描きます"));
        return true;
      }
    }
  }
  // docs/118: another wall ending in the hole is said (the opening stays).
  QStringList meeting;
  for (const auto& [index, wall] : host_.modeler().wallsMeetingOpenings(t.host)) meeting << QString::fromStdString(wall);
  meeting.removeDuplicates();
  if (!meeting.isEmpty())
    status += QObject::tr("。注意：%1 の端が、この壁の開口の所に当たっています（壁の端が穴の中に来ます）").arg(meeting.join(QStringLiteral("、")));
  host_.setStatus(status);
  return true;
}

// In plan, the mouse indicates the side and hinge as in the standalone Door Swing tool.
void OpeningTool::chooseWayInPlan(const ToolEvent& e, bool keep) {
  doc::Modeler& m = host_.modeler();
  const auto list = m.openings(choosing_->first);
  const doc::Modeler::OpeningInfo* op = nullptr;
  if (list)
    for (const auto& o : *list)
      if (o.id == choosing_->second) op = &o;
  if (!op) {
    cancel();
    return;
  }
  const snap::Ray ray = host_.viewport().rayAt(e.pos);
  if (std::abs(ray.direction.Z()) < 1e-9) return;
  const double z = op->bottom + std::min(1000.0, op->height / 2);
  const gp_Pnt p = ray.origin.Translated(gp_Vec(ray.direction) * ((z - ray.origin.Z()) / ray.direction.Z()));
  const auto way = draw::fittingTowards(settings_.fitting, op->center, op->normal, op->depth, p);
  if (!way) return;
  if (keep) {
    finishWay(*way);
    return;
  }
  const std::set<std::string> only{choosing_->first};
  draw::SymbolOptions options;
  options.z = z;
  options.only = &only;
  options.onlyOpening = op->id;
  options.fittingOverride = *way;
  BRep_Builder builder;
  TopoDS_Compound preview;
  builder.MakeCompound(preview);
  for (const TopoDS_Edge& edge : draw::openingSymbols(m.document(), options)) builder.Add(preview, edge);
  host_.viewport().setPreview(preview);
  host_.setStatus(QObject::tr("この開き方でよければクリック（Esc で最初の開き方のまま）"));
}

void OpeningTool::showWayMenu(const QPoint& pos) {
  const auto normalized = draw::normalizeFitting(settings_.fitting);
  if (!normalized) {
    cancel();
    return;
  }
  const auto current = nlohmann::json::parse(*normalized);
  QMenu menu;
  menu.setObjectName(QStringLiteral("openingWayMenu"));
  menu.addSection(QObject::tr("開き方（内・外は、戸を使う室から見て）"));
  const bool atFace = doc::OpeningSwing(host_.modeler().document()).roomAtFace(choosing_->first, choosing_->second);  // lane housefix2
  for (const auto& way : draw::fittingWays(current.at("type").get<std::string>())) {
    auto candidate = current;
    candidate.update(nlohmann::json::parse(way.fitting));
    QAction* action = menu.addAction(QString::fromStdString(doc::swingWords(way.label, atFace)));
    action->setData(QString::fromStdString(candidate.dump()));
    action->setCheckable(true);
    action->setChecked(candidate == current);
  }
  host_.setStatus(QObject::tr("開き方を選びます。吊元は扉が開く側から見た左右です（Esc でこのまま）"));
  const QPointer<Viewport> viewport(&host_.viewport());
  const QAction* selected = menu.exec(viewport->mapToGlobal(pos + QPoint(12, 8)));
  if (!viewport || !choosing_) return;
  if (selected) finishWay(selected->data().toString().toStdString());
  else cancel();
}

void OpeningTool::finishWay(const std::string& fitting) {
  const auto [host, id] = *choosing_;
  choosing_.reset();
  host_.viewport().clearPreview();
  doc::Modeler& modeler = host_.modeler();
  if (!recent_.fresh(modeler)) return;
  const auto openings = modeler.openings(host);
  if (!openings) return;
  const auto opening = std::find_if(openings->begin(), openings->end(), [&](const auto& op) { return op.id == id; });
  if (opening == openings->end()) return;
  if (const auto previous = draw::normalizeFitting(settings_.fitting); !previous || *previous != fitting) {
    // Only the fitting changes. Amend the placement so one undo removes the whole opening. A product's opening keeps its
    // type (named after the product, docs/lanes/sash.md).
    std::string kept = fitting;
    if (!settings_.sash.empty())
      if (auto j = nlohmann::json::parse(fitting, nullptr, false); j.is_object()) {
        j["type_name"] = settings_.sashLabel;
        kept = j.dump();
      }
    const Status status = recent_.revise(modeler, [&] { return modeler.setOpeningFittings(host, {opening->index}, kept); });
    if (!status) {
      host_.reportError(QString::fromStdString(status.message()));
      return;
    }
  }
  settings_.fitting = fitting;
  host_.setStatus(QObject::tr("開口と建具を入れました（Ctrl+Z で戻せます）。続けて次の壁をクリック"));
}

void OpeningTool::mousePress(const ToolEvent& e) {
  if (choosing_ && host_.viewport().lockedView() == Viewport::StandardView::Top) {
    chooseWayInPlan(e, true);
    return;
  }
  if (choosing_) cancel();
  const auto t = targetAt(e);
  if (!t) {
    host_.setStatus(ambiguousPlan_ ? QObject::tr("壁が重なっています。交点から離すか、3D・立面で壁面を選びます") :
        QObject::tr("平面の壁、または3D・立面の壁面をクリックします"));
    return;
  }
  if (place(*t, true) && choosing_ && host_.viewport().lockedView() != Viewport::StandardView::Top)
    showWayMenu(e.pos);
}

void OpeningTool::applyMeasurement(const QString& text) {
  const auto values = units::parseLengthList(text.toStdString());
  if (!values || values->size() < 2 || values->size() > 3 || (*values)[0] <= 0 || (*values)[1] <= 0 ||
      (values->size() == 3 && (*values)[2] < 0)) {
    host_.reportError(QObject::tr("「幅,高さ」か「幅,高さ,腰」で入力します: %1").arg(text));
    return;
  }
  const Settings previous = settings_;
  // docs/lanes/sash.md: a typed size is not the product's any more: the product is let go (said).
  const bool droppedSash = !settings_.sash.empty();
  settings_.sash.clear();
  settings_.sashLabel.clear();
  settings_.width = (*values)[0];
  settings_.height = (*values)[1];
  if (values->size() == 3) settings_.sill = (*values)[2];
  // Right after placing one: redo it at the new size (undo brings the
  // host back under its old id).
  doc::Modeler& m = host_.modeler();
  if (last_ && recent_.fresh(m)) {
    const Target again = *last_;
    const bool chooseWay = choosing_.has_value();
    const Status s = recent_.replace(m, [&] { return place(again, chooseWay) ? Status::success() : Status::failure(""); });
    if (!s) {
      settings_ = previous;
      last_ = again;
    }
    return;
  }
  host_.setStatus(QObject::tr("開口の大きさ: %1").arg(settingsText()) +
                 (droppedSash ? QObject::tr("（大きさを打ったので製品は外しました。製品はツールバーの「サッシ製品」から）") : QString()));
}

// --- Curve ----------------------------------------------------------------------

QString CurveTool::name() const { return QObject::tr("曲線"); }
QCursor CurveTool::cursor() const { return toolCursor(CursorKind::Curve); }

void CurveTool::activate() {
  resetTracking();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QString(), QString());
  host_.setStatus(QObject::tr("クリック：曲線が通る点　始点：閉じる　Enter・2 回：決める"));
}

void CurveTool::cancel() {
  points_.clear();
  current_.reset();
  drawPlane_.reset();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

bool CurveTool::stepBack() {
  if (points_.empty()) return false;
  points_.pop_back();
  if(points_.empty())drawPlane_.reset();
  resetLock();
  updatePreview();
  host_.setStatus(QObject::tr("最後の点を取り消しました"));
  return true;
}

void CurveTool::mouseMove(const ToolEvent& e) {
  std::optional<gp_Pnt> anchor;
  if (!points_.empty()) anchor = points_.back();
  const snap::SnapResult r =
      snapAt(e, anchor, drawPlane_);
  if (r.valid()) current_ = r.point;
  updatePreview();
}

void CurveTool::mousePress(const ToolEvent& e) {
  mouseMove(e);
  if (!current_) return;
  if (points_.size() >= 3) {
    const snap::ScreenPoint s = host_.viewport().project(points_.front());
    if (std::hypot(s.x - e.pos.x(), s.y - e.pos.y()) < 10.0) {
      finish(true);
      return;
    }
  }
  if (!points_.empty() && current_->Distance(points_.back()) < tolerance::kMinDimension) return;
  if(points_.empty())drawPlane_=planeForStart(host_.viewport(),e.pos,last_).plane();
  points_.push_back(*current_);
  updatePreview();
}

bool CurveTool::mouseDoubleClick(const ToolEvent&) {
  finish(false);
  return true;
}

bool CurveTool::keyPress(QKeyEvent* event) {
  // Enter finishes the curve even when the measurement box is empty.
  if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && !points_.empty()) {
    finish(false);
    return true;
  }
  return DrawingTool::keyPress(event);
}

void CurveTool::applyMeasurement(const QString&) { finish(false); }

void CurveTool::finish(bool closed) {
  if (points_.size() >= 2) {
    if (closed) {
      auto id = host_.modeler().createCurve(points_, true);
      if (!id) host_.reportError(QString::fromStdString(id.error()));
    } else {
      // Closing a mixed outline must not depend on which tool drew its last edge.
      createCurveAndFace(host_, [&] { return host_.modeler().createCurve(points_, false); }, "Curve");
    }
  }
  cancel();
  activate();
}

void CurveTool::updatePreview() {
  std::vector<gp_Pnt> pts = points_;
  if (current_ && (pts.empty() || current_->Distance(pts.back()) > tolerance::kMinDimension)) {
    pts.push_back(*current_);
  }
  if (pts.size() < 2) {
    host_.viewport().clearPreview();
    return;
  }
  auto curve = geom::makeInterpolatedCurve(pts, false);
  host_.viewport().setPreview(curve ? TopoDS_Shape(curve.value()) : TopoDS_Shape());
}

// --- Dimension --------------------------------------------------------------------

QString DimensionTool::name() const { return QObject::tr("寸法"); }
QCursor DimensionTool::cursor() const { return toolCursor(CursorKind::Dimension); }

void DimensionTool::activate() {
  resetTracking();
  reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("寸法"), QString());
  host_.setStatus(QObject::tr("測る始点をクリック（直後に文字を入力すると寸法の文字を置き換え）"));
}

void DimensionTool::reset() {
  stage_ = Stage::Start;
  offset_ = gp_Vec();
  resetLock();
  host_.viewport().clearPreview();
}

void DimensionTool::cancel() {
  reset();
  host_.viewport().hideSnap();
}

// Horizontal segments are dimensioned in their horizontal plane (plans);
// others in the plane through the segment that faces the camera most.
gp_Pln DimensionTool::offsetPlane() const {
  const gp_Vec chord(start_, end_);
  if (std::abs(chord.Normalized().Z()) < 1e-6) return gp_Pln(start_, gp::DZ());
  gp_Vec normal = chord.Crossed(gp_Vec(host_.viewport().viewDirection()).Crossed(chord));
  if (normal.Magnitude() < 1e-9) normal = chord.Crossed(gp_Vec(1, 0, 0));
  return gp_Pln(start_, gp_Dir(normal));
}

void DimensionTool::mouseMove(const ToolEvent& e) {
  lastEvent_ = e;
  switch (stage_) {
    case Stage::Start: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      host_.setStatus(QObject::tr("測る始点をクリック  [%1]").arg(snapLabel(r.kind)));
      return;
    }
    case Stage::End: {
      const snap::SnapResult r = snapAt(e, start_, std::nullopt);
      if (!r.valid()) return;
      end_ = r.point;
      host_.setMeasurement(QObject::tr("長さ"), mm(start_.Distance(end_)));
      host_.viewport().setPreview(start_.Distance(end_) > tolerance::kMinDimension
                                      ? TopoDS_Shape(BRepBuilderAPI_MakeEdge(start_, end_).Edge())
                                      : TopoDS_Shape());
      host_.setStatus(QObject::tr("終点をクリック  [%1]").arg(snapLabel(r.kind)));
      return;
    }
    case Stage::Offset: {
      const snap::SnapResult r = snapAt(e, std::nullopt, offsetPlane());
      if (!r.valid()) return;
      const gp_Dir dir(gp_Vec(start_, end_));
      gp_Vec v(start_, r.point);
      offset_ = v - gp_Vec(dir) * v.Dot(gp_Vec(dir));
      host_.setMeasurement(QObject::tr("離れ"), mm(offset_.Magnitude()));
      auto shape = geom::makeDimensionShape(start_, end_, offset_);
      host_.viewport().setPreview(shape ? shape.value() : TopoDS_Shape());
      host_.setStatus(QObject::tr("寸法線の位置をクリック、または離れを入力"));
      return;
    }
  }
}

void DimensionTool::mousePress(const ToolEvent& e) {
  switch (stage_) {
    case Stage::Start: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      if (!r.valid()) return;
      start_ = r.point;
      stage_ = Stage::End;
      lastCreated_.reset();
      return;
    }
    case Stage::End:
      mouseMove(e);
      if (start_.Distance(end_) < tolerance::kMinDimension) return;
      stage_ = Stage::Offset;
      resetLock();
      return;
    case Stage::Offset:
      mouseMove(e);
      commit();
      return;
  }
}

bool DimensionTool::stepBack() {
  if (stage_ != Stage::Offset) return false;
  stage_ = Stage::End;
  offset_ = gp_Vec();
  if (lastEvent_) mouseMove(*lastEvent_);
  return true;
}

void DimensionTool::commit() {
  auto id = host_.modeler().createDimension(start_, end_, offset_);
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
  } else {
    lastCreated_ = id.value();
    recent_.mark(host_.modeler());
  }
  reset();
  host_.setStatus(QObject::tr("測る始点をクリック（直後に文字を入力すると寸法の文字を置き換え）"));
}

void DimensionTool::applyMeasurement(const QString& text) {
  if (stage_ == Stage::Offset) {
    const auto value = units::parseLength(text.toStdString());
    if (!value || *value < 0) {
      host_.reportError(QObject::tr("長さを解釈できません: %1").arg(text));
      return;
    }
    if (offset_.Magnitude() < tolerance::kMinDimension) {
      host_.reportError(QObject::tr("マウスで寸法線を出す側を示してから入力します"));
      return;
    }
    offset_ = offset_.Normalized() * *value;
    commit();
    return;
  }
  if (stage_ == Stage::Start && lastCreated_ && recent_.fresh(host_.modeler())) {
    // "-" puts the measured value back.
    const std::string replacement = text == QStringLiteral("-") ? std::string() : text.toStdString();
    const Status s = recent_.revise(host_.modeler(), [&] { return host_.modeler().setAnnotationText(*lastCreated_, replacement); });
    if (!s) host_.reportError(QString::fromStdString(s.message()));
    return;
  }
  host_.reportError(QObject::tr("寸法を描いてから入力します"));
}

// --- Text -----------------------------------------------------------------------------

QString TextTool::name() const { return QObject::tr("テキスト"); }
QCursor TextTool::cursor() const { return toolCursor(CursorKind::Text); }

void TextTool::activate() {
  resetTracking();
  reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("テキスト"), QString());
  host_.setStatus(QObject::tr("指し示す点か面をクリック（面なら面積が入ります）"));
}

void TextTool::reset() {
  hasTarget_ = false;
  plane_.reset();
  resetLock();
  host_.viewport().clearPreview();
}

void TextTool::cancel() {
  reset();
  host_.viewport().hideSnap();
}

void TextTool::mouseMove(const ToolEvent& e) {
  lastEvent_ = e;
  if (!hasTarget_) {
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    host_.setStatus(QObject::tr("指し示す点か面をクリック  [%1]").arg(snapLabel(r.kind)));
    return;
  }
  const snap::SnapResult r = snapAt(e, std::nullopt, plane_);
  if (!r.valid()) return;
  const bool leader = (e.pos - targetPos_).manhattanLength() > 4;
  host_.viewport().setPreview(leader && r.point.Distance(target_) > tolerance::kMinDimension
                                  ? TopoDS_Shape(BRepBuilderAPI_MakeEdge(target_, r.point).Edge())
                                  : TopoDS_Shape());
  host_.setStatus(QObject::tr("文字の位置をクリック（同じ場所なら引き出し線なし）"));
}

void TextTool::mousePress(const ToolEvent& e) {
  if (!hasTarget_) {
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    if (!r.valid()) return;
    target_ = r.point;
    targetPos_ = e.pos;
    defaultText_ = QObject::tr("テキスト");
    // A face: its area is the useful default (room labels).
    if (r.kind == snap::SnapKind::OnFace && !r.face.IsNull()) {
      defaultText_ = QStringLiteral("%1 m²").arg(geom::area(r.face) / 1e6, 0, 'f', 2);
    }
    // The text stays in the plane through the target facing the camera.
    plane_ = gp_Pln(target_, -host_.viewport().viewDirection());
    hasTarget_ = true;
    lastCreated_.reset();
    return;
  }
  const snap::SnapResult r = snapAt(e, std::nullopt, plane_);
  const bool leader = r.valid() && (e.pos - targetPos_).manhattanLength() > 4;
  const gp_Pnt position = leader ? r.point : target_;
  auto id = host_.modeler().createText(position, leader ? std::optional<gp_Pnt>(target_) : std::nullopt,
                                       defaultText_.toStdString());
  reset();
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
    return;
  }
  lastCreated_ = id.value();
  recent_.mark(host_.modeler());
  host_.setStatus(QObject::tr("文字を入力して Enter で置き換え（次の注記はクリック）"));
  host_.beginTextEntry(QObject::tr("テキスト"), defaultText_);
}

void TextTool::applyMeasurement(const QString& text) {
  if (!lastCreated_ || !recent_.fresh(host_.modeler())) {
    host_.reportError(QObject::tr("先に注記を置きます"));
    return;
  }
  const Status s = recent_.revise(host_.modeler(), [&] { return host_.modeler().setAnnotationText(*lastCreated_, text.toStdString()); });
  if (!s) host_.reportError(QString::fromStdString(s.message()));
}

// --- Roof ---------------------------------------------------------------------------

QString StairTool::name() const { return QObject::tr("階段"); }
QCursor StairTool::cursor() const { return toolCursor(CursorKind::Slab); }

QString StairTool::turnText(int turn) {
  return turn <= 1 ? QObject::tr("踊り場") : QObject::tr("%1 段回り（%2°）").arg(turn).arg(90.0 / turn, 0, 'g', 3);
}

QString StairTool::settingsText() const {
  if (settings_.spiral)
    return QObject::tr("らせん・幅 %1・回る角度 %2°・段数 %3・%4")
        .arg(mm(settings_.width))
        .arg(settings_.sweep, 0, 'g', 4)
        .arg(settings_.risers > 0 ? QString::number(settings_.risers) : QObject::tr("自動（蹴上 %1 以下）").arg(mm(settings_.riserLimit)))
        .arg(settings_.style == "boards" ? QObject::tr("踏板だけ") : QObject::tr("段々の塊"));
  return QObject::tr("幅 %1・曲がり角 %2・段数 %3・%4")
      .arg(mm(settings_.width), turnText(settings_.turn),
           settings_.risers > 0 ? QString::number(settings_.risers) : QObject::tr("自動（蹴上 %1 以下）").arg(mm(settings_.riserLimit)),
           settings_.style == "boards" ? QObject::tr("踏板だけ") : QObject::tr("段々の塊"));
}

QString StairTool::summary(const doc::StairInfo& info) {
  QString text = QObject::tr("蹴上 %1 × %2 段").arg(info.riser, 0, 'f', 1).arg(info.risers);
  if (info.goingMin > 0)
    text += std::abs(info.goingMax - info.goingMin) < 0.05
                ? QObject::tr("・踏面 %1").arg(info.goingMin, 0, 'f', 1)
                : QObject::tr("・踏面 %1〜%2").arg(info.goingMin, 0, 'f', 1).arg(info.goingMax, 0, 'f', 1);
  if (info.winders > 0 && info.winderGoing > 0)
    text += QObject::tr("・回り段の踏面 %1（狭い端から 300 の位置）").arg(info.winderGoing, 0, 'f', 1);
  return text;
}

QString StairTool::startText() const {
  if (settings_.spiral)
    return QObject::tr("らせん階段：中心→上がり始めをクリックして Enter: %1\n上がり始めは歩く線の上で。中心からの距離が、歩く線の半径になります")
        .arg(settingsText());
  return QObject::tr("歩く線を、上がり始めから順にクリック　Enter：決める: %1\n点の数：まっすぐは 2 点、L 形は 3 点、折り返しは 4 点（上がり始め → 曲がり角 → 曲がり角 → 上の階の床の端）\n歩く線は階段の幅の真ん中。上がり始めから上の階の床の端まで順に。曲がり角は直角です")
      .arg(settingsText());
}

QString StairTool::finishedText(std::size_t) const { return done_; }

geom::StairSpec StairTool::spec(const std::vector<gp_Pnt>& points) const {
  geom::StairSpec s;
  s.path = points;
  if (settings_.spiral) {
    // docs/143: the centre and the foot (more points clicked: the first two).
    s.shape = "spiral";
    s.sweep = settings_.sweep;
    if (s.path.size() > 2) s.path.resize(2);
  }
  s.base = points.empty() ? 0.0 : points.front().Z();
  s.rise = settings_.rise;
  if (!(s.rise > 0)) {
    // Up to the next level above; none: an ordinary storey.
    s.rise = 2800.0;
    double next = 0.0;
    bool found = false;
    for (const doc::FloorLevel& l : host_.modeler().levels())
      if (l.elevation > s.base + 1.0 && (!found || l.elevation < next)) next = l.elevation, found = true;
    if (found) s.rise = next - s.base;
  }
  s.width = settings_.width;
  s.risers = settings_.risers;
  s.riserLimit = settings_.riserLimit;
  s.turns = {settings_.turn};
  s.style = settings_.style;
  s.thickness = settings_.thickness;
  return s;
}

Result<std::size_t> StairTool::commit(const std::vector<gp_Pnt>& points, bool) {
  doc::Modeler& m = host_.modeler();
  m.history().beginGroup("Stair");
  const auto stair = m.createStair(spec(points));
  if (!stair) {
    m.history().abortGroup();
    return Result<std::size_t>::failure(stair.error());
  }
  std::size_t opened = 0;
  if (settings_.openFloor) {
    if (const auto slabs = m.openFloorForStair(*stair)) opened = slabs->size();
  }
  m.history().endGroup();
  done_ = QObject::tr("階段を作成しました");
  if (const auto info = m.stairInfo(*stair)) done_ += QObject::tr("（%1）").arg(summary(*info));
  done_ += opened > 0 ? QObject::tr("。上の床 %1 枚に開口をあけました").arg(opened)
                      : settings_.openFloor ? QObject::tr("。上に床がまだ無いので、開口はあけていません") : QString();
  done_ += QObject::tr("（Ctrl+Z で戻せます。段数などはプロパティで直せます）");
  return std::size_t(1);
}

TopoDS_Shape StairTool::previewShape(const std::vector<gp_Pnt>& pts) const {
  if (pts.size() < 2) return TopoDS_Shape();
  if (settings_.spiral && pts.size() >= 2 && pts[0].Distance(pts[1]) < 1.0) return TopoDS_Shape();
  // The treads as they would be (boards: quick to build); a line that cannot be a stair yet, as a line.
  geom::StairSpec s = spec(pts);
  s.style = "boards";
  if (const auto stair = geom::makeStair(s)) return stair->solid;
  BRepBuilderAPI_MakePolygon line;
  for (const gp_Pnt& p : pts) line.Add(p);
  return line.IsDone() ? TopoDS_Shape(line.Wire()) : TopoDS_Shape();
}

QString RoofTool::name() const { return QObject::tr("屋根"); }
QCursor RoofTool::cursor() const { return toolCursor(CursorKind::Slab); }

QString RoofTool::kindText(const std::string& kind) {
  return kind == "hip" ? QObject::tr("寄棟") : kind == "shed" ? QObject::tr("片流れ") : QObject::tr("切妻");
}

QString RoofTool::settingsText() const {
  const QString text = QObject::tr("%1・%2 寸勾配・軒の出 %3・けらばの出 %4・厚さ %5")
                           .arg(kindText(settings_.kind))
                           .arg(settings_.pitch, 0, 'g', 4)
                           .arg(mm(settings_.eave), mm(settings_.gableEave), mm(settings_.thickness));
  return settings_.typeName.empty() ? text : QObject::tr("種類 %1・").arg(QString::fromStdString(settings_.typeName)) + text;
}

QString RoofTool::startText() const {
  return QObject::tr("屋根が載る壁の外周を順にクリック　最初の点：閉じる: %1\n階の平面でなぞると、その階の壁の上端に載せます。斜めの辺がある時は、寄棟で、へこんだ角の無い形だけ作れます").arg(settingsText());
}

QString RoofTool::finishedText(std::size_t) const {
  // Lane guifix4 (hands-on 5-1): what became of the walls under it.
  QString walls;
  if (onWalls_) walls = QObject::tr("壁の上端（高さ %1）に載せました。").arg(mm(*onWalls_));  // lane blankwalk1
  if (fitted_ > 0)
    walls += QObject::tr("下の壁 %1 枚の上端を屋根の下面に合わせました（妻の三角も閉じます。元の高さに戻す時は、屋根を選んで属性の「壁」の「外す」）。")
                .arg(fitted_);
  else if (!notFitted_.isEmpty())
    walls += QObject::tr("下の壁を屋根に合わせられませんでした（%1）。屋根を選んで属性の「壁」の「合わせる」で、もう一度試せます。").arg(notFitted_);
  if (gaps_ > 0)
    walls += QObject::tr("長い外壁 %1 枚の一部が屋根まで届かず、三角のすき間があります。右の属性の「すき間を閉じる」で、その部分だけ伸ばせます。").arg(gaps_);
  if (cut_ == 0) return QObject::tr("屋根を作成しました。%1（Ctrl+Z で戻せます。勾配などはプロパティで直せます）").arg(walls);
  // Lane modeler-c: cut by the upper storey at once.
  const QString parts = cut_ > 1 ? QObject::tr("%1 つの屋根に分かれました。").arg(cut_) : QString();
  return QObject::tr("屋根を作成し、上の階の形で切りました（切った所は「壁に付く辺」。上の階の壁を動かすと切り直します）。%1%2"
                     "切りたくない時は Ctrl+Z で戻し、ツールバーの「屋根の設定」で「上の階の形で切る」を外します")
      .arg(parts, walls);
}

namespace {
// docs/256 (owner 2026-11-22 "直して"): an outline drawn on the screen, its sides within half a
// degree of the red or green axis put exactly on it. Clicked on the mitred tops of walls (seen in
// perspective from above), the corners landed a few mm apart along the mitre lines and a gable was
// refused ("この外周には向かい合う平行な辺がありません").
std::vector<gp_Pnt> squaredOutline(std::vector<gp_Pnt> p) {
  const std::size_t n = p.size();
  if (n < 3) return p;
  const double tol = std::tan(0.5 * M_PI / 180.0);
  const auto square = [&](const gp_Pnt& from, gp_Pnt& to) {
    const double dx = to.X() - from.X(), dy = to.Y() - from.Y();
    if (std::abs(dy) <= tol * std::abs(dx)) to.SetY(from.Y());
    else if (std::abs(dx) <= tol * std::abs(dy)) to.SetX(from.X());
  };
  for (std::size_t i = 0; i + 1 < n; ++i) square(p[i], p[i + 1]);
  // The last side back to the start: its end is the start, so the last point gives way.
  const double dx = p.front().X() - p.back().X(), dy = p.front().Y() - p.back().Y();
  if (std::abs(dy) <= tol * std::abs(dx)) p.back().SetY(p.front().Y());
  else if (std::abs(dx) <= tol * std::abs(dy)) p.back().SetX(p.front().X());
  return p;
}
}  // namespace

geom::RoofSpec RoofTool::spec(const std::vector<gp_Pnt>& points) const {
  geom::RoofSpec s;
  s.kind = settings_.kind;
  s.outline = squaredOutline(points);
  s.height = points.empty() ? 0.0 : points.front().Z();
  if (const auto top = doc::Modeler::wallTopsOverOutline(host_.modeler().document(), s.outline)) {  // lane blankwalk1
    s.height = *top;
    for (gp_Pnt& p : s.outline) p.SetZ(*top);
  }
  s.pitch = settings_.pitch;
  s.eave = settings_.eave;
  s.gableEave = settings_.gableEave;
  s.thickness = settings_.thickness;
  if (points.size() >= 3) {
    // A shed falls towards the first side drawn: away from the middle of the outline.
    gp_XYZ sum(0, 0, 0);
    for (const gp_Pnt& p : points) sum += p.XYZ();
    const gp_Pnt middle(sum / static_cast<double>(points.size()));
    const gp_Vec side(points[0], points[1]);
    gp_Vec out(side.Y(), -side.X(), 0);
    const gp_Pnt mid((points[0].XYZ() + points[1].XYZ()) / 2);
    if (out.Dot(gp_Vec(middle, mid)) < 0) out.Reverse();
    if (out.Magnitude() > 1e-9) {
      s.fallX = out.X();
      s.fallY = out.Y();
    }
  }
  return s;
}

Result<std::size_t> RoofTool::commit(const std::vector<gp_Pnt>& points, bool) {
  cut_ = 0;
  fitted_ = 0;
  notFitted_.clear();
  gaps_ = 0;
  doc::Modeler& m = host_.modeler();
  onWalls_ = doc::Modeler::wallTopsOverOutline(m.document(), squaredOutline(points));
  // Lane guifix4 (hands-on 5-1): the roof and the walls under it fitted to it, one undo step (fit_walls_to_roof). A
  // roof cut into several by the upper storey is left for the person (which walls go to which part is theirs).
  m.history().beginGroup("Roof");
  std::optional<doc::ObjectId> roof;
  const auto made = madeAndNamed(m, settings_.typeName, [&] {
    auto id = settings_.cutByUpperStorey ? m.createRoofCutByUpperStorey(spec(points), &cut_) : m.createRoof(spec(points));
    if (id) roof = *id;
    return id;
  });
  if (!made) {
    m.history().abortGroup();
    return made;
  }
  if (settings_.fitWalls && roof && cut_ <= 1) {
    const std::vector<doc::ObjectId> walls = m.wallsUnderRoof(*roof);
    if (!walls.empty()) {
      if (const Status s = m.fitWallsToRoof(walls, *roof)) fitted_ = walls.size();
      else notFitted_ = userMessage(QString::fromStdString(s.message()));
    }
  }
  m.history().endGroup();
  gaps_ = roof ? doc::Modeler::wallsWithGapUnderRoof(m.document(), *roof).size() : 0;  // lane blankwalk5
  if (roof) host_.setSelection({*roof});  // lane trialwalk2: its build-up and pitch are in the panel at once, as a fixture's are
  return made;
}

TopoDS_Shape RoofTool::previewShape(const std::vector<gp_Pnt>& pts) const {
  if (pts.size() == 2) {
    BRepBuilderAPI_MakeEdge edge(pts[0], pts[1]);
    return edge.IsDone() ? TopoDS_Shape(edge.Edge()) : TopoDS_Shape();
  }
  // The roof as it would be; while the outline is not right-angled yet, just the outline.
  if (pts.size() >= 4) {
    if (const auto roof = geom::makeRoof(spec(pts))) return roof->solid;
  }
  auto face = geom::makePolygonFace(pts);
  return face ? TopoDS_Shape(face.value()) : TopoDS_Shape();
}

// --- Room ---------------------------------------------------------------------------

QString roomAreaText(const doc::RoomInfo& room) {
  const QString centre = QString::number(room.centreArea / 1e6, 'f', 2);
  return room.innerKnown ? QObject::tr("壁芯 %1 ㎡ ／ 内法 %2 ㎡").arg(centre, QString::number(room.innerArea / 1e6, 'f', 2))
                         : QObject::tr("壁芯 %1 ㎡ ／ 内法は未評価（室の中に壁の端があるなど）").arg(centre);
}

QString roomProblemText(const doc::RoomInfo& room) {
  QString text = userMessage(QString::fromStdString(room.problem));
  if (!room.looseEnds.empty()) {
    const gp_Pnt& p = room.looseEnds.front();
    text += QObject::tr("。近くの、どこにも当たっていない壁の端: X %1, Y %2").arg(mm(p.X()), mm(p.Y()));
  }
  if (room.unreadableWalls > 0)
    text += QObject::tr("。形を直接変えた壁 %1 枚は、壁として数えていません").arg(room.unreadableWalls);
  return text;
}

QString RoomTool::name() const { return QObject::tr("室"); }
QCursor RoomTool::cursor() const { return toolCursor(CursorKind::Text); }

void RoomTool::activate() {
  dividing_ = std::exchange(divideNext_, false);
  from_.reset();
  awaitingName_ = false;
  renaming_.reset();
  resetTracking();
  resetLock();
  lastCreated_.reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.viewport().clearPreview();
  host_.setMeasurement(QObject::tr("室名"), QString());
  if (dividing_) host_.setStatus(QObject::tr("壁の無い所で室を分ける: 線の始まりを、壁の上でクリック"));
  else host_.setStatus(QObject::tr("壁で囲まれた所をクリックして室を置く（作業面の階の壁を見ます）"));
}

bool RoomTool::takeBackPoint() {
  if (!from_) return false;
  from_.reset();
  host_.viewport().clearPreview();
  host_.setStatus(QObject::tr("壁の無い所で室を分ける: 線の始まりを、壁の上でクリック"));
  return true;
}

// A point of the line, on the floor being drawn on (snapped: a line starts at a wall's end or a grid crossing).
std::optional<gp_Pnt> RoomTool::linePoint(const ToolEvent& e) {
  const double floor = host_.viewport().workOffset();
  const snap::SnapResult r = snapAt(e, from_, gp_Pln(gp_Pnt(0, 0, floor), gp::DZ()));
  if (!r.valid()) return floorPoint(e);
  return gp_Pnt(r.point.X(), r.point.Y(), floor);
}

void RoomTool::divideTo(const gp_Pnt& to) {
  doc::Modeler& m = host_.modeler();
  const std::vector<gp_Pnt> line{*from_, to};
  const QString name = QObject::tr("室%1").arg(m.rooms().size() + 1);
  recent_.begin(m);
  auto made = m.divideRoom(line, name.toStdString());
  if (!made) made = m.divideRoom(line);  // no part, or both, without a room: the line only
  if (!made) {
    host_.reportError(QString::fromStdString(made.error()));
    return;
  }
  recent_.mark(m);
  from_.reset();
  dividing_ = false;
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
  if (made.value().room.empty()) {
    host_.setSelection({made.value().line});
    host_.setStatus(made.value().unnamed.empty()
                        ? QObject::tr("線で室を分けました（採光・換気などは、壁が無いので一つの室として照らします。線を消すと戻ります）")
                        : QObject::tr("線で分けました。続けて、室の無い側をクリックして室を置きます"));
    return;
  }
  lastCreated_ = made.value().room;
  host_.setSelection({made.value().room});
  host_.setStatus(QObject::tr("線で室を分け、「%1」を置きました。室名を入力して Enter（採光・換気などは、壁が無いので一つの室として照らします）").arg(name));
  host_.beginTextEntry(QObject::tr("室名"), name);
  awaitingName_ = true;
}

void RoomTool::cancel() {
  from_.reset();
  awaitingName_ = false;
  renaming_.reset();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

std::optional<gp_Pnt> RoomTool::floorPoint(const ToolEvent& e) {
  // Where the line of sight meets the floor, whatever stands in front of it (in 3D a wall
  // is often between the eye and the floor of the room behind it). No snapping: a room is
  // pointed at, not measured.
  const double floor = host_.viewport().workOffset();
  const snap::Ray ray = host_.viewport().rayAt(e.pos);
  if (std::abs(ray.direction.Z()) < 1e-6) return std::nullopt;  // looking along the floor
  const double t = (floor - ray.origin.Z()) / ray.direction.Z();
  return gp_Pnt(ray.origin.X() + ray.direction.X() * t, ray.origin.Y() + ray.direction.Y() * t, floor);
}

void RoomTool::mouseMove(const ToolEvent& e) {
  if (dividing_) {
    const auto at = linePoint(e);
    if (!at || !from_ || at->Distance(*from_) < tolerance::kMinDimension) return;
    host_.viewport().setPreview(BRepBuilderAPI_MakeEdge(*from_, *at).Edge());
    host_.setMeasurement(QObject::tr("長さ"), mm(from_->Distance(*at)));
    host_.setStatus(QObject::tr("線の終わりを、向かいの壁の上でクリック（Esc で始まりから）"));
    return;
  }
  const auto p = floorPoint(e);
  if (!p) return;
  const doc::RoomInfo room = host_.modeler().roomAt(*p);
  if (!room.closed) {
    host_.viewport().clearPreview();
    host_.setStatus(QObject::tr("ここには室を置けません: %1").arg(roomProblemText(room)));
    return;
  }
  const auto face = geom::makePolygonFace(room.innerKnown ? room.inner : room.centre);
  if (face) host_.viewport().setPreview(face.value(), true);
  else host_.viewport().clearPreview();
  host_.setStatus(QObject::tr("クリックで室を置く: %1").arg(roomAreaText(room)));
}

void RoomTool::mousePress(const ToolEvent& e) {
  if (dividing_) {
    const auto at = linePoint(e);
    if (!at) return;
    if (!from_) {
      from_ = at;
      host_.setStatus(QObject::tr("線の終わりを、向かいの壁の上でクリック（Esc で始まりから）"));
    } else if (at->Distance(*from_) >= tolerance::kMinDimension) {
      divideTo(*at);
    }
    return;
  }
  const auto p = floorPoint(e);
  if (!p) return;
  doc::Modeler& m = host_.modeler();
  const doc::RoomInfo room = m.roomAt(*p);
  if (!room.closed) {
    host_.reportError(QObject::tr("ここには室を置けません: %1").arg(roomProblemText(room)));
    return;
  }
  renaming_.reset();
  awaitingName_ = false;
  // Lane gui3 (hands-on report 4-1): a room already there (a marker in the same region, as createRoom asks): picked,
  // its name ready to be typed again (not refused).
  std::optional<doc::RoomInfo> there;
  for (const doc::RoomInfo& other : m.rooms()) {
    if (!other.closed || other.id.empty() || std::abs(other.at.Z() - p->Z()) > 1.0 || other.centre.size() != room.centre.size())
      continue;
    bool same = std::abs(other.centreArea - room.centreArea) < 1.0;
    for (std::size_t i = 0; same && i < room.centre.size(); ++i) same = other.centre[i].Distance(room.centre[i]) < 1.0;
    if (same) there = other;
  }
  if (there) {
    const QString was = QString::fromStdString(there->name);
    renaming_ = there->id;
    host_.viewport().clearPreview();
    host_.setSelection({there->id});
    host_.setStatus(QObject::tr("ここには室「%1」があります。室名を入力して Enter で付け替え（英字も室名に入ります。Esc でやめる）").arg(was));
    host_.beginTextEntry(QObject::tr("室名"), was);
    awaitingName_ = true;
    return;
  }
  const QString name = QObject::tr("室%1").arg(m.rooms().size() + 1);
  recent_.begin(m);
  const auto id = m.createRoom(*p, name.toStdString());
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
    return;
  }
  lastCreated_ = id.value();
  recent_.mark(m);
  host_.viewport().clearPreview();
  host_.setSelection({id.value()});
  host_.setStatus(QObject::tr("「%1」を置きました（%2）。室名を入力して Enter で付け替え（英字も室名に入ります。Esc でやめる）")
                      .arg(name, roomAreaText(room)));
  host_.beginTextEntry(QObject::tr("室名"), name);
  awaitingName_ = true;
}

void RoomTool::applyMeasurement(const QString& text) {
  awaitingName_ = false;  // lane persona1b: the name is in; the letters are shortcuts again
  // Lane blankwalk1 (S13): the use its name says, where none is given yet (the checks ask it of every room; the names had said it).
  const auto named = [this, name = text.trimmed()](const doc::ObjectId& room) {
    doc::Modeler& m = host_.modeler();
    if (const Status s = m.setAnnotationText(room, name.toStdString()); !s) return s;
    const doc::Object* o = m.document().find(room);
    if (const QString use = useOfRoomName(name); o && !use.isEmpty() && doc::roomFinishOf(*o).use.empty()) {
      doc::RoomFinish finish = doc::roomFinishOf(*o);
      finish.use = use.toStdString();
      if (const Status s = m.setRoomFinish(room, finish); !s) return s;
      use_ = use;
    }
    return Status::success();
  };
  const auto told = [this, name = text.trimmed()] {
    host_.setStatus(use_.isEmpty() ? QObject::tr("室名を「%1」にしました（Ctrl+Z で戻せます）").arg(name)
                                   : QObject::tr("室名を「%1」、用途を「%2」にしました（用途は室名から。違う時は属性の「用途」で直します。Ctrl+Z で戻せます）").arg(name, use_));
  };
  use_.clear();
  if (renaming_) {
    host_.modeler().history().beginGroup("Room Name");
    const Status s = named(*renaming_);
    if (!s) host_.modeler().history().abortGroup();
    else host_.modeler().history().endGroup();
    if (!s) host_.reportError(userMessage(QString::fromStdString(s.message())));
    else told();
    return;
  }
  if (!lastCreated_ || !recent_.fresh(host_.modeler())) {
    host_.reportError(QObject::tr("先に室を置きます"));
    return;
  }
  const Status s = recent_.revise(host_.modeler(), [&] { return named(*lastCreated_); });
  if (!s) host_.reportError(QString::fromStdString(s.message()));
  else told();
}

// --- Device (docs/367) --------------------------------------------------------------

namespace {
QString deviceLabel(const std::string& kind) {
  for (const auto& [key, label] : doc::Modeler::deviceKinds())
    if (key == kind) return QString::fromStdString(label);
  return QString::fromStdString(kind);
}
}  // namespace

QString DeviceTool::name() const { return QObject::tr("機器"); }
QCursor DeviceTool::cursor() const { return toolCursor(CursorKind::Text); }

bool DeviceTool::flows(const std::string& kind) {
  return kind == "exhaust_fan" || kind == "range_hood" || kind == "supply_vent" || kind == "undercut";
}

double DeviceTool::heightFor(const std::string& kind) {
  if (doc::isMepDeviceKind(kind)) return doc::mepDeviceHeight(kind);  // lane mep1
  if (kind == "exhaust_fan" || kind == "range_hood" || kind == "supply_vent") return 2100.0;
  if (kind == "smoke_detector" || kind == "heat_detector") return 2300.0;
  if (kind == "cooking_appliance") return 850.0;
  return 0.0;
}

void DeviceTool::activate() {
  resetTracking();
  resetLock();
  pressed_.reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.viewport().clearPreview();
  if (kind_ == doc::kCeilingHatchKind) {  // lane ceiling1
    host_.setStatus(QObject::tr("%1（%2）: 室の中の、付ける所をクリック（その室の天井に付きます）")
                        .arg(deviceLabel(kind_), note_.empty() ? QObject::tr("寸法 未入力") : QString::fromStdString(note_)));
    return;
  }
  host_.setStatus(flows(kind_) ? QObject::tr("%1: 置く所で押して、空気の向きへドラッグ（作業面の階の床、FL+%2）")
                                     .arg(deviceLabel(kind_)).arg(heightFor(kind_))
                               : QObject::tr("%1: 置く所をクリック（作業面の階の床、FL+%2）").arg(deviceLabel(kind_)).arg(heightFor(kind_)));
}

void DeviceTool::cancel() {
  pressed_.reset();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

std::optional<gp_Pnt> DeviceTool::floorPoint(const ToolEvent& e) {
  const double floor = host_.viewport().workOffset();
  const snap::Ray ray = host_.viewport().rayAt(e.pos);
  if (std::abs(ray.direction.Z()) < 1e-6) return std::nullopt;
  const double t = (floor - ray.origin.Z()) / ray.direction.Z();
  return gp_Pnt(ray.origin.X() + ray.direction.X() * t, ray.origin.Y() + ray.direction.Y() * t, floor);
}

void DeviceTool::place(const gp_Pnt& at, const std::optional<gp_Dir>& airflow) {
  doc::Modeler& m = host_.modeler();
  gp_Pnt position(at.X(), at.Y(), at.Z() + heightFor(kind_));
  const bool hatch = kind_ == doc::kCeilingHatchKind;  // lane ceiling1: on its room's ceiling
  const auto ceiling = hatch ? doc::ceilingHeightAt(m.document(), at.X(), at.Y(), at.Z()) : std::optional<double>();
  if (hatch) position.SetZ(ceiling.value_or(at.Z() + 2400.0));
  // Lane uxwalk1: 「IHクッキングヒーター（電気）5.8kW」 was given in words, and the 火を使用する室 asked its fuel and heat again.
  // What the words say plainly (one fuel, one kW) goes in with it, in one undo step; else they stay to be chosen.
  std::optional<doc::Modeler::DeviceVentilation> said;
  if (kind_ == "cooking_appliance") {
    const QString words = QString::fromStdString(note_);
    std::vector<std::string> fuels;
    if (words.contains(QStringLiteral("都市ガス"))) fuels.push_back("city_gas");
    if (words.contains(QRegularExpression(QStringLiteral("LP|ＬＰ|プロパン")))) fuels.push_back("lpg");
    if (words.contains(QStringLiteral("灯油"))) fuels.push_back("kerosene");
    if (words.contains(QRegularExpression(QStringLiteral("IH|ＩＨ|電気")))) fuels.push_back("electric");
    // Lane uxwalk2: 「ガスこんろ（電気点火）」 was read as electric, and its kitchen fell out of 令第20条の3 in silence: a gas not
    // named 都市ガス or LP is a fuel still to be chosen, whatever else is electric on it.
    if (words.contains(QRegularExpression(QStringLiteral("ガス|ｶﾞｽ"))) && fuels == std::vector<std::string>{"electric"}) fuels.clear();
    if (fuels.size() == 1) {
      said.emplace();
      said->fuel = fuels.front();
      static const QRegularExpression kilowatts(QStringLiteral("([0-9]+(?:\\.[0-9]+)?) ?kW"));
      auto found = kilowatts.globalMatch(words);
      if (fuels.front() != "kerosene" && found.hasNext()) {  // 灯油 is by kg/h
        const double heat = found.next().captured(1).toDouble();
        if (!found.hasNext() && heat > 0 && heat < 1000) said->heat = heat;
      }
    }
  }
  if (said) m.history().beginGroup("Place device");
  const auto id = m.placeDevice(kind_, position, airflow, note_);
  if (said && id) (void)m.setDeviceVentilation(id.value(), *said);
  if (said) m.history().endGroup();
  host_.viewport().clearPreview();
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
    return;
  }
  host_.setSelection({id.value()});
  if (hatch) {
    host_.setStatus(ceiling ? QObject::tr("天井点検口を置きました（天井の高さ FL+%1。図面一式の「実施図」の天井伏図に出ます。Ctrl+Z で戻せます）")
                                  .arg(*ceiling - at.Z(), 0, 'f', 0)
                            : QObject::tr("天井点検口を置きました（ここの天井の高さが未入力なので、画面では仮に FL+2400 に見せています。図面一式の「実施図」の"
                                          "天井伏図に出ます。Ctrl+Z で戻せます）"));
    return;
  }
  if (kind_ == "smoke_detector" || kind_ == "heat_detector") {
    // Lane blankwalk1 (S35): too near a wall or an air outlet was told only by the row of stage 3, after all were put.
    const auto alarms = doc::homeFireAlarms(m.document());
    if (std::count(alarms.misplaced.begin(), alarms.misplaced.end(), id.value())) {
      const QString place = QStringLiteral("[%1, %2]").arg(std::lround(position.X())).arg(std::lround(position.Y()));
      for (const std::string& note : alarms.notes)
        if (const QString said = QString::fromStdString(note); said.startsWith(QStringLiteral("感知器の位置：")) && said.contains(place)) {
          host_.setStatus(QObject::tr("%1 を置きましたが、要確認：%2 動かすか、Ctrl+Z で戻して置き直せます")
                              .arg(deviceLabel(kind_), said.mid(said.indexOf(QStringLiteral("が、")) + 2)));
          return;
        }
    }
  }
  host_.setStatus(QObject::tr("%1 を置きました（FL+%2。平面図に記号が出ます。Ctrl+Z で戻せます）")
                      .arg(deviceLabel(kind_)).arg(heightFor(kind_)));
}

void DeviceTool::mousePress(const ToolEvent& e) {
  const auto p = floorPoint(e);
  if (!p) return;
  if (!flows(kind_)) {
    place(*p, std::nullopt);
    return;
  }
  pressed_ = p;
}

void DeviceTool::mouseMove(const ToolEvent& e) {
  if (!pressed_) return;
  const auto p = floorPoint(e);
  if (!p || p->Distance(*pressed_) < 1.0) return;
  // The arrow: from where it is, the way the air goes, with a head.
  const gp_Vec along(*pressed_, *p);
  const gp_Dir d(along);
  const gp_Dir side(-d.Y(), d.X(), 0);
  const double length = std::max(300.0, along.Magnitude());
  const gp_Pnt tip = pressed_->Translated(gp_Vec(d) * length);
  BRep_Builder builder;
  TopoDS_Compound arrow;
  builder.MakeCompound(arrow);
  builder.Add(arrow, BRepBuilderAPI_MakeEdge(*pressed_, tip).Edge());
  builder.Add(arrow, BRepBuilderAPI_MakeEdge(tip, tip.Translated(gp_Vec(d) * -120 + gp_Vec(side) * 60)).Edge());
  builder.Add(arrow, BRepBuilderAPI_MakeEdge(tip, tip.Translated(gp_Vec(d) * -120 - gp_Vec(side) * 60)).Edge());
  host_.viewport().setPreview(arrow);
  host_.setStatus(QObject::tr("離すと、この向きに空気が流れる %1 を置きます").arg(deviceLabel(kind_)));
}

void DeviceTool::mouseRelease(const ToolEvent& e) {
  if (!pressed_) return;
  const gp_Pnt from = *std::exchange(pressed_, std::nullopt);
  const auto p = floorPoint(e);
  if (!p || std::hypot(p->X() - from.X(), p->Y() - from.Y()) < 50.0) {
    host_.viewport().clearPreview();
    host_.reportError(QObject::tr("%1 は、置く所から空気の向きへドラッグします").arg(deviceLabel(kind_)));
    return;
  }
  place(from, gp_Dir(p->X() - from.X(), p->Y() - from.Y(), 0));
}

// --- Fixture (docs/lanes/fixtures.md) -----------------------------------------------

QString FixtureTool::name() const { return QObject::tr("水回り"); }
QCursor FixtureTool::cursor() const { return toolCursor(CursorKind::Text); }

void FixtureTool::activate() {
  resetTracking();
  resetLock();
  host_.viewport().setPickMode(PickMode::None);
  host_.viewport().clearPreview();
  const doc::FixtureProduct* p = doc::fixtureProduct(product_);
  if (!p) {
    host_.setStatus(QObject::tr("水回り：ツールバーの「水回り」の▼で器具とサイズを選びます"));
    return;
  }
  host_.setStatus(p->kind == "unit_bath"
                      ? QObject::tr("%1：浴室の室の中をクリック\n室いっぱいに置き、浴槽はクリックした側に来ます。高さは作業面の階の床")
                            .arg(QString::fromStdString(p->label))
                      : QObject::tr("%1：付けたい壁の近くをクリック\n壁に背を付けて、室の中へ向けて置きます。高さは作業面の階の床")
                            .arg(QString::fromStdString(p->label)));
}

void FixtureTool::cancel() {
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

std::optional<gp_Pnt> FixtureTool::floorPoint(const ToolEvent& e) {
  const double floor = host_.viewport().workOffset();
  const snap::Ray ray = host_.viewport().rayAt(e.pos);
  if (std::abs(ray.direction.Z()) < 1e-6) return std::nullopt;
  const double t = (floor - ray.origin.Z()) / ray.direction.Z();
  return gp_Pnt(ray.origin.X() + ray.direction.X() * t, ray.origin.Y() + ray.direction.Y() * t, floor);
}

void FixtureTool::mouseMove(const ToolEvent& e) {
  const doc::FixtureProduct* p = doc::fixtureProduct(product_);
  const auto at = floorPoint(e);
  if (!p || !at) return;
  const doc::FixtureFit fit = doc::fitFixture(host_.modeler().document(), *p, *at);
  doc::FixtureInfo shown;
  shown.product = p;
  shown.position = fit.position;
  shown.front = fit.front;
  const auto outline = shown.outline();
  BRep_Builder builder;
  TopoDS_Compound preview;
  builder.MakeCompound(preview);
  for (std::size_t i = 0; i < outline.size(); ++i)
    builder.Add(preview, BRepBuilderAPI_MakeEdge(outline[i], outline[(i + 1) % outline.size()]).Edge());
  // The front: a short line from the middle the way it faces.
  const gp_Pnt tip = fit.position.Translated(gp_Vec(fit.front) * (p->depth / 2 + 200));
  builder.Add(preview, BRepBuilderAPI_MakeEdge(fit.position, tip).Edge());
  host_.viewport().setPreview(preview);
  host_.setStatus(QObject::tr("%1（%2×%3）：%4").arg(QString::fromStdString(p->label)).arg(p->width).arg(p->depth)
                      .arg(QString::fromStdString(fit.said)));
}

void FixtureTool::mousePress(const ToolEvent& e) {
  const doc::FixtureProduct* p = doc::fixtureProduct(product_);
  const auto at = floorPoint(e);
  if (!at) return;
  if (!p) {
    host_.reportError(QObject::tr("器具が選ばれていません：ツールバーの「水回り」の▼で選びます"));
    return;
  }
  doc::Modeler& m = host_.modeler();
  const doc::FixtureFit fit = doc::fitFixture(m.document(), *p, *at);
  const auto id = doc::placeFixture(m, product_, fit.position, fit.front);
  host_.viewport().clearPreview();
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
    return;
  }
  host_.setSelection({id.value()});
  QString check;
  for (const doc::FixtureCheck& c : doc::fixtureChecks(m.document()))
    if (c.fixture == id.value() && !c.state.empty()) check = QObject::tr("。%1：%2").arg(QString::fromStdString(c.state), QString::fromStdString(c.text));
  // Lane trialwalk2: a kitchen put across a door, and nothing said.
  if (const std::string door = doc::doorBehindFixture(m.document(), id.value()); !door.empty())
    check = QObject::tr("。注意：%1の前をふさいでいます（M で動かすか、属性の X・Y で直します）").arg(QString::fromStdString(door)) + check;
  host_.setStatus(QObject::tr("%1 を置きました（平面図に記号が出ます。サイズ・向きはプロパティで。Ctrl+Z で戻せます）%2")
                      .arg(QString::fromStdString(p->label), check));
}

// --- Section ----------------------------------------------------------------------

QString SectionTool::name() const { return QObject::tr("断面"); }
QCursor SectionTool::cursor() const { return toolCursor(CursorKind::Section); }

void SectionTool::activate() {
  cancel();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("奥行き"), QString());
  host_.setStatus(QObject::tr("切りたい向きの面をクリック（例: 外壁→立面の断面、屋根→平面図）"));
}

void SectionTool::cancel() {
  placing_ = false;
  depth_ = 0.0;
  host_.viewport().clearPreview();
}

void SectionTool::preview(double depth) {
  const gp_Pnt at = origin_.Translated(-gp_Vec(normal_) * depth);
  // A large square showing where the cut goes.
  const double half = halfSize_;
  const gp_Ax3 frame(at, normal_);
  const TopoDS_Face square = BRepBuilderAPI_MakeFace(gp_Pln(frame), -half, half, -half, half).Face();
  host_.viewport().setPreview(square, true, true);
}

void SectionTool::mouseMove(const ToolEvent& e) {
  if (!placing_) {
    const auto hit = host_.viewport().faceAt(e.pos);
    host_.setStatus(hit ? QObject::tr("この面と平行に切ります。クリックして奥行きを決める")
                        : QObject::tr("切りたい向きの面をクリック（例: 外壁→立面の断面、屋根→平面図）"));
    return;
  }
  const gp_Pnt p = snap::closestPointOnLineToRay(origin_, normal_, host_.viewport().rayAt(e.pos));
  depth_ = gp_Vec(p, origin_).Dot(gp_Vec(normal_));
  host_.setMeasurement(QObject::tr("奥行き"), mm(depth_));
  preview(depth_);
}

void SectionTool::mousePress(const ToolEvent& e) {
  if (!placing_) {
    const auto hit = host_.viewport().faceAt(e.pos);
    if (!hit) return;
    origin_ = hit->first;
    normal_ = hit->second;
    Bnd_Box bounds;
    deepest_.reset();
    const auto& document = host_.modeler().document();
    for (const auto& o : document.objects()) {
      if (o.kind() == doc::ObjectKind::Guide || o.kind() == doc::ObjectKind::Annotation || !document.isVisible(o.id)) continue;
      const Bnd_Box box = document.worldBounds(o);
      bounds.Add(box);
      // Lane trialwalk2: how far the building goes on behind the face (a site drawn flat on the ground is not the building).
      if (o.isContainer() || box.IsVoid() || box.IsOpen() || box.CornerMax().Z() - box.CornerMin().Z() < 300.0) continue;
      const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
      for (int k = 0; k < 8; ++k) {
        const gp_Pnt corner(k & 1 ? hi.X() : lo.X(), k & 2 ? hi.Y() : lo.Y(), k & 4 ? hi.Z() : lo.Z());
        const double in = gp_Vec(corner, origin_).Dot(gp_Vec(normal_)) - box.GetGap();
        if (!deepest_ || in > *deepest_) deepest_ = in;
      }
    }
    halfSize_ = (!bounds.IsVoid() && !bounds.IsOpen()) ? std::max(100.0, std::sqrt(bounds.SquareExtent())) : 2000.0;
    placing_ = true;
    depth_ = 0.0;
    preview(0.0);
    host_.setStatus(QObject::tr("奥へ動かしてクリック、または奥行きを入力（例: 1200）"));
    return;
  }
  mouseMove(e);
  commit(depth_);
}

void SectionTool::commit(double depth) {
  // Lane trialwalk2: the side face of a window looks along the wall: 2500 from it was past the end of the house, and everything
  // was cut away without a word.
  if (deepest_ && depth > 1.0 && depth >= *deepest_ - 1.0) {
    host_.reportError(QObject::tr("奥行 %1 では、建物が全部切れて何も残りません。この面の奥は %2 mm までです（窓の側面を押した時は、Esc で戻って、壁の広い面を押します）")
                          .arg(mm(depth), mm(std::max(0.0, *deepest_))));
    return;
  }
  doc::SectionPlane plane;
  const gp_Pnt at = origin_.Translated(-gp_Vec(normal_) * depth);
  plane.origin = {at.X(), at.Y(), at.Z()};
  plane.normal = {normal_.X(), normal_.Y(), normal_.Z()};
  host_.modeler().setSection(plane);
  cancel();
  host_.setStatus(QObject::tr("断面を作成しました（断面パレットで平面・カット・塗りつぶしを切り替え）"));
  if (onPlaced_) onPlaced_();
}

void SectionTool::applyMeasurement(const QString& text) {
  const auto value = units::parseLength(text.toStdString());
  if (!value) {
    host_.reportError(QObject::tr("奥行きを解釈できません: %1").arg(text));
    return;
  }
  if (!placing_) {
    host_.reportError(QObject::tr("先に面をクリックします"));
    return;
  }
  commit(*value);
}

// --- Arc --------------------------------------------------------------------------

QString ArcTool::name() const { return QObject::tr("円弧"); }
QCursor ArcTool::cursor() const { return toolCursor(CursorKind::Arc); }

void ArcTool::activate() {
  resetTracking();
  reset();
  host_.viewport().setPickMode(PickMode::None);
  updateStatus();
}

void ArcTool::reset() {
  stage_ = Stage::Start;
  bulge_ = 0.0;
  semicircle_ = false;
  resetLock();
  host_.viewport().clearPreview();
}

void ArcTool::cancel() {
  reset();
  host_.viewport().hideSnap();
}

void ArcTool::updateStatus(const QString& snap) {
  const QString mode = face_ ? QObject::tr("弓形の面") : QObject::tr("円弧の線");
  const QString suffix = snap.isEmpty() ? QString() : QStringLiteral("  [%1]").arg(snap);
  switch (stage_) {
    case Stage::Start:
      host_.setMeasurement(QObject::tr("膨らみ"), QString());
      host_.setStatus(hintWith(QObject::tr("クリック：円弧の始点　Ctrl：切り替え（%1）%2\n数値を打つと、直前の円弧の膨らみを変えます").arg(mode, suffix), planeHint()));
      break;
    case Stage::End:
      host_.setStatus(QObject::tr("終点をクリック、または弦の長さを入力%1").arg(suffix) + planeHint());
      break;
    case Stage::Bulge:
      host_.setStatus(QObject::tr("膨らみをクリック、または数値を入力（%1 / Ctrl で切替）%2")
                          .arg(mode, semicircle_       ? QObject::tr("  [半円]")
                                     : tangentSnapped_ ? QObject::tr("  [接線]")
                                                       : suffix));
      break;
  }
}

bool ArcTool::stepBack() {
  if (stage_ != Stage::Bulge) return false;
  stage_ = Stage::End;  // keep the start, pick the end again
  bulge_ = 0.0;
  if (lastEvent_) mouseMove(*lastEvent_);
  updateStatus();
  return true;
}

bool ArcTool::keyPress(QKeyEvent* event) {
  // The plane is chosen up to the chord's end; then the bulge is in it.
  if (stage_ != Stage::Bulge && planeKey(event)) {
    if (stage_ == Stage::End && lastEvent_) mouseMove(*lastEvent_);
    updateStatus();
    return true;
  }
  if (event->key() == Qt::Key_Control && !event->isAutoRepeat()) {
    face_ = !face_;
    if (lastEvent_) mouseMove(*lastEvent_);
    updateStatus();
    return true;
  }
  return DrawingTool::keyPress(event);
}

void ArcTool::mouseMove(const ToolEvent& e) {
  lastEvent_ = e;
  switch (stage_) {
    case Stage::Start: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      updateStatus(snapLabel(r.kind));
      return;
    }
    case Stage::End: {
      plane_ = standingPlane(e, startPlane_);
      snap::SnapResult r = snapAt(e, start_, plane_.plane());
      if (!r.valid()) return;
      // The chord lies on the sketch plane: an inference off it (the blue
      // axis from a point on the ground) gives the cursor's point on the
      // plane instead (an arc across its own plane cannot be made).
      if (plane_.plane().Distance(r.point) > 1e-3) {
        const snap::Ray ray = host_.viewport().rayAt(e.pos);
        IntAna_IntConicQuad hit(gp_Lin(ray.origin, ray.direction), plane_.plane(), Precision::Angular());
        if (!hit.IsDone() || hit.NbPoints() < 1) return;
        r.point = hit.Point(1);
        r.kind = snap::SnapKind::WorkPlane;
        host_.viewport().hideSnap();
      }
      end_ = r.point;
      host_.setMeasurement(QObject::tr("弦の長さ"), mm(start_.Distance(end_)));
      host_.viewport().setPreview(start_.Distance(end_) > tolerance::kMinDimension
                                      ? TopoDS_Shape(BRepBuilderAPI_MakeEdge(start_, end_).Edge())
                                      : TopoDS_Shape());
      updateStatus(snapLabel(r.kind));
      return;
    }
    case Stage::Bulge: {
      snap::SnapResult r = snapAt(e, std::nullopt, plane_.plane());
      if (!r.valid()) return;
      // Only points on the sketch plane can define the bulge: an inference
      // off the plane (e.g. a vertical axis through a tracked point) would
      // project to a meaningless value, so use the cursor on the plane.
      if (plane_.plane().Distance(r.point) > 1e-3) {
        const snap::Ray ray = host_.viewport().rayAt(e.pos);
        IntAna_IntConicQuad hit(gp_Lin(ray.origin, ray.direction), plane_.plane(), Precision::Angular());
        if (!hit.IsDone() || hit.NbPoints() < 1) return;
        r.point = hit.Point(1);
        r.kind = snap::SnapKind::WorkPlane;
        host_.viewport().hideSnap();
      }
      const gp_Vec chord(start_, end_);
      const gp_Vec side = gp_Vec(plane_.normal).Crossed(chord).Normalized();
      const gp_Pnt mid((start_.XYZ() + end_.XYZ()) / 2.0);
      // Project onto the sketch plane before measuring the bulge.
      gp_Vec offset(mid, r.point);
      offset -= gp_Vec(plane_.normal) * offset.Dot(gp_Vec(plane_.normal));
      bulge_ = offset.Dot(side);
      const double half = chord.Magnitude() / 2.0;
      semicircle_ = std::abs(std::abs(bulge_) - half) < 0.04 * half;
      if (semicircle_) bulge_ = std::copysign(half, bulge_);
      // Carrying on smoothly from the line / arc it starts at.
      tangentSnapped_ = false;
      if (const auto t = tangentBulge(); t && std::abs(bulge_ - *t) < 0.05 * half) {
        bulge_ = *t;
        tangentSnapped_ = true;
        semicircle_ = false;
      }
      host_.setMeasurement(QObject::tr("膨らみ"), mm(std::abs(bulge_)));
      auto arc = geom::makeArc(start_, end_, plane_.normal, bulge_, face_);
      host_.viewport().setPreview(arc ? arc.value() : TopoDS_Shape(), face_);
      updateStatus(snapLabel(r.kind));
      return;
    }
  }
}

void ArcTool::findTangent() {
  // The one straight or curved edge ending at the start point (in this
  // editing level): the way it was going when it got there.
  const doc::Document& document = host_.modeler().document();
  const doc::ObjectId context = host_.editingGroup();
  std::optional<gp_Dir> found;
  int ends = 0;
  for (const doc::Object& o : document.objects()) {
    if (o.parent != context || !document.isVisible(o.id) || o.shape.IsNull()) continue;
    const doc::ObjectKind k = o.kind();
    if (k != doc::ObjectKind::Curve && k != doc::ObjectKind::Face && k != doc::ObjectKind::Shell &&
        k != doc::ObjectKind::Solid) {
      continue;
    }
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(document.worldShape(o), TopAbs_EDGE, edges);
    for (int i = 1; i <= edges.Extent(); ++i) {
      const TopoDS_Edge edge = TopoDS::Edge(edges(i));
      if (BRep_Tool::Degenerated(edge)) continue;
      BRepAdaptor_Curve c(edge);
      for (const bool last : {false, true}) {
        const double u = last ? c.LastParameter() : c.FirstParameter();
        gp_Pnt p;
        gp_Vec d;
        c.D1(u, p, d);
        if (p.Distance(start_) > 1e-6 || d.Magnitude() < 1e-12) continue;
        ++ends;
        found = gp_Dir(last ? d : -d);  // arriving at the start
      }
    }
  }
  if (ends == 1) tangent_ = found;
}

std::optional<double> ArcTool::tangentBulge() const {
  if (!tangent_) return std::nullopt;
  gp_Vec t(*tangent_);
  t -= gp_Vec(plane_.normal) * t.Dot(gp_Vec(plane_.normal));  // on the arc's plane
  const gp_Vec chord(start_, end_);
  if (t.Magnitude() < 1e-9 || chord.Magnitude() < 1e-9) return std::nullopt;
  const double angle = t.Angle(chord);  // between the way in and the chord
  if (angle < 1e-6 || angle > M_PI - 1e-3) return std::nullopt;  // straight on, or back
  const gp_Vec side = gp_Vec(plane_.normal).Crossed(chord).Normalized();
  const double half = chord.Magnitude() / 2.0;
  return std::copysign(half * std::tan(angle / 2.0), t.Dot(side));
}

void ArcTool::mousePress(const ToolEvent& e) {
  switch (stage_) {
    case Stage::Start: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      if (!r.valid()) return;
      startPlane_ = planeForStart(host_.viewport(), e.pos, r);
      startPlane_.origin = r.point;
      plane_ = heldPlane_ ? geom::SketchPlane::fromNormal(r.point, *heldPlane_) : startPlane_;
      start_ = r.point;
      tangent_.reset();
      if (r.kind == snap::SnapKind::Endpoint) findTangent();
      stage_ = Stage::End;
      lastCreated_.reset();
      updateStatus();
      return;
    }
    case Stage::End:
      mouseMove(e);
      if (start_.Distance(end_) < tolerance::kMinDimension) return;
      stage_ = Stage::Bulge;
      resetLock();
      updateStatus();
      return;
    case Stage::Bulge:
      mouseMove(e);
      commit(bulge_);
      return;
  }
}

void ArcTool::commit(double bulge) {
  if (std::abs(bulge) < tolerance::kMinDimension) return;
  if (!face_) {
    // An open arc closing a loop with lines becomes part of a face.
    std::optional<doc::ObjectId> arc;
    createCurveAndFace(host_, [&] {
      auto id = host_.modeler().createArc(start_, end_, plane_.normal, bulge, false);
      if (id) arc = id.value();
      return id;
    }, "Arc");
    lastCreated_ = arc && host_.modeler().document().find(*arc) ? arc : std::nullopt;
    if (lastCreated_) recent_.mark(host_.modeler());
  } else {
    auto& m=host_.modeler();m.history().beginGroup("Arc");
    // On an existing planar face both arc modes divide it along the arc.
    // Away from a face the default remains an arc+chord segment profile.
    auto stroke=m.createArc(start_,end_,plane_.normal,bulge,false);
    auto divided=stroke?m.splitWithCurve(*stroke):Result<bool>::failure(stroke.error());
    if(!divided) {
      m.history().abortGroup();host_.reportError(QString::fromStdString(divided.error()));
    } else if(*divided) {
      m.history().endGroup();lastCreated_.reset();
      host_.setStatus(QObject::tr("面を分割しました。分かれた面をプッシュ/プルできます"));
    } else {
      const auto removed=m.remove({*stroke});
      auto id=removed?m.createArc(start_,end_,plane_.normal,bulge,true):Result<doc::ObjectId>::failure(removed.message());
      if(!id){m.history().abortGroup();host_.reportError(QString::fromStdString(id.error()));}
      else{m.history().endGroup();lastCreated_=*id;recent_.mark(m);}
    }
  }
  reset();
  updateStatus();
}

void ArcTool::applyMeasurement(const QString& text) {
  const auto value = units::parseLength(text.toStdString());
  if (!value || *value <= 0) {
    host_.reportError(QObject::tr("長さを解釈できません: %1").arg(text));
    return;
  }
  switch (stage_) {
    case Stage::End: {
      // Chord length along the current direction.
      const gp_Vec dir(start_, end_);
      if (dir.Magnitude() < tolerance::kMinDimension) {
        host_.reportError(QObject::tr("マウスで方向を示してから長さを入力します"));
        return;
      }
      end_ = start_.Translated(dir.Normalized() * *value);
      stage_ = Stage::Bulge;
      resetLock();
      updateStatus();
      return;
    }
    case Stage::Bulge:
      // The typed value keeps the side the mouse is on.
      commit(std::copysign(*value, bulge_ == 0.0 ? 1.0 : bulge_));
      return;
    case Stage::Start:
      if (lastCreated_ && recent_.fresh(host_.modeler())) {
        const auto* o = host_.modeler().document().find(*lastCreated_);
        const auto* arc = std::get_if<doc::ArcCurve>(&o->recipe.base);
        const double sign = arc && arc->bulge < 0 ? -1.0 : 1.0;
        const Status s = recent_.revise(host_.modeler(), [&] { return host_.modeler().setParameter(*lastCreated_, "bulge", sign * *value); });
        if (!s) host_.reportError(QString::fromStdString(s.message()));
        return;
      }
      host_.reportError(QObject::tr("円弧の始点をクリックしてから入力します"));
      return;
  }
}

// --- Circle ---------------------------------------------------------------------


QString CircleTool::name() const { return QObject::tr("円"); }
QCursor CircleTool::cursor() const { return toolCursor(CursorKind::Circle); }

void CircleTool::activate() {
  resetTracking();
  reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("半径"), QString());
  host_.setStatus(QObject::tr("円の中心をクリック（数値を入力すると直前の円の半径を変更）"));
}

void CircleTool::reset() {
  hasCentre_ = false;
  radius_ = 0.0;
  resetLock();
  host_.viewport().clearPreview();
}

void CircleTool::cancel() {
  reset();
  host_.viewport().hideSnap();
}

void CircleTool::mouseMove(const ToolEvent& e) {
  if (!hasCentre_) {
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    host_.setStatus(QObject::tr("円の中心をクリック  [%1]").arg(snapLabel(r.kind)) + planeHint());
    return;
  }
  plane_ = standingPlane(e, start_);
  const snap::SnapResult r = snapAt(e, plane_.origin, plane_.plane());
  if (!r.valid()) return;
  double u = 0, v = 0;
  plane_.toLocal(r.point, u, v);
  radius_ = std::hypot(u, v);
  host_.setMeasurement(QObject::tr("半径"), mm(radius_));
  host_.setStatus(QObject::tr("半径の位置をクリック、または半径を入力  [%1]").arg(snapLabel(r.kind)) + planeHint());
  auto face = geom::makeCircleFace(plane_, radius_);
  host_.viewport().setPreview(face ? TopoDS_Shape(BRepTools::OuterWire(face.value())) : TopoDS_Shape());
}

void CircleTool::mousePress(const ToolEvent& e) {
  if (!hasCentre_) {
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    if (!r.valid()) return;
    start_ = planeForStart(host_.viewport(), e.pos, r);
    start_.origin = r.point;
    plane_ = heldPlane_ ? geom::SketchPlane::fromNormal(r.point, *heldPlane_) : start_;
    hasCentre_ = true;
    lastCreated_.reset();
    return;
  }
  mouseMove(e);
  commit(radius_);
}

bool CircleTool::keyPress(QKeyEvent* event) { return planeKey(event) || DrawingTool::keyPress(event); }

void CircleTool::commit(double radius) {
  if (radius < tolerance::kMinDimension) return;
  auto id = host_.modeler().createCircle(plane_, radius);
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
  } else {
    lastCreated_ = id.value();
    recent_.mark(host_.modeler());
  }
  reset();
  host_.setStatus(QObject::tr("円の中心をクリック（数値を入力すると直前の円の半径を変更）"));
}

void CircleTool::applyMeasurement(const QString& text) {
  const auto value = units::parseLength(text.toStdString());
  if (!value || *value <= 0) {
    host_.reportError(QObject::tr("半径を解釈できません: %1").arg(text));
    return;
  }
  if (hasCentre_) {
    commit(*value);
    return;
  }
  if (lastCreated_ && recent_.fresh(host_.modeler())) {
    const Status s = recent_.revise(host_.modeler(), [&] { return host_.modeler().setParameter(*lastCreated_, "radius", *value); });
    if (!s) host_.reportError(QString::fromStdString(s.message()));
    return;
  }
  host_.reportError(QObject::tr("円の中心をクリックしてから半径を入力します"));
}

// --- Polygon --------------------------------------------------------------------------

QString PolygonTool::name() const { return QObject::tr("多角形"); }
QCursor PolygonTool::cursor() const { return toolCursor(CursorKind::Polygon); }

QString PolygonTool::prompt() const {
  return QObject::tr("クリック：%1 角形の中心　「8s」：辺の数\n数値を打つと、直前の多角形の半径を変えます").arg(sides_);
}

void PolygonTool::activate() {
  resetTracking();
  reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("半径"), QString());
  host_.setStatus(prompt());
}

void PolygonTool::reset() {
  hasCentre_ = false;
  radius_ = 0.0;
  resetLock();
  host_.viewport().clearPreview();
}

void PolygonTool::cancel() {
  reset();
  host_.viewport().hideSnap();
}

void PolygonTool::mouseMove(const ToolEvent& e) {
  if (!hasCentre_) {
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    host_.setStatus(hintWith(prompt(), QStringLiteral("  [") + snapLabel(r.kind) + QStringLiteral("]") + planeHint()));
    return;
  }
  plane_ = standingPlane(e, start_);
  const snap::SnapResult r = snapAt(e, plane_.origin, plane_.plane());
  if (!r.valid()) return;
  gp_Vec v(plane_.origin, r.point);
  v -= gp_Vec(plane_.normal) * v.Dot(gp_Vec(plane_.normal));
  radius_ = v.Magnitude();
  if (radius_ > tolerance::kMinDimension) plane_.xDir = gp_Dir(v);  // first corner under the mouse
  host_.setMeasurement(QObject::tr("半径"), mm(radius_));
  host_.setStatus(QObject::tr("角の位置をクリック、または半径を入力  [%1]").arg(snapLabel(r.kind)) + planeHint());
  std::vector<gp_Pnt> corners;
  const gp_Vec x(plane_.xDir), y(plane_.yDir());
  for (int k = 0; k < sides_; ++k) {
    const double a = 2.0 * M_PI * k / sides_;
    corners.push_back(plane_.origin.Translated(radius_ * (std::cos(a) * x + std::sin(a) * y)));
  }
  auto face = radius_ > tolerance::kMinDimension ? geom::makePolygonFace(corners) : Result<TopoDS_Face>::failure("");
  host_.viewport().setPreview(face ? TopoDS_Shape(BRepTools::OuterWire(face.value())) : TopoDS_Shape());
}

void PolygonTool::mousePress(const ToolEvent& e) {
  if (!hasCentre_) {
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    if (!r.valid()) return;
    start_ = planeForStart(host_.viewport(), e.pos, r);
    start_.origin = r.point;
    plane_ = heldPlane_ ? geom::SketchPlane::fromNormal(r.point, *heldPlane_) : start_;
    hasCentre_ = true;
    lastCreated_.reset();
    return;
  }
  mouseMove(e);
  commit(radius_);
}

bool PolygonTool::keyPress(QKeyEvent* event) { return planeKey(event) || DrawingTool::keyPress(event); }

void PolygonTool::commit(double radius) {
  if (radius < tolerance::kMinDimension) return;
  auto id = host_.modeler().createRegularPolygon(plane_, radius, sides_);
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
  } else {
    lastCreated_ = id.value();
    recent_.mark(host_.modeler());
  }
  reset();
  host_.setStatus(prompt());
}

void PolygonTool::applyMeasurement(const QString& text) {
  const QString t = text.trimmed();
  if (t.endsWith(QLatin1Char('s'), Qt::CaseInsensitive)) {
    bool ok = false;
    const int n = t.chopped(1).trimmed().toInt(&ok);
    if (!ok || n < 3 || n > 256) {
      host_.reportError(QObject::tr("辺の数は 3〜256 で入力します（例: 8s）"));
      return;
    }
    sides_ = n;
    if (!hasCentre_ && lastCreated_ && recent_.fresh(host_.modeler())) {
      const Status s = recent_.revise(host_.modeler(), [&] { return host_.modeler().setParameter(*lastCreated_, "sides", n); });
      if (!s) host_.reportError(QString::fromStdString(s.message()));
    }
    host_.setStatus(prompt());
    return;
  }
  const auto value = units::parseLength(t.toStdString());
  if (!value || *value <= 0) {
    host_.reportError(QObject::tr("半径を解釈できません: %1").arg(text));
    return;
  }
  if (hasCentre_) {
    commit(*value);
    return;
  }
  if (lastCreated_ && recent_.fresh(host_.modeler())) {
    const Status s = recent_.revise(host_.modeler(), [&] { return host_.modeler().setParameter(*lastCreated_, "radius", *value); });
    if (!s) host_.reportError(QString::fromStdString(s.message()));
    return;
  }
  host_.reportError(QObject::tr("多角形の中心をクリックしてから半径を入力します"));
}

// --- Rectangle --------------------------------------------------------------------

QString RectangleTool::name() const { return QObject::tr("矩形"); }
QCursor RectangleTool::cursor() const { return toolCursor(CursorKind::Rectangle); }

void RectangleTool::activate() {
  resetTracking();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("寸法 (幅,奥行)"), QString());
  host_.setStatus(QObject::tr("最初の角をクリック、または位置を X,Y で入力して Enter"));
}

void RectangleTool::cancel() {
  reset();
  host_.viewport().hideSnap();
}

void RectangleTool::reset() {
  hasCorner_ = false;
  u_ = v_ = 0.0;
  planeLock_.reset();
  resetLock();
  host_.viewport().clearPreview();
}

geom::SketchPlane RectangleTool::planeFor(const ToolEvent& e) {
  if (planeLock_) {
    return start_.normal.IsParallel(*planeLock_, 1e-9) ? start_ : geom::SketchPlane::fromNormal(start_.origin, *planeLock_);
  }
  // A point of the model (a corner, an edge, a guide through a tracked
  // point) beside the corner in an upright axis plane: the rectangle stands
  // up to it. Face points do not count (a wall behind the ground would
  // tip every rectangle drawn in front of it).
  const snap::SnapResult r = snapAt(e, start_.origin, std::nullopt);
  using K = snap::SnapKind;
  const bool model = r.kind == K::Endpoint || r.kind == K::Midpoint || r.kind == K::OnEdge ||
                     r.kind == K::Origin || r.kind == K::Intersection || r.kind == K::FromPoint;
  if (!model) return start_;
  const gp_Vec d(start_.origin, r.point);
  if (std::abs(d.Dot(gp_Vec(start_.normal))) < tolerance::kMinDimension) return start_;
  // The axis plane the corner and the point nearly share (a corner clicked
  // in free space is never exactly in line); the point is projected onto it.
  const gp_Dir axes[] = {redAxis(host_), greenAxis(host_), gp::DZ()};
  double size[3];
  for (int i = 0; i < 3; ++i) size[i] = std::abs(d.Dot(gp_Vec(axes[i])));
  const int least = static_cast<int>(std::min_element(size, size + 3) - size);
  const double others = std::min(size[(least + 1) % 3], size[(least + 2) % 3]);
  if (others < tolerance::kMinDimension || size[least] > 0.25 * others) return start_;
  return geom::SketchPlane::fromNormal(start_.origin, axes[least]);
}

void RectangleTool::mouseMove(const ToolEvent& e) {
  if (!hasCorner_) {
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    host_.setStatus(QObject::tr("クリック：最初の角　X,Y：位置　矢印キー：面の向き  [%1]\n位置は X,Y の数字でも入れられます。矢印キーで、描く面の向きを固定します").arg(snapLabel(r.kind)));
    return;
  }
  plane_ = planeFor(e);
  const snap::SnapResult r = snapAt(e, plane_.origin, plane_.plane());
  if (!r.valid()) return;
  plane_.toLocal(r.point, u_, v_);
  // Lane modeltools1 (SketchUp): in free space, nearly as deep as wide is a square, and is said by the cursor.
  const bool freePoint = r.kind == snap::SnapKind::WorkPlane || r.kind == snap::SnapKind::OnFace;
  bool square = false;
  if (freePoint && std::abs(u_) > tolerance::kMinDimension && std::abs(v_) > tolerance::kMinDimension) {
    const double v = v_ < 0 ? -std::abs(u_) : std::abs(u_);
    const snap::ScreenPoint here = host_.viewport().project(plane_.toWorld(u_, v_));
    const snap::ScreenPoint there = host_.viewport().project(plane_.toWorld(u_, v));
    if (std::hypot(here.x - there.x, here.y - there.y) < 6.0) {
      square = true;
      v_ = v;
      snap::SnapResult shown = r;
      shown.point = plane_.toWorld(u_, v_);
      host_.viewport().showSnap(shown, plane_.origin, QObject::tr("正方形"));
    }
  }
  host_.setMeasurement(QObject::tr("寸法 (幅,奥行)"), mm(std::abs(u_)) + QStringLiteral(", ") +
                                                        mm(std::abs(v_)));
  const QString lock = planeLock_ ? QObject::tr("（面の向きを固定中、↓で解除）") : QString();
  host_.setStatus(QObject::tr("対角の点をクリック、または寸法を入力して Enter  [%1]")
                      .arg(square ? QObject::tr("正方形") : snapLabel(r.kind)) + lock + lockSuffix());
  auto face = geom::makeRectangleFace(plane_, u_, v_);
  host_.viewport().setPreview(face ? TopoDS_Shape(face.value()) : TopoDS_Shape());
}

void RectangleTool::mousePress(const ToolEvent& e) {
  if (!hasCorner_) {
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    if (!r.valid()) return;
    start_ = planeForStart(host_.viewport(), e.pos, r);
    // C9-1 段4: on a level plane the rectangle runs along the work axis.
    if (start_.normal.IsParallel(gp::DZ(), 1e-9)) start_.xDir = redAxis(host_);
    plane_ = planeLock_ ? geom::SketchPlane::fromNormal(r.point, *planeLock_) : start_;
    hasCorner_ = true;
    lastCreated_.reset();
    return;
  }
  mouseMove(e);
  commit(u_, v_);
}

bool RectangleTool::keyPress(QKeyEvent* event) {
  // Like SketchUp: the arrow keys hold the rectangle to the plane across
  // that axis (→ red, ← green, ↑ blue); again or ↓ lets go.
  std::optional<gp_Dir> axis;
  switch (event->key()) {
    case Qt::Key_Right: axis = redAxis(host_); break;
    case Qt::Key_Left: axis = greenAxis(host_); break;
    case Qt::Key_Up: axis = gp::DZ(); break;
    case Qt::Key_Down: break;
    default: return DrawingTool::keyPress(event);
  }
  if (event->isAutoRepeat()) return true;
  if (!axis || (planeLock_ && planeLock_->IsParallel(*axis, 1e-9))) {
    planeLock_.reset();
  } else {
    planeLock_ = axis;
  }
  refresh();
  return true;
}

void RectangleTool::commit(double u, double v) {
  if (std::abs(u) < tolerance::kMinDimension || std::abs(v) < tolerance::kMinDimension) return;
  // The cursor's way (u_, v_ until reset; a typed size may differ).
  shownU_ = (std::abs(u_) > 1e-9 ? u_ : u) < 0 ? -1.0 : 1.0;
  shownV_ = (std::abs(v_) > 1e-9 ? v_ : v) < 0 ? -1.0 : 1.0;
  auto id = host_.modeler().createRectangle(plane_, u, v);
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
  } else {
    lastCreated_ = id.value();
    recent_.mark(host_.modeler());
  }
  reset();
  host_.setStatus(QObject::tr("クリック：最初の角　数値：直前の矩形を直す\n次の角の位置は [X,Y] と入力します"));
}

// Lane guidefix1 (docs/lanes/guide2.md 不具合 13): the first corner by numbers, [X,Y] of the model (as SketchUp's), or X,Y
// alone while there is no rectangle just drawn whose size they would be.
bool RectangleTool::cornerAt(const QString& text) {
  static const QRegularExpression brackets(QStringLiteral("^\\s*\\[(.*)\\]?\\s*$"));
  const auto m = brackets.match(text);
  if (hasCorner_ || (!m.hasMatch() && lastCreated_ && recent_.fresh(host_.modeler()))) return false;
  QString inside = m.hasMatch() ? m.captured(1) : text;
  inside.remove(QLatin1Char(']'));
  const auto at = units::parseLengthSlots(inside.toStdString());
  const gp_Pln plane = host_.viewport().constructionPlane();
  if (!at || at->size() != 2 || !(*at)[0] || !(*at)[1]) {
    host_.reportError(QObject::tr("最初の角の位置は X,Y の形で入力します（例 1820,0）: %1").arg(text));
    return true;
  }
  if (!plane.Axis().Direction().IsParallel(gp::DZ(), 1e-9)) {
    host_.reportError(QObject::tr("角の位置を数字で決められるのは、平面を見ている時です。立面では角をクリックします"));
    return true;
  }
  start_ = geom::SketchPlane::fromNormal(gp_Pnt(*(*at)[0], *(*at)[1], plane.Location().Z()), gp::DZ());
  start_.xDir = redAxis(host_);
  plane_ = planeLock_ ? geom::SketchPlane::fromNormal(start_.origin, *planeLock_) : start_;
  hasCorner_ = true;
  lastCreated_.reset();
  u_ = v_ = 0.0;
  host_.setMeasurement(QObject::tr("寸法 (幅,奥行)"), QString());
  host_.setStatus(QObject::tr("最初の角 X %1, Y %2。幅,奥行 と Enter、または対角をクリック")
                      .arg(mm(*(*at)[0]), mm(*(*at)[1])));
  return true;
}

void RectangleTool::applyMeasurement(const QString& text) {
  if (cornerAt(text)) return;
  // "3000,1000", or one side only ("3000," / ",1500": the other stays as
  // it is). A negative value turns that side the other way round.
  const auto sides = units::parseLengthSlots(text.toStdString());
  if (!sides || sides->size() != 2) {
    host_.reportError(QObject::tr("「幅,奥行」の形式で入力します（片方だけなら 3000, や ,1500）: %1").arg(text));
    return;
  }
  for (const auto& v : *sides) {
    if (v && std::abs(*v) < tolerance::kMinDimension) {
      host_.reportError(QObject::tr("寸法を 0 にはできません: %1").arg(text));
      return;
    }
  }
  // The side as typed, along the way it goes now (u: drawn or current).
  auto side = [](const std::optional<double>& typed, double now) {
    if (!typed) return now;
    return now < 0 ? -*typed : *typed;
  };
  if (hasCorner_) {
    const double w = side((*sides)[0], u_), h = side((*sides)[1], v_);
    if (std::abs(w) < tolerance::kMinDimension || std::abs(h) < tolerance::kMinDimension) {
      host_.reportError(QObject::tr("もう一方の寸法も入力するか、カーソルで示します: %1").arg(text));
      return;
    }
    commit(w, h);
    // Lane trialwalk1: a site of 13 m by 13.5 m typed in a view of a few metres: its edges were all outside.
    if (lastCreated_ && host_.modeler().document().find(*lastCreated_) && host_.viewport().fitWhenOutOfView(*lastCreated_))
      host_.setStatus(QObject::tr("矩形を作りました。画面に入らない大きさなので、全体が見えるようにしました（次の角は [X,Y] と入力）"));
    return;
  }
  // Re-edit the rectangle that was just drawn (parametric, keeps the corner).
  if (lastCreated_ && recent_.fresh(host_.modeler())) {
    const doc::Object* o = host_.modeler().document().find(*lastCreated_);
    const auto* r = o ? std::get_if<doc::RectangleProfile>(&o->recipe.base) : nullptr;
    if (r) {
      // From the way the rectangle was drawn, not its current sign (typing
      // the same negative size twice must not flip it back).
      const double newW = (*sides)[0] ? shownU_ * *(*sides)[0] : r->width;
      const double newH = (*sides)[1] ? shownV_ * *(*sides)[1] : r->height;
      const Status s = recent_.revise(host_.modeler(), [&] {
        Status t = host_.modeler().setParameter(*lastCreated_, "width", newW);
        if (t) t = host_.modeler().setParameter(*lastCreated_, "height", newH);
        return t;
      });
      if (!s) host_.reportError(QString::fromStdString(s.message()));
      else host_.viewport().fitWhenOutOfView(*lastCreated_);
      return;
    }
  }
  host_.reportError(QObject::tr("最初の角をクリックしてから寸法を入力します"));
}

// --- Rotated rectangle ---------------------------------------------------------------

QString RotatedRectangleTool::name() const { return QObject::tr("回転矩形"); }
QCursor RotatedRectangleTool::cursor() const { return toolCursor(CursorKind::RotatedRectangle); }

void RotatedRectangleTool::activate() {
  resetTracking();
  reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("長さ"), QString());
  host_.setStatus(QObject::tr("最初の角をクリック"));
}

void RotatedRectangleTool::reset() {
  stage_ = Stage::Corner;
  resetLock();
  host_.viewport().clearPreview();
}

void RotatedRectangleTool::cancel() {
  reset();
  host_.viewport().hideSnap();
}

bool RotatedRectangleTool::stepBack() {
  // Esc: one step back (the last click taken back).
  if (stage_ == Stage::Corner) return false;
  stage_ = stage_ == Stage::Across ? Stage::Side : Stage::Corner;
  host_.viewport().clearPreview();
  refresh();
  return true;
}

std::optional<gp_Pln> RotatedRectangleTool::workingPlane() const {
  if (stage_ == Stage::Corner) return std::nullopt;
  return gp_Pln(start_.origin, start_.normal);
}

std::optional<geom::SketchPlane> RotatedRectangleTool::planeTo(const gp_Pnt& p, double* height) const {
  const gp_Vec side(corner_, end_);
  if (side.Magnitude() < tolerance::kMinDimension) return std::nullopt;
  const gp_Dir x(side);
  gp_Vec across(corner_, p);
  across -= gp_Vec(x) * across.Dot(gp_Vec(x));
  if (across.Magnitude() < tolerance::kMinDimension) return std::nullopt;
  geom::SketchPlane plane;
  plane.origin = corner_;
  plane.xDir = x;
  plane.normal = gp_Dir(gp_Vec(x).Crossed(across));
  if (height) *height = across.Magnitude();
  return plane;
}

void RotatedRectangleTool::mouseMove(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  switch (stage_) {
    case Stage::Corner: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      host_.setStatus(QObject::tr("最初の角をクリック  [%1]").arg(snapLabel(r.kind)));
      return;
    }
    case Stage::Side: {
      const snap::SnapResult r = snapAt(e, corner_, start_.plane());
      if (!r.valid()) return;
      cursor_ = r.point;
      host_.setMeasurement(QObject::tr("長さ"), mm(corner_.Distance(cursor_)));
      if (corner_.Distance(cursor_) > tolerance::kMinDimension) {
        vp.setPreview(BRepBuilderAPI_MakeEdge(corner_, cursor_).Edge());
      }
      host_.setStatus(QObject::tr("1 辺目の終わりをクリック、または長さを入力  [%1]").arg(snapLabel(r.kind)) + lockSuffix());
      return;
    }
    case Stage::Across: {
      // A point of the model tilts it; otherwise it lies on the start plane
      // (or, when the first side leaves it, the upright plane through it).
      snap::SnapResult r = snapAt(e, end_, std::nullopt);
      using K = snap::SnapKind;
      const bool model = r.kind == K::Endpoint || r.kind == K::Midpoint || r.kind == K::OnEdge ||
                         r.kind == K::Origin || r.kind == K::Intersection || r.kind == K::FromPoint;
      if (!model) {
        const gp_Vec side(corner_, end_);
        gp_Pln held = start_.plane();
        if (std::abs(side.Dot(gp_Vec(start_.normal))) > 1e-6 * side.Magnitude()) {
          const gp_Vec n = side.Crossed(gp_Vec(start_.normal));
          if (n.Magnitude() > 1e-9) held = gp_Pln(corner_, gp_Dir(n));
        }
        r = snapAt(e, end_, held);
      }
      if (!r.valid()) return;
      cursor_ = r.point;
      double height = 0.0;
      const auto plane = planeTo(cursor_, &height);
      host_.setMeasurement(QObject::tr("長さ"), mm(height));
      auto face = plane ? geom::makeRectangleFace(*plane, corner_.Distance(end_), height)
                        : Result<TopoDS_Face>::failure("");
      vp.setPreview(face ? TopoDS_Shape(face.value()) : TopoDS_Shape());
      host_.setStatus(QObject::tr("もう一方の辺の向きをクリック、または長さを入力  [%1]").arg(snapLabel(r.kind)) +
                      lockSuffix());
      return;
    }
  }
}

void RotatedRectangleTool::mousePress(const ToolEvent& e) {
  switch (stage_) {
    case Stage::Corner: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      if (!r.valid()) return;
      corner_ = r.point;
      start_ = planeForStart(host_.viewport(), e.pos, r);
      stage_ = Stage::Side;
      return;
    }
    case Stage::Side:
      mouseMove(e);
      if (corner_.Distance(cursor_) < tolerance::kMinDimension) return;
      end_ = cursor_;
      stage_ = Stage::Across;
      resetLock();
      return;
    case Stage::Across: {
      mouseMove(e);
      double height = 0.0;
      if (const auto plane = planeTo(cursor_, &height)) commit(*plane, height);
      return;
    }
  }
}

void RotatedRectangleTool::commit(const geom::SketchPlane& plane, double height) {
  auto id = host_.modeler().createRectangle(plane, corner_.Distance(end_), height);
  if (!id) {
    host_.reportError(QString::fromStdString(id.error()));
    return;
  }
  reset();
  host_.setStatus(QObject::tr("最初の角をクリック"));
}

void RotatedRectangleTool::applyMeasurement(const QString& text) {
  const auto length = units::parseLength(text.toStdString());
  if (!length || *length <= tolerance::kMinDimension) {
    host_.reportError(QObject::tr("長さを解釈できません（正の値）: %1").arg(text));
    return;
  }
  if (stage_ == Stage::Side) {
    if (corner_.Distance(cursor_) < 1e-9) {
      host_.reportError(QObject::tr("マウスで向きを示してから長さを入力します"));
      return;
    }
    end_ = corner_.Translated(gp_Vec(gp_Dir(gp_Vec(corner_, cursor_))) * *length);
    stage_ = Stage::Across;
    resetLock();
    host_.viewport().clearPreview();
    return;
  }
  if (stage_ == Stage::Across) {
    double shown = 0.0;
    const auto plane = planeTo(cursor_, &shown);
    if (!plane) {
      host_.reportError(QObject::tr("マウスでもう一方の辺の向きを示してから長さを入力します"));
      return;
    }
    commit(*plane, *length);
    return;
  }
  host_.reportError(QObject::tr("最初の角をクリックしてから長さを入力します"));
}

// --- Push/Pull --------------------------------------------------------------------

QString PushPullTool::name() const { return QObject::tr("プッシュ/プル"); }
QCursor PushPullTool::cursor() const { return toolCursor(CursorKind::PushPull); }

void PushPullTool::activate() {
  keepStart_ = false;
  preselected_.reset();
  host_.viewport().setPickMode(PickMode::Faces);
  host_.setMeasurement(QObject::tr("距離"), QString());
  // PULL-01: one face selected first: it is the one pushed / pulled when a
  // distance is typed (or it is clicked as usual).
  const auto elements = host_.elementSelection();
  if (elements.size() == 1 && elements.front().type == TopAbs_FACE) {
    const TopoDS_Shape face = host_.viewport().elementShape(elements.front());
    if (!face.IsNull()) {
      GProp_GProps props;
      BRepGProp::SurfaceProperties(face, props);
      preselected_ = Preselected{elements.front().objectId, TopoDS::Face(face), props.CentreOfMass()};
      host_.setStatus(QObject::tr("選んだ面を押し出します。距離を入力して Enter、または面をクリック") + keepSuffix());
      return;
    }
  }
  host_.setStatus(QObject::tr("押し出す面をクリック（数値入力で直前の操作を変更）") + keepSuffix());
}

QString PushPullTool::keepSuffix() const {
  return keepStart_ ? QObject::tr("［開始面を残す: 開いた形状では別の体積に / Ctrl で切替］")
                    : QObject::tr("（Ctrl で開始面を残す）");
}

bool PushPullTool::keyPress(QKeyEvent* event) {
  if (event->key() != Qt::Key_Control || event->isAutoRepeat()) return false;
  keepStart_ = !keepStart_;
  host_.setStatus((dragging_ ? QObject::tr("クリックで確定、または距離を入力して Enter")
                             : QObject::tr("押し出す面をクリック（数値入力で直前の操作を変更）")) +
                  keepSuffix());
  return true;
}

void PushPullTool::cancel() {
  preselected_.reset();
  reset();
}

void PushPullTool::reset() {
  dragging_ = false;
  distance_ = 0.0;
  face_.Nullify();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
  host_.viewport().setPickMode(PickMode::Faces);
}

void PushPullTool::mouseMove(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  if (!dragging_) {
    const auto pick = vp.pickFace(e.pos);
    host_.setStatus((pick ? QObject::tr("クリックして押し出し開始（押したまま引いて離しても同じ）")
                          : QObject::tr("押し出す面をクリック（数値入力で直前の操作を変更）")) + keepSuffix());
    return;
  }
  // Distance along the face normal, optionally inferred from geometry.
  const snap::SnapResult s = vp.snap(e.pos, std::nullopt, std::nullopt, std::nullopt);
  gp_Pnt target;
  // Geometry points only count when they actually give a height (points on
  // the face's own plane would snap the distance to zero).
  const bool pointSnap =
      (s.kind == snap::SnapKind::Endpoint || s.kind == snap::SnapKind::Midpoint || s.kind == snap::SnapKind::OnEdge ||
       s.kind == snap::SnapKind::Intersection || s.kind == snap::SnapKind::Center) &&
      std::abs(gp_Vec(origin_, s.point).Dot(gp_Vec(normal_))) > tolerance::kMinDimension;
  if (pointSnap) {
    target = s.point;
    vp.showSnap(s, std::nullopt);
  } else {
    target = snap::closestPointOnLineToRay(origin_, normal_, vp.rayAt(e.pos));
    vp.hideSnap();
  }
  distance_ = gp_Vec(origin_, target).Dot(gp_Vec(normal_));
  host_.setMeasurement(QObject::tr("距離"), mm(distance_));
  host_.setStatus(QObject::tr("クリックで確定、または距離を入力して Enter") +
                  (pointSnap ? QStringLiteral("  [") + snapLabel(s.kind) + QStringLiteral("]")
                             : QString()) +
                  keepSuffix());
  ++previewGeneration_;
  if (std::abs(distance_) > tolerance::kMinDimension && curved_) {
    // At once: the face itself moved out along its normal (its offset
    // surface, cheap), so dragging stays smooth.
    TopoDS_Shape quick;
    try {
      Handle(Geom_Surface) surface = BRep_Tool::Surface(face_);
      const double d = face_.Orientation() == TopAbs_REVERSED ? -distance_ : distance_;
      double u0, u1, v0, v1;
      BRepTools::UVBounds(face_, u0, u1, v0, v1);
      BRepBuilderAPI_MakeFace moved(new Geom_OffsetSurface(surface, d), u0, u1, v0, v1, 1e-6);
      if (moved.IsDone()) quick = moved.Face();
    } catch (const Standard_Failure&) {
    }
    vp.setPreview(quick, true);
    // Once the mouse rests: the whole solid as the push / pull will leave it.
    if (!slowPreview_) {
      const std::uint64_t generation = previewGeneration_;
      QTimer::singleShot(250, &vp, [this, generation] { showCurvedResult(generation); });
    }
  } else if (std::abs(distance_) > tolerance::kMinDimension) {
    BRepPrimAPI_MakePrism prism(face_, gp_Vec(normal_) * distance_, Standard_True);
    vp.setPreview(prism.IsDone() ? prism.Shape() : TopoDS_Shape(), true);
  } else {
    vp.clearPreview();
  }
}

void PushPullTool::showCurvedResult(std::uint64_t generation) {
  if (!dragging_ || !curved_ || generation != previewGeneration_) return;  // moved on since
  const doc::Object* o = host_.modeler().document().find(objectId_);
  if (!o) return;
  QElapsedTimer took;
  took.start();
  // One part of a divided cylinder moves on its own (as committed), else the face.
  const TopoDS_Shape shape = host_.modeler().document().worldShape(*o);
  Result<TopoDS_Shape> moved = Result<TopoDS_Shape>::failure("");
  try {
    moved = curvedPart_ ? geom::pushPullCurvedPart(shape, face_, distance_)
                        : geom::offsetSolidFace(shape, face_, distance_);
  } catch (const Standard_Failure&) {
  }
  if (moved) host_.viewport().setPreview(moved.value(), true);
  // Too heavy to follow the mouse: only the face for the rest of this drag.
  if (took.elapsed() > 700) slowPreview_ = true;
}

void PushPullTool::mousePress(const ToolEvent& e) {
  if (dragging_) {
    mouseMove(e);
    commit(distance_);
    return;
  }
  const auto pick = host_.viewport().pickFace(e.pos);
  if (!pick) return;
  if (!beginOn(pick->objectId, pick->face, pick->point)) return;
  dragging_ = true;
  host_.viewport().clearHover();
  host_.viewport().setPickMode(PickMode::None);
}

bool PushPullTool::beginOn(const doc::ObjectId& id, const TopoDS_Face& face, const gp_Pnt& point) {
  auto normal = geom::planarFaceNormal(face);
  curved_ = !normal;
  // Curved faces (cylinders, swept/lofted surfaces) move along their
  // normal at the picked point.
  if (!normal) normal = geom::faceNormalAt(face, point);
  if (!normal) return false;
  objectId_ = id;
  face_ = face;
  origin_ = point;
  normal_ = *normal;
  distance_ = 0.0;
  // One part of a divided curved surface (another face on the same
  // surface): only it moves, as Modeler::pushPull does.
  curvedPart_ = false;
  if (curved_) {
    if (const doc::Object* o = host_.modeler().document().find(objectId_)) {
      const TopoDS_Shape world = host_.modeler().document().worldShape(*o);  // where face_ is
      for (TopExp_Explorer ex(world, TopAbs_FACE); ex.More() && !curvedPart_; ex.Next()) {
        const TopoDS_Face other = TopoDS::Face(ex.Current());
        curvedPart_ = other.TShape() != face_.TShape() && geom::sameSurface(other, face_);
      }
    }
  }
  slowPreview_ = false;
  return true;
}

void PushPullTool::commit(double distance) {
  if (std::abs(distance) < tolerance::kMinDimension) {
    reset();
    return;
  }
  doc::Modeler& m = host_.modeler();
  auto before = m.parameters(objectId_);
  auto result = m.pushPull(objectId_, face_, distance, keepStart_);
  if (!result) {
    host_.reportError(QObject::tr("プッシュ/プルに失敗しました: %1")
                          .arg(QString::fromStdString(result.error())));
    reset();
    return;
  }
  double base = 0.0;
  for (const auto& p : before) {
    if (p.key == result->parameterKey) base = p.value;
  }
  double after = base;
  // The result may be a different object (profile merged into a host solid).
  for (const auto& p : m.parameters(result->id)) {
    if (p.key == result->parameterKey) after = p.value;
  }
  lastDistance_ = distance;
  // Typed values are measured along the drag direction.
  last_ = LastPush{result->id, result->parameterKey, base, (after - base) / std::abs(distance)};
  // docs/lanes/corners.md: a wall's end, side or top (it stays a wall): a typed value pushes the
  // same face again from where it was; say what went with it.
  const bool wall = result->parameterKey.rfind("wall.", 0) == 0;
  if (wall) last_->sign = distance < 0 ? -1.0 : 1.0;
  lastWallFace_ = wall ? face_ : TopoDS_Face();
  const QString joined = wall ? joinFollowText(m.lastJoinFollow()) : QString();
  recent_.mark(host_.modeler());
  reset();
  host_.setMeasurement(QObject::tr("距離"), mm(distance));
  if (!joined.isEmpty()) host_.setStatus(joined);
}

bool PushPullTool::mouseDoubleClick(const ToolEvent&) {
  // The first click of the double-click already started a drag on the face.
  if (!dragging_ || !lastDistance_ || std::abs(distance_) > tolerance::kMinDimension) return false;
  commit(*lastDistance_);
  return true;
}

void PushPullTool::applyMeasurement(const QString& text) {
  const auto value = parseOne(text);
  if (!value) {
    host_.reportError(QObject::tr("距離を解釈できません: %1").arg(text));
    return;
  }
  if (dragging_) {
    commit(distance_ < -tolerance::kMinDimension ? -*value : *value);
    return;
  }
  if (preselected_) {
    const Preselected p = *preselected_;
    preselected_.reset();
    if (beginOn(p.object, p.face, p.centre)) {
      commit(*value);
      return;
    }
  }
  if (last_ && recent_.fresh(host_.modeler()) && !lastWallFace_.IsNull()) {
    // A wall's face: the push taken back and made again by the typed distance.
    const Status s = recent_.replace(host_.modeler(), [&] {
      const auto again = host_.modeler().pushPull(last_->id, lastWallFace_, last_->sign * *value, false);
      return again ? Status::success() : Status::failure(again.error());
    });
    if (!s) host_.reportError(QString::fromStdString(s.message()));
    else if (const QString joined = joinFollowText(host_.modeler().lastJoinFollow()); !joined.isEmpty()) host_.setStatus(joined);
    return;
  }
  if (last_ && recent_.fresh(host_.modeler())) {
    const Status s = recent_.revise(host_.modeler(), [&] {
      return host_.modeler().setParameter(last_->id, last_->key, last_->base + last_->sign * *value);
    });
    if (!s) host_.reportError(QString::fromStdString(s.message()));
    return;
  }
  host_.reportError(QObject::tr("面をクリックしてから距離を入力します"));
}

// --- Arrays -------------------------------------------------------------------------

std::optional<ArrayRequest> parseArrayRequest(const QString& text) {
  static const QRegularExpression multiply(QStringLiteral("^\\s*(?:[xX*]\\s*(\\d+)|(\\d+)\\s*[xX*])\\s*$"));
  static const QRegularExpression divide(QStringLiteral("^\\s*(?:/\\s*(\\d+)|(\\d+)\\s*/)\\s*$"));
  for (const auto& [re, isDivide] : {std::pair{&multiply, false}, std::pair{&divide, true}}) {
    const QRegularExpressionMatch m = re->match(text);
    if (!m.hasMatch()) continue;
    const QString digits = m.captured(1).isEmpty() ? m.captured(2) : m.captured(1);
    const int n = digits.toInt();
    if (n < 1 || n > 10000) return std::nullopt;
    return ArrayRequest{isDivide, n};
  }
  return std::nullopt;
}

// --- Move / Rotate shared ------------------------------------------------------------

namespace {
// Lane modeltools1: nothing selected: what is under the cursor at this editing level is, as a click with Move takes it.
bool takeUnderCursor(ToolHost& host, const QPoint& pos) {
  if (!host.selection().empty() || !host.elementSelection().empty()) return false;  // (faces or edges chosen: theirs to say)
  Viewport& vp = host.viewport();
  vp.setPickMode(PickMode::Objects);
  const auto picked = vp.pickObject(pos);
  vp.setPickMode(PickMode::None);
  if (!picked) return false;
  const doc::ObjectId addressed = addressedIn(host.modeler().document(), *picked, host.editingGroup());
  const doc::Object* o = addressed.empty() ? nullptr : host.modeler().document().find(addressed);
  if (!o || o->locked) return false;
  host.setSelection({addressed});
  return true;
}
}  // namespace

void TransformTool::captureTargets() {
  targets_ = host_.selection();
  edgeTargets_.clear();
  elementTargets_.clear();
  for (const doc::DeleteTarget& t : host_.selectionTargets()) {
    if (t.whole) continue;
    elementTargets_.push_back(t);
  }
  if (elementTargets_.empty()) return;
  // Some objects partly: the whole ones go along as whole targets.
  std::vector<doc::ObjectId> whole;
  for (const doc::DeleteTarget& t : host_.selectionTargets()) {
    if (t.whole) whole.push_back(t.id);
  }
  for (const doc::ObjectId& id : whole) elementTargets_.push_back(doc::DeleteTarget{id, true, {}, {}});
  const bool edgesOnly = std::all_of(elementTargets_.begin(), elementTargets_.end(), [](const doc::DeleteTarget& t) {
    return !t.whole && t.faces.empty();
  });
  if (edgesOnly) {
    for (const doc::DeleteTarget& t : elementTargets_) edgeTargets_.insert(edgeTargets_.end(), t.edges.begin(), t.edges.end());
  }
}

bool TransformTool::keyPress(QKeyEvent* event) {
  if (event->key() == Qt::Key_Control && !event->isAutoRepeat()) {
    copy_ = !copy_;
    copyToggled();
    refresh();
    return true;
  }
  return DrawingTool::keyPress(event);
}

QString TransformTool::copySuffix() const {
  return copy_ ? QObject::tr("［コピー］") : QObject::tr("（Ctrl でコピー）");
}

void TransformTool::showGhost(const gp_Trsf& delta, std::function<QString(bool)> status) {
  ghostDelta_ = delta;
  ghostStatus_ = std::move(status);
  TopoDS_Shape along;
  if (copy_) follow_.stop();
  else along = follow_.at(host_.modeler(), targets_, delta).value_or(TopoDS_Shape());
  host_.viewport().setGhost(targets_, delta, along);
  const QString whole = copy_ ? QString() : wholeFrameNote();  // lane wallmove1
  host_.setStatus((whole.isEmpty() ? QString() : whole + QStringLiteral(" ｜ ")) + ghostStatus_(!along.IsNull()));
}

QString TransformTool::wholeFrameNote() const {
  const doc::Document& d = host_.modeler().document();
  for (const doc::ObjectId& id : targets_) {
    const doc::Object* o = d.find(id);
    const auto* group = o ? std::get_if<doc::GroupNode>(&o->recipe.base) : nullptr;
    if (group && !group->constructionFrame.empty())
      return QObject::tr("架構「%1」をまるごと%2します（柱・梁・筋かいの全部。壁・床・屋根は一緒に動きません）").arg(QString::fromStdString(o->name), name());
  }
  return {};
}

bool TransformTool::commit(const gp_Trsf& delta, int count) {
  doc::Modeler& m = host_.modeler();
  const BusyCursor busy(m.document());  // lane guispeed1
  if (copy_) follow_.stop();
  else follow_.settle(delta);
  joinNote_.clear();
  recent_.begin(m);  // a copy landing on what is there records nothing
  if (copy_ && !elementTargets_.empty()) {
    // Just the selected faces / edges (the faces / solids they belong to
    // stay as they are): edges alone as lines that may divide faces,
    // otherwise the elements as faces and lines of their own.
    auto created = !edgeTargets_.empty() ? m.copyEdges(edgeTargets_, delta, count)
                                         : m.copyElements(elementTargets_, delta, count);
    if (!created) {
      host_.reportError(QString::fromStdString(created.error()));
      last_.reset();
      return false;
    }
    host_.setSelection(created.value());
  } else if (!elementTargets_.empty()) {
    // Faces / edges of an object picked on their own are not the object.
    host_.reportError(QObject::tr("選んだ面・辺だけを%1することはできません（Ctrl でコピー、全体はトリプルクリックで選択）")
                          .arg(name()));
    last_.reset();
    return false;
  } else if (copy_) {
    auto created = m.copy(targets_, delta, count);
    if (!created) {
      host_.reportError(QString::fromStdString(created.error()));
      last_.reset();
      return false;
    }
    host_.setSelection(created.value());
  } else {
    const Status s = m.transform(targets_, delta, name().toStdString());
    if (!s) {
      host_.reportError(QString::fromStdString(s.message()));
      last_.reset();
      return false;
    }
    // Walls joined to the moved ones: say what happened to them.
    joinNote_ = joinFollowText(m.lastJoinFollow());
    if (const QString whole = wholeFrameNote(); !whole.isEmpty())  // lane wallmove1
      joinNote_ = whole + QObject::tr("。壁を動かすつもりだった時は Ctrl+Z で戻します") + (joinNote_.isEmpty() ? QString() : QStringLiteral(" ｜ ") + joinNote_);
    if (!joinNote_.isEmpty()) host_.setStatus(joinNote_);
  }
  last_ = Last{targets_, edgeTargets_, elementTargets_, delta, copy_, count};
  recent_.mark(m);
  return true;
}

bool TransformTool::canReeditLast() { return last_ && recent_.fresh(host_.modeler()); }

bool TransformTool::redoLast(const gp_Trsf& delta, int count) {
  if (!canReeditLast()) return false;
  const Last previous = *last_;
  const Status replaced = recent_.replace(host_.modeler(), [&] {
    targets_ = previous.targets;
    edgeTargets_ = previous.edges;
    elementTargets_ = previous.elements;
    copy_ = previous.copy;
    if (commit(delta, count)) return Status::success();
    last_ = previous;  // the original comes back
    return Status::failure("");
  });
  copy_ = false;
  return replaced.ok();
}

// --- Move ------------------------------------------------------------------------------

QString MoveTool::name() const { return QObject::tr("移動"); }
QCursor MoveTool::cursor() const { return toolCursor(CursorKind::Move); }

void MoveTool::activate() {
  resetTracking();
  resetState();
  host_.viewport().setPickMode(PickMode::Objects);
  host_.setMeasurement(QObject::tr("距離"), QString());
  host_.setStatus(hintWith(QObject::tr("クリック：基点　Alt+クリック：角・辺・面をつかむ\n"
                                       "何も選んでいない時は、クリックした物を動かします。穴の内側の面・ふちなら、開口だけを動かします\n"
                                       "Alt+クリックでは、角・辺・面をつかんで形を変えます"),
                           copySuffix()));
}

void MoveTool::resetState() {
  follow_.stop();
  moving_ = false;
  stretch_.reset();
  corners_.reset();
  if (opening_) frameFollow_.clear(host_.viewport());  // lane guide2
  opening_.reset();
  planCursor_.reset();
  copy_ = false;
  wallsFreely_ = false;
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

void MoveTool::cancel() { resetState(); }

std::optional<gp_Dir> MoveTool::squareTo() const {
  if (targets_.empty() || !elementTargets_.empty() || !edgeTargets_.empty()) return std::nullopt;
  const doc::Document& document = host_.modeler().document();
  std::optional<gp_Dir> along;
  for (const doc::ObjectId& id : targets_) {
    const doc::Object* o = document.find(id);
    const auto line = o ? doc::Modeler::wallReferenceLine(document, *o) : std::nullopt;
    if (!line || line->first.Distance(line->second) < tolerance::kMinDimension) return std::nullopt;
    const gp_Dir d(gp_Vec(line->first, line->second));
    if (along && !along->IsParallel(d, 1e-6)) return std::nullopt;
    along = d;
  }
  return gp_Dir(-along->Y(), along->X(), 0);
}

void MoveTool::mouseMove(const ToolEvent& e) {
  if (!moving_) {
    const auto pointed = host_.viewport().pickObject(e.pos);
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    // Pointing at a wall with openings, nothing selected: say how an opening is grabbed.
    bool hint = false;
    if (pointed && host_.selection().empty()) {
      const doc::Modeler& m = host_.modeler();
      if (hintFor_ != *pointed || hintSequence_ != m.document().sequence()) {
        hintFor_ = *pointed;
        hintSequence_ = m.document().sequence();
        const auto list = m.openings(*pointed);
        hintOpenings_ = list && !list->empty();
      }
      hint = hintOpenings_;
    }
    host_.setStatus(QObject::tr("基点をクリック  [%1]").arg(snapLabel(r.kind)) +
                    (hint ? QObject::tr("（穴の内側の面かふちをクリックすると、開口だけを動かせます）") : QString()) + copySuffix());
    return;
  }
  // Reshaping often goes up (a roof edge): an axis lock then wins over the
  // ground-parallel plane the move is otherwise held to.
  const bool free = corners_ && locked_;
  std::optional<gp_Pln> held = free ? std::nullopt : std::optional<gp_Pln>(gp_Pln(base_, gp::DZ()));
  if (opening_) {
    // In the wall's face; seen edge-on (a plan) the ground plane, whose part along the wall counts.
    const bool edgeOn =
        std::abs(gp_Vec(host_.viewport().viewDirection()).Dot(gp_Vec(opening_->normal))) < 0.1;
    if (!edgeOn) held = gp_Pln(base_, opening_->normal);
  }
  if (opening_ && copy_ && edgeOnPlan()) {
    const snap::Ray ray = host_.viewport().rayAt(e.pos);
    planCursor_.reset();
    if (std::abs(ray.direction.Z()) > 1e-9)
      planCursor_ = ray.origin.Translated(gp_Vec(ray.direction) * ((base_.Z() - ray.origin.Z()) / ray.direction.Z()));
  }
  const snap::SnapResult r = snapAt(e, base_, held);
  if (!r.valid()) return;
  current_ = r.point;
  if (opening_) {
    const gp_Vec d = openingDelta();
    host_.setMeasurement(QObject::tr("距離"), mm(d.Magnitude()));
    const QString keys = locked_ && locked_->IsParallel(gp::DZ(), 1e-9) ? QObject::tr("（上下に固定中。↑で壁沿いに戻す、↓で面内を自由に）")
                         : locked_ ? QObject::tr("（壁沿いに固定中。↑で上下、↓で面内を自由に）")
                                   : QObject::tr("（面内を自由に。←→で壁沿い、↑で上下）");
    if (d.Magnitude() <= tolerance::kMinDimension) {
      host_.viewport().clearPreview();
      frameFollow_.clear(host_.viewport());
      host_.setStatus((copy_ ? QObject::tr("開口 %1 をコピー［コピー］: 置く先をクリック、または距離を入力")
                             : QObject::tr("開口 %1 を移動: 動かす先をクリック、または距離を入力（Ctrl でコピー）"))
                          .arg(opening_->index) + keys);
      return;
    }
    gp_Trsf t;
    t.SetTranslation(d);
    host_.viewport().setPreview(opening_->box.Moved(TopLoc_Location(t)), true);
    if (copy_ && edgeOnPlan()) {
      // In a plan, over another wall: the copy goes into that wall (docs/119).
      const auto other = planCursor_ ? host_.modeler().wallAt(*planCursor_) : std::nullopt;
      if (other && *other != opening_->host) {
        frameFollow_.clear(host_.viewport());
        host_.setStatus(QObject::tr("開口 %1 を %2 へコピー［コピー］: クリックで、この位置を真ん中にあけます（同じ腰高）")
                            .arg(opening_->index)
                            .arg(objectName(host_, *other)) + keys);
        return;
      }
    }
    const QString along = frameFollow_.show(host_.viewport(), host_.modeler(), opening_->host, opening_->index, copy_, [&](doc::Modeler::OpeningInfo& o) {
      const gp_Vec inFace = gp_Vec(opening_->along) * d.Dot(gp_Vec(opening_->along)) + gp_Vec(gp::DZ()) * d.Z();
      o.center.Translate(inFace), o.bottom += d.Z();
    });
    if (copy_) {
      host_.setStatus(QObject::tr("開口 %1 をコピー［コピー］: クリックで確定、または距離を入力。続けて「*3」で同じ間隔に 3 つ（左端から %2 ／ 腰高 %3）  [%4]")
                          .arg(opening_->index)
                          .arg(mm(opening_->offset + d.Dot(gp_Vec(opening_->along))), mm(opening_->sill + d.Z()),
                               snapLabel(r.kind)) + along + keys);
      return;
    }
    const Status possible = host_.modeler().canMoveOpening(opening_->host, opening_->index, d);
    if (possible) {
      host_.setStatus(QObject::tr("開口 %1 を移動: クリックで確定、または距離を入力（左端から %2 ／ 腰高 %3）  [%4]")
                          .arg(opening_->index)
                          .arg(mm(opening_->offset + d.Dot(gp_Vec(opening_->along))), mm(opening_->sill + d.Z()),
                               snapLabel(r.kind)) + along + keys);
    } else {
      host_.setStatus(QObject::tr("ここには動かせません: %1").arg(userMessage(QString::fromStdString(possible.message()))) + keys);
    }
    return;
  }
  if (copy_ && !elementTargets_.empty() && edgeTargets_.empty()) {
    // Copying selected faces (and edges): the copies follow the cursor.
    const gp_Vec d(base_, current_);
    host_.setMeasurement(QObject::tr("距離"), mm(d.Magnitude()));
    if (d.Magnitude() > tolerance::kMinDimension) {
      {
        gp_Trsf t;
        t.SetTranslation(d);
        previewPartsCopy(t);
      }
    } else {
      host_.viewport().clearPreview();
    }
    host_.setStatus(QObject::tr("選んだ面・辺をコピー: クリックで確定、または距離を入力  [%1]").arg(snapLabel(r.kind)) +
                    lockSuffix() + copySuffix());
    return;
  }
  if (stretch_ && stretchSideways()) {
    // Sideways: the face's corners move, the faces round it follow.
    const gp_Vec d(base_, current_);
    host_.setMeasurement(QObject::tr("距離"), mm(d.Magnitude()));
    const doc::Object* o = host_.modeler().document().find(stretch_->first);
    auto moved = o ? geom::moveVertices(host_.modeler().document().worldShape(*o), stretchCorners_, d, true)
                   : Result<TopoDS_Shape>::failure("");
    if (moved) {
      host_.viewport().setPreview(moved.value(), true);
      host_.setStatus(QObject::tr("面を横へ移動 クリック：決める　数値：距離（まわりの面もついてくる）") + lockSuffix());
    } else {
      host_.viewport().clearPreview();
      host_.setStatus(QObject::tr("ここには動かせません: %1").arg(userMessage(QString::fromStdString(moved.error()))) +
                      lockSuffix());
    }
    return;
  }
  if (stretch_) {
    // Preview the slab the face sweeps through.
    const double d = gp_Vec(base_, current_).Dot(gp_Vec(stretchNormal_));
    host_.setMeasurement(QObject::tr("距離"), mm(d));
    host_.setStatus(QObject::tr("面を移動（伸縮） クリック：決める　数値：距離　↓：横へも\n↓ で面の向き（法線）の固定を外すと、横へも動かせます"));
    if (std::abs(d) > tolerance::kMinDimension) {
      BRepPrimAPI_MakePrism prism(stretch_->second, gp_Vec(stretchNormal_) * d, Standard_True);
      host_.viewport().setPreview(prism.IsDone() ? prism.Shape() : TopoDS_Shape(), true);
    } else {
      host_.viewport().clearPreview();
    }
    return;
  }
  if (copy_ && !edgeTargets_.empty()) {
    // Copying selected edges: the copies follow the cursor.
    const gp_Vec d(base_, current_);
    host_.setMeasurement(QObject::tr("距離"), mm(d.Magnitude()));
    if (d.Magnitude() > tolerance::kMinDimension) {
      {
        gp_Trsf t;
        t.SetTranslation(d);
        previewPartsCopy(t);
      }
    } else {
      host_.viewport().clearPreview();
    }
    host_.setStatus(QObject::tr("選んだ辺 %1 本をコピー: クリックで確定、または距離を入力  [%2]")
                        .arg(edgeTargets_.size())
                        .arg(snapLabel(r.kind)) + lockSuffix() + copySuffix());
    return;
  }
  if (corners_) {
    const gp_Vec d(base_, current_);
    host_.setMeasurement(QObject::tr("距離"), mm(d.Magnitude()));
    const doc::Object* o = host_.modeler().document().find(corners_->object);
    if (!o || d.Magnitude() <= tolerance::kMinDimension) {
      host_.viewport().clearPreview();
      return;
    }
    // Preview the reshaped shape; say why when it cannot be done.
    const TopoDS_Shape shape = host_.modeler().document().worldShape(*o);
    auto moved = geom::moveVertices(shape, corners_->points, d, /*autofold=*/true);
    if (moved) {
      host_.viewport().setPreview(moved.value(), true);
      // Autofold: say when faces are divided to stay flat.
      int before = 0, after = 0;
      for (TopExp_Explorer f(shape, TopAbs_FACE); f.More(); f.Next()) ++before;
      for (TopExp_Explorer f(moved.value(), TopAbs_FACE); f.More(); f.Next()) ++after;
      const QString folds = after > before ? QObject::tr("（平らに保つため面を %1 枚に分けます）").arg(after - before + 1)
                                           : QString();
      host_.setStatus(QObject::tr("%1を移動: クリックで確定、または距離を入力  [%2]")
                          .arg(corners_->what, snapLabel(r.kind)) + folds + lockSuffix());
    } else {
      host_.viewport().clearPreview();
      host_.setStatus(QObject::tr("ここには動かせません: %1").arg(userMessage(QString::fromStdString(moved.error()))) +
                      lockSuffix());
    }
    return;
  }
  QString square;
  if (!locked_ && !copy_)
    if (const auto normal = squareTo()) {
      const gp_Vec d(base_, current_);
      const double across = d.Dot(gp_Vec(*normal)), aside = (d - gp_Vec(*normal) * across).Magnitude();
      if (aside > 0.05 && aside < std::abs(across) * std::tan(15.0 * M_PI / 180.0)) {
        if (!wallsFreely_) current_ = base_.Translated(gp_Vec(*normal) * across);
        square = wallsFreely_ ? QObject::tr("  壁沿いにも %1 ずれます（↓：壁に直角に）").arg(mm(aside)) : QObject::tr("  壁に直角に動かします（↓：斜めにも）");
      }
    }
  gp_Trsf delta;
  delta.SetTranslation(gp_Vec(base_, current_));
  // Lane modeler-c: the walls (floors, beams, roofs) that go along are shown as they would be.
  host_.setMeasurement(QObject::tr("距離"), QString::number(base_.Distance(current_), 'f', 1));
  showGhost(delta, [this, square, snapped = snapLabel(r.kind)](bool along) {
    return QObject::tr("移動先をクリック、または距離を入力  [%1]").arg(snapped) + square +
           (along ? QObject::tr("  つながっている壁も付いて来ます（影の形）") : QString()) + lockSuffix() + copySuffix();
  });
}

bool MoveTool::edgeOnPlan() const {
  // A plan: the opening's wall seen edge-on (as when moving it, the ground plane is used).
  return opening_ && std::abs(gp_Vec(host_.viewport().viewDirection()).Dot(gp_Vec(opening_->normal))) < 0.1;
}

gp_Vec MoveTool::openingDelta() const {
  if (!opening_) return gp_Vec();
  const gp_Vec d(base_, current_);
  const gp_Vec along(opening_->along);
  return along * d.Dot(along) + gp_Vec(gp::DZ()) * d.Z();
}

std::optional<MoveTool::OpeningGrab> MoveTool::openingAt(const ToolEvent& e) {
  if (e.modifiers & Qt::AltModifier) return std::nullopt;
  const doc::Modeler& m = host_.modeler();
  // The one face selected, or with nothing selected what is under the cursor: a face inside
  // the hole, or an edge of one (those faces are narrow on screen: the click often lands on
  // the hole's outline).
  std::optional<ElementRef> element;
  std::vector<ElementRef> faces;
  const auto elements = host_.elementSelection();
  if (elements.size() == 1 && host_.wholeSelection().empty()) {
    element = elements.front();
    if (element->type == TopAbs_FACE) faces = {*element};
  } else if (elements.empty() && host_.selection().empty()) {
    element = host_.viewport().elementAt(e.pos);
    if (element) {
      for (const ElementRef& beside : element->type == TopAbs_FACE ? std::vector<ElementRef>{*element}
                                                                  : host_.viewport().withNeighbours(*element))
        if (beside.type == TopAbs_FACE) faces.push_back(beside);
    }
  }
  doc::ObjectId hostId;
  std::optional<std::size_t> index;
  // Lane gui3: the whole hole selected (a click on a door / window in a plan or 3D) is that opening too.
  if (elements.size() > 1)
    if (const auto chosen = selectedOpeningOf(host_)) hostId = chosen->first, index = chosen->second;
  if (element && !faces.empty() &&
      addressedIn(m.document(), element->objectId, host_.editingGroup()) == element->objectId) {
    for (const ElementRef& candidate : faces) {
      const TopoDS_Shape face = host_.viewport().elementShape(candidate);
      if (!face.IsNull()) index = m.openingOfFace(element->objectId, TopoDS::Face(face));
      if (index) break;
    }
    if (index) hostId = element->objectId;
  }
  // In a plan (docs/114): the opening whose place in the plan is under the cursor.
  if (!index && elements.empty() && host_.selection().empty()) {
    if (const auto under = planOpeningAt(host_, e.pos)) hostId = under->first, index = under->second;
  }
  if (!index) return std::nullopt;
  const auto list = m.openings(hostId);
  if (!list) return std::nullopt;
  for (const doc::Modeler::OpeningInfo& o : *list) {
    if (o.index != *index || std::abs(o.normal.Z()) > 1e-6) continue;
    OpeningGrab grab;
    grab.host = hostId;
    grab.index = o.index;
    grab.normal = o.normal;
    grab.along = gp::DZ().Crossed(o.normal);
    grab.offset = o.offset;
    grab.sill = o.sill;
    geom::SketchPlane plane;
    plane.normal = o.normal;
    plane.xDir = grab.along;
    plane.origin = o.center.Translated(gp_Vec(grab.along) * (-o.along / 2));
    plane.origin.SetZ(o.bottom);
    const auto outline = geom::makeRectangleFace(plane, o.along, o.height);
    if (outline && o.depth > tolerance::kMinDimension) {
      BRepPrimAPI_MakePrism prism(outline.value(), gp_Vec(o.normal) * -o.depth);
      grab.box = prism.IsDone() ? prism.Shape() : TopoDS_Shape(outline.value());
    } else if (outline) {
      grab.box = outline.value();
    }
    return grab;
  }
  return std::nullopt;
}

bool MoveTool::keyPress(QKeyEvent* event) {
  if (!opening_ && moving_ && !locked_ && event->key() == Qt::Key_Down && !event->isAutoRepeat() && squareTo()) {  // lane blankwalk4
    wallsFreely_ = !wallsFreely_;
    refresh();
    return true;
  }
  if (!opening_ || !moving_) return TransformTool::keyPress(event);
  switch (event->key()) {
    case Qt::Key_Up:
      if (event->isAutoRepeat()) return true;
      locked_ = locked_ && locked_->IsParallel(gp::DZ(), 1e-9) ? opening_->along : gp::DZ();
      break;
    case Qt::Key_Left:
    case Qt::Key_Right:
      if (event->isAutoRepeat()) return true;
      locked_ = opening_->along;
      break;
    case Qt::Key_Down:
      if (event->isAutoRepeat()) return true;
      locked_.reset();
      break;
    case Qt::Key_Control:
      if (event->isAutoRepeat()) return true;
      copy_ = !copy_;  // docs/110: the same opening, again where it is put
      refresh();
      return true;
    case Qt::Key_Shift:
      return true;  // the direction is the wall's: nothing to hold
    default:
      return TransformTool::keyPress(event);
  }
  shiftLock_ = false;
  refresh();
  return true;
}

void MoveTool::finish() {
  if (opening_) {
    const gp_Vec d = openingDelta();
    // In a plan, over another wall: into that wall, centred where clicked (docs/119).
    const auto other = copy_ && edgeOnPlan() && planCursor_ ? host_.modeler().wallAt(*planCursor_) : std::nullopt;
    const bool intoOther = other && *other != opening_->host;
    if (intoOther || d.Magnitude() > tolerance::kMinDimension) {
      doc::Modeler& m = host_.modeler();
      recent_.begin(m);
      if (intoOther) {
        const auto made = m.copyOpening(opening_->host, opening_->index, gp_Vec(planCursor_->XYZ()), *other);
        if (made) {
          recent_.mark(m);
          lastOpening_.reset();
          host_.setStatus(QObject::tr("開口 %1 を %2 にコピーしました（同じ大きさ・建具・腰高）").arg(opening_->index).arg(objectName(host_, *other)));
        } else {
          host_.reportError(QObject::tr("開口をコピーできませんでした: %1").arg(userMessage(QString::fromStdString(made.error()))));
        }
      } else if (copy_) {
        const auto made = m.copyOpening(opening_->host, opening_->index, d);
        if (made) {
          recent_.mark(m);
          lastOpening_ = LastOpening{opening_->host, opening_->index, gp_Dir(d), true, d.Magnitude()};
          host_.setStatus(QObject::tr("開口 %1 をコピーしました（同じ大きさ・建具。続けて「*3」で同じ間隔に増やせます）").arg(opening_->index));
        } else {
          host_.reportError(QObject::tr("開口をコピーできませんでした: %1").arg(userMessage(QString::fromStdString(made.error()))));
        }
      } else {
        const Status s = m.moveOpening(opening_->host, opening_->index, d);
        if (s) {
          recent_.mark(m);
          lastOpening_ = LastOpening{opening_->host, opening_->index, gp_Dir(d)};
        } else {
          host_.reportError(QObject::tr("開口を動かせませんでした: %1").arg(QString::fromStdString(s.message())));
        }
      }
      host_.setSelection({});  // face indices change with the shape
    }
    last_.reset();
    resetState();
    host_.viewport().setPickMode(PickMode::Objects);
    return;
  }
  if ((corners_ || stretch_) && copy_ && !elementTargets_.empty()) {
    // Ctrl: the selected faces / edges are copied, the shape is not
    // reshaped or stretched.
    corners_.reset();
    stretch_.reset();
  }
  if (corners_) {
    const gp_Vec d(base_, current_);
    if (d.Magnitude() > tolerance::kMinDimension) {
      const Status s = host_.modeler().moveVertices(corners_->object, corners_->points, d);
      if (!s) host_.reportError(QObject::tr("形を変えられませんでした: %1").arg(QString::fromStdString(s.message())));
      host_.setSelection({});  // face / edge indices change with the shape
    }
    last_.reset();
    resetState();
    host_.viewport().setPickMode(PickMode::Objects);
    return;
  }
  if (stretch_ && stretchSideways()) {
    const gp_Vec d(base_, current_);
    const Status s = host_.modeler().moveVertices(stretch_->first, stretchCorners_, d);
    if (!s) host_.reportError(QObject::tr("面を移動できませんでした: %1").arg(QString::fromStdString(s.message())));
    host_.setSelection({});  // face indices change with the shape
    last_.reset();
  } else if (stretch_) {
    const double d = gp_Vec(base_, current_).Dot(gp_Vec(stretchNormal_));
    if (std::abs(d) > tolerance::kMinDimension) {
      auto result = host_.modeler().pushPull(stretch_->first, stretch_->second, d);
      if (!result) {
        host_.reportError(QObject::tr("面を移動できませんでした: %1").arg(QString::fromStdString(result.error())));
      }
      // Face indices change with the topology: drop the stale face selection.
      host_.setSelection({});
    }
    last_.reset();
  } else {
    gp_Trsf delta;
    delta.SetTranslation(gp_Vec(base_, current_));
    if (base_.Distance(current_) > tolerance::kMinDimension && commit(delta)) {
      if (!takenByClick_.empty()) takenByClick_ = host_.selection();  // a copy made is what is selected now
      reference_ = gp_Vec(base_, current_);
      referenceSign_ = typedSign_;
      divided_ = false;
    }
  }
  resetState();
  host_.viewport().setPickMode(PickMode::Objects);
}

bool MoveTool::stretchSideways() const {
  if (!stretch_ || copy_) return false;
  const gp_Vec d(base_, current_);
  const gp_Vec side = d - gp_Vec(stretchNormal_) * d.Dot(gp_Vec(stretchNormal_));
  return side.Magnitude() > tolerance::kMinDimension;
}

void MoveTool::copyToggled() {
  // A face being moved along its normal: a copy of it goes anywhere.
  if (stretch_ && !elementTargets_.empty()) {
    if (copy_) {
      resetLock();
    } else {
      locked_ = stretchNormal_;
    }
  }
}

void TransformTool::previewPartsCopy(const gp_Trsf& t) {
  TopoDS_Compound copies;
  BRep_Builder builder;
  builder.MakeCompound(copies);
  const doc::Document& document = host_.modeler().document();
  for (const TopoDS_Edge& e : edgeTargets_) builder.Add(copies, e.Moved(TopLoc_Location(t)));
  if (edgeTargets_.empty()) {
    for (const doc::DeleteTarget& target : elementTargets_) {
      if (target.whole) {
        for (const doc::ObjectId& id : document.subtree(target.id)) {
          const doc::Object* o = document.find(id);
          if (o && !o->isContainer() && !o->shape.IsNull()) builder.Add(copies, document.worldShape(*o).Moved(TopLoc_Location(t)));
        }
        continue;
      }
      for (const TopoDS_Face& f : target.faces) builder.Add(copies, f.Moved(TopLoc_Location(t)));
      for (const TopoDS_Edge& e : target.edges) builder.Add(copies, e.Moved(TopLoc_Location(t)));
    }
  }
  host_.viewport().setPreview(copies, false);
}

bool MoveTool::grabCorners(const ToolEvent& e) {
  const doc::Document& document = host_.modeler().document();
  auto reshapeable = [&](const doc::ObjectId& id) {
    const doc::Object* o = document.find(id);
    return o && (o->kind() == doc::ObjectKind::Solid || o->kind() == doc::ObjectKind::Face ||
                 o->kind() == doc::ObjectKind::Shell);
  };
  auto cornersOf = [](const TopoDS_Shape& s, std::vector<gp_Pnt>& out) {
    for (TopExp_Explorer v(s, TopAbs_VERTEX); v.More(); v.Next()) {
      const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
      if (std::none_of(out.begin(), out.end(), [&](const gp_Pnt& q) { return q.Distance(p) < 1e-6; })) out.push_back(p);
    }
  };
  const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
  if (!r.valid()) return false;
  Corners grabbed;
  if (e.modifiers & Qt::AltModifier) {
    // What is under the cursor: a corner (endpoint snap), else the edge or face.
    host_.viewport().setPickMode(PickMode::Elements);
    const auto element = host_.viewport().pickElement(e.pos);
    host_.viewport().setPickMode(PickMode::Objects);
    if (!element || !reshapeable(element->objectId)) return false;
    // Only shapes lying right in the edited context (not inside a group or
    // component there, not outside the edited group).
    if (addressedIn(document, element->objectId, host_.editingGroup()) != element->objectId) {
      host_.reportError(QObject::tr("この角・辺は今の編集階層にないので動かせません（グループはダブルクリックで開いてから）"));
      return true;  // handled: nothing grabbed
    }
    grabbed.object = element->objectId;
    const TopoDS_Shape picked = host_.viewport().elementShape(*element);
    const bool straight = element->type == TopAbs_EDGE && !picked.IsNull() && picked.ShapeType() == TopAbs_EDGE &&
                          BRepAdaptor_Curve(TopoDS::Edge(picked)).GetType() == GeomAbs_Line;
    if (r.kind == snap::SnapKind::Endpoint) {
      grabbed.points = {r.point};
      grabbed.what = QObject::tr("角");
    } else if (straight && r.kind == snap::SnapKind::OnEdge && geom::onStraightEdge(picked, r.point, 1e-3)) {
      // Lane trimedit (G-D): a point inside the edge (not its middle, which takes the whole edge): a corner is
      // made there and moves (the owner's 点を打って move).
      grabbed.points = {r.point};
      grabbed.what = QObject::tr("辺の途中の点");
    } else {
      cornersOf(host_.viewport().elementShape(*element), grabbed.points);
      grabbed.what = element->type == TopAbs_EDGE ? QObject::tr("辺") : QObject::tr("面");
    }
  } else {
    // Selected edges (and faces) of one object: their corners.
    const auto elements = host_.elementSelection();
    const bool anyEdge = std::any_of(elements.begin(), elements.end(),
                                     [](const ElementRef& el) { return el.type == TopAbs_EDGE; });
    if (elements.empty() || (!anyEdge && elements.size() < 2)) return false;
    grabbed.object = elements.front().objectId;
    for (const ElementRef& el : elements) {
      if (el.objectId != grabbed.object) return false;
      cornersOf(host_.viewport().elementShape(el), grabbed.points);
    }
    if (!reshapeable(grabbed.object)) return false;
    grabbed.what = elements.size() == 1 ? QObject::tr("辺") : QObject::tr("選んだ %1 要素").arg(elements.size());
  }
  if (grabbed.points.empty()) return false;
  corners_ = std::move(grabbed);
  base_ = current_ = r.point;
  last_ = {};  // the grabbed point itself must not stay sticky
  moving_ = true;
  host_.viewport().clearHover();
  host_.viewport().setPickMode(PickMode::None);
  return true;
}

// Lane modeltools1: with nothing selected each click takes what is under it; what the last click took stays selected (its
// sizes in the panel), but does not go along when another thing is clicked.
void MoveTool::letGoOfTheLast(const ToolEvent& e) {
  if (takenByClick_.empty()) return;
  const bool still = host_.selection() == takenByClick_ && host_.elementSelection().empty();
  if (!still) {
    takenByClick_.clear();
    return;
  }
  // A hole of the wall just moved: the opening is meant, as it is with nothing selected.
  if (takenByClick_.size() == 1) {
    const auto holes = host_.modeler().openings(takenByClick_.front());
    if (holes && !holes->empty()) {
      const std::vector<doc::ObjectId> wall = takenByClick_;
      host_.setSelection({});
      if (openingAt(e)) {
        takenByClick_.clear();
        return;
      }
      host_.setSelection(wall);
    }
  }
  auto picked = host_.viewport().pickObject(e.pos);
  if (!picked) return;  // a base point in free space: the same one again
  if (const auto wall = planWallOverFrame(host_, e, *picked)) picked = wall;  // lane wallmove1
  const doc::ObjectId addressed = addressedIn(host_.modeler().document(), *picked, host_.editingGroup());
  if (addressed.empty() || std::find(takenByClick_.begin(), takenByClick_.end(), addressed) != takenByClick_.end()) return;
  takenByClick_.clear();
  host_.setSelection({});
}

// Lane wallmove1 (docs/lanes/compare2.md §2 2): a wall picked by one click is held as all its faces and edges: read as corners to
// reshape, the wall selected first and then moved was refused (「ソリッドが閉じなくなる」). All of a thing is the thing.
void MoveTool::wholesAsObjects() {
  const auto elements = host_.elementSelection();
  if (elements.size() < 2) return;
  std::vector<doc::ObjectId> ids = host_.wholeSelection();
  std::vector<std::pair<doc::ObjectId, std::size_t>> counts;
  for (const ElementRef& el : elements) {
    const auto it = std::find_if(counts.begin(), counts.end(), [&](const auto& c) { return c.first == el.objectId; });
    if (it == counts.end()) counts.push_back({el.objectId, 1});
    else ++it->second;
  }
  for (const auto& [id, count] : counts) {
    const auto all = host_.viewport().allElements(id);
    if (count < all.size() || std::any_of(all.begin(), all.end(), [&](const ElementRef& el) { return std::find(elements.begin(), elements.end(), el) == elements.end(); }))
      return;  // a part of it: its faces and corners are meant
    ids.push_back(id);
  }
  host_.setSelection(ids);
}

void MoveTool::mousePress(const ToolEvent& e) {
  if (!moving_) {
    letGoOfTheLast(e);
    if (!(e.modifiers & Qt::AltModifier)) wholesAsObjects();
    // Faces / edges selected on their own: what a Ctrl copy copies
    // (ARR-01, SEL-01); the owners are not moved or copied whole.
    captureTargets();
    lastOpening_.reset();
    // Lane gui3 (hands-on report 3-1): a door / window selected (its hole's faces) is moved as the opening, never by
    // its hole's corners (that reshaped the wall: it was a wall no longer and its openings were lost).
    if (!selectedOpeningOf(host_) && grabCorners(e)) return;
    // A face inside an opening of a wall stands for the opening: it moves within the wall.
    if (auto grabbed = openingAt(e)) {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      if (!r.valid()) return;
      opening_ = std::move(grabbed);
      elementTargets_.clear();
      edgeTargets_.clear();
      copy_ = false;
      locked_ = opening_->along;  // along the wall: the sill stays where it is
      shiftLock_ = false;
      base_ = current_ = r.point;
      last_.reset();
      moving_ = true;
      host_.viewport().clearHover();
      host_.viewport().setPickMode(PickMode::None);
      return;
    }
    // A single selected face of a solid or profile: stretch along its normal.
    const auto elements = host_.elementSelection();
    if (elements.size() == 1 && elements.front().type == TopAbs_FACE) {
      const TopoDS_Shape face = host_.viewport().elementShape(elements.front());
      const doc::Object* owner = host_.modeler().document().find(elements.front().objectId);
      const auto normal = face.IsNull() ? std::nullopt : geom::planarFaceNormal(TopoDS::Face(face));
      // Only a flat face with straight sides is dragged by its corners. A
      // face on its own, or one with a curved outline (a cylinder's top),
      // takes the whole object along, moved or copied like any object.
      bool straight = !face.IsNull();
      for (TopExp_Explorer ex(face, TopAbs_EDGE); straight && ex.More(); ex.Next()) {
        straight = BRepAdaptor_Curve(TopoDS::Edge(ex.Current())).GetType() == GeomAbs_Line;
      }
      if (owner && (owner->kind() == doc::ObjectKind::Face || !normal || !straight) &&
          addressedIn(host_.modeler().document(), owner->id, host_.editingGroup()) == owner->id) {
        elementTargets_.clear();
        edgeTargets_.clear();
        host_.setSelection({owner->id});
      } else if (owner && normal && straight && owner->kind() == doc::ObjectKind::Solid) {
        const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
        if (!r.valid()) return;
        stretch_ = std::make_pair(owner->id, TopoDS::Face(face));
        stretchNormal_ = *normal;
        stretchCorners_.clear();
        for (TopExp_Explorer v(face, TopAbs_VERTEX); v.More(); v.Next()) {
          const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
          if (std::none_of(stretchCorners_.begin(), stretchCorners_.end(), [&](const gp_Pnt& q) { return q.Distance(p) < 1e-6; })) {
            stretchCorners_.push_back(p);
          }
        }
        locked_ = *normal;  // movement constrained to the face normal
        base_ = current_ = r.point;
        moving_ = true;
        host_.viewport().clearHover();
        host_.viewport().setPickMode(PickMode::None);
        return;
      }
    }
    targets_ = host_.selection();
    if (targets_.empty()) {
      if (auto picked = host_.viewport().pickObject(e.pos)) {
        if (const auto wall = planWallOverFrame(host_, e, *picked)) picked = wall;  // lane wallmove1
        // What a click selects at this editing level (UX-03): inside a
        // group being edited, its child holding the picked shape; outside
        // it, nothing (leave the group first).
        const doc::ObjectId addressed = addressedIn(host_.modeler().document(), *picked, host_.editingGroup());
        if (addressed.empty()) {
          host_.reportError(QObject::tr("編集中のグループの外にある物は動かせません（Esc でグループの編集を終えてから）"));
          return;
        }
        targets_ = {addressed};
        host_.setSelection(targets_);
        takenByClick_ = targets_;
      }
    }
    if (targets_.empty()) {
      host_.reportError(QObject::tr("移動する対象を選択します"));
      return;
    }
    const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
    if (!r.valid()) return;
    base_ = current_ = r.point;
    moving_ = true;
    host_.viewport().clearHover();
    host_.viewport().setPickMode(PickMode::None);
    return;
  }
  mouseMove(e);
  joinNote_.clear();
  finish();
  host_.setStatus((joinNote_.isEmpty() ? QString() : joinNote_ + QStringLiteral(" ｜ ")) +
                  QObject::tr("基点をクリック（数値で距離変更、コピー後は x3 で配列・/3 で等分割）"));
}

void MoveTool::applyMeasurement(const QString& text) {
  if (moving_) {
    if (writesAPoint(text)) {
      if (opening_ || stretch_) {
        host_.reportError(QObject::tr("開口と面は、向きを示してから距離で動かします: %1").arg(text));
        return;
      }
      const auto to = pointWritten(text, base_);
      if (!to || to->Distance(base_) < tolerance::kMinDimension) {
        host_.reportError(QObject::tr("動かす先は [X,Y,Z]（基点の行き先）か <X,Y,Z>（動かす量）で入れます: %1").arg(text));
        return;
      }
      current_ = *to;
      finish();
      return;
    }
    const auto length = units::parseLength(text.toStdString());
    if (!length || std::abs(*length) < tolerance::kMinDimension) {
      host_.reportError(QObject::tr("距離を解釈できません: %1（動かす量なら <X,Y,Z>、基点の行き先なら [X,Y,Z]）").arg(text));
      return;
    }
    if (opening_) {
      const gp_Vec d = openingDelta();
      if (d.Magnitude() < 1e-9) {
        host_.reportError(QObject::tr("マウスで方向を示してから距離を入力します"));
        return;
      }
      current_ = base_.Translated(gp_Vec(gp_Dir(d)) * *length);
      finish();
      return;
    }
    if (stretch_ && !stretchSideways()) {
      const double d = gp_Vec(base_, current_).Dot(gp_Vec(stretchNormal_));
      current_ = base_.Translated(gp_Vec(stretchNormal_) * (d < 0 ? -*length : *length));
      finish();
      return;
    }
    if (base_.Distance(current_) < 1e-9) {
      host_.reportError(QObject::tr("マウスで方向を示してから距離を入力します"));
      return;
    }
    // docs/254: a direction within half a degree of an axis is that axis (the mouse's point carries
    // the pixel's rounding: a move typed along the red axis went 0.05 mm up as well).
    gp_Dir along(gp_Vec(base_, current_));
    for (const gp_Dir& axis : {gp::DX(), gp::DY(), gp::DZ(), redAxis(host_), greenAxis(host_)})
      if (std::abs(along.Dot(axis)) > std::cos(0.5 * M_PI / 180.0)) along = along.Dot(axis) > 0 ? axis : axis.Reversed();
    current_ = base_.Translated(gp_Vec(along) * *length);
    typedSign_ = *length < 0 ? -1.0 : 1.0;
    finish();
    typedSign_ = 1.0;
    return;
  }
  if (lastOpening_ && recent_.fresh(host_.modeler())) {
    const LastOpening last = *lastOpening_;
    doc::Modeler& m = host_.modeler();
    if (last.copy) {
      // "*3" / "x3": that many copies at the same spacing; a distance: the copy at that distance.
      static const QRegularExpression times(QStringLiteral("^\\s*[*xX×]\\s*(\\d+)\\s*$"));
      const auto many = times.match(text);
      const int count = many.hasMatch() ? many.captured(1).toInt() : 1;
      double spacing = last.distance;
      if (!many.hasMatch()) {
        const auto length = units::parseLength(text.toStdString());
        if (!length || std::abs(*length) < tolerance::kMinDimension) {
          host_.reportError(QObject::tr("距離、または「*3」のような数を入れます: %1").arg(text));
          return;
        }
        spacing = *length;
      }
      if (count < 1 || count > 100) {
        host_.reportError(QObject::tr("コピーの数は 1〜100 です"));
        return;
      }
      // docs/262: the copies as one undo step, so that typing another count takes them all back.
      int failedAt = 0;
      const Status s = recent_.replace(m, [&]() -> Status {
        m.history().beginGroup("Copy Opening");
        for (int k = 1; k <= count; ++k) {
          const auto made = m.copyOpening(last.host, last.index, gp_Vec(last.direction) * (spacing * k));
          if (!made) {
            m.history().abortGroup();
            failedAt = k;
            return Status::failure(made.error());
          }
        }
        m.history().endGroup();
        return Status::success();
      });
      if (!s && failedAt > 1)
        host_.reportError(QObject::tr("%1 つ目のコピーが入りません（この間隔で入るのは %2 つまで）: %3")
                              .arg(failedAt).arg(failedAt - 1).arg(userMessage(QString::fromStdString(s.message()))));
      else if (!s) host_.reportError(QObject::tr("開口をコピーできませんでした: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else host_.setStatus(QObject::tr("開口 %1 を %2 つコピーしました（間隔 %3）").arg(last.index).arg(count).arg(mm(spacing)));
      return;
    }
    // The opening just moved goes that distance instead, the same way (negative: back).
    const auto length = units::parseLength(text.toStdString());
    if (!length || std::abs(*length) < tolerance::kMinDimension) {
      host_.reportError(QObject::tr("距離を解釈できません: %1").arg(text));
      return;
    }
    const Status s = recent_.replace(
        m, [&] { return m.moveOpening(last.host, last.index, gp_Vec(last.direction) * *length); });
    if (!s) host_.reportError(QObject::tr("開口を動かせませんでした: %1").arg(QString::fromStdString(s.message())));
    return;
  }
  if (!canReeditLast()) {
    host_.reportError(QObject::tr("基点をクリックしてから距離を入力します"));
    return;
  }
  // Everything is measured from the first placement the user gave
  // (reference_), never from an earlier array's result (ARR-02,
  // provisional: SketchUp's handling of a second entry is to be compared).
  if (const auto array = parseArrayRequest(text)) {
    if (!last_->copy) {
      host_.reportError(QObject::tr("配列は Ctrl でコピーしてから数量を入力します"));
      return;
    }
    gp_Trsf delta;
    // "*5": five copies at the first spacing; "/3": the first distance divided in three.
    delta.SetTranslation(array->divide ? reference_ / array->count : reference_);
    if (redoLast(delta, array->count)) {
      divided_ = array->divide;
      host_.setStatus(array->divide
                          ? QObject::tr("%1 等分しました（コピー %1 本／元を含め %2 本）").arg(array->count).arg(array->count + 1)
                          : QObject::tr("コピー %1 本（元を含め %2 本）").arg(array->count).arg(array->count + 1));
    }
    return;
  }
  // A negative distance: the other way along the same line (as while
  // moving); zero is refused (NUM-03/05).
  const auto length = units::parseLength(text.toStdString());
  if (!length || std::abs(*length) < tolerance::kMinDimension || reference_.Magnitude() < 1e-9) {
    host_.reportError(QObject::tr("距離を解釈できません: %1").arg(text));
    return;
  }
  const gp_Vec reference = gp_Vec(gp_Dir(reference_)) * (referenceSign_ * *length);
  gp_Trsf delta;
  delta.SetTranslation(divided_ ? reference / last_->count : reference);
  if (redoLast(delta, last_->count)) {
    reference_ = reference;
    referenceSign_ = *length < 0 ? -1.0 : 1.0;
  }
}

// --- Rotate ------------------------------------------------------------------------------

QString RotateTool::name() const { return QObject::tr("回転"); }
QCursor RotateTool::cursor() const { return toolCursor(CursorKind::Rotate); }

void RotateTool::activate() {
  resetTracking();
  resetState();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("角度"), QString());
  host_.setStatus((host_.selection().empty() ? QObject::tr("回す物をクリック（そこが回転の中心。面上なら面の法線まわり）")
                                             : QObject::tr("回転の中心をクリック（面上なら面の法線まわり）")) + copySuffix());
}

bool RotateTool::keyPress(QKeyEvent* event) {
  std::optional<gp_Dir> axis;
  switch (event->key()) {
    case Qt::Key_Right: axis = redAxis(host_); break;
    case Qt::Key_Left: axis = greenAxis(host_); break;
    case Qt::Key_Up: axis = gp::DZ(); break;
    case Qt::Key_Down: break;
    default: return TransformTool::keyPress(event);
  }
  if (event->isAutoRepeat()) return true;
  if (stage_ == Stage::Rotating) return true;  // the plane is set by now
  axisLock_ = (!axis || (axisLock_ && axisLock_->IsParallel(*axis, 1e-9))) ? std::nullopt : axis;
  if (stage_ == Stage::Reference) normal_ = axisLock_ ? *axisLock_ : gp::DZ();
  const QString held = axisLock_ ? QObject::tr("［回転面を固定: %1 まわり、↓で解除］")
                                       .arg(axisLock_->IsParallel(redAxis(host_), 1e-9)   ? QObject::tr("赤 (X)")
                                            : axisLock_->IsParallel(greenAxis(host_), 1e-9) ? QObject::tr("緑 (Y)")
                                                                                    : QObject::tr("青 (Z)"))
                                 : QString();
  host_.setStatus((stage_ == Stage::Center ? QObject::tr("回転の中心をクリック（面上なら面の法線まわり）")
                                           : QObject::tr("基準の方向をクリック")) +
                  held + copySuffix());
  refresh();
  return true;
}

void RotateTool::resetState() {
  follow_.stop();
  stage_ = Stage::Center;
  angle_ = 0.0;
  copy_ = false;
  axisLock_.reset();
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

void RotateTool::cancel() { resetState(); }

bool RotateTool::stepBack() {
  switch (stage_) {
    case Stage::Center: return false;
    case Stage::Reference: stage_ = Stage::Center; break;
    case Stage::Rotating:
      stage_ = Stage::Reference;
      angle_ = 0.0;
      follow_.stop();
      host_.viewport().clearPreview();
      break;
  }
  resetLock();
  if (lastEvent_) mouseMove(*lastEvent_);
  return true;
}

gp_Trsf RotateTool::rotation(double angle) const {
  gp_Trsf t;
  t.SetRotation(gp_Ax1(center_, normal_), angle);
  return t;
}

std::optional<double> RotateTool::angleAt(const gp_Pnt& p) const {
  gp_Vec v(center_, p);
  v -= gp_Vec(normal_) * v.Dot(gp_Vec(normal_));
  if (v.Magnitude() < 1e-6) return std::nullopt;
  const gp_Vec ref(reference_);
  double angle = std::atan2(ref.Crossed(v).Dot(gp_Vec(normal_)), ref.Dot(v));
  // Protractor snapping to 15 degree steps.
  const double step = M_PI / 12;
  const double snapped = std::round(angle / step) * step;
  if (std::abs(angle - snapped) < M_PI / 90) angle = snapped;
  return angle;
}

void RotateTool::mouseMove(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  switch (stage_) {
    case Stage::Center: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      host_.setStatus((host_.selection().empty() ? QObject::tr("回す物をクリック（そこが回転の中心になります）  [%1]")
                                                 : QObject::tr("回転の中心をクリック  [%1]")).arg(snapLabel(r.kind)) + copySuffix());
      return;
    }
    case Stage::Reference: {
      const snap::SnapResult r = snapAt(e, center_, gp_Pln(center_, normal_));
      if (!r.valid()) return;
      if (r.point.Distance(center_) > 1e-6) {
        vp.setPreview(BRepBuilderAPI_MakeEdge(center_, r.point).Edge());
      }
      host_.setStatus(QObject::tr("基準方向をクリック  [%1]").arg(snapLabel(r.kind)));
      return;
    }
    case Stage::Rotating: {
      const snap::SnapResult r = snapAt(e, center_, gp_Pln(center_, normal_));
      if (!r.valid()) return;
      const auto angle = angleAt(r.point);
      if (!angle) return;
      angle_ = *angle;
      host_.setMeasurement(QObject::tr("角度"), QString::number(angle_ * 180.0 / M_PI, 'f', 1));
      if (partialSelection()) {
        // Faces / edges picked on their own: their copies, as the copy
        // makes them; without Ctrl nothing is shown (they are not turned
        // on their own - the click says so).
        if (copy_) {
          previewPartsCopy(rotation(angle_));
          host_.setStatus(QObject::tr("選んだ面・辺をコピー: クリックで確定、または角度を入力") + copySuffix());
        } else {
          vp.clearPreview();
          host_.setStatus(QObject::tr("選んだ面・辺だけを回転することはできません（Ctrl でコピー）") + copySuffix());
        }
        return;
      }
      showGhost(rotation(angle_), [this](bool along) {
        return QObject::tr("クリックで確定、または角度を入力") +
               (along ? QObject::tr("  つながっている壁も付いて来ます（影の形）") : QString()) + copySuffix();
      });
      return;
    }
  }
}

void RotateTool::mousePress(const ToolEvent& e) {
  switch (stage_) {
    case Stage::Center: {
      captureTargets();
      if (targets_.empty() && takeUnderCursor(host_, e.pos)) captureTargets();  // lane modeltools1: as Move's
      if (targets_.empty()) {
        host_.reportError(QObject::tr("回す物の上をクリックします（先に選んでおけば、中心はどこでも選べます）"));
        return;
      }
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      if (!r.valid()) return;
      center_ = r.point;
      normal_ = axisLock_                                             ? *axisLock_
                : (r.kind == snap::SnapKind::OnFace && r.faceNormal) ? *r.faceNormal
                                                                      : gp::DZ();
      stage_ = Stage::Reference;
      return;
    }
    case Stage::Reference: {
      const snap::SnapResult r = snapAt(e, center_, gp_Pln(center_, normal_));
      gp_Vec v(center_, r.point);
      v -= gp_Vec(normal_) * v.Dot(gp_Vec(normal_));
      if (v.Magnitude() < 1e-6) return;
      reference_ = gp_Dir(v);
      stage_ = Stage::Rotating;
      return;
    }
    case Stage::Rotating:
      mouseMove(e);
      joinNote_.clear();
      if (std::abs(angle_) > 1e-9) {
        lastAxis_ = gp_Ax1(center_, normal_);
        lastAngle_ = referenceAngle_ = angle_;
        shownSign_ = angle_ < 0 ? -1.0 : 1.0;
        divided_ = false;
        commit(rotation(angle_));
      }
      resetState();
      // (What the walls joined to a turned wall did, docs/lanes/corners.md, stays in front.)
      host_.setStatus((joinNote_.isEmpty() ? QString() : joinNote_ + QStringLiteral(" ｜ ")) +
                      QObject::tr("回転の中心をクリック（数値で角度変更、コピー後は x4 で配列）"));
      return;
  }
}

void RotateTool::applyMeasurement(const QString& text) {
  if (stage_ == Stage::Rotating) {
    bool ok = false;
    const double degrees = text.trimmed().toDouble(&ok);
    if (!ok) {
      host_.reportError(QObject::tr("角度を解釈できません: %1").arg(text));
      return;
    }
    const double sign = angle_ < 0 ? -1.0 : 1.0;
    shownSign_ = sign;
    lastAxis_ = gp_Ax1(center_, normal_);
    lastAngle_ = referenceAngle_ = sign * degrees * M_PI / 180.0;
    divided_ = false;
    commit(rotation(lastAngle_));
    resetState();
    return;
  }
  if (!canReeditLast()) {
    host_.reportError(QObject::tr("回転してから数値を入力します"));
    return;
  }
  if (const auto array = parseArrayRequest(text)) {
    if (!last_->copy) {
      host_.reportError(QObject::tr("配列は Ctrl でコピーしたときに使えます"));
      return;
    }
    // "x4": four copies at the angle given; "/4": that angle divided in four.
    const double step = array->divide ? referenceAngle_ / array->count : referenceAngle_;
    gp_Trsf delta;
    delta.SetRotation(lastAxis_, step);
    if (redoLast(delta, array->count)) {
      lastAngle_ = step;
      divided_ = array->divide;
    }
    return;
  }
  bool ok = false;
  const double degrees = text.trimmed().toDouble(&ok);
  if (!ok || std::abs(degrees) < 1e-9) {
    host_.reportError(QObject::tr("角度を解釈できません: %1").arg(text));
    return;
  }
  // A negative angle turns the other way round (NUM-03), from the way the
  // cursor showed - not from the last typed value (that would flip back
  // and forth on the same input).
  const double reference = shownSign_ * degrees * M_PI / 180.0;
  const double step = divided_ ? reference / last_->count : reference;
  gp_Trsf delta;
  delta.SetRotation(lastAxis_, step);
  if (redoLast(delta, last_->count)) {
    lastAngle_ = step;
    referenceAngle_ = reference;
  }
}

// --- Offset ------------------------------------------------------------------------------

namespace {

// Signed distance from a point on the face plane to the outer boundary:
// negative inside the face, positive outside.
double signedBoundaryDistance(const TopoDS_Face& face, const gp_Pnt& p) {
  const TopoDS_Wire outer = BRepTools::OuterWire(face);
  BRepExtrema_DistShapeShape dist(BRepBuilderAPI_MakeVertex(p).Vertex(), outer);
  if (!dist.IsDone()) return 0.0;
  BRepClass_FaceClassifier classifier(face, p, tolerance::kLinear);
  return classifier.State() == TopAbs_IN ? -dist.Value() : dist.Value();
}

}  // namespace

QString OffsetTool::name() const { return QObject::tr("オフセット"); }
QCursor OffsetTool::cursor() const { return toolCursor(CursorKind::Offset); }

void OffsetTool::activate() {
  host_.viewport().setPickMode(PickMode::Faces);
  host_.setMeasurement(QObject::tr("オフセット距離"), QString());
  host_.setStatus(QObject::tr("クリック：オフセットする面\n立体の面なら、面の上に内側の輪郭を作ります"));
}

void OffsetTool::cancel() { reset(); }

void OffsetTool::reset() {
  dragging_ = false;
  distance_ = 0.0;
  face_.Nullify();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
  host_.viewport().setPickMode(PickMode::Faces);
}

void OffsetTool::mouseMove(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  if (!dragging_) {
    vp.pickFace(e.pos);
    return;
  }
  const snap::Ray ray = vp.rayAt(e.pos);
  const gp_Dir n = plane_.Axis().Direction();
  const double denom = gp_Vec(ray.direction).Dot(gp_Vec(n));
  if (std::abs(denom) < 1e-9) return;
  const double t = gp_Vec(ray.origin, plane_.Location()).Dot(gp_Vec(n)) / denom;
  gp_Pnt p = ray.origin.Translated(gp_Vec(ray.direction) * t);
  // Lane modeltools1: up to a point or an edge in the face's plane, when the cursor is on one (not on the outline itself).
  const snap::SnapResult s = vp.snap(e.pos, std::nullopt, std::nullopt, plane_);
  using K = snap::SnapKind;
  const bool model = (s.kind == K::Endpoint || s.kind == K::Midpoint || s.kind == K::OnEdge) &&
                     plane_.Distance(s.point) < tolerance::kMinDimension &&
                     std::abs(signedBoundaryDistance(face_, s.point)) > tolerance::kMinDimension;
  if (model) {
    p = s.point;
    vp.showSnap(s, std::nullopt);
  } else {
    vp.hideSnap();
  }
  distance_ = signedBoundaryDistance(face_, p);
  host_.setMeasurement(QObject::tr("オフセット距離"), QString::number(distance_, 'f', 1));
  auto preview = geom::offsetFace(face_, distance_);
  vp.setPreview(preview ? TopoDS_Shape(BRepTools::OuterWire(preview.value())) : TopoDS_Shape());
  host_.setStatus(QObject::tr("クリックで確定、または距離を入力（外側が正）"));
}

void OffsetTool::mousePress(const ToolEvent& e) {
  if (dragging_) {
    mouseMove(e);
    commit(distance_);
    return;
  }
  const auto pick = host_.viewport().pickFace(e.pos);
  if (!pick) return;
  const doc::Object* o = host_.modeler().document().find(pick->objectId);
  const bool usable = o && (o->kind() == doc::ObjectKind::Face || o->kind() == doc::ObjectKind::Solid);
  if (!usable || !geom::isPlanarFace(pick->face, &plane_)) {
    host_.reportError(QObject::tr("オフセットできるのは平らな面です"));
    return;
  }
  objectId_ = pick->objectId;
  face_ = pick->face;
  distance_ = 0.0;
  dragging_ = true;
  pressedAt_ = e.pos;
  host_.viewport().clearHover();
  host_.viewport().setPickMode(PickMode::None);
}

bool OffsetTool::mouseDoubleClick(const ToolEvent& e) {
  // The first click of the double-click already took the face, and the cursor is still there (its distance from the outline
  // is not one that was shown).
  if (!dragging_ || !lastDistance_ || (e.pos - pressedAt_).manhattanLength() > 4) return false;
  commit(*lastDistance_);
  return true;
}

void OffsetTool::commit(double distance) {
  if (std::abs(distance) < tolerance::kMinDimension) {
    reset();
    return;
  }
  const doc::Object* owner = host_.modeler().document().find(objectId_);
  if (owner && owner->kind() == doc::ObjectKind::Solid) {
    // Face of a solid: a new outline on that face (push it in for a recess).
    auto created = host_.modeler().offsetSolidFace(objectId_, face_, distance);
    last_.reset();
    if (!created) {
      host_.reportError(QObject::tr("オフセットに失敗しました: %1")
                            .arg(QString::fromStdString(created.error())));
    } else if (*created == objectId_) {
      // Drawn onto the face: its distance is the solid's last step.
      const doc::Object* solid = host_.modeler().document().find(objectId_);
      last_ = LastOffset{objectId_, "op" + std::to_string(solid->recipe.modifiers.size() - 1) + ".distance", {}, true};
      lastDistance_ = distance;
      recent_.mark(host_.modeler());
    }
  } else {
    auto result = host_.modeler().offset(objectId_, distance);
    if (!result) {
      host_.reportError(QObject::tr("オフセットに失敗しました: %1")
                            .arg(QString::fromStdString(result.error())));
    } else {
      last_ = LastOffset{result->id, result->parameterKey, objectId_, distance < 0};
      lastDistance_ = distance;
      recent_.mark(host_.modeler());
    }
  }
  reset();
  host_.setMeasurement(QObject::tr("オフセット距離"), QString::number(distance, 'f', 1));
}

void OffsetTool::applyMeasurement(const QString& text) {
  const auto value = units::parseLength(text.toStdString());
  if (!value) {
    host_.reportError(QObject::tr("距離を解釈できません: %1").arg(text));
    return;
  }
  if (dragging_) {
    // Typed values follow the drag side: inside = inwards.
    commit(distance_ < 0 ? -std::abs(*value) : std::abs(*value));
    return;
  }
  if (last_ && recent_.fresh(host_.modeler())) {
    const double signedValue = last_->inwards ? -std::abs(*value) : std::abs(*value);
    Status s = Status::success();
    if (last_->source.empty()) {
      s = recent_.revise(host_.modeler(),
                         [&] { return host_.modeler().setParameter(last_->id, last_->key, signedValue); });
    } else {
      // A loose face: the offset is made again, so that the frame's hole
      // follows the new size (same single undo step).
      std::optional<doc::PushPullResult> again;
      s = recent_.replace(host_.modeler(), [&] {
        auto r = host_.modeler().offset(last_->source, signedValue);
        if (!r) return r.status();
        again = r.value();
        return Status::success();
      });
      if (s && again) last_ = LastOffset{again->id, again->parameterKey, last_->source, last_->inwards};
    }
    if (!s) host_.reportError(QString::fromStdString(s.message()));
    else lastDistance_ = signedValue;
    return;
  }
  host_.reportError(QObject::tr("面をクリックしてから距離を入力します"));
}

// --- Revolve -------------------------------------------------------------------------

QString RevolveTool::name() const { return QObject::tr("回転体"); }
QCursor RevolveTool::cursor() const { return toolCursor(CursorKind::Revolve); }

void RevolveTool::activate() {
  resetTracking();
  reset();
  host_.setMeasurement(QObject::tr("角度"), QString());
}

void RevolveTool::reset() {
  stage_ = Stage::Profile;
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
  host_.viewport().setPickMode(PickMode::Faces);
  host_.setStatus(QObject::tr("回転させる面（押し出し前のプロファイル）をクリック"));
}

void RevolveTool::cancel() { reset(); }

bool RevolveTool::stepBack() {
  switch (stage_) {
    case Stage::Profile: return false;
    case Stage::AxisStart:
      reset();
      return true;
    case Stage::AxisEnd:
      stage_ = Stage::AxisStart;
      resetLock();
      host_.viewport().clearPreview();
      host_.setStatus(QObject::tr("回転軸の 1 点目をクリック"));
      return true;
  }
  return false;
}

void RevolveTool::mouseMove(const ToolEvent& e) {
  switch (stage_) {
    case Stage::Profile:
      host_.viewport().pickFace(e.pos);
      return;
    case Stage::AxisStart: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      host_.setStatus(QObject::tr("回転軸の 1 点目をクリック  [%1]").arg(snapLabel(r.kind)));
      return;
    }
    case Stage::AxisEnd: {
      const snap::SnapResult r = snapAt(e, axisStart_, std::nullopt);
      if (r.valid() && r.point.Distance(axisStart_) > tolerance::kMinDimension) {
        host_.viewport().setPreview(BRepBuilderAPI_MakeEdge(axisStart_, r.point).Edge());
      }
      host_.setStatus(QObject::tr("回転軸の 2 点目をクリック  [%1]").arg(snapLabel(r.kind)) + lockSuffix());
      return;
    }
  }
}

void RevolveTool::mousePress(const ToolEvent& e) {
  switch (stage_) {
    case Stage::Profile: {
      const auto pick = host_.viewport().pickFace(e.pos);
      if (!pick) return;
      const doc::Object* o = host_.modeler().document().find(pick->objectId);
      if (!o || o->kind() != doc::ObjectKind::Face) {
        host_.reportError(QObject::tr("回転できるのは押し出し前の面（プロファイル）です"));
        return;
      }
      profileId_ = pick->objectId;
      host_.viewport().clearHover();
      host_.viewport().setPickMode(PickMode::None);
      stage_ = Stage::AxisStart;
      host_.setStatus(QObject::tr("回転軸の 1 点目をクリック"));
      return;
    }
    case Stage::AxisStart: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      if (!r.valid()) return;
      axisStart_ = r.point;
      stage_ = Stage::AxisEnd;
      return;
    }
    case Stage::AxisEnd: {
      const snap::SnapResult r = snapAt(e, axisStart_, std::nullopt);
      if (!r.valid() || r.point.Distance(axisStart_) < tolerance::kMinDimension) return;
      const gp_Ax1 axis(axisStart_, gp_Dir(gp_Vec(axisStart_, r.point)));
      auto id = host_.modeler().revolveObject(profileId_, axis, 2 * M_PI);
      if (!id) {
        host_.reportError(QObject::tr("回転体を作れませんでした: %1").arg(QString::fromStdString(id.error())));
        reset();
        return;
      }
      last_.reset();
      for (const doc::Parameter& p : host_.modeler().parameters(*id)) {
        if (p.key.size() > 6 && p.key.compare(p.key.size() - 6, 6, ".angle") == 0) last_ = {{*id, p.key}};
      }
      recent_.mark(host_.modeler());
      reset();
      host_.setMeasurement(QObject::tr("角度"), QStringLiteral("360"));
      host_.setStatus(QObject::tr("回転体を作成しました（角度を入力すると変更できます）"));
      return;
    }
  }
}

void RevolveTool::applyMeasurement(const QString& text) {
  bool ok = false;
  const double degrees = text.trimmed().toDouble(&ok);
  if (!ok || !last_ || !recent_.fresh(host_.modeler())) {
    host_.reportError(QObject::tr("回転体を作ってから角度を入力します"));
    return;
  }
  const Status s =
      recent_.revise(host_.modeler(), [&] { return host_.modeler().setParameter(last_->first, last_->second, degrees); });
  if (!s) host_.reportError(QString::fromStdString(s.message()));
}

// --- Measure ---------------------------------------------------------------------------

QString SiteNorthTool::name() const { return QObject::tr("敷地の真北"); }
QCursor SiteNorthTool::cursor() const { return toolCursor(CursorKind::Measure); }

void SiteNorthTool::activate() {
  resetTracking();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("方位"), QString());
  host_.setStatus(QObject::tr("真北を示す矢印の根元をクリック"));
}

void SiteNorthTool::cancel() {
  tail_.reset();
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

bool SiteNorthTool::stepBack() {
  if (!tail_) return false;
  cancel();
  activate();
  return true;
}

void SiteNorthTool::mousePress(const ToolEvent& e) {
  const auto snap = snapAt(e, tail_, gp_Pln(gp::XOY()));
  if (!snap.valid()) return;
  const gp_Pnt point(snap.point.X(), snap.point.Y(), 0.0);
  if (!tail_) {
    tail_ = point;
    host_.setStatus(QObject::tr("真北を示す矢印の先端をクリック"));
    return;
  }
  if (tail_->Distance(point) <= tolerance::kMinDimension) {
    host_.setStatus(QObject::tr("根元と異なる点をクリック"));
    return;
  }
  const auto result = host_.modeler().setSiteNorthFromPoints(
      *tail_, point, source_.toStdString(), QDate::currentDate().toString(Qt::ISODate).toStdString());
  if (!result) {
    host_.setStatus(QString::fromStdString(result.message()));
    return;
  }
  cancel();
  const double angle = host_.modeler().document().settings().siteNorth->angle;
  host_.setMeasurement(QObject::tr("方位"), QString::number(angle, 'f', 2) + QStringLiteral("°"));
  host_.setStatus(QObject::tr("敷地の真北を設定しました。Escで終了"));
}

void SiteNorthTool::mouseMove(const ToolEvent& e) {
  const auto snap = snapAt(e, tail_, gp_Pln(gp::XOY()));
  if (!tail_ || !snap.valid()) return;
  const gp_Pnt point(snap.point.X(), snap.point.Y(), 0.0);
  if (tail_->Distance(point) <= tolerance::kMinDimension) {
    host_.viewport().clearPreview();
    return;
  }
  host_.viewport().setPreview(BRepBuilderAPI_MakeEdge(*tail_, point).Edge());
}

QString MeasureTool::name() const { return QObject::tr("メジャー"); }
QCursor MeasureTool::cursor() const { return toolCursor(CursorKind::Measure); }

void MeasureTool::activate() {
  resetTracking();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("距離"), QString());
  host_.setStatus(QObject::tr("測りはじめの点をクリック"));
}

void MeasureTool::cancel() {
  start_.reset();
  guideDir_.reset();
  guideOffset_ = gp_Vec();
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

void MeasureTool::show(const gp_Pnt& a, const gp_Pnt& b, bool final) {
  const gp_Vec d(a, b);
  host_.setMeasurement(QObject::tr("距離"), mm(d.Magnitude()));
  host_.setStatus((final ? QObject::tr("距離 %1 mm") : QObject::tr("距離 %1 mm（クリックで確定）"))
                      .arg(mm(d.Magnitude())) +
                  QObject::tr("   ΔX %1 / ΔY %2 / ΔZ %3").arg(mm(d.X()), mm(d.Y()), mm(d.Z())));
  if (a.Distance(b) > tolerance::kMinDimension) {
    host_.viewport().setPreview(BRepBuilderAPI_MakeEdge(a, b).Edge());
  }
}

gp_Vec MeasureTool::guideOffset(const gp_Pnt& p) const {
  const gp_Vec v(*start_, p);
  const gp_Vec along = gp_Vec(*guideDir_) * v.Dot(gp_Vec(*guideDir_));
  return v - along;
}

void MeasureTool::showGuide(const gp_Pnt& p) {
  guideOffset_ = guideOffset(p);
  const double d = guideOffset_.Magnitude();
  host_.setMeasurement(QObject::tr("オフセット"), mm(d));
  host_.setStatus(QObject::tr("ガイド: エッジから %1 mm（クリックで配置、数値入力で距離指定）").arg(mm(d)));
  if (d <= tolerance::kMinDimension) {
    host_.viewport().clearPreview();
    return;
  }
  // Offset tick from the edge plus a stretch of the guide around the cursor.
  const gp_Pnt foot = p.Translated(-guideOffset_);
  const gp_Vec reach = gp_Vec(*guideDir_) * std::max(2000.0, 4.0 * d);
  BRep_Builder builder;
  TopoDS_Compound preview;
  builder.MakeCompound(preview);
  builder.Add(preview, BRepBuilderAPI_MakeEdge(foot, p).Edge());
  builder.Add(preview, BRepBuilderAPI_MakeEdge(p.Translated(-reach), p.Translated(reach)).Edge());
  host_.viewport().setPreview(preview);
}

void MeasureTool::placeGuide(const gp_Vec& offset) {
  auto id = host_.modeler().createGuide(start_->Translated(offset), *guideDir_);
  if (!id) host_.reportError(QString::fromStdString(id.error()));
  lastDistance_ = offset.Magnitude();
  cancel();
  host_.setStatus(QObject::tr("ガイドを配置しました（%1 mm）").arg(mm(offset.Magnitude())));
}

void MeasureTool::mouseMove(const ToolEvent& e) {
  const snap::SnapResult r = snapAt(e, start_, std::nullopt);
  if (!r.valid()) return;
  if (start_ && guideDir_) {
    showGuide(r.point);
  } else if (start_) {
    show(*start_, r.point, false);
  } else {
    host_.setStatus(QObject::tr("測りはじめの点をクリック（直線エッジ上から始めるとガイド）  [%1]")
                        .arg(snapLabel(r.kind)));
  }
}

void MeasureTool::mousePress(const ToolEvent& e) {
  const snap::SnapResult r = snapAt(e, start_, std::nullopt);
  if (!r.valid()) return;
  if (!start_) {
    start_ = r.point;
    // Starting on the middle of a straight edge pulls a parallel guide off
    // it (SketchUp); starting on a point measures.
    if (r.kind == snap::SnapKind::OnEdge && r.edgeDirection) guideDir_ = *r.edgeDirection;
    return;
  }
  if (guideDir_) {
    const gp_Vec offset = guideOffset(r.point);
    if (offset.Magnitude() <= tolerance::kMinDimension) return;  // still on the edge
    placeGuide(offset);
    return;
  }
  show(*start_, r.point, true);
  lastDistance_ = start_->Distance(r.point);
  start_.reset();
  resetLock();
}

void MeasureTool::applyMeasurement(const QString& text) {
  const bool resizing = !start_ && lastDistance_;
  if (!resizing && (!start_ || !guideDir_)) return;  // measuring: nothing to apply
  const auto value = units::parseLength(text.toStdString());
  if (!value || *value <= 0) {
    host_.reportError(QObject::tr("長さを解釈できません: %1").arg(text));
    return;
  }
  if (resizing) {
    resizeModel(*value);
    return;
  }
  if (guideOffset_.Magnitude() <= tolerance::kMinDimension) {
    host_.reportError(QObject::tr("マウスでガイドを出す側を示してから入力します"));
    return;
  }
  placeGuide(guideOffset_.Normalized() * *value);
}

void MeasureTool::resizeModel(double length) {
  if (*lastDistance_ <= tolerance::kMinDimension) return;
  const double factor = length / *lastDistance_;
  doc::Modeler& m = host_.modeler();
  const doc::ObjectId group = host_.editingGroup();
  std::vector<doc::ObjectId> ids;
  if (group.empty()) {
    for (const doc::Object& o : m.document().objects()) {
      if (o.parent.empty()) ids.push_back(o.id);
    }
  } else {
    ids = m.document().children(group);
  }
  if (ids.empty() || std::abs(factor - 1.0) < 1e-9) return;
  const QString question = group.empty() ? QObject::tr("モデルのサイズを変更しますか？")
                                         : QObject::tr("編集中のグループのサイズを変更しますか？");
  if (!host_.confirm(QObject::tr("サイズ変更"),
                     question + QObject::tr("\n%1 mm を %2 mm にします（%3 倍）")
                                    .arg(mm(*lastDistance_), mm(length), QString::number(factor, 'g', 6)))) {
    return;
  }
  // About the world origin, or the origin of the group being edited.
  gp_Pnt center(0, 0, 0);
  if (const doc::Object* g = group.empty() ? nullptr : m.document().find(group)) {
    center = center.Transformed(m.document().worldTransform(*g));
  }
  if (const Status done = m.scale(ids, center, factor); !done) {
    host_.reportError(QString::fromStdString(done.message()));
    return;
  }
  lastDistance_ = length;
  host_.setMeasurement(QObject::tr("距離"), mm(length));
  host_.setStatus(QObject::tr("サイズを変更しました（%1 倍）").arg(QString::number(factor, 'g', 6)));
}

// --- Component axes ---------------------------------------------------------------------

QString ComponentAxesTool::name() const { return QObject::tr("コンポーネントの軸"); }
QCursor ComponentAxesTool::cursor() const { return toolCursor(CursorKind::Move); }

void ComponentAxesTool::activate() {
  resetTracking();
  cancel();
  instance_.clear();
  host_.viewport().setPickMode(PickMode::None);
  const auto selection = host_.selection();
  const doc::Object* o = selection.size() == 1 ? host_.modeler().document().find(selection.front()) : nullptr;
  if (!o || o->kind() != doc::ObjectKind::Instance) {
    host_.setStatus(QObject::tr("コンポーネントを 1 つ選んでから使います"));
    return;
  }
  instance_ = o->id;
  host_.setMeasurement(QObject::tr("原点"), QString());
  host_.setStatus(QObject::tr("新しい原点をクリック"));
}

void ComponentAxesTool::cancel() {
  origin_.reset();
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

bool ComponentAxesTool::stepBack() {
  if (!origin_) return false;
  origin_.reset();
  host_.viewport().clearPreview();
  host_.setStatus(QObject::tr("新しい原点をクリック"));
  return true;
}

std::optional<gp_Pln> ComponentAxesTool::workingPlane() const {
  const doc::Object* o = host_.modeler().document().find(instance_);
  if (!origin_ || !o) return std::nullopt;
  // The red axis turns about the placement's blue axis.
  const gp_Dir blue = gp::DZ().Transformed(host_.modeler().document().worldTransform(*o));
  return gp_Pln(*origin_, blue);
}

QString ComponentAxesTool::targetText() const {
  const doc::Object* o = host_.modeler().document().find(instance_);
  if (!o) return {};
  const auto& ref = std::get<doc::ComponentInstance>(o->recipe.base);
  return QObject::tr("%1（配置 %2 個）")
      .arg(QString::fromStdString(doc::shownName(o->name)))
      .arg(host_.modeler().instanceCount(ref.definitionId));
}

void ComponentAxesTool::mouseMove(const ToolEvent& e) {
  if (instance_.empty()) return;
  const snap::SnapResult r = snapAt(e, origin_, workingPlane());
  if (!r.valid()) return;
  if (!origin_) {
    host_.setStatus(QObject::tr("新しい原点をクリック  [%1]").arg(snapLabel(r.kind)));
    return;
  }
  if (origin_->Distance(r.point) > tolerance::kMinDimension) {
    host_.viewport().setPreview(BRepBuilderAPI_MakeEdge(*origin_, r.point).Edge());
  }
  host_.setStatus(QObject::tr("クリック：赤軸を向ける点　Enter：向きはそのまま　Esc：原点から"));
}

void ComponentAxesTool::mousePress(const ToolEvent& e) {
  if (instance_.empty()) return;
  const snap::SnapResult r = snapAt(e, origin_, workingPlane());
  if (!r.valid()) return;
  if (!origin_) {
    origin_ = r.point;
    return;
  }
  if (origin_->Distance(r.point) <= tolerance::kMinDimension) return;
  finish(gp_Dir(gp_Vec(*origin_, r.point)));
}

bool ComponentAxesTool::keyPress(QKeyEvent* event) {
  if (origin_ && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
    finish(std::nullopt);
    return true;
  }
  return DrawingTool::keyPress(event);
}

void ComponentAxesTool::finish(const std::optional<gp_Dir>& red) {
  const doc::ObjectId id = instance_;
  const Status s = host_.modeler().setComponentOrigin(id, *origin_, red);
  cancel();
  if (!s) {
    host_.reportError(QString::fromStdString(s.message()));
    return;
  }
  host_.setSelection({id});
  const auto& ref = std::get<doc::ComponentInstance>(host_.modeler().document().find(id)->recipe.base);
  host_.setStatus(QObject::tr("軸を変更しました（配置 %1 個、どれも動いていません）")
                      .arg(host_.modeler().instanceCount(ref.definitionId)));
}

// --- Paste ------------------------------------------------------------------------------

QString PasteTool::name() const { return QObject::tr("貼り付け"); }
QCursor PasteTool::cursor() const { return toolCursor(CursorKind::Move); }

void PasteTool::activate() {
  resetTracking();
  host_.viewport().setPickMode(PickMode::None);
  if (opening_) {
    host_.setStatus(QObject::tr("クリック：開口 %1 を貼る壁の位置　Esc：やめる\n同じ壁なら壁に沿って、別の壁ならそこを中心に貼ります。腰高は同じです")
                        .arg(opening_->index));
    return;
  }
  host_.setStatus(QObject::tr("クリック：貼り付ける位置　Esc：やめる\nコピーした物の左下手前の角が、クリックした点に来ます"));
}

// Where a copied opening goes: looking straight down (a plan), the cursor at the opening's own
// height; otherwise the snapped point (a wall's face in 3D).
gp_Pnt PasteTool::openingPoint(const ToolEvent& e) {
  const snap::Ray ray = host_.viewport().rayAt(e.pos);
  double z = 0.0;
  if (const auto list = host_.modeler().openings(opening_->host))
    for (const auto& o : *list)
      if (o.id == opening_->id) z = o.center.Z();
  if (std::abs(ray.direction.Z()) > 0.99)
    return ray.origin.Translated(gp_Vec(ray.direction) * ((z - ray.origin.Z()) / ray.direction.Z()));
  const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
  if (r.valid()) return r.point;
  if (std::abs(ray.direction.Z()) < 1e-9) return ray.origin;
  return ray.origin.Translated(gp_Vec(ray.direction) * ((z - ray.origin.Z()) / ray.direction.Z()));
}

void PasteTool::cancel() {
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

void PasteTool::mouseMove(const ToolEvent& e) {
  if (opening_) {
    const auto wall = host_.modeler().wallAt(openingPoint(e));
    host_.setStatus(wall ? QObject::tr("ここでクリック: 開口 %1 を %2 へ貼る").arg(opening_->index).arg(objectName(host_, *wall))
                         : QObject::tr("開口を貼る壁の上をクリック（Esc で中止）"));
    return;
  }
  if (!clipboard_ || clipboard_->empty()) return;
  const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
  if (!r.valid()) return;
  gp_Trsf delta;
  delta.SetTranslation(clipboard_->anchor, r.point);
  host_.viewport().setPreview(clipboard_->preview.Moved(TopLoc_Location(delta)), true);
  host_.setStatus(QObject::tr("貼り付ける位置をクリック  [%1]").arg(snapLabel(r.kind)));
}

void PasteTool::mousePress(const ToolEvent& e) {
  if (opening_) {
    const auto made = host_.modeler().pasteOpening(opening_->host, opening_->id, openingPoint(e));
    cancel();
    if (!made) {
      host_.reportError(QObject::tr("開口を貼り付けられませんでした: %1").arg(userMessage(QString::fromStdString(made.error()))));
      return;
    }
    host_.setStatus(QObject::tr("開口 %1 を貼り付けました（同じ大きさ・建具・符号・腰高）。続けて Ctrl+V で、もう 1 つ").arg(opening_->index));
    if (onPlaced_) onPlaced_({});
    return;
  }
  if (!clipboard_ || clipboard_->empty()) return;
  const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
  if (!r.valid()) return;
  gp_Trsf delta;
  delta.SetTranslation(clipboard_->anchor, r.point);
  auto ids = host_.modeler().paste(*clipboard_, delta);
  cancel();
  if (!ids) {
    host_.reportError(QString::fromStdString(ids.error()));
    return;
  }
  host_.setSelection(*ids);
  if (onPlaced_) onPlaced_(*ids);
}

// --- Scale ------------------------------------------------------------------------------

QString ScaleTool::name() const { return QObject::tr("尺度"); }
QCursor ScaleTool::cursor() const { return toolCursor(CursorKind::Scale); }

void ScaleTool::activate() {
  resetTracking();
  cancel();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("倍率"), QString());
  if (partsOnly()) {
    host_.viewport().clearGrips();
    host_.reportError(QObject::tr("面・辺だけを拡大縮小することはまだできません（オブジェクト全体を変えることもしません）。"
                                  "オブジェクト全体を選びます（トリプルクリック）"));
    return;
  }
  buildBox();
  if (box_) {
    showBox(std::nullopt);
    host_.setStatus(QObject::tr("グリップをクリック：伸縮　Shift：比率　Ctrl：中心から\n"
                                "グリップは、面の中央＝1 方向、辺の中央＝2 方向、角＝全体。Shift で比率を保つかを切り替えます\n"
                                "グリップ以外をクリックすると、基準点を使う拡大縮小"));
  } else {
    host_.setStatus(QObject::tr("大きさを変える物をクリック（つまみが出ます）"));
  }
}

void ScaleTool::cancel() {
  stage_ = Stage::Fixed;
  factor_ = 1.0;
  factors_ = {1, 1, 1};
  flipUniform_ = false;
  aboutCentre_ = false;
  hot_.reset();
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
  if (box_) {
    buildBox();  // the shapes may have changed
    if (box_) showBox(std::nullopt);
  }
  if (!box_) host_.viewport().clearGrips();
}

// Leaving the tool: the box and its grips go with it (cancel would show
// them again).
void ScaleTool::deactivate() {
  cancel();
  box_.reset();
  hot_.reset();
  host_.viewport().clearPreview();
  host_.viewport().clearGrips();
}

// --- scale grips ---------------------------------------------------------------

bool ScaleTool::partsOnly() const {
  const auto targets = host_.selectionTargets();
  return std::any_of(targets.begin(), targets.end(), [](const doc::DeleteTarget& t) { return !t.whole; });
}

void ScaleTool::buildBox() {
  box_.reset();
  targets_ = host_.selection();
  if (targets_.empty()) return;
  if (partsOnly()) {
    targets_.clear();
    return;
  }
  const doc::Document& document = host_.modeler().document();
  // One object (or group): its own axes; several: the world's.
  gp_Ax3 frame;
  if (targets_.size() == 1) {
    if (const doc::Object* o = document.find(targets_.front())) {
      const gp_Trsf t = document.worldTransform(*o);
      frame = gp_Ax3(gp_Pnt(0, 0, 0).Transformed(t), gp::DZ().Transformed(t), gp::DX().Transformed(t));
    }
  }
  gp_Trsf toFrame;
  toFrame.SetTransformation(frame);  // world -> frame
  Bnd_Box bounds;
  for (const doc::ObjectId& target : targets_) {
    // A group has no shape of its own: what is in it.
    for (const doc::ObjectId& id : document.subtree(target)) {
      const doc::Object* o = document.find(id);
      if (!o || o->isContainer()) continue;
      const TopoDS_Shape shape = document.worldShape(*o);
      if (shape.IsNull()) continue;
      bounds.Add(geom::exactBounds(shape.Moved(TopLoc_Location(toFrame))));
    }
  }
  if (bounds.IsVoid()) return;
  box_ = Box{frame, bounds.CornerMin().XYZ(), bounds.CornerMax().XYZ()};
}

gp_Pnt ScaleTool::local(const gp_XYZ& p) const {
  const gp_Ax3& f = box_->frame;
  return gp_Pnt(f.Location().XYZ() + p.X() * f.XDirection().XYZ() + p.Y() * f.YDirection().XYZ() +
                p.Z() * f.Direction().XYZ());
}

gp_Pnt ScaleTool::gripWorld(const Grip& g) const {
  gp_XYZ p;
  for (int i = 0; i < 3; ++i) {
    const double lo = box_->lo.Coord(i + 1), hi = box_->hi.Coord(i + 1);
    p.SetCoord(i + 1, g.s[i] < 0 ? lo : g.s[i] > 0 ? hi : 0.5 * (lo + hi));
  }
  return local(p);
}

std::optional<gp_Pnt> ScaleTool::gripPoint(int sx, int sy, int sz) const {
  if (!box_) return std::nullopt;
  Grip g;
  g.s[0] = sx;
  g.s[1] = sy;
  g.s[2] = sz;
  return gripWorld(g);
}

void ScaleTool::showBox(const std::optional<Grip>& hot) {
  if (!box_) return;
  // While a grip is dragged the box follows the stretched shape.
  Box shown = *box_;
  if (stage_ == Stage::Grip) {
    const gp_XYZ a = anchor_.XYZ() - box_->frame.Location().XYZ();
    const gp_Dir axes[] = {box_->frame.XDirection(), box_->frame.YDirection(), box_->frame.Direction()};
    for (int i = 0; i < 3; ++i) {
      const double c = a.Dot(axes[i].XYZ());
      shown.lo.SetCoord(i + 1, c + (box_->lo.Coord(i + 1) - c) * factors_[i]);
      shown.hi.SetCoord(i + 1, c + (box_->hi.Coord(i + 1) - c) * factors_[i]);
    }
  }
  auto at = [&](const Grip& g) {
    gp_XYZ p;
    for (int i = 0; i < 3; ++i) {
      const double lo = shown.lo.Coord(i + 1), hi = shown.hi.Coord(i + 1);
      p.SetCoord(i + 1, g.s[i] < 0 ? lo : g.s[i] > 0 ? hi : 0.5 * (lo + hi));
    }
    const gp_Ax3& f = shown.frame;
    return gp_Pnt(f.Location().XYZ() + p.X() * f.XDirection().XYZ() + p.Y() * f.YDirection().XYZ() +
                  p.Z() * f.Direction().XYZ());
  };
  TopoDS_Compound outline;
  BRep_Builder b;
  b.MakeCompound(outline);
  // The box's 12 edges.
  for (int axis = 0; axis < 3; ++axis) {
    for (int u : {-1, 1}) {
      for (int v : {-1, 1}) {
        Grip a, z;
        a.s[axis] = -1;
        z.s[axis] = 1;
        a.s[(axis + 1) % 3] = z.s[(axis + 1) % 3] = u;
        a.s[(axis + 2) % 3] = z.s[(axis + 2) % 3] = v;
        const gp_Pnt pa = at(a), pz = at(z);
        if (pa.Distance(pz) > 1e-6) b.Add(outline, BRepBuilderAPI_MakeEdge(pa, pz).Edge());
      }
    }
  }
  // The grips: small cubes, the one under the cursor (or held) marked.
  std::vector<gp_Pnt> grips;
  int hotIndex = -1;
  for (int sx = -1; sx <= 1; ++sx) {
    for (int sy = -1; sy <= 1; ++sy) {
      for (int sz = -1; sz <= 1; ++sz) {
        if (sx == 0 && sy == 0 && sz == 0) continue;
        Grip g;
        g.s[0] = sx;
        g.s[1] = sy;
        g.s[2] = sz;
        if (hot && hot->s[0] == sx && hot->s[1] == sy && hot->s[2] == sz) hotIndex = static_cast<int>(grips.size());
        grips.push_back(at(g));
      }
    }
  }
  host_.viewport().showGrips(grips, hotIndex, shown.frame, outline);
}

std::optional<ScaleTool::Grip> ScaleTool::gripAt(const QPoint& pos) const {
  if (!box_) return std::nullopt;
  std::optional<Grip> best;
  double bestDistance = 12.0;  // logical pixels
  for (int sx = -1; sx <= 1; ++sx) {
    for (int sy = -1; sy <= 1; ++sy) {
      for (int sz = -1; sz <= 1; ++sz) {
        if (sx == 0 && sy == 0 && sz == 0) continue;
        Grip g;
        g.s[0] = sx;
        g.s[1] = sy;
        g.s[2] = sz;
        const snap::ScreenPoint p = host_.viewport().project(gripWorld(g));
        const double d = std::hypot(p.x - pos.x(), p.y - pos.y());
        if (d < bestDistance) {
          bestDistance = d;
          best = g;
        }
      }
    }
  }
  return best;
}

bool ScaleTool::gripUniform() const {
  const int axes = std::abs(active_.s[0]) + std::abs(active_.s[1]) + std::abs(active_.s[2]);
  // Corners keep the proportions, edge and face grips do not; Shift swaps.
  return (axes == 3) != flipUniform_;
}

QString ScaleTool::axisName(int axis) const {
  const gp_Dir d = axis == 0 ? box_->frame.XDirection() : axis == 1 ? box_->frame.YDirection() : box_->frame.Direction();
  static const char* names[] = {"赤", "緑", "青"};
  const gp_Dir world[] = {gp::DX(), gp::DY(), gp::DZ()};
  for (int i = 0; i < 3; ++i) {
    if (d.IsParallel(world[i], 1e-9)) return QObject::tr("%1軸方向").arg(QString::fromUtf8(names[i]));
  }
  // A rotated object: its own axes.
  static const char* own[] = {"X", "Y", "Z"};
  return QObject::tr("オブジェクトの %1 方向").arg(QString::fromLatin1(own[axis]));
}

void ScaleTool::updateGripDrag(const QPoint& pos) {
  gripValid_ = false;
  Viewport& vp = host_.viewport();
  const gp_Pnt grip = gripWorld(active_);
  const gp_Dir axes[] = {box_->frame.XDirection(), box_->frame.YDirection(), box_->frame.Direction()};
  std::vector<int> active;
  for (int i = 0; i < 3; ++i) {
    if (active_.s[i] != 0) active.push_back(i);
  }
  // Where the cursor points: on the grip's line (one direction), else on
  // the plane of the grip's directions (two), else facing the viewer.
  const snap::Ray ray = vp.rayAt(pos);
  gp_Pnt p;
  if (active.size() == 1) {
    // Closest point of the grip's line (grip + s b) to the cursor's ray.
    const gp_Vec w(ray.origin, grip);
    const gp_Vec a(ray.direction), b(axes[active.front()]);
    const double ab = a.Dot(b), denom = 1.0 - ab * ab;
    if (denom < 1e-9) return;  // looking along the line
    p = grip.Translated(b * ((ab * a.Dot(w) - b.Dot(w)) / denom));
  } else {
    const gp_Dir normal = active.size() == 2 ? gp_Dir(gp_Vec(axes[active[0]]).Crossed(gp_Vec(axes[active[1]])))
                                             : vp.viewDirection();
    const double along = gp_Vec(ray.direction).Dot(gp_Vec(normal));
    if (std::abs(along) < 1e-9) return;
    const double t = gp_Vec(ray.origin, grip).Dot(gp_Vec(normal)) / along;
    p = ray.origin.Translated(gp_Vec(ray.direction) * t);
  }
  std::array<double, 3> f{1, 1, 1};
  if (gripUniform()) {
    const gp_Vec diagonal(anchor_, grip);
    const double d0 = diagonal.Magnitude();
    if (d0 < 1e-9) return;
    const double u = gp_Vec(anchor_, p).Dot(diagonal) / (d0 * d0);
    f = {u, u, u};
  } else {
    for (int i : active) {
      const double d0 = gp_Vec(anchor_, grip).Dot(gp_Vec(axes[i]));
      if (std::abs(d0) < 1e-9) return;
      f[i] = gp_Vec(anchor_, p).Dot(gp_Vec(axes[i])) / d0;
    }
  }
  for (double& v : f) {
    const double snapped = std::round(v * 20.0) / 20.0;  // 0.05 steps when close
    if (std::abs(v - snapped) < 0.005) v = snapped;
  }
  if (std::any_of(f.begin(), f.end(), [](double v) { return v < 0.01; })) {
    host_.setStatus(QObject::tr("反対側を越えて反転させることはできません（鏡像は別の操作）"));
    vp.clearPreview();
    return;
  }
  factors_ = f;
  gripValid_ = true;
  // Preview: the shapes as they will be (exact transform, not the display).
  const doc::Document& document = host_.modeler().document();
  const gp_GTrsf g = geom::stretchTransform(anchor_, axes[0], axes[1], f[0], f[1], f[2]);
  TopoDS_Compound c;
  BRep_Builder b;
  b.MakeCompound(c);
  for (const doc::ObjectId& target : targets_) {
    for (const doc::ObjectId& id : document.subtree(target)) {
      const doc::Object* o = document.find(id);
      if (!o || o->isContainer()) continue;
      const TopoDS_Shape shape = document.worldShape(*o);
      if (shape.IsNull()) continue;
      if (auto stretched = geom::stretchShape(shape, g)) b.Add(c, stretched.value());
    }
  }
  vp.setPreview(c, true);
  showBox(active_);
  QStringList parts;
  for (int i = 0; i < 3; ++i) {
    if (std::abs(f[i] - 1.0) < 1e-12 && !gripUniform()) continue;
    const double size = (box_->hi.Coord(i + 1) - box_->lo.Coord(i + 1)) * f[i];
    parts << QObject::tr("%1 %2 倍（%3）").arg(axisName(i)).arg(f[i], 0, 'g', 4).arg(mm(size));
  }
  host_.setMeasurement(QObject::tr("倍率"), gripUniform() ? QString::number(f[0], 'g', 4)
                                                          : QStringList([&] {
                                                              QStringList v;
                                                              for (int i : active) v << QString::number(f[i], 'g', 4);
                                                              return v;
                                                            }()).join(QLatin1Char(',')));
  host_.setStatus(parts.join(QStringLiteral("、")) +
                  QObject::tr("  クリックで確定、または倍率（2）・寸法（2000mm）を入力。%1、%2")
                      .arg(gripUniform() ? QObject::tr("比率保持") : QObject::tr("方向ごと"),
                           aboutCentre_ ? QObject::tr("中心基準") : QObject::tr("反対側固定")));
}

bool ScaleTool::commitGrip(const std::array<double, 3>& f) {
  const gp_Dir x = box_->frame.XDirection(), y = box_->frame.YDirection();
  const Status s = host_.modeler().stretch(targets_, anchor_, x, y, f[0], f[1], f[2]);
  if (!s) {
    host_.reportError(QString::fromStdString(s.message()));
    return false;
  }
  lastGrip_ = LastGrip{targets_, *box_, active_, anchor_, gripUniform()};
  recent_.mark(host_.modeler());
  return true;
}

bool ScaleTool::keyPress(QKeyEvent* event) {
  if (stage_ == Stage::Grip && !event->isAutoRepeat()) {
    if (event->key() == Qt::Key_Shift) {
      flipUniform_ = !flipUniform_;
      return true;
    }
    if (event->key() == Qt::Key_Control) {
      aboutCentre_ = !aboutCentre_;
      // The fixed point: the box centre, or the side opposite the grip.
      Grip opposite;
      for (int i = 0; i < 3; ++i) opposite.s[i] = aboutCentre_ ? 0 : -active_.s[i];
      anchor_ = aboutCentre_ ? local((box_->lo + box_->hi) * 0.5) : gripWorld(opposite);
      return true;
    }
  }
  return DrawingTool::keyPress(event);
}

bool ScaleTool::stepBack() {
  if (stage_ == Stage::Grip) {
    stage_ = Stage::Fixed;
    factors_ = {1, 1, 1};
    host_.viewport().clearPreview();
    showBox(std::nullopt);
    return true;
  }
  if (stage_ == Stage::Fixed) return false;
  stage_ = stage_ == Stage::Scaling ? Stage::Reference : Stage::Fixed;
  host_.viewport().clearPreview();
  return true;
}

std::optional<double> ScaleTool::factorAt(const gp_Pnt& p) const {
  const gp_Vec ref(fixed_, reference_);
  const double d0 = ref.Magnitude();
  if (d0 < tolerance::kMinDimension) return std::nullopt;
  // Distance along the reference direction: moving past the fixed point
  // does not mirror.
  const double d = gp_Vec(fixed_, p).Dot(ref / d0);
  if (d < tolerance::kMinDimension) return std::nullopt;
  double f = d / d0;
  const double snapped = std::round(f * 20.0) / 20.0;  // 0.05 steps when close
  if (std::abs(f - snapped) < 0.005) f = snapped;
  return f;
}

bool ScaleTool::commit(double factor) {
  const Status s = host_.modeler().scale(targets_, fixed_, factor);
  if (!s) {
    host_.reportError(QString::fromStdString(s.message()));
  } else {
    last_ = Last{targets_, fixed_, fixed_.Distance(reference_)};
    recent_.mark(host_.modeler());
    host_.setStatus(QObject::tr("%1 倍にしました（続けて数値を入力すると倍率を変更）").arg(factor));
  }
  stage_ = Stage::Fixed;
  resetLock();
  host_.viewport().clearPreview();
  return s.ok();
}

void ScaleTool::mouseMove(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  switch (stage_) {
    case Stage::Fixed: {
      if (box_) {
        const auto hot = gripAt(e.pos);
        const bool changed = hot.has_value() != hot_.has_value() ||
                             (hot && (hot->s[0] != hot_->s[0] || hot->s[1] != hot_->s[1] || hot->s[2] != hot_->s[2]));
        if (changed) showBox(hot);
        hot_ = hot;
        if (hot) {
          QStringList dirs;
          for (int i = 0; i < 3; ++i) {
            if (hot->s[i] != 0) dirs << axisName(i);
          }
          const int axes = static_cast<int>(dirs.size());
          host_.setStatus(axes == 3 ? QObject::tr("角のグリップ: 比率を保って全体を拡大縮小（Shift で方向ごと）")
                                    : QObject::tr("%1のグリップ: %2 に伸縮（Shift で比率保持）")
                                          .arg(axes == 1 ? QObject::tr("面の中央") : QObject::tr("辺の中央"),
                                               dirs.join(QStringLiteral("・"))));
          return;
        }
      }
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      host_.setStatus(host_.selection().empty() ? QObject::tr("大きさを変える物をクリック（つまみが出ます）")
                                                : QObject::tr("基準（動かない点）をクリック  [%1]").arg(snapLabel(r.kind)));
      return;
    }
    case Stage::Grip:
      updateGripDrag(e.pos);
      return;
    case Stage::Reference: {
      const snap::SnapResult r = snapAt(e, fixed_, std::nullopt);
      if (!r.valid()) return;
      if (r.point.Distance(fixed_) > 1e-6) vp.setPreview(BRepBuilderAPI_MakeEdge(fixed_, r.point).Edge());
      host_.setStatus(QObject::tr("基準の長さを測る点をクリック  [%1]").arg(snapLabel(r.kind)));
      return;
    }
    case Stage::Scaling: {
      const snap::SnapResult r = snapAt(e, fixed_, std::nullopt);
      if (!r.valid()) return;
      const auto f = factorAt(r.point);
      if (!f) return;
      factor_ = *f;
      gp_Trsf t;
      t.SetScale(fixed_, factor_);
      vp.setGhost(targets_, t);
      host_.setMeasurement(QObject::tr("倍率"), QString::number(factor_, 'g', 4));
      host_.setStatus(QObject::tr("クリックで確定、または倍率（1.5）か長さ（3000mm）を入力"));
      return;
    }
  }
}

void ScaleTool::mousePress(const ToolEvent& e) {
  switch (stage_) {
    case Stage::Grip:
      updateGripDrag(e.pos);
      if (!gripValid_) {
        // Not here: the earlier factor is not applied either.
        host_.reportError(QObject::tr("この位置では確定できません（反対側を越えています）。有効な位置でクリックするか、数値を入力するか、Esc"));
        return;
      }
      if (commitGrip(factors_)) {
        host_.setStatus(QObject::tr("伸縮しました（続けて倍率や寸法を入力すると変更）"));
      }
      stage_ = Stage::Fixed;
      factors_ = {1, 1, 1};
      host_.viewport().clearPreview();
      buildBox();
      showBox(std::nullopt);
      return;
    case Stage::Fixed: {
      if (const auto grip = box_ ? gripAt(e.pos) : std::nullopt) {
        active_ = *grip;
        flipUniform_ = (e.modifiers & Qt::ShiftModifier) != 0;
        aboutCentre_ = (e.modifiers & Qt::ControlModifier) != 0;
        Grip opposite;
        for (int i = 0; i < 3; ++i) opposite.s[i] = aboutCentre_ ? 0 : -active_.s[i];
        anchor_ = aboutCentre_ ? local((box_->lo + box_->hi) * 0.5) : gripWorld(opposite);
        factors_ = {1, 1, 1};
        stage_ = Stage::Grip;
        updateGripDrag(e.pos);
        return;
      }
      if (partsOnly()) {
        host_.reportError(QObject::tr("面・辺だけを拡大縮小することはまだできません。オブジェクト全体を選びます（トリプルクリック）"));
        return;
      }
      targets_ = host_.selection();
      if (targets_.empty()) {
        // Lane modeltools1: the thing clicked, with its grips.
        if (takeUnderCursor(host_, e.pos)) activate();
        else host_.reportError(QObject::tr("大きさを変える物をクリックします"));
        return;
      }
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      if (!r.valid()) return;
      fixed_ = r.point;
      stage_ = Stage::Reference;
      return;
    }
    case Stage::Reference: {
      const snap::SnapResult r = snapAt(e, fixed_, std::nullopt);
      if (!r.valid() || r.point.Distance(fixed_) < tolerance::kMinDimension) return;
      reference_ = r.point;
      stage_ = Stage::Scaling;
      return;
    }
    case Stage::Scaling:
      mouseMove(e);
      if (std::abs(factor_ - 1.0) > 1e-12) commit(factor_);
      return;
  }
}

void ScaleTool::applyMeasurement(const QString& text) {
  const QString t = text.trimmed();
  // Grips: a factor ("2"), a size ("2000mm"), or one per direction
  // ("2,3" / "2000mm,3000mm"), during the drag or right after it.
  const bool dragging = stage_ == Stage::Grip;
  if (dragging || (lastGrip_ && recent_.fresh(host_.modeler()))) {
    const Box box = dragging ? *box_ : lastGrip_->box;
    const Grip grip = dragging ? active_ : lastGrip_->grip;
    const bool uniform = dragging ? gripUniform() : lastGrip_->uniform;
    std::vector<int> active;
    for (int i = 0; i < 3; ++i) {
      if (grip.s[i] != 0) active.push_back(i);
    }
    // One value: every direction of the grip alike. Several: one slot per
    // direction in X, Y, Z order; an empty slot keeps that direction (a
    // value never moves to another direction). Any other count: refused.
    const QStringList values = t.split(QRegularExpression(QStringLiteral("[,;]")));
    std::array<double, 3> f{1, 1, 1};
    const std::size_t wanted = uniform ? 1 : active.size();
    const bool one = values.size() == 1;
    const bool blank = std::all_of(values.begin(), values.end(), [](const QString& v) { return v.trimmed().isEmpty(); });
    if (blank || (!one && static_cast<std::size_t>(values.size()) != wanted)) {
      host_.reportError(QObject::tr("倍率か寸法を 1 つ、または方向ごとに %1 つ（空欄はその方向を変えない）入力します: %2")
                            .arg(wanted)
                            .arg(text));
      return;
    }
    for (int k = 0; k < (one ? static_cast<int>(wanted) : values.size()); ++k) {
      const QString v = values[one ? 0 : k].trimmed();
      if (v.isEmpty()) continue;
      const int axis = active[static_cast<std::size_t>(k)];
      double factor = 0.0;
      if (v.contains(QRegularExpression(QStringLiteral("[a-zA-Z'\"]")))) {
        const auto length = units::parseLength(v.toStdString());
        const double size = box.hi.Coord(axis + 1) - box.lo.Coord(axis + 1);
        if (!length || *length <= 0 || size < tolerance::kMinDimension) {
          host_.reportError(QObject::tr("寸法を解釈できません: %1").arg(v));
          return;
        }
        factor = *length / size;
      } else {
        bool ok = false;
        factor = v.toDouble(&ok);
        if (!ok || factor <= 0) {
          host_.reportError(QObject::tr("倍率を解釈できません（正の数）: %1").arg(v));
          return;
        }
      }
      if (uniform) {
        f = {factor, factor, factor};
      } else {
        f[axis] = factor;
      }
    }
    if (dragging) {
      factors_ = f;
      if (!commitGrip(f)) return;  // nothing changed: still dragging (type again or Esc)
      stage_ = Stage::Fixed;
      factors_ = {1, 1, 1};
    } else {
      const LastGrip previous = *lastGrip_;
      const Status s = recent_.replace(host_.modeler(), [&] {
        return host_.modeler().stretch(previous.targets, previous.anchor, previous.box.frame.XDirection(),
                                       previous.box.frame.YDirection(), f[0], f[1], f[2]);
      });
      if (!s) host_.reportError(QString::fromStdString(s.message()));
    }
    host_.viewport().clearPreview();
    buildBox();
    showBox(std::nullopt);
    return;
  }
  // A unit makes it a length (new reference distance), otherwise a factor.
  // Images are scaled to calibrate them: there a plain number is the real
  // distance (mm) between the two points.
  const doc::Document& document = host_.modeler().document();
  const auto& subjects = stage_ == Stage::Scaling ? targets_ : (last_ ? last_->targets : targets_);
  const bool images = !subjects.empty() && std::all_of(subjects.begin(), subjects.end(), [&](const doc::ObjectId& id) {
    const doc::Object* o = document.find(id);
    return o && o->kind() == doc::ObjectKind::Image;
  });
  const bool isLength = images || t.contains(QRegularExpression(QStringLiteral("[a-zA-Z'\"]")));
  double referenceDistance = 0.0;
  if (stage_ == Stage::Scaling) {
    referenceDistance = fixed_.Distance(reference_);
  } else if (last_ && recent_.fresh(host_.modeler())) {
    referenceDistance = last_->referenceDistance;
  } else {
    host_.reportError(QObject::tr("基準と参照点をクリックしてから倍率を入力します"));
    return;
  }
  double factor = 0.0;
  if (isLength) {
    const auto length = units::parseLength(t.toStdString());
    if (!length || *length <= 0 || referenceDistance < tolerance::kMinDimension) {
      host_.reportError(QObject::tr("長さを解釈できません: %1").arg(text));
      return;
    }
    factor = *length / referenceDistance;
  } else {
    bool ok = false;
    factor = t.toDouble(&ok);
    if (!ok || factor <= 0) {
      host_.reportError(QObject::tr("倍率を解釈できません: %1").arg(text));
      return;
    }
  }
  if (stage_ != Stage::Scaling) {  // re-edit the last scale
    const Last previous = *last_;
    recent_.replace(host_.modeler(), [&] {
      targets_ = previous.targets;
      fixed_ = previous.fixed;
      reference_ = fixed_.Translated(gp_Vec(1, 0, 0) * previous.referenceDistance);
      if (commit(factor)) return Status::success();
      last_ = previous;
      return Status::failure("");
    });
    return;
  }
  commit(factor);
}

// --- Protractor -----------------------------------------------------------------------

QString ProtractorTool::name() const { return QObject::tr("分度器"); }
QCursor ProtractorTool::cursor() const { return toolCursor(CursorKind::Protractor); }

void ProtractorTool::activate() {
  resetTracking();
  cancel();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("角度"), QString());
  host_.setStatus(QObject::tr("分度器の中心をクリック（面上なら面の平面で、それ以外は水平）"));
}

void ProtractorTool::cancel() {
  stage_ = Stage::Center;
  angle_ = 0.0;
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

bool ProtractorTool::stepBack() {
  if (stage_ == Stage::Center) return false;
  stage_ = stage_ == Stage::Angle ? Stage::Base : Stage::Center;
  host_.viewport().clearPreview();
  return true;
}

std::optional<double> ProtractorTool::angleAt(const gp_Pnt& p) const {
  gp_Vec v(center_, p);
  v -= gp_Vec(normal_) * v.Dot(gp_Vec(normal_));
  if (v.Magnitude() < 1e-6) return std::nullopt;
  const gp_Vec ref(base_);
  double angle = std::atan2(ref.Crossed(v).Dot(gp_Vec(normal_)), ref.Dot(v));
  const double step = M_PI / 12;  // 15 degree steps, as on the rotate tool
  const double snapped = std::round(angle / step) * step;
  if (std::abs(angle - snapped) < M_PI / 90) angle = snapped;
  return angle;
}

gp_Dir ProtractorTool::guideDirection(double angle) const {
  return base_.Rotated(gp_Ax1(gp::Origin(), normal_), angle);
}

void ProtractorTool::place(double angle) {
  auto id = host_.modeler().createGuide(center_, guideDirection(angle));
  if (!id) host_.reportError(QString::fromStdString(id.error()));
  const double degrees = angle * 180.0 / M_PI;
  cancel();
  host_.setStatus(QObject::tr("ガイドを配置しました（%1°）").arg(QString::number(degrees, 'f', 1)));
}

void ProtractorTool::mouseMove(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  switch (stage_) {
    case Stage::Center: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      host_.setStatus(QObject::tr("分度器の中心をクリック  [%1]").arg(snapLabel(r.kind)));
      return;
    }
    case Stage::Base: {
      const snap::SnapResult r = snapAt(e, center_, gp_Pln(center_, normal_));
      if (!r.valid()) return;
      if (r.point.Distance(center_) > 1e-6) vp.setPreview(BRepBuilderAPI_MakeEdge(center_, r.point).Edge());
      host_.setStatus(QObject::tr("基準の方向をクリック  [%1]").arg(snapLabel(r.kind)));
      return;
    }
    case Stage::Angle: {
      const snap::SnapResult r = snapAt(e, center_, gp_Pln(center_, normal_));
      if (!r.valid()) return;
      const auto angle = angleAt(r.point);
      if (!angle) return;
      angle_ = *angle;
      const double reach = std::max(1000.0, 2.0 * center_.Distance(r.point));
      BRep_Builder builder;
      TopoDS_Compound preview;
      builder.MakeCompound(preview);
      builder.Add(preview, BRepBuilderAPI_MakeEdge(center_, center_.Translated(gp_Vec(base_) * reach)).Edge());
      const gp_Vec along = gp_Vec(guideDirection(angle_)) * reach;
      builder.Add(preview, BRepBuilderAPI_MakeEdge(center_.Translated(-along), center_.Translated(along)).Edge());
      vp.setPreview(preview);
      host_.setMeasurement(QObject::tr("角度"), QString::number(angle_ * 180.0 / M_PI, 'f', 1));
      host_.setStatus(QObject::tr("クリックでガイドを配置、または角度を入力"));
      return;
    }
  }
}

void ProtractorTool::mousePress(const ToolEvent& e) {
  switch (stage_) {
    case Stage::Center: {
      const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
      if (!r.valid()) return;
      center_ = r.point;
      normal_ = (r.kind == snap::SnapKind::OnFace && r.faceNormal) ? *r.faceNormal : gp::DZ();
      stage_ = Stage::Base;
      return;
    }
    case Stage::Base: {
      const snap::SnapResult r = snapAt(e, center_, gp_Pln(center_, normal_));
      gp_Vec v(center_, r.point);
      v -= gp_Vec(normal_) * v.Dot(gp_Vec(normal_));
      if (v.Magnitude() < 1e-6) return;
      base_ = gp_Dir(v);
      stage_ = Stage::Angle;
      return;
    }
    case Stage::Angle:
      mouseMove(e);
      place(angle_);
      return;
  }
}

void ProtractorTool::applyMeasurement(const QString& text) {
  if (stage_ != Stage::Angle) {
    host_.reportError(QObject::tr("中心と基準の方向をクリックしてから角度を入力します"));
    return;
  }
  bool ok = false;
  const double degrees = text.trimmed().toDouble(&ok);
  if (!ok) {
    host_.reportError(QObject::tr("角度を解釈できません: %1").arg(text));
    return;
  }
  // The side the mouse shows decides the sign, as on the rotate tool.
  const double sign = angle_ < 0 && degrees > 0 ? -1.0 : 1.0;
  place(sign * degrees * M_PI / 180.0);
}

// --- Eraser --------------------------------------------------------------------------

namespace {
// The object a click on `leaf` addresses at the current editing level.
doc::ObjectId addressedAtLevel(const doc::Document& document, doc::ObjectId leaf,
                               const doc::ObjectId& context) {
  int guard = 0;
  while (guard++ < 1000) {
    const doc::Object* o = document.find(leaf);
    if (!o || o->parent.empty() || o->parent == context) break;
    leaf = o->parent;
  }
  return leaf;
}
}  // namespace

QString EraserTool::name() const { return QObject::tr("消しゴム"); }
QCursor EraserTool::cursor() const { return toolCursor(CursorKind::Eraser); }

void EraserTool::activate() {
  host_.viewport().setPickMode(PickMode::Elements);
  host_.setMeasurement(QString(), QString());
  host_.setStatus(QObject::tr("線をクリック：線を消す　面をクリック：部材ごと消す　Shift+クリック：線を隠す\n線は、交点から交点までが消えます"));
}

void EraserTool::cancel() {
  press_.reset();
  dragging_ = false;
  marked_.clear();
  host_.viewport().setHighlightedElements({});
}

namespace {

// The point of the edge under the cursor (closest to the view ray).
gp_Pnt pointOnEdgeAt(Viewport& vp, const QPoint& pos, const TopoDS_Edge& edge) {
  const snap::Ray ray = vp.rayAt(pos);
  // (Not "far"/"near": windows.h defines them as macros.)
  const gp_Pnt ahead = ray.origin.Translated(gp_Vec(ray.direction) * 1e8);
  const gp_Pnt behind = ray.origin.Translated(gp_Vec(ray.direction) * -1e8);
  BRepExtrema_DistShapeShape d(edge, BRepBuilderAPI_MakeEdge(behind, ahead).Edge());
  if (d.IsDone() && d.NbSolution() > 0) return d.PointOnShape1(1);
  BRepAdaptor_Curve c(edge);
  return c.Value(0.5 * (c.FirstParameter() + c.LastParameter()));
}

// Two faces on one surface (one plane, or one cylinder / cone a line was
// drawn across): the edge between them is a dividing line, not a corner.
bool sameSurface(const std::vector<TopoDS_Face>& faces) {
  return faces.size() == 2 && !faces[0].IsSame(faces[1]) && geom::sameSurface(faces[0], faces[1]);
}

}  // namespace

EraserTool::EdgeAction EraserTool::actionFor(const ElementRef& picked, const TopoDS_Edge& edge) const {
  const doc::Object* o = host_.modeler().document().find(picked.objectId);
  if (!o || edge.IsNull()) return EdgeAction::None;
  switch (o->kind()) {
    case doc::ObjectKind::Curve: return EdgeAction::Piece;
    case doc::ObjectKind::Face: return EdgeAction::FaceOutline;  // (a dividing line merges, see mousePress)
    case doc::ObjectKind::Solid:
    case doc::ObjectKind::Shell:
      return sameSurface(host_.modeler().facesAtEdge(picked.objectId, edge)) ? EdgeAction::Merge : EdgeAction::Corner;
    default: return EdgeAction::None;
  }
}

void EraserTool::mouseMove(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  if (press_) {
    // Held down: once it moves, every line crossed is marked (also between
    // two mouse positions, so a quick stroke misses none).
    if (!dragging_ && (e.pos - press_->pos).manhattanLength() > 4) {
      dragging_ = true;
      markAt(press_->pos);
      last_ = press_->pos;
    }
    if (dragging_) {
      const QPoint delta = e.pos - last_;
      const int steps = std::max(1, delta.manhattanLength() / 4);
      for (int k = 1; k <= steps; ++k) markAt(last_ + delta * k / steps);
      last_ = e.pos;
      std::vector<ElementRef> shown;
      for (const Mark& m : marked_) shown.push_back(ElementRef{m.object, TopAbs_EDGE, m.edgeIndex});
      vp.setHighlightedElements(shown);
      host_.setStatus((press_->modifiers & Qt::ShiftModifier)
                          ? QObject::tr("なぞった線 %1 本を隠します（離すと確定、Esc で取りやめ）").arg(marked_.size())
                          : QObject::tr("なぞった線 %1 本を消します（離すと確定、Esc で取りやめ）").arg(marked_.size()));
    }
    return;
  }
  const auto picked = vp.pickElement(e.pos);
  vp.setHighlightedElements({});
  if (!picked) return;
  const doc::Document& document = host_.modeler().document();
  const doc::ObjectId target = addressedAtLevel(document, picked->objectId, host_.editingGroup());
  if (picked->type != TopAbs_EDGE || target != picked->objectId) {
    host_.setStatus(QObject::tr("クリックで削除"));
    return;
  }
  const TopoDS_Shape shape = vp.elementShape(*picked);
  const EdgeAction action = actionFor(*picked, shape.IsNull() ? TopoDS_Edge() : TopoDS::Edge(shape));
  const QString hide = QObject::tr("　Shift+クリック：隠す");
  switch (action) {
    case EdgeAction::Piece:
      host_.setStatus(QObject::tr("クリックでこの線を消す（交点・接点から次の交点・接点まで）"));
      break;
    case EdgeAction::FaceOutline:
      host_.setStatus(QObject::tr("クリックでこの辺を消す（面は消え、ほかの辺は線として残ります）") + hide);
      break;
    case EdgeAction::Merge:
      host_.setStatus(QObject::tr("クリックでこの線を消す（面が一枚に戻ります）") + hide);
      break;
    case EdgeAction::Corner:
      // Say (and show) what goes with it before it happens.
      vp.setHighlightedElements(vp.withNeighbours(*picked));
      host_.setStatus(QObject::tr("クリック：この辺と、光っている面を消す（形は開いたままになります）") + hide);
      break;
    case EdgeAction::None: host_.setStatus(QObject::tr("クリックで削除")); break;
  }
}

void EraserTool::mousePress(const ToolEvent& e) {
  press_ = e;
  dragging_ = false;
  marked_.clear();
}

void EraserTool::mouseRelease(const ToolEvent& e) {
  if (!press_) return;
  const ToolEvent press = *press_;
  press_.reset();
  Viewport& vp = host_.viewport();
  vp.setHighlightedElements({});
  if (!dragging_) {
    clickAt(press);
    return;
  }
  dragging_ = false;
  (void)e;
  if (marked_.empty()) return;
  // One undo step for the whole stroke. Each line is found again by its
  // point, because erasing one can rebuild the object the next one belongs
  // to; the search stays within what the marked object became (its
  // lineage: itself, or what an erase made of it), never other objects
  // that happen to have a line there (review 2026-10-23 P0-01).
  doc::Modeler& m = host_.modeler();
  const bool hide = press.modifiers & Qt::ShiftModifier;
  auto objectIds = [&m] {
    std::set<doc::ObjectId> ids;
    for (const doc::Object& o : m.document().objects()) ids.insert(o.id);
    return ids;
  };
  std::map<doc::ObjectId, std::set<doc::ObjectId>> lineage;
  for (const Mark& mark : marked_) lineage[mark.object] = {mark.object};
  m.history().beginGroup(hide ? "Hide Lines" : "Erase Lines");
  std::string firstError;
  int done = 0, ambiguous = 0;
  for (const Mark& mark : marked_) {
    // The lines of the lineage through the mark's point.
    constexpr double kTolerance = 1e-3;
    struct Candidate {
      double distance;
      doc::ObjectId object;
      TopoDS_Edge edge;
      bool atEnd;  // touches the point at its end (where lines meet), not along it
    };
    std::vector<Candidate> candidates;
    for (const doc::ObjectId& id : lineage[mark.object]) {
      const doc::Object* o = m.document().find(id);
      if (!o || o->shape.IsNull()) continue;
      const TopoDS_Shape world = m.document().worldShape(*o);
      Bnd_Box box = geom::exactBounds(world);
      if (box.IsVoid()) continue;
      box.Enlarge(1e-2);
      if (box.IsOut(mark.point)) continue;
      TopTools_IndexedMapOfShape edges;
      TopExp::MapShapes(world, TopAbs_EDGE, edges);
      for (int i = 1; i <= edges.Extent(); ++i) {
        const TopoDS_Edge edge = TopoDS::Edge(edges(i));
        BRepExtrema_DistShapeShape d(BRepBuilderAPI_MakeVertex(mark.point).Vertex(), edge);
        if (!d.IsDone() || d.Value() >= kTolerance) continue;
        const bool atEnd = mark.point.Distance(BRep_Tool::Pnt(TopExp::FirstVertex(edge))) < kTolerance ||
                           mark.point.Distance(BRep_Tool::Pnt(TopExp::LastVertex(edge))) < kTolerance;
        candidates.push_back({d.Value(), o->id, edge, atEnd});
      }
    }
    if (candidates.empty()) continue;  // already gone with an earlier one
    std::sort(candidates.begin(), candidates.end(),
              [](const Candidate& x, const Candidate& y) { return x.distance < y.distance; });
    const Candidate& nearest = candidates.front();
    const bool overlapping =
        !nearest.atEnd && std::any_of(candidates.begin() + 1, candidates.end(), [&](const Candidate& c) {
          return !c.atEnd && c.distance - nearest.distance < 1e-7;
        });
    if (overlapping) {
      // Two lines along the same place: which one was meant cannot be
      // told, so neither is touched.
      ++ambiguous;
      continue;
    }
    const auto found = std::make_pair(nearest.object, nearest.edge);
    const std::set<doc::ObjectId> before = objectIds();
    const std::string error = eraseLine(found.first, found.second, mark.point, hide);
    if (error.empty()) {
      ++done;
    } else if (firstError.empty()) {
      firstError = error;
    }
    // What the erase made of the object is where its other marks are now.
    const std::set<doc::ObjectId> after = objectIds();
    std::set<doc::ObjectId> made;
    for (const doc::ObjectId& id : after) {
      if (!before.count(id)) made.insert(id);
    }
    if (made.empty()) continue;
    for (auto& [origin, ids] : lineage) {
      if (!ids.count(found.first)) continue;
      ids.insert(made.begin(), made.end());
    }
  }
  m.history().endGroup();
  marked_.clear();
  vp.clearHover();
  if (!firstError.empty()) host_.reportError(QString::fromStdString(firstError));
  QString status = hide ? QObject::tr("%1 本の線を隠しました").arg(done) : QObject::tr("%1 本の線を消しました").arg(done);
  if (ambiguous > 0) status += QObject::tr("（%1 本は線が重なっていて特定できないため残しました）").arg(ambiguous);
  host_.setStatus(status);
}

void EraserTool::markAt(const QPoint& pos) {
  Viewport& vp = host_.viewport();
  const auto picked = vp.pickElement(pos);
  if (!picked || picked->type != TopAbs_EDGE) return;
  const doc::Document& document = host_.modeler().document();
  if (addressedAtLevel(document, picked->objectId, host_.editingGroup()) != picked->objectId) return;
  for (const Mark& m : marked_) {
    if (m.object == picked->objectId && m.edgeIndex == picked->index) return;
  }
  const TopoDS_Shape shape = vp.elementShape(*picked);
  if (shape.IsNull()) return;
  const TopoDS_Edge edge = TopoDS::Edge(shape);
  if (actionFor(*picked, edge) == EdgeAction::None) return;
  marked_.push_back({picked->objectId, picked->index, pointOnEdgeAt(vp, pos, edge)});
}

std::string EraserTool::eraseLine(const doc::ObjectId& object, const TopoDS_Edge& edge, const gp_Pnt& point,
                                  bool hide) {
  doc::Modeler& m = host_.modeler();
  const doc::Object* o = m.document().find(object);
  if (!o) return "Object not found";
  ElementRef ref{object, TopAbs_EDGE, 0};
  const EdgeAction action = actionFor(ref, edge);
  if (action == EdgeAction::None) return {};
  if (hide && action != EdgeAction::Piece) {
    const Status s = m.setEdgesHidden(object, {edge}, true);
    return s ? std::string() : s.message();
  }
  switch (action) {
    case EdgeAction::Piece: {
      auto r = m.eraseLinePiece(object, edge, point);
      return r ? std::string() : r.error();
    }
    case EdgeAction::FaceOutline: {
      if (m.eraseEdge(object, edge)) return {};
      auto r = m.eraseLinePiece(object, edge, point);
      return r ? std::string() : r.error();
    }
    case EdgeAction::Merge: {
      auto r = m.eraseEdge(object, edge);
      return r ? std::string() : r.error();
    }
    case EdgeAction::Corner: {
      const Status s = m.eraseCornerEdge(object, edge);
      return s ? std::string() : s.message();
    }
    case EdgeAction::None: break;
  }
  return {};
}

void EraserTool::clickAt(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  const auto picked = vp.pickElement(e.pos);
  vp.setHighlightedElements({});
  if (!picked) return;
  doc::Modeler& m = host_.modeler();
  const doc::ObjectId target = addressedAtLevel(m.document(), picked->objectId, host_.editingGroup());
  const TopoDS_Shape shape = picked->type == TopAbs_EDGE ? vp.elementShape(*picked) : TopoDS_Shape();
  const TopoDS_Edge edge = shape.IsNull() ? TopoDS_Edge() : TopoDS::Edge(shape);
  const EdgeAction action = target == picked->objectId ? actionFor(*picked, edge) : EdgeAction::None;
  if (action != EdgeAction::None) {
    const bool hide = (e.modifiers & Qt::ShiftModifier) && action != EdgeAction::Piece;
    const std::string error = eraseLine(picked->objectId, edge, pointOnEdgeAt(vp, e.pos, edge), hide);
    if (!error.empty()) host_.reportError(QString::fromStdString(error));
  } else if (const Status s = m.remove({target}); !s) {
    host_.reportError(QString::fromStdString(s.message()));
  }
  vp.clearHover();
}

// --- Follow Me ---------------------------------------------------------------------

QString FollowMeTool::name() const { return QObject::tr("フォローミー"); }
QCursor FollowMeTool::cursor() const { return toolCursor(CursorKind::FollowMe); }

void FollowMeTool::activate() {
  profile_.reset();
  path_.clear();
  // Edges selected before (SketchUp): they are the path. Whole lines /
  // arcs selected as objects count with all their edges.
  const doc::Document& document = host_.modeler().document();
  Viewport& vp = host_.viewport();
  std::vector<ElementRef> shown;
  for (const ElementRef& e : host_.elementSelection()) {
    if (e.type != TopAbs_EDGE) continue;
    const TopoDS_Shape edge = vp.elementShape(e);
    if (edge.IsNull()) continue;
    path_.push_back(TopoDS::Edge(edge));
    shown.push_back(e);
  }
  if (path_.empty()) {
    for (const doc::ObjectId& id : host_.selection()) {
      const doc::Object* o = document.find(id);
      if (!o || o->kind() != doc::ObjectKind::Curve) continue;
      for (const ElementRef& e : vp.allElements(id)) {
        if (e.type != TopAbs_EDGE) continue;
        const TopoDS_Shape edge = vp.elementShape(e);
        if (edge.IsNull()) continue;
        path_.push_back(TopoDS::Edge(edge));
        shown.push_back(e);
      }
    }
  }
  vp.setPickMode(PickMode::Elements);
  vp.setHighlightedElements(shown);
  host_.setMeasurement(QString(), QString());
  host_.setStatus(path_.empty() ? QObject::tr("沿わせる形（断面の面）をクリック")
                                : QObject::tr("選んだ %1 本の辺に沿わせます。断面の面をクリック").arg(path_.size()));
}

void FollowMeTool::cancel() {
  profile_.reset();
  path_.clear();
  network_.clear();
  nodes_.clear();
  start_.reset();
  traced_.clear();
  previewOk_ = false;
  host_.viewport().setHighlightedElements({});
  host_.viewport().clearPreview();
}

void FollowMeTool::buildNetwork() {
  network_.clear();
  nodes_.clear();
  start_.reset();
  if (!profile_) return;
  const doc::Document& document = host_.modeler().document();
  Viewport& vp = host_.viewport();
  const doc::ObjectId context = host_.editingGroup();
  constexpr double kJoin = 1e-4;  // as geom::pathFromEdges
  auto node = [&](const gp_Pnt& p) {
    for (std::size_t i = 0; i < nodes_.size(); ++i) {
      if (nodes_[i].Distance(p) < kJoin) return i;
    }
    nodes_.push_back(p);
    return nodes_.size() - 1;
  };
  for (const doc::Object& o : document.objects()) {
    if (o.parent != context || o.id == *profile_ || !document.isVisible(o.id)) continue;
    const doc::ObjectKind k = o.kind();
    if (k != doc::ObjectKind::Curve && k != doc::ObjectKind::Face && k != doc::ObjectKind::Shell &&
        k != doc::ObjectKind::Solid) {
      continue;
    }
    for (const ElementRef& ref : vp.allElements(o.id)) {
      if (ref.type != TopAbs_EDGE) continue;
      const TopoDS_Shape shape = vp.elementShape(ref);
      if (shape.IsNull() || BRep_Tool::Degenerated(TopoDS::Edge(shape))) continue;
      PathEdge e;
      e.object = ref.objectId;
      e.index = ref.index;
      e.edge = TopoDS::Edge(shape);
      e.a = node(BRep_Tool::Pnt(TopExp::FirstVertex(e.edge)));
      e.b = node(BRep_Tool::Pnt(TopExp::LastVertex(e.edge)));
      GProp_GProps props;
      BRepGProp::LinearProperties(e.edge, props);
      e.length = props.Mass();
      network_.push_back(e);
    }
  }
  // The path starts where it meets the profile (or as near as it comes).
  const doc::Object* profile = document.find(*profile_);
  if (!profile || nodes_.empty()) return;
  const TopoDS_Shape face = document.worldShape(*profile);
  double best = 0.0;
  for (std::size_t i = 0; i < nodes_.size(); ++i) {
    BRepExtrema_DistShapeShape dist(BRepBuilderAPI_MakeVertex(nodes_[i]).Vertex(), face);
    if (!dist.IsDone()) continue;
    if (!start_ || dist.Value() < best) {
      best = dist.Value();
      start_ = i;
    }
  }
}

std::vector<std::size_t> FollowMeTool::traceTo(std::size_t hovered) const {
  if (!start_) return {};
  // Shortest way (by length) from the start to every node.
  const std::size_t n = nodes_.size();
  std::vector<double> dist(n, std::numeric_limits<double>::infinity());
  std::vector<std::optional<std::size_t>> via(n);  // edge reaching the node
  std::vector<bool> done(n, false);
  dist[*start_] = 0.0;
  for (std::size_t round = 0; round < n; ++round) {
    std::optional<std::size_t> u;
    for (std::size_t i = 0; i < n; ++i) {
      if (!done[i] && std::isfinite(dist[i]) && (!u || dist[i] < dist[*u])) u = i;
    }
    if (!u) break;
    done[*u] = true;
    for (std::size_t k = 0; k < network_.size(); ++k) {
      const PathEdge& e = network_[k];
      if (e.a != *u && e.b != *u) continue;
      const std::size_t v = e.a == *u ? e.b : e.a;
      if (dist[*u] + e.length < dist[v]) {
        dist[v] = dist[*u] + e.length;
        via[v] = k;
      }
    }
  }
  // Through the hovered edge to its far end.
  const PathEdge& h = network_[hovered];
  const bool fromA = dist[h.a] <= dist[h.b];
  std::size_t at = fromA ? h.a : h.b;
  if (!std::isfinite(dist[at])) return {};
  std::vector<std::size_t> out{hovered};
  int guard = 0;
  while (at != *start_ && guard++ < 100000) {
    if (!via[at]) return {};
    const PathEdge& e = network_[*via[at]];
    if (*via[at] == hovered) return {};  // the shortest way already runs through it
    out.push_back(*via[at]);
    at = e.a == at ? e.b : e.a;
  }
  std::reverse(out.begin(), out.end());
  return out;
}

void FollowMeTool::showTrace() {
  Viewport& vp = host_.viewport();
  std::vector<ElementRef> shown;
  std::vector<TopoDS_Edge> edges;
  for (std::size_t k : traced_) {
    shown.push_back(ElementRef{network_[k].object, TopAbs_EDGE, network_[k].index});
    edges.push_back(network_[k].edge);
  }
  vp.setHighlightedElements(shown);
  previewOk_ = false;
  if (edges.empty() || !profile_) {
    vp.clearPreview();
    return;
  }
  // The same calculation the click makes (Modeler::followMe).
  const doc::Document& document = host_.modeler().document();
  const doc::Object* profile = document.find(*profile_);
  if (!profile) return;
  const TopoDS_Shape face = document.worldShape(*profile);
  GProp_GProps props;
  BRepGProp::SurfaceProperties(face, props);
  auto wire = geom::pathFromEdges(edges, props.CentreOfMass());
  auto swept = wire ? geom::sweep(face, wire.value()) : Result<TopoDS_Shape>::failure(wire.error());
  if (!swept) {
    vp.clearPreview();
    host_.setStatus(QObject::tr("この経路では作れません: %1").arg(QString::fromStdString(swept.error())));
    return;
  }
  vp.setPreview(swept.value(), true);
  previewOk_ = true;
  host_.setStatus(QObject::tr("経路 %1 本をなぞっています。終点でクリックして確定、Esc で中止").arg(traced_.size()));
}

void FollowMeTool::finishTrace() {
  doc::Modeler& m = host_.modeler();
  std::vector<TopoDS_Edge> edges;
  for (std::size_t k : traced_) edges.push_back(network_[k].edge);
  const doc::ObjectId profileId = *profile_;
  const auto swept = m.followMe(profileId, edges);
  if (!swept) {
    // Profile and path as they were; tracing goes on.
    host_.reportError(QObject::tr("フォローミーに失敗しました: %1").arg(QString::fromStdString(swept.error())));
    return;
  }
  cancel();
  host_.setStatus(QObject::tr("断面を沿わせました（断面の寸法はパネルで変更できます）"));
}

void FollowMeTool::mouseMove(const ToolEvent& e) {
  const auto picked = host_.viewport().pickElement(e.pos);
  const doc::Object* o = picked ? host_.modeler().document().find(picked->objectId) : nullptr;
  if (!profile_) {
    const QString pick = path_.empty() ? QObject::tr("沿わせる形（断面の面）をクリック")
                                       : QObject::tr("選んだ %1 本の辺に沿わせます。断面の面をクリック").arg(path_.size());
    host_.setStatus(o && o->kind() == doc::ObjectKind::Face ? QObject::tr("この面を断面にします") : pick);
    return;
  }
  // Tracing: the edge under the cursor extends (or shortens) the path.
  if (picked && picked->type == TopAbs_EDGE) {
    for (std::size_t k = 0; k < network_.size(); ++k) {
      if (network_[k].object != picked->objectId || network_[k].index != picked->index) continue;
      const auto path = traceTo(k);
      if (path.empty()) {
        host_.setStatus(QObject::tr("この辺は断面からつながっていません"));
        return;
      }
      if (path != traced_) {
        traced_ = path;
        showTrace();
      }
      return;
    }
  }
  if (traced_.empty()) {
    if (o && o->kind() == doc::ObjectKind::Solid && picked->type == TopAbs_FACE) {
      host_.setStatus(QObject::tr("この面の輪郭を一周させます（巾木・笠木など）"));
    } else {
      host_.setStatus(QObject::tr("断面につながる辺をなぞり、終点でクリック　Esc：やめる\n立体の面をクリックすると、面の輪郭を一周します"));
    }
  }
}

void FollowMeTool::mousePress(const ToolEvent& e) {
  const auto picked = host_.viewport().pickElement(e.pos);
  doc::Modeler& m = host_.modeler();
  const doc::Object* o = picked ? m.document().find(picked->objectId) : nullptr;
  if (!profile_) {
    if (!o) return;
    if (o->kind() != doc::ObjectKind::Face) {
      host_.reportError(QObject::tr("断面には面（押し出す前の形）を選びます"));
      return;
    }
    // Copied: `o` points into the document, which the sweep changes.
    const doc::ObjectId profileId = o->id;
    if (!path_.empty()) {
      // The path was selected first: run now.
      const auto swept = m.followMe(profileId, path_);
      if (!swept) {
        // Profile and path stay as they were; the user can pick another face.
        host_.reportError(QObject::tr("フォローミーに失敗しました: %1").arg(QString::fromStdString(swept.error())));
        return;
      }
      cancel();
      host_.setStatus(QObject::tr("断面を沿わせました（断面の寸法はパネルで変更できます）"));
      return;
    }
    profile_ = profileId;
    buildNetwork();
    traced_.clear();
    host_.viewport().setHighlightedElements({*picked});
    host_.setStatus(QObject::tr("断面につながる辺をなぞり、終点でクリック　Esc：やめる\n立体の面をクリックすると、面の輪郭を一周します"));
    return;
  }
  // The traced path: made as previewed.
  if (!traced_.empty()) {
    mouseMove(e);  // the end under the cursor now
    if (!previewOk_) {
      host_.reportError(QObject::tr("この経路では作れません（理由はステータスに表示）。経路をなぞり直すか Esc"));
      return;
    }
    finishTrace();
    return;
  }
  if (!o) return;
  Result<doc::ObjectId> swept = Result<doc::ObjectId>::failure("");
  if (o->kind() == doc::ObjectKind::Curve) {
    const doc::ObjectId pathId = o->id;
    swept = m.followMe(*profile_, pathId);
  } else if (picked->type == TopAbs_FACE) {
    const TopoDS_Shape face = host_.viewport().elementShape(*picked);
    swept = m.followMe(*profile_, BRepTools::OuterWire(TopoDS::Face(face)));
  } else {
    host_.reportError(QObject::tr("パスには線・円弧・曲線か、ソリッドの面を選びます"));
    return;
  }
  cancel();
  if (!swept) {
    host_.reportError(QObject::tr("フォローミーに失敗しました: %1").arg(QString::fromStdString(swept.error())));
    return;
  }
  host_.setStatus(QObject::tr("断面を沿わせました（断面の寸法はパネルで変更できます）"));
}

// --- Paint ---------------------------------------------------------------------------

QString PaintTool::name() const { return QObject::tr("ペイント"); }
QCursor PaintTool::cursor() const { return toolCursor(CursorKind::Paint); }

QString PaintTool::materialName() const {
  if (!chosen_) return QObject::tr("マテリアル未選択");
  const doc::Material* m = host_.modeler().document().findMaterial(material_);
  return m ? QStringLiteral("「%1」").arg(QString::fromStdString(m->name)) : QObject::tr("マテリアルなし（継承に戻す）");
}

void PaintTool::activate() {
  host_.viewport().setPickMode(PickMode::Faces);
  host_.setMeasurement(QString(), QString());
  if (!chosen_) {
    host_.showMaterials();
    host_.setStatus(QObject::tr("右の「マテリアル」で選んでから、面をクリックして塗る\n"
                                "定番から選ぶと、そのまま追加されます"));
    return;
  }
  host_.setStatus(QObject::tr("%1　クリック：面に　Ctrl+クリック：部材全体　Alt+クリック：拾う\n"
                              "マテリアルは右の「マテリアル」パネルで選びます")
                      .arg(materialName()));
}

void PaintTool::mouseMove(const ToolEvent& e) {
  const auto pick = host_.viewport().pickFace(e.pos);
  if (!pick) return;
  const doc::Document& document = host_.modeler().document();
  const doc::ObjectId target = addressedAtLevel(document, pick->objectId, host_.editingGroup());
  const doc::Object* t = document.find(target);
  const bool whole = target != pick->objectId || (t && t->kind() == doc::ObjectKind::Instance) ||
                     (e.modifiers & Qt::ControlModifier);
  const QString what = whole ? QObject::tr("「%1」全体").arg(objectName(host_, target))
                             : QObject::tr("この面");
  host_.setStatus(QObject::tr("クリックで%1を %2 に（Ctrl：部材全体 / Alt：拾う）").arg(what, materialName()));
}

void PaintTool::mousePress(const ToolEvent& e) {
  const auto pick = host_.viewport().pickFace(e.pos);
  if (!pick) return;
  doc::Modeler& m = host_.modeler();
  const doc::Document& document = m.document();
  if (e.modifiers & Qt::AltModifier) {
    const auto at = m.materialAt(pick->objectId, pick->face);
    if (!at) return;
    material_ = at->material;
    chosen_ = true;
    host_.materialPicked(material_);
    host_.setStatus(QObject::tr("%1 を拾いました（クリックで塗る）").arg(materialName()));
    return;
  }
  if (!chosen_) {
    host_.showMaterials();
    host_.reportError(QObject::tr("先に右の「マテリアル」パネルで塗るマテリアルを選びます"));
    return;
  }
  // At the current editing level: a group / component as a whole, an
  // object's single face, or (Ctrl) the whole object.
  const doc::ObjectId target = addressedAtLevel(document, pick->objectId, host_.editingGroup());
  const doc::Object* t = document.find(target);
  if (!t) return;
  const bool whole =
      target != pick->objectId || t->kind() == doc::ObjectKind::Instance || (e.modifiers & Qt::ControlModifier);
  const Status s = whole ? m.assignMaterial({target}, material_) : m.paintFaces(target, {pick->face}, material_);
  if (!s) host_.reportError(QString::fromStdString(s.message()));
}

// ---------------------------------------------------------------------------
// SurfaceTool (docs/47)

namespace {

const Quantity_Color kRail1(0.86, 0.18, 0.18, Quantity_TOC_RGB);
const Quantity_Color kRail2(0.15, 0.62, 0.22, Quantity_TOC_RGB);
const Quantity_Color kProfile(0.18, 0.42, 0.92, Quantity_TOC_RGB);
const Quantity_Color kEdgePick(0.85, 0.2, 0.75, Quantity_TOC_RGB);
const Quantity_Color kFacePick(0.95, 0.55, 0.1, Quantity_TOC_RGB);

// The size each kind used last (remembered while the program runs).
double& lastSize(SurfaceTool::Kind kind) {
  static double sizes[6] = {0, 0, 0, 10.0, 10.0, 10.0};
  return sizes[static_cast<int>(kind)];
}

}  // namespace

QString SurfaceTool::name() const {
  switch (kind_) {
    case Kind::Sweep2: return QObject::tr("2 レールスイープ");
    case Kind::EdgeSurface: return QObject::tr("縁から面");
    case Kind::Patch: return QObject::tr("パッチ");
    case Kind::Fillet: return QObject::tr("フィレット");
    case Kind::Chamfer: return QObject::tr("面取り");
    case Kind::Shell: return QObject::tr("シェル（くり抜き）");
  }
  return {};
}

QCursor SurfaceTool::cursor() const {
  return toolCursor(edgeKind() ? CursorKind::Fillet : kind_ == Kind::Shell ? CursorKind::Offset : CursorKind::FollowMe);
}

QString SurfaceTool::sizeLabel() const {
  if (kind_ == Kind::Fillet) return QObject::tr("半径");
  if (kind_ == Kind::Chamfer) return QObject::tr("面取り");
  if (kind_ == Kind::Shell) return QObject::tr("厚み");
  return {};
}

void SurfaceTool::activate() {
  picks_.clear();
  target_.reset();
  mode_.reset();
  allCorners_ = false;
  recentLines_.reset();
  size_ = lastSize(kind_);
  recentObject_.clear();
  recentKey_.clear();
  Viewport& vp = host_.viewport();
  vp.setPickMode(PickMode::Elements);
  const doc::Document& document = host_.modeler().document();
  // Selected first (either order works): the inputs, in selection order.
  for (const ElementRef& e : host_.elementSelection()) {
    const doc::Object* o = document.find(e.objectId);
    if (!o) continue;
    const TopoDS_Shape shape = vp.elementShape(e);
    if (shape.IsNull()) continue;
    Pick p{e.objectId, static_cast<int>(e.type), e.index, false, shape};
    if (curveKind() && e.type == TopAbs_EDGE) {
      if (o->kind() == doc::ObjectKind::Curve) {
        p.whole = true;
        p.shape = document.worldShape(*o);
      }
      bool dup = false;
      for (const Pick& q : picks_) dup |= q.whole && p.whole && q.object == p.object;
      if (!dup) picks_.push_back(p);
    } else if (edgeKind() && e.type == TopAbs_EDGE &&
               (o->kind() == doc::ObjectKind::Solid || o->kind() == doc::ObjectKind::Face)) {
      if (target_ && *target_ != e.objectId) continue;
      target_ = e.objectId;
      mode_ = o->kind() == doc::ObjectKind::Solid ? Mode::Solid : Mode::Face;
      picks_.push_back(p);
    } else if (kind_ == Kind::Shell && e.type == TopAbs_FACE && o->kind() == doc::ObjectKind::Solid) {
      if (target_ && *target_ != e.objectId) continue;
      target_ = e.objectId;
      picks_.push_back(p);
    }
  }
  for (const doc::ObjectId& id : host_.wholeSelection()) {
    const doc::Object* o = document.find(id);
    if (!o) continue;
    if (curveKind() && (o->kind() == doc::ObjectKind::Curve || (kind_ == Kind::Sweep2 && o->kind() == doc::ObjectKind::Face))) {
      picks_.push_back(Pick{id, TopAbs_EDGE, 1, true, document.worldShape(*o)});
    } else if (kind_ == Kind::Shell && o->kind() == doc::ObjectKind::Solid && !target_) {
      target_ = id;  // the whole solid: a closed hollow unless faces are clicked
    } else if (edgeKind() && o->kind() == doc::ObjectKind::Face && !target_) {
      target_ = id;  // a flat face selected: all its corners
      mode_ = Mode::Face;
      allCorners_ = true;
    }
  }
  if (kind_ == Kind::EdgeSurface && picks_.size() > 4) picks_.resize(4);
  if (kind_ == Kind::Sweep2 && picks_.size() == 2) takeTouchingProfiles();
  if (!sizeLabel().isEmpty()) {
    host_.beginTextEntry(sizeLabel(), QString::number(size_, 'g', 6));
  } else {
    host_.setMeasurement(QString(), QString());
  }
  refresh();
}

void SurfaceTool::cancel() {
  picks_.clear();
  target_.reset();
  mode_.reset();
  allCorners_ = false;
  previewOk_ = false;
  previewError_.clear();
  Viewport& vp = host_.viewport();
  vp.setRoleShapes({});
  vp.setHighlightedElements({});
  vp.clearPreview();
}

bool SurfaceTool::stepBack() {
  if (allCorners_) {
    allCorners_ = false;
    target_.reset();
    mode_.reset();
    refresh();
    return true;
  }
  if (picks_.empty()) {
    if (target_) {
      target_.reset();
      mode_.reset();
      refresh();
      return true;
    }
    return false;
  }
  picks_.pop_back();
  if (picks_.empty() && kind_ != Kind::Shell) {
    target_.reset();
    mode_.reset();
  }
  refresh();
  return true;
}

QString SurfaceTool::prompt() const {
  const std::size_t n = picks_.size();
  switch (kind_) {
    case Kind::Sweep2:
      if (n == 0) return QObject::tr("1 本目のレール（赤）をクリック");
      if (n == 1) return QObject::tr("2 本目のレール（緑）をクリック");
      if (n == 2) return QObject::tr("断面の線（青）をクリック（何本でも）");
      return QObject::tr("断面 %1 本。さらに断面をクリック、Enter で作成、Esc で 1 つ戻る").arg(n - 2);
    case Kind::EdgeSurface:
      if (n < 2) return QObject::tr("縁の線または辺を 2〜4 本クリック（%1 本目）").arg(n + 1);
      return QObject::tr("%1 本選択。Enter で作成（4 本目をクリックするとすぐ作成）").arg(n);
    case Kind::Patch:
      if (n == 0) return QObject::tr("閉じた輪郭になる線・辺をクリック");
      return QObject::tr("%1 本選択。輪郭が閉じたら Enter で作成").arg(n);
    case Kind::Fillet:
    case Kind::Chamfer: {
      const QString now = QString::number(size_, 'g', 6) + QStringLiteral(" mm");
      if (mode_ == Mode::Lines) {
        return QObject::tr("クリック：もう 1 本の線の、残す側（%1 %2、0 で角だけ）").arg(sizeLabel(), now);
      }
      if (mode_ == Mode::Face) {
        const std::size_t c = corners().size();
        if (c == 0) return QObject::tr("となりの辺もクリック（Shift で追加）。面をクリックすると全部の角");
        return QObject::tr("角 %1 か所。%2を入力して Enter（今: %3）").arg(c).arg(sizeLabel(), now);
      }
      if (n == 0) {
        return QObject::tr("クリック：辺・面・線（%1 %2）\n立体の面はまわりの辺、平らな面は全部の角、線は 2 本で角になります")
            .arg(sizeLabel(), now);
      }
      return QObject::tr("辺 %1 本。%2を入力して Enter（今: %3）").arg(n).arg(sizeLabel(), now);
    }
    case Kind::Shell:
      if (!target_) return QObject::tr("開けたい面をクリック（Shift で追加。立体だけ選ぶと閉じた空洞）");
      return QObject::tr("開ける面 %1 枚%2。厚みを入力して Enter（今: %3）")
          .arg(n)
          .arg(n == 0 ? QObject::tr("（閉じた空洞）") : QString())
          .arg(QString::number(size_, 'g', 6) + QStringLiteral(" mm"));
  }
  return {};
}

QString SurfaceTool::constraintText() const {
  if (kind_ == Kind::Sweep2) return QObject::tr("赤: レール 1 ｜ 緑: レール 2 ｜ 青: 断面");
  if (target_) {
    const doc::Object* o = host_.modeler().document().find(*target_);
    if (o) return QObject::tr("対象: %1").arg(QString::fromStdString(doc::shownName(o->name)));
  }
  return {};
}

std::optional<SurfaceTool::Pick> SurfaceTool::pickAt(const ToolEvent& e, QString* why) const {
  Viewport& vp = host_.viewport();
  const auto ref = vp.pickElement(e.pos);
  if (!ref) {
    *why = QObject::tr("何もありません");
    return std::nullopt;
  }
  const doc::Document& document = host_.modeler().document();
  const doc::Object* o = document.find(ref->objectId);
  if (!o) return std::nullopt;
  const TopoDS_Shape shape = vp.elementShape(*ref);
  if (shape.IsNull()) return std::nullopt;
  Pick p{ref->objectId, static_cast<int>(ref->type), ref->index, false, shape};
  if (curveKind()) {
    if (o->kind() == doc::ObjectKind::Curve) {
      // A curve is taken whole (all its pieces), as Rhino picks curves.
      p.whole = true;
      p.shape = document.worldShape(*o);
      return p;
    }
    if (ref->type == TopAbs_EDGE) return p;
    if (kind_ == Kind::Sweep2 && o->kind() == doc::ObjectKind::Face && picks_.size() >= 2) {
      p.whole = true;  // a face as the profile
      p.shape = document.worldShape(*o);
      return p;
    }
    *why = QObject::tr("線か辺をクリックします");
    return std::nullopt;
  }
  if (edgeKind()) {
    // Lines (AutoCAD): a piece of a line object, and where on it.
    if (const auto* line = std::get_if<doc::PolylineCurve>(&o->recipe.base);
        line && o->recipe.modifiers.empty() && ref->type == TopAbs_EDGE) {
      if (mode_ && *mode_ != Mode::Lines) {
        *why = QObject::tr("線は、立体・面とは別にフィレットします（Esc で選び直し）");
        return std::nullopt;
      }
      const TopoDS_Edge edge = TopoDS::Edge(shape);
      const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(edge)), b = BRep_Tool::Pnt(TopExp::LastVertex(edge));
      const gp_Trsf w = document.worldTransform(*o);
      double best = 1e300;
      for (std::size_t i = 0; i + 1 < line->points.size(); ++i) {
        const gp_Pnt p0 = line->points[i].Transformed(w), p1 = line->points[i + 1].Transformed(w);
        const double d = std::min(p0.Distance(a) + p1.Distance(b), p0.Distance(b) + p1.Distance(a));
        if (d < best) best = d, p.segment = i;
      }
      // The point of the piece nearest the cursor on screen.
      double nearest = 1e300;
      for (int i = 0; i <= 200; ++i) {
        const gp_Pnt q(a.XYZ() + (b.XYZ() - a.XYZ()) * (i / 200.0));
        const QPoint s = host_.viewport().toWidget(q) - e.pos;
        const double d = double(s.x()) * s.x() + double(s.y()) * s.y();
        if (d < nearest) nearest = d, p.clicked = q;
      }
      return p;
    }
    const bool solid = o->kind() == doc::ObjectKind::Solid, flat = o->kind() == doc::ObjectKind::Face;
    if (!solid && !flat) {
      *why = QObject::tr("立体の辺、平らな面の辺、または線をクリックします");
      return std::nullopt;
    }
    if (mode_ && *mode_ != (solid ? Mode::Solid : Mode::Face)) {
      *why = QObject::tr("立体・平らな面・線は別々にフィレットします（Esc で選び直し）");
      return std::nullopt;
    }
  } else if (o->kind() != doc::ObjectKind::Solid) {
    *why = QObject::tr("立体（ソリッド）をクリックします");
    return std::nullopt;
  }
  if (addressedIn(document, ref->objectId, host_.editingGroup()) != ref->objectId) {
    *why = QObject::tr("グループの中の物は、グループを開いて（ダブルクリック）から");
    return std::nullopt;
  }
  if (kind_ == Kind::Shell && ref->type != TopAbs_FACE) {
    *why = QObject::tr("面をクリックします");
    return std::nullopt;
  }
  return p;
}

void SurfaceTool::addPick(const Pick& p, bool add) {
  if (edgeKind()) {
    const doc::Document& document = host_.modeler().document();
    const doc::Object* o = document.find(p.object);
    if (!o) return;
    if (o->kind() == doc::ObjectKind::Curve) {
      mode_ = Mode::Lines;
      if (!picks_.empty() && picks_.back().object == p.object && picks_.back().segment == p.segment) {
        host_.setStatus(QObject::tr("もう 1 本の線をクリックします"));
        return;
      }
      picks_.push_back(p);
      return;
    }
    mode_ = o->kind() == doc::ObjectKind::Solid ? Mode::Solid : Mode::Face;
    if (p.type == TopAbs_FACE) {
      if (*mode_ == Mode::Face) {
        // The flat face clicked: all its corners.
        target_ = p.object;
        picks_.clear();
        allCorners_ = true;
        return;
      }
      // A face of a solid: its outline's edges, at once.
      if (target_ && *target_ != p.object) {
        if (add) return;
        picks_.clear();
      }
      if (!add) picks_.clear();
      target_ = p.object;
      Viewport& vp = host_.viewport();
      for (TopExp_Explorer x(p.shape, TopAbs_EDGE); x.More(); x.Next()) {
        for (const ElementRef& r : vp.allElements(p.object)) {
          if (r.type != TopAbs_EDGE) continue;
          const TopoDS_Shape edge = vp.elementShape(r);
          if (edge.IsNull() || !edge.IsSame(x.Current())) continue;
          const bool have = std::any_of(picks_.begin(), picks_.end(), [&](const Pick& q) { return q.index == r.index; });
          if (!have) picks_.push_back(Pick{p.object, TopAbs_EDGE, r.index, false, edge});
        }
      }
      return;
    }
    allCorners_ = false;
  }
  if (!curveKind()) {
    if (target_ && *target_ != p.object) {
      if (add) {
        host_.setStatus(QObject::tr("1 つの立体の辺・面だけを選べます"));
        return;
      }
      picks_.clear();
    }
    target_ = p.object;
    auto same = std::find_if(picks_.begin(), picks_.end(),
                             [&](const Pick& q) { return q.type == p.type && q.index == p.index; });
    if (add) {
      if (same != picks_.end()) picks_.erase(same); else picks_.push_back(p);
    } else {
      picks_ = {p};
    }
    return;
  }
  for (const Pick& q : picks_) {
    if (q.object == p.object && (q.whole ? p.whole : (!p.whole && q.index == p.index))) {
      host_.setStatus(QObject::tr("もう選んであります（Esc で 1 つ戻る）"));
      return;
    }
  }
  picks_.push_back(p);
}

void SurfaceTool::takeTouchingProfiles() {
  // Curves at this level touching both rails: the profiles, taken at once.
  const doc::Document& document = host_.modeler().document();
  const doc::ObjectId context = host_.editingGroup();
  for (const doc::Object& o : document.objects()) {
    if (o.parent != context || o.kind() != doc::ObjectKind::Curve || !document.isVisible(o.id)) continue;
    if (o.id == picks_[0].object || o.id == picks_[1].object) continue;
    const TopoDS_Shape c = document.worldShape(o);
    bool touches = true;
    for (int r = 0; r < 2 && touches; ++r) {
      BRepExtrema_DistShapeShape d(c, picks_[r].shape);
      touches = d.IsDone() && d.Value() < 1e-3;
    }
    if (touches) picks_.push_back(Pick{o.id, TopAbs_EDGE, 1, true, c});
  }
}

std::vector<doc::Modeler::CurvePick> SurfaceTool::curvePicks(std::size_t from, std::size_t to) const {
  std::vector<doc::Modeler::CurvePick> out;
  for (std::size_t i = from; i < to && i < picks_.size(); ++i) {
    const Pick& p = picks_[i];
    if (p.whole) out.push_back({p.object, std::nullopt});
    else out.push_back({p.object, TopoDS::Edge(p.shape)});
  }
  return out;
}

std::vector<gp_Pnt> SurfaceTool::corners() const {
  std::vector<gp_Pnt> out;
  if (mode_ != Mode::Face || !target_) return out;
  if (allCorners_) {
    const doc::Object* o = host_.modeler().document().find(*target_);
    if (!o) return out;
    TopExp_Explorer f(host_.modeler().document().worldShape(*o), TopAbs_FACE);
    if (f.More()) out = geom::faceCorners(TopoDS::Face(f.Current()));
    return out;
  }
  // Each two picked edges meeting at a point: that corner.
  auto ends = [](const TopoDS_Shape& e) {
    const TopoDS_Edge edge = TopoDS::Edge(e);
    return std::make_pair(BRep_Tool::Pnt(TopExp::FirstVertex(edge)), BRep_Tool::Pnt(TopExp::LastVertex(edge)));
  };
  for (std::size_t i = 0; i < picks_.size(); ++i) {
    for (std::size_t j = i + 1; j < picks_.size(); ++j) {
      const auto [a0, a1] = ends(picks_[i].shape);
      const auto [b0, b1] = ends(picks_[j].shape);
      for (const gp_Pnt& a : {a0, a1}) {
        for (const gp_Pnt& b : {b0, b1}) {
          if (a.Distance(b) < 1e-6 && std::none_of(out.begin(), out.end(), [&](const gp_Pnt& c) { return c.Distance(a) < 1e-6; })) {
            out.push_back(a);
          }
        }
      }
    }
  }
  return out;
}

void SurfaceTool::refresh() {
  Viewport& vp = host_.viewport();
  // Roles by colour.
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> roles;
  for (std::size_t i = 0; i < picks_.size(); ++i) {
    Quantity_Color c = kProfile;
    if (kind_ == Kind::Sweep2) c = i == 0 ? kRail1 : i == 1 ? kRail2 : kProfile;
    if (edgeKind()) c = kEdgePick;
    if (kind_ == Kind::Shell) c = kFacePick;
    roles.push_back({picks_[i].shape, c});
  }
  vp.setRoleShapes(roles);
  // The preview: the same calculation the command makes.
  previewOk_ = false;
  previewError_.clear();
  Result<TopoDS_Shape> made = Result<TopoDS_Shape>::failure("");
  const doc::Document& document = host_.modeler().document();
  auto shapes = [&](std::size_t from) {
    std::vector<TopoDS_Shape> out;
    for (std::size_t i = from; i < picks_.size(); ++i) out.push_back(picks_[i].shape);
    return out;
  };
  bool ready = false;
  if (kind_ == Kind::Sweep2 && picks_.size() >= 3) {
    ready = true;
    auto r1 = geom::curveWire(picks_[0].shape), r2 = geom::curveWire(picks_[1].shape);
    made = !r1 ? Result<TopoDS_Shape>::failure(r1.error())
           : !r2 ? Result<TopoDS_Shape>::failure(r2.error())
                 : geom::sweep2(*r1, *r2, shapes(2));
  } else if (kind_ == Kind::EdgeSurface && picks_.size() >= 2) {
    ready = true;
    made = geom::surfaceFromEdges(shapes(0));
  } else if (kind_ == Kind::Patch && !picks_.empty()) {
    ready = true;
    made = geom::patchSurface(shapes(0));
  } else if ((edgeKind() && mode_ != Mode::Lines && target_ && (!picks_.empty() || allCorners_)) ||
             (kind_ == Kind::Shell && target_)) {
    ready = true;
    const doc::Object* o = document.find(*target_);
    if (o) {
      const TopoDS_Shape solid = document.worldShape(*o);
      if (edgeKind() && mode_ == Mode::Face) {
        const auto c = corners();
        if (c.empty()) ready = false;
        else made = geom::roundCorners(solid, c, size_, kind_ == Kind::Chamfer);
      } else if (edgeKind()) {
        std::vector<TopoDS_Edge> edges;
        for (const Pick& p : picks_) edges.push_back(TopoDS::Edge(p.shape));
        made = geom::roundEdges(solid, edges, size_, kind_ == Kind::Chamfer);
      } else {
        std::vector<TopoDS_Face> faces;
        for (const Pick& p : picks_) faces.push_back(TopoDS::Face(p.shape));
        made = geom::shellSolid(solid, faces, size_);
      }
    }
  }
  if (ready && made) {
    previewOk_ = true;
    vp.setPreview(*made, true);
  } else {
    vp.clearPreview();
    if (ready) previewError_ = reasonWords(QString::fromStdString(made.error()));
  }
  QString status = prompt();
  if (!previewError_.isEmpty()) status = hintWith(status, QObject::tr(" ｜ まだ作れません: %1").arg(previewError_));
  host_.setStatus(status);
}

void SurfaceTool::mousePress(const ToolEvent& e) {
  QString why;
  const auto p = pickAt(e, &why);
  if (!p) {
    if (!why.isEmpty()) host_.setStatus(hintWith(prompt(), QObject::tr(" ｜ %1").arg(why)));
    return;
  }
  recent_.clear();  // a new input: a value typed now is for it
  addPick(*p, (e.modifiers & Qt::ShiftModifier) != 0);
  if (kind_ == Kind::Sweep2 && picks_.size() == 2) takeTouchingProfiles();
  refresh();
  if (mode_ == Mode::Lines && picks_.size() == 2) {
    commit();  // AutoCAD: the second line joins them at once
    return;
  }
  if (kind_ == Kind::EdgeSurface && picks_.size() == 4) commit();
}

bool SurfaceTool::mouseDoubleClick(const ToolEvent& e) {
  if (!edgeKind() || !target_ || picks_.empty() || mode_ != Mode::Solid) return false;
  // The run of edges joining the last one smoothly (tangent), as a rounded
  // corner or a chain of arcs is filleted in one go.
  const doc::Document& document = host_.modeler().document();
  const doc::Object* o = document.find(*target_);
  if (!o) return false;
  Viewport& vp = host_.viewport();
  std::vector<ElementRef> refs;
  std::vector<TopoDS_Edge> edges;
  for (const ElementRef& r : vp.allElements(*target_)) {
    if (r.type != TopAbs_EDGE) continue;
    const TopoDS_Shape s = vp.elementShape(r);
    if (s.IsNull() || BRep_Tool::Degenerated(TopoDS::Edge(s))) continue;
    refs.push_back(r);
    edges.push_back(TopoDS::Edge(s));
  }
  auto tangentAt = [](const TopoDS_Edge& edge, const gp_Pnt& at) -> std::optional<gp_Dir> {
    BRepAdaptor_Curve c(edge);
    for (double u : {c.FirstParameter(), c.LastParameter()}) {
      gp_Pnt p;
      gp_Vec t;
      c.D1(u, p, t);
      if (p.Distance(at) < 1e-3 && t.Magnitude() > 1e-12) return gp_Dir(t);
    }
    return std::nullopt;
  };
  std::vector<bool> taken(edges.size(), false);
  for (std::size_t i = 0; i < edges.size(); ++i) {
    for (const Pick& p : picks_) taken[i] = taken[i] || refs[i].index == p.index;
  }
  bool grew = true;
  while (grew) {
    grew = false;
    for (std::size_t i = 0; i < edges.size(); ++i) {
      if (!taken[i]) continue;
      for (const TopoDS_Vertex& v : {TopExp::FirstVertex(edges[i]), TopExp::LastVertex(edges[i])}) {
        const gp_Pnt at = BRep_Tool::Pnt(v);
        const auto ti = tangentAt(edges[i], at);
        if (!ti) continue;
        for (std::size_t j = 0; j < edges.size(); ++j) {
          if (taken[j]) continue;
          const auto tj = tangentAt(edges[j], at);
          if (tj && ti->IsParallel(*tj, 1.0 * M_PI / 180)) {
            taken[j] = true;
            picks_.push_back(Pick{*target_, TopAbs_EDGE, refs[j].index, false, edges[j]});
            grew = true;
          }
        }
      }
    }
  }
  (void)e;
  refresh();
  return true;
}

void SurfaceTool::commit() {
  doc::Modeler& m = host_.modeler();
  if (curveKind()) {
    Result<doc::ObjectId> made = Result<doc::ObjectId>::failure("");
    if (kind_ == Kind::Sweep2) {
      if (picks_.size() < 3) {
        host_.reportError(QObject::tr("レール 2 本と断面 1 本以上が必要です"));
        return;
      }
      const auto c = curvePicks(0, picks_.size());
      made = m.sweep2(c[0], c[1], std::vector<doc::Modeler::CurvePick>(c.begin() + 2, c.end()));
    } else {
      made = m.surfaceFromCurves(curvePicks(0, picks_.size()), kind_ == Kind::Patch);
    }
    if (!made) {
      host_.reportError(QObject::tr("%1を作れませんでした: %2").arg(name(), QString::fromStdString(made.error())));
      return;
    }
    // The inputs stay (Rhino): a new object, selected.
    picks_.clear();
    host_.setSelection({*made});
    refresh();
    host_.setStatus(QObject::tr("%1を作りました（入力の線はそのまま残ります）。続けて次をクリック").arg(name()));
    return;
  }
  if (mode_ == Mode::Lines) {
    if (picks_.size() < 2) {
      host_.reportError(QObject::tr("線をもう 1 本クリックします"));
      return;
    }
    const doc::Modeler::LinePick a{picks_[0].object, picks_[0].segment, picks_[0].clicked};
    const doc::Modeler::LinePick b{picks_[1].object, picks_[1].segment, picks_[1].clicked};
    recent_.begin(m);
    auto joined = m.filletLines(a, b, size_, kind_ == Kind::Chamfer);
    picks_.clear();
    mode_.reset();
    if (!joined) {
      refresh();
      host_.reportError(QObject::tr("%1できませんでした: %2").arg(name(), QString::fromStdString(joined.error())));
      return;
    }
    lastSize(kind_) = size_;
    recent_.mark(m);
    recentLines_ = std::make_pair(a, b);
    recentKey_.clear();
    refresh();
    host_.beginTextEntry(sizeLabel(), QString::number(size_, 'g', 6));
    host_.setStatus(QObject::tr("線をつなぎました。すぐに数値を打つと%1を変えられます。続けて次の線をクリック").arg(sizeLabel()));
    return;
  }
  if (!target_ || (edgeKind() && picks_.empty() && !allCorners_)) {
    host_.reportError(edgeKind() ? QObject::tr("辺・面・線をクリックします") : QObject::tr("立体の面をクリックします"));
    return;
  }
  const doc::ObjectId target = *target_;
  Result<std::string> key = Result<std::string>::failure("");
  recent_.begin(m);
  if (edgeKind() && mode_ == Mode::Face) {
    key = m.roundCorners(target, corners(), size_, kind_ == Kind::Chamfer);
  } else if (edgeKind()) {
    std::vector<TopoDS_Edge> edges;
    for (const Pick& p : picks_) edges.push_back(TopoDS::Edge(p.shape));
    key = m.roundEdges(target, edges, size_, kind_ == Kind::Chamfer);
  } else {
    std::vector<TopoDS_Face> faces;
    for (const Pick& p : picks_) faces.push_back(TopoDS::Face(p.shape));
    key = m.shellSolid(target, faces, size_);
  }
  if (!key) {
    host_.reportError(QObject::tr("%1できませんでした: %2").arg(name(), QString::fromStdString(key.error())));
    return;
  }
  lastSize(kind_) = size_;
  recent_.mark(m);
  recentObject_ = target;
  recentKey_ = *key;
  recentLines_.reset();
  picks_.clear();
  target_.reset();
  mode_.reset();
  allCorners_ = false;
  host_.setSelection({target});
  refresh();
  host_.beginTextEntry(sizeLabel(), QString::number(size_, 'g', 6));
  host_.setStatus(QObject::tr("%1しました。すぐに数値を打つと%2を変えられます（あとからはプロパティで）")
                      .arg(name(), sizeLabel()));
}

void SurfaceTool::applyMeasurement(const QString& text) {
  if (text.trimmed().isEmpty()) {
    commit();
    return;
  }
  if (sizeLabel().isEmpty()) return;
  const auto value = units::parseLength(text.toStdString());
  // Lines may meet with no arc (0, AutoCAD's R0).
  const bool zeroOk = edgeKind() && (mode_ == Mode::Lines || (picks_.empty() && !target_ && recentLines_));
  if (!value || !(*value > 0 || (zeroOk && *value == 0) || (edgeKind() && *value == 0 && !target_))) {
    host_.reportError(QObject::tr("%1は正の長さで入力します").arg(sizeLabel()));
    return;
  }
  doc::Modeler& m = host_.modeler();
  if (picks_.empty() && !target_ && recentLines_ && recent_.fresh(m)) {
    // The two lines just joined: joined again with the new size, the same undo step.
    const auto [a, b] = *recentLines_;
    const bool chamfer = kind_ == Kind::Chamfer;
    std::string why;
    const Status s = recent_.replace(m, [&]() -> Status {
      auto r = m.filletLines(a, b, *value, chamfer);
      if (!r) why = r.error();
      return r ? Status::success() : Status::failure(r.error());
    });
    if (!s) {
      host_.reportError(QObject::tr("%1を変えられませんでした: %2").arg(sizeLabel(), QString::fromStdString(why.empty() ? s.message() : why)));
      return;
    }
    size_ = *value;
    lastSize(kind_) = size_;
    host_.setStatus(QObject::tr("%1を %2 mm にしました").arg(sizeLabel(), QString::number(size_, 'g', 6)));
    return;
  }
  // Right after making one, with nothing new picked: change what was made.
  if (picks_.empty() && !target_ && !recentKey_.empty() && recent_.fresh(m)) {
    const std::string key = recentKey_;
    const doc::ObjectId id = recentObject_;
    const Status s = recent_.revise(m, [&] { return m.setParameter(id, key, *value); });
    if (!s) {
      host_.reportError(QObject::tr("%1を変えられませんでした: %2").arg(sizeLabel(), QString::fromStdString(s.message())));
      return;
    }
    size_ = *value;
    lastSize(kind_) = size_;
    host_.setStatus(QObject::tr("%1を %2 mm にしました").arg(sizeLabel(), QString::number(size_, 'g', 6)));
    return;
  }
  size_ = *value;
  // Picks waiting: typed + Enter makes it (SketchUp's way with values).
  // Lines: the size is set first; the second line clicked joins them.
  if ((edgeKind() && mode_ != Mode::Lines && (!picks_.empty() || allCorners_)) || (kind_ == Kind::Shell && target_)) {
    commit();
    return;
  }
  refresh();
}

}  // namespace sbr::app
