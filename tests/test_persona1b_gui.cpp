// Lane persona1b (docs/lanes/persona1b.md): the screen fixes the persona check (若手・平屋) asked for.
// F-02: a room's name typed right after it is placed takes the letters too (LDK), not the tools' shortcuts.
// G-06: a number field takes 1.69m (1690), full-width digits, and refuses what it cannot read or is out of range.
// U-01・U-02: the window stays on the screen; a review panel opens beside the properties, not over them.
#include <QtTest/QtTest>
#include <QApplication>
#include <QLineEdit>
#include <QMouseEvent>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include <QDockWidget>
#include <QScreen>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <set>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include "MainWindow.h"
#include "NumberFields.h"
#include "WallQuantityDialog.h"
#include "sbr/api/CommandApi.h"
#include "WindowFit.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using app::MainWindow;
using app::Viewport;

namespace {
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(w, &event);
}
void click(QWidget* w, const QPoint& at) {
  send(w, QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
  send(w, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(30);
}

// A closed box of walls 6000 x 4000 on 1FL 500, seen from above.
struct House {
  MainWindow window;
  Viewport* vp = nullptr;
  bool setUp() {
    window.resize(1280, 860);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    vp = &window.viewport();
    auto& m = window.modeler();
    if (!m.setLevels({{"", "1FL", 500}, {"", "軒高", 3200}})) return false;
    if (!m.createTypedWalls({gp_Pnt(0, 0, 500), gp_Pnt(6000, 0, 500), gp_Pnt(6000, 4000, 500), gp_Pnt(0, 4000, 500), gp_Pnt(0, 0, 500)},
                            2700, "exterior_siding", 105, false))
      return false;
    doc::CameraState cam;
    cam.eye = {3000, 2000, 20000};
    cam.target = {3000, 2000, 0};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = 10000;
    vp->restoreCamera(cam);
    vp->lockView(Viewport::StandardView::Top);
    vp->setPlanCut(1600);
    vp->setWorkOffset(500);
    vp->syncNow();
    QTest::qWait(50);
    return true;
  }
  QPoint at(double x, double y) { return vp->toWidget(gp_Pnt(x, y, 500)); }
};
}  // namespace

class Persona1b : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // F-02: 「LDK」 typed after the room is placed becomes its name; the tool stays the room tool. After Enter the letters
  // are shortcuts again.
  void roomNameTakesLetters() {
    House h;
    QVERIFY(h.setUp());
    h.window.activateTool(MainWindow::ToolId::Room);
    h.vp->setFocus();
    click(h.vp, h.at(3000, 2000));
    QCOMPARE(h.window.modeler().rooms().size(), std::size_t(1));
    QVERIFY(h.window.activeTool() && h.window.activeTool()->waitsForWords());
    QTest::keyClicks(h.vp, QStringLiteral("LDK"));
    QCOMPARE(h.window.measurementBox()->text(), QStringLiteral("LDK"));
    QTest::keyClick(h.vp, Qt::Key_Return);
    QTest::qWait(30);
    QCOMPARE(QString::fromStdString(h.window.modeler().rooms().front().name), QStringLiteral("LDK"));
    QCOMPARE(h.window.activeTool()->name(), QStringLiteral("室"));
    QVERIFY(!h.window.activeTool()->waitsForWords());
  }

  // G-06: the length field of the properties (an opening's width).
  void lengthFieldTakesUnitsAndRefuses() {
    QWidget host;
    auto* field = sbr::app::makeLengthField(1650, &host);
    field->setRange(1, 100000);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    const auto leave = [&] {
      QFocusEvent out(QEvent::FocusOut, Qt::OtherFocusReason);
      QApplication::sendEvent(field, &out);
      field->clearFocus();
    };
    const auto type = [&](const QString& text) {
      field->setFocus();
      field->selectAll();
      QTest::keyClicks(field, text);
      QTest::keyClick(field, Qt::Key_Return);
      QTest::qWait(20);
    };
    type(QStringLiteral("1.69m"));
    QCOMPARE(field->value(), 1690.0);
    // Full-width, as the input method commits it (QTest types ASCII only).
    field->setFocus();
    field->selectAll();
    {
      QKeyEvent press(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, QString::fromUtf8("１８２０"));
      QApplication::sendEvent(field, &press);
    }
    QTest::keyClick(field, Qt::Key_Return);
    QTest::qWait(20);
    QCOMPARE(field->value(), 1820.0);
    type(QStringLiteral("169cm"));
    QCOMPARE(field->value(), 1690.0);
    // Words it cannot read: the value stays, the field says why (not a width of 1 mm).
    field->setFocus();
    field->selectAll();
    QTest::keyClicks(field, QStringLiteral("abc"));
    // Leaving the field ends the edit. Sent as the focus-out itself: under Xvfb without a window manager the window is
    // never active, so clearFocus() alone sends no focus-out to the field.
    leave();
    QTest::qWait(20);
    QCOMPARE(field->value(), 1690.0);
    QVERIFY(!field->refusal().isEmpty());
    // Out of range: refused too, not clamped to the least value.
    field->setFocus();
    field->selectAll();
    QTest::keyClicks(field, QStringLiteral("0.5"));
    leave();
    QTest::qWait(20);
    QCOMPARE(field->value(), 1690.0);
    QVERIFY(field->refusal().contains(QStringLiteral("範囲")));
    QCOMPARE(*sbr::app::numberFromText(QString::fromUtf8("４００％")), 400.0);
  }

  // U-01・U-02.
  void windowOnScreenAndReviewBesideProperties() {
    MainWindow window;
    window.resize(5000, 4000);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    sbr::app::fitWindowToScreen(&window);
    QTest::qWait(30);
    const QRect area = window.screen()->availableGeometry();
    QVERIFY2(area.contains(window.frameGeometry()), qPrintable(QStringLiteral("%1,%2 %3x%4").arg(window.frameGeometry().x()).arg(window.frameGeometry().y()).arg(window.frameGeometry().width()).arg(window.frameGeometry().height())));
    auto* properties = window.findChild<QDockWidget*>(QStringLiteral("propertiesDock"));
    QVERIFY(properties);
    const int before = properties->height();
    window.showPermitWorkflow();
    QTest::qWait(100);
    auto* workflow = window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(workflow && workflow->isVisible());
    // Lane uilayout1: a tab of the same column (it was a column beside, which took the model's room). The height is kept (it
    // was cut to a few rows when stacked).
    QVERIFY(window.tabifiedDockWidgets(properties).contains(workflow));
    properties->raise();
    QTest::qWait(60);
    QVERIFY2(properties->height() >= before * 9 / 10, qPrintable(QStringLiteral("%1 -> %2").arg(before).arg(properties->height())));
    QVERIFY(area.contains(window.frameGeometry()));
  }

  // G-12・U-12 (§8): an opening set out from a grid line in the properties; the heading names what is selected.
  void openingFromAGridLineAndTheHeading() {
    House h;
    QVERIFY(h.setUp());
    auto& m = h.window.modeler();
    sbr::api::CommandApi api(m);
    const auto made = nlohmann::json::parse(api.execute(nlohmann::json{
        {"command", "create_grid"},
        {"args", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910, 910, 910}}, {"y_spacings", {4000}}}}}.dump()));
    QVERIFY2(made.value("ok", false), made.dump().c_str());
    doc::ObjectId wall;
    for (const auto& o : m.document().objects())
      if (const auto list = doc::Modeler::openingsIn(m.document(), o.id); list && o.attributes.count("kind") &&
          o.attributes.at("kind") == "wall" && m.document().worldBounds(o).CornerMax().Y() < 200)
        wall = o.id;
    QVERIFY(!wall.empty());
    const auto placed = m.placeOpenings(wall, gp_Dir(0, -1, 0), 1, 780, 1100, 900);
    QVERIFY(placed);
    wall = *placed;
    h.window.setSelection({wall});
    QTest::qWait(50);
    auto* heading = h.window.findChild<QLabel*>(QStringLiteral("attributesHeading"));
    QVERIFY(heading);
    QVERIFY2(heading->text().contains(QStringLiteral("属性：")), qPrintable(heading->text()));
    auto* line = h.window.findChild<QComboBox*>(QStringLiteral("openingGridLine1"));
    auto* distance = h.window.findChild<QDoubleSpinBox*>(QStringLiteral("openingGridDistance1"));
    QVERIFY(line && distance);
    const int x3 = line->findText(QStringLiteral("通り芯 X3"));
    QVERIFY(x3 >= 0);
    line->setCurrentIndex(x3);
    distance->setFocus();
    distance->selectAll();
    QTest::keyClicks(distance, QStringLiteral("0"));
    QTest::keyClick(distance, Qt::Key_Return);
    QTest::qWait(80);
    const auto now = m.openings(wall);
    QVERIFY(now && now->size() == 1);
    QVERIFY2(std::abs(now->front().center.X() - 1820.0) < 0.5, qPrintable(QString::number(now->front().center.X())));
  }

  // K-18 (§8): a balcony changed in the properties stays selected (it is made again with a new id).
  void balconyStaysSelected() {
    House h;
    QVERIFY(h.setUp());
    auto& m = h.window.modeler();
    doc::ObjectId wall;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "wall" && m.document().worldBounds(o).CornerMax().Y() < 200) wall = o.id;
    QVERIFY(!wall.empty());
    const auto spec = m.defaultBalcony(wall);
    if (!spec) QSKIP(qPrintable(QString::fromStdString(spec.error())));
    const auto made = m.createBalcony(*spec);
    if (!made) QSKIP(qPrintable(QString::fromStdString(made.error())));
    h.window.setSelection({*made});
    QTest::qWait(50);
    auto* width = h.window.findChild<QDoubleSpinBox*>(QStringLiteral("balconySize_width"));
    QVERIFY(width);
    width->setFocus();
    width->selectAll();
    QTest::keyClicks(width, QString::number(spec->width + 910));
    QTest::keyClick(width, Qt::Key_Return);
    QTest::qWait(100);
    const auto selected = h.window.selection();
    QCOMPARE(selected.size(), std::size_t(1));
    const auto now = m.balconySpec(selected.front());
    QVERIFY(now);
    QCOMPARE(now->width, spec->width + 910);
    QVERIFY(h.window.findChild<QDoubleSpinBox*>(QStringLiteral("balconySize_width")));
    int balconies = 0;
    for (const auto& o : m.document().objects()) balconies += o.attributes.count("kind") && o.attributes.at("kind") == "balcony";
    QCOMPARE(balconies, 1);
  }

  // Lane wording (U-11): a new project starts with the selection tool, a timber outer wall, and 申請図の工程 at 1.
  void newProjectStartsAtTheSite() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.startNewProject();
    QTest::qWait(100);
    QVERIFY(window.activeTool());
    QCOMPARE(window.activeTool()->name(), QStringLiteral("選択"));
    auto* kind = window.findChild<QComboBox*>(QStringLiteral("architectureWallType"));
    QVERIFY(kind);
    QCOMPARE(kind->currentData().toString(), QStringLiteral("exterior_siding"));
    auto* workflow = window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(workflow && workflow->isVisible());
    auto* phases = workflow->findChild<QListWidget*>();
    QVERIFY(phases);
    QCOMPARE(phases->currentRow(), 0);
  }

  // Lane wording2 (U-09): 申請 and 省エネ on the menu bar, the solid and surface operations as モデリング; the same actions.
  void permitMenusOnTheBar() {
    MainWindow window;
    QStringList titles;
    for (QAction* a : window.menuBar()->actions()) titles << a->text();
    const QString joined = titles.join(QLatin1Char('|'));
    QVERIFY2(joined.contains(QStringLiteral("申請(&P)|省エネ(&N)|モデリング(&M)|AI 連携(&A)")), qPrintable(joined));
    QVERIFY2(!joined.contains(QStringLiteral("ソリッド")) && !joined.contains(QStringLiteral("曲面")), qPrintable(joined));
    auto* permit = window.findChild<QMenu*>(QStringLiteral("permitMenu"));
    auto* site = window.findChild<QMenu*>(QStringLiteral("siteMenu"));
    auto* energy = window.findChild<QMenu*>(QStringLiteral("energyMenu"));
    QVERIFY(permit && site && energy);
    QVERIFY(permit->actions().contains(window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))));
    QVERIFY(site->actions().contains(window.findChild<QAction*>(QStringLiteral("siteFenceAction"))));
    bool north = false, house = false;
    for (QAction* a : site->actions()) north |= a->text() == QStringLiteral("敷地の真北");
    for (QAction* a : energy->actions()) house |= a->text().startsWith(QStringLiteral("一次エネの設備と計算"));
    QVERIFY(north && house);
  }

  // Lane wording2 (U-12): one click picks a wall whole (Alt picks its face); a room picked in the plan shows its area.
  void oneClickPicksTheWallAndTheRoomsArea() {
    House h;
    QVERIFY(h.setUp());
    h.window.activateTool(MainWindow::ToolId::Room);
    h.vp->setFocus();
    click(h.vp, h.at(3000, 2000));
    QTest::keyClicks(h.vp, QStringLiteral("LDK"));
    QTest::keyClick(h.vp, Qt::Key_Return);
    QTest::qWait(30);
    h.window.activateTool(MainWindow::ToolId::Select);
    click(h.vp, h.at(3000, 0));
    const auto picked = h.window.elementSelection();
    std::set<std::string> owners;
    for (const auto& e : picked) owners.insert(e.objectId);
    QCOMPARE(owners.size(), std::size_t(1));
    const doc::Object* wall = h.window.modeler().document().find(*owners.begin());
    QVERIFY(wall && wall->attributes.count("kind") && wall->attributes.at("kind") == "wall");
    QVERIFY2(picked.size() > 1, qPrintable(QString::number(picked.size())));  // the wall's faces, not one of them
    QVERIFY(!h.vp->selectedRoomAreaShown());
    click(h.vp, h.at(3000, 2000));
    QTRY_VERIFY(h.vp->selectedRoomAreaShown());
    click(h.vp, h.at(3000, 0));
    QTRY_VERIFY(!h.vp->selectedRoomAreaShown());
  }

  // G-18 (§8): the north field takes degrees and minutes and its side, and says it by the side.
  void northInDegreesAndMinutes() {
    QWidget host;
    auto* field = new sbr::app::NumberSpinBox(sbr::app::NumberSpinBox::Kind::Bearing, &host);
    field->setRange(-180, 180);
    field->setValue(0);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    field->setFocus();
    field->selectAll();
    {
      QKeyEvent press(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, QString::fromUtf8("西へ５°１５′"));
      QApplication::sendEvent(field, &press);
    }
    QTest::keyClick(field, Qt::Key_Return);
    QTest::qWait(20);
    QVERIFY2(std::abs(field->value() + 5.25) < 1e-6, qPrintable(QString::number(field->value())));
    QCOMPARE(field->text(), QString::fromUtf8("西へ 5°15′"));
  }

  // U-03 (§8): the wall quantity window - 保存して閉じる｜保存｜キャンセル, no default button, the results as tall as their rows,
  // and closing with inputs not saved asks first.
  void wallQuantityWindowButtons() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    sbr::app::WallQuantityDialog dialog(&window);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* box = dialog.findChild<QDialogButtonBox*>(QStringLiteral("wallQuantityButtons"));
    QVERIFY(box && box->button(QDialogButtonBox::Ok) && box->button(QDialogButtonBox::Apply) && box->button(QDialogButtonBox::Cancel));
    // Only 保存して閉じる may be the default (the button box makes its accept button so, as in the other windows); never
    // 階を追加 or another button of the window.
    for (auto* b : dialog.findChildren<QPushButton*>())
      if (b != box->button(QDialogButtonBox::Ok)) QVERIFY2(!b->isDefault(), qPrintable(b->text()));
    auto* wind = dialog.findChild<QLineEdit*>(QStringLiteral("wallWindCoefficient"));
    QVERIFY(wind);
    wind->setText(QStringLiteral("60"));
    bool asked = false;
    QTimer::singleShot(100, [&] {
      if (auto* ask = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
        asked = ask->objectName() == QStringLiteral("wallQuantityUnsaved");
        ask->button(QMessageBox::Cancel)->click();  // 戻る
      }
    });
    dialog.reject();
    QVERIFY(asked);
    QVERIFY(dialog.isVisible());  // 戻る: still open
    wind->setText(QString());
    dialog.reload();
    dialog.reject();  // nothing changed: closes without asking
    QVERIFY(!dialog.isVisible());
  }
};

QTEST_MAIN(Persona1b)
#include "test_persona1b_gui.moc"
