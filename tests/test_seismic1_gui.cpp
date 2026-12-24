// Lane seismic1 (docs/lanes/seismic1.md) on the screen: ツール › 木造 › 建物の重さと地震力 shows the take-off by part, names what is
// missing with no total, takes the missing values with their sources (one undo step), and then gives the Qi the AI's
// seismic_load gives.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "SeismicLoadDialog.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
json call(api::CommandApi& api, const std::string& command, json args = json::object()) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
double level(const doc::Modeler& m, const json& frame, const char* key) {
  const std::string id = frame.at("levels").at(key);
  for (const auto& l : m.levels())
    if (l.id == id) return l.elevation;
  return 0;
}
// tests/test_seismic1.cpp's two-storey house, the table's loads given.
void house(doc::Modeler& m, api::CommandApi& api) {
  const json first = call(api, "generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}}}, {"preview", false},
                                                  {"expected_revision", m.history().revision()}});
  const double fl1 = level(m, first, "first_fl"), fl2 = level(m, first, "second_fl"), eave = level(m, first, "eave_top");
  const std::string roof = call(api, "create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "gable"},
                                                     {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).value("id", std::string());
  call(api, "set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
  call(api, "create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
  call(api, "create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
  call(api, "generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
  call(api, "set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_board"}}},
                                           {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", "計算テストの仮の値"}}}}}});
  const std::string site = call(api, "create_polygon", {{"points", {{-9000, -9000, 0}, {20000, -9000, 0}, {20000, 20000, 0}, {-9000, 20000, 0}}}}).value("id", std::string());
  call(api, "set_site_boundary", {{"outline", site}, {"source", "確認用"}});
  call(api, "set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
  call(api, "set_site_region", {{"accept", {"seismic_z"}}});
}
}  // namespace

class Seismic1Gui : public QObject {
  Q_OBJECT
 private slots:
  void theWindowNamesWhatIsMissingAndGivesQi() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.findChild<QAction*>(QStringLiteral("seismicLoadAction")));
    auto& m = w.modeler();
    api::CommandApi api{m};
    house(m, api);
    // The menu's row opens the window.
    QString opened;
    QTimer::singleShot(500, [&] {
      if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) opened = d->objectName(), d->reject();
    });
    w.findChild<QAction*>(QStringLiteral("seismicLoadAction"))->trigger();
    QTRY_COMPARE(opened, QStringLiteral("seismicLoadDialog"));
    app::SeismicLoadDialog dialog(&w);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* result = dialog.findChild<QTableWidget*>(QStringLiteral("seismicResult"));
    auto* parts = dialog.findChild<QTableWidget*>(QStringLiteral("seismicParts"));
    auto* others = dialog.findChild<QTableWidget*>(QStringLiteral("seismicOthers"));
    auto* status = dialog.findChild<QLabel*>(QStringLiteral("seismicStatus"));
    auto* tabs = dialog.findChild<QTabWidget*>(QStringLiteral("seismicTabs"));
    QVERIFY(result && parts && others && status && tabs);
    // Before: the parts are there, the roof's frame has no weight, no total.
    QCOMPARE(result->rowCount(), 2);
    QVERIFY(parts->rowCount() > 8);
    QVERIFY(result->item(0, 0)->text().endsWith(QStringLiteral("2FL")));
    QCOMPARE(result->item(0, 6)->text(), QStringLiteral("―"));
    QCOMPARE(result->item(1, 2)->text(), QStringLiteral("―"));
    QVERIFY2(status->text().contains(QStringLiteral("小屋組の横架材")), qPrintable(status->text()));
    QCOMPARE(others->rowCount(), 1);
    // A value with no source is refused in words and nothing changes.
    const auto revision = m.history().revision();
    others->item(0, 3)->setText(QStringLiteral("5000"));
    QVERIFY(!dialog.applyInputs());
    QVERIFY2(status->text().contains(QStringLiteral("出典")), qPrintable(status->text()));
    QCOMPARE(m.history().revision(), revision);
    // What is missing typed in: full-width digits too, one undo step.
    others->item(0, 3)->setText(QStringLiteral("５０００"));
    others->item(0, 5)->setText(QStringLiteral("計算テストの仮の値"));
    auto* soft = dialog.findChild<QComboBox*>(QStringLiteral("seismicSoftGround"));
    soft->setCurrentIndex(soft->findData(QStringLiteral("no")));
    auto* snow = dialog.findChild<QComboBox*>(QStringLiteral("seismicHeavySnow"));
    snow->setCurrentIndex(snow->findData(QStringLiteral("no")));
    dialog.findChild<QLineEdit*>(QStringLiteral("seismicHeavySnowSource"))->setText(QStringLiteral("計算テストの仮の値"));
    dialog.findChild<QLineEdit*>(QStringLiteral("seismicHeight"))->setText(QStringLiteral("7"));
    QVERIFY2(dialog.applyInputs(), qPrintable(status->text()));
    QCOMPARE(m.history().revision(), revision + 1);
    const json r = call(api, "seismic_load");
    QVERIFY2(r.at("status") == "ok", r.at("missing").dump().c_str());
    QCOMPARE(result->item(0, 6)->text(), QString::number(r.at("storeys")[1].at("qi_kn").get<double>(), 'f', 2));
    QCOMPARE(result->item(1, 6)->text(), QString::number(r.at("storeys")[0].at("qi_kn").get<double>(), 'f', 2));
    QCOMPARE(result->item(1, 8)->text(), QStringLiteral("参考値"));
    // Applied again with nothing changed: no new step.
    QVERIFY(dialog.applyInputs());
    QCOMPARE(m.history().revision(), revision + 1);
    if (const auto shot = qEnvironmentVariable("SBR_SEISMIC1_SHOT"); !shot.isEmpty())
      for (int t = 0; t < tabs->count(); ++t) {
        tabs->setCurrentIndex(t);
        QTest::qWait(100);
        QVERIFY(dialog.grab().save(shot + QString::number(t) + QStringLiteral(".png")));
      }
    dialog.hide();
  }
};

QTEST_MAIN(Seismic1Gui)
#include "test_seismic1_gui.moc"
