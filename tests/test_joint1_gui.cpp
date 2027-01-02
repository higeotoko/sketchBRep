// Lane joint1 (docs/lanes/structurecalc.md): ツール › 木造 › 接合部の引抜き力: the tables show the pull; the inputs typed with their source give the ratio.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/JointCheck.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class Joint1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theWindowShowsThePullAndTakesTheCapacities() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.generateFrame(json{{"inputs", {{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}})}}}}.dump()));
    const auto floor = [](std::string id, double weight) {
      return json{{"id", id}, {"name", id + "階"}, {"area_m2", 6.62}, {"weight_kn", weight}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true},
                  {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
    };
    QVERIFY(m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テスト"}, {"floors", {floor("1", 60), floor("2", 30)}},
                                      {"walls", json::array({{{"id", "w"}, {"floor", "2"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}}, {"end", {910, 0}},
                                                              {"height_mm", 2800}, {"verified", true}}})}}.dump()));
    const json before = json::parse(doc::columnJointChecks(m.document()));
    std::string key;
    for (const auto& c : before["columns"])
      if (c["storey"] == 2 && std::abs(c["at"][0].get<double>() - 910) < 1) key = c["ends"]["head"].value("key", std::string());
    QVERIFY(!key.empty());
    QVERIFY(m.setColumnJoints({{key, "(に)"}}));
    // Lane link1: the 鉛直構面 chapter is not answered here, so the wall's 1.96 kN/m is the person's (the screen shows it back).
    QVERIFY(json::parse(api::CommandApi(m).execute(json{{"command", "set_column_joint_check"}, {"args", {{"unit_shear", {{"kn_m", 1.96}, {"source", "計算テスト"}}}}}}.dump())).value("ok", false));
    auto* action = w.findChild<QAction*>(QStringLiteral("jointCheckAction"));
    QVERIFY(action);
    bool done = false;
    auto* timer = new QTimer(&w);
    connect(timer, &QTimer::timeout, this, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || d->objectName() != QLatin1String("jointCheckDialog")) return;
      timer->stop();
      const auto close = qScopeGuard([d] { d->reject(); });
      const auto table = [&](const char* name) { return d->findChild<QTableWidget*>(QLatin1String(name)); };
      auto *ends = table("jointEndTable"), *pulls = table("jointPullTable"), *braces = table("jointBraceTable"), *capacity = table("jointCapacityTable"),
           *joint = table("jointBraceInputTable");
      auto* message = d->findChild<QLabel*>(QStringLiteral("jointCheckMessage"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("jointCheckApply"));
      const auto row = [&] {
        for (int r = 0; r < ends->rowCount(); ++r)
          if (ends->item(r, 6)->text() == QStringLiteral("(に)")) return r;
        return -1;
      };
      QVERIFY(row() >= 0);
      QCOMPARE(ends->item(row(), 4)->text(), QStringLiteral("6.86"));  // 2.5 × 1.96 × 2.8 × 0.5
      QCOMPARE(ends->item(row(), 13)->text(), QStringLiteral("未評価"));
      QVERIFY(pulls->rowCount() > 0);
      QVERIFY(d->findChild<QPlainTextEdit*>(QStringLiteral("jointPullDetail"))->toPlainText().contains(QStringLiteral("柱脚 T")));
      QCOMPARE(braces->rowCount(), 1);
      QCOMPARE(capacity->rowCount(), 10);
      int r = 0;
      while (capacity->item(r, 0)->text() != QStringLiteral("(に)")) ++r;
      capacity->item(r, 2)->setText(QStringLiteral("８"));  // full-width digits are taken
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("出典")), qPrintable(message->text()));
      capacity->item(r, 3)->setText(QStringLiteral("9"));  // lane structfig1: the long-term one is not over the short-term one
      capacity->item(r, 6)->setText(QStringLiteral("計算テストのカタログ"));
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("長期")), qPrintable(message->text()));
      capacity->item(r, 3)->setText(QStringLiteral("4.5"));
      auto* how = qobject_cast<QComboBox*>(joint->cellWidget(2, 2));
      how->setCurrentIndex(how->findData(QStringLiteral("beam")));
      joint->item(2, 3)->setText(QStringLiteral("計算テストのカタログ"));
      d->findChild<QPushButton*>(QStringLiteral("jointAxialAdd"))->click();
      auto* axial = table("jointAxialTable");
      axial->item(0, 1)->setText(QStringLiteral("1.5"));
      axial->item(0, 2)->setText(QStringLiteral("計算テスト"));
      apply->click();
      QCOMPARE(ends->item(row(), 13)->text(), QStringLiteral("未評価"));  // lane structaudit3: no roof here, the wind's lift is not known
      QCOMPARE(axial->item(0, 3)->text(), QString());
      axial->item(0, 3)->setText(QStringLiteral("0.4"));
      auto* ratio = table("jointRatioTable");
      for (int i = 0; i < ratio->rowCount(); ++i) {  // how much of the walls the wind asks for: the person's too, in the same window
        ratio->item(i, 1)->setText(QStringLiteral("0.5"));
        ratio->item(i, 2)->setText(QStringLiteral("0.5"));
        ratio->item(i, 3)->setText(QStringLiteral("計算テスト"));
      }
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("計算し直しました")), qPrintable(message->text()));
      QCOMPARE(ends->item(row(), 4)->text(), QStringLiteral("5.36"));
      QCOMPARE(ends->item(row(), 8)->text(), QStringLiteral("0.67"));
      QCOMPARE(ends->item(row(), 13)->text(), QStringLiteral("参考値内"));
      QCOMPARE(axial->rowCount(), 1);  // read back
      QCOMPARE(axial->item(0, 3)->text(), QStringLiteral("0.4"));
      QCOMPARE(capacity->item(r, 3)->text(), QStringLiteral("4.5"));
      QCOMPARE(capacity->item(r, 6)->text(), QStringLiteral("計算テストのカタログ"));
      QCOMPARE(ends->item(row(), 14)->text(), QStringLiteral("—"));  // nothing lifts it but the walls
      if (const QByteArray shot = qgetenv("SBR_JOINT1_SHOT"); !shot.isEmpty()) {
        auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("jointCheckTabs"));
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
    m.undo();  // (taken in twice)
    m.undo();  // and the 1.96 above
    QVERIFY(QString::fromStdString(m.document().settings().projectOutline).contains(QStringLiteral("joint_check")) == false);
  }
};

QTEST_MAIN(Joint1Gui)
#include "test_joint1_gui.moc"
