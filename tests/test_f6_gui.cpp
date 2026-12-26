// Lane f6 (docs/lanes/f6.md, docs/428 §3 F6) on the screen: ファイル › 紙のレイアウトを仕上げる: a word lights up under the
// pointer, is dragged with the mouse to where the person wants it (one undo step, kept with the project), is broken into
// lines from the panel, its bent leader's knee is dragged (the angle), and the paper's hand work is put back at once.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QDateTime>
#include <QApplication>
#include <QListWidget>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <algorithm>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "SheetLayoutDialog.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/LabelEdits.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;
class F6Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void thePapersLayoutIsFinishedByHand() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.findChild<QAction*>(QStringLiteral("sheetLayoutAction")));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    // A U open to the south with a row of closets too small for their names (they go to the margin with bent leaders).
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {2730, 0}, {2730, 3640}, {5460, 3640}, {5460, 0}, {8190, 0}, {8190, 6370}, {0, 6370}, {0, 0}}},
                       {"thickness", 120}, {"height", 2800}});
    ok("create_wall", {{"points", {{0, 5460}, {8190, 5460}}}, {"thickness", 105}, {"height", 2800}});
    for (const double x : {910.0, 1820.0, 2730.0, 3640.0})
      ok("create_wall", {{"points", {{x, 5460}, {x, 6370}}}, {"thickness", 105}, {"height", 2800}});
    for (int k = 0; k < 4; ++k) ok("create_room", {{"at", {455 + 910 * k, 5915}}, {"name", "物入" + std::to_string(k + 1)}});
    ok("create_room", {{"at", {6800, 3000}}, {"name", "居間"}});

    app::SheetLayoutDialog dialog(m, doc::DrawingSetSpec{}, &w);
    dialog.resize(1320, 820);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.refreshNow();
    QVERIFY(dialog.showSheet(QStringLiteral("1FL 平面図")));
    QVERIFY(dialog.sheet());
    auto* list = dialog.findChild<QListWidget*>(QStringLiteral("sheetLayoutSheets"));
    QVERIFY(list && list->count() > 3);
    QWidget* canvas = dialog.canvas();

    // A closet's name led out of its room (lane drawlabels D-28: close by, not necessarily in the margin's column): lit
    // under the pointer, dragged 40 px right and 30 px up.
    std::string key;
    for (const draw::Item& i : dialog.sheet()->items)
      if (key.empty() && i.kind == draw::Item::Kind::Text && i.text.find("物入") != std::string::npos && !i.labelKey.empty() &&
          i.labelAnchor.Distance(i.points.front()) > 2.0 * dialog.sheet()->scale)
        key = i.labelKey;
    QVERIFY2(!key.empty(), "no closet's name led out of its room");
    const auto at = dialog.wordOnCanvas(key);
    QVERIFY(at.has_value());
    {
      // The pointer over the word, no button down (sent to the canvas itself: a move without a button is not always
      // passed on by the test's window system).
      QMouseEvent over(QEvent::MouseMove, QPointF(*at), canvas->mapToGlobal(QPointF(*at)), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(canvas, &over);
    }
    QCOMPARE(dialog.hoveredKey(), key);
    QVERIFY(dialog.statusText().contains(QStringLiteral("つかんで動かせます")));
    const auto steps = m.history().undoCount();
    const double before = [&] {
      for (const draw::Item& i : dialog.sheet()->items)
        if (i.labelKey == key) return i.points.front().X();
      return 0.0;
    }();
    QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, *at);
    QTest::mouseMove(canvas, *at + QPoint(20, -15));
    QTest::mouseMove(canvas, *at + QPoint(40, -30));
    QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, *at + QPoint(40, -30));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(dialog.selectedKey(), key);
    QCOMPARE(doc::labelPlacementsOf(m.document()).count(key), std::size_t(1));
    dialog.refreshNow();
    const draw::Item* moved = nullptr;
    for (const draw::Item& i : dialog.sheet()->items)
      if (i.labelKey == key) moved = &i;
    QVERIFY(moved && moved->byHand);
    QVERIFY(moved->points.front().X() > before);
    QVERIFY(list->currentItem() && list->currentItem()->text().contains(QStringLiteral("✎1")));
    // For looking at it (not checked): the window as the person sees it, when a folder is given.
    const QString shots = qEnvironmentVariable("SBR_F6_SHOTS");
    if (!shots.isEmpty()) dialog.grab().save(shots + QStringLiteral("/f6-1-moved-and-chosen.png"));

    // Its bent leader's knee dragged along the words' height, far from the point named: the flattest angle on offer.
    const auto knee = dialog.kneeOnCanvas(key);
    QVERIFY2(knee.has_value(), "the moved word has no bent leader");
    const auto word = dialog.wordOnCanvas(key);
    QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, *knee);
    QTest::mouseMove(canvas, *knee + QPoint(-2, 0));
    // Away from the words (the end the leader comes out of stays the nearer one).
    const int pointX = knee->x() + (knee->x() > word->x() ? 400 : -400);
    QTest::mouseMove(canvas, QPoint(pointX, knee->y()));
    QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(pointX, knee->y()));
    {
      const auto edits = doc::labelEditsOf(m.document());
      QVERIFY(edits.count(key));
      QCOMPARE(edits.at(key).angle, 15);  // far from the point along the words' height: the flattest slant
    }
    QCOMPARE(m.history().undoCount(), steps + 2);

    // Broken into lines from the panel.
    auto* text = dialog.findChild<QPlainTextEdit*>(QStringLiteral("sheetLayoutText"));
    auto* apply = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutApplyText"));
    QVERIFY(text && apply && text->isEnabled());
    const QString whole = QString::fromStdString(doc::labelKeyWords(key));
    QCOMPARE(text->toPlainText(), whole);
    const QString broken = whole.left(2) + QLatin1Char('\n') + whole.mid(2);
    text->setPlainText(broken);
    apply->click();
    QCOMPARE(QString::fromStdString(doc::labelEditsOf(m.document()).at(key).text), broken);
    dialog.refreshNow();
    int lines = 0;
    for (const draw::Item& i : dialog.sheet()->items)
      if (i.labelKey == key && i.kind == draw::Item::Kind::Text) ++lines;
    QCOMPARE(lines, 2);
    if (!shots.isEmpty()) dialog.grab().save(shots + QStringLiteral("/f6-2-broken-and-angle.png"));
    // Other words are refused, and said so.
    text->setPlainText(QStringLiteral("押入"));
    apply->click();
    QVERIFY(dialog.statusText().contains(QStringLiteral("改行だけ")));
    QCOMPARE(QString::fromStdString(doc::labelEditsOf(m.document()).at(key).text), broken);

    // Undo here; then all of the paper's hand work back at once (one step).
    auto* undo = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutUndo"));
    QVERIFY(undo);
    undo->click();
    QVERIFY(doc::labelEditsOf(m.document()).at(key).text.empty());
    dialog.refreshNow();
    auto* all = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutAllAutomatic"));
    QVERIFY(all && all->isEnabled());
    const auto stepsBefore = m.history().undoCount();
    all->click();
    QVERIFY(doc::labelsByHand(m.document()).empty());
    QCOMPARE(m.history().undoCount(), stepsBefore + 1);
    dialog.refreshNow();
    for (const draw::Item& i : dialog.sheet()->items) QVERIFY(!i.byHand);
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-f6-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(F6Gui)
#include "test_f6_gui.moc"
