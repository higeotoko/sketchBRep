// Lane uifuzz1 (docs/lanes/uifuzz1.md): what the screen used at random came upon, each as its shortest steps.
#include <QtTest/QtTest>
#include <QApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QTreeWidget>
#include "DrawingSetWait.h"
#include "InputLinks.h"
#include "LeftJobs.h"
#include "ListNames.h"
#include "MainWindow.h"
#include "Messages.h"
#include "PermitWorkflowPanel.h"
#include "SheetLayoutDialog.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using ToolId = app::MainWindow::ToolId;

namespace {
bool selecting(app::MainWindow& w) { return dynamic_cast<app::SelectTool*>(w.activeTool()) != nullptr; }
void shown(app::MainWindow& w) {
  w.resize(1400, 900);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
}
void clickAt(app::MainWindow& w, double x, double y) {
  const QPoint p = w.viewport().toWidget(gp_Pnt(x, y, 0));
  QTest::mouseMove(&w.viewport(), p);
  QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, p);
}
}  // namespace

class UiFuzz1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Esc twice: out of any tool, back to the selection. One Esc alone only gives up what is being drawn.
  void escTwiceLeavesEveryTool() {
    app::MainWindow w;
    shown(w);
    for (int id = 0; id < static_cast<int>(ToolId::Count); ++id) {
      const auto tool = static_cast<ToolId>(id);
      if (tool == ToolId::Select || tool == ToolId::Paste) continue;  // Paste: one Esc
      w.activateTool(ToolId::Select);
      w.activateTool(tool);
      if (selecting(w)) continue;  // it needs something selected and did not start
      app::Tool* const active = w.activeTool();
      QTest::keyClick(&w.viewport(), Qt::Key_Escape);
      QVERIFY2(w.activeTool() == active, qPrintable(active->name()));
      QTest::keyClick(&w.viewport(), Qt::Key_Escape);
      QVERIFY2(selecting(w), qPrintable(active->name()));
    }
  }

  // The rectangle's first corner in: Esc drops it and the tool stays; a click between two Escs begins again.
  void escDropsWhatIsBeingDrawnFirst() {
    app::MainWindow w;
    shown(w);
    w.viewport().setStandardView(app::Viewport::StandardView::Top);
    w.activateTool(ToolId::Rectangle);
    app::Tool* const rectangle = w.activeTool();
    QTest::keyClick(&w.viewport(), Qt::Key_Escape);
    clickAt(w, 0, 0);
    QVERIFY(rectangle->underway());
    QTest::keyClick(&w.viewport(), Qt::Key_Escape);
    QCOMPARE(w.activeTool(), rectangle);
    QVERIFY(!rectangle->underway());
    QTest::keyClick(&w.viewport(), Qt::Key_Escape);
    QVERIFY(selecting(w));
    QVERIFY(w.modeler().document().objects().empty());
  }

  // The cursor in the measurement box: Esc is for the tool there too, and the view has the keys again.
  void escWorksFromThePanels() {
    app::MainWindow w;
    shown(w);
    w.activateTool(ToolId::Wall);
    w.measurementBox()->setFocus();
    QTest::keyClick(w.measurementBox(), Qt::Key_Escape);
    QTest::keyClick(&w.viewport(), Qt::Key_Escape);
    QVERIFY(selecting(w));
    w.activateTool(ToolId::Wall);
    w.measurementBox()->setFocus();
    QTest::keyClick(w.measurementBox(), Qt::Key_Escape);
    QTest::keyClick(w.measurementBox(), Qt::Key_Escape);
    QVERIFY(selecting(w));
  }

  // A length typed with digits too many, then an elevation: its level lines could not be made, and every redraw failed.
  void anElevationOfAModelTooWideIsShown() {
    app::MainWindow w;
    shown(w);
    auto plane = geom::SketchPlane::ground();
    plane.origin = gp_Pnt(-3000, -4000, 0);
    for (const double width : {999999999.0, 999996999.13, 1.0e10}) {
      const auto id = w.modeler().createRectangle(plane, width, 15000);
      QVERIFY(id);
      if (!w.modeler().document().settings().levels.empty() || w.modeler().setLevels({{"", "1FL", 600.0}, {"", "2FL", 3500.0}}))
        for (const auto view : {app::Viewport::StandardView::Front, app::Viewport::StandardView::Right, app::Viewport::StandardView::Top}) {
          w.viewport().lockView(view);
          w.viewport().syncNow();
          QCoreApplication::processEvents();
        }
      w.modeler().undo();
      QCoreApplication::processEvents();
    }
    w.viewport().unlockView();
  }

  // A circle pulled towards the horizon: hundreds of km. Shown (it took all the memory, and the program was ended).
  void aCircleToTheHorizonIsShown() {
    app::MainWindow w;
    shown(w);
    for (const double radius : {5.0e8, 5.0e9}) {
      QElapsedTimer clock;
      clock.start();
      QVERIFY(w.modeler().createCircle(geom::SketchPlane::ground(), radius));
      w.viewport().syncNow();
      w.setSelection({w.modeler().document().objects().back().id});
      QCoreApplication::processEvents();
      QVERIFY2(clock.elapsed() < 15000, qPrintable(QString::number(clock.elapsed())));
    }
  }

  // A stage of 申請図の工程 that takes long to read: the screen goes on, and its rows come when they are read.
  void aStageThatTakesLongDoesNotStopTheScreen() {
    app::MainWindow w;
    shown(w);
    QVERIFY(w.modeler().createWalls({{0, 0, 0}, {5460, 0, 0}, {5460, 5460, 0}, {0, 5460, 0}, {0, 0, 0}}, 120, 2700));
    w.showPermitWorkflow();
    app::PermitWorkflowPanel* panel = nullptr;  // no Q_OBJECT: not to be asked of findChild
    for (auto* child : w.findChildren<QWidget*>())
      if (auto* p = dynamic_cast<app::PermitWorkflowPanel*>(child)) panel = p;
    auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* next = w.findChild<QLabel*>(QStringLiteral("permitWorkflowNext"));
    QVERIFY(panel && phases && checks && next && panel->isVisible());
    panel->setOpening(0, 0);  // every stage read on the side, none waited for
    phases->setCurrentRow(10);
    QVERIFY(panel->showsOldRows());
    QCOMPARE(checks->topLevelItemCount(), 0);
    QVERIFY2(next->text().contains(QStringLiteral("読んでいます")), qPrintable(next->text()));
    phases->setCurrentRow(7);  // another one before the first is read: the last chosen is the one shown
    QTRY_VERIFY_WITH_TIMEOUT(!panel->showsOldRows() && !panel->reading(), 30000);
    const int rows = checks->topLevelItemCount();
    QVERIFY(rows > 0 && checks->isEnabled());
    panel->setOpening(60000, 0);  // waited for: there at once, the same rows
    phases->setCurrentRow(6);
    QVERIFY(!panel->showsOldRows() && checks->topLevelItemCount() > 0);
    phases->setCurrentRow(7);
    QVERIFY(!panel->showsOldRows());
    QCOMPARE(checks->topLevelItemCount(), rows);
  }

  // ペイント over a part of a generated frame: 「通し柱」, not "through_column column/0/0/1".
  void aPartIsNamedByWhatItIs() {
    app::MainWindow w;
    shown(w);
    QVERIFY(w.modeler().generateFrame(R"({"inputs":{"x_bays":3,"y_bays":3,"storeys":2,"stock_length":3000}})"));
    w.activateTool(ToolId::Paint);
    w.viewport().setStandardView(app::Viewport::StandardView::Iso);
    w.viewport().fitAll();
    w.viewport().syncNow();
    int parts = 0;
    for (int x = 1; x < 24; ++x)
      for (int y = 1; y < 16; ++y) {
        app::ToolEvent e;
        e.pos = QPoint(w.viewport().width() * x / 24, w.viewport().height() * y / 16);
        e.modifiers = Qt::ControlModifier;
        w.paintTool().mouseMove(e);
        const QString said = w.statusText();
        if (!said.contains(QStringLiteral("」全体を"))) continue;
        ++parts;
        QVERIFY2(!said.contains(QRegularExpression(QStringLiteral("[a-z]+_[a-z]+|[a-z]+/"))), qPrintable(said));
      }
    QVERIFY(parts > 0);
  }

  // 図面一式 closed while its sheets are being made: gone at once (it waited for them all, 17-74 s on a whole house).
  void theDrawingSetIsLeftWhileItIsMade() {
    doc::Modeler m;
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":2,"stock_length":3000}})"));
    QElapsedTimer whole;
    whole.start();
    {
      app::SheetLayoutDialog made(m, doc::DrawingSetSpec{});
      made.refreshNow();
      QVERIFY(made.sheet());
    }
    const auto all = whole.elapsed();
    QVERIFY(m.createWalls({{0, -3000, 0}, {5460, -3000, 0}}, 120, 2700));  // made again from here
    QElapsedTimer closing;
    {
      app::SheetLayoutDialog left(m, doc::DrawingSetSpec{});
      left.show();
      QTest::qWait(100);
      QVERIFY(left.computing());
      closing.start();
    }
    QVERIFY2(closing.elapsed() < std::max<qint64>(500, all / 4), qPrintable(QStringLiteral("%1 of %2 ms").arg(closing.elapsed()).arg(all)));
    QTRY_VERIFY_WITH_TIMEOUT(app::jobsLeft() == 0, 120000);
    app::SheetLayoutDialog again(m, doc::DrawingSetSpec{});  // and made whole when opened again
    again.refreshNow();
    QVERIFY(again.sheet() && !again.computing());
  }

  // A window that needs the whole set (省エネ適判の図書の照合): made on the side, with 中止 (29 s with no answer on 例題F).
  void aSetMadeForAWindowCanBeStopped() {
    doc::Modeler m;
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":8,"y_bays":6,"storeys":2,"stock_length":3000}})"));
    bool asked = false;
    QTimer stop;
    connect(&stop, &QTimer::timeout, this, [&] {
      auto* wait = qobject_cast<QProgressDialog*>(QApplication::activeModalWidget());
      if (!wait || asked) return;
      asked = true;
      wait->cancel();
    });
    stop.start(10);
    const auto set = app::drawingSetWithWait(nullptr, m.document(), doc::DrawingSetSpec{});
    QVERIFY(asked ? !set : set && set->ok());
    stop.stop();
    QTRY_VERIFY_WITH_TIMEOUT(app::jobsLeft() == 0, 120000);
    const auto whole = app::drawingSetWithWait(nullptr, m.document(), doc::DrawingSetSpec{});
    QVERIFY(whole && whole->ok() && !(*whole)->sheets.empty());
  }

  // The tables of the wall quantity with inputs it cannot be worked out of: said, not an internal error.
  void theTablesOfWrongWallInputsAreSaid() {
    doc::Modeler m;
    const auto all = [&] {
      for (const int which : {7, 8, 9, 12, 13}) QVERIFY(!doc::scheduleTable(m.document(), which).notes.empty());
    };
    all();
    QVERIFY(m.createWalls({{0, 0, 0}, {5460, 0, 0}, {5460, 5460, 0}, {0, 5460, 0}, {0, 0, 0}}, 120, 2700));
    // No table of ratios chosen yet (null): the usual start; 「表」 and 図面一式 stopped with an internal error.
    const Status set = m.setWallCalculation(R"({"height_m":6,"floors":[{"id":"1","name":"1階"}],"walls":[]})");
    QVERIFY2(set.ok(), set.message().c_str());
    all();
  }

  void thePartsAreNamedInSentences() {
    QCOMPARE(app::withPartNames(QStringLiteral("'sill sill/inner/x3/6-10/0'：分けません。through_column column/0/0/1")),
             QStringLiteral("'土台 x3/6-10/0'：分けません。通し柱 0/0/1"));
    QCOMPARE(app::withPartNames(QStringLiteral("/home/a/my file/b.sbr に and/or")), QStringLiteral("/home/a/my file/b.sbr に and/or"));
  }

  // The core's English does not reach the person; the names and paths a person gave stay.
  void noEnglishOfTheCoreIsSaid() {
    const QRegularExpression english(QStringLiteral("[a-z]{3,} [a-z]{3,}"));
    for (const char* raw : {"Nothing to trim or extend: the object is not there", "Width must be positive", "Extrusion failed",
                            "Shell failed: no room left inside for a hollow", "Fillet failed (the size may be too large): this shape could not be worked out",
                            "the proposal cannot be applied: step 1 failed: brace must be on one grid line (all steps reverted)",
                            "A sentence of the core that nobody has put into Japanese"}) {
      const QString said = app::userMessage(QString::fromLatin1(raw));
      QVERIFY2(!said.contains(english) && said.contains(QStringLiteral("モデルは変更されていません")), qPrintable(said));
      const QString within = app::userMessage(QStringLiteral("トリムできませんでした: ") + QString::fromLatin1(raw));
      QVERIFY2(!within.contains(english) && within.startsWith(QStringLiteral("トリムできませんでした")), qPrintable(within));
    }
    for (const char* raw : {"The selected edges are not connected: the path breaks off at (1000.0, 3000.0, 0.0) (1 of them lie apart from it); select one connected path",
                            "Some sentence nobody translated yet, at (1000.0, 3000.0, 0.0)"}) {
      const QString said = app::userMessage(QString::fromLatin1(raw));
      QVERIFY2(said.contains(QStringLiteral("(1000.0, 3000.0, 0.0)")) && !said.contains(english), qPrintable(said));
    }
    QVERIFY(app::userMessage(QStringLiteral("「my own wall type a」を消しました")).contains(QStringLiteral("my own wall type a")));
    QVERIFY(app::userMessage(QStringLiteral("保存できません: /home/a/my house of two storeys.sbr")).contains(QStringLiteral("my house of two storeys.sbr")));
    QVERIFY(app::kernelReason(QStringLiteral("BRep_API: command not done")).isEmpty());
    QVERIFY(app::kernelReason(QStringLiteral("The loop is not closed")).contains(QStringLiteral("閉じていません")));
    QCOMPARE(app::withoutAiWords(QStringLiteral("レベルの名前です（get_levels の name。例：2FL）")), QStringLiteral("レベルの名前です（例：2FL）"));
    QCOMPARE(app::withoutAiWords(QStringLiteral("（未評価。入れると照合します：set_column_joints）")), QStringLiteral("（未評価。入れると照合します）"));
    QVERIFY(!app::sheetNote("The drawing does not fit on A3 at this scale").contains(english));
    QCOMPARE(app::withoutAiWords(QStringLiteral("1 つにしてから使います（AI なら generate_frame の replace）")), QStringLiteral("1 つにしてから使います"));
  }
};

QTEST_MAIN(UiFuzz1Gui)
#include "test_uifuzz1_gui.moc"
