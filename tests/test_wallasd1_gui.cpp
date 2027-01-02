// Lane wallasd1 (docs/lanes/structurecalc.md): 木造 › 鉛直構面の検討 on the screen: the window opens from the menu, names what is
// missing, takes the inputs typed in it as one undo step, and shows the lines' 検定比. The house is made up (tests/test_wallasd1.cpp).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTimer>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "WallLineDialog.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class WallAsdGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theInputsAreTypedAndTheLinesShown() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const auto wall = [](const char* id, const char* d, json a, json b, const char* spec) {
      return json{{"id", id}, {"floor", "1"}, {"direction", d}, {"spec", spec}, {"start", a}, {"end", b}, {"height_mm", 2800}, {"verified", true}};
    };
    const json calc = {{"height_m", 4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "GUI テストの仮想入力"},
                       {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 48}, {"weight_kn", 100}, {"wind_x_m2", 12}, {"wind_y_m2", 12}, {"walls_complete", true},
                                    {"plan", {{"x", {0, 8000}}, {"y", {0, 6000}}}}}}},
                       {"walls", {wall("a", "X", {0, 0}, {4000, 0}, "plywood_n50_150"), wall("b", "X", {0, 6000}, {2000, 6000}, "brace_45x90"),
                                  wall("c", "Y", {0, 0}, {0, 3000}, "plywood_n50_150"), wall("d", "Y", {8000, 0}, {8000, 3000}, "plywood_n50_150")}}};
    QVERIFY(m.setWallCalculation(calc.dump()));

    // the menu opens it
    bool seen = false;
    QTimer::singleShot(0, [&] {
      if (auto* d = qobject_cast<app::WallLineDialog*>(QApplication::activeModalWidget())) seen = true, d->reject();
    });
    auto* action = w.findChild<QAction*>(QStringLiteral("wallLineAction"));
    QVERIFY(action);
    action->trigger();
    QVERIFY(seen);

    app::WallLineDialog dialog(&w);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* missing = dialog.findChild<QTextBrowser*>(QStringLiteral("wallLineMissing"));
    QVERIFY(missing->toPlainText().contains(QStringLiteral("変形角")));
    QVERIFY(missing->toPlainText().contains(QStringLiteral("どちらへ上がるか")));
    const auto type = [&](const char* name, const char* text) { dialog.findChild<QLineEdit*>(QLatin1String(name))->setText(QString::fromUtf8(text)); };
    // a value with no source is refused, and nothing is saved
    const auto steps = m.history().undoCount();
    type("wallLineDriftBoard", "100");
    QVERIFY(!dialog.applyInputs());
    QCOMPARE(m.history().undoCount(), steps);
    type("wallLineDriftSource", "仮");
    type("wallLineLengthStandard", "5000");
    type("wallLineLengthCompression", "1.7");
    type("wallLineLengthTension", "0.6");
    type("wallLineLengthSource", "仮");
    auto* forces = dialog.findChild<QTableWidget*>(QStringLiteral("wallLineForces"));
    QCOMPARE(forces->rowCount(), 1);
    dialog.findChild<QComboBox*>(QStringLiteral("wallLineCenter_1"))->setCurrentIndex(2);  // the plan's middle
    const std::pair<int, const char*> cells[] = {{6, "12"}, {7, "仮"}, {8, "6"}, {9, "6"}, {10, "仮"}};
    for (const auto& [c, t] : cells) forces->item(0, c)->setText(QString::fromUtf8(t));
    auto* braces = dialog.findChild<QTableWidget*>(QStringLiteral("wallLineBraces"));
    QCOMPARE(braces->rowCount(), 1);
    braces->item(0, 1)->setText(QStringLiteral("2.2"));
    braces->item(0, 2)->setText(QStringLiteral("1.8"));
    braces->item(0, 3)->setText(QStringLiteral("仮"));
    auto* lean = dialog.findChild<QComboBox*>(QStringLiteral("wallLineLean_b"));
    QVERIFY(lean);
    lean->setCurrentIndex(1);
    dialog.findChild<QPushButton*>(QStringLiteral("wallLineApply"))->click();
    QCOMPARE(m.history().undoCount(), steps + 1);
    const json r = json::parse(dialog.reportJson());
    QVERIFY2(r.at("missing").empty(), r.at("missing").dump().c_str());
    QCOMPARE(QString::fromStdString(r.at("status")), QStringLiteral("within"));
    auto* lines = dialog.findChild<QTableWidget*>(QStringLiteral("wallLineResults"));
    QCOMPARE(lines->rowCount(), 4);
    QCOMPARE(lines->item(0, 11)->text(), QStringLiteral("内（参考）"));
    QCOMPARE(missing->toPlainText(), QStringLiteral("ありません"));
    // saved again without a change: no step
    QVERIFY(dialog.applyInputs());
    QCOMPARE(m.history().undoCount(), steps + 1);
    const QString shots = qEnvironmentVariable("SBR_WALLASD_SHOTS");  // to look at by eye
    if (!shots.isEmpty())
      for (int k = 0; k < 4; ++k) {
        dialog.findChild<QTabWidget*>(QStringLiteral("wallLineTabs"))->setCurrentIndex(k);
        QApplication::processEvents();
        dialog.grab().save(shots + QStringLiteral("/tab%1.png").arg(k));
      }
    QVERIFY(m.undo());
    dialog.reload();
    QVERIFY(missing->toPlainText().contains(QStringLiteral("変形角")));
  }
};
QTEST_MAIN(WallAsdGui)
#include "test_wallasd1_gui.moc"
