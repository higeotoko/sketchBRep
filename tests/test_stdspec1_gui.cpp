// Lane stdspec1 (docs/lanes/stdspec1.md): 未入力と標準の仕様 on the screen: nothing is checked at first, what is checked goes in in
// one undo step and leaves the list, one of several is chosen in the row, and a row's button opens the window at its input.
// The main window is not shown: its 3D view does not run on the offscreen platform, the windows here do.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StandardSpecs.h"
#include "sbr/doc/WoodJoints.h"
using namespace sbr;
using json = nlohmann::json;

class StdSpec1Gui : public QObject {
  Q_OBJECT
  static json ok(api::CommandApi& api, const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
    return r.value("result", json());
  }
  static void whenDialog(QObject* owner, const QString& name, std::function<void(QDialog*)> step) {
    auto* timer = new QTimer(owner);
    connect(timer, &QTimer::timeout, owner, [timer, step, name] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != name) return;
      timer->stop();
      timer->deleteLater();
      step(dialog);
      dialog->reject();
    });
    timer->start(50);
  }
  static QTreeWidgetItem* row(QTreeWidget* tree, const QString& words) {
    for (int g = 0; g < tree->topLevelItemCount(); ++g)
      for (int i = 0; i < tree->topLevelItem(g)->childCount(); ++i)
        if (tree->topLevelItem(g)->child(i)->text(0).startsWith(words)) return tree->topLevelItem(g)->child(i);
    return nullptr;
  }
  static int checked(QTreeWidget* tree) {
    int n = 0;
    for (int g = 0; g < tree->topLevelItemCount(); ++g)
      for (int i = 0; i < tree->topLevelItem(g)->childCount(); ++i) n += tree->topLevelItem(g)->child(i)->checkState(0) == Qt::Checked;
    return n;
  }

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theCheckedOnesGoInTogether() {
    app::MainWindow w;
    auto& m = w.modeler();
    api::CommandApi api{m};
    ok(api, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    ok(api, "create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2800}, {"base", 500}});
    ok(api, "create_slab", {{"outline", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}}}, {"top", 500}, {"thickness", 150}});
    ok(api, "create_room", {{"at", {1800, 1800}}, {"base", 500}, {"name", "居間"}});
    const auto steps = m.history().undoCount();
    const auto value = [&](const char* field) { return QString::fromStdString(doc::standardFieldValue(m.document(), field)); };
    int atFirst = -1, all = -1, afterChoice = -1;
    bool applyAtFirst = true, reasonShown = false, groupShown = false, gone = false, focused = false;
    QString button, detail, origin, wrong;
    auto* action = w.findChild<QAction*>(QStringLiteral("standardSpecsAction"));
    QVERIFY(action);
    QString shot = qEnvironmentVariable("SBR_STDSPEC_SHOT");
    whenDialog(&w, QStringLiteral("standardSpecsDialog"), [&](QDialog* d) {
      auto* tree = d->findChild<QTreeWidget*>(QStringLiteral("standardSpecsTree"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("standardSpecsApply"));
      atFirst = checked(tree);
      applyAtFirst = apply->isEnabled();
      groupShown = tree->topLevelItemCount() > 0 && tree->topLevelItem(0)->childCount() > 0;
      if (auto* power = row(tree, QStringLiteral("仮設の電気"))) reasonShown = power->text(2) == QStringLiteral("人が決める") && !power->text(3).isEmpty() && !(power->data(0, Qt::CheckStateRole).isValid());
      d->findChild<QPushButton*>(QStringLiteral("standardSpecsCheckAll"))->click();
      all = checked(tree);
      auto* box = d->findChild<QComboBox*>(QStringLiteral("standardChoice_spec_inputs.standard"));
      if (!box) return void(wrong = QStringLiteral("no choice of the standard"));
      if (box->currentIndex() != 0) wrong = QStringLiteral("chosen without the person");
      box->setCurrentIndex(1);
      afterChoice = checked(tree);
      button = apply->text();
      auto* scaffold = row(tree, QStringLiteral("足場"));
      if (!scaffold) return void(wrong = QStringLiteral("no scaffold"));
      tree->setCurrentItem(scaffold);
      detail = d->findChild<QLabel*>(QStringLiteral("standardSpecsDetail"))->text();
      origin = scaffold->text(3);
      if (!shot.isEmpty()) d->grab().save(shot);
      // Its button: the window at the item.
      whenDialog(&w, QStringLiteral("specInputsDialog"), [&](QDialog* inputs) {
        QTest::qWait(50);
        auto* line = inputs->findChild<QLineEdit*>(QStringLiteral("specInput_temp_scaffold"));
        focused = line && (line->hasFocus() || inputs->focusWidget() == line);
      });
      if (auto* go = d->findChild<QToolButton*>(QStringLiteral("standardGo_spec_inputs.temp_scaffold"))) go->click();
      QTRY_VERIFY_WITH_TIMEOUT(focused, 5000);
      QTest::qWait(100);
      if (checked(tree) != afterChoice) wrong = QStringLiteral("the checks were lost by a look at a window");
      apply->click();
      gone = !row(tree, QStringLiteral("足場"));
    });
    action->trigger();
    QCOMPARE(wrong, QString());
    QCOMPARE(atFirst, 0);
    QVERIFY(!applyAtFirst);
    QVERIFY(groupShown);
    QVERIFY(reasonShown);
    QVERIFY(all > 0);
    QCOMPARE(afterChoice, all + 1);
    QVERIFY2(button.contains(QString::number(all + 1)), qPrintable(button));
    QVERIFY2(detail.contains(QStringLiteral("公共建築木造工事標準仕様書")), qPrintable(detail));
    QVERIFY2(origin.contains(QStringLiteral("2.2.4")) && origin.contains(QStringLiteral("公的な標準")), qPrintable(origin));
    QVERIFY(focused);
    QVERIFY(gone);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(value("spec_inputs.temp_scaffold").contains(QStringLiteral("手すり")));
    QVERIFY(value("spec_inputs.standard").contains(QStringLiteral("公共建築木造工事標準仕様書")));
    m.history().undo();
    QCOMPARE(value("spec_inputs.temp_scaffold"), QString());
    QCOMPARE(value("spec_inputs.standard"), QString());
    QCOMPARE(m.history().undoCount(), steps);
  }

  void theStructuresFieldsHaveTheNamesTheWindowOpensAt() {
    app::MainWindow w;
    QStringList missing;
    whenDialog(&w, QStringLiteral("structureInputsDialog"), [&](QDialog* d) {
      for (const char* name : {"specRoofing", "specFrameMethod", "specJoints", "specWallBase", "specDecay", "specUnderfloorVent", "specVentSpacing", "specVentArea",
                               "specPackingArea", "specRafterTie", "specWaterHeater", "specSupplyPipe", "specDrainPipe", "specFloorNailing", "specBeamNotch",
                               "specBraceNotch", "specFloorBracing", "specColumnNotch", "specOtherColumnJoint", "specAtticVent"})
        if (!d->findChild<QWidget*>(QString::fromLatin1(name))) missing << QString::fromLatin1(name);
    });
    w.showStructureInputsDialog(3);
    QCOMPARE(missing, QStringList());
  }

  // Lane stdspec3: 継手・仕口: the page the list opens, a value without its source is asked for, with it both go in.
  void theJointsPageTakesAValueWithItsSource() {
    app::MainWindow w;
    auto& m = w.modeler();
    QString page, message;
    whenDialog(&w, QStringLiteral("structureInputsDialog"), [&](QDialog* d) {
      page = d->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"))->tabText(d->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"))->currentIndex());
      auto* tenon = d->findChild<QLineEdit*>(QStringLiteral("specPostTenon"));
      auto* kind = d->findChild<QComboBox*>(QStringLiteral("specSillSpliceKind"));
      auto* source = d->findChild<QLineEdit*>(QStringLiteral("woodJointSource_post"));
      if (!tenon || !kind || !source) return;
      auto* fine = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      tenon->setText(QStringLiteral("55"));
      fine->click();
      message = d->findChild<QLabel*>(QStringLiteral("structureInputsMessage"))->text();
      source->setText(QStringLiteral("架空の加工図"));
      kind->setCurrentText(QStringLiteral("腰掛け鎌継ぎ"));
      d->findChild<QLineEdit*>(QStringLiteral("woodJointSource_sill_splice"))->setText(QStringLiteral("架空の加工図"));
      fine->click();
    });
    w.showStructureInputsDialog(10, QStringLiteral("specPostTenon"));
    QCOMPARE(page, QStringLiteral("継手・仕口"));
    QVERIFY2(message.contains(QStringLiteral("根拠")), qPrintable(message));
    QCOMPARE(QString::fromStdString(doc::woodJointsOf(m.document()).words("post_tenon")), QStringLiteral("55"));
    QCOMPARE(QString::fromStdString(doc::woodJointsOf(m.document()).words("sill_splice_kind")), QStringLiteral("腰掛け鎌継ぎ"));
  }
};

QTEST_MAIN(StdSpec1Gui)
#include "test_stdspec1_gui.moc"
