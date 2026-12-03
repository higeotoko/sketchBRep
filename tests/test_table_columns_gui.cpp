// Lane uifix (docs/lanes/uifix.md): the tables of 「構造・材料の入力」 had no column widths, so every column was Qt's
// default width and at 175 % display a role's words (「（ほかの部材すべて）」), a grade or a header were cut while the
// right of the table stayed empty. Each column is now as wide as its header and its widest cell or choice, and the
// last column takes the rest. This looks at every tab's table, with the dialog's own fonts and style (any scale).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QHeaderView>
#include <QPushButton>
#include <QStandardPaths>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
// What does not fit in a column, as words for the failure ("" when everything fits): the header's words, each cell's
// words (with the style's text margins) and each cell's widget at its size hint.
QString cut(const QTableWidget* t) {
  QStringList out;
  const QHeaderView* header = t->horizontalHeader();
  const int margin = 2 * (t->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, t) + 1);
  for (int c = 0; c < t->columnCount(); ++c) {
    const int width = header->sectionSize(c);
    const QString title = t->horizontalHeaderItem(c) ? t->horizontalHeaderItem(c)->text() : QString();
    if (header->fontMetrics().horizontalAdvance(title) + 2 * header->style()->pixelMetric(QStyle::PM_HeaderMargin, nullptr, header) > width)
      out << QStringLiteral("%1: header 「%2」 in %3 px").arg(t->objectName()).arg(title).arg(width);
    for (int r = 0; r < t->rowCount(); ++r) {
      if (const QWidget* w = t->cellWidget(r, c)) {
        if (w->sizeHint().width() > width)
          out << QStringLiteral("%1 (%2,%3): widget wants %4 px, column %5 px").arg(t->objectName()).arg(r).arg(c)
                     .arg(w->sizeHint().width()).arg(width);
      } else if (const QTableWidgetItem* item = t->item(r, c)) {
        if (t->fontMetrics().horizontalAdvance(item->text()) + margin > width)
          out << QStringLiteral("%1 (%2,%3): 「%4」 in %5 px").arg(t->objectName()).arg(r).arg(c).arg(item->text()).arg(width);
      }
    }
  }
  return out.join(QLatin1Char('\n'));
}
}  // namespace

class TableColumnsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void structureInputsColumnsAreNotNarrowerThanTheirWords() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    // Two rows of the 使用構造材料 table: the role whose name is the longest (「（ほかの部材すべて）」) and a long grade.
    const json r = json::parse(api.execute(json{{"command", "set_structural_materials"},
                                                {"args", {{"items", json::array({
                                                    {{"role", "default"}, {"material", "すぎ"}, {"grade", "E70 機械等級区分 JAS 構造用製材"},
                                                     {"source", "GUI テストの仮の資料"}},
                                                    {{"role", "column"}, {"material", "ひのき"}, {"grade", "目視等級区分 甲種 2 級"},
                                                     {"moisture", "D20"}, {"treatment", "加圧注入 K3"}}})}}}}.dump()));
    QVERIFY2(r.value("ok", false), r.dump().c_str());

    QStringList failures;
    bool seen = false;
    QTimer::singleShot(100, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      seen = true;
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"));
      if (!tabs) { failures << QStringLiteral("no tabs"); dialog->reject(); return; }
      // Every tab once, as the person would: a table is fitted when it is first shown.
      for (int i = 0; i < tabs->count(); ++i) {
        tabs->setCurrentIndex(i);
        QTest::qWait(50);
        for (auto* t : tabs->widget(i)->findChildren<QTableWidget*>()) {
          if (!t->isVisible()) continue;
          if (const QString c = cut(t); !c.isEmpty()) failures << tabs->tabText(i) + QStringLiteral(": ") + c;
          // The last column takes the rest: no empty space on the table's right.
          const QHeaderView* header = t->horizontalHeader();
          if (header->length() < t->viewport()->width())
          {
            QStringList w; for (int c = 0; c < header->count(); ++c) w << QString::number(header->sectionSize(c));
            failures << QStringLiteral("%1: columns %2 px, table %3 px, header %4 px, stretch %5, [%6]").arg(t->objectName()).arg(header->length()).arg(t->viewport()->width()).arg(header->width()).arg(header->stretchLastSection()).arg(w.join(","));
          }
        }
      }
      // A row added and a long word typed later: its column grows.
      tabs->setCurrentIndex(0);
      auto* materials = dialog->findChild<QTableWidget*>(QStringLiteral("structuralMaterialsTable"));
      auto* add = dialog->findChild<QPushButton*>(QStringLiteral("structuralMaterialsAdd"));
      if (!materials || !add) { failures << QStringLiteral("no materials table"); dialog->reject(); return; }
      add->click();
      materials->setItem(materials->rowCount() - 1, 2, new QTableWidgetItem(QStringLiteral("JAS 構造用集成材 E95-F315 同一等級構成")));
      QTest::qWait(30);
      if (const QString c = cut(materials); !c.isEmpty()) failures << QStringLiteral("after typing: ") + c;
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("structureInputsAction"))->trigger();
    QVERIFY(seen);
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char('\n'))));
  }
};

QTEST_MAIN(TableColumnsGui)
#include "test_table_columns_gui.moc"
