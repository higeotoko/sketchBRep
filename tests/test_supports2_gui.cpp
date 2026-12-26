// Lane supports2 (docs/lanes/supports2.md): the 基礎までの支持先 window shows an upper storey's column with its way
// down (the beam that carries it and the supports on both sides), and stage 8's row counts it as held by the shapes.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QLabel>
#include <QListWidget>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class Supports2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void upperColumnShowsItsWayDown() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const auto member = [&](const char* role, gp_Pnt a, gp_Pnt b, double width) {
      doc::Modeler::MemberSpec s;
      s.start = a;
      s.end = b;
      s.section.width = s.section.depth = width;
      s.role = role;
      s.materialClass = "timber";
      if (std::abs(a.Z() - b.Z()) < 1e-6) {
        s.up = gp::DZ();
        s.anchor.up = 1;
      }
      const auto id = m.createMember(s);
      return id ? *id : std::string();
    };
    const auto sill = member("sill", {0, 0, 540}, {6000, 0, 540}, 120);
    QVERIFY(m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump()));
    member("column", {1000, 0, 540}, {1000, 0, 2880}, 105);
    member("column", {5000, 0, 540}, {5000, 0, 2880}, 105);
    member("rim_beam", {0, 0, 3000}, {6000, 0, 3000}, 120);
    const auto upper = member("column", {2000, 0, 3000}, {2000, 0, 5600}, 105);
    QVERIFY(!upper.empty());

    // The supports window: the upper column's row.
    w.findChild<QAction*>(QStringLiteral("foundationSupportsAction"))->trigger();
    auto* table = w.findChild<QTableWidget*>(QStringLiteral("foundationSupportsTable"));
    QVERIFY(table);
    bool seen = false;
    QString all;
    for (int r = 0; r < table->rowCount(); ++r) {
      QString line;
      for (int c = 0; c < table->columnCount(); ++c) line += table->item(r, c)->text() + QStringLiteral(" | ");
      all += line + QLatin1Char('\n');
      seen = seen || (line.contains(QStringLiteral("梁で受ける（両側の支えあり）")) && line.contains(QStringLiteral("上の階の柱：")) &&
                      line.contains(QStringLiteral("支えの間 4000 mm")) && line.contains(QStringLiteral("形状の経路あり")));
    }
    QVERIFY2(seen, qPrintable(all));

    // Stage 8: held by the shapes, with the beam told.
    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* details = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"));
    QVERIFY(phases && checks && details);
    phases->setCurrentRow(7);
    QTreeWidgetItem* item = nullptr;
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == QStringLiteral("土台・柱の支え")) item = checks->topLevelItem(i);
    QVERIFY(item);
    QCOMPARE(item->text(1), QStringLiteral("形の上で支えあり"));
    checks->setCurrentItem(item);
    QVERIFY2(details->text().contains(QStringLiteral("梁で受ける")) && details->text().contains(QStringLiteral("梁の大きさ")),
             qPrintable(details->text()));
  }
};

QTEST_MAIN(Supports2Gui)
#include "test_supports2_gui.moc"
