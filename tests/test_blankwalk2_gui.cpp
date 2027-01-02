// Lane blankwalk2 (docs/lanes/blankwalk2.md): what was left of the walk from an empty page (blankwalk1.md): the waits after a device,
// the rows without a button, what had to be given twice.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "PanelDock.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;
using Id = app::MainWindow::ToolId;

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
void levels(app::MainWindow& w) {
  run(w, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "2FL"}, {"elevation", 3450}}}}});
}
void outerWalls(app::MainWindow& w, double base) {
  run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", base}});
}
void clicks(app::MainWindow& w, const json& points) {
  w.viewport().syncNow();
  run(w, "ui_view_click", {{"points", points}});
  QTest::qWait(static_cast<int>(200 + 150 * points.size()));
}
std::vector<const doc::Object*> ofKind(app::MainWindow& w, const std::string& kind) {
  std::vector<const doc::Object*> out;
  for (const doc::Object& o : w.modeler().document().objects())
    if (const auto it = o.attributes.find("kind"); it != o.attributes.end() && it->second == kind) out.push_back(&o);
  return out;
}
bool row(app::MainWindow& w, int stage, const QString& title) {
  w.showPermitWorkflow();
  auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  if (phases->currentRow() == stage - 1) phases->setCurrentRow(stage == 1 ? 1 : 0);
  phases->setCurrentRow(stage - 1);
  auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  // Read on the side where it takes more than 2 s (a machine with other work): waited for.
  for (int i = 0; i < 300 && !(checks->topLevelItemCount() > 0 && checks->isEnabled()); ++i) QTest::qWait(100);
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0).startsWith(title)) {
      checks->setCurrentItem(checks->topLevelItem(i));
      return true;
    }
  return false;
}
QPushButton* go(app::MainWindow& w) { return w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit")); }

// The window of that name when it is up (another window before it, a progress one, is not taken for it), worked and closed.
struct Answer {
  bool seen = false;
  QTimer timer;
  Answer(const QString& name, std::function<void(QDialog*)> work) {
    timer.setInterval(50);
    QObject::connect(&timer, &QTimer::timeout, [this, name, work] {
      for (QWidget* top : QApplication::topLevelWidgets()) {
        auto* dialog = qobject_cast<QDialog*>(top);
        if (!dialog || !dialog->isVisible() || (dialog->objectName() != name && dialog->windowTitle() != name)) continue;
        timer.stop();
        seen = true;
        work(dialog);
        return;
      }
    });
    timer.start();
  }
};

// One storey with its frame, foundation and loads (tests/test_wallsfirst2.cpp's), no bearing wall yet.
void framedHouse(app::MainWindow& w) {
  const auto rect = [](double x0, double y0, double x1, double y1) { return json{x0 * M, y0 * M, x1 * M, y1 * M}; };
  const auto twice = [&](const std::string& command, json args) {
    args.update(run(w, command, args).value("apply", json::object()));
    return run(w, command, args);
  };
  run(w, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "桁天端"}, {"elevation", 3400}}}}});
  const json finish = {{"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}, {"skirting", "木製巾木"}};
  run(w, "layout_storey", {{"level", "1FL"}, {"rooms", {{{"name", "居間"}, {"use", "居間"}, {"rect", rect(0, 0, 6, 4)}, {"finish", finish}}, {{"name", "寝室"}, {"use", "寝室"}, {"rect", rect(0, 4, 6, 6)}, {"finish", finish}}}}});
  const json outline = {{0, 0}, {6 * M, 0}, {6 * M, 6 * M}, {0, 6 * M}};
  run(w, "create_slab", {{"outline", outline}, {"top", 600}, {"thickness", 24}});
  const std::string roof = run(w, "create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", 3400}, {"pitch", 4}, {"eave", 450}}).at("id");
  run(w, "set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}});
  run(w, "fit_walls_to_roof", {{"roof", roof}});
  run(w, "make_ceilings");
  twice("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}, {"stock_length", 6000}}}, {"brief", true}});
  run(w, "set_load_inputs", {{"suggested", true}, {"parts", {{"floor", {{"row", "floor_board"}}}}}});
}
std::string siteOf(app::MainWindow& w) {
  const std::string site = run(w, "create_polygon", {{"points", {{-3000, -3000, 0}, {9000, -3000, 0}, {9000, 8000, 0}, {-3000, 8000, 0}}}}).at("id");
  run(w, "set_site_boundary", {{"outline", site}, {"source", "架空"}});
  return site;
}
QAction* action(app::MainWindow& w, const char* name) { return w.findChild<QAction*>(QLatin1String(name)); }
}  // namespace

class BlankWalk2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // S2: with 工程 in front, what is picked leaves it there (named at its foot). S34: from 延焼, back to it with one press.
  void theStagesStayInFront() {
    app::MainWindow w;
    shown(w);
    w.resize(1300, 900);
    levels(w);
    outerWalls(w, 550);
    siteOf(w);
    w.showPermitWorkflow();
    run(w, "ui_plan", {{"level", "1FL"}});
    w.viewport().fitAll();
    w.activateTool(Id::Select);
    auto* stages = w.findChild<app::PanelDock*>(QStringLiteral("permitWorkflowDock"));
    auto* attributes = w.findChild<app::PanelDock*>(QStringLiteral("propertiesDock"));
    QTRY_VERIFY(stages && attributes && stages->inFront());
    w.viewport().syncNow();
    QTest::qWait(300);
    clicks(w, json::array({json{3 * M, 20, 550}}));
    QTRY_VERIFY(!w.selection().empty());
    QVERIFY(stages->inFront());
    auto* see = stages->findChild<QToolButton*>(QStringLiteral("pickedAttributes"));
    QVERIFY(see && see->isVisible());
    see->click();
    QTRY_VERIFY(attributes->inFront());
    w.showPermitWorkflow();
    action(w, "fireSpreadReviewAction")->trigger();
    auto* fire = w.findChild<app::PanelDock*>(QStringLiteral("fireSpreadDock"));
    QTRY_VERIFY(fire && fire->inFront());
    auto* back = fire->findChild<QToolButton*>(QStringLiteral("backToStages"));
    QVERIFY(back);
    QTRY_VERIFY(back->isVisible());
    back->click();
    QTRY_VERIFY(stages->inFront());
    QVERIFY(!fire->isHidden());
  }

  // S9, S10: the storey's row begins what it asks for, in that storey's plan.
  void theStoreysRowHasItsTool() {
    app::MainWindow w;
    shown(w);
    levels(w);
    outerWalls(w, 550);
    QVERIFY(row(w, 3, QStringLiteral("1FL の平面")));
    QVERIFY(!go(w)->isHidden());
    QCOMPARE(go(w)->text(), QStringLiteral("室を置く"));
    run(w, "ui_plan", {{"level", "GL"}});
    go(w)->click();
    QCOMPARE(w.activeTool()->name(), QStringLiteral("室"));
    QCOMPARE(std::lround(w.viewport().workOffset()), 550L);
    // A wall that closes nothing.
    app::MainWindow open;
    shown(open);
    levels(open);
    run(open, "create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 550}});
    run(open, "create_slab", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}}}, {"top", 550}, {"thickness", 24}});
    QVERIFY(row(open, 3, QStringLiteral("1FL の平面")));
    QCOMPARE(go(open)->text(), QStringLiteral("壁を描いて閉じる"));
    go(open)->click();
    QCOMPARE(open.activeTool()->name(), QStringLiteral("壁"));
  }

  // S8: the refusal of a wall drawn over another (the core's test has the case) says what to do instead.
  void aWallOverAWallSaysWhatToDo() {
    const QString said = app::userMessage("A wall already stands on this line");
    QVERIFY2(said.contains(QStringLiteral("もう壁があります")) && said.contains(QStringLiteral("属性")), qPrintable(said));
  }

  // S16: the handrail is asked for right after the stair's width.
  void theHandrailIsNearTheTop() {
    app::MainWindow w;
    shown(w);
    levels(w);
    const std::string stair = run(w, "create_stair", {{"path", {{0, 0}, {0, 3600}}}, {"base", 550}, {"rise", 2900}, {"width", 780}}).at("id");
    w.setSelection({stair});
    // Looked for anew each time: the panel is made again while it settles.
    const auto y = [&](const char* name) {
      auto* field = w.findChild<QWidget*>(QLatin1String(name));
      return field && field->isVisible() ? field->mapTo(&w, QPoint(0, 0)).y() : -1;
    };
    QTRY_VERIFY(y("stairHandrail") > 0 && y("stairSize_width") > 0 && y("stairSize_rise") > 0);
    QTRY_VERIFY(y("stairHandrail") > y("stairSize_width") && y("stairHandrail") < y("stairSize_rise"));
  }

  // Lane stairrail1 (docs/lanes/stairrail1.md): the side boards inside the width, and newels and balusters where there is no wall.
  void theOpenSideIsRailedFromTheProperties() {
    app::MainWindow w;
    shown(w);
    levels(w);
    run(w, "create_wall", {{"points", {{455, -500}, {455, 4600}}}, {"base", 550}, {"thickness", 130}, {"height", 5400}});  // on its right
    const std::string stair = run(w, "create_stair", {{"path", {{0, 0}, {0, 3600}}}, {"base", 550}, {"rise", 2900}, {"width", 780}, {"handrail", "both"}}).at("id");
    w.setSelection({stair});
    const auto choose = [&](const char* name, const char* value) {
      auto* box = w.findChild<QComboBox*>(QLatin1String(name));
      if (!box) return false;
      const int at = box->findData(QLatin1String(value));
      if (at < 0) return false;
      box->setCurrentIndex(at);
      emit box->activated(at);
      QCoreApplication::processEvents();
      return true;
    };
    const auto info = [&] { return run(w, "stair_info", {{"id", stair}}); };
    QTRY_VERIFY(w.findChild<QComboBox*>(QStringLiteral("stairBalusters")));
    QVERIFY(choose("stairBalusters", "open"));
    QTRY_COMPARE(QString::fromStdString(info().at("balusters")), QStringLiteral("left"));
    QTRY_VERIFY(w.findChild<QLabel*>(QStringLiteral("stairPosts")) && w.findChild<QLabel*>(QStringLiteral("stairPosts"))->text().contains(QStringLiteral("親柱 2 本")));
    QTRY_COMPARE(info().at("clear_width").get<double>(), 775.0);  // a 105 newel is 5 more than the 10 cm of 令第23条第3項
    QVERIFY(choose("stairStringer", "left"));
    QTRY_VERIFY(w.findChild<QComboBox*>(QStringLiteral("stairStringerInside")));
    QVERIFY(choose("stairStringerInside", "left"));
    QTRY_COMPARE(info().at("clear_width").get<double>(), 744.0);
    QTRY_VERIFY(w.findChild<QLabel*>(QStringLiteral("stairClearWidth")) && w.findChild<QLabel*>(QStringLiteral("stairClearWidth"))->text().contains(QStringLiteral("744")));
    // The rail taken off its side takes its balusters with it.
    QVERIFY(choose("stairHandrail", "right"));
    QTRY_COMPARE(QString::fromStdString(info().at("balusters")), QStringLiteral("none"));
    QVERIFY(!app::userMessage("Balusters stand under a handrail: give that side one").contains(QStringLiteral("Balusters")));
  }

  // S21: the window of the bearing walls says how much there is and how much is needed.
  void theBearingWallWindowSaysHowMuch() {
    app::MainWindow w;
    shown(w);
    framedHouse(w);
    run(w, "set_wall_calculation", {{"from_model", true}, {"inputs", {{"co_designated", false}, {"wind_coefficient_cm_m2", 50}}}});
    QVERIFY(row(w, 7, QStringLiteral("1階 X")) || row(w, 7, QStringLiteral("1FL X")));
    QString said;
    Answer walls(QStringLiteral("bearingWallDialog"), [&](QDialog* dialog) {
      if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("bearingWallDialogQuantity"))) said = label->text();
      dialog->reject();
    });
    go(w)->click();
    QTRY_VERIFY(walls.seen);
    QVERIFY2(said.contains(QStringLiteral("X 方向")) && said.contains(QStringLiteral("Y 方向")), qPrintable(said));
    QVERIFY2(said.contains(QStringLiteral("今 0.00 m／必要 ")) && said.contains(QStringLiteral("あと ")), qPrintable(said));
  }

  // S4: the side's length beside the field, written with a press only.
  void theFrontageTakesTheSidesLength() {
    app::MainWindow w;
    shown(w);
    levels(w);
    siteOf(w);
    QVERIFY(row(w, 1, QStringLiteral("道路")));
    go(w)->click();
    w.viewport().syncNow();
    double before = -1, after = -1;
    Answer answer(QStringLiteral("道路・接道情報"), [&](QDialog* dialog) {
      auto* field = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteRoadFrontage"));
      auto* side = dialog->findChild<QToolButton*>(QStringLiteral("siteRoadFrontageSide"));
      if (field && side) before = field->value(), side->click(), after = field->value();
      dialog->reject();
    });
    clicks(w, {{2000, -3000, 0}});
    QTRY_VERIFY(answer.seen);
    QCOMPARE(before, 0.0);
    QCOMPARE(after, 12.0);
  }

  // S5: the 用途地域 given in one window is taken in the other with a press.
  void theUseZoneIsTakenOver() {
    app::MainWindow w;
    shown(w);
    levels(w);
    siteOf(w);
    run(w, "set_project_outline", {{"items", {{"use_district", "quasi_industrial"}, {"source", "架空の都市計画図"}}}});
    int before = -1, after = -1;
    QString words, source;
    Answer answer(QStringLiteral("sourcedValueDialog"), [&](QDialog* dialog) {
      auto* box = dialog->findChild<QComboBox*>(QStringLiteral("sourcedValueChoice"));
      before = box->currentIndex();
      if (auto* same = dialog->findChild<QPushButton*>(QStringLiteral("sourcedValueSame"))) words = same->text(), same->click();
      after = box->currentIndex();
      source = dialog->findChild<QLineEdit*>(QStringLiteral("sourcedValueSource"))->text();
      dialog->reject();
    });
    action(w, "siteZoneAction")->trigger();
    QVERIFY(answer.seen);
    QCOMPARE(before, 3);  // 未入力
    QCOMPARE(after, 1);
    QVERIFY2(words.contains(QStringLiteral("準工業地域")), qPrintable(words));
    QCOMPARE(source, QStringLiteral("架空の都市計画図"));
    // The other way: the height limits' zone for the 計画概要.
    run(w, "set_site_height_conditions", {{"zone", "commercial"}, {"district", "none"}, {"source", "架空の都市計画図"}});
    QString taken;
    Answer outline(QStringLiteral("projectOutlineDialog"), [&](QDialog* dialog) {
      if (auto* same = dialog->findChild<QPushButton*>(QStringLiteral("projectOutlineZoneSame"))) same->click();
      taken = dialog->findChild<QComboBox*>(QStringLiteral("projectOutline_use_district"))->currentData().toString();
      dialog->reject();
    });
    action(w, "projectOutlineAction")->trigger();
    QVERIFY(outline.seen);
    QCOMPARE(taken, QStringLiteral("commercial"));
  }

  // S6: the supervisor is the designer: written with a press, not by itself.
  void theSupervisorIsTheDesigner() {
    app::MainWindow w;
    shown(w);
    run(w, "set_project_outline", {{"items", {{"form_designer_name", "架空 太郎"}, {"form_designer_grade", "second"}, {"form_designer_number", "123"}, {"form_designer_documents", "図面リスト"}}}});
    QString name, grade, documents, before;
    Answer outline(QStringLiteral("projectOutlineDialog"), [&](QDialog* dialog) {
      const auto text = [&](const char* key) { return dialog->findChild<QLineEdit*>(QStringLiteral("projectOutline_form_supervisor_") + QLatin1String(key))->text(); };
      before = text("name");
      if (auto* same = dialog->findChild<QPushButton*>(QStringLiteral("projectOutlineSupervisorSame"))) same->click();
      name = text("name"), documents = text("documents");
      grade = dialog->findChild<QComboBox*>(QStringLiteral("projectOutline_form_supervisor_grade"))->currentData().toString();
      dialog->accept();
    });
    action(w, "projectOutlineAction")->trigger();
    QVERIFY(outline.seen);
    QVERIFY(before.isEmpty() && documents.isEmpty());
    QCOMPARE(name, QStringLiteral("架空 太郎"));
    QCOMPARE(grade, QStringLiteral("second"));
    QCOMPARE(doc::projectOutline(w.modeler().document()).at("form_supervisor_number"), std::string("123"));
  }

  // S36: the project's name is the first name of the file.
  void theFileBeginsWithTheProjectsName() {
    app::MainWindow w;
    QVERIFY(w.firstFileName().isEmpty());
    run(w, "set_project_outline", {{"items", {{"project_name", "架空邸 新築工事 1/2"}}}});
    QCOMPARE(w.firstFileName(), QStringLiteral("架空邸 新築工事 1_2.sbr"));
  }
};

QTEST_MAIN(BlankWalk2Gui)
#include "test_blankwalk2_gui.moc"
