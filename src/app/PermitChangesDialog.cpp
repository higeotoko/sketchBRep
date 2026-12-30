// Lane change1 (docs/lanes/change1.md): 申請 › 確認済の図書と変更（軽微な変更）: freeze the permitted set (the 確認済証's date and
// number), see every change since against 規則第3条の2 第1項, and unfreeze; each one Ctrl+Z. The 軽微な変更説明書 is in the
// drawing set while frozen.
#include <QApplication>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "MainWindow.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitChanges.h"

namespace sbr::app {

void MainWindow::showPermitChangesDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("permitChangesDialog"));
  dialog.setWindowTitle(tr("確認済の図書と変更（軽微な変更）"));
  dialog.resize(980, 640);
  auto* outer = new QVBoxLayout(&dialog);
  auto* state = new QLabel(&dialog);
  state->setObjectName(QStringLiteral("permitChangesState"));
  state->setWordWrap(true);
  outer->addWidget(state);
  auto* form = new QFormLayout;
  auto* date = new QLineEdit(QDate::currentDate().toString(Qt::ISODate), &dialog);
  date->setObjectName(QStringLiteral("permitChangesDate"));
  auto* number = new QLineEdit(&dialog);
  number->setObjectName(QStringLiteral("permitChangesNumber"));
  number->setPlaceholderText(tr("確認済証の番号（例：第R08確認建築横浜000123号）"));
  form->addRow(tr("確認済証の交付日"), date);
  form->addRow(tr("確認済証の番号"), number);
  outer->addLayout(form);
  auto* row = new QHBoxLayout;
  auto* freeze = new QPushButton(tr("今の図書を確認済として凍結する"), &dialog);
  freeze->setObjectName(QStringLiteral("permitChangesFreeze"));
  auto* unfreeze = new QPushButton(tr("凍結を解く"), &dialog);
  unfreeze->setObjectName(QStringLiteral("permitChangesUnfreeze"));
  for (auto* b : {freeze, unfreeze}) b->setAutoDefault(false);  // lane uiwin5: Enter in the date froze the set
  row->addWidget(freeze);
  row->addWidget(unfreeze);
  row->addStretch(1);
  outer->addLayout(row);
  auto* table = new QTableWidget(&dialog);
  table->setObjectName(QStringLiteral("permitChangesTable"));
  table->setColumnCount(5);
  table->setHorizontalHeaderLabels({tr("見込み"), tr("変更の項目"), tr("該当号"), tr("変更の概要"), tr("備考")});
  table->horizontalHeader()->setStretchLastSection(true);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setWordWrap(true);
  outer->addWidget(table, 1);
  auto* foot = new QLabel(tr("軽微な変更かどうかは確認検査機関（建築主事等）が決めます。「軽微な変更の見込み」の行は、図面一式の「軽微な変更説明書」に入ります（凍結している間）。"),
                          &dialog);
  foot->setWordWrap(true);
  outer->addWidget(foot);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  outer->addWidget(buttons);

  const auto refresh = [&] {
    const doc::PermitFreeze f = doc::permitFreezeOf(modeler_.document());
    state->setText(f.frozen ? tr("凍結中：確認済証 %1（%2）。その後の変更を規則第3条の2 第1項の号に照らしています。")
                                  .arg(QString::fromStdString(f.number), QString::fromStdString(f.date))
                            : tr("まだ凍結していません。確認済証を受けたら、交付日と番号を入れて凍結します（Ctrl+Z で戻せます）。"));
    freeze->setEnabled(!f.frozen);
    unfreeze->setEnabled(f.frozen);
    date->setEnabled(!f.frozen);
    number->setEnabled(!f.frozen);
    if (f.frozen) {
      date->setText(QString::fromStdString(f.date));
      number->setText(QString::fromStdString(f.number));
    }
    const auto changes = doc::permitChanges(modeler_.document());
    table->setRowCount(static_cast<int>(changes.size()));
    for (int i = 0; i < static_cast<int>(changes.size()); ++i) {
      const auto& c = changes[static_cast<std::size_t>(i)];
      const QStringList cells = {QString::fromStdString(c.verdict), QString::fromStdString(c.item), QString::fromStdString(c.article),
                                 QString::fromStdString(c.summary), QString::fromStdString(c.note)};
      for (int k = 0; k < cells.size(); ++k) table->setItem(i, k, new QTableWidgetItem(cells[k]));
    }
    table->resizeColumnsToContents();
    table->resizeRowsToContents();
  };
  connect(freeze, &QPushButton::clicked, &dialog, [&] {
    QApplication::setOverrideCursor(Qt::WaitCursor);  // the drawing set is made once for its sheets' numbers
    const std::string snapshot = doc::permitSnapshot(modeler_.document(), true);
    QApplication::restoreOverrideCursor();
    if (report(modeler_.freezePermitSet(date->text().trimmed().toStdString(), number->text().trimmed().toStdString(), snapshot)))
      refreshPanels();
    refresh();
  });
  connect(unfreeze, &QPushButton::clicked, &dialog, [&] {
    if (report(modeler_.unfreezePermitSet())) refreshPanels();
    refresh();
  });
  refresh();
  dialog.exec();
}

}  // namespace sbr::app
