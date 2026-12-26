// docs/lanes/rules-struct (A2-6): the exponent n of each part typed in the last column of 換気能力の計算's way table; with n
// on every part the screen shows the operating point (参考), and OK keeps n on the room (one undo step).
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/VentilationCalc.h"
using namespace sbr;
using json = nlohmann::json;
class RulesStructGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theExponentGivesTheOperatingPoint() {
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
    const auto steps = m.history().undoCount();
    QString withoutN, withN;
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
      fans->item(0, 4)->setText(QStringLiteral("0:150 60:110 120:40 150:0"));
      fans->item(0, 5)->setText(QStringLiteral("換気扇 型番 A の資料"));
      fans->setCurrentCell(0, 0);
      addLoss->click();  // straight: 6 m × 2.5 Pa
      losses->item(0, 3)->setText(QStringLiteral("6"));
      losses->item(0, 4)->setText(QStringLiteral("2.5"));
      addLoss->click();
      qobject_cast<QComboBox*>(losses->cellWidget(1, 1))->setCurrentIndex(2);  // terminal: 1 × 35 Pa
      losses->item(1, 3)->setText(QStringLiteral("1"));
      losses->item(1, 4)->setText(QStringLiteral("35"));
      losses->item(0, 6)->setText(QStringLiteral("2"));
      withoutN = result->toPlainText();  // n on one part only: no operating point
      losses->item(1, 6)->setText(QStringLiteral("2"));
      withN = result->toPlainText();
      dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
      if (dialog->isVisible()) dialog->reject();
    });
    poll.start();
    open->click();
    QTRY_VERIFY(doc::ventilationCalcOf(m.document(), room).has_value());
    QVERIFY2(!withoutN.contains(QStringLiteral("運転点")), qPrintable(withoutN));
    // Q² + 84 Q − 12960 = 0 (50 Pa at 60 m³/h, n = 2; the P-Q line 110 − 7/6 (Q − 60)): Q ≈ 79.3.
    QVERIFY2(withN.contains(QStringLiteral("運転点（参考）：79.3 m³/h")), qPrintable(withN));
    QVERIFY2(withN.contains(QStringLiteral("足りる")), qPrintable(withN));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto calc = doc::ventilationCalcOf(m.document(), room);
    QVERIFY(calc && calc->fans.size() == 1 && calc->fans[0].losses.size() == 2);
    QVERIFY(calc->fans[0].losses[1].exponent && *calc->fans[0].losses[1].exponent == 2.0);
    m.undo();
    QVERIFY(!doc::ventilationCalcOf(m.document(), room));
  }
};
QTEST_MAIN(RulesStructGui)
#include "test_rules_struct_gui.moc"
