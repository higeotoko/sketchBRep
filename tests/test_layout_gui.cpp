// Lane layout (docs/406 その 14 の 3) on the screen: from the drawing dialog (where the drawing is looked at) the drawing
// choices are reached without the menus: the site plan's outer sizes and the ±0 chosen right there (one undo step each,
// the sheet drawn again at once), the buttons that open the words' heights, the sections and the scales; and
// ファイル › 図面一式に出す断面... ticks a saved section for the set.
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <tuple>
#include <vector>
#include "DrawingExport.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
using namespace sbr;
using json = nlohmann::json;
class LayoutGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void drawingChoicesFromTheDrawingDialog() {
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
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {8000, -2000, 0}, {8000, 6000, 0}, {-2000, 6000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
    app::DrawingDialog dialog(m.document(), &w, true);  // as 配置図をプレビュー opens it
    w.connectDrawingSettings(dialog);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    for (const char* name : {"drawingTextHeightsButton", "drawingSectionsButton", "drawingSheetScalesButton"})
      QVERIFY2(dialog.findChild<QPushButton*>(QString::fromLatin1(name)), name);
    auto* outline = dialog.findChild<QComboBox*>(QStringLiteral("drawingChoice_site_outline_dims"));
    auto* datum = dialog.findChild<QComboBox*>(QStringLiteral("drawingChoice_level_datum"));
    QVERIFY(outline && datum);
    QCOMPARE(outline->currentData().toString(), QStringLiteral("chain"));
    dialog.refreshNow();
    const auto has = [&](const char* part) {
      const auto& sheet = dialog.sheet();
      return sheet && std::any_of(sheet->items.begin(), sheet->items.end(), [&](const draw::Item& i) {
               return i.kind == draw::Item::Kind::Text && i.text.find(part) != std::string::npos;
             });
    };
    // Lane siteplan1: no note of which dimensions are drawn: the sheet's own words and where they stand, before and after.
    const auto dimensions = [&] {
      std::vector<std::tuple<std::string, double, double>> out;
      if (const auto& sheet = dialog.sheet())
        for (const draw::Item& i : sheet->items)
          if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::Dimension && !i.points.empty())
            out.emplace_back(i.text, i.points[0].X(), i.points[0].Y());
      std::sort(out.begin(), out.end());
      return out;
    };
    const auto chained = dimensions();
    QVERIFY(!chained.empty());
    const auto steps = m.history().undoCount();
    outline->setCurrentIndex(outline->findData(QStringLiteral("overall")));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(doc::drawingChoices(m.document()).siteOutlineDims, std::string("overall"));
    dialog.refreshNow();
    QVERIFY(dimensions() != chained);  // seen on this sheet at once
    QVERIFY(has("6,000"));
    datum->setCurrentIndex(datum->findData(QStringLiteral("building_gl")));
    QCOMPARE(m.history().undoCount(), steps + 2);
    QCOMPARE(doc::drawingChoices(m.document()).levelDatum, std::string("building_gl"));
    m.undo();
    m.undo();
    QCOMPARE(doc::drawingChoices(m.document()).siteOutlineDims, std::string("chain"));
    dialog.close();
  }
  void sectionsOfTheSetFromTheFileMenu() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    api.execute(json{{"command", "create_wall"}, {"args", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}}}}.dump());
    api.execute(json{{"command", "set_section"}, {"args", {{"origin", {3000, 2000, 0}}, {"normal", {1, 0, 0}}, {"name", "A"}}}}.dump());
    QCOMPARE(m.document().settings().sections.size(), std::size_t(1));
    QVERIFY(!m.document().settings().sections[0].drawing);
    auto* action = w.findChild<QAction*>(QStringLiteral("sectionDrawingsAction"));
    QVERIFY(action);
    QTimer::singleShot(200, [] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      QVERIFY(d);
      auto* box = d->findChild<QCheckBox*>(QStringLiteral("sectionDrawingBox_0"));
      QVERIFY(box);
      box->setChecked(true);
      d->accept();
    });
    const auto steps = m.history().undoCount();
    action->trigger();
    QVERIFY(m.document().settings().sections[0].drawing);
    QCOMPARE(m.history().undoCount(), steps + 1);
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-layout-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(LayoutGui)
#include "test_layout_gui.moc"
