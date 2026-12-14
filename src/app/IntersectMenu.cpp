// Lane intersect (G-C, docs/lanes/intersect.md): Intersect Faces and Soften Edges in the Edit menu and the
// right-click menu. One small angle box (a spin box in the menu) sets how shallow an edge is softened.
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QSpinBox>
#include <QWidget>
#include <QWidgetAction>

#include "MainWindow.h"

namespace sbr::app {

void MainWindow::addIntersectSoftenActions(QMenu* menu) {
  QMenu* intersect = menu->addMenu(tr("面の交差"));
  intersect->setObjectName(QStringLiteral("intersectMenu"));
  intersect->setToolTipsVisible(true);
  QAction* each = intersect->addAction(tr("選んだ物どうし"), this, [this] { intersectSelection(false); });
  each->setObjectName(QStringLiteral("intersectSelectionAction"));
  each->setToolTip(tr("選んだ物が交わる所の線で、それぞれの面を分けます（形は変わりません）"));
  QAction* model = intersect->addAction(tr("モデル全体と"), this, [this] { intersectSelection(true); });
  model->setObjectName(QStringLiteral("intersectModelAction"));
  model->setToolTip(tr("選んだ物と、見えている物すべてが交わる所の線で、選んだ物の面を分けます"));

  QAction* soften = menu->addAction(tr("柔らかく（%1° 以下の辺）").arg(softenAngle_), this,
                                    [this] { softenSelection(softenAngle_); });
  soften->setObjectName(QStringLiteral("softenAction"));
  // The angle: one small box right under it (the menu stays narrow).
  auto* row = new QWidgetAction(menu);
  auto* box = new QWidget(menu);
  auto* layout = new QHBoxLayout(box);
  layout->setContentsMargins(28, 2, 8, 2);
  layout->addWidget(new QLabel(tr("角度"), box));
  auto* angle = new QSpinBox(box);
  angle->setObjectName(QStringLiteral("softenAngleSpin"));
  angle->setRange(0, 180);
  angle->setSuffix(QStringLiteral("°"));
  angle->setValue(softenAngle_);
  angle->setToolTip(tr("隣り合う面の向きの差がこの角度以下の辺を、隠して滑らかに見せます"));
  layout->addWidget(angle);
  layout->addStretch(1);
  row->setDefaultWidget(box);
  menu->addAction(row);
  connect(angle, qOverload<int>(&QSpinBox::valueChanged), this, [this, soften](int value) {
    softenAngle_ = value;
    soften->setText(tr("柔らかく（%1° 以下の辺）").arg(value));
  });
  QAction* unsoften = menu->addAction(tr("柔らかくを戻す"), this, [this] { unsoftenSelection(); });
  unsoften->setObjectName(QStringLiteral("unsoftenAction"));
}

void MainWindow::intersectSelection(bool withModel) {
  if (selection_.empty()) {
    reportError(tr("面を交差させる物を選んでください"));
    return;
  }
  const auto outcome = modeler_.intersectFaces(selection_, withModel);
  if (!outcome) {
    reportError(QString::fromStdString(outcome.error()));
    return;
  }
  int added = 0;
  for (const auto& d : outcome->divided) added += d.facesAfter - d.facesBefore;
  QString text = tr("交わる所の線で面を分けました（%1 個の物、面が %2 枚増えました。形は変わりません）")
                     .arg(outcome->divided.size())
                     .arg(added);
  for (const auto& [id, why] : outcome->skipped) {
    const doc::Object* o = modeler_.document().find(id);
    text += tr("。「%1」は分けていません：%2").arg(QString::fromStdString(o ? o->name : id), QString::fromStdString(why));
  }
  setStatus(text);
}

void MainWindow::softenSelection(int angle) {
  if (selection_.empty()) {
    reportError(tr("柔らかくする物を選んでください"));
    return;
  }
  const auto outcome = modeler_.softenEdges(selection_, angle);
  if (!outcome) {
    reportError(QString::fromStdString(outcome.error()));
    return;
  }
  setStatus(angle > 0 ? tr("%1 本の辺を柔らかくしました（%2° 以下の辺を隠して、滑らかに見せます）").arg(outcome->softened).arg(angle)
                      : tr("柔らかくした辺を戻しました"));
}

void MainWindow::unsoftenSelection() {
  if (selection_.empty()) {
    reportError(tr("戻す物を選んでください"));
    return;
  }
  const auto outcome = modeler_.unsoftenEdges(selection_);
  if (!outcome) {
    reportError(QString::fromStdString(outcome.error()));
    return;
  }
  setStatus(tr("柔らかくした辺を戻しました（%1 個の物）").arg(outcome->objects.size()));
}

}  // namespace sbr::app
