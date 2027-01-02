// docs/lanes/uiwin1.md: what was lost to the other tool on the screen (docs/lanes/compare5.md §4): a file opened is seen whole, a plan
// is not cut by a section, a selected wall is dragged, a roof takes its frame along, an inner wall inside the house, a window at one press.
#include <QtTest/QtTest>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <QMouseEvent>
#include <QAction>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QToolButton>
#include <QRectF>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "PanelDock.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
json run(app::MainWindow& w, const std::string& command, json args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
void shown(app::MainWindow& w) {
  w.resize(1600, 950);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
}
void send(app::Viewport& v, QEvent::Type type, const QPoint& at, Qt::MouseButton button, Qt::MouseButtons down) {
  QMouseEvent e(type, QPointF(at), v.mapToGlobal(QPointF(at)), button, down, Qt::NoModifier);
  QApplication::sendEvent(&v, &e);
}
void click(app::Viewport& v, const gp_Pnt& p) {
  const QPoint at = v.toWidget(p);
  send(v, QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
  send(v, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
  send(v, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(QApplication::doubleClickInterval() + 20);
}
void drag(app::Viewport& v, const gp_Pnt& from, const gp_Pnt& to) {
  const QPoint a = v.toWidget(from), b = v.toWidget(to);
  send(v, QEvent::MouseMove, a, Qt::NoButton, Qt::NoButton);
  send(v, QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::LeftButton);
  for (int i = 1; i <= 4; ++i) send(v, QEvent::MouseMove, a + (b - a) * i / 4, Qt::NoButton, Qt::LeftButton);
  send(v, QEvent::MouseButtonRelease, b, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(QApplication::doubleClickInterval() + 20);
}
double middleY(app::MainWindow& w, const std::string& id) {
  const Bnd_Box b = w.modeler().document().worldBounds(*w.modeler().document().find(id));
  return (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
}
std::string attribute(app::MainWindow& w, const std::string& id, const char* key) {
  const auto* o = w.modeler().document().find(id);
  const auto it = o ? o->attributes.find(key) : std::map<std::string, std::string>::const_iterator{};
  return o && it != o->attributes.end() ? it->second : std::string();
}
// Outside walls round 6 x 4 bays, and one inside on Y = 2 bays; in the plan of the ground.
std::string house(app::MainWindow& w) {
  run(w, "set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2700}}}}});
  run(w, "create_grid", {{"x_spacings", {M, M, M, M, M, M}}, {"y_spacings", {M, M, M, M}}});
  run(w, "create_wall", {{"points", {{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
  return run(w, "create_wall", {{"points", {{0, 2 * M}, {4 * M, 2 * M}}}, {"type", "interior_board"}, {"height", 2700}}).at("ids")[0];
}
void plan(app::MainWindow& w) {
  run(w, "ui_plan", {{"level", "1FL"}});
  w.viewport().fitAll();
  w.viewport().syncNow();
  QTest::qWait(50);
}
}  // namespace

class UiWin1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // docs/lanes/uiwin2.md: a plan tells its walls apart; a wall dragged off its frame leaves that in orange, and undo puts it out.
  void aPlanTellsItsWallsAndWhatIsOff() {
    app::MainWindow w;
    w.resize(1500, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openFile(QStringLiteral(SBR_SOURCE_DIR "/examples/example_h.sbr")));
    std::string level, wall;
    double z = 0;
    for (const auto& l : w.modeler().document().settings().levels)
      if (l.name.find("1FL") != std::string::npos) level = l.name, z = l.elevation;
    run(w, "ui_plan", {{"level", level}});
    QTRY_COMPARE_WITH_TIMEOUT(w.viewport().wallLegend(), (std::vector<std::string>{"外壁", "間仕切り", "筋かいや面材の耐力壁"}), 8000);
    QCOMPARE(w.viewport().markCount("offwalls"), std::size_t{0});
    auto* colours = w.findChild<QAction*>(QStringLiteral("wallColorsAction"));
    QVERIFY(colours && colours->isChecked());
    colours->trigger();
    QVERIFY(w.viewport().wallLegend().empty());
    colours->trigger();
    for (const auto& o : w.modeler().document().objects())
      if (o.name == "壁 8") wall = o.id;
    const auto line = doc::Modeler::wallReferenceLine(w.modeler().document(), *w.modeler().document().find(wall));
    QVERIFY(line);
    // (Off its window, and off the place where the wall across, 壁 20, meets it: there either of the two may be the one that is held.)
    const gp_Pnt at(line->first.X() * 0.5 + line->second.X() * 0.5, line->first.Y(), z + 1100);
    w.viewport().fitAll();
    click(w.viewport(), at);
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{wall});
    const QPoint from = w.viewport().toWidget(at), to = w.viewport().toWidget(at.Translated(gp_Vec(0, -455, 0)));
    send(w.viewport(), QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 4; ++i) send(w.viewport(), QEvent::MouseMove, from + (to - from) * i / 4, Qt::NoButton, Qt::LeftButton);
    QVERIFY(w.viewport().markCount("walldrag") >= 2);
    send(w.viewport(), QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    QCOMPARE(w.viewport().markCount("walldrag"), std::size_t{0});
    QTRY_VERIFY_WITH_TIMEOUT(w.viewport().markCount("offwalls") > 0, 8000);
    QVERIFY(w.modeler().undo());
    QTRY_COMPARE_WITH_TIMEOUT(w.viewport().markCount("offwalls"), std::size_t{0}, 8000);
  }

  void aFileOpensWholeAndAPlanIsNotCut() {
    app::MainWindow w;
    shown(w);
    house(w);
    doc::SectionPlane cut;
    cut.name = "B-B";
    cut.origin = {3 * M, 0, 0};
    cut.normal = {1, 0, 0};
    cut.active = true;
    w.modeler().document().settings().sections.push_back(cut);
    w.modeler().setSectionVisible(true);
    w.viewport().syncNow();
    const gp_Pnt away(5 * M, 2 * M, 500);
    QVERIFY(w.viewport().cutAway(away));
    plan(w);
    QVERIFY(!w.viewport().cutAway(away));  // a plan is whole
    auto* chip = w.findChild<QPushButton*>(QStringLiteral("sectionCutChip"));
    QTRY_VERIFY(chip && !chip->isVisible());
    w.viewport().unlockView();
    QVERIFY(w.viewport().cutAway(away));  // and back in 3D the section cuts as it did
    QTRY_VERIFY(chip->isVisible());
    w.viewport().fitObjects({w.modeler().document().objects().back().id});  // zoomed in on a part
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("cut.sbr"));
    QVERIFY(w.saveFile(path));
    app::MainWindow other;
    shown(other);
    QVERIFY(other.openFile(path));
    QVERIFY(!other.viewport().cutAway(away));
    QVERIFY(other.modeler().history().isClean());
    QVERIFY(other.modeler().document().settings().sections.front().active);  // still the one chosen
    for (const gp_Pnt& p : {gp_Pnt(0, 0, 0), gp_Pnt(6 * M, 4 * M, 2700), gp_Pnt(6 * M, 0, 0), gp_Pnt(0, 4 * M, 0)})
      QVERIFY(other.viewport().rect().contains(other.viewport().toWidget(p)));
    // docs/lanes/uiwin3.md: opened by the AI, the same.
    app::MainWindow byAi;
    shown(byAi);
    run(byAi, "open", {{"path", path.toStdString()}});
    QVERIFY(!byAi.viewport().cutAway(away));
    for (const gp_Pnt& p : {gp_Pnt(0, 0, 0), gp_Pnt(6 * M, 4 * M, 2700), gp_Pnt(6 * M, 0, 0), gp_Pnt(0, 4 * M, 0)})
      QVERIFY(byAi.viewport().rect().contains(byAi.viewport().toWidget(p)));
  }

  void aSelectedWallIsDragged() {
    app::MainWindow w;
    shown(w);
    const std::string inner = house(w);
    plan(w);
    w.activateTool(app::MainWindow::ToolId::Select);
    auto& v = w.viewport();
    const gp_Pnt on(1.5 * M, 2 * M, 1100);
    const auto steps = w.modeler().history().undoCount();
    click(v, on);
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{inner});
    QCOMPARE(w.modeler().history().undoCount(), steps);
    drag(v, on, on.Translated(gp_Vec(120, M + 25, 0)));  // near Y4: on it, and only across the wall
    QVERIFY2(std::abs(middleY(w, inner) - 3 * M) < 0.5, qPrintable(QString::number(middleY(w, inner))));
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{inner});
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
    w.modeler().undo();
    QVERIFY(std::abs(middleY(w, inner) - 2 * M) < 0.5);
    // A distance typed after: the same step.
    w.setSelection({});
    click(v, on);
    drag(v, on, on.Translated(gp_Vec(0, M, 0)));
    QTest::keyClicks(&v, QStringLiteral("600"));
    QTest::keyClick(&v, Qt::Key_Return);
    QVERIFY2(std::abs(middleY(w, inner) - 2 * M - 600) < 0.5, qPrintable(QString::number(middleY(w, inner))));
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
    // Not selected: a drag from it is a box of selection as before.
    w.modeler().undo();
    w.setSelection({});
    drag(v, on, on.Translated(gp_Vec(0, 400, 0)));
    QVERIFY(std::abs(middleY(w, inner) - 2 * M) < 0.5);
  }

  void insideTheHouseItIsAnInnerWall() {
    app::MainWindow w;
    shown(w);
    house(w);
    plan(w);
    const auto draw = [&](const gp_Pnt& a, const gp_Pnt& b) {
      std::set<std::string> before;
      for (const auto& o : w.modeler().document().objects()) before.insert(o.id);
      auto* kind = w.findChild<QComboBox*>(QStringLiteral("architectureWallType"));
      const int siding = kind->findData(QStringLiteral("exterior_siding"));
      kind->setCurrentIndex(siding);
      w.setSelection({});
      emit kind->activated(siding);
      click(w.viewport(), a);
      click(w.viewport(), b);
      QTest::keyClick(&w.viewport(), Qt::Key_Return);
      for (const auto& o : w.modeler().document().objects())
        if (!before.count(o.id) && attribute(w, o.id, "kind") == "wall")  // docs/lanes/uiwin3.md: and it is the one selected
          return w.wholeSelection() == std::vector<doc::ObjectId>{o.id} ? attribute(w, o.id, "wall_type") : std::string("not selected");
      return std::string("none");
    };
    QCOMPARE(QString::fromStdString(draw({2 * M, 2 * M, 0}, {2 * M, 4 * M, 0})), QStringLiteral("interior_board"));
    QCOMPARE(QString::fromStdString(draw({7 * M, 0, 0}, {7 * M, 2 * M, 0})), QStringLiteral("exterior_siding"));
  }

  // docs/lanes/uiwin4.md: from wall to wall in two clicks; an end in the open goes on until it meets one.
  void aWallIsDoneWhereItMeetsAnother() {
    app::MainWindow w;
    shown(w);
    house(w);
    plan(w);
    const auto walls = [&] {
      int n = 0;
      for (const auto& o : w.modeler().document().objects()) n += attribute(w, o.id, "kind") == "wall";
      return n;
    };
    const int before = walls();
    w.activateTool(app::MainWindow::ToolId::Wall);
    click(w.viewport(), {2 * M, 2 * M, 0});
    click(w.viewport(), {2 * M, 4 * M, 0});
    QCOMPARE(walls(), before + 1);
    click(w.viewport(), {5 * M, 4 * M, 0});
    click(w.viewport(), {5 * M, 1 * M, 0});  // in the open: not done
    QCOMPARE(walls(), before + 1);
    click(w.viewport(), {6 * M, 1 * M, 0});  // the outside wall
    QCOMPARE(walls(), before + 3);
    QVERIFY(w.modeler().undo());
    QCOMPARE(walls(), before + 1);
  }

  // The lists of the toolbar only while they are of use, and the tools keep their places.
  void theToolbarShowsWhatIsOfUse() {
    app::MainWindow w;
    shown(w);
    const std::string inner = house(w);
    plan(w);
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({});
    auto* kind = w.findChild<QComboBox*>(QStringLiteral("architectureWallType"));
    auto* fitting = w.findChild<QComboBox*>(QStringLiteral("architectureOpeningFitting"));
    auto* roof = w.findChild<QToolButton*>(QStringLiteral("architectureRoof"));
    QApplication::processEvents();
    QVERIFY(!kind->isVisible() && !fitting->isVisible() && roof->isVisible());
    const QPoint at = roof->pos();
    w.activateTool(app::MainWindow::ToolId::Wall);
    QTRY_VERIFY(kind->isVisible() && !fitting->isVisible());
    w.activateTool(app::MainWindow::ToolId::Opening);
    QTRY_VERIFY(!kind->isVisible() && fitting->isVisible());
    QCOMPARE(roof->pos(), at);
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({inner});  // its own kind in the list
    QTRY_VERIFY(kind->isVisible());
    QCOMPARE(kind->currentData().toString(), QStringLiteral("interior_board"));
    w.setSelection({});
    QTRY_VERIFY(!kind->isVisible());
  }

  // A plan's names: a half bay's in a second row, the rooms' and the openings' off one another and off the symbols.
  // A storey in each row: QtTest gives one row 300 s, and both together came over it on a slow CI machine.
  void aPlansNamesKeepOffOneAnother_data() {
    QTest::addColumn<QString>("storey");  // (a row more: main below names them by the part they are run in)
    QTest::newRow("1FL") << QStringLiteral("1FL");
    QTest::newRow("2FL") << QStringLiteral("2FL");
  }
  void aPlansNamesKeepOffOneAnother() {
    QFETCH(QString, storey);
    const std::string storeyName = storey.toStdString();
    app::MainWindow w;
    w.resize(1500, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openFile(QStringLiteral(SBR_SOURCE_DIR "/examples/example_h.sbr")));
    const auto& document = w.modeler().document();
    for (const char* floor : {storeyName.c_str()}) {
      std::string level;
      for (const auto& l : document.settings().levels)
        if (l.name.find(floor) != std::string::npos) level = l.name;
      run(w, "ui_plan", {{"level", level}});
      w.setSelection({});
      auto& v = w.viewport();
      v.fitAll();
      v.syncNow();
      v.renderNow();
      QCOMPARE(v.noteCrosses(), std::size_t{0});  // base511: nor the lights and meters of the other storey
      std::vector<QRectF> rooms;
      std::string one;
      for (const auto& o : document.objects()) {
        const auto part = o.attributes.find("grid_part");
        if (part != o.attributes.end() && part->second == "label")
          QVERIFY2(v.labelShown(o.id), qPrintable(v.annotationText(o.id)));
        if (attribute(w, o.id, "kind") == "room")
          if (const QRectF r = v.labelPlace(o.id); !r.isNull()) rooms.push_back(r), one = o.id;
      }
      QVERIFY(rooms.size() >= 4);
      const auto tags = v.openingTagRects();
      int over = 0;
      for (std::size_t i = 0; i < rooms.size(); ++i) {
        for (std::size_t k = i + 1; k < rooms.size(); ++k) over += rooms[i].intersects(rooms[k]);
        for (const auto& t : tags)
          if (rooms[i].intersects(t)) ++over, qWarning() << floor << "a room's name and a mark" << rooms[i] << t;
      }
      for (std::size_t i = 0; i < tags.size(); ++i)
        for (std::size_t k = i + 1; k < tags.size(); ++k) 
          if (tags[i].intersects(tags[k])) ++over, qWarning() << floor << "two marks" << tags[i] << tags[k];
      QCOMPARE(over, 0);
      // Every room is picked by its name.
      const QPointF origin = v.toWidget(gp_Pnt(0, 0, 0));
      const double dpr = v.devicePixelRatioF();
      w.activateTool(app::MainWindow::ToolId::Select);
      QStringList others;
      for (const auto& o : document.objects()) {
        if (attribute(w, o.id, "kind") != "room") continue;
        for (const double t : {0.2, 0.5, 0.8}) {
          w.setSelection({});
          v.syncNow();
          v.renderNow();
          const QRectF r = v.labelPlace(o.id);
          if (r.isNull()) continue;
          const QPointF at(r.left() + r.width() * t, r.center().y());
          const QPoint on(qRound(origin.x() + at.x() / dpr), qRound(origin.y() - at.y() / dpr));
          send(v, QEvent::MouseButtonPress, on, Qt::LeftButton, Qt::LeftButton);
          send(v, QEvent::MouseButtonRelease, on, Qt::LeftButton, Qt::NoButton);
          if (w.wholeSelection() == std::vector<doc::ObjectId>{o.id}) continue;
          QString got = QStringLiteral("nothing");
          std::string id = !w.wholeSelection().empty() ? w.wholeSelection().front() : !w.elementSelection().empty() ? w.elementSelection().front().objectId : std::string();
          if (const auto* f = id.empty() ? nullptr : document.find(id)) got = QString::fromStdString(f->name + " / " + attribute(w, id, "kind"));
          others << QStringLiteral("%1 %2 at %3: %4").arg(QString::fromUtf8(level), v.annotationText(o.id)).arg(t).arg(got);
        }
      }
      QVERIFY2(others.isEmpty(), qPrintable(others.join(QStringLiteral("; "))));
    }
  }

  void aWindowAtOnePress() {
    app::MainWindow w;
    shown(w);
    house(w);
    plan(w);
    auto* button = w.findChild<QToolButton*>(QStringLiteral("architectureWindow"));
    QVERIFY(button && button->isVisible());
    QTest::mouseClick(button, Qt::LeftButton);
    click(w.viewport(), {3 * M, 0, 1100});
    bool found = false;
    for (const auto& o : w.modeler().document().objects())
      if (const auto list = w.modeler().openings(o.id); list)
        for (const auto& op : *list) found |= std::abs(op.along - 1690) < 1 && std::abs(op.height - 1170) < 1;
    QVERIFY2(found, qPrintable(w.statusText()));
    QVERIFY(!w.statusText().contains(QStringLiteral("。。")));
    // docs/lanes/uiwin3.md: the wall it is in is selected; a kind picked now is for the next wall, not for this one.
    QCOMPARE(w.wholeSelection().size(), std::size_t{1});
    const std::string host = w.wholeSelection().front(), was = attribute(w, host, "wall_type");
    auto* kind = w.findChild<QComboBox*>(QStringLiteral("architectureWallType"));
    const int board = kind->findData(QStringLiteral("interior_board"));
    kind->setCurrentIndex(board);
    emit kind->activated(board);
    QCOMPARE(attribute(w, host, "wall_type"), was);
    QVERIFY(w.findChild<QToolButton*>(QStringLiteral("architectureDoor")));
  }

  // 工程 in front: a click in the view leaves it there, what is picked named at its foot (lane blankwalk2: the owner's choice; the
  // attributes came in front before).
  void whatIsClickedLeavesTheStages() {
    app::MainWindow w;
    shown(w);
    house(w);
    w.showPermitWorkflow();
    plan(w);
    w.activateTool(app::MainWindow::ToolId::Select);
    QTest::qWait(100);
    auto* steps = w.findChild<app::PanelDock*>(QStringLiteral("permitWorkflowDock"));
    auto* attributes = w.findChild<app::PanelDock*>(QStringLiteral("propertiesDock"));
    QVERIFY(steps && attributes && steps->inFront());
    click(w.viewport(), {1.5 * M, 2 * M, 1100});
    QTRY_VERIFY(!w.selection().empty());
    QTest::qWait(100);
    QVERIFY(steps->inFront());
    auto* picked = steps->findChild<QLabel*>(QStringLiteral("pickedWords"));
    QVERIFY(picked && picked->text().startsWith(QStringLiteral("選んだ物")));
    click(w.viewport(), {9 * M, -1 * M, 1100});
    QTest::qWait(100);
    QVERIFY(steps->inFront());
  }

  // base511: the drawing set is one press away, and it says its key.
  void theDrawingSetHasAButton() {
    app::MainWindow w;
    shown(w);
    auto* button = w.findChild<QToolButton*>(QStringLiteral("architectureSheets"));
    QVERIFY(button && button->isVisible());
    QCOMPARE(button->defaultAction(), w.findChild<QAction*>(QStringLiteral("sheetLayoutAction")));
    QCOMPARE(button->text(), QStringLiteral("図面一式"));
    QVERIFY(button->toolTip().contains(QStringLiteral("Ctrl+Shift+P")));
  }

  void aRoofTakesItsFrameAlong() {
    app::MainWindow w;
    shown(w);
    const json first = run(w, "generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}}}, {"preview", false}, {"expected_revision", w.modeler().history().revision()}});
    double plate = 0;
    for (const auto& l : w.modeler().levels())
      if (l.id == first.at("levels").at("eave_top").get<std::string>()) plate = l.elevation;
    run(w, "create_roof", {{"outline", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}}}, {"kind", "gable"}, {"height", plate}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 455}});
    std::string roof;
    for (const auto& o : w.modeler().document().objects())
      if (attribute(w, o.id, "kind") == "roof") roof = o.id;
    run(w, "generate_frame", {{"replace", first.at("frame")}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", w.modeler().history().revision()}});
    const auto top = [&] {
      double z = 0;
      for (const auto& o : w.modeler().document().objects())
        if (o.attributes.count("frame_key") && !o.shape.IsNull()) z = std::max(z, w.modeler().document().worldBounds(o).CornerMax().Z());
      return z;
    };
    const double before = top();
    const auto steps = w.modeler().history().undoCount();
    auto* chip = w.findChild<QPushButton*>(QStringLiteral("roofFrameStaleChip"));
    w.setSelection({roof});
    auto* pitch = w.findChild<QDoubleSpinBox*>(QStringLiteral("roofSize_pitch"));
    QVERIFY(pitch);
    pitch->setValue(5);
    emit pitch->editingFinished();
    QTRY_VERIFY2_WITH_TIMEOUT(top() > before + 200, qPrintable(w.statusText() + w.lastError()), 20000);
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
    QTest::qWait(1500);
    QVERIFY(chip->isHidden());
    w.modeler().undo();
    QVERIFY(std::abs(top() - before) < 0.5);
    QTest::qWait(1500);
    QVERIFY(chip->isHidden());

    // docs/lanes/compare8.md: selected, "5" and Enter is enough; or the field in the toolbar, at the first press.
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({});
    run(w, "set_view", {{"view", "iso"}});
    w.viewport().fitAll();
    w.viewport().syncNow();
    QTest::qWait(300);
    click(w.viewport(), gp_Pnt(4 * M, 1.5 * M, plate + 0.4 * 1.5 * M + 100));  // as a person does: all its faces are picked
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{roof});
    auto* bar = w.findChild<QDoubleSpinBox*>(QStringLiteral("barRoofPitch"));
    auto* box = w.findChild<QLineEdit*>(QStringLiteral("measurementBox"));
    QTRY_VERIFY(bar && bar->isVisible());
    QCOMPARE(bar->value(), 4.0);
    QCOMPARE(box->text(), QStringLiteral("4"));
    QTest::keyClick(&w.viewport(), Qt::Key_5);
    QTest::keyClick(&w.viewport(), Qt::Key_Return);
    QTRY_VERIFY2_WITH_TIMEOUT(top() > before + 200, qPrintable(w.statusText() + w.lastError()), 20000);
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
    QTRY_COMPARE(bar->value(), 5.0);
    w.modeler().undo();
    QTRY_COMPARE(bar->value(), 4.0);
    QTest::keyClick(&w.viewport(), Qt::Key_9);  // 99: no roof is that steep; nothing changes
    QTest::keyClick(&w.viewport(), Qt::Key_9);
    QTest::keyClick(&w.viewport(), Qt::Key_Return);
    QTest::qWait(200);
    QVERIFY(w.lastError().contains(QStringLiteral("勾配")));
    QCOMPARE(w.modeler().history().undoCount(), steps);
    bar->setValue(4.5);
    emit bar->editingFinished();
    QTRY_COMPARE_WITH_TIMEOUT(w.modeler().roofInfo(roof)->spec.pitch, 4.5, 20000);
    w.setSelection({});
    QTRY_VERIFY(!bar->isVisible());
    QVERIFY(box->text().isEmpty());
    QTest::keyClick(&w.viewport(), Qt::Key_6);  // nothing selected: nobody's pitch
    QTest::keyClick(&w.viewport(), Qt::Key_Return);
    QTest::qWait(200);
    QCOMPARE(w.modeler().roofInfo(roof)->spec.pitch, 4.5);
  }

  // A window selected: its width and height in the toolbar.
  void anOpeningSelectedShowsItsSizeAbove() {
    app::MainWindow w;
    shown(w);
    const std::string inner = house(w);
    run(w, "place_openings", {{"host", inner}, {"at", {2 * M, 2 * M, 1000}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
    const auto all = w.modeler().openings(inner);
    QVERIFY(all && all->size() == 1);
    plan(w);
    w.activateTool(app::MainWindow::ToolId::Select);
    std::vector<app::ElementRef> faces;
    const auto* o = w.modeler().document().find(inner);
    int n = 0;
    for (TopExp_Explorer e(o->shape, TopAbs_FACE); e.More(); e.Next()) {
      ++n;
      app::ElementRef f;
      f.objectId = inner, f.type = TopAbs_FACE, f.index = n;
      const TopoDS_Shape s = w.viewport().elementShape(f);
      if (!s.IsNull() && w.modeler().openingOfFace(inner, TopoDS::Face(s))) faces.push_back(f);
    }
    QVERIFY(!faces.empty());
    w.setElementSelection(faces);
    auto* width = w.findChild<QDoubleSpinBox*>(QStringLiteral("barOpeningWidth"));
    auto* height = w.findChild<QDoubleSpinBox*>(QStringLiteral("barOpeningHeight"));
    QTRY_VERIFY(width && width->isVisible() && height->isVisible());
    QVERIFY(!w.findChild<QComboBox*>(QStringLiteral("architectureWallType"))->isVisible());
    QCOMPARE(width->value(), 800.0);
    QCOMPARE(height->value(), 2000.0);
    width->setValue(700);
    emit width->editingFinished();
    QTRY_COMPARE(w.modeler().openings(inner)->front().width, 700.0);
    QTRY_VERIFY(width->isVisible() && height->isVisible());  // still the one selected
    QCOMPARE(width->value(), 700.0);
    height->setValue(1900);
    emit height->editingFinished();
    QTRY_COMPARE(w.modeler().openings(inner)->front().height, 1900.0);
    QCOMPARE(w.modeler().openings(inner)->front().width, 700.0);
    w.setSelection({});
    QTRY_VERIFY(!width->isVisible());
  }
};

// Lane structfix1: the whole of it takes 270 to 340 s on CI's drawing in software, and Qt stops a test at 300 s. Two ctest tests run this
// program with SBR_UIWIN1_PART=1 and =2, each a part of its own, side by side: 2 has the tests named here, 1 all the others, so a new test
// is in one of them whatever its name. Without it (or with tests named on the command line) everything runs.
namespace {
const QStringList kSecondPart = {QStringLiteral("aPlansNamesKeepOffOneAnother:2FL"), QStringLiteral("aWindowAtOnePress"), QStringLiteral("whatIsClickedLeavesTheStages"),
                                 QStringLiteral("theDrawingSetHasAButton"), QStringLiteral("aRoofTakesItsFrameAlong"), QStringLiteral("anOpeningSelectedShowsItsSizeAbove")};
QStringList testsOfPart(const UiWin1Gui& test, int part) {
  if (part == 2) return kSecondPart;
  static const QStringList own = {QStringLiteral("initTestCase"), QStringLiteral("cleanupTestCase"), QStringLiteral("init"), QStringLiteral("cleanup")};
  QStringList out;
  const QMetaObject* meta = test.metaObject();
  for (int k = meta->methodOffset(); k < meta->methodCount(); ++k) {
    const QMetaMethod method = meta->method(k);
    const QString name = QString::fromLatin1(method.name());
    if (method.methodType() != QMetaMethod::Slot || own.contains(name) || name.endsWith(QStringLiteral("_data")) || kSecondPart.contains(name)) continue;
    out << (name == QStringLiteral("aPlansNamesKeepOffOneAnother") ? name + QStringLiteral(":1FL") : name);
  }
  return out;
}
}  // namespace
int main(int argc, char** argv) {
  QApplication app(argc, argv);
  UiWin1Gui test;
  for (const QString& name : kSecondPart)  // base519: a test renamed and not here was found by CI alone, on its last step
    if (test.metaObject()->indexOfSlot((name.section(QLatin1Char(':'), 0, 0) + QStringLiteral("()")).toLatin1().constData()) < 0) {
      qCritical("kSecondPart names a test that is not there: %s", qPrintable(name));
      return 1;
    }
  QStringList arguments = app.arguments();
  if (const int part = qEnvironmentVariableIntValue("SBR_UIWIN1_PART"); part == 1 || part == 2) arguments << testsOfPart(test, part);
  return QTest::qExec(&test, arguments);
}
#include "test_uiwin1_gui.moc"
