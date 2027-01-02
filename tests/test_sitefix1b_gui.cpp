// Lane sitefix1b (docs/lanes/sitefix1b.md) on the screen: stage 3 has a line for each thing that does not fit; 「その場所を見る」 selects
// what is there and brings the place into view; 「直す...」 shows the proposal in blue and 「適用」 puts it in as one undo step; one with no
// one answer has no 「直す...」.
#include <QtTest/QtTest>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteFit.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
json run(app::MainWindow& w, const std::string& command, json args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
json made(app::MainWindow& w, const std::string& command, json args) {
  args["preview"] = false;
  args["expected_revision"] = w.modeler().history().revision();
  return run(w, command, args);
}
int count(app::MainWindow& w, const std::string& kind) {
  int n = 0;
  for (const auto& f : doc::siteFits(w.modeler().document())) n += f.kind == kind;
  return n;
}
struct Panel {
  QTreeWidget* checks = nullptr;
  QPushButton *show = nullptr, *fix = nullptr;
};
// Stage 3 with the first line whose title begins so.
Panel at(app::MainWindow& w, const QString& title, bool* found) {
  w.showPermitWorkflow();
  auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  if (phases->currentRow() == 2) phases->setCurrentRow(3);
  phases->setCurrentRow(2);
  Panel p{w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks")), w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit")),
          w.findChild<QPushButton*>(QStringLiteral("permitWorkflowFix"))};
  *found = false;
  for (int i = 0; i < p.checks->topLevelItemCount() && !*found; ++i)
    if (p.checks->topLevelItem(i)->text(0).startsWith(title)) p.checks->setCurrentItem(p.checks->topLevelItem(i)), *found = true;
  return p;
}
void picture(app::MainWindow& w, const char* name) {
  const QString folder = qEnvironmentVariable("SBR_PICTURES");
  if (folder.isEmpty()) return;
  QTest::qWait(400);
  const QString made = QString::fromStdString(run(w, "capture_window").value("image_path", std::string()));  // with the 3D view in it
  const QString to = QDir(folder).filePath(QString::fromLatin1(name));
  QFile::remove(to);
  QFile::copy(made, to);
}
// One storey on its frame, a stem down the middle, a hatch over the framing, a 人通口 by a bolt.
std::string house(app::MainWindow& w) {
  const json f = made(w, "generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}})}}}});
  double fl = 0;
  for (const auto& l : w.modeler().levels())
    if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
  double bolt = 1e300;
  for (const auto& o : w.modeler().document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "anchor_bolt") {
      const Bnd_Box b = w.modeler().document().worldBounds(o);
      if (std::abs((b.CornerMin().X() + b.CornerMax().X()) / 2 - 3 * M) < 10) bolt = std::min(bolt, (b.CornerMin().Y() + b.CornerMax().Y()) / 2);
    }
  made(w, "generate_foundation", {{"inputs", {{"frame", f.at("frame")}, {"passages_auto", false}, {"passages", json::array({{{"at", {3 * M, bolt + 320}}, {"width", 600}}})}}}});
  run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
  run(w, "create_room", {{"at", {2 * M, 3 * M}}, {"base", fl}, {"name", "LDK"}});
  return run(w, "place_device", {{"kind", "floor_hatch"}, {"position", {4 * M, 2 * M, fl}}}).at("id");
}
}  // namespace

class SiteFix1bGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Lane base522: none yet: the button is the tool that puts one, not 「その場所を見る（8 個）」.
  void withNoHatchTheButtonPutsOne() {
    app::MainWindow w;
    w.resize(1600, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    run(w, "delete", {{"ids", {house(w)}}});
    QCOMPARE(count(w, "underfloor_no_hatch"), 1);
    bool found = false;
    Panel p = at(w, QStringLiteral("床下点検口が無い"), &found);
    QVERIFY(found);
    QCOMPARE(p.show->text(), QStringLiteral("床下点検口を置く"));
    p.show->click();
    const QString told = QString::fromStdString(run(w, "ui_windows").value("status", std::string()));
    QVERIFY2(told.contains(QStringLiteral("床下点検口")) && told.contains(QStringLiteral("クリック")), qPrintable(told));
  }

  void aLineIsShownThenPutRightInOneStep() {
    app::MainWindow w;
    w.resize(1600, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    const std::string hatch = house(w);
    QCOMPARE(count(w, "hatch_over_framing"), 1);
    QCOMPARE(count(w, "bolt_beside_passage"), 1);
    bool found = false;
    Panel p = at(w, QStringLiteral("床下点検口の下に材"), &found);
    QVERIFY(found);
    QVERIFY(p.show->isVisible() && p.fix->isVisible());
    // 見る: the hatch and what it is over selected, and the view brought to the place
    w.setSelection({});
    w.viewport().fitAll();
    doc::CameraState whole, close;
    w.viewport().storeCamera(whole);
    QVERIFY2(p.show->text().contains(QStringLiteral("その場所を見る")), qPrintable(p.show->text()));
    p.show->click();
    w.viewport().storeCamera(close);
    QVERIFY(w.selection().size() >= 2);
    QCOMPARE(w.selection().front(), hatch);
    QVERIFY(w.viewport().checkHighlightCount() > 0);  // over the walls and the floor that hide it
    w.setSelection({});
    QCOMPARE(w.viewport().checkHighlightCount(), std::size_t{0});
    p.show->click();
    QVERIFY2(close.scale < whole.scale * 0.8, qPrintable(QStringLiteral("%1 → %2").arg(whole.scale).arg(close.scale)));
    QTest::qWait(500);  // a late refresh of the panels leaves it lit
    QVERIFY(w.viewport().checkHighlightCount() > 0);
    picture(w, "sitefix1b_1_show.png");
    // 直す: in blue, nothing changed; 却下 leaves it, 適用 is one step
    const auto revision = w.modeler().history().revision();
    p.fix->click();
    QVERIFY(w.hasPendingProposal());
    QCOMPARE(w.modeler().history().revision(), revision);
    picture(w, "sitefix1b_2_preview.png");
    w.rejectProposal();
    QCOMPARE(w.viewport().checkHighlightCount(), std::size_t{0});
    QCOMPARE(count(w, "hatch_over_framing"), 1);
    p = at(w, QStringLiteral("床下点検口の下に材"), &found);
    p.fix->click();
    QVERIFY(w.hasPendingProposal());
    w.applyProposal();
    QCOMPARE(count(w, "hatch_over_framing"), 0);
    at(w, QStringLiteral("床下点検口の下に材"), &found);
    QVERIFY(!found);
    w.modeler().undo();
    QCOMPARE(count(w, "hatch_over_framing"), 1);

    p = at(w, QStringLiteral("人通口の縁にボルト"), &found);
    QVERIFY(found);
    p.fix->click();
    QVERIFY(w.hasPendingProposal());
    picture(w, "sitefix1b_3_passage.png");
    w.applyProposal();
    QCOMPARE(count(w, "bolt_beside_passage"), 0);
    w.modeler().undo();
    QCOMPARE(count(w, "bolt_beside_passage"), 1);
  }

  // No one answer: only 「その場所を見る」. One with no place to go: said why, nothing changed.
  void withNoAnswerTheScreenSaysSo() {
    app::MainWindow w;
    w.resize(1600, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    house(w);
    run(w, "place_device", {{"kind", "range_hood"}, {"position", {1200, 2000, 2700}}, {"airflow", {-1, 0}}});
    bool found = false;
    Panel p = at(w, QStringLiteral("壁から離れたフード"), &found);
    QVERIFY(found);
    QVERIFY(p.fix->isVisible());
    QString why;
    QTimer::singleShot(300, &w, [&] {
      if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
        why = box->text();
        box->accept();
      }
    });
    const auto revision = w.modeler().history().revision();
    p.fix->click();
    QVERIFY2(why.contains(QStringLiteral("こんろがありません")), qPrintable(why));
    QVERIFY(!w.hasPendingProposal());
    QCOMPARE(w.modeler().history().revision(), revision);
    // A line with nothing to repair has no 「直す...」. (Lane uilayout1: what is asked for is listed first, so one of the others.)
    QTreeWidgetItem* settled = nullptr;
    for (int i = 0; i < p.checks->topLevelItemCount() && !settled; ++i)
      if (p.checks->topLevelItem(i)->text(1) != QStringLiteral("要確認")) settled = p.checks->topLevelItem(i);
    QVERIFY(settled);
    p.checks->setCurrentItem(settled);
    QVERIFY(!p.fix->isVisible());
  }
};
QTEST_MAIN(SiteFix1bGui)
#include "test_sitefix1b_gui.moc"
