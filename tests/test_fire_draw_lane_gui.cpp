// docs/lanes/firedraw.md (A8-6): the permit workflow's row 外壁の層と防火の仕様 (要確認) selects the outer wall whose
// layers differ from the chosen fire construction, so its type (the layers) is at hand.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDockWidget>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
using namespace sbr;
using json = nlohmann::json;
class FireDrawLaneGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void layerRowSelectsTheWall() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    QVERIFY(m.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"fire_zone", "quasi_fire"}, {"structure", "木造"}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    // One outer wall of 窯業系サイディング and one of 金属サイディング; 窯業系サイディング 15 以上 chosen.
    const std::string siding = ok("create_wall", {{"points", {{0, 0}, {6000, 0}}}, {"type", "exterior_siding"},
                                                  {"outside", "right"}, {"height", 2800}})["ids"][0];
    const std::string metal = ok("create_wall", {{"points", {{0, 4000}, {6000, 4000}}}, {"type", "exterior_metal"},
                                                 {"outside", "left"}, {"height", 2800}})["ids"][0];
    ok("set_fire_envelope", {{"wall", "w_ho_siding"}, {"source", "仕様書"}});
    const auto check = doc::fireLayerCheck(m.document());
    QCOMPARE(QString::fromStdString(check.state), QStringLiteral("要確認"));

    auto* open = w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
    QVERIFY(open);
    open->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(9);
    QTreeWidgetItem* layerRow = nullptr;
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == QStringLiteral("外壁の層と防火の仕様")) layerRow = checks->topLevelItem(i);
    QVERIFY(layerRow);
    QCOMPARE(layerRow->text(1), QStringLiteral("要確認"));
    checks->setCurrentItem(layerRow);
    QVERIFY(edit->isEnabled());
    edit->click();
    QTRY_COMPARE(w.selection(), std::vector<doc::ObjectId>{metal});
    (void)siding;
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME", QByteArray("sketchbrep-ai-test-firedraw-") +
                                    QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(FireDrawLaneGui)
#include "test_fire_draw_lane_gui.moc"
