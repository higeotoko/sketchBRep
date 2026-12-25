// Lane light1 (docs/lanes/light1.md): the toolbar's 「照明・電気」: an outlet put with a click goes to the wall (its height
// typed right after, one undo step in all), a row dragged; a room clicked shows its usual devices in a panel, outlined and
// not placed, a row left out and another's height changed, then put in one undo step; 「やめる」 leaves nothing.
#include <algorithm>
#include <QtTest/QtTest>
#include <QApplication>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QStandardPaths>
#include <QTableWidget>
#include <QToolButton>
#include <nlohmann/json.hpp>
#include "LightTool.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Switchboard.h"
using namespace sbr;
using json = nlohmann::json;
namespace {
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(w, &event);
}
void clickAt(QWidget* w, const QPoint& pos) {
  send(w, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
  send(w, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
}
void drag(QWidget* w, const QPoint& from, const QPoint& to) {
  send(w, QEvent::MouseMove, from, Qt::NoButton, Qt::NoButton);
  send(w, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
  for (int i = 1; i <= 5; ++i) send(w, QEvent::MouseMove, from + (to - from) * i / 5, Qt::NoButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
}
}  // namespace
class LightingGui : public QObject {
  Q_OBJECT
  static void house(app::MainWindow& w) {
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    QVERIFY(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 2900}}));
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 4550}, {0, 4550}, {0, 0}}}, {"thickness", 120}, {"height", 2600}});
    ok("create_wall", {{"points", {{4550, 0}, {4550, 4550}}}, {"thickness", 120}, {"height", 2600}});
    ok("place_openings", {{"at", {4550, 1390, 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
    ok("create_room", {{"at", {2000, 2000}}, {"name", "居間"}});
    ok("create_room", {{"at", {6000, 2000}}, {"name", "ホール"}});
    auto* vp = &w.viewport();
    doc::CameraState cam;
    cam.eye = {3640, 2275, 14000};
    cam.target = {3640, 2275, 0};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = 9000;
    vp->restoreCamera(cam);
    QTest::qWait(50);
    vp->lockView(app::Viewport::StandardView::Top);
    vp->setWorkOffset(0);
    vp->syncNow();
    QTest::qWait(50);
  }
  static QAction* entry(app::MainWindow& w, const char* name) {
    auto* button = w.findChild<QToolButton*>(QStringLiteral("architectureLighting"));
    if (!button || !button->menu()) return nullptr;
    for (QAction* a : button->menu()->actions())
      if (a->objectName() == QLatin1String(name)) return a;
    return nullptr;
  }
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void placeWithClicksADragAndANumberTyped() {
    app::MainWindow w;
    house(w);
    auto& m = w.modeler();
    auto* vp = &w.viewport();
    // Its own button beside 設備; not in the 機器 menu.
    auto* devices = w.findChild<QToolButton*>(QStringLiteral("architectureDevice"));
    QVERIFY(devices && devices->menu());
    for (QAction* a : devices->menu()->actions()) QVERIFY(!a->objectName().contains(QStringLiteral("outlet")));
    QAction* outlet = entry(w, "lightKind_outlet");
    QVERIFY(outlet);
    outlet->trigger();
    QVERIFY2(w.statusText().contains(QStringLiteral("壁の近くをクリック")), qPrintable(w.statusText()));
    const int steps = m.history().undoCount();
    clickAt(vp, vp->toWidget(gp_Pnt(350, 3000, 0)));
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    auto placed = doc::lightDevicesIn(m.document());
    QCOMPARE(placed.size(), std::size_t(1));
    QVERIFY2(std::abs(placed[0].position.X() - 60) < 1, qPrintable(QString::number(placed[0].position.X())));
    QVERIFY(std::abs(placed[0].position.Z() - 250) < 1 && placed[0].guide);
    // 1100 typed right after: the same outlet's height, no step of its own.
    w.lightTool()->applyMeasurement(QStringLiteral("１１００"));
    placed = doc::lightDevicesIn(m.document());
    QCOMPARE(placed.size(), std::size_t(1));
    QVERIFY(std::abs(placed[0].position.Z() - 1100) < 1 && !placed[0].guide);
    QCOMPARE(m.history().undoCount(), steps + 1);
    // The properties: its count and its make.
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({placed[0].id});
    QApplication::processEvents();
    auto* count = w.findChild<QDoubleSpinBox*>(QStringLiteral("lightCount"));
    QVERIFY(count);
    count->setValue(3);
    emit count->editingFinished();
    QTest::qWait(50);
    QCOMPARE(doc::lightDevicesIn(m.document())[0].count, 3);
    w.setSelection({placed[0].id});
    QApplication::processEvents();
    auto* product = w.findChild<QLineEdit*>(QStringLiteral("lightProduct"));
    QVERIFY(product);
    product->setText(QStringLiteral("ABC-1"));
    emit product->editingFinished();
    QTest::qWait(50);
    QCOMPARE(QString::fromStdString(doc::lightDevicesIn(m.document())[0].product), QStringLiteral("ABC-1"));

    // Downlights in a row: dragged (3 m: one about every 1,820), then 「4」 typed: four, still one step.
    entry(w, "lightKind_downlight")->trigger();
    const int beforeRow = m.history().undoCount();
    drag(vp, vp->toWidget(gp_Pnt(700, 2275, 0)), vp->toWidget(gp_Pnt(3700, 2275, 0)));
    const auto downlights = [&] {
      int n = 0;
      for (const auto& d : doc::lightDevicesIn(m.document())) n += d.kind == "downlight" ? 1 : 0;
      return n;
    };
    QCOMPARE(downlights(), 3);
    w.lightTool()->applyMeasurement(QStringLiteral("4"));
    QCOMPARE(downlights(), 4);
    QCOMPARE(m.history().undoCount(), beforeRow + 1);

    // A switch and the lights selected, joined from the menu: a letter.
    entry(w, "lightKind_switch")->trigger();
    clickAt(vp, vp->toWidget(gp_Pnt(4300, 3000, 0)));
    std::vector<doc::ObjectId> ids;
    for (const auto& d : doc::lightDevicesIn(m.document()))
      if (d.kind != "outlet") ids.push_back(d.id);
    QCOMPARE(ids.size(), std::size_t(5));
    w.setSelection(ids);
    entry(w, "lightLinkAction")->trigger();
    QVERIFY2(w.statusText().contains(QStringLiteral("「イ」")), qPrintable(w.statusText()));
    // The sheets in the set only when asked for.
    QCOMPARE(QString::fromStdString(doc::drawingChoices(m.document()).electricalPlans), QStringLiteral("off"));
    entry(w, "lightSheetsAction")->trigger();
    QCOMPARE(QString::fromStdString(doc::drawingChoices(m.document()).electricalPlans), QStringLiteral("on"));
  }

  // Lane refcompare5: the circuits: a start made, a breaker written in its cell, a light moved to another circuit.
  void theCircuitsAreMadeAndWritten() {
    app::MainWindow w;
    house(w);
    auto& m = w.modeler();
    api::CommandApi api{m};
    api.execute(json{{"command", "apply_room_devices"}, {"args", {{"all", true}}}}.dump());
    QVERIFY(!doc::lightDevicesIn(m.document()).empty());
    QAction* open = entry(w, "lightCircuitsAction");
    QVERIFY(open);
    open->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("circuitsDock"));
    QVERIFY(dock && dock->isVisible());
    const int steps = m.history().undoCount();
    dock->findChild<QPushButton*>(QStringLiteral("circuitsPropose"))->click();
    QTest::qWait(80);
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto table = [&] { return dock->widget()->findChild<QTableWidget*>(QStringLiteral("circuitsTable")); };
    QVERIFY(table()->rowCount() >= 2);
    table()->item(0, 4)->setText(QStringLiteral("20A"));
    QTest::qWait(80);
    auto info = doc::switchboardOf(m.document());
    QCOMPARE(info.rows[0].circuit.breaker, std::string("20A"));
    QVERIFY(info.without.empty());
    QCOMPARE(table()->item(0, 4)->text(), QStringLiteral("20A"));
    if (const QByteArray png = qgetenv("SBR_CIRCUITS_PNG"); !png.isEmpty()) {
      QTest::qWait(200);
      dock->grab().save(QString::fromLocal8Bit(png));
    }
    // A row picked lights its devices up; a light selected on the drawing goes to the row picked after it.
    w.setSelection({});
    table()->selectRow(1);
    QCOMPARE(w.selection().size(), info.rows[1].devices.size());
    const auto id = info.rows[0].devices.front().id;
    w.setSelection({id});
    table()->clearSelection();
    table()->selectRow(1);
    dock->widget()->findChild<QPushButton*>(QStringLiteral("circuitsJoin"))->click();
    QTest::qWait(80);
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    info = doc::switchboardOf(m.document());
    QVERIFY(std::any_of(info.rows[1].devices.begin(), info.rows[1].devices.end(), [&](const auto& d) { return d.id == id; }));
    // Its number stands in its properties too.
    w.setSelection({id});
    QTest::qWait(50);
    auto* circuit = w.findChild<QLineEdit*>(QStringLiteral("lightCircuit"));
    QVERIFY(circuit);
    QCOMPARE(circuit->text().toStdString(), info.rows[1].circuit.name);
  }

  // Lane refcompare4: every room's proposal at once, put as 案; one confirmed, then the rest.
  void theHousesProposalIsPutAndConfirmed() {
    app::MainWindow w;
    house(w);
    auto& m = w.modeler();
    QAction* all = entry(w, "lightHouseProposalAction");
    QVERIFY(all);
    const int steps = m.history().undoCount();
    all->trigger();
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("roomDevicesDock"));
    QVERIFY(dock && dock->isVisible());
    auto* table = dock->findChild<QTableWidget*>(QStringLiteral("houseDevicesTable"));
    QVERIFY(table && table->rowCount() >= 2);
    QCOMPARE(m.history().undoCount(), steps);  // nothing placed yet
    if (const QByteArray png = qgetenv("SBR_LIGHT_HOUSE_PNG"); !png.isEmpty()) {
      QTest::qWait(200);
      dock->grab().save(QString::fromLocal8Bit(png));
    }
    auto* apply = dock->findChild<QPushButton*>(QStringLiteral("houseDevicesApply"));
    for (int r = 0; r < table->rowCount(); ++r) table->item(r, 0)->setCheckState(Qt::Unchecked);
    QVERIFY(!apply->isEnabled());
    table->item(0, 0)->setCheckState(Qt::Checked);
    QVERIFY(apply->isEnabled());
    apply->click();
    QTest::qWait(50);
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto placed = doc::lightDevicesIn(m.document());
    QVERIFY(!placed.empty());
    for (const auto& d : placed) QVERIFY(d.proposed);
    // One looked at, in the properties; then the rest from the menu.
    w.setSelection({placed.front().id});
    QTest::qWait(50);
    auto* confirm = w.findChild<QPushButton*>(QStringLiteral("lightConfirm"));
    QVERIFY(confirm);
    confirm->click();
    QTest::qWait(50);
    QCOMPARE(doc::proposedLightDevices(m.document()), static_cast<int>(placed.size()) - 1);
    QVERIFY(!w.findChild<QPushButton*>(QStringLiteral("lightConfirm")));
    QAction* rest = entry(w, "lightConfirmAllAction");
    QVERIFY(rest);
    rest->trigger();
    QCOMPARE(doc::proposedLightDevices(m.document()), 0);
  }

  void aRoomsProposalIsShownChangedAndPut() {
    app::MainWindow w;
    house(w);
    auto& m = w.modeler();
    auto* vp = &w.viewport();
    QAction* propose = entry(w, "lightRoomProposalAction");
    QVERIFY(propose);
    propose->trigger();
    const int steps = m.history().undoCount();
    clickAt(vp, vp->toWidget(gp_Pnt(2000, 2000, 0)));
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("roomDevicesDock"));
    QVERIFY(dock && dock->isVisible());
    auto* table = dock->findChild<QTableWidget*>(QStringLiteral("roomDevicesTable"));
    QVERIFY(table && table->rowCount() >= 6);
    QCOMPARE(m.history().undoCount(), steps);  // nothing placed yet
    QVERIFY(doc::lightDevicesIn(m.document()).empty());
    int light = -1, outlet = -1;
    for (int r = 0; r < table->rowCount(); ++r) {
      QVERIFY2(table->item(r, 4)->text().contains(QStringLiteral("目安")), qPrintable(table->item(r, 4)->text()));
      if (table->item(r, 0)->text().contains(QStringLiteral("室内機"))) light = r;
      if (outlet < 0 && table->item(r, 0)->text().startsWith(QStringLiteral("コンセント"))) outlet = r;
    }
    QVERIFY(light >= 0 && outlet >= 0);
    if (const QByteArray png = qgetenv("SBR_LIGHT_PNG"); !png.isEmpty()) {
      QTest::qWait(200);
      dock->grab().save(QString::fromLocal8Bit(png));
    }
    // The air conditioner left out, an outlet's height changed.
    table->item(light, 0)->setCheckState(Qt::Unchecked);
    table->item(outlet, 3)->setText(QStringLiteral("400"));
    QTest::qWait(20);
    const int rows = table->rowCount();
    dock->findChild<QPushButton*>(QStringLiteral("roomDevicesApply"))->click();
    QTest::qWait(50);
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto placed = doc::lightDevicesIn(m.document());
    QCOMPARE(static_cast<int>(placed.size()), rows - 1);
    int at400 = 0;
    for (const auto& d : placed) {
      QVERIFY(d.kind != "ac_indoor");
      if (std::abs(d.position.Z() - 400) < 0.5 && !d.guide) ++at400;
    }
    QCOMPARE(at400, 1);
    QVERIFY(dock->isHidden());
    // The next room, left: nothing more.
    clickAt(vp, vp->toWidget(gp_Pnt(6000, 2000, 0)));
    QDockWidget* second = nullptr;
    for (auto* d : w.findChildren<QDockWidget*>(QStringLiteral("roomDevicesDock")))
      if (d->isVisible()) second = d;
    QVERIFY(second);
    second->findChild<QPushButton*>(QStringLiteral("roomDevicesCancel"))->click();
    QTest::qWait(20);
    QCOMPARE(doc::lightDevicesIn(m.document()).size(), placed.size());
    QVERIFY(m.undo());
    QVERIFY(doc::lightDevicesIn(m.document()).empty());
  }
};
QTEST_MAIN(LightingGui)
#include "test_lighting_gui.moc"
