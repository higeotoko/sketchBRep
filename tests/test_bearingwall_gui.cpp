// Lane bearingwall (M-5, docs/lanes/bearingwall.md): 耐力壁を入れる where the person looks. A wall selected shows
// 「耐力壁を入れる」 in the properties with the intervals between the columns on it and the kinds of the wall table; the
// button puts the same things in as the AI's add_bearing_wall (one undo step). An interval with an opening is refused:
// the reason and how to put it right are told, nothing changed. Two columns selected offer the interval between them.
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

class BearingWallGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aWallSelectedTakesABearingWallFromTheProperties() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":2,"braces":[{"storey":1,"from":[0,0],"to":[1,0]},{"storey":1,"from":[0,0],"to":[0,1]}]}})"));
    const double fl1 = level(m, "1FL"), fl2 = level(m, "2FL");
    const json outer = call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                                 {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    const std::string south = outer.at("ids")[3];
    call(api, "place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3.5 * M, 0, fl1 + 1350}},
                                 {"width", 600}, {"height", 1100}, {"sill", 800}});
    const std::string interior = call(api, "create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                                                           {"height", fl2 - fl1}, {"base", fl1}}).at("ids")[0];
    const json floor = {{"id", "1"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                        {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    json floor2 = floor;
    floor2["id"] = "2";
    call(api, "set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                                   {"input_basis", "GUI テストの仮想入力"}, {"floors", {floor, floor2}}, {"walls", json::array()}}}});

    // The interior wall: four intervals, the kinds of the table.
    w.setSelection({interior});
    QApplication::processEvents();
    auto* interval = w.findChild<QComboBox*>(QStringLiteral("bearingWallInterval"));
    auto* kind = w.findChild<QComboBox*>(QStringLiteral("bearingWallKind"));
    auto* verified = w.findChild<QCheckBox*>(QStringLiteral("bearingWallVerified"));
    auto* apply = w.findChild<QPushButton*>(QStringLiteral("bearingWallApply"));
    if (!interval) qWarning("choices %s", construction::bearingWallChoices(m, {interior}).dump().substr(0, 600).c_str());
    QVERIFY(interval && kind && verified && apply);
    QCOMPARE(interval->count(), 4);
    QVERIFY(kind->findData(QStringLiteral("brace_cross_45x90")) >= 0);
    QVERIFY(kind->findData(QStringLiteral("plywood_n50_150")) >= 0);
    interval->setCurrentIndex(1);  // X4/Y2〜X4/Y3
    kind->setCurrentIndex(kind->findData(QStringLiteral("brace_cross_45x90")));
    verified->setChecked(true);
    const auto steps = m.history().undoCount();
    apply->click();
    QTRY_COMPARE(construction::bearingWalls(m).at("count").get<int>(), 1);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const json listed = construction::bearingWalls(m);
    QCOMPARE(listed.at("walls")[0].at("from").get<std::string>(), std::string("X4/Y2"));
    QCOMPARE(listed.at("walls")[0].at("pattern").get<std::string>(), std::string("cross"));
    QCOMPARE(listed.at("walls")[0].at("frame_braces").size(), std::size_t(2));
    QVERIFY(listed.at("walls")[0].at("wall_quantity").at("counted").get<bool>());
    QVERIFY(m.undo());
    QCOMPARE(construction::bearingWalls(m).at("count").get<int>(), 0);

    // The south wall's bay with the window: refused, told why and how, nothing changed.
    w.setSelection({south});
    QApplication::processEvents();
    interval = w.findChild<QComboBox*>(QStringLiteral("bearingWallInterval"));
    apply = w.findChild<QPushButton*>(QStringLiteral("bearingWallApply"));
    QVERIFY(interval && apply);
    int blocked = -1;
    for (int k = 0; k < interval->count(); ++k)
      if (interval->itemText(k).contains(QStringLiteral("開口"))) blocked = k;
    QVERIFY(blocked >= 0);
    interval->setCurrentIndex(blocked);
    const auto before = m.history().undoCount();
    apply->click();
    QTRY_VERIFY(w.lastError().contains(QStringLiteral("直し方")));
    QCOMPARE(m.history().undoCount(), before);
    QCOMPARE(construction::bearingWalls(m).at("count").get<int>(), 0);

    // Two columns of the frame selected: the interval between them. Lane posts (D-15): the default through columns are the
    // corners only, so X6Y1 is a 管柱 pair now: the first storey's column there (a 管柱 or a through column) is taken.
    std::vector<doc::ObjectId> ends;
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || (o.attributes.at("kind") != "through_column" && o.attributes.at("kind") != "column")) continue;
      double a, b, c, d, e, f;
      m.document().worldBounds(o).Get(a, b, c, d, e, f);
      if (c > fl1 + 100 || f < fl1 + 100) continue;  // not standing through the first storey
      if (std::abs((b + e) / 2) < 10 && (std::abs((a + d) / 2 - 5 * M) < 10 || std::abs((a + d) / 2 - 6 * M) < 10))  // the corner's stands 7.5 off its lines, its faces with the others'
        ends.push_back(o.id);
    }
    QCOMPARE(ends.size(), std::size_t(2));
    w.setSelection(ends);
    QApplication::processEvents();
    interval = w.findChild<QComboBox*>(QStringLiteral("bearingWallInterval"));
    QVERIFY(interval);
    QCOMPARE(interval->count(), 1);
    QVERIFY(interval->itemText(0).contains(QStringLiteral("X6/Y1")));
  }
};

QTEST_MAIN(BearingWallGui)
#include "test_bearingwall_gui.moc"
