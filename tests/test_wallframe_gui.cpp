// Lane wallframe (M-6, docs/lanes/wallframe.md): 壁から架構を作る where the person looks. Walls drawn, no grid, no frame:
// a wall selected shows 「壁から架構を作る」 in the properties; the button makes the same frame as the AI's generate_frame
// {from_walls} as one undo step, and then reads 「壁から架構を作り直す」 (the frame made again, not a second one). The
// menu's 木造 › 壁から架構を作る does the same. Walls that do not close are refused: the reason and the fix are told,
// nothing changed.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QPushButton>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
json call(api::CommandApi& api, const std::string& command, json args) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
int frames(const doc::Modeler& m) {
  int n = 0;
  for (const auto& o : m.document().objects())
    if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) ++n;
  return n;
}
int columns(const doc::Modeler& m) {
  int n = 0;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && (o.attributes.at("kind") == "column" || o.attributes.at("kind") == "through_column")) ++n;
  return n;
}
}  // namespace

class WallFrameGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aWallSelectedMakesTheFrameFromTheWalls() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json outer = call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                                 {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    const std::string south = outer.at("ids")[3];
    call(api, "place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1.5 * M, 0, 600 + 1350}},
                                 {"width", 780}, {"height", 1100}, {"sill", 800}});
    call(api, "create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                              {"height", 2700}, {"base", 600}});
    QCOMPARE(frames(m), 0);

    w.setSelection({south});
    QApplication::processEvents();
    auto* make = w.findChild<QPushButton*>(QStringLiteral("wallFrameApply"));
    QVERIFY(make);
    QVERIFY(make->text().contains(QStringLiteral("壁から架構を作る")));
    const auto steps = m.history().undoCount();
    make->click();
    QTRY_COMPARE(frames(m), 1);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(columns(m) > 10);
    QVERIFY(w.statusText().contains(QStringLiteral("壁 ")));
    // the same as the AI's command: a column at the interior wall's T, none in the window
    const json back = call(api, "frame_from_walls", json::object());
    QCOMPARE(back.at("frames").size(), std::size_t(1));
    QVERIFY(!back.at("frames")[0].at("stale").get<bool>());

    // selected again: made again from the walls (still one frame)
    w.setSelection({south});
    QApplication::processEvents();
    make = w.findChild<QPushButton*>(QStringLiteral("wallFrameApply"));
    QVERIFY(make && make->text().contains(QStringLiteral("作り直す")));
    // the menu does the same
    auto* action = w.findChild<QAction*>(QStringLiteral("wallFrameAction"));
    QVERIFY(action);
    action->trigger();
    QTRY_COMPARE(m.history().undoCount(), steps + 2);
    QCOMPARE(frames(m), 1);
    QVERIFY(m.undo());
    QVERIFY(m.undo());
    QCOMPARE(frames(m), 0);
  }

  void wallsThatDoNotCloseAreRefusedWithTheFix() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json open = call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}})},
                                                {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    w.setSelection({open.at("ids")[0].get<std::string>()});
    QApplication::processEvents();
    auto* make = w.findChild<QPushButton*>(QStringLiteral("wallFrameApply"));
    QVERIFY(make);
    const auto steps = m.history().undoCount();
    make->click();
    QTRY_VERIFY(w.lastError().contains(QStringLiteral("直し方")));
    QCOMPARE(m.history().undoCount(), steps);
    QCOMPARE(frames(m), 0);
  }
};

QTEST_MAIN(WallFrameGui)
#include "test_wallframe_gui.moc"
