// Lane floor1 (docs/lanes/structurecalc.md) on the screen: ツール › 木造 › 水平構面（床・屋根）の検定 names what is missing and calls nothing
// within, takes the floors' make, the wall lines' shares and the joints (one undo step), and then shows the bays, the Q and M
// diagram and the joints' pull the AI's floor_diaphragm gives.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <nlohmann/json.hpp>
#include "FloorDiaphragmDialog.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
const QString kFake = QStringLiteral("計算テストの仮の値");
json call(api::CommandApi& api, const std::string& command, json args = json::object()) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
json wall(const std::string& id, const std::string& floor, const char* dir, double x0, double y0, double x1, double y1) {
  return {{"id", id}, {"floor", floor}, {"direction", dir}, {"start", {x0 * M, y0 * M}}, {"end", {x1 * M, y1 * M}}, {"height_mm", 2700}, {"spec", "plywood_n50_150"}, {"verified", true}};
}
// tests/test_floor1.cpp's two-storey house, the second floor open over one corner.
void house(doc::Modeler& m, api::CommandApi& api) {
  const json frame = call(api, "generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2},
                                                              {"floor_openings", json::array({{{"storey", 2}, {"x", {0, 2}}, {"y", {0, 2}}}})}}},
                                                  {"preview", false}, {"expected_revision", m.history().revision()}});
  std::string n1, n2;
  double fl1 = 0, fl2 = 0, eave = 0;
  for (const auto& l : m.levels()) {
    if (l.id == frame.at("levels").at("first_fl")) n1 = l.name, fl1 = l.elevation;
    if (l.id == frame.at("levels").at("second_fl")) n2 = l.name, fl2 = l.elevation;
    if (l.id == frame.at("levels").at("eave_top")) eave = l.elevation;
  }
  call(api, "create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
  call(api, "create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
  call(api, "create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
  call(api, "generate_frame", {{"replace", frame.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
  // As in test_floor1.cpp: a bearing wall with no wall drawn at it is not counted (lane wallmove1), and its line would not be there.
  call(api, "create_wall", {{"points", {{4 * M, 0}, {4 * M, 6 * M}}}, {"thickness", 120}, {"height", eave - fl2}, {"base", fl2}});
  json walls = json::array();
  for (const std::string f : {"1", "2"}) {
    walls.push_back(wall(f + "Y0", f, "Y", 0, 1, 0, 3));
    walls.push_back(wall(f + "Y8", f, "Y", 8, 1, 8, 3));
    walls.push_back(wall(f + "X0", f, "X", 1, 0, 3, 0));
    walls.push_back(wall(f + "X6", f, "X", 1, 6, 3, 6));
  }
  walls.push_back(wall("2Y4", "2", "Y", 4, 1, 4, 2));
  const auto floor = [](const char* id, const std::string& name, double wind) {
    return json{{"id", id}, {"name", name}, {"wind_x_m2", wind}, {"wind_y_m2", wind}, {"walls_complete", true}};
  };
  call(api, "set_wall_calculation", {{"inputs", {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake.toStdString()},
                                                 {"floors", json::array({floor("1", n1, 30), floor("2", n2, 15)})}, {"walls", walls}}}});
}
}  // namespace

class Floor1Gui : public QObject {
  Q_OBJECT
 private slots:
  void theWindowNamesWhatIsMissingAndGivesTheCheck() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.findChild<QAction*>(QStringLiteral("floorDiaphragmAction")));
    auto& m = w.modeler();
    api::CommandApi api{m};
    house(m, api);
    app::FloorDiaphragmDialog dialog(&w);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    const auto table = [&](const char* name) { return dialog.findChild<QTableWidget*>(QString::fromLatin1(name)); };
    auto *surfaces = table("floorSurfaces"), *lines = table("floorLines"), *joints = table("floorJoints"), *bays = table("floorBays"), *pulls = table("floorPulls");
    auto* status = dialog.findChild<QLabel*>(QStringLiteral("floorStatus"));
    auto* tabs = dialog.findChild<QTabWidget*>(QStringLiteral("floorTabs"));
    auto* which = dialog.findChild<QComboBox*>(QStringLiteral("floorWhich"));
    auto* diagram = dialog.findChild<app::DiaphragmDiagram*>(QStringLiteral("floorDiagram"));
    QVERIFY(surfaces && lines && joints && bays && pulls && status && tabs && which && diagram);
    // A value of the chapter before stands beside the cells to write in, never in them (lane link1).
    for (int r = 0; r < lines->rowCount(); ++r) {
      QVERIFY(lines->item(r, 3)->text().isEmpty() && lines->item(r, 4)->text().isEmpty() && lines->item(r, 5)->text().isEmpty());
      QVERIFY(!(lines->item(r, 6)->flags() & Qt::ItemIsEditable));
    }
    // Before: the floor, the roof and the lines are there; no force, so nothing is called within.
    QVERIFY2(surfaces->rowCount() == 2, qPrintable(status->text()));
    QCOMPARE(lines->rowCount(), 9);  // above X0 X4 X8 Y0 Y6, below X0 X8 Y0 Y6
    QCOMPARE(joints->rowCount(), 2);
    QVERIFY(bays->rowCount() > 0);
    for (int r = 0; r < bays->rowCount(); ++r) QCOMPARE(bays->item(r, 3)->text(), QStringLiteral("未評価"));
    QVERIFY(!diagram->drawn());
    QVERIFY2(status->text().contains(QStringLiteral("足りない物")), qPrintable(status->text()));
    // A force with no source is refused in words and nothing changes.
    const auto revision = m.history().revision();
    lines->item(0, 3)->setText(QStringLiteral("8"));
    QVERIFY(!dialog.applyInputs());
    QVERIFY2(status->text().contains(QStringLiteral("出典")), qPrintable(status->text()));
    QCOMPARE(m.history().revision(), revision);
    // Everything typed in, full-width digits too: one undo step.
    for (int r = 0; r < lines->rowCount(); ++r) {
      const bool above = lines->item(r, 0)->text().contains(QStringLiteral("2FL"));
      lines->item(r, 3)->setText(above ? QStringLiteral("５") : QStringLiteral("16"));
      lines->item(r, 4)->setText(above ? QStringLiteral("4") : QStringLiteral("12"));
      lines->item(r, 5)->setText(kFake);
    }
    for (int r = 0; r < surfaces->rowCount(); ++r) {
      auto* make = qobject_cast<QComboBox*>(surfaces->cellWidget(r, 2));
      QVERIFY(make);
      const int at = std::max(make->findData(QStringLiteral("f5")), make->findData(QStringLiteral("roof_ply")));
      QVERIFY(at > 0);
      make->setCurrentIndex(at);
    }
    for (int r = 0; r < joints->rowCount(); ++r) joints->item(r, 2)->setText(QStringLiteral("10")), joints->item(r, 3)->setText(kFake);
    QVERIFY2(dialog.applyInputs(), qPrintable(status->text()));
    QCOMPARE(m.history().revision(), revision + 1);
    // The window is the AI's answer.
    const json report = call(api, "floor_diaphragm");
    int n = 0;
    bool open = false;
    for (std::size_t k = report.at("storeys").size(); k-- > 0;)
      for (const json& d : report.at("storeys")[k].at("directions"))
        for (const json& b : d.at("bays")) {
          QCOMPARE(bays->item(n, 7)->text(), QString::number(b.at("qa_kn").get<double>(), 'f', 2));
          QCOMPARE(bays->item(n, 3)->text(), b.at("status") == "over" ? QStringLiteral("超える") : QStringLiteral("以内（参考）"));
          open = open || b.at("gap_m").get<double>() > 1.7;  // the open corner is taken off the depth
          ++n;
        }
    QCOMPARE(bays->rowCount(), n);
    QVERIFY(open);
    QCOMPARE(pulls->rowCount(), static_cast<int>(report.at("joints").size() + report.at("brace_tops").size()));
    QVERIFY(diagram->drawn());
    QVERIFY(which->count() == 8);
    QVERIFY(dialog.findChild<QTextBrowser*>(QStringLiteral("floorWorking"))->toPlainText().contains(QStringLiteral("Σ(ΔQa × 奥行)")));
    // Applied again with nothing changed: no new step. Undone: not evaluated again.
    QVERIFY(dialog.applyInputs());
    QCOMPARE(m.history().revision(), revision + 1);
    if (const auto shot = qEnvironmentVariable("SBR_FLOOR1_SHOT"); !shot.isEmpty())
      for (int t = 0; t < tabs->count(); ++t) {
        tabs->setCurrentIndex(t);
        if (t == 1) which->setCurrentIndex(which->count() - 2);
        QTest::qWait(100);
        QVERIFY(dialog.grab().save(shot + QString::number(t) + QStringLiteral(".png")));
      }
    dialog.hide();
    m.undo();
    QCOMPARE(call(api, "floor_diaphragm").at("status").get<std::string>(), std::string("not_evaluated"));
  }
};

QTEST_MAIN(Floor1Gui)
#include "test_floor1_gui.moc"
