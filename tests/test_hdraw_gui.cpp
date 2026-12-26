// Lane hdraw (docs/439) on the screen: a room that is not a 居室 put in 必要換気量の計算（全体） from its properties
// (「全体の換気の計算」): one undo step, this room only, and the table follows.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDateTime>
#include <QStandardPaths>
#include <algorithm>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/SheetNotes.h"
using namespace sbr;
using json = nlohmann::json;
class HdrawGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void wholeHouseVentilationFromTheRoomsProperties() {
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
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
    ok("create_wall", {{"points", {{5000, 0}, {5000, 6000}}}, {"thickness", 120}, {"height", 2800}});
    const std::string living = ok("create_room", {{"at", {2500, 3000}}, {"name", "居間"}})["id"];
    const std::string store = ok("create_room", {{"at", {6500, 3000}}, {"name", "納戸"}})["id"];
    for (const std::string& id : {living, store}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
    ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
    ok("set_room_ventilation", {{"id", living}, {"fan_m3h", 60}});
    const auto inTable = [&m](const std::string& name) {
      const auto t = doc::ventilationVolumeTable(m.document());
      return std::any_of(t.rows.begin(), t.rows.end(), [&](const auto& r) { return r.size() > 1 && r[1].find(name) != std::string::npos; });
    };
    QVERIFY(!inTable("納戸"));
    w.setSelection({store});
    QApplication::processEvents();
    auto* whole = w.findChild<QComboBox*>(QStringLiteral("roomWholeHouse"));
    QVERIFY(whole);
    QCOMPARE(whole->currentIndex(), 0);  // from the ventilation paths
    const auto steps = m.history().undoCount();
    whole->setCurrentIndex(whole->findData(QStringLiteral("include")));
    emit whole->activated(whole->currentIndex());
    QTRY_VERIFY(inTable("納戸"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(w.statusText().contains(QStringLiteral("全体の換気")), qPrintable(w.statusText()));
    QVERIFY(!json::parse(m.document().find(living)->attributes.at("room_daylight")).contains("whole_house"));  // this room only
    m.undo();
    QVERIFY(!inTable("納戸"));
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-hdraw-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(HdrawGui)
#include "test_hdraw_gui.moc"
