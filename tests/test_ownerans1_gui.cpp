// Lane ownerans1 (docs/lanes/ownerans1.md): the owner's answers of 2026-12-16 on the screen as well as for the AI - the
// timber frame dialog's 床の積み上げ (標準 / 入力のまま / a registered floor type's layers) and its board's 「床の積み上げに
// 従う」, written as the same inputs generate_frame takes (floor_buildup, floor_type, no first_floor_board); the
// foundation dialog's 「床下の区画が全部つながるまで人通口を足す」 (passages_auto), the added passages not read back into
// the hand-given ones.
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
// Runs `step` on the modal dialog named `name` once it is up.
void whenDialog(const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
// Closes a message box that comes up unexpectedly (an error), saying what it said.
void failOnMessageBoxes(QString* said, QObject* owner) {
  auto* timer = new QTimer(owner);  // ends with the window (the test's `said` with it)
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(200);
}
}  // namespace

class OwnerAns1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void frameDialogChoosesTheFloorBuildUp() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes, &w);
    const auto typed = m.defineElementType("F1", "floor", {}, std::vector<doc::Modeler::TypeLayer>{
                                                                   {"フローリング", 15}, {"構造用合板", 12}, {"根太", 60}});
    QVERIFY2(typed, typed.error().c_str());
    const auto made = m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":3,"storeys":1}})");
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    QCOMPARE(json::parse(*made).at("floor_buildup").at("source").get<std::string>(), std::string("standard"));
    const auto inputs = [&] {
      return json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame).at("inputs");
    };
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);
    w.setSelection({frame});
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* buildup = dialog->findChild<QComboBox*>(QStringLiteral("timberFloorBuildup"));
      auto* board = dialog->findChild<QComboBox*>(QStringLiteral("timberFirstFloorBoard"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!buildup || !board || !preview) {
        dialog->reject();
        return;
      }
      // the standard at first, the board following it; the floor type registered is a choice
      seen = buildup->currentData().toString() == QStringLiteral("standard") && board->currentData().toDouble() < 0 &&
             buildup->findData(QStringLiteral("type:F1")) >= 0;
      buildup->setCurrentIndex(buildup->findData(QStringLiteral("type:F1")));
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QCOMPARE(inputs().value("floor_type", std::string()), std::string("F1"));
    QCOMPARE(inputs().value("floor_buildup", std::string()), std::string("standard"));
    QVERIFY(!inputs().contains("first_floor_board"));
    // reopened: the floor type shown; 入力のまま takes it off
    w.setSelection({frame});
    seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* buildup = dialog->findChild<QComboBox*>(QStringLiteral("timberFloorBuildup"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      seen = buildup->currentData().toString() == QStringLiteral("type:F1");
      buildup->setCurrentIndex(buildup->findData(QStringLiteral("as_given")));
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QVERIFY(!inputs().contains("floor_type"));
    QCOMPARE(inputs().value("floor_buildup", std::string()), std::string("as_given"));
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }

  void foundationDialogAddsReinforcedPassages() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes, &w);
    const auto made = m.generateFrame(
        R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":1,"interior_sills":[{"from":[3,0],"to":[3,4]}]}})");
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    auto* action = w.findChild<QAction*>(QStringLiteral("foundationAction"));
    QVERIFY(action);
    const auto plan = [&]() -> json {
      for (const auto& o : m.document().objects())
        if (o.attributes.count("foundation_plan")) return json::parse(o.attributes.at("foundation_plan"));
      return json();
    };
    w.setSelection({frame});
    bool seen = false;
    whenDialog(QStringLiteral("foundationDialog"), [&](QDialog* dialog) {
      auto* automatic = dialog->findChild<QCheckBox*>(QStringLiteral("foundationPassagesAuto"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"));
      if (!automatic || !preview) {
        dialog->reject();
        return;
      }
      seen = automatic->isVisible() && automatic->isChecked();
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    // lane bugfix1 (review 1): the added one is the plan's record (auto_passages), not among its inputs
    QVERIFY(!plan().at("inputs").contains("passages"));
    json passages = plan().at("auto_passages");
    QCOMPARE(passages.size(), std::size_t(1));
    QVERIFY(passages[0].value("auto", false));
    QCOMPARE(passages[0].at("reinforcement").at("bar").get<std::string>(), std::string("D13"));
    // reopened: the added passage is not in the hand-given ones; unticked, none is added
    std::string root;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("foundation_plan")) root = o.id;
    w.setSelection({root});
    seen = false;
    whenDialog(QStringLiteral("foundationDialog"), [&](QDialog* dialog) {
      auto* automatic = dialog->findChild<QCheckBox*>(QStringLiteral("foundationPassagesAuto"));
      auto* given = dialog->findChild<QLineEdit*>(QStringLiteral("foundationPassages"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"));
      seen = automatic->isChecked() && given->text().isEmpty();
      automatic->setChecked(false);
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QCOMPARE(plan().at("inputs").value("passages_auto", true), false);
    QVERIFY(plan().at("inputs").value("passages", json::array()).empty());
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }
};

QTEST_MAIN(OwnerAns1Gui)
#include "test_ownerans1_gui.moc"
