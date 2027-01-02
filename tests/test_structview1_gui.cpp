// Lane structview1 (docs/lanes/structurecalc.md) on the screen: 木造 › 梁の検定を 3D で見る: the panel is not modal; every beam has its colour and its
// mark; a beam selected in 3D tells its line, a row pressed selects its beam; a proposal pressed turns it green, one Ctrl+Z red again; what is
// missing is counted. SBR_STRUCTVIEW1_SHOTS: a folder the pictures of the window are written to. SBR_STRUCTVIEW1_SAVE: the house is saved there.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <algorithm>
#include <nlohmann/json.hpp>

#include "LinkHouse.h"
#include "MainWindow.h"
#include "MemberResultsView.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class StructView1Gui : public QObject {
  Q_OBJECT
  static void shot(app::MainWindow& w, const char* name) {
    const QByteArray to = qgetenv("SBR_STRUCTVIEW1_SHOTS");
    if (to.isEmpty()) return;
    QTest::qWait(600);
    // As the program draws itself, not the desktop (it may be locked): the 3D, and the panel beside it.
    const QString part = QDir(QString::fromLocal8Bit(to)).filePath(QStringLiteral("view.png"));
    QVERIFY(w.viewport().dumpImage(part));
    const QImage view(part);
    QFile::remove(part);
    auto* panel = w.findChild<QDockWidget*>(QStringLiteral("structureDiagnosticsPanel"));
    QVERIFY(panel);
    panel->resize(620, 820);
    QTest::qWait(100);
    const QImage side = panel->grab().toImage().scaledToHeight(view.height(), Qt::SmoothTransformation);
    QImage all(view.width() + side.width(), view.height(), QImage::Format_RGB32);
    all.fill(Qt::white);
    QPainter paint(&all);
    paint.drawImage(QRect(0, 0, view.width(), view.height()), view);
    paint.drawImage(QRect(view.width(), 0, side.width(), side.height()), side);
    paint.end();
    all.save(QDir(QString::fromLocal8Bit(to)).filePath(QString::fromLatin1(name)));
  }
  static app::MemberResultsView* open(app::MainWindow& w) {
    auto* door = w.findChild<QAction*>(QStringLiteral("memberResultsAction"));
    if (door) door->trigger();
    return w.findChild<app::MemberResultsView*>(QStringLiteral("memberResultsView"));
  }
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aBeamIsSeenPressedAndMended() {
    app::MainWindow w;
    w.resize(1500, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    api::CommandApi api(w.modeler());
    std::string failed;
    const test::LinkCall call = [&](const std::string& c, json a) {
      const json r = json::parse(api.execute(json{{"command", c}, {"args", a}}.dump()));
      if (!r.value("ok", false)) failed += c + ": " + r.dump().substr(0, 400) + "\n";
      return r.value("result", json::object());
    };
    test::linkHouse(w.modeler(), call, true);
    test::linkLoads(call);
    test::linkEverything(call);
    QVERIFY2(failed.empty(), failed.c_str());
    // one floor beam made shallower (lane structload1: 120x180 holds now that its floor is on it once)
    for (const auto& r : doc::memberResults(w.modeler().document()).members)
      if (r.kind == "floor_beam") {
        call("set_frame_member_sections", {{"members", r.ids}, {"section", "TIMBER-120x120"}, {"preview", false}, {"expected_revision", w.modeler().history().revision()}});
        break;
      }
    QVERIFY2(failed.empty(), failed.c_str());
    if (const QByteArray to = qgetenv("SBR_STRUCTVIEW1_SAVE"); !to.isEmpty()) call("save_copy", {{"path", QString::fromLocal8Bit(to).toStdString()}});
    w.viewport().fitAll();

    auto* view = open(w);
    QVERIFY(view);
    QVERIFY(!QApplication::activeModalWidget());
    QTRY_VERIFY_WITH_TIMEOUT(!view->results().members.empty(), 60000);
    auto* table = view->findChild<QTableWidget*>(QStringLiteral("memberResultsTable"));
    auto* card = view->findChild<QLabel*>(QStringLiteral("memberResultsCardText"));
    auto* mend = view->findChild<QPushButton*>(QStringLiteral("memberResultsMend"));
    QVERIFY(table && card && mend);
    const auto all = view->results();
    QVERIFY(all.over > 0);
    QCOMPARE(table->rowCount(), static_cast<int>(all.members.size()));
    QVERIFY(table->item(0, 0)->text().contains(QStringLiteral("超える")));
    // every beam has its shape and its words in 3D: the colour is never alone
    QCOMPARE(w.viewport().diagnosticShapeCount(), all.members.size());
    QCOMPARE(w.viewport().diagnosticLabelTexts().size(), all.members.size());
    QVERIFY(w.viewport().diagnosticLabelTexts().back().startsWith(QStringLiteral("×")));  // drawn last: over the others
    QVERIFY(!mend->isVisible());
    std::vector<doc::ObjectId> every;
    for (const auto& m : all.members) every.push_back(m.id);
    w.viewport().fitObjects(every);
    shot(w, "1_all.png");

    // selected in 3D -> its line here
    const auto green = std::find_if(all.members.begin(), all.members.end(), [](const auto& m) { return m.status == "within"; });
    QVERIFY(green != all.members.end());
    w.setSelection({green->ids.back()});
    QVERIFY(card->text().contains(QString::fromStdString(green->says).toHtmlEscaped()));
    QCOMPARE(table->currentRow(), static_cast<int>(green - all.members.begin()));
    QVERIFY(!mend->isVisible());
    // a row pressed -> its beam there
    QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualItemRect((table->scrollToTop(), table->item(0, 0))).center());
    QCOMPARE(w.selection(), all.members.front().ids);
    QVERIFY(card->text().contains(QString::fromStdString(all.members.front().says).toHtmlEscaped()));
    QVERIFY(mend->isVisible());
    shot(w, "2_red.png");

    // the proposals, one put in
    const auto steps = w.modeler().history().undoCount();
    mend->click();
    QCOMPARE(w.modeler().history().undoCount(), steps);
    const auto fixes = [&] {
      QList<QPushButton*> out;
      for (auto* b : view->findChildren<QPushButton*>())
        if (b->objectName().startsWith(QStringLiteral("memberResultsFix_"))) out << b;
      return out;
    };
    QTRY_VERIFY_WITH_TIMEOUT(!fixes().isEmpty(), 180000);  // (tried on copies, beside the screen)
    shot(w, "3_fixes.png");
    fixes().last()->click();
    QTRY_COMPARE_WITH_TIMEOUT(w.modeler().history().undoCount(), steps + 1, 60000);
    QTRY_VERIFY_WITH_TIMEOUT(view->results().members.size() > 0 && view->results().over == all.over - 1, 60000);
    QVERIFY(!mend->isVisible());
    QCOMPARE(w.viewport().diagnosticLabelTexts().size(), view->results().members.size());
    shot(w, "4_mended.png");
    // one Ctrl+Z
    w.findChild<QAction*>(QStringLiteral("undoAction"))->trigger();
    QVERIFY(card->text().contains(QStringLiteral("計算し直しています")));  // never an old answer over a changed model
    QTRY_VERIFY_WITH_TIMEOUT(view->results().members.size() > 0 && view->results().over == all.over, 60000);
    QCOMPARE(w.modeler().history().undoCount(), steps);

    // shut: nothing stays over the model
    w.findChild<QDockWidget*>(QStringLiteral("structureDiagnosticsPanel"))->hide();
    QCOMPARE(w.viewport().diagnosticShapeCount(), std::size_t(0));
    QVERIFY(w.viewport().diagnosticLabelTexts().empty());
  }

  void whatIsMissingIsCountedAndItsScreenOpens() {
    app::MainWindow w;
    w.resize(1500, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    api::CommandApi api(w.modeler());
    const test::LinkCall call = [&](const std::string& c, json a) { return json::parse(api.execute(json{{"command", c}, {"args", a}}.dump())).value("result", json::object()); };
    test::linkHouse(w.modeler(), call);
    auto* view = open(w);
    QVERIFY(view);
    QTRY_VERIFY_WITH_TIMEOUT(!view->results().members.empty(), 60000);
    const auto r = view->results();
    QCOMPARE(r.within, 0);
    QVERIFY(!r.needs.empty());
    QVERIFY(view->findChild<QLabel*>(QStringLiteral("memberResultsNeedTitle"))->text().contains(tr("%1 行").arg(r.needs.size())));
    QCOMPARE(view->findChild<QListWidget*>(QStringLiteral("memberResultsNeeds"))->count(), static_cast<int>(r.needs.size()));
    QVERIFY(view->findChild<QPushButton*>(QStringLiteral("memberResultsNeedDoor"))->isEnabled());
    for (const auto& t : w.viewport().diagnosticLabelTexts()) QVERIFY(!t.startsWith(QStringLiteral("○")));
    shot(w, "5_needs.png");
  }
};
QTEST_MAIN(StructView1Gui)
#include "test_structview1_gui.moc"
