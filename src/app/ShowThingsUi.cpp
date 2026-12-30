// Lane uxwalk3 (docs/lanes/uxwalk3.md): what a person walking the stages could not see or get to. 「モデルで N 個を選択」 lights the
// things through the walls and brings them into view (they were selected inside a wall, on another storey or off the screen, with
// nothing to see); a post or a brace in an opening's way leads to that opening; a chip in the status bar says that a section cuts
// the view, and one press shows the whole again.
#include <algorithm>
#include <cmath>

#include <QAction>
#include <QApplication>
#include <QListWidget>
#include <QPushButton>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <Bnd_Box.hxx>
#include <Quantity_Color.hxx>
#include <TopoDS_Shape.hxx>

#include "MainWindow.h"
#include "MeaningColors.h"
#include "OpeningGrips.h"
#include "Viewport.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {
namespace {
constexpr double kAround = 1500.0, kAround3d = 3000.0;  // mm shown round the things, so that where they are is seen too
constexpr std::size_t kMostLit = 200;  // more than this is most of the house: selected and fitted, the first of them lit (told)

// Lane uiwin5: a room is its floor, not the small cross that marks it (that alone was lit, and nobody could see which room).
// Null: not a room, or its walls do not close.
TopoDS_Shape roomFloor(const doc::Document& document, const doc::Object& o) {
  const auto kind = o.attributes.find("kind");
  if (kind == o.attributes.end() || kind->second != "room" || o.shape.IsNull()) return {};
  for (const doc::RoomInfo& room : doc::Modeler::roomsIn(document)) {
    if (room.id != o.id || !room.closed) continue;
    const auto& line = room.inner.size() >= 3 ? room.inner : room.centre;
    if (line.size() < 3) return {};
    BRepBuilderAPI_MakePolygon wire;
    for (const gp_Pnt& p : line) wire.Add(p);
    wire.Close();
    if (!wire.IsDone()) return {};
    BRepBuilderAPI_MakeFace face(wire.Wire(), true);
    return face.IsDone() ? TopoDS_Shape(face.Face()) : TopoDS_Shape();
  }
  return {};
}

Bnd_Box boxOf(const doc::Document& document, const doc::ObjectId& id) {
  Bnd_Box all;
  if (const doc::Object* o = document.find(id))
    if (const TopoDS_Shape floor = roomFloor(document, *o); !floor.IsNull()) BRepBndLib::Add(floor, all);
  for (const doc::ObjectId& leaf : document.subtree(id))
    if (const doc::Object* o = document.find(leaf))
      if (const Bnd_Box b = document.worldBounds(*o); !b.IsVoid()) all.Add(b);
  return all;
}
}  // namespace

// What was lit, of how many with a shape (lane roofux1fix: the words said all of them were).
MainWindow::Lit MainWindow::lightThings(const std::vector<doc::ObjectId>& ids, bool inTheWay) {
  const Quantity_Color colour = meaningShape(inTheWay ? Meaning::Bad : Meaning::Guide);
  Lit count;
  const doc::Document& document = modeler_.document();
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> lit;
  for (const auto& id : ids)
    for (const doc::ObjectId& leaf : document.subtree(id)) {
      const doc::Object* o = document.find(leaf);
      if (!o || o->shape.IsNull()) continue;
      ++count.shapes;
      if (lit.size() >= kMostLit) continue;
      const TopoDS_Shape floor = roomFloor(document, *o);
      lit.emplace_back(floor.IsNull() ? document.worldShape(leaf) : floor, colour);
    }
  if (lit.empty()) return count;
  count.lit = lit.size();
  lightShapes(lit);
  return count;
}

void MainWindow::lightShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes) {
  viewport_->setCheckHighlight(shapes);
  siteFitLit_ = true;  // put out by the next selection, edit or answer
  siteFitLitFor_ = selection_;
  siteFitLitAt_ = modeler_.document().sequence();
}

// Lane roofux1fix: the plan left for the 3D: why, and the way back (it went without a word).
QString MainWindow::leavePlan() {
  if (!viewport_->planCut()) return {};
  const QString name = QString::fromStdString(doc::levelLabel(modeler_.document(), viewport_->workOffsetName().toStdString()));
  viewport_->unlockView();
  return name.isEmpty() ? tr("平面では見えない所にあるので、3D に切り替えました（戻る時は、上の「平面で描く」で階を選びます）。")
                        : tr("平面（%1）では見えない所にあるので、3D に切り替えました（戻る時は、上の「平面で描く」で %1 を選びます）。").arg(name);
}

// `always`: the button says 「その場所を見る」. Else the view stays when all of it is on the screen and not tiny there.
// The words when a plan was left for it.
QString MainWindow::bringIntoView(const std::vector<doc::ObjectId>& ids, bool always) {
  Bnd_Box box;
  for (const auto& id : ids)
    if (const Bnd_Box b = boxOf(modeler_.document(), id); !b.IsVoid()) box.Add(b);
  return bringBoxIntoView(box, always);
}

QString MainWindow::bringBoxIntoView(const Bnd_Box& box, bool always) {
  if (box.IsVoid()) return {};
  QString left;
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  // A plan shows its own storey: all of it over the cut or under the floor, there is nothing to see in it.
  if (const auto cut = viewport_->planCut(); cut && (z0 > *cut || z1 < viewport_->workOffset() - 400.0)) {
    left = leavePlan();
    always = true;
  }
  if (!always) {
    const QRect screen = viewport_->rect();
    QRect there;
    for (int i = 0; i < 8; ++i)
      there |= QRect(viewport_->toWidget(gp_Pnt(i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0)), QSize(1, 1));
    if (screen.contains(there) && std::max(there.width(), there.height()) * 8 >= std::min(screen.width(), screen.height())) return left;
  }
  const double by = viewport_->planCut() ? kAround : kAround3d;
  Bnd_Box around;
  around.Add(gp_Pnt(x0 - by, y0 - by, z0));
  around.Add(gp_Pnt(x1 + by, y1 + by, z1));
  viewport_->fitBox(around);
  return left;
}

void MainWindow::showThings(const std::vector<doc::ObjectId>& ids, bool always) {
  setSelection(ids);
  if (selection_.empty()) return;
  const QString left = bringIntoView(selection_, always);
  const Lit lit = lightThings(selection_);
  const QString chosen = tr("%1 個を選びました").arg(selection_.size());
  setStatus(left + (lit.lit == 0            ? chosen
                    : lit.lit == lit.shapes ? chosen + tr("：色の付いた物です（壁や床の中の物も透かして見せています）")
                                            : chosen + tr("：数が多いので、色を付けて透かしたのは %1 個のうち %2 個だけです。残りは選択の色で示し、壁や床の中の物は見えません")
                                                           .arg(lit.shapes).arg(lit.lit)));
}

// `target`: the opening's wall, the opening's id, the members in the way: each on a line.
void MainWindow::showOpeningInTheWay(const QString& target) {
  const QStringList parts = target.split(QLatin1Char('\n'));
  if (parts.size() < 3) return;
  const doc::ObjectId host = parts[0].toStdString();
  std::vector<doc::ObjectId> members;
  for (const QString& id : parts.mid(2)) members.push_back(id.toStdString());
  const auto indices = modeler_.openingIndices(host, {parts[1].toStdString()});
  if (!indices || indices->empty()) {
    reportError(tr("その開口は、いまのモデルにありません"));
    return;
  }
  // In 3D: the plan shows the opening and the post, not the brace across it.
  const QString left = leavePlan();
  viewport_->syncNow();
  const auto hole = openingHoleFaces(*this, host, indices->front());
  if (hole.empty()) {  // the wall is hidden
    showThings(members, true);
    if (!left.isEmpty()) setStatus(left + tr("壁が隠れているので、当たっている部材を選びました"));
    return;
  }
  activateTool(ToolId::Select);  // its grips and its drag are the select tool's
  setElementSelection(hole);
  bringIntoView(members, true);
  lightThings(members, true);
  setStatus(left + tr("当たっている開口を選びました。属性の位置・幅を直すか、開口をドラッグして、色の付いた部材をよけます"));
}

void MainWindow::showPermitStage(int stage) {
  showPermitWorkflow();
  auto* dock = findChild<QWidget*>(QStringLiteral("permitWorkflowDock"));
  auto* stages = dock ? dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases")) : nullptr;
  if (stages && stage >= 1 && stage <= stages->count()) stages->setCurrentRow(stage - 1);
}

void MainWindow::setUpSectionChip() {
  sectionChip_ = new QPushButton(this);
  sectionChip_->setObjectName(QStringLiteral("sectionCutChip"));
  sectionChip_->setFlat(true);
  sectionChip_->setCursor(Qt::PointingHandCursor);
  sectionChip_->setStyleSheet(QStringLiteral("QPushButton { color: %1; font-weight: bold; padding: 0 6px; }").arg(meaningText(Meaning::Attention).name()));
  sectionChip_->hide();
  // Lane comparefix1: over the view (it was at the bottom right, and a house opened cut was taken for a broken one); the bar is
  // there only while a section cuts.
  auto* bar = new QToolBar(tr("断面で切って表示中"), this);
  bar->setObjectName(QStringLiteral("sectionCutBar"));
  bar->setMovable(false);
  bar->toggleViewAction()->setVisible(false);  // not one to be put away by hand
  bar->addWidget(sectionChip_);
  addToolBarBreak(Qt::TopToolBarArea);
  addToolBar(Qt::TopToolBarArea, bar);
  bar->hide();
  connect(viewport_, &Viewport::viewLockChanged, this, [this] { QTimer::singleShot(0, this, &MainWindow::refreshSectionChip); });
  connect(sectionChip_, &QPushButton::clicked, this, [this] {
    if (sectionVisibleAction_ && sectionVisibleAction_->isChecked()) sectionVisibleAction_->trigger();
    refreshSectionChip();
    viewport_->setFocus();  // lane guide2: the button went away and 数値入力 took the keys (Shift+Z typed a Z there)
    setStatus(tr("断面で切るのをやめて、全体を表示しました（断面は残っています：表示 › 断面 › 断面カットを表示）"));
  });
}

void MainWindow::refreshSectionChip() {
  if (!sectionChip_) return;
  const auto& settings = modeler_.document().settings();
  QStringList names;
  if (settings.sectionDisplay.cuts && !viewport_->planCut())  // docs/lanes/uiwin1.md: a plan is not cut by it
    for (const auto& s : settings.sections)
      if (s.active) names << QString::fromStdString(s.name);
  auto* bar = findChild<QToolBar*>(QStringLiteral("sectionCutBar"));
  if (bar && bar->isHidden() != names.isEmpty()) {
    // As the scenes' bar: the view does not change its size under a drag.
    if (QApplication::mouseButtons() != Qt::NoButton) {
      QTimer::singleShot(50, this, &MainWindow::refreshSectionChip);
      return;
    }
    bar->setVisible(!names.isEmpty());
  }
  // Its action first: a hidden one also turns the button off.
  if (bar) bar->actions().constFirst()->setVisible(!names.isEmpty());
  sectionChip_->setVisible(!names.isEmpty());
  sectionChip_->setText(tr("断面 %1 で切って表示中です［外す］").arg(names.join(QStringLiteral("・"))));
  sectionChip_->setToolTip(tr("断面の手前側は隠れています。押すと全体を表示します（断面は消えません）"));
}

}  // namespace sbr::app
