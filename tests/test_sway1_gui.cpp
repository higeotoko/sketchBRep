// Lane sway1 (docs/lanes/sway1.md) on screen: the timber frame dialog's 小屋組の形 has 「和小屋の振れ止め」: 小屋貫 / 桁行筋かい,
// 600 mm を超える所だけ, and the person's word that the 小屋ばり組 is 平28国交告691号 第三号. Chosen, previewed and applied (one
// proposal), the 小屋貫 are in the frame and the 架構チェック panel lists SWAY-01 (passed: every post over 600 mm held).
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "FrameCheckPanel.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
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
void answerBoxes(QString* said) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(100);
}
}  // namespace

class Sway1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void swayChosenInTheFrameDialog() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json r = json::parse(api.execute(json{{"command", "generate_frame"},
                                                {"args", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"roof_pitch", 6}}},
                                                          {"preview", false}, {"expected_revision", m.history().revision()}}}}
                                               .dump()));
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    const std::string frame = r.at("result").at("frame");
    QString boxes;
    answerBoxes(&boxes);
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* members = dialog->findChild<QComboBox*>(QStringLiteral("timberRoofSwayMembers"));
      auto* over = dialog->findChild<QCheckBox*>(QStringLiteral("timberRoofSwayOver600"));
      auto* route = dialog->findChild<QCheckBox*>(QStringLiteral("timberRoofSwayRoute"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!members || !over || !route || !preview) return dialog->reject();
      // the defaults: none made, over 600 only, not the 第三号 route
      seen = members->currentData().toString() == QStringLiteral("none") && over->isChecked() && !route->isChecked() &&
             route->toolTip().contains(QStringLiteral("SWAY-01"));
      members->setCurrentIndex(members->findData(QStringLiteral("nuki")));
      route->setChecked(true);
      if (const QByteArray shot = qgetenv("SBR_SWAY1_SHOT"); !shot.isEmpty())
        if (auto* box = dialog->findChild<QWidget*>(QStringLiteral("timberRoofFraming"))) box->grab().save(QString::fromLocal8Bit(shot));
      preview->click();
    });
    w.setSelection({frame});
    w.findChild<QAction*>(QStringLiteral("timberFrameAction"))->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    int nuki = 0;
    for (const auto& o : m.document().objects())
      nuki += o.attributes.count("kind") && o.attributes.at("kind") == "roof_nuki";
    QVERIFY(nuki > 0);
    // the 架構チェック panel: SWAY-01, passed
    w.findChild<QAction*>(QStringLiteral("frameCheckAction"))->trigger();
    auto* panel = w.findChild<app::FrameCheckPanel*>();
    QVERIFY(panel);
    QTRY_VERIFY_WITH_TIMEOUT(!panel->computing() && !panel->resultJson().empty(), 60000);
    const json result = json::parse(panel->resultJson());
    int pass = 0, fail = 0;
    for (const auto& x : result.at("results"))
      if (x.at("rule") == "SWAY-01") (x.at("status") == "pass" ? pass : fail) += x.at("status") == "pass" || x.at("status") == "fail";
    QCOMPARE(pass, 1);
    QCOMPARE(fail, 0);
    // (the panel shows the problems only at first: a passed row after 「不適合・未評価だけ表示」 is unticked)
    QCheckBox* onlyProblems = nullptr;  // found first, unticked after: that fills the panel again
    for (auto* box : panel->findChildren<QCheckBox*>())
      if (!onlyProblems && box->text() == QStringLiteral("不適合・未評価だけ表示")) onlyProblems = box;
    QVERIFY(onlyProblems);
    onlyProblems->setChecked(false);
    QApplication::processEvents();
    auto* table = panel->findChild<QTableWidget*>(QStringLiteral("frameCheckResults"));
    QVERIFY(table);
    bool listed = false;
    for (int row = 0; row < table->rowCount(); ++row) listed |= table->item(row, 1)->text() == QStringLiteral("SWAY-01");
    QVERIFY(listed);
    // One undo takes the frame back as it was (no 小屋貫).
    QVERIFY(json::parse(api.execute(json{{"command", "undo"}, {"args", json::object()}}.dump())).value("ok", false));
    nuki = 0;
    for (const auto& o : m.document().objects()) nuki += o.attributes.count("kind") && o.attributes.at("kind") == "roof_nuki";
    QCOMPARE(nuki, 0);
  }
};

QTEST_MAIN(Sway1Gui)
#include "test_sway1_gui.moc"
