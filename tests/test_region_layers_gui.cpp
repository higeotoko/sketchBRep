// docs/lanes/region-layers.md: the site's region at a glance: stage 1's 地域のデータ row shows the region found from the
// 地名地番 and the layers it is made of; 高さ制限の条件 says which region's districts these are and lists them first; stage
// 10's row has the region's own label (世田谷区の高度地区) with its button.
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
#include <QStandardPaths>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
using namespace sbr;
using json = nlohmann::json;
class RegionLayersGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theSitesRegionIsShownAndChosen() {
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
    QVERIFY(m.setProjectOutline({{"address", "世田谷区架空町1-2-3"}}));

    // 1. Stage 1: 東京都世田谷区（地名地番から）, the layers, each item's layer.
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
    auto* region = rowOf(QStringLiteral("地域のデータ"));
    QVERIFY(region);
    QCOMPARE(region->text(1), QStringLiteral("自動"));
    checks->setCurrentItem(region);
    QCOMPARE(edit->text(), QStringLiteral("地域を選ぶ"));
    QString shown;
    for (auto* label : dock->findChildren<QLabel*>()) shown += label->text() + QStringLiteral("\n");
    QVERIFY2(shown.contains(QStringLiteral("東京都世田谷区（地名地番から）")), qPrintable(shown));
    QVERIFY2(shown.contains(QStringLiteral("国（法令） → 東京都 → 東京消防庁 → 世田谷区")), qPrintable(shown));

    // 2. 高さ制限の条件: the region named, its districts first; saved with 世田谷区の第2種.
    QString note, first;
    sbr::test::whenWindow(100, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("siteHeightRegion"))) note = label->text();
      auto* district = dialog->findChild<QComboBox*>(QStringLiteral("siteHeightDistrict"));
      auto* zone = dialog->findChild<QComboBox*>(QStringLiteral("siteHeightZone"));
      auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("siteHeightSource"));
      if (!district || !zone || !source) return dialog->reject();
      first = district->itemData(1).toString();
      zone->setCurrentIndex(zone->findData(QStringLiteral("mid_high_1")));
      district->setCurrentIndex(district->findData(QStringLiteral("setagaya_2")));
      source->setText(QStringLiteral("架空の計画図"));
      dialog->accept();
    });
    w.findChild<QAction*>(QStringLiteral("siteHeightConditionsAction"))->trigger();
    QVERIFY2(note.contains(QStringLiteral("東京都世田谷区")), qPrintable(note));
    QCOMPARE(first, QStringLiteral("setagaya_1"));

    // 3. Stage 10: 世田谷区の高度地区 (its label), the bent slant; without true north its button asks for it.
    QVERIFY(m.setSiteHeightConditions("mid_high_1", "setagaya_2", "架空の計画図"));
    phases->setCurrentRow(9);
    QTRY_VERIFY(rowOf(QStringLiteral("世田谷区の高度地区")));
    checks->setCurrentItem(rowOf(QStringLiteral("世田谷区の高度地区")));
    QCOMPARE(edit->text(), QStringLiteral("真北を登録"));
    shown.clear();
    for (auto* label : dock->findChildren<QLabel*>()) shown += label->text() + QStringLiteral("\n");
    QVERIFY2(shown.contains(QStringLiteral("8 m まで ×1.25＋5 m")), qPrintable(shown));
    QVERIFY(m.setSiteNorth({0, "架空の測量図", "2026-12-03"}));
    phases->setCurrentRow(0);
    phases->setCurrentRow(9);
    QTRY_VERIFY(rowOf(QStringLiteral("世田谷区の高度地区")));
    checks->setCurrentItem(rowOf(QStringLiteral("世田谷区の高度地区")));
    QCOMPARE(edit->text(), QStringLiteral("高度地区の制限面を表示"));

    // 4. Chosen by hand (横浜市): the row says 選択済み and the dialog lists 横浜市's districts first.
    QVERIFY(m.setProjectOutline({{"region", "jp-14100"}}));
    phases->setCurrentRow(0);
    QTRY_VERIFY(rowOf(QStringLiteral("地域のデータ")) && rowOf(QStringLiteral("地域のデータ"))->text(1) == QStringLiteral("選択済み"));
    sbr::test::whenWindow(100, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* district = dialog->findChild<QComboBox*>(QStringLiteral("siteHeightDistrict"))) first = district->itemData(1).toString();
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("siteHeightConditionsAction"))->trigger();
    QCOMPARE(first, QStringLiteral("yokohama_1"));
  }
};
QTEST_MAIN(RegionLayersGui)
#include "test_region_layers_gui.moc"
