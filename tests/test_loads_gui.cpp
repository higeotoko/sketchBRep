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
      seen = tabs && products && tabs->tabText(tabs->currentIndex()) == QStringLiteral("鋼製束") &&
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
      if (!tabs || !table || !message || tabs->tabText(tabs->currentIndex()) != QStringLiteral("荷重")) {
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
};

QTEST_MAIN(LoadsGui)
#include "test_loads_gui.moc"
