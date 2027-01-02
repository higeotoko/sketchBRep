// Lane link1 (docs/lanes/structurecalc.md): ファイル › 構造計算の一覧（全部の章・参考）…: every chapter of the 許容応力度計算 on one page, the greatest
// 検定比, what is 未評価 and what is missing, with what each chapter took from the ones before it. The same values as the AI's
// structural_checks and the 構造計算書's own. Nothing is typed here: a chapter's own screen opens from its row.
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>

#include "MainWindow.h"
#include "TableColumns.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralReport.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
QString word(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? q(j.at(key).get<std::string>()) : QString(); }
QString ratioText(const json& v) { return v.is_number() ? q(doc::reportRatioText(v.get<double>())) : QStringLiteral("—"); }
// The chapter's own screen: the menu's action.
QString doorOf(const QString& id) {
  static const std::pair<const char*, const char*> doors[] = {
      {"route", "structuralRouteAction"},   {"seismic", "seismicLoadAction"},     {"wind", "windLoadAction"},     {"wall_lines", "wallLineAction"},
      {"diaphragm", "floorDiaphragmAction"}, {"joints", "jointCheckAction"},      {"beams", "memberCheckAction"}, {"beam_details", "memberCheckAction"}, {"wind_beams", "memberCheckAction"}, {"columns", "memberCheckAction"},
      {"posts", "postCheckAction"},         {"sill", "sillCheckAction"},          {"eaves", "eaveCheckAction"},   {"ground", "groundStressAction"},
      {"pressure", "foundationPressureAction"}, {"foundation_beams", "foundationBeamAction"}};
  for (const auto& [chapter, action] : doors)
    if (id == QLatin1String(chapter)) return QLatin1String(action);
  return {};
}
}  // namespace

void MainWindow::showStructuralChecksDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("structuralChecksDialog"));
  dialog.setWindowTitle(tr("構造計算の一覧（全部の章・参考）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("structuralChecksSummary"));
  summary->setWordWrap(true);
  layout->addWidget(summary);
  auto* table = new QTableWidget(0, 8);
  table->setObjectName(QStringLiteral("structuralChecksTable"));
  table->setHorizontalHeaderLabels({tr("章"), tr("結果"), tr("いちばん大きい検定比"), tr("以内"), tr("超える"), tr("未評価"), tr("足りない物"), tr("いちばん大きい所")});
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->setWordWrap(false);
  layout->addWidget(table, 3);
  auto* agreement = new QLabel;  // lane struct1
  agreement->setObjectName(QStringLiteral("structuralChecksAgreement"));
  agreement->setWordWrap(true);
  layout->addWidget(agreement);
  auto* detail = new QPlainTextEdit;
  detail->setObjectName(QStringLiteral("structuralChecksDetail"));
  detail->setReadOnly(true);
  layout->addWidget(detail, 2);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto* open = buttons->addButton(tr("この章の画面を開く..."), QDialogButtonBox::ActionRole);
  open->setObjectName(QStringLiteral("structuralChecksOpen"));
  auto* beams = buttons->addButton(tr("部材を 3D で見る"), QDialogButtonBox::ActionRole);  // lane structview1: this list shuts, the panel does not stop the 3D
  beams->setObjectName(QStringLiteral("structuralChecksBeams"));
  auto* book = buttons->addButton(tr("構造計算書を開く..."), QDialogButtonBox::ActionRole);
  book->setObjectName(QStringLiteral("structuralChecksBook"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  json rows = json::array();
  const auto show = [&] {
    const int r = table->currentRow();
    if (r < 0 || r >= static_cast<int>(rows.size())) return detail->clear();
    const json& c = rows.at(static_cast<std::size_t>(r));
    QStringList lines{word(c, "chapter") + QStringLiteral("：") + word(c, "state")};
    if (!word(c, "worst").isEmpty()) lines << tr("いちばん大きい所：%1　検定比 %2").arg(word(c, "worst"), ratioText(c.at("worst_ratio")));
    if (!word(c, "from").isEmpty()) lines << QString() << tr("前の章から受けた値（人の入力がある物は、そちらを使います）") << word(c, "from");
    if (!word(c, "missing").isEmpty()) lines << QString() << tr("足りない物") << word(c, "missing");
    detail->setPlainText(lines.join(QLatin1Char('\n')));
    open->setEnabled(!doorOf(word(c, "id")).isEmpty());
  };
  const auto fill = [&] {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const json all = json::parse(doc::structuralChecks(modeler_.document()));
    QApplication::restoreOverrideCursor();
    rows = all.at("rows");
    const QString status = word(all, "status");
    const json& n = all.at("counts");
    QString head = status == QLatin1String("over") ? tr("参考値を超える所があります") : status == QLatin1String("within") ? tr("全部の章が参考値内です") : tr("未評価です（まだ計算できない章があります）");
    head += tr("　以内 %1・超える %2・未評価 %3").arg(n.at("以内").get<int>()).arg(n.at("超える").get<int>()).arg(n.at("未評価").get<int>());
    if (all.at("worst").is_object())
      head += tr("\n計算できた中でいちばん大きい検定比：%1（%2 %3 %4 %5）").arg(ratioText(all.at("worst").at("ratio")), word(all.at("worst"), "part"), word(all.at("worst"), "place"), word(all.at("worst"), "what"), word(all.at("worst"), "load"));
    summary->setText(head + QStringLiteral("\n") + word(all, "notice"));
    int same = 0, different = 0;
    QStringList differs, told;
    for (const auto& a : all.at("agreement")) {
      if (word(a, "state") == QLatin1String("one")) continue;
      const QString line = word(a, "what") + QStringLiteral("：") + word(a, "text") + (word(a, "unit").isEmpty() ? QString() : QStringLiteral(" ") + word(a, "unit"));
      told << line;
      if (word(a, "state") == QLatin1String("different")) ++different, differs << line;
      else ++same;
    }
    agreement->setText(tr("章どうしの照合（同じ力・材料・寸法）：同じ %1・違う %2").arg(same).arg(different) + (differs.isEmpty() ? QString() : QStringLiteral("\n⚠ ") + differs.join(QStringLiteral("\n⚠ "))));
    agreement->setToolTip(told.join(QLatin1Char('\n')));
    const int at = std::max(0, table->currentRow());
    table->setRowCount(0);
    for (const auto& c : rows) {
      const int r = table->rowCount();
      table->insertRow(r);
      const QString lacks = word(c, "missing");
      const QStringList cells{word(c, "chapter"), word(c, "state"), ratioText(c.at("worst_ratio")), QString::number(c.at("within").get<int>()), QString::number(c.at("over").get<int>()), QString::number(c.at("open").get<int>()),
                              lacks.isEmpty() ? QStringLiteral("—") : tr("%1 件").arg(lacks.count(QLatin1Char('\n')) + 1), word(c, "worst")};
      for (int k = 0; k < cells.size(); ++k) {
        auto* item = new QTableWidgetItem(cells[k]);
        if (k >= 2 && k <= 6) item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        table->setItem(r, k, item);
      }
    }
    if (table->rowCount() > 0) table->setCurrentCell(std::min(at, table->rowCount() - 1), 0);
    show();
  };
  connect(table, &QTableWidget::currentCellChanged, &dialog, [&](int, int, int, int) { show(); });
  const auto openChapter = [&] {
    const int r = table->currentRow();
    if (r < 0 || r >= static_cast<int>(rows.size())) return;
    if (auto* door = findChild<QAction*>(doorOf(word(rows.at(static_cast<std::size_t>(r)), "id")))) door->trigger(), fill();  // the inputs may have changed
  };
  connect(open, &QPushButton::clicked, &dialog, openChapter);
  connect(table, &QTableWidget::cellDoubleClicked, &dialog, [&](int, int) { openChapter(); });
  bool wantsBook = false, wantsBeams = false;
  connect(beams, &QPushButton::clicked, &dialog, [&] {
    wantsBeams = true;
    dialog.accept();
  });
  connect(book, &QPushButton::clicked, &dialog, [&] {
    wantsBook = true;
    dialog.accept();
  });
  fill();
  fitColumnsToContents(table);
  const QSize room = screen() ? screen()->availableGeometry().size() : QSize(1280, 800);
  dialog.resize(std::min(1080, room.width() * 9 / 10), std::min(760, room.height() * 9 / 10));
  dialog.exec();
  if (wantsBeams) showMemberResults();
  if (wantsBook)
    if (auto* door = findChild<QAction*>(QStringLiteral("structuralReportAction"))) door->trigger();
}

}  // namespace sbr::app
