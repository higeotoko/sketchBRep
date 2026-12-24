// docs/lanes/furniture1.md: the toolbar's 「造作」 lists the kinds; choosing 棚 and clicking by a wall puts one against it; the
// select tool drags its end (the width, the other end kept), a typed value revises it in the same step, a drag of its body
// takes it to another wall, and the properties change its sizes and words.
#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QStandardPaths>
#include <QToolButton>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Furnishing.h"
using namespace sbr;
using json = nlohmann::json;
namespace {
void send(QWidget* w, QEvent::Type type, const QPoint& pos, bool down, Qt::KeyboardModifiers keys = Qt::NoModifier) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                    down ? Qt::MouseButtons(Qt::LeftButton) : Qt::MouseButtons(Qt::NoButton), keys);
  QApplication::sendEvent(w, &event);
}
void clickAt(QWidget* w, const QPoint& pos) {
  send(w, QEvent::MouseMove, pos, false);
  send(w, QEvent::MouseButtonPress, pos, true);
  send(w, QEvent::MouseButtonRelease, pos, false);
  QTest::qWait(20);
}
void drag(QWidget* w, const QPoint& from, const QPoint& to, Qt::KeyboardModifiers keys = Qt::NoModifier) {
  send(w, QEvent::MouseMove, from, false);
  send(w, QEvent::MouseButtonPress, from, true, keys);
  for (int k = 1; k <= 6; ++k) send(w, QEvent::MouseMove, from + (to - from) * k / 6, true, keys);
  send(w, QEvent::MouseButtonRelease, to, false, keys);
  QTest::qWait(20);
}
}  // namespace
class FurnitureGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void placeAShelfAndTakeIt_data() {
    QTest::addColumn<bool>("above");
    QTest::newRow("from above") << true;
    QTest::newRow("in 3D") << false;
  }
  void placeAShelfAndTakeIt() {
    QFETCH(bool, above);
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
    ok("create_room", {{"at", {1800, 1300}}, {"name", "書斎"}});
    auto* vp = &w.viewport();
    doc::CameraState cam;
    cam.eye = above ? std::array<double, 3>{1820, 1365, 12000} : std::array<double, 3>{1820, -2000, 9000};
    cam.target = {1820, 1365, 0};
    cam.up = above ? std::array<double, 3>{0, 1, 0} : std::array<double, 3>{0, 0, 1};
    cam.perspective = false;
    cam.scale = 6000;
    vp->restoreCamera(cam);
    QTest::qWait(50);
    if (above) vp->lockView(app::Viewport::StandardView::Top);
    vp->setWorkOffset(0);

    auto* button = w.findChild<QToolButton*>(QStringLiteral("architectureFurnishing"));
    QVERIFY(button && button->menu());
    QCOMPARE(button->menu()->actions().size(), static_cast<int>(doc::furnishingKinds().size()));
    auto* shelf = w.findChild<QAction*>(QStringLiteral("furnishingKind_shelf"));
    QVERIFY(shelf);
    shelf->trigger();
    QVERIFY2(w.statusText().contains(QStringLiteral("壁の近くをクリック")), qPrintable(w.statusText()));

    // One click by the north wall: its back at the wall's face, one undo step.
    vp->syncNow();
    QTest::qWait(50);
    const std::size_t steps = m.history().undoCount();
    clickAt(vp, vp->toWidget(gp_Pnt(1500, 2400, 0)));
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(doc::furnishingsIn(m.document()).size(), std::size_t(1));
    const doc::ObjectId id = doc::furnishingsIn(m.document()).front().id;
    const auto now = [&] { return *doc::furnishingOf(m.document(), id); };
    QVERIFY(std::abs(now().at(0, 0, 0).Y() - 2670) < 1 && std::abs(now().at(0, 0, 0).X() - 1500) < 15);
    QVERIFY(now().spec.guide);
    // A number typed right after: its width, the same step.
    w.activeTool()->applyMeasurement(QStringLiteral("1000"));
    QCOMPARE(now().spec.width, 1000.0);
    QCOMPARE(m.history().undoCount(), steps + 1);

    // The select tool: a click takes it whole; its right end dragged 300: the left one stays.
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({});
    vp->syncNow();
    QTest::qWait(50);
    const double top = doc::furnishingTop(now().spec), middle = (doc::furnishingBottom(now().spec) + top) / 2;
    clickAt(vp, vp->toWidget(now().at(200, -125, top)));
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{id});
    if (const QByteArray png = qgetenv("SBR_FURNITURE_PNG"); !png.isEmpty()) vp->dumpImage(QString::fromLocal8Bit(png) + (above ? "_plan_view.png" : "_3d_view.png"));
    const gp_Pnt left = now().at(-500, 0, 0);
    const gp_Pnt end = now().at(500, -125, middle);
    drag(vp, vp->toWidget(end), vp->toWidget(end.Translated(gp_Vec(gp_Dir(1, 0, 0).Transformed(now().place)) * 300)));
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QVERIFY2(std::abs(now().spec.width - 1300) <= 20, qPrintable(QString::number(now().spec.width)));
    QVERIFY(now().at(-now().spec.width / 2, 0, 0).Distance(left) < 0.01);
    QVERIFY(!now().spec.guide);
    QCOMPARE(m.history().undoCount(), steps + 2);
    w.activeTool()->applyMeasurement(QStringLiteral("1250"));
    QCOMPARE(now().spec.width, 1250.0);
    QVERIFY(now().at(-625, 0, 0).Distance(left) < 0.01);
    QCOMPARE(m.history().undoCount(), steps + 2);

    // Its front: the depth.
    const gp_Pnt front = now().at(0, -250, middle);
    drag(vp, vp->toWidget(front), vp->toWidget(front.Translated(gp_Vec(now().front()) * 100)));
    QVERIFY2(std::abs(now().spec.depth - 350) <= 20, qPrintable(QString::number(now().spec.depth) + w.statusText()));
    if (!above) {  // seen in 3D: its height over the floor
      const gp_Pnt low = now().at(0, -now().spec.depth, 900);
      drag(vp, vp->toWidget(low), vp->toWidget(low.Translated(gp_Vec(0, 0, 200))));
      QVERIFY2(std::abs(now().spec.mount - 1100) <= 30, qPrintable(QString::number(now().spec.mount)));
    }

    // Its body dragged to the west wall: turned to it, inside the room; Esc before letting go leaves it.
    const double high = doc::furnishingTop(now().spec), half = (doc::furnishingBottom(now().spec) + high) / 2;
    const gp_Pnt held = now().at(250, -150, high);
    const gp_Vec way(-1400, -1100, half - high);
    const std::size_t before = m.history().undoCount();
    drag(vp, vp->toWidget(held), vp->toWidget(held.Translated(way)));
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QCOMPARE(m.history().undoCount(), before + 1);
    QVERIFY2(now().front().X() > 0.99, qPrintable(w.statusText()));
    QVERIFY(std::abs(now().at(0, 0, 0).X() - 60) < 1);
    QVERIFY(now().problems.empty());
    m.undo();
    QVERIFY(now().front().Y() < -0.99);
    vp->syncNow();

    // Lane codereview3 (codereview2 #16, #17): dragged across to the wall opposite and a number typed: still at a wall. And another
    // one selected after a drag: the number typed is not for the one dragged before.
    if (above) {
      const double lid = doc::furnishingTop(now().spec);
      const gp_Pnt body = now().at(250, -150, lid);
      drag(vp, vp->toWidget(body), vp->toWidget(gp_Pnt(body.X(), 300, body.Z())));
      QVERIFY2(now().front().Y() > 0.99, qPrintable(w.statusText()));
      w.activeTool()->applyMeasurement(QStringLiteral("400"));
      QVERIFY2(std::abs(now().at(0, 0, 0).Y() - 60) < 1, qPrintable(QString::number(now().at(0, 0, 0).Y())));
      m.undo();
      const json second = ok("place_furnishing", {{"kind", "counter"}, {"position", {1800, 200, 0}}});
      const std::string other = second.at("id");
      vp->syncNow();
      const double lid2 = doc::furnishingTop(now().spec);
      const gp_Pnt again = now().at(250, -150, lid2);
      w.setSelection({id});
      QApplication::processEvents();
      drag(vp, vp->toWidget(again), vp->toWidget(again.Translated(gp_Vec(-300, 0, 0))));
      const gp_Pnt kept = now().at(0, 0, 0);
      const auto otherWidth = doc::furnishingOf(m.document(), other)->spec.width;
      w.setSelection({other});
      QApplication::processEvents();
      w.activeTool()->applyMeasurement(QStringLiteral("700"));
      QVERIFY(now().at(0, 0, 0).Distance(kept) < 0.01);
      QCOMPARE(doc::furnishingOf(m.document(), other)->spec.width, otherWidth);
      ok("delete", {{"ids", {other}}});
      vp->syncNow();
    }

    // The properties: a size and the words.
    w.setSelection({id});
    QApplication::processEvents();
    auto* width = w.findChild<QDoubleSpinBox*>(QStringLiteral("furnishing_width"));
    QVERIFY(width);
    width->setValue(900);
    emit width->editingFinished();
    QTest::qWait(50);
    QCOMPARE(now().spec.width, 900.0);
    w.setSelection({id});
    QApplication::processEvents();
    auto* material = w.findChild<QLineEdit*>(QStringLiteral("furnishing_material"));
    QVERIFY(material);
    QCOMPARE(material->placeholderText(), QStringLiteral("未入力"));
    material->setText(QStringLiteral("ナラ集成材"));
    emit material->editingFinished();
    QTest::qWait(50);
    QCOMPARE(QString::fromStdString(now().spec.material), QStringLiteral("ナラ集成材"));
    QVERIFY(w.findChild<QCheckBox*>(QStringLiteral("furnishing_needs_backing"))->isChecked());
    if (const QByteArray png = qgetenv("SBR_FURNITURE_PNG"); !png.isEmpty()) QTest::qWait(400), w.grab().save(QString::fromLocal8Bit(png) + (above ? "_plan.png" : "_3d.png"));
  }
};
QTEST_MAIN(FurnitureGui)
#include "test_furniture1_gui.moc"
