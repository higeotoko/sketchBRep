// Lane uxwalk3 (docs/lanes/uxwalk3.md): the places where a person putting a house right on the screen alone got stuck.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "ElidedLabel.h"
#include "MainWindow.h"
#include "OpeningGrips.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
json run(app::MainWindow& w, const std::string& command, json args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
// A south wall with a window (its middle at x), the fitting in it.
std::string wallWithWindow(app::MainWindow& w, double x, double base = 0) {
  const json wall = run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", base}});
  const std::string id = wall.contains("ids") ? wall.at("ids")[0].get<std::string>() : wall.at("id").get<std::string>();
  run(w, "place_openings", {{"host", id}, {"face_normal", {0, -1, 0}}, {"at", {x, 0, base + 1450}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  run(w, "set_opening_fittings", {{"host", id}, {"fitting", {{"type", "sliding_double"}}}});
  return id;
}
app::ToolEvent clickAt(app::MainWindow& w, const gp_Pnt& p) {
  app::ToolEvent e;
  e.pos = w.viewport().toWidget(p);
  return e;
}
bool row(app::MainWindow& w, int stage, const QString& title) {
  w.showPermitWorkflow();
  auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  if (phases->currentRow() == stage - 1) phases->setCurrentRow(stage == 1 ? 1 : 0);
  phases->setCurrentRow(stage - 1);
  auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0).startsWith(title)) {
      checks->setCurrentItem(checks->topLevelItem(i));
      return true;
    }
  return false;
}
void shown(app::MainWindow& w, int width = 1600) {
  w.resize(width, 950);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
}
}  // namespace

class UxWalk3Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // A click on a window shows its grips at once; something else selected, they go at once.
  void gripsComeAndGoWithTheSelection() {
    app::MainWindow w;
    shown(w);
    const std::string wall = wallWithWindow(w, 3 * M);
    const std::string box = run(w, "create_box", {{"origin", {0, -4000, 0}}, {"width", 500}, {"depth", 500}, {"height", 500}}).at("id");
    w.viewport().setStandardView(app::Viewport::StandardView::Iso);
    w.viewport().fitObjects({wall});
    w.viewport().syncNow();
    w.activateTool(app::MainWindow::ToolId::Select);
    w.setSelection({});
    // On the glass: only drawn, so the press went through to what is behind.
    QVERIFY(app::openingUnderCursor(w, clickAt(w, {3 * M, -60, 1450})));
    run(w, "ui_view_click", {{"at", {3 * M, -60, 1450}}});
    QVERIFY(!w.elementSelection().empty());
    QCOMPARE(w.elementSelection().front().objectId, wall);
    QVERIFY(w.viewport().gripCount() > 0);
    w.setSelection({box});
    QCOMPARE(w.viewport().gripCount(), std::size_t{0});
  }

  // 「モデルで N 個を選択」: lit over what hides it, and out of a plan that does not show it.
  void aSelectedThingIsSeen() {
    app::MainWindow w;
    shown(w);
    const std::string wall = wallWithWindow(w, 3 * M);
    run(w, "create_balcony", {{"host", wall}, {"at", {3 * M, -500}}, {"width", 2 * M}, {"depth", 910}, {"top", 3000}});
    QVERIFY(row(w, 6, QStringLiteral("バルコニーの防水・排水")));
    auto* go = w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    run(w, "ui_plan", {{"elevation", 0}});
    w.viewport().lockView(app::Viewport::StandardView::Top);
    w.viewport().setPlanCut(1100);
    go->click();
    QCOMPARE(w.selection().size(), std::size_t{1});
    QVERIFY(w.viewport().checkHighlightCount() > 0);
    QVERIFY(!w.viewport().planCut());
    const Bnd_Box b = w.modeler().document().worldBounds(*w.modeler().document().find(w.selection().front()));
    QVERIFY(w.viewport().rect().contains(w.viewport().toWidget(gp_Pnt((b.CornerMin().XYZ() + b.CornerMax().XYZ()) / 2))));
    w.setSelection({});
    QCOMPARE(w.viewport().checkHighlightCount(), std::size_t{0});
  }

  // A post in a window's way: the row leads to that window.
  void aPostInTheWayLeadsToItsOpening() {
    app::MainWindow w;
    shown(w);
    const std::string wall = wallWithWindow(w, 3 * M);
    const std::string post = run(w, "create_member", {{"start", {3 * M, 0, 0}}, {"end", {3 * M, 0, 2700}}, {"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}}).at("id");
    run(w, "set_attribute", {{"ids", {post}}, {"key", "kind"}, {"value", "column"}});
    const auto found = doc::membersThroughOpenings(w.modeler().document()).members;
    QCOMPARE(found.size(), std::size_t{1});
    QVERIFY(row(w, 3, QStringLiteral("開口を通る柱・間柱・筋かい")));
    auto* go = w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QCOMPARE(go->text(), QStringLiteral("当たっている開口を選ぶ"));
    go->click();
    QVERIFY(!w.elementSelection().empty());
    for (const auto& e : w.elementSelection()) QCOMPARE(e.objectId, wall);
    QVERIFY(w.viewport().gripCount() > 0);
    QVERIFY(w.viewport().checkHighlightCount() > 0);
  }

  // 仕様基準の照合: what its floors lack is given in the insulation's window: those of the same insulation, and the line goes on to the next.
  void theEnergyChecklistLeadsToWhatIsMissing() {
    app::MainWindow w;
    shown(w);
    const std::string site = run(w, "create_polygon", {{"points", {{-3000, -3000, 0}, {15000, -3000, 0}, {15000, 9000, 0}, {-3000, 9000, 0}}}}).at("id");
    run(w, "set_site_boundary", {{"outline", site}, {"source", "架空"}});
    run(w, "set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
    const auto floor = [&](double x, double mm) {
      const std::string id = run(w, "create_slab", {{"outline", {{x, 0}, {x + 3 * M, 0}, {x + 3 * M, 3 * M}, {x, 3 * M}}}, {"top", 600}, {"thickness", 24}}).at("id");
      run(w, "set_insulation", {{"ids", {id}}, {"material", "押出法ポリスチレンフォーム（架空）"}, {"thickness_mm", mm}, {"conductivity", 0.028}, {"source", "架空"}});
      return id;
    };
    const std::string one = floor(0, 65), two = floor(4 * M, 65), other = floor(8 * M, 90);
    const auto press = [&] {
      auto* go = w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
      QCOMPARE(go->text(), QStringLiteral("外気に接するかを入れる..."));
      bool given = false;
      QTimer::singleShot(300, &w, [&] {
        auto* dialog = w.findChild<QDialog*>(QStringLiteral("insulationDialog"));
        auto* exposure = dialog ? dialog->findChild<QComboBox*>(QStringLiteral("insulationExposure")) : nullptr;
        if (exposure) exposure->setCurrentIndex(exposure->findData(QStringLiteral("other"))), given = true;
        if (dialog) dialog->accept();
      });
      go->click();
      QVERIFY(given);
    };
    const auto exposureOf = [&](const std::string& id) { return w.modeler().document().find(id)->attributes.count("insulation_exposure"); };
    QVERIFY(row(w, 9, QStringLiteral("仕様基準の照合")));
    press();
    QCOMPARE(exposureOf(one) + exposureOf(two) + exposureOf(other), std::size_t{2});  // the 90 mm one is not given the 65 mm
    QVERIFY(w.modeler().document().find(other)->attributes.at("insulation").find("90") != std::string::npos);
    QVERIFY(row(w, 9, QStringLiteral("仕様基準の照合")));
    press();
    QCOMPARE(exposureOf(other), std::size_t{1});
    QVERIFY(row(w, 9, QStringLiteral("仕様基準の照合")));  // the reason, not only 「要確認」
    QVERIFY(w.findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"))->text().contains(QStringLiteral("理由　")));
    QVERIFY(w.modeler().document().find(other)->attributes.at("insulation").find("90") != std::string::npos);
  }

  // The words 「次に確認する項目 X」 and a way to X when another row is selected.
  void theNextItemIsOnePressAway() {
    app::MainWindow w;
    shown(w);
    wallWithWindow(w, 3 * M);
    w.showPermitWorkflow();
    w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"))->setCurrentRow(2);
    auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* next = w.findChild<QLabel*>(QStringLiteral("permitWorkflowNext"));
    auto* go = w.findChild<QPushButton*>(QStringLiteral("permitWorkflowGoNext"));
    QVERIFY(next->text().startsWith(QStringLiteral("次に確認する項目")));
    QVERIFY(go->isHidden());  // it is the one selected
    const QString item = checks->currentItem()->text(0);
    checks->setCurrentItem(checks->topLevelItem(checks->topLevelItemCount() - 1));
    QVERIFY(checks->currentItem()->text(0) != item);
    QVERIFY(!go->isHidden());
    go->click();
    QCOMPARE(checks->currentItem()->text(0), item);
    QVERIFY(go->isHidden());
  }

  // Another file opened from a plan: the whole house, not the part under the old plan's cut.
  void aFileOpenedFromAPlanIsWhole() {
    app::MainWindow w;
    shown(w);
    wallWithWindow(w, 3 * M);
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("a.sbr"));
    QVERIFY(w.saveFile(file));
    w.viewport().lockView(app::Viewport::StandardView::Top);
    w.viewport().setPlanCut(1100);
    QVERIFY(w.openFile(file));
    QVERIFY(!w.viewport().lockedView());
    QVERIFY(!w.viewport().planCut());
  }

  // A section cutting the view says so in words, and one press shows the whole; the section stays.
  void aSectionThatHidesHalfSaysSo() {
    app::MainWindow w;
    shown(w);
    wallWithWindow(w, 3 * M);
    auto* chip = w.findChild<QPushButton*>(QStringLiteral("sectionCutChip"));
    QVERIFY(chip && chip->isHidden());
    run(w, "set_section", {{"origin", {3 * M, 0, 0}}, {"normal", {1, 0, 0}}});
    QTRY_VERIFY(chip->isVisible());
    QVERIFY2(chip->text().contains(QStringLiteral("切って表示中")), qPrintable(chip->text()));
    QVERIFY2(chip->text().contains(QStringLiteral("外す")), qPrintable(chip->text()));
    // Lane comparefix1: over the view, not at the foot of the window.
    QVERIFY(chip->mapTo(&w, QPoint(0, 0)).y() < w.viewport().mapTo(&w, QPoint(0, 0)).y());
    chip->click();
    QVERIFY(chip->isHidden());
    QVERIFY(!w.modeler().document().settings().sectionDisplay.cuts);
    QCOMPARE(w.modeler().document().settings().sections.size(), std::size_t{1});
  }

  // 床を下げる: the words that come in while typing leave nothing cut.
  void theLoweredFloorWindowGrowsWithItsWords() {
    app::MainWindow w;
    shown(w);
    run(w, "create_wall", {{"points", {{0, 0}, {4 * M, 0}, {4 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2400}});
    const std::string room = run(w, "create_room", {{"at", {2 * M, 2 * M}}, {"base", 0}, {"name", "LDK"}}).at("id");
    bool looked = false;
    QStringList cut;
    QTimer::singleShot(300, &w, [&] {
      auto* dialog = w.findChild<QDialog*>(QStringLiteral("lowerFloorDialog"));
      if (!dialog) return;
      dialog->findChild<QLineEdit*>(QStringLiteral("lowerFloorDrop"))->setText(QStringLiteral("300"));
      if (auto* dig = dialog->findChild<QAbstractButton*>(QStringLiteral("lowerFloorDig"))) dig->setChecked(true);
      QTest::qWait(100);
      for (auto* label : dialog->findChildren<QLabel*>())
        if (label->wordWrap() && !label->text().isEmpty() && label->height() < label->heightForWidth(label->width())) cut << label->text().left(30);
      looked = true;
      dialog->reject();
    });
    w.showLowerFloorDialog(room);
    QVERIFY(looked);
    QVERIFY2(cut.isEmpty(), qPrintable(cut.join(QStringLiteral(" | "))));
  }

  // A proposal's words on a narrow window end with 「…」, its buttons on the screen.
  void aLongProposalEndsWithDots() {
    app::MainWindow w;
    shown(w, 1100);
    run(w, "propose", {{"commands", json::array({{{"command", "create_box"}, {"args", {{"origin", {0, 0, 0}}, {"width", 500}, {"depth", 500}, {"height", 500}}}}})},
                       {"description", "とても長い説明の提案です。とても長い説明の提案です。とても長い説明の提案です。とても長い説明の提案です。とても長い説明の提案です。"}});
    QVERIFY(w.hasPendingProposal());
    QTest::qWait(100);
    auto* label = static_cast<app::ElidedLabel*>(w.findChild<QLabel*>(QStringLiteral("proposalSummary")));
    auto* reject = w.findChild<QPushButton*>(QStringLiteral("proposalReject"));
    QVERIFY(reject->mapTo(&w, reject->rect().topRight()).x() < w.width());
    QVERIFY(label->isCut());
    QVERIFY(label->shownText().endsWith(QStringLiteral("…")));
    QVERIFY(label->geometry().right() < reject->geometry().left());
  }

  // Several lines in a narrow form column are as tall as they are.
  void aLongLineInAFormIsNotCut() {
    QWidget page;
    auto* form = new QFormLayout(&page);
    auto* label = new app::TallLabel(QStringLiteral("金属板（立平葺き） 0.4／下葺き材（ルーフィング） 1／野地板（構造用合板） 12／垂木（小屋組） 60"));
    form->addRow(QStringLiteral("層（上から）"), label);
    form->addRow(QStringLiteral("勾配"), new QLineEdit);
    page.resize(260, 120);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    QTRY_VERIFY(label->height() >= label->heightForWidth(label->width()));
  }
};

QTEST_MAIN(UxWalk3Gui)
#include "test_uxwalk3_gui.moc"
