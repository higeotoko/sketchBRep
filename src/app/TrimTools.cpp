// Lane trimedit (G-D, docs/lanes/trimedit.md): the 辺に点 and トリム・延長 tools (TrimTools.h).
#include "TrimTools.h"

#include <algorithm>
#include <cmath>

#include <QKeyEvent>
#include <QRegularExpression>

#include <BRepAdaptor_Curve.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>

#include "Cursors.h"
#include "Messages.h"
#include "Viewport.h"
#include "sbr/Units.h"

namespace sbr::app {
namespace {

// The new commands' reasons, in Japanese (the rest through userMessage).
QString trimMessage(const std::string& error) {
  static const std::vector<std::pair<const char*, const char*>> table = {
      {"is joined to the part of the wall that would go",
       "ほかの壁が、消える側の部分に付いています（そのまま切ると、その壁が浮きます）。先にその壁を短くするか、切る量を減らしてください"},
      {"That end of the wall is joined to",
       "その壁の端は、ほかの壁と角・T 字でつながっています。動かすと納まりが外れるか、相手の壁を一緒に動かすことになるので止めました。角ごと動かすならプロパティの「長さ」と「動かす端」で変えてください"},
      {"pinned to the grid", "通り芯に留めてあります（通り芯について動きます）。先に「通り芯から外す」をしてください"},
      {"taking it away would part the", "クリックした所は 2 つの境界の間です。壁・部材を 2 つに分けることになるので、トリムは端の側だけにしています（最後の境界より外側をクリック）"},
      {"Nothing to extend to", "その端の先に、届く物（境界）がありません"},
      {"Nothing to trim against", "クリックした所の両側に、交わる物（境界）がありません"},
      {"would no longer be inside the wall", "開口が壁の外に出てしまいます。先に開口を動かすか消してください"},
      {"Trim and extend work on straight lines, walls and members",
       "トリム・延長できるのは、直線・壁・部材（梁・柱・筋かい）です。ほかの形は、移動ツールで角や辺の点を動かしてください"},
      {"no longer the wall its tool made", "この壁は形を直接変えてあるので、長さを変えられません"},
      {"A line is extended at a free end only", "線は、つながっていない端だけ延ばせます。端の近くをクリックしてください"},
      {"trim the end pieces of a line", "折れ線の途中の部分だけを切ると、先の部分も消えてしまいます。端の部分を切るか、消しゴムを使ってください"},
      {"A closed outline is not trimmed", "閉じた線は、ここでは切れません（消しゴムで 1 本ずつ消せます）"},
      {"edited since", "この線は後から編集してあるので、ここでは切れません"},
      {"It would have no length left", "長さが無くなってしまいます"},
      {"is not inside a straight edge", "点は、直線の辺の途中に打てます（角にはもう点があります）"},
  };
  for (const auto& [core, user] : table) {
    if (error.find(core) != std::string::npos) return QObject::tr(user);
  }
  return userMessage(QString::fromStdString(error));
}

QString mm(double v) { return QString::number(std::round(std::abs(v)), 'f', 0); }

bool reshapeable(const doc::Object* o) {
  return o && (o->kind() == doc::ObjectKind::Solid || o->kind() == doc::ObjectKind::Face ||
               o->kind() == doc::ObjectKind::Shell);
}

}  // namespace

// --- 辺に点 ---------------------------------------------------------------------------------

QString EdgePointTool::name() const { return QObject::tr("辺に点"); }
QCursor EdgePointTool::cursor() const { return toolCursor(CursorKind::EdgePoint); }

void EdgePointTool::activate() {
  resetTracking();
  hovered_.reset();
  lastEdge_.reset();
  host_.viewport().setPickMode(PickMode::Objects);
  host_.setStatus(QObject::tr("辺をクリックして点を打つ（中点などにスナップ）。「/3」で辺を 3 等分、長さを打つと近い端からその距離。"
                              "打った点は、移動ツールで Alt+クリックしてつまむと形が変わります"));
  host_.setMeasurement(QObject::tr("距離 / 等分"), QString());
}

void EdgePointTool::cancel() {
  hovered_.reset();
  host_.viewport().clearPreview();
  host_.viewport().setPickMode(PickMode::Objects);
}

std::optional<EdgePointTool::EdgeAt> EdgePointTool::edgeAt(const ToolEvent& e) {
  const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
  Viewport& vp = host_.viewport();
  vp.setPickMode(PickMode::Elements);
  const auto element = vp.pickElement(e.pos);
  vp.setPickMode(PickMode::Objects);
  if (!element || element->type != TopAbs_EDGE) return std::nullopt;
  const doc::Document& document = host_.modeler().document();
  if (!reshapeable(document.find(element->objectId))) return std::nullopt;
  if (addressedIn(document, element->objectId, host_.editingGroup()) != element->objectId) return std::nullopt;
  const TopoDS_Shape shape = vp.elementShape(*element);
  if (shape.IsNull() || shape.ShapeType() != TopAbs_EDGE) return std::nullopt;
  const TopoDS_Edge edge = TopoDS::Edge(shape);
  if (BRepAdaptor_Curve(edge).GetType() != GeomAbs_Line) return std::nullopt;
  EdgeAt at;
  at.object = element->objectId;
  at.a = BRep_Tool::Pnt(TopExp::FirstVertex(edge));
  at.b = BRep_Tool::Pnt(TopExp::LastVertex(edge));
  const gp_Vec ab(at.a, at.b);
  if (ab.Magnitude() < 1e-6) return std::nullopt;
  // The snapped point held to this edge (a snap to another object nearby is put back on it).
  const gp_Pnt guess = r.valid() ? r.point : at.a.Translated(ab * 0.5);
  const double t = std::clamp(gp_Vec(at.a, guess).Dot(ab) / ab.SquareMagnitude(), 0.0, 1.0);
  at.point = at.a.Translated(ab * t);
  at.corner = at.point.Distance(at.a) < 1e-3 || at.point.Distance(at.b) < 1e-3;
  return at;
}

void EdgePointTool::mouseMove(const ToolEvent& e) {
  hovered_ = edgeAt(e);
  if (!hovered_) {
    host_.setStatus(QObject::tr("立体・面の直線の辺の上へ。クリックで点を打ちます（「/3」で 3 等分）"));
    return;
  }
  const double from = hovered_->point.Distance(hovered_->a), to = hovered_->point.Distance(hovered_->b);
  host_.setStatus(hovered_->corner
                      ? QObject::tr("ここは角です（点はもうあります）。移動ツールで Alt+クリックすると動かせます")
                      : QObject::tr("クリックで点を打つ（%1 ｜ 端から %2 / %3 mm）。「/n」で n 等分")
                            .arg(snapLabel(last_.kind), mm(std::min(from, to)), mm(std::max(from, to))));
}

void EdgePointTool::place(const EdgeAt& edge, const std::vector<double>& ts, bool revise) {
  std::vector<gp_Pnt> points;
  for (double t : ts) points.push_back(edge.a.Translated(gp_Vec(edge.a, edge.b) * t));
  doc::Modeler& m = host_.modeler();
  const doc::ObjectId id = edge.object;
  const auto run = [&]() { return m.insertEdgePoints(id, points); };
  Status s = Status::success();
  if (revise && recent_.fresh(m)) {
    s = recent_.replace(m, run);
  } else {
    recent_.begin(m);
    s = run();
    if (s) recent_.mark(m);
  }
  if (!s) {
    host_.reportError(QObject::tr("点を打てませんでした: %1").arg(trimMessage(s.message())));
    return;
  }
  lastEdge_ = edge;
  host_.setSelection({});  // edge numbers change with the shape
  host_.setStatus(points.size() == 1
                      ? QObject::tr("点を打ちました。移動ツールで Alt+クリックしてつまむと形が変わります（続けて「/3」で等分に直せます）")
                      : QObject::tr("辺を %1 等分する点を打ちました（%2 点）").arg(points.size() + 1).arg(points.size()));
}

void EdgePointTool::mousePress(const ToolEvent& e) {
  const auto at = edgeAt(e);
  if (!at) {
    host_.reportError(QObject::tr("点は、立体・面の直線の辺の上に打てます"));
    return;
  }
  if (at->corner) {
    host_.reportError(QObject::tr("ここは角です（点はもうあります）。移動ツールで Alt+クリックすると動かせます"));
    return;
  }
  const double t = gp_Vec(at->a, at->point).Dot(gp_Vec(at->a, at->b)) / gp_Vec(at->a, at->b).SquareMagnitude();
  place(*at, {t}, false);
}

void EdgePointTool::applyMeasurement(const QString& text) {
  const QString typed = text.trimmed();
  // The edge: the one just clicked (its points are put again), else the one under the cursor.
  const bool revise = lastEdge_.has_value() && recent_.fresh(host_.modeler());
  const std::optional<EdgeAt> edge = revise ? lastEdge_ : hovered_;
  if (!edge) {
    host_.reportError(QObject::tr("先に辺の上にカーソルを置くか、辺をクリックしてください"));
    return;
  }
  static const QRegularExpression divide(QStringLiteral("^/\\s*(\\d+)$"));
  const auto match = divide.match(typed);
  std::vector<double> ts;
  const double length = edge->a.Distance(edge->b);
  if (match.hasMatch()) {
    const int n = match.captured(1).toInt();
    if (n < 2 || n > 100) {
      host_.reportError(QObject::tr("等分の数は 2〜100 です"));
      return;
    }
    for (int i = 1; i < n; ++i) ts.push_back(static_cast<double>(i) / n);
  } else if (const auto d = units::parseLength(typed.toStdString())) {
    if (!(*d > 0 && *d < length)) {
      host_.reportError(QObject::tr("距離は 0 より大きく、辺の長さ（%1 mm）より小さくしてください").arg(mm(length)));
      return;
    }
    // From the end nearer to where the point was (or the cursor is).
    const bool fromA = edge->point.Distance(edge->a) <= edge->point.Distance(edge->b);
    ts.push_back(fromA ? *d / length : 1.0 - *d / length);
  } else {
    host_.reportError(QObject::tr("「/3」（等分）か、端からの距離を入れてください"));
    return;
  }
  place(*edge, ts, revise);
}

// --- トリム・延長 -----------------------------------------------------------------------------

QString TrimTool::name() const { return QObject::tr("トリム・延長"); }
QCursor TrimTool::cursor() const { return toolCursor(CursorKind::Trim); }

void TrimTool::activate() {
  resetTracking();
  shift_ = false;
  // Selected first: those are the boundaries (AutoCAD selects the cutting edges first).
  boundaries_ = host_.selection();
  host_.viewport().setPickMode(PickMode::Objects);
  host_.setStatus(boundaries_.empty()
                      ? QObject::tr("線・壁・部材の、消す側をクリック（トリム）。Shift+クリックで近い端を延ばす（延長）。境界は見えている物すべて")
                      : QObject::tr("線・壁・部材の、消す側をクリック（トリム）。Shift+クリックで延長。境界は選んだ %1 個").arg(boundaries_.size()));
}

void TrimTool::cancel() {
  host_.viewport().clearPreview();
}

std::optional<doc::Modeler::TrimRequest> TrimTool::requestAt(const ToolEvent& e, bool extend) {
  const snap::SnapResult r = snapAt(e, std::nullopt, std::nullopt);
  const auto picked = host_.viewport().pickObject(e.pos);
  if (!picked || !r.valid()) return std::nullopt;
  const doc::ObjectId id = addressedIn(host_.modeler().document(), *picked, host_.editingGroup());
  if (id.empty()) return std::nullopt;
  doc::Modeler::TrimRequest request;
  request.id = id;
  request.clicked = r.point;
  request.extend = extend;
  for (const doc::ObjectId& b : boundaries_)
    if (b != id) request.boundaries.push_back({b, std::nullopt});
  return request;
}

void TrimTool::showPlan(const ToolEvent& e) {
  const bool extend = shift_ || (e.modifiers & Qt::ShiftModifier);
  const auto request = requestAt(e, extend);
  Viewport& vp = host_.viewport();
  if (!request) {
    vp.clearPreview();
    host_.setStatus(extend ? QObject::tr("延ばす線・壁・部材の、端の近くへ") : QObject::tr("切る線・壁・部材の、消す側へ"));
    return;
  }
  const auto plan = host_.modeler().planTrim(*request);
  if (!plan) {
    vp.clearPreview();
    host_.setStatus(QObject::tr("ここではできません: %1").arg(trimMessage(plan.error())));
    return;
  }
  // The part to go (trim) or the length to add (extend), as a line.
  if (plan->from.Distance(plan->to) > 1e-6) {
    BRep_Builder builder;
    TopoDS_Compound c;
    builder.MakeCompound(c);
    builder.Add(c, BRepBuilderAPI_MakeEdge(plan->from, plan->to).Edge());
    vp.setPreview(c);
  } else {
    vp.clearPreview();
  }
  const doc::Object* reached = plan->boundary ? host_.modeler().document().find(*plan->boundary) : nullptr;
  const QString what = plan->target == "wall" ? QObject::tr("壁") : plan->target == "member" ? QObject::tr("部材") : QObject::tr("線");
  const QString to = reached ? QString::fromStdString(reached->name) : QObject::tr("境界");
  if (plan->action == "lengthen")
    host_.setStatus(QObject::tr("クリックで%1を「%2」まで %3 mm 延ばす").arg(what, to, mm(plan->change)));
  else if (plan->action == "split")
    host_.setStatus(QObject::tr("クリックで%1の間の %2 mm を消す（2 本に分かれます）").arg(what, mm(plan->change)));
  else
    host_.setStatus(QObject::tr("クリックで%1を「%2」の所で切る（%3 mm 短く）。Shift で延長").arg(what, to, mm(plan->change)));
}

void TrimTool::mouseMove(const ToolEvent& e) { showPlan(e); }

void TrimTool::mousePress(const ToolEvent& e) {
  const bool extend = shift_ || (e.modifiers & Qt::ShiftModifier);
  const auto request = requestAt(e, extend);
  if (!request) {
    host_.reportError(extend ? QObject::tr("延ばす線・壁・部材をクリックしてください") : QObject::tr("切る線・壁・部材をクリックしてください"));
    return;
  }
  doc::Modeler& m = host_.modeler();
  recent_.begin(m);
  const auto done = m.trim(*request);
  host_.viewport().clearPreview();
  if (!done) {
    host_.reportError(QObject::tr("%1できませんでした: %2").arg(extend ? QObject::tr("延長") : QObject::tr("トリム"),
                                                             trimMessage(done.error())));
    return;
  }
  recent_.mark(m);
  host_.setSelection({});
  host_.setStatus(extend ? QObject::tr("延ばしました（%1 mm）。続けてクリックできます").arg(mm(done->plan.change))
                         : QObject::tr("切りました（%1 mm）。続けてクリックできます").arg(mm(done->plan.change)));
}

bool TrimTool::keyPress(QKeyEvent* event) {
  if (event->key() == Qt::Key_Shift) {  // Shift: extend (no direction lock in this tool)
    shift_ = true;
    refresh();
    return true;
  }
  return DrawingTool::keyPress(event);
}

bool TrimTool::keyRelease(QKeyEvent* event) {
  if (event->key() == Qt::Key_Shift) {
    shift_ = false;
    refresh();
    return true;
  }
  return DrawingTool::keyRelease(event);
}

}  // namespace sbr::app
