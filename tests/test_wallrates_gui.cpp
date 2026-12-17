// Lane wallrates (docs/lanes/wallrates.md): the rows of 告示1100号 別表第一・第二 the app lacked, chosen where the person
// looks. An outer wall selected, 「耐力壁を入れる」 offers 構造用せっこうボードA種 (別表第二 (十) 1.7) with its nails and
// screws (GNF40・GNC40・WSN・DTSN); with WSN the sheets go on the wall's inside face (屋外壁等以外に限る). There they
// stand on the floor (床勝ち), which lane facepanel leaves 未評価: the wall is put in, not counted. The window 木造 › 耐力壁を入れる... uses the same rows (BearingWallKindRows).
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

class WallRatesGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aGypsumWallWithAScrew() {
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
    // the new rows are there: 木ずり, 15×90 の筋かい, たすき掛け, (六)〜(十四)
    for (const char* id : {"lath_both_sides", "brace_15x90", "brace_cross_90x90", "hardboard_n50_150", "sheathing_sn40_100", "lath_sheet_n38_150"})
      QVERIFY2(kind->findData(QString::fromLatin1(id)) >= 0, id);
    // 木ずり: nothing to choose for a 面材 (it is not a frame part)
    kind->setCurrentIndex(kind->findData(QStringLiteral("lath_both_sides")));
    QVERIFY(!material->isEnabled());
    const int row = kind->findData(QStringLiteral("gypsum_structural_a_150"));
    QVERIFY(row >= 0);
    kind->setCurrentIndex(row);
    QVERIFY(material->isEnabled());
    QCOMPARE(material->count(), 1);
    QCOMPARE(nail->count(), 4);  // GNF40・GNC40・WSN・DTSN
    int wsn = -1;
    for (int k = 0; k < nail->count(); ++k)
      if (nail->itemText(k).startsWith(QStringLiteral("WSN"))) wsn = k;
    QVERIFY(wsn >= 0);
    nail->setCurrentIndex(wsn);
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
    QCOMPARE(b.at("panel").at("nail").get<std::string>(), std::string("WSN"));
    QCOMPARE(b.at("panel").at("material").get<std::string>(), std::string("structural_gypsum_a"));
    QCOMPARE(b.at("panel").at("side").get<std::string>(), std::string("inside"));
    QVERIFY(b.at("panel_problems").empty());
    // the inside face stands on the floor (床勝ち): the wall is put in but not counted (lane facepanel's rule)
    QVERIFY(!b.at("wall_quantity").at("counted").get<bool>());
    QVERIFY(m.undo());
    QCOMPARE(construction::bearingWalls(m).at("count").get<int>(), 0);
  }
};

QTEST_MAIN(WallRatesGui)
#include "test_wallrates_gui.moc"
