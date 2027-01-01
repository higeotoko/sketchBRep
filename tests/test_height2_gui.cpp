// docs/lanes/height2.md: stage 10's rows open the two screens: 前面道路の区域（令132条） (the picture, the zones' list in
// their colours, a road's level given at once, the 3D view of the zones) and 日影規制（法56条の2） (the result in large
// words, the 容積率 given at once turning 要確認 into 対象).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/RoadZones.h"
#include "sbr/doc/ShadowRegulation.h"
using namespace sbr;
using json = nlohmann::json;
class Height2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void zonesAndShadowFromStageTen() {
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
    const std::string site = ok("create_polygon", {{"points", {{-3000, -3500, 0}, {15000, -3500, 0}, {15000, 10500, 0}, {-3000, 10500, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {-3000, -3500, 0}}, {"end", {15000, -3500, 0}}, {"width_m", 6.0}, {"source", "架空"}});
    ok("set_site_road", {{"start", {15000, -3500, 0}}, {"end", {15000, 10500, 0}}, {"width_m", 4.5}, {"source", "架空"}, {"another", true}});
    ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 7500}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}}}});

    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    const auto rowOf = [&](const QString& name) -> QTreeWidgetItem* {
      for (int i = 0; i < checks->topLevelItemCount(); ++i)
        if (checks->topLevelItem(i)->text(0) == name) return checks->topLevelItem(i);
      return nullptr;
    };
    const QString zonesRow = QString::fromStdString(doc::kRoadZonesCheckItem);
    phases->setCurrentRow(9);
    QTRY_VERIFY(rowOf(zonesRow));
    QCOMPARE(rowOf(zonesRow)->text(1), QStringLiteral("未評価"));  // no walls or roofs to compare yet
    checks->setCurrentItem(rowOf(zonesRow));
    QCOMPARE(edit->text(), QStringLiteral("区域を見る"));

    // 1. The zones' screen: the list in the zones' order, road 2's level given at once (one undo step).
    QString legendText, state;
    bool mapShown = false;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* legend = dialog->findChild<QLabel*>(QStringLiteral("roadZonesLegend"));
      auto* level = dialog->findChild<QLineEdit*>(QStringLiteral("roadZonesLevel_2"));
      mapShown = dialog->findChild<QWidget*>(QStringLiteral("roadZoneMap")) != nullptr;
      if (!legend || !level) return dialog->reject();
      legendText = legend->text();
      level->setText(QStringLiteral("0"));
      emit level->editingFinished();
      QTimer::singleShot(50, [&, dialog] {
        if (auto* s = dialog->findChild<QLabel*>(QStringLiteral("roadZonesState"))) state = s->text();
        auto* show = dialog->findChild<QPushButton*>(QStringLiteral("roadZonesShow3d"));
        if (show && show->isEnabled()) show->click();
        else dialog->reject();
      });
    });
    edit->click();
    QVERIFY(mapShown);
    QVERIFY2(legendText.contains(QStringLiteral("区域A（令132条1項）")) && legendText.contains(QStringLiteral("区域B（令132条3項）")),
             qPrintable(legendText));
    QVERIFY2(state.contains(QStringLiteral("参考値内")) || state.contains(QStringLiteral("未評価")), qPrintable(state));
    const auto saved = doc::savedHeightStudy(m.document());
    QVERIFY(saved && saved->roads.size() == 1 && saved->roads[0].roadZMm && *saved->roads[0].roadZMm == 0.0);
    auto* viewport = w.findChild<app::Viewport*>();
    QVERIFY(viewport && viewport->combinedHeightVisible());
    QVERIFY(m.undo());
    QVERIFY(doc::savedHeightStudy(m.document())->roads.empty());

    // 2. 日影規制: no zone and no building → its button goes to the conditions; with 横浜市・第一種低層 and 7.5 m eaves,
    // the screen says 要確認 until the 容積率 is given, then 対象.
    const QString shadowRow = QString::fromStdString(doc::kShadowCheckItem);
    phases->setCurrentRow(0);
    phases->setCurrentRow(9);
    QTRY_VERIFY(rowOf(shadowRow));
    checks->setCurrentItem(rowOf(shadowRow));
    QCOMPARE(edit->text(), QStringLiteral("高さ制限の条件を編集"));
    QVERIFY(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));
    QVERIFY(m.setSiteHeightConditions("low_1", "none", "架空の計画図"));
    QVERIFY(m.setLevels({{"", "GL", 0}, {"", "1FL", 500}, {"", "2FL", 3400}}));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 7500}});
    phases->setCurrentRow(0);
    phases->setCurrentRow(9);
    QTRY_VERIFY(rowOf(shadowRow));
    QCOMPARE(rowOf(shadowRow)->text(1), QStringLiteral("要確認"));
    checks->setCurrentItem(rowOf(shadowRow));
    QCOMPARE(edit->text(), QStringLiteral("日影規制の条件を開く"));
    QString before, after;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* result = dialog->findChild<QLabel*>(QStringLiteral("shadowResult"));
      auto* ratio = dialog->findChild<QSpinBox*>(QStringLiteral("shadowFar"));
      if (!result || !ratio) return dialog->reject();
      before = result->text();
      ratio->setValue(100);
      emit ratio->editingFinished();
      QTimer::singleShot(50, [&, dialog, result] {
        after = result->text();
        dialog->reject();
      });
    });
    edit->click();
    QVERIFY2(before.contains(QStringLiteral("要確認")), qPrintable(before));
    QVERIFY2(after.contains(QStringLiteral("対象（日影図は未評価）")), qPrintable(after));
    QCOMPARE(doc::shadowConditions(m.document()).farPercent, 100);
    QTRY_VERIFY(rowOf(shadowRow) && rowOf(shadowRow)->text(1) == QStringLiteral("対象（日影図は未評価）"));

    // Lane decided1 (lawsafe1 S11): what 川崎市's own ordinance asks (the side of the 東急東横線) has its place in the window.
    QVERIFY(m.setProjectOutline({{"address", "川崎市中原区架空町1-2-3"}}));
    QVERIFY(m.setSiteHeightConditions("mid_high_1", "kawasaki_2", "架空の計画図"));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 11000}});  // over 10 m
    phases->setCurrentRow(0);
    phases->setCurrentRow(9);
    QTRY_VERIFY(rowOf(shadowRow));
    checks->setCurrentItem(rowOf(shadowRow));
    bool asked = false;
    QString told = edit->text();
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* side = dialog->findChild<QComboBox*>(QStringLiteral("shadowInput_tokyu_toyoko_side"));
      auto* result = dialog->findChild<QLabel*>(QStringLiteral("shadowResult"));
      told = dialog->windowTitle() + QStringLiteral(" / ") + (side ? QStringLiteral("欄あり") : QStringLiteral("欄なし")) + (result ? result->text() : QString());
      if (auto* more = dialog->findChild<QLabel*>(QStringLiteral("shadowDetails"))) told += more->text();
      asked = side && result && told.contains(QStringLiteral("東急東横線"));
      if (!asked) return dialog->reject();
      side->setCurrentIndex(side->findData(QStringLiteral("east")));
      QTimer::singleShot(50, dialog, &QDialog::reject);
    });
    edit->click();
    QVERIFY2(asked, qPrintable(told));
    QCOMPARE(doc::shadowConditions(m.document()).inputs.at("tokyu_toyoko_side"), std::string("east"));
  }
};
QTEST_MAIN(Height2Gui)
#include "test_height2_gui.moc"
