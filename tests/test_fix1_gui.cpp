// Lane fix1 (docs/lanes/fix1.md) on the screen: 木造 › 直し案（構造の NG）... lists each NG with its proposals and their
// effect; ticked ones are tried on a copy (「効果を確かめる」, nothing changes), shown in blue (「青いプレビューで見る」) and
// put in by 「適用」 as one undo step. On the small house of tests/test_bearingwall.cpp, short in 1階 Y.
#include <QtTest/QtTest>
#include <QAction>
#include <QDateTime>
#include <QDialog>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeWidget>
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
double level(const doc::Modeler& m, const std::string& suffix) {
  for (const auto& l : m.document().settings().levels)
    if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) return l.elevation;
  return 0;
}
// tests/test_bearingwall.cpp's house (weights 45 / 15): 1階 Y is short.
void house(doc::Modeler& m, api::CommandApi& api) {
  const auto br = [](int storey, int i, int j, int u, int v) { return json{{"storey", storey}, {"from", {i, j}}, {"to", {u, v}}}; };
  json inputs = {{"x_bays", 6}, {"y_bays", 4},
                 {"braces", json::array({br(1, 0, 0, 1, 0), br(1, 5, 4, 6, 4), br(1, 0, 0, 0, 1), br(1, 6, 3, 6, 4),
                                         br(2, 0, 0, 1, 0), br(2, 5, 4, 6, 4), br(2, 0, 0, 0, 1), br(2, 6, 3, 6, 4)})}};
  const json made = call(api, "generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  call(api, "generate_foundation", {{"inputs", {{"frame", made.value("frame", std::string())}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const double fl1 = level(m, "1FL"), fl2 = level(m, "2FL");
  call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                            {"height", fl2 - fl1}, {"base", fl1}});
  call(api, "create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"height", fl2 - fl1}, {"base", fl1}});
  call(api, "create_wall", {{"points", json::array({{6 * M, 4 * M}, {0, 4 * M}})}, {"type", "exterior_siding"}, {"height", 2600}, {"base", fl2}});
  const auto floor = [](std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 19.87}, {"weight_kn", weight}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  };
  const auto wall = [](std::string id, std::string f, std::string d, json s, json e) {
    return json{{"id", id}, {"floor", f}, {"direction", d}, {"spec", "brace_45x90"}, {"start", s}, {"end", e}, {"height_mm", 2700}, {"verified", true}};
  };
  json given{{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
             {"floors", {floor("1", 45), floor("2", 15)}},
             {"walls", {wall("a", "1", "X", {0, 0}, {M, 0}), wall("b", "1", "X", {5 * M, 4 * M}, {6 * M, 4 * M}),
                        wall("c", "1", "Y", {0, 0}, {0, M}), wall("d", "1", "Y", {6 * M, 3 * M}, {6 * M, 4 * M}),
                        wall("e", "2", "X", {0, 0}, {M, 0}), wall("f", "2", "X", {5 * M, 4 * M}, {6 * M, 4 * M}),
                        wall("g", "2", "Y", {0, 0}, {0, M}), wall("h", "2", "Y", {6 * M, 3 * M}, {6 * M, 4 * M})}}};
  call(api, "set_wall_calculation", {{"inputs", given}});
}
int fails(api::CommandApi& api) { return call(api, "check_structure", json::object()).at("verdict").at("fail").get<int>(); }
}  // namespace

class StructureFixesGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theProposalsAreTickedTriedShownAndApplied() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    house(m, api);
    const int before = fails(api);
    QVERIFY(before > 0);
    auto* action = w.findChild<QAction*>(QStringLiteral("structureFixesAction"));
    QVERIFY(action);
    action->trigger();
    QDialog* dialog = w.findChild<QDialog*>(QStringLiteral("structureFixesDialog"));
    QVERIFY(dialog);
    auto* tree = dialog->findChild<QTreeWidget*>(QStringLiteral("structureFixesTree"));
    auto* message = dialog->findChild<QLabel*>(QStringLiteral("structureFixesMessage"));
    QVERIFY(tree && message);
    QVERIFY2(tree->topLevelItemCount() > 0, qPrintable(message->text()));
    QVERIFY2(message->text().contains(QStringLiteral("直し案")), qPrintable(message->text()));
    // lane fix2: a bar with the step's name, not just an hourglass
    auto* bar = dialog->findChild<QProgressBar*>(QStringLiteral("structureFixesProgress"));
    auto* stepName = dialog->findChild<QLabel*>(QStringLiteral("structureFixesStep"));
    QVERIFY(bar && stepName);
    QCOMPARE(bar->value(), 100);
    QCOMPARE(stepName->text(), QStringLiteral("終わりました"));
    // The 1階 Y NG and its first two proposals (two walls make it).
    QTreeWidgetItem* ng = nullptr;
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
      if (tree->topLevelItem(i)->text(0).contains(QStringLiteral("1階 Y"))) ng = tree->topLevelItem(i);
    QVERIFY(ng);
    QVERIFY(ng->childCount() >= 2);
    QVERIFY2(ng->child(0)->text(1).contains(QStringLiteral("壁量")), qPrintable(ng->child(0)->text(1)));
    QVERIFY(ng->child(0)->text(0).contains(QStringLiteral("耐力壁")));
    ng->child(0)->setCheckState(0, Qt::Checked);
    ng->child(1)->setCheckState(0, Qt::Checked);
    const auto steps = m.history().undoCount();
    dialog->findChild<QPushButton*>(QStringLiteral("structureFixesCheck"))->click();
    QVERIFY2(message->text().contains(QStringLiteral("まだ何も変えていません")), qPrintable(message->text()));
    QCOMPARE(m.history().undoCount(), steps);
    QCOMPARE(fails(api), before);
    dialog->findChild<QPushButton*>(QStringLiteral("structureFixesShow"))->click();
    QCOMPARE(fails(api), before);  // in blue, not made yet
    w.applyProposal();
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(fails(api) < before, qPrintable(QString::number(fails(api))));
  }
};

namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME", QByteArray("sketchbrep-ai-test-fix1-") + QByteArray::number(QDateTime::currentMSecsSinceEpoch()));
  return true;
}();
}  // namespace

QTEST_MAIN(StructureFixesGui)
#include "test_fix1_gui.moc"
