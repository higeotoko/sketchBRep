// A2-6 (docs/lanes/vent3.md): 換気能力の計算 on the screen. The room's properties open it ("能力の計算…"); a fan and the
// parts of its way typed in the tables show what they work out; OK keeps it on every room of the unit in one undo step;
// the row 給気・排気能力の計算書 of 申請図の工程 3 opens the same screen for the room.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "PermitWorkflowPanel.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/VentilationCalc.h"
using namespace sbr;
using app::PermitWorkflowPanel;
using json = nlohmann::json;
class VentilationCalcGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void typedInItsScreen() {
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
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    const std::string living = ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}})["id"];
    const std::string other = ok("create_room", {{"at", {6000, 3000}}, {"name", "寝室"}})["id"];
    for (const std::string& id : {living, other}) {
      ok("set_room_daylight", {{"id", id}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
      ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
      ok("set_room_ventilation", {{"id", id}, {"fan_unit", "24時間換気"}});
    }
    ok("set_room_ventilation", {{"id", living}, {"method", "type3"}, {"capacity", "calculated"}});
    w.setSelection({living});
    QApplication::processEvents();
    auto* open = w.findChild<QPushButton*>(QStringLiteral("roomVentCalc"));
    QVERIFY(open);
    const auto steps = m.history().undoCount();
    QString preview;
    // The screen opens a moment after the click (MainWindow queues it): wait for it, then type.
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, &w, [&preview, &poll] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("ventilationCalcDialog")) return;
      poll.stop();
      auto* fans = dialog->findChild<QTableWidget*>(QStringLiteral("ventCalcFans"));
      auto* losses = dialog->findChild<QTableWidget*>(QStringLiteral("ventCalcLosses"));
      auto* addFan = dialog->findChild<QPushButton*>(QStringLiteral("ventCalcAddFan"));
      auto* addLoss = dialog->findChild<QPushButton*>(QStringLiteral("ventCalcAddLoss"));
      auto* result = dialog->findChild<QPlainTextEdit*>(QStringLiteral("ventCalcResult"));
      if (!fans || !losses || !addFan || !addLoss || !result) {
        dialog->reject();
        return;
      }
      addFan->click();
      fans->item(0, 2)->setText(QStringLiteral("60"));
      fans->item(0, 4)->setText(QStringLiteral("0:150 60:110 120:0"));
      fans->item(0, 5)->setText(QStringLiteral("換気扇 型番 A の資料"));
      fans->setCurrentCell(0, 0);
      addLoss->click();  // straight
      losses->item(0, 3)->setText(QStringLiteral("6"));
      losses->item(0, 4)->setText(QStringLiteral("2.5"));
      addLoss->click();
      qobject_cast<QComboBox*>(losses->cellWidget(1, 1))->setCurrentIndex(2);  // terminal
      losses->item(1, 3)->setText(QStringLiteral("1"));
      losses->item(1, 4)->setText(QStringLiteral("20"));
      preview = result->toPlainText();
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      buttons->button(QDialogButtonBox::Ok)->click();
      if (dialog->isVisible()) dialog->reject();  // refused: do not hang (the checks below fail)
    });
    poll.start();
    open->click();
    QTRY_VERIFY(doc::ventilationCalcOf(m.document(), other).has_value());
    QVERIFY2(preview.contains(QStringLiteral("足りる")), qPrintable(preview));
    QVERIFY2(preview.contains(QStringLiteral("全圧力損失 35.0 Pa")), qPrintable(preview));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto calc = doc::ventilationCalcOf(m.document(), living);
    QVERIFY(calc && calc->fans.size() == 1);
    QCOMPARE(calc->fans[0].losses.size(), std::size_t(2));
    QCOMPARE(calc->fans[0].losses[1].kind, std::string("terminal"));
    QVERIFY2(w.statusText().contains(QStringLiteral("換気能力の計算")), qPrintable(w.statusText()));
    // 申請図の工程 3: the row opens the screen for a room of the unit.
    PermitWorkflowPanel::Action action = PermitWorkflowPanel::Action::None;
    QString target;
    PermitWorkflowPanel panel(m.document(), [&](PermitWorkflowPanel::Action a, const QString& t) {
      action = a;
      target = t;
    });
    panel.show();
    auto* phases = panel.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = panel.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = panel.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(2);  // stage 3 (平面)
    QTreeWidgetItem* row = nullptr;
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == QStringLiteral("給気・排気能力の計算書")) row = checks->topLevelItem(i);
    QVERIFY(row);
    QCOMPARE(row->text(1), QStringLiteral("参考値内"));
    checks->setCurrentItem(row);
    QCOMPARE(edit->text(), QStringLiteral("計算書を開く"));
    edit->click();
    QCOMPARE(action, PermitWorkflowPanel::Action::VentilationCalc);
    QVERIFY(target == QString::fromStdString(living) || target == QString::fromStdString(other));
    // Undo takes it back from both rooms.
    m.undo();
    QVERIFY(!doc::ventilationCalcOf(m.document(), living));
    QVERIFY(!doc::ventilationCalcOf(m.document(), other));
  }
};
QTEST_MAIN(VentilationCalcGui)
#include "test_ventilation_calc_gui.moc"
