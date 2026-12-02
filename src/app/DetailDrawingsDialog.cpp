// A6-6 (docs/lanes/kanabakari.md): 矩計図・展開図の設定 on the screen. Which outer walls the 矩計図 of the drawing set are
// cut across: the outer walls listed (the one the program picks by itself first), ticked ones get one 矩計図 each; none
// ticked: the program's pick. A row clicked shows that wall selected in the 3D view; walls selected in the view before
// the window is opened come ticked. OK keeps it with the project (Modeler::setDetailDrawings, one undo step).
#include "MainWindow.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"

namespace sbr::app {

void MainWindow::showDetailDrawingsDialog() {
  const doc::Document& document = modeler_.document();
  const doc::DetailDrawings now = doc::detailDrawingsOf(document);
  const std::vector<doc::KanabakariCut> candidates = doc::kanabakariCandidates(document);
  const std::vector<doc::ObjectId> selected = selection();

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("detailDrawingsDialog"));
  dialog.setWindowTitle(tr("矩計図の設定"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("矩計図は、外壁を基礎から軒まで切った断面です（図面一式で立面図の次。1/30 か 1/50）。高さ・天井高・窓の腰高と内法高・"
                             "軒の出・屋根勾配と、壁・床・屋根の層と室の仕上げを、モデルの値で描きます。"));
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* on = new QCheckBox(tr("矩計図を図面一式に入れる"), &dialog);
  on->setObjectName(QStringLiteral("detailKanabakariOn"));
  on->setChecked(now.kanabakari);
  layout->addWidget(on);
  auto* which = new QLabel(&dialog);
  which->setObjectName(QStringLiteral("detailKanabakariHint"));
  which->setWordWrap(true);
  layout->addWidget(which);
  auto* list = new QListWidget(&dialog);
  list->setObjectName(QStringLiteral("detailKanabakariWalls"));
  list->setMinimumSize(460, 220);
  layout->addWidget(list);

  // The level a wall stands on (the floor level at its foot), else its foot's height.
  const auto standsOn = [&](double base) {
    for (const auto& level : document.settings().levels)
      if (std::abs(level.elevation - base) < 1.0 && doc::isFloorLevelName(level.name)) return QString::fromStdString(level.name);
    return tr("下端 %1").arg(QLocale().toString(std::llround(base)));
  };
  // The side of the plan the wall's outside faces (as the elevations are named: −Y is the south).
  const auto faces = [&](const gp_Dir& outward) {
    if (std::abs(outward.Y()) >= std::abs(outward.X())) return outward.Y() < 0 ? tr("南面") : tr("北面");
    return outward.X() > 0 ? tr("東面") : tr("西面");
  };
  // Ticked: the walls kept with the project; with none kept, the outer walls selected in the view.
  const bool fromSelection = now.kanabakariWalls.empty();
  const auto ticked = [&](const doc::ObjectId& id) {
    const auto& from = fromSelection ? selected : now.kanabakariWalls;
    return std::find(from.begin(), from.end(), id) != from.end();
  };
  for (const doc::KanabakariCut& c : candidates) {
    const QString name = QString::fromStdString(c.wallName.empty() ? c.wall : c.wallName);
    auto* item = new QListWidgetItem(tr("%1　%2・%3・長さ %4%5")
                                         .arg(name, standsOn(c.base), faces(c.outward), QLocale().toString(std::llround(c.length)),
                                              c.throughWindow ? tr("・窓を通る") : QString()),
                                     list);
    item->setData(Qt::UserRole, QString::fromStdString(c.wall));
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    item->setCheckState(ticked(c.wall) ? Qt::Checked : Qt::Unchecked);
  }
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  layout->addWidget(buttons);

  // The walls ticked: those kept before stay in their order, newly ticked ones after them in the list's order.
  const auto chosen = [&] {
    std::vector<doc::ObjectId> tickedNow;
    for (int i = 0; i < list->count(); ++i)
      if (list->item(i)->checkState() == Qt::Checked) tickedNow.push_back(list->item(i)->data(Qt::UserRole).toString().toStdString());
    std::vector<doc::ObjectId> out;
    for (const auto& id : now.kanabakariWalls)
      if (std::find(tickedNow.begin(), tickedNow.end(), id) != tickedNow.end()) out.push_back(id);
    for (const auto& id : tickedNow)
      if (std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
    return out;
  };
  const auto refresh = [&] {
    list->setEnabled(on->isChecked());
    const auto walls = chosen();
    if (candidates.empty())
      which->setText(tr("外壁（壁ツールで描いた、まっすぐな壁）がモデルにありません。矩計図は図面一式に入りません。"));
    else if (!on->isChecked())
      which->setText(tr("矩計図は図面一式に入りません。"));
    else if (walls.empty())
      which->setText(tr("切る壁にチェックを付けます（行を選ぶと 3D でその壁が選ばれます）。チェックが無ければ、プログラムが選んだ壁"
                        "「%1」で 1 枚描きます（階が重なる・軒の下・窓がある・南面を優先）。")
                         .arg(QString::fromStdString(candidates.front().wallName.empty() ? candidates.front().wall : candidates.front().wallName)));
    else
      which->setText(tr("チェックした壁ごとに 1 枚、計 %1 枚の矩計図を描きます。窓のある壁は窓を通る位置で切ります。").arg(walls.size()));
  };
  QObject::connect(on, &QCheckBox::toggled, &dialog, [&] { refresh(); });
  QObject::connect(list, &QListWidget::itemChanged, &dialog, [&] { refresh(); });
  QObject::connect(list, &QListWidget::currentItemChanged, &dialog, [&](QListWidgetItem* item) {
    if (item) setSelection({item->data(Qt::UserRole).toString().toStdString()});
  });
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  refresh();
  if (dialog.exec() != QDialog::Accepted) return;

  doc::DetailDrawings asked = now;
  asked.kanabakari = on->isChecked();
  asked.kanabakariWalls = chosen();
  if (asked == now) return;
  const Status done = modeler_.setDetailDrawings(asked);
  if (!done) {
    reportError(QString::fromStdString(done.message()));
    return;
  }
  const auto count = doc::kanabakariCuts(modeler_.document()).size();
  setStatus(count == 0 ? tr("矩計図：図面一式に入れません") : tr("矩計図：%1 枚（図面一式の立面図の次）").arg(count));
}

}  // namespace sbr::app
