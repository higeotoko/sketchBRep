// Lane perfdrawings2 (docs/lanes/perfdrawings2.md), the window's side: F6 opened after the model changed shows the set
// before at once (marked old, as lane perfdrawings made it) and puts each sheet made again in place of the old one as
// it comes; the sheets that come out as they were stay; at the end the set is the one made afresh.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDate>
#include <QSettings>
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
// F6 opened from its menu item on the sheet named, watched until the set is made (the window closed then).
struct Opened {
  bool staleShown = false;
  int replaced = -1;          // sheets put in place of old ones while the set was made
  std::string shownText;      // the sheet named, at the end
  int pages = 0;
};
Opened openF6(app::MainWindow& w, const QString& sheet) {
  Opened out;
  auto* poll = new QTimer(&w);
  poll->setInterval(5);
  bool chosen = false;
  QObject::connect(poll, &QTimer::timeout, &w, [&] {
    for (QWidget* top : QApplication::topLevelWidgets()) {
      auto* d = qobject_cast<QDialog*>(top);
      if (!d || d->objectName() != QStringLiteral("sheetLayoutDialog") || !d->isVisible()) continue;
      auto* dialog = static_cast<app::SheetLayoutDialog*>(d);
      if (!chosen && dialog->sheet()) {
        chosen = dialog->showSheet(sheet);
        out.staleShown = dialog->showingOld();
      }
      if (dialog->sheet() && !dialog->computing()) {
        dialog->showSheet(sheet);
        out.replaced = dialog->sheetsReplacedWhileMaking();
        out.shownText = textOf(*dialog->sheet());
        out.pages = dialog->pages();
        poll->stop();
        d->reject();
      }
      return;
    }
  });
  poll->start();
  w.findChild<QAction*>(QStringLiteral("sheetLayoutAction"))->trigger();
  poll->stop();
  poll->deleteLater();
  return out;
}
// The sheet named of the set made afresh of the model as it is (no cache), as F6 makes it.
std::string afreshSheet(const doc::Document& document, const std::string& part) {
  doc::DrawingSetSpec spec;
  spec.paper = QSettings().value(QStringLiteral("drawing/paper"), QStringLiteral("A3")).toString().toStdString();
  spec.title.project = QSettings().value(QStringLiteral("drawing/project")).toString().toStdString();
  spec.title.author = QSettings().value(QStringLiteral("drawing/author")).toString().toStdString();
  spec.title.date = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")).toStdString();
  const auto set = doc::drawingSet(document, spec);
  if (!set) return {};
  for (std::size_t i = 0; i < set->sheets.size(); ++i)
    if (set->names[i].find(part) != std::string::npos) return textOf(set->sheets[i]);
  return {};
}
}  // namespace

class PerfDrawings2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void sheetsMadeAgainTakeTheirPlaceOneByOne();
};

void PerfDrawings2Gui::sheetsMadeAgainTakeTheirPlaceOneByOne() {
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
  const std::string room = ok("create_room", {{"at", {3600, 2700}}, {"base", 500}, {"name", "居間"}})["id"].get<std::string>();
  QTemporaryDir dir;
  QVERIFY(w.saveDrawingSet(dir.filePath(QStringLiteral("set.pdf"))) > 0);
  const QString plan = QStringLiteral("1FL 平面図");
  // Nothing changed: the set kept, nothing made, nothing to put in place.
  const Opened first = openF6(w, plan);
  QVERIFY(!first.staleShown);
  QCOMPARE(first.replaced, 0);
  QVERIFY(first.pages > 2);
  QCOMPARE(first.shownText, afreshSheet(w.modeler().document(), "1FL 平面図"));
  // A room renamed: the set before is shown (old); the sheets that name the room take their place as they are made, the
  // others (the elevations, the cover...) stay as they are; at the end the plan is the one made afresh.
  ok("rename", {{"id", room}, {"name", "食堂"}});
  const Opened second = openF6(w, plan);
  QVERIFY(second.staleShown);
  QVERIFY2(second.replaced > 0, "the sheets made again were put in place while the set was made");
  QVERIFY2(second.replaced < second.pages, "the sheets that came out as they were stayed");
  const std::string afresh = afreshSheet(w.modeler().document(), "1FL 平面図");
  QVERIFY(afresh.find("食堂") != std::string::npos);
  QCOMPARE(second.shownText, afresh);
}

QTEST_MAIN(PerfDrawings2Gui)
#include "test_perfdrawings2_gui.moc"
