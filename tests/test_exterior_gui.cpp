// Lane exterior1 (docs/lanes/exterior1.md), on the screen: 外構を入れる, the selected outline becomes a 駐車スペース with its
// finish and cars, a height, a kind checked as none; OK puts them in (one undo step), and a wrong value is told, not kept.
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTimer>

#include "MainWindow.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::app;

class ExteriorGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theDialogPutsTheWorksIn();
};

void ExteriorGui::theDialogPutsTheWorksIn() {
  MainWindow window;
  window.resize(1280, 860);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window));
  auto& modeler = window.modeler();
  const auto outline = modeler.createPolygon({gp_Pnt(0, 0, 0), gp_Pnt(2500, 0, 0), gp_Pnt(2500, 5500, 0), gp_Pnt(0, 5500, 0)}, "輪郭");
  QVERIFY(outline);
  window.setSelection({*outline});
  auto* action = window.findChild<QAction*>(QStringLiteral("exteriorWorksAction"));
  QVERIFY(action);
  QString size, refused, list0;
  QTimer::singleShot(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    const auto line = [&](const char* name) { return dialog->findChild<QLineEdit*>(QString::fromLatin1(name)); };
    auto* list = dialog->findChild<QTableWidget*>(QStringLiteral("exteriorList"));
    auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("exteriorAddKind"));
    auto* cars = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("exteriorCars"));
    auto* spread = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("exteriorSpread"));
    auto* heights = dialog->findChild<QTableWidget*>(QStringLiteral("exteriorHeights"));
    auto* none = dialog->findChild<QCheckBox*>(QStringLiteral("exteriorNone_gate"));
    auto* message = dialog->findChild<QLabel*>(QStringLiteral("exteriorMessage"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    const auto press = [&](const char* name) { dialog->findChild<QPushButton*>(QString::fromLatin1(name))->click(); };
    if (!list || !kind || !cars || !spread || !heights || !none || !message || !buttons || list->rowCount() != 0) return dialog->reject();
    kind->setCurrentIndex(kind->findData(QStringLiteral("parking")));
    press("exteriorFromLines");
    if (list->rowCount() != 1 || spread->isEnabled()) return dialog->reject();
    QTest::keyClicks(line("exteriorFinish"), QStringLiteral("concrete"));
    cars->setValue(1);
    list0 = list->item(0, 0)->text();
    size = list->item(0, 3)->text();
    none->setChecked(true);
    press("exteriorHeightAdd");
    buttons->button(QDialogButtonBox::Ok)->click();  // the height is empty: told, nothing kept
    refused = message->text();
    heights->item(0, 2)->setText(QStringLiteral("150"));
    if (const QString shot = qEnvironmentVariable("SBR_EXTERIOR_SHOT"); !shot.isEmpty()) dialog->grab().save(shot);  // to look at
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  action->trigger();
  QVERIFY2(refused.contains(QStringLiteral("1 行目")), qPrintable(refused));
  QCOMPARE(list0, QStringLiteral("駐1"));
  QVERIFY2(size.contains(QStringLiteral("13.75 m²")), qPrintable(size));
  const auto given = doc::exteriorWorksOf(modeler.document());
  QCOMPARE(given.works.size(), std::size_t(1));
  QCOMPARE(given.works.front().kind, std::string("parking"));
  QCOMPARE(given.works.front().points.size(), std::size_t(4));
  QCOMPARE(given.works.front().cars, 1);
  QCOMPARE(given.works.front().finish, std::string("concrete"));
  QCOMPARE(given.heights.size(), std::size_t(1));
  QCOMPARE(given.none, std::vector<std::string>{"gate"});
  QVERIFY(modeler.undo());
  QVERIFY(doc::exteriorWorksOf(modeler.document()).empty());
}

QTEST_MAIN(ExteriorGui)
#include "test_exterior_gui.moc"
