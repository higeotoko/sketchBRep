// Lane smallfix7 (docs/lanes/smallfix7.md), on the screen: the submission review's tab 「添付を要しない図書（新3号）」
// shows the model's storeys and floor area beside the inputs; its button opens the project outline at the input still
// missing (建築士の設計), and when the review comes back the tab says 適用 and the table marks the documents not to attach.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <nlohmann/json.hpp>

#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using json = nlohmann::json;

class Smallfix7Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theExemptionTabAsksForTheArchitectAndThenApplies() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    QVERIFY(m.setLevels({{"", "1FL", 0}}));
    // A one-storey house of another shape than the examples (a T of 10 m × 6 m and 4 m × 3 m).
    const json t = {{0, 0}, {10000, 0}, {10000, 6000}, {7000, 6000}, {7000, 9000}, {3000, 9000}, {3000, 6000}, {0, 6000}, {0, 0}};
    const json r = json::parse(api.execute(json{{"command", "create_wall"},
                                                {"args", {{"points", t}, {"thickness", 120}, {"height", 2800}}}}.dump()));
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    QVERIFY(m.setProjectOutline({{"building_class", "3"}, {"main_use", "一戸建ての住宅"}, {"fire_zone", "none"}}));

    int step = 0;
    QString firstSummary, secondSummary, foundationState, tabName;
    bool architectFocused = false;
    QTimer timer;
    timer.setInterval(100);
    connect(&timer, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || qobject_cast<QProgressDialog*>(dialog)) return;  // the wait before a window is not the window
      if (step == 0 || step == 2) {
        auto* summary = dialog->findChild<QLabel*>(QStringLiteral("permitExemptionSummary"));
        auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("permitExemptionTable"));
        auto* input = dialog->findChild<QPushButton*>(QStringLiteral("permitExemptionInput"));
        auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("permitSubmissionTabs"));
        if (!summary || !table || !input || !tabs) return dialog->reject();
        if (step == 0) {
          firstSummary = summary->text();
          for (int i = 0; i < tabs->count(); ++i)
            if (tabs->widget(i)->isAncestorOf(table)) tabName = tabs->tabText(i);
          step = 1;
          input->click();
        } else {
          secondSummary = summary->text();
          for (int i = 0; i < table->rowCount(); ++i)
            if (table->item(i, 0)->text() == QStringLiteral("基礎伏図")) foundationState = table->item(i, 1)->text();
          step = 3;
          dialog->reject();
        }
      } else if (step == 1 && dialog->objectName() == QStringLiteral("projectOutlineDialog")) {
        auto* architect = dialog->findChild<QComboBox*>(QStringLiteral("projectOutline_architect_designed"));
        if (!architect) return dialog->reject();
        architectFocused = architect->isVisible();
        architect->setCurrentIndex(architect->findData(QStringLiteral("yes")));
        step = 2;
        dialog->accept();
      }
    });
    timer.start();
    w.findChild<QAction*>(QStringLiteral("permitSubmissionAction"))->trigger();
    timer.stop();
    QCOMPARE(step, 3);
    QCOMPARE(tabName, QStringLiteral("添付を要しない図書（新3号）"));
    QVERIFY2(firstSummary.startsWith(QStringLiteral("【要確認】")), qPrintable(firstSummary));
    QVERIFY2(firstSummary.contains(QStringLiteral("階数 1")) && firstSummary.contains(QStringLiteral("㎡（モデルの床面積）")),
             qPrintable(firstSummary));
    QVERIFY(architectFocused);
    QCOMPARE(QString::fromStdString(doc::projectOutline(m.document()).at("architect_designed")), QStringLiteral("yes"));
    QVERIFY2(secondSummary.startsWith(QStringLiteral("【適用】")), qPrintable(secondSummary));
    QVERIFY2(secondSummary.contains(QStringLiteral("令第10条第3号")), qPrintable(secondSummary));
    QCOMPARE(foundationState, QStringLiteral("添付不要"));
  }
};

QTEST_MAIN(Smallfix7Gui)
#include "test_smallfix7_gui.moc"
