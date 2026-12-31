// docs/lanes/energy2.md (lane energy2): A3-5 the room's kind chosen in its properties (by default guessed from its name), and
// A3-3 what the model gives for ひさし・軒等 shown in the window's performance dialog.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QStandardPaths>
#include <QTimer>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;
class EnergyShadingRoomsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void roomKindChosenInTheProperties() {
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
    const std::string bath = ok("create_room", {{"at", {4000, 3000}}, {"name", "浴室"}})["id"];
    w.setSelection({bath});
    QApplication::processEvents();
    auto* kind = w.findChild<QComboBox*>(QStringLiteral("roomKind"));
    QVERIFY(kind);
    QCOMPARE(kind->currentIndex(), 0);  // not given: guessed
    QVERIFY2(kind->currentText().contains(QStringLiteral("浴室")), qPrintable(kind->currentText()));
    const auto steps = m.history().undoCount();
    kind->setCurrentIndex(kind->findData(QStringLiteral("washroom")));
    emit kind->activated(kind->currentIndex());
    QTRY_COMPARE(QString::fromStdString(doc::roomFinishOf(*m.document().find(bath)).kind), QStringLiteral("washroom"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    // The panel is built again: the choice shows; back to the guess.
    w.setSelection({bath});
    QApplication::processEvents();
    kind = w.findChild<QComboBox*>(QStringLiteral("roomKind"));
    QVERIFY(kind);
    QCOMPARE(kind->currentData().toString(), QStringLiteral("washroom"));
    kind->setCurrentIndex(0);
    emit kind->activated(0);
    QTRY_VERIFY(doc::roomFinishOf(*m.document().find(bath)).kind.empty());
  }
  void overhangShownInThePerformanceDialog() {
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
    const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
    const std::string south = walls[0];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
    ok("make_canopy", {{"host", south}, {"opening", 1}, {"depth", 600}});
    QString shown;
    sbr::test::whenWindow(0, &w, [&shown] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("openingOverhang"))) shown = label->text();
      dialog->reject();
    });
    w.showOpeningPerformanceDialog(south, 1);
    QVERIFY2(shown.contains(QStringLiteral("ひさし・軒等で満たす")), qPrintable(shown));
    QVERIFY2(shown.contains(QStringLiteral("D600")), qPrintable(shown));
  }
};
QTEST_MAIN(EnergyShadingRoomsGui)
#include "test_energy_shading_rooms_gui.moc"
