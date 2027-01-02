// Lane wind1 (docs/lanes/wind1.md) on the screen: ツール › 木造 › 風圧力（令87条）…: nothing worked out until the 粗度区分 is
// chosen, then the tables as the AI's wind_load gives them; a height that does not fit is told and the window stays; OK
// keeps the inputs, one undo step.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>
#include <QTextBrowser>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WindLoad.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
json call(api::CommandApi& api, const std::string& command, json args = json::object()) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
}  // namespace

class Wind1Gui : public QObject {
  Q_OBJECT
 private slots:
  void theWindowGivesWhatTheAiGives() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string s =
        call(api, "create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 10000, 0}, {-3000, 10000, 0}}}})["id"];
    call(api, "set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    call(api, "set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
    call(api, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
    const json ring = json::array({{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}, {0, 0}});
    call(api, "create_wall", {{"points", ring}, {"thickness", 150}, {"height", 2900}, {"base", 600}});
    call(api, "create_wall", {{"points", ring}, {"thickness", 150}, {"height", 2700}, {"base", 3500}});
    call(api, "create_roof", {{"outline", json::array({{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}})}, {"kind", "gable"}, {"height", 6200}, {"pitch", 4},
                              {"eave", 600}, {"gable_eave", 450}});
    auto* action = w.findChild<QAction*>(QStringLiteral("windLoadAction"));
    QVERIFY(action);
    QVERIFY(w.findChild<QMenu*>(QStringLiteral("timberToolsMenu"))->actions().contains(action));
    QVERIFY(w.findChild<QMenu*>(QStringLiteral("architectureTimberMenu"))->actions().contains(action));

    bool seen = false, stayed = false, openChosen = false;
    QString before, after, said, notes;
    QStringList shears;
    int emptyForces = 0, partRows = 0, roofRows = 0;
    QTimer::singleShot(0, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("windLoadDialog")) {
        if (dialog) dialog->reject();
        return;
      }
      auto* roughness = dialog->findChild<QComboBox*>(QStringLiteral("windRoughness"));
      auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("windRoughnessSource"));
      auto* height = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("windHeight"));
      auto* eave = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("windEaveHeight"));
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("windStoreyTable"));
      auto* parts = dialog->findChild<QTableWidget*>(QStringLiteral("windPartTable"));
      auto* roof = dialog->findChild<QTableWidget*>(QStringLiteral("windRoofTable"));
      auto* summary = dialog->findChild<QLabel*>(QStringLiteral("windSummary"));
      auto* message = dialog->findChild<QLabel*>(QStringLiteral("windMessage"));
      auto* basis = dialog->findChild<QTextBrowser*>(QStringLiteral("windBasis"));
      auto* okButton = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      seen = roughness && source && height && eave && table && parts && roof && summary && message && basis && roughness->currentIndex() == 0;
      if (!seen) {
        dialog->reject();
        return;
      }
      before = summary->text();
      for (int r = 0; r < table->rowCount(); ++r) emptyForces += table->item(r, 7)->text() == QStringLiteral("—");
      roughness->setCurrentIndex(roughness->findData(QStringLiteral("III")));
      source->setText(QStringLiteral("GUI テストの確認資料"));
      after = summary->text();
      for (int r = 0; r < table->rowCount(); ++r) shears << table->item(r, 7)->text();
      partRows = parts->rowCount();
      roofRows = roof->rowCount();
      notes = basis->toPlainText();
      if (auto* openness = dialog->findChild<QComboBox*>(QStringLiteral("windOpenness"))) {  // lane structfig1: 表五's 0.6 and -0.4
        const QString closed = roof->item(0, 9)->text();
        openness->setCurrentIndex(openness->findData(QStringLiteral("both")));
        openChosen = roof->item(0, 9)->text() != closed && basis->toPlainText().contains(QStringLiteral("風上開放"));
        openness->setCurrentIndex(0);
        openChosen = openChosen && roof->item(0, 9)->text() == closed;
      }
      if (const auto shot = qEnvironmentVariable("SBR_WIND1_SHOT"); !shot.isEmpty()) {
        auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("windTabs"));
        for (int i = 0; i < tabs->count(); ++i) {
          tabs->setCurrentIndex(i);
          QApplication::processEvents();
          dialog->grab().save(shot + QString::number(i) + QStringLiteral(".png"));
        }
      }
      // An eave higher than the building: told, nothing kept, the window stays.
      height->setValue(5);
      eave->setValue(6);
      okButton->click();
      stayed = dialog->isVisible();
      said = message->text();
      height->setValue(0);
      eave->setValue(0);
      okButton->click();
    });
    action->trigger();
    QVERIFY(seen);
    QVERIFY(openChosen);
    QVERIFY2(before.contains(QStringLiteral("地表面粗度区分：未入力")), qPrintable(before));
    QCOMPARE(emptyForces, 4);
    QVERIFY2(after.contains(QStringLiteral("参考値")) && !after.contains(QStringLiteral("足りない入力")), qPrintable(after));
    QVERIFY(stayed);
    QVERIFY2(said.contains(QStringLiteral("軒の高さ")), qPrintable(said));
    QVERIFY(partRows > 8);
    QVERIFY(roofRows >= 12);
    QVERIFY2(notes.contains(QStringLiteral("第1437号")) && notes.contains(QStringLiteral("読みです")), qPrintable(notes));
    // Kept, and what the AI reads is what the window showed.
    const json r = call(api, "wind_load");
    QCOMPARE(r.at("status").get<std::string>(), std::string("ok"));
    QCOMPARE(r.at("inputs").at("roughness").get<std::string>(), std::string("III"));
    QCOMPARE(r.at("inputs").at("source").get<std::string>(), std::string("GUI テストの確認資料"));
    QCOMPARE(static_cast<int>(r.at("rows").size()), 4);
    for (int i = 0; i < 4; ++i)
      QCOMPARE(shears.at(i), QString::number(r.at("rows")[static_cast<std::size_t>(i)].at("shear_kn").get<double>(), 'f', 2));
    QVERIFY(m.undo());
    QVERIFY(doc::windLoadInputsOf(m.document()).roughness.empty());
  }
};

QTEST_MAIN(Wind1Gui)
#include "test_wind1_gui.moc"
