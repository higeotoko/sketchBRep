// Lane doma (docs/lanes/doma.md): 土間にする on the screen: ツール › 基礎 › 土間にする with a rectangle drawn on the floor
// selected (a part of the room), and the room's properties (土間にする / 作り直す / 外す).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QStandardPaths>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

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
    *said += QStringLiteral("stuck: ") + modal->objectName() + QStringLiteral(" / ") + modal->windowTitle() + QStringLiteral(" / ") +
             QString::fromLatin1(modal->metaObject()->className()) + QStringLiteral("; ");
    if (auto* dialog = qobject_cast<QDialog*>(modal)) dialog->reject();
    else modal->close();
    *ticks = 0;
  });
  timer->start(200);
}
}  // namespace

class EarthFloorGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aPartOfARoomFromARectangleThenTheRoomsProperties() {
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
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    const std::string frame = f.at("frame"), level = f.at("levels").at("first_fl");
    double fl = 0;
    for (const auto& l : m.levels())
      if (l.id == level) fl = l.elevation;
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                       {"height", 2400}, {"base", fl}});
    ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}});
    ok("generate_foundation", {{"inputs", {{"frame", frame}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const std::string room = ok("create_room", {{"at", {2 * M, 2 * M}}, {"base", fl}, {"name", "玄関ホール"}}).at("id");
    geom::SketchPlane plane;
    plane.origin = gp_Pnt(4 * M, 0, fl);
    const auto rect = m.createRectangle(plane, 2 * M, 2 * M);
    QVERIFY(rect);

    // 1. The rectangle selected, ツール › 基礎 › 土間にする: the part is offered and chosen, -180 and 150 shown.
    auto* action = w.findChild<QAction*>(QStringLiteral("earthFloorAction"));
    QVERIFY(action);
    w.setSelection({*rect});
    const auto steps = m.history().undoCount();
    bool offered = false;
    QString told;
    whenDialog(&w, QStringLiteral("earthFloorDialog"), [&](QDialog* dialog) {
      auto* part = dialog->findChild<QRadioButton*>(QStringLiteral("earthFloorPart"));
      auto* offset = dialog->findChild<QLineEdit*>(QStringLiteral("earthFloorOffset"));
      auto* thickness = dialog->findChild<QLineEdit*>(QStringLiteral("earthFloorThickness"));
      offered = part && part->isEnabled() && part->isChecked() && offset && offset->text() == QStringLiteral("-180") && thickness &&
                thickness->text() == QStringLiteral("150");
      if (auto* finish = dialog->findChild<QLineEdit*>(QStringLiteral("earthFloorFinish"))) finish->setText(QStringLiteral("磁器質タイル 300角"));  // lane housefix2
      whenDialog(&w, QStringLiteral("earthFloorResult"), [&](QDialog* box) {
        told = static_cast<QMessageBox*>(box)->text();
        box->accept();
      });
      dialog->accept();
    });
    action->trigger();
    QVERIFY2(offered, qPrintable(w.lastError() + stuck));
    QVERIFY2(told.contains(QStringLiteral("の一部を土間（FL−180）にしました")), qPrintable(told + w.lastError() + stuck));
    QVERIFY2(told.contains(QStringLiteral("上がり框 2 本")), qPrintable(told));
    QCOMPARE(m.history().undoCount(), steps + 1);  // one step, the rectangle gone with it
    QVERIFY(!m.document().find(*rect));
    auto floors = doc::earthFloorsIn(m.document());
    QCOMPARE(floors.size(), std::size_t(1));
    QVERIFY(!floors[0].whole);
    QCOMPARE(floors[0].finish, std::string("磁器質タイル 300角"));
    QVERIFY(doc::earthFloorIssues(m.document()).empty());

    // 2. The room's properties say so and take it away.
    w.setSelection({room});
    QLabel* state = nullptr;
    QTRY_VERIFY((state = w.findChild<QLabel*>(QStringLiteral("roomEarthFloorState"))) != nullptr);
    QVERIFY2(state->text() == QStringLiteral("土間 FL−180（室の一部）"), qPrintable(state->text()));
    auto* remove = w.findChild<QPushButton*>(QStringLiteral("roomEarthFloorRemove"));
    QVERIFY(remove);
    remove->click();
    QTRY_VERIFY(doc::earthFloorsIn(m.document()).empty());

    // 3. 土間にする from the properties: the whole room.
    QPushButton* make = nullptr;
    QTRY_VERIFY((make = w.findChild<QPushButton*>(QStringLiteral("roomEarthFloorMake"))) != nullptr &&
                make->text() == QStringLiteral("土間にする..."));
    bool wholeChosen = false;
    whenDialog(&w, QStringLiteral("earthFloorDialog"), [&](QDialog* dialog) {
      auto* whole = dialog->findChild<QRadioButton*>(QStringLiteral("earthFloorWhole"));
      auto* part = dialog->findChild<QRadioButton*>(QStringLiteral("earthFloorPart"));
      wholeChosen = whole && whole->isChecked() && part && !part->isEnabled();
      dialog->findChild<QLineEdit*>(QStringLiteral("earthFloorOffset"))->setText(QStringLiteral("-150"));
      whenDialog(&w, QStringLiteral("earthFloorResult"), [&](QDialog* box) { box->accept(); });
      dialog->accept();
    });
    make->click();
    QTRY_COMPARE(doc::earthFloorsIn(m.document()).size(), std::size_t(1));
    QVERIFY2(wholeChosen, qPrintable(stuck));
    floors = doc::earthFloorsIn(m.document());
    QVERIFY(floors[0].whole);
    QCOMPARE(floors[0].floorOffset, -150.0);
    QCOMPARE(*doc::roomFinishOf(*m.document().find(room)).floorOffset, -150.0);
    QVERIFY2(stuck.isEmpty(), qPrintable(stuck));
    w.close();
  }
};

QTEST_MAIN(EarthFloorGui)
#include "test_earth_floor_gui.moc"
