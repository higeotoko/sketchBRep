// Lane guispeed1 (docs/lanes/guispeed1.md): what the screen keeps from before is never shown once it is old, and a long wait is
// said on the screen, with a way out.
//  - The plan of a storey and back to 3D: the walls' fittings come back only as they are now; a plan set in one go is that set in two.
//  - The lists and checks worked out before their window opens (WorkedAhead.h): the answers of the model as it is now, after an
//    edit, an undo, a setting; again at once while nothing changed; stopped by 中止, whole the next time.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QProgressDialog>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <nlohmann/json.hpp>

#include "LeftJobs.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "WindowsAhead.h"
#include "WorkedAhead.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StructuralChain.h"

using namespace sbr;
using json = nlohmann::json;
using app::Viewport;

namespace {
void settle() {
  for (int i = 0; i < 3; ++i) QApplication::processEvents();
}
json call(doc::Modeler& m, const std::string& command, const json& args) {
  api::CommandApi api{m};
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 300).c_str());
  return r.value("result", json::object());
}
// What a view shows of its walls and openings.
QStringList told(const Viewport& vp) {
  QStringList out{QStringLiteral("fittings %1").arg(vp.fittingSolidCount()), QStringLiteral("lines %1").arg(vp.wallOutlineEdgeCount()),
                  QStringLiteral("symbols %1").arg(vp.openingSymbolEdgeCount())};
  for (const QString& t : vp.openingTagTexts()) out << t;
  return out;
}
struct House {
  std::string south, east, lone, box;
};
House build(doc::Modeler& m) {
  House h;
  m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}});
  const auto walls = call(m, "create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}})["ids"];
  h.south = walls[0], h.east = walls[1];
  call(m, "place_openings", {{"host", h.south}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
  call(m, "set_opening_fittings", {{"host", h.south}, {"fitting", {{"type", "sliding_double"}}}});
  call(m, "place_openings", {{"host", h.east}, {"face_normal", {1, 0, 0}}, {"count", 1}, {"width", 900}, {"height", 2100}, {"sill", 0}});
  call(m, "set_opening_fittings", {{"host", h.east}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "in"}}}});
  h.lone = call(m, "create_wall", {{"points", {{0, 12000}, {4000, 12000}}}, {"thickness", 120}, {"height", 2400}})["ids"][0];
  call(m, "place_openings", {{"host", h.lone}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1200}, {"height", 1000}, {"sill", 900}});
  call(m, "set_opening_fittings", {{"host", h.lone}, {"fitting", {{"type", "sliding_double"}}}});
  call(m, "create_wall", {{"points", {{0, 0}, {8000, 0}}}, {"thickness", 200}, {"height", 2800}, {"base", 3000}});
  h.box = call(m, "create_box", {{"origin", {3000, 2000, 0}}, {"width", 800}, {"depth", 600}, {"height", 900}})["id"];
  return h;
}
struct Ahead {  // worked out ahead from the first thing on
  Ahead() { app::setWorkedAheadFrom(1); }
  ~Ahead() { app::setWorkedAheadFrom(301), app::waitForLeftJobs(); }
};
bool sameTable(const draw::Table& a, const draw::Table& b) { return a.title == b.title && a.headers == b.headers && a.rows == b.rows && a.notes == b.notes; }
}  // namespace

class GuiSpeed1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aPlanAndBackShowsTheWallsAsTheyAreNow() {
    app::MainWindow w;
    w.resize(1100, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    auto& vp = w.viewport();
    const House h = build(m);
    vp.syncNow();
    settle();
    const auto plan = [&](double floor) {
      w.showPlanAt(floor, floor > 0 ? QStringLiteral("2FL") : QStringLiteral("1FL"));
      vp.syncNow();
      settle();
    };
    const auto back = [&] {
      vp.unlockView();
      vp.syncNow();
      settle();
    };
    // The same house opened new in another window: what must be shown, with nothing from before.
    QTemporaryDir dir;
    int n = 0;
    const auto afresh = [&](std::optional<double> floor) {
      const QString path = dir.filePath(QStringLiteral("house%1.sbr").arg(++n));
      call(m, "save", {{"replace", true}, {"path", path.toStdString()}});
      app::MainWindow other;
      other.resize(1100, 800);
      other.show();
      if (!QTest::qWaitForWindowExposed(&other) || !other.openFile(path)) return QStringList{QStringLiteral("not opened")};
      if (floor) other.showPlanAt(*floor, *floor > 0 ? QStringLiteral("2FL") : QStringLiteral("1FL"));
      other.viewport().syncNow();
      settle();
      return told(other.viewport());
    };
    const std::size_t solids = vp.fittingSolidCount();
    std::uint64_t builds = vp.fittingWallBuilds();
    QVERIFY(solids > 0);

    // Nothing changed meanwhile: the same fittings, none made again; none of them in the plan.
    plan(0);
    QCOMPARE(vp.fittingSolidCount(), std::size_t(0));
    QCOMPARE(told(vp), afresh(0.0));
    back();
    QCOMPARE(vp.fittingSolidCount(), solids);
    QCOMPARE(vp.fittingWallBuilds(), builds);

    // The plans one after the other: each wall cut once for each height.
    plan(0);
    plan(3000);
    const QStringList upper = told(vp);
    const std::uint64_t sections = vp.wallSections();
    plan(0);
    plan(3000);
    QCOMPARE(vp.wallSections(), sections);
    QCOMPARE(told(vp), upper);
    QCOMPARE(told(vp), afresh(3000.0));

    // A wall moved while the plan of the other storey is shown: cut again when its own comes.
    QVERIFY(m.move({h.lone}, gp_Vec(500, 0, 0)));
    vp.syncNow();
    settle();
    plan(0);
    QVERIFY(vp.wallSections() > sections);
    QCOMPARE(told(vp), afresh(0.0));
    // And its fittings in 3D: those of the wall where it stands now.
    back();
    QCOMPARE(vp.fittingWallBuilds(), builds + 1);
    QCOMPARE(told(vp), afresh(std::nullopt));

    // In the plan: a fitting changed, an opening taken away, a wall deleted, undone.
    builds = vp.fittingWallBuilds();
    plan(0);
    call(m, "set_opening_fittings", {{"host", h.south}, {"fitting", {{"type", "projected"}}}});
    back();
    QCOMPARE(vp.fittingWallBuilds(), builds + 1);
    QCOMPARE(told(vp), afresh(std::nullopt));
    plan(0);
    QVERIFY(m.removeOpenings(h.south, {1}));
    back();
    QCOMPARE(told(vp), afresh(std::nullopt));
    plan(0);
    QVERIFY(m.remove({h.lone}));
    back();
    QCOMPARE(told(vp), afresh(std::nullopt));
    plan(0);
    QVERIFY(m.undo());
    QVERIFY(m.undo());
    back();
    QCOMPARE(told(vp), afresh(std::nullopt));

    // What the wall is (its side out tells where a cover goes) changed, and nothing of its shape: made again.
    builds = vp.fittingWallBuilds();
    QVERIFY(m.setAttribute({h.lone}, "wall_type", "exterior"));
    vp.syncNow();
    settle();
    QCOMPARE(vp.fittingWallBuilds(), builds + 1);

    // A wall hidden in 3D and shown again: its fittings go and come, not made again.
    builds = vp.fittingWallBuilds();
    const std::size_t all = vp.fittingSolidCount();
    QVERIFY(m.setVisible(h.lone, false));
    vp.syncNow();
    settle();
    QVERIFY(vp.fittingSolidCount() < all);
    QVERIFY(m.setVisible(h.lone, true));
    vp.syncNow();
    settle();
    QCOMPARE(vp.fittingSolidCount(), all);
    QCOMPARE(vp.fittingWallBuilds(), builds);
  }

  void aPlanSetInOneGoIsThatSetInTwo() {
    app::MainWindow w;
    w.resize(1100, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    auto& vp = w.viewport();
    const House h = build(m);
    vp.syncNow();
    settle();
    const auto state = [&] {
      settle();
      QStringList out = told(vp);
      for (const doc::Object& o : m.document().objects())
        out << QString::fromStdString(o.id.substr(0, 8)) + (vp.isDisplayed(o.id) ? QStringLiteral(" shown") : QStringLiteral(" not"))
            << QString::number(vp.shownTransparency(o.id).value_or(-1.0));
      return out;
    };
    for (const auto& [cut, floor] : {std::pair{1100.0, 0.0}, std::pair{4100.0, 3000.0}, std::pair{1100.0, 0.0}}) {
      vp.setPlan(std::nullopt, std::nullopt);
      vp.setPlanCut(cut);
      vp.setPlanFloor(floor);
      const QStringList two = state();
      QCOMPARE(vp.planCut(), std::optional<double>(cut));
      QCOMPARE(vp.planFloor(), std::optional<double>(floor));
      vp.setPlan(std::nullopt, std::nullopt);
      QVERIFY(!vp.planCut() && !vp.planFloor());
      vp.setPlan(cut, floor);
      QCOMPARE(state(), two);
    }
    vp.setPlanCut(std::nullopt);  // the storeys below come back with it
    QVERIFY(!vp.planFloor());
    QVERIFY(vp.isDisplayed(h.box));
  }

  void theViewIsDrawnOnceForAPlan() {
    app::MainWindow w;
    w.resize(1100, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    build(w.modeler());
    w.viewport().syncNow();
    QTest::qWait(300);
    // The camera turned: nothing drawn on the way (OCCT drew at each change of it), once after.
    const int before = w.viewport().drawn().times;
    w.viewport().setStandardView(Viewport::StandardView::Front);
    QCOMPARE(w.viewport().drawn().times, before);
    w.viewport().repaint();
    QVERIFY(w.viewport().drawn().times > before);
  }

  void theListsAreThoseOfTheModelAsItIs() {
    const Ahead ahead;
    app::MainWindow w;
    auto& m = w.modeler();
    const House h = build(m);
    const auto right = [&](const char* when) {
      const auto read = app::schedulesAhead(&w, m.document());
      const auto members = app::memberChecksAhead(&w, m.document());
      const auto marks = app::diagnosticsAhead(&w, m.document());
      if (!read || !members || !marks) return QStringLiteral("%1: stopped").arg(QLatin1String(when));
      const doc::Document afresh(m.document());
      for (int which = 3; which <= 19; ++which)
        if (!sameTable(app::keptScheduleTable(*read, which), doc::scheduleTable(afresh, which))) return QStringLiteral("%1: table %2").arg(QLatin1String(when)).arg(which);
      const auto a = doc::openingSchedule(*read).rows, b = doc::openingSchedule(afresh).rows;
      if (a.size() != b.size()) return QStringLiteral("%1: openings").arg(QLatin1String(when));
      for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].mark != b[i].mark || a[i].width != b[i].width || a[i].center.Distance(b[i].center) > 0) return QStringLiteral("%1: opening %2").arg(QLatin1String(when)).arg(i);
      if (app::keptMemberChecks(*members) != doc::chainAnswer(afresh, "members")) return QStringLiteral("%1: members").arg(QLatin1String(when));
      const auto kept = app::keptDiagnostics(*marks), made = construction::structuralDiagnostics(afresh);
      if (kept.ok() != made.ok() || (kept && *kept != *made)) return QStringLiteral("%1: diagnostics").arg(QLatin1String(when));
      return QString();
    };
    QCOMPARE(right("first"), QString());
    const std::uint64_t times = app::workedAheadTimes();
    const auto one = app::schedulesAhead(&w, m.document());
    QCOMPARE(right("again"), QString());
    QCOMPARE(app::workedAheadTimes(), times);  // nothing changed: nothing worked out
    QVERIFY(one.get() != &m.document());
    QVERIFY(m.setOpeningSize(h.south, {std::size_t(1)}, 1200, 1100));
    QCOMPARE(right("an opening's size"), QString());
    QVERIFY(app::workedAheadTimes() > times);
    QVERIFY(app::schedulesAhead(&w, m.document()) != one);
    QVERIFY(m.undo());
    QCOMPARE(right("undone"), QString());
    QVERIFY(m.redo());
    QCOMPARE(right("done again"), QString());
    QVERIFY(m.remove({h.lone}));
    QCOMPARE(right("a wall deleted"), QString());
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 2900}}));
    QCOMPARE(right("the levels"), QString());
    QVERIFY(m.setMemberCheck(*doc::memberCheckText(m.document(), R"({"snow":{"region":"general","depth_cm":30,"source":"x"}})")));
    QCOMPARE(right("an input"), QString());

    // Another file in the same window.
    m.newDocument();
    build(m);
    QCOMPARE(right("another model"), QString());

    // The window itself: the row of an opening changed.
    const auto widths = [&] {
      QStringList out;
      QTimer::singleShot(0, [&] {
        auto* d = QApplication::activeModalWidget();
        if (auto* t = d ? d->findChild<QTableWidget*>(QStringLiteral("openingRowsTable")) : nullptr)
          for (int r = 0; r < t->rowCount(); ++r) out << t->item(r, 3)->text();
        if (auto* dialog = qobject_cast<QDialog*>(d)) dialog->reject();
      });
      w.findChild<QAction*>(QStringLiteral("schedulesAction"))->trigger();
      return out;
    };
    app::schedulesAhead(&w, m.document());  // (so that no wait comes before the window)
    const QStringList first = widths();
    QVERIFY(!first.isEmpty());
    const auto south = doc::openingSchedule(m.document()).rows.front();
    QVERIFY(m.setOpeningSize(south.host, {std::size_t(1)}, 750, 1100));
    app::schedulesAhead(&w, m.document());
    const QStringList then = widths();
    QVERIFY(then != first);
    QVERIFY(then.filter(QStringLiteral("750")).size() > first.filter(QStringLiteral("750")).size());
  }

  void aLongWaitIsSaidAndCanBeStopped() {
    const Ahead ahead;
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const House h = build(m);
    std::atomic<int> steps{0};
    const auto slow = [&steps](const doc::Document& d) {
      for (int i = 0; i < 60; ++i)
        d.kept<int>("slow step " + std::to_string(i), [&] {
          QThread::msleep(25);
          return ++steps;
        });
    };
    // Said, with its words; whole when it is left to end.
    QString words;
    QTimer look;
    bool stop = false;
    connect(&look, &QTimer::timeout, [&] {
      if (auto* wait = qobject_cast<QProgressDialog*>(QApplication::activeModalWidget())) {
        words = wait->labelText();
        if (stop) wait->findChild<QPushButton*>()->click();  // 中止
      }
    });
    look.start(20);
    const auto whole = app::workedAhead(&w, m.document(), "slow", QStringLiteral("数えています…"), slow);
    QVERIFY(whole);
    QCOMPARE(words, QStringLiteral("数えています…"));
    QCOMPARE(steps.load(), 60);
    QVERIFY(!QApplication::activeModalWidget());

    // Stopped: nothing given, back soon; asked again, all of it is worked out, on another copy.
    QVERIFY(m.move({h.box}, gp_Vec(10, 0, 0)));
    stop = true;
    steps = 0;
    QElapsedTimer t;
    t.start();
    QVERIFY(!app::workedAhead(&w, m.document(), "slow", QStringLiteral("数えています…"), slow));
    QVERIFY2(t.elapsed() < 1200, qPrintable(QString::number(t.elapsed())));
    app::waitForLeftJobs();
    QVERIFY(steps.load() < 60);
    stop = false;
    steps = 0;
    const auto again = app::workedAhead(&w, m.document(), "slow", QStringLiteral("数えています…"), slow);
    QVERIFY(again);
    QCOMPARE(steps.load(), 60);

    // The model changed while it was worked out (another program at the API): what is given is of the model as it is.
    QTimer::singleShot(600, [&] { m.move({h.box}, gp_Vec(10, 0, 0)); });
    QVERIFY(m.move({h.box}, gp_Vec(10, 0, 0)));
    const auto last = app::workedAhead(&w, m.document(), "slow", QStringLiteral("数えています…"), slow);
    QVERIFY(last);
    QCOMPARE(last->sequence(), m.document().sequence());

    // A small model as before: the document itself, nothing asked ahead.
    app::setWorkedAheadFrom(301);
    const std::uint64_t times = app::workedAheadTimes();
    QCOMPARE(app::workedAhead(&w, m.document(), "slow", QString(), slow).get(), &m.document());
    QCOMPARE(app::workedAheadTimes(), times);
  }
};

QTEST_MAIN(GuiSpeed1Gui)
#include "test_guispeed1_gui.moc"
