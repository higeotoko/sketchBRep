// Lane septic (docs/lanes/septic.md): the site's drainage dialog has 「汚水の処理」 (公共下水道 / 浄化槽) and a 浄化槽 page;
// a tank added there is kept with its figures (one undo step), the choice becomes 浄化槽, and the review's rows follow it.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTimer>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/SepticTank.h"
using namespace sbr;
using json = nlohmann::json;
class SepticGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void aTankInTheSiteDrainageDialog() {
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
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    ok("place_fixture", {{"product", "amage-tank"}, {"position", {600, 500, 0}}});
    const auto undoBefore = m.history().undoCount();
    bool filled = false;
    QString disposalBefore;
    QTimer::singleShot(300, &w, [&] {
      auto* dialog = w.findChild<QDialog*>(QStringLiteral("siteDrainageDialog"));
      if (!dialog) return;
      auto* disposal = dialog->findChild<QComboBox*>(QStringLiteral("siteDrainageDisposal"));
      auto* tanks = dialog->findChild<QTableWidget*>(QStringLiteral("siteDrainageSeptic"));
      auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("siteDrainageSource"));
      if (!disposal || !tanks || !source) {
        dialog->reject();
        return;
      }
      disposalBefore = disposal->currentText();
      QPushButton* add = nullptr;  // the 浄化槽 page's 「行を足す」
      for (QPushButton* b : tanks->parentWidget()->findChildren<QPushButton*>())
        if (b->text() == QStringLiteral("行を足す")) add = b;
      if (!add) {
        dialog->reject();
        return;
      }
      add->click();
      if (tanks->rowCount() != 1) {
        dialog->reject();
        return;
      }
      const auto set = [&](int column, const QString& text) { tanks->setItem(0, column, new QTableWidgetItem(text)); };
      set(0, QStringLiteral("9500"));
      set(1, QStringLiteral("2000"));
      set(5, QStringLiteral("5"));
      set(6, QStringLiteral("JIS A 3302 住宅"));
      set(9, QStringLiteral("90"));
      set(10, QStringLiteral("20"));
      set(11, QStringLiteral("500"));
      auto* zone = qobject_cast<QComboBox*>(tanks->cellWidget(0, 12));
      if (zone) zone->setCurrentIndex(zone->findData(QStringLiteral("other")));
      set(14, QStringLiteral("前面道路の側溝"));
      source->setText(QStringLiteral("確認用"));
      filled = zone != nullptr;
      dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
      if (dialog->isVisible()) dialog->reject();
    });
    auto* action = w.findChild<QAction*>(QStringLiteral("siteDrainageAction"));
    QVERIFY(action);
    action->trigger();
    QVERIFY(filled);
    QCOMPARE(disposalBefore, QStringLiteral("未選択"));
    QCOMPARE(m.history().undoCount(), undoBefore + 1);
    QCOMPARE(QString::fromStdString(doc::sewageDisposalOf(m.document())), QStringLiteral("septic"));
    const auto site = doc::siteDrainageOf(m.document());
    QCOMPARE(int(site.septicTanks.size()), 1);
    QVERIFY(site.septicTanks[0].people && *site.septicTanks[0].people == 5);
    QCOMPARE(QString::fromStdString(site.septicTanks[0].zone), QStringLiteral("other"));
    QString performance;
    for (const auto& r : doc::mepReview(m.document()))
      if (r.item == "浄化槽の汚物処理性能") performance = QString::fromStdString(r.state);
    QCOMPARE(performance, QStringLiteral("令の値内"));
    // Opened again: the choice shows 浄化槽 and the tank's row is there.
    bool shown = false;
    QTimer::singleShot(300, &w, [&] {
      auto* dialog = w.findChild<QDialog*>(QStringLiteral("siteDrainageDialog"));
      if (!dialog) return;
      auto* disposal = dialog->findChild<QComboBox*>(QStringLiteral("siteDrainageDisposal"));
      auto* tanks = dialog->findChild<QTableWidget*>(QStringLiteral("siteDrainageSeptic"));
      shown = disposal && tanks && disposal->currentData().toString() == QStringLiteral("septic") && tanks->rowCount() == 1 &&
              tanks->item(0, 14) && tanks->item(0, 14)->text() == QStringLiteral("前面道路の側溝");
      dialog->reject();
    });
    action->trigger();
    QVERIFY(shown);
    QVERIFY(m.undo());
    QCOMPARE(QString::fromStdString(doc::sewageDisposalOf(m.document())), QString());
  }
};
QTEST_MAIN(SepticGui)
#include "test_septic_gui.moc"
