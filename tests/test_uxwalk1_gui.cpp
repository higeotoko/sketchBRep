// Lane uxwalk1 (docs/lanes/uxwalk1.md): a small house made by the screen alone, and each place it stopped, as a person meets it.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <set>
#include <string>
#include <vector>
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QMessageBox>
#include <QTimer>
#include <QTextBrowser>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "AiBridge.h"
#include "InputLinks.h"
#include "MainWindow.h"
#include "UiDriver.h"
#include "Viewport.h"
#include "sbr/BearingWall.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using app::MainWindow;
using json = nlohmann::json;

namespace {
QString s8(const char* s) { return QString::fromUtf8(s); }
bool shown(MainWindow& w) {
  w.resize(1400, 900);
  w.show();
  return QTest::qWaitForWindowExposed(&w);
}
json run(MainWindow& w, const std::string& command, const json& args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
// Runs `step` on the next modal dialog; false when none came.
bool inDialog(MainWindow& w, const char* action, const std::function<void(QDialog*)>& step) {
  auto* a = w.findChild<QAction*>(QString::fromLatin1(action));
  if (!a) return false;
  bool seen = false;
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&] {
    auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    for (QWidget* top : QApplication::topLevelWidgets())  // (「耐力壁を入れる」 stays beside the view: lane blankwalk5)
      if (!d && top->isVisible() && top->objectName() == s8("bearingWallDialog")) d = qobject_cast<QDialog*>(top);
    if (!d || qobject_cast<QProgressDialog*>(d)) return;  // the wait before a window is not the window
    timer.stop();
    seen = true;
    step(d);
    if (d->isVisible()) d->reject();
  });
  timer.start(30);
  a->trigger();
  return seen;
}
struct Row {
  QTreeWidgetItem* item = nullptr;
  QPushButton* button = nullptr;
  QLabel* details = nullptr;
};
Row workflowRow(MainWindow& w, int stage, const char* name) {
  w.showPermitWorkflow();
  auto* phases = w.findChild<QListWidget*>(s8("permitWorkflowPhases"));
  if (phases->currentRow() == stage - 1) phases->setCurrentRow(stage % 12);  // the document changed: the rows are read again
  phases->setCurrentRow(stage - 1);
  auto* checks = w.findChild<QTreeWidget*>(s8("permitWorkflowChecks"));
  Row row;
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0) == s8(name)) row.item = checks->topLevelItem(i);
  if (row.item) checks->setCurrentItem(row.item);
  row.button = w.findChild<QPushButton*>(s8("permitWorkflowEdit"));
  row.details = w.findChild<QLabel*>(s8("permitWorkflowDetails"));
  return row;
}
doc::ObjectId site(MainWindow& w) {
  return run(w, "create_polygon", {{"points", {{-2400, -3000, 0}, {9600, -3000, 0}, {9600, 8000, 0}, {-2400, 8000, 0}}}}).at("id").get<std::string>();
}
void levels(MainWindow& w) {
  run(w, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "2FL"}, {"elevation", 3450}}, {{"name", "軒高"}, {"elevation", 6250}}}}});
}
}  // namespace

class GuiUxWalk1 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { QSettings().clear(); }

  // OK pressed without the source: the window went, and what was typed with it.
  void boundaryAndNorthWaitForTheirSource() {
    MainWindow w;
    QVERIFY(shown(w));
    w.setSelection({site(w)});
    for (const char* action : {"setSiteBoundaryAction", "siteNorthByPointsAction"})
      QVERIFY2(inDialog(w, action, [&](QDialog* d) {
        auto* source = d->findChild<QLineEdit*>(s8("sourcedValueSource"));
        QVERIFY(source);
        auto* ok = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
        source->clear();
        QVERIFY(!ok->isEnabled());
        QVERIFY(d->findChild<QLabel*>(s8("sourcedValueWhy"))->isVisible());
        source->setText(s8("測量図"));
        QVERIFY(ok->isEnabled());
      }), action);
  }

  // Lane trialwalk1 (docs/lanes/trialwalk1.md): the same of the use zone and the insulation; 未入力にする needs none.
  void zoneAndInsulationWaitForTheirSource() {
    MainWindow w;
    QVERIFY(shown(w));
    run(w, "set_site_boundary", {{"outline", site(w)}, {"source", "測量図"}});
    QVERIFY(inDialog(w, "siteZoneAction", [&](QDialog* d) {
      auto* source = d->findChild<QLineEdit*>(s8("sourcedValueSource"));
      auto* choice = d->findChild<QComboBox*>(s8("sourcedValueChoice"));
      auto* ok = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      QVERIFY(source && choice);
      source->clear();
      QVERIFY(ok->isEnabled());  // 未入力にする
      choice->setCurrentIndex(0);
      QVERIFY(!ok->isEnabled());
      QVERIFY(d->findChild<QLabel*>(s8("sourcedValueWhy"))->isVisible());
      source->setText(s8("都市計画図"));
      QVERIFY(ok->isEnabled());
    }));
    const json wall = run(w, "create_wall", {{"points", {{0, 0}, {3640, 0}}}, {"thickness", 120}, {"height", 2800}});
    w.setSelection({wall.at("ids")[0].get<std::string>()});
    QVERIFY(inDialog(w, "insulationAction", [&](QDialog* d) {
      auto* ok = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      auto* why = d->findChild<QLabel*>(s8("insulationWhy"));
      QVERIFY(why && ok->isEnabled());  // no material: takes the insulation off
      d->findChild<QLineEdit*>(s8("insulationMaterial"))->setText(s8("グラスウール 16K"));
      QVERIFY(!ok->isEnabled() && why->text().contains(s8("厚さ")));
      d->findChild<QDoubleSpinBox*>(s8("insulationThickness"))->setValue(105);
      QVERIFY(!ok->isEnabled() && why->text().contains(s8("資料")));
      d->findChild<QLineEdit*>(s8("insulationSource"))->setText(s8("カタログ"));
      QVERIFY(ok->isEnabled() && why->text().isEmpty());
    }));
  }

  // Lane trialwalk1: the storey previewed is the plan shown (2FL's walls are above 1FL's cut).
  void thePlanGoesToTheStoreyPreviewed() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    w.showPlanAt(550, s8("1FL"));
    w.findChild<QAction*>(s8("layoutStoreyAction"))->trigger();
    auto* d = w.findChild<QDialog*>(s8("layoutStoreyDialog"));
    QVERIFY(d);
    auto* level = d->findChild<QComboBox*>(s8("layoutStoreyLevel"));
    level->setCurrentIndex(level->findText(s8("2FL"), Qt::MatchStartsWith));
    auto* rooms = d->findChild<QTableWidget*>(s8("layoutStoreyRooms"));
    const QStringList cells{s8("寝室"), s8("寝室"), s8("0"), s8("0"), s8("3640"), s8("3640")};
    for (int c = 0; c < cells.size(); ++c) rooms->item(0, c)->setText(cells[c]);
    d->findChild<QPushButton*>(s8("layoutStoreyMake"))->click();
    QVERIFY2(w.findChild<QPushButton*>(s8("proposalApply"))->isVisible(), qPrintable(d->findChild<QLabel*>(s8("layoutStoreyMessage"))->text()));
    QVERIFY(w.viewport().planCut());
    QCOMPARE(*w.viewport().planCut(), 3450.0 + 1100.0);
  }

  // Lane trialwalk1: the first save begins in the person's documents, not in the app's own folder.
  void theFirstSaveBeginsInTheDocuments() {
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    MainWindow w;
    QVERIFY(shown(w));
    QString folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) folder = QDir::homePath();
    QVERIFY(inDialog(w, "saveAsAction", [&](QDialog* d) {
      auto* files = qobject_cast<QFileDialog*>(d);
      QVERIFY(files);
      QCOMPARE(files->directory().canonicalPath(), QDir(folder).canonicalPath());
    }));
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
  }

  // Lane trialwalk1: a list's marks through the driver.
  void driverTicksAListsRow() {
    MainWindow w;
    auto* list = new QListWidget(&w);
    list->setObjectName(s8("trialTicks"));
    for (const char* name : {"a", "b"}) {
      auto* item = new QListWidgetItem(s8(name), list);
      item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
      item->setCheckState(Qt::Unchecked);
    }
    app::ui::set(list, true, 1, -1);
    QCOMPARE(list->item(0)->checkState(), Qt::Unchecked);
    QCOMPARE(list->item(1)->checkState(), Qt::Checked);
    app::ui::set(list, "a", 0, -1);  // chosen only
    QCOMPARE(list->item(0)->checkState(), Qt::Unchecked);
    QCOMPARE(list->currentRow(), 0);
  }

  // One menu of the site, every item in it (境界標 was left alone under ファイル).
  void oneSiteMenu() {
    MainWindow w;
    auto* menu = w.findChild<QMenu*>(s8("siteMenu"));
    auto* markers = w.findChild<QAction*>(s8("siteMarkersAction"));
    QVERIFY(menu && markers);
    QVERIFY(menu->actions().contains(markers));
    int menus = 0;
    for (const QMenu* m : w.findChildren<QMenu*>())
      if (m->title() == s8("敷地・配置図") && m->menuAction()->associatedObjects().size() > 0) ++menus;
    QCOMPARE(menus, 1);
  }

  // The names of the items are read as they are, over as many rows as the panel has room for.
  void workflowItemsAreReadable() {
    MainWindow w;
    QVERIFY(shown(w));
    w.showPermitWorkflow();
    QTest::qWait(100);
    auto* checks = w.findChild<QTreeWidget*>(s8("permitWorkflowChecks"));
    QVERIFY2(checks->columnWidth(0) >= checks->viewport()->width() * 54 / 100, qPrintable(QString::number(checks->columnWidth(0))));
    const auto* last = checks->topLevelItem(checks->topLevelItemCount() - 1);
    QVERIFY(checks->topLevelItemCount() > 10);
    if (const QString to = qEnvironmentVariable("SBR_PANELFIX_SHOT"); !to.isEmpty()) w.grab().save(to);
    QVERIFY(checks->viewport()->rect().contains(checks->visualItemRect(last)));
    // Lane panelfix1: in a small window, in every stage: the item's column keeps its share beside the scroll bar, and the
    // last row not folded away can be brought into sight, whole.
    w.setMinimumSize(0, 0);
    w.resize(1100, 640);
    auto* phases = w.findChild<QListWidget*>(s8("permitWorkflowPhases"));
    for (int stage = 0; stage < 12; ++stage) {
      phases->setCurrentRow(stage);
      QTest::qWait(60);
      QVERIFY2(checks->columnWidth(0) >= checks->viewport()->width() * 54 / 100, qPrintable(QString::number(stage + 1)));
      QTreeWidgetItem* end = nullptr;
      for (int i = 0; i < checks->topLevelItemCount(); ++i)
        if (!checks->topLevelItem(i)->isHidden()) end = checks->topLevelItem(i);
      QVERIFY(end);
      checks->scrollToItem(end);
      QTest::qWait(20);
      QVERIFY2(checks->viewport()->rect().contains(checks->visualItemRect(end)), qPrintable(QString::number(stage + 1)));
    }
  }

  void noWordsForAnAiOnTheScreen() {
    QCOMPARE(app::withoutAiWords(s8("値を入れます（AI は set_x）。次")), s8("値を入れます。次"));
    QCOMPARE(app::withoutAiWords(s8("未入力です（屋根のプロパティ、AI は set_roof_tiles）。")), s8("未入力です（屋根のプロパティ）。"));
    QCOMPARE(app::withoutAiWords(s8("ツール › 木造 › 風圧力（令87条）...で入れます")), s8("ツール › 木造 › 風圧力（令87条）...で入れます"));
    QCOMPARE(app::withoutAiWords(s8("「外皮の入力」（AI の envelope_inputs）。入力は「外皮」（AI の set_envelope_inputs）。")), s8("「外皮の入力」。入力は「外皮」。"));
    QCOMPARE(app::withoutAiWords(s8("書き出しもできます。AI の energy_house_info・send_house_xml）。")), s8("書き出しもできます）。"));
    QCOMPARE(app::withoutAiWords(s8("（換気上有効な開口 0.00 m²。set_opening_daylight ventilation_m2）")), s8("（換気上有効な開口 0.00 m²）"));
    MainWindow w;
    QVERIFY(shown(w));
    w.setSelection({});
    for (int stage = 1; stage <= 12; ++stage) {
      w.showPermitWorkflow();
      w.findChild<QListWidget*>(s8("permitWorkflowPhases"))->setCurrentRow(stage - 1);
      auto* checks = w.findChild<QTreeWidget*>(s8("permitWorkflowChecks"));
      for (int i = 0; i < checks->topLevelItemCount(); ++i) {
        checks->setCurrentItem(checks->topLevelItem(i));
        const QString said = w.findChild<QLabel*>(s8("permitWorkflowDetails"))->text();
        QVERIFY2(!said.contains(QRegularExpression(s8("AI [はの] [a-z]"))), qPrintable(said));
      }
    }
  }

  // With the storeys decided the way on is the table of rooms; its window opens at 1FL, then at 2FL.
  void planStageLeadsToTheTableOfRooms() {
    MainWindow w;
    QVERIFY(shown(w));
    QCOMPARE(workflowRow(w, 3, "平面").button->text(), s8("階（レベル）を決める..."));
    levels(w);
    for (const auto& [stage, name] : {std::pair{2, "壁と階"}, std::pair{3, "平面"}}) {
      const Row row = workflowRow(w, stage, name);
      QVERIFY(row.item);
      QVERIFY(row.button->isVisible());
      QCOMPARE(row.button->text(), s8("間取りの表から作る..."));
    }
    const auto openedAt = [&] {
      w.findChild<QPushButton*>(s8("permitWorkflowEdit"))->click();
      QDialog* d = nullptr;
      for (auto* x : w.findChildren<QDialog*>(s8("layoutStoreyDialog")))
        if (x->isVisible()) d = x;
      return d;
    };
    QDialog* first = openedAt();
    QVERIFY(first);
    QVERIFY(first->findChild<QComboBox*>(s8("layoutStoreyLevel"))->currentText().startsWith(s8("1FL")));
    // the openings' column is wide enough for its words
    auto* table = first->findChild<QTableWidget*>(s8("layoutStoreyRooms"));
    QVERIFY2(table->columnWidth(6) >= 180, qPrintable(QString::number(table->columnWidth(6))));
    for (const auto& [c, words] : {std::pair{0, "居間"}, std::pair{2, "0"}, std::pair{3, "0"}, std::pair{4, "3640"}, std::pair{5, "3640"}}) table->item(0, c)->setText(s8(words));
    first->findChild<QPushButton*>(s8("layoutStoreyPreview"))->click();
    const QString told = first->findChild<QLabel*>(s8("layoutStoreyMessage"))->text();
    QVERIFY2(told.contains(s8("外壁 窯業系サイディング")) && !told.contains(s8("exterior_")), qPrintable(told));
    first->close();
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}}}});
    // the storey above is named, with the same way on
    const Row above = workflowRow(w, 3, "2FL の平面");
    QVERIFY(above.item);
    QCOMPARE(above.item->text(1), s8("未入力"));
    QCOMPARE(above.button->text(), s8("間取りの表から作る..."));
    QVERIFY(!workflowRow(w, 3, "軒高 の平面").item);
    QAction* again = w.findChild<QAction*>(s8("layoutStoreyAction"));
    again->trigger();
    QDialog* second = nullptr;
    for (auto* x : w.findChildren<QDialog*>(s8("layoutStoreyDialog")))
      if (x->isVisible()) second = x;
    QVERIFY(second);
    QVERIFY(second->findChild<QComboBox*>(s8("layoutStoreyLevel"))->currentText().startsWith(s8("2FL")));
  }

  // Stages 5 to 8 say what is missing with the way to it, and the frame has its row.
  void laterStagesHaveTheirWayOn() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    for (const char* level : {"1FL", "2FL"})
      run(w, "layout_storey", {{"level", level}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}}}});
    const Row stair = workflowRow(w, 5, "階段");
    QVERIFY(stair.item);
    QCOMPARE(stair.button->text(), s8("階段を描く"));
    stair.button->click();
    QVERIFY2(std::abs(w.viewport().workOffset() - 550) < 1e-6, qPrintable(QString::number(w.viewport().workOffset())));
    QCOMPARE(w.statusText().count(s8("段々の塊")), 1);  // the settings stood twice in the line
    // its points typed as places (between two grid lines nothing catches a click)
    auto* stairTool = w.activeTool();
    QVERIFY(stairTool);
    for (const char* at : {"455,455", "455,2730", "1365,2730", "1365,455"}) stairTool->applyMeasurement(s8(at));
    stairTool->applyMeasurement(QString());
    int stairs = 0;
    for (const auto& o : w.modeler().document().objects())
      if (const auto made = doc::stairInWorld(w.modeler().document(), o)) {
        ++stairs;
        QCOMPARE(made->path.size(), std::size_t(4));
        QVERIFY2(std::hypot(made->path[1].X() - 455, made->path[1].Y() - 2730) < 1e-6 && std::abs(made->base - 550) < 1e-6,
                 qPrintable(QStringLiteral("%1 %2 %3").arg(made->path[1].X()).arg(made->path[1].Y()).arg(made->base)));
      }
    QCOMPARE(stairs, 1);
    const Row roof = workflowRow(w, 6, "屋根");
    QCOMPARE(roof.button->text(), s8("屋根を描く"));
    roof.button->click();
    // the walls the roof is drawn on are in sight
    QVERIFY(w.viewport().planFloor() && std::abs(*w.viewport().planFloor() - 3450) < 1e-6);
    QVERIFY2(std::abs(w.viewport().workOffset() - 6250) < 1e-6, qPrintable(QString::number(w.viewport().workOffset())));
    QCOMPARE(workflowRow(w, 8, "基礎").button->text(), s8("先に壁から架構を作る"));
    QCOMPARE(workflowRow(w, 7, "壁量の入力").button->text(), s8("木造の壁量を開く..."));
    const Row frame = workflowRow(w, 7, "架構（骨組み）");
    QVERIFY(frame.item);
    QCOMPARE(frame.button->text(), s8("壁から架構を作る"));
    frame.button->click();  // a blue preview, taken by its 「適用」
    QVERIFY(!w.viewport().planCut());  // seen in 3D, not under the roof of its plan
    auto* apply = w.findChild<QPushButton*>(s8("proposalApply"));
    QVERIFY(apply);
    apply->click();
    QVERIFY(!workflowRow(w, 7, "架構（骨組み）").item);
    QCOMPARE(workflowRow(w, 8, "基礎").button->text(), s8("べた基礎を作る..."));
  }

  // The settings given, the tool they are of is on.
  void settingsBeginTheirTool() {
    MainWindow w;
    QVERIFY(shown(w));
    for (const char* action : {"stairSettingsAction", "roofSettingsAction"}) {
      w.activateTool(MainWindow::ToolId::Select);
      QVERIFY(inDialog(w, action, [](QDialog* d) { d->accept(); }));
      QVERIFY2(w.statusText().contains(s8("順に")), qPrintable(w.statusText()));
    }
  }

  // A wall's attributes stay inside the panel beside the workflow (they had to be moved sideways to be read).
  void aWallsAttributesFitThePanel() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false},
                             {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}, {"openings", {{{"side", "south"}, {"kind", "window"}, {"width", 1690}}, {{"to", "洋室"}}}}},
                                        {{"name", "洋室"}, {"rect", {3640, 0, 7280, 3640}}}}}});
    w.showPermitWorkflow();
    auto* scroll = w.findChild<QScrollArea*>(s8("attributesScroll"));
    QVERIFY(scroll);
    std::vector<doc::ObjectId> walls;
    for (const auto& o : w.modeler().document().objects())
      if (o.attributes.count("wall_layers")) walls.push_back(o.id);
    QVERIFY(walls.size() >= 5);
    for (const auto& wall : walls) {
      w.setSelection({wall});
      QTest::qWait(50);
      QStringList wide;
      for (auto* x : scroll->widget()->findChildren<QWidget*>())
        if (x->isVisible() && x->minimumSizeHint().width() > 200)
          wide << QString::fromLatin1(x->metaObject()->className()) + QLatin1Char(' ') + x->objectName() + QLatin1Char(' ') + QString::number(x->minimumSizeHint().width());
      QVERIFY2(scroll->widget()->minimumSizeHint().width() <= 320, qPrintable(QString::number(scroll->widget()->minimumSizeHint().width()) + QLatin1Char('\n') + wide.join(QLatin1Char('\n'))));
    }
  }

  // A door clicked in the plan: its rows are in sight, not below the wall's.
  void aPickedOpeningIsInSight() {
    MainWindow w;
    QVERIFY(shown(w));
    w.resize(1200, 700);
    QTest::qWait(100);  // the view at its new size before the point is worked out
    levels(w);
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false},
                             {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}, {"openings", {{{"side", "south"}, {"kind", "window"}, {"width", 1690}}}}}}}});
    w.showPlanAt(550, s8("1FL"));
    w.activateTool(MainWindow::ToolId::Select);
    w.viewport().fitAll();
    w.viewport().syncNow();
    const QPoint at = w.viewport().toWidget(gp_Pnt(1820, 20, 550));
    QTest::mouseMove(&w.viewport(), at);
    QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QTest::qWait(400);
    auto* heading = w.findChild<QLabel*>(s8("openingFocus"));
    if (!heading) w.grab().save(s8("uxwalk1_opening.png"));
    QVERIFY2(heading, qPrintable(QStringLiteral("%1 selected, at %2,%3").arg(w.selection().size()).arg(at.x()).arg(at.y())));
    auto* scroll = w.findChild<QScrollArea*>(s8("attributesScroll"));
    QVERIFY2(!heading->visibleRegion().isEmpty(),
             qPrintable(QStringLiteral("heading at %1, panel at %2 of %3, %4 high").arg(heading->y()).arg(scroll->verticalScrollBar()->value())
                            .arg(scroll->verticalScrollBar()->maximum()).arg(scroll->viewport()->height())));
    QVERIFY2(scroll->horizontalScrollBar()->maximum() == 0, qPrintable(QString::number(scroll->horizontalScrollBar()->maximum())));
  }

  // A door on a wall on the grid, its fields within the panel (「平面で」「型として登録」 were cut at the right).
  void aDoorsFieldsAreWithinThePanel() {
    MainWindow w;
    QVERIFY(shown(w));
    w.resize(1400, 900);
    QTest::qWait(100);
    levels(w);
    run(w, "create_grid", {{"x_spacings", {3640}}, {"y_spacings", {3640}}});
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false},
                             {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}, {"openings", {{{"side", "south"}, {"kind", "door"}, {"width", 900}}}}}}}});
    w.showPlanAt(550, s8("1FL"));
    w.activateTool(MainWindow::ToolId::Select);
    w.viewport().fitAll();
    w.viewport().syncNow();
    QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, w.viewport().toWidget(gp_Pnt(1820, 20, 550)));
    QTest::qWait(400);
    QVERIFY(w.findChild<QLabel*>(s8("openingFocus")));
    auto* scroll = w.findChild<QScrollArea*>(s8("attributesScroll"));
    QStringList wide;
    for (const auto* c : scroll->widget()->findChildren<QWidget*>())
      if (c->isVisible() && c->minimumSizeHint().width() > scroll->viewport()->width() - 90)
        wide << QStringLiteral("%1 %2: %3").arg(QString::fromLatin1(c->metaObject()->className()), c->objectName()).arg(c->minimumSizeHint().width());
    QVERIFY2(scroll->horizontalScrollBar()->maximum() == 0,
             qPrintable(QStringLiteral("%1 of %2; %3").arg(scroll->horizontalScrollBar()->maximum()).arg(scroll->viewport()->width()).arg(wide.join(QStringLiteral(" / ")))));
  }

  // A row added to the materials: what is typed in its cells is seen (資料 was 30 px wide, the last column 1,000).
  void columnsHaveRoomToType() {
    MainWindow w;
    QVERIFY(shown(w));
    QVERIFY(inDialog(w, "structureInputsAction", [&](QDialog* d) {
      auto* t = d->findChild<QTableWidget*>(s8("structuralMaterialsTable"));
      d->findChild<QPushButton*>(s8("structuralMaterialsAdd"))->click();
      QApplication::processEvents();
      QApplication::processEvents();
      // Ten letters in the table's own font: 100 px was one font's number (70 px on the CI machine, which has no Japanese font).
      const int letters = 10 * t->fontMetrics().horizontalAdvance(QStringLiteral("字"));
      for (int c = 1; c < t->columnCount(); ++c) QVERIFY2(t->columnWidth(c) >= letters, qPrintable(QStringLiteral("%1: %2").arg(c).arg(t->columnWidth(c))));
    }));
  }

  // べた基礎 with a wall selected in a plan: the frame's sills are the start, not 「現在選択した土台」 (refused with an id), and the
  // proposal is looked at in 3D.
  void foundationStartsFromTheFrame() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}}}});
    w.findChild<QAction*>(s8("wallFrameAction"))->trigger();
    w.findChild<QPushButton*>(s8("proposalApply"))->click();
    for (const auto& o : w.modeler().document().objects())
      if (o.attributes.count("wall_type")) {
        w.setSelection({o.id});
        break;
      }
    QCOMPARE(w.selection().size(), std::size_t(1));
    w.showPlanAt(550, s8("1FL"));
    QVERIFY(w.viewport().planCut());
    const Row row = workflowRow(w, 8, "基礎");
    QVERIFY(row.item);
    bool seen = false;
    sbr::test::whenWindow(0, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d) return;
      seen = true;
      auto* frames = d->findChild<QComboBox*>(s8("foundationSourceFrame"));
      QVERIFY(!frames->currentData().toString().isEmpty());
      frames->setCurrentIndex(0);  // 現在選択した土台: none is, and the window says so and stays
      d->findChild<QPushButton*>(s8("foundationPreview"))->click();
      QVERIFY(d->isVisible());
      QVERIFY(d->findChild<QTextBrowser*>(s8("foundationReport"))->toPlainText().contains(s8("土台が選ばれていません")));
      frames->setCurrentIndex(1);
      d->findChild<QPushButton*>(s8("foundationPreview"))->click();
    });
    row.button->click();
    QVERIFY(seen);
    QVERIFY(w.findChild<QPushButton*>(s8("proposalApply"))->isVisible());
    QVERIFY(!w.viewport().planCut());
  }

  // A window's 性能: the others with nothing given take it too, in one step; what was given stays.
  void performanceGoesToTheOtherWindows() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    json openings = json::array();
    for (const char* side : {"south", "west", "north", "east"}) openings.push_back({{"side", side}, {"kind", "window"}, {"width", 1690}});
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}, {"openings", openings}}}}});
    const auto rated = [&] {
      std::vector<double> u;
      for (const auto& r : doc::openingSchedule(w.modeler().document()).rows) u.push_back(r.uValue);
      return u;
    };
    QCOMPARE(rated().size(), std::size_t(4));
    const auto rows = doc::openingSchedule(w.modeler().document()).rows;
    QVERIFY(w.modeler().setOpeningPerformance(rows[3].host, {rows[3].index}, 1.5, "", "カタログ", -1, -1, "").ok());
    const auto before = w.modeler().history().undoCount();
    w.setSelection({rows[0].host});
    auto* button = w.findChild<QPushButton*>(s8("openingPerformance1"));
    QVERIFY(button);
    bool seen = false;
    sbr::test::whenWindow(200, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d) return;
      seen = true;
      auto* others = d->findChild<QCheckBox*>(s8("openingPerformanceOthers"));
      QVERIFY2(others->isVisible() && !others->isChecked() && others->text().contains(s8("2 か所")), qPrintable(others->text()));
      d->findChild<QDoubleSpinBox*>(s8("openingUValue"))->setValue(2.33);
      d->findChild<QComboBox*>(s8("openingFrame"))->setCurrentIndex(1);
      others->setChecked(true);
      auto* ok = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      QVERIFY(!ok->isEnabled());  // not refused after it has closed: the 資料 first
      d->findChild<QLineEdit*>(s8("openingPerformanceSource"))->setText(s8("カタログ"));
      QVERIFY(ok->isEnabled());
      ok->click();
    });
    button->click();
    QTRY_VERIFY(seen);
    QTRY_COMPARE(w.modeler().history().undoCount(), before + 1);
    int given = 0, kept = 0;
    for (const double u : rated()) given += std::abs(u - 2.33) < 1e-9, kept += std::abs(u - 1.5) < 1e-9;
    QCOMPARE(given, 3);
    QCOMPARE(kept, 1);
    QVERIFY(w.modeler().history().undo());
    given = 0;
    for (const double u : rated()) given += u >= 0;
    QCOMPARE(given, 1);
  }

  // Lane codereview5: 枠の種類 with 「ほかの窓にも同じ値」: a frame given before stays; the window's own put back to 「未入力」 goes.
  void theOtherWindowsKeepTheirFrames_data() {
    QTest::addColumn<int>("chosen");  // its place in the list (0: 未入力)
    QTest::newRow("another frame") << 1;
    QTest::newRow("not given") << 0;
  }
  void theOtherWindowsKeepTheirFrames() {
    QFETCH(int, chosen);
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    json openings = json::array();
    for (const char* side : {"south", "west", "north", "east"}) openings.push_back({{"side", side}, {"kind", "window"}, {"width", 1690}});
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}, {"openings", openings}}}}});
    const auto rows = doc::openingSchedule(w.modeler().document()).rows;
    QCOMPARE(rows.size(), std::size_t(4));
    const auto& choices = doc::envelopeFrameChoices();
    QVERIFY(choices.size() >= 3);
    const auto frameOf = [&](std::size_t i) { return QString::fromStdString(doc::envelopeFrameOf(w.modeler().document(), rows[i].host, rows[i].openingId)); };
    const auto give = [&](std::size_t i, std::size_t choice) {
      doc::EnvelopeEdit edit;
      edit.id = rows[i].host;
      edit.index = rows[i].index;
      edit.frame = std::string(choices[choice].code);
      return doc::setEnvelopeInputs(w.modeler(), {edit}).ok();
    };
    QVERIFY(give(0, 1) && give(1, 2));
    const QString kept = frameOf(1);
    QVERIFY(!kept.isEmpty() && kept != QString::fromLatin1(choices[0].code));
    bool seen = false;
    sbr::test::whenWindow(200, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d) return;
      d->findChild<QDoubleSpinBox*>(s8("openingUValue"))->setValue(2.33);
      d->findChild<QLineEdit*>(s8("openingPerformanceSource"))->setText(s8("カタログ"));
      d->findChild<QComboBox*>(s8("openingFrame"))->setCurrentIndex(chosen);
      d->findChild<QCheckBox*>(s8("openingPerformanceOthers"))->setChecked(true);
      seen = true;
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
      if (d->isVisible()) d->reject();
    });
    w.showOpeningPerformanceDialog(rows[0].host, static_cast<int>(rows[0].index));
    QVERIFY(seen);
    const QString given = chosen > 0 ? QString::fromLatin1(choices[static_cast<std::size_t>(chosen) - 1].code) : QString();
    QCOMPARE(frameOf(0), given);
    QCOMPARE(frameOf(1), kept);
    QCOMPARE(frameOf(2), given);
    for (const auto& r : doc::openingSchedule(w.modeler().document()).rows) QVERIFY(std::abs(r.uValue - 2.33) < 1e-9);
  }

  // Several rooms selected (stage 3's 機械換気の方式 does it): the way of ventilation goes to all of them, in one step.
  void roomsTakeTheirVentilationTogether() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}, {{"name", "寝室"}, {"rect", {3640, 0, 7280, 3640}}}}}});
    std::vector<doc::ObjectId> rooms;
    for (const auto& o : w.modeler().document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "room") rooms.push_back(o.id);
    QCOMPARE(rooms.size(), std::size_t(2));
    w.setSelection(rooms);
    const auto before = w.modeler().history().undoCount();
    for (const auto& [name, value] : {std::pair{"rooms_vent_method", "type3"}, std::pair{"rooms_vent_pressure", "f3star"}}) {
      auto* box = w.findChild<QComboBox*>(s8(name));
      QVERIFY(box);
      const int at = box->findData(s8(value));
      QVERIFY(at > 0);
      box->setCurrentIndex(at);
      emit box->activated(at);
      QTest::qWait(50);
    }
    QCOMPARE(w.modeler().history().undoCount(), before + 2);
    for (const auto& id : rooms) {
      const auto given = json::parse(w.modeler().document().find(id)->attributes.at("room_daylight"));
      QCOMPARE(QString::fromStdString(given.at("vent_method").get<std::string>()), s8("type3"));
      QCOMPARE(QString::fromStdString(given.at("vent_pressure").get<std::string>()), s8("f3star"));
    }
  }

  // Lane base522: stage 4's 機械換気 says where the fan's airflow goes, its button brings the fields up, and one fan for the whole
  // house is one name and one airflow (which each room is then compared with by the sum).
  void oneFanForAllTheRoomsFromItsRow() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}, {{"name", "寝室"}, {"rect", {3640, 0, 7280, 3640}}}}}});
    std::vector<doc::ObjectId> rooms;
    for (const auto& o : w.modeler().document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "room") rooms.push_back(o.id);
    for (const auto& id : rooms) {
      run(w, "set_room_daylight", {{"id", id}, {"kind", "dwelling"}});
      run(w, "set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
    }
    w.setSelection({});
    const auto row = workflowRow(w, 4, "機械換気");
    QVERIFY(row.item);
    QVERIFY2(row.button && row.button->isEnabled(), qPrintable(row.item->text(1) + row.button->text() + row.details->text()));
    QVERIFY2(row.button->text().contains(s8("換気扇の風量を入れる（2 室）")), qPrintable(row.button->text()));
    QTest::qWait(300);  // (opened just now, the stages come in front once more)
    row.button->click();
    QCOMPARE(w.selection().size(), std::size_t(2));
    QTest::qWait(1200);  // (the rows are made, and where they stand)
    QVERIFY(w.findChild<QLineEdit*>(s8("rooms_fan_unit")));
    QVERIFY2(w.focusWidget() == w.findChild<QLineEdit*>(s8("rooms_fan_unit")), qPrintable(w.focusWidget() ? QString::fromLatin1(w.focusWidget()->metaObject()->className()) + w.focusWidget()->objectName() : QStringLiteral("none")));
    auto* unit = w.findChild<QLineEdit*>(s8("rooms_fan_unit"));
    QVERIFY(!unit->visibleRegion().isEmpty());
    QVERIFY(!w.findChild<QDoubleSpinBox*>(s8("rooms_fan_m3h"))->isEnabled());  // (with no name each room would have such a fan of its own)
    const auto before = w.modeler().history().undoCount();
    unit->setText(s8("24 時間換気 1"));
    emit unit->editingFinished();
    QTRY_VERIFY(w.findChild<QDoubleSpinBox*>(s8("rooms_fan_m3h"))->isEnabled());
    auto* fan = w.findChild<QDoubleSpinBox*>(s8("rooms_fan_m3h"));
    fan->setValue(100);
    emit fan->editingFinished();
    QTest::qWait(50);
    QCOMPARE(w.modeler().history().undoCount(), before + 2);
    for (const auto& id : rooms) {
      const auto given = json::parse(w.modeler().document().find(id)->attributes.at("room_daylight"));
      QCOMPARE(QString::fromStdString(given.at("fan_unit").get<std::string>()), s8("24 時間換気 1"));
      QCOMPARE(given.at("fan_m3h").get<double>(), 100.0);
    }
    const auto inputs = doc::roomOpeningInputs(w.modeler().document());
    for (const auto& r : inputs.rooms) QCOMPARE(QString::fromStdString(doc::roomDaylightCheck(r).mechanicalState), s8("参考値内"));
  }

  // 接地外周 with a wall selected: the ground's plan and the rectangle tool, not a refusal alone; drawn and selected, its window.
  void groundOutlineIsDrawnFromItsRow() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "create_polygon", {{"points", {{-2000, -2000, 0}, {8000, -2000, 0}, {8000, 8000, 0}, {-2000, 8000, 0}}}});
    const auto site = w.modeler().document().objects().back().id;
    QVERIFY(w.modeler().setSiteBoundary(doc::SiteBoundary{site, "練習"}).ok());
    // Lane blankwalk1: with no wall yet it is drawn (with the walls of a storey they give it: tests/test_blankwalk1_gui.cpp).
    w.setSelection({});
    const Row row = workflowRow(w, 1, "接地外周・高さ");
    QVERIFY(row.item);
    row.button->click();
    QVERIFY(w.viewport().planCut());
    QCOMPARE(w.viewport().workOffset(), 0.0);
    QVERIFY2(w.statusText().contains(s8("地面に接する輪郭")), qPrintable(w.statusText()));
    // Drawn, the row's button finds it (it lies under the walls, where a click takes a wall).
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}}}});
    run(w, "create_polygon", {{"points", {{0, 0, 0}, {3640, 0, 0}, {3640, 3640, 0}, {0, 3640, 0}}}});
    const auto things = w.modeler().document().objects().size();
    for (const auto& o : w.modeler().document().objects())
      if (o.attributes.count("wall_type")) {
        w.setSelection({o.id});
        break;
      }
    const Row again = workflowRow(w, 1, "接地外周・高さ");
    bool seen = false;
    sbr::test::whenWindow(200, &w, [&] {
      if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        seen = d->findChild<QLineEdit*>(s8("siteGroundDatum")) != nullptr;
        d->reject();
      }
    });
    again.button->click();
    QTRY_VERIFY(seen);
    QCOMPARE(w.modeler().document().objects().size(), things);  // the one drawn, not another from the walls
  }

  // Lane houses5: a device put 800 m off by a slip of the figures: stage 3's row says so, and its button selects it and shows the place.
  void aStrayDeviceIsShownByItsRow() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}}}});
    const json placed = run(w, "place_device", {{"kind", "supply_vent"}, {"position", {803640, 1800, 2650}}, {"airflow", {-1, 0}}});
    QVERIFY(placed.at("room").is_null());
    QVERIFY(placed.contains("note"));
    w.setSelection({});
    const auto row = workflowRow(w, 3, "建物から離れた機器");
    QVERIFY(row.item);
    QVERIFY(row.button && row.button->isEnabled());
    QVERIFY2(row.button->text().contains(s8("その場所を見る")), qPrintable(row.button->text()));
    row.button->click();
    QCOMPARE(w.selection().size(), std::size_t(1));
    QCOMPARE(w.selection().front(), placed.at("id").get<std::string>());
  }

  // Lane codereview5: a line drawn to be the 接地外周 that does not close is refused, not another outline opened in its place; and of
  // two outlines with none selected, which one is asked.
  void groundOutlineIsNotAnotherOnesInItsPlace() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    const auto lot = site(w);
    QVERIFY(w.modeler().setSiteBoundary(doc::SiteBoundary{lot, "練習"}).ok());
    run(w, "create_polygon", {{"points", {{0, 0, 0}, {3640, 0, 0}, {3640, 3640, 0}, {0, 3640, 0}}}});
    const auto open = w.modeler().createPolyline({gp_Pnt(5000, 0, 0), gp_Pnt(7000, 0, 0), gp_Pnt(7000, 2000, 0)});
    QVERIFY(open);
    w.setSelection({*open});
    QVERIFY(!inDialog(w, "siteGroundAction", [](QDialog* d) { d->reject(); }));
    QVERIFY2(w.lastError().contains(s8("交差しない閉じた")), qPrintable(w.lastError()));
    run(w, "create_polygon", {{"points", {{5000, 3000, 0}, {7500, 3000, 0}, {7500, 6000, 0}, {5000, 6000, 0}}}});  // a parking space
    w.setSelection({});
    QVERIFY(!inDialog(w, "siteGroundAction", [](QDialog* d) { d->reject(); }));
    QVERIFY2(w.lastError().contains(s8("閉じた輪郭が 2 つ")), qPrintable(w.lastError()));
  }

  // 排水の窓の「選んだ線の角にますを置く」: with no line selected it says what to do (it was silent).
  void drainageTellsWhenNoLineIsSelected() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    w.setSelection({});
    QString told;
    sbr::test::whenWindow(200, &w, [&] {
      if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        if (auto* b = d->findChild<QPushButton*>(s8("siteDrainagePointsFromLines"))) b->click();
        if (auto* m = d->findChild<QLabel*>(s8("siteDrainageMessage"))) told = m->text();
        d->reject();
      }
    });
    w.findChild<QAction*>(s8("siteDrainageAction"))->trigger();
    QVERIFY2(told.contains(s8("線（L）")), qPrintable(told));
  }

  // The line of the drain, still selected, does not become a fence by opening the fence's row: it asks first.
  void fenceRowAsksWithALineSelected() {
    MainWindow w;
    QVERIFY(shown(w));
    QVERIFY(w.modeler().setSiteBoundary(doc::SiteBoundary{site(w), "練習"}).ok());
    run(w, "create_line", {{"points", {{0, 0, 0}, {0, -3000, 0}}}});
    w.setSelection({w.modeler().document().objects().back().id});
    const Row row = workflowRow(w, 1, "塀");
    QVERIFY(row.item);
    bool offered = false;
    sbr::test::whenWindow(200, &w, [&] {
      auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
      if (!box) {
        if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) d->reject();
        return;
      }
      offered = box->findChild<QPushButton*>(s8("siteFenceChoiceLines")) != nullptr;
      if (auto* none = box->findChild<QPushButton*>(s8("siteFenceChoiceNone"))) none->click();
    });
    row.button->click();
    QVERIFY(offered);
    const auto given = json::parse(w.modeler().document().settings().siteFences);
    QVERIFY(given.value("none", false));
    QVERIFY(given.value("fences", json::array()).empty());
  }

  // The district plan's window is as wide as its rows: nothing to scroll sideways.
  void districtPlanIsAsWideAsItsRows() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    QVERIFY(w.modeler().setSiteBoundary(doc::SiteBoundary{site(w), "練習"}).ok());
    const Row row = workflowRow(w, 1, "地区計画の区域");
    QVERIFY(row.item);
    QVERIFY2(row.button->isEnabled(), qPrintable(row.details->text()));
    int over = -1;
    sbr::test::whenWindow(400, &w, [&] {
      if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        if (auto* area = d->findChild<QScrollArea*>()) over = area->horizontalScrollBar()->maximum();
        d->reject();
      }
    });
    row.button->click();
    QCOMPARE(over, 0);
  }

  // The 用途地域 of the 計画概要 stands in the height conditions' window: not asked again from 「未入力」.
  void heightConditionsCarryTheOutlinesZone() {
    MainWindow w;
    QVERIFY(shown(w));
    run(w, "create_polygon", {{"points", {{-2000, -2000, 0}, {8000, -2000, 0}, {8000, 8000, 0}, {-2000, 8000, 0}}}});
    QVERIFY(w.modeler().setSiteBoundary(doc::SiteBoundary{w.modeler().document().objects().back().id, "練習"}).ok());
    run(w, "set_project_outline", {{"items", {{"use_district", "residential_1"}, {"source", "都市計画図"}}}});
    const QString given = QString::fromStdString(doc::projectOutline(w.modeler().document()).at("use_district"));
    QString zone, source;
    sbr::test::whenWindow(200, &w, [&] {
      if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        if (auto* z = d->findChild<QComboBox*>(s8("siteHeightZone"))) zone = z->currentData().toString();
        if (auto* s = d->findChild<QLineEdit*>(s8("siteHeightSource"))) source = s->text();
        d->reject();
      }
    });
    const Row row = workflowRow(w, 10, "高さ制限の条件");
    QVERIFY(row.item);
    row.button->click();
    QCOMPARE(zone, given);
    QCOMPARE(source, s8("都市計画図"));
  }

  // 建具の性能 of stage 9: the window's own dialog at once, with the others offered (it selected the walls, and no more).
  void openingPerformanceOpensFromItsRow() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false},
                             {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}},
                                         {"openings", {{{"side", "south"}, {"kind", "window"}, {"width", 1690}}, {{"side", "north"}, {"kind", "window"}, {"width", 1690}}}}}}}});
    const Row row = workflowRow(w, 9, "建具の性能");
    QVERIFY(row.item);
    bool others = false;
    sbr::test::whenWindow(200, &w, [&] {
      if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        others = d->findChild<QCheckBox*>(s8("openingPerformanceOthers")) != nullptr;
        d->reject();
      }
    });
    row.button->click();
    QVERIFY(others);
  }

  // こんろ等 placed with its words: the fuel and heat they say are its inputs, in the one undo step of placing it.
  void aCookersWordsAreItsInputs() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    w.showPlanAt(550, s8("1FL"));
    w.viewport().syncNow();
    const auto before = w.modeler().history().undoCount();
    w.chooseDevice("cooking_appliance", "IHクッキングヒーター（電気）5.8kW");
    QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, w.viewport().toWidget(gp_Pnt(1000, 1000, 550)));
    const auto devices = doc::Modeler::devicesIn(w.modeler().document());
    QCOMPARE(devices.size(), std::size_t(1));
    QCOMPARE(QString::fromStdString(devices.front().fuel), s8("electric"));
    QVERIFY(devices.front().heat);
    QCOMPARE(*devices.front().heat, 5.8);
    QCOMPARE(w.modeler().history().undoCount(), before + 1);
  }

  // Lane uxwalk2: a gas cooker with something electric on it is no electric one. Which gas is not said: left to be chosen; said, it
  // goes in with its heat.
  void aGasCookerIsNotReadAsElectric() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    w.showPlanAt(550, s8("1FL"));
    w.viewport().syncNow();
    const auto placed = [&](const char* words) {
      w.chooseDevice("cooking_appliance", words);
      QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, w.viewport().toWidget(gp_Pnt(1000, 1000, 550)));
      const auto devices = doc::Modeler::devicesIn(w.modeler().document());
      const std::string fuel = devices.size() == 1 ? devices.front().fuel : std::string("not placed");
      const double heat = devices.size() == 1 ? devices.front().heat.value_or(0.0) : -1.0;
      if (!devices.empty()) (void)w.modeler().undo();
      return std::pair{fuel, heat};
    };
    for (const char* words : {"ガスこんろ（電気点火）10kW", "ビルトインガスこんろ・電気オーブン"}) {
      const auto [fuel, heat] = placed(words);
      QVERIFY2(fuel.empty() && heat == 0.0, qPrintable(QStringLiteral("%1: %2").arg(s8(words), QString::fromStdString(fuel))));
    }
    const auto [fuel, heat] = placed("ガスこんろ 都市ガス 10.78kW");
    QCOMPARE(QString::fromStdString(fuel), s8("city_gas"));
    QCOMPARE(heat, 10.78);
  }

  // A basin put in a room: its shape is on the screen's plan (it was a cross and its product's long name), on its storey only.
  void aFixtureHasItsShapeInThePlan() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "洗面脱衣室"}, {"rect", {0, 0, 1820, 1820}}}}}});
    w.showPlanAt(550, s8("1FL"));
    w.viewport().syncNow();
    const auto before = w.viewport().openingSymbolEdgeCount();
    w.findChild<QAction*>(s8("fixtureProduct_piara-750"))->trigger();
    w.viewport().fitAll();
    w.viewport().syncNow();
    QTest::qWait(50);
    const QPoint at = w.viewport().toWidget(gp_Pnt(900, 1500, 550));
    QTest::mouseMove(&w.viewport(), at);
    QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QTest::qWait(50);
    doc::ObjectId basin;
    for (const auto& o : w.modeler().document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "fixture") basin = o.id;
    QVERIFY(!basin.empty());
    w.viewport().syncNow();
    QVERIFY2(w.viewport().openingSymbolEdgeCount() >= before + 20, qPrintable(QString::number(w.viewport().openingSymbolEdgeCount())));
    QVERIFY2(!w.viewport().annotationText(basin).contains(s8("ピアラ")), qPrintable(w.viewport().annotationText(basin)));
    // Anywhere in its shape is a click on it, not on what lies under it.
    const doc::Object* o = w.modeler().document().find(basin);
    const gp_Pnt back = std::get<doc::TextNote>(o->recipe.base).position;
    double fx = 0, fy = 0;
    QCOMPARE(std::sscanf(o->attributes.at("fixture_front").c_str(), "%lf %lf", &fx, &fy), 2);
    const gp_Pnt beside(back.X() + fx * 100 - fy * 200, back.Y() + fy * 100 + fx * 200, 550);
    const auto picked = w.viewport().fixtureAt(w.viewport().toWidget(beside));
    QVERIFY(picked);
    QCOMPARE(QString::fromStdString(*picked), QString::fromStdString(basin));
    w.activateTool(MainWindow::ToolId::Select);
    w.setSelection({});
    QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, w.viewport().toWidget(beside));
    QCOMPARE(w.selection().size(), std::size_t(1));
    QCOMPARE(QString::fromStdString(w.selection().front()), QString::fromStdString(basin));
    w.showPlanAt(3450, s8("2FL"));
    w.viewport().syncNow();
    QCOMPARE(w.viewport().openingSymbolEdgeCount(), std::size_t(0));
  }

  // 耐力壁を入れる with no 壁量 yet: told before any place is ticked, with the button to its window.
  void bearingWallsAskForTheWallQuantityFirst() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "layout_storey", {{"level", "1FL"}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}}}});
    w.findChild<QAction*>(s8("wallFrameAction"))->trigger();
    w.findChild<QPushButton*>(s8("proposalApply"))->click();
    std::vector<doc::ObjectId> walls;
    for (const auto& o : w.modeler().document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall") walls.push_back(o.id);
    QVERIFY(walls.size() >= 2);
    w.setSelection({walls[0], walls[1]});
    QTRY_VERIFY(w.findChild<QPushButton*>(s8("bearingWallsOpen")));
    w.findChild<QPushButton*>(s8("bearingWallsOpen"))->click();
    QTRY_VERIFY(w.findChild<QMessageBox*>(s8("bearingWallsFirstBox")));
    QVERIFY(!w.findChild<QDialog*>(s8("bearingWallDialog")));
    bool seen = false;
    sbr::test::whenWindow(400, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      seen = d && d->findChild<QDialogButtonBox*>(s8("wallQuantityButtons"));
      if (d) d->reject();
    });
    for (auto* b : w.findChild<QMessageBox*>(s8("bearingWallsFirstBox"))->findChildren<QPushButton*>())
      if (b->text().contains(s8("壁量を開く"))) b->click();
    QTRY_VERIFY(seen);
  }

  // A click in a room, on the joists drawn through its floor: the room, not the whole timber frame.
  void aClickInARoomIsTheRoom() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    for (const char* level : {"1FL", "2FL"})
      run(w, "layout_storey", {{"level", level}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}}}});
    w.findChild<QAction*>(s8("wallFrameAction"))->trigger();
    w.findChild<QPushButton*>(s8("proposalApply"))->click();
    w.showPlanAt(550, s8("1FL"));
    w.activateTool(MainWindow::ToolId::Select);
    w.viewport().fitAll();
    w.viewport().syncNow();
    QTest::qWait(50);
    for (const double x : {700.0, 910.0, 1213.0, 1500.0}) {
      w.setSelection({});
      QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, w.viewport().toWidget(gp_Pnt(x, 900, 550)));
      QCOMPARE(w.selection().size(), std::size_t(1));
      const doc::Object* o = w.modeler().document().find(w.selection().front());
      QVERIFY2(o->attributes.count("kind") && o->attributes.at("kind") == "room", qPrintable(QStringLiteral("%1: %2").arg(x).arg(QString::fromStdString(o->name))));
    }
  }

  // 壁量: the way to the walls first (the storey's outer walls selected), then to the tick that ends them.
  void wallQuantityRowsLeadOn() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "create_grid", {{"x_spacings", {910, 910, 910, 910}}, {"y_spacings", {910, 910, 910, 910}}});
    for (const char* level : {"1FL", "2FL"})
      run(w, "layout_storey", {{"level", level}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}}}});
    w.findChild<QAction*>(s8("wallFrameAction"))->trigger();
    w.findChild<QPushButton*>(s8("proposalApply"))->click();
    QVERIFY(inDialog(w, "wallQuantityAction", [](QDialog* d) { d->findChild<QDialogButtonBox*>(s8("wallQuantityButtons"))->button(QDialogButtonBox::Ok)->click(); }));
    const Row empty = workflowRow(w, 7, "1階 X 方向の壁量");
    QVERIFY(empty.item);
    // Lane blankwalk1: their window at once, with the four walls chosen (it chose them, and the button was looked for in the attributes).
    QVERIFY2(empty.button->text().contains(s8("外壁 4 枚")), qPrintable(empty.button->text()));
    bool places = false;
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &w, [&] {
      for (QWidget* top : QApplication::topLevelWidgets())
        if (auto* d = qobject_cast<QDialog*>(top); d && d->isVisible() && d->objectName() == s8("bearingWallDialog")) {
          auto* list = d->findChild<QAbstractItemView*>(s8("bearingWallDialogPlaces"));
          places = list && list->model()->rowCount() > 0;
          closer.stop();
          d->reject();
          return;
        }
    });
    closer.start(50);
    empty.button->click();
    QTRY_VERIFY(places);
    QCOMPARE(w.selection().size(), std::size_t(4));
    // With one in, the row no longer says there is none: the way on is the loads the needed length comes from, none told yet (lane
    // blankwalk6; the tick in the quantity's window alone gave no result), and then the tick.
    const json one = run(w, "add_bearing_wall", {{"from", "X1/Y1"}, {"to", "X2/Y1"}, {"kind", "brace_45x90"}, {"verified", true}, {"preview", true}});
    QVERIFY2(one.value("status", std::string()) == "ok", one.dump().c_str());
    run(w, "add_bearing_wall", {{"from", "X1/Y1"}, {"to", "X2/Y1"}, {"kind", "brace_45x90"}, {"verified", true}, {"preview", false}, {"expected_revision", one.at("revision")}});
    const Row in = workflowRow(w, 7, "1階 X 方向の壁量");
    QVERIFY(in.item);
    QVERIFY2(!in.details->text().contains(s8("耐力壁がまだありません")), qPrintable(in.details->text()));
    QVERIFY2(in.button->text().contains(s8("荷重を入れる")), qPrintable(in.button->text()));
    QVERIFY2(in.details->text().contains(s8("壁入力完了")), qPrintable(in.details->text()));
  }

  // The wall quantity's window: it fits a laptop's screen, has the model's height, and no key names in its words.
  void wallQuantityStartsFromTheModel() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    for (const char* level : {"1FL", "2FL"})
      run(w, "layout_storey", {{"level", level}, {"preview", false}, {"rooms", {{{"name", "居間"}, {"rect", {0, 0, 3640, 3640}}}}}});
    run(w, "create_roof", {{"kind", "gable"}, {"pitch", 4}, {"eave", 600}, {"height", 6250}, {"outline", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}}}});
    run(w, "generate_frame", {{"from_walls", true}, {"preview", true}});
    auto* open = w.findChild<QAction*>(s8("wallFrameAction"));
    open->trigger();
    w.findChild<QPushButton*>(s8("proposalApply"))->click();
    QVERIFY(inDialog(w, "wallQuantityAction", [&](QDialog* d) {
      const double height = d->findChild<QLineEdit*>(s8("wallHeight"))->text().toDouble();
      QVERIFY2(height > 6.5 && height < 8, qPrintable(QString::number(height)));
      QString words;
      for (auto* t : d->findChildren<QTextBrowser*>()) words += t->toPlainText();
      auto* results = d->findChild<QTableWidget*>(s8("wallQuantityResults"));
      for (int r = 0; r < results->rowCount(); ++r) words += results->item(r, 6)->text();
      QVERIFY2(!words.contains(s8("height_m")) && !words.contains(s8("co_designated")), qPrintable(words));
      d->resize(1100, 700);  // a 1440 px screen at 175 %
      QApplication::processEvents();
      auto* save = d->findChild<QDialogButtonBox*>(s8("wallQuantityButtons"))->button(QDialogButtonBox::Ok);
      QVERIFY(d->height() <= 700 && save->mapTo(d, QPoint(0, save->height())).y() <= d->height());
      QVERIFY2(d->minimumSizeHint().height() <= 700, qPrintable(QString::number(d->minimumSizeHint().height())));
    }));
  }

  // The row added is the one typed into.
  void addedLevelIsTheChosenRow() {
    MainWindow w;
    QVERIFY(shown(w));
    QVERIFY(inDialog(w, "editLevelsAction", [&](QDialog* d) {
      auto* t = d->findChild<QTableWidget*>(s8("levelsTable"));
      t->setCurrentCell(1, 0);
      d->findChild<QPushButton*>(s8("levelsAdd"))->click();
      QCOMPARE(t->currentRow(), 0);
    }));
  }

  // The site alone, drawn in the plan and saved: opened the next day it was seen from under a tilted sky.
  void aFlatSiteOpensAsItWasSeen() {
    QTemporaryDir dir;
    const QString path = dir.filePath(s8("site.sbr"));
    {
      MainWindow w;
      QVERIFY(shown(w));
      site(w);
      w.viewport().lockView(app::Viewport::StandardView::Top);
      w.viewport().fitAll();
      doc::CameraState seen;
      w.viewport().storeCamera(seen);
      QVERIFY(seen.eye[2] > seen.target[2] + 1.0);
      w.modeler().document().settings().camera = seen;
      QVERIFY(w.modeler().save(path.toStdString()));
    }
    const auto fromAbove = [&](MainWindow& w) {
      doc::CameraState now;
      w.viewport().storeCamera(now);
      return now.eye[2] > now.target[2] + 1.0 && std::abs(now.eye[0] - now.target[0]) < 1.0 && std::abs(now.eye[1] - now.target[1]) < 1.0;
    };
    MainWindow w;
    QVERIFY(shown(w));
    w.activateTool(MainWindow::ToolId::Rectangle);
    QVERIFY(w.openFile(path));
    QVERIFY(fromAbove(w));
    QVERIFY(w.statusText().contains(s8("ダブルクリック")));  // the selection tool: a click draws nothing
    // A file already saved with the eye on the point looked at.
    doc::CameraState old = w.modeler().document().settings().camera;
    old.eye = old.target;
    old.up = {0, 1, 0};
    w.viewport().restoreCamera(old);
    QVERIFY(fromAbove(w));
  }

  // The driver chooses a row of the workflow as it does a list's item.
  void driverChoosesATreeRow() {
    MainWindow w;
    QVERIFY(shown(w));
    w.showPermitWorkflow();
    auto* checks = w.findChild<QTreeWidget*>(s8("permitWorkflowChecks"));
    app::ui::set(checks, "真北", -1, -1);
    QCOMPARE(checks->currentItem()->text(0), s8("真北"));
    const json listed = app::ui::list(&w, "permitWorkflowChecks", false, 10);
    QCOMPARE(listed.at("widgets")[0].at("rows")[1][1].get<std::string>(), std::string("未入力"));
  }

  // --- Lane trialwalk2 (docs/lanes/trialwalk2.md)

  // A wall of 2FL stayed chosen in the plan of 1FL, out of sight, and Delete took it away.
  void whatThePlanDoesNotShowIsNotChosen() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    const std::string low = run(w, "create_wall", {{"points", {{0, 0}, {3640, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 550}}).at("ids")[0];
    const std::string high = run(w, "create_wall", {{"points", {{0, 0}, {3640, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 3450}}).at("ids")[0];
    w.setSelection({low, high});
    w.showPlanAt(550, s8("1FL"));
    QCOMPARE(w.selection().size(), std::size_t(1));
    QCOMPARE(w.selection().front(), low);
    w.showPlanAt(3450, s8("2FL"));
    QVERIFY(w.selection().empty());
  }

  // A section pushed past the far end of the building cut all of it away without a word.
  void aSectionPastTheHouseIsToldAndNotMade() {
    MainWindow w;
    QVERIFY(shown(w));
    run(w, "create_box", {{"origin", {0, 0, 0}}, {"width", 2000}, {"depth", 2000}, {"height", 2000}});
    QCOMPARE(w.modeler().document().objects().size(), std::size_t(1));
    w.viewport().setStandardView(app::Viewport::StandardView::Top);
    w.viewport().fitAll();
    QTest::qWait(50);
    w.activateTool(MainWindow::ToolId::Section);
    const auto p = w.viewport().project(gp_Pnt(700, 700, 2000));
    const QPoint at(static_cast<int>(p.x), static_cast<int>(p.y));
    QTest::mouseMove(&w.viewport(), at);
    QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, at);
    const auto depth = [&w](const char* mm) {
      w.measurementBox()->setText(QString::fromLatin1(mm));
      QTest::keyClick(w.measurementBox(), Qt::Key_Return);
    };
    depth("2500");
    QVERIFY(w.modeler().document().settings().sections.empty());
    QVERIFY2(w.lastError().contains(s8("全部切れて")) && w.lastError().contains(s8("2000")), qPrintable(w.lastError()));
    depth("800");  // the same face, a depth within the building
    QCOMPARE(w.modeler().document().settings().sections.size(), std::size_t(1));
  }

  // A name typed in the table: its use comes with it, and the next row waits.
  void aRoomTypedBringsItsUseAndTheNextRow() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    w.findChild<QAction*>(s8("layoutStoreyAction"))->trigger();
    auto* d = w.findChild<QDialog*>(s8("layoutStoreyDialog"));
    QVERIFY(d);
    auto* rooms = d->findChild<QTableWidget*>(s8("layoutStoreyRooms"));
    QCOMPARE(rooms->rowCount(), 1);
    const auto type = [&](int row, int column, const char* text) {
      rooms->setCurrentCell(row, column);
      rooms->editItem(rooms->item(row, column));
      QLineEdit* editor = nullptr;  // (one closed just before may still wait to be deleted)
      for (auto* e : rooms->viewport()->findChildren<QLineEdit*>())
        if (e->isVisible()) editor = e;
      QVERIFY(editor);
      QTest::keyClicks(editor, QString::fromLatin1(text));
      QTest::keyClick(editor, Qt::Key_Return);
      QTest::qWait(50);
    };
    type(0, 0, "LDK");
    QTRY_COMPARE(rooms->item(0, 0)->text(), s8("LDK"));
    QTRY_COMPARE(rooms->item(0, 1)->text(), s8("居間・食事室・台所"));  // written just after the cell is
    QTRY_COMPARE(rooms->rowCount(), 2);
    d->findChild<QPushButton*>(s8("layoutStoreyAddRow"))->click();  // the one waiting is the new one
    QCOMPARE(rooms->rowCount(), 2);
    type(1, 0, "Studio");  // no use said by the name: left to the person
    QTRY_COMPARE(rooms->rowCount(), 3);
    QVERIFY(rooms->item(1, 1)->text().isEmpty());
  }

  // The rooms of a storey copied from another table: the guide's own words, and a spreadsheet's.
  void roomsArePastedAsATable() {
    // Another program may hold the clipboard for a moment (Windows): put there again until it is.
    const auto put = [](const QString& text) {
      const auto plain = [](QString t) { return t.remove(QLatin1Char('\r')); };
      for (int i = 0; i < 30; ++i) {
        QApplication::clipboard()->setText(text);
        if (plain(QApplication::clipboard()->text()) == plain(text)) return true;
        QTest::qWait(100);
      }
      return false;
    };
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    w.findChild<QAction*>(s8("layoutStoreyAction"))->trigger();
    auto* d = w.findChild<QDialog*>(s8("layoutStoreyDialog"));
    QVERIFY(d);
    auto* rooms = d->findChild<QTableWidget*>(s8("layoutStoreyRooms"));
    // Windows brings a new window forward a moment later; until then Ctrl+V is the main window's own 「貼り付け」.
    d->activateWindow();
    QTRY_VERIFY(QApplication::activeWindow() != &w);
    QVERIFY(put(s8("| 室名 | 用途 | 西 | 南 | 東 | 北 | 開口 |\n|---|---|---|---|---|---|---|\n| 居間 | 居間 | 0 | 0 | 3640 | 3640 | `南 窓 1650` |\n"
                                          "| 寝室 | 寝室 | 3640 | 0 | 7280 | 3640 | 居間へ 戸 |\n")));
    rooms->setCurrentCell(0, 0);
    QTest::keyClick(rooms, Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(rooms->rowCount(), 3);  // two rooms, and the row that waits
    QCOMPARE(rooms->item(0, 0)->text(), s8("居間"));
    QCOMPARE(rooms->item(0, 6)->text(), s8("南 窓 1650"));
    QCOMPARE(rooms->item(1, 4)->text(), s8("7280"));
    QCOMPARE(rooms->item(1, 6)->text(), s8("居間へ 戸"));
    QVERIFY(put(s8("納戸\t納戸\t7280\t0\t9100\t3640\r\n")));
    rooms->setCurrentCell(2, 0);
    QTest::keyClick(rooms, Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(rooms->item(2, 0)->text(), s8("納戸"));
    QCOMPARE(rooms->item(2, 5)->text(), s8("3640"));
    // In a cell being written in: the rows, not all of them in the one cell; a word that is no table goes into the cell.
    const auto editor = [rooms](int row) {
      rooms->setCurrentCell(row, 0);
      rooms->editItem(rooms->item(row, 0));
      return rooms->viewport()->findChild<QLineEdit*>();
    };
    const int before = rooms->rowCount();
    auto* line = editor(2);
    QVERIFY(line);
    line->setText(s8("書きかけ"));
    QTest::keyClick(line, Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(rooms->rowCount(), before);
    QCOMPARE(rooms->item(2, 0)->text(), s8("納戸"));
    QCOMPARE(rooms->item(2, 5)->text(), s8("3640"));
    QTRY_VERIFY(!rooms->viewport()->findChild<QLineEdit*>());
    QCOMPARE(rooms->item(2, 0)->text(), s8("納戸"));
    QVERIFY(put(s8("物置")));
    line = editor(2);
    QVERIFY(line);
    line->selectAll();
    QTest::keyClick(line, Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(line->text(), s8("物置"));
    QTest::keyClick(line, Qt::Key_Escape);
    QTRY_VERIFY(!rooms->viewport()->findChild<QLineEdit*>());
    QCOMPARE(rooms->item(2, 0)->text(), s8("納戸"));
    // base499: one column of a spreadsheet, from the cell chosen down; an empty cell in it keeps the others in their rows.
    QVERIFY(put(s8("居間\r\n\r\n物入\r\n")));
    rooms->setCurrentCell(0, 0);
    QTest::keyClick(rooms, Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(rooms->item(2, 0)->text(), s8("物入"));
    QCOMPARE(rooms->item(1, 0)->text(), QString());
    QCOMPARE(rooms->item(2, 5)->text(), s8("3640"));
    QCOMPARE(rooms->rowCount(), before);
    rooms->item(1, 0)->setText(s8("寝室"));
    d->findChild<QPushButton*>(s8("layoutStoreyPreview"))->click();
    const QString message = d->findChild<QLabel*>(s8("layoutStoreyMessage"))->text();
    QVERIFY2(message.contains(s8("内壁 2 本")), qPrintable(message));
  }

  // A drag on the picture from crossing to crossing writes the four sides; the next drag goes to the next row.
  void aDragOnThePictureWritesTheFourSides() {
    MainWindow w;
    QVERIFY(shown(w));
    levels(w);
    run(w, "create_grid", {{"x_spacings", std::vector<double>(8, 910.0)}, {"y_spacings", std::vector<double>(8, 910.0)}});
    w.findChild<QAction*>(s8("layoutStoreyAction"))->trigger();
    auto* d = w.findChild<QDialog*>(s8("layoutStoreyDialog"));
    QVERIFY(d);
    auto* rooms = d->findChild<QTableWidget*>(s8("layoutStoreyRooms"));
    auto* picture = d->findChild<QWidget*>(s8("layoutStoreyPicture"));
    QVERIFY(picture);
    const auto at = [picture](int x, int y) {  // the crossing of the x-th and y-th line, from 0
      const double k = std::min(picture->width() - 60.0, picture->height() - 60.0) / 8.0;
      return QPointF(30 + x * k, picture->height() - 30 - y * k).toPoint();
    };
    const auto drag = [&](QPoint from, QPoint to) {
      picture->grab();  // drawn, so that it knows its scale
      QTest::mousePress(picture, Qt::LeftButton, Qt::NoModifier, from);
      QTest::mouseRelease(picture, Qt::LeftButton, Qt::NoModifier, to);
      QTest::qWait(50);
    };
    const auto sides = [rooms](int r) {
      QStringList out;
      for (int c = 2; c < 6; ++c) out << rooms->item(r, c)->text();
      return out.join(QLatin1Char(' '));
    };
    drag(at(4, 4), at(0, 0) + QPoint(3, -3));  // any way round, and near the crossing is enough
    QCOMPARE(sides(0), s8("X1 Y1 X5 Y5"));
    drag(at(4, 0), at(8, 4));
    QVERIFY(rooms->rowCount() >= 2);
    QCOMPARE(sides(1), s8("X5 Y1 X9 Y5"));
    drag(at(2, 2), at(2, 6));  // no width: nothing
    QCOMPARE(sides(1), s8("X5 Y1 X9 Y5"));
    QVERIFY(rooms->rowCount() < 3 || sides(2).trimmed().isEmpty());
  }

  // 耐力壁を入れる with nothing chosen lists every wall; Space ticks all the rows chosen; the last kind comes back.
  void bearingWallsWithNothingChosen() {
    MainWindow w;
    QVERIFY(shown(w));
    run(w, "create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 600}});
    const auto made = w.modeler().generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":1}})");
    QVERIFY2(made, made.error().c_str());
    run(w, "set_wall_calculation", {{"inputs", {{"height_m", 5.0}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "t"}, {"walls", json::array()},
        {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"wind_x_m2", 8}, {"wind_y_m2", 12}, {"plan", {{"x", {0, 5460}}, {"y", {0, 3640}}}}, {"walls_complete", true}, {"weight_kn", 40}}}}}}});
    w.setSelection({});
    int all = 0, ticked = 0, cleared = -1;
    QVERIFY(inDialog(w, "bearingWallAction", [&](QDialog* d) {
      QCOMPARE(d->objectName(), s8("bearingWallDialog"));
      auto* places = d->findChild<QListWidget*>(s8("bearingWallDialogPlaces"));
      auto* kind = d->findChild<QComboBox*>(s8("bearingWallDialogKind"));
      QVERIFY(places && kind);
      const auto count = [places] {
        int n = 0;
        for (int i = 0; i < places->count(); ++i) n += places->item(i)->checkState() == Qt::Checked;
        return n;
      };
      int first = -1;
      std::set<std::string> walls;
      for (int i = 0; i < places->count(); ++i) {
        if (!(places->item(i)->flags() & Qt::ItemIsUserCheckable)) continue;
        if (first < 0) first = i;
        ++all;
        walls.insert(json::parse(places->item(i)->data(Qt::UserRole).toString().toStdString()).at("wall").get<std::string>());
      }
      QCOMPARE(walls.size(), std::size_t(4));
      places->setCurrentRow(first);
      places->selectAll();
      QTest::keyClick(places, Qt::Key_Space);
      ticked = count();
      QTest::keyClick(places, Qt::Key_Space);
      cleared = count();
      places->item(first)->setCheckState(Qt::Checked);
      kind->setCurrentIndex(kind->findData(s8("brace_45x90")));
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    }));
    QVERIFY(all > 4);
    QCOMPARE(ticked, all);
    QCOMPARE(cleared, 0);
    QTRY_VERIFY2_WITH_TIMEOUT(construction::bearingWalls(w.modeler()).at("count").get<int>() == 1, qPrintable(w.statusText()), 20000);
    w.setSelection({});
    QVERIFY(inDialog(w, "bearingWallAction", [&](QDialog* d) {
      auto* kind = d->findChild<QComboBox*>(s8("bearingWallDialogKind"));
      QVERIFY(kind);
      QCOMPARE(kind->currentData().toString(), s8("brace_45x90"));
    }));
  }

  // The loads: a value written is one's own, and its source is written once.
  void aLoadsSourceIsWrittenOnce() {
    MainWindow w;
    QVERIFY(shown(w));
    QVERIFY(w.modeler().generateFrame(R"({"inputs":{"x_bays":8,"y_bays":6,"storeys":1}})"));
    QVERIFY(inDialog(w, "structureInputsAction", [&](QDialog* d) {
      auto* table = d->findChild<QTableWidget*>(s8("loadInputsTable"));
      QVERIFY(table && table->rowCount() >= 2);
      const auto choice = [table](int r) { return qobject_cast<QComboBox*>(table->cellWidget(r, 1))->currentData().toString(); };
      table->item(0, 2)->setText(s8("300"));
      QCOMPARE(choice(0), s8("custom"));
      table->item(0, 3)->setText(s8("製品の資料"));
      QVERIFY(table->item(1, 3)->text().isEmpty());  // a row without a value of its own takes nothing
      table->item(1, 2)->setText(s8("400"));
      QCOMPARE(choice(1), s8("custom"));
      QCOMPARE(table->item(1, 3)->text(), s8("製品の資料"));
      table->item(1, 3)->setText(s8("別の資料"));  // another paper: only that row's
      QCOMPARE(table->item(0, 3)->text(), s8("製品の資料"));
    }));
  }

  // A source typed in one window is offered in the next, and never filled in unasked.
  void aSourceTypedIsOfferedAgain() {
    MainWindow w;
    QVERIFY(shown(w));
    w.setSelection({site(w)});
    QVERIFY(inDialog(w, "setSiteBoundaryAction", [&](QDialog* d) {
      auto* source = d->findChild<QLineEdit*>(s8("sourcedValueSource"));
      QVERIFY(source);
      source->clear();
      QTest::keyClicks(source, s8("survey 2026"));
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    }));
    QVERIFY(inDialog(w, "siteNorthByPointsAction", [&](QDialog* d) {
      auto* source = d->findChild<QLineEdit*>(s8("sourcedValueSource"));
      QVERIFY(source);
      source->clear();
      QTest::mouseClick(source, Qt::LeftButton);
      QTest::qWait(100);
      QVERIFY(source->text().isEmpty());
      QVERIFY(source->completer());
      QCOMPARE(source->completer()->model()->index(0, 0).data().toString(), s8("survey 2026"));
      source->completer()->popup()->hide();
    }));
  }
};

QTEST_MAIN(GuiUxWalk1)
#include "test_uxwalk1_gui.moc"
