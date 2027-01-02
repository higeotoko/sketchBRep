// Lane rebarloft (docs/lanes/rebarloft.md): the screens. ツール › 基礎 › 配筋・人通口 (the example's values, a 人通口 with
// its reinforcement, 適用: one undo step, the comparison shown), and ツール › 木造 › 小屋裏物置 (a rectangle drawn on the
// loft's floor and selected gives the outline and the floor's height; 適用: one undo step).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPointer>
#include <QDoubleSpinBox>
#include <QTabWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTextBrowser>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/AtticStorage.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
void whenDialog(QObject* owner, const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer(owner);
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
void closeStuckWindows(QObject* owner, QString* said) {
  auto* timer = new QTimer(owner);
  auto* last = new QPointer<QWidget>();
  auto* ticks = new int(0);
  QObject::connect(timer, &QTimer::timeout, [said, last, ticks] {
    QWidget* modal = QApplication::activeModalWidget();
    if (!modal) {
      *ticks = 0;
      return;
    }
    *ticks = *last == modal ? *ticks + 1 : 0;
    *last = modal;
    if (*ticks < 60) return;
    *said += QStringLiteral("stuck: ") + modal->objectName() + QStringLiteral(" / ") + modal->windowTitle() + QStringLiteral("; ");
    if (auto* dialog = qobject_cast<QDialog*>(modal)) dialog->reject();
    else modal->close();
    *ticks = 0;
  });
  timer->start(200);
}
}  // namespace

class RebarLoftGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void rebarAndPassageFromTheFoundationMenu() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString stuck;
    closeStuckWindows(&w, &stuck);
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    const std::string frame = f.at("frame");
    const json made = ok("generate_foundation", {{"inputs", {{"frame", frame}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const std::string plan = made.at("foundation");
    auto* action = w.findChild<QAction*>(QStringLiteral("foundationRebarAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    QString shown;
    whenDialog(&w, QStringLiteral("foundationRebarDialog"), [&](QDialog* dialog) {
      dialog->findChild<QPushButton*>(QStringLiteral("rebarExample"))->click();
      dialog->findChild<QPushButton*>(QStringLiteral("rebarApply"))->click();
      shown = dialog->findChild<QTextBrowser*>(QStringLiteral("rebarReport"))->toPlainText();
      dialog->reject();
    });
    action->trigger();
    QVERIFY2(shown.contains(QStringLiteral("立上りの主筋（上端）：1-D13 SD295　［規定内］")), qPrintable(shown + w.lastError() + stuck));
    QVERIFY2(shown.contains(QStringLiteral("底盤の補強筋")), qPrintable(shown));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const json in = json::parse(m.document().find(plan)->attributes.at("foundation_plan")).at("inputs");
    QCOMPARE(QString::fromStdString(in.at("rebar").at("vertical").at("bar").get<std::string>()), QStringLiteral("D10"));
    QVERIFY(in.at("rebar").at("vertical").at("hook").get<bool>());
    QCOMPARE(QString::fromStdString(in.at("rebar").at("grade").get<std::string>()), QStringLiteral("SD295"));
  }

  // Lane rebarcorner1: the page of the joints, the laps and the 土間: kept as given, read again, and taken away when emptied.
  void jointsLapsAndEarthFloor() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString stuck;
    closeStuckWindows(&w, &stuck);
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const std::string plan = ok("generate_foundation", {{"inputs", {{"frame", f.at("frame")}, {"rebar", {{"top", {{"bar", "D13"}, {"count", 1}}}, {"hook_tail", 4}, {"lap", 40.5}}}}}, {"preview", false},
                                                        {"expected_revision", m.history().revision()}}).at("foundation");
    const auto kept = [&] { return json::parse(m.document().find(plan)->attributes.at("foundation_plan")).at("inputs").at("rebar"); };
    auto* action = w.findChild<QAction*>(QStringLiteral("foundationRebarAction"));
    QVERIFY(action);
    double tail = 0;
    whenDialog(&w, QStringLiteral("foundationRebarDialog"), [&](QDialog* d) {
      const auto number = [&](const char* name) { return d->findChild<QDoubleSpinBox*>(QString::fromLatin1(name)); };
      const auto bar = [&](const char* name) { return d->findChild<QComboBox*>(QString::fromLatin1(name)); };
      d->findChild<QTabWidget*>(QStringLiteral("rebarPages"))->setCurrentIndex(1);
      tail = number("rebarHookTail")->value();
      number("rebarAnchorage")->setValue(35.5);
      number("rebarLapShift")->setValue(700);
      bar("rebarCornerBar")->setCurrentText(QStringLiteral("D10"));
      bar("rebarEarthFloorBar")->setCurrentText(QStringLiteral("D10"));
      number("rebarEarthFloorCover")->setValue(50);
      bar("rebarEarthDowelBar")->setCurrentText(QStringLiteral("D10"));
      d->findChild<QLineEdit*>(QStringLiteral("rebarLapPlace"))->setText(QStringLiteral("架空の指定"));
      d->findChild<QPushButton*>(QStringLiteral("rebarApply"))->click();
      if (qEnvironmentVariableIsSet("SBR_SHOT")) d->grab().save(qEnvironmentVariable("SBR_SHOT"));  // to look at
      d->reject();
    });
    action->trigger();
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError() + stuck));
    QCOMPARE(tail, 4.0);
    json r = kept();
    QCOMPARE(r.at("hook_tail").get<double>(), 4.0);  // given by command: the window keeps it
    QCOMPARE(r.at("anchorage").get<double>(), 35.5);  // (lane codereview16: half a diameter was rounded off)
    QCOMPARE(r.at("lap").get<double>(), 40.5);
    QCOMPARE(r.at("lap_shift").get<double>(), 700.0);
    QVERIFY(r.at("corner") == json({{"bar", "D10"}, {"count", 1}}));  // no leg given: none kept
    QCOMPARE(r.at("earth_floor").at("cover").get<double>(), 50.0);
    QVERIFY(r.contains("earth_dowel") && r.contains("lap_place") && !r.contains("porch_floor"));
    QString again;
    whenDialog(&w, QStringLiteral("foundationRebarDialog"), [&](QDialog* d) {
      auto* corner = d->findChild<QComboBox*>(QStringLiteral("rebarCornerBar"));
      again = corner->currentText() + d->findChild<QLineEdit*>(QStringLiteral("rebarLapPlace"))->text();
      corner->setCurrentText(QString());
      d->findChild<QDoubleSpinBox*>(QStringLiteral("rebarAnchorage"))->setValue(0);
      d->findChild<QPushButton*>(QStringLiteral("rebarApply"))->click();
      d->reject();
    });
    action->trigger();
    QCOMPARE(again, QStringLiteral("D10架空の指定"));
    r = kept();
    QVERIFY(!r.contains("corner") && !r.contains("anchorage") && r.contains("earth_floor"));
  }

  // Lane stepcrawl1: a 人通口 in the wall between two underfloors of different depths, from the same window; what does not go in is told.
  void passageInTheWallOfAStep() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString stuck;
    closeStuckWindows(&w, &stuck);
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const json sills = json::array({{{"from", {4, 0}}, {"to", {4, 4}}}});
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", sills}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    const json outline = json::array({{4 * M, 0}, {6 * M, 0}, {6 * M, 4 * M}, {4 * M, 4 * M}});
    const json made = ok("generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", f.at("frame")}, {"deep_zones", json::array({{{"outline", outline}, {"depth", 600}}})}}},
                                                 {"preview", false}, {"expected_revision", m.history().revision()}});
    const std::string plan = made.at("foundation");
    const auto passages = [&] { return json::parse(m.document().find(plan)->attributes.at("foundation_plan")).at("inputs").value("passages", json::array()); };
    const auto steps = m.history().undoCount();
    QString shown, refused, again;
    whenDialog(&w, QStringLiteral("foundationRebarDialog"), [&](QDialog* dialog) {
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("rebarPassages"));
      auto* apply = dialog->findChild<QPushButton*>(QStringLiteral("rebarApply"));
      dialog->findChild<QPushButton*>(QStringLiteral("rebarAddPassage"))->click();
      const auto set = [&](int column, const QString& value) { table->setItem(0, column, new QTableWidgetItem(value)); };
      set(0, QString::number(4 * M));
      set(1, QString::number(2 * M));
      set(3, QStringLiteral("500"));  // the stem is 400 high
      set(4, QStringLiteral("段差"));
      set(9, QStringLiteral("20"));
      apply->click();
      refused = w.lastError();
      set(3, QStringLiteral("330"));
      set(5, QStringLiteral("D13"));
      set(6, QStringLiteral("500"));
      set(10, QStringLiteral("1/2"));
      set(12, QStringLiteral("D13×2"));
      apply->click();
      shown = dialog->findChild<QTextBrowser*>(QStringLiteral("rebarReport"))->toPlainText();
      again = table->item(0, 4)->text() + table->item(0, 9)->text() + table->item(0, 10)->text() + table->item(0, 12)->text();
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("foundationRebarAction"))->trigger();
    QVERIFY2(refused.contains(QStringLiteral("380 未満")), qPrintable(refused + stuck));
    QVERIFY2(shown.contains(QStringLiteral("段差の人通口 1")), qPrintable(shown + w.lastError() + stuck));
    QVERIFY2(shown.contains(QStringLiteral("未評価")), qPrintable(shown));
    QCOMPARE(again, QStringLiteral("段差201/2D13×2"));  // read back as written
    QCOMPARE(m.history().undoCount(), steps + 1);
    const json p = passages();
    QCOMPARE(p.size(), std::size_t{1});
    QCOMPARE(p[0].at("from").get<std::string>(), std::string("step"));
    QCOMPARE(p[0].at("reinforcement").at("under").get<int>(), 2);
    QCOMPARE(p[0].at("reinforcement").at("side").at("count").get<int>(), 2);
    // The foundation's own window leaves it as it is.
    w.setSelection({plan});
    QString points = QStringLiteral("none");
    whenDialog(&w, QStringLiteral("foundationDialog"), [&](QDialog* dialog) {
      points = dialog->findChild<QLineEdit*>(QStringLiteral("foundationPassages"))->text();
      dialog->reject();
    });
    if (auto* own = w.findChild<QAction*>(QStringLiteral("foundationAction"))) {
      own->trigger();
      QCOMPARE(points, QString());
    }
    QCOMPARE(passages(), p);
  }

  void atticStorageFromASelectedRectangle() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString stuck;
    closeStuckWindows(&w, &stuck);
    QVERIFY(m.setLevels({{"", "1FL", 500}, {"", "2FL", 3400}}));
    api::CommandApi api{m};
    for (double z : {500.0, 3400.0}) {
      api.execute(json{{"command", "create_wall"},
                       {"args", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                                 {"height", 2400}, {"base", z}}}}
                      .dump());
      api.execute(json{{"command", "create_slab"},
                       {"args", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", z}, {"thickness", 24}}}}.dump());
    }
    geom::SketchPlane plane;
    plane.origin = gp_Pnt(M, M, 5800);
    const auto rect = m.createRectangle(plane, 4 * M, 2 * M);
    QVERIFY(rect);
    w.setSelection({*rect});
    auto* action = w.findChild<QAction*>(QStringLiteral("atticStorageAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    whenDialog(&w, QStringLiteral("atticStorageDialog"), [&](QDialog* dialog) {
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("atticTable"));
      dialog->findChild<QPushButton*>(QStringLiteral("atticFromSelection"))->click();
      table->setItem(0, 4, new QTableWidgetItem(QStringLiteral("1400")));
      table->setItem(0, 5, new QTableWidgetItem(QStringLiteral("1100")));
      dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    action->trigger();
    const auto storages = doc::atticStoragesOf(m.document());
    QVERIFY2(storages.items.size() == 1, qPrintable(w.lastError() + stuck));
    QCOMPARE(QString::fromStdString(storages.items[0].level), QStringLiteral("2FL"));
    QCOMPARE(storages.items[0].floorZ, 5800.0);
    QVERIFY(std::abs(storages.items[0].areaM2() - 4 * M * 2 * M / 1e6) < 1e-6);
    QCOMPARE(m.history().undoCount(), steps + 1);
  }
};

QTEST_MAIN(RebarLoftGui)
#include "test_rebarloft_gui.moc"
