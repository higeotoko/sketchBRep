// A2-3 (docs/lanes/vent.md): the kind, air pressure (告示274号 第1 三) and capacity (第1 一) of a room's mechanical
// ventilation chosen in its properties: one undo step, given to every room of its ventilation unit.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QLineEdit>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
using namespace sbr;
using json = nlohmann::json;
class VentilationBasisGui : public QObject {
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
    const std::string bedroom = ok("create_room", {{"at", {6000, 3000}}, {"name", "寝室"}})["id"];
    for (const std::string& id : {living, bedroom}) {
      ok("set_room_daylight", {{"id", id}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
      ok("set_room_ventilation", {{"id", id}, {"fan_unit", "24時間換気"}});
    }
    const auto stored = [&m](const std::string& id) {
      return json::parse(m.document().find(id)->attributes.at("room_daylight"));
    };
    w.setSelection({living});
    QApplication::processEvents();
    auto* method = w.findChild<QComboBox*>(QStringLiteral("roomVentMethod"));
    QVERIFY(method);
    QCOMPARE(method->currentIndex(), 0);  // 未入力
    const auto steps = m.history().undoCount();
    method->setCurrentIndex(method->findData(QStringLiteral("type3")));
    emit method->activated(method->currentIndex());
    QTRY_COMPARE(QString::fromStdString(stored(bedroom).value("vent_method", std::string())), QStringLiteral("type3"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(w.statusText().contains(QStringLiteral("換気の方式")), qPrintable(w.statusText()));
    // The panel is built again after each change: find the widgets anew.
    w.setSelection({bedroom});
    QApplication::processEvents();
    QCOMPARE(w.findChild<QComboBox*>(QStringLiteral("roomVentMethod"))->currentData().toString(), QStringLiteral("type3"));
    auto* pressure = w.findChild<QComboBox*>(QStringLiteral("roomVentPressure"));
    QVERIFY(pressure);
    pressure->setCurrentIndex(pressure->findData(QStringLiteral("airtight")));
    emit pressure->activated(pressure->currentIndex());
    QTRY_COMPARE(QString::fromStdString(stored(living).value("vent_pressure", std::string())), QStringLiteral("airtight"));
    w.setSelection({living});
    QApplication::processEvents();
    auto* capacity = w.findChild<QComboBox*>(QStringLiteral("roomVentCapacity"));
    auto* basis = w.findChild<QLineEdit*>(QStringLiteral("roomVentCapacityBasis"));
    QVERIFY(capacity && basis);
    capacity->setCurrentIndex(capacity->findData(QStringLiteral("obvious")));
    basis->setText(QStringLiteral("ダクトの無い壁付けの換気扇"));
    emit basis->editingFinished();
    QTRY_COMPARE(QString::fromStdString(stored(bedroom).value("vent_capacity_basis", std::string())),
                 QStringLiteral("ダクトの無い壁付けの換気扇"));
    QCOMPARE(QString::fromStdString(stored(bedroom).value("vent_capacity", std::string())), QStringLiteral("obvious"));
    // The method and the airflow name stay.
    QCOMPARE(QString::fromStdString(stored(living).value("vent_method", std::string())), QStringLiteral("type3"));
    QCOMPARE(QString::fromStdString(stored(living).value("fan_unit", std::string())), QStringLiteral("24時間換気"));
    // The three rows of stage 3 are filled.
    int filled = 0;
    const json checks = ok("permit_checks", {{"stage", 3}});
    for (const json& r : checks["rows"]) {
      const std::string item = r["item"];
      if (item == "機械換気の方式" || item == "居室の空気圧（天井裏等）" || item == "給気・排気能力の確かめ方")
        filled += r["state"] == "入力済み";
    }
    QCOMPARE(filled, 3);
  }
};
QTEST_MAIN(VentilationBasisGui)
#include "test_ventilation_basis_gui.moc"
