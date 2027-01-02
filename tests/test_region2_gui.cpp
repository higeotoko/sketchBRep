// docs/lanes/region2.md: stage 1's rows of the region's rules on the site (路地状敷地の幅員・がけと擁壁・角敷地の隅切り・
// 防火の区域) say what to do in words and their buttons open where it is given: 敷地の条例の条件 at the row's part (the
// change made at once, the row following), the project outline at 地名地番 / 防火地域; the menu opens the same window.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/RegionOrdinances.h"
using namespace sbr;
using json = nlohmann::json;
class Region2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void siteRowsOpenTheirInputs() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {20000, 0, 0}, {20000, 30000, 0}, {0, 30000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {20000, 0, 0}}, {"width_m", 4}, {"source", "架空の道路"}});
    QVERIFY(m.setProjectOutline({{"address", "東京都世田谷区太子堂二丁目1番"}}));

    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(0);
    const auto rowOf = [&](const char* name) -> QTreeWidgetItem* {
      for (int i = 0; i < checks->topLevelItemCount(); ++i)
        if (checks->topLevelItem(i)->text(0) == QString::fromUtf8(name)) return checks->topLevelItem(i);
      return nullptr;
    };
    const auto shown = [&] {
      QString all;
      for (auto* label : dock->findChildren<QLabel*>()) all += label->text() + QStringLiteral("\n");
      return all;
    };

    // 1. The flag lot's row: not given, what to do in words, a button to the site's conditions.
    auto* flag = rowOf(doc::kFlagLotItem);
    QVERIFY(flag);
    QCOMPARE(flag->text(1), QStringLiteral("未入力"));
    checks->setCurrentItem(flag);
    QCOMPARE(edit->text(), QStringLiteral("敷地の条件を入れる"));
    QVERIFY2(shown().contains(QStringLiteral("旗竿地")), qPrintable(shown()));

    // 2. The button opens 敷地の条例の条件 at the flag lot: say yes, 22 m × 2.5 m: the row in the window follows at once.
    QString region, result;
    bool focused = false;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("siteOrdinanceRegion"))) region = label->text();
      auto* is = dialog->findChild<QComboBox*>(QStringLiteral("siteOrdinanceFlagLot"));
      auto* length = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteOrdinanceFlagLength"));
      auto* width = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteOrdinanceFlagWidth"));
      if (!is || !length || !width) return dialog->reject();
      focused = QTest::qWaitFor([&] { return is->hasFocus(); }, 5000);  // waited for, not timed (guisplit1)
      is->setCurrentIndex(is->findData(QStringLiteral("yes")));
      length->setValue(22);
      width->setValue(2.5);
      QApplication::processEvents();
      if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("siteOrdinanceFlagResult"))) result = label->text();
      dialog->reject();
    });
    edit->click();
    QVERIFY2(region.contains(QStringLiteral("東京都世田谷区")), qPrintable(region));
    QVERIFY(focused);
    QVERIFY2(result.contains(QStringLiteral("要確認")) && result.contains(QStringLiteral("要る幅員 3 m")), qPrintable(result));
    // Each change one undo step, kept on the model.
    const auto in = doc::siteOrdinanceInputs(m.document());
    QCOMPARE(QString::fromStdString(in.flagLot), QStringLiteral("yes"));
    QCOMPARE(in.flagLengthMm, 22000.0);
    QCOMPARE(in.flagWidthMm, 2500.0);
    QTRY_COMPARE(rowOf(doc::kFlagLotItem)->text(1), QStringLiteral("要確認"));

    // 3. The cliff's row opens the window at the cliff.
    auto* cliff = rowOf(doc::kCliffItem);
    QVERIFY(cliff);
    checks->setCurrentItem(cliff);
    bool cliffFocused = false;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* box = dialog->findChild<QComboBox*>(QStringLiteral("siteOrdinanceCliff"))) {
        cliffFocused = QTest::qWaitFor([&] { return box->hasFocus(); }, 5000);  // waited for, not timed (guisplit1)
        box->setCurrentIndex(box->findData(QStringLiteral("no")));
      }
      dialog->reject();
    });
    edit->click();
    QVERIFY(cliffFocused);
    QTRY_COMPARE(rowOf(doc::kCliffItem)->text(1), QStringLiteral("対象外"));

    // 3b. Lane tablefix (docs/lanes/tablefix.md 9): where the cliff is, in words, kept and told by the row.
    checks->setCurrentItem(rowOf(doc::kCliffItem));
    QString cliffTold;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* box = dialog->findChild<QComboBox*>(QStringLiteral("siteOrdinanceCliff"));
      auto* place = dialog->findChild<QLineEdit*>(QStringLiteral("siteOrdinanceCliffPlace"));
      if (box && place) {
        box->setCurrentIndex(box->findData(QStringLiteral("yes")));
        QApplication::processEvents();
        place->setText(QStringLiteral("南の隣地との境"));
        emit place->editingFinished();
        QApplication::processEvents();
        if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("siteOrdinanceCliffResult"))) cliffTold = label->text();
      }
      dialog->reject();
    });
    edit->click();
    QCOMPARE(QString::fromStdString(doc::siteOrdinanceInputs(m.document()).cliffPlace), QStringLiteral("南の隣地との境"));
    QVERIFY2(cliffTold.contains(QStringLiteral("がけの位置：南の隣地との境")), qPrintable(cliffTold));

    // 4. 防火の区域: 防火地域 not given → its button opens the project outline (at 防火地域).
    auto* fire = rowOf(doc::kFireAreaItem);
    QVERIFY(fire);
    QCOMPARE(fire->text(1), QStringLiteral("未入力"));
    checks->setCurrentItem(fire);
    QCOMPARE(edit->text(), QStringLiteral("防火地域を入れる"));
    QString outlineTitle;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      outlineTitle = dialog->windowTitle();
      dialog->reject();
    });
    edit->click();
    QCOMPARE(outlineTitle, QStringLiteral("計画概要の項目"));
    QVERIFY(m.setProjectOutline({{"fire_zone", "quasi_fire"}}));
    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    phases->setCurrentRow(1);
    phases->setCurrentRow(0);
    QTRY_COMPARE(rowOf(doc::kFireAreaItem)->text(1), QStringLiteral("要確認"));
    checks->setCurrentItem(rowOf(doc::kFireAreaItem));
    QVERIFY2(shown().contains(QStringLiteral("太子堂二丁目は区域の候補")), qPrintable(shown()));

    // 5. The menu opens the same window.
    QString title;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      title = dialog->windowTitle();
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("siteOrdinanceAction"))->trigger();
    QCOMPARE(title, QStringLiteral("敷地の条例の条件"));
  }
  // docs/lanes/ordinance2.md §7: a town without a file: the prefecture's ordinance, the caution on the row and the window.
  void aTownWithoutAFileShowsThePrefecturesOrdinance() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json made = json::parse(api.execute(json{{"command", "create_polygon"}, {"args", {{"points", {{0, 0, 0}, {20000, 0, 0}, {20000, 30000, 0}, {0, 30000, 0}}}}}}.dump()));
    const std::string site = made["result"]["id"];
    api.execute(json{{"command", "set_site_boundary"}, {"args", {{"outline", site}, {"source", "架空の測量図"}}}}.dump());
    QVERIFY(m.setProjectOutline({{"address", "富山県高岡市架空町1-2"}}));
    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"))->setCurrentRow(0);
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    const auto rowOf = [&](const QString& name) -> QTreeWidgetItem* {
      for (int i = 0; i < checks->topLevelItemCount(); ++i)
        if (checks->topLevelItem(i)->text(0) == name) return checks->topLevelItem(i);
      return nullptr;
    };
    const auto shown = [&] {
      QString all;
      for (auto* label : dock->findChildren<QLabel*>()) all += label->text() + QStringLiteral("\n");
      return all;
    };
    const QString caution = QStringLiteral("高岡市の条例・細則は未確認");
    auto* region = rowOf(QStringLiteral("地域のデータ"));
    QVERIFY(region);
    QCOMPARE(region->text(1), QStringLiteral("都道府県の値だけ（市町村は未確認）"));
    checks->setCurrentItem(region);
    QVERIFY2(shown().contains(caution), qPrintable(shown()));
    auto* cliff = rowOf(QString::fromUtf8(doc::kCliffItem));
    QVERIFY(cliff);
    checks->setCurrentItem(cliff);
    QVERIFY2(shown().contains(caution) && shown().contains(QStringLiteral("富山県建築基準法施行条例")), qPrintable(shown()));
    QString head;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("siteOrdinanceRegion"))) head = label->text();
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("siteOrdinanceAction"))->trigger();
    QVERIFY2(head.contains(QStringLiteral("富山県の条例だけ")) && head.contains(caution), qPrintable(head));
  }
};
QTEST_MAIN(Region2Gui)
#include "test_region2_gui.moc"
