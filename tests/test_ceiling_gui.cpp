// Lane ceiling1 (docs/lanes/ceiling1.md) on the screen: 図面一式's 出す範囲 has 実施図, which makes the construction drawings
// with a 天井伏図; 建築 › 機器 ▼ › 天井点検口 › its size, then a click in the room, puts the hatch on the room's ceiling.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QListWidget>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "SheetLayoutDialog.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
using namespace sbr;
using json = nlohmann::json;

class CeilingGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theHatchIsPutAndTheConstructionSetShowsIt() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto call = [&](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 400).c_str());
      return r.value("result", json::object());
    };
    call("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    call("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
    const std::string room = call("create_room", {{"at", {2000, 1800}}, {"name", "居間"}}).at("id");
    call("set_room_finish", {{"id", room}, {"ceiling_height", 2450}});

    // The menu's size, then a click in the room.
    auto* size = w.findChild<QAction*>(QStringLiteral("deviceKind_ceiling_hatch_450"));
    QVERIFY(size);
    auto* vp = w.findChild<app::Viewport*>();
    QVERIFY(vp);
    vp->setStandardView(app::Viewport::StandardView::Top);
    vp->fitAll();
    QTest::qWait(50);
    vp->syncNow();
    size->trigger();
    const QPoint at = vp->toWidget(gp_Pnt(3500, 1200, 0));
    QTest::mouseMove(vp, at);
    QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, at);
    QApplication::processEvents();
    const auto devices = doc::Modeler::devicesIn(m.document());
    QCOMPARE(devices.size(), std::size_t(1));
    QCOMPARE(devices[0].kind, std::string("ceiling_hatch"));
    QCOMPARE(devices[0].note, std::string("450×450"));
    QVERIFY2(std::abs(devices[0].position.Z() - 2450) < 1, qPrintable(QString::number(devices[0].position.Z())));

    app::SheetLayoutDialog dialog(m, doc::DrawingSetSpec{}, &w);
    dialog.resize(1440, 900);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.refreshNow();
    const QString plan = QStringLiteral("1FL 天井伏図");
    QVERIFY(!dialog.showSheet(plan));  // not in the whole set
    auto* purpose = dialog.findChild<QComboBox*>(QStringLiteral("sheetLayoutPurpose"));
    QVERIFY(purpose);
    const int row = purpose->findData(QStringLiteral("construction"));
    QVERIFY(row >= 0);
    QVERIFY(purpose->itemText(row).contains(QStringLiteral("実施図")));
    purpose->setCurrentIndex(row);
    dialog.refreshNow();
    QCOMPARE(QString::fromStdString(dialog.purpose()), QStringLiteral("construction"));
    QVERIFY(dialog.showSheet(plan));
    QVERIFY(!dialog.showSheet(QStringLiteral("建築面積求積図")));
    // Kept with the project: the AI's commands give the same set; Ctrl+Z puts it back.
    QCOMPARE(doc::drawingChoices(m.document()).drawingSetPurpose, std::string("construction"));
    if (const QByteArray shots = qgetenv("SBR_CEILING_SHOTS"); !shots.isEmpty()) {
      dialog.showSheet(plan);
      QTest::qWait(300);
      dialog.grab().save(QString::fromLocal8Bit(shots) + QStringLiteral("/dialog.png"));
    }
    m.undo();
    QCOMPARE(doc::drawingChoices(m.document()).drawingSetPurpose, std::string("all"));
  }
};
QTEST_MAIN(CeilingGui)
#include "test_ceiling_gui.moc"
