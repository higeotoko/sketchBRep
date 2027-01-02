// docs/lanes/interior1.md: 特記仕様書の入力 on the screen. Three parts: the items no other window keeps (仮設工事 ...), the rows
// the person adds, and what the sheet still says 未入力 of with the window each is given in (opened from here). OK keeps the
// first two with the project (doc::setSpecInputs, one undo step).
#include "MainWindow.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MeaningColors.h"
#include "SpecClausesPage.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "sbr/doc/SpecInputs.h"

namespace sbr::app {
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
// The item of 計画概要の項目 a row of the sheet comes from ("" when it is not one item).
QString outlineKeyOf(const QString& row) {
  static const std::vector<std::pair<const char*, const char*>> keys = {
      {"工事の種別・構造", "work_kind"}, {"工期（予定）", "start_date"}, {"軒天", "ext_soffit"}, {"破風・鼻隠し", "ext_fascia"}, {"雨樋", "ext_gutter"},
      {"基礎の仕上げ", "ext_foundation"}, {"雨戸・シャッター", "ext_shutter"}, {"庇", "ext_canopy"}, {"ポーチ", "ext_porch"}, {"ベランダ・バルコニー", "ext_balcony"},
      {"給水の方法", "supply_water"}, {"給湯の方法", "supply_hot_water"}, {"排水の方法", "supply_drainage"}, {"ガス", "supply_gas"}};
  for (const auto& [words, key] : keys)
    if (row == QString::fromUtf8(words)) return QString::fromLatin1(key);
  return {};
}
QTableWidget* tableOf(const QStringList& headers, const QString& name) {
  auto* t = new QTableWidget(0, static_cast<int>(headers.size()));
  t->setObjectName(name);
  t->setHorizontalHeaderLabels(headers);
  t->verticalHeader()->hide();
  t->horizontalHeader()->setStretchLastSection(true);
  t->setSelectionBehavior(QAbstractItemView::SelectRows);
  return t;
}
QTableWidgetItem* fixed(const QString& text) {
  auto* i = new QTableWidgetItem(text);
  i->setFlags(i->flags() & ~Qt::ItemIsEditable);
  return i;
}
QLabel* note(const QString& text) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  return l;
}
}  // namespace

void MainWindow::showSpecInputsDialog(const QString& focusKey) {
  const doc::SpecInputs now = doc::specInputsOf(modeler_.document());
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("specInputsDialog"));
  dialog.setWindowTitle(tr("特記仕様書の入力"));
  auto* layout = new QVBoxLayout(&dialog);
  layout->addWidget(new DetailNote(tr("実施図の「特記仕様書」に出る言葉のうち、ほかに入れる所が無い物を入れます。"),
                             tr("壁・屋根・基礎・設備などは、元の窓で入れた値がそのまま出ます（3 つめのタブに、まだ未入力の行と入れる窓があります）。")));
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("specInputsTabs"));
  layout->addWidget(tabs, 1);

  // 1. the items
  const auto& fields = doc::specInputFields();
  auto* items = tableOf({tr("工事"), tr("項目"), tr("仕様")}, QStringLiteral("specInputsItems"));
  items->setRowCount(static_cast<int>(fields.size()));
  std::vector<QLineEdit*> editors;
  for (int i = 0; i < items->rowCount(); ++i) {
    const doc::SpecInputField& f = fields[static_cast<std::size_t>(i)];
    items->setItem(i, 0, fixed(q(f.work)));
    items->setItem(i, 1, fixed(q(f.item)));
    const auto it = now.items.find(f.key);
    auto* line = new QLineEdit(it == now.items.end() ? QString() : q(it->second));
    line->setObjectName(QStringLiteral("specInput_") + q(f.key));
    line->setMaxLength(100);
    line->setPlaceholderText(q(f.hint));
    items->setCellWidget(i, 2, line);
    editors.push_back(line);
  }
  items->resizeColumnsToContents();
  auto* first = new QWidget;
  auto* firstLayout = new QVBoxLayout(first);
  firstLayout->addWidget(note(tr("足場・養生・仮設の電気・仮設の水と、基礎の下の地業・捨てコンクリート・防湿シートは、空のままだと図面に「未入力」と出ます。ほかの項目は、入れた時だけ出ます。")));
  firstLayout->addWidget(items);
  tabs->addTab(first, tr("仮設工事など"));

  // 2. the rows added
  auto* rows = tableOf({tr("工事"), tr("項目"), tr("仕様")}, QStringLiteral("specInputsRows"));
  const auto append = [rows](const doc::SpecInputRow& r) {
    const int at = rows->rowCount();
    rows->insertRow(at);
    rows->setItem(at, 0, new QTableWidgetItem(q(r.work)));
    rows->setItem(at, 1, new QTableWidgetItem(q(r.item)));
    rows->setItem(at, 2, new QTableWidgetItem(q(r.words)));
  };
  for (const doc::SpecInputRow& r : now.rows) append(r);
  rows->setColumnWidth(0, 130);
  rows->setColumnWidth(1, 200);
  auto* second = new QWidget;
  auto* secondLayout = new QVBoxLayout(second);
  secondLayout->addWidget(note(tr("この家だけの決まりを、行で足します。工事の名前が表にある物（木工事など）は、その工事の最後に並びます。")));
  secondLayout->addWidget(rows);
  auto* rowButtons = new QHBoxLayout;
  auto* add = new QPushButton(tr("行を足す"));
  add->setObjectName(QStringLiteral("specInputsAdd"));
  auto* remove = new QPushButton(tr("選んだ行を消す"));
  remove->setObjectName(QStringLiteral("specInputsRemove"));
  add->setAutoDefault(false);
  remove->setAutoDefault(false);
  rowButtons->addWidget(add);
  rowButtons->addWidget(remove);
  rowButtons->addStretch();
  secondLayout->addLayout(rowButtons);
  connect(add, &QPushButton::clicked, &dialog, [rows, append] {
    append({});
    rows->setCurrentCell(rows->rowCount() - 1, 0);
  });
  connect(remove, &QPushButton::clicked, &dialog, [rows] {
    if (rows->currentRow() >= 0) rows->removeRow(rows->currentRow());
  });
  tabs->addTab(second, tr("足す行"));

  // 3. what is still 未入力, and its window
  auto* open = tableOf({tr("工事"), tr("項目"), tr("今の言葉"), tr("入れる所")}, QStringLiteral("specInputsOpen"));
  open->setEditTriggers(QAbstractItemView::NoEditTriggers);
  auto* third = new QWidget;
  auto* thirdLayout = new QVBoxLayout(third);
  thirdLayout->addWidget(note(tr("図面で「未入力」になる行です。行をダブルクリックすると、入れる窓が開きます。窓で入れた値はすぐ案件に入ります。")));
  thirdLayout->addWidget(open);
  auto* go = new QPushButton(tr("選んだ行を入れる窓を開く"));
  go->setObjectName(QStringLiteral("specInputsGo"));
  go->setAutoDefault(false);
  thirdLayout->addWidget(go, 0, Qt::AlignLeft);
  tabs->addTab(third, QString());
  const SpecClausesPage clauses = specClausesPage(now.clauses);  // lane finishspec1
  tabs->addTab(clauses.widget, tr("決まった項目（文を選ぶ）"));
  const auto refill = [this, open, tabs] {
    const auto missing = doc::specOpenRows(modeler_.document());
    open->setRowCount(static_cast<int>(missing.size()));
    for (int i = 0; i < open->rowCount(); ++i) {
      const doc::SpecOpenRow& r = missing[static_cast<std::size_t>(i)];
      open->setItem(i, 0, fixed(q(r.work)));
      open->setItem(i, 1, fixed(q(r.item)));
      open->setItem(i, 2, fixed(q(r.words)));
      open->setItem(i, 3, fixed(q(r.place.window)));
      open->item(i, 0)->setData(Qt::UserRole, q(r.place.screen));
    }
    open->resizeColumnsToContents();
    open->setColumnWidth(2, std::min(open->columnWidth(2), 260));
    tabs->setTabText(2, tr("未入力の行（%1）").arg(open->rowCount()));
  };
  refill();
  const auto goTo = [this, open, tabs, refill, items, editors, clauses] {
    const int row = open->currentRow();
    if (row < 0) return;
    const QString screen = open->item(row, 0)->data(Qt::UserRole).toString();
    const QString work = open->item(row, 0)->text(), name = open->item(row, 1)->text();
    if (screen == QStringLiteral("spec_inputs")) {  // lane uxreview2: to the item itself, not only its tab
      tabs->setCurrentIndex(3);
      if (clauses.show(work, name)) return;
      tabs->setCurrentIndex(0);
      for (int i = 0; i < items->rowCount(); ++i)
        if (items->item(i, 0)->text() == work && items->item(i, 1)->text() == name) {
          items->setCurrentCell(i, 2);
          items->scrollToItem(items->item(i, 0));
          editors[static_cast<std::size_t>(i)]->setFocus(Qt::OtherFocusReason);
        }
      return;
    }
    if (screen == QStringLiteral("finish_materials")) showFinishMaterialsDialog();
    else if (screen == QStringLiteral("outline")) showProjectOutlineDialog(outlineKeyOf(name));
    else if (screen.startsWith(QStringLiteral("structure:"))) showStructureInputsDialog(screen.mid(10).toInt());
    else if (screen == QStringLiteral("equipment")) showEquipmentDialog();
    else if (screen == QStringLiteral("plumbing")) showPlumbingDialog();
    else if (screen == QStringLiteral("types")) showElementTypesDialog();
    else if (screen == QStringLiteral("insulation")) showInsulationDialog();
    else if (screen == QStringLiteral("rooms")) showRoomsDialog();
    else if (screen == QStringLiteral("roof_members")) showRoofMembersDialog();  // lane roofmat1
    else if (screen == QStringLiteral("schedules")) showSchedulesDialog();
    else if (screen == QStringLiteral("drainage")) showSiteDrainageDialog();
    else return setStatus(tr("この行は、モデルの側で入れます：%1").arg(open->item(row, 3)->text()));
    refill();
  };
  connect(go, &QPushButton::clicked, &dialog, goTo);
  connect(open, &QTableWidget::cellDoubleClicked, &dialog, [goTo](int, int) { goTo(); });

  auto* error = note({});
  error->setObjectName(QStringLiteral("specInputsError"));
  showMeaning(error, Meaning::Bad);
  error->hide();
  layout->addWidget(error);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("仕様を決める"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  bool changed = false;
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    if (auto* on = dialog.focusWidget()) on->clearFocus();  // a cell still being written
    doc::SpecInputs asked;
    asked.clauses = clauses.chosen();
    for (std::size_t i = 0; i < fields.size(); ++i)
      if (const QString words = editors[i]->text().trimmed(); !words.isEmpty()) asked.items[fields[i].key] = words.toStdString();
    for (int i = 0; i < rows->rowCount(); ++i) {
      const auto cell = [&](int column) { return rows->item(i, column) ? rows->item(i, column)->text().trimmed().toStdString() : std::string(); };
      doc::SpecInputRow r{cell(0), cell(1), cell(2)};
      if (!r.work.empty() || !r.item.empty() || !r.words.empty()) asked.rows.push_back(std::move(r));  // an empty row is none
    }
    if (!(asked == now)) {
      if (const Status done = doc::setSpecInputs(modeler_, asked); !done) {  // said here: what was typed stays
        error->setText(q(done.message()));
        error->show();
        return;
      }
      changed = true;
    }
    dialog.accept();
  });
  dialog.resize(860, 620);
  if (!focusKey.isEmpty())  // lane stdspec1: opened at one of the items
    QTimer::singleShot(0, &dialog, [&] {
      for (std::size_t i = 0; i < fields.size(); ++i)
        if (q(fields[i].key) == focusKey) {
          items->setCurrentCell(static_cast<int>(i), 2);
          items->scrollToItem(items->item(static_cast<int>(i), 0));
          editors[i]->setFocus(Qt::OtherFocusReason);
        }
    });
  if (dialog.exec() != QDialog::Accepted || !changed) return;
  setStatus(tr("特記仕様書の入力を決めました（Ctrl+Z で戻せます）"));
  refreshPanels();
}
}  // namespace sbr::app
