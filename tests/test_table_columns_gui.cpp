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
#include <QScreen>
#include <QScrollBar>
#include <QSet>
#include <QPushButton>
#include <QStandardPaths>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
// What a combo box needs to show its current choice whole: Qt's own size hint of a combo box holding only that choice
// (lane uifix2: a combo column is as wide as the shown choice; its list opens as wide as the longest).
int shownChoiceWidth(const QComboBox* combo) {
  QComboBox probe;
  probe.setFont(combo->font());
  probe.addItem(combo->currentText());
  return probe.sizeHint().width();
}

// What does not fit in a column, as words for the failure ("" when everything fits): the header's words, each cell's
// words (with the style's text margins), each combo box's shown choice and each other cell widget at its size hint.
QString cut(const QTableWidget* t) {
  QStringList out;
  const QHeaderView* header = t->horizontalHeader();
  const int margin = 2 * (t->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, t) + 1);
  for (int c = 0; c < t->columnCount(); ++c) {
    const int width = header->sectionSize(c);
    const QString title = t->horizontalHeaderItem(c) ? t->horizontalHeaderItem(c)->text() : QString();
    if (header->fontMetrics().horizontalAdvance(title) + 2 * header->style()->pixelMetric(QStyle::PM_HeaderMargin, nullptr, header) > width)
      out << QStringLiteral("%1: header 「%2」 in %3 px (text %4, hint %5)").arg(t->objectName()).arg(title).arg(width).arg(header->fontMetrics().horizontalAdvance(title)).arg(header->sectionSizeHint(c));
    for (int r = 0; r < t->rowCount(); ++r) {
      if (const QWidget* w = t->cellWidget(r, c)) {
        const auto* combo = qobject_cast<const QComboBox*>(w);
        const int want = combo ? shownChoiceWidth(combo) : w->sizeHint().width();
        if (want > width)
          out << QStringLiteral("%1 (%2,%3): widget wants %4 px, column %5 px").arg(t->objectName()).arg(r).arg(c).arg(want).arg(width);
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
    sbr::test::whenWindow(100, [&] {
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

  // Lane uifix2 (docs/lanes/uifix2.md): on the 梁の材 tab the 基準強度 combo column was as wide as its longest choice and
  // pushed the Young's modulus and its source out of sight; and the roles beam and girder were both 「梁（モデルに無し）」.
  void beamTimberTabFitsAndNamesEachRole() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QStringList failures;
    bool seen = false;
    sbr::test::whenWindow(100, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      seen = true;
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"));
      auto* t = dialog->findChild<QTableWidget*>(QStringLiteral("beamTimberTable"));
      if (!tabs || !t) { failures << QStringLiteral("no beam timber table"); dialog->reject(); return; }
      for (int i = 0; i < tabs->count(); ++i)
        if (tabs->tabText(i) == QStringLiteral("梁の材")) tabs->setCurrentIndex(i);
      QTest::qWait(50);
      if (!t->isVisible()) { failures << QStringLiteral("梁の材 not shown"); dialog->reject(); return; }
      if (const QString c = cut(t); !c.isEmpty()) failures << c;
      // Each role its own name.
      QSet<QString> names;
      for (int r = 0; r < t->rowCount(); ++r) {
        const QString name = t->item(r, 0)->text();
        if (names.contains(name)) failures << QStringLiteral("two rows named 「%1」").arg(name);
        names.insert(name);
      }
      bool girder = false, beam = false;
      for (const QString& n : names) {
        girder = girder || n.startsWith(QStringLiteral("大梁"));
        beam = beam || n.startsWith(QStringLiteral("梁（胴差・床梁などに分けていない梁）"));
      }
      if (!girder || !beam) failures << QStringLiteral("roles girder / beam not named: ") + QStringList(names.values()).join(QLatin1Char(','));
      // The 基準強度 column is not as wide as the longest choice, and every column fits when the screen is wide enough.
      auto* combo = qobject_cast<QComboBox*>(t->cellWidget(0, 1));
      if (!combo) { failures << QStringLiteral("no 基準強度 combo"); dialog->reject(); return; }
      const int column = t->horizontalHeader()->sectionSize(1);
      if (column >= combo->sizeHint().width())
        failures << QStringLiteral("基準強度 column %1 px is as wide as the longest choice %2 px").arg(column).arg(combo->sizeHint().width());
      const int need = t->horizontalHeader()->length() + t->verticalHeader()->width() + 2 * t->frameWidth() +
                       t->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, t) + 80;
      const QScreen* screen = dialog->screen();
      if (screen && need <= screen->availableGeometry().width() * 9 / 10 && t->horizontalScrollBar()->isVisible())
        failures << QStringLiteral("梁の材: a side scroll bar (columns %1 px, table %2 px)").arg(t->horizontalHeader()->length()).arg(t->viewport()->width());
      // The list opens as wide as its longest choice, so every choice reads whole there.
      combo->showPopup();
      QTest::qWait(50);
      if (combo->view()->width() < combo->view()->sizeHintForColumn(0))
        failures << QStringLiteral("list %1 px narrower than its longest choice %2 px").arg(combo->view()->width()).arg(combo->view()->sizeHintForColumn(0));
      combo->hidePopup();
      // Choosing the longest choice: the column grows to show it.
      int longest = 0;
      for (int i = 1; i < combo->count(); ++i)
        if (combo->itemText(i).size() > combo->itemText(longest).size()) longest = i;
      combo->setCurrentIndex(longest);
      QTest::qWait(50);
      if (const QString c = cut(t); !c.isEmpty()) failures << QStringLiteral("after choosing the longest: ") + c;
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("structureInputsAction"))->trigger();
    QVERIFY(seen);
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char(';'))));
  }
};

QTEST_MAIN(TableColumnsGui)
#include "test_table_columns_gui.moc"
