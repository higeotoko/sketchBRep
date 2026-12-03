// Lane beamcheck (docs/lanes/beamcheck.md): stage 8's row 「上の階の柱を受ける梁（参考）」 says what is missing and its
// button opens the 梁の材 tab of the structure inputs; the tab takes a row of 告示第1452号 and a Young's modulus with its
// source (said when the source is missing), and the row then shows the comparison.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
void whenDialog(const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
}  // namespace

class BeamCheckGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theRowLeadsToTheBeamTimberTab() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const auto member = [&](const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
      doc::Modeler::MemberSpec s;
      s.start = a;
      s.end = b;
      s.section.width = width;
      s.section.depth = depth;
      s.role = role;
      s.materialClass = "timber";
      if (std::abs(a.Z() - b.Z()) < 1e-6) {
        s.up = gp::DZ();
        s.anchor.up = 1;
      }
      const auto id = m.createMember(s);
      return id ? *id : std::string();
    };
    const auto sill = member("sill", {0, 0, 540}, {6000, 0, 540}, 120, 120);
    QVERIFY(m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump()));
    member("column", {1000, 0, 540}, {1000, 0, 2700}, 105, 105);
    member("column", {5000, 0, 540}, {5000, 0, 2700}, 105, 105);
    member("rim_beam", {0, 0, 3000}, {6000, 0, 3000}, 120, 300);
    QVERIFY(!member("column", {2000, 0, 3000}, {2000, 0, 5600}, 105, 105).empty());
    const json roof = ok("create_roof", {{"outline", json::array({{0, -1500}, {6000, -1500}, {6000, 1500}, {0, 1500}})}, {"kind", "shed"},
                                         {"height", 5600}, {"pitch", 3}, {"eave", 600}, {"gable_eave", 400}, {"fall", {0, 1}}});
    ok("set_roof_type", {{"ids", json::array({roof.at("id")})}, {"type", "metal_standing_seam"}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});

    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    auto* details = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"));
    QVERIFY(phases && checks && edit && details);
    const auto row = [&]() -> QTreeWidgetItem* {
      phases->setCurrentRow(0);
      phases->setCurrentRow(7);
      for (int i = 0; i < checks->topLevelItemCount(); ++i)
        if (checks->topLevelItem(i)->text(0) == QStringLiteral("上の階の柱を受ける梁（参考）")) return checks->topLevelItem(i);
      return nullptr;
    };
    QTreeWidgetItem* item = row();
    QVERIFY(item);
    QCOMPARE(item->text(1), QStringLiteral("未評価"));
    checks->setCurrentItem(item);
    QVERIFY2(details->text().contains(QStringLiteral("梁の材（樹種・等級）が入っていません")) && details->text().contains(QStringLiteral("構造計算書ではありません")),
             qPrintable(details->text()));
    QVERIFY2(edit->isEnabled() && edit->text().contains(QStringLiteral("梁の材を入れる")), qPrintable(edit->text()));

    bool seen = false;
    QString said;
    whenDialog(QStringLiteral("structureInputsDialog"), [&](QDialog* dialog) {
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"));
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("beamTimberTable"));
      auto* message = dialog->findChild<QLabel*>(QStringLiteral("structureInputsMessage"));
      auto* okButton = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      if (!tabs || !table || !message || tabs->tabText(tabs->currentIndex()) != QStringLiteral("梁の材")) {
        dialog->reject();
        return;
      }
      auto* choice = qobject_cast<QComboBox*>(table->cellWidget(0, 1));
      seen = table->item(0, 0)->data(Qt::UserRole).toString() == QStringLiteral("default") && choice->currentData().toString().isEmpty() &&
             choice->findData(QStringLiteral("machine/beimatsu/E110")) > 0 && choice->findData(QStringLiteral("custom")) > 0;
      choice->setCurrentIndex(choice->findData(QStringLiteral("machine/beimatsu/E110")));
      // A Young's modulus without its source: said, and the dialog stays.
      table->item(0, 5)->setText(QStringLiteral("11000"));
      okButton->click();
      said = message->text();
      if (!dialog->isVisible()) return;
      table->item(0, 6)->setText(QStringLiteral("GUI テストの仮の値"));
      okButton->click();
    });
    edit->click();
    QVERIFY(seen);
    QVERIFY2(said.contains(QStringLiteral("ヤング係数の出典")), qPrintable(said));
    const json timber = json::parse(m.document().settings().beamTimber);
    QCOMPARE(timber.at("roles").at("default").at("row").get<std::string>(), std::string("machine/beimatsu/E110"));
    QCOMPARE(timber.at("roles").at("default").at("e").get<double>(), 11000.0);

    item = row();
    QVERIFY(item);
    QCOMPARE(item->text(1), QStringLiteral("参考値内"));
    checks->setCurrentItem(item);
    QVERIFY2(details->text().contains(QStringLiteral("曲げ")) && details->text().contains(QStringLiteral("せん断")) &&
                 details->text().contains(QStringLiteral("1/250")) && details->text().contains(QStringLiteral("べいまつ E110")),
             qPrintable(details->text()));
    QVERIFY(m.undo());
    QCOMPARE(m.document().settings().beamTimber, std::string("{}"));
  }
};

QTEST_MAIN(BeamCheckGui)
#include "test_beamcheck_gui.moc"
