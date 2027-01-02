// Lane smalltools (docs/lanes/smalltools.md), on the screen: the Edit menu's 選択を反転 (Ctrl+I), 似た物を選ぶ and 保存した選択,
// the right-click's new items (none of them twice), the interference check's window (a row selects the two objects and
// marks the overlap; a model change clears the list), and the app's MCP commands select_similar, invert_selection,
// select_saved.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <algorithm>
#include <set>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "InterferenceDialog.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using json = nlohmann::json;

namespace {
std::set<std::string> asSet(const std::vector<std::string>& ids) { return {ids.begin(), ids.end()}; }

struct Window {
  app::MainWindow w;
  app::AiBridge* bridge = nullptr;
  bool open() {
    w.resize(1200, 800);
    w.show();
    if (!QTest::qWaitForWindowExposed(&w)) return false;
    bridge = w.aiBridge();
    bridge->setDebugMode(true);
    return true;
  }
  json run(const std::string& command, const json& args = json::object()) {
    return json::parse(bridge->execute(json{{"command", command}, {"args", args}}.dump()));
  }
  std::string box(double x, double y, double z, double size, const std::string& name) {
    const json r = run("create_box", {{"origin", {x, y, z}}, {"width", size}, {"depth", size}, {"height", size}, {"name", name}});
    return r["result"]["id"];
  }
  QAction* action(const char* name) { return w.findChild<QAction*>(QString::fromLatin1(name)); }
};
}  // namespace

class SmallToolsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void editMenuSelects() {
    Window t;
    QVERIFY(t.open());
    const std::string a = t.box(0, 0, 0, 500, "a"), b = t.box(1000, 0, 0, 500, "b"), c = t.box(2000, 0, 0, 500, "c");
    t.run("set_tag", {{"id", b}, {"tag", "家具"}});
    t.run("set_tag", {{"id", c}, {"tag", "家具"}});
    // 選択を反転 (Ctrl+I: not one of the number box's characters).
    QAction* invert = t.action("invertSelectionAction");
    QVERIFY(invert);
    QCOMPARE(invert->shortcut(), QKeySequence(QStringLiteral("Ctrl+I")));
    t.w.setSelection({a});
    invert->trigger();
    QCOMPARE(asSet(t.w.selection()), (std::set<std::string>{b, c}));
    // 似た物を選ぶ > 同じタグ.
    t.w.setSelection({b});
    QAction* tag = t.action("selectSimilarTag");
    QVERIFY(tag);
    tag->trigger();
    QCOMPARE(asSet(t.w.selection()), (std::set<std::string>{b, c}));
    // 似た物を選ぶ > 同じ種類: all three are plain solids.
    t.w.setSelection({a});
    t.action("selectSimilarKind")->trigger();
    QCOMPARE(t.w.selection().size(), std::size_t(3));
    // 保存した選択: kept by the AI, called from the menu (made again when it opens).
    QVERIFY(t.run("save_selection", {{"name", "家具"}, {"ids", json::array({b, c})}})["ok"].get<bool>());
    auto* saved = t.w.findChild<QMenu*>(QStringLiteral("savedSelectionsMenu"));
    QVERIFY(saved);
    QMetaObject::invokeMethod(saved, "aboutToShow");
    t.w.setSelection({});
    QAction* call = saved->findChild<QAction*>(QStringLiteral("savedSelection:家具"));
    QVERIFY(call);
    call->trigger();
    QCOMPARE(asSet(t.w.selection()), (std::set<std::string>{b, c}));
    // 消す: one undo step.
    saved->findChild<QAction*>(QStringLiteral("removeSavedSelection:家具"))->trigger();
    QCOMPARE(t.run("saved_selections")["result"]["selections"].size(), std::size_t(0));
    t.w.modeler().undo();
    QCOMPARE(t.run("saved_selections")["result"]["selections"].size(), std::size_t(1));
  }

  void contextMenuAddsOnlyNewItems() {
    Window t;
    QVERIFY(t.open());
    const std::string a = t.box(0, 0, 0, 500, "a");
    t.box(1000, 0, 0, 500, "b");
    t.run("save_selection", {{"name", "ひとつ"}, {"ids", json::array({a})}});
    t.w.setSelection({a});
    // A point of the view far from both boxes: the menu is for what is selected.
    std::unique_ptr<QMenu> menu(t.w.buildContextMenu(QPoint(3, 3)));
    QVERIFY(menu->findChild<QMenu*>(QStringLiteral("contextSelectSimilarMenu")));
    QVERIFY(menu->findChild<QAction*>(QStringLiteral("contextInvertSelectionAction")));
    QVERIFY(menu->findChild<QAction*>(QStringLiteral("contextSaveSelectionAction")));
    QVERIFY(menu->findChild<QMenu*>(QStringLiteral("contextSavedSelectionsMenu")));
    QVERIFY(menu->findChild<QAction*>(QStringLiteral("contextInterferenceAction")));
    // No item twice in the menu itself.
    QStringList texts;
    for (QAction* action : menu->actions())
      if (!action->isSeparator()) texts << action->text();
    for (const QString& text : texts) QVERIFY2(texts.count(text) == 1, qPrintable(text));
    // Nothing selected: no 似た物・反転 (すべて選択 is there), the saved selections and the whole model's check are.
    t.w.setSelection({});
    std::unique_ptr<QMenu> empty(t.w.buildContextMenu(QPoint(3, 3)));
    QVERIFY(!empty->findChild<QMenu*>(QStringLiteral("contextSelectSimilarMenu")));
    QVERIFY(!empty->findChild<QAction*>(QStringLiteral("contextInvertSelectionAction")));
    QVERIFY(empty->findChild<QMenu*>(QStringLiteral("contextSavedSelectionsMenu")));
    QVERIFY(empty->findChild<QAction*>(QStringLiteral("contextInterferenceAction")));
  }

  void interferenceWindow() {
    Window t;
    QVERIFY(t.open());
    const std::string a = t.box(0, 0, 0, 1000, "A"), b = t.box(900, 900, 900, 500, "B");
    t.box(3000, 0, 0, 500, "far");
    t.w.setSelection({});
    QAction* open = t.action("interferenceCheckAction");
    QVERIFY(open);
    open->trigger();
    auto* dialog = t.w.findChild<app::InterferenceDialog*>();
    QVERIFY(dialog);
    QCOMPARE(dialog->table()->rowCount(), 1);
    QCOMPARE(dialog->table()->item(0, 2)->text(), QStringLiteral("1000.0"));  // 100×100×100 mm = 1000 cm³
    QVERIFY(!t.w.viewport().inspectionMarkerShape().IsNull());
    dialog->table()->selectRow(0);
    QCOMPARE(asSet(t.w.selection()), (std::set<std::string>{a, b}));
    QVERIFY(!t.w.viewport().inspectionMarkerShape().IsNull());
    // A model change clears the list (and the marks) until it is checked again.
    t.run("move", {{"ids", json::array({b})}, {"vector", {2000, 0, 0}}});
    QTRY_COMPARE(dialog->table()->rowCount(), 0);
    QVERIFY(t.w.viewport().inspectionMarkerShape().IsNull());
    QPushButton* again = dialog->findChild<QPushButton*>(QStringLiteral("interferenceCheckModel"));
    QVERIFY(again);
    again->click();
    QCOMPARE(dialog->table()->rowCount(), 0);
    dialog->close();
  }

  void theAiSelects() {
    Window t;
    QVERIFY(t.open());
    const std::string a = t.box(0, 0, 0, 500, "a"), b = t.box(1000, 0, 0, 500, "b");
    t.run("set_attribute", {{"ids", json::array({a, b})}, {"key", "kind"}, {"value", "wall"}});
    const std::string c = t.box(2000, 0, 0, 500, "c");
    json r = t.run("select_similar", {{"by", "kind"}, {"ids", json::array({a})}});
    QVERIFY2(r["ok"].get<bool>(), r.dump().c_str());
    QCOMPARE(r["result"]["count"].get<int>(), 2);
    QCOMPARE(r["result"]["matched"][0].get<std::string>(), std::string("壁"));
    QCOMPARE(asSet(t.w.selection()), (std::set<std::string>{a, b}));
    r = t.run("invert_selection");
    QCOMPARE(asSet(r["result"]["ids"].get<std::vector<std::string>>()), (std::set<std::string>{c}));
    QCOMPARE(t.w.selection(), std::vector<std::string>{c});
    t.run("save_selection", {{"name", "壁2枚"}, {"ids", json::array({a, b})}});
    r = t.run("select_saved", {{"name", "壁2枚"}, {"add", true}});
    QCOMPARE(r["result"]["count"].get<int>(), 3);
    QVERIFY(!t.run("select_saved", {{"name", "ない"}})["ok"].get<bool>());
    QVERIFY(!t.run("select_similar", {{"by", "colour"}})["ok"].get<bool>());
    // The interference check is the core's command, the same in the app.
    r = t.run("check_interference");
    QVERIFY2(r["ok"].get<bool>(), r.dump().c_str());
    QCOMPARE(r["result"]["count"].get<int>(), 0);
  }
};

QTEST_MAIN(SmallToolsGui)
#include "test_smalltools_gui.moc"
