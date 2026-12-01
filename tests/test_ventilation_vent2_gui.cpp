// docs/lanes/vent2.md: 告示273号 (this room only) and 令第20条の3's kitchen / other chosen in the room's properties:
// one undo step each, and the comparisons follow.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
using namespace sbr;
using json = nlohmann::json;
class VentilationVent2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void chosenInTheRoomsProperties() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    const std::string living = ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}})["id"];
    const std::string other = ok("create_room", {{"at", {6000, 3000}}, {"name", "寝室"}})["id"];
    for (const std::string& id : {living, other}) {
      ok("set_room_daylight", {{"id", id}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
      ok("set_room_ventilation", {{"id", id}, {"fan_unit", "24時間換気"}});
    }
    const auto stored = [&m](const std::string& id) {
      return json::parse(m.document().find(id)->attributes.at("room_daylight"));
    };
    const auto mechanical = [&ok](const std::string& name) {
      const json inputs = ok("room_opening_inputs", json::object());
      for (const json& r : inputs["rooms"])
        if (r["name"] == name) return r["mechanical_comparison"]["state"].get<std::string>();
      return std::string();
    };
    w.setSelection({living});
    QApplication::processEvents();
    auto* route = w.findChild<QComboBox*>(QStringLiteral("roomHchoRoute"));
    auto* area = w.findChild<QDoubleSpinBox*>(QStringLiteral("roomHchoOpenArea"));
    QVERIFY(route && area);
    QCOMPARE(route->currentIndex(), 0);
    QVERIFY(!area->isEnabled());  // only for 第2二・三
    const auto steps = m.history().undoCount();
    route->setCurrentIndex(route->findData(QStringLiteral("n2_2")));
    emit route->activated(route->currentIndex());
    QTRY_COMPARE(QString::fromStdString(stored(living).value("hcho_route", std::string())), QStringLiteral("n2_2"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(!stored(other).contains("hcho_route"));  // this room only
    QVERIFY2(w.statusText().contains(QStringLiteral("告示273号")), qPrintable(w.statusText()));
    QCOMPARE(QString::fromStdString(mechanical("居間")), QStringLiteral("未入力"));
    // The panel is built again: the area is now open. 24 m² × 15/10000 = 0.036 m².
    w.setSelection({other});
    QApplication::processEvents();
    w.setSelection({living});
    QApplication::processEvents();
    area = w.findChild<QDoubleSpinBox*>(QStringLiteral("roomHchoOpenArea"));
    QVERIFY(area && area->isEnabled());
    area->setValue(0.04);
    emit area->editingFinished();
    QTRY_COMPARE(stored(living).value("hcho_open_m2", 0.0), 0.04);
    QCOMPARE(QString::fromStdString(mechanical("居間")), QStringLiteral("対象外"));
    // Undo takes it back.
    m.undo();
    QVERIFY(!stored(living).contains("hcho_open_m2"));
    // 令第20条の3: the kitchen / other choice.
    w.setSelection({other});
    QApplication::processEvents();
    auto* fire = w.findChild<QComboBox*>(QStringLiteral("roomFireRoom"));
    QVERIFY(fire);
    fire->setCurrentIndex(fire->findData(QStringLiteral("kitchen")));
    emit fire->activated(fire->currentIndex());
    QTRY_COMPARE(QString::fromStdString(stored(other).value("fire_room", std::string())), QStringLiteral("kitchen"));
    QVERIFY(!stored(living).contains("fire_room"));
    const json inputs = ok("room_opening_inputs", json::object());
    bool kitchen = false;
    for (const json& r : inputs["rooms"])
      if (r["name"] == "寝室") kitchen = r["kitchen"].get<bool>();
    QVERIFY(kitchen);
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-vent2-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(VentilationVent2Gui)
#include "test_ventilation_vent2_gui.moc"
