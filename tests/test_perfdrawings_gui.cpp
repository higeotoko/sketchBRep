// Lane perfdrawings (docs/lanes/perfdrawings.md): the drawing set is made once for the app (F6, the PDF written from it,
// the AI's commands) while the model is the same, and F6 shows the sheets it has at once.
//  - Measurement (SBR_PERFDRAWINGS_FILES="a.sbr;b.sbr"): opens each copy and times the set written twice (PDF, as
//    ファイル › 図面一式 writes it), F6 opened after that and again (to the first sheet shown and to the set made), and
//    export_drawing_set (DXF) twice into one folder. Prints the seconds.
//  - Always: F6 opened after the set was written shows it at once, as made afresh; after a change of the model it shows
//    the set before, marked old, and then the set of the model as it is (the same as made afresh).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDate>
#include <QSettings>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <nlohmann/json.hpp>
#include <sstream>
#include "MainWindow.h"
#include "SheetLayoutDialog.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
void settle() {
  for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
}

// F6 opened from its menu item: ms to the window, to the first sheet shown, to the set made (the window closed then).
struct Opened {
  qint64 window = -1, firstSheet = -1, made = -1;
  bool staleShown = false;
  QString firstTitle, madeTitle;  // the window's title when the first sheet was shown / when made
  std::string firstSheetText, madeSheetText, madeNumber;
};
std::string textOf(const draw::Sheet& s) {
  std::ostringstream o;
  o.precision(17);
  o << s.paper << "|" << s.scale << "|" << s.title << "\n";
  for (const draw::Item& it : s.items) {
    o << static_cast<int>(it.kind) << " " << static_cast<int>(it.pen) << " " << it.text << " " << it.labelKey << " " << it.byHand;
    for (const auto& p : it.points) o << " " << p.X() << "," << p.Y();
    o << "\n";
  }
  return o.str();
}
Opened openF6(app::MainWindow& w) {
  Opened out;
  QElapsedTimer t;
  auto* poll = new QTimer(&w);
  poll->setInterval(10);
  QObject::connect(poll, &QTimer::timeout, &w, [&] {
    for (QWidget* top : QApplication::topLevelWidgets()) {
      auto* d = qobject_cast<QDialog*>(top);
      if (!d || d->objectName() != QStringLiteral("sheetLayoutDialog") || !d->isVisible()) continue;
      auto* dialog = static_cast<app::SheetLayoutDialog*>(d);
      if (out.window < 0) out.window = t.elapsed();
      if (out.firstSheet < 0 && dialog->sheet()) {
        out.firstSheet = t.elapsed();
        out.staleShown = dialog->showingOld();
        out.firstTitle = d->windowTitle();
        out.firstSheetText = textOf(*dialog->sheet());
      }
      if (dialog->sheet() && !dialog->computing()) {
        out.made = t.elapsed();
        out.madeTitle = d->windowTitle();
        out.madeSheetText = textOf(*dialog->sheet());
        out.madeNumber = dialog->sheet()->title;
        poll->stop();
        d->reject();
      }
      return;
    }
  });
  poll->start();
  t.start();
  w.findChild<QAction*>(QStringLiteral("sheetLayoutAction"))->trigger();
  poll->stop();
  poll->deleteLater();
  return out;
}
}  // namespace

class PerfDrawingsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void keptSetShownAtOnce();

  void measure() {
    const QString files = qEnvironmentVariable("SBR_PERFDRAWINGS_FILES");
    if (files.isEmpty()) QSKIP("SBR_PERFDRAWINGS_FILES not given (measurement only)");
    for (const QString& path : files.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
      app::MainWindow w;
      w.resize(1600, 1000);
      w.show();
      QVERIFY(QTest::qWaitForWindowExposed(&w));
      QVERIFY2(w.openFile(path), qPrintable(path));
      settle();
      qInfo().noquote() << "== " << QFileInfo(path).fileName();
      QTemporaryDir dir;
      QElapsedTimer t;
      for (int k = 1; k <= 2; ++k) {
        t.start();
        const int sheets = w.saveDrawingSet(dir.filePath(QStringLiteral("set%1.pdf").arg(k)));
        qInfo().noquote() << QStringLiteral("PDF written %1: %2 s (%3 sheets)").arg(k).arg(t.elapsed() / 1000.0, 0, 'f', 1).arg(sheets);
        settle();
      }
      for (const char* when : {"F6 after the PDF", "F6 again"}) {
        const Opened o = openF6(w);
        qInfo().noquote() << QStringLiteral("%1: window %2 s, first sheet %3 s%4, made %5 s")
                                 .arg(QString::fromLatin1(when))
                                 .arg(o.window / 1000.0, 0, 'f', 1)
                                 .arg(o.firstSheet / 1000.0, 0, 'f', 1)
                                 .arg(o.staleShown ? QStringLiteral(" (old, being made again)") : QString())
                                 .arg(o.made / 1000.0, 0, 'f', 1);
        settle();
      }
      api::CommandApi api{w.modeler()};
      QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("dxf")));
      for (int k = 1; k <= 2; ++k) {
        t.start();
        const json r = json::parse(api.execute(
            json{{"command", "export_drawing_set"}, {"args", {{"folder", dir.filePath(QStringLiteral("dxf")).toStdString()}}}}.dump()));
        qInfo().noquote() << QStringLiteral("export_drawing_set %1: %2 s (%3)")
                                 .arg(k)
                                 .arg(t.elapsed() / 1000.0, 0, 'f', 1)
                                 .arg(r.value("ok", false) ? QStringLiteral("written")
                                                           : QString::fromStdString(r.value("error", json()).dump()).left(120));
      }
      // The set the app's cache gives (the AI's spec, as export_drawing_set made it) is the set made afresh, sheet by sheet.
      if (qEnvironmentVariable("SBR_PERFDRAWINGS_COMPARE") != QStringLiteral("0")) {
        doc::DrawingSetSpec spec;
        spec.cache = doc::sharedDrawingSetCache();
        const auto kept = doc::keptDrawingSet(spec.cache, w.modeler().document(), spec);
        QVERIFY(kept.set && kept.current);
        spec.cache = nullptr;
        spec.nothingKept = true;  // lane perf4: made afresh
        t.start();
        const auto fresh = doc::drawingSet(w.modeler().document(), spec);
        QVERIFY(fresh);
        QCOMPARE(kept.set->sheets.size(), fresh->sheets.size());
        int same = 0;
        for (std::size_t i = 0; i < fresh->sheets.size(); ++i) {
          QCOMPARE(kept.set->numbers[i], fresh->numbers[i]);
          QCOMPARE(kept.set->names[i], fresh->names[i]);
          if (textOf(kept.set->sheets[i]) == textOf(fresh->sheets[i])) ++same;
          else qWarning("sheet %s differs", fresh->numbers[i].c_str());
        }
        qInfo().noquote() << QStringLiteral("kept set vs made afresh (%1 s): %2 of %3 sheets the same")
                                 .arg(t.elapsed() / 1000.0, 0, 'f', 1).arg(same).arg(fresh->sheets.size());
        QCOMPARE(same, static_cast<int>(fresh->sheets.size()));
      }
    }
  }
};

namespace {
// What F6 shows (the first sheet) is the set made afresh of the model as it is.
std::string afreshFirstSheet(const doc::Document& document) {
  doc::DrawingSetSpec spec;
  spec.paper = QSettings().value(QStringLiteral("drawing/paper"), QStringLiteral("A3")).toString().toStdString();
  spec.title.project = QSettings().value(QStringLiteral("drawing/project")).toString().toStdString();
  spec.title.author = QSettings().value(QStringLiteral("drawing/author")).toString().toStdString();
  spec.title.date = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")).toStdString();
  spec.nothingKept = true;  // lane perf4
  const auto set = doc::drawingSet(document, spec);  // no cache
  return set && !set->sheets.empty() ? textOf(set->sheets.front()) : std::string();
}
}  // namespace

void PerfDrawingsGui::keptSetShownAtOnce() {
  app::MainWindow w;
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
  api::CommandApi api{w.modeler()};
  const auto ok = [&api](const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
    return r.value("result", json());
  };
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2800}, {"base", 500}});
  ok("create_room", {{"at", {3600, 2700}}, {"base", 500}, {"name", "居間"}});
  QTemporaryDir dir;
  QVERIFY(w.saveDrawingSet(dir.filePath(QStringLiteral("set.pdf"))) > 0);
  const std::string afresh = afreshFirstSheet(w.modeler().document());
  QVERIFY(!afresh.empty());
  // Written, then F6: the set at once, not old, the same as made afresh.
  const Opened first = openF6(w);
  QVERIFY(first.firstSheet >= 0 && first.made >= 0);
  QVERIFY(!first.staleShown);
  QCOMPARE(first.madeSheetText, afresh);
  QCOMPARE(first.firstSheetText, afresh);
  // The model changed: the set before shown at once, marked old, then the set of the model as it is.
  const std::string wall = w.modeler().document().objects().front().id;
  ok("create_wall", {{"points", {{3640, 0}, {3640, 5460}}}, {"thickness", 105}, {"height", 2800}, {"base", 500}});
  const std::string changed = afreshFirstSheet(w.modeler().document());
  const Opened second = openF6(w);
  QVERIFY(second.firstSheet >= 0 && second.made >= 0);
  QVERIFY(second.staleShown);
  QVERIFY(second.firstTitle.contains(QStringLiteral("古い図")));
  QVERIFY(!second.madeTitle.contains(QStringLiteral("古い図")));
  QCOMPARE(second.firstSheetText, afresh);
  QCOMPARE(second.madeSheetText, changed);
  Q_UNUSED(wall);
}

QTEST_MAIN(PerfDrawingsGui)
#include "test_perfdrawings_gui.moc"
