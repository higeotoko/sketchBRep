// Lane guifix4 (docs/lanes/guifix4.md): what was left of lane gui3 and the hands-on run's middle / low findings that
// the screen alone can put right. An opening dragged by the select tool holds to the 455 module, the grid lines, the
// columns' faces and other openings' ends (Shift while dragging: where the hand puts it), and the point it holds to is
// shown. A wall drawn by its tool reaches up to the level just above. The object list names a room by its name and the
// properties an opening by its mark. A floor drawn over a stair is opened for it, a roof drawn fits the walls under it
// (both in the same undo step). Words typed with the input method go to a room's name. A bearing wall's number is not
// given again once its wall is taken away, and the notice says which storey and direction its figures are.
#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QInputMethodEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeWidget>
#include <set>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/BearingWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using app::MainWindow;
using app::Viewport;
using json = nlohmann::json;

namespace {
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons,
          Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, modifiers);
  QApplication::sendEvent(w, &event);
}
void hover(QWidget* w, const QPoint& pos) { send(w, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton); }
// Press at `from`, move there in steps (Shift held while moving when `shift`); `during` runs before the release.
void drag(QWidget* w, const QPoint& from, const QPoint& to, bool shift = false, const std::function<void()>& during = {}) {
  hover(w, from);
  send(w, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
  for (int i = 1; i <= 8; ++i)
    send(w, QEvent::MouseMove, from + (to - from) * i / 8, Qt::NoButton, Qt::LeftButton,
         shift ? Qt::ShiftModifier : Qt::NoModifier);
  if (during) during();
  send(w, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(30);
}
void click(QWidget* w, const QPoint& at) {
  hover(w, at);
  send(w, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(30);
}
json call(api::CommandApi& api, const std::string& command, json args) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
bool closeTo(double a, double b, double tol = 1e-3) { return std::abs(a - b) <= tol; }

// A wall 0 → 6000 on y = 0 with one window 1600 wide in its middle (edges at 2200 and 3800), seen in a plan.
struct Wall {
  MainWindow window;
  Viewport* vp = nullptr;
  doc::ObjectId wall;
  bool setUp() {
    window.resize(1280, 860);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    vp = &window.viewport();
    auto& m = window.modeler();
    const auto walls = m.createTypedWalls({gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0)}, 3000, "exterior_siding", 105, false);
    if (!walls) return false;
    wall = walls->front();
    if (!m.placeOpenings(wall, gp_Dir(0, -1, 0), 1, 1600, 1200, 900, std::nullopt, R"({"type":"sliding_double"})"))
      return false;
    plan();
    return true;
  }
  void plan() {
    doc::CameraState cam;
    cam.eye = {3000, 0, 12000};
    cam.target = {3000, 0, 0};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = 8000;
    vp->restoreCamera(cam);
    vp->lockView(Viewport::StandardView::Top);
    vp->setPlanCut(1500.0);
    window.activateTool(MainWindow::ToolId::Select);
    vp->syncNow();
    QTest::qWait(50);
  }
  doc::Modeler::OpeningInfo opening(std::size_t index = 1) {
    const auto list = window.modeler().openings(wall);
    if (list)
      for (const auto& o : *list)
        if (o.index == index) return o;
    return {};
  }
  double left() { return opening().center.X() - opening().along / 2; }
  double right() { return opening().center.X() + opening().along / 2; }
  QPoint at(double x) { return vp->toWidget(gp_Pnt(x, 0, 1500)); }
};

// Levels 1FL 550 / 2FL 3450 / 軒 6300 and a plan of the first storey (the hands-on run's house).
struct Storey {
  MainWindow window;
  Viewport* vp = nullptr;
  bool setUp(double floor = 550) {
    window.resize(1280, 860);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    vp = &window.viewport();
    if (!window.modeler().setLevels({{"", "1FL", 550}, {"", "2FL", 3450}, {"", "軒", 6300}})) return false;
    view(floor);
    return true;
  }
  void view(double floor) {
    doc::CameraState cam;
    cam.eye = {3640, 3185, 20000};
    cam.target = {3640, 3185, 0};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = 12000;
    vp->restoreCamera(cam);
    vp->lockView(Viewport::StandardView::Top);
    vp->setPlanCut(floor + 1100);
    vp->setWorkOffset(floor);
    window.activateTool(MainWindow::ToolId::Select);
    vp->syncNow();
    QTest::qWait(50);
  }
  QPoint at(double x, double y, double z) { return vp->toWidget(gp_Pnt(x, y, z)); }
  // Clicks the corners and back to the first one (a closed outline), with the tool active.
  void outline(const std::vector<gp_Pnt>& corners) {
    for (const gp_Pnt& p : corners) click(vp, at(p.X(), p.Y(), p.Z()));
    click(vp, at(corners.front().X(), corners.front().Y(), corners.front().Z()));
    QTest::qWait(50);
  }
  std::vector<const doc::Object*> walls() {
    std::vector<const doc::Object*> out;
    for (const auto& o : window.modeler().document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") out.push_back(&o);
    return out;
  }
};
}  // namespace

class GuiFix4 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // 1. The 455 module (no grid): an end lands on a multiple of 455 from the wall's end; the point is shown while
  // dragging and named on the status line. Shift while dragging: where the hand puts it.
  void openingDragHoldsToTheModule() {
    Wall h;
    QVERIFY(h.setUp());
    auto& m = h.window.modeler();
    const auto steps = m.history().undoCount();
    bool shown = false;
    QString during;
    drag(h.vp, h.at(3000), h.at(3300), false, [&] {
      shown = h.vp->shownSnap().valid();
      during = h.window.statusText();
    });
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(shown, qPrintable(during));
    QVERIFY2(during.contains(QStringLiteral("モジュール 455 mm に吸い付き")), qPrintable(during));
    const double l = h.left(), r = h.right();
    const auto onModule = [](double x) { return closeTo(std::remainder(x, 455.0), 0.0); };
    QVERIFY2(onModule(l) || onModule(r), qPrintable(QStringLiteral("edges %1 %2").arg(l).arg(r)));
    QVERIFY(!h.vp->shownSnap().valid());  // gone with the drag

    // Shift while dragging: exactly where the hand put it (to a few mm of a pixel), not on the module.
    QVERIFY(m.undo());
    h.vp->syncNow();
    drag(h.vp, h.at(3000), h.at(3300), true, [&] { during = h.window.statusText(); });
    QVERIFY2(!during.contains(QStringLiteral("に吸い付き")), qPrintable(during));
    QVERIFY2(std::abs(h.left() - 2500) < 25, qPrintable(QStringLiteral("left %1").arg(h.left())));
  }

  // 1. A grid line, a column's face and another opening's end (on a parallel wall) win over the module.
  void openingDragHoldsToGridColumnAndOpenings() {
    Wall h;
    QVERIFY(h.setUp());
    auto& m = h.window.modeler();
    api::CommandApi api{m};
    // X1 at 500, X2 at 2320, X3 at 4140: the left edge (2200) dragged 100 right comes 20 short of X2.
    QVERIFY(m.createGridLines(gp_Pnt(500, -2000, 0), {1820, 1820}, {4000}));
    h.vp->syncNow();
    QString during;
    drag(h.vp, h.at(3000), h.at(3100), false, [&] { during = h.window.statusText(); });
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QVERIFY2(during.contains(QStringLiteral("通り芯 X2 に吸い付き")), qPrintable(during));
    QVERIFY2(closeTo(h.left(), 2320), qPrintable(QStringLiteral("left %1").arg(h.left())));
    QVERIFY(m.undo());
    QVERIFY(m.undo());  // the grid

    // A column (105 square) standing in the wall at 1000-1105: the left edge dragged to 30 past its right face.
    const json box = call(api, "create_box", {{"origin", {1000, -52.5, 0}}, {"width", 105}, {"depth", 105}, {"height", 3000}});
    const std::string column = box.value("id", std::string());
    QVERIFY(!column.empty());
    QVERIFY(m.setAttribute({column}, "kind", "column"));
    h.vp->syncNow();
    drag(h.vp, h.at(3000), h.at(3000 - (2200 - 1135)), false, [&] { during = h.window.statusText(); });
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QVERIFY2(during.contains(QStringLiteral("柱の面 に吸い付き")), qPrintable(during));
    QVERIFY2(closeTo(h.left(), 1105), qPrintable(QStringLiteral("left %1").arg(h.left())));
    QVERIFY(m.undo());
    QVERIFY(m.undo());  // the column's kind
    QVERIFY(m.undo());  // the column

    // A wall in front (y = 2000) with a window whose left end is at 2620: this one's left edge dragged to 2640.
    const auto front = m.createTypedWalls({gp_Pnt(0, 2000, 0), gp_Pnt(6000, 2000, 0)}, 3000, "exterior_siding", 105, false);
    QVERIFY(front);
    QVERIFY(m.placeOpeningAt(front->front(), gp_Dir(0, -1, 0), gp_Pnt(3000, 2000, 1500), 760, 1200, 900));
    h.vp->syncNow();
    drag(h.vp, h.at(3000), h.at(3440), false, [&] { during = h.window.statusText(); });
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QVERIFY2(during.contains(QStringLiteral("ほかの壁の開口の端 に吸い付き")), qPrintable(during));
    QVERIFY2(closeTo(h.left(), 2620), qPrintable(QStringLiteral("left %1").arg(h.left())));
  }

  // 2. The wall tool: drawn on 1FL the walls reach up to 2FL (and stand on both levels); unticked: the height.
  void wallToolReachesTheLevelAbove() {
    Storey s;
    QVERIFY(s.setUp());
    auto& m = s.window.modeler();
    s.window.activateTool(MainWindow::ToolId::Wall);
    QVERIFY2(s.window.statusText().contains(QStringLiteral("上端 2FL")) ||
                 s.window.wallTool().settingsText().contains(QStringLiteral("上端 2FL")),
             qPrintable(s.window.wallTool().settingsText()));
    click(s.vp, s.at(0, 0, 550));
    click(s.vp, s.at(3640, 0, 550));
    QTest::keyClick(s.vp, Qt::Key_Return);
    QTest::qWait(50);
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(s.walls().size(), std::size_t(1));
    const doc::Object* wall = s.walls().front();
    const Bnd_Box b = m.document().worldBounds(*wall);
    QVERIFY2(closeTo(b.CornerMax().Z(), 3450, 0.5) && closeTo(b.CornerMin().Z(), 550, 0.5),
             qPrintable(QStringLiteral("%1 - %2").arg(b.CornerMin().Z()).arg(b.CornerMax().Z())));
    std::string level2;
    for (const auto& l : m.levels())
      if (l.name == "2FL") level2 = l.id;
    QCOMPARE(wall->attributes.at("top_level"), level2);
    // It follows the level: 2FL up by 100, the wall 100 taller.
    auto levels = m.levels();
    for (auto& l : levels)
      if (l.name == "2FL") l.elevation = 3550;
    QVERIFY(m.setLevels(levels));
    QVERIFY(closeTo(m.document().worldBounds(*s.walls().front()).CornerMax().Z(), 3550, 0.5));

    // The level not wanted: the settings' height.
    auto settings = s.window.wallTool().settings();
    settings.topToNextLevel = false;
    s.window.wallTool().setSettings(settings);
    s.window.activateTool(MainWindow::ToolId::Wall);
    click(s.vp, s.at(0, 3000, 550));
    click(s.vp, s.at(3640, 3000, 550));
    QTest::keyClick(s.vp, Qt::Key_Return);
    QTest::qWait(50);
    QCOMPARE(s.walls().size(), std::size_t(2));
    QVERIFY(closeTo(m.document().worldBounds(*s.walls().back()).CornerMax().Z(), 550 + settings.height, 0.5));
  }

  // 3. The object list names a room by its name; the properties name an opening by its mark.
  void listNamesRoomsAndOpenings() {
    Storey s;
    QVERIFY(s.setUp());
    auto& m = s.window.modeler();
    api::CommandApi api{m};
    const json made = call(api, "create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 6370}, {0, 6370}, {0, 0}}},
                                                {"type", "exterior_siding"}, {"base", 550}, {"height", 2900}});
    std::string south;  // the wall on y = 0
    for (const auto& id : made.at("ids"))
      if (m.document().worldBounds(*m.document().find(id.get<std::string>())).CornerMax().Y() < 300) south = id.get<std::string>();
    QVERIFY(!south.empty());
    call(api, "place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2000, 0, 1500}}, {"width", 1690},
                                 {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
    const std::string room = call(api, "create_room", {{"at", {3640, 3185}}, {"base", 550}, {"name", "居間"}}).value("id", std::string());
    QVERIFY(!room.empty());
    QApplication::processEvents();
    QTreeWidgetItem* found = nullptr;
    for (QTreeWidget* tree : s.window.findChildren<QTreeWidget*>())
      for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, Qt::UserRole).toString() == QString::fromStdString(room)) found = *it;
    QVERIFY(found);
    QCOMPARE(found->text(0), QStringLiteral("居間"));
    QVERIFY(m.document().find(room)->name != "居間");  // the stored name (the AI's) is as it was
    // Renamed: the list follows.
    QVERIFY(m.setAnnotationText(room, "台所"));
    s.window.setSelection({room});
    QApplication::processEvents();
    QCOMPARE(found->text(0), QStringLiteral("台所"));

    s.window.setSelection({south});
    QApplication::processEvents();
    bool marked = false;
    for (QLabel* label : s.window.findChildren<QLabel*>())
      if (label->isVisible() && label->text().startsWith(QStringLiteral("開口 1（A"))) marked = true;
    QVERIFY(marked);
  }

  // 6. A floor drawn over a stair is opened for it (the same undo step); a roof drawn fits the walls under it.
  void floorOverAStairAndRoofOverWalls() {
    Storey s;
    QVERIFY(s.setUp(3450));
    auto& m = s.window.modeler();
    api::CommandApi api{m};
    call(api, "create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 6370}, {0, 6370}, {0, 0}}},
                              {"type", "exterior_siding"}, {"base", 3450}, {"height", 2850}});
    const json stair = call(api, "create_stair", {{"path", {{1000, 1000}, {1000, 4640}}}, {"base", 550}, {"top", 3450},
                                                  {"width", 800}, {"open_floor", false}});
    const std::string stairId = stair.value("id", std::string());
    QVERIFY(!stairId.empty());
    QVERIFY(m.stairInfo(stairId)->openedSlabs.empty());
    const auto steps = m.history().undoCount();
    s.window.activateTool(MainWindow::ToolId::Slab);
    s.outline({gp_Pnt(0, 0, 3450), gp_Pnt(7280, 0, 3450), gp_Pnt(7280, 6370, 3450), gp_Pnt(0, 6370, 3450)});
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(m.stairInfo(stairId)->openedSlabs.size(), std::size_t(1));
    QVERIFY2(s.window.statusText().contains(QStringLiteral("階段 1 か所の上に開口")), qPrintable(s.window.statusText()));
    QVERIFY(m.undo());
    QVERIFY(m.stairInfo(stairId)->openedSlabs.empty());

    // The roof on the eaves (6300): the walls under it reach its underside (gable triangles closed), one step.
    s.view(6300);
    const auto before = m.history().undoCount();
    s.window.activateTool(MainWindow::ToolId::Roof);
    s.outline({gp_Pnt(0, 0, 6300), gp_Pnt(7280, 0, 6300), gp_Pnt(7280, 6370, 6300), gp_Pnt(0, 6370, 6300)});
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.history().undoCount(), before + 1);
    int fitted = 0;
    for (const doc::Object* w : s.walls()) fitted += w->attributes.count("top_roof") ? 1 : 0;
    QCOMPARE(fitted, 4);
    QVERIFY2(s.window.statusText().contains(QStringLiteral("屋根の下面に合わせました")), qPrintable(s.window.statusText()));
    QVERIFY(m.undo());
    for (const doc::Object* w : s.walls()) QVERIFY(!w->attributes.count("top_roof"));
  }

  // 6. The room tool takes the input method's words (日本語) for the room's name.
  void roomNameFromTheInputMethod() {
    Storey s;
    QVERIFY(s.setUp());
    s.window.activateTool(MainWindow::ToolId::Room);
    QVERIFY(s.vp->testAttribute(Qt::WA_InputMethodEnabled));
    QInputMethodEvent composing(QStringLiteral("だいどころ"), {});
    QApplication::sendEvent(s.vp, &composing);
    QInputMethodEvent committed;
    committed.setCommitString(QStringLiteral("台所"));
    QApplication::sendEvent(s.vp, &committed);
    QCOMPARE(s.window.measurementBox()->text(), QStringLiteral("台所"));
    s.window.activateTool(MainWindow::ToolId::Select);
    QVERIFY(!s.vp->testAttribute(Qt::WA_InputMethodEnabled));
  }

  // 5. A bearing wall's notice names the storey and direction; a number taken away is not given again.
  void bearingWallNumbersAndDirection() {
    constexpr double M = 910;
    MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":2}})"));
    double fl1 = 0, fl2 = 0;
    for (const auto& l : m.levels()) {
      if (l.name.size() >= 3 && l.name.compare(l.name.size() - 3, 3, "1FL") == 0) fl1 = l.elevation;
      if (l.name.size() >= 3 && l.name.compare(l.name.size() - 3, 3, "2FL") == 0) fl2 = l.elevation;
    }
    const std::string interior = call(api, "create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                                                           {"height", fl2 - fl1}, {"base", fl1}}).at("ids")[0];
    const json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                        {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    json floor2 = floor;
    floor2["id"] = "2";
    floor2["name"] = "2階";
    call(api, "set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                                   {"input_basis", "GUI テストの仮想入力"}, {"floors", {floor, floor2}}, {"walls", json::array()}}}});
    const auto put = [&](int interval) {
      w.setSelection({interior});
      QApplication::processEvents();
      auto* choice = w.findChild<QComboBox*>(QStringLiteral("bearingWallInterval"));
      auto* kind = w.findChild<QComboBox*>(QStringLiteral("bearingWallKind"));
      auto* verified = w.findChild<QCheckBox*>(QStringLiteral("bearingWallVerified"));
      auto* apply = w.findChild<QPushButton*>(QStringLiteral("bearingWallApply"));
      if (!choice || !kind || !verified || !apply) return false;
      choice->setCurrentIndex(interval);
      kind->setCurrentIndex(kind->findData(QStringLiteral("brace_single_45x90")) >= 0 ? kind->findData(QStringLiteral("brace_single_45x90"))
                                                                                       : kind->findData(QStringLiteral("brace_cross_45x90")));
      verified->setChecked(true);
      apply->click();
      return true;
    };
    QVERIFY(put(0));
    QTRY_COMPARE(construction::bearingWalls(m).at("count").get<int>(), 1);
    QCOMPARE(construction::bearingWalls(m).at("walls")[0].at("id").get<std::string>(), std::string("bw1"));
    QVERIFY2(w.statusText().contains(QStringLiteral("1階 Y 方向の壁量")), qPrintable(w.statusText()));
    QVERIFY(put(1));
    QTRY_COMPARE(construction::bearingWalls(m).at("count").get<int>(), 2);
    call(api, "remove_bearing_wall", {{"id", "bw1"}, {"preview", false}, {"expected_revision", m.history().revision()}});
    QCOMPARE(construction::bearingWalls(m).at("count").get<int>(), 1);
    // bw1 taken away: the next one is bw3, not bw1 again.
    QVERIFY(put(2));
    QTRY_COMPARE(construction::bearingWalls(m).at("count").get<int>(), 2);
    std::set<std::string> ids;
    const json listed = construction::bearingWalls(m);  // kept: a temporary's members are not walked
    for (const auto& row : listed.at("walls")) ids.insert(row.at("id").get<std::string>());
    QCOMPARE(ids, (std::set<std::string>{"bw2", "bw3"}));
  }
};

QTEST_MAIN(GuiFix4)
#include "test_guifix4_gui.moc"
