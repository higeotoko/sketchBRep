// Lane uxwalk1 (docs/lanes/uxwalk1.md): a small house made by the screen alone, and each place it stopped, as a person meets it.
#include <functional>
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "InputLinks.h"
#include "MainWindow.h"
#include "UiDriver.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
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
    if (!d) return;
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
  w.findChild<QListWidget*>(s8("permitWorkflowPhases"))->setCurrentRow(stage - 1);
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
    QVERIFY(checks->viewport()->rect().contains(checks->visualItemRect(last).center()));
  }

  void noWordsForAnAiOnTheScreen() {
    QCOMPARE(app::withoutAiWords(s8("値を入れます（AI は set_x）。次")), s8("値を入れます。次"));
    QCOMPARE(app::withoutAiWords(s8("未入力です（屋根のプロパティ、AI は set_roof_tiles）。")), s8("未入力です（屋根のプロパティ）。"));
    QCOMPARE(app::withoutAiWords(s8("ツール › 木造 › 風圧力（令87条）...で入れます")), s8("ツール › 木造 › 風圧力（令87条）...で入れます"));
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
        QVERIFY2(!said.contains(QRegularExpression(s8("AI は [a-z]"))), qPrintable(said));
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
    QAction* again = w.findChild<QAction*>(s8("layoutStoreyAction"));
    again->trigger();
    QDialog* second = nullptr;
    for (auto* x : w.findChildren<QDialog*>(s8("layoutStoreyDialog")))
      if (x->isVisible()) second = x;
    QVERIFY(second);
    QVERIFY(second->findChild<QComboBox*>(s8("layoutStoreyLevel"))->currentText().startsWith(s8("2FL")));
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
};

QTEST_MAIN(GuiUxWalk1)
#include "test_uxwalk1_gui.moc"
