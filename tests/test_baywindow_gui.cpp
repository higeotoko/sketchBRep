// Lane baywindow (docs/lanes/baywindow.md): 出窓にする on the screen. A window picked (a face of its hole), its row in the
// properties: 「この窓を出窓にする...」 opens the bay window's window; OK makes the bay in one undo step and says how it
// counts; the bay picked: its properties (the judgement) and 「出窓を直す...」 (500 out: counted as floor).
#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QStandardPaths>
#include <QToolButton>
#include <functional>
#include <nlohmann/json.hpp>
#include <TopoDS.hxx>
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BayWindow.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;
using sbr::app::ElementRef;

namespace {
constexpr double M = 910;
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
}  // namespace

class BayWindowGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aBayWindowFromTheWindowsRowThenItsProperties() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString stuck;
    closeStuckWindows(&w, &stuck);
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    const json walls = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                          {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    const std::string south = walls.at("ids")[3];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 1950}}, {"width", 1650}, {"height", 1100}, {"sill", 800}});
    ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});

    // 1. The window picked (a face of its hole): its row offers 「この窓を出窓にする...」 (and no porch: it is no door).
    w.setSelection({south});
    QApplication::processEvents();
    std::vector<ElementRef> hole;
    for (const ElementRef& el : w.viewport().allElements(south)) {
      if (el.type != TopAbs_FACE) continue;
      const TopoDS_Shape shape = w.viewport().elementShape(el);
      if (!shape.IsNull() && m.openingOfFace(south, TopoDS::Face(shape))) {
        hole = {el};
        break;
      }
    }
    QVERIFY(!hole.empty());
    w.setElementSelection(hole);
    QApplication::processEvents();
    QToolButton* add = nullptr;
    QTRY_VERIFY((add = w.findChild<QToolButton*>(QStringLiteral("openingBayWindow"))) != nullptr);
    QVERIFY(!w.findChild<QToolButton*>(QStringLiteral("openingPorch")));
    const auto steps = m.history().undoCount();
    bool offered = false;
    QString told;
    whenDialog(&w, QStringLiteral("bayWindowDialog"), [&](QDialog* dialog) {
      auto* shape = dialog->findChild<QComboBox*>(QStringLiteral("bayShape"));
      auto* depth = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("bayDepth"));
      auto* room = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("bayRoomCeiling"));
      auto* verdict = dialog->findChild<QLabel*>(QStringLiteral("bayVerdict"));
      offered = shape && shape->currentData().toString() == QStringLiteral("box") && depth && std::abs(depth->value() - 400) < 1e-6 &&
                room && verdict && verdict->text().contains(QStringLiteral("50 cm 未満"));
      if (!offered) {
        dialog->reject();
        return;
      }
      room->setValue(2400);
      whenDialog(&w, QStringLiteral("bayWindowResult"), [&](QDialog* box) {
        told = static_cast<QMessageBox*>(box)->text();
        box->accept();
      });
      dialog->accept();
    });
    add->click();
    QTRY_VERIFY2(!told.isEmpty(), qPrintable(w.lastError() + stuck));
    QVERIFY2(offered, qPrintable(stuck));
    QVERIFY2(told.contains(QStringLiteral("入れない")), qPrintable(told));
    QVERIFY2(told.contains(QStringLiteral("住指発第115号")), qPrintable(told));
    QCOMPARE(m.history().undoCount(), steps + 1);
    auto bays = doc::bayWindowsIn(m.document());
    QCOMPARE(bays.size(), std::size_t(1));

    // 2. The bay picked: its properties say how it counts; 「出窓を直す...」 with 500 out: counted as floor.
    w.setSelection({bays[0].id});
    QLabel* state = nullptr;
    QTRY_VERIFY((state = w.findChild<QLabel*>(QStringLiteral("bay_state"))) != nullptr);
    QVERIFY2(state->text().contains(QStringLiteral("入れない")), qPrintable(state->text()));
    QVERIFY(w.findChild<QToolButton*>(QStringLiteral("bayWindowSash")));
    auto* change = w.findChild<QToolButton*>(QStringLiteral("bayWindowChange"));
    QVERIFY(change);
    told.clear();
    whenDialog(&w, QStringLiteral("bayWindowDialog"), [&](QDialog* dialog) {
      auto* depth = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("bayDepth"));
      depth->setValue(500);
      auto* verdict = dialog->findChild<QLabel*>(QStringLiteral("bayVerdict"));
      if (!verdict->text().contains(QStringLiteral("50 cm 以上"))) {
        dialog->reject();
        return;
      }
      whenDialog(&w, QStringLiteral("bayWindowResult"), [&](QDialog* box) {
        told = static_cast<QMessageBox*>(box)->text();
        box->accept();
      });
      dialog->accept();
    });
    change->click();
    QTRY_VERIFY2(!told.isEmpty(), qPrintable(w.lastError() + stuck));
    QVERIFY2(told.contains(QStringLiteral("入れる")), qPrintable(told));
    bays = doc::bayWindowsIn(m.document());
    QCOMPARE(bays.size(), std::size_t(1));
    QCOMPARE(bays[0].spec.depth, 500.0);
    QVERIFY(m.undo());
    QCOMPARE(doc::bayWindowsIn(m.document()).front().spec.depth, 400.0);
    QVERIFY(m.undo());
    QVERIFY(doc::bayWindowsIn(m.document()).empty());
    QVERIFY2(stuck.isEmpty(), qPrintable(stuck));
    w.close();
  }
};

QTEST_MAIN(BayWindowGui)
#include "test_baywindow_gui.moc"
