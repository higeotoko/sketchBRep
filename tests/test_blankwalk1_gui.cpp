// Lane blankwalk1 (docs/lanes/blankwalk1.md): a house from an empty page to the permit drawings, on the screen alone: the places where
// a person who uses it for the first time got stuck.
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
#include <QTreeWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "OpeningGrips.h"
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
  // On a slow machine the stage is read behind (「読んでいます…」, or the rows before the change under 「読み直しています…」): waited for,
  // as a person does.
  auto* next = w.findChild<QLabel*>(QStringLiteral("permitWorkflowNext"));
  if (!next || !QTest::qWaitFor([next] { return !next->text().contains(QStringLiteral("読んでいます")) && !next->text().contains(QStringLiteral("読み直して")); }, 60000)) return false;
  auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  // A slow stage is read on another thread (PermitWorkflowPanel): its rows come a while after.
  return QTest::qWaitFor([&] {
    if (!checks->isEnabled()) return false;
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0).startsWith(title)) {
        checks->setCurrentItem(checks->topLevelItem(i));
        return true;
      }
    return false;
  }, 30000);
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
std::string columnSection(app::MainWindow& w) {
  for (const doc::Object& o : w.modeler().document().objects())
    if (const auto it = o.attributes.find("take_off_role"); it != o.attributes.end() && it->second == "column") {
      const Bnd_Box b = w.modeler().document().worldBounds(o);
      return std::to_string(static_cast<int>(std::lround(b.CornerMax().X() - b.CornerMin().X())));
    }
  for (const doc::Object* o : ofKind(w, "column")) {
    const Bnd_Box b = w.modeler().document().worldBounds(*o);
    return std::to_string(static_cast<int>(std::lround(b.CornerMax().X() - b.CornerMin().X())));
  }
  return {};
}
}  // namespace

class BlankWalk1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // S17: the outline of the roof gone round in the plan of 2FL (no level for the eaves): on the tops of the walls standing there, not
  // on their floor (the roof went through the second storey).
  void aRoofDrawnInTheFloorPlanStandsOnItsWalls() {
    app::MainWindow w;
    shown(w);
    levels(w);
    outerWalls(w, 550);
    outerWalls(w, 3450);
    run(w, "ui_plan", {{"level", "2FL"}});
    w.viewport().fitAll();
    w.activateTool(Id::Roof);
    clicks(w, {{0, 0, 3450}, {6 * M, 0, 3450}, {6 * M, 4 * M, 3450}, {0, 4 * M, 3450}, {0, 0, 3450}});
    const auto roofs = ofKind(w, "roof");
    QCOMPARE(roofs.size(), std::size_t{1});
    const auto bearing = doc::Modeler::roofBearingZ(w.modeler().document(), roofs[0]->id);
    QVERIFY(bearing);
    QCOMPARE(std::lround(*bearing), 6350L);
    QVERIFY2(w.statusText().contains(QStringLiteral("6,350")) || w.statusText().contains(QStringLiteral("6350")), qPrintable(w.statusText()));
    w.modeler().undo();
    QVERIFY(ofKind(w, "roof").empty());  // one step
    // Over the first storey only (its walls end at 2FL): on 2FL, as drawn in the plan of 1FL.
    run(w, "ui_plan", {{"level", "1FL"}});
    for (const doc::Object* o : ofKind(w, "wall"))
      if (w.modeler().document().worldBounds(*o).CornerMin().Z() > 3000) {
        w.modeler().undo();  // the upper walls
        break;
      }
    w.activateTool(Id::Roof);
    clicks(w, {{0, 0, 550}, {6 * M, 0, 550}, {6 * M, 4 * M, 550}, {0, 4 * M, 550}, {0, 0, 550}});
    QCOMPARE(ofKind(w, "roof").size(), std::size_t{1});
    QCOMPARE(std::lround(*doc::Modeler::roofBearingZ(w.modeler().document(), ofKind(w, "roof")[0]->id)), 3450L);
  }

  // S7: 「壁」 taken in the plan of the ground (the site just drawn): the house's walls stand on 1FL, and are a storey high.
  void wallsBegunOnTheGroundStandOnTheFirstFloor() {
    app::MainWindow w;
    shown(w);
    levels(w);
    run(w, "ui_plan", {{"level", "GL"}});
    w.activateTool(Id::Wall);
    QCOMPARE(std::lround(w.viewport().workOffset()), 550L);
    QVERIFY2(w.statusText().contains(QStringLiteral("1FL")), qPrintable(w.statusText()));
    clicks(w, {{0, 0, 550}, {4 * M, 0, 550}});  // the view as it opens
    QTest::keyClick(&w.viewport(), Qt::Key_Return);
    QTRY_COMPARE(ofKind(w, "wall").size(), std::size_t{1});
    const Bnd_Box box = w.modeler().document().worldBounds(*ofKind(w, "wall")[0]);
    QCOMPARE(std::lround(box.CornerMin().Z()), 550L);
    QCOMPARE(std::lround(box.CornerMax().Z()), 3450L);
    // The ground's plan chosen again with the tool in hand: from the ground, up to 2FL, not the 550 up to 1FL.
    run(w, "ui_plan", {{"level", "GL"}});
    clicks(w, {{0, M, 0}, {4 * M, M, 0}});
    QTest::keyClick(&w.viewport(), Qt::Key_Return);
    QTRY_COMPARE(ofKind(w, "wall").size(), std::size_t{2});
    const Bnd_Box low = w.modeler().document().worldBounds(*ofKind(w, "wall")[1]);
    QCOMPARE(std::lround(low.CornerMin().Z()), 0L);
    QCOMPARE(std::lround(low.CornerMax().Z()), 3450L);
  }

  // S12: a small window whose sill is over the plan's cut (a lavatory's, 1,400): seen and chosen in the plan, as on the sheet.
  void aHighWindowIsInThePlan() {
    app::MainWindow w;
    shown(w);
    levels(w);
    const json wall = run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 550}});
    const std::string id = wall.contains("ids") ? wall.at("ids")[0].get<std::string>() : wall.at("id").get<std::string>();
    run(w, "place_openings", {{"host", id}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 550 + 1650}}, {"width", 600}, {"height", 500}, {"sill", 1400}});
    run(w, "set_opening_fittings", {{"host", id}, {"fitting", {{"type", "sliding_double"}}}});
    run(w, "ui_plan", {{"level", "1FL"}});
    w.viewport().fitAll();
    w.activateTool(Id::Select);
    w.viewport().syncNow();
    QCOMPARE(w.viewport().openingTagTexts().size(), std::size_t{1});
    QVERIFY(w.viewport().openingSymbolEdgeCount() > 0);
    clicks(w, {{3 * M, -30, 550}});
    const auto chosen = app::selectedOpeningOf(w);
    QVERIFY(chosen);
    QCOMPARE(chosen->first, id);
    // Not in the plan of the storey over it.
    run(w, "ui_plan", {{"level", "2FL"}});
    w.viewport().syncNow();
    QVERIFY(w.viewport().openingTagTexts().empty());
  }

  // S13: a room named as it is put down: its use is what its name says; one the person gave stays.
  void aRoomsNameGivesItsUse() {
    app::MainWindow w;
    shown(w);
    levels(w);
    outerWalls(w, 550);
    run(w, "ui_plan", {{"level", "1FL"}});
    w.viewport().fitAll();
    w.activateTool(Id::Room);
    clicks(w, {{2 * M, 2 * M, 550}});
    QCOMPARE(ofKind(w, "room").size(), std::size_t{1});
    const doc::ObjectId id = ofKind(w, "room")[0]->id;
    const auto useOf = [&] { return doc::roomFinishOf(*w.modeler().document().find(id)).use; };
    w.activeTool()->applyMeasurement(QStringLiteral("寝室"));
    QCOMPARE(useOf(), std::string("寝室"));
    QVERIFY2(w.statusText().contains(QStringLiteral("用途")), qPrintable(w.statusText()));
    w.modeler().undo();
    QVERIFY(!w.modeler().document().find(id));  // put down and named: one step
    clicks(w, {{2 * M, 2 * M, 550}});
    const doc::ObjectId again = ofKind(w, "room")[0]->id;
    w.activeTool()->applyMeasurement(QStringLiteral("和室"));  // a bedroom or a living room: left to the person
    QCOMPARE(doc::roomFinishOf(*w.modeler().document().find(again)).use, std::string());
  }

  // S1: 「敷地境界にする」 with nothing drawn begins the drawing; with the one outline there, that one, chosen or not.
  void theSiteBoundaryButtonLeadsOn() {
    app::MainWindow w;
    shown(w);
    levels(w);
    QVERIFY(row(w, 1, QStringLiteral("敷地境界")));
    go(w)->click();
    QCOMPARE(w.activeTool()->name(), QStringLiteral("矩形"));
    QVERIFY(w.viewport().planCut());
    clicks(w, {{0, 0, 0}, {5000, 4000, 0}});
    Answer answer(QStringLiteral("敷地境界"), [](QDialog* dialog) {
      dialog->findChildren<QLineEdit*>().first()->setText(QStringLiteral("測量図"));
      dialog->accept();
    });
    QVERIFY(row(w, 1, QStringLiteral("敷地境界")));
    go(w)->click();
    QTRY_VERIFY(answer.seen);
    QTRY_VERIFY(w.modeler().document().settings().siteBoundary.has_value());
  }

  // S3: 「道路・接道情報を入力」 with no side chosen waits for the side to be clicked, and its window opens then.
  void theRoadButtonWaitsForItsSide() {
    app::MainWindow w;
    shown(w);
    levels(w);
    const std::string site = run(w, "create_polygon", {{"points", {{-3000, -3000, 0}, {9000, -3000, 0}, {9000, 8000, 0}, {-3000, 8000, 0}}}}).at("id");
    run(w, "set_site_boundary", {{"outline", site}, {"source", "架空"}});
    QVERIFY(row(w, 1, QStringLiteral("道路")));
    go(w)->click();
    QCOMPARE(w.activeTool()->name(), QStringLiteral("選択"));
    QVERIFY2(w.statusText().contains(QStringLiteral("クリック")), qPrintable(w.statusText()));
    w.viewport().syncNow();
    double wide = 0;
    Answer answer(QStringLiteral("道路・接道情報"), [&](QDialog* dialog) {
      for (const QLabel* l : dialog->findChildren<QLabel*>())
        if (l->text().contains(QStringLiteral("12.000"))) wide = 12;
      dialog->reject();
    });
    clicks(w, {{2000, -3000, 0}});
    QTRY_VERIFY(answer.seen);
    QCOMPARE(wide, 12.0);
    // Something else begun: not waited for any more.
    w.setSelection({});
    QVERIFY(row(w, 1, QStringLiteral("道路")));
    go(w)->click();
    w.activateTool(Id::Line);
    w.activateTool(Id::Select);
    Answer none(QStringLiteral("道路・接道情報"), [](QDialog* dialog) { dialog->reject(); });
    clicks(w, {{2000, -3000, 0}});
    QTest::qWait(400);
    QVERIFY(!none.seen);
  }

  // S33: 接地外周 is not drawn a second time: from the outer walls of the first storey, as they stand.
  void theGroundOutlineComesFromTheWalls() {
    app::MainWindow w;
    shown(w);
    levels(w);
    outerWalls(w, 550);
    const std::string site = run(w, "create_polygon", {{"points", {{-3000, -3000, 0}, {9000, -3000, 0}, {9000, 8000, 0}, {-3000, 8000, 0}}}}).at("id");
    run(w, "set_site_boundary", {{"outline", site}, {"source", "架空"}});
    const auto steps = w.modeler().history().undoCount();
    QVERIFY(row(w, 1, QStringLiteral("接地外周")));
    {
      Answer cancel(QStringLiteral("建物の接地外周・高さ"), [](QDialog* dialog) { dialog->reject(); });
      go(w)->click();
      QTRY_VERIFY(cancel.seen);
      QTRY_COMPARE(w.modeler().history().undoCount(), steps);  // nothing left behind
    }
    QVERIFY(row(w, 1, QStringLiteral("接地外周")));
    double area = 0;
    Answer answer(QStringLiteral("建物の接地外周・高さ"), [&](QDialog* dialog) {
      for (const doc::Object& o : w.modeler().document().objects())
        if (o.id != site && !o.attributes.count("kind"))
          if (const auto g = w.modeler().document().siteBoundaryGeometry(o.id)) area = g->areaMm2;
      dialog->reject();
    });
    go(w)->click();
    QTRY_VERIFY(answer.seen);
    QVERIFY(std::abs(area - 6 * M * 4 * M) < 1000);
  }

  // S19: a storey with no bearing wall: its outer walls' window at once, not the walls chosen and the window looked for.
  // S23, S24: 「柱の小径」 leads to where it is given, and the Wd from the model's weights is there.
  // S25: too thin a post is made thicker in the frame's window.
  void theColumnsRowLeadsToItsFigures() {
    app::MainWindow w;
    shown(w);
    framedHouse(w);
    // Opened for the first time, nothing saved yet: the Wd is there already.
    QVERIFY(row(w, 7, QStringLiteral("壁量の入力")));
    QString first;
    Answer begun(QStringLiteral("wallQuantityDialog"), [&](QDialog* dialog) {
      first = dialog->findChild<QTableWidget*>(QStringLiteral("wallFloors"))->item(0, 16)->text();
      dialog->reject();
    });
    go(w)->click();
    QTRY_VERIFY_WITH_TIMEOUT(begun.seen, 20000);
    QVERIFY2(first.toDouble() > 0, qPrintable(first));
    run(w, "set_wall_calculation", {{"from_model", true}, {"inputs", {{"co_designated", false}, {"wind_coefficient_cm_m2", 50}}}});
    // As a person's window left it: no Wd.
    json saved = json::parse(w.modeler().document().settings().wallCalculation);
    QVERIFY(saved.at("floors")[0].contains("wd_n_m2"));
    const double wd = saved["floors"][0]["wd_n_m2"].get<double>();
    saved["floors"][0].erase("wd_n_m2"), saved["floors"][0].erase("wd_source");
    QVERIFY(w.modeler().setWallCalculation(saved.dump()));

    QVERIFY(row(w, 7, QStringLiteral("1階 X方向の壁量")) || row(w, 7, QStringLiteral("1FL X方向の壁量")) || row(w, 7, QStringLiteral("1階 X")));
    Answer walls(QStringLiteral("bearingWallDialog"), [](QDialog* dialog) { dialog->reject(); });
    QVERIFY2(go(w)->text().contains(QStringLiteral("耐力壁を入れる")), qPrintable(go(w)->text()));
    go(w)->click();
    QTRY_VERIFY(walls.seen);

    QVERIFY(row(w, 7, QStringLiteral("柱の小径（令第43条第1項）")));
    QVERIFY(!go(w)->isHidden());
    QString there, from;
    Answer quantity(QStringLiteral("wallQuantityDialog"), [&](QDialog* dialog) {
      auto* floors = dialog->findChild<QTableWidget*>(QStringLiteral("wallFloors"));
      there = floors->item(0, 16)->text(), from = floors->item(0, 17)->text();
      for (auto* button : dialog->findChildren<QPushButton*>())
        if (button->text() == QStringLiteral("保存して閉じる")) return button->click();
      dialog->reject();
    });
    go(w)->click();
    QTRY_VERIFY_WITH_TIMEOUT(quantity.seen, 20000);
    QCOMPARE(there.toDouble(), wd);
    QVERIFY2(from.contains(QStringLiteral("モデルの重さから")), qPrintable(from));
    QTRY_COMPARE(json::parse(w.modeler().document().settings().wallCalculation)["floors"][0].value("wd_n_m2", 0.0), wd);

    // A load over what 105 carries: thicker, in the frame's window.
    saved = json::parse(w.modeler().document().settings().wallCalculation);
    saved["floors"][0]["wd_n_m2"] = 9000, saved["floors"][0]["wd_source"] = "架空の荷重";
    QVERIFY(w.modeler().setWallCalculation(saved.dump()));
    QVERIFY(row(w, 7, QStringLiteral("柱の小径（令第43条第1項）")));
    QVERIFY2(go(w)->text().contains(QStringLiteral("柱を太く")), qPrintable(go(w)->text()));
    bool chose = false;
    Answer frame(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      if (auto* size = dialog->findChild<QComboBox*>(QStringLiteral("timberColumnSection"))) {
        size->setCurrentIndex(size->findData(QStringLiteral("TIMBER-120x120")));
        chose = size->currentIndex() >= 0;
      }
      dialog->accept();
    });
    QCOMPARE(columnSection(w), std::string("105"));
    go(w)->click();
    QTRY_VERIFY_WITH_TIMEOUT(frame.seen, 20000);
    QVERIFY(chose);
    QTRY_VERIFY_WITH_TIMEOUT(w.hasPendingProposal(), 30000);
    w.applyProposal();
    QTRY_COMPARE_WITH_TIMEOUT(columnSection(w), std::string("120"), 30000);
  }

  // S26: 「不足」 of the energy checklist opens the insulation that falls short, with what is asked; S29: the unit's 品番.
  void theEnergyRowsHaveAWay() {
    app::MainWindow w;
    shown(w);
    levels(w);
    const std::string site = run(w, "create_polygon", {{"points", {{-3000, -3000, 0}, {9000, -3000, 0}, {9000, 8000, 0}, {-3000, 8000, 0}}}}).at("id");
    run(w, "set_site_boundary", {{"outline", site}, {"source", "架空"}});
    run(w, "set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
    const std::string roof = run(w, "create_roof", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}}}, {"kind", "gable"}, {"height", 3450}, {"pitch", 4}, {"eave", 450}}).at("id");
    run(w, "set_insulation", {{"ids", {roof}}, {"material", "グラスウール（架空）"}, {"thickness_mm", 90}, {"conductivity", 0.038}, {"placement", "fill"}, {"source", "架空"}});
    QVERIFY(row(w, 9, QStringLiteral("仕様基準の照合")));
    const QString said = w.findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"))->text();
    QVERIFY2(said.contains(QStringLiteral("R≧")), qPrintable(said));
    QVERIFY(!go(w)->isHidden());
    Answer insulation(QStringLiteral("insulationDialog"), [](QDialog* dialog) { dialog->reject(); });
    go(w)->click();
    QTRY_VERIFY(insulation.seen);
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{roof});
    run(w, "set_equipment", {{"items", {{{"kind", "ventilation"}, {"name", "第三種換気"}}}}});
    QVERIFY(row(w, 9, QStringLiteral("換気設備の品番")));
    QVERIFY(!go(w)->isHidden());
    QCOMPARE(go(w)->text(), QStringLiteral("設備の機器を入力"));
  }

  // S35: a detector put too near the wall is said when it is put, not only by the row of stage 3 later. S31: the slope of the roof chosen
  // before does not stay in the box below while devices are put.
  void aDetectorTooNearTheWallIsSaidAtOnce() {
    app::MainWindow w;
    shown(w);
    levels(w);
    outerWalls(w, 550);
    run(w, "create_room", {{"at", {3 * M, 2 * M}}, {"base", 550}, {"name", "寝室"}, {"use", "寝室"}});
    const std::string roof = run(w, "create_roof", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}}}, {"kind", "gable"}, {"height", 3450}, {"pitch", 4}, {"eave", 450}}).at("id");
    w.activateTool(Id::Select);
    run(w, "ui_plan", {{"level", "1FL"}});
    w.setSelection({});
    QTest::qWait(100);
    w.setSelection({roof});
    auto* box = w.findChild<QLineEdit*>(QStringLiteral("measurementBox"));
    QTRY_COMPARE(box->text(), QStringLiteral("4"));
    QAction* smoke = nullptr;
    for (QAction* a : w.findChildren<QAction*>())
      if (a->text().contains(QStringLiteral("煙式"))) smoke = a;
    QVERIFY(smoke);
    smoke->trigger();
    QTest::qWait(100);
    QCOMPARE(box->text(), QString());
    clicks(w, {{300, 2 * M, 550}});
    QCOMPARE(ofKind(w, "device").size(), std::size_t(1));
    QVERIFY2(w.statusText().contains(QStringLiteral("壁から 0.")), qPrintable(w.statusText()));
    clicks(w, {{2 * M, 2 * M, 550}});
    QCOMPARE(ofKind(w, "device").size(), std::size_t(2));
    QVERIFY2(!w.statusText().contains(QStringLiteral("壁から")), qPrintable(w.statusText()));
  }
};

QTEST_MAIN(BlankWalk1Gui)
#include "test_blankwalk1_gui.moc"
