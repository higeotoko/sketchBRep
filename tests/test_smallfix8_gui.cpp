// Lane smallfix8 (docs/lanes/smallfix8.md), on the screen: an opening's 「建具なし」 in the properties (stage 3 stops asking
// about it); the submission review comes back on the tab it was on (「添付を要しない図書」), not on the forms' tab.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <nlohmann/json.hpp>

#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using json = nlohmann::json;

class Smallfix8Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void anOpeningMarkedWithoutAFitting() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    QVERIFY(m.setLevels({{"", "1FL", 0}}));
    const json r = json::parse(api.execute(json{{"command", "create_wall"},
                                                {"args", {{"points", {{0, 0}, {5460, 0}}}, {"thickness", 105}, {"height", 2400}}}}.dump()));
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    const std::string wall = r.at("result").at("ids").at(0);
    const json placed = json::parse(api.execute(json{{"command", "place_openings"},
                                                     {"args", {{"host", wall}, {"at", {2000, 0, 0}}, {"face_normal", {0, -1, 0}},
                                                               {"width", 900}, {"height", 2000}, {"sill", 0}}}}.dump()));
    QVERIFY2(placed.value("ok", false), placed.dump().c_str());
    const auto state = [&] {
      for (const auto& c : doc::permitPlanChecks(m.document()))
        if (c.item == "開口") return c.state;
      return std::string();
    };
    QCOMPARE(QString::fromStdString(state()), QStringLiteral("要確認"));

    w.setSelection({wall});
    QApplication::processEvents();
    auto* bare = w.findChild<QCheckBox*>(QStringLiteral("openingNoFitting1"));
    QVERIFY(bare);
    QVERIFY(!bare->isChecked());
    bare->click();
    QTRY_VERIFY(m.document().find(wall)->attributes.count("opening_no_fitting"));
    QCOMPARE(QString::fromStdString(state()), QStringLiteral("入力済み"));
    QVERIFY2(w.statusText().contains(QStringLiteral("建具なし")), qPrintable(w.statusText()));
    // shown checked again; with a fitting chosen there is no such box
    w.setSelection({});
    QApplication::processEvents();
    w.setSelection({wall});
    QApplication::processEvents();
    bare = w.findChild<QCheckBox*>(QStringLiteral("openingNoFitting1"));
    QVERIFY(bare && bare->isChecked());
    QVERIFY(m.setOpeningFittings(wall, {1}, R"({"type":"swing_single"})"));
    w.setSelection({});
    QApplication::processEvents();
    w.setSelection({wall});
    QApplication::processEvents();
    QVERIFY(!w.findChild<QCheckBox*>(QStringLiteral("openingNoFitting1")));
    QVERIFY(m.undo());  // the fitting
    QVERIFY(m.undo());  // the mark
    QCOMPARE(QString::fromStdString(state()), QStringLiteral("要確認"));
  }

  void theReviewComesBackOnItsTab() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}}));
    QVERIFY(m.setProjectOutline({{"building_class", "3"}, {"main_use", "一戸建ての住宅"}, {"fire_zone", "none"}}));
    int step = 0;
    QString exemptTab, cameBackOn;
    QTimer timer;
    timer.setInterval(100);
    connect(&timer, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || qobject_cast<QProgressDialog*>(dialog)) return;  // the wait before a window is not the window
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("permitSubmissionTabs"));
      if (step == 0 && tabs) {
        auto* input = dialog->findChild<QPushButton*>(QStringLiteral("permitExemptionInput"));
        if (!input) return dialog->reject();
        for (int i = 0; i < tabs->count(); ++i)
          if (tabs->widget(i)->isAncestorOf(input)) tabs->setCurrentIndex(i), exemptTab = tabs->tabText(i);
        step = 1;
        input->click();
      } else if (step == 1 && dialog->objectName() == QStringLiteral("projectOutlineDialog")) {
        step = 2;
        dialog->reject();
      } else if (step == 2 && tabs) {
        cameBackOn = tabs->tabText(tabs->currentIndex());
        step = 3;
        dialog->reject();
      }
    });
    timer.start();
    w.findChild<QAction*>(QStringLiteral("permitSubmissionAction"))->trigger();
    timer.stop();
    QCOMPARE(step, 3);
    QCOMPARE(exemptTab, QStringLiteral("添付を要しない図書（新3号）"));
    QCOMPARE(cameBackOn, exemptTab);
  }
};

QTEST_MAIN(Smallfix8Gui)
#include "test_smallfix8_gui.moc"
