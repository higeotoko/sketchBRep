// Lane wallframe (M-6, docs/lanes/wallframe.md): 壁から架構を作る where the person looks. Walls drawn, no grid, no frame:
// a wall selected shows 「壁から架構を作る」 in the properties; the button makes the same frame as the AI's generate_frame
// {from_walls} as one undo step, and then reads 「壁から架構を作り直す」 (the frame made again, not a second one). The
// menu's 木造 › 壁から架構を作る does the same. Walls that do not close are refused: the reason and the fix are told,
// nothing changed.
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QApplication>
#include <QPushButton>
#include <QToolButton>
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
// the row's widget now shown (a panel rebuilt leaves the old one until it is deleted)
template <typename T>
T* shown(QWidget& w, const QString& name) {
  T* last = nullptr;  // the newest of those shown
  for (auto* c : w.findChildren<T*>(name))
    if (c->isVisible()) last = c;
  return last;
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
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepWallFrameTests"));  // Windows keeps no settings without one
  }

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
    QTRY_VERIFY(w.hasPendingProposal());  // lane frame5 (N3-01): previewed first, then applied
    w.applyProposal();
    QTRY_COMPARE(frames(m), 1);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(columns(m) > 10);
    QVERIFY(w.statusText().contains(QStringLiteral("適用")));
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
    QTRY_VERIFY(w.hasPendingProposal());  // lane frame5 (N3-01): previewed first, then applied
    w.applyProposal();
    QTRY_COMPARE(m.history().undoCount(), steps + 2);
    QCOMPARE(frames(m), 1);
    QVERIFY(m.undo());
    QVERIFY(m.undo());
    QCOMPARE(frames(m), 0);
  }

  // Lane upperfree: a second storey drawn as an L reaching out past the first storey (an overhang) is made from the
  // walls by the same button (before: refused, "2 階の外周が長方形ではありません"), one undo step, its overhang told.
  void anLShapedOverhangingSecondStoreyIsMade() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json outer = call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                                 {"type", "exterior_siding"}, {"height", 2900}, {"base", 600}});
    call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 5 * M}, {3 * M, 5 * M}, {3 * M, 2 * M}, {6 * M, 2 * M}, {6 * M, 0}, {0, 0}})},
                              {"type", "exterior_siding"}, {"height", 2700}, {"base", 3500}});
    const std::string south = outer.at("ids")[3];
    w.setSelection({south});
    QApplication::processEvents();
    auto* make = w.findChild<QPushButton*>(QStringLiteral("wallFrameApply"));
    QVERIFY(make);
    const auto steps = m.history().undoCount();
    make->click();
    QTRY_VERIFY(w.hasPendingProposal());  // lane frame5 (N3-01): previewed first, then applied
    w.applyProposal();
    QTRY_COMPARE(frames(m), 1);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(columns(m) > 10);
    // a column of the second storey at the overhang's tip (0, 5M), none under it
    bool upper = false, lower = false;
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || (o.attributes.at("kind") != "column" && o.attributes.at("kind") != "through_column")) continue;
      double a, b, c, d, e, f;
      m.document().worldBounds(o).Get(a, b, c, d, e, f);
      if (std::abs((a + d) / 2) > 5 || std::abs((b + e) / 2 - 5 * M) > 5) continue;
      upper = upper || (c < 4500 && f > 4500);
      lower = lower || (c < 1600 && f > 1600);
    }
    QVERIFY(upper);
    QVERIFY(!lower);
    QVERIFY(m.undo());
    QCOMPARE(frames(m), 0);
  }

  // Lane wallframe2: the row's choices - 内部の壁に間柱 (on by default) and 幅 910 を超える開口の脇に柱 (off) - go into the
  // command, are shown again from the frame made, and the menu makes it again with them.
  void theRowsChoicesGoIntoTheFrame() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json outer = call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                                 {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    const std::string south = outer.at("ids")[3];
    call(api, "place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1.5 * M, 0, 600 + 1000}},
                                 {"width", 1300}, {"height", 2000}, {"sill", 0}});
    const json inner = call(api, "create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                                                 {"height", 2700}, {"base", 600}});
    const auto innerStuds = [&] {
      int n = 0;
      for (const auto& o : m.document().objects())
        if (o.attributes.count("kind") && o.attributes.at("kind") == "stud" && o.attributes.count("frame_key") &&
            o.attributes.at("frame_key").find("/inner/") != std::string::npos)
          ++n;
      return n;
    };
    const auto sideColumns = [&] {
      int n = 0;
      for (const auto& o : m.document().objects()) n += o.attributes.count("opening_side") > 0;
      return n;
    };
    w.setSelection({inner.at("ids")[0].get<std::string>()});
    QApplication::processEvents();
    QTest::qWait(50);
    // Lane uilayout1: 「架構（柱・梁）」 is folded till it is pressed.
    auto* head = shown<QToolButton>(w, QStringLiteral("foldHead_frame"));
    QVERIFY(head);
    if (!head->isChecked()) head->click();
    QApplication::processEvents();
    auto* studs = shown<QCheckBox>(w, QStringLiteral("wallFrameInteriorStuds"));
    auto* sides = shown<QCheckBox>(w, QStringLiteral("wallFrameOpeningSideColumns"));
    QVERIFY(studs && sides);
    QVERIFY(studs->isChecked());
    QVERIFY(!sides->isChecked());
    sides->setChecked(true);
    shown<QPushButton>(w, QStringLiteral("wallFrameApply"))->click();
    QTRY_VERIFY(w.hasPendingProposal());  // lane frame5 (N3-01): previewed first, then applied
    w.applyProposal();
    QTRY_COMPARE(frames(m), 1);
    QVERIFY(innerStuds() > 0);
    QCOMPARE(sideColumns(), 2);
    // shown again as made; without the studs this time
    w.setSelection({south});
    QApplication::processEvents();
    QTest::qWait(50);
    studs = shown<QCheckBox>(w, QStringLiteral("wallFrameInteriorStuds"));
    sides = shown<QCheckBox>(w, QStringLiteral("wallFrameOpeningSideColumns"));
    QVERIFY(studs && sides && sides->isChecked());
    studs->setChecked(false);
    const auto steps = m.history().undoCount();
    shown<QPushButton>(w, QStringLiteral("wallFrameApply"))->click();
    QTRY_VERIFY(w.hasPendingProposal());  // lane frame5 (N3-01): previewed first, then applied
    w.applyProposal();
    QTRY_COMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(innerStuds() == 0, "after the button");
    QCOMPARE(sideColumns(), 2);
    // the menu keeps the choices the frame was made with
    w.findChild<QAction*>(QStringLiteral("wallFrameAction"))->trigger();
    QTRY_VERIFY(w.hasPendingProposal());  // lane frame5 (N3-01): previewed first, then applied
    w.applyProposal();
    QTRY_COMPARE(m.history().undoCount(), steps + 2);
    QVERIFY2(innerStuds() == 0, "after the menu");
    QCOMPARE(sideColumns(), 2);
    QCOMPARE(frames(m), 1);
  }

  // Lane frame5 (N3-01): 壁から架構を作る is previewed first (as the menu's 作り直し is): nothing is in the model until
  // 「適用」, 「却下」 leaves it as it was, the status says what is previewed; made again, the hand-made part is told.
  void theFrameFromWallsIsPreviewedBeforeItIsApplied() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json outer = call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                                 {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    w.setSelection({outer.at("ids")[3].get<std::string>()});
    QApplication::processEvents();
    const auto steps = m.history().undoCount();
    auto* action = w.findChild<QAction*>(QStringLiteral("wallFrameAction"));
    QVERIFY(action);
    action->trigger();
    QTRY_VERIFY(w.hasPendingProposal());
    QCOMPARE(frames(m), 0);  // nothing made yet
    QCOMPARE(m.history().undoCount(), steps);
    QVERIFY(w.statusText().contains(QStringLiteral("プレビュー")));
    QVERIFY(w.statusText().contains(QStringLiteral("適用")));
    QVERIFY2(!w.statusText().contains(QStringLiteral("{\"")), qPrintable(w.statusText()));  // no JSON on the screen
    w.rejectProposal();
    QVERIFY(!w.hasPendingProposal());
    QCOMPARE(frames(m), 0);
    action->trigger();
    QTRY_VERIFY(w.hasPendingProposal());
    w.applyProposal();
    QCOMPARE(frames(m), 1);
    QCOMPARE(m.history().undoCount(), steps + 1);
    // a part moved by hand: made again, the preview says it is kept
    std::string column;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "column") {
        column = o.id;
        break;
      }
    QVERIFY(!column.empty());
    call(api, "move", {{"ids", json::array({column})}, {"vector", {0, 0, 5}}});
    action->trigger();
    QTRY_VERIFY(w.hasPendingProposal());
    QVERIFY2(w.statusText().contains(QStringLiteral("手で直した部材")), qPrintable(w.statusText()));
    w.rejectProposal();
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
