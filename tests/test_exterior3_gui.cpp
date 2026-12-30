// Lane exterior3 (docs/lanes/exterior3.md), on the screen: the toolbar's 「外構」: a 駐車スペース dragged on the site and its size typed, a
// 門柱 by its two ends and its height, a 表札 that goes to the post, a 門灯 there too, a tree, a height of the ground, an 犬走り along a
// wall with its width; each one undo step, all in the document as the AI's commands put them.
#include <QtTest/QtTest>
#include <QApplication>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QScreen>
#include <QStandardPaths>
#include <QToolButton>
#include <nlohmann/json.hpp>

#include "ExteriorTool.h"
#include "LightTool.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ExteriorDevices.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::app;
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

class Exterior3Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void putStraightOnTheSite();
};

void Exterior3Gui::putStraightOnTheSite() {
  MainWindow w;
  w.resize(1400, 900);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
  auto& m = w.modeler();
  QVERIFY(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}}));
  QVERIFY(m.createPolygon({gp_Pnt(-3000, -8000, -500), gp_Pnt(12000, -8000, -500), gp_Pnt(12000, 7000, -500), gp_Pnt(-3000, 7000, -500)}, "敷地"));
  auto* vp = &w.viewport();
  doc::CameraState cam;
  cam.eye = {4500, -500, 14000};
  cam.target = {4500, -500, 0};
  cam.up = {0, 1, 0};
  cam.perspective = false;
  cam.scale = 18000;
  vp->restoreCamera(cam);
  QTest::qWait(50);
  vp->lockView(Viewport::StandardView::Top);
  vp->setWorkOffset(0);
  vp->syncNow();
  QTest::qWait(50);
  const auto at = [&](double x, double y) { return vp->toWidget(gp_Pnt(x, y, 0)); };
  auto* button = w.findChild<QToolButton*>(QStringLiteral("architectureExterior"));
  QVERIFY(button && button->menu());
  const auto choose = [&](const char* item) {
    for (QAction* a : button->menu()->actions())
      if (a->objectName() == QStringLiteral("exteriorItem_") + QLatin1String(item)) return a->trigger(), true;
    return false;
  };
  const auto type = [&](const QString& text) { vp->toolCall([&] { w.activeTool()->applyMeasurement(text); }); };
  const auto works = [&] { return doc::exteriorWorksOf(m.document()); };

  // A rectangle dragged, its size typed: one step in all.
  const int steps = m.history().undoCount();
  QVERIFY(choose("parking"));
  QVERIFY2(w.statusText().contains(QStringLiteral("ドラッグ")), qPrintable(w.statusText()));
  drag(vp, at(7000, -7000), at(9400, -2000));
  QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
  QCOMPARE(works().works.size(), std::size_t(1));
  QCOMPARE(works().works[0].kind, std::string("parking"));
  QCOMPARE(works().works[0].points.size(), std::size_t(4));
  type(QStringLiteral("2500,5500"));
  {
    const auto p = works().works[0].points;
    QVERIFY2(std::abs(std::hypot(p[1][0] - p[0][0], p[1][1] - p[0][1]) - 2500) < 1, qPrintable(w.lastError()));
    QVERIFY(std::abs(std::hypot(p[2][0] - p[1][0], p[2][1] - p[1][1]) - 5500) < 1);
  }
  type(QStringLiteral("150"));
  QCOMPARE(works().works[0].thicknessMm, 150.0);
  QCOMPARE(m.history().undoCount(), steps + 1);

  // A gate wall by its two ends (Enter), its height typed.
  QVERIFY(choose("gate_post"));
  clickAt(vp, at(1000, -7500));
  clickAt(vp, at(3000, -7500));
  type(QString());
  QCOMPARE(works().works.size(), std::size_t(2));
  type(QStringLiteral("1600"));
  QCOMPARE(works().works[1].heightMm, 1600.0);

  // A nameplate near it goes on it; its height typed.
  QVERIFY(choose("nameplate"));
  clickAt(vp, at(1800, -7700));
  auto devices = doc::exteriorDevices(m.document());
  QCOMPARE(devices.size(), std::size_t(1));
  QVERIFY2(std::abs(devices[0].at.Y() + 7500) < 40 && devices[0].front, qPrintable(QString::number(devices[0].at.Y())));
  QVERIFY(devices[0].guide);
  type(QStringLiteral("1300"));
  devices = doc::exteriorDevices(m.document());
  QVERIFY(std::abs(devices[0].heightMm - 1300) < 1 && !devices[0].guide);
  // Its product from the properties.
  w.activateTool(MainWindow::ToolId::Select);
  w.setSelection({devices[0].id});
  QApplication::processEvents();
  auto* product = w.findChild<QLineEdit*>(QStringLiteral("deviceProduct"));
  QVERIFY(product);
  product->setText(QStringLiteral("真ちゅう"));
  emit product->editingFinished();
  QTest::qWait(50);
  QCOMPARE(doc::exteriorDevices(m.document())[0].product, std::string("真ちゅう"));
  // A light of the same menu, and an intercom.
  QVERIFY(choose("gate_light"));
  clickAt(vp, at(2600, -7700));
  QVERIFY(choose("intercom_door"));
  clickAt(vp, at(2200, -7700));
  devices = doc::exteriorDevices(m.document());
  QCOMPARE(devices.size(), std::size_t(3));
  for (const auto& d : devices) QVERIFY2(std::abs(d.at.Y() + 7500) < 40, d.kind.c_str());

  // A tree; a height of the ground (waits for its number, nothing until then); an 犬走り with its width.
  QVERIFY(choose("tree"));
  clickAt(vp, at(-1500, 5500));
  type(QStringLiteral("2500"));
  QCOMPARE(works().works.size(), std::size_t(3));
  QCOMPARE(works().works[2].heightMm, 2500.0);
  QVERIFY(choose("height"));
  clickAt(vp, at(5000, -6000));
  QVERIFY(works().heights.empty());
  type(QStringLiteral("-450"));
  QVERIFY2(works().heights.size() == 1 && works().heights[0].heightMm == -450.0, qPrintable(w.lastError()));
  QVERIFY(choose("apron"));
  clickAt(vp, at(0, 4000));
  clickAt(vp, at(0, 0));
  type(QString());
  QCOMPARE(works().works.size(), std::size_t(3));
  type(QStringLiteral("600"));
  QVERIFY2(works().works.size() == 4, qPrintable(w.lastError()));
  double least = 0;
  const auto all = works();  // (kept: a range over a member of what a call returns reads what is gone)
  for (const auto& p : all.works[3].points) least = std::min(least, p[0]);
  QVERIFY2(std::abs(least + 600) < 40, qPrintable(QString::number(least)));
  if (const QString shot = qEnvironmentVariable("SBR_EXTERIOR3_SHOT"); !shot.isEmpty()) QTest::qWait(300), w.screen()->grabWindow(w.winId()).save(shot);  // to look at
  // A wrong one is told and leaves nothing.
  QVERIFY(choose("gate"));
  clickAt(vp, at(5000, -7500));
  clickAt(vp, at(6000, -7500));
  clickAt(vp, at(6000, -6500));
  type(QString());
  QCOMPARE(works().works.size(), std::size_t(4));
  QVERIFY(m.undo());
  QCOMPARE(works().works.size(), std::size_t(3));
}

QTEST_MAIN(Exterior3Gui)
#include "test_exterior3_gui.moc"
