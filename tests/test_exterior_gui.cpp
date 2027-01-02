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

#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteMarkers.h"
#include "sbr/doc/SitePassage.h"

using namespace sbr;
using namespace sbr::app;

class ExteriorGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theDialogPutsTheWorksIn();
  void theDialogKeepsWhatItDoesNotShow();  // lane codereview16
  void thePassageGoesInFromTheSelectedLine();  // lane refcompare1
  void theMarkersGoInByPoint();  // lane refcompare2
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
  sbr::test::whenWindow(0, [&] {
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

// Lane codereview16: a kind with no box here (carport ...) that was checked as 無い by the AI's command: OK in the dialog dropped it.
void ExteriorGui::theDialogKeepsWhatItDoesNotShow() {
  MainWindow window;
  window.resize(1280, 860);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window));
  auto& modeler = window.modeler();
  const auto done = modeler.setExteriorWorks(R"({"none": ["gate", "carport", "shed"]})");
  QVERIFY2(done, done.message().c_str());
  const auto before = doc::exteriorWorksOf(modeler.document()).none;
  QCOMPARE(before.size(), std::size_t(3));
  bool pressed = false;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("exteriorSource"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (source && buttons) source->setText(QStringLiteral("打合せ図")), buttons->button(QDialogButtonBox::Ok)->click(), pressed = true;
    if (dialog->isVisible()) dialog->reject();
  });
  window.findChild<QAction*>(QStringLiteral("exteriorWorksAction"))->trigger();
  QVERIFY(pressed);
  QCOMPARE(doc::exteriorWorksOf(modeler.document()).source, std::string("打合せ図"));
  QCOMPARE(doc::exteriorWorksOf(modeler.document()).none, before);
}

// Lane refcompare1 (docs/lanes/refcompare1.md): 敷地内の通路・主な出入口: the selected line, its width; a wrong width is told.
void ExteriorGui::thePassageGoesInFromTheSelectedLine() {
  MainWindow window;
  window.resize(1280, 860);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window));
  auto& modeler = window.modeler();
  const auto line = modeler.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(0, -4000, 0)}, "線");
  QVERIFY(line);
  window.setSelection({*line});
  auto* action = window.findChild<QAction*>(QStringLiteral("sitePassageAction"));
  QVERIFY(action);
  QString lead, refused, noCandidate;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("sitePassageTable"));
    auto* message = dialog->findChild<QLabel*>(QStringLiteral("sitePassageMessage"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    const auto press = [&](const char* name) { dialog->findChild<QPushButton*>(QString::fromLatin1(name))->click(); };
    if (!table || !message || !buttons) return dialog->reject();
    lead = dialog->findChild<QLabel*>(QStringLiteral("sitePassageLead"))->text();
    press("sitePassageCandidate");  // no entrance, no road: told, nothing added
    noCandidate = message->text();
    if (table->rowCount() != 0) return dialog->reject();
    press("sitePassageFromLines");
    if (table->rowCount() != 1) return dialog->reject();
    table->item(0, 1)->setText(QStringLiteral("wide"));
    buttons->button(QDialogButtonBox::Ok)->click();
    refused = message->text();
    table->item(0, 1)->setText(QStringLiteral("1200"));
    if (const QString shot = qEnvironmentVariable("SBR_PASSAGE_SHOT"); !shot.isEmpty()) dialog->grab().save(shot);  // to look at
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  action->trigger();
  QVERIFY2(lead.contains(QStringLiteral("適合の判定ではありません")), qPrintable(lead));
  QVERIFY(!noCandidate.isEmpty());
  QVERIFY2(refused.contains(QStringLiteral("1 行目")), qPrintable(refused));
  const auto given = doc::sitePassagesOf(modeler.document());
  QCOMPARE(given.passages.size(), std::size_t(1));
  QCOMPARE(given.passages.front().widthMm, 1200.0);
  QCOMPARE(given.passages.front().points.size(), std::size_t(2));
}

void ExteriorGui::theMarkersGoInByPoint() {
  MainWindow window;
  window.resize(1280, 860);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window));
  auto& modeler = window.modeler();
  const auto outline = modeler.createPolygon({gp_Pnt(0, 0, 0), gp_Pnt(12000, 0, 0), gp_Pnt(12000, 9000, 0), gp_Pnt(0, 9000, 0)}, "敷地");
  QVERIFY(outline);
  QVERIFY(modeler.setSiteBoundary(doc::SiteBoundary{*outline, "架空の測量図"}));
  auto* action = window.findChild<QAction*>(QStringLiteral("siteMarkersAction"));
  QVERIFY(action);
  QString refused, side;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("siteMarkersTable"));
    auto* all = dialog->findChild<QComboBox*>(QStringLiteral("siteMarkersAllKind"));
    auto* fill = dialog->findChild<QPushButton*>(QStringLiteral("siteMarkersFill"));
    auto* message = dialog->findChild<QLabel*>(QStringLiteral("siteMarkersMessage"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!table || !all || !fill || !message || !buttons || table->rowCount() != 4) return dialog->reject();
    side = table->item(0, 3)->text();
    table->item(0, 2)->setText(QStringLiteral("note"));  // a note alone: told
    buttons->button(QDialogButtonBox::Ok)->click();
    refused = message->text();
    auto* first = qobject_cast<QComboBox*>(table->cellWidget(0, 1));
    first->setCurrentIndex(first->findData(QStringLiteral("metal")));
    all->setCurrentIndex(all->findData(QStringLiteral("concrete")));
    fill->click();  // the others, not the first
    if (const QString shot = qEnvironmentVariable("SBR_MARKERS_SHOT"); !shot.isEmpty()) dialog->grab().save(shot);  // to look at
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  action->trigger();
  QVERIFY2(side.contains(QStringLiteral("隣地境界線 12000")), qPrintable(side));
  QVERIFY2(refused.contains(QStringLiteral("K1")), qPrintable(refused));
  const auto rows = doc::siteBoundaryRows(modeler.document()).rows;
  QCOMPARE(rows.size(), std::size_t(4));
  QCOMPARE(rows[0].marker, std::string("metal"));
  QCOMPARE(rows[0].note, std::string("note"));
  for (int i = 1; i < 4; ++i) QCOMPARE(rows[i].marker, std::string("concrete"));
}

QTEST_MAIN(ExteriorGui)
#include "test_exterior_gui.moc"
