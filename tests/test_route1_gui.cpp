// Lane route1 (docs/lanes/structurecalc.md): 木造 > 構造の確かめ方 on the screen: the judgement, the table following the answers as
// they are given, OK in one undo step, OK with nothing changed in none.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <functional>

#include "ExampleHouse.h"
#include "MainWindow.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralRoute.h"

using namespace sbr;

namespace {
void onDialog(std::function<void(QDialog*)> fn, int tries = 400) {
  QTimer::singleShot(25, [fn, tries] {
    auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (d && d->isVisible() && d->objectName() == QLatin1String("structuralRouteDialog")) fn(d);
    else if (tries > 0) onDialog(fn, tries - 1);
  });
}
QString now(QDialog* d, const QString& title) {
  auto* t = d->findChild<QTableWidget*>(QStringLiteral("structuralRouteRules"));
  for (int r = 0; r < t->rowCount(); ++r)
    if (t->item(r, 2)->text() == title) return t->item(r, 5)->text();
  return {};
}
void pick(QDialog* d, const char* name, const QVariant& value) {
  auto* box = d->findChild<QComboBox*>(QLatin1String(name));
  box->setCurrentIndex(box->findData(value));
}
void shot(QDialog* d, const char* name) {  // only when asked: SBR_ROUTE1_SHOTS=<folder>
  const QString to = qEnvironmentVariable("SBR_ROUTE1_SHOTS");
  if (to.isEmpty()) return;
  QTest::qWait(300);
  d->grab().save(to + QLatin1Char('/') + QLatin1String(name));
}
}  // namespace

class Route1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void judgementTableAndUndo() {
    app::MainWindow w;
    w.show();
    test::exampleHouse(w.modeler(), "h");
    const std::string laws = R"({"scope":{"use":"detached","method":"timber_frame","hazard":"none"}})";
    QVERIFY(w.modeler().setOtherLaws(laws));
    auto* action = w.findChild<QAction*>(QStringLiteral("structuralRouteAction"));
    QVERIFY(action);
    const std::string before = w.modeler().document().settings().projectOutline;

    bool seen = false;
    onDialog([&](QDialog* d) {
      seen = true;
      auto* ok = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      QVERIFY(d->findChild<QLabel*>(QStringLiteral("structuralRouteVerdict"))->text().contains(QStringLiteral("第四号")));
      QCOMPARE(d->findChild<QTableWidget*>(QStringLiteral("structuralRouteSteps"))->rowCount(), 8);
      shot(d, "1.png");
      d->findChild<QTabWidget*>()->setCurrentIndex(1);
      QCOMPARE(now(d, QStringLiteral("柱の小径")), QStringLiteral("残る"));
      pick(d, "structuralRouteCalc", QStringLiteral("allowable_stress"));
      QCOMPARE(now(d, QStringLiteral("柱の小径")), QStringLiteral("残る（外す条件が未確認）"));
      pick(d, "structuralRoute_column", 1);
      QCOMPARE(now(d, QStringLiteral("柱の小径")), QStringLiteral("外れる（入力どおり）"));
      QCOMPARE(now(d, QStringLiteral("壁量")), QStringLiteral("残る"));
      auto* share = d->findChild<QLineEdit*>(QStringLiteral("structuralRoute_wall_share"));
      share->setText(QStringLiteral("1.2"));  // not a share: said, and OK waits
      QVERIFY(!ok->isEnabled());
      share->setText(QStringLiteral("0.85"));
      QVERIFY(ok->isEnabled());
      shot(d, "2.png");
      d->findChild<QTabWidget*>()->setCurrentIndex(2);
      shot(d, "3.png");
      ok->click();
    });
    action->trigger();
    QVERIFY(seen);
    const doc::RouteInputs in = doc::routeInputs(w.modeler().document());
    QCOMPARE(in.calc, std::string("allowable_stress"));
    QVERIFY(in.column && *in.column);
    QVERIFY(in.wallShare && *in.wallShare == 0.85);
    const std::string after = w.modeler().document().settings().projectOutline;

    onDialog([&](QDialog* d) { d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click(); });
    action->trigger();  // nothing changed
    QCOMPARE(w.modeler().document().settings().projectOutline, after);
    w.modeler().undo();
    QCOMPARE(w.modeler().document().settings().projectOutline, before);
  }
};

QTEST_MAIN(Route1Gui)
#include "test_route1_gui.moc"
