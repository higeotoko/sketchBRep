// Lane structwalk1 (docs/lanes/structurecalc.md) on the screen: where a person who sees it for the first time was lost, each a test: the walls of one
// line are one row, a wall that no single proposal mends has a way on, the member in the plan and back, a window tells all it is asked for, an answer
// given in one window is not typed in the next, whether what was typed is in, and the 計算書 at the end.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <algorithm>
#include <functional>
#include <nlohmann/json.hpp>

#include "LinkHouse.h"
#include "MainWindow.h"
#include "MemberResultsView.h"
#include "StructuralDoors.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
struct House {
  app::MainWindow w;
  std::unique_ptr<api::CommandApi> api;
  std::string failed;
  app::MemberResultsView* view = nullptr;
  test::LinkCall call;
  explicit House(bool whole) {
    w.resize(1500, 950);
    w.show();
    api = std::make_unique<api::CommandApi>(w.modeler());
    call = [this](const std::string& c, json a) {
      const json r = json::parse(api->execute(json{{"command", c}, {"args", a}}.dump()));
      if (!r.value("ok", false)) failed += c + ": " + r.dump().substr(0, 400) + "\n";
      return r.value("result", json::object());
    };
    test::linkHouse(w.modeler(), call, true);
    if (whole) test::linkLoads(call), test::linkEverything(call);
  }
  // The line Y1 of the first storey with one short wall alone (`all`: its two walls shortened).
  void weaken(bool all) {
    json in = json::parse(w.modeler().document().settings().wallCalculation), kept = json::array();
    for (json one : in.at("walls")) {
      if (one.at("id") == "S1") one["end"] = {910, 0};
      if (one.at("id") == "T1") {
        if (!all) continue;
        one["start"] = {7 * 910, 0};
      }
      kept.push_back(one);
    }
    in["walls"] = kept;
    call("set_wall_calculation", {{"inputs", in}});
  }
  void open() {
    w.findChild<QAction*>(QStringLiteral("memberResultsAction"))->trigger();
    view = w.findChild<app::MemberResultsView*>(QStringLiteral("memberResultsView"));
  }
  template <class T>
  T* the(const char* name) const { return view->findChild<T*>(QString::fromLatin1(name)); }
  void press(const char* name) const { the<QPushButton>(name)->click(); }
  QList<QPushButton*> fixes() const {
    QList<QPushButton*> out;
    for (auto* b : view->findChildren<QPushButton*>())
      if (b->objectName().startsWith(QStringLiteral("memberResultsFix_"))) out << b;
    return out;
  }
};
#define ALL_WORKED_OUT(h) QTRY_VERIFY_WITH_TIMEOUT(!(h).view->computing() && !(h).view->results().members.empty(), 120000)

// `look` while `open` has a window up; the window is shut when it says so (or after 4 s).
bool inTheWindow(const std::function<void()>& open, const std::function<bool(QDialog*)>& look) {
  QTimer timer;
  int looks = 0;
  bool done = false;
  QObject::connect(&timer, &QTimer::timeout, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || done) return;
    done = look(dialog);
    if (done || ++looks > 80) dialog->done(0);
  });
  timer.start(50);
  open();
  return done;
}
}  // namespace

class StructWalk1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // One 検定比 for a line of walls: one row, which says how many; a press and every wall is there.
  void theWallsOfOneLineAreOneRow() {
    House h(true);
    h.weaken(true);
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    h.open();
    h.press("memberResultsGroup_wall");
    ALL_WORKED_OUT(h);
    auto* table = h.the<QTableWidget>("memberResultsTable");
    const auto seen = [&] {
      int n = 0;
      for (int r = 0; r < table->rowCount(); ++r) n += !table->isRowHidden(r) && table->item(r, 0)->text().contains(tr("超える"));
      return n;
    };
    const int over = h.view->results().over;
    QVERIFY(over >= 2);
    auto* one = h.the<QCheckBox>("memberResultsOneALine");
    QVERIFY(one->isVisible() && one->isChecked());
    QVERIFY(seen() < over);
    QVERIFY2(table->item(0, 2)->text().contains(tr("ほか")), qPrintable(table->item(0, 2)->text()));
    // one of those left out, pressed in 3D: it has its row
    int hidden = -1;
    for (int r = 0; r < table->rowCount() && hidden < 0; ++r)
      if (table->isRowHidden(r)) hidden = r;
    QVERIFY(hidden > 0);
    emit table->cellClicked(hidden, 0);
    QVERIFY(!table->isRowHidden(hidden));
    one->setChecked(false);
    QCOMPARE(seen(), over);
    QVERIFY(!table->item(0, 2)->text().contains(tr("ほか")));
  }

  // No single proposal is enough: the nearest is offered as what it is, put in, and the same button goes on until it is.
  void aWallFarOverGoesOnStepByStep() {
    House h(true);
    h.weaken(false);
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    h.open();
    h.press("memberResultsGroup_wall");
    ALL_WORKED_OUT(h);
    const std::string id = h.view->results().members.front().id;
    QCOMPARE(h.view->results().members.front().status, std::string("over"));
    emit h.the<QTableWidget>("memberResultsTable")->cellClicked(0, 0);
    h.press("memberResultsMend");
    QTRY_VERIFY_WITH_TIMEOUT(!h.fixes().isEmpty(), 240000);
    const QString button = h.fixes().first()->text();
    QVERIFY2(button.contains(tr("近づける")) && button.contains(tr("超える")), qPrintable(button));  // not told as one that mends
    QVERIFY(h.the<QLabel>("memberResultsFixesText")->text().contains(tr("1 つで足りる案はありません")));
    QTRY_VERIFY(h.the<QPushButton>("memberResultsFixWalls") && h.the<QPushButton>("memberResultsFixWalls")->isVisible());
    QTRY_VERIFY(h.fixes().first()->visibleRegion().boundingRect().height() == h.fixes().first()->height());  // (it came under the lower edge of the page)
    const auto workedOut = [&] { return !h.view->computing() && h.view->results().find(id) && h.the<QWidget>("memberResultsCompare")->isVisible(); };
    h.fixes().first()->click();
    QTRY_VERIFY_WITH_TIMEOUT(workedOut(), 120000);
    QTRY_VERIFY(!h.the<QLabel>("memberResultsCompareText")->visibleRegion().isEmpty());
    for (int i = 0; i < 5 && h.view->results().find(id)->status == "over"; ++i) {
      QCOMPARE(h.the<QPushButton>("memberResultsMend")->text(), tr("続けて直し案を出す"));
      const auto undo = h.w.modeler().history().undoCount();
      h.press("memberResultsMend");
      QTRY_VERIFY_WITH_TIMEOUT(!h.fixes().isEmpty(), 240000);
      h.fixes().first()->click();
      QTRY_COMPARE_WITH_TIMEOUT(h.w.modeler().history().undoCount(), undo + 1, 60000);
      QTest::qWait(300);
      QTRY_VERIFY_WITH_TIMEOUT(workedOut(), 120000);
    }
    QVERIFY(h.view->results().find(id)->status != "over");
  }

  // Lane structfig1 (その 19): all the walls it takes in one proposal: what goes where, before and after on one page; nothing is put in until it is pressed, and one
  // 「戻す」 takes it back.
  void allTheWallsInOneProposal() {
    House h(true);
    h.weaken(false);
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    h.open();
    auto* button = h.the<QPushButton>("memberResultsPlanWalls");
    QVERIFY(!button->isVisible());  // (the beams' page)
    h.press("memberResultsGroup_wall");
    ALL_WORKED_OUT(h);
    QTRY_VERIFY(button->isVisible() && button->isEnabled());
    const auto undo = h.w.modeler().history().undoCount();
    const auto stamp = h.w.modeler().document().modelStamp();
    button->click();
    emit h.the<QTableWidget>("memberResultsTable")->cellClicked(0, 0);  // (another wall pressed meanwhile: it goes on)
    QTRY_VERIFY_WITH_TIMEOUT(!h.fixes().isEmpty(), 240000);
    QCOMPARE(h.w.modeler().document().modelStamp(), stamp);
    QTRY_VERIFY(h.the<QTableWidget>("memberResultsPlanTable") && h.the<QTableWidget>("memberResultsPlanTable")->isVisible());  // (shown a turn after it is put there)
    auto* table = h.the<QTableWidget>("memberResultsPlanTable");
    QVERIFY(table->rowCount() >= 8);
    QString told;
    int over = 0;
    for (int r = 0; r < table->rowCount(); ++r) told += table->item(r, 3)->text(), over += table->item(r, 1)->text().contains(QStringLiteral("×"));
    QVERIFY(over > 0);
    QVERIFY2(told.contains(tr("足す")) || told.contains(tr("倍率を上げる")), qPrintable(told));
    const QString words = h.the<QLabel>("memberResultsPlanText")->text();
    for (const char* what : {"偏心率", "引抜き", "基礎梁"}) QVERIFY2(words.contains(QString::fromUtf8(what)), qPrintable(words));
    QVERIFY(h.fixes().first()->text().contains(tr("入れる")));
    h.fixes().first()->click();
    QTRY_COMPARE_WITH_TIMEOUT(h.w.modeler().history().undoCount(), undo + 1, 120000);
    QTest::qWait(300);
    QTRY_VERIFY_WITH_TIMEOUT(!h.view->computing() && !h.view->results().members.empty() && h.the<QPushButton>("memberResultsTakeBack")->isVisible(), 120000);
    QCOMPARE(h.view->results().over, 0);
    QVERIFY(!button->isVisible());  // no line is over
    h.press("memberResultsTakeBack");
    QTRY_COMPARE(h.w.modeler().history().undoCount(), undo);
  }

  // Lane structfig1 (その 19): the 耐風梁 to choose: the way goes to its table, the beam asked of first and told by a mark, and the choice is in human words.
  void theWindBeamIsChosenInItsTable() {
    House h(true);
    const std::string text = "耐風梁：胴差は、上の階の外壁の下で、検定に入っていません。「軒先・けらば・屋根ふき材の風」の入力の「耐風梁」で、この梁を「検定する」か、「しない」かを選びます";
    const app::StructuralDoor door = app::structuralDoorOf(text, "wind_beams");
    QCOMPARE(door.action, QStringLiteral("eaveCheckAction"));
    QCOMPARE(door.field, QStringLiteral("eaveBeamInput"));
    doc::ObjectId beam;
    for (const auto& o : h.w.modeler().document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "rim_beam") beam = o.id;
    QVERIFY(!beam.empty());
    QString first, choices;
    QVERIFY(inTheWindow([&] { app::openStructuralDoor(&h.w, door, QString::fromStdString(text), {beam}); },
                        [&](QDialog* dialog) {
                          auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("eaveBeamInput"));
                          if (!table || !table->isVisible() || table->rowCount() == 0) return false;
                          first = table->item(0, 0)->text();
                          auto* pick = qobject_cast<QComboBox*>(table->cellWidget(0, 2));
                          for (int i = 0; pick && i < pick->count(); ++i) choices += pick->itemText(i) + QStringLiteral("/");
                          return true;
                        }));
    QVERIFY2(first.contains(tr("選んだ梁")), qPrintable(first));
    QVERIFY2(choices.contains(tr("検定する/しない")), qPrintable(choices));
  }

  // The member in the plan of its storey, with its number over the drawing; the same button goes back.
  void theMemberInThePlanAndBack() {
    House h(true);
    h.call("set_column_post_check", {{"columns", {{"member:column/4/0/1", {{"section_factor", 0.4}, {"source", test::kLinkSource}}}}}});
    h.open();
    h.press("memberResultsGroup_column");
    ALL_WORKED_OUT(h);
    emit h.the<QTableWidget>("memberResultsTable")->cellClicked(0, 0);
    const QString card = h.the<QLabel>("memberResultsCardText")->text();
    const std::size_t all = h.w.viewport().diagnosticShapeCount();
    auto* plan = h.the<QPushButton>("memberResultsPlan");
    QVERIFY(plan->isVisible());
    plan->click();
    QVERIFY(h.w.viewport().lockedView() == app::Viewport::StandardView::Top);
    QVERIFY(plan->isChecked());
    QCOMPARE(h.the<QLabel>("memberResultsCardText")->text(), card);
    QVERIFY(h.w.viewport().diagnosticShapeCount() > 0 && h.w.viewport().diagnosticShapeCount() < all);  // its storey alone
    const auto labels = h.w.viewport().diagnosticLabelTexts();
    QVERIFY(std::any_of(labels.begin(), labels.end(), [](const QString& t) { return t.startsWith(QStringLiteral("×")); }));
    plan->click();
    QVERIFY(!h.w.viewport().lockedView() && !plan->isChecked());
    QCOMPARE(h.w.viewport().diagnosticShapeCount(), all);
    // 3D by the view bar: the button is let go too
    plan->click();
    h.w.viewport().unlockView();
    QVERIFY(!plan->isChecked());
    QCOMPARE(h.w.viewport().diagnosticShapeCount(), all);
  }

  // The window opened for one thing lists the others it is asked for; shut without 「保存」, the page says that nothing is in.
  void aWindowTellsAllItIsAskedFor() {
    House h(false);
    h.open();
    ALL_WORKED_OUT(h);
    h.press("memberResultsGroup_steps");
    auto* table = h.the<QTableWidget>("memberResultsSteps");
    // the step whose window has the most to give
    int row = -1, most = 0;
    const auto& steps = h.view->steps().steps;
    for (int r = 0; r < table->rowCount(); ++r)
      for (const auto& s : steps) {
        if (s.kind != "input" || s.texts.empty() || !table->item(r, 1)->text().contains(QString::fromStdString(s.title))) continue;
        const auto door = app::structuralDoorOf(s.texts.front().text, s.texts.front().chapter);
        int same = 0;
        for (const auto& o : steps)
          for (const auto& t : o.texts) same += o.kind == "input" && app::sameStructuralWindow(door, app::structuralDoorOf(t.text, t.chapter));
        if (door.opens() && !door.members && same > most) most = same, row = r;
      }
    QVERIFY(row >= 0 && most > 1);
    table->setCurrentCell(row, 1);
    QString banner;
    QVERIFY(inTheWindow([&] { h.press("memberResultsStepDoor"); QTest::qWait(300); }, [&](QDialog* dialog) {
      auto* label = dialog->findChild<QLabel*>(QStringLiteral("structuralDoorBanner"));
      if (!label || !label->isVisible()) return false;
      banner = label->text();
      return true;
    }));
    QVERIFY2(banner.contains(tr("いま入れる物")) && banner.contains(tr("続けて入れる物")) && banner.contains(QStringLiteral("href=\"field:")), qPrintable(banner));
    auto* given = h.the<QLabel>("memberResultsGiven");
    QTRY_VERIFY(given->isVisible());
    QVERIFY2(given->text().contains(tr("まだ入っていません")), qPrintable(given->text()));
  }

  // A door is the window that answers it: the timbers their 樹種, not a strength typed by hand; the snow of the beams' details the one it is read from.
  void aDoorIsTheWindowThatAnswersIt() {
    const auto sill = app::structuralDoorOf("土台のめり込みの基準強度 Fcv（告示第1024号 第三）", "posts");
    QCOMPARE(sill.action, QStringLiteral("sillCheckAction"));
    QCOMPARE(sill.field, QStringLiteral("sillTimber"));
    const auto snow = app::structuralDoorOf("多雪区域かどうかが未入力です（柱と梁の検定の「積雪」で選びます）", "beam_details");
    QCOMPARE(snow.action, QStringLiteral("memberCheckAction"));
    QCOMPARE(snow.field, QStringLiteral("memberSnowRegion"));
  }

  // The 多雪区域 answered in 建物の重さと地震力 is written in 柱と梁の検定 by one press, with its source.
  void anAnswerGivenOnceIsNotTypedAgain() {
    House h(false);
    h.call("set_seismic_inputs", {{"heavy_snow", {{"is", false}, {"source", test::kLinkSource}}}});
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    const auto before = h.w.modeler().document().modelStamp();
    for (const char* name : {"memberSnowRegion", "postSnowRegion"}) {
      const QString field = QString::fromLatin1(name);
      app::StructuralDoor door;
      door.action = field.startsWith(QStringLiteral("post")) ? QStringLiteral("postCheckAction") : QStringLiteral("memberCheckAction");
      door.field = field;
      if (!h.w.findChild<QAction*>(door.action)) QFAIL(qPrintable(door.action));
      QString region, source;
      QVERIFY(inTheWindow([&] { app::openStructuralDoor(&h.w, door, tr("多雪区域か"), {}); }, [&](QDialog* dialog) {
        auto* label = dialog->findChild<QLabel*>(QStringLiteral("structuralDoorBanner"));
        auto* box = dialog->findChild<QComboBox*>(field);
        if (!label || !box || !label->text().contains(QStringLiteral("href=\"same:\""))) return false;
        emit label->linkActivated(QStringLiteral("same:"));
        region = box->currentData().toString();
        source = dialog->findChild<QLineEdit*>(field.left(field.size() - 6) + QStringLiteral("Source"))->text();
        return true;
      }));
      QCOMPARE(region, QStringLiteral("general"));
      QCOMPARE(source, QString::fromUtf8(test::kLinkSource));
    }
    QCOMPARE(h.w.modeler().document().modelStamp(), before);  // (the person's own 「保存」 gives it)
  }

  // What was given is told as in; and with nothing left to give, the road ends at the 計算書.
  void theRoadEndsAtTheReport() {
    House h(true);
    h.open();
    ALL_WORKED_OUT(h);
    QTRY_VERIFY_WITH_TIMEOUT(!h.the<QLabel>("memberResultsRoad")->text().contains(tr("計算中")), 120000);
    QVERIFY(h.the<QPushButton>("memberResultsReport")->isVisible());
    auto* go = h.the<QPushButton>("memberResultsRoadDoor");
    if (!h.view->steps().todo && !h.view->steps().over && !h.view->steps().next()) {
      QVERIFY(h.the<QLabel>("memberResultsRoad")->text().contains(tr("計算書を出す")));
      QCOMPARE(go->text(), tr("計算書を開く..."));
    } else {
      go = h.the<QPushButton>("memberResultsReport");
    }
    QVERIFY(inTheWindow([&] { go->click(); }, [](QDialog* dialog) {
      for (auto* box : dialog->findChildren<QComboBox*>())
        if (box->currentData().toString() == QStringLiteral("structure")) return true;
      return false;
    }));
  }
};

QTEST_MAIN(StructWalk1Gui)
#include "test_structwalk1_gui.moc"
