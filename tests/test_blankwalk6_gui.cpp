// Lane blankwalk6 (docs/lanes/blankwalk6.md): the third walk by the screen alone: devices taken by a click on their symbol, the 根拠 of
// several rooms at once, the section of a frame's members in the attributes; and the map's tiles fetched only after a yes, asked once for
// each file (docs/406 その 48). Nothing here goes to the network. Every figure is made up for the test.
#include <QtTest/QtTest>
#include <QCoreApplication>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "VicinityMapFetcher.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VicinityMap.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
json run(app::MainWindow& w, const std::string& command, json args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
void shown(app::MainWindow& w) {
  w.resize(1600, 950);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
}
// A storey of 8 x 6 m with two rooms.
std::pair<std::string, std::string> rooms(app::MainWindow& w) {
  run(w, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  run(w, "create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 500}});
  run(w, "create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"type", "interior_board"}, {"height", 2900}, {"base", 500}});
  return {run(w, "create_room", {{"at", {2000, 3000}}, {"base", 500}, {"name", "寝室"}}).at("id"), run(w, "create_room", {{"at", {6000, 3000}}, {"base", 500}, {"name", "書斎"}}).at("id")};
}
bool row(app::MainWindow& w, int stage, const QString& title) {
  w.showPermitWorkflow();
  auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  if (phases->currentRow() == stage - 1) phases->setCurrentRow(stage == 1 ? 1 : 0);
  phases->setCurrentRow(stage - 1);
  auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  for (int i = 0; i < 300 && !(checks->topLevelItemCount() > 0 && checks->isEnabled()); ++i) QTest::qWait(100);
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0).startsWith(title)) {
      checks->setCurrentItem(checks->topLevelItem(i));
      return true;
    }
  return false;
}
}  // namespace

class BlankWalk6Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("sbr-blankwalk6-test"));
    QCoreApplication::setApplicationName(QStringLiteral("sbr-blankwalk6-test"));
    QSettings().clear();
    qputenv("SBR_AI_BRIDGE_NAME", QByteArray("sbr-blankwalk6-test-") + QByteArray::number(QCoreApplication::applicationPid()));
  }
  void cleanupTestCase() { QSettings().clear(); }

  // On a 感知器's symbol, off its middle point: the 感知器; beside it: the room.
  void aDeviceIsTakenByItsSymbol() {
    app::MainWindow w;
    shown(w);
    const auto [bed, study] = rooms(w);
    const std::string vent = run(w, "place_device", {{"kind", "exhaust_fan"}, {"position", {2600, 4200, 2700}}, {"airflow", {1, 0}}}).at("id");
    w.showFloorPlan(500, QStringLiteral("1FL"));
    w.activateTool(app::MainWindow::ToolId::Select);
    run(w, "set_view", {{"view", "fit"}});
    w.viewport().syncNow();
    QTest::qWait(200);
    const auto at = [&](double x, double y) -> std::optional<doc::ObjectId> {
      w.setSelection({});
      run(w, "ui_view_click", {{"points", {{x, y, 1500}}}});
      QTest::qWait(400);
      if (w.selection().size() != 1) return std::nullopt;
      return w.selection().front();
    };
    for (const auto& [dx, dy] : {std::pair{60.0, 40.0}, {-60.0, -40.0}}) {
      const auto hit = at(2600 + dx, 4200 + dy);
      QVERIFY2(hit && *hit == vent, qPrintable(QStringLiteral("%1 %2 %3 cut %4").arg(dx).arg(dy).arg(hit ? QString::fromStdString(w.modeler().document().find(*hit)->name) : QStringLiteral("none")).arg(w.viewport().planCut().value_or(-1))));
    }
    QVERIFY(at(1200, 1500) == bed);
    // a second one at the very place: one click the one, a click again the other
    const std::string stove = run(w, "place_device", {{"kind", "cooking_appliance"}, {"position", {2600, 4200, 1400}}, {"note", "ガスこんろ 都市ガス 10.78kW"}, {"airflow", {1, 0}}}).at("id");
    w.viewport().syncNow();
    const auto one = at(2620, 4210);
    QVERIFY(one && (*one == vent || *one == stove));
    run(w, "ui_view_click", {{"points", {{2620, 4210, 1500}}}});
    QTest::qWait(600);  // (not a double click)
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{*one == vent ? stove : vent});
    // one put in the outer wall: its symbol before the wall; the wall itself a little along
    const std::string inlet = run(w, "place_device", {{"kind", "supply_vent"}, {"position", {0, 3000, 2500}}, {"airflow", {1, 0}}}).at("id");
    w.viewport().syncNow();
    const auto put = at(20, 3000), wall = at(0, 1200);
    QVERIFY(put && *put == inlet);
    QVERIFY(!wall || *wall != inlet);
  }

  // Several rooms: the 根拠 in one line for all of them, one undo step, each one's other answers kept.
  void theBasisOfSeveralRooms() {
    app::MainWindow w;
    shown(w);
    const auto [bed, study] = rooms(w);
    run(w, "set_room_ventilation", {{"id", bed}, {"method", "type3"}});
    w.setSelection({bed, study});
    QTest::qWait(100);
    auto* basis = w.findChild<QLineEdit*>(QStringLiteral("rooms_vent_capacity_basis"));
    QVERIFY(basis);
    const auto steps = w.modeler().history().undoCount();
    basis->setText(QStringLiteral("ダクトの無い壁付けの換気扇"));
    emit basis->editingFinished();
    QTest::qWait(200);
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
    for (const auto& r : doc::roomSchedule(w.modeler().document()).rows) QCOMPARE(QString::fromStdString(r.ventCapacityBasis), QStringLiteral("ダクトの無い壁付けの換気扇"));
    const auto kept = json::parse(w.modeler().document().find(bed)->attributes.at("room_daylight"));
    QCOMPARE(QString::fromStdString(kept.value("vent_method", std::string())), QStringLiteral("type3"));
  }

  // No finish written in any room: the row says so and chooses the rooms, not an empty table.
  void theMaterialsStartAtTheRooms() {
    app::MainWindow w;
    shown(w);
    const auto [bed, study] = rooms(w);
    QVERIFY(row(w, 4, QStringLiteral("内装材のホルムアルデヒドの区分")));
    auto* go = w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY2(go->text().contains(QStringLiteral("仕上げの無い室を選ぶ（2 室）")), qPrintable(go->text()));
    go->click();
    QTest::qWait(200);
    QCOMPARE(w.selection().size(), std::size_t(2));
    run(w, "set_room_finish", {{"id", bed}, {"floor", "フローリング"}});
    QVERIFY(row(w, 4, QStringLiteral("内装材のホルムアルデヒドの区分")));
    QVERIFY2(go->text().contains(QStringLiteral("内装材の区分を入力")), qPrintable(go->text()));
  }

  // A frame's member: 断面を変える in the attributes opens the window the right-click menu had.
  void theSectionOfAFramesMemberIsInTheAttributes() {
    app::MainWindow w;
    shown(w);
    run(w, "generate_frame", {{"inputs", {{"x_bays", 2}, {"y_bays", 2}}}, {"preview", false}, {"expected_revision", w.modeler().history().revision()}});
    std::vector<doc::ObjectId> beams;
    for (const doc::Object& o : w.modeler().document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "floor_beam" && o.attributes.count("frame_key") && beams.size() < 2) beams.push_back(o.id);
    if (beams.empty())
      for (const doc::Object& o : w.modeler().document().objects())
        if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "column" && o.attributes.count("frame_key") && beams.size() < 2) beams.push_back(o.id);
    QCOMPARE(beams.size(), std::size_t(2));
    w.setSelection(beams);
    QTest::qWait(100);
    auto* change = w.findChild<QPushButton*>(QStringLiteral("frameMemberSectionChange"));
    QVERIFY(change);
    bool opened = false;
    QTimer::singleShot(600, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      opened = d && d->objectName() == QLatin1String("frameMemberSectionDialog");
      if (d) d->reject();
    });
    change->click();
    QTRY_VERIFY_WITH_TIMEOUT(opened, 5000);
  }

  // The map's tiles: asked once; a no keeps the map 未入力 and is not asked again but for the map's own button; a yes is this file's alone,
  // and goes with the model when it is given a file. Tiles at hand, or nobody at the screen: no question.
  void theMapIsFetchedOnlyAfterAYes() {
    QTemporaryDir cache, folder;
    qputenv("SBR_TILE_CACHE", cache.path().toLocal8Bit());
    qunsetenv("SBR_TILES_OFFLINE");
    qunsetenv("SBR_UNATTENDED");
    app::MainWindow w;
    shown(w);
    const doc::VicinityMap map{35.0, 135.0, 16, "pale"};
    QVERIFY(w.modeler().setVicinityMap(map.lat, map.lon, map.zoom, map.layer));
    int asked = 0;
    QString words;
    const auto answer = [&](bool yes) {
      QTimer::singleShot(200, &w, [&, yes] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (!box || box->objectName() != QLatin1String("vicinityFetchConfirm")) return;
        ++asked;
        words = box->text();
        for (auto* b : box->buttons())
          if (b->text().startsWith(yes ? QStringLiteral("地図を取る") : QStringLiteral("取らない"))) return b->click();
      });
    };
    answer(false);
    QVERIFY(!w.askForMapTiles(map, false));
    QCOMPARE(asked, 1);
    QVERIFY2(words.contains(QStringLiteral("国土地理院")) && words.contains(QStringLiteral("敷地の場所")) && words.contains(QStringLiteral("未入力")), qPrintable(words));
    QVERIFY(!w.askForMapTiles(map, false));  // not again
    QCOMPARE(asked, 1);
    QString message;
    QVERIFY(!app::fetchVicinityPicture(map, &message));  // without a yes the cache alone
    QVERIFY2(message.contains(QStringLiteral("取得 0")) && message.contains(QStringLiteral("取りに行っていません")), qPrintable(message));
    answer(true);
    QVERIFY(w.askForMapTiles(map, true));  // pressed for the map itself
    QCOMPARE(asked, 2);
    QVERIFY(w.askForMapTiles(map, false));
    QCOMPARE(asked, 2);
    // Lane base523: the yes was for that place. A last digit more or less is the same one, a zoom or another kind of map too.
    for (const auto& [lat, lon] : {std::pair{35.00001, 135.0}, {35.0, 134.99999}, {34.99995, 135.00005}})
      QVERIFY(w.askForMapTiles({lat, lon, 17, "std"}, true));
    QCOMPARE(asked, 2);
    const QString first = folder.filePath(QStringLiteral("a.sbr"));
    QVERIFY(w.saveFile(first));
    QVERIFY(w.mapTilesAnswer().value_or(false));
    const QStringList kept = QSettings().value(QStringLiteral("vicinity/fetchAllowed")).toStringList();
    QCOMPARE(kept.size(), 1);
    QVERIFY(!kept.front().contains(QStringLiteral("a.sbr")) && !kept.front().contains(QStringLiteral("35.0")));
    const auto move = [&](double lat) { run(w, "set_vicinity_map", {{"lat", lat}, {"lon", 135.0}}); };
    move(35.00001);
    QVERIFY(w.mapTilesAnswer().value_or(false));
    move(35.001);  // 110 m: an AI moved it: nothing goes out until the person says so again
    QVERIFY(!w.mapTilesAnswer());
    answer(false);
    QVERIFY(!w.askForMapTiles({35.001, 135.0, 16, "pale"}, false));
    QCOMPARE(asked, 3);
    QVERIFY2(words.contains(QStringLiteral("敷地の場所が変わりました")), qPrintable(words));
    move(35.0);  // the last answer is the one that holds
    QVERIFY(!w.mapTilesAnswer().value_or(true));
    answer(true);
    QVERIFY(w.askForMapTiles(map, true));
    QCOMPARE(asked, 4);
    QVERIFY(w.mapTilesAnswer().value_or(false));
    QVERIFY(w.saveFile(folder.filePath(QStringLiteral("b.sbr"))));  // another file: its own question
    QVERIFY(!w.mapTilesAnswer());
    qputenv("SBR_UNATTENDED", "1");
    QVERIFY(!w.askForMapTiles(map, false));
    QVERIFY(!w.mapTilesAnswer());
    qunsetenv("SBR_UNATTENDED");
    QCOMPARE(asked, 4);
    for (const auto& t : doc::vicinityTiles(map).tiles) {
      const QString dir = QStringLiteral("%1/pale/%2/%3").arg(cache.path()).arg(t.z).arg(t.x);
      QVERIFY(QDir().mkpath(dir));
      QImage tile(256, 256, QImage::Format_RGB32);
      tile.fill(QColor(200, 220, 200));
      QVERIFY(tile.save(QStringLiteral("%1/%2.png").arg(dir).arg(t.y)));
    }
    QVERIFY(!app::vicinityTilesWanted(map));
    QVERIFY(!w.askForMapTiles(map, true));
    QCOMPARE(asked, 4);
    QVERIFY(app::fetchVicinityPicture(map));
    qunsetenv("SBR_TILE_CACHE");
  }

  // Lane codereview21: an AI works the window (ui_trigger, ui_click, ui_key): the question is the person's alone.
  void anAiCannotAnswerForThePerson() {
    QTemporaryDir cache;
    qputenv("SBR_TILE_CACHE", cache.path().toLocal8Bit());
    qunsetenv("SBR_TILES_OFFLINE");
    qunsetenv("SBR_UNATTENDED");
    app::MainWindow w;
    shown(w);
    w.aiBridge()->setDebugMode(true);
    const doc::VicinityMap map{35.0, 135.0, 16, "pale"};
    for (const auto& [command, args] : {std::pair<const char*, json>{"ui_click", {{"widget", "地図を取る"}}}, {"ui_click", {{"widget", "#1"}}}, {"ui_click", {{"widget", "#2"}}},
                                        {"ui_key", {{"widget", "地図を取る"}, {"key", "Space"}}}, {"ui_key", {{"key", "Tab"}}}}) {
      bool asked = false, pressed = false;
      QTimer::singleShot(200, &w, [&, command = command, args = args] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        asked = box && box->objectName() == QLatin1String("vicinityFetchConfirm");
        if (!asked) return;
        pressed = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump())).value("ok", false);
        QTimer::singleShot(300, box, [box] { box->reject(); });  // (the person: no)
      });
      QVERIFY2(!w.askForMapTiles(map, true), command);
      QVERIFY(asked);
      QVERIFY2(!pressed, command);
      QVERIFY(!w.mapTilesAnswer().value_or(false));
    }
    qunsetenv("SBR_TILE_CACHE");
  }

  // Lane codereview21: a work without a file taken back is not the one the yes was given for.
  void aYesIsNotForAnotherWorkWithoutAFile() {
    QTemporaryDir recovery, cache;
    qputenv("SBR_RECOVERY_DIR", recovery.path().toUtf8());
    qputenv("SBR_TILE_CACHE", cache.path().toLocal8Bit());
    qunsetenv("SBR_TILES_OFFLINE");
    qunsetenv("SBR_UNATTENDED");
    app::MainWindow w;
    shown(w);
    run(w, "create_box", {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
    const QString kept = recovery.filePath(QStringLiteral("other.sbr"));
    QVERIFY(doc::saveDocument(w.modeler().document(), kept.toStdString()));
    QTimer::singleShot(200, &w, [] {
      if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
        for (auto* b : box->buttons())
          if (b->text().startsWith(QStringLiteral("地図を取る"))) return b->click();
    });
    const doc::VicinityMap place{35.0, 135.0, 16, "pale"};
    QVERIFY(w.askForMapTiles(place, true));
    QVERIFY(w.mapTilesAnswer(place).value_or(false));
    QVERIFY(w.recover({kept, QString(), QDateTime::currentDateTime()}));
    QVERIFY(!w.mapTilesAnswer(place));
    qunsetenv("SBR_RECOVERY_DIR");
    qunsetenv("SBR_TILE_CACHE");
  }
};

QTEST_MAIN(BlankWalk6Gui)
#include "test_blankwalk6_gui.moc"
