// docs/lanes/regionhiro.md: in 庄原市 (三日市町 = 旧庄原市) stage 1 shows the 省エネ 地域の区分 of the region's data;
// its button opens 省エネの適用ルート・地域 where one click puts in 5 地域; the 垂直積雪量 row asks for the site's height
// above sea level and its button opens 敷地の条例の条件 at it; the cliff part says the heights by side (2 m / 5 m).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/RegionOrdinances.h"
using namespace sbr;
using json = nlohmann::json;
class RegionHiroGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void shobaraZoneSnowAndCliff() {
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
    QVERIFY(m.setProjectOutline({{"address", "広島県庄原市三日市町496番地1"}}));

    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(0);
    const auto rowOf = [&](const QString& name) -> QTreeWidgetItem* {
      for (int i = 0; i < checks->topLevelItemCount(); ++i)
        if (checks->topLevelItem(i)->text(0) == name) return checks->topLevelItem(i);
      return nullptr;
    };
    const auto refresh = [&] {
      phases->setCurrentRow(1);
      phases->setCurrentRow(0);
    };

    // 省エネの地域区分: asked; one click in its window puts in the region's 5 地域.
    const QString zoneItem = QString::fromUtf8(doc::kEnergyZoneItem);
    QVERIFY(rowOf(zoneItem));
    QCOMPARE(rowOf(zoneItem)->text(1), QStringLiteral("未入力"));
    checks->setCurrentItem(rowOf(zoneItem));
    QCOMPARE(edit->text(), QStringLiteral("地域の区分を入れる"));
    int put = -1;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* fromData = dialog->findChild<QPushButton*>(QStringLiteral("energyRegionFromData"));
      auto* region = dialog->findChild<QSpinBox*>(QStringLiteral("energyRegion"));
      if (fromData && region) {
        fromData->click();
        put = region->value();
      }
      dialog->accept();
    });
    edit->click();
    QCOMPARE(put, 5);
    refresh();
    QTRY_COMPARE(rowOf(zoneItem)->text(1), QStringLiteral("参考値内"));

    // 垂直積雪量: the height above sea level asked for at its box.
    const QString snowItem = QString::fromUtf8(doc::kSnowItem);
    QVERIFY(rowOf(snowItem));
    QCOMPARE(rowOf(snowItem)->text(1), QStringLiteral("入力不足"));
    checks->setCurrentItem(rowOf(snowItem));
    QCOMPARE(edit->text(), QStringLiteral("敷地の標高を入れる"));
    bool focused = false;
    QString cliffRule, belowTheSea;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* elevation = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteOrdinanceElevation"));
      if (elevation) {
        focused = QTest::qWaitFor([&] { return elevation->hasFocus(); }, 5000);  // waited for, not timed (guisplit1)
        elevation->setValue(-0.5);  // lane mcpgap1: below the sea is a height
        belowTheSea = elevation->text();
        elevation->setValue(330);
      }
      if (auto* rule = dialog->findChild<QLabel*>(QStringLiteral("siteOrdinanceCliffRule"))) cliffRule = rule->text();
      dialog->reject();
    });
    edit->click();
    QVERIFY(focused);
    QCOMPARE(belowTheSea, QStringLiteral("-0.5 m"));
    QVERIFY2(cliffRule.contains(QStringLiteral("5 m 以上の")), qPrintable(cliffRule));
    refresh();
    QTRY_COMPARE(rowOf(snowItem)->text(1), QStringLiteral("値あり"));
  }
};
QTEST_MAIN(RegionHiroGui)
#include "test_regionhiro_gui.moc"
