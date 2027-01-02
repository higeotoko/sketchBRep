// Lane roofparts1 (docs/lanes/roofparts1.md): the parts on a roof on the screen. The roof picked: 「屋根の部品...」 opens the
// window: put (軒樋 on every eave, a 竪樋, a トップライト), changed, taken away; the part picked: its properties and
// 「屋根の部品を直す...」; the drainage window keeps 竪樋 and 雨水の放流先, and turns into parts what it has.
#include <QtTest/QtTest>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QToolButton>
#include <cmath>
#include <functional>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/SiteDrainage.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
void whenDialog(QObject* owner, const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer(owner);
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
// A modal window nobody answers within 8 s is closed and named (the test then fails on what it did not see).
void closeStuckWindows(QObject* owner, QString* said) {
  auto* timer = new QTimer(owner);
  auto* last = new QPointer<QWidget>();
  auto* ticks = new int(0);
  QObject::connect(timer, &QTimer::timeout, [said, last, ticks] {
    QWidget* modal = QApplication::activeModalWidget();
    if (!modal) {
      *ticks = 0;
      return;
    }
    *ticks = *last == modal ? *ticks + 1 : 0;
    *last = modal;
    if (*ticks < 40) return;
    *said += QStringLiteral("stuck: ") + modal->objectName() + QStringLiteral(" / ") + modal->windowTitle() + QStringLiteral("; ");
    if (auto* dialog = qobject_cast<QDialog*>(modal)) dialog->reject();
    else modal->close();
    *ticks = 0;
  });
  timer->start(200);
}
geom::RoofSpec gable() {
  geom::RoofSpec s;
  s.kind = "gable";
  s.outline = {gp_Pnt(0, 0, 0), gp_Pnt(8000, 0, 0), gp_Pnt(8000, 6000, 0), gp_Pnt(0, 6000, 0)};
  s.height = 2700;
  return s;
}
void pick(QComboBox* box, const char* data) { box->setCurrentIndex(box->findData(QString::fromLatin1(data))); }
}  // namespace

class RoofPartsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void putChangedAndTakenAwayInTheWindow() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString stuck;
    closeStuckWindows(&w, &stuck);
    const auto roof = m.createRoof(gable());
    QVERIFY(roof);
    w.setSelection({*roof});
    QPushButton* open = nullptr;
    QTRY_VERIFY((open = w.findChild<QPushButton*>(QStringLiteral("roofPartsOpen"))) != nullptr);
    const auto steps = m.history().undoCount();
    const auto count = [&](const std::string& kind) {
      int n = 0;
      for (const auto& p : doc::roofParts(m.document(), true)) n += p.spec.kind == kind;
      return n;
    };
    QStringList seen;
    bool done = false;
    whenDialog(&w, QStringLiteral("roofPartsDialog"), [&](QDialog* d) {
      auto* list = d->findChild<QTableWidget*>(QStringLiteral("roofPartsList"));
      auto* kind = d->findChild<QComboBox*>(QStringLiteral("roofPartKind"));
      auto* line = d->findChild<QComboBox*>(QStringLiteral("roofPartLine"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("roofPartApply"));
      auto* remove = d->findChild<QPushButton*>(QStringLiteral("roofPartsRemove"));
      auto* said = d->findChild<QLabel*>(QStringLiteral("roofPartsMessage"));
      const auto number = [d](const char* key) { return d->findChild<QDoubleSpinBox*>(QStringLiteral("roofPart_") + QLatin1String(key)); };
      const auto check = [&](bool ok, const char* what) {
        if (!ok) seen << QString::fromUtf8(what) + QStringLiteral(" (") + said->text() + QStringLiteral(")");
      };
      // 軒樋 on every eave: the first thing offered; one undo step.
      check(kind->currentData().toString() == QStringLiteral("roof_gutter") && line->currentData().toInt() == -1, "gutters on every eave offered");
      check(!remove->isEnabled(), "nothing to remove yet");
      apply->click();
      check(count("roof_gutter") == 2 && list->rowCount() == 2, "two gutters");
      check(m.history().undoCount() == steps + 1, "one step");
      apply->click();
      check(count("roof_gutter") == 2 && said->text().contains(QStringLiteral("無い軒先はありません")), "no third gutter");
      // A 竪樋 500 from the first eave's start.
      pick(kind, "downspout");
      check(number("along")->isVisible() && !number("rows")->isVisible(), "the fields of a downspout");
      number("along")->setValue(500);
      apply->click();
      check(count("downspout") == 1, "a downspout");
      // A トップライト; then wider; a wrong factor is refused with the reason and nothing is changed.
      pick(kind, "skylight");
      number("x")->setValue(4000);
      number("y")->setValue(1200);
      apply->click();
      check(count("skylight") == 1, "a skylight");
      check(m.document().find(*roof)->attributes.count(doc::kRoofOpenings) == 1, "the roof is open");
      list->selectRow(list->rowCount() - 1);
      check(apply->text() == QStringLiteral("直す") && !kind->isEnabled(), "changing");
      number("width")->setValue(900);
      apply->click();
      check(std::abs(doc::roofParts(m.document()).back().spec.width - 900) < 1e-6, "wider");
      const auto before = m.history().undoCount();
      d->findChild<QLineEdit*>(QStringLiteral("roofPart_daylight_factor"))->setText(QStringLiteral("5"));
      apply->click();
      check(said->text().contains(QStringLiteral("3.0")) && m.history().undoCount() == before, "a factor over 3.0 refused");
      // Taken away.
      remove->click();
      check(count("skylight") == 0 && m.document().find(*roof)->attributes.count(doc::kRoofOpenings) == 0, "taken away");
      done = true;
      d->reject();
    });
    open->click();
    QTRY_VERIFY2(done, qPrintable(w.lastError() + stuck));
    QVERIFY2(seen.isEmpty(), qPrintable(seen.join(QStringLiteral("; "))));
    QTRY_VERIFY(w.findChild<QLabel*>(QStringLiteral("roofPartsCount")) &&
                w.findChild<QLabel*>(QStringLiteral("roofPartsCount"))->text() == QStringLiteral("軒樋 2・竪樋 1"));

    // The part picked: what it is, and its window with it chosen.
    doc::ObjectId spout;
    for (const auto& p : doc::roofParts(m.document()))
      if (p.spec.kind == "downspout") spout = p.id;
    w.setSelection({spout});
    QToolButton* change = nullptr;
    QTRY_VERIFY((change = w.findChild<QToolButton*>(QStringLiteral("roofPartChange"))) != nullptr);
    QVERIFY(w.findChild<QLabel*>(QStringLiteral("roofPartWords"))->text().contains(QStringLiteral("φ60")));
    done = false;
    whenDialog(&w, QStringLiteral("roofPartsDialog"), [&](QDialog* d) {
      auto* along = d->findChild<QDoubleSpinBox*>(QStringLiteral("roofPart_along"));
      if (std::abs(along->value() - 500) > 1) seen << QStringLiteral("along %1").arg(along->value());
      along->setValue(700);
      d->findChild<QPushButton*>(QStringLiteral("roofPartApply"))->click();
      done = true;
      d->reject();
    });
    change->click();
    QTRY_VERIFY2(done, qPrintable(w.lastError() + stuck));
    QVERIFY2(seen.isEmpty(), qPrintable(seen.join(QStringLiteral("; "))));
    QCOMPARE(count("downspout"), 1);
    QVERIFY(m.undo());
    QVERIFY2(stuck.isEmpty(), qPrintable(stuck));
    w.close();
  }

  void theDrainageWindowKeepsDownspoutsAndTheOutlet() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString stuck;
    closeStuckWindows(&w, &stuck);
    const auto roof = m.createRoof(gable());
    QVERIFY(roof);
    QVERIFY(m.setSiteDrainage(json{{"points", {{{"kind", "downspout"}, {"at", {150, -500}}, {"name", "D1"}}}},
                                   {"rain_outlet", "道路側溝"}, {"source", "設計"}}.dump()));
    auto* action = w.findChild<QAction*>(QStringLiteral("siteDrainageAction"));
    QVERIFY(action);
    bool done = false;
    sbr::test::whenWindow(0, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d) return;
      done = d->findChild<QLineEdit*>(QStringLiteral("siteDrainageRainOutlet"))->text() == QStringLiteral("道路側溝");
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
      if (d->isVisible()) d->reject();
    });
    action->trigger();
    QVERIFY2(done, qPrintable(stuck));
    auto given = doc::siteDrainageOf(m.document());
    QCOMPARE(given.points.size(), std::size_t(1));
    QCOMPARE(QString::fromStdString(given.points[0].kind), QStringLiteral("downspout"));
    QCOMPARE(QString::fromStdString(given.rainOutlet), QStringLiteral("道路側溝"));
    // Made a part of the roof from the parts' window: still one 竪樋 on the site.
    done = false;
    whenDialog(&w, QStringLiteral("roofPartsDialog"), [&](QDialog* d) {
      auto* from = d->findChild<QPushButton*>(QStringLiteral("roofPartsFromDrainage"));
      done = from->isEnabled();
      from->click();
      done = done && !from->isEnabled();
      d->reject();
    });
    w.findChild<QAction*>(QStringLiteral("roofPartsAction"))->trigger();
    QVERIFY2(done, qPrintable(w.lastError() + stuck));
    given = doc::siteDrainageOf(m.document());
    QCOMPARE(given.points.size(), std::size_t(1));
    QVERIFY(!given.points[0].part.empty());
    QCOMPARE(doc::roofParts(m.document()).size(), std::size_t(1));
    QVERIFY2(stuck.isEmpty(), qPrintable(stuck));
    w.close();
  }
};

QTEST_MAIN(RoofPartsGui)
#include "test_roofparts_gui.moc"
