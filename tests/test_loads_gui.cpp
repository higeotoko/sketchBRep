// Lane loads (docs/lanes/loads.md): stage 8's row 「鋼製束の耐力」 leads to where the missing thing is given (the
// product's long-term allowable load on the 鋼製束 tab, the floor's loads on the 荷重 tab); the 荷重 tab takes a row of
// 令第84条's table or a value of the person's own with its source, and says what is missing instead of taking it.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>
#include <cmath>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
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

class LoadsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void steelPostRowLeadsToItsInputsAndTheLoadsTabTakesARowOrAValue() {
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
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":8,"y_bays":6,"storeys":1}})"));
    const json product = {{"name", "鋼製束 A"}, {"adjust_min_mm", 200}, {"adjust_max_mm", 700}, {"source", "GUI テストの仮の資料"}};
    ok("set_floor_post_products", {{"products", json::array({product})}, {"use", "鋼製束 A"}});

    auto* open = w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
    QVERIFY(open);
    open->trigger();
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
        if (checks->topLevelItem(i)->text(0) == QStringLiteral("鋼製束の耐力")) return checks->topLevelItem(i);
      return nullptr;
    };

    // 1. No long-term allowable load in the product's source: not evaluated, and the row's button opens the 鋼製束 tab.
    QTreeWidgetItem* item = row();
    QVERIFY(item);
    QCOMPARE(item->text(1), QStringLiteral("未評価"));
    checks->setCurrentItem(item);
    QVERIFY2(edit->isEnabled() && edit->text().contains(QStringLiteral("製品の耐力を入れる")), qPrintable(edit->text()));
    bool seen = false;
    whenDialog(QStringLiteral("structureInputsDialog"), [&](QDialog* dialog) {
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"));
      auto* products = dialog->findChild<QTableWidget*>(QStringLiteral("floorPostProductsTable"));
      seen = tabs && products && tabs->tabText(tabs->currentIndex()).startsWith(QStringLiteral("鋼製束")) &&
             products->horizontalHeaderItem(3)->text().contains(QStringLiteral("長期許容圧縮耐力")) &&
             products->horizontalHeaderItem(3)->toolTip().contains(QStringLiteral("最大圧縮荷重"));
      if (seen) products->item(0, 3)->setText(QStringLiteral("50"));
      dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    edit->click();
    QVERIFY(seen);
    QCOMPARE(doc::Modeler::floorPostProductsOf(m.document()).products.front().loadKn, 50.0);

    // 2. With the value: within; the button now opens the 荷重 tab. The floor chosen 板張 there.
    item = row();
    QVERIFY(item);
    QCOMPARE(item->text(1), QStringLiteral("参考値内"));
    checks->setCurrentItem(item);
    QVERIFY2(details->text().contains(QStringLiteral("畳敷")), qPrintable(details->text()));
    QVERIFY2(edit->text().contains(QStringLiteral("床の荷重を入れる")), qPrintable(edit->text()));
    seen = false;
    QString said;
    whenDialog(QStringLiteral("structureInputsDialog"), [&](QDialog* dialog) {
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"));
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("loadInputsTable"));
      auto* message = dialog->findChild<QLabel*>(QStringLiteral("structureInputsMessage"));
      auto* okButton = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      if (!tabs || !table || !message || !tabs->tabText(tabs->currentIndex()).startsWith(QStringLiteral("荷重"))) {
        dialog->reject();
        return;
      }
      int floor = -1, ceiling = -1;
      for (int r = 0; r < table->rowCount(); ++r) {
        const QString key = table->item(r, 0)->data(Qt::UserRole).toString();
        if (key == QStringLiteral("floor")) floor = r;
        if (key == QStringLiteral("ceiling")) ceiling = r;
      }
      if (floor < 0 || ceiling < 0) {
        dialog->reject();
        return;
      }
      auto* floorChoice = qobject_cast<QComboBox*>(table->cellWidget(floor, 1));
      auto* ceilingChoice = qobject_cast<QComboBox*>(table->cellWidget(ceiling, 1));
      seen = floorChoice->currentData().toString().isEmpty() && floorChoice->findData(QStringLiteral("floor_board")) > 0 &&
             ceilingChoice->findData(QStringLiteral("ceiling_board")) > 0 && floorChoice->findData(QStringLiteral("ceiling_board")) < 0;
      floorChoice->setCurrentIndex(floorChoice->findData(QStringLiteral("floor_board")));
      // A value of one's own without the value and its source: said, and the dialog stays.
      ceilingChoice->setCurrentIndex(ceilingChoice->findData(QStringLiteral("custom")));
      okButton->click();
      said = message->text();
      if (!dialog->isVisible()) return;
      table->item(ceiling, 2)->setText(QStringLiteral("120"));
      okButton->click();
      said += QStringLiteral(" / ") + message->text();
      if (!dialog->isVisible()) return;
      table->item(ceiling, 3)->setText(QStringLiteral("GUI テストの仮の値"));
      okButton->click();
    });
    edit->click();
    QVERIFY(seen);
    QVERIFY2(said.contains(QStringLiteral("値（N/㎡）と出典")) && said.contains(QStringLiteral("出典")), qPrintable(said));
    const json inputs = json::parse(m.document().settings().loadInputs);
    QCOMPARE(inputs.at("parts").at("floor").at("row").get<std::string>(), std::string("floor_board"));
    QCOMPARE(inputs.at("parts").at("ceiling").at("n_m2").get<double>(), 120.0);
    item = row();
    QVERIFY(item);
    checks->setCurrentItem(item);
    QVERIFY2(details->text().contains(QStringLiteral("板張")) && !details->text().contains(QStringLiteral("畳敷 340 N/㎡）で見ました")),
             qPrintable(details->text()));
    // One undo step takes the tab's inputs back.
    QVERIFY(m.undo());
    QCOMPARE(m.document().settings().loadInputs, std::string("{}"));
  }

  // Lane loadsets1: a beam without its loads leads, by one press, to the 荷重 tab at the part that lacks one; the candidates go into
  // the table by one button, with their source and what they do to the beams; nothing is kept before OK; a value written over one is
  // the person's own again.
  void aBeamWithoutLoadsLeadsToTheCandidates() {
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
      s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
      if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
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
    ok("set_roof_type", {{"ids", json::array({roof.at("id")})}, {"type", "slate"}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
    // The beam's timber is given, so that only the roof's load is lacking.
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/beimatsu/E110"}, {"e", 11000}, {"e_source", "GUI テストの仮の値"}}}}}});

    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(0);
    phases->setCurrentRow(7);
    QTreeWidgetItem* item = nullptr;
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == QStringLiteral("上の階の柱を受ける梁（参考）")) item = checks->topLevelItem(i);
    QVERIFY(item);
    checks->setCurrentItem(item);
    QVERIFY2(edit->text().contains(QStringLiteral("荷重を入れる")), qPrintable(edit->text()));

    QString at, about, chosen, effect;
    bool kept = false;
    const auto roofRow = [](QTableWidget* t) {
      for (int r = 0; r < t->rowCount(); ++r)
        if (t->item(r, 0)->data(Qt::UserRole).toString() == QStringLiteral("roof:slate")) return r;
      return -1;
    };
    whenDialog(QStringLiteral("structureInputsDialog"), [&](QDialog* dialog) {
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("loadInputsTable"));
      auto* fill = dialog->findChild<QPushButton*>(QStringLiteral("loadCandidatesButton"));
      auto* source = dialog->findChild<QLabel*>(QStringLiteral("loadSource"));
      auto* does = dialog->findChild<QLabel*>(QStringLiteral("loadEffect"));
      if (!table || !fill || !source || !does || roofRow(table) < 0) return dialog->reject();
      at = table->item(table->currentRow(), 0)->data(Qt::UserRole).toString();
      about = source->text();
      auto* combo = qobject_cast<QComboBox*>(table->cellWidget(roofRow(table), 1));
      const bool open = combo->currentData().toString().isEmpty();
      fill->click();
      chosen = combo->currentData().toString();
      kept = !open || m.document().settings().loadInputs.find("src_") != std::string::npos;  // before OK
      for (int i = 0; i < 100 && !does->text().contains(QStringLiteral("未評価 1 → 0")); ++i) QTest::qWait(50);
      effect = does->text();
      table->setCurrentCell(roofRow(table), 0);  // (the button goes on to the first row with no candidate)
      about += QStringLiteral(" / ") + source->text();
      dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    edit->click();
    QCOMPARE(at, QStringLiteral("roof:slate"));
    QCOMPARE(chosen, QStringLiteral("src_roof_slate"));
    QVERIFY(!kept);
    QVERIFY2(about.contains(QStringLiteral("候補：スレート屋根")) && about.contains(QStringLiteral("出典：大阪府内建築行政連絡協議会")) &&
                 about.contains(QStringLiteral("含まない物：")) && about.contains(QStringLiteral("https://")),
             qPrintable(about));
    QVERIFY2(effect.contains(QStringLiteral("上の階の柱を受ける梁 1 本：未評価 1 → 0")), qPrintable(effect));
    QCOMPARE(json::parse(m.document().settings().loadInputs).at("parts").at("roof:slate").at("row").get<std::string>(), std::string("src_roof_slate"));

    // Written over by hand: one's own value, which needs its own source.
    QString said;
    whenDialog(QStringLiteral("structureInputsDialog"), [&](QDialog* dialog) {
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("loadInputsTable"));
      auto* okButton = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      const int r = roofRow(table);
      table->item(r, 2)->setText(QStringLiteral("400"));
      chosen = qobject_cast<QComboBox*>(table->cellWidget(r, 1))->currentData().toString();
      okButton->click();
      said = dialog->findChild<QLabel*>(QStringLiteral("structureInputsMessage"))->text();
      if (!dialog->isVisible()) return;
      table->item(r, 3)->setText(QStringLiteral("GUI テストの仮の値"));
      okButton->click();
    });
    w.findChild<QAction*>(QStringLiteral("structureInputsAction"))->trigger();
    QCOMPARE(chosen, QStringLiteral("custom"));
    QVERIFY2(said.contains(QStringLiteral("出典")), qPrintable(said));
    const json part = json::parse(m.document().settings().loadInputs).at("parts").at("roof:slate");
    QVERIFY(!part.contains("row"));
    QCOMPARE(part.at("n_m2").get<double>(), 400.0);
  }
};

QTEST_MAIN(LoadsGui)
#include "test_loads_gui.moc"
