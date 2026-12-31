// docs/lanes/kanto1.md: a site in 川崎市 at a glance: the 地名地番 「川崎市…」 picks the region, stage 1 shows 国 → 神奈川県 →
// 川崎市; 高さ制限の条件 names 川崎市 and lists its districts first; stage 10 has 川崎市の高度地区; the project outline offers
// 神奈川県川崎市 among the regions.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QLabel>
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
class Kanto1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void kawasakiAtAGlance() {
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
    QVERIFY(m.setProjectOutline({{"address", "川崎市中原区架空町1-2-3"}}));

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
    const auto shown = [&] {
      QString all;
      for (auto* label : dock->findChildren<QLabel*>()) all += label->text() + QStringLiteral("\n");
      return all;
    };

    // 1. Stage 1: the region from the address, its layers; the flag lot row 対象外 (no rule in the city's ordinance).
    auto* region = rowOf(QStringLiteral("地域のデータ"));
    QVERIFY(region);
    checks->setCurrentItem(region);
    QVERIFY2(shown().contains(QStringLiteral("神奈川県川崎市（地名地番から）")), qPrintable(shown()));
    QVERIFY2(shown().contains(QStringLiteral("国（法令） → 神奈川県 → 川崎市")), qPrintable(shown()));
    auto* flag = rowOf(QString::fromUtf8(doc::kFlagLotItem));
    QVERIFY(flag);
    QCOMPARE(flag->text(1), QStringLiteral("対象外"));
    auto* cliff = rowOf(QString::fromUtf8(doc::kCliffItem));
    QVERIFY(cliff);
    checks->setCurrentItem(cliff);
    QCOMPARE(edit->text(), QStringLiteral("敷地の条件を入れる"));
    QVERIFY2(shown().contains(QStringLiteral("川崎市建築基準条例 第5条")), qPrintable(shown()));

    // 2. 高さ制限の条件: 川崎市 named, its districts first.
    QString note, first;
    sbr::test::whenWindow(100, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("siteHeightRegion"))) note = label->text();
      if (auto* district = dialog->findChild<QComboBox*>(QStringLiteral("siteHeightDistrict"))) first = district->itemData(1).toString();
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("siteHeightConditionsAction"))->trigger();
    QVERIFY2(note.contains(QStringLiteral("神奈川県川崎市")), qPrintable(note));
    QCOMPARE(first, QStringLiteral("kawasaki_1"));

    // 3. Stage 10: 川崎市の高度地区 with its slant.
    QVERIFY(m.setSiteHeightConditions("low_1", "kawasaki_1", "架空の計画図"));
    phases->setCurrentRow(9);
    QTRY_VERIFY(rowOf(QStringLiteral("川崎市の高度地区")));
    checks->setCurrentItem(rowOf(QStringLiteral("川崎市の高度地区")));
    QVERIFY2(shown().contains(QStringLiteral("立上り 5.0 m・勾配 0.6")), qPrintable(shown()));

    // 4. The project outline's 地域のデータ offers 神奈川県川崎市.
    bool offered = false;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      for (auto* box : dialog->findChildren<QComboBox*>())
        if (box->findData(QStringLiteral("jp-14130")) >= 0 || box->findText(QStringLiteral("神奈川県川崎市")) >= 0) offered = true;
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("projectOutlineAction"))->trigger();
    QVERIFY(offered);
  }
};
QTEST_MAIN(Kanto1Gui)
#include "test_kanto1_gui.moc"
