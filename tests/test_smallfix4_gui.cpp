// Lane smallfix4 (docs/lanes/smallfix4.md): the frame dialog's 「基礎も同じ入力で作り直す」 and stage 8's 「基礎を同じ入力で
// 作り直す」 after the frame was made again; a room's 「警報器の免除」 in its properties.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTreeWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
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
// The timer belongs to the window: it goes with it (a timer left running into the next test would write into this
// test's string after it is gone).
void failOnMessageBoxes(QObject* owner, QString* said) {
  auto* timer = new QTimer(owner);
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(200);
}
std::string statusOf(const doc::Document& d, const std::string& id) {
  const auto r = construction::checkFoundation(d, json{{"foundation", id}}.dump());
  return r ? json::parse(*r).at("plans")[0].value("status", std::string()) : std::string("?");
}
}  // namespace

class Smallfix4Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theFrameDialogAndStage8MakeTheFoundationAgain() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&w, &boxes);
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const auto frame = m.generateFrame(R"({"inputs":{"x_bays":2,"y_bays":2,"storeys":1}})");
    QVERIFY(frame);
    const std::string id = json::parse(*frame).at("frame");
    const std::string root =
        ok("generate_foundation", {{"inputs", {{"frame", id}}}, {"preview", false}, {"expected_revision", m.history().revision()}})
            .at("foundation");
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);

    // 1. The dialog offers it (not chosen for the person); chosen, the frame and the foundation in one preview and one
    // undo step, the foundation current.
    w.setSelection({id});
    bool offered = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* remake = dialog->findChild<QCheckBox*>(QStringLiteral("timberRemakeFoundation"));
      auto* x = dialog->findChild<QSpinBox*>(QStringLiteral("timberXBays"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!remake || !preview) {
        dialog->reject();
        return;
      }
      offered = !remake->isHidden() && !remake->isChecked() && remake->isEnabled() && remake->text().contains(QStringLiteral("布基礎計画"));
      if (x) x->setValue(3);
      remake->setChecked(true);
      preview->click();
    });
    action->trigger();
    QVERIFY2(offered, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    auto* summary = w.findChild<QLabel*>(QStringLiteral("proposalSummary"));
    QVERIFY(summary);
    QVERIFY2(summary->text().contains(QStringLiteral("基礎（同じ入力で作り直し 1 件）")), qPrintable(summary->text()));
    const auto steps = m.history().undoCount();
    w.applyProposal();
    QVERIFY2(!w.hasPendingProposal(), qPrintable(w.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(statusOf(m.document(), root), std::string("current"));

    // 2. Made again without it: stage 8's row asks, its button previews the foundation with its own inputs.
    w.setSelection({id});
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* x = dialog->findChild<QSpinBox*>(QStringLiteral("timberXBays"));
      if (x) x->setValue(2);
      dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"))->click();
    });
    action->trigger();
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QCOMPARE(statusOf(m.document(), root), std::string("needs_regeneration"));
    auto* open = w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
    QVERIFY(open);
    open->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(0);
    phases->setCurrentRow(7);
    QTreeWidgetItem* row = nullptr;
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == QStringLiteral("布基礎計画")) row = checks->topLevelItem(i);
    QVERIFY(row);
    QCOMPARE(row->text(1), QStringLiteral("要確認"));
    checks->setCurrentItem(row);
    QVERIFY2(edit->text() == QStringLiteral("基礎を同じ入力で作り直す"), qPrintable(edit->text()));
    edit->click();
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QCOMPARE(statusOf(m.document(), root), std::string("current"));
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }

  void aRoomsPropertiesTakeTheAlarmExemption() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    QString boxes;
    failOnMessageBoxes(&w, &boxes);
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("set_project_outline", {{"items", {{"region", "jp-14100"}, {"main_use", "一戸建ての住宅"}}}});
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
    const std::string room = ok("create_room", {{"at", {3000, 2500}}, {"name", "台所"}}).at("id");
    w.setSelection({room});
    QComboBox* box = nullptr;
    QTRY_VERIFY((box = w.findChild<QComboBox*>(QStringLiteral("homeAlarmExemption"))) != nullptr);
    QCOMPARE(box->currentData().toString(), QString());
    QVERIFY2(box->toolTip().contains(QStringLiteral("第35条の5")), qPrintable(box->toolTip()));
    auto* source = w.findChild<QLineEdit*>(QStringLiteral("homeAlarmExemptionSource"));
    QVERIFY(source);
    QVERIFY(!source->isEnabled());
    const int sprinkler = box->findData(QStringLiteral("sprinkler"));
    QVERIFY(sprinkler > 0);
    QVERIFY2(box->itemText(sprinkler).contains(QStringLiteral("閉鎖型ヘッド")), qPrintable(box->itemText(sprinkler)));
    const auto steps = m.history().undoCount();
    box->setCurrentIndex(sprinkler);
    emit box->activated(sprinkler);
    const auto given = [&] {
      const auto* o = m.document().find(room);
      if (!o) return std::string("?");
      const auto it = o->attributes.find(doc::kHomeAlarmExemptionKey);
      return it != o->attributes.end() ? it->second : std::string();
    };
    QTRY_COMPARE(given(), std::string("sprinkler"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QTRY_VERIFY((source = w.findChild<QLineEdit*>(QStringLiteral("homeAlarmExemptionSource"))) != nullptr && source->isEnabled());
    m.undo();
    QCOMPARE(given(), std::string());
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }
};

QTEST_MAIN(Smallfix4Gui)
#include "test_smallfix4_gui.moc"
