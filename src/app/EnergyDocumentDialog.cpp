// docs/lanes/energy3.md (A3-2 段4): the 省エネ適判's documents (建築物省エネ法施行規則 第3条第1項の表) held up against the
// drawing set made now and the model, in one window: what each document is to show, whether the set shows it, and
// what to give. A row's double click (or 「この行を入れる…」) closes the window and opens the screen that takes it in.
#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "MainWindow.h"
#include "DrawingSetWait.h"
#include "MeaningColors.h"
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {

void MainWindow::showEnergyDocumentReview() {
  doc::DrawingSetSpec spec;  // the names of the sheets are what is matched (no map picture fetched)
  spec.cache = doc::sharedDrawingSetCache();  // lane perfdrawings
  const auto waited = drawingSetWithWait(this, modeler_.document(), spec);
  if (!waited) return;  // 中止
  const auto& set = *waited;
  const doc::EnergyDocumentReview review = doc::energyDocumentReview(modeler_.document(), set ? &*set : nullptr);

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("energyDocumentDialog"));
  dialog.setWindowTitle(tr("省エネ適判の図書の照合（規則第3条）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* summary = new QLabel(tr("<b>明示あり %1・抜け %2</b>　%3")
                                 .arg(review.shown)
                                 .arg(review.missing)
                                 .arg(review.required ? tr("性能基準：省エネ適判の確保計画に添える図書です。")
                                      : review.smallExempt ? tr("新3号・建築士の設計：省エネ適判の対象外です（建築物省エネ法 第11条第1項。基準に適合させる義務は残ります。参考の照合）。")
                                      : tr("仕様基準：省エネ適判は要りません（参考の照合）。")));
  summary->setObjectName(QStringLiteral("energyDocumentSummary"));
  summary->setWordWrap(true);
  layout->addWidget(summary);
  if (!set) {
    auto* error = new QLabel(tr("図面一式を作れないので、紙の有無は照らしていません：%1").arg(QString::fromStdString(set.error())));
    error->setWordWrap(true);
    layout->addWidget(error);
  }
  auto* how = new QLabel(tr("抜けの行をダブルクリックか「この行を入れる…」で、入れる画面を開きます。照らすだけで、判定は判定機関です。"));
  how->setWordWrap(true);
  layout->addWidget(how);

  const draw::Table t = doc::energyDocumentTable(review);
  auto* table = new QTableWidget(static_cast<int>(t.rows.size()), static_cast<int>(t.headers.size()));
  table->setObjectName(QStringLiteral("energyDocumentTable"));
  QStringList headers;
  for (const std::string& h : t.headers) headers << QString::fromStdString(h);
  table->setHorizontalHeaderLabels(headers);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->setWordWrap(true);
  for (int r = 0; r < static_cast<int>(t.rows.size()); ++r) {
    const doc::EnergyDocumentRow& row = review.rows[static_cast<std::size_t>(r)];
    for (int c = 0; c < static_cast<int>(t.rows[r].size()); ++c) {
      auto* item = new QTableWidgetItem(QString::fromStdString(t.rows[r][c]));
      if (c == 3) {  // the state: 抜け orange (still to be written), 明示あり green, the rest as they are
        if (row.state == "missing") showMeaning(item, Meaning::Attention);
        else if (row.state == "shown") showMeaning(item, Meaning::Good);
      }
      if (!row.fix.empty()) item->setToolTip(QString::fromStdString(row.fix));
      table->setItem(r, c, item);
    }
  }
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
  table->horizontalHeader()->setStretchLastSection(true);
  table->resizeColumnsToContents();
  const int zenkaku = table->fontMetrics().horizontalAdvance(QChar(0x3042));
  table->setColumnWidth(2, std::min(table->columnWidth(2), 22 * zenkaku));
  table->setColumnWidth(4, std::min(table->columnWidth(4), 22 * zenkaku));
  table->resizeRowsToContents();
  layout->addWidget(table, 1);
  auto* notes = new QLabel(QString::fromStdString(review.source));
  notes->setWordWrap(true);
  layout->addWidget(notes);

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto* take = buttons->addButton(tr("この行を入れる…"), QDialogButtonBox::ActionRole);
  take->setObjectName(QStringLiteral("energyDocumentTake"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  int chosen = -1;
  const auto open = [&](int row) {
    if (row < 0 || row >= static_cast<int>(review.rows.size()) || review.rows[static_cast<std::size_t>(row)].action.empty())
      return;
    chosen = row;
    dialog.accept();
  };
  connect(table, &QTableWidget::cellDoubleClicked, &dialog, [&](int row, int) { open(row); });
  connect(take, &QPushButton::clicked, &dialog, [&] { open(table->currentRow()); });
  const auto enable = [&] {
    const int row = table->currentRow();
    take->setEnabled(row >= 0 && row < static_cast<int>(review.rows.size()) &&
                     !review.rows[static_cast<std::size_t>(row)].action.empty());
  };
  connect(table, &QTableWidget::currentCellChanged, &dialog, enable);
  enable();
  dialog.resize(std::max(1100, 96 * zenkaku), 640);
  if (dialog.exec() != QDialog::Accepted || chosen < 0) return;

  const doc::EnergyDocumentRow& row = review.rows[static_cast<std::size_t>(chosen)];
  const auto trigger = [this](const char* id) {
    if (auto* menuAction = findChild<QAction*>(QString::fromLatin1(id))) menuAction->trigger();
  };
  if (!row.targets.empty()) setSelection(row.targets);
  if (row.action == "equipment") showEquipmentDialog();
  else if (row.action == "envelope") showScheduleTab(17);
  else if (row.action == "insulation") {
    if (row.targets.empty()) showScheduleTab(17);
    else showInsulationDialog();
  } else if (row.action == "north") trigger("siteNorthByAngleAction");
  else if (row.action == "site") trigger("setSiteBoundaryAction");
  else if (row.action == "vicinity") showVicinityMapDialog();
  else if (row.action == "detail_drawings") showDetailDrawingsDialog();
  else if (row.action == "rooms") showRoomsDialog();
  else if (row.action == "openings") showSchedulesDialog();
  else if (row.action == "foundation") setStatus(tr("構造 › 基礎 の計画（布基礎・べた基礎）で基礎を作ります"));
  refreshPanels();
}

}  // namespace sbr::app
