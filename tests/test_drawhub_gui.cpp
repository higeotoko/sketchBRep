// Lane drawhub (docs/lanes/drawhub.md) on the screen: ファイル › 図面一式 is the one door of the drawing set: its window
// shows every sheet (small pictures, ◀ ▶), the check's marks on the paper (a red disc clicked takes the word; cleared, the
// count goes down), writes the set as it is shown (PDF, DXF, JWW) and opens the set's settings (paper, scales, pens).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextLayout>
#include <QGlyphRun>
#include <QRawFont>
#include <QTimer>
#include <QImage>
#include <functional>
#include <QFontInfo>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "SheetLayoutDialog.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/LabelEdits.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SubmissionControl.h"
using namespace sbr;
using json = nlohmann::json;

class DrawHubGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Lane dxffix1 (docs/lanes/dxffix1.md): the PDF writes the words as they are (no Shift_JIS): every character that a DXF
  // or JWW writes another way has a shape in the PDF's font or the one Qt takes for it.
  void thePdfHasAShapeForEveryCharacter() {
    if (!QFontInfo(QFont(QStringLiteral("MS Gothic"))).exactMatch()) QSKIP("MS Gothic is not on this machine (the PDFs are made on Windows)");
    QFont font(QStringLiteral("MS Gothic"));
    font.setStyleHint(QFont::SansSerif);
    font.setPixelSize(100);
    const QString text = QStringLiteral("²³⁴·–—−〜›≤≥≈⊕⇄▸㎠㎡√①框鏝髙﨑");
    QTextLayout layout(text, font);
    layout.beginLayout();
    layout.createLine();
    layout.endLayout();
    int shapes = 0;
    for (const QGlyphRun& run : layout.glyphRuns())
      for (const quint32 glyph : run.glyphIndexes()) {
        QVERIFY2(glyph != 0, qPrintable(run.rawFont().familyName()));
        ++shapes;
      }
    QCOMPARE(shapes, static_cast<int>(text.size()));
  }

  // オーナー 2026-12-11「一旦はプレビューを通して、諸々修正確認してから、それぞれの書き出しがあるようにしたい」: the File menu
  // has one door of the set, 図面一式..., which opens the preview; no menu item writes the set. The actions the menu had
  // keep their names (in no menu); the ones that wrote the set open the preview, put together the same way.
  void theOneDoorOpensThePreview() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto* door = w.findChild<QAction*>(QStringLiteral("sheetLayoutAction"));
    QVERIFY(door);
    QCOMPARE(door->text(), QStringLiteral("図面一式..."));
    QMenu* file = nullptr;
    for (QAction* a : w.menuBar()->actions())
      if (a->menu() && a->menu()->actions().contains(door)) file = a->menu();
    QVERIFY2(file, "図面一式... is not in a menu of the bar");
    for (const char* name : {"exportDrawingSetAction", "exportDrawingSetWithTablesAction", "exportDrawingSetCombinedAction",
                             "drawingPaper_A3", "drawingPaper_A2", "drawingPaper_auto", "sheetScaleAction", "drawingPenAction",
                             "sectionDrawingsAction", "detailDrawingsAction", "exportDrawingAction", "showSitePlanAction",
                             "areaEvidenceAction"}) {
      const auto found = w.findChildren<QAction*>(QString::fromLatin1(name));
      QVERIFY2(found.size() == 1, name);
      QVERIFY2(found.front()->associatedObjects().isEmpty(), name);  // in no menu, no bar
    }
    // No item of any menu writes the set (図面一式を書き出す) or opens the old layout window by its old name.
    std::function<void(QMenu*)> look = [&look](QMenu* menu) {
      for (QAction* a : menu->actions()) {
        QVERIFY2(!a->text().contains(QStringLiteral("図面一式を書き出す")), qPrintable(a->text()));
        QVERIFY2(!a->text().contains(QStringLiteral("紙のレイアウト")), qPrintable(a->text()));
        if (a->menu()) look(a->menu());
      }
    };
    for (QAction* a : w.menuBar()->actions())
      if (a->menu()) look(a->menu());
    // What wrote the set at once now opens the preview (put together the same way).
    QTimer::singleShot(0, &w, [&w] {
      for (QWidget* top : QApplication::topLevelWidgets())
        if (auto* d = qobject_cast<QDialog*>(top); d && d->objectName() == QStringLiteral("sheetLayoutDialog") && d->isVisible()) {
          auto* box = d->findChild<QComboBox*>(QStringLiteral("sheetLayoutArrangement"));
          if (box && box->currentData().toInt() == 2) d->setProperty("seenCombined", true);
          static_cast<app::SheetLayoutDialog*>(d)->refreshNow();
          w.setProperty("previewOpened", d->property("seenCombined"));
          d->reject();
          return;
        }
    });
    w.findChild<QAction*>(QStringLiteral("exportDrawingSetCombinedAction"))->trigger();
    QVERIFY(w.property("previewOpened").toBool());
  }

  void theSetIsLookedAtClearedAndWritten() {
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
    // A U open to the south with a row of closets (their names go to the margin) and a living room.
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {2730, 0}, {2730, 3640}, {5460, 3640}, {5460, 0}, {8190, 0}, {8190, 6370}, {0, 6370}, {0, 0}}},
                       {"thickness", 120}, {"height", 2800}});
    ok("create_wall", {{"points", {{0, 5460}, {8190, 5460}}}, {"thickness", 105}, {"height", 2800}});
    for (const double x : {910.0, 1820.0, 2730.0, 3640.0})
      ok("create_wall", {{"points", {{x, 5460}, {x, 6370}}}, {"thickness", 105}, {"height", 2800}});
    for (int k = 0; k < 4; ++k) ok("create_room", {{"at", {455 + 910 * k, 5915}}, {"name", "物入" + std::to_string(k + 1)}});
    ok("create_room", {{"at", {6800, 3000}}, {"name", "居間"}});
    const QString plan = QStringLiteral("1FL 平面図");
    const QString shots = qEnvironmentVariable("SBR_DRAWHUB_SHOTS");

    // As it is made: the plan's marks, before anything is moved.
    int baseSheet = 0, baseAll = 0;
    {
      app::SheetLayoutDialog dialog(m, doc::DrawingSetSpec{}, &w);
      dialog.resize(1440, 900);
      dialog.show();
      QVERIFY(QTest::qWaitForWindowExposed(&dialog));
      dialog.refreshNow();
      QVERIFY(dialog.showSheet(plan));
      baseSheet = dialog.issuesOnSheet();
      baseAll = dialog.issuesInAll();
      QCOMPARE(dialog.issuesAtFirst(), baseAll);
    }

    // A word put on another (as an overlap the automatic places leave): the living room's name onto a closet's.
    const json labels = ok("drawing_labels", {{"sheet", plan.toStdString()}});
    json living, closet;
    for (const json& l : labels.at("sheets").at(0).at("labels")) {
      const std::string text = l.value("text", "");
      if (living.is_null() && text.find("居間") != std::string::npos) living = l;
      if (closet.is_null() && text.find("物入3") != std::string::npos) closet = l;
    }
    QVERIFY(!living.is_null() && !closet.is_null());
    const std::string key = living.at("key");
    const double dx = closet.at("at")[0].get<double>() - living.at("at")[0].get<double>();
    const double dy = closet.at("at")[1].get<double>() - living.at("at")[1].get<double>();
    ok("set_label_position", {{"key", key}, {"offset", {living.at("offset")[0].get<double>() + dx, living.at("offset")[1].get<double>() + dy}}});

    app::SheetLayoutDialog dialog(m, doc::DrawingSetSpec{}, &w);
    int scalesOpened = 0;
    app::DrawingSetHub hub;
    hub.sheetScales = [&scalesOpened] { ++scalesOpened; };
    dialog.setHub(hub);
    dialog.resize(1440, 900);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.refreshNow();
    QVERIFY(dialog.pages() > 3);

    // Every sheet as a small picture; paging with ◀ ▶.
    auto* list = dialog.findChild<QListWidget*>(QStringLiteral("sheetLayoutSheets"));
    QVERIFY(list && list->count() == dialog.pages());
    QTRY_VERIFY_WITH_TIMEOUT(!list->item(list->count() - 1)->icon().isNull(), 20000);
    QVERIFY(dialog.showPage(0));
    auto* next = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutNextPage"));
    auto* prev = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutPrevPage"));
    auto* page = dialog.findChild<QLabel*>(QStringLiteral("sheetLayoutPage"));
    QVERIFY(next && prev && page);
    QVERIFY(!prev->isEnabled());
    next->click();
    QCOMPARE(dialog.page(), 1);
    QCOMPARE(page->text(), QStringLiteral("2 / %1 枚").arg(dialog.pages()));
    prev->click();
    QCOMPARE(dialog.page(), 0);

    // The plan: one mark more than as made; its row says so.
    QVERIFY(dialog.showSheet(plan));
    QVERIFY2(dialog.issuesOnSheet() > baseSheet, qPrintable(QStringLiteral("%1 <= %2").arg(dialog.issuesOnSheet()).arg(baseSheet)));
    QVERIFY(dialog.issuesInAll() > baseAll);
    const int first = dialog.issuesAtFirst();
    QCOMPARE(first, dialog.issuesInAll());
    QVERIFY(list->currentItem() && list->currentItem()->text().contains(QStringLiteral("⚠")));
    auto* left = dialog.findChild<QLabel*>(QStringLiteral("sheetLayoutIssues"));
    QVERIFY(left && left->text().contains(QString::number(first)));

    // A red disc clicked: its word is taken (the one moved onto the other: its mark, or the closet's, which it covers).
    QWidget* canvas = dialog.canvas();
    int taken = -1;
    for (int i = 0; i < dialog.issuesOnSheet() && taken < 0; ++i) {
      const auto at = dialog.issueOnCanvas(i);
      QVERIFY(at.has_value());
      if (!canvas->rect().contains(*at)) continue;
      QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, *at);
      if (dialog.selectedKey() == key) taken = i;
    }
    if (taken < 0) {  // the living room's own words may not carry the mark: then the mark is on what it covers
      for (int i = 0; i < 2 * dialog.issuesInAll() && dialog.selectedKey() != key; ++i) dialog.goToIssue(true);
      QVERIFY2(dialog.selectedKey() == key || dialog.currentIssue() >= 0, "no mark takes the word");
    } else {
      QCOMPARE(dialog.currentIssue(), taken);
      QVERIFY(dialog.statusText().contains(QStringLiteral("件目")));
    }
    if (!shots.isEmpty()) dialog.grab().save(shots + QStringLiteral("/drawhub-1-mark-taken.png"));

    // Dragged away by the mouse: off the closet's name, onto the open floor of the living room (down and right).
    dialog.canvas()->setFocus();
    if (const auto word = dialog.wordOnCanvas(key)) {
      const auto steps = m.history().undoCount();
      QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, *word);
      QTest::mouseMove(canvas, *word + QPoint(10, 10));
      QTest::mouseMove(canvas, *word + QPoint(30, 30));
      QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, *word + QPoint(30, 30));
      QCOMPARE(m.history().undoCount(), steps + 1);
    }
    // Then back where the drawing puts it (the panel's button): the overlap is gone, the count goes down, the bar fills.
    dialog.refreshNow();
    QVERIFY(dialog.showSheet(plan));
    auto* canvasWord = dialog.canvas();
    Q_UNUSED(canvasWord);
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, *dialog.wordOnCanvas(key));
    QCOMPARE(dialog.selectedKey(), key);
    auto* automatic = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutAutomatic"));
    QVERIFY(automatic && automatic->isEnabled());
    automatic->click();
    dialog.refreshNow();
    QVERIFY(dialog.showSheet(plan));
    QCOMPARE(dialog.issuesOnSheet(), baseSheet);
    QCOMPARE(dialog.issuesInAll(), baseAll);
    QCOMPARE(dialog.issuesAtFirst(), first);
    auto* bar = dialog.findChild<QProgressBar*>(QStringLiteral("sheetLayoutProgress"));
    QVERIFY(bar && bar->value() == first - baseAll && bar->value() > 0);
    QVERIFY(left->text().contains(baseAll ? QString::number(baseAll) : QStringLiteral("残っていません")));
    if (!shots.isEmpty()) dialog.grab().save(shots + QStringLiteral("/drawhub-2-cleared.png"));

    // The settings of the set from the row above the paper: the window asked for, the set made again.
    auto* scales = dialog.findChild<QAction*>(QStringLiteral("sheetLayoutScales"));
    QVERIFY(scales && scales->isEnabled());
    QVERIFY(!dialog.findChild<QAction*>(QStringLiteral("sheetLayoutPen"))->isEnabled());  // not given: not offered
    scales->trigger();
    QCOMPARE(scalesOpened, 1);
    QVERIFY(dialog.computing());
    dialog.refreshNow();

    // Written as shown: one PDF; a DXF and a JWW per sheet (not over files that are there).
    QTemporaryDir out;
    QVERIFY(out.isValid());
    const auto pdf = dialog.exportPdf(out.filePath(QStringLiteral("set.pdf")));
    QVERIFY2(pdf, pdf ? "" : pdf.error().c_str());
    QCOMPARE(*pdf, dialog.pages());
    QVERIFY(QFileInfo(out.filePath(QStringLiteral("set.pdf"))).size() > 1000);
    QDir(out.path()).mkdir(QStringLiteral("dxf"));
    const auto dxf = dialog.exportFiles(out.filePath(QStringLiteral("dxf")), QStringLiteral("dxf"));
    QVERIFY2(dxf, dxf ? "" : dxf.error().c_str());
    QCOMPARE(QDir(out.filePath(QStringLiteral("dxf"))).entryList({QStringLiteral("*.dxf")}).size(), dialog.pages());
    QVERIFY(!dialog.exportFiles(out.filePath(QStringLiteral("dxf")), QStringLiteral("dxf")));  // there already
    QDir(out.path()).mkdir(QStringLiteral("jww"));
    QVERIFY(dialog.exportFiles(out.filePath(QStringLiteral("jww")), QStringLiteral("jww")));
    // Pictures of the papers (200 dpi): an A3 sheet about 3307 x 2339 dots.
    QDir(out.path()).mkdir(QStringLiteral("png"));
    QVERIFY(dialog.exportFiles(out.filePath(QStringLiteral("png")), QStringLiteral("png")));
    const QStringList pictures = QDir(out.filePath(QStringLiteral("png"))).entryList({QStringLiteral("*.png")});
    QCOMPARE(pictures.size(), dialog.pages());
    const QImage picture(out.filePath(QStringLiteral("png/")) + pictures.front());
    QVERIFY(!picture.isNull() && picture.width() > 1500);
    // At the right end of the bar: what is left of the check.
    auto* badge = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutBarIssues"));
    QVERIFY(badge && !badge->text().isEmpty());

    // Put together otherwise (the plans on one sheet, the elevations and sections on another): fewer sheets.
    const int sheets = dialog.pages();
    dialog.setArrangement(2);
    QCOMPARE(dialog.arrangement(), 2);
    dialog.refreshNow();
    QVERIFY(dialog.pages() < sheets);
    if (!shots.isEmpty()) dialog.grab().save(shots + QStringLiteral("/drawhub-3-combined.png"));
  }

  // Lane twozones1 (docs/406 その 30・46 の G): what does not fit when built as drawn is said on the screen before the set is written
  // out, for the application set only.
  void whatDoesNotFitIsSaidBeforeTheSetIsWritten() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(doc::loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_n.sbr"));
    const QString line = QString::fromStdString(doc::doesNotFitLine(doc::doesNotFit(m.document())));
    QVERIFY(!line.isEmpty());
    app::SheetLayoutDialog dialog(m, doc::DrawingSetSpec{}, &w);
    dialog.resize(1440, 900);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* purpose = dialog.findChild<QComboBox*>(QStringLiteral("sheetLayoutPurpose"));
    auto* status = dialog.findChild<QLabel*>(QStringLiteral("sheetLayoutStatus"));
    QVERIFY(purpose && status);
    purpose->setCurrentIndex(purpose->findData(QStringLiteral("submit")));
    dialog.refreshNow();
    QVERIFY2(status->text().contains(line), qPrintable(status->text()));
    QVERIFY(status->isVisible());
    purpose->setCurrentIndex(purpose->findData(QStringLiteral("all")));
    dialog.refreshNow();
    QVERIFY2(!status->text().contains(line), qPrintable(status->text()));
  }
  // Lane submitset (docs/lanes/submitset.md): 「出す範囲」 beside まとめ方. A timber house checked by the specification rules
  // (特定木造建築物): the application's set (提出用) has no framing plan nor 軸組図; the kept set (保存用) has every sheet.
  void thePurposeChoosesTheSheets() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json made = json::parse(api.execute(json{{"command", "generate_frame"},
                                                   {"args", {{"preview", false}, {"expected_revision", m.history().revision()},
                                                             {"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"}}}}}}
                                                  .dump()));
    QVERIFY2(made.value("ok", false), made.dump().substr(0, 400).c_str());
    QVERIFY(m.setProjectOutline({{"structural_method", "specification"}, {"structure", "木造"}}));
    app::SheetLayoutDialog dialog(m, doc::DrawingSetSpec{}, &w);
    dialog.resize(1440, 900);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* purpose = dialog.findChild<QComboBox*>(QStringLiteral("sheetLayoutPurpose"));
    QVERIFY(purpose);
    QCOMPARE(purpose->count(), 6);  // lane ceiling1: 実施図, lane report1: 構造計算書, lane structfig1: 構造図だけ
    QCOMPARE(QString::fromStdString(dialog.purpose()), QStringLiteral("all"));  // as before
    dialog.refreshNow();
    const int whole = dialog.pages();
    QVERIFY(whole > 10);
    // Chosen on the screen as a person would: made again with fewer sheets.
    purpose->setCurrentIndex(purpose->findData(QStringLiteral("submit")));
    QCOMPARE(QString::fromStdString(dialog.purpose()), QStringLiteral("submit"));
    dialog.refreshNow();
    auto* list = dialog.findChild<QListWidget*>(QStringLiteral("sheetLayoutSheets"));
    QVERIFY(list);
    // Lane forms1: the application and kept sets begin with the 確認申請書・建築計画概要書 (the whole set has none).
    const auto formPages = [&] {
      int n = 0;
      bool first = false;
      for (int k = 0; k < list->count(); ++k) {
        const QString text = list->item(k)->text();
        // lane otherlaw1: and the table 「その他の申請・届出」 (the application and kept sets only)
        if (text.contains(QStringLiteral("確認申請書（")) || text.contains(QStringLiteral("建築計画概要書（")) ||
            text.contains(QStringLiteral("その他の申請・届出")))
          ++n;
        first |= text.contains(QStringLiteral("確認申請書（第一面）"));
      }
      return first ? n : -1;
    };
    const int submitForms = formPages();
    QVERIFY2(submitForms > 8, qPrintable(QString::number(submitForms)));
    QVERIFY2(dialog.pages() - submitForms < whole, qPrintable(QStringLiteral("%1 / %2").arg(dialog.pages()).arg(whole)));
    for (int k = 0; k < list->count(); ++k) {
      const QString text = list->item(k)->text();
      QVERIFY2(!text.contains(QStringLiteral("床伏図")) && !text.contains(QStringLiteral("軸組図")), qPrintable(text));
    }
    // Lane submitset (模擬審査 S-1): words left 未入力 here; with 「未入力が残る時は書き出さない」 nothing is written, without it
    // the set is written (its cover says 未完).
    auto* stop = dialog.findChild<QCheckBox*>(QStringLiteral("sheetLayoutStopUnfinished"));
    QVERIFY(stop);
    QTemporaryDir out;
    QVERIFY(out.isValid());
    stop->setChecked(true);
    const auto refused = dialog.exportPdf(out.filePath(QStringLiteral("stopped.pdf")));
    QVERIFY(!refused);
    QVERIFY(!QFileInfo::exists(out.filePath(QStringLiteral("stopped.pdf"))));
    stop->setChecked(false);
    const auto written = dialog.exportPdf(out.filePath(QStringLiteral("written.pdf")));
    // Lane oneanswer1 (B-5): what the app did not check, beside the application set, and the line that says so.
    const QString control = out.filePath(QStringLiteral("控え-1_written_アプリが照らしていない物の一覧.pdf"));
    QVERIFY2(QFileInfo(control).size() > 1000, qPrintable(QDir(out.path()).entryList().join(QLatin1Char(' '))));
    QVERIFY2(dialog.controlSheetSaid().contains(QStringLiteral("提出しない控え")), qPrintable(dialog.controlSheetSaid()));
    QVERIFY2(written, written ? "" : written.error().c_str());
    // The kept set: every sheet again.
    dialog.setPurpose("keep");
    QCOMPARE(purpose->currentData().toString(), QStringLiteral("keep"));
    dialog.refreshNow();
    const int keptForms = formPages();
    QVERIFY2(keptForms > 8, qPrintable(QString::number(keptForms)));
    QCOMPARE(dialog.pages() - keptForms, whole);
    // Lane bugfix2 (コードレビュー 9): 元に戻す in the window puts the project's choice back, and the window follows it (the
    // choice shown and the set written).
    auto* undo = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutUndo"));
    QVERIFY(undo);
    undo->click();
    QCOMPARE(QString::fromStdString(doc::drawingChoices(m.document()).drawingSetPurpose), QStringLiteral("submit"));
    QCOMPARE(QString::fromStdString(dialog.purpose()), QStringLiteral("submit"));
    QCOMPARE(purpose->currentData().toString(), QStringLiteral("submit"));
    dialog.refreshNow();
    QVERIFY(dialog.pages() - formPages() < whole);
  }

  // For looking at a real project (not run unless SBR_DRAWHUB_EXAMPLE names a copy of one, and SBR_DRAWHUB_SHOTS a folder):
  // the window on it, the first mark taken; nothing saved.
  void anExampleIsLookedAt() {
    const QString path = qEnvironmentVariable("SBR_DRAWHUB_EXAMPLE"), shots = qEnvironmentVariable("SBR_DRAWHUB_SHOTS");
    if (path.isEmpty() || shots.isEmpty()) QSKIP("SBR_DRAWHUB_EXAMPLE / SBR_DRAWHUB_SHOTS not given");
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openFile(path));
    app::SheetLayoutDialog dialog(w.modeler(), doc::DrawingSetSpec{}, &w);
    dialog.resize(1440, 900);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.refreshNow();
    auto* list = dialog.findChild<QListWidget*>(QStringLiteral("sheetLayoutSheets"));
    QTRY_VERIFY_WITH_TIMEOUT(!list->item(list->count() - 1)->icon().isNull(), 120000);
    qInfo("sheets %d, marks %d", dialog.pages(), dialog.issuesInAll());
    dialog.grab().save(shots + QStringLiteral("/example-1-opened.png"));
    if (dialog.goToIssue(true)) {
      qInfo("first mark on page %d (%d on it)", dialog.page() + 1, dialog.issuesOnSheet());
      dialog.grab().save(shots + QStringLiteral("/example-2-mark-taken.png"));
    }
  }
};

// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-drawhub-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(DrawHubGui)
#include "test_drawhub_gui.moc"
