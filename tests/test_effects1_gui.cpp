// Lane effects1 (docs/lanes/effects1.md): the 工程 panel tells in a line what the last edit did to the checks; pressed, a row
// leads to its stage, its row and its things. The same comparison as the AI's 'effects'.
#include <QtTest/QtTest>
#include <QListWidget>
#include <QMenu>
#include <QSettings>
#include <QStandardPaths>
#include <QToolButton>
#include <QTreeWidget>
#include "MainWindow.h"
#include "PermitWorkflowPanel.h"
#include "sbr/doc/EditEffects.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;

namespace {
app::PermitWorkflowPanel* workflow(app::MainWindow& w) {
  w.showPermitWorkflow();
  for (QWidget* child : w.findChildren<QWidget*>())
    if (auto* p = dynamic_cast<app::PermitWorkflowPanel*>(child)) return p;
  return nullptr;
}
std::vector<doc::ObjectId> house(app::MainWindow& w) {
  auto& m = w.modeler();
  if (!m.setLevels({{"", "1FL", 500}, {"", "軒高", 3300}})) return {};
  const auto made = m.createWalls({{0, 0, 500}, {5460, 0, 500}, {5460, 5460, 500}, {0, 5460, 500}, {0, 0, 500}}, 120, 2700);
  return made ? *made : std::vector<doc::ObjectId>{};
}
}  // namespace

class Effects1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepTests"));
    QCoreApplication::setApplicationName(QStringLiteral("effects1"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
  }

  void theLastEditIsToldAndLeadsToItsPlace() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    const auto walls = house(w);
    QVERIFY(!walls.empty());
    auto* panel = workflow(w);
    QVERIFY(panel);
    panel->setCountAfterMs(0);
    auto* button = w.findChild<QToolButton*>(QStringLiteral("permitWorkflowEffects"));
    QVERIFY(button);
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted() && panel->effectsKnown(), 90000);
    QVERIFY(button->isHidden());  // nothing to compare the first reading with

    const auto before = doc::readEffects(w.modeler().document(), doc::EffectLevel::Stages);
    QVERIFY(w.modeler().placeOpeningAt(walls[0], gp_Dir(0, -1, 0), gp_Pnt(2730, 0, 1500), 1650, 1100, 900).ok());
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted() && panel->effectsKnown(), 90000);
    QTRY_VERIFY(button->isVisible());
    // the same as the AI is told
    const auto expected = doc::compareEffects(*before, *doc::readEffects(w.modeler().document(), doc::EffectLevel::Stages));
    const auto& e = panel->effectsShown();
    QVERIFY(!expected.none());
    QCOMPARE(e.more(), expected.more());
    QCOMPARE(e.less(), expected.less());
    QCOMPARE(e.changed.size(), expected.changed.size());
    if (e.more()) QVERIFY2(button->text().contains(QStringLiteral("増えた %1").arg(e.more())), qPrintable(button->text()));
    if (e.changed.size()) QVERIFY2(button->text().contains(QStringLiteral("変わった %1").arg(e.changed.size())), qPrintable(button->text()));

    if (const QString shots = qEnvironmentVariable("SBR_EFFECTS_SHOTS"); !shots.isEmpty()) {
      panel->grab().save(shots + QStringLiteral("/effects-panel.png"));
      button->menu()->popup(button->mapToGlobal(QPoint(0, button->height())));
      QTest::qWait(200);
      button->menu()->grab().save(shots + QStringLiteral("/effects-menu.png"));
      button->menu()->close();
    }
    // a row of it: its stage, its row, its things
    const doc::EffectRow* row = nullptr;
    for (const auto& r : e.added) if (!row && r.stage > 0 && !r.ids.empty()) row = &r;
    for (const auto& c : e.worse) if (!row && c.after.stage > 0 && !c.after.ids.empty()) row = &c.after;
    const doc::EffectRow* any = row ? row : e.added.empty() ? (e.worse.empty() ? &e.changed.front().after : &e.worse.front().after) : &e.added.front();
    const doc::EffectRow wanted = *any;
    QAction* action = nullptr;
    const auto actions = button->menu()->actions();
    for (QAction* a : actions)
      if (!action && !a->isSeparator() && a->isEnabled() && a->text().contains(QString::fromStdString(wanted.title).left(8))) action = a;
    QVERIFY(action);
    action->trigger();
    if (wanted.stage > 0) {
      QCOMPARE(w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"))->currentRow(), wanted.stage - 1);
      QVERIFY(w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"))->currentItem());
    }
    if (!wanted.ids.empty()) QVERIFY(!w.selection().empty());

    // taken back: the other way round
    const std::size_t total = e.more() + e.less() + e.changed.size();
    QVERIFY(w.modeler().undo());
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted() && panel->effectsKnown(), 90000);
    const auto& back = panel->effectsShown();
    QCOMPARE(back.more() + back.less() + back.changed.size(), total);
    QVERIFY(back.less() > 0);
  }

  void anotherFileIsNotCompared() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(!house(w).empty());
    auto* panel = workflow(w);
    QVERIFY(panel);
    panel->setCountAfterMs(0);
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted() && panel->effectsKnown(), 90000);
    w.modeler().newDocument();
    QVERIFY(!house(w).empty());
    QTRY_VERIFY_WITH_TIMEOUT(panel->counted() && panel->effectsKnown(), 90000);
    QVERIFY(panel->effectsShown().none());
    QVERIFY(w.findChild<QToolButton*>(QStringLiteral("permitWorkflowEffects"))->isHidden());
  }
};

QTEST_MAIN(Effects1Gui)
#include "test_effects1_gui.moc"
