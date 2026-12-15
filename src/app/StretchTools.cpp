// Lane stretch (G-F, docs/lanes/stretch.md): the 伸縮 tool (StretchTools.h).
#include "StretchTools.h"

#include <algorithm>
#include <cmath>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>

#include "Cursors.h"
#include "Messages.h"
#include "Viewport.h"
#include "sbr/Units.h"

namespace sbr::app {
namespace {

// The reasons of the stretch, in Japanese (the rest through userMessage).
QString stretchMessage(const std::string& error) {
  static const std::vector<std::pair<const char*, const char*>> table = {
      {"the move is not along the wall's line", "壁の端が範囲に入っていますが、動かす向きが壁の線に沿っていません（壁が回ってしまいます）。壁に沿って伸縮するか、壁ごと範囲に入れて動かしてください"},
      {"which the region leaves where it is", "壁の端が、範囲の外に残る壁とつながっています（角・T 字が外れます）。相手の壁の端も範囲に入れてください"},
      {"joined to it where the wall would no longer be", "消える側の壁に、別の壁がつながっています。その壁の端も範囲に入れるか、縮める量を減らしてください"},
      {"pinned to the grid", "通り芯に留めてあります。先に「通り芯から外す」をしてください"},
      {"only a move straight up or down changes a wall's height", "壁の上だけが範囲に入っています。高さは真上・真下に動かす時だけ変わります"},
      {"is no longer the wall its tool made", "形を直接変えた壁なので、長さを読めません"},
      {"its sizes are kept by its own tool", "屋根・階段・バルコニーなどは寸法で形を作っているので、範囲で伸縮すると寸法が壊れます。丸ごと範囲に入れて動かすか、その道具で変えてください"},
      {"cut across by the region: open it", "グループ・コンポーネントが範囲にまたがっています。開いて（ダブルクリック）中身を伸縮するか、丸ごと範囲に入れてください"},
      {"is an arc", "円弧は伸縮しません（丸ごと動かしてください）"},
      {"a slab's corners move level only", "床の角は水平にだけ動かせます（床が傾きます）"},
      {"was edited after it was drawn", "描いた後に変えた線なので、点を動かせません（丸ごと動かしてください）"},
      {"would have no length left", "長さが無くなります"},
      {"would have no height left", "高さが無くなります"},
      {"is locked", "ロックしてある物があります"},
      {"Nothing to stretch", "範囲の中に、伸縮できる物の点がありません"},
      {"The move has no length", "動かす距離が 0 です"},
  };
  for (const auto& [core, user] : table)
    if (error.find(core) != std::string::npos) {
      // The object's name leads the core's reason ('Wall 3' ...): keep it.
      QString who;
      if (!error.empty() && error.front() == '\'') {
        const auto close = error.find('\'', 1);
        if (close != std::string::npos) who = QString::fromStdString(error.substr(0, close + 1)) + QStringLiteral("：");
      }
      return who + QObject::tr(user);
    }
  return userMessage(QString::fromStdString(error));
}

QString summary(const doc::Modeler::StretchPlan& plan) {
  int moved = 0, walls = 0, members = 0, points = 0, openings = 0;
  for (const auto& i : plan.items) {
    if (i.action == "move") ++moved;
    else if (i.target == "wall") ++walls;
    else if (i.target == "member") ++members;
    else ++points;
    openings += static_cast<int>(i.openings.size());
  }
  QStringList parts;
  if (moved) parts << QObject::tr("%1 個を動かす").arg(moved);
  if (walls) parts << QObject::tr("壁 %1 枚を伸縮").arg(walls);
  if (members) parts << QObject::tr("部材 %1 本を伸縮").arg(members);
  if (points) parts << QObject::tr("%1 個の点を動かす").arg(points);
  if (openings) parts << QObject::tr("開口 %1 か所を動かす").arg(openings);
  return parts.join(QStringLiteral("・"));
}

}  // namespace

QString StretchTool::name() const { return QObject::tr("伸縮"); }
QCursor StretchTool::cursor() const { return toolCursor(CursorKind::Stretch); }

void StretchTool::activate() {
  resetTracking();
  corner_.reset();
  pressed_.reset();
  region_.reset();
  base_.reset();
  direction_.reset();
  lastDelta_.reset();
  targets_ = host_.selection();
  host_.viewport().setPickMode(PickMode::Objects);
  host_.setMeasurement(QObject::tr("距離"), QString());
  showStatus();
}

void StretchTool::cancel() {
  corner_.reset();
  pressed_.reset();
  region_.reset();
  base_.reset();
  direction_.reset();
  host_.viewport().setRubberBand(std::nullopt);
  host_.viewport().clearPreview();
}

bool StretchTool::stepBack() {
  host_.viewport().clearPreview();
  if (base_) {
    base_.reset();
    direction_.reset();
  } else if (region_) {
    region_.reset();
    corner_.reset();
    host_.viewport().setRubberBand(std::nullopt);
  } else if (corner_) {
    corner_.reset();
    host_.viewport().setRubberBand(std::nullopt);
  } else {
    return false;
  }
  showStatus();
  return true;
}

void StretchTool::showStatus() {
  const QString only = targets_.empty() ? QString() : QObject::tr("（選んだ %1 個だけ）").arg(targets_.size());
  if (!region_) {
    host_.setStatus(corner_ ? QObject::tr("範囲のもう 1 つの角をクリック%1").arg(only)
                            : QObject::tr("伸縮する範囲の角をクリック（ドラッグでも）。中に入った点が動きます%1").arg(only));
  } else if (!base_) {
    host_.setStatus(QObject::tr("基点をクリック%1").arg(only));
  }
}

doc::Modeler::StretchRequest StretchTool::request(const gp_Vec& delta) const {
  doc::Modeler::StretchRequest r;
  r.delta = delta;
  r.ids = targets_;
  const QRect rect = *region_;
  Viewport* vp = &host_.viewport();
  r.region.test = [vp, rect](const gp_Pnt& p) { return rect.contains(vp->toWidget(p)); };
  return r;
}

void StretchTool::mouseMove(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  if (!region_) {
    if (corner_) vp.setRubberBand(QRect(*corner_, e.pos).normalized());
    else snapAt(e, std::nullopt, std::nullopt);
    return;
  }
  const snap::SnapResult r = snapAt(e, base_, std::nullopt);
  if (!base_ || !r.valid()) return;
  const gp_Vec delta(*base_, r.point);
  if (delta.Magnitude() < 1e-6) return;
  direction_ = delta;
  showPlan(delta);
}

void StretchTool::showPlan(const gp_Vec& delta) {
  doc::Modeler& m = host_.modeler();
  Viewport& vp = host_.viewport();
  const auto plan = m.planStretch(request(delta));
  if (!plan) {
    vp.clearPreview();
    host_.setStatus(stretchMessage(plan.error()));
    return;
  }
  // The paths of the points that move (not of those moved whole: those show as a ghost).
  BRep_Builder builder;
  TopoDS_Compound paths;
  builder.MakeCompound(paths);
  std::vector<doc::ObjectId> whole;
  int shown = 0;
  const auto req = request(delta);
  for (const auto& item : plan->items) {
    if (item.action == "move") {
      whole.push_back(item.id);
      continue;
    }
    const doc::Object* o = m.document().find(item.id);
    if (!o || o->shape.IsNull()) continue;
    TopTools_IndexedMapOfShape vertices;
    TopExp::MapShapes(m.document().worldShape(*o), TopAbs_VERTEX, vertices);
    for (int i = 1; i <= vertices.Extent() && shown < 2000; ++i) {
      const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(vertices(i)));
      if (!req.region.contains(p)) continue;
      builder.Add(paths, BRepBuilderAPI_MakeEdge(p, p.Translated(delta)).Edge());
      ++shown;
    }
  }
  gp_Trsf t;
  t.SetTranslation(delta);
  if (whole.empty()) vp.setPreview(paths);
  else vp.setGhost(whole, t, paths);
  const QString length = QString::fromStdString(units::formatLength(delta.Magnitude()));
  if (!plan->refused.empty()) {
    host_.setStatus(QObject::tr("伸縮できません：%1").arg(stretchMessage(plan->refused.front().second)) +
                    (plan->refused.size() > 1 ? QObject::tr("（ほか %1 件）").arg(plan->refused.size() - 1) : QString()));
    return;
  }
  host_.setMeasurement(QObject::tr("距離"), length);
  host_.setStatus(QObject::tr("行き先をクリック（%1）。距離を打って Enter でも").arg(summary(*plan)));
}

void StretchTool::mousePress(const ToolEvent& e) {
  Viewport& vp = host_.viewport();
  if (!region_) {
    if (!corner_) {
      corner_ = e.pos;
      pressed_ = e.pos;
      vp.setRubberBand(QRect(e.pos, e.pos));
      showStatus();
      return;
    }
    region_ = QRect(*corner_, e.pos).normalized();
    vp.setRubberBand(region_);
    showStatus();
    return;
  }
  const snap::SnapResult r = snapAt(e, base_, std::nullopt);
  if (!r.valid()) return;
  if (!base_) {
    base_ = r.point;
    lastDelta_.reset();
    recent_.clear();
    showStatus();
    return;
  }
  const gp_Vec delta(*base_, r.point);
  if (delta.Magnitude() < 1e-3) return;
  run(delta, false);
}

void StretchTool::mouseRelease(const ToolEvent& e) {
  // A drag frames the region (press at one corner, let go at the other).
  if (region_ || !corner_ || !pressed_) return;
  if ((e.pos - *pressed_).manhattanLength() < 6) return;
  region_ = QRect(*corner_, e.pos).normalized();
  host_.viewport().setRubberBand(region_);
  pressed_.reset();
  showStatus();
}

void StretchTool::applyMeasurement(const QString& text) {
  const auto d = units::parseLength(text.trimmed().toStdString());
  if (!d || !(*d > 0)) {
    host_.reportError(QObject::tr("距離（例：455）を入れてください"));
    return;
  }
  // Right after a stretch: that one again at this length (the same undo step).
  if (lastDelta_ && recent_.fresh(host_.modeler()) && region_) {
    run(lastDelta_->Normalized() * *d, true);
    return;
  }
  if (!region_ || !base_ || !direction_) {
    host_.reportError(QObject::tr("先に範囲と基点を決め、動かす向きにカーソルを向けてから距離を打ってください"));
    return;
  }
  run(direction_->Normalized() * *d, false);
}

void StretchTool::run(const gp_Vec& delta, bool revise) {
  doc::Modeler& m = host_.modeler();
  Viewport& vp = host_.viewport();
  vp.clearPreview();
  const doc::Modeler::StretchRequest req = request(delta);
  std::optional<doc::Modeler::StretchPlan> done;
  const auto act = [&]() -> Status {
    auto r = m.stretchRegion(req);
    if (!r) return Status::failure(r.error());
    done = *r;
    return Status::success();
  };
  Status s = Status::success();
  if (revise) {
    s = recent_.replace(m, act);
  } else {
    recent_.begin(m);
    s = act();
    if (s) recent_.mark(m);
  }
  if (!s) {
    host_.reportError(QObject::tr("伸縮できませんでした: %1").arg(stretchMessage(s.message())));
    return;
  }
  lastDelta_ = delta;
  base_.reset();
  direction_.reset();
  host_.setMeasurement(QObject::tr("距離"), QString::fromStdString(units::formatLength(delta.Magnitude())));
  host_.setStatus(QObject::tr("伸縮しました（%1、%2）。続けて距離を打つと打ち直し、クリックで次の基点")
                      .arg(summary(*done), QString::fromStdString(units::formatLength(delta.Magnitude()))));
}

}  // namespace sbr::app
