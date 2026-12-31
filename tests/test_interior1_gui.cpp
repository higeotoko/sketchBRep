// docs/lanes/interior1.md on the screen: 特記仕様書の入力: the temporary works typed, a row added, a row refused with the
// place it has (the window stays), the rows still 未入力 listed with their windows; one undo step; and the window is
// offered from 図面一式's 描き方.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/SpecInputs.h"
#include "sbr/doc/SpecSheet.h"
using namespace sbr;
using json = nlohmann::json;

class Interior1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theSpecInputsAreGivenOnTheScreen() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    {
      api::CommandApi api{m};
      const json r = json::parse(api.execute(json{{"command", "create_wall"}, {"args", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 150}, {"height", 2700}, {"base", 0}}}}.dump()));
      QVERIFY(r.value("ok", false));
    }
    auto* action = w.findChild<QAction*>(QStringLiteral("specInputsAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    bool seen = false;
    int missing = 0;
    QString refusedWith, openTab;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("specInputsDialog")) return;
      poll.stop();
      auto* scaffold = dialog->findChild<QLineEdit*>(QStringLiteral("specInput_temp_scaffold"));
      auto* rows = dialog->findChild<QTableWidget*>(QStringLiteral("specInputsRows"));
      auto* open = dialog->findChild<QTableWidget*>(QStringLiteral("specInputsOpen"));
      auto* add = dialog->findChild<QPushButton*>(QStringLiteral("specInputsAdd"));
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("specInputsTabs"));
      auto* error = dialog->findChild<QLabel*>(QStringLiteral("specInputsError"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!scaffold || !rows || !open || !add || !tabs || !error || !buttons) return dialog->reject();
      const QString folder = qEnvironmentVariable("SBR_INTERIOR1_SHOTS");
      seen = true;
      missing = open->rowCount();
      openTab = tabs->tabText(2);
      if (!folder.isEmpty())
        for (int i = 0; i < 3; ++i) tabs->setCurrentIndex(i), QApplication::processEvents(), dialog->grab().save(folder + QStringLiteral("/spec_%1.png").arg(i));
      // The row's window: this one's own first tab for a temporary work.
      tabs->setCurrentIndex(2);
      for (int i = 0; i < open->rowCount(); ++i)
        if (open->item(i, 1)->text() == QStringLiteral("足場")) open->setCurrentCell(i, 0);
      dialog->findChild<QPushButton*>(QStringLiteral("specInputsGo"))->click();
      seen = seen && tabs->currentIndex() == 0;
      QTest::keyClicks(scaffold, QStringLiteral("scaffold A"));
      // Lane refcompare3: what is laid under the foundation.
      auto* base = dialog->findChild<QLineEdit*>(QStringLiteral("specInput_ground_base"));
      if (base) QTest::keyClicks(base, QStringLiteral("t=120"));
      seen = seen && base && dialog->findChild<QLineEdit*>(QStringLiteral("specInput_ground_blinding")) &&
             dialog->findChild<QLineEdit*>(QStringLiteral("specInput_ground_damp"));
      add->click();
      rows->item(0, 0)->setText(QStringLiteral("設備工事"));
      rows->item(0, 1)->setText(QStringLiteral("給湯設備"));
      rows->item(0, 2)->setText(QStringLiteral("ガス"));
      buttons->button(QDialogButtonBox::Ok)->click();
      seen = seen && dialog->isVisible();  // refused: what was typed stays
      refusedWith = error->text();
      rows->item(0, 0)->setText(QStringLiteral("木工事"));
      rows->item(0, 1)->setText(QStringLiteral("棚板"));
      rows->item(0, 2)->setText(QStringLiteral("集成材"));
      add->click();  // a row left empty is none
      buttons->button(QDialogButtonBox::Ok)->click();
      if (dialog->isVisible()) seen = false, dialog->reject();
    });
    poll.start();
    action->trigger();
    QVERIFY(seen);
    QVERIFY(missing > 4);
    QVERIFY2(openTab.contains(QString::number(missing)), qPrintable(openTab));
    QVERIFY2(refusedWith.contains(QStringLiteral("設備の機器")), qPrintable(refusedWith));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto now = doc::specInputsOf(m.document());
    QCOMPARE(now.items.at("temp_scaffold"), std::string("scaffold A"));
    QCOMPARE(now.items.at("ground_base"), std::string("t=120"));
    QCOMPARE(now.rows.size(), std::size_t(1));
    QCOMPARE(now.rows[0].item, std::string("棚板"));
    QVERIFY(m.undo());
    QVERIFY(doc::specInputsOf(m.document()) == doc::SpecInputs{});
  }

  void itIsOfferedFromTheDrawingSet() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto* action = w.findChild<QAction*>(QStringLiteral("exportDrawingSetAction"));
    QVERIFY(action);
    bool offered = false;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || qobject_cast<QProgressDialog*>(dialog)) return;  // the wait before a window is not the window
      poll.stop();
      auto* of = dialog->findChild<QAction*>(QStringLiteral("sheetLayoutSpecInputs"));
      offered = of && of->isVisible() && of->isEnabled();
      dialog->reject();
    });
    poll.start();
    action->trigger();
    QVERIFY(offered);
  }
};

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  Interior1Gui test;
  return QTest::qExec(&test, argc, argv);
}
#include "test_interior1_gui.moc"
