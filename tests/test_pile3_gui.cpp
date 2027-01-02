// Lane pile3 (docs/lanes/pile3.md): the piles on screen, on a small house of the test's own (not an example's).
//   ツール › 基礎 › 杭（基礎ぐい）: the panel opens beside the view and the pile tool is on: a click on a candidate puts a
//   pile, a drag moves it, Delete takes it away (the plan stays); each is one undo step.
//   The foundation dialog's 杭 row opens the panel; the 仕様 tab's fields (未入力 when empty), typed places and lengths,
//   the count against the drawings' (一致 / 要確認) and the 照合 rows; the right-click menu on a foundation.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "PileTool.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
json run(api::CommandApi& api, const std::string& command, const json& args) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
  return r.value("result", json());
}
// A 4 x 3 bays one-storey frame and a foundation of `type` on it; the plan's id.
std::string house(api::CommandApi& api, doc::Modeler& m, const std::string& type) {
  const json f = run(api, "generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}, {"preview", false},
                                             {"expected_revision", m.history().revision()}});
  json inputs = {{"frame", f.at("frame")}};
  if (type != "strip") inputs["type"] = type;
  return run(api, "generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}})
      .at("foundation");
}
json piles(const doc::Modeler& m, const std::string& plan) {
  const json manifest = json::parse(m.document().find(plan)->attributes.at("foundation_plan"));
  const json& in = manifest.at("inputs");
  return in.contains("piles") ? in.at("piles") : json{{"spec", json::object()}, {"at", json::array()}};
}
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(w, &event);
}
void click(QWidget* w, const QPoint& pos) {
  send(w, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
  send(w, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
}
void drag(QWidget* w, const QPoint& from, const QPoint& to) {
  send(w, QEvent::MouseMove, from, Qt::NoButton, Qt::NoButton);
  send(w, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
  for (int i = 1; i <= 8; ++i) send(w, QEvent::MouseMove, from + (to - from) * i / 8, Qt::NoButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
}
const gp_Pnt* nearest(const std::vector<gp_Pnt>& list, double x, double y) {
  const gp_Pnt* best = nullptr;
  for (const auto& p : list)
    if (std::hypot(p.X() - x, p.Y() - y) < 1.0) best = &p;
  return best;
}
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
}  // namespace

class Pile3Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // From the menu: the panel and the tool; a click puts, a drag moves, Delete takes away; one undo each.
  void putMoveAndTakeAwayOnTheView() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string plan = house(api, m, "mat");
    app::Viewport& vp = w.viewport();
    vp.lockView(app::Viewport::StandardView::Top);
    vp.fitAll();
    QApplication::processEvents();
    auto* action = w.findChild<QAction*>(QStringLiteral("foundationPilesAction"));
    QVERIFY(action);
    action->trigger();
    QApplication::processEvents();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("foundationPilesDock"));
    QVERIFY(dock && dock->isVisible());
    app::PileTool* tool = w.pileTool();
    QCOMPARE(QString::fromStdString(tool->plan()), QString::fromStdString(plan));
    QVERIFY2(w.statusText().contains(QStringLiteral("杭：クリックで置く")), qPrintable(w.statusText()));
    // The corners are offered.
    const gp_Pnt* corner = nearest(tool->candidatePoints(), 0, 0);
    const gp_Pnt* other = nearest(tool->candidatePoints(), 4 * M, 0);
    QVERIFY(corner && other);
    const gp_Pnt a = *corner, b = *other;
    const auto steps = m.history().undoCount();
    // Click a little off the corner: held to the candidate.
    click(&vp, vp.toWidget(a) + QPoint(3, -2));
    json now = piles(m, plan);
    QVERIFY2(now.at("at").size() == 1, qPrintable(QString::fromStdString(now.dump()) + w.lastError()));
    QCOMPARE(now["at"][0][0].get<double>(), 0.0);
    QCOMPARE(now["at"][0][1].get<double>(), 0.0);
    QCOMPARE(m.history().undoCount(), steps + 1);
    auto* table = dock->findChild<QTableWidget*>(QStringLiteral("foundationPilesTable"));
    QCOMPARE(table->rowCount(), 1);
    // A picture for the owner: set SBR_PILE3_CAPTURE to a folder.
    if (const QString dir = qEnvironmentVariable("SBR_PILE3_CAPTURE"); !dir.isEmpty()) {
      QDir().mkpath(dir);
      QTest::qWait(200);
      w.grab().save(QDir(dir).filePath(QStringLiteral("pile3_panel.png")));
    }
    // Dragged to the other corner.
    drag(&vp, vp.toWidget(a), vp.toWidget(b));
    now = piles(m, plan);
    QVERIFY2(now.at("at").size() == 1 && std::abs(now["at"][0][0].get<double>() - 4 * M) < 1e-6,
             qPrintable(QString::fromStdString(now.dump()) + w.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 2);
    // Chosen (a click on it) and taken away with Delete: the pile only, never the plan.
    click(&vp, vp.toWidget(b));
    QCOMPARE(tool->chosen(), 0);
    QTest::keyClick(&vp, Qt::Key_Delete);
    QApplication::processEvents();
    QVERIFY(m.document().find(plan));
    QCOMPARE(piles(m, plan).at("at").size(), std::size_t(0));
    QCOMPARE(m.history().undoCount(), steps + 3);
    // Each one back with one undo.
    // Ctrl+Z: the action the shortcut triggers (the test's window may not be in front, where a key reaches it).
    QAction* undo = nullptr;
    for (QAction* x : w.findChildren<QAction*>())
      if (x->shortcut() == QKeySequence(QKeySequence::Undo)) undo = x;
    QVERIFY(undo);
    undo->trigger();
    QApplication::processEvents();
    QCOMPARE(piles(m, plan).at("at").size(), std::size_t(1));
    QCOMPARE(table->rowCount(), 1);  // the panel follows the undo
    undo->trigger();
    QCOMPARE(piles(m, plan)["at"][0][0].get<double>(), 0.0);
    undo->trigger();
    QCOMPARE(piles(m, plan).at("at").size(), std::size_t(0));
    // A click where no concrete is: refused, nothing changed.
    const auto before = m.history().undoCount();
    click(&vp, vp.toWidget(gp_Pnt(-3 * M, -3 * M, 0)));
    QCOMPARE(m.history().undoCount(), before);
    QVERIFY2(w.lastError().contains(QStringLiteral("コンクリートがありません")), qPrintable(w.lastError()));
    // The 削除 action (what the Delete key triggers with the window in front): the chosen pile, never the plan.
    click(&vp, vp.toWidget(a));
    QCOMPARE(piles(m, plan).at("at").size(), std::size_t(1));
    click(&vp, vp.toWidget(a));
    QCOMPARE(tool->chosen(), 0);
    QAction* erase = nullptr;
    for (QAction* x : w.findChildren<QAction*>())
      if (x->shortcut() == QKeySequence(QKeySequence::Delete)) erase = x;
    QVERIFY(erase);
    erase->trigger();
    QVERIFY(m.document().find(plan));
    QCOMPARE(piles(m, plan).at("at").size(), std::size_t(0));
    // "X, Y" typed and Enter: a pile there.
    w.measurementBox()->setText(QStringLiteral("%1, %2").arg(4 * M).arg(3 * M));
    QTest::keyClick(w.measurementBox(), Qt::Key_Return);
    now = piles(m, plan);
    QVERIFY2(now.at("at").size() == 1 && std::abs(now["at"][0][1].get<double>() - 3 * M) < 1e-6,
             qPrintable(QString::fromStdString(now.dump()) + w.lastError()));
  }

  // The foundation dialog's 杭 row, the 仕様 tab, typed places and lengths, the count and the 照合 rows.
  void specCountAndRowsFromThePanel() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string plan = house(api, m, "strip");
    w.setSelection({plan});
    QString row;
    whenDialog(&w, QStringLiteral("foundationDialog"), [&](QDialog* dialog) {
      row = dialog->findChild<QLabel*>(QStringLiteral("foundationPilesSummary"))->text();
      dialog->findChild<QPushButton*>(QStringLiteral("foundationPilesOpen"))->click();
    });
    w.findChild<QAction*>(QStringLiteral("foundationAction"))->trigger();
    QTRY_VERIFY(w.findChild<QDockWidget*>(QStringLiteral("foundationPilesDock")));
    QVERIFY2(row.contains(QStringLiteral("杭なし")), qPrintable(row));
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("foundationPilesDock"));
    QTRY_VERIFY(dock->isVisible());
    QCOMPARE(dock->findChild<QComboBox*>(QStringLiteral("foundationPilesPlan"))->currentData().toString(), QString::fromStdString(plan));
    // The spec: every field there, empty = 未入力.
    auto* pipe = dock->findChild<QLineEdit*>(QStringLiteral("pileSpec_pipe_d"));
    QVERIFY(pipe && pipe->text().isEmpty() && pipe->placeholderText() == QStringLiteral("未入力"));
    auto* install = dock->findChild<QComboBox*>(QStringLiteral("pileSpec_install"));
    QVERIFY(install);
    QCOMPARE(install->currentText(), QStringLiteral("未入力"));
    pipe->setText(QStringLiteral("114.3"));
    dock->findChild<QLineEdit*>(QStringLiteral("pileSpec_length"))->setText(QStringLiteral("4000"));
    dock->findChild<QLineEdit*>(QStringLiteral("pileSpec_count_spec"))->setText(QStringLiteral("2"));
    dock->findChild<QLineEdit*>(QStringLiteral("pileSpec_source"))->setText(QStringLiteral("テストの杭の図"));
    install->setCurrentIndex(install->findData(QStringLiteral("rotary")));
    const auto steps = m.history().undoCount();
    dock->findChild<QPushButton*>(QStringLiteral("foundationPilesApplySpec"))->click();
    QVERIFY2(m.history().undoCount() == steps + 1, qPrintable(w.lastError()));
    json spec = piles(m, plan).at("spec");
    QCOMPARE(spec.at("pipe_d").get<double>(), 114.3);
    QCOMPARE(spec.at("install").get<std::string>(), std::string("rotary"));
    QCOMPARE(spec.at("count_spec").get<int>(), 2);
    QVERIFY(!spec.contains("pipe_t"));  // not given: 未入力, never filled in
    // Typed places: one, then the count is 要確認; two: 一致.
    auto* count = dock->findChild<QLabel*>(QStringLiteral("foundationPilesCount"));
    auto put = [&](double x, double y) {
      dock->findChild<QLineEdit*>(QStringLiteral("foundationPilesAddX"))->setText(QString::number(x));
      dock->findChild<QLineEdit*>(QStringLiteral("foundationPilesAddY"))->setText(QString::number(y));
      dock->findChild<QPushButton*>(QStringLiteral("foundationPilesAdd"))->click();
    };
    put(0, 0);
    QVERIFY2(count->text().contains(QStringLiteral("要確認")), qPrintable(count->text() + w.lastError()));
    put(4 * M, 3 * M);
    QVERIFY2(count->text().contains(QStringLiteral("一致")), qPrintable(count->text()));
    QCOMPARE(m.history().undoCount(), steps + 3);
    // The table: X typed moves the pile; a length of its own; both one undo each.
    auto* table = dock->findChild<QTableWidget*>(QStringLiteral("foundationPilesTable"));
    QCOMPARE(table->rowCount(), 2);
    table->item(0, 2)->setText(QString::number(2 * M));
    QCOMPARE(piles(m, plan)["at"][0][0].get<double>(), 2 * M);
    table->item(1, 4)->setText(QStringLiteral("5500"));
    QCOMPARE(piles(m, plan)["at"][1]["length"].get<double>(), 5500.0);
    QCOMPARE(m.history().undoCount(), steps + 5);
    // The 照合 rows are there.
    auto* checks = dock->findChild<QTableWidget*>(QStringLiteral("foundationPilesChecks"));
    QVERIFY(checks->rowCount() > 0);
    // A field emptied goes back to 未入力.
    pipe->setText(QString());
    dock->findChild<QPushButton*>(QStringLiteral("foundationPilesApplySpec"))->click();
    QVERIFY(!piles(m, plan).at("spec").contains("pipe_d"));
    // The foundation dialog's row says it now.
    QString again;
    whenDialog(&w, QStringLiteral("foundationDialog"), [&](QDialog* dialog) {
      again = dialog->findChild<QLabel*>(QStringLiteral("foundationPilesSummary"))->text();
      dialog->reject();
    });
    w.setSelection({plan});
    w.findChild<QAction*>(QStringLiteral("foundationAction"))->trigger();
    QVERIFY2(again.contains(QStringLiteral("杭 2 本（図書 2 本）")), qPrintable(again));
  }

  // Lane ifix (pile3 の聞く事 2・5): the 杭 button on the architecture toolbar opens the panel with the tool on; the
  // candidates are the stems' crossings, the grid's crossings only with the panel's second check.
  void toolbarButtonAndGridCheck() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string plan = house(api, m, "mat");
    auto* button = w.findChild<QAction*>(QStringLiteral("architecturePileAction"));
    QVERIFY(button);
    button->trigger();
    QApplication::processEvents();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("foundationPilesDock"));
    QVERIFY(dock && dock->isVisible());
    QVERIFY(button->isChecked());
    app::PileTool* tool = w.pileTool();
    QCOMPARE(QString::fromStdString(tool->plan()), QString::fromStdString(plan));
    const auto stems = tool->candidatePoints().size();
    QVERIFY(stems >= 4);
    auto* grid = dock->findChild<QCheckBox*>(QStringLiteral("foundationPilesGridCandidates"));
    QVERIFY(grid);
    QVERIFY(!grid->isChecked());
    grid->setChecked(true);
    QApplication::processEvents();
    QVERIFY2(tool->candidatePoints().size() > stems,
             qPrintable(QStringLiteral("%1 → %2").arg(stems).arg(tool->candidatePoints().size())));
    auto* text = dock->findChild<QLabel*>(QStringLiteral("foundationPilesCandidateText"));
    QVERIFY(text && text->text().contains(QStringLiteral("通り芯の交点")));
    grid->setChecked(false);
    QApplication::processEvents();
    QCOMPARE(tool->candidatePoints().size(), stems);
  }

  // The right-click menu on a foundation has the piles' entry.
  void rightClickOnAFoundation() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string plan = house(api, m, "mat");
    w.setSelection({plan});
    QMenu* menu = w.buildContextMenu(QPoint(2, 2));
    auto* entry = menu->findChild<QAction*>(QStringLiteral("contextFoundationPilesAction"));
    QVERIFY(entry);
    entry->trigger();
    QApplication::processEvents();
    QVERIFY(w.findChild<QDockWidget*>(QStringLiteral("foundationPilesDock")));
    QCOMPARE(QString::fromStdString(w.pileTool()->plan()), QString::fromStdString(plan));
    delete menu;
  }
};

QTEST_MAIN(Pile3Gui)
#include "test_pile3_gui.moc"
