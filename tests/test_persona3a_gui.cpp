// Lane persona3a (docs/lanes/persona3a.md): a balcony's 防水・排水 typed in its properties (kept when it is made again);
// the door and window schedule's 「今の符号を固定する」 keeps the marks (one undo step).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;
class Persona3aGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void balconyWaterproofingAndFixedMarks() {
    app::MainWindow w;
    w.resize(1280, 860);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120},
                                          {"height", 2800}, {"base", 3000}, {"type", "exterior_siding"}});
    const std::string south = walls.at("ids")[0];
    const json balcony = ok("create_balcony", {{"host", south}, {"at", {4000, -1000}}, {"top", 3000}});
    QVERIFY(balcony.contains("id"));
    w.setSelection({balcony.at("id").get<std::string>()});
    QApplication::processEvents();
    auto* waterproof = w.findChild<QLineEdit*>(QStringLiteral("balcony_waterproof"));
    QVERIFY(waterproof);
    QVERIFY(w.findChild<QLineEdit*>(QStringLiteral("balcony_drain")));
    waterproof->setText(QStringLiteral("FRP防水 2層"));
    emit waterproof->editingFinished();
    doc::ObjectId made;
    QTRY_VERIFY([&] {
      for (const doc::Object& o : m.document().objects())
        if (o.attributes.count("kind") && o.attributes.at("kind") == "balcony") made = o.id;
      const auto spec = m.balconySpec(made);
      return spec && spec->waterproof == "FRP防水 2層";
    }());
    // the panel is made again for the balcony made again: its fields found anew
    QLineEdit* drain = nullptr;
    QTRY_VERIFY((drain = w.findChild<QLineEdit*>(QStringLiteral("balcony_drain"))) != nullptr &&
                drain->text().isEmpty() && w.findChild<QLineEdit*>(QStringLiteral("balcony_waterproof")) &&
                w.findChild<QLineEdit*>(QStringLiteral("balcony_waterproof"))->text() == QStringLiteral("FRP防水 2層"));
    drain->setText(QStringLiteral("ドレン・オーバーフロー管"));
    emit drain->editingFinished();
    QTRY_VERIFY([&] {
      for (const doc::Object& o : m.document().objects())
        if (o.attributes.count("kind") && o.attributes.at("kind") == "balcony") made = o.id;
      const auto spec = m.balconySpec(made);
      return spec && spec->drain == "ドレン・オーバーフロー管" && spec->waterproof == "FRP防水 2層";
    }());

    // The schedule's button fixes the marks (one undo step).
    std::string north;  // the wall along y 6000
    for (const auto& id : walls.at("ids")) {
      const doc::Object* o = m.document().find(id.get<std::string>());
      const Bnd_Box box = o ? m.document().worldBounds(*o) : Bnd_Box();
      if (!box.IsVoid() && box.CornerMin().Y() > 5000 && box.CornerMax().X() - box.CornerMin().X() > 7000) north = id;
    }
    QVERIFY(!north.empty());
    ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {1500, 6060, 3900}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
    ok("set_opening_fittings", {{"host", north}, {"fitting", {{"type", "sliding_double"}}}});
    const auto undoBefore = m.history().undoCount();
    bool pressed = false;
    QTimer::singleShot(300, &w, [&] {
      auto* dialog = w.findChild<QDialog*>(QStringLiteral("schedulesDialog"));
      if (!dialog) return;
      auto* fix = dialog->findChild<QPushButton*>(QStringLiteral("fixOpeningMarks"));
      if (!fix) {
        dialog->reject();
        return;
      }
      pressed = fix->text() == QStringLiteral("今の符号を固定する");
      fix->click();
    });
    auto* action = w.findChild<QAction*>(QStringLiteral("schedulesAction"));
    QVERIFY(action);
    action->trigger();
    QVERIFY(pressed);
    QCOMPARE(m.history().undoCount(), undoBefore + 1);
    const auto schedule = doc::openingSchedule(m.document());
    QCOMPARE(schedule.rows.size(), std::size_t(1));
    QVERIFY(schedule.rows.front().fixedMark);
    QCOMPARE(QString::fromStdString(schedule.rows.front().mark), QStringLiteral("AW1"));
  }
};
QTEST_MAIN(Persona3aGui)
#include "test_persona3a_gui.moc"
