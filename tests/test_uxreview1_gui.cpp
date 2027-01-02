// Lane uxreview1 (docs/lanes/uxreview1.md): the first house made by the screen alone, and every place it stopped or puzzled:
// the panels in sight, refusals that look like refusals and go away with the next tool, commands that say why they did
// nothing, a proposal of a person's own window not called the AI's, its tooltip short with the warnings first.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "ElidedLabel.h"
#include "MainWindow.h"
#include "Messages.h"
#include "ProposalWords.h"
#include "SheetLayoutDialog.h"
#include "SiteInputDialogs.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using app::MainWindow;
using json = nlohmann::json;

namespace {
bool shown(MainWindow& window) {
  window.resize(1400, 900);
  window.show();
  return QTest::qWaitForWindowExposed(&window);
}
// The menu's action by its words (the menus' own objects, wherever they hang).
QAction* menuAction(MainWindow& window, const QString& text) {
  for (auto* a : window.findChildren<QAction*>())
    if (a->text() == text) return a;
  return nullptr;
}
bool isRed(MainWindow& window) { return window.statusBar()->styleSheet().contains(QStringLiteral("#b3261e")); }
doc::ObjectId box(doc::Modeler& m) {
  api::CommandApi api(m);
  const json r = json::parse(api.execute(R"({"command":"create_box","args":{"origin":[0,0,0],"width":1000,"depth":1000,"height":1000}})"));
  if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
  return m.document().objects().empty() ? doc::ObjectId() : m.document().objects().front().id;
}
}  // namespace

class GuiUxReview1 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // A-1: the workflow's column hid itself and the properties (both "visible", neither with a pixel on the screen). Lane
  // uilayout1: they are tabs of one column; each brought to the front is in sight.
  void workflowAndPropertiesAreBothInSight() {
    MainWindow window;
    QVERIFY(shown(window));
    window.showPermitWorkflow();
    QTest::qWait(150);
    for (const char* name : {"propertiesDock", "permitWorkflowDock"}) {
      auto* dock = window.findChild<QDockWidget*>(QString::fromLatin1(name));
      QVERIFY(dock);
      dock->raise();
      QTest::qWait(80);
      QVERIFY2(!dock->visibleRegion().isEmpty(), name);
      QVERIFY2(dock->width() >= 250, qPrintable(QStringLiteral("%1 %2").arg(QString::fromLatin1(name)).arg(dock->width())));
      QVERIFY2(window.rect().contains(dock->geometry()), name);
    }
  }

  // An error is red, whole until the next tool, whose guidance it hid for 8 seconds.
  void anErrorStandsOutAndLeavesWithTheNextTool() {
    MainWindow window;
    QVERIFY(shown(window));
    QVERIFY(!isRed(window));
    window.reportError(QStringLiteral("壁の上をクリックします"));
    QCOMPARE(window.statusBar()->currentMessage(), QStringLiteral("壁の上をクリックします"));
    QVERIFY(isRed(window));
    window.activateTool(MainWindow::ToolId::Select);  // the same step: the error is still to be read
    QVERIFY(isRed(window));
    QTest::qWait(350);
    window.activateTool(MainWindow::ToolId::Line);
    QVERIFY(window.statusBar()->currentMessage().isEmpty());
    QVERIFY(!isRed(window));
    // Long enough to read, the error gives way to the next words.
    window.reportError(QStringLiteral("だめです"));
    window.setStatus(QStringLiteral("すぐ後の文"));
    QVERIFY(isRed(window));
    QTest::qWait(2600);
    window.setStatus(QStringLiteral("レベルを 3 つにしました"));
    QVERIFY(!isRed(window));
    QVERIFY(window.statusBar()->currentMessage().isEmpty());
    // another notice in its place is not red
    window.reportError(QStringLiteral("だめです"));
    window.statusBar()->showMessage(QStringLiteral("保存しました"), 1000);
    QVERIFY(!isRed(window));
  }

  // The guidance cut at the edge says so and has the whole in its tooltip.
  void cutGuidanceTellsTheRest() {
    app::ElidedLabel label;
    label.setText(QStringLiteral("次の点をクリック / 始点で閉じる / ダブルクリックで終わる / Esc で取り消し"));
    label.resize(120, 24);
    QVERIFY(label.isCut());
    QVERIFY(label.shownText().endsWith(QChar(0x2026)));
    QCOMPARE(label.wholeText(), label.text());
    label.setToolTip(QStringLiteral("くわしく"));
    QCOMPARE(label.wholeText(), label.text() + QStringLiteral("\nくわしく"));
    label.resize(2000, 24);
    QVERIFY(!label.isCut());
    QCOMPARE(label.wholeText(), QStringLiteral("くわしく"));
  }

  // Pressed with nothing selected, each says what to select; none is silent (the old words stayed).
  void nothingSelectedIsSaid_data() {
    QTest::addColumn<QString>("action");
    QTest::addColumn<QString>("words");
    QTest::newRow("delete") << "削除" << "消す物を";
    QTest::newRow("lock") << "ロック" << "ロックする物";
    QTest::newRow("unlock") << "ロック解除" << "解除する物";
    QTest::newRow("unlock all") << "ロックをすべて解除" << "ロックした物はありません";
    QTest::newRow("holes") << "穴をふさぐ（開いた形状をソリッドに）" << "穴をふさぐ形";
    QTest::newRow("reverse") << "面の向きを反転（表裏）" << "反転する面";
    QTest::newRow("hidden lines") << "隠した線をすべて表示" << "隠した線はありません";
    QTest::newRow("all") << "すべて選択" << "まだありません";
    QTest::newRow("ungroup") << "グループ解除" << "グループ解除する物";
    QTest::newRow("explode") << "分解（コンポーネント → 個別オブジェクト）" << "分解する";
    QTest::newRow("sections") << "断面をすべて削除" << "消す断面はありません";
    QTest::newRow("boundary") << "選んだ輪郭を敷地境界にする..." << "線 L か矩形 R";
  }
  void nothingSelectedIsSaid() {
    QFETCH(QString, action);
    QFETCH(QString, words);
    MainWindow window;
    QVERIFY(shown(window));
    auto* a = menuAction(window, action);
    QVERIFY(a);
    window.setStatus(QStringLiteral("前の文"));
    a->trigger();
    const QString said = window.statusBar()->currentMessage().isEmpty() ? window.statusText() : window.statusBar()->currentMessage();
    QVERIFY2(said.contains(words), qPrintable(said));
    QVERIFY(window.modeler().document().objects().empty());
  }

  void lockSaysWhatItDid() {
    MainWindow window;
    QVERIFY(shown(window));
    const auto id = box(window.modeler());
    QVERIFY(!id.empty());
    window.setSelection({id});
    menuAction(window, QStringLiteral("ロック"))->trigger();
    QVERIFY(window.modeler().document().find(id)->locked);
    QVERIFY2(window.statusText().contains(QStringLiteral("ロックしました")), qPrintable(window.statusText()));
    menuAction(window, QStringLiteral("ロックをすべて解除"))->trigger();
    QVERIFY(!window.modeler().document().find(id)->locked);
    QVERIFY2(window.statusText().contains(QStringLiteral("1 個")), qPrintable(window.statusText()));
    // A box is neither a group nor a component: said, and it stays selected.
    menuAction(window, QStringLiteral("グループ解除"))->trigger();
    QVERIFY2(window.statusText().contains(QStringLiteral("グループではありません")), qPrintable(window.statusText()));
    QCOMPARE(window.selection().size(), std::size_t(1));
    menuAction(window, QStringLiteral("分解（コンポーネント → 個別オブジェクト）"))->trigger();
    QVERIFY2(window.statusText().contains(QStringLiteral("でもありません")), qPrintable(window.statusText()));
    QCOMPARE(window.selection().size(), std::size_t(1));
  }

  // No English left behind the Japanese; a name after a colon stays.
  void messagesHaveNoEnglishTail() {
    for (const char* raw : {"Select an open shape (with deleted faces) to fill", "Solids always face outwards; reverse open shapes or single faces",
                            "There are no walls", "The object is locked", "Component instances cannot be reshaped directly; edit the component (double-click)"}) {
      const QString said = app::userMessage(QString::fromLatin1(raw));
      QVERIFY2(!said.contains(QRegularExpression(QStringLiteral("[a-z]{3}"))), qPrintable(said));
    }
    QVERIFY(app::userMessage(QStringLiteral("Object not found: abc-12")).contains(QStringLiteral("abc-12")));
  }

  // Stages 2 and 3 of an empty model have the buttons of what they ask for; the rows' names are whole in the tooltip.
  void emptyStagesHaveButtons() {
    MainWindow window;
    QVERIFY(shown(window));
    window.showPermitWorkflow();
    QTest::qWait(50);
    auto* phases = window.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = window.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = window.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    const auto row = [&](int phase, const QString& name) {
      phases->setCurrentRow(phase - 1);
      for (int i = 0; i < checks->topLevelItemCount(); ++i)
        if (auto* item = checks->topLevelItem(i); item->text(0) == name) {
          checks->setCurrentItem(item);
          return item->toolTip(0) == name;
        }
      return false;
    };
    const auto opens = [&](const QString& dialogName) {
      bool seen = false;
      sbr::test::whenWindow(0, &window, [&] {
        if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
          seen = dialogName.isEmpty() || d->objectName() == dialogName;
          d->reject();
        }
      });
      edit->click();
      return seen;
    };
    QVERIFY(row(2, QStringLiteral("階（レベル）")));
    QVERIFY(edit->isVisible());
    QVERIFY(opens(QStringLiteral("levelsEditDialog")));
    QVERIFY(row(2, QStringLiteral("通り芯")));
    QVERIFY(edit->isVisible());
    QVERIFY(opens(QString()));
    QVERIFY(row(3, QStringLiteral("平面")));
    QVERIFY(edit->isVisible());
    QVERIFY(opens(QStringLiteral("levelsEditDialog")));
  }

  // The levels of an empty model: every row in sight, 1FL with room for a timber floor.
  void levelsWindowShowsEveryRow() {
    MainWindow window;
    QVERIFY(shown(window));
    bool seen = false;
    QTimer::singleShot(100, &window, [&] {
      auto* dialog = window.findChild<QDialog*>(QStringLiteral("levelsEditDialog"));
      if (!dialog) return;
      auto* t = dialog->findChild<QTableWidget*>(QStringLiteral("levelsTable"));
      const QRect last = t->visualItemRect(t->item(t->rowCount() - 1, 0));
      seen = t->rowCount() == 3 && t->viewport()->rect().contains(last) && t->item(2, 0)->text() == QStringLiteral("GL");
      dialog->accept();
    });
    window.showLevelsEditDialog();
    QVERIFY(seen);
    double first = 0, second = 0;
    for (const auto& l : window.modeler().levels()) (l.name == "1FL" ? first : l.name == "2FL" ? second : first) += l.elevation;
    QCOMPARE(first, 550.0);
    QCOMPARE(second, 3450.0);
  }

  // A frame on those levels stands on the model's own 1FL (a second set of storeys made two sets of plans).
  void aFrameKeepsTheLevelsOfTheWindow() {
    doc::Modeler m;
    QVERIFY(m.setLevels({{"", "GL", 0}, {"", "1FL", 550}, {"", "2FL", 3450}}).ok());
    api::CommandApi api(m);
    const json r = json::parse(api.execute(json{{"command", "generate_frame"},
        {"args", {{"preview", false}, {"expected_revision", m.history().revision()},
                  {"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 2}}}}}}.dump()));
    QVERIFY2(r.value("ok", false), r.dump().substr(0, 500).c_str());
    int firsts = 0;
    for (const auto& l : m.levels()) firsts += QString::fromStdString(l.name).endsWith(QStringLiteral("1FL"));
    QCOMPARE(firsts, 1);
  }

  // One storey of walls under a 2FL left from the levels window: the frame's window says so.
  void aHouseWithoutAnUpperStoreyIsTold() {
    doc::Modeler m;
    QVERIFY(m.setLevels({{"", "GL", 0}, {"", "1FL", 550}, {"", "2FL", 3450}}).ok());
    const auto told = [&] { return construction::frameStartFromModel(m, {}).at("notes").dump().find("平屋なら") != std::string::npos; };
    QVERIFY(!told());  // nothing drawn yet
    QVERIFY(m.createTypedWalls({gp_Pnt(0, 0, 550), gp_Pnt(6000, 0, 550)}, 2900, "exterior_siding", 105, false));
    QVERIFY(told());
    QVERIFY(m.createTypedWalls({gp_Pnt(0, 0, 3450), gp_Pnt(6000, 0, 3450)}, 2900, "exterior_siding", 105, false));
    QVERIFY(!told());
  }

  // The frame window's preview is the person's, not the AI's; warnings first, hundreds of members by kind and number.
  void aPreviewOfOnesOwn() {
    MainWindow window;
    QVERIFY(shown(window));
    QVERIFY(window.previewTimberFrame(R"({"x_bays":4,"y_bays":4,"storeys":2})"));
    auto* label = window.findChild<QLabel*>(QStringLiteral("proposalSummary"));
    QVERIFY(label);
    const QString tip = label->toolTip();
    QVERIFY2(!tip.contains(QStringLiteral("column/")), qPrintable(tip.left(400)));
    QVERIFY2(tip.contains(QRegularExpression(QStringLiteral("柱 \\d+"))), qPrintable(tip.left(1500)));
    QVERIFY2(tip.startsWith(QStringLiteral("・")), qPrintable(tip.left(200)));
    QVERIFY2(tip.count(QLatin1Char('\n')) < 40, qPrintable(QString::number(tip.count(QLatin1Char('\n')))));
    window.applyProposal();
    QVERIFY2(window.statusText().contains(QStringLiteral("適用しました")), qPrintable(window.statusText()));
    QVERIFY2(!window.statusText().contains(QStringLiteral("AI")), qPrintable(window.statusText()));
  }

  void aFewObjectsAreNamedManyCounted() {
    QList<app::NameAndKind> few{{QStringLiteral("壁 1"), QStringLiteral("壁")}, {QStringLiteral("屋根 1"), QStringLiteral("屋根")}};
    QCOMPARE(app::kindsInShort(few), QStringLiteral("壁 1、屋根 1"));
    QList<app::NameAndKind> many;
    for (int i = 0; i < 9; ++i) many << app::NameAndKind(QStringLiteral("column/%1").arg(i), i < 2 ? QStringLiteral("梁") : QStringLiteral("柱"));
    QCOMPARE(app::kindsInShort(many), QStringLiteral("柱 7・梁 2"));
  }

  // OK is grey without the source: the window says why, and the words go when it is given.
  void greyOkSaysWhy() {
    MainWindow window;
    QVERIFY(shown(window));
    bool told = false, gone = false;
    sbr::test::whenWindow(100, &window, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* why = dialog->findChild<QLabel*>(QStringLiteral("sourcedValueWhy"));
      auto* ok = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      told = why && why->isVisible() && !ok->isEnabled();
      dialog->findChild<QLineEdit*>(QStringLiteral("sourcedValueSource"))->setText(QStringLiteral("測量図"));
      gone = why && !why->isVisible() && ok->isEnabled();
      dialog->reject();
    });
    app::askSource(&window, QStringLiteral("題"), QString(), QStringLiteral("資料"), QString(), true);
    QVERIFY(told);
    QVERIFY(gone);
  }

  // The proposals' window closed while they are worked out (an AI request served between the steps): nothing is written to
  // the window that is gone. It crashed.
  void theFixesWindowMayCloseWhileItCounts() {
    MainWindow window;
    QVERIFY(shown(window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    bool closed = false;
    QTimer::singleShot(0, &window, [&] {
      if (auto* dialog = window.findChild<QDialog*>(QStringLiteral("structureFixesDialog"))) {
        delete dialog;
        closed = true;
      }
    });
    window.findChild<QAction*>(QStringLiteral("structureFixesAction"))->trigger();
    QVERIFY(closed);  // while it counted: the timer ran between the steps
    QVERIFY(!window.findChild<QDialog*>(QStringLiteral("structureFixesDialog")));
  }

  // The drawing set's window fits its row of choices (it grew past the screen's edge when the overlaps were counted).
  void theDrawingSetsChoicesAreNarrow() {
    MainWindow window;
    app::SheetLayoutDialog dialog(window.modeler(), doc::DrawingSetSpec{}, &window);
    for (const char* name : {"sheetLayoutArrangement", "sheetLayoutPurpose"}) {
      auto* box = dialog.findChild<QComboBox*>(QString::fromLatin1(name));
      QVERIFY(box);
      int longest = 0;
      for (int i = 0; i < box->count(); ++i) longest = std::max(longest, box->fontMetrics().horizontalAdvance(box->itemText(i)));
      QVERIFY2(box->minimumSizeHint().width() < longest, name);
    }
  }

  // The frame's window shows its settings whole: no scrolling sideways.
  void theFrameWindowIsWideEnough() {
    MainWindow window;
    QVERIFY(shown(window));
    bool seen = false;
    int over = -1;
    QTimer::singleShot(300, &window, [&] {
      auto* dialog = window.findChild<QDialog*>(QStringLiteral("timberFrameDialog"));
      if (!dialog) return;
      if (auto* scroll = dialog->findChild<QScrollArea*>()) over = scroll->horizontalScrollBar()->maximum();
      seen = true;
      dialog->reject();
    });
    menuAction(window, QStringLiteral("木造架構を作成・作り直し..."))->trigger();
    QVERIFY(seen);
    QCOMPARE(over, 0);
  }

  void theOpeningButtonNamesWindowsAndDoors() {
    MainWindow window;
    auto* button = window.findChild<QToolButton*>(QStringLiteral("architectureOpening"));
    QVERIFY(button);
    QVERIFY(button->toolTip().contains(QStringLiteral("窓・ドア")));
  }

  // The lock's words fit the properties panel (it scrolled sideways for them).
  void lockFitsTheProperties() {
    MainWindow window;
    QVERIFY(shown(window));
    window.setSelection({box(window.modeler())});
    QTest::qWait(50);
    auto* lock = window.findChild<QCheckBox*>(QStringLiteral("lockCheck"));
    QVERIFY(lock);
    QVERIFY(lock->text().size() <= 12);
    QVERIFY(lock->toolTip().contains(QStringLiteral("吸着")));
  }
};

QTEST_MAIN(GuiUxReview1)
#include "test_uxreview1_gui.moc"
