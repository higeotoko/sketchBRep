// docs/lanes/kanto3.md: in 前橋市 stage 1 asks which road-bounded area the site is in (垂直積雪量), the formula area said
// in words; its button opens 敷地の条例の条件 at 「市の中の区域」 with the three areas. In 水戸市 the site rows say in the
// city's words why the prefecture's ordinance is not checked (未確認), and the layers read 国 → 茨城県 → 水戸市.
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
class Kanto3Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void maebashiAreasAndMitoUnknown() {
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
    QVERIFY(m.setProjectOutline({{"address", "前橋市架空町1-2-3"}}));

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
    const QString item = QString::fromUtf8(doc::kSubAreaItem);
    auto* part = rowOf(item);
    QVERIFY(part);
    QCOMPARE(part->text(1), QStringLiteral("未入力"));
    checks->setCurrentItem(part);
    QCOMPARE(edit->text(), QStringLiteral("敷地の条件を入れる"));
    QVERIFY2(shown().contains(QStringLiteral("国道353号線以北の区域：垂直積雪量は告示式による数値")), qPrintable(shown()));
    int choices = 0;
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* box = dialog->findChild<QComboBox*>(QStringLiteral("siteOrdinanceArea"))) {
        choices = box->count();
        box->setCurrentIndex(box->findData(QStringLiteral("other")));
      }
      dialog->reject();
    });
    edit->click();
    QCOMPARE(choices, 4);
    QTRY_COMPARE(rowOf(item)->text(1), QStringLiteral("入力済み"));

    // 水戸市: the layers, and why the prefecture's ordinance is not checked.
    QVERIFY(m.setProjectOutline({{"address", "水戸市架空町1-2-3"}}));
    phases->setCurrentRow(1);
    phases->setCurrentRow(0);
    QTRY_VERIFY(!rowOf(item));
    checks->setCurrentItem(rowOf(QStringLiteral("地域のデータ")));
    QVERIFY2(shown().contains(QStringLiteral("国（法令） → 茨城県 → 水戸市")), qPrintable(shown()));
    auto* flag = rowOf(QString::fromUtf8(doc::kFlagLotItem));
    QVERIFY(flag);
    QCOMPARE(flag->text(1), QStringLiteral("未確認"));
    checks->setCurrentItem(flag);
    QVERIFY2(shown().contains(QStringLiteral("茨城県建築基準条例が水戸市に掛かるか")), qPrintable(shown()));
  }
};
QTEST_MAIN(Kanto3Gui)
#include "test_kanto3_gui.moc"
