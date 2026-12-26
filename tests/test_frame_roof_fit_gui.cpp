// Lane frame-roof (C2-5, docs/lanes/frame-roof.md): the timber frame dialog's 「屋根に合わせる」 is on by default and
// says which roofs are in the model; the preview tells which roof the 小屋組 followed; switched off, the frame is the
// form of its inputs again and the choice is kept (the same input roof_fit the AI gives generate_frame).
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <functional>
#include <nlohmann/json.hpp>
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
void failOnMessageBoxes(QString* said) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(200);
}
}  // namespace

class FrameRoofFitGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void dialogFollowsTheRoofAndCanBeSwitchedOff() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes);
    const auto made = m.generateFrame(R"({"inputs":{"x_bays":8,"y_bays":6,"storeys":1}})");
    QVERIFY2(made, made.error().c_str());
    const json first = json::parse(*made);
    const std::string frame = first.at("frame");
    double eaves = 0;
    for (const auto& l : m.levels())
      if (l.id == first.at("levels").at("eave_top").get<std::string>()) eaves = l.elevation;
    // A 寄棟 drawn over the frame, on its 桁.
    api::CommandApi api(m);
    const json roof = json::parse(api.execute(json{{"command", "create_roof"},
                                                   {"args", {{"outline", json::array({{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}})},
                                                             {"kind", "hip"}, {"height", eaves}, {"pitch", 4}, {"eave", 600}}}}.dump()));
    QVERIFY2(roof.value("ok", false), roof.dump().c_str());
    const auto inputs = [&] {
      return json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame).at("inputs");
    };
    const auto count = [&](const std::string& role) {
      int n = 0;
      for (const auto& o : m.document().objects())
        n += o.attributes.count("frame_key") && o.attributes.count("kind") && o.attributes.at("kind") == role;
      return n;
    };
    QCOMPARE(count("hip_rafter"), 0);
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);
    auto* summary = w.findChild<QLabel*>(QStringLiteral("proposalSummary"));
    QVERIFY(summary);

    // 1. On by default; the note names the roof in the model; the preview says what was followed.
    w.setSelection({frame});
    bool seen = false;
    QString told;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* fit = dialog->findChild<QCheckBox*>(QStringLiteral("timberRoofFit"));
      auto* note = dialog->findChild<QLabel*>(QStringLiteral("timberRoofFitNote"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!fit || !note || !preview) {
        dialog->reject();
        return;
      }
      told = note->text();
      seen = fit->isChecked();
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(told.contains(QStringLiteral("寄棟")) && told.contains(QStringLiteral("1 つ")), qPrintable(told));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    QVERIFY2(summary->text().contains(QStringLiteral("の形に合わせました")), qPrintable(summary->text()));
    QVERIFY2(summary->toolTip().contains(QStringLiteral("屋根: ")), qPrintable(summary->toolTip()));
    w.applyProposal();
    QVERIFY2(!w.hasPendingProposal(), qPrintable(w.lastError()));
    QCOMPARE(count("hip_rafter"), 4);
    QVERIFY(!inputs().contains("roof_fit"));

    // 2. Switched off: the note says so, the frame is the 切妻 of its inputs, and the choice is kept.
    w.setSelection({frame});
    seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* fit = dialog->findChild<QCheckBox*>(QStringLiteral("timberRoofFit"));
      auto* note = dialog->findChild<QLabel*>(QStringLiteral("timberRoofFitNote"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      fit->setChecked(false);
      seen = note->text().contains(QStringLiteral("屋根には合わせません"));
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    QVERIFY2(!summary->text().contains(QStringLiteral("の形に合わせました")), qPrintable(summary->text()));
    w.applyProposal();
    QCOMPARE(count("hip_rafter"), 0);
    QCOMPARE(inputs().value("roof_fit", std::string()), std::string("off"));

    // 3. Reopened, it is off as stored; on again, the input goes back to the default and the 隅木 are back.
    w.setSelection({frame});
    seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* fit = dialog->findChild<QCheckBox*>(QStringLiteral("timberRoofFit"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      seen = !fit->isChecked();
      fit->setChecked(true);
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QCOMPARE(count("hip_rafter"), 4);
    QVERIFY(!inputs().contains("roof_fit"));
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }
};

QTEST_MAIN(FrameRoofFitGui)
#include "test_frame_roof_fit_gui.moc"
