// Lane facepanel (M-7, docs/lanes/facepanel.md): 耐力壁を入れる with a 面材 where the person looks. A wall selected,
// a 面材 row chosen in 「耐力壁を入れる」: the material and the nail of 告示1100号 別表第二's row can be chosen; the button
// puts the sheets in the frame with that spec (one undo step) and the wall is counted. A brace row has no 面材 to choose.
#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/BearingWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
json call(api::CommandApi& api, const std::string& command, json args) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
double level(const doc::Modeler& m, const std::string& suffix) {
  for (const auto& l : m.document().settings().levels)
    if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) return l.elevation;
  return 0;
}
}  // namespace

class FacePanelGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aPanelWallWithItsMaterialAndNail() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":2,"braces":[{"storey":1,"from":[0,0],"to":[1,0]},{"storey":1,"from":[0,0],"to":[0,1]}]}})"));
    const double fl1 = level(m, "1FL"), fl2 = level(m, "2FL");
    const json outer = call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                                 {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    const std::string west = outer.at("ids")[0];
    const json floor = {{"id", "1"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                        {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    json floor2 = floor;
    floor2["id"] = "2";
    call(api, "set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                                   {"input_basis", "GUI テストの仮想入力"}, {"floors", {floor, floor2}}, {"walls", json::array()}}}});

    w.setSelection({west});
    QApplication::processEvents();
    auto* interval = w.findChild<QComboBox*>(QStringLiteral("bearingWallInterval"));
    auto* kind = w.findChild<QComboBox*>(QStringLiteral("bearingWallKind"));
    auto* material = w.findChild<QComboBox*>(QStringLiteral("bearingWallPanelMaterial"));
    auto* nail = w.findChild<QComboBox*>(QStringLiteral("bearingWallPanelNail"));
    auto* verified = w.findChild<QCheckBox*>(QStringLiteral("bearingWallVerified"));
    auto* apply = w.findChild<QPushButton*>(QStringLiteral("bearingWallApply"));
    QVERIFY(interval && kind && material && nail && verified && apply);
    // a brace row: nothing to choose for a 面材
    kind->setCurrentIndex(kind->findData(QStringLiteral("brace_45x90")));
    QVERIFY(!material->isEnabled());
    // (二) 構造用合板 9 mm・CN50/CNZ50 @75/150
    const int row = kind->findData(QStringLiteral("plywood_cn50_75_9"));
    QVERIFY(row >= 0);
    kind->setCurrentIndex(row);
    QVERIFY(material->isEnabled());
    QCOMPARE(material->count(), 2);  // 構造用合板・化粧ばり構造用合板
    QCOMPARE(nail->count(), 2);      // CN50・CNZ50
    QVERIFY(nail->itemText(1).contains(QStringLiteral("CNZ50")));
    nail->setCurrentIndex(1);
    int bay = -1;  // X1/Y2〜X1/Y3 (Y1〜Y2 has a brace)
    for (int k = 0; k < interval->count(); ++k)
      if (interval->itemText(k).contains(QStringLiteral("Y2〜X1/Y3"))) bay = k;
    QVERIFY(bay >= 0);
    interval->setCurrentIndex(bay);
    verified->setChecked(true);
    const auto steps = m.history().undoCount();
    apply->click();
    QTRY_COMPARE(construction::bearingWalls(m).at("count").get<int>(), 1);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const json listed = construction::bearingWalls(m);
    const json& b = listed.at("walls")[0];
    QCOMPARE(b.at("panel").at("nail").get<std::string>(), std::string("CNZ50"));
    QCOMPARE(b.at("panel").at("material").get<std::string>(), std::string("structural_plywood"));
    QCOMPARE(b.at("panel_sheets").size(), std::size_t(1));
    QCOMPARE(b.at("panel_sheets")[0].at("nail").get<std::string>(), std::string("CNZ50"));
    QVERIFY(b.at("wall_quantity").at("counted").get<bool>());
    QVERIFY(m.undo());
    QCOMPARE(construction::bearingWalls(m).at("count").get<int>(), 0);

    // Lane refbuild1: 「両面に張る」 puts the same 面材 on both faces, one undo step; off and closed for a brace row.
    w.setSelection({});
    w.setSelection({west});
    QApplication::processEvents();
    interval = w.findChild<QComboBox*>(QStringLiteral("bearingWallInterval"));
    kind = w.findChild<QComboBox*>(QStringLiteral("bearingWallKind"));
    auto* both = w.findChild<QCheckBox*>(QStringLiteral("bearingWallPanelBoth"));
    verified = w.findChild<QCheckBox*>(QStringLiteral("bearingWallVerified"));
    apply = w.findChild<QPushButton*>(QStringLiteral("bearingWallApply"));
    QVERIFY(interval && kind && both && verified && apply);
    QVERIFY(!both->isChecked());
    kind->setCurrentIndex(kind->findData(QStringLiteral("brace_45x90")));
    QVERIFY(!both->isEnabled());
    kind->setCurrentIndex(kind->findData(QStringLiteral("plywood_n50_150")));
    QVERIFY(both->isEnabled());
    both->setChecked(true);
    interval->setCurrentIndex(bay);
    verified->setChecked(true);
    apply->click();
    QTRY_COMPARE(construction::bearingWalls(m).at("count").get<int>(), 1);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const json twoFaces = construction::bearingWalls(m);
    QVERIFY(twoFaces.at("walls")[0].contains("panel2"));
    QCOMPARE(twoFaces.at("walls")[0].at("panel_sheets").size(), std::size_t(2));
    QVERIFY(twoFaces.at("walls")[0].at("wall_quantity").at("counted").get<bool>());
  }
};

QTEST_MAIN(FacePanelGui)
#include "test_facepanel_gui.moc"
