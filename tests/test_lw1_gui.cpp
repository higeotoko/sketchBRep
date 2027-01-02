// Lane lw1 (docs/lanes/lw1.md) on the screen: the wall quantity window with no weight or floor area given works Lw out
// from the model's loads and says so per storey (the Σwi parts, Ai, Lw); the ways that are not the law are three boxes
// to tick, off at first, each said as 法ではない（安全側の選び方）; ticked and saved, they are in the model's inputs.
#include <QtTest/QtTest>
#include <QCheckBox>
#include <QLabel>
#include <QTableWidget>
#include <QTextBrowser>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "StructureDiagnosticsPanel.h"
#include "WallQuantityDialog.h"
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
double level(const doc::Modeler& m, const json& frame, const char* key) {
  const std::string id = frame.at("levels").at(key);
  for (const auto& l : m.levels())
    if (l.id == id) return l.elevation;
  return 0;
}
// tests/test_lw1.cpp's house: 8 x 6 bays, two storeys, a gable roof, outer walls on both, every part's load given.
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
  const auto floor = [](std::string id, std::string name) {
    return json{{"id", id}, {"name", name}, {"wind_x_m2", 30}, {"wind_y_m2", 30}, {"walls_complete", true}};
  };
  call(api, "set_wall_calculation", {{"inputs", {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                                 {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                                 {"floors", {floor("1", "1FL"), floor("2", "2FL")}}, {"walls", json::array()}}}});
}
}  // namespace

class Lw1Gui : public QObject {
  Q_OBJECT
 private slots:
  void lwFromTheModelOnTheWallQuantityWindow() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    house(m, api);
    app::WallQuantityDialog dialog(&w);
    dialog.reload();
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.refreshNow();
    json report = json::parse(dialog.reportJson());
    QCOMPARE(report["rows"][2]["lw_route"].get<std::string>(), std::string("model"));
    auto* basis = dialog.findChild<QTextBrowser*>(QStringLiteral("wallLwBasis"));
    QVERIFY(basis);
    const QString text = basis->toPlainText();
    QVERIFY2(text.contains(QStringLiteral("モデルの荷重から計算しました")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("Σwi =")) && text.contains(QStringLiteral("Ai = ")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("階への分け方")), qPrintable(text));
    // The floors' table: the weight and the area are empty (the model's are used).
    auto* floors = dialog.findChild<QTableWidget*>(QStringLiteral("wallFloors"));
    QVERIFY(floors);
    QVERIFY(!floors->item(0, 3) || floors->item(0, 3)->text().isEmpty());
    // The ways that are not the law: off at first, said as such.
    auto* round = dialog.findChild<QCheckBox*>(QStringLiteral("wallLwRoundUp"));
    auto* area = dialog.findChild<QCheckBox*>(QStringLiteral("wallLwPerformanceArea"));
    auto* snow = dialog.findChild<QCheckBox*>(QStringLiteral("wallLwSnow"));
    QVERIFY(round && area && snow);
    QVERIFY(!round->isChecked() && !area->isChecked() && !snow->isChecked());
    for (auto* box : {round, area, snow}) QVERIFY(box->toolTip().contains(QStringLiteral("法ではない（安全側の選び方）")));
    const double plain = report["rows"][2]["earthquake_cm_m2"].get<double>();
    round->setChecked(true);
    dialog.refreshNow();
    report = json::parse(dialog.reportJson());
    QCOMPARE(report["rows"][2]["earthquake_cm_m2"].get<double>(), std::ceil(plain));
    QVERIFY(basis->toPlainText().contains(QStringLiteral("切り上げ")));
    // Snow ticked with no value: not evaluated, and the window says what is missing.
    snow->setChecked(true);
    dialog.refreshNow();
    QVERIFY2(basis->toPlainText().contains(QStringLiteral("積雪荷重")), qPrintable(basis->toPlainText()));
    snow->setChecked(false);
    dialog.refreshNow();
    if (const auto shot = qEnvironmentVariable("SBR_LW1_SHOT"); !shot.isEmpty()) QVERIFY(dialog.grab().save(shot));
    // Saved: the option is in the model's inputs, one undo step.
    const auto revision = m.history().revision();
    QVERIFY(dialog.applyInputs());
    QCOMPARE(m.history().revision(), revision + 1);
    const json saved = json::parse(m.document().settings().wallCalculation);
    QCOMPARE(saved["lw_options"]["round_up"].get<bool>(), true);
    QVERIFY(!saved["floors"][0].contains("weight_kn"));
    dialog.hide();
  }

  // Lane gable1 (docs/lanes/gable1.md): single braces all leaning one way: the calculation's own words in the wall quantity window's row and
  // on the diagnosis panel, and nothing turned by itself.
  void bracesThatAllLeanOneWayAreToldInTheSameWords() {
    app::MainWindow w;
    w.show();
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto brace = [](int i, int j, int u, int v) { return json{{"storey", 1}, {"from", {i, j}}, {"to", {u, v}}}; };
    call(api, "generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"braces", json::array({brace(0, 0, 1, 0), brace(5, 4, 6, 4)})}}},
                                 {"preview", false}, {"expected_revision", m.history().revision()}});
    const auto wall = [](const char* id, json a, json b) {
      return json{{"id", id}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", a}, {"end", b}, {"height_mm", 2700}, {"verified", true}};
    };
    const json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 6}, {"wind_y_m2", 6}, {"walls_complete", true}};
    call(api, "set_wall_calculation", {{"inputs", {{"height_m", 4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮の値"},
                                                   {"floors", json::array({floor})}, {"walls", json::array({wall("a", {0, 0}, {M, 0}), wall("b", {5 * M, 4 * M}, {6 * M, 4 * M})})}}}});
    const json told = call(api, "check_wall_quantity", json::object()).at("brace_notices");
    QCOMPARE(told.size(), std::size_t(1));
    const QString text = QString::fromStdString(told[0].at("text").get<std::string>());
    const auto revision = m.history().revision();

    app::WallQuantityDialog dialog(&w);
    dialog.reload();
    dialog.refreshNow();
    bool found = false;
    for (const auto* table : dialog.findChildren<QTableWidget*>())
      for (int r = 0; r < table->rowCount(); ++r)
        for (int c = 0; c < table->columnCount(); ++c) found = found || (table->item(r, c) && table->item(r, c)->text().contains(text));
    QVERIFY2(found, qPrintable(text));

    app::StructureDiagnosticsPanel panel(&w);
    panel.show();
    panel.refresh();
    auto* notice = panel.findChild<QLabel*>(QStringLiteral("structureWallNotice"));
    QVERIFY(notice);
    QTRY_VERIFY2(notice->text().contains(text), qPrintable(notice->text()));
    QCOMPARE(m.history().revision(), revision);
    panel.hide();
  }
};

QTEST_MAIN(Lw1Gui)
#include "test_lw1_gui.moc"
