// Lane guide2 (docs/lanes/guide2.md, 3 回目): on the screen, with example H: a window dragged along its wall shows the columns
// that go along while it is dragged, takes them along when it is let go, says so and what of the checks changed, and one
// Ctrl+Z puts all back.
#include <QtTest/QtTest>
#include <QApplication>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QStandardPaths>
#include "MainWindow.h"
#include "StatusGuide.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using app::MainWindow;
using app::Viewport;

namespace {
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons, Qt::KeyboardModifiers mods = Qt::NoModifier) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, mods);
  QApplication::sendEvent(w, &event);
}
}  // namespace

class OpeningFollowGui : public QObject {
  Q_OBJECT
  double x(const doc::Document& d, const std::string& key) {
    for (const auto& o : d.objects())
      if (const auto it = o.attributes.find("frame_key"); it != o.attributes.end() && it->second == key) {
        const auto b = d.worldBounds(o);
        return (b.CornerMin().X() + b.CornerMax().X()) / 2;
      }
    return 1e9;
  }
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void aWindowDraggedTakesItsColumnsAlong() {
    MainWindow w;
    w.resize(1500, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openFile(QStringLiteral(SBR_SOURCE_DIR "/examples/example_h.sbr")));
    auto& m = w.modeler();
    // (As saved since lane examplefix5 the window is 1500 wide with the grid's columns for its sides: 1200 wide and the frame made
    // again, it has posts of its own, as in test_openingfollow.cpp.)
    for (const auto& r : doc::openingSchedule(m.document()).rows)
      if (r.mark == "AW4" && std::abs(r.center.Y()) < 200 && std::abs(r.center.X() - 1820) < 30) {
        QVERIFY(m.setOpeningSize(r.host, {r.index}, 1200, std::nullopt));
        break;
      }
    doc::ObjectId frame;
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
    QVERIFY(m.generateFrame("{\"replace\":\"" + frame + "\",\"inputs\":{}}"));
    Viewport* vp = w.findChild<Viewport*>();
    QVERIFY(vp);
    vp->setStandardView(Viewport::StandardView::Front);
    vp->fitAll();
    QTest::qWait(300);
    doc::OpeningRow row;
    for (const auto& r : doc::openingSchedule(m.document()).rows)
      if (r.mark == "AW4" && std::abs(r.center.Y()) < 200 && std::abs(r.center.X() - 1820) < 30) row = r;
    QVERIFY(!row.host.empty());
    const double left = x(m.document(), "opening/13/post/0"), right = x(m.document(), "opening/13/post/1");
    const std::string before = doc::serializeDocument(m.document());
    const auto steps = m.history().undoCount();
    // Held on its glass, off its middle (the sashes meet there).
    const gp_Pnt at(row.center.X() + 300, row.center.Y() - 60, row.center.Z() + 60);
    const QPoint from = vp->toWidget(at), to = vp->toWidget(at.Translated(gp_Vec(455, 0, 0)));
    send(vp, QEvent::MouseMove, from, Qt::NoButton, Qt::NoButton);
    send(vp, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 6; ++i) send(vp, QEvent::MouseMove, from + (to - from) * i / 6, Qt::NoButton, Qt::LeftButton);
    QVERIFY(vp->markCount("follow") > 0);  // the ones that would go along, seen while it is held
    auto* status = w.findChild<app::StatusGuide*>();
    QVERIFY(status);
    QVERIFY2(status->text().contains(QStringLiteral("青い所が付いて動く木")), qPrintable(status->text()));
    QCOMPARE(m.history().undoCount(), steps);  // nothing done yet
    send(vp, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    QTest::qWait(60);
    QCOMPARE(vp->markCount("follow"), std::size_t(0));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(x(m.document(), "opening/13/post/0") > left + 300);
    // The exact distance typed right after: the same step, the columns with it.
    QTest::keyClicks(vp, QStringLiteral("455"));
    QTest::keyClick(vp, Qt::Key_Return);
    QTest::qWait(80);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(std::abs(x(m.document(), "opening/13/post/0") - left - 455) < 1);
    QVERIFY(std::abs(x(m.document(), "opening/13/post/1") - right - 455) < 1);
    QVERIFY2(status->text().contains(QStringLiteral("付いて動きました")), qPrintable(status->text()));
    QVERIFY2(status->text().contains(QStringLiteral("455")), qPrintable(status->text()));
    auto* chip = w.findChild<QPushButton*>(QStringLiteral("frameFollowChip"));
    QVERIFY(chip && chip->isVisible());
    // Then what the checks say, read beside.
    const auto said = [&] {
      QString all;
      for (const auto* a : chip->menu()->actions()) all += a->text() + QLatin1Char('\n');
      return all;
    };
    QTRY_VERIFY2_WITH_TIMEOUT(said().contains(QStringLiteral("点検")) || said().contains(QStringLiteral("値や中身")), qPrintable(said()), 40000);
    QVERIFY(vp->grab().save(QDir::tempPath() + "/openingfollow.png"));
    m.history().undo();
    QTest::qWait(50);
    QVERIFY(doc::serializeDocument(m.document()) == before);
    QVERIFY(!chip->isVisible());
  }
  void theMenuTurnsItOff() {
    MainWindow w;
    auto* act = w.findChild<QAction*>(QStringLiteral("frameFollowsAction"));
    QVERIFY(act && act->isChecked());
    act->trigger();
    QVERIFY(!w.modeler().frameFollows());
    act->trigger();
    QVERIFY(w.modeler().frameFollows());
  }
};
QTEST_MAIN(OpeningFollowGui)
#include "test_openingfollow_gui.moc"
