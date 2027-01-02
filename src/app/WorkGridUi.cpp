// C9-1 (docs/lanes/ux4.md): the plan's drawing grid on the screen (WorkGridUi.h).
#include "WorkGridUi.h"

#include <cmath>

#include <QAction>
#include <QActionGroup>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QObject>
#include <QPointer>
#include <QToolButton>

#include "sbr/Units.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WorkGrid.h"

namespace sbr::app {

namespace {
QString mm(double v) { return QString::fromStdString(units::formatLength(v, 0)); }

void apply(doc::Modeler& modeler, const WorkGridUiHost& host, const doc::WorkGrid& grid, const QString& done) {
  if (const Status s = doc::setWorkGrid(modeler, grid); !s) {
    if (host.error) host.error(QString::fromStdString(s.message()));
    return;
  }
  if (host.status) host.status(done);
}
}  // namespace

QString workGridButtonText(const doc::Modeler& modeler) {
  const doc::WorkGrid g = doc::workGridOf(modeler.document());
  const QString grid = g.snap ? QObject::tr("グリッド %1").arg(QString::number(g.pitch, 'g', 10)) : QObject::tr("グリッド 切");
  const QString axis = g.rotated() ? QObject::tr("・軸 %1°").arg(QString::number(g.axisAngle, 'g', 6)) : QString();
  return grid + axis + QStringLiteral(" ▾");
}

void fillWorkGridMenu(QMenu* menu, doc::Modeler& modeler, const WorkGridUiHost& host) {
  menu->clear();
  const doc::WorkGrid now = doc::workGridOf(modeler.document());
  QAction* snap = menu->addAction(QObject::tr("平面でグリッドに吸着"));
  snap->setObjectName(QStringLiteral("workGridSnap"));
  snap->setCheckable(true);
  snap->setChecked(now.snap);
  snap->setToolTip(QObject::tr("平面（上から固定）で、何もない所の点をグリッドの交点に吸い付けます。物の点・線が先です。"));
  QObject::connect(snap, &QAction::toggled, menu, [&modeler, host, now](bool on) {
    doc::WorkGrid g = now;
    g.snap = on;
    apply(modeler, host, g,
          on ? QObject::tr("平面のグリッド（%1）に吸着します。数値入力・物への吸着はそのまま使えます").arg(mm(g.pitch))
             : QObject::tr("グリッドへの吸着を止めました"));
  });
  menu->addSection(QObject::tr("ピッチ"));
  auto* pitches = new QActionGroup(menu);
  bool preset = false;
  for (const double pitch : {910.0, 455.0, 303.0, 1000.0}) {
    const QString label = pitch == 910.0   ? QObject::tr("910（半間）")
                          : pitch == 455.0 ? QObject::tr("455（半間の半分）")
                          : pitch == 303.0 ? QObject::tr("303（1 尺）")
                                           : QObject::tr("1000（メーター）");
    QAction* a = menu->addAction(label);
    a->setObjectName(QStringLiteral("workGridPitch_%1").arg(static_cast<int>(pitch)));
    a->setCheckable(true);
    a->setActionGroup(pitches);
    const bool current = std::abs(now.pitch - pitch) < 1e-9;
    a->setChecked(current);
    preset |= current;
    QObject::connect(a, &QAction::triggered, menu, [&modeler, host, now, pitch] {
      doc::WorkGrid g = now;
      g.pitch = pitch;
      g.snap = true;  // choosing a pitch means drawing on it
      apply(modeler, host, g, QObject::tr("平面のグリッドを %1 にしました（吸着 入）").arg(mm(pitch)));
    });
  }
  QAction* typed = menu->addAction(preset ? QObject::tr("ピッチを入力...")
                                          : QObject::tr("ピッチを入力...（今 %1）").arg(mm(now.pitch)));
  typed->setObjectName(QStringLiteral("workGridPitchTyped"));
  typed->setCheckable(!preset);
  typed->setChecked(!preset);
  QObject::connect(typed, &QAction::triggered, menu, [&modeler, host, now, parent = QPointer<QWidget>(menu->parentWidget())] {
    bool ok = false;
    const QString text = QInputDialog::getText(parent, QObject::tr("グリッドのピッチ"),
                                               QObject::tr("ピッチ（mm。単位 m も可。10〜100000）"), QLineEdit::Normal,
                                               mm(now.pitch), &ok);
    if (!ok) return;
    const auto value = units::parseLength(text.trimmed().toStdString());
    if (!value) {
      if (host.error) host.error(QObject::tr("長さとして読めません: %1").arg(text));
      return;
    }
    doc::WorkGrid g = now;
    g.pitch = *value;
    g.snap = true;
    apply(modeler, host, g, QObject::tr("平面のグリッドを %1 にしました（吸着 入）").arg(mm(*value)));
  });
  // 段4: the work axis (the red / green drawing directions; the drawings and true north do not turn).
  menu->addSection(now.rotated() ? QObject::tr("作業軸（今 %1°）").arg(QString::number(now.axisAngle, 'f', 2))
                                 : QObject::tr("作業軸（今 モデルの軸）"));
  if (host.pickAxis) {
    QAction* pick = menu->addAction(QObject::tr("2 点で合わせる（原点 → 赤軸の向き）"));
    pick->setObjectName(QStringLiteral("workAxisByPoints"));
    pick->setToolTip(QObject::tr("斜めの敷地の辺などに、描く向き（赤・緑の軸）とグリッドを合わせます。図面と真北の向きは変わりません"));
    QObject::connect(pick, &QAction::triggered, menu, [pickAxis = host.pickAxis] { pickAxis(); });
  }
  QAction* angle = menu->addAction(QObject::tr("角度を入力..."));
  angle->setObjectName(QStringLiteral("workAxisByAngle"));
  QObject::connect(angle, &QAction::triggered, menu, [&modeler, host, now, parent = QPointer<QWidget>(menu->parentWidget())] {
    bool ok = false;
    const double degrees = QInputDialog::getDouble(parent, QObject::tr("作業軸"),
                                                   QObject::tr("赤軸の向き（モデルの X から反時計回り、度）"),
                                                   now.axisAngle, -360.0, 360.0, 2, &ok);
    if (!ok) return;
    doc::WorkGrid g = now;
    g.axisAngle = degrees;
    apply(modeler, host, g, QObject::tr("作業軸を %1° にしました（図面・真北はそのまま）").arg(QString::number(degrees, 'f', 2)));
  });
  QAction* reset = menu->addAction(QObject::tr("モデルの軸に戻す"));
  reset->setObjectName(QStringLiteral("workAxisReset"));
  reset->setEnabled(now.rotated());
  QObject::connect(reset, &QAction::triggered, menu, [&modeler, host, now] {
    doc::WorkGrid g = now;
    g.axisAngle = 0.0;
    g.originX = g.originY = 0.0;
    apply(modeler, host, g, QObject::tr("作業軸をモデルの軸に戻しました"));
  });
}

QToolButton* makeWorkGridButton(QWidget* parent, doc::Modeler& modeler, const WorkGridUiHost& host) {
  auto* button = new QToolButton(parent);
  button->setObjectName(QStringLiteral("workGridButton"));
  button->setAutoRaise(true);
  button->setFocusPolicy(Qt::NoFocus);
  button->setPopupMode(QToolButton::InstantPopup);
  button->setToolTip(QObject::tr("平面の作図グリッド（吸着の入・切とピッチ 910・455・任意）と作業軸。案件に保存されます"));
  auto* menu = new QMenu(button);
  menu->setObjectName(QStringLiteral("workGridMenu"));
  button->setMenu(menu);
  QObject::connect(menu, &QMenu::aboutToShow, menu, [menu, &modeler, host] { fillWorkGridMenu(menu, modeler, host); });
  button->setText(workGridButtonText(modeler));
  // The text follows the project (the screen, the AI, undo, opening a file).
  modeler.document().addListener([&modeler, b = QPointer<QToolButton>(button)] {
    if (b) b->setText(workGridButtonText(modeler));
  });
  return button;
}

}  // namespace sbr::app
