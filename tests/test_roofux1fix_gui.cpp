// Lane roofux1fix (docs/lanes/roofux1fix.md): what is shown is said as it is; a roof changed since its frame was made is told on the screen.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTableWidget>
#include <QTimer>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "AiBridge.h"
#include "MainWindow.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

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
}  // namespace

class RoofUx1FixGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Item 4: more things than are lit: the words say how many are.
  void moreThanCanBeLit() {
    app::MainWindow w;
    shown(w);
    json steps = json::array();
    for (int i = 0; i < 230; ++i)
      steps.push_back({{"command", "create_box"}, {"args", {{"width", 100}, {"depth", 100}, {"height", 100}, {"origin", {(i % 20) * 300, (i / 20) * 300, 0}}}}});
    run(w, "batch", {{"commands", steps}});
    std::vector<doc::ObjectId> ids;
    for (const auto& o : w.modeler().document().objects()) ids.push_back(o.id);
    QCOMPARE(ids.size(), std::size_t(230));
    w.showThings(ids, true);
    QString said = w.statusText();
    QVERIFY2(said.contains(QStringLiteral("200")) && said.contains(QStringLiteral("230")), qPrintable(said));
    QCOMPARE(w.viewport().checkHighlightCount(), std::size_t(2 * 200));  // (each its faces and its lines)
    ids.resize(3);
    w.showThings(ids, true);
    said = w.statusText();
    QVERIFY2(!said.contains(QStringLiteral("200")), qPrintable(said));
  }

  // Item 3: the chip, the row of the roof and of the frame, and made again from it.
  void aRoofChangedSinceTheFrame() {
    app::MainWindow w;
    shown(w);
    auto* chip = w.findChild<QPushButton*>(QStringLiteral("roofFrameStaleChip"));
    QVERIFY(chip && chip->isHidden());
    const json first = run(w, "generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}}}, {"preview", false}, {"expected_revision", w.modeler().history().revision()}});
    double plate = 0;
    for (const auto& l : w.modeler().levels())
      if (l.id == first.at("levels").at("eave_top").get<std::string>()) plate = l.elevation;
    run(w, "create_roof", {{"outline", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}}}, {"kind", "gable"}, {"height", plate}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 455}});
    std::string roof;
    for (const auto& o : w.modeler().document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "roof") roof = o.id;
    const json made = run(w, "generate_frame", {{"replace", first.at("frame")}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", w.modeler().history().revision()}});
    QTest::qWait(1500);
    QVERIFY(chip->isHidden());
    run(w, "change_roof", {{"id", roof}, {"eave", 900}});
    QTRY_VERIFY_WITH_TIMEOUT(chip->isVisible(), 5000);
    QVERIFY(chip->toolTip().contains(QStringLiteral("屋根が変わりました。架構を作り直します")));
    w.setSelection({roof});
    QTRY_VERIFY(w.findChild<QPushButton*>(QStringLiteral("roofFrameStaleRemake")));
    chip->click();
    QTRY_VERIFY_WITH_TIMEOUT(w.hasPendingProposal(), 20000);
    w.applyProposal();
    QTRY_VERIFY_WITH_TIMEOUT(chip->isHidden(), 5000);
  }

  // Items 8, 9: the けらばの腕木 can be given its material; the 鼻隠し and the 野地板 are no structural timber: not offered.
  void theRoofPartsMaterials() {
    app::MainWindow w;
    shown(w);
    run(w, "set_structural_materials", {{"items", {{{"role", "verge_arm"}, {"material", "杉（架空）"}}, {{"role", "roof_nuki"}, {"material", "杉（架空）"}}}}});
    QStringList chosen;
    bool offered = false;
    sbr::test::whenWindow(1500, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      for (auto* table : dialog->findChildren<QTableWidget*>())
        for (int r = 0; r < table->rowCount(); ++r)
          if (auto* box = qobject_cast<QComboBox*>(table->cellWidget(r, 0)); box && (box->findData(QStringLiteral("sill")) >= 0)) {
            chosen << box->currentText();
            offered = box->findText(QStringLiteral("けらばの腕木")) >= 0 && box->findText(QStringLiteral("鼻隠し")) < 0 && box->findText(QStringLiteral("野地板")) < 0;
          }
      dialog->reject();
    });
    w.showStructureInputsDialog(0);
    QVERIFY(offered);
    QVERIFY2(chosen.contains(QStringLiteral("けらばの腕木")) && !chosen.contains(QStringLiteral("ほかの部材すべて")), qPrintable(chosen.join(QLatin1Char(','))));  // a role the list has not stays itself
  }

  // Item 6: the select tool says how what is seen through the glass is picked.
  void theGlassAndWhatIsBehind() {
    app::MainWindow w;
    shown(w);
    const json wall = run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    const std::string id = wall.contains("ids") ? wall.at("ids")[0].get<std::string>() : wall.at("id").get<std::string>();
    run(w, "place_openings", {{"host", id}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 1450}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
    run(w, "set_opening_fittings", {{"host", id}, {"fitting", {{"type", "sliding_double"}}}});
    w.activateTool(app::MainWindow::ToolId::Select);
    QVERIFY(w.statusText().contains(QStringLiteral("Alt")));
    w.viewport().setStandardView(app::Viewport::StandardView::Front);
    QTest::qWait(300);
    w.viewport().fitObjects({id});
    w.viewport().syncNow();
    run(w, "ui_view_click", {{"at", {3 * M - 400, -60, 1450}}});
    QVERIFY(!w.elementSelection().empty());
    QVERIFY2(w.statusText().contains(QStringLiteral("Alt")), qPrintable(w.statusText()));
  }
};
QTEST_MAIN(RoofUx1FixGui)
#include "test_roofux1fix_gui.moc"
