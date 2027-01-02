// Lane uilayout1 (docs/lanes/uilayout1.md): where things are in the window. The right column (one, with tabs; two in a wide
// window), the attributes' order and folds, the marks of the steps, the checks' tab, the buttons at the foot of the windows,
// the panel over the sheet.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QTableWidget>
#include <QToolButton>
#include <nlohmann/json.hpp>
#include "CheckTable.h"
#include "DialogButtons.h"
#include "FoldSection.h"
#include "MainWindow.h"
#include "PanelDock.h"
#include "PermitWorkflowPanel.h"
#include "RightColumn.h"
#include "SheetLayoutDialog.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"
using namespace sbr;
using app::MainWindow;
using json = nlohmann::json;

namespace {
bool shown(MainWindow& window, int w, int h) {
  window.show();
  if (!QTest::qWaitForWindowExposed(&window)) return false;
  window.resize(w, h);
  QTest::qWait(120);
  return window.width() == w;
}
app::PanelDock* dock(MainWindow& window, const char* name) {
  return qobject_cast<app::PanelDock*>(window.findChild<QDockWidget*>(QString::fromLatin1(name)));
}
int viewWidth(MainWindow& window) { return window.centralWidget()->width(); }
doc::ObjectId southWall(doc::Modeler& m) {
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall" && m.document().worldBounds(o).CornerMax().Y() < 200) return o.id;
  return {};
}
bool house(MainWindow& window) {
  auto& m = window.modeler();
  return m.setLevels({{"", "1FL", 500}, {"", "軒高", 3200}}) &&
         m.createTypedWalls({gp_Pnt(0, 0, 500), gp_Pnt(6000, 0, 500), gp_Pnt(6000, 4000, 500), gp_Pnt(0, 4000, 500), gp_Pnt(0, 0, 500)}, 2700,
                            "exterior_siding", 105, false);
}
void trigger(MainWindow& window, const char* action) {
  if (auto* a = window.findChild<QAction*>(QString::fromLatin1(action))) a->trigger();
}
void pressOpening(MainWindow& w, const doc::ObjectId& wall) {
  const auto openings = w.modeler().openings(wall);
  if (!openings || openings->empty()) return;
  const gp_Pnt c = openings->front().center;
  double floor = 0;
  for (const auto& level : w.modeler().document().settings().levels)
    if (level.elevation <= c.Z()) floor = std::max(floor, level.elevation);
  w.showPlanAt(floor, QStringLiteral("1FL"));
  w.activateTool(MainWindow::ToolId::Select);
  w.viewport().fitAll();
  w.viewport().syncNow();
  for (const auto& [dx, dy] : {std::pair(0., 20.), std::pair(0., -20.), std::pair(20., 0.), std::pair(-20., 0.), std::pair(0., 0.), std::pair(0., 60.), std::pair(0., -60.)}) {
    const QPoint at = w.viewport().toWidget(gp_Pnt(c.X() + dx, c.Y() + dy, floor));
    QTest::mouseMove(&w.viewport(), at);
    QTest::mouseClick(&w.viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QTest::qWait(400);
    if (w.findChild<QLabel*>(QStringLiteral("openingFocus"))) return;
  }
}
// Its place from the top of the attributes; -1 when not in sight at all (folded, or none).
int topOf(QWidget* host, const QString& name) {
  auto* w = host->findChild<QWidget*>(name);
  return w && w->isVisibleTo(host) ? w->mapTo(host, QPoint()).y() : -1;
}
void shot(const QString& name) {
  const QString folder = qEnvironmentVariable("SBR_UILAYOUT_SHOTS");
  if (folder.isEmpty()) return;
  QTest::qWait(400);
  QGuiApplication::primaryScreen()->grabWindow(0).save(folder + QLatin1Char('/') + name + QStringLiteral(".png"));
}
}  // namespace

class GuiUiLayout1 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepUiLayoutTests"));  // Windows keeps no settings without one
  }
  void init() {
    QSettings s;
    s.remove(QStringLiteral("rightColumn"));
    s.remove(QStringLiteral("attributes"));
  }

  // Lane panelfix2 (codereview12): a panel hidden while the column was arranged comes back as a tab of it, not as a column
  // beside, whichever way it is shown.
  void aHiddenPanelComesBackAsATab() {
    MainWindow window;
    QVERIFY(shown(window, 1280, 700));
    auto* materials = dock(window, "materialsDock");
    auto* tags = dock(window, "tagsDock");
    QVERIFY(materials && tags);
    materials->hide();
    tags->hide();
    QTest::qWait(100);
    window.showPermitWorkflow();
    QTest::qWait(150);
    auto* steps = dock(window, "permitWorkflowDock");
    QVERIFY(steps);
    const int view = viewWidth(window);
    window.showMaterials();
    QTRY_VERIFY(window.tabifiedDockWidgets(materials).contains(steps));
    QVERIFY(materials->inFront());
    QTRY_VERIFY2(std::abs(viewWidth(window) - view) <= 12, qPrintable(QStringLiteral("%1 -> %2").arg(view).arg(viewWidth(window))));
    tags->toggleViewAction()->trigger();  // the window's own menu of panels
    QVERIFY(tags->isVisible());
    QTRY_VERIFY(window.tabifiedDockWidgets(tags).contains(steps));
    QVERIFY(window.tabifiedDockWidgets(tags).contains(materials));
    QTRY_VERIFY2(std::abs(viewWidth(window) - view) <= 12, qPrintable(QStringLiteral("%1 -> %2").arg(view).arg(viewWidth(window))));
    QTest::qWait(400);  // and it stays so
    QVERIFY2(std::abs(viewWidth(window) - view) <= 12, qPrintable(QStringLiteral("%1 -> %2").arg(view).arg(viewWidth(window))));
  }

  // 案 1: one column at first, its panels tabs of one another; what is closed goes to the 3D view.
  void oneColumnAndTheViewTakesTheRest() {
    MainWindow window;
    QVERIFY(shown(window, 1280, 700));
    // The tools at the left keep their columns.
    auto* tools = window.findChild<QDockWidget*>(QStringLiteral("toolsPalette"));
    QVERIFY(tools);
    window.resizeDocks({tools}, {tools->sizeHint().width()}, Qt::Horizontal);
    QTest::qWait(50);
    const int toolsWidth = tools->width();
    window.showPermitWorkflow();
    QTest::qWait(120);
    QCOMPARE(tools->width(), toolsWidth);
    auto* steps = dock(window, "permitWorkflowDock");
    auto* attributes = dock(window, "propertiesDock");
    QVERIFY(steps && attributes);
    auto* column = app::RightColumn::of(&window);
    QVERIFY(column && !column->two() && !column->twoOffered());
    QVERIFY(window.tabifiedDockWidgets(attributes).contains(steps));
    QVERIFY(steps->inFront() && !attributes->inFront());
    const int width = steps->width(), view = viewWidth(window);
    QVERIFY2(view > 700, qPrintable(QString::number(view)));
    QVERIFY(width >= 250);
    // Every panel of the column closed: the view has the width.
    QList<QDockWidget*> all = window.tabifiedDockWidgets(steps);
    all << steps;
    for (auto* d : all) d->hide();  // (the attributes have no ✕: Qt 6.12 does not close them)
    QTest::qWait(150);
    QVERIFY2(viewWidth(window) >= view + width - 10, qPrintable(QStringLiteral("%1 -> %2").arg(view).arg(viewWidth(window))));
    // Back again, the same width.
    window.showPermitWorkflow();
    QTest::qWait(150);
    QVERIFY(qAbs(viewWidth(window) - view) < 12);
  }

  // Two columns where there is room, remembered; the narrow window folds them into one and the wide one has them again.
  void twoColumnsInAWideWindow() {
    {
      MainWindow window;
      window.setMinimumSize(0, 0);
      QVERIFY(shown(window, 1580, 900));
      window.showPermitWorkflow();
      auto* column = app::RightColumn::of(&window);
      QVERIFY(column->twoOffered());
      auto* action = window.findChild<QAction*>(QStringLiteral("rightTwoColumnsAction"));
      QVERIFY(action && action->isEnabled() && !action->isChecked());
      action->trigger();
      QTest::qWait(150);
      auto* steps = dock(window, "permitWorkflowDock");
      auto* attributes = dock(window, "propertiesDock");
      QVERIFY(column->twoShown() && steps->inFront() && attributes->inFront());
      QVERIFY(!window.tabifiedDockWidgets(attributes).contains(steps));
      // One of the two closed: its width goes to the view, not to the other.
      const int view = viewWidth(window), stepsWidth = steps->width(), other = attributes->width();
      steps->close();
      QTest::qWait(150);
      QVERIFY2(qAbs(attributes->width() - other) < 12, qPrintable(QStringLiteral("%1 -> %2").arg(other).arg(attributes->width())));
      QVERIFY(viewWidth(window) >= view + stepsWidth - 12);
      window.showPermitWorkflow();
      QTest::qWait(100);
      window.resize(1280, 700);
      QTest::qWait(500);
      QVERIFY(column->two() && !column->twoShown());
      QVERIFY(window.tabifiedDockWidgets(attributes).contains(steps));
      window.resize(1580, 900);
      QTest::qWait(500);
      QVERIFY(column->twoShown() && !window.tabifiedDockWidgets(attributes).contains(steps));
    }
    MainWindow again;
    QVERIFY(shown(again, 1580, 900));
    QVERIFY(app::RightColumn::of(&again)->two());
  }

  // A selection leaves the list worked through where it is and says what is picked; from the other tabs the attributes come.
  void pickingDoesNotTakeTheListAway() {
    MainWindow window;
    QVERIFY(shown(window, 1280, 700));
    QVERIFY(house(window));
    window.showPermitWorkflow();
    QTest::qWait(100);
    auto* steps = dock(window, "permitWorkflowDock");
    auto* attributes = dock(window, "propertiesDock");
    window.setSelection({southWall(window.modeler())});
    QTest::qWait(80);
    QVERIFY(steps->inFront());
    auto* words = steps->findChild<QLabel*>(QStringLiteral("pickedWords"));
    QVERIFY(words && words->isVisible() && !words->text().isEmpty());
    auto* see = steps->findChild<QAbstractButton*>(QStringLiteral("pickedAttributes"));
    QVERIFY(see && see->isVisible());
    QTest::mouseClick(see, Qt::LeftButton);
    QTest::qWait(80);
    QVERIFY(attributes->inFront());
    for (const char* name : {"tagsDock", "materialsDock"}) {
      auto* other = dock(window, name);
      if (!other) continue;
      other->show();
      other->raise();
      window.setSelection({});
      window.setSelection({southWall(window.modeler())});
      QTest::qWait(80);
      QVERIFY2(attributes->inFront(), name);
    }
  }

  // 案 2: a window pressed, its width and height first; the wall's own things folded with their value, opened once is kept.
  void whatIsPickedIsFirst() {
    MainWindow window;
    QVERIFY(shown(window, 1280, 700));
    QVERIFY(house(window));
    auto& m = window.modeler();
    const auto placed = m.placeOpenings(southWall(m), gp_Dir(0, -1, 0), 1, 1690, 1100, 900);
    QVERIFY(placed);
    window.setSelection({*placed});
    QTest::qWait(100);
    auto* attributes = dock(window, "propertiesDock");
    attributes->raise();
    QTest::qWait(60);
    auto* fold = attributes->findChild<app::FoldSection*>(QStringLiteral("fold_bearing"));
    QVERIFY(fold && !fold->isOpen() && !fold->value().isEmpty());
    auto* head = attributes->findChild<QToolButton*>(QStringLiteral("foldHead_bearing"));
    QVERIFY(head);
    head->click();
    QVERIFY(fold->isOpen());
    window.setSelection({});
    window.setSelection({*placed});
    QTest::qWait(60);
    fold = attributes->findChild<app::FoldSection*>(QStringLiteral("fold_bearing"));
    QVERIFY(fold && fold->isOpen());
    fold->setOpen(false);
    // The window in the wall, pressed in the plan.
    pressOpening(window, *placed);
    QTest::qWait(100);
    auto* scroll = attributes->findChild<QScrollArea*>(QStringLiteral("attributesScroll"));
    QVERIFY(scroll);
    shot(QStringLiteral("opening_test"));
    const int width = topOf(scroll->viewport(), QStringLiteral("openingWidth1")), height = topOf(scroll->viewport(), QStringLiteral("openingHeight1"));
    QVERIFY2(width >= 0 && width < 160, qPrintable(QString::number(width)));
    QVERIFY2(height >= width && height < 220, qPrintable(QString::number(height)));
  }

  // 案 5: one order at the foot of every window; the roles and the names are kept.
  void buttonsInOneOrder() {
    app::installDialogButtons();
    const auto words = [](QDialogButtonBox* box) {
      QStringList out;
      for (int i = 0; i < box->layout()->count(); ++i) {
        if (auto* b = qobject_cast<QAbstractButton*>(box->layout()->itemAt(i)->widget())) out << b->text();
        else if (box->layout()->itemAt(i)->spacerItem()) out << QStringLiteral("|");
      }
      return out.join(QLatin1Char(' '));
    };
    for (const int system : {int(QDialogButtonBox::WinLayout), int(QDialogButtonBox::GnomeLayout), int(QDialogButtonBox::MacLayout)}) {
      QDialog dialog;
      dialog.setStyleSheet(QStringLiteral("QDialogButtonBox { button-layout: %1 }").arg(system));
      auto* layout = new QVBoxLayout(&dialog);
      auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel);
      box->button(QDialogButtonBox::Ok)->setText(QStringLiteral("保存して閉じる"));
      box->button(QDialogButtonBox::Apply)->setText(QStringLiteral("保存"));
      box->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("キャンセル"));
      box->addButton(QStringLiteral("既定に戻す"), QDialogButtonBox::ResetRole);
      layout->addWidget(box);
      auto* only = new QDialogButtonBox(QDialogButtonBox::Close);
      only->button(QDialogButtonBox::Close)->setText(QStringLiteral("閉じる"));
      only->addButton(QStringLiteral("調べる"), QDialogButtonBox::ActionRole);
      only->addButton(QStringLiteral("表"), QDialogButtonBox::ActionRole);
      layout->addWidget(only);
      dialog.show();
      QVERIFY(QTest::qWaitForWindowExposed(&dialog));
      QTest::qWait(30);
      QCOMPARE(words(box), QStringLiteral("既定に戻す | 保存して閉じる 保存 キャンセル"));
      QCOMPARE(words(only), QStringLiteral("表 | 調べる 閉じる"));
      QCOMPARE(box->standardButton(box->button(QDialogButtonBox::Ok)), QDialogButtonBox::Ok);
    }
  }

  // 案 4: one tab for the three checks; the same reason one row; floating still.
  void checksShareATab() {
    MainWindow window;
    QVERIFY(shown(window, 1280, 700));
    QVERIFY(house(window));
    trigger(window, "frameCheckAction");
    QTest::qWait(200);
    auto* frame = dock(window, "frameCheckPanel");
    QVERIFY(frame && frame->inFront() && !frame->isFloating());
    QCOMPARE(frame->windowTitle(), QStringLiteral("点検"));
    QVERIFY(window.rect().contains(frame->geometry()));
    QVERIFY(viewWidth(window) > 700);
    auto* toMargin = frame->findChild<QAbstractButton*>(QStringLiteral("checkSwitch_overlayPanel"));
    if (!toMargin) {
      QStringList names;
      for (auto* b : frame->findChildren<QAbstractButton*>()) names << b->objectName();
      QFAIL(qPrintable(names.join(QLatin1Char(' '))));
    }
    toMargin->click();
    QTest::qWait(200);
    QVERIFY(!frame->inFront());
  }

  // The same reason: one row with the number; opened, all of them; nothing taken out of the table.
  void theSameReasonIsOneRow() {
    app::CheckTable table;
    table.setColumnCount(2);
    table.setRowCount(5);
    for (int r = 0; r < 5; ++r)
      for (int c = 0; c < 2; ++c) table.setItem(r, c, new QTableWidgetItem(QStringLiteral("%1-%2").arg(r).arg(c)));
    table.setReasons({QStringLiteral("a"), QStringLiteral("a"), QStringLiteral("a"), QStringLiteral("b"), QString()});
    table.resize(400, 300);
    table.show();
    QCOMPARE(table.shownRows(), 3);
    QCOMPARE(table.rowCount(), 5);
    QCOMPARE(table.rowsFor(0).size(), std::size_t(3));
    QCOMPARE(table.rowsFor(3).size(), std::size_t(1));
    QVERIFY(table.verticalHeaderItem(0)->text().contains(QLatin1Char('3')));
    emit table.verticalHeader()->sectionClicked(0);
    QCOMPARE(table.shownRows(), 5);
    QCOMPARE(table.rowsFor(0).size(), std::size_t(1));
  }

  // 案 6: no panel until a word is taken (or there are overlaps); the paper does not move when it comes.
  void thePaperStaysWhenThePanelComes() {
    MainWindow window;
    QVERIFY(shown(window, 1280, 700));
    QVERIFY(house(window));
    app::SheetLayoutDialog dialog(window.modeler(), doc::DrawingSetSpec{}, &window);
    dialog.resize(1200, 680);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.refreshNow();
    QVERIFY(dialog.pages() > 0);
    auto* panel = dialog.findChild<QScrollArea*>(QStringLiteral("sheetLayoutSide"));
    auto* badge = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutBarIssues"));
    QVERIFY(panel && badge);
    for (int i = 0; i < dialog.pages() && dialog.issuesOnSheet() > 0; ++i) dialog.showPage(i);
    if (dialog.issuesOnSheet() > 0) QSKIP("every paper has overlaps");
    QVERIFY(!panel->isVisible());
    shot(QStringLiteral("sheet"));
    std::string key;
    for (const auto& item : dialog.sheet()->items)
      if (!item.labelKey.empty() && dialog.wordOnCanvas(item.labelKey)) key = item.labelKey;
    if (key.empty()) QSKIP("no word to take");
    const QPoint before = *dialog.wordOnCanvas(key);
    const int canvas = dialog.canvas()->width();
    QTest::mouseClick(badge, Qt::LeftButton);
    QVERIFY(panel->isVisible());
    shot(QStringLiteral("sheet_panel"));
    QCOMPARE(*dialog.wordOnCanvas(key), before);
    QCOMPARE(dialog.canvas()->width(), canvas);
    QTest::mouseClick(badge, Qt::LeftButton);
    QVERIFY(!panel->isVisible());
    QTest::mouseClick(dialog.canvas(), Qt::LeftButton, Qt::NoModifier, before);
    QVERIFY(!dialog.selectedKey().empty());
    shot(QStringLiteral("sheet_word"));
    QVERIFY(panel->isVisible());
    QVERIFY2(!panel->geometry().contains(before), "on the word taken");
    QCOMPARE(*dialog.wordOnCanvas(key), before);
    auto* close = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutSideClose"));
    QVERIFY(close);
    QTest::mouseClick(close, Qt::LeftButton);
    QVERIFY(!panel->isVisible());
    // Writing out at the right of the foot, inside the window.
    auto* pdf = dialog.findChild<QPushButton*>(QStringLiteral("sheetLayoutPdf"));
    QVERIFY(pdf && pdf->isVisible());
    QVERIFY(dialog.rect().contains(QRect(pdf->mapTo(&dialog, QPoint()), pdf->size())));
    QVERIFY(pdf->mapTo(&dialog, QPoint()).x() > dialog.width() / 2);
  }

  // For looking (docs/lanes/uilayout1.md): SBR_UILAYOUT_EXAMPLE a copy of an example, SBR_UILAYOUT_SHOTS a folder.
  void pictures() {
    const QString path = qEnvironmentVariable("SBR_UILAYOUT_EXAMPLE"), folder = qEnvironmentVariable("SBR_UILAYOUT_SHOTS");
    if (path.isEmpty() || folder.isEmpty()) QSKIP("SBR_UILAYOUT_EXAMPLE and SBR_UILAYOUT_SHOTS not set");
    MainWindow window;
    const QRect area = window.screen()->availableGeometry();
    window.setGeometry(area);  // (before it is shown, as the program does)
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::qWait(200);
    QVERIFY(window.openFile(path));
    window.showPermitWorkflow();
    qInfo("screen %dx%d view %d of %d", area.width(), area.height(), viewWidth(window), window.width());
    auto* stages = window.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    QTest::qWaitFor([&] { return !stages->item(11)->data(Qt::UserRole + 41).toString().isEmpty(); }, 40000);
    shot(QStringLiteral("steps"));
    auto& m = window.modeler();
    doc::ObjectId wall, column;
    for (const auto& o : m.document().objects()) {
      if (wall.empty() && doc::Modeler::openingsIn(m.document(), o.id) && !doc::Modeler::openingsIn(m.document(), o.id)->empty()) wall = o.id;
      if (column.empty() && o.attributes.count("kind") && o.attributes.at("kind") == "column") column = o.id;
    }
    window.setSelection({wall});
    shot(QStringLiteral("steps_picked"));
    app::RightColumn::of(&window)->showAttributes();
    shot(QStringLiteral("wall"));
    pressOpening(window, wall);
    shot(QStringLiteral("opening"));
    window.setSelection({column});
    shot(QStringLiteral("column"));
    window.setSelection({});
    trigger(window, "frameCheckAction");
    auto* found = window.findChild<QTableWidget*>(QStringLiteral("frameCheckResults"));
    QTest::qWaitFor([&] { return found->rowCount() > 0; }, 30000);
    found->selectRow(0);
    shot(QStringLiteral("check_frame"));
    trigger(window, "overlayAction");
    QTest::qWait(1500);
    shot(QStringLiteral("check_margin"));
    trigger(window, "structureDiagnosticsAction");
    QTest::qWait(1500);
    shot(QStringLiteral("check_diagnostics"));
    qInfo("window inside the screen: %d", area.contains(window.frameGeometry()));
    if (app::RightColumn::of(&window)->twoOffered()) {
      app::RightColumn::of(&window)->setTwo(true);
      window.showPermitWorkflow();
      shot(QStringLiteral("two"));
    }
  }
  void sheetPictures() {
    const QString path = qEnvironmentVariable("SBR_UILAYOUT_EXAMPLE"), folder = qEnvironmentVariable("SBR_UILAYOUT_SHOTS");
    if (path.isEmpty() || folder.isEmpty()) QSKIP("SBR_UILAYOUT_EXAMPLE and SBR_UILAYOUT_SHOTS not set");
    MainWindow window;
    const QRect area = window.screen()->availableGeometry();
    window.setGeometry(area);  // (before it is shown, as the program does)
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(path));
    app::SheetLayoutDialog dialog(window.modeler(), doc::DrawingSetSpec{}, &window);
    dialog.show();
    QTest::qWait(300);
    dialog.refreshNow();
    dialog.showPage(6);
    shot(QStringLiteral("sheets"));
    qInfo("sheets inside the screen: %d (%dx%d)", area.contains(dialog.frameGeometry()), dialog.width(), dialog.height());
    std::string key;
    for (int p = 6; p < dialog.pages() && key.empty(); ++p) {
      dialog.showPage(p);
      for (const auto& item : dialog.sheet()->items)
        if (!item.labelKey.empty() && dialog.wordOnCanvas(item.labelKey)) key = item.labelKey;
    }
    if (!key.empty()) QTest::mouseClick(dialog.canvas(), Qt::LeftButton, Qt::NoModifier, *dialog.wordOnCanvas(key));
    shot(QStringLiteral("sheets_word"));
  }
};

QTEST_MAIN(GuiUiLayout1)
#include "test_uilayout1_gui.moc"
