// docs/lanes/fitout1.md: from the toolbar's 「造作」 a mirror and a 手すり・柵 go to their place at a click; the properties give
// the extent of the 下地, movable or fixed, the drawers; the way a floor's boards run; the doors' handle, width and lock.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMouseEvent>
#include <QSpinBox>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/Lighting.h"
using namespace sbr;
using json = nlohmann::json;
namespace {
void clickAt(QWidget* w, const QPoint& pos) {
  for (const auto type : {QEvent::MouseMove, QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
    QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                      type == QEvent::MouseButtonPress ? Qt::MouseButtons(Qt::LeftButton) : Qt::MouseButtons(Qt::NoButton), Qt::NoModifier);
    QApplication::sendEvent(w, &event);
  }
  QTest::qWait(20);
}
void choose(QComboBox* box, const QString& value) {
  box->setCurrentIndex(box->findData(value));
  emit box->activated(box->currentIndex());
  QTest::qWait(50);
}
void type(QLineEdit* line, const QString& text) {
  line->setText(text);
  emit line->editingFinished();
  QTest::qWait(50);
}
}  // namespace
class FitoutGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void placeAndGiveItsBacking() {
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
    ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 2730}, {0, 2730}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_slab", {{"outline", {{0, 0}, {3640, 0}, {3640, 2730}, {0, 2730}}}, {"top", 0}, {"thickness", 200}});
    const std::string room = ok("create_room", {{"at", {1800, 1300}}, {"name", "書斎"}}).at("id");
    auto* vp = &w.viewport();
    doc::CameraState cam;
    cam.eye = {1820, 1365, 12000};
    cam.target = {1820, 1365, 0};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = 6000;
    vp->restoreCamera(cam);
    QTest::qWait(50);
    vp->lockView(app::Viewport::StandardView::Top);
    vp->setWorkOffset(0);
    const auto put = [&](const char* kind, double x, double y) {
      auto* action = w.findChild<QAction*>(QStringLiteral("furnishingKind_") + QString::fromLatin1(kind));
      if (!action) return doc::ObjectId();
      action->trigger();
      vp->syncNow();
      QTest::qWait(50);
      const auto before = doc::furnishingsIn(m.document());
      clickAt(vp, vp->toWidget(gp_Pnt(x, y, 0)));
      for (const auto& f : doc::furnishingsIn(m.document()))
        if (std::none_of(before.begin(), before.end(), [&](const auto& b) { return b.id == f.id; })) return f.id;
      return doc::ObjectId();
    };
    const auto of = [&](const doc::ObjectId& id) { return doc::furnishingOf(m.document(), id)->spec; };
    const auto line = [&](const char* name) { return w.findChild<QLineEdit*>(QString::fromLatin1(name)); };
    const auto combo = [&](const char* name) { return w.findChild<QComboBox*>(QString::fromLatin1(name)); };
    const auto select = [&](const doc::ObjectId& id) {
      w.activateTool(app::MainWindow::ToolId::Select);
      w.setSelection({});
      w.setSelection({id});
      QApplication::processEvents();
    };

    const doc::ObjectId mirror = put("mirror", 1500, 2400);
    QVERIFY2(!mirror.empty(), qPrintable(w.lastError() + w.statusText()));
    select(mirror);
    QVERIFY(!w.findChild<QDoubleSpinBox*>(QStringLiteral("furnishing_depth")));  // its thickness is the board's
    QVERIFY(w.findChild<QDoubleSpinBox*>(QStringLiteral("furnishing_height")));
    QVERIFY(line("furnishing_backing_width"));
    QCOMPARE(line("furnishing_backing_width")->text(), QString());
    QCOMPARE(line("furnishing_backing_width")->placeholderText(), QStringLiteral("未入力"));
    const std::size_t steps = m.history().undoCount();
    type(line("furnishing_backing_width"), QStringLiteral("700"));
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QCOMPARE(of(mirror).backingWidth, 700.0);
    QCOMPARE(m.history().undoCount(), steps + 1);
    select(mirror);
    type(line("furnishing_backing_bottom"), QStringLiteral("900"));
    select(mirror);
    type(line("furnishing_backing_top"), QStringLiteral("1900"));
    QVERIFY(of(mirror).backingGiven());
    select(mirror);
    type(line("furnishing_backing_top"), QString());
    QVERIFY(of(mirror).backingTop < 0);

    const doc::ObjectId shelf = put("shelf", 300, 1300);
    select(shelf);
    QVERIFY(combo("furnishing_shelf_type"));
    choose(combo("furnishing_shelf_type"), QStringLiteral("movable"));
    QCOMPARE(of(shelf).shelfType, std::string("movable"));

    const doc::ObjectId box = put("entrance_storage", 3400, 1300);
    select(box);
    auto* drawers = w.findChild<QSpinBox*>(QStringLiteral("furnishing_drawers"));
    QVERIFY(drawers);
    drawers->setValue(3);
    emit drawers->editingFinished();
    QTest::qWait(50);
    QCOMPARE(of(box).drawers, 3);
    select(box);
    QVERIFY(combo("furnishing_drawer_side"));

    const doc::ObjectId guard = put("guard", 1800, 1300);
    QVERIFY2(!guard.empty(), qPrintable(w.lastError()));
    select(guard);
    QVERIFY(!line("furnishing_backing_width"));
    auto* bars = w.findChild<QSpinBox*>(QStringLiteral("furnishing_bars"));
    QVERIFY(bars && bars->maximum() == 200);
    bars->setValue(9);
    emit bars->editingFinished();
    QTest::qWait(50);
    QCOMPARE(of(guard).bars, 9);

    // The way the floor's boards run, of the room.
    select(room);
    QVERIFY(combo("roomFinish_floor_direction"));
    choose(combo("roomFinish_floor_direction"), QStringLiteral("x"));
    select(room);
    choose(combo("roomFinish_floor_start"), QStringLiteral("top_left"));
    QCOMPARE(doc::roomFinishOf(*m.document().find(room)).floorDirection, std::string("x"));
    QCOMPARE(doc::roomFinishOf(*m.document().find(room)).floorStart, std::string("top_left"));

    // An outlet in the floor: at a click, on the floor.
    ok("place_device", {{"kind", "floor_outlet"}, {"position", {1800, 900, 0}}});
    const auto devices = doc::lightDevicesIn(m.document());
    QCOMPARE(devices.size(), std::size_t(1));
    select(devices.front().id);
    QVERIFY(line("lightUse"));
    QVERIFY(w.lastError().isEmpty());
    if (const QByteArray png = qgetenv("SBR_FITOUT_PNG"); !png.isEmpty()) select(mirror), QTest::qWait(300), w.grab().save(QString::fromLocal8Bit(png));
  }
};
QTEST_MAIN(FitoutGui)
#include "test_fitout1_gui.moc"
