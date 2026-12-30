// Lane detailrest2 (docs/lanes/detailrest2.md): 配筋・人通口's page of the places dug down: there only with one, the earth counted while
// typed, applied in one undo step and read back; an opening a stair goes through says so in the panel.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMouseEvent>
#include <QTableWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTimer>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Mep.h"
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
  static void whenDialog(QObject* owner, std::function<void(QDialog*)> step, const QString& name = QStringLiteral("foundationRebarDialog")) {
    auto* timer = new QTimer(owner);
    connect(timer, &QTimer::timeout, owner, [timer, step, name] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != name) return;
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
    QCOMPARE(pages, 2);  // nothing dug down: no page of it (its own two: 配筋・人通口, 隅・重ね・土間)
    const json outline = json::array({{3640, 0}, {5460, 0}, {5460, 3640}, {3640, 3640}});
    plan = ok(api, "generate_foundation", {{"replace", plan}, {"inputs", {{"deep_zones", json::array({{{"outline", outline}, {"depth", 600}}})}}}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
    const auto steps = m.history().undoCount();
    QString empty, half, typed, wrong, applied, again;
    int written = 0;
    whenDialog(&w, [&](QDialog* d) {
      auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("rebarPages"));
      pages = tabs->count();
      tabs->setCurrentIndex(2);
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
    QCOMPARE(pages, 3);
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

  // Moved with the mouse, a fixture takes its pipes along in one undo step; erased, the status bar tells of the pipes left.
  void aFixtureMovedByTheMouseTakesItsPipes() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    ok(api, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok(api, "create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok(api, "place_fixture", {{"product", "pf-6464"}, {"position", {1000, 2500, 0}}, {"front", {0, -1}}});
    const std::string pan = doc::fixturesIn(m.document()).front().id;
    ok(api, "set_pipe_run", {{"system", "drain"}, {"points", {{1000, 2500, 0}, {1000, 2500, -300}, {-900, 2500, -300}}}});
    auto& v = w.viewport();
    v.lockView(app::Viewport::StandardView::Top);
    v.setPlanCut(1100);
    v.fitAll();
    v.syncNow();
    QTest::qWait(50);
    w.setSelection({pan});
    w.activateTool(app::MainWindow::ToolId::Move);
    const auto steps = m.history().undoCount();
    const auto click = [&](const gp_Pnt& p) {
      const QPointF at = v.toWidget(p);
      QMouseEvent e(QEvent::MouseMove, at, v.mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(&v, &e);
      QTest::mouseClick(&v, Qt::LeftButton, {}, at.toPoint());
      QTest::qWait(QApplication::doubleClickInterval() + 20);
    };
    click(gp_Pnt(1000, 2500, 0));
    click(gp_Pnt(2000, 1500, 0));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const gp_Pnt now = doc::fixturesIn(m.document()).front().position;
    QVERIFY(now.Distance(gp_Pnt(1000, 2500, 0)) > 500);
    const auto run = [&] { return doc::pipeRunsIn(m.document()).front(); };
    QVERIFY(run().points.front().Distance(now) < 1.0);
    QVERIFY(run().points.back().Distance(gp_Pnt(-900, 2500, -300)) < 1.0);
    QVERIFY(m.undo());
    QVERIFY(run().points.front().Distance(gp_Pnt(1000, 2500, 0)) < 1.0);
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({pan});
    for (QAction* a : w.findChildren<QAction*>())
      if (a->shortcuts().contains(QKeySequence(QKeySequence::Delete)) && a->text() == QStringLiteral("削除")) {
        a->trigger();
        break;
      }
    QVERIFY2(w.statusText().contains(QStringLiteral("1 本残っています")), qPrintable(w.statusText()));
    QVERIFY(run().from.empty());
  }

  // The fields for what was 「未入力」 with nowhere to give it: in the windows of the 塀 and the 外構, and in a door's rows.
  void whatWasNotGivenHasItsFields() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    ok(api, "set_site_fences", {{"fences", {{{"points", {{0, 0}, {5000, 0}}}, {"structure", "reinforced_cb"}, {"wall_height_mm", 1200}, {"thickness_mm", 120}}}}});
    ok(api, "set_exterior_works", {{"works", {{{"kind", "gate_post"}, {"points", {{0, 500}, {900, 500}}}, {"thickness_mm", 150}, {"height_mm", 1400}},
                                              {{"kind", "tree"}, {"points", {{0, 900}}}}}}});
    const auto box = [](QDialog* d, const char* name) { return d->findChild<QDoubleSpinBox*>(QString::fromLatin1(name)); };
    QString open;
    whenDialog(&w, [&](QDialog* d) {
      open = box(d, "siteFenceFootingWidth")->text();
      box(d, "siteFenceFootingWidth")->setValue(400);
      box(d, "siteFenceButtressHeight")->setValue(1000);
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    }, QStringLiteral("siteFenceDialog"));
    w.findChild<QAction*>(QStringLiteral("siteFenceAction"))->trigger();
    QCOMPARE(open, QStringLiteral("未入力"));
    const json fences = json::parse(m.document().settings().siteFences);
    QCOMPARE(fences["fences"][0].value("footing_width_mm", 0.0), 400.0);
    QCOMPARE(fences["fences"][0].value("buttress_height_mm", 0.0), 1000.0);
    bool post = false, tree = true;
    whenDialog(&w, [&](QDialog* d) {
      post = !box(d, "exteriorFootingWidth")->isHidden();
      box(d, "exteriorFootingWidth")->setValue(450);
      box(d, "exteriorFootingDepth")->setValue(200);
      box(d, "exteriorEmbedment")->setValue(350);
      box(d, "exteriorBarDiameter")->setValue(13);
      box(d, "exteriorBarSpacing")->setValue(200);
      if (qEnvironmentVariableIsSet("SBR_SHOT2")) d->grab().save(qEnvironmentVariable("SBR_SHOT2"));
      d->findChild<QTableWidget*>(QStringLiteral("exteriorList"))->setCurrentCell(1, 0);
      tree = !box(d, "exteriorFootingWidth")->isHidden();
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    }, QStringLiteral("exteriorWorksDialog"));
    w.findChild<QAction*>(QStringLiteral("exteriorWorksAction"))->trigger();
    QVERIFY(post && !tree);  // a 門柱's only
    const json works = json::parse(m.document().settings().exteriorWorks);
    QCOMPARE(QString::fromStdString(works["works"][0].dump()),
             QString::fromStdString(json({{"kind", "gate_post"}, {"status", "new"}, {"points", {{0.0, 500.0}, {900.0, 500.0}}}, {"height_mm", 1400.0}, {"thickness_mm", 150.0},
                                          {"footing_width_mm", 450.0}, {"footing_depth_mm", 200.0}, {"embedment_mm", 350.0}, {"bar_diameter_mm", 13.0}, {"bar_spacing_mm", 200.0}}).dump()));
    // A door's frame.
    const std::string wall = ok(api, "create_wall", {{"points", {{0, 2000}, {3000, 2000}}}, {"type", "interior_board"}, {"height", 2700}}).at("ids").at(0);
    ok(api, "place_openings", {{"host", wall}, {"at", {1500, 2000, 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
    ok(api, "set_opening_fittings", {{"host", wall}, {"openings", {1}}, {"fitting", {{"type", "swing_single"}}}});
    w.setSelection({wall});
    const auto field = [&](const char* key) { return w.findChild<QDoubleSpinBox*>(QStringLiteral("opening_%1_1").arg(QLatin1String(key))); };
    const auto give = [&](const char* key, double v) {
      QTRY_VERIFY(field(key));
      field(key)->setValue(v);
      emit field(key)->editingFinished();
      QTest::qWait(400);  // (the panel is made again)
    };
    QTRY_VERIFY(field("frame_depth"));
    QVERIFY2(field("frame_depth")->text().contains(QStringLiteral("未入力")) && field("reveal")->text().contains(QStringLiteral("未入力")), qPrintable(field("reveal")->text()));
    give("frame_depth", 160);
    give("reveal", 0);  // flush: given
    const auto kept = [&] { return json::parse(m.document().find(wall)->attributes.at("opening_fittings")).begin().value(); };
    QCOMPARE(kept().value("frame_depth", 0.0), 160.0);
    QVERIFY(kept().contains("reveal"));
    give("frame_depth", 0);
    QVERIFY(!kept().contains("frame_depth"));
  }
};

QTEST_MAIN(DetailRest2Gui)
#include "test_detailrest2_gui.moc"
