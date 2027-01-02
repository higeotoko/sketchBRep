// docs/lanes/rules-fire.md: 構造・材料の入力 › 防火の仕様 offers 告示251号 第五号 for a room with fire (A7-1), and stage 3's
// 住宅用防災機器 row selects the places still short of an alarm with the device tool in hand (A2-4).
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
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
using namespace sbr;
using json = nlohmann::json;
class RulesFireGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void notice251AndTheAlarmsRow() {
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
    const std::string ldk = ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}})["id"];
    ok("create_room", {{"at", {3000, 3000}}, {"base", 3000}, {"name", "寝室"}});
    ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}});
    QVERIFY(m.placeDevice("cooking_appliance", gp_Pnt(2000, 1000, 850), std::nullopt, "ガスこんろ"));
    QVERIFY(m.placeDevice("smoke_detector", gp_Pnt(3000, 3000, 5700), std::nullopt, ""));
    QVERIFY(m.placeDevice("smoke_detector", gp_Pnt(7000, 4600, 5700), std::nullopt, ""));

    // 1. 防火の仕様: 告示251号 第五号 with its papers. One undo step.
    bool seen = false;
    sbr::test::whenWindow(100, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("fireSource"));
      auto* kitchens = dialog->findChild<QTableWidget*>(QStringLiteral("fireKitchensTable"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!source || !kitchens || !buttons || kitchens->rowCount() != 1) { dialog->reject(); return; }
      auto* method = qobject_cast<QComboBox*>(kitchens->cellWidget(0, 1));
      if (!method || method->findData(QStringLiteral("notice251_5")) < 0) { dialog->reject(); return; }
      method->setCurrentIndex(method->findData(QStringLiteral("notice251_5")));
      source->setText(QStringLiteral("スプリンクラー設備 設計図"));
      seen = true;
      buttons->button(QDialogButtonBox::Ok)->click();
      if (dialog->isVisible()) { seen = false; dialog->reject(); }
    });
    const auto before = m.history().undoCount();
    w.showStructureInputsDialog(5);
    QVERIFY(seen);
    QCOMPARE(m.history().undoCount(), before + 1);
    QCOMPARE(doc::fireEnvelopeOf(m.document()).kitchens.at(ldk).method, std::string("notice251_5"));
    QCOMPARE(QString::fromStdString(doc::interiorFireCheck(m.document()).state), QStringLiteral("要確認"));

    // 2. Stage 3's 住宅用防災機器 row: 横浜市 wants the kitchen too; the button selects the LDK with the device tool.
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
    QVERIFY2(edit->text().contains(QStringLiteral("足りない所")), qPrintable(edit->text()));
    edit->click();
    QTRY_VERIFY(w.selection() == std::vector<doc::ObjectId>{ldk});
    QVERIFY(w.activeTool());
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-rules-fire-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(RulesFireGui)
#include "test_rules_fire_gui.moc"
