// Lane porch (docs/lanes/porch.md): ポーチを付ける on the screen. A door picked (a face of its hole), its row in the
// properties: 「この扉にポーチを付ける...」 opens the porch window (with 庇も付ける); OK makes the porch and its canopy in one
// undo step and says how it counts; the porch picked: its properties and 「ポーチを直す...」; 「段を付ける」 for steps on
// the ground.
#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QSpinBox>
#include <QStandardPaths>
#include <QToolButton>
#include <functional>
#include <nlohmann/json.hpp>
#include <TopoDS.hxx>
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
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

class PorchGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aPorchFromTheDoorsRowThenItsProperties() {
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
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});

    // 1. The door picked (a face of its hole): its row offers 「この扉にポーチを付ける...」.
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
    QTRY_VERIFY((add = w.findChild<QToolButton*>(QStringLiteral("openingPorch"))) != nullptr);
    QVERIFY(w.findChild<QToolButton*>(QStringLiteral("openingSteps")));
    const auto steps = m.history().undoCount();
    bool offered = false;
    QString told;
    whenDialog(&w, QStringLiteral("porchDialog"), [&](QDialog* dialog) {
      auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("porchType"));
      auto* width = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("porchWidth"));
      auto* canopy = dialog->findChild<QCheckBox*>(QStringLiteral("porchCanopy"));
      auto* posts = dialog->findChild<QComboBox*>(QStringLiteral("porchPosts"));
      offered = kind && kind->currentData().toString() == QStringLiteral("canopy") && width && std::abs(width->value() - 1400) < 1e-6 &&
                canopy && canopy->isEnabled() && !canopy->isChecked() && posts;
      if (!offered) {
        dialog->reject();
        return;
      }
      canopy->setChecked(true);
      posts->setCurrentIndex(posts->findData(QStringLiteral("front_corners")));
      whenDialog(&w, QStringLiteral("porchResult"), [&](QDialog* box) {
        told = static_cast<QMessageBox*>(box)->text();
        box->accept();
      });
      dialog->accept();
    });
    add->click();
    QTRY_VERIFY2(!told.isEmpty(), qPrintable(w.lastError() + stuck));
    QVERIFY2(offered, qPrintable(stuck));
    QVERIFY2(told.contains(QStringLiteral("床面積：床面積に入れない")), qPrintable(told));
    QVERIFY2(told.contains(QStringLiteral("建築面積：")), qPrintable(told));
    QCOMPARE(m.history().undoCount(), steps + 1);  // the porch and its canopy in one step
    auto porches = doc::porchesIn(m.document());
    QCOMPARE(porches.size(), std::size_t(1));
    QVERIFY(!porches[0].canopy.empty());
    QCOMPARE(porches[0].spec.posts.size(), std::size_t(2));

    // 2. The porch picked: its properties say how it counts; 「ポーチを直す...」 makes it again (enclosed: floor area).
    w.setSelection({porches[0].id});
    QLabel* floor = nullptr;
    QTRY_VERIFY((floor = w.findChild<QLabel*>(QStringLiteral("porch_floor_area"))) != nullptr);
    QVERIFY2(floor->text().contains(QStringLiteral("入れない")), qPrintable(floor->text()));
    auto* change = w.findChild<QToolButton*>(QStringLiteral("porchChange"));
    QVERIFY(change);
    told.clear();
    whenDialog(&w, QStringLiteral("porchDialog"), [&](QDialog* dialog) {
      dialog->findChild<QCheckBox*>(QStringLiteral("porchEnclosed"))->setChecked(true);
      whenDialog(&w, QStringLiteral("porchResult"), [&](QDialog* box) {
        told = static_cast<QMessageBox*>(box)->text();
        box->accept();
      });
      dialog->accept();
    });
    change->click();
    QTRY_VERIFY2(!told.isEmpty(), qPrintable(w.lastError() + stuck));
    QVERIFY2(told.contains(QStringLiteral("床面積：床面積に入れる")), qPrintable(told));
    porches = doc::porchesIn(m.document());
    QCOMPARE(porches.size(), std::size_t(1));
    QVERIFY(porches[0].spec.enclosed);
    QVERIFY(m.undo());
    QVERIFY(!doc::porchesIn(m.document()).front().spec.enclosed);
    QVERIFY(m.undo());
    QVERIFY(doc::porchesIn(m.document()).empty());

    // 3. 「段を付ける」: steps on the ground, not counted.
    w.setSelection({south});
    QApplication::processEvents();
    w.setElementSelection(hole);
    QApplication::processEvents();
    QToolButton* stepsButton = nullptr;
    QTRY_VERIFY((stepsButton = w.findChild<QToolButton*>(QStringLiteral("openingSteps"))) != nullptr);
    told.clear();
    whenDialog(&w, QStringLiteral("porchDialog"), [&](QDialog* dialog) {
      whenDialog(&w, QStringLiteral("porchResult"), [&](QDialog* box) {
        told = static_cast<QMessageBox*>(box)->text();
        box->accept();
      });
      dialog->accept();
    });
    stepsButton->click();
    QTRY_VERIFY2(!told.isEmpty(), qPrintable(w.lastError() + stuck));
    QVERIFY2(told.contains(QStringLiteral("法2条1号")), qPrintable(told));
    QCOMPARE(doc::porchesIn(m.document()).front().spec.type, std::string("ground"));
    QVERIFY2(stuck.isEmpty(), qPrintable(stuck));
    w.close();
  }

  // docs/lanes/porch2.md: a porch under the house's roof picked: 「スロープを付ける...」 opens the slope window; OK makes the
  // slope with a post at its high end (up to the roof) in one undo step and says how it counts and the law's row.
  void aSlopeFromThePorchsProperties() {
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
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
    // The roof runs out 1,365 over the south (where the porch and the slope go).
    ok("create_roof", {{"outline", json::array({{0, -1365}, {6 * M, -1365}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "shed"}, {"height", 3300},
                       {"pitch", 2}, {"fall", {-1, 0}}, {"eave", 450}, {"gable_eave", 400}});
    const std::string porchId = ok("make_porch", {{"host", south}, {"opening", 1}, {"width", 1820}, {"depth", 1200}, {"steps", 0}}).at("id");
    w.setSelection({porchId});
    QToolButton* add = nullptr;
    QTRY_VERIFY((add = w.findChild<QToolButton*>(QStringLiteral("porchAddSlope"))) != nullptr);
    const auto steps = m.history().undoCount();
    bool offered = false;
    QString told;
    whenDialog(&w, QStringLiteral("slopeDialog"), [&](QDialog* dialog) {
      auto* side = dialog->findChild<QComboBox*>(QStringLiteral("slopeSide"));
      auto* gradient = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("slopeGradient"));
      auto* rails = dialog->findChild<QComboBox*>(QStringLiteral("slopeRails"));
      auto* high = dialog->findChild<QCheckBox*>(QStringLiteral("slopePostHigh"));
      auto* slip = dialog->findChild<QComboBox*>(QStringLiteral("slopeNonSlip"));
      offered = side && gradient && std::abs(gradient->value() - 12.0) < 1e-6 && rails && high && slip;
      if (!offered) {
        dialog->reject();
        return;
      }
      side->setCurrentIndex(side->findData(QStringLiteral("left")));
      rails->setCurrentIndex(rails->findData(QStringLiteral("outer")));
      slip->setCurrentIndex(slip->findData(1));
      high->setChecked(true);
      whenDialog(&w, QStringLiteral("slopeResult"), [&](QDialog* box) {
        told = static_cast<QMessageBox*>(box)->text();
        box->accept();
      });
      dialog->accept();
    });
    add->click();
    QTRY_VERIFY2(!told.isEmpty(), qPrintable(w.lastError() + stuck));
    QVERIFY2(offered, qPrintable(stuck));
    QVERIFY2(told.contains(QStringLiteral("1/12")), qPrintable(told));
    QVERIFY2(told.contains(QStringLiteral("建築面積：主屋の屋根の下")), qPrintable(told));
    QVERIFY2(told.contains(QStringLiteral("令26条")), qPrintable(told));
    QCOMPARE(m.history().undoCount(), steps + 1);
    std::optional<doc::PorchInfo> slope;
    for (const auto& p : doc::porchesIn(m.document()))
      if (p.slope()) slope = p;
    QVERIFY(slope.has_value());
    QCOMPARE(slope->spec.posts.size(), std::size_t(1));
    QCOMPARE(slope->spec.rails, std::string("outer"));
    QVERIFY(!slope->roof.empty());
    // The slope picked: 「スロープを直す...」 is offered; undo takes it away.
    w.setSelection({slope->id});
    QToolButton* change = nullptr;
    QTRY_VERIFY((change = w.findChild<QToolButton*>(QStringLiteral("porchChange"))) != nullptr);
    QCOMPARE(change->text(), QStringLiteral("スロープを直す..."));
    QVERIFY(m.undo());
    QCOMPARE(doc::porchesIn(m.document()).size(), std::size_t(1));
    QVERIFY2(stuck.isEmpty(), qPrintable(stuck));
    w.close();
  }
};

QTEST_MAIN(PorchGui)
#include "test_porch_gui.moc"
