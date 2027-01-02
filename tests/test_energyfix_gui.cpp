// Lane energyfix (docs/lanes/energyfix.md, 1): the handling of a 排煙上の無窓居室 given on the room's properties: the choice
// with its source, one undo step, the same as set_room_smoke; a choice without a source is not kept.
#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QStandardPaths>
#include <QTest>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "sbr/api/CommandApi.h"

using namespace sbr;
using json = nlohmann::json;

class EnergyFixGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void smokeHandlingOnTheRoom() {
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
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {0, 4550}, {6370, 4550}, {6370, 0}, {0, 0}}}, {"type", "exterior_siding"},
                       {"thickness", 120}, {"base", 0}, {"height", 2700}});
    const std::string room = ok("create_room", {{"at", {3000, 2000}}, {"base", 0}, {"name", "居間"}})["id"];
    ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}, {"ventilation", "window"}});
    ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});  // no opening: 無窓
    w.setSelection({room});
    QTRY_VERIFY(w.findChild<QComboBox*>(QStringLiteral("roomSmokeHandling")));
    auto* how = w.findChild<QComboBox*>(QStringLiteral("roomSmokeHandling"));
    QVERIFY(how->currentData().toString().isEmpty());
    const auto steps = m.history().undoCount();
    // Chosen without a source: nothing kept yet.
    how->setCurrentIndex(how->findData(QStringLiteral("equipment")));
    emit how->activated(how->currentIndex());
    QTest::qWait(300);  // the panel may be made again meanwhile: the choice stays on it
    QCOMPARE(m.history().undoCount(), steps);
    QCOMPARE(w.findChild<QComboBox*>(QStringLiteral("roomSmokeHandling"))->currentData().toString(), QStringLiteral("equipment"));
    auto* source = w.findChild<QLineEdit*>(QStringLiteral("roomSmokeSource"));
    QVERIFY(source);
    source->setText(QStringLiteral("確認用"));
    emit source->editingFinished();
    QTRY_COMPARE(m.history().undoCount(), steps + 1);
    const json rooms = ok("smoke_windowless_rooms", json::object());
    QCOMPARE(rooms.at("rooms")[0].at("handling_given").get<bool>(), true);
    QVERIFY(rooms.at("rooms")[0].at("handling").get<std::string>().find("確認用") != std::string::npos);
    // Back to 未入力.
    QTRY_VERIFY(w.findChild<QComboBox*>(QStringLiteral("roomSmokeHandling")) &&
                w.findChild<QComboBox*>(QStringLiteral("roomSmokeHandling"))->currentData().toString() == QStringLiteral("equipment"));
    how = w.findChild<QComboBox*>(QStringLiteral("roomSmokeHandling"));
    how->setCurrentIndex(0);
    emit how->activated(0);
    QTRY_COMPARE(m.history().undoCount(), steps + 2);
    QCOMPARE(ok("smoke_windowless_rooms", json::object()).at("rooms")[0].at("handling_given").get<bool>(), false);
  }
};
QTEST_MAIN(EnergyFixGui)
#include "test_energyfix_gui.moc"
