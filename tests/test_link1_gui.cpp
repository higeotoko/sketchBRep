// Lane link1 (docs/lanes/structurecalc.md) on the screen: ファイル › 構造計算の一覧: a row for every chapter with the overview's numbers, the picked
// chapter's missing things below, its own screen from its row, and the table worked out again after an input there.
// SBR_LINK1_SHOT: a picture of the window is written there.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTimer>
#include <nlohmann/json.hpp>

#include "LinkHouse.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
using namespace sbr;
using json = nlohmann::json;

class Link1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theListHasEveryChapterAndOpensItsScreen() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    api::CommandApi api(w.modeler());
    std::string failed;
    const test::LinkCall call = [&](const std::string& c, json a) {
      const json r = json::parse(api.execute(json{{"command", c}, {"args", a}}.dump()));
      if (!r.value("ok", false)) failed += c + ": " + r.dump().substr(0, 400) + "\n";
      return r.value("result", json::object());
    };
    test::linkHouse(w.modeler(), call);
    test::linkLoads(call);
    QVERIFY2(failed.empty(), failed.c_str());
    const json all = json::parse(doc::structuralChecks(w.modeler().document()));
    auto* door = w.findChild<QAction*>(QStringLiteral("structuralChecksAction"));
    QVERIFY(door);
    bool listed = false, inner = false;
    QTimer timer;
    connect(&timer, &QTimer::timeout, &w, [&] {
      auto* top = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!top) return;
      if (top->objectName() != QLatin1String("structuralChecksDialog")) return;
      if (listed) return;
      listed = true;
      const auto close = qScopeGuard([top] { top->reject(); });
      auto* table = top->findChild<QTableWidget*>(QStringLiteral("structuralChecksTable"));
      auto* detail = top->findChild<QPlainTextEdit*>(QStringLiteral("structuralChecksDetail"));
      QCOMPARE(table->rowCount(), static_cast<int>(all.at("rows").size()));
      int walls = -1;
      for (int r = 0; r < table->rowCount(); ++r) {
        const json& row = all.at("rows").at(static_cast<std::size_t>(r));
        QCOMPARE(table->item(r, 0)->text(), QString::fromStdString(row.at("chapter").get<std::string>()));
        QCOMPARE(table->item(r, 1)->text(), QString::fromStdString(row.at("state").get<std::string>()));
        if (row.at("worst_ratio").is_number()) QCOMPARE(table->item(r, 2)->text(), QString::number(row.at("worst_ratio").get<double>(), 'f', 2));
        if (row.at("id") == "wall_lines") walls = r;
        if (!row.at("missing").get<std::string>().empty()) {
          table->setCurrentCell(r, 0);
          QVERIFY(detail->toPlainText().contains(QString::fromStdString(row.at("missing").get<std::string>())));
        }
      }
      QVERIFY(walls >= 0);
      QVERIFY(top->findChild<QLabel*>(QStringLiteral("structuralChecksSummary"))->text().contains(QStringLiteral("参考値")));
      table->setCurrentCell(walls, 0);
      if (const QByteArray shot = qgetenv("SBR_LINK1_SHOT"); !shot.isEmpty()) top->grab().save(QString::fromLocal8Bit(shot));
      const QString before = table->item(walls, 2)->text();
      QTimer second;  // this timer does not fire again while its own slot runs
      connect(&second, &QTimer::timeout, &w, [&, top] {
        auto* screen = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!screen || screen == top) return;
        second.stop();
        inner = true;
        // an input made while the chapter's own screen is open
        call("set_wall_line_inputs", {{"inputs", test::linkWallInputs({{"1", {{"qe_kn", 500}, {"qe_source", test::kLinkSource}}}})}});
        screen->reject();
      });
      second.start(100);
      top->findChild<QPushButton*>(QStringLiteral("structuralChecksOpen"))->click();  // comes back when that screen is shut
      QVERIFY(inner);
      QVERIFY(table->item(walls, 2)->text() != before);
      QCOMPARE(table->item(walls, 1)->text(), QStringLiteral("参考値を超える"));
    });
    timer.start(200);
    door->trigger();
    timer.stop();
    QVERIFY(listed);
    QVERIFY2(failed.empty(), failed.c_str());
  }
};
QTEST_MAIN(Link1Gui)
#include "test_link1_gui.moc"
