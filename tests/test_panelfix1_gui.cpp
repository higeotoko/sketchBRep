// Lane panelfix1 (docs/lanes/panelfix1.md): Esc in a field gives up; the permit workflow's readings (a mark, a failure,
// closing, going on editing, opened again); the width of the right column in a small window.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTreeWidget>
#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <nlohmann/json.hpp>
#include "LeftJobs.h"
#include "MainWindow.h"
#include "PanelDock.h"
#include "PermitWorkflowPanel.h"
#include "RightColumn.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr int kMark = Qt::UserRole + 41, kOld = Qt::UserRole + 43;  // the stage's number, and whether it is an old one

void shown(app::MainWindow& w, int width = 1400, int height = 900) {
  w.resize(width, height);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
  w.activateWindow();
  QVERIFY(QTest::qWaitForWindowActive(&w));
}
app::PermitWorkflowPanel* workflow(app::MainWindow& w) {
  w.showPermitWorkflow();
  for (QWidget* child : w.findChildren<QWidget*>())
    if (auto* p = dynamic_cast<app::PermitWorkflowPanel*>(child)) return p;
  return nullptr;
}
bool walls(app::MainWindow& w) {
  return w.modeler().createWalls({{0, 0, 0}, {5460, 0, 0}, {5460, 5460, 0}, {0, 5460, 0}, {0, 0, 0}}, 120, 2700).ok();
}
doc::ObjectId wallOf(app::MainWindow& w) {
  for (const auto& o : w.modeler().document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") return o.id;
  return {};
}
void nudge(app::MainWindow& w) { QVERIFY(w.modeler().move({wallOf(w)}, gp_Vec(0, 0, 1)).ok()); }
// Typed over what is in the field, not taken yet.
void type(QWidget* field, const QString& text) {
  field->setFocus();
  QTest::keyClick(field, Qt::Key_A, Qt::ControlModifier);
  QTest::keyClicks(field, text);
}
}  // namespace

class PanelFix1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    // On Windows nothing is kept without the names; not the person's own settings.
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepTests"));
    QCoreApplication::setApplicationName(QStringLiteral("panelfix1"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
  }
  void init() { QSettings().remove(QStringLiteral("rightColumn")); }

  // 4: a number.
  void escGivesUpANumber() {
    app::MainWindow w;
    shown(w);
    QVERIFY(walls(w));
    const auto wall = wallOf(w);
    w.setSelection({wall});
    const auto field = [&] { return w.findChild<QDoubleSpinBox*>(QStringLiteral("partSize_height")); };
    QTRY_VERIFY(field() && field()->isVisible());
    const QString before = field()->text();
    const auto revision = w.modeler().history().revision();
    type(field(), QStringLiteral("3100"));
    QVERIFY(field()->text() != before);
    QTest::keyClick(field(), Qt::Key_Escape);
    QTest::qWait(50);
    QCOMPARE(w.modeler().history().revision(), revision);
    QVERIFY(field());
    QCOMPARE(field()->text(), before);
    QVERIFY(w.viewport().hasFocus());
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{wall});  // its value is still there to be read
    // Stepped with the arrow and given up.
    field()->setFocus();
    QTest::keyClick(field(), Qt::Key_Up);
    QTest::keyClick(field(), Qt::Key_Escape);
    QTest::qWait(50);
    QCOMPARE(w.modeler().history().revision(), revision);
    QCOMPARE(field()->text(), before);
    // Enter, and another field, take it as before; one undo gives it back.
    type(field(), QStringLiteral("3100"));
    QTest::keyClick(field(), Qt::Key_Return);
    QTRY_COMPARE(w.modeler().history().revision(), revision + 1);
    QTRY_VERIFY(field() && std::abs(field()->value() - 3100) < 1e-6);
    type(field(), QStringLiteral("2900"));
    w.findChild<QDoubleSpinBox*>(QStringLiteral("partSize_length"))->setFocus();
    QTRY_COMPARE(w.modeler().history().revision(), revision + 2);
    QTRY_VERIFY(field() && std::abs(field()->value() - 2900) < 1e-6);
  }

  // 4: words, of one thing and of several at one time.
  void escGivesUpWords() {
    app::MainWindow w;
    shown(w);
    QVERIFY(walls(w));
    auto& m = w.modeler();
    QVERIFY(m.createWalls({{8000, 0, 0}, {12000, 0, 0}, {12000, 4000, 0}, {8000, 4000, 0}, {8000, 0, 0}}, 120, 2700));
    const auto a = m.createRoom({1500, 1500, 0}, "居間"), b = m.createRoom({10000, 2000, 0}, "台所");
    QVERIFY2(a.ok(), a.ok() ? "" : a.error().c_str());
    QVERIFY2(b.ok(), b.ok() ? "" : b.error().c_str());
    w.setSelection({*a, *b});
    const auto field = [&] { return w.findChild<QLineEdit*>(QStringLiteral("roomsFinish_floor")); };
    QTRY_VERIFY(field() && field()->isVisible());
    const auto revision = m.history().revision();
    type(field(), QStringLiteral("cork"));
    QCOMPARE(field()->text(), QStringLiteral("cork"));
    QTest::keyClick(field(), Qt::Key_Escape);
    QTest::qWait(50);
    QCOMPARE(m.history().revision(), revision);
    QVERIFY(field());
    QCOMPARE(field()->text(), QString());
    QVERIFY(w.viewport().hasFocus());
    type(field(), QStringLiteral("cork"));
    w.findChild<QLineEdit*>(QStringLiteral("roomsFinish_wall"))->setFocus();
    QTRY_COMPARE(m.history().revision(), revision + 1);
    for (const auto& id : {*a, *b}) QCOMPARE(doc::roomFinishOf(*m.document().find(id)).floor, std::string("cork"));
  }

  // 4: a list words can be typed in; the scroll of a plain list is not undone (its pick was taken at once).
  void escGivesUpAListsWords() {
    app::MainWindow w;
    shown(w);
    api::CommandApi api{w.modeler()};
    const auto run = [&](const char* command, json args) {
      return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())).value("result", json::object());
    };
    const json frame = run("generate_frame", {{"preview", false}, {"expected_revision", w.modeler().history().revision()},
        {"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"}, {"eave_projection", 0}}}});
    double eave = 0;
    for (const auto& l : w.modeler().levels()) eave = std::max(eave, l.elevation);
    run("create_roof", {{"outline", json::array({{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}})}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 455}});
    run("generate_frame", {{"replace", frame.at("frame")}, {"preview", false}, {"expected_revision", w.modeler().history().revision()},
        {"inputs", {{"roof_parts", {{"sheathing", {{"thickness", 12}}}, {"fascia", {{"thickness", 24}, {"depth", 180}}}}}}}});
    doc::ObjectId board;
    for (const auto& o : w.modeler().document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "fascia") board = o.id;
    QVERIFY(!board.empty());
    w.setSelection({board});
    const auto field = [&] { return w.findChild<QComboBox*>(QStringLiteral("roofMember_material")); };
    QTRY_VERIFY(field() && field()->isVisible());
    const QString before = field()->currentText();
    const auto revision = w.modeler().history().revision();
    type(field(), QStringLiteral("xyz"));
    QVERIFY(field()->currentText() != before);
    QTest::keyClick(field(), Qt::Key_Escape);
    QTest::qWait(300);  // (the panel sends its changes a moment later)
    QCOMPARE(w.modeler().history().revision(), revision);
    QVERIFY(field());
    QCOMPARE(field()->currentText(), before);
    QVERIFY(w.viewport().hasFocus());
    type(field(), QStringLiteral("xyz"));
    QTest::keyClick(field(), Qt::Key_Return);
    QTRY_VERIFY(w.modeler().history().revision() > revision);
  }

  // 5: a mark changes no row of the stages: the next one is there, and only stage 12 is read again.
  void aMarkReadsNothingAgain() {
    app::MainWindow w;
    shown(w);
    QVERIFY(walls(w));
    auto* panel = workflow(w);
    QVERIFY(panel);
    panel->setOpening(0, 0);
    panel->setCountAfterMs(0);
    auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* confirm = w.findChild<QPushButton*>(QStringLiteral("permitWorkflowConfirm"));
    nudge(w);
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted(), 60000);
    for (int stage = 0; stage < 3; ++stage) {
      phases->setCurrentRow(stage);
      const auto jobs = panel->jobsStarted(), counts = panel->countsStarted();
      QVERIFY(confirm->isEnabled());
      confirm->click();
      for (int i = 0; i < 11; ++i) QVERIFY2(!phases->item(i)->data(kOld).toBool(), qPrintable(QString::number(i)));
      phases->setCurrentRow(stage + 1);
      QVERIFY(!panel->showsOldRows() && !panel->reading() && checks->topLevelItemCount() > 0);
      QCOMPARE(panel->jobsStarted(), jobs);
      QTRY_VERIFY_WITH_TIMEOUT(panel->counted(), 60000);
      QVERIFY2(panel->countsStarted() <= counts + 1, qPrintable(QString::number(panel->countsStarted() - counts)));
    }
    // An edit: read again.
    const auto counts = panel->countsStarted();
    nudge(w);
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted(), 60000);
    QVERIFY(panel->countsStarted() > counts + 5);
  }

  // 6: a stage that cannot be read says so and can be read again; the ones after it are counted.
  void aStageNotReadSaysSo() {
    app::MainWindow w;
    shown(w);
    QVERIFY(walls(w));
    auto* panel = workflow(w);
    QVERIFY(panel);
    auto fails = std::make_shared<std::atomic<bool>>(true);
    panel->setReadHook([fails](int phase) {
      if (phase == 4 && *fails) throw std::runtime_error("broken on purpose");
    });
    panel->setOpening(0, 0);
    panel->setCountAfterMs(0);
    auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* next = w.findChild<QLabel*>(QStringLiteral("permitWorkflowNext"));
    auto* again = w.findChild<QPushButton*>(QStringLiteral("permitWorkflowReadAgain"));
    QVERIFY(phases && checks && next && again && !again->isVisible());
    nudge(w);
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted(), 60000);
    QCOMPARE(phases->item(4)->data(kMark).toString(), QStringLiteral("?"));
    for (int i = 5; i < 12; ++i) QVERIFY(phases->item(i)->data(kMark).toString().size() > 0);
    for (const std::size_t small : {std::size_t(0), std::size_t(100000)}) {  // on the side, and on the spot
      panel->setOpening(0, small);
      phases->setCurrentRow(1);
      phases->setCurrentRow(4);
      QTRY_VERIFY_WITH_TIMEOUT(next->text().contains(QStringLiteral("読めませんでした")), 30000);
      QVERIFY2(!next->text().contains(QStringLiteral("broken")), qPrintable(next->text()));
      QVERIFY(again->isVisible() && again->isEnabled());
      QCOMPARE(checks->topLevelItemCount(), 0);
    }
    panel->setOpening(0, 0);
    phases->setCurrentRow(1);  // another stage is read as ever
    QTRY_VERIFY_WITH_TIMEOUT(!panel->showsOldRows() && checks->topLevelItemCount() > 0, 30000);
    QVERIFY(!again->isVisible());
    phases->setCurrentRow(4);
    QTRY_VERIFY_WITH_TIMEOUT(again->isVisible(), 30000);
    *fails = false;
    QTest::mouseClick(again, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(!panel->showsOldRows() && checks->topLevelItemCount() > 0, 30000);
    QVERIFY(!again->isVisible() && checks->isEnabled());
    QVERIFY(phases->item(4)->data(kMark).toString() != QStringLiteral("?"));
  }

  // 7: the panel goes at once; what was being read stops at the next result it asks for.
  void closingDoesNotWait() {
    doc::Modeler m;
    QVERIFY(m.createWalls({{0, 0, 0}, {5460, 0, 0}, {5460, 5460, 0}, {0, 5460, 0}, {0, 0, 0}}, 120, 2700));
    auto started = std::make_shared<std::atomic<bool>>(false);
    QElapsedTimer gone;
    {
      app::PermitWorkflowPanel panel(m.document(), [](app::PermitWorkflowPanel::Action, const QString&) {});
      panel.show();
      QVERIFY(QTest::qWaitForWindowExposed(&panel));
      panel.setReadHook([started](int) {
        *started = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
      });
      panel.setOpening(0, 0);
      panel.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"))->setCurrentRow(10);
      QTRY_VERIFY(*started && panel.reading());
      gone.start();
    }
    QVERIFY2(gone.elapsed() < 1000, qPrintable(QString::number(gone.elapsed())));
    QCOMPARE(app::jobsLeft(), std::size_t(1));
    app::waitForLeftJobs();
    QCOMPARE(app::jobsLeft(), std::size_t(0));
    // The signal itself: nothing more is worked out, what is there is still given.
    const doc::Document copy = m.document();
    const auto one = [] { return 1; };
    QCOMPARE(copy.kept<int>("a", one), 1);
    std::atomic<bool> stop{true};
    {
      const doc::KeptStopScope scope(&stop);
      QCOMPARE(copy.kept<int>("a", one), 1);
      bool stopped = false;
      try {
        copy.kept<int>("b", one);
      } catch (const doc::KeptStopped&) {
        stopped = true;
      }
      QVERIFY(stopped);
    }
    QCOMPARE(copy.kept<int>("b", one), 1);
  }

  // 8: no counting while the person goes on editing.
  void countingWaitsForARest() {
    app::MainWindow w;
    shown(w);
    QVERIFY(walls(w));
    auto* panel = workflow(w);
    QVERIFY(panel);
    panel->setCountAfterMs(0);
    nudge(w);
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted(), 60000);
    // One being counted when the editing begins: it ends, and no other is begun.
    panel->setReadHook([](int) { std::this_thread::sleep_for(std::chrono::milliseconds(150)); });
    panel->setBackgroundFromMs(100000);
    nudge(w);
    QTRY_VERIFY_WITH_TIMEOUT(panel->counting(), 10000);
    panel->setCountAfterMs(1500);
    const auto counts = panel->countsStarted();
    for (int i = 0; i < 12; ++i) {
      nudge(w);
      QTest::qWait(120);
    }
    QCOMPARE(panel->countsStarted(), counts);
    QVERIFY(!panel->counted());
    panel->setReadHook({});
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted(), 60000);
  }

  // 9: opened again after an edit: the window answers, the rows from before greyed until they are read.
  void openedAgainIsReadOnTheSide() {
    app::MainWindow w;
    shown(w);
    QVERIFY(walls(w));
    auto* panel = workflow(w);
    QVERIFY(panel);
    panel->setCountAfterMs(1000000);
    auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* next = w.findChild<QLabel*>(QStringLiteral("permitWorkflowNext"));
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    phases->setCurrentRow(6);
    const int rows = checks->topLevelItemCount();
    QVERIFY(rows > 0);
    dock->close();
    QTest::qWait(50);
    nudge(w);
    panel->setReadHook([](int) { std::this_thread::sleep_for(std::chrono::milliseconds(600)); });
    panel->setOpening(0, 0);
    const auto jobs = panel->jobsStarted();
    QElapsedTimer clock;
    clock.start();
    w.showPermitWorkflow();
    QVERIFY2(clock.elapsed() < 550, qPrintable(QString::number(clock.elapsed())));
    QCOMPARE(panel->jobsStarted(), jobs + 1);
    QVERIFY(panel->showsOldRows() && !checks->isEnabled());
    QCOMPARE(checks->topLevelItemCount(), rows);
    QVERIFY2(next->text().contains(QStringLiteral("読み直しています")), qPrintable(next->text()));
    QTRY_VERIFY_WITH_TIMEOUT(!panel->showsOldRows() && !panel->reading(), 30000);
    QCOMPARE(checks->topLevelItemCount(), rows);
    QVERIFY(checks->isEnabled());
  }

  // 10: the width held in a small window is not the person's; the one they drag is.
  void aSmallWindowsWidthIsNotKept() {
    const QString key = QStringLiteral("rightColumn/width");
    QSettings().setValue(key, 620);
    app::MainWindow w;
    w.setMinimumSize(0, 0);
    shown(w, 1040, 700);
    QTest::qWait(200);
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("propertiesDock"));
    QVERIFY(dock && dock->isVisible());
    QVERIFY2(dock->width() < 600, qPrintable(QString::number(dock->width())));
    const auto line = [&] { return QPoint(dock->geometry().left() - 2, dock->geometry().center().y()); };
    QTest::mousePress(&w, Qt::LeftButton, Qt::NoModifier, line());
    QTest::mouseRelease(&w, Qt::LeftButton, Qt::NoModifier, line());
    QTest::qWait(80);
    QCOMPARE(QSettings().value(key).toInt(), 620);
    w.resize(1450, 800);
    QTest::qWait(150);
    w.findChild<QDockWidget*>(QStringLiteral("tagsDock"))->hide();  // a panel less: the widths are given again
    QTRY_VERIFY2(qAbs(dock->width() - 620) < 12, qPrintable(QString::number(dock->width())));
    const int before = dock->width();
    const QPoint from = line();
    QTest::mousePress(&w, Qt::LeftButton, Qt::NoModifier, from);
    QTest::mouseMove(&w, from + QPoint(60, 0));
    QTest::qWait(60);
    QTest::mouseMove(&w, from + QPoint(120, 0));
    QTest::qWait(60);
    QTest::mouseRelease(&w, Qt::LeftButton, Qt::NoModifier, from + QPoint(120, 0));
    QTest::qWait(100);
    QVERIFY2(dock->width() < before - 60, qPrintable(QString::number(dock->width())));
    QCOMPARE(QSettings().value(key).toInt(), dock->width());
  }
};

QTEST_MAIN(PanelFix1Gui)
#include "test_panelfix1_gui.moc"
