// Lane fix3 (docs/lanes/fix3.md) on the screen: a frame column selected, the properties panel has 「柱頭・柱脚の金物」 -
// a pick of 表三's (い)〜(ぬ) or 未入力 for the 柱頭 and the 柱脚, the method needed beside it and the check (NG in red);
// many columns set at once as one undo step; 「要る接合方法にそろえる」; and the 直し案 window's N値 row, clicked, selects
// its column and shows it. On the small house of tests/test_fix1_gui.cpp.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QElapsedTimer>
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
  // All four sides (lane wallmove1): a brace with no wall drawn on its line is not counted, nor its columns' N values.
  call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                            {"height", 2600}, {"base", fl2}});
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
// The evaluated 1階 columns (not through columns) whose head needs more than (い): their object ids and N値 rows.
std::vector<std::pair<doc::ObjectId, json>> posts(doc::Modeler& m, api::CommandApi& api) {
  std::map<std::string, doc::ObjectId> byKey;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "column" && o.attributes.count("frame_key")) byKey[o.attributes.at("frame_key")] = o.id;
  std::vector<std::pair<doc::ObjectId, json>> out;
  const json n = call(api, "column_n_values", json::object());  // a local: a temporary's member dangles in the loop
  for (const auto& c : n.at("columns")) {
    const std::string column = c.value("column", std::string()), head = c.value("head", std::string());
    if (c.value("status", std::string()) != "evaluated" || !c.contains("head_key") || !c.contains("foot_key") || head == "(い)" ||
        head.rfind("(", 0) != 0 || !byKey.count(column))
      continue;
    out.push_back({byKey.at(column), c});
  }
  return out;
}
void choose(QComboBox* combo, const QString& mark) {
  combo->setCurrentIndex(combo->findData(mark));
  emit combo->activated(combo->currentIndex());
  QTest::qWait(50);  // the main window sets them on the next turn of the event loop
}
}  // namespace

class ColumnJointsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theMetalIsPickedOnThePanelAndTheNValueRowShowsItsColumn() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    house(m, api);
    const auto list = posts(m, api);
    QVERIFY2(list.size() >= 2, qPrintable(QString::number(list.size())));
    const auto& [id, row] = list.front();
    // one column: its head set to (い), lower than needed - NG in red
    w.setSelection({id});
    QTest::qWait(50);
    auto* head = w.findChild<QComboBox*>(QStringLiteral("columnJointHead"));
    auto* foot = w.findChild<QComboBox*>(QStringLiteral("columnJointFoot"));
    auto* check = w.findChild<QLabel*>(QStringLiteral("columnJointCheck"));
    QVERIFY(head && foot && check);
    QCOMPARE(head->currentText(), QStringLiteral("未入力"));
    QVERIFY2(check->text().contains(QStringLiteral("未評価")), qPrintable(check->text()));
    QCOMPARE(head->count(), 11);  // 未入力 and (い)〜(ぬ)
    auto steps = m.history().undoCount();
    choose(head, QStringLiteral("(い)"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(doc::Modeler::columnJointsOf(m.document()).at(row.at("head_key").get<std::string>()), std::string("(い)"));
    check = w.findChild<QLabel*>(QStringLiteral("columnJointCheck"));
    QVERIFY2(check->text().contains(QStringLiteral("NG")), qPrintable(check->text()));
    // the 直し案 window: the N値 row clicked selects this column
    w.setSelection({});
    w.findChild<QAction*>(QStringLiteral("structureFixesAction"))->trigger();
    QDialog* dialog = w.findChild<QDialog*>(QStringLiteral("structureFixesDialog"));
    QVERIFY(dialog);
    auto* tree = dialog->findChild<QTreeWidget*>(QStringLiteral("structureFixesTree"));
    QTreeWidgetItem* nRow = nullptr;
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
      if (!tree->topLevelItem(i)->data(0, Qt::UserRole + 1).toString().isEmpty()) nRow = tree->topLevelItem(i);
    QVERIFY(nRow);
    QVERIFY(nRow->text(0).contains(QStringLiteral("柱を選んで見る")));
    tree->setCurrentItem(nRow);
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{id});
    dialog->close();
    QTest::qWait(50);
    // two columns: their feet set together as one undo step
    const doc::ObjectId other = list.at(1).first;
    w.setSelection({id, other});
    QTest::qWait(50);
    foot = w.findChild<QComboBox*>(QStringLiteral("columnJointFoot"));
    head = w.findChild<QComboBox*>(QStringLiteral("columnJointHead"));
    QVERIFY(foot && head);
    QCOMPARE(head->currentIndex(), -1);  // the two heads differ: (い) and 未入力
    steps = m.history().undoCount();
    choose(foot, QStringLiteral("(ぬ)"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    auto put = doc::Modeler::columnJointsOf(m.document());
    QCOMPARE(put.at(row.at("foot_key").get<std::string>()), std::string("(ぬ)"));
    QCOMPARE(put.at(list.at(1).second.at("foot_key").get<std::string>()), std::string("(ぬ)"));
    // 要る接合方法にそろえる: every end as the N value needs, the check OK
    auto* match = w.findChild<QPushButton*>(QStringLiteral("columnJointMatchNeed"));
    QVERIFY(match);
    steps = m.history().undoCount();
    match->click();
    QTest::qWait(50);
    QCOMPARE(m.history().undoCount(), steps + 1);
    put = doc::Modeler::columnJointsOf(m.document());
    QCOMPARE(put.at(row.at("head_key").get<std::string>()), row.at("head").get<std::string>());
    check = w.findChild<QLabel*>(QStringLiteral("columnJointCheck"));
    QVERIFY2(check->text().contains(QStringLiteral("OK")), qPrintable(check->text()));
    // 未入力 takes it away
    choose(w.findChild<QComboBox*>(QStringLiteral("columnJointHead")), QString());
    QVERIFY(!doc::Modeler::columnJointsOf(m.document()).count(row.at("head_key").get<std::string>()));
    // one Ctrl+Z gives it back
    m.undo();
    QCOMPARE(doc::Modeler::columnJointsOf(m.document()).at(row.at("head_key").get<std::string>()), row.at("head").get<std::string>());
  }

  // On a copy of an example (SBR_FIX3_EXAMPLE, e.g. 例題H with 金物 entered; skipped without it): the first click on a
  // column reads the N value once (timed), the next is quick; the pick and the check are there; a screenshot to
  // SBR_FIX3_SHOT. Never saved.
  void onAnExampleTheFirstClickReadsTheNValueOnce() {
    const QString path = qEnvironmentVariable("SBR_FIX3_EXAMPLE");
    if (path.isEmpty()) QSKIP("SBR_FIX3_EXAMPLE not set");
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openFile(path));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto list = posts(m, api);
    QVERIFY(list.size() >= 2);
    QElapsedTimer t;
    t.start();
    w.setSelection({list.front().first});
    QTest::qWait(10);
    const qint64 first = t.restart();
    w.setSelection({list.at(1).first});
    QTest::qWait(10);
    const qint64 second = t.elapsed();
    auto* check = w.findChild<QLabel*>(QStringLiteral("columnJointCheck"));
    QVERIFY(check && w.findChild<QComboBox*>(QStringLiteral("columnJointHead")));
    qInfo("first click %lld ms, second %lld ms; %s", first, second, qPrintable(check->text()));
    QVERIFY2(second < 1500, qPrintable(QString::number(second)));
    if (const QString shot = qEnvironmentVariable("SBR_FIX3_SHOT"); !shot.isEmpty()) w.grab().save(shot);
  }
};

namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME", QByteArray("sketchbrep-ai-test-fix3-") + QByteArray::number(QDateTime::currentMSecsSinceEpoch()));
  return true;
}();
}  // namespace

QTEST_MAIN(ColumnJointsGui)
#include "test_fix3_gui.moc"
