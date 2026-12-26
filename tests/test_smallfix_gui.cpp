// docs/lanes/smallfix.md: A2-4: stage 3's 住宅用防災機器 row selects the detector whose place is to be looked at, and the
// properties offer its 付け方 (天井付け・壁付け), one undo step. A2-6: 換気能力の計算 shows why there is no operating point
// when the curves do not meet within the P-Q points.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTreeWidget>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/VentilationCalc.h"
using namespace sbr;
using json = nlohmann::json;
class SmallFixGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void alarmsRowSelectsTheDetectorAndItsMountIsGiven() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    QVERIFY(m.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"region", "jp-14100"}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    for (double base : {0.0, 3000.0})
      ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800},
                         {"base", base}});
    ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}});
    ok("create_room", {{"at", {3000, 3000}}, {"base", 3000}, {"name", "寝室"}});
    ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}});
    QVERIFY(m.placeDevice("cooking_appliance", gp_Pnt(2000, 1000, 850), std::nullopt, "ガスこんろ"));
    QVERIFY(m.placeDevice("heat_detector", gp_Pnt(4000, 3000, 2700), std::nullopt, ""));
    QVERIFY(m.placeDevice("smoke_detector", gp_Pnt(7000, 4600, 5700), std::nullopt, ""));
    const auto byWall = m.placeDevice("smoke_detector", gp_Pnt(400, 3000, 5700), std::nullopt, "");  // 0.3 m from the wall
    QVERIFY(byWall);

    // Stage 3: every place has its alarm; the one by the wall is to be looked at: the row's button selects it.
    auto* open = w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
    QVERIFY(open);
    open->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(2);
    QTreeWidgetItem* alarms = nullptr;
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == QStringLiteral("住宅用防災機器")) alarms = checks->topLevelItem(i);
    QVERIFY(alarms);
    QCOMPARE(alarms->text(1), QStringLiteral("要確認"));
    checks->setCurrentItem(alarms);
    QVERIFY2(edit->isEnabled(), qPrintable(edit->text()));
    QVERIFY2(edit->text().contains(QStringLiteral("位置を見る感知器を選ぶ")), qPrintable(edit->text()));
    edit->click();
    QTRY_VERIFY(w.selection() == std::vector<doc::ObjectId>{*byWall});

    // Its properties: 付け方, 未入力 now; 壁付け chosen → kept on the detector, one undo step.
    QComboBox* mount = nullptr;
    QTRY_VERIFY((mount = w.findChild<QComboBox*>(QStringLiteral("deviceMount"))) != nullptr);
    QCOMPARE(mount->currentData().toString(), QString());
    const int wall = mount->findData(QStringLiteral("wall"));
    QVERIFY(wall > 0);
    const auto steps = m.history().undoCount();
    mount->setCurrentIndex(wall);
    emit mount->activated(wall);
    const auto mountOf = [&] {
      for (const auto& d : doc::Modeler::devicesIn(m.document()))
        if (d.id == *byWall) return d.mount;
      return std::string("?");
    };
    QTRY_COMPARE(mountOf(), std::string("wall"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QTRY_VERIFY((mount = w.findChild<QComboBox*>(QStringLiteral("deviceMount"))) != nullptr &&
                mount->currentData().toString() == QStringLiteral("wall"));
    m.undo();
    QCOMPARE(mountOf(), std::string());
  }

  // Lane drawpolish1: a supply vent's 外の口の雨水・虫よけ typed in the properties is kept on it, one undo step.
  void whatKeepsRainOutOfAVentIsTypedInItsProperties() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const auto vent = m.placeDevice("supply_vent", gp_Pnt(400, 3000, 2100), gp_Dir(1, 0, 0), "100φ");
    QVERIFY(vent);
    w.setSelection({*vent});
    QLineEdit* guard = nullptr;
    QTRY_VERIFY((guard = w.findChild<QLineEdit*>(QStringLiteral("deviceOutsideGuard"))) != nullptr);
    QCOMPARE(guard->text(), QString());
    const auto steps = m.history().undoCount();
    guard->setText(QStringLiteral("深形フード・防虫網"));
    emit guard->editingFinished();
    const auto given = [&] {
      const doc::Object* o = m.document().find(*vent);
      const auto it = o->attributes.find("device_outside_guard");
      return it == o->attributes.end() ? std::string() : it->second;
    };
    QTRY_COMPARE(given(), std::string("深形フード・防虫網"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    m.undo();
    QCOMPARE(given(), std::string());
  }

  void ventilationDialogTellsWhyThereIsNoOperatingPoint() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, 0}, {4000, 0}, {4000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    const std::string room = ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}})["id"];
    ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
    ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
    ok("set_room_ventilation", {{"id", room}, {"fan_unit", "24時間換気"}, {"method", "type3"}, {"capacity", "calculated"}});
    w.setSelection({room});
    QApplication::processEvents();
    auto* open = w.findChild<QPushButton*>(QStringLiteral("roomVentCalc"));
    QVERIFY(open);
    QString shown;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("ventilationCalcDialog")) return;
      poll.stop();
      auto* fans = dialog->findChild<QTableWidget*>(QStringLiteral("ventCalcFans"));
      auto* losses = dialog->findChild<QTableWidget*>(QStringLiteral("ventCalcLosses"));
      auto* addFan = dialog->findChild<QPushButton*>(QStringLiteral("ventCalcAddFan"));
      auto* addLoss = dialog->findChild<QPushButton*>(QStringLiteral("ventCalcAddLoss"));
      auto* result = dialog->findChild<QPlainTextEdit*>(QStringLiteral("ventCalcResult"));
      if (!fans || !losses || !addFan || !addLoss || !result || losses->columnCount() != 7) {
        dialog->reject();
        return;
      }
      addFan->click();
      fans->item(0, 2)->setText(QStringLiteral("60"));
      fans->item(0, 4)->setText(QStringLiteral("0:150 60:110"));  // the fan's line ends at 60 m³/h, above the way's
      fans->item(0, 5)->setText(QStringLiteral("換気扇 型番 A の資料"));
      fans->setCurrentCell(0, 0);
      addLoss->click();  // straight: 6 m × 2 Pa, n 2
      losses->item(0, 3)->setText(QStringLiteral("6"));
      losses->item(0, 4)->setText(QStringLiteral("2"));
      losses->item(0, 6)->setText(QStringLiteral("2"));
      shown = result->toPlainText();
      dialog->reject();
    });
    poll.start();
    open->click();
    QTRY_VERIFY(!shown.isEmpty());
    QVERIFY2(shown.contains(QStringLiteral("運転点（参考）：未評価")), qPrintable(shown));
    QVERIFY2(shown.contains(QStringLiteral("点の外")), qPrintable(shown));
    QVERIFY2(shown.contains(QStringLiteral("足りる")), qPrintable(shown));
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-smallfix-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(SmallFixGui)
#include "test_smallfix_gui.moc"
