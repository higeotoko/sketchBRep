// Lane structgui3 (docs/lanes/structurecalc.md) on the screen: the 許容応力度計算 for the first time, from the first input to a member mended: what to give next in
// one line and one list, every door at its very field, what is over told in 3D, a proposal put in, compared and taken back in one press, and the
// members an edit changed. SBR_STRUCTGUI3_SHOTS: a folder for the pictures.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QRegularExpression>
#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>

#include "InputLinks.h"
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
  explicit House(bool whole) : House() {
    test::linkHouse(w.modeler(), call, true);
    if (whole) test::linkLoads(call), test::linkEverything(call);
  }
  House() {
    w.resize(1500, 950);
    w.show();
    api = std::make_unique<api::CommandApi>(w.modeler());
    call = [this](const std::string& c, json a) {
      const json r = json::parse(api->execute(json{{"command", c}, {"args", a}}.dump()));
      if (!r.value("ok", false)) failed += c + ": " + r.dump().substr(0, 400) + "\n";
      return r.value("result", json::object());
    };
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
  int row(const std::string& id) const {
    const auto& all = view->results().members;
    for (std::size_t i = 0; i < all.size(); ++i)
      if (all[i].id == id) return static_cast<int>(i);
    return -1;
  }
  void shot(const char* name) {
    const QByteArray to = qgetenv("SBR_STRUCTGUI3_SHOTS");
    if (to.isEmpty()) return;
    auto* panel = w.findChild<QDockWidget*>(QStringLiteral("structureDiagnosticsPanel"));
    panel->resize(480, 860);
    QTest::qWait(400);
    const QString part = QDir(QString::fromLocal8Bit(to)).filePath(QString::fromLatin1(name) + QStringLiteral(".part.png"));
    QVERIFY(w.viewport().dumpImage(part));
    const QImage seen(part);
    QFile::remove(part);
    const QImage side = panel->grab().toImage().scaledToHeight(seen.height(), Qt::SmoothTransformation);
    QImage all(seen.width() + side.width(), seen.height(), QImage::Format_RGB32);
    all.fill(Qt::white);
    QPainter paint(&all);
    paint.drawImage(0, 0, seen);
    paint.drawImage(seen.width(), 0, side);
    paint.end();
    all.save(QDir(QString::fromLocal8Bit(to)).filePath(QString::fromLatin1(name)));
  }
};
#define ALL_WORKED_OUT(h) QTRY_VERIFY_WITH_TIMEOUT(!(h).view->computing() && !(h).view->results().members.empty(), 120000)
}  // namespace

class StructGui3Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // A model with no input at all: one line says what is first, one list the rest, and 3D who waits.
  void theRoadSaysWhatToGiveNext() {
    House h(false);
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    h.open();
    ALL_WORKED_OUT(h);
    const auto& steps = h.view->steps();
    QVERIFY(steps.todo > 5);
    QVERIFY(steps.next());
    auto* road = h.the<QLabel>("memberResultsRoad");
    QVERIFY(road->text().contains(tr("あと %1 つ").arg(steps.todo)));
    QVERIFY(road->text().contains(QString::fromStdString(steps.next()->title)));
    QVERIFY(h.the<QPushButton>("memberResultsRoadDoor")->isVisible());
    QVERIFY(h.the<QLabel>("memberResultsLegend")->text().contains(tr("破線")));
    h.press("memberResultsGroup_steps");
    auto* table = h.the<QTableWidget>("memberResultsSteps");
    QVERIFY(table->isVisible());
    QVERIFY(!h.the<QTableWidget>("memberResultsTable")->isVisible());
    QVERIFY(table->currentRow() >= 0);
    // every line for a person has no word for the AI
    for (int r = 0; r < table->rowCount(); ++r) {
      table->setCurrentCell(r, 1);
      const QString text = h.the<QLabel>("memberResultsStepText")->text();
      QVERIFY2(!text.contains(QStringLiteral("AI ")) && !text.contains(QStringLiteral("set_")), qPrintable(text));
    }
    // the 梁の材: those that wait for it, of every group, are marked in 3D
    for (int r = 0; r < table->rowCount(); ++r)
      if (table->item(r, 1)->text().contains(tr("梁の材"))) table->setCurrentCell(r, 1);
    const auto beam = std::find_if(steps.steps.begin(), steps.steps.end(), [](const auto& s) { return s.id == "beam_timber"; });
    QVERIFY(beam->members > 0);
    QVERIFY(h.w.viewport().diagnosticShapeCount() >= static_cast<std::size_t>(beam->members));  // (a 基礎 of several 区画 is one of them each: lane structfig1)
    h.shot("steps.png");
    h.press("memberResultsGroup_beam");
    QVERIFY(h.the<QTableWidget>("memberResultsTable")->isVisible());
    // a member 未評価 says what makes it one that is worked out
    h.view->selectionChanged({h.view->results().members.front().id});
    const QString card = h.the<QLabel>("memberResultsCardText")->text();
    QVERIFY(card.contains(tr("これを入れると評価できます")));
    QVERIFY(card.contains(QStringLiteral("href=\"ask:")));
    h.shot("open_beam.png");
    // within the 点検 column's width, and the last line of the card is there
    QVERIFY2(h.view->minimumSizeHint().width() <= 360, qPrintable(QString::number(h.view->minimumSizeHint().width())));
    auto* text = h.the<QLabel>("memberResultsCardText");
    // at every width of the column, given here: which it came up with hung on what was worked out first (a row over it goes on over two
    // lines in the narrow one, and the card's last line was cut off by as much)
    auto* panel = h.w.findChild<QDockWidget*>(QStringLiteral("structureDiagnosticsPanel"));
    for (const int width : {360, 480, 360}) {
      h.w.resizeDocks({panel}, {width}, Qt::Horizontal);
      if (width == 360) QTRY_VERIFY2(panel->width() <= 362, qPrintable(QString::number(panel->width())));  // (how wide it gets hangs on the screen)
      QTest::qWait(100);
      text->parentWidget()->updateGeometry();  // measured again at this width: what was left from another one could be enough by chance
      QTest::qWait(100);
      QTRY_VERIFY2(text->height() >= text->heightForWidth(text->width()),
                   qPrintable(QStringLiteral("column %1: the card %2 of %3").arg(width).arg(text->height()).arg(text->heightForWidth(text->width()))));
    }
  }

  // Lane structfig1 (structverify2 1): heights less than the model's are told on the road, its door is at the button, and the button and 保存 put them right.
  void aShortWallHeightIsPutRight() {
    House h(true);
    json walls = json::parse(h.w.modeler().document().settings().wallCalculation);
    for (json& w : walls.at("walls")) w["height_mm"] = w.at("floor") == "1" ? 2800 : 2700;
    h.call("set_wall_calculation", {{"inputs", walls}});
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    h.open();
    ALL_WORKED_OUT(h);
    app::StructuralDoor door;
    std::string told;
    for (const auto& step : h.view->steps().steps)
      for (const auto& t : step.texts)
        if (told.empty() && t.text.find("「モデルの高さを入れる」") != std::string::npos) told = t.text, door = app::structuralDoorOf(t.text, t.chapter);
    QVERIFY(!told.empty());
    QCOMPARE(door.field, QStringLiteral("wallHeightsOfModel"));
    bool pressed = false;
    int saved = 0;
    QString said;
    QTimer look;
    QObject::connect(&look, &QTimer::timeout, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      auto* button = dialog ? dialog->findChild<QPushButton*>(door.field) : nullptr;
      if (!button || !button->isVisible() || pressed) return;
      pressed = true;
      button->click();
      if (!qEnvironmentVariableIsEmpty("SBR_STRUCTGUI3_SHOTS")) dialog->grab().save(QDir(qEnvironmentVariable("SBR_STRUCTGUI3_SHOTS")).filePath(QStringLiteral("wall_heights.png")));
      QVERIFY(dialog->findChild<QLabel*>(QStringLiteral("wallHeightsSaid"))->text().startsWith(QStringLiteral("16 枚の壁に")));
      for (auto* save : dialog->findChildren<QPushButton*>())
        if (save->text() == QStringLiteral("保存")) save->click(), ++saved;
      if (auto* status = dialog->findChild<QLabel*>(QStringLiteral("wallQuantityStatus"))) said = status->text();
      if (dialog->isVisible()) dialog->done(0);
    });
    look.start(50);
    const QString why = app::openStructuralDoor(&h.w, door, QString::fromStdString(told), {});
    look.stop();
    QVERIFY2(why.isEmpty() && pressed, qPrintable(why));
    QVERIFY2(saved == 1 && said.contains(QStringLiteral("保存しました")), qPrintable(said));
    walls = json::parse(h.w.modeler().document().settings().wallCalculation);
    for (const json& w : walls.at("walls")) QCOMPARE(w.at("height_mm").get<double>(), w.at("floor") == "1" ? 2944.0 : 2740.0);
  }

  // Each of the inputs asked for opens its window at its field, with what is being given at the top.
  void everyDoorIsAtItsField() {
    House h(false);
    h.open();
    ALL_WORKED_OUT(h);
    std::set<QString> been;
    QStringList wrong;
    int doors = 0;
    const doc::StructuralSteps steps = h.view->steps();
    for (const auto& step : steps.steps) {
      if (step.kind != "input") continue;
      for (const auto& t : step.texts) {
        const app::StructuralDoor door = app::structuralDoorOf(t.text, t.chapter);
        const QString about = QString::fromStdString(step.id + " / " + t.chapter + " / " + t.text.substr(0, 90)) + QStringLiteral(" -> ") + door.action + door.place + QStringLiteral("#") + door.field;
        if (!door.opens()) wrong << QStringLiteral("no door: ") + about;
        if (door.members || !been.insert(door.action + door.place + door.field).second) continue;
        bool came = false, at = false, banner = false;
        QTimer look;
        int looks = 0;
        QObject::connect(&look, &QTimer::timeout, [&] {
          auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
          if (!dialog) return;
          came = true;
          banner = banner || dialog->findChild<QLabel*>(QStringLiteral("structuralDoorBanner"));
          auto* field = door.field.isEmpty() ? nullptr : dialog->findChild<QWidget*>(door.field);
          at = door.field.isEmpty() || (field && field->isVisible() && (dialog->focusWidget() == field || field->isAncestorOf(dialog->focusWidget())));
          if ((at && banner) || ++looks > 40) {
            if (door.field == QStringLiteral("windRoughness") && !qEnvironmentVariableIsEmpty("SBR_STRUCTGUI3_SHOTS"))
              dialog->grab().save(QDir(qEnvironmentVariable("SBR_STRUCTGUI3_SHOTS")).filePath(QStringLiteral("door.png")));
            dialog->done(0);
          }
        });
        look.start(30);
        const QString why = app::openStructuralDoor(&h.w, door, QString::fromStdString(t.text), t.members);
        look.stop();
        if (!why.isEmpty()) {  // the site's values need the 敷地境界 first: said, never silent
          if (door.place != QStringLiteral("site_values") || !why.contains(tr("敷地境界"))) wrong << why + QStringLiteral(": ") + about;
          continue;
        }
        ++doors;
        if (!came || !at || !banner) wrong << QStringLiteral("%1%2%3: ").arg(came ? "" : "[no window]", at ? "" : "[not at the field]", banner ? "" : "[no banner]") + about;
      }
    }
    QVERIFY(doors > 15);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QStringLiteral("\n"))));
    // the 金物's marks are chosen at the columns, not in a window
    for (const auto& step : steps.steps)
      if (step.id == "joint_marks" && !step.texts.empty()) {
        QVERIFY(app::openStructuralDoor(&h.w, app::structuralDoorOf(step.texts.front().text, step.texts.front().chapter), QString(), step.texts.front().members).isEmpty());
        QVERIFY(!h.w.selection().empty() && h.w.selection().size() <= step.texts.front().members.size());
        for (const auto& id : h.w.selection()) QVERIFY(h.w.modeler().document().find(id)->attributes.at("kind").find("column") != std::string::npos);  // (lane structux1: not the walls that wait too)
      }
  }

  // Over: what, how much and under which load on the model; a proposal put in, compared, taken back in one press, and kept.
  void overMendedComparedAndTakenBack() {
    House h(true);
    h.call("set_column_post_check", {{"columns", {{"member:column/4/0/1", {{"section_factor", 0.4}, {"source", test::kLinkSource}}}}}});
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    h.open();
    h.press("memberResultsGroup_column");
    ALL_WORKED_OUT(h);
    QCOMPARE(h.view->group(), std::string("column"));
    const auto* at = &h.view->results().members.front();
    QCOMPARE(at->status, std::string("over"));
    const std::string id = at->id;
    const double was = at->ratio.value();
    const QString what = QString::fromStdString(at->findings.front().what), load = QString::fromStdString(at->findings.front().load);
    emit h.the<QTableWidget>("memberResultsTable")->cellClicked(0, 0);
    const auto labels = h.w.viewport().diagnosticLabelTexts();
    QVERIFY(std::any_of(labels.begin(), labels.end(), [&](const QString& t) { return t.startsWith(QStringLiteral("×")) && t.contains(what) && t.contains(load); }));
    QVERIFY(h.the<QLabel>("memberResultsCardText")->text().contains(what.toHtmlEscaped()));
    h.shot("over.png");
    h.press("memberResultsMend");
    QTRY_VERIFY_WITH_TIMEOUT(!h.fixes().isEmpty(), 240000);
    QVERIFY(h.fixes().first()->text().contains(QString::number(was, 'f', 2) + tr(" → ")));
    h.shot("proposals.png");
    const auto sequence = h.w.modeler().history().undoCount();
    h.fixes().first()->click();
    QTRY_COMPARE_WITH_TIMEOUT(h.w.modeler().history().undoCount(), sequence + 1, 60000);
    ALL_WORKED_OUT(h);
    auto* bar = h.the<QWidget>("memberResultsCompare");
    QVERIFY(bar->isVisible());
    QVERIFY(!h.view->changes().empty());
    const QString told = h.the<QLabel>("memberResultsCompareText")->text();
    QVERIFY2(told.contains(tr("直った")) && told.contains(QString::number(was, 'f', 2)), qPrintable(told));
    QVERIFY(h.the<QPushButton>("memberResultsTakeBack")->isVisible());
    const std::size_t all = h.w.viewport().diagnosticLabelTexts().size();
    h.the<QCheckBox>("memberResultsChangedOnly")->setChecked(true);
    const auto changed = h.w.viewport().diagnosticLabelTexts();
    QVERIFY(changed.size() < all && !changed.empty());
    QVERIFY(std::any_of(changed.begin(), changed.end(), [&](const QString& t) { return t.contains(tr("（前 × ")); }));
    h.shot("compared.png");
    // taken back: at once, with the numbers of before
    h.press("memberResultsTakeBack");
    QCOMPARE(h.w.modeler().history().undoCount(), sequence);
    QVERIFY(!bar->isVisible());
    QCOMPARE(h.view->results().find(id)->status, std::string("over"));
    QCOMPARE(h.view->results().find(id)->ratio.value(), was);
    QCOMPARE(h.w.viewport().diagnosticLabelTexts().size(), all);
    QVERIFY(h.view->changes().empty());
  }

  // One's own section: tried on a copy with its numbers, then put in and kept.
  void onesOwnSectionIsTriedAndKept() {
    House h(true);
    h.open();
    ALL_WORKED_OUT(h);
    int at = -1;
    for (std::size_t i = 0; i < h.view->results().members.size(); ++i)
      if (h.view->results().members[i].status != "not_evaluated" && at < 0) at = static_cast<int>(i);
    QVERIFY(at >= 0);
    emit h.the<QTableWidget>("memberResultsTable")->cellClicked(at, 0);
    auto* sections = h.the<QComboBox>("memberResultsSection");
    QVERIFY(sections->isVisible());
    QVERIFY(sections->count() > 3);
    QVERIFY(!sections->currentText().contains(tr("（今）")));  // the next deeper one is offered
    const auto before = h.w.modeler().document().modelStamp();
    h.press("memberResultsSectionTry");
    QTRY_VERIFY_WITH_TIMEOUT(!h.fixes().isEmpty(), 240000);
    QCOMPARE(h.w.modeler().document().modelStamp(), before);  // a copy's
    h.fixes().first()->click();
    QTRY_VERIFY_WITH_TIMEOUT(h.w.modeler().document().modelStamp() != before, 60000);
    ALL_WORKED_OUT(h);
    QVERIFY(h.the<QWidget>("memberResultsCompare")->isVisible());
    h.press("memberResultsKeep");
    QVERIFY(!h.the<QWidget>("memberResultsCompare")->isVisible());
    QVERIFY(h.view->changes().empty());
    for (const auto& t : h.w.viewport().diagnosticLabelTexts()) QVERIFY(!t.contains(tr("（前 ")));
    // an edit from elsewhere is compared too, with nothing to take back here
    h.w.modeler().undo();
    ALL_WORKED_OUT(h);
    QTRY_VERIFY_WITH_TIMEOUT(!h.view->changes().empty(), 120000);
    QVERIFY(!h.the<QPushButton>("memberResultsTakeBack")->isVisible());
    QVERIFY(h.the<QWidget>("memberResultsCompare")->isVisible());
  }

  // The entry (構造の確かめ方): one button from there to 「入れる順」.
  void fromTheEntryToTheRoad() {
    House h(false);
    QTimer::singleShot(0, &h.w, [] {
      if (auto* dialog = QApplication::activeModalWidget())
        if (auto* road = dialog->findChild<QPushButton*>(QStringLiteral("structuralRouteSteps"))) return road->click();
      if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) dialog->reject();
    });
    h.w.findChild<QAction*>(QStringLiteral("structuralRouteAction"))->trigger();
    QTRY_VERIFY((h.view = h.w.findChild<app::MemberResultsView*>(QStringLiteral("memberResultsView"))) != nullptr);
    QTRY_VERIFY(h.the<QTableWidget>("memberResultsSteps")->isVisible());
    QVERIFY(!QApplication::activeModalWidget());
    ALL_WORKED_OUT(h);
    // the step in hand is seen, however many are done above it (docs/lanes/structurecalc.md §15)
    auto* steps = h.the<QTableWidget>("memberResultsSteps");
    QTRY_VERIFY(steps->currentItem());
    QTRY_VERIFY(steps->viewport()->rect().contains(steps->visualItemRect(steps->currentItem()).center()));
  }

  // Lane structux1 (docs/lanes/structurecalc.md): walls alone: the page has the button that makes the frame, and then asks for the 耐力壁 and the 基礎 themselves.
  void fromTheWallsAlone() {
    House h;
    h.open();
    QTRY_VERIFY_WITH_TIMEOUT(!h.view->computing(), 120000);
    auto* door = h.the<QPushButton>("memberResultsRoadDoor");
    QTRY_VERIFY(door->isVisible());
    QCOMPARE(door->text(), tr("架構を作る..."));
    h.call("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"height", 2700}, {"base", 600}, {"type", "interior_board"}});
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    QTRY_COMPARE_WITH_TIMEOUT(door->text(), tr("壁から架構を作る"), 120000);
    QTRY_VERIFY_WITH_TIMEOUT(door->isVisible(), 120000);
    QVERIFY(!h.the<QPushButton>("memberResultsWorst")->isVisible());
    h.press("memberResultsGroup_wall");
    QTRY_VERIFY_WITH_TIMEOUT(h.the<QLabel>("memberResultsState")->text().contains(QStringLiteral("go:bearingWallAction")), 120000);
    QVERIFY(h.w.findChild<QAction*>(QStringLiteral("bearingWallAction")) && h.w.findChild<QAction*>(QStringLiteral("foundationMatAction")));
    h.shot("walls_alone.png");
    const json seen = h.call("generate_frame", {{"from_walls", true}, {"preview", true}});
    h.call("generate_frame", {{"from_walls", true}, {"preview", false}, {"expected_revision", seen.value("revision", json(-1))}});
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    h.press("memberResultsGroup_beam");
    ALL_WORKED_OUT(h);
    QVERIFY(h.view->changes().empty());  // from nothing: nothing to compare
    QVERIFY(!h.the<QWidget>("memberResultsCompare")->isVisible());
    QCOMPARE(h.view->steps().next()->id, std::string("bearing_walls"));
    QCOMPARE(app::structuralDoorOf(h.view->steps().next()->texts.front().text, h.view->steps().next()->texts.front().chapter).action, QStringLiteral("bearingWallAction"));
  }

  // The least margin (or the worst) in one press while inputs are still to give; another file is not compared with the one before.
  void theWorstPlaceAndAnotherFile() {
    House h(true);
    h.call("set_column_post_check", {{"columns", {{"member:column/4/0/1", {{"section_factor", 0.4}, {"source", test::kLinkSource}}}}}});
    h.open();
    ALL_WORKED_OUT(h);
    double most = 0;
    for (const char* group : {"beam", "column", "wall", "foundation"}) {
      h.view->showGroup(group);
      ALL_WORKED_OUT(h);
      for (const auto& m : h.view->results().members)
        if (m.status == "over") most = std::max(most, m.ratio.value_or(0));
    }
    QVERIFY(most > 1);
    auto* worst = h.the<QPushButton>("memberResultsWorst");
    auto* go = worst->isVisible() ? worst : h.the<QPushButton>("memberResultsRoadDoor");  // (with no input left the road's own button goes there)
    QCOMPARE(go->text(), tr("悪い所へ"));
    go->click();
    QVERIFY(h.the<QLabel>("memberResultsCardText")->text().contains(QString::number(most, 'f', 2)));
    QVERIFY(!h.w.selection().empty());
    QTemporaryDir folder;
    const QString file = folder.filePath(QStringLiteral("other.sbr"));
    h.call("save_copy", {{"path", file.toStdString()}});
    QVERIFY2(h.failed.empty(), h.failed.c_str());
    h.w.modeler().history().markClean();
    QVERIFY(h.w.openFile(file));
    ALL_WORKED_OUT(h);
    QVERIFY(h.view->changes().empty());
    QVERIFY(!h.the<QWidget>("memberResultsCompare")->isVisible());
    // the first edit of the file just opened is compared with it
    h.call("set_column_post_check", {{"columns", {{"member:column/4/0/1", {{"section_factor", 0.9}, {"source", test::kLinkSource}}}}}});
    QTRY_VERIFY_WITH_TIMEOUT(!h.view->changes().empty(), 120000);
  }

  // A 筋かい or a 面材 waits with the column for the 金物: the columns alone are chosen, or the attributes have no field for them.
  void theHardwareIsChosenAtTheColumnsAlone() {
    House h(false);
    std::vector<doc::ObjectId> both;
    std::size_t columns = 0;
    for (const auto& o : h.w.modeler().document().objects())
      if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && o.attributes.count("frame_key") && (kind->second == "column" || kind->second == "brace" || kind->second == "wall_panel" || kind->second == "sill")) both.push_back(o.id), columns += kind->second == "column";
    QVERIFY(columns > 0 && both.size() > columns);
    QVERIFY(app::openStructuralDoor(&h.w, app::structuralDoorOf("付けた金物の接合方法（表三の記号）", "joints"), QString(), both).isEmpty());
    QCOMPARE(h.w.selection().size(), columns);
    // no word for the AI is left in what a person reads
    for (const char* t : {"柱脚のほぞ穴の面積（tenon。無い時は 0）", "土台のめり込みの基準強度 Fcv（bearing.sill：告示第1024号 第三）", "倍率（braces の brace_45x90。告示1100号）", "風を受ける幅 wind_width_mm を入れます"}) {
      const QString words = app::withoutAiWords(QString::fromUtf8(t));
      QVERIFY2(!words.contains(QRegularExpression(QStringLiteral("[a-z]{4}"))), qPrintable(words));
    }
  }

  // By hand: a copy of one's own model (SBR_STRUCTGUI3_MODEL), with a file of commands as its inputs (SBR_STRUCTGUI3_CALLS): the same road, in pictures.
  void aModelOfOnesOwn() {
    const QString model = qEnvironmentVariable("SBR_STRUCTGUI3_MODEL");
    if (model.isEmpty()) QSKIP("SBR_STRUCTGUI3_MODEL is not given");
    House h;
    QVERIFY(h.w.openFile(model));
    h.open();
    ALL_WORKED_OUT(h);
    qInfo() << "before:" << h.view->steps().todo << "steps," << h.view->steps().over << h.view->steps().open << h.view->steps().within;
    h.press("memberResultsGroup_steps");
    h.shot("own_before.png");
    QFile calls(qEnvironmentVariable("SBR_STRUCTGUI3_CALLS"));
    if (!calls.open(QIODevice::ReadOnly)) return;
    const json all = json::parse(calls.readAll().toStdString());
    h.w.modeler().history().beginGroup("inputs");
    for (const auto& c : all) h.call(c.at("command"), c.at("args"));
    h.w.modeler().history().endGroup();
    qInfo() << h.failed.c_str();
    ALL_WORKED_OUT(h);
    qInfo() << "after:" << h.view->steps().todo << "steps," << h.view->steps().over << h.view->steps().open << h.view->steps().within << "changed" << h.view->changes().size();
    for (const auto& s : h.view->steps().steps)
      if (s.state == "todo") qInfo().noquote() << QString::fromStdString(s.id + " " + s.kind + " ") << s.members << s.texts.size();
    h.shot("own_steps.png");
    h.press("memberResultsGroup_beam");
    emit h.the<QTableWidget>("memberResultsTable")->cellClicked(0, 0);
    h.shot("own_beam.png");
    qInfo() << "least width" << h.view->minimumSizeHint().width();
  }
};
QTEST_MAIN(StructGui3Gui)
#include "test_structgui3_gui.moc"
