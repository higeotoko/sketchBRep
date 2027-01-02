// Lane member1 (docs/lanes/member1.md): 申請 › 柱と梁の検定: the inputs typed in the window give the table its ratios; a missing source is said.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class Member1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theWindowTakesTheForcesAndShowsTheRatios() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    doc::Modeler::MemberSpec s;
    s.start = {0, 0, 0};
    s.end = {0, 0, 2700};
    s.section.width = s.section.depth = 105;
    s.role = "column";
    s.materialClass = "timber";
    QVERIFY(m.createMember(s));
    auto* action = w.findChild<QAction*>(QStringLiteral("memberCheckAction"));
    QVERIFY(action);
    bool done = false;
    auto* timer = new QTimer(&w);
    connect(timer, &QTimer::timeout, this, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || d->objectName() != QLatin1String("memberCheckDialog")) return;
      timer->stop();
      const auto close = qScopeGuard([d] { d->reject(); });
      auto* table = d->findChild<QTableWidget*>(QStringLiteral("memberCheckTable"));
      auto* forces = d->findChild<QTableWidget*>(QStringLiteral("memberForceTable"));
      auto* message = d->findChild<QLabel*>(QStringLiteral("memberCheckMessage"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("memberCheckApply"));
      QCOMPARE(table->rowCount(), 1);
      const auto column = [&](const QString& name) {
        for (int c = 0; c < table->columnCount(); ++c)
          if (table->horizontalHeaderItem(c)->text() == name) return c;
        return -1;
      };
      QCOMPARE(table->item(0, column(QStringLiteral("長期・常時")))->text(), QStringLiteral("未評価"));
      auto* region = d->findChild<QComboBox*>(QStringLiteral("memberSnowRegion"));
      region->setCurrentIndex(region->findData(QStringLiteral("general")));
      auto* timber = d->findChild<QComboBox*>(QStringLiteral("memberColumnTimber"));
      timber->setCurrentIndex(timber->findData(QStringLiteral("ungraded/sugi")));
      const char* loads[] = {"gp", "s", "w", "k"};
      const char* n[] = {"１２", "0", "3", "8"};  // full-width digits are taken
      for (int r = 0; r < 4; ++r) {
        d->findChild<QPushButton*>(QStringLiteral("memberForceAdd"))->click();
        auto* load = qobject_cast<QComboBox*>(forces->cellWidget(r, 1));
        load->setCurrentIndex(load->findData(QString::fromLatin1(loads[r])));
        forces->item(r, 2)->setText(QString::fromUtf8(n[r]));
        forces->item(r, 3)->setText(QStringLiteral("0"));
        forces->item(r, 4)->setText(QStringLiteral("0"));
      }
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("出典")), qPrintable(message->text()));
      QCOMPARE(QString::fromStdString(m.document().settings().memberCheck), QStringLiteral("{}"));
      for (int r = 0; r < 4; ++r) forces->item(r, 5)->setText(QStringLiteral("手計算の例"));
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("検定し直しました")), qPrintable(message->text()));
      // 12 kN over the 29.27 kN of a 105 square すぎ column of 2700 (長野県の表 29.3)
      QCOMPARE(table->item(0, column(QStringLiteral("長期・常時")))->text(), QStringLiteral("0.41"));
      QCOMPARE(table->item(0, column(QStringLiteral("短期・地震時")))->text(), QStringLiteral("0.38"));
      QCOMPARE(table->item(0, column(QStringLiteral("結果")))->text(), QStringLiteral("参考値内"));
      QVERIFY(d->findChild<QPlainTextEdit*>(QStringLiteral("memberCheckDetail"))->toPlainText().contains(QStringLiteral("圧縮")));
      QCOMPARE(forces->rowCount(), 4);  // read back
      if (const QByteArray shot = qgetenv("SBR_MEMBER1_SHOT"); !shot.isEmpty()) d->grab().save(QString::fromLocal8Bit(shot));
      done = true;
    });
    timer->start(50);
    action->trigger();
    QVERIFY(done);
    m.undo();
    QCOMPARE(QString::fromStdString(m.document().settings().memberCheck), QStringLiteral("{}"));
  }
};

QTEST_MAIN(Member1Gui)
#include "test_member1_gui.moc"
