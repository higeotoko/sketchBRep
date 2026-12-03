// docs/lanes/kanabakari.md (A6-6) on the screen: File > 矩計図の設定 lists the outer walls; the walls selected in the 3D
// view come ticked, a row clicked selects its wall in the view, OK keeps the choice with the project (one undo step) and
// the drawing set then has one 矩計図 for each wall ticked.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
// One storey 6000 x 4000 with a gable roof; returns the walls' ids.
std::vector<std::string> makeHouse(doc::Modeler& m) {
  api::CommandApi api{m};
  const auto ok = [&api](const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
    return r.value("result", json());
  };
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  const json plan = {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}};
  const json walls = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 150},
                                        {"height", 2700}, {"base", 500}})["ids"];
  ok("create_roof", {{"outline", plan}, {"kind", "gable"}, {"height", 3200}, {"pitch", 4}, {"eave", 600}});
  std::vector<std::string> ids;
  for (const auto& id : walls) ids.push_back(id.get<std::string>());
  return ids;
}
}  // namespace

class KanabakariGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void wallsChosenOnTheScreen() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const auto walls = makeHouse(m);
    QCOMPARE(walls.size(), std::size_t(4));
    const auto candidates = doc::kanabakariCandidates(m.document());
    QCOMPARE(candidates.size(), std::size_t(4));
    QCOMPARE(doc::kanabakariCuts(m.document()).size(), std::size_t(1));
    auto* action = w.findChild<QAction*>(QStringLiteral("detailDrawingsAction"));
    QVERIFY(action);
    // The wall selected in the view before the window is opened comes ticked: the program's last choice of the four.
    const std::string picked = candidates.back().wall;
    const std::string other = candidates[1].wall;
    w.setSelection({picked});
    const auto steps = m.history().undoCount();
    bool seen = false;
    QString hintBefore, hintAfter;
    std::vector<doc::ObjectId> selectedOnClick;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("detailDrawingsDialog")) return;
      poll.stop();
      auto* on = dialog->findChild<QCheckBox*>(QStringLiteral("detailKanabakariOn"));
      auto* list = dialog->findChild<QListWidget*>(QStringLiteral("detailKanabakariWalls"));
      auto* hint = dialog->findChild<QLabel*>(QStringLiteral("detailKanabakariHint"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!on || !list || !hint || !buttons || list->count() != 4) {
        dialog->reject();
        return;
      }
      seen = on->isChecked();
      int ticked = 0;
      for (int i = 0; i < list->count(); ++i) {
        const bool is = list->item(i)->checkState() == Qt::Checked;
        ticked += is;
        if (is) seen = seen && list->item(i)->data(Qt::UserRole).toString().toStdString() == picked;
      }
      seen = seen && ticked == 1;
      hintBefore = hint->text();
      // A row clicked: that wall is selected in the view; ticked: a second 矩計図.
      list->setCurrentRow(1);
      selectedOnClick = w.selection();
      list->item(1)->setCheckState(Qt::Checked);
      hintAfter = hint->text();
      buttons->button(QDialogButtonBox::Ok)->click();
    });
    poll.start();
    action->trigger();
    QVERIFY(seen);
    QVERIFY2(hintBefore.contains(QStringLiteral("計 1 枚")), qPrintable(hintBefore));
    QVERIFY2(hintAfter.contains(QStringLiteral("計 2 枚")), qPrintable(hintAfter));
    QCOMPARE(selectedOnClick, (std::vector<doc::ObjectId>{other}));
    QCOMPARE(m.history().undoCount(), steps + 1);
    // Newly ticked walls in the list's order.
    QCOMPARE(doc::detailDrawingsOf(m.document()).kanabakariWalls, (std::vector<doc::ObjectId>{other, picked}));
    const auto set = doc::drawingSet(m.document(), {});
    QVERIFY(set.ok());
    QCOMPARE(std::count(set->names.begin(), set->names.end(), std::string("矩計図 1")), 1);
    QCOMPARE(std::count(set->names.begin(), set->names.end(), std::string("矩計図 2")), 1);
    QVERIFY(m.undo());
    QVERIFY(doc::detailDrawingsOf(m.document()).kanabakariWalls.empty());
    QCOMPARE(doc::kanabakariCuts(m.document()).size(), std::size_t(1));

    // Turned off on the screen: none in the set; one undo step.
    bool off = false;
    w.setSelection({});
    QTimer poll2;
    poll2.setInterval(20);
    connect(&poll2, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("detailDrawingsDialog")) return;
      poll2.stop();
      auto* on = dialog->findChild<QCheckBox*>(QStringLiteral("detailKanabakariOn"));
      auto* list = dialog->findChild<QListWidget*>(QStringLiteral("detailKanabakariWalls"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!on || !list || !buttons) {
        dialog->reject();
        return;
      }
      on->setChecked(false);
      off = !list->isEnabled();
      buttons->button(QDialogButtonBox::Ok)->click();
    });
    poll2.start();
    action->trigger();
    QVERIFY(off);
    QVERIFY(doc::kanabakariDrawings(m.document()).empty());
    QVERIFY(m.undo());
    QCOMPARE(doc::kanabakariDrawings(m.document()).size(), std::size_t(1));
  }

  // 展開図: the rooms listed under the walls; the room selected in the view comes ticked, a row clicked selects its
  // room, OK keeps it (one undo step) and the set has the room's 展開図.
  void roomsChosenOnTheScreen() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    makeHouse(m);
    api::CommandApi api{m};
    const auto room = [&](double x, const char* name) {
      const json r = json::parse(api.execute(json{{"command", "create_room"}, {"args", {{"at", {x, 2000}}, {"base", 500}, {"name", name}}}}.dump()));
      return r.value("ok", false) ? r["result"]["id"].get<std::string>() : std::string();
    };
    json::parse(api.execute(json{{"command", "create_wall"},
                                 {"args", {{"points", {{3000, 0}, {3000, 4000}}}, {"thickness", 100}, {"height", 2700}, {"base", 500}}}}.dump()));
    const std::string living = room(1500, "居間"), kitchen = room(4500, "台所");
    QVERIFY(!living.empty() && !kitchen.empty());
    QVERIFY(doc::interiorElevationDrawings(m.document()).empty());
    auto* action = w.findChild<QAction*>(QStringLiteral("detailDrawingsAction"));
    QVERIFY(action);
    w.setSelection({kitchen});
    const auto steps = m.history().undoCount();
    bool seen = false;
    std::vector<doc::ObjectId> selectedOnClick;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("detailDrawingsDialog")) return;
      poll.stop();
      auto* rooms = dialog->findChild<QListWidget*>(QStringLiteral("detailElevationRooms"));
      auto* walls = dialog->findChild<QListWidget*>(QStringLiteral("detailKanabakariWalls"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!rooms || !walls || !buttons || rooms->count() != 2) {
        dialog->reject();
        return;
      }
      seen = true;
      for (int i = 0; i < walls->count(); ++i) seen = seen && walls->item(i)->checkState() == Qt::Unchecked;
      for (int i = 0; i < rooms->count(); ++i) {
        const bool isKitchen = rooms->item(i)->data(Qt::UserRole).toString().toStdString() == kitchen;
        seen = seen && (rooms->item(i)->checkState() == Qt::Checked) == isKitchen;
        seen = seen && rooms->item(i)->text().contains(QStringLiteral("1FL"));
        if (!isKitchen) {
          rooms->setCurrentRow(i);
          selectedOnClick = w.selection();
          rooms->item(i)->setCheckState(Qt::Checked);
        }
      }
      buttons->button(QDialogButtonBox::Ok)->click();
    });
    poll.start();
    action->trigger();
    QVERIFY(seen);
    QCOMPARE(selectedOnClick, (std::vector<doc::ObjectId>{living}));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto asked = doc::detailDrawingsOf(m.document());
    QCOMPARE(asked.elevationRooms.size(), std::size_t(2));
    QVERIFY(asked.kanabakariWalls.empty());
    const auto set = doc::drawingSet(m.document(), {});
    QVERIFY(set.ok());
    QCOMPARE(std::count(set->names.begin(), set->names.end(), std::string("展開図（居間）")), 1);
    QCOMPARE(std::count(set->names.begin(), set->names.end(), std::string("展開図（台所）")), 1);
    QVERIFY(m.undo());
    QVERIFY(doc::detailDrawingsOf(m.document()).elevationRooms.empty());

    // 全部の室: every room ticked; pressed again: none.
    bool all = false, none = false;
    QTimer poll2;
    poll2.setInterval(20);
    connect(&poll2, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("detailDrawingsDialog")) return;
      poll2.stop();
      auto* rooms = dialog->findChild<QListWidget*>(QStringLiteral("detailElevationRooms"));
      auto* button = dialog->findChild<QPushButton*>(QStringLiteral("detailElevationAll"));
      if (!rooms || !button) {
        dialog->reject();
        return;
      }
      button->click();
      all = rooms->item(0)->checkState() == Qt::Checked && rooms->item(1)->checkState() == Qt::Checked;
      button->click();
      none = rooms->item(0)->checkState() == Qt::Unchecked && rooms->item(1)->checkState() == Qt::Unchecked;
      dialog->reject();
    });
    w.setSelection({});
    poll2.start();
    action->trigger();
    QVERIFY(all);
    QVERIFY(none);
  }

  // From the properties: a wall selected has 「この壁で矩計図を描く」, a room 「この室の展開図を描く」; ticking keeps it
  // with the project (one undo step each); a partition is not offered.
  void chosenFromTheProperties() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const auto walls = makeHouse(m);
    api::CommandApi api{m};
    const json inner = json::parse(api.execute(json{{"command", "create_wall"},
                                                    {"args", {{"points", {{3000, 0}, {3000, 4000}}}, {"thickness", 100}, {"height", 2700}, {"base", 500}}}}.dump()));
    const std::string partition = inner["result"]["ids"][0].get<std::string>();
    const json made = json::parse(api.execute(json{{"command", "create_room"}, {"args", {{"at", {1500, 2000}}, {"base", 500}, {"name", "居間"}}}}.dump()));
    const std::string living = made["result"]["id"].get<std::string>();
    const std::string wall = doc::kanabakariCandidates(m.document()).back().wall;

    w.setSelection({wall});
    QApplication::processEvents();
    auto* onWall = w.findChild<QCheckBox*>(QStringLiteral("wallKanabakari"));
    QVERIFY(onWall);
    QVERIFY(!onWall->isChecked());
    const auto steps = m.history().undoCount();
    onWall->click();
    QTRY_COMPARE(doc::detailDrawingsOf(m.document()).kanabakariWalls, (std::vector<doc::ObjectId>{wall}));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(doc::kanabakariCuts(m.document()).front().wall, wall);
    // The panel made again shows it ticked; unticked: back to the program's pick.
    QTRY_VERIFY(w.findChild<QCheckBox*>(QStringLiteral("wallKanabakari")) && w.findChild<QCheckBox*>(QStringLiteral("wallKanabakari"))->isChecked());
    w.findChild<QCheckBox*>(QStringLiteral("wallKanabakari"))->click();
    QTRY_VERIFY(doc::detailDrawingsOf(m.document()).kanabakariWalls.empty());

    w.setSelection({partition});
    QApplication::processEvents();
    QVERIFY(!w.findChild<QCheckBox*>(QStringLiteral("wallKanabakari")));

    w.setSelection({living});
    QApplication::processEvents();
    auto* onRoom = w.findChild<QCheckBox*>(QStringLiteral("roomInteriorElevation"));
    QVERIFY(onRoom);
    QVERIFY(!onRoom->isChecked());
    onRoom->click();
    QTRY_COMPARE(doc::detailDrawingsOf(m.document()).elevationRooms, (std::vector<doc::ObjectId>{living}));
    QCOMPARE(doc::interiorElevationDrawings(m.document()).size(), std::size_t(1));
    // docs/lanes/gfix.md: the status names the room by its room name (居間), not the object's name.
    QTRY_VERIFY(w.statusText().contains(QStringLiteral("「居間」")));
    QVERIFY(m.undo());
    QVERIFY(doc::detailDrawingsOf(m.document()).elevationRooms.empty());
  }
};

QTEST_MAIN(KanabakariGui)
#include "test_kanabakari_gui.moc"
