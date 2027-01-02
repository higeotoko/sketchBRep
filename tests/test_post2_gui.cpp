// Lane post2 (docs/lanes/structurecalc.md): ツール › 木造 › 柱の軸力・座屈・めり込み: the tables, and the inputs typed with their source.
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
#include <QTabWidget>
#include <QTableWidget>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PostCheck.h"
using namespace sbr;
using json = nlohmann::json;

class Post2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theWindowShowsTheForcesAndTakesTheInputs() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.generateFrame(json{{"inputs", {{"x_bays", 4}, {"y_bays", 2}}}}.dump()));
    const json before = json::parse(doc::postChecks(m.document()));
    QVERIFY(before.at("columns").size() > 0);
    auto* action = w.findChild<QAction*>(QStringLiteral("postCheckAction"));
    QVERIFY(action);
    bool done = false;
    auto* timer = new QTimer(&w);
    connect(timer, &QTimer::timeout, this, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || d->objectName() != QLatin1String("postCheckDialog")) return;
      timer->stop();
      const auto close = qScopeGuard([d] { d->reject(); });
      const auto table = [&](const char* name) { return d->findChild<QTableWidget*>(QLatin1String(name)); };
      const auto type = [&](const char* name, const QString& text) { d->findChild<QLineEdit*>(QLatin1String(name))->setText(text); };
      auto *checks = table("postCheckTable"), *axial = table("postAxialTable"), *bearing = table("postBearingTable"), *each = table("postColumnTable");
      auto* message = d->findChild<QLabel*>(QStringLiteral("postCheckMessage"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("postCheckApply"));
      QCOMPARE(checks->rowCount(), static_cast<int>(before.at("columns").size()));
      QCOMPARE(axial->rowCount(), checks->rowCount());
      QCOMPARE(bearing->rowCount(), static_cast<int>(before.at("bearings").size()));
      for (int r = 0; r < checks->rowCount(); ++r) QCOMPARE(checks->item(r, 15)->text(), QStringLiteral("未評価"));
      QVERIFY(d->findChild<QPlainTextEdit*>(QStringLiteral("postAxialDetail"))->toPlainText().contains(QStringLiteral("G ")));
      type("postWindQ", QStringLiteral("９００"));  // full-width digits are taken; no source: refused
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("出典")), qPrintable(message->text()));
      const QString from = QStringLiteral("計算テスト");
      type("postWindSource", from);
      auto* timber = d->findChild<QComboBox*>(QStringLiteral("postTimberRow"));
      timber->setCurrentIndex(timber->findData(QStringLiteral("ungraded/sugi")));
      auto* region = d->findChild<QComboBox*>(QStringLiteral("postSnowRegion"));
      region->setCurrentIndex(region->findData(QStringLiteral("general")));
      type("postSnowDepth", QStringLiteral("30")), type("postSnowSource", from);
      type("postTenon", QStringLiteral("2700")), type("postTenonSource", from);
      type("postFcvSill", QStringLiteral("7.0")), type("postFcvSillSource", from);
      type("postFcvBeam", QStringLiteral("6")), type("postFcvBeamSource", from);
      for (const char* key : {"role:column", "role:through_column"}) {
        d->findChild<QPushButton*>(QStringLiteral("postColumnAdd"))->click();
        const int r = each->rowCount() - 1;
        auto* who = qobject_cast<QComboBox*>(each->cellWidget(r, 0));
        who->setCurrentIndex(who->findData(QLatin1String(key)));
        for (const auto& [c, v] : {std::pair<int, const char*>{1, "10"}, {2, "2"}, {3, "4"}, {4, "3"}, {7, "0"}, {10, "0"}}) each->item(r, c)->setText(QLatin1String(v));
        each->item(r, each->columnCount() - 1)->setText(from);
      }
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("計算し直しました")), qPrintable(message->text()));
      for (int r = 0; r < checks->rowCount(); ++r) QVERIFY2(checks->item(r, 15)->text() == QStringLiteral("参考値内"), qPrintable(checks->item(r, 16)->text()));
      QCOMPARE(checks->item(0, 6)->text(), QStringLiteral("10.00"));
      QCOMPARE(each->rowCount(), 2);  // read back
      if (const QByteArray shot = qgetenv("SBR_POST2_SHOT"); !shot.isEmpty()) {
        auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("postCheckTabs"));
        for (int t = 0; t < tabs->count(); ++t) {
          tabs->setCurrentIndex(t);
          QCoreApplication::processEvents();
          d->grab().save(QString::fromLocal8Bit(shot) + QString::number(t) + QStringLiteral(".png"));
        }
      }
      done = true;
    });
    timer->start(50);
    action->trigger();
    QVERIFY(done);
    m.undo();
    QVERIFY(!QString::fromStdString(m.document().settings().projectOutline).contains(QStringLiteral("post_check")));
  }
};

QTEST_MAIN(Post2Gui)
#include "test_post2_gui.moc"
