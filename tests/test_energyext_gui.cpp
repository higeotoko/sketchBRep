// Lane energyext (docs/lanes/energyext.md): the insulation dialog of a selected floor has 「外気に接するか」 (外気に接する部分 /
// その他の部分); chosen, it is kept on the floor (one undo step) and the 設計内容説明書's floor row follows it. A wall's dialog
// has no such choice.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/SheetNotes.h"
using namespace sbr;
using json = nlohmann::json;
class EnergyExtGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void floorExposureInTheInsulationDialog() {
    app::MainWindow w;
    w.resize(1280, 860);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    QVERIFY(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
    const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
    ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "確認用"}});
    const std::string floor = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    // A wall: no choice of 外気に接するか.
    w.setSelection({walls.at("ids")[0].get<std::string>()});
    bool wallHasNone = false;
    QTimer::singleShot(300, &w, [&] {
      auto* dialog = w.findChild<QDialog*>(QStringLiteral("insulationDialog"));
      if (!dialog) return;
      wallHasNone = dialog->findChild<QComboBox*>(QStringLiteral("insulationExposure")) == nullptr;
      dialog->reject();
    });
    auto* action = w.findChild<QAction*>(QStringLiteral("insulationAction"));
    QVERIFY(action);
    action->trigger();
    QVERIFY(wallHasNone);
    // The floor: 外気に接する部分, with its insulation.
    w.setSelection({floor});
    const auto undoBefore = m.history().undoCount();
    bool chosen = false;
    QTimer::singleShot(300, &w, [&] {
      auto* dialog = w.findChild<QDialog*>(QStringLiteral("insulationDialog"));
      if (!dialog) return;
      auto* exposure = dialog->findChild<QComboBox*>(QStringLiteral("insulationExposure"));
      auto* material = dialog->findChild<QLineEdit*>(QStringLiteral("insulationMaterial"));
      auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("insulationSource"));
      auto* thickness = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("insulationThickness"));
      auto* conductivity = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("insulationConductivity"));
      auto* placement = dialog->findChild<QComboBox*>(QStringLiteral("insulationPlacement"));
      if (!exposure || !material || !source || !thickness || !conductivity || !placement) {
        dialog->reject();
        return;
      }
      chosen = exposure->currentData().toString().isEmpty();  // not given yet
      exposure->setCurrentIndex(exposure->findData(QStringLiteral("outside_air")));
      material->setText(QStringLiteral("押出法ポリスチレンフォーム 3種"));
      thickness->setValue(100);
      conductivity->setValue(0.028);
      placement->setCurrentIndex(placement->findData(QStringLiteral("fill")));
      source->setText(QStringLiteral("確認用"));
      dialog->accept();
    });
    action->trigger();
    QVERIFY(chosen);
    QCOMPARE(m.history().undoCount(), undoBefore + 1);
    const doc::Object* o = m.document().find(floor);
    QVERIFY(o && o->attributes.count("insulation_exposure") && o->attributes.at("insulation_exposure") == "outside_air");
    // The 設計内容説明書's row: R = 0.1 / 0.028 = 3.57 ≧ 3.3 (6 地域、充填): 適.
    QString verdict;
    for (const auto& r : doc::energyDesignStatement(m.document()).rows)
      if (r.size() > 4 && r[1] == "床（外気に接する部分）") verdict = QString::fromStdString(r[4]);
    QCOMPARE(verdict, QStringLiteral("適"));
  }
};
QTEST_MAIN(EnergyExtGui)
#include "test_energyext_gui.moc"
