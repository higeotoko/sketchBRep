// Lane report1 (docs/lanes/structurecalc.md) on the screen: ファイル › 構造計算書... opens the drawing set's window with the 構造計算書
// chosen (the project's own choice stays), its PDF is A4 upright, and the AI's render_drawing_set {purpose: structure} gives
// the same pages. SBR_REPORT_OPEN (a .sbr) and SBR_REPORT_PDF (a path): the book of that model is written there, to look at.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QMenu>
#include <QMenuBar>
#include <QDir>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "MainWindow.h"
#include "ReportHouse.h"
#include "SheetLayoutDialog.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/StructuralReport.h"

using namespace sbr;
using json = nlohmann::json;

class Report1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theMenuOpensTheBookAndItsPdfIsUpright() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    api::CommandApi api(w.modeler());
    std::string failed;
    sbr::test::reportHouse(w.modeler(), [&](const std::string& c, json a) {
      const json r = json::parse(api.execute(json{{"command", c}, {"args", a}}.dump()));
      if (!r.value("ok", false)) failed += c + ": " + r.dump().substr(0, 400) + "\n";
      return r.value("result", json::object());
    });
    QVERIFY2(failed.empty(), failed.c_str());
    auto* door = w.findChild<QAction*>(QStringLiteral("structuralReportAction"));
    QVERIFY(door);
    bool inMenu = false;
    for (QAction* a : w.menuBar()->actions()) inMenu |= a->menu() && a->menu()->actions().contains(door);
    QVERIFY(inMenu);
    QTemporaryDir dir;
    const QString pdf = dir.filePath(QStringLiteral("book.pdf"));
    int pages = 0;
    QString purpose, error;
    bool shut = false;
    QTimer timer;
    connect(&timer, &QTimer::timeout, &w, [&] {
      for (QWidget* top : QApplication::topLevelWidgets()) {
        auto* d = top->objectName() == QStringLiteral("sheetLayoutDialog") ? dynamic_cast<app::SheetLayoutDialog*>(top) : nullptr;
        if (!d || !d->isVisible() || shut) continue;
        shut = true;
        timer.stop();
        d->refreshNow();
        purpose = d->findChild<QComboBox*>(QStringLiteral("sheetLayoutPurpose"))->currentData().toString();
        const auto written = d->exportPdf(pdf);
        if (written) pages = *written;
        else error = QString::fromStdString(written.error());
        if (qEnvironmentVariableIsSet("SBR_REPORT_SHOT")) d->grab().save(qEnvironmentVariable("SBR_REPORT_SHOT"));
        d->reject();
      }
    });
    timer.start(50);
    door->trigger();
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(purpose, QStringLiteral("structure"));
    QVERIFY2(pages > 15, qPrintable(QString::number(pages)));
    // The project's own set is as it was, and nothing was changed.
    QCOMPARE(QString::fromStdString(doc::drawingChoices(w.modeler().document()).drawingSetPurpose), QStringLiteral("all"));
    QFile f(pdf);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray bytes = f.readAll();
    QVERIFY(bytes.startsWith("%PDF"));
    const QRegularExpression box(QStringLiteral("/MediaBox \\[0 0 ([0-9.]+) ([0-9.]+)\\]"));
    auto it = box.globalMatch(QString::fromLatin1(bytes));
    int upright = 0;
    while (it.hasNext()) {
      const auto one = it.next();
      QVERIFY(std::abs(one.captured(1).toDouble() - 595.0) < 2 && std::abs(one.captured(2).toDouble() - 842.0) < 2);  // A4, points
      ++upright;
    }
    QCOMPARE(upright, pages);
    // The AI's way: the same pages, and a page's words by its name.
    const json r = json::parse(w.aiBridge()->execute(R"({"command": "render_drawing_set", "args": {"purpose": "structure", "sheet": "目次", "texts": true, "pdf": true}})"));
    QVERIFY2(r.value("ok", false), r.dump().substr(0, 400).c_str());
    const json& result = r.at("result");
    QCOMPARE(static_cast<int>(result.at("sheets").size()), pages);
    QVERIFY(QFile::exists(QString::fromStdString(result.at("pdf").get<std::string>())));
    QVERIFY(result.at("sheet").dump().find("横架材") != std::string::npos);
    if (qEnvironmentVariableIsSet("SBR_REPORT_KEEP")) QFile::copy(pdf, qEnvironmentVariable("SBR_REPORT_KEEP"));
  }

  // Lane structfig1: 部材の検定 › 図を紙で見る...: the drawings alone with one press; the book and back with one press there.
  void theDrawingsOpenFromTheMembersPanel() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    api::CommandApi api(w.modeler());
    std::string failed;
    sbr::test::reportHouse(w.modeler(), [&](const std::string& c, json a) {
      const json r = json::parse(api.execute(json{{"command", c}, {"args", a}}.dump()));
      if (!r.value("ok", false)) failed += c + ": " + r.dump().substr(0, 400) + "\n";
      return r.value("result", json::object());
    });
    QVERIFY2(failed.empty(), failed.c_str());
    w.findChild<QAction*>(QStringLiteral("memberResultsAction"))->trigger();
    auto* door = w.findChild<QPushButton*>(QStringLiteral("memberResultsFigures"));
    QVERIFY(door && door->isVisible());
    QStringList purposes, texts;
    int sheets = 0;
    bool shut = false;
    QTimer timer;
    connect(&timer, &QTimer::timeout, &w, [&] {
      for (QWidget* top : QApplication::topLevelWidgets()) {
        auto* d = top->objectName() == QStringLiteral("sheetLayoutDialog") ? dynamic_cast<app::SheetLayoutDialog*>(top) : nullptr;
        if (!d || !d->isVisible() || shut) continue;
        shut = true;
        timer.stop();
        d->refreshNow();
        auto* turn = d->findChild<QPushButton*>(QStringLiteral("sheetLayoutStructureFigures"));
        const auto look = [&] { purposes << QString::fromStdString(d->purpose()), texts << (turn && turn->isVisible() ? turn->text() : QString()); };
        look();
        if (const auto written = d->exportPdf(QDir::temp().filePath(QStringLiteral("sbr_structfig1_test.pdf")))) sheets = *written;
        QFile::remove(QDir::temp().filePath(QStringLiteral("sbr_structfig1_test.pdf")));
        if (qEnvironmentVariableIsSet("SBR_REPORT_SHOT")) d->grab().save(qEnvironmentVariable("SBR_REPORT_SHOT"));
        if (turn) turn->click(), QApplication::processEvents(), look();
        d->setPurpose("all"), QApplication::processEvents(), look();
        d->reject();
      }
    });
    timer.start(50);
    QTest::mouseClick(door, Qt::LeftButton);
    QCOMPARE(purposes, QStringList({QStringLiteral("structure_figures"), QStringLiteral("structure"), QStringLiteral("all")}));
    QCOMPARE(texts, QStringList({QStringLiteral("計算書の全部を見る"), QStringLiteral("図だけを見る"), QString()}));
    QVERIFY(sheets > 0);
    QCOMPARE(QString::fromStdString(doc::drawingChoices(w.modeler().document()).drawingSetPurpose), QStringLiteral("all"));
  }

  void theBookOfAGivenModel() {
    if (!qEnvironmentVariableIsSet("SBR_REPORT_OPEN")) QSKIP("only when a model is given");
    app::MainWindow w;
    QVERIFY(w.openFile(qEnvironmentVariable("SBR_REPORT_OPEN")));
    const json r = json::parse(w.aiBridge()->execute(json{{"command", "render_drawing_set"}, {"args", {{"purpose", qEnvironmentVariable("SBR_REPORT_PURPOSE", QStringLiteral("structure")).toStdString()}}}}.dump()));
    QVERIFY2(r.value("ok", false), r.dump().substr(0, 400).c_str());
    const QString to = qEnvironmentVariable("SBR_REPORT_PDF");
    QFile::remove(to);
    QVERIFY(QFile::copy(QString::fromStdString(r.at("result").at("pdf").get<std::string>()), to));
  }
};
QTEST_MAIN(Report1Gui)
#include "test_report1_gui.moc"
