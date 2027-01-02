// Lane hfinish (docs/406 その 11 の 1) on the screen: File > 図面一式の縮尺 chooses the scale per kind of sheet (one undo
// step), and the drawing set is drawn at it.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetScales.h"
using namespace sbr;
using json = nlohmann::json;

class HfinishGui : public QObject {
  Q_OBJECT
 private slots:
  void sheetScalesFromTheFileMenu() {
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
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
    auto* action = w.findChild<QAction*>(QStringLiteral("sheetScaleAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    bool seen = false;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, &w, [&seen, &poll] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("sheetScaleDialog")) return;
      poll.stop();
      auto* site = dialog->findChild<QComboBox*>(QStringLiteral("sheetScale_site"));
      auto* plan = dialog->findChild<QComboBox*>(QStringLiteral("sheetScale_plan"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!site || !plan || !buttons) {
        dialog->reject();
        return;
      }
      // 「既定」 first, saying the default.
      seen = site->currentIndex() == 0 && site->currentText().contains(QStringLiteral("1:100"));  // lane draftfix2: the site plan from 1:100
      site->setCurrentIndex(site->findData(300.0));
      plan->setCurrentIndex(plan->findData(50.0));
      seen = seen && site->currentData().toDouble() == 300.0;
      buttons->button(QDialogButtonBox::Ok)->click();
    });
    poll.start();
    action->trigger();
    QVERIFY(seen);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto chosen = doc::sheetScalesOf(m.document());
    QCOMPARE(doc::sheetScaleFor(chosen, "site", "", 100.0), 300.0);
    QCOMPARE(doc::sheetScaleFor(chosen, "plan", "", 100.0), 50.0);
    const auto set = doc::drawingSet(m.document(), doc::DrawingSetSpec{});
    QVERIFY(set.ok());
    bool site300 = false, plan50 = false;
    for (std::size_t i = 0; i < set->names.size(); ++i) {
      site300 = site300 || (set->names[i].find("配置図") != std::string::npos && set->sheets[i].scale == 300.0);
      plan50 = plan50 || (set->names[i] == "1FL 平面図" && set->sheets[i].scale == 50.0);
    }
    QVERIFY(site300);
    QVERIFY(plan50);
    QVERIFY(m.undo());
    QVERIFY(doc::sheetScalesOf(m.document()).empty());
  }
};

QTEST_MAIN(HfinishGui)
#include "test_hfinish_gui.moc"
