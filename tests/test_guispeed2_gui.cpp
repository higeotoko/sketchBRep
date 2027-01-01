// Lane guispeed2 (docs/lanes/guispeed2.md): what went from the screen's thread to another gives what it gave, and nothing of a
// model that has changed since:
//  - the set written as PDF / DXF, with the control list: the files of before, what was worked out with the set not again;
//    中止 leaves no file; an edit before the writing is in what is written.
//  - a file opened by the person, coming on the screen in parts: in the end what it is when it is opened in one go.
#include <QtTest/QtTest>
#include <QApplication>
#include <QProgressDialog>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

#include "DrawingExport.h"
#include "LeftJobs.h"
#include "MainWindow.h"
#include "SheetLayoutDialog.h"
#include "Viewport.h"
#include "WorkAside.h"
#include "sbr/Counted.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/SubmissionControl.h"

using namespace sbr;
using app::Viewport;

namespace {
QString example(const char* letter) { return QStringLiteral(SBR_SOURCE_DIR "/examples/example_%1.sbr").arg(QLatin1String(letter)); }
QByteArray bytes(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("?");
}
// A PDF without its dates and its identity (the time it was written).
QByteArray paper(QByteArray pdf) {
  static const QRegularExpression when(QStringLiteral("D:\\d{14}[^)]*|\\d{4}-\\d\\d-\\d\\dT[^<]*|uuid:[^<\"]*|/ID \\[[^\\]]*\\]"));
  return QString::fromLatin1(pdf).replace(when, QString()).toLatin1();
}
std::uint64_t counted(const char* name) { return Counted::times(name); }
doc::DrawingSetSpec submit() {
  doc::DrawingSetSpec spec;
  spec.purpose = "submit";
  return spec;
}
// What the view shows of the model.
QStringList shown(const Viewport& vp, const doc::Document& document) {
  QStringList out{QStringLiteral("fittings %1 lines %2 symbols %3").arg(vp.fittingSolidCount()).arg(vp.wallOutlineEdgeCount()).arg(vp.openingSymbolEdgeCount())};
  doc::CameraState c;
  vp.storeCamera(c);
  for (const double v : {c.eye[0], c.eye[1], c.eye[2], c.target[0], c.target[1], c.target[2], c.scale}) out << QString::number(v, 'g', 9);
  for (const doc::Object& o : document.objects())
    out << QString::fromStdString(o.id) + (vp.isDisplayed(o.id) ? QStringLiteral(" shown ") : QStringLiteral(" not ")) + QString::number(vp.shownTransparency(o.id).value_or(-1.0));
  return out;
}
}  // namespace

class GuiSpeed2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void cleanupTestCase() { app::waitForLeftJobs(); }

  void theApplicationSetIsWrittenAsItWas() {
    doc::Modeler m;
    QVERIFY(m.load(example("k").toStdString(), nullptr, false));
    QVERIFY(m.setDrawingChoices({{"drawing_set_purpose", "submit"}}));
    app::SheetLayoutDialog dialog(m, submit());
    dialog.show();
    dialog.refreshNow();
    QVERIFY(dialog.pages() > 20);
    // The set and what does not fit were made of one copy of the model: its checks are not worked out again for the PDF's list.
    const auto fits = counted("site fits"), checks = counted("permit checks"), diagnostics = counted("submission diagnostics");
    QTemporaryDir out;
    const QString pdf = out.filePath(QStringLiteral("set.pdf"));
    const auto written = dialog.exportPdf(pdf);
    QVERIFY2(written, written ? "" : written.error().c_str());
    QCOMPARE(*written, dialog.pages());
    QCOMPARE(counted("site fits"), fits);
    QVERIFY(counted("permit checks") <= checks + 10);  // (each stage once at the most)
    QCOMPARE(counted("submission diagnostics"), diagnostics + 1);
    const auto after = counted("permit checks");
    QDir(out.path()).mkdir(QStringLiteral("dxf"));
    const QString folder = out.filePath(QStringLiteral("dxf"));
    QVERIFY(dialog.exportFiles(folder, QStringLiteral("dxf")));
    QCOMPARE(counted("site fits"), fits);  // the second writing: nothing worked out at all
    QCOMPARE(counted("permit checks"), after);
    QCOMPARE(counted("submission diagnostics"), diagnostics + 1);

    // The same, made and written here on this thread from the model alone.
    const doc::Document afresh(m.document());
    const auto set = doc::drawingSet(afresh, submit());
    QVERIFY(set);
    QCOMPARE(static_cast<int>(set->sheets.size()), dialog.pages());
    QVERIFY(app::writePdfPages(set->sheets, out.filePath(QStringLiteral("here.pdf"))));
    QVERIFY(paper(bytes(pdf)) == paper(bytes(out.filePath(QStringLiteral("here.pdf")))));
    const QStringList names = QDir(folder).entryList({QStringLiteral("*.dxf")});
    std::size_t control = 0;
    for (const QString& name : names) control += name.startsWith(QStringLiteral("控え-")) ? 1 : 0;
    QCOMPARE(names.size(), static_cast<int>(set->sheets.size() + control));
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      const QString here = out.filePath(QStringLiteral("here.dxf"));
      QVERIFY(draw::writeDxf(set->sheets[i], here.toStdString()));
      const QStringList one = names.filter(QRegularExpression(QStringLiteral("^") + QRegularExpression::escape(QString::fromStdString(set->numbers[i]) + QStringLiteral("_"))));
      QVERIFY2(std::any_of(one.begin(), one.end(), [&](const QString& n) { return bytes(folder + QLatin1Char('/') + n) == bytes(here); }), qPrintable(one.join(QLatin1Char(' '))));
    }
    const auto list = doc::submissionControl(afresh, *set, submit());
    QVERIFY(list);
    QCOMPARE(control, list->sheets.size());
    QVERIFY(app::writePdfPages(list->sheets, out.filePath(QStringLiteral("list.pdf"))));
    QVERIFY(paper(bytes(out.filePath(QStringLiteral("控え-1_set_アプリが照らしていない物の一覧.pdf")))) == paper(bytes(out.filePath(QStringLiteral("list.pdf")))));
    const std::string line = doc::doesNotFitLine(doc::doesNotFit(afresh));
    if (!line.empty()) QVERIFY(!dialog.statusText().isEmpty());
  }

  void anEditIsInWhatIsWritten() {
    doc::Modeler m;
    QVERIFY(m.load(example("k").toStdString(), nullptr, false));
    QVERIFY(m.setDrawingChoices({{"drawing_set_purpose", "submit"}}));
    std::string wall;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); wall.empty() && k != o.attributes.end() && k->second == "wall") wall = o.id;
    QVERIFY(!wall.empty());
    QTemporaryDir out;
    const auto sameAs = [&](const QString& path, const std::vector<draw::Sheet>& sheets) {
      const QString here = out.filePath(QStringLiteral("here.pdf"));
      return app::writePdfPages(sheets, here) && paper(bytes(path)) == paper(bytes(here));
    };
    const auto listOf = [&](const QString& name) { return out.filePath(QStringLiteral("控え-1_%1_アプリが照らしていない物の一覧.pdf").arg(name)); };
    std::optional<doc::DrawingSet> before;
    const auto right = [&](const QString& name) {
      // The window opened shows the sheets of before at once; written at once: waited for, not those.
      app::SheetLayoutDialog dialog(m, submit());
      dialog.show();
      const QString path = out.filePath(name + QStringLiteral(".pdf"));
      if (const auto r = dialog.exportPdf(path); !r) return QString::fromStdString(r.error());
      const doc::Document afresh(m.document());
      auto set = doc::drawingSet(afresh, submit());
      if (!sameAs(path, set->sheets)) return name + QStringLiteral(": the set");
      if (!sameAs(listOf(name), doc::submissionControl(afresh, *set, submit())->sheets)) return name + QStringLiteral(": the list");
      before = std::move(*set);
      return QString();
    };
    QCOMPARE(right(QStringLiteral("first")), QString());
    app::SheetLayoutDialog open(m, submit());
    open.show();
    open.refreshNow();
    QVERIFY(m.move({wall}, gp_Vec(0, 0, 40)) || m.move({wall}, gp_Vec(30, 0, 0)));
    // Changed under an open window (by another program): its sheets as they are shown, the list of the model as it is now.
    QVERIFY(open.exportPdf(out.filePath(QStringLiteral("open.pdf"))));
    QVERIFY(sameAs(out.filePath(QStringLiteral("open.pdf")), before->sheets));
    QVERIFY(sameAs(listOf(QStringLiteral("open")), doc::submissionControl(doc::Document(m.document()), *before, submit())->sheets));
    QCOMPARE(right(QStringLiteral("moved")), QString());
  }

  void stoppedItLeavesNothing() {
    doc::Modeler m;
    QVERIFY(m.load(example("h").toStdString(), nullptr, false));
    QVERIFY(m.setDrawingChoices({{"drawing_set_purpose", "submit"}}));
    app::SheetLayoutDialog dialog(m, submit());
    dialog.show();
    dialog.refreshNow();
    QTemporaryDir out;
    // 中止 as soon as the wait is on the screen (the whole takes seconds: the checks, then over a hundred sheets).
    QString said;
    QTimer press;
    connect(&press, &QTimer::timeout, this, [&] {
      for (QWidget* w : QApplication::topLevelWidgets())
        if (auto* wait = qobject_cast<QProgressDialog*>(w); wait && wait->isVisible() && wait->objectName() == QStringLiteral("drawingSetWriting")) {
          said = wait->labelText();
          for (auto* b : wait->findChildren<QPushButton*>())
            if (b->isEnabled()) b->click();
        }
    });
    press.start(5);
    const auto pdf = dialog.exportPdf(out.filePath(QStringLiteral("set.pdf")));
    QVERIFY(!said.isEmpty());
    QVERIFY(!pdf);
    QVERIFY2(pdf.error().find("中止") != std::string::npos, pdf.error().c_str());
    QCOMPARE(QDir(out.path()).entryList(QDir::Files), QStringList());
    said.clear();
    QDir(out.path()).mkdir(QStringLiteral("png"));
    QVERIFY(!dialog.exportFiles(out.filePath(QStringLiteral("png")), QStringLiteral("png")));
    QCOMPARE(QDir(out.filePath(QStringLiteral("png"))).entryList(QDir::Files), QStringList());
    press.stop();
    // Whole the next time.
    const auto again = dialog.exportPdf(out.filePath(QStringLiteral("set.pdf")));
    QVERIFY2(again, again ? "" : again.error().c_str());
    QCOMPARE(QDir(out.path()).entryList(QDir::Files).size(), 2);
  }

  void aHouseInPartsIsTheHouse() {
    for (const char* letter : {"h", "k"}) {
      app::MainWindow whole, parts;
      for (auto* w : {&whole, &parts}) {
        w->resize(1100, 800);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
      }
      QVERIFY(whole.openFile(example(letter)));
      QVERIFY(!whole.viewport().syncPending());
      QVERIFY(parts.openFile(example(letter), true));
      QVERIFY(parts.viewport().openingInSlices());
      QTRY_VERIFY_WITH_TIMEOUT(!parts.viewport().openingInSlices(), 60000);
      QVERIFY(!parts.viewport().syncPending());
      QCOMPARE(shown(parts.viewport(), parts.modeler().document()), shown(whole.viewport(), whole.modeler().document()));
      QCOMPARE(parts.viewport().fittingWallBuilds(), whole.viewport().fittingWallBuilds());  // each wall's once

      // Changed, looked at as a whole, or another file opened while it is still coming: what is there is the model as it is.
      QVERIFY(parts.openFile(example(letter), true));
      auto& m = parts.modeler();
      std::string wall;
      for (const auto& o : m.document().objects())
        if (o.attributes.count("opening_fittings") && wall.empty()) wall = o.id;
      QVERIFY(!wall.empty());
      QVERIFY(m.remove({wall}));
      QTRY_VERIFY_WITH_TIMEOUT(!parts.viewport().openingInSlices() && !parts.viewport().syncPending(), 60000);
      QVERIFY(!parts.viewport().isDisplayed(wall));
      QVERIFY(whole.modeler().remove({wall}));
      whole.viewport().syncNow();
      QCOMPARE(parts.viewport().fittingSolidCount(), whole.viewport().fittingSolidCount());
      QCOMPARE(parts.viewport().wallOutlineEdgeCount(), whole.viewport().wallOutlineEdgeCount());

      const char* other = letter[0] == 'h' ? "k" : "h";
      QVERIFY(parts.openFile(example(letter), true));
      QVERIFY(parts.openFile(example(other), true));
      parts.viewport().syncNow();
      QVERIFY(!parts.viewport().openingInSlices());
      QVERIFY(whole.openFile(example(other)));
      QCOMPARE(shown(parts.viewport(), parts.modeler().document()), shown(whole.viewport(), whole.modeler().document()));
    }
  }

  void theWorkAsideGivesItsAnswerAndItsFault() {
    QCOMPARE(app::workAside<int>(nullptr, QStringLiteral("x"), QString(), QString(), [](app::Aside&) { return 7; }), 7);
    bool thrown = false;
    try {
      app::workAside<int>(nullptr, QStringLiteral("x"), QString(), QString(), [](app::Aside&) -> int {
        QThread::msleep(app::kQuietWaitMs + 100);
        throw std::runtime_error("no");
      });
    } catch (const std::runtime_error&) {
      thrown = true;
    }
    QVERIFY(thrown);
  }
};

QTEST_MAIN(GuiSpeed2Gui)
#include "test_guispeed2_gui.moc"
