// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): a window opened and closed with OK keeps what it has no field for, one operation is
// one undo step, and the windows and commands that one side lacked.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTableWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>

#include "GuiWindow.h"
#include "AiBridge.h"
#include "MainWindow.h"
#include "ScreenInputs.h"
#include "WallQuantityDialog.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using app::MainWindow;
using json = nlohmann::json;

namespace {
json call(MainWindow& w, const std::string& command, const json& args = json::object()) {
  return json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
}
json good(MainWindow& w, const std::string& command, const json& args = json::object()) {
  const json r = call(w, command, args);
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 800).c_str());
  return r.value("result", json::object());
}
// What is done in the modal window the next call opens; closed whatever happens. False: none came.
bool during(const std::function<void()>& open, const std::function<void(QDialog&)>& act) {
  bool seen = false;
  sbr::test::whenWindow(200, qApp, [&] {
    auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!d) return;
    seen = true;
    act(*d);
    if (d->isVisible()) d->reject();
  });
  open();
  for (int i = 0; i < 40 && !seen; ++i) QTest::qWait(50);
  return seen;
}
void site(MainWindow& w) {
  good(w, "set_site_boundary", {{"points", {{-3000, -3000}, {12000, -3000}, {12000, 12000}, {-3000, 12000}}}, {"source", "架空の測量図"}});
}
std::string wall(MainWindow& w, bool window = false) {
  const json made = good(w, "create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"base", 0}, {"height", 2800}, {"type", "exterior_siding"}});
  const std::string id = made.contains("id") ? made["id"].get<std::string>() : made["ids"][0].get<std::string>();
  if (window)
    good(w, "place_openings", {{"host", id}, {"face_normal", {0, -1, 0}}, {"at", {2000, 0, 1500}}, {"width", 1650}, {"height", 1100}});
  return id;
}
}  // namespace

class GuiMcpAudit2 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepTests"));  // (without names Windows keeps no settings)
    QCoreApplication::setApplicationName(QStringLiteral("mcpaudit2"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
  }
  void cleanup() { QSettings().remove(QStringLiteral("drawing/project")); }

  void readyMadeMaterialsByTheirNames() {
    MainWindow w;
    w.show();
    const json list = good(w, "preset_materials").value("presets", json::array());
    QVERIFY(list.size() > 2);
    const std::string a = list[0]["name"], b = list[1]["name"];
    const auto before = w.modeler().history().undoCount();
    const json made = good(w, "add_preset_material", {{"names", {a, b}}});
    QCOMPARE(w.modeler().history().undoCount(), before + 1);
    QCOMPARE(made["materials"][0]["added"].get<bool>(), true);
    const auto* m = w.modeler().document().findMaterial(made["materials"][0]["material"].get<std::string>());
    QVERIFY(m && m->name == a);
    // There already: kept, no step.
    const json again = good(w, "add_preset_material", {{"names", json::array({a})}});
    QCOMPARE(again["materials"][0]["material"], made["materials"][0]["material"]);
    QCOMPARE(w.modeler().history().undoCount(), before + 1);
    // One of them unknown: none is made.
    const std::string c = list[2]["name"];
    QVERIFY(!call(w, "add_preset_material", {{"names", {c, "無い素材"}}}).value("ok", true));
    QCOMPARE(w.modeler().history().undoCount(), before + 1);
    for (const auto& one : w.modeler().document().materials()) QVERIFY(one.name != c);
    QVERIFY(w.modeler().history().undo());
    w.modeler().history().markClean();
  }

  void aViewOfItsOwn() {
    MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    const json seen = good(w, "set_view", {{"eye", {-5000, -8000, 1600}}, {"target", {2000, 0, 1500}}, {"perspective", true}});
    QCOMPARE(seen["view"].get<std::string>(), std::string("custom"));
    good(w, "go_to_scene", {{"save", true}, {"name", "外観"}});
    const auto& camera = w.modeler().document().settings().scenes.back().camera;
    QVERIFY(std::abs(camera.eye[0] + 5000) < 1 && std::abs(camera.target[0] - 2000) < 1 && camera.perspective);
    QVERIFY(!call(w, "set_view", {{"eye", {0, 0, 0}}}).value("ok", true));
    QVERIFY(!call(w, "set_view").value("ok", true));
    good(w, "set_view", {{"view", "top"}});
    w.modeler().history().markClean();
  }

  // The name typed on this computer for another project went before the project's own.
  void theProjectsOwnNameIsOnItsDrawings() {
    MainWindow w;
    w.show();
    QSettings().setValue(QStringLiteral("drawing/project"), QStringLiteral("前の家"));
    QCOMPARE(app::drawingProjectName(w.modeler().document()), std::string("前の家"));
    good(w, "set_project_outline", {{"items", {{"project_name", "丘の家"}}}});
    QCOMPARE(app::drawingProjectName(w.modeler().document()), std::string("丘の家"));
    w.modeler().history().markClean();
  }

  void theDistrictPlanKeepsWhatHasNoField() {
    MainWindow w;
    w.show();
    site(w);
    good(w, "set_district_plan", {{"status", "inside"}, {"name", "丘の地区"}, {"source", {{"title", "架空の条例"}, {"note", "写し"}}}, {"items", {{"greening_min_pct", 5}, {"design_text", "屋根は落ち着いた色"}, {"fence", {{"open_required", false}, {"text", "1.2m 以下"}}}}}});
    const json before = json::parse(doc::districtPlanJson(w.modeler().document()));
    QVERIFY(before["district"]["items"].contains("greening_min_pct"));
    QVERIFY(during([&] { w.showDistrictPlanDialog(); }, [](QDialog& d) {
      QCOMPARE(d.findChild<QDoubleSpinBox*>(QStringLiteral("districtGreening"))->value(), 5.0);
      d.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();
    }));
    const json after = json::parse(doc::districtPlanJson(w.modeler().document()));
    QCOMPARE(QString::fromStdString(after["district"]["items"].dump()), QString::fromStdString(before["district"]["items"].dump()));
    w.modeler().history().markClean();
  }

  void theDrainBasisIsGivenOnTheScreen() {
    MainWindow w;
    w.show();
    QVERIFY(w.findChild<QAction*>(QStringLiteral("drainBasisAction")));
    const auto before = w.modeler().history().undoCount();
    QVERIFY(during([&] { app::editDrainBasis(w.modeler(), &w); }, [](QDialog& d) {
      d.findChild<QLineEdit*>(QStringLiteral("drainBasisName"))->setText(QStringLiteral("架空の市の指針"));
      d.findChild<QLineEdit*>(QStringLiteral("drainBasisSource"))->setText(QStringLiteral("架空の指針 表1"));
      d.findChild<QPushButton*>(QStringLiteral("drainBasisAdd"))->click();
      auto* t = d.findChild<QTableWidget*>(QStringLiteral("drainBasisSlopes"));
      auto* ok = d.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      ok->click();
      QVERIFY(d.isVisible());  // no size: said, and what was typed stays
      t->item(0, 0)->setText(QStringLiteral("65"));
      ok->click();
      QVERIFY(!d.isVisible());
    }));
    QCOMPARE(w.modeler().history().undoCount(), before + 1);
    const auto basis = doc::drainBasisOf(w.modeler().document());
    QCOMPARE(basis.name, std::string("架空の市の指針"));
    QCOMPARE(basis.slopes.size(), std::size_t(1));
    QCOMPARE(basis.slopes[0].minSlope, std::string("1/50"));
    w.modeler().history().markClean();
  }

  void aStageIsConfirmedWithWhoAndWhy() {
    MainWindow w;
    w.show();
    site(w);
    const auto before = w.modeler().history().undoCount();
    QVERIFY(during([&] { app::confirmStageWithNote(w.modeler(), 2, &w); }, [](QDialog& d) {
      d.findChild<QLineEdit*>(QStringLiteral("stageNoteBy"))->setText(QStringLiteral("設計者"));
      d.findChild<QLineEdit*>(QStringLiteral("stageNoteText"))->setText(QStringLiteral("窓口で確かめた"));
      auto* on = d.findChild<QLineEdit*>(QStringLiteral("stageNoteOn"));
      on->setText(QStringLiteral("きのう"));
      auto* ok = d.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      ok->click();
      QVERIFY(d.isVisible());
      on->setText(QStringLiteral("2027-01-05"));
      ok->click();
    }));
    QCOMPARE(w.modeler().history().undoCount(), before + 1);
    const auto c = doc::permitConfirmation(w.modeler().document(), 2);
    QCOMPARE(c.by, std::string("設計者"));
    QCOMPARE(c.note, std::string("窓口で確かめた"));
    QCOMPARE(c.on, std::string("2027-01-05"));
    w.modeler().history().markClean();
  }

  // The performance window: one step for all it writes, and the part that opens for 排煙 with its basis.
  void theOpeningsWindowGivesTheSmokePart() {
    MainWindow w;
    w.show();
    const std::string id = wall(w, true);
    const auto before = w.modeler().history().undoCount();
    QVERIFY(during([&] { w.showOpeningPerformanceDialog(id, 1); }, [](QDialog& d) {
      auto* ok = d.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      d.findChild<QDoubleSpinBox*>(QStringLiteral("openingUValue"))->setValue(2.33);
      d.findChild<QLineEdit*>(QStringLiteral("openingPerformanceSource"))->setText(QStringLiteral("カタログ"));
      d.findChild<QDoubleSpinBox*>(QStringLiteral("openingSmokeRatio"))->setValue(0.5);
      QVERIFY(!ok->isEnabled());  // its basis first
      d.findChild<QLineEdit*>(QStringLiteral("openingSmokeBasis"))->setText(QStringLiteral("開く角度 45°"));
      QVERIFY(ok->isEnabled());
      ok->click();
    }));
    QCOMPARE(w.modeler().history().undoCount(), before + 1);
    const auto rows = doc::openingSchedule(w.modeler().document()).rows;
    QCOMPARE(rows.size(), std::size_t(1));
    QVERIFY(std::abs(rows[0].uValue - 2.33) < 1e-9 && std::abs(rows[0].smokeRatio - 0.5) < 1e-9);
    // Opened again and closed with OK: nothing to undo.
    QVERIFY(during([&] { w.showOpeningPerformanceDialog(id, 1); }, [](QDialog& d) {
      QCOMPARE(d.findChild<QDoubleSpinBox*>(QStringLiteral("openingSmokeRatio"))->value(), 0.5);
      d.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    }));
    QVERIFY(std::abs(doc::openingSchedule(w.modeler().document()).rows[0].smokeRatio - 0.5) < 1e-9);
    w.modeler().history().markClean();
  }

  void theWallQuantityWindowKeepsTheEccentricity() {
    MainWindow w;
    w.show();
    const json ecc = {{"checked", true}, {"basis", "架空の構造計算書"}, {"rows", {{{"floor", "1"}, {"direction", "X"}, {"ratio", 0.1}}, {{"floor", "1"}, {"direction", "Y"}, {"ratio", 0.2}}}}};
    const json inputs = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "架空"}, {"eccentricity", ecc},
                         {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 40}, {"weight_kn", 80}, {"wind_x_m2", 20}, {"wind_y_m2", 20}, {"walls_complete", false}}}}, {"walls", json::array()}};
    good(w, "set_wall_calculation", {{"inputs", inputs}});
    app::WallQuantityDialog dialog(&w);
    dialog.reload();
    dialog.refreshNow();
    QVERIFY(dialog.applyInputs().ok());
    const json kept = good(w, "check_wall_quantity");
    QVERIFY2(kept.dump().find("架空の構造計算書") != std::string::npos, kept.dump().substr(0, 600).c_str());
    w.modeler().history().markClean();
  }

  void theSetSaysItsPaperAndName() {
    MainWindow w;
    w.show();
    site(w);
    wall(w);
    const json r = good(w, "render_drawing_set", {{"sheet", 1}, {"paper", "A2"}, {"project", "丘の家"}});
    QCOMPARE(QString::fromStdString(r["used"].dump()), QString::fromStdString(json({{"paper", "A2"}, {"project", "丘の家"}}).dump()));
    QVERIFY(!call(w, "render_drawing_set", {{"sheet", 1}, {"paper", "B5"}}).value("ok", true));
    w.modeler().history().markClean();
  }

  void aFittingTypesRegistrationIsTakenAway() {
    MainWindow w;
    w.show();
    const std::string id = wall(w, true);
    const auto named = w.modeler().defineFittingType("居間の窓", R"({"type": "sliding_double"})", id, 1);
    QVERIFY2(named.ok(), named.ok() ? "" : named.error().c_str());
    const auto before = w.modeler().history().undoCount();
    w.setSelection({id});
    QTest::qWait(300);
    auto* drop = w.findChild<QPushButton*>(QStringLiteral("openingRemoveFittingType1"));
    QVERIFY(drop && drop->isEnabled());
    drop->click();
    QTRY_VERIFY(w.modeler().fittingTypes().count("居間の窓") == 0);
    QCOMPARE(w.modeler().history().undoCount(), before + 1);
    QVERIFY(w.modeler().history().undo());
    QCOMPARE(w.modeler().fittingTypes().count("居間の窓"), std::size_t(1));
    w.modeler().history().markClean();
  }

  void theFacesPaintIsTakenAwayInOneStep() {
    MainWindow w;
    w.show();
    const std::string id = wall(w);
    const json made = good(w, "add_preset_material", {{"names", json::array({good(w, "preset_materials")["presets"][0]["name"]})}});
    good(w, "paint_faces", {{"id", id}, {"faces", json::array({1})}, {"material", made["materials"][0]["material"]}});
    QVERIFY(!w.modeler().document().find(id)->faceMaterials.empty());
    const auto before = w.modeler().history().undoCount();
    QVERIFY(w.modeler().clearFaceMaterials({id}).ok());
    QCOMPARE(w.modeler().history().undoCount(), before + 1);
    w.modeler().history().markClean();
  }
};

QTEST_MAIN(GuiMcpAudit2)
#include "test_mcpaudit2_gui.moc"
