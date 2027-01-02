// Lane guidefix1 (docs/lanes/guidefix1.md): the faults of docs/lanes/guide2.md that are the screen's, each as a person meets it.
#include <map>
#include <set>
#include <QtTest/QtTest>
#include <QAbstractButton>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include <Bnd_Box.hxx>
#include "AiBridge.h"
#include "MainWindow.h"
#include "PropertiesPanel.h"
#include "Viewport.h"
#include "sbr/BearingWall.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteFence.h"
using namespace sbr;
using app::MainWindow;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
bool shown(MainWindow& w) {
  w.resize(1400, 900);
  w.show();
  return QTest::qWaitForWindowExposed(&w);
}
json run(MainWindow& w, const std::string& command, const json& args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
// Runs `step` on the modal dialog (or message box) named `name` once it is up; `seen` tells it was.
void whenDialog(const char* name, bool* seen, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer(qApp);
  QObject::connect(timer, &QTimer::timeout, [timer, name = QString::fromLatin1(name), seen, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    for (QWidget* top : QApplication::topLevelWidgets())  // (「耐力壁を入れる」 stays beside the view: lane blankwalk5)
      if (!dialog && top->isVisible() && top->objectName() == name) dialog = qobject_cast<QDialog*>(top);
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    *seen = true;
    step(dialog);
    if (dialog->isVisible()) dialog->reject();
  });
  timer->start(30);
}
std::string roof(MainWindow& w) {
  return run(w, "create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}}).at("id");
}
void rooms(MainWindow& w) {
  run(w, "create_grid", {{"x_spacings", std::vector<double>(8, M)}, {"y_spacings", std::vector<double>(8, M)}});
  run(w, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
  run(w, "layout_storey", {{"level", "1FL"}, {"preview", false},
                           {"rooms", {{{"name", "A"}, {"rect", {"X1", "Y1", "X5", "Y5"}}, {"finish", {{"wall", "クロス"}}}}, {{"name", "B"}, {"rect", {"X5", "Y1", "X9", "Y5"}}}}}});
}
std::vector<doc::ObjectId> ofKind(MainWindow& w, const std::string& kind) {
  std::vector<doc::ObjectId> out;
  for (const auto& o : w.modeler().document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == kind) out.push_back(o.id);
  return out;
}
// The menu's command whose words start with `text`.
void trigger(MainWindow& w, const QString& text) {
  for (auto* a : w.findChildren<QAction*>())
    if (a->text().startsWith(text)) return a->trigger();
  QFAIL(qPrintable(text));
}
void typed(MainWindow& w, const QString& text) {
  w.measurementBox()->setText(text);
  QTest::keyClick(w.measurementBox(), Qt::Key_Return);
}
}  // namespace

class GuiGuideFix1 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { QSettings().clear(); }

  // 4: the roof's build-up chosen after its load: told in a window that stays, the load carried on.
  void roofTypeTellsWhatBecameOfTheLoad() {
    MainWindow w;
    QVERIFY(shown(w));
    const std::string id = roof(w);
    run(w, "set_load_inputs", {{"parts", {{"roof:", {{"n_m2", 350}, {"source", "製品の資料"}}}}}});
    w.setSelection({id});
    auto* type = w.findChild<QComboBox*>(QStringLiteral("roofBuildUp"));
    QVERIFY(type && type->findData(QStringLiteral("slate")) >= 0);
    type->setCurrentIndex(type->findData(QStringLiteral("slate")));
    emit type->activated(type->currentIndex());
    QTRY_VERIFY(w.findChild<QMessageBox*>(QStringLiteral("loadsNoteBox")));
    auto* box = w.findChild<QMessageBox*>(QStringLiteral("loadsNoteBox"));
    QVERIFY2(box->text().contains(QStringLiteral("引き継ぎました")), qPrintable(box->text()));
    QVERIFY(box->findChild<QPushButton*>(QStringLiteral("loadsNoteOpen")));
    box->close();
    bool kept = false;
    for (const auto& [key, choice] : doc::loadInputsOf(w.modeler().document())) kept |= key == "roof:slate";
    QVERIFY(kept);
  }

  // 8: the workflow's fence button asks which; 塀なし is one press.
  void fenceButtonOffersNone() {
    MainWindow w;
    QVERIFY(shown(w));
    const std::string site = run(w, "create_polygon", {{"points", {{0, 0, 0}, {9000, 0, 0}, {9000, 9000, 0}, {0, 9000, 0}}}}).at("id");
    run(w, "set_site_boundary", {{"outline", site}, {"source", "測量図"}});
    w.setSelection({});
    w.showPermitWorkflow();
    auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(0);
    QTreeWidgetItem* row = nullptr;
    for (QTreeWidgetItemIterator it(checks); *it; ++it)
      if ((*it)->text(0) == QStringLiteral("塀") || (*it)->text(1) == QStringLiteral("塀")) row = *it;
    QVERIFY(row);
    checks->setCurrentItem(row);
    QCOMPARE(edit->text(), QStringLiteral("塀を描く・塀なし"));
    bool seen = false;
    whenDialog("siteFenceChoice", &seen, [](QDialog* d) { d->findChild<QPushButton*>(QStringLiteral("siteFenceChoiceNone"))->click(); });
    edit->click();
    QTRY_VERIFY(seen);
    QTRY_VERIFY(doc::siteFencesOf(w.modeler().document()).none);
    QVERIFY(w.modeler().undo());
    QVERIFY(!doc::siteFencesOf(w.modeler().document()).none);
  }

  // 9: a panel made a window of its own stands beside where it was.
  void floatedPanelIsBesideItsPlace() {
    MainWindow w;
    QVERIFY(shown(w));
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("propertiesDock"));
    QVERIFY(dock && !dock->isFloating());
    const QRect was(dock->mapToGlobal(QPoint(0, 0)), dock->size());
    auto* detach = dock->findChild<QAbstractButton*>(QStringLiteral("panelFloatButton"));
    QVERIFY(detach);
    detach->click();
    QVERIFY(dock->isFloating());
    QTest::qWait(100);
    const QRect now = dock->frameGeometry();
    const QRect both = now.intersected(was);
    QVERIFY2(both.width() * both.height() < was.width() * was.height() / 4,
             qPrintable(QStringLiteral("%1,%2 %3x%4").arg(now.x()).arg(now.y()).arg(now.width()).arg(now.height())));
  }

  // 11: walls selected together: the bays marked in one window, one undo step.
  void bearingWallsOfSeveralWallsAtOnce() {
    MainWindow w;
    QVERIFY(shown(w));
    run(w, "create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"closed", true}, {"thickness", 120}, {"height", 2700}, {"base", 600}});
    const auto made = w.modeler().generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":1}})");
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    const auto braces = [&] {
      return json::parse(std::get<doc::GroupNode>(w.modeler().document().find(frame)->recipe.base).constructionFrame).at("inputs").value("braces", json::array()).size();
    };
    run(w, "set_wall_calculation", {{"inputs", {{"height_m", 5.0}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "t"}, {"walls", json::array()},
        {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"wind_x_m2", 8}, {"wind_y_m2", 12}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}, {"walls_complete", true}, {"weight_kn", 40}}}}}}});
    const auto walls = ofKind(w, "wall");
    QVERIFY(walls.size() >= 2);
    QCOMPARE(braces(), std::size_t(0));
    w.setSelection({walls[0], walls[1]});
    QTRY_VERIFY(w.findChild<QPushButton*>(QStringLiteral("bearingWallsOpen")));
    bool seen = false;
    int marked = 0;
    whenDialog("bearingWallDialog", &seen, [&](QDialog* d) {
      auto* places = d->findChild<QListWidget*>(QStringLiteral("bearingWallDialogPlaces"));
      if (!places) return;
      auto* ok = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      if (ok->isEnabled()) return;  // nothing marked yet
      for (int i = 0; i < places->count() && marked < 3; i += 2)
        if (places->item(i)->flags() & Qt::ItemIsUserCheckable) places->item(i)->setCheckState(Qt::Checked), ++marked;
      ok->click();
    });
    w.findChild<QPushButton*>(QStringLiteral("bearingWallsOpen"))->click();
    QTRY_VERIFY_WITH_TIMEOUT(seen, 10000);
    QCOMPARE(marked, 3);
    if (auto* box = w.findChild<QMessageBox*>(QStringLiteral("bearingWallsRefusedBox"))) QFAIL(qPrintable(box->text()));
    QTRY_COMPARE_WITH_TIMEOUT(braces(), std::size_t(3), 20000);
    QVERIFY2(w.statusText().contains(QStringLiteral("3 か所")), qPrintable(w.statusText()));
    QVERIFY(w.modeler().undo());
    QCOMPARE(braces(), std::size_t(0));
  }

  // Lane trialguide1: the walls just put in are enough: 「壁入力完了」 is ticked with them (no second visit to 木造の壁量), said
  // on the status line, and one Ctrl+Z takes both back.
  // Lane trialwalk1: with no 入力根拠 the quantity is not worked out, and the status line says so.
  void bearingWallsEnoughMarkTheStoreyComplete_data() {
    QTest::addColumn<QString>("basis");
    QTest::newRow("with the basis") << QStringLiteral("t");
    QTest::newRow("no basis") << QString();
  }
  void bearingWallsEnoughMarkTheStoreyComplete() {
    QFETCH(QString, basis);
    MainWindow w;
    QVERIFY(shown(w));
    run(w, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"thickness", 120}, {"height", 2700}, {"base", 600}});
    const auto made = w.modeler().generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":1}})");
    QVERIFY2(made, made.error().c_str());
    run(w, "set_wall_calculation", {{"inputs", {{"height_m", 5.0}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", basis.toStdString()}, {"walls", json::array()},
        {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"wind_x_m2", 9}, {"wind_y_m2", 13}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}, {"walls_complete", false}, {"weight_kn", 8}}}}}}});
    const auto complete = [&w] {
      return json::parse(w.modeler().document().settings().wallCalculation).at("floors")[0].value("walls_complete", false);
    };
    QVERIFY(!complete());
    const auto walls = ofKind(w, "wall");
    QCOMPARE(walls.size(), std::size_t(4));
    w.setSelection(walls);
    QTRY_VERIFY(w.findChild<QPushButton*>(QStringLiteral("bearingWallsOpen")));
    bool seen = false;
    int marked = 0;
    whenDialog("bearingWallDialog", &seen, [&](QDialog* d) {
      auto* places = d->findChild<QListWidget*>(QStringLiteral("bearingWallDialogPlaces"));
      auto* verified = d->findChild<QCheckBox*>(QStringLiteral("bearingWallDialogVerified"));
      auto* kind = d->findChild<QComboBox*>(QStringLiteral("bearingWallDialogKind"));
      if (!places || !verified || !kind) return;
      kind->setCurrentIndex(kind->findData(QStringLiteral("brace_cross_45x90")));
      verified->setChecked(true);
      std::set<std::string> done;  // one place in each of the four walls
      for (int i = 0; i < places->count(); ++i) {
        if (!(places->item(i)->flags() & Qt::ItemIsUserCheckable)) continue;
        const json args = json::parse(places->item(i)->data(Qt::UserRole).toString().toStdString());
        if (done.insert(args.at("wall").get<std::string>()).second) places->item(i)->setCheckState(Qt::Checked), ++marked;
      }
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    w.findChild<QPushButton*>(QStringLiteral("bearingWallsOpen"))->click();
    QTRY_VERIFY_WITH_TIMEOUT(seen, 10000);
    QCOMPARE(marked, 4);
    if (auto* box = w.findChild<QMessageBox*>(QStringLiteral("bearingWallsRefusedBox"))) QFAIL(qPrintable(box->text()));
    if (basis.isEmpty()) {
      QTRY_VERIFY2_WITH_TIMEOUT(w.statusText().contains(QStringLiteral("入力根拠")), qPrintable(w.statusText()), 20000);
      QVERIFY(!complete());
      return;
    }
    QTRY_VERIFY2_WITH_TIMEOUT(complete(), qPrintable(w.statusText()), 20000);
    QVERIFY2(w.statusText().contains(QStringLiteral("壁入力完了")), qPrintable(w.statusText()));
    QVERIFY(w.modeler().undo());
    QVERIFY(!complete());
    QCOMPARE(construction::bearingWalls(w.modeler()).at("count").get<int>(), 0);
  }

  // 12: rooms selected together: one row changes them all.
  void finishesOfSeveralRooms() {
    MainWindow w;
    QVERIFY(shown(w));
    rooms(w);
    const auto ids = ofKind(w, "room");
    QCOMPARE(ids.size(), std::size_t(2));
    w.setSelection(ids);
    auto* wall = w.findChild<QLineEdit*>(QStringLiteral("roomsFinish_wall"));
    auto* floor = w.findChild<QLineEdit*>(QStringLiteral("roomsFinish_floor"));
    QVERIFY(wall && floor);
    QVERIFY(wall->text().isEmpty() && wall->placeholderText().contains(QStringLiteral("室ごとに違う")));
    emit wall->editingFinished();  // left as it is: nothing changes
    QTest::qWait(30);
    QCOMPARE(doc::roomFinishOf(*w.modeler().document().find(ids[0])).wall.empty() && doc::roomFinishOf(*w.modeler().document().find(ids[1])).wall.empty(), false);
    floor = w.findChild<QLineEdit*>(QStringLiteral("roomsFinish_floor"));  // (the rows are made anew when the window settles)
    QVERIFY(floor);
    floor->setText(QStringLiteral("フローリング t12"));
    emit floor->editingFinished();
    for (const auto& id : ids) QTRY_COMPARE(doc::roomFinishOf(*w.modeler().document().find(id)).floor, std::string("フローリング t12"));
    QTest::qWait(50);
    auto* height = w.findChild<QLineEdit*>(QStringLiteral("roomsFinish_ceiling_height"));
    QVERIFY(height);
    height->setText(QStringLiteral("2.4m"));
    emit height->editingFinished();
    for (const auto& id : ids) QTRY_COMPARE(doc::roomFinishOf(*w.modeler().document().find(id)).ceilingHeight, 2400.0);
    QVERIFY(w.modeler().undo());
    for (const auto& id : ids) QCOMPARE(doc::roomFinishOf(*w.modeler().document().find(id)).ceilingHeight, 0.0);
  }

  // 13: a rectangle's first corner by numbers; the size is still the size once one is drawn.
  void rectangleCornerByNumbers() {
    MainWindow w;
    QVERIFY(shown(w));
    w.viewport().setStandardView(app::Viewport::StandardView::Top);
    w.activateTool(MainWindow::ToolId::Rectangle);
    typed(w, QStringLiteral("-3000,-2000"));
    typed(w, QStringLiteral("13000,13500"));
    QCOMPARE(w.modeler().document().objects().size(), std::size_t(1));
    const auto bounds = [&](std::size_t i) {
      std::array<double, 6> b{};
      const auto& o = w.modeler().document().objects()[i];
      w.modeler().document().worldBounds(o).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
      return b;
    };
    auto b = bounds(0);
    QVERIFY(std::abs(b[0] + 3000) < 1 && std::abs(b[1] + 2000) < 1 && std::abs(b[3] - 10000) < 1 && std::abs(b[4] - 11500) < 1);
    typed(w, QStringLiteral("5000,4000"));  // the one just drawn takes the size, as before
    QCOMPARE(w.modeler().document().objects().size(), std::size_t(1));
    b = bounds(0);
    QVERIFY(std::abs(b[0] + 3000) < 1 && std::abs(b[3] - 2000) < 1 && std::abs(b[4] - 2000) < 1);
    typed(w, QStringLiteral("[20000,0]"));  // brackets: the next one's place
    typed(w, QStringLiteral("1000,1000"));
    QCOMPARE(w.modeler().document().objects().size(), std::size_t(2));
    b = bounds(1);
    QVERIFY(std::abs(b[0] - 20000) < 1 && std::abs(b[3] - 21000) < 1);
    // Lane trialwalk1: one far larger than the view is shown whole; its edges were all outside, as if nothing had been made.
    typed(w, QStringLiteral("[-90000,-90000]"));
    typed(w, QStringLiteral("180000,180000"));
    QCOMPARE(w.modeler().document().objects().size(), std::size_t(3));
    for (const double at : {-90000.0, 90000.0}) {
      const auto p = w.viewport().project(gp_Pnt(at, at, 0));
      const auto big = bounds(2);
      doc::CameraState eye;
      w.viewport().storeCamera(eye);
      QVERIFY2(p.x >= 0 && p.y >= 0 && p.x <= w.viewport().width() && p.y <= w.viewport().height(),
               qPrintable(QStringLiteral("%1, %2 in %3 x %4; rectangle %5..%6; eye %7, target %8, scale %9; %10")
                              .arg(p.x).arg(p.y).arg(w.viewport().width()).arg(w.viewport().height()).arg(big[0]).arg(big[3])
                              .arg(eye.eye[2]).arg(eye.target[0]).arg(eye.scale).arg(w.statusText())));
    }
  }
  void gridAtAPlaceOfItsOwn() {
    MainWindow w;
    QVERIFY(shown(w));
    bool seen = false;
    whenDialog("gridDialog", &seen, [](QDialog* d) {
      d->findChild<QLineEdit*>(QStringLiteral("gridSpacingX"))->setText(QStringLiteral("910*4"));
      d->findChild<QLineEdit*>(QStringLiteral("gridSpacingY"))->setText(QStringLiteral("910*2"));
      d->findChild<QLineEdit*>(QStringLiteral("gridOriginX"))->setText(QStringLiteral("2000"));
      d->findChild<QLineEdit*>(QStringLiteral("gridOriginY"))->setText(QStringLiteral("-1000"));
      d->accept();
    });
    trigger(w, QStringLiteral("通り芯を作成"));
    QVERIFY(seen);
    double x = 0, y = 0;
    for (const auto& o : w.modeler().document().objects())
      if (const auto* g = std::get_if<doc::GuideLine>(&o.recipe.base)) {
        const auto p = g->point.Transformed(w.modeler().document().worldTransform(o));
        if (o.name == "X1") x = p.X();
        if (o.name == "Y1") y = p.Y();
      }
    QCOMPARE(x, 2000.0);
    QCOMPARE(y, -1000.0);
  }

  // 14: a file with a section opened: the section palette is not over the menus and toolbars.
  void sectionPaletteLeavesTheToolbars() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("s.sbr"));
    {
      MainWindow w;
      QVERIFY(shown(w));
      run(w, "create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 1000}});
      run(w, "set_section", {{"origin", {0, 500, 0}}, {"normal", {0, -1, 0}}});
      QVERIFY(w.saveFile(path));
    }
    MainWindow w;
    QVERIFY(shown(w));
    QVERIFY(w.openFile(path));
    QDockWidget* palette = nullptr;
    for (auto* d : w.findChildren<QDockWidget*>())
      if (d->isFloating() && d->isVisible() && d->windowTitle().contains(QStringLiteral("断面"))) palette = d;
    QVERIFY(palette);
    QTest::qWait(100);
    const QRect box = palette->frameGeometry();
    for (auto* bar : w.findChildren<QToolBar*>(QString(), Qt::FindDirectChildrenOnly)) {
      if (!bar->isVisible() || bar->isFloating()) continue;
      const QRect r(bar->mapToGlobal(QPoint(0, 0)), bar->size());
      QVERIFY2(!r.intersects(box), qPrintable(bar->objectName()));
    }
    QVERIFY(!QRect(w.menuBar()->mapToGlobal(QPoint(0, 0)), w.menuBar()->size()).intersects(box));
  }

  // 15: the wall is picked where it is pressed, also once a frame stands inside it (its hidden edges came first).
  void aWallIsPickedOverItsFrame() {
    MainWindow w;
    QVERIFY(shown(w));
    run(w, "set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
    run(w, "create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"closed", true}, {"thickness", 160}, {"height", 2700}, {"base", 600}});
    const auto made = w.modeler().generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":1}})");
    QVERIFY2(made, made.error().c_str());
    w.viewport().lockView(app::Viewport::StandardView::Front);
    w.viewport().fitAll();
    QTest::qWait(300);
    w.activateTool(MainWindow::ToolId::Select);
    // Along the south wall, every 100 mm: the kinds picked (the whole frame counts as "frame").
    const auto kinds = [&](Qt::KeyboardModifiers modifiers) {
      std::map<std::string, int> got;
      for (double x = 300; x < 6 * M - 200; x += 100) {
        const auto at = w.viewport().project(gp_Pnt(x, -80, 1700));
        w.setSelection({});
        QTest::mouseClick(&w.viewport(), Qt::LeftButton, modifiers, QPoint(qRound(at.x), qRound(at.y)));
        const auto selected = w.selection();
        const auto* o = selected.size() == 1 ? w.modeler().document().find(selected.front()) : nullptr;
        const auto* group = o ? std::get_if<doc::GroupNode>(&o->recipe.base) : nullptr;
        ++got[group && !group->constructionFrame.empty() ? "frame" : o && o->attributes.count("kind") ? o->attributes.at("kind") : "other"];
      }
      return got;
    };
    const auto plain = kinds(Qt::NoModifier);
    QString told;
    for (const auto& [kind, count] : plain) told += QStringLiteral("%1 %2, ").arg(QString::fromStdString(kind)).arg(count);
    QVERIFY2(plain.size() == 1 && plain.count("wall"), qPrintable(told));
    // Alt, and the walls hidden: the frame is there to pick.
    QVERIFY(kinds(Qt::AltModifier).count("frame"));
    w.viewport().setXRay(true);  // seen through the wall: picked through it too
    QVERIFY(kinds(Qt::NoModifier).count("frame"));
    w.viewport().setXRay(false);
    for (const auto& o : w.modeler().document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") QVERIFY(w.modeler().setVisible(o.id, false).ok());
    QTest::qWait(100);
    QVERIFY(kinds(Qt::NoModifier).count("frame"));
  }

  // 17: opened twice, one window.
  void structureFixesOpenOnce() {
    MainWindow w;
    QVERIFY(shown(w));
    const auto made = w.modeler().generateFrame(R"({"inputs":{"x_bays":4,"y_bays":3,"storeys":1}})");
    QVERIFY2(made, made.error().c_str());
    trigger(w, QStringLiteral("直し案（構造の NG）"));
    trigger(w, QStringLiteral("直し案（構造の NG）"));
    QTest::qWait(50);
    QCOMPARE(w.findChildren<QDialog*>(QStringLiteral("structureFixesDialog")).size(), 1);
  }

  // 19: the 大梁 and the 胴差 of their own section in the frame's window.
  void frameWindowTakesTheMainBeams() {
    MainWindow w;
    QVERIFY(shown(w));
    const auto made = w.modeler().generateFrame(R"({"inputs":{"x_bays":4,"y_bays":4,"storeys":2}})");
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    w.setSelection({frame});
    bool seen = false;
    whenDialog("timberFrameDialog", &seen, [](QDialog* d) {
      for (const char* name : {"timberMainBeamSection", "timberRimBeamSection"}) {
        auto* box = d->findChild<QComboBox*>(QString::fromLatin1(name));
        if (!box) return;
        box->setCurrentIndex(box->findData(QStringLiteral("TIMBER-120x300")));
      }
      d->findChild<QPushButton*>(QStringLiteral("timberPreview"))->click();
    });
    w.findChild<QAction*>(QStringLiteral("timberFrameAction"))->trigger();
    QVERIFY(seen);
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError()));
    w.applyProposal();
    const json in = json::parse(std::get<doc::GroupNode>(w.modeler().document().find(frame)->recipe.base).constructionFrame).at("inputs");
    QCOMPARE(in.at("sections").value("floor_beam", std::string()), std::string("TIMBER-120x300"));
    QCOMPARE(in.at("sections").value("rim_beam", std::string()), std::string("TIMBER-120x300"));
  }

  // 20: the properties read without moving them sideways.
  void propertiesFitTheirPanel() {
    MainWindow w;
    QVERIFY(shown(w));
    rooms(w);
    const std::string r = roof(w);
    // A long name in a choice list (a level's): it asked for that line's whole width before.
    run(w, "set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL（二階の床の仕上がり。無垢フローリング張り、下地合板 24、根太レス工法の上端から測った高さ）"}, {"elevation", 3500}}}}});
    auto* scroll = w.findChild<QScrollArea*>(QStringLiteral("attributesScroll"));
    QVERIFY(scroll);
    for (const auto& id : {ofKind(w, "wall").front(), ofKind(w, "room").front(), r}) {
      w.setSelection({id});
      QTest::qWait(50);
      QVERIFY2(scroll->horizontalScrollBar()->maximum() <= 0,
               qPrintable(QStringLiteral("%1 over by %2 (panel %3)").arg(QString::fromStdString(w.modeler().document().find(id)->name)).arg(scroll->horizontalScrollBar()->maximum()).arg(scroll->viewport()->width())));
    }
  }

  // 22: a window's own button is not the AI's work; the tool's words come back after a passing one.
  void aPersonsButtonIsNotTheAis() {
    MainWindow w;
    QVERIFY(shown(w));
    w.activateTool(MainWindow::ToolId::Line);
    const QString prompt = w.statusText();
    const std::string line = json{{"command", "create_line"}, {"args", {{"points", {{0, 0, 0}, {1000, 0, 0}}}}}}.dump();
    QVERIFY(json::parse(w.aiBridge()->executeForPerson(line)).at("ok").get<bool>());
    QCOMPARE(w.statusText(), prompt);
    QVERIFY(json::parse(w.aiBridge()->execute(line)).at("ok").get<bool>());
    QVERIFY(w.statusText().startsWith(QStringLiteral("AI が操作しました")));
    QTRY_COMPARE_WITH_TIMEOUT(w.statusText(), prompt, 15000);
  }

  // 26: a long list says it is cut.
  void longListsSayTheyAreCut() {
    MainWindow w;
    QVERIFY(shown(w));
    QDialog dialog(&w);
    dialog.setObjectName(QStringLiteral("cutList"));
    dialog.setWindowTitle(QStringLiteral("cutList"));
    QComboBox box(&dialog);
    box.setObjectName(QStringLiteral("many"));
    for (int i = 0; i < 230; ++i) box.addItem(QStringLiteral("n%1").arg(i));
    dialog.show();
    const std::string text = run(w, "ui_list", {{"window", "cutList"}}).dump();
    QVERIFY2(text.find("\"item_count\":230") != std::string::npos, text.substr(0, 600).c_str());
    QVERIFY(text.find("items_cut") != std::string::npos);
  }

  // 10: the table's words: a doorway with no door, a place, and a room of two rectangles.
  void layoutTableTakesPartsAndPlaces() {
    MainWindow w;
    QVERIFY(shown(w));
    run(w, "create_grid", {{"x_spacings", std::vector<double>(8, M)}, {"y_spacings", std::vector<double>(8, M)}});
    run(w, "set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
    trigger(w, QStringLiteral("間取りから壁・開口・室を作る"));
    auto* dialog = w.findChild<QDialog*>(QStringLiteral("layoutStoreyDialog"));
    QVERIFY(dialog);
    auto* table = dialog->findChild<QTableWidget*>();
    auto* more = dialog->findChild<QPushButton*>(QStringLiteral("layoutStoreyAddPart"));
    QVERIFY(table && more);
    const auto write = [&](int row, const QStringList& cells) {
      while (table->rowCount() <= row) table->insertRow(table->rowCount());
      for (int c = 0; c < cells.size(); ++c) table->setItem(row, c, new QTableWidgetItem(cells[c]));
    };
    table->setRowCount(0);
    write(0, {QStringLiteral("ホール"), QString(), QStringLiteral("X1"), QStringLiteral("Y1"), QStringLiteral("X5"), QStringLiteral("Y3"),
              QStringLiteral("南 窓 780×900 @X3、南 窓 600 @2730、洋室へ 開口 780")});
    table->setCurrentCell(0, 0);
    more->click();
    QCOMPARE(table->rowCount(), 2);
    QCOMPARE(table->item(1, 0)->text(), QStringLiteral("〃"));
    write(1, {QStringLiteral("〃"), QString(), QStringLiteral("X1"), QStringLiteral("Y3"), QStringLiteral("X3"), QStringLiteral("Y5"), QString()});
    write(2, {QStringLiteral("洋室"), QString(), QStringLiteral("X3"), QStringLiteral("Y3"), QStringLiteral("X5"), QStringLiteral("Y5"), QString()});
    QPushButton* apply = nullptr;
    for (auto* b : dialog->findChildren<QPushButton*>())
      if (b->objectName() == QStringLiteral("layoutStoreyMake")) apply = b;
    QVERIFY(apply);
    apply->click();
    QVERIFY2(w.hasPendingProposal(), qPrintable(dialog->findChild<QLabel*>(QStringLiteral("layoutStoreyMessage"))->text() + w.lastError()));
    w.applyProposal();
    QTRY_COMPARE_WITH_TIMEOUT(ofKind(w, "room").size(), std::size_t(2), 15000);
    std::size_t openings = 0;
    for (const auto& id : ofKind(w, "wall"))
      if (const auto of = doc::Modeler::openingsIn(w.modeler().document(), id)) openings += of->size();
    QCOMPARE(openings, std::size_t(3));
    trigger(w, QStringLiteral("間取りから壁・開口・室を作る"));
    QVERIFY(w.findChildren<QDialog*>(QStringLiteral("layoutStoreyDialog")).size() <= 1 || !dialog->isVisible());
  }
};

QTEST_MAIN(GuiGuideFix1)
#include "test_guidefix1_gui.moc"
