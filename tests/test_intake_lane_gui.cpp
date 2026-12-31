// docs/lanes/intake.md (lane intake), on the screen: A5-3 a row of 「受付票・手数料算定表の記入と突き合わせ」 opens the
// screen its value comes from and the review comes back with the row filled; A6-4 the site dragged on the map moves the
// vicinity map's position, a road's name given with two points; A3-5 the room's daylight kind shows the guess first.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDoubleSpinBox>
#include <QImage>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <nlohmann/json.hpp>

#include <cmath>

#include "GuiWindow.h"
#include "MainWindow.h"
#include "VicinityMapPreview.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VicinityMap.h"

using namespace sbr;
using json = nlohmann::json;

namespace {
// The row of the table whose 欄 contains `field` (-1: none).
int rowOf(QTableWidget* table, const QString& form, const QString& field) {
  for (int i = 0; i < table->rowCount(); ++i)
    if (table->item(i, 0) && table->item(i, 0)->text() == form && table->item(i, 1)->text().contains(field)) return i;
  return -1;
}
}  // namespace

class IntakeLaneGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aRowOpensWhereItsValueIsPutRight() {
    app::MainWindow w;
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
    const json rect = {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}};
    ok("create_wall", {{"points", rect}, {"thickness", 120}, {"height", 3000}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 150}});
    QVERIFY(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));

    // The dialogs come one after another: the review (its row 工事種別, 未記入 → 直す所を開く), the project outline
    // (opened at 工事種別: 新築 → OK), the review again at the same tab (the row now 一致 → close).
    int step = 0;
    QString firstState, secondState, outlineTab, summary;
    bool outlineFocused = false, backOnTab = false;
    QTimer timer;
    timer.setInterval(100);
    connect(&timer, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || qobject_cast<QProgressDialog*>(dialog)) return;  // the wait before a window is not the window
      if (step == 0 || step == 2) {
        auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("permitSubmissionTabs"));
        auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("permitIntakeSheetsTable"));
        auto* open = dialog->findChild<QPushButton*>(QStringLiteral("permitIntakeSheetsOpen"));
        if (!tabs || !table || !open) return dialog->reject();
        const int row = rowOf(table, QStringLiteral("様式3"), QStringLiteral("工事種別"));
        if (row < 0) return dialog->reject();
        if (step == 0) {
          firstState = table->item(row, 4)->text();
          if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("permitIntakeSheetsSummary"))) summary = label->text();
          tabs->setCurrentIndex(tabs->count() - 1);
          table->setCurrentCell(row, 1);
          step = 1;
          open->click();
        } else {
          backOnTab = tabs->currentIndex() == tabs->count() - 1;
          secondState = table->item(row, 4)->text();
          step = 3;
          dialog->reject();
        }
      } else if (step == 1 && dialog->objectName() == QStringLiteral("projectOutlineDialog")) {
        auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("projectOutline_work_kind"));
        if (!kind) return dialog->reject();
        outlineFocused = kind->isVisible();
        kind->setCurrentIndex(kind->findData(QStringLiteral("new")));
        step = 2;
        dialog->accept();
      }
    });
    timer.start();
    w.findChild<QAction*>(QStringLiteral("permitSubmissionAction"))->trigger();
    timer.stop();
    QCOMPARE(step, 3);
    QCOMPARE(firstState, QStringLiteral("未記入"));
    QVERIFY2(summary.contains(QStringLiteral("未記入")), qPrintable(summary));
    QVERIFY(outlineFocused);  // the outline opened at the tab of the item
    QCOMPARE(QString::fromStdString(doc::projectOutline(m.document()).at("work_kind")), QStringLiteral("new"));
    QVERIFY(backOnTab);
    QCOMPARE(secondState, QStringLiteral("一致"));
  }

  void theSiteIsDraggedOntoTheMap() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setVicinityMap(35.0, 135.0, 16, "pale"));
    QTemporaryDir cache;
    QVERIFY(cache.isValid());
    qputenv("SBR_TILE_CACHE", cache.path().toLocal8Bit());
    qputenv("SBR_TILES_OFFLINE", "1");
    const auto tiles = doc::vicinityTiles(*doc::vicinityMapOf(m.document()));
    for (const auto& t : tiles.tiles) {
      const QString dir = QStringLiteral("%1/pale/%2/%3").arg(cache.path()).arg(t.z).arg(t.x);
      QVERIFY(QDir().mkpath(dir));
      QImage tile(256, 256, QImage::Format_RGB32);
      tile.fill(QColor(200, 220, 200));
      QVERIFY(tile.save(QStringLiteral("%1/%2.png").arg(dir).arg(t.y)));
    }
    bool pictured = false;
    double east = 0, north = 0;
    sbr::test::whenWindow(100, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* look = dialog->findChild<QPushButton*>(QStringLiteral("vicinityLook"));
      auto* preview = dialog->findChild<app::VicinityMapPreview*>(QStringLiteral("vicinityMapPreview"));
      auto* marks = dialog->findChild<QPlainTextEdit*>(QStringLiteral("vicinityMarks"));
      if (!look || !preview || !marks) return dialog->reject();
      look->click();
      pictured = preview->hasPicture();
      // Drag the site (the middle) 40 px to the right and 30 px up.
      const QPoint from = preview->rect().center();
      QTest::mousePress(preview, Qt::LeftButton, {}, from);
      QMouseEvent move(QEvent::MouseMove, QPointF(from + QPoint(40, -30)), preview->mapToGlobal(QPointF(from + QPoint(40, -30))),
                       Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(preview, &move);
      QTest::mouseRelease(preview, Qt::LeftButton, {}, from + QPoint(40, -30));
      east = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("vicinityMoveEast"))->value();
      north = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("vicinityMoveNorth"))->value();
      marks->setPlainText(QStringLiteral("架空駅, 35.001, 135.0\n架空通り, 35.0, 134.999, 35.0, 135.001\n"));
      dialog->accept();
    });
    const auto steps = m.history().undoCount();
    w.findChild<QAction*>(QStringLiteral("vicinityMapAction"))->trigger();
    QVERIFY(pictured);
    QVERIFY2(east > 1.0 && north > 1.0, qPrintable(QStringLiteral("%1 %2").arg(east).arg(north)));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto map = doc::vicinityMapOf(m.document());
    QVERIFY(map);
    doc::VicinityMap before;
    before.lat = 35.0;
    before.lon = 135.0;
    before.zoom = 16;
    const auto expected = doc::vicinityMoved(before, east, north);
    QVERIFY(std::abs(map->lat - expected.lat) < 1e-9);
    QVERIFY(std::abs(map->lon - expected.lon) < 1e-9);
    QCOMPARE(map->marks.size(), std::size_t(2));
    QVERIFY(!map->marks[0].road);
    QVERIFY(map->marks[1].road);
    QVERIFY(std::abs(map->marks[1].lon2 - 135.001) < 1e-9);
    qunsetenv("SBR_TILES_OFFLINE");
    qunsetenv("SBR_TILE_CACHE");
  }

  void theDaylightKindShowsItsGuess() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    QVERIFY(m.setLevels({{"", "1FL", 0}}));
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}});
    const std::string room = ok("create_room", {{"at", {3000, 2000}}, {"name", "主寝室"}})["id"];
    QVERIFY(m.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
    w.setSelection({room});
    QApplication::processEvents();
    auto* kind = w.findChild<QComboBox*>(QStringLiteral("roomDaylightKind"));
    QVERIFY(kind);
    QCOMPARE(kind->currentIndex(), 0);
    QCOMPARE(kind->itemText(0), QStringLiteral("室の種類から：住宅の居住のための居室"));
    // Chosen: it wins; the first item goes back to the guess.
    kind->setCurrentIndex(kind->findData(QStringLiteral("other")));
    emit kind->activated(kind->currentIndex());
    QTRY_VERIFY(m.document().find(room)->attributes.count("room_daylight"));
    w.setSelection({room});
    QApplication::processEvents();
    kind = w.findChild<QComboBox*>(QStringLiteral("roomDaylightKind"));
    QVERIFY(kind);
    QCOMPARE(kind->currentData().toString(), QStringLiteral("other"));
    QCOMPARE(kind->itemText(0), QStringLiteral("未入力"));
    kind->setCurrentIndex(0);
    emit kind->activated(0);
    QTRY_COMPARE(QString::fromStdString(doc::roomSchedule(m.document()).rows.at(0).daylightKind), QStringLiteral("dwelling"));
  }
};
QTEST_MAIN(IntakeLaneGui)
#include "test_intake_lane_gui.moc"
