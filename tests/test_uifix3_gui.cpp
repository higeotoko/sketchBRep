// Lane uifix3 (docs/lanes/uifix3.md): one colour one meaning and a mark with it, the plan's names far and near, the short guidance
// with the rest a press away, and the scenes' bar only when there is a scene.
#include <QtTest/QtTest>
#include <QAction>
#include <QDialog>
#include <QDockWidget>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPalette>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QStandardPaths>
#include <QTabBar>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <cmath>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "ElidedLabel.h"
#include "MainWindow.h"
#include "MeaningColors.h"
#include "StatusGuide.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using app::Meaning;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
json run(app::MainWindow& w, const std::string& command, json args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
void shown(app::MainWindow& w, int width = 1280, int height = 720) {
  w.resize(width, height);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
}
double luminance(const QColor& c) {
  const auto part = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
  return 0.2126 * part(c.redF()) + 0.7152 * part(c.greenF()) + 0.0722 * part(c.blueF());
}
double contrast(const QColor& a, const QColor& b) {
  const double x = luminance(a), y = luminance(b);
  return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}
const std::array<Meaning, 6> kAll{Meaning::Bad, Meaning::Attention, Meaning::Unrated, Meaning::Good, Meaning::Guide, Meaning::Aside};
// The plan seen from above, `millimetres` of it round x, y.
void planAcross(app::MainWindow& w, double millimetres, double x, double y) {
  w.viewport().lockView(app::Viewport::StandardView::Top);
  Bnd_Box box;
  box.Add(gp_Pnt(x - millimetres / 2, y - millimetres / 2, 0));
  box.Add(gp_Pnt(x + millimetres / 2, y + millimetres / 2, 100));
  w.viewport().fitBox(box);
  w.viewport().renderNow();
}
// 「その場所を見る」 of the first line of stage 3 with this title.
bool pressSiteFit(app::MainWindow& w, const QString& title) {
  w.showPermitWorkflow();
  auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  if (phases->currentRow() == 2) phases->setCurrentRow(3);
  phases->setCurrentRow(2);
  auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0).startsWith(title)) {
      checks->setCurrentItem(checks->topLevelItem(i));
      w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"))->click();
      return true;
    }
  return false;
}
// A picture of the whole screen (the 3D with it).
void shot(const char* name) {
  const QString dir = qEnvironmentVariable("SBR_UIFIX3_SHOTS");
  if (dir.isEmpty()) return;
  QTest::qWait(400);
  QGuiApplication::primaryScreen()->grabWindow(0).save(dir + QLatin1Char('/') + QString::fromLatin1(name) + QStringLiteral(".png"));
}
}  // namespace

class UiFix3Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QSettings().remove(QStringLiteral("view/allPlanLabels"));
  }

  // Words in every meaning's colour read on white, on a window's grey and on a dark theme's grounds (4.5:1).
  void theColoursRead() {
    for (const Meaning m : kAll) {
      for (const char* ground : {"#ffffff", "#f0f0f0", "#efefef", "#e6e6e6"})
        QVERIFY2(contrast(app::meaningText(m, false), QColor(QLatin1String(ground))) >= 4.5, ground);
      for (const char* ground : {"#1e1e1e", "#2b2b2b", "#323232", "#3c3c3c"})
        QVERIFY2(contrast(app::meaningText(m, true), QColor(QLatin1String(ground))) >= 4.5, ground);
      QVERIFY(contrast(app::meaningSolid(m), QColor(Qt::white)) >= 4.5);
      QVERIFY(contrast(app::inkOn(app::meaningFill(m)), app::meaningFill(m)) >= 4.5);
    }
  }

  // Never the colour alone: five marks, all different; a judgement's word has one meaning.
  void aMarkGoesWithTheColour() {
    QStringList marks;
    for (const Meaning m : {Meaning::Bad, Meaning::Attention, Meaning::Unrated, Meaning::Good, Meaning::Aside}) {
      const QString mark = app::meaningMark(m);
      QVERIFY(!mark.isEmpty() && !marks.contains(mark));
      marks << mark;
      QVERIFY(!app::meaningIcon(m).isNull());
      QVERIFY(app::marked(m, QStringLiteral("字")).startsWith(mark));
    }
    QCOMPARE(app::meaningOfState(QStringLiteral("未評価")), std::optional<Meaning>(Meaning::Unrated));
    QCOMPARE(app::meaningOfState(QStringLiteral("未入力")), std::optional<Meaning>(Meaning::Attention));
    QCOMPARE(app::meaningOfState(QStringLiteral("要確認")), std::optional<Meaning>(Meaning::Attention));
    QTableWidgetItem cell(QStringLiteral("未評価"));
    app::showMeaning(&cell, Meaning::Unrated);
    QCOMPARE(cell.text(), QStringLiteral("未評価"));  // the words as they were: a mark before them
    QVERIFY(!cell.icon().isNull());
  }

  // A label coloured on a light window turns with the theme.
  void aLabelFollowsTheTheme() {
    QLabel label(QStringLiteral("足りない"));
    app::showMeaning(&label, Meaning::Bad);
    QVERIFY(label.styleSheet().contains(app::meaningText(Meaning::Bad).name()));
  }

  // From afar a plan leaves out the names of the things and the grid's that touch; near, all of them; with the switch, always.
  void aPlansNamesFarAndNear() {
    app::MainWindow w;
    shown(w);
    run(w, "create_grid", {{"x_spacings", std::vector<double>(12, 910.0)}, {"y_spacings", std::vector<double>(8, 910.0)}});
    const std::string hatch = run(w, "place_device", {{"kind", "floor_hatch"}, {"position", {4 * M, 2 * M, 0}}}).at("id");
    std::vector<doc::ObjectId> xs;
    doc::ObjectId line;
    for (const doc::Object& o : w.modeler().document().objects())
      if (const auto part = o.attributes.find("grid_part"); part != o.attributes.end() && part->second == "label" && o.name.rfind("Grid X", 0) == 0)
        xs.push_back(o.id);
    QCOMPARE(xs.size(), std::size_t{13});
    w.setSelection({});
    w.viewport().syncNow();
    const auto count = [&] { return std::count_if(xs.begin(), xs.end(), [&](const auto& id) { return w.viewport().labelShown(id); }); };

    planAcross(w, 150000, 5 * M, 4 * M);  // docs/lanes/uiwin4.md: nearer, a second row holds them all
    QVERIFY(!w.viewport().labelShown(hatch));
    QVERIFY(count() < 13);
    QVERIFY(count() >= 2);
    QVERIFY(w.viewport().labelShown(xs.front()) && w.viewport().labelShown(xs.back()));  // the two ends always
    // What is picked keeps its name.
    w.setSelection({hatch});
    w.viewport().syncNow();
    w.viewport().renderNow();
    QVERIFY(w.viewport().labelShown(hatch));
    w.setSelection({});
    w.viewport().syncNow();
    w.viewport().renderNow();
    QVERIFY(!w.viewport().labelShown(hatch));
    // A picture written out has them all, the screen stays as it was.
    QTemporaryDir dir;
    const QString farShot = dir.filePath(QStringLiteral("far.png")), all = dir.filePath(QStringLiteral("all.png")), out = dir.filePath(QStringLiteral("out.png"));
    QVERIFY(w.viewport().dumpImage(farShot));
    QVERIFY(w.exportImage(out));
    w.viewport().renderNow();
    QVERIFY(!w.viewport().labelShown(hatch));

    auto* always = w.findChild<QAction*>(QStringLiteral("allPlanLabelsAction"));
    QVERIFY(always && !always->isChecked());
    always->setChecked(true);
    w.viewport().renderNow();
    QVERIFY(w.viewport().labelShown(hatch));
    QCOMPARE(count(), 13);
    QVERIFY(w.viewport().dumpImage(all));
    QVERIFY(QImage(farShot) != QImage(all));
    QCOMPARE(QImage(out), QImage(all));
    always->setChecked(false);
    w.viewport().renderNow();
    QVERIFY(!w.viewport().labelShown(hatch));

    planAcross(w, 4000, 4 * M, 2 * M);
    QVERIFY(w.viewport().labelShown(hatch));
    QCOMPARE(count(), 13);
    planAcross(w, 150000, 5 * M, 4 * M);  // docs/lanes/uiwin4.md: nearer, a second row holds them all
    QVERIFY(!w.viewport().labelShown(hatch));
    w.viewport().unlockView();
    w.viewport().setStandardView(app::Viewport::StandardView::Iso);
    w.viewport().renderNow();
    QVERIFY(w.viewport().labelShown(hatch));  // 3D: as before
    QCOMPARE(count(), 13);
  }

  // The tools' first line fits a 1280 window; what is behind it is one press away and the tooltip has it too.
  void theGuidanceFitsAndTheRestIsAPressAway() {
    app::MainWindow w;
    shown(w);
    auto* guide = w.findChild<app::StatusGuide*>(QStringLiteral("statusGuide"));
    QVERIFY(guide);
    w.activateTool(app::MainWindow::ToolId::Select);
    QTest::qWait(50);
    QVERIFY2(!guide->line()->isCut(), qPrintable(guide->line()->text()));
    QVERIFY(guide->line()->text().startsWith(QStringLiteral("クリック：選ぶ")));
    QVERIFY(!guide->line()->text().contains(QStringLiteral("ダブルクリック")));
    QVERIFY(w.statusText().contains(QStringLiteral("ダブルクリック")));  // nothing lost
    QVERIFY(guide->more()->isVisible());
    const QSize view = w.viewport().size();
    guide->more()->click();
    auto* whole = guide->findChild<QLabel*>(QStringLiteral("statusWhole"));
    QVERIFY(whole && whole->isVisible());
    QCOMPARE(whole->text(), w.statusText());
    QCOMPARE(w.viewport().size(), view);
    guide->closeWhole();
    // Longer words move nothing; a caution cut is told in the button.
    w.setStatus(QString(300, QChar(0x5b57)) + QStringLiteral("注意：ここは要確認です"));
    QTest::qWait(50);
    QCOMPARE(w.viewport().size(), view);
    QVERIFY(guide->line()->isCut());
    QVERIFY(guide->more()->text().contains(QStringLiteral("注意")));
    w.setStatus(QStringLiteral("短い"));
    QVERIFY(guide->more()->isHidden());
    QCOMPARE(w.statusText(), QStringLiteral("短い"));
  }

  void aWindowsHeadOpensItsRest() {
    app::DetailNote note(QStringLiteral("空の欄は、モデルから計算します。"), QStringLiteral("くわしい話"));
    note.show();
    QVERIFY(!note.rest()->isVisible());
    QCOMPARE(note.more()->text(), QStringLiteral("くわしく ▸"));
    note.more()->click();
    QVERIFY(note.rest()->isVisible());
    note.more()->click();
    QVERIFY(!note.rest()->isVisible());
  }

  // No scene, no bar; the menu makes the first one; the bar waits while a button is held in the 3D.
  void theScenesBarComesWithTheFirstScene() {
    app::MainWindow w;
    shown(w);
    auto* bar = w.findChild<QToolBar*>(QStringLiteral("scenesBar"));
    auto* add = w.findChild<QAction*>(QStringLiteral("addSceneAction"));
    QVERIFY(bar && add);
    QVERIFY(bar->isHidden());
    bool inMenu = false;
    for (QAction* top : w.menuBar()->actions())
      if (top->menu() && top->menu()->actions().contains(add)) inMenu = true;
    QVERIFY(inMenu);
    const QSize before = w.viewport().size();
    QTest::mousePress(&w.viewport(), Qt::MiddleButton, {}, QPoint(100, 100));
    add->trigger();
    QCOMPARE(w.sceneBar()->count(), 1);
    QTest::qWait(150);
    if (QApplication::mouseButtons() != Qt::NoButton) {  // held: nothing moves
      QVERIFY(bar->isHidden());
      QCOMPARE(w.viewport().size(), before);
    }
    QTest::mouseRelease(&w.viewport(), Qt::MiddleButton, {}, QPoint(100, 100));
    QTRY_VERIFY(!bar->isHidden());
    // The last one gone, the bar goes.
    run(w, "change_scene", {{"index", 0}, {"delete", true}});
    QTRY_VERIFY(bar->isHidden());
  }

  // Closed with ✕, the steps' column goes to the 3D, not to the properties beside it. (Lane uilayout1: a tab of the one
  // column now, so the 3D may be as wide with it as without; closed, it is never narrower.)
  void aClosedColumnGoesToTheView() {
    app::MainWindow w;
    shown(w, 1280, 720);
    const int before = w.viewport().width();
    w.showPermitWorkflow();
    QTest::qWait(400);
    auto* steps = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(steps && w.viewport().width() <= before);
    steps->close();
    QTRY_VERIFY2(w.viewport().width() >= before - 60, qPrintable(QStringLiteral("%1 → %2").arg(before).arg(w.viewport().width())));
  }

  // A window pressed: the properties stand at its fields, also after they are written again.
  void aPickedWindowsFieldsAreInSight() {
    app::MainWindow w;
    shown(w, 1280, 720);
    const json wall = run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 0}});
    const std::string id = wall.contains("ids") ? wall.at("ids")[0].get<std::string>() : wall.at("id").get<std::string>();
    run(w, "place_openings", {{"host", id}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 1450}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
    run(w, "set_opening_fittings", {{"host", id}, {"fitting", {{"type", "sliding_double"}}}});
    w.viewport().setStandardView(app::Viewport::StandardView::Iso);
    w.viewport().fitObjects({id});
    w.viewport().syncNow();
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({});
    run(w, "ui_view_click", {{"at", {3 * M, -60, 1450}}});
    QTest::qWait(1200);
    auto* scroll = w.findChild<QScrollArea*>(QStringLiteral("attributesScroll"));
    auto* heading = w.findChild<QLabel*>(QStringLiteral("openingFocus"));
    QVERIFY(scroll && heading);
    const int y = heading->mapTo(scroll->viewport(), QPoint(0, 0)).y();
    QVERIFY2(y >= -2 && y < scroll->viewport()->height() / 2, qPrintable(QStringLiteral("%1 of %2; bar %3/%4").arg(y).arg(scroll->viewport()->height()).arg(scroll->verticalScrollBar()->value()).arg(scroll->verticalScrollBar()->maximum())));
  }

  // 「床が厚すぎる」 names a room, a name with no shape: its floor is lit, as the words say.
  void aThickFloorIsShown() {
    app::MainWindow w;
    shown(w);
    const json f = run(w, "generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", w.modeler().history().revision()}});
    double fl = 0;
    for (const auto& l : w.modeler().levels())
      if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
    run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
    const std::string room = run(w, "create_room", {{"at", {2 * M, 3 * M}}, {"base", fl}, {"name", "和室"}}).at("id");
    run(w, "set_room_finish", {{"id", room}, {"floor", "畳 150"}, {"floor_base", "構造用合板 24mm"}});
    QVERIFY(pressSiteFit(w, QStringLiteral("床が厚すぎる")));
    QVERIFY(w.viewport().checkHighlightCount() > 0);
    QVERIFY(w.statusText().contains(QStringLiteral("色の付いた物")));
    QTest::qWait(500);
    QVERIFY(w.viewport().checkHighlightCount() > 0);
  }

  // Pictures for docs/lanes/uifix3.md (SBR_UIFIX3_SHOTS: a folder, SBR_UIFIX3_EXAMPLE: a copy of an example): never saved.
  void pictures() {
    if (qEnvironmentVariableIsEmpty("SBR_UIFIX3_SHOTS")) QSKIP("SBR_UIFIX3_SHOTS not set");
    if (!qEnvironmentVariableIsEmpty("SBR_UIFIX3_DARK")) {
      QPalette dark(QColor(0x32, 0x32, 0x32), QColor(0x2b, 0x2b, 0x2b));
      dark.setColor(QPalette::Highlight, QColor(0x2f, 0x6f, 0xb0));
      qApp->setPalette(dark);
    }
    app::MainWindow w;
    shown(w);
    w.move(0, 0);
    QVERIFY(w.openFile(qEnvironmentVariable("SBR_UIFIX3_EXAMPLE")));
    QTest::qWait(1500);
    w.activateTool(app::MainWindow::ToolId::Select);
    shot("3d");
    std::string level;
    for (const doc::FloorLevel& l : w.modeler().levels())
      if (level.empty() && l.name.size() >= 3 && l.name.compare(l.name.size() - 3, 3, "1FL") == 0) level = l.name;
    run(w, "ui_plan", {{"level", level}});
    w.viewport().fitAll();
    shot("plan_far");
    if (auto* always = w.findChild<QAction*>(QStringLiteral("allPlanLabelsAction"))) {
      always->setChecked(true);
      shot("plan_always");
      always->setChecked(false);
    }
    planAcross(w, 5000, 2500, 5500);
    shot("plan_near");
    run(w, "ui_plan", {{"off", true}});
    w.viewport().unlockView();
    w.viewport().setStandardView(app::Viewport::StandardView::Iso);
    w.viewport().fitAll();
    // A window pressed (the first that can be from here), and what the checks name.
    bool pressed = false;
    for (const doc::OpeningRow& r : doc::openingSchedule(w.modeler().document()).rows) {
      if (pressed || r.kind != "window" || r.inner) continue;
      const auto list = w.modeler().openings(r.host);
      if (!list) continue;
      for (const auto& o : *list) {
        if (pressed || o.index != static_cast<std::size_t>(r.index)) continue;
        w.setSelection({});
        run(w, "ui_view_click", {{"at", {o.center.X(), o.center.Y(), o.center.Z()}}});
        QTest::qWait(1200);
        pressed = w.findChild<QLabel*>(QStringLiteral("openingFocus")) != nullptr;
      }
    }
    if (auto* scroll = w.findChild<QScrollArea*>(QStringLiteral("attributesScroll")); scroll && pressed)
      qInfo("properties at %d of %d, the window's heading at %d", scroll->verticalScrollBar()->value(), scroll->verticalScrollBar()->maximum(),
            w.findChild<QLabel*>(QStringLiteral("openingFocus"))->mapTo(scroll->widget(), QPoint(0, 0)).y());
    shot("window");
    if (pressSiteFit(w, QStringLiteral("床が厚すぎる"))) shot("site_fit");
    w.setSelection({});
    w.findChild<QAction*>(QStringLiteral("addSceneAction"))->trigger();
    shot("scene");
    w.showPermitWorkflow();
    shot("steps");
    w.findChild<QToolButton*>(QStringLiteral("statusMore"))->click();
    shot("more");
    w.findChild<app::StatusGuide*>()->closeWhole();
    for (const char* name : {"wallQuantityAction", "structureDiagnosticsAction", "frameCheckAction"}) {
      auto* action = w.findChild<QAction*>(QString::fromLatin1(name));
      if (!action) continue;
      QTimer::singleShot(4000, &w, [name] {
        shot(name);
        if (QWidget* modal = QApplication::activeModalWidget()) {
          if (auto* note = modal->findChild<app::DetailNote*>()) {
            note->setOpen(true);
            shot("detail_open");
          }
          modal->close();
        }
      });
      action->trigger();
      QTest::qWait(6000);
    }
    w.modeler().history().markClean();
  }
};

QTEST_MAIN(UiFix3Gui)
#include "test_uifix3_gui.moc"
