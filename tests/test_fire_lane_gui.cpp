// docs/lanes/fire.md (A7-1・A8-7): 構造・材料の入力 › 内装材の区分's 防火の性能 and › 防火の仕様 on the screen: one undo
// step each tab, and the permit workflow's rows open them.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
using namespace sbr;
using json = nlohmann::json;
class FireLaneGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void chosenOnTheStructureInputsDialog() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    QVERIFY(m.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"fire_zone", "quasi_fire"}, {"structure", "木造"}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
    const std::string kitchen = ok("create_room", {{"at", {3000, 2500}}, {"name", "台所"}})["id"];
    doc::RoomFinish finish;
    finish.wall = "けい酸カルシウム板";
    finish.ceiling = "けい酸カルシウム板";
    QVERIFY(m.setRoomFinish(kitchen, finish));
    QVERIFY(m.placeDevice("cooking_appliance", gp_Pnt(3000, 2500, 850), std::nullopt, "ガスこんろ"));

    // 1. 内装材の区分: the material's 防火の性能 in the last column. One undo step.
    const auto steps = m.history().undoCount();
    bool seen = false;
    sbr::test::whenWindow(100, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"));
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("interiorMaterialsTable"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!tabs || !table || !buttons || tabs->currentIndex() != 1 || table->rowCount() != 1 || table->columnCount() != 5) {
        dialog->reject();
        return;
      }
      auto* fire = qobject_cast<QComboBox*>(table->cellWidget(0, 4));
      if (!fire) { dialog->reject(); return; }
      fire->setCurrentIndex(fire->findData(QStringLiteral("noncombustible")));
      seen = true;
      buttons->button(QDialogButtonBox::Ok)->click();
      if (dialog->isVisible()) { seen = false; dialog->reject(); }
    });
    w.showStructureInputsDialog(1);
    QVERIFY(seen);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto materials = doc::Modeler::interiorMaterialsOf(m.document());
    QCOMPARE(materials.size(), std::size_t(1));
    QCOMPARE(materials[0].fire, std::string("noncombustible"));
    QCOMPARE(materials[0].cls, std::string());
    QCOMPARE(QString::fromStdString(doc::interiorFireCheck(m.document()).state), QStringLiteral("参考値内"));

    // 2. 防火の仕様: the outer walls', eaves' and roof's construction and the kitchen's method. One undo step.
    seen = false;
    QString refused;
    sbr::test::whenWindow(100, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"));
      auto* wall = dialog->findChild<QComboBox*>(QStringLiteral("fireWallSpec"));
      auto* eave = dialog->findChild<QComboBox*>(QStringLiteral("fireEaveSpec"));
      auto* roof = dialog->findChild<QComboBox*>(QStringLiteral("fireRoofSpec"));
      auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("fireSource"));
      auto* kitchens = dialog->findChild<QTableWidget*>(QStringLiteral("fireKitchensTable"));
      auto* message = dialog->findChild<QLabel*>(QStringLiteral("structureInputsMessage"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!tabs || !wall || !eave || !roof || !source || !kitchens || !message || !buttons || tabs->currentIndex() != 5 ||
          kitchens->rowCount() != 1) {
        dialog->reject();
        return;
      }
      wall->setCurrentIndex(wall->findData(QStringLiteral("w_ho_siding")));
      eave->setCurrentIndex(eave->findData(QStringLiteral("e_shielded")));
      roof->setCurrentIndex(roof->findData(QStringLiteral("r_noncomb")));
      // Without the source: refused, the dialog stays open with the reason.
      buttons->button(QDialogButtonBox::Ok)->click();
      refused = message->text();
      source->setText(QStringLiteral("仕様書"));
      auto* method = qobject_cast<QComboBox*>(kitchens->cellWidget(0, 1));
      if (!method) { dialog->reject(); return; }
      method->setCurrentIndex(method->findData(QStringLiteral("notice225")));
      kitchens->setItem(0, 2, new QTableWidgetItem(QStringLiteral("けい酸カルシウム板")));
      seen = true;
      buttons->button(QDialogButtonBox::Ok)->click();
      if (dialog->isVisible()) { seen = false; dialog->reject(); }
    });
    const auto before = m.history().undoCount();
    w.showStructureInputsDialog(5);
    QVERIFY(seen);
    QVERIFY2(refused.contains(QStringLiteral("資料")), qPrintable(refused));
    QCOMPARE(m.history().undoCount(), before + 1);
    const auto e = doc::fireEnvelopeOf(m.document());
    QCOMPARE(e.wall, std::string("w_ho_siding"));
    QCOMPARE(e.eave, std::string("e_shielded"));
    QCOMPARE(e.roof, std::string("r_noncomb"));
    QCOMPARE(e.kitchens.at(kitchen).method, std::string("notice225"));
    QCOMPARE(e.kitchens.at(kitchen).stoveZone, std::string("けい酸カルシウム板"));
    m.undo();
    QVERIFY(doc::fireEnvelopeOf(m.document()).empty());
    m.redo();

    // 3. The permit workflow: stage 10's 外壁 row opens the 防火の仕様 tab.
    auto* open = w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
    QVERIFY(open);
    open->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(9);
    QTreeWidgetItem* wallRow = nullptr;
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == QStringLiteral("外壁の防火（延焼のおそれのある部分）")) wallRow = checks->topLevelItem(i);
    QVERIFY(wallRow);
    QCOMPARE(wallRow->text(1), QStringLiteral("要確認"));  // the fire lines are not registered
    checks->setCurrentItem(wallRow);
    int openedTab = -1;
    sbr::test::whenWindow(100, &w, [&openedTab] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"))) openedTab = tabs->currentIndex();
      dialog->reject();
    });
    edit->click();
    QTRY_COMPARE(openedTab, 5);
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-fire-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(FireLaneGui)
#include "test_fire_lane_gui.moc"
