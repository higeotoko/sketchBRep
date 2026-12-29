// Lane detailrest2 (docs/lanes/detailrest2.md): 配筋・人通口's page of the places dug down: there only with one, the earth counted while
// typed, applied in one undo step and read back; an opening a stair goes through says so in the panel.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTimer>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class DetailRest2Gui : public QObject {
  Q_OBJECT
  static json ok(api::CommandApi& api, const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
    return r.value("result", json());
  }
  static void whenDialog(QObject* owner, std::function<void(QDialog*)> step) {
    auto* timer = new QTimer(owner);
    connect(timer, &QTimer::timeout, owner, [timer, step] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("foundationRebarDialog")) return;
      timer->stop();
      timer->deleteLater();
      step(dialog);
      dialog->reject();
    });
    timer->start(50);
  }

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void thePlacesDugDownHaveTheirPage() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json sills = json::array({{{"from", {4, 0}}, {"to", {4, 4}}}});
    const json f = ok(api, "generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", sills}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    std::string plan = ok(api, "generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
    int pages = 0;
    auto* action = w.findChild<QAction*>(QStringLiteral("foundationRebarAction"));
    QVERIFY(action);
    whenDialog(&w, [&](QDialog* d) { pages = d->findChild<QTabWidget*>(QStringLiteral("rebarPages"))->count(); });
    action->trigger();
    QCOMPARE(pages, 1);  // nothing dug down: no page of it
    const json outline = json::array({{3640, 0}, {5460, 0}, {5460, 3640}, {3640, 3640}});
    plan = ok(api, "generate_foundation", {{"replace", plan}, {"inputs", {{"deep_zones", json::array({{{"outline", outline}, {"depth", 600}}})}}}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
    const auto steps = m.history().undoCount();
    QString empty, half, typed, wrong, applied, again;
    int written = 0;
    whenDialog(&w, [&](QDialog* d) {
      auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("rebarPages"));
      pages = tabs->count();
      tabs->setCurrentIndex(1);
      const auto line = [&](const char* name) { return d->findChild<QLineEdit*>(QString::fromLatin1(name)); };
      auto* earth = d->findChild<QLabel*>(QStringLiteral("deepEarth"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("rebarApply"));
      empty = earth->text();
      QTest::keyClicks(line("deepWorkSpace"), QStringLiteral("300"));
      QTest::qWait(600);
      half = earth->text();
      QTest::keyClicks(line("deepBank"), QStringLiteral("0.5"));
      QTest::qWait(600);
      typed = earth->text();
      d->findChild<QComboBox*>(QStringLiteral("deepHorizontalBar"))->setCurrentText(QStringLiteral("D13"));
      apply->click();  // a bar without its spacing
      wrong = w.lastError();
      written = m.history().undoCount();
      line("deepHorizontalPitch")->setText(QStringLiteral("200"));
      d->findChild<QComboBox*>(QStringLiteral("deepVerticalBar"))->setCurrentText(QStringLiteral("D13"));
      line("deepVerticalPitch")->setText(QStringLiteral("250"));
      d->findChild<QComboBox*>(QStringLiteral("deepLayers"))->setCurrentIndex(2);
      apply->click();
      applied = earth->text();
      if (qEnvironmentVariableIsSet("SBR_SHOT")) d->grab().save(qEnvironmentVariable("SBR_SHOT"));  // to look at
      again = line("deepVerticalPitch")->text() + "/" + line("deepHorizontalPitch")->text() + "/" + line("deepWorkSpace")->text() + "/" + line("deepBank")->text();
      // Another way to say the level bars: the spacing goes, the rest stays.
      d->findChild<QComboBox*>(QStringLiteral("deepHorizontalBy"))->setCurrentIndex(1);
      line("deepHorizontalPitch")->setText(QStringLiteral("4"));
      apply->click();
    });
    action->trigger();
    QCOMPARE(pages, 2);
    QVERIFY2(empty.contains(QStringLiteral("未入力")), qPrintable(empty));
    QVERIFY2(half.contains(QStringLiteral("法の勾配は未入力")), qPrintable(half));
    QVERIFY2(typed.contains(QStringLiteral("根切りの計")) && typed.contains(QStringLiteral("埋戻し")) && typed.contains(QStringLiteral("残土")) && typed.contains(QStringLiteral("外まで広がります")),
             qPrintable(typed));
    QVERIFY2(wrong.contains(QStringLiteral("段差の壁の横筋")), qPrintable(wrong));
    QCOMPARE(written, static_cast<int>(steps));
    QCOMPARE(applied, typed);  // what was told is what it is
    QCOMPARE(again, QStringLiteral("250/200/300/0.5"));
    QCOMPARE(m.history().undoCount(), steps + 2);
    const json work = json::parse(m.document().find(plan)->attributes.at("foundation_plan")).at("inputs").at("deep_work");
    QCOMPARE(QString::fromStdString(work.dump()),
             QString::fromStdString(json({{"bank", 0.5}, {"wall", {{"vertical", {{"bar", "D13"}, {"pitch", 250.0}}}, {"horizontal", {{"bar", "D13"}, {"count", 4}}}, {"layers", 2}}}, {"work_space_mm", 300.0}}).dump()));
  }

  void anOpeningForAStairSaysSo() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    api::CommandApi api{w.modeler()};
    ok(api, "set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2940}}}}});
    const std::string wall = ok(api, "create_wall", {{"points", {{0, 65}, {2600, 65}}}, {"type", "interior_board"}, {"height", 2700}}).at("ids").at(0);
    ok(api, "create_stair", {{"path", {{2145, 520}, {390, 520}, {390, -390}, {2145, -390}}}, {"base", 0}, {"rise", 2940}, {"width", 780}, {"risers", 14}, {"turns", "landing"}});
    ok(api, "place_openings", {{"host", wall}, {"at", {390, 200, 1330}}, {"width", 780}, {"height", 1470}, {"sill", 1230}});
    w.setSelection({wall});
    QTRY_VERIFY(w.findChild<QLabel*>(QStringLiteral("openingForStair1")));
    QVERIFY(w.findChild<QCheckBox*>(QStringLiteral("openingNoFitting1"))->isHidden());
  }
};

QTEST_MAIN(DetailRest2Gui)
#include "test_detailrest2_gui.moc"
