// A4-4 (docs/lanes/basement.md): stage 3's basement row opens 地階の判定; there the dwelling's room in the basement
// is marked 地階の住宅等 and the storey's word on it changed, one undo step each, and the numbers follow.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDockWidget>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTreeWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Basement.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
// Runs `step` on the modal dialog named `name` once it is up.
void whenDialog(const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
}  // namespace

class BasementGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void stageRowOpensTheBasementInputs() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "B1FL", -2500}, {"", "GL", 0}, {"", "1FL", 500}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 3000}, {"base", -2500}});
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 3000}, {"base", 500}});
    const std::string below = ok("create_room", {{"at", {4000, 3000}}, {"base", -2500}, {"name", "地下室"}})["id"];
    ok("create_room", {{"at", {3000, 3000}}, {"base", 500}, {"name", "居間"}});
    ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});

    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* details = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && details && edit);
    phases->setCurrentRow(2);  // stage 3 (平面)
    QTreeWidgetItem* row = nullptr;
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == QString::fromUtf8(doc::kBasementCheckItem)) row = checks->topLevelItem(i);
    QVERIFY(row);
    QCOMPARE(row->text(1), QStringLiteral("要確認"));
    checks->setCurrentItem(row);
    QVERIFY2(details->text().contains(QStringLiteral("地盤面（GL Z 0）から床まで 2500")), qPrintable(details->text()));
    QVERIFY(edit->isVisible());
    QCOMPARE(edit->text(), QStringLiteral("地階の判定を開く"));

    const auto steps = m.history().undoCount();
    bool seen = false;
    whenDialog(QStringLiteral("basementDialog"), [&](QDialog* dialog) {
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("basementTable"));
      auto* mark = dialog->findChild<QPushButton*>(QStringLiteral("basementMarkRooms"));
      auto* use = dialog->findChild<QLabel*>(QStringLiteral("basementMainUse"));
      QVERIFY(table && mark && use);
      QVERIFY(use->text().contains(QStringLiteral("一戸建ての住宅")));
      QVERIFY(use->text().contains(QStringLiteral("28.00")));
      QCOMPARE(table->rowCount(), 2);
      QCOMPARE(table->item(0, 0)->text(), QStringLiteral("B1FL"));
      QCOMPARE(table->item(0, 3)->text(), QStringLiteral("2500"));
      QCOMPARE(table->item(0, 4)->text(), QStringLiteral("+500"));
      QCOMPARE(table->item(0, 5)->text(), QStringLiteral("地階"));
      // The room marked: one undo step; the button then has nothing to do.
      QVERIFY(mark->isEnabled());
      mark->click();
      QTRY_COMPARE(m.history().undoCount(), steps + 1);
      QTRY_VERIFY(!dialog->findChild<QPushButton*>(QStringLiteral("basementMarkRooms"))->isEnabled());
      // B1FL said not to be a basement: one more step, the table follows.
      auto* word = dialog->findChild<QComboBox*>(QStringLiteral("basementWord_B1FL"));
      QVERIFY(word);
      word->setCurrentIndex(word->findData(QStringLiteral("no")));
      QTRY_COMPARE(m.history().undoCount(), steps + 2);
      QTRY_COMPARE(dialog->findChild<QTableWidget*>(QStringLiteral("basementTable"))->item(0, 5)->text(), QStringLiteral("地階でない"));
      seen = true;
      dialog->reject();
    });
    edit->click();
    QTRY_VERIFY(seen);
    QCOMPARE(QString::fromStdString(m.levels().front().basement), QStringLiteral("no"));
    // The room stays marked; not a basement now, it is not left out.
    QCOMPARE(QString::fromStdString(doc::roomFinishOf(*m.document().find(below)).ratioPart), QStringLiteral("basement_dwelling"));
    const json areas = ok("area_table", json::object());
    QVERIFY(areas["ratio_parts"].empty());
    QVERIFY(std::abs(areas["ratio_floor_area"].get<double>() - 84.0) < 1e-6);
    // One undo takes the word back: 84 - 28.
    m.undo();
    QCOMPARE(QString::fromStdString(m.levels().front().basement), QString());
    QVERIFY(std::abs(ok("area_table", json::object())["ratio_floor_area"].get<double>() - 56.0) < 1e-6);
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-basement-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(BasementGui)
#include "test_basement_gui.moc"
