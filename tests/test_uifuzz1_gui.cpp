// Lane uifuzz1 (docs/lanes/uifuzz1.md): what the screen used at random came upon, each as its shortest steps.
#include <QtTest/QtTest>
#include <QApplication>
#include <QLineEdit>
#include <QRegularExpression>
#include <QStandardPaths>
#include "InputLinks.h"
#include "MainWindow.h"
#include "Messages.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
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
    QVERIFY(app::userMessage(QStringLiteral("「my own wall type a」を消しました")).contains(QStringLiteral("my own wall type a")));
    QVERIFY(app::userMessage(QStringLiteral("保存できません: /home/a/my house of two storeys.sbr")).contains(QStringLiteral("my house of two storeys.sbr")));
    QVERIFY(app::kernelReason(QStringLiteral("BRep_API: command not done")).isEmpty());
    QVERIFY(app::kernelReason(QStringLiteral("The loop is not closed")).contains(QStringLiteral("閉じていません")));
    QCOMPARE(app::withoutAiWords(QStringLiteral("1 つにしてから使います（AI なら generate_frame の replace）")), QStringLiteral("1 つにしてから使います"));
  }
};

QTEST_MAIN(UiFuzz1Gui)
#include "test_uifuzz1_gui.moc"
