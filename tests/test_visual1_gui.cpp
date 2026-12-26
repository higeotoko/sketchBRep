// Lane visual1 (docs/lanes/visual1.md), on the screen: 表示 › 重ねて見せる. The menu opens the panel; each kind shows its
// legend, thresholds and 「余裕の目安」, colours the model on its own layer; a row lights its objects; the bound of 「少ない」
// recolours without changing the model; an edit clears the colours until 更新; closing clears them.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "OverlayPanel.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"

using namespace sbr;
using json = nlohmann::json;

class Visual1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void overlayPanelColoursAndLights() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto run = [&](const std::string& command, json args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      QVERIFY2(r.value("ok", false), r.dump().substr(0, 400).c_str());
    };
    run("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 2}, {"roof_framing", "noboribari"}}}, {"preview", false},
                           {"expected_revision", m.history().revision()}});
    const auto floor = [](std::string id, double weight) {
      return json{{"id", id}, {"name", id + "階"}, {"area_m2", 13.25}, {"weight_kn", weight}, {"wind_x_m2", 10},
                  {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
    };
    run("set_wall_calculation",
        {{"inputs", {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "テストの仮想入力"},
                     {"floors", {floor("1", 60), floor("2", 30)}},
                     {"walls", {{{"id", "a"}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}},
                                 {"end", {1820, 0}}, {"height_mm", 2700}, {"verified", true}}}}}}});
    const auto revision = m.history().revision();

    auto* action = w.findChild<QAction*>(QStringLiteral("overlayAction"));
    QVERIFY(action);
    QVERIFY(w.findChild<QWidget*>(QStringLiteral("architectureOverlay")));  // on the 建築 bar too
    action->trigger();
    auto* panel = w.findChild<app::OverlayPanel*>(QStringLiteral("overlayPanel"));
    QVERIFY(panel);
    QTRY_VERIFY(panel->isVisible());
    auto* kind = panel->findChild<QComboBox*>(QStringLiteral("overlayKind"));
    auto* table = panel->findChild<QTableWidget*>(QStringLiteral("overlayTable"));
    auto* guide = panel->findChild<QLabel*>(QStringLiteral("overlayGuide"));
    auto* thresholds = panel->findChild<QLabel*>(QStringLiteral("overlayThresholds"));
    QVERIFY(kind && table && guide && thresholds);
    QCOMPARE(kind->count(), 6);
    for (const char* k : {"walls", "columns", "permit"}) {  // rooms, height, fire: the frame has none of their inputs (core tests)
      panel->setKind(k);
      QApplication::processEvents();
      QVERIFY2(table->rowCount() > 0, k);
      QVERIFY(guide->text().contains(QStringLiteral("基準を満たすという判定ではない")));
      QVERIFY(!thresholds->text().isEmpty());
      QVERIFY2(w.viewport().overlayShapeCount() > 0, k);
      for (int r = 0; r < table->rowCount(); ++r)  // a row without a usage shows 「—」 (it was garbled)
        if (!panel->overlay().items[static_cast<std::size_t>(r)].usage) QCOMPARE(table->item(r, 3)->text(), QStringLiteral("—"));
      const int legendRows = std::string(k) == "permit" ? 3 : 4;
      QCOMPARE(panel->findChildren<QLabel*>(QRegularExpression(QStringLiteral("^overlayLegend_"))).size(), legendRows);
      table->setCurrentCell(0, 2);
      QApplication::processEvents();
      if (!panel->overlay().items[0].targets.empty() || !panel->overlay().items[0].lines.empty() ||
          !panel->overlay().items[0].areas.empty())
        QVERIFY2(w.viewport().checkHighlightCount() > 0, k);
    }
    // The bound of 「少ない」: the colours follow, the model does not change.
    panel->setKind("columns");
    QApplication::processEvents();
    auto* low = panel->findChild<QDoubleSpinBox*>(QStringLiteral("overlayLowFrom"));
    QVERIFY(low);
    low->setValue(0.5);
    QApplication::processEvents();
    QCOMPARE(panel->overlay().lowFrom, 0.5);
    QVERIFY(thresholds->text().contains(QStringLiteral("0.50")));
    QCOMPARE(m.history().revision(), revision);
    // Lane perfoverlay: the bounds recolour what is there, nothing is worked out again (20 s per step on 例題H).
    panel->setKind("walls");
    QApplication::processEvents();
    const long long runs = doc::overlayRuns();
    const int rows = table->rowCount();
    for (double v : {0.85, 0.6, 1.0, 0.9}) {
      low->setValue(v);
      QApplication::processEvents();
    }
    auto* nearMm = panel->findChild<QDoubleSpinBox*>(QStringLiteral("overlayNearMm"));
    QVERIFY(nearMm);
    nearMm->setValue(2000);
    QApplication::processEvents();
    QCOMPARE(doc::overlayRuns(), runs);
    QCOMPARE(table->rowCount(), rows);
    QVERIFY(thresholds->text().contains(QStringLiteral("0.90")));
    // The grades follow the bound as a fresh overlay's would.
    low->setValue(0.5);
    QApplication::processEvents();
    const doc::Overlay fresh = doc::overlayOf(m.document(), "walls", 0.5);
    QCOMPARE(panel->overlay().items.size(), fresh.items.size());
    for (std::size_t k = 0; k < fresh.items.size(); ++k) QCOMPARE(panel->overlay().items[k].grade, fresh.items[k].grade);
    low->setValue(0.9);
    QApplication::processEvents();
    // 余裕あり in a pale green (white could not be told from the white model), in the legend and the table alike.
    auto* ample = panel->findChild<QLabel*>(QStringLiteral("overlayLegend_ample"));
    QVERIFY(ample);
    QVERIFY2(ample->text().contains(QStringLiteral("#96d796")), qPrintable(ample->text()));
    for (int r = 0; r < table->rowCount(); ++r)
      if (panel->overlay().items[static_cast<std::size_t>(r)].grade == "ample")
        QCOMPARE(table->item(r, 0)->background().color(), QColor(150, 215, 150));
    // Opened again over the unchanged model: the colours it has, nothing worked out (11 s on 例題H).
    const long long beforeReopen = doc::overlayRuns();
    panel->close();
    QApplication::processEvents();
    action->trigger();
    QTRY_VERIFY(panel->isVisible());
    QApplication::processEvents();
    QCOMPARE(doc::overlayRuns(), beforeReopen);
    QCOMPARE(table->rowCount(), rows);
    QVERIFY(w.viewport().overlayShapeCount() > 0);
    // モデルから更新 works it out whatever.
    panel->findChild<QPushButton*>(QStringLiteral("overlayRefresh"))->click();
    QApplication::processEvents();
    QCOMPARE(doc::overlayRuns(), beforeReopen + 1);
    panel->setKind("columns");
    QApplication::processEvents();
    // An edit clears the colours until 更新.
    run("create_box", {{"origin", {5000, 5000, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
    QApplication::processEvents();
    QCOMPARE(w.viewport().overlayShapeCount(), std::size_t(0));
    QCOMPARE(table->rowCount(), 0);
    // Opened over a changed model: worked out again, once.
    const long long beforeEdit = doc::overlayRuns();
    action->trigger();
    QApplication::processEvents();
    QCOMPARE(doc::overlayRuns(), beforeEdit + 1);
    QVERIFY(table->rowCount() > 0);
    QVERIFY(w.viewport().overlayShapeCount() > 0);
    // Closed: nothing left on the model.
    panel->close();
    QApplication::processEvents();
    QCOMPARE(w.viewport().overlayShapeCount(), std::size_t(0));
    QCOMPARE(w.viewport().checkHighlightCount(), std::size_t(0));
  }
};

QTEST_MAIN(Visual1Gui)
#include "test_visual1_gui.moc"
