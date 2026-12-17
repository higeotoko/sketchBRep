// docs/lanes/fixtures.md: the toolbar's 「水回り」 lists the kinds with their sizes; choosing リデア 1616 and clicking in the
// bath room puts the unit bath filling the room (one undo step, its check in the status); the properties choose the size
// again (1620: the room falls short, said there), turn it 90° and put it again in the room.
#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QStandardPaths>
#include <QToolButton>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Mep.h"
using namespace sbr;
using json = nlohmann::json;
namespace {
void clickAt(QWidget* w, const QPoint& pos) {
  for (auto [type, button, buttons] : {std::tuple{QEvent::MouseMove, Qt::NoButton, Qt::MouseButtons(Qt::NoButton)},
                                       std::tuple{QEvent::MouseButtonPress, Qt::LeftButton, Qt::MouseButtons(Qt::LeftButton)},
                                       std::tuple{QEvent::MouseButtonRelease, Qt::LeftButton, Qt::MouseButtons(Qt::NoButton)}}) {
    QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
    QApplication::sendEvent(w, &event);
  }
  QTest::qWait(20);
}
}  // namespace
class FixturesGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void placeAUnitBathAndChooseItsSizeAgain() {
    app::MainWindow w;
    w.resize(1280, 860);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_wall", {{"points", {{1820, 0}, {1820, 3640}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_wall", {{"points", {{0, 1820}, {1820, 1820}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_slab", {{"outline", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}}}, {"top", 0}, {"thickness", 200}});
    ok("create_room", {{"at", {900, 900}}, {"name", "浴室"}});
    auto* vp = &w.viewport();
    doc::CameraState cam;
    cam.eye = {1820, 1820, 12000};
    cam.target = {1820, 1820, 0};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = 8000;
    vp->restoreCamera(cam);
    QTest::qWait(50);
    vp->lockView(app::Viewport::StandardView::Top);
    vp->setWorkOffset(0);

    // The toolbar: 水回り ▼ › ユニットバス › リデア 1616.
    auto* button = w.findChild<QToolButton*>(QStringLiteral("architectureFixture"));
    QVERIFY(button && button->menu());
    auto* baths = button->menu()->findChild<QMenu*>(QStringLiteral("fixtureKind_unit_bath"));
    QVERIFY(baths);
    QAction* size = nullptr;
    QStringList texts;
    for (QAction* a : baths->actions()) {
      texts << a->text();
      if (a->objectName() == QStringLiteral("fixtureProduct_lidea-1616")) size = a;
    }
    QVERIFY2(size, qPrintable(texts.join(QStringLiteral(" / "))));
    QVERIFY2(size->text().contains(QStringLiteral("据付 1670×1670")), qPrintable(size->text()));
    QVERIFY(button->menu()->findChild<QMenu*>(QStringLiteral("fixtureKind_toilet")));
    QVERIFY(button->menu()->findChild<QMenu*>(QStringLiteral("fixtureKind_laundry_pan")));
    size->trigger();
    QVERIFY2(w.statusText().contains(QStringLiteral("浴室の室の中をクリック")), qPrintable(w.statusText()));

    // A click in the bath room: one undo step, the bath in the room's middle, its check said.
    vp->syncNow();
    QTest::qWait(50);
    const int steps = m.history().undoCount();
    clickAt(vp, vp->toWidget(gp_Pnt(700, 300, 0)));
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    auto fixtures = doc::fixturesIn(m.document());
    QCOMPARE(fixtures.size(), std::size_t(1));
    QCOMPARE(QString::fromStdString(fixtures.front().productId), QStringLiteral("lidea-1616"));
    QVERIFY(std::abs(fixtures.front().position.X() - 910) < 1 && std::abs(fixtures.front().position.Y() - 910) < 1);
    QVERIFY2(w.statusText().contains(QStringLiteral("参考値内")), qPrintable(w.statusText()));
    const doc::ObjectId id = fixtures.front().id;

    // The properties: another size (1620: the room falls short), said under it.
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({id});
    QApplication::processEvents();
    auto* product = w.findChild<QComboBox*>(QStringLiteral("fixtureProduct"));
    QVERIFY(product);
    const int at = product->findData(QStringLiteral("lidea-1620"));
    QVERIFY(at >= 0);
    product->setCurrentIndex(at);
    emit product->activated(at);
    QTest::qWait(50);
    QApplication::processEvents();
    QCOMPARE(QString::fromStdString(doc::fixturesIn(m.document()).front().productId), QStringLiteral("lidea-1620"));
    w.setSelection({id});
    QApplication::processEvents();
    auto* about = w.findChild<QLabel*>(QStringLiteral("fixtureAbout"));
    QVERIFY(about);
    QVERIFY2(about->text().contains(QStringLiteral("要確認")) && about->text().contains(QStringLiteral("ヨ-PU87A-7")),
             qPrintable(about->text()));
    if (const QByteArray png = qgetenv("SBR_FIXTURE_PNG"); !png.isEmpty()) w.grab().save(QString::fromLocal8Bit(png));

    // 90° turned, then put again in the room: the room's way again.
    const gp_Dir before = doc::fixturesIn(m.document()).front().front;
    auto* turn = w.findChild<QPushButton*>(QStringLiteral("fixtureTurn"));
    QVERIFY(turn);
    turn->click();
    QTest::qWait(50);
    QApplication::processEvents();
    const gp_Dir turned = doc::fixturesIn(m.document()).front().front;
    QVERIFY(std::abs(turned.X() + before.Y()) < 1e-6 && std::abs(turned.Y() - before.X()) < 1e-6);
    w.setSelection({id});
    QApplication::processEvents();
    auto* refit = w.findChild<QPushButton*>(QStringLiteral("fixtureRefit"));
    QVERIFY(refit);
    refit->click();
    QTest::qWait(50);
    QApplication::processEvents();
    QVERIFY2(w.statusText().contains(QStringLiteral("置き直しました")), qPrintable(w.statusText()));
  }
  // Lane mep1 (docs/lanes/mep1.md): the toolbar's 「設備」 lists the services' points by system; choosing 分電盤 and clicking
  // puts one (one undo step) at FL+1800; a toilet drains to the nearest 汚水ます by itself, and its properties choose
  // another basin (one undo step); the 機器 menu no longer lists the services' points.
  void servicesPointsAndAFixturesDrain() {
    app::MainWindow w;
    w.resize(1280, 860);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_slab", {{"outline", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}}}, {"top", 0}, {"thickness", 200}});
    ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {-600, 300}}, {"name", "No.1"}},
                                         {{"kind", "sewage_basin"}, {"at", {4200, 3400}}, {"name", "No.2"}}}},
                             {"source", "test"}});
    const std::string toilet = ok("place_fixture", {{"product", "amage-tank"}, {"position", {600, 500, 0}}})["id"];
    auto* vp = &w.viewport();
    doc::CameraState cam;
    cam.eye = {1820, 1820, 12000};
    cam.target = {1820, 1820, 0};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = 8000;
    vp->restoreCamera(cam);
    QTest::qWait(50);
    vp->lockView(app::Viewport::StandardView::Top);
    vp->setWorkOffset(0);

    auto* devices = w.findChild<QToolButton*>(QStringLiteral("architectureDevice"));
    QVERIFY(devices && devices->menu());
    for (QAction* a : devices->menu()->actions())
      QVERIFY2(!a->objectName().contains(QStringLiteral("distribution_board")), qPrintable(a->objectName()));
    auto* services = w.findChild<QToolButton*>(QStringLiteral("architectureServices"));
    QVERIFY(services && services->menu());
    QAction* board = nullptr;
    for (QAction* a : services->menu()->actions())
      if (a->objectName() == QStringLiteral("serviceKind_distribution_board")) board = a;
    QVERIFY(board);
    QVERIFY(services->menu()->findChild<QAction*>(QStringLiteral("plumbingDialogAction")));
    board->trigger();
    vp->syncNow();
    QTest::qWait(50);
    const int steps = m.history().undoCount();
    clickAt(vp, vp->toWidget(gp_Pnt(3000, 3000, 0)));
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto placed = doc::Modeler::devicesIn(m.document());
    QCOMPARE(placed.size(), std::size_t(1));
    QCOMPARE(QString::fromStdString(placed.front().kind), QStringLiteral("distribution_board"));
    QVERIFY(std::abs(placed.front().position.Z() - 1800) < 1e-6);

    // The toilet drains to No.1 (nearest) by itself; the properties choose No.2.
    QCOMPARE(QString::fromStdString(doc::fixturePlumbing(m.document()).front().drain.key), QStringLiteral("basin:1"));
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({toilet});
    QApplication::processEvents();
    auto* drain = w.findChild<QComboBox*>(QStringLiteral("fixtureDrainTo"));
    QVERIFY(drain);
    QVERIFY2(drain->itemText(0).contains(QStringLiteral("汚水ます No.1")), qPrintable(drain->itemText(0)));
    const int at = drain->findData(QStringLiteral("basin:2"));
    QVERIFY(at >= 0);
    const int before = m.history().undoCount();
    drain->setCurrentIndex(at);
    emit drain->activated(at);
    QTest::qWait(50);
    QApplication::processEvents();
    QCOMPARE(m.history().undoCount(), before + 1);
    QCOMPARE(QString::fromStdString(doc::fixturePlumbing(m.document()).front().drain.key), QStringLiteral("basin:2"));
    QVERIFY(m.undo());
    QCOMPARE(QString::fromStdString(doc::fixturePlumbing(m.document()).front().drain.key), QStringLiteral("basin:1"));

    // Lane mep1 段 2: 設備 ▸ 配管を引く ▸ 排水管: clicks from the toilet to No.1 and Enter: one run under the floor,
    // joined at both ends (one undo step); its slope typed in the properties; 経路の案を出す adds the app's runs (one step).
    QMenu* pipes = services->menu()->findChild<QMenu*>(QStringLiteral("pipeRunMenu"));
    QVERIFY(pipes);
    QAction* drainRun = nullptr;
    for (QAction* a : pipes->actions())
      if (a->objectName() == QStringLiteral("pipeRun_drain")) drainRun = a;
    QVERIFY(drainRun);
    drainRun->trigger();
    vp->syncNow();
    QTest::qWait(50);
    const int beforeRun = m.history().undoCount();
    clickAt(vp, vp->toWidget(gp_Pnt(600, 500, 0)));
    clickAt(vp, vp->toWidget(gp_Pnt(-600, 500, 0)));
    clickAt(vp, vp->toWidget(gp_Pnt(-600, 300, 0)));
    QTest::keyClick(vp, Qt::Key_Return);
    QTest::qWait(50);
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QCOMPARE(m.history().undoCount(), beforeRun + 1);
    auto runs = doc::pipeRunsIn(m.document());
    QCOMPARE(runs.size(), std::size_t(1));
    QCOMPARE(QString::fromStdString(runs.front().system), QStringLiteral("drain"));
    QCOMPARE(QString::fromStdString(runs.front().from), QString::fromStdString(toilet));
    QCOMPARE(QString::fromStdString(runs.front().to), QStringLiteral("basin:1"));
    QVERIFY(std::abs(runs.front().points.front().Z() + 300) < 1e-6);  // FL−300 under the lowest floor
    const doc::ObjectId run = runs.front().id;
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({run});
    QApplication::processEvents();
    auto* slope = w.findChild<QLineEdit*>(QStringLiteral("pipeRun_slope"));
    QVERIFY(slope);
    slope->setText(QStringLiteral("1/50"));
    emit slope->editingFinished();
    QTest::qWait(50);
    QApplication::processEvents();
    QCOMPARE(QString::fromStdString(doc::pipeRunsIn(m.document()).front().slope), QStringLiteral("1/50"));
    QAction* propose = services->menu()->findChild<QAction*>(QStringLiteral("proposePipeRoutesAction"));
    QVERIFY(propose);
    const int beforeProposal = m.history().undoCount();
    propose->trigger();
    QTest::qWait(50);
    QCOMPARE(m.history().undoCount(), beforeProposal + 1);
    QVERIFY(doc::pipeRunsIn(m.document()).size() > 1);  // the app's drain run and the person's
    QVERIFY(m.undo());
    QCOMPARE(doc::pipeRunsIn(m.document()).size(), std::size_t(1));
  }
};
QTEST_MAIN(FixturesGui)
#include "test_fixtures_gui.moc"
